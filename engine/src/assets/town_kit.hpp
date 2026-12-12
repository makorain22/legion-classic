#pragma once
// Pioneer Engine - a small modelling kit for the town set (9.28): walls with
// windows and doors, roofs of every kind, shop fronts, porches, towers.
// All at 12 voxels a tile; the front of a building is its +Y face.
//
// Internal to the assets module.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "art_common.hpp"
#include "pioneer/core/rng.hpp"
#include "town_models.hpp"

namespace pioneer::art::town {

inline uint32_t hh(uint32_t a, uint32_t b = 0) { return hash32(a * 2654435761u ^ (b + 0x9e3779b9u)); }
inline float hf(uint32_t a, uint32_t b = 0) { return (hh(a, b) & 0xFFFF) / 65535.0f; }

// Wall rectangle [x0, x1) x [y0, y1).
struct W {
  int x0, y0, x1, y1;
  int cx() const { return (x0 + x1) / 2; }
  int cy() const { return (y0 + y1) / 2; }
};

// What the walls look like.
struct Face {
  int storeys = 2, sh = 7;                 // storeys and their height
  uint8_t wall = PLASTER, plinth = PLASTER_DARK, sill = PLASTER_DARK;
  uint8_t shutter = 0;                     // shutters beside the front and back windows
  uint8_t flowers = 0;                     // window boxes on the front
  int pitch = 4, winW = 2, winH = 3;       // window spacing and size
  int door = -1;                           // the front door's x (-1: the middle; -2: none)
  uint8_t doorColour = WOOD_DARK;
  uint8_t ground = 0;                      // a ground floor in another material
  unsigned sides = 15;                     // windows on: 1 front (+Y), 2 back, 4 +X, 8 -X
  int z0 = 0;                              // where the walls start (a raised floor)
};

// Solid walls with windows punched on the chosen sides, sills, shutters, flowers and a door.
inline void walls(VoxelModel& m, const W& w, const Face& f) {
  const int h = f.storeys * f.sh;
  m.box(w.x0, w.y0, f.z0, w.x1, w.y1, f.z0 + h, f.wall);
  if (f.ground) m.box(w.x0, w.y0, f.z0, w.x1, w.y1, f.z0 + f.sh, f.ground);
  m.box(w.x0, w.y0, f.z0, w.x1, w.y1, f.z0 + 1, f.plinth);
  for (int s = 0; s < f.storeys; ++s) {
    const int z = f.z0 + s * f.sh + std::max(2, f.sh / 3);
    auto row = [&](bool alongX, int fixed, int a0, int a1, bool front, bool back) {
      const int span = a1 - a0;
      const int n = std::max(1, (span - 2) / f.pitch);
      const int used = n * f.pitch - (f.pitch - f.winW);
      int a = a0 + (span - used) / 2;
      for (int i = 0; i < n; ++i, a += f.pitch) {
        for (int dz = 0; dz < f.winH; ++dz)
          for (int da = 0; da < f.winW; ++da) {
            if (alongX) m.set(a + da, fixed, z + dz, WINDOW);
            else m.set(fixed, a + da, z + dz, WINDOW);
          }
        for (int da = 0; da < f.winW; ++da) {
          if (alongX) m.set(a + da, fixed, z - 1, f.sill);
          else m.set(fixed, a + da, z - 1, f.sill);
        }
        if (f.shutter && (front || back) && alongX)
          for (int dz = 0; dz < f.winH; ++dz) {
            const int off = front ? 1 : -1;
            m.set(a - 1, fixed + off, z + dz, f.shutter);
            m.set(a + f.winW, fixed + off, z + dz, f.shutter);
          }
        if (f.flowers && front && alongX && s > 0)
          for (int da = 0; da < f.winW; ++da) {
            m.set(a + da, fixed + 1, z - 1, WOOD_DARK);
            m.set(a + da, fixed + 1, z, f.flowers);
          }
      }
    };
    if (f.sides & 1) row(true, w.y1 - 1, w.x0, w.x1, true, false);
    if (f.sides & 2) row(true, w.y0, w.x0, w.x1, false, true);
    if (f.sides & 4) row(false, w.x1 - 1, w.y0, w.y1, false, false);
    if (f.sides & 8) row(false, w.x0, w.y0, w.y1, false, false);
  }
  if (f.door != -2) {
    const int dx = f.door < 0 ? w.cx() - 1 : f.door;
    m.box(dx, w.y1 - 1, f.z0 + 1, dx + 2, w.y1, f.z0 + std::min(f.sh - 1, 6), f.doorColour);
    m.box(dx - 1, w.y1, f.z0, dx + 3, w.y1 + 1, f.z0 + 1, STONE_D);  // the step
  }
}

// Roofs. `over`: the eaves' overhang. `a`/`b`: the two roof colours in courses.
// A pitched roof, the ridge along X (slopes to front and back); `steep` voxels up per voxel in.
inline void gableX(VoxelModel& m, const W& w, int z, uint8_t a, uint8_t b, uint8_t gable, int steep = 1, int over = 1) {
  const int half = (w.y1 - w.y0) / 2 + over;
  for (int i = 0; i <= half; ++i)
    m.box(w.x0 - over, w.y0 - over + i, z + steep * i, w.x1 + over, w.y1 + over - i, z + steep * i + steep, (i % 2) ? a : b);
  for (int i = 0; i + over < half; ++i) {
    m.box(w.x0, w.y0 + i + 1, z + steep * i, w.x0 + 1, w.y1 - i - 1, z + steep * i + steep, gable);
    m.box(w.x1 - 1, w.y0 + i + 1, z + steep * i, w.x1, w.y1 - i - 1, z + steep * i + steep, gable);
  }
}
// The ridge along Y: the gable end faces the street.
inline void gableY(VoxelModel& m, const W& w, int z, uint8_t a, uint8_t b, uint8_t gable, int steep = 1, int over = 1) {
  const int half = (w.x1 - w.x0) / 2 + over;
  for (int i = 0; i <= half; ++i)
    m.box(w.x0 - over + i, w.y0 - over, z + steep * i, w.x1 + over - i, w.y1 + over, z + steep * i + steep, (i % 2) ? a : b);
  for (int i = 0; i + over < half; ++i) {
    m.box(w.x0 + i + 1, w.y0, z + steep * i, w.x1 - i - 1, w.y0 + 1, z + steep * i + steep, gable);
    m.box(w.x0 + i + 1, w.y1 - 1, z + steep * i, w.x1 - i - 1, w.y1, z + steep * i + steep, gable);
  }
}
// Stepped gables (Flanders, the Baltic): the front and back walls rise in steps above the roof's line.
inline void stepGable(VoxelModel& m, const W& w, int z, uint8_t c, int steep = 2) {
  const int half = (w.x1 - w.x0) / 2;
  for (int i = 0; i < half; i += 2) {
    const int top = z + steep * (i + 2) + 1;
    for (int y : {w.y0, w.y1 - 1}) m.box(w.x0 + i, y, z, w.x1 - i, y + 1, top, c);
  }
}
inline void hip(VoxelModel& m, const W& w, int z, uint8_t a, uint8_t b, int steep = 1, int over = 1) {
  for (int i = 0; w.x0 - over + i < w.x1 + over - i && w.y0 - over + i < w.y1 + over - i; ++i)
    m.box(w.x0 - over + i, w.y0 - over + i, z + steep * i, w.x1 + over - i, w.y1 + over - i, z + steep * i + steep, (i % 2) ? a : b);
}
// A mansard: steep lower slopes with dormers, a low cap.
inline void mansard(VoxelModel& m, const W& w, int z, uint8_t a, uint8_t b, int rows = 5) {
  for (int i = 0; i < rows; ++i) {
    const int in = i < 4 ? i / 2 : i - 2;
    m.box(w.x0 + in, w.y0 + in, z + i, w.x1 - in, w.y1 - in, z + i + 1, (i % 2) ? a : b);
  }
  for (int x = w.x0 + 3; x + 2 < w.x1 - 2; x += 5) m.box(x, w.y1 - 1, z + 1, x + 2, w.y1, z + 3, WINDOW);
}
// A flat roof behind a parapet.
inline void flat(VoxelModel& m, const W& w, int z, uint8_t parapet, int ph = 2, uint8_t top = CONCRETE_DARK) {
  m.box(w.x0, w.y0, z, w.x1, w.y1, z + 1, top);
  m.box(w.x0, w.y0, z + 1, w.x1, w.y0 + 1, z + 1 + ph, parapet);
  m.box(w.x0, w.y1 - 1, z + 1, w.x1, w.y1, z + 1 + ph, parapet);
  m.box(w.x0, w.y0, z + 1, w.x0 + 1, w.y1, z + 1 + ph, parapet);
  m.box(w.x1 - 1, w.y0, z + 1, w.x1, w.y1, z + 1 + ph, parapet);
}
// Thatch: a thick rounded hip hanging low over the eaves.
inline void thatch(VoxelModel& m, const W& w, int z) {
  for (int i = 0; w.x0 - 2 + i < w.x1 + 2 - i && w.y0 - 2 + i < w.y1 + 2 - i; ++i) {
    const int zz = z - 1 + (i < 2 ? i : i * 2 - 2);
    m.box(w.x0 - 2 + i, w.y0 - 2 + i, zz, w.x1 + 2 - i, w.y1 + 2 - i, zz + 2, (i % 3 == 0) ? THATCH_D : THATCH);
  }
}
// Corrugated tin or iron: a pitched roof in ribs.
inline void tin(VoxelModel& m, const W& w, int z, uint8_t a, uint8_t b, bool ridgeX = true, int over = 1) {
  if (ridgeX) {
    const int half = (w.y1 - w.y0) / 2 + over;
    for (int i = 0; i <= half; ++i)
      for (int x = w.x0 - over; x < w.x1 + over; ++x)
        for (int y = w.y0 - over + i; y < w.y1 + over - i; ++y) m.set(x, y, z + i, (x % 2) ? a : b);
    for (int i = 0; i + over < half; ++i) {
      m.box(w.x0, w.y0 + i + 1, z + i, w.x0 + 1, w.y1 - i - 1, z + i + 1, m.get(w.x0, w.y0, z - 1));
      m.box(w.x1 - 1, w.y0 + i + 1, z + i, w.x1, w.y1 - i - 1, z + i + 1, m.get(w.x1 - 1, w.y0, z - 1));
    }
  } else {
    const int half = (w.x1 - w.x0) / 2 + over;
    for (int i = 0; i <= half; ++i)
      for (int y = w.y0 - over; y < w.y1 + over; ++y)
        for (int x = w.x0 - over + i; x < w.x1 + over - i; ++x) m.set(x, y, z + i, (y % 2) ? a : b);
  }
}
// A lean-to roof sloping down to the front (+Y) or back.
inline void leanTo(VoxelModel& m, const W& w, int zLow, int zHigh, uint8_t a, uint8_t b, bool downFront = true) {
  const int n = w.y1 - w.y0;
  for (int i = 0; i < n + 2; ++i) {
    const int y = downFront ? w.y1 - i : w.y0 - 1 + i;
    const int z = zLow + (zHigh - zLow) * i / std::max(1, n + 1);
    m.box(w.x0 - 1, y, z, w.x1 + 1, y + 1, z + 1, (i % 2) ? a : b);
  }
}
inline void chimney(VoxelModel& m, int x, int y, int z0, int z1, uint8_t c = BRICK) {
  m.box(x, y, z0, x + 2, y + 2, z1, c);
  m.box(x, y, z1 - 1, x + 2, y + 2, z1, SOOT);
}
// A dormer window looking out of a roof to the front.
inline void dormer(VoxelModel& m, int x, int y, int z, uint8_t wall, uint8_t roof) {
  m.box(x, y - 3, z, x + 4, y, z + 4, wall);
  m.box(x + 1, y - 1, z + 1, x + 3, y, z + 3, WINDOW);
  for (int i = 0; i < 3; ++i) m.box(x - 1 + i, y - 4, z + 4 + i, x + 5 - i, y + 1, z + 5 + i, roof);
}
// A cone (towers, turrets) and a square pyramid (spires, hipped towers).
inline void cone(VoxelModel& m, float cx, float cy, float r, int z0, int h, uint8_t a, uint8_t b) {
  for (int z = 0; z < h; ++z) cylinder(m, cx, cy, r * (1.0f - static_cast<float>(z) / h) + 0.3f, z0 + z, z0 + z + 1, (z % 2) ? a : b);
}
inline void pyramid(VoxelModel& m, int x0, int y0, int x1, int y1, int z0, uint8_t a, uint8_t b, int steep = 2) {
  for (int i = 0; x0 + i < x1 - i && y0 + i < y1 - i; ++i)
    m.box(x0 + i, y0 + i, z0 + i * steep, x1 - i, y1 - i, z0 + i * steep + steep, (i % 2) ? a : b);
}
// An onion dome on a drum.
inline void onion(VoxelModel& m, float cx, float cy, int z0, float r, uint8_t c, uint8_t drum) {
  cylinder(m, cx, cy, r * 0.7f, z0, z0 + 3, drum);
  const int h = static_cast<int>(r * 2.6f);
  for (int z = 0; z < h; ++z) {
    const float t = static_cast<float>(z) / h;
    const float rr = r * (t < 0.45f ? 0.8f + t * 0.9f : std::max(0.15f, (1.0f - t) * 2.0f));
    cylinder(m, cx, cy, rr, z0 + 3 + z, z0 + 4 + z, c);
  }
  m.box(static_cast<int>(cx), static_cast<int>(cy), z0 + 3 + h, static_cast<int>(cx) + 1, static_cast<int>(cy) + 1, z0 + 7 + h, SIGN_GOLD);
}
// A striped awning sloping out over the pavement from the front at height z.
inline void awning(VoxelModel& m, int x0, int x1, int y, int z, uint8_t a, uint8_t b, int depth = 3) {
  for (int i = 0; i < depth; ++i)
    for (int x = x0; x < x1; ++x) m.set(x, y + i, z - i / 2, ((x / 2) % 2) ? a : b);
  for (int x = x0; x < x1; x += 2) m.set(x, y + depth - 1, z - (depth - 1) / 2 - 1, a);  // the frill
}
// A shop front on the ground floor: big windows, a door, the sign board over them.
inline void shopFront(VoxelModel& m, int x0, int x1, int y, uint8_t frame, uint8_t sign, uint8_t letters, int doorAt = -1) {
  m.box(x0, y, 1, x1, y + 1, 6, frame);
  for (int x = x0 + 1; x < x1 - 1; ++x)
    for (int z = 2; z < 5; ++z) m.set(x, y, z, GLASS_SHOP);
  const int d = doorAt < 0 ? x1 - 3 : doorAt;
  m.box(d, y, 1, d + 2, y + 1, 5, WOOD_DARK);
  m.box(x0, y, 5, x1, y + 1, 7, sign);
  for (int x = x0 + 2; x < x1 - 2; x += 2) m.set(x, y, 6, letters);
  m.box(x0, y + 1, 0, x1, y + 2, 1, STONE_D);  // the step and the pavement's edge
}
// A porch on posts in front of the door.
inline void porch(VoxelModel& m, int x0, int x1, int y, int depth, int h, uint8_t post, uint8_t roof) {
  for (int x : {x0, x1 - 1}) m.box(x, y + depth - 1, 0, x + 1, y + depth, h, post);
  m.box(x0 - 1, y, h, x1 + 1, y + depth + 1, h + 1, roof);
  m.box(x0, y, 0, x1, y + depth, 1, STONE_D);
}
// Balconies on the front, on every storey from the second, with iron railings.
inline void balconies(VoxelModel& m, int x0, int x1, int y, int z0, int sh, int storeys, int every = 7) {
  for (int s = 1; s < storeys; ++s)
    for (int x = x0; x + 4 <= x1; x += every) {
      const int z = z0 + s * sh;
      m.box(x, y, z, x + 5, y + 2, z + 1, CONCRETE_DARK);
      m.box(x, y + 1, z + 1, x + 5, y + 2, z + 3, IRON);
      m.box(x + 1, y + 1, z + 1, x + 4, y + 2, z + 2, 0);
    }
}
// A veranda all round (the tropics): posts and a low roof outside the walls.
inline void veranda(VoxelModel& m, const W& w, int out, int h, uint8_t post, uint8_t floor, uint8_t ra, uint8_t rb, int z0 = 0) {
  const W v{w.x0 - out, w.y0 - out, w.x1 + out, w.y1 + out};
  m.box(v.x0, v.y0, z0, v.x1, v.y1, z0 + 1, floor);
  for (int x = v.x0; x < v.x1; x += 4) {
    m.box(x, v.y0, z0, x + 1, v.y0 + 1, z0 + h, post);
    m.box(x, v.y1 - 1, z0, x + 1, v.y1, z0 + h, post);
  }
  for (int y = v.y0; y < v.y1; y += 4) {
    m.box(v.x0, y, z0, v.x0 + 1, y + 1, z0 + h, post);
    m.box(v.x1 - 1, y, z0, v.x1, y + 1, z0 + h, post);
  }
  for (int i = 0; i <= out; ++i) {
    const W r{v.x0 + i, v.y0 + i, v.x1 - i, v.y1 - i};
    for (int x = r.x0; x < r.x1; ++x)
      for (int y = r.y0; y < r.y1; ++y)
        if (x < w.x0 || x >= w.x1 || y < w.y0 || y >= w.y1) m.set(x, y, z0 + h + i, (i % 2) ? ra : rb);
  }
}
// Posts under a raised floor.
inline void stilts(VoxelModel& m, const W& w, int h, uint8_t c) {
  for (int x = w.x0; x < w.x1; x += 4)
    for (int y = w.y0; y < w.y1; y += 4) m.box(x, y, 0, x + 1, y + 1, h, c);
  for (int x = w.x0; x < w.x1; x += 4) m.box(x, w.y1 - 1, 0, x + 1, w.y1, h, c);
  for (int y = w.y0; y < w.y1; y += 4) m.box(w.x1 - 1, y, 0, w.x1, y + 1, h, c);
}
// Log walls: courses of round logs, the ends crossing at the corners.
inline void logWalls(VoxelModel& m, const W& w, int h, uint8_t a, uint8_t b, int z0 = 0) {
  for (int z = z0; z < z0 + h; ++z) {
    const uint8_t c = (z % 2) ? a : b;
    m.box(w.x0, w.y0, z, w.x1, w.y1, z + 1, c);
    if (z % 2 == 0) {  // the crossing ends
      for (int x : {w.x0 - 1, w.x1}) m.box(x, w.y0, z, x + 1, w.y0 + 1, z + 1, c), m.box(x, w.y1 - 1, z, x + 1, w.y1, z + 1, c);
    } else {
      for (int y : {w.y0 - 1, w.y1}) m.box(w.x0, y, z, w.x0 + 1, y + 1, z + 1, c), m.box(w.x1 - 1, y, z, w.x1, y + 1, z + 1, c);
    }
  }
}
// Carved, painted window frames (eastern log houses).
inline void paintedWindows(VoxelModel& m, const W& w, int z, uint8_t frame, unsigned sides = 3) {
  auto win = [&](int x, int y, bool alongX) {
    for (int dz = -1; dz <= 3; ++dz)
      for (int da = -1; da <= 2; ++da) {
        const bool glass = dz >= 0 && dz <= 2 && da >= 0 && da <= 1;
        const uint8_t c = glass ? WINDOW : frame;
        if (dz == 3 && (da == -1 || da == 2)) continue;
        if (alongX) m.set(x + da, y, z + dz, c);
        else m.set(x, y + da, z + dz, c);
      }
  };
  for (int x = w.x0 + 3; x + 3 < w.x1; x += 6) {
    if (sides & 1) win(x, w.y1 - 1, true);
    if (sides & 2) win(x, w.y0, true);
  }
}
// Half-timbering over the plaster of a wall band [z0, z1).
inline void timbers(VoxelModel& m, const W& w, int z0, int z1, uint8_t beam = WOOD_DARK) {
  auto put = [&](int x, int y, int z) {
    const uint8_t c = m.get(x, y, z);
    if (c != 0 && c != WINDOW && c != GLASS_SHOP && c != WOOD_DARK && c != beam) m.set(x, y, z, beam);
  };
  for (int z = z0; z < z1; ++z) {
    const bool rail = z == z0 || z == z1 - 1;
    for (int x = w.x0; x < w.x1; ++x) {
      const bool post = (x - w.x0) % 4 == 0 || x == w.x1 - 1;
      const bool brace = ((x - w.x0) % 4) == ((z - z0) % 4);
      if (rail || post || brace) put(x, w.y0, z), put(x, w.y1 - 1, z);
    }
    for (int y = w.y0; y < w.y1; ++y) {
      const bool post = (y - w.y0) % 4 == 0 || y == w.y1 - 1;
      if (rail || post) put(w.x0, y, z), put(w.x1 - 1, y, z);
    }
  }
}
// Arches along the ground floor of the front (arcades, cloisters, colonial offices).
inline void arcade(VoxelModel& m, int x0, int x1, int y, int depth, int h, uint8_t c) {
  m.box(x0, y, 0, x1, y + depth, h, c);
  for (int x = x0 + 1; x + 3 <= x1; x += 4)
    for (int z = 0; z < h - 1; ++z) {
      const int narrow = z >= h - 3 ? (z - (h - 3) + 1) / 2 : 0;
      m.box(x + narrow, y, z, x + 3 - narrow, y + depth, z + 1, 0);
    }
  m.box(x0, y, 0, x1, y + depth, 1, STONE_D);
}
// Weathering on the walls and roofs of the town set.
inline void age(VoxelModel& m, uint32_t seed, int pct = 14) {
  weather(m, PLASTER, PLASTER_DARK, CONCRETE_LIGHT, seed, pct, 4);
  weather(m, PL_CREAM, PL_CREAM_D, PLASTER, seed + 3, pct, 3);
  weather(m, PL_OCHRE, PL_OCHRE_D, PL_CREAM, seed + 4, pct, 3);
  weather(m, PL_PINK, PL_PINK_D, PL_CREAM, seed + 5, pct, 3);
  weather(m, PL_BLUE, PL_BLUE_D, PL_GREY, seed + 6, pct, 3);
  weather(m, PL_GREY, PL_GREY_D, PLASTER, seed + 7, pct, 3);
  weather(m, PL_GREEN, PL_GREEN_D, PL_CREAM, seed + 8, pct, 3);
  weather(m, WHITEWASH, WHITEWASH_D, PL_CREAM, seed + 9, pct, 2);
  weather(m, BRICK, BRICK_DARK, RUST, seed + 10, pct, 4);
  weather(m, BRICK_RED, BRICK_RED_D, BRICK, seed + 11, pct, 4);
  weather(m, BRICK_YELLOW, BRICK_YELLOW_D, PL_OCHRE, seed + 12, pct, 4);
  weather(m, STONE, STONE_D, STONE_L, seed + 13, pct + 6, 8);
  weather(m, TILE_ROOF, TILE_ROOF_DARK, SOOT, seed + 14, pct - 4, 2);
  weather(m, SLATE, SLATE_D, SOOT, seed + 15, pct - 4, 2);
  weather(m, TILE_BROWN, TILE_BROWN_D, SOOT, seed + 16, pct - 4, 2);
  weather(m, THATCH, THATCH_D, DRY_DARK, seed + 17, pct, 6);
  weather(m, TIN, TIN_D, RUST, seed + 18, pct, 6);
  weather(m, LOG, LOG_D, DEAD_WOOD, seed + 19, pct, 6);
}

}  // namespace pioneer::art::town
