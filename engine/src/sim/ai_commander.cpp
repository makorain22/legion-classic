// Pioneer Engine - the computer player's theatre commander (9.20). See ai.hpp.
//
// The map is read once for the ways to the enemy (fronts); every front gets a
// role from the personality; the army is dealt out as task groups of one kind
// each (infantry lines, armour, batteries, raiders, a reserve) that are given
// their own orders. Everything runs inside the simulation tick from its state
// alone, so games against it replay exactly and saves continue exactly.
#include <algorithm>
#include <cstring>
#include <queue>
#include <string>

#include "pioneer/core/bytes.hpp"
#include "pioneer/core/rng.hpp"
#include "pioneer/sim/ai.hpp"
#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
constexpr int32_t T = LEPTONS_PER_TILE;
constexpr uint16_t kNone = 0xFFFF;
int32_t dist(Vec2i a, Vec2i b) { return static_cast<int32_t>(distance(a.x - b.x, a.y - b.y)); }
Vec2i tileCentre(int tx, int ty) { return {tx * T + T / 2, ty * T + T / 2}; }

// What a unit is to the commander.
enum class Kind : uint8_t { Infantry, Armour, Fast, Gun, Support, Transport, Other };
// Raiders: scout cars, half-tracks and scout vehicles of an army's own design.
// (Light tanks fight with the armour: an army whose tanks are mostly light -
// the Japanese - threw them away on raids.)
bool fastModel(const UnitTypeDef& d) {
  return d.model == "scoutcar" || d.model == "halftrack" || (d.scout && !d.infantry());
}
Kind kindOf(const UnitTypeDef& d, const WeaponRegistry& weapons) {
  if (d.isStructure()) return Kind::Other;
  if (d.transport() && d.locomotor == Locomotor::Amphibious) return Kind::Transport;
  bool indirect = false;
  for (int w : d.weapons) indirect = indirect || weapons.get(w).indirect();
  if (indirect && !d.infantry()) return Kind::Gun;
  if (d.infantry()) return indirect ? Kind::Gun : Kind::Infantry;
  if (d.weapons.empty()) return Kind::Other;
  if (fastModel(d)) return Kind::Fast;
  // Towed guns and other slow soft machines go with the infantry.
  if (d.armor <= ArmorClass::Soft || (d.nato == "antitank" && d.armor <= ArmorClass::Light)) return Kind::Support;
  return Kind::Armour;
}
int32_t weightOf(Kind k) {
  switch (k) {
    case Kind::Infantry: return 1;
    case Kind::Armour: return 4;
    case Kind::Fast: return 3;
    case Kind::Gun: return 3;
    case Kind::Support: return 2;
    default: return 1;
  }
}

// How each personality makes war.
struct Traits {
  bool singleMain;      // one main effort (else every front pushes)
  int raidFronts;       // flank fronts given to raids (with enough fronts)
  int lineMain, lineHold, lineRaid;        // infantry dealt out by role (relative)
  int armourMain, armourHold, armourReserve;
  int gunsMain, gunsHold;
  int patience;         // seconds of preparation (guns, strikes) before an assault goes in
  int holdLine;         // percent of a route a holding front holds at
  int lead;             // waypoints armour may run ahead of its infantry
  int ambush;           // infantry lie in wait (hold fire) on quiet fronts
  int waveScale;        // percent of the usual strength before it goes over to the offensive
  // What it builds (percent of the usual weight).
  int prodInfantry, prodArmour, prodFast, prodGuns, prodSupport, infantryShare, callIns, fortify, raidSize;
};
const Traits kTraits[static_cast<int>(AiPersonality::Count)] = {
    // single raid  line(M H R)  armour(M H Res) guns(M H) pat hold lead amb wave  inf arm fast guns sup  share call fort raid
    {true, 1, 3, 2, 0, 4, 1, 1, 2, 1, 10, 45, 8, 0, 100, 100, 100, 100, 100, 100, 0, 0, 0, 0},     // combined arms
    {true, 1, 2, 1, 0, 7, 1, 1, 1, 1, 4, 35, 10, 0, 100, 80, 190, 150, 90, 90, -15, 0, -1, 1},     // blitz
    {false, 0, 3, 2, 0, 2, 1, 1, 2, 2, 12, 50, 6, 0, 115, 110, 90, 100, 150, 100, 5, 0, 0, 0},    // broad front
    {true, 2, 2, 1, 2, 3, 1, 0, 1, 1, 3, 40, 10, 1, 90, 100, 110, 165, 60, 90, -5, 0, -1, 1},      // raider
    {true, 0, 2, 3, 0, 2, 1, 4, 1, 2, 14, 38, 6, 1, 130, 105, 100, 80, 120, 120, 5, 0, 1, -1},     // defence in depth
    {false, 0, 3, 2, 0, 2, 1, 1, 3, 2, 18, 45, 4, 0, 120, 100, 80, 60, 250, 100, -5, 0, 0, 0},     // artillery
    {false, 1, 3, 2, 1, 1, 1, 1, 1, 1, 6, 50, 6, 1, 100, 150, 55, 70, 90, 110, 25, 0, 0, 0},       // infantry
    {true, 1, 3, 2, 0, 4, 1, 1, 2, 1, 12, 45, 8, 0, 105, 100, 100, 100, 100, 100, 0, 2, 0, 0},     // air power
};
const Traits& traitsOf(AiPersonality p) { return kTraits[std::min<int>(static_cast<int>(p), static_cast<int>(AiPersonality::Count) - 1)]; }

const char* const kIds[] = {"combined", "blitz", "broad_front", "raider", "defence", "artillery", "infantry", "air_power"};
const char* const kNames[] = {"Combined arms", "Blitz", "Broad front", "Raider", "Defence in depth", "Artillery", "Infantry", "Air power"};
}  // namespace

const char* aiPersonalityId(AiPersonality p) { return kIds[std::min<int>(static_cast<int>(p), 7)]; }
const char* aiPersonalityName(AiPersonality p) { return kNames[std::min<int>(static_cast<int>(p), 7)]; }
bool parseAiPersonality(const std::string& id, AiPersonality& out) {
  for (int i = 0; i < static_cast<int>(AiPersonality::Count); ++i)
    if (id == kIds[i]) {
      out = static_cast<AiPersonality>(i);
      return true;
    }
  return false;
}

// Personality-dependent knobs the rest of the computer player reads.
int aiTraitProduction(AiPersonality p, int what) {
  const Traits& t = traitsOf(p);
  switch (what) {
    case 0: return t.prodInfantry;
    case 1: return t.prodArmour;
    case 2: return t.prodFast;
    case 3: return t.prodGuns;
    case 4: return t.prodSupport;
    case 5: return t.infantryShare;
    case 6: return t.callIns;
    case 7: return t.fortify;
    case 8: return t.raidSize;
    case 9: return t.waveScale;
    default: return 100;
  }
}
int aiKindOf(const UnitTypeDef& d, const WeaponRegistry& weapons) { return static_cast<int>(kindOf(d, weapons)); }

// --- The personality --------------------------------------------------------------
// As asked for, or (random) weighted by the army's doctrine: "personalities"
// in factions.json; unlisted ones weigh 1. The pick depends on the game's own
// numbers only, so every machine in a network game picks the same.
void SkirmishAi::choosePersonality(Simulation& sim, uint8_t p, const std::string& faction) {
  AiPlayer& ai = players_[p];
  if (ai.personalityWanted < static_cast<uint8_t>(AiPersonality::Count)) {
    ai.personality = static_cast<AiPersonality>(ai.personalityWanted);
    return;
  }
  const AiDoctrine& doc = sim.types_.factions().doctrineOf(faction);
  int weights[static_cast<int>(AiPersonality::Count)];
  int total = 0;
  for (int i = 0; i < static_cast<int>(AiPersonality::Count); ++i) {
    weights[i] = 1;
    for (const auto& [id, w] : doc.personalities)
      if (id == kIds[i]) weights[i] = std::max(0, w);
    total += weights[i];
  }
  ai.personality = AiPersonality::Combined;
  if (total > 0) {
    int r = static_cast<int>(hash32(static_cast<uint32_t>(ai.base.x) * 2654435761u + static_cast<uint32_t>(ai.base.y) * 97u + p * 40503u + sim.tick_ * 7u + 977u) % static_cast<uint32_t>(total));
    for (int i = 0; i < static_cast<int>(AiPersonality::Count); ++i) {
      r -= weights[i];
      if (r < 0) {
        ai.personality = static_cast<AiPersonality>(i);
        break;
      }
    }
  }
  ai.personalityWanted = static_cast<uint8_t>(ai.personality);  // fixed from now on
}

// --- Reading the map: the fronts ---------------------------------------------------
// Several distinct ways from in front of the base to the enemy, each found by
// a least-cost search over the tiles (slow ground costs more, what a tank
// can't cross is closed); after each, the ground near it costs more, so the
// next search looks for another crossing, pass or lane. A way that is far
// longer than the shortest, or mostly the same ground as one already found,
// is dropped. Ways are sorted left to right as seen from home.
void SkirmishAi::planRoutes(Simulation& sim, uint8_t p) {
  AiPlayer& ai = players_[p];
  const Map& map = sim.map_;
  const int W = map.width(), H = map.height();
  const Vec2i from = ai.staging;
  const Vec2i to = ai.order == 1 && ai.orderAt.x >= 0 ? ai.orderAt : ai.enemyAt;
  ai.routesTick = std::max<uint32_t>(1, sim.tick_);
  ai.routesFor = ai.mainEnemy;
  ai.routesTo = to;
  if (from.x < 0 || to.x < 0) {
    ai.fronts.clear();
    return;
  }
  const int sx = std::clamp(from.x / T, 0, W - 1), sy = std::clamp(from.y / T, 0, H - 1);
  const int ex = std::clamp(to.x / T, 0, W - 1), ey = std::clamp(to.y / T, 0, H - 1);
  const size_t N = static_cast<size_t>(W) * H;
  const int span = std::max(W, H);
  // How many fronts: the size of the map, the difficulty (easy fights on one).
  int maxFronts = span >= 200 ? 4 : span >= 96 ? 3 : 2;
  if (ai.difficulty == AiDifficulty::Easy) maxFronts = 1;
  else if (ai.difficulty == AiDifficulty::Normal) maxFronts = std::min(maxFronts, 3);
  const int endR = 9;  // tiles round the enemy's middle where a way may end (its buildings block the very middle)
  const int sepR = std::clamp(span / 12, 6, 16);  // how far apart fronts keep
  const int quietR = std::clamp(span / 8, 12, 24);  // near either end the ways may share ground
  std::vector<uint32_t> penalty(N, 0);
  std::vector<std::vector<int>> found;  // tile indices, start to end
  std::vector<uint8_t> foundAmph;
  std::vector<uint32_t> foundCost;
  auto search = [&](Locomotor loco, std::vector<int>& out, uint32_t& costOut) {
    std::vector<uint32_t> best(N, UINT32_MAX);
    std::vector<int32_t> prev(N, -1);
    using Node = std::pair<uint32_t, int32_t>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    // Start: the nearest open tile to the staging point.
    int start = -1;
    for (int r = 0; r < 8 && start < 0; ++r)
      for (int dy = -r; dy <= r && start < 0; ++dy)
        for (int dx = -r; dx <= r && start < 0; ++dx) {
          const int x = sx + dx, y = sy + dy;
          if (std::max(std::abs(dx), std::abs(dy)) == r && map.inBounds(x, y) && map.passable(x, y, loco)) start = y * W + x;
        }
    if (start < 0) return false;
    best[static_cast<size_t>(start)] = 0;
    open.push({0, start});
    int goal = -1;
    static constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!open.empty()) {
      const auto [c, i] = open.top();
      open.pop();
      if (c != best[static_cast<size_t>(i)]) continue;
      const int x = i % W, y = i / W;
      if (std::abs(x - ex) <= endR && std::abs(y - ey) <= endR) {
        goal = i;
        break;
      }
      for (int k = 0; k < 8; ++k) {
        const int nx = x + kDx[k], ny = y + kDy[k];
        if (!map.inBounds(nx, ny) || !map.passable(nx, ny, loco)) continue;
        if (k >= 4 && (!map.passable(x + kDx[k], y, loco) || !map.passable(x, y + kDy[k], loco))) continue;  // no corner cutting
        const int speed = std::max<int>(10, map.info(nx, ny).speed[static_cast<int>(loco)]);
        const uint32_t step = static_cast<uint32_t>((k >= 4 ? 141 : 100) * 100 / speed);
        const size_t ni = static_cast<size_t>(ny) * W + nx;
        const uint32_t nc = c + step + penalty[ni];
        if (nc < best[ni]) {
          best[ni] = nc;
          prev[ni] = i;
          open.push({nc, static_cast<int32_t>(ni)});
        }
      }
    }
    if (goal < 0) return false;
    out.clear();
    for (int i = goal; i >= 0; i = prev[static_cast<size_t>(i)]) out.push_back(i);
    std::reverse(out.begin(), out.end());
    costOut = best[static_cast<size_t>(goal)];
    return true;
  };
  // Tiles within `r` of a way (a breadth-first spread from it).
  auto nearWay = [&](const std::vector<int>& way, int r) {
    std::vector<uint8_t> d(N, 255);
    std::vector<int> q;
    for (int i : way) {
      d[static_cast<size_t>(i)] = 0;
      q.push_back(i);
    }
    for (size_t h = 0; h < q.size(); ++h) {
      const int i = q[h], x = i % W, y = i / W;
      const uint8_t dd = d[static_cast<size_t>(i)];
      if (dd >= r) continue;
      for (int k = 0; k < 4; ++k) {
        const int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
        if (!map.inBounds(nx, ny)) continue;
        const size_t ni = static_cast<size_t>(ny) * W + nx;
        if (d[ni] != 255) continue;
        d[ni] = static_cast<uint8_t>(dd + 1);
        q.push_back(static_cast<int>(ni));
      }
    }
    return d;
  };
  auto awayFromEnds = [&](int i) {
    const int x = i % W, y = i / W;
    return std::max(std::abs(x - sx), std::abs(y - sy)) > quietR && std::max(std::abs(x - ex), std::abs(y - ey)) > quietR;
  };
  uint32_t shortest = 0;
  for (int attempt = 0; attempt < maxFronts + 3 && static_cast<int>(found.size()) < maxFronts; ++attempt) {
    std::vector<int> way;
    uint32_t cost = 0;
    uint8_t amph = 0;
    if (!search(Locomotor::Tracked, way, cost) && !search(Locomotor::Foot, way, cost)) {
      if (!search(Locomotor::Amphibious, way, cost)) break;
      amph = 1;
    }
    // Its real length (without the penalties) decides whether it is worth a front.
    uint32_t len = 0;
    for (size_t k = 1; k < way.size(); ++k) len += (way[k] % W != way[k - 1] % W && way[k] / W != way[k - 1] / W) ? 141 : 100;
    if (found.empty()) shortest = len;
    bool keep = found.empty() || len * 10 <= shortest * 18;
    if (keep && !found.empty()) {
      // Mostly the same ground as one found already: not a front of its own.
      int shared = 0, counted = 0;
      for (const std::vector<int>& other : found) {
        const std::vector<uint8_t> d = nearWay(other, sepR / 2);
        for (int i : way)
          if (awayFromEnds(i)) {
            ++counted;
            shared += d[static_cast<size_t>(i)] != 255;
          }
      }
      keep = counted > 0 && shared * 100 < counted * 40 * static_cast<int>(found.size());
    }
    // Either way, the ground along it costs more for the next search.
    const std::vector<uint8_t> d = nearWay(way, sepR);
    for (size_t i = 0; i < N; ++i)
      if (d[i] != 255 && awayFromEnds(static_cast<int>(i))) penalty[i] += 400u + 60u * (static_cast<uint32_t>(sepR) - d[i]);
    if (keep) {
      found.push_back(std::move(way));
      foundAmph.push_back(amph);
      foundCost.push_back(cost);
    }
  }
  // The fronts, left to right, keeping what can be kept of the old ones
  // (when the routes are worked out again, roles carry over by side).
  std::vector<AiFront> old = std::move(ai.fronts);
  ai.fronts.clear();
  const int64_t ax = ex - sx, ay = ey - sy;
  const int64_t alen = std::max<int64_t>(1, static_cast<int64_t>(distance(static_cast<int32_t>(ax), static_cast<int32_t>(ay))));
  std::vector<std::pair<int64_t, size_t>> order;
  for (size_t f = 0; f < found.size(); ++f) {
    int64_t lateral = 0, n = 0;
    for (int i : found[f]) {
      if (!awayFromEnds(i)) continue;
      const int64_t dx = i % W - sx, dy = i / W - sy;
      lateral += (dx * ay - dy * ax);  // right of the way to the enemy is positive... (screen y grows down)
      ++n;
    }
    order.push_back({n ? lateral / n / alen : 0, f});
  }
  std::sort(order.begin(), order.end());
  for (const auto& [lat, f] : order) {
    AiFront fr;
    fr.side = static_cast<int8_t>(lat > 5 ? 1 : lat < -5 ? -1 : 0);
    fr.amphibious = foundAmph[f];
    for (size_t k = 0; k < found[f].size(); k += 3) fr.route.push_back(tileCentre(found[f][k] % W, found[f][k] / W));
    if (fr.route.empty() || fr.route.back() != tileCentre(found[f].back() % W, found[f].back() / W))
      fr.route.push_back(tileCentre(found[f].back() % W, found[f].back() / W));
    // The first narrow place on the middle stretch: a crossing, a bridge, a pass.
    const size_t n = fr.route.size();
    for (size_t k = n * 15 / 100; k < n * 85 / 100 && fr.choke == kNone; ++k) {
      const Vec2i a = fr.route[k], b = fr.route[std::min(n - 1, k + 1)];
      const int dx = (b.x - a.x) / T, dy = (b.y - a.y) / T;
      const int px = -dy, py = dx;  // across the way
      if (px == 0 && py == 0) continue;
      int width = 1;
      for (int s : {-1, 1})
        for (int o = 1; o <= 10; ++o) {
          const int x = a.x / T + px * o * s, y = a.y / T + py * o * s;
          if (!map.inBounds(x, y) || !map.passable(x, y, Locomotor::Tracked)) break;
          ++width;
        }
      if (width <= 5) fr.choke = static_cast<uint16_t>(k);
    }
    // Carry over the role and progress of the old front on the same side.
    for (const AiFront& o : old)
      if (o.side == fr.side && !o.route.empty()) {
        fr.role = o.role;
        fr.enemyLost = o.enemyLost;
        break;
      }
    fr.advanceTick = sim.tick_;
    ai.fronts.push_back(std::move(fr));
  }
  // Groups on fronts that are gone move to the nearest one.
  for (AiTaskGroup& g : ai.groups)
    if (g.front >= ai.fronts.size()) g.front = ai.fronts.empty() ? 0 : static_cast<uint8_t>(ai.fronts.size() / 2);
  ai.planTick = 0;  // roles are set afresh at once
}

// --- The commander ------------------------------------------------------------------
void SkirmishAi::command(Simulation& sim, uint8_t p, std::vector<Entity>& home, Vec2i threat, int threatSize) {
  AiPlayer& ai = players_[p];
  Registry& reg = sim.reg_;
  const UnitTypeRegistry& types = sim.types_;
  const Traits& tr = traitsOf(ai.personality);
  const uint32_t now = sim.tick_;
  const int diff = static_cast<int>(ai.difficulty);
  const uint32_t thinkTicks = diff == 0 ? 45u : diff == 1 ? 20u : 10u;
  std::string faction;
  for (uint32_t e : reg.pool<CStructure>().entities())
    if (reg.pool<CUnit>().get(e).owner == p) {
      faction = types.get(reg.pool<CUnit>().get(e).type).faction;
      break;
    }
  const AiDoctrine& doc = types.factions().doctrineOf(faction);

  auto alive = [&](Entity e) { return reg.alive(e) && reg.has<CUnit>(e) && reg.get<CUnit>(e).owner == p; };
  auto defOf = [&](Entity e) -> const UnitTypeDef& { return types.get(reg.get<CUnit>(e).type); };
  auto kind = [&](Entity e) { return kindOf(defOf(e), sim.weapons_); };
  auto posOf = [&](Entity e) {
    const CPosition& c = reg.get<CPosition>(e);
    return Vec2i{c.x, c.y};
  };
  auto strength = [&](const std::vector<Entity>& v) {
    int32_t s = 0;
    for (Entity e : v) s += weightOf(kind(e));
    return s;
  };
  auto centreOf = [&](const std::vector<Entity>& v) {
    int64_t x = 0, y = 0;
    for (Entity e : v) {
      const Vec2i c = posOf(e);
      x += c.x;
      y += c.y;
    }
    const int64_t n = std::max<int64_t>(1, static_cast<int64_t>(v.size()));
    return Vec2i{static_cast<int32_t>(x / n), static_cast<int32_t>(y / n)};
  };
  auto clampMap = [&](Vec2i v) {
    v.x = std::clamp(v.x, 2 * T, sim.map_.widthLeptons() - 2 * T);
    v.y = std::clamp(v.y, 2 * T, sim.map_.heightLeptons() - 2 * T);
    return v;
  };
  auto issue = [&](CommandType type, const std::vector<Entity>& units, Vec2i target, Formation f = Formation::Box) {
    if (units.empty()) return;
    Command c;
    c.type = type;
    c.player = p;
    c.units = units;
    c.target = clampMap(target);
    c.formation = f;
    sim.queueInternal(std::move(c));
  };
  auto attackUnit = [&](const std::vector<Entity>& units, Entity target) {
    if (units.empty()) return;
    Command c;
    c.type = CommandType::Attack;
    c.player = p;
    c.units = units;
    c.targetUnit = target;
    sim.queueInternal(std::move(c));
  };
  auto setStance = [&](const std::vector<Entity>& units, Stance st) {
    if (units.empty()) return;
    Command c;
    c.type = CommandType::SetStance;
    c.player = p;
    c.units = units;
    c.stance = st;
    sim.queueInternal(std::move(c));
  };
  // Units of one kind are bound into units of their own - squads and
  // platoons of men, platoons of tanks - never across kinds.
  const bool bindNow = now % (TICKS_PER_SECOND * 8) < thinkTicks;
  auto keepBound = [&](const std::vector<Entity>& units) {
    if (!bindNow || units.size() < 3) return;
    std::vector<Entity> men, machines;
    for (Entity e : units) {
      const Kind k = kind(e);
      if (k == Kind::Infantry) men.push_back(e);
      else if (k == Kind::Armour || k == Kind::Fast) machines.push_back(e);
    }
    for (std::vector<Entity>* set : {&men, &machines}) {
      const bool vehicles = set == &machines;
      if (static_cast<int32_t>(set->size()) < (vehicles ? 3 : Simulation::echelonSize(false, Echelon::Squad))) continue;
      int loose = 0;
      for (Entity e : *set) {
        const CGroup* g = sim.groupOf(e);
        if (!g || g->combined || (!vehicles && g->echelon <= Echelon::Fireteam)) ++loose;
      }
      if (loose * 100 < static_cast<int>(set->size()) * 30) continue;
      // About sixty men or twenty machines to a unit at most.
      const size_t per = vehicles ? 16 : 60;
      for (size_t at = 0; at < set->size(); at += per) {
        Command c;
        c.type = CommandType::BindGroup;
        c.player = p;
        c.units.assign(set->begin() + static_cast<ptrdiff_t>(at), set->begin() + static_cast<ptrdiff_t>(std::min(set->size(), at + per)));
        if (c.units.size() >= 3) sim.queueInternal(std::move(c));
      }
    }
  };
  // Orders a group body by body, the bodies side by side on a front across
  // the way they are going (a line of platoons, not one blob).
  auto spread = [&](CommandType type, const std::vector<Entity>& units, Vec2i target, Formation f, int width) {
    if (units.empty()) return;
    std::vector<Entity> keys;
    std::vector<std::vector<Entity>> bodies;
    for (Entity e : units) {
      const CGroupMember* gm = reg.pool<CGroupMember>().tryGet(e.index);
      const Entity g = gm && reg.alive(gm->group) ? gm->group : kNullEntity;
      size_t i = 0;
      while (i < keys.size() && !(keys[i] == g)) ++i;
      if (i == keys.size()) {
        keys.push_back(g);
        bodies.emplace_back();
      }
      bodies[i].push_back(e);
    }
    if (bodies.size() <= 1) {
      issue(type, units, target, f);
      return;
    }
    const Vec2i c = centreOf(units);
    const int32_t dx = target.x - c.x, dy = target.y - c.y;
    const int32_t len = static_cast<int32_t>(std::max<uint32_t>(1, distance(dx, dy)));
    const Vec2i right{static_cast<int32_t>(-static_cast<int64_t>(dy) * 256 / len), static_cast<int32_t>(static_cast<int64_t>(dx) * 256 / len)};
    std::vector<std::pair<int64_t, size_t>> rank;
    for (size_t i = 0; i < bodies.size(); ++i) {
      const Vec2i bc = centreOf(bodies[i]);
      rank.push_back({static_cast<int64_t>(bc.x - c.x) * right.x + static_cast<int64_t>(bc.y - c.y) * right.y, i});
    }
    std::sort(rank.begin(), rank.end());
    const int32_t n = static_cast<int32_t>(bodies.size());
    const int32_t gap = std::max(2, std::min(7, width / n));
    for (int32_t k = 0; k < n; ++k) {
      const int32_t off = (2 * k - (n - 1)) * gap / 2;
      Vec2i t{target.x + right.x * off, target.y + right.y * off};
      issue(type, bodies[rank[static_cast<size_t>(k)].second], t, f);
    }
  };

  // --- The fronts ----------------------------------------------------------------
  const Vec2i goal = ai.order == 1 && ai.orderAt.x >= 0 ? ai.orderAt : ai.enemyAt;
  // (Worked out again for a new enemy or goal - a moving army's middle moves,
  // so not more than every half minute - and every five minutes anyway.)
  const bool settled = now > ai.routesTick + TICKS_PER_SECOND * 30;
  const bool rerouteDue = ai.routesTick == 0 || (settled && (ai.routesFor != ai.mainEnemy || (goal.x >= 0 && dist(goal, ai.routesTo) > 20 * T))) ||
                          now > ai.routesTick + TICKS_PER_SECOND * 300;
  if (rerouteDue && goal.x >= 0) planRoutes(sim, p);
  const size_t nf = ai.fronts.size();

  // Where a point lies along a front: the nearest waypoint (and how far off it is).
  auto onRoute = [&](const AiFront& f, Vec2i at, int32_t* off = nullptr) {
    int32_t best = INT32_MAX;
    size_t bi = 0;
    for (size_t k = 0; k < f.route.size(); ++k) {
      const int32_t d = dist(f.route[k], at);
      if (d < best) {
        best = d;
        bi = k;
      }
    }
    if (off) *off = best;
    return static_cast<uint16_t>(bi);
  };
  auto at = [&](const AiFront& f, int idx) { return f.route[static_cast<size_t>(std::clamp<int>(idx, 0, static_cast<int>(f.route.size()) - 1))]; };

  // What the enemy has where (seen now): weighted, and attributed to the nearest front.
  struct Seen {
    Vec2i pos;
    int32_t w;
    Entity e;
    bool gun, fast, armour, structure;
  };
  std::vector<Seen> seen;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || u.health <= 0) continue;
    const UnitTypeDef& d = types.get(u.type);
    if (d.category == UnitCategory::Fortification && d.weapons.empty()) continue;
    if (!sim.unitVisibleTo(p, e)) continue;
    const Kind k = kindOf(d, sim.weapons_);
    const CPosition& c = reg.pool<CPosition>().get(e);
    seen.push_back({{c.x, c.y}, d.isStructure() ? (d.weapons.empty() ? 0 : 4) : weightOf(k), reg.handle(e), k == Kind::Gun,
                    k == Kind::Fast, k == Kind::Armour, d.isStructure()});
  }
  std::vector<int32_t> seenOn(nf, 0);
  std::vector<uint16_t> seenLine(nf, kNone);
  std::vector<int64_t> seenX(nf, 0), seenY(nf, 0), seenW(nf, 0);
  for (const Seen& s : seen) {
    if (s.w <= 0) continue;
    int32_t best = 14 * T;
    int bf = -1;
    uint16_t bi = 0;
    for (size_t f = 0; f < nf; ++f) {
      int32_t off = 0;
      const uint16_t i = onRoute(ai.fronts[f], s.pos, &off);
      if (off < best) {
        best = off;
        bf = static_cast<int>(f);
        bi = i;
      }
    }
    if (bf < 0) continue;
    seenOn[static_cast<size_t>(bf)] += s.w;
    seenLine[static_cast<size_t>(bf)] = std::min(seenLine[static_cast<size_t>(bf)], bi);
    seenX[static_cast<size_t>(bf)] += static_cast<int64_t>(s.pos.x) * s.w;
    seenY[static_cast<size_t>(bf)] += static_cast<int64_t>(s.pos.y) * s.w;
    seenW[static_cast<size_t>(bf)] += s.w;
  }
  for (size_t f = 0; f < nf; ++f) {
    AiFront& fr = ai.fronts[f];
    if (seenOn[f] > 0) {
      fr.enemy = std::max(seenOn[f], fr.enemy * 7 / 8);
      fr.enemyLine = seenLine[f];
      fr.seenTick = now;
    } else if (now > fr.seenTick + TICKS_PER_SECOND * 40) {
      fr.enemy = fr.enemy * 15 / 16;
      if (now > fr.seenTick + TICKS_PER_SECOND * 90) fr.enemyLine = kNone;
    }
  }
  // The middle of what is seen on a front (or where it was last seen).
  auto enemyPoint = [&](size_t f) {
    if (seenW[f] > 0) return Vec2i{static_cast<int32_t>(seenX[f] / seenW[f]), static_cast<int32_t>(seenY[f] / seenW[f])};
    const AiFront& fr = ai.fronts[f];
    return fr.enemyLine != kNone ? at(fr, fr.enemyLine) : Vec2i{-1, -1};
  };
  // Seen enemies near a point: their strength and the nearest of them.
  auto enemiesNear = [&](Vec2i c, int32_t r, Entity* nearest = nullptr, bool armourOnly = false) {
    int32_t s = 0, best = INT32_MAX;
    for (const Seen& e : seen) {
      if (armourOnly && !e.armour) continue;
      const int32_t d = dist(e.pos, c);
      if (d > r) continue;
      s += std::max(1, e.w);
      if (nearest && d < best && !e.structure) {
        best = d;
        *nearest = e.e;
      }
    }
    return s;
  };

  const int32_t homeStrength = strength(home);
  // --- The task groups: the dead struck off, empty groups gone -------------------
  for (AiTaskGroup& g : ai.groups) std::erase_if(g.units, [&](Entity e) { return !alive(e); });
  std::erase_if(ai.groups, [](const AiTaskGroup& g) { return g.units.empty(); });
  // A unit in a group is not at home (a script may have taken some over, too).
  for (const AiTaskGroup& g : ai.groups)
    std::erase_if(home, [&](Entity e) { return std::find(g.units.begin(), g.units.end(), e) != g.units.end(); });
  auto groupOn = [&](size_t f, TaskKind k) -> AiTaskGroup* {
    for (AiTaskGroup& g : ai.groups)
      if (g.front == f && g.kind == k) return &g;
    return nullptr;
  };
  auto newGroup = [&](size_t f, TaskKind k) -> AiTaskGroup& {
    AiTaskGroup g;
    g.kind = k;
    g.front = static_cast<uint8_t>(f);
    g.stateTick = now;
    ai.groups.push_back(std::move(g));
    return ai.groups.back();
  };
  // Who is on each front.
  for (size_t f = 0; f < nf; ++f) ai.fronts[f].friends = 0;
  for (const AiTaskGroup& g : ai.groups)
    if (g.front < nf && g.kind != TaskKind::Reserve) ai.fronts[g.front].friends += strength(g.units);

  // --- Offensive or build-up ----------------------------------------------------
  // The army goes over to the offensive once it is strong enough (difficulty,
  // doctrine and personality decide how strong), or once it has waited long
  // enough; an offensive that has been bled white goes back to holding.
  const int tuneSize[3] = {24, 36, 48}, tuneGrowth[3] = {6, 9, 12};
  const uint32_t tuneTimeout[3] = {15 * 360, 15 * 240, 15 * 180};
  int32_t needed = (tuneSize[diff] + tuneGrowth[diff] * static_cast<int>(std::min<uint32_t>(ai.waves, 8))) * doc.waveScale / 100 * tr.waveScale / 100;
  if (ai.waveScale > 0) needed = std::max<int32_t>(1, needed * ai.waveScale / 100);
  if (doc.night > 0 && sim.visionRules_.weatherSight() && sim.weatherSightPercent() <= 75)
    needed = std::max<int32_t>(1, needed * (100 - 12 * doc.night) / 100);
  int32_t fielded = 0;
  for (const AiTaskGroup& g : ai.groups) fielded += strength(g.units);
  fielded += strength(home);
  const bool mayAttack = allowed(p, kAiAttack) && ai.order != 2;
  if (!mayAttack) ai.phase = 0;
  if (ai.phase == 0 && mayAttack && nf > 0) {
    const bool told = ai.order == 1 && ai.orderFresh;
    const bool due = now > ai.lastWaveTick + tuneTimeout[diff] && fielded >= needed / 2;
    // Defence in depth waits for the enemy to break himself on its lines first.
    bool counterstroke = true;
    if (ai.personality == AiPersonality::Defence) {
      int32_t lost = 0, enemy = 0;
      for (const AiFront& fr : ai.fronts) {
        lost += fr.enemyLost;
        enemy += fr.enemy;
      }
      counterstroke = (lost >= needed / 2 && fielded > enemy * 13 / 10) || now > TICKS_PER_SECOND * 60 * 16 || ai.waves > 0;
    }
    if (told || ((fielded >= needed || due) && counterstroke && threat.x < 0)) {
      ai.orderFresh = 0;
      ai.phase = 1;
      ai.phaseTick = now;
      ++ai.waves;
      ai.lastWaveTick = now;
      ai.launchStrength = std::max<int32_t>(1, fielded);
      ai.planTick = 0;  // the roles are set for the offensive at once
      for (AiFront& fr : ai.fronts) fr.assaultTick = 0;
    }
  } else if (ai.phase == 1) {
    // Spent: back to holding the line while the next one is built up.
    if (fielded * 100 < ai.launchStrength * doc.regroupLoss || (threat.x >= 0 && threatSize > fielded / 2)) {
      ai.phase = 0;
      ai.planTick = 0;
    }
  }
  const bool offensive = ai.phase == 1;

  // --- Roles, every twenty seconds (or at once when something changed) -----------
  if (nf > 0 && (ai.planTick == 0 || now >= ai.planTick + TICKS_PER_SECOND * 20)) {
    ai.planTick = std::max<uint32_t>(1, now);
    // How attractive each front is for the main effort: little enemy, short, ours already advancing.
    auto score = [&](size_t f) {
      const AiFront& fr = ai.fronts[f];
      return fr.enemy * 10 + static_cast<int32_t>(fr.route.size()) - static_cast<int32_t>(fr.line) * 2 + (fr.amphibious ? 60 : 0);
    };
    size_t main = nf;
    for (size_t f = 0; f < nf; ++f)
      if (ai.fronts[f].role == FrontRole::Main) main = f;
    size_t bestF = 0;
    for (size_t f = 1; f < nf; ++f)
      if (score(f) < score(bestF)) bestF = f;
    // Keep the main effort where it is unless another front is clearly better (or it is stuck).
    if (main >= nf || (score(bestF) * 10 < score(main) * 6) || ai.fronts[main].status == 2) main = bestF;
    for (size_t f = 0; f < nf; ++f) {
      AiFront& fr = ai.fronts[f];
      fr.swingTo = 0xFF;
      if (!offensive) fr.role = FrontRole::Hold;
      else if (tr.singleMain) fr.role = f == main ? FrontRole::Main : FrontRole::Hold;
      else fr.role = FrontRole::Main;
    }
    // Raids on the flanks with the least enemy (needs fronts to spare).
    if (offensive && nf >= 2 && tr.raidFronts > 0 && diff > 0) {
      int raids = std::min(tr.raidFronts, static_cast<int>(nf) - 1);
      if (nf == 2 && tr.raidFronts < 2) raids = 0;
      std::vector<std::pair<int32_t, size_t>> flanks;
      for (size_t f = 0; f < nf; ++f)
        if (ai.fronts[f].role != FrontRole::Main || !tr.singleMain)
          if (f != main && ai.fronts[f].side != 0) flanks.push_back({ai.fronts[f].enemy, f});
      std::sort(flanks.begin(), flanks.end());
      for (int k = 0; k < raids && k < static_cast<int>(flanks.size()); ++k) ai.fronts[flanks[static_cast<size_t>(k)].second].role = FrontRole::Raid;
    }
    // A front through the enemy's line: on to his base, or into the flank of a
    // neighbour that is stuck (which depends on the personality and the place).
    for (size_t f = 0; f < nf; ++f) {
      AiFront& fr = ai.fronts[f];
      if (fr.status != 3 || fr.role == FrontRole::Hold) continue;
      int bestN = -1;
      int32_t bestE = 6;
      for (int nb : {static_cast<int>(f) - 1, static_cast<int>(f) + 1}) {
        if (nb < 0 || nb >= static_cast<int>(nf)) continue;
        const AiFront& o = ai.fronts[static_cast<size_t>(nb)];
        if ((o.status == 1 || o.status == 2 || o.status == 4) && o.enemy > bestE) {
          bestE = o.enemy;
          bestN = nb;
        }
      }
      const bool swing = bestN >= 0 && ai.personality != AiPersonality::Raider &&
                         (ai.personality != AiPersonality::Blitz || (hash32(now + f * 31u + p) & 1u));
      if (swing) fr.swingTo = static_cast<uint8_t>(bestN);
    }
  }

  // --- Status of each front -----------------------------------------------------
  for (size_t f = 0; f < nf; ++f) {
    AiFront& fr = ai.fronts[f];
    // Our line: the furthest our infantry (or, without it, our armour) has got, not counting those falling back.
    int line = -1;
    for (const AiTaskGroup& g : ai.groups) {
      if (g.front != f || g.state == 4 || g.state == 5 || (g.kind != TaskKind::Line && g.kind != TaskKind::Armour)) continue;
      // The leading quarter of the group decides (reinforcements still on
      // their way up don't pull the line back).
      std::vector<int> idx;
      for (Entity e : g.units) idx.push_back(onRoute(fr, posOf(e)));
      std::sort(idx.begin(), idx.end(), std::greater<int>());
      const int lead = idx[idx.size() / 4];
      if (g.kind == TaskKind::Line || line < 0) line = std::max(line, lead);
    }
    if (line > static_cast<int>(fr.line) + 1) fr.advanceTick = now;
    fr.line = static_cast<uint16_t>(std::max(0, line));
    const bool contact = fr.enemyLine != kNone && now < fr.seenTick + TICKS_PER_SECOND * 20 && fr.enemyLine <= fr.line + 8;
    const size_t n = fr.route.size();
    if (contact && fr.friends * 2 < fr.enemy) fr.status = 4;                                          // losing
    else if (contact && now > fr.advanceTick + TICKS_PER_SECOND * 90) fr.status = 2;                  // stuck
    else if (contact) fr.status = 1;                                                                   // in contact
    else if (fr.role == FrontRole::Main && fr.line * 100 >= n * 60 && fr.enemy * 4 < std::max(1, fr.friends)) fr.status = 3;  // through
    else fr.status = 0;
  }

  // --- Dealing out the fresh troops ----------------------------------------------
  // Infantry to the infantry lines, tanks to the armour groups, guns to the
  // batteries, fast machines to the raids, a reserve of armour kept back -
  // each front getting its share by role.
  {
    std::vector<Entity> men, tanks, fasts, guns, support;
    for (Entity e : home) {
      if (reg.get<COrder>(e).type != OrderType::Idle && reg.get<COrder>(e).type != OrderType::Move) continue;
      if (reg.has<CGarrisoned>(e)) continue;  // men manning trenches, holes and houses stay where they are
      switch (kind(e)) {
        case Kind::Infantry: men.push_back(e); break;
        case Kind::Armour: tanks.push_back(e); break;
        case Kind::Fast: fasts.push_back(e); break;
        case Kind::Gun: guns.push_back(e); break;
        case Kind::Support: support.push_back(e); break;
        default: break;
      }
    }
    auto shareOf = [&](const AiFront& fr, TaskKind k) {
      const bool m = fr.role == FrontRole::Main, h = fr.role == FrontRole::Hold || fr.role == FrontRole::None, r = fr.role == FrontRole::Raid;
      switch (k) {
        case TaskKind::Line: return m ? tr.lineMain : h ? tr.lineHold : r ? tr.lineRaid : 0;
        case TaskKind::Armour: return m ? tr.armourMain : h ? tr.armourHold : 0;
        case TaskKind::Battery: return m ? tr.gunsMain : h ? tr.gunsHold : 0;
        default: return 0;
      }
    };
    // The front that is furthest below its share of this kind of group.
    auto neediest = [&](TaskKind k) {
      int32_t total = 0, shares = 0;
      std::vector<int32_t> have(nf, 0);
      for (const AiTaskGroup& g : ai.groups)
        if (g.kind == k && g.front < nf) {
          have[g.front] += strength(g.units);
          total += strength(g.units);
        }
      for (size_t f = 0; f < nf; ++f) shares += shareOf(ai.fronts[f], k);
      if (shares <= 0) return nf;
      size_t best = nf;
      int64_t bestGap = INT64_MIN;
      for (size_t f = 0; f < nf; ++f) {
        const int sh = shareOf(ai.fronts[f], k);
        if (sh <= 0) continue;
        // Losing fronts are fed first.
        const int64_t gap = static_cast<int64_t>(total + 10) * sh * 100 / shares - have[f] * 100 + (ai.fronts[f].status == 4 ? 4000 : 0);
        if (gap > bestGap) {
          bestGap = gap;
          best = f;
        }
      }
      return best;
    };
    auto join = [&](AiTaskGroup& g, const std::vector<Entity>& units) {
      for (Entity e : units) g.units.push_back(e);
      if (g.state == 0 || g.units.size() == units.size()) g.launch = strength(g.units);
      std::erase_if(home, [&](Entity e) { return std::find(units.begin(), units.end(), e) != units.end(); });
    };
    const int squad = Simulation::echelonSize(false, Echelon::Squad);
    if (nf > 0) {
      // Men come in squads (a straggler or two waits for the next lot).
      if (static_cast<int>(men.size()) >= squad || (!men.empty() && now % (TICKS_PER_SECOND * 40) < thinkTicks)) {
        const size_t f = neediest(TaskKind::Line);
        if (f < nf) {
          AiTaskGroup* g = groupOn(f, TaskKind::Line);
          join(g ? *g : newGroup(f, TaskKind::Line), men);
        }
      }
      // Towed guns and the like go with an infantry line, holding fronts first.
      if (!support.empty()) {
        size_t f = nf;
        for (size_t k = 0; k < nf && f == nf; ++k)
          if (ai.fronts[k].role == FrontRole::Hold && groupOn(k, TaskKind::Line)) f = k;
        for (size_t k = 0; k < nf && f == nf; ++k)
          if (groupOn(k, TaskKind::Line)) f = k;
        if (f < nf) join(*groupOn(f, TaskKind::Line), support);
      }
      // Tanks: a few at a time (a platoon), to a front or to the reserve.
      if (static_cast<int>(tanks.size()) >= (diff == 0 ? 2 : 3)) {
        int32_t reserve = 0, onFronts = 0;
        for (const AiTaskGroup& g : ai.groups) {
          if (g.kind == TaskKind::Reserve) reserve += strength(g.units);
          if (g.kind == TaskKind::Armour) onFronts += strength(g.units);
        }
        int32_t sumShares = tr.armourReserve;
        for (const AiFront& fr : ai.fronts) sumShares += shareOf(fr, TaskKind::Armour);
        const bool toReserve = ai.hasBase && sumShares > 0 && (reserve + onFronts + 4) * tr.armourReserve > reserve * sumShares + 4 * sumShares / 2;
        if (toReserve && tr.armourReserve > 0 && diff > 0) {
          AiTaskGroup* g = nullptr;
          for (AiTaskGroup& r : ai.groups)
            if (r.kind == TaskKind::Reserve) g = &r;
          join(g ? *g : newGroup(0, TaskKind::Reserve), tanks);
        } else {
          const size_t f = neediest(TaskKind::Armour);
          if (f < nf) {
            AiTaskGroup* g = groupOn(f, TaskKind::Armour);
            join(g ? *g : newGroup(f, TaskKind::Armour), tanks);
          }
        }
      }
      // Guns: a battery per front that wants one.
      if (!guns.empty() && diff > 0) {
        const size_t f = neediest(TaskKind::Battery);
        if (f < nf) {
          AiTaskGroup* g = groupOn(f, TaskKind::Battery);
          join(g ? *g : newGroup(f, TaskKind::Battery), guns);
        }
      }
      // Fast machines: a raiding party once there are enough of them (and a raid front).
      const int raidSize = std::max(2, doc.raidSize + tr.raidSize);
      size_t raidFront = nf;
      for (size_t f = 0; f < nf; ++f)
        if (ai.fronts[f].role == FrontRole::Raid) raidFront = f;
      // No raid front (yet): a flank that isn't the main effort, failing that any front.
      if (raidFront == nf && allowed(p, kAiRaid))
        for (size_t f = 0; f < nf; ++f)
          if (ai.fronts[f].role != FrontRole::Main && (raidFront == nf || ai.fronts[f].side != 0)) raidFront = f;
      if (raidFront == nf && allowed(p, kAiRaid)) raidFront = 0;  // one front only: they raid down it
      if (static_cast<int>(fasts.size()) >= (diff == 0 ? 3 : std::min(raidSize, 5)) && allowed(p, kAiRaid) && threat.x < 0 &&
          now >= ai.raidReady) {
        if (raidFront < nf && !groupOn(raidFront, TaskKind::Raid)) {
          std::vector<Entity> party(fasts.begin(), fasts.begin() + std::min<ptrdiff_t>(raidSize, static_cast<ptrdiff_t>(fasts.size())));
          AiTaskGroup& g = newGroup(raidFront, TaskKind::Raid);
          join(g, party);
          ++ai.raids;
        } else if (raidFront == nf && static_cast<int>(fasts.size()) >= raidSize + 2) {
          // No raid to go on: they scout ahead of the main armour.
          for (size_t f = 0; f < nf; ++f)
            if (ai.fronts[f].role == FrontRole::Main) {
              AiTaskGroup* g = groupOn(f, TaskKind::Armour);
              join(g ? *g : newGroup(f, TaskKind::Armour), fasts);
              break;
            }
        }
      }
    }
  }
  // Whatever is still at home is bound too (men with men), so it fights as a unit if the enemy comes to it.
  keepBound(home);
  // The infantry lines of an amphibious front need boats: idle amtracs at home.
  std::vector<Entity> boats;
  for (Entity e : home)
    if (kind(e) == Kind::Transport) boats.push_back(e);

  // --- Preparing assaults ----------------------------------------------------------
  // A front about to attack an enemy it can see gets its guns (and strikes)
  // first: the assault goes in after `patience` seconds of that. Easy doesn't
  // wait.
  for (size_t f = 0; f < nf; ++f) {
    AiFront& fr = ai.fronts[f];
    if (fr.role != FrontRole::Main || fr.enemyLine == kNone) continue;
    const bool closing = fr.enemyLine <= fr.line + 10;
    const bool stale = fr.assaultTick != 0 && now > fr.assaultTick + TICKS_PER_SECOND * 75;
    if (closing && (fr.assaultTick == 0 || stale)) {
      const int prep = diff == 0 ? 0 : tr.patience + (groupOn(f, TaskKind::Battery) ? 4 : 0);
      fr.assaultTick = now + static_cast<uint32_t>(prep) * TICKS_PER_SECOND;
      ++ai.offensives;
    }
  }

  // --- Each group's orders -------------------------------------------------------
  for (AiTaskGroup& g : ai.groups) {
    if (g.units.empty()) continue;
    const bool hasFront = g.front < nf && g.kind != TaskKind::Reserve;
    AiFront* frp = hasFront ? &ai.fronts[g.front] : nullptr;
    // The leading half's middle: stragglers still coming up don't drag it back.
    Vec2i centre = centreOf(g.units);
    if (frp && g.units.size() >= 6) {
      std::vector<std::pair<int, Entity>> byIdx;
      for (Entity e : g.units) byIdx.push_back({-static_cast<int>(onRoute(*frp, posOf(e))), e});
      std::sort(byIdx.begin(), byIdx.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second.index < b.second.index; });
      std::vector<Entity> lead;
      for (size_t i = 0; i < (byIdx.size() + 1) / 2; ++i) lead.push_back(byIdx[i].second);
      centre = centreOf(lead);
    }
    const int32_t str = strength(g.units);
    std::vector<Entity> idle;
    for (Entity e : g.units)
      if (reg.get<COrder>(e).type == OrderType::Idle && !reg.has<CGarrisoned>(e)) idle.push_back(e);
    keepBound(g.units);
    auto send = [&](Vec2i target, CommandType type, Formation f, int width, bool force = false) {
      // Only when the destination changed, or some have stopped short.
      const bool changed = g.target.x < 0 || dist(target, g.target) > 3 * T;
      if (changed || force) {
        spread(type, g.units, target, f, width);
        g.target = target;
      } else if (!idle.empty()) {
        std::vector<Entity> lag;
        for (Entity e : idle)
          if (dist(posOf(e), target) > 5 * T) lag.push_back(e);
        if (!lag.empty() && now % (TICKS_PER_SECOND * 4) < thinkTicks) issue(type, lag, target, f);
      }
    };
    // Falling back after heavy losses: to an earlier line, to regroup.
    if (g.state != 4 && g.state != 5 && g.launch > 0 && g.kind != TaskKind::Battery && str * 100 < g.launch * doc.regroupLoss && frp) {
      g.state = 4;
      g.stateTick = now;
      g.target = {-1, -1};
      const int back = std::max(0, static_cast<int>(onRoute(*frp, centre)) - 6);
      send(at(*frp, back), CommandType::Move, g.kind == TaskKind::Line ? Formation::Line : Formation::Wedge, 20, true);
      continue;
    }
    if (g.state == 4) {
      if ((now > g.stateTick + TICKS_PER_SECOND * 25 && str * 10 >= g.launch * 6) || now > g.stateTick + TICKS_PER_SECOND * 60) {
        g.state = 1;
        g.stateTick = now;
        g.launch = str;
        g.target = {-1, -1};
      } else {
        continue;
      }
    }

    // The base attacked in earnest: the reserve and the holding fronts' armour come home.
    if (threat.x >= 0 && threatSize > homeStrength &&
        (g.kind == TaskKind::Reserve || (g.kind == TaskKind::Armour && g.front < nf && ai.fronts[g.front].role != FrontRole::Main))) {
      send(threat, CommandType::AttackMove, Formation::Wedge, 14);
      continue;
    }
    // A script has it hold a place: everyone but the guns goes there.
    if (ai.order == 2 && ai.orderAt.x >= 0 && g.kind != TaskKind::Battery) {
      send(ai.orderAt, CommandType::AttackMove, g.kind == TaskKind::Line ? Formation::Line : Formation::Wedge, 16);
      continue;
    }
    // ---- The reserve: kept back at home, sent where it is needed. ----
    if (g.kind == TaskKind::Reserve) {
      Vec2i where = ai.staging;
      // An enemy at the base, or on our side of a front's line, or a front losing.
      Entity foe;
      if (threat.x >= 0) where = threat;
      else {
        for (size_t f = 0; f < nf; ++f) {
          const AiFront& fr = ai.fronts[f];
          const bool behind = fr.enemyLine != kNone && now < fr.seenTick + TICKS_PER_SECOND * 15 &&
                              (fr.enemyLine + 2 < fr.line || fr.enemyLine * 100 < fr.route.size() * 35);
          if (behind || fr.status == 4) {
            where = enemyPoint(f).x >= 0 ? enemyPoint(f) : at(fr, fr.line);
            break;
          }
        }
        // Defence in depth's counterstroke, or a breakthrough to exploit: the reserve joins the main effort.
        if (where == ai.staging && offensive && (ai.personality == AiPersonality::Defence || ai.personality == AiPersonality::Blitz))
          for (size_t f = 0; f < nf; ++f)
            if (ai.fronts[f].role == FrontRole::Main && (ai.fronts[f].status == 3 || ai.personality == AiPersonality::Defence)) {
              g.kind = TaskKind::Armour;
              g.front = static_cast<uint8_t>(f);
              g.target = {-1, -1};
              break;
            }
      }
      if (g.kind == TaskKind::Reserve) send(where, where == ai.staging ? CommandType::Move : CommandType::AttackMove, Formation::Wedge, 16);
      continue;
    }
    if (!frp) continue;
    AiFront& fr = *frp;
    const int n = static_cast<int>(fr.route.size());
    const int here = onRoute(fr, centre);
    const int holdIdx = std::max(n * 15 / 100, std::min(n * tr.holdLine / 100, fr.enemyLine != kNone ? fr.enemyLine - 3 : n));
    Entity nearest;
    const int32_t near = enemiesNear(centre, 10 * T, &nearest);
    if (near > 0 && g.state != 5) {
      if (g.state != 2) g.stateTick = now;
      g.state = 2;
    } else if (g.state == 2) {
      g.state = 1;
    }

    switch (g.kind) {
      // ---- Infantry: the backbone. Advance in bounds, take ground, hold it. ----
      case TaskKind::Line: {
        // Boats first on an amphibious front: men aboard, across, ashore.
        if (fr.amphibious && g.state != 3) {
          int beach = -1;
          for (int k = 1; k < n && beach < 0; ++k) {
            const Vec2i a = fr.route[static_cast<size_t>(k - 1)], b = fr.route[static_cast<size_t>(k)];
            if (!sim.map_.passable(a.x / T, a.y / T, Locomotor::Foot) && sim.map_.passable(b.x / T, b.y / T, Locomotor::Foot)) beach = k;
          }
          if (beach > 0 && here < beach) {
            std::vector<Entity> ashore, aboard;
            for (Entity e : g.units) (reg.has<CGarrisoned>(e) ? aboard : ashore).push_back(e);
            std::vector<Entity> carriers;
            for (Entity b : boats) {
              const CGarrison* gar = reg.pool<CGarrison>().tryGet(b.index);
              if (static_cast<int32_t>(gar ? gar->occupants.size() : 0) < defOf(b).garrison) carriers.push_back(b);
            }
            if (!ashore.empty() && !carriers.empty() && now % (TICKS_PER_SECOND * 3) < thinkTicks) {
              // Each boat takes as many as it holds.
              size_t i = 0;
              for (Entity b : carriers) {
                std::vector<Entity> load;
                for (int k = 0; k < defOf(b).garrison && i < ashore.size(); ++k) load.push_back(ashore[i++]);
                if (load.empty()) break;
                Command c;
                c.type = CommandType::Occupy;
                c.player = p;
                c.units = load;
                c.targetUnit = b;
                sim.queueInternal(std::move(c));
                std::erase(boats, b);
              }
              g.state = 5;
              g.stateTick = now;
            }
            if (!aboard.empty()) {
              // The loaded boats make for the beach and put the men ashore there.
              std::vector<Entity> loaded;
              for (Entity e : aboard) {
                const Entity b = reg.get<CGarrisoned>(e).building;
                if (reg.alive(b) && std::find(loaded.begin(), loaded.end(), b) == loaded.end()) loaded.push_back(b);
              }
              const Vec2i shore = at(fr, beach + 1);
              std::vector<Entity> arrived;
              for (Entity b : loaded) {
                std::erase(boats, b);
                if (dist(posOf(b), shore) < 4 * T || (reg.get<COrder>(b).type == OrderType::Idle && dist(posOf(b), shore) < 9 * T)) arrived.push_back(b);
              }
              if (!arrived.empty()) {
                Command c;
                c.type = CommandType::Unload;
                c.player = p;
                c.units = arrived;
                sim.queueInternal(std::move(c));
              } else if (now % (TICKS_PER_SECOND * 5) < thinkTicks) {
                issue(CommandType::Move, loaded, shore, Formation::Line);
              }
              break;
            }
            if (g.state == 5 && now < g.stateTick + TICKS_PER_SECOND * 20) break;  // waiting to board
          }
          if (g.state == 5) g.state = 1;
        }
        int want = holdIdx;
        const bool assault = fr.role == FrontRole::Main && offensive;
        if (assault) {
          const bool preparing = fr.assaultTick != 0 && now < fr.assaultTick;
          if (preparing) want = std::max(0, std::min(static_cast<int>(fr.line), fr.enemyLine != kNone ? fr.enemyLine - 4 : n));  // close up, wait for the guns
          else if (fr.enemyLine != kNone) want = std::min(n - 1, fr.enemyLine + 2);  // into the enemy's line
          else want = std::min(n - 1, static_cast<int>(fr.line) + 6);  // the next bound
          if (fr.status == 3) want = std::min(n - 1, static_cast<int>(fr.line) + 8);
        } else if (fr.role == FrontRole::Raid) {
          want = std::min(n - 1, std::max(holdIdx, static_cast<int>(fr.line) + 5));
        }
        const bool holding = !assault && std::abs(here - want) <= 2;
        if (g.state == 2 && nearest.valid()) {
          // In a fight: whoever stands idle goes for the nearest enemy (ambushers open up all at once).
          if (holding && tr.ambush && diff > 0) setStance(g.units, Stance::Aggressive);
          if (!idle.empty() && now % (TICKS_PER_SECOND * 6) < thinkTicks && (assault || !holding)) issue(CommandType::AttackMove, idle, posOf(nearest), Formation::Line);
          else if (holding && tr.ambush && near > 0 && now % (TICKS_PER_SECOND * 6) < thinkTicks) attackUnit(idle, nearest);
          break;
        }
        send(at(fr, want), CommandType::AttackMove, assault ? Formation::Line : Formation::Line, 22);
        if (holding) {
          g.state = 3;
          // Holding: into buildings and trenches near by; the ambushers lie low in the woods.
          if (now % (TICKS_PER_SECOND * 10) < thinkTicks) {
            std::vector<Entity> men;
            for (Entity e : idle)
              if (defOf(e).infantry()) men.push_back(e);
            Entity shelter;
            int32_t bestD = 7 * T;
            for (uint32_t s : reg.pool<CStructure>().entities()) {
              const CUnit& su = reg.pool<CUnit>().get(s);
              const UnitTypeDef& sd = types.get(su.type);
              if (sd.garrison <= 0 || (su.owner < MAX_PLAYERS && su.owner != p)) continue;
              const CGarrison* gar = reg.pool<CGarrison>().tryGet(s);
              if (gar && static_cast<int32_t>(gar->occupants.size()) >= sd.garrison) continue;
              const CPosition& sp = reg.pool<CPosition>().get(s);
              const int32_t d = dist({sp.x, sp.y}, centre);
              if (d < bestD) {
                bestD = d;
                shelter = reg.handle(s);
              }
            }
            if (shelter.valid() && !men.empty()) {
              Command c;
              c.type = CommandType::Occupy;
              c.player = p;
              c.units = std::vector<Entity>(men.begin(), men.begin() + std::min<ptrdiff_t>(static_cast<ptrdiff_t>(men.size()), types.get(reg.get<CUnit>(shelter).type).garrison));
              c.targetUnit = shelter;
              sim.queueInternal(std::move(c));
            } else if (tr.ambush && diff > 0 && fr.status == 0) {
              setStance(men, Stance::HoldFire);
            }
          }
        } else if (g.state == 3) {
          g.state = 1;
          // Out of the houses and on.
          std::vector<Entity> inside;
          for (Entity e : g.units)
            if (reg.has<CGarrisoned>(e)) inside.push_back(e);
          if (!inside.empty()) {
            Command c;
            c.type = CommandType::Unload;
            c.player = p;
            c.units = inside;
            sim.queueInternal(std::move(c));
          }
          if (tr.ambush) setStance(g.units, Stance::Aggressive);
        }
        break;
      }

      // ---- Armour: its own pace. Spearhead, flank, exploit, counter-attack. ----
      case TaskKind::Armour: {
        const int lineIdx = fr.line;
        if (fr.role == FrontRole::Main && offensive) {
          if (fr.status == 3) {
            // Through: into the flank of the neighbour that is stuck, or on to the enemy's base.
            Vec2i t{-1, -1};
            if (fr.swingTo < nf) t = enemyPoint(fr.swingTo);
            if (t.x < 0) {
              int32_t best = INT32_MAX;
              for (const Seen& s : seen)
                if (s.structure && s.w >= 0 && dist(s.pos, centre) < best) {
                  best = dist(s.pos, centre);
                  t = s.pos;
                }
              if (t.x < 0) t = at(fr, n - 1);
            }
            send(t, CommandType::AttackMove, Formation::Wedge, 16);
            break;
          }
          if (fr.enemyLine != kNone) {
            const bool go = fr.assaultTick == 0 || now >= fr.assaultTick;
            if (!go) {
              // Waiting behind the infantry while the guns work.
              send(at(fr, std::max(0, lineIdx - 2)), CommandType::Move, Formation::Wedge, 16);
              break;
            }
            // The assault: from the side, not head on - a point off the enemy's flank first.
            const Vec2i e = enemyPoint(g.front).x >= 0 ? enemyPoint(g.front) : at(fr, fr.enemyLine);
            if (g.state == 1 || g.state == 0) {
              const Vec2i a = at(fr, std::max(0, fr.enemyLine - 4)), b = at(fr, fr.enemyLine);
              const int32_t dx = b.x - a.x, dy = b.y - a.y;
              const int32_t len = static_cast<int32_t>(std::max<uint32_t>(1, distance(dx, dy)));
              const int sgn = ((ai.offensives + g.front) & 1) ? 1 : -1;
              Vec2i flank{a.x - dy * 8 * T / len * sgn, a.y + dx * 8 * T / len * sgn};
              flank = sim.pathfinder_.nearestReachable(centre, clampMap(flank), Locomotor::Tracked);
              if (diff > 0 && dist(centre, flank) > 4 * T && now < fr.assaultTick + TICKS_PER_SECOND * 30 && dist(centre, e) > 9 * T) {
                send(flank, CommandType::AttackMove, Formation::Wedge, 12);
                break;
              }
            }
            send(e, CommandType::AttackMove, Formation::Wedge, 14);
            break;
          }
          // Nothing seen ahead: lead the advance, but not too far ahead of the infantry.
          send(at(fr, std::min(n - 1, lineIdx + tr.lead)), CommandType::AttackMove, Formation::Wedge, 16);
          break;
        }
        // A holding front's armour: a local reserve behind the line that hits whatever pushes onto it.
        const Vec2i e = enemyPoint(g.front);
        const bool pushing = fr.enemyLine != kNone && now < fr.seenTick + TICKS_PER_SECOND * 15 && fr.enemyLine <= lineIdx + 3;
        if (pushing && e.x >= 0 && str * 10 >= fr.enemy * 6) {
          send(e, CommandType::AttackMove, Formation::Wedge, 14);
        } else {
          send(at(fr, std::max(0, std::min(lineIdx, holdIdx) - 4)), CommandType::Move, Formation::Wedge, 14);
        }
        break;
      }

      // ---- Guns: behind the line, in range; preparation and attrition fire. ----
      case TaskKind::Battery: {
        int32_t range = 0;
        for (Entity e : g.units)
          for (int w : defOf(e).weapons) range = std::max(range, sim.weapons_.get(w).range);
        if (range <= 0) range = 12 * T;
        const Vec2i e = enemyPoint(g.front);
        // Where to stand: back along the route from the enemy (or from our line) until about two-thirds of the range away.
        const int ref = fr.enemyLine != kNone ? fr.enemyLine : std::min(n - 1, static_cast<int>(fr.line) + 4);
        int stand = ref;
        while (stand > 0 && dist(at(fr, stand), at(fr, ref)) < range * 2 / 3) --stand;
        stand = std::min(stand, std::max(0, static_cast<int>(fr.line) - 1));
        const Vec2i spot = at(fr, stand);
        // Guns reach far: a battery that has found its place stays in it (9.22: they drove about like light
        // tanks). It moves only when the enemy is out of its reach, so close that it is in danger, or when
        // nothing is known of the enemy and it is far from where it should stand; a towed gun has to pack up.
        bool relocate;
        if (e.x >= 0) {
          const int32_t d = dist(e, centre);
          relocate = d > range * 19 / 20 || d < range / 4;
        } else {
          relocate = dist(centre, spot) > std::max(8 * T, range / 2);
        }
        // Never while still on the way (it was sent; let it get there), nor while its guns are busy unless in danger.
        bool firing = false;
        for (Entity u : g.units)
          if (const CCombat* cb = reg.pool<CCombat>().tryGet(u.index); cb && cb->target.valid()) firing = true;
        if (firing && !(e.x >= 0 && dist(e, centre) < range / 4)) relocate = false;
        if (relocate && dist(centre, spot) > 4 * T) {
          send(spot, CommandType::Move, Formation::Line, 10);
          break;
        }
        // In place: fire on what the front knows of the enemy - before an assault
        // (preparation), and on a holding front to wear him down.
        const bool preparing = fr.assaultTick != 0 && now < fr.assaultTick + TICKS_PER_SECOND * 5;
        if (e.x >= 0 && dist(e, centre) <= range && (preparing || fr.status != 0) && now % (TICKS_PER_SECOND * 12) < thinkTicks) {
          std::vector<Entity> free;
          for (Entity u : g.units) {
            const CCombat* cb = reg.pool<CCombat>().tryGet(u.index);
            if (!cb || !cb->target.valid()) free.push_back(u);
          }
          issue(CommandType::AttackGround, free, e);
          g.target = e;
        } else if (!preparing && fr.status == 0 && reg.get<COrder>(g.units[0]).type == OrderType::AttackGround) {
          issue(CommandType::Stop, g.units, centre);
        }
        break;
      }

      // ---- Raiders: down the raid front, deep, after the money; away if met in strength. ----
      case TaskKind::Raid: {
        // Spotted and outgunned: back down the route for now, and another try later.
        int32_t mine = str;
        const int32_t threatHere = enemiesNear(centre, 9 * T);
        const bool spent = str * 2 < g.launch;
        if (spent || threatHere > mine * 2) {
          issue(CommandType::Move, g.units, ai.staging, Formation::Column);
          for (Entity e : g.units) home.push_back(e);
          g.units.clear();
          // The next raid after a while (sooner for the Raider; a beaten raid is not sent straight back).
          ai.raidReady = now + TICKS_PER_SECOND * (ai.personality == AiPersonality::Raider ? 40 : 75);
          break;
        }
        // Its target: what the enemy's income hangs on near the far end of the
        // route (or anywhere, once there), where the fewest defenders stand; a
        // supply truck near by is better still.
        Vec2i best{-1, -1};
        int32_t bestScore = INT32_MAX;
        // Against another enemy than the one the fronts face (a free-for-all) they go straight for him.
        const bool other = ai.raidEnemy < MAX_PLAYERS && ai.raidEnemy != ai.mainEnemy;
        const bool deep = other || here * 100 >= n * 55;
        for (uint32_t e : reg.pool<CStructure>().entities()) {
          const CUnit& u = reg.pool<CUnit>().get(e);
          if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || u.health <= 0) continue;
          if (other ? u.owner != ai.raidEnemy : (ai.raidEnemy < MAX_PLAYERS && u.owner != ai.raidEnemy && u.owner != ai.mainEnemy)) continue;
          const UnitTypeDef& d = types.get(u.type);
          if (d.category == UnitCategory::Fortification) continue;
          const CPosition& c = reg.pool<CPosition>().get(e);
          if (!sim.vision_.explored(p, c.x >> LEPTON_SHIFT, c.y >> LEPTON_SHIFT) && !deep) continue;
          int defenders = 0;
          for (const Seen& s : seen)
            if (std::abs(s.pos.x - c.x) < 9 * T && std::abs(s.pos.y - c.y) < 9 * T) defenders += s.structure ? (s.w > 0 ? 6 : 0) : s.w;
          const int32_t worth = d.role == "office" ? 30 * T : (d.role == "post" || d.role == "warehouse" || d.role == "fuel") ? 10 * T : 0;
          const int32_t score = defenders * 8 * T + dist({c.x, c.y}, centre) / 2 - worth;
          if (score < bestScore) {
            bestScore = score;
            best = {c.x, c.y};
          }
        }
        Entity truck;
        int32_t truckD = 12 * T;
        for (uint32_t e : reg.pool<CHarvester>().entities()) {
          const CUnit& u = reg.pool<CUnit>().get(e);
          if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || u.health <= 0) continue;
          const CPosition& c = reg.pool<CPosition>().get(e);
          if (dist({c.x, c.y}, centre) < truckD && sim.unitVisibleTo(p, e)) {
            truckD = dist({c.x, c.y}, centre);
            truck = reg.handle(e);
          }
        }
        if (truck.valid()) {
          if (now % (TICKS_PER_SECOND * 3) < thinkTicks) attackUnit(g.units, truck);
          g.target = {-1, -1};
        } else if (!deep) {
          send(at(fr, std::min(n - 1, here + 10)), CommandType::Move, Formation::Column, 6);  // quietly down the route
        } else if (best.x >= 0) {
          send(best, CommandType::AttackMove, Formation::Column, 6);
        } else {
          send(at(fr, n - 1), CommandType::AttackMove, Formation::Column, 6);
        }
        break;
      }
      default:
        break;
    }
  }
  std::erase_if(ai.groups, [](const AiTaskGroup& g) { return g.units.empty(); });
  // Old fields kept for the bench and older saves: the raiders are the raid groups now.
  ai.raiders.clear();
  for (const AiTaskGroup& g : ai.groups)
    if (g.kind == TaskKind::Raid) ai.raiders.insert(ai.raiders.end(), g.units.begin(), g.units.end());
}

// What the enemy lost, front by front (Defence in depth waits for this before
// its counterstroke; the bench reports it).
void SkirmishAi::noteLosses(const Simulation& sim) {
  for (const SimEvent& ev : sim.events_) {
    if (ev.type != EventType::UnitDied || ev.owner >= MAX_PLAYERS) continue;
    const UnitTypeDef& d = sim.types_.get(ev.unitType);
    if (d.isStructure() && d.weapons.empty()) continue;
    const int32_t w = weightOf(kindOf(d, sim.weapons_));
    for (uint8_t p = 0; p < MAX_PLAYERS; ++p) {
      AiPlayer& ai = players_[p];
      if (!ai.enabled || ai.fronts.empty() || sim.allied(ev.owner, p)) continue;
      int32_t best = 16 * T;
      AiFront* bf = nullptr;
      for (AiFront& f : ai.fronts)
        for (const Vec2i& w2 : f.route) {
          const int32_t d2 = dist(w2, ev.at);
          if (d2 < best) {
            best = d2;
            bf = &f;
          }
        }
      if (bf) bf->enemyLost += w;
    }
  }
}

// --- Saving -------------------------------------------------------------------------
void SkirmishAi::saveCommand(ByteWriter& w) const {
  w.u32(1);  // layout version
  for (const AiPlayer& a : players_) {
    w.u8(static_cast<uint8_t>(a.personality));
    w.u8(a.personalityWanted);
    w.u32(a.planTick);
    w.u32(a.routesTick);
    w.u8(a.routesFor);
    w.pod(a.routesTo);
    w.u32(a.offensives);
    w.u8(a.posture);
    w.u32(static_cast<uint32_t>(a.fronts.size()));
    for (const AiFront& f : a.fronts) {
      w.podVector(f.route);
      w.u8(static_cast<uint8_t>(f.role));
      w.u8(static_cast<uint8_t>(f.side));
      w.u8(f.amphibious);
      w.u8(f.status);
      w.u16(f.line);
      w.u16(f.enemyLine);
      w.u16(f.choke);
      w.u32(f.assaultTick);
      w.u32(f.seenTick);
      w.u32(f.advanceTick);
      w.i32(f.enemy);
      w.i32(f.friends);
      w.i32(f.enemyLost);
      w.u8(f.swingTo);
    }
    w.u32(static_cast<uint32_t>(a.groups.size()));
    for (const AiTaskGroup& g : a.groups) {
      w.u8(static_cast<uint8_t>(g.kind));
      w.u8(g.front);
      w.u8(g.state);
      w.u32(g.stateTick);
      w.i32(g.launch);
      w.pod(g.target);
      w.pod(g.targetUnit);
      w.podVector(g.units);
    }
  }
}

bool SkirmishAi::loadCommand(ByteReader& r) {
  const uint32_t version = r.u32();
  if (version != 1) return false;
  for (AiPlayer& a : players_) {
    a.personality = static_cast<AiPersonality>(std::min<uint8_t>(r.u8(), static_cast<uint8_t>(AiPersonality::Count) - 1));
    a.personalityWanted = r.u8();
    a.planTick = r.u32();
    a.routesTick = r.u32();
    a.routesFor = r.u8();
    a.routesTo = r.pod<Vec2i>();
    a.offensives = r.u32();
    a.posture = r.u8();
    const uint32_t nf = r.u32();
    a.fronts.clear();
    for (uint32_t i = 0; i < nf && i < 16 && r.ok(); ++i) {
      AiFront f;
      f.route = r.podVector<Vec2i>(1u << 16);
      f.role = static_cast<FrontRole>(r.u8() & 3);
      f.side = static_cast<int8_t>(r.u8());
      f.amphibious = r.u8();
      f.status = r.u8();
      f.line = r.u16();
      f.enemyLine = r.u16();
      f.choke = r.u16();
      f.assaultTick = r.u32();
      f.seenTick = r.u32();
      f.advanceTick = r.u32();
      f.enemy = r.i32();
      f.friends = r.i32();
      f.enemyLost = r.i32();
      f.swingTo = r.u8();
      a.fronts.push_back(std::move(f));
    }
    const uint32_t ng = r.u32();
    a.groups.clear();
    for (uint32_t i = 0; i < ng && i < 256 && r.ok(); ++i) {
      AiTaskGroup g;
      g.kind = static_cast<TaskKind>(std::min<uint8_t>(r.u8(), 4));
      g.front = r.u8();
      g.state = r.u8();
      g.stateTick = r.u32();
      g.launch = r.i32();
      g.target = r.pod<Vec2i>();
      g.targetUnit = r.pod<Entity>();
      g.units = r.podVector<Entity>(1u << 14);
      a.groups.push_back(std::move(g));
    }
  }
  return r.ok();
}

}  // namespace pioneer
