#pragma once

#include <string>

// Selecting cats in the house. Dragging a box over cats selects them, and Ctrl with a click adds or removes one.
// Selected cats breathe white. Picking up a selected cat picks up the whole selection as a bundle around the cursor.
// Dropped on the adventure box, the first cats of the selection fill it and the rest fall beside it.
// Dropped on the pipe, the cats are stuffed into it together, each playing its part of an animation made for that many
// cats, and all go to the NPC picked on the map. The cats that NPC does not want come back out.
class CatSelect
{
public:
    void load(const std::wstring& directory);
};

extern CatSelect catSelect;
