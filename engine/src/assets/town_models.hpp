#pragma once
// Pioneer Engine - the town set (9.28): civilian buildings of every region and
// the furniture of streets, yards and farms.
//
// Buildings are at 12 voxels a tile like the other civilian buildings; their
// front (door, shop windows) is the +Y face, so a building turned to a street
// shows the street that face. Props are at 32 voxels a tile; a prop that runs
// along a line (a fence, a wall, a hedge) is one tile long along its X axis.
//
// Internal to the assets module.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "art_common.hpp"
#include "pioneer/assets/voxel.hpp"
#include "pioneer/map/map.hpp"

namespace pioneer::art {

// Sets the town colours (palette entries 100.., art_common.hpp) on a palette.
void addTownColours(VoxelPalette& p);

// A building model of the town set: its art name (the "model" in buildings.json) and its maker.
struct TownModel {
  std::string name;
  std::function<VoxelModel()> make;
};
const std::vector<TownModel>& townModels();

// A prop kind of the town set and its maker (variants 0..variants-1).
struct TownProp {
  PropKind kind;
  VoxelModel (*make)(int variant);
  int variants = 1;
  float scale = 1.0f;
};
const std::vector<TownProp>& townProps();

}  // namespace pioneer::art
