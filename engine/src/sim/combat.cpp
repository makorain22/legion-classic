// Pioneer Engine - targeting, turrets, firing, projectiles and damage.
#include <algorithm>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {


void Simulation::stepTargeting() {
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  reg_.each<CCombat, CUnit, CPosition, COrder>([&](uint32_t ei, CCombat& c, CUnit& u, CPosition& p, COrder& o) {
    if (u.health <= 0) return;
    const bool targetOk = reg_.alive(c.target) && units.has(c.target.index) && units.get(c.target.index).health > 0;
    if (!targetOk) c.target = kNullEntity;
    if (o.type == OrderType::Attack) {
      c.target = (reg_.alive(o.target) && units.has(o.target.index)) ? o.target : kNullEntity;
      return;
    }
    if (o.type == OrderType::AttackGround) {  // firing at a point: nothing else (stepWeapons)
      c.target = kNullEntity;
      return;
    }
    if ((tick_ + ei) % 4 != 0) return;  // scan for targets 4 times a second, staggered

    const UnitTypeDef& def = types_.get(u.type);
    if (u.owner == NEUTRAL_OWNER)
      if (const CScripted* sc = reg_.pool<CScripted>().tryGet(ei); sc && (sc->flags & kScriptCapturable)) {
        c.target = kNullEntity;  // 9.29: abandoned, nobody aboard to fire it
        return;
      }
    if (routing(ei) || (def.infantry() && mounted(ei))) {  // running for it, or riding in a lorry (9.26): no fight
      c.target = kNullEntity;
      return;
    }
    reactToFire(ei, c, u, p, o);
    if (u.stance == Stance::HoldFire) {  // ambush: only an explicit attack order opens fire
      c.target = kNullEntity;
      return;
    }
    if (o.type == OrderType::Move && (!def.turret || o.forced)) {  // marching infantry don't stop to shoot
      c.target = kNullEntity;
      return;
    }
    const int32_t range = maxRange(def);
    const int32_t scan = o.type == OrderType::AttackMove ? std::max(range, def.sight) : range;
    // Guns that fire high on an arc (9.25) need no line of fire, and may fire at enemies they only hear; they won't
    // drop a shell where their own men stand.
    int32_t arcSplash = -1;
    for (int w : def.weapons)
      if (w >= 0 && weapons_.get(w).indirect()) arcSplash = std::max(arcSplash, weapons_.get(w).splash);
    const bool arcGun = arcSplash >= 0;
    auto friendsNear = [&](Vec2i at) {
      bool near = false;
      const int32_t reach = arcSplash + LEPTONS_PER_TILE / 2;
      spatial_.query(at.x, at.y, reach, [&](uint32_t f) {
        if (near || f == ei) return;
        const CUnit& fv = units.get(f);
        if (fv.health <= 0 || !allied(fv.owner, u.owner) || fv.owner >= MAX_PLAYERS || types_.get(fv.type).isStructure()) return;
        const CPosition& fq = pos.get(f);
        near = distance(fq.x - at.x, fq.y - at.y) <= static_cast<uint32_t>(reach);
      });
      return near;
    };

    if (c.target.valid()) {  // keep shooting the same target while it stays reachable
      if (const CScripted* sc = reg_.pool<CScripted>().tryGet(c.target.index); sc && (sc->flags & kScriptUntargetable)) {
        c.target = kNullEntity;  // a script took it out of the fight
        return;
      }
      const CPosition& tp = pos.get(c.target.index);
      if (effectiveDistance(distance(tp.x - p.x, tp.y - p.y), c.target.index) <= scan + 256 &&
          (unitVisibleTo(u.owner, c.target.index) || (arcGun && heard(u.owner, c.target.index))) &&
          canEngage(ei, c.target.index) && !(arcGun && friendsNear({tp.x, tp.y})))
        return;
      c.target = kNullEntity;
    }
    // Everything in reach worth shooting, nearest first; the first one there is a shot at wins (9.25: a house
    // between them hides the nearer one).
    targetScratch_.clear();
    spatial_.query(p.x, p.y, scan + structureReach_, [&](uint32_t o2) {  // wider by the biggest structure's reach
      const CUnit& v = units.get(o2);
      if (allied(v.owner, u.owner) || v.health <= 0) return;
      const UnitTypeDef& vd = types_.get(v.type);
      if (!vd.targetable || !vd.autoTarget) return;
      if (const CScripted* sc = reg_.pool<CScripted>().tryGet(o2); sc && (sc->flags & kScriptUntargetable)) return;
      const CPosition& q = pos.get(o2);
      uint32_t d = distance(q.x - p.x, q.y - p.y);
      if (d > static_cast<uint32_t>(scan)) return;
      const ArmorClass armor = types_.get(v.type).armor;
      bool useful = false;
      for (int w : def.weapons) useful = useful || weapons_.damageCenti(weapons_.forTarget(w, armor), armor) > 0;
      if (!useful) return;
      if (!unitVisibleTo(u.owner, o2)) {
        if (!arcGun) return;
        d += 4 * LEPTONS_PER_TILE;  // only heard: what is seen comes first
      }
      targetScratch_.push_back({d, o2});
    });
    std::sort(targetScratch_.begin(), targetScratch_.end());
    int tries = 0;
    for (const auto& [d, o2] : targetScratch_) {
      if (++tries > 8) break;
      const bool seen = unitVisibleTo(u.owner, o2);
      if (!seen && !heard(u.owner, o2)) continue;
      if (!canEngage(ei, o2)) continue;
      if (arcGun) {
        const CPosition& q = pos.get(o2);
        if (friendsNear({q.x, q.y})) continue;
      }
      c.target = reg_.handle(o2);
      break;
    }
  });
}

// A unit under fire answers according to its stance. Aggressive units on the
// march stop to fight back (then carry on), and idle ones go after attackers
// they can't reach from where they stand. Forced marches ignore all of it.
void Simulation::reactToFire(uint32_t ei, CCombat& c, CUnit& u, const CPosition& p, COrder& o) {
  if (reg_.pool<CGarrisoned>().has(ei)) return;  // men inside shoot back from where they are
  if (!c.hurtBy.valid()) return;
  const Entity attacker = c.hurtBy;
  c.hurtBy = kNullEntity;  // handled once per hit
  if (tick_ - c.hurtTick > 30 || !reg_.alive(attacker) || !reg_.has<CUnit>(attacker)) return;
  if (o.forced || u.stance != Stance::Aggressive || o.type == OrderType::Attack || o.type == OrderType::Harvest ||
      o.type == OrderType::AttackGround)
    return;
  const UnitTypeDef& def = types_.get(u.type);
  if (def.speed <= 0 || def.scout) return;  // scouts fall back instead (stepScouts)
  if (holdsGround(def)) return;             // long-range guns answer from where they stand (9.22)
  const CPosition& ap = reg_.get<CPosition>(attacker);
  if (o.type == OrderType::Move) {
    o.type = OrderType::AttackMove;  // same destination, but fight on the way
  } else if (o.type == OrderType::Idle && !c.target.valid()) {
    if (distance(ap.x - p.x, ap.y - p.y) > static_cast<uint32_t>(16 * LEPTONS_PER_TILE)) return;
    o = COrder{};
    o.type = OrderType::AttackMove;
    o.goal = {ap.x, ap.y};
    requestPath(reg_.handle(ei), o.goal);
  }
}

void Simulation::stepWeapons() {
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  auto& prev = reg_.pool<CPrevPosition>();
  auto& turrets = reg_.pool<CTurret>();
  auto& orders = reg_.pool<COrder>();
  struct Shot {
    uint32_t shooter;
    int weapon;
    Vec2i from, at;
    Entity target;
    int32_t wide;  // extra scatter (a chip heard, not seen; 9.25)
  };
  std::vector<Shot> shots;

  reg_.each<CCombat, CUnit, CPosition, CFacing, CMover>(
      [&](uint32_t ei, CCombat& c, CUnit& u, CPosition& p, CFacing& f, CMover& m) {
        if (u.health <= 0) return;
        for (uint16_t& cd : c.cooldown)
          if (cd > 0) --cd;
        const UnitTypeDef& def = types_.get(u.type);
        CTurret* t = turrets.tryGet(ei);

        // Firing at a point (9.15): the ground, with the rounds one uses on men in the open.
        const COrder* ord = orders.tryGet(ei);
        const bool ground = ord && ord->type == OrderType::AttackGround;
        if (!ground && (!c.target.valid() || !reg_.alive(c.target) || !units.has(c.target.index))) {
          if (t) turnToward(t->angle, f.angle, t->wait, def.turretTurnTicks);  // turret back to the front
          return;
        }
        const Vec2i aim = ground ? ord->goal : Vec2i{pos.get(c.target.index).x, pos.get(c.target.index).y};
        const Angle desired = atan2Angle(aim.y - p.y, aim.x - p.x);
        bool aligned;
        if (t) {
          aligned = turnToward(t->angle, desired, t->wait, def.turretTurnTicks);
        } else {
          if (m.active) return;  // no turret: must stop to fire
          aligned = turnToward(f.angle, desired, f.turnWait, def.turnTicks);
        }
        if (!aligned) return;
        // Seen, or (guns firing on an arc) heard: fired at where its chip is, wider (9.25).
        const bool seen = ground || unitVisibleTo(u.owner, c.target.index);
        bool arcGun = false;
        for (int w : def.weapons) arcGun = arcGun || (w >= 0 && weapons_.get(w).indirect());
        if (!seen && !(arcGun && heard(u.owner, c.target.index))) return;
        if (def.towed() && !deployed(ei)) return;  // limbered up: it sets up first (9.22)

        const uint32_t d = ground ? distance(aim.x - p.x, aim.y - p.y)
                                  : static_cast<uint32_t>(effectiveDistance(distance(aim.x - p.x, aim.y - p.y), c.target.index));
        const ArmorClass armor = ground ? ArmorClass::Infantry : types_.get(units.get(c.target.index).type).armor;
        int lof = -1;  // worked out once, when a direct-fire weapon is ready
        for (size_t slot = 0; slot < def.weapons.size(); ++slot) {
          const int w = weapons_.forTarget(def.weapons[slot], armor);
          const WeaponDef& wd = weapons_.get(w);
          if (c.cooldown[slot] > 0 || d > static_cast<uint32_t>(wd.range)) continue;
          if (weapons_.damageCenti(w, armor) <= 0) continue;
          Vec2i at = aim;
          int32_t wide = 0;
          if (!ground && !wd.indirect()) {
            // Direct fire needs to see it, and a clear line to it (9.25).
            if (!seen) continue;
            if (lof < 0) lof = lineOfFire(ei, c.target.index) ? 1 : 0;
            if (!lof) continue;
          } else if (!ground && !seen) {
            // A chip: where it was last heard, to the nearest pair of tiles, and the rounds land wider.
            at = {(aim.x & ~(2 * LEPTONS_PER_TILE - 1)) + LEPTONS_PER_TILE, (aim.y & ~(2 * LEPTONS_PER_TILE - 1)) + LEPTONS_PER_TILE};
            wide = 2 * LEPTONS_PER_TILE;
          } else if (!ground && wd.projectile == ProjectileKind::Shell && wd.speed > 0) {
            // Gunners lead a moving target: where it will be when the shell comes down, if it keeps on (9.25).
            if (const CPrevPosition* pp = prev.tryGet(c.target.index)) {
              const int32_t vx = pos.get(c.target.index).x - pp->x, vy = pos.get(c.target.index).y - pp->y;
              if (vx || vy) {
                const int32_t flight = static_cast<int32_t>(d / static_cast<uint32_t>(wd.speed));
                at.x += std::clamp(vx * flight, -8 * LEPTONS_PER_TILE, 8 * LEPTONS_PER_TILE);
                at.y += std::clamp(vy * flight, -8 * LEPTONS_PER_TILE, 8 * LEPTONS_PER_TILE);
              }
            }
          }
          // A logistics warehouse within reach keeps the ammunition coming.
          // (Rounded up or down from shot to shot so that quick-firing guns gain exactly as much as slow ones.)
          const int32_t per = 100 + fireRateBonus(u.owner, p.x, p.y);
          const int32_t dither = per > 100 ? static_cast<int32_t>(hash32(tick_ * 2654435761u + ei * 40503u + static_cast<uint32_t>(slot)) % static_cast<uint32_t>(per)) : 0;
          c.cooldown[slot] = static_cast<uint16_t>(std::max(1, (wd.cooldown * 100 + dither) / per));
          if (const int32_t slow = conditionFirePercent(ei); slow != 100)  // prone or pinned men fire less (9.15)
            c.cooldown[slot] = static_cast<uint16_t>(std::min<int32_t>(60000, c.cooldown[slot] * slow / 100));
          shots.push_back({ei, w, {p.x, p.y}, at, ground ? kNullEntity : c.target, wide});
        }
      });

  // Resolve shots after the loop (creating projectiles adds components).
  for (const Shot& s : shots) fireShot(s.shooter, s.weapon, s.from, s.at, s.target, s.wide);
}

// One round fired: the flash and sound, what it gives away, and the round
// itself (a hit or a miss at once, or shells on their way).
void Simulation::fireShot(uint32_t shooter, int weapon, Vec2i from, Vec2i at, Entity target, int32_t wide) {
  auto& units = reg_.pool<CUnit>();
  const WeaponDef& wd = weapons_.get(weapon);
  const uint8_t owner = units.get(shooter).owner;
  SimEvent fire;
  fire.type = EventType::Fire;
  fire.owner = owner;
  fire.weapon = static_cast<uint16_t>(weapon);
  fire.from = from;
  fire.at = at;
  events_.push_back(fire);
  openFire(shooter, wd);  // an ambush sprung, a gun given away (condition.cpp)
  // A lunge mine or a charge set off by hand (9.18): the man goes with it.
  struct Expend {
    Simulation& sim;
    uint32_t shooter;
    bool on;
    ~Expend() {
      if (on && sim.reg_.pool<CUnit>().has(shooter)) {
        CUnit& su = sim.reg_.pool<CUnit>().get(shooter);
        sim.damage(shooter, sim.types_.get(su.type).maxHealth * 1000, kNullEntity);
      }
    }
  } expend{*this, shooter, wd.expend};
  if (wd.projectile == ProjectileKind::Instant) {
    if (target.valid() && static_cast<int32_t>(rng_.below(100)) < wd.accuracy) {
      impact(weapon, owner, at, target, from, reg_.handle(shooter));
    } else {
      const Vec2i miss{at.x + rng_.range(-110, 110), at.y + rng_.range(-110, 110)};
      impact(weapon, owner, miss, kNullEntity, from, reg_.handle(shooter));
    }
    return;
  }
  // Shells scatter more the farther they fly; salvo rockets scatter more still. An observer watching the target
  // halves the scatter of indirect fire (9.15).
  const uint32_t d = distance(at.x - from.x, at.y - from.y);
  const int32_t spread = static_cast<int32_t>(d / 20) / (wd.indirect() && spotted(owner, at) ? 2 : 1) + wide;
  for (int32_t b = 0; b < wd.burst; ++b) {
    Vec2i aim = at;
    const int32_t sp = spread + (wd.burst > 1 ? wd.burstSpread : 0);
    if (sp > 0) {
      aim.x += rng_.range(-sp, sp);
      aim.y += rng_.range(-sp, sp);
    }
    const Entity pe = reg_.create();
    CProjectile pr;
    pr.from = from;
    pr.to = aim;
    pr.x = from.x;
    pr.y = from.y;
    pr.total = static_cast<int32_t>(std::max<uint32_t>(1, distance(aim.x - from.x, aim.y - from.y)));
    pr.weapon = static_cast<uint16_t>(weapon);
    pr.owner = owner;
    pr.shooter = reg_.handle(shooter);
    pr.delay = static_cast<uint16_t>(b * 2);  // a ripple, not one bang
    reg_.add<CProjectile>(pe, pr);
  }
}

void Simulation::stepProjectiles() {
  struct Hit {
    uint32_t projectile;
    int weapon;
    uint8_t owner;
    Vec2i at, from;
    Entity shooter;
  };
  std::vector<Hit> hits;
  reg_.each<CProjectile>([&](uint32_t ei, CProjectile& pr) {
    if (pr.delay > 0) {
      --pr.delay;
      return;
    }
    pr.travelled += weapons_.get(pr.weapon).speed;
    if (pr.travelled >= pr.total) {
      pr.x = pr.to.x;
      pr.y = pr.to.y;
      hits.push_back({ei, pr.weapon, pr.owner, pr.to, pr.from, pr.shooter});
      return;
    }
    pr.x = pr.from.x + static_cast<int32_t>(static_cast<int64_t>(pr.to.x - pr.from.x) * pr.travelled / pr.total);
    pr.y = pr.from.y + static_cast<int32_t>(static_cast<int64_t>(pr.to.y - pr.from.y) * pr.travelled / pr.total);
  });
  for (const Hit& h : hits) {
    impact(h.weapon, h.owner, h.at, kNullEntity, h.from, h.shooter);
    dead_.push_back(h.projectile);
  }
}

void Simulation::impact(int weapon, uint8_t owner, Vec2i at, Entity directTarget, Vec2i from, Entity shooter) {
  const WeaponDef& wd = weapons_.get(weapon);
  noteDanger(at);  // civilians near it run for cover (9.24)
  // Burning fuel finds men wherever they are (9.17): no cover counts while it lands.
  struct Burning {
    bool& flag;
    Burning(bool& f, bool on) : flag(f) { flag = on; }
    ~Burning() { flag = false; }
  } burning(burning_, wd.flame);
  struct Hit {
    int& at;
    int was;
    Hit(int& a, int w) : at(a), was(a) { at = w; }
    ~Hit() { at = was; }
  } landing(hitWeapon_, weapon);
  int32_t bonus = 100 + groupBonus(shooter);  // bound units hit harder
  // Charging men at close quarters hit half as hard again (9.15).
  if (shooter.valid() && reg_.alive(shooter) && charging(shooter.index) && distance(at.x - from.x, at.y - from.y) <= 384u)
    bonus = bonus * 3 / 2;
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  auto& facings = reg_.pool<CFacing>();
  bool hit = false;
  // Which side of the victim the round strikes: a shot travelling the same way
  // the hull faces hits the thin rear armour.
  const bool directional = from != at;
  const Angle flight = directional ? atan2Angle(at.y - from.y, at.x - from.x) : 0;
  auto sideOf = [&](uint32_t victim) {
    if (!directional) return HitSide::Front;
    const int32_t d = std::abs(angleDelta(facings.get(victim).angle, flight));
    return d <= ANGLE_FULL / 8 ? HitSide::Rear : d < ANGLE_FULL * 3 / 8 ? HitSide::Side : HitSide::Front;
  };
  // A round landing on a structure's footprint hits the structure.
  const Entity building = structureAt(at.x >> LEPTON_SHIFT, at.y >> LEPTON_SHIFT);
  if (building.valid() && types_.get(units.get(building.index).type).targetable) {
    const ArmorClass ba = types_.get(units.get(building.index).type).armor;
    int32_t dmg = weapons_.damageCenti(weapon, ba) * bonus / 100 * ambushPercent(shooter, weapon, ba) / 100;
    if (allied(units.get(building.index).owner, owner)) dmg /= 2;
    damage(building.index, dmg, shooter);
    hit = true;
  }
  if (wd.splash > 0) {
    // Full damage at the centre, half at the edge; own units take half.
    // A vehicle is a big target: the blast is measured from its hull, not its
    // centre, so a shell that lands on a tank hits it in full (9.4). Men are
    // points, as before.
    constexpr int32_t kHullReach = 64;
    spatial_.query(at.x, at.y, wd.splash + kHullReach, [&](uint32_t o) {
      const CUnit& v = units.get(o);
      const UnitTypeDef& vd = types_.get(v.type);
      if (v.health <= 0 || vd.isStructure()) return;
      const CPosition& q = pos.get(o);
      uint32_t d = distance(q.x - at.x, q.y - at.y);
      const uint32_t hull = vd.infantry() ? 0u : static_cast<uint32_t>(std::min(vd.radius / 2, kHullReach));
      d = d > hull ? d - hull : 0;
      if (d > static_cast<uint32_t>(wd.splash)) return;
      const ArmorClass va = types_.get(v.type).armor;
      int32_t dmg = static_cast<int32_t>(static_cast<int64_t>(weapons_.damageCenti(weapon, va, sideOf(o))) * bonus / 100 *
                                         ambushPercent(shooter, weapon, va) / 100 * (wd.splash * 2 - static_cast<int32_t>(d)) /
                                         (wd.splash * 2));
      if (allied(v.owner, owner)) dmg /= 2;
      damage(o, dmg, shooter);
      hit = true;
    });
  } else {
    uint32_t victim = UINT32_MAX;
    if (directTarget.valid() && reg_.alive(directTarget) && units.has(directTarget.index)) {
      victim = directTarget.index;
      if (victim == building.index && hit) victim = UINT32_MAX;  // already hit above
    } else if (!hit) {
      uint32_t best = 72;  // a stray round hits whoever is right there
      spatial_.query(at.x, at.y, 72, [&](uint32_t o) {
        const CPosition& q = pos.get(o);
        const uint32_t d = distance(q.x - at.x, q.y - at.y);
        if (d < best && units.get(o).health > 0 && !types_.get(units.get(o).type).isStructure()) {
          best = d;
          victim = o;
        }
      });
    }
    if (victim != UINT32_MAX) {
      const ArmorClass va = types_.get(units.get(victim).type).armor;
      damage(victim, weapons_.damageCenti(weapon, va, sideOf(victim)) * bonus / 100 * ambushPercent(shooter, weapon, va) / 100,
             shooter);
      hit = true;
    }
  }
  // Men round where it landed get their heads down (9.15).
  if (owner < MAX_PLAYERS) suppressAround(weapon, owner, at);
  // Smoke rounds (9.15) lay a cloud as wide as their burst.
  if (wd.smoke > 0 && smoke_.size() < 256)
    smoke_.push_back({at, std::clamp(std::max(wd.splash * 2, 2 * LEPTONS_PER_TILE), 256, 8 * LEPTONS_PER_TILE),
                      tick_ + static_cast<uint32_t>(wd.smoke) * TICKS_PER_SECOND});
  // A heavy shell landing on river ice breaks it (9.11): artillery and the big
  // guns' high explosive, rocket salvoes. Whatever stood on that tile goes through.
  if (wd.splash >= 256) {
    const int tx = at.x >> LEPTON_SHIFT, ty = at.y >> LEPTON_SHIFT;
    if (map_.iced(tx, ty) && map_.setIce(tx, ty, tx, ty, false)) drownIn(tx, ty, tx, ty);
  }
  // Big high explosive leaves a crater men can get into (9.22): artillery, bombs, the heavy guns' HE.
  if (wd.splash >= 192 && wd.damage >= 100 && weapons_.warhead(wd.warhead).id == "he" && wd.smoke == 0) {
    const int tx = at.x >> LEPTON_SHIFT, ty = at.y >> LEPTON_SHIFT;
    if (map_.inBounds(tx, ty) && !map_.iced(tx, ty) && map_.info(tx, ty).waterDepth <= 0)
      addBattleMark(at, kCraterCover, UINT32_MAX);
  }
  SimEvent ev;
  ev.type = EventType::Impact;
  ev.owner = owner;
  ev.weapon = static_cast<uint16_t>(weapon);
  ev.at = at;
  ev.hit = hit;
  events_.push_back(ev);
}

// `amount` is in hundredths of a hit point, so rifles chip away at armour.
void Simulation::damage(uint32_t victim, int32_t amount, Entity shooter) {
  if (amount <= 0) return;
  CUnit& u = reg_.pool<CUnit>().get(victim);
  if (u.health <= 0) return;
  const UnitTypeDef& vd = types_.get(u.type);
  if (!vd.targetable) return;
  if (!scriptDamage_ && invulnerable(victim)) return;  // a set piece: only the script can hurt it
  // Vehicles hull-down (9.22): behind rocks, a wall, a hedge or the edge of a wood, half the cover men get there.
  if (!vd.infantry() && !vd.isStructure() && !burning_ && vd.locomotor != Locomotor::Amphibious) {
    const CPosition& vp = reg_.pool<CPosition>().get(victim);
    const uint8_t cover = coverAt(vp.x >> LEPTON_SHIFT, vp.y >> LEPTON_SHIFT) / 2;
    if (cover) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * (100 - cover) / 100));
  }
  // Behind a fold in the ground from the shooter (9.22): a reverse slope. Direct fire only (4-13 tiles off).
  if (!vd.isStructure() && shooter.valid() && reg_.alive(shooter) && reg_.has<CPosition>(shooter) && !burning_) {
    const CPosition& vp = reg_.pool<CPosition>().get(victim);
    const CPosition& sp = reg_.get<CPosition>(shooter);
    const int32_t fold = reverseSlopePercent({vp.x, vp.y}, {sp.x, sp.y});
    if (fold < 100) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * fold / 100));
  }
  // Infantry in a trench or behind sandbags take less; inside a building, half.
  if (vd.infantry()) {
    const CPosition& vp = reg_.pool<CPosition>().get(victim);
    const uint8_t cover = burning_ ? 0 : coverAt(vp.x >> LEPTON_SHIFT, vp.y >> LEPTON_SHIFT);
    if (cover && !reg_.pool<CGarrisoned>().has(victim)) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * (100 - cover) / 100));
    const int32_t shelter = burning_ ? 100 : shelterPercent(victim);
    if (shelter < 100) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * shelter / 100));
    const int32_t low = conditionShelterPercent(victim);  // prone or pinned: harder to hit (9.15)
    if (low < 100) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * low / 100));
    const int32_t escorted = escortPercent(victim);  // beside an armoured carrier (9.17)
    if (escorted < 100) amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * escorted / 100));
  }
  if (const int32_t dug = burning_ ? 100 : abilityShelterPercent(victim); dug < 100)  // dug in (9.15)
    amount = std::max(1, static_cast<int32_t>(static_cast<int64_t>(amount) * dug / 100));
  // Remember who is shooting at us, so we can answer.
  if (shooter.valid() && reg_.alive(shooter) && reg_.has<CUnit>(shooter) &&
      !allied(reg_.get<CUnit>(shooter).owner, u.owner)) {
    if (CCombat* c = reg_.pool<CCombat>().tryGet(victim)) {
      c->hurtBy = shooter;
      c->hurtTick = tick_;
    }
    // The rest of its unit hears it too and answers as if hit (9.15).
    if (const CGroup* g = groupOf(reg_.handle(victim)))
      for (Entity m : g->members) {
        if (m.index == victim || !reg_.alive(m)) continue;
        if (CCombat* mc = reg_.pool<CCombat>().tryGet(m.index); mc && (!mc->hurtBy.valid() || tick_ - mc->hurtTick > 30)) {
          mc->hurtBy = shooter;
          mc->hurtTick = tick_;
        }
      }
    // The alert (9.15): at most one every eight seconds for a side, sooner for a fight somewhere else.
    const CPosition& vp = reg_.pool<CPosition>().get(victim);
    if (u.owner < MAX_PLAYERS && vd.category != UnitCategory::Fortification) {
      const uint32_t since = tick_ - alertTick_[u.owner];
      const bool elsewhere = distance(vp.x - alertAt_[u.owner].x, vp.y - alertAt_[u.owner].y) > 20u * LEPTONS_PER_TILE;
      if (alertTick_[u.owner] == 0 || since >= 8 * TICKS_PER_SECOND || (elsewhere && since >= 2 * TICKS_PER_SECOND)) {
        alertTick_[u.owner] = tick_ ? tick_ : 1;
        alertAt_[u.owner] = {vp.x, vp.y};
        SimEvent al;
        al.type = EventType::UnderAttack;
        al.owner = u.owner;
        al.unitType = u.type;
        al.at = {vp.x, vp.y};
        events_.push_back(al);
      }
    }
  }
  const int64_t total = static_cast<int64_t>(amount) + u.damageFrac;
  const int64_t whole = total / 100;
  u.damageFrac = static_cast<uint8_t>(total % 100);
  // The worth of what each weapon tears off (9.20, for pricing call-ins; read by no rule).
  if (hitWeapon_ >= 0 && u.owner < MAX_PLAYERS && vd.maxHealth > 0 && vd.category != UnitCategory::Fortification)
    worthHit_[u.owner][hitWeapon_] += std::min<int64_t>(whole, std::max(0, u.health)) * vd.cost / vd.maxHealth;
  const int stateBefore = vd.isStructure() ? damageStateFor(u.health, vd.maxHealth) : 0;
  u.health = static_cast<int32_t>(std::max<int64_t>(static_cast<int64_t>(u.health) - whole, -1000000));
  // 9.29: knocked into a worse state, a building may hold fewer men (they get out once the tick's shooting is done).
  if (vd.isStructure() && vd.garrison > 0 && u.health > 0 && damageStateFor(u.health, vd.maxHealth) > stateBefore &&
      reg_.pool<CGarrison>().has(victim))
    pendingRoom_.push_back(victim);
  if (u.health > 0) return;
  dead_.push_back(victim);
  // A transport knocked out (9.18): the men aboard bail out hurt, or go down with it at sea.
  if (vd.transport())
    if (const CGarrison* g = reg_.pool<CGarrison>().tryGet(victim); g && !g->occupants.empty()) {
      const Entity carrier = reg_.handle(victim);
      Vec2i shore;
      const bool ashore = transportExit(carrier, shore);
      const std::vector<Entity> aboard = g->occupants;
      for (Entity m : aboard) {
        if (!reg_.alive(m) || !reg_.has<CGarrisoned>(m)) continue;
        leaveBuilding(m);
        if (reg_.has<CUnit>(m)) damage(m.index, types_.get(reg_.get<CUnit>(m).type).maxHealth * (ashore ? 50 : 3000), shooter);
      }
    }
  // Civilians killed (9.24); experience for the one who did it (missions with veterancy).
  if (const CScripted* sc = reg_.pool<CScripted>().tryGet(victim); sc && (sc->flags & kScriptCivilian)) ++counters_["civilians_killed"];
  else if (script_.veterancy && shooter.valid() && reg_.alive(shooter) && reg_.has<CUnit>(shooter) && !allied(reg_.get<CUnit>(shooter).owner, u.owner) &&
           vd.category != UnitCategory::Fortification)
    addExperience(shooter.index, std::max(5, vd.cost / 10));
  // The mission's tally (field works don't count).
  if (vd.category != UnitCategory::Fortification) {
    if (u.owner < MAX_PLAYERS) ++losses_[u.owner];
    if (shooter.valid() && reg_.alive(shooter) && reg_.has<CUnit>(shooter)) {
      const uint8_t killer = reg_.get<CUnit>(shooter).owner;
      if (killer < MAX_PLAYERS && !allied(killer, u.owner)) ++kills_[killer];
    }
  }
  const CPosition& p = reg_.pool<CPosition>().get(victim);
  if (vd.infantry() && u.owner < MAX_PLAYERS) shaken({p.x, p.y}, u.owner);  // friends close by are shaken (9.15)
  // A building knocked down leaves a heap of rubble: cover for men, and it hides a little (9.25).
  if (vd.isStructure() && vd.sightHeight >= 64 && vd.category != UnitCategory::Fortification)
    if (const CStructure* st = reg_.pool<CStructure>().tryGet(victim))
      for (int y = st->ty; y < st->ty + st->h; ++y)
        for (int x = st->tx; x < st->tx + st->w; ++x) {
          if (st->turned && (!map_.inBounds(x, y) || tileStructure_[static_cast<size_t>(y) * map_.width() + x] != victim)) continue;
          if (((x + y) & 1) == 0 || (st->w == 1 && st->h == 1)) pendingRubble_.push_back({x, y});
        }
  // 9.29: where a building, a bunker or a bridge piece fell its ruin stands (not field works: they just go).
  if (vd.isStructure() && !(vd.category == UnitCategory::Fortification && (vd.garrison <= 0 || vd.cover > 0)) && !vd.hiddenWork())
    if (const CStructure* st = reg_.pool<CStructure>().tryGet(victim)) {
      Ruin r;
      r.type = u.type;
      r.owner = u.owner;
      r.turned = st->turned;
      r.yaw = st->yaw;
      r.tx = st->tx;
      r.ty = st->ty;
      r.x = p.x;
      r.y = p.y;
      r.w = static_cast<uint8_t>(std::clamp(st->w, 1, 255));
      r.h = static_cast<uint8_t>(std::clamp(st->h, 1, 255));
      r.tick = tick_;
      pendingRuins_.push_back(r);
    }
  // A knocked-out vehicle's hulk is cover while it stands (9.22).
  if (!vd.infantry() && !vd.isStructure() && vd.locomotor != Locomotor::Amphibious && vd.radius >= 64) {
    const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
    if (map_.inBounds(tx, ty) && map_.info(tx, ty).waterDepth <= 0) addBattleMark({p.x, p.y}, kWreckCover, tick_ + kWreckTicks);
  }
  SimEvent ev;
  ev.type = EventType::UnitDied;
  ev.owner = u.owner;
  ev.unitType = u.type;
  ev.at = {p.x, p.y};
  ev.facing = reg_.pool<CFacing>().get(victim).angle;
  if (const CTurret* t = reg_.pool<CTurret>().tryGet(victim)) ev.turret = t->angle;
  else ev.turret = ev.facing;
  ev.byWeapon = static_cast<int16_t>(hitWeapon_);
  events_.push_back(ev);
}

void Simulation::removeDead() {
  fitGarrisons();  // 9.29: buildings knocked about this tick hold fewer men
  if (dead_.empty()) return;
  std::sort(dead_.begin(), dead_.end());
  dead_.erase(std::unique(dead_.begin(), dead_.end()), dead_.end());
  for (size_t k = 0; k < dead_.size(); ++k) destroyEntity(dead_[k]);  // may add men lost with a bridge
  dead_.clear();
  for (const Vec2i& t : pendingRubble_)
    addBattleMark({t.x * LEPTONS_PER_TILE + 128, t.y * LEPTONS_PER_TILE + 128}, kRubbleCover, UINT32_MAX);
  pendingRubble_.clear();
  for (const Ruin& r : pendingRuins_) {
    if (ruins_.size() >= kMaxRuins) ruins_.erase(ruins_.begin());
    ruins_.push_back(r);
  }
  pendingRuins_.clear();
}

}  // namespace pioneer
