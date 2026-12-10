// Cover (Milestone 9.22): the ground gives cover (woods, their edge, rocks,
// logs, fences), vehicles get half of it hull-down, and idle units in a fight
// step to the best cover close by.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
constexpr int32_t T = 256;
struct World {
  Map map{64, 64, 300};
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  World() {
    std::string err;
    REQUIRE_MESSAGE(weapons.loadJson(nlohmann::json::parse(R"({
      "warheads": {"bullet": {"infantry":100,"soft":100,"light":100,"medium":100,"heavy":100,"structure":5}},
      "weapons": [{"id":"rifle","warhead":"bullet","damage":10,"range":8,"cooldown":20,"accuracy":100}]})"), err), err);
    REQUIRE_MESSAGE(types.loadJson(nlohmann::json::parse(R"({"units":[
      {"id":"man","model":"rifleman","speed":14,"turnTicks":0,"radius":28,"health":100000,"armor":"infantry",
       "sight":9,"locomotor":"foot","weapons":["rifle"]},
      {"id":"dummy","model":"rifleman","speed":14,"turnTicks":0,"radius":28,"health":100000,"armor":"infantry",
       "sight":9,"locomotor":"foot"},
      {"id":"car","model":"scoutcar","speed":20,"turnTicks":1,"radius":60,"health":100000,"armor":"soft","sight":8}
    ]})"), err), err);
    REQUIRE(types.resolveWeapons(weapons, err));
    REQUIRE(types.resolveLinks(err));
  }
  int t(const char* id) const {
    const int i = types.find(id);
    REQUIRE(i >= 0);
    return i;
  }
  // A wood of pines on tiles [x0, x1) x [y0, y1).
  void wood(int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; ++y)
      for (int x = x0; x < x1; ++x) map.props().push_back({PropKind::Pine, 0, x * T + 128, y * T + 128});
  }
};
Vec2i tile(int x, int y) { return {x * T + 128, y * T + 128}; }
Entity spawn(Simulation& sim, int type, uint8_t owner, Vec2i at) {
  Command c;
  c.type = CommandType::SpawnList;
  c.spawns = {{static_cast<uint16_t>(type), owner, at, 0, -1}};
  sim.queue(c);
  sim.tick();
  return sim.spawnLog().back().entity;
}
}  // namespace

TEST_CASE("cover: the ground gives it - deep in a wood, more at its edge, rocks best; open ground none") {
  World w;
  w.wood(30, 20, 40, 30);
  w.map.props().push_back({PropKind::Rock, 0, 10 * T + 128, 10 * T + 128});
  w.map.props().push_back({PropKind::Fence, 0, 12 * T + 128, 10 * T + 128});
  Simulation sim(w.map, w.types, w.weapons, 1);
  sim.tick();
  CHECK(sim.groundCoverAt(35, 25) == 25);  // deep inside
  CHECK(sim.groundCoverAt(30, 25) == 35);  // the edge
  CHECK(sim.groundCoverAt(10, 10) == 35);  // a rock
  CHECK(sim.groundCoverAt(12, 10) == 20);  // a fence
  CHECK(sim.groundCoverAt(20, 20) == 0);
  CHECK(sim.coverAt(30, 25) == 35);
}

TEST_CASE("cover: a man at a wood's edge takes less from the same fire than one in the open; a car half as much less") {
  World w;
  w.wood(30, 20, 40, 30);
  Simulation sim(w.map, w.types, w.weapons, 2);
  // Four targets, each with its own rifleman six tiles to the west, all holding their ground.
  const Entity inWood = spawn(sim, w.t("dummy"), 1, tile(30, 22));
  const Entity inOpen = spawn(sim, w.t("dummy"), 1, tile(30, 40));
  const Entity carWood = spawn(sim, w.t("car"), 1, tile(30, 27));
  const Entity carOpen = spawn(sim, w.t("car"), 1, tile(30, 46));
  std::vector<Entity> shooters;
  for (int y : {22, 40, 27, 46}) shooters.push_back(spawn(sim, w.t("man"), 0, tile(24, y)));
  Command st;
  st.type = CommandType::SetStance;
  st.player = 0;
  st.units = shooters;
  st.stance = Stance::HoldGround;
  sim.queue(st);
  for (int i = 0; i < 20 * TICKS_PER_SECOND; ++i) sim.tick();
  auto lost = [&](Entity e) { return 100000 - sim.registry().get<CUnit>(e).health; };
  const int32_t a = lost(inOpen), b = lost(inWood), c = lost(carOpen), d = lost(carWood);
  CAPTURE(a);
  CAPTURE(b);
  CAPTURE(c);
  CAPTURE(d);
  REQUIRE(a > 0);
  REQUIRE(c > 0);
  CHECK(b * 100 <= a * 70);  // 35 % cover at the edge
  CHECK(d < c);
  CHECK(d * 100 > c * 70);   // a car gets about half that
}

TEST_CASE("cover: men shot at in the open beside a wood step into its edge; on Hold they stay") {
  World w;
  w.wood(30, 20, 40, 30);
  for (int hold = 0; hold < 2; ++hold) {
    CAPTURE(hold);
    Simulation sim(w.map, w.types, w.weapons, 3);
    const Entity man = spawn(sim, w.t("man"), 0, tile(28, 25));  // two tiles out from the edge
    spawn(sim, w.t("man"), 1, tile(21, 25));                     // an enemy in rifle range
    if (hold) {
      Command st;
      st.type = CommandType::SetStance;
      st.player = 0;
      st.units = {man};
      st.stance = Stance::HoldGround;
      sim.queue(st);
    }
    for (int i = 0; i < 8 * TICKS_PER_SECOND; ++i) sim.tick();
    const CPosition& p = sim.registry().get<CPosition>(man);
    const int cover = sim.coverAt(p.x >> 8, p.y >> 8);
    if (hold) CHECK(cover == 0);
    else CHECK(cover >= 25);
  }
}

// --- The battle's own cover (9.22): craters, wrecks, reverse slopes -------------------------------
namespace {
struct Battlefield {
  Map map{64, 64, 300};
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  Battlefield() {
    std::string err;
    REQUIRE_MESSAGE(weapons.loadJson(nlohmann::json::parse(R"({
      "warheads": {"bullet": {"infantry":100,"soft":100,"light":100,"medium":100,"heavy":100,"structure":5},
                   "he": {"infantry":100,"soft":100,"light":80,"medium":40,"heavy":25,"structure":60}},
      "weapons": [{"id":"rifle","warhead":"bullet","damage":10,"range":12,"cooldown":20,"accuracy":100},
                  {"id":"shell","warhead":"he","damage":200,"range":40,"cooldown":60,"projectile":"shell","splash":1.0},
                  {"id":"mortar","warhead":"he","damage":50,"range":9,"cooldown":60,"projectile":"shell","splash":0.5}]})"), err), err);
    REQUIRE_MESSAGE(types.loadJson(nlohmann::json::parse(R"({"units":[
      {"id":"man","model":"rifleman","speed":14,"turnTicks":0,"radius":28,"health":100000,"armor":"infantry",
       "sight":14,"locomotor":"foot","weapons":["rifle"]},
      {"id":"dummy","model":"rifleman","speed":14,"turnTicks":0,"radius":28,"health":100000,"armor":"infantry",
       "sight":9,"locomotor":"foot"},
      {"id":"tank","model":"tank","speed":20,"turnTicks":1,"radius":90,"health":1000,"armor":"medium","sight":8}
    ]})"), err), err);
    REQUIRE(types.resolveWeapons(weapons, err));
    REQUIRE(types.resolveLinks(err));
  }
};
void strike(Simulation& sim, const WeaponRegistry& weapons, const char* weapon, Vec2i at) {
  Command c;
  c.type = CommandType::Strike;
  c.player = 0;
  c.weapon = static_cast<uint16_t>(weapons.find(weapon));
  c.count = 1;
  c.radius = 0;
  c.target = at;
  sim.queue(c);
  for (int i = 0; i < 6 * TICKS_PER_SECOND; ++i) sim.tick();
}
}  // namespace

TEST_CASE("cover: heavy shells leave craters men can use; light ones don't") {
  Battlefield w;
  Simulation sim(w.map, w.types, w.weapons, 3);
  sim.tick();
  strike(sim, w.weapons, "shell", tile(20, 20));
  strike(sim, w.weapons, "mortar", tile(40, 40));
  CHECK(sim.battleCoverAt(20, 20) == Simulation::kCraterCover);
  CHECK(sim.coverAt(20, 20) == Simulation::kCraterCover);
  CHECK(sim.battleCoverAt(40, 40) == 0);
  // A crater stays for the whole battle, and through a save.
  for (int i = 0; i < 60 * TICKS_PER_SECOND; ++i) sim.tick();
  CHECK(sim.battleCoverAt(20, 20) == Simulation::kCraterCover);
  ByteWriter bw;
  sim.saveState(bw);
  Simulation copy(w.map, w.types, w.weapons, 3);
  ByteReader br(bw.bytes());
  std::string err;
  REQUIRE_MESSAGE(copy.loadState(br, err), err);
  copy.tick();
  CHECK(copy.battleCoverAt(20, 20) == Simulation::kCraterCover);
}

TEST_CASE("cover: a knocked-out tank is cover while its wreck stands, then not") {
  Battlefield w;
  Simulation sim(w.map, w.types, w.weapons, 4);
  const Entity tank = spawn(sim, w.types.find("tank"), 1, tile(30, 30));
  Command k;
  k.type = CommandType::Kill;
  k.units = {tank};
  sim.queue(k);
  for (int i = 0; i < 3; ++i) sim.tick();
  CHECK(sim.battleCoverAt(30, 30) == Simulation::kWreckCover);
  for (uint32_t i = 0; i < Simulation::kWreckTicks + TICKS_PER_SECOND * 2; ++i) sim.tick();
  CHECK(sim.battleCoverAt(30, 30) == 0);
}

TEST_CASE("cover: behind a fold in the ground from the shooter takes less fire (reverse slope)") {
  Battlefield w;
  // A ridge along x = 30..31 (corners raised 40 height units), flat either side.
  for (int cy = 0; cy <= 64; ++cy)
    for (int cx = 30; cx <= 31; ++cx) w.map.setCorner(cx, cy, 340);
  w.map.recomputeInfo();
  Simulation sim(w.map, w.types, w.weapons, 5);
  sim.tick();
  // A target one tile behind the ridge, the shooter eight tiles in front of it; the same on open ground.
  CHECK(sim.reverseSlopePercent(tile(32, 20), tile(24, 20)) < 100);
  CHECK(sim.reverseSlopePercent(tile(20, 50), tile(12, 50)) == 100);  // flat
  CHECK(sim.reverseSlopePercent(tile(24, 20), tile(32, 20)) == 100);  // the shooter is the one behind the crest
  CHECK(sim.reverseSlopePercent(tile(32, 20), tile(30, 20)) == 100);  // point blank
  CHECK(sim.reverseSlopePercent(tile(32, 20), tile(5, 20)) == 100);   // too far: indirect fire
}
