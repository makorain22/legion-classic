// Pioneer Engine - fortifications in fine voxels (9.29): the gun pits, the MG nest, the flak position and the
// trench parapets remodelled at 24 voxels a tile (the bunker's and the sandbags' scale) instead of 12. Proper
// rings of sandbags laid in courses, revetted with timber, guns on real carriages and mounts, their crews, ammunition
// and the clutter of a position that has been lived in.
//
// Internal to the assets module.
#include "expansion_models.hpp"

#include <algorithm>
#include <cmath>

#include "pioneer/core/rng.hpp"

namespace pioneer::art {

namespace {

float hf(uint32_t a, uint32_t b = 0) { return (hash32(a * 2654435761u ^ (b + 0x9e3779b9u)) & 0xFFFF) / 65535.0f; }

// A rod of radius r from (x0, y0, z0) to (x1, y1, z1).
void rod(VoxelModel& m, float x0, float y0, float z0, float x1, float y1, float z1, float r, uint8_t c) {
  const float len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  const int steps = std::max(1, static_cast<int>(len * 3));
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const float x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, z = z0 + (z1 - z0) * t;
    const int ri = static_cast<int>(std::ceil(r));
    for (int dz = -ri; dz <= ri; ++dz)
      for (int dy = -ri; dy <= ri; ++dy)
        for (int dx = -ri; dx <= ri; ++dx)
          if (dx * dx + dy * dy + dz * dz <= r * r + 0.25f)
            m.set(static_cast<int>(std::floor(x)) + dx, static_cast<int>(std::floor(y)) + dy, static_cast<int>(std::floor(z)) + dz, c);
  }
}

// One sandbag lying along `yaw`: a squashed, rounded box, darker along its seams.
void bag(VoxelModel& m, float cx, float cy, float cz, float yaw, uint32_t seed, float size = 1.0f) {
  const float hx = 2.1f * size, hy = 1.35f * size, hz = 1.0f * size;
  const float c = std::cos(yaw), s = std::sin(yaw);
  const float tone = hf(seed, 7);
  const uint8_t col = tone < 0.6f ? SANDBAG : tone < 0.88f ? SANDBAG_DARK : DRY_GRASS;
  const int R = static_cast<int>(std::ceil(hx + 1));
  for (int z = static_cast<int>(cz - hz - 1); z <= static_cast<int>(cz + hz + 1); ++z)
    for (int y = static_cast<int>(cy) - R; y <= static_cast<int>(cy) + R; ++y)
      for (int x = static_cast<int>(cx) - R; x <= static_cast<int>(cx) + R; ++x) {
        const float px = x + 0.5f - cx, py = y + 0.5f - cy;
        const float u = (px * c + py * s) / hx, v = (-px * s + py * c) / hy, w = (z + 0.5f - cz) / hz;
        if (std::pow(std::abs(u), 2.4f) + std::pow(std::abs(v), 2.4f) + w * w * (w > 0 ? 1.0f : 0.45f) > 1.0f) continue;
        if (m.get(x, y, z)) continue;  // the bag below stays as it is
        m.set(x, y, z, (std::abs(u) > 0.84f && w < 0.4f) ? static_cast<uint8_t>(SANDBAG_DARK) : col);
      }
}

// A ring of sandbags laid like brickwork, `courses` high, between radii r0 and r1, leaving a gap round `gapAt`
// (radians) `gapWidth` wide (the way in).
void bagRing(VoxelModel& m, float cx, float cy, float r, int courses, float gapAt, float gapWidth, uint32_t seed, float size = 1.0f) {
  const float bagLen = 4.0f * size;
  const int n = std::max(6, static_cast<int>(2 * 3.14159f * r / bagLen));
  for (int k = 0; k < courses; ++k) {
    const float rr = r - k * 0.35f * size;  // each course a little in: the wall leans back
    for (int i = 0; i < n; ++i) {
      const float a = (i + (k % 2) * 0.5f) * 6.2831853f / n;
      float d = std::fmod(std::abs(a - gapAt), 6.2831853f);
      d = std::min(d, 6.2831853f - d);
      if (d < gapWidth * 0.5f) continue;
      bag(m, cx + std::cos(a) * rr, cy + std::sin(a) * rr, 1.0f * size + k * 1.85f * size, a + 1.5708f, seed + k * 131u + i, size);
    }
  }
}

// The pit's floor dug a shade darker, the spoil thrown up round the bags, and timber posts revetting the inside.
void pitFloor(VoxelModel& m, float cx, float cy, float rIn, float rOut, uint32_t seed) {
  for (int y = 0; y < m.sizeY(); ++y)
    for (int x = 0; x < m.sizeX(); ++x) {
      const float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
      const float n = hf(static_cast<uint32_t>(y * 97 + x), seed);
      if (d < rIn) m.set(x, y, 0, n < 0.15f ? MUD_DARK : EARTH_DARK);
      else if (d < rOut + 2.5f) {
        const int h = d < rOut ? 1 : (n < 0.5f ? 1 : 0);  // spoil heaped outside the bags
        for (int z = 0; z < h; ++z) m.set(x, y, z, n < 0.3f ? EARTH_DARK : EARTH);
        if (d > rOut + 0.5f && n > 0.82f) m.set(x, y, h, n > 0.93f ? DRY_GRASS : EARTH);
      }
    }
}
void revetment(VoxelModel& m, float cx, float cy, float r, int h, float gapAt, float gapWidth) {
  const int posts = std::max(6, static_cast<int>(r * 0.9f));
  for (int i = 0; i < posts; ++i) {
    const float a = i * 6.2831853f / posts;
    float d = std::fmod(std::abs(a - gapAt), 6.2831853f);
    d = std::min(d, 6.2831853f - d);
    if (d < gapWidth * 0.5f) continue;
    const int x = static_cast<int>(cx + std::cos(a) * r), y = static_cast<int>(cy + std::sin(a) * r);
    m.box(x, y, 0, x + 1, y + 1, h, (i % 3) ? WOOD_DARK : WOOD);
  }
  // Wattle between the posts: a band of woven brushwood on the inner face.
  for (int i = 0; i < posts * 6; ++i) {
    const float a = i * 6.2831853f / (posts * 6);
    float d = std::fmod(std::abs(a - gapAt), 6.2831853f);
    d = std::min(d, 6.2831853f - d);
    if (d < gapWidth * 0.5f) continue;
    const int x = static_cast<int>(cx + std::cos(a) * (r + 0.4f)), y = static_cast<int>(cy + std::sin(a) * (r + 0.4f));
    for (int z = 1; z < h - 1; ++z)
      if (!m.get(x, y, z)) m.set(x, y, z, ((i + z) % 3) ? WOOD : DRY_DARK);
  }
}

void crate(VoxelModel& m, int x, int y, int z, int w, int d, int h, uint8_t c = WOOD) {
  m.box(x, y, z, x + w, y + d, z + h, c);
  m.box(x, y, z + h - 1, x + w, y + d, z + h, WOOD_DARK);  // the lid
  if (w > 2) m.box(x + w / 2, y, z, x + w / 2 + 1, y + d, z + h, WOOD_DARK);
}
// Shells stood on end, and spent cases.
void shells(VoxelModel& m, int x, int y, int n, int h) {
  for (int i = 0; i < n; ++i) {
    const int sx = x + (i % 3) * 2, sy = y + (i / 3) * 2;
    m.box(sx, sy, 0, sx + 1, sy + 1, h, BRONZE);
    m.set(sx, sy, h, STEEL_DARK);
  }
}

// A man of the crew at 24 voxels a tile, kneeling (h 5) or crouched behind a gun, facing +X.
void crewman(VoxelModel& m, float x, float y, bool kneel, bool loader = false) {
  const int ix = static_cast<int>(x), iy = static_cast<int>(y);
  if (kneel) {
    m.box(ix - 1, iy, 0, ix + 1, iy + 2, 1, UNIFORM_DARK);       // the shin on the ground
    m.box(ix, iy, 1, ix + 1, iy + 2, 3, UNIFORM_DARK);           // thighs
  } else {
    m.box(ix, iy, 0, ix + 1, iy + 2, 3, UNIFORM_DARK);
  }
  m.box(ix, iy, 3, ix + 2, iy + 2, 6, UNIFORM);                  // the body, leaning in
  m.box(ix + 2, iy, 4, ix + 3, iy + 1, 5, loader ? BRONZE : UNIFORM);  // arms (a loader holds a round)
  m.box(ix, iy, 6, ix + 1, iy + 1, 7, SKIN);
  m.box(ix, iy, 7, ix + 2, iy + 2, 8, HELMET);
}

// A spoked wheel on the carriage, along Y.
void gunWheel(VoxelModel& m, float cx, float cz, float r, float y0, float y1) {
  cylY(m, cx, cz, r, y0, y1, RUBBER);
  cylY(m, cx, cz, r * 0.62f, y0, y1, TANK_PAINT_DARK);
  cylY(m, cx, cz, 0.9f, y0 - 0.6f, y1 + 0.6f, STEEL_DARK);
}

}  // namespace

// --- The anti-tank gun pit (2 x 2 tiles at 24 a tile) -------------------------------------------------------------
VoxelModel makeGunPitFine(const FactionLook&, int variant) {
  VoxelModel m(48, 48, 14);
  const float c = 24.0f;
  pitFloor(m, c, c, 16.5f, 21.5f, 11u + static_cast<uint32_t>(variant));
  bagRing(m, c, c, 19.0f, 3, 3.14159f, 0.75f, 300u + static_cast<uint32_t>(variant));     // the way in at the back (-X)
  revetment(m, c, c, 16.5f, 5, 3.14159f, 0.85f);
  // Ammunition: boxes stacked by the way in, shells stood ready, a pile of spent cases.
  crate(m, 8, 12, 1, 4, 3, 3);
  crate(m, 8, 12, 4, 4, 3, 2, WOOD_DARK);
  crate(m, 9, 31, 1, 3, 4, 3);
  shells(m, 13, 9, 6, 4);
  for (int i = 0; i < 7; ++i) m.box(30 + (i * 3) % 7, 32 + (i * 5) % 6, 1, 31 + (i * 3) % 7 + (i % 2), 33 + (i * 5) % 6, 2, i % 3 ? BRONZE : BRONZE_D);
  // A camouflage net on poles over the back, foliage worked into it.
  for (float px : {9.0f, 15.0f})
    for (float py : {10.0f, 38.0f}) rod(m, px, py, 0, px, py, 11, 0.4f, WOOD_DARK);
  for (int y = 9; y < 40; ++y)
    for (int x = 7; x < 17; ++x) {
      const float n = hf(static_cast<uint32_t>(y * 53 + x), 77);
      if (n < 0.55f) m.set(x, y, 11 + (n < 0.1f ? 1 : 0), n < 0.25f ? FOLIAGE : n < 0.4f ? LEAF_DARK : CANVAS_DARK);
    }
  m.box(4, 23, 1, 6, 25, 9, WOOD_DARK);  // a stake with the team pennant
  m.box(6, 23, 7, 9, 24, 9, TEAM);
  return m;
}

VoxelModel makeAtGunFine(const FactionLook& look) {
  VoxelModel m(48, 48, 14);
  const bool soviet = look.styleFor("guns") == ArtStyle::Soviet;
  // The split trail open behind, spades dug in.
  rod(m, 22, 23, 2, 10, 16, 1, 0.8f, TANK_PAINT_DARK);
  rod(m, 22, 25, 2, 10, 32, 1, 0.8f, TANK_PAINT_DARK);
  m.box(9, 15, 0, 11, 18, 2, STEEL_DARK);
  m.box(9, 31, 0, 11, 34, 2, STEEL_DARK);
  // Axle and wheels.
  m.box(23, 19, 2, 25, 29, 3, TANK_PAINT_DARK);
  gunWheel(m, 24, 3.0f, 3.0f, 17, 19);
  gunWheel(m, 24, 3.0f, 3.0f, 29, 31);
  // The cradle and recoil cylinders, the breech behind the shield.
  m.box(20, 22, 4, 29, 26, 6, TANK_PAINT);
  m.box(17, 22, 4, 21, 26, 7, STEEL_DARK);  // breech block
  // The shield: two plates angled back, a notch for the sight; a Soviet gun's taller and flat.
  for (int y = 17; y < 31; ++y) {
    const int top = soviet ? 11 : (std::abs(y - 24) < 2 ? 9 : 10 - std::abs(y - 24) / 4);
    for (int z = 3; z < top; ++z) {
      const int lean = soviet ? 0 : (z - 3) / 3;
      m.set(27 - lean, y, z, TANK_PAINT);
      if (z == top - 1) m.set(27 - lean, y, z, TANK_PAINT_DARK);
    }
  }
  // The barrel: a long tube with its muzzle brake.
  cylX(m, 27, 45, 24, 5.4f, 0.95f, STEEL_DARK);
  cylX(m, 27, 33, 24, 5.4f, 1.4f, TANK_PAINT_DARK);  // the recoil sleeve
  cylX(m, 44, 47.5f, 24, 5.4f, 1.5f, STEEL);
  m.box(21, 22, 7, 23, 26, 8, TEAM);
  // The crew: the layer at the sight, the loader with a round, one at the trail.
  crewman(m, 22, 18, true);
  crewman(m, 18, 27, true, true);
  crewman(m, 13, 22, true);
  return m;
}

VoxelModel makeHowitzerPitFine(const FactionLook& look) {
  VoxelModel m = makeGunPitFine(look, 1);
  crate(m, 30, 8, 1, 5, 3, 3);
  crate(m, 31, 8, 4, 3, 3, 2, WOOD_DARK);
  shells(m, 34, 36, 9, 5);
  return m;
}

VoxelModel makeHowitzerFine(const FactionLook& look) {
  VoxelModel m(48, 48, 18);
  const bool soviet = look.styleFor("guns") == ArtStyle::Soviet;
  rod(m, 22, 22, 2, 6, 12, 1, 1.0f, TANK_PAINT_DARK);
  rod(m, 22, 26, 2, 6, 36, 1, 1.0f, TANK_PAINT_DARK);
  m.box(4, 10, 0, 7, 14, 3, STEEL_DARK);
  m.box(4, 34, 0, 7, 38, 3, STEEL_DARK);
  m.box(22, 17, 3, 25, 31, 4, TANK_PAINT_DARK);
  gunWheel(m, 23, 4.2f, 4.2f, 15, 17.5f);
  gunWheel(m, 23, 4.2f, 4.2f, 30.5f, 33);
  // Shield, then the barrel raised high on its cradle.
  m.box(25, 18, 3, 26, 30, soviet ? 12 : 11, TANK_PAINT);
  m.box(18, 21, 4, 25, 27, 8, TANK_PAINT);  // cradle and recuperator
  for (int i = 0; i < 22; ++i) {
    const float x = 20 + i * 0.86f, z = 7.0f + i * 0.48f;
    const float r = i > 18 ? 1.45f : i < 6 ? 1.6f : 1.2f;
    cylX(m, x, x + 1.0f, 24, z, r, i > 18 ? STEEL : STEEL_DARK);
  }
  m.box(19, 21, 8, 21, 27, 9, TEAM);
  crewman(m, 17, 18, false);
  crewman(m, 14, 27, true, true);
  crewman(m, 10, 22, true);
  return m;
}

// --- The MG nest (one tile) ----------------------------------------------------------------------------------------
VoxelModel makeMgNestFine(const FactionLook&) {
  VoxelModel m(24, 24, 10);
  pitFloor(m, 12, 12, 6.5f, 10.5f, 31u);
  bagRing(m, 12, 12, 8.6f, 3, 3.14159f, 1.1f, 911u, 0.82f);
  // A notch in the top course at the front for the gun.
  for (int y = 10; y < 15; ++y)
    for (int x = 18; x < 24; ++x) m.set(x, y, 5, 0), m.set(x, y, 6, 0);
  crate(m, 6, 15, 1, 3, 2, 2, MIL_GREEN_D);  // ammunition tins
  crate(m, 6, 7, 1, 2, 2, 2, MIL_GREEN_D);
  return m;
}
VoxelModel makeMgFine(const FactionLook&) {
  VoxelModel m(24, 24, 10);
  // The tripod: three legs splayed under the gun.
  rod(m, 15, 12, 4, 18, 9.5f, 1, 0.35f, STEEL_DARK);
  rod(m, 15, 12, 4, 18, 14.5f, 1, 0.35f, STEEL_DARK);
  rod(m, 15, 12, 4, 12, 12, 1, 0.35f, STEEL_DARK);
  // The gun: receiver, butt, perforated jacket and barrel; the belt from the box at its side.
  m.box(13, 11, 4, 17, 13, 6, STEEL_DARK);
  m.box(11, 11, 4, 13, 13, 5, WOOD_DARK);
  cylX(m, 17, 21, 12, 5, 0.75f, STEEL_DARK);
  cylX(m, 21, 23.5f, 12, 5, 0.45f, STEEL);
  m.box(14, 13, 4, 16, 15, 5, MIL_GREEN);  // the belt box
  m.box(15, 13, 5, 16, 14, 6, BRONZE);
  // The gunner lying behind it, the loader beside him.
  m.box(5, 11, 1, 12, 13, 3, UNIFORM);
  m.box(4, 11, 1, 5, 13, 2, BOOT);
  m.box(10, 11, 3, 12, 13, 4, HELMET);
  crewman(m, 11, 15, true, true);
  m.box(15, 11, 6, 16, 12, 7, TEAM);
  return m;
}

// --- The light flak position (one tile) ---------------------------------------------------------------------------
VoxelModel makeFlakPitFine(const FactionLook&) {
  VoxelModel m(24, 24, 10);
  pitFloor(m, 12, 12, 7.5f, 11.0f, 51u);
  bagRing(m, 12, 12, 9.4f, 2, 3.14159f, 1.0f, 512u, 0.85f);
  crate(m, 4, 9, 1, 2, 3, 2, MIL_GREEN_D);  // ammunition magazines
  crate(m, 4, 13, 1, 2, 3, 2, MIL_GREEN_D);
  // A spotter's tripod and a range-finder box.
  rod(m, 16, 5, 0, 16, 5, 4, 0.3f, WOOD_DARK);
  m.box(15, 4, 4, 18, 6, 5, STEEL_DARK);
  return m;
}
VoxelModel makeFlakGunFine(const FactionLook& look) {
  VoxelModel m(24, 24, 18);
  const bool soviet = look.styleFor("guns") == ArtStyle::Soviet;
  // The triangular base on its levelling jacks, the pedestal, the cradle on top.
  rod(m, 12, 12, 1, 6, 6, 1, 0.6f, STEEL_DARK);
  rod(m, 12, 12, 1, 6, 18, 1, 0.6f, STEEL_DARK);
  rod(m, 12, 12, 1, 19, 12, 1, 0.6f, STEEL_DARK);
  cylinder(m, 12, 12, 1.6f, 1, 6, STEEL_DARK);
  m.box(10, 10, 6, 15, 14, 8, TANK_PAINT);
  if (!soviet) m.box(8, 9, 6, 9, 15, 11, TANK_PAINT_DARK);  // the flat shield behind the sights
  // The barrel raised at the sky, the magazine on its side.
  for (int i = 0; i < 12; ++i) {
    const float x = 12.5f + i * 0.62f, z = 8.0f + i * 0.78f;
    m.box(static_cast<int>(x), 11, static_cast<int>(z), static_cast<int>(x) + 1, 13, static_cast<int>(z) + 1, i > 9 ? STEEL : STEEL_DARK);
  }
  m.box(12, 13, 8, 14, 15, 11, MIL_GREEN_D);
  // The layer in his seat, the loader with a fresh magazine.
  m.box(8, 13, 3, 10, 15, 4, STEEL_DARK);
  m.box(8, 13, 4, 10, 15, 7, UNIFORM);
  m.box(8, 13, 7, 9, 14, 8, SKIN);
  m.box(8, 13, 8, 10, 15, 9, HELMET);
  crewman(m, 15, 5, true, true);
  m.box(11, 10, 8, 13, 11, 9, TEAM);
  return m;
}

// --- Trench parapets (one tile, joined by neighbour mask: +X, +Y, -X, -Y) -------------------------------------------
// Drawn over the trench's ground decal in the 3D view: the thrown-up earth on both lips, a line of bags on the
// front lip, timber revetting the sides of the channel and duckboards along its bottom.
VoxelModel makeTrenchParapet(int mask) {
  VoxelModel m(24, 24, 7);
  const float c = 11.5f, half = 3.2f;  // the channel's middle and half its width
  auto inChannel = [&](float x, float y) {
    const float dx = x - c, dy = y - c;
    if (std::abs(dx) <= half && std::abs(dy) <= half) return true;  // the hub
    if ((mask & 1) && dx >= 0 && std::abs(dy) <= half) return true;
    if ((mask & 4) && dx <= 0 && std::abs(dy) <= half) return true;
    if ((mask & 2) && dy >= 0 && std::abs(dx) <= half) return true;
    if ((mask & 8) && dy <= 0 && std::abs(dx) <= half) return true;
    return false;
  };
  for (int y = 0; y < 24; ++y)
    for (int x = 0; x < 24; ++x) {
      const float px = x + 0.5f, py = y + 0.5f;
      if (inChannel(px, py)) {
        // Duckboards: slats across the way the channel runs.
        const bool alongX = std::abs(py - c) <= half && (std::abs(px - c) > half || (mask & 5));
        if ((alongX ? x : y) % 3 != 2 && std::abs((alongX ? py : px) - c) < 1.6f) m.set(x, y, 0, WOOD_DARK);
        continue;
      }
      // Distance to the channel's edge (how far out on the lip).
      float d = 99;
      for (int oy = -6; oy <= 6; ++oy)
        for (int ox = -6; ox <= 6; ++ox)
          if (inChannel(px + ox, py + oy)) d = std::min(d, std::hypot(static_cast<float>(ox), static_cast<float>(oy)));
      if (d > 6.0f) continue;
      const float n = hf(static_cast<uint32_t>(y * 31 + x), static_cast<uint32_t>(mask));
      const int h = static_cast<int>(std::max(0.0f, 3.6f - std::abs(d - 2.6f) * 0.9f) + n * 0.8f);
      for (int z = 0; z < h; ++z) m.set(x, y, z, z == h - 1 ? (n < 0.2f ? DRY_GRASS : EARTH) : EARTH_DARK);
      // Revetting: a board on the channel's side, every other voxel.
      if (d <= 1.2f && (x + y) % 2 == 0) m.box(x, y, 0, x + 1, y + 1, 3, WOOD);
    }
  // Sandbags along the front lip (+X side of the hub and arms facing +X / -Y, the enemy's usual side is anywhere:
  // bags on the lip nearer +X and +Y) - a few, not a wall.
  uint32_t seed = 700u + static_cast<uint32_t>(mask) * 13u;
  for (int i = 0; i < 4; ++i) {
    const float a = i * 1.5708f + 0.785f;
    const float bx = c + std::cos(a) * 6.2f, by = c + std::sin(a) * 6.2f;
    if (!inChannel(bx, by) && hf(seed, static_cast<uint32_t>(i)) < 0.75f) bag(m, bx, by, 3.2f, a + 1.5708f, seed + static_cast<uint32_t>(i), 0.8f);
  }
  return m;
}

}  // namespace pioneer::art
