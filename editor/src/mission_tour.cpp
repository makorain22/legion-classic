// Pioneer Editor - the Mission Maker's guided tour (9.21): a short playable
// tutorial. Each step says what to do, points at where to do it, and goes on
// by itself once it is done.
#include <imgui.h>

#include <algorithm>
#include <cmath>

#include "game_scene.hpp"
#include "mission_maker.hpp"
#include "pioneer/ui/icons.hpp"

using namespace pioneer;

namespace legion {

namespace {
struct TourStep {
  const char* title;
  const char* text;
  const char* mark;  // the widget to point at ("" none)
};
const TourStep kSteps[] = {
    {"Welcome", "This tour makes a small mission with you, step by step: about five minutes. Each step goes on by itself once "
                "you have done it. 'Skip' jumps ahead, 'Stop' ends the tour.", ""},
    {"1. A new mission", "Open File and choose 'New mission...'. Pick 'Attack', press Next through the map and the sides, then "
                          "Create. The wizard builds the whole mission: places, phases, goals, both forces.", "file"},
    {"2. The phase board", "Along the bottom: the mission's phases, one column each. 'Take the objective' comes first; 'Hold it' "
                           "begins when its goal is done. Cards are goals (green) and triggers (blue): drag one to another column "
                           "to move it. Press Next when you have looked.", "board"},
    {"3. The story", "Open the Story page (the lightning button) and click the trigger 'Briefing'. A trigger is a sentence: "
                     "when something happens, then something else does.", "page3"},
    {"4. Change a word", "Click a gold word in the sentence, the side or the area for instance, and pick something else from "
                         "the list. Nothing is typed but the words people read.", ""},
    {"5. Add a line", "Under the sentence press '+ then...' and choose 'Radio message' (Messages and story). Then click its gold "
                      "words to write what the radio says.", ""},
    {"6. A place on the map", "Open Places (the pin) and drag a rectangle on the map: a new area. Drag it to move it, drag a corner "
                             "to resize it, and give it a name.", "page2"},
    {"7. Play it", "Press Test on the top bar and play for a moment. F2, or the bar at the top, brings you back exactly as you "
                   "left it.", "test"},
    {"8. Keep it", "File, then 'Save as...': give it a name. A checkpoint is kept as each phase begins, the mission is "
                   "autosaved as you work, and every change can be undone (Ctrl+Z).", "file"},
    {"Done", "That is the Mission Maker. The checker on the top bar watches for mistakes and fixes the common ones; the Campaign "
             "page puts missions together and exports them as a pack. Advanced shows every line there is.", "check"},
};
constexpr int kStepCount = static_cast<int>(sizeof kSteps / sizeof kSteps[0]);
}  // namespace

void Editor::tourMark(const char* id) {
  if (mk_ && mk_->tour >= 0) mk_->marks[id] = {ImGui::GetItemRectMin().x, ImGui::GetItemRectMin().y, ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y};
}

void Editor::startMakerTour(int step) {
  if (!mk_) return;
  mk_->tour = std::max(0, step);
  mk_->wizard = false;
  mk_->tourCreated = mk_->created;
}

void Editor::drawMakerTour() {
  Maker& m = *mk_;
  if (m.tour < 0) return;
  const ScenarioScript& s = scene_.scenario();
  int transmissions = 0;
  for (const Trigger& t : s.triggers)
    for (const Action& a : t.actions) transmissions += a.type == ActionType::Transmission;
  // Has this step been done? Then the next one.
  auto begin = [&](int step) {
    m.tour = step;
    m.tourAreas = static_cast<int>(s.areas.size());
    m.tourLines = transmissions;
    m.tourSerial = history_.serial();
    m.tourTested = false;
    m.tourCreated = m.created;
  };
  if (makerTesting_) m.tourTested = true;
  bool done = false;
  switch (m.tour) {
    case 1: done = m.created > m.tourCreated && !m.wizard; break;
    case 3: done = m.page == kPageStory && m.trigger >= 0 && m.trigger < static_cast<int>(s.triggers.size()) &&
                   s.triggers[static_cast<size_t>(m.trigger)].name == "Briefing";
      break;
    case 4: done = history_.serial() != m.tourSerial && !m.dirty; break;
    case 5: done = transmissions > m.tourLines && !m.dirty; break;
    case 6: done = static_cast<int>(s.areas.size()) > m.tourAreas; break;
    case 7: done = m.tourTested && !makerTesting_; break;
    case 8: done = !scene_.currentMapPath().empty(); break;
    default: break;
  }
  if (done) begin(m.tour + 1);

  // The step's panel, top right.
  const ImGuiIO& io = ImGui::GetIO();
  const TourStep& st = kSteps[std::min(m.tour, kStepCount - 1)];
  const float w = ui::px(360);
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - w - ui::px(12), ui::px(52)), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(w, 0));
  ImGui::SetNextWindowBgAlpha(0.96f);
  ImGui::Begin("##tour", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing);
  ImGui::TextDisabled(ICON_CIRCLE_HELP " The tour   %d / %d", std::min(m.tour, kStepCount - 1) + 1, kStepCount);
  {
    ui::Bold b;
    ImGui::TextColored(ImVec4(0.93f, 0.78f, 0.38f, 1), "%s", st.title);
  }
  ImGui::PushTextWrapPos(0);
  ImGui::TextUnformatted(st.text);
  ImGui::PopTextWrapPos();
  ImGui::Dummy(ImVec2(0, ui::px(4)));
  const bool manual = m.tour == 0 || m.tour == 2 || m.tour >= kStepCount - 1;
  if (m.tour >= kStepCount - 1) {
    if (ImGui::Button("Finish")) m.tour = -1;
  } else {
    if (ImGui::Button(manual ? (m.tour == 0 ? "Begin" : "Next") : "Skip")) begin(m.tour + 1);
    ImGui::SameLine();
    if (ImGui::Button("Stop")) m.tour = -1;
  }
  ImGui::End();

  // Point at where to do it: a pulsing frame round the widget.
  if (m.tour >= 0 && m.tour < kStepCount && *st.mark) {
    auto it = m.marks.find(st.mark);
    if (it != m.marks.end()) {
      const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 5.0f);
      const ImU32 col = IM_COL32(255, 214, 110, static_cast<int>(120 + 135 * pulse));
      const float g = ui::px(3) + pulse * ui::px(3);
      const auto& r = it->second;
      ImGui::GetForegroundDrawList()->AddRect(ImVec2(r[0] - g, r[1] - g), ImVec2(r[2] + g, r[3] + g), col, ui::px(5), 0, ui::px(2.5f));
    }
  }
  m.marks.clear();
}

}  // namespace legion
