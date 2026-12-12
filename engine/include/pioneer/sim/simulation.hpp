#pragma once
// Pioneer Engine - the deterministic simulation.
//
// Everything that changes the game world (player orders, the editor, the AI)
// arrives as a Command and is applied at the start of the next tick. The
// simulation runs at a fixed 15 ticks per second and uses integer maths only.
//
// Each tick: commands, path requests, orders, formations, movement, collision, vision
// (every 4 ticks), targeting and firing, projectiles, then removal of the dead.
// What happened (shots, impacts, deaths) is reported as events, which the
// presentation turns into flashes, explosions and wrecks.

#include <algorithm>
#include <array>
#include <string>
#include <map>
#include <memory>
#include <cstdint>
#include <utility>
#include <vector>

#include "pioneer/core/bytes.hpp"
#include "pioneer/core/rng.hpp"
#include "pioneer/ecs/registry.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/math/vec.hpp"
#include "pioneer/sim/components.hpp"
#include "pioneer/sim/determinism.hpp"
#include "pioneer/sim/ai.hpp"
#include "pioneer/sim/pathfinder.hpp"
#include "pioneer/sim/script.hpp"
#include "pioneer/sim/support.hpp"
#include "pioneer/sim/spatial_hash.hpp"
#include "pioneer/sim/unit_types.hpp"
#include "pioneer/sim/vision.hpp"
#include "pioneer/sim/weapons.hpp"

namespace pioneer {

constexpr int TICKS_PER_SECOND = 15;
constexpr int MAX_PLAYERS = 8;
constexpr uint8_t NEUTRAL_OWNER = 255;
constexpr uint32_t kRevealTicks = 45;  // a shot gives the shooter away this long (9.15)  // owner of editor strikes: hurts everyone

enum class CommandType : uint8_t {
  Move,        // units -> target
  AttackMove,  // units -> target, fighting anything met on the way
  Attack,      // units attack targetUnit
  Stop,        // units stop
  Spawn,       // `count` units of unitType for player at target, facing `facing`
  Remove,      // delete units (no death effects)
  SpawnList,   // exact placements in `spawns`; spawned entities are logged under `tag`
  Edit,        // change position / facing / owner / health of units (`edits`)
  Kill,        // destroy units as if killed in battle (wrecks, bodies); amount 1..99: knock them down to that percent
  Strike,      // artillery: `count` rounds of `weapon` within `radius` of target
  SetTeam,     // player `player` joins team `count` (same team = allies)
  SetStance,   // units take stance `stance`
  // --- Economy ----------------------------------------------------------------
  Produce,        // player queues `amount` of unitType (negative: cancel that many from the end)
  PlaceBuilding,  // player places the finished structure unitType at `target` (its footprint centre)
  PlaceWalls,     // player buys fortifications unitType at each of `spawns[].pos` (bought on the spot)
  Sell,           // structures in `units` are sold for half their cost
  Deploy,         // construction trucks in `units` unfold into their structure
  Harvest,        // supply trucks in `units` go to work (for the logistics office `targetUnit`, if given and it has room)
  SetRally,       // producing structures in `units` send new units to `target`
  SetCredits,     // player's supplies become `amount`
  SetController,  // player is played by the computer at difficulty `amount` (0..2), or by a human (-1); `radius` 1..8:
                  // its personality + 1 (AiPersonality; 0: as it was, or chosen at random)
  Repair,         // engineers in `units` mend `targetEntity` (a friendly structure or vehicle)
  // --- Organisation and shelter -------------------------------------------------
  BindGroup,      // `units` become one fighting unit (fireteam ... company / platoon ... battalion)
  UnbindGroup,    // the groups of `units` are disbanded
  Occupy,         // infantry in `units` enter `targetUnit` (a building or bunker) or man its trench line
  Unload,         // occupants of the structures in `units` (or the occupants listed) come out
  // --- Mission engine (9.9) --------------------------------------------------------
  TagUnits,       // `units` are named `text` (unless empty; "-" clears) and get ScriptFlag bits: the bits in `count` become
                  // those in `amount`; `radius` 1 + Stance sets the stance (0 keeps it). With `tag` set and no `units`:
                  // the unit spawned this tick by a SpawnList with that tag, at index `indexBase` (map placements)
  // --- Vision 2.0 (Pioneer) --------------------------------------------------------
  SetVisionRules, // `count`: VisionRules flag bits; `amount`: sight percent (10..200); for the whole battle
  Smoke,          // a smoke cloud at `target`, `radius` leptons, lasting `amount` seconds
  // --- The hour and the weather (Pioneer) ---------------------------------------------
  SetEnvironment, // `amount`: the time of day in seconds after midnight (-1: as it is); `radius`: how many times as
                  // fast as the battle the day runs (-1: as it is); `count`: Weather + 1 (0: as it is), turning over
                  // `unitType` seconds
  // --- Support from outside the battlefield (9.14) -------------------------------------
  CallSupport,    // player calls call-in `unitType` (SupportRegistry index) on `target`; with `amount` 1 the planes
                  // fly along the Angle `facing`, else from the player's side of the map
  // --- Combat and controls (9.15) ---------------------------------------------------------
  AttackGround,   // `units` keep firing at the point `target` (artillery on a chip, a wood, a crossroads)
  Retreat,        // `units` fall back to their side's nearest construction yard (else any of its buildings) at a
                  // forced march, not stopping to fight
  UseAbility,     // `units` that have ability `unitType` (AbilityRegistry index) and have it ready use it, at `target`
  // --- Cutscenes (9.23) ---------------------------------------------------------------------
  SkipSequence,   // `player` skips the cinematic sequences playing (those that may be skipped) to their end
  // --- Set pieces (9.24) --------------------------------------------------------------------
  CallReinforcements,  // `player` calls the mission's reinforcement call-in number `amount` (pays its cost)
  DeployCore,     // the campaign's core force arrives: `spawns`, each named "core:<id>" with the experience in `text`
                  // ("id=experience,id=experience", in the order of `spawns`)
  // --- Infantry (9.26) ----------------------------------------------------------------------
  SetMounted,     // infantry in `units`: `amount` 0 on foot and stay so, 1 into the lorries now, 2 as usual (they ride
                  // on long marches with no enemy near)
  // --- The big expansion (9.29) -------------------------------------------------------------
  SetAbandoned,   // vehicles in `units`: `amount` 1 left abandoned (capturable), 0 owned again by side `count`
};

// Production lines: one per kind of thing a side builds.
enum class Queue : uint8_t { Buildings = 0, Defenses, Infantry, Vehicles, Count };
constexpr int QUEUE_COUNT = static_cast<int>(Queue::Count);
Queue queueFor(UnitCategory c);

struct ProductionQueue {
  std::vector<uint16_t> items;  // unit types, front one in work
  int32_t progress = 0;         // ticks of work done on the front item
  int32_t paid = 0;             // supplies spent on it so far
  bool ready = false;           // a structure, finished and waiting to be placed
};

// Each side's economy.
struct PlayerState {
  int32_t credits = 0;
  int32_t powerMade = 0, powerUsed = 0;
  std::array<ProductionQueue, QUEUE_COUNT> queues;
  bool defeated = false;
  bool won = false;
  int32_t incomeAcc = 0;  // supplies earned but not yet whole (income is per minute)
  int32_t incomePerMinute = 0;  // for the sidebar
  bool lowPower() const { return powerUsed > powerMade; }
};

// Shapes a group marches in and stands in when it arrives.
enum class Formation : uint8_t {
  Box = 0,  // a compact block (default)
  Line,     // a broad front, two or three ranks deep
  Column,   // two abreast, for roads and gaps
  Wedge,    // an arrowhead with the point forward
  Loose,    // a spread-out block, safer against artillery
  Count
};

// A unit created by a SpawnList command: which command (tag), which entry of
// its list (index), and the new entity.
struct SpawnRecord {
  uint32_t tag = 0;
  uint32_t index = 0;
  Entity entity;
};

// One unit to create, exactly as described (editor placement, undo, snapshots).
struct SpawnSpec {
  uint16_t type = 0;
  uint8_t owner = 0;
  Vec2i pos;
  Angle facing = 0;
  int32_t health = -1;  // -1 = full
};

// A change to one unit. Fields left at their "keep" value are not touched.
struct UnitEdit {
  Entity unit;
  bool move = false;
  Vec2i pos;
  int32_t facing = -1;  // Angle, or -1 = keep
  int16_t owner = -1;   // -1 = keep
  int32_t health = -1;  // -1 = keep (clamped to 1..max)
};

struct Command {
  CommandType type = CommandType::Move;
  uint8_t player = 0;
  Vec2i target;  // leptons
  Entity targetUnit;
  uint16_t unitType = 0;
  uint16_t count = 1;
  Angle facing = 0;
  std::vector<Entity> units;
  uint32_t tag = 0;               // SpawnList: label for the spawn log
  uint32_t indexBase = 0;         // SpawnList: logged index of spawns[0]
  uint16_t weapon = 0;            // Strike
  int32_t radius = 0;             // Strike, leptons
  std::vector<SpawnSpec> spawns;  // SpawnList
  std::vector<UnitEdit> edits;    // Edit
  // Move / AttackMove: formation, the direction its front faces (Angle, or -1 =
  // facing the way the group travels), its width in leptons (0 = automatic),
  // and forced march (no stopping to return fire).
  Formation formation = Formation::Box;
  int32_t formFacing = -1;
  int32_t formWidth = 0;
  bool forced = false;
  Stance stance = Stance::Aggressive;  // SetStance
  int32_t amount = 0;                  // SetCredits
  std::string text;                    // TagUnits: the name
};

enum class EventType : uint8_t {
  Fire, Impact, UnitDied,
  StructurePlaced,  // unitType at `at`, for owner
  StructureSold,    // unitType at `at`
  UnitReady,        // owner's production finished a unitType (structure: ready to place)
  CannotBuild,      // owner tried something not allowed (no money, bad spot...)
  PlayerDefeated,   // owner has nothing left (or a script said so)
  PlayerWon,        // a script declared owner the winner
  ScriptMessage,    // `text` for owner (ANY_PLAYER = everyone)
  ObjectivesChanged,
  CameraTo,         // move owner's view to `at`
  GroupFormed,      // owner bound `amount` units into a fighting unit
  Hint,             // a script's hint for owner (`text`; empty: close the panel)
  Highlight,        // a script highlights the interface element `text` for owner
  ScoutFallsBack,   // owner's scout pulled back to `at` from an enemy that came close
  PointCaptured,    // owner took the logistics point at `at`: its office stands, the trucks are on their way
  ConvoyArrived,    // a supply truck paid `amount` in at owner's headquarters at `at`
  // --- Mission engine (9.9) ----------------------------------------------------------
  Transmission,     // a radio message for owner: `text` ("Speaker: words"), shown `amount` seconds (0: by length)
  CinematicChanged, // owner's letterbox went on (`amount` 1) or off (0)
  CameraPan,        // owner's view glides to `at` over `amount` seconds
  PlaySound,        // sound `text` for owner, at `at` (x < 0: everywhere)
  PlayMusic,        // track or mood `text` for owner (empty: automatic again)
  CountdownDone,    // countdown `text` ran out
  PlayAreaChanged,  // the play area changed (see Simulation::playArea)
  // --- Mission model (Pioneer) -------------------------------------------------------
  PhaseChanged,     // the mission entered phase `amount`, called `text`
  WaveArrived,      // wave `text` arrived for owner at `at`: `amount` units
  // --- Support (9.14) ------------------------------------------------------------------
  SupportCalled,    // owner called call-in `unitType` on `at` (strike `amount`; 0: refused, see canCallSupport)
  SupportReady,     // owner's call-in `unitType` has another charge (`amount` now)
  FlakFire,         // an anti-aircraft gun of owner at `from` fires at a plane over `at` (`amount` 1: a ship's guns at `from`)
  AircraftDown,     // a plane of owner's comes down at `at`
  CrateTaken,       // owner's men took a supply crate at `at`: `amount` supplies
  TroopsLanded,     // owner's men came ashore or down by parachute at `at`: `amount`
  ChutesOpen,       // owner's paratroopers jump over `at`: `amount` men, spread over `weapon` leptons (the look)
  // --- Combat and controls (9.15) ---------------------------------------------------------
  UnderAttack,      // owner's unit or building (`unitType`) is hit by the enemy at `at`; at most one every few
                    // seconds for each side and place (the alert)
  Ambush,           // owner's unit sprang an ambush from `at` (its volley hits three to six times as hard)
  UnitBroke,        // owner's man (`unitType`) at `at` broke and runs for home
  MineCleared,      // owner's engineers lifted a mine (`unitType`) at `at`
  AbilityUsed,      // owner's unit used ability `unitType` (AbilityRegistry index) at `at`
  GunDeployed,      // owner's towed gun (`unitType`) at `at` is set up and can fire (9.22)
  GunPacked,        // ... is limbered up again and can move
  // --- Cutscenes (9.23) ---------------------------------------------------------------------
  SequenceStarted,  // sequence `amount` of the mission model began (`text`: its name)
  SequenceEnded,    // ... ended (`unitType` 1: it was skipped)
  SceneEffect,      // a sequence's effect for the look at `at`: `text` "fire", "flare", "flash" or "ambience:<sound>";
                    // `amount` tenths of a second it lasts
  // --- Set pieces (9.24) --------------------------------------------------------------------
  ReinforcementsArrived,  // owner's call-in `text` came in at `at`: `amount` units
  Surrendered,      // owner's men at `at` gave up (`amount` of them)
  // --- Infantry (9.26) ---------------------------------------------------------------------
  Mounted,          // owner's man (`unitType`) at `at` climbed aboard his unit's lorries for a long march
  Dismounted,       // ... got down again
  // --- The big expansion (9.29) -------------------------------------------------------------
  VehicleCaptured,  // owner's men took the abandoned vehicle (`unitType`) at `at`
};

// A sequence of the mission model while it plays (9.23, sequence_run.cpp).
struct SequenceRun {
  int32_t seq = -1;
  uint32_t start = 0;      // the tick it began
  int32_t offset = 0;      // ticks its timeline stood still (waits), less ticks jumped ahead (branches)
  uint32_t waitUntil = 0;  // a Wait: the tick it carries on (0: none)
  int32_t waitEvent = -1;  // a Wait for: the event waited on (-1: none)
  uint32_t waitLimit = 0;  // ... the tick it gives up (0: never)
  uint32_t next = 0;       // the next event to play, in time order
  bool cinematic = false;
  bool skipped = false;
  std::vector<Entity> actors;       // units the scene has taken over
  std::vector<uint8_t> actorFlags;  // their script flags before it did
};

struct SimEvent {
  EventType type = EventType::Fire;
  uint8_t owner = 0;
  uint16_t weapon = 0;    // Fire / Impact
  uint16_t unitType = 0;  // UnitDied
  Vec2i from;             // Fire: muzzle position
  Vec2i at;               // Fire: aim point; Impact / UnitDied: position
  Angle facing = 0;       // UnitDied: body facing
  Angle turret = 0;       // UnitDied: turret facing
  int16_t byWeapon = -1;  // UnitDied: the weapon of the killing blow (-1: none - drowned, scripted, a wreck)
  bool hit = true;        // Impact: did it hit a unit
  int32_t amount = 0;     // GroupFormed: members
  std::string text;       // ScriptMessage
};

struct SimStats {
  // Milliseconds spent in each step during the last tick (for profiling).
  float msPaths = 0, msOrders = 0, msMove = 0, msSpatial = 0, msSeparation = 0, msVision = 0, msTargeting = 0,
        msWeapons = 0, msProjectiles = 0, msEconomy = 0;
  uint32_t pathSearches = 0;
  uint64_t pathExpansions = 0;
  uint32_t pathQueue = 0;
  uint32_t projectiles = 0;
};

// Commands in binary, for save games and replays. `withText`: the command's
// text field is in the data (state version 8 / save file version 3 on).
void writeCommand(ByteWriter& w, const Command& c);
Command readCommand(ByteReader& r, bool withText = true);

// A rectangle of tiles, inclusive.
struct TileRect {
  int32_t x0 = 0, y0 = 0, x1 = -1, y1 = -1;
  bool empty() const { return x1 < x0 || y1 < y0; }
  bool contains(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

class MissionLua;

class Simulation {
 public:
  ~Simulation();
  // The simulation owns the map's building layer (Map::block) while it runs.
  Simulation(Map& map, const UnitTypeRegistry& types, const WeaponRegistry& weapons, uint64_t seed);

  // Commands from players and the editor. While recording, each one is also
  // logged with the tick it applies on, which is all a replay needs.
  void queue(Command cmd) {
    if (recording_) log_.push_back({tick_, cmd});
    pending_.push_back(std::move(cmd));
  }
  void tick();

  uint32_t tickCount() const { return tick_; }
  Registry& registry() { return reg_; }
  const UnitTypeRegistry& types() const { return types_; }
  const WeaponRegistry& weapons() const { return weapons_; }
  // The type and weapon registries were changed under the running battle
  // (rules editor, live): gives units the parts their new rules call for
  // (guns, turrets, supply loads) and caps health at the new maximum.
  // Type and weapon numbers must not have moved (see pioneer::stabiliseRules).
  void rulesChanged();
  const Map& map() const { return map_; }
  const PlayerState& playerState(uint8_t p) const { return players_[p % MAX_PLAYERS]; }

  // --- Building rules (also used by the UI to show what is allowed) -----------
  // Top-left tile of a structure whose footprint is centred on `centre`.
  Vec2i footprintOrigin(int type, Vec2i centre) const;
  // Ground is clear for this structure (terrain, other structures, units).
  bool canPlace(int type, Vec2i origin, bool anySlope = false, bool ignoreUnits = false) const;
  // 9.28: a building (not a field work or a bridge) would stand on a road there: bases go beside the roads,
  // never in the middle of one, so building there is refused.
  bool blocksRoad(int type, Vec2i origin) const;
  // Within building range of the player's own structures.
  bool inBuildRange(uint8_t player, int type, Vec2i origin) const;
  // The player owns what this type requires, and something that can make it.
  bool canProduce(uint8_t player, int type) const;
  // Structure entity on a tile, or kNullEntity.
  Entity structureAt(int tx, int ty) const;
  // Damage reduction (percent) infantry gets on a tile from fortifications.
  uint8_t coverAt(int tx, int ty) const;  // percent less damage for men there: works, buildings, and the ground (9.22)
  uint8_t groundCoverAt(int tx, int ty) const;  // the ground's share: woods, their edge, rocks, logs, fences (9.22)
  // The battle's own cover (9.22): shell craters (for good) and burnt-out vehicles (while their wreck stands).
  struct BattleMark {
    int32_t tile = 0;
    uint32_t until = 0;  // tick it goes (UINT32_MAX: stays)
    uint8_t cover = 0;
  };
  const std::vector<BattleMark>& battleMarks() const { return battleMarks_; }
  uint8_t battleCoverAt(int tx, int ty) const;
  // A fold of the ground between a shooter and its target hides most of the target (9.22): percent less damage.
  int32_t reverseSlopePercent(Vec2i target, Vec2i shooter) const;
  static constexpr uint8_t kCraterCover = 25, kWreckCover = 30, kRubbleCover = 28;
  static constexpr int32_t kWreckHeight = 28, kRubbleHeight = 20;  // what they hide behind them (9.25)
  static constexpr uint32_t kWreckTicks = 480 * TICKS_PER_SECOND;  // as long as the wreck is drawn
  static constexpr size_t kMaxBattleMarks = 4096;
  // --- Buildings knocked about (9.29, damage.cpp) --------------------------------------------------------------
  // 0 intact, 1 damaged (below 70 % of its health), 2 badly damaged (below 35 %). What is left once it falls is
  // a ruin (ruins()). Every structure has these; the look follows them, the rules below only buildings men hold.
  static int damageStateFor(int32_t health, int32_t maxHealth);
  int damageState(Entity structure) const;
  // How many men a building holds now: all of them, three quarters damaged, half badly damaged (rounded up).
  // Men beyond that get out as it crosses into a worse state.
  int32_t garrisonRoom(Entity building) const;
  // What stands where a building fell: drawn as its ruin; it gives men cover and hides a little (its rubble,
  // battleMarks). Building on the spot clears it.
  struct Ruin {
    uint16_t type = 0;
    uint8_t owner = 0;
    uint8_t turned = 0;
    uint16_t yaw = 0;
    int32_t tx = 0, ty = 0;   // the footprint's top-left tile (as CStructure)
    int32_t x = 0, y = 0;     // where the building stood (its position, leptons)
    uint8_t w = 1, h = 1;
    uint32_t tick = 0;        // when it fell
  };
  const std::vector<Ruin>& ruins() const { return ruins_; }
  static constexpr size_t kMaxRuins = 2048;
  // --- Trains (9.29, trains.cpp) ------------------------------------------------------------------------------------
  // A train runs along a railway of the map: its cars are units (they fight, burn and leave wrecks like any
  // vehicle) that the train moves, never orders. It gathers speed, runs to the end of the line and stops there - or
  // runs off the map where the line leaves it. Lose the locomotive and it rolls to a stop; a car destroyed while it
  // runs derails it: everything stops, the cars beside the wreck are hurt in the crash.
  enum class TrainKind : uint8_t { Goods = 0, Supply, Armoured, Evacuation, Flak, Engine, Count };
  static const char* trainKindName(TrainKind k);
  struct Train {
    int32_t line = -1;          // Map::railways
    int32_t at = 0;             // the lead car's middle, leptons along `path`
    int32_t speed = 0;          // leptons a tick now
    int32_t top = 0;            // leptons a tick it is running up to (0: stopping)
    uint8_t owner = NEUTRAL_OWNER;
    uint8_t state = 0;          // kRunning, kStopped, kDerailed, kGone
    uint8_t kind = 0;           // TrainKind
    uint8_t pad = 0;
    std::vector<Entity> cars;   // lead first
    std::vector<int32_t> lengths;  // each car's length, leptons
    std::vector<Vec2i> path;    // the line, a point every kTrainStep leptons, the way the train runs
  };
  static constexpr uint8_t kTrainRunning = 0, kTrainStopped = 1, kTrainDerailed = 2;
  static constexpr int32_t kTrainStep = 64, kTrainTop = 34, kTrainGap = 24;
  const std::vector<Train>& trains() const { return trains_; }
  // Sends a train of a kind along railway `line` from its start (or its far end), for `owner`, its cars named
  // `name` (scripts find them by it). Returns its index, or -1 (no such railway, too short a line).
  int sendTrain(int line, TrainKind kind, uint8_t owner, bool fromFarEnd, const std::string& name);
  // Stops the trains whose cars are named `name` (go: sets them running again).
  void stopTrains(const std::string& name, bool go);
  void stepTrains();
  // --- Abandoned vehicles (9.29, capture.cpp) -----------------------------------------------------------------------
  // A vehicle flagged kScriptCapturable belongs to nobody, has no crew (it neither shoots nor is shot at) and goes to
  // the first side whose infantry come within kVehicleCaptureReach of it with no enemy infantry as close: it then fights
  // for them like any of their own.
  static constexpr int32_t kVehicleCaptureReach = 2 * LEPTONS_PER_TILE;
  void stepCapture();
  // Leaves units abandoned (capturable) or takes that back (owned by `owner`): the Mission Maker's setting.
  void setAbandoned(Entity unit, bool abandoned, uint8_t owner);
  // Idle units under fire or in a fight step to the best cover close by (9.22).
  void stepCover();
  const Vision& vision() const { return vision_; }
  Vision& vision() { return vision_; }
  // --- Vision 2.0 -----------------------------------------------------------------
  // How sight works in this battle. All off by default: the game sees as it
  // always did. Changed by a SetVisionRules command (scripts, the console).
  struct VisionRules {
    enum : uint16_t {
      kRetiredWoodland = 1,  // 9.22: retired (men in woods hidden from all but scouts); ignored, kept so old files read
      kLineOfSight = 2,  // rising ground hides what lies behind it
      kWeatherSight = 4, // night, twilight and bad weather cut sight further (9.15; see weatherSightPercent)
      kOpenSight = 8,    // 9.25: nothing hides anything (sight is a plain circle, every shot clear): tests, the console
    };
    uint16_t flags = 0;
    uint16_t sightPercent = 100;  // weather and time of day: every sight radius scaled
    // 9.25: always on (hills, buildings, wrecks, smoke and woods); kLineOfSight is kept so old files read.
    bool lineOfSight() const { return !(flags & kOpenSight); }
    bool weatherSight() const { return flags & kWeatherSight; }
  };
  // How far one sees now for the hour and the weather, in percent (100 by day in fair weather; 9.15). Integer
  // arithmetic only, so every machine in a multiplayer battle agrees.
  int32_t weatherSightPercent() const;
  const VisionRules& visionRules() const { return visionRules_; }
  struct SmokeCloud {
    Vec2i at;
    int32_t radius = 0;  // leptons
    uint32_t until = 0;  // tick it has blown away
  };
  const std::vector<SmokeCloud>& smoke() const { return smoke_; }
  // --- The hour and the weather ---------------------------------------------------------
  // Kept here so that a saved or replayed battle shows the same sky. Nothing
  // in the rules reads them: they are only the look (render/environment.hpp).
  // A script that wants night to shorten sight changes the vision rules too.
  struct Environment {
    int32_t daySeconds = 12 * 3600;  // the time of day when the clock was last set...
    uint32_t setTick = 0;            // ...at this tick
    int32_t rate = 0;                // the day runs this many times as fast as the battle (0: the clock stands still)
    uint8_t weather = 0;             // a Weather (core/weather.hpp)...
    uint8_t previous = 0;            // ...turning from this one...
    uint32_t changeTick = 0;         // ...since this tick...
    uint32_t changeTicks = 0;        // ...over this many (0: done)
  };
  const Environment& environment() const { return env_; }
  // The time of day in hours (0 .. 24) at a tick; `tick` may carry a fraction for drawing between ticks.
  double hourAt(double tick) const;
  // How far the weather has turned from `previous` to `weather` at a tick (0 .. 1).
  float weatherChangeAt(double tick) const;
  // From now on (scripts; the console goes through CommandType::SetEnvironment).
  void setTimeOfDay(int32_t daySeconds, int32_t rate);
  void setWeather(uint8_t weather, int32_t seconds);
  // --- Lorries (mounting.cpp, 9.26) ---------------------------------------------------------------
  static constexpr int32_t kMountedSpeed = 300;  // percent of their pace on foot while riding (roads add more)
  bool mounted(uint32_t unit) const;
  // How fast a unit goes on a tile now: its pace, the ground, and lorries for riding men.
  int32_t moveSpeed(uint32_t unit, const UnitTypeDef& def, int tx, int ty) const;
  // --- Line of sight and of fire (sight.cpp, 9.25) ---------------------------------------------
  // Height units (64 a tile): the eye of a man and of a vehicle's crew above the ground; what must show of a target.
  static constexpr int32_t kEyeMan = 24, kEyeVehicle = 32, kTargetLift = 24;
  // The ground at a tile's middle plus whatever stands there and hides what lies behind it (buildings, wrecks,
  // rubble). Worked out again whenever the ground or what stands on it changes.
  int32_t sightHeightAt(int tx, int ty) const;
  // Where a unit's eye is: above its own ground, or at the top of the building it holds (garrisons see over walls).
  int32_t eyeOf(uint32_t unit) const;
  // Is there a clear line between two points, each at an absolute height? Buildings, wrecks, rubble and rising
  // ground on the tiles between hide; more than two tiles of woodland or any smoke does too. Structures `ignoreA`
  // and `ignoreB` (the shooter's building, the target) don't count.
  bool clearLine(Vec2i from, int32_t fromZ, Vec2i to, int32_t toZ, Entity ignoreA = kNullEntity,
                 Entity ignoreB = kNullEntity) const;
  // Can this unit put a direct shot on that one from where it stands?
  bool lineOfFire(uint32_t shooter, uint32_t target) const;
  // May it engage that unit at all: indirect fire needs no line, direct fire does.
  bool canEngage(uint32_t shooter, uint32_t target) const;
  // An enemy its side can't see but can hear (within twice the sight of one of its units): artillery may fire at
  // its chip (9.25).
  bool heard(uint8_t player, uint32_t unit) const;
  // What would be seen from a tile (presentation: the sight fan when giving a move order). 1 = seen.
  void sightFrom(Vec2i at, int radiusTiles, bool vehicle, std::vector<uint8_t>& out) const;
  // Is this unit hidden where it stands (the rules and the ground say so)?
  bool concealed(uint32_t unit) const;
  // A towed gun set up and able to fire; any other unit: true (9.22).
  bool deployed(uint32_t unit) const;
  // Long-range guns hold their ground: spawned on Hold, never hunting what shoots them (9.22).
  static constexpr int32_t kLongRange = 20 * 256;
  bool holdsGround(const UnitTypeDef& def) const;
  // The spider hole (9.18) a unit is or is inside, else UINT32_MAX; how close an enemy must come to see it.
  uint32_t hiddenWorkOf(uint32_t unit) const;
  int32_t revealReach(uint32_t unit) const;
  // Under fire (9.15): percent of its speed a man keeps (prone 55, pinned 0, running 115), of the usual time between
  // his shots (prone 150, pinned 400), and of the damage he takes (prone 70, pinned 55); breaking and running.
  int32_t conditionSpeedPercent(uint32_t unit) const;
  int32_t conditionFirePercent(uint32_t unit) const;
  int32_t conditionShelterPercent(uint32_t unit) const;
  bool routing(uint32_t unit) const;
  // Adds suppression to a man (0..1000; scripts and tests; fire does it by itself).
  void suppress(uint32_t victim, int32_t amount);
  // Abilities (9.15): may this unit use the ability in `slot` of its type's list now (and why not)?
  bool abilityReady(uint32_t unit, int slot, std::string* why = nullptr) const;
  // Ticks before it may (0: ready).
  int32_t abilityCooldown(uint32_t unit, int slot) const;
  int32_t abilitySpeedPercent(uint32_t unit) const;    // sprinting or charging: faster
  int32_t abilityShelterPercent(uint32_t unit) const;  // dug in: less damage
  bool charging(uint32_t unit) const;                  // charging: deaf to fire
  // Does `player`'s side see this unit: its tile in sight, and the unit not hidden from it?
  bool unitVisibleTo(uint8_t player, uint32_t unit) const;
  // A unit's bearing (suppression, morale, posture...); null for one nothing has touched.
  const CCondition* condition(Entity e) const { return reg_.alive(e) ? reg_.pool<CCondition>().tryGet(e.index) : nullptr; }
  // For the systems to come and for tests: the unit's condition, made if it has none.
  CCondition& conditionOf(Entity e);
  Pathfinder& pathfinder() { return pathfinder_; }
  const std::vector<SimEvent>& events() const { return events_; }  // from the last tick
  // Units created by SpawnList commands in the last tick, with their tags.
  const std::vector<SpawnRecord>& spawnLog() const { return spawnLog_; }
  // Teams: players on the same team are allies (no targeting, shared vision).
  uint8_t team(uint8_t player) const { return player < MAX_PLAYERS ? team_[player] : NEUTRAL_OWNER; }
  bool allied(uint8_t a, uint8_t b) const { return a == b || (a < MAX_PLAYERS && b < MAX_PLAYERS && team_[a] == team_[b]); }
  const SimStats& stats() const { return stats_; }

  // --- Support from outside the battlefield (9.14, sim/support.hpp) ---------------------
  const SupportRegistry& support() const { return types_.support(); }
  const SupportState& supportState(uint8_t player, int power) const;
  // Open to the side: a script said so, or (left to the rules) it has a structure the call-in requires.
  bool supportOpen(uint8_t player, int power) const;
  // Can the side call it on `at` now? If not, why ("not ready: recharging", "not enough supplies"...).
  bool canCallSupport(uint8_t player, int power, Vec2i at, std::string* why = nullptr) const;
  int32_t supportRechargeLeft(uint8_t player, int power) const;  // ticks until the next charge (0: full)
  const std::vector<Strike>& strikes() const { return strikes_; }
  // Statistics (9.20, the bench): the supplies' worth of health each weapon has taken from a side's units
  // (health lost x cost / full health). Read by no rule; not saved.
  const std::map<int, int64_t>& worthHitBy(uint8_t owner) const { return worthHit_[owner < MAX_PLAYERS ? owner : 0]; }
  const std::vector<SupplyCrate>& crates() const { return crates_; }
  const std::vector<DownedPlane>& downedPlanes() const { return downed_; }
  // Tiles from `at` to the open sea (deep water joined to the map's edge), -1 if none.
  int32_t seaDistance(Vec2i at) const;
  // A beach near `at` (land beside the open sea, within `rangeTiles`) and a point out at sea off it.
  bool findLanding(Vec2i at, int32_t rangeTiles, Vec2i& sea, Vec2i& beach) const;
  // Scripts.
  void setSupportGate(uint8_t player, int power, SupportState::Gate g);
  void setSupportCharges(uint8_t player, int power, int32_t charges);
  // Planes for the look only (flyover, dogfight, crash), along `dir` (0,0: from owner's side). Returns the strike id.
  uint32_t startSetPiece(SupportKind kind, uint8_t owner, Vec2i at, Vec2i dir, int planes, int seconds, AircraftRole role);
  // Landing craft bring these units (type, count) ashore at the beach nearest `at`. 0 if there is no beach.
  uint32_t scriptLanding(uint8_t owner, Vec2i at, const std::vector<std::pair<int, int>>& units);

  // --- Scenario script ----------------------------------------------------------
  // `keepProgress`: an edit during play keeps what has fired so far.
  void setScript(const ScenarioScript& s, bool keepProgress);
  const ScenarioScript& script() const { return script_; }
  const std::vector<Objective>& objectives() const { return objectives_; }
  bool triggerFired(int i) const { return i >= 0 && i < static_cast<int>(triggerState_.size()) && triggerState_[static_cast<size_t>(i)].fires > 0; }
  bool triggerEnabled(int i) const { return i >= 0 && i < static_cast<int>(triggerState_.size()) && triggerState_[static_cast<size_t>(i)].enabled; }
  int countUnits(uint8_t player, int area, int unitType) const;  // area -1 = whole map

  // --- Mission engine (9.9, mission.cpp) ----------------------------------------
  // The play area: the part of the map a side may act in (orders, building,
  // camera). Empty rect = the whole map. Per player; ANY_PLAYER sets all.
  TileRect playArea(uint8_t player) const;
  bool playAreaLimited(uint8_t player) const { return player < MAX_PLAYERS && !playArea_[player].empty(); }
  bool inPlayArea(uint8_t player, int tx, int ty) const;
  Vec2i clampToPlayArea(uint8_t player, Vec2i leptons) const;
  void setPlayArea(uint8_t player, TileRect r);
  const std::vector<MissionCountdown>& countdowns() const { return countdowns_; }
  // Seconds left on a countdown (rounded up), or -1 if there is none by that name.
  int32_t countdownLeft(const std::string& label) const;
  const std::vector<MissionMarker>& markers() const { return markers_; }
  int32_t counter(const std::string& name) const {
    auto it = counters_.find(name);
    return it == counters_.end() ? 0 : it->second;
  }
  const std::map<std::string, int32_t>& counters() const { return counters_; }
  int32_t kills(uint8_t p) const { return p < MAX_PLAYERS ? kills_[p] : 0; }
  int32_t losses(uint8_t p) const { return p < MAX_PLAYERS ? losses_[p] : 0; }
  int32_t incomeRate(uint8_t p) const { return p < MAX_PLAYERS ? incomeRate_[p] : 100; }
  bool cinematic(uint8_t p) const { return p < MAX_PLAYERS && cinematic_[p]; }
  // The mission's difficulty (campaign setting): 0 easy, 1 normal, 2 hard.
  uint8_t missionDifficulty() const { return difficulty_; }
  void setMissionDifficulty(uint8_t d) { difficulty_ = std::min<uint8_t>(d, 2); }
  // Spawn counts on easy / normal / hard, percent.
  static int32_t difficultyScale(uint8_t d) { return d == 0 ? 70 : d >= 2 ? 135 : 100; }
  // Named units and script flags.
  const std::string& unitName(Entity e) const;
  uint8_t scriptFlags(Entity e) const;
  bool invulnerable(uint32_t e) const;
  bool aiMayCommand(uint32_t e) const;
  std::vector<Entity> named(const std::string& name) const;
  int32_t nameIndex(const std::string& name);  // finds or adds it (0 for "")
  const std::vector<std::string>& names() const { return names_; }
  // When the trigger last fired (tick), and how many times.
  uint32_t triggerFires(int i) const { return i >= 0 && i < static_cast<int>(triggerState_.size()) ? triggerState_[static_cast<size_t>(i)].fires : 0; }
  uint32_t triggerLastFire(int i) const { return i >= 0 && i < static_cast<int>(triggerState_.size()) ? triggerState_[static_cast<size_t>(i)].lastFire : 0; }
  struct Patrol {
    std::vector<Entity> units;
    Vec2i a, b;
    uint8_t leg = 0;  // 0: heading for b, 1: heading for a
  };
  const std::vector<Patrol>& patrols() const { return patrols_; }
  // --- The mission model: phases, waves, paths, goals (mission.cpp) -------------
  // The current phase's number (-1: the mission has no phases, or has not begun).
  int32_t missionPhase() const { return phase_; }
  // A play-test that begins at phase `p` (the Mission Maker's "test from any
  // phase"): set before the first tick. The phases before it are entered at
  // once, in order, and their goals count as met. Not saved: tests only.
  void startAtPhase(int32_t p) { startPhase_ = p; }
  uint32_t phaseSeconds() const { return phase_ >= 0 ? (tick_ - phaseTick_) / TICKS_PER_SECOND : 0; }
  // A goal's state: 0 not begun, 1 open, 2 done, 3 failed; and the objective it shows as (-1: none yet).
  uint8_t goalState(int goal) const { return goal >= 0 && goal < static_cast<int>(goalState_.size()) ? goalState_[static_cast<size_t>(goal)].state : 0; }
  int32_t goalObjective(int goal) const { return goal >= 0 && goal < static_cast<int>(goalState_.size()) ? goalState_[static_cast<size_t>(goal)].objective : -1; }
  size_t wavesPending() const { return waveRuns_.size(); }
  // --- The mission's Lua script (sim/mission_lua.hpp) -----------------------------
  MissionLua* lua() { return lua_.get(); }
  // What went wrong in it lately (compile errors, run-time errors, runaway loops).
  const std::vector<std::string>& scriptErrors() const;
  // For the Lua bridge: an action carried out, a condition tested, the simulation's dice.
  void luaPerform(const Action& a);
  bool luaTest(const Condition& c) const;
  uint32_t luaRandom(uint32_t n);  // 0 .. n-1
  size_t routesRunning() const { return routes_.size(); }
  // --- Cutscenes and event sequences (9.23, sequence_run.cpp) ---------------------
  const std::vector<SequenceRun>& sequenceRuns() const { return sequenceRuns_; }
  // How far into its timeline a run is, in tenths of a second.
  int32_t sequenceTime(const SequenceRun& r) const;
  bool sequencePlaying(int32_t seq) const;
  uint32_t sequenceTimesDone(int32_t seq) const {
    return seq >= 0 && seq < static_cast<int32_t>(sequenceDone_.size()) ? sequenceDone_[static_cast<size_t>(seq)] : 0;
  }
  // Starts a sequence (from `fromTenths` into it: the Mission Maker's "test from the playhead").
  void playSequence(int32_t seq, int32_t fromTenths = 0);
  // The Mission Maker's "test from here": this scene, from the playhead, instead of the intro.
  void testSequence(int32_t seq, int32_t fromTenths) {
    introDone_ = true;
    playSequence(seq, fromTenths);
  }
  // Stops one (-1: all); `skip` carries out what is left of it at once, as skipping does.
  void stopSequence(int32_t seq, bool skip);
  // Whether a side may skip what plays now (a cinematic scene that allows it).
  bool canSkipSequence() const;
  // Men give up (9.23 actors, 9.24 prisoners): hands up, hold fire, no longer a target; the nearest enemy
  // within ten tiles is their captor (they follow his men about and can be taken to the prison camp).
  void surrender(const std::vector<Entity>& units);
  // --- Set pieces (9.24, set_pieces.cpp) -------------------------------------------
  // A civilian or a prisoner: nobody's fighting strength.
  bool bystander(uint32_t e) const;
  int32_t prisonersHeld(uint8_t captor, int32_t area = -1) const;
  int32_t namedLostPercent(const std::string& name) const;
  // Veterancy (only in missions that switch it on): 0 green, 1 regular, 2 veteran, 3 elite.
  int rank(uint32_t e) const;
  void addExperience(uint32_t e, int32_t points);
  struct ReinforcementState {
    uint32_t readyTick = 0;
    int32_t used = 0;
  };
  ReinforcementState reinforcementState(int32_t i) const;
  bool canCallReinforcements(uint8_t player, int32_t i, std::string* why = nullptr) const;
  bool civiliansPresent() const { return civiliansAlive_; }

  // --- Computer players ---------------------------------------------------------
  const SkirmishAi& ai() const { return ai_; }
  // --- Tutorials and campaigns ----------------------------------------------------
  const std::string& hint(uint8_t p) const { return hints_[p % MAX_PLAYERS]; }
  const std::string& highlight(uint8_t p) const { return highlights_[p % MAX_PLAYERS]; }
  bool buildLocked(uint8_t p, int type) const {
    const auto& l = buildLocks_[p % MAX_PLAYERS];
    return type >= 0 && type < static_cast<int>(l.size()) && l[static_cast<size_t>(type)];
  }
  int32_t flag(const std::string& name) const {
    auto it = flags_.find(name);
    return it == flags_.end() ? 0 : it->second;
  }
  const std::map<std::string, int32_t>& flags() const { return flags_; }
  // Before a mission starts: the flags a campaign carries over from earlier missions.
  void setFlags(std::map<std::string, int32_t> f) { flags_ = std::move(f); }
  // For the AI (and scripts): queue a command without logging it.
  void queueInternal(Command cmd) { pending_.push_back(std::move(cmd)); }

  // --- Saving and replays -------------------------------------------------------
  // The whole simulation state (not the terrain, which is saved with the map).
  // Loading continues exactly where saving stopped: same state hash.
  void saveState(ByteWriter& w) const;
  // `savedTypes`: the unit type ids, in order, of the rules the state was saved
  // with (save meta "types"). Units and queued orders are renumbered to these
  // rules by id, so adding a unit type (a new faction, a mod) doesn't scramble
  // older saves. Sets `remapped` when any number changed.
  bool loadState(ByteReader& r, std::string& error, const std::vector<std::string>* savedTypes = nullptr,
                 bool* remapped = nullptr);
  // The unit type ids in registry order, for the save meta.
  std::vector<std::string> typeIds() const;
  // The state is saved in sections, one per system, as tagged chunks: a
  // system added later brings its own section and older saves still load.
  struct SectionInfo {
    uint32_t tag;      // fourcc
    const char* name;  // the tag as text, without padding
    const char* what;  // for people
    bool required;     // a state without it is refused
    int since;         // the old (pre-chunk) state version that first had it
  };
  static const std::vector<SectionInfo>& stateSections();
  // A checksum of each section (of the bytes it would save) and of them all.
  // Much dearer than stateHash(): for finding which system two runs differ
  // in, not for every tick.
  struct StateDigest {
    struct Section {
      uint32_t tag = 0;
      uint64_t hash = 0;
      uint32_t bytes = 0;
    };
    uint32_t tick = 0;
    uint64_t total = 0;
    std::vector<Section> sections;
  };
  StateDigest digest() const;
  // Names of the sections two digests disagree on.
  static std::vector<std::string> digestDifference(const StateDigest& a, const StateDigest& b);
  // What the last loadState() left out (sections or components of a newer version).
  const std::vector<std::string>& loadNotes() const { return loadNotes_; }
  struct LoggedCommand {
    uint32_t tick;
    Command cmd;
  };
  void startRecording() {
    recording_ = true;
    log_.clear();
    hashLog_.clear();
  }
  // While recording: the state checksum once a second, for replays to check
  // themselves against (see sim/determinism.hpp).
  const std::vector<HashSample>& hashLog() const { return hashLog_; }
  void stopRecording() { recording_ = false; }
  bool recording() const { return recording_; }
  const std::vector<LoggedCommand>& commandLog() const { return log_; }

  // Deterministic checksum of the whole simulation state. Two runs given the
  // same commands must always produce the same hash.
  uint64_t stateHash();

  // --- Formations (formation.cpp) -------------------------------------------------
  // The march a unit is part of, or null.
  const CFormation* formationOf(Entity unit) const;
  // The shape a unit was last ordered in (Box if never).
  Formation shapeOf(Entity unit) const;
  // Where each of `units` would stand if ordered there now (world leptons, in
  // no particular unit order): for the interface's preview of a dragged front.
  std::vector<Vec2i> formationPreview(const std::vector<Entity>& units, Vec2i target, Formation f, int32_t formFacing,
                                      int32_t formWidth) const;
  // Reverse gear: would this vehicle back up to `to` (a short way to its rear)
  // instead of turning round? Farther when it is in contact with the enemy.
  bool wouldReverse(Entity e, Vec2i to) const;
  size_t unitCount() { return reg_.pool<CUnit>().size(); }
  int32_t maxRange(const UnitTypeDef& def) const;

 private:
  struct PathRequest {
    Entity unit;
    Vec2i goal;
    uint32_t id;
  };

  // commands (simulation.cpp)
  Entity spawnUnit(uint16_t type, uint8_t player, Vec2i pos, Angle facing);
  // 9.28: a building at any angle round `centre` (spawnUnit with facing | kExactYaw comes here).
  Entity spawnTurned(uint16_t type, uint8_t player, Vec2i centre, Angle yaw);
  void applyCommand(const Command& cmd);
  void orderMove(const std::vector<Entity>& units, Vec2i target, OrderType type, const Command& cmd);
  // A group's slots: who stands where in the frame of the formation.
  struct FormationLayout {
    std::vector<Entity> units;    // every mover, block by block (tracked, wheeled, foot)
    std::vector<Vec2i> local;     // slots in the target's frame: x across the front, y backwards (leptons)
    std::vector<size_t> blockEnd; // end index of each block in `local`
    std::vector<Locomotor> blockLoco;
    std::vector<int32_t> blockSpacing;  // each block's distance between ranks
    Vec2i centre;                 // the frame's centre, same coordinates
    Vec2i centroid;               // where the group is now (world leptons)
    Angle facing = 0;             // the front the formation ends up with
  };
  bool layoutFormation(const std::vector<Entity>& units, Vec2i target, Formation f, int32_t formFacing, int32_t formWidth,
                       FormationLayout& out) const;
  Vec2i fitFormation(const FormationLayout& L, Vec2i target, Angle facing) const;
  void stepFormations();
  Formation infantryShape(const std::vector<Entity>& units, Vec2i target) const;  // 9.26
  Vec2i coverNear(Vec2i at, int reachTiles) const;  // the best cover a man can take near a spot (9.26)
  void stepMounting();
  void setMounted(uint32_t unit, bool on);
  bool mountDanger(uint8_t owner, Vec2i at, const std::vector<Entity>& men) const;
  void orderMounted(const std::vector<Entity>& units, uint8_t player, int32_t mode);
  void releaseFormation(CFormation& f);
  void reactToFire(uint32_t ei, CCombat& c, CUnit& u, const CPosition& p, COrder& o);
  void setOrderIdle(Entity e);
  void retreat(const std::vector<Entity>& units);
  // The soldier's condition (condition.cpp, 9.15).
  void suppressAround(int weapon, uint8_t owner, Vec2i at);
  void shaken(Vec2i at, uint8_t owner);
  void openFire(uint32_t shooter, const WeaponDef& wd);
  bool spotted(uint8_t owner, Vec2i at) const;
  int32_t ambushPercent(Entity shooter, int weapon, ArmorClass armor) const;
  void stepCondition();
  void stepMines();
  // Unit abilities (abilities.cpp, 9.15).
  void useAbility(const Command& cmd);
  bool performAbility(uint32_t unit, int slot, Vec2i at);
  void stepAbilities();
  void fireShot(uint32_t shooter, int weapon, Vec2i from, Vec2i at, Entity target, int32_t wide = 0);
  CAbilities& abilitiesOf(Entity e);
  // Towed guns (9.22): deploying when they stop, packing up before they move (movement.cpp).
  void stepDeploy();
  void applyEdit(const UnitEdit& ed);

  // movement (movement.cpp)
  void requestPath(Entity e, Vec2i goal);
  void setPath(Entity e, std::vector<Vec2i> path);
  int32_t reverseReach(uint32_t ei, const UnitTypeDef& def) const;
  void processPathQueue();
  void stepOrders();
  void stepMovement();
  void rebuildSpatial();
  void stepSeparation();
  void stepVision();
  void rebuildGround();  // woodland and smoke on the vision's ground layer

  // support (support.cpp)
  void resetSupport();
  void stepSupport();
  void callSupport(const Command& cmd);
  void stampSupportVision();
  void rebuildSea() const;
  Vec2i strikeHeading(uint8_t owner, Vec2i target);
  void layFlight(Strike& s, Vec2i dir) const;
  uint32_t launchStrike(int power, SupportKind kind, AircraftRole role, uint8_t owner, Vec2i target, Vec2i dir, int planes,
                        int shots, int32_t speed, int32_t delay, int32_t value);
  void supportEvent(EventType t, uint8_t owner, Vec2i at, int32_t amount, uint16_t unitType = 0);
  void saveSupport(ByteWriter& w) const;
  bool loadSupport(ByteReader& r);

  // economy and structures (economy.cpp)
  void occupy(uint32_t e, const UnitTypeDef& def, Vec2i origin);
  // Levels a new building's plot and eases the ground round it into the slope.
  void levelPlot(uint32_t e, const UnitTypeDef& def, Vec2i origin);
  // 9.28: the same for a turned building: its tiles level, the ground round them eased in.
  void levelTiles(uint32_t e, const std::vector<Vec2i>& tiles);
  void destroyEntity(uint32_t e);
  // Ground units in the tile rectangle that can no longer stand where they are
  // (the ice broke, the land flooded) go under.
  void drownIn(int x0, int y0, int x1, int y1);
  void recomputeCover();
  void stepEconomy();
  void stepProduction(uint8_t player);
  void stepRepairs();
  void completeUnit(uint8_t player, uint16_t type);
  Entity producerFor(uint8_t player, const std::string& role) const;
  Vec2i exitOf(Entity structure) const;
  bool transportExit(Entity vehicle, Vec2i& out) const;  // 9.18: false when afloat with no shore beside it
  void applyEconomyCommand(const Command& cmd);
 public:
  bool canRepair(Entity engineer, Entity target) const;
  // --- Organisation, shelter and supply (organisation.cpp) ---------------------
  const CGroup* groupOf(Entity unit) const;
  int32_t groupBonus(Entity shooter) const;  // extra firepower, percent
  static int32_t echelonSize(bool vehicles, Echelon e);
  bool canGarrison(Entity unit, Entity building) const;
  // A piece of a field-work line that men man: a trench or a sandbag wall.
  // Men in it stay visible, fire out, and leave only when told to evacuate
  // (not when ordered to move).
  bool isTrench(Entity structure) const;
  // Where the i-th man of a trench or sandbag piece takes post (leptons):
  // along the dug channel, or just behind the wall of bags.
  Vec2i fieldworkSlot(Entity piece, size_t i) const;
  // Neighbours of the same kind and side: +X 1, +Y 2, -X 4, -Y 8.
  int fieldworkMask(Entity piece) const;
  int32_t groupStrength(const std::vector<Entity>& members, bool combined) const;
  void applyCommandBody(const Command& cmd);
  bool inTrench(Entity unit) const;
  int garrisonLevel(Entity building) const;  // 0 empty, 1..3 how fortified it looks
  std::vector<Vec2i> trenchLine(Entity piece) const;
  // --- Logistics points (9.6) --------------------------------------------------
  // The map's supply points are logistics points: a side that holds one alone
  // for a while gets a logistics office there, and three supply trucks that
  // carry money from it to the side's headquarters.
  struct PointState {
    uint8_t side = 0xFF;    // who is taking it (0xFF: nobody)
    uint16_t progress = 0;  // ticks held so far
  };
  static constexpr int32_t kCaptureTicks = 12 * TICKS_PER_SECOND;
  static constexpr int32_t kCaptureReach = 3 * LEPTONS_PER_TILE + 128;
  const PointState& pointState(size_t point) const {
    static const PointState none;
    return point < points_.size() ? points_[point] : none;
  }
  Entity officeOn(int point) const;       // the logistics office standing on a point, or null
  int pointUnder(int type, Vec2i origin) const;  // a logistics point this footprint would cover, or -1
  int officeTrucks(Entity office) const;  // supply trucks working for it
  // How many more of this type the player may have (per-yard limits); INT32_MAX = no limit.
  int32_t roomFor(uint8_t player, int type) const;
  // How fast `player`'s line builds this type, in halves of the normal speed
  // (2 = normal; every further building of the kind that builds it adds one, up to 6).
  int32_t lineSpeed(uint8_t player, int type) const;
  // Percent faster a unit of `owner` at (x, y) fires: the best friendly aura over it.
  int32_t fireRateBonus(uint8_t owner, int32_t x, int32_t y) const;
  // Tests and tools: hurt a unit as a weapon would (hundredths of a hit point).
  void debugDamage(Entity e, int32_t centi) {
    if (reg_.alive(e) && reg_.has<CUnit>(e)) damage(e.index, centi, kNullEntity);
  }
 private:
  uint16_t nextGroupNumber(uint8_t owner, bool vehicles, Echelon e);
  Entity makeGroup(const std::vector<Entity>& members, uint8_t owner, bool vehicles, Echelon e);
  void disband(Entity group);
  void bindUnits(const std::vector<Entity>& units, uint8_t owner);
  void refreshGroup(Entity group);
  void stepGroups();
  void enterBuilding(Entity u, Entity b);
  void leaveBuilding(Entity u);
  void applyOccupy(const Command& cmd);
  void applyUnload(const Command& cmd);
  void stepGarrisons();
  int32_t shelterPercent(uint32_t victim) const;
  int32_t escortPercent(uint32_t victim) const;  // beside a friendly armoured carrier (9.17): 100 = no escort
  void stepIncome();
  void stepPoints();
  void stepConvoys();
  void checkDefeat();

  // scripting (script.cpp)
  void stepScript();
  bool evaluate(const Condition& c, size_t trigger) const;
  bool test(const Condition& c, size_t trigger) const;
  void perform(const Action& a, size_t depth = 0);
  std::vector<Entity> unitsIn(uint8_t player, int area, int unitType) const;
  std::vector<Entity> actionUnits(const Action& a) const;  // by name, or by player, area and type
  std::vector<Entity> structuresIn(uint8_t player, int area, int unitType) const;
  void setScriptFlags(Entity e, uint8_t mask, uint8_t bits);
  void setUnitName(Entity e, int32_t name);
  void stepMission();  // countdowns, patrols, waves, routes
  void stepPhases();   // phase changes and the model's goals (with the script, three times a second)
  void stepSequences();  // cutscenes and event sequences (9.23)
  void stepSetPieces();  // civilians, prisoners (9.24)
  void spawnCivilians();
  void noteDanger(Vec2i at);
  void callReinforcements(int32_t i, bool free);
  void deployCore(const Command& cmd);
  int32_t rankFirePercent(uint32_t e) const;
  int32_t rankShelterPercent(uint32_t e) const;
  void runSequenceEvent(size_t run, const MissionSequence::Event& e, int32_t index, bool skipping);
  bool sequenceTest(const MissionSequence::Event& e) const;
  std::vector<Entity> sequenceActors(size_t run, const std::string& name);
  void finishSequence(size_t run);
  void sequenceJump(SequenceRun& r, int32_t tenths);
  SimEvent& pushEvent(EventType t, uint8_t owner);
  void sequenceTeleport(const std::vector<Entity>& units, Vec2i to);
  Vec2i areaMiddle(int32_t area) const;  // leptons; (-1,-1) if there is no such area
  void rebuildLua(bool keepProgress);
  void enterPhase(int32_t p);
  void sendWave(int32_t wave);
  void launchWave(const MissionWave& w);
  void followPath(const std::vector<Entity>& units, int32_t path, bool attack);
  void saveSection(uint32_t tag, ByteWriter& w) const;
  bool loadSection(uint32_t tag, ByteReader& r, int version, std::string& error);
  void resetSection(uint32_t tag);
  void saveMission(ByteWriter& w) const;
  bool loadMission(ByteReader& r);
  void resetMission();
  bool commandable(const Command& cmd, Entity e) const;  // locked units ignore their player's orders

  // combat (combat.cpp)
  void stepTargeting();
  // Scouts fall back a few tiles from enemies that come close (9.3).
  void stepScouts();
  void stepWeapons();
  void stepProjectiles();
  void impact(int weapon, uint8_t owner, Vec2i at, Entity directTarget, Vec2i from, Entity shooter);
  void damage(uint32_t victim, int32_t amount, Entity shooter = kNullEntity);
  bool canSee(uint8_t player, int32_t x, int32_t y) const;
  void removeDead();

  Map& map_;
  const UnitTypeRegistry& types_;
  const WeaponRegistry& weapons_;
  mutable Registry reg_;  // pools are created on first use, even from const queries
  Rng rng_;
  uint32_t tick_ = 0;
  std::vector<Command> pending_;
  std::vector<SimEvent> events_;
  std::vector<SpawnRecord> spawnLog_;
  std::array<uint8_t, MAX_PLAYERS> team_{0, 1, 2, 3, 4, 5, 6, 7};
  std::array<PlayerState, MAX_PLAYERS> players_{};
  std::vector<uint32_t> tileStructure_;  // entity index per tile, UINT32_MAX = none
  std::vector<uint8_t> cover_;
  std::vector<uint8_t> groundCover_;  // derived from the props and the wood layer (rebuildGround), not saved
  std::vector<BattleMark> battleMarks_;  // craters and wrecks (saved, section BATT)
  std::vector<uint8_t> battleCover_;     // the marks laid on the tiles (derived, not saved)
  bool battleDirty_ = true;
  void addBattleMark(Vec2i at, uint8_t cover, uint32_t until);
  void stepBattleMarks();
  bool coverDirty_ = false;
  std::array<bool, MAX_PLAYERS> playedOnce_{};
  int32_t structureReach_ = 0;  // how far a structure's edge reaches beyond its centre (largest standing)
  std::vector<PointState> points_;  // one per map supply point
  struct Aura {
    uint8_t owner;
    Vec2i at;
    int32_t radius, fireRate;
  };
  std::vector<Aura> auras_;  // rebuilt every second

  struct TriggerState {
    bool enabled = true;
    uint32_t fires = 0;
    uint32_t lastFire = 0;
  };
  ScenarioScript script_;
  std::vector<TriggerState> triggerState_;
  std::array<bool, MAX_PLAYERS> scriptDefeated_{};
  struct RevealedArea {
    uint8_t player;
    int32_t area;
  };
  std::vector<RevealedArea> revealed_;  // areas a script has revealed for good
  // Scratch for stepVision: one unit's sight (tile, radius in tiles, owner). Not saved.
  struct VisionStamp {
    int16_t x, y, r;
    uint8_t owner;
    uint8_t scout;
    int32_t eye = 0;  // absolute height of the eye (9.25)
    int16_t skip = 0;  // steps of its own building's roof to look past (a garrison)
  };
  std::vector<VisionStamp> visionStamps_;
  VisionRules visionRules_;
  std::vector<SmokeCloud> smoke_;
  Environment env_;
  // Support (9.14).
  std::vector<std::vector<SupportState>> support_;  // [player][call-in]
  std::vector<Strike> strikes_;
  std::vector<SupplyCrate> crates_;
  std::vector<DownedPlane> downed_;
  struct SupportReveal {
    uint8_t owner = 0;
    Vec2i at;
    int16_t radius = 0;  // tiles
    uint32_t until = 0;
  };
  std::vector<SupportReveal> supportReveals_;
  struct PendingDrop {  // men under their parachutes
    uint32_t tick = 0;
    uint8_t owner = 0;
    Vec2i at;
    int32_t radius = 0;
    int32_t first = 0, count = 0;  // which of the call-in's men (in its list) this plane carried
    int32_t power = -1;
    uint32_t strike = 0;
  };
  std::vector<PendingDrop> pendingDrops_;
  std::map<uint32_t, std::vector<std::pair<int, int>>> landingUnits_;  // scripted landings: strike -> (type, count)
  uint32_t nextStrikeId_ = 1;
  std::array<std::vector<uint16_t>, MAX_PLAYERS> ownedTypes_;  // structures each side has, by type (scratch, once a second)
  mutable std::vector<uint16_t> seaDist_;  // tiles to the open sea (scratch)
  mutable uint32_t seaRevision_ = UINT32_MAX;
  bool groundDirty_ = true;       // the woodland layer must be worked out again
  uint32_t groundProps_ = 0;      // how many props the map had when it was
  std::vector<int32_t> tileHeights_;  // for line of sight: each tile's height at its middle (scratch)
  uint32_t heightsRevision_ = UINT32_MAX;
  size_t propsSeen_ = SIZE_MAX;            // 9.29: the props counted when propHeights_ was made
  std::vector<int32_t> propHeights_;       // 9.29: per tile, what a prop there adds to the sight height
  // 9.25: tileHeights_ plus what stands on each tile (scratch, from the map, structures and battle marks).
  std::vector<int32_t> sightHeights_;
  uint64_t sightKey_ = 0;
  void rebuildSight();
  Vec2i firingSpot(uint32_t unit, uint32_t target) const;  // a tile near it with a clear shot, or {-1, -1}
  std::vector<Vec2i> pendingRubble_;
  // 9.29: buildings knocked into a worse state this tick (their garrison may have to shrink), and those that fell.
  std::vector<uint32_t> pendingRoom_;
  std::vector<Ruin> pendingRuins_, ruins_;
  std::vector<Train> trains_;  // 9.29 (section RAIL)
  void fitGarrisons();
  void clearRuins(int x0, int y0, int x1, int y1);
  std::vector<std::pair<uint32_t, uint32_t>> targetScratch_;  // (distance, unit) while choosing a target  // tiles of buildings knocked down this tick: rubble once they are gone
  // Tutorials and campaigns.
  std::array<std::string, MAX_PLAYERS> hints_, highlights_;
  std::array<std::vector<uint8_t>, MAX_PLAYERS> buildLocks_;  // by unit type: 1 = a script forbids it
  std::array<std::array<uint32_t, 32>, MAX_PLAYERS> ordersGiven_{};  // by CommandType, human players only
  std::map<std::string, int32_t> flags_;
  std::vector<Objective> objectives_;
  // Mission engine (9.9).
  std::array<TileRect, MAX_PLAYERS> playArea_{};
  std::vector<MissionCountdown> countdowns_;
  std::vector<MissionMarker> markers_;
  std::map<std::string, int32_t> counters_;
  std::array<int32_t, MAX_PLAYERS> kills_{}, losses_{};
  // The under-attack alert's pace (9.15): presentation only, not saved.
  std::array<uint32_t, MAX_PLAYERS> alertTick_{};
  std::array<Vec2i, MAX_PLAYERS> alertAt_{};
  std::array<int32_t, MAX_PLAYERS> incomeRate_{100, 100, 100, 100, 100, 100, 100, 100};
  std::array<bool, MAX_PLAYERS> cinematic_{};
  uint8_t difficulty_ = 1;
  std::vector<std::string> names_{std::string()};
  std::vector<Patrol> patrols_;
  // The mission model's run-time state (saved in section MIS2).
  int32_t phase_ = -1;
  int32_t startPhase_ = 0;
  uint32_t phaseTick_ = 0;
  struct WaveRun {
    int32_t wave = 0;
    uint32_t nextTick = 0;
    int32_t left = 1;
  };
  std::vector<WaveRun> waveRuns_;
  struct Route {
    std::vector<Entity> units;
    int32_t path = 0;
    uint32_t next = 0;  // the point they are making for
    bool attack = false;
  };
  std::vector<Route> routes_;
  struct GoalState {
    int32_t objective = -1;
    uint32_t since = 0;  // when it began
    uint32_t held = 0;   // hold: since when the area has been held (0: not held)
    uint8_t state = 0;
    uint8_t pad[3] = {0, 0, 0};
  };
  std::vector<GoalState> goalState_;
  // Set pieces (9.24, saved in section SETP).
  struct Danger {
    Vec2i at;
    uint32_t tick = 0;
  };
  std::vector<Danger> danger_;  // where shooting was lately (civilians run from it); not saved: it only frightens
  struct HiddenCivilian {
    uint8_t zone = 0;
    uint16_t type = 0;
    Vec2i at;
    uint32_t since = 0;
  };
  std::vector<HiddenCivilian> hiddenCivilians_;
  bool civiliansSpawned_ = false;
  bool civiliansAlive_ = false;
  std::map<std::string, int32_t> namePeaks_;  // the most units a name has had (Group lost)
  std::vector<ReinforcementState> reinforcementState_;
  // Cutscenes (9.23, saved in section SEQ).
  std::vector<SequenceRun> sequenceRuns_;
  std::vector<uint32_t> sequenceDone_;  // per sequence: times it has played to its end
  bool introDone_ = false;              // the intro has been started (or there was none)
  uint8_t outroState_ = 0;              // 0 not yet, 1 playing (victory waits), 2 done
  Action pendingVictory_;               // the Victory the outro holds back
  std::unique_ptr<MissionLua> lua_;
  bool scriptDamage_ = false;
  bool burning_ = false;  // a flame weapon's round is landing: cover, garrisons and digging in don't count (9.17)
  int hitWeapon_ = -1;    // the weapon whose round is landing (9.20: named in UnitDied), -1 outside impact()
  std::array<std::map<int, int64_t>, MAX_PLAYERS> worthHit_{};  // supplies' worth of health each weapon took from each side (9.20; statistics only)
  bool scriptCommand_ = false;  // a script is giving the orders: locks and computer control don't apply  // a script is hurting units: invulnerability doesn't count
  SkirmishAi ai_;
  bool recording_ = false;
  std::vector<LoggedCommand> log_;
  std::vector<HashSample> hashLog_;
  friend class SkirmishAi;
  int32_t effectiveDistance(uint32_t d, uint32_t target) const;
  Pathfinder pathfinder_;
  SpatialHash spatial_;
  Vision vision_;
  std::vector<PathRequest> pathQueue_;
  std::array<std::array<uint16_t, 6>, MAX_PLAYERS * 2> groupNumbers_{};  // last number used, per side, kind, echelon
  size_t pathQueueHead_ = 0;
  uint32_t nextRequest_ = 1;
  std::vector<uint32_t> dead_;
  std::vector<std::string> loadNotes_;
  std::vector<int32_t> pushX_, pushY_;
  SimStats stats_;
};

}  // namespace pioneer
