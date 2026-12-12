// Pioneer Engine - railways (9.29): lines through the map, the track laid along them in pieces.
//
// A railway is a polyline (Map::railways, saved with the map). Its look is made from it, like a fence's from its
// barrier: track pieces (sleepers and rails) every half tile or so, each turned along the line and stretched to fit,
// so curves are smooth; where the line crosses a road a level crossing; over water a girder span; a buffer stop at
// each end that stops inside the map. Under it a bed of ballast (a gravel mark, never saved). Trains follow the
// same line (Simulation, trains.cpp).
#include <algorithm>
#include <cmath>

#include "pioneer/map/map.hpp"

namespace pioneer {

namespace {
float len2(Vec2f v) { return std::sqrt(v.x * v.x + v.y * v.y); }
int16_t yawOf(Vec2f d) {
  float a = std::atan2(d.y, d.x);
  if (a < 0) a += 6.2831853f;
  return static_cast<int16_t>(static_cast<int>(std::lround(a / 6.2831853f * ANGLE_FULL)) & (ANGLE_FULL - 1));
}
}  // namespace

float Map::railLength(size_t line) const {
  if (line >= railways.size()) return 0;
  const std::vector<Vec2f>& p = railways[line].pts;
  float L = 0;
  for (size_t i = 1; i < p.size(); ++i) L += len2(p[i] - p[i - 1]);
  return L;
}

Vec2f Map::railPoint(size_t line, float s, Vec2f* dir) const {
  if (line >= railways.size() || railways[line].pts.empty()) return {0, 0};
  const std::vector<Vec2f>& p = railways[line].pts;
  if (p.size() == 1) return p[0];
  s = std::max(0.0f, s);
  for (size_t i = 1; i < p.size(); ++i) {
    const float l = len2(p[i] - p[i - 1]);
    if (s <= l || i + 1 == p.size()) {
      const float t = l > 1e-6f ? std::min(1.0f, s / l) : 0.0f;
      if (dir) *dir = l > 1e-6f ? (p[i] - p[i - 1]) / l : Vec2f{1, 0};
      return p[i - 1] + (p[i] - p[i - 1]) * t;
    }
    s -= l;
  }
  return p.back();
}

void Map::cutRailways(const std::function<bool(Vec2f)>& cut) {
  std::vector<Railway> out;
  for (const Railway& r : railways) {
    Railway cur;
    for (size_t i = 0; i + 1 < r.pts.size(); ++i) {
      const Vec2f a = r.pts[i], b = r.pts[i + 1];
      const int steps = std::max(1, static_cast<int>(std::ceil(len2(b - a) * 4)));
      for (int k = (i == 0 ? 0 : 1); k <= steps; ++k) {
        const Vec2f q = a + (b - a) * (static_cast<float>(k) / steps);
        if (cut(q)) {
          if (cur.pts.size() >= 2) out.push_back(cur);
          cur.pts.clear();
          continue;
        }
        // Keep the corners, and points every tile or so (pieces are laid again from the line anyway).
        if (k == steps || cur.pts.empty() || k % 4 == 0) cur.pts.push_back(q);
      }
    }
    if (cur.pts.size() >= 2) out.push_back(cur);
  }
  railways = std::move(out);
}

void Map::rebuildRailPieces() {
  std::erase_if(props_, [](const Prop& p) { return p.piece == 2; });
  railTiles_.assign(static_cast<size_t>(width_) * height_, 0);
  const size_t marksBefore = marks.size();
  std::erase_if(marks, [](const GroundMark& g) { return g.rail; });
  bool marksChanged = marks.size() != marksBefore;
  for (Railway& r : railways)
    for (Vec2f& q : r.pts) {  // on the grid map files keep them on, so a map loaded again lays the same pieces
      q.x = std::round(q.x * 256.0f) / 256.0f;
      q.y = std::round(q.y * 256.0f) / 256.0f;
    }
  auto put = [&](PropKind k, uint8_t variant, Vec2f at, Vec2f dir, float len) {
    Prop p;
    p.kind = k;
    p.variant = variant;
    p.x = static_cast<int32_t>(std::lround(at.x * LEPTONS_PER_TILE));
    p.y = static_cast<int32_t>(std::lround(at.y * LEPTONS_PER_TILE));
    if (!inBounds(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT)) return;
    p.yaw = yawOf(dir);
    p.len = static_cast<uint16_t>(std::clamp(static_cast<int>(std::lround(len * 256.0f)), 1, 65535));
    p.piece = 2;
    props_.push_back(p);
  };
  for (size_t line = 0; line < railways.size(); ++line) {
    const Railway& r = railways[line];
    if (r.pts.size() < 2) continue;
    const float L = railLength(line);
    if (L < 0.25f) continue;
    // Pieces of about a tile (the models are a tile long: each is stretched to fit), all alike along this line.
    const int n = std::max(1, static_cast<int>(std::lround(L)));
    const float piece = L / n;
    for (int i = 0; i < n; ++i) {
      Vec2f dir;
      const Vec2f c = railPoint(line, piece * (i + 0.5f), &dir);
      const int tx = static_cast<int>(std::floor(c.x)), ty = static_cast<int>(std::floor(c.y));
      if (!inBounds(tx, ty)) continue;
      railTiles_[static_cast<size_t>(ty) * width_ + tx] = 1;
      const TileInfo& t = info(tx, ty);
      PropKind k = PropKind::RailTrack;
      if (t.waterDepth > 0) k = PropKind::RailBridge;  // a girder span over the water
      else if (t.road) k = PropKind::RailCrossing;
      put(k, static_cast<uint8_t>(i % 2), c, dir, piece + 0.02f);  // a hair long: no seam between pieces
    }
    // Buffer stops where the line ends inside the map (not where it runs off its edge).
    for (int end = 0; end < 2; ++end) {
      const Vec2f a = end ? r.pts.back() : r.pts.front(), b = end ? r.pts[r.pts.size() - 2] : r.pts[1];
      const bool edge = a.x < 1.0f || a.y < 1.0f || a.x > width() - 1.0f || a.y > height() - 1.0f;
      if (!edge) put(PropKind::BufferStop, 0, a + (b - a) / std::max(1e-3f, len2(b - a)) * 0.3f, a - b, 1.0f);
    }
    // The ballast under it (not over water: the span carries the track there).
    GroundMark g;
    g.kind = MarkKind::Gravel;
    g.halfWidth = 0.42f;
    g.rail = true;
    for (int i = 0; i <= n; ++i) {
      const Vec2f c = railPoint(line, piece * i);
      const int tx = static_cast<int>(c.x), ty = static_cast<int>(c.y);
      const bool wet = inBounds(tx, ty) && info(tx, ty).waterDepth > 0;
      if (wet) {
        if (g.pts.size() >= 2) marks.push_back(g);
        g.pts.clear();
        continue;
      }
      g.pts.push_back(c);
    }
    if (g.pts.size() >= 2) marks.push_back(g);
    marksChanged = true;
  }
  if (marksChanged) ++marksRevision;
}

bool Map::layRailway(uint64_t seed, Biome b, MapLayout layout) {
  // Where a railway runs: inland, not in the jungle, on maps big enough for one; on about two maps in five.
  if (b == Biome::Tropical || layoutHasSea(layout) || width_ < 96 || height_ < 96) return false;
  const uint32_t h0 = static_cast<uint32_t>(seed * 0x9E3779B97F4A7C15ULL >> 32) ^ 0x7A11u;
  auto roll = [&](uint32_t salt) { return (h0 * 2654435761u) ^ (salt * 40503u + (h0 >> 7)); };
  if (roll(1) % 100 >= 40) return false;
  const int W = width_, H = height_;
  // What a line would cost to build through each tile: buildings may not be crossed; water takes a bridge; steep
  // ground a cutting; a road a level crossing.
  std::vector<int32_t> cost(static_cast<size_t>(W) * H, 4);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const TileInfo& t = info(x, y);
      int32_t c = 4 + t.slope / 3;
      if (t.waterDepth > 0) c += 60;
      if (t.road) c += 6;
      cost[static_cast<size_t>(y) * W + x] = c;
    }
  std::vector<Vec2i> bridges;  // road bridges: the line keeps off them and their approaches, and so does its grading
  for (const Lot& l : lots) {
    const Vec2i f = lotFootprint(l.kind);
    const bool bridge = l.kind == kBridgeLot || l.kind == kWoodBridgeLot;
    if (bridge) bridges.push_back({l.tx, l.ty});
    const int r = bridge ? 6 : std::max(f.x, f.y) / 2 + 2;
    for (int y = l.ty - r; y <= l.ty + r; ++y)
      for (int x = l.tx - r; x <= l.tx + r; ++x)
        if (inBounds(x, y)) cost[static_cast<size_t>(y) * W + x] = -1;  // never through a building or its yard
  }
  // Where the sides start (the generator's homes, Map::generateTerrain): their bases go up there.
  const int homes[4][2] = {{W * 17 / 100, H / 2}, {W * 83 / 100, H / 2}, {W / 2, H * 17 / 100}, {W / 2, H * 83 / 100}};
  for (const auto& h : homes)
    for (int y = h[1] - 16; y <= h[1] + 16; ++y)
      for (int x = h[0] - 16; x <= h[0] + 16; ++x)
        if (inBounds(x, y)) cost[static_cast<size_t>(y) * W + x] = -1;
  for (const Vec2i& p : supplyPoints)
    for (int y = p.y - 4; y <= p.y + 4; ++y)
      for (int x = p.x - 4; x <= p.x + 4; ++x)
        if (inBounds(x, y)) cost[static_cast<size_t>(y) * W + x] = -1;
  // Across the map, west to east or north to south, entering and leaving in the middle third or so.
  const bool across = roll(2) % 2 == 0;
  const int a = static_cast<int>((across ? H : W) * (0.3f + (roll(3) % 400) / 1000.0f));
  const int z = static_cast<int>((across ? H : W) * (0.3f + (roll(4) % 400) / 1000.0f));
  const Vec2i from = across ? Vec2i{0, a} : Vec2i{a, 0}, to = across ? Vec2i{W - 1, z} : Vec2i{z, H - 1};
  // A* over the tiles (eight ways), the straight steps a little cheaper than the diagonals.
  std::vector<int32_t> g(static_cast<size_t>(W) * H, INT32_MAX);
  std::vector<int32_t> came(static_cast<size_t>(W) * H, -1);
  using Node = std::pair<int64_t, int32_t>;
  std::vector<Node> open;
  auto idx = [&](Vec2i p) { return p.y * W + p.x; };
  auto heur = [&](int i) { return static_cast<int64_t>(std::abs(i % W - to.x) + std::abs(i / W - to.y)) * 40; };
  if (cost[static_cast<size_t>(idx(from))] < 0 || cost[static_cast<size_t>(idx(to))] < 0) return false;
  g[static_cast<size_t>(idx(from))] = 0;
  open.push_back({heur(idx(from)), idx(from)});
  bool found = false;
  while (!open.empty()) {
    std::pop_heap(open.begin(), open.end(), std::greater<Node>());
    const auto [f, cur] = open.back();
    open.pop_back();
    if (cur == idx(to)) {
      found = true;
      break;
    }
    if (f - heur(cur) > g[static_cast<size_t>(cur)]) continue;  // a stale entry
    const int cx = cur % W, cy = cur / W;
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) {
        if (!dx && !dy) continue;
        const int nx = cx + dx, ny = cy + dy;
        if (!inBounds(nx, ny)) continue;
        const int ni = ny * W + nx;
        const int32_t c = cost[static_cast<size_t>(ni)];
        if (c < 0) continue;
        const int32_t step = (dx && dy) ? c * 14 / 10 : c;
        const int32_t ng = g[static_cast<size_t>(cur)] + step * 10;
        if (ng >= g[static_cast<size_t>(ni)]) continue;
        g[static_cast<size_t>(ni)] = ng;
        came[static_cast<size_t>(ni)] = cur;
        open.push_back({ng + heur(ni), ni});
        std::push_heap(open.begin(), open.end(), std::greater<Node>());
      }
  }
  if (!found) return false;
  std::vector<Vec2f> tiles;
  for (int i = idx(to); i >= 0; i = came[static_cast<size_t>(i)]) tiles.push_back({i % W + 0.5f, i / W + 0.5f});
  std::reverse(tiles.begin(), tiles.end());
  if (tiles.size() < 20) return false;
  // Smooth: every sixth tile, then corners cut three times (Chaikin), the ends on the map's edges.
  std::vector<Vec2f> pts;
  for (size_t i = 0; i < tiles.size(); i += 6) pts.push_back(tiles[i]);
  if (pts.back().x != tiles.back().x || pts.back().y != tiles.back().y) pts.push_back(tiles.back());
  for (int it = 0; it < 3; ++it) {
    std::vector<Vec2f> q{pts.front()};
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
      q.push_back(pts[i] * 0.75f + pts[i + 1] * 0.25f);
      q.push_back(pts[i] * 0.25f + pts[i + 1] * 0.75f);
    }
    q.push_back(pts.back());
    pts = std::move(q);
  }
  if (across) pts.front().x = 0.02f, pts.back().x = W - 0.02f;
  else pts.front().y = 0.02f, pts.back().y = H - 0.02f;
  Railway r;
  r.pts = pts;
  // Clear the way: nothing stands on the line (trees, posts, clutter), fences across it are cut.
  auto near = [&](Vec2f q, float d) {
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
      const Vec2f ab = pts[i + 1] - pts[i];
      const float l2 = ab.x * ab.x + ab.y * ab.y;
      const float t = l2 > 1e-6f ? std::clamp(((q.x - pts[i].x) * ab.x + (q.y - pts[i].y) * ab.y) / l2, 0.0f, 1.0f) : 0.0f;
      if (len2(q - (pts[i] + ab * t)) < d) return true;
    }
    return false;
  };
  std::erase_if(props_, [&](const Prop& p) { return p.piece == 0 && near({p.x / 256.0f, p.y / 256.0f}, 1.1f); });
  cutBarriers([&](Vec2f q) { return near(q, 0.9f); });
  // Grade the ground under it: each corner near the line eases toward the line's own smoothed level (a gentle
  // gradient, embankments and cuttings), leaving the river bed alone under the bridges.
  std::vector<float> level;
  const float L = [&] {
    float t = 0;
    for (size_t i = 1; i < pts.size(); ++i) t += len2(pts[i] - pts[i - 1]);
    return t;
  }();
  const int samples = std::max(2, static_cast<int>(L));
  auto along = [&](float s) {
    float left = s;
    for (size_t i = 1; i < pts.size(); ++i) {
      const float l = len2(pts[i] - pts[i - 1]);
      if (left <= l) return pts[i - 1] + (pts[i] - pts[i - 1]) * (l > 0 ? left / l : 0.0f);
      left -= l;
    }
    return pts.back();
  };
  std::vector<float> ground(static_cast<size_t>(samples) + 1);
  for (int i = 0; i <= samples; ++i) {
    const Vec2f q = along(L * i / samples);
    ground[static_cast<size_t>(i)] = std::max(heightAt(q.x * 256, q.y * 256), static_cast<float>(waterLevel_) + kRailDeckLift);
  }
  level.assign(ground.size(), 0);
  for (int i = 0; i <= samples; ++i) {
    float sum = 0;
    int n = 0;
    for (int k = -8; k <= 8; ++k) {
      const int j = std::clamp(i + k, 0, samples);
      sum += ground[static_cast<size_t>(j)];
      ++n;
    }
    level[static_cast<size_t>(i)] = sum / n;
  }
  for (int i = 0; i <= samples; ++i) {
    const Vec2f q = along(L * i / samples);
    for (int cy = static_cast<int>(q.y) - 1; cy <= static_cast<int>(q.y) + 2; ++cy)
      for (int cx = static_cast<int>(q.x) - 1; cx <= static_cast<int>(q.x) + 2; ++cx) {
        if (cx < 0 || cy < 0 || cx >= cornersX() || cy >= cornersY()) continue;
        const float d = len2(Vec2f{static_cast<float>(cx), static_cast<float>(cy)} - q);
        if (d > 2.2f) continue;
        const uint16_t was = corner(cx, cy);
        if (static_cast<int32_t>(was) < waterLevel_) continue;  // the river bed: the span carries the line
        bool nearBridge = false;
        for (const Vec2i& br : bridges) nearBridge = nearBridge || (std::abs(cx - br.x) <= 7 && std::abs(cy - br.y) <= 7);
        if (nearBridge) continue;  // a road bridge's approach keeps its gentle slope
        const float w = d < 1.1f ? 1.0f : (2.2f - d) / 1.1f;
        const float want = level[static_cast<size_t>(i)];
        setCorner(cx, cy, static_cast<uint16_t>(std::clamp(std::lround(was + (want - was) * w * 0.85f), 0L, 65535L)));
      }
  }
  railways.push_back(std::move(r));
  ++revision_;
  return true;
}

}  // namespace pioneer
