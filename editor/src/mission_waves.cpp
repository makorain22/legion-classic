// Pioneer Editor - the Mission Maker's places and waves (9.21): areas and
// paths drawn and dragged on the map; waves with their counts for each
// difficulty, where they arrive, when, and what they do.
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <functional>

#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/sim/unit_types.hpp"
#include "pioneer/ui/icons.hpp"
#include "pioneer/ui/script_fields.hpp"

using namespace pioneer;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);

// Every condition and action of a script, wherever it sits.
void eachCondition(ScenarioScript& s, const std::function<void(Condition&)>& fn) {
  for (Trigger& t : s.triggers)
    for (Condition& c : t.conditions) fn(c);
  for (MissionPhase& p : s.phases)
    for (Condition& c : p.enter) fn(c);
}
void eachAction(ScenarioScript& s, const std::function<void(Action&)>& fn) {
  for (Trigger& t : s.triggers)
    for (Action& a : t.actions) fn(a);
  for (MissionPhase& p : s.phases)
    for (Action& a : p.onEnter) fn(a);
  for (MissionGoal& g : s.goals) {
    for (Action& a : g.onDone) fn(a);
    for (Action& a : g.onFail) fn(a);
  }
}
// A number pointing at a list after one of its items was taken out.
void shift(int32_t& v, int gone) { v = v == gone ? -1 : v > gone ? v - 1 : v; }

void hint(const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("%s", text);
  ImGui::PopStyleColor();
}
}  // namespace

// --- The Places page -----------------------------------------------------------------
void Editor::drawMakerPlacesPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  int& sub = mk_->placesTab;
  const float w = (ImGui::GetContentRegionAvail().x - 4) / 2;
  for (int i = 0; i < 2; ++i) {
    if (i) ImGui::SameLine(0, 4);
    ImGui::PushStyleColor(ImGuiCol_Button, sub == i ? ImVec4(0.55f, 0.45f, 0.22f, 1) : ImVec4(0.22f, 0.22f, 0.18f, 1));
    if (ImGui::Button(i == 0 ? ICON_SQUARE " Areas" : ICON_ROUTE " Paths", ImVec2(w, 0))) sub = i;
    ImGui::PopStyleColor();
  }
  tool_ = sub == 0 ? Tool::Area : Tool::Path;
  ImGui::Separator();
  if (sub == 0) {
    hint("Drag on the map to draw a new area. Click an area to choose it; drag it to move it, or drag one of its corners "
         "to change its size.");
    ImGui::BeginChild("##areas", ImVec2(0, std::min(ui::px(230), ImGui::GetContentRegionAvail().y * 0.5f)), ImGuiChildFlags_Borders);
    for (int i = 0; i < static_cast<int>(s.areas.size()); ++i) {
      const ScriptArea& a = s.areas[static_cast<size_t>(i)];
      char label[160];
      std::snprintf(label, sizeof label, "%s##a%d", a.name.c_str(), i);
      if (ImGui::Selectable(label, selectedArea_ == i)) {
        selectedArea_ = i;
        scene_.centerOn({(a.x0 + a.x1) * 128, (a.y0 + a.y1) * 128});
      }
      ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(70) + ImGui::GetCursorPosX());
      ImGui::TextDisabled("%d x %d", a.x1 - a.x0 + 1, a.y1 - a.y0 + 1);
    }
    if (s.areas.empty()) ImGui::TextDisabled("No areas yet: drag one out on the map.");
    ImGui::EndChild();
    if (selectedArea_ < 0 || selectedArea_ >= static_cast<int>(s.areas.size())) return;
    changed |= drawIssuesHere(script::Issue::InArea, selectedArea_);
    ScriptArea& a = s.areas[static_cast<size_t>(selectedArea_)];
    ImGui::SetNextItemWidth(-1);
    changed |= ImGui::InputText("##aname", &a.name);
    // Where it is used: lines that name it, goals in it, waves arriving in or going for it.
    int uses = 0;
    eachCondition(s, [&](Condition& c) { uses += c.area == selectedArea_; });
    eachAction(s, [&](Action& x) { uses += (x.area == selectedArea_) + (x.area2 == selectedArea_); });
    for (const MissionGoal& g : s.goals) uses += g.area == selectedArea_;
    for (const MissionWave& wv : s.waves) uses += (wv.area == selectedArea_) + (wv.target == selectedArea_);
    ImGui::TextDisabled(uses ? "Used %d times in the mission." : "Not used yet: pick it in a sentence, a goal or a wave.", uses);
    if (ImGui::Button(ICON_TRASH_2 " Delete the area")) {
      const int gone = selectedArea_;
      s.areas.erase(s.areas.begin() + gone);
      eachCondition(s, [&](Condition& c) { shift(c.area, gone); });
      eachAction(s, [&](Action& x) {
        shift(x.area, gone);
        shift(x.area2, gone);
      });
      for (MissionGoal& g : s.goals) shift(g.area, gone);
      for (MissionWave& wv : s.waves) {
        shift(wv.area, gone);
        shift(wv.target, gone);
      }
      selectedArea_ = -1;
      changed = true;
    }
    return;
  }
  // Paths.
  hint("A path is a route, point by point: a convoy's road, a patrol's beat, the way an attack comes. Click on the map to "
       "add a point at the end, drag a point to move it, right-click a point to take it away.");
  if (ImGui::Button(ICON_PLUS " New path")) {
    MissionPath p;
    p.name = "Path " + std::to_string(s.paths.size() + 1);
    s.paths.push_back(p);
    selectedPath_ = static_cast<int>(s.paths.size()) - 1;
    changed = true;
  }
  ImGui::BeginChild("##paths", ImVec2(0, std::min(ui::px(200), ImGui::GetContentRegionAvail().y * 0.45f)), ImGuiChildFlags_Borders);
  for (int i = 0; i < static_cast<int>(s.paths.size()); ++i) {
    const MissionPath& p = s.paths[static_cast<size_t>(i)];
    char label[160];
    std::snprintf(label, sizeof label, "%s##p%d", p.name.c_str(), i);
    if (ImGui::Selectable(label, selectedPath_ == i)) {
      selectedPath_ = i;
      if (!p.points.empty()) scene_.centerOn({p.points[0].x * 256 + 128, p.points[0].y * 256 + 128});
    }
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(80) + ImGui::GetCursorPosX());
    ImGui::TextDisabled("%zu point%s%s", p.points.size(), p.points.size() == 1 ? "" : "s", p.loop ? ", loop" : "");
  }
  if (s.paths.empty()) ImGui::TextDisabled("No paths yet.");
  ImGui::EndChild();
  if (selectedPath_ < 0 || selectedPath_ >= static_cast<int>(s.paths.size())) {
    if (!s.paths.empty()) hint("Choose a path to draw it.");
    return;
  }
  changed |= drawIssuesHere(script::Issue::InPath, selectedPath_);
  MissionPath& p = s.paths[static_cast<size_t>(selectedPath_)];
  ImGui::SetNextItemWidth(-1);
  changed |= ImGui::InputText("##pname", &p.name);
  changed |= ImGui::Checkbox("Loops back to its first point (a patrol)", &p.loop);
  if (p.points.size() < 2) ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.35f, 1), "Click on the map: a path needs two points or more.");
  if (ImGui::Button(ICON_ROTATE_CW " Reverse")) {
    std::reverse(p.points.begin(), p.points.end());
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_X " Clear the points")) {
    p.points.clear();
    changed = true;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_TRASH_2 " Delete")) {
    const int gone = selectedPath_;
    s.paths.erase(s.paths.begin() + gone);
    eachAction(s, [&](Action& x) {
      if (x.type == ActionType::FollowPath) {
        shift(x.value, gone);  // -1 where it pointed at this one: the checker shows it
      }
    });
    for (MissionWave& wv : s.waves) shift(wv.path, gone);
    selectedPath_ = -1;
    changed = true;
  }
}

// --- The Waves page ------------------------------------------------------------------
void Editor::drawMakerWavesPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const ui::ScriptFieldContext ctx = fieldContext();
  const script::SentenceContext sc = sentenceContext();
  const UnitTypeRegistry& types = scene_.types();
  auto areaName = [&](int a) { return a >= 0 && a < static_cast<int>(s.areas.size()) ? s.areas[static_cast<size_t>(a)].name : std::string("(no area)"); };
  if (ImGui::Button(ICON_PLUS " New wave")) {
    MissionWave w;
    w.name = "Wave " + std::to_string(s.waves.size() + 1);
    w.player = 1;
    for (int p = 0; p < MAX_PLAYERS; ++p)
      if (scene_.players()[static_cast<size_t>(p)].active && !scene_.players()[static_cast<size_t>(p)].human) {
        w.player = static_cast<uint8_t>(p);
        break;
      }
    if (!s.areas.empty()) w.area = static_cast<int32_t>(s.areas.size()) - 1;
    if (s.areas.size() > 1) w.target = 0;
    const std::string army = scene_.players()[w.player].faction;
    for (int i = 0; i < static_cast<int>(types.size()); ++i)
      if (types.get(i).faction == army && types.get(i).nato == "infantry" && !types.get(i).isStructure()) {
        w.units.push_back({i, {4, 6, 8}});
        break;
      }
    s.waves.push_back(std::move(w));
    mk_->wave = static_cast<int>(s.waves.size()) - 1;
    changed = true;
  }
  ImGui::SameLine();
  ImGui::TextDisabled("Units that arrive together.");
  // The waves, each with its sentence.
  ImGui::BeginChild("##waves", ImVec2(0, std::max(ui::px(110), ImGui::GetContentRegionAvail().y * 0.3f)), ImGuiChildFlags_Borders);
  for (int i = 0; i < static_cast<int>(s.waves.size()); ++i) {
    const MissionWave& w = s.waves[static_cast<size_t>(i)];
    int sent = 0;
    eachAction(s, [&](Action& a) { sent += a.type == ActionType::SendWave && a.value == i; });
    char label[200];
    std::snprintf(label, sizeof label, "%s##w%d", w.name.c_str(), i);
    if (ImGui::Selectable(label, mk_->wave == i)) mk_->wave = i;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - ui::px(130) + ImGui::GetCursorPosX());
    if (issueCount(script::Issue::InWave, i)) ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.35f, 1), ICON_TRIANGLE_ALERT " %s", sent ? "see below" : "never sent");
    else ImGui::TextDisabled("at %s", areaName(w.area).c_str());
  }
  if (s.waves.empty()) ImGui::TextDisabled("No waves yet.");
  ImGui::EndChild();
  if (mk_->wave < 0 || mk_->wave >= static_cast<int>(s.waves.size())) return;
  changed |= drawIssuesHere(script::Issue::InWave, mk_->wave);
  MissionWave& w = s.waves[static_cast<size_t>(mk_->wave)];
  const int wi = mk_->wave;
  const float labelW = ui::px(92);
  auto label = [&](const char* t) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(t);
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
  };
  label("Name");
  changed |= ImGui::InputText("##wname", &w.name);
  label("Side");
  {
    script::Field f{script::Slot::Player, script::Kind::Player, "player", "Side", "", 0, 0, 7, "", false};
    Condition tmp;
    tmp.player = w.player;
    if (ui::editField(f, tmp, ctx)) {
      w.player = tmp.player;
      changed = true;
    }
  }
  label("Arrives in");
  {
    script::Field f{script::Slot::Area, script::Kind::Area, "area", "Area", "", -1, 0, INT32_MAX, "", false};
    Condition tmp;
    tmp.area = w.area;
    if (ui::editField(f, tmp, ctx)) {
      w.area = tmp.area;
      changed = true;
    }
  }
  // The units: a row each, with the counts on easy, normal and hard side by side.
  ImGui::SeparatorText("Units: easy, normal, hard");
  if (ImGui::BeginTable("##units", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("Unit", ImGuiTableColumnFlags_WidthStretch, 3.0f);
    ImGui::TableSetupColumn("Easy", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Normal", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Hard", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ui::px(22));
    ImGui::TableHeadersRow();
    for (int r = 0; r < static_cast<int>(w.units.size()); ++r) {
      MissionWave::Entry& e = w.units[static_cast<size_t>(r)];
      ImGui::PushID(r);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::SetNextItemWidth(-1);
      script::Field f{script::Slot::UnitType, script::Kind::UnitType, "unit", "Unit", "", -1, -1, INT32_MAX, "", false};
      Condition tmp;
      tmp.unitType = e.unitType;
      if (ui::editField(f, tmp, ctx)) {
        e.unitType = tmp.unitType;
        changed = true;
      }
      for (int d = 0; d < 3; ++d) {
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-1);
        ImGui::PushID(d);
        if (ImGui::DragInt("##n", &e.count[static_cast<size_t>(d)], 0.2f, 0, 200)) changed = true;
        ImGui::PopID();
      }
      ImGui::TableNextColumn();
      if (ImGui::SmallButton(ICON_X)) {
        w.units.erase(w.units.begin() + r);
        changed = true;
        ImGui::PopID();
        break;
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (ImGui::SmallButton(ICON_PLUS " unit")) {
    MissionWave::Entry e;
    e.unitType = w.units.empty() ? -1 : w.units.back().unitType;
    w.units.push_back(e);
    changed = true;
  }
  int total[3] = {0, 0, 0};
  for (const MissionWave::Entry& e : w.units)
    for (int d = 0; d < 3; ++d) total[d] += e.count[static_cast<size_t>(d)];
  ImGui::SameLine();
  ImGui::TextDisabled("%d / %d / %d units each time", total[0], total[1], total[2]);

  ImGui::SeparatorText("When");
  label("After");
  changed |= ImGui::DragInt("##delay", &w.delay, 1.0f, 0, 3600, "%d s from being sent");
  label("Comes");
  changed |= ImGui::DragInt("##times", &w.times, 0.1f, 1, 999, w.times == 1 ? "once" : "%d times");
  if (w.times > 1) {
    label("Every");
    changed |= ImGui::DragInt("##interval", &w.interval, 1.0f, 1, 3600, "%d s");
  }
  // What sends it.
  std::vector<std::string> senders;
  for (const Trigger& t : s.triggers)
    for (const Action& a : t.actions)
      if (a.type == ActionType::SendWave && a.value == wi) senders.push_back("trigger '" + t.name + "'");
  for (size_t p = 0; p < s.phases.size(); ++p)
    for (const Action& a : s.phases[p].onEnter)
      if (a.type == ActionType::SendWave && a.value == wi) senders.push_back("phase " + std::to_string(p + 1) + " beginning");
  for (const MissionGoal& g : s.goals)
    for (const std::vector<Action>* list : {&g.onDone, &g.onFail})
      for (const Action& a : *list)
        if (a.type == ActionType::SendWave && a.value == wi) senders.push_back("goal '" + g.text + "'");
  if (senders.empty()) {
    ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.35f, 1), ICON_TRIANGLE_ALERT " Nothing sends this wave yet.");
    // One click: send it as a phase begins.
    for (int p = 0; p < static_cast<int>(s.phases.size()); ++p) {
      const std::string b = "Send it as phase " + std::to_string(p + 1) + " begins";
      if (ImGui::SmallButton(b.c_str())) {
        Action a = script::makeAction(ActionType::SendWave);
        a.value = wi;
        s.phases[static_cast<size_t>(p)].onEnter.push_back(a);
        changed = true;
      }
      if (p % 2 == 0 && p + 1 < static_cast<int>(s.phases.size())) ImGui::SameLine();
    }
    if (s.phases.empty() && ImGui::SmallButton("Send it when the mission begins")) {
      Trigger t;
      t.name = "Send " + w.name;
      t.conditions.push_back(script::makeCondition(CondType::Always));
      Action a = script::makeAction(ActionType::SendWave);
      a.value = wi;
      t.actions.push_back(a);
      s.triggers.push_back(std::move(t));
      changed = true;
    }
  } else {
    std::string text = "Sent by ";
    for (size_t i = 0; i < senders.size(); ++i) text += (i ? ", " : "") + senders[i];
    hint(text.c_str());
  }

  ImGui::SeparatorText("On arrival");
  label("They");
  int order = w.order;
  if (ImGui::Combo("##order", &order, "stay where they are\0attack an area\0move to an area\0follow a path\0attack along a path\0")) {
    w.order = static_cast<uint8_t>(order);
    changed = true;
  }
  if (w.order == MissionWave::AttackTo || w.order == MissionWave::MoveTo) {
    label("Area");
    script::Field f{script::Slot::Area, script::Kind::Area, "area", "Area", "", -1, 0, INT32_MAX, "", false};
    Condition tmp;
    tmp.area = w.target;
    if (ui::editField(f, tmp, ctx)) {
      w.target = tmp.area;
      changed = true;
    }
  } else if (w.order == MissionWave::AlongPath || w.order == MissionWave::AttackAlongPath) {
    label("Path");
    script::Field f{script::Slot::Value, script::Kind::Path, "value", "Path", "", 0, 0, INT32_MAX, "", false};
    Action tmp;
    tmp.value = w.path;
    if (ui::editField(f, tmp, ctx)) {
      w.path = tmp.value;
      changed = true;
    }
  }
  label("Called");
  changed |= ImGui::InputTextWithHint("##uname", ("wave:" + w.name).c_str(), &w.unitName);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("The name its units carry, for triggers ('... is dead', '... are in ...'). Empty: wave:<its name>.");
  if (!mk_->simple) {
    label("Stance");
    int stance = w.stance + 1;
    if (ImGui::Combo("##stance", &stance, "as they come\0aggressive\0hold ground\0hold fire (ambush)\0")) {
      w.stance = stance - 1;
      changed = true;
    }
    changed |= ImGui::Checkbox("Bound into one fighting unit", &w.bind);
    struct Flag {
      uint8_t bit;
      const char* name;
    };
    for (const Flag f : {Flag{kScriptInvulnerable, "Invulnerable"}, Flag{kScriptNoAi, "Not for the computer"},
                         Flag{kScriptUntargetable, "Not a target"}, Flag{kScriptLocked, "Locked from orders"}}) {
      bool on = (w.flags & f.bit) != 0;
      if (ImGui::Checkbox(f.name, &on)) {
        w.flags = static_cast<uint8_t>(on ? w.flags | f.bit : w.flags & ~f.bit);
        changed = true;
      }
      if (f.bit != kScriptLocked) ImGui::SameLine();
    }
  }
  ImGui::Dummy(ImVec2(0, ui::px(4)));
  if (ImGui::Button(ICON_CAMERA " Show where") && w.area >= 0 && w.area < static_cast<int>(s.areas.size())) {
    const ScriptArea& a = s.areas[static_cast<size_t>(w.area)];
    scene_.centerOn({(a.x0 + a.x1) * 128, (a.y0 + a.y1) * 128});
    selectedArea_ = w.area;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_COPY " Copy")) {
    s.waves.push_back(w);
    s.waves.back().name += " (copy)";
    mk_->wave = static_cast<int>(s.waves.size()) - 1;
    changed = true;
    return;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_TRASH_2 " Delete")) {
    s.waves.erase(s.waves.begin() + wi);
    eachAction(s, [&](Action& a) {
      if (a.type == ActionType::SendWave) {
        shift(a.value, wi);  // -1 where it pointed at this one: the checker shows it
      }
    });
    mk_->wave = -1;
    changed = true;
  }
  (void)sc;
}

}  // namespace legion
