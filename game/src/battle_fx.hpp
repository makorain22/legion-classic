#pragma once
// Legion Classic - battle effects: muzzle flashes, tracers, shell bursts,
// smoke, dust, craters, fallen infantry and burning wrecks.
//
// Effects are presentation only. The simulation reports what happened as
// events (shots, impacts, deaths) and this module turns them into sprites.
// Nothing here feeds back into the game, so effects may use their own random
// numbers and frame timing without breaking determinism.

#include <cstdint>
#include <functional>
#include <vector>

#include "pioneer/assets/placeholder_art.hpp"
#include "pioneer/math/vec.hpp"
#include "pioneer/render/sprite_renderer.hpp"
#include "pioneer/sim/simulation.hpp"

namespace legion {

class BattleFx {
 public:
  // Effects move on the flat classic plane (the 2:1 projection of the ground
  // at height 0) and remember the ground's height under them, so they can be
  // drawn either in the classic view or placed in the 3D world.
  using ToScreen = std::function<pioneer::Vec2f(float lx, float ly)>;  // ground point (leptons) -> flat classic plane
  using HeightAt = std::function<float(float lx, float ly)>;         // ground height in classic pixels
  // Draws a sprite that was baked from a voxel model as the model itself
  // (3D view): false when it has no model, and the sprite is used instead.
  using ModelSink = std::function<bool(int frame, float lx, float ly, uint32_t team, uint32_t tint)>;
  using FogAt = std::function<uint8_t(int tx, int ty)>;               // 0 unexplored .. 255 visible

  // A burning or burnt-out vehicle, drawn in the unit pass so it sorts with units.
  struct Wreck {
    int32_t lx = 0, ly = 0;  // leptons
    int bodyFrame = 0;
    int turretFrame = -1;
    pioneer::Vec2f turretShift;  // leptons from the body to the turret pivot
    uint32_t team = pioneer::kWhite;
    float age = 0;
    float burn = 0;  // seconds of fire left
    float smokeTimer = 0;
    // 9.29: the burnt-out model (3D view) and how it lies: the hull's turn, the turret knocked askew.
    int wreckBody = -1, wreckTurret = -1;
    float yaw = 0, turretYaw = 0;
  };

  void init(const pioneer::SpriteCatalog* art, const std::vector<pioneer::UnitArt>* unitArt,
            const pioneer::UnitTypeRegistry* types, const pioneer::WeaponRegistry* weapons, ToScreen toScreen,
            HeightAt heightAt);
  void clear();

  // `visible`: whether the watching player can see where this happened.
  void onEvent(const pioneer::SimEvent& e, bool visible, const std::array<uint32_t, pioneer::MAX_PLAYERS>& teams);
  void update(float dt);
  // The weather's wind beyond the light breeze smoke always had: flat
  // classic-plane pixels a second (zero under a clear sky).
  void setWind(pioneer::Vec2f extra) { wind_ = extra; }
  // Smoke (and, when badly hurt, flames) rising from a damaged building.
  void emitDamage(pioneer::Vec2i atLeptons, int size, float severity, float dt);

  // Craters, scorch marks and bodies: drawn after the terrain, before units.
  // In the 3D view (the renderer in a 3D pass) decals are laid on the ground
  // and bodies drawn through `models` when given.
  void drawGround(pioneer::SpriteRenderer& r, const pioneer::RectF& view, const FogAt& fog,
                  const ModelSink& models = nullptr) const;
  // Fire, smoke, flashes and tracers: drawn after the units.
  void drawAir(pioneer::SpriteRenderer& r, const pioneer::RectF& view, const FogAt& fog) const;

  // Call-ins (9.14). Planes fly this high (classic pixels above the ground).
  static constexpr float kAirPx = 137.0f;
  // A plane that came down: a fireball where it hits and a wreck that burns a while.
  void planeCrash(pioneer::Vec2i atLeptons, int frame, uint32_t team, bool visible);
  // A canopy's worth of smoke trail behind a falling or hit plane (classic pixels above the ground).
  void smokeTrail(pioneer::Vec2i atLeptons, float h);

  const std::vector<Wreck>& wrecks() const { return wrecks_; }
  // Shells in flight (9.25): each frame, every round on its way is placed on its arc (higher the farther it flies)
  // and drawn with the glowing things; rockets leave a smoke trail. `alpha`: how far between two ticks.
  void trackShells(pioneer::Simulation& sim, float alpha, float dt);
  size_t shellsInFlight() const { return shells_.size(); }
  // A cutscene's effects for the look (9.23): fire and a smoke column, a flare, guns flashing over an area.
  void sceneEffect(const std::string& what, pioneer::Vec2i atLeptons, float seconds);
  // Fire drawn on burning wrecks needs the wreck's screen position; the scene
  // calls this from its unit pass so flames sit on top of the hull.
  size_t particleCount() const { return particles_.size(); }
  size_t decalCount() const { return decals_.size() + corpses_.size() + wrecks_.size(); }

 private:
  enum class Kind : uint8_t { Puff, Explosion, Flash, Spark, Tracer, Flame, Shell };
  struct Particle {
    Kind kind = Kind::Puff;
    bool additive = false;
    int frame = 0;
    float x = 0, y = 0, h = 0;      // flat classic-plane ground point and height above the ground (px)
    float gz = 0;                   // the ground's height there (px)
    float vx = 0, vy = 0, vh = 0;   // px per second
    float gravity = 0, drag = 0;
    float age = 0, life = 1;
    float scale0 = 1, scale1 = 1;
    float alpha0 = 1, alpha1 = 0;
    uint32_t color = pioneer::kWhite;  // RGB tint; alpha comes from alpha0..1
    float x1 = 0, y1 = 0, gz1 = 0;   // tracer end (flat plane) and its height (px)
    int tx = 0, ty = 0;              // tile, for fog
  };
  struct Decal {
    float x = 0, y = 0;  // flat classic plane
    float gz = 0;        // ground height (px)
    int frame = 0;
    int animFrames = 1, animStride = 0;  // a short animation (a man falling), then the last frame stays
    float animSec = 0.1f;
    uint32_t team = pioneer::kWhite;
    float age = 0, life = 90;
    float alpha = 1;
    int tx = 0, ty = 0;
  };

  float rnd();                     // 0..1
  float rnd(float a, float b) { return a + (b - a) * rnd(); }
  Particle& add(Kind kind, pioneer::Vec2f at, int tx, int ty);
  void puff(pioneer::Vec2f at, int tx, int ty, int frame, float h, float life, float s0, float s1, float alpha,
            uint32_t color, float rise, float spread);
  void sparks(pioneer::Vec2f at, int tx, int ty, float h, int count, float speed);
  void explosion(pioneer::Vec2f at, int tx, int ty, float scale, bool crater, bool large);
  void addDecal(std::vector<Decal>& list, size_t cap, Decal d);
  void drawParticle(pioneer::SpriteRenderer& r, const Particle& p, float fogK) const;
  void drawParticle3D(pioneer::SpriteRenderer& r, const Particle& p, float fogK) const;
  float groundPx(float flatX, float flatY) const;

  const pioneer::SpriteCatalog* art_ = nullptr;
  const std::vector<pioneer::UnitArt>* unitArt_ = nullptr;
  const pioneer::UnitTypeRegistry* types_ = nullptr;
  const pioneer::WeaponRegistry* weapons_ = nullptr;
  ToScreen toScreen_;
  HeightAt heightAt_;
  std::vector<Particle> particles_;
  std::vector<Decal> decals_, corpses_;
  std::vector<Wreck> wrecks_;
  std::vector<Particle> shells_;  // this frame's shells in flight (rebuilt by trackShells)
  float trailTimer_ = 0;
  struct Flasher {  // guns flashing over an area for a while (9.23)
    float x = 0, y = 0;  // leptons
    float left = 0, next = 0;
  };
  std::vector<Flasher> flashers_;
  uint32_t seed_ = 0x9e3779b9u;
  pioneer::Vec2f wind_{0.0f, 0.0f};
};

}  // namespace legion
