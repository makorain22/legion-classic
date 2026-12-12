// 9.29: railways and trains. A line's track is laid in pieces along it (crossings over roads, spans over water,
// buffer stops at its ends), saved with the map; trains run along it, stop at the buffers or leave the map,
// stop with their engine gone, derail when a car is destroyed at speed; scripts send and stop them.
#include <doctest/doctest.h>

#include "pioneer/core/bytes.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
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
};
int count(const Map& m, PropKind k) {
  int n = 0;
  for (const Prop& p : m.props()) n += p.kind == k;
  return n;
}
void run(Simulation& sim, int seconds) {
  for (int i = 0; i < seconds * TICKS_PER_SECOND; ++i) sim.tick();
}
}  // namespace

TEST_CASE("railways: the track is laid along the line, saved with the map, cut by the eraser") {
  Map m(64, 64, 300);
  Railway r;
  r.pts = {{5.5f, 10.5f}, {30.5f, 10.5f}, {50.5f, 30.5f}};
  m.railways.push_back(r);
  m.rebuildRailPieces();
  const int pieces = count(m, PropKind::RailTrack);
  CHECK(pieces >= 50);              // about one a tile, the curve and all
  CHECK(count(m, PropKind::BufferStop) == 2);  // both ends inside the map
  CHECK(m.onRailway(20, 10));
  CHECK_FALSE(m.onRailway(20, 40));
  bool ballast = false;
  for (const GroundMark& g : m.marks) ballast = ballast || g.rail;
  CHECK(ballast);
  // Laid again: the same.
  m.rebuildRailPieces();
  CHECK(count(m, PropKind::RailTrack) == pieces);
  // Saved and loaded: the line comes back, its pieces are laid again (they are not saved), the ballast too.
  MapFile f;
  std::string err;
  REQUIRE_MESSAGE(decodeMap(encodeMap(m, {}), f, err), err);
  REQUIRE(f.map.railways.size() == 1);
  CHECK(count(f.map, PropKind::RailTrack) == pieces);
  int rails = 0;
  for (const GroundMark& g : f.map.marks) rails += g.rail;
  CHECK(rails == 1);
  // Cut in the middle of its first stretch: two lines.
  m.cutRailways([](Vec2f q) { return std::abs(q.x - 18.0f) < 1.0f && std::abs(q.y - 10.5f) < 1.0f; });
  m.rebuildRailPieces();
  CHECK(m.railways.size() == 2);
  CHECK_FALSE(m.onRailway(18, 10));
}

TEST_CASE("railways: the generator lays a line across some maps, round the towns") {
  int laid = 0;
  for (uint64_t seed = 1; seed <= 12; ++seed) {
    Map m;
    m.resize(128, 128);
    m.generate(Biome::Temperate, seed, static_cast<int>(MapLayout::Crossroads));
    if (m.railways.empty()) continue;
    ++laid;
    const Railway& r = m.railways.front();
    // Edge to edge.
    const Vec2f a = r.pts.front(), b = r.pts.back();
    CHECK((a.x < 1 || a.y < 1));
    CHECK((b.x > 127 || b.y > 127));
    // Never through a building's plot, nor where a side's base goes up.
    for (const Map::Lot& l : m.lots) CHECK_FALSE(m.onRailway(l.tx, l.ty));
    for (int y = 64 - 12; y <= 64 + 12; ++y)
      for (int x : {128 * 17 / 100, 128 * 83 / 100})
        for (int dx = -12; dx <= 12; ++dx) CHECK_FALSE(m.onRailway(x + dx, y));
  }
  CHECK(laid >= 2);
  CHECK(laid <= 10);
}

TEST_CASE("trains: a train runs to the buffers and stops; scripts stop it and set it going") {
  Rules R;
  Map map(96, 32, 300);
  Railway r;
  r.pts = {{4.5f, 16.5f}, {90.5f, 16.5f}};
  map.railways.push_back(r);
  map.rebuildRailPieces();
  Simulation sim(map, R.types, R.weapons, 3);
  const int t = sim.sendTrain(0, Simulation::TrainKind::Goods, 0, false, "Freight");
  REQUIRE(t == 0);
  REQUIRE(sim.trains().size() == 1);
  const size_t cars = sim.trains()[0].cars.size();
  CHECK(cars == 7);
  const Entity lead = sim.trains()[0].cars[0];
  const int32_t x0 = sim.registry().get<CPosition>(lead).x;
  run(sim, 6);
  CHECK(sim.registry().get<CPosition>(lead).x > x0 + 256);  // under way
  // Stop it: it brakes to a stop.
  sim.stopTrains("Freight", false);
  run(sim, 15);
  const int32_t x1 = sim.registry().get<CPosition>(lead).x;
  run(sim, 2);
  CHECK(sim.registry().get<CPosition>(lead).x == x1);
  // On again, to the buffers at the far end, and it stops there.
  sim.stopTrains("Freight", true);
  run(sim, 90);
  CHECK(sim.trains()[0].state == Simulation::kTrainStopped);
  const int32_t xe = sim.registry().get<CPosition>(lead).x;
  CHECK(xe > 80 * LEPTONS_PER_TILE);
  CHECK(xe < 91 * LEPTONS_PER_TILE);
  // Every car on the line, in order, facing along it.
  int32_t prev = INT32_MAX;
  for (Entity c : sim.trains()[0].cars) {
    const CPosition& p = sim.registry().get<CPosition>(c);
    CHECK(p.x < prev);
    CHECK(std::abs(p.y - (16 * LEPTONS_PER_TILE + 128)) < 8);
    prev = p.x;
  }
  // Saved and loaded: the same, and it carries on the same.
  ByteWriter w;
  sim.saveState(w);
  Map copy = map;
  Simulation loaded(copy, R.types, R.weapons, 1);
  ByteReader rd(w.bytes());
  std::string err;
  REQUIRE_MESSAGE(loaded.loadState(rd, err), err);
  REQUIRE(loaded.trains().size() == 1);
  CHECK(loaded.stateHash() == sim.stateHash());
}

TEST_CASE("trains: a train leaves the map where the line does; one hit at speed derails") {
  Rules R;
  Map map(96, 32, 300);
  Railway r;
  r.pts = {{3.5f, 16.5f}, {95.99f, 16.5f}};  // runs off the east edge
  map.railways.push_back(r);
  map.rebuildRailPieces();
  {
    Simulation sim(map, R.types, R.weapons, 5);
    REQUIRE(sim.sendTrain(0, Simulation::TrainKind::Engine, 1, false, "Engine") == 0);
    run(sim, 150);
    CHECK(sim.trains().empty());  // gone off the map, not destroyed
  }
  {
    Simulation sim(map, R.types, R.weapons, 7);
    REQUIRE(sim.sendTrain(0, Simulation::TrainKind::Supply, 1, false, "Supplies") == 0);
    run(sim, 12);
    REQUIRE(sim.trains()[0].speed > Simulation::kTrainTop / 4);
    const Entity third = sim.trains()[0].cars[2];
    const Entity second = sim.trains()[0].cars[1];
    const int32_t hp = sim.registry().get<CUnit>(second).health;
    sim.debugDamage(third, 100000000);
    sim.tick();
    sim.tick();
    CHECK(sim.trains()[0].state == Simulation::kTrainDerailed);
    CHECK(sim.registry().get<CUnit>(second).health < hp);  // the crash
    const Entity lead = sim.trains()[0].cars[0];
    const int32_t x = sim.registry().get<CPosition>(lead).x;
    run(sim, 3);
    CHECK(sim.registry().get<CPosition>(lead).x == x);  // it never moves again
  }
}

TEST_CASE("trains: an armoured train fights") {
  Rules R;
  Map map(96, 40, 300);
  Railway r;
  r.pts = {{3.5f, 20.5f}, {92.5f, 20.5f}};
  map.railways.push_back(r);
  map.rebuildRailPieces();
  Simulation sim(map, R.types, R.weapons, 9);
  REQUIRE(sim.sendTrain(0, Simulation::TrainKind::Armoured, 0, false, "Panzerzug") == 0);
  // Enemy men beside the line, ahead.
  Command c;
  c.type = CommandType::SpawnList;
  for (int i = 0; i < 6; ++i) c.spawns.push_back({static_cast<uint16_t>(R.types.find("rus_rifleman")), 1, {30 * LEPTONS_PER_TILE + i * 60, 24 * LEPTONS_PER_TILE}, 0, -1});
  sim.queue(c);
  sim.tick();
  std::vector<Entity> men;
  for (const auto& rec : sim.spawnLog()) men.push_back(rec.entity);
  int32_t before = 0;
  for (Entity e : men) before += sim.registry().get<CUnit>(e).health;
  run(sim, 25);
  int32_t after = 0;
  for (Entity e : men)
    if (sim.registry().alive(e)) after += sim.registry().get<CUnit>(e).health;
  CHECK(after < before);
}
