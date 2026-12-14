#pragma once

#include <cstdint>
#include <vector>

// The house's furniture menu grows like the inventory grid. It starts at the game's 3 columns and, when the owned
// furniture no longer fits one page, adds columns and shrinks the icons until it does. Past the widest grid it pages.
// Its sort buttons gain tooltips naming what they sort by and in which order, and the stat button also sorts lowest first.
// With auto furnish on, the grid leaves a strip at the board's foot for its buttons.
class FurnitureGrid
{
public:
    void load();
    void items_store(uintptr_t ui, std::vector<uintptr_t>& items);
    uintptr_t drop_find();
    uintptr_t layout_find();

private:
    uintptr_t dropInsert = 0;
    uintptr_t layout = 0;
};

extern FurnitureGrid furnitureGrid;
