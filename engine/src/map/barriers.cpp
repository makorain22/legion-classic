// Pioneer Engine - fences, walls and hedges as lines (9.28b).
//
// A barrier is a polyline; its props (the pieces) are made from it, each piece
// stretched so a run has no gaps, corners meet and the free ends get a post.
// Barriers added through Map::addBarrier link up with those already there:
//   - an end within kSnap of another barrier's corner moves onto that corner,
//     else onto its side (the side gets a corner there, so the pieces of both
//     meet at it);
//   - a corner within kCorner of another barrier's corner moves onto it;
//   - the parts of the new one lying along an existing one (closer than
//     kAlong, nearly parallel) are left out: two yards side by side share
//     one fence;
//   - runs of the same kind and look meeting end to end become one run (and
//     one that closes on itself, a ring).

#include <algorithm>
#include <array>
#include <cmath>

#include "pioneer/map/map.hpp"

namespace pioneer {
namespace {

constexpr float kSnap = 0.55f;    // an end this near another barrier links to it
constexpr float kCorner = 0.30f;  // a corner this near another's corner is that corner
constexpr float kAlong = 0.30f;   // a run this near an existing, parallel one is already there
constexpr float kStep = 0.1f;     // sampling along a barrier
constexpr float kPi = 3.14159265f;

float dot(Vec2f a, Vec2f b) { return a.x * b.x + a.y * b.y; }
Vec2f nearestOn(Vec2f p, Vec2f a, Vec2f b, float* tOut = nullptr) {
  const Vec2f d = b - a;
  const float l2 = dot(d, d);
  const float t = l2 > 0 ? std::clamp(dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
  if (tOut) *tOut = t;
  return a + d * t;
}
float dist(Vec2f a, Vec2f b) { return (a - b).length(); }
bool same(Vec2f a, Vec2f b) { return dist(a, b) < 0.01f; }

// The points of a barrier in order, the first again at the end of a ring.
std::vector<Vec2f> path(const Barrier& b) {
  std::vector<Vec2f> p = b.pts;
  if (b.closed && p.size() > 2) p.push_back(p.front());
  return p;
}

// How a kind is laid: the length of a piece as made, how far pieces run past a corner (so thick walls and
// hedges close their corners), the post's look (-1 none), the gate (Count: a gap only) and whether a gate's
// sides get posts.
struct Lay {
  float overlap = 0;
  int post = -1;
  PropKind gate = PropKind::Count;
  int gateVariant = 0;
};
Lay layOf(PropKind k, uint8_t variant) {
  switch (k) {
    case PropKind::WoodFence:
    case PropKind::Fence: return {0.0f, 0, PropKind::FieldGate, 0};
    case PropKind::PicketFence: return {0.0f, variant == 1 ? 2 : variant == 0 ? 1 : 1, PropKind::FieldGate, 0};
    case PropKind::StoneWall: return {0.07f, 3, PropKind::Count, 0};
    case PropKind::Hedge: return {0.15f, -1, PropKind::FieldGate, 0};
    case PropKind::Railing: return {0.07f, 3, PropKind::FieldGate, 1};
    case PropKind::WireFence: return {0.0f, 0, PropKind::FieldGate, 0};   // 9.29: posts at the ends, a field gate
    case PropKind::Wattle: return {0.0f, -1, PropKind::FieldGate, 0};
    case PropKind::DragonsTeeth: case PropKind::Concertina: return {0.0f, -1, PropKind::Count, 0};  // a gap for a way through
    default: return {};
  }
}

int16_t angleOf(Vec2f d) {
  float a = std::atan2(d.y, d.x);
  if (a < 0) a += 2 * kPi;
  return static_cast<int16_t>(static_cast<int>(std::lround(a / (2 * kPi) * ANGLE_FULL)) & (ANGLE_FULL - 1));
}

uint32_t mix(uint32_t h) {
  h ^= h >> 16;
  h *= 0x7feb352dU;
  h ^= h >> 15;
  h *= 0x846ca68bU;
  h ^= h >> 16;
  return h;
}

}  // namespace

bool propIsBarrier(PropKind k) {
  switch (k) {
    case PropKind::Fence: case PropKind::WoodFence: case PropKind::StoneWall: case PropKind::Hedge:
    case PropKind::PicketFence: case PropKind::Railing: case PropKind::VineRow:
    case PropKind::DragonsTeeth: case PropKind::WireFence: case PropKind::Concertina: case PropKind::Wattle: return true;  // 9.29
    default: return false;
  }
}

// The parts of `b` where `cut` is false, as runs (open, unless nothing was cut from a ring).
void Map::splitBarrier(const Barrier& b, const std::function<bool(Vec2f)>& cut, std::vector<Barrier>& out) {
  const std::vector<Vec2f> p = path(b);
  if (p.size() < 2) return;
  // Every corner and a sample every kStep between, each marked kept or cut.
  struct S {
    Vec2f at;
    bool corner, keep;
  };
  std::vector<S> s;
  for (size_t i = 0; i + 1 < p.size(); ++i) {
    const float L = dist(p[i], p[i + 1]);
    const int n = std::max(1, static_cast<int>(std::ceil(L / kStep)));
    for (int k = 0; k < n; ++k) {
      const Vec2f q = p[i] + (p[i + 1] - p[i]) * (static_cast<float>(k) / n);
      s.push_back({q, k == 0, !cut(q)});
    }
  }
  s.push_back({p.back(), true, !cut(p.back())});
  bool any = false;
  for (const S& x : s) any = any || !x.keep;
  if (!any) {
    out.push_back(b);
    return;
  }
  // Where kept meets cut, the edge found more closely.
  auto edge = [&](Vec2f in, Vec2f outside) {
    for (int k = 0; k < 6; ++k) {
      const Vec2f m = (in + outside) * 0.5f;
      if (cut(m)) outside = m;
      else in = m;
    }
    return in;
  };
  std::vector<std::vector<Vec2f>> runs;
  std::vector<Vec2f> cur;
  for (size_t i = 0; i < s.size(); ++i) {
    if (!s[i].keep) {
      if (!cur.empty()) {
        cur.push_back(edge(cur.back(), s[i].at));
        runs.push_back(std::move(cur));
        cur.clear();
      }
      continue;
    }
    if (cur.empty()) cur.push_back(i > 0 ? edge(s[i].at, s[i - 1].at) : s[i].at);
    else if (s[i].corner) cur.push_back(s[i].at);
  }
  if (!cur.empty()) {
    if (cur.size() == 1 || !same(cur.back(), s.back().at)) cur.push_back(s.back().at);
    runs.push_back(std::move(cur));
  }
  // A ring cut somewhere: its last run goes on into its first.
  if (b.closed && runs.size() > 1 && s.front().keep && s.back().keep) {
    std::vector<Vec2f> joined = runs.back();
    joined.insert(joined.end(), runs.front().begin() + 1, runs.front().end());
    runs.front() = std::move(joined);
    runs.pop_back();
  }
  for (auto& r : runs) {
    float len = 0;
    for (size_t i = 0; i + 1 < r.size(); ++i) len += dist(r[i], r[i + 1]);
    if (len < 0.3f) continue;
    Barrier nb;
    nb.kind = b.kind;
    nb.variant = b.variant;
    nb.pts = r;
    for (const Vec2f& g : b.gates)
      for (size_t i = 0; i + 1 < r.size(); ++i)
        if (dist(nearestOn(g, r[i], r[i + 1]), g) < 0.05f) {
          nb.gates.push_back(g);
          break;
        }
    out.push_back(std::move(nb));
  }
}

int Map::addBarrier(Barrier b, bool link) {
  // Repeated points out.
  std::vector<Vec2f> pts;
  for (const Vec2f& q : b.pts)
    if (pts.empty() || !same(pts.back(), q)) pts.push_back(q);
  if (b.closed && pts.size() > 2 && same(pts.front(), pts.back())) pts.pop_back();
  b.pts = std::move(pts);
  if (b.pts.size() < 2) return 0;
  if (!link || b.kind == PropKind::VineRow) {
    barriers.push_back(std::move(b));
    return 1;
  }
  // Only barriers near this one can link to it.
  auto boxOf = [](const Barrier& o) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const Vec2f& q : o.pts) x0 = std::min(x0, q.x), y0 = std::min(y0, q.y), x1 = std::max(x1, q.x), y1 = std::max(y1, q.y);
    return std::array<float, 4>{x0, y0, x1, y1};
  };
  const std::array<float, 4> nb = boxOf(b);
  std::vector<uint8_t> near(barriers.size(), 0);
  for (size_t k = 0; k < barriers.size(); ++k) {
    const std::array<float, 4> o = boxOf(barriers[k]);
    near[k] = o[0] <= nb[2] + 1.0f && o[2] >= nb[0] - 1.0f && o[1] <= nb[3] + 1.0f && o[3] >= nb[1] - 1.0f;
  }
  auto linkable = [&](const Barrier& o) {
    const size_t k = static_cast<size_t>(&o - barriers.data());
    return k < near.size() && near[k] && o.kind != PropKind::VineRow && o.pts.size() >= 2;
  };
  // 1. Corners onto corners, free ends onto corners or sides.
  const size_t last = b.pts.size() - 1;
  for (size_t i = 0; i <= last; ++i) {
    const bool end = !b.closed && (i == 0 || i == last);
    Vec2f& q = b.pts[i];
    float best = end ? kSnap : kCorner;
    Vec2f to = q;
    bool found = false;
    for (const Barrier& o : barriers) {
      if (!linkable(o)) continue;
      for (const Vec2f& v : o.pts)
        if (dist(v, q) < best) best = dist(v, q), to = v, found = true;
    }
    if (!found && end) {
      size_t which = 0, edgeAt = 0;
      for (size_t k = 0; k < barriers.size(); ++k) {
        const Barrier& o = barriers[k];
        if (!linkable(o)) continue;
        const std::vector<Vec2f> op = path(o);
        for (size_t e = 0; e + 1 < op.size(); ++e) {
          const Vec2f n = nearestOn(q, op[e], op[e + 1]);
          if (dist(n, q) < best) best = dist(n, q), to = n, found = true, which = k, edgeAt = e;
        }
      }
      // The side gets a corner where the end meets it, so the pieces of both meet there.
      if (found) barriers[which].pts.insert(barriers[which].pts.begin() + static_cast<long>(edgeAt) + 1, to);
    }
    q = to;
  }
  // 2. What lies along an existing barrier is already there.
  struct Edge {
    Vec2f a, b, u;
  };
  std::vector<Edge> edges;
  for (const Barrier& o : barriers) {
    if (!linkable(o)) continue;
    const std::vector<Vec2f> op = path(o);
    for (size_t e = 0; e + 1 < op.size(); ++e) {
      const float L = dist(op[e], op[e + 1]);
      if (L > 1e-4f) edges.push_back({op[e], op[e + 1], (op[e + 1] - op[e]) / L});
    }
  }
  // The direction of the new barrier at a point (from the edge it lies on).
  const std::vector<Vec2f> np = path(b);
  auto dirAt = [&](Vec2f p) {
    float best = 1e9f;
    Vec2f u{1, 0};
    for (size_t e = 0; e + 1 < np.size(); ++e) {
      const float d = dist(nearestOn(p, np[e], np[e + 1]), p);
      const float L = dist(np[e], np[e + 1]);
      if (d < best && L > 1e-4f) best = d, u = (np[e + 1] - np[e]) / L;
    }
    return u;
  };
  std::vector<Barrier> parts;
  splitBarrier(b, [&](Vec2f p) {
    const Vec2f u = dirAt(p);
    for (const Edge& e : edges) {
      if (std::abs(dot(u, e.u)) <= 0.95f) continue;
      // Alongside it (not running on past its end in line with it).
      const Vec2f n = nearestOn(p, e.a, e.b);
      const float L = dist(e.a, e.b);
      const float along = dot(p - e.a, e.u);
      if (along < 0.02f || along > L - 0.02f) continue;
      if (dist(n, p) < kAlong) return true;
    }
    return false;
  }, parts);
  // 3. Runs of the same kind meeting end to end become one.
  int added = 0;
  for (Barrier& r : parts) {
    bool merged = false;
    if (!r.closed)
      for (Barrier& o : barriers) {
        if (o.closed || o.kind != r.kind || o.variant != r.variant || !linkable(o)) continue;
        std::vector<Vec2f> rp = r.pts;
        if (same(o.pts.back(), rp.front())) {
        } else if (same(o.pts.back(), rp.back())) {
          std::reverse(rp.begin(), rp.end());
        } else if (same(o.pts.front(), rp.back())) {
          std::reverse(o.pts.begin(), o.pts.end());
          std::reverse(rp.begin(), rp.end());
        } else if (same(o.pts.front(), rp.front())) {
          std::reverse(o.pts.begin(), o.pts.end());
        } else {
          continue;
        }
        o.pts.insert(o.pts.end(), rp.begin() + 1, rp.end());
        o.gates.insert(o.gates.end(), r.gates.begin(), r.gates.end());
        if (o.pts.size() > 3 && same(o.pts.front(), o.pts.back())) {
          o.pts.pop_back();
          o.closed = true;
        }
        merged = true;
        break;
      }
    if (!merged) barriers.push_back(std::move(r));
    ++added;
  }
  return added;
}

void Map::rebuildBarrierPieces() {
  std::erase_if(props_, [](const Prop& p) { return p.piece == 1; });  // (2: a railway's, rebuildRailPieces)
  // On the grid map files keep them on (1/256 tile), so a map loaded again lays exactly the same pieces.
  auto snap = [](Vec2f& q) {
    q.x = std::round(q.x * 256.0f) / 256.0f;
    q.y = std::round(q.y * 256.0f) / 256.0f;
  };
  for (Barrier& b : barriers) {
    for (Vec2f& q : b.pts) snap(q);
    for (Vec2f& q : b.gates) snap(q);
  }
  auto put = [&](PropKind k, uint8_t variant, Vec2f at, Vec2f dir, float len) {
    Prop p;
    p.kind = k;
    p.variant = variant;
    p.x = static_cast<int32_t>(std::lround(at.x * LEPTONS_PER_TILE));
    p.y = static_cast<int32_t>(std::lround(at.y * LEPTONS_PER_TILE));
    if (!inBounds(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT)) return;
    p.yaw = angleOf(dir);
    p.len = static_cast<uint16_t>(std::clamp(static_cast<int>(std::lround(len * 256.0f)), 1, 65535));
    p.piece = 1;
    props_.push_back(p);
  };
  for (const Barrier& b : barriers) {
    const std::vector<Vec2f> p = path(b);
    if (p.size() < 2) continue;
    const Lay lay = layOf(b.kind, b.variant);
    const bool posts = lay.post >= 0;
    const size_t edges = p.size() - 1;
    auto look = [&](Vec2f at) {
      if (b.variant != 255) return b.variant;
      const uint32_t h = mix(static_cast<uint32_t>(std::lround(at.x * 16)) * 73856093u ^ static_cast<uint32_t>(std::lround(at.y * 16)) * 19349663u);
      // Mostly the plain look; now and then another (a broken rail, a mossy stone, a gap in the hedge).
      return static_cast<uint8_t>(h % 100 < 70 ? 0 : 1 + (h >> 8) % 7);
    };
    for (size_t e = 0; e < edges; ++e) {
      const Vec2f a = p[e], z = p[e + 1];
      const float L = dist(a, z);
      if (L < 1e-3f) continue;
      const Vec2f u = (z - a) / L;
      // The gates on this edge, as distances along it; the runs between them.
      std::vector<float> gs;
      for (const Vec2f& g : b.gates) {
        float t = 0;
        if (dist(nearestOn(g, a, z, &t), g) < 0.05f) gs.push_back(t * L);
      }
      std::sort(gs.begin(), gs.end());
      constexpr float kGate = 1.0f;
      std::vector<std::pair<float, float>> runs;
      float from = 0;
      for (float g : gs) {
        const float g0 = std::max(0.0f, g - kGate * 0.5f), g1 = std::min(L, g + kGate * 0.5f);
        if (g0 > from) runs.push_back({from, g0});
        from = g1;
        if (lay.gate != PropKind::Count) put(lay.gate, static_cast<uint8_t>(lay.gateVariant), a + u * g, u, g1 - g0);
        if (posts)
          for (float s : {g0, g1}) put(PropKind::FencePost, static_cast<uint8_t>(lay.post), a + u * s, u, 1.0f);
      }
      if (L > from) runs.push_back({from, L});
      const bool jointA = e > 0 || b.closed, jointB = e + 1 < edges || b.closed;
      for (auto [s0, s1] : runs) {
        const float x0 = s0 - (s0 <= 0.0f && jointA ? lay.overlap : 0.0f);
        const float x1 = s1 + (s1 >= L && jointB ? lay.overlap : 0.0f);
        const float l = x1 - x0;
        if (l < 0.05f) continue;
        const int n = std::max(1, static_cast<int>(std::lround(l)));
        const float piece = l / n;
        for (int i = 0; i < n; ++i) {
          const Vec2f c = a + u * (x0 + piece * (i + 0.5f));
          put(b.kind, look(c), c, u, piece);
        }
      }
    }
    // Posts at the free ends.
    if (posts && !b.closed) {
      put(PropKind::FencePost, static_cast<uint8_t>(lay.post), p.front(), p[1] - p[0], 1.0f);
      put(PropKind::FencePost, static_cast<uint8_t>(lay.post), p.back(), p.back() - p[p.size() - 2], 1.0f);
    }
  }
}

}  // namespace pioneer
