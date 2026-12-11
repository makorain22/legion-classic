// Pioneer Engine - set pieces (9.24): civilians, prisoners, reinforcement
// call-ins, veterancy and the core force.
//
// Civilians are neutral (no side owns them), flagged kScriptCivilian: nobody
// aims at them and no condition counts them as anyone's force, but a shell
// that lands among them kills them all the same (the counter
// "civilians_killed"). They walk about their area; when shooting starts near
// them they run for the nearest house and vanish into it ("civilians_hidden"),
// coming out again after a quiet minute if their zone says so. Refugees walk
// their path and leave the map at its end ("civilians_evacuated").
//
// Prisoners are men who surrendered: they keep their side but fight no more.
// The nearest enemy at the moment they gave up is their captor; they follow
// the captor's nearest man about, into the prison camp if the mission has one
// ("prisoners_in_camp"), and are freed when their own side comes close with no
// guard about ("prisoners_freed").
#include <algorithm>
#include <cstdlib>

#include "pioneer/core/log.hpp"
#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
constexpr uint32_t kDangerTicks = 10 * TICKS_PER_SECOND;  // shooting is remembered this long
constexpr int32_t kDangerReach = 9 * LEPTONS_PER_TILE;   // and frightens civilians this far away
constexpr uint8_t kCivilianBits = kScriptCivilian | kScriptUntargetable | kScriptNoAi | kScriptLocked;
// Experience for a rank (9.24): green, regular, veteran, elite.
constexpr uint16_t kRankAt[4] = {0, 100, 300, 700};
}  // namespace

bool Simulation::bystander(uint32_t e) const {
  if (const CScripted* sc = reg_.pool<CScripted>().tryGet(e); sc && (sc->flags & kScriptCivilian)) return true;
  if (const CCondition* c = reg_.pool<CCondition>().tryGet(e); c && (c->flags & CCondition::kSurrendered)) return true;
  return false;
}

void Simulation::noteDanger(Vec2i at) {
  if (!civiliansAlive_) return;
  for (Danger& d : danger_)
    if (distance(d.at.x - at.x, d.at.y - at.y) < 3u * LEPTONS_PER_TILE) {
      d.tick = tick_;
      return;
    }
  if (danger_.size() >= 64) danger_.erase(danger_.begin());
  danger_.push_back({at, tick_});
}

int Simulation::rank(uint32_t e) const {
  if (!script_.veterancy) return 0;
  const CCondition* c = reg_.pool<CCondition>().tryGet(e);
  if (!c) return 0;
  int r = 0;
  while (r < 3 && c->experience >= kRankAt[r + 1]) ++r;
  return r;
}

void Simulation::addExperience(uint32_t e, int32_t points) {
  if (points <= 0 || !reg_.pool<CUnit>().has(e)) return;
  CCondition& c = reg_.pool<CCondition>().has(e) ? reg_.pool<CCondition>().get(e) : reg_.add<CCondition>(reg_.handle(e));
  c.experience = static_cast<uint16_t>(std::min<int32_t>(60000, c.experience + points));
}

int32_t Simulation::rankFirePercent(uint32_t e) const {
  static const int32_t k[4] = {100, 92, 85, 78};
  return k[rank(e)];
}
int32_t Simulation::rankShelterPercent(uint32_t e) const {
  static const int32_t k[4] = {100, 95, 90, 85};
  return k[rank(e)];
}

int32_t Simulation::prisonersHeld(uint8_t captor, int32_t area) const {
  const ScriptArea* a = area >= 0 && area < static_cast<int32_t>(script_.areas.size()) ? &script_.areas[static_cast<size_t>(area)] : nullptr;
  int32_t n = 0;
  auto& pool = reg_.pool<CCondition>();
  for (size_t i = 0; i < pool.size(); ++i) {
    const uint32_t e = pool.entities()[i];
    const CCondition& c = pool.data()[i];
    if (!(c.flags & CCondition::kSurrendered) || (c.spare & 0xFF) != static_cast<uint32_t>(captor) + 1) continue;
    const CUnit* u = reg_.pool<CUnit>().tryGet(e);
    if (!u || u->health <= 0) continue;
    if (a) {
      const CPosition& p = reg_.pool<CPosition>().get(e);
      if (!a->contains(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT)) continue;
    }
    ++n;
  }
  return n;
}

int32_t Simulation::namedLostPercent(const std::string& name) const {
  int32_t alive = 0;
  for (Entity e : named(name))
    if (reg_.alive(e) && reg_.has<CUnit>(e) && reg_.get<CUnit>(e).health > 0) ++alive;
  auto it = namePeaks_.find(name);
  const int32_t peak = std::max(alive, it == namePeaks_.end() ? 0 : it->second);
  return peak <= 0 ? 0 : (peak - alive) * 100 / peak;
}

void Simulation::spawnCivilians() {
  civiliansSpawned_ = true;
  const int civ = types_.find("neutral_civilian"), civ2 = types_.find("neutral_civilian_woman");
  if (civ < 0) {
    PNR_WARN("Civilians: the rules have no neutral_civilian");
    return;
  }
  for (size_t z = 0; z < script_.civilians.size() && z < 250; ++z) {
    const CivilianZone& cz = script_.civilians[z];
    Vec2i from{-1, -1};
    const ScriptArea* a = nullptr;
    if (cz.area >= 0 && cz.area < static_cast<int32_t>(script_.areas.size())) a = &script_.areas[static_cast<size_t>(cz.area)];
    if (cz.kind == CivilianZone::Refugees && cz.path >= 0 && cz.path < static_cast<int32_t>(script_.paths.size()) &&
        !script_.paths[static_cast<size_t>(cz.path)].points.empty()) {
      const Vec2i p0 = script_.paths[static_cast<size_t>(cz.path)].points.front();
      from = {p0.x * LEPTONS_PER_TILE + 128, p0.y * LEPTONS_PER_TILE + 128};
    }
    if (!a && from.x < 0) continue;
    std::vector<Entity> column;
    for (int32_t i = 0; i < std::clamp(cz.count, 0, 200); ++i) {
      Vec2i at;
      if (from.x >= 0) {
        // A column: two abreast, back along the road.
        at = {from.x - (i / 2) * 150, from.y + (i % 2) * 140};
      } else {
        const int32_t w = a->x1 - a->x0 + 1, h = a->y1 - a->y0 + 1;
        at = {(a->x0 + static_cast<int32_t>(rng_.next() % static_cast<uint32_t>(w))) * LEPTONS_PER_TILE + 128,
              (a->y0 + static_cast<int32_t>(rng_.next() % static_cast<uint32_t>(h))) * LEPTONS_PER_TILE + 128};
      }
      at.x = std::clamp(at.x, 0, map_.widthLeptons() - 1);
      at.y = std::clamp(at.y, 0, map_.heightLeptons() - 1);
      if (!map_.passable(at.x >> LEPTON_SHIFT, at.y >> LEPTON_SHIFT, Locomotor::Foot)) continue;
      const int type = civ2 >= 0 && (rng_.next() % 5) < 2 ? civ2 : civ;
      const Entity e = spawnUnit(static_cast<uint16_t>(type), NEUTRAL_OWNER, at, static_cast<Angle>(rng_.next() % 4096));
      if (!e.valid()) continue;
      setScriptFlags(e, kCivilianBits, kCivilianBits);
      setUnitName(e, nameIndex("civilians"));
      reg_.get<CScripted>(e).pad = static_cast<uint8_t>(z + 1);  // its zone
      reg_.get<CUnit>(e).stance = Stance::HoldFire;
      column.push_back(e);
    }
    if (cz.kind == CivilianZone::Refugees && from.x >= 0 && !column.empty()) {
      scriptCommand_ = true;
      followPath(column, cz.path, false);
      scriptCommand_ = false;
    }
  }
  civiliansAlive_ = true;
  PNR_INFO("Civilians: %zu in %zu zones", named("civilians").size(), script_.civilians.size());
}

void Simulation::stepSetPieces() {
  if (!civiliansSpawned_ && !script_.civilians.empty()) spawnCivilians();
  std::erase_if(danger_, [&](const Danger& d) { return tick_ - d.tick > kDangerTicks; });
  if (tick_ % TICKS_PER_SECOND != 7) return;
  // The most each named group has had (for "group lost").
  if (!names_.empty()) {
    std::map<uint16_t, int32_t> now;
    auto& pool = reg_.pool<CScripted>();
    for (size_t i = 0; i < pool.size(); ++i) {
      if (!pool.data()[i].name) continue;
      const CUnit* u = reg_.pool<CUnit>().tryGet(pool.entities()[i]);
      if (u && u->health > 0) ++now[pool.data()[i].name];
    }
    for (const auto& [n, c] : now)
      if (n < names_.size()) {
        int32_t& peak = namePeaks_[names_[n]];
        peak = std::max(peak, c);
      }
  }
  // --- Civilians ---
  if (civiliansAlive_) {
    std::vector<uint32_t> civilians;
    auto& pool = reg_.pool<CScripted>();
    for (size_t i = 0; i < pool.size(); ++i) {
      const uint32_t e = pool.entities()[i];
      if ((pool.data()[i].flags & kScriptCivilian) && reg_.pool<CUnit>().has(e) && reg_.pool<CUnit>().get(e).health > 0) civilians.push_back(e);
    }
    civiliansAlive_ = !civilians.empty() || !hiddenCivilians_.empty();
    for (uint32_t e : civilians) {
      const CPosition p = reg_.pool<CPosition>().get(e);
      const Entity h = reg_.handle(e);
      const uint8_t zone = reg_.pool<CScripted>().get(e).pad;
      const CivilianZone* cz = zone >= 1 && zone <= script_.civilians.size() ? &script_.civilians[zone - 1u] : nullptr;
      const COrder& o = reg_.get<COrder>(h);
      // Refugees at the end of their road leave the map.
      if (cz && cz->kind == CivilianZone::Refugees) {
        bool onRoute = false;
        for (const Route& rt : routes_) onRoute = onRoute || std::find(rt.units.begin(), rt.units.end(), h) != rt.units.end();
        if (!onRoute && o.type == OrderType::Idle) {
          ++counters_["civilians_evacuated"];
          destroyEntity(e);
          continue;
        }
      }
      // Shooting nearby: run for the nearest house (else away from it).
      const Danger* near = nullptr;
      for (const Danger& d : danger_)
        if (distance(d.at.x - p.x, d.at.y - p.y) < static_cast<uint32_t>(kDangerReach)) near = &d;
      if (near) {
        uint32_t best = UINT32_MAX;
        Entity house;
        for (uint32_t s : reg_.pool<CStructure>().entities()) {
          const UnitTypeDef& d = types_.get(reg_.pool<CUnit>().get(s).type);
          if (d.garrison <= 0 || d.category == UnitCategory::Fortification || d.bridge) continue;
          const CPosition& sp = reg_.pool<CPosition>().get(s);
          const uint32_t dist = distance(sp.x - p.x, sp.y - p.y);
          if (dist < best && dist < 14u * LEPTONS_PER_TILE) {
            best = dist;
            house = reg_.handle(s);
          }
        }
        // At the door: inside, and gone (to come out again later, perhaps).
        if (house.valid() && best < static_cast<uint32_t>(LEPTONS_PER_TILE * 5 / 2)) {
          const CPosition& hp = reg_.get<CPosition>(house);
          if (cz && cz->returns && hiddenCivilians_.size() < 512)
            hiddenCivilians_.push_back({zone, reg_.get<CUnit>(h).type, {hp.x, hp.y}, tick_});
          ++counters_["civilians_hidden"];
          destroyEntity(e);
          continue;
        }
        Command c;
        c.forced = true;
        Vec2i to;
        if (house.valid()) {
          to = {reg_.get<CPosition>(house).x, reg_.get<CPosition>(house).y};
        } else {
          const int32_t dx = p.x - near->at.x, dy = p.y - near->at.y;
          const int32_t len = static_cast<int32_t>(std::max<uint32_t>(1, distance(dx, dy)));
          to = {std::clamp(p.x + dx * 8 * LEPTONS_PER_TILE / len, 0, map_.widthLeptons() - 1),
                std::clamp(p.y + dy * 8 * LEPTONS_PER_TILE / len, 0, map_.heightLeptons() - 1)};
        }
        if (o.type != OrderType::Move || distance(o.goal.x - to.x, o.goal.y - to.y) > 2u * LEPTONS_PER_TILE) {
          scriptCommand_ = true;
          orderMove({h}, to, OrderType::Move, c);
          scriptCommand_ = false;
        }
        continue;
      }
      // A quiet stroll about their area now and then.
      if (o.type == OrderType::Idle && cz && cz->kind != CivilianZone::Refugees && cz->area >= 0 &&
          cz->area < static_cast<int32_t>(script_.areas.size()) && rng_.next() % 7 == 0) {
        const ScriptArea& a = script_.areas[static_cast<size_t>(cz->area)];
        const Vec2i to{(a.x0 + static_cast<int32_t>(rng_.next() % static_cast<uint32_t>(a.x1 - a.x0 + 1))) * LEPTONS_PER_TILE + 128,
                       (a.y0 + static_cast<int32_t>(rng_.next() % static_cast<uint32_t>(a.y1 - a.y0 + 1))) * LEPTONS_PER_TILE + 128};
        Command c;
        scriptCommand_ = true;
        orderMove({h}, to, OrderType::Move, c);
        scriptCommand_ = false;
      }
    }
    // Those who hid come out after a quiet minute.
    for (size_t i = 0; i < hiddenCivilians_.size();) {
      HiddenCivilian& hc = hiddenCivilians_[i];
      bool quiet = tick_ - hc.since > 60u * TICKS_PER_SECOND;
      for (const Danger& d : danger_) quiet = quiet && distance(d.at.x - hc.at.x, d.at.y - hc.at.y) > static_cast<uint32_t>(kDangerReach);
      if (!quiet) {
        ++i;
        continue;
      }
      const Vec2i at{std::clamp(hc.at.x + LEPTONS_PER_TILE * 2, 0, map_.widthLeptons() - 1), hc.at.y};
      const Entity e = spawnUnit(hc.type, NEUTRAL_OWNER, at, 0);
      if (e.valid()) {
        setScriptFlags(e, kCivilianBits, kCivilianBits);
        setUnitName(e, nameIndex("civilians"));
        reg_.get<CScripted>(e).pad = hc.zone;
        reg_.get<CUnit>(e).stance = Stance::HoldFire;
      }
      hiddenCivilians_.erase(hiddenCivilians_.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  // --- Prisoners ---
  std::vector<uint32_t> prisoners;
  {
    auto& pool = reg_.pool<CCondition>();
    for (size_t i = 0; i < pool.size(); ++i) {
      const uint32_t e = pool.entities()[i];
      if ((pool.data()[i].flags & CCondition::kSurrendered) && reg_.pool<CUnit>().has(e) && reg_.pool<CUnit>().get(e).health > 0) prisoners.push_back(e);
    }
  }
  const ScriptArea* camp = script_.prisonCamp >= 0 && script_.prisonCamp < static_cast<int32_t>(script_.areas.size())
                               ? &script_.areas[static_cast<size_t>(script_.prisonCamp)] : nullptr;
  int32_t inCamp = 0;
  for (uint32_t e : prisoners) {
    const CPosition p = reg_.pool<CPosition>().get(e);
    const uint8_t own = reg_.pool<CUnit>().get(e).owner;
    CCondition& c = reg_.pool<CCondition>().get(e);
    const uint32_t captor = c.spare & 0xFF;
    const bool atCamp = camp && camp->contains(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT);
    if (atCamp) ++inCamp;
    // The nearest guard and the nearest friend.
    uint32_t guardDist = UINT32_MAX, friendDist = UINT32_MAX;
    Vec2i guardAt;
    auto& units = reg_.pool<CUnit>();
    for (size_t k = 0; k < units.size(); ++k) {
      const uint32_t o = units.entities()[k];
      const CUnit& u = units.data()[k];
      if (o == e || u.health <= 0 || u.owner >= MAX_PLAYERS || bystander(o) || types_.get(u.type).isStructure()) continue;
      const CPosition& op = reg_.pool<CPosition>().get(o);
      const uint32_t d = distance(op.x - p.x, op.y - p.y);
      if (captor && u.owner == captor - 1 && d < guardDist) {
        guardDist = d;
        guardAt = {op.x, op.y};
      }
      if (u.owner == own && d < friendDist) friendDist = d;
    }
    // Freed: their own side close by, no guard about.
    if (friendDist < 3u * LEPTONS_PER_TILE && guardDist > 6u * LEPTONS_PER_TILE && !atCamp) {
      c.flags = static_cast<uint8_t>(c.flags & ~CCondition::kSurrendered);
      c.posture = Posture::Standing;
      c.spare &= ~0xFFu;
      c.morale = 600;
      reg_.pool<CUnit>().get(e).stance = Stance::Aggressive;
      setScriptFlags(reg_.handle(e), kScriptUntargetable | kScriptNoAi | kScriptLocked, 0);
      ++counters_["prisoners_freed"];
      continue;
    }
    // Led along behind the nearest guard (into the camp, if there is one and they are near it).
    if (atCamp || guardDist > 8u * LEPTONS_PER_TILE) continue;
    Vec2i to = guardAt;
    if (camp && guardDist < 4u * LEPTONS_PER_TILE) {
      to = {(camp->x0 + camp->x1 + 1) * 128, (camp->y0 + camp->y1 + 1) * 128};
    } else if (guardDist < static_cast<uint32_t>(LEPTONS_PER_TILE * 3 / 2)) {
      continue;  // close enough behind him
    }
    Command cmd;
    scriptCommand_ = true;
    orderMove({reg_.handle(e)}, to, OrderType::Move, cmd);
    scriptCommand_ = false;
  }
  counters_["prisoners_in_camp"] = inCamp;
  if (!prisoners.empty() || counters_.count("prisoners")) counters_["prisoners"] = static_cast<int32_t>(prisoners.size());
}

// --- Reinforcement call-ins ---------------------------------------------------------
bool Simulation::canCallReinforcements(uint8_t player, int32_t i, std::string* why) const {
  auto no = [&](const char* w) {
    if (why) *why = w;
    return false;
  };
  if (i < 0 || i >= static_cast<int32_t>(script_.reinforcements.size())) return no("there is no such call-in");
  const Reinforcement& r = script_.reinforcements[static_cast<size_t>(i)];
  if (r.player != player) return no("not yours to call");
  const ReinforcementState st = reinforcementState(i);
  if (r.charges >= 0 && st.used >= r.charges) return no("none left");
  if (tick_ < st.readyTick) return no("not ready yet");
  if (player < MAX_PLAYERS && players_[player].credits < r.cost) return no("not enough supplies");
  return true;
}

Simulation::ReinforcementState Simulation::reinforcementState(int32_t i) const {
  return i >= 0 && i < static_cast<int32_t>(reinforcementState_.size()) ? reinforcementState_[static_cast<size_t>(i)] : ReinforcementState{};
}

void Simulation::callReinforcements(int32_t i, bool free) {
  if (i < 0 || i >= static_cast<int32_t>(script_.reinforcements.size())) return;
  if (reinforcementState_.size() < script_.reinforcements.size()) reinforcementState_.resize(script_.reinforcements.size());
  const Reinforcement r = script_.reinforcements[static_cast<size_t>(i)];
  ReinforcementState& st = reinforcementState_[static_cast<size_t>(i)];
  if (!free) {
    players_[r.player].credits -= r.cost;
    ++st.used;
    st.readyTick = tick_ + static_cast<uint32_t>(std::max(0, r.cooldown)) * TICKS_PER_SECOND;
  }
  const Vec2i at = areaMiddle(r.area);
  if (at.x < 0) return;
  // "ger_rifleman*6, ger_halftrack": each type, so many, in a block behind the arrival point.
  std::vector<Entity> came;
  size_t pos = 0;
  int k = 0;
  while (pos < r.units.size()) {
    size_t comma = r.units.find(',', pos);
    if (comma == std::string::npos) comma = r.units.size();
    std::string item = r.units.substr(pos, comma - pos);
    pos = comma + 1;
    item.erase(0, item.find_first_not_of(' '));
    item.erase(item.find_last_not_of(' ') + 1);
    int count = 1;
    if (const size_t star = item.find('*'); star != std::string::npos) {
      count = std::clamp(std::atoi(item.c_str() + star + 1), 1, 50);
      item.resize(star);
    }
    const int type = types_.find(item);
    if (type < 0) continue;
    for (int n = 0; n < count && came.size() < 120; ++n, ++k) {
      const Vec2i p{std::clamp(at.x + (k % 5 - 2) * 180, 0, map_.widthLeptons() - 1), std::clamp(at.y + (k / 5 - 1) * 180, 0, map_.heightLeptons() - 1)};
      const Entity e = spawnUnit(static_cast<uint16_t>(type), r.player, p, 0);
      if (e.valid()) came.push_back(e);
    }
  }
  const Vec2i to = areaMiddle(r.target);
  if (to.x >= 0 && !came.empty()) {
    Command c;
    scriptCommand_ = true;
    orderMove(came, to, OrderType::AttackMove, c);
    scriptCommand_ = false;
  }
  SimEvent& ev = pushEvent(EventType::ReinforcementsArrived, r.player);
  ev.at = at;
  ev.amount = static_cast<int32_t>(came.size());
  ev.text = r.name;
}

// --- The core force ---------------------------------------------------------------------
void Simulation::deployCore(const Command& cmd) {
  // spawns[i] goes with the i-th "id=experience" of the text.
  std::vector<std::pair<std::string, int32_t>> ids;
  size_t pos = 0;
  while (pos < cmd.text.size()) {
    size_t comma = cmd.text.find(',', pos);
    if (comma == std::string::npos) comma = cmd.text.size();
    const std::string item = cmd.text.substr(pos, comma - pos);
    pos = comma + 1;
    const size_t eq = item.find('=');
    ids.emplace_back(item.substr(0, eq), eq == std::string::npos ? 0 : std::atoi(item.c_str() + eq + 1));
  }
  for (size_t i = 0; i < cmd.spawns.size(); ++i) {
    const SpawnSpec& s = cmd.spawns[i];
    if (s.type >= types_.size()) continue;
    const Entity e = spawnUnit(s.type, s.owner, s.pos, s.facing);
    if (!e.valid()) continue;
    if (s.health > 0) reg_.get<CUnit>(e).health = std::min(s.health, types_.get(s.type).maxHealth);
    if (i < ids.size()) {
      setUnitName(e, nameIndex("core:" + ids[i].first));
      addExperience(e.index, ids[i].second);
    }
  }
}

}  // namespace pioneer
