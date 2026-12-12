// Pioneer Engine - line of sight and line of fire (9.25).
//
// Every tile has a sight height: the ground at its middle plus whatever stands
// on it and hides what lies behind (a house, a pillbox, a burnt-out tank, a
// heap of rubble). Sight is cast along rays over those heights (vision.cpp),
// so a street behind a row of houses is out of view, a man in a church tower
// sees over the roofs, and woods thin sight as it passes through them. A
// direct shot needs the same clear line from the shooter's eye to the target;
// shells fired high on an arc don't, but someone of their side must see the
// target, or they fire at where they hear it, wider.
//
// Integer maths only, and every value comes from the simulation's own state,
// so all machines in a battle agree. The heights are scratch: rebuilt after a
// load or whenever what stands on the map changes.

#include <algorithm>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
// How many tiles of woodland a shot may pass through before the trees stop it.
constexpr int kWoodForFire = 2;
// Each wooded tile a look passes through costs this many half tiles of its reach (9.22: woods mustn't hide too much).
constexpr int kWoodForSight = 1;
}  // namespace

// What stands on the map now, as one number: rebuilt when it changes.
void Simulation::rebuildSight() {
  const int W = map_.width(), H = map_.height();
  const size_t n = static_cast<size_t>(W) * H;
  uint64_t key = 1469598103934665603ULL ^ map_.revision();
  auto mix = [&](uint64_t v) {
    key ^= v;
    key *= 1099511628211ULL;
  };
  reg_.each<CStructure, CUnit>([&](uint32_t, CStructure& st, CUnit& u) {
    const int32_t h = types_.get(u.type).sightHeight;
    if (h <= 0 || u.health <= 0) return;
    mix(static_cast<uint64_t>(st.tx) | static_cast<uint64_t>(st.ty) << 16 | static_cast<uint64_t>(st.w) << 32 |
        static_cast<uint64_t>(st.h) << 40 | static_cast<uint64_t>(h) << 48);
    mix(static_cast<uint64_t>(st.yaw) | static_cast<uint64_t>(st.turned) << 16);
  });
  for (const BattleMark& m : battleMarks_)
    if (m.cover == kWreckCover || m.cover == kRubbleCover) mix(static_cast<uint64_t>(m.tile) << 8 | m.cover);
  mix(map_.props().size());  // 9.29: props hide too (the editor adds them without a new revision)
  mix(map_.vehicles.size() << 32);
  if (key == sightKey_ && sightHeights_.size() == n && tileHeights_.size() == n) return;
  sightKey_ = key;
  if (heightsRevision_ != map_.revision() || tileHeights_.size() != n || propsSeen_ != map_.props().size() + (map_.vehicles.size() << 32)) {
    heightsRevision_ = map_.revision();
    propsSeen_ = map_.props().size() + (map_.vehicles.size() << 32);
    tileHeights_.resize(n);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        tileHeights_[static_cast<size_t>(y) * W + x] = map_.heightAt(x * LEPTONS_PER_TILE + 128, y * LEPTONS_PER_TILE + 128);
    // 9.29: a bus, a lorry, a tent or a heap of rubble stands on its tile.
    propHeights_.assign(n, 0);
    for (const Prop& p : map_.props()) {
      const int32_t h = propSightHeight(p.kind);
      const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
      if (h <= 0 || !map_.inBounds(tx, ty)) continue;
      int32_t& v = propHeights_[static_cast<size_t>(ty) * W + tx];
      v = std::max(v, h);
    }
    for (const MapVehicle& mv : map_.vehicles) {  // vehicles left as scenery hide like a wreck
      const int tx = mv.x >> LEPTON_SHIFT, ty = mv.y >> LEPTON_SHIFT;
      if (map_.inBounds(tx, ty)) propHeights_[static_cast<size_t>(ty) * W + tx] = std::max(propHeights_[static_cast<size_t>(ty) * W + tx], kWreckHeight);
    }
  }
  sightHeights_ = tileHeights_;
  for (size_t i = 0; i < n && i < propHeights_.size(); ++i)
    if (propHeights_[i] > 0) sightHeights_[i] += propHeights_[i];
  for (const BattleMark& m : battleMarks_) {
    if (m.tile < 0 || static_cast<size_t>(m.tile) >= n) continue;
    const int32_t h = m.cover == kWreckCover ? kWreckHeight : m.cover == kRubbleCover ? kRubbleHeight : 0;
    if (h) sightHeights_[static_cast<size_t>(m.tile)] = std::max(sightHeights_[static_cast<size_t>(m.tile)], tileHeights_[static_cast<size_t>(m.tile)] + h);
  }
  reg_.each<CStructure, CUnit>([&](uint32_t se, CStructure& st, CUnit& u) {
    const int32_t h = types_.get(u.type).sightHeight;
    if (h <= 0 || u.health <= 0) return;
    auto mine = [&](int x, int y) { return !st.turned || tileStructure_[static_cast<size_t>(y) * W + x] == se; };
    // The whole building stands as high as its roof above the lowest corner of its plot.
    int32_t base = INT32_MAX;
    for (int y = st.ty; y < st.ty + st.h; ++y)
      for (int x = st.tx; x < st.tx + st.w; ++x)
        if (map_.inBounds(x, y) && mine(x, y)) base = std::min(base, tileHeights_[static_cast<size_t>(y) * W + x]);
    if (base == INT32_MAX) return;
    for (int y = st.ty; y < st.ty + st.h; ++y)
      for (int x = st.tx; x < st.tx + st.w; ++x)
        if (map_.inBounds(x, y) && mine(x, y)) {
          int32_t& v = sightHeights_[static_cast<size_t>(y) * W + x];
          v = std::max(v, base + h);
        }
  });
}

int32_t Simulation::sightHeightAt(int tx, int ty) const {
  if (!map_.inBounds(tx, ty)) return 0;
  const size_t i = static_cast<size_t>(ty) * map_.width() + tx;
  if (i < sightHeights_.size()) return sightHeights_[i];
  return map_.heightAt(tx * LEPTONS_PER_TILE + 128, ty * LEPTONS_PER_TILE + 128);
}

int32_t Simulation::eyeOf(uint32_t unit) const {
  const CPosition* p = reg_.pool<CPosition>().tryGet(unit);
  if (!p) return 0;
  const CUnit& u = reg_.pool<CUnit>().get(unit);
  const UnitTypeDef& def = types_.get(u.type);
  // In a building, a bunker or a vehicle: from its roof or its hatches.
  if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(unit); g && reg_.alive(g->building)) {
    if (const CStructure* st = reg_.pool<CStructure>().tryGet(g->building.index)) {
      const int32_t top = sightHeightAt(st->tx + st->w / 2, st->ty + st->h / 2);
      const int32_t ground = map_.heightAt((st->tx * 2 + st->w) * LEPTONS_PER_TILE / 2, (st->ty * 2 + st->h) * LEPTONS_PER_TILE / 2);
      return std::max(top, ground + kEyeMan) + 8;
    }
    if (const CPosition* cp = reg_.pool<CPosition>().tryGet(g->building.index))
      return map_.heightAt(cp->x, cp->y) + kEyeVehicle;
  }
  if (def.isStructure()) {
    const CStructure* st = reg_.pool<CStructure>().tryGet(unit);
    const int32_t ground = map_.heightAt(p->x, p->y);
    return std::max(ground + kEyeMan, st ? sightHeightAt(st->tx + st->w / 2, st->ty + st->h / 2) + 8 : ground + kEyeMan);
  }
  return map_.heightAt(p->x, p->y) + (def.infantry() ? kEyeMan : kEyeVehicle);
}

bool Simulation::clearLine(Vec2i from, int32_t fromZ, Vec2i to, int32_t toZ, Entity ignoreA, Entity ignoreB) const {
  if (!visionRules_.lineOfSight()) return true;
  const int fx = from.x >> LEPTON_SHIFT, fy = from.y >> LEPTON_SHIFT;
  const int tx = to.x >> LEPTON_SHIFT, ty = to.y >> LEPTON_SHIFT;
  const int dx = tx - fx, dy = ty - fy;
  const int steps = std::max(std::abs(dx), std::abs(dy));
  if (steps <= 1) return true;  // point blank
  const int W = map_.width();
  const bool haveHeights = sightHeights_.size() == static_cast<size_t>(W) * map_.height();
  const std::vector<uint8_t>& ground = vision_.groundData();
  int woods = 0;
  for (int i = 1; i < steps; ++i) {
    const int x = fx + (dx * i + (dx >= 0 ? steps / 2 : -steps / 2)) / steps;
    const int y = fy + (dy * i + (dy >= 0 ? steps / 2 : -steps / 2)) / steps;
    if (!map_.inBounds(x, y)) return false;
    const size_t at = static_cast<size_t>(y) * W + x;
    const uint8_t g = at < ground.size() ? ground[at] : 0;
    if (g & Vision::kSmoke) return false;
    if ((g & Vision::kWood) && ++woods > kWoodForFire) return false;
    if (!haveHeights) continue;
    const int32_t h = sightHeights_[at];
    if (h <= tileHeights_[at] && h <= std::min(fromZ, toZ)) continue;  // nothing standing, and low ground
    if (ignoreA.valid() || ignoreB.valid()) {
      const uint32_t s = at < tileStructure_.size() ? tileStructure_[at] : UINT32_MAX;
      if (s != UINT32_MAX && ((ignoreA.valid() && s == ignoreA.index) || (ignoreB.valid() && s == ignoreB.index))) continue;
    }
    const int64_t line = fromZ + static_cast<int64_t>(toZ - fromZ) * i / steps;
    if (h > line) return false;
  }
  return true;
}

bool Simulation::lineOfFire(uint32_t shooter, uint32_t target) const {
  if (!visionRules_.lineOfSight()) return true;
  const CPosition* sp = reg_.pool<CPosition>().tryGet(shooter);
  const CPosition* tp = reg_.pool<CPosition>().tryGet(target);
  if (!sp || !tp) return false;
  Entity ignoreA, ignoreB = reg_.handle(target);
  if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(shooter)) ignoreA = g->building;
  else if (reg_.pool<CStructure>().has(shooter)) ignoreA = reg_.handle(shooter);
  if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(target)) ignoreB = g->building;
  int32_t toZ;
  const UnitTypeDef& td = types_.get(reg_.pool<CUnit>().get(target).type);
  if (const CStructure* st = reg_.pool<CStructure>().tryGet(ignoreB.index); st && reg_.alive(ignoreB)) {
    // A building (or the men in it) shows its walls: aim at half its height.
    const int32_t ground = map_.heightAt(tp->x, tp->y);
    toZ = ground + std::max(kTargetLift, (sightHeightAt(st->tx + st->w / 2, st->ty + st->h / 2) - ground) / 2);
  } else {
    toZ = map_.heightAt(tp->x, tp->y) + (td.infantry() ? kTargetLift * 2 / 3 : kTargetLift);
  }
  return clearLine({sp->x, sp->y}, eyeOf(shooter), {tp->x, tp->y}, toZ, ignoreA, ignoreB);
}

bool Simulation::canEngage(uint32_t shooter, uint32_t target) const {
  const CUnit* u = reg_.pool<CUnit>().tryGet(shooter);
  if (!u) return false;
  const UnitTypeDef& def = types_.get(u->type);
  for (int w : def.weapons)
    if (w >= 0 && weapons_.get(w).indirect()) return true;
  return lineOfFire(shooter, target);
}

bool Simulation::heard(uint8_t player, uint32_t unit) const {
  if (player >= MAX_PLAYERS) return true;
  const CPosition* p = reg_.pool<CPosition>().tryGet(unit);
  if (!p) return false;
  bool found = false;
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  spatial_.query(p->x, p->y, 2 * 12 * LEPTONS_PER_TILE, [&](uint32_t o) {
    if (found || !units.has(o)) return;
    const CUnit& v = units.get(o);
    if (v.health <= 0 || v.owner >= MAX_PLAYERS || !allied(v.owner, player)) return;
    const UnitTypeDef& d = types_.get(v.type);
    if (d.sight <= 0 || d.category == UnitCategory::Fortification) return;
    const CPosition& q = pos.get(o);
    found = distance(q.x - p->x, q.y - p->y) <= static_cast<uint32_t>(2 * d.sight);
  });
  return found;
}

void Simulation::sightFrom(Vec2i at, int radiusTiles, bool vehicle, std::vector<uint8_t>& out) const {
  const int tx = at.x >> LEPTON_SHIFT, ty = at.y >> LEPTON_SHIFT;
  const bool haveHeights = sightHeights_.size() == static_cast<size_t>(map_.width()) * map_.height();
  const int32_t eye = map_.heightAt(at.x, at.y) + (vehicle ? kEyeVehicle : kEyeMan);
  if (!visionRules_.lineOfSight() || !haveHeights)
    vision_.sightFrom(out, tx, ty, radiusTiles, nullptr, 0, 0, 0);
  else
    vision_.sightFrom(out, tx, ty, radiusTiles, sightHeights_.data(), eye, kTargetLift, kWoodForSight);
}

// A tile near the unit from which it would have a clear shot at the target and the target in range: the nearest
// such tile within six tiles, else {-1, -1} (it closes in instead).
Vec2i Simulation::firingSpot(uint32_t unit, uint32_t target) const {
  const CPosition* p = reg_.pool<CPosition>().tryGet(unit);
  const CPosition* tp = reg_.pool<CPosition>().tryGet(target);
  if (!p || !tp) return {-1, -1};
  const UnitTypeDef& def = types_.get(reg_.pool<CUnit>().get(unit).type);
  const int32_t range = maxRange(def);
  const int cx = p->x >> LEPTON_SHIFT, cy = p->y >> LEPTON_SHIFT;
  const int loco = static_cast<int>(def.locomotor);
  Entity ignoreB = reg_.handle(target);
  if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(target)) ignoreB = g->building;
  const int32_t toZ = map_.heightAt(tp->x, tp->y) + kTargetLift;
  const int32_t eye = def.infantry() ? kEyeMan : kEyeVehicle;
  for (int r = 1; r <= 6; ++r) {
    Vec2i best{-1, -1};
    uint32_t bestD = UINT32_MAX;
    for (int dy = -r; dy <= r; ++dy)
      for (int dx = -r; dx <= r; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;  // this ring only
        const int x = cx + dx, y = cy + dy;
        if (!map_.inBounds(x, y) || !map_.passable(x, y, static_cast<Locomotor>(loco)) || structureAt(x, y).valid()) continue;
        const Vec2i c{x * LEPTONS_PER_TILE + 128, y * LEPTONS_PER_TILE + 128};
        if (effectiveDistance(distance(tp->x - c.x, tp->y - c.y), target) > range - 64) continue;
        if (!clearLine(c, map_.heightAt(c.x, c.y) + eye, {tp->x, tp->y}, toZ, kNullEntity, ignoreB)) continue;
        const uint32_t d = distance(c.x - p->x, c.y - p->y) + distance(c.x - tp->x, c.y - tp->y) / 4;
        if (d < bestD) {
          bestD = d;
          best = c;
        }
      }
    if (best.x >= 0) return best;
  }
  return {-1, -1};
}

}  // namespace pioneer
