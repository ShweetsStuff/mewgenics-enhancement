#include "battle_preview.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

BattlePreview battlePreview;

constexpr char LAMBDA_RTTI[] = ".?AV?$_Func_impl_no_alloc@V<lambda_1>@?BE@??EnterNode@MapScreen@glaiel@@QEAAXPEAUMapNode@4@@Z@X$$V@std@@";
constexpr char UPGRADE_FLAG[] = "upgrade_basic_combats_to_hard";
constexpr char GON_LOAD_ANCHOR[] = "data/difficulties.gon";
constexpr char LEVEL_INIT_ANCHOR[] = "void __cdecl glaiel::Level::init(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >)";
constexpr char BOSS_LEVEL_ANCHOR[] = "struct glaiel::MapScreen::BossLevelInfo __cdecl glaiel::MapScreen::select_boss_level(enum glaiel::MapNodeType,class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >)";
constexpr char FOLDER_EASY[] = "easy";
constexpr char FOLDER_HARD[] = "hard";
constexpr char DATA_PREFIX[] = "data/";
constexpr char PORTRAIT_SUFFIX[] = "Portrait";
constexpr char CHAMPION_PORTRAIT_SUFFIX[] = "ChampionPortrait";
constexpr char OBJECT_FIELD[] = "object";
constexpr char GRAPHICS_FIELD[] = "graphics";
constexpr char OVERRIDE_PORTRAIT_FIELD[] = "override_portrait";
constexpr char MOVIECLIP_FIELD[] = "movieclip";
constexpr char PROPERTIES_FIELD[] = "properties";
constexpr char FACTION_FIELD[] = "faction";
constexpr char TYPE_FIELD[] = "type";
constexpr char CHAMPION_FIELD[] = "champion";
constexpr char TAKES_TURNS_FIELD[] = "takes_turns";
constexpr char SPAWN_POOL_FIELD[] = "alt_spawn_pool";
constexpr int POOL_DEPTH_MAX = 3;
constexpr char FACTION_ALLIES[] = "allies";
constexpr char FACTION_NONE[] = "none";
constexpr char TYPE_SMALL[] = "small";
constexpr char TYPE_OBJECT[] = "object";
constexpr char TYPE_BOSS[] = "boss";
constexpr char TRUE_TEXT[] = "true";
constexpr char FALSE_TEXT[] = "false";
constexpr int ROSTER_MAX = 20;
constexpr int CARDS_PER_ROW = 5;
constexpr int NAME_LENGTH_MAX = 64;
constexpr int PATH_LENGTH_MAX = 128;
constexpr int SPAWN_KEY_LENGTH_MAX = 12;
constexpr int NODE_TYPE_BATTLE = 5;
constexpr int NODE_TYPE_HARD = 6;
constexpr int NODE_TYPE_MINIBOSS = 7;
constexpr int NODE_TYPE_BOSS = 8;
constexpr int SELECT_LEVEL_CALL = 1;
constexpr int LEVEL_GET_CALL = 5;
constexpr int LAMBDA_CALL_SLOT = 2;
constexpr int DELETE_SLOT = 2;
constexpr int STUB_LENGTH_MAX = 16;
constexpr int JUMP_LENGTH = 5;
constexpr uint8_t JUMP_OPCODE = 0xE9;
constexpr uintptr_t NODE_SEED_OFFSET = 0x138;
constexpr uintptr_t NODE_TYPE_OFFSET = 0x158;
constexpr uintptr_t NODE_FIXED_CONTENT_OFFSET = 0x50;
constexpr uintptr_t DIRECTOR_TROLL_OFFSET = 0x590;
constexpr uintptr_t DIRECTOR_LEVEL_FLAG_OFFSET = 0x780;
constexpr uintptr_t DIRECTOR_PASSIVES_BEGIN_OFFSET = 0x650;
constexpr uintptr_t DIRECTOR_BATTLE_KIND_OFFSET = 0x6d8;
constexpr uintptr_t PASSIVE_SIZE = 0xb8;
constexpr uintptr_t PASSIVE_CHARGES_OFFSET = 0xb0;
constexpr uintptr_t TROLL_RECENT_BEGIN_OFFSET = 0x48;
constexpr uintptr_t TROLL_RECENT_END_OFFSET = 0x50;
constexpr uintptr_t DATABASE_CHARACTERS_OFFSET = 0x38;
constexpr uintptr_t GON_RESOURCE_ROOT_OFFSET = 0x28;
constexpr uintptr_t LEVEL_SPAWNS_FILE_OFFSET = 0x50;
constexpr uintptr_t LEVEL_SPAWNS_BEGIN_OFFSET = 0xa8;
constexpr uintptr_t LEVEL_SPAWNS_END_OFFSET = 0xb0;
constexpr uintptr_t SPAWN_SIZE = 0x28;
constexpr uintptr_t SPAWN_ID_OFFSET = 0x4;
constexpr uintptr_t SPAWN_OPTIONS_BEGIN_OFFSET = 0x10;
constexpr uintptr_t SPAWN_OPTIONS_END_OFFSET = 0x18;
constexpr int16_t SPAWN_ID_EMPTY = 0;
constexpr int16_t SPAWN_ID_RANDOM = -1;
constexpr uintptr_t DISPLAY_FLAGS_OFFSET = 0x8;
constexpr uintptr_t DISPLAY_MARK_OFFSET = 0xc;
constexpr uintptr_t DISPLAY_CLIP_DEPTH_OFFSET = 0x18;
constexpr uintptr_t DISPLAY_PARENT_OFFSET = 0x38;
constexpr uintptr_t DISPLAY_ALPHA_OFFSET = 0x84;
constexpr uintptr_t CONTAINER_COUNT_OFFSET = 0xac;
constexpr uint8_t HAS_MASKS_BIT = 0x80;
constexpr uint16_t CARD_MARK = 0xfffe;
constexpr uint32_t TAG_GLOW_DEPTH = 1;
constexpr uint32_t TAG_CARD_MASK_DEPTH = 2;
constexpr uint32_t TAG_CARD_DEPTH = 3;
constexpr uint32_t TAG_PORTRAIT_MASK_DEPTH = 4;
constexpr uint32_t TAG_PORTRAIT_DEPTH = 5;
constexpr uint32_t TAG_INDICATOR_DEPTH = 8;
constexpr uint32_t PORTRAIT_HEAD_DEPTH = 1;
constexpr uint32_t TOOLTIP_DESC_DEPTH = 7;
constexpr float CARD_SCALE = 0.45f;
constexpr float CARD_PITCH_X = 48.0f;
constexpr float ROW_GAP = 6.0f;
constexpr float ROW_CENTER_X = 147.0f;
constexpr float ROW_TOP_MARGIN = 2.0f;
constexpr float OPTIONAL_ALPHA = 0.5f;

enum class TagKind
{
    ENEMY,
    SMALL,
    BOSS
};

struct Rect
{
    float left;
    float top;
    float right;
    float bottom;
};

// A turn order tag clip: its symbol, its card's bounds below the string, and the matrix that stretches the
// portrait mask shape over that card so the string above it is clipped away. Measured from ui.swf.
struct TagStyle
{
    const char* symbol;
    Rect card;
    Matrix cardMask;
};

constexpr TagStyle TAG_STYLES[] = {
    { "TurnOrderPortraitEnemy", { -44.35f, -43.75f, 49.65f, 52.25f }, { 1.8800f, 1.8695f, 0.0f, 0.0f, -0.73f, 98.71f } },
    { "TurnOrderPortraitSmallEnemy", { -27.8f, -50.7f, 26.2f, 61.3f }, { 2.1386f, 1.8391f, 0.0f, 0.0f, -5.67f, 87.51f } },
    { "TurnOrderPortraitBoss", { -56.05f, -52.7f, 44.95f, 79.3f }, { 1.8182f, 1.7076f, 0.0f, 0.0f, 5.22f, 82.72f } },
};

struct Enemy
{
    char clip[NAME_LENGTH_MAX];
    char name[NAME_LENGTH_MAX];
    TagKind kind;
    bool isChampion;
    bool isOptional;
};

// The level a boss or mini-boss node loads and the cutscene it plays first.
struct BossLevelInfo
{
    MsvcString level;
    MsvcString cutscene;
};

using FlagCheck = bool (*)(uintptr_t director, MsvcString* flag);
using SelectLevel = MsvcString* (*)(uintptr_t mapScreen, MsvcString* out, MsvcString* folder, uintptr_t node, bool isQueueConsumed);
using SelectBossLevel = BossLevelInfo* (*)(uintptr_t mapScreen, BossLevelInfo* out, int type, MsvcString* fixedContent);
using LevelGet = uintptr_t (*)(void* unused, MsvcString* path, bool isDeferred);
using GonLoad = uintptr_t (*)(uintptr_t manager, MsvcString* path, bool isUnused, bool isCached);
using Delete = void (*)(uintptr_t object, uint32_t flags);

static FlagCheck flag_check;
static SelectLevel select_level;
static SelectBossLevel select_boss_level;
static LevelGet level_get;
static GonLoad gon_load;
static uintptr_t resourceManager;
static Enemy roster[ROSTER_MAX];
static int rosterCount;
static uintptr_t predictedNode;
static bool isEnabled;

static uintptr_t troll_get()
{
    auto director = game::director_get();
    return director ? *(uintptr_t*)(director + DIRECTOR_TROLL_OFFSET) : 0;
}

static size_t recent_count_get(uintptr_t troll)
{
    return *(MsvcString**)(troll + TROLL_RECENT_END_OFFSET) - *(MsvcString**)(troll + TROLL_RECENT_BEGIN_OFFSET);
}

// Drops the level names the troll engine's recent list gained since a snapshot.
static void recent_trim(uintptr_t troll, size_t count)
{
    auto begin = (MsvcString**)(troll + TROLL_RECENT_BEGIN_OFFSET);
    auto end = (MsvcString**)(troll + TROLL_RECENT_END_OFFSET);

    while (*end > *begin + count)
    {
        (*end)--;
        game::string_destroy(**end);
    }
}

void BattlePreview::snapshot_save(BattleSnapshot& snapshot)
{
    auto director = game::director_get();
    auto passives = (uintptr_t*)(director + DIRECTOR_PASSIVES_BEGIN_OFFSET);

    memcpy(snapshot.rng, game::rng_get(), game::RNG_SIZE);
    snapshot.recentCount = recent_count_get(troll_get());
    snapshot.battleKind = *(int*)(director + DIRECTOR_BATTLE_KIND_OFFSET);
    snapshot.chargeCount = 0;
    for (auto passive = passives[0]; passive < passives[1] && snapshot.chargeCount < BattleSnapshot::CHARGES_MAX; passive += PASSIVE_SIZE)
        snapshot.charges[snapshot.chargeCount++] = *(int*)(passive + PASSIVE_CHARGES_OFFSET);
}

void BattlePreview::snapshot_restore(const BattleSnapshot& snapshot)
{
    auto director = game::director_get();
    auto passives = (uintptr_t*)(director + DIRECTOR_PASSIVES_BEGIN_OFFSET);

    memcpy(game::rng_get(), snapshot.rng, game::RNG_SIZE);
    recent_trim(troll_get(), snapshot.recentCount);
    *(int*)(director + DIRECTOR_BATTLE_KIND_OFFSET) = snapshot.battleKind;
    for (int i = 0; i < snapshot.chargeCount && passives[0] + i * PASSIVE_SIZE < passives[1]; i++)
        *(int*)(passives[0] + i * PASSIVE_SIZE + PASSIVE_CHARGES_OFFSET) = snapshot.charges[i];
}

// The director's battle kind a node's fight runs as: its node type, except basic battles upgraded to hard.
int BattlePreview::battle_kind_get(uintptr_t node)
{
    auto type = *(int*)(node + NODE_TYPE_OFFSET);
    if (type != NODE_TYPE_BATTLE) return type;

    MsvcString flag;
    game::string_build(flag, UPGRADE_FLAG);
    return flag_check(game::director_get(), &flag) ? NODE_TYPE_HARD : NODE_TYPE_BATTLE;
}

// Runs the level pick a node makes on entry (the battle lambda's, or the boss pick) as if it were entered now.
// The RNG is left where the pick leaves it, as the battle setup that follows would see it. The recent list is trimmed back.
bool BattlePreview::level_path_predict(uintptr_t mapScreen, uintptr_t node, MsvcString& path)
{
    auto troll = troll_get();
    if (!troll || !isEnabled) return false;

    auto recentCount = recent_count_get(troll);
    memcpy(game::rng_get(), (void*)(node + NODE_SEED_OFFSET), game::RNG_SIZE);

    auto type = *(int*)(node + NODE_TYPE_OFFSET);
    if (type == NODE_TYPE_MINIBOSS || type == NODE_TYPE_BOSS)
    {
        BossLevelInfo info;
        MsvcString fixed;
        game::string_build(fixed, game::text_get(*(MsvcString*)(node + NODE_FIXED_CONTENT_OFFSET)));
        select_boss_level(mapScreen, &info, type, &fixed);
        path = info.level;
        game::string_destroy(info.cutscene);
    }
    else
    {
        MsvcString folder;
        game::string_build(folder, battle_kind_get(node) == NODE_TYPE_HARD ? FOLDER_HARD : FOLDER_EASY);
        select_level(mapScreen, &path, &folder, node, false);
    }

    recent_trim(troll, recentCount);
    if (path.size) return true;

    game::string_destroy(path);
    return false;
}

static uintptr_t level_predict(uintptr_t mapScreen, uintptr_t node)
{
    uint8_t rng[game::RNG_SIZE];
    memcpy(rng, game::rng_get(), game::RNG_SIZE);

    MsvcString path;
    auto isPicked = battlePreview.level_path_predict(mapScreen, node, path);
    memcpy(game::rng_get(), rng, game::RNG_SIZE);
    return isPicked ? level_get(nullptr, &path, *(uint8_t*)(game::director_get() + DIRECTOR_LEVEL_FLAG_OFFSET)) : 0;
}

// Adds a character if it fights the cats and takes turns, as the turn order does, next to any earlier copy of it.
// A random spawn pool (pickups, birds, poops) adds each option that qualifies, as optional.
static void character_add(uintptr_t characters, const char* object, bool isOptional, int depth)
{
    auto character = game::gon_child(characters, object);
    if (!character || !game::gon_type(character) || rosterCount == ROSTER_MAX) return;

    auto pool = game::gon_child(character, SPAWN_POOL_FIELD);
    if (game::gon_count(pool))
    {
        for (int i = 0; depth < POOL_DEPTH_MAX && i < game::gon_count(pool); i++)
            character_add(characters, game::gon_key(game::gon_at(pool, i)), true, depth + 1);
        return;
    }

    auto properties = game::gon_child(character, PROPERTIES_FIELD);
    auto faction = game::gon_text(game::gon_child(properties, FACTION_FIELD));
    if (faction && (!strcmp(faction, FACTION_ALLIES) || !strcmp(faction, FACTION_NONE))) return;

    auto takesTurns = game::gon_text(game::gon_child(properties, TAKES_TURNS_FIELD));
    if (takesTurns && !strcmp(takesTurns, FALSE_TEXT)) return;

    auto type = game::gon_text(game::gon_child(properties, TYPE_FIELD));
    auto champion = game::gon_text(game::gon_child(properties, CHAMPION_FIELD));
    auto graphics = game::gon_child(character, GRAPHICS_FIELD);
    auto portrait = game::gon_text(game::gon_child(graphics, OVERRIDE_PORTRAIT_FIELD));
    auto clip = game::gon_text(game::gon_child(graphics, MOVIECLIP_FIELD));
    auto isSmall = type && (!strcmp(type, TYPE_SMALL) || !strcmp(type, TYPE_OBJECT));
    auto isBoss = type && !strcmp(type, TYPE_BOSS);

    Enemy enemy = {
        .kind = isSmall ? TagKind::SMALL : (isBoss ? TagKind::BOSS : TagKind::ENEMY),
        .isChampion = champion && !strcmp(champion, TRUE_TEXT),
        .isOptional = isOptional
    };
    snprintf(enemy.name, sizeof(enemy.name), "%s", portrait ? portrait : object);
    snprintf(enemy.clip, sizeof(enemy.clip), "%s", clip ? clip : "");

    auto at = rosterCount;
    for (int i = 0; i < rosterCount; i++)
        if (!strcmp(roster[i].name, enemy.name)) at = i + 1;

    std::move_backward(roster + at, roster + rosterCount, roster + rosterCount + 1);
    roster[at] = enemy;
    rosterCount++;
}

static void enemy_add(uintptr_t characters, uintptr_t spawns, int id, bool isOptional)
{
    char key[SPAWN_KEY_LENGTH_MAX];
    snprintf(key, sizeof(key), "%d", id);

    auto object = game::gon_text(game::gon_child(game::gon_child(spawns, key), OBJECT_FIELD));
    if (object) character_add(characters, object, isOptional, 0);
}

static void roster_read(uintptr_t level)
{
    char path[PATH_LENGTH_MAX];
    snprintf(path, sizeof(path), "%s%s", DATA_PREFIX, game::text_get(*(MsvcString*)(level + LEVEL_SPAWNS_FILE_OFFSET)));

    MsvcString pathString;
    game::string_build(pathString, path);
    auto resource = gon_load(resourceManager, &pathString, false, true);
    if (!resource || !game::database_get()) return;

    auto spawns = resource + GON_RESOURCE_ROOT_OFFSET;
    auto characters = game::database_get() + DATABASE_CHARACTERS_OFFSET;
    auto end = *(uintptr_t*)(level + LEVEL_SPAWNS_END_OFFSET);

    for (auto spawn = *(uintptr_t*)(level + LEVEL_SPAWNS_BEGIN_OFFSET); spawn < end; spawn += SPAWN_SIZE)
    {
        auto id = *(int16_t*)(spawn + SPAWN_ID_OFFSET);
        if (id != SPAWN_ID_RANDOM)
        {
            if (id != SPAWN_ID_EMPTY) enemy_add(characters, spawns, id, false);
            continue;
        }

        auto optionsEnd = *(uint16_t**)(spawn + SPAWN_OPTIONS_END_OFFSET);
        for (auto option = *(uint16_t**)(spawn + SPAWN_OPTIONS_BEGIN_OFFSET); option < optionsEnd; option += 2)
            if (option[0] != SPAWN_ID_EMPTY && option[1]) enemy_add(characters, spawns, option[0], true);
    }
}

static void display_delete(uintptr_t object)
{
    ((Delete)(*(void***)object)[DELETE_SLOT])(object, 1);
}

// The tag's own portrait mask only covers the card's inside, so a second tag lends its mask, stretched over the whole card.
static void string_clip(uintptr_t card, const TagStyle& style)
{
    auto lender = game::display_create(style.symbol);
    auto mask = game::child_get(lender, TAG_PORTRAIT_MASK_DEPTH);
    auto isFree = game::child_get(card, TAG_CARD_DEPTH) && !game::child_get(card, TAG_CARD_MASK_DEPTH);

    if (mask && isFree && *(uint32_t*)(mask + DISPLAY_CLIP_DEPTH_OFFSET))
    {
        game::children_get(lender)[TAG_PORTRAIT_MASK_DEPTH] = 0;
        game::children_get(card)[TAG_CARD_MASK_DEPTH] = mask;
        *(uintptr_t*)(mask + DISPLAY_PARENT_OFFSET) = card;
        *(uint32_t*)(mask + DISPLAY_CLIP_DEPTH_OFFSET) = TAG_CARD_DEPTH;
        *(uint8_t*)(card + DISPLAY_FLAGS_OFFSET) |= HAS_MASKS_BIT;
        game::matrix_set(mask, style.cardMask);
    }

    if (lender) display_delete(lender);
}

// Portraits are named after the unit key, or after its movieclip for units sharing another unit's art (BrainDrain is MindFetus).
static uintptr_t portrait_create(const Enemy& enemy)
{
    char symbol[NAME_LENGTH_MAX * 2];
    for (auto name : { enemy.name, enemy.clip })
    {
        snprintf(symbol, sizeof(symbol), "%s%s", name, CHAMPION_PORTRAIT_SUFFIX);
        auto portrait = enemy.isChampion && *name ? game::display_create(symbol) : 0;
        if (portrait) return portrait;

        snprintf(symbol, sizeof(symbol), "%s%s", name, PORTRAIT_SUFFIX);
        portrait = *name ? game::display_create(symbol) : 0;
        if (portrait) return portrait;
    }
    return 0;
}

// Adds one enemy's card to the tooltip with its top edge at the row's top and its center at x. Returns the card height.
static float card_add(uintptr_t root, const Enemy& enemy, float x, float top)
{
    auto& style = TAG_STYLES[(int)enemy.kind];
    auto card = game::display_create(style.symbol);
    if (!card) return 0.0f;

    game::display_hide(game::child_get(card, TAG_GLOW_DEPTH));
    game::display_hide(game::child_get(card, TAG_INDICATOR_DEPTH));
    string_clip(card, style);

    auto head = game::child_get(game::child_get(card, TAG_PORTRAIT_DEPTH), PORTRAIT_HEAD_DEPTH);
    auto portrait = head ? portrait_create(enemy) : 0;
    if (portrait) game::child_add(head, portrait);

    if (enemy.isOptional) *(float*)(card + DISPLAY_ALPHA_OFFSET) = OPTIONAL_ALPHA;
    *(uint16_t*)(card + DISPLAY_MARK_OFFSET) = CARD_MARK;
    game::matrix_set(card, { CARD_SCALE, CARD_SCALE, 0.0f, 0.0f, x - CARD_SCALE * (style.card.left + style.card.right) / 2,
        top - CARD_SCALE * style.card.top });
    game::child_add(root, card);
    return CARD_SCALE * (style.card.bottom - style.card.top);
}

static bool is_populated(uintptr_t root)
{
    auto count = *(uint32_t*)(root + CONTAINER_COUNT_OFFSET);
    auto children = game::children_get(root);

    for (uint32_t i = 0; i < count; i++)
        if (children[i] && *(uint16_t*)(children[i] + DISPLAY_MARK_OFFSET) == CARD_MARK) return true;

    return false;
}

// Lays the roster out under the title once the tooltip clip exists, in as few centered rows of up to five cards as fit,
// with the cards spread evenly so earlier rows hold at most one more than later ones (7 cards: 4 then 3).
static void cards_add(uintptr_t renderer, const char*)
{
    auto root = game::tooltip_root_get(renderer);
    auto desc = game::child_get(root, TOOLTIP_DESC_DEPTH);
    if (!desc || is_populated(root)) return;

    auto top = game::matrix_get(desc).y + ROW_TOP_MARGIN;
    auto rows = (rosterCount + CARDS_PER_ROW - 1) / CARDS_PER_ROW;
    for (int row = 0, first = 0; row < rows; row++)
    {
        auto count = rosterCount / rows + (row < rosterCount % rows);
        auto height = 0.0f;

        for (int i = 0; i < count; i++)
        {
            auto x = ROW_CENTER_X + (i - (count - 1) / 2.0f) * CARD_PITCH_X;
            height = std::max(height, card_add(root, roster[first + i], x, top));
        }

        first += count;
        top += height + ROW_GAP;
    }
}

void BattlePreview::tooltip_attach(uint8_t* info, uintptr_t mapScreen, uintptr_t node)
{
    if (!isEnabled) return;

    if (node != predictedNode)
    {
        predictedNode = node;
        rosterCount = 0;

        auto level = level_predict(mapScreen, node);
        if (level) roster_read(level);
    }

    if (!rosterCount) return;

    game::tooltip_callback_set(info, cards_add, nullptr);
}

// Each new hover predicts again, since every battle fought since adds its level to the troll engine's recent list.
void BattlePreview::prediction_clear()
{
    predictedNode = 0;
}

static uintptr_t jump_follow(void* stub)
{
    auto bytes = (uint8_t*)stub;
    for (int i = 0; bytes && i < STUB_LENGTH_MAX; i++)
        if (bytes[i] == JUMP_OPCODE) return (uintptr_t)(bytes + i + JUMP_LENGTH + *(int32_t*)(bytes + i + 1));

    return 0;
}

void BattlePreview::load()
{
    if (!settings.is_enabled("battle_preview")) return;

    auto lambda = jump_follow(image.vtable_slot_get(LAMBDA_RTTI, LAMBDA_CALL_SLOT));
    auto upgrade = lambda ? image.reference_find_in(UPGRADE_FLAG, (void*)lambda) : 0;
    auto levelInitFunction = image.function_find(LEVEL_INIT_ANCHOR);
    auto gonLoad = image.reference_find_in(GON_LOAD_ANCHOR, (void*)image.function_find(GON_LOAD_ANCHOR, LEVEL_INIT_ANCHOR));
    auto levelInit = image.reference_find_in(LEVEL_INIT_ANCHOR, (void*)levelInitFunction);

    flag_check = upgrade ? (FlagCheck)image.call_find(upgrade, CallSide::AFTER) : nullptr;
    select_level = upgrade ? (SelectLevel)image.call_find(upgrade, CallSide::AFTER, SELECT_LEVEL_CALL) : nullptr;
    gon_load = gonLoad ? (GonLoad)image.call_find(gonLoad, CallSide::AFTER) : nullptr;
    resourceManager = gonLoad ? image.lea_rcx_find(gonLoad) : 0;
    level_get = levelInit ? (LevelGet)image.call_find(levelInit, CallSide::AFTER, LEVEL_GET_CALL) : nullptr;
    select_boss_level = (SelectBossLevel)image.function_find(BOSS_LEVEL_ANCHOR);

    isEnabled = flag_check && select_level && game::is_display_ready() && gon_load && resourceManager && level_get && select_boss_level;
    logger.write("battle_preview: select %p, level %p, gon %p, enabled %d", (void*)select_level, (void*)level_get, (void*)gon_load,
        isEnabled);
}
