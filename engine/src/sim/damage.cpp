// Pioneer Engine - buildings knocked about (9.29): damage states and what they change, and the ruins left behind.
//
// A building is intact, damaged (below 70 % of its health) or badly damaged (below 35 %); when it falls a ruin
// stands where it was. The states change what it can do: a damaged building holds three quarters of its men, a
// badly damaged one half (the rest get out as it crosses the line), and walls with holes in them shelter less.
// A ruin holds nobody; its rubble gives cover (battleMarks, as before). The look follows the same states.
#include <algorithm>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {

int Simulation::damageStateFor(int32_t health, int32_t maxHealth) {
  if (maxHealth <= 0) return 0;
  const int64_t pct = static_cast<int64_t>(std::max(0, health)) * 100;
  if (pct >= static_cast<int64_t>(maxHealth) * 70) return 0;
  if (pct >= static_cast<int64_t>(maxHealth) * 35) return 1;
  return 2;
}

int Simulation::damageState(Entity s) const {
  if (!reg_.alive(s) || !reg_.has<CUnit>(s) || !reg_.has<CStructure>(s)) return 0;
  const CUnit& u = reg_.get<CUnit>(s);
  return damageStateFor(u.health, types_.get(u.type).maxHealth);
}

int32_t Simulation::garrisonRoom(Entity b) const {
  if (!reg_.alive(b) || !reg_.has<CUnit>(b)) return 0;
  const UnitTypeDef& d = types_.get(reg_.get<CUnit>(b).type);
  if (d.garrison <= 0) return 0;
  // Trenches, holes and vehicles hold what they always do: only buildings lose room as they are knocked about.
  if (!reg_.has<CStructure>(b) || isTrench(b) || d.hiddenWork()) return d.garrison;
  switch (damageState(b)) {
    case 0: return d.garrison;
    case 1: return std::max(1, (d.garrison * 3 + 3) / 4);
    default: return std::max(1, (d.garrison + 1) / 2);
  }
}

// Men beyond a building's room get out (the last in first), at its door.
void Simulation::fitGarrisons() {
  if (pendingRoom_.empty()) return;
  std::sort(pendingRoom_.begin(), pendingRoom_.end());
  pendingRoom_.erase(std::unique(pendingRoom_.begin(), pendingRoom_.end()), pendingRoom_.end());
  for (uint32_t b : pendingRoom_) {
    const Entity bh = reg_.handle(b);
    if (!reg_.alive(bh) || !reg_.has<CGarrison>(bh)) continue;
    const int32_t room = garrisonRoom(bh);
    while (true) {
      const CGarrison& g = reg_.get<CGarrison>(bh);
      if (static_cast<int32_t>(g.occupants.size()) <= room) break;
      const Entity m = g.occupants.back();
      if (!reg_.alive(m) || !reg_.has<CGarrisoned>(m)) {
        reg_.get<CGarrison>(bh).occupants.pop_back();
        continue;
      }
      leaveBuilding(m);
      if (reg_.alive(m) && reg_.has<CGarrisoned>(m)) break;  // (could not get out: leave it be)
    }
  }
  pendingRoom_.clear();
}

void Simulation::clearRuins(int x0, int y0, int x1, int y1) {
  std::erase_if(ruins_, [&](const Ruin& r) { return r.tx < x1 && r.tx + r.w > x0 && r.ty < y1 && r.ty + r.h > y0; });
}

}  // namespace pioneer
