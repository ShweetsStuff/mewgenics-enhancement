#include "path_drawing.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <windows.h>

PathDrawing pathDrawing;

constexpr char PATHFIND_ANCHOR[] = "pathvalues.in_bounds(begin)";
constexpr char MOVE_ABILITY_RTTI[] = ".?AVMoveAbility@glaiel@@";
constexpr char PLAYER_BRAIN_RTTI[] = ".?AVPlayerBrain@glaiel@@";
constexpr char TARGET_FIELD[] = "target";
constexpr char LENIENCY_FIELD[] = "bonus_pathing_leniency";
constexpr int BRAIN_UPDATE_SLOT = 10;
constexpr int GET_PATH_SLOT = 18;
constexpr int GRID_GET_CALL = 3;
constexpr int COST_GRID_CALL = 8;
constexpr int TARGETING = 1;
constexpr int CONFIRMED = 2;
constexpr int RANGE_MODE_WATER = 2;
constexpr int GON_TYPE_INT = 2;
constexpr int BUDGET_PER_RANGE = 2;
constexpr int BLOCKED_COST = 0x4e1e;
constexpr uintptr_t BRAIN_CHARACTER_OFFSET = 0x38;
constexpr uintptr_t BRAIN_IS_DECIDING_OFFSET = 0x3d8;
constexpr uintptr_t BRAIN_ABILITY_OFFSET = 0x3e0;
constexpr uintptr_t BRAIN_STATE_OFFSET = 0x420;
constexpr uintptr_t CHARACTER_OBJECT_OFFSET = 0x60;
constexpr uintptr_t CHARACTER_IS_SEEING_STEALTH_OFFSET = 0xecf;
constexpr uintptr_t OBJECT_TILE_OFFSET = 0x48;
constexpr uintptr_t GRID_HOVER_OFFSET = 0x1a0;
constexpr uintptr_t ABILITY_GON_OFFSET = 0x28;
constexpr uintptr_t ABILITY_RANGE_MODE_OFFSET = 0xd4;
constexpr uintptr_t ABILITY_MAX_RANGE_OFFSET = 0xdc;
constexpr uintptr_t GON_INT_OFFSET = 0x50;

struct Tile
{
    int x;
    int y;

    bool operator==(const Tile& other) const { return x == other.x && y == other.y; }
};

struct PathVec
{
    uint32_t capacity;
    uint32_t size;
    Tile* data;
};

struct CostCell
{
    int enter;
    int exit;
    int danger;
};

struct CostGrid
{
    CostCell* data;
    uint32_t width;
    uint32_t height;
};

using Pathfind = PathVec* (*)(uintptr_t grid, PathVec* out, uintptr_t character, Tile begin, Tile end, int range, bool isWater);
using GridGet = uintptr_t (*)(uintptr_t component);
using CostGridBuild = CostGrid* (*)(uintptr_t grid, CostGrid* out, uintptr_t character, bool isWater);
using Update = void (*)(uintptr_t component);

static Pathfind pathfind_original;
static Update brain_update_original;
static GridGet grid_get;
static CostGridBuild cost_grid_build;
static uintptr_t moveAbilityVtable;
static uintptr_t drawingCharacter;
static std::vector<Tile> path;
static bool isDrawingEnabled;
static bool isTrapAware;

// The game frees path and cost buffers with its CRT, which allocates from the process heap.
static void* game_allocate(size_t size)
{
    return HeapAlloc(GetProcessHeap(), 0, size);
}

static void game_free(void* memory)
{
    if (memory) HeapFree(GetProcessHeap(), 0, memory);
}

static bool is_adjacent(Tile a, Tile b)
{
    return abs(a.x - b.x) + abs(a.y - b.y) == 1;
}

static bool is_water(uintptr_t ability)
{
    return *(int*)(ability + ABILITY_RANGE_MODE_OFFSET) == RANGE_MODE_WATER;
}

// The pathfinder's own limit: two cost points per tile of range, including the ability's path leniency.
static int budget_get(uintptr_t ability)
{
    auto leniency = game::gon_child(game::gon_child(*(uintptr_t*)(ability + ABILITY_GON_OFFSET), TARGET_FIELD), LENIENCY_FIELD);
    auto bonus = game::gon_type(leniency) == GON_TYPE_INT ? *(int*)(leniency + GON_INT_OFFSET) : 0;
    return BUDGET_PER_RANGE * (*(int*)(ability + ABILITY_MAX_RANGE_OFFSET) + bonus);
}

// Total cost of walking the tiles in order (each step costs leaving one tile plus entering the next), or -1 if blocked.
static int path_cost_get(uintptr_t grid, uintptr_t character, bool isWater, const std::vector<Tile>& tiles)
{
    CostGrid costs = {};
    cost_grid_build(grid, &costs, character, isWater);

    auto total = 0;
    for (size_t i = 1; i < tiles.size() && total >= 0; i++)
    {
        auto isInside = tiles[i].x >= 0 && tiles[i].y >= 0 && (uint32_t)tiles[i].x < costs.width && (uint32_t)tiles[i].y < costs.height;
        auto from = costs.data[tiles[i - 1].y * costs.width + tiles[i - 1].x];
        auto to = isInside ? costs.data[tiles[i].y * costs.width + tiles[i].x] : CostCell{ BLOCKED_COST, 0, 0 };
        total = to.enter >= BLOCKED_COST ? -1 : total + from.exit + to.enter;
    }

    game_free(costs.data);
    return total;
}

static void path_write(PathVec* out, const std::vector<Tile>& tiles)
{
    out->capacity = out->size = (uint32_t)tiles.size();
    out->data = (Tile*)game_allocate(std::max<size_t>(tiles.size(), 1) * sizeof(Tile));
    std::copy(tiles.begin(), tiles.end(), out->data);
}

// The drawn path, or the drawn path finished by the game's pathfinding from its end, for the drawing cat only.
static PathVec* path_find(uintptr_t grid, PathVec* out, uintptr_t character, Tile begin, Tile end, int range, bool isWater)
{
    auto isDrawn = character == drawingCharacter && path.size() > 1 && path.front() == begin;
    if (!isDrawn) return pathfind_original(grid, out, character, begin, end, range, isWater);

    auto drawnEnd = std::find(path.begin(), path.end(), end);
    if (drawnEnd != path.end())
    {
        path_write(out, std::vector<Tile>(path.begin() + 1, drawnEnd + 1));
        return out;
    }

    auto spent = path_cost_get(grid, character, isWater, path);
    PathVec rest = {};
    if (spent >= 0) pathfind_original(grid, &rest, character, path.back(), end, range - spent / BUDGET_PER_RANGE, isWater);
    if (!rest.size || rest.data[rest.size - 1].x != end.x || rest.data[rest.size - 1].y != end.y)
    {
        game_free(rest.data);
        return pathfind_original(grid, out, character, begin, end, range, isWater);
    }

    std::vector<Tile> tiles(path.begin() + 1, path.end());
    tiles.insert(tiles.end(), rest.data, rest.data + rest.size);
    game_free(rest.data);
    path_write(out, tiles);
    return out;
}

// Enemy traps only weigh on the paths of walkers that see stealth. With traps kept visible, the player's cat sees them
// for its own pathing, so its routes steer around them when its movement allows.
static PathVec* pathfind_hook(uintptr_t grid, PathVec* out, uintptr_t character, Tile begin, Tile end, int range, bool isWater)
{
    auto isSeeing = (uint8_t*)(character + CHARACTER_IS_SEEING_STEALTH_OFFSET);
    auto isPlayer = character && character == drawingCharacter;
    auto wasSeeing = isPlayer ? *isSeeing : 0;
    if (isPlayer && isTrapAware) *isSeeing = 1;

    auto result = path_find(grid, out, character, begin, end, range, isWater);

    static Tile lastEnd;
    if (isPlayer && !(end == lastEnd))
    {
        lastEnd = end;
        logger.write("path_drawing: begin %d,%d end %d,%d range %d drawn %d (%d,%d..%d,%d) result %u", begin.x, begin.y, end.x, end.y, range,
            (int)path.size(), path.empty() ? 0 : path.front().x, path.empty() ? 0 : path.front().y, path.empty() ? 0 : path.back().x,
            path.empty() ? 0 : path.back().y, result ? result->size : 0);
    }
    if (isPlayer) *isSeeing = wasSeeing;
    return result;
}

// Follows the cursor while Move is targeted: on the cat starts a drawing, an adjacent affordable tile extends it, a drawn
// tile cuts it back. Once the move is confirmed the drawing holds until the cat has moved. Every player cat has a brain,
// so only the deciding one, or the one that owns the drawing, may touch it.
static void path_track(uintptr_t brain)
{
    auto ability = *(uintptr_t*)(brain + BRAIN_ABILITY_OFFSET);
    auto state = *(int*)(brain + BRAIN_STATE_OFFSET);
    auto isDeciding = *(uint8_t*)(brain + BRAIN_IS_DECIDING_OFFSET);
    auto isMoveTargeting = isDeciding && ability && *(uintptr_t*)ability == moveAbilityVtable && (state == TARGETING || state == CONFIRMED);
    auto character = *(uintptr_t*)(brain + BRAIN_CHARACTER_OFFSET);
    auto object = character ? *(uintptr_t*)(character + CHARACTER_OBJECT_OFFSET) : 0;
    if (!object || (!isDeciding && character != drawingCharacter)) return;

    auto grid = grid_get(brain);
    if (!grid) return;

    auto cat = *(Tile*)(object + OBJECT_TILE_OFFSET);
    auto isStale = character != drawingCharacter || path.empty() || !(path.front() == cat);
    if (isStale && state != CONFIRMED)
    {
        drawingCharacter = character;
        path.clear();
    }

    if (!isMoveTargeting || !isDrawingEnabled)
    {
        if (state != CONFIRMED) path.clear();
        return;
    }
    if (state != TARGETING) return;

    auto hovered = *(Tile*)(grid + GRID_HOVER_OFFSET);
    if (hovered == cat || (path.empty() && is_adjacent(hovered, cat))) path = { cat };
    if (path.empty() || hovered == path.back()) return;

    auto drawn = std::find(path.begin(), path.end(), hovered);
    if (drawn != path.end())
    {
        path.erase(drawn + 1, path.end());
        return;
    }

    if (!is_adjacent(hovered, path.back())) return;

    path.push_back(hovered);
    auto cost = path_cost_get(grid, character, is_water(ability), path);
    if (cost < 0 || cost > budget_get(ability)) path.pop_back();
    logger.write("path_drawing: hover %d,%d cat %d,%d cost %d budget %d drawn %d", hovered.x, hovered.y, cat.x, cat.y, cost, budget_get(ability), (int)path.size());
}

static void brain_update_hook(uintptr_t brain)
{
    brain_update_original(brain);
    path_track(brain);
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("path_drawing: %s at %p, %s", name, target, MH_StatusToString(status));
}

void PathDrawing::load()
{
    isDrawingEnabled = settings.is_enabled("path_drawing");
    isTrapAware = settings.is_enabled("visible_traps");
    if (!(isDrawingEnabled || isTrapAware) || !game::is_loaded()) return;

    auto pathfind = image.function_find(PATHFIND_ANCHOR);
    auto getPath = (uintptr_t)image.vtable_slot_get(MOVE_ABILITY_RTTI, GET_PATH_SLOT);
    auto pathfindCall = getPath && pathfind ? image.call_site_find(getPath, pathfind) : 0;
    moveAbilityVtable = image.vtable_find(MOVE_ABILITY_RTTI);
    grid_get = pathfindCall ? (GridGet)image.call_find(pathfindCall, CallSide::BEFORE, GRID_GET_CALL) : nullptr;
    cost_grid_build = pathfind ? (CostGridBuild)image.call_find(pathfind, CallSide::AFTER, COST_GRID_CALL) : nullptr;
    logger.write("path_drawing: move vtable %p, grid getter %p, cost grid %p", (void*)moveAbilityVtable, (void*)grid_get, (void*)cost_grid_build);
    if (!moveAbilityVtable || !grid_get || !cost_grid_build) return;

    hook_create("advanced_pathfind", (void*)pathfind, (void*)pathfind_hook, (void**)&pathfind_original);
    hook_create("PlayerBrain update", image.vtable_slot_get(PLAYER_BRAIN_RTTI, BRAIN_UPDATE_SLOT), (void*)brain_update_hook, (void**)&brain_update_original);
}
