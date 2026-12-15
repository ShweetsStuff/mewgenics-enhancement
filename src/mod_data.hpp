#pragma once

#include <string>

// The mod's data files have settings too. The game reads every loose mod file through one file constructor, so a file
// of a feature that is turned off is reported missing there and the game keeps its own data.
class ModData
{
public:
    void load(const std::wstring& directory);
};

extern ModData modData;
