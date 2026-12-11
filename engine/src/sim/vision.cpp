#include "pioneer/sim/vision.hpp"

#include <algorithm>

namespace pioneer {

void Vision::resize(int w, int h) {
  w_ = w;
  h_ = h;
  for (auto& g : grid_) g.assign(static_cast<size_t>(w) * h, 0);
  ground_.assign(static_cast<size_t>(w) * h, 0);
  smoke_ = false;
  active_.fill(false);
  ++revision_;
}

void Vision::begin() {
  for (int p = 0; p < kMaxPlayers; ++p) {
    if (!active_[static_cast<size_t>(p)]) continue;
    for (uint8_t& v : grid_[static_cast<size_t>(p)]) v &= static_cast<uint8_t>(~(kVisible | kScouted));
  }
}

std::vector<int16_t> Vision::makeCircle(int r) {
  std::vector<int16_t> rows;
  for (int dy = -r; dy <= r; ++dy) {
    int half = 0;
    while ((half + 1) * (half + 1) + dy * dy <= r * r + r) ++half;  // integer circle
    rows.push_back(static_cast<int16_t>(dy));
    rows.push_back(static_cast<int16_t>(half));
  }
  return rows;
}

const std::vector<int16_t>& Vision::circle(int r) {
  auto it = circles_.find(r);
  if (it != circles_.end()) return it->second;
  return circles_.emplace(r, makeCircle(r)).first->second;
}

void Vision::stamp(int player, int tx, int ty, int radiusTiles, uint8_t bits) {
  if (player < 0 || player >= kMaxPlayers || radiusTiles <= 0) return;
  active_[static_cast<size_t>(player)] = true;
  auto& g = grid_[static_cast<size_t>(player)];
  const auto& rows = circle(radiusTiles);
  for (size_t i = 0; i < rows.size(); i += 2) {
    const int y = ty + rows[i];
    if (y < 0 || y >= h_) continue;
    const int x0 = std::max(0, tx - rows[i + 1]), x1 = std::min(w_ - 1, tx + rows[i + 1]);
    uint8_t* row = &g[static_cast<size_t>(y) * w_];
    for (int x = x0; x <= x1; ++x) row[x] |= bits;
  }
}

// Rays to every tile on the rim of the circle. Along each the eye keeps the
// steepest upward slope it has looked along so far: ground that lies below
// that line is hidden behind the rise (a ridge hides the valley beyond it,
// not the next hill; a house hides the street behind it, 9.25). A ray that
// enters smoke ends there; woods eat into its reach.
template <typename Mark>
void Vision::castRays(const std::vector<int16_t>& rows, int tx, int ty, const int32_t* heights, int32_t eyeZ,
                      int32_t lift, int woodCost, int skip, Mark&& mark) const {
  mark(index(tx, ty));
  auto ray = [&](int ex, int ey) {
    const int dx = ex - tx, dy = ey - ty;
    const int steps = std::max(std::abs(dx), std::abs(dy));
    // Slopes are compared as fractions (rise / run) without dividing.
    int64_t topRise = -(int64_t{1} << 40), topRun = 1;
    int spent = 0;  // reach lost in woods, in half tiles
    for (int i = 1; i <= steps; ++i) {
      if (i + spent / 2 > steps) return;
      const int x = tx + (dx * i + (dx >= 0 ? steps / 2 : -steps / 2)) / steps;
      const int y = ty + (dy * i + (dy >= 0 ? steps / 2 : -steps / 2)) / steps;
      if (!inBounds(x, y)) return;
      const size_t at = index(x, y);
      if (heights) {
        const int64_t rise = heights[at] - eyeZ, run = i;
        // Seen if something `lift` above the ground there shows over the
        // line of the highest ground so far (so the flat top of a hill is
        // seen from below, the valley behind it is not).
        if ((rise + lift) * topRun >= topRise * run) mark(at);
        if (i > skip && rise * topRun > topRise * run) {
          topRise = rise;
          topRun = run;
        }
      } else {
        mark(at);
      }
      const uint8_t g = ground_.empty() ? 0 : ground_[at];
      if (g & kSmoke) return;  // the edge of the smoke is seen; nothing in or behind it
      if (woodCost > 0 && (g & kWood)) spent += woodCost;
    }
  };
  for (size_t i = 0; i < rows.size(); i += 2) {
    const int y = ty + rows[i], half = rows[i + 1];
    // The rim: both ends of this row, and the whole row where the circle closes.
    const int prevHalf = i >= 2 ? rows[i - 1] : -1, nextHalf = i + 3 < rows.size() ? rows[i + 3] : -1;
    const int inner = std::min(prevHalf, nextHalf);
    for (int x = -half; x <= half; ++x)
      if (x <= -inner || x >= inner || inner < 0) ray(tx + x, y);
  }
}

void Vision::shareFrom(int to, int from) {
  if (to == from || to < 0 || from < 0 || to >= kMaxPlayers || from >= kMaxPlayers || !active_[static_cast<size_t>(from)]) return;
  active_[static_cast<size_t>(to)] = true;
  uint8_t* t = grid_[static_cast<size_t>(to)].data();
  const uint8_t* f = grid_[static_cast<size_t>(from)].data();
  const size_t n = grid_[static_cast<size_t>(to)].size();
  for (size_t i = 0; i < n; ++i) t[i] |= f[i] & static_cast<uint8_t>(kVisible | kExplored | kScouted);
}

void Vision::stampRays(int player, int tx, int ty, int radiusTiles, uint8_t bits, const int32_t* heights, int32_t eye) {
  if (player < 0 || player >= kMaxPlayers || radiusTiles <= 0 || !inBounds(tx, ty)) return;
  const int32_t eyeZ = heights ? heights[index(tx, ty)] + eye : 0;
  stampSight(player, tx, ty, radiusTiles, bits, heights, eyeZ, eye, 0);
}

void Vision::stampSight(int player, int tx, int ty, int radiusTiles, uint8_t bits, const int32_t* heights, int32_t eyeZ,
                        int32_t lift, int woodCost, int skip) {
  if (player < 0 || player >= kMaxPlayers || radiusTiles <= 0 || !inBounds(tx, ty)) return;
  active_[static_cast<size_t>(player)] = true;
  uint8_t* g = grid_[static_cast<size_t>(player)].data();
  castRays(circle(radiusTiles), tx, ty, heights, eyeZ, lift, woodCost, skip, [&](size_t at) { g[at] |= bits; });
}

void Vision::sightFrom(std::vector<uint8_t>& out, int tx, int ty, int radiusTiles, const int32_t* heights, int32_t eyeZ,
                       int32_t lift, int woodCost) const {
  out.assign(static_cast<size_t>(w_) * h_, 0);
  if (radiusTiles <= 0 || !inBounds(tx, ty)) return;
  uint8_t* g = out.data();
  castRays(makeCircle(radiusTiles), tx, ty, heights, eyeZ, lift, woodCost, 0, [&](size_t at) { g[at] = 1; });
}

}  // namespace pioneer
