#pragma once

// Hold the mouse during NPC scripted dialogue to fill the game's own skip banner. When full, the rest of the
// script runs through the game's built-in fast dialogue mode, stopping wherever the player must act.
class DialogueSkip
{
public:
    void load();
};

extern DialogueSkip dialogueSkip;
