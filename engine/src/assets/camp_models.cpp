// Pioneer Engine - field camps (9.20): the base of an army far from home.
//
// Where an army fights abroad it lives under canvas: wall tents and squad
// tents, trucks parked among them, fuel in drums and cans under camouflage
// nets, a workshop that is a canvas fly over a tank and an A-frame hoist, a
// bunker of sandbags and logs. Where it has roots - at home, or in a land it
// has held for years - it builds in brick and concrete (the older models in
// placeholder_art.cpp). Which one an army uses where is data: the "camp"
// biomes of factions.json; the game picks "<model>_camp" art there.
//
// One voxel = 1/24 tile (kFineStructureVoxel, about 21 cm at five metres a
// tile): a man stands nine voxels, a truck is 28 long. A footprint of W x H
// tiles is a 24W x 24H grid; the front (doors, the yard) faces +Y.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "art_common.hpp"

namespace pioneer::art {

namespace {

uint32_t mix(uint32_t a, uint32_t b) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  return h;
}
float rnd(uint32_t a, uint32_t b) { return (mix(a, b) & 0xFFFF) / 65535.0f; }

// A wall tent, ridge along X: canvas walls, a roof rising one voxel for each
// voxel across (drawn as a smooth slope), eaves standing out a voxel, a
// flap at each gable, the ridge pole's ends showing.
void wallTent(VoxelModel& m, int x0, int y0, int x1, int y1, int wallH, uint8_t canvas, uint8_t dark, bool doorFront = true) {
  m.box(x0, y0, 1, x1, y1, 1 + wallH, canvas);
  const int span = y1 - y0 + 2, half = span / 2;
  for (int i = 0; i < half; ++i) m.box(x0 - 1, y0 - 1 + i, 1 + wallH + i, x1 + 1, y1 + 1 - i, 2 + wallH + i, canvas);
  if (span % 2) m.box(x0 - 1, y0 - 1 + half, 1 + wallH + half, x1 + 1, y0 + half, 2 + wallH + half, dark);
  // Seams down the roof every few voxels and a darker skirt along the foot.
  for (int x = x0 + 4; x < x1 - 1; x += 6)
    for (int y = y0 - 1; y <= y1; ++y)
      for (int z = 1 + wallH; z < m.sizeZ(); ++z)
        if (m.get(x, y, z) == canvas && !m.get(x, y, z + 1)) m.set(x, y, z, dark);
  m.box(x0, y0, 1, x1, y1, 2, dark);
  // Flaps: the door at the gable ends, tied open on the front one.
  const int mid = (y0 + y1) / 2;
  for (int x : {x0, x1 - 1}) m.box(x, mid - 2, 1, x + 1, mid + 2, wallH + 2, dark);
  if (doorFront) m.box(x1 - 1, mid - 1, 1, x1, mid + 1, wallH + 1, WINDOW);
  // Ridge pole ends and corner poles.
  const int top = 1 + wallH + half;
  m.box(x0 - 2, mid, top - 1, x0 - 1, mid + 1, top + 1, WOOD_DARK);
  m.box(x1 + 1, mid, top - 1, x1 + 2, mid + 1, top + 1, WOOD_DARK);
  // Tent pegs along the eaves.
  for (int x = x0; x < x1; x += 5) {
    if (x >= 0 && y0 - 3 >= 0) m.set(x, y0 - 3, 1, WOOD_DARK);
    if (y1 + 2 < m.sizeY()) m.set(x, y1 + 2, 1, WOOD_DARK);
  }
}

// A squad tent: square, a pyramid roof on short walls and a stove pipe.
void squadTent(VoxelModel& m, int x0, int y0, int size, int wallH, uint8_t canvas, uint8_t dark) {
  const int x1 = x0 + size, y1 = y0 + size;
  m.box(x0, y0, 1, x1, y1, 1 + wallH, canvas);
  m.box(x0, y0, 1, x1, y1, 2, dark);
  const int half = (size + 2) / 2;
  for (int i = 0; i < half; ++i) m.box(x0 - 1 + i, y0 - 1 + i, 1 + wallH + i, x1 + 1 - i, y1 + 1 - i, 2 + wallH + i, canvas);
  const int top = 1 + wallH + half;
  const int c = x0 + size / 2;
  m.box(c, y0 + size / 2, top - 1, c + 1, y0 + size / 2 + 1, top + 2, WOOD_DARK);  // the pole through the peak
  m.box(c + 3, y0 + size / 2 - 3, top - 4, c + 4, y0 + size / 2 - 2, top + 1, STEEL_DARK);  // stove pipe
  m.box(c - 1, y1 - 1, 1, c + 2, y1, 1 + wallH, WINDOW);  // the door flap tied back
  m.box(c - 2, y1 - 1, 1, c - 1, y1, 2 + wallH, dark);
  m.box(c + 2, y1 - 1, 1, c + 3, y1, 2 + wallH, dark);
}

// A fly: canvas stretched over poles with nothing beneath (a workshop, an awning).
void fly(VoxelModel& m, int x0, int y0, int x1, int y1, int eave, uint8_t canvas, uint8_t dark, bool ridgeAlongX = true) {
  for (int x : {x0, x1 - 1})
    for (int y : {y0, y1 - 1}) m.box(x, y, 1, x + 1, y + 1, eave, WOOD_DARK);
  if (ridgeAlongX) {
    const int half = (y1 - y0 + 2) / 2;
    for (int x : {x0, x1 - 1}) m.box(x, y0 + half - 1, 1, x + 1, y0 + half, eave + half - 1, WOOD_DARK);
    for (int i = 0; i < half; ++i) {
      m.box(x0 - 1, y0 - 1 + i, eave + i, x1 + 1, y0 + i, eave + i + 1, canvas);
      m.box(x0 - 1, y1 - i, eave + i, x1 + 1, y1 + 1 - i, eave + i + 1, canvas);
    }
    for (int x = x0 + 4; x < x1 - 1; x += 7)
      for (int y = y0 - 1; y <= y1; ++y)
        for (int z = eave; z < eave + half; ++z)
          if (m.get(x, y, z) == canvas) m.set(x, y, z, dark);
  } else {
    const int half = (x1 - x0 + 2) / 2;
    for (int y : {y0, y1 - 1}) m.box(x0 + half - 1, y, 1, x0 + half, y + 1, eave + half - 1, WOOD_DARK);
    for (int i = 0; i < half; ++i) {
      m.box(x0 - 1 + i, y0 - 1, eave + i, x0 + i, y1 + 1, eave + i + 1, canvas);
      m.box(x1 - i, y0 - 1, eave + i, x1 + 1 - i, y1 + 1, eave + i + 1, canvas);
    }
  }
}

// A camouflage net on poles: a sagging, ragged sheet garnished in the army's
// canvas colours with darker patches, open in places so what is under it shows.
void camoNet(VoxelModel& m, int x0, int y0, int x1, int y1, int z, uint32_t seed) {
  const float cx = (x0 + x1) / 2.0f, cy = (y0 + y1) / 2.0f, rx = (x1 - x0) / 2.0f, ry = (y1 - y0) / 2.0f;
  for (int y = y0; y < y1; ++y)
    for (int x = x0; x < x1; ++x) {
      const float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
      const float r = std::max(std::abs(dx), std::abs(dy));
      const float edge = fbm2(x * 0.09f, y * 0.09f, seed + 3);
      if (r > 0.86f + 0.14f * edge) continue;  // a ragged edge
      const float n = fbm2(x * 0.07f, y * 0.07f, seed);
      if (n < 0.30f) continue;  // a few large gaps
      // Sags between the poles, droops at the edges.
      const int sag = static_cast<int>(std::lround(0.9f * (1.0f - std::cos(dx * 3.14159f)) * 0.5f + 0.9f * (1.0f - std::cos(dy * 3.14159f)) * 0.5f +
                                                   std::max(0.0f, r - 0.72f) * 10.0f));
      const float g = fbm2(x * 0.13f, y * 0.13f, seed + 9);  // scrim in broad patches
      const uint8_t c = g > 0.64f ? TENT_DARK : g > 0.38f ? TENT : (g > 0.30f ? DRY_DARK : CAMO_A_DARK);
      m.set(x, y, std::max(1, z - sag), c);
    }
  for (int x : {x0 + 2, x1 - 3})
    for (int y : {y0 + 2, y1 - 3}) m.box(x, y, 1, x + 1, y + 1, z, WOOD_DARK);
  m.box(static_cast<int>(cx), static_cast<int>(cy), 1, static_cast<int>(cx) + 1, static_cast<int>(cy) + 1, z + 1, WOOD_DARK);
}

// Sandbags laid in courses along a rectangle's sides (a revetment, a blast
// wall): plump, rounded bags in bond, each course half a bag along.
void bags(VoxelModel& m, int x0, int y0, int x1, int y1, int h) {
  const bool alongX = (x1 - x0) >= (y1 - y0);
  const float len = alongX ? x1 - x0 : y1 - y0, depth = alongX ? y1 - y0 : x1 - x0;
  const int courses = std::max(1, (h + 1) / 2);
  const float bagLen = 4.6f, hz = 1.15f;
  for (int course = 0; course < courses; ++course)
    for (float t = (course & 1) ? bagLen * 0.5f : 0.0f; t < len + 0.01f; t += bagLen) {
      const float cl = t + bagLen * 0.5f, cd = depth * 0.5f, cz = 1.15f + course * 2.1f;
      const float hl = bagLen * 0.5f, hd = depth * 0.5f;
      const uint32_t seed = static_cast<uint32_t>(x0 * 73 + y0 * 31 + course * 7) + static_cast<uint32_t>(t * 13);
      const float tone = rnd(seed, 3);
      const uint8_t col = tone < 0.55f ? SANDBAG : tone < 0.88f ? SANDBAG_DARK : DRY_GRASS;
      for (int z = static_cast<int>(cz - hz - 1); z <= static_cast<int>(cz + hz + 1); ++z)
        for (int l = static_cast<int>(cl - hl - 1); l <= static_cast<int>(cl + hl + 1); ++l)
          for (int d = 0; d < static_cast<int>(depth + 0.5f); ++d) {
            if (l < 0 || l >= static_cast<int>(len + 0.5f)) continue;
            const float dl = (l + 0.5f - cl) / hl, dd = (d + 0.5f - cd) / hd, dz = (z + 0.5f - cz) / hz;
            if (std::pow(std::abs(dl), 2.6f) + std::pow(std::abs(dd), 3.0f) + dz * dz * (dz > 0 ? 1.0f : 0.35f) > 1.0f) continue;
            const int x = alongX ? x0 + l : x0 + d, y = alongX ? y0 + d : y0 + l;
            if (z >= 1) m.set(x, y, z, std::abs(dl) > 0.85f ? static_cast<uint8_t>(SANDBAG_DARK) : col);
          }
    }
}

// Fuel drums standing in a block, the odd one lying down.
void drums(VoxelModel& m, int x0, int y0, int nx, int ny, uint32_t seed, int layers = 1, bool teamBands = true) {
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i)
      for (int l = 0; l < layers; ++l) {
        if (l > 0 && (i == nx - 1 || j == ny - 1)) continue;
        const float cx = x0 + i * 3 + 1.5f + l * 1.5f, cy = y0 + j * 3 + 1.5f + l * 1.5f;
        const uint8_t c = rnd(seed + static_cast<uint32_t>(i), static_cast<uint32_t>(j * 7 + l)) < 0.3f ? RUST : TANK_PAINT_DARK;
        cylinder(m, cx, cy, 1.45f, 1 + l * 4, 5 + l * 4, c);
        cylinder(m, cx, cy, 1.45f, 3 + l * 4, 4 + l * 4, (teamBands && (i + j) % 3 == 0) ? TEAM : STEEL_DARK);  // a band
      }
}

// Jerrycans in a stack: rows of flat cans, two voxels wide and one deep.
void jerrycans(VoxelModel& m, int x0, int y0, int nx, int ny, int layers) {
  for (int l = 0; l < layers; ++l)
    for (int j = 0; j < ny; ++j)
      for (int i = 0; i < nx - (l & 1); ++i) {
        const int x = x0 + i * 2 + (l & 1), y = y0 + j * 2;
        m.box(x, y, 1 + l * 2, x + 2, y + 1, 3 + l * 2, (i + j + l) % 4 == 0 ? BASE_DARK : BASE);
        m.set(x, y, 2 + l * 2, BASE_LIGHT);  // the handle's highlight
      }
}

// Crates: a stack of plank boxes, some under a tarpaulin.
void crates(VoxelModel& m, int x0, int y0, int nx, int ny, int layers, bool tarp) {
  for (int l = 0; l < layers; ++l)
    for (int j = 0; j < ny - l; ++j)
      for (int i = 0; i < nx - l; ++i) {
        const int x = x0 + i * 4 + l * 2, y = y0 + j * 3 + l, z = 1 + l * 3;
        m.box(x, y, z, x + 4, y + 3, z + 3, (i + j + l) % 3 ? WOOD : WOOD_DARK);
        m.box(x, y + 1, z + 1, x + 4, y + 2, z + 2, WOOD_DARK);  // slat
      }
  if (tarp) {
    const int x1 = x0 + nx * 4, y1 = y0 + ny * 3, top = 1 + layers * 3;
    for (int y = y0 - 1; y <= y1; ++y)
      for (int x = x0 - 1; x <= x1; ++x) {
        int z = top;
        while (z > 1 && !m.get(x, y, z - 1)) --z;
        if (x == x0 - 1 || x == x1 || y == y0 - 1 || y == y1) z = std::max(1, z - 1);
        m.set(x, y, z, (x + y) % 7 ? TENT_DARK : TENT);
      }
  }
}

// A flag on a pole, in the side's colour.
void flag(VoxelModel& m, int x, int y, int h) {
  m.box(x, y, 1, x + 1, y + 1, h, STEEL_DARK);
  m.box(x + 1, y, h - 5, x + 7, y + 1, h - 1, TEAM);
  m.box(x + 1, y, h - 3, x + 7, y + 1, h - 2, TEAM_LIGHT);
  m.box(x - 1, y - 1, 1, x + 2, y + 2, 2, SANDBAG);  // its foot, weighted down
}

// The army's marking painted large on a roof, drawn from its shape rather than
// a stencil so it stays clean at any size: the white star in its ring, the red
// star, the cross, the roundel, the cockade, the rising sun; the others from
// their stencils, each cell two voxels.
uint8_t markAt(const FactionLook& look, float u, float v) {
  const float r = std::hypot(u, v);
  auto star = [&](float R) {
    // A five-pointed star, one point toward -X (the front of the picture), as a ten-sided polygon.
    float px[10], py[10];
    for (int i = 0; i < 10; ++i) {
      const float a = 3.14159265f + i * 0.62831853f, rr = (i % 2) ? R * 0.382f : R;
      px[i] = std::cos(a) * rr;
      py[i] = std::sin(a) * rr;
    }
    bool in = false;
    for (int i = 0, j = 9; i < 10; j = i++)
      if (((py[i] > v) != (py[j] > v)) && (u < (px[j] - px[i]) * (v - py[i]) / (py[j] - py[i]) + px[i])) in = !in;
    return in;
  };
  switch (look.marking) {
    case pioneer::Marking::WhiteStar:
    case pioneer::Marking::StarBar:
      if (r > 0.86f && r <= 1.0f) return MARK_WHITE;
      return star(0.8f) ? MARK_WHITE : 0;
    case pioneer::Marking::Star:
      if (star(1.0f)) return star(0.84f) ? MARK_RED : MARK_WHITE;
      return 0;
    case pioneer::Marking::Cross: {
      const float au = std::abs(u), av = std::abs(v);
      if (au > 0.92f || av > 0.92f) return 0;
      if (au < 0.13f || av < 0.13f) return MARK_BLACK;
      if (au < 0.27f || av < 0.27f) return MARK_WHITE;
      return 0;
    }
    case pioneer::Marking::Roundel:
      return r > 1.0f ? 0 : r > 0.66f ? MARK_BLUE : r > 0.36f ? MARK_WHITE : MARK_RED;
    case pioneer::Marking::Cocarde:
      return r > 1.0f ? 0 : r > 0.66f ? MARK_RED : r > 0.36f ? MARK_WHITE : MARK_BLUE;
    case pioneer::Marking::Sun:
      return r > 1.0f ? 0 : r > 0.56f ? MARK_WHITE : MARK_RED;
    default: return 0xFF;  // drawn from the stencil
  }
}

void roofMark(VoxelModel& m, const FactionLook& look, float cx, float cy, float radius = 8.5f) {
  auto paintTop = [&](int x, int y, uint8_t c) {
    for (int z = m.sizeZ() - 1; z > 0; --z)
      if (m.get(x, y, z)) {
        m.set(x, y, z, c);
        return;
      }
  };
  if (markAt(look, 0, 0) != 0xFF) {
    for (int y = static_cast<int>(cy - radius - 1); y <= static_cast<int>(cy + radius + 1); ++y)
      for (int x = static_cast<int>(cx - radius - 1); x <= static_cast<int>(cx + radius + 1); ++x)
        if (const uint8_t c = markAt(look, (x + 0.5f - cx) / radius, (y + 0.5f - cy) / radius)) paintTop(x, y, c);
    return;
  }
  const auto& rows = nationalMark(look, false);
  if (rows.empty()) return;
  const int w = static_cast<int>(std::strlen(rows[0])), h = static_cast<int>(rows.size());
  for (int r = 0; r < h; ++r)
    for (int col = 0; col < w; ++col) {
      const char ch = rows[static_cast<size_t>(r)][col];
      if (ch == '.') continue;
      const uint8_t c = ch == 'W' ? MARK_WHITE : ch == 'B' ? MARK_BLACK : ch == 'R' ? MARK_RED : ch == 'U' ? MARK_BLUE : TEAM;
      for (int sy = 0; sy < 2; ++sy)
        for (int sx = 0; sx < 2; ++sx) paintTop(static_cast<int>(cx) - w + col * 2 + sx, static_cast<int>(cy) - h + r * 2 + sy, c);
    }
}

// --- Vehicles parked in camp (structure scale, so coarser than the units) ----
// A lorry along X, its bonnet toward +X: cab, a bed under a canvas tilt on
// hoops. `body`: 0 the tilt, 1 a box body (radio, workshop), 2 a fuel tank.
void lorry(VoxelModel& m, int x, int y, int body) {
  // Chassis and wheels (front pair, rear twin pair).
  m.box(x + 1, y + 2, 2, x + 27, y + 9, 4, STEEL_DARK);
  for (float wx : {x + 5.5f, x + 9.5f, x + 22.5f}) {
    cylY(m, wx, 2.6f, 2.5f, static_cast<float>(y), y + 2.5f, RUBBER);
    cylY(m, wx, 2.6f, 2.5f, y + 8.5f, y + 11.0f, RUBBER);
  }
  // Cab and bonnet.
  m.box(x + 18, y + 1, 4, x + 23, y + 10, 11, BASE);
  m.box(x + 18, y + 1, 11, x + 23, y + 10, 12, BASE_DARK);
  m.box(x + 22, y + 2, 8, x + 23, y + 9, 10, GLASS);
  m.box(x + 19, y + 1, 7, x + 21, y + 2, 9, GLASS);
  m.box(x + 19, y + 9, 7, x + 21, y + 10, 9, GLASS);
  m.box(x + 23, y + 2, 4, x + 28, y + 9, 8, BASE);
  m.box(x + 27, y + 3, 4, x + 28, y + 8, 7, STEEL_DARK);  // radiator
  m.box(x + 21, y, 3, x + 25, y + 1, 5, BASE_DARK);       // mudguards
  m.box(x + 21, y + 10, 3, x + 25, y + 11, 5, BASE_DARK);
  // The load.
  if (body == 0) {
    m.box(x, y, 4, x + 18, y + 11, 6, BASE_DARK);  // the bed
    for (int z = 6; z < 14; ++z) {
      const int in = z < 11 ? 0 : z - 10;
      m.box(x, y + in, z, x + 18, y + 11 - in, z + 1, z >= 11 ? TENT : TENT_DARK);
    }
    for (int hx = x + 2; hx < x + 18; hx += 5) m.box(hx, y, 6, hx + 1, y + 1, 11, TENT_DARK);  // hoops through the canvas
  } else if (body == 1) {
    m.box(x, y, 4, x + 18, y + 11, 15, BASE);
    m.box(x, y, 15, x + 18, y + 11, 16, BASE_DARK);
    m.box(x + 4, y + 10, 8, x + 9, y + 11, 11, WINDOW);
    m.box(x - 1, y + 4, 4, x, y + 7, 12, BASE_DARK);  // the rear door
  } else {
    m.box(x, y + 1, 4, x + 18, y + 10, 5, BASE_DARK);
    cylX(m, static_cast<float>(x + 1), static_cast<float>(x + 17), y + 5.5f, 9.0f, 4.3f, BASE);
    m.box(x + 7, y + 4, 13, x + 10, y + 7, 14, STEEL_DARK);  // the filler
  }
}

// A field car (jeep, kübelwagen) along X: two seats, the spare at the back.
void fieldCar(VoxelModel& m, int x, int y) {
  m.box(x + 1, y + 1, 2, x + 15, y + 7, 5, BASE);
  m.box(x + 11, y + 1, 5, x + 15, y + 7, 6, BASE);   // bonnet
  m.box(x + 10, y + 1, 5, x + 11, y + 7, 8, GLASS);  // the screen, folded up
  m.box(x + 3, y + 2, 5, x + 9, y + 6, 6, TENT_DARK);  // seats
  for (float wx : {x + 3.5f, x + 12.5f}) {
    cylY(m, wx, 2.0f, 2.0f, static_cast<float>(y), y + 1.5f, RUBBER);
    cylY(m, wx, 2.0f, 2.0f, y + 6.5f, y + 8.0f, RUBBER);
  }
  cylX(m, static_cast<float>(x), static_cast<float>(x + 1), y + 4.0f, 4.5f, 2.0f, RUBBER);  // spare wheel
}

}  // namespace

// --- The camp buildings -----------------------------------------------------------

// Command post (4 x 3, the construction yard): the headquarters tent with the
// army's marking on its roof, a radio lorry under a camouflage net, a map
// table under a fly, a field car, sandbags, cans and a flag.
VoxelModel makeCampYard(const FactionLook& look) {
  VoxelModel m(96, 72, 34);
  wallTent(m, 8, 8, 52, 36, 9, TENT, TENT_DARK);
  roofMark(m, look, 30, 15, 8.0f);
  roofMark(m, look, 30, 29, 8.0f);
  // Radio lorry with its aerial, under a net.
  lorry(m, 60, 12, 1);
  m.box(64, 16, 16, 65, 17, 32, STEEL_DARK);
  m.box(62, 16, 31, 67, 17, 32, STEEL);
  camoNet(m, 56, 6, 92, 30, 20, 502);
  // Map table under a fly, in front of the HQ.
  fly(m, 18, 44, 40, 58, 9, TENT, TENT_DARK);
  m.box(24, 49, 1, 34, 53, 4, WOOD);
  m.box(25, 50, 4, 33, 52, 5, MARK_WHITE);  // the map
  m.box(22, 50, 1, 23, 52, 4, WOOD_DARK);   // a chair or two
  m.box(35, 49, 1, 36, 51, 4, WOOD_DARK);
  // Field car parked by the entrance, cans and crates, sandbagged corners.
  fieldCar(m, 58, 50);
  jerrycans(m, 78, 52, 5, 3, 3);
  crates(m, 4, 46, 3, 3, 2, true);
  bags(m, 2, 2, 20, 5, 3);
  bags(m, 2, 2, 5, 18, 3);
  bags(m, 76, 64, 94, 67, 3);
  bags(m, 91, 52, 94, 67, 3);
  flag(m, 48, 52, 30);
  return m;
}

// Generator (2 x 2, power): a generator trailer behind a sandbag blast wall,
// under a canvas fly, a cable drum, fuel drums and a pole carrying the line.
VoxelModel makeCampPower(const FactionLook&) {
  VoxelModel m(48, 48, 30);
  // The generator: an engine block on a two-wheeled trailer, louvres and an exhaust.
  m.box(12, 14, 3, 30, 26, 11, BASE);
  for (int x = 14; x < 28; x += 2) m.box(x, 25, 5, x + 1, 26, 10, BASE_DARK);
  m.box(12, 14, 11, 30, 26, 12, BASE_DARK);
  m.box(26, 16, 12, 28, 18, 18, EXHAUST);
  cylY(m, 21.0f, 2.6f, 2.5f, 12.0f, 14.0f, RUBBER);
  cylY(m, 21.0f, 2.6f, 2.5f, 26.0f, 28.0f, RUBBER);
  m.box(6, 19, 2, 12, 21, 3, STEEL_DARK);  // the drawbar
  fly(m, 8, 10, 34, 30, 15, TENT, TENT_DARK);
  bags(m, 6, 4, 36, 7, 4);
  bags(m, 36, 4, 39, 30, 4);
  // Cable drum and the line to the pole.
  cylY(m, 40.0f, 5.0f, 4.5f, 36.0f, 40.0f, WOOD);
  cylY(m, 40.0f, 5.0f, 2.5f, 35.5f, 40.5f, WOOD_DARK);
  m.box(6, 40, 1, 7, 41, 26, WOOD_DARK);
  m.box(3, 40, 24, 11, 41, 25, WOOD_DARK);
  for (int x = 7; x < 30; ++x) m.set(x, 40 - (x - 7) / 3, std::max(4, 24 - (x - 7) / 2), RUBBER);
  drums(m, 30, 34, 3, 2, 512);
  jerrycans(m, 14, 34, 4, 2, 2);
  return m;
}

// Fuel dump (3 x 3, the depot): drums and cans in bays behind earth and
// sandbag walls, under camouflage nets, a tanker lorry, a hand pump.
VoxelModel makeCampDepot(const FactionLook&) {
  VoxelModel m(72, 72, 26);
  // Three bays of drums with earth walls between them.
  for (int b = 0; b < 3; ++b) {
    const int x0 = 4 + b * 22;
    bags(m, x0, 4, x0 + 3, 30, 4);
    drums(m, x0 + 4, 6, 5, 7, 522 + static_cast<uint32_t>(b), b == 1 ? 2 : 1, false);
  }
  bags(m, 70, 4, 72, 30, 4);
  camoNet(m, 2, 2, 70, 34, 16, 525);
  // Cans in stacks along the front.
  jerrycans(m, 6, 40, 8, 4, 3);
  jerrycans(m, 30, 42, 6, 3, 4);
  // A tanker lorry filling up, its hose to the pump.
  lorry(m, 36, 54, 2);
  m.box(26, 58, 1, 28, 60, 8, STEEL_DARK);
  m.box(25, 58, 7, 29, 60, 8, TEAM);
  for (int x = 28; x < 36; ++x) m.set(x, 59, 2, RUBBER);
  drums(m, 6, 60, 4, 3, 526);
  return m;
}

// Billets (3 x 2, barracks): two squad tents and a wall tent, sandbags at the
// doors, a rifle rack, a flag.
VoxelModel makeCampBarracks(const FactionLook& look) {
  VoxelModel m(72, 48, 26);
  squadTent(m, 4, 6, 20, 7, TENT, TENT_DARK);
  squadTent(m, 30, 6, 20, 7, TENT, TENT_DARK);
  wallTent(m, 54, 4, 70, 18, 6, TENT_DARK, TENT, false);
  roofMark(m, look, 14, 16, 7.0f);
  // Sandbags each side of the doors, a rifle rack between the tents.
  bags(m, 6, 31, 11, 34, 3);
  bags(m, 18, 31, 23, 34, 3);
  bags(m, 32, 31, 37, 34, 3);
  bags(m, 44, 31, 49, 34, 3);
  m.box(26, 30, 1, 28, 31, 6, WOOD_DARK);
  for (int x = 25; x < 30; ++x) m.box(x, 31, 1, x + 1, 32, 6, (x % 2) ? STEEL_DARK : WOOD);
  crates(m, 56, 26, 2, 2, 2, false);
  flag(m, 62, 40, 26);
  return m;
}

// Field post office (2 x 2): a wall tent with a sign, mail sacks, a field car
// and the telephone line on its pole.
VoxelModel makeCampPost(const FactionLook&) {
  VoxelModel m(48, 48, 28);
  wallTent(m, 6, 6, 30, 22, 7, TENT, TENT_DARK);
  m.box(30, 12, 9, 31, 18, 13, TEAM);  // the sign over the door
  m.box(31, 13, 10, 32, 17, 12, MARK_WHITE);
  for (int i = 0; i < 5; ++i) {
    const int x = 32 + (i % 3) * 3, y = 10 + (i / 3) * 4;
    m.box(x, y, 1, x + 3, y + 3, 3 + (i % 2), TENT_DARK);  // sacks
    m.set(x + 1, y + 1, 3 + (i % 2), TENT);
  }
  fieldCar(m, 8, 32);
  m.box(42, 40, 1, 43, 41, 26, WOOD_DARK);
  m.box(39, 40, 24, 46, 41, 25, WOOD_DARK);
  crates(m, 30, 30, 2, 2, 1, false);
  return m;
}

// Supply dump (3 x 2, the logistics warehouse): a big store tent, crates
// stacked under tarpaulins, a lorry backed up to unload.
VoxelModel makeCampWarehouse(const FactionLook&) {
  VoxelModel m(72, 48, 26);
  wallTent(m, 4, 4, 48, 22, 8, TENT, TENT_DARK);
  crates(m, 52, 4, 4, 4, 3, true);
  crates(m, 6, 30, 3, 3, 2, true);
  jerrycans(m, 22, 30, 4, 3, 2);
  lorry(m, 36, 32, 0);
  drums(m, 62, 28, 3, 3, 552);
  return m;
}

// Logistics office (3 x 3), what a side puts up on a point it has taken: an
// office tent with an awning, stores in the open, drums, a lorry and a flag.
VoxelModel makeCampOffice(const FactionLook&) {
  VoxelModel m(72, 72, 30);
  wallTent(m, 6, 6, 38, 24, 8, TENT, TENT_DARK);
  fly(m, 12, 30, 34, 40, 9, TENT_DARK, TENT);
  m.box(15, 33, 1, 31, 36, 4, WOOD);  // the counter
  crates(m, 46, 6, 4, 4, 2, true);
  crates(m, 46, 24, 3, 3, 3, false);
  drums(m, 48, 40, 4, 3, 562, 2);
  lorry(m, 8, 52, 0);
  // Stakes and wire round the stores.
  for (int x = 44; x < 72; x += 5) m.box(x, 2, 1, x + 1, 3, 6, WOOD_DARK);
  for (int y = 2; y < 52; y += 5) m.box(70, y, 1, 71, y + 1, 6, WOOD_DARK);
  for (int x = 44; x < 71; ++x) m.set(x, 2, 5, STEEL_DARK);
  for (int y = 2; y < 52; ++y) m.set(70, y, 5, STEEL_DARK);
  flag(m, 62, 60, 30);
  return m;
}

// Field workshop (4 x 3, the factory): a big canvas fly over a tank with its
// engine deck open, an A-frame hoist lifting the engine out, the workshop
// lorry with its side down, spare wheels, track links and drums.
VoxelModel makeCampFactory(const FactionLook& look) {
  VoxelModel m(96, 72, 34);
  // The tank under repair: hull, tracks, the turret beside it on the ground.
  m.box(14, 16, 1, 48, 19, 6, TRACK_A);
  m.box(14, 31, 1, 48, 34, 6, TRACK_A);
  for (int x = 15; x < 48; x += 2) {
    m.set(x, 16, 1, TRACK_B);
    m.set(x, 33, 1, TRACK_B);
  }
  m.box(13, 19, 3, 49, 31, 11, BASE);
  m.box(36, 21, 11, 46, 29, 12, STEEL_DARK);  // the open engine deck
  dome(m, 60.0f, 40.0f, 1.0f, 7.0f, 6.0f, 6.0f, BASE);
  cylX(m, 66.0f, 80.0f, 40.0f, 4.0f, 1.0f, STEEL_DARK);
  // A-frame hoist over the engine deck, the engine on the chain.
  for (int y : {14, 35}) {
    for (int z = 0; z < 26; ++z) {
      m.set(36 + z / 5, y, 1 + z, WOOD_DARK);
      m.set(46 - z / 5, y, 1 + z, WOOD_DARK);
    }
  }
  m.box(40, 14, 26, 43, 36, 27, WOOD_DARK);
  m.box(41, 24, 18, 42, 26, 26, STEEL_DARK);  // chain
  m.box(38, 22, 13, 45, 28, 18, STEEL_DARK);  // the engine
  // The fly over it all.
  fly(m, 6, 8, 56, 42, 20, TENT, TENT_DARK);
  // Workshop lorry with its side folded down as a bench.
  lorry(m, 60, 6, 1);
  m.box(60, 17, 6, 78, 21, 7, BASE_DARK);
  m.box(62, 17, 7, 66, 19, 9, STEEL);
  // Spares: wheels, track links, drums, a team-painted tool chest.
  for (int i = 0; i < 4; ++i) cylinder(m, 66.0f + i * 6, 58.0f, 2.6f, 1, 3, RUBBER);
  for (int i = 0; i < 6; ++i) m.box(10 + i * 4, 52, 1, 13 + i * 4, 58, 2, TRACK_A);
  drums(m, 84, 30, 3, 4, 572);
  m.box(36, 52, 1, 42, 56, 5, TEAM);
  m.box(36, 52, 5, 42, 56, 6, TEAM_DARK);
  jerrycans(m, 46, 52, 4, 2, 3);
  (void)look;
  return m;
}

// A field bunker (2 x 2, as the pillbox): walls of sandbags, a roof of logs
// under earth and turf, a dark firing slit all round, the way in at the back.
VoxelModel makeCampBunker(const FactionLook&) {
  VoxelModel m(48, 48, 22);
  // Earth thrown up round it.
  for (int y = 0; y < 48; ++y)
    for (int x = 0; x < 48; ++x) {
      const float d = std::max(std::abs(x + 0.5f - 24.0f), std::abs(y + 0.5f - 24.0f));
      const float berm = std::clamp((23.5f - d) * 0.8f, 0.0f, 6.0f);
      for (int z = 0; z < static_cast<int>(berm); ++z) m.set(x, y, z, z == static_cast<int>(berm) - 1 ? EARTH : EARTH_DARK);
    }
  // Sandbag walls, a slit between the courses.
  bags(m, 9, 9, 39, 39, 12);
  for (int x = 11; x < 37; ++x)
    for (int y = 11; y < 37; ++y)
      for (int z = 1; z <= 12; ++z) m.set(x, y, z, 0);
  for (int x = 12; x < 36; ++x) {
    if (x % 8 > 5) continue;
    for (int z = 8; z < 10; ++z) {
      m.set(x, 9, z, WINDOW);
      m.set(x, 10, z, WINDOW);
      m.set(9, x, z, WINDOW);
      m.set(10, x, z, WINDOW);
      m.set(38, x, z, WINDOW);
      m.set(37, x, z, WINDOW);
    }
  }
  // Log roof: logs across, earth over them, sods on top.
  for (int y = 7; y < 41; y += 2) cylX(m, 7.0f, 41.0f, y + 1.0f, 13.5f, 1.0f, (y % 4) ? WOOD : WOOD_DARK);
  for (int i = 0; i < 4; ++i) m.box(8 + i, 8 + i, 14 + i, 40 - i, 40 - i, 15 + i, i < 2 ? EARTH : EARTH_DARK);
  speckle(m, EARTH, DRY_GRASS, BUSH, 581, 18, 10);
  // The way in, behind: a trench with timber sides.
  for (int x = 21; x < 27; ++x)
    for (int y = 37; y < 48; ++y)
      for (int z = 0; z < 13; ++z) m.set(x, y, z, 0);
  for (int y = 39; y < 48; ++y) {
    m.box(20, y, 0, 21, y + 1, 5, WOOD_DARK);
    m.box(27, y, 0, 28, y + 1, 5, WOOD_DARK);
  }
  m.box(22, 38, 2, 26, 39, 9, WINDOW);
  return m;
}

// Its machine gun: on a tripod on the roof, behind a low ring of sandbags.
VoxelModel makeCampBunkerGun(const FactionLook&) {
  VoxelModel m(48, 48, 26);
  for (int y = 18; y < 30; ++y)
    for (int x = 18; x < 30; ++x) {
      const float d = std::hypot(x + 0.5f - 24.0f, y + 0.5f - 24.0f);
      if (d >= 4.5f && d < 6.0f && !(x < 21 && std::abs(y + 0.5f - 24.0f) < 2.0f))
        for (int z = 18; z < 21; ++z) m.set(x, y, z, ((x + y + z) % 3) ? SANDBAG : SANDBAG_DARK);
    }
  m.box(23, 23, 18, 25, 25, 20, STEEL_DARK);  // tripod and receiver
  m.box(25, 23, 20, 32, 24, 21, STEEL);       // barrel
  m.box(21, 23, 18, 23, 25, 21, UNIFORM);     // the gunner, crouched
  m.box(21, 23, 21, 23, 25, 22, HELMET);
  return m;
}

}  // namespace pioneer::art
