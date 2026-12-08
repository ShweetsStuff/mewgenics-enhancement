#include "encounter_preview.hpp"
#include "battle_preview.hpp"
#include "clip.hpp"
#include "game.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <cstring>
#include <iterator>

EncounterPreview encounterPreview;

constexpr char BATTLE_SCENE_NAME[] = "Battle";
constexpr char TACTICS_RTTI[] = ".?AVTacticsTest@glaiel@@";
constexpr char TURN_CONTROL_RTTI[] = ".?AVTurnControl@glaiel@@";
constexpr char HUD_LAYER_RTTI[] = ".?AVTurnOrderPortrait@glaiel@@";
constexpr char RENDERER_RTTI[] = ".?AVRenderer@glaiel@@";
constexpr const char* RENDERER_RTTI_NAMES[] = { RENDERER_RTTI, ".?AVRendererIso@glaiel@@", ".?AVMaskedRendererIso@glaiel@@" };
constexpr const char* HUD_RTTI_NAMES[] = { ".?AVTurnOrderUI@glaiel@@", ".?AVTurnOrderPortrait@glaiel@@", ".?AVCombatMenu@glaiel@@",
    ".?AVStatusMenu@glaiel@@", ".?AVCurrentTurnIndicator@glaiel@@", ".?AVCombatSpeedToggler@glaiel@@" };
constexpr char FADE_ANCHOR[] = "FadeToBlack";
constexpr char POSTPROCESS_ANCHOR[] = "battlefield_postprocess_effect";
constexpr char DESATURATE_SHADER_NAME[] = "preview_desaturate";
constexpr char DESATURATE_SHADER_FILE[] = "preview_desaturate.shader";
constexpr int SHADER_LOAD_CALL = 8;
constexpr int POSTPROCESS_ADD_CALL = 9;
constexpr uint32_t POSTPROCESS_LAYER = 0x22;
constexpr char ENTER_NODE_ANCHOR[] = "FurnitureBox";
constexpr char BUTTON_CLIP[] = "PlaceholderInventoryScreen";
constexpr char BUTTON_CHILD[] = "left";
constexpr char BUTTON_TOOLTIP_ID[] = "encounter_preview_return";
constexpr char BUTTON_TOOLTIP_CLIP[] = "ObjectTooltip";
constexpr char BUTTON_TITLE_KEY[] = "ENCOUNTER_PREVIEW_RETURN_NAME";
constexpr char BUTTON_DESC_KEY[] = "ENCOUNTER_PREVIEW_RETURN_DESC";
constexpr char TOOLTIP_TITLE_FIELD[] = "itemname";
constexpr char TOOLTIP_DESC_FIELD[] = "desc";
constexpr char WATERMARK_CLIP[] = "ObjectTooltip";
constexpr char WATERMARK_KEY[] = "ENCOUNTER_PREVIEW_WATERMARK";
constexpr uint32_t WATERMARK_BODY_DEPTH = 1;
constexpr uint32_t WATERMARK_TEXT_DEPTH = 6;
constexpr uint32_t WATERMARK_DESC_DEPTH = 7;
constexpr float WATERMARK_X = 990.0f;
constexpr float WATERMARK_Y = 8.0f;
constexpr char HOVER_SOUND[] = "CatSelector_Left_Hover";
constexpr char CLICK_SOUND[] = "CatSelector_Left_Click";
constexpr char ENTER_SOUND[] = "Screen_FadeOut";
constexpr char EXIT_SOUND[] = "Screen_FadeIn";
constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int SCENE_CREATE_CALL = 1;
constexpr int TACTICS_CREATE_CALL = 3;
constexpr int FUNCTION_DELETE_SLOT = 4;
constexpr int HUD_ENTITIES_MAX = 128;
constexpr int BUTTON_FRAME_UP = 0;
constexpr int BUTTON_FRAME_OVER = 19;
constexpr int BUTTON_FRAME_DOWN = 39;
constexpr uint32_t BUTTON_DEPTH = 86;
constexpr float BUTTON_X = 70.0f;
constexpr float BUTTON_Y = 645.0f;
constexpr double FADE_SPEED = 3.0;
constexpr double SETTLE_SPEED = 30.0;
constexpr int SETTLE_TICKS = 6;
constexpr double FADE_DELAY = 0.0;
constexpr uint8_t FADE_FLAG_ON = 1;
constexpr uintptr_t COMPONENT_ENTITY_OFFSET = 0x18;
constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
constexpr uintptr_t ENTITY_SCENE_OFFSET = 0x8;
constexpr uintptr_t SCENE_TYPE_LISTS_OFFSET = 0x18;
constexpr uintptr_t SCENE_IS_DYING_OFFSET = 0x4b0;
constexpr uintptr_t SCENE_IS_PAUSED_OFFSET = 0x4d8;
constexpr uintptr_t SCENE_IS_HIDDEN_OFFSET = 0x4d9;
constexpr uintptr_t SCENE_IS_REMOVED_OFFSET = 0x4da;
constexpr uintptr_t TYPE_LIST_SIZE = 0x10;
constexpr uintptr_t TYPE_LIST_COUNT_OFFSET = 0x4;
constexpr uintptr_t TYPE_LIST_DATA_OFFSET = 0x8;
constexpr uintptr_t DIRECTOR_SCENES_OFFSET = 0x28;
constexpr uintptr_t DIRECTOR_BATTLE_KIND_OFFSET = 0x6d8;
constexpr uintptr_t FADE_HOLDER_FIELD = 0x38;
constexpr uintptr_t FADE_HOLDER_ENTITY_OFFSET = 0x18;
constexpr uintptr_t TRANSITION_RENDERER_OFFSET = 0x38;
constexpr uintptr_t TRANSITION_CALLBACK_OFFSET = 0x60;
constexpr uintptr_t ENTITY_TIMESCALE_OFFSET = 0x10;
constexpr uintptr_t TACTICS_CAMERA_OFFSET = 0x68;
constexpr uintptr_t PORTRAIT_RENDERER_OFFSET = 0x38;
constexpr uintptr_t RENDERER_TIMESCALE_OFFSET = 0x30;
constexpr uintptr_t RENDERER_LAYER_OFFSET = 0x54;
constexpr uintptr_t RENDERER_ROOT_OFFSET = 0x80;
constexpr uintptr_t DISPLAY_FLAGS_OFFSET = 0x8;
constexpr uintptr_t DISPLAY_PLAY_FLAGS_OFFSET = 0x9;
constexpr uintptr_t DISPLAY_X_OFFSET = 0x70;
constexpr uintptr_t DISPLAY_Y_OFFSET = 0x74;
constexpr uintptr_t CONTAINER_COUNT_OFFSET = 0xac;
constexpr uint8_t IS_VISIBLE_BIT = 0x20;
constexpr uint8_t IS_PLAYING_BIT = 0x02;

enum class PreviewState
{
    CLOSED,
    OPENING,
    OPEN,
    CLOSING
};

// An MSVC std::function<void()>: inline storage holding our callable, then the pointer to it.
struct Function
{
    const void* const* vtable;
    uint8_t storage[0x30];
    Function* callable;
};

struct Preview
{
    BattleSnapshot snapshot;
    uintptr_t battleScene;
    uintptr_t buttonRenderer;
    uintptr_t mapScene;
    uintptr_t mapScreen;
    uintptr_t node;
    uintptr_t watermarkRenderer;
    bool isWatermarkSet;
    uintptr_t fadeRenderer;
    uintptr_t tactics;
    bool isDesaturated;
    int ticks;
    PreviewState state;
    bool isButtonHovered;
};

using FadeCreate = uintptr_t (*)(uintptr_t scene, uintptr_t entity, void* unused, uint64_t* captures, uint8_t* isFirst,
    uint8_t* isSecond, const double* delay);
using SceneCreate = uintptr_t (*)(uintptr_t scenes, MsvcString* name);
using TacticsCreate = uintptr_t (*)(uintptr_t scene, uintptr_t entity, MsvcString* levelPath);
using ShaderLoad = uintptr_t (*)(uintptr_t app, MsvcString* name, MsvcString* file);
using PostprocessAdd = void* (*)(uintptr_t camera, uintptr_t shader, uint32_t layer);
using FunctionDelete = void (*)(void* callable, bool isHeap);
using Update = void (*)(uintptr_t component);

static FadeCreate fade_create;
static SceneCreate scene_create;
static TacticsCreate tactics_create;
static ShaderLoad shader_load;
static PostprocessAdd postprocess_add;
static uintptr_t desaturateShader;
static bool isShaderTried;
static Update turn_control_update_original;
static uintptr_t* fadeHolder;
static Preview preview;
static bool isEnabled;

static bool is_name_in(const char* name, const char* const* names, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(name, names[i])) return true;

    return false;
}

// Calls back for every component of a scene, read from the scene's per-type lists. A component sits in one list per
// type in its class chain, so the callback can see it more than once.
template <typename Visit>
static void components_each(uintptr_t scene, Visit visit)
{
    auto lists = *(uintptr_t*)(scene + SCENE_TYPE_LISTS_OFFSET);
    auto listCount = *(uint64_t*)(lists - sizeof(uint64_t));

    for (uint64_t type = 0; type < listCount; type++)
    {
        auto list = lists + type * TYPE_LIST_SIZE;
        auto count = *(uint32_t*)(list + TYPE_LIST_COUNT_OFFSET);
        auto components = *(uintptr_t**)(list + TYPE_LIST_DATA_OFFSET);
        for (uint32_t i = 0; i < count; i++)
            if (components[i]) visit(components[i], image.rtti_name_get(components[i]));
    }
}

static void map_scene_set(bool isShown)
{
    *(uint8_t*)(preview.mapScene + SCENE_IS_PAUSED_OFFSET) = !isShown;
    *(uint8_t*)(preview.mapScene + SCENE_IS_HIDDEN_OFFSET) = !isShown;
}

static void* callback_copy(Function* function, void* where);
static void callback_call(Function* function);
static const void* callback_type(Function*);
static void callback_delete(Function*, bool);
static const void* callback_get(Function* function);

static const void* const CALLBACK_VTABLE[] = { (void*)callback_copy, (void*)callback_copy, (void*)callback_call, (void*)callback_type,
    (void*)callback_delete, (void*)callback_get };

// Starts the game's FadeToBlack, sped up, and swaps its midpoint callback for ours, which enters or leaves the preview.
static bool fade_start(const char* sound)
{
    auto holder = *fadeHolder;
    if (!holder || *(uint8_t*)(holder + FADE_HOLDER_FIELD)) return false;

    auto scene = *(uintptr_t*)(*(uintptr_t*)(holder + FADE_HOLDER_ENTITY_OFFSET) + ENTITY_SCENE_OFFSET);
    if (*(uint8_t*)(scene + SCENE_IS_DYING_OFFSET)) return false;

    uint64_t captures[3] = {};
    uint8_t isFirst = FADE_FLAG_ON;
    uint8_t isSecond = FADE_FLAG_ON;
    auto transition = fade_create(scene, game::entity_create(scene), nullptr, captures, &isFirst, &isSecond, &FADE_DELAY);
    if (!transition) return false;

    auto function = (Function*)(transition + TRANSITION_CALLBACK_OFFSET);
    if (function->callable) ((FunctionDelete)(*(void***)function->callable)[FUNCTION_DELETE_SLOT])(function->callable, function->callable != function);
    function->vtable = CALLBACK_VTABLE;
    function->callable = function;

    auto renderer = *(uintptr_t*)(transition + TRANSITION_RENDERER_OFFSET);
    if (renderer) *(double*)(renderer + RENDERER_TIMESCALE_OFFSET) = FADE_SPEED;
    preview.fadeRenderer = renderer;
    game::sound_play(transition, sound);
    return true;
}

// Adds a clip to the scene on the battle HUD's screen layer, the one the turn order portraits draw on. That layer spans
// 1280x720 whatever the window size. The portraits appear a few ticks into the battle, so until then nothing is added.
static uintptr_t overlay_create(uintptr_t scene, const char* symbol)
{
    auto layer = -1;
    components_each(scene, [&](uintptr_t component, const char* name)
    {
        auto renderer = *(uintptr_t*)(component + PORTRAIT_RENDERER_OFFSET);
        if (!strcmp(name, HUD_LAYER_RTTI) && renderer) layer = *(int*)(renderer + RENDERER_LAYER_OFFSET);
    });

    auto renderer = layer >= 0 ? game::renderer_add(scene, game::entity_create(scene), symbol) : 0;
    if (!renderer) return 0;

    *(int*)(renderer + RENDERER_LAYER_OFFSET) = layer;
    logger.write("encounter_preview: %s on layer %d", symbol, layer);
    return renderer;
}

// Hides every child of a renderer's clip except one, which it returns. The clip can rebuild its frame, so this runs every tick.
static uintptr_t overlay_isolate(uintptr_t renderer, uint32_t keptDepth)
{
    auto root = renderer ? *(uintptr_t*)(renderer + RENDERER_ROOT_OFFSET) : 0;
    auto kept = game::child_get(root, keptDepth);
    if (!kept) return 0;

    *(uint8_t*)(root + DISPLAY_PLAY_FLAGS_OFFSET) &= ~IS_PLAYING_BIT;
    for (uint32_t depth = 0; depth < *(uint32_t*)(root + CONTAINER_COUNT_OFFSET); depth++)
        if (depth != keptDepth) game::display_hide(game::child_get(root, depth));

    *(uint8_t*)(kept + DISPLAY_FLAGS_OFFSET) |= IS_VISIBLE_BIT;
    return kept;
}

// A tooltip's title strip alone, reading "Preview", at the top right.
static void watermark_update()
{
    auto root = preview.watermarkRenderer ? *(uintptr_t*)(preview.watermarkRenderer + RENDERER_ROOT_OFFSET) : 0;
    auto text = game::child_get(root, WATERMARK_TEXT_DEPTH);
    if (!text) return;

    if (!preview.isWatermarkSet) game::text_set(text, WATERMARK_KEY);
    preview.isWatermarkSet = true;

    *(uint8_t*)(root + DISPLAY_PLAY_FLAGS_OFFSET) &= ~IS_PLAYING_BIT;
    game::display_hide(game::child_get(root, WATERMARK_BODY_DEPTH));
    game::display_hide(game::child_get(root, WATERMARK_DESC_DEPTH));
    *(float*)(root + DISPLAY_X_OFFSET) = WATERMARK_X;
    *(float*)(root + DISPLAY_Y_OFFSET) = WATERMARK_Y;
}

// Keeps the paw alone at the bottom left and drives its hover and press frames, its tooltip, its sounds and its click.
// The clip can rebuild its frame, so the hiding runs every tick.
static void button_update()
{
    auto root = preview.buttonRenderer ? *(uintptr_t*)(preview.buttonRenderer + RENDERER_ROOT_OFFSET) : 0;
    auto paw = overlay_isolate(preview.buttonRenderer, BUTTON_DEPTH);
    if (!paw) return;

    *(float*)(paw + DISPLAY_X_OFFSET) = BUTTON_X;
    *(float*)(paw + DISPLAY_Y_OFFSET) = BUTTON_Y;

    auto isHovered = game::is_child_hovered(preview.buttonRenderer, BUTTON_CHILD);
    if (isHovered && !preview.isButtonHovered) game::sound_play(preview.buttonRenderer, HOVER_SOUND);
    preview.isButtonHovered = isHovered;
    clip::go_to(paw, !isHovered ? BUTTON_FRAME_UP : (input::is_button_held(MouseButton::LEFT) ? BUTTON_FRAME_DOWN : BUTTON_FRAME_OVER));
    if (!isHovered) return;

    if (game::is_tooltip_ready())
    {
        alignas(16) uint8_t info[game::TOOLTIP_INFO_SIZE];
        game::tooltip_build(info, BUTTON_TOOLTIP_CLIP);
        game::tooltip_field_localize(info, TOOLTIP_TITLE_FIELD, BUTTON_TITLE_KEY);
        game::tooltip_field_localize(info, TOOLTIP_DESC_FIELD, BUTTON_DESC_KEY);
        game::tooltip_show(BUTTON_TOOLTIP_ID, info, TooltipLevel::MAIN);
    }

    if (input::is_button_pressed(MouseButton::LEFT))
    {
        game::sound_play(preview.buttonRenderer, CLICK_SOUND);
        preview.state = PreviewState::CLOSING;
        if (!fade_start(EXIT_SOUND)) callback_call(nullptr);
    }
}

// Hides the renderers of the battle's screen HUD (turn order, round counter, action bar, speed toggle).
static void hud_hide()
{
    uintptr_t entities[HUD_ENTITIES_MAX];
    int entityCount = 0;
    components_each(preview.battleScene, [&](uintptr_t component, const char* name)
    {
        if (entityCount < HUD_ENTITIES_MAX && is_name_in(name, HUD_RTTI_NAMES, std::size(HUD_RTTI_NAMES)))
            entities[entityCount++] = *(uintptr_t*)(component + COMPONENT_ENTITY_OFFSET);
    });

    components_each(preview.battleScene, [&](uintptr_t component, const char* name)
    {
        if (component == preview.buttonRenderer || !is_name_in(name, RENDERER_RTTI_NAMES, std::size(RENDERER_RTTI_NAMES))) return;

        auto entity = *(uintptr_t*)(component + COMPONENT_ENTITY_OFFSET);
        for (int i = 0; i < entityCount; i++)
            if (entities[i] == entity) game::display_hide(*(uintptr_t*)(component + RENDERER_ROOT_OFFSET));
    });
}

// The battle opens with the camera lowering onto the field. The scene runs fast for a few ticks while the fade holds on
// black, so the preview is already settled when it shows.
static void settle_update()
{
    if (preview.ticks > SETTLE_TICKS + 1) return;

    auto isSettling = preview.ticks <= SETTLE_TICKS;
    auto speed = isSettling ? SETTLE_SPEED : 1.0;
    if (preview.fadeRenderer) *(double*)(preview.fadeRenderer + RENDERER_TIMESCALE_OFFSET) = isSettling ? 0.0 : FADE_SPEED;
    components_each(preview.battleScene, [&](uintptr_t component, const char*)
    {
        auto entity = *(uintptr_t*)(component + COMPONENT_ENTITY_OFFSET);
        if (entity) *(double*)(entity + ENTITY_TIMESCALE_OFFSET) = speed;
    });
}

// Adds the mod's desaturation pass to the preview's battle camera, under the HUD layer. The shader loads once, on the
// main thread, through the same call the battle uses for its own post process effect.
static void desaturate_apply(uintptr_t app)
{
    if (preview.isDesaturated || !preview.tactics) return;

    if (!isShaderTried)
    {
        isShaderTried = true;
        MsvcString name;
        MsvcString file;
        game::string_build(name, DESATURATE_SHADER_NAME);
        game::string_build(file, DESATURATE_SHADER_FILE);
        desaturateShader = shader_load(app, &name, &file);
        logger.write("encounter_preview: desaturate shader %p", (void*)desaturateShader);
    }

    auto camera = *(uintptr_t*)(preview.tactics + TACTICS_CAMERA_OFFSET);
    if (desaturateShader && camera) postprocess_add(camera, desaturateShader, POSTPROCESS_LAYER);
    preview.isDesaturated = true;
}

static void preview_enter()
{
    preview.state = PreviewState::CLOSED;
    auto director = game::director_get();
    if (!director || *(uint8_t*)(preview.mapScene + SCENE_IS_DYING_OFFSET)) return;

    battlePreview.snapshot_save(preview.snapshot);
    MsvcString path;
    if (!battlePreview.level_path_predict(preview.mapScreen, preview.node, path))
    {
        battlePreview.snapshot_restore(preview.snapshot);
        return;
    }

    MsvcString sceneName;
    game::string_build(sceneName, BATTLE_SCENE_NAME);
    preview.battleScene = scene_create(*(uintptr_t*)(director + DIRECTOR_SCENES_OFFSET), &sceneName);
    game::string_destroy(sceneName);

    map_scene_set(false);
    *(int*)(director + DIRECTOR_BATTLE_KIND_OFFSET) = battlePreview.battle_kind_get(preview.node);
    preview.tactics = tactics_create(preview.battleScene, game::entity_create(preview.battleScene), &path);
    game::string_destroy(path);

    if (preview.fadeRenderer) *(double*)(preview.fadeRenderer + RENDERER_TIMESCALE_OFFSET) = 0.0;
    preview.state = PreviewState::OPEN;
}

static void preview_leave()
{
    *(uint8_t*)(preview.battleScene + SCENE_IS_REMOVED_OFFSET) = 1;
    map_scene_set(true);
    battlePreview.snapshot_restore(preview.snapshot);
    preview = {};
}

// The fade midpoints enter or leave the preview, told apart by where the preview stands.
static void callback_call(Function*)
{
    if (preview.state == PreviewState::OPENING) preview_enter();
    else if (preview.state == PreviewState::CLOSING) preview_leave();
}

static void* callback_copy(Function* function, void* where)
{
    ((Function*)where)->vtable = function->vtable;
    ((Function*)where)->callable = (Function*)where;
    return where;
}

static const void* callback_type(Function*)
{
    return nullptr;
}

static void callback_delete(Function*, bool)
{
}

static const void* callback_get(Function* function)
{
    return function;
}

// Starts the fade into a node's preview. Returns whether the preview is on its way.
bool EncounterPreview::open(uintptr_t mapScreen, uintptr_t node)
{
    if (!isEnabled) return false;
    if (preview.state != PreviewState::CLOSED) return true;

    preview = { .mapScene = *(uintptr_t*)(mapScreen + COMPONENT_SCENE_OFFSET), .mapScreen = mapScreen, .node = node,
        .state = PreviewState::OPENING };
    if (!fade_start(ENTER_SOUND)) preview.state = PreviewState::CLOSED;
    return preview.state != PreviewState::CLOSED;
}

void EncounterPreview::update(uintptr_t app)
{
    if (preview.state != PreviewState::OPEN) return;

    preview.ticks++;
    desaturate_apply(app);
    settle_update();
    if (!preview.buttonRenderer) preview.buttonRenderer = overlay_create(preview.battleScene, BUTTON_CLIP);
    if (!preview.watermarkRenderer) preview.watermarkRenderer = overlay_create(preview.battleScene, WATERMARK_CLIP);
    hud_hide();
    watermark_update();
    button_update();
    if (preview.state == PreviewState::OPEN && input::is_button_pressed(MouseButton::RIGHT))
    {
        preview.state = PreviewState::CLOSING;
        if (!fade_start(EXIT_SOUND)) preview_leave();
    }
}

// The battle's turn flow (start banner, rounds, AI) stays still in the preview.
static void turn_control_update_hook(uintptr_t control)
{
    if (!encounterPreview.is_frozen(control)) turn_control_update_original(control);
}

bool EncounterPreview::is_frozen(uintptr_t component)
{
    return preview.battleScene && *(uintptr_t*)(component + COMPONENT_SCENE_OFFSET) == preview.battleScene;
}

void EncounterPreview::load()
{
    if (!settings.is_enabled("encounter_preview")) return;

    auto tacticsUpdate = image.vtable_slot_get(TACTICS_RTTI, COMPONENT_UPDATE_SLOT);
    auto battleReference = tacticsUpdate ? image.reference_find_in(BATTLE_SCENE_NAME, tacticsUpdate) : 0;
    auto enterNode = image.function_find(ENTER_NODE_ANCHOR);
    auto turnUpdate = image.vtable_slot_get(TURN_CONTROL_RTTI, COMPONENT_UPDATE_SLOT);
    auto postprocess = image.reference_find_in(POSTPROCESS_ANCHOR, (void*)image.function_find(POSTPROCESS_ANCHOR));
    shader_load = postprocess ? (ShaderLoad)image.call_find(postprocess, CallSide::AFTER, SHADER_LOAD_CALL) : nullptr;
    postprocess_add = postprocess ? (PostprocessAdd)image.call_find(postprocess, CallSide::AFTER, POSTPROCESS_ADD_CALL) : nullptr;

    scene_create = battleReference ? (SceneCreate)image.call_find(battleReference, CallSide::AFTER, SCENE_CREATE_CALL) : nullptr;
    tactics_create = battleReference ? (TacticsCreate)image.call_find(battleReference, CallSide::AFTER, TACTICS_CREATE_CALL) : nullptr;
    fade_create = (FadeCreate)image.function_find(FADE_ANCHOR, ENTER_NODE_ANCHOR);
    fadeHolder = enterNode ? (uintptr_t*)image.global_find(enterNode, FADE_HOLDER_FIELD) : nullptr;
    auto status = turnUpdate ? MH_CreateHook(turnUpdate, (void*)turn_control_update_hook, (void**)&turn_control_update_original) : MH_ERROR_FUNCTION_NOT_FOUND;

    isEnabled = status == MH_OK && scene_create && tactics_create && fade_create && fadeHolder && shader_load && postprocess_add
        && game::is_entity_ready();
    logger.write("encounter_preview: scene %p, tactics %p, fade %p, holder %p, %s", (void*)scene_create, (void*)tactics_create,
        (void*)fade_create, (void*)fadeHolder, MH_StatusToString(status));
}
