// The Mission Maker (9.21): the new-mission wizard's templates make missions
// that pass the checker and play, for every army; test from any phase.
#include <doctest/doctest.h>

#include <map>
#include <set>

#include "../editor/src/mission_templates.hpp"
#include "mission_battle.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/sim/script_registry.hpp"

using namespace pioneer;
using namespace legion;
using testkit::Battle;
using testkit::Rules;

namespace {
MapFile templateMission(const Rules& R, MissionKind kind, const MissionSides& sides, uint64_t seed, int w = 128, int h = 128) {
  MapFile f;
  f.map.resize(w, h);
  f.map.generate(Biome::Temperate, seed, missionLayout(kind), false);
  f.map.recomputeInfo();
  MissionDraft d = buildMission(kind, f.map, R.types, sides);
  f.units = d.units;
  f.players = d.players;
  f.scriptJson = scriptToJson(d.script, &R.types).dump();
  return f;
}
}  // namespace

TEST_CASE("Mission Maker templates: every kind makes a sound mission for every army that plays") {
  Rules R;
  std::vector<std::string> armies;
  for (const FactionDef* fd : R.types.factions().playable()) armies.push_back(fd->id);
  REQUIRE(armies.size() >= 8);
  for (int k = 0; k < static_cast<int>(MissionKind::Count); ++k) {
    const MissionKind kind = static_cast<MissionKind>(k);
    const std::string kindName = missionKindInfo(kind).name;
    INFO(kindName);
    CHECK(std::string(missionKindInfo(kind).summary).size() > 10);
    for (size_t a = 0; a < armies.size(); ++a) {
      MissionSides sides;
      sides.player = armies[a];
      sides.enemy = armies[(a + 1) % armies.size()];
      if (k == static_cast<int>(MissionKind::Defend)) sides.ally = armies[(a + 2) % armies.size()];
      INFO(sides.player << " v " << sides.enemy);
      const MapFile f = templateMission(R, kind, sides, 11 + static_cast<uint64_t>(k));
      const ScenarioScript s = scriptFromJson(nlohmann::json::parse(f.scriptJson), &R.types);
      // The checker finds no errors, and every area lies on the map.
      script::CheckContext ctx;
      ctx.types = &R.types;
      ctx.map = &f.map;
      for (const UnitPlacement& u : f.units)
        if (!u.name.empty()) ctx.placedNames.push_back(u.name);
      for (const script::Issue& i : script::check(s, ctx))
        if (i.severity == script::Issue::Error) FAIL_CHECK("trigger ", i.trigger, ": ", i.text);
      for (const ScriptArea& ar : s.areas) {
        CHECK(ar.x0 >= 0);
        CHECK(ar.x1 < f.map.width());
        CHECK(ar.y1 < f.map.height());
      }
      // Our force is on the map (a landing brings it by sea).
      int mine = 0, theirs = 0;
      for (const UnitPlacement& u : f.units) (u.owner == 0 ? mine : theirs) += u.owner <= 1 ? 1 : 0;
      if (kind != MissionKind::BeachLanding) CHECK(mine >= 8);
      if (kind == MissionKind::Attack || kind == MissionKind::Breakthrough || kind == MissionKind::Raid || kind == MissionKind::BeachLanding)
        CHECK(theirs >= 5);
      if (kind != MissionKind::Empty) {
        CHECK(!s.phases.empty());
        CHECK(!s.goals.empty());
      }
      // Only for the first army (it takes a while): the mission runs a minute and a half, its first phase begins
      // and nothing is lost or won by itself in that time.
      if (a == 0) {
        Battle b(R);
        REQUIRE(b.start(f));
        b.runUntil([] { return false; }, 90);
        if (!s.phases.empty()) CHECK(b.sim->missionPhase() >= 0);
        CHECK_FALSE(b.sim->playerState(0).defeated);
      }
    }
  }
}

TEST_CASE("Mission Maker: a test from a later phase runs the phases before it and counts their goals as met") {
  Rules R;
  MissionSides sides;
  const MapFile f = templateMission(R, MissionKind::Breakthrough, sides, 21);
  Battle b(R);
  REQUIRE(b.start(f, {}, 2));
  b.runUntil([] { return false; }, 2);
  CHECK(b.sim->missionPhase() == 2);
  CHECK(b.sim->goalState(0) == 2);  // the first line, skipped
  CHECK(b.sim->goalState(1) == 2);  // the second line, skipped
  CHECK(b.sim->goalState(2) == 1);  // the breakout: open
  // From the start it begins in the first phase.
  Battle b0(R);
  REQUIRE(b0.start(f));
  b0.runUntil([] { return false; }, 2);
  CHECK(b0.sim->missionPhase() == 0);
  CHECK(b0.sim->goalState(0) == 1);
}

TEST_CASE("Mission Maker: the checker says where a problem is, and one click fixes the common ones") {
  Rules R;
  ScenarioScript s;
  s.areas.push_back({"Bridge", 10, 10, 14, 14});
  s.areas.push_back({"Far", 120, 120, 140, 140});  // beyond a 128-tile map
  Trigger off;
  off.name = "Dormant";
  off.enabled = false;
  off.conditions.push_back(script::makeCondition(CondType::Always));
  off.actions.push_back(script::makeAction(ActionType::Message));
  s.triggers.push_back(off);
  Trigger bare;
  bare.name = "Nothing to wait for";
  bare.actions.push_back(script::makeAction(ActionType::Message));
  s.triggers.push_back(bare);
  MissionWave w;
  w.name = "Raiders";
  w.area = 0;
  w.target = 0;
  w.units.push_back({R.types.find("rus_rifleman"), {2, 3, 4}});
  w.times = 3;
  s.waves.push_back(w);
  MissionGoal g;
  g.type = "reach";
  g.text = "Reach the bridge";
  g.area = 0;
  s.goals.push_back(g);
  Map map(128, 128);
  map.recomputeInfo();
  script::CheckContext ctx;
  ctx.types = &R.types;
  ctx.map = &map;
  auto find = [&](script::Issue::Fix f) {
    for (const script::Issue& i : script::check(s, ctx))
      if (i.fix == f) return i;
    return script::Issue{};
  };
  const script::Issue on = find(script::Issue::SwitchOn);
  CHECK(on.where == script::Issue::InTrigger);
  CHECK(on.index == 0);
  CHECK(find(script::Issue::AddAlways).index == 1);
  const script::Issue send = find(script::Issue::SendWave);
  CHECK(send.where == script::Issue::InWave);
  CHECK(send.index == 0);
  CHECK(find(script::Issue::WaveInterval).index == 0);
  const script::Issue edge = find(script::Issue::AreaOnMap);
  CHECK(edge.where == script::Issue::InArea);
  CHECK(edge.index == 1);
  CHECK(find(script::Issue::AddVictory).fix == script::Issue::AddVictory);
  // Every fix applies, and the problem is gone afterwards.
  for (script::Issue::Fix f : {script::Issue::SwitchOn, script::Issue::AddAlways, script::Issue::SendWave, script::Issue::WaveInterval,
                               script::Issue::AreaOnMap, script::Issue::AddVictory}) {
    INFO(script::fixLabel(f));
    const script::Issue i = find(f);
    REQUIRE(i.fix == f);
    CHECK(script::applyFix(s, i));
    CHECK(find(f).fix == script::Issue::None);
  }
  CHECK(s.triggers[0].enabled);
  CHECK(s.areas[1].x1 == 127);
  CHECK(s.waves[0].interval == 60);
}
