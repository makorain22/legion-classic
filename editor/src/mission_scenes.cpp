// Pioneer Editor - the Mission Maker's Scenes page (9.23): cutscenes and
// scripted scenes. The page lists the mission's sequences and edits the one
// chosen (its name, when it plays, whether it takes the camera) and the event
// chosen on its timeline, field by field, with each field's help. The
// timeline replaces the phase board along the bottom while the page is open:
// drag events along it, double-click a track to add one, Delete to remove it.
// Dragging the playhead (or Play) shows the scene on the map as the game will
// - the camera, fades, titles, captions, subtitles and overlays - and "Test
// from here" plays it for real from the playhead.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <nlohmann/json.hpp>

#include "editor.hpp"
#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/sequence.hpp"
#include "pioneer/ui/icons.hpp"
#include "pioneer/ui/mission_views.hpp"
#include "pioneer/ui/script_fields.hpp"
#include "pioneer/ui/timeline.hpp"

using namespace pioneer;
namespace fs = std::filesystem;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
const char* const kTrackIcons[] = {ICON_VIDEO, ICON_USERS, ICON_ZAP, ICON_MESSAGE_SQUARE, ICON_FILE_TEXT, ICON_GIT_BRANCH};
const char* const kTrackNames[] = {"Camera", "Actors", "Effects", "Dialogue", "Screen", "Flow"};

std::string clockLabel(float tenths) {
  char buf[24];
  const int t = static_cast<int>(std::lround(std::max(0.0f, tenths)));
  std::snprintf(buf, sizeof buf, "%d:%02d.%d", t / 600, (t / 10) % 60, t % 10);
  return buf;
}
int trackIndex(const std::string& id) {
  const auto& tracks = script::sequenceTracks();
  for (size_t i = 0; i < tracks.size(); ++i)
    if (id == tracks[i].id) return static_cast<int>(i);
  return -1;
}
std::vector<std::string> choicesOf(const char* c) {
  std::vector<std::string> v;
  std::string cur;
  for (const char* p = c; *p; ++p) {
    if (*p == '|') {
      v.push_back(cur);
      cur.clear();
    } else {
      cur += *p;
    }
  }
  v.push_back(cur);
  return v;
}
// A combo over a list of names that also takes a name typed in (for names given later, by other scenes or in Lua).
bool nameCombo(const char* id, std::string& value, const std::vector<std::string>& names, const char* none) {
  bool changed = false;
  ImGui::PushID(id);
  const float w = ImGui::CalcItemWidth();
  ImGui::SetNextItemWidth(std::max(40.0f, w - ImGui::GetFrameHeight() - 4));
  changed |= ImGui::InputTextWithHint("##t", none, &value);
  ImGui::SameLine(0, 4);
  if (ImGui::BeginCombo("##c", "", ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
    if (*none && ImGui::Selectable(none, value.empty())) {
      value.clear();
      changed = true;
    }
    for (const std::string& n : names)
      if (ImGui::Selectable(n.c_str(), n == value)) {
        value = n;
        changed = true;
      }
    if (names.empty()) ImGui::TextDisabled("(none in the mission yet)");
    ImGui::EndCombo();
  }
  ImGui::PopID();
  return changed;
}
}  // namespace

// The names units carry or will carry: given by script lines, waves, other scenes, or on the map.
std::vector<std::string> Editor::knownUnitNames() const {
  std::set<std::string> names;
  const ScenarioScript& s = scene_.scenario();
  auto acts = [&](const std::vector<Action>& list) {
    for (const Action& a : list)
      if ((a.type == ActionType::NameUnits || a.type == ActionType::SpawnNamed) && !a.text.empty()) names.insert(a.text);
  };
  for (const Trigger& t : s.triggers) acts(t.actions);
  for (const MissionPhase& p : s.phases) acts(p.onEnter);
  for (const MissionGoal& g : s.goals) {
    acts(g.onDone);
    acts(g.onFail);
    if (!g.unit.empty()) names.insert(g.unit);
  }
  for (const MissionWave& w : s.waves) names.insert(w.unitName.empty() ? "wave:" + w.name : w.unitName);
  for (const MissionSequence& q : s.sequences)
    for (const MissionSequence::Event& e : q.events)
      if (e.track == "actor" && e.kind == "spawn" && !seq::param(e, "unit").empty()) names.insert(seq::param(e, "unit"));
  for (const std::string& n : scene_.sim().names())
    if (!n.empty()) names.insert(n);
  return {names.begin(), names.end()};
}

std::string Editor::sceneLibraryDir() const {
  if (mk_ && !mk_->packDir.empty()) return mk_->packDir + "/scenes/";
  return scene_.app().userDir() + "scenes/";
}

void Editor::stopScenePreview() {
  if (!mk_) return;
  mk_->scenePlay = false;
  scene_.previewScene(-1, 0);
}

void Editor::makerSceneDemo(const std::string& tpl, int tenths, bool test) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  ScenarioScript& s = scene_.scenario();
  std::vector<std::string> areas;
  for (const ScriptArea& a : s.areas) areas.push_back(a.name);
  // The places a story is about, not where it starts: the objective first if there is one.
  if (areas.size() > 1) std::rotate(areas.begin(), areas.begin() + 1, areas.end());
  MissionSequence q = seq::makeTemplate(tpl, areas, "Actors");
  if (q.events.empty()) return;
  s.sequences.push_back(std::move(q));
  scene_.scenarioChanged();
  mk_->committed = s;
  mk_->page = kPageScenes;
  mk_->scene = static_cast<int>(s.sequences.size()) - 1;
  mk_->sceneEvent = 0;
  mk_->sceneView.cursor = tenths;
  mk_->scenePlayAt = static_cast<float>(tenths);
  mk_->scenePreview = true;
  if (test) {
    startMakerTest(0);
    scene_.sim().testSequence(mk_->scene, tenths);
  }
}

// One field of an event, by its kind.
bool Editor::sceneField(const seq::Param& p, MissionSequence::Event& e) {
  const ScenarioScript& s = scene_.scenario();
  std::string value = seq::param(e, p.key);
  bool changed = false;
  ImGui::PushID(p.key);
  auto listOf = [&](auto& items, auto name) {
    std::vector<std::string> v;
    for (const auto& it : items) v.push_back(name(it));
    return v;
  };
  switch (p.kind) {
    case seq::ParamKind::Area:
      changed = nameCombo("a", value, listOf(s.areas, [](const ScriptArea& a) { return a.name; }), p.optional ? "(none)" : "");
      break;
    case seq::ParamKind::Path:
      changed = nameCombo("p", value, listOf(s.paths, [](const MissionPath& q) { return q.name; }), "(none)");
      break;
    case seq::ParamKind::Trigger:
      changed = nameCombo("t", value, listOf(s.triggers, [](const Trigger& t) { return t.name; }), "");
      break;
    case seq::ParamKind::Sequence:
      changed = nameCombo("q", value, listOf(s.sequences, [](const MissionSequence& q) { return q.name; }), "");
      break;
    case seq::ParamKind::UnitName:
      changed = nameCombo("u", value, knownUnitNames(), "");
      break;
    case seq::ParamKind::UnitType: {
      // The registry's own unit picker, through a stand-in action.
      Action a = script::makeAction(ActionType::SpawnUnits);
      a.unitType = scene_.types().find(value);
      const script::Field* f = script::entry(ActionType::SpawnUnits).field(script::Slot::UnitType);
      script::Field required = *f;
      required.optional = false;
      if (ui::editField(required, a, fieldContext())) {
        value = a.unitType >= 0 && a.unitType < static_cast<int32_t>(scene_.types().size()) ? scene_.types().get(a.unitType).id : std::string();
        changed = true;
      }
      break;
    }
    case seq::ParamKind::Side: {
      int side = std::clamp(seq::paramInt(e, p.key, std::atoi(p.def)), 0, MAX_PLAYERS - 1);
      const auto& players = scene_.players();
      auto label = [&](int i) {
        const std::string& n = players[static_cast<size_t>(i)].name;
        return "Side " + std::to_string(i + 1) + (players[static_cast<size_t>(i)].active && !n.empty() ? " (" + n + ")" : "");
      };
      if (ImGui::BeginCombo("##s", label(side).c_str())) {
        for (int i = 0; i < MAX_PLAYERS; ++i)
          if (ImGui::Selectable(label(i).c_str(), i == side)) {
            value = std::to_string(i);
            changed = true;
          }
        ImGui::EndCombo();
      }
      break;
    }
    case seq::ParamKind::Seconds:
    case seq::ParamKind::Number: {
      float v = seq::paramSeconds(e, p.key, -12345.0f);
      const bool empty = v == -12345.0f;
      if (empty) v = 0;
      if (p.kind == seq::ParamKind::Seconds ? ImGui::InputFloat("##n", &v, 0.5f, 5.0f, empty ? (*p.def ? p.def : "-") : "%.1f s")
                                            : ImGui::InputFloat("##n", &v, 1.0f, 10.0f, empty ? (*p.def ? p.def : "-") : "%g")) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%g", p.kind == seq::ParamKind::Seconds ? std::max(0.0f, v) : v);
        value = buf;
        changed = true;
      }
      if (!empty && p.optional && ImGui::BeginPopupContextItem()) {
        if (ImGui::MenuItem("Clear (use the default)")) {
          value.clear();
          changed = true;
        }
        ImGui::EndPopup();
      }
      break;
    }
    case seq::ParamKind::Choice: {
      const std::vector<std::string> opts = choicesOf(p.choices);
      if (value.empty()) value = p.def;
      if (ImGui::BeginCombo("##c", value.c_str())) {
        for (const std::string& o : opts)
          if (ImGui::Selectable(o.c_str(), o == value)) {
            value = o;
            changed = true;
          }
        ImGui::EndCombo();
      }
      break;
    }
    case seq::ParamKind::Text:
      if (std::string(p.key) == "text" && e.track != "flow") changed = ImGui::InputTextMultiline("##x", &value, ImVec2(-1, ImGui::GetTextLineHeight() * 2.6f));
      else changed = ImGui::InputTextWithHint("##x", p.optional ? "(none)" : "", &value);
      break;
    case seq::ParamKind::Music:
      changed = nameCombo("m", value, {"calm", "battle", "victory", "defeat"}, "(automatic)");
      break;
    default:  // sounds, weapons, flags: by id
      changed = ImGui::InputTextWithHint("##x", *p.def ? p.def : (p.optional ? "(none)" : "id"), &value);
      break;
  }
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup)) ImGui::SetTooltip("%s", p.help);
  ImGui::PopID();
  if (changed) seq::setParam(e, p.key, value);
  return changed;
}

void Editor::drawMakerScenesPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  std::vector<MissionSequence>& list = s.sequences;
  int& sel = mk_->scene;
  if (sel >= static_cast<int>(list.size())) sel = static_cast<int>(list.size()) - 1;
  if (sel < 0 && !list.empty()) sel = 0;
  // --- The list ---
  ImGui::SeparatorText("Scenes");
  ImGui::BeginChild("##scenes", ImVec2(0, ui::px(130)), ImGuiChildFlags_Borders);
  for (size_t i = 0; i < list.size(); ++i) {
    const MissionSequence& q = list[i];
    ImGui::PushID(static_cast<int>(i));
    std::string label = std::string(q.cinematic ? ICON_FILM " " : ICON_PLAY " ") + q.name;
    if (q.role == "intro") label += "   (intro)";
    if (q.role == "outro") label += "   (outro)";
    const int issues = issueCount(script::Issue::InSequence, static_cast<int>(i));
    if (issues) label += "   " ICON_TRIANGLE_ALERT;
    if (ImGui::Selectable(label.c_str(), sel == static_cast<int>(i))) {
      if (sel != static_cast<int>(i)) {
        mk_->sceneEvent = -1;
        mk_->sceneView.cursor = 0;
      }
      sel = static_cast<int>(i);
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s, %s long, %zu events%s", q.cinematic ? "A cutscene (takes the camera)" : "A scene played in the game",
                        clockLabel(static_cast<float>(seq::sequenceLength(q))).c_str(), q.events.size(), issues ? "\nThe checker has something to say about it." : "");
    ImGui::PopID();
  }
  if (list.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("No scenes yet. A scene is a timeline of events: the camera moving, units acting, explosions, radio, "
                       "titles. Start from a template, or an empty one.");
    ImGui::PopStyleColor();
  }
  ImGui::EndChild();
  auto add = [&](MissionSequence q) {
    std::set<std::string> taken;
    for (const MissionSequence& o : list) taken.insert(o.name);
    const std::string base = q.name;
    for (int n = 2; taken.count(q.name); ++n) q.name = base + " " + std::to_string(n);
    list.push_back(std::move(q));
    sel = static_cast<int>(list.size()) - 1;
    mk_->sceneEvent = -1;
    mk_->sceneView.cursor = 0;
    changed = true;
  };
  if (ImGui::Button(ICON_PLUS " Empty")) {
    MissionSequence q;
    q.name = "Scene";
    const seq::Kind* fade = seq::findKind("screen", "fade");
    q.events.push_back(seq::makeEvent(*fade, 0));
    add(std::move(q));
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("A new scene that fades in from black: add events on the timeline below.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_LAYERS " From a template...")) {
    if (mk_->tplArea0.empty() && !s.areas.empty()) mk_->tplArea0 = s.areas[0].name;
    if (mk_->tplArea1.empty() && s.areas.size() > 1) mk_->tplArea1 = s.areas[1].name;
    ImGui::OpenPopup("##templates");
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_FOLDER_OPEN " Library...")) {
    mk_->libraryFiles.clear();
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(sceneLibraryDir(), ec))
      if (f.path().extension() == ".json") mk_->libraryFiles.push_back(f.path().stem().string());
    std::sort(mk_->libraryFiles.begin(), mk_->libraryFiles.end());
    ImGui::OpenPopup("##library");
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Scenes you saved for use in other missions (%s).", mk_->packDir.empty() ? "in your own folder" : "in the open pack: they travel with it");
  if (ImGui::BeginPopup("##templates")) {
    ImGui::TextColored(kGoldText, "A scene to start from");
    ImGui::TextDisabled("Built round the places and the units you choose:");
    std::vector<std::string> areaNames;
    for (const ScriptArea& a : s.areas) areaNames.push_back(a.name);
    ImGui::SetNextItemWidth(ui::px(200));
    nameCombo("a0", mk_->tplArea0, areaNames, "");
    ImGui::SameLine();
    ImGui::TextUnformatted("main place");
    ImGui::SetNextItemWidth(ui::px(200));
    nameCombo("a1", mk_->tplArea1, areaNames, "");
    ImGui::SameLine();
    ImGui::TextUnformatted("second place");
    ImGui::SetNextItemWidth(ui::px(200));
    nameCombo("u", mk_->tplUnits, knownUnitNames(), "Actors");
    ImGui::SameLine();
    ImGui::TextUnformatted("units (by name)");
    ImGui::Separator();
    for (const seq::Template& t : seq::templates()) {
      if (ImGui::Selectable(t.name)) {
        MissionSequence q = seq::makeTemplate(t.id, {mk_->tplArea0, mk_->tplArea1.empty() ? mk_->tplArea0 : mk_->tplArea1}, mk_->tplUnits);
        if (std::string(t.id) == "flyover") q.role = list.empty() ? "intro" : "";
        add(std::move(q));
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", t.summary);
    }
    if (s.areas.empty()) ImGui::TextColored(ImVec4(0.95f, 0.6f, 0.4f, 1), "The mission has no areas yet: draw some on the Places page.");
    ImGui::EndPopup();
  }
  if (ImGui::BeginPopup("##library")) {
    ImGui::TextColored(kGoldText, "Saved scenes");
    for (const std::string& name : mk_->libraryFiles)
      if (ImGui::Selectable(name.c_str())) {
        std::ifstream in(sceneLibraryDir() + name + ".json");
        try {
          const nlohmann::json j = nlohmann::json::parse(in);
          ScenarioScript one = scriptFromJson(nlohmann::json{{"sequences", nlohmann::json::array({j})}}, &scene_.types());
          if (!one.sequences.empty()) add(std::move(one.sequences[0]));
        } catch (const std::exception& ex) {
          scene_.showStatus(std::string("Couldn't read that scene: ") + ex.what(), 4);
        }
      }
    if (mk_->libraryFiles.empty()) ImGui::TextDisabled("Nothing saved yet: choose a scene and press Save to library.");
    ImGui::EndPopup();
  }
  if (sel < 0) return;
  MissionSequence& q = list[static_cast<size_t>(sel)];
  // --- The scene ---
  ImGui::SeparatorText("This scene");
  const float labelW = ui::px(92);
  auto label = [&](const char* text, const char* tip) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    if (tip && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
  };
  label("Name", nullptr);
  changed |= ImGui::InputText("##qname", &q.name);
  label("Plays", "When the scene plays. Any scene can also be played by the Play scene action (a trigger, a phase's on-entry, a goal).");
  static const char* kRoles[] = {"when a trigger or a phase plays it", "as the mission begins (intro)", "on victory, before the debrief (outro)"};
  int role = q.role == "intro" ? 1 : q.role == "outro" ? 2 : 0;
  if (ImGui::Combo("##role", &role, kRoles, 3)) {
    q.role = role == 1 ? "intro" : role == 2 ? "outro" : "";
    changed = true;
  }
  changed |= ImGui::Checkbox("Cutscene", &q.cinematic);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("On: letterbox, the camera is the scene's and the player gives no orders until it ends.\n"
                      "Off: it plays out while the player goes on playing (a counter-attack, a convoy, radio) - the camera stays the player's.");
  ImGui::SameLine();
  changed |= ImGui::Checkbox("Can be skipped", &q.skippable);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Space or Enter skips it; whatever was still to happen in the world happens at once.");
  ImGui::SameLine();
  bool keep = !q.release;
  if (ImGui::Checkbox("Keep actors", &keep)) {
    q.release = !keep;
    changed = true;
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("The units the scene ordered about are its actors: no one else commands them while it plays.\n"
                      "Off: they go back to their side when it ends. On: they stay locked (for set pieces that carry on).");
  // How it gets played, if nothing plays it.
  if (q.role.empty()) {
    bool played = false;
    auto scan = [&](const std::vector<Action>& acts) {
      for (const Action& a : acts) played = played || (a.type == ActionType::PlaySequence && a.value == sel);
    };
    for (const Trigger& t : s.triggers) scan(t.actions);
    for (const MissionPhase& p : s.phases) scan(p.onEnter);
    for (const MissionGoal& g : s.goals) {
      scan(g.onDone);
      scan(g.onFail);
    }
    for (const MissionSequence& o : s.sequences)
      for (const MissionSequence::Event& e : o.events)
        played = played || (e.kind == "action" && seq::param(e, "do") == "sequence" && seq::sequenceIndex(s, seq::param(e, "target")) == sel);
    if (!played) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.75f, 0.45f, 1));
      ImGui::TextWrapped(ICON_INFO " Nothing plays this scene yet.");
      ImGui::PopStyleColor();
      if (!s.phases.empty()) {
        ImGui::SetNextItemWidth(ui::px(150));
        if (ImGui::BeginCombo("##playin", "Play it as a phase begins")) {
          for (size_t p = 0; p < s.phases.size(); ++p)
            if (ImGui::Selectable((std::to_string(p + 1) + ": " + s.phases[p].name).c_str())) {
              Action a = script::makeAction(ActionType::PlaySequence);
              a.value = sel;
              s.phases[p].onEnter.push_back(a);
              changed = true;
            }
          ImGui::EndCombo();
        }
        ImGui::SameLine();
      }
      if (ImGui::SmallButton("Make it the intro")) {
        q.role = "intro";
        changed = true;
      }
    }
  }
  if (ImGui::Button(ICON_COPY " Duplicate")) {
    MissionSequence copy = q;
    copy.role.clear();
    add(std::move(copy));
    return;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_SAVE " Save to library")) {
    std::error_code ec;
    fs::create_directories(sceneLibraryDir(), ec);
    ScenarioScript one;
    one.sequences.push_back(q);
    const nlohmann::json j = scriptToJson(one, &scene_.types())["sequences"][0];
    std::string file = q.name;
    for (char& c : file)
      if (!std::isalnum(static_cast<unsigned char>(c)) && c != ' ' && c != '-' && c != '_') c = '_';
    std::ofstream(sceneLibraryDir() + file + ".json") << j.dump(2);
    scene_.showStatus("Saved '" + q.name + "' to the scene library", 3);
  }
  ImGui::SameLine();
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.18f, 0.14f, 1));
  if (ImGui::Button(ICON_TRASH_2 " Delete")) ImGui::OpenPopup("##delscene");
  ImGui::PopStyleColor();
  if (ImGui::BeginPopup("##delscene")) {
    ImGui::Text("Delete '%s'?", q.name.c_str());
    if (ImGui::Button("Delete it")) {
      // Play / Stop scene lines and conditions that named later scenes now name one less.
      const int gone = sel;
      auto fixActs = [&](std::vector<Action>& acts) {
        std::erase_if(acts, [&](const Action& a) { return (a.type == ActionType::PlaySequence || a.type == ActionType::StopSequence) && a.value == gone; });
        for (Action& a : acts)
          if ((a.type == ActionType::PlaySequence || a.type == ActionType::StopSequence) && a.value > gone) --a.value;
      };
      auto fixConds = [&](std::vector<Condition>& cs) {
        for (Condition& c : cs)
          if ((c.type == CondType::SequencePlaying || c.type == CondType::SequenceDone) && c.value > gone) --c.value;
      };
      for (Trigger& t : s.triggers) {
        fixActs(t.actions);
        fixConds(t.conditions);
      }
      for (MissionPhase& p : s.phases) {
        fixActs(p.onEnter);
        fixConds(p.enter);
      }
      for (MissionGoal& g : s.goals) {
        fixActs(g.onDone);
        fixActs(g.onFail);
      }
      list.erase(list.begin() + gone);
      sel = std::min(gone, static_cast<int>(list.size()) - 1);
      mk_->sceneEvent = -1;
      stopScenePreview();
      changed = true;
      ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
      return;
    }
    ImGui::EndPopup();
  }
  drawIssuesHere(script::Issue::InSequence, sel);
  // --- The event chosen on the timeline ---
  int& ei = mk_->sceneEvent;
  if (ei >= static_cast<int>(q.events.size())) ei = -1;
  ImGui::SeparatorText("Event");
  if (ei < 0) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Click an event on the timeline below to edit it; double-click a track to add one there. Drag events "
                       "along the timeline to move them, and the end of a bar to make it longer. Drag the playhead to see "
                       "the scene on the map.");
    ImGui::PopStyleColor();
    return;
  }
  MissionSequence::Event& e = q.events[static_cast<size_t>(ei)];
  const int ti = trackIndex(e.track);
  label("Track", nullptr);
  ImGui::TextColored(kGoldText, "%s %s", ti >= 0 ? kTrackIcons[ti] : "", ti >= 0 ? kTrackNames[ti] : e.track.c_str());
  label("Kind", nullptr);
  const seq::Kind* k = seq::findKind(e.track, e.kind);
  if (ImGui::BeginCombo("##kind", k ? k->name : e.kind.c_str())) {
    for (const seq::Kind& o : seq::kinds()) {
      if (e.track != o.track) continue;
      if (ImGui::Selectable(o.name, k == &o)) {
        // Keep the fields both kinds have; the rest at the new kind's defaults.
        MissionSequence::Event fresh = seq::makeEvent(o, e.at);
        for (auto& [key, value] : fresh.params)
          if (!seq::param(e, key).empty()) value = seq::param(e, key);
        e = std::move(fresh);
        k = &o;
        changed = true;
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", o.summary);
    }
    ImGui::EndCombo();
  }
  label("At", "Seconds from the start of the scene.");
  float at = e.at / 10.0f;
  if (ImGui::InputFloat("##at", &at, 0.5f, 5.0f, "%.1f s")) {
    e.at = std::clamp(static_cast<int32_t>(std::lround(at * 10.0f)), 0, 36000);
    changed = true;
  }
  if (k) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", k->summary);
    ImGui::TextWrapped("Example: %s", k->example);
    ImGui::PopStyleColor();
    for (const seq::Param& p : k->params) {
      label(p.label, p.help);
      changed |= sceneField(p, e);
    }
  }
  if (ImGui::Button(ICON_COPY " Copy to the playhead")) {
    MissionSequence::Event copy = e;
    copy.at = mk_->sceneView.cursor;
    q.events.push_back(std::move(copy));
    ei = static_cast<int>(q.events.size()) - 1;
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_TRASH_2 " Remove")) {
    q.events.erase(q.events.begin() + ei);
    ei = -1;
    changed = true;
  }
}

// The timeline along the bottom while the Scenes page is open.
void Editor::drawSceneTimeline(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const ImGuiIO& io = ImGui::GetIO();
  const float x0 = leftWidth() + 2, h = ui::px(mk_->boardHeight);
  ImGui::SetNextWindowPos(ImVec2(x0, io.DisplaySize.y - h - 6));
  ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x - x0 - 6, h));
  ImGui::SetNextWindowBgAlpha(0.93f);
  ImGui::Begin("##scenetimeline", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  const int sel = mk_->scene;
  if (sel < 0 || sel >= static_cast<int>(s.sequences.size())) {
    ImGui::TextDisabled("Choose or make a scene on the left: its timeline shows here.");
    ImGui::End();
    stopScenePreview();
    return;
  }
  MissionSequence& q = s.sequences[static_cast<size_t>(sel)];
  ui::TimelineView& view = mk_->sceneView;
  const int length = seq::sequenceLength(q);
  // The transport: play, back to the start, a step either way, the time.
  if (ImGui::Button(mk_->scenePlay ? ICON_PAUSE : ICON_PLAY, ImVec2(ui::px(34), 0))) {
    mk_->scenePlay = !mk_->scenePlay;
    if (mk_->scenePlay && view.cursor >= length) view.cursor = 0;
    mk_->scenePreview = true;
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play the scene on the map from the playhead (only the look: units don't move until you test it)");
  ImGui::SameLine(0, 3);
  if (ImGui::Button(ICON_ARROW_LEFT, ImVec2(ui::px(30), 0))) {
    view.cursor = 0;
    mk_->scenePlayAt = 0;
  }
  ImGui::SameLine(0, 3);
  if (ImGui::Button(ICON_CHEVRON_LEFT, ImVec2(ui::px(26), 0))) view.cursor = std::max(0, view.cursor - 5);
  ImGui::SameLine(0, 3);
  if (ImGui::Button(ICON_CHEVRON_RIGHT, ImVec2(ui::px(26), 0))) view.cursor += 5;
  ImGui::SameLine();
  ImGui::AlignTextToFramePadding();
  ImGui::Text("%s / %s", clockLabel(static_cast<float>(view.cursor)).c_str(), clockLabel(static_cast<float>(length)).c_str());
  ImGui::SameLine();
  ImGui::Checkbox("Show on the map", &mk_->scenePreview);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("While on, the map shows the scene at the playhead: the camera where the scene puts it, fades, titles, captions, overlays.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_CAMERA " Shot here")) {
    // The view as it is now becomes a camera cut at the playhead: a small area where the camera looks, the turn and height.
    const Vec2f f = scene_.cameraFocus();
    const int tx = static_cast<int>(f.x / LEPTONS_PER_TILE), ty = static_cast<int>(f.y / LEPTONS_PER_TILE);
    std::set<std::string> taken;
    for (const ScriptArea& a : s.areas) taken.insert(a.name);
    std::string name = "Shot 1";
    for (int n = 2; taken.count(name); ++n) name = "Shot " + std::to_string(n);
    ScriptArea a;
    a.name = name;
    a.x0 = tx - 1;
    a.y0 = ty - 1;
    a.x1 = tx + 1;
    a.y1 = ty + 1;
    s.areas.push_back(a);
    MissionSequence::Event cut = seq::makeEvent(*seq::findKind("camera", "cut"), view.cursor);
    seq::setParam(cut, "to", name);
    const Camera& cam = scene_.camera();
    if (cam.is3D()) {
      const float base = mk_->sceneBaseZoom > 0 ? mk_->sceneBaseZoom : cam.zoom();
      char buf[32];
      std::snprintf(buf, sizeof buf, "%.2f", cam.zoom() / base);
      seq::setParam(cut, "zoom", buf);
      std::snprintf(buf, sizeof buf, "%.0f", cam.pitch() * 180.0f / 3.14159265f);
      seq::setParam(cut, "pitch", buf);
      std::snprintf(buf, sizeof buf, "%.0f", (cam.yaw() - mk_->sceneBaseYaw) * 180.0f / 3.14159265f);
      seq::setParam(cut, "turn", buf);
    }
    q.events.push_back(std::move(cut));
    mk_->sceneEvent = static_cast<int>(q.events.size()) - 1;
    changed = true;
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Turn \"Show on the map\" off, frame the shot with the camera, then press this: a camera cut at the playhead to just this view.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_STEP_FORWARD " Test from here")) {
    stopScenePreview();
    const int from = view.cursor;
    startMakerTest(0);
    scene_.sim().testSequence(sel, from);
    ImGui::End();
    return;
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play the mission with this scene starting at the playhead: units act, shells fall, for real. F2 comes back.");
  // The tracks and their events.
  std::vector<ui::TimelineTrack> tracks;
  std::vector<ui::TimelineItem> items;
  ui::sequenceTimeline(q, tracks, items);
  for (size_t t = 0; t < tracks.size() && t < 6; ++t) tracks[t].name = std::string(kTrackIcons[t]) + " " + kTrackNames[t];
  view.unitsPerSecond = 10;
  view.length = std::max(300, length + 50);
  view.selected = mk_->sceneEvent;
  view.nameWidth = 110.0f;
  const ui::TimelineResult r = ui::timeline("##scene", tracks, items, view, ImGui::GetContentRegionAvail().y);
  if (r.selectionChanged) mk_->sceneEvent = view.selected;
  if (r.changed) {
    // Times and lengths change; an event stays on its own track (each track has its own kinds).
    for (const ui::TimelineItem& it : items) {
      if (it.id < 0 || it.id >= static_cast<int>(q.events.size())) continue;
      MissionSequence::Event& e = q.events[static_cast<size_t>(it.id)];
      e.at = std::max(0, it.start);
      if (it.length > 0 && seq::eventLength(e) != it.length && !seq::param(e, "seconds").empty()) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "%g", it.length / 10.0f);
        seq::setParam(e, "seconds", buf);
      } else if (it.length > 0 && seq::eventLength(e) != it.length) {
        if (const seq::Kind* k = seq::findKind(e.track, e.kind); k && seq::findParam(*k, "seconds")) {
          char buf[16];
          std::snprintf(buf, sizeof buf, "%g", it.length / 10.0f);
          seq::setParam(e, "seconds", buf);
        }
      }
    }
    changed = true;
  }
  if (r.addTrack >= 0 && r.addTrack < static_cast<int>(script::sequenceTracks().size())) {
    const std::string track = script::sequenceTracks()[static_cast<size_t>(r.addTrack)].id;
    for (const seq::Kind& k : seq::kinds())
      if (track == k.track) {
        MissionSequence::Event e = seq::makeEvent(k, r.addAt);
        // The first area of the mission where a place is wanted, so the new event does something at once.
        if (!s.areas.empty())
          for (auto& [key, value] : e.params)
            if (value.empty())
              if (const seq::Param* p = seq::findParam(k, key); p && p->kind == seq::ParamKind::Area && !p->optional) value = s.areas[0].name;
        q.events.push_back(std::move(e));
        mk_->sceneEvent = static_cast<int>(q.events.size()) - 1;
        changed = true;
        break;
      }
  }
  if (r.removeSelected && mk_->sceneEvent >= 0 && mk_->sceneEvent < static_cast<int>(q.events.size())) {
    q.events.erase(q.events.begin() + mk_->sceneEvent);
    mk_->sceneEvent = -1;
    changed = true;
  }
  if (r.cursorMoved) {
    mk_->scenePreview = true;
    mk_->scenePlayAt = static_cast<float>(view.cursor);
  }
  ImGui::End();
  // Playing: the playhead runs in real time.
  if (mk_->scenePlay) {
    mk_->scenePlayAt = std::max(mk_->scenePlayAt, static_cast<float>(view.cursor) - 0.999f);
    mk_->scenePlayAt += io.DeltaTime * 10.0f;
    if (mk_->scenePlayAt >= static_cast<float>(std::max(1, length))) {
      mk_->scenePlayAt = static_cast<float>(length);
      mk_->scenePlay = false;
    }
    view.cursor = static_cast<int>(mk_->scenePlayAt);
  } else {
    mk_->scenePlayAt = static_cast<float>(view.cursor);
  }
  if (mk_->scenePreview) {
    if (mk_->sceneBaseZoom <= 0) {
      mk_->sceneBaseZoom = scene_.camera().zoom();
      mk_->sceneBaseYaw = scene_.camera().yaw();
    }
    scene_.previewScene(sel, mk_->scenePlayAt);
  } else {
    scene_.previewScene(-1, 0);
    mk_->sceneBaseZoom = 0;
  }
}

}  // namespace legion
