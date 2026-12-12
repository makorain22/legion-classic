// Pioneer Engine - orders, path following, collision and vision.
#include <algorithm>
#include <tuple>

#include "pioneer/core/jobs.hpp"
#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
constexpr int kPathBudgetPerTick = 60000;  // A* node expansions per tick, all units together
constexpr int kStuckCheckTicks = 30;
constexpr int kChaseReplanTicks = 15;
// Reverse gear (9.4): a vehicle sent a short way to its rear backs up instead
// of turning round, so its front armour (and its gun) stay towards the enemy.
constexpr int32_t kReverseShort = 5 * LEPTONS_PER_TILE;     // any move this short
constexpr int32_t kReverseContact = 12 * LEPTONS_PER_TILE;  // while in contact (shooting or being shot at)
constexpr int32_t kReverseSpeed = 60;                       // percent of the forward speed
constexpr uint32_t kContactTicks = 5 * 15;
constexpr uint32_t kPostTicks = 3 * 15;  // quiet this long, a unit turns back to its post facing
}  // namespace

// How far (leptons) this unit will back up rather than turn round: 0 for men
// and anything that turns on the spot.
int32_t Simulation::reverseReach(uint32_t ei, const UnitTypeDef& def) const {
  if (def.locomotor == Locomotor::Foot || def.turnTicks <= 0 || def.speed <= 0) return 0;
  const CCombat* c = reg_.pool<CCombat>().tryGet(ei);
  const bool contact = c && (c->target.valid() || (c->hurtTick != 0 && tick_ - c->hurtTick < kContactTicks));
  return contact ? kReverseContact : kReverseShort;
}

bool Simulation::wouldReverse(Entity e, Vec2i to) const {
  if (!reg_.alive(e) || !reg_.has<CUnit>(e)) return false;
  const UnitTypeDef& def = types_.get(reg_.get<CUnit>(e).type);
  const CPosition& p = reg_.get<CPosition>(e);
  const int32_t reach = reverseReach(e.index, def);
  if (reach <= 0 || (to.x == p.x && to.y == p.y)) return false;
  return distance(to.x - p.x, to.y - p.y) <= static_cast<uint32_t>(reach) &&
         std::abs(angleDelta(reg_.get<CFacing>(e).angle, atan2Angle(to.y - p.y, to.x - p.x))) > ANGLE_FULL * 5 / 16;
}

void Simulation::requestPath(Entity e, Vec2i goal) {
  if (types_.get(reg_.get<CUnit>(e).type).speed <= 0) return;  // structures stay put
  CMover& m = reg_.get<CMover>(e);
  if (tick_ < m.retryTick) return;  // backing off after failed requests
  m.request = nextRequest_++;
  m.requestGoal = goal;
  pathQueue_.push_back({e, goal, m.request});
}

void Simulation::setPath(Entity e, std::vector<Vec2i> path) {
  CMover& m = reg_.get<CMover>(e);
  m.path = std::move(path);
  m.index = 0;
  m.active = !m.path.empty();
  m.request = 0;
  m.bestDist = INT32_MAX;
  m.stuckTicks = 0;
}

// Path requests are served in order, a bounded amount of work per tick, so a
// thousand units ordered at once never freeze the game.
void Simulation::processPathQueue() {
  int budget = kPathBudgetPerTick;
  while (pathQueueHead_ < pathQueue_.size() && budget > 0) {
    const PathRequest r = pathQueue_[pathQueueHead_++];
    if (!reg_.alive(r.unit)) continue;
    CMover* m = reg_.tryGet<CMover>(r.unit);
    if (!m || m->request != r.id) continue;  // superseded by a newer order
    const CPosition& p = reg_.get<CPosition>(r.unit);
    const Locomotor loco = types_.get(reg_.get<CUnit>(r.unit).type).locomotor;
    std::vector<Vec2i> path;
    pathfinder_.findPath({p.x, p.y}, r.goal, loco, path, 150000);
    ++stats_.pathSearches;
    stats_.pathExpansions += pathfinder_.expansionsLastCall();
    budget -= static_cast<int>(pathfinder_.expansionsLastCall()) + 400;  // every search costs something
    if (path.empty()) {
      m->request = 0;
      m->active = false;
      // Back off: 1 s, 2 s, 3 s... then give up on the order.
      ++m->failures;
      m->retryTick = tick_ + TICKS_PER_SECOND * m->failures;
      if (m->failures >= 4) {
        setOrderIdle(r.unit);
        m->failures = 0;
      }
    } else {
      m->failures = 0;
      setPath(r.unit, std::move(path));
    }
  }
  if (pathQueueHead_ >= pathQueue_.size()) {
    pathQueue_.clear();
    pathQueueHead_ = 0;
  }
  stats_.pathQueue = static_cast<uint32_t>(pathQueue_.size() - pathQueueHead_);
}

// High-level behaviour per order: chasing attack targets, resuming an
// attack-move after a fight, going idle on arrival.
void Simulation::stepOrders() {
  reg_.each<COrder, CMover, CPosition, CUnit>([&](uint32_t ei, COrder& o, CMover& m, CPosition& p, CUnit& u) {
    const Entity e = reg_.handle(ei);
    const UnitTypeDef& def = types_.get(u.type);
    switch (o.type) {
      case OrderType::Idle: {
        // Standing at its post: once a fight is over it turns back to the
        // front it was given (9.5).
        if (o.faceTo < 0 || def.speed <= 0 || m.active || m.request) break;
        CFacing& f = reg_.get<CFacing>(e);
        if (facingOf(f.angle) == facingOf(static_cast<Angle>(o.faceTo))) break;
        if (reg_.pool<CGarrisoned>().has(ei)) break;
        if (const CCombat* c = reg_.pool<CCombat>().tryGet(ei))
          if (c->target.valid() || (c->hurtTick != 0 && tick_ - c->hurtTick < kPostTicks)) break;
        turnToward(f.angle, static_cast<Angle>(o.faceTo), f.turnWait, def.turnTicks);
        break;
      }
      case OrderType::Harvest:  // run by the economy step
      case OrderType::Repair:
      case OrderType::Occupy:  // organisation.cpp
        break;
      case OrderType::Move:
        if (formationOf(e)) break;  // marching in formation: the frame says when it has arrived
        if (!m.active && !m.request) {
          // Arrived: turn to face the formation's front, then stand. The
          // front is kept as the unit's post facing.
          CFacing& f = reg_.get<CFacing>(e);
          if (o.faceTo < 0 || def.speed <= 0 || turnToward(f.angle, static_cast<Angle>(o.faceTo), f.turnWait, def.turnTicks)) {
            o.type = OrderType::Idle;
            o.forced = false;
          }
        }
        break;
      case OrderType::Attack: {
        if (!reg_.alive(o.target) || !reg_.has<CUnit>(o.target)) {
          setOrderIdle(e);
          break;
        }
        const CPosition& tp = reg_.get<CPosition>(o.target);
        const int32_t d = effectiveDistance(distance(tp.x - p.x, tp.y - p.y), o.target.index);
        if (def.speed <= 0 || reg_.pool<CGarrisoned>().has(ei)) break;  // emplacements and men inside fire from where they are
        if (d <= maxRange(def) && unitVisibleTo(u.owner, o.target.index) && canEngage(ei, o.target.index)) {
          m.active = false;  // in range: stand and fire
          m.request = 0;
        } else if (d <= maxRange(def) && unitVisibleTo(u.owner, o.target.index)) {
          // In range but something is in the way (9.25): step to a spot with a clear shot, else close in.
          if ((!m.active && !m.request) || (tick_ + ei) % kChaseReplanTicks == 0) {
            o.chasedAt = {tp.x, tp.y};
            const Vec2i spot = firingSpot(ei, o.target.index);
            requestPath(e, spot.x >= 0 ? spot : o.chasedAt);
          }
        } else if ((!m.active && !m.request) ||
                   ((tick_ + ei) % kChaseReplanTicks == 0 && distance(tp.x - o.chasedAt.x, tp.y - o.chasedAt.y) > 512)) {
          o.chasedAt = {tp.x, tp.y};
          requestPath(e, o.chasedAt);
        }
        break;
      }
      case OrderType::AttackGround: {
        // Into range of the point, then stand and keep firing at it (combat.cpp).
        if (def.speed <= 0 || reg_.pool<CGarrisoned>().has(ei)) break;
        const int32_t d = static_cast<int32_t>(distance(o.goal.x - p.x, o.goal.y - p.y));
        if (d <= maxRange(def) - 64) {
          m.active = false;
          m.request = 0;
        } else if (!m.active && !m.request) {
          requestPath(e, o.goal);
        }
        break;
      }
      case OrderType::AttackMove: {
        const CCombat* c = reg_.pool<CCombat>().tryGet(ei);
        if (c && reg_.alive(c->target)) {
          const CPosition& tp = reg_.get<CPosition>(c->target);
          const int32_t d = effectiveDistance(distance(tp.x - p.x, tp.y - p.y), c->target.index);
          if (d <= maxRange(def)) {
            // In range: halt and fight. (Turrets still fire on the move under a
            // plain Move order; attack-move means "stop and engage".)
            m.active = false;
            m.request = 0;
          } else if (formationOf(e)) {
            // In formation: the body closes with the enemy together (formation.cpp).
          } else if ((!m.active && !m.request) || (tick_ + ei) % kChaseReplanTicks == 0) {
            o.chasedAt = {tp.x, tp.y};
            requestPath(e, o.chasedAt);
          }
        } else if (formationOf(e)) {
          // keeps its slot
        } else if (!m.active && !m.request) {
          if (distance(o.goal.x - p.x, o.goal.y - p.y) <= 192) o.type = OrderType::Move;  // arrived: face the front
          else requestPath(e, o.goal);  // resume the advance
        }
        break;
      }
    }
  });
}

void Simulation::stepMovement() {
  auto& fmembers = reg_.pool<CFormationMember>();
  auto& forms = reg_.pool<CFormation>();
  reg_.each<CMover, CPosition, CPrevPosition, CFacing, CUnit, CAnim>(
      [&](uint32_t ei, CMover& m, CPosition& pos, CPrevPosition& prev, CFacing& facing, CUnit& unit, CAnim& anim) {
        prev.x = pos.x;
        prev.y = pos.y;
        anim.moving = false;
        if (!m.active) return;
        const UnitTypeDef& def = types_.get(unit.type);
        // A towed gun set up (or setting up) packs up first, and goes when it is limbered (9.22).
        if (def.towed())
          if (CDeploy* dp = reg_.pool<CDeploy>().tryGet(ei); dp && dp->state != CDeploy::kLimbered) {
            if (dp->state == CDeploy::kDeployed) {
              dp->state = CDeploy::kPacking;
              dp->ticks = static_cast<uint16_t>(def.packTicks);
            } else if (dp->state == CDeploy::kDeploying) {  // half set up: as long to undo as it had done
              dp->state = CDeploy::kPacking;
              dp->ticks = static_cast<uint16_t>(std::max<int32_t>(1, def.packTicks * (def.deployTicks - dp->ticks) / def.deployTicks));
            }
            m.stuckTicks = 0;
            return;
          }
        if (m.index >= m.path.size()) {
          m.active = false;
          return;
        }
        const Vec2i wp = m.path[m.index];
        const int32_t dx = wp.x - pos.x, dy = wp.y - pos.y;
        const uint32_t dist = distance(dx, dy);

        // Keeping its slot in a marching formation (not while it finds its own
        // way round an obstacle): the waypoint is the slot, renewed every tick.
        const CFormation* form = nullptr;
        Angle heading = 0;
        if (const CFormationMember* fm = fmembers.tryGet(ei))
          if (!(fm->flags & CFormationMember::kDetour) && fm->formation.valid() && reg_.alive(fm->formation)) {
            form = forms.tryGet(fm->formation.index);
            heading = fm->heading;
          }

        // Stuck detection: if we haven't got closer for a while, re-plan.
        if (form) {
          // the formation looks after its members
        } else if (static_cast<int32_t>(dist) + 24 < m.bestDist) {
          m.bestDist = static_cast<int32_t>(dist);
          m.stuckTicks = 0;
        } else if (++m.stuckTicks > kStuckCheckTicks) {
          m.stuckTicks = 0;
          m.bestDist = INT32_MAX;
          if (m.repaths < 3 && !m.path.empty()) {
            ++m.repaths;
            requestPath(reg_.handle(ei), m.path.back());
          } else {
            m.active = false;
          }
          return;
        }

        // Which way the hull should point. Reverse gear: the way to go lies
        // behind the hull and the trip is short. Judged afresh every tick; it
        // holds steady because backing up keeps the waypoint astern, just as
        // driving forward keeps it ahead. A formation backing up as a body
        // says so itself; a member in its slot faces the way the body goes.
        const bool vehicle = def.locomotor != Locomotor::Foot && def.turnTicks > 0;
        Angle desired = atan2Angle(dy, dx);
        bool reverse = false;
        if (form && form->reverse && vehicle) {
          reverse = true;
          desired = form->facing;
        } else if (form && form->moving && dist <= 64) {
          desired = heading;
        } else if (dist > 0 && std::abs(angleDelta(facing.angle, desired)) > ANGLE_FULL * 5 / 16) {
          const int32_t limit = reverseReach(ei, def);
          int64_t left = dist;
          if (form) left += form->remaining;
          for (size_t i = m.index + 1; i < m.path.size() && left <= limit; ++i)
            left += distance(m.path[i].x - m.path[i - 1].x, m.path[i].y - m.path[i - 1].y);
          reverse = left <= limit;
          if (reverse) desired = static_cast<Angle>((desired + ANGLE_FULL / 2) & ANGLE_MASK);
        }

        // The ground underfoot sets the pace (slopes, mud, fords); men under fire crawl, or don't move at all (9.15).
        int32_t under = def.infantry() ? conditionSpeedPercent(ei) : 100;
        if (under == 0) return;
        under = under * abilitySpeedPercent(ei) / 100;  // sprinting, charging
        const int32_t speed = std::max<int32_t>(
            1, moveSpeed(ei, def, pos.x >> LEPTON_SHIFT, pos.y >> LEPTON_SHIFT) * (reverse ? kReverseSpeed : 100) / 100 * under / 100);
        auto arrive = [&]() {
          pos.x = wp.x;
          pos.y = wp.y;
          anim.moving = dist > 0;
          ++m.index;
          m.bestDist = INT32_MAX;
          if (m.index >= m.path.size()) {
            m.active = false;
            m.repaths = 0;
          }
          if (anim.moving && ++anim.timer >= def.animTicks) {
            anim.timer = 0;
            anim.frame = static_cast<uint8_t>((anim.frame + 1) & 3);
          }
        };
        const int32_t want = facingOf(desired), have = facingOf(facing.angle);
        // The last step. A vehicle in formation takes one every tick, so it
        // must point the right way first or it would slide sideways.
        if (dist <= static_cast<uint32_t>(speed) && (!form || want == have || dist <= 6 || def.turnTicks == 0)) {
          if (form && def.turnTicks == 0 && dist > 6) facing.angle = angleOfFacing(want);
          arrive();
          return;
        }

        // Turn in visible 1/16 steps before driving, like the classics.
        if (want != have) {
          if (def.turnTicks == 0) {
            facing.angle = angleOfFacing(want);
          } else {
            if (facing.turnWait > 0) {
              --facing.turnWait;
              return;
            }
            facing.angle = angleOfFacing(have + (angleDelta(facing.angle, desired) > 0 ? 1 : -1));
            facing.turnWait = static_cast<uint8_t>(def.turnTicks - 1);
            // Vehicles may creep forward while turning gently, not while pivoting hard.
            if (std::abs(angleDelta(facing.angle, desired)) > ANGLE_PER_FACING) return;
          }
        }
        if (dist <= static_cast<uint32_t>(speed)) {
          arrive();
          return;
        }

        const int32_t nx = pos.x + static_cast<int32_t>(static_cast<int64_t>(dx) * speed / dist);
        const int32_t ny = pos.y + static_cast<int32_t>(static_cast<int64_t>(dy) * speed / dist);
        const int ctx = pos.x >> LEPTON_SHIFT, cty = pos.y >> LEPTON_SHIFT;
        const int ntx = nx >> LEPTON_SHIFT, nty = ny >> LEPTON_SHIFT;
        if ((ntx != ctx || nty != cty) && !map_.passable(ntx, nty, def.locomotor)) {
          m.stuckTicks = kStuckCheckTicks;  // terrain changed under us: re-plan next tick
          return;
        }
        pos.x = nx;
        pos.y = ny;
        anim.moving = true;
        if (++anim.timer >= def.animTicks) {
          anim.timer = 0;
          anim.frame = static_cast<uint8_t>((anim.frame + 1) & 3);
        }
      });
}

void Simulation::rebuildSpatial() {
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  spatial_.beginBuild();
  for (uint32_t e : units.entities()) {
    const CPosition& p = pos.get(e);
    spatial_.count(p.x, p.y);
  }
  spatial_.endCount();
  for (uint32_t e : units.entities()) {
    const CPosition& p = pos.get(e);
    spatial_.insert(e, p.x, p.y);
  }
}

// Units push apart so they don't stack. Pushes are summed first and applied
// afterwards, so the result doesn't depend on processing order within a tick.
void Simulation::stepSeparation() {
  auto& units = reg_.pool<CUnit>();
  auto& pos = reg_.pool<CPosition>();
  const auto& ents = units.entities();
  pushX_.assign(ents.size(), 0);
  pushY_.assign(ents.size(), 0);
  for (size_t i = 0; i < ents.size(); ++i) {
    const uint32_t e = ents[i];
    const CPosition& p = pos.get(e);
    const UnitTypeDef& da = types_.get(units.get(e).type);
    if (da.isStructure() || reg_.pool<CGarrisoned>().has(e)) continue;  // never pushed; their tiles are blocked anyway
    const int32_t ra = da.radius;
    int32_t px = 0, py = 0;
    spatial_.query(p.x, p.y, ra + 120, [&](uint32_t o) {
      if (o == e) return;
      const CPosition& q = pos.get(o);
      const UnitTypeDef& db = types_.get(units.get(o).type);
      if (db.isStructure() || reg_.pool<CGarrisoned>().has(o)) return;
      const int32_t rb = db.radius;
      // Vehicles keep almost their full width apart; infantry may bunch up.
      const int32_t want = (ra > 60 && rb > 60) ? (ra + rb) * 9 / 10 : (ra + rb) * 7 / 10;
      int32_t dx = p.x - q.x, dy = p.y - q.y;
      if (std::abs(dx) >= want || std::abs(dy) >= want) return;
      uint32_t d = distance(dx, dy);
      if (d >= static_cast<uint32_t>(want)) return;
      if (d == 0) {  // exactly on top: separate along a direction picked by id
        dx = (e < o) ? 1 : -1;
        dy = static_cast<int32_t>(e % 3) - 1;
        d = 1;
      }
      const int32_t overlap = want - static_cast<int32_t>(d);
      // Lighter units (smaller radius) get pushed more.
      const int32_t share = overlap * rb / (ra + rb);
      px += static_cast<int32_t>(static_cast<int64_t>(dx) * share / static_cast<int32_t>(d));
      py += static_cast<int32_t>(static_cast<int64_t>(dy) * share / static_cast<int32_t>(d));
    });
    const int32_t cap = ra > 60 ? 28 : 20;
    pushX_[i] = std::clamp(px / 2, -cap, cap);
    pushY_[i] = std::clamp(py / 2, -cap, cap);
  }
  for (size_t i = 0; i < ents.size(); ++i) {
    if (!pushX_[i] && !pushY_[i]) continue;
    CPosition& p = pos.get(ents[i]);
    const Locomotor loco = types_.get(units.get(ents[i]).type).locomotor;
    const int32_t nx = std::clamp(p.x + pushX_[i], 0, map_.widthLeptons() - 1);
    const int32_t ny = std::clamp(p.y + pushY_[i], 0, map_.heightLeptons() - 1);
    if (map_.passable(nx >> LEPTON_SHIFT, ny >> LEPTON_SHIFT, loco)) {
      p.x = nx;
      p.y = ny;
    }
  }
}

// Woodland from the map's trees (always: tree snipers and cover use it; 9.22), and smoke from the clouds drifting now.
void Simulation::rebuildGround() {
  const int W = map_.width(), H = map_.height();
  std::vector<uint8_t>& g = vision_.groundData();
  if (g.size() != static_cast<size_t>(W) * H) g.assign(static_cast<size_t>(W) * H, 0);
  const uint32_t propCount = static_cast<uint32_t>(map_.props().size() + map_.vehicles.size() * 65536);  // 9.29: and vehicles
  if (groundDirty_ || groundProps_ != propCount) {
    groundDirty_ = false;
    groundProps_ = propCount;
    for (uint8_t& v : g) v &= static_cast<uint8_t>(~(Vision::kWood | Vision::kWoodEdge));
    {
      // A tile with a tree on it, with trees on at least three of the tiles round it, is woodland.
      std::vector<uint8_t> trees(g.size(), 0);
      for (const Prop& p : map_.props()) {
        const bool tree = propIsTree(p.kind);
        const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
        if (tree && map_.inBounds(tx, ty)) trees[static_cast<size_t>(ty) * W + tx] = 1;
      }
      auto treed = [&](int x, int y) { return map_.inBounds(x, y) && trees[static_cast<size_t>(y) * W + x]; };
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
          if (!treed(x, y)) continue;
          int round = 0;
          for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) round += (dx || dy) && treed(x + dx, y + dy);
          if (round >= 3) g[static_cast<size_t>(y) * W + x] |= Vision::kWood;
        }
      // Its outskirts: woodland with open ground beside it.
      auto wood = [&](int x, int y) { return map_.inBounds(x, y) && (g[static_cast<size_t>(y) * W + x] & Vision::kWood); };
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
          if (wood(x, y) && !(wood(x + 1, y) && wood(x - 1, y) && wood(x, y + 1) && wood(x, y - 1)))
            g[static_cast<size_t>(y) * W + x] |= Vision::kWoodEdge;
    }
    // The cover the ground gives (9.22), in percent less damage: deep in a wood a little, at its edge more (the
    // trees in front, open ground to shoot over); rocks, logs, crates and rubble best; fences and hay a little.
    groundCover_.assign(g.size(), 0);
    for (size_t i = 0; i < g.size(); ++i)
      groundCover_[i] = (g[i] & Vision::kWoodEdge) ? 35 : (g[i] & Vision::kWood) ? 25 : 0;
    for (const Prop& p : map_.props()) {
      uint8_t c = 0;
      switch (p.kind) {
        case PropKind::Rock:
        case PropKind::SandRock:
        case PropKind::StoneWall:
        case PropKind::DragonsTeeth:
        case PropKind::SandbagPile: c = 35; break;  // 9.28: a dry-stone wall is as good as a rock
        // 9.29: vehicles left in the street, stores, a fallen wall's rubble, a crater's rim.
        case PropKind::Car:
        case PropKind::Van:
        case PropKind::Lorry:
        case PropKind::Bus:
        case PropKind::Tram:
        case PropKind::FuelDrums:
        case PropKind::AmmoCrates:
        case PropKind::SupplyDump:
        case PropKind::FieldKitchen:
        case PropKind::RoadBlock:
        case PropKind::AbandonedGun:
        case PropKind::Woodpile:
        case PropKind::WellHouse:
        case PropKind::Gateway: c = 30; break;
        case PropKind::RubblePile:
        case PropKind::BombCrater: c = 25; break;
        case PropKind::HorseCart:
        case PropKind::Wattle:
        case PropKind::RadioPost: c = 15; break;
        case PropKind::Motorbike:
        case PropKind::Tent:
        case PropKind::AidStation:
        case PropKind::Hedgehog:
        case PropKind::Shrine:
        case PropKind::BurntTree: c = 10; break;
        case PropKind::Logs:
        case PropKind::Crates:
        case PropKind::Barrels:
        case PropKind::OilDrums:
        case PropKind::TimberStack:
        case PropKind::BrickStack:
        case PropKind::Tractor:
        case PropKind::HayWagon:
        case PropKind::Thresher:
        case PropKind::FarmCart:
        case PropKind::Tomb:
        case PropKind::Fountain:
        case PropKind::Statue: c = 30; break;
        case PropKind::Debris:
        case PropKind::Hedge:
        case PropKind::Railing:
        case PropKind::Sacks:
        case PropKind::CoalHeap: c = 25; break;
        case PropKind::Undergrowth:
        case PropKind::Fence:
        case PropKind::WoodFence:
        case PropKind::HayBales:
        case PropKind::Gravestone:
        case PropKind::Trough:
        case PropKind::Kiosk:
        case PropKind::ChickenCoop:
        case PropKind::Outhouse: c = 20; break;
        case PropKind::Haystack:
        case PropKind::Haycock:
        case PropKind::HandCart:
        case PropKind::MarketStall:
        case PropKind::VineRow: c = 15; break;
        case PropKind::PicketFence:
        case PropKind::FieldGate:
        case PropKind::RoseBush:
        case PropKind::GraveCross: c = 10; break;
        case PropKind::Bush:
        case PropKind::Stump:
        case PropKind::DeadTree:
        case PropKind::Scrub: c = 10; break;
        default: break;
      }
      const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
      if (c && map_.inBounds(tx, ty)) {
        uint8_t& v = groundCover_[static_cast<size_t>(ty) * W + tx];
        v = std::max(v, c);
      }
    }
    // 9.29: military vehicles left as scenery shelter men like a wreck does.
    for (const MapVehicle& mv : map_.vehicles) {
      const int tx = mv.x >> LEPTON_SHIFT, ty = mv.y >> LEPTON_SHIFT;
      if (!map_.inBounds(tx, ty)) continue;
      uint8_t& v = groundCover_[static_cast<size_t>(ty) * W + tx];
      v = std::max(v, kWreckCover);
    }
  }
  // Smoke: clouds that have blown away go; the rest lie on their tiles.
  const bool had = vision_.anySmoke();
  smoke_.erase(std::remove_if(smoke_.begin(), smoke_.end(), [&](const SmokeCloud& c) { return c.until <= tick_; }), smoke_.end());
  if (had || !smoke_.empty()) {
    for (uint8_t& v : g) v &= static_cast<uint8_t>(~Vision::kSmoke);
    for (const SmokeCloud& c : smoke_) {
      const int r = std::max(1, c.radius >> LEPTON_SHIFT), cx = c.at.x >> LEPTON_SHIFT, cy = c.at.y >> LEPTON_SHIFT;
      for (int y = std::max(0, cy - r); y <= std::min(H - 1, cy + r); ++y)
        for (int x = std::max(0, cx - r); x <= std::min(W - 1, cx + r); ++x)
          if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r) g[static_cast<size_t>(y) * W + x] |= Vision::kSmoke;
    }
    vision_.setAnySmoke(!smoke_.empty());
  }
}

// The hidden position (a spider hole, 9.18) a unit is, or is inside; UINT32_MAX if none.
uint32_t Simulation::hiddenWorkOf(uint32_t unit) const {
  const CUnit* u = reg_.pool<CUnit>().tryGet(unit);
  if (!u) return UINT32_MAX;
  if (types_.get(u->type).hiddenWork()) return unit;
  if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(unit);
      g && reg_.alive(g->building) && reg_.pool<CUnit>().has(g->building.index) &&
      types_.get(reg_.pool<CUnit>().get(g->building.index).type).hiddenWork())
    return g->building.index;
  return UINT32_MAX;
}

bool Simulation::deployed(uint32_t unit) const {
  const CDeploy* d = reg_.pool<CDeploy>().tryGet(unit);
  return !d || d->state == CDeploy::kDeployed;
}

// Towed guns (9.22): a second after they stop they unhitch and set up; packing up (movement) runs its time down
// here too.
void Simulation::stepDeploy() {
  reg_.each<CDeploy, CUnit, CMover, CPosition>([&](uint32_t ei, CDeploy& d, CUnit& u, CMover& m, CPosition& p) {
    if (u.health <= 0) return;
    const UnitTypeDef& def = types_.get(u.type);
    if (!def.towed()) return;
    auto event = [&](EventType t) {
      SimEvent ev;
      ev.type = t;
      ev.owner = u.owner;
      ev.unitType = u.type;
      ev.at = {p.x, p.y};
      events_.push_back(ev);
    };
    switch (d.state) {
      case CDeploy::kPacking:
        if (d.ticks > 1) {
          --d.ticks;
          return;
        }
        d.state = CDeploy::kLimbered;
        d.ticks = 0;
        d.idle = 0;
        event(EventType::GunPacked);
        return;
      case CDeploy::kDeploying:
        if (d.ticks > 1) {
          --d.ticks;
          return;
        }
        d.state = CDeploy::kDeployed;
        d.ticks = 0;
        event(EventType::GunDeployed);
        return;
      case CDeploy::kLimbered:
        if (m.active || m.request || reg_.pool<CGarrisoned>().has(ei)) {
          d.idle = 0;
          return;
        }
        if (++d.idle < TICKS_PER_SECOND) return;
        d.state = CDeploy::kDeploying;
        d.ticks = static_cast<uint16_t>(def.deployTicks);
        return;
      default:
        return;
    }
  });
}

bool Simulation::concealed(uint32_t unit) const {
  const CUnit* u = reg_.pool<CUnit>().tryGet(unit);
  if (!u) return false;
  // A spider hole and the men in it (9.18): hidden whatever the ground, until they open fire (and a while after).
  if (const uint32_t hole = hiddenWorkOf(unit); hole != UINT32_MAX) {
    const CCondition* c = reg_.pool<CCondition>().tryGet(hole);
    return !(c && c->revealedTick && tick_ - c->revealedTick < kRevealTicks * 2);
  }
  // Men in the woods are no longer hidden from all but scouts (9.22: the user found it hid too much); only tree
  // snipers (9.18), up in the canopy, still are.
  const UnitTypeDef& def = types_.get(u->type);
  if (!def.infantry() || !def.stayHidden) return false;
  if (reg_.pool<CGarrisoned>().has(unit)) return false;  // in a building or a trench: that is seen as itself
  // Opening fire gives a hidden man away for a few seconds (9.15).
  if (const CCondition* c = reg_.pool<CCondition>().tryGet(unit); c && c->revealedTick && tick_ - c->revealedTick < kRevealTicks)
    return false;
  const CPosition& p = reg_.pool<CPosition>().get(unit);
  const uint8_t g = vision_.ground(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT);
  // Tree snipers (9.18) are up in the canopy: hidden at the edge of the woods too.
  return (g & Vision::kWood) != 0;
}

// How close an enemy must come to see a hidden unit for himself (9.18): a spider hole's reveal radius, a few
// paces for a tree sniper.
int32_t Simulation::revealReach(uint32_t unit) const {
  if (const uint32_t hole = hiddenWorkOf(unit); hole != UINT32_MAX)
    return types_.get(reg_.pool<CUnit>().get(hole).type).revealRadius;
  const CUnit* u = reg_.pool<CUnit>().tryGet(unit);
  return u && types_.get(u->type).stayHidden ? 3 * LEPTONS_PER_TILE : 0;
}

bool Simulation::unitVisibleTo(uint8_t player, uint32_t unit) const {
  if (player >= MAX_PLAYERS) return true;
  const CPosition* p = reg_.pool<CPosition>().tryGet(unit);
  if (!p) return false;
  if (const CUnit* u = reg_.pool<CUnit>().tryGet(unit); u && allied(u->owner, player)) return true;  // one's own are never hidden
  // A gun that has just fired indirectly is placed by its flash and its sound: every enemy knows where it is (9.15).
  if (const CCondition* c = reg_.pool<CCondition>().tryGet(unit);
      c && (c->flags & CCondition::kGunFlash) && tick_ - c->revealedTick < kRevealTicks)
    return true;
  const int tx = p->x >> LEPTON_SHIFT, ty = p->y >> LEPTON_SHIFT;
  if (!vision_.visible(player, tx, ty)) return false;
  if (!concealed(unit) || vision_.scouted(player, tx, ty)) return true;
  // Close enough to stumble on it (9.18).
  const int32_t reach = revealReach(unit);
  if (reach <= 0) return false;
  bool found = false;
  auto& units = reg_.pool<CUnit>();
  spatial_.query(p->x, p->y, reach, [&](uint32_t o) {
    if (found || o == unit || !units.has(o)) return;
    const CUnit& v = units.get(o);
    if (v.health <= 0 || v.owner >= MAX_PLAYERS || !allied(v.owner, player) || types_.get(v.type).isStructure()) return;
    const CPosition& q = reg_.pool<CPosition>().get(o);
    found = distance(q.x - p->x, q.y - p->y) <= static_cast<uint32_t>(reach);
  });
  return found;
}

CCondition& Simulation::conditionOf(Entity e) {
  if (CCondition* c = reg_.tryGet<CCondition>(e)) return *c;
  reg_.add<CCondition>(e, CCondition{});
  return reg_.get<CCondition>(e);
}

void Simulation::stepVision() {
  rebuildGround();
  const bool rays = visionRules_.lineOfSight() || vision_.anySmoke();
  if (visionRules_.lineOfSight()) rebuildSight();  // the ground and what stands on it (sight.cpp, 9.25)
  vision_.begin();
  // Allies share what they see (see below).
  // Areas a scenario has revealed stay visible.
  for (const RevealedArea& ra : revealed_) {
    if (ra.area < 0 || ra.area >= static_cast<int32_t>(script_.areas.size())) continue;
    const ScriptArea& a = script_.areas[static_cast<size_t>(ra.area)];
    const int r = std::max(a.x1 - a.x0, a.y1 - a.y0) / 2 + 1;
    for (uint8_t p = 0; p < MAX_PLAYERS; ++p)
      if (ra.player == ANY_PLAYER || p == ra.player) vision_.stamp(p, (a.x0 + a.x1) / 2, (a.y0 + a.y1) / 2, r);
  }
  stampSupportVision();  // recon flights and what they have seen (9.14)
  // Every unit's sight, gathered first; then each side's grid is filled by its
  // own job. A grid is only ever written by the job of its side, and marking
  // tiles is the same in any order, so the result does not depend on how many
  // threads there are.
  visionStamps_.clear();
  int32_t sightNow = visionRules_.sightPercent;
  const int32_t dark = visionRules_.weatherSight() ? weatherSightPercent() : 100;
  if (visionRules_.weatherSight()) sightNow = std::max(10, sightNow * dark / 100);
  reg_.each<CUnit, CPosition>([&](uint32_t ei, CUnit& u, CPosition& p) {
    if (u.owner >= MAX_PLAYERS) return;  // neutral: nobody sees through civilians' eyes
    const UnitTypeDef& def = types_.get(u.type);
    int r = def.sight >> LEPTON_SHIFT;
    if (r <= 0) return;
    if (sightNow != 100) {
      int32_t percent = sightNow;
      // Night-trained men (9.17) keep part of what the dark takes away.
      if (def.nightSight > 0 && dark < 100)
        percent = std::max(10, visionRules_.sightPercent * (dark + (100 - dark) * def.nightSight / 100) / 100);
      r = std::max(1, r * percent / 100);
    }
    vision_.prepare(r);
    VisionStamp st{static_cast<int16_t>(p.x >> LEPTON_SHIFT), static_cast<int16_t>(p.y >> LEPTON_SHIFT),
                   static_cast<int16_t>(r), u.owner, static_cast<uint8_t>(def.scout ? 1 : 0)};
    st.eye = visionRules_.lineOfSight() ? eyeOf(ei) : 0;  // garrisons and high ground see over (9.25)
    if (const CGarrisoned* g = reg_.pool<CGarrisoned>().tryGet(ei); g && reg_.alive(g->building))
      if (const CStructure* bs = reg_.pool<CStructure>().tryGet(g->building.index))
        st.skip = static_cast<int16_t>((std::max(bs->w, bs->h) + 1) / 2);  // from the edge of its roof
    visionStamps_.push_back(st);
  });
  // The same eye on the same tile sees the same: a squad's men standing together are cast once.
  std::sort(visionStamps_.begin(), visionStamps_.end(), [&](const VisionStamp& a, const VisionStamp& b) {
    const uint8_t ta = team_[a.owner], tb = team_[b.owner];
    return std::tie(ta, a.y, a.x, a.r, a.eye, a.scout, a.skip) < std::tie(tb, b.y, b.x, b.r, b.eye, b.scout, b.skip);
  });
  visionStamps_.erase(std::unique(visionStamps_.begin(), visionStamps_.end(),
                                  [&](const VisionStamp& a, const VisionStamp& b) {
                                    return team_[a.owner] == team_[b.owner] && a.x == b.x && a.y == b.y && a.r == b.r &&
                                           a.eye == b.eye && a.scout == b.scout && a.skip == b.skip;
                                  }),
                      visionStamps_.end());
  // Each team's sight is cast once, into the grid of its first player; its other players are given the same
  // (9.25). Each job writes only its own team's lead grid, so the result does not depend on the threads.
  std::array<int, MAX_PLAYERS> lead{};
  for (int p = 0; p < MAX_PLAYERS; ++p) {
    lead[static_cast<size_t>(p)] = p;
    for (int q = 0; q < p; ++q)
      if (team_[q] == team_[p]) {
        lead[static_cast<size_t>(p)] = q;
        break;
      }
  }
  if (!visionStamps_.empty())
    jobs::system().parallelFor(
        MAX_PLAYERS, 1,
        [&](size_t first, size_t last, size_t, int) {
          const bool los = visionRules_.lineOfSight();
          const int32_t* heights = los ? sightHeights_.data() : nullptr;
          for (size_t viewer = first; viewer < last; ++viewer) {
            if (lead[viewer] != static_cast<int>(viewer)) continue;  // shared from its team's lead below
            for (const VisionStamp& s : visionStamps_) {
              if (team_[s.owner] != team_[viewer]) continue;
              const uint8_t bits = static_cast<uint8_t>(Vision::kVisible | Vision::kExplored | (s.scout ? Vision::kScouted : 0));
              // Over the ground and what stands on it, through woods that thin it (half a tile each, 9.25); smoke stops it.
              if (los) vision_.stampSight(static_cast<int>(viewer), s.x, s.y, s.r, bits, heights, s.eye, kTargetLift, 1, s.skip);
              else if (rays) vision_.stampRays(static_cast<int>(viewer), s.x, s.y, s.r, bits, nullptr, 0);
              else vision_.stamp(static_cast<int>(viewer), s.x, s.y, s.r, bits);
            }
          }
        },
        "Sim: vision of one side");
  for (int p = 0; p < MAX_PLAYERS; ++p)
    if (lead[static_cast<size_t>(p)] != p) vision_.shareFrom(p, lead[static_cast<size_t>(p)]);
  vision_.end();
}

bool Simulation::canSee(uint8_t player, int32_t x, int32_t y) const {
  return vision_.visible(player, x >> LEPTON_SHIFT, y >> LEPTON_SHIFT);
}

}  // namespace pioneer
