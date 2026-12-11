#include "campaign.hpp"

#include "pioneer/map/map_io.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include <nlohmann/json.hpp>

namespace legion {

namespace {
// One campaign.json's contents; `folder` is where it lies (the campaign's id when it names none).
CampaignInfo parseCampaign(const nlohmann::json& j, const std::filesystem::path& f, std::string& warnings) {
  CampaignInfo c;
  c.id = j.value("id", f.filename().string());
  c.dir = f.string() + "/";
  c.title = j.value("title", c.id);
  c.faction = j.value("faction", std::string());
  c.description = j.value("description", std::string());
  c.order = j.value("order", 100);
  c.tutorial = j.value("tutorial", false);
  for (const auto& m : j.value("missions", nlohmann::json::array())) {
    MissionInfo mi;
    mi.id = m.value("id", std::string());
    mi.title = m.value("title", mi.id);
    mi.map = m.value("map", std::string());
    mi.briefing = m.value("briefing", std::string());
    mi.place = m.value("place", std::string());
    mi.date = m.value("date", std::string());
    mi.act = m.value("act", std::string());
    mi.formation = m.value("formation", std::string());
    mi.next = m.value("next", std::string());
    for (const auto& b : m.value("branches", nlohmann::json::array()))
      if (b.is_object()) mi.branches.push_back({b.value("flag", std::string()), b.value("at_least", 1), b.value("next", std::string())});
    if (m.contains("map_pos") && m["map_pos"].is_array() && m["map_pos"].size() == 2 && m["map_pos"][0].is_number() && m["map_pos"][1].is_number()) {
      mi.mapX = std::clamp(m["map_pos"][0].get<float>(), 0.0f, 1.0f);
      mi.mapY = std::clamp(m["map_pos"][1].get<float>(), 0.0f, 1.0f);
    }
    if (mi.id.empty() || mi.map.empty()) {
      warnings += c.id + ": a mission without an id or map was skipped\n";
      continue;
    }
    c.missions.push_back(std::move(mi));
  }
  return c;
}
}  // namespace

std::vector<CampaignInfo> scanCampaigns(const std::vector<std::string>& dirs, std::string& warnings) {
  std::vector<CampaignInfo> out;
  namespace fs = std::filesystem;
  for (const std::string& root : dirs) {
    std::error_code ec;
    if (!fs::is_directory(root, ec)) continue;
    std::vector<fs::path> folders;
    for (const auto& e : fs::directory_iterator(root, ec))
      if (e.is_directory()) folders.push_back(e.path());
    std::sort(folders.begin(), folders.end());
    for (const fs::path& f : folders) {
      std::ifstream in(f / "campaign.json");
      if (!in) continue;
      const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
      if (j.is_discarded()) {
        warnings += (f / "campaign.json").string() + " is damaged\n";
        continue;
      }
      CampaignInfo c = parseCampaign(j, f, warnings);
      if (c.missions.empty()) continue;
      auto same = std::find_if(out.begin(), out.end(), [&](const CampaignInfo& o) { return o.id == c.id; });
      if (same != out.end()) *same = std::move(c);
      else out.push_back(std::move(c));
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const CampaignInfo& a, const CampaignInfo& b) { return a.order < b.order; });
  return out;
}

bool CampaignProgress::load(const std::string& path) {
  std::ifstream in(path);
  if (!in) return false;
  const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
  if (!j.is_object()) return false;
  done.clear();
  flags.clear();
  const nlohmann::json campaigns = j.value("campaigns", nlohmann::json::object());
  // Missions renumbered when their campaign grew (9.10-9.12): an old win counts
  // for the mission it became.
  static const std::map<std::string, std::map<std::string, std::string>> kRenamed = {
      {"ger", {{"g1", "g09"}, {"g2", "g10"}, {"g3", "g12"}}},
      {"rus", {{"r1", "r01"}, {"r2", "r02"}, {"r3", "r10"}}},
      {"gbr", {{"b1", "b06"}, {"b2", "b07"}, {"b3", "b18"}}},
  };
  for (const auto& [id, c] : campaigns.items()) {
    const auto renames = kRenamed.find(id);
    for (const auto& m : c.value("won", nlohmann::json::array()))
      if (m.is_string()) {
        std::string mid = m.get<std::string>();
        if (renames != kRenamed.end()) {
          const auto r = renames->second.find(mid);
          if (r != renames->second.end()) mid = r->second;
        }
        done[id].insert(mid);
      }
    const nlohmann::json f = c.value("flags", nlohmann::json::object());
    for (const auto& [k, v] : f.items())
      if (v.is_number_integer()) flags[id][k] = v.get<int32_t>();
    if (c.contains("core") && c["core"].is_object()) {
      CoreForce& cf = core[id];
      cf.emblem = c["core"].value("emblem", cf.emblem);
      cf.nextId = std::max(1, c["core"].value("next_id", 1));
      for (const auto& u : c["core"].value("units", nlohmann::json::array())) {
        if (!u.is_object()) continue;
        CoreUnit cu;
        cu.id = u.value("id", std::string());
        cu.type = u.value("type", std::string());
        cu.name = u.value("name", std::string());
        cu.xp = std::max(0, u.value("xp", 0));
        cu.missions = std::max(0, u.value("missions", 0));
        cu.wounded = u.value("wounded", false);
        cu.woundedTimes = std::max(0, u.value("wounded_times", 0));
        for (const auto& m : u.value("medals", nlohmann::json::array()))
          if (m.is_string()) cu.medals.push_back(m.get<std::string>());
        if (!cu.id.empty() && !cu.type.empty()) cf.units.push_back(std::move(cu));
      }
    }
  }
  return true;
}

bool CampaignProgress::save(const std::string& path) const {
  nlohmann::json j;
  auto& cs = j["campaigns"] = nlohmann::json::object();
  for (const auto& [id, missions] : done) cs[id]["won"] = std::vector<std::string>(missions.begin(), missions.end());
  for (const auto& [id, f] : flags) cs[id]["flags"] = f;
  for (const auto& [id, cf] : core) {
    nlohmann::json units = nlohmann::json::array();
    for (const CoreUnit& u : cf.units)
      units.push_back({{"id", u.id}, {"type", u.type}, {"name", u.name}, {"xp", u.xp}, {"missions", u.missions},
                       {"wounded", u.wounded}, {"wounded_times", u.woundedTimes}, {"medals", u.medals}});
    cs[id]["core"] = {{"emblem", cf.emblem}, {"next_id", cf.nextId}, {"units", std::move(units)}};
  }
  std::ofstream out(path);
  if (!out) return false;
  out << j.dump(2);
  return static_cast<bool>(out);
}

bool CampaignProgress::won(const std::string& campaign, const std::string& mission) const {
  auto it = done.find(campaign);
  return it != done.end() && it->second.count(mission) > 0;
}

bool CampaignProgress::open(const CampaignInfo& c, size_t mission) const {
  if (mission >= c.missions.size()) return false;
  if (mission == 0 || won(c.id, c.missions[mission].id)) return true;
  static const std::map<std::string, int32_t> none;
  auto f = flags.find(c.id);
  const std::map<std::string, int32_t>& fl = f == flags.end() ? none : f->second;
  for (size_t i = 0; i < c.missions.size(); ++i)
    if (won(c.id, c.missions[i].id) && nextMission(c, i, fl) == static_cast<int>(mission)) return true;
  return false;
}

int nextMission(const CampaignInfo& c, size_t m, const std::map<std::string, int32_t>& flags) {
  if (m >= c.missions.size()) return -1;
  const MissionInfo& mi = c.missions[m];
  auto byId = [&](const std::string& id) {
    for (size_t i = 0; i < c.missions.size(); ++i)
      if (c.missions[i].id == id) return static_cast<int>(i);
    return -1;
  };
  for (const MissionInfo::Branch& b : mi.branches) {
    auto it = flags.find(b.flag);
    if (it != flags.end() && it->second >= b.atLeast) {
      const int n = byId(b.next);
      if (n >= 0) return n;
    }
  }
  if (mi.next == "end") return -1;
  if (!mi.next.empty()) return byId(mi.next);
  return m + 1 < c.missions.size() ? static_cast<int>(m + 1) : -1;
}

bool readCampaign(const std::string& dir, CampaignInfo& out, std::string& error) {
  namespace fs = std::filesystem;
  fs::path folder = fs::path(dir).lexically_normal();
  if (folder.filename().empty()) folder = folder.parent_path();
  std::ifstream in(folder / "campaign.json");
  if (!in) {
    error = "no campaign.json in " + dir;
    return false;
  }
  const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
  if (j.is_discarded()) {
    error = "campaign.json is damaged";
    return false;
  }
  std::string warnings;
  out = parseCampaign(j, folder, warnings);  // (a campaign with no missions yet is read too)
  return true;
}

bool writeCampaign(const CampaignInfo& c, std::string& error) {
  nlohmann::ordered_json j;
  j["id"] = c.id;
  j["title"] = c.title;
  j["faction"] = c.faction;
  j["order"] = c.order;
  if (c.tutorial) j["tutorial"] = true;
  j["description"] = c.description;
  auto& ms = j["missions"] = nlohmann::ordered_json::array();
  for (const MissionInfo& m : c.missions) {
    nlohmann::ordered_json o;
    o["id"] = m.id;
    o["title"] = m.title;
    o["map"] = m.map;
    o["briefing"] = m.briefing;
    if (!m.place.empty()) o["place"] = m.place;
    if (!m.date.empty()) o["date"] = m.date;
    if (!m.act.empty()) o["act"] = m.act;
    if (!m.formation.empty()) o["formation"] = m.formation;
    if (!m.next.empty()) o["next"] = m.next;
    if (m.mapX >= 0 && m.mapY >= 0) o["map_pos"] = {m.mapX, m.mapY};
    if (!m.branches.empty()) {
      auto& bs = o["branches"] = nlohmann::ordered_json::array();
      for (const MissionInfo::Branch& b : m.branches) bs.push_back({{"flag", b.flag}, {"at_least", b.atLeast}, {"next", b.next}});
    }
    ms.push_back(std::move(o));
  }
  std::error_code ec;
  std::filesystem::create_directories(c.dir, ec);
  std::ofstream out(c.dir + "campaign.json", std::ios::binary);
  if (!out) {
    error = "can't write " + c.dir + "campaign.json";
    return false;
  }
  out << j.dump(1) << "\n";
  return static_cast<bool>(out);
}

MissionFlags missionFlags(const std::string& scriptJson) {
  MissionFlags f;
  const nlohmann::json j = nlohmann::json::parse(scriptJson, nullptr, false);
  if (!j.is_object()) return f;
  // Straight from the JSON (no rules needed): every condition and action list in it.
  auto conds = [&](const nlohmann::json& list) {
    for (const auto& c : list)
      if (c.is_object() && c.value("type", std::string()) == "flag_at_least") f.reads.insert(c.value("text", std::string()));
  };
  auto acts = [&](const nlohmann::json& list) {
    for (const auto& a : list) {
      if (!a.is_object()) continue;
      const std::string t = a.value("type", std::string());
      if (t == "set_flag" || t == "add_flag") f.sets.insert(a.value("text", std::string()));
      if (t == "spawn_from_flag") f.reads.insert(a.value("text", std::string()));
      if (t == "victory") f.victory = true;
      if (t == "defeat") f.defeat = true;
    }
  };
  for (const auto& t : j.value("triggers", nlohmann::json::array())) {
    conds(t.value("conditions", nlohmann::json::array()));
    acts(t.value("actions", nlohmann::json::array()));
  }
  for (const auto& p : j.value("phases", nlohmann::json::array())) {
    conds(p.value("enter", nlohmann::json::array()));
    acts(p.value("on_enter", nlohmann::json::array()));
  }
  for (const auto& g : j.value("goals", nlohmann::json::array())) {
    acts(g.value("on_done", nlohmann::json::array()));
    acts(g.value("on_fail", nlohmann::json::array()));
  }
  f.sets.erase("");
  f.reads.erase("");
  return f;
}

std::vector<std::string> checkCampaign(const CampaignInfo& c) {
  std::vector<std::string> out;
  namespace fs = std::filesystem;
  if (c.missions.empty()) out.push_back("The campaign has no missions yet.");
  std::set<std::string> ids, setSoFar;
  for (size_t i = 0; i < c.missions.size(); ++i) {
    const MissionInfo& m = c.missions[i];
    const std::string who = "'" + m.title + "': ";
    if (!ids.insert(m.id).second) out.push_back(who + "another mission has the id '" + m.id + "'.");
    std::error_code ec;
    if (!fs::exists(c.mapPath(i), ec)) {
      out.push_back(who + "its map " + m.map + " is missing.");
      continue;
    }
    if (m.briefing.empty() || !fs::exists(c.briefingPath(i), ec)) out.push_back(who + "it has no briefing.");
    pioneer::MapFile f;
    std::string err;
    if (!pioneer::loadMap(c.mapPath(i), f, err)) {
      out.push_back(who + "its map can't be read: " + err);
      continue;
    }
    const MissionFlags fl = missionFlags(f.scriptJson);
    if (!fl.victory) out.push_back(who + "nothing in it says Victory: it is won only when every enemy is destroyed.");
    if (!fl.defeat) out.push_back(who + "nothing in it says Defeat: it is lost only when every unit is gone.");
    for (const std::string& r : fl.reads)
      if (!setSoFar.count(r)) out.push_back(who + "it reads the flag '" + r + "', which no mission before it sets.");
    setSoFar.insert(fl.sets.begin(), fl.sets.end());
    auto exists = [&](const std::string& id) {
      for (const MissionInfo& o : c.missions)
        if (o.id == id) return true;
      return false;
    };
    if (!m.next.empty() && m.next != "end" && !exists(m.next)) out.push_back(who + "it goes on to '" + m.next + "', which isn't in the campaign.");
    for (const MissionInfo::Branch& b : m.branches) {
      if (!exists(b.next)) out.push_back(who + "a branch goes to '" + b.next + "', which isn't in the campaign.");
      if (b.flag.empty()) out.push_back(who + "a branch has no flag to test.");
    }
  }
  return out;
}

int CampaignProgress::wonCount(const CampaignInfo& c) const {
  int n = 0;
  for (const MissionInfo& m : c.missions) n += won(c.id, m.id);
  return n;
}

void CampaignProgress::recordWin(const std::string& campaign, const std::string& mission,
                                 const std::map<std::string, int32_t>& f) {
  done[campaign].insert(mission);
  for (const auto& [k, v] : f) flags[campaign][k] = v;
}

const char* rankName(int rank) {
  static const char* k[4] = {"Green", "Regular", "Veteran", "Elite"};
  return k[std::clamp(rank, 0, 3)];
}

std::vector<std::string> recordCore(CoreForce& f, const CoreReturn& r, const std::vector<std::string>& deployed) {
  std::vector<std::string> lines;
  // Those who sat this one out (wounded last time) are fit again.
  for (CoreUnit& u : f.units)
    if (u.wounded && std::find(deployed.begin(), deployed.end(), u.id) == deployed.end()) u.wounded = false;
  auto award = [&](CoreUnit& u, const char* medal) {
    if (std::find(u.medals.begin(), u.medals.end(), medal) != u.medals.end()) return;
    u.medals.push_back(medal);
    lines.push_back(u.name + ": " + medal);
  };
  for (const CoreReturn::Unit& back : r.units) {
    if (back.id.empty()) {
      // A recruit from the mission's own men.
      if (back.health <= 0 || f.units.size() >= 40) continue;
      CoreUnit u;
      u.id = "u" + std::to_string(f.nextId++);
      u.type = back.type;
      u.xp = back.xp;
      u.missions = 1;
      u.name = (back.kind.empty() ? std::string("Recruit") : back.kind) + " " + u.id.substr(1);
      f.units.push_back(u);
      lines.push_back(u.name + " joins the company");
      continue;
    }
    auto it = std::find_if(f.units.begin(), f.units.end(), [&](const CoreUnit& u) { return u.id == back.id; });
    if (it == f.units.end()) continue;
    if (back.health <= 0) {
      lines.push_back(it->name + " did not come back");
      f.units.erase(it);
      continue;
    }
    CoreUnit& u = *it;
    const int before = u.rank();
    u.xp = std::max(u.xp, back.xp);
    ++u.missions;
    u.wounded = back.health < 0.35f;
    if (u.wounded) {
      ++u.woundedTimes;
      award(u, "Wound Badge");
      lines.push_back(u.name + " is wounded and sits out the next mission");
    }
    if (u.rank() > before) lines.push_back(u.name + " is now " + rankName(u.rank()));
    if (u.rank() >= 2) award(u, "Gallantry Star");
    if (u.rank() >= 3) award(u, "Valour Cross");
    if (u.missions >= 3) award(u, "Steadfast Ribbon");
    if (u.missions >= 6) award(u, "Campaign Bar");
  }
  return lines;
}

std::vector<BriefingLine> parseBriefing(const std::string& md) {
  std::vector<BriefingLine> out;
  std::istringstream in(md);
  std::string line, para;
  auto clean = [](std::string s) {
    s.erase(std::remove(s.begin(), s.end(), '*'), s.end());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
    return s;
  };
  auto flush = [&]() {
    if (!para.empty()) out.push_back({BriefingLine::Para, clean(para)});
    para.clear();
  };
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    size_t s = 0;
    while (s < line.size() && line[s] == ' ') ++s;
    const std::string t = line.substr(s);
    if (t.empty()) {
      flush();
      if (!out.empty() && out.back().kind != BriefingLine::Gap) out.push_back({BriefingLine::Gap, {}});
    } else if (t.rfind("## ", 0) == 0) {
      flush();
      out.push_back({BriefingLine::Heading, clean(t.substr(3))});
    } else if (t.rfind("# ", 0) == 0) {
      flush();
      out.push_back({BriefingLine::Title, clean(t.substr(2))});
    } else if (t.rfind("- ", 0) == 0 || t.rfind("* ", 0) == 0) {
      flush();
      out.push_back({BriefingLine::Bullet, clean(t.substr(2))});
    } else if (t.rfind("> ", 0) == 0) {
      flush();
      out.push_back({BriefingLine::Quote, clean(t.substr(2))});
    } else {
      para += (para.empty() ? "" : " ") + t;
    }
  }
  flush();
  while (!out.empty() && out.back().kind == BriefingLine::Gap) out.pop_back();
  return out;
}

}  // namespace legion
