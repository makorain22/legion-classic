// Pioneer Editor - the Mission Maker's new-mission wizard (9.21): the kind of
// mission, the map, the sides, a name; then a mission ready to test and change.
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <filesystem>

#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/ui/icons.hpp"

using namespace pioneer;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
struct SizeChoice {
  const char* name;
  int w, h;
};
// 9.22: a standard map is 256 tiles a side now (was 128).
const SizeChoice kSizes[] = {{"Small, 128 x 128", 128, 128}, {"Medium, 192 x 192", 192, 192}, {"Standard, 256 x 256", 256, 256},
                             {"Large, 384 x 384", 384, 384}, {"Long, 128 x 320 (an advance)", 128, 320},
                             {"Wide, 320 x 192 (a broad front)", 320, 192}};
constexpr int kSizeCount = static_cast<int>(sizeof kSizes / sizeof kSizes[0]);
const char* const kStepNames[4] = {"Kind of mission", "Map", "Sides", "Name"};
}  // namespace

void Editor::showMakerWizard(int step) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  mk_->wizard = true;
  mk_->wizStep = std::clamp(step, 0, 3);
  // The maps on offer: the ready-made skirmish maps, then the player's own.
  mk_->wizMapFiles.clear();
  mk_->wizMapNames.clear();
  for (const GameScene::SkirmishMapInfo& m : scene_.skirmishMaps()) {
    mk_->wizMapFiles.push_back(m.path);
    mk_->wizMapNames.push_back(m.name + "  (" + std::to_string(m.size) + ", " + m.biome + ")");
  }
  std::error_code ec;
  std::vector<std::string> own;
  for (const auto& e : std::filesystem::directory_iterator(scene_.mapsDir(), ec))
    if (e.path().extension() == ".lmap") own.push_back(e.path().string());
  std::sort(own.begin(), own.end());
  for (const std::string& p : own) {
    mk_->wizMapFiles.push_back(p);
    mk_->wizMapNames.push_back(std::filesystem::path(p).stem().string() + "  (your map)");
  }
}

void Editor::drawMakerWizard() {
  if (!mk_->wizard) return;
  ImGui::OpenPopup("New mission");
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(ui::px(720), ui::px(560)), ImGuiCond_Always);
  if (!ImGui::BeginPopupModal("New mission", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) return;
  Maker& w = *mk_;
  // The steps across the top.
  for (int i = 0; i < 4; ++i) {
    if (i) ImGui::SameLine(0, ui::px(4));
    const bool on = w.wizStep == i, done = w.wizStep > i;
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.45f, 0.22f, 1) : done ? ImVec4(0.30f, 0.28f, 0.18f, 1) : ImVec4(0.18f, 0.18f, 0.15f, 1));
    const std::string label = std::to_string(i + 1) + ". " + kStepNames[i];
    if (ImGui::Button(label.c_str(), ImVec2((ImGui::GetContentRegionAvail().x - ui::px(4) * (3 - i)) / (4 - i), 0)) && i <= w.wizStep) w.wizStep = i;
    ImGui::PopStyleColor();
  }
  ImGui::Separator();
  const FactionRegistry& armies = scene_.types().factions();
  ImGui::BeginChild("##step", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 1.5f));
  if (w.wizStep == 0) {
    ImGui::TextWrapped("What kind of mission? The wizard builds it for you: areas, phases, goals, the forces on both sides "
                       "and the triggers that tie them together. Everything can be changed afterwards.");
    ImGui::Dummy(ImVec2(0, ui::px(4)));
    const float cw = (ImGui::GetContentRegionAvail().x - ui::px(8)) / 2;
    for (int k = 0; k < static_cast<int>(MissionKind::Count); ++k) {
      const MissionKindInfo& info = missionKindInfo(static_cast<MissionKind>(k));
      if (k % 2) ImGui::SameLine(0, ui::px(8));
      ImGui::PushID(k);
      const ImVec2 p0 = ImGui::GetCursorScreenPos();
      const float ch = ui::px(64);
      if (ImGui::InvisibleButton("##k", ImVec2(cw, ch))) w.wizKind = k;
      const bool hover = ImGui::IsItemHovered();
      if (hover) ImGui::SetTooltip("%s", info.detail);
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const bool sel = w.wizKind == k;
      dl->AddRectFilled(p0, ImVec2(p0.x + cw, p0.y + ch), sel ? IM_COL32(78, 66, 36, 255) : hover ? IM_COL32(52, 50, 40, 255) : IM_COL32(34, 33, 28, 255), 5);
      if (sel) dl->AddRect(p0, ImVec2(p0.x + cw, p0.y + ch), IM_COL32(214, 176, 92, 255), 5.0f, 0, 2.0f);
      {
        ui::Bold b;
        dl->AddText(ImVec2(p0.x + ui::px(10), p0.y + ui::px(7)), IM_COL32(236, 196, 96, 255), info.name);
      }
      dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p0.x + ui::px(10), p0.y + ui::px(7) + ImGui::GetTextLineHeightWithSpacing()),
                  IM_COL32(210, 205, 190, 255), info.summary, nullptr, cw - ui::px(20));
      ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, ui::px(4)));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", missionKindInfo(static_cast<MissionKind>(w.wizKind)).detail);
    ImGui::PopStyleColor();
  } else if (w.wizStep == 1) {
    const int needs = missionLayout(static_cast<MissionKind>(w.wizKind));
    ImGui::RadioButton("Make a new map", &w.wizMapSource, 0);
    ImGui::SameLine();
    ImGui::BeginDisabled(w.wizMapFiles.empty() || needs >= 0);
    ImGui::RadioButton("Use a map that exists", &w.wizMapSource, 1);
    ImGui::EndDisabled();
    if (needs >= 0) {
      w.wizMapSource = 0;
      ImGui::TextColored(kGoldText, "A beach landing needs the sea along one edge: the map will be a %s.", mapLayoutName(static_cast<MapLayout>(needs)));
    }
    ImGui::Dummy(ImVec2(0, ui::px(4)));
    const float labelW = ui::px(110);
    auto label = [&](const char* t) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(t);
      ImGui::SameLine(labelW);
      ImGui::SetNextItemWidth(ui::px(360));
    };
    if (w.wizMapSource == 0) {
      label("Size");
      if (ImGui::BeginCombo("##size", kSizes[w.wizSize].name)) {
        for (int i = 0; i < kSizeCount; ++i)
          if (ImGui::Selectable(kSizes[i].name, w.wizSize == i)) w.wizSize = i;
        ImGui::EndCombo();
      }
      label("Landscape");
      if (ImGui::BeginCombo("##biome", biomeName(static_cast<Biome>(w.wizBiome)))) {
        for (int i = 0; i < static_cast<int>(Biome::Count); ++i)
          if (ImGui::Selectable(biomeName(static_cast<Biome>(i)), w.wizBiome == i)) w.wizBiome = i;
        ImGui::EndCombo();
      }
      ImGui::BeginDisabled(needs >= 0);
      label("Layout");
      if (ImGui::BeginCombo("##layout", w.wizLayout < 0 ? "any (from the seed)" : mapLayoutName(static_cast<MapLayout>(w.wizLayout)))) {
        if (ImGui::Selectable("any (from the seed)", w.wizLayout < 0)) w.wizLayout = -1;
        for (int l = 0; l < static_cast<int>(MapLayout::Count); ++l)
          if (ImGui::Selectable(mapLayoutName(static_cast<MapLayout>(l)), w.wizLayout == l)) w.wizLayout = l;
        ImGui::EndCombo();
      }
      ImGui::EndDisabled();
      label("Seed");
      ImGui::InputInt("##seed", &w.wizSeed);
      ImGui::SameLine();
      if (ImGui::Button(ICON_REFRESH_CW)) w.wizSeed = static_cast<int>(ImGui::GetTime() * 1000) % 100000;
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Another seed: another map.");
      ImGui::Dummy(ImVec2(labelW - ImGui::GetStyle().ItemSpacing.x, 0));
      ImGui::SameLine();
      ImGui::Checkbox("Villages and towns", &w.wizTowns);
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("The same size, landscape, layout and seed always make the same map. You can reshape it on the Map page afterwards.");
      ImGui::PopStyleColor();
    } else {
      ImGui::BeginChild("##maps", ImVec2(0, 0), ImGuiChildFlags_Borders);
      for (int i = 0; i < static_cast<int>(w.wizMapFiles.size()); ++i)
        if (ImGui::Selectable(w.wizMapNames[static_cast<size_t>(i)].c_str(), w.wizMapFile == i)) w.wizMapFile = i;
      ImGui::EndChild();
    }
  } else if (w.wizStep == 2) {
    const int n = armies.playableCount();
    const float labelW = ui::px(130);
    auto label = [&](const char* t) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(t);
      ImGui::SameLine(labelW);
      ImGui::SetNextItemWidth(ui::px(300));
    };
    label("Your army");
    ImGui::Combo("##you", &w.wizPlayer, armies.comboItems());
    label("The enemy");
    ImGui::Combo("##enemy", &w.wizEnemy, armies.comboItems());
    label("An ally");
    if (ImGui::BeginCombo("##ally", w.wizAlly < 0 ? "none" : armies.nameOf(armies.playableId(w.wizAlly)).c_str())) {
      if (ImGui::Selectable("none", w.wizAlly < 0)) w.wizAlly = -1;
      for (int i = 0; i < n; ++i)
        if (ImGui::Selectable(armies.nameOf(armies.playableId(i)).c_str(), w.wizAlly == i)) w.wizAlly = i;
      ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("A computer side fighting beside you, on your team.");
    ImGui::Dummy(ImVec2(0, ui::px(6)));
    label("Enemy computer");
    ImGui::Combo("##diff", &w.wizDifficulty, "easy\0normal\0hard\0");
    ImGui::Dummy(ImVec2(labelW - ImGui::GetStyle().ItemSpacing.x, 0));
    ImGui::SameLine();
    ImGui::Checkbox("The enemy may build a base and train", &w.wizEnemyBuilds);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Off: the enemy fights with what the mission gives it (its placed units and waves), like a garrison.\n"
                        "On: it also gets supplies and plays like a skirmish opponent.");
    label("Your supplies");
    ImGui::InputInt("##sup", &w.wizSupplies, 250, 1000);
    w.wizSupplies = std::clamp(w.wizSupplies, 0, 100000);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Supplies pay for units and buildings. Zero: the player fights with the force the mission gives.");
    ImGui::PopStyleColor();
  } else {
    if (!w.wizTitleEdited) w.wizTitle = missionKindInfo(static_cast<MissionKind>(w.wizKind)).name;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Title");
    ImGui::SameLine(ui::px(110));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##title", &w.wizTitle)) w.wizTitleEdited = true;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Opening words");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextMultiline("##brief", &w.wizBriefing, ImVec2(-1, ImGui::GetTextLineHeight() * 4));
    ImGui::SeparatorText("What you will get");
    const MissionKindInfo& info = missionKindInfo(static_cast<MissionKind>(w.wizKind));
    ImGui::TextColored(kGoldText, "%s", info.name);
    ImGui::TextWrapped("%s", info.detail);
    ImGui::Dummy(ImVec2(0, ui::px(4)));
    ImGui::BulletText("%s against %s%s%s", armies.nameOf(armies.playableId(w.wizPlayer)).c_str(),
                      armies.nameOf(armies.playableId(w.wizEnemy)).c_str(), w.wizAlly >= 0 ? ", with " : "",
                      w.wizAlly >= 0 ? armies.nameOf(armies.playableId(w.wizAlly)).c_str() : "");
    if (w.wizMapSource == 0)
      ImGui::BulletText("A new %s map, %s, seed %d", biomeName(static_cast<Biome>(w.wizBiome)), kSizes[w.wizSize].name, w.wizSeed);
    else if (w.wizMapFile >= 0)
      ImGui::BulletText("On %s", w.wizMapNames[static_cast<size_t>(w.wizMapFile)].c_str());
    ImGui::Dummy(ImVec2(0, ui::px(4)));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Next: press Test on the top bar to play it at once, or change anything first. The phase board along "
                       "the bottom shows how the mission unfolds.");
    ImGui::PopStyleColor();
  }
  ImGui::EndChild();
  // Back, next, create.
  if (ImGui::Button("Cancel", ImVec2(ui::px(110), 0))) {
    w.wizard = false;
    ImGui::CloseCurrentPopup();
  }
  if (w.wizStep == 0 && w.tour < 0) {
    ImGui::SameLine();
    if (ImGui::Button(ICON_CIRCLE_HELP " New here? Take the tour")) {
      startMakerTour();
      ImGui::CloseCurrentPopup();
    }
  }
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(230) + ImGui::GetCursorPosX());
  ImGui::BeginDisabled(w.wizStep == 0);
  if (ImGui::Button(ICON_ARROW_LEFT " Back", ImVec2(ui::px(110), 0))) --w.wizStep;
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (w.wizStep < 3) {
    const bool ready = !(w.wizStep == 1 && w.wizMapSource == 1 && w.wizMapFile < 0);
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button("Next " ICON_ARROW_RIGHT, ImVec2(ui::px(110), 0))) ++w.wizStep;
    ImGui::EndDisabled();
  } else {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.42f, 0.22f, 1));
    if (ImGui::Button(ICON_CHECK " Create", ImVec2(ui::px(110), 0))) {
      createFromWizard();
      w.wizard = false;
      ImGui::CloseCurrentPopup();
    }
    ImGui::PopStyleColor();
  }
  ImGui::EndPopup();
}

void Editor::createFromWizard() {
  Maker& w = *mk_;
  const MissionKind kind = static_cast<MissionKind>(w.wizKind);
  const FactionRegistry& armies = scene_.types().factions();
  MapFile f;
  bool loaded = false;
  if (w.wizMapSource == 1 && w.wizMapFile >= 0 && w.wizMapFile < static_cast<int>(w.wizMapFiles.size())) {
    MapFile src;
    std::string err;
    if (loadMap(w.wizMapFiles[static_cast<size_t>(w.wizMapFile)], src, err)) {
      f.map = std::move(src.map);
      // Keep the villages (nobody's buildings); the sides and forces come from the template.
      for (const UnitPlacement& u : src.units)
        if (u.owner >= MAX_PLAYERS) f.units.push_back(u);
      loaded = true;
    } else {
      scene_.showStatus("Could not open the map: " + err, 5);
    }
  }
  if (!loaded) {
    const SizeChoice& sz = kSizes[std::clamp(w.wizSize, 0, kSizeCount - 1)];
    f.map.resize(sz.w, sz.h);
    const int layout = missionLayout(kind) >= 0 ? missionLayout(kind) : w.wizLayout;
    f.map.generate(static_cast<Biome>(w.wizBiome), static_cast<uint64_t>(w.wizSeed), layout, w.wizTowns);
    if (w.wizTowns) scene_.addTownBuildings(f);
  }
  f.map.recomputeInfo();
  MissionSides sides;
  sides.player = armies.playableId(w.wizPlayer);
  sides.enemy = armies.playableId(w.wizEnemy);
  sides.ally = w.wizAlly >= 0 ? armies.playableId(w.wizAlly) : std::string();
  sides.enemyDifficulty = w.wizDifficulty;
  sides.enemyBuilds = w.wizEnemyBuilds;
  sides.supplies = w.wizSupplies;
  MissionDraft d = buildMission(kind, f.map, scene_.types(), sides, f.units);
  f.units.insert(f.units.end(), d.units.begin(), d.units.end());
  f.players = d.players;
  f.scriptJson = scriptToJson(d.script, &scene_.types()).dump();
  f.map.name = w.wizTitle.empty() ? d.title : w.wizTitle;
  f.map.description = w.wizBriefing.empty() ? d.description : w.wizBriefing;
  scene_.replaceWorld(std::move(f));
  scene_.setCurrentMapPath("");
  scene_.setPaused(true);
  mk_->committed = scene_.scenario();
  mk_->dirty = false;
  mk_->trigger = mk_->goal = mk_->wave = mk_->path = -1;
  mk_->storyPhase = -2;
  mk_->page = kPageMission;
  mk_->board = true;
  mk_->sinceCheck = 99;
  ++mk_->created;
  w.wizTitleEdited = false;
  // Look at where the fighting will be.
  const ScenarioScript& s = scene_.scenario();
  if (!s.areas.empty()) {
    const ScriptArea& a = s.areas[s.areas.size() > 1 ? 1 : 0];
    scene_.centerOn({(a.x0 + a.x1) * 128, (a.y0 + a.y1) * 128});
  }
  scene_.showStatus(std::string("Made a new mission: ") + missionKindInfo(kind).name, 3);
}

}  // namespace legion
