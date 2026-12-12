// Unit balance (Milestone 9.20): computer-against-computer games between the
// armies, played both ways round so the ground favours neither, must stay in
// a band - no army so much stronger than another that it crushes it while
// the other merely holds. Measured like the bench: each side's share of what
// is left standing plus what it destroyed, in supplies. The pairs are the
// strongest and weakest in the full benches (docs/design/BALANCE.md), so a
// change that tips the balance far shows here first.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>

#include "pioneer/map/map.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
constexpr int T = 256;
struct Rules {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  Rules() {
    std::string err;
    const std::string dir = LEGION_RULES_DIR;
    REQUIRE(weapons.loadFile(dir + "weapons.json", err));
    REQUIRE(types.loadFile(dir + "units.json", err));
    REQUIRE(types.loadFile(dir + "buildings.json", err));
    REQUIRE(types.loadFactionsFile(dir + "factions.json", err));
    REQUIRE(types.resolveWeapons(weapons, err));
    REQUIRE(types.resolveLinks(err));
  }
  int t(const std::string& id) const { return types.find(id); }
};

void place(Simulation& sim, int type, uint8_t owner, Vec2i at) {
  if (type < 0) return;
  for (int r = 0; r < 12; ++r)
    for (int dy = -r; dy <= r; ++dy)
      for (int dx = -r; dx <= r; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
        const Vec2i p{at.x + dx * T, at.y + dy * T};
        if (!sim.canPlace(type, sim.footprintOrigin(type, p))) continue;
        Command c;
        c.type = CommandType::SpawnList;
        c.spawns = {{static_cast<uint16_t>(type), owner, p, 0, -1}};
        sim.queue(c);
        sim.tick();
        return;
      }
}

// What each side ended with, plus what it destroyed (supplies' worth).
struct Score {
  int64_t worth[2] = {}, lost[2] = {};
  double share(int p) const {
    const double a = static_cast<double>(worth[p] + lost[1 - p]), b = static_cast<double>(worth[1 - p] + lost[p]);
    return a / std::max(1.0, a + b);
  }
};

Score play(const Rules& R, const std::string& a, const std::string& b, uint64_t seed, int minutes) {
  Map map(112, 112);
  map.generateCountryside(seed);
  Simulation sim(map, R.types, R.weapons, static_cast<uint64_t>(seed));
  const std::string f[2] = {a, b};
  const Vec2i home[2] = {{20 * T, 56 * T}, {92 * T, 56 * T}};
  for (int p = 0; p < 2; ++p) {
    const Vec2i h = home[p];
    const int s = p ? -1 : 1;
    place(sim, R.t(f[p] + "_yard"), static_cast<uint8_t>(p), h);
    place(sim, R.t(f[p] + "_power"), static_cast<uint8_t>(p), {h.x - s * 5 * T, h.y - 4 * T});
    place(sim, R.t(f[p] + "_post"), static_cast<uint8_t>(p), {h.x - s * 5 * T, h.y + 3 * T});
    place(sim, R.t(f[p] + "_warehouse"), static_cast<uint8_t>(p), {h.x - s * 1 * T, h.y + 7 * T});
    place(sim, R.t(f[p] + "_barracks"), static_cast<uint8_t>(p), {h.x + s * 5 * T, h.y + 3 * T});
    place(sim, R.t(f[p] + "_factory"), static_cast<uint8_t>(p), {h.x - s * 2 * T, h.y - 8 * T});
    Command c;
    c.type = CommandType::SetCredits;
    c.player = static_cast<uint8_t>(p);
    c.amount = 8000;
    sim.queue(c);
    Command ai;
    ai.type = CommandType::SetController;
    ai.player = static_cast<uint8_t>(p);
    ai.amount = 1;
    ai.radius = 1;  // combined arms: the armies, not the personalities
    sim.queue(ai);
  }
  sim.tick();
  Score sc;
  for (int i = 0; i < minutes * 60 * TICKS_PER_SECOND; ++i) {
    sim.tick();
    for (const SimEvent& ev : sim.events())
      if (ev.type == EventType::UnitDied && ev.owner < 2 && R.types.get(ev.unitType).category != UnitCategory::Fortification)
        sc.lost[ev.owner] += R.types.get(ev.unitType).cost;
  }
  for (uint32_t e : sim.registry().pool<CUnit>().entities()) {
    const CUnit& u = sim.registry().pool<CUnit>().get(e);
    if (u.owner < 2 && R.types.get(u.type).category != UnitCategory::Fortification) sc.worth[u.owner] += R.types.get(u.type).cost;
  }
  return sc;
}
}  // namespace

TEST_CASE("balance: the strongest and weakest armies stay in a band against each other") {
  Rules R;
  // The strongest against the weakest of the benches.
  const std::pair<std::string, std::string> pairs[] = {{"usa", "ger"}, {"usa", "jpn"}, {"cw", "ger"}, {"gbr", "jpn"}};
  for (const auto& [a, b] : pairs) {
    // Over three maps, each side starting from both ends: one map alone measured mostly the ground between
    // the bases (9.28: grading the river banks moved every pairing by 0.1-0.2 on the single map it used).
    double share = 0;
    for (uint64_t seed : {1944ull, 1945ull, 1946ull}) {
      const Score one = play(R, a, b, seed, 14), other = play(R, b, a, seed, 14);
      MESSAGE(a << " v " << b << " on " << seed << ": " << (one.share(0) + other.share(1)) / 2);
      share += (one.share(0) + other.share(1)) / 6;
    }
    INFO(a << " v " << b << ": " << share);
    MESSAGE(a << " v " << b << ": " << share);
    CHECK(share > 0.3);
    CHECK(share < 0.7);
  }
}
