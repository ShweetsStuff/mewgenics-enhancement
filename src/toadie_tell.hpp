#pragma once

#include <cstdint>

// A Toadie that disguises during a battle gives itself away: its prop fidgets every few seconds and renders greyscale.
// Toadies already disguised when the battle starts look unchanged until they disguise again.
class ToadieTell
{
public:
    void load();
    void update(uintptr_t app);
};

extern ToadieTell toadieTell;
