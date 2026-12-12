// Pioneer Engine - how a building looks as it is knocked about (9.29).
//
// Every building, civilian or military, every base building and every bridge piece gets three more looks made
// from its own model: damaged (windows blown in, shell holes, tiles off the roof, scorching), badly damaged (the
// roof fallen in, walls breached, a corner down, rubble inside) and a ruin (walls standing a storey high at most,
// ragged along the top, the inside a heap of rubble and charred timber). Nothing is drawn by hand: the model is
// hollowed out (rooms behind the walls, floors at each storey) and then broken, so a new building gets its
// damaged looks for nothing.
//
// Internal to the assets module. Deterministic: the same model and seed always give the same look.
#include "damage_looks.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <deque>

#include "pioneer/core/rng.hpp"

namespace pioneer::art {

namespace {

bool roofColour(uint8_t c) {
  switch (c) {
    case ROOF: case ROOF_DARK: case ROOF_LIGHT: case TILE_ROOF: case TILE_ROOF_DARK: case SLATE: case SLATE_D:
    case TILE_BROWN: case TILE_BROWN_D: case COPPER: case COPPER_D: case THATCH: case THATCH_D: case TIN: case TIN_D:
    case NIPA:
      return true;
    default:
      return false;
  }
}
bool glassColour(uint8_t c) { return c == WINDOW || c == WINDOW_LIT || c == GLASS || c == GLASS_SHOP; }
bool timberColour(uint8_t c) {
  return c == WOOD || c == WOOD_DARK || c == LOG || c == LOG_D || c == TIMBER_RED || c == TIMBER_RED_D || c == THATCH ||
         c == THATCH_D || c == NIPA || c == BAMBOO || c == BAMBOO_D;
}

// A little deterministic random stream.
struct Dice {
  uint32_t s;
  uint32_t next() { return s = hash32(s * 2654435761u + 0x9e3779b9u); }
  float f() { return (next() & 0xFFFFFF) / 16777216.0f; }
  float range(float a, float b) { return a + (b - a) * f(); }
  int irange(int a, int b) { return b <= a ? a : a + static_cast<int>(next() % static_cast<uint32_t>(b - a + 1)); }
};

class Breaker {
 public:
  Breaker(const VoxelModel& intact, uint32_t seed, int vpt)
      : m(intact), orig(intact), X(intact.sizeX()), Y(intact.sizeY()), Z(intact.sizeZ()), vpt_(vpt), dice{seed ^ 0x5bd1e995u} {
    const size_t n = static_cast<size_t>(X) * Y * Z;
    outside.assign(n, 0);
    depth.assign(n, 0);
    cavity.assign(n, 0);
    thick = vpt >= 24 ? 3 : 2;
    storey = std::max(4, (vpt * 7 + 6) / 12);
  }

  VoxelModel m;
  const VoxelModel orig;  // as built: what was roof stays roof after its inside face is darkened
  int X, Y, Z, vpt_;
  Dice dice;
  int thick = 2, storey = 7;
  std::vector<uint8_t> outside, cavity;
  std::vector<int16_t> depth;
  int wallTop = 0;                        // the highest side-facing wall voxel
  int minX = INT_MAX, minY = INT_MAX, maxX = -1, maxY = -1;  // the plan of what stands
  std::vector<uint8_t> mix;               // rubble colours, weighted by repeats

  size_t at(int x, int y, int z) const { return (static_cast<size_t>(z) * Y + y) * X + x; }
  bool in(int x, int y, int z) const { return x >= 0 && y >= 0 && z >= 0 && x < X && y < Y && z < Z; }
  bool solid(int x, int y, int z) const { return in(x, y, z) && m.get(x, y, z) != 0; }
  bool out(int x, int y, int z) const {
    if (x < 0 || y < 0 || x >= X || y >= Y || z >= Z) return true;  // beyond the sides and the top
    if (z < 0) return false;                                          // the ground
    return outside[at(x, y, z)] != 0;
  }

  // The empty space joined to the open air, and how deep each solid voxel lies under the outside.
  void survey() {
    std::fill(outside.begin(), outside.end(), 0);
    std::fill(depth.begin(), depth.end(), 0);
    std::deque<std::array<int, 3>> q;
    auto seedOut = [&](int x, int y, int z) {
      if (!in(x, y, z) || m.get(x, y, z) || outside[at(x, y, z)]) return;
      outside[at(x, y, z)] = 1;
      q.push_back({x, y, z});
    };
    for (int z = 0; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x)
          if (x == 0 || y == 0 || x == X - 1 || y == Y - 1 || z == Z - 1) seedOut(x, y, z);
    static constexpr int kD[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    while (!q.empty()) {
      const auto c = q.front();
      q.pop_front();
      for (const auto& d : kD) seedOut(c[0] + d[0], c[1] + d[1], c[2] + d[2]);
    }
    for (int z = 0; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          if (!m.get(x, y, z)) continue;
          bool open = false;
          for (const auto& d : kD) open = open || out(x + d[0], y + d[1], z + d[2]);
          if (open) {
            depth[at(x, y, z)] = 1;
            q.push_back({x, y, z});
          }
        }
    while (!q.empty()) {
      const auto c = q.front();
      q.pop_front();
      const int16_t d0 = depth[at(c[0], c[1], c[2])];
      for (const auto& d : kD) {
        const int x = c[0] + d[0], y = c[1] + d[1], z = c[2] + d[2];
        if (!solid(x, y, z) || depth[at(x, y, z)]) continue;
        depth[at(x, y, z)] = static_cast<int16_t>(d0 + 1);
        q.push_back({x, y, z});
      }
    }
    // The walls' height: the middle of the columns' tops, so a tower or a chimney doesn't count as the house.
    minX = minY = INT_MAX;
    maxX = maxY = -1;
    std::vector<int> tops;
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        int top = -1;
        for (int z = 0; z < Z; ++z) {
          const uint8_t c = m.get(x, y, z);
          if (!c) continue;
          minX = std::min(minX, x), maxX = std::max(maxX, x), minY = std::min(minY, y), maxY = std::max(maxY, y);
          if (!roofColour(c) && sideOpen(x, y, z)) top = z;
        }
        if (top >= 0) tops.push_back(top);
      }
    if (!tops.empty()) {
      std::nth_element(tops.begin(), tops.begin() + static_cast<ptrdiff_t>(tops.size() * 6 / 10), tops.end());
      wallTop = tops[tops.size() * 6 / 10];
    }
    if (wallTop < 2) wallTop = std::max(2, Z / 2);
  }
  bool roofAt(int x, int y, int z) const { return roofColour(orig.get(x, y, z)); }
  bool sideOpen(int x, int y, int z) const { return out(x + 1, y, z) || out(x - 1, y, z) || out(x, y + 1, z) || out(x, y - 1, z); }

  // The rooms behind the walls: everything deeper than a wall is thick goes, the inner faces darken and a floor
  // goes in at every storey.
  void hollow() {
    for (int z = 1; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const size_t i = at(x, y, z);
          if (m.get(x, y, z) && depth[i] > thick) {
            cavity[i] = 1;
            m.set(x, y, z, 0);
          }
        }
    static constexpr int kD[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int z = 0; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          if (!m.get(x, y, z) || depth[at(x, y, z)] <= 1) continue;
          bool facesRoom = false;
          for (const auto& d : kD) {
            const int a = x + d[0], b = y + d[1], c = z + d[2];
            facesRoom = facesRoom || (in(a, b, c) && cavity[at(a, b, c)]);
          }
          if (facesRoom) m.set(x, y, z, z == 0 ? INTERIOR_D : INTERIOR);
        }
    // Floors, and the ground floor dark under the rooms.
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        if (in(x, y, 1) && cavity[at(x, y, 1)] && m.get(x, y, 0)) m.set(x, y, 0, INTERIOR_D);
        for (int z = storey; z < Z; z += storey)
          if (cavity[at(x, y, z)]) m.set(x, y, z, WOOD_DARK);
      }
  }

  // The colours rubble is made of: the walls', some roof, timber, ash and soot.
  void gatherMix() {
    std::array<int, 256> wall{}, roof{};
    for (int z = 0; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const uint8_t c = m.get(x, y, z);
          if (!c || depth[at(x, y, z)] != 1 || glassColour(c)) continue;
          (roofColour(c) ? roof : wall)[c]++;
        }
    auto top = [](const std::array<int, 256>& h, int n) {
      std::vector<std::pair<int, int>> v;
      for (int i = 1; i < 256; ++i)
        if (h[static_cast<size_t>(i)] > 0) v.push_back({h[static_cast<size_t>(i)], i});
      std::sort(v.begin(), v.end(), [](auto a, auto b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
      std::vector<uint8_t> out;
      for (int k = 0; k < n && k < static_cast<int>(v.size()); ++k) out.push_back(static_cast<uint8_t>(v[static_cast<size_t>(k)].second));
      return out;
    };
    const std::vector<uint8_t> w = top(wall, 3), r = top(roof, 1);
    // Mostly the walls' own stuff, then dust and ash, a little roof and charred timber (not a speckle of black).
    mix.clear();
    for (size_t k = 0; k < w.size(); ++k)
      for (int i = 0; i < (k == 0 ? 12 : k == 1 ? 5 : 2); ++i) mix.push_back(w[k]);
    if (w.empty()) mix.insert(mix.end(), {STONE, STONE, STONE, STONE_D, STONE_D, CONCRETE});
    for (uint8_t c : r) mix.insert(mix.end(), {c, c});
    mix.insert(mix.end(), {ASH, ASH_D, ASH_D, STONE_D, CHARRED_L, WOOD_DARK});
  }
  uint8_t rubbleAt(int x, int y, int z) const {
    return mix[hash32(static_cast<uint32_t>((z * 131 + y) * 197 + x) ^ dice.s) % mix.size()];
  }

  // A sphere of the shell knocked out; its rim scorched.
  void carve(float cx, float cy, float cz, float r, bool throughFloors = false, bool rim = true) {
    const int r1 = static_cast<int>(std::ceil(r + 1.5f));
    for (int z = std::max(1, static_cast<int>(cz) - r1); z <= static_cast<int>(cz) + r1 && z < Z; ++z)
      for (int y = std::max(0, static_cast<int>(cy) - r1); y <= static_cast<int>(cy) + r1 && y < Y; ++y)
        for (int x = std::max(0, static_cast<int>(cx) - r1); x <= static_cast<int>(cx) + r1 && x < X; ++x) {
          const uint8_t c = m.get(x, y, z);
          if (!c) continue;
          const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = (z + 0.5f - cz) * 1.15f;
          const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
          const float jag = ((hash32(static_cast<uint32_t>(at(x, y, z)) ^ dice.s) & 255) / 255.0f - 0.5f) * 0.9f;
          const bool shell = depth[at(x, y, z)] > 0 && depth[at(x, y, z)] <= thick + 1;
          if (d < r + jag && (shell || throughFloors)) m.set(x, y, z, 0);
          else if (rim && d < r + 1.4f && shell && depth[at(x, y, z)] == 1 && !glassColour(c) && !roofColour(c))
            m.set(x, y, z, (hash32(static_cast<uint32_t>(at(x, y, z)) * 7u) % 3) ? SOOT : CHARRED_L);
        }
  }

  // Wall voxels facing out sideways, from z0 to z1 (the candidates for a shell hole).
  std::vector<std::array<int, 3>> wallFaces(int z0, int z1) const {
    std::vector<std::array<int, 3>> v;
    for (int z = std::max(1, z0); z <= z1 && z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const uint8_t c = m.get(x, y, z);
          if (c && !roofColour(c) && depth[at(x, y, z)] == 1 && sideOpen(x, y, z)) v.push_back({x, y, z});
        }
    return v;
  }
  std::vector<std::array<int, 3>> roofFaces() const {
    std::vector<std::array<int, 3>> v;
    for (int z = 1; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const uint8_t c = m.get(x, y, z);
          if (c && roofColour(c) && out(x, y, z + 1)) v.push_back({x, y, z});
        }
    return v;
  }

  // Windows blown in: through the wall into the room behind (a few keep a dark pane).
  void blowWindows(int percent) {
    std::vector<std::array<int, 3>> panes;
    for (int z = 1; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x)
          if (glassColour(m.get(x, y, z)) && depth[at(x, y, z)] == 1) panes.push_back({x, y, z});
    for (const auto& p : panes) {
      const uint32_t h = hash32(static_cast<uint32_t>(at(p[0], p[1], p[2])) ^ (dice.s * 31u));
      if (static_cast<int>(h % 100) >= percent) {
        if (h % 7 == 0) m.set(p[0], p[1], p[2], INTERIOR_D);  // a pane gone dark
        continue;
      }
      static constexpr int kSide[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      bool done = false;
      for (const auto& s : kSide) {
        if (done || !out(p[0] + s[0], p[1] + s[1], p[2])) continue;
        for (int k = 0; k <= thick; ++k) {
          const int x = p[0] - s[0] * k, y = p[1] - s[1] * k;
          if (in(x, y, p[2]) && depth[at(x, y, p[2])] > 0 && depth[at(x, y, p[2])] <= thick + 1) m.set(x, y, p[2], 0);
        }
        done = true;
      }
      if (!done) m.set(p[0], p[1], p[2], 0);
      // Smoke has blackened the wall above some.
      if (h % 3 == 0)
        for (int k = 1; k <= 2; ++k)
          if (solid(p[0], p[1], p[2] + k) && depth[at(p[0], p[1], p[2] + k)] == 1 && !roofColour(m.get(p[0], p[1], p[2] + k)))
            m.set(p[0], p[1], p[2] + k, SOOT);
    }
  }

  // A heap of rubble on the ground, mounded in the middle.
  void heap(float cx, float cy, float rx, float ry, float h) {
    for (int y = std::max(0, static_cast<int>(cy - rx - ry)); y < Y && y <= cy + rx + ry; ++y)
      for (int x = std::max(0, static_cast<int>(cx - rx - ry)); x < X && x <= cx + rx + ry; ++x) {
        const float dx = (x + 0.5f - cx) / std::max(0.5f, rx), dy = (y + 0.5f - cy) / std::max(0.5f, ry);
        const float d2 = dx * dx + dy * dy;
        if (d2 >= 1.0f) continue;
        const float n = ((hash32(static_cast<uint32_t>(y * X + x) ^ (dice.s * 13u)) & 255) / 255.0f);
        const int top = static_cast<int>(h * std::pow(1.0f - d2, 0.7f) + n * 1.2f);
        for (int z = 0; z < top && z < Z; ++z)
          if (!m.get(x, y, z)) m.set(x, y, z, rubbleAt(x, y, z));
      }
  }

  // A burnt beam from a to b, lying on whatever is under it.
  void beam(float x0, float y0, float x1, float y1, int zLift) {
    const int steps = static_cast<int>(std::max(std::abs(x1 - x0), std::abs(y1 - y0))) + 1;
    for (int i = 0; i <= steps; ++i) {
      const int x = static_cast<int>(x0 + (x1 - x0) * i / steps), y = static_cast<int>(y0 + (y1 - y0) * i / steps);
      if (x < 0 || y < 0 || x >= X || y >= Y) continue;
      int z = Z - 1;
      while (z > 0 && !m.get(x, y, z - 1)) --z;
      z = std::min(Z - 1, z + zLift);
      if (!m.get(x, y, z)) m.set(x, y, z, (i % 5 == 2) ? CHARRED_L : CHARRED);
    }
  }

  int roofBase(int x, int y) const {
    for (int z = 0; z < Z; ++z)
      if (roofAt(x, y, z)) return z;
    return INT_MAX;
  }
  // How high rubble heaps: by the walls of a storey or two, never by a tower.
  float heapScale() const { return static_cast<float>(std::min(wallTop, storey * 2)); }

  // --- The three looks -------------------------------------------------------------------------------------------
  void damaged() {
    blowWindows(72);
    const auto walls = wallFaces(2, std::max(2, wallTop - 1));
    const int holes = static_cast<int>(2 + (X * Y) / std::max(1, vpt_ * vpt_ * 3));
    for (int k = 0; k < holes && !walls.empty(); ++k) {
      const auto& w = walls[dice.next() % walls.size()];
      carve(w[0] + 0.5f, w[1] + 0.5f, w[2] + 0.5f, dice.range(1.2f, 2.2f) * vpt_ / 12.0f);
      if (dice.f() < 0.6f) heap(w[0] + 0.5f, w[1] + 0.5f, 2.2f * vpt_ / 12, 2.2f * vpt_ / 12, 1.6f * vpt_ / 12);
    }
    const auto roof = roofFaces();
    const int patches = static_cast<int>(roof.size() / 60) + 2;
    for (int k = 0; k < patches && !roof.empty(); ++k) {
      const auto& r = roof[dice.next() % roof.size()];
      carve(r[0] + 0.5f, r[1] + 0.5f, r[2] + 0.5f, dice.range(0.9f, 1.8f) * vpt_ / 12.0f, false, false);
    }
  }

  void badlyDamaged() {
    blowWindows(100);
    // The roof falls in over a good part of the building, leaving charred rafters across the gap.
    const auto roof = roofFaces();
    if (!roof.empty() && maxX >= minX) {
      const float ex = (maxX - minX + 1) * 0.5f, ey = (maxY - minY + 1) * 0.5f;
      const float cx = dice.range(minX + ex * 0.6f, maxX + 1 - ex * 0.6f), cy = dice.range(minY + ey * 0.6f, maxY + 1 - ey * 0.6f);
      const float rx = ex * dice.range(0.55f, 0.85f), ry = ey * dice.range(0.55f, 0.85f);
      std::vector<int> base(static_cast<size_t>(X) * Y, INT_MAX);
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) base[static_cast<size_t>(y) * X + x] = roofBase(x, y);
      const bool ridgeX = (maxX - minX) >= (maxY - minY);
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
          const float n = (((hash32(static_cast<uint32_t>(y * X + x) ^ dice.s) & 255) / 255.0f) - 0.5f) * 0.25f;
          if (dx * dx + dy * dy > 1.0f + n) continue;
          const int b = base[static_cast<size_t>(y) * X + x];
          if (b == INT_MAX) continue;
          for (int z = b; z < Z; ++z) m.set(x, y, z, 0);
          // Floors under the gap fell through too, most of them.
          for (int z = storey; z < b; z += storey)
            if (cavity[at(x, y, z)] && (hash32(static_cast<uint32_t>(at(x, y, z)) ^ dice.s) % 10) < 7) m.set(x, y, z, 0);
          // Rafters: every few voxels across the ridge, along the roof's underside.
          const int along = ridgeX ? x : y;
          if (along % 3 == 0 && (hash32(static_cast<uint32_t>(along) * 977u ^ dice.s) % 10) < 6 && b - 1 >= 1) m.set(x, y, b - 1, CHARRED);
        }
      heap(cx, cy, rx * 0.8f, ry * 0.8f, heapScale() * 0.28f);
    }
    // Walls breached.
    const auto walls = wallFaces(2, std::max(2, wallTop - 2));
    const int breaches = 1 + static_cast<int>(dice.next() % 2);
    for (int k = 0; k < breaches && !walls.empty(); ++k) {
      const auto& w = walls[dice.next() % walls.size()];
      const float r = dice.range(2.8f, 4.2f) * vpt_ / 12.0f;
      carve(w[0] + 0.5f, w[1] + 0.5f, w[2] + 0.5f, r, true);
      heap(w[0] + 0.5f, w[1] + 0.5f, r * 0.9f, r * 0.9f, std::min(r * 0.55f, heapScale() * 0.25f));
    }
    for (int k = 0; k < 3 && !walls.empty(); ++k) {
      const auto& w = walls[dice.next() % walls.size()];
      carve(w[0] + 0.5f, w[1] + 0.5f, w[2] + 0.5f, dice.range(1.2f, 2.0f) * vpt_ / 12.0f);
    }
    // A corner down to below the eaves.
    if (maxX > minX && maxY > minY) {
      const int corner = static_cast<int>(dice.next() % 4);
      const float qx = (corner & 1) ? maxX + 1.0f : static_cast<float>(minX), qy = (corner & 2) ? maxY + 1.0f : static_cast<float>(minY);
      const float rc = std::min(maxX - minX, maxY - minY) * dice.range(0.3f, 0.45f) + 1.0f;
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x) {
          const float d = std::hypot(x + 0.5f - qx, y + 0.5f - qy);
          if (d >= rc) continue;
          const float n = ((hash32(static_cast<uint32_t>(y * X + x) * 3u ^ dice.s) & 255) / 255.0f) * 2.0f;
          const int cut = static_cast<int>(wallTop * (0.35f + 0.55f * d / rc) + n);
          for (int z = std::max(1, cut); z < Z; ++z) m.set(x, y, z, 0);
        }
      heap(qx, qy, rc * 0.8f, rc * 0.8f, heapScale() * 0.22f);
    }
  }

  void ruin() {
    blowWindows(100);
    // Walls stand a storey high at most, ragged along the top, higher at the corners.
    const float base = std::max(storey * 0.8f, std::min(wallTop * 0.42f, storey * 1.4f)), amp = std::min(wallTop * 0.3f, storey * 0.9f);
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        // Low-frequency noise in steps of two voxels: broken courses, not a comb of single voxels.
        float cut = base + (fbm2(x * 0.08f, y * 0.08f, dice.s) - 0.5f) * 2.0f * amp;
        const float corner = std::min({std::hypot(x - minX, y - minY), std::hypot(x - maxX, y - minY), std::hypot(x - minX, y - maxY),
                                       std::hypot(x - maxX, y - maxY)});
        const float reach = vpt_ * 0.45f;
        if (corner < reach) cut += wallTop * 0.25f * (1.0f - corner / reach);  // corners stand longest
        const int c = std::max(2, static_cast<int>(cut) / 2 * 2);
        for (int z = c; z < Z; ++z) m.set(x, y, z, 0);
        // The broken top scorched.
        for (int z = std::min(Z - 1, c - 1); z >= 1; --z)
          if (m.get(x, y, z)) {
            if (hash32(static_cast<uint32_t>(y * X + x) ^ dice.s * 5u) % 2) m.set(x, y, z, roofColour(m.get(x, y, z)) ? CHARRED : SOOT);
            break;
          }
        // Roofs low enough to be under the cut fell in all the same.
        for (int z = 1; z < c && z < Z; ++z)
          if (roofAt(x, y, z) && m.get(x, y, z)) m.set(x, y, z, 0);
      }
    // The inside a heap of what came down, spilling out through the gaps.
    float sx = 0, sy = 0;
    int n = 0, cx0 = INT_MAX, cx1 = -1, cy0 = INT_MAX, cy1 = -1;
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x)
        if (cavity[at(x, y, 1)] || (Z > storey && cavity[at(x, y, std::min(Z - 1, 2))])) {
          sx += x, sy += y, ++n;
          cx0 = std::min(cx0, x), cx1 = std::max(cx1, x), cy0 = std::min(cy0, y), cy1 = std::max(cy1, y);
        }
    if (n > 0) {
      heap(sx / n + 0.5f, sy / n + 0.5f, (cx1 - cx0 + 1) * 0.62f, (cy1 - cy0 + 1) * 0.62f, std::min(base, heapScale()) * 0.6f);
      for (int y = cy0; y <= cy1; ++y)
        for (int x = cx0; x <= cx1; ++x)
          if (cavity[at(x, y, 1)] && !m.get(x, y, 1)) m.set(x, y, 1, rubbleAt(x, y, 1));
    } else if (maxX >= minX) {
      heap((minX + maxX + 1) * 0.5f, (minY + maxY + 1) * 0.5f, (maxX - minX + 1) * 0.5f, (maxY - minY + 1) * 0.5f, base * 0.5f);
    }
    const auto walls = wallFaces(1, 2);
    for (int k = 0; k < 5 && !walls.empty(); ++k) {
      const auto& w = walls[dice.next() % walls.size()];
      const float r = dice.range(1.6f, 2.8f) * vpt_ / 12.0f;
      heap(w[0] + 0.5f, w[1] + 0.5f, r, r, r * 0.8f);
    }
    if (maxX > minX)
      for (int k = 0; k < 4 + (maxX - minX) / std::max(1, vpt_); ++k) {
        const float x0 = dice.range(static_cast<float>(minX), maxX + 1.0f), y0 = dice.range(static_cast<float>(minY), maxY + 1.0f);
        const float a = dice.range(0, kTwoPi), len = dice.range(0.3f, 0.7f) * vpt_;
        beam(x0, y0, x0 + std::cos(a) * len, y0 + std::sin(a) * len, 0);
      }
  }

  // Bridges: railings and the deck's edges go first; a ruin keeps its piers, broken off under the deck.
  void bridge(int state, int deckTop) {
    const int deckBottom = std::max(1, deckTop - 5);
    // Railings and lamps (above the deck): knocked away in runs.
    const int keepRail = state == 1 ? 75 : state == 2 ? 35 : 0;
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        const int run = (x / 3) * 31 + (y / 3) * 17;
        if (static_cast<int>(hash32(static_cast<uint32_t>(run) ^ dice.s) % 100) < keepRail) continue;
        for (int z = deckTop; z < Z; ++z) m.set(x, y, z, 0);
      }
    // Bites out of the deck's edges (the roadway down the middle stays: it is still crossed).
    std::vector<std::array<int, 3>> edges;
    for (int z = deckBottom; z < deckTop && z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x)
          if (m.get(x, y, z) && sideOpen(x, y, z)) edges.push_back({x, y, z});
    const int bites = state == 1 ? 3 : state == 2 ? 7 : 0;
    for (int k = 0; k < bites && !edges.empty(); ++k) {
      const auto& e = edges[dice.next() % edges.size()];
      const float r = state == 1 ? dice.range(1.2f, 2.0f) : dice.range(2.0f, 3.2f);
      for (int z = std::max(0, e[2] - 4); z < std::min(Z, e[2] + 4); ++z)
        for (int y = std::max(0, e[1] - 4); y < std::min(Y, e[1] + 4); ++y)
          for (int x = std::max(0, e[0] - 4); x < std::min(X, e[0] + 4); ++x)
            if (std::hypot(std::hypot(x - e[0], y - e[1]), (z - e[2]) * 1.3f) < r) m.set(x, y, z, 0);
    }
    // Scorching on what is left above the piers.
    for (int z = deckBottom; z < Z; ++z)
      for (int y = 0; y < Y; ++y)
        for (int x = 0; x < X; ++x)
          if (m.get(x, y, z) && out(x, y, z + 1) && hash32(static_cast<uint32_t>(at(x, y, z)) ^ dice.s) % 9 < static_cast<uint32_t>(state * 2))
            m.set(x, y, z, SOOT);
    if (state < 3) return;
    // The span is down: a few jagged pieces of deck stay on the piers; the piers end raggedly under it.
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x) {
        const float n = fbm2(x * 0.2f, y * 0.2f, dice.s + 3);
        const bool keepDeck = n > 0.68f;
        const int cut = keepDeck ? deckTop - 1 - static_cast<int>((1.0f - n) * 4) : deckBottom - 1 - static_cast<int>(n * 6);
        for (int z = std::max(1, cut); z < Z; ++z) m.set(x, y, z, 0);
      }
    for (int y = 0; y < Y; ++y)
      for (int x = 0; x < X; ++x)
        for (int z = std::min(Z - 1, deckTop); z >= 1; --z)
          if (m.get(x, y, z)) {
            if (hash32(static_cast<uint32_t>(y * X + x) ^ dice.s) % 3 == 0) m.set(x, y, z, SOOT);
            break;
          }
  }
};

}  // namespace

VoxelModel wreckLook(const VoxelModel& v, uint32_t seed) {
  VoxelModel m(v.sizeX(), v.sizeY(), v.sizeZ());
  int top = 0;
  for (int z = 0; z < v.sizeZ(); ++z)
    for (int y = 0; y < v.sizeY(); ++y)
      for (int x = 0; x < v.sizeX(); ++x)
        if (v.get(x, y, z)) top = std::max(top, z);
  for (int z = 0; z < v.sizeZ(); ++z)
    for (int y = 0; y < v.sizeY(); ++y)
      for (int x = 0; x < v.sizeX(); ++x) {
        const uint8_t c = v.get(x, y, z);
        if (!c) continue;
        const uint32_t h = hash32(static_cast<uint32_t>((z * v.sizeY() + y) * v.sizeX() + x) ^ seed);
        if (c == GLASS || c == LAMP || c == WINDOW || c == SKIN || c == UNIFORM || c == UNIFORM_DARK || c == UNIFORM_LIGHT ||
            c == HELMET || c == HELMET_DARK || c == CANVAS || c == CANVAS_DARK || c == TENT || c == TENT_DARK || c == BLANKET)
          continue;  // burnt away (crew, glass, canvas)
        if (c == RUBBER && h % 3) continue;  // tyres mostly gone
        const float n = fbm2(x * 0.21f, (y + z) * 0.21f, seed);
        uint8_t out;
        if (c == STEEL || c == STEEL_DARK || c == TRACK_A || c == TRACK_B) out = h % 4 ? RUST : STEEL_DARK;
        else out = n < 0.27f ? RUST : n < 0.6f ? CHARRED : n < 0.84f ? CHARRED_L : (h % 3 ? SOOT : RUST);
        // The roof sagged where it burnt hottest.
        const int sag = z > top - 3 && n > 0.66f ? 1 : 0;
        m.set(x, y, z - sag, out);
      }
  // Holes punched through by the shots that knocked it out.
  for (int k = 0; k < 3; ++k) {
    const uint32_t h = hash32(seed * 31u + static_cast<uint32_t>(k) * 977u);
    const float cx = static_cast<float>(h % static_cast<uint32_t>(std::max(1, v.sizeX()))), cy = static_cast<float>((h >> 8) % static_cast<uint32_t>(std::max(1, v.sizeY())));
    const float cz = static_cast<float>(2 + (h >> 16) % static_cast<uint32_t>(std::max(1, top - 1))), r = 1.3f + (h >> 24) % 3 * 0.4f;
    for (int z = 0; z < v.sizeZ(); ++z)
      for (int y = 0; y < v.sizeY(); ++y)
        for (int x = 0; x < v.sizeX(); ++x)
          if (std::hypot(std::hypot(x + 0.5f - cx, y + 0.5f - cy), z + 0.5f - cz) < r) m.set(x, y, z, 0);
  }
  return m;
}

VoxelModel damagedLook(const VoxelModel& intact, int state, uint32_t seed, Wreckage kind, int voxelsPerTile) {
  if (state <= 0 || intact.sizeX() == 0) return intact;
  state = std::min(state, 3);
  Breaker b(intact, seed * 2654435761u + static_cast<uint32_t>(state) * 40503u, voxelsPerTile);
  b.survey();
  if (kind == Wreckage::Bridge) {
    // The deck: the highest layer nearly as full as the fullest (a viaduct's stands higher than kBridgeDeckZ).
    std::vector<int> layer(static_cast<size_t>(intact.sizeZ()), 0);
    for (int z = 0; z < intact.sizeZ(); ++z)
      for (int y = 0; y < intact.sizeY(); ++y)
        for (int x = 0; x < intact.sizeX(); ++x) layer[static_cast<size_t>(z)] += intact.get(x, y, z) != 0;
    const int most = *std::max_element(layer.begin(), layer.end());
    int deckTop = kBridgeDeckZ;
    for (int z = intact.sizeZ() - 1; z >= 0; --z)
      if (layer[static_cast<size_t>(z)] * 10 >= most * 4) {
        deckTop = z + 1;
        break;
      }
    b.bridge(state, deckTop);
    return b.m;
  }
  b.gatherMix();
  b.hollow();
  if (state == 1) b.damaged();
  else if (state == 2) b.badlyDamaged();
  else b.ruin();
  return b.m;
}

}  // namespace pioneer::art
