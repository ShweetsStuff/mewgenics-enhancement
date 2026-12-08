#include "item_sets.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

ItemSets itemSets;

constexpr char CURSED_ANCHOR[] = "ITEM_TOOLTIP_ADDITION_CURSED";
constexpr char SUB_TOOLTIP_ANCHOR[] = "sb_";
constexpr char ACTIVE_SETS_ANCHOR[] = "pieces_required";
constexpr char ITEM_BOX_RTTI[] = ".?AVInventoryItemBox@glaiel@@";
constexpr char SUB_TOOLTIP_CLIP[] = "KeywordTooltip";
constexpr char TITLE_FIELD[] = "itemname";
constexpr char DESC_FIELD[] = "desc";
constexpr char STACKS_FIELD[] = "stacks";
constexpr char ICON_CHILD[] = "status";
constexpr int ICON_FRAME_ARMOR = 78;
constexpr double SUB_TOOLTIP_DELAY = 0.5;
constexpr char SET_FIELD[] = "set";
constexpr char REQUIRED_FIELD[] = "pieces_required";
constexpr char HIDDEN_FIELD[] = "hidden";
constexpr char SET_WILDCARD[] = "*";
constexpr wchar_t TITLE_SEPARATOR[] = L" ";
constexpr int ITEM_BOX_UPDATE_SLOT = 11;
constexpr int SET_BONUS_TOOLTIP_CALL = 9;
constexpr int SETS_MAX = 8;
constexpr int KEY_LENGTH_MAX = 64;
constexpr int REQUIRED_DEFAULT = 3;
constexpr int GON_TYPE_MISSING = 0;
constexpr int GON_TYPE_INT = 2;
constexpr int GON_TYPE_ARRAY = 4;
constexpr int GON_TYPE_BOOL = 5;
constexpr size_t PASSIVE_MODS_SIZE = 0x40;
constexpr uintptr_t GON_SIZE = 0xb0;
constexpr uintptr_t GON_CHILDREN_BEGIN_OFFSET = 0x38;
constexpr uintptr_t GON_CHILDREN_END_OFFSET = 0x40;
constexpr uintptr_t GON_INT_OFFSET = 0x50;
constexpr uintptr_t GON_BOOL_OFFSET = 0x60;
constexpr uintptr_t GON_TEXT_OFFSET = 0x68;
constexpr uintptr_t DATABASE_ITEMS_OFFSET = 0x5b8;
constexpr uintptr_t DATABASE_SETS_OFFSET = 0x668;
constexpr uintptr_t EQUIPMENT_ID_OFFSET = 0x8;
constexpr uintptr_t ITEM_BOX_SCREEN_OFFSET = 0x38;
constexpr uintptr_t SCREEN_CAT_ID_OFFSET = 0x108;
constexpr uintptr_t DIRECTOR_CATS_OFFSET = 0x598;
constexpr uintptr_t CAT_EQUIPMENT_OFFSET = 0x9b0;
constexpr uintptr_t PASSIVE_MODS_SET_BONUS_OFFSET = 0x18;
constexpr uintptr_t SET_COUNT_SIZE = 0x28;
constexpr uintptr_t SET_COUNT_VALUE_OFFSET = 0x20;

struct Vector
{
    uintptr_t first;
    uintptr_t last;
    uintptr_t end;
};

struct SetProgress
{
    int count;
    int needed;
    bool isCatKnown;
};

using Update = void (*)(uintptr_t component);
using Tooltip = uintptr_t (*)(uintptr_t database, MsvcString* text, uintptr_t equipment);
using InventoryTooltip = void (*)(uintptr_t equipment, Vector* setsShown);
using SetBonusTooltip = MsvcString* (*)(uintptr_t database, MsvcString* out, MsvcString* setKey);
using CountSets = Vector* (*)(uintptr_t equipment, Vector* out);
using PassiveMods = uint8_t* (*)(uintptr_t cat, uint8_t* out);
using CatGet = uintptr_t (*)(uintptr_t cats, int64_t id);

static Update item_box_update_original;
static Tooltip tooltip_original;
static InventoryTooltip inventory_tooltip_original;
static SetBonusTooltip set_bonus_tooltip;
static CountSets count_sets;
static PassiveMods passive_mods;
static CatGet cat_get;
static uintptr_t database;
static uintptr_t currentItemBox;

// Collects the item's set names. "set" may be one name or a list, and "*" (counts toward any set) is not a set itself.
static int sets_get(uintptr_t equipment, const char** names)
{
    auto item = game::gon_child(database + DATABASE_ITEMS_OFFSET, game::text_get(*(MsvcString*)(equipment + EQUIPMENT_ID_OFFSET)));
    auto set = game::gon_child(item, SET_FIELD);
    auto type = game::gon_type(set);
    auto count = 0;
    if (type == GON_TYPE_MISSING) return 0;

    auto first = type == GON_TYPE_ARRAY ? *(uintptr_t*)(set + GON_CHILDREN_BEGIN_OFFSET) : set;
    auto last = type == GON_TYPE_ARRAY ? *(uintptr_t*)(set + GON_CHILDREN_END_OFFSET) : set + GON_SIZE;
    for (auto node = first; node < last && count < SETS_MAX; node += GON_SIZE)
    {
        auto name = game::text_get(*(MsvcString*)(node + GON_TEXT_OFFSET));
        if (strcmp(name, SET_WILDCARD)) names[count++] = name;
    }

    return count;
}

static uintptr_t selected_cat_get()
{
    auto director = game::director_get();
    if (!currentItemBox || !director) return 0;

    auto screen = *(uintptr_t*)(currentItemBox + ITEM_BOX_SCREEN_OFFSET);
    return screen ? cat_get(*(uintptr_t*)(director + DIRECTOR_CATS_OFFSET), *(int64_t*)(screen + SCREEN_CAT_ID_OFFSET)) : 0;
}

static int equipped_count_get(uintptr_t cat, const char* setName)
{
    Vector counts = {};
    count_sets(cat + CAT_EQUIPMENT_OFFSET, &counts);

    auto count = 0;
    for (auto entry = counts.first; entry < counts.last; entry += SET_COUNT_SIZE)
    {
        if (!strcmp(game::text_get(*(MsvcString*)entry), setName)) count = *(int*)(entry + SET_COUNT_VALUE_OFFSET);
        game::string_destroy(*(MsvcString*)entry);
    }

    game::memory_free((void*)counts.first);
    return count;
}

// Same rule as the game's set activation: pieces_required, less the cat's set-bonus passives unless the set is hidden.
static SetProgress progress_get(const char* setName)
{
    auto set = game::gon_child(database + DATABASE_SETS_OFFSET, setName);
    auto required = game::gon_child(set, REQUIRED_FIELD);
    auto hidden = game::gon_child(set, HIDDEN_FIELD);
    auto isHidden = game::gon_type(hidden) == GON_TYPE_BOOL && *(uint8_t*)(hidden + GON_BOOL_OFFSET);
    SetProgress progress = { .needed = game::gon_type(required) == GON_TYPE_INT ? *(int*)(required + GON_INT_OFFSET) : REQUIRED_DEFAULT };

    auto cat = selected_cat_get();
    if (!cat) return progress;

    alignas(16) uint8_t mods[PASSIVE_MODS_SIZE] = {};
    passive_mods(cat, mods);
    auto setBonusBonus = isHidden ? 0 : *(int*)(mods + PASSIVE_MODS_SET_BONUS_OFFSET);
    return { .count = equipped_count_get(cat, setName), .needed = std::max(1, progress.needed - setBonusBonus), .isCatKnown = true };
}

static void set_key_build(char* key, const char* setName)
{
    auto length = snprintf(key, KEY_LENGTH_MAX, "ITEM_SET_%s", setName);
    std::transform(key, key + std::min(length, KEY_LENGTH_MAX - 1), key, [](char c) { return (char)toupper((unsigned char)c); });
}

static std::wstring number_text(int value)
{
    std::wstring text;
    do text.insert(text.begin(), (wchar_t)(L'0' + value % 10));
    while (value /= 10);
    return text;
}

// "Medical Set (0/3)" with a cat in context, "Medical Set (3)" without.
static void title_set(uint8_t* info, const char* key, const char* setName)
{
    auto progress = progress_get(setName);
    MsvcString name;
    MsvcString suffix;
    MsvcString separator;
    MsvcString title;
    auto count = progress.isCatKnown ? number_text(progress.count) + L"/" : L"";
    game::wide_localize(name, key);
    game::wide_build(suffix, (L"(" + count + number_text(progress.needed) + L")").c_str());
    game::wide_build(separator, TITLE_SEPARATOR);
    game::wide_join(title, name, suffix, separator);
    game::tooltip_field_set(info, TITLE_FIELD, title);

    game::wide_destroy(title);
    game::wide_destroy(separator);
    game::wide_destroy(suffix);
    game::wide_destroy(name);
}

// The item database comes from the game's item tooltip, which every item tooltip builds first.
static uintptr_t tooltip_hook(uintptr_t itemDatabase, MsvcString* text, uintptr_t equipment)
{
    database = itemDatabase;
    return tooltip_original(itemDatabase, text, equipment);
}

// Shows a gray side tooltip per set, like an item's keywords and abilities, in place of the game's own "Set Bonus!" boxes,
// which only appeared once a set was complete. The body is the game's own set bonus text.
static void inventory_tooltip_hook(uintptr_t equipment, Vector*)
{
    Vector noSets = {};
    inventory_tooltip_original(equipment, &noSets);
    if (!database || !game::is_tooltip_ready()) return;

    const char* names[SETS_MAX];
    auto count = sets_get(equipment, names);
    for (int i = 0; i < count; i++)
    {
        char key[KEY_LENGTH_MAX];
        char id[KEY_LENGTH_MAX];
        set_key_build(key, names[i]);
        snprintf(id, sizeof(id), "set_%s", names[i]);

        MsvcString setKey;
        MsvcString bonus = {};
        game::string_build(setKey, names[i]);
        set_bonus_tooltip(database, &bonus, &setKey);

        alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
        game::tooltip_build(info, SUB_TOOLTIP_CLIP);
        game::tooltip_delay_set(info, SUB_TOOLTIP_DELAY);
        game::tooltip_frame_set(info, ICON_CHILD, ICON_FRAME_ARMOR);
        game::tooltip_field_clear(info, STACKS_FIELD);
        title_set(info, key, names[i]);
        game::tooltip_field_set(info, DESC_FIELD, bonus);
        game::wide_destroy(bonus);
        game::tooltip_show(id, info, TooltipLevel::SUB);
    }
}

// The item box under the cursor knows the selected cat, which tooltips built during its update use for set progress.
static void item_box_update_hook(uintptr_t itemBox)
{
    currentItemBox = itemBox;
    item_box_update_original(itemBox);
    currentItemBox = 0;
}

static void hook_create(const char* name, void* target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook(target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("item_sets: %s at %p, %s", name, target, MH_StatusToString(status));
}

void ItemSets::load()
{
    if (!settings.is_enabled("item_sets") || !game::is_loaded()) return;

    auto cursed = image.reference_find(CURSED_ANCHOR);
    auto subTooltip = image.reference_find(SUB_TOOLTIP_ANCHOR);
    auto activeSets = image.function_find(ACTIVE_SETS_ANCHOR);
    auto itemBoxUpdate = (uintptr_t)image.vtable_slot_get(ITEM_BOX_RTTI, ITEM_BOX_UPDATE_SLOT);
    auto progressCall = itemBoxUpdate && activeSets ? image.call_site_find(itemBoxUpdate, activeSets) : 0;
    auto tooltip = cursed ? image.function_find_containing(cursed) : 0;
    auto inventoryTooltip = subTooltip ? image.function_find_containing(subTooltip) : 0;

    set_bonus_tooltip = subTooltip ? (SetBonusTooltip)image.call_find(subTooltip, CallSide::BEFORE, SET_BONUS_TOOLTIP_CALL) : nullptr;
    count_sets = activeSets ? (CountSets)image.call_find(activeSets, CallSide::AFTER) : nullptr;
    passive_mods = progressCall ? (PassiveMods)image.call_find(progressCall, CallSide::BEFORE) : nullptr;
    cat_get = progressCall ? (CatGet)image.call_find(progressCall, CallSide::BEFORE, 1) : nullptr;
    logger.write("item_sets: set bonus %p, count %p, passive mods %p, cat %p", (void*)set_bonus_tooltip, (void*)count_sets,
        (void*)passive_mods, (void*)cat_get);
    if (!set_bonus_tooltip || !count_sets || !passive_mods || !cat_get) return;

    hook_create("ItemTooltip", (void*)tooltip, (void*)tooltip_hook, (void**)&tooltip_original);
    hook_create("InventoryTooltip", (void*)inventoryTooltip, (void*)inventory_tooltip_hook, (void**)&inventory_tooltip_original);
    hook_create("InventoryItemBox", (void*)itemBoxUpdate, (void*)item_box_update_hook, (void**)&item_box_update_original);
}
