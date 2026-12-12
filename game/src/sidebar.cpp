#include "sidebar.hpp"
#include "ui_style.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game_scene.hpp"
#include "pioneer/math/iso.hpp"
#include "pioneer/ui/fonts.hpp"

using namespace pioneer;

namespace legion {

namespace {
// Rough ground colours for the minimap, by dominant layer.
const uint32_t kLayerColor[LAYER_COUNT] = {
    rgba8(78, 92, 48),  rgba8(124, 116, 76), rgba8(108, 90, 66),  rgba8(64, 54, 42),
    rgba8(150, 138, 108), rgba8(104, 102, 96), rgba8(212, 216, 222), rgba8(136, 122, 96),
};
const char* kTabNames[5] = {"Build", "Defend", "Train", "Vehicles", "Support"};
const char* kTabIds[5] = {"build", "defend", "train", "vehicles", "support"};
const char* kStanceNames[3] = {"Aggressive", "Hold", "Hold fire"};
const char* kStanceTips[3] = {
    "Fight back when shot, even on the march, and go after attackers out of reach.",
    "Hold ground: return fire from where they stand. Never move on their own.",
    "Don't shoot unless ordered to attack. For ambushes.",
};
const char* kFormationNames[5] = {"Box", "Line", "Col.", "Wedge", "Loose"};
// Their pictograms on the command bar (9.22, interface iteration 2).
const ui::Picto kStancePictos[3] = {ui::Picto::Aggressive, ui::Picto::Hold, ui::Picto::HoldFire};
const ui::Picto kFormationPictos[5] = {ui::Picto::Box, ui::Picto::Line, ui::Picto::Column, ui::Picto::Wedge, ui::Picto::Loose};
const char* kFormationTips[5] = {
    "A compact block. The selected units form it now and keep it on the move.",
    "A broad front: one rank for a handful, two for a platoon, three beyond.",
    "Two abreast: for roads, bridges and gaps.",
    "An arrowhead, point forward.",
    "A block spread wide: safer against artillery.",
};

uint32_t shade(uint32_t c, float k) {
  auto ch = [&](int s) { return static_cast<uint32_t>(std::clamp(((c >> s) & 0xFF) * k, 0.0f, 255.0f)) << s; };
  return ch(0) | ch(8) | ch(16) | 0xFF000000u;
}

// Draws a unit's sprite (body and turret) scaled into a box.
void drawIcon(ImDrawList* dl, const SpriteRenderer& r, const UnitArt& art, ImVec2 p0, ImVec2 size, ImU32 tint) {
  if (art.icon >= 0) {
    // A painted picture (art pack): fill the box.
    const AtlasFrame& ic = r.frame(art.icon);
    const float k = std::min(size.x / ic.w, size.y / ic.h);
    const ImVec2 o(p0.x + (size.x - ic.w * k) * 0.5f, p0.y + (size.y - ic.h * k) * 0.5f);
    dl->AddImage(ImTextureRef(static_cast<ImTextureID>(r.atlasTexture(ic.page))), o, ImVec2(o.x + ic.w * k, o.y + ic.h * k), ImVec2(ic.u0, ic.v0), ImVec2(ic.u1, ic.v1), tint);
    return;
  }
  const AtlasFrame& body = r.frame(art.body.frame(14, 0));
  const float scale = std::min({size.x / body.w, size.y / body.h, 2.0f}) * 0.92f;
  const ImVec2 o(p0.x + (size.x - body.w * scale) * 0.5f, p0.y + (size.y - body.h * scale) * 0.5f);
  dl->AddImage(ImTextureRef(static_cast<ImTextureID>(r.atlasTexture(body.page))), o, ImVec2(o.x + body.w * scale, o.y + body.h * scale), ImVec2(body.u0, body.v0), ImVec2(body.u1, body.v1),
               tint);
  if (art.hasTurret) {
    const AtlasFrame& t = r.frame(art.turret.frame(14, 0));
    const float a = static_cast<float>(angleOfFacing(14)) * (6.2831853f / ANGLE_FULL);
    const Vec2f off = iso::worldToScreen(std::cos(a) * art.turretOffset, std::sin(a) * art.turretOffset);
    const ImVec2 ta(o.x + (body.anchorX + off.x - t.anchorX) * scale, o.y + (body.anchorY + off.y - t.anchorY) * scale);
    dl->AddImage(ImTextureRef(static_cast<ImTextureID>(r.atlasTexture(t.page))), ta, ImVec2(ta.x + t.w * scale, ta.y + t.h * scale), ImVec2(t.u0, t.v0), ImVec2(t.u1, t.v1), tint);
  }
}
}  // namespace

// For the Support tab (call_ins.cpp).
void drawUnitIcon(ImDrawList* dl, const SpriteRenderer& r, const UnitArt& art, ImVec2 p0, ImVec2 size, ImU32 tint) {
  drawIcon(dl, r, art, p0, size, tint);
}

Sidebar::Sidebar(GameScene& scene) : scene_(scene) {}

float Sidebar::panelW() { return kPanelW * ui::layout(); }
float Sidebar::selectW() { return kSelectW * ui::layout(); }
float Sidebar::selectH() { return kSelectH * ui::layout(); }

const gl::Texture* Sidebar::portrait(int type) {
  auto it = portraits_.find(type);
  if (it != portraits_.end()) return it->second.get();
  std::unique_ptr<gl::Texture> tex;
  std::vector<uint8_t> bytes;
  const std::string path = "art/portraits/" + scene_.types().get(type).id + ".png";
  if (const auto fs = scene_.content().fileSystem(); fs && fs->exists(path) && fs->read(path, bytes)) {
    Image img;
    if (img.loadPngBytes(bytes.data(), bytes.size()) && img.w > 0) {
      tex = std::make_unique<gl::Texture>();
      tex->create(img);
    }
  }
  return portraits_.emplace(type, std::move(tex)).first->second.get();
}

void Sidebar::cancel() {
  placeType_ = -1;
  dragging_ = false;
  sellMode_ = false;
  supportPower_ = -1;
  supportDragging_ = false;
}

void Sidebar::startPlacing(int type) {
  placeType_ = type;
  sellMode_ = false;
  dragging_ = false;
}

// ---------------------------------------------------------------------------
// Placement
// ---------------------------------------------------------------------------
Vec2i Sidebar::snappedCentre(int type, Vec2f g) const {
  const UnitTypeDef& d = scene_.types().get(type);
  const Vec2i o = scene_.sim().footprintOrigin(type, {static_cast<int32_t>(g.x), static_cast<int32_t>(g.y)});
  return {o.x * 256 + d.footW * 128, o.y * 256 + d.footH * 128};
}

bool Sidebar::validAt(int type, Vec2i centre) const {
  const Simulation& sim = scene_.sim();
  const Vec2i o = sim.footprintOrigin(type, centre);
  return sim.canPlace(type, o) && !sim.blocksRoad(type, o) && sim.inBuildRange(scene_.player(), type, o) &&
         sim.inPlayArea(scene_.player(), o.x + sim.types().get(type).footW / 2, o.y + sim.types().get(type).footH / 2);
}

std::vector<Vec2i> Sidebar::lineTiles(Vec2i a, Vec2i b) const {
  // Straight lines along X, Y or a diagonal, whichever is closest to the drag.
  std::vector<Vec2i> out;
  int dx = b.x - a.x, dy = b.y - a.y;
  const int n = std::max(std::abs(dx), std::abs(dy));
  if (std::abs(dx) > 2 * std::abs(dy)) dy = 0;
  else if (std::abs(dy) > 2 * std::abs(dx)) dx = 0;
  else {
    const int m = std::max(std::abs(dx), std::abs(dy));
    dx = dx < 0 ? -m : m;
    dy = dy < 0 ? -m : m;
  }
  for (int i = 0; i <= n && i < 64; ++i) {
    const int x = a.x + (n ? dx * i / n : 0), y = a.y + (n ? dy * i / n : 0);
    if (out.empty() || out.back() != Vec2i{x, y}) out.push_back({x, y});
  }
  return out;
}

bool Sidebar::placeAt(Vec2i g) {
  if (placeType_ < 0) return false;
  const UnitTypeDef& d = scene_.types().get(placeType_);
  const Vec2i c = snappedCentre(placeType_, {static_cast<float>(g.x), static_cast<float>(g.y)});
  if (!validAt(placeType_, c)) {
    scene_.showStatus("Can't build there", 2);
    return false;
  }
  Command cmd;
  cmd.type = d.category == UnitCategory::Fortification ? CommandType::PlaceWalls : CommandType::PlaceBuilding;
  cmd.player = scene_.player();
  cmd.unitType = static_cast<uint16_t>(placeType_);
  cmd.target = c;
  if (cmd.type == CommandType::PlaceWalls) cmd.spawns = {{0, 0, c, 0, -1}};
  scene_.issue(std::move(cmd));
  if (d.category != UnitCategory::Fortification) placeType_ = -1;
  return true;
}

bool Sidebar::onEvent(const SDL_Event& e, bool uiMouse) {
  if (!busy()) return false;
  const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN, up = e.type == SDL_EVENT_MOUSE_BUTTON_UP;
  if ((down || up) && uiMouse) return false;
  if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) {
    cancel();
    return true;
  }
  if (down && e.button.button == SDL_BUTTON_RIGHT) {
    cancel();
    return true;
  }
  if (supportPower_ >= 0) return supportEvent(e);
  const Vec2f g = scene_.groundAt(scene_.mouse());
  if (sellMode_) {
    if (down && e.button.button == SDL_BUTTON_LEFT) {
      const Entity hit = scene_.pickUnit(scene_.mouse(), false);
      Registry& reg = scene_.sim().registry();
      if (hit.valid() && reg.has<CStructure>(hit) && reg.get<CUnit>(hit).owner == scene_.player()) {
        Command s;
        s.type = CommandType::Sell;
        s.units = {hit};
        scene_.issue(std::move(s));
      }
      return true;
    }
    return false;
  }
  const UnitTypeDef& d = scene_.types().get(placeType_);
  if (d.category == UnitCategory::Fortification) {
    // Drag out a line of fortifications; each tile is bought as it is placed.
    if (down && e.button.button == SDL_BUTTON_LEFT) {
      dragging_ = true;
      dragFrom_ = {static_cast<int32_t>(g.x) >> LEPTON_SHIFT, static_cast<int32_t>(g.y) >> LEPTON_SHIFT};
      return true;
    }
    if (up && e.button.button == SDL_BUTTON_LEFT && dragging_) {
      dragging_ = false;
      const Vec2i to{static_cast<int32_t>(g.x) >> LEPTON_SHIFT, static_cast<int32_t>(g.y) >> LEPTON_SHIFT};
      Command cmd;
      cmd.type = CommandType::PlaceWalls;
      cmd.player = scene_.player();
      cmd.unitType = static_cast<uint16_t>(placeType_);
      for (const Vec2i& t : lineTiles(dragFrom_, to)) cmd.spawns.push_back({0, 0, {t.x * 256 + 128, t.y * 256 + 128}, 0, -1});
      scene_.issue(std::move(cmd));
      return true;
    }
    return down || up;
  }
  if (down && e.button.button == SDL_BUTTON_LEFT) {
    placeAt({static_cast<int32_t>(g.x), static_cast<int32_t>(g.y)});
    return true;
  }
  return false;
}

void Sidebar::renderWorld(SpriteRenderer& r) {
  if (supportPower_ >= 0 && !ImGui::GetIO().WantCaptureMouse) renderSupport(r);
  if (placeType_ < 0 || ImGui::GetIO().WantCaptureMouse) return;
  if (scene_.is3D() != r.in3D()) return;  // 3D: laid on the ground in the 3D pass
  const bool threeD = r.in3D();
  auto ground = [&](float gx, float gy) {
    gx = std::clamp(gx, 0.0f, scene_.map().widthLeptons() - 1.0f);
    gy = std::clamp(gy, 0.0f, scene_.map().heightLeptons() - 1.0f);
    return scene_.map().heightAt(gx, gy) / HEIGHT_UNITS_PER_TILE + 0.03f;
  };
  const UnitTypeDef& d = scene_.types().get(placeType_);
  const Vec2f g = scene_.groundAt(scene_.mouse());
  std::vector<Vec2i> centres;
  if (d.category == UnitCategory::Fortification && dragging_) {
    const Vec2i to{static_cast<int32_t>(g.x) >> LEPTON_SHIFT, static_cast<int32_t>(g.y) >> LEPTON_SHIFT};
    for (const Vec2i& t : lineTiles(dragFrom_, to)) centres.push_back({t.x * 256 + 128, t.y * 256 + 128});
  } else {
    centres.push_back(snappedCentre(placeType_, g));
  }
  const UnitArt& art = scene_.unitArt(placeType_);
  int32_t cost = 0;
  for (const Vec2i& c : centres) {
    const bool ok = validAt(placeType_, c);
    cost += d.cost;
    // Footprint tiles, green or red.
    const Vec2i o = scene_.sim().footprintOrigin(placeType_, c);
    for (int y = o.y; y < o.y + d.footH; ++y)
      for (int x = o.x; x < o.x + d.footW; ++x) {
        const bool tileOk = scene_.map().buildable(x, y);
        const uint32_t tileTint = (ok && tileOk) ? ui::uiGood(170) : ui::uiBad(190);
        if (threeD) {
          r.decal(scene_.art().moveMarker, x * 256.0f + 128, y * 256.0f + 128, tileTint, kWhite, 2, ground);
          continue;
        }
        const Vec2f s = scene_.groundToScreenWorld(x * 256.0f + 128, y * 256.0f + 128);
        r.sprite(scene_.art().moveMarker, s.x, s.y, kWhite, tileTint);
      }
    if (threeD) {
      scene_.ghost(art.body.frame(0, 0), static_cast<float>(c.x), static_cast<float>(c.y), scene_.teamColor(scene_.player()),
                   ok ? rgba8(255, 255, 255, 150) : rgba8(255, 120, 100, 120));
      if (art.hasTurret)
        scene_.ghost(art.turret.frame(4, 0), static_cast<float>(c.x), static_cast<float>(c.y), scene_.teamColor(scene_.player()),
                     rgba8(255, 255, 255, 150));
      continue;
    }
    const Vec2f s = scene_.groundToScreenWorld(static_cast<float>(c.x), static_cast<float>(c.y));
    r.sprite(art.body.frame(0, 0), s.x, s.y, scene_.teamColor(scene_.player()),
             ok ? rgba8(255, 255, 255, 150) : rgba8(255, 120, 100, 120));
    if (art.hasTurret) r.sprite(art.turret.frame(4, 0), s.x, s.y, scene_.teamColor(scene_.player()), rgba8(255, 255, 255, 150));
  }
  (void)cost;
}

// ---------------------------------------------------------------------------
// Minimap
// ---------------------------------------------------------------------------
void Sidebar::rebuildMinimap() {
  const Map& m = scene_.map();
  const int W = m.width(), H = m.height();
  // The map is a diamond on screen; so is the minimap.
  const int mw = minimapW_, mh = minimapH_;
  if (static_cast<int>(terrainColors_.size()) != mw * mh || terrainRevision_ != m.revision()) {
    terrainColors_.assign(static_cast<size_t>(mw) * mh, 0xFF000000u);
    for (int py = 0; py < mh; ++py)
      for (int px = 0; px < mw; ++px) {
        const float sx = (px + 0.5f) / mw * (W + H) - H, sy = (py + 0.5f) / mh * (W + H);
        const int tx = static_cast<int>(std::floor((sx + sy) * 0.5f)), ty = static_cast<int>(std::floor((sy - sx) * 0.5f));
        if (!m.inBounds(tx, ty)) continue;
        const TileInfo& t = m.info(tx, ty);
        uint32_t c;
        if (t.waterDepth > 0) c = m.iced(tx, ty) ? rgba8(190, 202, 210) : t.waterDepth > 20 ? rgba8(28, 44, 50) : rgba8(54, 70, 62);
        else {
          c = kLayerColor[static_cast<int>(m.dominantLayer(tx * SPLAT_PER_TILE, ty * SPLAT_PER_TILE))];
          // Light from the upper left, like the terrain.
          const int dh = m.corner(tx, ty) - m.corner(tx + 1, ty + 1);
          c = shade(c, std::clamp(1.0f + dh * 0.01f, 0.7f, 1.3f));
          if (m.oil(tx, ty)) c = shade(c, 0.35f);
        }
        terrainColors_[static_cast<size_t>(py) * mw + px] = c | 0xFF000000u;
      }
    terrainRevision_ = m.revision();
  }
  minimapPixels_ = terrainColors_;
  // A mission's play area: the rest of the map dimmed (9.9).
  if (scene_.sim().playAreaLimited(scene_.player())) {
    const TileRect pa = scene_.sim().playArea(scene_.player());
    for (int py = 0; py < mh; ++py)
      for (int px = 0; px < mw; ++px) {
        const float sx = (px + 0.5f) / mw * (W + H) - H, sy = (py + 0.5f) / mh * (W + H);
        const int tx = static_cast<int>(std::floor((sx + sy) * 0.5f)), ty = static_cast<int>(std::floor((sy - sx) * 0.5f));
        if (!pa.contains(tx, ty)) {
          uint32_t& c = minimapPixels_[static_cast<size_t>(py) * mw + px];
          c = shade(c, 0.38f) | 0xFF000000u;
        }
      }
  }
  // Intel (9.3): the ground is all known; the enemy only where our side sees it.
  const bool fog = scene_.fogEnabled();
  auto toPixel = [&](int32_t lx, int32_t ly, int& px, int& py) {
    const float tx = lx / 256.0f, ty = ly / 256.0f;
    px = static_cast<int>((tx - ty + H) / (W + H) * mw);
    py = static_cast<int>((tx + ty) / (W + H) * mh);
    return px >= 0 && py >= 0 && px < mw && py < mh;
  };
  // Units and structures.
  Registry& reg = scene_.sim().registry();
  const uint8_t me = scene_.player();
  auto& units = reg.pool<CUnit>();
  for (size_t i = 0; i < units.size(); ++i) {
    const uint32_t e = units.entities()[i];
    const CUnit& u = units.data()[i];
    const CPosition& p = reg.pool<CPosition>().get(e);
    const bool mine = scene_.sim().allied(u.owner, me);
    const UnitTypeDef& d = scene_.types().get(u.type);
    if (fog && !mine &&
        (d.isStructure() ? !scene_.structureKnown(e) : !scene_.sim().unitVisibleTo(me, e)))
      continue;
    if (d.category == UnitCategory::Fortification) continue;
    int px, py;
    if (!toPixel(p.x, p.y, px, py)) continue;
    const uint32_t c = scene_.teamColor(u.owner) | 0xFF000000u;
    const int r = d.isStructure() ? std::max(1, d.footW * mw / (W + H)) : miniZoom_ / 2;
    for (int y = py - r; y <= py + r; ++y)
      for (int x = px - r; x <= px + r; ++x)
        if (x >= 0 && y >= 0 && x < mw && y < mh) minimapPixels_[static_cast<size_t>(y) * mw + x] = d.isStructure() ? shade(c, 1.2f) : c;
  }
  // Logistics points: gold, or the colour of the side whose office stands there (if we know of it).
  for (size_t i = 0; i < m.supplyPoints.size(); ++i) {
    int px, py;
    if (!toPixel(m.supplyPoints[i].x * 256 + 128, m.supplyPoints[i].y * 256 + 128, px, py)) continue;
    const Entity depot = scene_.sim().officeOn(static_cast<int>(i));
    const bool known = depot.valid() && scene_.structureKnown(depot.index);
    const uint32_t c = known ? scene_.teamColor(reg.get<CUnit>(depot).owner) | 0xFF000000u : rgba8(236, 206, 96);
    const int r = std::max(1, miniZoom_);
    for (int y = py - r; y <= py + r; ++y)
      for (int x = px - r; x <= px + r; ++x)
        if (x >= 0 && y >= 0 && x < mw && y < mh && (std::abs(x - px) == r || std::abs(y - py) == r))
          minimapPixels_[static_cast<size_t>(y) * mw + x] = c;
  }
  // Mission markers and the places of open objectives: a ring each.
  {
    const ScenarioScript& script = scene_.sim().script();
    auto ring = [&](int area, uint32_t c) {
      if (area < 0 || area >= static_cast<int>(script.areas.size())) return;
      const ScriptArea& a = script.areas[static_cast<size_t>(area)];
      int px, py;
      if (!toPixel((a.x0 + a.x1 + 1) * 128, (a.y0 + a.y1 + 1) * 128, px, py)) return;
      const int r = std::max(2, miniZoom_ * 2);
      for (int y = py - r; y <= py + r; ++y)
        for (int x = px - r; x <= px + r; ++x) {
          const int d = (x - px) * (x - px) + (y - py) * (y - py);
          if (x >= 0 && y >= 0 && x < mw && y < mh && d <= r * r && d >= (r - 1) * (r - 1)) minimapPixels_[static_cast<size_t>(y) * mw + x] = c;
        }
    };
    for (const Objective& o : scene_.sim().objectives())
      if (o.state == 0 && (o.player == ANY_PLAYER || scene_.sim().allied(o.player, me))) ring(o.area, rgba8(240, 206, 96));
    for (const MissionMarker& mk : scene_.sim().markers())
      if (mk.player == ANY_PLAYER || mk.player == me)
        ring(mk.area, mk.kind == 1 ? rgba8(236, 84, 64) : mk.kind == 2 ? rgba8(150, 190, 230) : rgba8(240, 206, 96));
  }
  if (minimap_.width() != mw || minimap_.height() != mh) minimap_.allocate(mw, mh, {true, false, false});
  minimap_.update(0, 0, mw, mh, minimapPixels_.data());
}

void Sidebar::drawMinimap(float width) {
  const Map& m = scene_.map();
  const int W = m.width(), H = m.height();
  const int mw = static_cast<int>(width), mh = static_cast<int>(width * 0.5f);
  // The texture has more pixels when zoomed in, so units stay sharp.
  const int tw = mw * miniZoom_, th = mh * miniZoom_;
  if (tw != minimapW_ || th != minimapH_) {
    minimapW_ = tw;
    minimapH_ = th;
    terrainColors_.clear();
    minimapTimer_ = 0;
  }
  if (minimapTimer_ <= 0) {
    rebuildMinimap();
    minimapTimer_ = 0.25f;
  }
  // Zoomed in, the minimap shows the part of the map around the camera.
  const float span = 1.0f / static_cast<float>(miniZoom_);
  auto norm = [&](Vec2f l) {
    const float tx = l.x / 256.0f, ty = l.y / 256.0f;
    return ImVec2((tx - ty + H) / (W + H), (tx + ty) / (W + H));
  };
  const float vw = static_cast<float>(scene_.app().pixelWidth()) - kWidth, vh = static_cast<float>(scene_.app().pixelHeight());
  const ImVec2 camN = norm(scene_.groundAt({vw * 0.5f, vh * 0.5f}));
  const float u0 = std::clamp(camN.x - span * 0.5f, 0.0f, 1.0f - span), v0 = std::clamp(camN.y - span * 0.5f, 0.0f, 1.0f - span);

  const ImVec2 p0 = ImGui::GetCursorScreenPos();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(p0, ImVec2(p0.x + mw, p0.y + mh), IM_COL32(6, 8, 10, 255), 3.0f);
  dl->AddImage(ImTextureRef(static_cast<ImTextureID>(minimap_.id())), p0, ImVec2(p0.x + mw, p0.y + mh), ImVec2(u0, v0),
               ImVec2(u0 + span, v0 + span));
  auto toMini = [&](Vec2f l) {
    const ImVec2 n = norm(l);
    return ImVec2(p0.x + (n.x - u0) / span * mw, p0.y + (n.y - v0) / span * mh);
  };
  const ImVec2 a = toMini(scene_.groundAt({0, 0})), b = toMini(scene_.groundAt({vw, 0}));
  const ImVec2 c = toMini(scene_.groundAt({vw, vh})), d = toMini(scene_.groundAt({0, vh}));
  dl->PushClipRect(p0, ImVec2(p0.x + mw, p0.y + mh), true);
  dl->AddQuad(a, b, c, d, IM_COL32(240, 230, 190, 220), 1.0f);
  // Where we are under attack (9.15): red rings closing in, for ten seconds.
  for (const auto& [at, age] : scene_.recentAlerts()) {
    if (age > 10.0f) continue;
    const ImVec2 m = toMini(at);
    const float k = std::fmod(age, 1.25f) / 1.25f;
    dl->AddCircle(m, 4.0f + (1.0f - k) * 14.0f, IM_COL32(240, 70, 50, static_cast<int>(230 * (1.0f - age / 10.0f))), 0, 2.0f);
    dl->AddCircleFilled(m, 2.5f, IM_COL32(255, 90, 60, 230));
  }
  dl->PopClipRect();
  dl->AddRect(ImVec2(p0.x - 1, p0.y - 1), ImVec2(p0.x + mw + 1, p0.y + mh + 1), IM_COL32(255, 255, 255, 40), 3.0f);

  ImGui::InvisibleButton("##minimap", ImVec2(static_cast<float>(mw), static_cast<float>(mh)),
                         ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
  ui::glowIfHighlighted("minimap");
  const bool hovered = ImGui::IsItemHovered();
  auto groundUnderMouse = [&]() {
    const ImVec2 mp = ImGui::GetIO().MousePos;
    const float nu = u0 + (mp.x - p0.x) / mw * span, nv = v0 + (mp.y - p0.y) / mh * span;
    const float sx = nu * (W + H) - H, sy = nv * (W + H);
    return Vec2i{static_cast<int32_t>((sx + sy) * 0.5f * 256), static_cast<int32_t>((sy - sx) * 0.5f * 256)};
  };
  if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) scene_.centerOn(groundUnderMouse());
  if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
    // Right-click on the minimap: send the selection there.
    Vec2i g = groundUnderMouse();
    g.x = std::clamp(g.x, 0, m.widthLeptons() - 1);
    g.y = std::clamp(g.y, 0, m.heightLeptons() - 1);
    scene_.orderMove(g, CommandType::Move);
  }
  if (hovered && ImGui::GetIO().MouseWheel != 0)
    miniZoom_ = std::clamp(ImGui::GetIO().MouseWheel > 0 ? miniZoom_ * 2 : miniZoom_ / 2, 1, 8);
  if (hovered) ImGui::SetTooltip("Click or drag: look there. Right-click: send the selection there. Wheel or +/-: zoom.");
  // Zoom buttons in the top-right corner of the minimap.
  const ImVec2 after = ImGui::GetCursorScreenPos();
  ImGui::SetCursorScreenPos(ImVec2(p0.x + mw - 46, p0.y + 2));
  if (ImGui::SmallButton("-##mz")) miniZoom_ = std::max(1, miniZoom_ / 2);
  ImGui::SameLine(0, 2);
  if (ImGui::SmallButton("+##mz")) miniZoom_ = std::min(8, miniZoom_ * 2);
  ImGui::SetCursorScreenPos(ImVec2(p0.x + 3, p0.y + 2));
  ImGui::TextColored(ImVec4(0.9f, 0.85f, 0.6f, 0.8f), "%dx", miniZoom_);
  ImGui::SetCursorScreenPos(after);
  ImGui::Dummy(ImVec2(0, 0));  // the window's contents end here (ImGui asks for an item after SetCursorScreenPos)
}

// ---------------------------------------------------------------------------
// Production
// ---------------------------------------------------------------------------
void Sidebar::drawProduction(float width) {
  Simulation& sim = scene_.sim();
  const uint8_t me = scene_.player();
  const PlayerState& ps = sim.playerState(me);
  const std::string& faction = scene_.players()[me].faction;
  // Tabs: big plates with a pictogram each (a fifth for call-ins, when the side has any).
  const int tabs = hasSupportTab() ? 5 : 4;
  if (tab_ >= tabs) tab_ = 0;
  const float tw = (width - 2 * (tabs - 1) - 0.5f) / tabs;
  const ui::Picto pictos[5] = {ui::Picto::Building, ui::Picto::Defence, ui::Picto::Infantry, ui::Picto::Vehicle, ui::Picto::Plane};
  for (int i = 0; i < tabs; ++i) {
    if (i) ImGui::SameLine(0, 2);
    // Flash a tab whose structure is ready to place.
    const bool ready = (i == 0 && ps.queues[0].ready) || (i == 1 && ps.queues[1].ready);
    if (ui::iconTab(kTabNames[i], pictos[i], kTabNames[i], ImVec2(tw, 50 * ui::layout()), tab_ == i, ready && tab_ != i)) tab_ = i;
    ui::glowIfHighlighted((std::string("tab.") + kTabIds[i]).c_str());
  }
  ImGui::Dummy(ImVec2(0, 2));
  if (tab_ == 4) {
    drawSupport(width, std::max(60.0f, ImGui::GetContentRegionAvail().y - 4));
    return;
  }
  // Which types belong on this tab, under their group headings.
  std::vector<int> items;
  std::vector<std::string> groups;
  const auto& types = scene_.types();
  for (int t = 0; t < static_cast<int>(types.size()); ++t) {
    const UnitTypeDef& d = types.get(t);
    if (d.builtAt.empty() || d.hidden || d.faction != faction) continue;
    const int tab = d.category == UnitCategory::Building ? 0
                    : (d.category == UnitCategory::Defense || d.category == UnitCategory::Fortification) ? 1
                    : d.category == UnitCategory::Infantry ? 2 : 3;
    if (tab != tab_) continue;
    if (sim.buildLocked(me, t)) continue;  // a tutorial hasn't got this far yet
    items.push_back(t);
    if (std::find(groups.begin(), groups.end(), d.group) == groups.end()) groups.push_back(d.group);
  }
  const float ch = 78.0f * ui::layout();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const SpriteRenderer& r = scene_.renderer();
  ImGui::BeginChild("##cameos", ImVec2(width, std::max(60.0f, ImGui::GetContentRegionAvail().y - 4)), false);
  // 9.22: three cards to a row, sharing the width left beside the scrollbar.
  const float cw = (std::min(width, ImGui::GetContentRegionAvail().x) - 8) / 3.0f;
  dl = ImGui::GetWindowDrawList();
  hoveredType_ = -1;
  for (const std::string& group : groups) {
    if (!group.empty()) {
      ui::sectionTitle(dl, ImGui::GetCursorScreenPos(), width - 2, group.c_str());
      ImGui::Dummy(ImVec2(width - 2, ImGui::GetTextLineHeight() + 6));
    }
    int column = 0;
    for (const int t : items) {
      const UnitTypeDef& d = types.get(t);
      if (d.group != group) continue;
      const ProductionQueue& q = ps.queues[static_cast<size_t>(queueFor(d.category))];
      const int queued = static_cast<int>(std::count(q.items.begin(), q.items.end(), t));
      const bool front = !q.items.empty() && q.items.front() == t;
      const bool isFort = d.category == UnitCategory::Fortification;
      const bool available = sim.canProduce(me, t);
      // Another structure in this line is being built or waits: this one can't start.
      const bool lineBusy = d.isStructure() && !isFort && !q.items.empty() && !front;

      if (column++ % 3) ImGui::SameLine(0, 4);
      ImGui::PushID(t);
      const ImVec2 p0 = ImGui::GetCursorScreenPos();
      ImGui::InvisibleButton("##cameo", ImVec2(cw - 2, ch), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
      ui::glowIfHighlighted(("build:" + d.id).c_str());
      const bool hovered = ImGui::IsItemHovered();
      if (hovered) hoveredType_ = t;
      const ImVec2 p1(p0.x + cw - 2, p0.y + ch);
      // 9.22: a dark card, lighter under the mouse, the picture on a soft gradient.
      dl->AddRectFilledMultiColor(p0, p1, hovered && available ? IM_COL32(64, 72, 78, 255) : IM_COL32(40, 45, 50, 255),
                                  hovered && available ? IM_COL32(64, 72, 78, 255) : IM_COL32(40, 45, 50, 255), IM_COL32(18, 20, 23, 255),
                                  IM_COL32(18, 20, 23, 255));
      dl->AddRect(p0, p1, hovered && available ? IM_COL32(255, 255, 255, 70) : IM_COL32(255, 255, 255, 24), 3.0f);
      drawIcon(dl, r, scene_.unitArt(t), ImVec2(p0.x + 4, p0.y + 4), ImVec2(cw - 10, ch - 20),
               available && !lineBusy ? IM_COL32_WHITE : IM_COL32(100, 100, 96, 190));
      // Name strip and price tag.
      // A name too long for the plate goes on two lines.
      float stripTop = p1.y - 18;
      {
        const float room = cw - 14;
        const char* name = d.name.c_str();
        const char* brk = nullptr;
        if (ImGui::CalcTextSize(name).x > room)
          for (const char* c = name; *c; ++c)
            if (*c == ' ' && ImGui::CalcTextSize(name, c).x <= room) brk = c;
        const ImU32 col = available ? ui::kStencil : ui::kStencilDim;
        if (brk) {
          stripTop = p1.y - 31;
          dl->AddRectFilled(ImVec2(p0.x + 1, stripTop), ImVec2(p1.x - 1, p1.y - 1), IM_COL32(8, 10, 12, 200));
          dl->AddText(ImVec2(p0.x + 6, stripTop + 1), col, name, brk);
          dl->AddText(ImVec2(p0.x + 6, p1.y - 17), col, brk + 1);
        } else {
          dl->AddRectFilled(ImVec2(p0.x + 1, stripTop), ImVec2(p1.x - 1, p1.y - 1), IM_COL32(8, 10, 12, 200));
          dl->AddText(ImVec2(p0.x + 6, p1.y - 17), col, name);
        }
      }
      char cost[16];
      std::snprintf(cost, sizeof cost, "$%d", d.cost);
      const float cwid = ImGui::CalcTextSize(cost).x;
      dl->AddRectFilled(ImVec2(p1.x - cwid - 9, p0.y + 3), ImVec2(p1.x - 3, p0.y + 18), IM_COL32(8, 10, 12, 190), 3.0f);
      dl->AddText(ImVec2(p1.x - cwid - 6, p0.y + 3), ui::kBrass, cost);
      // Progress: a dark veil that lifts as the work proceeds.
      if (front && !q.ready) {
        const float frac = std::clamp(static_cast<float>(q.progress) / std::max(1, d.buildTime), 0.0f, 1.0f);
        dl->AddRectFilled(ImVec2(p0.x + 3, p0.y + 3), ImVec2(p1.x - 3, p0.y + 3 + (ch - 22) * (1.0f - frac)), IM_COL32(0, 0, 0, 150));
        dl->AddRectFilled(ImVec2(p0.x + 3, p1.y - 20), ImVec2(p0.x + 3 + (cw - 8) * frac, p1.y - 18), ui::kBrass);
      }
      if (front && q.ready) {
        const bool blink = static_cast<int>(ImGui::GetTime() * 3) % 2;
        dl->AddRect(p0, p1, blink ? ui::kGood : IM_COL32(60, 120, 50, 255), 2.0f, 0, 2.0f);
        dl->AddText(ImVec2(p0.x + 6, p0.y + 4), ui::kGood, "READY");
      }
      if (queued > 1 || (queued == 1 && !d.isStructure())) {
        char n[16];
        std::snprintf(n, sizeof n, "%d", queued);
        dl->AddRectFilled(ImVec2(p0.x + 3, p0.y + 3), ImVec2(p0.x + 10 + ImGui::CalcTextSize(n).x, p0.y + 18), IM_COL32(120, 30, 20, 220), 2.0f);
        dl->AddText(ImVec2(p0.x + 6, p0.y + 3), IM_COL32(255, 255, 255, 255), n);
      }
      if (placeType_ == t) dl->AddRect(p0, p1, ui::kBrass, 2.0f, 0, 2.0f);
      // So many for each construction yard: how many stand, of how many allowed.
      const int32_t room = sim.roomFor(me, t);
      if (d.perYard > 0) {
        int have = 0, yards = 0;
        for (uint32_t e : scene_.sim().registry().pool<CStructure>().entities()) {
          const CUnit& su = scene_.sim().registry().pool<CUnit>().get(e);
          if (su.owner != me) continue;
          have += su.type == t;
          yards += types.get(su.type).role == "yard";
        }
        char n[24];
        std::snprintf(n, sizeof n, "%d/%d", have, d.perYard * yards);
        const float nw = ImGui::CalcTextSize(n).x;
        dl->AddRectFilled(ImVec2(p0.x + 3, stripTop - 16), ImVec2(p0.x + 9 + nw, stripTop - 1), IM_COL32(16, 16, 12, 190), 2.0f);
        dl->AddText(ImVec2(p0.x + 6, stripTop - 16), room > 0 ? ui::kStencil : ui::kBrass, n);
      }

      // Clicks.
      if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && available) {
        if (isFort) {
          startPlacing(t);
        } else if (front && q.ready) {
          startPlacing(t);
        } else if (!lineBusy) {
          Command c;
          c.type = CommandType::Produce;
          c.player = me;
          c.unitType = static_cast<uint16_t>(t);
          c.amount = ImGui::GetIO().KeyShift ? 5 : 1;
          scene_.issue(std::move(c));
        }
      }
      if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && queued > 0) {
        Command c;
        c.type = CommandType::Produce;
        c.player = me;
        c.unitType = static_cast<uint16_t>(t);
        c.amount = ImGui::GetIO().KeyShift ? -5 : -1;
        scene_.issue(std::move(c));
        if (placeType_ == t) cancel();
      }
      if (hovered) {
        ImGui::BeginTooltip();
        ImGui::Text("%s  -  $%d", d.name.c_str(), d.cost);
        if (!d.description.empty()) {
          ImGui::PushTextWrapPos(280);
          ImGui::TextDisabled("%s", d.description.c_str());
          ImGui::PopTextWrapPos();
        }
        if (d.isStructure() && d.power) ImGui::Text(d.power > 0 ? "Power +%d" : "Power %d", d.power);
        if (d.isStructure() && d.income) ImGui::Text("Income +%d a minute", d.income);
        if (d.auraFireRate) ImGui::Text("Friends within %d tiles fire %d%% faster", d.auraRadius / 256, d.auraFireRate);
        if (d.perYard) ImGui::Text("%d for each Construction Yard", d.perYard);
        if (d.capacity) ImGui::Text("Brings %d supplies a trip", d.capacity);
        {
          // Further buildings of the kind that does the work speed the line up.
          const int32_t halves = sim.lineSpeed(me, t);
          if (halves > 2) ImGui::TextColored(ImVec4(0.75f, 0.9f, 0.6f, 1), "Line working at %d.%dx speed", halves / 2, halves % 2 ? 5 : 0);
          const std::string& r = d.role;
          if (d.isStructure() && (r == "barracks" || r == "factory" || r == "yard" || r == "post" || r == "warehouse"))
            ImGui::TextDisabled("Each further one speeds up what it builds\nby half (three times as fast with five).");
        }
        if (!d.isStructure()) ImGui::Text("%d hp, %s", d.maxHealth, d.infantry() ? "infantry" : "vehicle");
        for (int w : d.weapons) ImGui::BulletText("%s", scene_.weapons().get(w).name.c_str());
        if (d.cover) ImGui::Text("Infantry inside take %d%% less damage", d.cover);
        if (d.coverAround) ImGui::Text("Infantry beside it take %d%% less damage", d.coverAround);
        if (d.garrison) ImGui::Text("Holds %d infantry", d.garrison);
        if (!available && room <= 0) {
          ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "As many as your Construction Yards allow.");
          ImGui::BulletText("Deploy another Construction Yard for more");
        } else if (!available) {
          ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "Needs:");
          for (int need : d.prereqs) ImGui::BulletText("%s", types.get(need).name.c_str());
          if (d.builtAt == "barracks") ImGui::BulletText("a Barracks");
          if (d.builtAt == "factory") ImGui::BulletText("a Tank Works");
          if (d.builtAt == "post") ImGui::BulletText("a Post Office");
          if (d.builtAt == "warehouse") ImGui::BulletText("a Logistics Warehouse");
          if (d.builtAt == "yard") ImGui::BulletText("a Construction Yard");
        }
        ImGui::TextDisabled(isFort ? "Click, then drag a line on the map. Right-click cancels."
                                   : d.isStructure() ? "Click to build; click again when ready to place it."
                                                     : "Click to train (Shift: 5). Right-click to cancel.");
        ImGui::TextDisabled("K: this unit in the encyclopedia");
        ImGui::EndTooltip();
      }
      ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 2));
  }
  if (items.empty()) ImGui::TextDisabled("  Nothing to build here.");
  ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// Orders for the selection
// ---------------------------------------------------------------------------
void Sidebar::drawOrders(float width) {
  Simulation& sim = scene_.sim();
  Registry& reg = sim.registry();
  scene_.pruneSelection();
  auto& sel = scene_.selection();
  std::vector<Entity> movers, deployers, producers, own;
  for (Entity e : sel) {
    const CUnit& u = reg.get<CUnit>(e);
    const UnitTypeDef& d = scene_.types().get(u.type);
    if (u.owner == scene_.player()) own.push_back(e);
    if (d.speed > 0) movers.push_back(e);
    if (d.deploysTo >= 0) deployers.push_back(e);
    if (reg.has<CProducer>(e)) producers.push_back(e);
  }
  // 9.22: a command bar across the bottom of the screen, two rows - stance and formation, then the special orders
  // and the abilities - each row a run of equal buttons with a gap between the groups.
  const float gap = 14.0f, bh = 28 * ui::layout();
  const float bw = (width - 7 * 4 - gap) / 8.0f;         // row 1: 3 stances + 5 formations
  const float bw2 = (width - 10 * 4 - gap) / 11.0f;      // row 2: 7 special orders + 4 abilities
  // Stance.
  int common = -1;
  for (Entity e : sel) {
    const int s = static_cast<int>(reg.get<CUnit>(e).stance);
    common = common == -1 ? s : (common == s ? s : -2);
  }
  for (int s = 0; s < 3; ++s) {
    if (s) ImGui::SameLine(0, 4);
    const bool stanceClicked = ui::iconButton(kStanceNames[s], kStancePictos[s], kStanceNames[s], ImVec2(bw, bh), common == s, false, !sel.empty());
    ui::glowIfHighlighted((std::string("order.stance.") + kStanceNames[s]).c_str());
    if (stanceClicked) {
      Command c;
      c.type = CommandType::SetStance;
      c.units = sel;
      c.stance = static_cast<Stance>(s);
      scene_.issue(std::move(c));
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", kStanceTips[s]);
  }
  // Formation: the shape the selected units stand and march in. Picking one
  // re-forms them at once (9.5).
  const int shape = scene_.selectionShape();
  const float fw = bw;
  for (int f = 0; f < 5; ++f) {
    ImGui::SameLine(0, f ? 4.0f : gap);
    const bool formClicked = ui::iconButton(kFormationNames[f], kFormationPictos[f], kFormationNames[f], ImVec2(fw, bh), shape == f, false, shape >= 0);
    ui::glowIfHighlighted((std::string("order.formation.") + kFormationNames[f]).c_str());
    if (formClicked) scene_.setFormation(static_cast<Formation>(f));
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
      ImGui::SetTooltip("%s\nRight-drag on the ground to set where the front is, how wide and facing which way. Z: next formation.",
                        kFormationTips[f]);
  }
  // Special orders.
  const bool deployClicked = ui::iconButton("deploy", ui::Picto::Deploy, "Deploy", ImVec2(bw2, bh), false, false, !deployers.empty());
  ui::glowIfHighlighted("order.deploy");
  if (deployClicked) {
    Command c;
    c.type = CommandType::Deploy;
    c.units = deployers;
    scene_.issue(std::move(c));
  }
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("Unfold a construction truck into a Construction Yard (Ctrl+D).");
  ImGui::SameLine(0, 4);
  const bool evacuateClicked = ui::iconButton("evacuate", ui::Picto::Evacuate, "Evacuate", ImVec2(bw2, bh), false, false, scene_.selectionCanEvacuate());
  ui::glowIfHighlighted("order.evacuate");
  if (evacuateClicked)
    scene_.evacuateSelection();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("Men in trenches stay dug in until evacuated; men in buildings come out too (E).");
  ImGui::SameLine(0, 4);
  const bool canFire = scene_.selectionCanFire();
  const bool fireClicked = ui::iconButton("fireground", ui::Picto::Target, "Fire here", ImVec2(bw2, bh), scene_.attackGroundMode(), false, canFire);
  ui::glowIfHighlighted("order.fireground");
  if (fireClicked) scene_.startAttackGround();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("Fire at a point, seen or not: a wood, a crossroads, a chip in the fog (V, then click). Guns keep "
                      "firing there until given another order.");
  ImGui::SameLine(0, 4);
  const bool sellClicked = ui::iconButton("sell", ui::Picto::Sell, sellMode_ ? "Selling" : "Sell", ImVec2(bw2, bh), sellMode_);
  ui::glowIfHighlighted("order.sell");
  if (sellClicked) {
    sellMode_ = !sellMode_;
    placeType_ = -1;
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click your structures to sell them for half their cost. Esc stops.");
  ImGui::SameLine(0, 4);
  const bool retreatClicked = ui::iconButton("retreat", ui::Picto::Retreat, "Retreat", ImVec2(bw2, bh), false, false, scene_.selectionCanFire());
  ui::glowIfHighlighted("order.retreat");
  if (retreatClicked) scene_.retreatSelection();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("Fall back to the nearest construction yard at a forced march, not stopping to fight (H).");
  ImGui::SameLine(0, 4);
  {
    // Lorries (9.26): infantry ride on long marches unless told to walk.
    const int lorries = scene_.selectionLorries();
    const bool lorryClicked = ui::iconButton("lorries", ui::Picto::Lorry, lorries == 0 ? "On foot" : "Lorries", ImVec2(bw2, bh),
                                             lorries == 1, false, lorries >= 0);
    ui::glowIfHighlighted("order.lorries");
    if (lorryClicked) scene_.toggleLorries();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
      ImGui::SetTooltip("Infantry climb into lorries for a long march with no enemy near (one for every ten men, three\n"
                        "times as fast, quicker on roads) and get down near the enemy, under fire or at the end.\n"
                        "Click to keep them on foot; again to let them ride (U).");
  }
  ImGui::SameLine(0, 4);
  const bool encyclopediaClicked = ui::iconButton("book", ui::Picto::Book, "Units", ImVec2(bw2, bh));
  ui::glowIfHighlighted("order.encyclopedia");
  if (encyclopediaClicked) scene_.openEncyclopedia(hoveredType_ >= 0 ? hoveredType_ : -1);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Every unit and building, with its weapons and numbers (K).");
  // Abilities of the selection (9.15): a button each, Alt+1..4.
  {
    const std::vector<int> list = scene_.selectionAbilities();
    const AbilityRegistry& abilities = scene_.types().abilities();
    for (size_t i = 0; i < static_cast<size_t>(kMaxAbilities); ++i) {
      ImGui::SameLine(0, i ? 4.0f : gap);
      const float aw = bw2;
      if (i >= list.size()) {
        ImGui::Dummy(ImVec2(aw, bh));
        continue;
      }
      const int ab = list[i];
      const AbilityDef& a = abilities.get(ab);
      // Ready in any of the selected that have it? Otherwise the soonest.
      int ready = 0, have = 0;
      int32_t soonest = INT32_MAX;
      for (Entity e : own) {
        if (!reg.alive(e)) continue;
        const int slot = scene_.types().abilitySlot(reg.get<CUnit>(e).type, ab);
        if (slot < 0) continue;
        ++have;
        if (sim.abilityReady(e.index, slot)) ++ready;
        else soonest = std::min(soonest, sim.abilityCooldown(e.index, slot));
      }
      std::string label = a.icon;
      if (!ready && soonest > 0 && soonest != INT32_MAX) label += " " + std::to_string(soonest / TICKS_PER_SECOND + 1) + "s";
      ImGui::PushID(static_cast<int>(100 + i));
      // 9.27: a label too long for its button is set smaller rather than spilling onto the next.
      const float fit = std::clamp((aw - 10.0f) / std::max(1.0f, ImGui::CalcTextSize(label.c_str()).x), 0.62f, 1.0f);
      bool clicked;
      {
        pioneer::ui::Sized smaller(fit);
        clicked = ui::plateButton("ability", label.c_str(), ImVec2(aw, bh), scene_.aimingAbility() == ab, false, ready > 0);
      }
      ui::glowIfHighlighted(("ability:" + a.id).c_str());
      if (clicked) scene_.useAbility(ab);
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::BeginTooltip();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(ui::kBrass), "%s  (Alt+%d)", a.name.c_str(), static_cast<int>(i + 1));
        ImGui::PushTextWrapPos(320);
        ImGui::TextUnformatted(a.description.c_str());
        ImGui::PopTextWrapPos();
        ImGui::TextDisabled("%d of %d ready; every %d s%s", ready, have, a.cooldown / TICKS_PER_SECOND,
                            a.cost > 0 ? (", $" + std::to_string(a.cost)).c_str() : "");
        ImGui::EndTooltip();
      }
      ImGui::PopID();
    }
  }
}

void Sidebar::update(float dt) {
  minimapTimer_ -= dt;
  // A structure that stopped being ready (cancelled, editor) ends placement.
  if (placeType_ >= 0) {
    const UnitTypeDef& d = scene_.types().get(placeType_);
    if (d.category != UnitCategory::Fortification) {
      const ProductionQueue& q = scene_.sim().playerState(scene_.player()).queues[static_cast<size_t>(queueFor(d.category))];
      if (!q.ready || q.items.empty() || q.items.front() != placeType_) placeType_ = -1;
    }
  }
}

void Sidebar::draw() {
  const ImGuiIO& io = ImGui::GetIO();
  supportTooltip();
  // The side we command sets the accent colour.
  ui::setFaction(scene_.types().factions().get(scene_.players()[scene_.player()].faction));
  ui::pushTheme();
  const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoScrollbar;
  // One floating glass panel: a window with no background of its own, the panel drawn under its contents.
  auto begin = [&](const char* id, ImVec2 pos, ImVec2 size, float pad = 8.0f) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin(id, nullptr, flags);
    ui::panel(ImGui::GetWindowDrawList(), pos, ImVec2(pos.x + size.x, pos.y + size.y), false, 6.0f);
  };
  auto end = [&]() {
    ImGui::End();
    ImGui::PopStyleVar(2);
  };
  const float L = ui::layout();  // 9.27: the panels grow with the text
  const float m = kMargin, W = panelW(), width = W - 16;
  const float x = io.DisplaySize.x - W - m;
  const uint8_t me = scene_.player();
  const PlayerState& ps = scene_.sim().playerState(me);

  // Supplies, income and power, top right.
  float y = m;
  {
    const float h = 58 * L;
    begin("##res", ImVec2(x, y), ImVec2(W, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ui::emblem(dl, ImVec2(a.x + 13 * L, a.y + 20 * L), 24 * L);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%d", ps.credits);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.7f, ImVec2(a.x + 32 * L, a.y - 1), ui::kStencil, buf);
    std::snprintf(buf, sizeof buf, "SUPPLY   +%d / min", ps.incomePerMinute);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.85f, ImVec2(a.x + 33 * L, a.y + 26 * L), ui::kStencilDim, buf);
    // Power: made and used on two thin bars.
    std::snprintf(buf, sizeof buf, "POWER %d / %d", ps.powerUsed, ps.powerMade);
    const float pw = ImGui::CalcTextSize(buf).x * 0.85f;
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.85f, ImVec2(a.x + width - pw, a.y + 4),
                ps.lowPower() ? ui::kBad : ui::kStencilDim, buf);
    const float made = static_cast<float>(std::max(1, ps.powerMade)), used = static_cast<float>(ps.powerUsed);
    const float gw = width * 0.40f, gx = a.x + width - gw, k = gw / std::max(made, used);
    dl->AddRectFilled(ImVec2(gx, a.y + 24 * L), ImVec2(gx + gw, a.y + 34 * L), IM_COL32(0, 0, 0, 110), 2.0f);
    dl->AddRectFilled(ImVec2(gx, a.y + 24 * L), ImVec2(gx + made * k, a.y + 28 * L), IM_COL32(110, 190, 90, 255), 1.0f);
    dl->AddRectFilled(ImVec2(gx, a.y + 30 * L), ImVec2(gx + used * k, a.y + 34 * L),
                      ps.lowPower() ? IM_COL32(230, 80, 60, 255) : ui::kBrass, 1.0f);
    ImGui::InvisibleButton("##economy", ImVec2(width, h - 16));
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Supplies, and steady income a minute (Post Offices, Logistics Warehouses, the Strategic Fuel Depot\n"
                        "and the Construction Yard). Convoys from logistics points pay in on top of that as they arrive.\n"
                        "Power used / made: short of power, everything takes twice as long to build.");
    end();
    y += h + 6;
  }
  // The minimap.
  {
    const float h = width * 0.5f + 16;
    begin("##minimap", ImVec2(x, y), ImVec2(W, h));
    drawMinimap(width);
    end();
    y += h + 6;
  }
  // Production down the right.
  {
    const float h = std::max(160.0f * L, io.DisplaySize.y - y - m);
    begin("##production", ImVec2(x, y), ImVec2(W, h));
    drawProduction(width);
    end();
  }
  // The selection, bottom left.
  {
    begin("##selection", ImVec2(m + scene_.leftInset(), io.DisplaySize.y - selectH() - m), ImVec2(selectW(), selectH()));
    drawSelection(selectW() - 16, selectH() - 16);
    end();
  }
  // The command bar, bottom centre (between the selection and the production panel).
  {
    const float inset = scene_.leftInset();
    const float bw = std::clamp(io.DisplaySize.x - inset - selectW() - W - 4 * m, 360.0f * L, 820.0f * L);
    const float left = inset + m + selectW() + m, right = x - m;
    const float bx = std::max(left, left + (right - left - bw) * 0.5f);
    const float h = 82 * L;
    begin("##orders", ImVec2(bx, io.DisplaySize.y - h - m), ImVec2(bw, h));
    drawOrders(bw - 16);
    end();
  }
  ui::popTheme();
}

// The selection panel (9.22): one unit in full - its picture, name, health, experience, what it carries - or, for
// several, a card per kind with how many and how hurt they are (click a card: just those).
void Sidebar::drawSelection(float width, float height) {
  Simulation& sim = scene_.sim();
  Registry& reg = sim.registry();
  scene_.pruneSelection();
  auto& sel = scene_.selection();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const SpriteRenderer& r = scene_.renderer();
  if (sel.empty()) {
    const uint8_t me = scene_.player();
    ui::emblem(dl, ImVec2(a.x + 30, a.y + 34), 44);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.25f, ImVec2(a.x + 64, a.y + 14), ui::kStencil, scene_.players()[me].name.c_str());
    dl->AddText(ImVec2(a.x + 64, a.y + 38), ui::kStencilDim, "Nothing selected");
    dl->AddText(ImVec2(a.x + 4, a.y + height - 18), ui::kStencilDim, "Drag a box or click a unit.  Tab: next side's colours");
    ImGui::Dummy(ImVec2(width, height));
    return;
  }
  auto healthBar = [&](ImVec2 p, float w, float h, float frac) {
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(0, 0, 0, 140), 2.0f);
    const ImU32 c = frac > 0.6f ? ui::uiGood() : frac > 0.3f ? ui::uiMiddling() : ui::uiBad();
    dl->AddRectFilled(p, ImVec2(p.x + w * std::clamp(frac, 0.0f, 1.0f), p.y + h), c, 2.0f);
  };
  if (sel.size() == 1) {
    const Entity e = sel.front();
    const CUnit& u = reg.get<CUnit>(e);
    const UnitTypeDef& d = scene_.types().get(u.type);
    const float L = ui::layout();
    // 9.27: the portrait on a lit backdrop, the side's colour along its foot. Drawn art from
    // art/portraits/<id>.png when there is some; else the unit's own model (docs/PORTRAITS.md lists them all).
    const float pw = std::min(width * 0.36f, height * 0.8f);
    const ImVec2 p0 = a, p1(a.x + pw, a.y + height);
    dl->AddRectFilledMultiColor(p0, p1, IM_COL32(58, 64, 70, 255), IM_COL32(58, 64, 70, 255), IM_COL32(14, 16, 19, 255), IM_COL32(14, 16, 19, 255));
    dl->AddCircleFilled(ImVec2((p0.x + p1.x) * 0.5f, p0.y + height * 0.42f), pw * 0.42f, IM_COL32(255, 236, 190, 22), 32);
    if (const gl::Texture* t = portrait(u.type)) {
      const float k = std::min(pw / t->width(), height / t->height());
      const float iw = t->width() * k, ih = t->height() * k;
      const ImVec2 i0((p0.x + p1.x - iw) * 0.5f, (p0.y + p1.y - ih) * 0.5f);
      dl->AddImage(ImTextureRef(static_cast<ImTextureID>(t->id())), i0, ImVec2(i0.x + iw, i0.y + ih));
    } else {
      drawIcon(dl, r, scene_.unitArt(u.type), ImVec2(p0.x + 4, p0.y + 6), ImVec2(pw - 8, height - 18), IM_COL32_WHITE);
    }
    dl->AddRectFilled(ImVec2(p0.x, p1.y - 4 * L), p1, scene_.teamColor(u.owner) | 0xFF000000u);
    dl->AddRect(p0, p1, IM_COL32(120, 112, 90, 200), 0, 0, 1.0f);
    const float tx = a.x + pw + 10 * L, tw = width - pw - 10 * L;
    const float fs = ImGui::GetFontSize();
    float yy = a.y;
    ui::shadowText(dl, ImVec2(tx, yy), ui::kStencil, d.name.c_str(), fs * 1.3f);
    yy += fs * 1.4f;
    const char* kind = d.isStructure() ? "Structure" : d.infantry() ? "Infantry" : d.armor >= ArmorClass::Light ? "Armour" : "Vehicle";
    static const char* kArmour[] = {"", "soft-skinned", "light armour", "medium armour", "heavy armour", ""};
    const int ai = std::clamp(static_cast<int>(d.armor), 0, 5);
    std::string line = std::string(kind) + (!d.infantry() && !d.isStructure() && kArmour[ai][0] ? std::string("  -  ") + kArmour[ai] : "");
    if (const CGroup* g = sim.groupOf(e)) line += "  -  " + scene_.groupName(*g);
    dl->AddText(ImGui::GetFont(), fs * 0.92f, ImVec2(tx, yy), ui::kStencilDim, line.c_str());
    yy += fs * 1.2f;
    // Health: a thick bar with the numbers on it.
    char buf[96];
    const float frac = static_cast<float>(u.health) / std::max(1, d.maxHealth);
    const float bh = std::max(12.0f, fs * 0.95f);
    healthBar(ImVec2(tx, yy), tw, bh, frac);
    std::snprintf(buf, sizeof buf, "%d / %d", std::max(0, u.health), d.maxHealth);
    const ImVec2 ts = ImGui::CalcTextSize(buf);
    ui::shadowText(dl, ImVec2(tx + (tw - ts.x * 0.85f) * 0.5f, yy + (bh - fs * 0.85f) * 0.5f), IM_COL32(255, 250, 235, 255), buf, fs * 0.85f);
    yy += bh + 5 * L;
    // Status lines: what it is doing and how it stands.
    auto status = [&](const char* text, ImU32 col) {
      if (yy + fs > a.y + height) return;
      dl->AddText(ImGui::GetFont(), fs * 0.9f, ImVec2(tx, yy), col, text);
      yy += fs * 1.1f;
    };
    if (!d.isStructure()) {
      const CPosition& pos = reg.get<CPosition>(e);
      const int cover = sim.coverAt(pos.x >> LEPTON_SHIFT, pos.y >> LEPTON_SHIFT) / (d.infantry() ? 1 : 2);
      static const char* kStances[3] = {"Aggressive", "Holding ground", "Holding fire"};
      if (cover > 0) std::snprintf(buf, sizeof buf, "%s  -  in cover %d%%", kStances[static_cast<int>(u.stance) % 3], cover);
      else std::snprintf(buf, sizeof buf, "%s  -  in the open", kStances[static_cast<int>(u.stance) % 3]);
      status(buf, cover > 0 ? ui::uiGood() : ui::kStencilDim);
      if (const CCondition* c = reg.pool<CCondition>().tryGet(e.index)) {
        if (c->flags & CCondition::kMounted) status("Riding in the lorries", ui::kBrass);
        else if (c->flags & CCondition::kStayOnFoot) status("Keeping to their feet (no lorries)", ui::kStencilDim);
        if (c->posture == Posture::Pinned) status("Pinned down", ui::uiBad());
        else if (c->posture == Posture::Prone) status("Prone under fire", ui::uiMiddling());
        else if (c->suppression > 300) status("Under fire", ui::uiMiddling());
        if (c->experience > 0) {
          std::snprintf(buf, sizeof buf, "Experience %u", static_cast<unsigned>(c->experience));
          status(buf, ui::kBrass);
        }
      }
      if (d.towed())
        if (const CDeploy* dp = reg.pool<CDeploy>().tryGet(e.index)) {
          static const char* kDeploy[4] = {"Limbered - sets up when it stops", "Setting up...", "Set up to fire", "Packing up..."};
          status(kDeploy[dp->state & 3], dp->state == CDeploy::kDeployed ? ui::uiGood() : ui::kBrass);
        }
    }
    // Its weapons and their reach.
    for (int w : d.weapons) {
      if (w < 0) continue;
      const WeaponDef& wd = sim.weapons().get(w);
      std::snprintf(buf, sizeof buf, "%s  -  %.0f tiles%s", wd.name.empty() ? wd.id.c_str() : wd.name.c_str(), wd.range / 256.0,
                    wd.indirect() ? ", indirect" : "");
      status(buf, ui::kStencilDim);
    }
    ImGui::Dummy(ImVec2(width, height));
    return;
  }
  // Several: a card per kind.
  std::vector<std::pair<int, std::vector<Entity>>> kinds;
  for (Entity e : sel) {
    const int t = reg.get<CUnit>(e).type;
    auto it = std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first == t; });
    if (it == kinds.end()) kinds.push_back({t, {e}});
    else it->second.push_back(e);
  }
  char head[48];
  std::snprintf(head, sizeof head, "%zu selected", sel.size());
  dl->AddText(ImVec2(a.x + 2, a.y), ui::kStencil, head);
  ImGui::Dummy(ImVec2(width, 20));
  const float cw = 62, chh = 56;
  int col = 0;
  for (size_t i = 0; i < kinds.size() && i < 10; ++i) {
    const auto& [t, units] = kinds[i];
    if (col++ % 5) ImGui::SameLine(0, 4);
    ImGui::PushID(t);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##kind", ImVec2(cw, chh));
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 p1(p0.x + cw, p0.y + chh);
    dl->AddRectFilledMultiColor(p0, p1, hovered ? IM_COL32(62, 70, 76, 255) : IM_COL32(40, 45, 50, 255),
                                hovered ? IM_COL32(62, 70, 76, 255) : IM_COL32(40, 45, 50, 255), IM_COL32(16, 18, 21, 255), IM_COL32(16, 18, 21, 255));
    drawIcon(dl, r, scene_.unitArt(t), ImVec2(p0.x + 2, p0.y + 2), ImVec2(cw - 4, chh - 14), IM_COL32_WHITE);
    int hp = 0, mx = 0;
    for (Entity e : units) {
      hp += reg.get<CUnit>(e).health;
      mx += scene_.types().get(t).maxHealth;
    }
    healthBar(ImVec2(p0.x + 3, p1.y - 7), cw - 6, 4, static_cast<float>(hp) / std::max(1, mx));
    char n[12];
    std::snprintf(n, sizeof n, "%zu", units.size());
    dl->AddText(ImVec2(p1.x - ImGui::CalcTextSize(n).x - 4, p0.y + 2), ui::kStencil, n);
    if (hovered) ImGui::SetTooltip("%s x%zu (click: select only these)", scene_.types().get(t).name.c_str(), units.size());
    if (clicked) {
      const std::vector<Entity> only = units;
      sel = only;
    }
    ImGui::PopID();
  }
}

}  // namespace legion
