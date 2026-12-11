#pragma once
// Legion Classic - campaigns and the tutorial.
//
// A campaign is a folder under content/campaigns/ (or a mod's campaigns/)
// holding campaign.json, the mission maps (.lmap, scripted in the editor or
// by tools/make_scenarios.cpp) and a briefing per mission in Markdown:
//
//   {"id": "gbr", "title": "...", "faction": "gbr", "order": 3, "tutorial": false,
//    "description": "...",
//    "missions": [{"id": "b1", "title": "...", "map": "b1.lmap", "briefing": "b1.md",
//                  "place": "...", "date": "...", "act": "Act I", "formation": "..."}]}
//
// Missions open one after another. Winning one records it in the player's
// progress (progress.json in the user folder) with the campaign flags its
// script set (Set campaign flag), which the next missions can test
// (Campaign flag at least): a tank that survived comes back, for instance.

#include <map>
#include <set>
#include <string>
#include <vector>

namespace legion {

struct MissionInfo {
  std::string id, title, map, briefing, place, date;
  std::string act;        // the part of the story it belongs to ("Act I - Walkure"); missions list under it
  std::string formation;  // who the player commands ("Bataillon Brenner")
  // What comes after it is won (9.21): the first branch whose campaign flag is
  // high enough, else `next`, else the mission after it in the list.
  //   "next": "m4", "branches": [{"flag": "bridge_blown", "at_least": 1, "next": "m3b"}]
  struct Branch {
    std::string flag;
    int32_t atLeast = 1;
    std::string next;
  };
  std::string next;  // "" = the one after it in the list; "end" = the campaign ends here
  std::vector<Branch> branches;
  float mapX = -1, mapY = -1;  // where it is on the campaign map, 0..1 (9.24; -1: laid out by order)
};

// The core force (9.24): a campaign's own men, carried from mission to mission.
struct CoreUnit {
  std::string id;      // "u7"
  std::string type;    // unit type id
  std::string name;    // given by the player (or "Rifleman 7")
  int32_t xp = 0;      // experience (ranks at 100, 300, 700)
  int32_t missions = 0;
  bool wounded = false;  // sits out the next mission
  int32_t woundedTimes = 0;
  std::vector<std::string> medals;
  int rank() const { return xp >= 700 ? 3 : xp >= 300 ? 2 : xp >= 100 ? 1 : 0; }
};
struct CoreForce {
  std::vector<CoreUnit> units;
  std::string emblem = "star";  // the company's emblem (an invented device: star, shield, swords, pine, mountain, bolt)
  int32_t nextId = 1;
};
const char* rankName(int rank);  // Green, Regular, Veteran, Elite
// What came back from a mission: the deployed core units by id (alive or not),
// and the mission's own survivors who may join.
struct CoreReturn {
  struct Unit {
    std::string id;    // "" for a recruit
    std::string type;
    int32_t xp = 0;
    float health = 1;  // fraction of full health; <= 0: lost
    std::string kind;  // recruits: what to call them ("Grenadier" -> "Grenadier 7")
  };
  std::vector<Unit> units;
};
// Updates the force after a won mission: the dead are gone, the badly hurt sit
// out the next one, those who sat out are fit again, recruits join (up to 40),
// medals are awarded. Returns lines for the debrief ("Pvt Weber: Gallantry Star").
std::vector<std::string> recordCore(CoreForce& f, const CoreReturn& r, const std::vector<std::string>& deployed);

struct CampaignInfo {
  std::string id, dir, title, faction, description;
  int order = 0;
  bool tutorial = false;
  std::vector<MissionInfo> missions;
  std::string mapPath(size_t m) const { return dir + missions[m].map; }
  std::string briefingPath(size_t m) const { return dir + missions[m].briefing; }
};

// The mission that comes after mission `m` is won, given the campaign's
// flags: -1 when the campaign ends there.
int nextMission(const CampaignInfo& c, size_t m, const std::map<std::string, int32_t>& flags);
// One campaign.json, and writing one back (the Mission Maker's campaign editor).
bool readCampaign(const std::string& dir, CampaignInfo& out, std::string& error);
bool writeCampaign(const CampaignInfo& c, std::string& error);  // to c.dir + "campaign.json"
// The campaign flags a mission's script sets (Set / Add campaign flag) and reads
// (Campaign flag at least, Spawn from flag): what carries from mission to mission.
struct MissionFlags {
  std::set<std::string> sets, reads;
  bool victory = false, defeat = false;  // it has a Victory / a Defeat somewhere
};
MissionFlags missionFlags(const std::string& scriptJson);
// What is wrong with a campaign as a pack: missing maps and briefings, missions
// that can't be won or lost, flags read that no mission before it sets,
// branches to missions that don't exist.
std::vector<std::string> checkCampaign(const CampaignInfo& c);

// Every campaign in the given folders (each holds one folder per campaign), sorted by order.
// A later folder's campaign with the same id replaces an earlier one (mods).
std::vector<CampaignInfo> scanCampaigns(const std::vector<std::string>& dirs, std::string& warnings);

struct CampaignProgress {
  std::map<std::string, std::set<std::string>> done;                    // campaign -> missions won
  std::map<std::string, std::map<std::string, int32_t>> flags;         // campaign -> flags
  std::map<std::string, CoreForce> core;                               // campaign -> its core force (9.24)
  bool load(const std::string& path);
  bool save(const std::string& path) const;
  bool won(const std::string& campaign, const std::string& mission) const;
  // The first mission can be played, every one won, and the one that comes after
  // each one won (in a straight campaign: the first not yet won and every one before it).
  bool open(const CampaignInfo& c, size_t mission) const;
  int wonCount(const CampaignInfo& c) const;
  void recordWin(const std::string& campaign, const std::string& mission, const std::map<std::string, int32_t>& f);
};

// A small Markdown reader for briefings: "# title", "## heading", "- bullet",
// "> quote", blank lines between paragraphs, *italic* and **bold** markers dropped.
struct BriefingLine {
  enum Kind { Title, Heading, Para, Bullet, Quote, Gap } kind = Para;
  std::string text;
};
std::vector<BriefingLine> parseBriefing(const std::string& markdown);

}  // namespace legion
