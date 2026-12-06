// Pioneer Engine - the armies as data. See factions.hpp.
#include "pioneer/sim/factions.hpp"

#include "pioneer/map/map.hpp"

#include "pioneer/sim/ai.hpp"

#include "pioneer/core/content.hpp"

namespace pioneer {

int AiDoctrine::weightFor(const std::string& unitId, const std::string& model) const {
  int byModel = -1;
  for (const auto& [key, w] : weights) {
    if (key == unitId) return w;
    if (key == model) byModel = w;
  }
  return byModel >= 0 ? byModel : 1;
}

namespace {
bool readDoctrine(const nlohmann::json& j, AiDoctrine& d, std::string& error) {
  if (!j.is_object()) {
    error = "\"doctrine\" must be an object";
    return false;
  }
  d.infantryShare = j.value("infantryShare", d.infantryShare);
  d.waveScale = j.value("waveScale", d.waveScale);
  d.stream = j.value("stream", d.stream);
  d.fortify = j.value("fortify", d.fortify);
  d.raidSize = j.value("raidSize", d.raidSize);
  d.regroupLoss = j.value("regroupLoss", d.regroupLoss);
  d.guns = j.value("guns", d.guns);
  d.callIns = j.value("callIns", d.callIns);
  d.night = j.value("night", d.night);
  if (d.infantryShare < 0 || d.infantryShare > 100 || d.waveScale <= 0 || d.fortify < 0 || d.fortify > 3 ||
      d.raidSize < 0 || d.regroupLoss < 0 || d.regroupLoss > 100 || d.guns < 0 || d.callIns < 0 || d.callIns > 3 ||
      d.night < 0 || d.night > 3) {
    error = "doctrine value out of range";
    return false;
  }
  if (j.contains("weights")) {
    if (!j["weights"].is_object()) {
      error = "doctrine \"weights\" must be an object of numbers";
      return false;
    }
    for (auto it = j["weights"].begin(); it != j["weights"].end(); ++it) {
      if (!it.value().is_number_integer() || it.value().get<int>() < 0) {
        error = "doctrine weight '" + it.key() + "' must be a whole number, 0 or more";
        return false;
      }
      d.weights.emplace_back(it.key(), it.value().get<int>());
    }
  }
  // How often each personality of the computer player is drawn for this army
  // when the skirmish leaves it to chance (9.20); unlisted ones weigh 1.
  if (j.contains("personalities")) {
    if (!j["personalities"].is_object()) {
      error = "doctrine \"personalities\" must be an object of numbers";
      return false;
    }
    d.personalities.clear();
    for (auto it = j["personalities"].begin(); it != j["personalities"].end(); ++it) {
      AiPersonality known;
      if (!parseAiPersonality(it.key(), known)) {
        error = "unknown personality '" + it.key() + "' (combined, blitz, broad_front, raider, defence, artillery, infantry, air_power)";
        return false;
      }
      if (!it.value().is_number_integer() || it.value().get<int>() < 0) {
        error = "personality weight '" + it.key() + "' must be a whole number, 0 or more";
        return false;
      }
      d.personalities.emplace_back(it.key(), it.value().get<int>());
    }
  }
  return true;
}
}  // namespace

bool FactionRegistry::loadJson(const nlohmann::json& doc, std::string& error) {
  defs_.clear();
  combo_.clear();
  if (doc.is_null() || (doc.is_object() && !doc.contains("factions"))) return true;
  if (!doc.is_object() || !doc["factions"].is_array()) {
    error = "missing \"factions\" array";
    return false;
  }
  nlohmann::json list = doc["factions"];
  if (!resolveRuleBases(list, error)) return false;
  for (const auto& f : list) {
    FactionDef d;
    if (!f.is_object() || !f.contains("id") || !f["id"].is_string()) {
      error = "a faction without an \"id\"";
      return false;
    }
    d.id = f["id"].get<std::string>();
    if (find(d.id) >= 0) {
      error = "faction '" + d.id + "' is listed twice";
      return false;
    }
    try {
      d.name = f.value("name", d.id);
      d.adjective = f.value("adjective", d.name);
      d.army = f.value("army", d.name);
      d.shortName = f.value("short", d.adjective);
      d.playable = f.value("playable", true);
      d.insignia = f.value("insignia", std::string());
      d.voices = f.value("voices", std::string());
      if (f.contains("music")) d.music = f["music"].get<std::vector<std::string>>();
      if (f.contains("doctrine") && !readDoctrine(f["doctrine"], d.doctrine, error)) {
        error = "faction '" + d.id + "': " + error;
        return false;
      }
      if (f.contains("theme")) d.theme = f["theme"];
      if (f.contains("look")) d.look = f["look"];
      if (f.contains("biomeLooks")) {
        if (!f["biomeLooks"].is_object() || d.look.is_null()) {
          error = "faction '" + d.id + "': \"biomeLooks\" is an object of looks by biome, beside a \"look\"";
          return false;
        }
        for (const auto& [biome, part] : f["biomeLooks"].items()) {
          nlohmann::json merged = d.look;
          merged.merge_patch(part);
          d.biomeLooks.push_back({biome, merged});
        }
      }
      if (f.contains("camp")) {
        const nlohmann::json& c = f["camp"];
        if (c.is_string() && c.get<std::string>() == "all") {
          d.camp = {"all"};
        } else if (c.is_array()) {
          for (const auto& b : c) {
            Biome parsed;
            if (!b.is_string() || !parseBiome(b.get<std::string>(), parsed)) {
              error = "faction '" + d.id + "': \"camp\" lists biomes (temperate, winter, desert, tropical, urban) or is \"all\"";
              return false;
            }
            d.camp.push_back(b.get<std::string>());
          }
        } else {
          error = "faction '" + d.id + "': \"camp\" lists biomes (temperate, winter, desert, tropical, urban) or is \"all\"";
          return false;
        }
      }
    } catch (const nlohmann::json::exception& e) {
      error = "faction '" + d.id + "': " + e.what();
      return false;
    }
    defs_.push_back(std::move(d));
  }
  return true;
}

int FactionRegistry::find(const std::string& id) const {
  for (size_t i = 0; i < defs_.size(); ++i)
    if (defs_[i].id == id) return static_cast<int>(i);
  return -1;
}

const FactionDef* FactionRegistry::get(const std::string& id) const {
  const int i = find(id);
  return i < 0 ? nullptr : &defs_[static_cast<size_t>(i)];
}

std::vector<const FactionDef*> FactionRegistry::playable() const {
  std::vector<const FactionDef*> out;
  for (const FactionDef& d : defs_)
    if (d.playable) out.push_back(&d);
  return out;
}

int FactionRegistry::playableIndex(const std::string& id) const {
  int i = 0;
  for (const FactionDef& d : defs_) {
    if (!d.playable) continue;
    if (d.id == id) return i;
    ++i;
  }
  return 0;
}

std::string FactionRegistry::playableId(int i) const {
  const std::vector<const FactionDef*> p = playable();
  if (i < 0 || i >= static_cast<int>(p.size())) return p.empty() ? std::string() : p.front()->id;
  return p[static_cast<size_t>(i)]->id;
}

std::string FactionRegistry::nameOf(const std::string& id) const {
  const FactionDef* d = get(id);
  return d ? d->name : id;
}

const char* FactionRegistry::comboItems() const {
  combo_.clear();
  for (const FactionDef* d : playable()) {
    combo_ += d->name;
    combo_ += '\0';
  }
  combo_ += '\0';
  return combo_.c_str();
}

const AiDoctrine& FactionRegistry::doctrineOf(const std::string& id) const {
  const FactionDef* d = get(id);
  return d ? d->doctrine : defaultDoctrine_;
}

}  // namespace pioneer
