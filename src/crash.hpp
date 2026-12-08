#pragma once

#include <windows.h>

// Writes the first fatal fault (address, module offset, likely callers) to the mod log, then lets the game crash as usual.
namespace crash
{
    void load(HMODULE mod);
}
