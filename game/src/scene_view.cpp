// Cutscenes on screen (9.23). The simulation plays a scene's events on its
// ticks (sim/sequence_run.cpp); what only shows is drawn here from the scene
// itself and the run's time: the camera track moves the view, and fades,
// titles, captions, subtitles and map overlays lie over the picture. Both are
// plain functions of the time (sim/sequence.hpp), so a scene looks the same
// after loading a save in the middle of it, and the Mission Maker's playhead
// shows exactly what the game will.
#include <algorithm>
#include <cmath>

#include "editor.hpp"
#include "game_audio.hpp"
#include "game_scene.hpp"
#include "pioneer/sim/sequence.hpp"

using namespace pioneer;

namespace legion {

namespace {
constexpr float kPi = 3.14159265f;
float angleDiff(float a, float b) {
  float d = std::fmod(a - b, 2 * kPi);
  if (d > kPi) d -= 2 * kPi;
  if (d < -kPi) d += 2 * kPi;
  return d;
}
ImU32 withAlpha(uint32_t abgr, float a) {
  const uint32_t al = static_cast<uint32_t>(std::clamp(a, 0.0f, 1.0f) * ((abgr >> 24) & 0xFF));
  return (abgr & 0x00FFFFFFu) | (al << 24);
}
}  // namespace

float GameScene::sceneTime(const SequenceRun& r) const {
  double ticks = static_cast<double>(sim_->tickCount()) - r.start - r.offset;
  const bool waiting = r.waitUntil || r.waitEvent >= 0;
  if (!waiting && !paused_) ticks += std::clamp(alpha_, 0.0f, 1.0f);
  return static_cast<float>(std::max(0.0, ticks) * 10.0 / TICKS_PER_SECOND);
}

seq::UnitLocator GameScene::sceneLocator() const {
  return [this](const std::string& name, float& x, float& y) {
    for (Entity e : sim_->named(name)) {
      Registry& reg = sim_->registry();
      if (!reg.alive(e) || !reg.has<CPosition>(e)) continue;
      const CPosition& p = reg.get<CPosition>(e);
      float lx = static_cast<float>(p.x), ly = static_cast<float>(p.y);
      if (const CPrevPosition* pp = reg.pool<CPrevPosition>().tryGet(e.index)) {
        lx = pp->x + (lx - pp->x) * alpha_;
        ly = pp->y + (ly - pp->y) * alpha_;
      }
      x = lx / LEPTONS_PER_TILE;
      y = ly / LEPTONS_PER_TILE;
      return true;
    }
    return false;
  };
}

void GameScene::applyScenePose(const seq::CameraPose& pose) {
  float x = pose.x, y = pose.y;
  if (pose.shake > 0) {
    const float t = static_cast<float>(ImGui::GetTime());
    x += pose.shake * 0.35f * std::sin(t * 37.0f) * std::sin(t * 5.3f);
    y += pose.shake * 0.35f * std::cos(t * 29.0f) * std::sin(t * 4.1f);
  }
  focusCamera({x * LEPTONS_PER_TILE, y * LEPTONS_PER_TILE});
  if (!cam_.is3D()) return;  // the classic view has one angle and three zooms: the scene moves it only
  cam_.setYaw(sceneYaw_ + pose.yaw);
  if (pose.pitch > 0) cam_.setPitch(pose.pitch * kPi / 180.0f);
  cam_.setZoom3D(std::clamp(sceneZoom_ * pose.zoom, 0.25f, 6.0f));
}

void GameScene::previewScene(int32_t seq, float tenths) {
  if (!sim_) return;
  const bool known = seq >= 0 && seq < static_cast<int32_t>(sim_->script().sequences.size());
  if (!known) seq = -1;
  if (seq >= 0 && previewSeq_ < 0) {
    // The preview takes the view: remember it to give it back.
    previewReturn_ = cameraFocus();
    sceneYaw_ = cam_.yaw();
    scenePitch_ = cam_.pitch();
    sceneZoom_ = cam_.zoom();
    sceneStart_ = seq::CameraPose{};
    sceneStart_.x = previewReturn_.x / LEPTONS_PER_TILE;
    sceneStart_.y = previewReturn_.y / LEPTONS_PER_TILE;
  } else if (seq < 0 && previewSeq_ >= 0) {
    focusCamera(previewReturn_);
    if (cam_.is3D()) {
      cam_.setYaw(sceneYaw_);
      cam_.setPitch(scenePitch_);
      cam_.setZoom3D(sceneZoom_);
    }
  }
  previewSeq_ = seq;
  previewTime_ = std::max(0.0f, tenths);
  if (seq >= 0) {
    const seq::CameraPose pose = seq::cameraAt(sim_->script().sequences[static_cast<size_t>(seq)], sim_->script(), previewTime_, sceneStart_, sceneLocator());
    if (pose.active) applyScenePose(pose);
  }
}

void GameScene::updateScenes(float dt) {
  sceneLetterbox_ = false;
  if (!sim_ || mode_ == Mode::Menu) return;
  if (previewSeq_ >= 0 && !editor_->makerOpen()) previewScene(-1, 0);
  if (previewSeq_ >= 0) return;  // the Mission Maker has the camera
  const ScenarioScript& s = sim_->script();
  const SequenceRun* cine = nullptr;
  for (const SequenceRun& r : sim_->sequenceRuns()) {
    if (r.seq < 0 || r.seq >= static_cast<int32_t>(s.sequences.size())) continue;
    if (r.cinematic) {
      if (!cine) cine = &r;
      continue;
    }
    // A scene in the game may ask for the bars without taking the controls.
    for (const seq::ScreenItem& it : seq::screenAt(s.sequences[static_cast<size_t>(r.seq)], s, sceneTime(r)))
      sceneLetterbox_ = sceneLetterbox_ || it.type == seq::ScreenItem::Letterbox;
  }
  if (!cine) {
    if (sceneSeq_ >= 0) {
      sceneSeq_ = -1;
      sceneReturn_ = 1.0f;
    }
    // After a scene the view eases back to the player's own angle and distance (it stays where the scene left it).
    if (sceneReturn_ > 0 && cam_.is3D()) {
      sceneReturn_ = std::max(0.0f, sceneReturn_ - dt * 1.2f);
      const float k = 1.0f - std::exp(-dt * 4.0f);
      cam_.setYaw(cam_.yaw() - angleDiff(cam_.yaw(), sceneYaw_) * k);
      cam_.setPitch(cam_.pitch() + (scenePitch_ - cam_.pitch()) * k);
      cam_.setZoom3D(cam_.zoom() + (sceneZoom_ - cam_.zoom()) * k);
    }
    return;
  }
  if (sceneSeq_ != cine->seq) {
    // A new scene takes the camera: remember the player's view to return to, and start from where it is.
    if (sceneSeq_ < 0 && sceneReturn_ <= 0) {
      sceneYaw_ = cam_.yaw();
      scenePitch_ = cam_.pitch();
      sceneZoom_ = cam_.zoom();
    }
    sceneSeq_ = cine->seq;
    sceneReturn_ = 0;
    const Vec2f f = cameraFocus();
    sceneStart_ = seq::CameraPose{};
    sceneStart_.x = f.x / LEPTONS_PER_TILE;
    sceneStart_.y = f.y / LEPTONS_PER_TILE;
  }
  if (editor_->active()) return;  // the editor has the camera while it is open
  const seq::CameraPose pose = seq::cameraAt(s.sequences[static_cast<size_t>(cine->seq)], s, sceneTime(*cine), sceneStart_, sceneLocator());
  if (pose.active) applyScenePose(pose);
}

void GameScene::onSceneEvent(const SimEvent& ev) {
  if (!sim_) return;
  const ScenarioScript& s = sim_->script();
  switch (ev.type) {
    case EventType::SequenceEnded:
      // Skipped: the view lands where the scene would have left it.
      if (ev.unitType == 1 && ev.amount == sceneSeq_ && ev.amount >= 0 && ev.amount < static_cast<int32_t>(s.sequences.size()) &&
          mode_ == Mode::Game && !editor_->active()) {
        const MissionSequence& q = s.sequences[static_cast<size_t>(ev.amount)];
        const seq::CameraPose pose = seq::cameraAt(q, s, static_cast<float>(seq::sequenceLength(q)), sceneStart_, sceneLocator());
        if (pose.active) {
          seq::CameraPose still = pose;
          still.shake = 0;
          applyScenePose(still);
        }
      }
      break;
    case EventType::SceneEffect: {
      const float secs = ev.amount / 10.0f;
      if (ev.text.rfind("ambience:", 0) == 0) {
        if (audio_) {
          audio::Emitter em;
          if (ev.at.x >= 0) {
            em.x = ev.at.x / 256.0f;
            em.y = ev.at.y / 256.0f;
            em.positional = true;
          }
          audio_->play(ev.text.substr(9), em, 0.8f);
        }
        break;
      }
      fx_.sceneEffect(ev.text, ev.at, secs);
      if (audio_ && ev.at.x >= 0) {
        audio::Emitter em;
        em.x = ev.at.x / 256.0f;
        em.y = ev.at.y / 256.0f;
        em.positional = true;
        if (ev.text == "fire") audio_->play("fire", em, 0.7f);
        else if (ev.text == "flash") audio_->play("howitzer", em, 0.6f);
      }
      break;
    }
    default:
      break;
  }
}

void GameScene::drawScenes() {
  if (!sim_ || mode_ == Mode::Menu) return;
  const ScenarioScript& s = sim_->script();
  std::vector<seq::ScreenItem> items;
  if (previewSeq_ >= 0 && previewSeq_ < static_cast<int32_t>(s.sequences.size())) {
    // The Mission Maker's preview: drawn under its panels, with the bars a cutscene would have.
    const MissionSequence& q = s.sequences[static_cast<size_t>(previewSeq_)];
    items = seq::screenAt(q, s, previewTime_);
    if (q.cinematic) {
      seq::ScreenItem lb;
      lb.type = seq::ScreenItem::Letterbox;
      items.push_back(lb);
    }
    drawSceneItems(items, true);
    return;
  }
  for (const SequenceRun& r : sim_->sequenceRuns()) {
    if (r.seq < 0 || r.seq >= static_cast<int32_t>(s.sequences.size())) continue;
    std::vector<seq::ScreenItem> mine = seq::screenAt(s.sequences[static_cast<size_t>(r.seq)], s, sceneTime(r));
    items.insert(items.end(), mine.begin(), mine.end());
  }
  if (!items.empty()) drawSceneItems(items, false);
  // Space skips a cinematic that allows it.
  if (missionInputBlocked() && sim_->canSkipSequence()) {
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    const char* hint = "Space  skip";
    const ImVec2 ts = ImGui::CalcTextSize(hint);
    const float bar = io.DisplaySize.y * 0.11f;
    const float y = io.DisplaySize.y - bar * 0.5f - ts.y * 0.5f;
    const float a = 0.35f + 0.25f * std::sin(static_cast<float>(ImGui::GetTime()) * 2.0f);
    fg->AddText(ImVec2(io.DisplaySize.x - ts.x - 28, y), IM_COL32(220, 210, 180, static_cast<int>(255 * a * std::min(1.0f, letterbox_))), hint);
  }
}

void GameScene::drawSceneItems(const std::vector<seq::ScreenItem>& items, bool preview) {
  const ImGuiIO& io = ImGui::GetIO();
  const float W = io.DisplaySize.x, H = io.DisplaySize.y;
  float bar = H * 0.11f * letterbox_ * letterbox_ * (3 - 2 * letterbox_);
  ImDrawList* bg = ImGui::GetBackgroundDrawList();
  // In the game the words lie over everything; in the Mission Maker's preview under its panels.
  ImDrawList* fg = preview ? bg : ImGui::GetForegroundDrawList();
  if (preview) {
    bar = 0;
    for (const seq::ScreenItem& it : items)
      if (it.type == seq::ScreenItem::Letterbox) bar = H * 0.11f;
  }
  ImFont* font = ImGui::GetFont();
  const float fs = ImGui::GetFontSize();
  const float ps = app_.pixelScale();
  auto toScreen = [&](float tx, float ty) {
    const Vec2f p = cam_.worldToScreen(groundToScreenWorld(tx * LEPTONS_PER_TILE, ty * LEPTONS_PER_TILE));
    return ImVec2(p.x / ps, p.y / ps);
  };
  auto shadowText = [&](ImDrawList* dl, float size, ImVec2 at, ImU32 col, const char* text, float wrap = 0.0f) {
    const ImU32 sh = IM_COL32(0, 0, 0, static_cast<int>(((col >> 24) & 0xFF) * 0.8f));
    dl->AddText(font, size, ImVec2(at.x + 2, at.y + 2), sh, text, nullptr, wrap);
    dl->AddText(font, size, at, col, text, nullptr, wrap);
  };
  // Map overlays first (under the words), then the fade, then the words on top of it.
  for (const seq::ScreenItem& it : items) {
    if (it.type != seq::ScreenItem::Arrow && it.type != seq::ScreenItem::Line && it.type != seq::ScreenItem::Ring) continue;
    const ImU32 col = withAlpha(it.colour, it.alpha * 0.9f), dark = IM_COL32(0, 0, 0, static_cast<int>(120 * it.alpha));
    std::vector<ImVec2> pts;
    if (it.type == seq::ScreenItem::Ring) {
      const auto [cx, cy] = it.points[0];
      for (int k = 0; k <= 48; ++k) {
        const float a = k * 2 * kPi / 48;
        pts.push_back(toScreen(cx + std::cos(a) * it.radius, cy + std::sin(a) * it.radius));
      }
    } else {
      // Drawn out along its length over its first second.
      std::vector<ImVec2> all;
      for (const auto& [x, y] : it.points) all.push_back(toScreen(x, y));
      float total = 0;
      for (size_t k = 1; k < all.size(); ++k) total += std::hypot(all[k].x - all[k - 1].x, all[k].y - all[k - 1].y);
      float want = total * (it.type == seq::ScreenItem::Arrow ? it.radius : 1.0f);
      pts.push_back(all[0]);
      for (size_t k = 1; k < all.size() && want > 0; ++k) {
        const float seg = std::hypot(all[k].x - all[k - 1].x, all[k].y - all[k - 1].y);
        if (seg >= want) {
          const float f = seg > 0 ? want / seg : 1;
          pts.push_back(ImVec2(all[k - 1].x + (all[k].x - all[k - 1].x) * f, all[k - 1].y + (all[k].y - all[k - 1].y) * f));
          break;
        }
        pts.push_back(all[k]);
        want -= seg;
      }
    }
    if (pts.size() < 2) continue;
    const float thick = it.type == seq::ScreenItem::Line ? 3.0f : 5.0f;
    bg->AddPolyline(pts.data(), static_cast<int>(pts.size()), dark, 0, thick + 3);
    bg->AddPolyline(pts.data(), static_cast<int>(pts.size()), col, 0, thick);
    if (it.type == seq::ScreenItem::Arrow) {
      const ImVec2 tip = pts.back(), prev = pts[pts.size() - 2];
      float dx = tip.x - prev.x, dy = tip.y - prev.y;
      const float len = std::max(0.001f, std::hypot(dx, dy));
      dx /= len;
      dy /= len;
      const float h = 22;
      const ImVec2 a(tip.x + dx * 6, tip.y + dy * 6), b(tip.x - dx * h - dy * h * 0.55f, tip.y - dy * h + dx * h * 0.55f),
          c(tip.x - dx * h + dy * h * 0.55f, tip.y - dy * h - dx * h * 0.55f);
      bg->AddTriangleFilled(a, b, c, col);
      bg->AddTriangle(a, b, c, dark, 1.5f);
    }
    if (!it.text.empty()) {
      const ImVec2 m = pts[pts.size() / 2];
      const ImVec2 ts = font->CalcTextSizeA(fs * 1.1f, FLT_MAX, 0, it.text.c_str());
      bg->AddRectFilled(ImVec2(m.x - ts.x * 0.5f - 6, m.y - ts.y - 14), ImVec2(m.x + ts.x * 0.5f + 6, m.y - 8), IM_COL32(16, 14, 10, static_cast<int>(190 * it.alpha)), 3);
      bg->AddText(font, fs * 1.1f, ImVec2(m.x - ts.x * 0.5f, m.y - ts.y - 11), withAlpha(0xFFE8F0F4u, it.alpha), it.text.c_str());
    }
  }
  for (const seq::ScreenItem& it : items)
    if (it.type == seq::ScreenItem::Fade) fg->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), withAlpha(it.colour, it.alpha));
  if (preview && bar > 0) {
    fg->AddRectFilled(ImVec2(0, 0), ImVec2(W, bar), IM_COL32(0, 0, 0, 255));
    fg->AddRectFilled(ImVec2(0, H - bar), ImVec2(W, H), IM_COL32(0, 0, 0, 255));
  }
  for (const seq::ScreenItem& it : items) {
    switch (it.type) {
      case seq::ScreenItem::Title: {
        // A chapter card: the title large in the middle, a thin rule, the line under it.
        const float big = fs * 2.8f, small = fs * 1.35f;
        const ImU32 gold = IM_COL32(236, 214, 160, static_cast<int>(255 * it.alpha)), pale = IM_COL32(220, 214, 200, static_cast<int>(235 * it.alpha));
        const ImVec2 ts = font->CalcTextSizeA(big, FLT_MAX, 0, it.text.c_str());
        const float y = H * 0.40f - ts.y * 0.5f;
        shadowText(fg, big, ImVec2((W - ts.x) * 0.5f, y), gold, it.text.c_str());
        const float rule = std::max(ts.x * 0.6f, 160.0f) * (0.4f + 0.6f * it.alpha);
        fg->AddLine(ImVec2((W - rule) * 0.5f, y + ts.y + 10), ImVec2((W + rule) * 0.5f, y + ts.y + 10), IM_COL32(200, 176, 120, static_cast<int>(200 * it.alpha)), 1.5f);
        if (!it.sub.empty()) {
          const ImVec2 ss = font->CalcTextSizeA(small, FLT_MAX, 0, it.sub.c_str());
          shadowText(fg, small, ImVec2((W - ss.x) * 0.5f, y + ts.y + 20), pale, it.sub.c_str());
        }
        break;
      }
      case seq::ScreenItem::Caption: {
        const float size = fs * 1.25f;
        const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, W * 0.6f, it.text.c_str());
        ImVec2 at(W * 0.06f, H - bar - ts.y - H * 0.05f);
        if (it.place == 1) at = ImVec2(W * 0.06f, bar + H * 0.05f);
        if (it.place == 2) at = ImVec2((W - ts.x) * 0.5f, (H - ts.y) * 0.5f);
        shadowText(fg, size, at, IM_COL32(236, 230, 214, static_cast<int>(245 * it.alpha)), it.text.c_str(), W * 0.6f);
        break;
      }
      case seq::ScreenItem::Subtitle: {
        const float size = fs * 1.15f, wrap = std::min(W * 0.7f, 900.0f);
        const std::string who = it.sub.empty() ? std::string() : it.sub + ": ";
        const ImVec2 ws = font->CalcTextSizeA(size, FLT_MAX, 0, who.c_str());
        const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap - ws.x, it.text.c_str());
        const float w = ws.x + ts.x, x = (W - w) * 0.5f, y = H - std::max(bar, H * 0.05f) - ts.y - 18;
        fg->AddRectFilled(ImVec2(x - 12, y - 6), ImVec2(x + w + 12, y + ts.y + 6), IM_COL32(8, 8, 8, static_cast<int>(150 * it.alpha)), 4);
        if (!who.empty()) shadowText(fg, size, ImVec2(x, y), IM_COL32(240, 200, 110, static_cast<int>(255 * it.alpha)), who.c_str());
        shadowText(fg, size, ImVec2(x + ws.x, y), IM_COL32(245, 245, 240, static_cast<int>(255 * it.alpha)), it.text.c_str(), wrap - ws.x);
        break;
      }
      default:
        break;
    }
  }
}

}  // namespace legion
