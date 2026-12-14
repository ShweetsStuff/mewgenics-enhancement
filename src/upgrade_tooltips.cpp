#include "upgrade_tooltips.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

UpgradeTooltips upgradeTooltips;

constexpr char COLLECTOR_ANCHOR[] = "start_reloaded";
constexpr char COLLECTOR_CALLER_ANCHOR[] = "aux_tooltip_hint";
constexpr char SHOW_ANCHOR[] = "AuxPassiveTooltip";
constexpr char PASSIVE_SUFFIX[] = "|Passive";
constexpr int PUSH_CALL = 6;
constexpr int CONTAINS_CALL = 1;
constexpr uintptr_t DATABASE_ABILITIES_OFFSET = 0x198;
constexpr uintptr_t DATABASE_ITEMS_OFFSET = 0x5b8;
constexpr uintptr_t DATABASE_PASSIVES_OFFSET = 0x878;
constexpr char BASE_LEVEL[] = "1";
constexpr char UPGRADE_LEVEL[] = "2";
constexpr int UPGRADE_LEVEL_NUMBER = 2;
constexpr char MUTATIONS_ANCHOR[] = "HOUSE_CAT_INFO_HAS_MUTATIONS";
constexpr char MUTATION_ANCHOR[] = "MutationTooltip";
constexpr int MUTATION_FIND_CALL = 3;
constexpr double MUTATION_KEYWORD_SCALE = 0.5;

enum class CollectMode : char
{
    DIRECT,
    RECURSIVE
};

using Collect = void (*)(uintptr_t database, uintptr_t node, uintptr_t entries, CollectMode mode, uintptr_t seen);
using Push = void (*)(uintptr_t entries, KeywordEntry* entry);
using Show = uintptr_t (*)(uintptr_t entries, uintptr_t owner, double scale);
using Contains = bool (*)(uintptr_t strings, MsvcString* text);
using MutationFind = uintptr_t (*)(uintptr_t database, uintptr_t id, uintptr_t part);
using MutationsShow = void (*)(uintptr_t parts, uintptr_t tooltip);

// A keyword entry list laid out as the game's vector. Kept between frames so its buffer is reused.
struct KeywordEntries
{
    KeywordEntry* begin;
    KeywordEntry* end;
    KeywordEntry* capacity;
};

static Collect collect_original;
static Push push;
static Show show_original;
static Contains contains_original;
static MutationFind mutation_find_original;
static MutationsShow mutations_show_original;
static KeywordEntries mutationEntries;
static std::vector<uintptr_t> mutationNodes;
static std::vector<std::string> shadowedKeys;
static bool isMutationsShowing;

// The passive whose base level block is this node, remembered for the last node asked, since the same one is hovered
// for many frames.
static uintptr_t passive_find(uintptr_t passives, uintptr_t node)
{
    static uintptr_t lastNode;
    static uintptr_t lastPassive;
    if (node == lastNode) return lastPassive;

    lastNode = node;
    lastPassive = 0;
    for (int i = 0; i < game::gon_count(passives) && !lastPassive; i++)
    {
        auto passive = game::gon_at(passives, i);
        if (game::gon_child(passive, BASE_LEVEL) == node) lastPassive = passive;
    }

    return lastPassive;
}

static void upgrade_push(uintptr_t database, uintptr_t entries, KeywordEntry& entry, uintptr_t upgrade)
{
    push(entries, &entry);
    collect_original(database, upgrade, entries, CollectMode::RECURSIVE, 0);
    game::string_destroy(entry.key);
}

// The game collects a tooltip's side boxes from the hovered ability block or passive level block, starting with no seen set.
// An ability upgrades to the same key ending in 2, and a passive to its level 2 block.
static void collect_hook(uintptr_t database, uintptr_t node, uintptr_t entries, CollectMode mode, uintptr_t seen)
{
    collect_original(database, node, entries, mode, seen);
    if (mode != CollectMode::RECURSIVE || seen) return;

    auto key = std::string(game::gon_key(node));
    auto passive = passive_find(database + DATABASE_PASSIVES_OFFSET, node);
    auto upgrade = game::gon_child(database + DATABASE_ABILITIES_OFFSET, (key + UPGRADE_LEVEL).c_str());
    KeywordEntry entry = {};

    if (passive && game::gon_count(game::gon_child(passive, UPGRADE_LEVEL)))
    {
        game::string_build(entry.key, game::gon_key(passive));
        entry.stacks = UPGRADE_LEVEL_NUMBER;
        entry.isPassive = true;
        upgrade_push(database, entries, entry, game::gon_child(passive, UPGRADE_LEVEL));
    }
    else if (game::gon_count(upgrade) && game::gon_child(database + DATABASE_ITEMS_OFFSET, key.c_str()) != node)
    {
        game::string_build(entry.key, game::gon_key(upgrade));
        entry.isAbility = true;
        upgrade_push(database, entries, entry, upgrade);
    }
}

// The box display shows a passive once by name, so an upgrade entry after its base passive (as on syringes) would be dropped.
// Each such upgrade gets past that name check once.
static uintptr_t show_hook(uintptr_t entries, uintptr_t owner, double scale)
{
    auto begin = *(KeywordEntry**)entries;
    auto end = *(KeywordEntry**)(entries + sizeof(uintptr_t));

    for (auto entry = begin; entry != end; entry++)
    {
        auto key = game::text_get(entry->key);
        auto isBase = [&](KeywordEntry& other) { return other.isPassive && other.stacks != entry->stacks && !strcmp(game::text_get(other.key), key); };
        if (entry->isPassive && entry->stacks == UPGRADE_LEVEL_NUMBER && std::any_of(begin, entry, isBase)) shadowedKeys.push_back(std::string(key) + PASSIVE_SUFFIX);
    }

    auto result = show_original(entries, owner, scale);
    shadowedKeys.clear();
    return result;
}

static bool contains_hook(uintptr_t strings, MsvcString* text)
{
    auto isFound = contains_original(strings, text);
    if (!isFound || shadowedKeys.empty()) return isFound;

    auto shadowed = std::find(shadowedKeys.begin(), shadowedKeys.end(), game::text_get(*text));
    if (shadowed == shadowedKeys.end()) return isFound;

    shadowedKeys.erase(shadowed);
    return false;
}

// The game looks up each mutation's block while it builds a cat's mutation boxes. Its keywords are collected on the way.
static uintptr_t mutation_find_hook(uintptr_t database, uintptr_t id, uintptr_t part)
{
    auto node = mutation_find_original(database, id, part);
    if (!isMutationsShowing || std::find(mutationNodes.begin(), mutationNodes.end(), node) != mutationNodes.end()) return node;

    mutationNodes.push_back(node);
    collect_original(database, node, (uintptr_t)&mutationEntries, CollectMode::RECURSIVE, 0);
    return node;
}

// A cat's mutation boxes are side boxes of the "has mutations" tooltip, built without their keywords.
// The keywords of every mutation shown are added as further side boxes.
static void mutations_show_hook(uintptr_t parts, uintptr_t tooltip)
{
    isMutationsShowing = true;
    mutations_show_original(parts, tooltip);
    isMutationsShowing = false;

    if (mutationEntries.begin != mutationEntries.end) show_original((uintptr_t)&mutationEntries, 0, MUTATION_KEYWORD_SCALE);
    for (auto entry = mutationEntries.begin; entry != mutationEntries.end; entry++)
        game::string_destroy(entry->key);

    mutationEntries.end = mutationEntries.begin;
    mutationNodes.clear();
}

void UpgradeTooltips::load()
{
    if (!settings.is_enabled("upgrade_tooltips") || !game::is_loaded()) return;

    auto collect = image.function_find(COLLECTOR_ANCHOR, COLLECTOR_CALLER_ANCHOR);
    auto reload = collect ? image.reference_find_in(COLLECTOR_ANCHOR, (void*)collect) : 0;
    push = reload ? (Push)image.call_find(reload, CallSide::AFTER, PUSH_CALL) : nullptr;
    auto status = push ? MH_CreateHook((void*)collect, (void*)collect_hook, (void**)&collect_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("upgrade_tooltips: collector %p, push %p, %s", (void*)collect, (void*)push, MH_StatusToString(status));

    auto show = image.function_find(SHOW_ANCHOR);
    auto passiveCheck = show ? image.reference_find_in(PASSIVE_SUFFIX, (void*)show) : 0;
    auto contains = passiveCheck ? image.call_find(passiveCheck, CallSide::AFTER, CONTAINS_CALL) : 0;
    auto showStatus = contains ? MH_CreateHook((void*)show, (void*)show_hook, (void**)&show_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    auto containsStatus = showStatus == MH_OK ? MH_CreateHook((void*)contains, (void*)contains_hook, (void**)&contains_original) : showStatus;
    logger.write("upgrade_tooltips: display %p, contains %p, %s", (void*)show, (void*)contains, MH_StatusToString(containsStatus));

    auto mutationsShow = containsStatus == MH_OK && status == MH_OK ? image.function_find(MUTATIONS_ANCHOR) : 0;
    auto mutationReference = mutationsShow ? image.reference_find_in(MUTATION_ANCHOR, (void*)mutationsShow) : 0;
    auto mutationFind = mutationReference ? image.call_find(mutationReference, CallSide::AFTER, MUTATION_FIND_CALL) : 0;
    auto mutationsStatus = mutationFind ? MH_CreateHook((void*)mutationsShow, (void*)mutations_show_hook, (void**)&mutations_show_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    auto mutationStatus = mutationsStatus == MH_OK ? MH_CreateHook((void*)mutationFind, (void*)mutation_find_hook, (void**)&mutation_find_original) : mutationsStatus;
    logger.write("upgrade_tooltips: mutations %p, find %p, %s", (void*)mutationsShow, (void*)mutationFind, MH_StatusToString(mutationStatus));
}
