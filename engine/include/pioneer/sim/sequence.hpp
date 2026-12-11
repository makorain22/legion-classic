#pragma once
// Pioneer Engine - cutscenes and event sequences (9.23).
//
// A sequence (MissionSequence, script.hpp) is a timeline of events on six
// tracks: camera, actor, effects, dialogue, screen and flow. This header
// holds three things, none of which needs a window:
//
//  * the kinds of event: every kind, its fields (by key, with a kind of value,
//    a default and a line of help), a summary and an example. The Mission
//    Maker's inspector, the script reference and the checks read this table;
//    a test fails if a kind or a field has no help.
//  * the presentation: where the camera is and what lies over the picture at
//    any moment of a sequence, as plain functions of the sequence and the time.
//    The game draws from them while a sequence plays, the Mission Maker while
//    the playhead is dragged, so both show the same thing.
//  * small helpers that read an event's fields (areas and paths by name or
//    number, seconds, numbers).
//
// What happens in the world (units moving, shells falling, radio, objectives)
// is done by the simulation, on its ticks: see Simulation::stepSequences.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "pioneer/sim/script.hpp"

namespace pioneer::seq {

// --- The kinds of event ------------------------------------------------------------
enum class ParamKind : uint8_t {
  Area,       // an area of the script, by name (or number)
  Path,       // a path of the mission model, by name (or number)
  UnitName,   // the name of named units
  UnitType,   // a unit type id
  Side,       // 0..7
  Seconds,    // a time in seconds (may have tenths)
  Number,
  Text,       // words shown or spoken
  Choice,     // one of `choices` ("in|out"), by word
  Flag,       // a campaign flag / counter name
  Sound,      // a sound of audio.json
  Music,      // a track or mood
  Weapon,     // a weapon id
  Trigger,    // a trigger, by name (or number)
  Sequence,   // another sequence, by name (or number)
};

struct Param {
  const char* key;
  const char* label;
  ParamKind kind;
  const char* help;
  const char* def = "";      // default ("" : empty)
  const char* choices = "";  // Choice: "a|b|c"
  bool optional = true;
};

struct Kind {
  const char* track;    // camera, actor, effects, dialogue, screen, flow
  const char* id;       // as in files ("pan")
  const char* name;     // for people ("Pan")
  const char* summary;  // what it does, one or two sentences
  const char* example;  // a use of it
  std::vector<Param> params;
  bool lasts = false;   // has "seconds": drawn as a bar on the timeline
};

const std::vector<Kind>& kinds();
const Kind* findKind(const std::string& track, const std::string& id);
const Param* findParam(const Kind& k, const std::string& key);
// A new event of this kind at `at` (tenths), its fields at their defaults.
MissionSequence::Event makeEvent(const Kind& k, int32_t at);

// --- Reading an event's fields --------------------------------------------------------
const std::string& param(const MissionSequence::Event& e, const std::string& key);  // "" if absent
void setParam(MissionSequence::Event& e, const std::string& key, const std::string& value);
float paramSeconds(const MissionSequence::Event& e, const std::string& key, float def);
int32_t paramInt(const MissionSequence::Event& e, const std::string& key, int32_t def);
// An area or path by name, or by number ("3"); -1 if none matches.
int32_t areaIndex(const ScenarioScript& s, const std::string& ref);
int32_t pathIndex(const ScenarioScript& s, const std::string& ref);
int32_t sequenceIndex(const ScenarioScript& s, const std::string& ref);
int32_t triggerIndex(const ScenarioScript& s, const std::string& ref);
// The middle of an area in tiles (x + 0.5), false if there is no such area.
bool areaCentre(const ScenarioScript& s, const std::string& ref, float& x, float& y);
// How long a sequence runs: the end of its last event, or its "end" event (tenths).
int32_t sequenceLength(const MissionSequence& q);
// The event's own length in tenths ("seconds", else what its kind takes by default; 0: a moment).
int32_t eventLength(const MissionSequence::Event& e);

// --- The presentation ------------------------------------------------------------------
// Where the camera is. Positions in tiles; zoom 1 is the player's own; yaw is
// added to the camera's turn when the sequence began (radians); pitch in
// degrees above the horizon (NaN: as the player had it).
struct CameraPose {
  bool active = false;  // some camera event has begun
  float x = 0, y = 0;
  float zoom = 1.0f;
  float yaw = 0.0f;
  float pitch = -1.0f;  // < 0: as the player had it
  float shake = 0.0f;   // 0..1, the strength of a shake now
  bool cut = false;     // the latest event was a cut (no easing toward it)
};
// Finds where a named unit is now (tiles); false if none is alive.
using UnitLocator = std::function<bool(const std::string& name, float& x, float& y)>;
// The camera `t` tenths into the sequence (fractions for smooth motion between ticks); `start` is where the camera was when
// it began (zoom 1, yaw 0).
CameraPose cameraAt(const MissionSequence& q, const ScenarioScript& s, float t, CameraPose start,
                    const UnitLocator& units = {});

struct ScreenItem {
  enum Type : uint8_t { Fade, Title, Caption, Subtitle, Arrow, Line, Ring, Letterbox } type = Title;
  std::string text, sub;  // title and subtitle; caption; speaker and words
  float alpha = 1.0f;     // how far it has faded in (0..1)
  uint32_t colour = 0;    // 0xAABBGGRR; 0: the default for the type
  std::vector<std::pair<float, float>> points;  // arrows, lines and rings, in tiles
  float radius = 0;       // rings, in tiles
  uint8_t place = 0;      // captions: 0 bottom left, 1 top left, 2 middle
};
// Everything over the picture `t` tenths into the sequence (fades, titles,
// captions, subtitles, map overlays; letterbox for scenes that ask for it).
std::vector<ScreenItem> screenAt(const MissionSequence& q, const ScenarioScript& s, float t);

// --- Templates (the library of 7e O) ---------------------------------------------------
// Ready-made sequences a mission maker starts from, built round the areas given
// (by name; the first is the main place). Ids: flyover, column, bridge, ambush,
// surrender, barrage.
struct Template {
  const char* id;
  const char* name;
  const char* summary;
};
const std::vector<Template>& templates();
MissionSequence makeTemplate(const std::string& id, const std::vector<std::string>& areas, const std::string& unitName);

}  // namespace pioneer::seq
