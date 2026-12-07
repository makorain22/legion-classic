// Towed guns and long-range guns (Milestone 9.22): a towed gun unhitches and
// sets up before it fires and packs up before it moves; guns that reach far
// hold their ground and never go off after what shoots them.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "pioneer/core/bytes.hpp"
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
      "warheads": {"he": {"infantry":100,"soft":100,"light":60,"medium":30,"heavy":20,"structure":50},
                   "bullet": {"infantry":100,"soft":40,"light":30,"medium":6,"heavy":3,"structure":5}},
      "weapons": [
        {"id":"gun","warhead":"he","damage":80,"range":30,"cooldown":45,"accuracy":100},
        {"id":"rifle","warhead":"bullet","damage":14,"range":6,"cooldown":22,"accuracy":100}
      ]})"), err), err);
    REQUIRE_MESSAGE(types.loadJson(nlohmann::json::parse(R"({"units":[
      {"id":"towed","model":"long_tom","speed":12,"turnTicks":2,"radius":90,"health":150,"armor":"soft","sight":32,
       "weapons":["gun"],"towed":{"deploy":4,"pack":3}},
      {"id":"sp","model":"artillery","speed":17,"turnTicks":2,"radius":90,"health":150,"armor":"soft","sight":6,
       "weapons":["gun"]},
      {"id":"man","model":"rifleman","speed":12,"turnTicks":0,"radius":28,"health":100000,"armor":"infantry",
       "sight":8,"locomotor":"foot","weapons":["rifle"]}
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
  return sim.spawnLog().empty() ? kNullEntity : sim.spawnLog().back().entity;
}
void ticks(Simulation& sim, int n) {
  for (int i = 0; i < n; ++i) sim.tick();
}
uint8_t state(Simulation& sim, Entity e) { return sim.registry().get<CDeploy>(e).state; }
}  // namespace

TEST_CASE("towed: the rules read deploy and pack times; nonsense is refused") {
  World w;
  const UnitTypeDef& d = w.types.get(w.t("towed"));
  CHECK(d.towed());
  CHECK(d.deployTicks == 4 * TICKS_PER_SECOND);
  CHECK(d.packTicks == 3 * TICKS_PER_SECOND);
  CHECK_FALSE(w.types.get(w.t("sp")).towed());
  UnitTypeRegistry bad;
  std::string err;
  CHECK_FALSE(bad.loadJson(nlohmann::json::parse(R"({"units":[{"id":"x","model":"m","towed":{"deploy":60}}]})"), err));
  CHECK(err.find("towed") != std::string::npos);
}

TEST_CASE("towed: a gun sets up a second after it stops, fires only set up, and packs up before it moves") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 3);
  const Entity gun = spawn(sim, w.t("towed"), 0, tile(20, 40));
  REQUIRE(gun.valid());
  CHECK(state(sim, gun) == CDeploy::kLimbered);
  CHECK_FALSE(sim.deployed(gun.index));
  // An enemy well within range: nothing fired while it is limbered or setting up.
  const Entity man = spawn(sim, w.t("man"), 1, tile(40, 40));
  const int32_t health = sim.registry().get<CUnit>(man).health;
  ticks(sim, TICKS_PER_SECOND);
  CHECK(state(sim, gun) == CDeploy::kDeploying);
  ticks(sim, 3 * TICKS_PER_SECOND);
  CHECK(state(sim, gun) == CDeploy::kDeploying);
  CHECK(sim.registry().get<CUnit>(man).health == health);
  ticks(sim, TICKS_PER_SECOND + 2);
  CHECK(state(sim, gun) == CDeploy::kDeployed);
  CHECK(sim.deployed(gun.index));
  bool deployedEvent = false;
  ticks(sim, 6 * TICKS_PER_SECOND);
  CHECK(sim.registry().get<CUnit>(man).health < health);  // set up: it fires
  (void)deployedEvent;
  // Told to move: it packs up first, standing still, then goes.
  const Vec2i before{sim.registry().get<CPosition>(gun).x, sim.registry().get<CPosition>(gun).y};
  Command mv;
  mv.type = CommandType::Move;
  mv.player = 0;
  mv.units = {gun};
  mv.target = tile(20, 60);
  sim.queue(mv);
  ticks(sim, 2 * TICKS_PER_SECOND);
  CHECK(state(sim, gun) == CDeploy::kPacking);
  CHECK(sim.registry().get<CPosition>(gun).x == before.x);
  CHECK(sim.registry().get<CPosition>(gun).y == before.y);
  ticks(sim, 3 * TICKS_PER_SECOND);
  CHECK(state(sim, gun) == CDeploy::kLimbered);
  const Vec2i now{sim.registry().get<CPosition>(gun).x, sim.registry().get<CPosition>(gun).y};
  CHECK((now.x != before.x || now.y != before.y));
}

TEST_CASE("long-range guns hold their ground: spawned on Hold, they don't go after what shoots them") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 4);
  const Entity sp = spawn(sim, w.t("sp"), 0, tile(20, 40));
  const Entity man0 = spawn(sim, w.t("man"), 0, tile(20, 50));
  CHECK(sim.registry().get<CUnit>(sp).stance == Stance::HoldGround);
  CHECK(sim.registry().get<CUnit>(man0).stance == Stance::Aggressive);  // ordinary units as before
  CHECK(sim.holdsGround(w.types.get(w.t("sp"))));
  CHECK_FALSE(sim.holdsGround(w.types.get(w.t("man"))));
  // Even put back on Aggressive, it doesn't drive off after an attacker.
  Command st;
  st.type = CommandType::SetStance;
  st.player = 0;
  st.units = {sp};
  st.stance = Stance::Aggressive;
  sim.queue(st);
  const Entity enemy = spawn(sim, w.t("man"), 1, tile(26, 40));  // too close for... anything but a reply
  (void)enemy;
  const Vec2i before{sim.registry().get<CPosition>(sp).x, sim.registry().get<CPosition>(sp).y};
  ticks(sim, 10 * TICKS_PER_SECOND);
  const CPosition& p = sim.registry().get<CPosition>(sp);
  CHECK(std::abs(p.x - before.x) + std::abs(p.y - before.y) < 64);
  CHECK(sim.registry().get<COrder>(sp).type == OrderType::Idle);
}

TEST_CASE("towed: deploy state survives save and load") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 5);
  const Entity gun = spawn(sim, w.t("towed"), 0, tile(30, 30));
  ticks(sim, 7 * TICKS_PER_SECOND);
  REQUIRE(state(sim, gun) == CDeploy::kDeployed);
  ByteWriter bw;
  sim.saveState(bw);
  Simulation twin(w.map, w.types, w.weapons, 5);
  ByteReader r(bw.bytes());
  std::string err;
  REQUIRE_MESSAGE(twin.loadState(r, err), err);
  CHECK(twin.registry().get<CDeploy>(gun).state == CDeploy::kDeployed);
  CHECK(twin.stateHash() == sim.stateHash());
}
