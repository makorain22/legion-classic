// 9.24: set pieces - civilians, prisoners, reactive groups, reinforcement
// call-ins, veterancy and the core force.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "mission_battle.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
constexpr int T = 256;
Vec2i tc(int x, int y) { return {x * T + 128, y * T + 128}; }
const testkit::Rules& rules() {
  static testkit::Rules r;
  return r;
}
void run(Simulation& sim, int ticks) {
  for (int i = 0; i < ticks; ++i) sim.tick();
}
void spawn(Simulation& sim, const char* type, uint8_t player, Vec2i at, int count = 1) {
  Command c;
  c.type = CommandType::Spawn;
  c.player = player;
  c.unitType = static_cast<uint16_t>(rules().types.find(type));
  REQUIRE(c.unitType < rules().types.size());
  c.count = static_cast<uint16_t>(count);
  c.target = at;
  sim.queue(c);
}
Action named(ActionType t, const std::string& name) {
  Action a = script::makeAction(t);
  a.text = name;
  return a;
}
std::vector<Entity> owned(Simulation& sim, uint8_t p) {
  std::vector<Entity> out;
  for (uint32_t i : sim.registry().pool<CUnit>().entities())
    if (sim.registry().pool<CUnit>().get(i).owner == p) out.push_back(sim.registry().handle(i));
  return out;
}
}  // namespace

TEST_CASE("set pieces: civilians walk their town, run from shelling into the houses, and die of stray shells") {
  Map map(64, 64, 100);
  Simulation sim(map, rules().types, rules().weapons, 1);
  ScenarioScript s;
  s.areas = {{"Village", 20, 20, 30, 30}, {"Road", 2, 40, 4, 42}};
  s.paths.push_back({"Out", {{3, 41}, {20, 41}, {40, 41}, {60, 41}}, false});
  CivilianZone town;
  town.area = 0;
  town.count = 12;
  CivilianZone column;
  column.kind = CivilianZone::Refugees;
  column.path = 0;
  column.count = 6;
  s.civilians = {town, column};
  sim.setScript(s, false);
  spawn(sim, "neutral_cottage", NEUTRAL_OWNER, tc(33, 25));  // just outside the village
  spawn(sim, "ger_rifleman", 0, tc(5, 5), 3);
  run(sim, 2);
  // Neutral, nobody's force: no condition counts them as anyone's men.
  std::vector<Entity> civ = sim.named("civilians");
  CHECK(civ.size() >= 14);
  CHECK(sim.registry().get<CUnit>(civ[0]).owner == NEUTRAL_OWNER);
  CHECK(sim.bystander(civ[0].index));
  CHECK(sim.countUnits(ANY_PLAYER, 0, -1) == 0);
  Condition clear = script::makeCondition(CondType::NoUnitsInArea);
  clear.player = ANY_PLAYER;
  clear.area = 0;
  CHECK(sim.luaTest(clear));
  // In a while some go for a stroll.
  run(sim, 15 * 20);
  int walking = 0;
  for (Entity e : sim.named("civilians"))
    if (sim.registry().alive(e) && sim.registry().get<COrder>(e).type == OrderType::Move) ++walking;
  CHECK(walking > 0);
  // Shells land in the village: they run for the cottage and vanish into it.
  const int before = static_cast<int>(sim.named("civilians").size());
  Command strike;
  strike.type = CommandType::Strike;
  strike.player = 0;
  strike.weapon = static_cast<uint16_t>(rules().weapons.find("artillery_105"));
  strike.count = 6;
  strike.radius = 4 * T;
  strike.target = tc(27, 27);
  sim.queue(strike);
  run(sim, 15 * 20);
  CHECK(sim.counter("civilians_hidden") > 0);
  CHECK(static_cast<int>(sim.named("civilians").size()) < before);
  // The refugees walked their road off the map.
  run(sim, 15 * 90);
  CHECK(sim.counter("civilians_evacuated") >= 1);
  // Killed outright: counted.
  std::vector<Entity> left = sim.named("civilians");
  REQUIRE(!left.empty());
  Command kill;
  kill.type = CommandType::Kill;
  kill.units = {left[0]};
  const int killed = sim.counter("civilians_killed");
  sim.queue(kill);
  run(sim, 2);
  CHECK(sim.counter("civilians_killed") == killed + 1);
  // Saved and loaded: the same from there on.
  ByteWriter w;
  sim.saveState(w);
  Map copy = map;
  Simulation loaded(copy, rules().types, rules().weapons, 5);
  ByteReader r(w.bytes());
  std::string err;
  REQUIRE_MESSAGE(loaded.loadState(r, err), err);
  for (int i = 0; i < 15 * 30; ++i) {
    sim.tick();
    loaded.tick();
  }
  CHECK(loaded.stateHash() == sim.stateHash());
}

TEST_CASE("set pieces: a group loses half its men, withdraws, then surrenders; prisoners are led to the camp or freed") {
  Map map(64, 64, 100);
  Simulation sim(map, rules().types, rules().weapons, 1);
  ScenarioScript s;
  s.areas = {{"Outpost", 30, 30, 34, 34}, {"Main line", 50, 30, 54, 34}, {"Camp", 10, 10, 14, 14}};
  s.prisonCamp = 2;
  Trigger name;
  name.name = "Name the outpost";
  name.conditions = {script::makeCondition(CondType::Always)};
  Action n = script::makeAction(ActionType::NameUnits);
  n.player = 1;
  n.area = 0;
  n.text = "Outpost";
  name.actions = {n};
  Trigger fallBack;
  fallBack.name = "Fall back";
  Condition lost = script::makeCondition(CondType::NamedLostPercent);
  lost.text = "Outpost";
  lost.value = 50;
  fallBack.conditions = {lost};
  Action wd = named(ActionType::Withdraw, "Outpost");
  wd.area2 = 1;
  fallBack.actions = {wd};
  s.triggers = {name, fallBack};
  sim.setScript(s, false);
  spawn(sim, "rus_rifleman", 1, tc(32, 32), 6);
  run(sim, 15 * 2);
  std::vector<Entity> outpost = sim.named("Outpost");
  REQUIRE(outpost.size() == 6);
  CHECK(sim.namedLostPercent("Outpost") == 0);
  Command kill;
  kill.type = CommandType::Kill;
  kill.units = {outpost[0], outpost[1], outpost[2]};
  sim.queue(kill);
  run(sim, 15 * 2);
  CHECK(sim.namedLostPercent("Outpost") == 50);
  // They fall back at a forced march and hold.
  outpost = sim.named("Outpost");
  REQUIRE(outpost.size() == 3);
  CHECK(sim.registry().get<COrder>(outpost[0]).type == OrderType::Move);
  CHECK(sim.registry().get<CUnit>(outpost[0]).stance == Stance::HoldGround);
  run(sim, 15 * 25);
  CHECK(sim.registry().get<CPosition>(outpost[0]).x > 45 * T);
  // A German patrol comes up; the remnant gives up to it.
  spawn(sim, "ger_rifleman", 0, tc(48, 32), 2);
  run(sim, 3);
  Action sur = named(ActionType::Surrender, "Outpost");
  sim.luaPerform(sur);
  run(sim, 2);
  CHECK(sim.prisonersHeld(0) == 3);
  Condition held = script::makeCondition(CondType::PrisonersAtLeast);
  held.player = 0;
  held.value = 3;
  CHECK(sim.luaTest(held));
  // Prisoners are nobody's force now, and nobody shoots them.
  CHECK(sim.countUnits(1, -1, -1) == 0);
  CHECK((sim.scriptFlags(outpost[0]) & kScriptUntargetable) != 0);
  // The guards walk to the camp; the prisoners follow them in.
  std::vector<Entity> guards;
  for (Entity e : owned(sim, 0)) guards.push_back(e);
  Command march;
  march.type = CommandType::Move;
  march.player = 0;
  march.units = guards;
  march.target = tc(12, 12);
  sim.queue(march);
  run(sim, 15 * 130);
  CHECK(sim.counter("prisoners_in_camp") >= 1);
  held.area = 2;
  held.value = 1;
  CHECK(sim.luaTest(held));
}

TEST_CASE("set pieces: prisoners left unguarded are freed by their own side") {
  Map map(64, 64, 100);
  Simulation sim(map, rules().types, rules().weapons, 1);
  ScenarioScript s;
  s.areas = {{"Field", 20, 20, 24, 24}};
  sim.setScript(s, false);
  spawn(sim, "rus_rifleman", 1, tc(22, 22), 2);
  spawn(sim, "ger_rifleman", 0, tc(26, 22), 1);
  run(sim, 2);
  std::vector<Entity> men = owned(sim, 1);
  REQUIRE(men.size() == 2);
  Command noFire;
  noFire.type = CommandType::SetStance;
  noFire.player = 0;
  noFire.stance = Stance::HoldFire;
  noFire.units = owned(sim, 0);
  sim.queue(noFire);
  sim.tick();
  sim.surrender(men);
  CHECK(sim.prisonersHeld(0) == 2);
  // The guard goes; a Soviet squad arrives.
  Command away;
  away.type = CommandType::Remove;
  away.units = owned(sim, 0);
  sim.queue(away);
  spawn(sim, "rus_rifleman", 1, tc(23, 23), 2);
  run(sim, 15 * 3);
  CHECK(sim.prisonersHeld(0) == 0);
  CHECK(sim.counter("prisoners_freed") == 2);
  CHECK(sim.condition(men[0])->posture == Posture::Standing);
  CHECK(sim.countUnits(1, -1, -1) == 4);
}

TEST_CASE("set pieces: reinforcement call-ins cost supplies, wait between calls, and run out") {
  Map map(64, 64, 100);
  Simulation sim(map, rules().types, rules().weapons, 1);
  ScenarioScript s;
  s.areas = {{"West edge", 0, 30, 2, 34}, {"Village", 30, 30, 34, 34}};
  Reinforcement r;
  r.name = "Panzergrenadiers";
  r.player = 0;
  r.units = "ger_rifleman*4, ger_mg_team";
  r.cost = 100;
  r.cooldown = 30;
  r.charges = 2;
  r.area = 0;
  r.target = 1;
  s.reinforcements = {r};
  sim.setScript(s, false);
  Command money;
  money.type = CommandType::SetCredits;
  money.player = 0;
  money.amount = 250;
  sim.queue(money);
  sim.tick();
  CHECK(sim.canCallReinforcements(0, 0));
  std::string why;
  CHECK_FALSE(sim.canCallReinforcements(1, 0, &why));
  Command call;
  call.type = CommandType::CallReinforcements;
  call.player = 0;
  call.amount = 0;
  sim.queue(call);
  sim.tick();
  bool arrived = false;
  for (const SimEvent& e : sim.events()) arrived = arrived || (e.type == EventType::ReinforcementsArrived && e.amount == 5 && e.text == "Panzergrenadiers");
  CHECK(arrived);
  CHECK(sim.countUnits(0, -1, -1) == 5);
  CHECK(sim.playerState(0).credits == 150);
  CHECK(sim.registry().get<COrder>(owned(sim, 0)[0]).type == OrderType::AttackMove);
  // Not again until the wait is over.
  CHECK_FALSE(sim.canCallReinforcements(0, 0, &why));
  CHECK(why == "not ready yet");
  sim.queue(call);
  sim.tick();
  CHECK(sim.countUnits(0, -1, -1) == 5);
  run(sim, 15 * 31);
  CHECK(sim.canCallReinforcements(0, 0));
  sim.queue(call);
  sim.tick();
  CHECK(sim.countUnits(0, -1, -1) == 10);
  run(sim, 15 * 31);
  CHECK_FALSE(sim.canCallReinforcements(0, 0, &why));  // two charges: none left (and too poor)
  // A script may still bring them in, free.
  Action free = script::makeAction(ActionType::CallReinforcements);
  free.value = 0;
  sim.luaPerform(free);
  CHECK(sim.countUnits(0, -1, -1) == 15);
}

TEST_CASE("set pieces: veterancy only where the mission asks for it; the core force arrives named, with its experience") {
  Map map(64, 64, 100);
  Simulation sim(map, rules().types, rules().weapons, 1);
  ScenarioScript s;
  sim.setScript(s, false);
  spawn(sim, "ger_rifleman", 0, tc(10, 10));
  run(sim, 2);
  const Entity e = owned(sim, 0)[0];
  sim.addExperience(e.index, 400);
  CHECK(sim.rank(e.index) == 0);  // off: no ranks, and no change to the battle
  s.veterancy = true;
  sim.setScript(s, true);
  CHECK(sim.rank(e.index) == 2);
  sim.addExperience(e.index, 400);
  CHECK(sim.rank(e.index) == 3);
  // The core force: named "core:<id>", with the experience they had.
  Command core;
  core.type = CommandType::DeployCore;
  core.player = 0;
  SpawnSpec a;
  a.type = static_cast<uint16_t>(rules().types.find("ger_rifleman"));
  a.owner = 0;
  a.pos = tc(20, 20);
  SpawnSpec b = a;
  b.type = static_cast<uint16_t>(rules().types.find("ger_mg_team"));
  b.pos = tc(21, 20);
  core.spawns = {a, b};
  core.text = "k1=350,k2=40";
  sim.queue(core);
  sim.tick();
  REQUIRE(sim.named("core:k1").size() == 1);
  REQUIRE(sim.named("core:k2").size() == 1);
  CHECK(sim.rank(sim.named("core:k1")[0].index) == 2);
  CHECK(sim.rank(sim.named("core:k2")[0].index) == 0);
  // Set pieces go to the file and back.
  s.civilians.push_back({"Farmers", 0, 5, CivilianZone::Farm, -1, false});
  s.emitters.push_back({0, "fire", 12, 60});
  s.reinforcements.push_back({"Relief", 0, "ger_rifleman*3", 50, 60, 1, 0, -1});
  s.warAmbience = 2;
  s.prisonCamp = 0;
  s.coreSlots = 8;
  s.coreAreas = {0};
  s.coreRecruit = true;
  const ScenarioScript back = scriptFromJson(scriptToJson(s, nullptr), nullptr);
  REQUIRE(back.civilians.size() == 1);
  CHECK(back.civilians[0].kind == CivilianZone::Farm);
  CHECK_FALSE(back.civilians[0].returns);
  CHECK(back.emitters[0].sound == "fire");
  CHECK(back.reinforcements[0].units == "ger_rifleman*3");
  CHECK(back.reinforcements[0].charges == 1);
  CHECK(back.warAmbience == 2);
  CHECK(back.prisonCamp == 0);
  CHECK(back.veterancy);
  CHECK(back.coreSlots == 8);
  CHECK(back.coreAreas == std::vector<int32_t>{0});
  CHECK(back.coreRecruit);
  CHECK(scriptToJson(ScenarioScript{}, nullptr).contains("set_pieces") == false);
}

#include <filesystem>

#include "campaign.hpp"

TEST_CASE("set pieces: the core force after a mission - the dead gone, the wounded sitting out, recruits, ranks and medals") {
  using namespace legion;
  CoreForce f;
  f.units = {{"u1", "ger_rifleman", "Weber", 280, 2, false, 0, {}},
             {"u2", "ger_mg_team", "Kranz", 50, 5, false, 0, {}},
             {"u3", "ger_rifleman", "Hahn", 120, 1, true, 1, {}}};
  f.nextId = 4;
  CoreReturn back;
  back.units = {{"u1", "ger_rifleman", 320, 0.9f, ""}, {"u2", "ger_mg_team", 90, 0.2f, ""}, {"", "ger_halftrack", 40, 0.7f, "Half-track"},
                {"", "ger_rifleman", 0, 0.0f, "Grenadier"}};
  const std::vector<std::string> lines = recordCore(f, back, {"u1", "u2"});
  REQUIRE(f.units.size() == 4);
  const CoreUnit& weber = f.units[0];
  CHECK(weber.xp == 320);
  CHECK(weber.rank() == 2);
  CHECK(weber.missions == 3);
  CHECK(std::find(weber.medals.begin(), weber.medals.end(), "Gallantry Star") != weber.medals.end());
  CHECK(std::find(weber.medals.begin(), weber.medals.end(), "Steadfast Ribbon") != weber.medals.end());
  const CoreUnit& kranz = f.units[1];
  CHECK(kranz.wounded);
  CHECK(kranz.missions == 6);
  CHECK(std::find(kranz.medals.begin(), kranz.medals.end(), "Campaign Bar") != kranz.medals.end());
  CHECK(std::find(kranz.medals.begin(), kranz.medals.end(), "Wound Badge") != kranz.medals.end());
  CHECK_FALSE(f.units[2].wounded);  // Hahn sat this one out: fit again
  CHECK(f.units[3].id == "u4");
  CHECK(f.units[3].name == "Half-track 4");
  CHECK(std::any_of(lines.begin(), lines.end(), [](const std::string& l) { return l == "Weber is now Veteran"; }));
  // A unit lost is gone.
  CoreReturn lost;
  lost.units = {{"u1", "ger_rifleman", 0, 0.0f, ""}};
  recordCore(f, lost, {"u1"});
  CHECK(std::none_of(f.units.begin(), f.units.end(), [](const CoreUnit& u) { return u.id == "u1"; }));
  // Kept in progress.json.
  CampaignProgress p;
  p.core["test"] = f;
  p.core["test"].emblem = "pine";
  const std::string path = (std::filesystem::temp_directory_path() / "legion_core_test.json").string();
  REQUIRE(p.save(path));
  CampaignProgress q;
  REQUIRE(q.load(path));
  REQUIRE(q.core.count("test") == 1);
  CHECK(q.core["test"].emblem == "pine");
  CHECK(q.core["test"].units.size() == f.units.size());
  CHECK(q.core["test"].units[0].medals == f.units[0].medals);
  CHECK(q.core["test"].nextId == f.nextId);
  std::filesystem::remove(path);
}
