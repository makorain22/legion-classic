// The Pacific (Milestone 9.18): spider holes and tunnels, tree snipers, lunge
// mines, amphibious tractors that carry men over the water, looks for one kind
// of country, and Japan and the US Marines in the real rules.
#include <doctest/doctest.h>

#include <fstream>
#include <set>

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
      "warheads": {"bullet": {"infantry":100,"soft":40,"light":30,"medium":6,"heavy":3,"structure":5},
                   "ap_heavy": {"infantry":50,"soft":100,"light":100,"medium":100,"heavy":100,"structure":60}},
      "weapons": [
        {"id":"rifle","warhead":"bullet","damage":14,"range":6,"cooldown":22,"accuracy":100},
        {"id":"lunge","warhead":"ap_heavy","damage":300,"range":1,"cooldown":15,"accuracy":100,"expend":true}
      ]})"), err), err);
    REQUIRE_MESSAGE(types.loadJson(nlohmann::json::parse(R"({"units":[
      {"id":"man","model":"rifleman","speed":12,"turnTicks":0,"radius":28,"health":100,"armor":"infantry",
       "sight":8,"locomotor":"foot"},
      {"id":"rifle","base":"man","weapons":["rifle"],"health":100000},
      {"id":"sniper","base":"rifle","stayHidden":true},
      {"id":"lunger","base":"man","weapons":["lunge"],"speed":14},
      {"id":"tank","model":"tank","speed":20,"turnTicks":2,"radius":96,"health":1000,"armor":"medium","sight":7},
      {"id":"amtrac","model":"amtrac","locomotor":"amphibious","speed":22,"turnTicks":2,"radius":100,"health":400,
       "armor":"soft","sight":6,"garrison":6},
      {"id":"hole","model":"trench","armor":"structure","footprint":[1,1],"health":1000,"category":"fortification",
       "blocks":[],"cover":70,"garrison":2,"targetable":false,"autoTarget":false,"spiderHole":{"reveal":2,"tunnel":14}},
      {"id":"trench","model":"trench","armor":"structure","footprint":[1,1],"health":1000,"category":"fortification",
       "blocks":["wheeled"],"cover":60,"garrison":3,"targetable":false,"autoTarget":false}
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
void occupy(Simulation& sim, uint8_t player, std::vector<Entity> men, Entity where) {
  Command c;
  c.type = CommandType::Occupy;
  c.player = player;
  c.units = std::move(men);
  c.targetUnit = where;
  sim.queue(c);
}
void move(Simulation& sim, uint8_t player, std::vector<Entity> who, Vec2i to) {
  Command c;
  c.type = CommandType::Move;
  c.player = player;
  c.units = std::move(who);
  c.target = to;
  sim.queue(c);
}
void ticks(Simulation& sim, int n) {
  for (int i = 0; i < n; ++i) sim.tick();
}
bool aboard(Simulation& sim, Entity man, Entity where) {
  const CGarrisoned* g = sim.registry().pool<CGarrisoned>().tryGet(man.index);
  return g && g->building == where;
}
Vec2i at(Simulation& sim, Entity e) {
  const CPosition& p = sim.registry().pool<CPosition>().get(e.index);
  return {p.x, p.y};
}
}  // namespace

TEST_CASE("a spider hole and the men in it are unseen until an enemy comes close or they open fire") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 3);
  const Entity hole = spawn(sim, w.t("hole"), 1, tile(40, 40));
  const Entity man = spawn(sim, w.t("man"), 1, tile(40, 42));
  CHECK(w.types.get(w.t("hole")).hiddenWork());
  CHECK(w.types.get(w.t("hole")).revealRadius == 2 * T);
  occupy(sim, 1, {man}, hole);
  ticks(sim, 60);
  REQUIRE(aboard(sim, man, hole));
  // An enemy six tiles off sees the ground, but neither the hole nor the man.
  const Entity watcher = spawn(sim, w.t("man"), 0, tile(46, 40));
  ticks(sim, 8);
  CHECK(sim.vision().visible(0, 40, 40));
  CHECK_FALSE(sim.unitVisibleTo(0, hole.index));
  CHECK_FALSE(sim.unitVisibleTo(0, man.index));
  CHECK(sim.unitVisibleTo(1, man.index));  // one's own always
  // Walk up to it: within two tiles he finds it.
  move(sim, 0, {watcher}, tile(41, 40));
  ticks(sim, 120);
  CHECK(sim.unitVisibleTo(0, hole.index));
  CHECK(sim.unitVisibleTo(0, man.index));
}

TEST_CASE("men in a spider hole that open fire give the hole away") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 4);
  const Entity hole = spawn(sim, w.t("hole"), 1, tile(40, 40));
  const Entity shooter = spawn(sim, w.t("rifle"), 1, tile(40, 42));
  occupy(sim, 1, {shooter}, hole);
  ticks(sim, 60);
  REQUIRE(aboard(sim, shooter, hole));
  const Entity target = spawn(sim, w.t("man"), 0, tile(44, 40));
  bool seen = false;
  for (int i = 0; i < 90 && !seen; ++i) {
    sim.tick();
    seen = sim.unitVisibleTo(0, hole.index);
  }
  CHECK(seen);                                                     // he fired, and the hole showed
  CHECK(sim.registry().pool<CUnit>().get(target.index).health < 100);
}

TEST_CASE("tunnels join a side's spider holes: men go underground from one to another within reach") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 5);
  const Entity a = spawn(sim, w.t("hole"), 1, tile(30, 30));
  const Entity b = spawn(sim, w.t("hole"), 1, tile(40, 30));   // ten tiles: joined
  const Entity c = spawn(sim, w.t("hole"), 1, tile(60, 30));   // thirty: too far
  const Entity man = spawn(sim, w.t("rifle"), 1, tile(30, 32));
  occupy(sim, 1, {man}, a);
  ticks(sim, 60);
  REQUIRE(aboard(sim, man, a));
  occupy(sim, 1, {man}, b);
  sim.tick();
  CHECK(aboard(sim, man, b));                          // at once, underground
  CHECK(std::abs(at(sim, man).x - tile(40, 30).x) < T);
  const CCombat* cb = sim.registry().pool<CCombat>().tryGet(man.index);
  REQUIRE(cb);
  CHECK(cb->cooldown[0] > 15);                         // still crawling: he can't fire yet
  occupy(sim, 1, {man}, c);
  sim.tick();
  CHECK(aboard(sim, man, b));                          // out of the tunnels' reach: he stays where he is
}

TEST_CASE("the computer uses the tunnels: men about to be overrun go underground to a quiet hole (9.20)") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 5);
  const Entity a = spawn(sim, w.t("hole"), 1, tile(30, 30));
  const Entity b = spawn(sim, w.t("hole"), 1, tile(40, 30));  // joined by the tunnels, away from the trouble
  const Entity m1 = spawn(sim, w.t("rifle"), 1, tile(30, 32)), m2 = spawn(sim, w.t("rifle"), 1, tile(31, 32));
  occupy(sim, 1, {m1, m2}, a);
  ticks(sim, 60);
  REQUIRE(aboard(sim, m1, a));
  Command ai;
  ai.type = CommandType::SetController;
  ai.player = 1;
  ai.amount = 2;
  sim.queue(ai);
  // Six enemy riflemen walk up to the hole.
  for (int i = 0; i < 6; ++i) spawn(sim, w.t("rifle"), 0, tile(26 + i % 3, 27 + i / 3));
  bool through = false;
  for (int i = 0; i < 15 * 12 && !through; ++i) {
    sim.tick();
    through = aboard(sim, m1, b) || aboard(sim, m2, b);
  }
  CHECK(through);
}

TEST_CASE("a tree sniper stays hidden in the woods when he fires; an ordinary rifleman gives himself away") {
  World w;
  Map map(96, 96, 300);
  for (int y = 30; y <= 50; ++y)
    for (int x = 30; x <= 44; ++x) map.props().push_back({PropKind::JungleTree, 0, x * T + 128, y * T + 128});
  for (const char* who : {"sniper", "rifle"}) {
    CAPTURE(who);
    Simulation sim(map, w.types, w.weapons, 6);
    Command vr;
    vr.type = CommandType::SetVisionRules;
    vr.count = Simulation::VisionRules::kWoodland;
    vr.amount = 100;
    sim.queue(vr);
    sim.tick();
    const Entity s = spawn(sim, w.t(who), 1, tile(40, 40));  // deep in the jungle
    spawn(sim, w.t("man"), 0, tile(45, 40));                  // in the open, in his range, beyond the reveal
    bool seen = false;
    for (int i = 0; i < 120; ++i) {
      sim.tick();
      seen = seen || sim.unitVisibleTo(0, s.index);
    }
    CHECK(seen == (std::string(who) == "rifle"));
  }
}

TEST_CASE("a lunge mine wrecks a tank and kills the man who drives it home") {
  World w;
  Simulation sim(w.map, w.types, w.weapons, 7);
  const Entity tank = spawn(sim, w.t("tank"), 0, tile(40, 40));
  const Entity man = spawn(sim, w.t("lunger"), 1, tile(44, 40));
  CHECK(w.weapons.get(w.weapons.find("lunge")).expend);
  Command c;
  c.type = CommandType::Attack;
  c.player = 1;
  c.units = {man};
  c.targetUnit = tank;
  sim.queue(c);
  ticks(sim, 15 * 10);
  CHECK_FALSE(sim.registry().alive(man));
  REQUIRE(sim.registry().alive(tank));
  CHECK(sim.registry().pool<CUnit>().get(tank.index).health <= 1000 - 250);
}

TEST_CASE("an amtrac carries men over the water; they get out only on dry ground; lost at sea they go down with it") {
  World w;
  Map map(64, 64, 360);
  map.setWaterLevel(330);
  // A channel of deep water down the middle (tiles 28..35), its banks shelving gently, land either side.
  static const uint16_t kBank[] = {350, 335, 318, 300, 285, 285, 285, 285, 285, 300, 318, 335, 350};
  for (int cy = 0; cy < map.cornersY(); ++cy)
    for (int i = 0; i < 13; ++i) map.setCorner(26 + i, cy, kBank[i]);
  map.recomputeInfo();
  REQUIRE(map.passable(32, 32, Locomotor::Amphibious));
  REQUIRE_FALSE(map.passable(32, 32, Locomotor::Foot));
  REQUIRE_FALSE(map.passable(32, 32, Locomotor::Tracked));
  Simulation sim(map, w.types, w.weapons, 8);
  CHECK(w.types.get(w.t("amtrac")).transport());
  const Entity lvt = spawn(sim, w.t("amtrac"), 0, tile(22, 32));
  std::vector<Entity> men;
  for (int i = 0; i < 4; ++i) men.push_back(spawn(sim, w.t("man"), 0, tile(18, 30 + i)));
  for (Entity m : men) REQUIRE(m.valid());
  occupy(sim, 0, men, lvt);
  ticks(sim, 15 * 8);
  for (Entity m : men) CHECK(aboard(sim, m, lvt));
  // Out into the channel: the men ride along, and can't get out there.
  move(sim, 0, {lvt}, tile(32, 32));
  ticks(sim, 15 * 16);
  CHECK(std::abs(at(sim, lvt).x - tile(32, 32).x) < T);
  CHECK(std::abs(at(sim, men[0]).x - at(sim, lvt).x) < 64);
  Command out;
  out.type = CommandType::Unload;
  out.player = 0;
  out.units = {lvt};
  sim.queue(out);
  ticks(sim, 3);
  for (Entity m : men) CHECK(aboard(sim, m, lvt));
  // Across to the far shore: out they get, on dry land.
  move(sim, 0, {lvt}, tile(42, 32));
  ticks(sim, 15 * 16);
  sim.queue(out);
  ticks(sim, 3);
  for (Entity m : men) {
    CHECK_FALSE(sim.registry().pool<CGarrisoned>().has(m.index));
    CHECK(map.passable(at(sim, m).x / T, at(sim, m).y / T, Locomotor::Foot));
  }
  // Back aboard, out to sea, and sunk: nobody comes back.
  occupy(sim, 0, men, lvt);
  ticks(sim, 15 * 6);
  move(sim, 0, {lvt}, tile(32, 32));
  ticks(sim, 15 * 16);
  for (Entity m : men) REQUIRE(aboard(sim, m, lvt));
  Command kill;
  kill.type = CommandType::Kill;
  kill.player = 0;
  kill.units = {lvt};
  sim.queue(kill);
  ticks(sim, 3);
  for (Entity m : men) CHECK_FALSE(sim.registry().alive(m));
}

TEST_CASE("spider holes, transports and biome looks are checked when the rules load") {
  std::string err;
  UnitTypeRegistry bad;
  CHECK_FALSE(bad.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"h","model":"trench","armor":"structure","footprint":[1,1],"health":10,"category":"fortification",
     "spiderHole":{"reveal":2}}]})"), err));  // a hole nobody can get into
  CHECK(err.find("garrison") != std::string::npos);
  UnitTypeRegistry bad2;
  CHECK_FALSE(bad2.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"h","model":"trench","armor":"structure","footprint":[1,1],"health":10,"garrison":2,
     "spiderHole":{"reveal":20}}]})"), err));
  UnitTypeRegistry ok;
  REQUIRE(ok.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"wall","model":"bunker","armor":"structure","footprint":[1,1],"health":10,"blocks":["tracked"]},
    {"id":"lvt","model":"amtrac","locomotor":"amphibious","speed":20,"radius":90,"health":100,"garrison":4}]})"), err));
  CHECK((ok.get(0).blocks & (1u << static_cast<int>(Locomotor::Amphibious))) != 0);  // what stops tracks stops amphibians
  CHECK(ok.get(1).locomotor == Locomotor::Amphibious);
  CHECK(ok.get(1).transport());
  FactionRegistry f;
  REQUIRE(f.loadJson(nlohmann::json::parse(R"({"factions":[{"id":"x","name":"X","look":{"uniform":[1,2,3],"helmet":[4,5,6]},
    "biomeLooks":{"tropical":{"uniform":[9,9,9]}}}]})"), err));
  REQUIRE(f.get("x")->biomeLooks.size() == 1);
  CHECK(f.get("x")->biomeLooks[0].first == "tropical");
  CHECK(f.get("x")->biomeLooks[0].second["uniform"][0] == 9);
  CHECK(f.get("x")->biomeLooks[0].second["helmet"][0] == 4);  // the rest of the look carries over
  CHECK_FALSE(f.loadJson(nlohmann::json::parse(R"({"factions":[{"id":"x","name":"X","biomeLooks":{"tropical":{}}}]})"), err));
}

namespace {
struct Rules {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  Rules() {
    auto read = [](const char* f) {
      std::ifstream in(std::string(LEGION_RULES_DIR) + f);
      return nlohmann::json::parse(in, nullptr, true, true);
    };
    std::string err;
    REQUIRE_MESSAGE(loadRuleSet(read("weapons.json"), read("units.json"), read("buildings.json"), read("factions.json"), weapons,
                                types, err),
                    err);
  }
  uint16_t t(const char* id) const {
    const int i = types.find(id);
    REQUIRE_MESSAGE(i >= 0, id);
    return static_cast<uint16_t>(i);
  }
};
void place(Simulation& sim, uint16_t type, uint8_t owner, Vec2i at) {
  for (int r = 0; r < 12; ++r)
    for (int dy = -r; dy <= r; ++dy)
      for (int dx = -r; dx <= r; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
        const Vec2i p{at.x + dx * 256, at.y + dy * 256};
        if (!sim.canPlace(type, sim.footprintOrigin(type, p))) continue;
        Command c;
        c.type = CommandType::SpawnList;
        c.spawns = {{type, owner, p, 0, -1}};
        sim.queue(c);
        sim.tick();
        return;
      }
}
void base(Simulation& sim, const Rules& R, uint8_t owner, const std::string& f, Vec2i at) {
  place(sim, R.t((f + "_yard").c_str()), owner, at);
  place(sim, R.t((f + "_power").c_str()), owner, {at.x - 5 * 256, at.y - 4 * 256});
  place(sim, R.t((f + "_post").c_str()), owner, {at.x - 5 * 256, at.y + 3 * 256});
  place(sim, R.t((f + "_warehouse").c_str()), owner, {at.x - 1 * 256, at.y + 7 * 256});
  place(sim, R.t((f + "_barracks").c_str()), owner, {at.x + 5 * 256, at.y + 3 * 256});
  Command c;
  c.type = CommandType::SetCredits;
  c.player = owner;
  c.amount = 6000;
  sim.queue(c);
}
}  // namespace

TEST_CASE("Japan and the US Marines in the rules: rosters, holes, amtracs, banzai, the Pacific look") {
  Rules R;
  const FactionRegistry& f = R.types.factions();
  REQUIRE(f.get("jpn"));
  REQUIRE(f.get("usmc"));
  CHECK(f.get("jpn")->playable);
  CHECK(f.get("jpn")->doctrine.night == 3);
  CHECK(f.get("usmc")->doctrine.callIns == 2);
  CHECK(f.get("usmc")->voices == "en_usmc");  // its own set (falling back to the Americans')
  // The Pacific look: the US Army has one; the Marines wear theirs everywhere.
  REQUIRE(f.get("usa")->biomeLooks.size() == 1);
  CHECK(f.get("usa")->biomeLooks[0].first == "tropical");
  CHECK(f.get("usmc")->biomeLooks.empty());
  int jpn = 0, usmc = 0;
  for (const UnitTypeDef& d : R.types.all()) {
    if (d.isStructure()) continue;
    jpn += d.faction == "jpn";
    usmc += d.faction == "usmc";
  }
  CHECK(jpn >= 15);
  CHECK(usmc >= 15);
  const UnitTypeDef& hole = R.types.get(R.t("jpn_spider_hole"));
  CHECK(hole.hiddenWork());
  CHECK(hole.tunnelRange == 14 * T);
  CHECK(R.types.get(R.t("jpn_sniper")).stayHidden);
  CHECK(R.weapons.get(R.weapons.find("lunge_mine")).expend);
  CHECK(R.types.abilitySlot(R.t("jpn_rifleman"), R.types.abilities().find("banzai")) >= 0);
  const UnitTypeDef& lvt = R.types.get(R.t("usmc_amtrac"));
  CHECK(lvt.locomotor == Locomotor::Amphibious);
  CHECK(lvt.transport());
  CHECK(R.types.get(R.t("usmc_amtank")).locomotor == Locomotor::Amphibious);
  CHECK(R.weapons.get(R.types.get(R.t("usmc_flamethrower")).weapons[0]).flame);
  CHECK(R.types.support().ofFaction("jpn").size() == 8);
  CHECK(R.types.support().ofFaction("usmc").size() == 8);
}

TEST_CASE("the Japanese and Marine computer players field their own armies: holes and lunge mines, amtracs and flamethrowers") {
  Rules R;
  Map map(128, 128);
  map.generate(Biome::Tropical, 1943, static_cast<int>(MapLayout::RiverValley));
  Simulation sim(map, R.types, R.weapons, 37);
  base(sim, R, 0, "jpn", {22 * 256, 64 * 256});
  base(sim, R, 1, "usmc", {106 * 256, 64 * 256});
  for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
    Command s;
    s.type = CommandType::Spawn;
    s.player = p;
    s.unitType = R.t(p ? "usmc_rifleman" : "jpn_rifleman");
    s.count = 10;
    s.target = {(p ? 96 : 32) * 256, 64 * 256};
    sim.queue(s);
    Command c;
    c.type = CommandType::SetController;
    c.player = p;
    c.amount = 2;
    sim.queue(c);
  }
  sim.tick();
  bool foreign[2] = {false, false};
  std::set<std::string> built[2];
  for (int i = 0; i < 15 * 60 * 12; ++i) {
    sim.tick();
    if (i % 150) continue;
    for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
      const CUnit& u = sim.registry().pool<CUnit>().get(e);
      if (u.owner > 1) continue;
      const UnitTypeDef& d = sim.types().get(u.type);
      foreign[u.owner] |= d.faction != (u.owner ? "usmc" : "jpn");
      built[u.owner].insert(d.id);
    }
  }
  CHECK_FALSE(foreign[0]);
  CHECK_FALSE(foreign[1]);
  CHECK(built[0].count("jpn_spider_hole"));  // it digs in out front
  int own = 0;
  for (const char* id : {"jpn_lunge", "jpn_knee_mortar", "jpn_snlf", "jpn_light_tank", "jpn_satchel"}) own += static_cast<int>(built[0].count(id));
  CHECK(own >= 2);
  int marines = 0;
  for (const char* id : {"usmc_flamethrower", "usmc_amtrac", "usmc_amtank", "usmc_demolition", "usmc_zippo", "usmc_medium_tank"})
    marines += static_cast<int>(built[1].count(id));
  CHECK(marines >= 2);
  CHECK(sim.ai().player(0).waves > 0);
  CHECK(sim.ai().player(1).waves > 0);
}

TEST_CASE("the planes of a call-in fly in formation with room between them (9.19)") {
  for (AircraftRole role : {AircraftRole::Fighter, AircraftRole::Bomber, AircraftRole::Transport}) {
    for (int n : {2, 3, 4, 6}) {
      CAPTURE(static_cast<int>(role));
      CAPTURE(n);
      Strike s;
      s.aircraft = role;
      s.planes = static_cast<uint8_t>(n);
      s.from = {0, 20 * T};
      s.to = {200 * T, 20 * T};
      s.speed = 110;
      s.startTick = 0;
      // Half way along, every plane is on the map and clear of every other by more than a wingspan's worth.
      const double tick = 100 * T / 110.0;
      std::vector<Vec2i> at;
      for (int i = 0; i < n; ++i) {
        int32_t x = 0, y = 0;
        REQUIRE(s.planeAt(i, tick, x, y));
        at.push_back({x, y});
      }
      const int32_t room = role == AircraftRole::Fighter ? 420 : 800;  // about a span (fighters) or most of one (bombers)
      for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) CHECK(distance(at[i].x - at[j].x, at[i].y - at[j].y) > static_cast<uint32_t>(room));
      // The bombs still fall along the line, as narrow as before.
      for (int i = 0; i < n; ++i) CHECK(std::abs(Strike::dropSide(i)) <= 150 * ((i + 1) / 2));
    }
  }
}
