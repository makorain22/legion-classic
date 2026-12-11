// Pioneer Editor - the Mission Maker (9.21): layout, top bar, the mission,
// map and places pages, undo of script edits, autosave and play-tests.
#include "mission_maker.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "game_scene.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/ui/icons.hpp"

using namespace pioneer;

namespace legion {

// A script edit as an undo step: the whole script before and after (scripts
// are small). It stays right across a play-test, which restores the same map.
void ScriptStep::set(const ScenarioScript& s) {
  ed->scene_.scenario() = s;
  if (ed->mk_) {
    ed->mk_->committed = s;
    ed->mk_->dirty = false;
  }
  ed->scene_.scenarioChanged();
}

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
const char* const kPageNames[kPageCount] = {"Mission", "Map", "Places", "Story", "Goals", "Waves", "Set pieces", "Scenes", "Campaign"};
const char* const kPageIcons[kPageCount] = {ICON_FLAG, ICON_MAP, ICON_MAP_PIN, ICON_ZAP, ICON_TARGET, ICON_USERS, ICON_BOMB, ICON_FILM, ICON_BOOK_OPEN};
const char* const kPageTips[kPageCount] = {
    "The mission's name, briefing and sides; the hour and the weather.",
    "The ground and the forces on it: shape the terrain, place units and buildings.",
    "Areas and paths: the places the story happens. Drag them out on the map.",
    "Triggers, written as sentences: when something happens, then something else does.",
    "The objectives the player is given, phase by phase.",
    "Reinforcements and attacks that arrive together, with counts for each difficulty.",
    "Civilians, prisoners, reactive groups, reinforcement call-ins, sounds, veterancy and the core force.",
    "Cutscenes and scripted scenes: the camera, actors, explosions, radio and titles on a timeline.",
    "Put missions together into a campaign and export it as a pack.",
};
float topBarHeight() { return ui::px(40); }
}  // namespace

float Editor::leftWidth() const {
  if (!active_) return 0;
  if (maker_) return std::max(ui::px(400), std::min(ui::px(460), ImGui::GetIO().DisplaySize.x * 0.36f)) + 8;
  return panelWidth() + 8;
}

ui::ScriptFieldContext Editor::fieldContext() const {
  ui::ScriptFieldContext c;
  c.script = &scene_.scenario();
  c.types = &scene_.types();
  for (const PlayerSetup& p : scene_.players()) c.sideNames.push_back(p.active ? p.name : std::string());
  return c;
}

script::SentenceContext Editor::sentenceContext() const {
  script::SentenceContext c;
  c.script = &scene_.scenario();
  c.types = &scene_.types();
  for (const PlayerSetup& p : scene_.players()) c.sideNames.push_back(p.active && !p.name.empty() ? p.name : std::string());
  return c;
}

MapFile Editor::currentFile() {
  MapFile f;
  f.map = scene_.map();
  f.units = scene_.exportUnits();
  f.players = scene_.playerList();
  f.scriptJson = scene_.scenarioJson();
  return f;
}

void Editor::openMissionMaker(bool wizard) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  maker_ = true;
  setActive(true);
  scene_.setPaused(true);
  mk_->committed = scene_.scenario();
  mk_->dirty = false;
  mk_->savedSerial = history_.serial();
  if (wizard) showMakerWizard(0);
}

void Editor::makerEdited() {
  if (!mk_) return;
  mk_->dirty = true;
  makerCommit();
}

void Editor::makerDemo(int kind, int trigger) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  mk_->wizKind = std::clamp(kind, 0, static_cast<int>(MissionKind::Count) - 1);
  mk_->wizMapSource = 0;
  mk_->wizSize = 2;
  mk_->wizBiome = 0;
  mk_->wizLayout = -1;
  mk_->wizSeed = 1944;
  mk_->wizTowns = true;
  const FactionRegistry& armies = scene_.types().factions();
  mk_->wizPlayer = armies.playableIndex("ger");
  mk_->wizEnemy = armies.playableIndex("rus");
  mk_->wizAlly = -1;
  mk_->wizTitle = missionKindInfo(static_cast<MissionKind>(mk_->wizKind)).name;
  mk_->wizBriefing.clear();
  createFromWizard();
  if (trigger >= 0) {  // for screenshots: this trigger, wave, goal and path chosen
    mk_->page = kPageStory;
    mk_->trigger = mk_->wave = mk_->goal = selectedPath_ = trigger;
    mk_->placesTab = 1;
  }
}

void Editor::setMakerPage(int page) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  mk_->page = std::clamp(page, 0, kPageCount - 1);
}

void Editor::makerCommit() {
  if (!mk_ || !mk_->dirty) return;
  ScenarioScript& now = scene_.scenario();
  scene_.scenarioChanged();
  if (ImGui::GetCurrentContext() && ImGui::IsAnyItemActive()) return;  // still typing or dragging: one step when done
  history_.push("Script edit", std::make_shared<ScriptStep>(this, mk_->committed, now));
  mk_->committed = now;
  mk_->dirty = false;
  mk_->sinceCheck = 99;
}

void Editor::makerAutosave(float dt) {
  if (!mk_) return;
  mk_->sinceAutosave += dt;
  if (mk_->sinceAutosave < 90.0f || history_.serial() == mk_->savedSerial) return;
  mk_->sinceAutosave = 0;
  mk_->savedSerial = history_.serial();
  std::error_code ec;
  const std::string dir = scene_.mapsDir() + "autosave/";
  std::filesystem::create_directories(dir, ec);
  std::string name = sanitize(scene_.map().name);
  if (name.empty()) name = "mission";
  mk_->autosavePath = dir + name + ".lmap";
  std::string err;
  if (saveMap(mk_->autosavePath, scene_.map(), scene_.exportUnits(), scene_.playerList(), err, scene_.scenarioJson()))
    PNR_INFO("Autosaved %s", mk_->autosavePath.c_str());
  else
    PNR_WARN("Autosave failed: %s", err.c_str());
}

// --- Play-tests ---------------------------------------------------------------
void Editor::startMakerTest(int fromPhase) {
  if (!mk_) return;
  makerCommit();
  if (mk_->dirty) {  // a field still had focus: take the step now
    history_.push("Script edit", std::make_shared<ScriptStep>(this, mk_->committed, scene_.scenario()));
    mk_->committed = scene_.scenario();
    mk_->dirty = false;
  }
  MapFile f = currentFile();
  mk_->returnFile = std::make_unique<MapFile>(f);
  mk_->returnCamera = scene_.cameraFocus();
  mk_->testPhase = std::max(0, fromPhase);
  // Somebody has to play it: the first side played by a human, else side 1.
  bool human = false;
  for (const PlayerSetup& p : f.players) human |= p.active && p.human;
  if (!human && !f.players.empty()) f.players[0].human = true;
  makerTesting_ = true;
  keepHistory_ = true;
  scene_.setNextStartPhase(mk_->testPhase);
  scene_.setNextDifficulty(mk_->testDifficulty);
  scene_.replaceWorld(std::move(f), true);
  scene_.setNextDifficulty(-1);
  active_ = false;
  scene_.setPaused(false);
  scene_.setSpeed(1.0f);
  scene_.showStatus(mk_->testPhase > 0 ? "Testing from phase " + std::to_string(mk_->testPhase + 1) + " - F2 or the bar on top to go back"
                                       : "Testing the mission - F2 or the bar on top to go back",
                    4);
}

void Editor::endMakerTest() {
  if (!makerTesting_ || !mk_ || !mk_->returnFile) return;
  makerTesting_ = false;
  MapFile f = *mk_->returnFile;
  mk_->returnFile.reset();
  keepHistory_ = true;
  scene_.replaceWorld(std::move(f), true);
  scene_.focusCamera(mk_->returnCamera);
  mk_->committed = scene_.scenario();
  mk_->dirty = false;
  active_ = true;
  maker_ = true;
  scene_.setPaused(true);
  scene_.showStatus("Back in the Mission Maker: everything is as it was before the test", 3);
}

void Editor::drawMakerTestBar() {
  if (!makerTesting_) return;
  const ImGuiIO& io = ImGui::GetIO();
  const float w = ui::px(520);
  ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - w) * 0.5f, ui::px(6)));
  ImGui::SetNextWindowSize(ImVec2(w, 0));
  ImGui::SetNextWindowBgAlpha(0.9f);
  ImGui::Begin("##makertest", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::TextColored(kGoldText, ICON_PLAY " Testing");
  ImGui::SameLine();
  const int ph = scene_.sim().missionPhase();
  if (ph >= 0 && ph < static_cast<int>(scene_.scenario().phases.size()))
    ImGui::TextDisabled("phase %d: %s", ph + 1, scene_.scenario().phases[static_cast<size_t>(ph)].name.c_str());
  else
    ImGui::TextDisabled("%u s in", scene_.sim().tickCount() / TICKS_PER_SECOND);
  ImGui::SameLine(w - ui::px(250));
  if (ImGui::Button(ICON_ARROW_LEFT " Back to the Mission Maker (F2)", ImVec2(ui::px(236), 0))) endMakerTest();
  ImGui::End();
}

// --- Layout ---------------------------------------------------------------------
void Editor::drawMissionMaker() {
  if (!mk_) mk_ = std::make_unique<Maker>();
  drawMakerTopBar();
  drawMakerPanel();
  bool changed = false;
  // The Scenes page has its timeline where the phase board is.
  if (mk_->page == kPageScenes) {
    drawSceneTimeline(changed);
    mk_->scenePreviewing = mk_->scenePreview;
  } else {
    if (mk_->scenePreviewing) stopScenePreview();
    mk_->scenePreviewing = false;
    if (mk_->board) drawPhaseBoard(changed);
  }
  drawPhaseEditor(changed);
  drawMakerWizard();
  drawMakerChecks();
  drawMakerTour();
  if (changed) mk_->dirty = true;
  if (mk_->dirty && mk_->sinceCheck < 0) mk_->sinceCheck = 0;  // check again two seconds after the edits stop
  makerCommit();
  makerAutosave(ImGui::GetIO().DeltaTime);
  // The checker runs every few seconds while things change.
  mk_->sinceCheck += ImGui::GetIO().DeltaTime;
  if (mk_->sinceCheck > 2.0f) {
    mk_->sinceCheck = -1000;  // until the next edit
    runScriptCheck();
    mk_->issues = scriptIssues_;
  }
}

void Editor::drawMakerTopBar() {
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, topBarHeight()));
  ImGui::SetNextWindowBgAlpha(0.96f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::px(10), ui::px(7)));
  ImGui::Begin("##makerbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  ImGui::PopStyleVar();
  {
    ui::Bold b;
    ImGui::TextColored(kGoldText, ICON_FLAG " Mission Maker");
  }
  ImGui::SameLine();
  ImGui::TextDisabled("%s%s", scene_.map().name.c_str(), scene_.currentMapPath().empty() ? "  (not saved yet)" : "");
  ImGui::SameLine(0, ui::px(18));
  if (ImGui::Button(ICON_FILE " File")) ImGui::OpenPopup("##file");
  tourMark("file");
  if (ImGui::BeginPopup("##file")) {
    if (ImGui::MenuItem(ICON_PLUS " New mission...")) showMakerWizard(0);
    if (ImGui::MenuItem(ICON_FOLDER_OPEN " Open...")) {
      mapFiles_.clear();
      std::error_code ec;
      for (const auto& entry : std::filesystem::directory_iterator(scene_.mapsDir(), ec))
        if (entry.path().extension() == ".lmap") mapFiles_.push_back(entry.path().filename().string());
      std::sort(mapFiles_.begin(), mapFiles_.end());
      showOpen_ = true;
    }
    if (ImGui::MenuItem(ICON_SAVE " Save", "Ctrl+S")) {
      if (scene_.currentMapPath().empty()) {
        std::snprintf(nameBuf_, sizeof nameBuf_, "%s", scene_.map().name.c_str());
        showSaveAs_ = true;
      } else {
        save(scene_.currentMapPath());
      }
    }
    if (ImGui::MenuItem(ICON_SAVE " Save as...")) {
      std::snprintf(nameBuf_, sizeof nameBuf_, "%s", scene_.map().name.c_str());
      showSaveAs_ = true;
    }
    if (!mk_->autosavePath.empty()) ImGui::TextDisabled("Autosaved to %s", mk_->autosavePath.c_str());
    ImGui::Separator();
    if (ImGui::MenuItem(ICON_PACKAGE " Campaign and pack export...")) mk_->page = kPageCampaign;
    ImGui::Separator();
    if (ImGui::MenuItem(ICON_X " Leave the Mission Maker")) {
      maker_ = false;
      setActive(false);
      scene_.toMainMenu();
    }
    ImGui::EndPopup();
  }
  ImGui::SameLine();
  ImGui::BeginDisabled(!history_.canUndo());
  if (ImGui::Button(ICON_UNDO_2)) undo();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip(history_.canUndo() ? "Undo: %s (Ctrl+Z)" : "Nothing to undo", history_.canUndo() ? history_.undoLabel().c_str() : "");
  ImGui::EndDisabled();
  ImGui::SameLine(0, 2);
  ImGui::BeginDisabled(!history_.canRedo());
  if (ImGui::Button(ICON_REDO_2)) redo();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip(history_.canRedo() ? "Redo: %s (Ctrl+Y)" : "Nothing to redo", history_.canRedo() ? history_.redoLabel().c_str() : "");
  ImGui::EndDisabled();

  // Simple / Advanced.
  ImGui::SameLine(0, ui::px(18));
  for (int i = 0; i < 2; ++i) {
    if (i) ImGui::SameLine(0, 0);
    const bool on = mk_->simple == (i == 0);
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.45f, 0.22f, 1) : ImVec4(0.20f, 0.20f, 0.17f, 1));
    if (ImGui::Button(i == 0 ? "Simple" : "Advanced")) mk_->simple = i == 0;
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip(i == 0 ? "The everyday pieces of a mission: fewer choices, nothing you need to type but words."
                               : "Every condition and action there is, the full side settings, and the mission's Lua script.");
  }

  // Test, from the start or a phase.
  const ScenarioScript& s = scene_.scenario();
  ImGui::SameLine(0, ui::px(18));
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.42f, 0.22f, 1));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.54f, 0.28f, 1));
  if (ImGui::Button(ICON_PLAY " Test")) startMakerTest(0);
  tourMark("test");
  ImGui::PopStyleColor(2);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Play the mission from the start, as a player would. F2 or the bar on top brings you back\n"
                      "to the Mission Maker exactly as you left it.");
  ImGui::SameLine(0, 2);
  if (ImGui::Button(ICON_CHEVRON_DOWN "##testfrom")) ImGui::OpenPopup("##testfrom");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Test on another difficulty, or from a later phase");
  if (ImGui::BeginPopup("##testfrom")) {
    ImGui::TextUnformatted("Play it on");
    for (int d = 0; d < 3; ++d) {
      ImGui::SameLine();
      ImGui::RadioButton(d == 0 ? "easy" : d == 1 ? "normal" : "hard", &mk_->testDifficulty, d);
    }
    if (!s.phases.empty()) {
      ImGui::Separator();
      ImGui::TextDisabled("Test from a phase: the phases before it run their\nopening actions at once and their goals count as met.");
      for (int p = 0; p < static_cast<int>(s.phases.size()); ++p) {
        const std::string label = std::string(ICON_PLAY " ") + std::to_string(p + 1) + ". " + s.phases[static_cast<size_t>(p)].name;
        if (ImGui::MenuItem(label.c_str())) startMakerTest(p);
      }
    }
    ImGui::EndPopup();
  }

  // The checker.
  int errors = 0, warnings = 0;
  for (const script::Issue& i : mk_->issues) (i.severity == script::Issue::Error ? errors : warnings) += i.severity != script::Issue::Note;
  ImGui::SameLine(0, ui::px(12));
  ImGui::PushStyleColor(ImGuiCol_Text, errors ? ImVec4(1, 0.45f, 0.35f, 1) : warnings ? ImVec4(0.95f, 0.75f, 0.35f, 1) : ImVec4(0.55f, 0.85f, 0.5f, 1));
  const std::string check = errors || warnings ? std::string(ICON_TRIANGLE_ALERT " ") + std::to_string(errors + warnings) +
                                                     (errors + warnings == 1 ? " problem" : " problems")
                                               : std::string(ICON_CIRCLE_CHECK " No problems");
  if (ImGui::Button(check.c_str())) mk_->showChecks = !mk_->showChecks;
  tourMark("check");
  ImGui::PopStyleColor();
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("The checker looks over the mission as you work. Click for the list, with fixes.");

  ImGui::SameLine(0, ui::px(12));
  if (ImGui::Button(mk_->board ? ICON_LAYERS " Phases" : ICON_LAYERS " Phases")) mk_->board = !mk_->board;
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show or hide the phase board along the bottom.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_CIRCLE_HELP " Help")) ImGui::OpenPopup("##help");
  if (ImGui::BeginPopup("##help")) {
    if (ImGui::MenuItem(ICON_PLAY " Take the tour (five minutes)")) startMakerTour();
    if (ImGui::MenuItem(ICON_BOOK_OPEN " Script reference")) showScriptRef_ = true;
    ImGui::Separator();
    ImGui::TextDisabled("The guide: docs/MISSION_MAKER.md");
    ImGui::EndPopup();
  }
  ImGui::End();
  drawScriptReference();
}

void Editor::drawMakerPanel() {
  const ImGuiIO& io = ImGui::GetIO();
  const float top = topBarHeight() + 6, w = leftWidth() - 8;
  ImGui::SetNextWindowPos(ImVec2(6, top));
  ImGui::SetNextWindowSize(ImVec2(w, io.DisplaySize.y - top - 6));
  ImGui::SetNextWindowBgAlpha(0.985f);
  ImGui::Begin("##makerpanel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  // The pages, as a row of buttons with icons.
  const float bw = (ImGui::GetContentRegionAvail().x - 6 * 3) / static_cast<float>(kPageCount);
  for (int i = 0; i < kPageCount; ++i) {
    if (i) ImGui::SameLine(0, 3);
    const bool on = mk_->page == i;
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.45f, 0.22f, 1) : ImVec4(0.20f, 0.20f, 0.17f, 1));
    ImGui::PushID(i);
    const bool clicked = ImGui::Button(kPageIcons[i], ImVec2(bw, ui::px(30)));
    tourMark(i == kPagePlaces ? "page2" : i == kPageStory ? "page3" : "page");
    if (clicked) {
      mk_->page = i;
      // Each page brings its own tool.
      if (i == kPagePlaces) tool_ = Tool::Area;
      else if (i != kPageMap && tool_ != Tool::SelectUnits) tool_ = Tool::SelectUnits;
    }
    ImGui::PopID();
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s\n%s", kPageNames[i], kPageTips[i]);
  }
  {
    ui::Sized big(1.25f);
    ui::Bold b;
    ImGui::TextColored(kGoldText, "%s", kPageNames[mk_->page]);
  }
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("%s", kPageTips[mk_->page]);
  ImGui::PopStyleColor();
  ImGui::Separator();
  ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_None);
  bool changed = false;
  switch (mk_->page) {
    case kPageMission: drawMakerMissionPage(changed); break;
    case kPageMap: drawMakerMapPage(); break;
    case kPagePlaces: drawMakerPlacesPage(changed); break;
    case kPageStory: drawMakerStoryPage(changed); break;
    case kPageGoals: drawMakerGoalsPage(changed); break;
    case kPageWaves: drawMakerWavesPage(changed); break;
    case kPageSetPieces: drawMakerSetPiecesPage(changed); break;
    case kPageScenes: drawMakerScenesPage(changed); break;
    default: drawMakerCampaignPage(); break;
  }
  ImGui::EndChild();
  if (changed) mk_->dirty = true;
  ImGui::End();
}

// --- The Mission page --------------------------------------------------------------
void Editor::drawMakerMissionPage(bool& changed) {
  Map& m = scene_.map();
  const float labelW = ui::px(96);
  auto label = [&](const char* text) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
  };
  ImGui::SeparatorText("The mission");
  label("Title");
  ImGui::InputText("##title", &m.name);
  label("Author");
  ImGui::InputTextWithHint("##author", "your name", &m.author);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("Opening words");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Shown as the battle begins, under the title. The briefing before it is written on the Campaign page.");
  ImGui::InputTextMultiline("##desc", &m.description, ImVec2(-1, ImGui::GetTextLineHeight() * 4.5f));

  ImGui::SeparatorText("The sides");
  auto& players = scene_.players();
  int you = -1;
  for (int p = 0; p < MAX_PLAYERS && you < 0; ++p)
    if (players[static_cast<size_t>(p)].active && players[static_cast<size_t>(p)].human) you = p;
  const FactionRegistry& armies = scene_.types().factions();
  bool sides = false;
  for (int p = 0; p < MAX_PLAYERS; ++p) {
    PlayerSetup& ps = players[static_cast<size_t>(p)];
    if (!ps.active) continue;
    ImGui::PushID(p);
    ImGui::ColorButton("##c", ImVec4((ps.color & 255) / 255.0f, ((ps.color >> 8) & 255) / 255.0f, ((ps.color >> 16) & 255) / 255.0f, 1),
                       ImGuiColorEditFlags_NoTooltip, ImVec2(ui::px(14), ui::px(14)));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
    sides |= ImGui::InputText("##name", &ps.name);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    int army = armies.playableIndex(ps.faction);
    if (ImGui::Combo("##army", &army, armies.comboItems())) {
      const std::string old = armies.nameOf(ps.faction);
      ps.faction = armies.playableId(army);
      if (ps.name.empty() || ps.name == old) ps.name = armies.nameOf(ps.faction);
      sides = true;
    }
    // Who plays it, and whose side it is on.
    ImGui::Dummy(ImVec2(ui::px(18), 0));
    ImGui::SameLine();
    int who = p == you ? 0 : ps.human ? 0 : 1 + ps.difficulty;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.48f);
    if (ImGui::Combo("##who", &who, "The player\0Computer, easy\0Computer, normal\0Computer, hard\0")) {
      if (who == 0) {
        for (PlayerSetup& o : players) o.human = false;
        ps.human = true;
      } else {
        ps.human = false;
        ps.difficulty = static_cast<uint8_t>(who - 1);
      }
      sides = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    const int youTeam = you >= 0 ? players[static_cast<size_t>(you)].team : 0;
    int rel = p == you ? 0 : ps.team == youTeam ? 1 : 2;
    if (p == you) {
      ImGui::TextDisabled("you");
    } else if (ImGui::Combo("##rel", &rel, "you\0an ally\0an enemy\0") && rel > 0) {
      ps.team = static_cast<uint8_t>(rel == 1 ? youTeam : (youTeam == 0 ? 1 : 0));
      sides = true;
    }
    if (!mk_->simple) {
      ImGui::Dummy(ImVec2(ui::px(18), 0));
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.48f);
      sides |= ImGui::InputInt("##cr", &ps.credits, 100, 1000);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Supplies at the start.");
      ImGui::SameLine();
      if (p != you && ImGui::SmallButton("Remove side")) {
        ps.active = false;
        sides = true;
      }
    }
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0, ui::px(2)));
  }
  int open = 0;
  for (const PlayerSetup& ps : players) open += ps.active ? 1 : 0;
  if (open < MAX_PLAYERS && ImGui::Button(ICON_PLUS " Add a side")) {
    for (PlayerSetup& ps : players)
      if (!ps.active) {
        ps.active = true;
        ps.human = false;
        ps.team = 1;
        if (ps.name.empty()) ps.name = armies.nameOf(ps.faction);
        sides = true;
        break;
      }
  }
  if (sides) scene_.applyPlayers();
  if (you < 0) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "No side is played by the player: choose one.");
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("Computer sides fight with what the mission gives them. Let them build a base and train with "
                     "'the computer playing ... may build' on the Story page.");
  ImGui::PopStyleColor();

  ImGui::SeparatorText("Difficulty");
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("Players choose easy, normal or hard. Waves bring the numbers you set for each (Waves page); "
                     "'units appear' lines marked 'scale with difficulty' bring 70%% on easy and 135%% on hard.");
  ImGui::PopStyleColor();
  bool follows = scene_.scenario().computerFollowsDifficulty;
  if (ImGui::Checkbox("Enemy computers also play a step easier or harder", &follows)) {
    scene_.scenario().computerFollowsDifficulty = follows;
    changed = true;
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Off (the default for new missions): the difficulty is done once, by the numbers of units.\n"
                      "On: on hard the enemy computers also play one level harder, on easy one level easier.");
  changed |= drawSkySettings(scene_.scenario());
}

// --- The Map page ------------------------------------------------------------------
void Editor::drawMakerMapPage() {
  const char* tabs[3] = {ICON_MOUNTAIN " Terrain", ICON_USERS " Units", ICON_FLAG " Sides"};
  const int n = mk_->simple ? 2 : 3;
  const float w = (ImGui::GetContentRegionAvail().x - 4 * (n - 1)) / n;
  for (int i = 0; i < n; ++i) {
    if (i) ImGui::SameLine(0, 4);
    const bool on = mk_->mapTab == i;
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.45f, 0.22f, 1) : ImVec4(0.22f, 0.22f, 0.18f, 1));
    if (ImGui::Button(tabs[i], ImVec2(w, 0))) {
      mk_->mapTab = i;
      if (i == 0 && !isTerrainTool()) tool_ = Tool::Raise;
      if (i == 1 && tool_ != Tool::PlaceUnits && tool_ != Tool::SelectUnits) tool_ = Tool::PlaceUnits;
    }
    ImGui::PopStyleColor();
  }
  if (mk_->mapTab >= n) mk_->mapTab = 0;
  ImGui::Separator();
  if (mk_->mapTab == 0) {
    if (tool_ > Tool::Oil) tool_ = Tool::Raise;
    drawTerrainTab();
  } else if (mk_->mapTab == 1) {
    if (tool_ != Tool::PlaceUnits && tool_ != Tool::SelectUnits) tool_ = Tool::PlaceUnits;
    drawUnitsTab();
  } else {
    drawSidesTab();
  }
}


// --- The checker ---------------------------------------------------------------------
int Editor::issueCount(int where, int index) const {
  if (!mk_) return 0;
  int n = 0;
  for (const script::Issue& i : mk_->issues) n += i.where == where && i.index == index && i.severity != script::Issue::Note;
  return n;
}

bool Editor::drawIssuesHere(int where, int index) {
  bool changed = false;
  for (size_t k = 0; k < mk_->issues.size(); ++k) {
    const script::Issue& i = mk_->issues[k];
    if (i.where != where || i.index != index) continue;
    ImGui::PushID(static_cast<int>(k) + 5000);
    const ImVec4 col = i.severity == script::Issue::Error ? ImVec4(1, 0.45f, 0.35f, 1)
                       : i.severity == script::Issue::Warning ? ImVec4(0.95f, 0.75f, 0.35f, 1)
                                                              : ImVec4(0.6f, 0.6f, 0.6f, 1);
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - (i.fix ? ui::px(150) : 0));
    ImGui::TextWrapped("%s %s", i.severity == script::Issue::Error ? ICON_CIRCLE_X : i.severity == script::Issue::Warning ? ICON_TRIANGLE_ALERT : ICON_INFO,
                       i.text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    if (i.fix) {
      ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(140) + ImGui::GetCursorPosX());
      if (ImGui::SmallButton(script::fixLabel(i.fix)) && script::applyFix(scene_.scenario(), i)) {
        changed = true;
        mk_->dirty = true;
        mk_->sinceCheck = 99;
      }
    }
    ImGui::PopID();
  }
  return changed;
}

void Editor::drawMakerChecks() {
  if (!mk_->showChecks) return;
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - ui::px(520), topBarHeight() + 8), ImGuiCond_Appearing);
  ImGui::SetNextWindowSize(ImVec2(ui::px(510), ui::px(380)), ImGuiCond_Appearing);
  if (!ImGui::Begin(ICON_TRIANGLE_ALERT " Problems###makerchecks", &mk_->showChecks)) {
    ImGui::End();
    return;
  }
  ImGui::TextDisabled("Found as you work. 'Show' takes you to the place; some can be fixed with one click.");
  if (mk_->issues.empty()) ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.5f, 1), ICON_CIRCLE_CHECK " The checker found nothing wrong.");
  const ScenarioScript& s = scene_.scenario();
  for (size_t k = 0; k < mk_->issues.size(); ++k) {
    const script::Issue i = mk_->issues[k];
    ImGui::PushID(static_cast<int>(k));
    const ImVec4 col = i.severity == script::Issue::Error ? ImVec4(1, 0.45f, 0.35f, 1)
                       : i.severity == script::Issue::Warning ? ImVec4(0.95f, 0.75f, 0.35f, 1)
                                                              : ImVec4(0.6f, 0.6f, 0.6f, 1);
    ImGui::TextColored(col, "%s", i.severity == script::Issue::Error ? ICON_CIRCLE_X : i.severity == script::Issue::Warning ? ICON_TRIANGLE_ALERT : ICON_INFO);
    ImGui::SameLine();
    const float buttons = ui::px(i.fix ? 200 : 54);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - buttons);
    if (i.where == script::Issue::InTrigger && i.trigger >= 0 && i.trigger < static_cast<int>(s.triggers.size()))
      ImGui::TextWrapped("'%s': %s", s.triggers[static_cast<size_t>(i.trigger)].name.c_str(), i.text.c_str());
    else
      ImGui::TextWrapped("%s", i.text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - buttons + ImGui::GetCursorPosX() + ui::px(6));
    if (i.where != script::Issue::InScript && ImGui::SmallButton("Show")) {
      switch (i.where) {
        case script::Issue::InTrigger:
          mk_->page = kPageStory;
          mk_->trigger = i.index;
          mk_->storyPhase = -2;
          break;
        case script::Issue::InPhase:
          mk_->phase = i.index;
          mk_->editPhase = true;
          mk_->board = true;
          break;
        case script::Issue::InWave:
          mk_->page = kPageWaves;
          mk_->wave = i.index;
          break;
        case script::Issue::InGoal:
          mk_->page = kPageGoals;
          mk_->goal = i.index;
          break;
        case script::Issue::InPath:
          mk_->page = kPagePlaces;
          mk_->placesTab = 1;
          selectedPath_ = i.index;
          break;
        case script::Issue::InArea:
          mk_->page = kPagePlaces;
          mk_->placesTab = 0;
          selectedArea_ = i.index;
          if (i.index >= 0 && i.index < static_cast<int>(s.areas.size())) {
            const ScriptArea& a = s.areas[static_cast<size_t>(i.index)];
            scene_.centerOn({(a.x0 + a.x1) * 128, (a.y0 + a.y1) * 128});
          }
          break;
        default:
          break;
      }
    }
    if (i.fix) {
      ImGui::SameLine();
      if (ImGui::SmallButton(script::fixLabel(i.fix)) && script::applyFix(scene_.scenario(), i)) {
        mk_->dirty = true;
        mk_->sinceCheck = 99;
      }
    }
    ImGui::PopID();
  }
  ImGui::End();
}

}  // namespace legion
