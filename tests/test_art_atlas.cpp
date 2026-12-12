// The sprite atlas (0.9.9): every army's art, baked from the shipped rules,
// fits the one 8192x8192 atlas the game packs it into. 0.9.8 did not (civilian
// buildings were baked in every army's look) and the game stopped at startup.
#include <doctest/doctest.h>

#include <algorithm>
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
  struct StopJobs { ~StopJobs() { jobs::system().stop(); } } stopJobs;  // later tests expect one thread
  ArtOptions o;
  addArmyArt(o, types);
  REQUIRE(o.factions.size() >= 3);
  SpriteCatalog cat;
  REQUIRE_MESSAGE(buildPlaceholderArt(cat, err, o), err);
  REQUIRE(!cat.pages.empty());
  for (const Image& pg : cat.pages) CHECK(pg.w <= 8192);
  // The white block and the selection rings stay on the first page (drawn among everything, every frame).
  for (int i : {cat.white, cat.selectSmall, cat.selectLarge, cat.moveMarker}) CHECK(cat.frames[static_cast<size_t>(i)].page == 0);
  for (const AtlasFrame& f : cat.frames) CHECK(f.page < static_cast<int>(cat.pages.size()));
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

// 9.29: the atlas in pages. What fits one page stays on one; more spills the tallest sprites onto further pages,
// pinned ones never move, and no two sprites on a page overlap.
TEST_CASE("art: the atlas packs into pages, tallest sprites spilling over") {
  AtlasBuilder ab;
  for (int i = 0; i < 40; ++i) {
    Image im(60 + (i % 7) * 10, 40 + (i * 37) % 200);
    for (auto& p : im.px) p = {static_cast<uint8_t>(i), 1, 2, 255};
    ab.add(std::move(im), 0, 0);
  }
  Image white(4, 4);
  const int pinned = ab.add(std::move(white));
  ab.pin(pinned);
  std::vector<Image> pages;
  std::vector<AtlasFrame> frames;
  // Roomy: one page, the smallest size that holds it.
  REQUIRE(ab.buildPages(8192, 4, pages, frames));
  CHECK(pages.size() == 1);
  CHECK(pages[0].w == 1024);
  for (const AtlasFrame& f : frames) CHECK(f.page == 0);
  // Tight: pages of 512 at most.
  REQUIRE(ab.buildPages(512, 8, pages, frames));
  CHECK(pages.size() > 1);
  CHECK(frames[static_cast<size_t>(pinned)].page == 0);
  // The tallest go first: nothing on page 0 is taller than anything on a later page.
  int shortestLater = 1 << 30, tallestFirst = 0;
  for (size_t i = 0; i + 1 < frames.size(); ++i) {
    if (frames[i].page == 0) tallestFirst = std::max(tallestFirst, frames[i].h);
    else shortestLater = std::min(shortestLater, frames[i].h);
  }
  CHECK(tallestFirst <= shortestLater);
  // Every sprite's pixels are where its frame says, on its page.
  for (size_t i = 0; i < frames.size(); ++i) {
    const AtlasFrame& f = frames[i];
    const Image& pg = pages[static_cast<size_t>(f.page)];
    const int x = static_cast<int>(std::lround(f.u0 * pg.w)), y = static_cast<int>(std::lround(f.v0 * pg.h));
    if (i + 1 < frames.size()) CHECK(pg.at(x + 1, y + 1).r == static_cast<uint8_t>(i));
  }
  // Too little room in all: refused.
  CHECK_FALSE(ab.buildPages(512, 1, pages, frames));
}
