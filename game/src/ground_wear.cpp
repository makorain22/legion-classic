// Legion Classic - where a base goes, and what it does to the ground (9.28).
//
// A starting base is laid on open ground beside a road, never across one. Once
// it stands, the ground round it wears as the battle goes on: earth (or snow)
// trampled round every building, footpaths worn between them, tyre tracks
// churned from the workshops and depots to the headquarters. It is only the
// look (ground marks, pioneer/map/marks_raster.hpp): the simulation never
// reads it, so it is made here as the game goes and never saved.

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "game_scene.hpp"
#include "pioneer/core/rng.hpp"

using namespace pioneer;

namespace legion {

Vec2i GameScene::findBaseSite(Vec2i near) const {
  const int32_t T = LEPTONS_PER_TILE;
  const int W = map_.width(), H = map_.height();
  const int cx = near.x / T, cy = near.y / T;
  // The compound runs forward (towards the middle of the map) and to both sides of its centre, as buildBase lays it.
  auto frame = [&](int x, int y, int& fx, int& fy) {
    const int dx = W / 2 - x, dy = H / 2 - y;
    fx = std::abs(dx) >= std::abs(dy) ? (dx >= 0 ? 1 : -1) : 0;
    fy = fx == 0 ? (dy >= 0 ? 1 : -1) : 0;
  };
  int best = INT32_MAX;
  Vec2i bestAt = findLand(near);
  for (int r = 0; r <= 18; ++r)
    for (int oy = -r; oy <= r; ++oy)
      for (int ox = -r; ox <= r; ++ox) {
        if (std::max(std::abs(ox), std::abs(oy)) != r) continue;
        const int x = cx + ox, y = cy + oy;
        if (x < 12 || y < 12 || x >= W - 12 || y >= H - 12) continue;
        int fx, fy;
        frame(x, y, fx, fy);
        const int sx = -fy, sy = fx;
        int score = r * 3, roads = 0, rough = 0;
        for (int fwd = -9; fwd <= 13 && score < best; ++fwd)
          for (int side = -10; side <= 10; ++side) {
            const int tx = x + fwd * fx + side * sx, ty = y + fwd * fy + side * sy;
            if (!map_.inBounds(tx, ty)) {
              ++rough;
              continue;
            }
            const TileInfo& t = map_.info(tx, ty);
            roads += t.road || t.ford;
            rough += !map_.passable(tx, ty, Locomotor::Wheeled) || (map_.block(tx, ty) & Map::kOccupied);
          }
        score += roads * 400 + rough * 25;
        if (score >= best) continue;
        // Beside a road: a road within a few tiles of the compound's back or sides is worth having.
        bool beside = false;
        for (int k = -12; k <= 12 && !beside; ++k)
          for (int out : {11, 12, 13, 14}) {
            const int t1x = x + k * fx + out * sx, t1y = y + k * fy + out * sy;
            const int t2x = x + k * fx - out * sx, t2y = y + k * fy - out * sy;
            const int t3x = x - out * fx + k * sx, t3y = y - out * fy + k * sy;
            for (const Vec2i t : {Vec2i{t1x, t1y}, Vec2i{t2x, t2y}, Vec2i{t3x, t3y}})
              if (map_.inBounds(t.x, t.y) && map_.info(t.x, t.y).road) beside = true;
          }
        if (beside) score -= 40;
        if (score < best) {
          best = score;
          bestAt = {x * T + 128, y * T + 128};
        }
      }
  return bestAt;
}

void GameScene::updateGroundWear() {
  if (!sim_ || mode_ == Mode::Menu) return;
  const uint32_t now = sim_->tickCount();
  if (now < wearTick_) wear_.clear(), wearTick_ = 0;  // a new battle (or a load)
  if (now - wearTick_ < 4u * TICKS_PER_SECOND && !wear_.empty()) return;
  wearTick_ = now;
  Registry& reg = sim_->registry();
  for (WearSpot& w : wear_) w.alive = false;
  // Every building of a side: a spot of worn ground round it, growing for three minutes after it goes up.
  for (uint32_t e : reg.pool<CStructure>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS) continue;
    const UnitTypeDef& d = types_.get(u.type);
    if (d.bridge || d.category == UnitCategory::Fortification || d.footW * d.footH < 2) continue;
    const CStructure& st = reg.pool<CStructure>().get(e);
    const CPosition& p = reg.pool<CPosition>().get(e);
    const Vec2f at{p.x / 256.0f, p.y / 256.0f};
    // (LEGION_WEAR_DEMO: worn as if every building had stood for three minutes, for screenshots.)
    const uint32_t age = now - st.builtTick + (std::getenv("LEGION_WEAR_DEMO") ? 180u * TICKS_PER_SECOND : 0u);
    const float grown = std::clamp(static_cast<float>(age) / (180.0f * TICKS_PER_SECOND), 0.0f, 1.0f);
    auto spot = std::find_if(wear_.begin(), wear_.end(), [&](const WearSpot& w) { return std::abs(w.at.x - at.x) < 0.5f && std::abs(w.at.y - at.y) < 0.5f; });
    if (spot == wear_.end()) {
      wear_.push_back({at, std::max(d.footW, d.footH) * 0.5f + 0.4f, 0, u.owner, false, true});
      spot = wear_.end() - 1;
    }
    spot->grown = std::max(spot->grown, grown);
    spot->alive = true;
    spot->owner = u.owner;
    spot->wheels = d.role == "factory" || d.role == "warehouse" || d.role == "yard" || d.role == "fuel" || d.role == "office";
  }
  // The marks: worn ground round every spot (a ruin's stays), paths between neighbours of a side, tyre tracks.
  std::vector<GroundMark> marks;
  uint64_t h = 1469598103934665603ULL;
  auto mix = [&](float v) {
    h ^= static_cast<uint64_t>(static_cast<int64_t>(v * 16.0f));
    h *= 1099511628211ULL;
  };
  for (const WearSpot& w : wear_) {
    if (w.grown <= 0.02f) continue;
    GroundMark g;
    g.kind = MarkKind::Trodden;
    g.area = true;
    g.wear = true;
    const float r = w.radius + 0.25f + 1.3f * w.grown;
    for (int a = 0; a < 10; ++a) {
      const float t = a * 6.2831853f / 10;
      const float k = r * (0.85f + 0.3f * ((hash2(static_cast<int>(w.at.x * 4), static_cast<int>(w.at.y * 4), a) % 100) / 100.0f));
      g.pts.push_back({w.at.x + std::cos(t) * k, w.at.y + std::sin(t) * k});
    }
    mix(w.at.x), mix(w.at.y), mix(r);
    marks.push_back(std::move(g));
  }
  // Paths: each building to its two nearest neighbours of the same side (each pair once).
  std::vector<std::pair<size_t, size_t>> pairs;
  for (size_t i = 0; i < wear_.size(); ++i) {
    const WearSpot& a = wear_[i];
    if (!a.alive || a.grown < 0.15f) continue;
    std::vector<std::pair<float, size_t>> near;
    for (size_t j = 0; j < wear_.size(); ++j) {
      const WearSpot& b = wear_[j];
      if (j == i || !b.alive || b.owner != a.owner || b.grown < 0.15f) continue;
      const float d = (b.at - a.at).length();
      if (d < 16.0f) near.push_back({d, j});
    }
    std::sort(near.begin(), near.end());
    for (size_t k = 0; k < near.size() && k < 2; ++k) pairs.push_back({std::min(i, near[k].second), std::max(i, near[k].second)});
  }
  std::sort(pairs.begin(), pairs.end());
  pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
  for (const auto& [i, j] : pairs) {
    const WearSpot& a = wear_[i];
    const WearSpot& b = wear_[j];
    const float grown = std::min(a.grown, b.grown);
    GroundMark g;
    g.kind = MarkKind::Trodden;
    g.wear = true;
    g.halfWidth = 0.22f + 0.3f * grown;
    const Vec2f mid = (a.at + b.at) * 0.5f + Vec2f{(b.at.y - a.at.y) * 0.08f, (a.at.x - b.at.x) * 0.08f};
    g.pts = {a.at, mid, b.at};
    mix(g.halfWidth), mix(mid.x), mix(mid.y);
    marks.push_back(g);
    if (a.wheels || b.wheels) {  // tyre tracks: two ruts down the path
      for (float off : {-0.32f, 0.32f}) {
        GroundMark r;
        r.kind = MarkKind::Ruts;
        r.wear = true;
        r.halfWidth = 0.07f + 0.03f * grown;
        const Vec2f d = b.at - a.at;
        const float l = std::max(0.01f, d.length());
        const Vec2f n{-d.y / l * off, d.x / l * off};
        r.pts = {a.at + n, mid + n, b.at + n};
        marks.push_back(std::move(r));
      }
    }
  }
  if (h == wearHash_) return;
  wearHash_ = h;
  // Out with the old wear, in with the new; the ground drawn again where either lies.
  int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
  auto grow = [&](const GroundMark& g) {
    for (const Vec2f& p : g.pts) {
      x0 = std::min(x0, static_cast<int>(p.x) - 2), y0 = std::min(y0, static_cast<int>(p.y) - 2);
      x1 = std::max(x1, static_cast<int>(p.x) + 2), y1 = std::max(y1, static_cast<int>(p.y) + 2);
    }
  };
  for (const GroundMark& g : map_.marks)
    if (g.wear) grow(g);
  std::erase_if(map_.marks, [](const GroundMark& g) { return g.wear; });
  for (GroundMark& g : marks) {
    grow(g);
    map_.marks.push_back(std::move(g));
  }
  if (x0 <= x1) terrain_.markMarksDirty(x0, y0, x1, y1);
}

}  // namespace legion
