// Pioneer Engine - cutscenes and event sequences in the simulation (9.23).
//
// A sequence plays on the simulation's ticks, so saves, replays and
// multiplayer see the same scene. Each tick the events whose time has come
// are carried out: actors move, fire, die; shells fall; the radio speaks;
// objectives appear. What only shows (the camera, fades, titles, captions,
// subtitles, map overlays) is not done here: the game reads the run's time
// and draws it from the sequence itself (sim/sequence.hpp), which is also how
// it comes back after loading a save in the middle of a scene.
//
// Waits stop a run's timeline (the world goes on); branches jump in it.
// Units a scene orders about are its actors: the player can't order them and
// the computer leaves them alone until the scene ends (then they go back,
// unless the sequence keeps them). Skipping carries out what is left at once,
// leaving out what would only have been seen: the end state is the same.
#include <algorithm>

#include "pioneer/sim/sequence.hpp"
#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
constexpr uint8_t kActorBits = kScriptNoAi | kScriptLocked;
constexpr int kMaxEventsPerTick = 256;  // a branch that jumps back onto itself stops here for the tick

// The run's events in the order they play: by time, then as listed.
std::vector<size_t> playOrder(const MissionSequence& q) {
  std::vector<size_t> v(q.events.size());
  for (size_t i = 0; i < v.size(); ++i) v[i] = i;
  std::stable_sort(v.begin(), v.end(), [&](size_t a, size_t b) { return q.events[a].at < q.events[b].at; });
  return v;
}
int64_t ticksOf(int32_t tenths) { return static_cast<int64_t>(tenths) * TICKS_PER_SECOND / 10; }
}  // namespace

SimEvent& Simulation::pushEvent(EventType t, uint8_t owner) {
  SimEvent ev;
  ev.type = t;
  ev.owner = owner;
  events_.push_back(ev);
  return events_.back();
}

Vec2i Simulation::areaMiddle(int32_t area) const {
  if (area < 0 || area >= static_cast<int32_t>(script_.areas.size())) return {-1, -1};
  const ScriptArea& r = script_.areas[static_cast<size_t>(area)];
  return {(r.x0 + r.x1 + 1) * 128, (r.y0 + r.y1 + 1) * 128};
}

int32_t Simulation::sequenceTime(const SequenceRun& r) const {
  const int64_t ticks = static_cast<int64_t>(tick_) - r.start - r.offset;
  return static_cast<int32_t>(std::max<int64_t>(0, ticks) * 10 / TICKS_PER_SECOND);
}

bool Simulation::sequencePlaying(int32_t seq) const {
  for (const SequenceRun& r : sequenceRuns_)
    if (r.seq == seq) return true;
  return false;
}

bool Simulation::canSkipSequence() const {
  for (const SequenceRun& r : sequenceRuns_)
    if (r.cinematic && r.seq >= 0 && r.seq < static_cast<int32_t>(script_.sequences.size()) && script_.sequences[static_cast<size_t>(r.seq)].skippable)
      return true;
  return false;
}

void Simulation::playSequence(int32_t seq, int32_t fromTenths) {
  if (seq < 0 || seq >= static_cast<int32_t>(script_.sequences.size())) return;
  // Playing one that is already playing starts it again.
  for (size_t i = 0; i < sequenceRuns_.size(); ++i)
    if (sequenceRuns_[i].seq == seq) {
      finishSequence(i);
      sequenceRuns_.erase(sequenceRuns_.begin() + static_cast<std::ptrdiff_t>(i));
      break;
    }
  const MissionSequence& q = script_.sequences[static_cast<size_t>(seq)];
  SequenceRun r;
  r.seq = seq;
  r.start = tick_;
  r.cinematic = q.cinematic;
  sequenceRuns_.push_back(std::move(r));
  if (fromTenths > 0) sequenceJump(sequenceRuns_.back(), fromTenths);
  if (q.cinematic) {
    const bool was = std::any_of(cinematic_.begin(), cinematic_.end(), [](bool b) { return b; });
    cinematic_.fill(true);
    if (!was) pushEvent(EventType::CinematicChanged, ANY_PLAYER).amount = 1;
  }
  SimEvent& ev = pushEvent(EventType::SequenceStarted, ANY_PLAYER);
  ev.amount = seq;
  ev.text = q.name;
}

void Simulation::sequenceJump(SequenceRun& r, int32_t tenths) {
  tenths = std::max(0, tenths);
  r.offset = static_cast<int32_t>(static_cast<int64_t>(tick_) - r.start - ticksOf(tenths));
  r.waitUntil = 0;
  r.waitEvent = -1;
  const MissionSequence& q = script_.sequences[static_cast<size_t>(r.seq)];
  const std::vector<size_t> order = playOrder(q);
  r.next = 0;
  while (r.next < order.size() && q.events[order[r.next]].at < tenths) ++r.next;
}

void Simulation::stopSequence(int32_t seq, bool skip) {
  for (size_t i = 0; i < sequenceRuns_.size();) {
    if (seq >= 0 && sequenceRuns_[i].seq != seq) {
      ++i;
      continue;
    }
    if (skip) {
      // What is left, at once: the world as the scene would have left it.
      SequenceRun& r = sequenceRuns_[i];
      r.skipped = true;
      if (r.seq >= 0 && r.seq < static_cast<int32_t>(script_.sequences.size())) {
        const MissionSequence q = script_.sequences[static_cast<size_t>(r.seq)];  // a copy: actions may change the script
        const std::vector<size_t> order = playOrder(q);
        // Units still on their way to where the scene already sent them get there too.
        std::vector<std::pair<std::string, Vec2i>> sent;
        for (uint32_t n = 0; n < r.next && n < order.size(); ++n) {
          const MissionSequence::Event& e = q.events[order[n]];
          if (e.track != "actor" || e.kind != "move") continue;
          Vec2i to{-1, -1};
          const int32_t path = seq::pathIndex(script_, seq::param(e, "path"));
          if (path >= 0 && !script_.paths[static_cast<size_t>(path)].points.empty()) {
            const Vec2i last = script_.paths[static_cast<size_t>(path)].points.back();
            to = {last.x * LEPTONS_PER_TILE + 128, last.y * LEPTONS_PER_TILE + 128};
          } else {
            to = areaMiddle(seq::areaIndex(script_, seq::param(e, "to")));
          }
          if (to.x < 0) continue;
          std::erase_if(sent, [&](const auto& p) { return p.first == seq::param(e, "unit"); });
          sent.emplace_back(seq::param(e, "unit"), to);
        }
        for (const auto& [name, to] : sent) {
          std::vector<Entity> walking;
          for (Entity u : named(name))
            if (reg_.alive(u) && reg_.has<COrder>(u) && (reg_.get<COrder>(u).type == OrderType::Move || reg_.get<COrder>(u).type == OrderType::AttackMove))
              walking.push_back(u);
          sequenceTeleport(walking, to);
        }
        std::erase_if(routes_, [&](const Route& rt) {
          return std::any_of(rt.units.begin(), rt.units.end(), [&](Entity u) { return std::find(r.actors.begin(), r.actors.end(), u) != r.actors.end(); });
        });
        int guard = kMaxEventsPerTick * 4;
        bool ended = false;
        for (uint32_t n = sequenceRuns_[i].next; n < order.size() && !ended && guard-- > 0; ++n) {
          const MissionSequence::Event& e = q.events[order[n]];
          if (e.track == "flow" && e.kind == "end") break;
          if (e.track == "flow" && e.kind == "branch") {
            // Only forward jumps while skipping: a loop has no end to skip to.
            const bool holds = sequenceTest(e);
            const std::string& to = seq::param(e, holds ? "goto" : "else");
            if (!to.empty()) {
              const int32_t target = static_cast<int32_t>(seq::paramSeconds(e, holds ? "goto" : "else", 0.0f) * 10.0f);
              if (target > e.at) {
                uint32_t k = n;
                while (k + 1 < order.size() && q.events[order[k + 1]].at < target) ++k;
                n = k;
              }
            }
            continue;
          }
          runSequenceEvent(i, e, static_cast<int32_t>(order[n]), true);
          ended = sequenceRuns_[i].seq < 0;  // an action ended it
        }
      }
    }
    finishSequence(i);
    sequenceRuns_.erase(sequenceRuns_.begin() + static_cast<std::ptrdiff_t>(i));
  }
}

void Simulation::finishSequence(size_t i) {
  SequenceRun& r = sequenceRuns_[i];
  const int32_t seq = r.seq;
  const bool known = seq >= 0 && seq < static_cast<int32_t>(script_.sequences.size());
  const bool release = !known || script_.sequences[static_cast<size_t>(seq)].release;
  for (size_t k = 0; k < r.actors.size(); ++k)
    if (release && reg_.alive(r.actors[k]) && reg_.has<CUnit>(r.actors[k]))
      setScriptFlags(r.actors[k], kActorBits, r.actorFlags[k] & kActorBits);
  r.actors.clear();
  r.actorFlags.clear();
  if (known) {
    if (sequenceDone_.size() < script_.sequences.size()) sequenceDone_.resize(script_.sequences.size(), 0);
    ++sequenceDone_[static_cast<size_t>(seq)];
  }
  SimEvent& ev = pushEvent(EventType::SequenceEnded, ANY_PLAYER);
  ev.amount = seq;
  ev.unitType = r.skipped ? 1 : 0;
  if (known) ev.text = script_.sequences[static_cast<size_t>(seq)].name;
  // The letterbox lifts when the last cinematic scene is over.
  if (r.cinematic) {
    bool other = false;
    for (size_t k = 0; k < sequenceRuns_.size(); ++k) other = other || (k != i && sequenceRuns_[k].cinematic);
    if (!other) {
      cinematic_.fill(false);
      pushEvent(EventType::CinematicChanged, ANY_PLAYER).amount = 0;
    }
  }
  r.seq = -1;
  // The outro held the victory back until now.
  if (known && outroState_ == 1 && script_.sequences[static_cast<size_t>(seq)].role == "outro") {
    outroState_ = 2;
    const Action v = pendingVictory_;
    perform(v);
  }
}

std::vector<Entity> Simulation::sequenceActors(size_t run, const std::string& name) {
  std::vector<Entity> units = named(name);
  SequenceRun& r = sequenceRuns_[run];
  for (Entity e : units) {
    if (std::find(r.actors.begin(), r.actors.end(), e) != r.actors.end()) continue;
    r.actors.push_back(e);
    r.actorFlags.push_back(scriptFlags(e));
    setScriptFlags(e, kActorBits, kActorBits);
  }
  return units;
}

// Units sent somewhere while skipping are put there at once (spread a little, so they don't stand in one spot).
void Simulation::sequenceTeleport(const std::vector<Entity>& units, Vec2i to) {
  int i = 0;
  for (Entity u : units) {
    if (!reg_.alive(u) || !reg_.has<CPosition>(u) || reg_.has<CStructure>(u) || reg_.has<CGarrisoned>(u)) continue;
    const int32_t ring = (i + 7) / 8, slot = i % 8;
    const Angle a = static_cast<Angle>(slot * 512 + ring * 256);
    const int32_t r = ring * 160;
    UnitEdit ed;
    ed.unit = u;
    ed.move = true;
    ed.pos = {std::clamp(to.x + static_cast<int32_t>(static_cast<int64_t>(cosQ16(a)) * r >> 16), 0, map_.widthLeptons() - 1),
              std::clamp(to.y + static_cast<int32_t>(static_cast<int64_t>(sinQ16(a)) * r >> 16), 0, map_.heightLeptons() - 1)};
    applyEdit(ed);
    setOrderIdle(u);
    ++i;
  }
}

bool Simulation::sequenceTest(const MissionSequence::Event& e) const {
  const std::string& what = seq::param(e, "test");
  Condition c;
  c.text = seq::param(e, "unit");
  c.value = seq::paramInt(e, "value", 1);
  if (what == "arrived") {
    c.type = CondType::NamedInArea;
    c.area = seq::areaIndex(script_, seq::param(e, "to"));
    c.value = std::max(1, c.value);
    if (c.area < 0) return false;
  } else if (what == "dead") {
    c.type = CondType::NamedDead;
  } else if (what == "alive") {
    c.type = CondType::NamedAlive;
  } else if (what == "flag") {
    c.type = CondType::FlagAtLeast;
    c.text = seq::param(e, "name");
  } else if (what == "counter") {
    c.type = CondType::CounterAtLeast;
    c.text = seq::param(e, "name");
  } else if (what == "phase") {
    c.type = CondType::PhaseIs;
  } else if (what == "objective") {
    c.type = CondType::ObjectiveDone;
  } else {
    return true;
  }
  return test(c, SIZE_MAX);
}

void Simulation::surrender(const std::vector<Entity>& units) {
  int32_t gave = 0;
  Vec2i where{-1, -1};
  uint8_t side = 0;
  for (Entity e : units) {
    if (!reg_.alive(e) || !reg_.has<CUnit>(e)) continue;
    if (types_.get(reg_.get<CUnit>(e).type).isStructure()) continue;
    // The captor: the nearest enemy within ten tiles.
    const CPosition me = reg_.get<CPosition>(e);
    const uint8_t own = reg_.get<CUnit>(e).owner;
    uint32_t best = 10u * LEPTONS_PER_TILE;
    int captor = -1;
    auto& all = reg_.pool<CUnit>();
    for (size_t k = 0; k < all.size(); ++k) {
      const CUnit& u = all.data()[k];
      const uint32_t o = all.entities()[k];
      if (u.health <= 0 || u.owner >= MAX_PLAYERS || own >= MAX_PLAYERS || allied(u.owner, own) || bystander(o)) continue;
      const CPosition& op = reg_.pool<CPosition>().get(o);
      const uint32_t d = distance(op.x - me.x, op.y - me.y);
      if (d < best) {
        best = d;
        captor = u.owner;
      }
    }
    ++gave;
    where = {me.x, me.y};
    side = own;
    if (reg_.has<CGarrisoned>(e)) leaveBuilding(e);
    setOrderIdle(e);
    reg_.get<CUnit>(e).stance = Stance::HoldFire;
    CCondition& c = reg_.has<CCondition>(e) ? reg_.get<CCondition>(e) : reg_.add<CCondition>(e);
    c.flags = static_cast<uint8_t>((c.flags | CCondition::kSurrendered) & ~(CCondition::kHidden | CCondition::kAmbush | CCondition::kRouting));
    c.posture = Posture::HandsUp;
    c.suppression = 0;
    c.spare = (c.spare & ~0xFFu) | static_cast<uint32_t>(captor + 1);
    setScriptFlags(e, kScriptUntargetable | kScriptNoAi | kScriptLocked, kScriptUntargetable | kScriptNoAi | kScriptLocked);
  }
  if (gave) {
    SimEvent& ev = pushEvent(EventType::Surrendered, side);
    ev.at = where;
    ev.amount = gave;
  }
}

void Simulation::runSequenceEvent(size_t run, const MissionSequence::Event& e, int32_t index, bool skipping) {
  const ScenarioScript& s = script_;
  auto P = [&](const char* key) -> const std::string& { return seq::param(e, key); };
  auto area = [&](const char* key) { return seq::areaIndex(s, P(key)); };
  auto centre = [&](const char* key) {
    const int32_t a = area(key);
    return a >= 0 ? areaMiddle(a) : Vec2i{-1, -1};
  };
  auto sideOf = [&](const char* def) {
    const int32_t v = seq::paramInt(e, "side", std::atoi(def));
    return static_cast<uint8_t>(std::clamp(v, 0, MAX_PLAYERS - 1));
  };
  auto actors = [&](const char* key) { return sequenceActors(run, P(key)); };
  auto weaponOr = [&](const std::string& id, const char* def) {
    int w = weapons_.find(id.empty() ? std::string(def) : id);
    if (w < 0) w = weapons_.find(def);
    if (w < 0) w = weapons_.find("artillery_105");
    return w;
  };
  auto scene = [&](const std::string& what, Vec2i at, int32_t tenths) {
    SimEvent& ev = pushEvent(EventType::SceneEffect, ANY_PLAYER);
    ev.text = what;
    ev.at = at;
    ev.amount = tenths;
  };
  Action a;
  a.player = ANY_PLAYER;
  const std::string& track = e.track;
  const std::string& kind = e.kind;
  scriptCommand_ = true;
  if (track == "actor") {
    if (kind == "spawn") {
      const int type = types_.find(P("type"));
      const int32_t ar = area("at");
      if (type >= 0 && ar >= 0) {
        a.type = ActionType::SpawnNamed;
        a.player = sideOf("1");
        a.area = ar;
        a.unitType = type;
        a.value = std::clamp(seq::paramInt(e, "count", 1), 1, 200);
        a.text = P("unit");
        perform(a);
        sequenceActors(run, P("unit"));
      }
    } else if (kind == "despawn") {
      for (Entity u : actors("unit"))
        if (reg_.alive(u) && reg_.has<CUnit>(u)) destroyEntity(u.index);
    } else if (kind == "move") {
      const std::vector<Entity> units = actors("unit");
      const int32_t path = seq::pathIndex(s, P("path"));
      const std::string& how = P("how");
      if (skipping) {
        if (path >= 0 && !s.paths[static_cast<size_t>(path)].points.empty()) {
          const Vec2i last = s.paths[static_cast<size_t>(path)].points.back();
          sequenceTeleport(units, {last.x * LEPTONS_PER_TILE + 128, last.y * LEPTONS_PER_TILE + 128});
        } else if (centre("to").x >= 0) {
          sequenceTeleport(units, centre("to"));
        }
      } else if (path >= 0) {
        followPath(units, path, how == "fight");
      } else if (centre("to").x >= 0) {
        Command cmd;
        cmd.type = how == "fight" ? CommandType::AttackMove : CommandType::Move;
        cmd.forced = how == "run";
        cmd.units = units;
        cmd.target = centre("to");
        for (Entity u : units)
          if (reg_.alive(u) && reg_.has<CGarrisoned>(u) && !inTrench(u)) leaveBuilding(u);
        orderMove(units, cmd.target, how == "fight" ? OrderType::AttackMove : OrderType::Move, cmd);
      }
    } else if (kind == "turn") {
      const Vec2i to = centre("to");
      if (to.x >= 0)
        for (Entity u : actors("unit")) {
          if (!reg_.alive(u) || !reg_.has<CPosition>(u) || reg_.has<CStructure>(u)) continue;
          const CPosition& p = reg_.get<CPosition>(u);
          UnitEdit ed;
          ed.unit = u;
          ed.facing = atan2Angle(to.y - p.y, to.x - p.x);
          if (types_.get(reg_.get<CUnit>(u).type).turnTicks > 0) ed.facing = angleOfFacing(facingOf(static_cast<Angle>(ed.facing)));
          applyEdit(ed);
        }
    } else if (kind == "stop") {
      for (Entity u : actors("unit"))
        if (reg_.alive(u)) setOrderIdle(u);
    } else if (kind == "prone") {
      for (Entity u : actors("unit"))
        if (reg_.alive(u) && reg_.has<CUnit>(u) && types_.get(reg_.get<CUnit>(u).type).infantry()) suppress(u.index, 600);
    } else if (kind == "mount") {
      const std::vector<Entity> into = named(P("into"));
      if (!into.empty()) {
        Command cmd;
        cmd.type = CommandType::Occupy;
        cmd.units = actors("unit");
        cmd.targetUnit = into.front();
        applyOccupy(cmd);
      }
    } else if (kind == "dismount") {
      Command cmd;
      cmd.type = CommandType::Unload;
      cmd.units = actors("unit");
      applyUnload(cmd);
    } else if (kind == "fire") {
      const std::vector<Entity> units = actors("unit");
      const std::vector<Entity> targets = named(P("target"));
      Command cmd;
      cmd.units = units;
      if (!targets.empty()) {
        cmd.type = CommandType::Attack;
        cmd.targetUnit = targets.front();
        applyCommandBody(cmd);
      } else if (centre("to").x >= 0) {
        cmd.type = CommandType::AttackGround;
        cmd.target = centre("to");
        applyCommandBody(cmd);
      }
    } else if (kind == "damage" || kind == "die") {
      actors("unit");
      a.type = kind == "die" ? ActionType::KillUnits : ActionType::DamageUnits;
      a.text = P("unit");
      a.value = std::clamp(seq::paramInt(e, "percent", 50), 0, 100);
      perform(a);
    } else if (kind == "explode") {
      const int w = weaponOr(P("weapon"), "howitzer_150");
      for (Entity u : actors("unit")) {
        if (!reg_.alive(u) || !reg_.has<CPosition>(u)) continue;
        const CPosition p = reg_.get<CPosition>(u);
        scriptDamage_ = true;
        damage(u.index, INT32_MAX / 2);
        scriptDamage_ = false;
        if (w >= 0) {
          impact(w, NEUTRAL_OWNER, {p.x, p.y}, kNullEntity, {p.x, p.y}, kNullEntity);
          SimEvent& ev = pushEvent(EventType::Impact, ANY_PLAYER);
          ev.weapon = static_cast<uint16_t>(w);
          ev.at = {p.x, p.y};
          ev.hit = true;
        }
      }
    } else if (kind == "surrender") {
      surrender(actors("unit"));
    } else if (kind == "enter") {
      actors("unit");
      a.type = ActionType::Garrison;
      a.text = P("unit");
      a.area2 = area("at");
      if (a.area2 >= 0) perform(a);
    } else if (kind == "leave") {
      for (Entity u : actors("unit"))
        if (reg_.alive(u) && reg_.has<CGarrisoned>(u)) leaveBuilding(u);
    }
  } else if (track == "effects") {
    const Vec2i at = centre("at");
    const int32_t ar = area("at");
    if (kind == "explosion" && at.x >= 0) {
      const int w = weaponOr(P("weapon"), "howitzer_150");
      if (w >= 0) {
        if (P("harm") == "yes") impact(w, NEUTRAL_OWNER, at, kNullEntity, at, kNullEntity);
        if (!skipping) {
          SimEvent& ev = pushEvent(EventType::Impact, ANY_PLAYER);
          ev.weapon = static_cast<uint16_t>(w);
          ev.at = at;
          ev.hit = true;
        }
      }
    } else if (kind == "barrage" && ar >= 0) {
      a.type = ActionType::Barrage;
      a.player = sideOf("0");
      a.area = ar;
      a.value = std::clamp(seq::paramInt(e, "shells", 8), 1, 200);
      a.text = P("weapon");
      perform(a);
    } else if (kind == "smoke" && ar >= 0) {
      const ScriptArea& sa = s.areas[static_cast<size_t>(ar)];
      const int32_t radius = std::clamp(std::max(sa.x1 - sa.x0 + 1, sa.y1 - sa.y0 + 1) * LEPTONS_PER_TILE / 2, 2 * LEPTONS_PER_TILE, 24 * LEPTONS_PER_TILE);
      const int32_t secs = std::clamp(static_cast<int32_t>(seq::paramSeconds(e, "seconds", 30.0f)), 1, 3600);
      if (smoke_.size() < 256) {
        smoke_.push_back({at, radius, tick_ + static_cast<uint32_t>(secs) * TICKS_PER_SECOND});
        vision_.setAnySmoke(true);
      }
    } else if ((kind == "collapse" || kind == "demolish") && ar >= 0) {
      const ScriptArea& sa = s.areas[static_cast<size_t>(ar)];
      std::vector<uint32_t> hit;
      for (uint32_t st : reg_.pool<CStructure>().entities()) {
        const UnitTypeDef& d = types_.get(reg_.pool<CUnit>().get(st).type);
        if ((kind == "demolish") != d.bridge) continue;
        const CPosition& p = reg_.pool<CPosition>().get(st);
        if (sa.contains(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT)) hit.push_back(st);
      }
      scriptDamage_ = true;
      for (uint32_t st : hit)
        if (const CUnit* u = reg_.pool<CUnit>().tryGet(st); u && u->health > 0) damage(st, INT32_MAX / 2);
      scriptDamage_ = false;
    } else if (kind == "flyover" && ar >= 0 && !skipping) {
      a.type = ActionType::Flyover;
      a.player = sideOf("0");
      a.area = ar;
      a.area2 = area("from");
      a.value = std::clamp(seq::paramInt(e, "planes", 3), 1, 8);
      static const char* kPlanes[] = {"fighter", "attack", "bomber", "transport", "recon"};
      a.player2 = 2;
      for (uint8_t k = 0; k < 5; ++k)
        if (P("aircraft") == kPlanes[k]) a.player2 = k;
      perform(a);
    } else if ((kind == "fire" || kind == "flare" || kind == "flash") && at.x >= 0 && !skipping) {
      scene(kind, at, kind == "flare" ? 0 : seq::eventLength(e));
    }
  } else if (track == "dialogue" && !skipping) {
    if (kind == "radio" && !P("text").empty()) {
      a.type = ActionType::Transmission;
      a.text = P("who").empty() ? P("text") : P("who") + ": " + P("text");
      a.value = std::clamp(static_cast<int32_t>(seq::paramSeconds(e, "seconds", 0.0f)), 0, 600);
      perform(a);
    } else if ((kind == "voice" || kind == "sound") && !P("sound").empty()) {
      SimEvent& ev = pushEvent(EventType::PlaySound, ANY_PLAYER);
      ev.text = P("sound");
      ev.at = kind == "sound" ? centre("to") : Vec2i{-1, -1};
    } else if (kind == "ambience" && !P("sound").empty()) {
      scene("ambience:" + P("sound"), centre("to"), 0);
    }
  } else if (track == "dialogue" && kind == "music") {
    SimEvent& ev = pushEvent(EventType::PlayMusic, ANY_PLAYER);  // even when skipping: the scene's music carries on after it
    ev.text = P("music");
  } else if (track == "screen" && kind == "objective" && !P("text").empty()) {
    a.type = ActionType::AddObjective;
    a.player = sideOf("0");
    a.text = P("text");
    a.value = P("optional") == "yes" ? 1 : 0;
    perform(a);
  } else if (track == "flow") {
    SequenceRun& r = sequenceRuns_[run];
    if (kind == "wait" && !skipping) {
      const float secs = std::clamp(seq::paramSeconds(e, "seconds", 3.0f), 0.0f, 3600.0f);
      if (secs > 0) r.waitUntil = tick_ + static_cast<uint32_t>(secs * TICKS_PER_SECOND + 0.5f);
    } else if (kind == "wait_for" && !skipping) {
      if (!sequenceTest(e)) {
        r.waitEvent = index;
        const float limit = std::clamp(seq::paramSeconds(e, "limit", 60.0f), 0.0f, 86400.0f);
        r.waitLimit = limit > 0 ? tick_ + static_cast<uint32_t>(limit * TICKS_PER_SECOND + 0.5f) : 0;
      }
    } else if (kind == "branch" && !skipping) {
      const bool holds = sequenceTest(e);
      const char* key = holds ? "goto" : "else";
      if (!P(key).empty()) sequenceJump(r, static_cast<int32_t>(seq::paramSeconds(e, key, 0.0f) * 10.0f + 0.5f));
    } else if (kind == "action") {
      const std::string& what = P("do");
      const std::string& target = P("target");
      const int32_t value = seq::paramInt(e, "value", 0);
      if (what == "trigger") {
        a.type = ActionType::FireTrigger;
        a.trigger = seq::triggerIndex(s, target);
        if (a.trigger >= 0) perform(a);
      } else if (what == "phase") {
        a.type = ActionType::GotoPhase;
        a.value = value;
        perform(a);
      } else if (what == "sequence") {
        const int32_t other = seq::sequenceIndex(s, target);
        if (other >= 0 && other != r.seq) playSequence(other);  // (may move the runs: nothing of `r` is used after this)
      } else if (what == "script") {
        a.type = ActionType::CallScript;
        a.text = target;
        a.value = value;
        perform(a);
      } else if (what == "flag") {
        a.type = ActionType::SetFlag;
        a.text = target;
        a.value = value;
        perform(a);
      } else if (what == "victory" || what == "defeat") {
        a.type = what == "victory" ? ActionType::Victory : ActionType::Defeat;
        a.player = sideOf("0");
        perform(a);
      }
    }
  }
  scriptCommand_ = false;
}

void Simulation::stepSequences() {
  if (sequenceDone_.size() != script_.sequences.size()) sequenceDone_.resize(script_.sequences.size(), 0);
  // The intro plays as the mission begins (not in a test that starts at a later phase).
  if (!introDone_) {
    introDone_ = true;
    if (startPhase_ <= 0)
      for (size_t i = 0; i < script_.sequences.size(); ++i)
        if (script_.sequences[i].role == "intro") {
          playSequence(static_cast<int32_t>(i));
          break;
        }
  }
  for (size_t i = 0; i < sequenceRuns_.size(); ++i) {
    if (sequenceRuns_[i].seq < 0 || sequenceRuns_[i].seq >= static_cast<int32_t>(script_.sequences.size())) {
      sequenceRuns_[i].seq = -1;
      continue;
    }
    const MissionSequence q = script_.sequences[static_cast<size_t>(sequenceRuns_[i].seq)];  // a copy: events may change the script
    {
      SequenceRun& r = sequenceRuns_[i];
      // A wait: the timeline stands still while the world goes on.
      if (r.waitUntil) {
        if (tick_ < r.waitUntil) {
          ++r.offset;
          continue;
        }
        r.waitUntil = 0;
      }
      if (r.waitEvent >= 0) {
        const bool known = r.waitEvent < static_cast<int32_t>(q.events.size());
        const bool done = !known || sequenceTest(q.events[static_cast<size_t>(r.waitEvent)]) || (r.waitLimit && tick_ >= r.waitLimit);
        if (!done) {
          ++r.offset;
          continue;
        }
        r.waitEvent = -1;
        r.waitLimit = 0;
      }
    }
    const std::vector<size_t> order = playOrder(q);
    const int32_t seqIndex = sequenceRuns_[i].seq;
    bool ended = false;
    for (int guard = 0; guard < kMaxEventsPerTick; ++guard) {
      SequenceRun& r = sequenceRuns_[i];
      if (r.next >= order.size()) {
        ended = true;
        break;
      }
      const MissionSequence::Event& e = q.events[order[r.next]];
      const int64_t elapsed = static_cast<int64_t>(tick_) - r.start - r.offset;
      if (ticksOf(e.at) > elapsed) break;
      ++r.next;
      if (e.track == "flow" && e.kind == "end") {
        ended = true;
        break;
      }
      runSequenceEvent(i, e, static_cast<int32_t>(order[r.next - 1]), false);
      if (sequenceRuns_[i].seq != seqIndex) break;  // started afresh, or stopped, by its own action
      if (sequenceRuns_[i].waitUntil || sequenceRuns_[i].waitEvent >= 0) break;
    }
    if (ended && sequenceRuns_[i].seq == seqIndex) {
      // Ends once the last event's own time is over too (a fade or a title still showing).
      const int32_t length = seq::sequenceLength(q);
      if (sequenceTime(sequenceRuns_[i]) >= length) finishSequence(i);
    }
  }
  std::erase_if(sequenceRuns_, [](const SequenceRun& r) { return r.seq < 0; });
}

}  // namespace pioneer
