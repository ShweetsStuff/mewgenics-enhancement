#pragma once

// Traps from enemies and neutral sources no longer fade out after landing, so every trap stays visible.
class VisibleTraps
{
public:
    void load();
};

extern VisibleTraps visibleTraps;
