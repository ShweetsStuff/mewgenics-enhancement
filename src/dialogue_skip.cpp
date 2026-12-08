#include "dialogue_skip.hpp"
#include "clip.hpp"
#include "fast_forward.hpp"
#include "game.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cstring>
#include <unordered_map>

DialogueSkip dialogueSkip;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int STALL_TICKS = 120;
constexpr int BANNER_FRAMES = 1000;
constexpr double TICK_SECONDS = 1.0 / 60.0;
constexpr double HOLD_FILL_RATE = 0.75;
constexpr double HOLD_DRAIN_RATE = 4.0;
constexpr double HOLD_SHOWN_MIN = 0.5;
constexpr double ALPHA_IN_RATE = 4.0;
constexpr double ALPHA_OUT_RATE = 1.0;
constexpr double DIALOG_SPEED_FAST = 100.0;
constexpr double RENDERER_SPEED_FAST = 10.0;
constexpr char CONTROLLER_RTTI[] = ".?AVNPCDialogController@glaiel@@";
constexpr char BANNER_ANCHOR[] = "CutsceneSkipBanner";
constexpr char CONTROLLER_INIT_ANCHOR[] = "InitDialogText";
constexpr char BANNER_LABEL_NAME[] = "CUTSCENE_HOLD_TO_SKIP";
static const char BANNER_LABEL_KEY[] = "DIALOGUE_HOLD_TO_SKIP";
constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
constexpr uintptr_t SCENE_IS_DYING_OFFSET = 0x4b0;
constexpr uintptr_t CONTROLLER_RENDERER_OFFSET = 0x38;
constexpr uintptr_t CONTROLLER_TYPEWRITER_OFFSET = 0x48;
constexpr uintptr_t CONTROLLER_IS_FAST_OFFSET = 0x60;
constexpr uintptr_t CONTROLLER_SEQUENCE_OFFSET = 0xc8;
constexpr uintptr_t CONTROLLER_PIECE_OFFSET = 0xf4;
constexpr uintptr_t TYPEWRITER_SPEED_OFFSET = 0x90;
constexpr uintptr_t RENDERER_TIMESCALE_OFFSET = 0x30;
constexpr uintptr_t RENDERER_LAYER_OFFSET = 0x54;
constexpr uintptr_t RENDERER_ALPHA_OFFSET = 0x60;
constexpr uintptr_t CLIP_PLAY_FLAGS_OFFSET = 0x9;
constexpr uint8_t CLIP_IS_PLAYING_BIT = 0x2;
constexpr uintptr_t CLIP_CHILD_CAPACITY_OFFSET = 0xa8;
constexpr uintptr_t CLIP_CHILD_COUNT_OFFSET = 0xac;
constexpr uintptr_t CLIP_CHILDREN_OFFSET = 0xb0;
constexpr uint32_t CLIP_CHILDREN_INLINE = 4;
constexpr uintptr_t DISPLAY_NAME_OFFSET = 0x48;

struct Dialogue
{
    uintptr_t banner = 0;
    uintptr_t scene = 0;
    uintptr_t sequence = 0;
    double alpha = 0.0;
    double progress = 0.0;
    int piece = -1;
    int stallTicks = 0;
    bool isArmed = true;
    bool isSkipping = false;
};

using Update = void (*)(uintptr_t component);
using ControllerInit = void (*)(uintptr_t controller, uintptr_t first, uintptr_t second);

static Update controller_update_original;
static ControllerInit controller_init_original;
static std::unordered_map<uintptr_t, Dialogue> dialogues;

// The banner's text field localizes itself from its instance name, so renaming it swaps in our label.
static void banner_label_set(uintptr_t movieClip)
{
    auto capacity = *(uint32_t*)(movieClip + CLIP_CHILD_CAPACITY_OFFSET);
    auto count = *(uint32_t*)(movieClip + CLIP_CHILD_COUNT_OFFSET);
    auto children = capacity > CLIP_CHILDREN_INLINE ? *(uintptr_t**)(movieClip + CLIP_CHILDREN_OFFSET) : (uintptr_t*)(movieClip + CLIP_CHILDREN_OFFSET);

    for (uint32_t i = 0; i < count; i++)
    {
        auto name = (const char**)(children[i] + DISPLAY_NAME_OFFSET);
        if (*name && !strcmp(*name, BANNER_LABEL_NAME)) *name = BANNER_LABEL_KEY;
    }
}

static uintptr_t banner_create(uintptr_t controller)
{
    auto scene = *(uintptr_t*)(controller + COMPONENT_SCENE_OFFSET);
    if (*(uint8_t*)(scene + SCENE_IS_DYING_OFFSET)) return 0;

    auto banner = game::renderer_add(scene, game::entity_create(scene), BANNER_ANCHOR);
    auto movieClip = clip::from_renderer(banner);
    if (!movieClip) return banner;

    auto speaker = *(uintptr_t*)(controller + CONTROLLER_RENDERER_OFFSET);
    if (speaker) *(int*)(banner + RENDERER_LAYER_OFFSET) = *(int*)(speaker + RENDERER_LAYER_OFFSET) + 1;

    *(uint8_t*)(movieClip + CLIP_PLAY_FLAGS_OFFSET) &= ~CLIP_IS_PLAYING_BIT;
    *(double*)(banner + RENDERER_ALPHA_OFFSET) = 0.0;
    banner_label_set(movieClip);
    return banner;
}

// The banner appears only past half the hold, so plain clicks never flash it, and its radial fills over the visible half.
static void banner_update(uintptr_t controller, Dialogue& dialogue, bool isShown)
{
    auto target = isShown ? 1.0 : 0.0;
    auto rate = (isShown ? ALPHA_IN_RATE : ALPHA_OUT_RATE) * TICK_SECONDS;
    dialogue.alpha = std::clamp(target, dialogue.alpha - rate, dialogue.alpha + rate);
    if (!dialogue.banner && dialogue.alpha <= 0.0) return;

    if (!dialogue.banner) dialogue.banner = banner_create(controller);
    auto movieClip = clip::from_renderer(dialogue.banner);
    if (!movieClip) return;

    auto shownProgress = (dialogue.progress - HOLD_SHOWN_MIN) / (1.0 - HOLD_SHOWN_MIN);
    clip::go_to(movieClip, (int)(std::clamp(shownProgress, 0.0, 1.0) * BANNER_FRAMES));
    *(uint8_t*)(movieClip + CLIP_PLAY_FLAGS_OFFSET) &= ~CLIP_IS_PLAYING_BIT;
    *(double*)(dialogue.banner + RENDERER_ALPHA_OFFSET) = dialogue.alpha;
}

// Holds the game's own fast dialogue mode (normally the S key) for the controller, after its update rewrites it.
static void fast_mode_apply(uintptr_t controller)
{
    *(uint8_t*)(controller + CONTROLLER_IS_FAST_OFFSET) = 1;
    *(double*)(*(uintptr_t*)(controller + CONTROLLER_TYPEWRITER_OFFSET) + TYPEWRITER_SPEED_OFFSET) = DIALOG_SPEED_FAST;

    auto speaker = *(uintptr_t*)(controller + CONTROLLER_RENDERER_OFFSET);
    if (speaker) *(double*)(speaker + RENDERER_TIMESCALE_OFFSET) = RENDERER_SPEED_FAST;
    fastForward.speed_up();
}

// Ends a skip when the script finishes or sits on one piece too long, which means it waits on the player.
static void skip_track(uintptr_t controller, Dialogue& dialogue)
{
    auto sequence = *(uintptr_t*)(controller + CONTROLLER_SEQUENCE_OFFSET);
    auto piece = *(int*)(controller + CONTROLLER_PIECE_OFFSET);
    auto isMoving = sequence != dialogue.sequence || piece != dialogue.piece;

    dialogue.stallTicks = isMoving ? 0 : dialogue.stallTicks + 1;
    dialogue.sequence = sequence;
    dialogue.piece = piece;
    if (!sequence || dialogue.stallTicks > STALL_TICKS) dialogue.isSkipping = false;
}

// A new controller may reuse a freed one's address, so its cached banner must go.
static void controller_init_hook(uintptr_t controller, uintptr_t first, uintptr_t second)
{
    dialogues.erase(controller);
    controller_init_original(controller, first, second);
}

static void controller_update_hook(uintptr_t controller)
{
    auto& dialogue = dialogues[controller];
    auto scene = *(uintptr_t*)(controller + COMPONENT_SCENE_OFFSET);
    if (dialogue.scene != scene) dialogue = { .scene = scene };

    auto isTalking = *(uintptr_t*)(controller + CONTROLLER_SEQUENCE_OFFSET) != 0;
    auto isHeld = input::is_mouse_held();
    dialogue.isArmed = dialogue.isArmed || !isHeld;

    if (dialogue.isSkipping) *(uint8_t*)(controller + CONTROLLER_IS_FAST_OFFSET) = 1;
    else if (isTalking && isHeld && dialogue.isArmed) dialogue.progress += HOLD_FILL_RATE * TICK_SECONDS;
    else dialogue.progress = std::max(0.0, dialogue.progress - HOLD_DRAIN_RATE * TICK_SECONDS);

    if (dialogue.progress >= 1.0)
    {
        dialogue = { .banner = dialogue.banner, .scene = scene, .alpha = dialogue.alpha, .isArmed = false, .isSkipping = true };
        *(uint8_t*)(controller + CONTROLLER_IS_FAST_OFFSET) = 1;
    }

    controller_update_original(controller);

    if (dialogue.isSkipping)
    {
        fast_mode_apply(controller);
        skip_track(controller, dialogue);
    }

    banner_update(controller, dialogue, isTalking && !dialogue.isSkipping && dialogue.progress >= HOLD_SHOWN_MIN);
}

void DialogueSkip::load()
{
    if (!settings.is_enabled("skip_dialogue")) return;

    auto update = image.vtable_slot_get(CONTROLLER_RTTI, COMPONENT_UPDATE_SLOT);
    auto init = (void*)image.function_find(CONTROLLER_INIT_ANCHOR);
    auto isFound = update && init && game::is_entity_ready();
    auto status = isFound ? MH_CreateHook(init, (void*)controller_init_hook, (void**)&controller_init_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    if (status == MH_OK) status = MH_CreateHook(update, (void*)controller_update_hook, (void**)&controller_update_original);
    logger.write("dialogue_skip: update %p, %s", update, MH_StatusToString(status));
}
