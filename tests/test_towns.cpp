// Towns, villages and farmland (Milestone 9.28; 9.8 before it): settlements laid along their streets at any
// angle, every building square to its street, the lots the simulation builds exactly where the generator put
// them, the places of a town (church, school and field, park, cemetery...), farmland round about, and roads
// dressed and kept clear.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>

#include "pioneer/map/map.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/map/marks_raster.hpp"
#include "pioneer/map/town_catalog.hpp"
#include "pioneer/sim/simulation.hpp"

using namespace pioneer;

namespace {
struct Rules {
  UnitTypeRegistry types;
  WeaponRegistry weapons;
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
  uint16_t t(const char* id) const {
    const int i = types.find(id);
    REQUIRE(i >= 0);
    return static_cast<uint16_t>(i);
  }
};

bool isBridge(const Map::Lot& l) { return l.kind == Map::kBridgeLot || l.kind == Map::kWoodBridgeLot; }

// The tiles a lot's building stands on, as the simulation lays it.
std::vector<Vec2i> tilesOf(const Map::Lot& l) {
  const Vec2i sz = Map::lotFootprint(l.kind);
  std::vector<Vec2i> out;
  if (l.yaw >= 0) {
    Map::rotatedFootprint({l.x, l.y}, sz.x, sz.y, static_cast<uint16_t>(l.yaw), out);
    return out;
  }
  for (int y = 0; y < sz.y; ++y)
    for (int x = 0; x < sz.x; ++x) out.push_back({l.tx - sz.x / 2 + x, l.ty - sz.y / 2 + y});
  return out;
}

std::vector<int> builtOn(const Map& m) {
  std::vector<int> grid(static_cast<size_t>(m.width()) * m.height(), -1);
  for (size_t i = 0; i < m.lots.size(); ++i)
    for (const Vec2i& t : tilesOf(m.lots[i]))
      if (m.inBounds(t.x, t.y)) grid[static_cast<size_t>(t.y) * m.width() + t.x] = static_cast<int>(i);
  return grid;
}

bool reach(const Map& m, const std::vector<int>& built, Vec2i a, Vec2i b, Locomotor loco) {
  std::vector<uint8_t> seen(static_cast<size_t>(m.width()) * m.height(), 0);
  std::vector<Vec2i> q{a};
  seen[static_cast<size_t>(a.y) * m.width() + a.x] = 1;
  for (size_t i = 0; i < q.size(); ++i) {
    if (q[i] == b) return true;
    for (const Vec2i d : {Vec2i{1, 0}, Vec2i{-1, 0}, Vec2i{0, 1}, Vec2i{0, -1}}) {
      const Vec2i n{q[i].x + d.x, q[i].y + d.y};
      if (!m.inBounds(n.x, n.y)) continue;
      const size_t at = static_cast<size_t>(n.y) * m.width() + n.x;
      if (seen[at] || built[at] >= 0 || !m.passable(n.x, n.y, loco)) continue;
      seen[at] = 1;
      q.push_back(n);
    }
  }
  return false;
}
}  // namespace

TEST_CASE("the generator knows the footprint of every building it places") {
  Rules R;
  auto check = [&](uint8_t kind) {
    CAPTURE(int(kind));
    const int t = R.types.find(Map::lotBuildingId(kind));
    REQUIRE(t >= 0);
    const UnitTypeDef& d = R.types.get(t);
    CHECK(d.faction == "neutral");
    CHECK(Map::lotFootprint(kind).x == d.footW);
    CHECK(Map::lotFootprint(kind).y == d.footH);
  };
  for (int kind = 0; kind < Map::kRowLot + Map::kRowLots; ++kind) check(static_cast<uint8_t>(kind));
  for (uint8_t kind : {Map::kBridgeLot, Map::kWoodBridgeLot}) check(kind);
  // The town set (9.28): every piece of the catalogue, by its lot kind.
  REQUIRE(Map::kTownLot + townPieces().size() <= 255);
  for (size_t i = 0; i < townPieces().size(); ++i) check(static_cast<uint8_t>(Map::kTownLot + i));
  // Row houses are small houses: a few men each, garrisoned like any other.
  for (int style = 0; style < Map::kRowLots; ++style) {
    const UnitTypeDef& d = R.types.get(R.types.find(Map::lotBuildingId(static_cast<uint8_t>(Map::kRowLot + style))));
    CHECK(d.garrison >= 3);
    CHECK(d.garrison <= 4);
    CHECK(d.maxHealth <= 500);
  }
}

TEST_CASE("a turned footprint covers the tiles inside it, at any angle, the same everywhere") {
  std::vector<Vec2i> tiles;
  // Square to the grid: exactly its rectangle.
  Map::rotatedFootprint({20 * 256, 20 * 256}, 3, 2, 0, tiles);
  CHECK(tiles.size() == 6);
  // A quarter turn swaps the sides.
  Map::TileRect box{};
  Map::rotatedFootprint({20 * 256, 20 * 256}, 3, 2, ANGLE_FULL / 4, tiles, &box);
  CHECK(tiles.size() == 6);
  CHECK(box.x1 - box.x0 + 1 == 2);
  CHECK(box.y1 - box.y0 + 1 == 3);
  // At any angle about as many tiles as its area; two houses wall to wall along a slanting street share none
  // and leave none between them.
  for (int a = 0; a < ANGLE_FULL; a += 97) {
    Map::rotatedFootprint({40 * 256 + 37, 40 * 256 + 91}, 2, 2, static_cast<uint16_t>(a), tiles);
    CHECK(tiles.size() >= 2);
    CHECK(tiles.size() <= 7);
    const float ang = a * 6.2831853f / ANGLE_FULL;
    const Vec2i c1{40 * 256 + 37, 40 * 256 + 91};
    const Vec2i c2{c1.x + static_cast<int>(std::lround(std::cos(ang) * 512)), c1.y + static_cast<int>(std::lround(std::sin(ang) * 512))};
    std::vector<Vec2i> t1, t2;
    Map::rotatedFootprint(c1, 2, 2, static_cast<uint16_t>(a), t1);
    Map::rotatedFootprint(c2, 2, 2, static_cast<uint16_t>(a), t2);
    int shared = 0;
    for (const Vec2i& p : t1) shared += std::find(t2.begin(), t2.end(), p) != t2.end();
    CHECK(shared <= 1);  // (a tile centre exactly on the shared wall may round either way)
  }
}

TEST_CASE("settlements: buildings along their streets at any angle, apart, dry, off the roads and the starting areas") {
  int maps = 0, turnedOff = 0, total = 0;
  std::set<int> kinds;
  for (int layout : {0, 1, 2, 4, 5, 8, 10})
    for (uint64_t seed : {7ull, 1944ull})
      for (Biome b : {Biome::Temperate, Biome::Winter, Biome::Desert}) {
        CAPTURE(layout);
        CAPTURE(seed);
        CAPTURE(static_cast<int>(b));
        const int size = 160;
        Map m(size, size);
        m.generate(b, seed, layout);
        const std::vector<int> built = builtOn(m);
        int houses = 0;
        for (size_t i = 0; i < m.lots.size(); ++i) {
          const Map::Lot& l = m.lots[i];
          if (isBridge(l)) continue;
          ++houses;
          kinds.insert(l.kind);
          if (l.yaw >= 0 && l.yaw % (ANGLE_FULL / 4) != 0) ++turnedOff;
          for (const Vec2i& t : tilesOf(l)) {
            REQUIRE(m.inBounds(t.x, t.y));
            CHECK(built[static_cast<size_t>(t.y) * size + t.x] == static_cast<int>(i));  // shares no tile
            CHECK(m.info(t.x, t.y).waterDepth < 0);                                       // dry
            CHECK(!m.info(t.x, t.y).road);                                                 // not in a road or street
          }
          for (const Vec2i home : {Vec2i{size * 17 / 100, size / 2}, Vec2i{size * 83 / 100, size / 2}, Vec2i{size / 2, size * 17 / 100},
                                   Vec2i{size / 2, size * 83 / 100}})
            CHECK(std::max(std::abs(l.tx - home.x), std::abs(l.ty - home.y)) >= 13);
        }
        total += houses;
        if (houses) ++maps;
        // Trees never stand in a road (9.28 fix), and logistics compounds stand beside the roads, not across them.
        for (const Prop& p : m.props()) {
          if (!propIsTree(p.kind) && p.kind != PropKind::Bush && p.kind != PropKind::Rock) continue;
          const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
          CHECK_MESSAGE(!m.info(tx, ty).road, "a " << propKindId(p.kind) << " in the road at " << tx << "," << ty);
        }
        for (const Vec2i& sp : m.supplyPoints)
          for (int y = sp.y - 3; y <= sp.y + 3; ++y)
            for (int x = sp.x - 3; x <= sp.x + 3; ++x) CHECK(!m.info(x, y).road);
      }
  INFO(total << " buildings on " << maps << " maps, " << turnedOff << " at an angle, " << kinds.size() << " kinds");
  CHECK(maps >= 30);
  CHECK(total >= maps * 30);
  CHECK(turnedOff * 4 >= total);  // a good share stand along slanting streets
  CHECK(kinds.size() >= 60);      // and many kinds of them
}

TEST_CASE("every lot is built exactly where the generator put it, and units can get round the towns") {
  Rules R;
  for (Biome b : {Biome::Temperate, Biome::Winter, Biome::Desert, Biome::Tropical, Biome::Urban})
    for (int layout : {0, 4, 8}) {
      CAPTURE(static_cast<int>(b));
      CAPTURE(layout);
      MapFile f;
      f.map.resize(160, 160);
      f.map.generate(b, 1944 + static_cast<uint64_t>(layout), layout);
      Map& m = f.map;
      Simulation sim(m, R.types, R.weapons, 3);
      Command c;
      c.type = CommandType::SpawnList;
      for (const Map::Lot& l : m.lots) {
        const int t = R.types.find(Map::lotBuildingId(l.kind));
        REQUIRE(t >= 0);
        const UnitTypeDef& d = R.types.get(t);
        if (l.yaw >= 0) c.spawns.push_back({static_cast<uint16_t>(t), NEUTRAL_OWNER, {l.x, l.y}, static_cast<Angle>(l.yaw | kExactYaw), -1});
        else c.spawns.push_back({static_cast<uint16_t>(t), NEUTRAL_OWNER,
                                 {l.tx * LEPTONS_PER_TILE + (d.footW % 2 ? 128 : 0), l.ty * LEPTONS_PER_TILE + (d.footH % 2 ? 128 : 0)}, 0, -1});
      }
      sim.queue(c);
      sim.tick();
      // All of them stand: the generator and the simulation lay a turned building on the same tiles.
      CHECK(sim.spawnLog().size() == m.lots.size());
      int turned = 0;
      for (const auto& s : sim.spawnLog())
        if (const CStructure* st = sim.registry().tryGet<CStructure>(s.entity)) turned += st->turned;
      if (b != Biome::Urban) CHECK(turned > 0);
      // Bases still reach each other round the buildings.
      const std::vector<int> built = builtOn(m);
      const Vec2i west{160 * 17 / 100, 80}, east{160 * 83 / 100, 80}, north{80, 160 * 17 / 100}, south{80, 160 * 83 / 100};
      CHECK(reach(m, built, west, east, Locomotor::Tracked));
      CHECK(reach(m, built, north, south, Locomotor::Foot));
      // Most fronts open onto ground a man can stand on (doors on the street, not against a wall).
      int open = 0, fronts = 0;
      for (const Map::Lot& l : m.lots) {
        if (l.yaw < 0) continue;
        const float a = l.yaw * 6.2831853f / ANGLE_FULL;
        const Vec2i fp = Map::lotFootprint(l.kind);
        // The front is the building's own +Y: (-sin a, cos a) in the map.
        const float fx = l.x / 256.0f - std::sin(a) * (fp.y * 0.5f + 0.7f), fy = l.y / 256.0f + std::cos(a) * (fp.y * 0.5f + 0.7f);
        const int tx = static_cast<int>(fx), ty = static_cast<int>(fy);
        ++fronts;
        open += m.inBounds(tx, ty) && built[static_cast<size_t>(ty) * 160 + tx] < 0 && m.passable(tx, ty, Locomotor::Foot);
      }
      if (fronts) CHECK(open * 100 >= fronts * 80);
    }
}

TEST_CASE("towns have their places, streets and pavements; fields and hedges round about") {
  // The market town at the crossroads.
  int gravesAll = 0;
  for (uint64_t seed : {3ull, 11ull})
    for (Biome b : {Biome::Temperate, Biome::Winter}) {
      CAPTURE(seed);
      CAPTURE(static_cast<int>(b));
      Map m(192, 192);
      m.generate(b, seed, static_cast<int>(MapLayout::Crossroads));
      std::map<MarkKind, int> marks;
      for (const GroundMark& g : m.marks) ++marks[g.kind];
      std::map<PropKind, int> props;
      for (const Prop& p : m.props()) ++props[p.kind];
      std::set<std::string> ids;
      for (const Map::Lot& l : m.lots) ids.insert(Map::lotBuildingId(l.kind));
      INFO(m.lots.size() << " lots, " << m.marks.size() << " marks, " << m.props().size() << " props");
      CHECK(m.lots.size() >= 80);
      CHECK(ids.size() >= 25);
      CHECK(ids.count("neutral_town_hall") == 1);
      CHECK(marks[MarkKind::Flagstones] + marks[MarkKind::Cobbles] >= 4);  // pavements, the square
      // (Kerbs are drawn by the terrain wherever a pavement meets a carriageway, 9.28b: none are marked.)
      int walks = 0;
      for (const GroundMark& g : m.marks) walks += g.kind == MarkKind::Flagstones && !g.area && g.butt;
      CHECK(walks >= 2);  // (as the two kerbs a street had before)
      CHECK(marks[MarkKind::Ploughed] + marks[MarkKind::Crop] + marks[MarkKind::Stubble] + marks[MarkKind::Pasture] >= 8);
      CHECK(props[PropKind::StreetLamp] >= 6);
      // A churchyard or a cemetery at least (the counts differ a little between compilers' maths libraries:
      // a Windows build laid fewer graves on one of these maps).
      CHECK(props[PropKind::Gravestone] + props[PropKind::GraveCross] >= 4);
      gravesAll += props[PropKind::Gravestone] + props[PropKind::GraveCross];
      CHECK(props[PropKind::MarketStall] >= 1);
      if (b == Biome::Temperate) CHECK(props[PropKind::Hedge] >= 40);  // hedgerows along roads and fields
      CHECK(props[PropKind::Tractor] + props[PropKind::FarmCart] + props[PropKind::HayWagon] >= 2);
    }
  // The regions build in their own styles.
  auto styleOf = [](const Map::Lot& l) -> int {
    if (l.kind < Map::kTownLot || l.kind - Map::kTownLot >= static_cast<int>(townPieces().size())) return -1;
    return townPieces()[l.kind - Map::kTownLot].styles;
  };
  for (Biome b : {Biome::Desert, Biome::Tropical, Biome::Urban}) {
    Map m(160, 160);
    m.generate(b, 77, b == Biome::Tropical ? 0 : 4);
    const int want = b == Biome::Desert ? kStyleSouth : b == Biome::Tropical ? kStyleTropical : kStyleCity;
    int town = 0, theirs = 0;
    for (const Map::Lot& l : m.lots) {
      const int st = styleOf(l);
      if (st < 0) continue;
      ++town;
      theirs += (st & want) != 0;
    }
    CAPTURE(static_cast<int>(b));
    CHECK(town >= 10);
    CHECK(theirs == town);
  }
  CHECK(gravesAll >= 60);
}

TEST_CASE("open country has no settlements; the same seed gives the same towns; marks survive a save") {
  Map with(128, 128), without(128, 128), again(128, 128);
  with.generate(Biome::Temperate, 7, static_cast<int>(MapLayout::RiverValley));
  without.generate(Biome::Temperate, 7, static_cast<int>(MapLayout::RiverValley), false);
  again.generate(Biome::Temperate, 7, static_cast<int>(MapLayout::RiverValley));
  for (const Map::Lot& l : without.lots) CHECK(isBridge(l));
  CHECK(with.supplyPoints == without.supplyPoints);
  REQUIRE(again.lots.size() == with.lots.size());
  for (size_t i = 0; i < with.lots.size(); ++i) {
    CHECK(again.lots[i].x == with.lots[i].x);
    CHECK(again.lots[i].y == with.lots[i].y);
    CHECK(again.lots[i].yaw == with.lots[i].yaw);
    CHECK(again.lots[i].kind == with.lots[i].kind);
  }
  CHECK(again.heights() == with.heights());
  CHECK(again.marks.size() == with.marks.size());
  CHECK(again.props().size() == with.props().size());
  // Marks and turned props go through a map file and come back (to a hundredth of a tile).
  std::vector<UnitPlacement> units{{"neutral_flats", NEUTRAL_OWNER, 1000, 2000, 1234, -1}};
  units[0].rotated = true;
  MapFile back;
  std::string err;
  REQUIRE(decodeMap(encodeMap(with, units, {}, ""), back, err));
  REQUIRE(back.map.marks.size() == with.marks.size());
  for (size_t i = 0; i < with.marks.size(); ++i) {
    CHECK(back.map.marks[i].kind == with.marks[i].kind);
    CHECK(back.map.marks[i].area == with.marks[i].area);
    REQUIRE(back.map.marks[i].pts.size() == with.marks[i].pts.size());
    CHECK(std::abs(back.map.marks[i].pts[0].x - with.marks[i].pts[0].x) < 0.006f);
  }
  int turned = 0, turnedBack = 0;
  for (const Prop& p : with.props()) turned += p.yaw >= 0;
  for (const Prop& p : back.map.props()) turnedBack += p.yaw >= 0;
  CHECK(turned > 50);
  CHECK(turnedBack == turned);
  REQUIRE(back.units.size() == 1);
  CHECK(back.units[0].rotated);
  CHECK(back.units[0].facing == 1234);
  // The marks draw: streets and fields show in the pictures the renderer lays over the ground.
  MarkRaster r;
  r.draw(with);
  int64_t paved = 0, fields = 0;
  for (size_t i = 0; i < r.img[0].rgba.size(); i += 4) paved += r.img[0].rgba[i] + r.img[0].rgba[i + 1] + r.img[0].rgba[i + 2];
  for (size_t i = 0; i < r.img[2].rgba.size(); i += 4) fields += r.img[2].rgba[i] + r.img[2].rgba[i + 1] + r.img[2].rgba[i + 2];
  CHECK(paved > 0);
  CHECK(fields > 0);
}

TEST_CASE("a turned building: saved, loaded, its footprint blocks movement, men garrison it") {
  Rules R;
  const int32_t T = LEPTONS_PER_TILE;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 3);
  Command c;
  c.type = CommandType::SpawnList;
  const Angle yaw = static_cast<Angle>(ANGLE_FULL / 8 + 40);  // about 49 degrees
  c.spawns.push_back({R.t("neutral_townhouse_brick"), NEUTRAL_OWNER, {30 * T + 77, 30 * T + 141}, static_cast<Angle>(yaw | kExactYaw), -1});
  sim.queue(c);
  sim.tick();
  REQUIRE(sim.spawnLog().size() == 1);
  const Entity house = sim.spawnLog()[0].entity;
  const CStructure& st = sim.registry().get<CStructure>(house);
  CHECK(st.turned == 1);
  CHECK(st.yaw == yaw);
  std::vector<Vec2i> tiles;
  Map::rotatedFootprint({30 * T + 77, 30 * T + 141}, 2, 2, yaw, tiles);
  for (const Vec2i& t : tiles) {
    CHECK(sim.structureAt(t.x, t.y) == house);
    CHECK(!map.passable(t.x, t.y, Locomotor::Foot));
  }
  // The corners of its box it doesn't cover stay open.
  int open = 0;
  for (int y = st.ty; y < st.ty + st.h; ++y)
    for (int x = st.tx; x < st.tx + st.w; ++x) open += !sim.structureAt(x, y).valid();
  CHECK(open > 0);
  // Saved and loaded, it is the same.
  ByteWriter w;
  sim.saveState(w);
  Map map2(64, 64, 300);
  Simulation sim2(map2, R.types, R.weapons, 3);
  std::string err;
  ByteReader rd(w.bytes());
  REQUIRE(sim2.loadState(rd, err));
  const CStructure& st2 = sim2.registry().get<CStructure>(house);
  CHECK(st2.turned == 1);
  CHECK(st2.yaw == yaw);
  for (const Vec2i& t : tiles) CHECK(sim2.structureAt(t.x, t.y).valid());
  // Men go in and fight from it.
  c.spawns.clear();
  std::vector<Entity> men;
  for (int i = 0; i < 4; ++i) c.spawns.push_back({R.t("gbr_rifleman"), 1, {(26 + i) * T, 36 * T}, 0, -1});
  sim.queue(c);
  sim.tick();
  for (const auto& s : sim.spawnLog()) men.push_back(s.entity);
  REQUIRE(men.size() == 4);
  Command occ;
  occ.type = CommandType::Occupy;
  occ.player = 1;
  occ.units = men;
  occ.targetUnit = house;
  sim.queue(occ);
  for (int i = 0; i < 15 * 25; ++i) sim.tick();
  int inside = 0;
  for (Entity m : men) inside += sim.registry().has<CGarrisoned>(m);
  CHECK(inside == 4);
}

TEST_CASE("no building in the middle of a road") {
  Rules R;
  const int32_t T = LEPTONS_PER_TILE;
  Map map(64, 64, 300);
  // A road across the map at row 30.
  for (int sx = 0; sx < map.splatW(); ++sx)
    for (int sy = 60; sy < 62; ++sy) {
      uint8_t* w = map.splat(sx, sy);
      for (int l = 0; l < LAYER_COUNT; ++l) w[l] = l == static_cast<int>(Layer::Road) ? 255 : 0;
    }
  map.recomputeInfo();
  REQUIRE(map.info(10, 30).road);
  Simulation sim(map, R.types, R.weapons, 3);
  const int bar = R.t("ger_barracks"), bags = R.t("ger_sandbags");
  CHECK(sim.blocksRoad(bar, sim.footprintOrigin(bar, {10 * T, 30 * T + 128})));
  CHECK(!sim.blocksRoad(bar, sim.footprintOrigin(bar, {10 * T, 36 * T})));
  CHECK(!sim.blocksRoad(bags, {10, 30}));  // a road block of sandbags is fine
}

TEST_CASE("men occupy a house in the middle of a row and fight from it") {
  Rules R;
  const int32_t T = LEPTONS_PER_TILE;
  Map map(64, 64, 300);
  Simulation sim(map, R.types, R.weapons, 3);
  Command c;
  c.type = CommandType::SpawnList;
  for (int i = 0; i < 5; ++i)
    c.spawns.push_back({R.t(i == 2 ? "neutral_row_brick" : "neutral_row"), NEUTRAL_OWNER, {(20 + i) * T + T / 2, 20 * T + T / 2}, 0, -1});
  sim.queue(c);
  sim.tick();
  REQUIRE(sim.spawnLog().size() == 5);
  const Entity house = sim.spawnLog()[2].entity;
  for (int i = 0; i < 5; ++i) CHECK(sim.structureAt(20 + i, 20).valid());
  CHECK(sim.structureAt(22, 20) == house);
  CHECK(!sim.structureAt(22, 21).valid());
  c.spawns.clear();
  std::vector<Entity> men;
  for (int i = 0; i < 4; ++i) c.spawns.push_back({R.t("gbr_rifleman"), 1, {(21 + i) * T, 24 * T}, 0, -1});
  sim.queue(c);
  sim.tick();
  for (const auto& s : sim.spawnLog()) men.push_back(s.entity);
  REQUIRE(men.size() == 4);
  Command occ;
  occ.type = CommandType::Occupy;
  occ.player = 1;
  occ.units = men;
  occ.targetUnit = house;
  sim.queue(occ);
  for (int i = 0; i < 15 * 20; ++i) sim.tick();
  int inside = 0;
  for (Entity m : men) inside += sim.registry().has<CGarrisoned>(m);
  CHECK(inside == 4);  // the brick house holds four
}
