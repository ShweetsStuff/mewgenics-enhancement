#pragma once

#include <cstdint>
#include <vector>

// Gives the game's cat rig the mod's own animations without changing the game's file.
// The rig is one sprite in 2d_catanis.swf with a labelled frame per animation, each holding that animation's clip.
// The mod's swf holds more clips, exported under the labels they are to be played by. Spliced, the rig's swf gains
// those clips and a labelled frame for each after the rig's last frame.
namespace rig_splice
{
    bool is_spliced(const uint8_t* rigSwf, const std::vector<uint8_t>& rolesSwf, std::vector<uint8_t>& out);
}
