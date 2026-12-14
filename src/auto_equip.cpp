#include "auto_equip.hpp"
#include "clip.hpp"
#include "game.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cstring>
#include <iterator>

AutoEquip autoEquip;

constexpr char SCREEN_RTTI[] = ".?AVInventoryScreen2@glaiel@@";
constexpr char ACTION_ANCHOR[] = "equipWeapon";
constexpr char LAYOUT_ANCHOR[] = "InventoryLockOverlay";
constexpr char SYNERGY_FILE[] = "data/auto_equip.gon";
constexpr char BUTTON_SYMBOL[] = "AutoEquipButton";
constexpr char BUTTON_NAME[] = "auto_equip";
constexpr char SORT_BUTTON_NAME[] = "sort_abc";
constexpr char TOOLTIP_ID[] = "auto_equip";
constexpr char TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char TOOLTIP_TITLE_FIELD[] = "itemname";
constexpr char TOOLTIP_DESC_FIELD[] = "desc";
constexpr char TITLE_KEY[] = "AUTO_EQUIP_BUTTON_LABEL";
constexpr char DESC_KEY[] = "AUTO_EQUIP_BUTTON_DESC";
constexpr char HOVER_SOUND[] = "InventorySortABCButton_Hover";
constexpr char CLICK_SOUND[] = "InventorySortABCButton_Click";
constexpr char EQUIP_SOUNDS[][32] = { "SuccessfulEquipItem_head", "SuccessfulEquipItem_face", "SuccessfulEquipItem_neck",
    "SuccessfulEquipItem_weapon", "SuccessfulEquipItem_trinket" };
constexpr char COLORLESS_CLASS[] = "Colorless";
constexpr char COLORLESS_FLAG[] = "cant_equip_to_colorless";
constexpr char EXCLUDED_ITEM[] = "TinksBow";
constexpr char SET_WILDCARD[] = "*";
constexpr const char* SLOT_KINDS[] = { "head", "face", "neck", "weapon", "trinket" };
constexpr const char* STAT_KEYS[] = { "str", "dex", "con", "int", "spd", "cha", "lck" };
constexpr const char* RARITIES[] = { "common", "uncommon", "rare", "very_rare" };
constexpr const char* EXCLUDING_FLAGS[] = { "quest_item", "cursed", "parasite", "sticky", "force_sticky", "consumable" };
constexpr int SLOT_COUNT = std::size(SLOT_KINDS);
constexpr int STAT_COUNT = std::size(STAT_KEYS);
constexpr int SCREEN_UPDATE_SLOT = 10;
constexpr int EQUIP_CALL = 9;
constexpr int OWNERS_REFRESH_CALL = 0;
constexpr int ITEM_FIND_CALL = 1;
constexpr int OWNER_GET_CALL = 2;
constexpr int LAYOUT_CALL = 2;
constexpr int CAT_GET_CALL = 0;
constexpr int SLOT_LOCKED_CALL = 3;
constexpr int LOC_BACKPACK = 0;
constexpr int LOC_STORAGE = 1;
constexpr int64_t OWNER_STORAGE = -1;
constexpr int64_t UID_EMPTY = -1;
constexpr int PICK_EMPTY = -1;
constexpr int CANDIDATES_PER_SLOT = 5;
constexpr int LOADOUTS_MAX = CANDIDATES_PER_SLOT * CANDIDATES_PER_SLOT * CANDIDATES_PER_SLOT * CANDIDATES_PER_SLOT * CANDIDATES_PER_SLOT;
constexpr int BUILDS_MAX = 16;
constexpr int BUILD_DIFFERENCE = 2;
constexpr int PARTY_MAX = 8;
constexpr int SETS_MAX = 4;
constexpr int TAGS_MAX = 128;
constexpr int HIGH_STATS = 2;
constexpr int SET_REQUIRED_DEFAULT = 3;
constexpr int STAT_WEIGHT = 1;
constexpr int CLASS_STAT_BONUS = 4;
constexpr int HIGH_STAT_BONUS = 1;
constexpr int STAT_TAPER_START = 4;
constexpr int STAT_TAPER_DIVISOR = 2;
constexpr int RARITY_WEIGHT = 1;
constexpr int SYNERGY_WEIGHT = 8;
constexpr int COLLAR_SYNERGY_WEIGHT = 3;
constexpr int ROLE_WEIGHT = 6;
constexpr int BREAKABLE_PENALTY = 3;
constexpr int PARTY_SHARE_PERCENT = 50;
constexpr int PERCENT = 100;
constexpr int SET_PIECE_WEIGHT = 6;
constexpr int BUTTON_FRAME_UP = 0;
constexpr int BUTTON_FRAME_OVER = 1;
constexpr int BUTTON_FRAME_DOWN = 2;
constexpr float BUTTON_X = 1114.0f;
constexpr float BUTTON_Y = 113.0f;
constexpr uintptr_t SCREEN_PANEL_OFFSET = 0x40;
constexpr uintptr_t SCREEN_LOC_OFFSET = 0x58;
constexpr uintptr_t SCREEN_READ_ONLY_OFFSET = 0x60;
constexpr uintptr_t SCREEN_BOX_COUNT_OFFSET = 0xac;
constexpr uintptr_t SCREEN_BOXES_OFFSET = 0xb0;
constexpr uintptr_t SCREEN_CAT_ID_OFFSET = 0x108;
constexpr uintptr_t PANEL_RENDERER_OFFSET = 0x38;
constexpr uintptr_t RENDERER_ROOT_OFFSET = 0x80;
constexpr uintptr_t DISPLAY_NAME_OFFSET = 0x48;
constexpr uintptr_t CONTAINER_COUNT_OFFSET = 0xac;
constexpr uintptr_t ITEM_BOX_UID_OFFSET = 0x58;
constexpr uintptr_t DIRECTOR_CATS_OFFSET = 0x598;
constexpr uintptr_t DIRECTOR_PARTY_COUNT_OFFSET = 0x5bc;
constexpr uintptr_t DIRECTOR_PARTY_OFFSET = 0x5c0;
constexpr uintptr_t DATABASE_CLASSES_OFFSET = 0x508;
constexpr uintptr_t DATABASE_ITEMS_OFFSET = 0x5b8;
constexpr uintptr_t DATABASE_SETS_OFFSET = 0x668;
constexpr uintptr_t CAT_STATS_OFFSET = 0x6f0;
constexpr uintptr_t CAT_SPELLS_OFFSET = 0x810;
constexpr uintptr_t CAT_PASSIVES_OFFSET = 0x910;
constexpr uintptr_t CAT_EQUIPMENT_OFFSET = 0x9b0;
constexpr uintptr_t CAT_CLASS_OFFSET = 0xc10;
constexpr uintptr_t SPELL_SIZE = 0x20;
constexpr uintptr_t PASSIVE_SIZE = 0x28;
constexpr uintptr_t EQUIPMENT_SIZE = 0x60;
constexpr uintptr_t EQUIPMENT_KEY_OFFSET = 0x8;
constexpr int SPELL_COUNT = 4;
constexpr int PASSIVE_COUNT = 2;

using Update = void (*)(uintptr_t screen);
using ScreenRefresh = void (*)(uintptr_t screen);
using Equip = bool (*)(uintptr_t cat, uintptr_t item, int loc, char isForced);
using ItemFind = uintptr_t (*)(uintptr_t screen, int64_t uid);
using OwnerGet = int64_t (*)(uintptr_t screen, int64_t uid);
using CatGet = uintptr_t (*)(uintptr_t cats, int64_t id);
using SlotLocked = bool (*)(uintptr_t cat, int slot);

enum class FillMode
{
    EMPTY_SLOTS,
    ALL_SLOTS
};

// What a cat brings: per-stat weights and the keywords its abilities, passives and collar name, each with a weight.
struct Kit
{
    const char* tags[TAGS_MAX];
    int statWeights[STAT_COUNT];
    int tagWeights[TAGS_MAX];
    int64_t catId;
    int tagCount;
    bool isColorless;
};

struct Candidate
{
    const char* sets[SETS_MAX];
    int64_t uid;
    int score;
    int setCount;
};

struct Slot
{
    Candidate candidates[CANDIDATES_PER_SLOT];
    int64_t currentUid;
    int count;
};

struct Loadout
{
    int picks[SLOT_COUNT];
    int score;
};

// The builds already shown to a cat, so each press on the same cat wearing the last one gives a different build.
// A first press on a cat only fills its empty slots.
struct Cycle
{
    int64_t builds[BUILDS_MAX][SLOT_COUNT];
    int64_t worn[SLOT_COUNT];
    int64_t catId;
    int buildCount;
    FillMode mode;
};

struct Button
{
    uintptr_t object;
    uintptr_t root;
    uintptr_t screen;
    bool isHovered;
};

static Update screen_update_original;
static ScreenRefresh owners_refresh;
static ScreenRefresh layout;
static Equip equip;
static ItemFind item_find;
static OwnerGet owner_get;
static CatGet cat_get;
static SlotLocked is_slot_locked;
static Loadout loadouts[LOADOUTS_MAX];
static Slot slots[SLOT_COUNT];
static Kit party[PARTY_MAX];
static Cycle cycle = { .catId = UID_EMPTY };
static Button button;

static int tag_weight_get(const Kit& kit, const char* tag)
{
    for (int i = 0; tag && i < kit.tagCount; i++)
        if (!strcmp(kit.tags[i], tag)) return kit.tagWeights[i];

    return 0;
}

static void kit_tags_add(Kit& kit, uintptr_t tags, int weight)
{
    for (int i = 0; i < game::gon_count(tags) && kit.tagCount < TAGS_MAX; i++)
    {
        auto tag = game::gon_text(game::gon_at(tags, i));
        if (!tag || tag_weight_get(kit, tag)) continue;

        kit.tags[kit.tagCount] = tag;
        kit.tagWeights[kit.tagCount++] = weight;
    }
}

static uintptr_t section_entry_get(uintptr_t synergy, const char* section, const char* key)
{
    return synergy ? game::gon_child(game::gon_child(synergy, section), key) : 0;
}

// The cat's own spells and passives match at full weight, its collar's roles (melee, ranged, caster, attacker) at most of it,
// and its collar's ability pool (learned during the run) at less.
static Kit kit_load(uintptr_t cat, int64_t catId, uintptr_t synergy)
{
    Kit kit = { .catId = catId };
    auto className = game::text_get(*(MsvcString*)(cat + CAT_CLASS_OFFSET));
    auto levelUpStats = game::gon_child(game::gon_child(game::database_get() + DATABASE_CLASSES_OFFSET, className), "levelup_stats");
    auto stats = (int*)(cat + CAT_STATS_OFFSET);
    kit.isColorless = !strcmp(className, COLORLESS_CLASS);

    for (int i = 0; i < STAT_COUNT; i++)
    {
        auto higherCount = std::count_if(stats, stats + STAT_COUNT, [&](int stat) { return stat > stats[i]; });
        kit.statWeights[i] = STAT_WEIGHT + (higherCount < HIGH_STATS ? HIGH_STAT_BONUS : 0);
        for (int j = 0; j < game::gon_count(levelUpStats); j++)
            if (!strcmp(game::gon_text(game::gon_at(levelUpStats, j)), STAT_KEYS[i])) kit.statWeights[i] += CLASS_STAT_BONUS;
    }

    for (int i = 0; i < SPELL_COUNT; i++)
        kit_tags_add(kit, section_entry_get(synergy, "abilities", game::text_get(*(MsvcString*)(cat + CAT_SPELLS_OFFSET + i * SPELL_SIZE))), SYNERGY_WEIGHT);
    for (int i = 0; i < PASSIVE_COUNT; i++)
        kit_tags_add(kit, section_entry_get(synergy, "passives", game::text_get(*(MsvcString*)(cat + CAT_PASSIVES_OFFSET + i * PASSIVE_SIZE))), SYNERGY_WEIGHT);
    kit_tags_add(kit, section_entry_get(synergy, "roles", className), ROLE_WEIGHT);
    kit_tags_add(kit, section_entry_get(synergy, "classes", className), COLLAR_SYNERGY_WEIGHT);
    return kit;
}

// The party's other cats, whose better fits this cat leaves alone.
static int party_load(uintptr_t director, int64_t catId, uintptr_t synergy)
{
    auto ids = *(int64_t**)(director + DIRECTOR_PARTY_OFFSET);
    int count = 0;
    for (uint32_t i = 0; i < *(uint32_t*)(director + DIRECTOR_PARTY_COUNT_OFFSET) && count < PARTY_MAX; i++)
    {
        auto cat = ids[i] == catId ? 0 : cat_get(*(uintptr_t*)(director + DIRECTOR_CATS_OFFSET), ids[i]);
        if (cat) party[count++] = kit_load(cat, ids[i], synergy);
    }

    return count;
}

// The slot an item goes in, or -1 for modifiers and anything else auto equip never picks.
static int item_slot_get(uintptr_t item, const char* key, const Kit& kit)
{
    auto kind = game::gon_text(game::gon_child(item, "kind"));
    auto isExcluded = !kind || !strcmp(key, EXCLUDED_ITEM) || (kit.isColorless && game::is_gon_true(game::gon_child(item, COLORLESS_FLAG)));
    for (auto flag : EXCLUDING_FLAGS) isExcluded = isExcluded || game::is_gon_true(game::gon_child(item, flag));
    if (isExcluded) return -1;

    for (int slot = 0; slot < SLOT_COUNT; slot++)
        if (!strcmp(kind, SLOT_KINDS[slot])) return slot;

    return -1;
}

// Big bonuses to one stat count for less past a few points.
static int stat_value(int points)
{
    return points <= STAT_TAPER_START ? points : STAT_TAPER_START + (points - STAT_TAPER_START) / STAT_TAPER_DIVISOR;
}

// How well an item suits a cat: its net stats under the cat's stat weights plus the keywords both name.
static int item_fit(uintptr_t entry, uintptr_t item, const Kit& kit)
{
    auto stats = game::gon_child(entry, "stats");
    auto isTabled = game::gon_count(stats) == STAT_COUNT;
    auto tags = game::gon_child(entry, "tags");
    int fit = 0;

    for (int i = 0; i < STAT_COUNT; i++)
        fit += stat_value(game::gon_int(isTabled ? game::gon_at(stats, i) : game::gon_child(item, STAT_KEYS[i]), 0)) * kit.statWeights[i];
    for (int i = 0; i < game::gon_count(tags); i++) fit += tag_weight_get(kit, game::gon_text(game::gon_at(tags, i)));
    return fit;
}

// An item's score for the cat: its fit, its tabled power, a rarity tie-break and a small cost for breaking. A storage item
// another party cat fits better loses part of the difference, so it stays for that cat.
static Candidate candidate_build(int64_t uid, uintptr_t item, const char* key, const Kit& kit, uintptr_t synergy, int partyCount)
{
    auto entry = section_entry_get(synergy, "items", key);
    auto fit = item_fit(entry, item, kit);
    auto bestOtherFit = fit;
    for (int i = 0; i < partyCount; i++) bestOtherFit = std::max(bestOtherFit, item_fit(entry, item, party[i]));

    Candidate candidate = { .uid = uid };
    candidate.score = fit - (bestOtherFit - fit) * PARTY_SHARE_PERCENT / PERCENT;
    candidate.score += game::gon_int(game::gon_child(entry, "power"), 0) - game::gon_int(game::gon_child(entry, "breakable"), 0) * BREAKABLE_PENALTY;

    auto rarity = game::gon_text(game::gon_child(item, "rarity"));
    for (int i = 0; rarity && i < (int)std::size(RARITIES); i++)
        if (!strcmp(rarity, RARITIES[i])) candidate.score += i * RARITY_WEIGHT;

    auto set = game::gon_child(item, "set");
    auto setCount = game::gon_count(set);
    for (int i = 0; i < std::max(setCount, 1) && candidate.setCount < SETS_MAX; i++)
    {
        auto name = game::gon_text(setCount ? game::gon_at(set, i) : set);
        if (name && strcmp(name, SET_WILDCARD)) candidate.sets[candidate.setCount++] = name;
    }

    return candidate;
}

// Keeps the best few candidates of a slot.
static void slot_offer(Slot& slot, const Candidate& candidate)
{
    if (slot.count < CANDIDATES_PER_SLOT)
    {
        slot.candidates[slot.count++] = candidate;
        return;
    }

    auto worst = std::min_element(slot.candidates, slot.candidates + slot.count, [](auto& a, auto& b) { return a.score < b.score; });
    if (worst->score < candidate.score) *worst = candidate;
}

static void worn_get(uintptr_t cat, int64_t* uids)
{
    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        auto equipment = cat + CAT_EQUIPMENT_OFFSET + slot * EQUIPMENT_SIZE;
        uids[slot] = *game::text_get(*(MsvcString*)(equipment + EQUIPMENT_KEY_OFFSET)) ? *(int64_t*)equipment : UID_EMPTY;
    }
}

// Fills the slots from the cat's own items and the screen's storage or backpack. A locked slot, one holding something auto equip
// never picks, or any filled slot when only empty ones are filled, keeps only what it holds.
static void slots_fill(uintptr_t screen, uintptr_t cat, const Kit& kit, uintptr_t synergy, int partyCount)
{
    auto items = game::database_get() + DATABASE_ITEMS_OFFSET;
    bool isFixed[SLOT_COUNT];
    int64_t worn[SLOT_COUNT];
    worn_get(cat, worn);

    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        auto equipment = cat + CAT_EQUIPMENT_OFFSET + slot * EQUIPMENT_SIZE;
        auto key = game::text_get(*(MsvcString*)(equipment + EQUIPMENT_KEY_OFFSET));
        auto item = worn[slot] == UID_EMPTY ? 0 : game::gon_child(items, key);
        slots[slot] = { .currentUid = worn[slot] };
        isFixed[slot] = is_slot_locked(cat, slot) || (item && (cycle.mode == FillMode::EMPTY_SLOTS || item_slot_get(item, key, kit) != slot));
        if (isFixed[slot] && item) slots[slot].candidates[slots[slot].count++] = candidate_build(worn[slot], item, key, kit, synergy, 0);
    }

    owners_refresh(screen);
    auto boxes = *(uintptr_t**)(screen + SCREEN_BOXES_OFFSET);
    for (uint32_t i = 0; i < *(uint32_t*)(screen + SCREEN_BOX_COUNT_OFFSET); i++)
    {
        auto uid = *(int64_t*)(boxes[i] + ITEM_BOX_UID_OFFSET);
        auto owner = owner_get(screen, uid);
        auto equipment = owner == OWNER_STORAGE || owner == kit.catId ? item_find(screen, uid) : 0;
        if (!equipment) continue;

        auto key = game::text_get(*(MsvcString*)(equipment + EQUIPMENT_KEY_OFFSET));
        auto item = game::gon_child(items, key);
        auto slot = item_slot_get(item, key, kit);
        auto shareCount = owner == OWNER_STORAGE ? partyCount : 0;
        if (slot >= 0 && !isFixed[slot]) slot_offer(slots[slot], candidate_build(uid, item, key, kit, synergy, shareCount));
    }
}

static int set_required_get(const char* set)
{
    auto required = game::gon_child(game::gon_child(game::database_get() + DATABASE_SETS_OFFSET, set), "pieces_required");
    return game::gon_int(required, SET_REQUIRED_DEFAULT);
}

static int loadout_score(const Loadout& loadout)
{
    const char* sets[SLOT_COUNT * SETS_MAX];
    int setCount = 0;
    int score = 0;

    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        if (loadout.picks[slot] == PICK_EMPTY) continue;

        auto& candidate = slots[slot].candidates[loadout.picks[slot]];
        score += candidate.score;
        for (int i = 0; i < candidate.setCount; i++) sets[setCount++] = candidate.sets[i];
    }

    for (int i = 0; i < setCount; i++)
    {
        auto isFirst = std::none_of(sets, sets + i, [&](const char* set) { return !strcmp(set, sets[i]); });
        auto pieces = (int)std::count_if(sets, sets + setCount, [&](const char* set) { return !strcmp(set, sets[i]); });
        if (isFirst && pieces >= set_required_get(sets[i])) score += pieces * SET_PIECE_WEIGHT;
    }

    return score;
}

// Every combination of the slots' candidates, best first.
static int loadouts_rank()
{
    int count = 0;
    Loadout loadout = {};
    for (int slot = 0; slot < SLOT_COUNT; slot++) loadout.picks[slot] = slots[slot].count ? 0 : PICK_EMPTY;

    while (true)
    {
        loadout.score = loadout_score(loadout);
        loadouts[count++] = loadout;

        auto slot = 0;
        while (slot < SLOT_COUNT && (loadout.picks[slot] == PICK_EMPTY || ++loadout.picks[slot] == slots[slot].count))
        {
            if (loadout.picks[slot] != PICK_EMPTY) loadout.picks[slot] = 0;
            slot++;
        }

        if (slot == SLOT_COUNT) break;
    }

    std::stable_sort(loadouts, loadouts + count, [](auto& a, auto& b) { return a.score > b.score; });
    return count;
}

static void loadout_uids_get(const Loadout& loadout, int64_t* uids)
{
    for (int slot = 0; slot < SLOT_COUNT; slot++)
        uids[slot] = loadout.picks[slot] == PICK_EMPTY ? slots[slot].currentUid : slots[slot].candidates[loadout.picks[slot]].uid;
}

// A build counts as new when it differs from every shown build in a few slots.
static bool is_build_new(const int64_t* uids)
{
    for (int i = 0; i < cycle.buildCount; i++)
    {
        auto differences = 0;
        for (int slot = 0; slot < SLOT_COUNT; slot++) differences += uids[slot] != cycle.builds[i][slot];
        if (differences < BUILD_DIFFERENCE) return false;
    }

    return true;
}

// The best loadout unlike the builds shown so far. Once none is left, the builds start over from the best.
static const Loadout& build_pick(int count, const int64_t* worn)
{
    int64_t uids[SLOT_COUNT];
    loadout_uids_get(loadouts[0], uids);
    if (cycle.buildCount == 0 && std::equal(uids, uids + SLOT_COUNT, worn)) std::copy(uids, uids + SLOT_COUNT, cycle.builds[cycle.buildCount++]);

    for (int i = 0; i < count; i++)
    {
        loadout_uids_get(loadouts[i], uids);
        if (is_build_new(uids)) return loadouts[i];
    }

    cycle.buildCount = 0;
    return loadouts[0];
}

// Fills the cat's empty slots, then equips the best build, then the next different one each time the cat still wears the
// build this applied last. Returns the first slot it changed, or -1.
static int loadout_apply(uintptr_t screen)
{
    auto catId = *(int64_t*)(screen + SCREEN_CAT_ID_OFFSET);
    auto director = game::director_get();
    auto cat = director ? cat_get(*(uintptr_t*)(director + DIRECTOR_CATS_OFFSET), catId) : 0;
    if (!cat) return -1;

    int64_t worn[SLOT_COUNT];
    worn_get(cat, worn);
    auto isRepeat = cycle.catId == catId && std::equal(worn, worn + SLOT_COUNT, cycle.worn);
    if (!isRepeat || cycle.mode == FillMode::EMPTY_SLOTS) cycle = { .catId = catId, .mode = isRepeat ? FillMode::ALL_SLOTS : FillMode::EMPTY_SLOTS };

    auto synergy = game::gon_file_load(SYNERGY_FILE);
    auto kit = kit_load(cat, catId, synergy);
    auto partyCount = party_load(director, catId, synergy);
    slots_fill(screen, cat, kit, synergy, partyCount);
    auto isAnyFillable = std::any_of(slots, slots + SLOT_COUNT, [](auto& slot) { return slot.currentUid == UID_EMPTY && slot.count; });
    if (cycle.mode == FillMode::EMPTY_SLOTS && !isAnyFillable)
    {
        cycle.mode = FillMode::ALL_SLOTS;
        slots_fill(screen, cat, kit, synergy, partyCount);
    }

    auto count = loadouts_rank();

    auto& loadout = build_pick(count, worn);
    auto loc = *(int*)(screen + SCREEN_LOC_OFFSET);
    auto changedSlot = -1;
    int64_t uids[SLOT_COUNT];
    loadout_uids_get(loadout, uids);

    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        if (uids[slot] == UID_EMPTY || uids[slot] == worn[slot]) continue;

        owners_refresh(screen);
        auto item = item_find(screen, uids[slot]);
        if (item && equip(cat, item, loc, 0) && changedSlot < 0) changedSlot = slot;
    }

    layout(screen);
    if (cycle.buildCount < BUILDS_MAX) std::copy(uids, uids + SLOT_COUNT, cycle.builds[cycle.buildCount++]);
    worn_get(cat, cycle.worn);

    logger.write("auto_equip: cat %lld, build %d, score %d of best %d, %d loadouts", (long long)catId, cycle.buildCount, loadout.score,
        loadouts[0].score, count);
    return changedSlot;
}

// A direct child of the panel by instance name, or 0.
static uintptr_t child_find(uintptr_t root, const char* name)
{
    auto children = game::children_get(root);
    for (uint32_t i = 0; i < *(uint32_t*)(root + CONTAINER_COUNT_OFFSET); i++)
    {
        if (!children[i]) continue;

        auto childName = *(const char**)(children[i] + DISPLAY_NAME_OFFSET);
        if (childName && !strcmp(childName, name)) return children[i];
    }

    return 0;
}

// Puts the button on the screen's panel once per screen.
static void button_create(uintptr_t screen, uintptr_t root)
{
    button = { .object = game::display_create(BUTTON_SYMBOL), .root = root, .screen = screen };
    if (!button.object) return;

    *(const char**)(button.object + DISPLAY_NAME_OFFSET) = BUTTON_NAME;
    game::matrix_set(button.object, { 1.0f, 1.0f, 0.0f, 0.0f, BUTTON_X, BUTTON_Y });
    game::child_add(root, button.object);
}

static void button_update(uintptr_t screen)
{
    auto loc = *(int*)(screen + SCREEN_LOC_OFFSET);
    auto isShown = (loc == LOC_BACKPACK || loc == LOC_STORAGE) && !*(uint8_t*)(screen + SCREEN_READ_ONLY_OFFSET);
    auto panel = *(uintptr_t*)(screen + SCREEN_PANEL_OFFSET);
    auto renderer = panel ? *(uintptr_t*)(panel + PANEL_RENDERER_OFFSET) : 0;
    auto root = renderer ? *(uintptr_t*)(renderer + RENDERER_ROOT_OFFSET) : 0;
    if (!isShown || !root) return;

    if (button.screen != screen || button.root != root || child_find(root, BUTTON_NAME) != button.object) button_create(screen, root);
    if (!button.object) return;

    if (!game::is_visible(child_find(root, SORT_BUTTON_NAME)))
    {
        game::display_hide(button.object);
        button.isHovered = false;
        return;
    }

    game::display_show(button.object);

    auto isHovered = game::is_child_hovered(renderer, BUTTON_NAME);
    if (isHovered && !button.isHovered) game::sound_play(renderer, HOVER_SOUND);
    button.isHovered = isHovered;
    clip::go_to(button.object, !isHovered ? BUTTON_FRAME_UP : (input::is_button_held(MouseButton::LEFT) ? BUTTON_FRAME_DOWN : BUTTON_FRAME_OVER));
    if (!isHovered) return;

    game::cursor_point();
    if (game::is_tooltip_ready())
    {
        alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
        game::tooltip_build(info, TOOLTIP_CLIP);
        game::tooltip_field_localize(info, TOOLTIP_TITLE_FIELD, TITLE_KEY);
        game::tooltip_field_localize(info, TOOLTIP_DESC_FIELD, DESC_KEY);
        game::tooltip_show(TOOLTIP_ID, info, TooltipLevel::MAIN);
    }

    if (!input::is_button_pressed(MouseButton::LEFT)) return;

    game::sound_play(renderer, CLICK_SOUND);
    auto changedSlot = loadout_apply(screen);
    if (changedSlot >= 0) game::sound_play(renderer, EQUIP_SOUNDS[changedSlot]);
}

static void screen_update_hook(uintptr_t screen)
{
    screen_update_original(screen);
    button_update(screen);
}

void AutoEquip::load()
{
    if (!settings.is_enabled("auto_equip") || !game::is_loaded() || !game::is_display_ready() || !game::is_gon_file_ready()) return;

    auto update = (uintptr_t)image.vtable_slot_get(SCREEN_RTTI, SCREEN_UPDATE_SLOT);
    auto action = image.function_find(ACTION_ANCHOR);
    auto actionReference = action ? image.reference_find_in(ACTION_ANCHOR, (void*)action) : 0;
    auto layoutReference = image.reference_find(LAYOUT_ANCHOR);

    equip = actionReference ? (Equip)image.call_find(actionReference, CallSide::BEFORE, EQUIP_CALL) : nullptr;
    owners_refresh = action ? (ScreenRefresh)image.call_find(action, CallSide::AFTER, OWNERS_REFRESH_CALL) : nullptr;
    item_find = action ? (ItemFind)image.call_find(action, CallSide::AFTER, ITEM_FIND_CALL) : nullptr;
    owner_get = action ? (OwnerGet)image.call_find(action, CallSide::AFTER, OWNER_GET_CALL) : nullptr;
    layout = layoutReference ? (ScreenRefresh)image.call_find(layoutReference, CallSide::BEFORE, LAYOUT_CALL) : nullptr;
    cat_get = update ? (CatGet)image.call_find(update, CallSide::AFTER, CAT_GET_CALL) : nullptr;
    is_slot_locked = update ? (SlotLocked)image.call_find(update, CallSide::AFTER, SLOT_LOCKED_CALL) : nullptr;
    logger.write("auto_equip: equip %p, refresh %p, find %p, owner %p, layout %p, cat %p, locked %p", (void*)equip, (void*)owners_refresh,
        (void*)item_find, (void*)owner_get, (void*)layout, (void*)cat_get, (void*)is_slot_locked);
    if (!equip || !owners_refresh || !item_find || !owner_get || !layout || !cat_get || !is_slot_locked) return;

    auto status = MH_CreateHook((void*)update, (void*)screen_update_hook, (void**)&screen_update_original);
    logger.write("auto_equip: InventoryScreen2 update at %p, %s", (void*)update, MH_StatusToString(status));
}
