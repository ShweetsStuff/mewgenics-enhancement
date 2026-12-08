#pragma once

#include <cstdint>

// On launch, goes straight into the save slot played last, past the intro, title and file select.
// Holding Shift opts out.
class AutoContinue
{
public:
    void load();
    void update(uintptr_t app);
};

extern AutoContinue autoContinue;
