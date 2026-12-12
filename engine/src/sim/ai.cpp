// Pioneer Engine - the computer player. See ai.hpp.
#include "pioneer/sim/ai.hpp"
#include "pioneer/core/rng.hpp"

#include <algorithm>
#include <string>

#include "pioneer/core/bytes.hpp"
#include "pioneer/sim/simulation.hpp"

namespace pioneer {

namespace {
struct Tuning {
  uint32_t thinkTicks;   // how often it thinks
  int waveSize;          // strength of the first attack (a man counts 1, a vehicle 4)
  int waveGrowth;        // added per attack
  uint32_t waveTimeout;  // ticks: attack with what it has after this long
  int bunkers, atGuns, towers;
  int refineries, barracks, factories;  // refineries: income buildings it starts with (more as the game goes on)
  int32_t reserve;       // supplies kept back from army production
  int engineers;         // kept at home to repair
  int guard;             // men in the home guard
  int maxYards;          // construction yards it will run
  int trenchPieces;      // trench line across the approach
};
const Tuning kTuning[3] = {
    {45, 24, 6, 15 * 360, 1, 0, 0, 2, 1, 1, 1500, 0, 5, 1, 0},   // easy
    {20, 36, 9, 15 * 240, 2, 1, 1, 3, 1, 1, 600, 1, 8, 2, 5},    // normal
    {10, 48, 12, 15 * 180, 3, 2, 2, 5, 2, 2, 300, 2, 12, 3, 9},  // hard
};

}  // namespace
// Personality knobs (ai_commander.cpp).
int aiTraitProduction(AiPersonality p, int what);
int aiKindOf(const UnitTypeDef& d, const WeaponRegistry& weapons);
namespace {
// How each side fights: its doctrine comes from factions.json (9.16), and the
// commander's personality shifts it (9.20): how much it digs in, how keen it
// is on call-ins, how big its raids and how many guns it keeps at home.
AiDoctrine doctrineFor(const Simulation& sim, const std::string& faction, AiPersonality personality = AiPersonality::Combined) {
  AiDoctrine d = sim.types().factions().doctrineOf(faction);
  d.fortify = std::clamp(d.fortify + aiTraitProduction(personality, 7), 0, 3);
  d.callIns = std::clamp(d.callIns + aiTraitProduction(personality, 6), 0, 3);
  d.raidSize = std::max(2, d.raidSize + aiTraitProduction(personality, 8));
  d.infantryShare = std::clamp(d.infantryShare + aiTraitProduction(personality, 5), 10, 90);
  if (personality == AiPersonality::Artillery) d.guns += 2;
  if (personality == AiPersonality::Defence) d.guns += 1;
  return d;
}
bool fast(const std::string& model) { return model == "scoutcar" || model == "halftrack"; }  // (light tanks fight with the armour since 9.20)
// Raiders: the fast models above, and any scout vehicle of an army's own design (9.17).
bool fast(const UnitTypeDef& d) { return fast(d.model) || (d.scout && !d.infantry()); }

int32_t dist(Vec2i a, Vec2i b) { return static_cast<int32_t>(distance(a.x - b.x, a.y - b.y)); }
constexpr int32_t T = LEPTONS_PER_TILE;
}  // namespace

void SkirmishAi::setPlayer(uint8_t p, bool enabled, AiDifficulty d, uint8_t personality) {
  if (p >= 8) return;
  players_[p].enabled = enabled;
  players_[p].difficulty = d;
  // A new personality only when one is asked for (a script handing a side to
  // the computer keeps the one it has).
  if (personality < static_cast<uint8_t>(AiPersonality::Count)) {
    players_[p].personalityWanted = personality;
    players_[p].personality = static_cast<AiPersonality>(personality);
  }
}

bool SkirmishAi::any() const {
  for (const AiPlayer& p : players_)
    if (p.enabled) return true;
  return false;
}

void SkirmishAi::update(Simulation& sim) {
  for (uint8_t p = 0; p < 8; ++p) {
    AiPlayer& ai = players_[p];
    if (!ai.enabled || sim.players_[p].defeated) continue;
    if (sim.tick_ < ai.nextThink) continue;
    ai.nextThink = sim.tick_ + kTuning[static_cast<int>(ai.difficulty)].thinkTicks;
    think(sim, p);
  }
}

void SkirmishAi::think(Simulation& sim, uint8_t p) {
  AiPlayer& ai = players_[p];
  Registry& reg = sim.reg_;
  // Find the base: the first yard (or anything we own if we have no yard).
  Vec2i base{-1, -1};
  for (uint32_t e : reg.pool<CStructure>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner == p && sim.types_.get(u.type).role == "yard") {
      const CPosition& c = reg.pool<CPosition>().get(e);
      base = {c.x, c.y};
      break;
    }
  }
  ai.hasBase = base.x >= 0;
  if (base.x < 0)
    for (uint32_t e : reg.pool<CUnit>().entities())
      if (reg.pool<CUnit>().get(e).owner == p && sim.aiMayCommand(e)) {
        const CPosition& c = reg.pool<CPosition>().get(e);
        base = {c.x, c.y};
        break;
      }
  if (base.x < 0) return;
  ai.base = base;
  if (ai.personalityWanted >= static_cast<uint8_t>(AiPersonality::Count)) {
    std::string faction;
    for (uint32_t e : reg.pool<CUnit>().entities())
      if (reg.pool<CUnit>().get(e).owner == p) {
        faction = sim.types_.get(reg.pool<CUnit>().get(e).type).faction;
        break;
      }
    choosePersonality(sim, p, faction);
  }
  // Who is the enemy? Each hostile side stands where its buildings are (its
  // units, if it has none). The nearest is the main enemy, and stays so until
  // it is beaten: the main force goes for that one, the raiders for the rest.
  struct Foe {
    int64_t x = 0, y = 0, n = 0;
  };
  Foe built[MAX_PLAYERS], any[MAX_PLAYERS];
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p)) continue;
    const UnitTypeDef& d = sim.types_.get(u.type);
    if (d.category == UnitCategory::Fortification) continue;  // wire and trenches alone are nobody
    const CPosition& c = reg.pool<CPosition>().get(e);
    Foe& f = (d.isStructure() ? built : any)[u.owner];
    f.x += c.x;
    f.y += c.y;
    ++f.n;
  }
  auto standsAt = [&](uint8_t q, Vec2i& at) {
    const Foe& f = built[q].n ? built[q] : any[q];
    if (!f.n) return false;
    at = {static_cast<int32_t>(f.x / f.n), static_cast<int32_t>(f.y / f.n)};
    return true;
  };
  Vec2i enemyAt{-1, -1};
  if (ai.mainEnemy >= MAX_PLAYERS || !standsAt(ai.mainEnemy, enemyAt)) {
    ai.mainEnemy = 0xFF;
    int32_t nearest = INT32_MAX;
    for (uint8_t q = 0; q < MAX_PLAYERS; ++q) {
      Vec2i at;
      if (!standsAt(q, at)) continue;
      const int32_t d = dist(at, base);
      if (d < nearest) {
        nearest = d;
        ai.mainEnemy = q;
        enemyAt = at;
      }
    }
  }
  ai.enemyAt = enemyAt;
  if (enemyAt.x >= 0) {
    const int32_t dx = enemyAt.x - base.x, dy = enemyAt.y - base.y;
    const uint32_t len = std::max<uint32_t>(1, distance(dx, dy));
    ai.toward = {static_cast<int32_t>(static_cast<int64_t>(dx) * 256 / len), static_cast<int32_t>(static_cast<int64_t>(dy) * 256 / len)};
  }
  ai.staging = {base.x + ai.toward.x * 8, base.y + ai.toward.y * 8};  // behind the field works
  ai.staging.x = std::clamp(ai.staging.x, 512, sim.map_.widthLeptons() - 512);
  ai.staging.y = std::clamp(ai.staging.y, 512, sim.map_.heightLeptons() - 512);
  if (ai.order == 2 && ai.orderAt.x >= 0) ai.staging = ai.orderAt;  // a script has it hold a place
  const bool saving = allowed(p, kAiBuild) ? manageEconomy(sim, p) : false;
  if (allowed(p, kAiFortify) && sim.tick_ >= ai.lastFortify + 15 * 20) {
    ai.lastFortify = sim.tick_;
    fortify(sim, p);
  }
  manageArmy(sim, p, saving);
  // Call-ins: looked at about every five seconds (the first think in each five-second slot).
  const uint32_t every = kTuning[static_cast<int>(ai.difficulty)].thinkTicks;
  if ((sim.tick_ + p * 11u) / 75u != (sim.tick_ + p * 11u - std::min(sim.tick_ + p * 11u, every)) / 75u) useSupport(sim, p);
  // Abilities: about every two seconds.
  if ((sim.tick_ + p * 7u) / 30u != (sim.tick_ + p * 7u - std::min(sim.tick_ + p * 7u, every)) / 30u) useAbilities(sim, p);
  // Tunnels: about every three seconds (easy never thinks of them).
  if (ai.difficulty != AiDifficulty::Easy && (sim.tick_ + p * 5u) / 45u != (sim.tick_ + p * 5u - std::min(sim.tick_ + p * 5u, every)) / 45u)
    useTunnels(sim, p);
}

// Spider holes joined by tunnels (9.18) are used as they were meant to be
// (9.20): men in a hole about to be overrun - the enemy close in strength, or
// the hole badly hurt - go underground to a quiet hole further from him; and
// an empty hole the enemy is walking past gets men from a quiet one, who come
// up behind or beside him unseen.
void SkirmishAi::useTunnels(Simulation& sim, uint8_t p) {
  Registry& reg = sim.reg_;
  struct Hole {
    Entity e;
    Vec2i at;
    int32_t range = 0, room = 0, men = 0, enemy = 0;
    bool hurt = false;
  };
  std::vector<Hole> holes;
  for (uint32_t s : reg.pool<CStructure>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(s);
    if (u.owner != p) continue;
    const UnitTypeDef& d = sim.types_.get(u.type);
    if (!d.hiddenWork() || d.tunnelRange <= 0 || d.garrison <= 0) continue;
    const CPosition& c = reg.pool<CPosition>().get(s);
    const CGarrison* g = reg.pool<CGarrison>().tryGet(s);
    const int32_t men = g ? static_cast<int32_t>(g->occupants.size()) : 0;
    holes.push_back({reg.handle(s), {c.x, c.y}, d.tunnelRange, d.garrison - men, men, 0, u.health * 100 < d.maxHealth * 40});
  }
  if (holes.size() < 2) return;
  // Enemies it can see near each hole (a man 1, anything else 3).
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || u.health <= 0) continue;
    const UnitTypeDef& d = sim.types_.get(u.type);
    if (d.isStructure() || !sim.unitVisibleTo(p, e)) continue;
    const CPosition& c = reg.pool<CPosition>().get(e);
    for (Hole& h : holes)
      if (dist({c.x, c.y}, h.at) < 6 * T) h.enemy += d.infantry() ? 1 : 3;
  }
  auto move = [&](Hole& from, Hole& to) {
    const CGarrison* g = reg.pool<CGarrison>().tryGet(from.e.index);
    if (!g || g->occupants.empty() || to.room <= 0) return false;
    Command c;
    c.type = CommandType::Occupy;
    c.player = p;
    for (Entity m : g->occupants)
      if (static_cast<int32_t>(c.units.size()) < to.room && sim.aiMayCommand(m.index)) c.units.push_back(m);
    if (c.units.empty()) return false;
    c.targetUnit = to.e;
    const int32_t n = static_cast<int32_t>(c.units.size());
    sim.queueInternal(std::move(c));
    from.men -= n;
    from.room += n;
    to.men += n;
    to.room -= n;
    return true;
  };
  auto linked = [&](const Hole& a, const Hole& b) {
    return a.e.index != b.e.index && dist(a.at, b.at) <= std::min(a.range, b.range);
  };
  // Overrun: away to the quiet hole furthest from the trouble.
  for (Hole& h : holes) {
    if (h.men <= 0 || !(h.hurt || h.enemy >= std::max(4, h.men * 2))) continue;
    Hole* best = nullptr;
    int32_t bestD = -1;
    for (Hole& o : holes)
      if (linked(h, o) && o.room > 0 && o.enemy == 0 && dist(o.at, h.at) > bestD) {
        bestD = dist(o.at, h.at);
        best = &o;
      }
    if (best) move(h, *best);
  }
  // The enemy walking past an empty hole: men come up in it from a quiet one.
  for (Hole& h : holes) {
    if (h.men > 0 || h.hurt || h.enemy <= 0 || h.enemy > 8) continue;
    for (Hole& o : holes)
      if (linked(h, o) && o.men > 0 && o.enemy == 0 && move(o, h)) break;
  }
}

// Each of its men with an ability ready uses it when it fits: grenades on
// enemies close by (a knot of them, or men in a building), smoke when pinned
// down, a sprint on a long march with nobody near, digging in while waiting,
// a rally when men round it are pinned or breaking, a charge at enemy
// infantry close by when there are enough to go in, a smoke barrage over the
// enemy when its own men are pinned in front of them.
void SkirmishAi::useAbilities(Simulation& sim, uint8_t p) {
  const AbilityRegistry& abilities = sim.types_.abilities();
  if (abilities.size() == 0) return;
  Registry& reg = sim.reg_;
  auto& units = reg.pool<CUnit>();
  auto& pos = reg.pool<CPosition>();
  struct Use {
    Entity e;
    int ability;
    Vec2i at;
  };
  std::vector<Use> uses;
  for (uint32_t e : units.entities()) {
    const CUnit& u = units.get(e);
    if (u.owner != p || u.health <= 0) continue;
    const UnitTypeDef& d = sim.types_.get(u.type);
    if (d.abilities.empty() || !sim.aiMayCommand(e)) continue;
    const CPosition& me = pos.get(e);
    const CCondition* cond = reg.pool<CCondition>().tryGet(e);
    const COrder* order = reg.pool<COrder>().tryGet(e);
    // The nearest enemy it can see, and the enemy men round it.
    uint32_t nearest = UINT32_MAX, nearestDist = UINT32_MAX;
    int foesClose = 0, friendsClose = 0, friendsDown = 0;
    sim.spatial_.query(me.x, me.y, 10 * T, [&](uint32_t o) {
      if (o == e || !units.has(o)) return;  // (the hash is from last tick: some may be gone)
      const CUnit& v = units.get(o);
      if (v.health <= 0 || v.owner >= MAX_PLAYERS) return;
      const UnitTypeDef& vd = sim.types_.get(v.type);
      const CPosition& q = pos.get(o);
      const uint32_t dd = distance(q.x - me.x, q.y - me.y);
      if (sim.allied(v.owner, p)) {
        if (vd.infantry() && dd <= 5u * T) {
          ++friendsClose;
          if (const CCondition* fc = reg.pool<CCondition>().tryGet(o);
              fc && (fc->posture == Posture::Pinned || (fc->flags & CCondition::kRouting)))
            ++friendsDown;
        }
        return;
      }
      if (vd.category == UnitCategory::Fortification || !sim.unitVisibleTo(p, o)) return;
      if (dd <= 6u * T) ++foesClose;
      if (dd < nearestDist) {
        nearestDist = dd;
        nearest = o;
      }
    });
    for (size_t slot = 0; slot < d.abilities.size(); ++slot) {
      if (!sim.abilityReady(e, static_cast<int>(slot))) continue;
      const int ab = d.abilities[slot];
      const AbilityDef& a = abilities.get(ab);
      const WeaponDef* w = a.weapon >= 0 ? &sim.weapons_.get(a.weapon) : nullptr;
      bool use = false;
      Vec2i at{me.x, me.y};
      switch (a.kind) {
        case AbilityKind::Throw:
          if (w && w->smoke > 0) {
            // Pinned with the enemy in view: smoke between.
            if (cond && cond->suppression >= 500 && nearest != UINT32_MAX) {
              const CPosition& q = pos.get(nearest);
              const int32_t k = std::min<int32_t>(static_cast<int32_t>(nearestDist), a.range - 64);
              at = {me.x + static_cast<int32_t>(static_cast<int64_t>(q.x - me.x) * k / std::max<uint32_t>(1, nearestDist)),
                    me.y + static_cast<int32_t>(static_cast<int64_t>(q.y - me.y) * k / std::max<uint32_t>(1, nearestDist))};
              use = true;
            }
          } else if (nearest != UINT32_MAX && nearestDist <= static_cast<uint32_t>(a.range)) {
            // On men in a building, or two or more men close together.
            const CPosition& q = pos.get(nearest);
            const bool inside = reg.pool<CGarrisoned>().has(nearest);
            int knot = 0;
            sim.spatial_.query(q.x, q.y, 384, [&](uint32_t o) {
              if (!units.has(o)) return;
              const CUnit& v = units.get(o);
              if (v.health > 0 && v.owner < MAX_PLAYERS && !sim.allied(v.owner, p) && sim.types_.get(v.type).infantry()) ++knot;
            });
            if (inside || knot >= 2) {
              at = {q.x, q.y};
              use = true;
            }
          }
          break;
        case AbilityKind::Sprint:
          if (order && (order->type == OrderType::Move || order->type == OrderType::AttackMove) && nearestDist > 8u * T &&
              distance(order->goal.x - me.x, order->goal.y - me.y) > 10u * T)
            use = true;
          break;
        case AbilityKind::DigIn:
          if (order && order->type == OrderType::Idle && foesClose == 0) {
            const CMover* m = reg.pool<CMover>().tryGet(e);
            const CAbilities* now = reg.pool<CAbilities>().tryGet(e);
            use = (!m || (!m->active && !m->request)) && !(now && now->active);
          }
          break;
        case AbilityKind::Rally:
          use = friendsDown >= 2;
          break;
        case AbilityKind::Charge:
          // (Only the last few tiles: a long charge into a line that holds is a massacre, 9.20.)
          if (nearest != UINT32_MAX && nearestDist <= static_cast<uint32_t>(std::min(a.range, 5 * T)) && friendsClose >= 3 &&
              (!cond || cond->suppression < 600) && sim.types_.get(units.get(nearest).type).infantry()) {
            at = {pos.get(nearest).x, pos.get(nearest).y};
            use = true;
          }
          break;
        case AbilityKind::Barrage:
          // A screen over enemies who have our men pinned in front of them.
          if (w && w->smoke > 0) {
            // (Guns stand back: look for pinned friends anywhere in reach.)
            for (uint32_t o : units.entities()) {
              const CUnit& v = units.get(o);
              if (v.owner != p || !sim.types_.get(v.type).infantry()) continue;
              const CCondition* fc = reg.pool<CCondition>().tryGet(o);
              if (!fc || fc->posture != Posture::Pinned) continue;
              const CPosition& q = pos.get(o);
              if (distance(q.x - me.x, q.y - me.y) > static_cast<uint32_t>(a.range)) continue;
              // The enemy it can see nearest that man.
              uint32_t best = 8u * T, foe = UINT32_MAX;
              sim.spatial_.query(q.x, q.y, 8 * T, [&](uint32_t f) {
                if (!units.has(f)) return;
                const CUnit& fv = units.get(f);
                if (fv.health <= 0 || fv.owner >= MAX_PLAYERS || sim.allied(fv.owner, p) || !sim.unitVisibleTo(p, f)) return;
                const CPosition& fq = pos.get(f);
                const uint32_t fd = distance(fq.x - q.x, fq.y - q.y);
                if (fd < best) {
                  best = fd;
                  foe = f;
                }
              });
              if (foe != UINT32_MAX) {
                at = {pos.get(foe).x, pos.get(foe).y};
                use = distance(at.x - me.x, at.y - me.y) <= static_cast<uint32_t>(a.range);
                break;
              }
            }
          }
          break;
        default:
          break;
      }
      if (use) {
        uses.push_back({reg.handle(e), ab, at});
        break;  // one at a time
      }
    }
  }
  for (const Use& u : uses) {
    Command c;
    c.type = CommandType::UseAbility;
    c.player = p;
    c.units = {u.e};
    c.unitType = static_cast<uint16_t>(u.ability);
    c.target = u.at;
    sim.queueInternal(std::move(c));
  }
}

// Calls in what is ready where it will do most good: strikes on the thickest
// knot of enemies it can see (well clear of its own men), recon over the
// enemy's base, paratroopers ahead of an attack, supplies at home when short.
void SkirmishAi::useSupport(Simulation& sim, uint8_t p) {
  AiPlayer& ai = players_[p];
  const SupportRegistry& sr = sim.types_.support();
  if (sr.size() == 0 || ai.base.x < 0) return;
  const PlayerState& ps = sim.players_[p];
  Registry& reg = sim.reg_;
  const int minutes = static_cast<int>(sim.tick_ / (TICKS_PER_SECOND * 60));
  if (ai.difficulty == AiDifficulty::Easy && (sim.tick_ / 75u) % 4u != 0) return;  // easy: seldom
  // How keen this army is on support (factions.json): smaller targets will do
  // and less money is kept back. 1 is the old behaviour.
  std::string faction;
  for (uint32_t e : reg.pool<CStructure>().entities())
    if (reg.pool<CUnit>().get(e).owner == p) {
      faction = sim.types_.get(reg.pool<CUnit>().get(e).type).faction;
      break;
    }
  const int keen = doctrineFor(sim, faction, ai.personality).callIns;
  const int32_t keep = 600 - 150 * (keen - 1);
  auto need = [&](int n) { return std::max(3, n - 2 * (keen - 1)); };
  // Enemies it can see and its own men, in bins of 6 x 6 tiles.
  constexpr int B = 6;
  const int bw = (sim.map_.width() + B - 1) / B, bh = (sim.map_.height() + B - 1) / B;
  struct Bin {
    int32_t foe = 0, friends = 0, vehicles = 0;
    int64_t x = 0, y = 0;
  };
  std::vector<Bin> bins(static_cast<size_t>(bw) * bh);
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS) continue;
    const UnitTypeDef& d = sim.types_.get(u.type);
    if (d.category == UnitCategory::Fortification) continue;
    const CPosition& c = reg.pool<CPosition>().get(e);
    Bin& b = bins[static_cast<size_t>(std::clamp((c.y >> LEPTON_SHIFT) / B, 0, bh - 1)) * bw +
                  std::clamp((c.x >> LEPTON_SHIFT) / B, 0, bw - 1)];
    if (sim.allied(u.owner, p)) {
      b.friends += d.isStructure() ? 3 : d.infantry() ? 1 : 3;
      continue;
    }
    if (!d.isStructure() && !sim.unitVisibleTo(p, e)) continue;
    if (d.isStructure() && !sim.vision_.explored(p, c.x >> LEPTON_SHIFT, c.y >> LEPTON_SHIFT)) continue;
    const int w = d.isStructure() ? 2 : d.infantry() ? 1 : 3;
    b.foe += w;
    b.vehicles += d.isStructure() || d.infantry() ? 0 : 1;
    b.x += static_cast<int64_t>(c.x) * w;
    b.y += static_cast<int64_t>(c.y) * w;
  }
  // Where the commander wants support (9.20): the enemy in front of an
  // assault about to go in, else in front of a stuck or losing front.
  Vec2i focus{-1, -1};
  for (int pass = 0; pass < 2 && focus.x < 0; ++pass)
    for (const AiFront& f : ai.fronts) {
      if (f.enemyLine == 0xFFFF || f.route.empty()) continue;
      const bool assault = f.role == FrontRole::Main && f.assaultTick != 0 && sim.tick_ < f.assaultTick + TICKS_PER_SECOND * 20;
      if ((pass == 0 && assault) || (pass == 1 && (f.status == 2 || f.status == 4))) {
        focus = f.route[std::min<size_t>(f.enemyLine, f.route.size() - 1)];
        break;
      }
    }
  // The best bin for a strike, and the point in it to hit.
  auto bestStrike = [&](bool vehicles, int need, Vec2i& at) {
    int32_t best = 0;
    for (const Bin& b : bins) {
      if (b.foe < need || b.friends > b.foe / 3) continue;  // not on our own men
      int32_t score = (vehicles ? b.vehicles * 4 : 0) + b.foe - b.friends * 2;
      // Where the commander wants it, a smaller target will do and counts double.
      if (focus.x >= 0 && b.foe > 0 && std::abs(static_cast<int32_t>(b.x / b.foe) - focus.x) < 9 * T &&
          std::abs(static_cast<int32_t>(b.y / b.foe) - focus.y) < 9 * T)
        score = score * 2 + 4;
      if (score > best) {
        best = score;
        at = {static_cast<int32_t>(b.x / b.foe), static_cast<int32_t>(b.y / b.foe)};
      }
    }
    return best > 0;
  };
  auto call = [&](int power, Vec2i at) {
    if (!sim.canCallSupport(p, power, at)) return false;
    Command c;
    c.type = CommandType::CallSupport;
    c.player = p;
    c.unitType = static_cast<uint16_t>(power);
    c.target = at;
    sim.queueInternal(std::move(c));
    return true;
  };
  for (size_t i = 0; i < sr.size(); ++i) {
    const int power = static_cast<int>(i);
    const SupportPowerDef& d = sr.get(power);
    const SupportState& st = sim.supportState(p, power);
    if (!sim.supportOpen(p, power) || st.charges <= 0 || sim.tick_ < st.readyTick) continue;
    if (d.kind != SupportKind::Supply && ps.credits < d.cost + keep) continue;  // keep something for the army
    Vec2i at{-1, -1};
    switch (d.kind) {
      case SupportKind::Bombing:
      case SupportKind::Naval:
        if (bestStrike(false, need(8), at) && call(power, at)) return;
        break;
      case SupportKind::Attack:
        if (bestStrike(true, need(6), at) && call(power, at)) return;
        break;
      case SupportKind::Strafing:
        if (bestStrike(false, need(5), at) && call(power, at)) return;
        break;
      case SupportKind::Recon:
        if (ai.enemyAt.x >= 0 && !sim.vision_.visible(p, ai.enemyAt.x >> LEPTON_SHIFT, ai.enemyAt.y >> LEPTON_SHIFT) &&
            call(power, ai.enemyAt))
          return;
        break;
      case SupportKind::Paradrop:
        // Ahead of the main force while it attacks: a little short of what it is going for.
        if (focus.x >= 0 && minutes >= 8) {
          at = {focus.x - ai.toward.x * 5, focus.y - ai.toward.y * 5};
          if (call(power, at)) return;
        }
        break;
      case SupportKind::Supply:
        if (ps.credits < 1500 && call(power, {ai.base.x + ai.toward.x * 4, ai.base.y + ai.toward.y * 4})) return;
        break;
      case SupportKind::Landing:
        if (ai.difficulty != AiDifficulty::Easy && ai.enemyAt.x >= 0 && minutes >= 10 && call(power, ai.enemyAt)) return;
        break;
      default:
        break;
    }
  }
}

// Finds a spot for a structure near `want`, inside build range, leaving a lane
// around it so the base never walls itself in.
bool SkirmishAi::placeNear(Simulation& sim, uint8_t p, int type, Vec2i want, int radius) {
  const UnitTypeDef& d = sim.types_.get(type);
  const Map& m = sim.map_;
  Vec2i best{-1, -1};
  int32_t bestScore = INT32_MAX;
  const int cx = want.x >> LEPTON_SHIFT, cy = want.y >> LEPTON_SHIFT;
  for (int r = 0; r <= radius; ++r) {
    for (int oy = -r; oy <= r; ++oy)
      for (int ox = -r; ox <= r; ++ox) {
        if (std::max(std::abs(ox), std::abs(oy)) != r) continue;
        const Vec2i o{cx + ox - d.footW / 2, cy + oy - d.footH / 2};
        if (!sim.canPlace(type, o) || sim.blocksRoad(type, o) || !sim.inBuildRange(p, type, o)) continue;
        bool clear = true;
        for (int y = o.y - 1; y <= o.y + d.footH && clear; ++y)
          for (int x = o.x - 1; x <= o.x + d.footW && clear; ++x) {
            if (!m.inBounds(x, y)) continue;
            const bool inside = x >= o.x && y >= o.y && x < o.x + d.footW && y < o.y + d.footH;
            if ((m.block(x, y) & Map::kOccupied) && !inside) clear = false;
          }
        if (!clear) continue;
        const Vec2i c{o.x * 256 + d.footW * 128, o.y * 256 + d.footH * 128};
        const int32_t score = dist(c, want);
        if (score < bestScore) {
          bestScore = score;
          best = c;
        }
      }
    if (best.x >= 0 && r >= 2) break;  // good enough: nearest ring with a spot
  }
  if (best.x < 0) return false;
  Command c;
  c.type = CommandType::PlaceBuilding;
  c.player = p;
  c.unitType = static_cast<uint16_t>(type);
  c.target = best;
  sim.queueInternal(std::move(c));
  return true;
}

bool SkirmishAi::placeStructure(Simulation& sim, uint8_t p, int type, bool defensive) {
  const AiPlayer& ai = players_[p];
  const UnitTypeDef& d = sim.types_.get(type);
  // Production and power in rows behind the headquarters; defences out front.
  const Vec2i side{-ai.toward.y, ai.toward.x};
  Vec2i want = ai.base;
  if (defensive) {
    // Spread along the front: left, right, centre in turn.
    const int slot = static_cast<int>(sim.tick_ / 300 % 3) - 1;
    want = {ai.base.x + ai.toward.x * 10 + side.x * slot * 6, ai.base.y + ai.toward.y * 10 + side.y * slot * 6};
  } else if (d.role == "power") {
    want = {ai.base.x - ai.toward.x * 6 - side.x * 4, ai.base.y - ai.toward.y * 6 - side.y * 4};
  } else if (d.role == "barracks" || d.role == "factory") {
    want = {ai.base.x + ai.toward.x * 4 + side.x * (d.role == "factory" ? 6 : -6),
            ai.base.y + ai.toward.y * 4 + side.y * (d.role == "factory" ? 6 : -6)};
  } else if (d.role == "post" || d.role == "warehouse" || d.role == "fuel") {
    // The money-makers stand behind the headquarters, away from the enemy.
    const int s = d.role == "post" ? -1 : d.role == "warehouse" ? 1 : 0;
    want = {ai.base.x - ai.toward.x * (d.role == "fuel" ? 9 : 5) + side.x * s * 7, ai.base.y - ai.toward.y * (d.role == "fuel" ? 9 : 5) + side.y * s * 7};
  }
  if (placeNear(sim, p, type, want, 16)) return true;
  if (defensive) return false;
  // No room round the first base: any other yard of ours will do.
  for (uint32_t e : sim.reg_.pool<CStructure>().entities()) {
    const CUnit& u = sim.reg_.pool<CUnit>().get(e);
    if (u.owner != p || sim.types_.get(u.type).role != "yard") continue;
    const CPosition& c = sim.reg_.pool<CPosition>().get(e);
    if (dist({c.x, c.y}, ai.base) < 6 * T) continue;
    if (placeNear(sim, p, type, {c.x - ai.toward.x * 5, c.y - ai.toward.y * 5}, 12)) return true;
  }
  return false;
}

bool SkirmishAi::manageEconomy(Simulation& sim, uint8_t p) {
  bool saveForAirPost = false;
  AiPlayer& ai = players_[p];
  const Tuning& tune = kTuning[static_cast<int>(ai.difficulty)];
  Registry& reg = sim.reg_;
  const PlayerState& ps = sim.players_[p];
  const UnitTypeRegistry& types = sim.types_;

  // What do we have?
  std::string faction;
  int roleCount[6] = {};  // yard, power, income buildings, barracks, factory, other
  int posts = 0, warehouses = 0, fuels = 0, offices = 0, trucks = 0;
  int bunkers = 0, atGuns = 0, towers = 0, nests = 0, guns = 0, airPosts = 0, flak = 0;
  std::vector<Entity> mcvList;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner != p) continue;
    const UnitTypeDef& d = types.get(u.type);
    if (faction.empty()) faction = d.faction;
    if (d.isStructure()) {
      const std::string& r = d.role;
      const bool earns = r == "post" || r == "warehouse" || r == "fuel";
      roleCount[r == "yard" ? 0 : r == "power" ? 1 : earns ? 2 : r == "barracks" ? 3 : r == "factory" ? 4 : 5]++;
      posts += r == "post";
      warehouses += r == "warehouse";
      fuels += r == "fuel";
      offices += r == "office";
      if (d.model == "bunker") ++bunkers;
      if (d.model == "atgun") ++atGuns;
      if (d.model == "tower") ++towers;
      if (d.model == "mg_nest") ++nests;
      if (d.model == "howitzer_pit") ++guns;
      if (r == "airpost") ++airPosts;
      if (d.model == "flak_pit") ++flak;
    } else if (d.deploysTo >= 0) {
      mcvList.push_back(reg.handle(e));
    } else if (d.capacity > 0) {
      ++trucks;
    }
  }
  auto typeByRole = [&](const char* role) {
    for (int t = 0; t < static_cast<int>(types.size()); ++t)
      if (types.get(t).faction == faction && types.get(t).role == role && !types.get(t).builtAt.empty()) return t;
    return -1;
  };
  auto typeOf = [&](const char* model) {
    for (int t = 0; t < static_cast<int>(types.size()); ++t)
      if (types.get(t).faction == faction && types.get(t).model == model) return t;
    return -1;
  };
  auto produce = [&](int type, int amount = 1) {
    if (type < 0 || !sim.canProduce(p, type)) return false;
    Command c;
    c.type = CommandType::Produce;
    c.player = p;
    c.unitType = static_cast<uint16_t>(type);
    c.amount = amount;
    sim.queueInternal(std::move(c));
    return true;
  };

  // Construction trucks: unfold where we have no yard, or drive out to a new
  // site and unfold there.
  if (!mcvList.empty()) {
    if (roleCount[0] == 0 || ai.expandTo.x < 0) {
      Command c;
      c.type = CommandType::Deploy;
      c.player = p;
      c.units = mcvList;
      sim.queueInternal(std::move(c));
    } else {
      for (Entity m : mcvList) {
        const CPosition& mp = reg.get<CPosition>(m);
        if (dist({mp.x, mp.y}, ai.expandTo) < 4 * T) {
          Command c;
          c.type = CommandType::Deploy;
          c.player = p;
          c.units = {m};
          sim.queueInternal(std::move(c));
          ai.expandTo = {-1, -1};
        } else if (reg.get<COrder>(m).type == OrderType::Idle) {
          Command c;
          c.type = CommandType::Move;
          c.player = p;
          c.units = {m};
          c.target = ai.expandTo;
          sim.queueInternal(std::move(c));
        }
      }
    }
  }
  if (roleCount[0] == 0) {
    if (mcvList.empty() && roleCount[4] > 0 && ps.queues[static_cast<size_t>(Queue::Vehicles)].items.empty()) produce(typeOf("mcv"));
    return true;
  }

  // Place anything that is ready.
  for (Queue q : {Queue::Buildings, Queue::Defenses}) {
    const ProductionQueue& pq = ps.queues[static_cast<size_t>(q)];
    if (pq.ready && !pq.items.empty()) {
      const int t = pq.items.front();
      bool placed = false;
      if (q == Queue::Defenses && types.get(t).model == "mg_nest") {
        // MG nests guard our logistics offices first.
        for (uint32_t e : reg.pool<CStructure>().entities()) {
          const CUnit& u = reg.pool<CUnit>().get(e);
          if (u.owner != p || types.get(u.type).role != "office") continue;
          const CPosition& c = reg.pool<CPosition>().get(e);
          if (dist({c.x, c.y}, ai.base) < 22 * T) continue;
          bool guarded = false;
          for (uint32_t o : reg.pool<CStructure>().entities()) {
            const CUnit& ou = reg.pool<CUnit>().get(o);
            if (ou.owner != p || !types.get(ou.type).weapons.size()) continue;
            const CPosition& oc = reg.pool<CPosition>().get(o);
            if (dist({oc.x, oc.y}, {c.x, c.y}) < 7 * T) guarded = true;
          }
          if (guarded) continue;
          const Vec2i want{c.x + ai.toward.x * 4, c.y + ai.toward.y * 4};
          if (placeNear(sim, p, t, want, 6)) {
            placed = true;
            break;
          }
        }
      }
      if (!placed && !placeStructure(sim, p, t, q == Queue::Defenses)) {
        // Nowhere to put it: give it up so the line isn't blocked forever.
        Command c;
        c.type = CommandType::Produce;
        c.player = p;
        c.unitType = static_cast<uint16_t>(t);
        c.amount = -1;
        sim.queueInternal(std::move(c));
      }
    }
  }

  // Next structure: power first whenever we run short, then the build order;
  // more depots as the game goes on.
  const ProductionQueue& bq = ps.queues[static_cast<size_t>(Queue::Buildings)];
  const int minutes = static_cast<int>(sim.tick_ / (TICKS_PER_SECOND * 60));
  if (bq.items.empty()) {
    const int powerType = typeOf("power");
    const int margin = ps.powerMade - ps.powerUsed;
    // The first of whatever it has none of, in this order; then more income
    // as the game goes on (as many as its yards allow), then more production.
    const int post = typeByRole("post"), warehouse = typeByRole("warehouse"), fuel = typeByRole("fuel");
    const bool grow = roleCount[2] < std::min(tune.refineries + minutes / 3, 14);
    std::vector<int> wants;
    if (margin < 30 && powerType >= 0) wants.push_back(powerType);
    if (posts < 1) wants.push_back(post);
    if (roleCount[3] < 1) wants.push_back(typeOf("barracks"));
    if (warehouses < 1) wants.push_back(warehouse);
    if (roleCount[4] < 1) wants.push_back(typeOf("factory"));
    if (fuels < 1 && ps.credits > 800) wants.push_back(fuel);
    // A liaison post for call-ins once the base is up (9.14). Armies keen on
    // support (the doctrine's callIns) want it sooner, and before more income.
    const int keen = doctrineFor(sim, faction, ai.personality).callIns;
    // (Keen armies put it up as soon as the money is there: since 9.20 a busy
    // commander seldom lets supplies pile up to the old mark.)
    const bool airPostDue = airPosts < 1 && roleCount[4] > 0 && minutes >= (ai.difficulty == AiDifficulty::Easy ? 14 : 8) - 2 * std::max(0, keen - 1);
    const bool wantsAirPost = airPostDue && ps.credits > (keen >= 2 ? 700 : 1800 - 200 * keen);
    // Keen armies hold back the army's orders until the money for it is there.
    if (airPostDue && keen >= 2 && !wantsAirPost) saveForAirPost = true;
    if (wantsAirPost && keen >= 2) wants.push_back(typeByRole("airpost"));
    if (grow) {
      // The best earner there is room for.
      wants.push_back(fuel);
      wants.push_back(warehouse);
      wants.push_back(post);
    }
    if (roleCount[3] < tune.barracks && ps.credits > 1200) wants.push_back(typeOf("barracks"));
    if (roleCount[4] < tune.factories && ps.credits > 2500) wants.push_back(typeOf("factory"));
    if (wantsAirPost && keen < 2) wants.push_back(typeByRole("airpost"));
    // Money piling up faster than the lines can spend it: more works and
    // barracks (each further one speeds its line up).
    if (ai.difficulty != AiDifficulty::Easy) {
      if (roleCount[4] < tune.factories + 2 && ps.credits > 5000) wants.push_back(typeOf("factory"));
      if (roleCount[3] < tune.barracks + 1 && ps.credits > 5000) wants.push_back(typeOf("barracks"));
    }
    for (int pick : wants)
      if (pick >= 0 && produce(pick)) break;
  }
  // Supply trucks lost on the road are replaced, one at a time.
  {
    int truckType = -1;
    for (int t = 0; t < static_cast<int>(types.size()) && truckType < 0; ++t)
      if (types.get(t).faction == faction && types.get(t).capacity > 0 && !types.get(t).isStructure()) truckType = t;
    const auto& vq = ps.queues[static_cast<size_t>(Queue::Vehicles)].items;
    const bool queued = truckType >= 0 && std::find(vq.begin(), vq.end(), truckType) != vq.end();
    if (truckType >= 0 && !queued && trucks < offices * 3) produce(truckType);
  }
  // A second (and third) yard further out, once the base is up.
  const int mcvType = typeOf("mcv");
  const auto& vItems = ps.queues[static_cast<size_t>(Queue::Vehicles)].items;
  const bool mcvQueued = std::find(vItems.begin(), vItems.end(), mcvType) != vItems.end();
  if (roleCount[0] < tune.maxYards && roleCount[4] > 0 && roleCount[2] >= 3 && mcvList.empty() && !mcvQueued && minutes >= 6) {
    // Every yard allows more post offices, warehouses and another fuel depot.
    // Somewhere off to a side or behind, well away from the base, not toward the enemy.
    const Vec2i side{-ai.toward.y, ai.toward.x};
    Vec2i best{-1, -1};
    int32_t bestScore = INT32_MIN;
    for (int k = 0; k < 6; ++k) {
      const int sideways = (k % 2 ? 1 : -1) * (k < 4 ? 26 : 16), back = k < 2 ? 0 : k < 4 ? 12 : 24;
      Vec2i c{ai.base.x + side.x * sideways - ai.toward.x * back, ai.base.y + side.y * sideways - ai.toward.y * back};
      if (c.x < 8 * T || c.y < 8 * T || c.x > sim.map_.widthLeptons() - 8 * T || c.y > sim.map_.heightLeptons() - 8 * T) continue;
      c = sim.pathfinder_.nearestReachable(ai.base, c, Locomotor::Wheeled);
      const int32_t d = dist(c, ai.base);
      if (d < 16 * T) continue;
      // Not on top of another yard, ours or anyone's.
      bool crowded = false;
      for (uint32_t e : reg.pool<CStructure>().entities()) {
        if (types.get(reg.pool<CUnit>().get(e).type).role != "yard") continue;
        const CPosition& yc = reg.pool<CPosition>().get(e);
        if (dist({yc.x, yc.y}, c) < 14 * T) crowded = true;
      }
      if (crowded) continue;
      const int32_t score = d - k * T - static_cast<int32_t>(hash32(static_cast<uint32_t>(p) * 31u + static_cast<uint32_t>(k)) % 4) * T;
      if (score > bestScore) {
        bestScore = score;
        best = c;
      }
    }
    if (best.x >= 0 && produce(mcvType)) ai.expandTo = best;
  }
  const ProductionQueue& dq = ps.queues[static_cast<size_t>(Queue::Defenses)];
  const AiDoctrine doc = doctrineFor(sim, faction, ai.personality);
  // A watchtower unlocks the heavy kit (guns, snipers, heavy tanks): a side
  // that lives by its guns puts one up as soon as it has a barracks.
  if (dq.items.empty() && towers == 0 && roleCount[3] > 0 && ps.credits > 300 && (doc.guns > 0 || minutes >= 8))
    produce(typeOf("tower"));
  else if (dq.items.empty() && ps.credits > 700) {
    if (nests < std::min(offices, 6) + (doc.fortify >= 2 ? 2 : 1)) produce(typeOf("mg_nest"));
    else if (bunkers < tune.bunkers) produce(typeOf("bunker"));
    else if (atGuns < tune.atGuns + (doc.fortify >= 3 ? 1 : 0)) produce(typeOf("atgun"));
    else if (towers < tune.towers) produce(typeOf("tower"));
    else if (flak < (minutes >= 10 ? 1 : 0) + (ai.difficulty == AiDifficulty::Hard && minutes >= 16 ? 1 : 0))
      produce(typeOf("flak_pit"));
    else if (guns < (ai.difficulty == AiDifficulty::Hard ? 1 : 0) + (ai.difficulty != AiDifficulty::Easy ? doc.guns : 0) &&
             ps.credits > 2500)
      produce(typeOf("howitzer_pit"));
  }
  // Expansion comes first: while a building, a yard or power is on order, the
  // army holds back new orders so the work isn't starved of supplies.
  return (!bq.items.empty() && !bq.ready) || mcvQueued || saveForAirPost;
}

// Field works across the approach: a trench line for the home guard, wire in
// front of it, tank traps on the way in.
void SkirmishAi::fortify(Simulation& sim, uint8_t p) {
  AiPlayer& ai = players_[p];
  const Tuning& tune = kTuning[static_cast<int>(ai.difficulty)];
  Registry& reg = sim.reg_;
  const UnitTypeRegistry& types = sim.types_;
  std::string faction;
  int trenches = 0, wire = 0, traps = 0, mines = 0, holes = 0;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner != p) continue;
    const UnitTypeDef& d = types.get(u.type);
    if (faction.empty()) faction = d.faction;
    trenches += d.model == "trench" && !d.hiddenWork();
    holes += d.hiddenWork();
    wire += d.model == "wire";
    traps += d.model == "traps";
    mines += d.isMine();
  }
  const AiDoctrine doc = doctrineFor(sim, faction, ai.personality);
  if (doc.fortify == 0 || tune.trenchPieces == 0 || sim.players_[p].credits < 60) return;  // field works are cheap
  auto typeOf = [&](const char* model) {
    for (int t = 0; t < static_cast<int>(types.size()); ++t)
      if (types.get(t).faction == faction && types.get(t).model == model) return t;
    return -1;
  };
  const Vec2i side{-ai.toward.y, ai.toward.x};
  // A line `n` pieces long across the approach, `ahead` tiles out.
  auto line = [&](const char* model, int ahead, int n, int gap, int type = -1) {
    const int t = type >= 0 ? type : typeOf(model);
    if (t < 0 || !sim.canProduce(p, t)) return false;
    Command c;
    c.type = CommandType::PlaceWalls;
    c.player = p;
    c.unitType = static_cast<uint16_t>(t);
    for (int i = -n / 2; i <= n / 2; ++i) {
      if (gap > 0 && std::abs(i) < gap) continue;  // a way through
      const Vec2i at{ai.base.x + ai.toward.x * ahead + side.x * i, ai.base.y + ai.toward.y * ahead + side.y * i};
      const Vec2i o = sim.footprintOrigin(t, at);
      if (!sim.canPlace(t, o) || !sim.inBuildRange(p, t, o)) continue;  // (out of range would be refused)
      c.spawns.push_back({static_cast<uint16_t>(t), p, {o.x * 256 + 128, o.y * 256 + 128}, 0, -1});
    }
    if (c.spawns.empty()) return false;  // already built (or no room): on to the next line
    sim.queueInternal(std::move(c));
    return true;
  };
  const int pieces = tune.trenchPieces + (doc.fortify >= 3 ? 4 : 0);
  int trenchType = -1, holeType = -1;
  for (int t = 0; t < static_cast<int>(types.size()); ++t)
    if (types.get(t).faction == faction && types.get(t).model == "trench") {
      if (types.get(t).hiddenWork()) {
        if (holeType < 0) holeType = t;
      } else if (trenchType < 0) {
        trenchType = t;
      }
    }
  if (trenches < pieces && trenchType >= 0 && line("", 11, pieces + 1, 0, trenchType)) return;
  // Spider holes (9.18) just behind the line, either side of the way through it: the tunnels join them.
  if (holeType >= 0 && holes < 6 && line("", 9, 10, 2, holeType)) return;
  if (doc.fortify >= 2 && wire < pieces && line("wire", 13, pieces + 4, 3)) return;
  if (doc.fortify >= 3 && traps < 6 && line("traps", 15, 12, 4)) return;
  // Anti-tank mines across the way in, beyond the wire (9.15): not on easy.
  if (doc.fortify >= 2 && mines < 6 && ai.difficulty != AiDifficulty::Easy) {
    int atMine = -1;
    for (int t = 0; t < static_cast<int>(types.size()) && atMine < 0; ++t)
      if (types.get(t).faction == faction && types.get(t).isMine() && types.get(t).mineAgainst == 1) atMine = t;
    if (atMine >= 0) line("", 18, 10, 3, atMine);
  }
}

void SkirmishAi::manageArmy(Simulation& sim, uint8_t p, bool saving) {
  AiPlayer& ai = players_[p];
  const Tuning& tune = kTuning[static_cast<int>(ai.difficulty)];
  Registry& reg = sim.reg_;
  const PlayerState& ps = sim.players_[p];
  const UnitTypeRegistry& types = sim.types_;

  std::string faction;
  std::vector<Entity> army, producers;
  int engineers = 0;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner != p) continue;
    const UnitTypeDef& d = types.get(u.type);
    if (faction.empty()) faction = d.faction;
    if (reg.pool<CProducer>().has(e)) producers.push_back(reg.handle(e));
    if (!sim.aiMayCommand(e)) continue;  // a script's set piece: not ours to command
    if (d.repair > 0) ++engineers;
    if (d.isStructure() || d.capacity > 0 || d.deploysTo >= 0 || d.weapons.empty()) continue;
    army.push_back(reg.handle(e));
  }
  const AiDoctrine doc = doctrineFor(sim, faction, ai.personality);
  auto modelOf = [&](Entity e) -> const std::string& { return types.get(reg.get<CUnit>(e).type).model; };
  auto isInfantry = [&](Entity e) { return types.get(reg.get<CUnit>(e).type).infantry(); };
  auto strength = [&](const std::vector<Entity>& units) {
    int32_t s = 0;
    for (Entity e : units) s += isInfantry(e) ? 1 : 4;
    return s;
  };
  auto order = [&](CommandType type, const std::vector<Entity>& units, Vec2i target, Formation f = Formation::Box) {
    if (units.empty()) return;
    Command c;
    c.type = type;
    c.player = p;
    c.units = units;
    c.target = target;
    c.formation = f;
    sim.queueInternal(std::move(c));
  };
  auto bind = [&](const std::vector<Entity>& units) {
    if (units.size() < 5) return;
    Command c;
    c.type = CommandType::BindGroup;
    c.player = p;
    c.units = units;
    sim.queueInternal(std::move(c));
  };
  // A big force is bound as several battle groups of about sixty, vehicles
  // and men shared out among them: big enough for a company's firepower,
  // small enough to march and fight as one body. Each takes a stretch of the
  // front (they are dealt out from one flank to the other).
  const Vec2i across{-ai.toward.y, ai.toward.x};
  auto bindGroups = [&](const std::vector<Entity>& units) {
    const size_t k = (units.size() + 59) / 60;
    if (k <= 1) {
      bind(units);
      return;
    }
    std::vector<Entity> men, vehicles;
    for (Entity e : units) (isInfantry(e) ? men : vehicles).push_back(e);
    auto byFlank = [&](Entity a, Entity b) {
      const CPosition& pa = reg.get<CPosition>(a);
      const CPosition& pb = reg.get<CPosition>(b);
      const int64_t da = static_cast<int64_t>(pa.x) * across.x + static_cast<int64_t>(pa.y) * across.y;
      const int64_t db = static_cast<int64_t>(pb.x) * across.x + static_cast<int64_t>(pb.y) * across.y;
      return da != db ? da < db : a.index < b.index;
    };
    std::sort(men.begin(), men.end(), byFlank);
    std::sort(vehicles.begin(), vehicles.end(), byFlank);
    for (size_t i = 0; i < k; ++i) {
      std::vector<Entity> group(men.begin() + static_cast<ptrdiff_t>(i * men.size() / k), men.begin() + static_cast<ptrdiff_t>((i + 1) * men.size() / k));
      group.insert(group.end(), vehicles.begin() + static_cast<ptrdiff_t>(i * vehicles.size() / k),
                   vehicles.begin() + static_cast<ptrdiff_t>((i + 1) * vehicles.size() / k));
      bind(group);
    }
  };
  // Keeps a force bound: once `percent` of it stands outside a proper unit
  // (new arrivals, men still in the fireteams they formed by themselves,
  // vehicles on their own) it is bound again - the whole of it afresh, or
  // only those outside (a force on the march keeps the units it has).
  const bool bindNow = sim.tick_ % (TICKS_PER_SECOND * 8) < tune.thinkTicks;
  auto keepBound = [&](const std::vector<Entity>& units, int percent, bool afresh) {
    if (!bindNow || units.size() < 5) return;
    std::vector<Entity> loose;
    for (Entity e : units) {
      const CGroup* g = sim.groupOf(e);
      if (!g || (!g->combined && g->echelon <= Echelon::Fireteam)) loose.push_back(e);
    }
    if (loose.empty() || static_cast<int>(loose.size()) * 100 < static_cast<int>(units.size()) * percent) return;
    // Would binding make a squad or a battle group of them?
    const std::vector<Entity>& set = afresh ? units : loose;
    int men = 0, vehicles = 0;
    for (Entity e : set) (isInfantry(e) ? men : vehicles) += 1;
    const bool worth = men >= Simulation::echelonSize(false, Echelon::Squad) ||
                       (vehicles > 0 && vehicles + (men + 3) / 4 >= Simulation::echelonSize(true, Echelon::Platoon));
    if (worth) bindGroups(set);
  };
  // --- Production, to the side's doctrine --------------------------------------
  if (ps.credits > tune.reserve && allowed(p, kAiTrain)) {
    std::vector<int> infantry, vehicles;
    for (int t = 0; t < static_cast<int>(types.size()); ++t) {
      const UnitTypeDef& d = types.get(t);
      if (d.faction != faction || d.weapons.empty() || d.isStructure() || !sim.canProduce(p, t)) continue;
      (d.category == UnitCategory::Infantry ? infantry : vehicles).push_back(t);
    }
    const ProductionQueue& iq = ps.queues[static_cast<size_t>(Queue::Infantry)];
    const ProductionQueue& vq = ps.queues[static_cast<size_t>(Queue::Vehicles)];
    // Short of raiders: favour the fast vehicles for a while.
    int fastCount = 0;
    for (Entity e : army) fastCount += fast(types.get(reg.get<CUnit>(e).type));
    const int fastBoost = fastCount < doc.raidSize ? 3 : 1;
    // The personality's taste (9.20): more tanks for a blitz, guns for the
    // artillery school, cheap men for the infantry school, boats where the
    // way to the enemy is over water.
    bool amphibious = false;
    for (const AiFront& f : ai.fronts) amphibious = amphibious || f.amphibious;
    // Armies that live by their guns (the doctrine's guns) get a battery out first.
    int gunsOut = 0;
    for (Entity e : army) gunsOut += aiKindOf(types.get(reg.get<CUnit>(e).type), sim.weapons_) == 3;
    auto weightOf = [&](int t) {
      const UnitTypeDef& d = types.get(t);
      int32_t w = std::max(0, d.aiWeight) * doc.weightFor(d.id, d.model) * (fast(d) ? fastBoost : 1) * 100;
      switch (aiKindOf(d, sim.weapons_)) {
        case 0: w = w * aiTraitProduction(ai.personality, 0) / 100; break;
        case 1: w = w * aiTraitProduction(ai.personality, 1) / 100; break;
        case 2: w = w * aiTraitProduction(ai.personality, 2) / 100; break;
        case 3: w = w * aiTraitProduction(ai.personality, 3) / 100 * (doc.guns > 0 && gunsOut == 0 ? 4 : 1); break;
        case 4: w = w * aiTraitProduction(ai.personality, 4) / 100; break;
        case 5: w = amphibious ? w * 4 : w / 4; break;
        default: break;
      }
      // The infantry school likes them cheap.
      if (ai.personality == AiPersonality::Infantry && d.infantry() && d.cost > 0) w = w * 3 / 2 * 200 / std::max(100, d.cost);
      return w;
    };
    auto weighted = [&](const std::vector<int>& list, uint32_t salt) {
      int32_t total = 0;
      for (int t : list) total += weightOf(t);
      if (total <= 0) return -1;
      int32_t r = static_cast<int32_t>(hash32(sim.tick_ * 2654435761u + p * 97u + salt) % static_cast<uint32_t>(total));
      for (int t : list) {
        r -= weightOf(t);
        if (r < 0) return t;
      }
      return list.back();
    };
    const bool wantInfantry = static_cast<int>(hash32(sim.tick_ * 7919u + p) % 100) < doc.infantryShare;
    auto produce = [&](int t, int amount) {
      Command c;
      c.type = CommandType::Produce;
      c.player = p;
      c.unitType = static_cast<uint16_t>(t);
      c.amount = amount;
      sim.queueInternal(std::move(c));
    };
    if (!infantry.empty() && iq.items.size() < (saving ? 3u : wantInfantry ? 15u : 5u)) {
      const int t = weighted(infantry, 1);
      if (t >= 0) produce(t, types.get(t).model == "levy" ? 10 : 5);  // infantry come as fireteams, levies in crowds
    }
    // Always one scout car to keep watch out in front (never on easy: it fights blind).
    int scouts = 0, scoutType = -1;
    for (Entity e : army) scouts += types.get(reg.get<CUnit>(e).type).scout;
    for (int t : vehicles)
      if (types.get(t).scout) scoutType = t;
    if (ai.difficulty != AiDifficulty::Easy && scouts == 0 && scoutType >= 0 && sim.tick_ > TICKS_PER_SECOND * 90 &&
        std::find(vq.items.begin(), vq.items.end(), scoutType) == vq.items.end())
      produce(scoutType, 1);
    // With money piling up the works are kept busy; otherwise an order or two ahead.
    const size_t ahead = ps.credits > 4000 ? 4u : wantInfantry ? 1u : 3u;
    if (!vehicles.empty() && !saving && vq.items.size() < ahead) {
      const int t = weighted(vehicles, 2);
      if (t >= 0) produce(t, 1);
    }
    if (engineers < tune.engineers && iq.items.empty())
      for (int t = 0; t < static_cast<int>(types.size()); ++t) {
        const UnitTypeDef& d = types.get(t);
        if (d.faction == faction && d.repair > 0 && sim.canProduce(p, t)) {
          produce(t, 1);
          break;
        }
      }
  }
  // New troops gather at the staging point.
  for (Entity e : producers) {
    const CProducer& pr = reg.get<CProducer>(e);
    if (!pr.hasRally || dist(pr.rally, ai.staging) > 512) {
      Command c;
      c.type = CommandType::SetRally;
      c.player = p;
      c.units = {e};
      c.target = ai.staging;
      sim.queueInternal(std::move(c));
    }
  }

  // --- Who is where ----------------------------------------------------------------
  auto alive = [&](Entity e) { return reg.alive(e) && reg.has<CUnit>(e) && reg.get<CUnit>(e).owner == p; };
  std::erase_if(ai.wave, [&](Entity e) { return !alive(e); });
  std::erase_if(ai.raiders, [&](Entity e) { return !alive(e); });
  std::erase_if(ai.guard, [&](Entity e) { return !alive(e); });
  std::erase_if(ai.capture, [&](Entity e) { return !alive(e); });
  if (!alive(ai.scout)) ai.scout = kNullEntity;
  auto in = [](const std::vector<Entity>& v, Entity e) { return std::find(v.begin(), v.end(), e) != v.end(); };

  // Damaged vehicles head home for repairs (engineers patch them up there).
  std::vector<Entity> limping;
  for (Entity e : army) {
    if (isInfantry(e) || !allowed(p, kAiRepair) || !ai.hasBase) continue;
    const CUnit& u = reg.get<CUnit>(e);
    if (u.health * 100 < types.get(u.type).maxHealth * 35 && dist({reg.get<CPosition>(e).x, reg.get<CPosition>(e).y}, ai.base) > 10 * T) {
      limping.push_back(e);
      std::erase(ai.wave, e);
      for (AiTaskGroup& g : ai.groups) std::erase(g.units, e);
      std::erase(ai.raiders, e);
      std::erase(ai.capture, e);
    }
  }
  if (!limping.empty() && sim.tick_ % (TICKS_PER_SECOND * 6) < tune.thinkTicks) order(CommandType::Move, limping, ai.base);

  std::vector<Entity> home;
  for (Entity e : army)
    if (!in(ai.wave, e) && !in(ai.raiders, e) && !in(ai.guard, e) && !in(ai.capture, e) && !in(limping, e) && e != ai.scout) home.push_back(e);

  // The home guard: infantry kept back to man the base's trenches and bunkers
  // (a force without a base - a mission's - has no home to guard).
  if (!ai.hasBase) {
    for (Entity e : ai.guard) home.push_back(e);
    ai.guard.clear();
  }
  for (Entity e : home)
    if (ai.hasBase && static_cast<int>(ai.guard.size()) < tune.guard * (2 + std::min(doc.fortify, 2)) / 4 && isInfantry(e) && modelOf(e) != "sniper") ai.guard.push_back(e);
  std::erase_if(home, [&](Entity e) { return in(ai.guard, e); });
  keepBound(ai.guard, 30, true);  // the home guard is a unit too
  {
    // Idle guards go into the nearest trench or bunker with room.
    std::vector<Entity> idle;
    for (Entity e : ai.guard)
      if (!reg.has<CGarrisoned>(e) && reg.get<COrder>(e).type == OrderType::Idle) idle.push_back(e);
    if (!idle.empty()) {
      Entity best;
      int32_t bestD = INT32_MAX;
      for (uint32_t s : reg.pool<CStructure>().entities()) {
        const CUnit& su = reg.pool<CUnit>().get(s);
        if (su.owner != p) continue;
        const UnitTypeDef& sd = types.get(su.type);
        if (sd.garrison <= 0) continue;
        const CGarrison* g = reg.pool<CGarrison>().tryGet(s);
        if (g && static_cast<int32_t>(g->occupants.size()) >= sim.garrisonRoom(reg.handle(s))) continue;
        const CPosition& sp = reg.pool<CPosition>().get(s);
        const int32_t d = dist({sp.x, sp.y}, ai.staging);
        if (d < bestD && dist({sp.x, sp.y}, ai.base) < 24 * T) {
          bestD = d;
          best = reg.handle(s);
        }
      }
      if (best.valid()) {
        Command c;
        c.type = CommandType::Occupy;
        c.player = p;
        c.units = idle;
        c.targetUnit = best;
        sim.queueInternal(std::move(c));
      }
    }
  }

  // --- Defence: enemies near any of our structures ---------------------------------
  Vec2i threat{-1, -1};
  int threatSize = 0;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || types.get(u.type).isStructure()) continue;
    const CPosition& c = reg.pool<CPosition>().get(e);
    if (!sim.unitVisibleTo(p, e)) continue;
    if (dist({c.x, c.y}, ai.base) < 20 * T || (ai.order == 2 && dist({c.x, c.y}, ai.orderAt) < 16 * T)) {
      if (threat.x < 0) threat = {c.x, c.y};
      threatSize += types.get(u.type).infantry() ? 1 : 4;
    }
  }
  if (threat.x >= 0) {
    std::vector<Entity> responders;
    for (Entity e : home)
      if (reg.get<COrder>(e).type == OrderType::Idle || reg.get<COrder>(e).type == OrderType::Move) responders.push_back(e);
    // (A real attack on the base brings the reserve and the holding fronts'
    // armour home: the commander sees to that.)
    order(CommandType::AttackMove, responders, threat);
  }

  // --- The scout: one reconnaissance vehicle out in front, from watch point to watch point
  // It stands and watches (and so falls back by itself when the enemy comes
  // close); what it sees, the guns can shoot at.
  if (ai.difficulty != AiDifficulty::Easy && allowed(p, kAiScout)) {
    if (!ai.scout.valid())
      for (Entity e : home)
        if (types.get(reg.get<CUnit>(e).type).scout) {
          ai.scout = e;
          ai.scoutTick = 0;
          break;
        }
    if (ai.scout.valid()) {
      std::erase(home, ai.scout);
      const bool standing = reg.get<COrder>(ai.scout).type == OrderType::Idle;
      const bool due = ai.scoutTick == 0 || (standing && sim.tick_ >= ai.scoutTick + TICKS_PER_SECOND * 75);
      if (due && !in(limping, ai.scout) && ai.enemyAt.x >= 0) {
        // Its posts: halfway to the main enemy; the nearest logistics point
        // that isn't ours; out on either flank of the way there.
        const Vec2i side{-ai.toward.y, ai.toward.x};
        const Vec2i half{ai.base.x + (ai.enemyAt.x - ai.base.x) * 55 / 100, ai.base.y + (ai.enemyAt.y - ai.base.y) * 55 / 100};
        ai.scoutPost = static_cast<uint8_t>((ai.scoutPost + 1) % 4);
        Vec2i post = half;
        if (ai.scoutPost == 1) {
          int32_t bestD = INT32_MAX;
          for (size_t i = 0; i < sim.map_.supplyPoints.size(); ++i) {
            const Entity office = sim.officeOn(static_cast<int>(i));
            if (office.valid() && sim.allied(reg.get<CUnit>(office).owner, p)) continue;
            const Vec2i c{sim.map_.supplyPoints[i].x * T + 128, sim.map_.supplyPoints[i].y * T + 128};
            if (dist(c, ai.base) < bestD) {
              bestD = dist(c, ai.base);
              post = {c.x - ai.toward.x * 5, c.y - ai.toward.y * 5};  // short of it, looking on
            }
          }
        } else if (ai.scoutPost >= 2) {
          const int sgn = ai.scoutPost == 2 ? 1 : -1;
          post = {half.x + side.x * sgn * 18, half.y + side.y * sgn * 18};
        }
        // With fronts (9.20): out along each in turn, to see what comes down it.
        if (!ai.fronts.empty() && ai.scoutPost != 1) {
          const AiFront& f = ai.fronts[(ai.scoutPost + sim.tick_ / (TICKS_PER_SECOND * 75)) % ai.fronts.size()];
          if (!f.route.empty()) post = f.route[f.route.size() * (ai.scoutPost == 0 ? 45 : 55) / 100];
        }
        post.x = std::clamp(post.x, 3 * T, sim.map_.widthLeptons() - 3 * T);
        post.y = std::clamp(post.y, 3 * T, sim.map_.heightLeptons() - 3 * T);
        post = sim.pathfinder_.nearestReachable(ai.base, post, Locomotor::Wheeled);
        order(CommandType::Move, {ai.scout}, post);
        ai.scoutTick = sim.tick_;
      }
    }
  }

  // --- Logistics points: a party goes out to take the nearest free one ----------------
  {
    const int minutes = static_cast<int>(sim.tick_ / (TICKS_PER_SECOND * 60));
    const int32_t reach = (45 + minutes * 10) * T;
    Vec2i want{-1, -1};
    int32_t bestD = INT32_MAX;
    bool atTarget = false;
    for (size_t i = 0; i < sim.map_.supplyPoints.size(); ++i) {
      if (sim.officeOn(static_cast<int>(i)).valid()) continue;  // taken (an enemy's office is the raiders' business)
      const Vec2i c{sim.map_.supplyPoints[i].x * T + 128, sim.map_.supplyPoints[i].y * T + 128};
      const int32_t d = dist(c, ai.base);
      if (c == ai.captureTarget) atTarget = true;
      if (d < bestD && d <= reach) {
        bestD = d;
        want = c;
      }
    }
    const int partySize = ai.difficulty == AiDifficulty::Easy ? 4 : 6;
    if (!ai.capture.empty()) {
      if (strength(ai.capture) < 2) {
        // Too few left to hold anything: back into the pool; try again later.
        ai.capture.clear();
        ai.captureTarget = {-1, -1};
        ai.captureReady = sim.tick_ + TICKS_PER_SECOND * 60;
      } else if (!atTarget) {
        // Taken (by us or someone else): on to the next, or home.
        ai.captureTarget = want;
        if (want.x >= 0) order(CommandType::AttackMove, ai.capture, want, Formation::Column);
        else {
          order(CommandType::Move, ai.capture, ai.staging);
          ai.capture.clear();
          ai.captureReady = sim.tick_ + TICKS_PER_SECOND * 30;
        }
      } else {
        // On the way or standing on it; anyone who stopped short goes on.
        std::vector<Entity> idle;
        for (Entity e : ai.capture) {
          const CPosition& c = reg.get<CPosition>(e);
          if (reg.get<COrder>(e).type == OrderType::Idle && dist({c.x, c.y}, ai.captureTarget) > 2 * T) idle.push_back(e);
        }
        if (!idle.empty() && sim.tick_ % (TICKS_PER_SECOND * 4) < tune.thinkTicks) order(CommandType::AttackMove, idle, ai.captureTarget, Formation::Column);
      }
    } else if (want.x >= 0 && sim.tick_ >= ai.captureReady && threat.x < 0 && allowed(p, kAiCapture) &&
               (ai.difficulty != AiDifficulty::Easy || minutes >= 4)) {
      std::vector<Entity> pick;
      for (Entity e : home)
        if (isInfantry(e) && modelOf(e) != "sniper" && static_cast<int>(pick.size()) < partySize &&
            (reg.get<COrder>(e).type == OrderType::Idle || reg.get<COrder>(e).type == OrderType::Move))
          pick.push_back(e);
      if (static_cast<int>(pick.size()) >= partySize - 1) {
        // A half-track or light tank goes along if one is to hand.
        for (Entity e : home)
          if (!isInfantry(e) && (modelOf(e) == "halftrack" || modelOf(e) == "light_tank")) {
            pick.push_back(e);
            break;
          }
        ai.capture = pick;
        ai.captureTarget = want;
        bind(pick);
        order(CommandType::AttackMove, pick, want, Formation::Column);
        std::erase_if(home, [&](Entity e) { return in(ai.capture, e); });
      }
    }
  }

  // --- The rest: the theatre commander (9.20) -------------------------------------------
  // With more than one enemy the raiders leave the main enemy to the fronts
  // and take the others in turn, a different one each time they set out.
  {
    std::vector<uint8_t> foes;  // every hostile side still standing
    for (uint32_t e : reg.pool<CUnit>().entities()) {
      const CUnit& u = reg.pool<CUnit>().get(e);
      if (u.owner >= MAX_PLAYERS || sim.allied(u.owner, p) || types.get(u.type).category == UnitCategory::Fortification) continue;
      if (std::find(foes.begin(), foes.end(), u.owner) == foes.end()) foes.push_back(u.owner);
    }
    std::sort(foes.begin(), foes.end());
    std::vector<uint8_t> others;
    for (uint8_t q : foes)
      if (q != ai.mainEnemy) others.push_back(q);
    bool raiding = false;
    for (const AiTaskGroup& g : ai.groups) raiding = raiding || g.kind == TaskKind::Raid;
    if (!raiding || std::find(foes.begin(), foes.end(), ai.raidEnemy) == foes.end())
      ai.raidEnemy = others.empty() ? ai.mainEnemy : others[ai.raids % others.size()];
  }
  command(sim, p, home, threat, threatSize);
}

void SkirmishAi::setOrder(uint8_t p, uint8_t order, Vec2i at) {
  if (p >= 8) return;
  AiPlayer& a = players_[p];
  a.order = order;
  a.orderAt = order ? at : Vec2i{-1, -1};
  a.orderFresh = order == 1;
  a.waveTarget = {-1, -1};  // the main force picks its target afresh
  a.waveTargetUnit = kNullEntity;
  if (order == 1) a.flank = {-1, -1};
}

void SkirmishAi::setBehaviour(uint8_t p, int bit, bool allowed) {
  if (p >= 8 || bit < 0 || bit >= 8) return;
  if (allowed) players_[p].disabled = static_cast<uint8_t>(players_[p].disabled & ~(1u << bit));
  else players_[p].disabled = static_cast<uint8_t>(players_[p].disabled | (1u << bit));
}

void SkirmishAi::setWaveScale(uint8_t p, int16_t percent) {
  if (p < 8) players_[p].waveScale = percent;
}

void SkirmishAi::clearOrders() {
  for (AiPlayer& a : players_) {
    a.order = 0;
    a.orderAt = {-1, -1};
    a.disabled = 0;
    a.waveScale = 0;
    a.orderFresh = 0;
  }
}

void SkirmishAi::saveOrders(ByteWriter& w) const {
  for (const AiPlayer& a : players_) {
    w.u8(a.order);
    w.pod(a.orderAt);
    w.u8(a.disabled);
    w.u16(static_cast<uint16_t>(a.waveScale));
    w.u8(a.orderFresh);
  }
}

bool SkirmishAi::loadOrders(ByteReader& r) {
  for (AiPlayer& a : players_) {
    a.order = r.u8();
    a.orderAt = r.pod<Vec2i>();
    a.disabled = r.u8();
    a.waveScale = static_cast<int16_t>(r.u16());
    a.orderFresh = r.u8();
  }
  return r.ok();
}

void SkirmishAi::save(ByteWriter& w) const {
  for (const AiPlayer& a : players_) {
    w.u8(a.enabled ? 1 : 0);
    w.u8(static_cast<uint8_t>(a.difficulty));
    w.u32(a.nextThink);
    w.pod(a.base);
    w.pod(a.staging);
    w.pod(a.toward);
    w.u32(a.waves);
    w.u32(a.lastWaveTick);
    w.podVector(a.wave);
    w.pod(a.waveTarget);
    w.pod(a.waveTargetUnit);
    w.u8(a.phase);
    w.u32(a.phaseTick);
    w.u32(static_cast<uint32_t>(a.launchStrength));
    w.pod(a.flank);
    w.pod(a.forward);
    w.podVector(a.raiders);
    w.pod(a.raidTarget);
    w.u32(a.raidReady);
    w.podVector(a.guard);
    w.u32(a.lastFortify);
    w.pod(a.expandTo);
    w.podVector(a.capture);
    w.pod(a.captureTarget);
    w.u32(a.captureReady);
    w.u8(a.mainEnemy);
    w.u8(a.raidEnemy);
    w.u32(a.raids);
    w.pod(a.scout);
    w.u8(a.scoutPost);
    w.u32(a.scoutTick);
  }
}

bool SkirmishAi::load(ByteReader& r, int version) {
  for (AiPlayer& a : players_) {
    a = AiPlayer{};
    a.enabled = r.u8() != 0;
    a.difficulty = static_cast<AiDifficulty>(std::min<uint8_t>(r.u8(), 2));
    a.nextThink = r.u32();
    a.base = r.pod<Vec2i>();
    a.staging = r.pod<Vec2i>();
    a.toward = r.pod<Vec2i>();
    a.waves = r.u32();
    a.lastWaveTick = r.u32();
    a.wave = r.podVector<Entity>();
    a.waveTarget = r.pod<Vec2i>();
    a.waveTargetUnit = r.pod<Entity>();
    if (version >= 3) {
      a.phase = r.u8();
      a.phaseTick = r.u32();
      a.launchStrength = static_cast<int32_t>(r.u32());
      a.flank = r.pod<Vec2i>();
      a.forward = r.pod<Vec2i>();
      a.raiders = r.podVector<Entity>();
      a.raidTarget = r.pod<Vec2i>();
      a.raidReady = r.u32();
      a.guard = r.podVector<Entity>();
      a.lastFortify = r.u32();
      a.expandTo = r.pod<Vec2i>();
      if (version >= 6) {
        a.capture = r.podVector<Entity>();
        a.captureTarget = r.pod<Vec2i>();
        a.captureReady = r.u32();
      }
      if (version >= 7) {
        a.mainEnemy = r.u8();
        a.raidEnemy = r.u8();
        a.raids = r.u32();
        a.scout = r.pod<Entity>();
        a.scoutPost = r.u8();
        a.scoutTick = r.u32();
      }
    } else if (!a.wave.empty()) {
      a.phase = 1;
    }
  }
  return r.ok();
}

}  // namespace pioneer
