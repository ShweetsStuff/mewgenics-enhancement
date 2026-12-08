#pragma once

// Owns the one hook on an event's per-tick update and hands it to the event features.
class WorldEvent
{
public:
    void load();
};

extern WorldEvent worldEvent;
