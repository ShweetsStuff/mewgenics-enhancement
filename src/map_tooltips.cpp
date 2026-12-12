#include "map_tooltips.hpp"
#include "battle_preview.hpp"
#include "encounter_preview.hpp"
#include "game.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

MapTooltips mapTooltips;

constexpr int NODE_TYPE_COUNT = 19;
constexpr int NODE_TYPE_EXIT = 3;
constexpr int NODE_TYPE_HOME = 4;
constexpr int NODE_TYPE_BATTLE = 5;
constexpr int NODE_TYPE_HARD = 6;
constexpr int NODE_TYPE_BOSS = 8;
constexpr int BUTTON_DISABLED = 4;
constexpr int KEY_LENGTH_MAX = 64;
constexpr double TICK_SECONDS = 1.0 / 60.0;
constexpr double SHAKE_SECONDS = 0.3;
constexpr double SHAKE_AMPLITUDE = 6.0;
constexpr double SHAKE_FREQUENCY = 18.0;
constexpr double TWO_PI = 6.283185307179586;
constexpr char TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char TITLE_FIELD[] = "itemname";
constexpr char DESC_FIELD[] = "desc";
constexpr char HARD_PATH_CHILD[] = "MAP_HARDPATH_BANNER";
constexpr char HARD_PATH_KEY[] = "HARDPATH";
constexpr char SHOP_KEY[] = "SHOP";
constexpr char ASH_SHOP_KEY[] = "SHOP_ASH";
constexpr char CORPSE_ART_PREFIX[] = "MapNode_Dead";
constexpr char LEVEL_EXTENSION = '.';
constexpr char ASH_AREA[] = "theend";
constexpr char HOVER_SOUND[] = "Map_Node_Hover";
constexpr char ERROR_SOUND[] = "MainMenu_Button_Settings_Press";
constexpr char LABEL_OVER[] = "over";
constexpr char LABEL_CLEARED_UP[] = "cleared_up";
constexpr char LABEL_NONE[] = "";
constexpr uintptr_t MAP_NODE_COUNT_OFFSET = 0x7c;
constexpr uintptr_t MAP_NODES_OFFSET = 0x80;
constexpr uintptr_t MAP_ART_OFFSET = 0x90;
constexpr uintptr_t MAP_IS_ENTERED_OFFSET = 0x1e8;
constexpr uintptr_t MAP_ENTER_ZOOM_OFFSET = 0x210;
constexpr uintptr_t NODE_LEVEL_OFFSET = 0x50;
constexpr uintptr_t NODE_ART_OFFSET = 0xb0;
constexpr uintptr_t NODE_TYPE_OFFSET = 0x158;
constexpr uintptr_t NODE_IS_VISITED_OFFSET = 0x188;
constexpr uintptr_t NODE_IS_HIDDEN_OFFSET = 0x18a;
constexpr uintptr_t NODE_BUTTON_OFFSET = 0x198;
constexpr uintptr_t BUTTON_CLIP_OFFSET = 0x48;
constexpr uintptr_t BUTTON_STATE_OFFSET = 0x2f0;
constexpr uintptr_t BUTTON_OVER_LABEL_OFFSET = 0x320;
constexpr uintptr_t BUTTON_DOWN_LABEL_OFFSET = 0x340;
constexpr uintptr_t BUTTON_DISABLED_LABEL_OFFSET = 0x380;
constexpr uintptr_t CLIP_X_OFFSET = 0x70;
constexpr uintptr_t DIRECTOR_AREA_OFFSET = 0x6e8;

// Tooltip text key stem per node type, or null for nodes without one (none, bonus, empty, any).
constexpr const char* NODE_KEYS[NODE_TYPE_COUNT] = { nullptr, "NPC", "START", "EXIT", "HOME", "BATTLE", "HARD", "MINIBOSS", "BOSS",
    "EVENT", "EVENT", "SPECIALEVENT", SHOP_KEY, "LOOT", "FURNITURE", "FOOD", nullptr, nullptr, nullptr };

// Type stem + level (an exit's level is its destination map) for nodes with their own text.
// Exits keep the plain exit title.
constexpr const char* LEVEL_KEYS[] = {
    "LOOT_TREASUREHARD", "LOOT_TREASURE_FURNITUREBOX", "LOOT_TREASURE_MEDFURNITUREBOX", "LOOT_TREASURE_RAREFURNITUREBOX",
    "LOOT_TREASURE_SMALLMONEYBAG", "LOOT_TREASURE_LARGEMONEYBAG", "LOOT_TREASURE_SMALLMETEOR", "LOOT_TREASURE_LARGEMETEOR",
    "LOOT_TREASURE_ABILITYNEEDLE", "LOOT_TREASURE_GLOWINGBONE", "LOOT_TREASURE_ANCESTORSSKULL", "LOOT_TREASURE_IRRADIATEDOBJECT",
    "SHOP_WATERSHOP", "SHOP_WATERSHOPCHEAP", "SHOP_BUTCHQUESTMEDICINESHOP",
    "SPECIALEVENT_CRATERWEATHEREVENT", "SPECIALEVENT_STACYMUTANT1",
    "SPECIALEVENT_QUEST_THROBBINGARTERY", "SPECIALEVENT_QUEST_THROBBINGARTERY2", "SPECIALEVENT_QUEST_WALLOFFLESH",
    "SPECIALEVENT_QUEST_WALLOFFLESH2", "SPECIALEVENT_QUEST_MEATWORLDALTAR",
    "SPECIALEVENT_QUEST_MOONOBELISK", "SPECIALEVENT_QUEST_MOONOBELISKRAISED", "SPECIALEVENT_QUEST_MOONOBELISKGLOWING",
    "SPECIALEVENT_QUEST_COREOBELISK", "SPECIALEVENT_QUEST_COREOBELISKRAISED", "SPECIALEVENT_QUEST_COREOBELISKGLOWING",
    "SPECIALEVENT_QUEST_DIMENSIONXPORTAL", "SPECIALEVENT_QUEST_VOLCANO", "SPECIALEVENT_QUEST_ORB",
    "SPECIALEVENT_QUEST_BROKENTIMEMACHINE", "SPECIALEVENT_QUEST_TIMEMACHINE", "SPECIALEVENT_QUEST_TIMEMACHINEICEAGE",
    "SPECIALEVENT_QUEST_TIMEMACHINEFUTURE", "SPECIALEVENT_QUEST_TIMEMACHINEJURASSIC", "SPECIALEVENT_QUEST_TIMEMACHINETHEEND",
    "SPECIALEVENT_QUEST_DEADKING", "SPECIALEVENT_QUEST_DIMENSIONXRIFT", "SPECIALEVENT_QUEST_DEADGOD",
    "EXIT_SEWERS", "EXIT_JUNKYARD", "EXIT_CAVES", "EXIT_BONEYARD", "EXIT_MEATWORLD", "EXIT_DESERT", "EXIT_CRATER", "EXIT_MOON",
    "EXIT_BUNKER", "EXIT_CORE", "EXIT_DIMENSIONX", "EXIT_LAB", "EXIT_ICEAGE", "EXIT_JURASSIC", "EXIT_FUTURE", "EXIT_THEEND",
    "EXIT_ENDOFTIME", "HOME_QUEST_DEADKING", "HOME_QUEST_DIMENSIONXRIFT", "HOME_QUEST_DEADGOD" };

struct Shake
{
    uintptr_t clip = 0;
    double time = 0.0;
    float baseX = 0.0f;
};

static uintptr_t hoveredNode;
static uintptr_t currentMap;
static Shake shake;
static bool isPressHandled;
static bool isEnabled;

static bool is_battle(uintptr_t node)
{
    auto type = node ? *(int*)(node + NODE_TYPE_OFFSET) : 0;
    return type >= NODE_TYPE_BATTLE && type <= NODE_TYPE_BOSS;
}

// Shows a title + description tooltip this tick from MAPNODE_<titleStem>_NAME / MAPNODE_<descStem>_DESC keys.
// Battle nodes show their enemy roster in place of the description.
static void tooltip_show(const char* titleStem, const char* descStem, uintptr_t node)
{
    if (!game::is_tooltip_ready()) return;

    char id[KEY_LENGTH_MAX];
    char titleKey[KEY_LENGTH_MAX];
    char descKey[KEY_LENGTH_MAX];
    snprintf(id, sizeof(id), "mapnode_%s_%p", descStem, is_battle(node) ? (void*)node : nullptr);
    snprintf(titleKey, sizeof(titleKey), "MAPNODE_%s_NAME", titleStem);
    snprintf(descKey, sizeof(descKey), "MAPNODE_%s_DESC", descStem);

    alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
    game::tooltip_build(info, TOOLTIP_CLIP);
    game::tooltip_field_localize(info, TITLE_FIELD, titleKey);
    if (is_battle(node))
    {
        game::tooltip_field_clear(info, DESC_FIELD);
        battlePreview.tooltip_attach(info, currentMap, node);
    }
    else game::tooltip_field_localize(info, DESC_FIELD, descKey);
    game::tooltip_show(id, info, TooltipLevel::MAIN);
}

static bool is_ash_area()
{
    auto director = game::director_get();
    return director && !strcmp(game::text_get(*(MsvcString*)(director + DIRECTOR_AREA_OFFSET)), ASH_AREA);
}

// Writes "<stem>_<LEVEL>" into levelStem and returns true when that level has its own text.
static bool level_stem_build(char* levelStem, const char* stem, uintptr_t node)
{
    auto level = game::text_get(*(MsvcString*)(node + NODE_LEVEL_OFFSET));
    auto length = snprintf(levelStem, KEY_LENGTH_MAX, "%s_", stem);
    for (; *level && *level != LEVEL_EXTENSION && length < KEY_LENGTH_MAX - 1; level++) levelStem[length++] = (char)toupper(*level);
    levelStem[length] = 0;

    for (auto key : LEVEL_KEYS)
        if (!strcmp(key, levelStem)) return true;

    return false;
}

static uintptr_t node_button(uintptr_t node)
{
    return *(uintptr_t*)(node + NODE_BUTTON_OFFSET);
}

static bool is_node_disabled(uintptr_t node)
{
    return *(int*)(node_button(node) + BUTTON_STATE_OFFSET) == BUTTON_DISABLED;
}

static bool is_cleared(uintptr_t node)
{
    return *(uint8_t*)(node + NODE_IS_VISITED_OFFSET);
}

// Boss corpse nodes use their disabled frame for a different picture: the living boss before it falls, or the corpse on
// Butch quest homes, whose other frames are a house.
static bool is_corpse_art(uintptr_t node)
{
    return !strncmp(game::text_get(*(MsvcString*)(node + NODE_ART_OFFSET)), CORPSE_ART_PREFIX, sizeof(CORPSE_ART_PREFIX) - 1);
}

// A disabled node shows its "over" frame through its disabled-state label, so it highlights but stays unclickable.
// Boss corpse nodes keep their disabled frame.
static void disabled_highlight_set(uintptr_t node, bool isHighlighted)
{
    if (is_corpse_art(node)) return;

    game::string_assign(*(MsvcString*)(node_button(node) + BUTTON_DISABLED_LABEL_OFFSET), isHighlighted ? LABEL_OVER : LABEL_NONE);
}

// Cleared nodes keep their resting frame under the mouse and when pressed, so they read as spent.
static void cleared_hover_disable(uintptr_t mapScreen)
{
    auto nodes = *(uintptr_t**)(mapScreen + MAP_NODES_OFFSET);
    auto count = *(uint32_t*)(mapScreen + MAP_NODE_COUNT_OFFSET);

    for (uint32_t i = 0; i < count; i++)
    {
        if (!is_cleared(nodes[i])) continue;

        for (auto offset : { BUTTON_OVER_LABEL_OFFSET, BUTTON_DOWN_LABEL_OFFSET })
        {
            auto& label = *(MsvcString*)(node_button(nodes[i]) + offset);
            if (strcmp(game::text_get(label), LABEL_CLEARED_UP)) game::string_assign(label, LABEL_CLEARED_UP);
        }
    }
}

static void hover_set(uintptr_t node)
{
    if (node == hoveredNode) return;

    battlePreview.prediction_clear();
    if (hoveredNode) disabled_highlight_set(hoveredNode, false);
    hoveredNode = node;
    if (!node || !is_node_disabled(node)) return;

    disabled_highlight_set(node, true);
    game::sound_play(node_button(node), HOVER_SOUND);
}

static void shake_update()
{
    if (!shake.clip) return;

    shake.time += TICK_SECONDS;
    auto x = (float*)(shake.clip + CLIP_X_OFFSET);
    if (shake.time >= SHAKE_SECONDS)
    {
        *x = shake.baseX;
        shake = {};
        return;
    }

    auto decay = 1.0 - shake.time / SHAKE_SECONDS;
    *x = shake.baseX + (float)(SHAKE_AMPLITUDE * decay * sin(shake.time * SHAKE_FREQUENCY * TWO_PI));
}

static void shake_start(uintptr_t node)
{
    auto clip = *(uintptr_t*)(node_button(node) + BUTTON_CLIP_OFFSET);
    if (!clip) return;

    if (shake.clip) *(float*)(shake.clip + CLIP_X_OFFSET) = shake.baseX;
    shake = { .clip = clip, .baseX = *(float*)(clip + CLIP_X_OFFSET) };
}

static uintptr_t node_find(uintptr_t mapScreen, uintptr_t button)
{
    auto nodes = *(uintptr_t**)(mapScreen + MAP_NODES_OFFSET);
    auto count = *(uint32_t*)(mapScreen + MAP_NODE_COUNT_OFFSET);

    for (uint32_t i = 0; button && i < count; i++)
        if (node_button(nodes[i]) == button && !*(uint8_t*)(nodes[i] + NODE_IS_HIDDEN_OFFSET) && !is_cleared(nodes[i])) return nodes[i];

    return 0;
}

static bool is_hard_path_hovered(uintptr_t mapScreen)
{
    auto art = *(uintptr_t*)(mapScreen + MAP_ART_OFFSET);
    if (!art) return false;

    return game::is_child_hovered(art, HARD_PATH_CHILD);
}

void MapTooltips::update(uintptr_t mapScreen)
{
    if (!isEnabled) return;

    if (mapScreen != currentMap)
    {
        currentMap = mapScreen;
        hoveredNode = 0;
        shake = {};
    }

    shake_update();
    cleared_hover_disable(mapScreen);
    auto isFree = !*(uint8_t*)(mapScreen + MAP_IS_ENTERED_OFFSET) && *(double*)(mapScreen + MAP_ENTER_ZOOM_OFFSET) <= 0.0;
    auto node = isFree ? node_find(mapScreen, game::button_hovered_get(mapScreen, true)) : 0;
    hover_set(node);
    if (node) game::cursor_point();

    // A battle node previews its fight on a right click, or on a left click while it can't be entered yet.
    auto isPressed = input::is_button_pressed(MouseButton::LEFT);
    auto isDisabledClick = node && isPressed && !isPressHandled && is_node_disabled(node);
    auto isPreviewClick = is_battle(node) && (isDisabledClick || input::is_button_pressed(MouseButton::RIGHT));
    auto isPreviewed = isPreviewClick && encounterPreview.open(mapScreen, node);
    if (isDisabledClick && !isPreviewed)
    {
        game::sound_play(node_button(node), ERROR_SOUND);
        shake_start(node);
    }
    isPressHandled = isPressed;

    // A boss corpse node still showing the living boss reads like the Butch quest home, with the boss's own text.
    auto type = node ? *(int*)(node + NODE_TYPE_OFFSET) : 0;
    if (node && is_node_disabled(node) && is_corpse_art(node)) type = NODE_TYPE_HOME;
    auto stem = type >= 0 && type < NODE_TYPE_COUNT ? NODE_KEYS[type] : nullptr;
    char levelStem[KEY_LENGTH_MAX];
    auto isLevelText = stem && (type != NODE_TYPE_HOME || is_node_disabled(node)) && level_stem_build(levelStem, stem, node);
    auto descStem = isLevelText ? levelStem : stem == SHOP_KEY && is_ash_area() ? ASH_SHOP_KEY : stem;
    auto titleStem = isLevelText && type != NODE_TYPE_EXIT ? levelStem : stem;

    if (stem) tooltip_show(titleStem, descStem, node);
    else if (isFree && !node && is_hard_path_hovered(mapScreen)) tooltip_show(HARD_PATH_KEY, HARD_PATH_KEY, 0);
}

void MapTooltips::load()
{
    if (!settings.is_enabled("map_tooltips") || !game::is_loaded()) return;

    battlePreview.load();
    isEnabled = true;
}
