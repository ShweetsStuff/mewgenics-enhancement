#pragma once

// Runs mod code once per game frame, from the game's event pump, before frame time becomes ticks.
class Frame
{
public:
    void load();
};

extern Frame frame;
