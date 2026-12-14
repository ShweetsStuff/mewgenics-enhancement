#include "clip.hpp"
#include <algorithm>
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"

#include <cstring>
namespace clip
{
    constexpr int DISPLAY_TYPE_SLOT = 0;
    constexpr int DISPLAY_TYPE_MOVIE_CLIP = 2;
    constexpr int ADVANCE_SLOT = 4;
    constexpr int COMMAND_DO_ACTION = 5;
    constexpr int COMMAND_FRAME_SCRIPT = 6;
    constexpr uintptr_t RENDERER_DISPLAY_OBJECT_OFFSET = 0x80;
    constexpr uintptr_t ACCUMULATOR_OFFSET = 0x30;
    constexpr uintptr_t TIMELINE_OFFSET = 0xd0;
    constexpr uintptr_t CURRENT_FRAME_OFFSET = 0xd8;
    constexpr uintptr_t SPEED_OFFSET = 0xe4;
    constexpr uintptr_t TIMELINE_FRAMES_BEGIN_OFFSET = 0x08;
    constexpr uintptr_t TIMELINE_FRAMES_END_OFFSET = 0x10;
    constexpr uintptr_t FRAME_SIZE = 0x10;
    constexpr uintptr_t FRAME_COMMAND_COUNT_OFFSET = 0x4;
    constexpr uintptr_t FRAME_COMMANDS_OFFSET = 0x8;
    constexpr uintptr_t COMMAND_SIZE = 0x50;
    constexpr int HOLD_FRAMES_MIN = 30;
    constexpr uintptr_t PLAY_FLAGS_OFFSET = 0x9;
    constexpr uintptr_t TIMELINE_LABEL_LIST_OFFSET = 0x28;
    constexpr uintptr_t LABEL_NODE_NAME_OFFSET = 0x10;
    constexpr uintptr_t LABEL_NODE_FRAME_OFFSET = 0x30;
    constexpr uint8_t IS_PLAYING_BIT = 0x2;

    using DisplayType = int (*)(uintptr_t displayObject);
    using Advance = void (*)(uintptr_t movieClip, double frames);
    using GotoFrame = void (*)(uintptr_t movieClip, int frame);

    constexpr char CUTSCENE_RTTI[] = ".?AVSwfCutscene@glaiel@@";
    constexpr int CUTSCENE_INPUT_SLOT = 16;
    constexpr char GOTO_ANCHOR[] = "gotoAndStop";
    static GotoFrame goto_frame;

    // The native goto is the one call shared by the cutscene skip radial and the ActionScript gotoAndStop handler.
    void load()
    {
        auto cutsceneInput = (uintptr_t)image.vtable_slot_get(CUTSCENE_RTTI, CUTSCENE_INPUT_SLOT);
        goto_frame = cutsceneInput ? (GotoFrame)image.callee_common_find(cutsceneInput, GOTO_ANCHOR) : nullptr;
        logger.write("clip: goto_frame at %p", (void*)goto_frame);
    }

    // Jumps straight to a frame, running only that frame's scripts. Playback state is left as is.
    void go_to(uintptr_t movieClip, int frame)
    {
        if (goto_frame) goto_frame(movieClip, frame);
    }

    // Plays a clip from one of its labels, as ActionScript's gotoAndPlay does. A clip without the label is left alone.
    void play(uintptr_t movieClip, const char* label)
    {
        auto head = *(uintptr_t*)(*(uintptr_t*)(movieClip + TIMELINE_OFFSET) + TIMELINE_LABEL_LIST_OFFSET);

        for (auto node = head ? *(uintptr_t*)head : 0; node && node != head; node = *(uintptr_t*)node)
        {
            if (strcmp(game::text_get(*(MsvcString*)(node + LABEL_NODE_NAME_OFFSET)), label)) continue;

            go_to(movieClip, *(int*)(node + LABEL_NODE_FRAME_OFFSET));
            *(uint8_t*)(movieClip + PLAY_FLAGS_OFFSET) |= IS_PLAYING_BIT;
            return;
        }
    }

    uintptr_t from_renderer(uintptr_t renderer)
    {
        auto displayObject = renderer ? *(uintptr_t*)(renderer + RENDERER_DISPLAY_OBJECT_OFFSET) : 0;
        return displayObject && is_movie_clip(displayObject) ? displayObject : 0;
    }

    int frame_count_get(uintptr_t movieClip)
    {
        return **(int**)(movieClip + TIMELINE_OFFSET);
    }

    // Last root frame carrying a script. For transitions this is the DoTransition hand-off: earlier scripts only cue
    // talk animations or pre-transition effects, and advancing toward it still runs them all.
    int handoff_frame_find(uintptr_t movieClip)
    {
        auto timeline = *(uintptr_t*)(movieClip + TIMELINE_OFFSET);
        auto frames = *(uintptr_t*)(timeline + TIMELINE_FRAMES_BEGIN_OFFSET);
        auto framesEnd = *(uintptr_t*)(timeline + TIMELINE_FRAMES_END_OFFSET);
        auto handoff = -1;

        for (auto frame = frames; frame < framesEnd; frame += FRAME_SIZE)
        {
            auto commands = *(uintptr_t*)(frame + FRAME_COMMANDS_OFFSET);
            auto count = *(uint32_t*)(frame + FRAME_COMMAND_COUNT_OFFSET);

            for (uint32_t i = 0; i < count; i++)
            {
                auto type = *(uint8_t*)(commands + i * COMMAND_SIZE);
                if (type == COMMAND_DO_ACTION || type == COMMAND_FRAME_SCRIPT) handoff = (int)((frame - frames) / FRAME_SIZE);
            }
        }

        return handoff;
    }

    bool is_playing(uintptr_t movieClip)
    {
        return *(uint8_t*)(movieClip + PLAY_FLAGS_OFFSET) & IS_PLAYING_BIT;
    }

    static bool is_script_frame(uintptr_t frame)
    {
        auto commands = *(uintptr_t*)(frame + FRAME_COMMANDS_OFFSET);
        auto count = *(uint32_t*)(frame + FRAME_COMMAND_COUNT_OFFSET);

        for (uint32_t i = 0; i < count; i++)
        {
            auto type = *(uint8_t*)(commands + i * COMMAND_SIZE);
            if (type == COMMAND_DO_ACTION || type == COMMAND_FRAME_SCRIPT) return true;
        }

        return false;
    }

    // Next root frame after the current one that runs a script, or -1.
    int script_frame_next_find(uintptr_t movieClip)
    {
        auto timeline = *(uintptr_t*)(movieClip + TIMELINE_OFFSET);
        auto frames = *(uintptr_t*)(timeline + TIMELINE_FRAMES_BEGIN_OFFSET);
        auto count = frame_count_get(movieClip);

        for (auto frame = *(int*)(movieClip + CURRENT_FRAME_OFFSET) + 1; frame < count; frame++)
            if (is_script_frame(frames + frame * FRAME_SIZE)) return frame;

        return -1;
    }

    // Last frame of the labelled stretch playing now: the frame before the next label, or the clip's last frame.
    // Labels live in the timeline's unordered_map<std::string, int>, whose node list is walked from its head.
    int segment_end_find(uintptr_t movieClip)
    {
        auto head = *(uintptr_t*)(*(uintptr_t*)(movieClip + TIMELINE_OFFSET) + TIMELINE_LABEL_LIST_OFFSET);
        auto current = *(int*)(movieClip + CURRENT_FRAME_OFFSET);
        auto end = frame_count_get(movieClip);

        for (auto node = head ? *(uintptr_t*)head : 0; node && node != head; node = *(uintptr_t*)node)
        {
            auto frame = *(int*)(node + LABEL_NODE_FRAME_OFFSET);
            if (frame > current) end = std::min(end, frame);
        }

        return end - 1;
    }

    bool is_movie_clip(uintptr_t displayObject)
    {
        return displayObject && (*(DisplayType**)displayObject)[DISPLAY_TYPE_SLOT](displayObject) == DISPLAY_TYPE_MOVIE_CLIP;
    }

    // Start of the next still stretch (no timeline commands for HOLD_FRAMES_MIN frames), such as a results panel
    // sitting on screen. Skips the stretch the clip is already in. Returns -1 when none lies before beforeFrame.
    int hold_frame_find(uintptr_t movieClip, int beforeFrame)
    {
        auto timeline = *(uintptr_t*)(movieClip + TIMELINE_OFFSET);
        auto frames = *(uintptr_t*)(timeline + TIMELINE_FRAMES_BEGIN_OFFSET);
        auto current = *(int*)(movieClip + CURRENT_FRAME_OFFSET);
        auto stillStart = -1;
        auto isInCurrentHold = true;

        for (auto frame = current + 1; frame < beforeFrame; frame++)
        {
            auto isStill = *(uint32_t*)(frames + frame * FRAME_SIZE + FRAME_COMMAND_COUNT_OFFSET) == 0;
            isInCurrentHold = isInCurrentHold && isStill;
            if (isInCurrentHold) continue;

            if (!isStill) stillStart = -1;
            else if (stillStart < 0) stillStart = frame;

            if (stillStart >= 0 && frame - stillStart + 1 >= HOLD_FRAMES_MIN) return stillStart;
        }

        return -1;
    }

    // Plays forward to a frame through the clip's own advance, so every skipped frame script still runs.
    void skip_to(uintptr_t movieClip, int frame)
    {
        auto current = *(int*)(movieClip + CURRENT_FRAME_OFFSET);
        if (current >= frame) return;

        auto accumulator = *(double*)(movieClip + ACCUMULATOR_OFFSET);
        auto speed = *(float*)(movieClip + SPEED_OFFSET);
        auto advance = (*(Advance**)movieClip)[ADVANCE_SLOT];
        advance(movieClip, (frame - current - accumulator) / speed);
    }
}
