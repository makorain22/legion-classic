// 9.27: the list of unit portraits the unit panel can show (docs/PORTRAITS.md). Until one is drawn, the panel shows
// the unit's own model; a PNG dropped at the path listed takes its place.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "pioneer/sim/unit_types.hpp"
#include "pioneer/sim/weapons.hpp"

using namespace pioneer;

namespace {
std::string portraitsMarkdown(const UnitTypeRegistry& types) {
  std::ostringstream md;
  md << "# Unit portraits\n\n"
     << "The unit panel (bottom left, one unit selected) shows a portrait of the unit. Until one is drawn it shows the\n"
     << "unit's own model, lit on a dark backdrop. To put real art in, save a PNG at the path in the table: **256 x 320\n"
     << "pixels** (portrait, 4:5), the unit facing a little to the left, plain or transparent background. Any size of\n"
     << "that shape works; it is scaled to fit. Mods may add their own under `art/portraits/` in the mod's folder.\n\n"
     << "Generated from the rules by `tests/test_portraits.cpp` (run the tests once with `LEGION_WRITE_DOCS=1` after\n"
     << "adding units).\n";
  const auto& factions = types.factions();
  std::vector<std::string> armies;
  for (size_t i = 0; i < types.size(); ++i) {
    const UnitTypeDef& d = types.get(static_cast<int>(i));
    if (d.hidden || d.faction.empty() || d.faction == "neutral") continue;
    if (std::find(armies.begin(), armies.end(), d.faction) == armies.end()) armies.push_back(d.faction);
  }
  int count = 0;
  for (const std::string& army : armies) {
    const FactionDef* f = factions.get(army);
    md << "\n## " << (f && !f->name.empty() ? f->name : army) << " (`" << army << "`)\n\n";
    md << "| Unit id | Name | Kind | File |\n|---|---|---|---|\n";
    for (int pass = 0; pass < 2; ++pass)
      for (size_t i = 0; i < types.size(); ++i) {
        const UnitTypeDef& d = types.get(static_cast<int>(i));
        if (d.hidden || d.faction != army || d.isStructure() != (pass == 1)) continue;
        const char* kind = d.isStructure() ? "building" : d.infantry() ? "infantry" : "vehicle";
        md << "| `" << d.id << "` | " << d.name << " | " << kind << " | `content/art/portraits/" << d.id << ".png` |\n";
        ++count;
      }
  }
  md << "\n" << count << " portraits in all.\n";
  return md.str();
}
}  // namespace

TEST_CASE("portraits: docs/PORTRAITS.md lists every unit and building of every army") {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  std::string err;
  const std::string dir = LEGION_RULES_DIR;
  REQUIRE(weapons.loadFile(dir + "weapons.json", err));
  REQUIRE(types.loadFile(dir + "units.json", err));
  REQUIRE(types.loadFile(dir + "buildings.json", err));
  REQUIRE(types.loadFactionsFile(dir + "factions.json", err));
  REQUIRE(types.resolveWeapons(weapons, err));
  REQUIRE(types.resolveLinks(err));
  const std::string now = portraitsMarkdown(types);
  const std::string path = dir + "../../docs/PORTRAITS.md";
  if (std::getenv("LEGION_WRITE_DOCS")) std::ofstream(path, std::ios::binary) << now;
  std::ifstream in(path, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  std::string onDisk = ss.str();
  onDisk.erase(std::remove(onDisk.begin(), onDisk.end(), '\r'), onDisk.end());
  CHECK_MESSAGE(onDisk == now, "docs/PORTRAITS.md is out of date: run the tests once with LEGION_WRITE_DOCS=1");
  CHECK(now.find("`usa_artillery`") != std::string::npos);
}
