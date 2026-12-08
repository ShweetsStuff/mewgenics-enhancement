#pragma once

#include <cstdint>

// One click skips one thing. Sequence hooks offer themselves each tick with is_skipped(id). A click latches
// onto whatever was offered most recently, and only that id reports true until it stops being offered.
// Jump-style skips call is_skip_fresh() so they act once per click.
class FastForward
{
public:
    bool is_skipped(uintptr_t id);
    bool is_skip_fresh();
    void speed_up();
    void suppress();
    void update(uintptr_t app);

private:
    double gameScale = 1.0;
    double writtenScale = 1.0;
    uintptr_t offeredId = 0;
    uintptr_t skippedId = 0;
    int graceFrames = 0;
    bool isSkipFresh = false;
    bool isSkippedOffered = false;
    bool isSpeedRequested = false;
    bool isSuppressed = false;
};

extern FastForward fastForward;
