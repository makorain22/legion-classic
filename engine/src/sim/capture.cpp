// Pioneer Engine - abandoned vehicles (9.29): a vehicle left with no crew belongs to nobody until a side's infantry
// walk up to it with no enemy infantry as close; then it is theirs (Company of Heroes style). The Mission Maker
// leaves vehicles like this (the "capturable" setting); scripts can too (the flag kScriptCapturable).
#include <algorithm>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {

void Simulation::setAbandoned(Entity e, bool abandoned, uint8_t owner) {
  if (!reg_.alive(e) || !reg_.has<CUnit>(e)) return;
  CUnit& u = reg_.get<CUnit>(e);
  const UnitTypeDef& d = types_.get(u.type);
  if (d.infantry() || d.isStructure()) return;  // only vehicles and guns are left behind
  if (abandoned) {
    u.owner = NEUTRAL_OWNER;
    u.stance = Stance::HoldFire;
    setScriptFlags(e, kScriptCapturable | kScriptUntargetable | kScriptNoAi, kScriptCapturable | kScriptUntargetable | kScriptNoAi);
  } else {
    if (owner < MAX_PLAYERS) u.owner = owner;
    u.stance = Stance::Aggressive;
    setScriptFlags(e, kScriptCapturable | kScriptUntargetable | kScriptNoAi, 0);
  }
  setOrderIdle(e);
  if (CCombat* c = reg_.tryGet<CCombat>(e)) c->target = kNullEntity;
}

void Simulation::stepCapture() {
  if (tick_ % (TICKS_PER_SECOND / 2) != 0) return;  // twice a second is plenty
  auto& scripted = reg_.pool<CScripted>();
  if (scripted.size() == 0) return;
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  std::vector<uint32_t> abandoned;
  for (size_t i = 0; i < scripted.size(); ++i)
    if (scripted.data()[i].flags & kScriptCapturable) abandoned.push_back(scripted.entities()[i]);
  for (uint32_t v : abandoned) {
    if (!units.has(v) || !pos.has(v) || units.get(v).health <= 0 || units.get(v).owner != NEUTRAL_OWNER) continue;
    const CPosition& at = pos.get(v);
    // The nearest man of each team within reach.
    uint32_t nearest = UINT32_MAX, best = UINT32_MAX;
    uint8_t team = 255;
    bool contested = false;
    spatial_.query(at.x, at.y, kVehicleCaptureReach, [&](uint32_t o) {
      if (o == v || !units.has(o) || !pos.has(o)) return;
      const CUnit& m = units.get(o);
      if (m.health <= 0 || m.owner >= MAX_PLAYERS || !types_.get(m.type).infantry()) return;
      if (const CScripted* sc = scripted.tryGet(o); sc && (sc->flags & kScriptCivilian)) return;
      if (reg_.pool<CGarrisoned>().has(o)) return;  // men inside a building aren't walking up to it
      const CPosition& q = pos.get(o);
      const uint32_t d = distance(q.x - at.x, q.y - at.y);
      if (d > static_cast<uint32_t>(kVehicleCaptureReach)) return;
      if (team != 255 && team_[m.owner] != team) contested = true;
      team = team == 255 ? team_[m.owner] : team;
      if (d < best || (d == best && o < nearest)) {
        best = d;
        nearest = o;
      }
    });
    if (nearest == UINT32_MAX || contested) continue;
    const uint8_t side = units.get(nearest).owner;
    setAbandoned(reg_.handle(v), false, side);
    SimEvent ev;
    ev.type = EventType::VehicleCaptured;
    ev.owner = side;
    ev.unitType = units.get(v).type;
    ev.at = {at.x, at.y};
    events_.push_back(ev);
  }
}

}  // namespace pioneer
