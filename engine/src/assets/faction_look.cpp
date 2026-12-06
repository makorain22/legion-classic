// Pioneer Engine - reading an army's look from data. See faction_look.hpp.
#include "pioneer/assets/faction_look.hpp"

#include <nlohmann/json.hpp>

namespace pioneer {

namespace {
const char* const kStyleIds[] = {"german", "soviet", "british", "american", "japanese"};
constexpr size_t kStyles = sizeof(kStyleIds) / sizeof(kStyleIds[0]);

bool readColour(const nlohmann::json& j, const char* key, Rgba& out, std::string& error) {
  if (!j.contains(key)) return true;
  const nlohmann::json& c = j[key];
  if (!c.is_array() || (c.size() != 3 && c.size() != 4)) {
    error = std::string("\"") + key + "\" must be [r, g, b]";
    return false;
  }
  int v[4] = {0, 0, 0, 255};
  for (size_t i = 0; i < c.size(); ++i) {
    if (!c[i].is_number_integer() || c[i].get<int>() < 0 || c[i].get<int>() > 255) {
      error = std::string("\"") + key + "\": channels are whole numbers 0..255";
      return false;
    }
    v[i] = c[i].get<int>();
  }
  out = {static_cast<uint8_t>(v[0]), static_cast<uint8_t>(v[1]), static_cast<uint8_t>(v[2]), static_cast<uint8_t>(v[3])};
  return true;
}

template <class E, size_t N>
bool readName(const nlohmann::json& j, const char* key, const char* const (&names)[N], E& out, std::string& error) {
  if (!j.contains(key)) return true;
  if (!j[key].is_string()) {
    error = std::string("\"") + key + "\" must be a name";
    return false;
  }
  const std::string v = j[key].get<std::string>();
  for (size_t i = 0; i < N; ++i)
    if (v == names[i]) {
      out = static_cast<E>(i);
      return true;
    }
  error = std::string("\"") + key + "\": unknown '" + v + "' (one of";
  for (size_t i = 0; i < N; ++i) error += std::string(i ? ", " : " ") + names[i];
  error += ")";
  return false;
}
}  // namespace

const char* artStyleId(ArtStyle s) { return kStyleIds[static_cast<size_t>(s) % kStyles]; }

bool artStyleFromId(const std::string& id, ArtStyle& out) {
  for (size_t i = 0; i < kStyles; ++i)
    if (id == kStyleIds[i]) {
      out = static_cast<ArtStyle>(i);
      return true;
    }
  return false;
}

bool factionLookFromJson(const std::string& id, const nlohmann::json& j, FactionLook& out, std::string& error) {
  out = FactionLook{};
  out.id = id;
  if (j.is_null()) return true;
  if (!j.is_object()) {
    error = "\"look\" must be an object";
    return false;
  }
  static const char* const helmets[] = {"flared", "round", "brodie", "m1", "type90"};
  static const char* const hats[] = {"cap", "padded", "beret", "tanker"};
  static const char* const antiTank[] = {"rocket", "rifle", "bazooka"};
  static const char* const marks[] = {"none",    "cross", "star",     "flash",   "white_star",
                                      "roundel", "star_bar", "maple", "lorraine", "cocarde", "sun"};
  if (!readColour(j, "base", out.base, error) || !readColour(j, "uniform", out.uniform, error) ||
      !readColour(j, "helmet", out.helmet, error) || !readColour(j, "webbing", out.webbing, error) ||
      !readColour(j, "blanket", out.blanket, error) || !readColour(j, "cap", out.cap, error) ||
      !readColour(j, "tent", out.tent, error) ||
      !readName(j, "helmetShape", helmets, out.helmetShape, error) || !readName(j, "crewHat", hats, out.crewHat, error) ||
      !readName(j, "antiTank", antiTank, out.antiTank, error) || !readName(j, "marking", marks, out.marking, error) ||
      !readName(j, "vehicles", kStyleIds, out.vehicles, error))
    return false;
  out.wingMarking = out.marking;
  out.aircraft = out.buildings = out.vehicles;
  if (!readName(j, "wingMarking", marks, out.wingMarking, error) || !readName(j, "aircraft", kStyleIds, out.aircraft, error) ||
      !readName(j, "buildings", kStyleIds, out.buildings, error))
    return false;
  // Two colours: "camouflage" paints patches of them over the base colour;
  // "fade" (plain paint) uses them only for faded and touched-up spots.
  for (const char* key : {"fade", "camouflage", "helmetCover"}) {
    if (!j.contains(key) || j[key].is_null()) continue;
    const nlohmann::json& c = j[key];
    if (!c.is_array() || c.size() != 2) {
      error = std::string("\"") + key + "\" must be two colours: [[r, g, b], [r, g, b]]";
      return false;
    }
    const nlohmann::json pair = {{"a", c[0]}, {"b", c[1]}};
    const bool cover = std::string(key) == "helmetCover";
    if (!readColour(pair, "a", cover ? out.coverA : out.camoA, error) || !readColour(pair, "b", cover ? out.coverB : out.camoB, error)) {
      error = std::string("\"") + key + "\": " + error;
      return false;
    }
    if (std::string(key) == "camouflage") out.camo = true;
    if (cover) out.helmetCover = true;
  }
  if (j.contains("families")) {
    if (!j["families"].is_object()) {
      error = "\"families\" must be an object: slot -> family";
      return false;
    }
    for (auto it = j["families"].begin(); it != j["families"].end(); ++it) {
      ArtStyle st;
      if (!it.value().is_string() || !artStyleFromId(it.value().get<std::string>(), st)) {
        error = "\"families\": '" + it.key() + "' needs one of german, soviet, british, american, japanese";
        return false;
      }
      out.families.emplace_back(it.key(), st);
    }
  }
  return true;
}

}  // namespace pioneer
