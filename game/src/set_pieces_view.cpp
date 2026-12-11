// Set pieces on screen and in the ear (9.24): battle barks over your men, the
// war going on beyond the map (gun flashes on the horizon, smoke columns, a
// distant rumble), a mission's sound emitters, flags over captured points,
// and the reinforcement call-in panel. All presentation: nothing here feeds
// back into the battle except the call-in order, which goes through issue().
#include <algorithm>
#include <cmath>

#include "game_audio.hpp"
#include "game_scene.hpp"
#include "editor.hpp"
#include "ui_style.hpp"

using namespace pioneer;

namespace legion {

namespace {
float frand(uint32_t& seed) {
  seed = seed * 1664525u + 1013904223u;
  return static_cast<float>(seed >> 8) / 16777216.0f;
}
const char* pick(uint32_t& seed, std::initializer_list<const char*> lines) {
  const size_t n = lines.size();
  return *(lines.begin() + std::min(n - 1, static_cast<size_t>(frand(seed) * static_cast<float>(n))));
}
}  // namespace

void GameScene::barkFor(const SimEvent& ev, bool seen) {
  if (!seen || mode_ != Mode::Game || !sim_ || !settings_.barks) return;
  if (barkGap_ > 0 && ev.type != EventType::Surrendered && ev.type != EventType::ReinforcementsArrived) return;
  const char* line = nullptr;
  const bool mine = ev.owner == player_;
  switch (ev.type) {
    case EventType::UnderAttack:
      if (!mine) return;
      line = types_.get(ev.unitType).infantry() ? pick(barkSeed_, {"Contact!", "Taking fire!", "Get down!", "Where's that coming from?"})
                                                : pick(barkSeed_, {"We're hit!", "Hit! Keep going!", "Armour-piercing, left!"});
      break;
    case EventType::UnitBroke:
      if (!mine) return;
      line = pick(barkSeed_, {"Fall back!", "Run for it!", "I'm out of here!"});
      break;
    case EventType::Ambush:
      if (!mine) return;
      line = pick(barkSeed_, {"Now! Open fire!", "Fire!", "Let them have it!"});
      break;
    case EventType::UnitDied:
      if (!mine || !types_.get(ev.unitType).infantry() || frand(barkSeed_) > 0.4f) return;
      line = pick(barkSeed_, {"Man down!", "Medic!", "They got him!"});
      break;
    case EventType::Surrendered:
      line = mine ? "We give up!" : pick(barkSeed_, {"They're giving up!", "Hands up! Out you come!", "White flag!"});
      break;
    case EventType::ReinforcementsArrived:
      if (!mine) return;
      line = "Reinforcements are here!";
      break;
    default:
      return;
  }
  if (barks_.size() >= 4) barks_.erase(barks_.begin());
  barks_.push_back({ev.at, line, 0.0f});
  barkGap_ = 1.6f;
}

void GameScene::updateSetPieces(float dt) {
  barkGap_ = std::max(0.0f, barkGap_ - dt);
  for (Bark& b : barks_) b.age += dt;
  std::erase_if(barks_, [](const Bark& b) { return b.age > 2.6f; });
  if (!sim_ || mode_ == Mode::Menu || paused_) return;
  const ScenarioScript& s = sim_->script();
  // The war beyond the map: flashes along the horizon, smoke columns, a rumble now and then.
  if (s.warAmbience > 0) {
    const float W = static_cast<float>(map_.widthLeptons()), H = static_cast<float>(map_.heightLeptons());
    auto offMap = [&](float out) {
      const float t = frand(barkSeed_);
      const int edge = static_cast<int>(frand(barkSeed_) * 4.0f) % 4;
      const float d = (out + frand(barkSeed_) * 8.0f) * LEPTONS_PER_TILE;
      if (edge == 0) return Vec2i{static_cast<int32_t>(t * W), static_cast<int32_t>(-d)};
      if (edge == 1) return Vec2i{static_cast<int32_t>(t * W), static_cast<int32_t>(H + d)};
      if (edge == 2) return Vec2i{static_cast<int32_t>(-d), static_cast<int32_t>(t * H)};
      return Vec2i{static_cast<int32_t>(W + d), static_cast<int32_t>(t * H)};
    };
    warTimer_ -= dt * timeScale();
    if (warTimer_ <= 0) {
      const bool heavy = s.warAmbience >= 2;
      warTimer_ = heavy ? 0.8f + frand(barkSeed_) * 2.0f : 2.0f + frand(barkSeed_) * 5.0f;
      fx_.sceneEffect("flash", offMap(10.0f), heavy ? 4.0f : 2.0f);
      if (audio_ && frand(barkSeed_) < (heavy ? 0.6f : 0.35f))
        audio_->play(frand(barkSeed_) < 0.5f ? "howitzer" : "explosion_large", {}, heavy ? 0.22f : 0.12f);
    }
    warSmoke_ -= dt * timeScale();
    if (warSmoke_ <= 0) {
      warSmoke_ = 240.0f;
      for (int i = 0; i < (s.warAmbience >= 2 ? 4 : 2); ++i) fx_.sceneEffect("fire", offMap(6.0f), 260.0f);
    }
  }
  // Sound emitters: each plays now and again at its area.
  if (audio_ && !s.emitters.empty()) {
    if (emitterTimers_.size() != s.emitters.size()) emitterTimers_.assign(s.emitters.size(), 1.0f);
    for (size_t i = 0; i < s.emitters.size(); ++i) {
      const SoundEmitter& e = s.emitters[i];
      emitterTimers_[i] -= dt * timeScale();
      if (emitterTimers_[i] > 0 || e.sound.empty() || e.area < 0 || e.area >= static_cast<int32_t>(s.areas.size())) continue;
      emitterTimers_[i] = static_cast<float>(e.every > 0 ? e.every : 10) * (0.85f + frand(barkSeed_) * 0.3f);
      const ScriptArea& a = s.areas[static_cast<size_t>(e.area)];
      audio::Emitter em;
      em.x = (a.x0 + a.x1 + 1) * 0.5f;
      em.y = (a.y0 + a.y1 + 1) * 0.5f;
      em.positional = true;
      audio_->play(e.sound, em, std::clamp(e.volume, 0, 200) / 100.0f);
    }
  }
}

void GameScene::drawSetPieces() {
  if (!sim_ || mode_ != Mode::Game) return;
  const float ps = app_.pixelScale();
  ImDrawList* bg = ImGui::GetBackgroundDrawList();
  auto toScreen = [&](float lx, float ly, float up) {
    const Vec2f s = cam_.worldToScreen(project(lx, ly, map_.heightAt(lx, ly) + up));
    return ImVec2(s.x / ps, s.y / ps);
  };
  // Flags over the captured logistics points, in their side's colour.
  if (!missionInputBlocked()) {
    for (size_t i = 0; i < map_.supplyPoints.size(); ++i) {
      const Entity office = sim_->officeOn(static_cast<int>(i));
      if (!office.valid() || !sim_->registry().alive(office)) continue;
      const uint8_t owner = sim_->registry().get<CUnit>(office).owner;
      if (owner >= MAX_PLAYERS) continue;
      const CPosition& p = sim_->registry().get<CPosition>(office);
      const ImVec2 foot = toScreen(static_cast<float>(p.x) + 300.0f, static_cast<float>(p.y) - 300.0f, 0.0f);
      const float h = 34.0f;
      const uint32_t c = teamColors_[owner];
      const ImU32 cloth = IM_COL32(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, 235);
      const float wave = std::sin(static_cast<float>(ImGui::GetTime()) * 3.0f + static_cast<float>(i)) * 2.0f;
      bg->AddLine(foot, ImVec2(foot.x, foot.y - h), IM_COL32(40, 34, 28, 255), 2.0f);
      const ImVec2 q[4] = {ImVec2(foot.x + 1, foot.y - h), ImVec2(foot.x + 19, foot.y - h + 2 + wave), ImVec2(foot.x + 19, foot.y - h + 12 + wave),
                           ImVec2(foot.x + 1, foot.y - h + 11)};
      bg->AddConvexPolyFilled(q, 4, cloth);
      bg->AddPolyline(q, 4, IM_COL32(20, 18, 14, 200), ImDrawFlags_Closed, 1.0f);
    }
  }
  // Barks: a few words over your men, rising and fading.
  for (const Bark& b : barks_) {
    const float a = std::clamp(std::min(b.age * 6.0f, (2.6f - b.age) * 2.0f), 0.0f, 1.0f);
    ImVec2 at = toScreen(static_cast<float>(b.at.x), static_cast<float>(b.at.y), 18.0f);
    at.y -= 22.0f + b.age * 10.0f;
    const ImVec2 ts = ImGui::CalcTextSize(b.text.c_str());
    bg->AddRectFilled(ImVec2(at.x - ts.x * 0.5f - 6, at.y - 3), ImVec2(at.x + ts.x * 0.5f + 6, at.y + ts.y + 3), IM_COL32(244, 240, 228, static_cast<int>(215 * a)), 6);
    bg->AddTriangleFilled(ImVec2(at.x - 4, at.y + ts.y + 3), ImVec2(at.x + 4, at.y + ts.y + 3), ImVec2(at.x, at.y + ts.y + 9), IM_COL32(244, 240, 228, static_cast<int>(215 * a)));
    bg->AddText(ImVec2(at.x - ts.x * 0.5f, at.y), IM_COL32(28, 24, 18, static_cast<int>(255 * a)), b.text.c_str());
  }
  // The reinforcement call-ins the mission gives you.
  const ScenarioScript& s = sim_->script();
  bool any = false;
  for (const Reinforcement& r : s.reinforcements) any = any || r.player == player_;
  if (!any || missionInputBlocked() || editor_->active() || photoMode_) return;
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(12 + leftInset(), io.DisplaySize.y * 0.16f), ImGuiCond_Always, ImVec2(0, 0));
  ImGui::SetNextWindowBgAlpha(0.82f);
  ImGui::Begin("##reinforcements", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing);
  ImGui::TextColored(ImVec4(0.93f, 0.78f, 0.38f, 1), "Reinforcements");
  for (size_t i = 0; i < s.reinforcements.size(); ++i) {
    const Reinforcement& r = s.reinforcements[i];
    if (r.player != player_) continue;
    ImGui::PushID(static_cast<int>(i));
    std::string why;
    const bool ready = sim_->canCallReinforcements(player_, static_cast<int32_t>(i), &why);
    const Simulation::ReinforcementState st = sim_->reinforcementState(static_cast<int32_t>(i));
    std::string label = r.name + "  (" + std::to_string(r.cost) + ")";
    if (r.charges >= 0) label += "  " + std::to_string(std::max(0, r.charges - st.used)) + " left";
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button(label.c_str(), ImVec2(std::max(200.0f, ImGui::CalcTextSize(label.c_str()).x + 20), 0))) {
      Command c;
      c.type = CommandType::CallReinforcements;
      c.player = player_;
      c.amount = static_cast<int32_t>(i);
      issue(c);
      if (audio_) audio_->ui("ui_click");
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
      ImGui::SetTooltip("%s\nCost %d supplies, then %d s before the next call.%s%s", r.units.c_str(), r.cost, r.cooldown,
                        ready ? "" : "\nNot now: ", ready ? "" : why.c_str());
    // How long until it can be called again.
    if (st.readyTick > sim_->tickCount() && r.cooldown > 0) {
      const float left = static_cast<float>(st.readyTick - sim_->tickCount()) / (static_cast<float>(r.cooldown) * TICKS_PER_SECOND);
      ImGui::ProgressBar(1.0f - std::clamp(left, 0.0f, 1.0f), ImVec2(-1, 3), "");
    }
    ImGui::PopID();
  }
  ImGui::End();
}

}  // namespace legion
