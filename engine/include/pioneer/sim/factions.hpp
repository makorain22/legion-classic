#pragma once
// Pioneer Engine - the armies (Milestone 9.16): factions as data.
//
// A faction is an entry of rules/factions.json, merged through the mods by id
// like any rule. The engine names none of them: the game's data says who
// fights, in what order the menus list them, how the computer plays each one
// (its doctrine), which voices speak for it, what music it favours and how it
// looks (the interface theme and the voxel kit, read by the game and the art).
//
//   {"factions": [
//     {"id": "ger", "name": "Germany", "adjective": "German", "army": "Wehrmacht",
//      "playable": true, "insignia": "cross", "voices": "de", "music": ["iron_advance"],
//      "doctrine": {"infantryShare": 50, "waveScale": 130, "fortify": 3, ...,
//                   "weights": {"tank": 2, "ger_sniper": 0}},
//      "theme": {...}, "look": {...}}]}
//
// Each unit's "faction" names one of them; units of a faction the file does
// not list still load (a mod's army without an entry plays with the default
// doctrine and borrows the first look).

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace pioneer {

// How the computer fights with an army (see SkirmishAi).
struct AiDoctrine {
  int infantryShare = 50;  // percent of army orders that are infantry
  int waveScale = 130;     // percent: attack size
  bool stream = false;     // reinforcements join an attack under way
  int fortify = 3;         // 0..3: how much it digs in
  int raidSize = 5;        // vehicles in a raiding party
  int regroupLoss = 30;    // percent of the launch strength left when it falls back
  int guns = 0;            // extra howitzer emplacements at home
  int callIns = 1;         // 0..3: how keen it is on air and naval support (a liaison post sooner, strikes more often)
  int night = 0;           // 0..3: how readily it attacks in the dark (9.17): at night and in bad weather a wave goes in
                           // with less strength gathered (only where night and weather cut sight)
  // Preferences within the roster on top of each unit's aiWeight, by unit id
  // or by model name (the id wins). Unlisted: 1.
  std::vector<std::pair<std::string, int>> weights;
  // The computer player's personalities (9.20) and how often each is drawn
  // for this army when left to chance, by id ("blitz": 3). Unlisted: 1.
  std::vector<std::pair<std::string, int>> personalities;
  int weightFor(const std::string& unitId, const std::string& model) const;
};

struct FactionDef {
  std::string id;          // "ger": what units' "faction" says
  std::string name;        // "Germany": menus
  std::string adjective;   // "German": "German units"
  std::string army;        // "Wehrmacht": the side's name in skirmish
  std::string shortName;   // "German": narrow buttons ("short"; the adjective if absent)
  bool playable = true;    // offered in the menus (civilians are not)
  std::string insignia;    // emblem on the interface ("cross", "star", "roundel", "white_star" ...)
  std::string voices;      // voice set of audio.json
  std::vector<std::string> music;  // music tracks it favours in battle (names in audio.json)
  AiDoctrine doctrine;
  nlohmann::json theme;    // interface colours, read by the game
  nlohmann::json look;     // voxel kit and colours, read by the art (pioneer/assets/faction_look.hpp)
  // Looks for one kind of country (9.18), by biome id: {"tropical": {...}} - what differs from "look" there
  // (jungle greens in the Pacific). The art bakes each as "<id>~<biome>", which units use on such maps.
  std::vector<std::pair<std::string, nlohmann::json>> biomeLooks;
  // Where it lives under canvas (9.20): biome ids in which its base is a field
  // camp - tents, lorries, fuel under nets ("camp": a list, or "all"). Elsewhere
  // it builds in brick and concrete, as at home or where it has long held the land.
  std::vector<std::string> camp;
  bool campsIn(const std::string& biome) const {
    for (const std::string& b : camp)
      if (b == biome || b == "all") return true;
    return false;
  }
};

class FactionRegistry {
 public:
  // The "factions" list of a merged factions.json (absent: no factions).
  bool loadJson(const nlohmann::json& doc, std::string& error);
  void clear() { defs_.clear(); }

  int find(const std::string& id) const;  // -1 if missing
  const FactionDef* get(const std::string& id) const;
  const FactionDef& at(int i) const { return defs_[static_cast<size_t>(i)]; }
  size_t size() const { return defs_.size(); }
  const std::vector<FactionDef>& all() const { return defs_; }

  // The playable armies, in the file's order: what the menus offer.
  std::vector<const FactionDef*> playable() const;
  int playableCount() const { return static_cast<int>(playable().size()); }
  // Index among the playable armies, or 0 for an unknown id.
  int playableIndex(const std::string& id) const;
  // Id of the i-th playable army ("" if there is none).
  std::string playableId(int i) const;
  // A name for any id: the faction's, else the id itself.
  std::string nameOf(const std::string& id) const;
  // The playable names joined with '\0' and ending in "\0\0", for an ImGui combo.
  const char* comboItems() const;
  // The doctrine of an army (the default one if it has no entry).
  const AiDoctrine& doctrineOf(const std::string& id) const;

 private:
  std::vector<FactionDef> defs_;
  mutable std::string combo_;
  AiDoctrine defaultDoctrine_;
};

}  // namespace pioneer
