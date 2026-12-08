#pragma once

#include "game.hpp"

#include <cstddef>
#include <cstdint>

// Director state a predicted or previewed battle touches, saved so it can be put back afterwards.
struct BattleSnapshot
{
    static constexpr int CHARGES_MAX = 64;

    int charges[CHARGES_MAX];
    int battleKind;
    int chargeCount;
    size_t recentCount;
    uint8_t rng[game::RNG_SIZE];
};

// Battle node tooltips show the enemies the node will spawn as the game's turn order portrait cards, five to a row.
// The level comes from the game's own level pick run on the node's seed, with every bit of state it touches put back.
class BattlePreview
{
public:
    void load();
    void tooltip_attach(uint8_t* info, uintptr_t mapScreen, uintptr_t node);
    void prediction_clear();
    void snapshot_save(BattleSnapshot& snapshot);
    void snapshot_restore(const BattleSnapshot& snapshot);
    int battle_kind_get(uintptr_t node);
    bool level_path_predict(uintptr_t mapScreen, uintptr_t node, MsvcString& path);
};

extern BattlePreview battlePreview;
