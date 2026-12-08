#include "fast_forward.hpp"
#include "image.hpp"
#include "input.hpp"

#include <windows.h>

FastForward fastForward;

constexpr double FAST_FORWARD_SPEED = 4.0;
constexpr int GRACE_FRAMES = 8;
constexpr uintptr_t APP_TIMESCALE_OFFSET = 0xdc0;
bool FastForward::is_skipped(uintptr_t id)
{
    offeredId = id;
    if (id != skippedId) return false;

    isSkippedOffered = true;
    return true;
}

bool FastForward::is_skip_fresh()
{
    auto isFresh = isSkipFresh;
    isSkipFresh = false;
    return isFresh;
}

// Called while something with the game's own hold-to-skip plays, so clicks there never trigger a mod skip.
void FastForward::suppress()
{
    isSuppressed = true;
}

void FastForward::speed_up()
{
    isSpeedRequested = true;
}

// Latches clicks onto the offered sequence, then multiplies whatever timescale the game set this frame.
// The grace covers frames without ticks, so a skip does not drop mid-sequence.
void FastForward::update(uintptr_t app)
{
    auto scale = (double*)(app + APP_TIMESCALE_OFFSET);
    if (*scale != writtenScale) gameScale = *scale;

    if (input::is_button_pressed(MouseButton::LEFT) && offeredId && !isSuppressed)
    {
        skippedId = offeredId;
        isSkippedOffered = true;
        isSkipFresh = true;
    }

    if (isSkippedOffered) graceFrames = GRACE_FRAMES;
    else if (graceFrames > 0 && --graceFrames == 0) skippedId = 0;

    writtenScale = isSpeedRequested ? gameScale * FAST_FORWARD_SPEED : gameScale;
    *scale = writtenScale;

    offeredId = 0;
    isSkippedOffered = false;
    isSpeedRequested = false;
    isSuppressed = false;
}
