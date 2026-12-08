#pragma once

#include <cstdint>

// Hooks the game's skippable sequences (transitions, map walking, loot floaters) and reports them to FastForward.
class Sequences
{
public:
    void load();
    void event_update(uintptr_t event);
    void transition_cover_next();
    bool is_cover_pending();
};

extern Sequences sequences;
