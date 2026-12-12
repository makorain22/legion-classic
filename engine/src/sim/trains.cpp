// Pioneer Engine - trains (9.29). A train runs along a railway of the map; its cars are units (they fight, burn
// and leave wrecks like any vehicle) that the train moves along the line every tick, never their orders. It gathers
// speed, runs to the end of the line and stops - or runs off the map where the line leaves it. With its locomotive
// knocked out it rolls to a stop; a car destroyed at speed derails it: the whole train stops where it is and the
// cars either side of the wreck are hurt in the crash.
//
// Integer maths only once the train is laid out: its path is the line in points kTrainStep leptons apart, made once
// when it is sent, so every machine moves it the same.
#include <algorithm>
#include <cmath>

#include "pioneer/sim/simulation.hpp"

namespace pioneer {

const char* Simulation::trainKindName(TrainKind k) {
  static const char* names[] = {"goods train", "supply train", "armoured train", "evacuation train", "flak train", "locomotive"};
  return names[static_cast<int>(k) % static_cast<int>(TrainKind::Count)];
}

namespace {
// The cars of each kind of train, lead first.
std::vector<const char*> carsOf(Simulation::TrainKind k) {
  using K = Simulation::TrainKind;
  switch (k) {
    case K::Goods: return {"neutral_locomotive", "neutral_tender", "neutral_boxcar", "neutral_boxcar", "neutral_flatcar", "neutral_boxcar", "neutral_boxcar"};
    case K::Supply: return {"neutral_locomotive", "neutral_tender", "neutral_boxcar", "neutral_tanker_wagon", "neutral_tanker_wagon", "neutral_flatcar", "neutral_flatcar", "neutral_boxcar"};
    case K::Armoured: return {"neutral_armoured_wagon", "neutral_flak_wagon", "neutral_locomotive", "neutral_tender", "neutral_armoured_wagon"};
    case K::Evacuation: return {"neutral_locomotive", "neutral_tender", "neutral_coach", "neutral_coach", "neutral_coach", "neutral_coach"};
    case K::Flak: return {"neutral_locomotive", "neutral_tender", "neutral_flak_wagon", "neutral_flak_wagon", "neutral_boxcar"};
    default: return {"neutral_locomotive", "neutral_tender"};
  }
}
// A car's length in leptons, from its unit radius (the rules give each car the half of its length less a little).
int32_t carLength(const UnitTypeDef& d) { return std::max<int32_t>(128, d.radius * 2 + 60); }
}  // namespace

int Simulation::sendTrain(int line, TrainKind kind, uint8_t owner, bool fromFarEnd, const std::string& name) {
  if (line < 0 || static_cast<size_t>(line) >= map_.railways.size()) return -1;
  const float L = map_.railLength(static_cast<size_t>(line));
  Train t;
  t.line = line;
  t.owner = owner;
  t.kind = static_cast<uint8_t>(kind);
  // The path, a point every kTrainStep leptons, the way it runs.
  const int n = static_cast<int>(L * LEPTONS_PER_TILE / kTrainStep);
  if (n < 8) return -1;
  for (int i = 0; i <= n; ++i) {
    const float s = fromFarEnd ? L - static_cast<float>(i) * kTrainStep / LEPTONS_PER_TILE : static_cast<float>(i) * kTrainStep / LEPTONS_PER_TILE;
    const Vec2f p = map_.railPoint(static_cast<size_t>(line), s);
    t.path.push_back({static_cast<int32_t>(std::lround(p.x * LEPTONS_PER_TILE)), static_cast<int32_t>(std::lround(p.y * LEPTONS_PER_TILE))});
  }
  // The cars, laid back from the lead along the line: the whole train starts on the map.
  int32_t total = 0;
  std::vector<uint16_t> types;
  for (const char* id : carsOf(kind)) {
    const int ty = types_.find(id);
    if (ty < 0) continue;  // rules without railway cars
    types.push_back(static_cast<uint16_t>(ty));
    t.lengths.push_back(carLength(types_.get(ty)));
    total += t.lengths.back() + kTrainGap;
  }
  if (types.empty()) return -1;
  const int32_t pathLen = static_cast<int32_t>(t.path.size() - 1) * kTrainStep;
  if (total + 2 * kTrainStep > pathLen) return -1;  // the line is shorter than the train
  t.at = total - kTrainGap - t.lengths.front() / 2 + kTrainStep;
  t.top = kTrainTop;
  const int32_t nameIdx = name.empty() ? -1 : nameIndex(name);
  int32_t back = 0;
  for (size_t i = 0; i < types.size(); ++i) {
    const int32_t d = t.at - back;
    back += t.lengths[i] / 2 + kTrainGap + (i + 1 < types.size() ? t.lengths[i + 1] / 2 : 0);
    const int k = std::clamp(d / kTrainStep, 0, static_cast<int>(t.path.size()) - 2);
    const Vec2i a = t.path[static_cast<size_t>(k)], b = t.path[static_cast<size_t>(k) + 1];
    const Entity e = spawnUnit(types[i], owner, a, atan2Angle(b.y - a.y, b.x - a.x));
    if (!e.valid()) continue;
    setScriptFlags(e, kScriptNoAi, kScriptNoAi);  // the computer player never gives a railway car orders
    if (nameIdx > 0) setUnitName(e, nameIdx);
    t.cars.push_back(e);
  }
  // Cars that could not be made: their lengths go too, the rest close up.
  if (t.cars.size() != types.size()) return -1;
  trains_.push_back(std::move(t));
  return static_cast<int>(trains_.size() - 1);
}

void Simulation::stopTrains(const std::string& name, bool go) {
  const int32_t idx = name.empty() ? -1 : nameIndex(name);
  for (Train& t : trains_) {
    if (t.state == kTrainDerailed) continue;
    bool named = idx < 0;
    for (Entity c : t.cars)
      if (reg_.alive(c))
        if (const CScripted* sc = reg_.pool<CScripted>().tryGet(c.index); sc && sc->name == idx) named = true;
    if (!named) continue;
    if (go) {
      t.top = kTrainTop;
      t.state = kTrainRunning;
    } else {
      t.top = 0;
    }
  }
}

void Simulation::stepTrains() {
  if (trains_.empty()) return;
  auto& units = reg_.pool<CUnit>();
  for (Train& t : trains_) {
    // Cars lost: a train that still runs derails (unless only stopped wrecks are left).
    bool lostAny = false, engine = false;
    for (size_t i = 0; i < t.cars.size(); ++i) {
      const Entity c = t.cars[i];
      const bool alive = reg_.alive(c) && units.has(c.index) && units.get(c.index).health > 0;
      if (!alive && c.valid()) {
        lostAny = true;
        if (t.speed > kTrainTop / 4 && t.state == kTrainRunning) {
          // The crash: the cars either side of the one that went are hurt, the whole train stops dead.
          for (size_t j : {i - 1, i + 1})
            if (j < t.cars.size() && reg_.alive(t.cars[j]) && units.has(t.cars[j].index))
              damage(t.cars[j].index, types_.get(units.get(t.cars[j].index).type).maxHealth * 40);
          t.state = kTrainDerailed;
          t.speed = 0;
        }
        t.cars[i] = kNullEntity;  // its place in the train stays (the wreck)
      }
      if (alive && types_.get(units.get(c.index).type).model == "locomotive") engine = true;
    }
    (void)lostAny;
    if (t.state == kTrainDerailed || t.state == kTrainStopped) {
      if (t.state == kTrainStopped && t.top > 0 && engine) t.state = kTrainRunning;
      else continue;
    }
    const int32_t want = engine ? t.top : 0;
    // A train gathers way slowly and brakes a little quicker.
    if (tick_ % 3 == 0) {
      if (t.speed < want) ++t.speed;
      else if (t.speed > want) t.speed = std::max(want, t.speed - 2);
    }
    const int32_t pathLen = static_cast<int32_t>(t.path.size() - 1) * kTrainStep;
    // The end of the line: off the map where it leaves it, else to the buffers (braking ahead of them).
    const Vec2i end = t.path.back();
    const bool offMap = end.x < LEPTONS_PER_TILE || end.y < LEPTONS_PER_TILE || end.x > map_.widthLeptons() - LEPTONS_PER_TILE ||
                        end.y > map_.heightLeptons() - LEPTONS_PER_TILE;
    const int32_t stopAt = pathLen - t.lengths.front() / 2 - kTrainStep;
    if (!offMap) {
      const int32_t left = stopAt - t.at;
      // Braking distance at 2 leptons a tick less every 3 ticks: v^2 * 3 / 4.
      if (left <= t.speed * t.speed * 3 / 4 + t.speed) t.speed = std::max(0, std::min(t.speed, left > 0 ? 1 + left / 40 : 0));
    }
    t.at += t.speed;
    if (!offMap && t.at >= stopAt) {
      t.at = stopAt;
      t.speed = 0;
      t.top = 0;
      t.state = kTrainStopped;
    }
    // Lay the cars along the line behind the lead.
    int32_t d = t.at;
    for (size_t i = 0; i < t.cars.size(); ++i) {
      if (i > 0) d -= t.lengths[i - 1] / 2 + kTrainGap + t.lengths[i] / 2;
      const Entity c = t.cars[i];
      if (!c.valid() || !reg_.alive(c)) continue;
      if (d >= pathLen) {  // run off the map: gone (not killed)
        destroyEntity(c.index);
        t.cars[i] = kNullEntity;
        continue;
      }
      const int32_t dd = std::clamp(d, 0, pathLen - 1);
      const int k = dd / kTrainStep, f = dd % kTrainStep;
      const Vec2i a = t.path[static_cast<size_t>(k)], b = t.path[static_cast<size_t>(k) + 1];
      CPosition& p = reg_.get<CPosition>(c);
      p.x = a.x + (b.x - a.x) * f / kTrainStep;
      p.y = a.y + (b.y - a.y) * f / kTrainStep;
      // Facing along the line, over a car's length (smooth through the curves).
      const int k0 = std::clamp((dd - t.lengths[i] / 2) / kTrainStep, 0, static_cast<int>(t.path.size()) - 1);
      const int k1 = std::clamp((dd + t.lengths[i] / 2) / kTrainStep, 0, static_cast<int>(t.path.size()) - 1);
      const Vec2i q0 = t.path[static_cast<size_t>(k0)], q1 = t.path[static_cast<size_t>(k1)];
      if (q0.x != q1.x || q0.y != q1.y) reg_.get<CFacing>(c).angle = atan2Angle(q1.y - q0.y, q1.x - q0.x);
      if (CAnim* an = reg_.tryGet<CAnim>(c)) an->moving = t.speed > 0;
    }
  }
  // Trains with nothing left go.
  std::erase_if(trains_, [&](const Train& t) {
    for (Entity c : t.cars)
      if (c.valid() && reg_.alive(c)) return false;
    return true;
  });
}

}  // namespace pioneer
