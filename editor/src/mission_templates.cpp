// Pioneer Editor - mission templates for the Mission Maker's new-mission wizard.
#include "mission_templates.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

#include "pioneer/map/map.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/unit_types.hpp"

namespace legion {

using namespace pioneer;

namespace {
const MissionKindInfo kKinds[] = {
    {"Empty mission", "Just the map and the sides: build every piece yourself.",
     "No areas, phases or goals. The sides are set up and a trigger makes you lose when your force is gone."},
    {"Attack", "Take a position from the enemy, then hold it against the counter-attack.",
     "Areas: your start, the objective, the enemy's ground. Phase 1: take the objective from its defenders. Phase 2: "
     "hold it for two minutes against a counter-attack wave. Victory when held; defeat when your force is gone."},
    {"Defend", "Hold a position against waves of attackers for ten minutes.",
     "Your force dug in round the objective; three enemy waves, the last with armour. Victory after ten minutes; defeat "
     "if the enemy takes the position or your force is gone."},
    {"Hold until relieved", "A clock runs down: hold on until the relief force arrives.",
     "A fifteen-minute clock on screen and enemy waves every few minutes. When it runs out the relief force drives in "
     "from your edge of the map and the mission is won."},
    {"Breakthrough", "Break through two enemy lines and get your force out the far side.",
     "Two defended lines across the map, one behind the other. Phase by phase: clear the first line, clear the second, "
     "then get five units to the breakout area at the far edge."},
    {"Escort", "Bring a convoy along the road to its destination through ambushes.",
     "A convoy of lorries called 'Convoy' drives a path across the map with your escort. An ambush waits half way. Two "
     "lorries must reach the destination; if every lorry is lost, so is the mission."},
    {"Beach landing", "Land from the sea, take the beach and the bunkers behind it.",
     "Needs a map with the sea along an edge (the wizard makes a beachhead). Landing craft bring your force ashore. "
     "Phase 1: clear the beach. Phase 2: destroy the bunkers called 'Bunker line'."},
    {"Raid", "Strike a depot behind the lines, then get your men back out.",
     "Enemy depot buildings called 'Depot' deep in their ground, lightly guarded. Phase 1: destroy them. Phase 2: the "
     "alarm goes up and reinforcements come; get three units back to your start area."},
    {"Last stand", "Wave after wave, heavier each time: last twenty minutes.",
     "Your force round a strongpoint. A wave every minute, growing; after ten minutes armour joins them. Survive twenty "
     "minutes to win."},
};

// The ground of a mission runs from your edge (0) to the enemy's (1). On a map
// much taller than wide it runs bottom to top, otherwise west to east.
struct Frame {
  int W = 0, H = 0;
  bool vertical = false;
  ScriptArea rect(const std::string& name, float a0, float a1, float c0, float c1) const {
    ScriptArea r;
    r.name = name;
    const int along = vertical ? H : W, across = vertical ? W : H;
    const int p0 = std::clamp(static_cast<int>(std::lround(a0 * along)), 1, along - 2);
    const int p1 = std::clamp(static_cast<int>(std::lround(a1 * along)), p0, along - 2);
    const int q0 = std::clamp(static_cast<int>(std::lround(c0 * across)), 1, across - 2);
    const int q1 = std::clamp(static_cast<int>(std::lround(c1 * across)), q0, across - 2);
    if (vertical) {
      // Your edge is the bottom: along 0 is the last row.
      r.x0 = q0;
      r.x1 = q1;
      r.y0 = H - 1 - p1;
      r.y1 = H - 1 - p0;
    } else {
      r.x0 = p0;
      r.x1 = p1;
      r.y0 = q0;
      r.y1 = q1;
    }
    return r;
  }
  Vec2i point(float a, float c) const {
    const ScriptArea r = rect("", a, a, c, c);
    return {r.x0, r.y0};
  }
  // Facing towards the enemy (or back towards you).
  Angle facing(bool towardsEnemy) const {
    if (vertical) return static_cast<Angle>(towardsEnemy ? 3072 : 1024);
    return static_cast<Angle>(towardsEnemy ? 0 : 2048);
  }
};

// Unit types by what they are, from one army.
struct Roster {
  int rifle = -1, mg = -1, at = -1, tank = -1, heavy = -1, truck = -1, gun = -1, bunker = -1, depot = -1;
};
Roster rosterOf(const UnitTypeRegistry& types, const std::string& army) {
  Roster r;
  auto pick = [&](const std::function<bool(const UnitTypeDef&)>& want, bool dearest) {
    int best = -1;
    for (int i = 0; i < static_cast<int>(types.size()); ++i) {
      const UnitTypeDef& d = types.get(i);
      if (d.faction != army || d.hidden || !want(d)) continue;
      if (best < 0 || (dearest ? d.cost > types.get(best).cost : d.cost < types.get(best).cost) ||
          (d.cost == types.get(best).cost && d.id < types.get(best).id))
        best = i;
    }
    return best;
  };
  auto unit = [](const UnitTypeDef& d) { return !d.isStructure() && d.cost > 0; };
  r.rifle = pick([&](const UnitTypeDef& d) { return unit(d) && d.nato == "infantry" && d.category == UnitCategory::Infantry; }, false);
  if (r.rifle < 0) r.rifle = pick([&](const UnitTypeDef& d) { return unit(d) && d.category == UnitCategory::Infantry && !d.weapons.empty(); }, false);
  r.mg = pick([&](const UnitTypeDef& d) { return unit(d) && d.nato == "mg"; }, false);
  r.at = pick([&](const UnitTypeDef& d) { return unit(d) && d.nato == "antitank"; }, false);
  // Tanks: the cheapest that isn't light (a medium), and the dearest (heavy).
  std::vector<int> tanks;
  for (int i = 0; i < static_cast<int>(types.size()); ++i) {
    const UnitTypeDef& d = types.get(i);
    if (d.faction == army && !d.hidden && unit(d) && d.nato == "armour") tanks.push_back(i);
  }
  std::sort(tanks.begin(), tanks.end(), [&](int a, int b) {
    return types.get(a).cost != types.get(b).cost ? types.get(a).cost < types.get(b).cost : types.get(a).id < types.get(b).id;
  });
  if (!tanks.empty()) {
    r.tank = tanks[tanks.size() > 1 ? 1 : 0];
    r.heavy = tanks.back();
  }
  r.truck = pick([&](const UnitTypeDef& d) { return unit(d) && d.nato == "supply"; }, false);
  if (r.truck < 0) r.truck = pick([&](const UnitTypeDef& d) { return unit(d) && d.locomotor == Locomotor::Wheeled; }, false);
  r.gun = pick([&](const UnitTypeDef& d) { return d.isStructure() && d.category == UnitCategory::Defense && !d.weapons.empty() && d.garrison == 0 && !d.isMine(); }, false);
  r.bunker = pick([&](const UnitTypeDef& d) { return d.isStructure() && d.category == UnitCategory::Defense && d.garrison > 0 && !d.hiddenWork(); }, false);
  if (r.bunker < 0) r.bunker = r.gun;
  r.depot = pick([&](const UnitTypeDef& d) { return d.isStructure() && (d.role == "warehouse" || d.role == "fuel"); }, false);
  if (r.depot < 0) r.depot = pick([&](const UnitTypeDef& d) { return d.isStructure() && d.category == UnitCategory::Building; }, false);
  // Whatever is missing falls back on the riflemen, so every army can fill every template.
  for (int* t : {&r.mg, &r.at, &r.tank, &r.heavy, &r.truck})
    if (*t < 0) *t = r.rifle;
  if (r.heavy < 0) r.heavy = r.tank;
  return r;
}

class Builder {
 public:
  Builder(const Map& map, const UnitTypeRegistry& types, const MissionSides& sides) : map_(map), types_(types), sides_(sides) {
    f_.W = map.width();
    f_.H = map.height();
    f_.vertical = map.height() > map.width() * 13 / 10;
    me_ = rosterOf(types, sides.player);
    them_ = rosterOf(types, sides.enemy);
    if (!sides.ally.empty()) ally_ = rosterOf(types, sides.ally);
  }
  const Frame& frame() const { return f_; }
  // The area as asked, or moved a little along and across the map to where
  // the most of it is dry ground units can stand on (rivers and lakes wander
  // through generated maps).
  ScriptArea dry(const std::string& name, float a0, float a1, float c0, float c1) const {
    ScriptArea best = f_.rect(name, a0, a1, c0, c1);
    int bestScore = -1;
    for (float da : {0.0f, -0.04f, 0.04f, -0.08f, 0.08f})
      for (float dc : {0.0f, -0.12f, 0.12f, -0.24f, 0.24f}) {
        const float lo = c0 + dc, hi = c1 + dc;
        if (lo < 0.02f || hi > 0.98f) continue;
        const ScriptArea r = f_.rect(name, std::max(0.01f, a0 + da), std::min(0.99f, a1 + da), lo, hi);
        int score = 0;
        for (int y = r.y0; y <= r.y1; ++y)
          for (int x = r.x0; x <= r.x1; ++x) score += map_.passable(x, y, Locomotor::Tracked) && map_.info(x, y).waterDepth <= 0;
        // Moving costs a little, so a dry enough area stays where it was asked for.
        score -= static_cast<int>((std::abs(da) * 40 + std::abs(dc) * 20) * (r.x1 - r.x0 + 1));
        if (score > bestScore) {
          bestScore = score;
          best = r;
        }
      }
    return best;
  }
  const Roster& me() const { return me_; }
  const Roster& them() const { return them_; }
  MissionDraft& draft() { return d_; }
  ScenarioScript& script() { return d_.script; }

  int area(const ScriptArea& a) {
    d_.script.areas.push_back(a);
    return static_cast<int>(d_.script.areas.size()) - 1;
  }
  int phase(const std::string& name, std::vector<Condition> enter = {}) {
    MissionPhase p;
    p.name = name;
    p.enter = std::move(enter);
    d_.script.phases.push_back(std::move(p));
    return static_cast<int>(d_.script.phases.size()) - 1;
  }
  int goal(const std::string& type, const std::string& text, int areaIndex, int value, int phaseIndex, const std::string& unit = "") {
    MissionGoal g;
    g.type = type;
    g.text = text;
    g.player = 0;
    g.area = areaIndex;
    g.value = value;
    g.phase = phaseIndex;
    g.unit = unit;
    d_.script.goals.push_back(std::move(g));
    return static_cast<int>(d_.script.goals.size()) - 1;
  }
  int wave(const std::string& name, int from, int target, std::vector<std::pair<int, std::array<int32_t, 3>>> units, int delay = 0,
           int times = 1, int interval = 0) {
    MissionWave w;
    w.name = name;
    w.player = 1;
    w.area = from;
    w.target = target;
    w.order = MissionWave::AttackTo;
    w.delay = delay;
    w.times = times;
    w.interval = interval;
    for (const auto& [type, counts] : units)
      if (type >= 0) w.units.push_back({type, counts});
    d_.script.waves.push_back(std::move(w));
    return static_cast<int>(d_.script.waves.size()) - 1;
  }
  Trigger& trigger(const std::string& name, int phaseIndex = -1) {
    Trigger t;
    t.name = name;
    t.phase = phaseIndex;
    d_.script.triggers.push_back(std::move(t));
    return d_.script.triggers.back();
  }
  static Condition cond(CondType t, std::initializer_list<std::pair<script::Slot, int32_t>> fields = {}, const std::string& text = "") {
    Condition c = script::makeCondition(t);
    for (const auto& [slot, v] : fields) script::set(c, slot, v);
    c.text = text;
    return c;
  }
  static Action act(ActionType t, std::initializer_list<std::pair<script::Slot, int32_t>> fields = {}, const std::string& text = "") {
    Action a = script::makeAction(t);
    for (const auto& [slot, v] : fields) script::set(a, slot, v);
    a.text = text;
    return a;
  }

  // Units of `type` for `owner` in an area, on ground they can stand on, in a loose grid.
  void place(int type, uint8_t owner, const ScriptArea& in, int count, bool towardsEnemy, const std::string& name = "",
             uint8_t stance = 0) {
    if (type < 0 || count <= 0) return;
    const UnitTypeDef& d = types_.get(type);
    const int step = d.isStructure() ? std::max(d.footW, d.footH) + 2 : d.category == UnitCategory::Infantry ? 2 : 3;
    // Rows across the area, filled from its middle outwards.
    std::vector<Vec2i> spots;
    const int cx = (in.x0 + in.x1) / 2, cy = (in.y0 + in.y1) / 2;
    for (int y = in.y0 + 1; y <= in.y1 - 1; y += step)
      for (int x = in.x0 + 1; x <= in.x1 - 1; x += step) spots.push_back({x, y});
    std::stable_sort(spots.begin(), spots.end(), [&](Vec2i a, Vec2i b) {
      return std::abs(a.x - cx) + std::abs(a.y - cy) < std::abs(b.x - cx) + std::abs(b.y - cy);
    });
    int placed = 0;
    for (Vec2i s : spots) {
      if (placed >= count) break;
      if (!fits(d, s)) continue;
      UnitPlacement u;
      u.type = d.id;
      u.owner = owner;
      if (d.isStructure()) {
        u.x = (s.x * 2 + d.footW) * 128;
        u.y = (s.y * 2 + d.footH) * 128;
      } else {
        u.x = s.x * 256 + 128;
        u.y = s.y * 256 + 128;
      }
      u.facing = f_.facing(towardsEnemy);
      u.name = name;
      u.stance = stance;
      d_.units.push_back(u);
      taken_.push_back({s, d.isStructure() ? std::max(d.footW, d.footH) : 1});
      ++placed;
    }
  }
  void avoid(const std::vector<UnitPlacement>& existing) {
    for (const UnitPlacement& u : existing) {
      const int t = types_.find(u.type);
      const int r = t >= 0 && types_.get(t).isStructure() ? std::max(types_.get(t).footW, types_.get(t).footH) : 1;
      taken_.push_back({{u.x / 256 - r / 2, u.y / 256 - r / 2}, r + 1});
    }
  }
  std::string list(std::initializer_list<std::pair<int, int>> items) const {
    std::string s;
    for (const auto& [type, n] : items) {
      if (type < 0 || n <= 0) continue;
      if (!s.empty()) s += ", ";
      s += types_.get(type).id + (n > 1 ? "*" + std::to_string(n) : "");
    }
    return s;
  }

 private:
  bool fits(const UnitTypeDef& d, Vec2i s) const {
    const int w = d.isStructure() ? d.footW : 1, h = d.isStructure() ? d.footH : 1;
    const Locomotor loco = d.isStructure() ? Locomotor::Wheeled : d.locomotor;
    for (int y = s.y; y < s.y + h; ++y)
      for (int x = s.x; x < s.x + w; ++x) {
        if (!map_.inBounds(x, y) || !map_.passable(x, y, loco == Locomotor::Amphibious ? Locomotor::Tracked : loco)) return false;
        if (map_.info(x, y).waterDepth > 0) return false;
      }
    for (const auto& [at, r] : taken_)
      if (s.x + w > at.x - 1 && s.x < at.x + r + 1 && s.y + h > at.y - 1 && s.y < at.y + r + 1) return false;
    return true;
  }
  const Map& map_;
  const UnitTypeRegistry& types_;
  MissionSides sides_;
  Frame f_;
  Roster me_, them_, ally_;
  MissionDraft d_;
  std::vector<std::pair<Vec2i, int>> taken_;
};

using script::Slot;
}  // namespace

const MissionKindInfo& missionKindInfo(MissionKind k) {
  const int i = std::clamp(static_cast<int>(k), 0, static_cast<int>(MissionKind::Count) - 1);
  return kKinds[i];
}

int missionLayout(MissionKind kind) { return kind == MissionKind::BeachLanding ? static_cast<int>(MapLayout::Beachhead) : -1; }

MissionDraft buildMission(MissionKind kind, const Map& map, const UnitTypeRegistry& types, const MissionSides& sides,
                          const std::vector<UnitPlacement>& keepClear) {
  Builder b(map, types, sides);
  b.avoid(keepClear);
  const Frame& F = b.frame();
  const Roster& me = b.me();
  const Roster& them = b.them();
  MissionDraft& d = b.draft();
  ScenarioScript& s = b.script();

  // The sides: you, the enemy (a computer), an ally (a computer on your team).
  // RGBA8, red in the low byte (the game's side colours).
  auto rgba = [](uint32_t r, uint32_t g, uint32_t bl) { return r | (g << 8) | (bl << 16) | 0xFF000000u; };
  const uint32_t colors[3] = {rgba(196, 58, 44), rgba(52, 96, 196), rgba(66, 160, 72)};
  auto side = [&](const std::string& army, bool human, int team, uint32_t color, int credits) {
    PlayerSetup p;
    p.faction = army;
    p.name = types.factions().get(army) ? types.factions().get(army)->name : army;
    p.active = true;
    p.human = human;
    p.team = static_cast<uint8_t>(team);
    p.color = color;
    p.credits = credits;
    p.difficulty = static_cast<uint8_t>(std::clamp(sides.enemyDifficulty, 0, 2));
    return p;
  };
  d.players.push_back(side(sides.player, true, 0, colors[0], sides.supplies));
  d.players.push_back(side(sides.enemy, false, 1, colors[1], sides.enemyBuilds ? 5000 : 0));
  if (!sides.ally.empty()) d.players.push_back(side(sides.ally, false, 0, colors[2], 0));
  const bool ally = !sides.ally.empty();

  // Start of the mission: the enemy computer keeps to what the mission gives it unless it may build.
  {
    Trigger& t = b.trigger("Start");
    t.conditions.push_back(Builder::cond(CondType::Always));
    if (!sides.enemyBuilds)
      for (const char* what : {"build", "train"})
        t.actions.push_back(Builder::act(ActionType::AiBehaviour, {{Slot::Player, 1}, {Slot::Value, 0}}, what));
    if (ally)
      for (const char* what : {"build", "train"})
        t.actions.push_back(Builder::act(ActionType::AiBehaviour, {{Slot::Player, 2}, {Slot::Value, 0}}, what));
  }
  auto defeatWhenGone = [&](int afterTrigger = -1) {
    Trigger& t = b.trigger("Defeat when our force is gone");
    t.conditions.push_back(Builder::cond(CondType::UnitCount, {{Slot::Player, 0}, {Slot::Value, 0}}));
    if (afterTrigger >= 0) t.conditions.push_back(Builder::cond(CondType::TriggerFired, {{Slot::Trigger, afterTrigger}, {Slot::Value, 30}}));
    t.actions.push_back(Builder::act(ActionType::Defeat, {{Slot::Player, 0}}));
  };
  auto radio = [&](Trigger& t, const std::string& words) {
    t.actions.push_back(Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, words));
  };
  auto victoryOn = [&](int goalIndex, const std::string& words) {
    s.goals[static_cast<size_t>(goalIndex)].onDone.push_back(Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, words));
    s.goals[static_cast<size_t>(goalIndex)].onDone.push_back(Builder::act(ActionType::Victory, {{Slot::Player, 0}}));
  };

  const ScriptArea start = b.dry("Our start", 0.03f, 0.17f, 0.30f, 0.70f);
  const ScriptArea enemyGround = b.dry("Enemy ground", 0.84f, 0.97f, 0.25f, 0.75f);
  const ScriptArea objective = b.dry("Objective", 0.46f, 0.58f, 0.40f, 0.60f);

  switch (kind) {
    case MissionKind::Empty: {
      const int a = b.area(start);
      (void)a;
      b.place(me.rifle, 0, start, 8, true);
      b.place(me.mg, 0, start, 2, true);
      defeatWhenGone();
      d.title = "New mission";
      d.description = "A mission of your own.";
      break;
    }
    case MissionKind::Attack: {
      const int aStart = b.area(start), aObj = b.area(objective), aEnemy = b.area(enemyGround);
      const int p1 = b.phase("Take the objective");
      const int g1 = b.goal("clear", "Take " + objective.name, aObj, 0, p1);
      const int p2 = b.phase("Hold it", {Builder::cond(CondType::GoalDone, {{Slot::Value, g1}})});
      const int g2 = b.goal("hold", "Hold the objective for two minutes", aObj, 120, p2);
      const int w = b.wave("Counter-attack", aEnemy, aObj, {{them.rifle, {6, 8, 10}}, {them.mg, {1, 2, 2}}, {them.tank, {0, 1, 2}}}, 20);
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: Good work. Dig in, the enemy will want it back."));
      victoryOn(g2, "Command: The position is ours. Well done.");
      Trigger& brief = b.trigger("Briefing", p1);
      brief.conditions.push_back(Builder::cond(CondType::Always));
      radio(brief, "Command: Take the objective and clear it of the enemy.");
      brief.actions.push_back(Builder::act(ActionType::MarkArea, {{Slot::Player, 0}, {Slot::Area, aObj}, {Slot::Value, 0}}, "Objective"));
      b.place(me.rifle, 0, start, 12, true);
      b.place(me.mg, 0, start, 2, true);
      b.place(me.at, 0, start, 2, true);
      b.place(me.tank, 0, start, 3, true);
      b.place(them.rifle, 1, objective, 8, false, "", 1);
      b.place(them.mg, 1, objective, 2, false, "", 1);
      b.place(them.at, 1, objective, 1, false, "", 1);
      b.place(them.rifle, 1, enemyGround, 4, false);
      (void)aStart;
      defeatWhenGone();
      d.title = "The Attack";
      d.description = "Take the position, then hold it.";
      break;
    }
    case MissionKind::Defend: {
      const ScriptArea line = b.dry("Our line", 0.30f, 0.44f, 0.30f, 0.70f);
      const int aLine = b.area(line), aEnemy = b.area(enemyGround);
      b.area(start);
      const int p1 = b.phase("Hold the line");
      const int g1 = b.goal("survive", "Hold for ten minutes", -1, 600, p1);
      const int w1 = b.wave("First wave", aEnemy, aLine, {{them.rifle, {6, 8, 10}}, {them.mg, {1, 1, 2}}}, 60);
      const int w2 = b.wave("Second wave", aEnemy, aLine, {{them.rifle, {8, 10, 12}}, {them.mg, {1, 2, 2}}, {them.at, {0, 1, 1}}}, 240);
      const int w3 = b.wave("Armoured wave", aEnemy, aLine, {{them.rifle, {8, 10, 14}}, {them.tank, {1, 2, 3}}}, 420);
      for (int w : {w1, w2, w3}) s.phases[static_cast<size_t>(p1)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: Hold the line. Nobody falls back."));
      victoryOn(g1, "Command: They've had enough. The line held.");
      Trigger& lost = b.trigger("The line is lost");
      lost.conditions.push_back(Builder::cond(CondType::NoUnitsInArea, {{Slot::Player, 0}, {Slot::Area, aLine}}));
      lost.conditions.push_back(Builder::cond(CondType::UnitsInArea, {{Slot::Player, 1}, {Slot::Area, aLine}, {Slot::Value, 3}}));
      lost.actions.push_back(Builder::act(ActionType::Defeat, {{Slot::Player, 0}}));
      b.place(me.rifle, 0, line, 12, true, "", 1);
      b.place(me.mg, 0, line, 3, true, "", 1);
      b.place(me.at, 0, line, 2, true, "", 1);
      b.place(me.bunker, 0, line, 2, true);
      b.place(me.tank, 0, start, 2, true);
      defeatWhenGone();
      d.title = "The Line";
      d.description = "Hold the line for ten minutes.";
      break;
    }
    case MissionKind::HoldUntilRelieved: {
      const ScriptArea pocket = b.dry("The pocket", 0.40f, 0.60f, 0.35f, 0.65f);
      const ScriptArea edge = F.rect("Relief road", 0.01f, 0.06f, 0.40f, 0.60f);
      const int aPocket = b.area(pocket), aEnemy = b.area(enemyGround), aEdge = b.area(edge);
      const int p1 = b.phase("Hold out");
      const int g1 = b.goal("survive", "Hold out until the relief arrives", -1, 900, p1);
      const int w = b.wave("Attacks", aEnemy, aPocket, {{them.rifle, {5, 7, 9}}, {them.mg, {1, 1, 2}}, {them.tank, {0, 0, 1}}}, 90, 5, 160);
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(
          Builder::act(ActionType::Countdown, {{Slot::Player, 0}, {Slot::Value, 900}}, "Relief arrives"));
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: The relief column is fifteen minutes out. Hold on."));
      // The relief drives in when the clock runs out.
      Trigger& relief = b.trigger("The relief arrives");
      relief.conditions.push_back(Builder::cond(CondType::CountdownDone, {}, "Relief arrives"));
      relief.actions.push_back(Builder::act(ActionType::SpawnUnits, {{Slot::Player, 0}, {Slot::Area, aEdge}, {Slot::UnitType, me.tank}, {Slot::Value, 4}}));
      relief.actions.push_back(Builder::act(ActionType::SpawnUnits, {{Slot::Player, 0}, {Slot::Area, aEdge}, {Slot::UnitType, me.rifle}, {Slot::Value, 8}}));
      radio(relief, "Relief column: We're through! Hold your fire, friendly armour coming in.");
      victoryOn(g1, "Command: You held. Well done.");
      Trigger& lost = b.trigger("The pocket falls");
      lost.conditions.push_back(Builder::cond(CondType::NoUnitsInArea, {{Slot::Player, 0}, {Slot::Area, aPocket}}));
      lost.conditions.push_back(Builder::cond(CondType::UnitsInArea, {{Slot::Player, 1}, {Slot::Area, aPocket}, {Slot::Value, 3}}));
      lost.actions.push_back(Builder::act(ActionType::Defeat, {{Slot::Player, 0}}));
      b.place(me.rifle, 0, pocket, 14, true, "", 1);
      b.place(me.mg, 0, pocket, 3, true, "", 1);
      b.place(me.at, 0, pocket, 2, true, "", 1);
      b.place(me.bunker, 0, pocket, 2, true);
      defeatWhenGone();
      d.title = "Hold Until Relieved";
      d.description = "Surrounded. Hold on until the relief column breaks through.";
      break;
    }
    case MissionKind::Breakthrough: {
      const ScriptArea first = b.dry("First line", 0.32f, 0.40f, 0.15f, 0.85f);
      const ScriptArea second = b.dry("Second line", 0.62f, 0.70f, 0.15f, 0.85f);
      const ScriptArea out = b.dry("Breakout", 0.92f, 0.98f, 0.20f, 0.80f);
      b.area(start);
      const int aFirst = b.area(first), aSecond = b.area(second), aOut = b.area(out);
      const int p1 = b.phase("The first line");
      const int g1 = b.goal("clear", "Break the first line", aFirst, 0, p1);
      const int p2 = b.phase("The second line", {Builder::cond(CondType::GoalDone, {{Slot::Value, g1}})});
      const int g2 = b.goal("clear", "Break the second line", aSecond, 0, p2);
      const int p3 = b.phase("Break out", {Builder::cond(CondType::GoalDone, {{Slot::Value, g2}})});
      const int g3 = b.goal("reach", "Get five units to the breakout area", aOut, 5, p3);
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: The first line is broken. Push on to the second."));
      s.phases[static_cast<size_t>(p3)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: We're through! Get everything you can out the far side."));
      s.phases[static_cast<size_t>(p3)].onEnter.push_back(
          Builder::act(ActionType::MarkArea, {{Slot::Player, 0}, {Slot::Area, aOut}, {Slot::Value, 0}}, "Breakout"));
      victoryOn(g3, "Command: The breakthrough is made.");
      b.place(me.rifle, 0, start, 16, true);
      b.place(me.mg, 0, start, 2, true);
      b.place(me.tank, 0, start, 4, true);
      b.place(me.at, 0, start, 2, true);
      b.place(them.rifle, 1, first, 8, false, "", 1);
      b.place(them.mg, 1, first, 2, false, "", 1);
      b.place(them.bunker, 1, first, 2, false);
      b.place(them.rifle, 1, second, 8, false, "", 1);
      b.place(them.at, 1, second, 2, false, "", 1);
      b.place(them.tank, 1, second, 1, false, "", 1);
      b.place(them.bunker, 1, second, 2, false);
      defeatWhenGone();
      d.title = "Breakthrough";
      d.description = "Two lines stand between you and open country.";
      break;
    }
    case MissionKind::Escort: {
      const ScriptArea dest = b.dry("Destination", 0.88f, 0.97f, 0.40f, 0.60f);
      const ScriptArea ambush = F.rect("Ambush", 0.45f, 0.58f, 0.30f, 0.70f);
      const ScriptArea ambushers = b.dry("Ambushers", 0.50f, 0.60f, 0.08f, 0.22f);
      const int aStart = b.area(start), aDest = b.area(dest), aAmbush = b.area(ambush), aAmbushers = b.area(ambushers);
      (void)aStart;
      MissionPath road;
      road.name = "Convoy road";
      for (float t : {0.12f, 0.30f, 0.50f, 0.70f, 0.92f}) road.points.push_back(F.point(t, 0.5f + 0.06f * std::sin(t * 9.0f)));
      s.paths.push_back(road);
      const int p1 = b.phase("Escort the convoy");
      const int g1 = b.goal("escort", "Get two lorries to the destination", aDest, 2, p1, "Convoy");
      b.goal("protect", "Keep the convoy alive", -1, 0, p1, "Convoy");
      Trigger& go = b.trigger("The convoy sets off", p1);
      go.conditions.push_back(Builder::cond(CondType::Timer, {{Slot::Value, 10}}));
      Action follow = Builder::act(ActionType::FollowPath, {{Slot::Value, 0}}, "Convoy");
      go.actions.push_back(follow);
      radio(go, "Convoy: Moving out. Keep the road clear for us.");
      Trigger& hit = b.trigger("Ambush!", p1);
      hit.conditions.push_back(Builder::cond(CondType::NamedInArea, {{Slot::Area, aAmbush}, {Slot::Value, 1}}, "Convoy"));
      const int w = b.wave("Ambush party", aAmbushers, aAmbush, {{them.rifle, {5, 7, 9}}, {them.mg, {1, 1, 2}}, {them.at, {0, 1, 1}}});
      hit.actions.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      radio(hit, "Convoy: Contact left! They're in the trees!");
      Trigger& lost = b.trigger("The convoy is lost");
      lost.conditions.push_back(Builder::cond(CondType::NamedDead, {}, "Convoy"));
      lost.conditions.push_back(Builder::cond(CondType::TriggerFired, {{Slot::Trigger, 1}, {Slot::Value, 0}}));
      lost.actions.push_back(Builder::act(ActionType::Defeat, {{Slot::Player, 0}}));
      victoryOn(g1, "Convoy: We made it. Thanks for the company.");
      b.place(me.truck, 0, start, 4, true, "Convoy");
      b.place(me.rifle, 0, start, 8, true);
      b.place(me.tank, 0, start, 2, true);
      b.place(me.mg, 0, start, 1, true);
      b.place(them.rifle, 1, enemyGround, 4, false);
      defeatWhenGone();
      d.title = "The Convoy";
      d.description = "Get the convoy through.";
      break;
    }
    case MissionKind::BeachLanding: {
      // The sea is along your edge: land on the beach just inland of it.
      const ScriptArea beach = b.dry("Beach", 0.10f, 0.24f, 0.30f, 0.70f);
      const ScriptArea bunkers = b.dry("Bunker line", 0.30f, 0.42f, 0.25f, 0.75f);
      const int aBeach = b.area(beach), aBunkers = b.area(bunkers), aEnemy = b.area(enemyGround);
      const int p1 = b.phase("Land and take the beach");
      Trigger& land = b.trigger("The landing", p1);
      land.conditions.push_back(Builder::cond(CondType::Always));
      land.actions.push_back(Builder::act(ActionType::Landing, {{Slot::Player, 0}, {Slot::Area, aBeach}},
                                          b.list({{me.rifle, 10}, {me.mg, 2}, {me.at, 2}})));
      land.actions.push_back(Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Beachmaster: Ramps down in thirty seconds. Get off the beach!"));
      Trigger& second = b.trigger("Second landing", p1);
      second.conditions.push_back(Builder::cond(CondType::Timer, {{Slot::Value, 90}}));
      second.actions.push_back(Builder::act(ActionType::Landing, {{Slot::Player, 0}, {Slot::Area, aBeach}}, b.list({{me.tank, 3}, {me.rifle, 6}})));
      const int g1 = b.goal("clear", "Clear the beach", aBeach, 0, p1);
      const int p2 = b.phase("The bunkers", {Builder::cond(CondType::GoalDone, {{Slot::Value, g1}})});
      const int g2 = b.goal("destroy", "Destroy the bunker line", aBunkers, 0, p2, "Bunker line");
      const int w = b.wave("Counter-attack", aEnemy, aBeach, {{them.rifle, {6, 8, 10}}, {them.tank, {0, 1, 2}}}, 120);
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: Beach secured. Knock out those bunkers before they bring up reserves."));
      victoryOn(g2, "Command: The beachhead holds. Well done.");
      b.place(them.rifle, 1, beach, 4, false, "", 1);
      b.place(them.mg, 1, beach, 1, false, "", 1);
      b.place(them.bunker, 1, bunkers, 3, false, "Bunker line");
      b.place(them.rifle, 1, bunkers, 6, false, "", 1);
      b.place(them.mg, 1, bunkers, 2, false, "", 1);
      defeatWhenGone(1);
      d.title = "The Landing";
      d.description = "Over the beach and through the bunker line.";
      break;
    }
    case MissionKind::Raid: {
      const ScriptArea depot = b.dry("Depot", 0.76f, 0.88f, 0.55f, 0.80f);
      const int aStart = b.area(start), aDepot = b.area(depot), aEnemy = b.area(enemyGround);
      const int p1 = b.phase("The raid");
      const int g1 = b.goal("destroy", "Destroy the depot", aDepot, 0, p1, "Depot");
      const int p2 = b.phase("Get out", {Builder::cond(CondType::GoalDone, {{Slot::Value, g1}})});
      const int g2 = b.goal("reach", "Get three units back to the start", aStart, 3, p2);
      const int w = b.wave("Alarm", aEnemy, aDepot, {{them.rifle, {6, 8, 10}}, {them.tank, {1, 1, 2}}}, 15);
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w}}));
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Command: The depot's burning and the whole sector is awake. Get out of there!"));
      victoryOn(g2, "Command: Raiders home. Good show.");
      b.place(me.rifle, 0, start, 10, true);
      b.place(me.mg, 0, start, 1, true);
      b.place(me.at, 0, start, 2, true);
      b.place(them.depot, 1, depot, 2, false, "Depot");
      b.place(them.rifle, 1, depot, 5, false, "", 1);
      b.place(them.mg, 1, depot, 1, false, "", 1);
      defeatWhenGone();
      d.title = "The Raid";
      d.description = "In, burn the depot, and out again.";
      break;
    }
    case MissionKind::LastStand:
    default: {
      const ScriptArea strong = b.dry("Strongpoint", 0.30f, 0.46f, 0.32f, 0.68f);
      const int aStrong = b.area(strong), aEnemy = b.area(enemyGround);
      const int p1 = b.phase("The stand");
      const int g1 = b.goal("survive", "Last twenty minutes", -1, 1200, p1);
      const int w1 = b.wave("Infantry waves", aEnemy, aStrong, {{them.rifle, {4, 6, 8}}, {them.mg, {0, 1, 1}}}, 45, 20, 60);
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w1}}));
      s.phases[static_cast<size_t>(p1)].onEnter.push_back(
          Builder::act(ActionType::Countdown, {{Slot::Player, 0}, {Slot::Value, 1200}}, "Until dawn"));
      const int p2 = b.phase("The armour comes", {Builder::cond(CondType::PhaseElapsed, {{Slot::Value, 600}})});
      const int w2 = b.wave("Armour", aEnemy, aStrong, {{them.tank, {1, 2, 2}}, {them.rifle, {4, 5, 6}}}, 0, 6, 100);
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(Builder::act(ActionType::SendWave, {{Slot::Value, w2}}));
      s.phases[static_cast<size_t>(p2)].onEnter.push_back(
          Builder::act(ActionType::Transmission, {{Slot::Player, 0}}, "Lookout: Tanks! Tanks on the road!"));
      s.goals[static_cast<size_t>(g1)].phase = -1;  // the clock runs through both phases
      victoryOn(g1, "Command: Dawn. You're still there. Incredible.");
      b.place(me.rifle, 0, strong, 14, true, "", 1);
      b.place(me.mg, 0, strong, 3, true, "", 1);
      b.place(me.at, 0, strong, 3, true, "", 1);
      b.place(me.bunker, 0, strong, 2, true);
      b.place(me.tank, 0, strong, 1, true);
      defeatWhenGone();
      d.title = "The Last Stand";
      d.description = "Last until dawn.";
      break;
    }
  }
  // Difficulty done once: the waves' counts for easy, normal and hard are the
  // difference; the enemy computer doesn't also play a step harder on hard.
  s.computerFollowsDifficulty = false;
  // Allies stand with you at the start.
  if (ally) {
    const Roster al = rosterOf(types, sides.ally);
    const ScriptArea flank = b.dry("Allies", 0.04f, 0.16f, 0.05f, 0.28f);
    b.place(al.rifle, 2, flank, 8, true);
    b.place(al.mg, 2, flank, 1, true);
  }
  return d;
}

}  // namespace legion
