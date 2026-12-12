#include "pioneer/sim/simulation.hpp"

#include "pioneer/sim/mission_lua.hpp"
#include "pioneer/core/profiler.hpp"

#include <algorithm>
#include <chrono>

namespace pioneer {

Simulation::~Simulation() = default;


Simulation::Simulation(Map& map, const UnitTypeRegistry& types, const WeaponRegistry& weapons, uint64_t seed)
    : map_(map), types_(types), weapons_(weapons), rng_(seed), pathfinder_(map) {
  spatial_.reset(map.widthLeptons(), map.heightLeptons());
  vision_.resize(map.width(), map.height());
  map_.clearBlocks();  // structures re-mark their tiles as they are created
  tileStructure_.assign(static_cast<size_t>(map.width()) * map.height(), UINT32_MAX);
  cover_.assign(static_cast<size_t>(map.width()) * map.height(), 0);
  resetSupport();
}

int32_t Simulation::maxRange(const UnitTypeDef& def) const {
  int32_t r = 0;
  for (int w : def.weapons) {
    r = std::max(r, weapons_.get(w).range);
    if (weapons_.get(w).vsInfantry >= 0) r = std::max(r, weapons_.get(weapons_.get(w).vsInfantry).range);
  }
  return r;
}

void Simulation::rulesChanged() {
  std::vector<uint32_t> units(reg_.pool<CUnit>().entities().begin(), reg_.pool<CUnit>().entities().end());
  for (uint32_t i : units) {
    const Entity e = reg_.handle(i);
    if (!reg_.alive(e)) continue;
    CUnit& u = reg_.get<CUnit>(e);
    if (u.type >= types_.size()) continue;
    const UnitTypeDef& def = types_.get(u.type);
    u.health = std::min(u.health, def.maxHealth);
    const bool armed = !def.weapons.empty();
    if (armed && !reg_.has<CCombat>(e)) reg_.add<CCombat>(e, {});
    else if (!armed && reg_.has<CCombat>(e)) reg_.remove<CCombat>(e);
    if (def.turret && !reg_.has<CTurret>(e)) reg_.add<CTurret>(e, {reg_.get<CFacing>(e).angle, 0});
    else if (!def.turret && reg_.has<CTurret>(e)) reg_.remove<CTurret>(e);
    if (def.towed() && !reg_.has<CDeploy>(e)) reg_.add<CDeploy>(e, {});
    else if (!def.towed() && reg_.has<CDeploy>(e)) reg_.remove<CDeploy>(e);
    if (def.isStructure()) {
      const bool makes = def.role == "barracks" || def.role == "factory" || def.role == "post" || def.role == "warehouse";
      if (makes && !reg_.has<CProducer>(e)) reg_.add<CProducer>(e, {});
      else if (!makes && reg_.has<CProducer>(e)) reg_.remove<CProducer>(e);
    } else if (def.capacity > 0 && !reg_.has<CHarvester>(e)) {
      reg_.add<CHarvester>(e, {});
    } else if (def.capacity == 0 && reg_.has<CHarvester>(e)) {
      reg_.remove<CHarvester>(e);
      if (reg_.get<COrder>(e).type == OrderType::Harvest) reg_.get<COrder>(e).type = OrderType::Idle;
    }
  }
  coverDirty_ = true;
}

static_assert(TICKS_PER_SECOND == 15, "unit_types.cpp converts seconds with the same number");

// Long-range guns hold their ground (9.22): they return fire from where they stand and never go off after
// what shoots them. Not men (mortar teams move with their platoon).
bool Simulation::holdsGround(const UnitTypeDef& def) const {
  if (def.infantry() || def.isStructure() || def.speed <= 0) return false;
  for (int w : def.weapons)
    if (weapons_.get(w).range >= kLongRange) return true;
  return false;
}

// A building turned to any angle (9.28): it covers the tiles whose middles lie inside its turned footprint
// (Map::rotatedFootprint; the town generator lays its lots out with the same, so a row of houses wall to wall
// along a slanting street leaves no tile between them unclaimed). All of them must be free.
Entity Simulation::spawnTurned(uint16_t type, uint8_t player, Vec2i centre, Angle yaw) {
  const UnitTypeDef& def = types_.get(type);
  std::vector<Vec2i> tiles;
  Map::rotatedFootprint(centre, def.footW, def.footH, yaw, tiles);
  if (tiles.empty()) return kNullEntity;
  const bool neutral = def.faction == "neutral";
  for (const Vec2i& t : tiles) {
    if (!map_.inBounds(t.x, t.y) || (map_.block(t.x, t.y) & Map::kOccupied)) return kNullEntity;
    const TileInfo& ti = map_.info(t.x, t.y);
    if ((ti.slope > 30 && !neutral) || ti.waterDepth > -4) return kNullEntity;
  }
  int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
  for (const Vec2i& t : tiles) x0 = std::min(x0, t.x), y0 = std::min(y0, t.y), x1 = std::max(x1, t.x), y1 = std::max(y1, t.y);
  const Entity e = reg_.create();
  reg_.add<CPosition>(e, {centre.x, centre.y});
  reg_.add<CPrevPosition>(e, {centre.x, centre.y});
  reg_.add<CFacing>(e, {yaw, 0});
  reg_.add<CUnit>(e, {type, player, def.maxHealth});
  reg_.add<CMover>(e, {});
  reg_.add<COrder>(e, {});
  reg_.add<CAnim>(e, {});
  CStructure st{x0, y0, x1 - x0 + 1, y1 - y0 + 1, tick_};
  st.yaw = yaw;
  st.turned = 1;
  reg_.add<CStructure>(e, st);
  if (def.role == "barracks" || def.role == "factory" || def.role == "post" || def.role == "warehouse") reg_.add<CProducer>(e, {});
  if (!def.weapons.empty()) reg_.add<CCombat>(e, {});
  if (def.turret) reg_.add<CTurret>(e, {angleOfFacing(4), 0});
  for (const Vec2i& t : tiles) {
    map_.setBlock(t.x, t.y, static_cast<uint8_t>(Map::kOccupied | def.blocks));
    tileStructure_[static_cast<size_t>(t.y) * map_.width() + t.x] = e.index;
  }
  clearRuins(x0, y0, x1 + 1, y1 + 1);  // 9.29: built over, the ruin is cleared away
  if (def.cover || def.coverAround) coverDirty_ = true;
  levelTiles(e.index, tiles);
  SimEvent ev;
  ev.type = EventType::StructurePlaced;
  ev.owner = player;
  ev.unitType = type;
  ev.at = centre;
  events_.push_back(ev);
  return e;
}

Entity Simulation::spawnUnit(uint16_t type, uint8_t player, Vec2i pos, Angle facing) {
  const UnitTypeDef& def = types_.get(type);
  if (def.isStructure() && (facing & kExactYaw) && !def.bridge) return spawnTurned(type, player, pos, static_cast<Angle>(facing & ANGLE_MASK));
  if (def.isStructure()) {
    // Structures go exactly where asked, on the grid, or not at all.
    const Vec2i o = footprintOrigin(type, pos);
    // Villages from the map stand where the map put them: their neighbours'
    // levelled plots may have steepened the ground between them.
    if (!canPlace(type, o, def.faction == "neutral")) return kNullEntity;
    const Entity e = reg_.create();
    const Vec2i c{o.x * 256 + def.footW * 128, o.y * 256 + def.footH * 128};
    const Angle a = angleOfFacing(facingOf(facing));
    reg_.add<CPosition>(e, {c.x, c.y});
    reg_.add<CPrevPosition>(e, {c.x, c.y});
    reg_.add<CFacing>(e, {a, 0});
    reg_.add<CUnit>(e, {type, player, def.maxHealth});
    reg_.add<CMover>(e, {});
    reg_.add<COrder>(e, {});
    reg_.add<CAnim>(e, {});
    reg_.add<CStructure>(e, {o.x, o.y, def.footW, def.footH, tick_});
    if (def.role == "barracks" || def.role == "factory" || def.role == "post" || def.role == "warehouse") reg_.add<CProducer>(e, {});
    if (!def.weapons.empty()) reg_.add<CCombat>(e, {});
    if (def.turret) reg_.add<CTurret>(e, {angleOfFacing(4), 0});
    occupy(e.index, def, o);
    levelPlot(e.index, def, o);
    SimEvent ev;
    ev.type = EventType::StructurePlaced;
    ev.owner = player;
    ev.unitType = type;
    ev.at = c;
    events_.push_back(ev);
    // A logistics office comes with its supply trucks, which set off one after another.
    // (Trucks of its side that have lost their office take up the run first.)
    int spare = 0;
    if (def.freeUnit >= 0) {
      auto& trucks = reg_.pool<CHarvester>();
      for (uint32_t t : trucks.entities())
        if (reg_.pool<CUnit>().get(t).owner == player && !reg_.alive(trucks.get(t).office)) ++spare;
    }
    if (def.freeUnit >= 0)
      for (int i = spare; i < std::max(1, def.convoy); ++i) {
        const Entity t = spawnUnit(static_cast<uint16_t>(def.freeUnit), player, exitOf(e), angleOfFacing(4));
        if (!t.valid() || !reg_.has<CHarvester>(t)) continue;
        CHarvester& h = reg_.get<CHarvester>(t);
        h.office = e;
        h.state = HarvestState::Loading;
        h.timer = static_cast<uint16_t>(std::max(0, 9 - i * 2) * TICKS_PER_SECOND);  // the first is nearly loaded
      }
    return e;
  }
  pos.x = std::clamp(pos.x, def.radius, map_.widthLeptons() - 1 - def.radius);
  pos.y = std::clamp(pos.y, def.radius, map_.heightLeptons() - 1 - def.radius);
  // Never place a unit in water or on a cliff: move it to the nearest ground it can stand on.
  const int tx = pos.x >> LEPTON_SHIFT, ty = pos.y >> LEPTON_SHIFT;
  if (!map_.passable(tx, ty, def.locomotor)) {
    bool found = false;
    for (int r = 1; r <= 8 && !found; ++r)
      for (int dy = -r; dy <= r && !found; ++dy)
        for (int dx = -r; dx <= r && !found; ++dx) {
          if (std::max(std::abs(dx), std::abs(dy)) != r || !map_.passable(tx + dx, ty + dy, def.locomotor)) continue;
          pos = {(tx + dx) * LEPTONS_PER_TILE + (pos.x & 255), (ty + dy) * LEPTONS_PER_TILE + (pos.y & 255)};
          found = true;
        }
    if (!found) return kNullEntity;
  }
  const Entity e = reg_.create();
  const Angle a = angleOfFacing(facingOf(facing));
  reg_.add<CPosition>(e, {pos.x, pos.y});
  reg_.add<CPrevPosition>(e, {pos.x, pos.y});
  reg_.add<CFacing>(e, {a, 0});
  reg_.add<CUnit>(e, {type, player, def.maxHealth});
  reg_.add<CMover>(e, {});
  reg_.add<COrder>(e, {});
  reg_.add<CAnim>(e, {});
  if (!def.weapons.empty()) reg_.add<CCombat>(e, {});
  if (def.turret) reg_.add<CTurret>(e, {a, 0});
  if (def.towed()) reg_.add<CDeploy>(e, {});
  if (holdsGround(def)) reg_.get<CUnit>(e).stance = Stance::HoldGround;
  if (def.capacity > 0) {  // supply trucks go to work at once: to an office of their side that is short of one
    reg_.add<CHarvester>(e, {});
    reg_.get<COrder>(e).type = OrderType::Harvest;
  }
  return e;
}

void Simulation::tick() {
  PNR_PROFILE("Sim tick");
  events_.clear();
  spawnLog_.clear();
  pathfinder_.refresh();

  {
    PNR_PROFILE("Sim: computer players");
    if (ai_.any()) ai_.update(*this);  // the computer players give their orders like anyone else
  }
  {
    PNR_PROFILE("Sim: commands");
    std::vector<Command> cmds;
    cmds.swap(pending_);
    for (const Command& c : cmds) applyCommand(c);
  }

  // Timing is for the profiler only; it never feeds back into the game.
  using Clock = std::chrono::steady_clock;
  auto t = Clock::now();
  auto lap = [&t](float& out) {
    const auto now = Clock::now();
    out = std::chrono::duration<float, std::milli>(now - t).count();
    t = now;
  };
  {
    PNR_PROFILE("Sim: paths");
    processPathQueue();
  }
  lap(stats_.msPaths);
  // The ground's cover is used every tick (damage, units taking cover): built before anything asks, the same in
  // a battle and in its loaded copy (9.22).
  if (groundDirty_ || groundCover_.empty() || groundProps_ != map_.props().size()) rebuildGround();
  stepBattleMarks();  // craters and wrecks as cover (9.22)
  {
    PNR_PROFILE("Sim: orders and formations");
    stepOrders();
    stepFormations();
    stepMounting();  // lorries for long marches (9.26)
    stepGarrisons();
  }
  lap(stats_.msOrders);
  {
    PNR_PROFILE("Sim: economy and scripts");
    stepEconomy();
    stepScript();
    stepMission();
    stepSequences();
    stepSetPieces();
  }
  lap(stats_.msEconomy);
  {
    PNR_PROFILE("Sim: movement");
    stepMovement();
    stepTrains();  // 9.29: after movement has noted where everything was (drawn sliding between ticks)
    stepDeploy();
  }
  lap(stats_.msMove);
  {
    PNR_PROFILE("Sim: spatial hash");
    rebuildSpatial();
  }
  lap(stats_.msSpatial);
  {
    PNR_PROFILE("Sim: separation");
    stepSeparation();
  }
  lap(stats_.msSeparation);
  if (tick_ % 4 == 0) {
    PNR_PROFILE("Sim: vision");
    stepVision();
  }
  lap(stats_.msVision);
  {
    PNR_PROFILE("Sim: targeting");
    stepTargeting();
    stepScouts();
  }
  lap(stats_.msTargeting);
  {
    PNR_PROFILE("Sim: support");
    stepSupport();  // call-ins: what they drop flies with the other projectiles this tick
  }
  {
    PNR_PROFILE("Sim: weapons");
    stepWeapons();
  }
  lap(stats_.msWeapons);
  {
    PNR_PROFILE("Sim: projectiles");
    stepProjectiles();
  }
  lap(stats_.msProjectiles);
  {
    PNR_PROFILE("Sim: condition and mines");
    stepAbilities();
    stepCondition();
    stepCover();
    stepMines();
    stepCapture();  // 9.29: abandoned vehicles taken by the men who walk up
  }
  {
    PNR_PROFILE("Sim: groups and the dead");
    stepGroups();
    removeDead();
  }
  stats_.projectiles = static_cast<uint32_t>(reg_.pool<CProjectile>().size());
  PNR_COUNTER("Units", reg_.pool<CUnit>().size());
  if (lua_) lua_->deliver(events_);
  if (ai_.any()) ai_.noteLosses(*this);  // the computer players count what the enemy lost on each front
  ++tick_;
  if (recording_ && tick_ % TICKS_PER_SECOND == 0) hashLog_.push_back({tick_, 0, stateHash()});
}

void Simulation::setOrderIdle(Entity e) {
  if (auto* o = reg_.tryGet<COrder>(e)) *o = COrder{};
  if (auto* m = reg_.tryGet<CMover>(e)) {
    m->active = false;
    m->request = 0;
    m->path.clear();
  }
  if (auto* c = reg_.tryGet<CCombat>(e)) c->target = kNullEntity;
}

// Retreat (9.15): each side's men in the order fall back together to the
// nearest construction yard of theirs (else the nearest building; else they
// stay), on a forced march.
void Simulation::retreat(const std::vector<Entity>& units) {
  std::map<uint8_t, std::vector<Entity>> bySide;
  for (Entity e : units)
    if (reg_.alive(e) && reg_.has<CUnit>(e) && reg_.has<COrder>(e) && types_.get(reg_.get<CUnit>(e).type).speed > 0 &&
        !reg_.has<CGarrisoned>(e))
      bySide[reg_.get<CUnit>(e).owner].push_back(e);
  for (auto& [side, men] : bySide) {
    int64_t cx = 0, cy = 0;
    for (Entity e : men) {
      const CPosition& p = reg_.get<CPosition>(e);
      cx += p.x;
      cy += p.y;
    }
    const Vec2i centre{static_cast<int32_t>(cx / static_cast<int64_t>(men.size())), static_cast<int32_t>(cy / static_cast<int64_t>(men.size()))};
    Vec2i home{-1, -1};
    uint32_t best = UINT32_MAX;
    bool bestYard = false;
    for (uint32_t s : reg_.pool<CStructure>().entities()) {
      const CUnit& u = reg_.pool<CUnit>().get(s);
      if (u.owner != side) continue;
      const UnitTypeDef& d = types_.get(u.type);
      if (d.category == UnitCategory::Fortification) continue;
      const bool yard = d.role == "yard";
      const CPosition& p = reg_.pool<CPosition>().get(s);
      const uint32_t dist = distance(p.x - centre.x, p.y - centre.y);
      if ((yard && !bestYard) || (yard == bestYard && dist < best)) {
        best = dist;
        bestYard = yard;
        // Stop short of it, on the side we come from.
        const int32_t back = static_cast<int32_t>(std::min<uint32_t>(dist, (d.footW + 3) * LEPTONS_PER_TILE));
        home = {p.x + static_cast<int32_t>(static_cast<int64_t>(centre.x - p.x) * back / std::max<uint32_t>(1, dist)),
                p.y + static_cast<int32_t>(static_cast<int64_t>(centre.y - p.y) * back / std::max<uint32_t>(1, dist))};
      }
    }
    if (home.x < 0) continue;
    Command c;
    c.type = CommandType::Move;
    c.player = side;
    c.units = men;
    c.target = home;
    c.forced = true;
    orderMove(men, home, OrderType::Move, c);
  }
}

void Simulation::applyCommand(const Command& cmd) {
  // What humans do, for tutorials waiting on an order (replays count the same).
  if (cmd.player < MAX_PLAYERS && !ai_.player(cmd.player).enabled && !scriptCommand_ && static_cast<size_t>(cmd.type) < 32)
    ++ordersGiven_[cmd.player][static_cast<size_t>(cmd.type)];
  // Set pieces: units a script holds back are left out of their side's orders
  // (locked from the player, or kept from the computer); a side confined to a
  // play area sends nobody out of it.
  const bool unitOrder = cmd.type == CommandType::Move || cmd.type == CommandType::AttackMove ||
                         cmd.type == CommandType::Attack || cmd.type == CommandType::Stop ||
                         cmd.type == CommandType::SetStance || cmd.type == CommandType::Deploy ||
                         cmd.type == CommandType::Harvest || cmd.type == CommandType::Repair ||
                         cmd.type == CommandType::BindGroup || cmd.type == CommandType::UnbindGroup ||
                         cmd.type == CommandType::Occupy || cmd.type == CommandType::Unload ||
                         cmd.type == CommandType::Sell;
  const bool human = cmd.player < MAX_PLAYERS && !ai_.player(cmd.player).enabled && !scriptCommand_;
  const bool confine = human && playAreaLimited(cmd.player) &&
                       (cmd.type == CommandType::Move || cmd.type == CommandType::AttackMove);
  if (!scriptCommand_ && unitOrder && !reg_.pool<CScripted>().entities().empty()) {
    bool any = false;
    for (Entity e : cmd.units) any = any || !commandable(cmd, e);
    if (any) {
      Command c = cmd;
      std::erase_if(c.units, [&](Entity e) { return !commandable(cmd, e); });
      if (c.units.empty()) return;
      if (confine) c.target = clampToPlayArea(cmd.player, c.target);
      applyCommand(c);
      return;
    }
  }
  if (confine) {
    const Vec2i t = clampToPlayArea(cmd.player, cmd.target);
    if (!(t == cmd.target)) {
      Command c = cmd;
      c.target = t;
      applyCommand(c);
      return;
    }
  }
  // Men inside a building come out to go anywhere; men in a trench stay
  // dug in until told to evacuate.
  std::vector<Entity> movers;
  const std::vector<Entity>* units = &cmd.units;
  if (cmd.type == CommandType::Move || cmd.type == CommandType::AttackMove || cmd.type == CommandType::Repair) {
    for (Entity e : cmd.units) {
      if (inTrench(e)) continue;
      if (reg_.alive(e) && reg_.has<CGarrisoned>(e)) leaveBuilding(e);
      if (reg_.alive(e) && reg_.has<CGarrisoned>(e)) continue;  // afloat in a transport (9.18): nowhere to get out
      movers.push_back(e);
    }
    if (movers.size() != cmd.units.size()) units = &movers;
  }
  if (units != &cmd.units) {
    Command c = cmd;
    c.units = movers;
    if (c.units.empty()) return;
    applyCommandBody(c);
    return;
  }
  applyCommandBody(cmd);
}

void Simulation::applyCommandBody(const Command& cmd) {
  switch (cmd.type) {
    case CommandType::Move:
      orderMove(cmd.units, cmd.target, OrderType::Move, cmd);
      break;
    case CommandType::AttackMove:
      orderMove(cmd.units, cmd.target, OrderType::AttackMove, cmd);
      break;
    case CommandType::Attack: {
      if (!reg_.alive(cmd.targetUnit) || !reg_.has<CUnit>(cmd.targetUnit)) break;
      for (Entity e : cmd.units) {
        if (!reg_.alive(e) || !reg_.has<CCombat>(e) || e == cmd.targetUnit) continue;
        COrder& o = reg_.get<COrder>(e);
        o = COrder{};
        o.type = OrderType::Attack;
        o.target = cmd.targetUnit;
        reg_.get<CCombat>(e).target = cmd.targetUnit;
        const CPosition& tp = reg_.get<CPosition>(cmd.targetUnit);
        o.chasedAt = {tp.x, tp.y};
        requestPath(e, o.chasedAt);
      }
      break;
    }
    case CommandType::Stop:
      for (Entity e : cmd.units)
        if (reg_.alive(e)) setOrderIdle(e);
      break;
    case CommandType::AttackGround: {
      const Vec2i at{std::clamp(cmd.target.x, 0, map_.widthLeptons() - 1), std::clamp(cmd.target.y, 0, map_.heightLeptons() - 1)};
      for (Entity e : cmd.units) {
        if (!reg_.alive(e) || !reg_.has<CCombat>(e) || !reg_.has<COrder>(e)) continue;
        if (types_.get(reg_.get<CUnit>(e).type).weapons.empty()) continue;
        setOrderIdle(e);
        COrder& o = reg_.get<COrder>(e);
        o.type = OrderType::AttackGround;
        o.goal = at;
        reg_.get<CCombat>(e).target = kNullEntity;
      }
      break;
    }
    case CommandType::Retreat:
      retreat(cmd.units);
      break;
    case CommandType::UseAbility:
      useAbility(cmd);
      break;
    case CommandType::CallReinforcements:
      if (canCallReinforcements(cmd.player, cmd.amount)) callReinforcements(cmd.amount, false);
      break;
    case CommandType::DeployCore:
      deployCore(cmd);
      break;
    case CommandType::SkipSequence:
      // A person at the keyboard skips the cinematic scenes that allow it (9.23).
      if (cmd.player < MAX_PLAYERS && !ai_.player(cmd.player).enabled)
        for (size_t i = 0; i < sequenceRuns_.size(); ++i) {
          const SequenceRun& r = sequenceRuns_[i];
          if (!r.cinematic || r.seq < 0 || r.seq >= static_cast<int32_t>(script_.sequences.size()) ||
              !script_.sequences[static_cast<size_t>(r.seq)].skippable)
            continue;
          stopSequence(r.seq, true);
          i = static_cast<size_t>(-1);  // the list changed: from the top
        }
      break;
    case CommandType::Spawn: {
      if (cmd.unitType >= types_.size()) break;
      const int32_t spacing = std::max(128, types_.get(cmd.unitType).radius * 2);
      int32_t side = 1;
      while (side * side < cmd.count) ++side;
      for (int32_t i = 0; i < cmd.count; ++i) {
        const int32_t gx = i % side, gy = i / side;
        const Vec2i p{cmd.target.x + (gx * 2 - (side - 1)) * spacing / 2,
                      cmd.target.y + (gy * 2 - (side - 1)) * spacing / 2};
        spawnUnit(cmd.unitType, cmd.player, p, cmd.facing);
      }
      break;
    }
    case CommandType::Remove:
      for (Entity e : cmd.units)
        if (reg_.alive(e) && reg_.has<CUnit>(e)) destroyEntity(e.index);
      break;
    case CommandType::SpawnList:
      for (size_t i = 0; i < cmd.spawns.size(); ++i) {
        const SpawnSpec& s = cmd.spawns[i];
        if (s.type >= types_.size()) continue;
        const Entity e = spawnUnit(s.type, s.owner, s.pos, s.facing);
        if (!e.valid()) continue;
        if (s.health > 0) reg_.get<CUnit>(e).health = std::min(s.health, types_.get(s.type).maxHealth);
        spawnLog_.push_back({cmd.tag, cmd.indexBase + static_cast<uint32_t>(i), e});
      }
      break;
    case CommandType::Edit:
      for (const UnitEdit& ed : cmd.edits) applyEdit(ed);
      break;
    case CommandType::Kill:
      for (Entity e : cmd.units) {
        if (!reg_.alive(e) || !reg_.has<CUnit>(e)) continue;
        // 9.29: with an amount of 1..99, knocked down to that percent of its health instead (the `batter` cheat).
        if (cmd.amount > 0 && cmd.amount < 100) {
          const CUnit& u = reg_.get<CUnit>(e);
          const int64_t target = static_cast<int64_t>(types_.get(u.type).maxHealth) * cmd.amount / 100;
          if (u.health > target) damage(e.index, static_cast<int32_t>(std::min<int64_t>((u.health - target) * 100, INT32_MAX / 2)));
          continue;
        }
        damage(e.index, INT32_MAX / 2);
      }
      break;
    case CommandType::Strike: {
      if (cmd.weapon >= weapons_.size()) break;
      const int32_t r = std::max<int32_t>(cmd.radius, 0);
      for (int i = 0; i < cmd.count; ++i) {
        Vec2i at = cmd.target;
        if (r > 0) {  // spread evenly over the disc, not bunched at the centre
          do {
            at = {cmd.target.x + rng_.range(-r, r), cmd.target.y + rng_.range(-r, r)};
          } while (distance(at.x - cmd.target.x, at.y - cmd.target.y) > static_cast<uint32_t>(r));
        }
        at.x = std::clamp(at.x, 0, map_.widthLeptons() - 1);
        at.y = std::clamp(at.y, 0, map_.heightLeptons() - 1);
        const Entity pe = reg_.create();
        CProjectile pr;
        pr.from = pr.to = at;  // falls from the sky: no direction, no rear-armour bonus
        pr.x = at.x;
        pr.y = at.y;
        pr.total = 1;
        pr.weapon = cmd.weapon;
        pr.owner = NEUTRAL_OWNER;
        pr.delay = static_cast<uint16_t>(rng_.below(static_cast<uint32_t>(cmd.count) * 3 + 1));
        reg_.add<CProjectile>(pe, pr);
      }
      break;
    }
    case CommandType::SetStance:
      for (Entity e : cmd.units)
        if (reg_.alive(e) && reg_.has<CUnit>(e)) reg_.get<CUnit>(e).stance = cmd.stance;
      break;
    case CommandType::Produce:
    case CommandType::PlaceBuilding:
    case CommandType::PlaceWalls:
    case CommandType::Sell:
    case CommandType::Deploy:
    case CommandType::Harvest:
    case CommandType::SetRally:
    case CommandType::SetCredits:
    case CommandType::Repair:
      applyEconomyCommand(cmd);
      break;
    case CommandType::BindGroup:
      if (cmd.player < MAX_PLAYERS) bindUnits(cmd.units, cmd.player);
      break;
    case CommandType::UnbindGroup: {
      std::vector<Entity> groups;
      for (Entity e : cmd.units)
        if (const CGroupMember* m = reg_.tryGet<CGroupMember>(e))
          if (std::find(groups.begin(), groups.end(), m->group) == groups.end()) groups.push_back(m->group);
      for (Entity g : groups) disband(g);
      break;
    }
    case CommandType::Occupy:
      applyOccupy(cmd);
      break;
    case CommandType::Unload:
      applyUnload(cmd);
      break;
    case CommandType::SetController:
      if (cmd.player < MAX_PLAYERS)
        // `radius` 1..8: the personality + 1 (9.20); 0 leaves it (random until it is chosen).
        ai_.setPlayer(cmd.player, cmd.amount >= 0, static_cast<AiDifficulty>(std::clamp(cmd.amount, 0, 2)),
                      cmd.radius >= 1 && cmd.radius <= static_cast<int32_t>(AiPersonality::Count) ? static_cast<uint8_t>(cmd.radius - 1)
                                                                                                    : kAiRandomPersonality);
      break;
    case CommandType::SetTeam:
      if (cmd.player < MAX_PLAYERS) team_[cmd.player] = static_cast<uint8_t>(cmd.count);
      break;
    case CommandType::SetMounted:
      orderMounted(cmd.units, cmd.player, std::clamp(cmd.amount, 0, 2));
      break;
    case CommandType::SetVisionRules:
      // (Until 9.17 this mask left out kWeatherSight, so the skirmish option "night and weather" never took effect.)
      visionRules_.flags = static_cast<uint16_t>(cmd.count & (VisionRules::kLineOfSight | VisionRules::kWeatherSight | VisionRules::kOpenSight));
      visionRules_.sightPercent = static_cast<uint16_t>(std::clamp(cmd.amount <= 0 ? 100 : cmd.amount, 10, 200));
      groundDirty_ = true;
      break;
    case CommandType::CallSupport:
      callSupport(cmd);
      break;
    case CommandType::SetEnvironment:
      if (cmd.amount >= 0 || cmd.radius >= 0)
        setTimeOfDay(cmd.amount >= 0 ? cmd.amount : static_cast<int32_t>(hourAt(tick_) * 3600.0), cmd.radius >= 0 ? cmd.radius : env_.rate);
      if (cmd.count > 0) setWeather(static_cast<uint8_t>(cmd.count - 1), cmd.unitType);
      break;
    case CommandType::Smoke:
      if (smoke_.size() < 256 && cmd.radius > 0 && cmd.amount > 0)
        smoke_.push_back({cmd.target, std::min(cmd.radius, 24 * LEPTONS_PER_TILE),
                          tick_ + static_cast<uint32_t>(std::min(cmd.amount, 3600)) * TICKS_PER_SECOND});
      break;
    case CommandType::SetAbandoned:
      for (Entity e : cmd.units) setAbandoned(e, cmd.amount != 0, static_cast<uint8_t>(std::min<int>(cmd.count, MAX_PLAYERS - 1)));
      break;
    case CommandType::TagUnits: {
      const int32_t name = cmd.text.empty() ? -1 : nameIndex(cmd.text == "-" ? std::string() : cmd.text);
      std::vector<Entity> who = cmd.units;
      if (who.empty() && cmd.tag)
        for (const SpawnRecord& r : spawnLog_)
          if (r.tag == cmd.tag && r.index == cmd.indexBase) who.push_back(r.entity);
      for (Entity e : who) {
        if (!reg_.alive(e) || !reg_.has<CUnit>(e)) continue;
        if (name >= 0) setUnitName(e, name);
        setScriptFlags(e, static_cast<uint8_t>(cmd.count), static_cast<uint8_t>(cmd.amount));
        // 9.29: `unitType` 1 + a colour wash for a building (0: leave it).
        if (cmd.unitType > 0)
          if (CStructure* st = reg_.pool<CStructure>().tryGet(e.index)) st->colour = static_cast<uint8_t>(std::min<int>(cmd.unitType - 1, 255));
        if (cmd.radius > 0) reg_.get<CUnit>(e).stance = static_cast<Stance>(std::min<int32_t>(cmd.radius - 1, static_cast<int32_t>(Stance::Count) - 1));
      }
      break;
    }
  }
}

void Simulation::applyEdit(const UnitEdit& ed) {
  if (!reg_.alive(ed.unit) || !reg_.has<CUnit>(ed.unit)) return;
  CUnit& u = reg_.get<CUnit>(ed.unit);
  const UnitTypeDef& def = types_.get(u.type);
  if (ed.move && def.speed > 0) {
    const Vec2i p{std::clamp(ed.pos.x, def.radius, map_.widthLeptons() - 1 - def.radius),
                  std::clamp(ed.pos.y, def.radius, map_.heightLeptons() - 1 - def.radius)};
    if (map_.passable(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT, def.locomotor)) {
      reg_.get<CPosition>(ed.unit) = {p.x, p.y};
      reg_.get<CPrevPosition>(ed.unit) = {p.x, p.y};  // a jump, not a slide
      setOrderIdle(ed.unit);
    }
  }
  if (ed.facing >= 0) {
    const Angle a = angleOfFacing(facingOf(static_cast<Angle>(ed.facing)));
    reg_.get<CFacing>(ed.unit).angle = a;
    if (CTurret* t = reg_.tryGet<CTurret>(ed.unit)) t->angle = a;
  }
  if (ed.owner >= 0 && (ed.owner < MAX_PLAYERS || ed.owner == NEUTRAL_OWNER) && ed.owner != u.owner) {
    u.owner = static_cast<uint8_t>(ed.owner);
    setOrderIdle(ed.unit);  // a defector forgets its old orders and targets
    if (CCombat* c = reg_.tryGet<CCombat>(ed.unit)) c->target = kNullEntity;
  }
  if (ed.health >= 0) u.health = std::clamp(ed.health, 1, def.maxHealth);
}

uint64_t Simulation::stateHash() {
  uint64_t h = 1469598103934665603ULL;  // FNV-1a
  auto mix = [&h](uint64_t v) {
    for (int i = 0; i < 8; ++i) {
      h ^= (v >> (i * 8)) & 0xff;
      h *= 1099511628211ULL;
    }
  };
  mix(tick_);
  mix(rng_.state());
  for (uint8_t t : team_) mix(t);
  reg_.each<CUnit, CPosition, CFacing>([&](uint32_t e, CUnit& u, CPosition& p, CFacing& f) {
    mix(e);
    mix(u.type | (uint64_t{u.owner} << 16) | (uint64_t(uint32_t(u.health)) << 32) | (uint64_t(u.stance) << 24));
    mix(uint64_t(uint32_t(p.x)) | (uint64_t(uint32_t(p.y)) << 32));
    mix(f.angle);
    if (const CTurret* t = reg_.pool<CTurret>().tryGet(e)) mix(t->angle);
  });
  reg_.each<CProjectile>([&](uint32_t e, CProjectile& pr) {
    mix(e);
    mix(uint64_t(uint32_t(pr.x)) | (uint64_t(uint32_t(pr.y)) << 32));
  });
  reg_.each<CScripted>([&](uint32_t e, CScripted& s) { mix(e ^ (uint64_t{s.name} << 32) ^ (uint64_t{s.flags} << 48)); });
  for (const Ruin& r : ruins_) mix(r.type | (uint64_t(uint32_t(r.tx)) << 16) | (uint64_t(uint32_t(r.ty)) << 40));
  for (const Train& t : trains_) mix(uint64_t(uint32_t(t.at)) | (uint64_t(uint32_t(t.speed)) << 32) ^ (uint64_t{t.state} << 56));
  reg_.each<CCondition>([&](uint32_t e, CCondition& c) {
    mix(e);
    mix(c.suppression | (uint64_t{c.morale} << 16) | (uint64_t(c.posture) << 32) | (uint64_t{c.flags} << 40) | (uint64_t{c.experience} << 48));
    mix(c.revealedTick);
  });
  reg_.each<CAbilities>([&](uint32_t e, CAbilities& a) {
    mix(e);
    for (size_t i = 0; i < a.cooldown.size(); ++i) mix(a.cooldown[i] | (uint64_t{a.used[i]} << 16));
    mix(a.activeUntil | (uint64_t{a.active} << 32) | (uint64_t{a.pending} << 40) | (uint64_t{a.shotsLeft} << 48));
  });
  // Call-ins (9.14).
  for (const Strike& s : strikes_) mix(s.id ^ (uint64_t{s.startTick} << 20) ^ (uint64_t{s.alive} << 52) ^ (uint64_t{s.delivered} << 60));
  for (const SupplyCrate& c : crates_) mix(uint64_t(uint32_t(c.at.x)) ^ (uint64_t(uint32_t(c.at.y)) << 24) ^ (uint64_t{c.landTick} << 40));
  for (const GoalState& g : goalState_) mix(g.state | (uint64_t{g.held} << 8));
  for (const WaveRun& wr : waveRuns_) mix(uint64_t(uint32_t(wr.wave)) ^ (uint64_t{wr.nextTick} << 20) ^ (uint64_t(uint32_t(wr.left)) << 52));
  if (visionRules_.flags || visionRules_.sightPercent != 100) mix(visionRules_.flags | (uint64_t{visionRules_.sightPercent} << 16));
  for (const SmokeCloud& c : smoke_) mix(uint64_t(uint32_t(c.at.x)) ^ (uint64_t(uint32_t(c.at.y)) << 20) ^ (uint64_t{c.until} << 40));
  for (const MissionCountdown& d : countdowns_) mix(d.endTick ^ (uint64_t{d.done} << 40));
  for (const auto& [k, v] : counters_) mix(static_cast<uint32_t>(v) ^ (k.size() << 20));
  return h;
}

}  // namespace pioneer
