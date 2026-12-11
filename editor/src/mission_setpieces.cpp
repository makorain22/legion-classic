// Pioneer Editor - the Mission Maker's Set pieces page (9.24): civilians, the
// prison camp, reinforcement call-ins, sound emitters, the war beyond the map,
// veterancy and the core force, and rules for reactive groups ("when the
// outpost has lost half its men, it withdraws to the main line"), which are
// written as ordinary triggers the Story page shows as sentences.
#include <algorithm>
#include <set>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "editor.hpp"
#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/ui/icons.hpp"

using namespace pioneer;

namespace legion {

namespace {
const ImVec4 kGoldText(0.93f, 0.78f, 0.38f, 1);
void help(const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::TextWrapped("%s", text);
  ImGui::PopStyleColor();
}
// A combo of the mission's areas (or paths); -1: none.
bool areaPick(const char* id, int32_t& v, const ScenarioScript& s, const char* none) {
  bool changed = false;
  const char* now = v >= 0 && v < static_cast<int32_t>(s.areas.size()) ? s.areas[static_cast<size_t>(v)].name.c_str() : none;
  if (ImGui::BeginCombo(id, now)) {
    if (ImGui::Selectable(none, v < 0)) {
      v = -1;
      changed = true;
    }
    for (size_t i = 0; i < s.areas.size(); ++i) {
      ImGui::PushID(static_cast<int>(i));
      if (ImGui::Selectable(s.areas[i].name.c_str(), v == static_cast<int32_t>(i))) {
        v = static_cast<int32_t>(i);
        changed = true;
      }
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  return changed;
}
bool pathPick(const char* id, int32_t& v, const ScenarioScript& s) {
  bool changed = false;
  const char* now = v >= 0 && v < static_cast<int32_t>(s.paths.size()) ? s.paths[static_cast<size_t>(v)].name.c_str() : "(no path)";
  if (ImGui::BeginCombo(id, now)) {
    for (size_t i = 0; i < s.paths.size(); ++i)
      if (ImGui::Selectable(s.paths[i].name.c_str(), v == static_cast<int32_t>(i))) {
        v = static_cast<int32_t>(i);
        changed = true;
      }
    if (s.paths.empty()) ImGui::TextDisabled("(draw a path on the Places page)");
    ImGui::EndCombo();
  }
  return changed;
}
}  // namespace

void Editor::makerSetPiecesDemo(bool test) {
  if (!mk_) mk_ = std::make_unique<Maker>();
  ScenarioScript& s = scene_.scenario();
  if (s.areas.size() < 2) return;
  CivilianZone z;
  z.area = 1;  // the objective: a village, usually
  z.count = 14;
  s.civilians.push_back(z);
  Reinforcement r;
  r.player = 0;
  const std::string army = scene_.players()[0].faction;
  r.name = "Relief platoon";
  r.units = army + "_rifleman*6, " + army + "_mg_team";
  r.cost = 120;
  r.cooldown = 90;
  r.area = 0;
  r.target = 1;
  s.reinforcements.push_back(r);
  s.warAmbience = 2;
  s.veterancy = true;
  scene_.scenarioChanged();
  mk_->committed = s;
  mk_->page = kPageSetPieces;
  if (test) startMakerTest(0);
}

// A reactive group's rule as a trigger: "when <group> <has lost N % | sees the enemy in an area> then <it does something>".
Trigger Editor::groupRuleTrigger(const GroupRule& r) const {
  Trigger t;
  static const char* kWhen[] = {"has lost half its men", "sees the enemy close", "is attacked in its area"};
  static const char* kThen[] = {"withdraws", "surrenders", "routs", "counter-attacks", "calls a wave", "blows the bridge"};
  t.name = r.group + " " + kWhen[std::clamp(r.when, 0, 2)] + ": " + kThen[std::clamp(r.then, 0, 5)];
  Condition c;
  if (r.when == 0) {
    c = script::makeCondition(CondType::NamedLostPercent);
    c.text = r.group;
    c.value = std::clamp(r.percent, 1, 100);
  } else {
    c = script::makeCondition(CondType::UnitsInArea);
    c.player = static_cast<uint8_t>(std::clamp(r.enemy, 0, 7));
    c.area = r.area;
    c.value = 1;
  }
  t.conditions.push_back(c);
  Action a;
  switch (r.then) {
    case 0:
      a = script::makeAction(ActionType::Withdraw);
      a.area2 = r.to;
      break;
    case 1: a = script::makeAction(ActionType::Surrender); break;
    case 2: a = script::makeAction(ActionType::Rout); break;
    case 3:
      a = script::makeAction(ActionType::AttackMove);
      a.area2 = r.to;
      break;
    case 4:
      a = script::makeAction(ActionType::SendWave);
      a.value = std::max(0, r.wave);
      break;
    default:
      a = script::makeAction(ActionType::Demolish);
      a.area = r.to;
      break;
  }
  if (r.then != 4 && r.then != 5) {
    a.text = r.group;
    a.player = ANY_PLAYER;
    a.area = -1;
  }
  t.actions.push_back(a);
  return t;
}

void Editor::drawMakerSetPiecesPage(bool& changed) {
  ScenarioScript& s = scene_.scenario();
  const float labelW = ui::px(100);
  auto label = [&](const char* text, const char* tip = nullptr) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    if (tip && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(-1);
  };
  // --- Reactive groups ---
  if (ImGui::CollapsingHeader(ICON_SHIELD " Reactive groups", ImGuiTreeNodeFlags_DefaultOpen)) {
    help("A named group that reacts by itself: when it has lost half its men, or the enemy comes close, it withdraws, gives up, "
         "breaks, counter-attacks, calls a wave or blows a bridge. Each rule becomes a trigger on the Story page.");
    GroupRule& r = mk_->rule;
    label("Group", "The units' name (Name units, a wave, or the Map page's inspector).");
    {
      std::vector<std::string> names = knownUnitNames();
      if (ImGui::BeginCombo("##rg", r.group.empty() ? "(choose)" : r.group.c_str())) {
        for (const std::string& n : names)
          if (n != "civilians" && ImGui::Selectable(n.c_str(), n == r.group)) r.group = n;
        if (names.empty()) ImGui::TextDisabled("(name some units first)");
        ImGui::EndCombo();
      }
    }
    static const char* kWhen[] = {"has lost so many of its men", "sees the enemy in an area", "is attacked in an area"};
    label("When it");
    ImGui::Combo("##rw", &r.when, kWhen, 3);
    if (r.when == 0) {
      label("Lost");
      ImGui::SliderInt("##rp", &r.percent, 10, 90, "%d %%");
    } else {
      label("Enemy side");
      ImGui::SliderInt("##re", &r.enemy, 0, 7, "side %d");
      label("Area");
      areaPick("##ra", r.area, s, "(choose)");
    }
    static const char* kThen[] = {"withdraws to an area", "surrenders", "breaks and runs", "counter-attacks an area", "calls a wave", "blows the bridge in an area"};
    label("It then");
    ImGui::Combo("##rt", &r.then, kThen, 6);
    if (r.then == 0 || r.then == 3 || r.then == 5) {
      label("Area");
      areaPick("##rto", r.to, s, "(choose)");
    } else if (r.then == 4) {
      label("Wave");
      const char* now = r.wave >= 0 && r.wave < static_cast<int>(s.waves.size()) ? s.waves[static_cast<size_t>(r.wave)].name.c_str() : "(choose)";
      if (ImGui::BeginCombo("##rwv", now)) {
        for (size_t i = 0; i < s.waves.size(); ++i)
          if (ImGui::Selectable(s.waves[i].name.c_str(), r.wave == static_cast<int>(i))) r.wave = static_cast<int>(i);
        ImGui::EndCombo();
      }
    }
    const bool ready = !r.group.empty() && (r.when == 0 || r.area >= 0) && ((r.then != 0 && r.then != 3 && r.then != 5) || r.to >= 0) &&
                       (r.then != 4 || r.wave >= 0);
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button(ICON_PLUS " Add the rule")) {
      s.triggers.push_back(groupRuleTrigger(r));
      changed = true;
      scene_.showStatus("Added the trigger '" + s.triggers.back().name + "' (Story page)", 3);
    }
    ImGui::EndDisabled();
  }
  // --- Civilians ---
  if (ImGui::CollapsingHeader(ICON_USER " Civilians", ImGuiTreeNodeFlags_DefaultOpen)) {
    help("People who live here: they walk about their area and run for the houses when shooting starts. Nobody aims at them, "
         "but stray shells kill them: the counter 'civilians_killed' (Story page: Counter at least) can fail a mission. "
         "A refugee column walks a path off the map ('civilians_evacuated').");
    int remove = -1;
    for (size_t i = 0; i < s.civilians.size(); ++i) {
      CivilianZone& z = s.civilians[i];
      ImGui::PushID(static_cast<int>(i));
      ImGui::Separator();
      static const char* kKinds[] = {"Townsfolk", "Farm people", "Refugee column"};
      int kind = z.kind;
      ImGui::SetNextItemWidth(ui::px(140));
      if (ImGui::Combo("##k", &kind, kKinds, 3)) {
        z.kind = static_cast<uint8_t>(kind);
        changed = true;
      }
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ui::px(90));
      changed |= ImGui::SliderInt("##n", &z.count, 1, 60, "%d people");
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_X)) remove = static_cast<int>(i);
      if (z.kind == CivilianZone::Refugees) {
        label("Along");
        changed |= pathPick("##p", z.path, s);
      } else {
        label("In");
        changed |= areaPick("##a", z.area, s, "(choose an area)");
        changed |= ImGui::Checkbox("They come out again after a quiet minute", &z.returns);
      }
      ImGui::PopID();
    }
    if (remove >= 0) {
      s.civilians.erase(s.civilians.begin() + remove);
      changed = true;
    }
    if (ImGui::Button(ICON_PLUS " People in an area")) {
      CivilianZone z;
      z.area = s.areas.empty() ? -1 : 0;
      s.civilians.push_back(z);
      changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(ICON_PLUS " Refugee column")) {
      CivilianZone z;
      z.kind = CivilianZone::Refugees;
      z.name = "Refugees";
      z.path = s.paths.empty() ? -1 : 0;
      z.count = 12;
      s.civilians.push_back(z);
      changed = true;
    }
  }
  // --- Prisoners ---
  if (ImGui::CollapsingHeader(ICON_LOCK " Prisoners")) {
    help("Men who surrender (the Surrender action, or a reactive group's rule) follow their captors' men about, and into the "
         "prison camp when they come near it. Their own side frees them when no guard is close. Counters: 'prisoners', "
         "'prisoners_in_camp', 'prisoners_freed'; the condition Prisoners held.");
    label("Prison camp");
    changed |= areaPick("##camp", s.prisonCamp, s, "(none)");
  }
  // --- Reinforcement call-ins ---
  if (ImGui::CollapsingHeader(ICON_TRUCK " Reinforcement call-ins")) {
    help("Units the player calls in from a map edge for supplies, with a wait between calls: a panel on the right in the "
         "game. A script can bring them in free (Call reinforcements).");
    int remove = -1;
    for (size_t i = 0; i < s.reinforcements.size(); ++i) {
      Reinforcement& r = s.reinforcements[i];
      ImGui::PushID(static_cast<int>(i));
      ImGui::Separator();
      ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ui::px(30));
      changed |= ImGui::InputText("##name", &r.name);
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_X)) remove = static_cast<int>(i);
      label("Units", "Unit types and how many: ger_rifleman*6, ger_halftrack");
      changed |= ImGui::InputTextWithHint("##u", "ger_rifleman*6, ger_halftrack", &r.units);
      int side = r.player;
      label("For side");
      if (ImGui::SliderInt("##s", &side, 0, 7, "side %d")) {
        r.player = static_cast<uint8_t>(side);
        changed = true;
      }
      label("Cost");
      changed |= ImGui::InputInt("##c", &r.cost, 10, 100);
      label("Wait (s)", "Seconds before it can be called again.");
      changed |= ImGui::InputInt("##w", &r.cooldown, 10, 60);
      label("Times", "How many times it can be called (-1: as often as you like).");
      changed |= ImGui::InputInt("##t", &r.charges, 1, 1);
      label("Arrive at");
      changed |= areaPick("##a", r.area, s, "(choose an edge area)");
      label("Go to");
      changed |= areaPick("##g", r.target, s, "(stay where they arrive)");
      r.cost = std::max(0, r.cost);
      r.cooldown = std::max(0, r.cooldown);
      r.charges = std::max(-1, r.charges);
      ImGui::PopID();
    }
    if (remove >= 0) {
      s.reinforcements.erase(s.reinforcements.begin() + remove);
      changed = true;
    }
    if (ImGui::Button(ICON_PLUS " Call-in")) {
      Reinforcement r;
      for (const PlayerSetup& p : scene_.players())
        if (p.active && p.human) {
          r.player = static_cast<uint8_t>(&p - scene_.players().data());
          break;
        }
      const std::string army = scene_.players()[r.player].faction;
      r.units = army.empty() ? std::string() : army + "_rifleman*6";
      r.cost = 150;
      r.area = s.areas.empty() ? -1 : 0;
      s.reinforcements.push_back(r);
      changed = true;
    }
  }
  // --- Sound and the war beyond ---
  if (ImGui::CollapsingHeader(ICON_VOLUME_2 " Sounds and the war beyond the map")) {
    static const char* kWar[] = {"Quiet beyond the map", "Distant guns", "A great battle all round"};
    int war = s.warAmbience;
    label("Beyond the map", "Gun flashes on the horizon, smoke columns, a rumble now and then: the war goes on outside the battle.");
    if (ImGui::Combo("##war", &war, kWar, 3)) {
      s.warAmbience = static_cast<uint8_t>(war);
      changed = true;
    }
    help("Sound emitters play a sound now and again in an area: church bells, a river, dogs, a loudspeaker.");
    int remove = -1;
    for (size_t i = 0; i < s.emitters.size(); ++i) {
      SoundEmitter& e = s.emitters[i];
      ImGui::PushID(static_cast<int>(i));
      ImGui::SetNextItemWidth(ui::px(110));
      changed |= ImGui::InputTextWithHint("##snd", "sound id", &e.sound);
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ui::px(110));
      changed |= areaPick("##a", e.area, s, "(area)");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(ui::px(70));
      changed |= ImGui::SliderInt("##e", &e.every, 0, 120, e.every ? "every %d s" : "every ~10 s");
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_X)) remove = static_cast<int>(i);
      ImGui::PopID();
    }
    if (remove >= 0) {
      s.emitters.erase(s.emitters.begin() + remove);
      changed = true;
    }
    if (ImGui::Button(ICON_PLUS " Sound emitter")) {
      SoundEmitter e;
      e.sound = "fire";
      e.area = s.areas.empty() ? -1 : 0;
      s.emitters.push_back(e);
      changed = true;
    }
  }
  // --- Veterancy and the core force ---
  if (ImGui::CollapsingHeader(ICON_STAR " Veterancy and the core force")) {
    changed |= ImGui::Checkbox("Veterancy: units gain experience and rank", &s.veterancy);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Kills give experience: regular, veteran, elite (gold chevrons). Each rank fires a little faster and takes a little less damage.");
    help("A campaign's core force: the player's own men, carried from mission to mission with their names, ranks and medals. "
         "Before the mission the player picks which of them to bring, and they arrive in the core areas.");
    label("Slots", "How many core units the player may bring (0: no core force in this mission).");
    changed |= ImGui::SliderInt("##slots", &s.coreSlots, 0, 32);
    if (s.coreSlots > 0) {
      ImGui::TextUnformatted("Core areas (where they arrive):");
      for (size_t i = 0; i < s.areas.size(); ++i) {
        bool on = std::find(s.coreAreas.begin(), s.coreAreas.end(), static_cast<int32_t>(i)) != s.coreAreas.end();
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Checkbox(s.areas[i].name.c_str(), &on)) {
          if (on) s.coreAreas.push_back(static_cast<int32_t>(i));
          else std::erase(s.coreAreas, static_cast<int32_t>(i));
          changed = true;
        }
        ImGui::PopID();
      }
      changed |= ImGui::Checkbox("The mission's own surviving units join the core force", &s.coreRecruit);
      if (s.coreAreas.empty()) ImGui::TextColored(ImVec4(0.95f, 0.6f, 0.4f, 1), ICON_TRIANGLE_ALERT " Choose at least one core area.");
      if (!s.veterancy) ImGui::TextDisabled("Tip: switch veterancy on, or the core force's ranks count for nothing here.");
    }
  }
}

}  // namespace legion
