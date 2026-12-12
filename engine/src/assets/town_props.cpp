// Pioneer Engine - the town set's props (9.28): the furniture of streets,
// yards, farms, churchyards and parks.
//
// One voxel = 1/32 tile (15 cm). A line prop (a fence, a wall, a hedge, a row
// of vines) is one tile long along its X axis, centred, so the generator lays
// them end to end along an edge, each turned to it.

#include "town_kit.hpp"

namespace pioneer::art {
namespace {
using namespace town;

constexpr int P = 32;  // voxels a tile

VoxelModel streetLamp(int v) {
  VoxelModel m(12, 12, 34);
  cylinder(m, 6, 6, 1.0f, 0, 2, IRON);
  m.box(5, 5, 0, 7, 7, 28, IRON);
  if (v == 0) {  // a lantern on top
    m.box(4, 4, 28, 8, 8, 32, LAMP);
    m.box(3, 3, 32, 9, 9, 33, IRON);
  } else {  // a swan neck with the lamp hanging out over the street
    m.box(5, 5, 28, 11, 7, 29, IRON);
    m.box(9, 5, 25, 11, 7, 28, LAMP);
  }
  return m;
}

VoxelModel bench(int v) {
  VoxelModel m(20, 8, 10);
  m.box(1, 2, 3, 19, 6, 4, v ? WOOD : PAINT_GREEN);
  m.box(1, 1, 4, 19, 2, 8, v ? WOOD : PAINT_GREEN);
  for (int x : {2, 17}) m.box(x, 1, 0, x + 1, 6, 4, IRON);
  return m;
}

VoxelModel fountain(int v) {
  VoxelModel m(40, 40, 30);
  for (int z = 0; z < 4; ++z) cylinder(m, 20, 20, 16.0f, z, z + 1, STONE);
  cylinder(m, 20, 20, 14.5f, 1, 4, WATER_BLUE);
  cylinder(m, 20, 20, 2.5f, 0, 14, STONE_L);
  for (int z = 14; z < 16; ++z) cylinder(m, 20, 20, 6.0f, z, z + 1, STONE);
  cylinder(m, 20, 20, 5.0f, 15, 16, WATER_BLUE);
  if (v == 1) {  // a figure on top
    m.box(19, 19, 16, 22, 22, 24, BRONZE);
    m.box(19, 19, 24, 21, 21, 27, BRONZE_D);
  } else {
    cylinder(m, 20, 20, 1.2f, 16, 22, STONE_L);
  }
  return m;
}

VoxelModel statue(int v) {
  VoxelModel m(20, 20, 50);
  m.box(4, 4, 0, 16, 16, 4, STONE_D);
  m.box(6, 6, 4, 14, 14, 22, STONE);
  m.box(5, 5, 21, 15, 15, 23, STONE_D);
  if (v == 0) {  // a figure on foot
    m.box(8, 9, 23, 12, 11, 34, BRONZE);
    m.box(7, 8, 34, 13, 12, 42, BRONZE);
    m.box(9, 9, 42, 11, 11, 46, BRONZE_D);
    m.box(13, 9, 36, 15, 11, 46, BRONZE_D);  // an arm raised
  } else if (v == 1) {  // a horseman
    m.box(6, 8, 30, 14, 12, 36, BRONZE);
    for (int x : {6, 12}) m.box(x, 8, 23, x + 2, 12, 30, BRONZE_D);
    m.box(13, 9, 34, 16, 11, 40, BRONZE);
    m.box(8, 9, 36, 11, 11, 46, BRONZE_D);
  } else {  // a war memorial: an obelisk with a cross
    for (int z = 23; z < 44; ++z) {
      const int in = (z - 23) / 7;
      m.box(7 + in, 7 + in, z, 13 - in, 13 - in, z + 1, STONE_L);
    }
    m.box(9, 9, 44, 11, 11, 49, STONE_L);
  }
  return m;
}

VoxelModel marketStall(int v) {
  VoxelModel m(40, 24, 26);
  for (int x : {2, 36})
    for (int y : {3, 19}) m.box(x, y, 0, x + 2, y + 2, 20, WOOD_DARK);
  m.box(2, 6, 8, 38, 20, 10, WOOD);  // the table
  static const uint8_t goods[4][3] = {{APPLE, LEAF_LIGHT, FLOWER_YELLOW}, {WHEAT, WHEAT_D, TERRACOTTA},
                                      {FLOWER_RED, FLOWER_WHITE, FLOWER_PURPLE}, {CANVAS, AWNING_BLUE, CANVAS_DARK}};
  for (int x = 4; x < 36; x += 4)
    for (int y = 8; y < 18; y += 4) m.box(x, y, 10, x + 3, y + 3, 12, goods[v % 4][(x + y) / 4 % 3]);
  const uint8_t a = v % 2 ? AWNING_RED : AWNING_GREEN;
  for (int x = 0; x < 40; ++x)
    for (int y = 0; y < 24; ++y) m.set(x, y, 20 + (y < 12 ? y / 4 : (23 - y) / 4), (x / 4) % 2 ? a : AWNING_WHITE);
  return m;
}

VoxelModel signpost(int v) {
  VoxelModel m(24, 24, 30);
  m.box(11, 11, 0, 13, 13, 26, WOOD);
  m.box(12, 4, 22, 13, 20, 25, AWNING_WHITE);  // the arms
  if (v != 1) m.box(4, 11, 18, 20, 12, 21, AWNING_WHITE);
  for (int y = 6; y < 18; y += 2) m.set(12, y, 23, MARK_BLACK);
  m.box(10, 10, 26, 14, 14, 27, WOOD_DARK);
  return m;
}

VoxelModel telegraphPole(int) {
  VoxelModel m(16, 8, 64);
  m.box(7, 3, 0, 9, 5, 62, DEAD_WOOD);
  m.box(1, 3, 54, 15, 5, 55, WOOD);
  m.box(3, 3, 48, 13, 5, 49, WOOD);
  for (int x : {2, 6, 10, 14}) m.box(x, 3, 55, x + 1, 5, 57, CHALK);
  return m;
}

VoxelModel postBox(int v) {
  VoxelModel m(10, 10, 18);
  if (v == 0) {  // a pillar box
    cylinder(m, 5, 5, 3.4f, 0, 14, AWNING_RED);
    cylinder(m, 5, 5, 3.8f, 14, 16, AWNING_RED);
    m.box(3, 8, 10, 7, 9, 11, MARK_BLACK);
  } else {  // a box on a post
    m.box(4, 4, 0, 6, 6, 10, IRON);
    m.box(2, 3, 10, 8, 7, 16, AWNING_YELLOW);
  }
  return m;
}

VoxelModel adColumn(int) {
  VoxelModel m(14, 14, 40);
  for (int z = 0; z < 32; ++z) cylinder(m, 7, 7, 5.0f, z, z + 1, (z / 5 + z % 3) % 4 == 0 ? AWNING_RED : (z / 4) % 3 ? PL_CREAM : AWNING_BLUE);
  cylinder(m, 7, 7, 6.0f, 32, 34, SHUTTER_GREEN);
  cone(m, 7, 7, 5.0f, 34, 5, SHUTTER_GREEN, SHUTTER_GREEN);
  return m;
}

VoxelModel kiosk(int) {
  VoxelModel m(24, 24, 34);
  for (int z = 0; z < 20; ++z) cylinder(m, 12, 12, 8.0f, z, z + 1, z > 8 && z < 16 ? GLASS_SHOP : SHUTTER_GREEN);
  for (int z = 0; z < 8; ++z) cylinder(m, 12, 12, 10.0f - z * 1.2f, 20 + z, 21 + z, z % 2 ? SHUTTER_GREEN : IRON);
  return m;
}

VoxelModel flowerBed(int v) {
  VoxelModel m(28, 16, 6);
  m.box(1, 1, 0, 27, 15, 2, STONE);
  m.box(2, 2, 1, 26, 14, 3, SOIL);
  static const uint8_t c[4] = {FLOWER_RED, FLOWER_YELLOW, FLOWER_WHITE, FLOWER_PURPLE};
  for (int y = 3; y < 13; y += 2)
    for (int x = 3; x < 25; x += 2) m.box(x, y, 3, x + 1, y + 1, 4 + (x + y) % 2, (x + y) % 3 == 0 ? LEAF : c[(v + x / 6) % 4]);
  return m;
}

VoxelModel handPump(int) {
  VoxelModel m(12, 12, 20);
  m.box(4, 4, 0, 8, 8, 14, IRON);
  m.box(5, 8, 10, 7, 11, 11, IRON);  // the spout
  m.box(5, 1, 14, 7, 5, 15, IRON);   // the handle
  m.box(2, 8, 0, 10, 12, 2, STONE);  // the trough stone
  return m;
}

VoxelModel barrels(int v) {
  VoxelModel m(20, 20, 14);
  const int n = 2 + v % 3;
  for (int i = 0; i < n; ++i) {
    const int cx = 5 + (i % 2) * 8, cy = 5 + (i / 2) * 8;
    for (int z = 0; z < 10; ++z) cylinder(m, cx, cy, z == 0 || z == 9 ? 3.0f : 3.5f, z, z + 1, z % 4 == 2 ? IRON : WOOD_DARK);
  }
  return m;
}

VoxelModel sacks(int v) {
  VoxelModel m(20, 16, 10);
  for (int i = 0; i < 4 + v; ++i) {
    const int x = 3 + (i % 3) * 5, y = 3 + (i / 3) * 6, z = i >= 3 ? 3 : 0;
    m.ellipsoid(x + 2, y + 2, z + 2, 2.6f, 2.2f, 2.0f, i % 2 ? CANVAS : CANVAS_DARK);
  }
  return m;
}

VoxelModel handCart(int v) {
  VoxelModel m(28, 16, 14);
  m.box(4, 3, 5, 22, 13, 6, WOOD);
  m.box(4, 3, 6, 22, 4, 9, WOOD_DARK);
  m.box(4, 12, 6, 22, 13, 9, WOOD_DARK);
  for (int a = 0; a < 16; ++a) {
    const float t = a * kTwoPi / 16;
    for (int y : {2, 13}) m.set(13 + static_cast<int>(std::cos(t) * 4), y, 5 + static_cast<int>(std::sin(t) * 4), WOOD_DARK);
  }
  m.box(22, 5, 6, 28, 6, 7, WOOD), m.box(22, 10, 6, 28, 11, 7, WOOD);  // the handles
  if (v) m.box(6, 5, 6, 20, 11, 9, v == 1 ? WHEAT : APPLE);
  return m;
}

VoxelModel bicycle(int v) {
  VoxelModel m(14, 4, 9);
  for (int a = 0; a < 12; ++a) {
    const float t = a * kTwoPi / 12;
    for (int cx : {3, 11}) m.set(cx + static_cast<int>(std::cos(t) * 2.5f), 2, 3 + static_cast<int>(std::sin(t) * 2.5f), RUBBER);
  }
  m.box(3, 2, 3, 12, 3, 4, v ? PAINT_BLUE : IRON);
  m.box(6, 2, 3, 7, 3, 7, v ? PAINT_BLUE : IRON);
  m.box(10, 2, 4, 11, 3, 8, IRON);
  m.box(9, 1, 8, 12, 4, 9, IRON);
  m.box(5, 2, 7, 8, 3, 8, LEATHER);
  return m;
}

VoxelModel cafeTable(int v) {
  VoxelModel m(16, 16, 10);
  m.box(7, 7, 0, 9, 9, 6, IRON);
  cylinder(m, 8, 8, 3.5f, 6, 7, v ? AWNING_WHITE : WOOD);
  for (int x : {2, 13}) m.box(x, 7, 0, x + 2, 9, 4, IRON), m.box(x, 7, 4, x + 2, 9, 5, WOOD);
  return m;
}

VoxelModel parasol(int v) {
  VoxelModel m(28, 28, 24);
  m.box(13, 13, 0, 15, 15, 20, WOOD);
  for (int z = 0; z < 4; ++z) cylinder(m, 14, 14, 12.0f - z * 3, 18 + z, 19 + z, (z % 2) ? (v ? AWNING_RED : AWNING_GREEN) : AWNING_WHITE);
  cylinder(m, 14, 14, 4.0f, 6, 7, WOOD);
  return m;
}

VoxelModel laundryLine(int v) {
  VoxelModel m(P, 6, 16);
  for (int x : {1, P - 2}) m.box(x, 2, 0, x + 1, 4, 15, WOOD);
  m.box(1, 3, 14, P - 1, 4, 15, CHALK);
  static const uint8_t c[5] = {FLOWER_WHITE, AWNING_BLUE, CANVAS, FLOWER_RED, PL_CREAM};
  for (int i = 0, x = 4; x < P - 6; ++i, x += 6) m.box(x, 3, 8 + i % 2, x + 4, 4, 14, c[(i + v) % 5]);
  return m;
}

VoxelModel beehive(int) {
  VoxelModel m(10, 10, 14);
  m.box(2, 2, 0, 8, 8, 2, WOOD_DARK);
  for (int z = 2; z < 11; ++z) m.box(2, 2, z, 8, 8, z + 1, z % 3 == 0 ? WOOD : AWNING_WHITE);
  m.box(1, 1, 11, 9, 9, 12, TIN_D);
  return m;
}

VoxelModel kennel(int) {
  VoxelModel m(14, 12, 12);
  m.box(2, 2, 0, 12, 10, 6, WOOD);
  m.box(6, 9, 1, 9, 10, 5, 0);
  for (int i = 0; i < 5; ++i) m.box(1, 1 + i, 6 + i, 13, 11 - i, 7 + i, TILE_ROOF);
  return m;
}

VoxelModel wheelbarrow(int v) {
  VoxelModel m(18, 10, 8);
  m.box(4, 2, 3, 14, 8, 6, v ? IRON_L : WOOD);
  m.box(5, 3, 4, 13, 7, 6, v ? SOIL : WHEAT);
  cylY(m, 3, 3, 2.2f, 4, 6, RUBBER);
  m.box(14, 2, 4, 18, 3, 5, WOOD), m.box(14, 7, 4, 18, 8, 5, WOOD);
  return m;
}

VoxelModel chickenCoop(int) {
  VoxelModel m(24, 20, 16);
  m.box(4, 4, 3, 20, 14, 10, WOOD);
  for (int x : {4, 19})
    for (int y : {4, 13}) m.box(x, y, 0, x + 1, y + 1, 3, WOOD_DARK);
  for (int i = 0; i < 6; ++i) m.box(3, 3 + i, 10 + i, 21, 15 - i, 11 + i, TIN_D);
  m.box(4, 14, 0, 20, 19, 6, IRON_L);  // the wire run
  m.box(5, 15, 0, 19, 18, 5, 0);
  return m;
}

VoxelModel outhouse(int) {
  VoxelModel m(12, 12, 22);
  m.box(2, 2, 0, 10, 10, 16, WOOD);
  for (int x = 2; x < 10; x += 2) m.box(x, 2, 0, x + 1, 10, 16, WOOD_DARK);
  m.box(4, 9, 1, 8, 10, 14, WOOD_DARK);
  m.box(5, 9, 11, 7, 10, 13, 0);  // the heart in the door
  m.box(1, 1, 16, 11, 11, 18, TIN_D);
  return m;
}

// A farm tractor of the 1930s: big iron rear wheels, a small front axle.
VoxelModel tractor(int v) {
  VoxelModel m(28, 18, 18);
  const uint8_t paint = v == 0 ? PAINT_RED : v == 1 ? PAINT_GREEN : PAINT_BLUE;
  m.box(8, 6, 4, 24, 12, 10, paint);  // the engine
  m.box(22, 7, 9, 23, 8, 15, IRON);   // the exhaust
  m.box(4, 6, 6, 9, 12, 12, paint);   // the seat housing
  m.box(4, 7, 12, 7, 11, 13, IRON);
  for (int y : {1, 15}) {
    for (int a = 0; a < 20; ++a) {
      const float t = a * kTwoPi / 20;
      for (float r = 1.5f; r < 6.0f; r += 1.0f) m.set(6 + static_cast<int>(std::cos(t) * r), y + (r > 4 ? 0 : 1), 6 + static_cast<int>(std::sin(t) * r), r > 4.5f ? RUBBER : paint);
      m.box(5, y, 0, 8, y + 2, 1, RUBBER);
    }
  }
  for (int y : {4, 13}) cylY(m, 22, 3, 3.0f, y, y + 1, RUBBER);
  return m;
}

VoxelModel plough(int v) {
  VoxelModel m(28, 12, 10);
  m.box(2, 5, 4, 26, 7, 5, IRON);  // the beam
  for (int i = 0; i < 2 + v; ++i) m.box(6 + i * 7, 4, 0, 9 + i * 7, 8, 4, IRON_L);  // the shares
  cylY(m, 24, 3, 2.5f, 1, 2, IRON);
  cylY(m, 24, 3, 2.5f, 10, 11, IRON);
  m.box(1, 5, 5, 3, 7, 9, WOOD);
  return m;
}

VoxelModel harrow(int) {
  VoxelModel m(28, 22, 6);
  for (int x = 2; x < 26; x += 4) m.box(x, 2, 2, x + 1, 20, 3, IRON);
  for (int y = 2; y < 20; y += 6) m.box(2, y, 2, 26, y + 1, 3, IRON);
  for (int x = 2; x < 26; x += 4)
    for (int y = 3; y < 20; y += 3) m.box(x, y, 0, x + 1, y + 1, 2, IRON_L);
  return m;
}

VoxelModel hayWagon(int v) {
  VoxelModel m(44, 22, 26);
  m.box(6, 3, 6, 38, 19, 7, WOOD);
  for (int x = 6; x < 38; x += 3) m.box(x, 3, 7, x + 1, 4, 12, WOOD_DARK), m.box(x, 18, 7, x + 1, 19, 12, WOOD_DARK);
  for (int cx : {10, 32})
    for (int y : {2, 19})
      for (int a = 0; a < 16; ++a) {
        const float t = a * kTwoPi / 16;
        for (float r = 0; r < 5.0f; r += 1.0f)
          if (r > 3.8f || a % 4 == 0) m.set(cx + static_cast<int>(std::cos(t) * r), y, 5 + static_cast<int>(std::sin(t) * r), WOOD_DARK);
      }
  m.box(38, 10, 6, 44, 12, 7, WOOD);  // the shaft
  if (v != 1) m.ellipsoid(22, 11, 13, 16, 9, 8, WHEAT);
  speckle(m, WHEAT, WHEAT_D, THATCH, 41 + v, 25, 5);
  return m;
}

VoxelModel thresher(int) {
  VoxelModel m(40, 18, 22);
  m.box(4, 3, 4, 36, 15, 16, PAINT_YELLOW);
  m.box(4, 3, 4, 36, 15, 5, WOOD_DARK);
  m.box(30, 5, 16, 36, 13, 20, PAINT_YELLOW);
  m.box(0, 7, 12, 6, 11, 14, IRON);  // the chute
  for (int cx : {8, 30}) cylY(m, cx, 3, 3.0f, 1, 3, IRON), cylY(m, cx, 3, 3.0f, 15, 17, IRON);
  cylY(m, 20, 11, 4.0f, 0, 2, IRON_L);  // the belt wheel
  return m;
}

VoxelModel hayBales(int v) {
  VoxelModel m(28, 20, 16);
  const int layers = 1 + v;
  for (int z = 0; z < layers; ++z)
    for (int i = 0; i < 4 - z; ++i) m.box(2 + i * 6 + z * 3, 4, z * 5, 8 + i * 6 + z * 3, 16, z * 5 + 5, (i + z) % 2 ? WHEAT : WHEAT_D);
  speckle(m, WHEAT, WHEAT_D, THATCH, 51 + v, 20, 8);
  return m;
}

VoxelModel milkChurns(int v) {
  VoxelModel m(18, 10, 10);
  for (int i = 0; i < 2 + v; ++i) {
    const int cx = 3 + i * 5;
    cylinder(m, cx, 5, 2.0f, 0, 6, IRON_L);
    cylinder(m, cx, 5, 1.2f, 6, 8, IRON_L);
    cylinder(m, cx, 5, 1.6f, 8, 9, IRON);
  }
  return m;
}

VoxelModel trough(int v) {
  VoxelModel m(28, 10, 8);
  m.box(1, 1, 0, 27, 9, 6, v ? STONE : WOOD);
  m.box(2, 2, 1, 26, 8, 6, WATER_BLUE);
  m.box(2, 2, 5, 26, 8, 6, 0);
  return m;
}

VoxelModel scarecrow(int v) {
  VoxelModel m(16, 8, 30);
  m.box(7, 3, 0, 8, 4, 26, WOOD);
  m.box(1, 3, 18, 15, 4, 19, WOOD);
  m.box(5, 2, 12, 10, 6, 22, v ? CANVAS : SHUTTER_BROWN);
  m.box(1, 2, 17, 15, 5, 20, v ? CANVAS : SHUTTER_BROWN);
  m.ellipsoid(7.5f, 4, 24, 2.2f, 2.2f, 2.2f, WHEAT);
  m.box(4, 1, 26, 11, 7, 27, THATCH_D);
  m.box(5, 2, 27, 10, 6, 29, THATCH_D);
  return m;
}

// Line props: one tile long along X, a little in from the ends so they meet.
VoxelModel fieldGate(int v) {
  VoxelModel m(P, 6, 14);
  for (int x : {0, P - 2}) m.box(x, 2, 0, x + 2, 4, 13, WOOD_DARK);
  for (int z : {3, 6, 9, 12}) m.box(2, 3, z, P - 2, 4, z + 1, v ? IRON : WOOD);
  for (int i = 0; i < 10; ++i) m.set(2 + i * 3, 3, 3 + i, v ? IRON : WOOD);  // the brace
  return m;
}

VoxelModel woodFence(int v) {
  VoxelModel m(P, 4, 12);
  for (int x = 0; x < P; x += 8) m.box(x, 1, 0, x + 1, 3, 10 + (x / 8) % 2, DEAD_WOOD);
  for (int z : {3, 7}) m.box(0, 2, z, P, 3, z + 1, v == 2 ? DEAD_WOOD : WOOD);
  if (v == 1) m.box(12, 2, 7, 20, 3, 8, 0);  // a broken rail
  return m;
}

VoxelModel stoneWall(int v) {
  VoxelModel m(P, 6, 9);
  for (int x = 0; x < P; ++x) {
    const int top = 5 + static_cast<int>(hh(x * 7 + v, 3) % 3);
    for (int z = 0; z < top; ++z)
      for (int y = 1; y < 5; ++y) m.set(x, y, z, (hh(x * 31 + y * 7 + z, v) % 4) == 0 ? STONE_D : (hh(x + y + z * 5, v) % 5 == 0 ? STONE_L : STONE));
  }
  if (v == 2) speckle(m, STONE, STONE, LEAF_DARK, 61, 0, 12);  // mossy
  return m;
}

VoxelModel hedge(int v) {
  VoxelModel m(P, 10, 16);
  for (int x = 0; x < P; ++x) {
    const float h = 10.0f + std::sin(x * 0.6f + v) * 1.5f + (hh(x, v) % 3);
    for (int y = 1; y < 9; ++y)
      for (int z = 0; z < h; ++z) {
        const float edge = std::abs(y - 4.5f) / 4.0f + (z > h - 3 ? (z - (h - 3)) / 3.0f : 0);
        if (edge > 1.0f) continue;
        m.set(x, y, z, (hh(x * 13 + y * 7 + z, v) % 4) == 0 ? LEAF_DARK : (hh(x + y + z, v + 9) % 7 == 0 ? LEAF_LIGHT : BUSH));
      }
  }
  if (v == 3) for (int x = 6; x < P; x += 11) m.box(x, 4, 0, x + 1, 5, 6, TRUNK);
  return m;
}

VoxelModel picketFence(int v) {
  VoxelModel m(P, 4, 9);
  for (int x = 0; x < P; x += 3) m.box(x, 1, 0, x + 1, 3, 8, v ? WHITEWASH : PAINT_GREEN);
  m.box(0, 2, 2, P, 3, 3, v ? WHITEWASH : PAINT_GREEN);
  m.box(0, 2, 6, P, 3, 7, v ? WHITEWASH : PAINT_GREEN);
  return m;
}

VoxelModel railing(int v) {
  VoxelModel m(P, 6, 12);
  m.box(0, 1, 0, P, 5, 3, STONE);  // the low wall it stands on
  for (int x = 0; x < P; x += 2) m.box(x, 2, 3, x + 1, 4, 11, IRON);
  m.box(0, 2, 10, P, 4, 11, IRON);
  if (v) for (int x = 0; x < P; x += 8) m.box(x, 1, 0, x + 2, 5, 12, STONE_L);  // stone piers
  return m;
}

// 9.28b: the post at a fence's free end or a gate: wood (0), green or white picket (1, 2), a stone pier (3).
VoxelModel fencePost(int v) {
  if (v == 3) {
    VoxelModel m(6, 6, 14);
    m.box(0, 0, 0, 6, 6, 12, STONE_L);
    m.box(0, 0, 12, 6, 6, 13, STONE);
    m.box(1, 1, 13, 5, 5, 14, STONE_L);
    return m;
  }
  VoxelModel m(4, 4, 12);
  const uint8_t c = v == 1 ? PAINT_GREEN : v == 2 ? WHITEWASH : DEAD_WOOD;
  m.box(1, 1, 0, 3, 3, v ? 9 : 11, c);
  if (v) m.box(1, 1, 9, 3, 3, 10, c);
  return m;
}

VoxelModel vineRow(int v) {
  VoxelModel m(P, 6, 12);
  for (int x = 0; x < P; x += 10) m.box(x, 2, 0, x + 1, 4, 11, DEAD_WOOD);
  m.box(0, 3, 10, P, 4, 11, IRON);
  for (int x = 0; x < P; ++x)
    for (int z = 3; z < 10; ++z)
      if ((hh(x * 5 + z, v) % 3) != 0) m.set(x, 2 + (hh(x, z) % 3), z, (hh(x + z, v) % 6 == 0) ? FLOWER_PURPLE : LEAF);
  return m;
}

VoxelModel gravestone(int v) {
  VoxelModel m(10, 6, 12);
  const uint8_t c = v == 3 ? GRAVE_D : GRAVE;
  if (v == 2) {  // a flat slab
    m.box(1, 0, 0, 9, 6, 2, c);
  } else {
    m.box(2, 2, 0, 8, 4, 8, c);
    m.box(3, 2, 8, 7, 4, 9, c);
  }
  return m;
}

VoxelModel graveCross(int v) {
  VoxelModel m(10, 6, 16);
  m.box(1, 1, 0, 9, 5, 2, GRAVE_D);
  m.box(4, 2, 2, 6, 4, 15, v ? IRON : GRAVE);
  m.box(2, 2, 10, 8, 4, 12, v ? IRON : GRAVE);
  return m;
}

VoxelModel tomb(int v) {
  VoxelModel m(24, 14, 22);
  m.box(1, 1, 0, 23, 13, 6, GRAVE);
  m.box(2, 2, 6, 22, 12, 8, GRAVE_D);
  if (v) {  // a little mausoleum
    m.box(4, 3, 8, 20, 11, 16, GRAVE);
    m.box(10, 10, 8, 14, 11, 14, IRON);
    for (int i = 0; i < 4; ++i) m.box(3 + i, 2, 16 + i, 21 - i, 12, 17 + i, GRAVE_D);
  }
  return m;
}

VoxelModel wayside(int v) {
  VoxelModel m(14, 14, 36);
  m.box(4, 4, 0, 10, 10, 4, STONE);
  if (v == 0) {  // a calvary
    m.box(6, 6, 4, 8, 8, 34, WOOD_DARK);
    m.box(2, 6, 24, 12, 8, 26, WOOD_DARK);
    m.box(4, 5, 26, 10, 9, 28, TIN_D);
  } else {  // a shrine with a little roof
    m.box(5, 5, 4, 9, 9, 18, STONE_L);
    m.box(6, 8, 10, 8, 9, 15, SHUTTER_BLUE);
    for (int i = 0; i < 3; ++i) m.box(4 + i, 4, 18 + i, 10 - i, 10, 19 + i, TILE_ROOF);
  }
  return m;
}

VoxelModel goalposts(int) {
  VoxelModel m(48, 12, 20);
  for (int x : {2, 44}) m.box(x, 5, 0, x + 2, 7, 18, CHALK);
  m.box(2, 5, 17, 46, 7, 19, CHALK);
  for (int x = 4; x < 44; x += 3) m.box(x, 0, 0, x + 1, 1, 16, IRON_L);  // the net behind
  m.box(4, 0, 15, 44, 5, 16, IRON_L);
  return m;
}

VoxelModel swing(int) {
  VoxelModel m(28, 14, 26);
  for (int x : {2, 25}) {
    for (int z = 0; z < 24; ++z) m.set(x, 1 + z / 4, z, WOOD), m.set(x, 12 - z / 4, z, WOOD);
  }
  m.box(2, 6, 23, 26, 8, 25, WOOD);
  for (int x : {9, 18}) {
    m.box(x, 7, 6, x + 1, 8, 23, IRON);
    m.box(x - 2, 6, 5, x + 3, 9, 6, WOOD);
  }
  return m;
}

VoxelModel flagpole(int) {
  VoxelModel m(10, 10, 64);
  m.box(3, 3, 0, 7, 7, 2, STONE);
  m.box(4, 4, 2, 6, 6, 62, CHALK);
  m.box(3, 3, 62, 7, 7, 63, SIGN_GOLD);
  return m;
}

// Trees of the town set: orchards, avenues, churchyards and the south.
VoxelModel appleTree(int v) {
  VoxelModel m(24, 24, 30);
  cylinder(m, 12, 12, 1.4f, 0, 10, TRUNK);
  m.ellipsoid(12, 12, 16, 9.0f + v, 9.0f, 7.0f, LEAF);
  speckle(m, LEAF, LEAF_DARK, LEAF_LIGHT, 71 + v, 25, 15);
  for (int i = 0; i < 18; ++i) {
    const float a = hf(v * 31 + i) * kTwoPi, r = 6.0f + hf(i, v) * 3.0f;
    m.set(12 + static_cast<int>(std::cos(a) * r), 12 + static_cast<int>(std::sin(a) * r), 12 + static_cast<int>(hf(i * 7, v) * 8), v == 2 ? FLOWER_WHITE : APPLE);
  }
  return m;
}

VoxelModel poplar(int v) {
  VoxelModel m(16, 16, 80);
  cylinder(m, 8, 8, 1.2f, 0, 14, TRUNK);
  for (int z = 10; z < 74 + v * 2; ++z) {
    const float t = static_cast<float>(z - 10) / 64.0f;
    cylinder(m, 8, 8, 4.5f * std::sin(std::min(1.0f, t) * 3.1416f * 0.95f + 0.15f), z, z + 1, POPLAR);
  }
  speckle(m, POPLAR, LEAF_DARK, LEAF, 81 + v, 25, 10);
  return m;
}

VoxelModel willow(int v) {
  VoxelModel m(32, 32, 40);
  cylinder(m, 16, 16, 2.2f, 0, 16, TRUNK);
  m.ellipsoid(16, 16, 24, 12, 12, 9, LEAF_LIGHT);
  for (int a = 0; a < 40; ++a) {  // the hanging fronds
    const float t = a * kTwoPi / 40;
    const int x = 16 + static_cast<int>(std::cos(t) * (11 + (a % 2))), y = 16 + static_cast<int>(std::sin(t) * (11 + (a % 2)));
    for (int z = 6 + static_cast<int>(hh(a, v) % 5); z < 22; ++z) m.set(x, y, z, a % 3 ? LEAF_LIGHT : LEAF);
  }
  return m;
}

VoxelModel cypress(int v) {
  VoxelModel m(12, 12, 64);
  for (int z = 0; z < 58 + v * 3; ++z) {
    const float t = static_cast<float>(z) / 60.0f;
    cylinder(m, 6, 6, z < 4 ? 1.0f : 3.8f * std::sqrt(std::max(0.0f, 1.0f - t)) + 0.4f, z, z + 1, z < 4 ? TRUNK : CYPRESS);
  }
  return m;
}

VoxelModel oliveTree(int v) {
  VoxelModel m(28, 28, 26);
  for (int z = 0; z < 9; ++z) m.box(12 + z / 3 - v, 12, z, 15 + z / 3 - v, 15, z + 1, DEAD_WOOD);  // a twisted trunk
  m.ellipsoid(14, 14, 15, 10, 9, 6, OLIVE);
  m.ellipsoid(9, 16, 13, 5, 5, 4, OLIVE);
  speckle(m, OLIVE, LEAF_DARK, DRY_GRASS, 91 + v, 22, 10);
  return m;
}

VoxelModel roseBush(int v) {
  VoxelModel m(12, 12, 10);
  m.ellipsoid(6, 6, 4, 4.5f, 4.5f, 4.0f, LEAF);
  speckle(m, LEAF, v ? FLOWER_WHITE : FLOWER_RED, LEAF_DARK, 101 + v, 22, 15);
  return m;
}

VoxelModel petrolPump(int v) {
  VoxelModel m(10, 10, 26);
  m.box(2, 2, 0, 8, 8, 18, v ? PAINT_RED : AWNING_YELLOW);
  m.box(3, 7, 10, 7, 8, 14, GLASS_SHOP);
  cylinder(m, 5, 5, 2.8f, 18, 24, GLASS_SHOP);
  cylinder(m, 5, 5, 3.0f, 24, 25, v ? PAINT_RED : AWNING_YELLOW);
  m.box(8, 4, 6, 9, 6, 16, RUBBER);
  return m;
}

VoxelModel oilDrums(int v) {
  VoxelModel m(20, 20, 12);
  for (int i = 0; i < 3 + v; ++i) {
    const int cx = 4 + (i % 3) * 6, cy = 5 + (i / 3) * 8;
    for (int z = 0; z < 9; ++z) cylinder(m, cx, cy, 2.6f, z, z + 1, z == 3 || z == 6 ? IRON : (i % 2 ? RUST : PAINT_GREEN));
  }
  return m;
}

VoxelModel heap(int v, uint8_t a, uint8_t b) {
  VoxelModel m(32, 28, 14);
  for (int y = 0; y < 28; ++y)
    for (int x = 0; x < 32; ++x) {
      const float d = std::hypot((x - 16) / 14.0f, (y - 14) / 12.0f);
      if (d > 1) continue;
      const int top = static_cast<int>((1 - d * d) * (10 + v * 2) + hf(x * 31 + y, v) * 1.5f);
      for (int z = 0; z < top; ++z) m.set(x, y, z, hh(x + y * 7 + z * 3, v) % 4 ? a : b);
    }
  return m;
}
VoxelModel coalHeap(int v) { return heap(v, SOOT, IRON); }

VoxelModel timberStack(int v) {
  VoxelModel m(40, 20, 16);
  for (int z = 0; z < 3 + v; ++z)
    for (int y = 2 + z; y < 18 - z; y += 3) cylX(m, 2, 38, y + 1, z * 3 + 1.5f, 1.4f, (y + z) % 2 ? LOG : LOG_D);
  return m;
}

VoxelModel brickStack(int v) {
  VoxelModel m(20, 20, 12);
  for (int i = 0; i < 2 + v; ++i) {
    const int x = 2 + (i % 2) * 9, y = 2 + (i / 2) * 9;
    m.box(x, y, 0, x + 8, y + 8, 1, WOOD);
    for (int z = 1; z < 9; ++z) m.box(x, y, z, x + 8, y + 8, z + 1, z % 2 ? BRICK_RED : BRICK_RED_D);
  }
  return m;
}

VoxelModel wellSweep(int) {
  VoxelModel m(40, 12, 44);
  m.box(4, 4, 0, 12, 12, 4, LOG);  // the well head
  m.box(5, 5, 1, 11, 11, 4, 0);
  m.box(28, 5, 0, 30, 7, 26, DEAD_WOOD);  // the post
  for (int i = 0; i < 34; ++i) m.set(4 + i, 6, 40 - i, DEAD_WOOD);  // the long sweep, pivoting on the post
  m.box(8, 6, 8, 9, 7, 38, IRON);  // the pole down into the well
  return m;
}

VoxelModel townSign(int v) {
  VoxelModel m(20, 6, 22);
  for (int x : {3, 15}) m.box(x, 2, 0, x + 1, 4, 18, IRON);
  m.box(1, 2, 12, 19, 3, 20, v ? AWNING_YELLOW : AWNING_WHITE);
  for (int x = 3; x < 17; x += 2) m.set(x, 2, 16, MARK_BLACK);
  m.box(1, 2, 12, 19, 3, 13, MARK_BLACK);
  return m;
}

VoxelModel bollard(int v) {
  VoxelModel m(6, 6, 9);
  cylinder(m, 3, 3, 1.6f, 0, 7, v ? STONE : IRON);
  cylinder(m, 3, 3, 1.0f, 7, 8, v ? STONE : IRON);
  return m;
}

VoxelModel haycock(int v) {
  VoxelModel m(14, 14, 14);
  for (int z = 0; z < 10 + v; ++z) cylinder(m, 7, 7, 5.5f * (1.0f - static_cast<float>(z) / (11 + v)) + 0.5f, z, z + 1, z % 3 ? WHEAT : WHEAT_D);
  return m;
}

VoxelModel vegPatch(int v) {
  VoxelModel m(P, 24, 6);
  m.box(0, 0, 0, P, 24, 1, SOIL);
  for (int y = 2; y < 22; y += 4)
    for (int x = 1; x < P - 1; x += 3) {
      const uint8_t c = (y / 4 + v) % 3 == 0 ? LEAF_LIGHT : (y / 4 + v) % 3 == 1 ? LEAF : BUSH;
      m.box(x, y, 1, x + 2, y + 2, 2 + (x + y) % 3, c);
    }
  for (int x : {0, P - 1}) m.box(x, 0, 0, x + 1, 24, 3, WOOD_DARK);
  return m;
}

VoxelModel cartLoad(int v) {  // a two-wheeled farm cart, shafts down
  VoxelModel m(36, 20, 16);
  m.box(6, 3, 6, 28, 17, 7, WOOD);
  for (int x = 6; x < 28; x += 3) m.box(x, 3, 7, x + 1, 4, 11, WOOD_DARK), m.box(x, 16, 7, x + 1, 17, 11, WOOD_DARK);
  for (int y : {2, 17})
    for (int a = 0; a < 16; ++a) {
      const float t = a * kTwoPi / 16;
      for (float r = 0; r < 6.0f; r += 1.0f)
        if (r > 4.8f || a % 4 == 0) m.set(17 + static_cast<int>(std::cos(t) * r), y, 6 + static_cast<int>(std::sin(t) * r), WOOD_DARK);
    }
  for (int i = 0; i < 9; ++i) m.set(28 + i, 6, 6 - i / 2, WOOD), m.set(28 + i, 14, 6 - i / 2, WOOD);
  if (v == 1) m.box(8, 5, 7, 26, 15, 12, SOIL_D);   // a load of manure
  if (v == 2) m.box(8, 5, 7, 26, 15, 11, LOG);      // firewood
  return m;
}

}  // namespace

const std::vector<TownProp>& townProps() {
  static const std::vector<TownProp> list = {
      {PropKind::StreetLamp, &streetLamp, 2},  {PropKind::Bench, &bench, 2},
      {PropKind::Fountain, &fountain, 2},      {PropKind::Statue, &statue, 3},
      {PropKind::MarketStall, &marketStall, 4}, {PropKind::Signpost, &signpost, 2},
      {PropKind::TelegraphPole, &telegraphPole, 1}, {PropKind::PostBox, &postBox, 2},
      {PropKind::AdColumn, &adColumn, 1},      {PropKind::Kiosk, &kiosk, 1},
      {PropKind::FlowerBed, &flowerBed, 3},    {PropKind::HandPump, &handPump, 1},
      {PropKind::Barrels, &barrels, 3},        {PropKind::Sacks, &sacks, 2},
      {PropKind::HandCart, &handCart, 3},      {PropKind::Bicycle, &bicycle, 2},
      {PropKind::CafeTable, &cafeTable, 2},    {PropKind::Parasol, &parasol, 2},
      {PropKind::LaundryLine, &laundryLine, 3}, {PropKind::Beehive, &beehive, 1},
      {PropKind::Kennel, &kennel, 1},          {PropKind::Wheelbarrow, &wheelbarrow, 2},
      {PropKind::ChickenCoop, &chickenCoop, 1}, {PropKind::Outhouse, &outhouse, 1},
      {PropKind::Tractor, &tractor, 3},        {PropKind::Plough, &plough, 2},
      {PropKind::Harrow, &harrow, 1},          {PropKind::HayWagon, &hayWagon, 2},
      {PropKind::Thresher, &thresher, 1},      {PropKind::HayBales, &hayBales, 2},
      {PropKind::MilkChurns, &milkChurns, 2},  {PropKind::Trough, &trough, 2},
      {PropKind::Scarecrow, &scarecrow, 2},    {PropKind::FieldGate, &fieldGate, 2},
      {PropKind::WoodFence, &woodFence, 3},    {PropKind::StoneWall, &stoneWall, 3},
      {PropKind::Hedge, &hedge, 4},            {PropKind::PicketFence, &picketFence, 2},
      {PropKind::Railing, &railing, 2},        {PropKind::Gravestone, &gravestone, 4},
      {PropKind::GraveCross, &graveCross, 2},  {PropKind::Tomb, &tomb, 2},
      {PropKind::Wayside, &wayside, 2},        {PropKind::Goalposts, &goalposts, 1},
      {PropKind::Swing, &swing, 1},            {PropKind::Flagpole, &flagpole, 1},
      {PropKind::AppleTree, &appleTree, 3, 1.3f}, {PropKind::Poplar, &poplar, 3, 1.4f},
      {PropKind::Willow, &willow, 2, 1.4f},    {PropKind::Cypress, &cypress, 3, 1.4f},
      {PropKind::OliveTree, &oliveTree, 3, 1.3f}, {PropKind::VineRow, &vineRow, 3},
      {PropKind::RoseBush, &roseBush, 2},      {PropKind::PetrolPump, &petrolPump, 2},
      {PropKind::OilDrums, &oilDrums, 2},      {PropKind::CoalHeap, &coalHeap, 2},
      {PropKind::TimberStack, &timberStack, 2}, {PropKind::BrickStack, &brickStack, 2},
      {PropKind::WellSweep, &wellSweep, 1},    {PropKind::TownSign, &townSign, 2},
      {PropKind::Bollard, &bollard, 2},        {PropKind::Haycock, &haycock, 2},
      {PropKind::VegPatch, &vegPatch, 3},      {PropKind::FarmCart, &cartLoad, 3},
      {PropKind::FencePost, &fencePost, 4},
  };
  return list;
}

}  // namespace pioneer::art
