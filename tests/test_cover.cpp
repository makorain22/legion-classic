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
