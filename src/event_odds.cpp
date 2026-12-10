#include "event_odds.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>
#include <windows.h>

EventOdds eventOdds;

constexpr char ROLL_ANCHOR[] = "fail_all_events";
constexpr char STATS_ANCHOR[] = "AllStatsUpPerDisorder";
constexpr char CHOICE_ANCHOR[] = "guaranteed_fail";
constexpr char FAIL_ALL_TAG[] = "fail_all_events";
constexpr char OPTION_LAMBDA_RTTI[] = ".?AV?$_Func_impl_no_alloc@V<lambda_1>@?CO@??setupActionChoice@WorldEvent@glaiel@@QEAAXXZ@X$$V@std@@";
constexpr char TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char TITLE_FIELD[] = "itemname";
constexpr char DESC_FIELD[] = "desc";
constexpr char COINS_STAT[] = "coins";
constexpr char REWARD_FIELD[] = "reward";
constexpr char RARE_FIELD[] = "rare";
constexpr char COMMON_FIELD[] = "common";
constexpr char REQUIREMENTS_FIELD[] = "requirements";
constexpr char ELSE_FIELD[] = "else";
constexpr const char* CONDITIONAL_KEYS[] = { "conditional_reward", "legacy_token_conditional_reward" };
constexpr char REQUIREMENTS_ANCHOR[] = "cat_has_injury_count_min";
constexpr char COUNTER_ANCHOR[] = "counter_minimum";
constexpr char COUNTER_CHECK_ANCHOR[] = "adventure_token_overrides";
constexpr int COUNTER_CALL = 2;
constexpr uintptr_t DIRECTOR_ADVENTURE_TOKENS_OFFSET = 0x680;
constexpr uintptr_t DIRECTOR_CHAPTER_OFFSET = 0x6e8;
constexpr int PATH_LENGTH_MAX = 16;
constexpr char BRANCH_MET = 'T';
constexpr char BRANCH_UNMET = 'F';
constexpr const char* STAT_NAMES[] = { "str", "dex", "con", "int", "spd", "cha", "lck" };
constexpr int STAT_COUNT = 7;
constexpr int LUCK = 6;
constexpr int STAT_NEUTRAL = 5;
constexpr int PERCENT = 100;
constexpr int ID_LENGTH_MAX = 24;
constexpr double CHANCE_STEP = 0.1;
constexpr double CHANCE_FLOOR = 0.05;
constexpr double CHANCE_CEILING = 0.95;
constexpr double RARE_CHANCE = 0.15;
constexpr double RARE_BEST_STAT_WEIGHT = 0.25;
constexpr int BEST_STAT_WEIGHT = 2;
constexpr uintptr_t EVENT_CAT_OFFSET = 0x128;
constexpr uintptr_t EVENT_DIFFICULTY_OFFSET = 0xd90;
constexpr uintptr_t EVENT_BONUS_OFFSET = 0x1a74;
constexpr uintptr_t BUTTON_CALLBACK_OFFSET = 0xf0;
constexpr uintptr_t OPTION_LABEL_OFFSET = 0x20;
constexpr uintptr_t OPTION_STAT_OFFSET = 0x40;
constexpr uintptr_t OPTION_COST_OFFSET = 0xa0;
constexpr uintptr_t OPTION_FIXED_CHANCE_OFFSET = 0xa8;
constexpr uintptr_t OPTION_GOOD_OFFSET = 0xc0;
constexpr uintptr_t OPTION_BAD_OFFSET = 0xc8;
constexpr uintptr_t INVENTORY_COINS_OFFSET = 0x188;
constexpr uintptr_t EVENT_NAME_OFFSET = 0x1a10;
constexpr uintptr_t OPTION_NODE_OFFSET = 0xe8;
constexpr char OUTCOME_PREFIX[] = "EVENT_OUTCOME_";
constexpr int OUTCOME_KEY_LENGTH_MAX = 128;
constexpr char SUBS_SUFFIX[] = "SUBS";
constexpr char SUB_TOOLTIP_CLIP[] = "KeywordTooltip";
constexpr char ICON_CHILD[] = "status";
constexpr char STACKS_FIELD[] = "stacks";
constexpr double SUB_TOOLTIP_DELAY = 0.5;
constexpr int NO_ICON_FRAME = 999;
constexpr char SUB_SEPARATOR = '|';
constexpr char SUB_KEYWORD = 'K';
constexpr char SUB_PASSIVE = 'P';
constexpr char SUB_ABILITY = 'A';
constexpr char SUB_ITEM = 'I';
constexpr char SUB_UNIT = 'U';
constexpr char SUB_STACKED = 'S';
constexpr int SUBS_MAX = 10;
constexpr int SUB_FIELD_COUNT = 4;
constexpr int PASSIVE_LEVEL = 1;
constexpr char KEYWORD_TOOLTIPS_ANCHOR[] = "kw_tooltip_";
constexpr char ITEM_TOOLTIP_ANCHOR[] = "InventoryTooltip_WithAbility";
constexpr char ITEM_CLIP_ANCHOR[] = "InventoryTooltip";
constexpr char ITEM_DESC_ANCHOR[] = "ITEM_TOOLTIP_ADDITION_CURSED";
constexpr char ITEM_ICON_ANCHOR[] = "sidequestcursed";
constexpr int ITEM_NAME_CALL = 1;
constexpr char DURABILITY_FIELD[] = "durability";
constexpr char AUX_FIELD[] = "aux";
constexpr char AUX_TEXT_FIELD[] = "str_aux";
constexpr char PORTRAIT_SUFFIX[] = "Portrait";
constexpr uintptr_t DATABASE_ITEMS_OFFSET = 0x5b8;
constexpr size_t KEYWORD_ENTRY_SIZE = 0x28;
constexpr size_t EQUIPMENT_SIZE = 0x60;
constexpr int EQUIPMENT_NO_USES = -1;
constexpr int EQUIPMENT_DEFAULT_FLAGS = 6;
constexpr int EQUIPMENT_DEFAULT_ORDER = 9999999;
constexpr int8_t EQUIPMENT_NO_CHAPTER = -1;
constexpr uint32_t SUB_NAME_DEPTH = 6;
constexpr uint32_t SUB_DESC_DEPTH = 7;
constexpr uint32_t SUB_ICON_DEPTH = 8;
constexpr float ITEM_ICON_SCALE = 0.22f;
constexpr float PORTRAIT_SCALE = 0.24f;
constexpr char TOOLTIP_RTTI[] = ".?AVToolTip@glaiel@@";
constexpr int TOOLTIP_LAYOUT_SLOT = 11;
// comisd xmm6, xmm4 then jae: the sub tooltip layout keeping the topmost box placed so far as the next column's top.
constexpr char COLUMN_TOP_MIN[] = "\x66\x0f\x2f\xf4\x73\x0a\xf2\x0f";
constexpr int COLUMN_TOP_JUMP = 4;
constexpr uint8_t JUMP_SHORT = 0xeb;
constexpr const wchar_t* STACK_SLOTS[] = { L"{stacks}", L"{absstacks}", L"{-stacks}" };

enum Tier
{
    VERY_POSITIVE,
    POSITIVE,
    NEGATIVE,
    VERY_NEGATIVE,
    NEUTRAL,
    TIER_COUNT
};

constexpr const char* TIER_SUFFIXES[TIER_COUNT] = { "VERY_POSITIVE", "POSITIVE", "NEGATIVE", "VERY_NEGATIVE", "NEUTRAL" };
constexpr const char* TIER_KEYS[TIER_COUNT] = { "EVENT_ODDS_VERY_POSITIVE", "EVENT_ODDS_POSITIVE", "EVENT_ODDS_NEGATIVE",
    "EVENT_ODDS_VERY_NEGATIVE", "EVENT_ODDS_NEUTRAL" };
// Text colors in hex, close to the game's dark ink and only tinged, the "very" tiers a little more intense.
constexpr const wchar_t* TIER_STYLES[TIER_COUNT][2] = { { L"[c:2f6428]", L"[/c]" }, { L"[c:46603f]", L"[/c]" },
    { L"[c:6e4640]", L"[/c]" }, { L"[c:8a3329]", L"[/c]" }, { L"", L"" } };

struct Odds
{
    double tiers[TIER_COUNT];
    int stat;
};

struct KeywordList
{
    KeywordEntry* first;
    KeywordEntry* last;
    KeywordEntry* end;
};

// A glaiel::Equipment built by hand as a fresh item, without the constructor's roll or id, for the item text functions.
struct Equipment
{
    int64_t id;
    MsvcString key;
    MsvcString auxText;
    int uses;
    int aux;
    int flags;
    int order;
    int8_t chapter;
    int condition;
};

// One SUBS entry: its type letter, up to four space separated fields and its place in the list, which keeps its id stable.
struct SubEntry
{
    char fields[SUB_FIELD_COUNT][OUTCOME_KEY_LENGTH_MAX];
    char type;
    int index;
};

static_assert(sizeof(KeywordEntry) == KEYWORD_ENTRY_SIZE);
static_assert(sizeof(Equipment) == EQUIPMENT_SIZE);

using Stats = int* (*)(uintptr_t cat, int* out, int* filter, bool isTotal, bool isUnused);
using RequirementsCheck = bool (*)(uintptr_t requirements, uintptr_t cat);
using CounterGet = int (*)(MsvcString* name);
using TagCheck = bool (*)(uintptr_t director, MsvcString* tag);
using KeywordTooltipsShow = void (*)(const KeywordList* entries, uintptr_t cat, double delay);
using ItemText = MsvcString* (*)(uintptr_t database, MsvcString* out, Equipment* equipment);
using ItemIconCreate = uintptr_t (*)(uintptr_t database, MsvcString* key, Equipment* equipment, uintptr_t placeholder);
using IconCreate = uintptr_t (*)(const char* data);

static Stats stats_get;
static TagCheck tag_check;
static RequirementsCheck requirements_check;
static CounterGet counter_get;
static KeywordTooltipsShow keyword_tooltips_show;
static ItemText item_name_get;
static ItemText item_desc_get;
static ItemIconCreate item_icon_create;
static uintptr_t* inventory;
static uintptr_t optionLambdaVtable;

// Chance that the game's luck-weighted roll lands below t. A roll with weight a takes the highest of floor(|a|) + 1
// uniforms, plus one more with probability frac(|a|). A negative weight mirrors it, so higher luck rolls lower.
static double roll_below(double weight, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    auto magnitude = std::fabs(weight);
    auto extra = magnitude - std::floor(magnitude);
    auto draws = std::floor(magnitude) + 1.0;
    auto at_most = [&](double u) { return std::pow(u, draws) * (1.0 - extra + extra * u); };
    return std::signbit(weight) ? 1.0 - at_most(1.0 - t) : at_most(t);
}

static bool is_node(uintptr_t node)
{
    return node && game::gon_type(node);
}

static bool has_rare_split(uintptr_t node)
{
    auto reward = game::gon_child(node, REWARD_FIELD);
    return is_node(reward) && is_node(game::gon_child(reward, RARE_FIELD)) && is_node(game::gon_child(reward, COMMON_FIELD));
}

static bool is_fail_all_tagged()
{
    MsvcString tag;
    game::string_build(tag, FAIL_ALL_TAG);
    return tag_check(game::director_get(), &tag);
}

// Story state written earlier in an outcome block, laid over the save's values for conditions checked after it.
// Legacy tokens and counters share one store, a token being a counter above 0. Adventure tokens last one run.
struct StoryWrite
{
    std::string name;
    int value;
    bool isAdventure;
};

enum class StoryKind
{
    SET_ADVENTURE,
    CLEAR_ADVENTURE,
    SET_LEGACY,
    INCREMENT,
    DECREMENT,
    NONE
};

constexpr const char* STORY_KEYS[] = { "set_adventure_token", "clear_adventure_token", "set_legacy_token", "increment_legacy_counter",
    "decrement_legacy_counter" };

static const StoryWrite* write_find(const std::vector<StoryWrite>& writes, const char* name, bool isAdventure)
{
    for (auto write = writes.rbegin(); write != writes.rend(); write++)
        if (write->isAdventure == isAdventure && write->name == name) return &*write;
    return nullptr;
}

static int counter_read(const std::vector<StoryWrite>& writes, const char* name)
{
    auto write = write_find(writes, name, false);
    if (write) return write->value;

    MsvcString text;
    game::string_build(text, name);
    return counter_get(&text);
}

static bool is_adventure_token(const std::vector<StoryWrite>& writes, const char* name)
{
    auto write = write_find(writes, name, true);
    if (write) return write->value;

    auto tokens = (MsvcString**)(game::director_get() + DIRECTOR_ADVENTURE_TOKENS_OFFSET);
    for (auto token = tokens[0]; token < tokens[1]; token++)
        if (!strcmp(game::text_get(*token), name)) return true;
    return false;
}

static bool is_chapter_listed(uintptr_t list)
{
    auto chapter = game::text_get(*(MsvcString*)(game::director_get() + DIRECTOR_CHAPTER_OFFSET));
    auto count = game::gon_count(list);
    if (!count) return game::gon_text(list) && !strcmp(game::gon_text(list), chapter);

    for (int i = 0; i < count; i++)
        if (game::gon_text(game::gon_at(list, i)) && !strcmp(game::gon_text(game::gon_at(list, i)), chapter)) return true;
    return false;
}

// The game's own check, unless this block already wrote story state. Then the story kinds are mirrored over those writes,
// and kinds about the cat or party pass, as they can't change mid-block.
static bool is_requirement_met(uintptr_t requirements, uintptr_t cat, const std::vector<StoryWrite>& writes)
{
    if (!is_node(requirements)) return true;
    if (writes.empty()) return requirements_check(requirements, cat);

    for (int i = 0; i < game::gon_count(requirements); i++)
    {
        auto entry = game::gon_at(requirements, i);
        auto key = game::gon_key(entry);
        auto name = game::gon_text(game::gon_count(entry) ? game::gon_at(entry, 0) : entry);
        auto bound = [&](int index) { return game::gon_int(game::gon_count(entry) > index ? game::gon_at(entry, index) : 0, 0); };
        auto isToken = [&] { return name && (counter_read(writes, name) || is_adventure_token(writes, name)); };

        if (!strcmp(key, "has_token") && !isToken()) return false;
        if (!strcmp(key, "not_has_token") && isToken()) return false;
        if (!strcmp(key, "counter_minimum") && name && counter_read(writes, name) < bound(1)) return false;
        if (!strcmp(key, "counter_maximum") && name && counter_read(writes, name) > bound(1)) return false;
        if (!strcmp(key, "counter_range") && name && (counter_read(writes, name) < bound(1) || counter_read(writes, name) > bound(2))) return false;
        if (!strcmp(key, "is_chapter") && !is_chapter_listed(entry)) return false;
        if (!strcmp(key, "is_not_chapter") && is_chapter_listed(entry)) return false;
    }
    return true;
}

static void story_write(uintptr_t entry, const char* key, std::vector<StoryWrite>& writes)
{
    auto kind = StoryKind::NONE;
    for (int i = 0; i < (int)std::size(STORY_KEYS); i++)
        if (!strcmp(key, STORY_KEYS[i])) kind = (StoryKind)i;

    auto name = game::gon_text(entry);
    if (kind == StoryKind::NONE || !name) return;

    auto isAdventure = kind == StoryKind::SET_ADVENTURE || kind == StoryKind::CLEAR_ADVENTURE;
    auto value = kind == StoryKind::SET_ADVENTURE || kind == StoryKind::SET_LEGACY ? 1 : 0;
    if (kind == StoryKind::INCREMENT || kind == StoryKind::DECREMENT) value = counter_read(writes, name) + (kind == StoryKind::INCREMENT ? 1 : -1);
    writes.push_back({ name, value, isAdventure });
}

// Walks an outcome block in the order the game applies it, as the generator words it: the block, with its reward's rolled
// rarity inline, and each conditional's taken branch. Appends T or F per condition met.
static void path_walk(uintptr_t block, const char* rarity, uintptr_t cat, std::string& path, std::vector<StoryWrite>& writes)
{
    for (int i = 0; i < game::gon_count(block) && path.size() < PATH_LENGTH_MAX; i++)
    {
        auto entry = game::gon_at(block, i);
        auto key = game::gon_key(entry);
        auto isConditional = std::any_of(std::begin(CONDITIONAL_KEYS), std::end(CONDITIONAL_KEYS), [&](const char* k) { return !strcmp(key, k); });

        if (!strcmp(key, REWARD_FIELD) && rarity) path_walk(game::gon_child(entry, rarity), nullptr, cat, path, writes);
        else if (isConditional)
        {
            auto isMet = is_requirement_met(game::gon_child(entry, REQUIREMENTS_FIELD), cat, writes);
            path += isMet ? BRANCH_MET : BRANCH_UNMET;
            path_walk(game::gon_child(entry, isMet ? REWARD_FIELD : ELSE_FIELD), nullptr, cat, path, writes);
        }
        else story_write(entry, key, writes);
    }
}

// The branch path of one tier, as the generator keys its lines: rarity per tier, both rarities in turn for a neutral one.
static std::string path_get(uintptr_t event, uintptr_t option, int tier)
{
    std::string path;
    if (!requirements_check || !counter_get) return path;

    std::vector<StoryWrite> writes;
    auto cat = *(uintptr_t*)(event + EVENT_CAT_OFFSET);
    auto good = *(uintptr_t*)(option + OPTION_GOOD_OFFSET);
    auto bad = *(uintptr_t*)(option + OPTION_BAD_OFFSET);
    auto isGood = tier == VERY_POSITIVE || tier == POSITIVE || (tier == NEUTRAL && is_node(good));
    auto side = isGood ? good : bad;
    auto isRare = tier == VERY_POSITIVE || tier == VERY_NEGATIVE;

    path_walk(side, isRare ? RARE_FIELD : COMMON_FIELD, cat, path, writes);
    if (tier == NEUTRAL && has_rare_split(side)) path_walk(side, RARE_FIELD, cat, path, writes);
    return path;
}

// Mirrors WorldEvent::setupNonWheelRoll and the reward split, as chances instead of a roll.
static Odds odds_get(uintptr_t event, uintptr_t option)
{
    Odds odds = { .stat = -1 };
    auto good = *(uintptr_t*)(option + OPTION_GOOD_OFFSET);
    auto bad = *(uintptr_t*)(option + OPTION_BAD_OFFSET);
    auto statName = game::text_get(*(MsvcString*)(option + OPTION_STAT_OFFSET));
    auto isCoins = !strcmp(statName, COINS_STAT);

    if (!isCoins && (!is_node(good) || !is_node(bad)))
    {
        odds.tiers[NEUTRAL] = 1.0;
        return odds;
    }

    int stats[STAT_COUNT];
    int filter[STAT_COUNT];
    std::fill(std::begin(filter), std::end(filter), -1);
    stats_get(*(uintptr_t*)(event + EVENT_CAT_OFFSET), stats, filter, true, false);

    for (int i = 0; i < STAT_COUNT; i++)
        if (!strcmp(statName, STAT_NAMES[i])) odds.stat = i;

    auto value = odds.stat >= 0 ? stats[odds.stat] : STAT_NEUTRAL;
    auto isBest = odds.stat >= 0 && value == *std::max_element(stats, stats + STAT_COUNT);
    auto isWorst = odds.stat >= 0 && value == *std::min_element(stats, stats + STAT_COUNT);
    auto bestStat = (int)isBest - (int)isWorst;
    auto luck = stats[LUCK];

    auto fixedChance = *(double*)(option + OPTION_FIXED_CHANCE_OFFSET);
    auto step = (value + *(int*)(event + EVENT_BONUS_OFFSET) + BEST_STAT_WEIGHT * bestStat - *(int*)(event + EVENT_DIFFICULTY_OFFSET) + STAT_NEUTRAL) * CHANCE_STEP;
    auto x = std::clamp(step, 0.0, 1.0);
    auto chance = fixedChance > 0.0 ? fixedChance : CHANCE_FLOOR * (1.0 - x) + CHANCE_CEILING * x;
    auto goodChance = roll_below(fixedChance > 0.0 ? -0.0 : CHANCE_STEP * (STAT_NEUTRAL - luck), chance);

    if (isCoins) goodChance = inventory && *inventory && *(int*)(*inventory + INVENTORY_COINS_OFFSET) >= *(int*)(option + OPTION_COST_OFFSET);
    else if (is_fail_all_tagged()) goodChance = 0.0;

    auto rareWeight = RARE_BEST_STAT_WEIGHT * bestStat + CHANCE_STEP * (luck - STAT_NEUTRAL);
    auto goodRare = is_node(good) && has_rare_split(good) ? roll_below(-rareWeight, RARE_CHANCE) : 0.0;
    auto badRare = is_node(bad) && has_rare_split(bad) ? roll_below(rareWeight, RARE_CHANCE) : 0.0;
    odds.tiers[VERY_POSITIVE] = goodChance * goodRare;
    odds.tiers[POSITIVE] = goodChance * (1.0 - goodRare);
    odds.tiers[NEGATIVE] = (1.0 - goodChance) * (1.0 - badRare);
    odds.tiers[VERY_NEGATIVE] = (1.0 - goodChance) * badRare;
    return odds;
}

// Integer percents that always add up to 100: normalize, round down, then hand the leftover points to the largest
// remainders.
static void percents_get(const Odds& odds, int* percents)
{
    double remainders[TIER_COUNT];
    auto sum = 0.0;
    auto total = 0;
    for (auto chance : odds.tiers)
        sum += chance;

    for (int i = 0; i < TIER_COUNT; i++)
    {
        auto scaled = sum > 0.0 ? odds.tiers[i] / sum * PERCENT : 0.0;
        percents[i] = (int)std::floor(scaled);
        remainders[i] = scaled - percents[i];
        total += percents[i];
    }

    for (; total < PERCENT; total++)
    {
        auto largest = std::max_element(remainders, remainders + TIER_COUNT) - remainders;
        percents[largest]++;
        remainders[largest] = -1.0;
    }
}

static std::wstring localized_get(const char* key)
{
    MsvcString text;
    game::wide_localize(text, key);
    std::wstring result = game::wide_text_get(text);
    game::wide_destroy(text);
    return result;
}

// Generated text for an option, keyed EVENT_OUTCOME_<EVENT>_<OPTION>_<SUFFIX>, or empty when the mod has none.
static std::wstring outcome_get(uintptr_t event, uintptr_t option, const char* suffix)
{
    auto node = *(uintptr_t*)(option + OPTION_NODE_OFFSET);
    if (!node) return L"";

    char key[OUTCOME_KEY_LENGTH_MAX];
    auto length = snprintf(key, sizeof(key), "%s%s_%s_%s", OUTCOME_PREFIX, game::text_get(*(MsvcString*)(event + EVENT_NAME_OFFSET)),
        game::gon_key(node), suffix);
    if (length <= 0 || length >= (int)sizeof(key)) return L"";

    for (auto c = key; *c; c++)
        *c = (char)toupper(*c);

    auto text = localized_get(key);
    return text == std::wstring(key, key + strlen(key)) ? L"" : text;
}

// A tier's line for the branch its conditions take, worked out once per hovered option since it may query the save.
static std::wstring outcome_branch_get(uintptr_t event, uintptr_t option, int tier)
{
    static uintptr_t cachedEvent;
    static uintptr_t cachedOption;
    static std::string paths[TIER_COUNT];
    if (cachedOption != option || cachedEvent != event)
    {
        cachedEvent = event;
        cachedOption = option;
        for (int i = 0; i < TIER_COUNT; i++)
            paths[i] = path_get(event, option, i);
    }

    char suffix[OUTCOME_KEY_LENGTH_MAX];
    snprintf(suffix, sizeof(suffix), "%s_%s", TIER_SUFFIXES[tier], paths[tier].c_str());
    auto outcome = paths[tier].empty() ? L"" : outcome_get(event, option, suffix);
    return outcome.empty() ? outcome_get(event, option, TIER_SUFFIXES[tier]) : outcome;
}

static void field_wide_set(uint8_t* info, const char* field, const std::wstring& text)
{
    MsvcString wide;
    game::wide_build(wide, text.c_str());
    game::tooltip_field_set(info, field, wide);
    game::wide_destroy(wide);
}

// Swaps a fresh keyword tooltip's status icon for an icon fitted to its slot. With none, the title moves left over the empty
// slot. The status icon stays hidden afterwards, so this runs once per clip.
static void slot_fill(uintptr_t renderer, IconCreate create, const char* data, float scale)
{
    auto root = game::tooltip_root_get(renderer);
    auto slot = game::child_get(root, SUB_ICON_DEPTH);
    auto name = game::child_get(root, SUB_NAME_DEPTH);
    auto desc = game::child_get(root, SUB_DESC_DEPTH);
    if (!game::is_visible(slot) || !name || !desc) return;

    game::display_hide(slot);
    auto icon = create ? create(data) : 0;
    auto at = game::matrix_get(slot);
    if (icon)
    {
        game::matrix_set(icon, { scale, scale, 0.0f, 0.0f, at.x, at.y });
        game::child_add(root, icon);
        return;
    }

    auto title = game::matrix_get(name);
    title.x = game::matrix_get(desc).x;
    game::matrix_set(name, title);
}

static uintptr_t portrait_create(const char* stem)
{
    char symbol[OUTCOME_KEY_LENGTH_MAX];
    snprintf(symbol, sizeof(symbol), "%s%s", stem, PORTRAIT_SUFFIX);
    return game::display_create(symbol);
}

static uintptr_t item_icon_get(const char* key)
{
    MsvcString keyString;
    game::string_build(keyString, key);
    auto icon = item_icon_create(game::database_get(), &keyString, nullptr, 0);
    game::string_destroy(keyString);
    return icon;
}

static void indent_remove(uintptr_t renderer, const char*)
{
    slot_fill(renderer, nullptr, nullptr, 0.0f);
}

static void portrait_place(uintptr_t renderer, const char* stem)
{
    slot_fill(renderer, portrait_create, stem, PORTRAIT_SCALE);
}

static void item_icon_place(uintptr_t renderer, const char* key)
{
    slot_fill(renderer, item_icon_get, key, ITEM_ICON_SCALE);
}

// A gray keyword tooltip with an empty icon slot, shown once its callback and fields are in.
static void sub_build(uint8_t* info)
{
    game::tooltip_build(info, SUB_TOOLTIP_CLIP);
    game::tooltip_delay_set(info, SUB_TOOLTIP_DELAY);
    game::tooltip_frame_set(info, ICON_CHILD, NO_ICON_FRAME);
    game::tooltip_field_clear(info, STACKS_FIELD);
}

static void sub_show(const SubEntry& entry, uint8_t* info)
{
    char id[ID_LENGTH_MAX];
    snprintf(id, sizeof(id), "eventsub%d", entry.index);
    game::tooltip_show(id, info, TooltipLevel::SUB);
}

// A unit: its name and description, with its portrait when one exists. Fields: portrait stem, name key, desc key.
static void unit_show(const SubEntry& entry)
{
    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    sub_build(info);
    game::tooltip_field_localize(info, TITLE_FIELD, entry.fields[1]);
    game::tooltip_field_localize(info, DESC_FIELD, entry.fields[2]);
    game::tooltip_callback_set(info, portrait_place, entry.fields[0]);
    sub_show(entry, info);
}

// A name and desc key, like a weather or a keyword whose only text needs a stack count, filled in the way the game's own
// status tooltips do. Fields: icon frame, name key, desc key, stacks.
static void stacked_show(const SubEntry& entry)
{
    auto frame = atoi(entry.fields[0]);
    auto stacks = atoi(entry.fields[3]);
    const int values[] = { stacks, std::abs(stacks), -stacks };
    auto desc = localized_get(entry.fields[2]);
    for (int i = 0; i < (int)std::size(STACK_SLOTS); i++)
        for (auto at = desc.find(STACK_SLOTS[i]); at != std::wstring::npos; at = desc.find(STACK_SLOTS[i]))
            desc.replace(at, wcslen(STACK_SLOTS[i]), std::to_wstring(values[i]));

    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    sub_build(info);
    if (frame > 0) game::tooltip_frame_set(info, ICON_CHILD, frame - 1);
    else game::tooltip_callback_set(info, indent_remove, nullptr);
    game::tooltip_field_localize(info, TITLE_FIELD, entry.fields[1]);
    field_wide_set(info, DESC_FIELD, desc);
    sub_show(entry, info);
}

static void item_field_set(uint8_t* info, const char* field, ItemText text_get, Equipment& equipment)
{
    MsvcString text = {};
    text_get(game::database_get(), &text, &equipment);
    game::tooltip_field_set(info, field, text);
    game::wide_destroy(text);
}

// An item as the game words it, stats, curses and uses included, on a fresh copy of it, with its icon.
// Items rolled when found carry their own generated text key instead.
static void item_show(const SubEntry& entry)
{
    auto item = game::gon_child(game::database_get() + DATABASE_ITEMS_OFFSET, entry.fields[0]);
    auto durability = game::gon_child(item, DURABILITY_FIELD);
    auto auxText = game::gon_text(game::gon_child(item, AUX_TEXT_FIELD));
    if (game::gon_count(durability)) durability = game::gon_at(durability, 0);

    Equipment equipment = { .uses = game::gon_int(durability, EQUIPMENT_NO_USES), .aux = game::gon_int(game::gon_child(item, AUX_FIELD), 0),
        .flags = EQUIPMENT_DEFAULT_FLAGS, .order = EQUIPMENT_DEFAULT_ORDER, .chapter = EQUIPMENT_NO_CHAPTER };
    game::string_build(equipment.key, entry.fields[0]);
    game::string_build(equipment.auxText, auxText ? auxText : "");

    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    sub_build(info);
    item_field_set(info, TITLE_FIELD, item_name_get, equipment);
    if (*entry.fields[1]) game::tooltip_field_localize(info, DESC_FIELD, entry.fields[1]);
    else item_field_set(info, DESC_FIELD, item_desc_get, equipment);
    game::tooltip_callback_set(info, item_icon_place, entry.fields[0]);
    sub_show(entry, info);
    game::string_destroy(equipment.auxText);
    game::string_destroy(equipment.key);
}

static void keyword_add(KeywordList& list, const SubEntry& entry)
{
    if (list.last == list.end) return;

    auto& keyword = *list.last++;
    game::string_build(keyword.key, entry.fields[0]);
    keyword.isAbility = entry.type == SUB_ABILITY;
    keyword.isPassive = entry.type == SUB_PASSIVE;
    keyword.stacks = entry.type == SUB_KEYWORD ? atoi(entry.fields[1]) : keyword.isPassive ? PASSIVE_LEVEL : 0;
}

// Gray side tooltips for the statuses, passives, abilities, items, units and weathers an option's outcomes mention, from the
// generated SUBS entry: typed entries separated by '|'. Keywords, passives and abilities go to the game's own secondary
// keyword tooltips in one call, since that call numbers its boxes from one.
static void subs_show(uintptr_t event, uintptr_t option)
{
    auto subs = outcome_get(event, option, SUBS_SUFFIX);
    std::string entries(subs.begin(), subs.end());
    KeywordEntry keywords[SUBS_MAX] = {};
    KeywordList list = { keywords, keywords, keywords + SUBS_MAX };
    SubEntry entry = {};

    for (size_t start = 0; start < entries.size(); entry.index++)
    {
        auto end = std::min(entries.find(SUB_SEPARATOR, start), entries.size());
        auto text = entries.substr(start, end - start);
        start = end + 1;
        memset(entry.fields, 0, sizeof(entry.fields));
        if (sscanf(text.c_str(), " %c %127s %127s %127s %127s", &entry.type, entry.fields[0], entry.fields[1], entry.fields[2],
            entry.fields[3]) < 2)
            continue;

        switch (entry.type)
        {
            case SUB_KEYWORD:
            case SUB_PASSIVE:
            case SUB_ABILITY:
                if (keyword_tooltips_show) keyword_add(list, entry);
                break;
            case SUB_ITEM:
                if (item_name_get && item_desc_get && item_icon_create && game::database_get()) item_show(entry);
                break;
            case SUB_UNIT:
                unit_show(entry);
                break;
            case SUB_STACKED:
                stacked_show(entry);
                break;
        }
    }

    if (list.last != list.first) keyword_tooltips_show(&list, 0, SUB_TOOLTIP_DELAY);
    for (auto keyword = list.first; keyword < list.last; keyword++)
        game::string_destroy(keyword->key);
}

static void tooltip_show(uintptr_t event, uintptr_t option, const Odds& odds)
{
    int percents[TIER_COUNT];
    percents_get(odds, percents);

    std::wstring lines;
    for (int i = 0; i < TIER_COUNT; i++)
    {
        if (!percents[i] && odds.tiers[i] <= 0.0) continue;

        if (!lines.empty()) lines += L"\n";
        lines += TIER_STYLES[i][0] + localized_get(TIER_KEYS[i]) + TIER_STYLES[i][1] + L" " + std::to_wstring(percents[i]) + L"%";
        auto outcome = outcome_branch_get(event, option, i);
        if (!outcome.empty()) lines += L"\n" + outcome;
    }

    std::wstring title = game::wide_text_get(*(MsvcString*)(option + OPTION_LABEL_OFFSET));
    if (odds.stat >= 0) title = L"[img:" + std::wstring(STAT_NAMES[odds.stat], STAT_NAMES[odds.stat] + strlen(STAT_NAMES[odds.stat])) + L"] " + title;
    char id[ID_LENGTH_MAX];
    snprintf(id, sizeof(id), "eventodds%llx", (unsigned long long)(option & 0xffffff));

    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    game::tooltip_build(info, TOOLTIP_CLIP);
    field_wide_set(info, TITLE_FIELD, title);
    field_wide_set(info, DESC_FIELD, lines);
    game::tooltip_show(id, info, TooltipLevel::MAIN);
    subs_show(event, option);
}

// Sub tooltips that overflow the screen's height wrap into another column, which starts level with the main tooltip
// instead of with the topmost box placed so far. The game's own clamp still keeps it on screen.
static void column_top_patch()
{
    auto layout = image.vtable_slot_get(TOOLTIP_RTTI, TOOLTIP_LAYOUT_SLOT);
    auto at = layout ? image.immediate_find_in(COLUMN_TOP_MIN, layout) : 0;
    logger.write("event_odds: column top %p", (void*)at);
    if (!at) return;

    DWORD protection;
    auto jump = (uint8_t*)(at + COLUMN_TOP_JUMP);
    VirtualProtect(jump, 1, PAGE_EXECUTE_READWRITE, &protection);
    *jump = JUMP_SHORT;
    VirtualProtect(jump, 1, protection, &protection);
}

// The hovered option button's click callback is the game's own lambda holding the event and the option.
void EventOdds::update(uintptr_t event)
{
    if (!optionLambdaVtable || !game::is_tooltip_ready()) return;

    auto button = game::button_hovered_get(event, false);
    auto callback = button ? *(uintptr_t**)(button + BUTTON_CALLBACK_OFFSET) : nullptr;
    if (!callback || callback[0] != optionLambdaVtable || callback[1] != event) return;

    tooltip_show(event, callback[2], odds_get(event, callback[2]));
}

void EventOdds::load()
{
    if (!settings.is_enabled("event_odds") || !game::is_loaded()) return;

    auto failReference = image.reference_find(ROLL_ANCHOR);
    auto choice = image.function_find(CHOICE_ANCHOR);
    stats_get = (Stats)image.function_find(STATS_ANCHOR, ROLL_ANCHOR);
    tag_check = failReference ? (TagCheck)image.call_find(failReference, CallSide::AFTER) : nullptr;
    inventory = choice ? (uintptr_t*)image.global_find(choice, INVENTORY_COINS_OFFSET) : nullptr;
    auto vtable = image.vtable_find(OPTION_LAMBDA_RTTI);

    auto itemClip = image.reference_find_in(ITEM_CLIP_ANCHOR, (void*)image.function_find(ITEM_TOOLTIP_ANCHOR));
    auto itemDesc = image.reference_find(ITEM_DESC_ANCHOR);
    keyword_tooltips_show = (KeywordTooltipsShow)image.function_find(KEYWORD_TOOLTIPS_ANCHOR);
    item_name_get = itemClip ? (ItemText)image.call_find(itemClip, CallSide::AFTER, ITEM_NAME_CALL) : nullptr;
    item_desc_get = itemDesc ? (ItemText)image.function_find_containing(itemDesc) : nullptr;
    item_icon_create = (ItemIconCreate)image.function_find(ITEM_ICON_ANCHOR);
    requirements_check = (RequirementsCheck)image.function_find(REQUIREMENTS_ANCHOR);
    auto counterReference = image.reference_find(COUNTER_ANCHOR);
    auto counter = counterReference ? image.call_find(counterReference, CallSide::AFTER, COUNTER_CALL) : 0;
    counter_get = counter && image.reference_find_in(COUNTER_CHECK_ANCHOR, (void*)counter) ? (CounterGet)counter : nullptr;

    logger.write("event_odds: stats %p, tag check %p, inventory %p, option lambda %p", (void*)stats_get, (void*)tag_check,
        (void*)inventory, (void*)vtable);
    logger.write("event_odds: requirements %p, counter %p", (void*)requirements_check, (void*)counter_get);
    logger.write("event_odds: keyword tooltips %p, item name %p, item desc %p, item icon %p, portraits %d", (void*)keyword_tooltips_show,
        (void*)item_name_get, (void*)item_desc_get, (void*)item_icon_create, game::is_display_ready());
    if (stats_get && tag_check) optionLambdaVtable = vtable;
    column_top_patch();
}
