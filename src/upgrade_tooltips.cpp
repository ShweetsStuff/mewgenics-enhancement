#include "upgrade_tooltips.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <string>

UpgradeTooltips upgradeTooltips;

constexpr char COLLECTOR_ANCHOR[] = "start_reloaded";
constexpr char COLLECTOR_CALLER_ANCHOR[] = "aux_tooltip_hint";
constexpr int PUSH_CALL = 6;
constexpr uintptr_t DATABASE_ABILITIES_OFFSET = 0x198;
constexpr uintptr_t DATABASE_ITEMS_OFFSET = 0x5b8;
constexpr uintptr_t DATABASE_PASSIVES_OFFSET = 0x878;
constexpr char BASE_LEVEL[] = "1";
constexpr char UPGRADE_LEVEL[] = "2";
constexpr int UPGRADE_LEVEL_NUMBER = 2;

enum class CollectMode : char
{
    DIRECT,
    RECURSIVE
};

using Collect = void (*)(uintptr_t database, uintptr_t node, uintptr_t entries, CollectMode mode, uintptr_t seen);
using Push = void (*)(uintptr_t entries, KeywordEntry* entry);

static Collect collect_original;
static Push push;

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

void UpgradeTooltips::load()
{
    if (!settings.is_enabled("upgrade_tooltips") || !game::is_loaded()) return;

    auto collect = image.function_find(COLLECTOR_ANCHOR, COLLECTOR_CALLER_ANCHOR);
    auto reload = collect ? image.reference_find_in(COLLECTOR_ANCHOR, (void*)collect) : 0;
    push = reload ? (Push)image.call_find(reload, CallSide::AFTER, PUSH_CALL) : nullptr;
    auto status = push ? MH_CreateHook((void*)collect, (void*)collect_hook, (void**)&collect_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("upgrade_tooltips: collector %p, push %p, %s", (void*)collect, (void*)push, MH_StatusToString(status));
}
