// Legion Classic - the ruins of fallen buildings and bridges (9.29). The simulation keeps where each fell
// (Simulation::ruins); the 3D view draws its ruin model there, turned as the building was. The classic view has
// no ruin sprites: it lays the heap of rubble the building left on the ground instead.
#include "game_scene.hpp"
#include "pioneer/math/iso.hpp"

#include <algorithm>
#include <string>

using namespace pioneer;

namespace legion {

const char* const GameScene::kColourWashNames[GameScene::kColourWashCount + 2] = {
    "Automatic", "As built", "Cream", "Ochre", "Rose", "Blue-grey", "Sage", "Smoke grey"};

uint32_t GameScene::colourWash(uint8_t colour, int tx, int ty) {
  // Light washes over the whole building (walls and roof alike): a street of the same house reads as many.
  static const uint32_t washes[kColourWashCount] = {rgba8(255, 243, 222), rgba8(252, 230, 190), rgba8(255, 226, 220),
                                                    rgba8(224, 234, 250), rgba8(230, 244, 222), rgba8(226, 226, 228)};
  if (colour == 1) return kWhite;
  if (colour >= 2) return washes[(colour - 2) % kColourWashCount];
  // Picked from its place: about half stay as built.
  const uint32_t h = (static_cast<uint32_t>(tx) * 73856093u) ^ (static_cast<uint32_t>(ty) * 19349663u);
  const uint32_t k = (h >> 7) % (kColourWashCount * 2);
  return k < kColourWashCount ? washes[k] : kWhite;
}

namespace {
constexpr float kUnitsPerFineVoxel = static_cast<float>(HEIGHT_UNITS_PER_TILE) / 24.0f;
}

void GameScene::drawRuins(const RectF& view, uint32_t& order) {
  const std::vector<Simulation::Ruin>& ruins = sim_->ruins();
  if (ruins.empty()) return;
  const bool fog = fogEnabled();
  const bool threeD = cam_.is3D();
  // Ruins of row houses and bridges join their neighbours like the buildings did: which tiles hold one of a kind.
  auto ruinModelAt = [&](int x, int y) -> const std::string* {
    for (const Simulation::Ruin& o : ruins)
      if (x >= o.tx && x < o.tx + o.w && y >= o.ty && y < o.ty + o.h && o.type < types_.size()) return &types_.get(o.type).model;
    return nullptr;
  };
  for (const Simulation::Ruin& r : ruins) {
    if (r.type >= unitArt_.size()) continue;
    const UnitTypeDef& def = types_.get(r.type);
    const UnitArt& art = unitArt_[r.type];
    const bool bridge = r.type < bridgeTypes_.size() && bridgeTypes_[r.type];
    float tint = 1.0f;
    if (fog) {
      const uint8_t f = terrain_.fogAt(r.x >> LEPTON_SHIFT, r.y >> LEPTON_SHIFT);
      if (f == 0) continue;  // never seen: nobody knows it fell
      tint = f < 128 ? 0.55f : 0.55f + 0.45f * (f - 128) / 127.0f;
    }
    const uint8_t c = static_cast<uint8_t>(std::clamp(255.0f * tint, 0.0f, 255.0f));
    const uint32_t rgba = rgba8(c, c, c);
    const float lx = static_cast<float>(r.x), ly = static_cast<float>(r.y);
    if (!threeD) {
      // The classic view: the rubble heap on the ground, behind whatever stands on it.
      const int size = std::clamp(std::max<int>(r.w, r.h) - 2, 0, 2);
      const float gh = map_.heightAt(lx, ly);
      const Vec2f s = project(lx, ly, gh);
      if (!view.contains(s)) continue;
      drawList_.push_back({iso::depthKey(r.tx * 256, r.ty * 256) - 2, order++, art_.rubble[static_cast<size_t>(size)], s.x, s.y,
                           kWhite, rgba, lx, ly, gh});
      continue;
    }
    int frame = art.states[2];
    std::string jkey = def.model;
    float h = map_.heightAt(lx, ly);
    if (bridge) {
      const size_t ti = static_cast<size_t>(r.ty) * map_.width() + r.tx;
      const uint8_t ax = ti < bridgeAxis_.size() ? bridgeAxis_[ti] : 0;
      if (ax) jkey += ax == 1 ? "#x" : "#y";
      const float level = ti < bridgeLevel_.size() && bridgeLevel_[ti] > 0 ? bridgeLevel_[ti] : static_cast<float>(map_.waterLevel());
      h = level - kBridgePierDepth * kUnitsPerFineVoxel - static_cast<float>(def.bridgeLift);
    }
    if (auto js = art_.joinedStates.find(jkey); js != art_.joinedStates.end()) {
      const bool row = def.model.rfind("rowhouse", 0) == 0;
      auto same = [&](int x, int y) {
        const std::string* m = ruinModelAt(x, y);
        if (!m) {
          const Entity o = sim_->structureAt(x, y);  // a standing neighbour still joins
          if (!o.valid()) return false;
          m = &types_.get(sim_->registry().get<CUnit>(o).type).model;
        }
        return row ? m->rfind("rowhouse", 0) == 0 : *m == def.model;
      };
      const int mask = (same(r.tx + 1, r.ty) ? 1 : 0) | (same(r.tx, r.ty + 1) ? 2 : 0) | (same(r.tx - 1, r.ty) ? 4 : 0) |
                       (same(r.tx, r.ty - 1) ? 8 : 0);
      frame = js->second[2][static_cast<size_t>(mask)];
    }
    if (frame < 0) continue;  // an art pack's building: it has no ruin (its rubble lies on the ground)
    const Vec2f s = project(lx, ly, h);
    if (!view.contains(s)) continue;
    DrawItem item{bridge ? iso::depthKey(r.x - 128, r.y - 128) - 1 : iso::depthKey(r.x + def.footW * 96, r.y + def.footH * 96) - 1,
                  order++, frame, s.x, s.y, kWhite, rgba, lx, ly, h};
    if (!bridge) item.blend = def.footW * def.footH >= 2 ? 0.14f : 0.07f;
    if (r.turned) {
      item.yaw = static_cast<float>(r.yaw) * (6.2831853f / ANGLE_FULL);
      item.turned = true;
    }
    drawList_.push_back(item);
  }
}

}  // namespace legion
