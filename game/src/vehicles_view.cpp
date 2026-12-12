// Legion Classic - military vehicles left on the field as scenery (9.29, Map::vehicles): the Mission Maker's
// "decoration" setting. Drawn from their unit type's art: abandoned (muddy, the hatches shut, in no side's
// colours) or burnt out (the wreck model). Nobody can use them; they give cover like a wreck.
#include "game_scene.hpp"
#include "pioneer/math/iso.hpp"

#include <algorithm>

using namespace pioneer;

namespace legion {

void GameScene::drawMapVehicles(const RectF& view, uint32_t& order) {
  if (map_.vehicles.empty()) return;
  const bool fog = fogEnabled();
  const bool threeD = cam_.is3D();
  constexpr float kTurn = 6.2831853f / ANGLE_FULL;
  const uint32_t noSide = rgba8(96, 98, 90);  // markings in no side's colour, weathered
  for (const MapVehicle& v : map_.vehicles) {
    const int type = types_.find(v.type);
    if (type < 0 || static_cast<size_t>(type) >= unitArt_.size()) continue;  // a type these rules don't have
    const UnitArt& art = unitArt_[static_cast<size_t>(type)];
    if (art.body.facings <= 0) continue;
    float k = 1.0f;
    if (fog) {
      const uint8_t f = terrain_.fogAt(v.x >> LEPTON_SHIFT, v.y >> LEPTON_SHIFT);
      if (f == 0) continue;
      k = f < 128 ? 0.5f : 0.5f + 0.5f * (f - 128) / 127.0f;
    }
    const float lx = static_cast<float>(v.x), ly = static_cast<float>(v.y);
    const float h = map_.heightAt(lx, ly);
    const Vec2f s = project(lx, ly, h);
    if (!view.contains(s)) continue;
    const bool burnt = v.look == 1;
    const int facing = facingOf(static_cast<Angle>(v.yaw));
    // Abandoned: mud-dulled; burnt out in the classic view: blackened (the 3D view has the wreck model).
    const float shade = burnt && !(threeD && art.wreck >= 0) ? 0.36f : 0.86f;
    const uint8_t c = static_cast<uint8_t>(std::clamp(255.0f * shade * k, 0.0f, 255.0f));
    const uint32_t tint = rgba8(c, static_cast<uint8_t>(c * 0.97f), static_cast<uint8_t>(c * 0.9f));
    const int64_t depth = iso::depthKey(v.x, v.y);
    const bool wreckModel = threeD && burnt && art.wreck >= 0;
    DrawItem body{depth, order++, wreckModel ? art.wreck : art.body.frame(facing, 0), s.x, s.y, noSide, tint, lx, ly, h};
    body.blend = 0.06f;
    if (threeD) {
      body.yaw = static_cast<float>(v.yaw) * kTurn;
      body.turned = true;
      lean(lx, ly, body.yaw, 90.0f, body.pitch, body.roll);
    }
    drawList_.push_back(body);
    if (!art.hasTurret) continue;
    const float hull = static_cast<float>(threeD ? v.yaw : angleOfFacing(facing)) * kTurn;
    const float tx = lx + std::cos(hull) * art.turretOffset, ty = ly + std::sin(hull) * art.turretOffset;
    const Vec2f ts = groundToScreenWorld(tx, ty);
    const int tf = facingOf(static_cast<Angle>((v.yaw + v.turret) & ANGLE_MASK));
    const bool wreckTurret = wreckModel && art.wreckTurret >= 0;
    DrawItem turret{depth, order++, wreckTurret ? art.wreckTurret : art.turret.frame(tf, 0), std::round(ts.x), std::round(ts.y), noSide, tint,
                    tx, ty, h};
    if (threeD) {
      turret.yaw = static_cast<float>((v.yaw + v.turret) & ANGLE_MASK) * kTurn;
      turret.turned = true;
      turret.pitch = body.pitch;
      turret.roll = body.roll;
    }
    drawList_.push_back(turret);
  }
}

}  // namespace legion
