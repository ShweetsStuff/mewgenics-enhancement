#pragma once

// An "Auto Equip" button on the pre-run storage and in-run backpack screens, shown while the game shows its sort buttons,
// equips the shown cat from what that screen holds, first filling only its empty slots. Items score by stats (the collar's
// level-up stats and the cat's best stats count more), shield, rarity, passives, keywords shared with the cat's abilities
// and passives, and completed sets. Pressing again steps to the next best loadout.
// Quest items, the Fancy Bow, consumables, modifiers and sticky items are never picked, and locked or sticky slots are kept.
class AutoEquip
{
public:
    void load();
};

extern AutoEquip autoEquip;
