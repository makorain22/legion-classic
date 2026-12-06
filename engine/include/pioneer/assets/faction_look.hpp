#pragma once
// Pioneer Engine - how an army looks in the voxel art (Milestone 9.16): its
// colours, the soldiers' kit and which family of vehicles, aircraft and
// buildings it fields. Read from the "look" of each entry of factions.json,
// so a new army is data: the Commonwealth can field Shermans in British kit,
// the French American vehicles in their own colours.
//
//   "look": {
//     "base": [92, 82, 60], "uniform": [124, 106, 72], "helmet": [82, 86, 60],
//     "camouflage": [[72, 74, 52], [60, 56, 44]],   // patches over the base colour, or
//     "fade": [[72, 74, 52], [60, 56, 44]],         // plain paint, faded and touched up in these
//     "webbing": [56, 50, 40], "blanket": [86, 84, 70], "cap": [76, 80, 72],
//     "helmetShape": "brodie", "crewHat": "beret", "antiTank": "rocket",
//     "marking": "flash", "wingMarking": "roundel",   // also maple, lorraine, cocarde (9.17)
//     "vehicles": "british", "aircraft": "british", "buildings": "british",
//     "families": {"tank": "american"},              // one slot from another family
//     "helmetCover": [[90, 104, 62], [120, 100, 66]]  // camouflage helmet covers (9.18)
//   }
//
// Every model is baked once per look as "<model>@<faction id>".

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "pioneer/assets/image.hpp"

namespace pioneer {

// A family of designs: which tank a "tank" is, which aircraft fly, how the
// base is built.
// Japanese (9.18): Ha-Go, Chi-Ha and Ho-Ni, the Te-Ke, the Ho-Ha, Zeros and Bettys.
enum class ArtStyle : uint8_t { German, Soviet, British, American, Japanese, Count };
const char* artStyleId(ArtStyle s);  // "german"
bool artStyleFromId(const std::string& id, ArtStyle& out);

// Type90 (9.18): the Japanese helmet, low and round with the star in front and a cloth neck flap.
enum class HelmetShape : uint8_t { Flared, Round, Brodie, M1, Type90 };  // Stahlhelm, SSh-40, Brodie, M1, Type 90
enum class CrewHat : uint8_t { Cap, Padded, Beret, Tanker };        // tank crews in their hatches
enum class AntiTankKit : uint8_t { Rocket, Rifle, Bazooka };        // what an anti-tank team carries
// Maple: a red maple leaf (Canadian); Lorraine: the Free French cross of Lorraine; Cocarde: the French roundel,
// blue in the centre (9.17).
// Sun (9.18): the hinomaru, a red disc on white.
enum class Marking : uint8_t { None, Cross, Star, Flash, WhiteStar, Roundel, StarBar, Maple, Lorraine, Cocarde, Sun };

struct FactionLook {
  std::string id;  // the faction id: sprites are "<model>@<id>"
  Rgba base{118, 108, 76, 255}, uniform{74, 80, 70, 255}, helmet{66, 72, 64, 255};
  bool camo = false;  // camouflage patches over the base colour
  Rgba camoA{64, 74, 48, 255}, camoB{84, 58, 42, 255};
  Rgba webbing{56, 50, 40, 255}, blanket{86, 84, 70, 255}, cap{76, 80, 72, 255};
  Rgba tent{120, 116, 88, 255};  // the canvas of its field camps (9.20): olive drab, khaki, Afrika Korps sand
  // Camouflage helmet covers (9.18, the Marines' reversible covers): two colours in blotches over the helmet.
  bool helmetCover = false;
  Rgba coverA{90, 104, 62, 255}, coverB{120, 100, 66, 255};
  HelmetShape helmetShape = HelmetShape::Flared;
  CrewHat crewHat = CrewHat::Cap;
  AntiTankKit antiTank = AntiTankKit::Rocket;
  Marking marking = Marking::Cross;      // on vehicles
  Marking wingMarking = Marking::Cross;  // on aircraft
  ArtStyle vehicles = ArtStyle::German, aircraft = ArtStyle::German, buildings = ArtStyle::German;
  // Slots taken from another family than `vehicles`: "tank", "light_tank",
  // "heavy_tank", "tank_destroyer", "artillery", "halftrack", "scoutcar",
  // "truck", "mcv".
  std::vector<std::pair<std::string, ArtStyle>> families;

  ArtStyle styleFor(const std::string& slot) const {
    for (const auto& [s, st] : families)
      if (s == slot) return st;
    return vehicles;
  }
};

// Reads a "look" object. Unknown names and malformed colours are errors;
// anything left out keeps the defaults above.
bool factionLookFromJson(const std::string& id, const nlohmann::json& look, FactionLook& out, std::string& error);

}  // namespace pioneer
