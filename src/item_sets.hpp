#pragma once

// The inventory item tooltip gains a gray side tooltip per item set, titled with the selected cat's progress
// ("Medical Set (0/3)") over the set's bonus. The pieces needed come from the game's own rule, so set-bonus passives
// (the tinker's) count.
class ItemSets
{
public:
    void load();
};

extern ItemSets itemSets;
