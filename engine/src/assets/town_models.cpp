// Pioneer Engine - the town set (9.28): civilian buildings of every region.
//
// Twelve voxels a tile; the front (+Y face) is the street side. Footprints in
// buildings.json are the model's size / 12 (tests/test_content.cpp checks
// the generator's catalogue against them).

#include "town_kit.hpp"

namespace pioneer::art {

void addTownColours(VoxelPalette& p) {
  auto two = [&](uint8_t i, Rgba c, float dark = 0.80f) {
    p.set(i, c);
    p.set(static_cast<uint8_t>(i + 1), scale(c, dark));
  };
  two(PL_CREAM, {196, 184, 156, 255});
  two(PL_OCHRE, {188, 154, 98, 255});
  two(PL_PINK, {190, 150, 136, 255});
  two(PL_BLUE, {150, 168, 178, 255});
  two(PL_GREY, {160, 158, 150, 255});
  two(PL_GREEN, {160, 172, 140, 255});
  two(WHITEWASH, {222, 218, 206, 255}, 0.86f);
  two(BRICK_YELLOW, {176, 148, 102, 255});
  two(BRICK_RED, {146, 70, 50, 255});
  p.set(STONE, {164, 156, 138, 255});
  p.set(STONE_D, {124, 118, 104, 255});
  p.set(STONE_L, {190, 182, 164, 255});
  two(SLATE, {78, 84, 92, 255});
  two(TILE_BROWN, {116, 78, 58, 255});
  two(COPPER, {96, 140, 122, 255});
  two(THATCH, {150, 128, 84, 255}, 0.78f);
  two(TIN, {104, 112, 102, 255});
  two(TIMBER_RED, {128, 60, 46, 255});
  two(LOG, {116, 92, 64, 255}, 0.76f);
  p.set(SHUTTER_GREEN, {58, 92, 62, 255});
  p.set(SHUTTER_BLUE, {60, 82, 120, 255});
  p.set(SHUTTER_RED, {130, 48, 40, 255});
  p.set(SHUTTER_BROWN, {92, 66, 46, 255});
  p.set(AWNING_RED, {164, 52, 44, 255});
  p.set(AWNING_GREEN, {54, 106, 66, 255});
  p.set(AWNING_BLUE, {58, 86, 140, 255});
  p.set(AWNING_YELLOW, {200, 168, 70, 255});
  p.set(AWNING_WHITE, {214, 208, 192, 255});
  p.set(SIGN_BOARD, {40, 62, 50, 255});
  p.set(SIGN_GOLD, {196, 160, 70, 255});
  p.set(GLASS_SHOP, {132, 156, 164, 255});
  p.set(FLOWER_RED, {184, 52, 52, 255});
  p.set(FLOWER_YELLOW, {214, 186, 64, 255});
  p.set(FLOWER_WHITE, {226, 224, 214, 255});
  p.set(FLOWER_PURPLE, {120, 74, 140, 255});
  p.set(GRASS_MOWN, {92, 128, 60, 255});
  p.set(GRASS_DARK, {60, 90, 42, 255});
  two(SOIL, {98, 74, 52, 255}, 0.72f);
  p.set(PAINT_RED, {156, 46, 36, 255});
  p.set(PAINT_GREEN, {58, 104, 56, 255});
  p.set(PAINT_BLUE, {54, 78, 128, 255});
  p.set(PAINT_YELLOW, {196, 162, 60, 255});
  p.set(IRON, {38, 38, 40, 255});
  p.set(IRON_L, {84, 86, 88, 255});
  two(GRAVE, {170, 168, 160, 255}, 0.74f);
  two(WHEAT, {196, 168, 96, 255}, 0.80f);
  p.set(APPLE, {168, 46, 40, 255});
  p.set(WATER_BLUE, {84, 116, 136, 255});
  two(BAMBOO, {160, 150, 96, 255});
  p.set(NIPA, {138, 120, 78, 255});
  p.set(TERRACOTTA, {170, 96, 64, 255});
  two(BRONZE, {104, 116, 96, 255});
  p.set(CHALK, {232, 230, 222, 255});
  p.set(POPLAR, {66, 94, 48, 255});
  p.set(OLIVE, {112, 126, 90, 255});
  p.set(CYPRESS, {40, 62, 40, 255});
}

namespace {
using namespace town;

constexpr int T = 12;  // voxels a tile

// ---------------------------------------------------------------------------
// West European town and village houses
// ---------------------------------------------------------------------------

// A narrow terraced house, one tile across and two deep, its gable to the street.
// `style`: 0 plaster, 1 brick with a stepped gable, 2 half-timbered and jettied.
VoxelModel narrowHouse(int style, uint8_t wall, uint8_t shutter, uint32_t seed) {
  VoxelModel m(T, 2 * T, 46);
  const W w{0, 2, T, 2 * T - 3};
  Face f;
  f.storeys = 3;
  f.wall = wall;
  f.plinth = style == 1 ? BRICK_DARK : STONE_D;
  f.sill = style == 1 ? STONE_L : PLASTER_DARK;
  f.shutter = shutter;
  f.flowers = style == 0 ? FLOWER_RED : 0;
  f.sides = 3;
  f.pitch = 4;
  f.door = 2;
  walls(m, w, f);
  const int top = f.storeys * f.sh;
  if (style == 1) {
    gableY(m, w, top, TILE_ROOF, TILE_ROOF_DARK, wall, 2, 0);
    stepGable(m, w, top, wall);
  } else if (style == 2) {
    timbers(m, w, f.sh, top);
    gableY(m, w, top, ROOF, ROOF_DARK, PLASTER, 2, 1);
    timbers(m, w, top, top + 10);
  } else {
    gableY(m, w, top, TILE_ROOF, TILE_ROOF_DARK, wall, 2, 1);
  }
  chimney(m, 8, 6, top + 4, top + 12);
  age(m, seed);
  return m;
}

// A narrow shop: a shop front under two storeys of rooms, an awning.
VoxelModel narrowShop(uint8_t wall, uint8_t frame, uint8_t awnA, uint8_t awnB, uint8_t sign, uint32_t seed, int extra = 0) {
  VoxelModel m(T, 2 * T, 46);
  const W w{0, 2, T, 2 * T - 4};
  Face f;
  f.storeys = 3;
  f.wall = wall;
  f.sides = 3;
  f.door = -2;
  f.shutter = extra == 2 ? SHUTTER_BROWN : 0;
  walls(m, w, f);
  shopFront(m, 0, T, w.y1 - 1, frame, sign, SIGN_GOLD, 8);
  if (awnA) awning(m, 1, T - 1, w.y1, 7, awnA, awnB, 3);
  gableY(m, w, f.storeys * f.sh, TILE_ROOF, TILE_ROOF_DARK, wall, 2, 1);
  chimney(m, 2, 6, 25, 34);
  switch (extra) {
    case 1:  // a barber's striped pole
      for (int z = 2; z < 8; ++z) m.set(1, w.y1 + 1, z, z % 2 ? MARK_RED : FLOWER_WHITE);
      break;
    case 3:  // a hanging sign on a bracket (a cobbler's boot, a baker's pretzel)
      m.box(T - 2, w.y1, 10, T - 1, w.y1 + 3, 11, IRON);
      m.box(T - 2, w.y1 + 2, 7, T - 1, w.y1 + 3, 10, SIGN_GOLD);
      break;
    case 4:  // a green cross on a bracket (the chemist)
      m.box(T - 2, w.y1, 11, T - 1, w.y1 + 2, 12, IRON);
      m.box(T - 2, w.y1 + 1, 8, T - 1, w.y1 + 2, 11, AWNING_GREEN);
      m.box(T - 2, w.y1 + 1, 9, T - 1, w.y1 + 3, 10, AWNING_GREEN);
      break;
    default: break;
  }
  age(m, seed);
  return m;
}

// A two-tile town house: three storeys.
VoxelModel townHouse(uint8_t wall, int roof, uint8_t shutter, uint8_t flowers, uint32_t seed, bool shop = false) {
  VoxelModel m(2 * T, 2 * T, 46);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 3;
  f.wall = wall;
  f.shutter = shutter;
  f.flowers = flowers;
  f.ground = shop ? STONE : 0;
  f.door = shop ? -2 : -1;
  walls(m, w, f);
  if (shop) {
    shopFront(m, w.x0 + 1, w.x1 - 1, w.y1 - 1, SIGN_BOARD, SIGN_BOARD, SIGN_GOLD, w.cx() - 1);
    awning(m, w.x0 + 1, w.x1 - 1, w.y1, 7, AWNING_GREEN, AWNING_WHITE, 3);
  }
  const int top = f.storeys * f.sh;
  switch (roof) {
    case 0: mansard(m, w, top, SLATE, SLATE_D); break;
    case 1: hip(m, w, top, SLATE, SLATE_D); dormer(m, w.cx() - 2, w.y1 - 1, top + 1, wall, SLATE_D); break;
    case 2: gableX(m, w, top, TILE_ROOF, TILE_ROOF_DARK, wall); break;
    default: gableX(m, w, top, SLATE, SLATE_D, wall, 1); dormer(m, w.x0 + 3, w.y1 - 1, top + 1, wall, SLATE_D);
             dormer(m, w.x1 - 7, w.y1 - 1, top + 1, wall, SLATE_D); break;
  }
  m.box(w.x0 - 1, w.y0 - 1, top - 1, w.x1 + 1, w.y1 + 1, top, f.plinth);  // the cornice
  chimney(m, w.x0 + 2, w.cy(), top + 4, top + 12);
  chimney(m, w.x1 - 4, w.cy(), top + 4, top + 11);
  age(m, seed);
  return m;
}

VoxelModel stoneTownHouse() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.sill = STONE_L;
  f.shutter = SHUTTER_BLUE;
  walls(m, w, f);
  speckle(m, STONE, STONE_D, STONE_L, 771, 18, 12);
  gableX(m, w, 16, SLATE, SLATE_D, STONE);
  dormer(m, w.cx() - 2, w.y1 - 1, 17, STONE, SLATE_D);
  chimney(m, w.x0 + 1, w.cy() - 1, 18, 28, STONE);
  chimney(m, w.x1 - 3, w.cy() - 1, 18, 28, STONE);
  age(m, 772);
  return m;
}

// A corner block: four storeys and a round turret with a cone on the corner.
VoxelModel cornerHouse() {
  VoxelModel m(2 * T, 2 * T, 56);
  const W w{1, 1, 2 * T - 3, 2 * T - 3};
  Face f;
  f.storeys = 4;
  f.wall = PL_CREAM;
  f.ground = STONE;
  f.flowers = FLOWER_RED;
  f.sides = 15;
  f.door = -2;
  walls(m, w, f);
  shopFront(m, w.x0 + 1, w.x1 - 6, w.y1 - 1, SIGN_BOARD, SIGN_BOARD, SIGN_GOLD);
  m.box(w.x0 - 1, w.y0 - 1, 28, w.x1 + 1, w.y1 + 1, 29, STONE_D);
  hip(m, w, 29, SLATE, SLATE_D);
  for (int z = 6; z < 34; ++z) cylinder(m, w.x1 - 1, w.y1 - 1, 3.2f, z, z + 1, (z % 7 == 4) ? WINDOW : PL_CREAM);
  cone(m, w.x1 - 1, w.y1 - 1, 4.0f, 34, 12, SLATE, SLATE_D);
  chimney(m, w.x0 + 2, w.y0 + 2, 32, 40);
  age(m, 781);
  return m;
}

// A 1930s block of flats: four storeys, balconies, a flat roof.
VoxelModel apartmentBlock() {
  VoxelModel m(3 * T, 2 * T, 46);
  const W w{1, 2, 3 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 4;
  f.wall = PL_GREY;
  f.plinth = CONCRETE_DARK;
  f.ground = BRICK;
  f.pitch = 5;
  walls(m, w, f);
  balconies(m, w.x0 + 3, w.x1 - 3, w.y1, 0, f.sh, f.storeys, 9);
  flat(m, w, 28, PL_GREY_D);
  m.box(w.cx() - 3, w.cy() - 2, 29, w.cx() + 3, w.cy() + 3, 34, BRICK_DARK);  // the stair head
  age(m, 791);
  return m;
}

// A detached suburban villa: hipped roof, a porch and a bay window.
VoxelModel suburbanVilla() {
  VoxelModel m(2 * T, 2 * T, 34);
  const W w{3, 3, 2 * T - 3, 2 * T - 6};
  Face f;
  f.storeys = 2;
  f.wall = PL_CREAM;
  f.shutter = SHUTTER_GREEN;
  walls(m, w, f);
  m.box(w.x0 + 2, w.y1, 0, w.x0 + 7, w.y1 + 2, 6, PL_CREAM);  // the bay
  m.box(w.x0 + 3, w.y1 + 1, 2, w.x0 + 6, w.y1 + 2, 5, WINDOW);
  m.box(w.x0 + 1, w.y1, 6, w.x0 + 8, w.y1 + 3, 7, SLATE_D);
  porch(m, w.cx() + 1, w.cx() + 6, w.y1, 3, 6, WOOD, SLATE_D);
  hip(m, w, 14, SLATE, SLATE_D);
  chimney(m, w.x1 - 4, w.y0 + 2, 16, 26);
  m.box(0, 2 * T - 2, 0, 2 * T, 2 * T - 1, 2, IRON);  // garden railings
  m.box(w.cx() + 2, 2 * T - 2, 0, w.cx() + 5, 2 * T - 1, 2, 0);
  age(m, 801);
  return m;
}

VoxelModel cottage(int kind) {
  VoxelModel m(2 * T, 2 * T, 28);
  const W w{3, 5, 2 * T - 3, 2 * T - 5};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = kind == 0 ? BRICK_RED : kind == 1 ? WHITEWASH : PLASTER;
  f.plinth = kind == 0 ? BRICK_RED_D : STONE_D;
  f.shutter = kind == 1 ? SHUTTER_GREEN : 0;
  walls(m, w, f);
  if (kind == 0) {
    gableX(m, w, 8, TILE_ROOF, TILE_ROOF_DARK, BRICK_RED);
    dormer(m, w.cx() - 2, w.y1 - 1, 9, BRICK_RED, TILE_ROOF_DARK);
    chimney(m, w.x1 - 4, w.cy(), 10, 18, BRICK_RED);
  } else if (kind == 1) {
    thatch(m, w, 8);
    chimney(m, w.x0 + 2, w.cy(), 12, 18, WHITEWASH_D);
  } else {
    timbers(m, w, 0, 8);
    gableX(m, w, 8, ROOF, ROOF_DARK, PLASTER, 2);
    chimney(m, w.cx(), w.cy(), 14, 22);
  }
  m.box(1, 2 * T - 2, 0, 2 * T - 1, 2 * T - 1, 2, kind == 1 ? BUSH : WOOD_DARK);  // hedge or fence in front
  m.box(w.cx() - 1, 2 * T - 2, 0, w.cx() + 2, 2 * T - 1, 2, 0);
  age(m, 811 + kind);
  return m;
}

// Farmhouses: a brick one with a wing; a half-timbered one under a vast roof.
VoxelModel farmhouse(int kind) {
  VoxelModel m(3 * T, 2 * T, 36);
  if (kind == 0) {
    const W w{2, 4, 3 * T - 10, 2 * T - 5};
    Face f;
    f.storeys = 2;
    f.wall = BRICK_RED;
    f.plinth = BRICK_RED_D;
    f.sill = STONE_L;
    f.shutter = SHUTTER_GREEN;
    walls(m, w, f);
    gableX(m, w, 14, TILE_ROOF, TILE_ROOF_DARK, BRICK_RED);
    const W wing{3 * T - 11, 2, 3 * T - 2, 2 * T - 3};
    Face g = f;
    g.storeys = 1;
    g.sh = 9;
    g.door = wing.x0 + 3;
    walls(m, wing, g);
    gableY(m, wing, 9, TILE_ROOF, TILE_ROOF_DARK, BRICK_RED);
    chimney(m, w.x0 + 2, w.cy(), 18, 26, BRICK_RED);
  } else {
    const W w{2, 4, 3 * T - 2, 2 * T - 4};
    Face f;
    f.storeys = 2;
    f.wall = PL_CREAM;
    f.plinth = STONE_D;
    walls(m, w, f);
    timbers(m, w, 0, 14);
    m.box(w.x1 - 10, w.y1 - 1, 1, w.x1 - 4, w.y1, 9, WOOD_DARK);  // the barn doors at one end
    gableX(m, w, 14, TILE_BROWN, TILE_BROWN_D, PL_CREAM, 2);
    timbers(m, w, 14, 22);
    chimney(m, w.x0 + 6, w.cy(), 22, 30);
  }
  age(m, 821 + kind);
  return m;
}

// ---------------------------------------------------------------------------
// Shops, cafés, hotels and the like (two tiles and more)
// ---------------------------------------------------------------------------
VoxelModel bigShop(uint8_t wall, uint8_t awnA, uint8_t awnB, uint8_t frame, uint32_t seed, int kind) {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 3, 2 * T - 1, 2 * T - 5};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = wall;
  f.door = -2;
  f.shutter = kind == 3 ? SHUTTER_BROWN : 0;
  walls(m, w, f);
  shopFront(m, w.x0 + 1, w.x1 - 1, w.y1 - 1, frame, frame, SIGN_GOLD, w.cx() - 1);
  if (kind == 3) {  // a village store: a porch on posts all along the front
    porch(m, w.x0 + 1, w.x1 - 1, w.y1, 3, 7, WOOD, TIN_D);
    gableX(m, w, 16, TIN, TIN_D, wall);
  } else {
    awning(m, w.x0 + 1, w.x1 - 1, w.y1, 8, awnA, awnB, 4);
    gableX(m, w, 16, TILE_ROOF, TILE_ROOF_DARK, wall);
  }
  if (kind == 0)  // the grocer's: crates of greens out front
    for (int x = w.x0 + 2; x < w.x1 - 2; x += 4) {
      m.box(x, w.y1 + 1, 0, x + 3, w.y1 + 3, 2, WOOD);
      m.box(x, w.y1 + 1, 2, x + 3, w.y1 + 3, 3, (x / 4) % 2 ? LEAF_LIGHT : APPLE);
    }
  if (kind == 1)  // the café: tables on the terrace
    for (int x = w.x0 + 2; x < w.x1 - 2; x += 5) {
      m.box(x + 1, w.y1 + 2, 0, x + 2, w.y1 + 3, 3, IRON);
      m.box(x, w.y1 + 1, 3, x + 3, w.y1 + 4, 4, AWNING_WHITE);
    }
  if (kind == 2)  // the ironmonger's: buckets, ladders and tools at the door
    m.box(w.x0 + 2, w.y1 + 1, 0, w.x0 + 4, w.y1 + 2, 7, WOOD), m.box(w.x1 - 5, w.y1 + 1, 0, w.x1 - 2, w.y1 + 3, 2, IRON_L);
  chimney(m, w.x1 - 4, w.cy(), 18, 26);
  age(m, seed);
  return m;
}

VoxelModel hotel() {
  VoxelModel m(3 * T, 2 * T, 50);
  const W w{1, 2, 3 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 4;
  f.wall = PL_OCHRE;
  f.ground = STONE;
  f.shutter = SHUTTER_GREEN;
  f.flowers = FLOWER_RED;
  f.door = -2;
  walls(m, w, f);
  porch(m, w.cx() - 4, w.cx() + 4, w.y1, 3, 7, STONE_L, STONE_D);
  m.box(w.cx() - 1, w.y1 - 1, 1, w.cx() + 1, w.y1, 6, WOOD_DARK);
  m.box(w.x0 + 2, w.y1, 22, w.x1 - 2, w.y1 + 1, 25, SIGN_BOARD);  // the name across the front
  for (int x = w.x0 + 4; x < w.x1 - 4; x += 2) m.set(x, w.y1, 23, SIGN_GOLD);
  mansard(m, w, 28, SLATE, SLATE_D);
  for (int x : {w.x0 + 3, w.cx(), w.x1 - 5}) chimney(m, x, w.cy(), 32, 40);
  age(m, 831);
  return m;
}

VoxelModel bank() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 2, 2 * T - 1, 2 * T - 6};
  Face f;
  f.storeys = 2;
  f.sh = 9;
  f.wall = STONE_L;
  f.plinth = STONE_D;
  f.sill = STONE;
  f.winH = 4;
  walls(m, w, f);
  for (int x = w.x0 + 2; x < w.x1 - 1; x += 4) m.box(x, w.y1, 0, x + 2, w.y1 + 2, 16, STONE);  // the columns
  m.box(w.x0, w.y1, 16, w.x1, w.y1 + 3, 18, STONE_D);  // the entablature
  for (int i = 0; i < 4; ++i) m.box(w.x0 + 2 + i * 2, w.y1, 18 + i, w.x1 - 2 - i * 2, w.y1 + 3, 19 + i, STONE);  // pediment
  m.box(w.x0 + 1, w.y1 + 2, 0, w.x1 - 1, w.y1 + 4, 1, STONE_D);  // steps
  flat(m, w, 18, STONE_L, 1, SLATE_D);
  age(m, 841, 8);
  return m;
}

VoxelModel cinema() {
  VoxelModel m(3 * T, 2 * T, 40);
  const W w{1, 2, 3 * T - 1, 2 * T - 5};
  Face f;
  f.storeys = 2;
  f.sh = 9;
  f.wall = PL_CREAM;
  f.plinth = CONCRETE_DARK;
  f.door = -2;
  f.sides = 2;
  walls(m, w, f);
  for (int x = w.cx() - 6; x < w.cx() + 6; x += 3) m.box(x, w.y1 - 1, 1, x + 2, w.y1, 6, GLASS_SHOP);
  m.box(w.x0 + 2, w.y1, 7, w.x1 - 2, w.y1 + 4, 8, CONCRETE);  // the canopy
  m.box(w.x0 + 4, w.y1 + 3, 8, w.x1 - 4, w.y1 + 4, 11, SIGN_BOARD);  // the marquee
  for (int x = w.x0 + 5; x < w.x1 - 5; x += 2) m.set(x, w.y1 + 3, 9, LAMP);
  m.box(w.cx() - 2, w.y1 - 1, 10, w.cx() + 2, w.y1 + 1, 30, PL_CREAM);  // the tower over the doors
  for (int z = 12; z < 28; z += 3) m.box(w.cx() - 1, w.y1, z, w.cx() + 1, w.y1 + 1, z + 2, LAMP);
  flat(m, w, 18, PL_CREAM_D);
  age(m, 851);
  return m;
}

// ---------------------------------------------------------------------------
// Public buildings
// ---------------------------------------------------------------------------
VoxelModel policeStation() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = BRICK;
  f.plinth = STONE_D;
  f.sill = STONE_L;
  walls(m, w, f);
  m.box(w.cx() - 1, w.y1, 8, w.cx() + 1, w.y1 + 2, 9, IRON);  // the blue lamp over the door
  m.box(w.cx() - 1, w.y1 + 1, 6, w.cx() + 1, w.y1 + 2, 8, AWNING_BLUE);
  hip(m, w, 16, SLATE, SLATE_D);
  m.box(w.x0, w.y1 - 1, 15, w.x1, w.y1, 16, STONE_L);
  chimney(m, w.x0 + 2, w.cy(), 18, 25);
  age(m, 861);
  return m;
}

VoxelModel postOffice() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = PL_OCHRE;
  f.ground = STONE;
  f.door = -2;
  walls(m, w, f);
  shopFront(m, w.x0 + 1, w.x1 - 1, w.y1 - 1, AWNING_YELLOW, SIGN_BOARD, AWNING_YELLOW, w.cx() - 1);
  m.box(w.x1 - 3, w.y1, 0, w.x1 - 1, w.y1 + 2, 5, AWNING_RED);  // the letter box
  gableX(m, w, 16, TILE_ROOF, TILE_ROOF_DARK, PL_OCHRE);
  chimney(m, w.x0 + 3, w.cy(), 18, 25);
  age(m, 871);
  return m;
}

// A big school (two storeys, four tiles of front) with a bell turret; the playing field is the generator's.
VoxelModel bigSchool() {
  VoxelModel m(4 * T, 2 * T, 36);
  const W w{2, 3, 4 * T - 2, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = BRICK_YELLOW;
  f.plinth = BRICK_DARK;
  f.sill = STONE_L;
  f.winH = 4;
  f.pitch = 4;
  walls(m, w, f);
  porch(m, w.cx() - 3, w.cx() + 3, w.y1, 2, 7, STONE_L, SLATE_D);
  gableX(m, w, 16, SLATE, SLATE_D, BRICK_YELLOW);
  m.box(w.cx() - 2, w.cy() - 2, 22, w.cx() + 2, w.cy() + 2, 27, WOOD);  // the bell turret
  m.box(w.cx() - 1, w.cy() - 1, 23, w.cx() + 1, w.cy() + 1, 26, 0);
  pyramid(m, w.cx() - 3, w.cy() - 3, w.cx() + 3, w.cy() + 3, 27, SLATE, SLATE_D, 2);
  chimney(m, w.x0 + 3, w.cy(), 18, 26);
  chimney(m, w.x1 - 5, w.cy(), 18, 26);
  age(m, 881);
  return m;
}

// The orphanage: three storeys round three sides of a little court at the back.
VoxelModel orphanage() {
  VoxelModel m(3 * T, 3 * T, 44);
  const W front{2, 3 * T - 14, 3 * T - 2, 3 * T - 3};
  Face f;
  f.storeys = 3;
  f.wall = PL_GREY;
  f.plinth = STONE_D;
  walls(m, front, f);
  Face s = f;
  s.door = -2;
  s.sides = 12;
  walls(m, {2, 3, 10, 3 * T - 14}, s);
  walls(m, {3 * T - 10, 3, 3 * T - 2, 3 * T - 14}, s);
  gableX(m, front, 21, SLATE, SLATE_D, PL_GREY);
  gableY(m, {2, 2, 10, 3 * T - 14}, 21, SLATE, SLATE_D, PL_GREY);
  gableY(m, {3 * T - 10, 2, 3 * T - 2, 3 * T - 14}, 21, SLATE, SLATE_D, PL_GREY);
  m.box(front.cx() - 2, front.y1 - 1, 18, front.cx() + 2, front.y1, 20, CHALK);  // a clock over the door
  chimney(m, 5, 8, 26, 34);
  chimney(m, 3 * T - 7, 8, 26, 34);
  age(m, 891);
  return m;
}

VoxelModel hospital() {
  VoxelModel m(4 * T, 3 * T, 44);
  const W w{2, 8, 4 * T - 2, 3 * T - 6};
  Face f;
  f.storeys = 3;
  f.wall = WHITEWASH;
  f.plinth = STONE_D;
  f.pitch = 4;
  walls(m, w, f);
  const W wing{w.cx() - 5, 2, w.cx() + 5, 8};
  Face g = f;
  g.door = -2;
  g.sides = 14;
  walls(m, wing, g);
  porch(m, w.cx() - 5, w.cx() + 5, w.y1, 3, 7, WHITEWASH_D, SLATE_D);
  hip(m, w, 21, SLATE, SLATE_D);
  hip(m, wing, 21, SLATE, SLATE_D);
  m.box(w.cx() - 3, w.y1 - 1, 15, w.cx() + 3, w.y1, 20, WHITEWASH_D);  // the name board
  for (int x : {w.x0 + 4, w.x1 - 6}) chimney(m, x, w.cy(), 25, 32);
  age(m, 901, 8);
  return m;
}

VoxelModel fireStation() {
  VoxelModel m(2 * T, 2 * T, 52);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 9;
  f.wall = BRICK_RED;
  f.plinth = STONE_D;
  f.door = -2;
  walls(m, w, f);
  for (int x : {w.x0 + 2, w.cx() + 1}) m.box(x, w.y1 - 1, 1, x + 7, w.y1, 8, SHUTTER_RED);  // the engine doors
  gableX(m, w, 18, SLATE, SLATE_D, BRICK_RED);
  m.box(w.x0, w.y0, 0, w.x0 + 5, w.y0 + 5, 40, BRICK_RED);  // the hose tower
  for (int z = 20; z < 38; z += 6) m.box(w.x0 + 2, w.y0 + 4, z, w.x0 + 3, w.y0 + 5, z + 3, WINDOW);
  pyramid(m, w.x0 - 1, w.y0 - 1, w.x0 + 6, w.y0 + 6, 40, SLATE, SLATE_D, 2);
  age(m, 911);
  return m;
}

VoxelModel library() {
  VoxelModel m(2 * T, 2 * T, 34);
  const W w{1, 3, 2 * T - 1, 2 * T - 5};
  Face f;
  f.storeys = 1;
  f.sh = 12;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.winH = 7;
  f.pitch = 4;
  walls(m, w, f);
  porch(m, w.cx() - 4, w.cx() + 4, w.y1, 3, 10, STONE_L, STONE_D);
  hip(m, w, 12, COPPER, COPPER_D);
  cylinder(m, w.cx(), w.cy(), 4.0f, 12, 17, STONE);
  for (int z = 0; z < 5; ++z) cylinder(m, w.cx(), w.cy(), 4.0f - z * 0.8f, 17 + z, 18 + z, COPPER);  // the dome
  age(m, 921, 8);
  return m;
}

// Churches: a village chapel, a basilica with a west tower (front to the street), a cemetery chapel.
VoxelModel chapel() {
  VoxelModel m(2 * T, 2 * T, 40);
  const W w{4, 2, 2 * T - 4, 2 * T - 6};
  Face f;
  f.storeys = 1;
  f.sh = 10;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.winH = 5;
  f.sides = 12;
  walls(m, w, f);
  gableY(m, w, 10, SLATE, SLATE_D, STONE, 2, 1);
  m.box(w.cx() - 2, w.y1 - 3, 10, w.cx() + 2, w.y1, 24, STONE);  // the bellcote over the door
  m.box(w.cx() - 1, w.y1 - 2, 18, w.cx() + 1, w.y1, 22, 0);
  pyramid(m, w.cx() - 2, w.y1 - 3, w.cx() + 2, w.y1 + 1, 24, SLATE, SLATE_D, 3);
  m.box(w.cx() - 1, w.y1 - 1, 5, w.cx() + 1, w.y1, 8, WINDOW);  // the rose window
  age(m, 931);
  return m;
}

VoxelModel basilica() {
  VoxelModel m(2 * T, 4 * T, 76);
  const W nave{3, 2, 2 * T - 3, 4 * T - 10};
  Face f;
  f.storeys = 1;
  f.sh = 14;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.winH = 7;
  f.sides = 12;
  f.pitch = 5;
  f.door = -2;
  walls(m, nave, f);
  gableY(m, nave, 14, SLATE, SLATE_D, STONE, 2, 1);
  const W tower{6, 4 * T - 11, 2 * T - 6, 4 * T - 2};  // the tower at the front, over the doors
  m.box(tower.x0, tower.y0, 0, tower.x1, tower.y1, 44, STONE);
  m.box(tower.cx() - 2, tower.y1 - 1, 1, tower.cx() + 2, tower.y1, 9, WOOD_DARK);
  for (int z : {16, 26}) m.box(tower.cx() - 1, tower.y1 - 1, z, tower.cx() + 1, tower.y1, z + 5, WINDOW);
  m.box(tower.x0 + 2, tower.y0 + 2, 36, tower.x1 - 2, tower.y1 - 2, 42, 0);  // the belfry
  m.box(tower.cx() - 1, tower.y1 - 1, 36, tower.cx() + 1, tower.y1, 41, 0);
  pyramid(m, tower.x0 - 1, tower.y0 - 1, tower.x1 + 1, tower.y1 + 1, 44, SLATE, SLATE_D, 4);
  m.box(tower.cx(), tower.cy(), 66, tower.cx() + 1, tower.cy() + 1, 72, IRON);  // the cross
  m.box(tower.cx() - 1, tower.cy(), 69, tower.cx() + 2, tower.cy() + 1, 70, IRON);
  speckle(m, STONE, STONE_D, STONE_L, 941, 16, 10);
  age(m, 942, 8);
  return m;
}

VoxelModel mortuaryChapel() {
  VoxelModel m(T, 2 * T, 30);
  const W w{2, 3, T - 2, 2 * T - 4};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = STONE_L;
  f.plinth = STONE_D;
  f.sides = 12;
  f.winH = 5;
  walls(m, w, f);
  gableY(m, w, 9, SLATE, SLATE_D, STONE_L, 2, 1);
  m.box(w.cx(), w.y1 - 1, 18, w.cx() + 1, w.y1, 22, IRON);
  m.box(w.cx() - 1, w.y1 - 1, 20, w.cx() + 2, w.y1, 21, IRON);
  age(m, 951, 8);
  return m;
}

// ---------------------------------------------------------------------------
// Estates, parks and sports
// ---------------------------------------------------------------------------
VoxelModel bandstand() {
  VoxelModel m(2 * T, 2 * T, 24);
  m.box(4, 4, 0, 20, 20, 3, STONE);
  for (int a = 0; a < 8; ++a) {
    const float t = a * kTwoPi / 8;
    const int x = static_cast<int>(12 + std::cos(t) * 7), y = static_cast<int>(12 + std::sin(t) * 7);
    m.box(x, y, 3, x + 1, y + 1, 11, IRON);
  }
  for (int z = 0; z < 7; ++z) cylinder(m, 12, 12, 9.0f - z * 1.2f, 11 + z, 12 + z, z % 2 ? COPPER : COPPER_D);
  m.box(4, 4, 3, 20, 5, 5, IRON);
  age(m, 961, 6);
  return m;
}

VoxelModel gatehouse() {
  VoxelModel m(T, T, 26);
  const W w{1, 2, T - 1, T - 2};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.shutter = SHUTTER_GREEN;
  walls(m, w, f);
  hip(m, w, 8, SLATE, SLATE_D, 2);
  chimney(m, w.x0 + 1, w.y0 + 1, 10, 18, STONE);
  age(m, 971);
  return m;
}

// A château: three storeys, corner towers with cones, a mansard.
VoxelModel chateau() {
  VoxelModel m(4 * T, 3 * T, 60);
  const W w{5, 6, 4 * T - 5, 3 * T - 6};
  Face f;
  f.storeys = 3;
  f.sh = 8;
  f.wall = STONE_L;
  f.plinth = STONE_D;
  f.sill = STONE;
  f.shutter = 0;
  f.winH = 4;
  walls(m, w, f);
  porch(m, w.cx() - 4, w.cx() + 4, w.y1, 3, 8, STONE, STONE_D);
  m.box(w.cx() - 6, w.y1 + 2, 0, w.cx() + 6, w.y1 + 4, 1, STONE);  // the steps
  mansard(m, w, 24, SLATE, SLATE_D, 6);
  for (int cx : {w.x0, w.x1})
    for (int cy : {w.y0, w.y1}) {
      for (int z = 0; z < 30; ++z) cylinder(m, cx, cy, 4.0f, z, z + 1, (z % 8 == 4) ? WINDOW : STONE_L);
      cone(m, cx, cy, 5.0f, 30, 14, SLATE, SLATE_D);
    }
  for (int x : {w.x0 + 8, w.cx(), w.x1 - 10}) chimney(m, x, w.cy(), 30, 40, STONE);
  speckle(m, STONE_L, STONE, STONE_L, 981, 10, 0);
  age(m, 982, 6);
  return m;
}

VoxelModel stables() {
  VoxelModel m(3 * T, T, 26);
  const W w{1, 1, 3 * T - 1, T - 1};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = BRICK;
  f.plinth = STONE_D;
  f.door = -2;
  f.sides = 2;
  walls(m, w, f);
  for (int x = w.x0 + 2; x + 3 < w.x1; x += 5) {  // stable doors, split, the tops open
    m.box(x, w.y1 - 1, 1, x + 3, w.y1, 4, SHUTTER_GREEN);
    m.box(x, w.y1 - 1, 4, x + 3, w.y1, 7, 0);
  }
  gableX(m, w, 8, SLATE, SLATE_D, BRICK, 1, 1);
  m.box(w.cx() - 1, w.cy() - 1, 13, w.cx() + 2, w.cy() + 2, 17, WOOD);  // a little clock turret
  pyramid(m, w.cx() - 2, w.cy() - 2, w.cx() + 3, w.cy() + 3, 17, COPPER, COPPER_D, 2);
  age(m, 991);
  return m;
}

VoxelModel glassHouse(int tiles, bool orangery) {
  VoxelModel m(tiles * T, T, 22);
  const W w{1, 1, tiles * T - 1, T - 1};
  m.box(w.x0, w.y0, 0, w.x1, w.y1, orangery ? 10 : 7, GLASS_SHOP);
  m.box(w.x0, w.y0, 0, w.x1, w.y1, orangery ? 2 : 1, orangery ? STONE : BRICK);
  for (int x = w.x0; x < w.x1; x += 3) m.box(x, w.y0, 0, x + 1, w.y1, orangery ? 10 : 7, orangery ? STONE_L : WOOD);
  const int z = orangery ? 10 : 7;
  for (int i = 0; i <= (w.y1 - w.y0) / 2; ++i) m.box(w.x0, w.y0 + i, z + i, w.x1, w.y1 - i, z + i + 1, i % 3 ? GLASS_SHOP : WOOD);
  if (orangery) {
    for (int x = w.x0 + 2; x < w.x1 - 2; x += 6) {  // orange trees in tubs at the door
      m.box(x, w.y1, 0, x + 2, w.y1 + 1, 2, WOOD);
      m.box(x - 1, w.y1, 2, x + 3, w.y1 + 1, 5, LEAF);
    }
    m.box(w.cx() - 1, w.y1 - 1, 1, w.cx() + 1, w.y1, 7, WOOD_DARK);
  }
  return m;
}

VoxelModel gazebo() {
  VoxelModel m(T, T, 22);
  m.box(1, 1, 0, T - 1, T - 1, 1, STONE);
  for (int a = 0; a < 6; ++a) {
    const float t = a * kTwoPi / 6;
    const int x = static_cast<int>(6 + std::cos(t) * 4.5f), y = static_cast<int>(6 + std::sin(t) * 4.5f);
    m.box(x, y, 1, x + 1, y + 1, 9, WHITEWASH);
  }
  for (int z = 0; z < 6; ++z) cylinder(m, 6, 6, 6.0f - z, 9 + z, 10 + z, z % 2 ? SLATE : SLATE_D);
  return m;
}

VoxelModel clubhouse() {
  VoxelModel m(2 * T, T, 22);
  const W w{1, 1, 2 * T - 1, T - 2};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = WHITEWASH;
  f.plinth = WOOD_DARK;
  walls(m, w, f);
  porch(m, w.x0 + 1, w.x1 - 1, w.y1, 2, 7, WOOD, PAINT_GREEN);
  gableX(m, w, 8, PAINT_GREEN, SHUTTER_GREEN, WHITEWASH);
  return m;
}

VoxelModel grandstand() {
  VoxelModel m(3 * T, T, 24);
  for (int i = 0; i < 5; ++i) m.box(1, T - 2 - i * 2, 0, 3 * T - 1, T - i * 2, 1 + i * 2, i % 2 ? WOOD : WOOD_DARK);  // the steps of seats
  m.box(1, 0, 0, 3 * T - 1, 2, 14, WOOD_DARK);  // the back wall
  for (int x = 1; x < 3 * T; x += 6) m.box(x, T - 2, 0, x + 1, T - 1, 14, IRON);
  leanTo(m, {1, 0, 3 * T - 1, T}, 13, 16, TIN, TIN_D, true);
  return m;
}

// ---------------------------------------------------------------------------
// Industry and trades
// ---------------------------------------------------------------------------
VoxelModel factoryHall() {
  VoxelModel m(4 * T, 3 * T, 30);
  const W w{1, 2, 4 * T - 1, 3 * T - 3};
  Face f;
  f.storeys = 1;
  f.sh = 12;
  f.wall = BRICK;
  f.plinth = CONCRETE_DARK;
  f.winH = 6;
  f.pitch = 5;
  f.door = -2;
  walls(m, w, f);
  m.box(w.cx() - 5, w.y1 - 1, 1, w.cx() + 5, w.y1, 11, WOOD_DARK);  // the loading doors
  for (int y = w.y0; y + 6 <= w.y1; y += 6) {  // the saw-tooth roof, the glass to the north
    for (int i = 0; i < 6; ++i) m.box(w.x0, y + i, 12, w.x1, y + i + 1, 12 + (6 - i), i == 0 ? GLASS_SHOP : SLATE);
    m.box(w.x0, y, 12, w.x1, y + 1, 18, GLASS_SHOP);
  }
  m.box(w.x0, w.y1 - 2, 11, w.x1, w.y1, 13, BRICK_DARK);
  m.box(w.x0 + 3, w.y1 - 1, 9, w.x1 - 3, w.y1, 11, SIGN_BOARD);  // the firm's name
  age(m, 1001);
  return m;
}

VoxelModel chimneyStack() {
  VoxelModel m(T, T, 80);
  m.box(1, 1, 0, T - 1, T - 1, 6, BRICK_DARK);
  for (int z = 6; z < 78; ++z) cylinder(m, 6, 6, 3.6f - z * 0.018f, z, z + 1, (z % 11 == 10) ? BRICK_DARK : BRICK);
  cylinder(m, 6, 6, 1.5f, 66, 78, 0);
  cylinder(m, 6, 6, 2.8f, 74, 78, SOOT);
  cylinder(m, 6, 6, 1.5f, 74, 78, 0);
  return m;
}

VoxelModel sawmill() {
  VoxelModel m(3 * T, 2 * T, 28);
  const W w{1, 2, 3 * T - 1, 2 * T - 3};
  for (int x = w.x0; x < w.x1; x += 5) {  // an open shed on posts
    m.box(x, w.y0, 0, x + 1, w.y0 + 1, 10, WOOD_DARK);
    m.box(x, w.y1 - 1, 0, x + 1, w.y1, 10, WOOD_DARK);
  }
  m.box(w.x0, w.y0, 0, w.x0 + 12, w.y1, 10, WOOD);  // the engine house at one end, boarded
  m.box(w.x0 + 3, w.y1 - 1, 1, w.x0 + 6, w.y1, 6, WOOD_DARK);
  gableX(m, w, 10, TIN, TIN_D, WOOD, 1, 1);
  m.box(w.x0 + 14, w.cy() - 1, 0, w.x1 - 2, w.cy() + 1, 3, STEEL_DARK);  // the saw bench
  cylinder(m, w.x0 + 22, w.cy(), 2.0f, 3, 4, STEEL);
  for (int k = 0; k < 3; ++k) cylX(m, w.x0 + 14, w.x1 - 2, w.cy() + 3 + k * 2, 1.0f, 1.0f, LOG);  // a log on the bench
  chimney(m, w.x0 + 2, w.y0 + 2, 10, 22, BRICK);
  age(m, 1011);
  return m;
}

VoxelModel brewery() {
  VoxelModel m(3 * T, 3 * T, 56);
  const W w{1, 6, 3 * T - 1, 3 * T - 3};
  Face f;
  f.storeys = 2;
  f.sh = 9;
  f.wall = BRICK_RED;
  f.plinth = STONE_D;
  f.door = -2;
  walls(m, w, f);
  m.box(w.cx() - 4, w.y1 - 1, 1, w.cx() + 4, w.y1, 9, WOOD_DARK);
  gableX(m, w, 18, SLATE, SLATE_D, BRICK_RED);
  const W tower{2, 1, 12, 12};  // the malt tower with its louvred cowl
  m.box(tower.x0, tower.y0, 0, tower.x1, tower.y1, 40, BRICK_RED);
  for (int z = 8; z < 38; z += 8) m.box(tower.x0 + 3, tower.y1 - 1, z, tower.x0 + 6, tower.y1, z + 4, WINDOW);
  pyramid(m, tower.x0 - 1, tower.y0 - 1, tower.x1 + 1, tower.y1 + 1, 40, SLATE, SLATE_D, 2);
  m.box(tower.cx() - 1, tower.cy() - 1, 50, tower.cx() + 2, tower.cy() + 2, 54, WOOD);
  for (int x = w.x1 - 10; x < w.x1; x += 3) cylinder(m, x, w.y1 + 1, 1.2f, 0, 3, WOOD_DARK);  // barrels in the yard
  chimney(m, w.x1 - 5, w.y0 + 2, 22, 40, BRICK_RED);
  age(m, 1021);
  return m;
}

VoxelModel watermill() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{2, 3, 2 * T - 5, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = STONE;
  f.plinth = STONE_D;
  walls(m, w, f);
  speckle(m, STONE, STONE_D, STONE_L, 1031, 22, 8);
  gableX(m, w, 16, TILE_ROOF, TILE_ROOF_DARK, STONE);
  for (int a = 0; a < 16; ++a) {  // the wheel on the side
    const float t = a * kTwoPi / 16;
    for (float r = 0; r < 7.5f; r += 0.5f) m.set(2 * T - 3, static_cast<int>(12 + std::cos(t) * r), static_cast<int>(8 + std::sin(t) * r), a % 4 ? WOOD_DARK : WOOD);
  }
  for (int y = 4; y < 20; ++y) m.box(2 * T - 4, y, 0, 2 * T - 1, y + 1, 1, WATER_BLUE);  // the race
  age(m, 1032);
  return m;
}

VoxelModel smithy() {
  VoxelModel m(2 * T, 2 * T, 32);
  const W w{2, 3, 2 * T - 2, 2 * T - 5};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = STONE;
  f.plinth = STONE_D;
  f.door = -2;
  walls(m, w, f);
  m.box(w.x0 + 2, w.y1 - 1, 1, w.x0 + 9, w.y1, 8, 0);  // the forge's open front
  m.box(w.x0 + 3, w.y1 - 3, 0, w.x0 + 6, w.y1 - 1, 3, BRICK_DARK);  // the hearth
  m.box(w.x0 + 4, w.y1 - 2, 3, w.x0 + 5, w.y1 - 1, 4, FLOWER_RED);  // glowing coals
  gableX(m, w, 9, TILE_ROOF, TILE_ROOF_DARK, STONE);
  chimney(m, w.x0 + 3, w.cy() - 1, 9, 26, BRICK_DARK);
  m.box(w.x1 - 6, w.y1 + 1, 0, w.x1 - 3, w.y1 + 2, 3, IRON);  // the anvil outside
  for (int a = 0; a < 12; ++a) {  // a cartwheel leaning on the wall
    const float t = a * kTwoPi / 12;
    m.set(w.x1 + 1, static_cast<int>(w.cy() + std::cos(t) * 3), static_cast<int>(4 + std::sin(t) * 3), WOOD_DARK);
  }
  age(m, 1041);
  return m;
}

VoxelModel garage() {
  VoxelModel m(2 * T, 2 * T, 28);
  const W w{1, 2, 2 * T - 1, 2 * T - 7};
  Face f;
  f.storeys = 1;
  f.sh = 10;
  f.wall = WHITEWASH;
  f.plinth = CONCRETE_DARK;
  f.door = -2;
  walls(m, w, f);
  m.box(w.x0 + 2, w.y1 - 1, 1, w.x0 + 11, w.y1, 9, SHUTTER_BLUE);  // the workshop doors
  m.box(w.x0, w.y1 - 1, 10, w.x1, w.y1, 13, PAINT_RED);  // the sign
  for (int x = w.x0 + 2; x < w.x1 - 2; x += 2) m.set(x, w.y1 - 1, 11, CHALK);
  flat(m, w, 10, WHITEWASH_D, 3, CONCRETE_DARK);
  for (int x : {w.x1 - 7, w.x1 - 3}) {  // the pumps on the forecourt
    m.box(x, w.y1 + 3, 0, x + 2, w.y1 + 4, 7, PAINT_RED);
    m.box(x, w.y1 + 3, 7, x + 2, w.y1 + 4, 9, GLASS_SHOP);
  }
  m.box(w.x0, w.y1, 0, w.x1, 2 * T, 1, CONCRETE);
  age(m, 1051);
  return m;
}

VoxelModel longWarehouse() {
  VoxelModel m(4 * T, 2 * T, 34);
  const W w{1, 2, 4 * T - 1, 2 * T - 3};
  Face f;
  f.storeys = 2;
  f.sh = 9;
  f.wall = BRICK;
  f.plinth = STONE_D;
  f.door = -2;
  f.pitch = 6;
  walls(m, w, f);
  for (int x = w.x0 + 4; x + 6 < w.x1; x += 12) {
    m.box(x, w.y1 - 1, 1, x + 5, w.y1, 8, WOOD_DARK);  // loading doors on both floors
    m.box(x, w.y1 - 1, 10, x + 5, w.y1, 16, WOOD_DARK);
    m.box(x + 2, w.y1, 17, x + 3, w.y1 + 3, 18, WOOD);  // the hoist beam
  }
  gableX(m, w, 18, SLATE, SLATE_D, BRICK);
  age(m, 1061);
  return m;
}

VoxelModel gasometer() {
  VoxelModel m(2 * T, 2 * T, 34);
  for (int z = 0; z < 26; ++z) cylinder(m, 12, 12, 10.0f, z, z + 1, z % 6 == 0 ? IRON : TIN);
  cylinder(m, 12, 12, 10.0f, 26, 28, TIN_D);
  for (int a = 0; a < 12; ++a) {  // the guide frame
    const float t = a * kTwoPi / 12;
    const int x = static_cast<int>(12 + std::cos(t) * 11), y = static_cast<int>(12 + std::sin(t) * 11);
    m.box(x, y, 0, x + 1, y + 1, 32, IRON);
  }
  for (int z : {12, 24, 31})
    for (int a = 0; a < 48; ++a) {
      const float t = a * kTwoPi / 48;
      m.set(static_cast<int>(12 + std::cos(t) * 11), static_cast<int>(12 + std::sin(t) * 11), z, IRON);
    }
  age(m, 1071, 18);
  return m;
}

VoxelModel openShed(int tiles, uint8_t roofA, uint8_t roofB, uint8_t fill, uint32_t seed) {
  VoxelModel m(tiles * T, T, 18);
  const W w{1, 1, tiles * T - 1, T - 1};
  for (int x = w.x0; x < w.x1; x += 5) {
    m.box(x, w.y0, 0, x + 1, w.y0 + 1, 8, WOOD_DARK);
    m.box(x, w.y1 - 1, 0, x + 1, w.y1, 8, WOOD_DARK);
  }
  m.box(w.x0, w.y0, 0, w.x1, w.y0 + 1, 8, WOOD);  // boarded back
  leanTo(m, w, 8, 11, roofA, roofB, true);
  if (fill) m.box(w.x0 + 2, w.y0 + 1, 0, w.x1 - 2, w.y1 - 2, fill == SOOT ? 3 : 5, fill);
  age(m, seed);
  return m;
}

VoxelModel goodsShed() {
  VoxelModel m(3 * T, 2 * T, 30);
  const W w{1, 3, 3 * T - 1, 2 * T - 3};
  Face f;
  f.storeys = 1;
  f.sh = 11;
  f.wall = WOOD;
  f.plinth = BRICK_DARK;
  f.door = -2;
  f.sides = 0;
  walls(m, w, f);
  m.box(w.x0, w.y0 - 2, 0, w.x1, w.y1 + 2, 3, BRICK_DARK);  // the loading platform
  for (int x = w.x0 + 3; x + 6 < w.x1; x += 10) m.box(x, w.y1 - 1, 3, x + 6, w.y1, 10, WOOD_DARK);
  gableX(m, w, 11, SLATE, SLATE_D, WOOD, 1, 2);
  age(m, 1081);
  return m;
}

VoxelModel signalBox() {
  VoxelModel m(T, T, 28);
  const W w{2, 2, T - 2, T - 2};
  m.box(w.x0, w.y0, 0, w.x1, w.y1, 8, BRICK);
  m.box(w.x0, w.y0, 8, w.x1, w.y1, 14, WOOD);
  for (int x = w.x0 + 1; x < w.x1 - 1; ++x) m.box(x, w.y1 - 1, 9, x + 1, w.y1, 13, (x % 2) ? WINDOW : WOOD);
  m.box(w.x0 + 1, w.y0, 9, w.x0 + 2, w.y1, 13, WINDOW);
  gableX(m, w, 14, SLATE, SLATE_D, WOOD, 1, 1);
  m.box(w.x1, w.y0 + 1, 0, w.x1 + 1, w.y0 + 2, 8, WOOD_DARK);  // the steps up
  return m;
}

// ---------------------------------------------------------------------------
// Farm buildings
// ---------------------------------------------------------------------------
VoxelModel bigBarn() {
  VoxelModel m(3 * T, 2 * T, 36);
  const W w{1, 3, 3 * T - 1, 2 * T - 3};
  m.box(w.x0, w.y0, 0, w.x1, w.y1, 12, TIMBER_RED);
  for (int x = w.x0; x < w.x1; x += 2) m.box(x, w.y0, 1, x + 1, w.y1, 12, TIMBER_RED_D);  // the boards
  m.box(w.x0, w.y0, 0, w.x1, w.y1, 2, STONE_D);
  m.box(w.cx() - 5, w.y1 - 1, 1, w.cx() + 5, w.y1, 11, WOOD_DARK);  // the great doors
  m.box(w.cx(), w.y1 - 1, 1, w.cx() + 1, w.y1, 11, WOOD);
  gableX(m, w, 12, SLATE, SLATE_D, TIMBER_RED, 2, 1);
  m.box(w.cx() - 2, w.y1 - 1, 15, w.cx() + 2, w.y1, 19, WOOD_DARK);  // the hay door
  age(m, 1091);
  return m;
}

VoxelModel hayBarn() {
  VoxelModel m(2 * T, 2 * T, 26);
  const W w{1, 1, 2 * T - 1, 2 * T - 1};
  for (int x = w.x0; x < w.x1; x += 5)
    for (int y = w.y0; y < w.y1; y += 7) m.box(x, y, 0, x + 1, y + 1, 14, WOOD_DARK);
  for (int y = w.y0; y < w.y1; ++y)
    for (int x = w.x0; x < w.x1; ++x) {
      const int z = 14 + std::min({x - w.x0, w.x1 - 1 - x}) / 2;
      m.set(x, y, z, (x % 2) ? TIN : TIN_D);
    }
  m.box(w.x0 + 2, w.y0 + 1, 0, w.x1 - 3, w.y1 - 2, 9, WHEAT);  // stacked hay
  speckle(m, WHEAT, WHEAT_D, THATCH, 1101, 30, 10);
  return m;
}

VoxelModel farmShed(int tiles, int kind, uint32_t seed) {
  // kind: 0 cowshed (brick, low), 1 pigsty (stone pens), 2 granary on staddle stones
  VoxelModel m(tiles * T, T, 22);
  const W w{1, 1, tiles * T - 1, T - 1};
  if (kind == 2) {
    for (int x = w.x0 + 1; x < w.x1; x += 4)
      for (int y : {w.y0 + 1, w.y1 - 2}) {
        m.box(x, y, 0, x + 1, y + 1, 3, STONE);
        m.box(x - 1, y - 1, 3, x + 2, y + 2, 4, STONE_L);
      }
    m.box(w.x0, w.y0, 4, w.x1, w.y1, 11, WOOD);
    for (int x = w.x0; x < w.x1; x += 2) m.box(x, w.y0, 4, x + 1, w.y1, 11, WOOD_DARK);
    gableX(m, {w.x0, w.y0, w.x1, w.y1}, 11, TILE_ROOF, TILE_ROOF_DARK, WOOD, 1, 1);
  } else if (kind == 1) {
    m.box(w.x0, w.y0, 0, w.x1, w.cy(), 7, STONE);
    leanTo(m, {w.x0, w.y0, w.x1, w.cy()}, 6, 9, TILE_ROOF, TILE_ROOF_DARK, true);
    for (int x = w.x0; x < w.x1; x += 6) m.box(x, w.cy(), 0, x + 1, w.y1, 3, STONE);  // the pens
    m.box(w.x0, w.y1 - 1, 0, w.x1, w.y1, 3, STONE);
    m.box(w.x0 + 1, w.cy(), 0, w.x1 - 1, w.y1 - 1, 1, MUD);
  } else {
    Face f;
    f.storeys = 1;
    f.sh = 8;
    f.wall = BRICK;
    f.plinth = STONE_D;
    f.door = -2;
    f.sides = 2;
    f.winW = 2;
    f.winH = 2;
    f.pitch = 5;
    walls(m, w, f);
    for (int x = w.x0 + 3; x + 3 < w.x1; x += 9) m.box(x, w.y1 - 1, 1, x + 3, w.y1, 7, WOOD_DARK);
    gableX(m, w, 8, TILE_ROOF, TILE_ROOF_DARK, BRICK, 1, 1);
  }
  age(m, seed);
  return m;
}

VoxelModel dovecote() {
  VoxelModel m(T, T, 34);
  for (int z = 0; z < 20; ++z) cylinder(m, 6, 6, 4.5f, z, z + 1, STONE);
  for (int z = 8; z < 18; z += 3)
    for (int a = 0; a < 8; ++a) {
      const float t = a * kTwoPi / 8 + z;
      m.set(static_cast<int>(6 + std::cos(t) * 4.5f), static_cast<int>(6 + std::sin(t) * 4.5f), z, MARK_BLACK);
    }
  cone(m, 6, 6, 5.5f, 20, 10, TILE_ROOF, TILE_ROOF_DARK);
  speckle(m, STONE, STONE_D, STONE_L, 1111, 20, 10);
  return m;
}

// ---------------------------------------------------------------------------
// Eastern Europe and the timber country
// ---------------------------------------------------------------------------
VoxelModel paintedIzba(bool big) {
  const int tw = big ? 3 : 2;
  VoxelModel m(tw * T, 2 * T, big ? 40 : 30);
  const W w{3, 5, tw * T - 3, 2 * T - 5};
  const int h = big ? 16 : 9;
  logWalls(m, w, h, LOG, LOG_D);
  paintedWindows(m, w, 3, PL_BLUE);
  if (big) paintedWindows(m, w, 11, PL_BLUE);
  m.box(w.cx() - 1, w.y1 - 1, 1, w.cx() + 1, w.y1, 6, WOOD_DARK);
  m.box(w.cx() - 3, w.y1, 0, w.cx() + 3, w.y1 + 2, 1, WOOD);  // the porch steps
  gableX(m, w, h, TIN, TIN_D, LOG_D, 2, 1);
  for (int z = h; z < h + 8; ++z) m.set(w.x0 + 1, w.cy(), z + 2, PL_BLUE);  // the carved bargeboard
  chimney(m, w.cx() + 2, w.cy(), h + 4, h + 12, BRICK_DARK);
  age(m, big ? 1121 : 1122);
  return m;
}

VoxelModel woodenChurch() {
  VoxelModel m(2 * T, 3 * T, 64);
  const W w{4, 3, 2 * T - 4, 3 * T - 6};
  logWalls(m, w, 14, LOG, LOG_D);
  m.box(w.cx() - 1, w.y1 - 1, 1, w.cx() + 1, w.y1, 8, WOOD_DARK);
  gableY(m, w, 14, TIN, TIN_D, LOG_D, 2, 1);
  for (int cy : {w.y0 + 5, w.y1 - 6}) {  // two drums with onion domes
    cylinder(m, w.cx(), cy, 3.0f, 20, 28, LOG);
    onion(m, w.cx(), cy, 28, 3.8f, cy == w.y0 + 5 ? COPPER : SIGN_GOLD, LOG_D);
  }
  m.box(w.cx() - 2, w.y1, 0, w.cx() + 2, 3 * T - 2, 12, LOG);  // the porch tower
  pyramid(m, w.cx() - 3, w.y1 - 1, w.cx() + 3, 3 * T - 1, 12, TIN, TIN_D, 3);
  age(m, 1131);
  return m;
}

VoxelModel kolkhozBarn() {
  VoxelModel m(4 * T, 2 * T, 32);
  const W w{1, 3, 4 * T - 1, 2 * T - 3};
  m.box(w.x0, w.y0, 0, w.x1, w.y1, 11, WOOD);
  for (int x = w.x0; x < w.x1; x += 3) m.box(x, w.y0, 0, x + 1, w.y1, 11, WOOD_DARK);
  for (int x = w.x0 + 6; x + 6 < w.x1; x += 14) m.box(x, w.y1 - 1, 0, x + 6, w.y1, 9, WOOD_DARK);
  gableX(m, w, 11, THATCH, THATCH_D, WOOD, 1, 2);
  age(m, 1141, 22);
  return m;
}

VoxelModel woodenStore() {
  VoxelModel m(2 * T, 2 * T, 30);
  const W w{2, 4, 2 * T - 2, 2 * T - 5};
  logWalls(m, w, 10, WOOD, WOOD_DARK);
  m.box(w.x0 + 2, w.y1 - 1, 2, w.x1 - 6, w.y1, 7, GLASS_SHOP);
  m.box(w.x1 - 5, w.y1 - 1, 1, w.x1 - 3, w.y1, 7, WOOD_DARK);
  m.box(w.x0 + 1, w.y1, 10, w.x1 - 1, w.y1 + 1, 13, SIGN_BOARD);
  porch(m, w.x0 + 1, w.x1 - 1, w.y1, 3, 9, LOG_D, TIN_D);
  gableX(m, w, 10, TIN, TIN_D, WOOD, 2, 1);
  age(m, 1151);
  return m;
}

VoxelModel eastTownHouse() {
  VoxelModel m(2 * T, 2 * T, 36);
  const W w{1, 3, 2 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = PL_BLUE;
  f.plinth = STONE_D;
  f.sill = WHITEWASH;
  walls(m, w, f);
  for (int x = w.x0; x < w.x1; x += 4) m.box(x, w.y1 - 1, 0, x + 1, w.y1, 16, WHITEWASH);  // pilasters
  hip(m, w, 16, TIN, TIN_D);
  chimney(m, w.x0 + 3, w.cy(), 18, 26);
  age(m, 1161);
  return m;
}

VoxelModel merchantHouse() {
  VoxelModel m(3 * T, 2 * T, 36);
  const W w{1, 3, 3 * T - 1, 2 * T - 4};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = BRICK;
  f.plinth = STONE_D;
  f.door = -2;
  walls(m, w, f);
  shopFront(m, w.x0 + 2, w.cx(), w.y1 - 1, SIGN_BOARD, SIGN_BOARD, SIGN_GOLD);
  m.box(w.cx() + 2, w.y1 - 1, 1, w.cx() + 4, w.y1, 7, WOOD_DARK);
  logWalls(m, {w.x0, w.y0, w.x1, w.y1}, 8, LOG, LOG_D, 9);
  paintedWindows(m, w, 11, PL_GREEN);
  gableX(m, w, 17, TIN, TIN_D, LOG, 2, 1);
  chimney(m, w.x0 + 4, w.cy(), 20, 30);
  age(m, 1171);
  return m;
}

VoxelModel bathhouse() {
  VoxelModel m(T, T, 20);
  const W w{2, 2, T - 2, T - 2};
  logWalls(m, w, 7, LOG_D, LOG);
  m.box(w.cx(), w.y1 - 1, 1, w.cx() + 2, w.y1, 5, WOOD_DARK);
  gableX(m, w, 7, THATCH, THATCH_D, LOG_D, 1, 1);
  chimney(m, w.x0 + 1, w.y0 + 1, 7, 14, STONE_D);
  return m;
}

// ---------------------------------------------------------------------------
// The Mediterranean and North Africa
// ---------------------------------------------------------------------------
VoxelModel courtyardHouse() {
  VoxelModel m(3 * T, 3 * T, 26);
  const W w{2, 2, 3 * T - 2, 3 * T - 2};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = WHITEWASH;
  f.plinth = SAND_ROCK_DARK;
  f.winW = 1;
  f.winH = 2;
  f.pitch = 6;
  f.doorColour = SHUTTER_BLUE;
  walls(m, w, f);
  m.box(w.x0 + 7, w.y0 + 7, 0, w.x1 - 7, w.y1 - 7, 12, 0);  // the court in the middle
  m.box(w.x0 + 7, w.y0 + 7, 0, w.x1 - 7, w.y1 - 7, 1, TERRACOTTA);
  for (int z = 9; z < 11; ++z)  // the roof terraces' parapets
    for (int y = w.y0; y < w.y1; ++y)
      for (int x = w.x0; x < w.x1; ++x)
        if (m.get(x, y, 8) && (x == w.x0 || x == w.x1 - 1 || y == w.y0 || y == w.y1 - 1 || x == w.x0 + 6 || x == w.x1 - 7 ||
                               y == w.y0 + 6 || y == w.y1 - 7))
          m.set(x, y, z, WHITEWASH_D);
  cylinder(m, w.cx(), w.cy(), 2.0f, 1, 9, PALM_TRUNK);  // a palm in the court
  m.ellipsoid(w.cx(), w.cy(), 11, 4, 4, 2, PALM);
  m.box(w.x1 - 6, w.y0 + 1, 9, w.x1 - 2, w.y0 + 5, 13, WHITEWASH);  // a room on the roof
  age(m, 1181, 10);
  return m;
}

VoxelModel whitewashHouse() {
  VoxelModel m(2 * T, 2 * T, 28);
  const W w{3, 3, 2 * T - 3, 2 * T - 5};
  Face f;
  f.storeys = 2;
  f.sh = 7;
  f.wall = WHITEWASH;
  f.plinth = SAND_ROCK_DARK;
  f.winW = 1;
  f.winH = 2;
  f.shutter = SHUTTER_BLUE;
  f.doorColour = SHUTTER_BLUE;
  walls(m, w, f);
  flat(m, w, 14, WHITEWASH_D, 2, SAND_ROCK);
  m.box(w.x0 + 1, w.y1, 7, w.x0 + 7, w.y1 + 2, 8, WOOD);  // a little balcony
  m.box(w.x0 + 1, w.y1 + 1, 8, w.x0 + 7, w.y1 + 2, 10, IRON);
  m.box(w.x1 - 3, w.y0 + 1, 15, w.x1 - 1, w.y0 + 3, 19, WHITEWASH);  // the stair head
  age(m, 1191, 10);
  return m;
}

VoxelModel mosque() {
  VoxelModel m(3 * T, 3 * T, 66);
  const W w{4, 4, 3 * T - 4, 3 * T - 4};
  Face f;
  f.storeys = 1;
  f.sh = 12;
  f.wall = WHITEWASH;
  f.plinth = SAND_ROCK_DARK;
  f.winW = 2;
  f.winH = 5;
  f.pitch = 6;
  f.doorColour = SHUTTER_GREEN;
  walls(m, w, f);
  flat(m, w, 12, WHITEWASH_D, 1, SAND_ROCK);
  for (int z = 0; z < 9; ++z) cylinder(m, w.cx(), w.cy(), 8.0f * std::sqrt(1.0f - (z / 9.0f) * (z / 9.0f)), 13 + z, 14 + z, WHITEWASH);  // the dome
  const int mx = w.x1 - 2, my = w.y1 - 2;  // the minaret on the front corner
  m.box(mx - 2, my - 2, 0, mx + 3, my + 3, 44, WHITEWASH);
  m.box(mx - 3, my - 3, 38, mx + 4, my + 4, 39, WHITEWASH_D);  // the gallery
  m.box(mx - 1, my - 1, 44, mx + 2, my + 2, 50, WHITEWASH);
  cone(m, mx + 0.5f, my + 0.5f, 2.6f, 50, 8, COPPER, COPPER_D);
  m.box(mx, my + 2, 30, mx + 1, my + 3, 34, WINDOW);
  arcade(m, w.x0, w.x1 - 6, w.y1, 3, 8, WHITEWASH);
  age(m, 1201, 8);
  return m;
}

VoxelModel soukShop() {
  VoxelModel m(T, 2 * T, 28);
  const W w{0, 2, T, 2 * T - 5};
  Face f;
  f.storeys = 2;
  f.sh = 7;
  f.wall = SAND_ROCK;
  f.plinth = SAND_ROCK_DARK;
  f.winW = 1;
  f.winH = 2;
  f.sides = 3;
  f.door = -2;
  walls(m, w, f);
  m.box(1, w.y1 - 1, 1, T - 1, w.y1, 6, 0);  // the open shop front
  m.box(2, w.y1 - 3, 0, T - 2, w.y1 - 1, 2, WOOD);  // the counter
  for (int x = 2; x < T - 2; x += 2) m.set(x, w.y1 - 2, 2, x % 4 ? FLOWER_YELLOW : TERRACOTTA);
  awning(m, 0, T, w.y1, 7, CANVAS, AWNING_RED, 4);
  flat(m, w, 14, SAND_ROCK_DARK, 1, SAND_ROCK);
  age(m, 1211, 10);
  return m;
}

VoxelModel colonialOffice() {
  VoxelModel m(3 * T, 2 * T, 34);
  const W w{1, 2, 3 * T - 1, 2 * T - 6};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = PL_OCHRE;
  f.plinth = SAND_ROCK_DARK;
  f.shutter = SHUTTER_GREEN;
  walls(m, w, f);
  arcade(m, w.x0, w.x1, w.y1, 3, 8, PL_CREAM);  // the shaded gallery in front
  m.box(w.x0, w.y1, 8, w.x1, w.y1 + 3, 9, PL_CREAM_D);
  hip(m, w, 16, TILE_ROOF, TILE_ROOF_DARK, 1, 2);
  m.box(w.cx(), w.cy(), 20, w.cx() + 1, w.cy() + 1, 30, IRON);  // the flagstaff (no flag)
  age(m, 1221, 10);
  return m;
}

VoxelModel olivePress() {
  VoxelModel m(2 * T, 2 * T, 24);
  const W w{2, 3, 2 * T - 2, 2 * T - 5};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = SAND_ROCK;
  f.plinth = SAND_ROCK_DARK;
  f.winW = 1;
  f.winH = 2;
  walls(m, w, f);
  speckle(m, SAND_ROCK, SAND_ROCK_DARK, STONE_L, 1231, 20, 10);
  gableX(m, w, 9, TILE_ROOF, TILE_ROOF_DARK, SAND_ROCK, 1, 1);
  cylinder(m, w.x1 + 1, w.y1 + 2, 2.5f, 0, 2, STONE);  // the millstone in the yard
  for (int x = w.x0; x < w.x0 + 8; x += 3) {  // jars
    cylinder(m, x + 1, w.y1 + 2, 1.2f, 0, 3, TERRACOTTA);
  }
  age(m, 1232, 10);
  return m;
}

VoxelModel caravanserai() {
  VoxelModel m(4 * T, 3 * T, 30);
  const W w{1, 1, 4 * T - 1, 3 * T - 1};
  m.box(w.x0, w.y0, 0, w.x1, w.y1, 12, SAND_ROCK);
  m.box(w.x0 + 6, w.y0 + 6, 0, w.x1 - 6, w.y1 - 6, 14, 0);  // the great court
  m.box(w.x0 + 6, w.y0 + 6, 0, w.x1 - 6, w.y1 - 6, 1, SAND_ROCK_DARK);
  m.box(w.cx() - 3, w.y1 - 6, 0, w.cx() + 3, w.y1, 10, 0);  // the gate
  m.box(w.cx() - 5, w.y1 - 2, 0, w.cx() + 5, w.y1, 16, SAND_ROCK);
  m.box(w.cx() - 2, w.y1 - 2, 0, w.cx() + 2, w.y1, 10, 0);
  for (int x = w.x0; x < w.x1; x += 2) m.set(x, w.y0, 12, SAND_ROCK_DARK), m.set(x, w.y1 - 1, 12, SAND_ROCK_DARK);  // crenels
  for (int y = w.y0; y < w.y1; y += 2) m.set(w.x0, y, 12, SAND_ROCK_DARK), m.set(w.x1 - 1, y, 12, SAND_ROCK_DARK);
  arcade(m, w.x0 + 6, w.x1 - 6, w.y0 + 6, 3, 8, SAND_ROCK_DARK);
  cylinder(m, w.cx(), w.cy(), 2.0f, 1, 3, STONE);  // the well
  age(m, 1241, 12);
  return m;
}

// ---------------------------------------------------------------------------
// The tropics
// ---------------------------------------------------------------------------
VoxelModel colonialBungalow() {
  VoxelModel m(2 * T, 2 * T, 28);
  const W w{5, 5, 2 * T - 5, 2 * T - 5};
  Face f;
  f.storeys = 1;
  f.sh = 8;
  f.wall = WHITEWASH;
  f.plinth = WOOD_DARK;
  f.shutter = SHUTTER_GREEN;
  f.z0 = 3;
  walls(m, w, f);
  stilts(m, {w.x0 - 3, w.y0 - 3, w.x1 + 3, w.y1 + 3}, 3, WOOD_DARK);
  veranda(m, w, 3, 8, WOOD, WOOD_DARK, TIN, TIN_D, 3);
  hip(m, w, 14, TIN, TIN_D, 1, 1);
  m.box(w.cx() - 1, w.y1 + 3, 0, w.cx() + 2, 2 * T, 3, WOOD);  // steps
  age(m, 1251);
  return m;
}

VoxelModel stiltLonghouse() {
  VoxelModel m(3 * T, 2 * T, 34);
  const W w{2, 4, 3 * T - 2, 2 * T - 4};
  stilts(m, w, 6, BAMBOO_D);
  m.box(w.x0, w.y0, 6, w.x1, w.y1, 7, BAMBOO_D);
  m.box(w.x0, w.y0, 7, w.x1, w.y1, 14, BAMBOO);
  for (int x = w.x0; x < w.x1; x += 2) m.box(x, w.y0, 7, x + 1, w.y1, 14, BAMBOO_D);
  m.box(w.x0, w.y0 + 1, 7, w.x1, w.y1 - 1, 14, BAMBOO);
  for (int x = w.x0 + 4; x < w.x1 - 3; x += 7) m.box(x, w.y1 - 1, 9, x + 2, w.y1, 12, 0);
  for (int i = 0; i < 9; ++i)  // a deep palm-thatch roof, the ends swept up
    m.box(w.x0 - 2 - (i < 2 ? 1 : 0), w.y0 - 2 + i, 14 + i * 2, w.x1 + 2 + (i < 2 ? 1 : 0), w.y1 + 2 - i, 16 + i * 2, i % 2 ? NIPA : THATCH_D);
  m.box(w.cx() - 1, w.y1, 0, w.cx() + 1, w.y1 + 3, 7, BAMBOO_D);  // the ladder
  age(m, 1261, 12);
  return m;
}

VoxelModel plantationHouse() {
  VoxelModel m(3 * T, 3 * T, 40);
  const W w{6, 6, 3 * T - 6, 3 * T - 6};
  Face f;
  f.storeys = 2;
  f.sh = 8;
  f.wall = WHITEWASH;
  f.plinth = STONE_D;
  f.shutter = SHUTTER_GREEN;
  f.winH = 4;
  walls(m, w, f);
  veranda(m, w, 4, 8, WHITEWASH_D, WOOD_DARK, TIN, TIN_D, 0);
  veranda(m, w, 4, 7, WHITEWASH_D, WOOD, TIN, TIN_D, 8);
  hip(m, w, 16, TIN, TIN_D, 1, 2);
  age(m, 1271);
  return m;
}

VoxelModel missionChurch() {
  VoxelModel m(2 * T, 3 * T, 46);
  const W w{4, 3, 2 * T - 4, 3 * T - 6};
  Face f;
  f.storeys = 1;
  f.sh = 11;
  f.wall = WHITEWASH;
  f.plinth = WOOD_DARK;
  f.sides = 12;
  f.winH = 6;
  walls(m, w, f);
  gableY(m, w, 11, TIN, TIN_D, WHITEWASH, 2, 1);
  m.box(w.cx() - 2, w.y1 - 2, 0, w.cx() + 2, w.y1 + 2, 26, WHITEWASH);  // the bell tower over the door
  m.box(w.cx() - 1, w.y1 - 1, 20, w.cx() + 1, w.y1 + 2, 24, 0);
  pyramid(m, w.cx() - 3, w.y1 - 3, w.cx() + 3, w.y1 + 3, 26, TIN, TIN_D, 3);
  m.box(w.cx(), w.y1, 36, w.cx() + 1, w.y1 + 1, 41, WOOD_DARK);
  m.box(w.cx() - 1, w.y1, 39, w.cx() + 2, w.y1 + 1, 40, WOOD_DARK);
  age(m, 1281, 10);
  return m;
}

VoxelModel tradingPost() {
  VoxelModel m(2 * T, 2 * T, 28);
  const W w{2, 4, 2 * T - 2, 2 * T - 6};
  Face f;
  f.storeys = 1;
  f.sh = 9;
  f.wall = WOOD;
  f.plinth = WOOD_DARK;
  f.z0 = 2;
  f.door = -2;
  walls(m, w, f);
  stilts(m, w, 2, WOOD_DARK);
  m.box(w.x0 + 2, w.y1 - 1, 4, w.x1 - 4, w.y1, 9, 0);  // the open counter
  porch(m, w.x0, w.x1, w.y1, 3, 10, WOOD_DARK, TIN_D);
  gableX(m, w, 11, TIN, TIN_D, WOOD, 1, 1);
  m.box(w.x0 + 1, w.y1 + 1, 0, w.x0 + 5, w.y1 + 3, 3, WOOD);  // crates
  age(m, 1291);
  return m;
}

// ---------------------------------------------------------------------------
// The city
// ---------------------------------------------------------------------------
VoxelModel tallApartment() {
  VoxelModel m(2 * T, 2 * T, 58);
  const W w{1, 1, 2 * T - 1, 2 * T - 3};
  Face f;
  f.storeys = 5;
  f.wall = PL_OCHRE;
  f.ground = STONE;
  f.flowers = FLOWER_RED;
  f.door = -2;
  walls(m, w, f);
  shopFront(m, w.x0 + 1, w.x1 - 1, w.y1 - 1, SIGN_BOARD, SIGN_BOARD, SIGN_GOLD, w.cx() - 1);
  balconies(m, w.x0 + 2, w.x1 - 2, w.y1, 0, f.sh, f.storeys, 9);
  m.box(w.x0 - 1, w.y0 - 1, 35, w.x1 + 1, w.y1 + 1, 36, STONE_D);
  mansard(m, w, 36, SLATE, SLATE_D);
  for (int x : {w.x0 + 2, w.x1 - 4}) chimney(m, x, w.cy(), 40, 48);
  age(m, 1301);
  return m;
}

VoxelModel officeBlock() {
  VoxelModel m(3 * T, 3 * T, 60);
  const W w{1, 1, 3 * T - 1, 3 * T - 3};
  Face f;
  f.storeys = 5;
  f.sh = 8;
  f.wall = STONE_L;
  f.plinth = STONE_D;
  f.sill = STONE;
  f.winH = 4;
  walls(m, w, f);
  for (int x = w.x0; x < w.x1; x += 5) m.box(x, w.y1 - 1, 0, x + 1, w.y1, 40, STONE);  // pilasters
  porch(m, w.cx() - 4, w.cx() + 4, w.y1, 2, 9, STONE, STONE_D);
  flat(m, w, 40, STONE, 2, SLATE_D);
  m.box(w.cx() - 4, w.cy() - 4, 41, w.cx() + 4, w.cy() + 4, 48, STONE_L);
  age(m, 1311, 8);
  return m;
}

VoxelModel departmentStore() {
  VoxelModel m(3 * T, 3 * T, 52);
  const W w{1, 1, 3 * T - 1, 3 * T - 4};
  Face f;
  f.storeys = 4;
  f.sh = 8;
  f.wall = PL_CREAM;
  f.ground = STONE;
  f.winW = 3;
  f.pitch = 5;
  f.door = -2;
  walls(m, w, f);
  shopFront(m, w.x0 + 1, w.x1 - 1, w.y1 - 1, SIGN_BOARD, SIGN_BOARD, SIGN_GOLD, w.cx() - 1);
  awning(m, w.x0 + 1, w.x1 - 1, w.y1, 8, AWNING_BLUE, AWNING_WHITE, 3);
  m.box(w.x0 + 4, w.y1 - 1, 26, w.x1 - 4, w.y1 + 1, 31, SIGN_BOARD);
  for (int x = w.x0 + 6; x < w.x1 - 6; x += 2) m.set(x, w.y1, 28, SIGN_GOLD);
  flat(m, w, 32, PL_CREAM_D);
  for (int z = 0; z < 6; ++z) cylinder(m, w.x1 - 4, w.y1 - 4, 4.0f - z * 0.6f, 33 + z, 34 + z, COPPER);  // a corner dome
  age(m, 1321);
  return m;
}

// Shell-wrecked versions of a town house for the ruined city (the full damage states are 9.29's).
VoxelModel ruinOf(VoxelModel m, uint32_t seed) {
  auto bite = [&](float cx, float cy, float cz, float r, uint32_t s) {
    for (int z = 0; z < m.sizeZ(); ++z)
      for (int y = 0; y < m.sizeY(); ++y)
        for (int x = 0; x < m.sizeX(); ++x) {
          const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz;
          const float d = std::sqrt(dx * dx + dy * dy + dz * dz) + (hf(s, (z * 64 + y) * 64 + x) - 0.5f) * 2.4f;
          if (d < r) m.set(x, y, z, 0);
          else if (d < r + 1.3f && m.get(x, y, z)) m.set(x, y, z, SOOT);
        }
  };
  const float X = static_cast<float>(m.sizeX()), Y = static_cast<float>(m.sizeY()), Z = static_cast<float>(m.sizeZ());
  bite(X * (0.3f + hf(seed) * 0.4f), Y * 0.5f, Z * 0.95f, Z * 0.45f, seed);
  bite(X * hf(seed, 2), Y * 0.8f, Z * 0.5f, Z * 0.16f, seed + 1);
  // Rubble heaped against the walls.
  for (int y = 0; y < m.sizeY(); ++y)
    for (int x = 0; x < m.sizeX(); ++x) {
      const float k = hf(seed + 7, y * 97 + x);
      const int top = static_cast<int>(k * 3.0f + (m.get(x, y, 1) ? 0.0f : 1.0f));
      for (int z = 0; z < top; ++z)
        if (!m.get(x, y, z)) m.set(x, y, z, k < 0.3f ? BRICK_DARK : k < 0.6f ? PLASTER_DARK : STONE_D);
    }
  return m;
}

}  // namespace

const std::vector<TownModel>& townModels() {
  static const std::vector<TownModel> list = [] {
    std::vector<TownModel> v;
    auto add = [&](const char* name, std::function<VoxelModel()> f) { v.push_back({name, std::move(f)}); };
    // West European town houses and shops.
    add("narrow_plaster", [] { return narrowHouse(0, PL_CREAM, SHUTTER_GREEN, 701); });
    add("narrow_brick", [] { return narrowHouse(1, BRICK_RED, 0, 702); });
    add("narrow_timber", [] { return narrowHouse(2, PLASTER, 0, 703); });
    add("narrow_pink", [] { return narrowHouse(0, PL_PINK, SHUTTER_BLUE, 704); });
    add("shop_bakery", [] { return narrowShop(PL_CREAM, AWNING_YELLOW, AWNING_YELLOW, AWNING_WHITE, SIGN_BOARD, 711, 3); });
    add("shop_butcher", [] { return narrowShop(PL_GREY, AWNING_RED, AWNING_RED, AWNING_WHITE, AWNING_RED, 712); });
    add("shop_tailor", [] { return narrowShop(PL_OCHRE, SIGN_BOARD, AWNING_BLUE, AWNING_WHITE, SIGN_BOARD, 713, 2); });
    add("shop_pharmacy", [] { return narrowShop(PL_GREEN, SIGN_BOARD, 0, 0, SIGN_BOARD, 714, 4); });
    add("shop_books", [] { return narrowShop(BRICK, SHUTTER_RED, AWNING_GREEN, AWNING_GREEN, SHUTTER_RED, 715); });
    add("shop_barber", [] { return narrowShop(PL_BLUE, SIGN_BOARD, AWNING_RED, AWNING_WHITE, SIGN_BOARD, 716, 1); });
    add("shop_cobbler", [] { return narrowShop(PL_PINK, SHUTTER_BROWN, AWNING_GREEN, AWNING_YELLOW, SHUTTER_BROWN, 717, 3); });
    add("townhouse_ochre", [] { return townHouse(PL_OCHRE, 0, SHUTTER_GREEN, 0, 721); });
    add("townhouse_brick", [] { return townHouse(BRICK, 1, 0, 0, 722); });
    add("townhouse_pink", [] { return townHouse(PL_PINK, 2, SHUTTER_BLUE, FLOWER_RED, 723); });
    add("townhouse_shop", [] { return townHouse(PL_CREAM, 3, SHUTTER_BROWN, 0, 724, true); });
    add("townhouse_stone", [] { return stoneTownHouse(); });
    add("corner_house", [] { return cornerHouse(); });
    add("flats", [] { return apartmentBlock(); });
    add("suburban_villa", [] { return suburbanVilla(); });
    add("cottage_brick", [] { return cottage(0); });
    add("cottage_thatch", [] { return cottage(1); });
    add("cottage_timber", [] { return cottage(2); });
    add("farmhouse_brick", [] { return farmhouse(0); });
    add("farmhouse_timber", [] { return farmhouse(1); });
    add("grocer", [] { return bigShop(PL_CREAM, AWNING_GREEN, AWNING_WHITE, SIGN_BOARD, 731, 0); });
    add("cafe", [] { return bigShop(PL_OCHRE, AWNING_RED, AWNING_WHITE, SHUTTER_RED, 732, 1); });
    add("ironmonger", [] { return bigShop(BRICK, AWNING_BLUE, AWNING_BLUE, SIGN_BOARD, 733, 2); });
    add("village_store", [] { return bigShop(WOOD, 0, 0, SIGN_BOARD, 734, 3); });
    add("hotel", [] { return hotel(); });
    add("bank", [] { return bank(); });
    add("cinema", [] { return cinema(); });
    // Public buildings.
    add("police_station", [] { return policeStation(); });
    add("post_office_civil", [] { return postOffice(); });
    add("school_big", [] { return bigSchool(); });
    add("orphanage", [] { return orphanage(); });
    add("hospital", [] { return hospital(); });
    add("fire_station", [] { return fireStation(); });
    add("library", [] { return library(); });
    add("chapel", [] { return chapel(); });
    add("basilica", [] { return basilica(); });
    add("mortuary_chapel", [] { return mortuaryChapel(); });
    // Estates, parks and sports.
    add("bandstand", [] { return bandstand(); });
    add("gatehouse", [] { return gatehouse(); });
    add("chateau", [] { return chateau(); });
    add("stables", [] { return stables(); });
    add("orangery", [] { return glassHouse(3, true); });
    add("greenhouse", [] { return glassHouse(2, false); });
    add("gazebo", [] { return gazebo(); });
    add("clubhouse", [] { return clubhouse(); });
    add("grandstand", [] { return grandstand(); });
    // Industry and trades.
    add("factory_hall", [] { return factoryHall(); });
    add("chimney_stack", [] { return chimneyStack(); });
    add("sawmill", [] { return sawmill(); });
    add("brewery", [] { return brewery(); });
    add("watermill", [] { return watermill(); });
    add("smithy", [] { return smithy(); });
    add("garage", [] { return garage(); });
    add("long_warehouse", [] { return longWarehouse(); });
    add("gasometer", [] { return gasometer(); });
    add("coal_shed", [] { return openShed(2, TIN, TIN_D, SOOT, 1111); });
    add("goods_shed", [] { return goodsShed(); });
    add("signal_box", [] { return signalBox(); });
    // Farm buildings.
    add("big_barn", [] { return bigBarn(); });
    add("hay_barn", [] { return hayBarn(); });
    add("cowshed", [] { return farmShed(3, 0, 1121); });
    add("pigsty", [] { return farmShed(2, 1, 1122); });
    add("granary", [] { return farmShed(2, 2, 1123); });
    add("dovecote", [] { return dovecote(); });
    add("cart_shed", [] { return openShed(2, TILE_ROOF, TILE_ROOF_DARK, 0, 1124); });
    // Eastern Europe and the timber country.
    add("izba_painted", [] { return paintedIzba(false); });
    add("izba_big", [] { return paintedIzba(true); });
    add("wooden_church", [] { return woodenChurch(); });
    add("kolkhoz_barn", [] { return kolkhozBarn(); });
    add("wooden_store", [] { return woodenStore(); });
    add("townhouse_east", [] { return eastTownHouse(); });
    add("merchant_house", [] { return merchantHouse(); });
    add("bathhouse", [] { return bathhouse(); });
    // The Mediterranean and North Africa.
    add("courtyard_house", [] { return courtyardHouse(); });
    add("whitewash_house", [] { return whitewashHouse(); });
    add("mosque", [] { return mosque(); });
    add("souk_shop", [] { return soukShop(); });
    add("colonial_office", [] { return colonialOffice(); });
    add("olive_press", [] { return olivePress(); });
    add("caravanserai", [] { return caravanserai(); });
    // The tropics.
    add("bungalow", [] { return colonialBungalow(); });
    add("stilt_longhouse", [] { return stiltLonghouse(); });
    add("copra_shed", [] { return openShed(3, NIPA, THATCH_D, WHEAT_D, 1131); });
    add("mission_church", [] { return missionChurch(); });
    add("plantation_house", [] { return plantationHouse(); });
    add("trading_post", [] { return tradingPost(); });
    // The city.
    add("apartment_tall", [] { return tallApartment(); });
    add("office_block", [] { return officeBlock(); });
    add("department_store", [] { return departmentStore(); });
    add("apartment_ruin", [] { return ruinOf(tallApartment(), 1341); });
    add("narrow_ruin", [] { return ruinOf(narrowHouse(1, BRICK_RED, 0, 1342), 1343); });
    add("shop_ruin", [] { return ruinOf(townHouse(PL_CREAM, 3, 0, 0, 1344, true), 1345); });
    return v;
  }();
  return list;
}

}  // namespace pioneer::art
