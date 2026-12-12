#pragma once
// Pioneer Engine - how a building looks as it is knocked about (9.29, damage_looks.cpp).
//
// Internal to the assets module.

#include <cstdint>

#include "art_common.hpp"
#include "pioneer/assets/voxel.hpp"

namespace pioneer::art {

// What is being knocked about: a building (hollowed out, then broken) or a bridge piece (railings, the deck's
// edges; a ruin keeps its piers).
enum class Wreckage : uint8_t { Building, Bridge };

// The look of `intact` at a damage state: 1 damaged, 2 badly damaged, 3 a ruin (0: the model as it is).
// `voxelsPerTile`: the model's resolution (12 for buildings, 24 for fine ones and bridges).
VoxelModel damagedLook(const VoxelModel& intact, int state, uint32_t seed, Wreckage kind, int voxelsPerTile);

// A vehicle burnt out (9.29): paint gone to rust and soot, glass and tyres burnt away, a few holes punched through,
// sagging a voxel where it burnt hottest. For the wrecks a battle leaves and for wrecks placed as scenery.
VoxelModel wreckLook(const VoxelModel& vehicle, uint32_t seed);

}  // namespace pioneer::art
