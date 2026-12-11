// Pioneer Engine - infantry riding in lorries (9.26).
//
// Lorries are not units: they are how a body of infantry looks and moves on a
// long march. Men ordered a long way with no enemy near climb aboard (one
// lorry for every ten of them, drawn by the game), go about three times as
// fast - quicker still on roads - and get down again when the enemy is near,
// when they come under fire, when they have been in a fight lately, or when
// they are nearly there. The lorry is never bought, never destroyed on its
// own, has no health: a hit hurts the men as usual and puts them on their feet
// at once. Riding men don't fire.
//
// The state is a bit in each man's CCondition (saved, in the checksum). A
// side may tell its men to stay on foot, or to mount at once
// (CommandType::SetMounted).

#include <algorithm>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
constexpr int32_t kT = LEPTONS_PER_TILE;
constexpr int32_t kLongMarch = 20 * kT;      // a move this long or longer is worth the lorries...
constexpr int32_t kNearlyThere = 4 * kT;     // ...and this close to the end they get down
constexpr int32_t kEnemyNear = 14 * kT;      // an enemy seen this close: on foot
constexpr uint32_t kCalm = 20 * TICKS_PER_SECOND;  // no fight for this long before they mount again
constexpr uint32_t kCheckTicks = 5;
}  // namespace

bool Simulation::mounted(uint32_t unit) const {
  const CCondition* c = reg_.pool<CCondition>().tryGet(unit);
  return c && (c->flags & CCondition::kMounted);
}

int32_t Simulation::moveSpeed(uint32_t unit, const UnitTypeDef& def, int tx, int ty) const {
  if (def.infantry() && mounted(unit))
    return def.speed * kMountedSpeed / 100 * map_.speedPercent(tx, ty, Locomotor::Wheeled) / 100;
  return def.speed * map_.speedPercent(tx, ty, def.locomotor) / 100;
}

void Simulation::setMounted(uint32_t unit, bool on) {
  if (!reg_.pool<CUnit>().has(unit) || !types_.get(reg_.pool<CUnit>().get(unit).type).infantry()) return;
  if (!on && !mounted(unit)) return;
  CCondition& c = conditionOf(reg_.handle(unit));
  const bool was = (c.flags & CCondition::kMounted) != 0;
  if (on) c.flags |= CCondition::kMounted;
  else c.flags &= static_cast<uint8_t>(~CCondition::kMounted);
  if (was != on) {
    SimEvent ev;
    ev.type = on ? EventType::Mounted : EventType::Dismounted;
    ev.owner = reg_.pool<CUnit>().get(unit).owner;
    ev.unitType = reg_.pool<CUnit>().get(unit).type;
    const CPosition& p = reg_.pool<CPosition>().get(unit);
    ev.at = {p.x, p.y};
    events_.push_back(ev);
    if (on)
      if (CCombat* cb = reg_.pool<CCombat>().tryGet(unit)) cb->target = kNullEntity;
  }
}

// Is the enemy near, or has this body been fighting? Anything that says "on foot".
bool Simulation::mountDanger(uint8_t owner, Vec2i at, const std::vector<Entity>& men) const {
  for (Entity e : men) {
    if (!reg_.alive(e)) continue;
    if (const CCombat* c = reg_.pool<CCombat>().tryGet(e.index); c && c->hurtTick && tick_ - c->hurtTick < kCalm) return true;
    if (const CCondition* c = reg_.pool<CCondition>().tryGet(e.index); c && c->suppression > 0) return true;
  }
  bool near = false;
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  spatial_.query(at.x, at.y, kEnemyNear, [&](uint32_t o) {
    if (near || !units.has(o)) return;
    const CUnit& v = units.get(o);
    if (v.health <= 0 || v.owner >= MAX_PLAYERS || allied(v.owner, owner)) return;
    const UnitTypeDef& d = types_.get(v.type);
    if (!d.targetable || d.isMine() || (d.weapons.empty() && d.category == UnitCategory::Building)) return;
    const CPosition& q = pos.get(o);
    if (distance(q.x - at.x, q.y - at.y) > static_cast<uint32_t>(kEnemyNear)) return;
    near = unitVisibleTo(owner, o);
  });
  return near;
}

void Simulation::stepMounting() {
  if (tick_ % kCheckTicks != 0) return;
  auto& conds = reg_.pool<CCondition>();
  auto stays = [&](uint32_t e) {
    const CCondition* c = conds.tryGet(e);
    return c && (c->flags & CCondition::kStayOnFoot);
  };
  // Bodies on the march decide together: all aboard or all on foot.
  for (uint32_t fi : reg_.pool<CFormation>().entities()) {
    const CFormation& F = reg_.pool<CFormation>().get(fi);
    std::vector<Entity> men;
    bool anyMounted = false, allMove = true;
    for (Entity e : F.members) {
      if (!reg_.alive(e) || !reg_.has<CUnit>(e) || !types_.get(reg_.get<CUnit>(e).type).infantry()) continue;
      men.push_back(e);
      anyMounted = anyMounted || mounted(e.index);
      allMove = allMove && reg_.get<COrder>(e).type == OrderType::Move;
    }
    if (men.empty() || F.owner >= MAX_PLAYERS) continue;  // civilians walk
    const bool danger = !allMove || F.pursuing || F.fight > 0 || mountDanger(F.owner, F.anchor, men);
    if (anyMounted && (danger || F.remaining < kNearlyThere)) {
      for (Entity e : men) setMounted(e.index, false);
    } else if (!anyMounted && !danger && F.remaining >= kLongMarch) {
      for (Entity e : men)
        if (!stays(e.index)) setMounted(e.index, true);
    }
  }
  // Men moving on their own (and any left aboard when their march ended).
  reg_.each<CUnit, COrder, CPosition>([&](uint32_t ei, CUnit& u, COrder& o, CPosition& p) {
    if (u.health <= 0 || u.owner >= MAX_PLAYERS || !types_.get(u.type).infantry()) return;
    if ((tick_ / kCheckTicks + ei) % 3 != 0 && !mounted(ei)) return;  // those on foot: looked at now and then
    if (const CFormationMember* fm = reg_.pool<CFormationMember>().tryGet(ei); fm && fm->formation.valid()) return;
    const bool garrisoned = reg_.pool<CGarrisoned>().has(ei);
    const int32_t left = o.type == OrderType::Move ? static_cast<int32_t>(distance(o.goal.x - p.x, o.goal.y - p.y)) : 0;
    if (mounted(ei)) {
      const std::vector<Entity> one{reg_.handle(ei)};
      if (garrisoned || o.type != OrderType::Move || left < kNearlyThere || mountDanger(u.owner, {p.x, p.y}, one)) setMounted(ei, false);
    } else if (!garrisoned && o.type == OrderType::Move && left >= kLongMarch && !stays(ei)) {
      const std::vector<Entity> one{reg_.handle(ei)};
      if (!mountDanger(u.owner, {p.x, p.y}, one)) setMounted(ei, true);
    }
  });
}

// A side's order: 0 on foot and stay so, 1 aboard now (then as usual), 2 as usual (the default).
void Simulation::orderMounted(const std::vector<Entity>& units, uint8_t player, int32_t mode) {
  for (Entity e : units) {
    if (!reg_.alive(e) || !reg_.has<CUnit>(e)) continue;
    const CUnit& u = reg_.get<CUnit>(e);
    if (u.owner != player || !types_.get(u.type).infantry() || reg_.has<CGarrisoned>(e)) continue;
    if (mode == 0) {
      setMounted(e.index, false);
      conditionOf(e).flags |= CCondition::kStayOnFoot;
    } else {
      if (CCondition* c = reg_.pool<CCondition>().tryGet(e.index)) c->flags &= static_cast<uint8_t>(~CCondition::kStayOnFoot);
      if (mode == 1) {
        const std::vector<Entity> one{e};
        const CPosition& p = reg_.get<CPosition>(e);
        if (!mountDanger(u.owner, {p.x, p.y}, one)) setMounted(e.index, true);
      }
    }
  }
}

}  // namespace pioneer
