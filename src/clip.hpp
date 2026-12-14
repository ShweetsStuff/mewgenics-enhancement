#pragma once

#include <cstdint>

// Helpers for the engine's SWF MovieClips (glaiel::swf::MovieClip).
namespace clip
{
    void load();
    void go_to(uintptr_t movieClip, int frame);
    void play(uintptr_t movieClip, const char* label);
    uintptr_t from_renderer(uintptr_t renderer);
    int handoff_frame_find(uintptr_t movieClip);
    int script_frame_next_find(uintptr_t movieClip);
    int segment_end_find(uintptr_t movieClip);
    bool is_playing(uintptr_t movieClip);
    bool is_movie_clip(uintptr_t displayObject);
    int hold_frame_find(uintptr_t movieClip, int beforeFrame);
    int frame_count_get(uintptr_t movieClip);
    void skip_to(uintptr_t movieClip, int frame);
}
