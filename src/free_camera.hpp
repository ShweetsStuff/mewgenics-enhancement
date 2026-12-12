#pragma once

#include <cstdint>

// World map: the mouse wheel zooms out through three levels (the game's own, halfway, whole map), and dragging pans.
// The map pan stays inside the map, glides back when the cats set off or a node is entered, and the zoom persists.
// House: the wheel steps through a few zoom levels, eased and centred on the cursor, and middle drag pans.
// A room filling at least half of the zoomed view counts as focused, as the game's own room zoom would make it.
// Both stay inside the house and sit on top of the game's own camera.
class FreeCamera
{
public:
    void load();
    void map_update_before(uintptr_t mapScreen);
    void map_update_after(uintptr_t mapScreen);
};

extern FreeCamera freeCamera;
