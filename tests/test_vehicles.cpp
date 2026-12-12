// 9.29: military vehicles in a mission - owned, capturable (abandoned: the first side whose men walk up takes it)
// or scenery (Map::vehicles: saved with the map, cover and hidden ground like a wreck).
#include <doctest/doctest.h>

#include "pioneer/core/bytes.hpp"
#include "pioneer/map/map_io.hpp"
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
void run(Simulation& sim, int seconds) {
  for (int i = 0; i < seconds * TICKS_PER_SECOND; ++i) sim.tick();
}
void abandon(Simulation& sim, Entity v) {
  Command c;
  c.type = CommandType::SetAbandoned;
  c.player = NEUTRAL_OWNER;
  c.units = {v};
  c.amount = 1;
  sim.queue(c);
  sim.tick();
}
// The first tank in the rules of an army.
uint16_t tankOf(const Rules& R, const char* army) {
  for (const UnitTypeDef& d : R.types.all())
    if (d.faction == army && !d.infantry() && !d.isStructure() && d.turret && d.speed > 0 && d.locomotor == Locomotor::Tracked)
      return static_cast<uint16_t>(R.types.find(d.id));
  FAIL("no tank");
  return 0;
}
}  // namespace

TEST_CASE("vehicles: an abandoned tank neither fires nor is fired at, and the first men to walk up take it") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 5);
  const Entity tank = spawnOne(sim, tankOf(R, "ger"), 0, {30 * T, 30 * T});
  abandon(sim, tank);
  auto& units = sim.registry().pool<CUnit>();
  CHECK(units.get(tank.index).owner == NEUTRAL_OWNER);
  CHECK((sim.scriptFlags(tank) & kScriptCapturable) != 0);
  // Enemy armour close by: nobody shoots, nobody is hurt.
  const Entity t1 = spawnOne(sim, tankOf(R, "rus"), 1, {34 * T, 30 * T});
  const int32_t hp0 = units.get(tank.index).health, hp1 = units.get(t1.index).health;
  run(sim, 8);
  CHECK(units.get(tank.index).health == hp0);
  CHECK(units.get(t1.index).health == hp1);
  CHECK(units.get(tank.index).owner == NEUTRAL_OWNER);  // a tank alone doesn't take it: men must walk up
  // Infantry of both sides within reach: contested, nobody takes it.
  const Entity a = spawnOne(sim, R.t("ger_rifleman"), 0, {31 * T, 30 * T});
  const Entity b = spawnOne(sim, R.t("rus_rifleman"), 1, {29 * T, 31 * T});
  sim.registry().get<CUnit>(a).stance = Stance::HoldFire;
  sim.registry().get<CUnit>(b).stance = Stance::HoldFire;
  run(sim, 2);
  CHECK(units.get(tank.index).owner == NEUTRAL_OWNER);
  // The Soviet man goes: the German takes it, and it fights for his side.
  Command rm;
  rm.type = CommandType::Remove;
  rm.player = NEUTRAL_OWNER;
  rm.units = {b};
  sim.queue(rm);
  bool told = false;
  for (int i = 0; i < 2 * TICKS_PER_SECOND; ++i) {
    sim.tick();
    for (const SimEvent& ev : sim.events()) told = told || (ev.type == EventType::VehicleCaptured && ev.owner == 0);
  }
  CHECK(told);
  CHECK(units.get(tank.index).owner == 0);
  CHECK((sim.scriptFlags(tank) & (kScriptCapturable | kScriptUntargetable)) == 0);
  run(sim, 10);
  CHECK(units.get(t1.index).health < hp1);  // now it shoots (and is shot at)
}

TEST_CASE("vehicles: abandoned and taken back, saved and loaded the same") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 9);
  const Entity tank = spawnOne(sim, tankOf(R, "usa"), 2, {20 * T, 20 * T});
  abandon(sim, tank);
  ByteWriter w;
  sim.saveState(w);
  Map copy = map;
  Simulation loaded(copy, R.types, R.weapons, 1);
  ByteReader r(w.bytes());
  std::string err;
  REQUIRE_MESSAGE(loaded.loadState(r, err), err);
  CHECK(loaded.registry().get<CUnit>(tank).owner == NEUTRAL_OWNER);
  CHECK(loaded.stateHash() == sim.stateHash());
  // Owned again by side 2 (the Mission Maker's "owned" setting).
  Command c;
  c.type = CommandType::SetAbandoned;
  c.player = NEUTRAL_OWNER;
  c.units = {tank};
  c.amount = 0;
  c.count = 2;
  sim.queue(c);
  sim.tick();
  CHECK(sim.registry().get<CUnit>(tank).owner == 2);
  CHECK((sim.scriptFlags(tank) & kScriptCapturable) == 0);
}

TEST_CASE("vehicles: scenery vehicles save with the map, shelter men and hide what is behind them") {
  Rules R;
  Map map(64, 64, 300);
  MapVehicle v;
  v.type = "ger_medium_tank";
  v.x = 30 * T + 128;
  v.y = 30 * T + 128;
  v.yaw = 1024;
  v.turret = 200;
  v.look = 1;
  map.vehicles.push_back(v);
  // Saved and loaded with the map.
  MapFile file;
  std::string err;
  REQUIRE_MESSAGE(decodeMap(encodeMap(map, {}), file, err), err);
  const Map& back = file.map;
  REQUIRE(back.vehicles.size() == 1);
  CHECK(back.vehicles[0].type == "ger_medium_tank");
  CHECK(back.vehicles[0].x == v.x);
  CHECK(back.vehicles[0].yaw == 1024);
  CHECK(back.vehicles[0].turret == 200);
  CHECK(back.vehicles[0].look == 1);
  // Cover and sight, like a wreck.
  Simulation sim(map, R.types, R.weapons, 3);
  sim.tick();
  CHECK(sim.groundCoverAt(30, 30) >= Simulation::kWreckCover);
  CHECK(sim.sightHeightAt(30, 30) >= map.heightAt(30 * T + 128, 30 * T + 128) + Simulation::kWreckHeight);
}
