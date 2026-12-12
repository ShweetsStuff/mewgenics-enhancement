#include "sequences.hpp"
#include "encounter_preview.hpp"
#include "clip.hpp"
#include "fast_forward.hpp"
#include "image.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

Sequences sequences;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int CUTSCENE_SKIP_SLOT = 16;
constexpr uintptr_t CUTSCENE_FADE_OFFSET = 0x120;
constexpr uintptr_t CUTSCENE_HOLD_OFFSET = 0x128;
constexpr double CUTSCENE_FADE_SPEEDUP = 2.0;
constexpr double CUTSCENE_HOLD_SPEEDUP = 2.0;
constexpr int SKIP_TAIL_FRAMES = 15;
constexpr double TRANSITION_DELAY_SKIPPED = 1e-6;
constexpr uintptr_t COMPONENT_ENTITY_OFFSET = 0x18;
constexpr uintptr_t TRANSITION_RENDERER_OFFSET = 0x38;
constexpr uintptr_t TRANSITION_IS_HANDOFF_REACHED_OFFSET = 0xa1;
constexpr uintptr_t TRANSITION_DELAY_OFFSET = 0xa8;
constexpr uintptr_t DELETER_CLIP_OFFSET = 0x38;
constexpr uintptr_t EVENT_RENDERER_OFFSET = 0x38;
constexpr uintptr_t EVENT_ANIMATOR_OFFSET = 0x58;
constexpr uintptr_t ANIMATOR_DONE_CALLBACK_OFFSET = 0x208;
constexpr char ANIMATOR_RTTI[] = ".?AVAnimator@glaiel@@";
constexpr int ANIMATOR_EARLY_UPDATE_SLOT = 15;
constexpr uintptr_t DELETER_RENDERER_OFFSET = 0x40;
constexpr int TRANSITION_UPDATE_SLOT = 8;
constexpr uintptr_t TRANSITION_NAME_OFFSET = 0x40;
constexpr uintptr_t TRANSITION_IS_MIDPOINT_REACHED_OFFSET = 0xa2;
constexpr uintptr_t MARKER_NEXT_NODE_OFFSET = 0x58;
constexpr uintptr_t MARKER_DESTINATION_OFFSET = 0x60;
constexpr uintptr_t ZOOMER_CLIP_OFFSET = 0x108;
constexpr uintptr_t ZOOMER_DELAY_OFFSET = 0xc0;
constexpr uintptr_t ZOOMER_FLIGHT_OFFSET = 0xc8;
constexpr uintptr_t ZOOMER_IS_FLYING_OFFSET = 0xd0;
constexpr uintptr_t MSVC_STRING_SIZE_OFFSET = 0x10;
constexpr uintptr_t MSVC_STRING_CAPACITY_OFFSET = 0x18;
constexpr size_t MSVC_STRING_INLINE_CAPACITY = 15;

constexpr uintptr_t LEVEL_IS_VICTORY_OFFSET = 0x1b8;
constexpr uintptr_t LEVEL_IS_DEFEAT_OFFSET = 0x1ba;
constexpr uintptr_t LEVEL_END_TIMER_OFFSET = 0x1b0;
constexpr double LEVEL_END_BANNER_SECONDS = 1.71;

constexpr const char* BATTLE_END_TRANSITIONS[] = { "CombatMessage_VictoryWithRewards", "CombatMessage_Victory", "CombatMessage_Defeat",
    "CombatMessage_DefeatButch" };
constexpr const char* HOLD_TRANSITIONS[] = { "CombatMessage_VictoryWithRewards", "CombatMessage_Victory", "CombatMessage_Defeat",
    "CombatMessage_DefeatButch" };
// Scene transitions with content on both sides of their hand-off: one click jumps before it, then near the end.
constexpr const char* RUN_TRANSITIONS[] = { "AdventureEmbarkCutscene", "ButchJobEmbarkCutscene", "ChapterIntro", "AdventureReturnCutscene",
    "AdventureReturnEarlyCutscene", "VSBossIntro", "WakeUpTransition_Out", "EndDayTransition", "StartDayTransition", "EventBattleTransition",
    "EventOutTransition", "ShopOutTransition", "DepartTransition", "DefendHouseTransition", "LevelUpInTransition" };
constexpr const char* MAP_TRANSITIONS[] = { "BattleInTransition", "EnterHardBattleTransition", "MinibossIntro", "BossIntro",
    "EventInTransition", "ShopInTransition", "ItemInTransition", "FadeToBlack" };

using Update = void (*)(uintptr_t component);
static Update transition_update_original;
static Update marker_update_original;
static Update zoomer_update_original;
static Update popup_update_original;
static Update level_update_original;
static Update deleter_update_original;
using AnimatorTimeline = uintptr_t (*)(uintptr_t animator);
static AnimatorTimeline animator_timeline;
static uintptr_t endRushedTransition;
static bool isNextTransitionCovered;
static bool isBattleEndRushed;
static uintptr_t skippedBannerEntity;
static std::vector<std::string> transitionNames;

static bool is_string_equal(uintptr_t string, const std::string& other)
{
    auto size = *(size_t*)(string + MSVC_STRING_SIZE_OFFSET);
    auto isHeap = *(size_t*)(string + MSVC_STRING_CAPACITY_OFFSET) > MSVC_STRING_INLINE_CAPACITY;
    auto text = isHeap ? *(const char**)string : (const char*)string;
    return size == other.size() && !memcmp(text, other.data(), size);
}

static bool is_transition_named(uintptr_t transition, const char* const* names, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (is_string_equal(transition + TRANSITION_NAME_OFFSET, names[i])) return true;

    return false;
}

static bool is_transition_watched(uintptr_t transition)
{
    for (auto& name : transitionNames)
        if (is_string_equal(transition + TRANSITION_NAME_OFFSET, name)) return true;

    return false;
}

// Transitions lock input until their hand-off frame, so a skip jumps to just before it.
// Results banners first stop where their panel holds still, so a click reveals the rewards before moving on.
// Run cutscene transitions keep playing past the hand-off, so the same click later jumps near their end too.
static void transition_skip(uintptr_t transition)
{
    auto movieClip = clip::from_renderer(*(uintptr_t*)(transition + TRANSITION_RENDERER_OFFSET));
    if (!movieClip) return;

    auto endFrame = clip::frame_count_get(movieClip) - 1 - SKIP_TAIL_FRAMES;
    if (*(uint8_t*)(transition + TRANSITION_IS_HANDOFF_REACHED_OFFSET)) return clip::skip_to(movieClip, endFrame);

    auto delay = (double*)(transition + TRANSITION_DELAY_OFFSET);
    if (*delay > TRANSITION_DELAY_SKIPPED) *delay = TRANSITION_DELAY_SKIPPED;

    auto handoffFrame = clip::handoff_frame_find(movieClip);
    if (handoffFrame <= 0) return clip::skip_to(movieClip, endFrame);

    auto isHolding = is_transition_named(transition, HOLD_TRANSITIONS, std::size(HOLD_TRANSITIONS));
    auto holdFrame = isHolding ? clip::hold_frame_find(movieClip, handoffFrame - SKIP_TAIL_FRAMES) : -1;
    clip::skip_to(movieClip, holdFrame >= 0 ? holdFrame : handoffFrame - SKIP_TAIL_FRAMES);
    if (is_transition_named(transition, RUN_TRANSITIONS, std::size(RUN_TRANSITIONS))) endRushedTransition = transition;
}

// Jumps a transition to the frame before its hand-off, fully covered, so only its reveal half ever shows.
// The covered frame renders once before the hand-off loads the next scene, so the load holds on black.
static void transition_cover(uintptr_t transition)
{
    auto movieClip = clip::from_renderer(*(uintptr_t*)(transition + TRANSITION_RENDERER_OFFSET));
    auto handoffFrame = movieClip ? clip::handoff_frame_find(movieClip) : -1;
    if (handoffFrame <= 1) return;

    auto delay = (double*)(transition + TRANSITION_DELAY_OFFSET);
    if (*delay > TRANSITION_DELAY_SKIPPED) *delay = TRANSITION_DELAY_SKIPPED;
    clip::skip_to(movieClip, handoffFrame - 1);
}

static void transition_update_hook(uintptr_t transition)
{
    auto isBeforeHandoff = !*(uint8_t*)(transition + TRANSITION_IS_MIDPOINT_REACHED_OFFSET);
    if (isNextTransitionCovered && isBeforeHandoff)
    {
        isNextTransitionCovered = false;
        transition_cover(transition);
    }

    if (isBattleEndRushed && isBeforeHandoff && is_transition_named(transition, BATTLE_END_TRANSITIONS, std::size(BATTLE_END_TRANSITIONS)))
    {
        isBattleEndRushed = false;
        transition_skip(transition);
    }

    auto isSkippable = isBeforeHandoff && is_transition_watched(transition);
    if (isSkippable && fastForward.is_skipped(transition) && fastForward.is_skip_fresh()) transition_skip(transition);

    if (!isBeforeHandoff && transition == endRushedTransition)
    {
        endRushedTransition = 0;
        transition_skip(transition);
    }

    transition_update_original(transition);
}

// The next transition to start skips its covering half, e.g. the continue circle when the mod opens a save itself.
void Sequences::transition_cover_next()
{
    isNextTransitionCovered = true;
}

bool Sequences::is_cover_pending()
{
    return isNextTransitionCovered;
}

static void marker_update_hook(uintptr_t marker)
{
    auto isWalking = *(uintptr_t*)(marker + MARKER_NEXT_NODE_OFFSET) || *(uintptr_t*)(marker + MARKER_DESTINATION_OFFSET);
    if (isWalking && fastForward.is_skipped(marker)) fastForward.speed_up();
    marker_update_original(marker);
}

// All floaters skip together. They start at once and land on their next tick, which still credits the backpack.
static void zoomer_update_hook(uintptr_t zoomer)
{
    static uint8_t zoomerGroupId;

    if (fastForward.is_skipped((uintptr_t)&zoomerGroupId))
    {
        if (!*(uintptr_t*)(zoomer + ZOOMER_CLIP_OFFSET)) *(double*)(zoomer + ZOOMER_DELAY_OFFSET) = -1.0;
        else
        {
            *(uint8_t*)(zoomer + ZOOMER_IS_FLYING_OFFSET) = 1;
            *(double*)(zoomer + ZOOMER_FLIGHT_OFFSET) = 1.0;
        }
    }

    zoomer_update_original(zoomer);
}

// Battle start and round banners. Turns cannot begin while one exists.
static void popup_update_hook(uintptr_t popup)
{
    if (fastForward.is_skipped(popup) && fastForward.is_skip_fresh()) skippedBannerEntity = *(uintptr_t*)(popup + COMPONENT_ENTITY_OFFSET);
    popup_update_original(popup);
}

// Banner clips are deleted by an AnimationDeleter on the popup's entity. A skip plays them to near their last frame.
static void deleter_update_hook(uintptr_t deleter)
{
    if (skippedBannerEntity && *(uintptr_t*)(deleter + COMPONENT_ENTITY_OFFSET) == skippedBannerEntity)
    {
        auto movieClip = *(uintptr_t*)(deleter + DELETER_CLIP_OFFSET);
        if (!movieClip) movieClip = clip::from_renderer(*(uintptr_t*)(deleter + DELETER_RENDERER_OFFSET));
        if (movieClip) clip::skip_to(movieClip, clip::frame_count_get(movieClip) - 1 - SKIP_TAIL_FRAMES);
        skippedBannerEntity = 0;
    }

    deleter_update_original(deleter);
}

// A click during the victory or defeat cheers moves the end timer to the banner, and the banner itself opens on
// its rewards, so one click shows the results.
static void level_update_hook(uintptr_t level)
{
    if (encounterPreview.is_frozen(level)) return;

    auto isEnding = *(uint8_t*)(level + LEVEL_IS_VICTORY_OFFSET) || *(uint8_t*)(level + LEVEL_IS_DEFEAT_OFFSET);
    if (!isEnding) isBattleEndRushed = false;

    if (isEnding && fastForward.is_skipped(level) && fastForward.is_skip_fresh())
    {
        auto timer = (double*)(level + LEVEL_END_TIMER_OFFSET);
        *timer = std::max(*timer, LEVEL_END_BANNER_SECONDS);
        isBattleEndRushed = true;
    }

    level_update_original(level);
}

// Event animations jump to 15 frames before their end on a click. The event card stops just before its next script
// (intro, result reveal). The cat's reaction stops just before the last frame of its rig's timeline clip, where the
// Animator's own end listener finishes the reaction and fires the event's callback.
void Sequences::event_update(uintptr_t event)
{
    if (!animator_timeline) return;

    auto animator = *(uintptr_t*)(event + EVENT_ANIMATOR_OFFSET);
    auto isCatAnimating = animator && *(uintptr_t*)(animator + ANIMATOR_DONE_CALLBACK_OFFSET);
    auto eventClip = clip::from_renderer(*(uintptr_t*)(event + EVENT_RENDERER_OFFSET));
    auto isEventPlaying = eventClip && clip::is_playing(eventClip);
    if (!(isCatAnimating || isEventPlaying) || !fastForward.is_skipped(event) || !fastForward.is_skip_fresh()) return;

    auto timeline = isCatAnimating ? animator_timeline(animator) : eventClip;
    auto frame = !timeline ? -1 : isCatAnimating ? clip::frame_count_get(timeline) - 1 : clip::script_frame_next_find(timeline);
    if (frame > 0) clip::skip_to(timeline, frame - SKIP_TAIL_FRAMES);
}

// Cutscenes carry the game's own hold-to-skip, so they keep clicks to themselves.
static Update cutscene_update_original;

static void cutscene_update_hook(uintptr_t cutscene)
{
    fastForward.suppress();
    cutscene_update_original(cutscene);
}

// Holding skip fills the cutscene's hold meter, and the cutscene skips once it is full. A skipped cutscene then fades out
// over a second. Whatever the game added to either this frame is scaled, so each takes half as long.
static Update cutscene_skip_original;

static void cutscene_skip_hook(uintptr_t cutscene)
{
    auto hold = (double*)(cutscene + CUTSCENE_HOLD_OFFSET);
    auto fade = (double*)(cutscene + CUTSCENE_FADE_OFFSET);
    auto holdBefore = *hold;
    auto fadeBefore = *fade;
    cutscene_skip_original(cutscene);
    if (*hold > holdBefore) *hold = holdBefore + (*hold - holdBefore) * CUTSCENE_HOLD_SPEEDUP;
    if (*fade > fadeBefore) *fade = fadeBefore + (*fade - fadeBefore) * CUTSCENE_FADE_SPEEDUP;
}

static void hook_create(const char* rttiName, int slot, void* detour, Update* original)
{
    auto target = image.vtable_slot_get(rttiName, slot);
    auto status = target ? MH_CreateHook(target, detour, (void**)original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("sequences: %s slot %d at %p, %s", rttiName, slot, target, MH_StatusToString(status));
}

void Sequences::load()
{
    if (settings.is_enabled("skip_npc_intro")) transitionNames.push_back("NPCIntro");
    if (settings.is_enabled("skip_level_up")) transitionNames.push_back("LevelUpOutTransition");
    if (settings.is_enabled("skip_map_enter"))
        for (auto name : MAP_TRANSITIONS) transitionNames.push_back(name);

    if (settings.is_enabled("skip_battle_end"))
        for (auto name : BATTLE_END_TRANSITIONS) transitionNames.push_back(name);

    if (settings.is_enabled("treasure_room")) transitionNames.push_back("ItemOutTransition");

    if (settings.is_enabled("skip_cutscenes"))
    {
        for (auto name : RUN_TRANSITIONS) transitionNames.push_back(name);
        hook_create(".?AVSwfCutscene@glaiel@@", CUTSCENE_SKIP_SLOT, (void*)cutscene_skip_hook, &cutscene_skip_original);
    }

    hook_create(".?AVSwfCutscene@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)cutscene_update_hook, &cutscene_update_original);

    if (!transitionNames.empty() || settings.is_enabled("auto_continue"))
        hook_create(".?AVTransition@glaiel@@", TRANSITION_UPDATE_SLOT, (void*)transition_update_hook, &transition_update_original);

    if (settings.is_enabled("skip_battle_start"))
    {
        hook_create(".?AVCombatMessagePopup@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)popup_update_hook, &popup_update_original);
        hook_create(".?AVAnimationDeleter@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)deleter_update_hook, &deleter_update_original);
    }

    if (settings.is_enabled("skip_battle_end") || settings.is_enabled("encounter_preview"))
        hook_create(".?AVLevel@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)level_update_hook, &level_update_original);

    // The Animator's early update first asks for its rig's timeline clip, to listen for that clip's last frame.
    auto animatorEarlyUpdate = (uintptr_t)image.vtable_slot_get(ANIMATOR_RTTI, ANIMATOR_EARLY_UPDATE_SLOT);
    if (settings.is_enabled("skip_event_animations") && animatorEarlyUpdate)
        animator_timeline = (AnimatorTimeline)image.call_find(animatorEarlyUpdate, CallSide::AFTER);
    logger.write("sequences: animator timeline getter at %p", (void*)animator_timeline);

    if (settings.is_enabled("skip_map_walk"))
        hook_create(".?AVMapMarker@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)marker_update_hook, &marker_update_original);

    if (settings.is_enabled("skip_loot_floaters"))
        hook_create(".?AVInventoryZoomer@glaiel@@", COMPONENT_UPDATE_SLOT, (void*)zoomer_update_hook, &zoomer_update_original);
}
