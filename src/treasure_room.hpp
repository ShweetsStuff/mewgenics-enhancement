#pragma once

// The loot node's chest scene: an early click opens the chest at once with a single sound (the game queued the open
// but played the sound on every click), and a click during the opening jumps it to just before its end.
class TreasureRoom
{
public:
    void load();
};

extern TreasureRoom treasureRoom;
