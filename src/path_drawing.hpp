#pragma once

// With Move selected, sweeping the cursor from your cat (or a tile beside it) tile by tile draws the path it will walk.
// Pointing beyond the drawn end lets the game's pathfinding finish the route from there, re-entering a drawn tile cuts
// the path back to it, and pointing straight at a tile without drawing keeps the game's own path. With visible traps
// on, the cat's own pathing also knows the enemy traps it can now see.
class PathDrawing
{
public:
    void load();
};

extern PathDrawing pathDrawing;
