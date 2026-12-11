#pragma once
// Pioneer Engine - the script registry.
//
// Every condition and action a mission can use is described here once: its
// id, name and group, the fields it reads (which slot of Condition / Action,
// what kind of value, its range and default) and what it does, with an
// example and the usual mistakes. The editor's panels and help, the script
// reference (docs/SCRIPT_REFERENCE.md is written from it), validation, and
// the Lua bridge (an action called by id with a table of fields) all read
// this one table. A test fails if an entry is missing or has no help.

#include <cstdint>
#include <string>
#include <vector>

#include "pioneer/sim/script.hpp"

namespace pioneer {
class Map;
class UnitTypeRegistry;
}  // namespace pioneer

namespace pioneer::script {

// Which member of Condition / Action a field lives in.
enum class Slot : uint8_t { Player, Player2, Area, Area2, Value, UnitType, Trigger, Order, Text, Scaled };

// What a field means, for the editor's widget and for checking.
enum class Kind : uint8_t {
  Player,       // a side, 0..7
  PlayerOrAny,  // a side, or everyone (ANY_PLAYER)
  Area,         // an area of the script (required)
  AreaOrMap,    // an area, or -1 for the whole map / none
  Int,
  Seconds,
  Percent,
  Bool,         // 0 or 1
  Choice,       // one of `choices` ("easy|normal|hard"), by position
  UnitType,     // a unit or building type; -1 = any
  Trigger,      // another trigger of the script
  Order,        // a kind of order (orderId)
  Text,         // words shown to the player
  UnitName,     // the name of named units
  Countdown,    // the name of a countdown
  Counter,      // the name of a mission counter
  Flag,         // the name of a campaign flag
  Marker,       // the name of a map marker
  Objective,    // an objective's number (the first one added is 0)
  Sound,        // a sound of audio.json
  Music,        // a track, or a mood
  Weapon,       // a weapon id
  Interface,    // an interface element ("tab.train", "build:<id>"...)
  AiBehaviour,  // build, train, attack, raid, capture, fortify, scout, repair
  Phase,        // a phase of the mission model, by number
  Wave,         // a wave of the mission model, by number
  Path,         // a path of the mission model, by number
  Goal,         // a goal of the mission model, by number
  TimeOfDay,    // a time of day, "hh:mm" (text)
  Weather,      // a kind of weather by id: clear, fair, overcast... (text)
  Support,      // a call-in of the rules by id ("ger_stuka"), or "all" where the action allows (text)
  UnitList,     // units and how many: "ger_rifleman*6, ger_halftrack" (text)
  Sequence,     // a sequence of the mission model, by number (9.23)
};

struct Field {
  Slot slot = Slot::Value;
  Kind kind = Kind::Int;
  const char* key = "";      // the name in files and in Lua ("player", "area", "value"...)
  const char* label = "";    // for people
  const char* help = "";     // one line
  int32_t def = 0, min = INT32_MIN, max = INT32_MAX;
  const char* choices = "";  // Kind::Choice: "a|b|c"
  bool optional = false;     // may be left empty / unset
};

struct Entry {
  bool action = false;
  int type = 0;               // CondType or ActionType
  const char* id = "";        // as in files
  const char* name = "";      // as in the editor
  const char* group = "";     // the editor's menu it sits under
  const char* summary = "";   // one sentence: what it does or tests
  const char* example = "";   // a use of it, in words
  const char* pitfalls = "";  // the usual mistakes (may be empty)
  bool takesUnits = false;    // picks units by name (text) or by side, area and type
  std::vector<Field> fields;
  const Field* field(Slot s) const;
  const Field* fieldByKey(const std::string& key) const;
};

const std::vector<Entry>& conditions();  // indexed by CondType
const std::vector<Entry>& actions();     // indexed by ActionType
const Entry& entry(CondType t);
const Entry& entry(ActionType t);
// By id ("units_in_area"); null if there is none.
const Entry* findCondition(const std::string& id);
const Entry* findAction(const std::string& id);

// Reading and writing a field through its slot (numbers; Text goes through text()).
int32_t get(const Condition& c, Slot s);
int32_t get(const Action& a, Slot s);
void set(Condition& c, Slot s, int32_t v);
void set(Action& a, Slot s, int32_t v);
// A condition or action with every field at its default.
Condition makeCondition(CondType t);
Action makeAction(ActionType t);
// A line in plain words from the registry alone: the name and what its
// fields are set to ("Send a wave: wave Raiders"). For lists in tools, where
// no hand-written sentence exists for a line. `script` gives names to areas,
// triggers, phases, waves, paths and goals (may be null: numbers then).
std::string describe(const Condition& c, const ScenarioScript* script = nullptr);
std::string describe(const Action& a, const ScenarioScript* script = nullptr);

// --- Sentences (9.21) -----------------------------------------------------------
// Every line as a sentence with blanks, for the Mission Maker: "{player} has
// at least {value} {unit} in {area}". A blank names a field by its key;
// `{key:a|b|c}` gives the words for a yes/no or choice by value; `{units}`
// is the units an action picks (by name, or by side, area and type).
struct SentencePart {
  std::string text;                // plain words, or the blank's key
  int field = -1;                  // the field a blank stands for (index into Entry::fields); -1 plain text or {units}
  std::vector<std::string> words;  // words by value, for yes/no and choices
  bool units = false;              // the {units} blank
  bool blank() const { return field >= 0 || units; }
};
const char* sentence(const Entry& e);  // the template; "" if the entry has none
std::vector<SentencePart> sentenceParts(const Entry& e);
// The fields the {units} blank stands for: an action's unit-picking fields that
// the sentence doesn't name on their own.
std::vector<int> unitPickFields(const Entry& e);
// Names for the words in a sentence.
struct SentenceContext {
  const ScenarioScript* script = nullptr;
  const UnitTypeRegistry* types = nullptr;
  std::vector<std::string> sideNames;  // "Germany"...; empty: "side 1", "side 2"...
};
// What a blank says now ("Side 2", "the Bridge", "5", "2 min", "any units").
std::string blankWords(const Entry& e, const SentencePart& part, const Condition& c, const SentenceContext& ctx);
std::string blankWords(const Entry& e, const SentencePart& part, const Action& a, const SentenceContext& ctx);
// The whole line as a sentence, blanks filled in.
std::string sentenceText(const Condition& c, const SentenceContext& ctx);
std::string sentenceText(const Action& a, const SentenceContext& ctx);
// A trigger as one sentence: "When ... and ..., ... and ...".
std::string triggerSentence(const Trigger& t, const SentenceContext& ctx);

// --- Checking a script --------------------------------------------------------
struct Issue {
  enum Severity : uint8_t { Note, Warning, Error };
  // What it is about, beyond a trigger (9.21: the Mission Maker shows it there).
  enum Where : uint8_t { InScript = 0, InTrigger, InPhase, InWave, InGoal, InPath, InArea, InSequence };
  // What one click can do about it (9.21; None: it takes a person).
  enum Fix : uint8_t {
    None = 0,
    SwitchOn,       // the trigger is switched off and nothing switches it on: switch it on
    AddAlways,      // the trigger has no conditions: add 'the mission begins'
    SendWave,       // nothing sends the wave: send it as the first phase begins (or when the mission begins)
    WaveInterval,   // the wave comes several times with no interval: a minute apart
    TriggerEarlier, // the clock-hiding trap: move the trigger that waits on the clock before the one that stops it
    AreaOnMap,      // the area reaches beyond the map: pull it in
    FirstArea,      // a line has no area: use the first area
    AddVictory,     // no Victory anywhere: win when every goal is done
  };
  Severity severity = Warning;
  int trigger = -1;     // which trigger (-1: the script as a whole)
  int item = -1;        // which condition or action of it (-1: the trigger itself)
  bool action = false;  // `item` is an action
  std::string text;
  Where where = InScript;
  int index = -1;       // the phase, wave, goal, path, area or sequence it is about
  Fix fix = None;
  int fixArg = -1;      // TriggerEarlier: the trigger to move before
};
// Does the one-click fix of an issue (Issue::fix) on the script. False if
// there is none or it no longer applies.
bool applyFix(ScenarioScript& s, const Issue& i);
// The button's words for a fix ("Switch it on").
const char* fixLabel(Issue::Fix f);
struct CheckContext {
  const UnitTypeRegistry* types = nullptr;
  const Map* map = nullptr;                    // with a map: areas are checked against it, and for ways between them
  std::vector<std::string> placedNames;        // names units placed on the map already carry
  std::vector<std::string> sounds, weapons;    // known ids (empty: not checked)
};
std::vector<Issue> check(const ScenarioScript& s, const CheckContext& ctx);

// The kinds of goal the mission model keeps score of (MissionGoal::type).
struct GoalType {
  const char* id;
  const char* name;
  const char* summary;
  bool usesArea, usesValue, usesUnit;
  const char* valueLabel;
};
const std::vector<GoalType>& goalTypes();
// The tracks a sequence can hold and the kinds of event on each (the kinds
// themselves, with their fields and help, are in sim/sequence.hpp).
struct SequenceTrack {
  const char* id;
  const char* summary;
  const char* kinds;  // "cut|pan|orbit|..."
};
const std::vector<SequenceTrack>& sequenceTracks();

// The whole registry as a Markdown document (docs/SCRIPT_REFERENCE.md).
std::string referenceMarkdown();

}  // namespace pioneer::script
