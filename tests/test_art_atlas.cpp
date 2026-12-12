// The sprite atlas (0.9.9): every army's art, baked from the shipped rules,
// fits the one 8192x8192 atlas the game packs it into. 0.9.8 did not (civilian
// buildings were baked in every army's look) and the game stopped at startup.
#include <doctest/doctest.h>

#include <cmath>
#include <fstream>

#include <nlohmann/json.hpp>

#include "pioneer/assets/placeholder_art.hpp"
#include "pioneer/assets/voxel.hpp"
#include "pioneer/core/jobs.hpp"
#include "pioneer/map/town_catalog.hpp"
#include "pioneer/sim/unit_types.hpp"

using namespace pioneer;

namespace {
nlohmann::json rulesFile(const char* file) {
  std::ifstream in(std::string(LEGION_RULES_DIR) + file);
  REQUIRE(in.good());
  return nlohmann::json::parse(in, nullptr, true, true);
}
}  // namespace

TEST_CASE("art: the shipped armies' sprites fit the atlas, and every unit has art") {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  std::string err;
  REQUIRE_MESSAGE(loadRuleSet(rulesFile("weapons.json"), rulesFile("units.json"), rulesFile("buildings.json"),
                              rulesFile("factions.json"), weapons, types, err),
                  err);
  jobs::init(0);
  ArtOptions o;
  addArmyArt(o, types);
  REQUIRE(o.factions.size() >= 3);
  SpriteCatalog cat;
  REQUIRE_MESSAGE(buildPlaceholderArt(cat, err, o), err);
  CHECK(cat.atlas.w <= 8192);
  // As the game finds it: the army's own look, else the first one's.
  const std::string first = o.factions.front().id;
  for (const UnitTypeDef& t : types.all()) {
    const bool found = cat.units.count(t.model + "@" + t.faction) || cat.units.count(t.model + "@" + first);
    CHECK_MESSAGE(found, t.id << " (" << t.model << ")");
  }
  // The town set (9.28): every prop kind has art, and every civilian building's model is as big as its footprint
  // (twelve voxels a tile), so a building turned to its street covers the tiles the simulation gives it.
  for (int k = 0; k < static_cast<int>(PropKind::Count); ++k)
    CHECK_MESSAGE(!cat.props[static_cast<size_t>(k)].empty(), propKindId(static_cast<PropKind>(k)));
  int checked = 0;
  for (const UnitTypeDef& t : types.all()) {
    if (t.faction != "neutral" || townPieceIndex(t.id.c_str()) < 0) continue;
    auto a = cat.units.find(t.model + "@" + first);
    if (a == cat.units.end()) continue;
    const AtlasFrame& f = cat.frames[static_cast<size_t>(a->second.body.first)];
    if (!f.voxel || std::abs(f.voxel->voxelTiles - 1.0f / 12.0f) > 1e-4f) continue;
    CAPTURE(t.id);
    CHECK(f.voxel->model.sizeX() == t.footW * 12);
    CHECK(f.voxel->model.sizeY() == t.footH * 12);
    ++checked;
  }
  CHECK(checked == static_cast<int>(townPieces().size()));
  // Field camps (9.20): an army's base buildings also come under canvas, in its own look.
  for (const char* army : {"usa", "gbr", "ger"})
    for (const char* model : {"yard", "barracks", "factory", "power", "refinery", "post_office", "logistics_warehouse",
                              "logistics_office", "bunker"})
      CHECK_MESSAGE(cat.units.count(std::string(model) + "_camp@" + army), model << " for " << army);
}
