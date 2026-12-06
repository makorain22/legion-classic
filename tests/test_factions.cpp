// Armies as data (Milestone 9.16): factions.json, rule inheritance and the
// voxel looks.
#include <doctest/doctest.h>

#include <fstream>

#include <nlohmann/json.hpp>

#include "pioneer/assets/faction_look.hpp"
#include "pioneer/core/content.hpp"
#include "pioneer/sim/unit_types.hpp"

using namespace pioneer;
using nlohmann::json;

namespace {
json readRules(const char* file) {
  std::ifstream in(std::string(LEGION_RULES_DIR) + file);
  REQUIRE(in.good());
  return json::parse(in, nullptr, true, true);
}

struct GameRules {
  WeaponRegistry weapons;
  UnitTypeRegistry types;
  GameRules() {
    std::string err;
    REQUIRE_MESSAGE(loadRuleSet(readRules("weapons.json"), readRules("units.json"), readRules("buildings.json"),
                                readRules("factions.json"), weapons, types, err),
                    err);
  }
};
}  // namespace

TEST_CASE("factions: the armies, their order, doctrines and names come from factions.json") {
  GameRules r;
  const FactionRegistry& f = r.types.factions();
  REQUIRE(f.playableCount() >= 3);
  CHECK(f.playableId(0) == "ger");
  CHECK(f.playableId(1) == "rus");
  CHECK(f.playableId(2) == "gbr");
  CHECK(f.playableIndex("rus") == 1);
  CHECK(f.playableIndex("nobody") == 0);  // unknown: the first
  CHECK(f.nameOf("gbr") == "Britain");
  CHECK(f.nameOf("martians") == "martians");
  // Civilians are listed but nobody plays them.
  REQUIRE(f.get("neutral") != nullptr);
  CHECK_FALSE(f.get("neutral")->playable);
  for (const FactionDef* d : f.playable()) CHECK(d->id != "neutral");
  // The combo string: names one after another, ending in two NULs.
  const char* combo = f.comboItems();
  CHECK(std::string(combo) == "Germany");
  CHECK(std::string(combo + 8) == "Russia");
  // Doctrines: the Soviets stream reinforcements and favour riflemen and T-34s.
  const AiDoctrine& rus = f.doctrineOf("rus");
  CHECK(rus.stream);
  CHECK(rus.infantryShare == 65);
  CHECK(rus.weightFor("rus_rifleman", "rifleman") == 3);
  CHECK(rus.weightFor("rus_medium_tank", "tank") == 3);
  CHECK(rus.weightFor("rus_sniper", "sniper") == 1);  // unlisted
  CHECK(f.doctrineOf("gbr").guns == 1);
  CHECK(f.doctrineOf("ger").fortify == 2);
  // An army the file doesn't list plays with the default doctrine.
  const AiDoctrine& none = f.doctrineOf("martians");
  CHECK(none.infantryShare == AiDoctrine{}.infantryShare);
  CHECK(none.weights.empty());
  // Voices and themes.
  CHECK(f.get("ger")->voices == "de");
  CHECK(f.get("gbr")->insignia == "roundel");
  CHECK(f.get("rus")->theme.contains("plate"));
}

TEST_CASE("factions: where each army lives under canvas and where it builds (9.20)") {
  FactionRegistry f;
  std::string err;
  REQUIRE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "camp": "all"}, {"id": "b", "camp": ["desert", "tropical"]}, {"id": "c"}]})"), err));
  CHECK(f.get("a")->campsIn("winter"));
  CHECK(f.get("b")->campsIn("desert"));
  CHECK_FALSE(f.get("b")->campsIn("temperate"));
  CHECK_FALSE(f.get("c")->campsIn("desert"));
  // The shipped armies: the Americans and Commonwealth abroad everywhere, the
  // British but in Egypt, the Afrika Korps in the desert, the Soviets at home.
  FactionRegistry real;
  std::ifstream in(std::string(LEGION_RULES_DIR) + "factions.json");
  REQUIRE(in.good());
  REQUIRE_MESSAGE(real.loadJson(json::parse(in, nullptr, true, true), err), err);
  CHECK(real.get("usa")->campsIn("temperate"));
  CHECK(real.get("usmc")->campsIn("tropical"));
  CHECK(real.get("cw")->campsIn("desert"));
  CHECK(real.get("gbr")->campsIn("temperate"));
  CHECK_FALSE(real.get("gbr")->campsIn("desert"));
  CHECK(real.get("ger")->campsIn("desert"));
  CHECK_FALSE(real.get("ger")->campsIn("temperate"));
  CHECK_FALSE(real.get("rus")->campsIn("winter"));
  CHECK_FALSE(real.get("jpn")->campsIn("tropical"));
}

TEST_CASE("factions: a unit id in the weights wins over its model") {
  FactionRegistry f;
  std::string err;
  REQUIRE_MESSAGE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "doctrine": {"weights": {"tank": 3, "a_tank": 0}}}]})"),
                             err),
                  err);
  CHECK(f.doctrineOf("a").weightFor("a_tank", "tank") == 0);
  CHECK(f.doctrineOf("a").weightFor("a_other_tank", "tank") == 3);
}

TEST_CASE("factions: broken entries are refused with a reason") {
  FactionRegistry f;
  std::string err;
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"id": "a"}, {"id": "a"}]})"), err));
  CHECK(err.find("twice") != std::string::npos);
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "doctrine": {"fortify": 7}}]})"), err));
  CHECK(err.find("'a'") != std::string::npos);
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "doctrine": {"weights": {"tank": "lots"}}}]})"), err));
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"name": "Nobody"}]})"), err));
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": {"id": "a"}})"), err));
  // Field camps (9.20): biome ids or "all".
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "camp": ["jungle"]}]})"), err));
  CHECK(err.find("camp") != std::string::npos);
  CHECK_FALSE(f.loadJson(json::parse(R"({"factions": [{"id": "a", "camp": true}]})"), err));
  // No file at all is fine: the armies are only names then.
  CHECK(f.loadJson(json(), err));
  CHECK(f.size() == 0);
  CHECK(f.playableId(0).empty());
}

TEST_CASE("rule inheritance: an entry built on another changes only what it names") {
  json list = json::parse(R"([
    {"id": "gbr_rifleman", "faction": "gbr", "model": "rifleman", "health": 100, "speed": 10,
     "weapons": ["rifle"], "turret": {"turnTicks": 2}, "description": "Tommies."},
    {"id": "can_rifleman", "base": "gbr_rifleman", "faction": "can", "health": 110},
    {"id": "can_veteran", "base": "can_rifleman", "speed": 11, "turret": {"extra": 1}},
    {"id": "aus_rifleman", "base": "gbr_rifleman", "weapons": ["owen_gun"]}
  ])");
  std::string err;
  REQUIRE_MESSAGE(resolveRuleBases(list, err), err);
  CHECK(list[1]["model"] == "rifleman");
  CHECK(list[1]["faction"] == "can");
  CHECK(list[1]["health"] == 110);
  CHECK(list[1]["speed"] == 10);
  CHECK_FALSE(list[1].contains("base"));
  CHECK(list[1]["id"] == "can_rifleman");
  // Chains: the veteran has the Canadian's health and its own speed;
  // objects merge key by key.
  CHECK(list[2]["health"] == 110);
  CHECK(list[2]["speed"] == 11);
  CHECK(list[2]["turret"]["turnTicks"] == 2);
  CHECK(list[2]["turret"]["extra"] == 1);
  // Lists are replaced, not merged.
  CHECK(list[3]["weapons"] == json::array({"owen_gun"}));
  CHECK(list[0]["health"] == 100);  // the base is untouched
}

TEST_CASE("rule inheritance: loops and missing bases are errors") {
  std::string err;
  json loop = json::parse(R"([{"id": "a", "base": "b"}, {"id": "b", "base": "a"}])");
  CHECK_FALSE(resolveRuleBases(loop, err));
  CHECK(err.find("back to itself") != std::string::npos);
  json self = json::parse(R"([{"id": "a", "base": "a"}])");
  CHECK_FALSE(resolveRuleBases(self, err));
  json missing = json::parse(R"([{"id": "a", "base": "nobody"}])");
  CHECK_FALSE(resolveRuleBases(missing, err));
  CHECK(err.find("unknown 'nobody'") != std::string::npos);
  json notString = json::parse(R"([{"id": "a"}, {"id": "b", "base": 3}])");
  CHECK_FALSE(resolveRuleBases(notString, err));
}

TEST_CASE("rule inheritance: units, weapons and call-ins load through it, and a mod's change reaches the copies") {
  json weapons = json::parse(R"({"warheads": {"ap": {}}, "weapons": [
    {"id": "gun", "damage": 40, "range": 6, "cooldown": 30, "warhead": "ap"},
    {"id": "long_gun", "base": "gun", "range": 9}]})");
  json units = json::parse(R"({"units": [
    {"id": "a_tank", "faction": "a", "model": "tank", "health": 400, "armor": "medium", "weapons": ["gun"], "cost": 900},
    {"id": "b_tank", "base": "a_tank", "faction": "b", "weapons": ["long_gun"]}]})");
  json buildings = json::parse(R"({"units": []})");
  WeaponRegistry w;
  UnitTypeRegistry t;
  std::string err;
  REQUIRE_MESSAGE(loadRuleSet(weapons, units, buildings, w, t, err), err);
  const UnitTypeDef& b = t.get(t.find("b_tank"));
  CHECK(b.faction == "b");
  CHECK(b.maxHealth == 400);
  CHECK(b.cost == 900);
  CHECK(b.armor == ArmorClass::Medium);
  CHECK(w.get(b.weapons[0]).id == "long_gun");
  CHECK(w.get(b.weapons[0]).damage == 40);
  CHECK(w.get(b.weapons[0]).range > w.get(w.find("gun")).range);
  // A mod changes the base: the copy follows (bases are resolved after merging).
  mergeRules(units, json::parse(R"({"units": [{"id": "a_tank", "health": 500}]})"));
  REQUIRE_MESSAGE(loadRuleSet(weapons, units, buildings, w, t, err), err);
  CHECK(t.get(t.find("b_tank")).maxHealth == 500);
  // A copy the mod changes keeps the rest of its base.
  mergeRules(units, json::parse(R"({"units": [{"id": "b_tank", "cost": 950}]})"));
  REQUIRE_MESSAGE(loadRuleSet(weapons, units, buildings, w, t, err), err);
  CHECK(t.get(t.find("b_tank")).cost == 950);
  CHECK(t.get(t.find("b_tank")).maxHealth == 500);
  // A broken base names the entry.
  json bad = json::parse(R"({"units": [{"id": "c_tank", "base": "z_tank"}]})");
  CHECK_FALSE(loadRuleSet(weapons, bad, buildings, w, t, err));
  CHECK(err.find("c_tank") != std::string::npos);
}

TEST_CASE("faction looks: every army's look parses, and a look reads its kit and families") {
  GameRules r;
  for (const FactionDef& f : r.types.factions().all()) {
    if (f.look.is_null()) continue;
    FactionLook look;
    std::string err;
    CHECK_MESSAGE(factionLookFromJson(f.id, f.look, look, err), (f.id + ": " + err));
    CHECK(look.id == f.id);
  }
  FactionLook ger, rus, gbr;
  std::string err;
  REQUIRE(factionLookFromJson("ger", r.types.factions().get("ger")->look, ger, err));
  REQUIRE(factionLookFromJson("rus", r.types.factions().get("rus")->look, rus, err));
  REQUIRE(factionLookFromJson("gbr", r.types.factions().get("gbr")->look, gbr, err));
  CHECK(ger.camo);
  CHECK_FALSE(rus.camo);  // plain paint, faded
  CHECK(rus.helmetShape == HelmetShape::Round);
  CHECK(rus.antiTank == AntiTankKit::Rifle);
  CHECK(gbr.crewHat == CrewHat::Beret);
  CHECK(gbr.marking == Marking::Flash);
  CHECK(gbr.wingMarking == Marking::Roundel);
  CHECK(gbr.styleFor("tank") == ArtStyle::British);
  CHECK(ger.aircraft == ArtStyle::German);  // follows "vehicles" unless given

  // One slot from another family: a Commonwealth army in British kit with Shermans.
  FactionLook can;
  REQUIRE_MESSAGE(factionLookFromJson("can", json::parse(R"({"vehicles": "british", "families": {"tank": "american"},
      "uniform": [120, 100, 70], "helmetShape": "brodie"})"), can, err), err);
  CHECK(can.styleFor("tank") == ArtStyle::American);
  CHECK(can.styleFor("light_tank") == ArtStyle::British);
  CHECK(can.uniform == Rgba{120, 100, 70, 255});
  CHECK(can.buildings == ArtStyle::British);
  // Mistakes are named.
  CHECK_FALSE(factionLookFromJson("x", json::parse(R"({"helmetShape": "pith"})"), can, err));
  CHECK(err.find("pith") != std::string::npos);
  CHECK_FALSE(factionLookFromJson("x", json::parse(R"({"base": [300, 0, 0]})"), can, err));
  CHECK_FALSE(factionLookFromJson("x", json::parse(R"({"camouflage": [[1, 2, 3]]})"), can, err));
  CHECK_FALSE(factionLookFromJson("x", json::parse(R"({"families": {"tank": "martian"}})"), can, err));
  CHECK(artStyleId(ArtStyle::American) == std::string("american"));
}

TEST_CASE("factions: the United States - its roster, base and call-ins are complete and its own") {
  GameRules r;
  const FactionDef* usa = r.types.factions().get("usa");
  REQUIRE(usa != nullptr);
  CHECK(usa->playable);
  CHECK(usa->doctrine.callIns >= 2);
  CHECK(usa->doctrine.guns == 1);  // (9.20 balance: one extra gun pit at home)
  CHECK(usa->voices == "en_us");
  int combat = 0, buildings = 0;
  for (const UnitTypeDef& d : r.types.all()) {
    if (d.faction != "usa") continue;
    if (d.isStructure()) ++buildings;
    else if (!d.weapons.empty()) ++combat;
    // Everything it needs is American: nothing built on a British entry still points at British buildings.
    for (int p : d.prereqs) CHECK_MESSAGE(r.types.get(p).faction == "usa", d.id);
    if (d.deploysTo >= 0) CHECK(r.types.get(d.deploysTo).faction == "usa");
    if (d.freeUnit >= 0) CHECK(r.types.get(d.freeUnit).faction == "usa");
  }
  CHECK(combat >= 16);  // riflemen to Pershings, Hellcat and Jackson both
  CHECK(buildings >= 20);
  for (const char* id : {"usa_rifleman", "usa_bar_team", "usa_mg_team", "usa_at_team", "usa_engineer", "usa_sniper",
                         "usa_scout_car", "usa_halftrack", "usa_light_tank", "usa_medium_tank", "usa_sherman_76",
                         "usa_tank_destroyer", "usa_jackson", "usa_artillery", "usa_calliope", "usa_heavy_tank",
                         "usa_long_tom", "usa_mcv", "usa_yard", "usa_barracks", "usa_factory", "usa_air_post"})
    CHECK_MESSAGE(r.types.find(id) >= 0, id);
  // Inheritance at work: the Sherman 76 is a Sherman with another gun.
  const UnitTypeDef& s75 = r.types.get(r.types.find("usa_medium_tank"));
  const UnitTypeDef& s76 = r.types.get(r.types.find("usa_sherman_76"));
  CHECK(s76.maxHealth == s75.maxHealth);
  CHECK(s76.armor == s75.armor);
  CHECK(r.weapons.get(s76.weapons[0]).id == "cannon_76m1");
  CHECK(r.weapons.get(s76.weapons[0]).damage > r.weapons.get(s75.weapons[0]).damage);
  CHECK(r.types.get(r.types.find("usa_jackson")).model == "m36");
  // Call-ins: eight, all American, the drops and landings bringing American men.
  const std::vector<int> calls = r.types.support().ofFaction("usa");
  CHECK(calls.size() == 8);
  for (int c : calls)
    for (const auto& [type, n] : r.types.support().get(c).units) CHECK(r.types.get(type).faction == "usa");
  // The look: olive drab, M1 helmets, bazookas, the white star, American vehicles.
  FactionLook look;
  std::string err;
  REQUIRE(factionLookFromJson("usa", usa->look, look, err));
  CHECK(look.helmetShape == HelmetShape::M1);
  CHECK(look.antiTank == AntiTankKit::Bazooka);
  CHECK(look.marking == Marking::WhiteStar);
  CHECK(look.wingMarking == Marking::StarBar);
  CHECK(look.styleFor("tank") == ArtStyle::American);
  CHECK(look.buildings == ArtStyle::American);
}

namespace {
// What every new army must be: its own buildings and men all the way down, eight call-ins bringing its own men.
void checkArmyComplete(const GameRules& r, const char* faction, int minCombat, int minBuildings) {
  int combat = 0, buildings = 0;
  for (const UnitTypeDef& d : r.types.all()) {
    if (d.faction != faction) continue;
    if (d.isStructure()) ++buildings;
    else if (!d.weapons.empty()) ++combat;
    for (int p : d.prereqs) CHECK_MESSAGE(r.types.get(p).faction == faction, d.id);
    if (d.deploysTo >= 0) CHECK_MESSAGE(r.types.get(d.deploysTo).faction == faction, d.id);
    if (d.freeUnit >= 0) CHECK_MESSAGE(r.types.get(d.freeUnit).faction == faction, d.id);
  }
  CHECK(combat >= minCombat);
  CHECK(buildings >= minBuildings);
  const std::vector<int> calls = r.types.support().ofFaction(faction);
  CHECK(calls.size() == 8);
  for (int c : calls) {
    for (int p : r.types.support().get(c).prereqs) CHECK(r.types.get(p).faction == faction);
    for (const auto& [type, n] : r.types.support().get(c).units) CHECK(r.types.get(type).faction == faction);
  }
}
}  // namespace

TEST_CASE("factions: the Commonwealth - Canadians, Australians, Gurkhas; Rams, Kangaroos and Wasps; night work") {
  GameRules r;
  const FactionDef* cw = r.types.factions().get("cw");
  REQUIRE(cw != nullptr);
  CHECK(cw->playable);
  CHECK(cw->insignia == "maple");
  CHECK(cw->doctrine.night == 3);
  CHECK(cw->doctrine.infantryShare >= 60);
  checkArmyComplete(r, "cw", 12, 20);
  for (const char* id : {"cw_rifleman", "cw_digger", "cw_gurkha", "cw_mg_team", "cw_at_team", "cw_engineer", "cw_scout_car",
                         "cw_wasp", "cw_kangaroo", "cw_ram", "cw_medium_tank", "cw_firefly", "cw_artillery", "cw_mcv",
                         "cw_yard", "cw_barracks", "cw_factory", "cw_air_post"})
    CHECK_MESSAGE(r.types.find(id) >= 0, id);
  auto get = [&](const char* id) -> const UnitTypeDef& { return r.types.get(r.types.find(id)); };
  // Gurkhas: night-trained, the kukri charge; the Wasp burns; the Kangaroo shelters the men beside it.
  CHECK(get("cw_gurkha").nightSight >= 50);
  CHECK(get("cw_gurkha").model == "gurkha");
  CHECK(r.types.abilitySlot(r.types.find("cw_gurkha"), r.types.abilities().find("kukri")) >= 0);
  CHECK(r.weapons.get(get("cw_wasp").weapons[0]).flame);
  CHECK(get("cw_kangaroo").escortCover > 0);
  CHECK(get("cw_kangaroo").armor == ArmorClass::Medium);
  CHECK(get("cw_digger").model == "digger");
  // Inheritance: the Commonwealth's riflemen are the British regulars.
  CHECK(get("cw_rifleman").maxHealth == get("gbr_rifleman").maxHealth);
  CHECK(get("cw_rifleman").weapons == get("gbr_rifleman").weapons);
  FactionLook look;
  std::string err;
  REQUIRE(factionLookFromJson("cw", cw->look, look, err));
  CHECK(look.helmetShape == HelmetShape::Brodie);
  CHECK(look.marking == Marking::Maple);
  CHECK(look.wingMarking == Marking::Roundel);
  CHECK(look.styleFor("tank") == ArtStyle::American);       // the Grizzly is a Sherman
  CHECK(look.styleFor("artillery") == ArtStyle::British);   // the Sexton
}

TEST_CASE("factions: France - legionnaires and goumiers, Somuas and the B1 bis beside Shermans; mobile columns") {
  GameRules r;
  const FactionDef* fra = r.types.factions().get("fra");
  REQUIRE(fra != nullptr);
  CHECK(fra->playable);
  CHECK(fra->insignia == "lorraine");
  CHECK(fra->doctrine.stream);
  CHECK(fra->doctrine.weightFor("fra_halftrack", "halftrack") >= 2);  // the columns ride in half-tracks
  checkArmyComplete(r, "fra", 12, 20);
  for (const char* id : {"fra_rifleman", "fra_legionnaire", "fra_goumier", "fra_mg_team", "fra_at_team", "fra_engineer",
                         "fra_scout_car", "fra_halftrack", "fra_somua", "fra_medium_tank", "fra_tank_destroyer", "fra_b1bis",
                         "fra_artillery", "fra_mcv", "fra_yard", "fra_barracks", "fra_factory", "fra_air_post"})
    CHECK_MESSAGE(r.types.find(id) >= 0, id);
  auto get = [&](const char* id) -> const UnitTypeDef& { return r.types.get(r.types.find(id)); };
  CHECK(get("fra_legionnaire").maxHealth > get("gbr_rifleman").maxHealth);  // the Legion takes more killing
  CHECK(get("fra_goumier").nightSight >= 50);
  CHECK(r.types.abilitySlot(r.types.find("fra_goumier"), r.types.abilities().find("raid")) >= 0);
  CHECK(get("fra_b1bis").armor == ArmorClass::Heavy);
  CHECK(get("fra_b1bis").weapons.size() == 2);   // the hull 75 and the turret 47
  CHECK(get("fra_somua").model == "somua");
  CHECK(get("fra_tank_destroyer").model == "m10");
  // Free French in American kit: the Sherman and the Priest are the American ones.
  CHECK(get("fra_medium_tank").maxHealth == get("usa_medium_tank").maxHealth);
  CHECK(get("fra_medium_tank").weapons == get("usa_medium_tank").weapons);
  FactionLook look;
  std::string err;
  REQUIRE(factionLookFromJson("fra", fra->look, look, err));
  CHECK(look.helmetShape == HelmetShape::M1);
  CHECK(look.antiTank == AntiTankKit::Bazooka);
  CHECK(look.marking == Marking::Lorraine);
  CHECK(look.wingMarking == Marking::Cocarde);
  CHECK(look.vehicles == ArtStyle::American);
}
