#pragma once
// Pioneer Editor - mission templates for the Mission Maker's new-mission wizard.
//
// A template turns a map and the sides into a mission ready to play and to
// change: areas where things happen, phases, goals, waves and triggers, and
// the forces placed on the map. Kept apart from the interface so tests can
// build every template and play it.

#include <string>
#include <vector>

#include "pioneer/map/map_io.hpp"
#include "pioneer/sim/script.hpp"

namespace pioneer {
class UnitTypeRegistry;
}

namespace legion {

enum class MissionKind : int {
  Empty = 0,     // nothing but the sides: build it yourself
  Attack,        // take a position, then hold it against the counter-attack
  Defend,        // hold a position against waves for a while
  HoldUntilRelieved,  // a clock runs; survive until the relief arrives
  Breakthrough,  // break two lines and get through to the far side
  Escort,        // get a convoy along a road through ambushes
  BeachLanding,  // land from the sea, take the beach and the bunkers behind it
  Raid,          // destroy a depot behind the lines and get out
  LastStand,     // ever heavier waves: last as long as you can
  Count
};

struct MissionKindInfo {
  const char* name;
  const char* summary;  // one line for the wizard's card
  const char* detail;   // what the template makes, for the wizard
};
const MissionKindInfo& missionKindInfo(MissionKind k);

struct MissionSides {
  std::string player = "ger";  // your army
  std::string enemy = "rus";
  std::string ally;            // "" = no ally
  int enemyDifficulty = 1;     // the enemy computer: 0 easy, 1 normal, 2 hard
  bool enemyBuilds = false;    // the enemy computer may build a base and train (false: it fights with what the mission gives it)
  int supplies = 0;            // your supplies at the start
};

struct MissionDraft {
  pioneer::ScenarioScript script;
  std::vector<pioneer::UnitPlacement> units;
  std::vector<pioneer::PlayerSetup> players;
  std::string title, description;
};

// Builds the mission on `map` (which it doesn't change). Unit types are
// picked from each army by what they are (riflemen, machine guns, tanks...),
// so every army works.
// `keepClear`: what already stands on the map (village houses): nothing is put on it.
MissionDraft buildMission(MissionKind kind, const pioneer::Map& map, const pioneer::UnitTypeRegistry& types, const MissionSides& sides,
                          const std::vector<pioneer::UnitPlacement>& keepClear = {});

// The map layout a kind needs (-1: any). A beach landing needs the sea.
int missionLayout(MissionKind kind);

}  // namespace legion
