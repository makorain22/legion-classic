// Pioneer Engine - bridges of more designs and heights (9.29): a steel girder bridge on concrete piers, a pontoon
// bridge on boats, a Bailey bridge (panel trusses on timber cribs), and high viaducts of stone and of steel. Each is
// made from the stone span of the same joins (world_models.cpp, makeBridgeSpan), so the pieces of every design meet
// their neighbours the same way: the deck where the stone one has its deck, piers where it has piers.
//
// Internal to the assets module. Pieces at 24 voxels a tile; the deck's top at kBridgeDeckZ (+ `raise` for the high
// ones, whose piers run that much further down).
#include "expansion_models.hpp"

#include <algorithm>

namespace pioneer::art {

VoxelModel makeBridgeDesign(int mask, int design, int axis) {
  const int TOP = kBridgeDeckZ;
  const VoxelModel stone = makeBridgeSpan(mask, false, axis);
  const int X = stone.sizeX(), Y = stone.sizeY(), Z = stone.sizeZ();
  // Which way the piece runs (as makeBridgeSpan reads it), and its pier: under the middle, three voxels either way.
  const bool alongX = axis == 0 || (axis < 0 && (mask & 5) != 0) || (axis < 0 && mask == 0);
  auto pierZone = [&](int x, int y) { return std::abs((alongX ? x : y) - X / 2) <= 2; };
  if (design == 5 || design == 6) {
    // A viaduct: the stone (or steel) piece lifted kBridgeRaise voxels, its piers carried down to the foot.
    const VoxelModel low = design == 5 ? stone : makeBridgeDesign(mask, 2, axis);
    VoxelModel m(X, Y, Z + kBridgeRaise);
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        for (int z = 0; z < Z; ++z)
          if (const uint8_t c = low.get(x, y, z)) m.set(x, y, z + kBridgeRaise, c);
        // Only the piers run down to the foot: elsewhere the arch (or the girders) stands that much higher.
        if (const uint8_t foot = low.get(x, y, 0); foot && pierZone(x, y))
          for (int z = 0; z < kBridgeRaise; ++z) m.set(x, y, z, (z % 4 == 3 && design == 5) ? ROCK : foot);
      }
    return m;
  }
  VoxelModel m(X, Y, Z + 8);
  // What stands to the foot in the stone piece is a pier; the deck is its top layers.
  auto pier = [&](int x, int y) { return pierZone(x, y) && stone.get(x, y, 0) != 0; };
  auto deckAt = [&](int x, int y) { return stone.get(x, y, TOP - 1) != 0; };
  // An edge of the deck: beside open air inside the piece (where it runs on into the next piece, it is no edge).
  auto deckEdge = [&](int x, int y) {
    auto open = [&](int a, int b) { return a >= 0 && b >= 0 && a < X && b < Y && !deckAt(a, b); };
    return deckAt(x, y) && (open(x + 1, y) || open(x - 1, y) || open(x, y + 1) || open(x, y - 1));
  };
  for (int y = 0; y < Y; ++y)
    for (int x = 0; x < X; ++x) {
      if (!deckAt(x, y)) continue;
      const bool edge = deckEdge(x, y);
      switch (design) {
        case 2: {  // steel girders: a concrete deck on two deep plate girders, concrete piers, a steel railing
          m.set(x, y, TOP - 1, ((x * 3 + y) % 7) ? CONCRETE : CONCRETE_DARK);
          m.set(x, y, TOP - 2, GIRDER_D);
          if (edge) {
            for (int z = TOP - 7; z < TOP - 1; ++z) m.set(x, y, z, z == TOP - 7 ? GIRDER_D : GIRDER);
            m.set(x, y, TOP, GIRDER);
            if ((x + y) % 3 == 0) m.set(x, y, TOP + 1, GIRDER_D);
            m.set(x, y, TOP + 2, GIRDER);
          }
          if (pier(x, y))
            for (int z = 0; z < TOP - 7; ++z) m.set(x, y, z, z % 5 == 4 ? CONCRETE_DARK : CONCRETE);
          break;
        }
        case 3: {  // pontoons: planks on boats moored side by side, rope rails on stakes
          m.set(x, y, TOP - 1, ((x + y) / 2) % 2 ? WOOD : WOOD_DARK);
          if (edge && (x + y) % 4 == 0) {
            m.set(x, y, TOP, WOOD_DARK);
            m.set(x, y, TOP + 1, WOOD_DARK);
          }
          if (edge) m.set(x, y, TOP + 1, (x + y) % 4 == 0 ? WOOD_DARK : CANVAS_KHAKI);  // the rope
          // A boat under every third of the piece, across the way the bridge runs.
          const int along = (axis == 1) ? y : x;
          if (along % 8 >= 2 && along % 8 <= 6 && !edge)
            for (int z = TOP - 7; z < TOP - 2; ++z) m.set(x, y, z, z == TOP - 3 ? PONTOON_D : PONTOON);
          break;
        }
        case 4: {  // Bailey: a steel deck between panel trusses, on cribs of timber
          m.set(x, y, TOP - 1, (x + y) % 3 ? STEEL_DARK : STEEL);
          m.set(x, y, TOP - 2, GIRDER_D);
          if (edge) {
            const int along = (axis == 1) ? y : x;
            for (int z = TOP; z < TOP + 7; ++z) {
              const int k = along % 6;
              const bool post = k == 0, chord = z == TOP || z == TOP + 6, diag = (z - TOP) == k || (z - TOP) == 6 - k;
              if (post || chord || diag) m.set(x, y, z, chord ? GIRDER : GIRDER_D);
            }
          }
          if (pier(x, y))
            for (int z = 0; z < TOP - 2; ++z)
              if ((x + z) % 3 != 0 || (y + z) % 3 != 0) m.set(x, y, z, (z / 2) % 2 ? WOOD_DARK : LOG_D);
          break;
        }
        default: {  // (unknown: as stone)
          for (int z = 0; z < Z; ++z)
            if (const uint8_t c = stone.get(x, y, z)) m.set(x, y, z, c);
        }
      }
    }
  return m;
}

}  // namespace pioneer::art
