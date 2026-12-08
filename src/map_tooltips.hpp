#pragma once

#include <cstdint>

// Gives every world map node (and the hard path banner) a title + description tooltip in the game's own style.
// Nodes not reachable yet still highlight and click: they answer with the error sound and a little shake.
class MapTooltips
{
public:
    void load();
    void update(uintptr_t mapScreen);
};

extern MapTooltips mapTooltips;
