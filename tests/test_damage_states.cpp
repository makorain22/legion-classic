// 9.29: buildings knocked about. A damaged building holds three quarters of its men, a badly damaged one half
// (the rest get out), shelters less; one that falls leaves a ruin that is saved, and building there clears it.
#include <doctest/doctest.h>

#include "pioneer/core/bytes.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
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
constexpr int32_t T = LEPTONS_PER_TILE;

Entity spawnOne(Simulation& sim, uint16_t type, uint8_t owner, Vec2i at) {
  Command c;
  c.type = CommandType::SpawnList;
  c.spawns = {{type, owner, at, 0, -1}};
  sim.queue(c);
  sim.tick();
  return sim.spawnLog().front().entity;
}
std::vector<Entity> spawnMany(Simulation& sim, uint16_t type, uint8_t owner, Vec2i at, int n) {
  Command c;
  c.type = CommandType::SpawnList;
  for (int i = 0; i < n; ++i) c.spawns.push_back({type, owner, {at.x + (i % 10) * 60, at.y + (i / 10) * 60}, 0, -1});
  sim.queue(c);
  sim.tick();
  std::vector<Entity> out;
  for (const auto& r : sim.spawnLog()) out.push_back(r.entity);
  return out;
}
int inside(Simulation& sim, const std::vector<Entity>& men) {
  int n = 0;
  for (Entity m : men) n += sim.registry().alive(m) && sim.registry().has<CGarrisoned>(m);
  return n;
}
}  // namespace

TEST_CASE("damage states: the thresholds") {
  CHECK(Simulation::damageStateFor(100, 100) == 0);
  CHECK(Simulation::damageStateFor(70, 100) == 0);
  CHECK(Simulation::damageStateFor(69, 100) == 1);
  CHECK(Simulation::damageStateFor(35, 100) == 1);
  CHECK(Simulation::damageStateFor(34, 100) == 2);
  CHECK(Simulation::damageStateFor(1, 100) == 2);
  CHECK(Simulation::damageStateFor(5, 0) == 0);
}

TEST_CASE("damage states: a building knocked about holds fewer men, and they get out") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 3);
  const Entity house = spawnOne(sim, R.t("neutral_townhouse"), NEUTRAL_OWNER, {20 * T, 20 * T});
  const int32_t cap = R.types.get(R.t("neutral_townhouse")).garrison;
  const int32_t maxHp = R.types.get(R.t("neutral_townhouse")).maxHealth;
  REQUIRE(cap >= 8);
  std::vector<Entity> men = spawnMany(sim, R.t("rus_rifleman"), 1, {26 * T, 20 * T}, cap);
  Command occ;
  occ.type = CommandType::Occupy;
  occ.player = 1;
  occ.units = men;
  occ.targetUnit = house;
  sim.queue(occ);
  for (int i = 0; i < 20 * 20; ++i) sim.tick();
  REQUIRE(inside(sim, men) == cap);
  CHECK(sim.garrisonRoom(house) == cap);
  CHECK(sim.damageState(house) == 0);
  const int32_t shelterIntact = 100;  // (read through damage below)
  (void)shelterIntact;

  // Damaged: three quarters of the room; the last men in get out at the door.
  auto& units = sim.registry().pool<CUnit>();
  sim.debugDamage(house, (units.get(house.index).health - maxHp * 60 / 100) * 100);
  sim.tick();
  CHECK(sim.damageState(house) == 1);
  CHECK(sim.garrisonRoom(house) == (cap * 3 + 3) / 4);
  CHECK(inside(sim, men) == (cap * 3 + 3) / 4);
  // Nobody new gets into a full, damaged building.
  CHECK_FALSE(sim.canGarrison(men.back(), house));

  // Badly damaged: half.
  sim.debugDamage(house, (units.get(house.index).health - maxHp * 20 / 100) * 100);
  sim.tick();
  CHECK(sim.damageState(house) == 2);
  CHECK(sim.garrisonRoom(house) == (cap + 1) / 2);
  CHECK(inside(sim, men) == (cap + 1) / 2);
  // The men out are standing, alive, not stuck in the building.
  int outAlive = 0;
  for (Entity m : men) outAlive += sim.registry().alive(m) && !sim.registry().has<CGarrisoned>(m);
  CHECK(outAlive == cap - (cap + 1) / 2);
}

TEST_CASE("damage states: walls with holes shelter the men inside less") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 5);
  const Entity house = spawnOne(sim, R.t("neutral_townhouse"), NEUTRAL_OWNER, {20 * T, 20 * T});
  std::vector<Entity> men = spawnMany(sim, R.t("rus_rifleman"), 1, {26 * T, 20 * T}, 2);
  Command occ;
  occ.type = CommandType::Occupy;
  occ.player = 1;
  occ.units = men;
  occ.targetUnit = house;
  sim.queue(occ);
  for (int i = 0; i < 20 * 20; ++i) sim.tick();
  REQUIRE(inside(sim, men) == 2);
  auto& units = sim.registry().pool<CUnit>();
  const int32_t a0 = units.get(men[0].index).health;
  sim.debugDamage(men[0], 2000);
  const int32_t lostIntact = a0 - units.get(men[0].index).health;
  sim.debugDamage(house, (units.get(house.index).health - R.types.get(R.t("neutral_townhouse")).maxHealth / 5) * 100);
  sim.tick();
  REQUIRE(sim.damageState(house) == 2);
  REQUIRE(inside(sim, men) >= 1);
  const Entity in = sim.registry().has<CGarrisoned>(men[1]) ? men[1] : men[0];
  const int32_t b0 = units.get(in.index).health;
  sim.debugDamage(in, 2000);
  const int32_t lostBroken = b0 - units.get(in.index).health;
  CHECK(lostBroken > lostIntact);
}

TEST_CASE("damage states: a fallen building leaves a ruin; it is saved, and building there clears it") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 7);
  const Entity house = spawnOne(sim, R.t("neutral_townhouse"), NEUTRAL_OWNER, {20 * T, 20 * T});
  const Entity bags = spawnOne(sim, R.t("ger_sandbags"), 0, {40 * T + 128, 40 * T + 128});
  REQUIRE(sim.ruins().empty());
  sim.debugDamage(house, 100000000);
  sim.debugDamage(bags, 100000000);
  sim.tick();
  CHECK_FALSE(sim.registry().alive(house));
  CHECK_FALSE(sim.registry().alive(bags));
  REQUIRE(sim.ruins().size() == 1);  // field works just go
  const Simulation::Ruin ruin = sim.ruins().front();
  CHECK(ruin.type == R.t("neutral_townhouse"));
  CHECK(ruin.x == 20 * T);

  // Saved and loaded, the same.
  ByteWriter w;
  sim.saveState(w);
  Map copy = map;
  Simulation loaded(copy, R.types, R.weapons, 99);
  ByteReader r(w.bytes());
  std::string err;
  REQUIRE_MESSAGE(loaded.loadState(r, err), err);
  REQUIRE(loaded.ruins().size() == 1);
  CHECK(loaded.ruins().front().tx == ruin.tx);
  CHECK(loaded.ruins().front().ty == ruin.ty);
  CHECK(loaded.stateHash() == sim.stateHash());

  // Something built on the spot clears the ruin away.
  spawnOne(sim, R.t("neutral_townhouse"), NEUTRAL_OWNER, {20 * T, 20 * T});
  CHECK(sim.ruins().empty());
}
