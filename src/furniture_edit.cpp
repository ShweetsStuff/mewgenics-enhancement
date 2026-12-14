#include "furniture_edit.hpp"
#include "clip.hpp"
#include "furniture_grid.hpp"
#include "game.hpp"
#include "house_select.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <string>
#include <vector>
#include <windows.h>

FurnitureEdit furnitureEdit;

using namespace house_select;

constexpr char CLICK_RTTI[] = ".?AVFurnitureClickHandler@glaiel@@";
constexpr char PIECE_RTTI[] = ".?AVFurniturePiece@glaiel@@";
constexpr char STORE_SOUND[] = "FurniturePiece_PlacedInDrawer";
constexpr char POOP_NAME[] = "poop";
constexpr char FURNISH_SYMBOL[] = "AutoFurnishButton";
constexpr char FURNISH_TITLE_KEY[] = "AUTO_FURNISH_BUTTON_LABEL";
constexpr char FURNISH_DESC_KEY[] = "AUTO_FURNISH_BUTTON_DESC";
constexpr char STAT_SYMBOL[] = "FurnishStatButton";
constexpr const char* STAT_KEYS[] = { "COMFORT", "STIMULATION", "APPEAL", "HEALTH", "EVOLUTION" };
constexpr const char* PRIORITY_KEYS[] = { "FURNITURE_FURNISH_NONE", "FURNITURE_FURNISH_HIGH", "FURNITURE_FURNISH_LOW" };
constexpr wchar_t STAT_TOKEN[] = L"{stat}";
constexpr char TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char TOOLTIP_ID[] = "auto_furnish";
constexpr char TITLE_FIELD[] = "itemname";
constexpr char DESC_FIELD[] = "desc";
constexpr char HOVER_SOUND[] = "InventorySortABCButton_Hover";
constexpr char CLICK_SOUND[] = "InventorySortABCButton_Click";
constexpr char PLACE_SOUND[] = "FurniturePiece_PlacedInRoom";
constexpr char DRAWER_ANCHOR[] = "FurniturePiece_PickedUpFromDrawer";
// movzx r13d, r8b then mov rdi, rdx then xor ebx, ebx: the start of the lookup of a furniture's value and stats by name.
constexpr char STATS_CODE[] = "\x45\x0f\xb6\xe8\x48\x8b\xfa\x33";
constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int COMPONENT_TYPE_SLOT = 1;
constexpr int UI_GET_CALL = 0;
constexpr int PIECE_FIND_CALL = 4;
constexpr int PICKUP_CALL = 7;
constexpr int CELL_EMPTY = 0;
constexpr int CELL_OPEN = 3;
constexpr int GRID_SIDE = 24;
constexpr double GRID_ORIGIN = 12.0;
constexpr int ROOM_FIND_CALL = 2;
constexpr int FIT_CALL = 3;
constexpr int PLACE_CALL = 4;
constexpr int PLACED_INSERT_CALL = 0;
constexpr int PIECE_CREATE_CALL = 1;
constexpr int ENTITY_CREATE_CALL = 2;
constexpr int CAMERAS_GET_CALL = 0;
constexpr int BUTTON_FRAME_UP = 0;
constexpr int BUTTON_FRAME_OVER = 1;
constexpr int BUTTON_FRAME_DOWN = 2;
constexpr int STAT_COUNT = 5;
constexpr int STATS_PER_ROW = 3;
constexpr int PRIORITY_COUNT = 3;
constexpr int HOVERED_NONE = -1;
constexpr int HOVERED_FURNISH = STAT_COUNT;
constexpr int KEY_LENGTH_MAX = 64;
constexpr uint8_t ITEM_IS_RARE_BIT = 0x02;
constexpr double STRIP_LEFT = -31.833333333333332;
constexpr double STRIP_Y = -9.85;
constexpr double BUTTON_X = 221.0;
constexpr double BUTTON_WIDTH = 150.0;
constexpr double BUTTON_HEIGHT = 30.0;
constexpr double STAT_X = 54.0;
constexpr double STAT_SPACING = 32.0;
constexpr double STAT_ROW_Y = 15.0;
constexpr double STAT_WIDTH = 28.0;
constexpr double STAT_HEIGHT = 28.0;
constexpr float HOVER_TINT = 0.2f;
constexpr double ROOM_ALPHA_MAX = 0.35;
constexpr double PRIORITY_WEIGHT = 1000.0;
constexpr int ICON_LAYER = 0x26;
constexpr int CELL_WALL_FIRST = 6;
constexpr int CELL_WALL_LAST = 8;
constexpr double PULSE_ALPHA_MIN = 0.35;
constexpr uintptr_t COMPONENT_IS_DEAD_OFFSET = 0xf;
constexpr uintptr_t SCENE_IS_DYING_OFFSET = 0x4b0;
constexpr uintptr_t UI_ITEM_COUNT_OFFSET = 0x4c;
constexpr uintptr_t UI_ITEMS_OFFSET = 0x50;
constexpr uintptr_t UI_IS_DIRTY_OFFSET = 0x58;
constexpr uintptr_t UI_SLIDER_OFFSET = 0x68;
constexpr uintptr_t UI_PANEL_OFFSET = 0x70;
constexpr uintptr_t UI_IS_OPEN_OFFSET = 0x78;
constexpr uintptr_t UI_PAGE_OFFSET = 0x7c;
constexpr uintptr_t UI_PLACED_OFFSET = 0x88;
constexpr uintptr_t SLIDER_TRANSFORM_OFFSET = 0x60;
constexpr uintptr_t PANEL_RENDERER_OFFSET = 0x38;
constexpr uintptr_t ROOM_CELLS_OFFSET = 0xe8;
constexpr uintptr_t ROOM_WIDTH_OFFSET = 0xf0;
constexpr uintptr_t ROOM_HEIGHT_OFFSET = 0xf4;
constexpr uintptr_t ITEM_FLAGS_OFFSET = 0x28;
constexpr uintptr_t STATS_OFFSET = 0x28;
constexpr uintptr_t PIECE_ROOM_OFFSET = 0x48;
constexpr uintptr_t ROOM_TRANSFORM_OFFSET = 0x38;
constexpr uintptr_t PIECE_TRANSFORM_OFFSET = 0x38;
constexpr uintptr_t PIECE_CELLS_OFFSET = 0x50;
constexpr uintptr_t PIECE_RENDERER_OFFSET = 0x40;
constexpr uintptr_t PIECE_IS_HELD_OFFSET = 0x2f0;
constexpr uintptr_t PIECE_IS_CARRIED_OFFSET = 0x2f1;
constexpr uintptr_t PIECE_IS_LOOSE_OFFSET = 0x2f3;
constexpr uintptr_t PIECE_STACKED_COUNT_OFFSET = 0x30c;
constexpr uintptr_t PIECE_STACKED_OFFSET = 0x310;
constexpr uintptr_t PIECE_ITEM_OFFSET = 0x318;
constexpr uintptr_t ITEM_NAME_OFFSET = 0x8;
constexpr uintptr_t CAMERA_Y_SIGN_OFFSET = 0x170;

// The cameras drawing a layer. The cursor getter then writes the cursor's world position over it.
struct Cameras
{
    int unknown;
    int count;
    uintptr_t* list;
};

// What auto furnish does with a stat. Their order is the order of the stat button's frames for one stat.
enum class Priority
{
    NONE,
    HIGH,
    LOW
};

// Auto furnish: its buttons on the furniture menu, which of them is hovered, the tint over the room under the cursor,
// and whether a room is being picked.
struct Furnish
{
    std::vector<uintptr_t> roomTints;
    uintptr_t button;
    uintptr_t statButtons[STAT_COUNT];
    int hovered = HOVERED_NONE;
    bool isArmed;
};

// Stored furniture that suits the room's goal, with how much it does.
struct Candidate
{
    uintptr_t item;
    double score;
};

using Update = void (*)(uintptr_t component);
using UiGet = uintptr_t (*)(uintptr_t component);
using PieceFind = uintptr_t (*)(uintptr_t handler, Point* cursor, int isStrict);
using Pickup = void (*)(uintptr_t piece, Point* cursor);
using MenuHoveredGet = bool (*)(uintptr_t ui);
using RoomFind = uintptr_t (*)(uintptr_t component, Point* point);
using TypeGet = uint64_t (*)();
using CamerasGet = void (*)(Cameras* cameras, uintptr_t renderer, int layer);
using StatsGet = uintptr_t (*)(uintptr_t unused, MsvcString* name, char isRare);
using EntityCreate = uintptr_t (*)(uintptr_t scene);
using PieceCreate = uintptr_t (*)(uintptr_t scene, uintptr_t entity, uint64_t* item);
using PlacedInsert = void (*)(uintptr_t placed, void* result, uint64_t* item);
using Fit = bool (*)(uintptr_t piece, uintptr_t room, char isLoose);
using Place = void (*)(uintptr_t piece, uintptr_t room);
using Layout = void (*)(uintptr_t ui, int page);

static Update click_original;
static Pickup pickup;
static Pickup pickup_original;
static UiGet ui_get;
static PieceFind piece_find;
static PieceFind piece_find_original;
static MenuHoveredGet is_menu_hovered;
static RoomFind room_find;
static TypeGet piece_type_get;
static CamerasGet cameras_get;
static StatsGet stats_get;
static EntityCreate entity_create;
static PieceCreate piece_create;
static PlacedInsert placed_insert;
static Fit fit;
static Place place;
static Furnish furnish;
static Priority priorities[STAT_COUNT];
static std::vector<uintptr_t> selection;
static std::vector<uintptr_t> tinted;
static std::vector<Box> outlines;
static Box dragBox;
static uintptr_t boxHandler;
static Point boxStart;
static bool isBoxing;
static bool isFurnishEnabled;
static bool isSelectEnabled;
static bool isStoreEnabled;

// Poop is cleaned by a pick up, so it is neither selected nor stored.
static bool is_poop(uintptr_t piece)
{
    auto item = *(uintptr_t*)(piece + PIECE_ITEM_OFFSET);
    return !item || !strcmp(game::text_get(*(MsvcString*)(item + ITEM_NAME_OFFSET)), POOP_NAME);
}

static bool is_selected(uintptr_t piece)
{
    return std::find(selection.begin(), selection.end(), piece) != selection.end();
}

static bool is_cell_filled(uint8_t cell)
{
    return cell != CELL_EMPTY && cell != CELL_OPEN;
}

// Whether a world point lies on one of the piece's own grid cells. A piece's grid is 24 cells a side around its origin.
// Open cells are room the piece leaves for others, as above a table. A piece's rotation is left out.
static bool is_on_cell(uintptr_t piece, Point point)
{
    auto transform = *(uintptr_t*)(piece + PIECE_TRANSFORM_OFFSET);
    auto cells = *(uint8_t**)(piece + PIECE_CELLS_OFFSET);
    auto scaleX = transform_field(transform, TRANSFORM_SCALE_OFFSET) * transform_field(transform, TRANSFORM_UNIT_OFFSET);
    auto scaleY = transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * transform_field(transform, TRANSFORM_UNIT_OFFSET + sizeof(double));
    auto x = std::floor((point.x - transform_field(transform, TRANSFORM_POSITION_OFFSET)) / scaleX + GRID_ORIGIN);
    auto y = std::floor((point.y - transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double))) / scaleY + GRID_ORIGIN);
    if (!cells || !(x >= 0 && x < GRID_SIDE && y >= 0 && y < GRID_SIDE)) return false;

    return is_cell_filled(cells[(int)x + (int)y * GRID_SIDE]);
}

// The game also takes a click inside a piece's bounding box, or up to a cell outside it. Here a piece is hit only on
// its own cells, so the game's pick is kept when the cursor is on one, and otherwise any piece under the cursor is.
// A piece without cells keeps the game's reach, so it can still be clicked.
static uintptr_t piece_find_hook(uintptr_t handler, Point* cursor, int isStrict)
{
    auto found = piece_find_original(handler, cursor, isStrict);
    if (!found || isStrict || is_on_cell(found, *cursor)) return found;

    auto cells = *(uint8_t**)(found + PIECE_CELLS_OFFSET);
    if (!cells || std::none_of(cells, cells + GRID_SIDE * GRID_SIDE, is_cell_filled)) return found;
    if (is_menu_hovered(ui_get(handler))) return 0;

    auto pieces = game::components_get(*(uintptr_t*)(handler + COMPONENT_SCENE_OFFSET), piece_type_get());
    auto piece = std::find_if(pieces.components, pieces.components + pieces.count, [&](uintptr_t each) { return is_on_cell(each, *cursor); });
    return piece != pieces.components + pieces.count ? *piece : 0;
}

// A piece's extents in the world: the span of its filled cells, through its transform. Its rotation is left out.
static Bounds piece_bounds_get(uintptr_t piece)
{
    auto transform = *(uintptr_t*)(piece + PIECE_TRANSFORM_OFFSET);
    auto cells = *(uint8_t**)(piece + PIECE_CELLS_OFFSET);
    auto x = transform_field(transform, TRANSFORM_POSITION_OFFSET);
    auto y = transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double));
    auto scaleX = transform_field(transform, TRANSFORM_SCALE_OFFSET) * transform_field(transform, TRANSFORM_UNIT_OFFSET);
    auto scaleY = transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * transform_field(transform, TRANSFORM_UNIT_OFFSET + sizeof(double));
    Bounds local = { GRID_SIDE, 0.0, GRID_SIDE, 0.0 };

    for (auto i = 0; cells && i < GRID_SIDE * GRID_SIDE; i++)
    {
        if (!is_cell_filled(cells[i])) continue;

        local = { std::min(local.left, (double)(i % GRID_SIDE)), std::max(local.right, i % GRID_SIDE + 1.0),
            std::min(local.top, (double)(i / GRID_SIDE)), std::max(local.bottom, i / GRID_SIDE + 1.0) };
    }
    if (local.left > local.right) return { x, x, y, y };

    auto [left, right] = std::minmax({ x + scaleX * (local.left - GRID_ORIGIN), x + scaleX * (local.right - GRID_ORIGIN) });
    auto [top, bottom] = std::minmax({ y + scaleY * (local.top - GRID_ORIGIN), y + scaleY * (local.bottom - GRID_ORIGIN) });
    return { left, right, top, bottom };
}

// Every selected piece wears a white outline around its cells and a white tint, which breathe together so the piece
// stands apart from the walls. The outlines follow their pieces, so they travel with a dragged selection.
// A piece that left the selection gets its colours back, if it still exists.
static void selection_show(uintptr_t handler, ComponentList pieces)
{
    for (; outlines.size() > selection.size(); outlines.pop_back())
        box_hide(outlines.back());
    outlines.resize(selection.size());

    for (auto piece : tinted)
        if (!is_selected(piece) && std::find(pieces.components, pieces.components + pieces.count, piece) != pieces.components + pieces.count) tint_set(*(uintptr_t*)(piece + PIECE_RENDERER_OFFSET), 0.0f);
    tinted = selection;

    auto swing = pulse_get();
    auto alpha = PULSE_ALPHA_MIN + (OPAQUE_ALPHA - PULSE_ALPHA_MIN) * swing;
    for (size_t i = 0; i < selection.size(); i++)
    {
        box_show(handler, outlines[i], piece_bounds_get(selection[i]), alpha);
        tint_set(*(uintptr_t*)(selection[i] + PIECE_RENDERER_OFFSET), TINT_MAX * (float)swing);
    }
}

// The box grows outward to whole cells of the room it starts in, whose grid every room of the house shares.
static Bounds box_snap(uintptr_t handler, Point from, Point to)
{
    auto [left, right] = std::minmax({ from.x, to.x });
    auto [top, bottom] = std::minmax({ from.y, to.y });
    auto room = room_find(handler, &from);
    if (!room) room = room_find(handler, &to);
    if (!room) return { left, right, top, bottom };

    auto transform = *(uintptr_t*)(room + ROOM_TRANSFORM_OFFSET);
    auto x = transform_field(transform, TRANSFORM_POSITION_OFFSET);
    auto y = transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double));
    auto cellX = std::abs(transform_field(transform, TRANSFORM_SCALE_OFFSET) * transform_field(transform, TRANSFORM_UNIT_OFFSET));
    auto cellY = std::abs(transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * transform_field(transform, TRANSFORM_UNIT_OFFSET + sizeof(double)));
    if (!(cellX > 0.0) || !(cellY > 0.0)) return { left, right, top, bottom };

    return { x + std::floor((left - x) / cellX) * cellX, x + std::ceil((right - x) / cellX) * cellX,
        y + std::floor((top - y) / cellY) * cellY, y + std::ceil((bottom - y) / cellY) * cellY };
}

// Holding the left button on empty floor drags out a box, and the pieces wholly inside it become the selection.
// A press anywhere else leaves the selection to the pick up, which clears it unless it lands on a selected piece.
static void select_update(uintptr_t handler, uintptr_t ui, ComponentList pieces, Point cursor)
{
    auto piecesEnd = pieces.components + pieces.count;
    std::erase_if(selection, [&](uintptr_t piece) { return std::find(pieces.components, piecesEnd, piece) == piecesEnd; });

    auto isOpen = ui && *(uint8_t*)(ui + UI_IS_OPEN_OFFSET);
    auto isHeld = std::any_of(pieces.components, piecesEnd, [](uintptr_t piece) { return *(uint8_t*)(piece + PIECE_IS_HELD_OFFSET); });
    if (!isOpen || isHeld || (isBoxing && !input::is_button_held(MouseButton::LEFT)))
    {
        box_hide(dragBox);
        isBoxing = false;
    }
    if (!isOpen) return selection.clear();

    auto isFree = !isHeld && !is_menu_hovered(ui) && !game::button_hovered_get(ui, true) && !piece_find(handler, &cursor, 0);
    if (input::is_button_pressed(MouseButton::LEFT) && isFree)
    {
        isBoxing = true;
        boxStart = cursor;
    }
    if (!isBoxing) return;

    auto [left, right, top, bottom] = box_snap(handler, boxStart, cursor);
    std::vector<uintptr_t> inside;

    for (auto piece = pieces.components; piece != piecesEnd; piece++)
    {
        auto bounds = piece_bounds_get(*piece);
        auto isInside = bounds.left >= left && bounds.right <= right && bounds.top >= top && bounds.bottom <= bottom;
        if (isInside && !is_poop(*piece)) inside.push_back(*piece);
    }

    selection = inside;
    box_show(handler, dragBox, { left, right, top, bottom }, OPAQUE_ALPHA);
}

// Picking up a selected piece picks up the whole selection, each piece keeping its place around the cursor, so the game
// drags and places them all. Lower pieces go first, so the game stacks what rests on them as it does for a single piece.
// Any other pick up ends the selection. While a room is being picked for auto furnish, nothing is picked up.
static void pickup_hook(uintptr_t piece, Point* cursor)
{
    if (furnish.isArmed) return;
    if (!is_selected(piece))
    {
        selection.clear();
        return pickup_original(piece, cursor);
    }

    auto ySign = *(int*)(camera_get(CAMERA_MAIN) + CAMERA_Y_SIGN_OFFSET);
    auto height_get = [&](uintptr_t picked) { return ySign * transform_field(*(uintptr_t*)(picked + PIECE_TRANSFORM_OFFSET), TRANSFORM_POSITION_OFFSET + sizeof(double)); };
    auto picked = selection;
    std::stable_sort(picked.begin(), picked.end(), [&](uintptr_t first, uintptr_t second) { return height_get(first) > height_get(second); });

    for (auto each : picked)
        if (!*(uint8_t*)(each + PIECE_IS_HELD_OFFSET) && !*(uint8_t*)(each + PIECE_IS_CARRIED_OFFSET)) pickup_original(each, cursor);
}

// Stores every held piece in the menu with what is stacked on it, the way the game sends furniture dropped there.
static void held_store(uintptr_t ui, ComponentList pieces)
{
    std::vector<uintptr_t> stored;
    std::vector<uintptr_t> items;

    for (auto held = pieces.components; held != pieces.components + pieces.count; held++)
    {
        if (!*(uint8_t*)(*held + PIECE_IS_HELD_OFFSET)) continue;

        auto stacked = *(uintptr_t**)(*held + PIECE_STACKED_OFFSET);
        auto& stackedCount = *(uint32_t*)(*held + PIECE_STACKED_COUNT_OFFSET);
        stored.push_back(*held);
        stored.insert(stored.end(), stacked, stacked + stackedCount);
        stackedCount = 0;
    }

    for (auto storedPiece : stored)
    {
        *(uint8_t*)(storedPiece + PIECE_IS_LOOSE_OFFSET) = 0;
        items.push_back(*(uintptr_t*)(storedPiece + PIECE_ITEM_OFFSET));
    }

    if (!items.empty()) furnitureGrid.items_store(ui, items);
    selection.clear();
    tinted.clear();
    for (auto storedPiece : stored)
        destroy(storedPiece);
}

// A right click on a placed piece stores it in the menu with everything stacked on it, and a selected piece takes the
// selection along. The game's own pick up gathers the stacks.
static void store_update(uintptr_t handler, uintptr_t ui, ComponentList pieces, Point cursor)
{
    auto is_held = [](uintptr_t piece) { return *(uint8_t*)(piece + PIECE_IS_HELD_OFFSET) != 0; };
    if (!ui || !*(uint8_t*)(ui + UI_IS_OPEN_OFFSET) || is_menu_hovered(ui) || std::any_of(pieces.components, pieces.components + pieces.count, is_held)) return;

    auto piece = piece_find(handler, &cursor, 0);
    if (!piece || is_poop(piece)) return;

    pickup(piece, &cursor);
    game::sound_play(piece, STORE_SOUND);
    held_store(ui, pieces);
}

// How well stored furniture suits the stat priorities. A stat set low takes only furniture that does not raise it.
// Stats set high or low decide the order, and the stats left alone break ties, higher first.
// With a stat set high, furniture must do some good on the set stats. With none set at all, it must on all together.
static bool is_candidate(uintptr_t item, double& score)
{
    MsvcString name;
    game::string_build(name, game::text_get(*(MsvcString*)(item + ITEM_NAME_OFFSET)));
    auto stats = (double*)(stats_get(0, &name, (*(uint8_t*)(item + ITEM_FLAGS_OFFSET) & ITEM_IS_RARE_BIT) != 0) + STATS_OFFSET);
    auto rest = 0.0;
    auto wanted = 0.0;
    auto isHighSet = false;
    auto isLowSet = false;

    for (auto i = 0; i < STAT_COUNT; i++)
    {
        switch (priorities[i])
        {
            case Priority::NONE:
                rest += stats[i];
                break;
            case Priority::HIGH:
                wanted += stats[i];
                isHighSet = true;
                break;
            case Priority::LOW:
                if (stats[i] > 0.0) return false;
                wanted -= stats[i];
                isLowSet = true;
                break;
        }
    }

    score = wanted * PRIORITY_WEIGHT + rest;
    return isHighSet ? wanted > 0.0 : isLowSet || rest > 0.0;
}

// Makes a piece of stored furniture and sets it on the first free spot of the room, trying the room's cells from the
// floor up and left to right. The piece's first filled cell goes on the tried cell, and the game's own fit test decides.
// A piece with no spot is unmade, and its furniture stays stored.
static bool is_piece_packed(uintptr_t ui, uintptr_t room, uintptr_t item, const std::vector<int>& rows)
{
    auto scene = *(uintptr_t*)(ui + COMPONENT_SCENE_OFFSET);
    auto id = *(uint64_t*)item;
    auto piece = *(uint8_t*)(scene + SCENE_IS_DYING_OFFSET) ? 0 : piece_create(scene, entity_create(scene), &id);
    if (!piece || *(uint8_t*)(piece + COMPONENT_IS_DEAD_OFFSET)) return false;

    auto cells = *(uint8_t**)(piece + PIECE_CELLS_OFFSET);
    auto cellsEnd = cells ? cells + GRID_SIDE * GRID_SIDE : cells;
    auto first = cells ? (int)(std::find_if(cells, cellsEnd, [](uint8_t cell) { return cell != CELL_EMPTY; }) - cells) : GRID_SIDE * GRID_SIDE;
    auto transform = *(uintptr_t*)(piece + PIECE_TRANSFORM_OFFSET);
    auto roomTransform = *(uintptr_t*)(room + ROOM_TRANSFORM_OFFSET);
    auto width = *(int*)(room + ROOM_WIDTH_OFFSET);

    for (auto axis = 0; axis < 2 && first < GRID_SIDE * GRID_SIDE; axis++)
    {
        auto offset = axis * sizeof(double);
        auto cell = (axis ? first / GRID_SIDE : first % GRID_SIDE) + 0.5 - GRID_ORIGIN;
        auto scale = transform_field(transform, TRANSFORM_SCALE_OFFSET + offset) * transform_field(transform, TRANSFORM_UNIT_OFFSET + offset);
        transform_field(transform, TRANSFORM_POSITION_OFFSET + offset) = -cell * scale;
    }

    auto baseX = transform_field(transform, TRANSFORM_POSITION_OFFSET);
    auto baseY = transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double));
    auto roomScaleX = transform_field(roomTransform, TRANSFORM_SCALE_OFFSET) * transform_field(roomTransform, TRANSFORM_UNIT_OFFSET);
    auto roomScaleY = transform_field(roomTransform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * transform_field(roomTransform, TRANSFORM_UNIT_OFFSET + sizeof(double));

    for (auto row : rows)
    {
        for (auto column = 0; column < width && first < GRID_SIDE * GRID_SIDE; column++)
        {
            transform_field(transform, TRANSFORM_POSITION_OFFSET) = baseX + transform_field(roomTransform, TRANSFORM_POSITION_OFFSET) + roomScaleX * (column + 0.5);
            transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double)) = baseY + transform_field(roomTransform, TRANSFORM_POSITION_OFFSET + sizeof(double)) + roomScaleY * (row + 0.5);
            if (!fit(piece, room, false)) continue;

            alignas(16) uint8_t result[2 * sizeof(uintptr_t)];
            place(piece, room);
            placed_insert(ui + UI_PLACED_OFFSET, result, &id);
            return true;
        }
    }

    destroy(piece);
    return false;
}

// Refurnishes a room. Everything in it but poop goes back to the menu, and then stored furniture is packed in, the best
// for the stat priorities first.
static void room_furnish(uintptr_t handler, uintptr_t ui, uintptr_t room, ComponentList pieces)
{
    Point origin = {};
    for (auto piece = pieces.components; piece != pieces.components + pieces.count; piece++)
        if (*(uintptr_t*)(*piece + PIECE_ROOM_OFFSET) == room && !is_poop(*piece)) pickup_original(*piece, &origin);
    held_store(ui, pieces);

    auto items = *(uintptr_t**)(ui + UI_ITEMS_OFFSET);
    std::vector<Candidate> candidates;
    for (auto i = 0; i < *(int*)(ui + UI_ITEM_COUNT_OFFSET); i++)
    {
        Candidate candidate = { items[i], 0.0 };
        if (is_candidate(items[i], candidate.score)) candidates.push_back(candidate);
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& first, const Candidate& second) { return first.score > second.score; });

    auto roomTransform = *(uintptr_t*)(room + ROOM_TRANSFORM_OFFSET);
    auto down = -*(int*)(camera_get(CAMERA_MAIN) + CAMERA_Y_SIGN_OFFSET) * transform_field(roomTransform, TRANSFORM_SCALE_OFFSET + sizeof(double)) *
        transform_field(roomTransform, TRANSFORM_UNIT_OFFSET + sizeof(double));
    std::vector<int> rows(*(int*)(room + ROOM_HEIGHT_OFFSET));
    std::iota(rows.begin(), rows.end(), 0);
    if (down < 0.0) std::reverse(rows.begin(), rows.end());

    auto packed = 0;
    for (auto& candidate : candidates)
        packed += is_piece_packed(ui, room, candidate.item, rows);

    *(uint8_t*)(ui + UI_IS_DIRTY_OFFSET) = true;
    ((Layout)furnitureGrid.layout_find())(ui, *(int*)(ui + UI_PAGE_OFFSET));
    if (packed) game::sound_play(handler, PLACE_SOUND);
}

// A hovered strip button's tooltip. A stat button names its stat and says what auto furnish does with it.
static void strip_tooltip_show(int hovered)
{
    if (!game::is_tooltip_ready()) return;

    char id[KEY_LENGTH_MAX];
    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    game::tooltip_build(info, TOOLTIP_CLIP);
    snprintf(id, sizeof(id), "%s_%d_%d", TOOLTIP_ID, hovered, hovered == HOVERED_FURNISH ? 0 : (int)priorities[hovered]);

    if (hovered == HOVERED_FURNISH)
    {
        game::tooltip_field_localize(info, TITLE_FIELD, FURNISH_TITLE_KEY);
        game::tooltip_field_localize(info, DESC_FIELD, FURNISH_DESC_KEY);
    }
    else
    {
        char statKey[KEY_LENGTH_MAX];
        MsvcString stat;
        MsvcString line;
        MsvcString desc;
        snprintf(statKey, sizeof(statKey), "KEYWORD_%s_NAME", STAT_KEYS[hovered]);
        game::wide_localize(stat, statKey);
        game::wide_localize(line, PRIORITY_KEYS[(int)priorities[hovered]]);

        std::wstring text = game::wide_text_get(line);
        auto token = text.find(STAT_TOKEN);
        if (token != std::wstring::npos) text.replace(token, std::size(STAT_TOKEN) - 1, game::wide_text_get(stat));
        game::wide_build(desc, text.c_str());
        game::wide_destroy(stat);
        game::wide_destroy(line);

        game::tooltip_field_localize(info, TITLE_FIELD, statKey);
        game::tooltip_field_set(info, DESC_FIELD, desc);
    }

    game::tooltip_show(id, info, TooltipLevel::MAIN);
}

// Auto furnish's buttons sit on the strip the grid leaves at the board's foot and ride the menu's slider. They are
// renderers of their own on the layer of the menu's icons, which lies over the board's, and are hit by the menu's cursor.
// The five stat buttons come first, three in a row over two centred under them, and a click steps one through no
// arrow, up and down. A click on Auto Furnish arms or disarms the room pick, and it breathes white while armed.
static void furnish_buttons_update(uintptr_t ui)
{
    auto scene = *(uintptr_t*)(ui + COMPONENT_SCENE_OFFSET);
    auto panelRenderer = *(uintptr_t*)(*(uintptr_t*)(ui + UI_PANEL_OFFSET) + PANEL_RENDERER_OFFSET);
    if (!furnish.button)
    {
        furnish.button = game::renderer_add(scene, game::entity_create(scene), FURNISH_SYMBOL);
        for (auto& button : furnish.statButtons)
            button = game::renderer_add(scene, game::entity_create(scene), STAT_SYMBOL);
    }

    Cameras cameras;
    cameras_get(&cameras, panelRenderer, *(int*)(panelRenderer + RENDERER_LAYER_OFFSET));
    auto camera = cameras.count ? cameras.list[0] : 0;
    auto renderScale = camera ? *(double*)(camera + CAMERA_RENDER_SCALE_OFFSET) : 0.0;
    if (!furnish.button || !(renderScale > 0.0)) return;

    auto cursor = *cursor_get(camera, &cameras);
    auto slider = *(uintptr_t*)(ui + UI_SLIDER_OFFSET);
    auto origin = *(Point*)(*(uintptr_t*)(slider + SLIDER_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET);
    auto isOpen = *(uint8_t*)(ui + UI_IS_OPEN_OFFSET) != 0;
    auto hovered = HOVERED_NONE;

    // Sets a button on the strip, by its middle and size in art pixels from the strip's left middle.
    auto button_place = [&](uintptr_t renderer, int index, Side area)
    {
        if (!renderer) return;

        Point center = { origin.x + STRIP_LEFT + area.x / renderScale, origin.y + STRIP_Y + area.y / renderScale };
        if (*(int*)(renderer + RENDERER_LAYER_OFFSET) != ICON_LAYER) renderer_layer_set(renderer, ICON_LAYER);
        *(Point*)(*(uintptr_t*)(renderer + RENDERER_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET) = center;
        if (isOpen && std::abs(cursor.x - center.x) <= area.width / 2 / renderScale && std::abs(cursor.y - center.y) <= area.height / 2 / renderScale) hovered = index;
    };

    button_place(furnish.button, HOVERED_FURNISH, { BUTTON_X, 0.0, BUTTON_WIDTH, BUTTON_HEIGHT });
    for (auto i = 0; i < STAT_COUNT; i++)
    {
        auto isTop = i < STATS_PER_ROW;
        auto inset = isTop ? 0.0 : (2 * STATS_PER_ROW - STAT_COUNT) * STAT_SPACING / 2;
        button_place(furnish.statButtons[i], i, { STAT_X + inset + i % STATS_PER_ROW * STAT_SPACING, isTop ? STAT_ROW_Y : -STAT_ROW_Y, STAT_WIDTH, STAT_HEIGHT });
    }

    auto isHeld = input::is_button_held(MouseButton::LEFT);
    auto isPressed = hovered != HOVERED_NONE && input::is_button_pressed(MouseButton::LEFT);
    if (isPressed && hovered == HOVERED_FURNISH) furnish.isArmed = !furnish.isArmed;
    if (isPressed && hovered != HOVERED_FURNISH) priorities[hovered] = (Priority)(((int)priorities[hovered] + 1) % PRIORITY_COUNT);
    if (isPressed) selection.clear();

    for (auto i = 0; i < STAT_COUNT; i++)
    {
        auto statClip = furnish.statButtons[i] ? clip::from_renderer(furnish.statButtons[i]) : 0;
        if (statClip) clip::go_to(statClip, i * PRIORITY_COUNT + (int)priorities[i]);
        if (furnish.statButtons[i]) tint_set(furnish.statButtons[i], hovered == i ? HOVER_TINT : 0.0f);
    }

    auto movieClip = clip::from_renderer(furnish.button);
    auto isFurnishHovered = hovered == HOVERED_FURNISH;
    if (movieClip) clip::go_to(movieClip, !isFurnishHovered ? BUTTON_FRAME_UP : (isHeld ? BUTTON_FRAME_DOWN : BUTTON_FRAME_OVER));
    tint_set(furnish.button, furnish.isArmed ? TINT_MAX * (float)pulse_get() : 0.0f);

    if (hovered != HOVERED_NONE && hovered != furnish.hovered) game::sound_play(furnish.button, HOVER_SOUND);
    if (isPressed) game::sound_play(furnish.button, CLICK_SOUND);
    furnish.hovered = hovered;
    if (hovered == HOVERED_NONE) return;

    game::cursor_point();
    strip_tooltip_show(hovered);
}

static void room_tint_hide()
{
    for (auto& square : furnish.roomTints)
        square_hide(square);
    furnish.roomTints.clear();
}

// Tints a room in its own shape: one white strip per run of cells that are not wall, row by row. The attic's rows
// narrow toward the roof, so its tint is a triangle.
static void room_tint_show(uintptr_t handler, uintptr_t room, double alpha)
{
    auto transform = *(uintptr_t*)(room + ROOM_TRANSFORM_OFFSET);
    auto cells = *(uint8_t**)(room + ROOM_CELLS_OFFSET);
    auto width = *(int*)(room + ROOM_WIDTH_OFFSET);
    auto x = transform_field(transform, TRANSFORM_POSITION_OFFSET);
    auto y = transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double));
    auto scaleX = transform_field(transform, TRANSFORM_SCALE_OFFSET) * transform_field(transform, TRANSFORM_UNIT_OFFSET);
    auto scaleY = transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * transform_field(transform, TRANSFORM_UNIT_OFFSET + sizeof(double));
    auto is_open = [&](int cell) { return (cells[cell] < CELL_WALL_FIRST || cells[cell] > CELL_WALL_LAST); };
    std::vector<Side> strips;

    for (auto row = 0; cells && row < *(int*)(room + ROOM_HEIGHT_OFFSET); row++)
    {
        for (auto column = 0; column < width; column++)
        {
            auto first = column;
            while (column < width && is_open(row * width + column))
                column++;
            if (column > first) strips.push_back({ x + scaleX * (first + column) / 2.0, y + scaleY * (row + 0.5), std::abs(scaleX) * (column - first), std::abs(scaleY) });
        }
    }

    for (; furnish.roomTints.size() > strips.size(); furnish.roomTints.pop_back())
        square_hide(furnish.roomTints.back());
    furnish.roomTints.resize(strips.size());
    for (size_t i = 0; i < strips.size(); i++)
        square_show(handler, furnish.roomTints[i], strips[i], alpha);
}

// While armed, the room under the cursor breathes white, and a left click refurnishes it. Any click off the strip's
// buttons ends the pick.
static void furnish_room_update(uintptr_t handler, uintptr_t ui, ComponentList pieces, Point cursor)
{
    auto isOpen = *(uint8_t*)(ui + UI_IS_OPEN_OFFSET) != 0;
    auto isStripHovered = furnish.hovered != HOVERED_NONE;
    auto room = isOpen && !isStripHovered && !is_menu_hovered(ui) ? room_find(handler, &cursor) : 0;
    auto isPressed = !isStripHovered && input::is_button_pressed(MouseButton::LEFT);
    if (room && isPressed) room_furnish(handler, ui, room, pieces);
    if (!isOpen || isPressed || input::is_button_pressed(MouseButton::RIGHT)) furnish.isArmed = false;

    if (room && furnish.isArmed) room_tint_show(handler, room, ROOM_ALPHA_MAX * pulse_get());
    else room_tint_hide();
}

// A new click handler means a new house scene, whose box borders, pieces and button went with the old one.
// While auto furnish is picking a room, selecting and storing wait.
static void click_hook(uintptr_t handler)
{
    if (handler != boxHandler)
    {
        dragBox = {};
        outlines.clear();
        selection.clear();
        tinted.clear();
        furnish = {};
        isBoxing = false;
        boxHandler = handler;
    }

    click_original(handler);

    auto ui = ui_get(handler);
    auto pieces = game::components_get(*(uintptr_t*)(handler + COMPONENT_SCENE_OFFSET), piece_type_get());
    Point cursor;
    cursor_get(camera_get(CAMERA_MAIN), &cursor);

    if (!ui) furnish.isArmed = false;
    auto wasArmed = furnish.isArmed;
    if (isFurnishEnabled && ui) furnish_buttons_update(ui);
    if (wasArmed && furnish.isArmed) furnish_room_update(handler, ui, pieces, cursor);
    else room_tint_hide();

    auto isPicking = wasArmed || furnish.isArmed;
    if (isSelectEnabled && !isPicking) select_update(handler, ui, pieces, cursor);
    if (isStoreEnabled && !isPicking && input::is_button_pressed(MouseButton::RIGHT)) store_update(handler, ui, pieces, cursor);
    if (isSelectEnabled) selection_show(handler, pieces);
}

static void hook_create(const char* name, uintptr_t target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook((void*)target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("furniture_edit: %s at %p, %s", name, (void*)target, MH_StatusToString(status));
}

void FurnitureEdit::load()
{
    isStoreEnabled = settings.is_enabled("furniture_store");
    isSelectEnabled = settings.is_enabled("furniture_select") && game::is_entity_ready();
    isFurnishEnabled = settings.is_enabled("furniture_furnish") && game::is_entity_ready();
    auto isExactEnabled = settings.is_enabled("furniture_click_exact");
    if (!isStoreEnabled && !isSelectEnabled && !isExactEnabled && !isFurnishEnabled) return;

    auto click = (uintptr_t)image.vtable_slot_get(CLICK_RTTI, COMPONENT_UPDATE_SLOT);
    auto pieceUpdate = (uintptr_t)image.vtable_slot_get(PIECE_RTTI, COMPONENT_UPDATE_SLOT);
    auto drop = furnitureGrid.drop_find();
    ui_get = click ? (UiGet)image.call_find(click, CallSide::AFTER, UI_GET_CALL) : nullptr;
    piece_find = click ? (PieceFind)image.call_find(click, CallSide::AFTER, PIECE_FIND_CALL) : nullptr;
    pickup = click ? (Pickup)image.call_find(click, CallSide::AFTER, PICKUP_CALL) : nullptr;

    auto dropSite = pieceUpdate && drop ? image.call_site_find(pieceUpdate, drop) : 0;
    auto uiGetSite = pieceUpdate && ui_get ? image.call_site_find(pieceUpdate, (uintptr_t)ui_get) : 0;
    is_menu_hovered = uiGetSite ? (MenuHoveredGet)image.call_find(uiGetSite, CallSide::AFTER) : nullptr;
    room_find = uiGetSite ? (RoomFind)image.call_find(uiGetSite, CallSide::AFTER, ROOM_FIND_CALL) : nullptr;
    piece_type_get = (TypeGet)image.vtable_slot_get(PIECE_RTTI, COMPONENT_TYPE_SLOT);
    logger.write("furniture_edit: ui %p, camera %p, cursor %p, piece %p, pickup %p, destroy %p, hovered %p", (void*)ui_get,
        (void*)camera_get, (void*)cursor_get, (void*)piece_find, (void*)pickup, (void*)destroy, (void*)is_menu_hovered);
    if (!ui_get || !camera_get || !cursor_get || !piece_find || !pickup || !destroy || !is_menu_hovered || !room_find || !piece_type_get) return;

    auto layout = furnitureGrid.layout_find();
    auto menuClick = image.function_find(DRAWER_ANCHOR);
    auto layoutSite = menuClick && layout ? image.call_site_find(menuClick, layout) : 0;
    placed_insert = layoutSite ? (PlacedInsert)image.call_find(layoutSite, CallSide::BEFORE, PLACED_INSERT_CALL) : nullptr;
    piece_create = layoutSite ? (PieceCreate)image.call_find(layoutSite, CallSide::BEFORE, PIECE_CREATE_CALL) : nullptr;
    entity_create = layoutSite ? (EntityCreate)image.call_find(layoutSite, CallSide::BEFORE, ENTITY_CREATE_CALL) : nullptr;
    fit = (Fit)image.call_find(dropSite, CallSide::AFTER, FIT_CALL);
    place = (Place)image.call_find(dropSite, CallSide::AFTER, PLACE_CALL);
    cameras_get = (CamerasGet)image.call_find(drop, CallSide::AFTER, CAMERAS_GET_CALL);
    stats_get = (StatsGet)image.function_find_code(STATS_CODE);
    logger.write("furniture_edit: insert %p, create %p, entity %p, fit %p, place %p, cameras %p, stats %p", (void*)placed_insert,
        (void*)piece_create, (void*)entity_create, (void*)fit, (void*)place, (void*)cameras_get, (void*)stats_get);
    isFurnishEnabled = isFurnishEnabled && placed_insert && piece_create && entity_create && fit && place && cameras_get && stats_get;

    if (isExactEnabled) hook_create("find", (uintptr_t)piece_find, (void*)piece_find_hook, (void**)&piece_find_original);
    if (isStoreEnabled || isSelectEnabled || isFurnishEnabled) hook_create("click", click, (void*)click_hook, (void**)&click_original);
    if (isSelectEnabled || isFurnishEnabled) hook_create("pickup", (uintptr_t)pickup, (void*)pickup_hook, (void**)&pickup_original);
}
