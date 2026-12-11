// 9.25 sight, cover and artillery; 9.26 infantry and lorries.
#include <doctest/doctest.h>

#include "pioneer/map/map.hpp"
#include "pioneer/sim/simulation.hpp"
#include "pioneer/sim/vision.hpp"

using namespace pioneer;

namespace {
constexpr int T = 256;
Vec2i tc(int x, int y) { return {x * T + 128, y * T + 128}; }

struct Rules {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  Rules() {
    std::string err;
    const std::string dir = LEGION_RULES_DIR;
    REQUIRE(weapons.loadFile(dir + "weapons.json", err));
    REQUIRE(types.loadFile(dir + "units.json", err));
    REQUIRE(types.loadFile(dir + "buildings.json", err));
    REQUIRE(types.loadFactionsFile(dir + "factions.json", err));
    REQUIRE(types.resolveWeapons(weapons, err));
    REQUIRE(types.resolveLinks(err));
  }
  uint16_t t(const char* id) const {
    const int i = types.find(id);
    REQUIRE(i >= 0);
    return static_cast<uint16_t>(i);
  }
};
const Rules& R() {
  static Rules r;
  return r;
}

std::vector<Entity> put(Simulation& sim, const char* id, uint8_t owner, Vec2i at, int n = 1) {
  Command c;
  c.type = CommandType::SpawnList;
  for (int i = 0; i < n; ++i) c.spawns.push_back({R().t(id), owner, {at.x + (i % 3) * 160, at.y + (i / 3) * 160}, 0, -1});
  sim.queue(c);
  sim.tick();
  std::vector<Entity> out;
  for (const SpawnRecord& s : sim.spawnLog()) out.push_back(s.entity);
  return out;
}
void run(Simulation& sim, int ticks) {
  for (int i = 0; i < ticks; ++i) sim.tick();
}
void openSight(Simulation& sim) {
  Command c;
  c.type = CommandType::SetVisionRules;
  c.count = Simulation::VisionRules::kOpenSight;
  c.amount = 100;
  sim.queue(c);
}
}  // namespace

TEST_CASE("line of sight: a house hides the street behind it; nobody shoots through it (9.25)") {
  Map map(64, 32, 100);
  Simulation sim(map, R().types, R().weapons, 1);
  put(sim, "neutral_townhouse", NEUTRAL_OWNER, tc(24, 16));
  const Entity a = put(sim, "ger_rifleman", 0, tc(20, 16)).front();
  const Entity b = put(sim, "rus_rifleman", 1, tc(27, 16)).front();
  run(sim, 8);
  CHECK(sim.sightHeightAt(24, 16) > sim.sightHeightAt(20, 16) + 60);  // the house stands a storey and a roof high
  CHECK_FALSE(sim.lineOfFire(a.index, b.index));
  CHECK_FALSE(sim.unitVisibleTo(0, b.index));  // a chip, not a man
  const int32_t health = sim.registry().get<CUnit>(b).health;
  run(sim, 15 * 6);
  CHECK(sim.registry().get<CUnit>(b).health == health);
  // With nothing hiding anything (the console's "los 0") they see each other and the fight starts.
  openSight(sim);
  run(sim, 8);
  CHECK(sim.lineOfFire(a.index, b.index));
  CHECK(sim.unitVisibleTo(0, b.index));
}

TEST_CASE("line of sight: men in a church tower see over the roofs; the open field is seen from the ground") {
  Map map(64, 32, 100);
  Simulation sim(map, R().types, R().weapons, 2);
  const Entity church = put(sim, "neutral_church", NEUTRAL_OWNER, tc(20, 16)).front();
  put(sim, "neutral_shed", NEUTRAL_OWNER, tc(23, 16));
  const Entity man = put(sim, "ger_rifleman", 0, tc(17, 16)).front();
  run(sim, 4);
  const int32_t eyeOutside = sim.eyeOf(man.index);
  CHECK_FALSE(sim.vision().visible(0, 24, 16));  // behind the church and the shed
  Command occ;
  occ.type = CommandType::Occupy;
  occ.player = 0;
  occ.units = {man};
  occ.targetUnit = church;
  sim.queue(occ);
  run(sim, 15 * 8);
  REQUIRE(sim.registry().has<CGarrisoned>(man));
  CHECK(sim.eyeOf(man.index) > eyeOutside + 100);  // up at the top of the church
  // Over the shed: the ground just beyond it is in sight from the church.
  CHECK(sim.vision().visible(0, 24, 16));
}

TEST_CASE("woods thin sight: rays lose reach in a wood instead of stopping dead") {
  Vision v;
  v.resize(64, 16);
  for (int y = 0; y < 16; ++y)
    for (int x = 10; x < 20; ++x) v.groundData()[static_cast<size_t>(y) * 64 + x] |= Vision::kWood;
  std::vector<int32_t> h(64 * 16, 100);
  v.prepare(20);
  v.begin();
  v.stampSight(0, 5, 8, 20, Vision::kVisible | Vision::kExplored, h.data(), 124, 24, 1);
  CHECK(v.visible(0, 12, 8));        // into the wood
  CHECK_FALSE(v.visible(0, 24, 8));  // a 20-tile look through ten tiles of trees (half a tile each) falls short
  v.begin();
  v.stampSight(0, 5, 8, 20, Vision::kVisible | Vision::kExplored, h.data(), 124, 24, 0);
  CHECK(v.visible(0, 24, 8));        // without the cost it would
}

TEST_CASE("a unit told to attack something behind a house steps out to get a clear shot (9.25)") {
  Map map(64, 32, 100);
  Simulation sim(map, R().types, R().weapons, 3);
  put(sim, "neutral_townhouse", NEUTRAL_OWNER, tc(24, 16));
  const Entity a = put(sim, "ger_rifleman", 0, tc(20, 16)).front();
  const Entity b = put(sim, "rus_rifleman", 1, tc(27, 16)).front();
  Command hold;
  hold.type = CommandType::SetStance;
  hold.units = {b};
  hold.stance = Stance::HoldFire;
  sim.queue(hold);
  // Revealed to the attacker so he may be ordered to attack it.
  Command scout;
  scout.type = CommandType::SpawnList;
  scout.spawns = {{R().t("ger_rifleman"), 0, tc(29, 20), 0, -1}};
  sim.queue(scout);
  run(sim, 8);
  REQUIRE(sim.unitVisibleTo(0, b.index));
  REQUIRE_FALSE(sim.lineOfFire(a.index, b.index));
  Command atk;
  atk.type = CommandType::Attack;
  atk.player = 0;
  atk.units = {a};
  atk.targetUnit = b;
  sim.queue(atk);
  bool clear = false;
  for (int i = 0; i < 15 * 15 && !clear; ++i) {
    sim.tick();
    clear = sim.registry().alive(a) && sim.registry().alive(b) && sim.lineOfFire(a.index, b.index);
  }
  CHECK(clear);
}

TEST_CASE("artillery: shells fly for a while, land where they were aimed and hit friend and foe there (9.25)") {
  const WeaponDef& how = R().weapons.get(R().weapons.find("howitzer_105"));
  CHECK(how.arc);
  CHECK(how.indirect());
  CHECK(how.range >= 38 * T);  // 40 % further than before
  CHECK(R().weapons.get(R().weapons.find("knee_mortar")).indirect());  // a mortar needs no line of fire either
  Map map(96, 32, 100);
  Simulation sim(map, R().types, R().weapons, 4);
  const Entity gun = put(sim, "usa_artillery", 0, tc(10, 16)).front();
  Command fire;
  fire.type = CommandType::AttackGround;
  fire.player = 0;
  fire.units = {gun};
  fire.target = tc(40, 16);
  sim.queue(fire);
  int longest = 0, flying = 0;
  bool landed = false;
  for (int i = 0; i < 15 * 30; ++i) {
    sim.tick();
    const int n = static_cast<int>(sim.registry().pool<CProjectile>().size());
    flying = n ? flying + 1 : 0;
    longest = std::max(longest, flying);
    for (const SimEvent& ev : sim.events())
      if (ev.type == EventType::Impact) {
        landed = true;
        CHECK(distance(ev.at.x - tc(40, 16).x, ev.at.y - tc(40, 16).y) < 6u * T);
      }
  }
  CHECK(landed);
  CHECK(longest >= 15 * 2);  // in the air for seconds, not a tick
}

TEST_CASE("roads are quicker than the field, wheels most (9.26)") {
  Map map(32, 32, 100);
  for (int sy = 0; sy < 64; ++sy)
    for (int sx = 20; sx < 28; ++sx) map.paint(sx, sy, Layer::Road, 255);
  map.recomputeInfo();
  CHECK(map.info(12, 10).road);
  CHECK_FALSE(map.info(2, 10).road);
  CHECK(map.speedPercent(12, 10, Locomotor::Wheeled) > 100);
  CHECK(map.speedPercent(12, 10, Locomotor::Wheeled) > map.speedPercent(12, 10, Locomotor::Foot));
  CHECK(map.speedPercent(2, 10, Locomotor::Wheeled) <= 100);
}

TEST_CASE("lorries: a squad on a long march rides, gets down near the enemy, and can be kept on foot (9.26)") {
  Map map(128, 32, 100);
  Simulation sim(map, R().types, R().weapons, 5);
  const std::vector<Entity> men = put(sim, "ger_rifleman", 0, tc(6, 16), 6);
  REQUIRE(men.size() == 6);
  Command mv;
  mv.type = CommandType::Move;
  mv.player = 0;
  mv.units = men;
  mv.target = tc(100, 16);
  sim.queue(mv);
  run(sim, 15 * 2);
  int riding = 0;
  for (Entity e : men) riding += sim.mounted(e.index);
  CHECK(riding == 6);
  // Faster than on foot: about three times.
  const int32_t x0 = sim.registry().get<CPosition>(men[0]).x;
  run(sim, 15 * 4);
  const int32_t moved = sim.registry().get<CPosition>(men[0]).x - x0;
  CHECK(moved > R().types.get(R().t("ger_rifleman")).speed * 15 * 4 * 2);
  // An enemy ahead: everybody down.
  put(sim, "rus_rifleman", 1, tc(sim.registry().get<CPosition>(men[0]).x / T + 10, 16));
  run(sim, 15 * 2);
  riding = 0;
  for (Entity e : men)
    if (sim.registry().alive(e)) riding += sim.mounted(e.index);
  CHECK(riding == 0);
  // Saved and loaded: the same from there on.
  {
    ByteWriter w;
    sim.saveState(w);
    Map copy = map;
    Simulation loaded(copy, R().types, R().weapons, 9);
    ByteReader r(w.bytes());
    std::string err;
    REQUIRE_MESSAGE(loaded.loadState(r, err), err);
    for (int i = 0; i < 60; ++i) {
      sim.tick();
      loaded.tick();
    }
    CHECK(loaded.stateHash() == sim.stateHash());
  }
  // Told to walk: they keep to their feet on a long march.
  Map map2(128, 32, 100);
  Simulation sim2(map2, R().types, R().weapons, 6);
  const std::vector<Entity> walkers = put(sim2, "ger_rifleman", 0, tc(6, 16), 3);
  Command walk;
  walk.type = CommandType::SetMounted;
  walk.player = 0;
  walk.units = walkers;
  walk.amount = 0;
  sim2.queue(walk);
  Command mv2 = mv;
  mv2.units = walkers;
  sim2.queue(mv2);
  run(sim2, 15 * 3);
  for (Entity e : walkers) CHECK_FALSE(sim2.mounted(e.index));
}

TEST_CASE("infantry left in the plain block move in a wedge across the open, a file along a road (9.26)") {
  Map map(64, 64, 100);
  for (int sy = 0; sy < 128; ++sy)
    for (int sx = 60; sx < 66; ++sx) map.paint(sx, sy, Layer::Road, 255);
  map.recomputeInfo();
  Simulation sim(map, R().types, R().weapons, 7);
  auto shapeAfter = [&](const std::vector<Entity>& units, Vec2i to) {
    Command mv;
    mv.type = CommandType::Move;
    mv.player = 0;
    mv.units = units;
    mv.target = to;
    sim.queue(mv);
    sim.tick();
    const CFormationMember* fm = sim.registry().pool<CFormationMember>().tryGet(units.front().index);
    REQUIRE(fm);
    REQUIRE(fm->formation.valid());
    return static_cast<Formation>(sim.registry().get<CFormation>(fm->formation).shape);
  };
  const std::vector<Entity> men = put(sim, "ger_rifleman", 0, tc(10, 50), 5);
  CHECK(shapeAfter(men, tc(10, 10)) == Formation::Wedge);  // across the open
  const std::vector<Entity> road = put(sim, "ger_rifleman", 0, tc(31, 60), 5);
  CHECK(shapeAfter(road, tc(31, 5)) == Formation::Column);  // up the road
  std::vector<Entity> mixed = put(sim, "ger_rifleman", 0, tc(50, 50), 4);
  mixed.push_back(put(sim, "ger_medium_tank", 0, tc(54, 50)).front());
  CHECK(shapeAfter(mixed, tc(50, 10)) == Formation::Box);  // vehicles with them: as chosen
}
