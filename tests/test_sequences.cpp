// 9.23: cutscenes and event sequences - the kinds of event, the simulation
// playing them (actors, waits, branches, skipping, intro and outro, saving in
// the middle of a scene) and the presentation (camera, screen) at any moment.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>

#include "pioneer/map/map.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/sequence.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
constexpr int T = 256;
Vec2i tc(int x, int y) { return {x * T + 128, y * T + 128}; }

UnitTypeRegistry makeTypes() {
  UnitTypeRegistry types;
  std::string err;
  REQUIRE(types.loadJson(nlohmann::json::parse(R"({"units":[
    {"id":"rifle","model":"rifleman","speed":40,"turnTicks":0,"radius":48,"locomotor":"foot","category":"infantry"},
    {"id":"tank","model":"tank","speed":30,"turnTicks":2,"radius":110}]})"), err));
  return types;
}

MissionSequence::Event ev(int32_t at, const char* track, const char* kind, std::vector<std::pair<std::string, std::string>> params = {}) {
  const seq::Kind* k = seq::findKind(track, kind);
  REQUIRE(k);
  MissionSequence::Event e = seq::makeEvent(*k, at);
  for (auto& [key, value] : params) seq::setParam(e, key, value);
  return e;
}

void run(Simulation& sim, int ticks) {
  for (int i = 0; i < ticks; ++i) sim.tick();
}

Vec2i where(Simulation& sim, Entity e) {
  const CPosition& p = sim.registry().get<CPosition>(e);
  return {p.x, p.y};
}

// A patrol is walked to a bridge by the intro, with a radio call, an objective and a fade.
ScenarioScript patrolMission() {
  ScenarioScript s;
  s.areas = {{"Camp", 4, 4, 8, 8}, {"Bridge", 30, 30, 33, 33}, {"Wood", 50, 10, 54, 14}};
  s.paths.push_back({"Road", {{8, 8}, {20, 20}, {31, 31}}, false});
  MissionSequence q;
  q.name = "Opening";
  q.role = "intro";
  q.events = {ev(0, "screen", "fade", {{"to", "in"}, {"seconds", "2"}}),
              ev(0, "camera", "cut", {{"to", "Camp"}}),
              ev(5, "actor", "spawn", {{"unit", "Patrol"}, {"type", "rifle"}, {"count", "3"}, {"side", "0"}, {"at", "Camp"}}),
              ev(10, "actor", "move", {{"unit", "Patrol"}, {"to", "Bridge"}, {"how", "run"}}),
              ev(10, "camera", "follow", {{"unit", "Patrol"}, {"seconds", "6"}}),
              ev(20, "dialogue", "radio", {{"who", "Patrol"}, {"text", "Moving to the bridge."}}),
              ev(40, "screen", "objective", {{"text", "Hold the bridge"}, {"side", "0"}}),
              ev(60, "screen", "title", {{"text", "The Bridge"}, {"sub", "Dawn"}, {"seconds", "3"}}),
              ev(90, "flow", "end")};
  s.sequences.push_back(q);
  return s;
}
}  // namespace

TEST_CASE("sequences: every kind of event and every field has its help") {
  std::set<std::string> tracks;
  for (const script::SequenceTrack& t : script::sequenceTracks()) tracks.insert(t.id);
  std::set<std::string> seen;
  for (const seq::Kind& k : seq::kinds()) {
    INFO(k.track << "/" << k.id);
    CHECK(tracks.count(k.track) == 1);
    CHECK(std::string(k.summary).size() > 10);
    CHECK(std::string(k.example).size() > 5);
    CHECK(std::string(k.name).size() > 1);
    CHECK(seen.insert(std::string(k.track) + "/" + k.id).second);
    for (const seq::Param& p : k.params) {
      INFO(p.key);
      CHECK(std::string(p.help).size() > 5);
      CHECK(std::string(p.label).size() > 1);
      if (p.kind == seq::ParamKind::Choice) {
        CHECK(std::string(p.choices).find('|') != std::string::npos);
        CHECK(std::string(p.choices).find(p.def) != std::string::npos);
      }
    }
    // A kind that lasts says how long.
    if (k.lasts) CHECK((seq::findParam(k, "seconds") != nullptr || std::string(k.id) == "subtitle" || std::string(k.id) == "voice"));
  }
  // The track list names exactly the kinds there are.
  for (const script::SequenceTrack& t : script::sequenceTracks()) {
    std::string kinds = t.kinds;
    size_t n = 1;
    for (char c : kinds) n += c == '|';
    size_t have = 0;
    for (const seq::Kind& k : seq::kinds()) have += std::string(k.track) == t.id;
    CHECK(n == have);
  }
  // The reference describes them.
  const std::string md = script::referenceMarkdown();
  CHECK(md.find("#### The camera track") != std::string::npos);
  CHECK(md.find("**Dolly along a path** (`dolly`)") != std::string::npos);
  CHECK(md.find("play_sequence") != std::string::npos);
}

TEST_CASE("sequences: role and release go to the file and back") {
  ScenarioScript s = patrolMission();
  s.sequences[0].release = false;
  MissionSequence outro;
  outro.name = "Ending";
  outro.role = "outro";
  s.sequences.push_back(outro);
  const nlohmann::json j = scriptToJson(s, nullptr);
  const ScenarioScript back = scriptFromJson(j, nullptr);
  REQUIRE(back.sequences.size() == 2);
  CHECK(back.sequences[0].role == "intro");
  CHECK_FALSE(back.sequences[0].release);
  CHECK(back.sequences[1].role == "outro");
  CHECK(back.sequences[1].release);
  CHECK(back.sequences[0].events.size() == s.sequences[0].events.size());
  CHECK(seq::param(back.sequences[0].events[2], "unit") == "Patrol");
  // An old map with no role stays as it was; nonsense roles are dropped.
  nlohmann::json bad = j;
  bad["sequences"][0]["role"] = "middle";
  CHECK(scriptFromJson(bad, nullptr).sequences[0].role.empty());
}

TEST_CASE("sequences: the intro plays on the simulation's ticks - actors, radio, objective, letterbox") {
  UnitTypeRegistry types = makeTypes();
  WeaponRegistry weapons;
  Map map(64, 64, 100);
  Simulation sim(map, types, weapons, 1);
  sim.setScript(patrolMission(), false);
  sim.tick();
  REQUIRE(sim.sequenceRuns().size() == 1);
  CHECK(sim.cinematic(0));
  CHECK(sim.sequencePlaying(0));
  bool started = false;
  for (const SimEvent& e : sim.events()) started = started || (e.type == EventType::SequenceStarted && e.amount == 0);
  CHECK(started);
  run(sim, 15);  // 1 s: spawned and on the move
  std::vector<Entity> patrol = sim.named("Patrol");
  REQUIRE(patrol.size() == 3);
  // The scene's actors: locked from the player and kept from the computer while it plays.
  CHECK((sim.scriptFlags(patrol[0]) & (kScriptLocked | kScriptNoAi)) == (kScriptLocked | kScriptNoAi));
  CHECK(sim.registry().get<COrder>(patrol[0]).type == OrderType::Move);
  // The player's own orders don't reach them.
  Command stop;
  stop.type = CommandType::Stop;
  stop.player = 0;
  stop.units = patrol;
  sim.queue(stop);
  sim.tick();
  CHECK(sim.registry().get<COrder>(patrol[0]).type == OrderType::Move);
  // Radio at 2 s, the objective at 4 s.
  bool radio = false;
  for (int i = 0; i < 15 * 4; ++i) {
    sim.tick();
    for (const SimEvent& e : sim.events()) radio = radio || (e.type == EventType::Transmission && e.text == "Patrol: Moving to the bridge.");
  }
  CHECK(radio);
  REQUIRE(sim.objectives().size() == 1);
  CHECK(sim.objectives()[0].text == "Hold the bridge");
  CHECK(sim.sequenceTime(sim.sequenceRuns()[0]) >= 50);
  // The end at 9 s: the letterbox lifts, the patrol is the player's again, the scene counts as played.
  run(sim, 15 * 5);
  CHECK(sim.sequenceRuns().empty());
  CHECK_FALSE(sim.cinematic(0));
  CHECK(sim.sequenceTimesDone(0) == 1);
  CHECK((sim.scriptFlags(patrol[0]) & (kScriptLocked | kScriptNoAi)) == 0);
  Condition done = script::makeCondition(CondType::SequenceDone);
  done.value = 0;
  CHECK(sim.luaTest(done));
}

TEST_CASE("sequences: waits stop the timeline, wait-for waits on the world, branches jump") {
  UnitTypeRegistry types = makeTypes();
  WeaponRegistry weapons;
  Map map(64, 64, 100);
  Simulation sim(map, types, weapons, 1);
  ScenarioScript s;
  s.areas = {{"Start", 2, 2, 4, 4}, {"Goal", 30, 2, 32, 4}};
  MissionSequence q;
  q.name = "Flow";
  q.cinematic = false;
  q.events = {ev(0, "actor", "spawn", {{"unit", "Runner"}, {"type", "rifle"}, {"side", "0"}, {"at", "Start"}}),
              ev(0, "actor", "move", {{"unit", "Runner"}, {"to", "Goal"}}),
              ev(10, "flow", "wait", {{"seconds", "2"}}),
              ev(10, "flow", "wait_for", {{"test", "arrived"}, {"unit", "Runner"}, {"to", "Goal"}, {"limit", "0"}}),
              ev(20, "flow", "action", {{"do", "flag"}, {"target", "arrived"}, {"value", "1"}}),
              ev(30, "flow", "branch", {{"test", "flag"}, {"name", "arrived"}, {"value", "1"}, {"goto", "8"}}),
              ev(40, "flow", "action", {{"do", "flag"}, {"target", "wrong_way"}, {"value", "1"}}),
              ev(80, "flow", "action", {{"do", "flag"}, {"target", "jumped"}, {"value", "1"}}),
              ev(90, "flow", "end")};
  s.sequences.push_back(q);
  sim.setScript(s, false);
  sim.tick();
  CHECK(sim.sequenceRuns().empty());  // no intro: nothing plays by itself
  sim.playSequence(0);
  CHECK_FALSE(sim.cinematic(0));  // a scene in the game: no letterbox
  run(sim, 16);
  // At 1 s the timeline waits 2 s: still at about 1 s after 2 more seconds of battle.
  run(sim, 15 * 2);
  REQUIRE(sim.sequenceRuns().size() == 1);
  CHECK(sim.sequenceTime(sim.sequenceRuns()[0]) <= 11);
  // Then it waits for the runner (no limit): 8 tiles at walking pace takes a while.
  int seconds = 0;
  while (sim.flag("arrived") == 0 && seconds < 60) {
    run(sim, 15);
    ++seconds;
  }
  CHECK(sim.flag("arrived") == 1);
  CHECK(seconds > 2);
  std::vector<Entity> runner = sim.named("Runner");
  REQUIRE(runner.size() == 1);
  CHECK(where(sim, runner[0]).x >= 29 * T);
  // The branch jumps over 4 s straight to 8 s.
  run(sim, 15 * 8);
  CHECK(sim.flag("jumped") == 1);
  CHECK(sim.flag("wrong_way") == 0);
  CHECK(sim.sequenceRuns().empty());
}

TEST_CASE("sequences: skipping does at once what was still to happen in the world") {
  UnitTypeRegistry types = makeTypes();
  WeaponRegistry weapons;
  Map map(64, 64, 100);
  Simulation sim(map, types, weapons, 1);
  ScenarioScript s = patrolMission();
  // Something after a long wait that must still happen when skipped.
  s.sequences[0].events.insert(s.sequences[0].events.end() - 1, ev(70, "flow", "wait", {{"seconds", "30"}}));
  s.sequences[0].events.insert(s.sequences[0].events.end() - 1, ev(80, "actor", "spawn", {{"unit", "Relief"}, {"type", "tank"}, {"side", "0"}, {"at", "Wood"}}));
  sim.setScript(s, false);
  run(sim, 15 * 2);  // moving, not there yet
  std::vector<Entity> patrol = sim.named("Patrol");
  REQUIRE(patrol.size() == 3);
  CHECK(sim.canSkipSequence());
  // The computer can't skip; a person can.
  Command skip;
  skip.type = CommandType::SkipSequence;
  skip.player = 0;
  sim.queue(skip);
  sim.tick();
  CHECK(sim.sequenceRuns().empty());
  CHECK_FALSE(sim.cinematic(0));
  bool skipped = false;
  for (const SimEvent& e : sim.events()) skipped = skipped || (e.type == EventType::SequenceEnded && e.unitType == 1);
  CHECK(skipped);
  // The patrol is at the bridge, idle; the objective is set; the relief is there.
  for (Entity e : patrol) {
    const Vec2i p = where(sim, e);
    CHECK(std::abs(p.x - tc(31, 31).x) < 3 * T);
    CHECK(std::abs(p.y - tc(31, 31).y) < 3 * T);
    CHECK(sim.registry().get<COrder>(e).type == OrderType::Idle);
  }
  CHECK(sim.objectives().size() == 1);
  CHECK(sim.named("Relief").size() == 1);
  CHECK(sim.sequenceTimesDone(0) == 1);
}

TEST_CASE("sequences: saved in the middle of a scene, the loaded copy plays it out the same") {
  UnitTypeRegistry types = makeTypes();
  WeaponRegistry weapons;
  Map map(64, 64, 100);
  Simulation sim(map, types, weapons, 1);
  ScenarioScript s = patrolMission();
  s.sequences[0].events.insert(s.sequences[0].events.begin() + 3, ev(15, "flow", "wait", {{"seconds", "1.5"}}));
  sim.setScript(s, false);
  run(sim, 15 * 2);
  ByteWriter w;
  sim.saveState(w);
  Map copy = map;
  Simulation loaded(copy, types, weapons, 9);
  ByteReader r(w.bytes());
  std::string err;
  REQUIRE_MESSAGE(loaded.loadState(r, err), err);
  REQUIRE(loaded.sequenceRuns().size() == 1);
  CHECK(loaded.cinematic(0));
  CHECK(loaded.sequenceTime(loaded.sequenceRuns()[0]) == sim.sequenceTime(sim.sequenceRuns()[0]));
  for (int i = 0; i < 15 * 10; ++i) {
    sim.tick();
    loaded.tick();
  }
  CHECK(loaded.sequenceRuns().empty());
  CHECK(loaded.sequenceTimesDone(0) == 1);
  CHECK(loaded.stateHash() == sim.stateHash());
}

TEST_CASE("sequences: the outro holds the victory back until it has played") {
  UnitTypeRegistry types = makeTypes();
  WeaponRegistry weapons;
  Map map(64, 64, 100);
  Simulation sim(map, types, weapons, 1);
  ScenarioScript s;
  s.areas = {{"Field", 10, 10, 14, 14}};
  MissionSequence outro;
  outro.name = "Ending";
  outro.role = "outro";
  outro.events = {ev(0, "camera", "cut", {{"to", "Field"}}), ev(0, "screen", "caption", {{"text", "The end"}, {"seconds", "2"}}), ev(30, "flow", "end")};
  s.sequences.push_back(outro);
  Trigger win;
  win.name = "Win";
  win.conditions = {script::makeCondition(CondType::Timer)};
  win.conditions[0].value = 1;
  Action v = script::makeAction(ActionType::Victory);
  v.player = 0;
  win.actions = {v};
  s.triggers.push_back(win);
  sim.setScript(s, false);
  Command c;
  c.type = CommandType::Spawn;
  c.player = 0;
  c.unitType = 0;
  c.count = 1;
  c.target = tc(12, 12);
  sim.queue(c);
  run(sim, 15 * 2 + 5);
  // The trigger has fired: the outro plays, the victory waits.
  CHECK(sim.sequencePlaying(0));
  CHECK(sim.cinematic(0));
  CHECK_FALSE(sim.playerState(0).won);
  run(sim, 15 * 4);
  CHECK_FALSE(sim.sequencePlaying(0));
  CHECK(sim.playerState(0).won);
}

TEST_CASE("sequences: the camera and the screen at any moment") {
  ScenarioScript s;
  s.areas = {{"A", 0, 0, 1, 1}, {"B", 20, 0, 21, 1}};
  s.paths.push_back({"P", {{0, 10}, {10, 10}, {20, 10}}, false});
  MissionSequence q;
  q.events = {ev(0, "camera", "cut", {{"to", "A"}, {"zoom", "2"}}),
              ev(10, "camera", "pan", {{"to", "B"}, {"seconds", "4"}}),
              ev(60, "camera", "orbit", {{"seconds", "10"}, {"degrees", "90"}}),
              ev(200, "camera", "dolly", {{"path", "P"}, {"seconds", "10"}}),
              ev(300, "camera", "shake", {{"seconds", "2"}, {"strength", "80"}}),
              ev(0, "screen", "fade", {{"to", "in"}, {"seconds", "2"}}),
              ev(30, "screen", "title", {{"text", "Act I"}, {"sub", "The bridge"}, {"seconds", "4"}}),
              ev(400, "screen", "fade", {{"to", "out"}, {"seconds", "2"}}),
              ev(100, "screen", "overlay", {{"shape", "arrow"}, {"from", "A"}, {"to", "B"}, {"seconds", "0"}})};
  seq::CameraPose start;
  start.x = 50;
  start.y = 50;
  // Before anything: not active, where it was.
  seq::CameraPose p = seq::cameraAt(q, s, 0, start);
  CHECK(p.active);
  CHECK(p.x == doctest::Approx(1.0f));
  CHECK(p.zoom == doctest::Approx(2.0f));
  // Halfway through the pan (eased: exactly half way at the middle).
  p = seq::cameraAt(q, s, 30, start);
  CHECK(p.x == doctest::Approx(11.0f));
  p = seq::cameraAt(q, s, 50, start);
  CHECK(p.x == doctest::Approx(21.0f));
  // The orbit turns steadily: 45 degrees at its middle.
  p = seq::cameraAt(q, s, 110, start);
  CHECK(p.yaw == doctest::Approx(3.14159265f / 4).epsilon(0.01));
  CHECK(p.x == doctest::Approx(21.0f));  // no spot given: round where it is
  // The dolly runs through the path's points; at its end, the last point.
  p = seq::cameraAt(q, s, 300, start);
  CHECK(p.x == doctest::Approx(20.5f));
  CHECK(p.y == doctest::Approx(10.5f));
  // A shake dies away.
  CHECK(seq::cameraAt(q, s, 301, start).shake > 0.7f);
  CHECK(seq::cameraAt(q, s, 310, start).shake < 0.5f);
  CHECK(seq::cameraAt(q, s, 310, start).shake > 0.0f);
  CHECK(seq::cameraAt(q, s, 330, start).shake == 0.0f);
  // Following a unit uses the locator.
  MissionSequence f;
  f.events = {ev(0, "camera", "follow", {{"unit", "Hero"}})};
  p = seq::cameraAt(f, s, 50, start, [](const std::string& n, float& x, float& y) {
    if (n != "Hero") return false;
    x = 7;
    y = 9;
    return true;
  });
  CHECK(p.x == doctest::Approx(7.0f));
  CHECK(p.y == doctest::Approx(9.0f));

  // The screen: black at first, the picture by 2 s; the title fades in and out.
  auto items = seq::screenAt(q, s, 0);
  REQUIRE(!items.empty());
  CHECK(items[0].type == seq::ScreenItem::Fade);
  CHECK(items[0].alpha == doctest::Approx(1.0f));
  items = seq::screenAt(q, s, 25);
  CHECK(std::none_of(items.begin(), items.end(), [](const seq::ScreenItem& i) { return i.type == seq::ScreenItem::Fade; }));
  items = seq::screenAt(q, s, 50);
  auto title = std::find_if(items.begin(), items.end(), [](const seq::ScreenItem& i) { return i.type == seq::ScreenItem::Title; });
  REQUIRE(title != items.end());
  CHECK(title->text == "Act I");
  CHECK(title->sub == "The bridge");
  CHECK(title->alpha == doctest::Approx(1.0f));
  items = seq::screenAt(q, s, 69);
  title = std::find_if(items.begin(), items.end(), [](const seq::ScreenItem& i) { return i.type == seq::ScreenItem::Title; });
  REQUIRE(title != items.end());
  CHECK(title->alpha < 0.3f);
  // The overlay (0 s: to the end of the scene) and the fade out at the end.
  items = seq::screenAt(q, s, 405);
  CHECK(std::any_of(items.begin(), items.end(), [](const seq::ScreenItem& i) { return i.type == seq::ScreenItem::Arrow && i.points.size() == 2; }));
  CHECK(items[0].type == seq::ScreenItem::Fade);
  CHECK(items[0].alpha > 0.0f);
  CHECK(items[0].alpha < 0.5f);
  CHECK(seq::screenAt(q, s, 500)[0].alpha == doctest::Approx(1.0f));
  CHECK(seq::sequenceLength(q) == 420);
}

TEST_CASE("sequences: templates check clean, and the checker finds what a scene names wrongly") {
  UnitTypeRegistry types = makeTypes();
  ScenarioScript s;
  s.areas = {{"Village", 10, 10, 14, 14}, {"Hill", 30, 10, 34, 14}};
  script::CheckContext ctx;
  ctx.types = &types;
  for (const seq::Template& t : seq::templates()) {
    INFO(t.id);
    MissionSequence q = seq::makeTemplate(t.id, {"Village", "Hill"}, "Patrol");
    CHECK(q.name == t.name);
    CHECK(q.events.size() >= 4);
    CHECK(seq::sequenceLength(q) > 50);
    ScenarioScript one = s;
    one.sequences.push_back(q);
    for (const script::Issue& i : script::check(one, ctx)) CHECK_MESSAGE(i.severity != script::Issue::Error, i.text);
  }
  ScenarioScript bad = s;
  MissionSequence q;
  q.name = "Broken";
  q.events = {ev(0, "camera", "pan", {{"to", "Nowhere"}}), ev(5, "actor", "spawn", {{"unit", "X"}, {"type", "zeppelin"}, {"at", "Village"}}),
              ev(10, "actor", "move", {{"unit", "X"}}), ev(20, "flow", "action", {{"do", "trigger"}, {"target", "Missing"}})};
  MissionSequence::Event odd;
  odd.track = "camera";
  odd.kind = "spin";
  q.events.push_back(odd);
  bad.sequences.push_back(q);
  int errors = 0, warnings = 0;
  for (const script::Issue& i : script::check(bad, ctx)) {
    if (i.where != script::Issue::InSequence) continue;
    CHECK(i.index == 0);
    errors += i.severity == script::Issue::Error;
    warnings += i.severity == script::Issue::Warning;
    CHECK(i.text.find("scene 'Broken'") == 0);
  }
  CHECK(errors == 4);  // no area 'Nowhere', no type 'zeppelin', a move to nowhere, no trigger 'Missing'
  CHECK(warnings == 1);  // no 'spin' on the camera track
}
