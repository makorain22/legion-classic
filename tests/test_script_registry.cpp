// Pioneer part 4: the script registry - every condition and action described
// once, the script checker, and the reference document written from it.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

#include "pioneer/map/map.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/unit_types.hpp"
#include "pioneer/sim/weapons.hpp"

using namespace pioneer;

TEST_CASE("script registry: every condition and action is described, with help for itself and each field") {
  REQUIRE(script::conditions().size() == static_cast<size_t>(CondType::Count));
  REQUIRE(script::actions().size() == static_cast<size_t>(ActionType::Count));
  std::set<std::string> ids;
  for (const auto* list : {&script::conditions(), &script::actions()})
    for (size_t i = 0; i < list->size(); ++i) {
      const script::Entry& e = (*list)[i];
      CAPTURE(e.id);
      CHECK(e.type == static_cast<int>(i));
      CHECK(std::string(e.id).size() > 2);
      CHECK(std::string(e.name).size() > 2);
      CHECK(std::string(e.group).size() > 2);
      CHECK(std::string(e.summary).size() > 15);
      CHECK(std::string(e.example).size() > 5);
      CHECK(ids.insert(std::string(e.action ? "a:" : "c:") + e.id).second);
      std::set<int> slots;
      for (const script::Field& f : e.fields) {
        CHECK(std::string(f.label).size() > 1);
        CHECK(std::string(f.help).size() > 5);
        CHECK(std::string(f.key).size() > 1);
        CHECK(slots.insert(static_cast<int>(f.slot)).second);  // no slot used twice
        if (f.kind == script::Kind::Choice) CHECK(std::string(f.choices).find('|') != std::string::npos);
        if (f.slot != script::Slot::Text) CHECK(f.min <= f.max);
      }
      if (e.action) {
        CHECK(script::findAction(e.id) == &e);
        CHECK(e.takesUnits == actionTakesUnits(static_cast<ActionType>(i)));
      } else {
        CHECK(script::findCondition(e.id) == &e);
      }
    }
  CHECK(script::findAction("no_such_action") == nullptr);
  // Defaults land in the right members.
  const Action spawn = script::makeAction(ActionType::SpawnUnits);
  CHECK(spawn.value == 5);
  CHECK(spawn.player == 0);
  const Action msg = script::makeAction(ActionType::Message);
  CHECK(msg.player == ANY_PLAYER);
  const Condition diff = script::makeCondition(CondType::DifficultyAtLeast);
  CHECK(diff.value == 2);
  CHECK(script::entry(ActionType::AttackMove).field(script::Slot::Area2) != nullptr);
  CHECK(script::entry(ActionType::AttackMove).fieldByKey("text")->optional);  // units by name
}

TEST_CASE("script check: finds what is wrong with a script and says where") {
  ScenarioScript s;
  s.areas.push_back({"Bridge", 10, 10, 14, 14});
  s.areas.push_back({"Unused", 2, 2, 3, 3});
  Trigger t;
  t.name = "Wave";
  Condition c = script::makeCondition(CondType::UnitsInArea);
  c.area = 7;  // no such area
  t.conditions.push_back(c);
  Condition named = script::makeCondition(CondType::NamedDead);
  named.text = "Adlr";  // never named
  t.conditions.push_back(named);
  Action spawn = script::makeAction(ActionType::SpawnUnits);
  spawn.area = 0;  // but no unit type
  t.actions.push_back(spawn);
  Action done = script::makeAction(ActionType::CompleteObjective);
  done.value = 3;  // nothing adds objectives
  t.actions.push_back(done);
  Action fire = script::makeAction(ActionType::FireTrigger);
  fire.trigger = 0;  // itself
  t.actions.push_back(fire);
  s.triggers.push_back(t);
  Trigger off;
  off.name = "Never";
  off.enabled = false;
  off.conditions.push_back(script::makeCondition(CondType::Always));
  s.triggers.push_back(off);

  const std::vector<script::Issue> issues = script::check(s, {});
  auto has = [&](script::Issue::Severity sev, const char* part, int trig) {
    for (const script::Issue& i : issues)
      if (i.severity == sev && i.trigger == trig && i.text.find(part) != std::string::npos) return true;
    return false;
  };
  CHECK(has(script::Issue::Error, "area 7 does not exist", 0));
  CHECK(has(script::Issue::Warning, "nothing is ever named 'Adlr'", 0));
  CHECK(has(script::Issue::Error, "no unit type chosen", 0));
  CHECK(has(script::Issue::Warning, "only adds 0", 0));
  CHECK(has(script::Issue::Error, "fires itself", 0));
  CHECK(has(script::Issue::Warning, "switched off and nothing switches it on", 1));
  CHECK(has(script::Issue::Warning, "has no actions", 1));
  CHECK(has(script::Issue::Note, "area 'Unused' is not used", -1));
  CHECK(has(script::Issue::Note, "no Victory action", -1));

  // The clock-hiding trap, and a way that doesn't exist.
  ScenarioScript s2;
  s2.areas.push_back({"West", 2, 2, 6, 6});
  s2.areas.push_back({"East", 50, 2, 56, 6});
  Trigger stop;
  stop.name = "Charges found";
  stop.conditions.push_back(script::makeCondition(CondType::Always));
  Action st = script::makeAction(ActionType::StopCountdown);
  st.text = "Demolition";
  stop.actions.push_back(st);
  Action go = script::makeAction(ActionType::MoveUnits);
  go.area = 0;
  go.area2 = 1;
  stop.actions.push_back(go);
  Action start = script::makeAction(ActionType::Countdown);
  start.text = "Demolition";
  stop.actions.push_back(start);
  s2.triggers.push_back(stop);
  Trigger blown;
  blown.name = "Bridge blown";
  Condition cd = script::makeCondition(CondType::CountdownDone);
  cd.text = "Demolition";
  blown.conditions.push_back(cd);
  blown.actions.push_back(script::makeAction(ActionType::Victory));
  s2.triggers.push_back(blown);
  Map map(64, 32, 100);
  for (int y = 0; y < map.height(); ++y) map.setBlock(30, y, 7);  // a wall from edge to edge
  script::CheckContext ctx;
  ctx.map = &map;
  const std::vector<script::Issue> i2 = script::check(s2, ctx);
  bool trap = false, noWay = false, errors = false;
  for (const script::Issue& i : i2) {
    trap = trap || (i.trigger == 1 && i.text.find("never sees it run out") != std::string::npos);
    noWay = noWay || i.text.find("can't get from 'West' to 'East'") != std::string::npos;
    errors = errors || i.severity == script::Issue::Error;
  }
  CHECK(trap);
  CHECK(noWay);
  CHECK_FALSE(errors);
}

TEST_CASE("script check: every mission that ships has no errors") {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  std::string err;
  const std::string rules = LEGION_RULES_DIR;
  REQUIRE(weapons.loadFile(rules + "weapons.json", err));
  REQUIRE(types.loadFile(rules + "units.json", err));
  REQUIRE(types.loadFile(rules + "buildings.json", err));
  REQUIRE(types.loadFactionsFile(rules + "factions.json", err));
  int missions = 0, triggers = 0, warnings = 0, notes = 0, errors = 0;
  std::map<std::string, int> kinds;
  // The shipped content and the shelved campaigns (extras, 9.21).
  std::vector<std::filesystem::path> files;
  for (const std::string root : {std::string(LEGION_CONTENT_DIR), std::string(LEGION_CONTENT_DIR) + "../extras/"})
    for (const auto& e : std::filesystem::recursive_directory_iterator(root))
      if (e.path().extension() == ".lmap") files.push_back(e.path());
  std::sort(files.begin(), files.end());
  for (const std::filesystem::path& path : files) {
    MapFile mf;
    REQUIRE_MESSAGE(loadMap(path.string(), mf, err), err);
    if (mf.scriptJson.empty()) continue;
    const ScenarioScript s = scriptFromJson(nlohmann::json::parse(mf.scriptJson), &types);
    if (s.triggers.empty()) continue;
    ++missions;
    triggers += static_cast<int>(s.triggers.size());
    script::CheckContext ctx;
    ctx.types = &types;
    ctx.map = &mf.map;
    for (const UnitPlacement& u : mf.units)
      if (!u.name.empty()) ctx.placedNames.push_back(u.name);
    for (const script::Issue& i : script::check(s, ctx)) {
      if (i.severity == script::Issue::Error) {
        ++errors;
        FAIL_CHECK(path.filename().string(), " trigger ", i.trigger, ": ", i.text);
      } else if (i.severity == script::Issue::Warning) {
        ++warnings;
        // Group by the message with names and numbers taken out.
        std::string k = i.text.substr(0, i.text.find('\''));
        ++kinds[k.substr(0, 60)];
      } else {
        ++notes;
      }
    }
  }
  CHECK(missions >= 70);
  CHECK(errors == 0);
  std::string top;
  for (const auto& [k, n] : kinds)
    if (n >= 3) top += "\n    " + std::to_string(n) + " x " + k;
  MESSAGE(missions, " missions, ", triggers, " triggers: ", warnings, " warnings, ", notes, " notes", top);
}

TEST_CASE("script reference: docs/SCRIPT_REFERENCE.md is what the registry says") {
  const std::string path = std::string(LEGION_CONTENT_DIR) + "../docs/SCRIPT_REFERENCE.md";
  const std::string now = script::referenceMarkdown();
  if (std::getenv("LEGION_WRITE_DOCS")) std::ofstream(path, std::ios::binary) << now;
  std::ifstream in(path, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  std::string onDisk = ss.str();
  onDisk.erase(std::remove(onDisk.begin(), onDisk.end(), '\r'), onDisk.end());  // a Windows checkout has CRLF line ends
  CHECK_MESSAGE(onDisk == now, "docs/SCRIPT_REFERENCE.md is out of date: run the tests once with LEGION_WRITE_DOCS=1");
  CHECK(now.find("#### Spawn units (`spawn_units`)") != std::string::npos);
}

TEST_CASE("script registry: any line can be put into words") {
  ScenarioScript s;
  s.phases.resize(2);
  s.phases[1].name = "Assault";
  MissionWave w;
  w.name = "Raiders";
  s.waves.push_back(w);
  Action a = script::makeAction(ActionType::GotoPhase);
  a.value = 1;
  CHECK(script::describe(a, &s).find("Assault") != std::string::npos);
  CHECK(script::describe(a, nullptr).find("1") != std::string::npos);
  a = script::makeAction(ActionType::SendWave);
  a.value = 0;
  CHECK(script::describe(a, &s).find("Raiders") != std::string::npos);
  // Every line of the registry gives a sentence that starts with its name, set or not.
  for (const script::Entry& e : script::actions()) {
    const Action made = script::makeAction(static_cast<ActionType>(e.type));
    CHECK(script::describe(made, &s).rfind(e.name, 0) == 0);
  }
  for (const script::Entry& e : script::conditions()) {
    const Condition made = script::makeCondition(static_cast<CondType>(e.type));
    CHECK(script::describe(made, &s).rfind(e.name, 0) == 0);
  }
  Action bad;
  bad.type = ActionType::Count;
  CHECK(script::describe(bad) == "unknown action");
}

TEST_CASE("sentences: every condition and action reads as a sentence whose blanks are its fields") {
  using namespace pioneer::script;
  int lines = 0;
  for (const std::vector<Entry>* list : {&conditions(), &actions()})
    for (const Entry& e : *list) {
      const std::string id = e.id;
      INFO(id);
      REQUIRE(std::string(sentence(e)).size() > 0);
      ++lines;
      std::set<int> named;
      bool units = false;
      for (const SentencePart& p : sentenceParts(e)) {
        CHECK_MESSAGE(p.field != -2, (id + ": a blank names no field: {" + p.text + "}"));
        if (p.field >= 0) {
          named.insert(p.field);
          const Field& f = e.fields[static_cast<size_t>(p.field)];
          if (!p.words.empty()) {
            // Words by value: one for each value the field can take.
            CHECK((f.kind == Kind::Bool || f.kind == Kind::Choice || f.kind == Kind::Int || f.kind == Kind::Seconds));  // numbers: words for the first few values
            if (f.kind == Kind::Bool) CHECK(p.words.size() == 2);
            if (f.kind == Kind::Choice) CHECK(static_cast<int>(p.words.size()) == f.max - f.min + 1);
          }
        }
        units |= p.units;
      }
      CHECK_MESSAGE(units == e.takesUnits, (id + ": {units} is for the actions that pick units"));
      std::vector<int> pick = unitPickFields(e);
      // Every field a mission maker must set is in the sentence (or chosen with the units).
      for (size_t i = 0; i < e.fields.size(); ++i) {
        const Field& f = e.fields[i];
        if (f.optional || f.slot == Slot::Scaled) continue;
        const bool inPick = std::find(pick.begin(), pick.end(), static_cast<int>(i)) != pick.end();
        CHECK_MESSAGE((named.count(static_cast<int>(i)) || inPick), (id + ": field '" + std::string(f.key) + "' is not in the sentence"));
      }
    }
  CHECK(lines == static_cast<int>(CondType::Count) + static_cast<int>(ActionType::Count));

  // Filled in from a script.
  ScenarioScript s;
  s.areas.push_back({"Bridge", 10, 10, 14, 14});
  s.phases.push_back({});
  s.phases.push_back({});
  s.phases[1].name = "Across the river";
  SentenceContext ctx;
  ctx.script = &s;
  ctx.sideNames = {"Germany", "Soviet Union"};
  Condition c = makeCondition(CondType::UnitsInArea);
  c.player = 0;
  c.area = 0;
  c.value = 3;
  CHECK(sentenceText(c, ctx) == "Germany has at least 3 units in Bridge");
  Condition t = makeCondition(CondType::Timer);
  t.value = 150;
  CHECK(sentenceText(t, ctx) == "2 min 30 s have passed");
  Action go = makeAction(ActionType::GotoPhase);
  go.value = 1;
  CHECK(sentenceText(go, ctx) == "phase 'Across the river' begins");
  Action inv = makeAction(ActionType::SetInvulnerable);
  inv.text = "Tiger";
  inv.value = 1;
  CHECK(sentenceText(inv, ctx) == "the units called 'Tiger' can't be hurt");
  inv.text.clear();
  inv.player = 1;
  inv.area = 0;
  CHECK(sentenceText(inv, ctx) == "Soviet Union's units in Bridge can't be hurt");
  Trigger tr;
  tr.conditions = {c, t};
  tr.actions = {go};
  CHECK(triggerSentence(tr, ctx) == "When Germany has at least 3 units in Bridge and 2 min 30 s have passed: phase 'Across the river' begins.");
}
