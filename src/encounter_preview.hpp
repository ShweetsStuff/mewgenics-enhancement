#pragma once

#include <cstdint>

// A battle node's preview click fades into a frozen look at that fight. The game's own battle setup builds it in a side
// scene from the level the node would load, while the map waits paused and hidden underneath with its music playing.
// Nothing acts in it. A Return button or another right click fades back, and the director state it touched is restored.
class EncounterPreview
{
public:
    void load();
    bool open(uintptr_t mapScreen, uintptr_t node);
    void update(uintptr_t app);
    bool is_frozen(uintptr_t component);
};

extern EncounterPreview encounterPreview;
