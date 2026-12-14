#pragma once

// Editing placed furniture in the house. A piece is clicked only on its own grid cells, not anywhere near it. A right click on a piece stores it in the furniture menu with everything
// stacked on it. Dragging a box over pieces selects them, to move or store as one.
// Selected pieces wear a breathing white outline and tint.
// The Auto Furnish button on the furniture menu then asks for a room, empties it and packs it with stored furniture.
// Five stat buttons beside it each set a stat to favour high, to keep low, or to leave alone.
class FurnitureEdit
{
public:
    void load();
};

extern FurnitureEdit furnitureEdit;
