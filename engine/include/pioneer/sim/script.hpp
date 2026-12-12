#pragma once
// Pioneer Engine - scenario scripting: areas, triggers and objectives.
//
// A scenario can name rectangular areas of the map and hold triggers. Each
// trigger has conditions (all must hold) and actions (run in order when they
// do). Triggers fire once unless set to repeat. Everything runs inside the
// simulation, so scripted missions replay and save exactly like the rest of
// the game. Stored in the map file as JSON, edited in the editor's Script tab.

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "pioneer/math/vec.hpp"

namespace pioneer {

constexpr uint8_t ANY_PLAYER = 255;

struct ScriptArea {
  std::string name;
  int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // tiles, inclusive
  bool contains(int tx, int ty) const { return tx >= x0 && tx <= x1 && ty >= y0 && ty <= y1; }
};

enum class CondType : uint8_t {
  Always = 0,      // true from the start
  Timer,           // `value` seconds have passed since the start (or since this trigger last fired, if repeating)
  UnitsInArea,     // `player` has at least `value` units (of `unitType`, or any) in `area`
  NoUnitsInArea,   // `player` has no units (of `unitType`, or any) in `area`
  UnitCount,       // `player` has at most `value` units (of `unitType`, or any) on the whole map
  PlayerDefeated,  // `player` has been defeated
  Supplies,        // `player` has at least `value` supplies
  TriggerFired,    // trigger number `trigger` has fired, at least `value` seconds ago
  UnitsAtLeast,    // `player` has at least `value` units (of `unitType`, or any) on the whole map
  InCover,         // `player` has at least `value` men inside buildings, bunkers or trenches
  OrderGiven,      // `player` (a human) has given at least `value` orders of kind `order` (move, attack...)
  FlagAtLeast,     // campaign flag `text` is at least `value`
  // --- Mission engine (9.9) ---------------------------------------------------------
  NamedAlive,      // a unit named `text` is alive
  NamedDead,       // no unit named `text` is alive
  NamedInArea,     // at least `value` (min 1) units named `text` are in `area`
  NamedHealthBelow,  // a unit named `text` has less than `value` percent of its health
  StructuresAtMost,  // `player` has at most `value` structures (of `unitType`, or any but field works) in `area` (-1: map)
  StructuresAtLeast, // ... at least `value` (min 1)
  UnitsInAreaAtMost, // `player` has at most `value` units (of `unitType`, or any) in `area`
  AreaControlled,  // `player` and its allies have at least `value` (min 1) units in `area`, and no enemy has any
  CountdownDone,   // the countdown `text` has run out
  CountdownBelow,  // the countdown `text` is running with at most `value` seconds left
  CounterAtLeast,  // mission counter `text` is at least `value`
  CounterAtMost,   // mission counter `text` is at most `value`
  KillsAtLeast,    // `player` has destroyed at least `value` enemy units and structures
  LossesAtLeast,   // `player` has lost at least `value` units and structures
  ObjectiveDone,   // objective number `value` is done
  ObjectiveFailed, // objective number `value` has failed
  DifficultyAtLeast,  // the mission is played at difficulty `value` or harder (0 easy, 1 normal, 2 hard)
  Chance,          // true `value` percent of the times it is checked (deterministic, replays the same)
  SuppliesAtMost,  // `player` has at most `value` supplies
  HealthBelow,     // `player`'s units (of `unitType`, or any) in `area` have less than `value` percent of their health in total
  AlliedWith,      // `player` is allied with player `value`
  // --- Mission model (Pioneer) --------------------------------------------------------
  PhaseIs,         // the mission is in phase number `value`
  PhaseElapsed,    // the current phase began at least `value` seconds ago
  GoalDone,        // goal number `value` of the mission model is done
  GoalFailed,      // goal number `value` has failed
  ScriptSays,      // the mission's Lua function `text` returns true
  // --- Support (9.14) -----------------------------------------------------------------
  SupportReady,    // `player`'s call-in `text` is open and has a charge ready
  SupportUsedAtLeast,  // `player` has called call-in `text` (or any, "") at least `value` times
  // --- Cutscenes and event sequences (9.23) ---------------------------------------------
  SequencePlaying, // sequence number `value` is playing
  SequenceDone,    // sequence number `value` has played to its end (or been skipped) at least once
  // --- Set pieces (9.24) -------------------------------------------------------------------
  NamedLostPercent,  // the units named `text` have lost at least `value` percent of the most there ever were
  PrisonersAtLeast,  // `player` holds at least `value` prisoners (in `area`, or anywhere)
  Count
};

enum class ActionType : uint8_t {
  Message = 0,      // show `text` to `player` (or everyone)
  AddObjective,     // add objective `text` for `player`; `value` 1 = optional
  CompleteObjective,  // objective number `value` is done
  FailObjective,    // objective number `value` has failed
  Victory,          // `player` (and its allies) win
  Defeat,           // `player` loses
  SpawnUnits,       // `value` units of `unitType` for `player` in `area`
  GiveSupplies,     // `player` gains `value` supplies (negative: loses)
  RevealArea,       // `player` can see `area` for good
  AttackMove,       // `player`'s units in `area` attack-move to `area2`
  MoveUnits,        // `player`'s units in `area` move to `area2`
  ChangeOwner,      // `player`'s units in `area` go over to `player2`
  KillUnits,        // destroy `player`'s units in `area`
  EnableTrigger,    // switch trigger `trigger` on
  DisableTrigger,   // switch trigger `trigger` off
  SetComputer,      // `player` is played by the computer (`value` = difficulty 0..2), or a human (-1)
  CameraTo,         // move `player`'s view to `area`
  Hint,             // show `text` in `player`'s hint panel until the next hint (empty: close it)
  Highlight,        // make the interface element `text` glow for `player` ("tab.train", "build:gbr_power", "order.evacuate"...; empty: none)
  LockBuild,        // `player` can't build `unitType` (any = everything)
  UnlockBuild,      // `player` can build `unitType` again (any = everything)
  SetFlag,          // campaign flag `text` = `value` (kept by the campaign when the mission is won)
  // --- Mission engine (9.9) ---------------------------------------------------------
  // Actions on units pick them by name (`text`, when the action has no other use
  // for it - see the editor) or by `player`, `area` and `unitType`.
  Countdown,        // start (or restart) the countdown `text` at `value` seconds, shown to `player`
  StopCountdown,    // remove the countdown `text`
  PauseCountdown,   // pause the countdown `text` (`value` 1), or let it run on (0)
  SetPlayArea,      // the battle is confined to `area` (-1: the whole map) for `player` (or everyone)
  NameUnits,        // `player`'s units in `area` (of `unitType`) are called `text`; `value` = at most that many (0: all)
  SetInvulnerable,  // the units take no damage (`value` 1) or can be hurt again (0) - set pieces
  SetAiControl,     // the computer may command the units (`value` 1) or leaves them to the script (0)
  SetTargetable,    // enemies pick the units as targets (`value` 1) or ignore them (0)
  SetLocked,        // the owner's player can't give the units orders (`value` 1), or can again (0)
  SetHealth,        // the units' health becomes `value` percent of their maximum
  DamageUnits,      // the units lose `value` percent of their maximum health (they can die of it)
  SetStance,        // the units take stance `value` (0 aggressive, 1 hold ground, 2 hold fire)
  Patrol,           // the units walk between `area` and `area2` until given other orders
  Garrison,         // the infantry go into buildings, bunkers or trenches in `area2` (their own side's or empty)
  Evacuate,         // men inside buildings in `area` come out
  BindUnits,        // the units are bound into a fighting unit
  Barrage,          // `value` shells of weapon `text` (default: a field gun) fall on `area`, fired by `player`
  SetAlliance,      // `player` becomes an ally of player `player2` (`value` 1) or its enemy (0)
  AiAttack,         // the computer playing `player` sends its main force against `area`
  AiDefend,         // the computer playing `player` keeps its main force in `area` and defends it
  AiFree,           // the computer playing `player` chooses its own targets again
  AiBehaviour,      // the computer playing `player` may (`value` 1) or may not (0) do `text`:
                    // build, train, attack, raid, capture, fortify, scout, repair
  AiWaveSize,       // the computer playing `player` attacks with `value` percent of its usual force (0: usual)
  SetCounter,       // mission counter `text` = `value`
  AddCounter,       // mission counter `text` += `value`
  AddFlag,          // campaign flag `text` += `value`
  SpawnFromFlag,    // as many `unitType` as campaign flag `text` says (at most `value`, 0: 50) for `player` in `area`
  Transmission,     // a radio message to `player`: `text` = "Speaker: words"; `value` = seconds shown (0: by length)
  Cinematic,        // letterbox and no orders for `player` (`value` 1), or back to play (0)
  CameraPan,        // `player`'s view glides to `area` over `value` seconds
  MarkArea,         // a marker named `text` on `area` (and the minimap) for `player`; `value` 0 goal, 1 danger, 2 note
  ClearMarker,      // remove the marker `text` (empty: all markers)
  PlaySound,        // play sound `text` (at `area`, or everywhere) for `player`
  PlayMusic,        // play track `text` (or "calm", "battle", "victory", "defeat"; empty: back to automatic)
  SetIncomeRate,    // `player`'s income runs at `value` percent
  AddLogisticsPoint,  // a new logistics point appears in the middle of `area`
  FireTrigger,      // run trigger `trigger`'s actions now (it counts as fired)
  ResetTrigger,     // trigger `trigger` can fire again, as if it never had (and is switched on)
  HideObjective,    // objective number `value` is taken off the list
  SpawnNamed,       // as Spawn units, and the new units are called `text`
  // --- Terrain (9.11) ------------------------------------------------------------------
  FreezeWater,      // the water in `area` freezes: men and wheels can cross it, tracks can't
  BreakIce,         // the ice in `area` breaks up; whatever stands on it goes into the water
  FloodArea,        // the land in `area` floods (9.12): men can wade it, vehicles can't cross it
  DrainArea,        // the flooded land in `area` is pumped dry again
  // --- Mission model (Pioneer) --------------------------------------------------------
  GotoPhase,        // the mission moves to phase number `value`
  SendWave,         // wave number `value` of the mission model is sent (after its delay, as often as it says)
  FollowPath,       // the units follow path number `value` point by point; `player2` 1: fighting what they meet
  CallScript,       // calls the mission's Lua function `text` with `value`
  // --- The hour and the weather (Pioneer) -----------------------------------------------
  SetTimeOfDay,     // the time becomes `text` ("05:30"); from then on the clock runs `value` times as fast as the battle (0: stands still)
  SetWeather,       // the weather turns to `text` ("rain", see core/weather.hpp) over `value` seconds (0: at once)
  // --- Support (9.14) -----------------------------------------------------------------
  SupportEnable,    // `player`'s call-in `text` ("all": every one) is closed (`value` 0), open (1) or left to the rules (2)
  SupportCharges,   // `player`'s call-in `text` holds `value` charges
  SupportCall,      // `player`'s call-in `text` comes down on `area` now (free: no supplies, no charge)
  Landing,          // landing craft put the units `text` ("ger_rifleman*6, ger_halftrack") of `player` ashore near `area`
  Flyover,          // `value` planes of `player`'s army (kind `player2`: fighter, attack, bomber, transport, recon) fly over
                    // `area` (from `area2`, if given): only the look and the sound
  Dogfight,         // a fight between fighters over `area` for `value` seconds: only the look
  PlaneCrash,       // a plane of `player`'s army (kind `player2`) comes down in `area` (flying in from `area2`, if given)
  // --- Cutscenes and event sequences (9.23) ---------------------------------------------
  PlaySequence,     // sequence number `value` of the mission model starts (again, if it is playing)
  StopSequence,     // sequence number `value` (-1: every one) stops (`player2` 0) or skips to its end (1)
  // --- Set pieces (9.24) -------------------------------------------------------------------
  Surrender,        // the units give up: hands up, they can be led away as prisoners
  Withdraw,         // the units fall back to `area2` at a forced march and hold there (a fighting withdrawal)
  Rout,             // the units break and run for home, deaf to orders
  Demolish,         // the bridges in `area` are blown (whatever stands on them goes into the river)
  CallReinforcements, // reinforcement call-in number `value` arrives now, free
  // --- Railways (9.29) ---
  SendTrain,          // a train of kind `player2` (Simulation::TrainKind) for `player` runs along railway `value`, its cars
                      // named `text`; `scaled` from the line's far end
  StopTrain,          // the trains named `text` stop (`value` 1: they run on again)
  Count
};

// What the script may say about a single unit (CScripted::flags).
enum ScriptFlag : uint8_t {
  kScriptInvulnerable = 1,  // takes no damage (set pieces)
  kScriptNoAi = 2,          // the computer player never commands it
  kScriptUntargetable = 4,  // enemies never pick it as a target on their own
  kScriptLocked = 8,        // its owner's player can't give it orders
  kScriptCivilian = 16,     // a civilian (9.24): nobody's force, counted by nobody's conditions
  kScriptCapturable = 32,   // 9.29: an abandoned vehicle (no crew, nobody's): the first side whose men walk up takes it
};

struct Condition {
  CondType type = CondType::Always;
  uint8_t player = 0;
  int32_t area = -1;
  int32_t value = 0;
  int32_t unitType = -1;  // -1 = any
  int32_t trigger = -1;
  int32_t order = -1;     // OrderGiven: a CommandType, -1 = any order
  std::string text;       // FlagAtLeast: the flag; named units, countdowns, counters
  bool negate = false;    // the condition holds when the test is false ("not")
};

// Orders a player can be waited for, by name (OrderGiven): "move", "attack_move", "attack", "produce"...
const char* orderId(int commandType);
int orderFromId(const std::string& id);

struct Action {
  ActionType type = ActionType::Message;
  uint8_t player = ANY_PLAYER;
  uint8_t player2 = 0;
  int32_t area = -1, area2 = -1;
  int32_t value = 0;
  int32_t unitType = -1;
  int32_t trigger = -1;
  std::string text;
  bool scaled = false;  // Spawn units / Spawn named / Spawn from flag: more on hard, fewer on easy
};

struct Trigger {
  std::string name = "New trigger";
  bool enabled = true;
  bool repeat = false;
  bool any = false;     // fires when any one condition holds (else all of them must)
  int32_t phase = -1;   // checked only while the mission is in this phase (-1: always)
  std::vector<Condition> conditions;
  std::vector<Action> actions;
};

// --- The mission model (Pioneer) -------------------------------------------------
// What a mission is made of beyond single triggers, as data of its own: the
// editor shows and edits these as such, and the simulation runs them.

// A stage of the mission. Exactly one phase is current; triggers that belong
// to a phase are checked only while it is.
struct MissionPhase {
  std::string name = "Phase";
  // The phase that must be current for this one to begin by itself:
  // -1 the one before it in the list, -2 any, else that phase's number.
  int32_t from = -1;
  std::vector<Condition> enter;  // it begins when these hold (none: only by a Go to phase action)
  bool any = false;              // any one of them is enough
  std::vector<Action> onEnter;   // run as it begins
  std::string music;             // a track or mood to play from here on ("": leave it)
};

// A named route across the map, point by point (tiles).
struct MissionPath {
  std::string name = "Path";
  std::vector<Vec2i> points;
  bool loop = false;  // from the last point back to the first, for ever
};

// Reinforcements that arrive together, and what they do on arrival.
struct MissionWave {
  enum Order : uint8_t { Stay = 0, AttackTo, MoveTo, AlongPath, AttackAlongPath };
  struct Entry {
    int32_t unitType = -1;
    std::array<int32_t, 3> count{3, 5, 7};  // on easy, normal and hard
  };
  std::string name = "Wave";
  uint8_t player = 1;
  int32_t area = -1;           // where it appears
  std::vector<Entry> units;
  int32_t delay = 0;           // seconds from being sent to arriving
  int32_t interval = 0;        // seconds between arrivals when it comes more than once
  int32_t times = 1;           // how many times it comes
  uint8_t order = AttackTo;
  int32_t target = -1;         // the area it goes for (AttackTo, MoveTo)
  int32_t path = -1;           // the path it follows (AlongPath, AttackAlongPath)
  std::string unitName;        // its units are called this ("": "wave:<name>")
  uint8_t flags = 0;           // ScriptFlag bits for its units
  int32_t stance = -1;         // a Stance, or -1: as they come
  bool bind = false;           // bound into one fighting unit
};

// A goal the simulation keeps score of itself (it shows as an objective).
//   destroy  every unit named `unit` is dead
//   reach    `player` has at least `value` (min 1) units in `area`
//   clear    `player` has units in `area` and no enemy of it has any
//   hold     `player` controls `area` (as "clear") for `value` seconds without a break
//   survive  `value` seconds have passed since the goal began
//   escort   at least `value` (min 1) units named `unit` are in `area`; failed if all are dead
//   protect  failed when no unit named `unit` is alive; done when its phase ends (or the mission is won)
struct MissionGoal {
  std::string type = "reach";
  std::string text = "Objective";
  uint8_t player = 0;
  bool optional = false;
  int32_t area = -1;
  int32_t value = 0;
  std::string unit;
  int32_t phase = -1;            // it begins with this phase (-1: with the mission)
  std::vector<Action> onDone, onFail;
};
extern const char* const kGoalTypes[7];
int goalTypeFromId(const std::string& id);

// A cutscene or event sequence: events on tracks along a timeline, played by
// the simulation (Simulation::stepSequences, 9.23); the kinds of event and the
// presentation are in sim/sequence.hpp.
struct MissionSequence {
  struct Event {
    int32_t at = 0;     // tenths of a second from the start
    std::string track;  // camera, actor, effects, dialogue, screen, flow
    std::string kind;   // what happens (cut, pan, move, say, fade...)
    std::vector<std::pair<std::string, std::string>> params;
  };
  std::string name = "Sequence";
  bool cinematic = true;   // letterbox, the player gives no orders
  bool skippable = true;
  std::string role;        // "intro": plays as the mission begins; "outro": plays on victory, before the debrief
  bool release = true;     // its actors go back to their side (player or computer) when it ends; else stay locked
  std::vector<Event> events;
};

// --- Set pieces (9.24) -----------------------------------------------------------
// People who live there: they walk about their area, run for the nearest house
// when shooting starts (and vanish into it), and can be killed by stray fire.
// A refugee column walks a path and leaves the map at its end.
struct CivilianZone {
  enum Kind : uint8_t { Town = 0, Farm, Refugees };
  std::string name = "Townsfolk";
  int32_t area = -1;
  int32_t count = 8;
  uint8_t kind = Town;
  int32_t path = -1;     // refugees: the road they take
  bool returns = true;   // those who hid come out again after a quiet minute
};
// A sound that plays now and again (or over and over) in an area: church bells, a river, dogs.
struct SoundEmitter {
  int32_t area = -1;
  std::string sound;
  int32_t every = 0;    // seconds between plays (0: about ten)
  int32_t volume = 80;  // percent
};
// Reinforcements the player calls in from a map edge, for supplies, with a wait between calls.
struct Reinforcement {
  std::string name = "Reinforcements";
  uint8_t player = 0;
  std::string units;     // "ger_rifleman*6, ger_halftrack"
  int32_t cost = 0;      // supplies
  int32_t cooldown = 120;  // seconds before it can be called again
  int32_t charges = -1;  // how many times (-1: as often as you like)
  int32_t area = -1;     // where they arrive (a map edge)
  int32_t target = -1;   // where they go (-1: they stay)
};

struct ScenarioScript {
  std::vector<ScriptArea> areas;
  std::vector<Trigger> triggers;
  // The mission model.
  std::vector<MissionPhase> phases;
  std::vector<MissionPath> paths;
  std::vector<MissionWave> waves;
  std::vector<MissionGoal> goals;
  std::vector<MissionSequence> sequences;
  // The mission's Lua script (see sim/mission_lua.hpp), or empty.
  std::string lua;
  // The hour and the weather the battle begins in (only the look: see
  // render/environment.hpp). Noon, clear, the clock standing still: as
  // battles always were.
  int32_t startMinute = 12 * 60;  // minutes after midnight
  int32_t clockRate = 0;          // the day runs this many times as fast as the battle (0: the clock stands still)
  uint8_t startWeather = 0;       // a Weather
  // Difficulty, done once (9.21): on easy and hard, waves and scaled spawns
  // already bring fewer or more units. Whether enemy computers also play a step
  // easier or harder on top of that ("computer_follows_difficulty").
  bool computerFollowsDifficulty = true;
  // Set pieces (9.24).
  std::vector<CivilianZone> civilians;
  std::vector<SoundEmitter> emitters;
  std::vector<Reinforcement> reinforcements;
  uint8_t warAmbience = 0;   // the war beyond the map: 0 none, 1 distant guns, 2 a great battle
  int32_t prisonCamp = -1;   // the area prisoners are taken to (-1: none)
  bool veterancy = false;    // units gain experience and rank in this mission
  // The core force (a campaign's own men, carried from mission to mission).
  int32_t coreSlots = 0;           // how many the player may bring (0: no core force)
  std::vector<int32_t> coreAreas;  // where they are deployed
  bool coreRecruit = false;        // the mission's own surviving units join the core force
  bool defaultSetPieces() const {
    return civilians.empty() && emitters.empty() && reinforcements.empty() && warAmbience == 0 && prisonCamp < 0 && !veterancy &&
           coreSlots == 0 && coreAreas.empty() && !coreRecruit;
  }
  bool defaultEnvironment() const { return startMinute == 12 * 60 && clockRate == 0 && startWeather == 0; }
  bool empty() const {
    return areas.empty() && triggers.empty() && phases.empty() && paths.empty() && waves.empty() && goals.empty() && sequences.empty() &&
           lua.empty() && defaultEnvironment() && computerFollowsDifficulty && defaultSetPieces();
  }
};

// Unit types are stored by id in files, so scenarios survive rule changes.
class UnitTypeRegistry;
nlohmann::json scriptToJson(const ScenarioScript& s, const UnitTypeRegistry* types);
ScenarioScript scriptFromJson(const nlohmann::json& j, const UnitTypeRegistry* types);
// One condition / action as it is written in a scenario file (for tools).
nlohmann::json conditionJson(const Condition& c, const UnitTypeRegistry* types);
nlohmann::json actionJson(const Action& a, const UnitTypeRegistry* types);

const char* condName(CondType t);
const char* actionName(ActionType t);
const char* condId(CondType t);
const char* actionId(ActionType t);
// The AI behaviours AiBehaviour can switch (bit i = kAiBehaviourIds[i]).
extern const char* const kAiBehaviourIds[8];
int aiBehaviourFromId(const std::string& id);
// Does this action pick units (by name or by player, area and type)?
bool actionTakesUnits(ActionType t);
// Does this action use `text` for something other than a unit name?
bool actionUsesText(ActionType t);

// A mission goal shown to a player.
struct Objective {
  std::string text;
  uint8_t player = ANY_PLAYER;
  uint8_t state = 0;  // 0 open, 1 done, 2 failed, 3 hidden
  bool optional = false;
  int32_t area = -1;  // shown as a marker on the map while open (-1: none)
};

// A clock on screen (Countdown action).
struct MissionCountdown {
  std::string label;
  uint8_t player = 255;  // ANY_PLAYER: everyone
  uint32_t endTick = 0;  // when it runs out
  uint32_t left = 0;     // ticks left while paused
  bool paused = false;
  bool done = false;     // ran out (stays on the list, at 0:00, until stopped)
};

// A marker on the map (MarkArea action).
struct MissionMarker {
  std::string label;
  uint8_t player = 255;
  int32_t area = -1;
  uint8_t kind = 0;  // 0 goal, 1 danger, 2 note
};

}  // namespace pioneer
