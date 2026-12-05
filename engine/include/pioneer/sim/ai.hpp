#pragma once
// Pioneer Engine - the computer player.
//
// A skirmish opponent that plays by the same rules as a human: it only issues
// ordinary commands (produce, place, move, attack, bind...), pays for
// everything, and runs inside the simulation tick, so games against it replay
// exactly.
//
// Each side fights to its own doctrine. The Germans build fewer, better
// units, bind them into combined-arms battle groups, fortify in depth and
// attack when they are ready; the Soviets mass infantry and medium tanks,
// feed reinforcements into an attack as it goes and lean on rocket
// artillery.
//
// With several enemies (a free-for-all) it picks the nearest as its main
// enemy and sends the main force against that one, while its raiding parties
// take the others in turn, so nobody is left in peace. Whatever it fields it
// binds into units - battle groups, platoons, squads - for the firepower
// that brings, and binds again as reinforcements come up.
//
// How it fights (9.20): a theatre commander. It reads the map once for the
// ways from its base to the main enemy's - each a separate route through the
// country (a different crossing, pass or lane) - and treats each as a front.
// Every front has a role, set by the commander's personality and revised as
// the battle goes: the main effort, a holding front where the two sides grind
// at each other with artillery, a raid or feint, or nothing. Its forces are
// task groups of one kind each - infantry lines (the backbone: they advance
// in bounds, take ground and hold it), armour groups (spearheads, flankers
// and counter-attack reserves that move at their own speed), batteries
// (preparation fire before an assault, counter-battery, fire on what the
// front can see) and raiding parties - never bound together across kinds.
// A front that breaks through pushes on to the enemy's base or swings into
// the flank of a neighbour that is stuck; a front that is losing pulls back
// to its last line and gets reinforcements. Call-ins go where the commander
// wants them (before an assault, on a stuck front, on enemy guns); a raid
// that nobody spots can reach the base, one that is spotted gets an answer.
// Personalities (Blitz, Broad front, Raider, Defence in depth, Artillery,
// Infantry, Air power, Combined arms) each keep to their own way of war:
// which fronts get what, what it builds, how patient it is.
//
// Around that:
//   - a scout watches the fronts in turn;
//   - a home guard mans the base's trenches and bunkers;
//   - damaged vehicles go home for repairs on their own.
// It keeps expanding: post offices, warehouses and a fuel depot behind its
// headquarters, parties sent out to take logistics points (with an MG nest
// beside each office), lost supply trucks replaced, a second construction
// yard later on, trench lines, wire and tank traps across the approach to
// its base. Difficulty changes how fast it thinks, how big its attacks are,
// how much it builds and how well it coordinates (easy attacks piecemeal,
// hard times its assaults and its guns).

#include <cstdint>
#include <string>
#include <vector>

#include "pioneer/ecs/registry.hpp"
#include "pioneer/math/vec.hpp"

namespace pioneer {

class Simulation;
class ByteWriter;
class ByteReader;

enum class AiDifficulty : uint8_t { Easy = 0, Normal, Hard, Count };
// The commander's way of war (9.20). kAiRandomPersonality: chosen when the
// game starts, weighted by the army's doctrine ("personalities" in factions.json).
enum class AiPersonality : uint8_t { Combined = 0, Blitz, BroadFront, Raider, Defence, Artillery, Infantry, AirPower, Count };
constexpr uint8_t kAiRandomPersonality = 0xFF;
const char* aiPersonalityId(AiPersonality p);    // "combined", "blitz" ... (factions.json, saves, the console)
const char* aiPersonalityName(AiPersonality p);  // "Combined arms", "Blitz" ... (menus)
bool parseAiPersonality(const std::string& id, AiPersonality& out);

// A front: one way from the base to the enemy, and what is being done on it.
enum class FrontRole : uint8_t { None = 0, Main, Hold, Raid };
struct AiFront {
  std::vector<Vec2i> route;   // from in front of the base to the enemy's, about every 3 tiles (leptons)
  FrontRole role = FrontRole::None;
  int8_t side = 0;            // -1 left, 0 centre, +1 right, as seen from home
  uint8_t amphibious = 0;     // the way crosses water only an amphibian can: men go by boat
  uint8_t status = 0;         // 0 quiet, 1 in contact, 2 stuck, 3 broken through, 4 losing
  uint16_t line = 0;          // how far along the route our line has got (index)
  uint16_t enemyLine = 0xFFFF;  // where the enemy was last seen on it (index; 0xFFFF: not seen)
  uint16_t choke = 0xFFFF;    // the first narrow place ahead (a crossing, a pass)
  uint32_t assaultTick = 0;   // the next assault goes in at this tick (after the guns have had their say)
  uint32_t seenTick = 0;      // when the enemy was last seen on it
  uint32_t advanceTick = 0;   // when our line last moved forward on it
  int32_t enemy = 0;          // enemy strength seen on it lately (a man 1, a vehicle 4, a gun 3)
  int32_t friends = 0;        // ours on it
  int32_t enemyLost = 0;      // enemy strength destroyed on it (for "the attack has been broken")
  uint8_t swingTo = 0xFF;     // a breakthrough here turns into the flank of this front
};
// A task group: units of one kind with one job on one front.
enum class TaskKind : uint8_t { Line = 0, Armour, Battery, Raid, Reserve };
struct AiTaskGroup {
  TaskKind kind = TaskKind::Line;
  uint8_t front = 0;
  uint8_t state = 0;          // 0 forming up, 1 moving, 2 engaged, 3 holding, 4 falling back, 5 embarked
  uint32_t stateTick = 0;
  int32_t launch = 0;         // its strength when it set off
  Vec2i target{-1, -1};       // where it was last sent
  Entity targetUnit;
  std::vector<Entity> units;
};
// What a script may forbid the computer (AiBehaviour; bit numbers).
enum AiBehaviour : int { kAiBuild = 0, kAiTrain, kAiAttack, kAiRaid, kAiCapture, kAiFortify, kAiScout, kAiRepair };

struct AiPlayer {
  bool enabled = false;
  AiDifficulty difficulty = AiDifficulty::Normal;
  uint32_t nextThink = 0;
  Vec2i base{-1, -1};        // centre of its base (its first yard)
  Vec2i staging{-1, -1};     // where new troops gather
  Vec2i toward{0, 0};        // unit vector-ish (x 256) from base toward the enemy
  uint32_t waves = 0;        // attacks launched so far
  uint32_t lastWaveTick = 0;
  std::vector<Entity> wave;  // the main force, once it has set off
  Vec2i waveTarget{-1, -1};
  Entity waveTargetUnit;
  // Added with save version 3.
  uint8_t phase = 0;            // main force: 0 gathering, 1 attacking, 2 regrouping
  uint32_t phaseTick = 0;
  int32_t launchStrength = 0;   // strength when the attack set off
  Vec2i flank{-1, -1};          // waypoint of a flanking approach (x < 0: none)
  Vec2i forward{-1, -1};        // where the main force regroups
  std::vector<Entity> raiders;
  Vec2i raidTarget{-1, -1};
  uint32_t raidReady = 0;       // next raid not before this tick
  std::vector<Entity> guard;    // home guard
  uint32_t lastFortify = 0;
  Vec2i expandTo{-1, -1};       // where a construction truck is heading
  // Added with save version 6 (the 9.6 economy).
  std::vector<Entity> capture;  // the party sent to take a logistics point
  Vec2i captureTarget{-1, -1};  // that point (leptons)
  uint32_t captureReady = 0;    // next party not before this tick
  // Added with save version 7 (9.7: the main enemy, raids on the others, scouts).
  uint8_t mainEnemy = 0xFF;     // the side its main force goes for: the nearest one still standing (0xFF: none)
  uint8_t raidEnemy = 0xFF;     // the side its raiders are after this time
  uint32_t raids = 0;           // raiding parties sent out so far: they take the other enemies in turn
  Entity scout;                 // the scout posted out in front to watch
  uint8_t scoutPost = 0;        // which of its watch points it is on
  uint32_t scoutTick = 0;       // when it was sent there
  // Mission scripts' orders (9.9; saved with the mission state, SIM8).
  uint8_t order = 0;            // 0 its own choice, 1 attack `orderAt`, 2 defend `orderAt`
  Vec2i orderAt{-1, -1};        // leptons
  uint8_t disabled = 0;         // AiBehaviour bits it may not do (kAiBehaviourIds)
  int16_t waveScale = 0;        // percent of its usual attack size (0: usual)
  uint8_t orderFresh = 0;       // an attack order not yet acted on: go with what it has
  // The theatre commander (9.20; saved in its own section, AIC).
  AiPersonality personality = AiPersonality::Combined;
  uint8_t personalityWanted = kAiRandomPersonality;  // as asked for (random until the first think)
  std::vector<AiFront> fronts;
  std::vector<AiTaskGroup> groups;
  uint32_t planTick = 0;        // when the fronts' roles were last set
  uint32_t routesTick = 0;      // when the routes were last worked out (0: never)
  uint8_t routesFor = 0xFF;     // ...and for which enemy
  Vec2i routesTo{-1, -1};       // ...and to where
  uint32_t offensives = 0;      // assaults launched (all fronts)
  uint8_t posture = 0;          // Defence in depth: 0 holding, 1 counter-offensive
  // Not saved: worked out afresh every time it thinks.
  Vec2i enemyAt{-1, -1};        // where the main enemy stands (the middle of its buildings)
  bool hasBase = false;         // it has a construction yard (a scripted force without one keeps no home guard)
};

class SkirmishAi {
 public:
  void setPlayer(uint8_t player, bool enabled, AiDifficulty difficulty, uint8_t personality = kAiRandomPersonality);
  const AiPlayer& player(uint8_t p) const { return players_[p]; }
  bool any() const;
  // Called by the simulation at the start of each tick.
  void update(Simulation& sim);
  // Called at the end of each tick: enemy losses on each front (9.20).
  void noteLosses(const Simulation& sim);

  void save(ByteWriter& w) const;
  bool load(ByteReader& r, int version);
  // The commanders' fronts and task groups (section AIC, 9.20).
  void saveCommand(ByteWriter& w) const;
  bool loadCommand(ByteReader& r);
  // Mission orders (scripts).
  void setOrder(uint8_t player, uint8_t order, Vec2i at);
  void setBehaviour(uint8_t player, int bit, bool allowed);
  void setWaveScale(uint8_t player, int16_t percent);
  bool allowed(uint8_t player, int bit) const { return !(players_[player].disabled & (1u << bit)); }
  void saveOrders(ByteWriter& w) const;
  bool loadOrders(ByteReader& r);
  void clearOrders();

 private:
  void think(Simulation& sim, uint8_t p);
  bool manageEconomy(Simulation& sim, uint8_t p);  // true: expansion has first call on supplies
  void manageArmy(Simulation& sim, uint8_t p, bool saving);
  void fortify(Simulation& sim, uint8_t p);
  void useSupport(Simulation& sim, uint8_t p);  // call-ins (9.14)
  void useAbilities(Simulation& sim, uint8_t p);  // unit abilities (9.15)
  void useTunnels(Simulation& sim, uint8_t p);    // men through the spider holes' tunnels (9.20)
  // The theatre commander (9.20, ai_commander.cpp).
  void choosePersonality(Simulation& sim, uint8_t p, const std::string& faction);
  void planRoutes(Simulation& sim, uint8_t p);
  void command(Simulation& sim, uint8_t p, std::vector<Entity>& home, Vec2i threat, int threatSize);
  bool placeStructure(Simulation& sim, uint8_t p, int type, bool defensive);
  bool placeNear(Simulation& sim, uint8_t p, int type, Vec2i want, int radius);

  AiPlayer players_[8];
};

}  // namespace pioneer
