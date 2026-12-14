#include "furniture_grid.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>
#include <windows.h>

FurnitureGrid furnitureGrid;

constexpr char UI_RTTI[] = ".?AVFurnitureBuildingUI@glaiel@@";
constexpr char BUTTON_RTTI[] = ".?AVFurnitureMenuButton@glaiel@@";
constexpr char PAGE_RIGHT_NAME[] = "page_right";
constexpr char TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char TITLE_FIELD[] = "itemname";
constexpr char DESC_FIELD[] = "desc";
constexpr int KEY_LENGTH_MAX = 64;
constexpr int SORT_STAT = 5;
// mov [rbp+0x7f], rsi then cmp rcx, 0x15: the layout loop's end, one pass per icon of a page.
constexpr char LAYOUT_LOOP_END[] = "\x48\x89\x75\x7f\x48\x83\xf9\x15";
// imul ecx, [rsi+0x7c], 7 then the row and column sum: the drop handler turning the cursor into a list index.
constexpr char DROP_INDEX[] = "\x6b\x4e\x7c\x07\x03\xc8\x8d\x04";
// inc esi then mov edi, 5 then cmp esi, 10: the stat sort button stepping on to the next stat.
constexpr char STAT_CYCLE[] = "\xff\xc6\xbf\x05\x00\x00\x00\x83";
constexpr int LAYOUT_LOOP_BOUND = 7;
constexpr uint8_t LAYOUT_LOOP_PASSES = 0x7f;
constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int COMPONENT_TYPE_SLOT = 1;
constexpr int REBUILD_CALL = 0;
constexpr int BUTTON_GET_CALL = 0;
constexpr int CAMERAS_GET_CALL = 0;
constexpr int CURSOR_GET_CALL = 1;
constexpr int BUTTON_DISABLED = 4;
constexpr int COLUMNS_MIN = 3;
constexpr int COLUMNS_MAX = 7;
constexpr int ROWS_MIN = 7;
static_assert(COLUMNS_MAX * (ROWS_MIN * COLUMNS_MAX / COLUMNS_MIN) < LAYOUT_LOOP_PASSES);
constexpr double CELL_SIZE = 3.0;
constexpr double BOARD_LEFT = -30.333333333333332 - CELL_SIZE / 2;
constexpr double BOARD_TOP = 9.0 + CELL_SIZE / 2;
constexpr double BOARD_WIDTH = CELL_SIZE * COLUMNS_MIN;
constexpr double BOARD_HEIGHT = CELL_SIZE * ROWS_MIN;
constexpr double STRIP_HEIGHT = 2.0;
constexpr double PULSE_AMPLITUDE = 0.15;
constexpr double PULSE_DURATION = 400.0;
constexpr double PULSE_SWINGS = 2.0;
constexpr double TAU = 6.283185307179586;
constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
constexpr uintptr_t UI_SORT_COUNT_OFFSET = 0x3c;
constexpr uintptr_t UI_SORTS_OFFSET = 0x40;
constexpr uintptr_t UI_ITEM_COUNT_OFFSET = 0x4c;
constexpr uintptr_t UI_ITEMS_OFFSET = 0x50;
constexpr uintptr_t UI_SLIDER_OFFSET = 0x68;
constexpr uintptr_t UI_PANEL_OFFSET = 0x70;
constexpr uintptr_t UI_IS_OPEN_OFFSET = 0x78;
constexpr uintptr_t UI_PAGE_OFFSET = 0x7c;
constexpr uintptr_t SLIDER_TRANSFORM_OFFSET = 0x60;
constexpr uintptr_t SLIDER_FOLLOWERS_OFFSET = 0x70;
constexpr uintptr_t SLIDER_FOLLOWERS_END_OFFSET = 0x78;
constexpr uintptr_t PANEL_RENDERER_OFFSET = 0x38;
constexpr uintptr_t RENDERER_LAYER_OFFSET = 0x54;
constexpr uintptr_t BUTTON_TRANSFORM_OFFSET = 0x40;
constexpr uintptr_t BUTTON_ITEM_OFFSET = 0x48;
constexpr uintptr_t BUTTON_SLOT_OFFSET = 0x50;
constexpr uintptr_t BUTTON_STATE_OFFSET = 0x2f0;
constexpr uintptr_t TRANSFORM_POSITION_OFFSET = 0x80;
constexpr uintptr_t TRANSFORM_SCALE_OFFSET = 0x98;

// An icon the menu's slider carries along, with its place relative to the slider.
struct Follower
{
    uintptr_t transform;
    uintptr_t handle;
    double x;
    double y;
    uint64_t flags;
};

// The cameras drawing a layer. The cursor getter then writes the cursor's world position over it.
struct Cameras
{
    int unknown;
    int count;
    uintptr_t* list;
};

// Furniture handed back to the menu.
struct Drop
{
    int unknown;
    int count;
    uintptr_t* items;
};

struct Point
{
    double x;
    double y;
};

// A sort button with its text key stem and the sort it applies when clicked. The stat button's sorts run on from its own.
struct SortButton
{
    const char* name;
    const char* key;
    int sort;
};

constexpr SortButton SORT_BUTTONS[] = { { "sort_123", "TIME", 1 }, { "sort_abc", "NAME", 2 }, { "sort_value", "VALUE", 3 },
    { "sort_stat", "STAT", SORT_STAT } };
constexpr const char* STAT_KEYS[] = { "COMFORT", "STIMULATION", "APPEAL", "HEALTH", "EVOLUTION" };

using Update = void (*)(uintptr_t ui);
using Layout = void (*)(uintptr_t ui, int page);
using DropInsert = void (*)(uintptr_t ui, Drop* drop);
using ButtonGet = uintptr_t (*)(uintptr_t panel, MsvcString* name, bool isRegistered);
using CamerasGet = void (*)(Cameras* cameras, uintptr_t renderer, int layer);
using CursorGet = Point* (*)(uintptr_t camera, void* point);
using StatClick = void (*)(uintptr_t* closure);
using TypeGet = uint64_t (*)();

static Update update_original;
static Update rebuild;
static Update sort_apply;
static Update buttons_refresh;
static StatClick stat_click_original;
static Layout layout_original;
static DropInsert drop_original;
static ButtonGet button_get;
static CamerasGet cameras_get;
static CursorGet cursor_get;
static TypeGet button_type_get;
static std::vector<uint64_t> pulseItems;
static uint64_t pulseStart;
static int columns = COLUMNS_MIN;
static bool isGridEnabled;
static bool isStripReserved;
static bool isStoring;
static bool isTooltipEnabled;

static int rows_get()
{
    return (int)((BOARD_HEIGHT - (isStripReserved ? STRIP_HEIGHT : 0.0)) * columns / BOARD_WIDTH);
}

static double cell_get()
{
    return BOARD_WIDTH / columns;
}

static int page_last_get(uintptr_t ui)
{
    auto count = *(int*)(ui + UI_ITEM_COUNT_OFFSET);
    return count ? (count - 1) / (columns * rows_get()) : 0;
}

static bool is_pulsing(uint64_t item)
{
    return std::find(pulseItems.begin(), pulseItems.end(), item) != pulseItems.end();
}

// Furniture just put back swings in size around its icon's regular scale for a moment, then settles on it.
static void icons_pulse(uintptr_t ui)
{
    if (pulseItems.empty()) return;

    auto progress = (GetTickCount64() - pulseStart) / PULSE_DURATION;
    auto swing = progress < 1 ? PULSE_AMPLITUDE * (1 - progress) * std::sin(progress * PULSE_SWINGS * TAU) : 0;
    auto scale = (1 + swing) * COLUMNS_MIN / columns;
    auto buttons = game::components_get(*(uintptr_t*)(ui + COMPONENT_SCENE_OFFSET), button_type_get());

    for (uint32_t i = 0; i < buttons.count; i++)
    {
        auto button = buttons.components[i];
        if (!is_pulsing(*(uint64_t*)(button + BUTTON_ITEM_OFFSET))) continue;

        *(Point*)(*(uintptr_t*)(button + BUTTON_TRANSFORM_OFFSET) + TRANSFORM_SCALE_OFFSET) = { scale, scale };
    }

    if (progress >= 1) pulseItems.clear();
}

// Places and scales the shown page's icons. The game's own layout has just created them on its 3 column grid.
// Icons it made anew or just put back snap into place, and the rest glide there as the game eases them.
static void icons_place(uintptr_t ui, int itemFirst, int itemCount, size_t followersBefore)
{
    auto items = *(uintptr_t**)(ui + UI_ITEMS_OFFSET) + itemFirst;
    auto slider = *(uintptr_t*)(ui + UI_SLIDER_OFFSET);
    auto origin = (Point*)(*(uintptr_t*)(slider + SLIDER_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET);
    auto followers = *(Follower**)(slider + SLIDER_FOLLOWERS_OFFSET);
    auto followersEnd = *(Follower**)(slider + SLIDER_FOLLOWERS_END_OFFSET);
    auto buttons = game::components_get(*(uintptr_t*)(ui + COMPONENT_SCENE_OFFSET), button_type_get());
    auto cell = cell_get();
    auto scale = (double)COLUMNS_MIN / columns;

    for (uint32_t i = 0; i < buttons.count; i++)
    {
        auto button = buttons.components[i];
        auto item = *(uint64_t*)(button + BUTTON_ITEM_OFFSET);
        auto index = 0;
        while (index < itemCount && *(uint64_t*)items[index] != item)
            index++;
        if (index == itemCount) continue;

        auto transform = *(uintptr_t*)(button + BUTTON_TRANSFORM_OFFSET);
        Point slot = { BOARD_LEFT + (index % columns + 0.5) * cell, BOARD_TOP - (index / columns + 0.5) * cell };
        *(Point*)(button + BUTTON_SLOT_OFFSET) = slot;
        *(Point*)(transform + TRANSFORM_SCALE_OFFSET) = { scale, scale };

        for (auto follower = followers; follower != followersEnd; follower++)
        {
            if (follower->transform != transform) continue;

            follower->x = slot.x;
            follower->y = slot.y;
            if ((size_t)(follower - followers) >= followersBefore || is_pulsing(item))
                *(Point*)(transform + TRANSFORM_POSITION_OFFSET) = { origin->x + slot.x, origin->y + slot.y };
        }
    }
}

// The grid only grows while the menu is open, as the inventory's does. The game's layout then runs on just the
// shown page of the list, as its page 0, and the icons move from its grid to the grown one.
static void layout_hook(uintptr_t ui, int page)
{
    rebuild(ui);

    auto& items = *(uintptr_t**)(ui + UI_ITEMS_OFFSET);
    auto& count = *(int*)(ui + UI_ITEM_COUNT_OFFSET);
    while (columns < COLUMNS_MAX && columns * rows_get() < count)
        columns++;

    auto pageSize = columns * rows_get();
    page = std::clamp(page, 0, page_last_get(ui));
    *(int*)(ui + UI_PAGE_OFFSET) = page;

    auto slider = *(uintptr_t*)(ui + UI_SLIDER_OFFSET);
    auto followersBefore = *(Follower**)(slider + SLIDER_FOLLOWERS_END_OFFSET) - *(Follower**)(slider + SLIDER_FOLLOWERS_OFFSET);
    auto itemFirst = page * pageSize;
    auto itemCount = std::min(pageSize, count - itemFirst);
    auto countAll = count;

    items += itemFirst;
    count = itemCount;
    layout_original(ui, 0);
    items -= itemFirst;
    count = countAll;

    icons_place(ui, itemFirst, itemCount, followersBefore);
}

// The game's stat button steps from one stat to the next, always highest first. Here a click on a stat sorted highest
// first turns it lowest first, and the next click moves on, so the game's step is undone for that one click.
static void stat_click_hook(uintptr_t* closure)
{
    auto ui = *closure;
    auto top_get = [&]() -> int& { return (*(int**)(ui + UI_SORTS_OFFSET))[*(int*)(ui + UI_SORT_COUNT_OFFSET) - 1]; };
    auto before = top_get();
    stat_click_original(closure);
    if (before < SORT_STAT) return;

    top_get() = -before;
    sort_apply(ui);
    ((Layout)furnitureGrid.layout_find())(ui, *(int*)(ui + UI_PAGE_OFFSET));
    buttons_refresh(ui);
}

// A hovered sort button names what it sorts by and in which order. The order is the current one for the button last
// clicked, and otherwise the one a click gives. The game keeps past sorts as tie breakers, negated when reversed.
static void sort_tooltip_show(uintptr_t ui)
{
    auto hovered = game::is_tooltip_ready() ? game::button_hovered_get(ui, true) : 0;
    if (!hovered) return;

    auto sorts = *(int**)(ui + UI_SORTS_OFFSET);
    auto sortCount = *(int*)(ui + UI_SORT_COUNT_OFFSET);

    for (auto& sortButton : SORT_BUTTONS)
    {
        MsvcString name;
        game::string_build(name, sortButton.name);
        if (button_get(*(uintptr_t*)(ui + UI_PANEL_OFFSET), &name, true) != hovered) continue;

        auto isStat = sortButton.sort == SORT_STAT;
        auto sort = sortButton.sort;
        for (auto i = 0; i < sortCount; i++)
            if (isStat ? abs(sorts[i]) >= SORT_STAT : i == sortCount - 1 && abs(sorts[i]) == sort) sort = sorts[i];

        char id[KEY_LENGTH_MAX];
        char titleKey[KEY_LENGTH_MAX];
        char descKey[KEY_LENGTH_MAX];
        snprintf(id, sizeof(id), "furniture_sort_%d", sort);
        if (isStat) snprintf(titleKey, sizeof(titleKey), "KEYWORD_%s_NAME", STAT_KEYS[abs(sort) - SORT_STAT]);
        else snprintf(titleKey, sizeof(titleKey), "FURNITURE_SORT_%s_NAME", sortButton.key);
        snprintf(descKey, sizeof(descKey), "FURNITURE_SORT_%s%s_DESC", sortButton.key, sort < 0 ? "_REVERSE" : "");

        alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
        game::tooltip_build(info, TOOLTIP_CLIP);
        game::tooltip_field_localize(info, TITLE_FIELD, titleKey);
        game::tooltip_field_localize(info, DESC_FIELD, descKey);
        game::tooltip_show(id, info, TooltipLevel::MAIN);
    }
}

// The game enables the next page arrow by its own 21 icon pages, so the last page of the grown grid disables it again.
static void update_hook(uintptr_t ui)
{
    update_original(ui);

    auto isOpen = *(uint8_t*)(ui + UI_IS_OPEN_OFFSET);
    if (isTooltipEnabled && isOpen) sort_tooltip_show(ui);
    if (!isGridEnabled) return;

    if (!isOpen)
    {
        columns = COLUMNS_MIN;
        pulseItems.clear();
    }
    icons_pulse(ui);

    if (*(int*)(ui + UI_PAGE_OFFSET) < page_last_get(ui)) return;

    MsvcString name;
    game::string_build(name, PAGE_RIGHT_NAME);
    auto button = button_get(*(uintptr_t*)(ui + UI_PANEL_OFFSET), &name, true);
    if (button) *(int*)(button + BUTTON_STATE_OFFSET) = BUTTON_DISABLED;
}

// Furniture dropped on the menu goes into the list at the cursor. The game picks that spot on its 3 column grid, so
// the dropped block then moves to the spot under the cursor on the grown one. Its icons appear there at once and pulse.
// Furniture stored by a right click goes to the list's end.
static void drop_hook(uintptr_t ui, Drop* drop)
{
    auto dropCount = drop->count;
    auto itemFirst = dropCount ? drop->items[0] : 0;
    drop_original(ui, drop);

    auto items = *(uintptr_t**)(ui + UI_ITEMS_OFFSET);
    auto count = *(int*)(ui + UI_ITEM_COUNT_OFFSET);
    auto from = (int)(std::find(items, items + count, itemFirst) - items);
    if (!dropCount || from + dropCount > count) return;

    auto renderer = *(uintptr_t*)(*(uintptr_t*)(ui + UI_PANEL_OFFSET) + PANEL_RENDERER_OFFSET);
    Cameras cameras;
    cameras_get(&cameras, renderer, *(int*)(renderer + RENDERER_LAYER_OFFSET));
    auto cursor = *cursor_get(cameras.count ? cameras.list[0] : 0, &cameras);

    auto slider = *(uintptr_t*)(ui + UI_SLIDER_OFFSET);
    auto origin = (Point*)(*(uintptr_t*)(slider + SLIDER_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET);
    auto column = std::clamp((int)std::floor((cursor.x - origin->x - BOARD_LEFT) / cell_get()), 0, columns - 1);
    auto row = std::clamp((int)std::floor((BOARD_TOP - (cursor.y - origin->y)) / cell_get()), 0, rows_get());
    auto page = *(int*)(ui + UI_PAGE_OFFSET);
    auto to = isStoring ? count - dropCount : std::clamp((page * rows_get() + row) * columns + column, 0, count - dropCount);

    if (to < from) std::rotate(items + to, items + from, items + from + dropCount);
    else std::rotate(items + from, items + from + dropCount, items + to + dropCount);

    pulseItems.clear();
    for (auto item = items + to; item != items + to + dropCount; item++)
        pulseItems.push_back(*(uint64_t*)*item);
    pulseStart = GetTickCount64();

    layout_hook(ui, page);
}

// Puts furniture at the end of the menu's list, through the game's own drop.
void FurnitureGrid::items_store(uintptr_t ui, std::vector<uintptr_t>& items)
{
    Drop drop = { (int)items.size(), (int)items.size(), items.data() };
    isStoring = true;
    ((DropInsert)drop_find())(ui, &drop);
    isStoring = false;
}

uintptr_t FurnitureGrid::layout_find()
{
    if (!layout) layout = image.function_find_code(LAYOUT_LOOP_END);
    return layout;
}

uintptr_t FurnitureGrid::drop_find()
{
    if (!dropInsert) dropInsert = image.function_find_code(DROP_INDEX);
    return dropInsert;
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("furniture_grid: %s at %p, %s", name, target, MH_StatusToString(status));
}

void FurnitureGrid::load()
{
    isGridEnabled = settings.is_enabled("furniture_grid");
    isTooltipEnabled = settings.is_enabled("furniture_sort_tooltips");
    isStripReserved = settings.is_enabled("furniture_furnish");
    auto isLowestEnabled = settings.is_enabled("furniture_sort_lowest");
    if (!isGridEnabled && !isTooltipEnabled && !isLowestEnabled) return;

    auto update = image.vtable_slot_get(UI_RTTI, COMPONENT_UPDATE_SLOT);
    auto layout = layout_find();
    auto drop = drop_find();
    auto loopEnd = image.immediate_find_in(LAYOUT_LOOP_END, (void*)layout);
    auto pageRight = image.reference_find_in(PAGE_RIGHT_NAME, update);

    rebuild = layout ? (Update)image.call_find(layout, CallSide::AFTER, REBUILD_CALL) : nullptr;
    button_get = pageRight ? (ButtonGet)image.call_find(pageRight, CallSide::AFTER, BUTTON_GET_CALL) : nullptr;
    cameras_get = drop ? (CamerasGet)image.call_find(drop, CallSide::AFTER, CAMERAS_GET_CALL) : nullptr;
    cursor_get = drop ? (CursorGet)image.call_find(drop, CallSide::AFTER, CURSOR_GET_CALL) : nullptr;
    button_type_get = (TypeGet)image.vtable_slot_get(BUTTON_RTTI, COMPONENT_TYPE_SLOT);
    logger.write("furniture_grid: rebuild %p, button %p, cameras %p, cursor %p, type %p", (void*)rebuild, (void*)button_get,
        (void*)cameras_get, (void*)cursor_get, (void*)button_type_get);

    auto statClick = isLowestEnabled ? image.function_find_code(STAT_CYCLE) : 0;
    auto statLayout = statClick && layout ? image.call_site_find(statClick, layout) : 0;
    sort_apply = statLayout ? (Update)image.call_find(statLayout, CallSide::BEFORE) : nullptr;
    buttons_refresh = statLayout ? (Update)image.jump_find(statLayout) : nullptr;
    if (sort_apply && buttons_refresh) hook_create("stat click", (void*)statClick, (void*)stat_click_hook, (void**)&stat_click_original);
    if (!button_get) return;

    isGridEnabled = isGridEnabled && rebuild && cameras_get && cursor_get && button_type_get && loopEnd;
    hook_create("update", update, (void*)update_hook, (void**)&update_original);
    if (!isGridEnabled) return;

    DWORD protection;
    auto bound = (uint8_t*)(loopEnd + LAYOUT_LOOP_BOUND);
    VirtualProtect(bound, 1, PAGE_EXECUTE_READWRITE, &protection);
    *bound = LAYOUT_LOOP_PASSES;
    VirtualProtect(bound, 1, protection, &protection);

    hook_create("layout", (void*)layout, (void*)layout_hook, (void**)&layout_original);
    hook_create("drop", (void*)drop, (void*)drop_hook, (void**)&drop_original);
}
