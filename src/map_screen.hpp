#pragma once

// Owns the one hook on the world map's per-tick update and hands it to the map features.
class MapScreen
{
public:
    void load();
};

extern MapScreen mapScreen;
