// 9.29: every building's knocked-about looks (damaged, badly damaged, a ruin), made from its own model.
// With LEGION_DAMAGE_PNG=<folder> set, the looks of a few buildings are baked side by side into PNGs to look at.
#include <doctest/doctest.h>

#include <cstdlib>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "../engine/src/assets/art_common.hpp"
#include "../engine/src/assets/damage_looks.hpp"
#include "pioneer/assets/placeholder_art.hpp"
#include "pioneer/core/jobs.hpp"
#include "pioneer/sim/unit_types.hpp"

using namespace pioneer;
using namespace pioneer::art;

namespace {

struct Census {
  int solid = 0, glass = 0, roof = 0, top = 0;
};
Census census(const VoxelModel& m) {
  Census c;
  for (int z = 0; z < m.sizeZ(); ++z)
    for (int y = 0; y < m.sizeY(); ++y)
      for (int x = 0; x < m.sizeX(); ++x) {
        const uint8_t v = m.get(x, y, z);
        if (!v) continue;
        ++c.solid;
        c.top = std::max(c.top, z + 1);
        if (v == WINDOW || v == WINDOW_LIT || v == GLASS || v == GLASS_SHOP) ++c.glass;
        if (v == ROOF || v == ROOF_DARK || v == ROOF_LIGHT || v == TILE_ROOF || v == TILE_ROOF_DARK || v == SLATE || v == SLATE_D ||
            v == TILE_BROWN || v == TILE_BROWN_D)
          ++c.roof;
      }
  return c;
}

// A plain two-storey house at 12 voxels a tile, 2 x 2 tiles: walls with windows, a pitched roof.
VoxelModel house() {
  VoxelModel m(24, 24, 26);
  m.box(1, 1, 0, 23, 23, 14, PLASTER);
  for (int s = 0; s < 2; ++s)
    for (int i = 0; i < 4; ++i) {
      m.box(3 + i * 5, 22, 3 + s * 7, 5 + i * 5, 23, 6 + s * 7, WINDOW);
      m.box(3 + i * 5, 1, 3 + s * 7, 5 + i * 5, 2, 6 + s * 7, WINDOW);
    }
  for (int i = 0; i <= 12; ++i) m.box(0, i, 14 + i, 24, 24 - i, 15 + i, i % 2 ? ROOF : ROOF_DARK);
  return m;
}

}  // namespace

TEST_CASE("damage looks: a house is knocked about step by step, the same way every time") {
  const VoxelModel intact = house();
  const Census c0 = census(intact);
  const VoxelModel d1 = damagedLook(intact, 1, 7, Wreckage::Building, 12);
  const VoxelModel d2 = damagedLook(intact, 2, 7, Wreckage::Building, 12);
  const VoxelModel d3 = damagedLook(intact, 3, 7, Wreckage::Building, 12);
  const Census c1 = census(d1), c2 = census(d2), c3 = census(d3);
  // The same model and seed always give the same look (every machine draws the same town).
  const VoxelModel again = damagedLook(intact, 2, 7, Wreckage::Building, 12);
  bool same = true;
  for (int z = 0; z < d2.sizeZ(); ++z)
    for (int y = 0; y < d2.sizeY(); ++y)
      for (int x = 0; x < d2.sizeX(); ++x) same = same && d2.get(x, y, z) == again.get(x, y, z);
  CHECK(same);
  CHECK(d1.sizeX() == intact.sizeX());
  CHECK(d3.sizeZ() == intact.sizeZ());
  // Damaged: most windows blown in, some roof gone, still standing to its full height.
  CHECK(c1.glass < c0.glass / 2);
  CHECK(c1.roof < c0.roof);
  CHECK(c1.top == c0.top);
  // Badly damaged: no glass left, a good part of the roof fallen in.
  CHECK(c2.glass == 0);
  CHECK(c2.roof < c0.roof * 3 / 4);
  // A ruin: no roof (bar broken tiles in the rubble), walls a storey high at most, a heap of rubble inside.
  CHECK(c3.roof < c0.roof / 5);
  CHECK(c3.top <= 14);
  CHECK(c3.solid > 0);
  int rubble = 0;
  for (int y = 6; y < 18; ++y)
    for (int x = 6; x < 18; ++x) rubble += d3.get(x, y, 2) != 0;
  CHECK(rubble > 60);  // the middle is heaped, not an empty shell
  // The inside is hollow behind a blown-in window: the room shows dark.
  int dark = 0;
  for (int z = 1; z < 14; ++z)
    for (int y = 2; y < 22; ++y)
      for (int x = 2; x < 22; ++x) dark += d1.get(x, y, z) == INTERIOR || d1.get(x, y, z) == INTERIOR_D;
  CHECK(dark > 100);
}

TEST_CASE("damage looks: a bridge loses its railings, then its span, and keeps its piers") {
  // A stone span at 24 voxels a tile: piers below, the deck under kBridgeDeckZ, a railing on top.
  VoxelModel m(24, 24, 28);
  m.box(8, 0, 0, 16, 24, kBridgeDeckZ - 5, STONE);
  m.box(0, 0, kBridgeDeckZ - 5, 24, 24, kBridgeDeckZ, STONE);
  m.box(0, 0, kBridgeDeckZ, 24, 2, kBridgeDeckZ + 3, STONE_D);
  m.box(0, 22, kBridgeDeckZ, 24, 24, kBridgeDeckZ + 3, STONE_D);
  auto above = [](const VoxelModel& v, int z0) {
    int n = 0;
    for (int z = z0; z < v.sizeZ(); ++z)
      for (int y = 0; y < v.sizeY(); ++y)
        for (int x = 0; x < v.sizeX(); ++x) n += v.get(x, y, z) != 0;
    return n;
  };
  const VoxelModel d1 = damagedLook(m, 1, 3, Wreckage::Bridge, 24);
  const VoxelModel d3 = damagedLook(m, 3, 3, Wreckage::Bridge, 24);
  CHECK(above(d1, kBridgeDeckZ) < above(m, kBridgeDeckZ));
  CHECK(above(d1, kBridgeDeckZ) > 0);
  CHECK(above(d3, kBridgeDeckZ) == 0);
  CHECK(above(d3, kBridgeDeckZ - 5) < above(m, kBridgeDeckZ - 5) / 3);  // the deck is down, bar a piece or two
  int pier = 0;
  for (int y = 0; y < 24; ++y)
    for (int x = 8; x < 16; ++x) pier += d3.get(x, y, 4) != 0;
  CHECK(pier == 8 * 24);  // the piers still stand
}

TEST_CASE("damage looks: every shipped building has its three knocked-about looks") {
  auto rules = [](const char* f) {
    std::ifstream in(std::string(LEGION_RULES_DIR) + f);
    return nlohmann::json::parse(in, nullptr, true, true);
  };
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  std::string err;
  REQUIRE(loadRuleSet(rules("weapons.json"), rules("units.json"), rules("buildings.json"), rules("factions.json"), weapons, types, err));
  jobs::init(0);
  struct StopJobs { ~StopJobs() { jobs::system().stop(); } } stopJobs;  // later tests expect one thread
  ArtOptions o;
  addArmyArt(o, types);
  SpriteCatalog cat;
  REQUIRE_MESSAGE(buildPlaceholderArt(cat, err, o), err);
  const std::string first = o.factions.front().id;
  int checked = 0;
  for (const UnitTypeDef& t : types.all()) {
    if (!t.isStructure() || t.category == UnitCategory::Fortification) continue;
    auto a = cat.units.find(t.model + "@" + t.faction);
    if (a == cat.units.end()) a = cat.units.find(t.model + "@" + first);
    if (a == cat.units.end() || !cat.frames[static_cast<size_t>(a->second.body.first)].voxel) continue;
    CAPTURE(t.id);
    for (int s = 0; s < 3; ++s) {
      const int f = a->second.states[static_cast<size_t>(s)];
      REQUIRE(f >= 0);
      REQUIRE(cat.frames[static_cast<size_t>(f)].voxel);
      CHECK(cat.frames[static_cast<size_t>(f)].w == 1);  // mesh only: nothing in the atlas
    }
    // A ruin stands lower than the building did.
    const VoxelModel& body = cat.frames[static_cast<size_t>(a->second.body.first)].voxel->model;
    const VoxelModel& ruin = cat.frames[static_cast<size_t>(a->second.states[2])].voxel->ready();
    if (census(body).top >= 12) CHECK(census(ruin).top < census(body).top);
    ++checked;
  }
  CHECK(checked > 100);
  // Row houses and bridges, which join their neighbours, too.
  for (const char* j : {"rowhouse", "rowhouse_brick", "bridge#x", "bridge_wood#y"}) {
    REQUIRE(cat.joinedStates.count(j));
    for (int s = 0; s < 3; ++s)
      for (int mask = 0; mask < 16; ++mask) CHECK(cat.joinedStates[j][static_cast<size_t>(s)][static_cast<size_t>(mask)] >= 0);
  }
  // Pictures to look at.
  if (const char* dir = std::getenv("LEGION_DAMAGE_PNG")) {
    for (const char* model : {"town_house_west", "church", "farmhouse", "school", "station", "yard", "barracks", "bunker",
                              "town_hall", "manor", "factory", "izba", "warehouse", "atgun", "flak_tower"}) {
      auto a = cat.units.find(std::string(model) + "@" + first);
      if (a == cat.units.end()) continue;
      Image sheet(1, 1);
      std::vector<BakedSprite> shots;
      for (int s = 0; s < 4; ++s) {
        const int f = s == 0 ? a->second.body.first : a->second.states[static_cast<size_t>(s - 1)];
        const VoxelSource& src = *cat.frames[static_cast<size_t>(f)].voxel;
        BakeOptions bo = unitBake(src.voxelTiles);
        bo.pivotX = src.pivotX;
        bo.pivotY = src.pivotY;
        bo.supersample = 2;
        bo.outline = false;
        bo.quantize = false;
        bo.ao = 0.5f;
        bo.yawRadians = 0.5f;
        bo.voxelTiles = src.voxelTiles * 2.0f;
        shots.push_back(bakeVoxels(src.ready(), src.palette, bo));
      }
      int w = 0, h = 0;
      for (const auto& b : shots) w += b.image.w + 8, h = std::max(h, b.image.h);
      sheet = Image(w, h);
      for (auto& p : sheet.px) p = {92, 104, 82, 255};
      int x = 0;
      for (const auto& b : shots) {
        sheet.blit(b.image, x, h - b.image.h);
        x += b.image.w + 8;
      }
      sheet.savePng(std::string(dir) + "/" + model + ".png");
    }
  }
}

// Pictures of any baked structure or unit with its turret on (LEGION_MODEL_PNG=<folder>, LEGION_MODELS=a,b,c):
// for looking at models while making them. Does nothing unless asked.
TEST_CASE("model pictures (on request)") {
  const char* dir = std::getenv("LEGION_MODEL_PNG");
  const char* list = std::getenv("LEGION_MODELS");
  if (!dir || !list) return;
  auto rules = [](const char* f) {
    std::ifstream in(std::string(LEGION_RULES_DIR) + f);
    return nlohmann::json::parse(in, nullptr, true, true);
  };
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  std::string err;
  REQUIRE(loadRuleSet(rules("weapons.json"), rules("units.json"), rules("buildings.json"), rules("factions.json"), weapons, types, err));
  jobs::init(0);
  struct StopJobs { ~StopJobs() { jobs::system().stop(); } } stopJobs;  // later tests expect one thread
  ArtOptions o;
  addArmyArt(o, types);
  SpriteCatalog cat;
  REQUIRE(buildPlaceholderArt(cat, err, o));
  std::string names = list;
  size_t at = 0;
  while (at <= names.size()) {
    const size_t comma = names.find(',', at);
    const std::string name = names.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
    at = comma == std::string::npos ? names.size() + 1 : comma + 1;
    std::vector<int> frames;
    std::string key = name.find('@') == std::string::npos ? name + "@" + o.factions.front().id : name;
    if (auto a = cat.units.find(key); a != cat.units.end()) {
      frames.push_back(a->second.body.first);
      if (a->second.hasTurret) frames.push_back(a->second.turret.first);
    } else if (name.rfind("wreck:", 0) == 0) {
      key = name.substr(6).find('@') == std::string::npos ? name.substr(6) + "@" + o.factions.front().id : name.substr(6);
      if (auto a = cat.units.find(key); a != cat.units.end() && a->second.wreck >= 0) {
        frames.push_back(a->second.wreck);
        if (a->second.wreckTurret >= 0) frames.push_back(a->second.wreckTurret);
      }
    } else if (name.rfind("joined:", 0) == 0) {
      if (auto j = cat.joined.find(name.substr(7)); j != cat.joined.end()) frames = {j->second[5], j->second[15], j->second[3]};
    } else if (name.rfind("prop:", 0) == 0) {
      for (int k = 0; k < static_cast<int>(PropKind::Count); ++k)
        if (name.substr(5) == propKindId(static_cast<PropKind>(k)))
          for (int f : cat.props[static_cast<size_t>(k)]) frames.push_back(f);
    }
    if (frames.empty()) {
      MESSAGE("no model " << name);
      continue;
    }
    // A unit's turret goes on its body; joined pieces and prop variants stand side by side.
    const bool merge = cat.units.count(key) > 0;
    std::vector<BakedSprite> shots;
    VoxelModel merged;
    for (size_t i = 0; i < frames.size(); ++i) {
      const VoxelSource& src = *cat.frames[static_cast<size_t>(frames[i])].voxel;
      if (merge && i == 0) {
        // Room above the body for a taller turret (a howitzer's raised barrel).
        const VoxelModel& b = src.ready();
        int tz = b.sizeZ();
        for (size_t k = 1; k < frames.size(); ++k) tz = std::max(tz, cat.frames[static_cast<size_t>(frames[k])].voxel->ready().sizeZ());
        merged = VoxelModel(b.sizeX(), b.sizeY(), tz);
        for (int z = 0; z < b.sizeZ(); ++z)
          for (int y = 0; y < b.sizeY(); ++y)
            for (int x = 0; x < b.sizeX(); ++x) merged.set(x, y, z, b.get(x, y, z));
      }
      if (merge && i > 0) {
        const VoxelModel& t = src.ready();
        // The turret's pivot over the body's pivot.
        const int ox = static_cast<int>(merged.sizeX() / 2 - t.sizeX() / 2), oy = static_cast<int>(merged.sizeY() / 2 - t.sizeY() / 2);
        for (int z = 0; z < t.sizeZ(); ++z)
          for (int y = 0; y < t.sizeY(); ++y)
            for (int x = 0; x < t.sizeX(); ++x)
              if (t.get(x, y, z)) merged.set(x + ox, y + oy, z, t.get(x, y, z));
      }
      if (merge && i + 1 < frames.size()) continue;
      BakeOptions bo = unitBake(src.voxelTiles);
      bo.pivotX = src.pivotX;
      bo.pivotY = src.pivotY;
      bo.supersample = 2;
      bo.outline = false;
      bo.quantize = false;
      bo.ao = 0.5f;
      bo.yawRadians = std::getenv("LEGION_MODEL_YAW") ? static_cast<float>(std::atof(std::getenv("LEGION_MODEL_YAW"))) : 0.6f;
      bo.voxelTiles = src.voxelTiles * 3.0f;
      shots.push_back(bakeVoxels(merge ? merged : src.ready(), src.palette, bo));
    }
    int w = 0, h = 0;
    for (const auto& b : shots) w += b.image.w + 8, h = std::max(h, b.image.h);
    Image sheet(w, h);
    int x = 0;
    for (const auto& b : shots) {
      sheet.blit(b.image, x, h - b.image.h);
      x += b.image.w + 8;
    }
    std::string file = name;
    for (char& ch : file)
      if (ch == ':' || ch == '@') ch = '_';
    sheet.savePng(std::string(dir) + "/" + file + ".png");
  }
}
