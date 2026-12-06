#include "pioneer/assets/voxel_mesh.hpp"

#include <algorithm>
#include <cmath>

namespace pioneer {

namespace {

// How crowded the cells just outside a face are (the baker's ambient
// occlusion): edge neighbours count 1, corner neighbours 1/2. Returned x 2.
int occlusion2(const VoxelModel& m, int x, int y, int z, const int n[3], const int t1[3], const int t2[3]) {
  int occ = 0;
  for (int du = -1; du <= 1; ++du)
    for (int dv = -1; dv <= 1; ++dv) {
      if (!du && !dv) continue;
      if (m.get(x + n[0] + du * t1[0] + dv * t2[0], y + n[1] + du * t1[1] + dv * t2[1], z + n[2] + du * t1[2] + dv * t2[2]))
        occ += (du && dv) ? 1 : 2;
    }
  return occ;
}

// --- Smoothing (9.20) ----------------------------------------------------------
// A staircase of voxels one step up for one step across is drawn as the slope
// it stands for, and a staircase in plan (the outline of a drum, a tower or a
// round pit) as the diagonal it stands for. Only true staircases: a step must
// have another step above or below it, so a box keeps its crisp edges, a slab
// on a roof its square ones and a lone ledge stays a ledge.
//
// Corners of a cell's top, as bits: 0 (x0,y0), 1 (x1,y0), 2 (x1,y1), 3 (x0,y1).
// Directions: 0 +X, 1 -X, 2 +Y, 3 -Y (the normal codes of the faces).
constexpr int kDX[4] = {1, -1, 0, 0}, kDY[4] = {0, 0, 1, -1};
constexpr uint8_t kSideCorners[4] = {0x6, 0x9, 0xC, 0x3};  // the top corners on each side
constexpr int kCornerX[4] = {0, 1, 1, 0}, kCornerY[4] = {0, 0, 1, 1};

enum : uint8_t { kFull = 0, kSlope = 1, kDiag = 2 };
struct Shape {
  uint8_t kind = kFull;
  uint8_t corners = 0;  // slope: the top corners brought down to the cell's foot; diag: the corner cut away
};

// The face of a shaped cell on side `dir` (0..3 sides, 4 top, 5 bottom) covers the whole square.
bool fullFace(const Shape& s, int dir) {
  if (s.kind == kFull) return true;
  if (s.kind == kSlope) return dir == 5 || (dir < 4 && !(s.corners & kSideCorners[dir]));
  return dir < 4 && !(s.corners & kSideCorners[dir]);
}

// Normal code for a direction of signs (-1, 0, 1 each): the six axes keep 0..5,
// the slopes and diagonals 6 + (x+1)*9 + (y+1)*3 + (z+1) (the shaders normalise it).
uint8_t normalCode(int x, int y, int z) {
  if (!y && !z && x) return x > 0 ? 0 : 1;
  if (!x && !z && y) return y > 0 ? 2 : 3;
  if (!x && !y && z) return z > 0 ? 4 : 5;
  return static_cast<uint8_t>(6 + (x + 1) * 9 + (y + 1) * 3 + (z + 1));
}
int sgn(float v) { return v > 1e-4f ? 1 : v < -1e-4f ? -1 : 0; }

}  // namespace

void meshNormal(uint8_t code, float out[3]) {
  static const float axes[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  if (code < 6) {
    for (int i = 0; i < 3; ++i) out[i] = axes[code][i];
    return;
  }
  const int k = code - 6;
  const float v[3] = {static_cast<float>(k / 9 - 1), static_cast<float>((k / 3) % 3 - 1), static_cast<float>(k % 3 - 1)};
  const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  for (int i = 0; i < 3; ++i) out[i] = len > 0 ? v[i] / len : 0.0f;
}

std::vector<MeshVertex> meshVoxels(const VoxelModel& model, const VoxelPalette& pal, bool smooth) {
  std::vector<MeshVertex> out;
  const int size[3] = {model.sizeX(), model.sizeY(), model.sizeZ()};
  auto cell = [&](const int p[3]) { return model.get(p[0], p[1], p[2]); };
  auto solid = [&](int x, int y, int z) { return model.get(x, y, z) != 0; };

  // Which cells are drawn shaped.
  std::vector<Shape> shapes;
  auto shapeAt = [&](int x, int y, int z) -> Shape {
    if (shapes.empty() || x < 0 || y < 0 || z < 0 || x >= size[0] || y >= size[1] || z >= size[2]) return {};
    return shapes[(static_cast<size_t>(z) * size[1] + y) * size[0] + x];
  };
  if (smooth) {
    shapes.assign(static_cast<size_t>(size[0]) * size[1] * size[2], Shape{});
    // A step down toward d: open above and beside, the next step down beneath the open side.
    auto step = [&](int x, int y, int z, int d) {
      return solid(x, y, z) && !solid(x, y, z + 1) && !solid(x + kDX[d], y + kDY[d], z) && solid(x + kDX[d], y + kDY[d], z - 1);
    };
    // An outer corner in plan toward directions a and b.
    auto corner = [&](int x, int y, int z, int a, int b) {
      return solid(x, y, z) && !solid(x + kDX[a], y + kDY[a], z) && !solid(x + kDX[b], y + kDY[b], z);
    };
    bool anyShaped = false;
    for (int z = 0; z < size[2]; ++z)
      for (int y = 0; y < size[1]; ++y)
        for (int x = 0; x < size[0]; ++x) {
          if (!solid(x, y, z)) continue;
          Shape s;
          // Slopes: a step with a step above it or below it.
          uint8_t dirs = 0;
          for (int d = 0; d < 4; ++d)
            if (step(x, y, z, d) &&
                (solid(x - kDX[d], y - kDY[d], z + 1) || step(x + kDX[d], y + kDY[d], z - 1, d)))
              dirs |= static_cast<uint8_t>(1 << d);
          const bool opposite = ((dirs & 3) == 3) || ((dirs & 12) == 12);  // a ridge: keep it a flat cap
          if (dirs && !opposite) {
            s.kind = kSlope;
            for (int d = 0; d < 4; ++d)
              if (dirs & (1 << d)) s.corners |= kSideCorners[d];
          } else if (!dirs) {
            // Diagonals in plan: an outer corner with another corner of the same staircase beside it.
            static const int pairs[4][3] = {{3, 1, 0}, {0, 3, 1}, {0, 2, 2}, {1, 2, 3}};  // (a, b, corner bit): -Y-X, +X-Y, +X+Y, -X+Y
            int found = -1, count = 0;
            for (const auto& pr : pairs) {
              const int a = pr[0], b = pr[1];
              if (!solid(x - kDX[a], y - kDY[a], z) || !solid(x - kDX[b], y - kDY[b], z)) continue;
              if (!corner(x, y, z, a, b)) continue;
              const bool next = corner(x + kDX[a] - kDX[b], y + kDY[a] - kDY[b], z, a, b) ||
                                corner(x - kDX[a] + kDX[b], y - kDY[a] + kDY[b], z, a, b);
              if (!next) continue;
              found = pr[2];
              ++count;
            }
            if (count == 1) {
              s.kind = kDiag;
              s.corners = static_cast<uint8_t>(1 << found);
            }
          }
          if (s.kind != kFull) {
            shapes[(static_cast<size_t>(z) * size[1] + y) * size[0] + x] = s;
            anyShaped = true;
          }
        }
    if (!anyShaped) shapes.clear();
  }
  auto shaped = [&](int x, int y, int z) { return shapeAt(x, y, z).kind != kFull; };
  // Is the face of the cell at p toward direction `dir` (0..5) hidden by its neighbour?
  auto hiddenBy = [&](int x, int y, int z, int dir) {
    static const int n[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    const int qx = x + n[dir][0], qy = y + n[dir][1], qz = z + n[dir][2];
    if (!solid(qx, qy, qz)) return false;
    return fullFace(shapeAt(qx, qy, qz), dir ^ 1);
  };

  auto colourOf = [&](uint8_t ci, uint8_t normal, int occ) {
    MeshVertex base{};
    base.normal = normal;
    base.occlusion = static_cast<uint8_t>(occ);
    base.index = ci;
    if (pal.isTeam[ci]) {
      base.team = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(pal.teamLevel[ci] * 100.0f)), 1, 255));
    } else {
      const Rgba c = pal.color[ci];
      base.r = c.r;
      base.g = c.g;
      base.b = c.b;
    }
    base.a = 255;
    return base;
  };

  for (int axis = 0; axis < 3; ++axis) {
    const int ua = (axis + 1) % 3, va = (axis + 2) % 3;
    const int su = size[ua], sv = size[va];
    std::vector<uint32_t> mask(static_cast<size_t>(su) * sv);
    for (int sign = 1; sign >= -1; sign -= 2) {
      const uint8_t normal = static_cast<uint8_t>(axis * 2 + (sign > 0 ? 0 : 1));
      int n[3] = {0, 0, 0}, t1[3] = {0, 0, 0}, t2[3] = {0, 0, 0};
      n[axis] = sign;
      t1[ua] = 1;
      t2[va] = 1;
      for (int slice = 0; slice < size[axis]; ++slice) {
        // Which faces on this slice are open to the air, keyed by what they look like.
        std::fill(mask.begin(), mask.end(), 0u);
        bool any = false;
        for (int v = 0; v < sv; ++v)
          for (int u = 0; u < su; ++u) {
            int p[3];
            p[axis] = slice;
            p[ua] = u;
            p[va] = v;
            const uint8_t ci = cell(p);
            if (!ci) continue;
            if (shaped(p[0], p[1], p[2])) continue;  // drawn on its own below
            if (hiddenBy(p[0], p[1], p[2], normal)) continue;
            if (axis == 2 && sign < 0 && slice == 0) continue;  // resting on the ground: never seen
            const int occ = occlusion2(model, p[0], p[1], p[2], n, t1, t2);
            mask[static_cast<size_t>(v) * su + u] = 0x10000u | (static_cast<uint32_t>(occ) << 8) | ci;
            any = true;
          }
        if (!any) continue;
        // Greedy merge into rectangles.
        for (int v = 0; v < sv; ++v)
          for (int u = 0; u < su;) {
            const uint32_t key = mask[static_cast<size_t>(v) * su + u];
            if (!key) {
              ++u;
              continue;
            }
            int w = 1;
            while (u + w < su && mask[static_cast<size_t>(v) * su + u + w] == key) ++w;
            int h = 1;
            for (; v + h < sv; ++h) {
              bool row = true;
              for (int k = 0; k < w && row; ++k) row = mask[static_cast<size_t>(v + h) * su + u + k] == key;
              if (!row) break;
            }
            for (int dv = 0; dv < h; ++dv)
              for (int du = 0; du < w; ++du) mask[static_cast<size_t>(v + dv) * su + u + du] = 0;

            const uint8_t ci = static_cast<uint8_t>(key & 0xFF);
            const MeshVertex base = colourOf(ci, normal, static_cast<int>((key >> 8) & 0xFF));
            const float plane = static_cast<float>(slice + (sign > 0 ? 1 : 0));
            auto corner = [&](int cu, int cv) {
              MeshVertex m = base;
              float p[3];
              p[axis] = plane;
              p[ua] = static_cast<float>(cu);
              p[va] = static_cast<float>(cv);
              m.x = p[0];
              m.y = p[1];
              m.z = p[2];
              return m;
            };
            const MeshVertex a = corner(u, v), b = corner(u + w, v), c = corner(u + w, v + h), d = corner(u, v + h);
            out.insert(out.end(), {a, b, c, a, c, d});
            u += w;
          }
      }
    }
  }

  // The shaped cells, one by one.
  if (!shapes.empty()) {
    static const int axisOf[6] = {0, 0, 1, 1, 2, 2};
    auto occFor = [&](int x, int y, int z, int dir) {
      int n[3] = {0, 0, 0}, t1[3] = {0, 0, 0}, t2[3] = {0, 0, 0};
      const int axis = axisOf[dir];
      n[axis] = (dir & 1) ? -1 : 1;
      t1[(axis + 1) % 3] = 1;
      t2[(axis + 2) % 3] = 1;
      return occlusion2(model, x, y, z, n, t1, t2);
    };
    auto vert = [&](const MeshVertex& base, float x, float y, float z) {
      MeshVertex m = base;
      m.x = x;
      m.y = y;
      m.z = z;
      return m;
    };
    // A triangle with its normal worked out from its corners (pointing away from `inside`).
    auto tri = [&](uint8_t ci, int occ, const float a[3], const float b[3], const float c[3], const float inside[3]) {
      const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
      float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0];
      const float mid[3] = {(a[0] + b[0] + c[0]) / 3 - inside[0], (a[1] + b[1] + c[1]) / 3 - inside[1], (a[2] + b[2] + c[2]) / 3 - inside[2]};
      if (nx * mid[0] + ny * mid[1] + nz * mid[2] < 0) {
        nx = -nx;
        ny = -ny;
        nz = -nz;
      }
      const MeshVertex base = colourOf(ci, normalCode(sgn(nx), sgn(ny), sgn(nz)), occ);
      out.push_back(vert(base, a[0], a[1], a[2]));
      out.push_back(vert(base, b[0], b[1], b[2]));
      out.push_back(vert(base, c[0], c[1], c[2]));
    };
    for (int z = 0; z < size[2]; ++z)
      for (int y = 0; y < size[1]; ++y)
        for (int x = 0; x < size[0]; ++x) {
          const Shape s = shapeAt(x, y, z);
          if (s.kind == kFull) continue;
          const uint8_t ci = model.get(x, y, z);
          const float fx = static_cast<float>(x), fy = static_cast<float>(y), fz = static_cast<float>(z);
          if (s.kind == kSlope) {
            // Top corners: at the cell's top, or brought down to its foot.
            float c[4][3];
            for (int k = 0; k < 4; ++k) {
              c[k][0] = fx + kCornerX[k];
              c[k][1] = fy + kCornerY[k];
              c[k][2] = fz + ((s.corners >> k) & 1 ? 0.0f : 1.0f);
            }
            const float inside[3] = {fx + 0.5f, fy + 0.5f, fz + 0.01f};
            const int occ = occFor(x, y, z, 4);
            // Split through the one corner left up (an outer corner), else anyhow (a plain slope).
            int k0 = 0;
            for (int k = 0; k < 4; ++k)
              if (!((s.corners >> k) & 1) && ((s.corners >> ((k + 2) & 3)) & 1)) k0 = k;
            tri(ci, occ, c[k0], c[(k0 + 1) & 3], c[(k0 + 2) & 3], inside);
            tri(ci, occ, c[k0], c[(k0 + 2) & 3], c[(k0 + 3) & 3], inside);
            // The foot, where it shows.
            if (z > 0 && !hiddenBy(x, y, z, 5)) {
              const MeshVertex b = colourOf(ci, 5, occFor(x, y, z, 5));
              const MeshVertex q[4] = {vert(b, fx, fy, fz), vert(b, fx + 1, fy, fz), vert(b, fx + 1, fy + 1, fz), vert(b, fx, fy + 1, fz)};
              out.insert(out.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
            }
            // The sides: a square, a triangle where one top corner came down, nothing where both did.
            for (int d = 0; d < 4; ++d) {
              const uint8_t sc = kSideCorners[d];
              int up[2], n = 0;
              for (int k = 0; k < 4; ++k)
                if (sc & (1 << k)) up[n++] = k;
              const bool u0 = !((s.corners >> up[0]) & 1), u1 = !((s.corners >> up[1]) & 1);
              if (!u0 && !u1) continue;
              const int nx = x + kDX[d], ny = y + kDY[d];
              // A face is left out only where the neighbour's face on that side is the same shape (both
              // are then inside); otherwise both are drawn and the part they share is inside the solid.
              if (solid(nx, ny, z)) {
                const Shape o = shapeAt(nx, ny, z);
                if (u0 && u1 && fullFace(o, d ^ 1)) continue;
                // The same profile on the shared side: neither is seen.
                if (o.kind == kSlope) {
                  bool same = true;
                  for (int k : up) {
                    // The neighbour's corner at the same place.
                    const int wx = kCornerX[k] - kDX[d], wy = kCornerY[k] - kDY[d];
                    int kk = 0;
                    for (int j = 0; j < 4; ++j)
                      if (kCornerX[j] == wx && kCornerY[j] == wy) kk = j;
                    if (((s.corners >> k) & 1) != ((o.corners >> kk) & 1)) same = false;
                  }
                  if (same) continue;
                }
              }
              const MeshVertex b = colourOf(ci, static_cast<uint8_t>(d), occFor(x, y, z, d));
              const float p0[3] = {fx + kCornerX[up[0]], fy + kCornerY[up[0]], fz}, p1[3] = {fx + kCornerX[up[1]], fy + kCornerY[up[1]], fz};
              if (u0 && u1) {
                const MeshVertex q[4] = {vert(b, p0[0], p0[1], fz), vert(b, p1[0], p1[1], fz), vert(b, p1[0], p1[1], fz + 1),
                                         vert(b, p0[0], p0[1], fz + 1)};
                out.insert(out.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
              } else {
                const float* top = u0 ? p0 : p1;
                out.insert(out.end(), {vert(b, p0[0], p0[1], fz), vert(b, p1[0], p1[1], fz), vert(b, top[0], top[1], fz + 1)});
              }
            }
          } else {
            // A diagonal cut: the half of the cell away from the cut corner stands.
            int k = 0;
            while (!((s.corners >> k) & 1)) ++k;
            const int a = (k + 1) & 3, b = (k + 2) & 3, c = (k + 3) & 3;
            const float pa[2] = {fx + kCornerX[a], fy + kCornerY[a]}, pb[2] = {fx + kCornerX[b], fy + kCornerY[b]},
                        pc[2] = {fx + kCornerX[c], fy + kCornerY[c]};
            // The cut face, toward the cut corner.
            const int sx = kCornerX[k] ? 1 : -1, sy = kCornerY[k] ? 1 : -1;
            {
              const MeshVertex v = colourOf(ci, normalCode(sx, sy, 0), occFor(x, y, z, sx > 0 ? 0 : 1));
              const MeshVertex q[4] = {vert(v, pa[0], pa[1], fz), vert(v, pc[0], pc[1], fz), vert(v, pc[0], pc[1], fz + 1),
                                       vert(v, pa[0], pa[1], fz + 1)};
              out.insert(out.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
            }
            // Top and foot, unless the same cut stands above or below.
            for (int dir : {4, 5}) {
              const int qz = z + (dir == 4 ? 1 : -1);
              if (dir == 5 && z == 0) continue;
              if (solid(x, y, qz)) {
                const Shape o = shapeAt(x, y, qz);
                if (o.kind == kDiag && o.corners == s.corners) continue;
              }
              const float h = dir == 4 ? fz + 1 : fz;
              const MeshVertex v = colourOf(ci, static_cast<uint8_t>(dir), occFor(x, y, z, dir));
              out.insert(out.end(), {vert(v, pa[0], pa[1], h), vert(v, pb[0], pb[1], h), vert(v, pc[0], pc[1], h)});
            }
            // The two whole sides (away from the cut), where open.
            for (int d = 0; d < 4; ++d) {
              if (kSideCorners[d] & s.corners) continue;
              if (hiddenBy(x, y, z, d)) continue;
              int up[2], n = 0;
              for (int j = 0; j < 4; ++j)
                if (kSideCorners[d] & (1 << j)) up[n++] = j;
              const MeshVertex v = colourOf(ci, static_cast<uint8_t>(d), occFor(x, y, z, d));
              const float x0 = fx + kCornerX[up[0]], y0 = fy + kCornerY[up[0]], x1 = fx + kCornerX[up[1]], y1 = fy + kCornerY[up[1]];
              const MeshVertex q[4] = {vert(v, x0, y0, fz), vert(v, x1, y1, fz), vert(v, x1, y1, fz + 1), vert(v, x0, y0, fz + 1)};
              out.insert(out.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
            }
          }
        }
  }
  return out;
}

VoxelModel halveVoxels(const VoxelModel& m) {
  VoxelModel out((m.sizeX() + 1) / 2, (m.sizeY() + 1) / 2, (m.sizeZ() + 1) / 2);
  for (int z = 0; z < out.sizeZ(); ++z)
    for (int y = 0; y < out.sizeY(); ++y)
      for (int x = 0; x < out.sizeX(); ++x) {
        uint8_t cols[8];
        int n = 0;
        for (int k = 0; k < 8; ++k)
          if (const uint8_t c = m.get(x * 2 + (k & 1), y * 2 + ((k >> 1) & 1), z * 2 + (k >> 2))) cols[n++] = c;
        if (n < 2) continue;
        // Most common colour; ties go to the upper cells (what is seen from above).
        uint8_t best = cols[n - 1];
        int bestCount = 0;
        for (int i = n - 1; i >= 0; --i) {
          int c = 0;
          for (int j = 0; j < n; ++j) c += cols[j] == cols[i];
          if (c > bestCount) {
            bestCount = c;
            best = cols[i];
          }
        }
        out.set(x, y, z, best);
      }
  return out;
}

}  // namespace pioneer
