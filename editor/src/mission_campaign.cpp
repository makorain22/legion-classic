// Pioneer Editor - the Mission Maker's campaign editor (9.21): missions in
// order or branching, briefings with a live preview, the campaign flags that
// carry from mission to mission drawn as links, and the pack exported in one
// click.
//
// A pack being made is a mod folder in the user's mods folder:
//   <user>/mods/<pack>/mod.json
//   <user>/mods/<pack>/campaigns/<campaign>/campaign.json, <mission>.lmap, <mission>.md
// so switching it on under Mods and creation tools plays the campaign at once.
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/core/pack.hpp"
#include "pioneer/core/version.hpp"
#include "pioneer/ui/icons.hpp"
#include "pioneer/ui/node_graph.hpp"

using namespace pioneer;
namespace fs = std::filesystem;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
std::string slug(const std::string& name) {
  std::string out;
  for (char ch : name) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
    else if ((ch == ' ' || ch == '-' || ch == '_') && !out.empty() && out.back() != '_') out += '_';
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out.empty() ? std::string("pack") : out;
}
std::string readText(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) : std::string();
}
bool writeText(const std::string& path, const std::string& text) {
  std::ofstream out(path, std::ios::binary);
  out << text;
  return static_cast<bool>(out);
}
void hint(const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("%s", text);
  ImGui::PopStyleColor();
}
}  // namespace

// --- Packs ---------------------------------------------------------------------------
bool Editor::openPack(const std::string& dir) {
  Maker& m = *mk_;
  const nlohmann::json mod = nlohmann::json::parse(readText(dir + "mod.json"), nullptr, false);
  if (!mod.is_object()) {
    m.packError = "No mod.json in " + dir;
    return false;
  }
  m.packDir = dir;
  m.packId = fs::path(dir).parent_path().filename().string();
  m.packName = mod.value("name", m.packId);
  m.packAuthor = mod.value("author", std::string());
  m.packVersion = mod.value("version", std::string("1.0"));
  m.packDescription = mod.value("description", std::string());
  // Its campaign: the first folder under campaigns/, made if there is none.
  std::string campDir;
  std::error_code ec;
  std::vector<fs::path> folders;
  for (const auto& e : fs::directory_iterator(dir + "campaigns", ec))
    if (e.is_directory()) folders.push_back(e.path());
  std::sort(folders.begin(), folders.end());
  if (!folders.empty()) campDir = folders.front().string() + "/";
  m.camp = CampaignInfo{};
  std::string err;
  if (campDir.empty() || !readCampaign(campDir, m.camp, err)) {
    m.camp.id = m.packId;
    m.camp.dir = dir + "campaigns/" + m.packId + "/";
    m.camp.title = m.packName;
    m.camp.faction = scene_.players()[0].faction;
    m.camp.order = 50;
  }
  m.campMission = m.camp.missions.empty() ? -1 : 0;
  m.briefingFor = -1;
  m.packError.clear();
  m.sinceCampCheck = 99;
  return true;
}

bool Editor::createPack(const std::string& name) {
  Maker& m = *mk_;
  std::string id = slug(name);
  std::error_code ec;
  const std::string root = scene_.userModsDir();
  for (int n = 2; fs::exists(root + id, ec); ++n) id = slug(name) + "_" + std::to_string(n);
  const std::string dir = root + id + "/";
  fs::create_directories(dir + "campaigns/" + id, ec);
  nlohmann::ordered_json mod;
  mod["name"] = name;
  mod["version"] = "1.0";
  mod["author"] = scene_.map().author;
  mod["description"] = "A campaign made with the Mission Maker.";
  mod["requires"] = nlohmann::json::array();
  if (!writeText(dir + "mod.json", mod.dump(2) + "\n")) {
    m.packError = "Could not write " + dir + "mod.json";
    return false;
  }
  CampaignInfo c;
  c.id = id;
  c.dir = dir + "campaigns/" + id + "/";
  c.title = name;
  c.faction = scene_.players()[0].faction;
  c.order = 50;
  c.description = "";
  std::string err;
  writeCampaign(c, err);
  return openPack(dir);
}

void Editor::savePack() {
  Maker& m = *mk_;
  if (m.packDir.empty()) return;
  nlohmann::ordered_json mod;
  mod["name"] = m.packName;
  mod["version"] = m.packVersion;
  mod["author"] = m.packAuthor;
  mod["description"] = m.packDescription;
  mod["requires"] = nlohmann::json::array();
  writeText(m.packDir + "mod.json", mod.dump(2) + "\n");
  std::string err;
  if (!writeCampaign(m.camp, err)) m.packError = err;
  if (m.briefingDirty && m.briefingFor >= 0 && m.briefingFor < static_cast<int>(m.camp.missions.size())) {
    MissionInfo& mi = m.camp.missions[static_cast<size_t>(m.briefingFor)];
    if (mi.briefing.empty()) mi.briefing = mi.id + ".md";
    writeText(m.camp.dir + mi.briefing, m.briefing);
    writeCampaign(m.camp, err);
  }
  m.briefingDirty = false;
  m.packDirty = false;
  m.sinceCampCheck = 99;
}

bool Editor::addMissionToCampaign() {
  Maker& m = *mk_;
  if (m.packDir.empty()) return false;
  std::string id = slug(scene_.map().name);
  auto taken = [&](const std::string& x) {
    for (const MissionInfo& mi : m.camp.missions)
      if (mi.id == x) return true;
    return false;
  };
  // The mission already in the campaign (opened from it): save it in place.
  const std::string current = scene_.currentMapPath();
  for (size_t i = 0; i < m.camp.missions.size(); ++i)
    if (!current.empty() && fs::path(m.camp.mapPath(i)) == fs::path(current)) {
      save(current);
      m.campMission = static_cast<int>(i);
      return true;
    }
  for (int n = 2; taken(id); ++n) id = slug(scene_.map().name) + "_" + std::to_string(n);
  MissionInfo mi;
  mi.id = id;
  mi.title = scene_.map().name;
  mi.map = id + ".lmap";
  mi.briefing = id + ".md";
  mi.act = m.camp.missions.empty() ? "Act I" : m.camp.missions.back().act;
  std::error_code ec;
  fs::create_directories(m.camp.dir, ec);
  if (!save(m.camp.dir + mi.map)) return false;  // from now on, Save writes into the pack
  if (!fs::exists(m.camp.dir + mi.briefing, ec))
    writeText(m.camp.dir + mi.briefing, "# " + mi.title + "\n\n" + (scene_.map().description.empty() ? std::string("Your orders.") : scene_.map().description) + "\n");
  m.camp.missions.push_back(mi);
  m.campMission = static_cast<int>(m.camp.missions.size()) - 1;
  m.briefingFor = -1;
  savePack();
  return true;
}

bool Editor::makerPackTest(const std::string& name, std::string& exported, std::string& error) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  if (!createPack(name) || !addMissionToCampaign()) {
    error = mk_->packError.empty() ? "could not make the pack" : mk_->packError;
    return false;
  }
  pack::Manifest pm;
  pm.id = mk_->packId;
  pm.engine = std::string(">=") + kEngineVersion;
  exported = scene_.exportsDir() + mk_->packId + "-" + mk_->packVersion + ".zip";
  std::error_code ec;
  fs::create_directories(scene_.exportsDir(), ec);
  return pack::build(mk_->packDir, exported, pm, error);
}

// --- The briefing as players will see it ---------------------------------------------
void Editor::drawBriefingPreview(const std::string& markdown) {
  ImGui::PushTextWrapPos(0);
  for (const BriefingLine& l : parseBriefing(markdown)) {
    switch (l.kind) {
      case BriefingLine::Title: {
        ui::Sized big(1.35f);
        ImGui::TextColored(kGoldText, "%s", l.text.c_str());
        break;
      }
      case BriefingLine::Heading:
        ImGui::Dummy(ImVec2(0, 2));
        ImGui::TextColored(kGoldText, "%s", l.text.c_str());
        break;
      case BriefingLine::Bullet:
        ImGui::Bullet();
        ImGui::TextUnformatted(l.text.c_str());
        break;
      case BriefingLine::Quote:
        ImGui::Indent(18);
        ImGui::TextColored(ImVec4(0.8f, 0.78f, 0.68f, 1), "%s", l.text.c_str());
        ImGui::Unindent(18);
        break;
      case BriefingLine::Gap:
        ImGui::Dummy(ImVec2(0, 6));
        break;
      default:
        ImGui::TextUnformatted(l.text.c_str());
        break;
    }
  }
  if (markdown.empty()) ImGui::TextDisabled("(no briefing yet)");
  ImGui::PopTextWrapPos();
}

// --- The missions as a graph: what follows what, and the flags they pass on ------------
void Editor::drawCampaignGraph() {
  Maker& m = *mk_;
  if (!m.campGraph) return;
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(leftWidth() + ui::px(20), ui::px(60)), ImGuiCond_Appearing);
  ImGui::SetNextWindowSize(ImVec2(std::min(io.DisplaySize.x - leftWidth() - ui::px(40), ui::px(900)), ui::px(440)), ImGuiCond_Appearing);
  if (!ImGui::Begin(ICON_GIT_BRANCH " The campaign###campgraph", &m.campGraph)) {
    ImGui::End();
    return;
  }
  static ui::Graph g;
  static ui::GraphView view;
  static std::string shape;
  // Rebuilt when the campaign changes.
  std::string now;
  for (const MissionInfo& mi : m.camp.missions) {
    now += mi.id + ">" + mi.next + ";";
    for (const auto& b : mi.branches) now += b.flag + b.next + ",";
  }
  if (now != shape) {
    shape = now;
    g = ui::Graph{};
    view.laidOut = false;
    std::vector<MissionFlags> flags;
    for (size_t i = 0; i < m.camp.missions.size(); ++i) {
      MapFile f;
      std::string err;
      flags.push_back(loadMap(m.camp.mapPath(i), f, err) ? missionFlags(f.scriptJson) : MissionFlags{});
      ui::GraphNode n;
      n.id = static_cast<int>(i);
      n.title = std::to_string(i + 1) + ". " + m.camp.missions[i].title;
      if (!m.camp.missions[i].act.empty()) n.lines.push_back(m.camp.missions[i].act);
      for (const std::string& s : flags.back().sets) n.lines.push_back("sets " + s);
      for (const std::string& r : flags.back().reads) n.lines.push_back("reads " + r);
      g.nodes.push_back(n);
    }
    auto byId = [&](const std::string& id) {
      for (size_t i = 0; i < m.camp.missions.size(); ++i)
        if (m.camp.missions[i].id == id) return static_cast<int>(i);
      return -1;
    };
    for (size_t i = 0; i < m.camp.missions.size(); ++i) {
      const MissionInfo& mi = m.camp.missions[i];
      for (const auto& b : mi.branches)
        if (byId(b.next) >= 0) g.links.push_back({static_cast<int>(i), byId(b.next), "if " + b.flag, 0xFF60B0F0u, false});
      const int n = mi.next == "end" ? -1 : !mi.next.empty() ? byId(mi.next) : (i + 1 < m.camp.missions.size() ? static_cast<int>(i + 1) : -1);
      if (n >= 0) g.links.push_back({static_cast<int>(i), n, mi.branches.empty() ? "" : "otherwise", 0, false});
    }
    // Flags: from the mission that sets one to every later mission that reads it.
    for (size_t r = 0; r < flags.size(); ++r)
      for (const std::string& f : flags[r].reads)
        for (size_t w = 0; w < r; ++w)
          if (flags[w].sets.count(f)) g.links.push_back({static_cast<int>(w), static_cast<int>(r), f, 0xFF50C8E6u, true});
  }
  if (g.nodes.empty()) ImGui::TextDisabled("No missions yet.");
  else {
    ImGui::TextDisabled("Solid arrows: what comes next (blue: a branch on a flag). Dashed: a campaign flag carried from one mission to a later one.");
    const ui::GraphResult r = ui::nodeGraph("##g", g, view);
    if (r.selectionChanged && view.selected >= 0) m.campMission = view.selected;
  }
  ImGui::End();
}

// --- The Campaign page -------------------------------------------------------------------
void Editor::drawMakerCampaignPage() {
  Maker& m = *mk_;
  std::error_code ec;
  if (m.packDir.empty()) {
    hint("A campaign is a string of missions with briefings, sent as one pack. The pack is kept in your mods folder: switch "
         "it on under Mods and creation tools to play it, export it to send it to someone.");
    ImGui::SeparatorText("Make a new pack");
    ImGui::SetNextItemWidth(-ui::px(80));
    ImGui::InputText("##newpack", &m.newPackName);
    ImGui::SameLine();
    if (ImGui::Button(ICON_PLUS " Make", ImVec2(-1, 0)) && !m.newPackName.empty()) createPack(m.newPackName);
    ImGui::SeparatorText("Packs you are making");
    int shown = 0;
    std::vector<fs::path> dirs;
    for (const auto& e : fs::directory_iterator(scene_.userModsDir(), ec))
      if (e.is_directory() && fs::exists(e.path() / "campaigns", ec)) dirs.push_back(e.path());
    std::sort(dirs.begin(), dirs.end());
    for (const fs::path& d : dirs) {
      const nlohmann::json mod = nlohmann::json::parse(readText((d / "mod.json").string()), nullptr, false);
      const std::string name = mod.is_object() ? mod.value("name", d.filename().string()) : d.filename().string();
      if (ImGui::Selectable((name + "##" + d.filename().string()).c_str())) openPack(d.string() + "/");
      ++shown;
    }
    if (!shown) ImGui::TextDisabled("None yet.");
    ImGui::SeparatorText("Import a pack");
    hint("Packs (.pnpack or .zip) in the exports folder: one someone sent you, or one of yours to work on again.");
    if (ImGui::Button(ICON_REFRESH_CW " Look again") || m.packFiles.empty()) {
      m.packFiles.clear();
      for (const auto& e : fs::directory_iterator(scene_.exportsDir(), ec)) {
        const std::string ext = e.path().extension().string();
        if (ext == ".zip" || ext == pack::kExtension) m.packFiles.push_back(e.path().string());
      }
      std::sort(m.packFiles.begin(), m.packFiles.end());
    }
    ImGui::TextDisabled("%s", scene_.exportsDir().c_str());
    for (const std::string& f : m.packFiles) {
      if (!ImGui::Selectable(fs::path(f).filename().string().c_str())) continue;
      pack::Manifest pm;
      std::string err;
      if (!pack::readManifest(f, pm, err)) {
        m.packError = err;
        continue;
      }
      std::string id = pm.id.empty() ? slug(fs::path(f).stem().string()) : pm.id;
      const std::string root = scene_.userModsDir();
      for (int n = 2; fs::exists(root + id, ec); ++n) id = (pm.id.empty() ? slug(fs::path(f).stem().string()) : pm.id) + "_" + std::to_string(n);
      if (pack::extract(f, root + id, err)) openPack(root + id + "/");
      else m.packError = err;
    }
    if (!m.packError.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", m.packError.c_str());
    return;
  }

  // --- A pack is open --------------------------------------------------------------
  bool dirty = false;
  ImGui::TextColored(kGoldText, ICON_PACKAGE " %s", m.packName.c_str());
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(70) + ImGui::GetCursorPosX());
  if (ImGui::SmallButton("Close")) {
    savePack();
    m.packDir.clear();
    return;
  }
  if (ImGui::CollapsingHeader("The pack")) {
    const float lw = ui::px(90);
    auto label = [&](const char* t) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(t);
      ImGui::SameLine(lw);
      ImGui::SetNextItemWidth(-1);
    };
    label("Name");
    dirty |= ImGui::InputText("##pn", &m.packName);
    label("Author");
    dirty |= ImGui::InputText("##pa", &m.packAuthor);
    label("Version");
    dirty |= ImGui::InputText("##pv", &m.packVersion);
    label("About it");
    dirty |= ImGui::InputTextMultiline("##pd", &m.packDescription, ImVec2(-1, ImGui::GetTextLineHeight() * 3));
    ImGui::TextDisabled("Kept in %s", m.packDir.c_str());
  }
  if (ImGui::CollapsingHeader("The campaign", ImGuiTreeNodeFlags_DefaultOpen)) {
    const float lw = ui::px(90);
    auto label = [&](const char* t) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(t);
      ImGui::SameLine(lw);
      ImGui::SetNextItemWidth(-1);
    };
    label("Title");
    dirty |= ImGui::InputText("##ct", &m.camp.title);
    label("Army");
    const FactionRegistry& armies = scene_.types().factions();
    int army = armies.playableIndex(m.camp.faction);
    if (ImGui::Combo("##ca", &army, armies.comboItems())) {
      m.camp.faction = armies.playableId(army);
      dirty = true;
    }
    label("About it");
    dirty |= ImGui::InputTextMultiline("##cd", &m.camp.description, ImVec2(-1, ImGui::GetTextLineHeight() * 3));
  }
  // The missions, in order.
  ImGui::SeparatorText("Missions");
  if (ImGui::Button(ICON_PLUS " Add the mission open now")) addMissionToCampaign();
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Saves the mission you are making into the campaign (as its next mission). From then on, Save\n"
                      "writes it there. A mission already in it is saved in place.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_GIT_BRANCH " Graph")) m.campGraph = !m.campGraph;
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("The missions as boxes: what follows what, and the flags they carry.");
  ImGui::BeginChild("##missions", ImVec2(0, std::min(ui::px(170), ImGui::GetContentRegionAvail().y * 0.35f)), ImGuiChildFlags_Borders);
  int moveUp = -1, remove = -1;
  for (int i = 0; i < static_cast<int>(m.camp.missions.size()); ++i) {
    const MissionInfo& mi = m.camp.missions[static_cast<size_t>(i)];
    ImGui::PushID(i);
    const std::string label = std::to_string(i + 1) + ". " + mi.title + (mi.act.empty() ? "" : "   (" + mi.act + ")");
    if (ImGui::Selectable(label.c_str(), m.campMission == i, 0, ImVec2(ImGui::GetContentRegionAvail().x - ui::px(52), 0))) m.campMission = i;
    ImGui::SameLine();
    ImGui::BeginDisabled(i == 0);
    if (ImGui::SmallButton(ICON_ARROW_UP)) moveUp = i;
    ImGui::EndDisabled();
    ImGui::SameLine(0, 2);
    if (ImGui::SmallButton(ICON_X)) remove = i;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Take it out of the campaign (its files stay in the pack folder)");
    ImGui::PopID();
  }
  if (m.camp.missions.empty()) ImGui::TextDisabled("No missions yet: make one, then 'Add the mission open now'.");
  ImGui::EndChild();
  if (moveUp > 0) {
    std::swap(m.camp.missions[static_cast<size_t>(moveUp)], m.camp.missions[static_cast<size_t>(moveUp - 1)]);
    if (m.campMission == moveUp) --m.campMission;
    else if (m.campMission == moveUp - 1) ++m.campMission;
    m.briefingFor = -1;
    dirty = true;
  }
  if (remove >= 0) {
    savePack();
    m.camp.missions.erase(m.camp.missions.begin() + remove);
    m.campMission = -1;
    m.briefingFor = -1;
    dirty = true;
  }

  // The mission chosen.
  if (m.campMission >= 0 && m.campMission < static_cast<int>(m.camp.missions.size())) {
    MissionInfo& mi = m.camp.missions[static_cast<size_t>(m.campMission)];
    if (m.briefingFor != m.campMission) {
      if (m.briefingDirty) savePack();
      m.briefing = readText(m.camp.dir + mi.briefing);
      m.briefingFor = m.campMission;
      m.briefingDirty = false;
    }
    const float lw = ui::px(90);
    auto label = [&](const char* t) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(t);
      ImGui::SameLine(lw);
      ImGui::SetNextItemWidth(-1);
    };
    label("Title");
    dirty |= ImGui::InputText("##mt", &mi.title);
    label("Act");
    dirty |= ImGui::InputTextWithHint("##ma", "Act I: ...", &mi.act);
    label("Formation");
    dirty |= ImGui::InputTextWithHint("##mf", "who the player commands", &mi.formation);
    label("Place, date");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    dirty |= ImGui::InputTextWithHint("##mp", "place", &mi.place);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    dirty |= ImGui::InputTextWithHint("##md", "date", &mi.date);
    if (ImGui::Button(ICON_FOLDER_OPEN " Open it in the Mission Maker")) {
      if (m.briefingDirty || m.packDirty) savePack();
      if (load(m.camp.mapPath(static_cast<size_t>(m.campMission)))) {
        mk_->committed = scene_.scenario();
        mk_->dirty = false;
        scene_.setPaused(true);
      }
    }
    // What comes after it.
    ImGui::SeparatorText("After it is won");
    auto missionCombo = [&](const char* id, std::string& target, bool allowDefault) {
      std::string now = target.empty() ? "the next in the list" : target == "end" ? "the campaign ends" : target;
      for (const MissionInfo& o : m.camp.missions)
        if (o.id == target) now = o.title;
      bool ch = false;
      if (ImGui::BeginCombo(id, now.c_str())) {
        if (allowDefault && ImGui::Selectable("the next in the list", target.empty())) {
          target.clear();
          ch = true;
        }
        if (allowDefault && ImGui::Selectable("the campaign ends", target == "end")) {
          target = "end";
          ch = true;
        }
        for (const MissionInfo& o : m.camp.missions)
          if (&o != &mi && ImGui::Selectable(o.title.c_str(), o.id == target)) {
            target = o.id;
            ch = true;
          }
        ImGui::EndCombo();
      }
      return ch;
    };
    for (int b = 0; b < static_cast<int>(mi.branches.size()); ++b) {
      MissionInfo::Branch& br = mi.branches[static_cast<size_t>(b)];
      ImGui::PushID(b);
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("if flag");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ui::px(100));
      dirty |= ImGui::InputText("##f", &br.flag);
      ImGui::SameLine();
      ImGui::TextUnformatted(">=");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ui::px(44));
      dirty |= ImGui::InputInt("##v", &br.atLeast, 0, 0);
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ui::px(26));
      dirty |= missionCombo("##n", br.next, false);
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_X)) {
        mi.branches.erase(mi.branches.begin() + b);
        dirty = true;
        ImGui::PopID();
        break;
      }
      ImGui::PopID();
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(mi.branches.empty() ? "go to" : "otherwise");
    ImGui::SameLine(lw);
    ImGui::SetNextItemWidth(-1);
    dirty |= missionCombo("##next", mi.next, true);
    if (ImGui::SmallButton(ICON_GIT_BRANCH " Add a branch")) {
      mi.branches.push_back({});
      dirty = true;
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Go to another mission when a campaign flag is high enough: 'bridge_blown' >= 1 leads to the\n"
                        "mission where the bridge is gone. The mission's script sets the flag (Set campaign flag).");
    {
      MapFile f;
      std::string err;
      if (loadMap(m.camp.mapPath(static_cast<size_t>(m.campMission)), f, err)) {
        const MissionFlags fl = missionFlags(f.scriptJson);
        std::string text;
        for (const std::string& s : fl.sets) text += (text.empty() ? "Sets " : ", ") + s;
        std::string reads;
        for (const std::string& r : fl.reads) reads += (reads.empty() ? "Reads " : ", ") + r;
        if (!reads.empty()) text += (text.empty() ? "" : ". ") + reads;
        hint(text.empty() ? "It passes no campaign flags on." : (text + ".").c_str());
      }
    }
    // The briefing, written in Markdown, beside how players will see it.
    ImGui::SeparatorText("Briefing");
    hint("# Title, ## heading, - bullet, > quote; a blank line between paragraphs.");
    if (ImGui::InputTextMultiline("##brief", &m.briefing, ImVec2(-1, ImGui::GetTextLineHeight() * 7))) m.briefingDirty = true;
    ImGui::TextDisabled("As players will see it:");
    ImGui::BeginChild("##preview", ImVec2(0, ui::px(150)), ImGuiChildFlags_Borders);
    drawBriefingPreview(m.briefing);
    ImGui::EndChild();
  }
  if (dirty) m.packDirty = true;

  // Checks, saving and the export.
  m.sinceCampCheck += ImGui::GetIO().DeltaTime;
  if (m.sinceCampCheck > 3.0f) {
    m.sinceCampCheck = 0;
    m.campIssues = checkCampaign(m.camp);
  }
  ImGui::SeparatorText("Ready to send?");
  if (m.campIssues.empty()) ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.5f, 1), ICON_CIRCLE_CHECK " Nothing wrong with the campaign.");
  for (const std::string& i : m.campIssues) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.75f, 0.35f, 1));
    ImGui::TextWrapped(ICON_TRIANGLE_ALERT " %s", i.c_str());
    ImGui::PopStyleColor();
  }
  ImGui::BeginDisabled(!m.packDirty && !m.briefingDirty);
  if (ImGui::Button(ICON_SAVE " Save the pack")) savePack();
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button(ICON_UPLOAD " Export the pack")) {
    savePack();
    pack::Manifest pm;
    pm.id = m.packId;
    pm.engine = std::string(">=") + kEngineVersion;
    const std::string file = scene_.exportsDir() + m.packId + "-" + m.packVersion + ".zip";
    fs::create_directories(scene_.exportsDir(), ec);
    std::string err;
    if (pack::build(m.packDir, file, pm, err)) {
      m.lastExport = file;
      m.packError.clear();
      scene_.showStatus("Exported " + fs::path(file).filename().string(), 4);
    } else {
      m.packError = err;
    }
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Writes the whole pack as one zip in the exports folder, ready to send.");
  if (!m.lastExport.empty()) {
    hint(("Exported to " + m.lastExport + ". To play it yourself, switch the pack on under Mods and creation tools.").c_str());
  }
  if (!m.packError.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", m.packError.c_str());
  // Briefings and campaign.json are written as you go when you leave the field.
  if ((m.packDirty || m.briefingDirty) && !ImGui::IsAnyItemActive()) savePack();
  drawCampaignGraph();
}

}  // namespace legion
