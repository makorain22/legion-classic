// The engine side of the Commonwealth and France (Milestone 9.17): flame
// weapons that burn men out of cover, armoured carriers that shelter the
// infantry beside them, night-trained men who see further in the dark, and
// the doctrine's night attacks.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "pioneer/sim/factions.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
constexpr int32_t T = 256;
struct World {
  Map map{96, 96, 300};
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  World() {
    std::string err;
    REQUIRE_MESSAGE(weapons.loadJson(nlohmann::json::parse(R"({
      "warheads": {"bullet": {"infantry":100,"light":30,"medium":6,"heavy":3,"structure":5},
                   "flame": {"infantry":100,"light":20,"medium":8,"heavy":5,"structure":60}},
      "weapons": [
        {"id":"rifle","warhead":"bullet","damage":14,"range":5,"cooldown":22,"accuracy":100},
        {"id":"jet","warhead":"flame","damage":40,"range":4,"cooldown":12,"projectile":"shell","speed":120,
         "splash":0.5,"muzzle":0,"flame":true},
        {"id":"jet_plain","base":"jet","flame":false}
      ]})"), err), err);
    REQUIRE_MESSAGE(types.loadJson(nlohmann::json::parse(R"({"units":[
      {"id":"target","model":"rifleman","speed":12,"turnTicks":0,"radius":40,"health":100000,"armor":"infantry",
       "sight":6,"locomotor":"foot"},
      {"id":"flamer","model":"wasp","speed":20,"turnTicks":1,"radius":80,"health":100000,"armor":"light","sight":7,
       "weapons":["jet"],"turret":{"turnTicks":1}},
      {"id":"flamer_plain","base":"flamer","weapons":["jet_plain"]},
      {"id":"rifle","model":"rifleman","speed":12,"turnTicks":0,"radius":40,"health":100000,"armor":"infantry",
       "sight":8,"weapons":["rifle"],"locomotor":"foot"},
      {"id":"carrier","model":"kangaroo","speed":20,"turnTicks":2,"radius":90,"health":100000,"armor":"medium",
       "sight":6,"escort":{"radius":2,"cover":35},"targetable":false},
      {"id":"watcher","model":"rifleman","speed":12,"turnTicks":0,"radius":40,"health":100,"armor":"infantry",
       "sight":8,"locomotor":"foot"},
      {"id":"night_watcher","base":"watcher","nightSight":60},
      {"id":"sandbags","model":"sandbags","armor":"structure","footprint":[1,1],"health":100000,"category":"fortification",
       "blocks":[],"coverAround":50,"autoTarget":false,"targetable":false}
    ]})"), err), err);
    REQUIRE(types.resolveWeapons(weapons, err));
    REQUIRE(types.resolveLinks(err));
  }
  int t(const char* id) const {
    const int i = types.find(id);
    REQUIRE(i >= 0);
    return i;
  }
};

Vec2i tile(int x, int y) { return {x * T + 128, y * T + 128}; }
Entity spawn(Simulation& sim, int type, uint8_t owner, Vec2i at) {
  Command c;
  c.type = CommandType::SpawnList;
  c.spawns = {{static_cast<uint16_t>(type), owner, at, 0, -1}};
  sim.queue(c);
  sim.tick();
  return sim.spawnLog().empty() ? kNullEntity : sim.spawnLog().front().entity;
}
int32_t healthOf(Simulation& sim, Entity e) { return sim.registry().pool<CUnit>().get(e.index).health; }

// Hit points a man beside sandbags loses to `shooter` in ten seconds, with or
// without a friendly carrier next to him.
int32_t lost(World& w, const char* shooter, bool sandbags, bool carrier) {
  Simulation sim(w.map, w.types, w.weapons, 5);
  if (sandbags) spawn(sim, w.t("sandbags"), 1, tile(30, 30));
  if (carrier) spawn(sim, w.t("carrier"), 1, tile(31, 29));
  const Entity man = spawn(sim, w.t("target"), 1, tile(31, 30));
  spawn(sim, w.t(shooter), 0, tile(33, 30));
  const int32_t before = healthOf(sim, man);
  for (int i = 0; i < 15 * 10; ++i) sim.tick();
  return before - healthOf(sim, man);
}
}  // namespace

TEST_CASE("a flamethrower burns men out of cover: sandbags halve a plain round, not burning fuel") {
  World w;
  CHECK(w.weapons.get(w.weapons.find("jet")).flame);
  CHECK_FALSE(w.weapons.get(w.weapons.find("jet_plain")).flame);
  const int32_t flameOpen = lost(w, "flamer", false, false), flameCover = lost(w, "flamer", true, false);
  const int32_t plainOpen = lost(w, "flamer_plain", false, false), plainCover = lost(w, "flamer_plain", true, false);
  REQUIRE(flameOpen > 0);
  REQUIRE(plainOpen > 0);
  CHECK(plainCover * 10 < plainOpen * 7);   // the sandbags work against an ordinary round...
  CHECK(flameCover * 10 > flameOpen * 9);   // ...and not against fire
}

TEST_CASE("an armoured carrier shelters friendly infantry beside it") {
  World w;
  CHECK(w.types.get(w.t("carrier")).escortCover == 35);
  CHECK(w.types.get(w.t("carrier")).escortRadius == 2 * T);
  CHECK(w.types.escortReach() == 2 * T);
  const int32_t alone = lost(w, "rifle", false, false), escorted = lost(w, "rifle", false, true);
  REQUIRE(alone > 0);
  CHECK(escorted * 100 < alone * 75);  // about a third less
  CHECK(escorted * 100 > alone * 55);
}

TEST_CASE("night-trained men keep part of the sight the dark takes away") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 9);
  spawn(sim, w.t("watcher"), 0, tile(20, 20));
  spawn(sim, w.t("night_watcher"), 1, tile(60, 20));
  Command c;
  c.type = CommandType::SetVisionRules;
  c.count = Simulation::VisionRules::kWeatherSight;
  c.amount = 100;
  sim.queue(c);
  sim.tick();
  // By day both see eight tiles.
  for (int i = 0; i < 60; ++i) sim.tick();
  CHECK(sim.vision().visible(0, 27, 20));
  CHECK(sim.vision().visible(1, 67, 20));
  // At night (55 %) the ordinary man sees four; the night-trained one 55 + 45 * 60 % = 82 %: six.
  sim.setTimeOfDay(23 * 3600, 0);
  for (int i = 0; i < 60; ++i) sim.tick();
  CHECK(sim.vision().visible(0, 24, 20));
  CHECK_FALSE(sim.vision().visible(0, 26, 20));
  CHECK(sim.vision().visible(1, 66, 20));
  CHECK_FALSE(sim.vision().visible(1, 68, 20));
}

TEST_CASE("escorts, night sight and the night doctrine are checked when the rules load") {
  UnitTypeRegistry types;
  std::string err;
  CHECK_FALSE(types.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"c","model":"kangaroo","speed":20,"radius":90,"health":100,"escort":{"radius":9,"cover":30}}]})"), err));
  CHECK(err.find("escort") != std::string::npos);
  UnitTypeRegistry ok;
  REQUIRE(ok.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"m","model":"rifleman","speed":10,"radius":28,"health":100,"locomotor":"foot","nightSight":250}]})"), err));
  CHECK(ok.get(0).nightSight == 100);  // clamped to 0..100
  FactionRegistry f;
  CHECK_FALSE(f.loadJson(nlohmann::json::parse(R"({"factions":[{"id":"x","name":"X","doctrine":{"night":5}}]})"), err));
  REQUIRE(f.loadJson(nlohmann::json::parse(R"({"factions":[{"id":"x","name":"X","doctrine":{"night":2}}]})"), err));
  CHECK(f.doctrineOf("x").night == 2);
  CHECK(f.doctrineOf("nobody").night == 0);
}
