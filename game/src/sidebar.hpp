#pragma once
// Legion Classic - the command sidebar on the right of the screen, in the
// classic style: supplies and power at the top, the minimap, then the
// production tabs (buildings, defences, infantry, vehicles) with a build
// button for everything the side can make. Below that, orders for the
// selected units: stance, formation, deploy, sell.
//
// It also runs structure placement: a finished building follows the mouse
// as a ghost over its footprint (green where it may go, red where not);
// fortifications are dragged out as a line.

#include <SDL3/SDL.h>

#include <memory>
#include <unordered_map>
#include <vector>

#include "pioneer/math/vec.hpp"
#include "pioneer/render/gl.hpp"
#include "pioneer/render/sprite_renderer.hpp"
#include "pioneer/sim/simulation.hpp"

namespace legion {

class GameScene;

// 9.22: no longer a sidebar - floating panels over the whole battlefield: supplies and power top right with the
// minimap under them, production down the right, a command bar along the bottom, the selection bottom left.
class Sidebar {
 public:
  static constexpr float kWidth = 0.0f;       // the battlefield has the whole screen
  static constexpr float kPanelW = 316.0f;    // the right-hand panels (at 100 %; times ui::layout() since 9.27)
  static constexpr float kSelectW = 380.0f, kSelectH = 176.0f;  // the selection panel, bottom left (9.27: bigger, a portrait)
  static float panelW();   // the sizes above, grown with the interface (9.27)
  static float selectW();
  static float selectH();
  static constexpr float kMargin = 10.0f;

  explicit Sidebar(GameScene& scene);

  void draw();  // Dear ImGui window on the right edge
  void update(float dt);
  // Placement and sell-mode clicks on the battlefield. True if used.
  bool onEvent(const SDL_Event& e, bool uiWantsMouse);
  void renderWorld(pioneer::SpriteRenderer& r);  // placement ghost

  bool busy() const { return placeType_ >= 0 || sellMode_ || supportPower_ >= 0; }
  int placingType() const { return placeType_; }
  // Where a building of `type` would stand with the mouse over `ground` (snapped to tiles).
  pioneer::Vec2i snappedCentre(int type, pioneer::Vec2f ground) const;
  int hoveredType() const { return hoveredType_; }  // mouse belongs to the sidebar mode
  void cancel();
  void startPlacing(int type);
  // Placement for scripted sessions.
  bool placeAt(pioneer::Vec2i groundLeptons);
  // Call-ins (9.14, call_ins.cpp): aiming one at the battlefield.
  int aimingSupport() const { return supportPower_; }
  void startSupport(int power);

 private:
  void drawMinimap(float width);
  void drawProduction(float width);
  void drawOrders(float width);
  void drawSelection(float width, float height);  // what is selected: one unit in full, or the kinds with counts
  void rebuildMinimap();
  // Tiles a fortification line covers from a to b (tile coordinates).
  std::vector<pioneer::Vec2i> lineTiles(pioneer::Vec2i a, pioneer::Vec2i b) const;
  bool validAt(int type, pioneer::Vec2i centre) const;
  // The Support tab and aiming a call-in (call_ins.cpp).
  bool hasSupportTab() const;
  void drawSupport(float width, float height);
  bool supportEvent(const SDL_Event& e);
  void renderSupport(pioneer::SpriteRenderer& r);
  void supportTooltip();

  GameScene& scene_;
  int tab_ = 0;
  int hoveredType_ = -1;  // cameo under the mouse (for the encyclopedia)
  int placeType_ = -1;
  bool dragging_ = false;  // fortification line being dragged
  pioneer::Vec2i dragFrom_;
  bool sellMode_ = false;
  int supportPower_ = -1;          // call-in being aimed
  bool supportDragging_ = false;   // left button held: dragging the line of a bombing or strafing run
  pioneer::Vec2f supportFrom_;

  pioneer::gl::Texture minimap_;
  // Unit portraits (9.27): art/portraits/<unit id>.png where one has been drawn; else the unit's own model is shown.
  std::unordered_map<int, std::unique_ptr<pioneer::gl::Texture>> portraits_;
  const pioneer::gl::Texture* portrait(int type);
  std::vector<uint32_t> minimapPixels_;
  std::vector<uint32_t> terrainColors_;  // per tile, cached
  uint32_t terrainRevision_ = UINT32_MAX;
  int miniZoom_ = 1;  // 1, 2, 4, 8
  int minimapW_ = 0, minimapH_ = 0;
  float minimapTimer_ = 0;
  bool minimapDragging_ = false;
};

}  // namespace legion
