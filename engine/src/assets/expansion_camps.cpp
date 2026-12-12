// Pioneer Engine - a prisoner camp (9.29): the long timber huts, a guard tower on stilts, the gate with its sign
// and the guardhouse beside it, the cookhouse. At 12 voxels a tile like the town set (fronts on +Y); the camp's
// fence is a barrier (wire fences, concertina wire: expansion_props.cpp).
#include "expansion_models.hpp"
#include "town_kit.hpp"

namespace pioneer::art {

namespace {
using namespace town;

// A long hut of boards on a low plinth, a felt roof, small windows down both sides, a door in each end.
VoxelModel campHut(uint8_t boards, int seed) {
  VoxelModel m(24, 48, 18);
  const W w{2, 2, 22, 46};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = boards;
  f.plinth = STONE_D;
  f.sill = WOOD_DARK;
  f.pitch = 5;
  f.winW = 2;
  f.winH = 2;
  f.door = -1;
  f.sides = 4 | 8;
  walls(m, w, f);
  for (int y = w.y0; y < w.y1; y += 3) m.box(w.x0, y, 1, w.x1, y + 1, 9, WOOD_DARK);  // board battens
  m.box(10, w.y0 - 1, 1, 14, w.y0, 7, WOOD_DARK);                                     // the back door
  gableY(m, w, 9, ROOF_DARK, SLATE_D, boards, 1, 1);
  m.box(11, 30, 15, 13, 32, 18, BRICK_DARK);  // the stove's chimney
  (void)seed;
  return m;
}

// A guard tower: four legs braced, a hut on top with a searchlight, a ladder.
VoxelModel guardTower() {
  VoxelModel m(12, 12, 46);
  for (int x : {1, 10})
    for (int y : {1, 10}) m.box(x, y, 0, x + 1, y + 1, 30, LOG_D);
  for (int z = 6; z < 30; z += 8) {
    m.box(1, 1, z, 11, 2, z + 1, LOG);
    m.box(1, 10, z, 11, 11, z + 1, LOG);
    m.box(1, 1, z, 2, 11, z + 1, LOG);
    m.box(10, 1, z, 11, 11, z + 1, LOG);
  }
  m.box(0, 0, 30, 12, 12, 31, WOOD_DARK);            // the floor
  m.box(0, 0, 31, 12, 12, 35, WOOD);                 // the breastwork
  m.box(1, 1, 31, 11, 11, 35, 0);
  for (int x : {0, 11})
    for (int y : {0, 11}) m.box(x, y, 35, x + 1, y + 1, 40, LOG_D);
  for (int i = 0; i < 4; ++i) m.box(-1 + i, -1 + i, 40 + i, 13 - i, 13 - i, 41 + i, i % 2 ? ROOF_DARK : SLATE_D);
  m.box(9, 9, 35, 11, 11, 37, STEEL_DARK);           // the searchlight
  m.box(10, 10, 36, 11, 11, 37, LAMP);
  for (int z = 1; z < 30; z += 3) m.box(5, 11, z, 7, 12, z + 1, WOOD_DARK);  // the ladder's rungs
  return m;
}

// The gate: two log towers framing the road, the gates of planks and wire, a sign across the top, a guardhouse.
VoxelModel campGate() {
  VoxelModel m(24, 24, 40);
  for (int x : {1, 18}) {
    m.box(x, 9, 0, x + 5, 15, 24, LOG);
    for (int z = 3; z < 24; z += 4) m.box(x, 9, z, x + 5, 15, z + 1, LOG_D);
    for (int i = 0; i < 3; ++i) m.box(x - 1 + i, 8 + i, 24 + i, x + 6 - i, 16 - i, 25 + i, ROOF_DARK);
  }
  m.box(6, 11, 19, 18, 13, 22, WOOD);                // the sign across the gate
  m.box(8, 13, 20, 16, 14, 21, MARK_BLACK);
  for (int x = 6; x < 18; ++x) {                     // the two leaves, planks and wire
    m.box(x, 12, 1, x + 1, 13, 2, WOOD_DARK);
    m.box(x, 12, 12, x + 1, 13, 13, WOOD_DARK);
    if (x % 2) m.box(x, 12, 2, x + 1, 13, 12, STEEL);
  }
  m.box(12, 12, 1, 13, 13, 13, WOOD_DARK);
  // The guardhouse beside the gate.
  const W w{1, 17, 9, 23};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = WOOD;
  f.plinth = STONE_D;
  f.pitch = 4;
  f.sides = 1 | 4;
  walls(m, w, f);
  gableX(m, w, 9, ROOF_DARK, SLATE_D, WOOD, 1, 1);
  return m;
}

// The cookhouse: brick, a tall chimney, a lean-to woodshed.
VoxelModel cookhouse() {
  VoxelModel m(24, 24, 30);
  const W w{2, 3, 22, 21};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = BRICK;
  f.plinth = STONE_D;
  f.pitch = 5;
  f.sides = 1 | 2;
  walls(m, w, f);
  gableX(m, w, 10, ROOF, ROOF_DARK, BRICK, 1, 1);
  m.box(17, 10, 10, 20, 13, 28, BRICK_DARK);  // the chimney
  m.box(2, 21, 0, 10, 24, 6, LOG);            // the woodshed's stack
  m.box(1, 20, 6, 11, 24, 7, ROOF_DARK);
  return m;
}
}  // namespace

void addCampModels(std::vector<TownModel>& v) {
  v.push_back({"camp_hut", [] { return campHut(WOOD, 1); }});
  v.push_back({"camp_hut_tarred", [] { return campHut(LOG_D, 2); }});
  v.push_back({"camp_tower", [] { return guardTower(); }});
  v.push_back({"camp_gate", [] { return campGate(); }});
  v.push_back({"camp_cookhouse", [] { return cookhouse(); }});
}

}  // namespace pioneer::art
