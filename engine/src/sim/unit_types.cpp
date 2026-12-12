#include "pioneer/sim/unit_types.hpp"
#include "pioneer/core/content.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr int kTicksPerSecond = 15;  // the simulation's TICKS_PER_SECOND (checked in simulation.cpp)
}

namespace pioneer {

const char* categoryName(UnitCategory c) {
  static const char* names[] = {"Infantry", "Vehicles", "Buildings", "Defences", "Fortifications"};
  return names[static_cast<int>(c) % static_cast<int>(UnitCategory::Count)];
}

namespace {
bool parseCategory(const std::string& s, UnitCategory& out) {
  if (s == "infantry") out = UnitCategory::Infantry;
  else if (s == "vehicle") out = UnitCategory::Vehicle;
  else if (s == "building") out = UnitCategory::Building;
  else if (s == "defense" || s == "defence") out = UnitCategory::Defense;
  else if (s == "fortification") out = UnitCategory::Fortification;
  else return false;
  return true;
}

bool parseLocomotor(const std::string& s, Locomotor& out) {
  if (s == "foot") out = Locomotor::Foot;
  else if (s == "wheeled") out = Locomotor::Wheeled;
  else if (s == "tracked") out = Locomotor::Tracked;
  else if (s == "amphibious") out = Locomotor::Amphibious;
  else return false;
  return true;
}
}  // namespace

bool UnitTypeRegistry::loadJson(const nlohmann::json& doc, std::string& error) {
  if (!doc.contains("units") || !doc["units"].is_array()) {
    error = "missing \"units\" array";
    return false;
  }
  nlohmann::json list = doc["units"];
  if (!resolveRuleBases(list, error)) return false;
  for (const auto& u : list) {
    UnitTypeDef d;
    try {
      d.id = u.at("id").get<std::string>();
      d.name = u.value("name", d.id);
      d.faction = u.value("faction", "");
      d.model = u.at("model").get<std::string>();
      d.speed = u.value("speed", d.speed);
      d.turnTicks = u.value("turnTicks", d.turnTicks);
      d.radius = u.value("radius", d.radius);
      d.animTicks = u.value("animTicks", d.animTicks);
      d.maxHealth = u.value("health", d.maxHealth);
      if (!parseArmor(u.value("armor", std::string("soft")), d.armor)) {
        error = "unit '" + d.id + "': unknown armor";
        return false;
      }
      if (u.contains("sight")) d.sight = static_cast<int32_t>(u["sight"].get<double>() * 256.0 + 0.5);
      if (u.contains("weapons")) d.weaponIds = u["weapons"].get<std::vector<std::string>>();
      if (u.contains("turret")) {
        d.turret = true;
        d.turretTurnTicks = u["turret"].value("turnTicks", 1);
      }
      if (!parseLocomotor(u.value("locomotor", "tracked"), d.locomotor)) {
        error = "unit '" + d.id + "': unknown locomotor";
        return false;
      }
      // Economy.
      d.cost = u.value("cost", 0);
      if (u.contains("buildTime")) d.buildTime = static_cast<int32_t>(u["buildTime"].get<double>() * 15.0 + 0.5);
      d.power = u.value("power", 0);
      d.builtAt = u.value("builtAt", "");
      if (u.contains("requires")) d.requiresIds = u["requires"].get<std::vector<std::string>>();
      d.capacity = u.value("capacity", 0);
      d.deploysToId = u.value("deploysTo", "");
      d.freeUnitId = u.value("freeUnit", "");
      d.convoy = std::clamp(u.value("convoy", 0), 0, 12);
      d.perYard = std::max(0, u.value("perYard", 0));
      if (u.contains("aura")) {
        d.auraRadius = static_cast<int32_t>(u["aura"].value("radius", 0.0) * 256.0 + 0.5);
        d.auraFireRate = std::clamp(u["aura"].value("fireRate", 0), 0, 100);
      }
      d.repair = u.value("repair", 0);
      d.garrison = u.value("garrison", 0);
      d.train = u.value("train", false);
      d.bridgeLift = std::clamp(u.value("bridgeLift", 0), 0, 256);
      d.nato = u.value("nato", std::string());
      d.scout = d.nato == "recon";
      d.income = u.value("income", 0);
      d.aiWeight = u.value("aiWeight", 1);
      d.group = u.value("group", std::string());
      d.description = u.value("description", std::string());
      // Structures.
      if (u.contains("footprint")) {
        d.footW = u["footprint"].at(0).get<int32_t>();
        d.footH = u["footprint"].at(1).get<int32_t>();
        if (d.footW < 1 || d.footH < 1 || d.footW > 8 || d.footH > 8) {
          error = "unit '" + d.id + "': footprint must be 1..8 tiles a side";
          return false;
        }
        d.speed = 0;
        d.turnTicks = 0;
        if (!u.contains("radius")) d.radius = std::max(d.footW, d.footH) * 128;
        d.blocks = 0xF;  // structures stop everyone unless told otherwise
        d.sight = static_cast<int32_t>(u.value("sight", 4.0) * 256.0 + 0.5);
      }
      if (u.contains("blocks")) {
        d.blocks = 0;
        for (const auto& b : u["blocks"]) {
          Locomotor l;
          if (!parseLocomotor(b.get<std::string>(), l)) {
            error = "unit '" + d.id + "': unknown locomotor in blocks";
            return false;
          }
          d.blocks |= static_cast<uint8_t>(1u << static_cast<int>(l));
        }
        // Amphibians go where tracks go on land (9.18): what stops tracks stops them.
        if (d.blocks & (1u << static_cast<int>(Locomotor::Tracked))) d.blocks |= 1u << static_cast<int>(Locomotor::Amphibious);
      }
      d.role = u.value("role", "");
      d.buildRadius = u.value("buildRadius", 0);
      d.cover = static_cast<uint8_t>(std::clamp(u.value("cover", 0), 0, 90));
      d.coverAround = static_cast<uint8_t>(std::clamp(u.value("coverAround", 0), 0, 90));
      d.bridge = u.value("bridge", false);
      if (d.bridge && !u.contains("blocks")) d.blocks = 0;  // a road over the water
      d.autoTarget = u.value("autoTarget", true);
      d.targetable = u.value("targetable", true);
      d.hidden = u.value("hidden", false);
      d.spotter = u.value("spotter", false);
      if (u.contains("abilities")) d.abilityIds = u["abilities"].get<std::vector<std::string>>();
      d.nightSight = std::clamp(u.value("nightSight", 0), 0, 100);
      d.resolve = std::clamp(u.value("resolve", 0), 0, 90);
      if (u.contains("escort")) {
        const auto& es = u["escort"];
        d.escortRadius = static_cast<int32_t>(es.value("radius", 0.0) * 256.0 + 0.5);
        d.escortCover = std::clamp(es.value("cover", 0), 0, 90);
        if (d.escortRadius <= 0 || d.escortRadius > 6 * 256 || d.escortCover <= 0) {
          error = "unit '" + d.id + "': \"escort\" needs a \"radius\" of up to 6 tiles and a \"cover\" percent";
          return false;
        }
      }
      if (u.contains("spiderHole")) {
        const auto& sh = u["spiderHole"];
        d.revealRadius = static_cast<int32_t>(sh.value("reveal", 2.0) * 256.0 + 0.5);
        d.tunnelRange = static_cast<int32_t>(sh.value("tunnel", 0.0) * 256.0 + 0.5);
        if (d.revealRadius <= 0 || d.revealRadius > 8 * 256 || d.tunnelRange < 0 || d.tunnelRange > 40 * 256) {
          error = "unit '" + d.id + "': \"spiderHole\" needs \"reveal\" of up to 8 tiles and \"tunnel\" of up to 40";
          return false;
        }
      }
      d.stayHidden = u.value("stayHidden", false);
      if (u.contains("towed")) {
        const auto& tw = u["towed"];
        d.deployTicks = static_cast<int32_t>(tw.value("deploy", 4.0) * kTicksPerSecond + 0.5);
        d.packTicks = static_cast<int32_t>(tw.value("pack", 3.0) * kTicksPerSecond + 0.5);
        if (d.deployTicks < kTicksPerSecond / 2 || d.deployTicks > 30 * kTicksPerSecond || d.packTicks < kTicksPerSecond / 2 ||
            d.packTicks > 30 * kTicksPerSecond) {
          error = "unit '" + d.id + "': \"towed\" needs \"deploy\" and \"pack\" of 0.5 to 30 seconds";
          return false;
        }
      }
      if (d.abilityIds.size() > static_cast<size_t>(kMaxAbilities)) {
        error = "unit '" + d.id + "': at most four abilities";
        return false;
      }
      if (u.contains("mine")) {
        const auto& m = u["mine"];
        d.mineWeaponId = m.value("weapon", std::string());
        const std::string against = m.value("against", std::string("infantry"));
        d.mineAgainst = against == "vehicles" ? 1 : against == "any" ? 2 : 0;
        if (d.mineWeaponId.empty() || (against != "infantry" && against != "vehicles" && against != "any")) {
          error = "unit '" + d.id + "': \"mine\" needs a \"weapon\" and \"against\": infantry, vehicles or any";
          return false;
        }
      }
      d.category = d.isStructure() ? UnitCategory::Building
                   : d.locomotor == Locomotor::Foot ? UnitCategory::Infantry : UnitCategory::Vehicle;
      if (u.contains("category") && !parseCategory(u["category"].get<std::string>(), d.category)) {
        error = "unit '" + d.id + "': unknown category";
        return false;
      }
      // What it hides (9.25).
      if (d.isStructure()) {
        if (u.contains("sightHeight")) {
          d.sightHeight = static_cast<int32_t>(u["sightHeight"].get<double>() * 64.0 + 0.5);
          if (d.sightHeight < 0 || d.sightHeight > 8 * 64) {
            error = "unit '" + d.id + "': \"sightHeight\" must be 0 to 8 tiles";
            return false;
          }
        } else if (d.bridge || !d.mineWeaponId.empty() || d.hiddenWork()) {
          d.sightHeight = 0;
        } else if (d.category == UnitCategory::Fortification) {
          d.sightHeight = d.garrison > 0 && d.cover == 0 ? 28 : 0;  // a bunker is low; a trench or wire hides nothing
        } else if (d.category == UnitCategory::Defense) {
          d.sightHeight = d.garrison > 0 ? 40 : 20;  // pillboxes; gun pits behind their parapet
        } else {
          d.sightHeight = 96;  // a house or a hall: a storey and a roof
        }
      }
    } catch (const nlohmann::json::exception& e) {
      error = std::string("bad unit entry: ") + e.what();
      return false;
    }
    if (d.hiddenWork() && (!d.isStructure() || d.garrison <= 0)) {
      error = "unit '" + d.id + "': a \"spiderHole\" is a structure that men occupy (\"garrison\")";
      return false;
    }
    // (Railway cars stand still under orders: their train moves them, 9.29.)
    if ((!d.isStructure() && ((d.speed <= 0 && !d.train) || d.speed < 0 || d.speed > 256)) || d.radius <= 0 || d.animTicks <= 0) {
      error = "unit '" + d.id + "': speed, radius or animTicks out of range";
      return false;
    }
    if (find(d.id) >= 0) {
      error = "duplicate unit id '" + d.id + "'";
      return false;
    }
    escortReach_ = std::max(escortReach_, d.escortRadius);
    types_.push_back(std::move(d));
  }
  return true;
}

bool UnitTypeRegistry::loadFactionsFile(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) {
    error = "cannot open " + path;
    return false;
  }
  const nlohmann::json doc = nlohmann::json::parse(in, nullptr, false, true);
  if (doc.is_discarded()) {
    error = path + ": invalid JSON";
    return false;
  }
  if (!factions_.loadJson(doc, error)) {
    error = path + ": " + error;
    return false;
  }
  return true;
}

bool UnitTypeRegistry::loadFile(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) {
    error = "cannot open " + path;
    return false;
  }
  nlohmann::json doc = nlohmann::json::parse(in, nullptr, false);
  if (doc.is_discarded()) {
    error = path + ": invalid JSON";
    return false;
  }
  if (!loadJson(doc, error)) {
    error = path + ": " + error;
    return false;
  }
  return true;
}

bool UnitTypeRegistry::resolveWeapons(const WeaponRegistry& weapons, std::string& error) {
  for (UnitTypeDef& d : types_) {
    d.weapons.clear();
    for (const std::string& id : d.weaponIds) {
      const int w = weapons.find(id);
      if (w < 0) {
        error = "unit '" + d.id + "' uses unknown weapon '" + id + "'";
        return false;
      }
      d.weapons.push_back(w);
    }
    if (d.weapons.size() > 2) {
      error = "unit '" + d.id + "' has more than 2 weapons";
      return false;
    }
    d.mineWeapon = -1;
    if (!d.mineWeaponId.empty()) {
      d.mineWeapon = weapons.find(d.mineWeaponId);
      if (d.mineWeapon < 0) {
        error = "minefield '" + d.id + "' uses unknown weapon '" + d.mineWeaponId + "'";
        return false;
      }
    }
  }
  return true;
}

bool UnitTypeRegistry::resolveLinks(std::string& error) {
  for (UnitTypeDef& d : types_) {
    d.prereqs.clear();
    for (const std::string& id : d.requiresIds) {
      const int r = find(id);
      if (r < 0) {
        error = "'" + d.id + "' requires unknown type '" + id + "'";
        return false;
      }
      d.prereqs.push_back(r);
    }
    d.deploysTo = d.deploysToId.empty() ? -1 : find(d.deploysToId);
    d.freeUnit = d.freeUnitId.empty() ? -1 : find(d.freeUnitId);
    if ((!d.deploysToId.empty() && d.deploysTo < 0) || (!d.freeUnitId.empty() && d.freeUnit < 0)) {
      error = "'" + d.id + "' refers to an unknown type";
      return false;
    }
  }
  return true;
}

bool loadRuleSet(const nlohmann::json& weapons, const nlohmann::json& units, const nlohmann::json& buildings,
                 WeaponRegistry& weaponsOut, UnitTypeRegistry& typesOut, std::string& error) {
  return loadRuleSet(weapons, units, buildings, nlohmann::json(), weaponsOut, typesOut, error);
}

bool loadRuleSet(const nlohmann::json& weapons, const nlohmann::json& units, const nlohmann::json& buildings,
                 const nlohmann::json& factions, WeaponRegistry& weaponsOut, UnitTypeRegistry& typesOut,
                 std::string& error) {
  WeaponRegistry w;
  UnitTypeRegistry t;
  if (!t.factions().loadJson(factions, error)) {
    error = "factions.json: " + error;
    return false;
  }
  if (!w.loadJson(weapons, error)) {
    error = "weapons.json: " + error;
    return false;
  }
  if (!t.loadJson(units, error)) {
    error = "units.json: " + error;
    return false;
  }
  if (!t.loadJson(buildings, error)) {
    error = "buildings.json: " + error;
    return false;
  }
  if (!t.resolveWeapons(w, error) || !t.resolveLinks(error)) return false;
  if (!t.abilities().loadJson(units.is_object() && units.contains("abilities") ? units["abilities"] : nlohmann::json(), error) ||
      !t.resolveAbilities(w, error)) {
    error = "units.json: " + error;
    return false;
  }
  if (!t.support().loadJson(buildings.is_object() && buildings.contains("support") ? buildings["support"] : nlohmann::json(),
                            error) ||
      !t.support().resolve(t, w, error)) {
    error = "buildings.json: " + error;
    return false;
  }
  weaponsOut = std::move(w);
  typesOut = std::move(t);
  return true;
}

bool UnitTypeRegistry::resolveAbilities(const WeaponRegistry& weapons, std::string& error) {
  if (!abilities_.resolve(weapons, error)) return false;
  for (UnitTypeDef& d : types_) {
    d.abilities.clear();
    for (const std::string& id : d.abilityIds) {
      const int a = abilities_.find(id);
      if (a < 0) {
        error = "unit '" + d.id + "' has unknown ability '" + id + "'";
        return false;
      }
      d.abilities.push_back(a);
    }
  }
  return true;
}

int UnitTypeRegistry::abilitySlot(int type, int ability) const {
  if (type < 0 || static_cast<size_t>(type) >= types_.size()) return -1;
  const std::vector<int>& list = types_[static_cast<size_t>(type)].abilities;
  for (size_t i = 0; i < list.size(); ++i)
    if (list[i] == ability) return static_cast<int>(i);
  return -1;
}

int UnitTypeRegistry::find(const std::string& id) const {
  for (size_t i = 0; i < types_.size(); ++i)
    if (types_[i].id == id) return static_cast<int>(i);
  return -1;
}

}  // namespace pioneer
