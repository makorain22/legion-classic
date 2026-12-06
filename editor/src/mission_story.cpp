// Pioneer Editor - the Mission Maker's story (9.21): triggers written as
// sentences, goals, and the phases as columns on a board.
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/ui/icons.hpp"
#include "pioneer/ui/script_fields.hpp"

using namespace pioneer;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
const ImVec4 kWhen(0.55f, 0.75f, 0.95f, 1);
const ImVec4 kThen(0.95f, 0.75f, 0.4f, 1);

// The lines offered in Simple: what most missions are made of.
const char* const kSimpleConditions[] = {
    "always", "timer", "units_in_area", "no_units_in_area", "area_controlled", "unit_count_at_most", "named_dead", "named_in_area",
    "named_alive", "countdown_done", "trigger_fired", "phase_elapsed", "goal_done", "goal_failed", "player_defeated",
    "losses_at_least", "difficulty_at_least", "structures_at_most"};
const char* const kSimpleActions[] = {
    "message", "transmission", "goto_phase", "send_wave", "spawn_units", "spawn_named", "victory", "defeat", "add_objective",
    "complete_objective", "fail_objective", "countdown", "stop_countdown", "attack_move", "move_units", "follow_path",
    "ai_attack", "ai_defend", "ai_behaviour", "reveal_area", "camera_pan", "mark_area", "clear_marker", "play_music",
    "set_play_area", "barrage", "give_supplies", "set_invulnerable", "flyover", "support_call", "enable_trigger", "kill_units"};
bool simpleLine(bool action, const char* id) {
  if (action) {
    for (const char* a : kSimpleActions)
      if (!std::strcmp(a, id)) return true;
  } else {
    for (const char* c : kSimpleConditions)
      if (!std::strcmp(c, id)) return true;
  }
  return false;
}
std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}
// A framed card; returns true when clicked.
bool card(const char* id, const std::string& text, bool selected, ImU32 accent, const char* tag = nullptr) {
  ImGui::PushID(id);
  const float w = ImGui::GetContentRegionAvail().x;
  const float pad = ui::px(6);
  const float wrap = w - pad * 2 - ui::px(4);
  const ImVec2 ts = ImGui::CalcTextSize(text.c_str(), nullptr, false, wrap);
  const float tagH = tag ? ImGui::GetTextLineHeight() : 0;
  const ImVec2 size(w, ts.y + tagH + pad * 2);
  const ImVec2 p0 = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton("##card", size);
  const bool hover = ImGui::IsItemHovered();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), selected ? IM_COL32(70, 60, 34, 235) : hover ? IM_COL32(52, 50, 40, 235) : IM_COL32(36, 35, 30, 235), 4);
  dl->AddRectFilled(p0, ImVec2(p0.x + ui::px(3), p0.y + size.y), accent, 2);
  if (selected) dl->AddRect(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(214, 176, 92, 220), 4);
  float y = p0.y + pad;
  if (tag) {
    dl->AddText(ImVec2(p0.x + pad + ui::px(4), y), IM_COL32(150, 146, 130, 255), tag);
    y += tagH;
  }
  dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p0.x + pad + ui::px(4), y), IM_COL32(232, 226, 210, 255), text.c_str(), nullptr, wrap);
  ImGui::PopID();
  ImGui::Dummy(ImVec2(0, ui::px(2)));
  return clicked;
}
}  // namespace

// --- Adding lines ----------------------------------------------------------------
bool Editor::lineMenu(bool action, int& picked) {
  static std::string filter;
  bool done = false;
  if (ImGui::IsWindowAppearing()) {
    filter.clear();
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::SetNextItemWidth(ui::px(300));
  ImGui::InputTextWithHint("##find", ICON_SEARCH " type to find...", &filter);
  if (mk_->simple) ImGui::TextDisabled("Simple: the everyday lines. Switch to Advanced for all %d.",
                                       action ? static_cast<int>(ActionType::Count) : static_cast<int>(CondType::Count));
  ImGui::BeginChild("##lines", ImVec2(ui::px(340), ui::px(380)));
  const std::string f = lower(filter);
  const std::vector<script::Entry>& list = action ? script::actions() : script::conditions();
  // Grouped as the registry groups them, in the editor's menu order.
  const std::vector<int> order = action ? actionOrder() : condOrder();
  const char* heading = nullptr;
  for (int i : order) {
    if (i < 0) {
      heading = action ? actionGroup(-i - 1) : condGroup(-i - 1);
      continue;
    }
    const script::Entry& e = list[static_cast<size_t>(i)];
    if (mk_->simple && f.empty() && !simpleLine(action, e.id)) continue;
    if (!f.empty() && lower(std::string(e.name) + " " + e.summary + " " + script::sentence(e)).find(f) == std::string::npos) continue;
    if (heading) {
      ImGui::SeparatorText(heading);
      heading = nullptr;
    }
    if (helpSelectable(e)) {
      picked = i;
      done = true;
    }
  }
  ImGui::EndChild();
  return done;
}

// One trigger as sentences: When ... and ..., then ... and ...
bool Editor::drawTriggerSentences(Trigger& t, bool& changed) {
  const ui::ScriptFieldContext ctx = fieldContext();
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, ui::px(5)));
  for (int i = 0; i < static_cast<int>(t.conditions.size()); ++i) {
    Condition& c = t.conditions[static_cast<size_t>(i)];
    ImGui::PushID(i);
    const float right = ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + right - ui::px(66));
    ImGui::BeginChild("##c", ImVec2(right - ui::px(62), 0), ImGuiChildFlags_AutoResizeY);
    changed |= ui::sentenceLine(script::entry(c.type), c, ctx, i == 0 ? "When" : t.any ? "or" : "and");
    ImGui::EndChild();
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    ImGui::SameLine(right - ui::px(56));
    if (!mk_->simple) {
      ImGui::PushStyleColor(ImGuiCol_Text, c.negate ? ImVec4(1, 0.5f, 0.4f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      if (ImGui::SmallButton("not")) {
        c.negate = !c.negate;
        changed = true;
      }
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Turn it round: true when this is NOT so.");
      ImGui::SameLine(0, 2);
    } else {
      ImGui::Dummy(ImVec2(ui::px(26), 0));
      ImGui::SameLine(0, 2);
    }
    if (ImGui::SmallButton(ICON_X)) {
      t.conditions.erase(t.conditions.begin() + i);
      changed = true;
      ImGui::PopID();
      break;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove this line");
    ImGui::PopID();
  }
  if (ImGui::SmallButton(ICON_PLUS " when...")) ImGui::OpenPopup("##addc");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Add something that must be so before it happens.");
  if (ImGui::BeginPopup("##addc")) {
    int type = -1;
    if (lineMenu(false, type)) {
      Condition c = script::makeCondition(static_cast<CondType>(type));
      if (c.area < 0 && !scene_.scenario().areas.empty() && script::entry(c.type).field(script::Slot::Area)) c.area = 0;
      t.conditions.push_back(c);
      changed = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  if (t.conditions.size() > 1) {
    ImGui::SameLine();
    int any = t.any ? 1 : 0;
    ImGui::SetNextItemWidth(ui::px(150));
    if (ImGui::Combo("##any", &any, "all of these\0any one of these\0")) {
      t.any = any == 1;
      changed = true;
    }
  }
  ImGui::Dummy(ImVec2(0, ui::px(4)));
  for (int i = 0; i < static_cast<int>(t.actions.size()); ++i) {
    Action& a = t.actions[static_cast<size_t>(i)];
    ImGui::PushID(1000 + i);
    const float right = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("##a", ImVec2(right - ui::px(62), 0), ImGuiChildFlags_AutoResizeY);
    changed |= ui::sentenceLine(script::entry(a.type), a, ctx, i == 0 ? "then" : "and");
    ImGui::EndChild();
    ImGui::SameLine(right - ui::px(56));
    if (!mk_->simple) {
      ImGui::BeginDisabled(i == 0);
      if (ImGui::SmallButton(ICON_ARROW_UP)) {
        std::swap(t.actions[static_cast<size_t>(i)], t.actions[static_cast<size_t>(i - 1)]);
        changed = true;
      }
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Earlier: actions run in order.");
      ImGui::SameLine(0, 2);
    } else {
      ImGui::Dummy(ImVec2(ui::px(26), 0));
      ImGui::SameLine(0, 2);
    }
    if (ImGui::SmallButton(ICON_X)) {
      t.actions.erase(t.actions.begin() + i);
      changed = true;
      ImGui::PopID();
      break;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove this line");
    ImGui::PopID();
  }
  if (ImGui::SmallButton(ICON_PLUS " then...")) ImGui::OpenPopup("##adda");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Add something that happens.");
  if (ImGui::BeginPopup("##adda")) {
    int type = -1;
    if (lineMenu(true, type)) {
      Action a = script::makeAction(static_cast<ActionType>(type));
      const script::Entry& e = script::entry(a.type);
      if (a.area < 0 && !scene_.scenario().areas.empty() && e.field(script::Slot::Area) &&
          e.field(script::Slot::Area)->kind == script::Kind::Area)
        a.area = 0;
      if (a.type == ActionType::Transmission && a.text.empty()) a.text = "Command: ";
      t.actions.push_back(a);
      changed = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
  return changed;
}

// --- The Story page ---------------------------------------------------------------
void Editor::drawMakerStoryPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const script::SentenceContext sc = sentenceContext();
  // Which phase's triggers, and a search.
  auto phaseName = [&](int p) -> std::string {
    if (p == -2) return "Every phase";
    if (p == -1) return "The whole mission";
    if (p >= 0 && p < static_cast<int>(s.phases.size())) return std::to_string(p + 1) + ". " + s.phases[static_cast<size_t>(p)].name;
    return "?";
  };
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
  if (ImGui::BeginCombo("##phase", phaseName(mk_->storyPhase).c_str())) {
    for (int p = -2; p < static_cast<int>(s.phases.size()); ++p)
      if (ImGui::Selectable(phaseName(p).c_str(), mk_->storyPhase == p)) mk_->storyPhase = p;
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##search", ICON_SEARCH " search", &mk_->storySearch);

  if (ImGui::Button(ICON_PLUS " New trigger")) {
    Trigger t;
    t.name = "Trigger " + std::to_string(s.triggers.size() + 1);
    t.phase = mk_->storyPhase >= 0 ? mk_->storyPhase : -1;
    s.triggers.push_back(std::move(t));
    mk_->trigger = static_cast<int>(s.triggers.size()) - 1;
    changed = true;
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("A trigger: when something happens, then something else does.");
  ImGui::SameLine();
  if (ImGui::Button(ICON_LIST " Ready-made...")) ImGui::OpenPopup("##templates");
  if (ImGui::BeginPopup("##templates")) {
    const char* names[11] = {"Briefing and main objective", "Capture an area (the selected area)", "Victory when the enemy is beaten",
                             "Reinforcements after 2 minutes", "Enemy counter-attack after 5 minutes", "Defeat when our force is gone",
                             "Set piece: unkillable until released", "Hold for ten minutes (a clock)", "Cinematic opening (letterbox, radio)",
                             "The enemy computer attacks the area", "The operation widens (play area)"};
    for (int i = 0; i < 11; ++i)
      if (ImGui::MenuItem(names[i])) {
        addTemplate(i);
        mk_->trigger = static_cast<int>(s.triggers.size()) - 1;
        if (mk_->storyPhase >= 0) s.triggers.back().phase = mk_->storyPhase;
        changed = true;
      }
    ImGui::EndPopup();
  }

  // The triggers, each as its sentence.
  const float listH = std::max(ui::px(140), ImGui::GetContentRegionAvail().y * 0.36f);
  ImGui::BeginChild("##triggers", ImVec2(0, listH), ImGuiChildFlags_Borders);
  int shown = 0;
  const std::string f = lower(mk_->storySearch);
  for (int i = 0; i < static_cast<int>(s.triggers.size()); ++i) {
    Trigger& t = s.triggers[static_cast<size_t>(i)];
    if (mk_->storyPhase != -2 && t.phase != mk_->storyPhase) continue;
    const std::string text = script::triggerSentence(t, sc);
    if (!f.empty() && lower(t.name + " " + text).find(f) == std::string::npos) continue;
    ++shown;
    std::string tag = std::to_string(i + 1) + ". " + t.name;
    if (t.phase >= 0) tag += "   (phase " + std::to_string(t.phase + 1) + ")";
    if (t.repeat) tag += "   every time";
    if (!t.enabled) tag += "   switched off";
    const int problems = issueCount(script::Issue::InTrigger, i);
    if (problems) tag = std::string(ICON_TRIANGLE_ALERT " ") + tag;
    const ImU32 accent = problems ? IM_COL32(240, 110, 80, 255) : !t.enabled ? IM_COL32(110, 110, 110, 255)
                         : t.phase >= 0 ? IM_COL32(120, 170, 230, 255) : IM_COL32(214, 176, 92, 255);
    if (card(("t" + std::to_string(i)).c_str(), text, mk_->trigger == i, accent, tag.c_str())) mk_->trigger = i;
    if (ImGui::BeginDragDropSource()) {
      const int payload[2] = {0, i};
      ImGui::SetDragDropPayload("MM_CARD", payload, sizeof payload);
      ImGui::Text("Move '%s' to a phase", t.name.c_str());
      ImGui::EndDragDropSource();
    }
  }
  if (shown == 0)
    ImGui::TextDisabled(s.triggers.empty() ? "No triggers yet. Start with 'New trigger' or a ready-made one." : "No triggers match.");
  ImGui::EndChild();

  // The trigger chosen, to edit.
  if (mk_->trigger < 0 || mk_->trigger >= static_cast<int>(s.triggers.size())) {
    ImGui::TextDisabled("Choose a trigger above to change it.");
  } else {
    Trigger& t = s.triggers[static_cast<size_t>(mk_->trigger)];
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    changed |= ImGui::InputText("##tname", &t.name);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##tphase", t.phase < 0 ? "the whole mission" : phaseName(t.phase).c_str())) {
      for (int p = -1; p < static_cast<int>(s.phases.size()); ++p)
        if (ImGui::Selectable(p < 0 ? "the whole mission" : phaseName(p).c_str(), t.phase == p)) {
          t.phase = p;
          changed = true;
        }
      ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("When it is watched: all through the mission, or only while one phase is on.");
    int happens = t.repeat ? 1 : 0;
    ImGui::SetNextItemWidth(ui::px(150));
    if (ImGui::Combo("##rep", &happens, "happens once\0happens every time\0")) {
      t.repeat = happens == 1;
      changed = true;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every time: each time the 'when' holds again (at most once a second).");
    ImGui::SameLine();
    changed |= ImGui::Checkbox("switched on", &t.enabled);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("A switched-off trigger waits until another one switches it on.");
    ImGui::SameLine();
    if (ImGui::SmallButton(ICON_COPY)) {
      s.triggers.push_back(t);
      s.triggers.back().name += " (copy)";
      mk_->trigger = static_cast<int>(s.triggers.size()) - 1;
      changed = true;
    } else {
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Make a copy");
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_TRASH_2)) {
        const int gone = mk_->trigger;
        s.triggers.erase(s.triggers.begin() + gone);
        for (Trigger& o : s.triggers) {
          for (Condition& c : o.conditions) c.trigger = c.trigger == gone ? -1 : c.trigger > gone ? c.trigger - 1 : c.trigger;
          for (Action& a : o.actions) a.trigger = a.trigger == gone ? -1 : a.trigger > gone ? a.trigger - 1 : a.trigger;
        }
        mk_->trigger = -1;
        changed = true;
      } else {
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Delete this trigger (Ctrl+Z brings it back)");
        ImGui::Separator();
        ImGui::BeginChild("##sent", ImVec2(0, mk_->simple ? 0 : -ImGui::GetTextLineHeightWithSpacing() * 1.6f));
        changed |= drawIssuesHere(script::Issue::InTrigger, mk_->trigger);
        if (mk_->trigger < 0 || mk_->trigger >= static_cast<int>(s.triggers.size())) {  // a fix moved it
          ImGui::EndChild();
          return;
        }
        drawTriggerSentences(s.triggers[static_cast<size_t>(mk_->trigger)], changed);
        ImGui::EndChild();
      }
    }
  }
  if (!mk_->simple) {
    if (ImGui::Button(ICON_CODE " Lua script...", ImVec2(-1, 0))) ImGui::OpenPopup("Lua script");
    ImGui::SetNextWindowSize(ImVec2(ui::px(620), ui::px(460)), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Lua script", nullptr)) {
      ImGui::TextWrapped("For what triggers can't say: functions that triggers call ('call the Lua function') or ask "
                         "('the Lua function says yes'), and handlers such as on_unit_died. See the Lua chapter of the reference.");
      ui::Mono mono;
      changed |= ImGui::InputTextMultiline("##lua", &s.lua, ImVec2(-1, -ImGui::GetFrameHeightWithSpacing() * 1.4f), ImGuiInputTextFlags_AllowTabInput);
      if (ImGui::Button("Close", ImVec2(ui::px(120), 0))) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
  }
}

// --- The Goals page -----------------------------------------------------------------
void Editor::drawMakerGoalsPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const ui::ScriptFieldContext ctx = fieldContext();
  const auto& kinds = script::goalTypes();
  if (ImGui::Button(ICON_PLUS " New goal")) ImGui::OpenPopup("##newgoal");
  if (ImGui::BeginPopup("##newgoal")) {
    for (const script::GoalType& k : kinds) {
      if (ImGui::Selectable(k.name)) {
        MissionGoal g;
        g.type = k.id;
        g.text = k.name;
        g.phase = mk_->storyPhase >= 0 ? mk_->storyPhase : (s.phases.empty() ? -1 : 0);
        if (k.usesArea && !s.areas.empty()) g.area = 0;
        if (k.usesValue) g.value = g.type == "survive" || g.type == "hold" ? 120 : 1;
        s.goals.push_back(std::move(g));
        mk_->goal = static_cast<int>(s.goals.size()) - 1;
        changed = true;
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", k.summary);
    }
    ImGui::EndPopup();
  }
  ImGui::SameLine();
  ImGui::TextDisabled("The simulation keeps score of goals itself.");
  const float listH = std::max(ui::px(120), ImGui::GetContentRegionAvail().y * 0.34f);
  ImGui::BeginChild("##goals", ImVec2(0, listH), ImGuiChildFlags_Borders);
  for (int i = 0; i < static_cast<int>(s.goals.size()); ++i) {
    const MissionGoal& g = s.goals[static_cast<size_t>(i)];
    std::string tag = std::to_string(i + 1) + ". " + g.type + (g.optional ? ", optional" : "") +
                      (g.phase >= 0 && g.phase < static_cast<int>(s.phases.size()) ? "   (phase " + std::to_string(g.phase + 1) + ")" : "   (whole mission)");
    const bool problems = issueCount(script::Issue::InGoal, i) > 0;
    if (problems) tag = std::string(ICON_TRIANGLE_ALERT " ") + tag;
    if (card(("g" + std::to_string(i)).c_str(), g.text, mk_->goal == i, problems ? IM_COL32(240, 110, 80, 255) : IM_COL32(120, 200, 110, 255), tag.c_str()))
      mk_->goal = i;
    if (ImGui::BeginDragDropSource()) {
      const int payload[2] = {1, i};
      ImGui::SetDragDropPayload("MM_CARD", payload, sizeof payload);
      ImGui::Text("Move '%s' to a phase", g.text.c_str());
      ImGui::EndDragDropSource();
    }
  }
  if (s.goals.empty()) ImGui::TextDisabled("No goals yet. A goal shows as an objective and is ticked off by itself.");
  ImGui::EndChild();
  if (mk_->goal < 0 || mk_->goal >= static_cast<int>(s.goals.size())) return;
  changed |= drawIssuesHere(script::Issue::InGoal, mk_->goal);
  MissionGoal& g = s.goals[static_cast<size_t>(mk_->goal)];
  const script::GoalType* k = nullptr;
  for (const script::GoalType& x : kinds)
    if (g.type == x.id) k = &x;
  const float labelW = ui::px(92);
  auto label = [&](const char* t) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(t);
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
  };
  label("Kind");
  if (ImGui::BeginCombo("##kind", k ? k->name : g.type.c_str())) {
    for (const script::GoalType& x : kinds) {
      if (ImGui::Selectable(x.name, k == &x)) {
        g.type = x.id;
        changed = true;
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", x.summary);
    }
    ImGui::EndCombo();
  }
  if (k) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", k->summary);
    ImGui::PopStyleColor();
  }
  label("Words");
  changed |= ImGui::InputText("##text", &g.text);
  label("Begins");
  if (ImGui::BeginCombo("##gphase", g.phase < 0 || g.phase >= static_cast<int>(s.phases.size()) ? "with the mission"
                                                                                               : (std::to_string(g.phase + 1) + ". " + s.phases[static_cast<size_t>(g.phase)].name).c_str())) {
    if (ImGui::Selectable("with the mission", g.phase < 0)) {
      g.phase = -1;
      changed = true;
    }
    for (int p = 0; p < static_cast<int>(s.phases.size()); ++p)
      if (ImGui::Selectable((std::to_string(p + 1) + ". " + s.phases[static_cast<size_t>(p)].name).c_str(), g.phase == p)) {
        g.phase = p;
        changed = true;
      }
    ImGui::EndCombo();
  }
  label("For");
  {
    script::Field f{script::Slot::Player, script::Kind::Player, "player", "Side", "", 0, 0, 7, "", false};
    Condition tmp;
    tmp.player = g.player;
    if (ui::editField(f, tmp, ctx)) {
      g.player = tmp.player;
      changed = true;
    }
  }
  if (!k || k->usesArea) {
    label("Area");
    script::Field f{script::Slot::Area, script::Kind::AreaOrMap, "area", "Area", "", -1, -1, INT32_MAX, "", true};
    Condition tmp;
    tmp.area = g.area;
    if (ui::editField(f, tmp, ctx)) {
      g.area = tmp.area;
      changed = true;
    }
  }
  if (!k || k->usesValue) {
    label(k && *k->valueLabel ? k->valueLabel : "Value");
    changed |= ImGui::InputInt("##value", &g.value, 1, 30);
  }
  if (!k || k->usesUnit) {
    label("Units named");
    changed |= ImGui::InputTextWithHint("##unit", "the name the units carry", &g.unit);
  }
  changed |= ImGui::Checkbox("Optional (the mission can be won without it)", &g.optional);
  // What happens when it is done, or fails.
  for (int which = 0; which < 2; ++which) {
    std::vector<Action>& acts = which == 0 ? g.onDone : g.onFail;
    ImGui::SeparatorText(which == 0 ? "When it is done" : "When it fails");
    ImGui::PushID(which);
    for (int i = 0; i < static_cast<int>(acts.size()); ++i) {
      ImGui::PushID(i);
      const float right = ImGui::GetContentRegionAvail().x;
      ImGui::BeginChild("##a", ImVec2(right - ui::px(30), 0), ImGuiChildFlags_AutoResizeY);
      changed |= ui::sentenceLine(script::entry(acts[static_cast<size_t>(i)].type), acts[static_cast<size_t>(i)], ctx, i == 0 ? "then" : "and");
      ImGui::EndChild();
      ImGui::SameLine(right - ui::px(24));
      if (ImGui::SmallButton(ICON_X)) {
        acts.erase(acts.begin() + i);
        changed = true;
        ImGui::PopID();
        break;
      }
      ImGui::PopID();
    }
    if (ImGui::SmallButton(ICON_PLUS " then...")) ImGui::OpenPopup("##add");
    if (ImGui::BeginPopup("##add")) {
      int type = -1;
      if (lineMenu(true, type)) {
        acts.push_back(script::makeAction(static_cast<ActionType>(type)));
        changed = true;
        ImGui::CloseCurrentPopup();
      }
      ImGui::EndPopup();
    }
    ImGui::PopID();
  }
  ImGui::Dummy(ImVec2(0, ui::px(6)));
  if (ImGui::Button(ICON_TRASH_2 " Delete this goal")) {
    const int gone = mk_->goal;
    s.goals.erase(s.goals.begin() + gone);
    auto fix = [&](int32_t& v) { v = v == gone ? -1 : v > gone ? v - 1 : v; };
    for (Trigger& t : s.triggers) {
      for (Condition& c : t.conditions)
        if (c.type == CondType::GoalDone || c.type == CondType::GoalFailed) fix(c.value);
    }
    for (MissionPhase& p : s.phases)
      for (Condition& c : p.enter)
        if (c.type == CondType::GoalDone || c.type == CondType::GoalFailed) fix(c.value);
    mk_->goal = -1;
    changed = true;
  }
}

// --- Phases ---------------------------------------------------------------------------
// Phase numbers are kept in triggers, goals, conditions and actions: moving or
// deleting a phase renumbers them all (-1 where a phase is gone).
void Editor::remapPhases(const std::vector<int>& to) {
  ScenarioScript& s = scene_.scenario();
  auto map = [&](int32_t p) { return p >= 0 && p < static_cast<int32_t>(to.size()) ? to[static_cast<size_t>(p)] : p; };
  auto conds = [&](std::vector<Condition>& cs) {
    for (Condition& c : cs)
      if (c.type == CondType::PhaseIs) c.value = std::max(0, map(c.value));
  };
  auto acts = [&](std::vector<Action>& as) {
    for (Action& a : as)
      if (a.type == ActionType::GotoPhase) a.value = std::max(0, map(a.value));
  };
  for (Trigger& t : s.triggers) {
    t.phase = map(t.phase);
    conds(t.conditions);
    acts(t.actions);
  }
  for (MissionGoal& g : s.goals) {
    g.phase = map(g.phase);
    acts(g.onDone);
    acts(g.onFail);
  }
  std::vector<MissionPhase> out(s.phases.size());
  std::vector<bool> used(s.phases.size(), false);
  for (size_t i = 0; i < s.phases.size(); ++i) {
    const int n = to[i];
    if (n >= 0 && n < static_cast<int>(out.size())) {
      out[static_cast<size_t>(n)] = s.phases[i];
      used[static_cast<size_t>(n)] = true;
    }
  }
  std::vector<MissionPhase> kept;
  for (size_t i = 0; i < out.size(); ++i)
    if (used[i]) kept.push_back(out[i]);
  for (MissionPhase& p : kept) {
    if (p.from >= 0) p.from = map(p.from) < 0 ? -1 : map(p.from);
    conds(p.enter);
    acts(p.onEnter);
  }
  s.phases = std::move(kept);
}

void Editor::drawPhaseBoard(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const ImGuiIO& io = ImGui::GetIO();
  const float x0 = leftWidth() + 2, h = ui::px(mk_->boardHeight);
  ImGui::SetNextWindowPos(ImVec2(x0, io.DisplaySize.y - h - 6));
  ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x - x0 - 6, h));
  ImGui::SetNextWindowBgAlpha(0.9f);
  ImGui::Begin("##board", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_HorizontalScrollbar);
  if (mk_->tour >= 0)
    mk_->marks["board"] = {ImGui::GetWindowPos().x, ImGui::GetWindowPos().y, ImGui::GetWindowPos().x + ImGui::GetWindowSize().x,
                           ImGui::GetWindowPos().y + ImGui::GetWindowSize().y};
  const script::SentenceContext sc = sentenceContext();
  const float colW = ui::px(232);
  const int current = makerTesting_ ? scene_.sim().missionPhase() : -9;
  // Column -1: whatever belongs to no phase; then one column per phase; then "+".
  int moveFrom = -1, moveTo = -1, removePhase = -1;
  for (int col = -1; col <= static_cast<int>(s.phases.size()); ++col) {
    if (col > -1) ImGui::SameLine(0, ui::px(6));
    ImGui::PushID(col + 10);
    if (col == static_cast<int>(s.phases.size())) {
      if (ImGui::Button(ICON_PLUS " Phase", ImVec2(ui::px(90), ImGui::GetContentRegionAvail().y))) {
        MissionPhase p;
        p.name = "Phase " + std::to_string(s.phases.size() + 1);
        // A new phase begins, by default, when the goals of the one before it are met.
        if (!s.phases.empty()) {
          const int prev = static_cast<int>(s.phases.size()) - 1;
          for (int g = 0; g < static_cast<int>(s.goals.size()); ++g)
            if (s.goals[static_cast<size_t>(g)].phase == prev && !s.goals[static_cast<size_t>(g)].optional) {
              Condition c = script::makeCondition(CondType::GoalDone);
              c.value = g;
              p.enter.push_back(c);
            }
        }
        s.phases.push_back(std::move(p));
        mk_->phase = static_cast<int>(s.phases.size()) - 1;
        mk_->editPhase = true;
        changed = true;
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Add a phase: a stage of the mission with its own goals and triggers.");
      ImGui::PopID();
      break;
    }
    ImGui::BeginChild("##col", ImVec2(colW, 0), ImGuiChildFlags_Borders);
    // The header: the phase, and how it begins.
    if (col < 0) {
      ui::Bold b;
      ImGui::TextColored(kGoldText, ICON_LAYERS " Whole mission");
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("Watched all the time.");
      ImGui::PopStyleColor();
    } else {
      MissionPhase& ph = s.phases[static_cast<size_t>(col)];
      const bool on = current == col;
      ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.3f, 0.5f, 0.28f, 1) : ImVec4(0.36f, 0.30f, 0.16f, 1));
      const int problems = issueCount(script::Issue::InPhase, col);
      const std::string head = (problems ? std::string(ICON_TRIANGLE_ALERT " ") : std::string()) + std::to_string(col + 1) + ". " + ph.name;
      if (ImGui::Button(head.c_str(), ImVec2(-1, 0))) {
        mk_->phase = col;
        mk_->editPhase = true;
      }
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click to change the phase: its name, when it begins, what happens as it does.");
      if (ImGui::BeginPopupContextItem("##phmenu")) {
        if (ImGui::MenuItem(ICON_ARROW_LEFT " Earlier", nullptr, false, col > 0)) {
          moveFrom = col;
          moveTo = col - 1;
        }
        if (ImGui::MenuItem(ICON_ARROW_RIGHT " Later", nullptr, false, col + 1 < static_cast<int>(s.phases.size()))) {
          moveFrom = col;
          moveTo = col + 1;
        }
        if (ImGui::MenuItem(ICON_TRASH_2 " Delete the phase")) removePhase = col;
        ImGui::EndPopup();
      }
      std::string begins;
      if (col == 0 && ph.enter.empty()) begins = "Begins with the mission.";
      else if (ph.enter.empty()) begins = "Begins only when a trigger says 'phase " + std::to_string(col + 1) + " begins'.";
      else {
        begins = "Begins when ";
        for (size_t i = 0; i < ph.enter.size(); ++i) {
          if (i) begins += ph.any ? " or " : " and ";
          begins += script::sentenceText(ph.enter[i], sc);
        }
        begins += ".";
      }
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", begins.c_str());
      ImGui::PopStyleColor();
    }
    // Its goals and triggers as cards; drop cards here to move them.
    for (int g = 0; g < static_cast<int>(s.goals.size()); ++g) {
      const MissionGoal& goal = s.goals[static_cast<size_t>(g)];
      const int gp = goal.phase >= 0 && goal.phase < static_cast<int>(s.phases.size()) ? goal.phase : -1;
      if (gp != col) continue;
      if (card(("bg" + std::to_string(g)).c_str(), std::string(ICON_TARGET " ") + goal.text, mk_->page == kPageGoals && mk_->goal == g,
               IM_COL32(120, 200, 110, 255))) {
        mk_->page = kPageGoals;
        mk_->goal = g;
      }
      if (ImGui::BeginDragDropSource()) {
        const int payload[2] = {1, g};
        ImGui::SetDragDropPayload("MM_CARD", payload, sizeof payload);
        ImGui::Text(ICON_TARGET " %s", goal.text.c_str());
        ImGui::EndDragDropSource();
      }
    }
    for (int t = 0; t < static_cast<int>(s.triggers.size()); ++t) {
      const Trigger& tr = s.triggers[static_cast<size_t>(t)];
      const int tp = tr.phase >= 0 && tr.phase < static_cast<int>(s.phases.size()) ? tr.phase : -1;
      if (tp != col) continue;
      if (card(("bt" + std::to_string(t)).c_str(), std::string(ICON_ZAP " ") + tr.name, mk_->page == kPageStory && mk_->trigger == t,
               tr.enabled ? IM_COL32(120, 170, 230, 255) : IM_COL32(110, 110, 110, 255))) {
        mk_->page = kPageStory;
        mk_->trigger = t;
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", script::triggerSentence(tr, sc).c_str());
      if (ImGui::BeginDragDropSource()) {
        const int payload[2] = {0, t};
        ImGui::SetDragDropPayload("MM_CARD", payload, sizeof payload);
        ImGui::Text(ICON_ZAP " %s", tr.name.c_str());
        ImGui::EndDragDropSource();
      }
    }
    if (col >= 0) {
      const MissionPhase& ph = s.phases[static_cast<size_t>(col)];
      if (!ph.onEnter.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped(ICON_ARROW_RIGHT " As it begins: %zu thing%s happen%s.", ph.onEnter.size(), ph.onEnter.size() == 1 ? "" : "s",
                           ph.onEnter.size() == 1 ? "s" : "");
        ImGui::PopStyleColor();
      }
    }
    ImGui::Dummy(ImVec2(0, ImGui::GetContentRegionAvail().y > 0 ? ImGui::GetContentRegionAvail().y : 1));
    ImGui::EndChild();
    if (ImGui::BeginDragDropTarget()) {
      if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("MM_CARD")) {
        const int* v = static_cast<const int*>(p->Data);
        if (v[0] == 0 && v[1] >= 0 && v[1] < static_cast<int>(s.triggers.size())) s.triggers[static_cast<size_t>(v[1])].phase = col;
        if (v[0] == 1 && v[1] >= 0 && v[1] < static_cast<int>(s.goals.size())) s.goals[static_cast<size_t>(v[1])].phase = col;
        changed = true;
      }
      ImGui::EndDragDropTarget();
    }
    ImGui::PopID();
  }
  ImGui::End();
  if (moveFrom >= 0) {
    std::vector<int> to(s.phases.size());
    for (size_t i = 0; i < to.size(); ++i) to[i] = static_cast<int>(i);
    std::swap(to[static_cast<size_t>(moveFrom)], to[static_cast<size_t>(moveTo)]);
    remapPhases(to);
    changed = true;
  }
  if (removePhase >= 0) {
    std::vector<int> to(s.phases.size());
    for (size_t i = 0; i < to.size(); ++i)
      to[i] = static_cast<int>(i) < removePhase ? static_cast<int>(i) : static_cast<int>(i) == removePhase ? -1 : static_cast<int>(i) - 1;
    remapPhases(to);
    mk_->editPhase = false;
    changed = true;
  }
}

void Editor::drawPhaseEditor(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  if (!mk_->editPhase || mk_->phase < 0 || mk_->phase >= static_cast<int>(s.phases.size())) {
    mk_->editPhase = false;
    return;
  }
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f + leftWidth() * 0.5f, io.DisplaySize.y * 0.42f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(ui::px(520), ui::px(480)), ImGuiCond_Appearing);
  MissionPhase& ph = s.phases[static_cast<size_t>(mk_->phase)];
  const std::string title = std::string(ICON_LAYERS " Phase ") + std::to_string(mk_->phase + 1) + "###phaseedit";
  if (!ImGui::Begin(title.c_str(), &mk_->editPhase, ImGuiWindowFlags_NoCollapse)) {
    ImGui::End();
    return;
  }
  const ui::ScriptFieldContext ctx = fieldContext();
  changed |= drawIssuesHere(script::Issue::InPhase, mk_->phase);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("Name");
  ImGui::SameLine(ui::px(80));
  ImGui::SetNextItemWidth(-1);
  changed |= ImGui::InputText("##name", &ph.name);
  ImGui::SeparatorText("It begins");
  if (mk_->phase == 0 && ph.enter.empty()) ImGui::TextDisabled("The first phase begins with the mission.");
  if (!mk_->simple) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("After");
    ImGui::SameLine(ui::px(80));
    ImGui::SetNextItemWidth(-1);
    const std::string from = ph.from == -1 ? "the phase before it" : ph.from == -2 ? "any phase" : ph.from >= 0 && ph.from < static_cast<int>(s.phases.size())
                                                                                                ? std::to_string(ph.from + 1) + ". " + s.phases[static_cast<size_t>(ph.from)].name
                                                                                                : "?";
    if (ImGui::BeginCombo("##from", from.c_str())) {
      if (ImGui::Selectable("the phase before it", ph.from == -1)) {
        ph.from = -1;
        changed = true;
      }
      if (ImGui::Selectable("any phase", ph.from == -2)) {
        ph.from = -2;
        changed = true;
      }
      for (int p = 0; p < static_cast<int>(s.phases.size()); ++p)
        if (p != mk_->phase && ImGui::Selectable((std::to_string(p + 1) + ". " + s.phases[static_cast<size_t>(p)].name).c_str(), ph.from == p)) {
          ph.from = p;
          changed = true;
        }
      ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("The phase that must be on for this one to begin by itself. Two phases after the same one are a branch:\n"
                        "whichever's conditions hold first begins.");
  }
  for (int i = 0; i < static_cast<int>(ph.enter.size()); ++i) {
    ImGui::PushID(i);
    const float right = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("##c", ImVec2(right - ui::px(30), 0), ImGuiChildFlags_AutoResizeY);
    changed |= ui::sentenceLine(script::entry(ph.enter[static_cast<size_t>(i)].type), ph.enter[static_cast<size_t>(i)], ctx,
                                i == 0 ? "when" : ph.any ? "or" : "and");
    ImGui::EndChild();
    ImGui::SameLine(right - ui::px(24));
    if (ImGui::SmallButton(ICON_X)) {
      ph.enter.erase(ph.enter.begin() + i);
      changed = true;
      ImGui::PopID();
      break;
    }
    ImGui::PopID();
  }
  if (ph.enter.empty() && mk_->phase > 0)
    ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.35f, 1), "With nothing here it begins only when a trigger says so.");
  if (ImGui::SmallButton(ICON_PLUS " when...")) ImGui::OpenPopup("##addc");
  if (ImGui::BeginPopup("##addc")) {
    int type = -1;
    if (lineMenu(false, type)) {
      ph.enter.push_back(script::makeCondition(static_cast<CondType>(type)));
      changed = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  ImGui::SeparatorText("As it begins");
  for (int i = 0; i < static_cast<int>(ph.onEnter.size()); ++i) {
    ImGui::PushID(1000 + i);
    const float right = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("##a", ImVec2(right - ui::px(30), 0), ImGuiChildFlags_AutoResizeY);
    changed |= ui::sentenceLine(script::entry(ph.onEnter[static_cast<size_t>(i)].type), ph.onEnter[static_cast<size_t>(i)], ctx,
                                i == 0 ? "then" : "and");
    ImGui::EndChild();
    ImGui::SameLine(right - ui::px(24));
    if (ImGui::SmallButton(ICON_X)) {
      ph.onEnter.erase(ph.onEnter.begin() + i);
      changed = true;
      ImGui::PopID();
      break;
    }
    ImGui::PopID();
  }
  if (ImGui::SmallButton(ICON_PLUS " then...")) ImGui::OpenPopup("##adda");
  if (ImGui::BeginPopup("##adda")) {
    int type = -1;
    if (lineMenu(true, type)) {
      ph.onEnter.push_back(script::makeAction(static_cast<ActionType>(type)));
      changed = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  ImGui::SeparatorText("Music");
  ImGui::SetNextItemWidth(-1);
  static const char* const kMoods[] = {"", "calm", "battle", "victory", "defeat"};
  int mood = 0;
  for (int i = 0; i < 5; ++i)
    if (ph.music == kMoods[i]) mood = i;
  if (ImGui::Combo("##music", &mood, "leave the music as it is\0calm\0battle\0victory\0defeat\0")) {
    ph.music = kMoods[mood];
    changed = true;
  }
  ImGui::End();
}

}  // namespace legion
