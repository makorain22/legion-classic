// Pioneer Engine - 9.29's props: cars, vans, lorries, buses, a tram, motorbikes and horse carts of the period;
// what a battle leaves (rubble, craters, burnt trees); the stores of an army in the field (fuel, ammunition,
// tents, a field kitchen, a radio post, an aid station, supply dumps, road blocks, signposts, abandoned guns);
// and four more barriers (dragon's teeth, a farm wire fence, concertina wire, wattle hurdles).
//
// One voxel = 1/32 tile (15 cm), like the town set. Every model faces +X (a vehicle's bonnet, a gun's muzzle) and
// stands centred in its grid; a barrier piece is one tile long along X.
#include "expansion_models.hpp"

#include <algorithm>
#include <cmath>

#include "pioneer/core/rng.hpp"

namespace pioneer::art {

namespace {

float hf(uint32_t a, uint32_t b = 0) { return (hash32(a * 2654435761u ^ (b + 0x9e3779b9u)) & 0xFFFF) / 65535.0f; }

void rod(VoxelModel& m, float x0, float y0, float z0, float x1, float y1, float z1, float r, uint8_t c) {
  const float len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  const int steps = std::max(1, static_cast<int>(len * 3));
  const int ri = static_cast<int>(std::ceil(r));
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const float x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, z = z0 + (z1 - z0) * t;
    for (int dz = -ri; dz <= ri; ++dz)
      for (int dy = -ri; dy <= ri; ++dy)
        for (int dx = -ri; dx <= ri; ++dx)
          if (dx * dx + dy * dy + dz * dz <= r * r + 0.25f)
            m.set(static_cast<int>(std::floor(x)) + dx, static_cast<int>(std::floor(y)) + dy, static_cast<int>(std::floor(z)) + dz, c);
  }
}

// A wheel along Y: tyre, rim, hub.
void wheel(VoxelModel& m, float cx, float cz, float r, float y0, float y1, uint8_t rim = STEEL_DARK) {
  cylY(m, cx, cz, r, y0, y1, RUBBER);
  cylY(m, cx, cz, r * 0.55f, y0 - 0.01f, y1 + 0.01f, rim);
  cylY(m, cx, cz, 0.7f, y0 - 0.6f, y1 + 0.6f, CHROME);
}
// A spoked cart wheel (wooden, iron tyre), thin.
void cartWheel(VoxelModel& m, float cx, float cz, float r, float y) {
  for (int a = 0; a < 48; ++a) {
    const float t = a * 6.2831853f / 48;
    m.set(static_cast<int>(cx + std::cos(t) * r), static_cast<int>(y), static_cast<int>(cz + std::sin(t) * r), IRON);
  }
  for (int s = 0; s < 6; ++s) {
    const float t = s * 6.2831853f / 6;
    rod(m, cx, y, cz, cx + std::cos(t) * (r - 0.7f), y, cz + std::sin(t) * (r - 0.7f), 0.3f, WOOD_DARK);
  }
  m.box(static_cast<int>(cx) - 1, static_cast<int>(y) - 1, static_cast<int>(cz) - 1, static_cast<int>(cx) + 1, static_cast<int>(y) + 2,
        static_cast<int>(cz) + 1, WOOD_DARK);
}

// A horse, facing +X, standing at (x, y) (hooves), about 2.4 m long and 1.6 m at the withers.
void horse(VoxelModel& m, float x, float y, uint8_t coat, bool grazing = false) {
  const int ix = static_cast<int>(x), iy = static_cast<int>(y);
  for (int lx : {ix - 6, ix - 5, ix + 4, ix + 5}) {  // legs
    const int ly = lx < ix ? iy : iy + 1;
    m.box(lx, ly, 0, lx + 1, ly + 1, 6, coat);
    m.set(lx, ly, 0, MANE);  // hooves
  }
  m.box(ix - 7, iy - 1, 6, ix + 7, iy + 3, 11, coat);   // the body
  m.box(ix - 6, iy - 1, 11, ix + 6, iy + 3, 12, coat);
  m.box(ix - 8, iy, 8, ix - 7, iy + 2, 11, MANE);        // the tail
  m.box(ix - 9, iy, 5, ix - 8, iy + 2, 9, MANE);
  if (grazing) {
    m.box(ix + 6, iy, 5, ix + 9, iy + 2, 10, coat);      // the neck down
    m.box(ix + 8, iy, 2, ix + 11, iy + 2, 5, coat);      // the head at the grass
  } else {
    m.box(ix + 6, iy, 10, ix + 9, iy + 2, 15, coat);     // the neck up
    m.box(ix + 8, iy, 15, ix + 12, iy + 2, 17, coat);    // the head
    m.box(ix + 6, iy, 13, ix + 8, iy + 2, 16, MANE);     // the mane
    m.box(ix + 6, iy - 1, 10, ix + 9, iy + 3, 11, LEATHER);  // the collar
  }
}

// A box body with rounded top edges.
void body(VoxelModel& m, int x0, int y0, int z0, int x1, int y1, int z1, uint8_t c) {
  m.box(x0, y0, z0, x1, y1, z1, c);
  for (int x = x0; x < x1; ++x) {
    m.set(x, y0, z1 - 1, 0);
    m.set(x, y1 - 1, z1 - 1, 0);
  }
}
// Windows along both sides of a body between x0 and x1 at z0..z1, `pitch` apart.
void windows(VoxelModel& m, int x0, int x1, int y0, int y1, int z0, int z1, int w, int pitch, uint8_t glass = GLASS) {
  for (int x = x0; x + w <= x1; x += pitch)
    for (int y : {y0, y1 - 1}) m.box(x, y, z0, x + w, y + 1, z1, glass);
}

// --- Civilian vehicles ---------------------------------------------------------------------------------------------
// A car of the thirties: long bonnet, separate mudguards and running boards, the spare wheel on the back.
VoxelModel car(int v) {
  static const uint8_t paints[4] = {CAR_BLACK, CAR_MAROON, CAR_GREEN, CAR_CREAM};
  const uint8_t p = paints[v % 4];
  VoxelModel m(32, 14, 12);
  const int y0 = 2, y1 = 12;
  m.box(3, y0 + 1, 2, 29, y1 - 1, 4, CAR_BLACK);                // chassis and floor
  body(m, 17, y0 + 2, 4, 29, y1 - 2, 7, p);                       // the bonnet
  m.box(28, y0 + 3, 4, 30, y1 - 3, 7, CHROME);                    // the radiator grille
  for (int y : {y0 + 2, y1 - 3}) m.box(29, y, 6, 30, y + 1, 7, LAMP);  // headlamps
  body(m, 5, y0 + 1, 4, 18, y1 - 1, 10, p);                       // the saloon body
  if (v == 3) m.box(6, y0 + 1, 9, 18, y1 - 1, 10, CANVAS_DARK);   // a soft top
  windows(m, 8, 17, y0 + 1, y1 - 1, 7, 9, 3, 4);
  m.box(16, y0 + 2, 7, 17, y1 - 2, 9, GLASS);                    // the windscreen
  for (int y : {y0, y1 - 1}) m.box(6, y, 3, 27, y + 1, 4, CAR_BLACK);  // running boards and mudguards
  for (int x : {7, 24}) {
    wheel(m, x, 2.4f, 2.4f, y0 - 0.5f, y0 + 1.5f);
    wheel(m, x, 2.4f, 2.4f, y1 - 1.5f, y1 + 0.5f);
    for (int y : {y0, y1 - 1}) m.box(x - 3, y, 4, x + 3, y + 1, 5, p);  // the mudguard over it
  }
  cylX(m, 2, 4, 7, 6, 2.4f, RUBBER);  // the spare wheel
  if (v == 4) {
    // Burnt out: the paint gone to rust and soot, the glass and the tyres burnt away, sitting on its rims.
    VoxelModel b(m.sizeX(), m.sizeY(), m.sizeZ());
    for (int z = 0; z < m.sizeZ(); ++z)
      for (int y = 0; y < m.sizeY(); ++y)
        for (int x = 0; x < m.sizeX(); ++x) {
          const uint8_t c = m.get(x, y, z);
          if (!c || c == GLASS || c == RUBBER || c == LAMP) continue;
          const float n = hf(static_cast<uint32_t>((z * 14 + y) * 32 + x), 44);
          b.set(x, y, z - (z > 0 ? 1 : 0), c == CHROME ? STEEL_DARK : n < 0.45f ? RUST : n < 0.8f ? CHARRED : CHARRED_L);
        }
    return b;
  }
  return m;
}

// A delivery van: a cab and a tall box behind, the trader's name painted on the side.
VoxelModel van(int v) {
  const uint8_t p = v ? CAR_GREEN : CAR_BLUE;
  VoxelModel m(34, 16, 16);
  const int y0 = 2, y1 = 14;
  m.box(3, y0 + 1, 2, 31, y1 - 1, 4, CAR_BLACK);
  body(m, 23, y0 + 2, 4, 31, y1 - 2, 8, p);
  m.box(30, y0 + 3, 4, 32, y1 - 3, 8, CHROME);
  body(m, 17, y0 + 1, 4, 24, y1 - 1, 12, p);
  m.box(23, y0 + 2, 8, 24, y1 - 2, 11, GLASS);
  windows(m, 18, 22, y0 + 1, y1 - 1, 8, 11, 3, 4);
  body(m, 3, y0 + 1, 4, 17, y1 - 1, 14, v ? CAR_CREAM : p);       // the box
  m.box(5, y0, 9, 15, y0 + 1, 11, v ? PAINT_RED : SIGN_GOLD);      // the trader's name
  m.box(5, y1 - 1, 9, 15, y1, 11, v ? PAINT_RED : SIGN_GOLD);
  for (int x : {8, 26}) {
    wheel(m, x, 2.6f, 2.6f, y0 - 0.5f, y0 + 1.5f);
    wheel(m, x, 2.6f, 2.6f, y1 - 1.5f, y1 + 0.5f);
  }
  return m;
}

// A civilian lorry: a flatbed with crates, or a tipper with a load of gravel.
VoxelModel lorry(int v) {
  VoxelModel m(44, 18, 18);
  const int y0 = 2, y1 = 16;
  m.box(3, y0 + 2, 3, 41, y1 - 2, 5, CAR_BLACK);
  body(m, 32, y0 + 3, 5, 41, y1 - 3, 10, CAR_MAROON);
  m.box(40, y0 + 4, 5, 42, y1 - 4, 10, CHROME);
  body(m, 26, y0 + 1, 5, 33, y1 - 1, 14, CAR_MAROON);
  m.box(32, y0 + 2, 10, 33, y1 - 2, 13, GLASS);
  windows(m, 27, 31, y0 + 1, y1 - 1, 10, 13, 3, 4);
  if (v == 0) {
    m.box(3, y0, 5, 26, y1, 6, WOOD);                               // the bed
    for (int y : {y0, y1 - 1}) m.box(3, y, 6, 26, y + 1, 8, WOOD_DARK);
    for (int i = 0; i < 5; ++i) m.box(5 + i * 4, y0 + 2 + (i % 2) * 5, 6, 8 + i * 4, y0 + 6 + (i % 2) * 5, 9 + (i % 3), WOOD);
  } else {
    m.box(4, y0, 5, 26, y1, 12, CAR_GREY);                          // the tipper body
    m.box(5, y0 + 1, 6, 25, y1 - 1, 12, 0);
    for (int y = y0 + 1; y < y1 - 1; ++y)
      for (int x = 5; x < 25; ++x) {
        const int h = 9 + static_cast<int>(2.5f * std::sin((x - 5) * 0.16f) + hf(static_cast<uint32_t>(x * 31 + y)) * 1.5f);
        m.box(x, y, 6, x + 1, y + 1, h, hf(static_cast<uint32_t>(x + y * 7), 3) < 0.5f ? BALLAST : BALLAST_D);
      }
  }
  for (int x : {9, 17, 35}) {
    wheel(m, x, 3.0f, 3.0f, y0 - 0.5f, y0 + 1.5f);
    wheel(m, x, 3.0f, 3.0f, y1 - 1.5f, y1 + 0.5f);
  }
  return m;
}

// A motor bus (single deck; v 1 a country bus with luggage on the roof).
VoxelModel bus(int v) {
  const uint8_t p = v ? CAR_GREEN : CAR_RED;
  VoxelModel m(68, 18, 22);
  const int y0 = 1, y1 = 17;
  m.box(3, y0 + 1, 2, 65, y1 - 1, 4, CAR_BLACK);
  body(m, 58, y0 + 3, 4, 66, y1 - 3, 10, p);                       // the bonnet
  m.box(65, y0 + 4, 4, 67, y1 - 4, 10, CHROME);
  body(m, 3, y0, 4, 59, y1, 19, p);
  m.box(3, y0, 4, 59, y1, 7, CAR_CREAM);                           // the cream band below the windows
  windows(m, 6, 57, y0, y1, 10, 15, 5, 7);
  m.box(58, y0 + 1, 10, 59, y1 - 1, 15, GLASS);                    // the windscreen
  m.box(52, y1 - 1, 4, 56, y1, 15, WOOD_DARK);                     // the door
  if (v == 1) {
    m.box(10, y0 + 2, 19, 52, y1 - 2, 20, IRON);                   // the roof rack and its luggage
    for (int i = 0; i < 6; ++i) m.box(12 + i * 6, y0 + 4, 20, 16 + i * 6, y1 - 4 - (i % 2) * 3, 22 - (i % 2), i % 2 ? LEATHER : CANVAS);
  }
  for (int x : {12, 50}) {
    wheel(m, x, 3.0f, 3.0f, y0 - 0.4f, y0 + 1.6f);
    wheel(m, x, 3.0f, 3.0f, y1 - 1.6f, y1 + 0.4f);
  }
  return m;
}

// A tram: two platforms, a long saloon, the trolley pole up to the wire.
VoxelModel tram(int) {
  VoxelModel m(76, 16, 34);
  const int y0 = 1, y1 = 15;
  m.box(6, y0 + 2, 1, 70, y1 - 2, 4, CAR_BLACK);                   // underframe and bogies
  for (int x : {14, 60}) m.box(x - 5, y0 + 2, 0, x + 5, y1 - 2, 2, STEEL_DARK);
  body(m, 2, y0, 4, 74, y1, 20, CAR_RED);
  m.box(2, y0, 4, 74, y1, 8, CAR_CREAM);
  windows(m, 10, 66, y0, y1, 11, 17, 5, 6);
  for (int x : {2, 72}) m.box(x, y0 + 1, 10, x + 2, y1 - 1, 17, GLASS);  // the ends
  m.box(4, y0 + 2, 20, 72, y1 - 2, 21, CAR_GREY);                 // the clerestory roof
  rod(m, 38, 8, 21, 20, 8, 33, 0.5f, IRON);                        // the trolley pole
  return m;
}

// A motorbike (v 1 with a sidecar).
VoxelModel motorbike(int v) {
  VoxelModel m(16, 12, 10);
  const int y = 4;
  wheel(m, 3, 2.2f, 2.2f, y, y + 1);
  wheel(m, 13, 2.2f, 2.2f, y, y + 1);
  rod(m, 3, y, 2, 8, y, 4, 0.5f, CAR_BLACK);
  m.box(6, y, 3, 11, y + 1, 5, CAR_BLACK);                         // engine and tank
  m.box(8, y, 5, 11, y + 1, 6, CAR_MAROON);
  m.box(5, y, 5, 7, y + 1, 6, LEATHER);                             // the saddle
  rod(m, 12, y, 3, 12, y, 7, 0.4f, CHROME);                        // forks and handlebars
  m.box(12, y - 1, 7, 13, y + 2, 8, CHROME);
  if (v == 1) {
    m.box(4, y + 2, 2, 12, y + 6, 5, CAR_MAROON);                  // the sidecar
    m.box(5, y + 3, 4, 10, y + 5, 5, 0);
    wheel(m, 8, 1.8f, 1.8f, y + 6, y + 7);
  }
  return m;
}

// A horse and cart: a two-wheeled farm cart in its shafts, or a four-wheeled wagon with a pair.
VoxelModel horseCart(int v) {
  VoxelModel m(56, 18, 20);
  if (v == 0) {
    m.box(6, 4, 6, 22, 14, 7, WOOD);                               // the cart bed and sides
    for (int y : {4, 13}) m.box(6, y, 7, 22, y + 1, 10, WOOD_DARK);
    m.box(6, 4, 7, 7, 14, 10, WOOD_DARK);
    for (int y : {3, 14}) cartWheel(m, 14, 5.0f, 5.0f, y);
    rod(m, 22, 6, 6, 34, 6, 9, 0.4f, WOOD_DARK);                   // the shafts
    rod(m, 22, 12, 6, 34, 12, 9, 0.4f, WOOD_DARK);
    m.box(8, 5, 7, 18, 13, 9, DRY_GRASS);                          // a load of hay
    horse(m, 40, 8, HORSE);
  } else {
    m.box(4, 3, 7, 30, 15, 8, WOOD);
    for (int y : {3, 14}) m.box(4, y, 8, 30, y + 1, 11, WOOD_DARK);
    for (int x : {9, 25})
      for (int y : {2, 15}) cartWheel(m, x, 4.0f, 4.0f, y);
    for (int i = 0; i < 4; ++i) m.box(6 + i * 6, 5, 8, 10 + i * 6, 13, 10 + (i % 2), i % 2 ? WOOD : SANDBAG);
    rod(m, 30, 9, 6, 38, 9, 8, 0.4f, WOOD_DARK);                   // the pole
    horse(m, 45, 5, HORSE_D);
    horse(m, 45, 11, HORSE_GREY);
  }
  return m;
}

// --- What a battle leaves -------------------------------------------------------------------------------------------
// A heap of rubble from a fallen wall: bricks, stone or both, a beam or two.
VoxelModel rubblePile(int v) {
  VoxelModel m(40, 40, 12);
  const uint8_t a = v == 0 ? BRICK_RED : v == 1 ? STONE : PLASTER, b = v == 0 ? BRICK_RED_D : v == 1 ? STONE_D : BRICK;
  for (int y = 0; y < 40; ++y)
    for (int x = 0; x < 40; ++x) {
      const float dx = (x + 0.5f - 20) / 17, dy = (y + 0.5f - 20) / 13;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= 1) continue;
      const float n = fbm2(x * 0.18f, y * 0.18f, 400u + static_cast<uint32_t>(v));
      const int h = static_cast<int>(10.0f * std::pow(1 - d2, 0.8f) * (0.6f + n * 0.8f));
      for (int z = 0; z < h; ++z) {
        const float k = hf(static_cast<uint32_t>((z * 40 + y) * 40 + x), static_cast<uint32_t>(v));
        m.set(x, y, z, k < 0.55f ? a : k < 0.8f ? b : k < 0.9f ? ASH : k < 0.95f ? ASH_D : CHARRED_L);
      }
    }
  rod(m, 6, 14, 3, 30, 22, 8, 0.6f, CHARRED);
  if (v != 1) rod(m, 26, 8, 2, 14, 30, 6, 0.6f, WOOD_DARK);
  return m;
}

// A shell or bomb crater: a ring of thrown-up earth round a dark hollow (v 1 has water standing in it).
VoxelModel bombCrater(int v) {
  VoxelModel m(56, 56, 6);
  for (int y = 0; y < 56; ++y)
    for (int x = 0; x < 56; ++x) {
      const float d = std::hypot(x + 0.5f - 28, y + 0.5f - 28) / 26.0f;
      const float n = fbm2(x * 0.2f, y * 0.2f, 600u + static_cast<uint32_t>(v)) - 0.5f;
      const float dd = d + n * 0.15f;
      if (dd >= 1.0f) continue;
      if (dd < 0.55f) {
        m.set(x, y, 0, v == 1 && dd < 0.42f ? WATER_BLUE : dd < 0.3f ? EARTH_DARK : MUD_DARK);
        continue;
      }
      const int h = static_cast<int>(4.5f * std::sin((dd - 0.55f) / 0.45f * 3.14159f) + n * 2);
      for (int z = 0; z < std::max(1, h); ++z) m.set(x, y, z, z == h - 1 ? (n > 0.2f ? EARTH : EARTH_DARK) : EARTH_DARK);
      if (hf(static_cast<uint32_t>(y * 56 + x), 9) < 0.04f) m.set(x, y, std::max(1, h), STONE_D);  // stones thrown out
    }
  return m;
}

// A tree burnt or blasted: a charred trunk, a few bare snapped limbs.
VoxelModel burntTree(int v) {
  VoxelModel m(24, 24, 60);
  const int h = 30 + v * 10;
  for (int z = 0; z < h; ++z) {
    const float r = 2.2f - z * 0.02f;
    cylinder(m, 12 + (v == 2 ? z * 0.08f : 0), 12, r, z, z + 1, z < 8 ? CHARRED : (z % 5 == 0 ? CHARRED_L : DEAD_WOOD));
  }
  for (int i = 0; i < 3 + v; ++i) {
    const float a = i * 2.1f + v, z0 = 16.0f + i * 6;
    rod(m, 12, 12, z0, 12 + std::cos(a) * 8, 12 + std::sin(a) * 8, z0 + 7, 0.6f, i % 2 ? CHARRED : DEAD_WOOD);
  }
  if (v == 1) m.box(10, 10, h, 14, 14, h + 2, CHARRED_L);  // snapped off
  return m;
}

// Split logs stacked against a wall, under a little roof (v 1: in the open, with a chopping block).
VoxelModel woodpile(int v) {
  VoxelModel m(36, 12, 18);
  for (int z = 0; z < 12; ++z)
    for (int x = 2; x < 34; ++x)
      for (int y = 2; y < 9; ++y)
        if ((x + z * 3) % 4 != 0 || y % 3 != 1) m.set(x, y, z, ((x / 2 + z) % 3) ? LOG : LOG_D);
  for (int x = 2; x < 34; x += 4)
    for (int z = 0; z < 12; z += 2) m.set(x, 8, z, WOOD);  // the cut ends
  if (v == 0) {
    m.box(1, 1, 13, 35, 11, 14, ROOF_DARK);
    for (int x : {1, 33}) m.box(x, 1, 0, x + 2, 2, 13, WOOD_DARK);
  } else {
    cylinder(m, 30, 10, 2.0f, 0, 4, LOG_D);
    rod(m, 30, 10, 4, 27, 10, 9, 0.4f, WOOD);  // the axe in the block
  }
  return m;
}

// A well with a little roof, a windlass and its bucket.
VoxelModel wellHouse(int) {
  VoxelModel m(20, 20, 30);
  for (int z = 0; z < 6; ++z) cylinder(m, 10, 10, 6.5f, z, z + 1, z % 2 ? STONE : STONE_D);
  cylinder(m, 10, 10, 4.5f, 1, 6, 0);
  m.box(6, 6, 1, 14, 14, 2, WATER_BLUE);
  for (int x : {3, 16}) m.box(x, 9, 0, x + 1, 11, 20, WOOD_DARK);
  cylX(m, 3, 17, 10, 16, 1.0f, WOOD);  // the windlass
  m.box(9, 9, 9, 11, 11, 11, WOOD_DARK);
  for (int i = 0; i <= 8; ++i) {  // the roof, two slopes over the windlass
    m.box(1, 2 + i, 20 + i, 19, 3 + i, 21 + i, i % 2 ? ROOF : ROOF_DARK);
    m.box(1, 17 - i, 20 + i, 19, 18 - i, 21 + i, i % 2 ? ROOF : ROOF_DARK);
  }
  return m;
}

// A gateway: two pillars and an iron gate between them (v 1: a lych-gate of timber with a little roof).
VoxelModel gateway(int v) {
  VoxelModel m(36, 10, 28);
  if (v == 0) {
    for (int x : {2, 29}) {
      m.box(x, 2, 0, x + 5, 8, 20, STONE);
      m.box(x - 1, 1, 20, x + 6, 9, 22, STONE_D);
      cylinder(m, x + 2.5f, 5, 1.8f, 22, 25, STONE_L);
    }
    for (int x = 7; x < 29; x += 2) m.box(x, 5, 1, x + 1, 6, 16, IRON);
    m.box(7, 5, 2, 29, 6, 3, IRON);
    m.box(7, 5, 14, 29, 6, 15, IRON);
  } else {
    for (int x : {3, 31})
      for (int y : {1, 8}) m.box(x, y, 0, x + 2, y + 1, 18, WOOD_DARK);
    for (int i = 0; i <= 5; ++i) m.box(1, i, 18 + i, 35, i + 1, 19 + i, TILE_BROWN), m.box(1, 9 - i, 18 + i, 35, 10 - i, 19 + i, TILE_BROWN_D);
  }
  return m;
}

// A roadside shrine of the east: a carved cross under a little gabled roof, a ribbon tied on (v 1: a niche of
// stone with a figure and flowers).
VoxelModel shrine(int v) {
  VoxelModel m(16, 16, 44);
  if (v == 0) {
    m.box(7, 7, 0, 9, 9, 36, WOOD_DARK);
    m.box(3, 7, 26, 13, 9, 28, WOOD_DARK);
    m.box(4, 7, 14, 12, 9, 15, WOOD_DARK);  // the lower, slanting bar
    for (int i = 0; i < 4; ++i) m.box(5 - i + 2, 4 + i, 36 + i, 11 + i - 2, 5 + i, 37 + i, ROOF_DARK), m.box(5 - i + 2, 11 - i, 36 + i, 11 + i - 2, 12 - i, 37 + i, ROOF_DARK);
    m.box(9, 6, 20, 10, 7, 24, PAINT_RED);
  } else {
    m.box(3, 3, 0, 13, 13, 4, STONE_D);
    m.box(4, 4, 4, 12, 12, 24, WHITEWASH);
    m.box(5, 11, 10, 11, 12, 19, INTERIOR);
    m.box(7, 11, 11, 9, 12, 17, PL_BLUE);
    for (int i = 0; i < 4; ++i) m.box(3 + i, 3, 24 + i, 13 - i, 13, 25 + i, TILE_ROOF);
    m.box(5, 12, 4, 11, 13, 6, FLOWER_RED);
  }
  return m;
}

// --- An army's stores ----------------------------------------------------------------------------------------------
// Fuel: 200-litre drums stood up, drums on their side in a cradle, or a stack of jerrycans.
VoxelModel fuelDrums(int v) {
  VoxelModel m(28, 28, 12);
  if (v == 0) {
    for (int i = 0; i < 7; ++i) {
      const float x = 6 + (i % 3) * 6.5f + (i / 3 % 2) * 3, y = 7 + (i / 3) * 6.0f;
      cylinder(m, x, y, 2.8f, 0, 9, i % 3 ? MIL_GREEN : RUST);
      cylinder(m, x, y, 2.8f, 2, 3, MIL_GREEN_D);
      cylinder(m, x, y, 2.8f, 6, 7, MIL_GREEN_D);
    }
  } else if (v == 1) {
    m.box(2, 4, 0, 26, 24, 1, WOOD_DARK);
    for (int r = 0; r < 2; ++r)
      for (int i = 0; i < 3; ++i) cylX(m, 3, 25, 8 + i * 6 + r * 3, 3.5f + r * 5, 2.8f, (i + r) % 2 ? MIL_GREY : MIL_GREY_D);
  } else {
    for (int z = 0; z < 3; ++z)
      for (int i = 0; i < 4 - z % 2; ++i)
        for (int j = 0; j < 2; ++j) {
          const int x = 4 + i * 5 + (z % 2) * 2, y = 6 + j * 9;
          m.box(x, y, z * 3, x + 4, y + 7, z * 3 + 3, (i + j + z) % 3 ? MIL_SAND : MIL_SAND_D);
          m.box(x + 1, y + 2, z * 3 + 3, x + 3, y + 3, z * 3 + 3, IRON);
        }
  }
  return m;
}

// Ammunition: crates in a stack (v 0), shell crates and loose shells (1), small-arms boxes under a tarpaulin (2).
VoxelModel ammoCrates(int v) {
  VoxelModel m(30, 24, 14);
  if (v == 0) {
    for (int z = 0; z < 3; ++z)
      for (int i = 0; i < 3 - (z > 1); ++i) {
        const int x = 3 + i * 8 + z * 2, y = 4;
        m.box(x, y, z * 4, x + 7, y + 15, z * 4 + 4, (i + z) % 2 ? MIL_GREEN : MIL_GREEN_D);
        m.box(x, y + 6, z * 4 + 3, x + 7, y + 8, z * 4 + 4, IRON);
        m.box(x + 2, y, z * 4 + 1, x + 5, y + 1, z * 4 + 2, MARK_WHITE);
      }
  } else if (v == 1) {
    for (int i = 0; i < 4; ++i) m.box(2 + i * 7, 3, 0, 8 + i * 7, 12, 3 + (i % 2) * 3, WOOD);
    for (int i = 0; i < 9; ++i) {
      const int x = 3 + (i % 5) * 5, y = 15 + (i / 5) * 4;
      m.box(x, y, 0, x + 1, y + 1, 4, BRONZE);
      m.set(x, y, 4, STEEL_DARK);
    }
  } else {
    m.box(3, 3, 0, 27, 21, 7, MIL_GREEN_D);
    for (int y = 2; y < 22; ++y)
      for (int x = 2; x < 28; ++x) {
        const int top = 7 + static_cast<int>(hf(static_cast<uint32_t>(y * 30 + x), 5) * 1.5f);
        m.set(x, y, top, CANVAS_KHAKI);
        if (x == 2 || x == 27 || y == 2 || y == 21)
          for (int z = 1; z <= top; ++z) m.set(x, y, z, CANVAS_KHAKI);
      }
  }
  return m;
}

// A tent: a ridge tent (v 0), a bell tent (1), a long mess tent with its sides rolled up (2).
VoxelModel tent(int v) {
  if (v == 1) {
    VoxelModel m(36, 36, 30);
    for (int z = 0; z < 26; ++z) {
      const float r = 16.0f * (1.0f - z / 26.0f) + 0.6f;
      for (int y = 0; y < 36; ++y)
        for (int x = 0; x < 36; ++x) {
          const float d = std::hypot(x + 0.5f - 18, y + 0.5f - 18);
          if (d < r && d > r - 1.4f) m.set(x, y, z, (static_cast<int>(std::atan2(y - 18.0f, x - 18.0f) * 4) & 1) ? CANVAS_KHAKI : CANVAS);
        }
    }
    m.box(17, 17, 0, 19, 19, 29, WOOD_DARK);
    m.box(31, 16, 0, 34, 20, 7, 0);  // the door flap open
    return m;
  }
  const int L = v == 2 ? 80 : 40, W = v == 2 ? 30 : 22, H = v == 2 ? 20 : 15;
  VoxelModel m(L, W, H + 2);
  const int half = W / 2;
  for (int i = 0; i <= half; ++i) {
    const int z = i * H / half;
    for (int x = 2; x < L - 2; ++x) {
      m.set(x, half - i, H - z, (x / 4) % 2 ? CANVAS_KHAKI : CANVAS);
      m.set(x, half + i - 1, H - z, (x / 4) % 2 ? CANVAS_KHAKI : CANVAS);
      if (v == 2 && H - z < 7) {  // the sides rolled up
        m.set(x, half - i, H - z, 0);
        m.set(x, half + i - 1, H - z, 0);
      }
    }
  }
  for (int y = 0; y < W; ++y)  // the end walls
    for (int z = 0; z < H; ++z) {
      const int i = std::abs(y - half) * H / half;
      if (z < H - i) {
        m.set(2, y, z, CANVAS_DARK);
        if (!(v == 0 && std::abs(y - half) < 3 && z < 9)) m.set(L - 3, y, z, CANVAS_DARK);  // a door in one end
      }
    }
  for (int x : {2, L / 2, L - 3}) m.box(x, half - 1, 0, x + 1, half + 1, H + 1, WOOD_DARK);
  if (v == 2)
    for (int x = 10; x < L - 10; x += 14) m.box(x, half - 3, 0, x + 10, half + 3, 5, WOOD);  // trestle tables
  return m;
}

// A field kitchen: a two-wheeled limber with its cauldrons and stovepipe, a cook's table beside it.
VoxelModel fieldKitchen(int) {
  VoxelModel m(36, 20, 28);
  m.box(6, 5, 5, 26, 15, 13, MIL_GREEN);
  cylinder(m, 12, 10, 4.0f, 13, 15, STEEL);   // the cauldron lids
  cylinder(m, 21, 10, 3.0f, 13, 15, STEEL);
  m.box(24, 7, 13, 26, 9, 26, STEEL_DARK);    // the stovepipe
  for (int y : {4, 15}) cartWheel(m, 16, 4.5f, 4.5f, y);
  rod(m, 26, 10, 6, 34, 10, 2, 0.5f, MIL_GREEN_D);
  m.box(2, 16, 5, 12, 20, 6, WOOD);           // the table and its legs
  for (int x : {2, 11}) m.box(x, 16, 0, x + 1, 20, 5, WOOD_DARK);
  m.box(4, 17, 6, 7, 19, 8, STEEL);           // a dixie
  return m;
}

// A radio post: sets on a table under a camouflage net, a telegraph key, the aerial mast.
VoxelModel radioPost(int) {
  VoxelModel m(32, 32, 44);
  m.box(8, 10, 0, 22, 18, 7, WOOD);
  m.box(9, 11, 7, 15, 17, 12, MIL_GREEN_D);
  m.box(15, 12, 7, 20, 16, 10, MIL_GREY);
  m.box(10, 11, 8, 14, 12, 11, IRON_L);     // the dials
  m.box(26, 26, 0, 27, 27, 42, STEEL_DARK);  // the mast and its stays
  rod(m, 26, 26, 40, 30, 30, 0, 0.2f, STEEL);
  rod(m, 26, 26, 40, 18, 28, 0, 0.2f, STEEL);
  for (int y = 4; y < 26; ++y)
    for (int x = 3; x < 27; ++x)
      if (hf(static_cast<uint32_t>(y * 32 + x), 11) < 0.55f) m.set(x, y, 16 + (x + y) % 2, hf(static_cast<uint32_t>(x * 7 + y)) < 0.4f ? FOLIAGE : CANVAS_DARK);
  for (int x : {3, 26})
    for (int y : {4, 25}) m.box(x, y, 0, x + 1, y + 1, 16, WOOD_DARK);
  return m;
}

// An aid station: a tent with the red cross, stretchers out in front, a stack of blankets.
VoxelModel aidStation(int) {
  VoxelModel m = tent(0);
  VoxelModel out(48, 36, m.sizeZ());
  for (int z = 0; z < m.sizeZ(); ++z)
    for (int y = 0; y < m.sizeY(); ++y)
      for (int x = 0; x < m.sizeX(); ++x)
        if (m.get(x, y, z)) out.set(x, y + 7, z, m.get(x, y, z));
  // The red cross on a white panel pegged on the roof's slope.
  out.box(16, 11, 7, 25, 13, 13, RED_CROSS_WHITE);
  out.box(19, 11, 8, 22, 13, 12, PAINT_RED);
  out.box(17, 11, 9, 24, 13, 11, PAINT_RED);
  for (int k = 0; k < 2; ++k) {  // stretchers
    const int y = 30 + k * 4 - 4;
    out.box(8, y, 1, 22, y + 3, 2, CANVAS);
    for (int x : {7, 22}) out.box(x, y, 0, x + 1, y + 3, 2, WOOD_DARK);
  }
  out.box(40, 28, 0, 46, 34, 4, BLANKET);
  return out;
}

// A supply dump: crates, drums and sacks stacked under a tarpaulin, a camouflage net over the lot (v 1 open).
VoxelModel supplyDump(int v) {
  VoxelModel m(64, 48, 20);
  for (int i = 0; i < 12; ++i) {
    const int x = 6 + (i % 4) * 13, y = 6 + (i / 4) * 12;
    const int h = 4 + static_cast<int>(hf(static_cast<uint32_t>(i), static_cast<uint32_t>(v)) * 8);
    const uint8_t c = i % 3 == 0 ? MIL_GREEN : i % 3 == 1 ? WOOD : SANDBAG;
    m.box(x, y, 0, x + 11, y + 10, h, c);
    m.box(x, y + 4, h - 1, x + 11, y + 5, h, WOOD_DARK);
  }
  if (v == 0)
    for (int y = 3; y < 45; ++y)
      for (int x = 3; x < 61; ++x) {
        int top = 0;
        for (int z = 18; z >= 0; --z)
          if (m.get(x, y, z)) {
            top = z + 1;
            break;
          }
        if (hf(static_cast<uint32_t>(y * 64 + x), 21) < 0.7f) m.set(x, y, std::max(top, 1), hf(static_cast<uint32_t>(x + y * 3)) < 0.35f ? FOLIAGE : CANVAS_KHAKI);
      }
  return m;
}

// Czech hedgehogs as a prop (three girders welded star-wise), one or a pair.
VoxelModel hedgehog(int v) {
  VoxelModel m(40, 32, 18);
  auto hog = [&](float cx, float cy, float a) {
    const float dirs[3][3] = {{1, 0.15f, 0.9f}, {-0.4f, 1, 0.85f}, {0.55f, -0.75f, 1}};
    for (int k = 0; k < 3; ++k) {
      const float n = std::sqrt(dirs[k][0] * dirs[k][0] + dirs[k][1] * dirs[k][1] + dirs[k][2] * dirs[k][2]);
      const float c = std::cos(a), s = std::sin(a), L = 8.0f;
      const float rx = (c * dirs[k][0] - s * dirs[k][1]) / n, ry = (s * dirs[k][0] + c * dirs[k][1]) / n, rz = dirs[k][2] / n;
      rod(m, cx - rx * L, cy - ry * L, 8 - rz * L, cx + rx * L, cy + ry * L, 8 + rz * L, 0.9f, k == 1 ? RUST : STEEL_DARK);
    }
  };
  hog(12, 16, 0.4f);
  if (v == 1) hog(29, 14, 1.3f);
  return m;
}

// A road block: logs and sandbags across the road (v 0), or a striped barrier pole on its post (1).
VoxelModel roadBlock(int v) {
  VoxelModel m(64, 20, 16);
  if (v == 0) {
    for (int k = 0; k < 3; ++k) cylX(m, 2, 62, 10 + (k == 1 ? 0 : (k == 0 ? -3 : 3)), 3.0f + (k == 1 ? 4 : 0), 2.8f, k == 1 ? LOG_D : LOG);
    for (int i = 0; i < 8; ++i) m.box(4 + i * 7, 2, 0, 10 + i * 7, 6, 4 + (i % 2) * 2, (i % 3) ? SANDBAG : SANDBAG_DARK);
    for (int x : {3, 59}) m.box(x, 8, 0, x + 2, 12, 12, WOOD_DARK);
  } else {
    m.box(2, 8, 0, 6, 12, 12, WOOD_DARK);
    for (int x = 4; x < 62; ++x) m.box(x, 9, 9, x + 1, 11, 11, (x / 5) % 2 ? MARK_WHITE : MARK_RED);
    m.box(58, 8, 0, 60, 12, 10, WOOD_DARK);
    m.box(3, 2, 0, 9, 6, 6, SANDBAG);
  }
  return m;
}

// A cluster of military direction signs on a post (unit signs, a town's name, a minefield's warning).
VoxelModel milSignpost(int v) {
  VoxelModel m(24, 24, 40);
  m.box(11, 11, 0, 13, 13, 36, WOOD_DARK);
  static const uint8_t boards[4] = {MARK_WHITE, MIL_SAND, MARK_BLACK, MARK_YELLOW};
  for (int i = 0; i < 5; ++i) {
    const int z = 33 - i * 5;
    const bool left = (i + v) % 2;
    const int len = 8 + (i * 3 + v) % 5;
    if (left) m.box(13, 11, z, 13 + len, 12, z + 3, boards[(i + v) % 4]);
    else m.box(11 - len, 12, z, 11, 13, z + 3, boards[(i + v * 2) % 4]);
  }
  if (v == 1) m.box(13, 12, 5, 21, 13, 10, MARK_RED);  // a minefield warning
  return m;
}

// A pile of filled sandbags waiting to be laid.
VoxelModel sandbagPile(int v) {
  VoxelModel m(32, 24, 10);
  for (int z = 0; z < 3; ++z)
    for (int i = 0; i < 5 - z; ++i)
      for (int j = 0; j < 3 - z / 2; ++j) {
        const int x = 3 + i * 5 + z * 2 + (j % 2) * 2, y = 3 + j * 6 + z;
        if (v == 1 && (i + j) % 3 == 0) continue;
        m.box(x, y, z * 3, x + 5, y + 5, z * 3 + 3, (i + j + z) % 3 ? SANDBAG : SANDBAG_DARK);
      }
  return m;
}

// Guns left behind: a light flak gun on its trailer (v 0), an anti-tank gun with its trails closed (1), a field
// gun (2). No crew, the muzzle covers on.
VoxelModel abandonedGun(int v) {
  VoxelModel m(48, 24, 20);
  if (v == 0) {
    m.box(10, 6, 3, 34, 18, 5, MIL_GREY_D);
    for (int x : {14, 30})
      for (int y : {5, 18}) wheel(m, x, 3.0f, 3.0f, y - 1, y + 1);
    cylinder(m, 22, 12, 2.0f, 5, 9, STEEL_DARK);
    for (int i = 0; i < 12; ++i) m.box(22 + i, 11, 9 + i * 2 / 3, 23 + i, 13, 10 + i * 2 / 3, STEEL_DARK);
    m.box(18, 9, 8, 21, 15, 13, MIL_GREY);
  } else {
    rod(m, 26, 12, 4, 4, 12, 1, 1.0f, v == 1 ? MIL_GREY_D : MIL_GREEN_D);  // the trails closed for towing
    for (int y : {4, 19}) wheel(m, 26, 4.0f, 4.0f, y - 1, y + 1);
    m.box(25, 6, 3, 27, 18, 5, STEEL_DARK);
    m.box(28, 5, 3, 29, 19, v == 1 ? 11 : 13, v == 1 ? MIL_GREY : MIL_GREEN);  // the shield
    cylX(m, 22, v == 1 ? 46 : 40, 12, 7, v == 1 ? 1.0f : 1.4f, STEEL_DARK);
    cylX(m, v == 1 ? 44 : 38, v == 1 ? 47 : 41, 12, 7, 1.6f, CANVAS_DARK);  // the muzzle cover
  }
  return m;
}

// --- Barriers (one tile along X) -----------------------------------------------------------------------------------
// Dragon's teeth: concrete pyramids in a double row.
VoxelModel dragonsTeeth(int v) {
  VoxelModel m(32, 24, 14);
  // Two in the front row, one staggered behind them (pieces laid end to end keep the pattern).
  for (int row = 0; row < 2; ++row)
    for (int k = 0; k < 2 - row; ++k) {
      const float cx = row ? 16.0f : 8.0f + k * 16, cy = 7.0f + row * 10;
      for (int z = 0; z < 12; ++z) {
        const float h = 5.5f * (1.0f - z / 13.0f) + 0.5f;
        m.box(static_cast<int>(cx - h), static_cast<int>(cy - h), z, static_cast<int>(cx + h), static_cast<int>(cy + h), z + 1,
              (z + v) % 4 == 0 ? CONCRETE_DARK : CONCRETE);
      }
    }
  return m;
}
// A farm fence of posts and plain or barbed wire.
VoxelModel wireFence(int v) {
  VoxelModel m(32, 4, 12);
  for (int x : {0, 16}) m.box(x, 1, 0, x + 1, 3, 11, WOOD_DARK);
  for (int z : {4, 7, 10})
    for (int x = 0; x < 32; ++x) m.set(x, 2, z, (v == 1 && x % 3 == 0) ? RUST : STEEL);  // v 1: barbed
  return m;
}
// Concertina wire: a loose coil along screw pickets.
VoxelModel concertina(int) {
  VoxelModel m(32, 12, 10);
  for (int x : {0, 16}) m.box(x, 5, 0, x + 1, 7, 9, STEEL_DARK);
  for (int i = 0; i <= 200; ++i) {
    const float t = i / 200.0f * 32, a = t * 1.3f;
    const int x = static_cast<int>(t), y = static_cast<int>(6 + std::cos(a) * 4.5f), z = static_cast<int>(4.6f + std::sin(a) * 4.0f);
    if (z >= 0) m.set(x, y, z, (i / 4) % 2 ? STEEL : RUST);
  }
  return m;
}
// Wattle hurdles: hazel woven between stakes.
VoxelModel wattle(int v) {
  VoxelModel m(32, 4, 12);
  for (int x = 1; x < 32; x += 5) m.box(x, 1, 0, x + 1, 3, 11 + (x % 2), WOOD_DARK);
  for (int z = 1; z < 10; ++z)
    for (int x = 0; x < 32; ++x) m.set(x, 1 + ((x / 5 + z) % 2), z, ((x + z * 2) % 7 == 0) ? DRY_DARK : (v ? WOOD : DRY_GRASS));
  return m;
}

// --- Railways (one tile along X: sleepers, rails, chairs) ---------------------------------------------------------
// The rails stand 4 voxels apart either side of the middle (a standard gauge, 1.4 m); sleepers every 4 voxels.
void rails(VoxelModel& m, int z0) {
  for (int x = 1; x < 32; x += 4) m.box(x, 4, z0, x + 2, 20, z0 + 1, (x / 4) % 3 ? SLEEPER : SLEEPER_D);
  for (int y : {7, 16}) {
    m.box(0, y, z0 + 1, 32, y + 1, z0 + 3, RAIL_STEEL);
    m.box(0, y, z0 + 1, 32, y + 1, z0 + 2, STEEL_DARK);  // the web in shadow under the head
  }
}
VoxelModel railTrack(int) {
  VoxelModel m(32, 24, 5);
  for (int y = 3; y < 21; ++y)
    for (int x = 0; x < 32; ++x)
      if (hf(static_cast<uint32_t>(y * 32 + x), 61) < 0.5f) m.set(x, y, 0, hf(static_cast<uint32_t>(x * 7 + y), 62) < 0.5f ? BALLAST : BALLAST_D);
  rails(m, 1);
  return m;
}
// A level crossing: planks laid flush with the rails, across the road.
VoxelModel railCrossing(int) {
  VoxelModel m(32, 24, 5);
  rails(m, 0);
  for (int y = 2; y < 22; ++y)
    if (y != 7 && y != 16)
      for (int x = 0; x < 32; ++x) m.set(x, y, 2, (x / 3) % 2 ? WOOD : WOOD_DARK);
  return m;
}
// A girder span over water: two plate girders on piers, the track on cross-girders (v 1: a truss).
VoxelModel railBridge(int v) {
  VoxelModel m(32, 24, 54);
  const int deck = 44;
  for (int y : {3, 19}) {
    m.box(0, y, deck - 6, 32, y + 2, deck + 1, GIRDER);
    m.box(0, y, deck - 6, 32, y + 2, deck - 5, GIRDER_D);
    for (int x = 2; x < 32; x += 6) m.box(x, y - 1, deck - 6, x + 1, y + 3, deck + 1, GIRDER_D);  // stiffeners
    if (v == 1)
      for (int x = 0; x < 32; ++x) {  // a truss: diagonals up to a top chord
        const int z = deck + 1 + ((x % 16) < 8 ? x % 8 : 7 - x % 8);
        m.set(x, y, z, GIRDER_D);
        m.box(x, y, deck + 8, x + 1, y + 2, deck + 9, GIRDER);
      }
  }
  for (int x = 0; x < 32; x += 3) m.box(x, 3, deck - 1, x + 2, 21, deck, GIRDER_D);
  rails(m, deck);
  // A pier under the middle of every other span, down into the river.
  for (int z = 0; z < deck - 6; ++z) m.box(12, 4, z, 20, 20, z + 1, z % 6 == 0 ? STONE_D : STONE);
  return m;
}
VoxelModel bufferStop(int) {
  VoxelModel m(32, 24, 14);
  rails(m, 0);
  for (int y : {7, 16}) {
    m.box(8, y, 3, 18, y + 1, 4, RAIL_STEEL);  // the rails bent up into the stop
    m.box(18, y - 1, 3, 20, y + 2, 11, RAIL_STEEL);
    rod(m, 9, y + 0.5f, 3, 18, y + 0.5f, 10, 0.5f, STEEL_DARK);
  }
  m.box(16, 4, 8, 19, 20, 11, PAINT_RED);  // the buffer beam
  for (int y : {8, 15}) cylX(m, 14, 16, y + 0.5f, 9.5f, 1.2f, STEEL_DARK);
  return m;
}
VoxelModel railSignal(int v) {
  VoxelModel m(16, 16, 64);
  m.box(7, 7, 0, 9, 9, 58, IRON);
  m.box(6, 6, 0, 10, 10, 3, CONCRETE);
  m.box(9, 7, 50 - (v ? 4 : 0), 15, 8, 53 - (v ? 4 : 0) + (v ? 2 : 0), PAINT_RED);  // the arm, at stop (v 1: clear)
  m.box(13, 7, 50 - (v ? 4 : 0), 14, 8, 53 - (v ? 4 : 0), MARK_WHITE);
  m.box(6, 9, 49, 8, 10, 52, LAMP);
  for (int z = 3; z < 50; z += 6) m.box(6, 9, z, 9, 10, z + 1, IRON);  // the ladder
  return m;
}

}  // namespace

const std::vector<TownProp>& expansionProps() {
  static const std::vector<TownProp> list = {
      {PropKind::Car, &car, 5, 1.0f},           {PropKind::Van, &van, 2, 1.0f},
      {PropKind::Lorry, &lorry, 2, 1.0f},       {PropKind::Bus, &bus, 2, 1.0f},
      {PropKind::Tram, &tram, 1, 1.0f},         {PropKind::Motorbike, &motorbike, 2, 1.0f},
      {PropKind::HorseCart, &horseCart, 2, 1.0f},
      {PropKind::RubblePile, &rubblePile, 3, 1.0f}, {PropKind::BombCrater, &bombCrater, 2, 1.0f},
      {PropKind::BurntTree, &burntTree, 3, 1.0f}, {PropKind::Woodpile, &woodpile, 2, 1.0f},
      {PropKind::WellHouse, &wellHouse, 1, 1.0f}, {PropKind::Gateway, &gateway, 2, 1.0f},
      {PropKind::Shrine, &shrine, 2, 1.0f},
      {PropKind::FuelDrums, &fuelDrums, 3, 1.0f}, {PropKind::AmmoCrates, &ammoCrates, 3, 1.0f},
      {PropKind::Tent, &tent, 3, 1.0f},         {PropKind::FieldKitchen, &fieldKitchen, 1, 1.0f},
      {PropKind::RadioPost, &radioPost, 1, 1.0f}, {PropKind::AidStation, &aidStation, 1, 1.0f},
      {PropKind::SupplyDump, &supplyDump, 2, 1.0f}, {PropKind::Hedgehog, &hedgehog, 2, 1.0f},
      {PropKind::RoadBlock, &roadBlock, 2, 1.0f}, {PropKind::MilSignpost, &milSignpost, 2, 1.0f},
      {PropKind::SandbagPile, &sandbagPile, 2, 1.0f}, {PropKind::AbandonedGun, &abandonedGun, 3, 1.0f},
      {PropKind::DragonsTeeth, &dragonsTeeth, 2, 1.0f}, {PropKind::WireFence, &wireFence, 2, 1.0f},
      {PropKind::Concertina, &concertina, 1, 1.0f}, {PropKind::Wattle, &wattle, 2, 1.0f},
      {PropKind::RailTrack, &railTrack, 1, 1.0f},  {PropKind::RailCrossing, &railCrossing, 1, 1.0f},
      {PropKind::RailBridge, &railBridge, 2, 1.0f}, {PropKind::BufferStop, &bufferStop, 1, 1.0f},
      {PropKind::RailSignal, &railSignal, 2, 1.0f},
  };
  return list;
}

}  // namespace pioneer::art
