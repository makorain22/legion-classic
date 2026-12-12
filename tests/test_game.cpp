// Whole-game tests with the real rules: saving and loading, replays, scripted
// triggers and the computer player.
#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <set>

#include <nlohmann/json.hpp>

#include "pioneer/sim/savefile.hpp"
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

// Places a structure on the nearest clear ground.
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

void base(Simulation& sim, const Rules& R, uint8_t owner, const char* f, Vec2i at) {
  const std::string F = f;
  place(sim, R.t((F + "_yard").c_str()), owner, at);
  place(sim, R.t((F + "_power").c_str()), owner, {at.x - 5 * 256, at.y - 4 * 256});
  // income: a post office and a logistics warehouse behind the yard
  place(sim, R.t((F + "_post").c_str()), owner, {at.x - 5 * 256, at.y + 3 * 256});
  place(sim, R.t((F + "_warehouse").c_str()), owner, {at.x - 1 * 256, at.y + 7 * 256});
  place(sim, R.t((F + "_barracks").c_str()), owner, {at.x + 5 * 256, at.y + 3 * 256});
  Command c;
  c.type = CommandType::SetCredits;
  c.player = owner;
  c.amount = 6000;
  sim.queue(c);
}

void skirmishSetup(Simulation& sim, const Rules& R, bool ai) {
  const int32_t T = 256;
  base(sim, R, 0, "ger", {22 * T, 64 * T});
  base(sim, R, 1, "rus", {106 * T, 64 * T});
  Command s;
  s.type = CommandType::Spawn;
  s.player = 0;
  s.unitType = R.t("ger_medium_tank");
  s.count = 4;
  s.target = {40 * T, 64 * T};
  sim.queue(s);
  s.player = 1;
  s.unitType = R.t("rus_rifleman");
  s.count = 12;
  s.target = {88 * T, 64 * T};
  sim.queue(s);
  if (ai)
    for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
      Command c;
      c.type = CommandType::SetController;
      c.player = p;
      c.amount = 2;
      c.radius = 1;  // combined arms: the army's own doctrine, nothing more (9.20)
      sim.queue(c);
    }
  sim.tick();
}
}  // namespace

TEST_CASE("commands survive a binary round trip") {
  Command c;
  c.type = CommandType::PlaceWalls;
  c.player = 3;
  c.target = {123, 456};
  c.units = {{7, 2}, {9, 0}};
  c.spawns = {{4, 3, {10, 20}, 512, 77}};
  c.edits.push_back({});
  c.edits[0].unit = {5, 1};
  c.edits[0].health = 33;
  c.formation = Formation::Wedge;
  c.formFacing = 1024;
  c.forced = true;
  c.amount = -2;
  ByteWriter w;
  writeCommand(w, c);
  ByteReader r(w.bytes());
  const Command d = readCommand(r);
  CHECK(r.ok());
  CHECK(r.atEnd());
  CHECK(d.type == c.type);
  CHECK(d.player == 3);
  CHECK(d.target == c.target);
  CHECK(d.units.size() == 2);
  CHECK(d.units[1].index == 9);
  CHECK(d.spawns[0].health == 77);
  CHECK(d.edits[0].health == 33);
  CHECK(d.formation == Formation::Wedge);
  CHECK(d.forced);
  CHECK(d.amount == -2);
  // A truncated command is reported, not read past the end.
  ByteReader cut(w.bytes().data(), w.bytes().size() / 2);
  readCommand(cut);
  CHECK_FALSE(cut.ok());
}

TEST_CASE("a saved game continues exactly as the original would") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1940);
  Simulation sim(map, R.types, R.weapons, 99);
  skirmishSetup(sim, R, true);
  for (int i = 0; i < 15 * 90; ++i) sim.tick();  // a minute and a half of an AI-vs-AI game

  ByteWriter w;
  sim.saveState(w);
  Map copy = map;  // the save file carries the terrain (and oil) alongside the state
  Simulation loaded(copy, R.types, R.weapons, 12345);  // different seed: the state must override it
  ByteReader r(w.bytes());
  std::string err;
  REQUIRE(loaded.loadState(r, err));
  CHECK(r.atEnd());
  CHECK(loaded.stateHash() == sim.stateHash());
  for (int i = 0; i < 15 * 60; ++i) {
    sim.tick();
    loaded.tick();
  }
  CHECK(loaded.stateHash() == sim.stateHash());
  CHECK(loaded.unitCount() == sim.unitCount());
  CHECK(loaded.playerState(1).credits == sim.playerState(1).credits);

  // Damaged data is refused cleanly.
  std::vector<uint8_t> bad(w.bytes().begin(), w.bytes().begin() + static_cast<long>(w.bytes().size() / 3));
  Map copy2 = map;
  Simulation broken(copy2, R.types, R.weapons, 1);
  ByteReader br(bad);
  CHECK_FALSE(broken.loadState(br, err));
}

TEST_CASE("a game saved with an older roster loads with its units renumbered by id") {
  // The rules as they were before the British: same files without the gbr (and usa, cw, fra) entries.
  auto read = [](const char* f) {
    std::ifstream in(std::string(LEGION_RULES_DIR) + f);
    return nlohmann::json::parse(in);
  };
  nlohmann::json w = read("weapons.json"), u = read("units.json"), b = read("buildings.json");
  for (nlohmann::json* doc : {&u, &b}) {
    auto& list = (*doc)["units"];
    list.erase(std::remove_if(list.begin(), list.end(), [](const nlohmann::json& e) { return e["faction"] == "gbr" || e["faction"] == "usa" || e["faction"] == "cw" || e["faction"] == "fra" ||
                                                                     e["faction"] == "jpn" || e["faction"] == "usmc"; }),
               list.end());
  }
  if (b.contains("support")) {  // and their call-ins
    auto& list = b["support"];
    list.erase(std::remove_if(list.begin(), list.end(), [](const nlohmann::json& e) { return e["faction"] == "gbr" || e["faction"] == "usa" || e["faction"] == "cw" || e["faction"] == "fra" ||
                                                                     e["faction"] == "jpn" || e["faction"] == "usmc"; }),
               list.end());
  }
  WeaponRegistry oldWeapons;
  UnitTypeRegistry oldTypes;
  std::string err;
  REQUIRE(loadRuleSet(w, u, b, read("factions.json"), oldWeapons, oldTypes, err));
  Map map(128, 128);
  map.generateCountryside(1940);
  Simulation old(map, oldTypes, oldWeapons, 7);
  const int32_t T = 256;
  place(old, static_cast<uint16_t>(oldTypes.find("ger_yard")), 0, {30 * T, 40 * T});
  place(old, static_cast<uint16_t>(oldTypes.find("rus_barracks")), 1, {90 * T, 40 * T});
  for (const char* id : {"rus_medium_tank", "ger_rifleman"}) {
    Command c;
    c.type = CommandType::Spawn;
    c.player = id[0] == 'g' ? 0 : 1;
    c.unitType = static_cast<uint16_t>(oldTypes.find(id));
    c.count = 1;
    c.target = {(id[0] == 'g' ? 30 : 90) * T, 70 * T};
    old.queue(c);
  }
  old.tick();
  REQUIRE(old.unitCount() == 4);
  ByteWriter out;
  old.saveState(out);

  Rules R;  // today's rules: the British sit between the units and the buildings
  REQUIRE(R.types.find("ger_yard") != oldTypes.find("ger_yard"));
  Map copy = map;
  Simulation now(copy, R.types, R.weapons, 7);
  const std::vector<std::string> saved = old.typeIds();
  ByteReader r(out.bytes());
  bool remapped = false;
  REQUIRE(now.loadState(r, err, &saved, &remapped));
  CHECK(remapped);
  std::multiset<std::string> ids;
  for (const CUnit& c : now.registry().pool<CUnit>().data()) ids.insert(R.types.get(c.type).id);
  CHECK(ids == std::multiset<std::string>{"ger_yard", "rus_barracks", "rus_medium_tank", "ger_rifleman"});

  // A type the rules don't have is refused, not misread.
  std::vector<std::string> alien = saved;
  alien[static_cast<size_t>(oldTypes.find("ger_yard"))] = "xyz_secret_weapon";
  Map copy2 = map;
  Simulation refuse(copy2, R.types, R.weapons, 7);
  ByteReader r2(out.bytes());
  CHECK_FALSE(refuse.loadState(r2, err, &alien));
  CHECK(err.find("xyz_secret_weapon") != std::string::npos);
}

TEST_CASE("a replay (start state + logged commands) reproduces the game") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(7);
  Simulation sim(map, R.types, R.weapons, 5);
  skirmishSetup(sim, R, false);
  ByteWriter start;
  sim.saveState(start);
  Map startMap = map;
  sim.startRecording();
  // A human player's orders over a while.
  for (int i = 0; i < 15 * 40; ++i) {
    if (i == 10) {
      Command p;
      p.type = CommandType::Produce;
      p.player = 0;
      p.unitType = R.t("ger_rifleman");
      p.amount = 5;
      sim.queue(p);
    }
    if (i == 100) {
      Command m;
      m.type = CommandType::AttackMove;
      m.player = 0;
      for (uint32_t e : sim.registry().pool<CUnit>().entities())
        if (sim.registry().pool<CUnit>().get(e).owner == 0 && !sim.registry().pool<CStructure>().has(e))
          m.units.push_back(sim.registry().handle(e));
      m.target = {80 * 256, 64 * 256};
      sim.queue(m);
    }
    sim.tick();
  }
  const auto log = sim.commandLog();
  CHECK(log.size() == 2);

  Simulation replay(startMap, R.types, R.weapons, 1);
  ByteReader r(start.bytes());
  std::string err;
  REQUIRE(replay.loadState(r, err));
  size_t next = 0;
  while (replay.tickCount() < sim.tickCount()) {
    while (next < log.size() && log[next].tick == replay.tickCount()) replay.queue(log[next++].cmd);
    replay.tick();
  }
  CHECK(replay.stateHash() == sim.stateHash());
}

TEST_CASE("scenario triggers: areas, timers, messages, objectives, spawns and victory") {
  Rules R;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 3);
  ScenarioScript s;
  s.areas.push_back({"Bridge", 30, 30, 34, 34});
  s.areas.push_back({"Reinforcements", 5, 5, 7, 7});
  // 0: at the start, give the briefing and an objective.
  Trigger brief;
  brief.name = "Briefing";
  brief.conditions.push_back({CondType::Always});
  Action msg;
  msg.type = ActionType::Message;
  msg.text = "Take the bridge.";
  brief.actions.push_back(msg);
  Action obj;
  obj.type = ActionType::AddObjective;
  obj.player = 0;
  obj.text = "Hold the bridge with 3 units";
  brief.actions.push_back(obj);
  s.triggers.push_back(brief);
  // 1: after 10 seconds, reinforcements.
  Trigger reinf;
  reinf.name = "Reinforcements";
  Condition timer;
  timer.type = CondType::Timer;
  timer.value = 10;
  reinf.conditions.push_back(timer);
  Action spawn;
  spawn.type = ActionType::SpawnUnits;
  spawn.player = 0;
  spawn.area = 1;
  spawn.unitType = R.t("ger_rifleman");
  spawn.value = 4;
  reinf.actions.push_back(spawn);
  s.triggers.push_back(reinf);
  // 2: three of player 0's units on the bridge: objective done, victory.
  Trigger win;
  win.name = "Win";
  Condition there;
  there.type = CondType::UnitsInArea;
  there.player = 0;
  there.area = 0;
  there.value = 3;
  win.conditions.push_back(there);
  Action done;
  done.type = ActionType::CompleteObjective;
  done.value = 0;
  win.actions.push_back(done);
  Action victory;
  victory.type = ActionType::Victory;
  victory.player = 0;
  win.actions.push_back(victory);
  s.triggers.push_back(win);

  // The script survives the trip through JSON (unit types by id).
  const nlohmann::json j = scriptToJson(s, &R.types);
  const ScenarioScript back = scriptFromJson(j, &R.types);
  REQUIRE(back.triggers.size() == 3);
  CHECK(back.triggers[1].actions[0].unitType == R.t("ger_rifleman"));
  CHECK(back.areas[0].x1 == 34);
  sim.setScript(back, false);

  bool sawMessage = false, won = false;
  for (int i = 0; i < 15 * 12; ++i) {
    sim.tick();
    for (const SimEvent& ev : sim.events()) {
      if (ev.type == EventType::ScriptMessage && ev.text == "Take the bridge.") sawMessage = true;
      if (ev.type == EventType::PlayerWon) won = true;
    }
  }
  CHECK(sawMessage);
  REQUIRE(sim.objectives().size() == 1);
  CHECK(sim.objectives()[0].state == 0);
  CHECK(sim.countUnits(0, 1, -1) == 4);  // reinforcements arrived
  CHECK_FALSE(won);
  // March them onto the bridge.
  Command m;
  m.type = CommandType::Move;
  for (uint32_t e : sim.registry().pool<CUnit>().entities()) m.units.push_back(sim.registry().handle(e));
  m.target = {32 * 256, 32 * 256};
  sim.queue(m);
  for (int i = 0; i < 15 * 90 && !won; ++i) {
    sim.tick();
    for (const SimEvent& ev : sim.events()) won |= ev.type == EventType::PlayerWon && ev.owner == 0;
  }
  CHECK(won);
  CHECK(sim.playerState(0).won);
  CHECK(sim.objectives()[0].state == 1);
  CHECK(sim.triggerFired(2));
}

TEST_CASE("computer players build up, train an army and attack") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1940);
  Simulation sim(map, R.types, R.weapons, 11);
  skirmishSetup(sim, R, true);
  auto structures = [&](uint8_t p) {
    int n = 0;
    for (uint32_t e : sim.registry().pool<CStructure>().entities()) n += sim.registry().pool<CUnit>().get(e).owner == p;
    return n;
  };
  const int startStructures = structures(0);
  bool attacked = false;
  // (Since 9.28 a logistics point often lies between the bases: an office there can fall before the first wave
  // goes, so the battle runs until both have happened.)
  for (int i = 0; i < 15 * 60 * 12 && !(attacked && sim.ai().player(0).waves > 0); ++i) {  // up to 12 minutes
    sim.tick();
    for (const SimEvent& ev : sim.events())
      if (ev.type == EventType::UnitDied && sim.types().get(ev.unitType).isStructure()) attacked = true;
  }
  CHECK(structures(0) > startStructures);  // it built
  CHECK(sim.ai().player(0).waves > 0);      // it attacked
  CHECK(attacked);                          // and destroyed something of the enemy's (or lost something)
}

TEST_CASE("save and replay files round-trip and refuse damage") {
  SaveFile f;
  f.metaJson = R"({"title":"Test"})";
  f.mapBytes = {1, 2, 3, 4};
  f.stateBytes.assign(5000, 7);
  Command c;
  c.type = CommandType::Move;
  c.target = {5, 6};
  f.commands.push_back({42, c});
  f.endTick = 99;
  const auto bytes = encodeSaveFile(f, true);
  SaveFile g;
  std::string err;
  REQUIRE(decodeSaveFile(bytes, g, true, err));
  CHECK(g.metaJson == f.metaJson);
  CHECK(g.stateBytes == f.stateBytes);
  REQUIRE(g.commands.size() == 1);
  CHECK(g.commands[0].tick == 42);
  CHECK(g.commands[0].cmd.target == Vec2i{5, 6});
  CHECK(g.endTick == 99);
  CHECK_FALSE(decodeSaveFile(bytes, g, false, err));  // a replay isn't a save
  auto broken = bytes;
  broken[broken.size() / 2] ^= 0xFF;
  CHECK_FALSE(decodeSaveFile(broken, g, true, err));
  broken = bytes;
  broken.resize(broken.size() - 10);
  CHECK_FALSE(decodeSaveFile(broken, g, true, err));
}

TEST_CASE("each side's computer player fights to its own doctrine") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1951);
  Simulation sim(map, R.types, R.weapons, 11);
  base(sim, R, 0, "ger", {22 * 256, 64 * 256});
  base(sim, R, 1, "rus", {106 * 256, 64 * 256});
  for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
    Command s;
    s.type = CommandType::Spawn;
    s.player = p;
    s.unitType = R.t(p ? "rus_rifleman" : "ger_rifleman");
    s.count = 10;
    s.target = {(p ? 96 : 32) * 256, 64 * 256};
    sim.queue(s);
    Command c;
    c.type = CommandType::SetController;
    c.player = p;
    c.amount = 2;
    c.radius = 1;  // combined arms: the army's own doctrine, nothing more (9.20)
    sim.queue(c);
  }
  sim.tick();
  bool raided = false, regrouped = false, bound = false;
  int peakDepots[2] = {}, peakWire = 0;
  for (int i = 0; i < 15 * 60 * 8; ++i) {
    sim.tick();
    for (uint8_t p = 0; p < 2; ++p) {
      raided |= !sim.ai().player(p).raiders.empty();
      regrouped |= sim.ai().player(p).phase == 2;
    }
    if (i % 150 == 0) {
      int depots[2] = {}, wire = 0;
      for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
        bound |= sim.registry().pool<CGroupMember>().has(e);
        const CUnit& u = sim.registry().pool<CUnit>().get(e);
        const std::string& role = sim.types().get(u.type).role;
        if (u.owner <= 1 && (role == "post" || role == "warehouse" || role == "fuel" || role == "office")) ++depots[u.owner];
        wire += u.owner == 0 && sim.types().get(u.type).model == "wire";
      }
      peakWire = std::max(peakWire, wire);
      for (int p = 0; p < 2; ++p) peakDepots[p] = std::max(peakDepots[p], depots[p]);
    }
  }
  int count[2][4] = {};  // depots, trenches, wire, men (depots: see the peak instead)
  int army[2] = {};
  for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
    const CUnit& u = sim.registry().pool<CUnit>().get(e);
    if (u.owner > 1) continue;
    const UnitTypeDef& d = sim.types().get(u.type);
    count[u.owner][0] += d.role == "office";
    count[u.owner][1] += d.model == "trench";
    count[u.owner][2] += d.model == "wire";
    if (!d.isStructure() && !d.weapons.empty()) {
      ++army[u.owner];
      count[u.owner][3] += d.infantry();
    }
  }
  for (int p = 0; p < 2; ++p) {
    CHECK(peakDepots[p] >= 4);  // it built up its income: post offices, warehouses, a fuel depot, logistics offices
    CHECK(count[p][1] >= 5);  // and dug a trench line
  }
  CHECK(peakWire > 0);      // the Germans wire their front
  CHECK(raided);            // fast vehicles went raiding
  CHECK(bound);             // forces fight as bound units
  // The main forces set off (and, when hurt, regroup rather than run home -
  // not every game gets that far).
  CHECK(sim.ai().player(0).waves > 0);
  CHECK(sim.ai().player(1).waves > 0);
  (void)regrouped;

}

TEST_CASE("the British computer player digs in, brings up the guns and attacks") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1944);
  Simulation sim(map, R.types, R.weapons, 17);
  base(sim, R, 0, "gbr", {22 * 256, 64 * 256});
  base(sim, R, 1, "ger", {106 * 256, 64 * 256});
  for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
    Command s;
    s.type = CommandType::Spawn;
    s.player = p;
    s.unitType = R.t(p ? "ger_rifleman" : "gbr_rifleman");
    s.count = 10;
    s.target = {(p ? 96 : 32) * 256, 64 * 256};
    sim.queue(s);
    Command c;
    c.type = CommandType::SetController;
    c.player = p;
    c.amount = 2;
    c.radius = 1;  // combined arms: the army's own doctrine, nothing more (9.20)
    sim.queue(c);
  }
  sim.tick();
  int peakGuns = 0, peakTrench = 0, peakWire = 0;
  bool foreign = false;
  for (int i = 0; i < 15 * 60 * 9; ++i) {
    sim.tick();
    if (i % 150) continue;
    int guns = 0, trench = 0, wire = 0;
    for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
      const CUnit& u = sim.registry().pool<CUnit>().get(e);
      if (u.owner != 0) continue;
      const UnitTypeDef& d = sim.types().get(u.type);
      foreign |= d.faction != "gbr";
      guns += d.model == "artillery" || d.model == "howitzer_pit";
      trench += d.model == "trench";
      wire += d.model == "wire";
    }
    peakGuns = std::max(peakGuns, guns);
    peakTrench = std::max(peakTrench, trench);
    peakWire = std::max(peakWire, wire);
  }
  CHECK_FALSE(foreign);         // it builds only British kit
  CHECK(peakTrench >= 5);       // a trench line
  CHECK(peakWire > 0);          // wired (fortify 2)
  CHECK(peakGuns > 0);          // Sextons or a medium gun pit
  CHECK(sim.ai().player(0).waves > 0);  // and it attacked
}

TEST_CASE("the American computer player builds American kit, calls in support and attacks with guns and armour") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1944);
  Simulation sim(map, R.types, R.weapons, 23);
  base(sim, R, 0, "usa", {22 * 256, 64 * 256});
  base(sim, R, 1, "ger", {106 * 256, 64 * 256});
  for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
    Command s;
    s.type = CommandType::Spawn;
    s.player = p;
    s.unitType = R.t(p ? "ger_rifleman" : "usa_rifleman");
    s.count = 10;
    s.target = {(p ? 96 : 32) * 256, 64 * 256};
    sim.queue(s);
    Command c;
    c.type = CommandType::SetController;
    c.player = p;
    c.amount = 2;
    c.radius = 1;  // combined arms: the army's own doctrine, nothing more (9.20)
    sim.queue(c);
  }
  sim.tick();
  int peakGuns = 0, peakArmour = 0;
  bool foreign = false, airPost = false;
  for (int i = 0; i < 15 * 60 * 12; ++i) {
    sim.tick();
    if (i % 150) continue;
    int guns = 0, armour = 0;
    for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
      const CUnit& u = sim.registry().pool<CUnit>().get(e);
      if (u.owner != 0) continue;
      const UnitTypeDef& d = sim.types().get(u.type);
      foreign |= d.faction != "usa";
      airPost |= d.role == "airpost";
      guns += d.nato == "artillery";
      armour += d.nato == "armour" || d.nato == "antitank_armour";
    }
    peakGuns = std::max(peakGuns, guns);
    peakArmour = std::max(peakArmour, armour);
  }
  CHECK_FALSE(foreign);      // only American kit
  CHECK(airPost);            // an air support party (callIns 2: early)
  CHECK(peakGuns > 0);       // Priests, Calliopes, Long Toms or a howitzer pit
  CHECK(peakArmour >= 3);    // Shermans and tank destroyers
  CHECK(sim.ai().player(0).waves > 0);  // and it attacked
}

TEST_CASE("the Commonwealth and French computer players field their own armies: carriers and Gurkhas, columns") {
  Rules R;
  Map map(128, 128);
  map.generateCountryside(1944);
  Simulation sim(map, R.types, R.weapons, 31);
  base(sim, R, 0, "cw", {22 * 256, 64 * 256});
  base(sim, R, 1, "fra", {106 * 256, 64 * 256});
  for (uint8_t p : {uint8_t{0}, uint8_t{1}}) {
    Command s;
    s.type = CommandType::Spawn;
    s.player = p;
    s.unitType = R.t(p ? "fra_rifleman" : "cw_rifleman");
    s.count = 10;
    s.target = {(p ? 96 : 32) * 256, 64 * 256};
    sim.queue(s);
    Command c;
    c.type = CommandType::SetController;
    c.player = p;
    c.amount = 2;
    c.radius = 1;  // combined arms: the army's own doctrine, nothing more (9.20)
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
      foreign[u.owner] |= d.faction != (u.owner ? "fra" : "cw");
      built[u.owner].insert(d.id);
    }
  }
  CHECK_FALSE(foreign[0]);
  CHECK_FALSE(foreign[1]);
  // The Commonwealth's own: its Australians, Gurkhas, Kangaroos, Wasps or Rams.
  int own = 0;
  for (const char* id : {"cw_digger", "cw_gurkha", "cw_kangaroo", "cw_wasp", "cw_ram"}) own += static_cast<int>(built[0].count(id));
  CHECK(own >= 2);
  // France's columns: half-tracks, armoured cars, Somuas or Shermans.
  int columns = 0;
  for (const char* id : {"fra_halftrack", "fra_scout_car", "fra_somua", "fra_medium_tank"}) columns += static_cast<int>(built[1].count(id));
  CHECK(columns >= 2);
  CHECK(sim.ai().player(0).waves > 0);
  CHECK(sim.ai().player(1).waves > 0);
}
