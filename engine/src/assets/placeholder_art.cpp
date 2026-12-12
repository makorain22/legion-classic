#include "pioneer/core/jobs.hpp"
#include "pioneer/assets/placeholder_art.hpp"

#include <algorithm>
#include <functional>
#include <cmath>
#include <filesystem>
#include <atomic>
#include <fstream>
#include <thread>

#include <nlohmann/json.hpp>

#include "art_common.hpp"
#include "town_models.hpp"
#include "damage_looks.hpp"
#include "expansion_models.hpp"
#include "pioneer/assets/voxel.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/core/rng.hpp"
#include "pioneer/sim/unit_types.hpp"

namespace pioneer {

using namespace art;

namespace {






// ---------------------------------------------------------------------------
// Trees, bushes and rocks: twice the voxel resolution of units and baked with
// supersampling, for the soft, natural look of the gritty art direction.
// ---------------------------------------------------------------------------
constexpr float kPropVoxel = 1.0f / 32.0f;

// Leafy canopy made of several overlapping blobs, darker underneath.
void canopy(VoxelModel& m, int v, float cx, float cy, float cz, float r, int blobs) {
  for (int i = 0; i < blobs; ++i) {
    const uint32_t h = hash32(static_cast<uint32_t>(v * 131 + i * 7919 + 17));
    const float ox = ((h & 255) / 255.0f - 0.5f) * r * 1.1f;
    const float oy = (((h >> 8) & 255) / 255.0f - 0.5f) * r * 1.1f;
    const float oz = (((h >> 16) & 255) / 255.0f - 0.5f) * r * 0.6f;
    const float rr = r * (0.55f + ((h >> 24) & 255) / 255.0f * 0.35f);
    m.ellipsoid(cx + ox, cy + oy, cz + oz, rr, rr, rr * 0.8f, LEAF);
  }
  m.ellipsoid(cx, cy, cz, r * 0.8f, r * 0.8f, r * 0.7f, LEAF);
  for (int z = 0; z < m.sizeZ(); ++z)
    for (int y = 0; y < m.sizeY(); ++y)
      for (int x = 0; x < m.sizeX(); ++x) {
        if (m.get(x, y, z) != LEAF) continue;
        const uint32_t h = hash32(static_cast<uint32_t>((z * 211 + y) * 97 + x) ^ (v * 7777u)) % 100;
        const bool under = z < cz - r * 0.2f;
        if (h < (under ? 45u : 18u)) m.set(x, y, z, LEAF_DARK);
        else if (!under && h > 82) m.set(x, y, z, LEAF_LIGHT);
      }
}

VoxelModel makeTree(int v) {
  VoxelModel m(40, 40, 54);
  const float cz = 34.0f + (v % 3) * 2.0f;
  m.box(19, 19, 0, 22, 22, static_cast<int>(cz) - 6, TRUNK);  // trunk
  for (int i = 0; i < 3; ++i) {                                // branches
    const int dx = (i == 0) ? 3 : (i == 1) ? -3 : 0, dy = (i == 2) ? 3 : -1;
    m.box(20 + std::min(0, dx), 20 + std::min(0, dy), 18 + i * 4, 21 + std::max(0, dx), 21 + std::max(0, dy),
          20 + i * 4, TRUNK);
  }
  canopy(m, v, 20.5f, 20.5f, cz, 11.0f + (v % 2) * 2.0f, 6);
  return m;
}

VoxelModel makePine(int v) {
  VoxelModel m(28, 28, 60);
  m.box(13, 13, 0, 15, 15, 12, TRUNK);
  const int top = 52 + (v % 3) * 3;
  for (int z = 8; z < top; ++z) {
    float r = 1.2f + (top - z) * 0.24f;
    if (z % 6 < 2) r *= 0.78f;  // tiered branches
    for (int y = 0; y < 28; ++y)
      for (int x = 0; x < 28; ++x) {
        const float dx = x + 0.5f - 14.0f, dy = y + 0.5f - 14.0f;
        const float jag = (hash2(x, y, static_cast<uint32_t>(z + v * 101)) % 100) / 100.0f * 1.2f;
        if (dx * dx + dy * dy <= (r + jag - 0.6f) * (r + jag - 0.6f)) m.set(x, y, z, PINE);
      }
  }
  speckle(m, PINE, PINE_DARK, LEAF_DARK, 77u + v, 34, 8);
  return m;
}

VoxelModel makeBush(int v) {
  VoxelModel m(24, 24, 16);
  canopy(m, v + 50, 12.0f, 12.0f, 6.0f, 7.0f + (v % 2), 4);
  for (int z = 0; z < m.sizeZ(); ++z)  // bushes get their own, slightly yellower green
    for (int y = 0; y < 24; ++y)
      for (int x = 0; x < 24; ++x)
        if (m.get(x, y, z) == LEAF) m.set(x, y, z, BUSH);
  return m;
}

VoxelModel makeRock(int v) {
  VoxelModel m(24, 20, 12);
  const float r = 8.0f - (v % 2) * 1.5f;
  m.ellipsoid(12, 10, 2.5f, r, r * 0.75f, 5.5f, ROCK);
  m.ellipsoid(12 + (v % 2 ? 4.0f : -4.0f), 11, 2.0f, r * 0.6f, r * 0.5f, 3.5f, ROCK);
  speckle(m, ROCK, ROCK_DARK, ROCK_LIGHT, 4242u + v, 28, 18);
  return m;
}

Image makeEllipseRing(int w, int h) {
  Image img(w, h);
  const float cx = w / 2.0f, cy = h / 2.0f;
  const float ox = cx - 0.5f, oy = cy - 0.5f;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const float dx = (x + 0.5f - cx), dy = (y + 0.5f - cy);
      const float outer = (dx * dx) / (ox * ox) + (dy * dy) / (oy * oy);
      const float inner = (dx * dx) / ((ox - 1.4f) * (ox - 1.4f)) + (dy * dy) / ((oy - 1.1f) * (oy - 1.1f));
      if (outer <= 1.0f && inner > 1.0f) img.at(x, y) = {255, 255, 255, 255};
    }
  return img;
}

Image makeDiamondOutline(int w, int h) {
  Image img(w, h);
  for (int y = 0; y < h; ++y) {
    const int half = y < h / 2 ? (y + 1) * (w / h) : (h - y) * (w / h);
    const int a = w / 2 - half, b = w / 2 + half - 1;
    for (int t = 0; t < 2; ++t) {
      if (a + t >= 0 && a + t < w) img.at(a + t, y) = {255, 255, 255, 255};
      if (b - t >= 0 && b - t < w) img.at(b - t, y) = {255, 255, 255, 255};
    }
  }
  return img;
}






// One frame of a fireball that blooms, then turns to dark smoke.
Image makeExplosionFrame(int frame, int frames) {
  const int S = 72;
  Image img(S, S);
  const float t = static_cast<float>(frame) / (frames - 1);
  const float radius = S * 0.5f * (0.30f + 0.62f * std::sqrt(t));
  for (int y = 0; y < S; ++y)
    for (int x = 0; x < S; ++x) {
      const float dx = x + 0.5f - S / 2.0f, dy = (y + 0.5f - S * 0.58f) * 1.15f;
      const float n = fbm2(x * 0.12f + frame * 0.7f, y * 0.12f, 900u + frame);
      const float d = std::sqrt(dx * dx + dy * dy) / radius + (n - 0.5f) * 0.55f;
      if (d >= 1.0f) continue;
      const float heat = (1.0f - t * 1.15f) * (1.0f - d * 0.75f) + (n - 0.5f) * 0.35f;
      float r, g, b;
      if (heat > 0.72f) { r = 255; g = 236; b = 170; }
      else if (heat > 0.5f) { r = 252; g = 172; b = 64; }
      else if (heat > 0.3f) { r = 214; g = 96; b = 36; }
      else if (heat > 0.12f) { r = 104; g = 58; b = 36; }
      else { const float k = 40 + n * 40; r = k + 6; g = k; b = k - 4; }
      const float edge = std::clamp((1.0f - d) * 3.5f, 0.0f, 1.0f);
      const float alpha = edge * (heat > 0.12f ? 1.0f : 0.85f - t * 0.35f);
      img.at(x, y) = {u8(r), u8(g), u8(b), u8(alpha * 255)};
    }
  return img;
}

Image makePuff(int S, Rgba color, uint32_t seed, float maxAlpha) {
  Image img(S, S);
  for (int y = 0; y < S; ++y)
    for (int x = 0; x < S; ++x) {
      const float dx = (x + 0.5f) / S - 0.5f, dy = (y + 0.5f) / S - 0.5f;
      const float n = fbm2(x * 0.25f, y * 0.25f, seed);
      const float d = std::sqrt(dx * dx + dy * dy) * 2.0f + (n - 0.5f) * 0.6f;
      if (d >= 1.0f) continue;
      const float shade = 0.75f + n * 0.5f - dy * 0.4f;  // lit from above
      img.at(x, y) = {u8(color.r * shade), u8(color.g * shade), u8(color.b * shade),
                      u8((1.0f - d) * (1.0f - d) * 2.2f * maxAlpha * 255)};
    }
  return img;
}

Image makeFlash(int S) {
  Image img(S, S);
  const float c = S / 2.0f;
  for (int y = 0; y < S; ++y)
    for (int x = 0; x < S; ++x) {
      const float dx = x + 0.5f - c, dy = y + 0.5f - c;
      const float d = std::sqrt(dx * dx + dy * dy) / c;
      const float a = std::atan2(dy, dx);
      const float rays = 0.55f + 0.45f * std::pow(std::abs(std::cos(a * 3.0f)), 6.0f);
      const float v = std::clamp(1.0f - d / rays, 0.0f, 1.0f);
      if (v <= 0) continue;
      img.at(x, y) = {255, u8(200 + 55 * v), u8(110 + 120 * v * v), u8(v * 255)};
    }
  return img;
}

Image makeFlame(int frame) {
  const int W = 14, H = 22;
  Image img(W, H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const float u = (x + 0.5f) / W - 0.5f, v = 1.0f - (y + 0.5f) / H;  // v: 0 bottom, 1 top
      const float n = fbm2(x * 0.4f, y * 0.35f - frame * 1.7f, 400u + frame);
      const float width = (1.0f - v) * 0.5f * (0.7f + n * 0.6f);
      if (std::abs(u) > width) continue;
      const float heat = (1.0f - v) * (1.0f - std::abs(u) / std::max(0.01f, width)) + n * 0.3f;
      const Rgba c = heat > 0.8f ? Rgba{255, 230, 150, 255} : heat > 0.45f ? Rgba{250, 150, 50, 255} : Rgba{200, 70, 30, 255};
      img.at(x, y) = {c.r, c.g, c.b, u8(std::min(1.0f, heat * 1.6f) * 230)};
    }
  return img;
}

// Ground decals, squashed 2:1 to lie flat in the isometric view.
Image makeCrater(int W, uint32_t seed, bool scorchOnly) {
  const int H = W / 2;
  Image img(W, H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const float dx = (x + 0.5f) / W - 0.5f, dy = ((y + 0.5f) / H - 0.5f);
      const float n = fbm2(x * 0.18f, y * 0.36f, seed);
      const float d = std::sqrt(dx * dx + dy * dy) * 2.0f + (n - 0.5f) * 0.45f;
      if (d >= 1.0f) continue;
      if (scorchOnly) {
        img.at(x, y) = {18, 15, 12, u8((1.0f - d) * 1.6f * 150)};
        continue;
      }
      if (d < 0.55f) {  // the pit
        const float k = 0.45f + n * 0.4f + dy * 0.6f;
        img.at(x, y) = {u8(58 * k), u8(48 * k), u8(36 * k), 235};
      } else if (d < 0.78f) {  // thrown-up rim, lit on the far side
        const float k = 0.75f + n * 0.35f - dy * 0.6f;
        img.at(x, y) = {u8(92 * k), u8(78 * k), u8(60 * k), u8(150 + 70 * (0.78f - d) / 0.23f)};
      } else {  // scattered earth
        if (hash2(x, y, seed) % 3 == 0) img.at(x, y) = {u8(90 + n * 30), u8(74 + n * 24), 54, u8((1.0f - d) * 4.0f * 200)};
      }
    }
  return img;
}

void addEffects(AtlasBuilder& ab, EffectArt& fx) {
  for (int i = 0; i < 8; ++i) fx.explosion[static_cast<size_t>(i)] = ab.add(makeExplosionFrame(i, 8), 36, 48);
  for (int i = 0; i < 4; ++i) fx.fire[static_cast<size_t>(i)] = ab.add(makeFlame(i), 7, 21);
  const int flashSizes[3] = {10, 18, 30};
  for (int i = 0; i < 3; ++i) fx.flash[static_cast<size_t>(i)] = ab.add(makeFlash(flashSizes[i]), flashSizes[i] / 2, flashSizes[i] / 2);
  fx.smoke = ab.add(makePuff(36, {92, 88, 82, 255}, 71, 0.55f), 18, 18);
  fx.dust = ab.add(makePuff(28, {128, 108, 80, 255}, 77, 0.6f), 14, 18);
  Image spark(3, 3);
  for (auto& p : spark.px) p = {255, 226, 150, 255};
  fx.spark = ab.add(std::move(spark), 1, 1);
  fx.craterSmall = ab.add(makeCrater(30, 11, false), 15, 7);
  fx.craterLarge = ab.add(makeCrater(54, 13, false), 27, 13);
  fx.scorch = ab.add(makeCrater(84, 17, true), 42, 21);
}




// ---------------------------------------------------------------------------
// Structures. One voxel = 1/12 tile, so a footprint of W x H tiles is
// 12W x 12H voxels. Baked once (they don't turn), supersampled.
// ---------------------------------------------------------------------------


// A pitched roof along X over [x0,x1) x [y0,y1), eaves at z.
void pitchedRoofX(VoxelModel& m, int x0, int y0, int x1, int y1, int z, uint8_t c, uint8_t ridge) {
  const int half = (y1 - y0) / 2;
  for (int i = 0; i <= half; ++i) {
    m.box(x0, y0 + i, z + i, x1, y1 - i, z + i + 1, c);
  }
  m.box(x0, y0 + half, z + half, x1, y0 + half + 1 + (y1 - y0) % 2, z + half + 1, ridge);
}

void windowsAlongX(VoxelModel& m, int x0, int x1, int y, int z, int step, uint8_t c = WINDOW) {
  for (int x = x0; x < x1; x += step) m.box(x, y, z, x + 2, y + 1, z + 2, c);
}
void windowsAlongY(VoxelModel& m, int y0, int y1, int x, int z, int step, uint8_t c = WINDOW) {
  for (int y = y0; y < y1; y += step) m.box(x, y, z, x + 1, y + 2, z + 2, c);
}


void sandbagRow(VoxelModel& m, int x0, int y0, int x1, int y1, int h) {
  m.box(x0, y0, 0, x1, y1, h, SANDBAG);
  for (int z = 0; z < h; ++z)  // staggered bags
    for (int y = y0; y < y1; ++y)
      for (int x = x0; x < x1; ++x)
        if (((x + y + (z % 2) * 2) % 4) == 0) m.set(x, y, z, SANDBAG_DARK);
}

// How an army builds (the "buildings" family of its look): Soviet works in
// timber and brick, British and American ones in brick and canvas, German
// ones in concrete. Guns by the family of their artillery.
bool timber(const FactionLook& l) { return l.buildings == ArtStyle::Soviet; }
bool western(const FactionLook& l) { return l.buildings == ArtStyle::British || l.buildings == ArtStyle::American; }
bool sovietGun(const FactionLook& l) { return l.styleFor("guns") == ArtStyle::Soviet; }

VoxelModel makeYard(const FactionLook& look) {
  VoxelModel m(48, 36, 34);
  m.box(0, 0, 0, 48, 36, 1, CONCRETE_DARK);              // concrete apron
  weather(m, CONCRETE_DARK, SOOT, CONCRETE, 11, 10, 12);
  // Main assembly hall (back), big doors facing the front (+Y).
  m.box(2, 2, 1, 30, 20, 13, CONCRETE);
  weather(m, CONCRETE, CONCRETE_DARK, CONCRETE_LIGHT, 12);
  if (timber(look)) pitchedRoofX(m, 1, 1, 31, 21, 13, ROOF, ROOF_DARK);
  else {
    m.box(1, 1, 13, 31, 21, 15, ROOF);                    // flat roof with skylights
    for (int x = 4; x < 28; x += 6) m.box(x, 6, 15, x + 3, 16, 16, WINDOW);
  }
  m.box(8, 19, 1, 22, 20, 11, STEEL_DARK);                // hangar door
  for (int x = 9; x < 22; x += 3) m.box(x, 20, 1, x + 1, 21, 11, STEEL);
  windowsAlongY(m, 4, 18, 30, 7, 4);
  // Office block (front right) with lit windows.
  m.box(32, 18, 1, 46, 32, 10, timber(look) ? BRICK : CONCRETE_LIGHT);
  if (timber(look)) weather(m, BRICK, BRICK_DARK, BRICK, 13);
  m.box(31, 17, 10, 47, 33, 11, ROOF_DARK);
  windowsAlongX(m, 34, 45, 32, 6, 4, WINDOW_LIT);
  windowsAlongY(m, 20, 31, 46, 6, 4);
  m.box(36, 31, 10, 42, 33, 11, TEAM);                    // team panel on the roof edge
  // Gantry crane over the yard.
  for (int x : {33, 45}) m.box(x, 2, 1, x + 1, 3, 30, STEEL_DARK);
  m.box(33, 2, 29, 46, 3, 31, STEEL);
  m.box(38, 2, 26, 39, 3, 29, STEEL_DARK);                // hook
  // Stacks of material and a fuel drum cluster on the apron.
  m.box(4, 25, 1, 12, 32, 4, WOOD);
  m.box(5, 26, 4, 11, 31, 6, WOOD_DARK);
  for (int i = 0; i < 4; ++i) cylinder(m, 18.5f + (i % 2) * 3, 27.5f + (i / 2) * 3, 1.3f, 1, 5, RUST);
  // Flag.
  m.box(26, 30, 1, 27, 31, 22, STEEL_DARK);
  m.box(27, 30, 18, 32, 31, 22, TEAM);
  return m;
}

VoxelModel makePowerStation(const FactionLook& look) {
  VoxelModel m(24, 24, 44);
  m.box(0, 0, 0, 24, 24, 1, CONCRETE_DARK);
  m.box(2, 6, 1, 20, 22, 14, timber(look) ? BRICK : CONCRETE);
  weather(m, timber(look) ? BRICK : CONCRETE, timber(look) ? BRICK_DARK : CONCRETE_DARK, timber(look) ? BRICK : CONCRETE_LIGHT, 21);
  pitchedRoofX(m, 1, 5, 21, 23, 14, ROOF, ROOF_DARK);
  windowsAlongX(m, 4, 19, 22, 6, 4, WINDOW_LIT);
  windowsAlongY(m, 8, 21, 20, 6, 4);
  // Two tall chimneys, sooty at the top.
  for (float cx : {6.0f, 13.0f}) {
    cylinder(m, cx, 3.5f, 2.2f, 1, 42, timber(look) ? BRICK_DARK : CONCRETE_DARK);
    cylinder(m, cx, 3.5f, 2.2f, 36, 42, SOOT);
  }
  // Transformer yard.
  m.box(20, 2, 1, 23, 8, 6, STEEL_DARK);
  m.box(21, 3, 6, 22, 7, 9, STEEL);
  m.box(8, 22, 1, 13, 23, 9, TEAM);  // team-painted doors
  return m;
}

VoxelModel makeRefinery(const FactionLook& look) {
  VoxelModel m(36, 36, 26);
  m.box(0, 0, 0, 36, 36, 1, CONCRETE_DARK);
  weather(m, CONCRETE_DARK, SOOT, CONCRETE, 31, 16, 6);
  // Three storage tanks.
  const struct { float x, y, r; int h; } tanks[] = {{8, 8, 6.0f, 18}, {21, 7, 5.0f, 15}, {8, 22, 5.0f, 15}};
  for (const auto& t : tanks) {
    cylinder(m, t.x, t.y, t.r, 1, t.h, timber(look) ? TANK_PAINT : CONCRETE_LIGHT);
    cylinder(m, t.x, t.y, t.r - 1, t.h, t.h + 1, TANK_PAINT_DARK);  // roof
    cylinder(m, t.x, t.y, t.r, t.h - 3, t.h - 2, TEAM);            // team band
  }
  weather(m, TANK_PAINT, RUST, TANK_PAINT_DARK, 32, 14, 10);
  weather(m, CONCRETE_LIGHT, RUST, CONCRETE, 33, 12, 10);
  // Pipes between the tanks and the pump house.
  m.box(8, 14, 3, 9, 30, 4, STEEL_DARK);
  m.box(8, 29, 3, 30, 30, 4, STEEL_DARK);
  m.box(21, 12, 3, 22, 30, 4, STEEL_DARK);
  // Pump house and loading bay at the front (where trucks unload).
  m.box(20, 18, 1, 34, 30, 10, timber(look) ? WOOD : CONCRETE);
  pitchedRoofX(m, 19, 17, 35, 31, 10, ROOF, ROOF_DARK);
  m.box(24, 30, 1, 30, 31, 7, STEEL_DARK);
  m.box(14, 32, 1, 34, 36, 2, CONCRETE);  // loading apron
  for (int x = 15; x < 34; x += 6) m.box(x, 33, 2, x + 3, 35, 4, RUST);  // drums
  return m;
}

// --- The 9.6 economy -------------------------------------------------------------
// Post office (2x2): a small brick office under a hipped roof, a telegraph
// pole and its wires, mail sacks by the door and a posting box in team colour.
VoxelModel makePostOffice(const FactionLook& look) {
  VoxelModel m(24, 24, 28);
  m.box(0, 0, 0, 24, 24, 1, EARTH);
  const uint8_t wall = timber(look) ? WOOD : western(look) ? BRICK : PLASTER;
  m.box(3, 3, 1, 21, 16, 10, wall);
  weather(m, WOOD, WOOD_DARK, WOOD, 961, 30, 0);
  weather(m, BRICK, BRICK_DARK, BRICK, 962);
  weather(m, PLASTER, PLASTER_DARK, PLASTER, 963);
  pitchedRoofX(m, 2, 2, 22, 17, 10, western(look) ? ROOF_DARK : TILE_ROOF, western(look) ? ROOF : TILE_ROOF_DARK);
  windowsAlongX(m, 5, 20, 16, 5, 6, WINDOW_LIT);
  m.box(10, 16, 1, 14, 17, 8, WOOD_DARK);             // door
  m.box(8, 16, 8, 16, 18, 10, TEAM);                  // the sign over it
  m.box(9, 17, 9, 15, 18, 10, MARK_WHITE);
  m.box(17, 18, 1, 19, 20, 5, TEAM);                  // posting box
  m.box(17, 18, 5, 19, 20, 6, TEAM_DARK);
  for (int i = 0; i < 3; ++i) m.box(4 + i * 2, 18 + (i % 2), 1, 6 + i * 2, 20 + (i % 2), 3, CANVAS);  // mail sacks
  m.box(5, 19, 3, 7, 20, 4, CANVAS_DARK);
  m.box(20, 20, 1, 21, 21, 26, WOOD_DARK);            // telegraph pole
  m.box(18, 20, 23, 23, 21, 24, WOOD_DARK);           // cross-arm
  m.set(18, 20, 24, MARK_WHITE);
  m.set(22, 20, 24, MARK_WHITE);
  m.box(4, 5, 10, 5, 6, 16, BRICK_DARK);              // chimney
  return m;
}

// Logistics warehouse (3x2): a long shed under a barrel roof, loading doors
// on a raised dock, stacked crates and drums, a lamp over the yard.
VoxelModel makeLogisticsWarehouse(const FactionLook& look) {
  VoxelModel m(36, 24, 24);
  m.box(0, 0, 0, 36, 24, 1, CONCRETE_DARK);
  weather(m, CONCRETE_DARK, SOOT, CONCRETE, 971, 16, 6);
  const uint8_t wall = timber(look) ? WOOD : BRICK;
  m.box(2, 2, 1, 34, 16, 9, wall);
  weather(m, WOOD, WOOD_DARK, WOOD, 972, 30, 0);
  weather(m, BRICK, BRICK_DARK, BRICK, 973);
  // Barrel roof: corrugated sheets curved over the span.
  for (int y = 1; y < 17; ++y) {
    const float t = (y - 9.0f) / 8.0f;
    const int h = 9 + static_cast<int>(5.0f * std::sqrt(std::max(0.0f, 1.0f - t * t)) + 0.5f);
    for (int x = 1; x < 35; ++x) {
      for (int z = 9; z < h; ++z)
        if (y > 1 && y < 16 && (x == 1 || x == 34)) m.set(x, y, z, wall);  // gable ends
      m.set(x, y, h, (x % 4 == 0) ? STEEL_DARK : STEEL);
    }
  }
  weather(m, STEEL, RUST, STEEL, 974, 10, 0);
  m.box(2, 16, 1, 34, 19, 3, CONCRETE);               // the dock
  for (int x = 5; x < 32; x += 9) {
    m.box(x, 15, 3, x + 6, 17, 8, STEEL_DARK);         // roller doors
    m.box(x, 16, 8, x + 6, 17, 9, TEAM);
  }
  // Crates and drums on the dock and in the yard.
  m.box(3, 17, 3, 6, 19, 5, WOOD);
  m.box(3, 17, 5, 5, 19, 7, WOOD_DARK);
  m.box(14, 17, 3, 17, 19, 5, WOOD);
  m.box(23, 20, 1, 27, 23, 3, WOOD);
  m.box(24, 20, 3, 26, 22, 5, WOOD_DARK);
  for (int x = 29; x < 35; x += 2) cylinder(m, x + 0.5f, 21.5f, 1.0f, 1, 4, (x % 4) ? RUST : TANK_PAINT_DARK);
  m.box(8, 20, 1, 20, 23, 2, CANVAS_DARK);            // a tarpaulin over stores
  m.box(9, 20, 2, 19, 23, 4, CANVAS);
  m.box(1, 20, 1, 2, 21, 14, STEEL_DARK);             // lamp post
  m.box(1, 20, 14, 4, 21, 15, STEEL_DARK);
  m.set(3, 20, 13, LAMP);
  return m;
}

// Logistics office (3x3): what a side puts up on a logistics point it has
// taken. A hut with an awning, a fenced yard of stores, fuel drums, a flag.
VoxelModel makeLogisticsOffice(const FactionLook& look) {
  VoxelModel m(36, 36, 30);
  m.box(0, 0, 0, 36, 36, 1, EARTH);
  weather(m, EARTH, EARTH_DARK, EARTH, 981, 22, 0);
  const uint8_t wall = timber(look) ? WOOD : western(look) ? CANVAS : CONCRETE;
  m.box(3, 3, 1, 21, 15, 9, wall);
  weather(m, WOOD, WOOD_DARK, WOOD, 982, 30, 0);
  weather(m, CONCRETE, CONCRETE_DARK, CONCRETE_LIGHT, 983);
  pitchedRoofX(m, 2, 2, 22, 16, 9, western(look) ? CANVAS_DARK : ROOF, western(look) ? CANVAS : ROOF_DARK);
  windowsAlongX(m, 5, 20, 15, 5, 6);
  m.box(11, 15, 1, 14, 16, 7, WOOD_DARK);             // door
  // Awning over the counter.
  m.box(5, 16, 8, 20, 20, 9, CANVAS);
  m.box(5, 19, 1, 6, 20, 8, WOOD_DARK);
  m.box(19, 19, 1, 20, 20, 8, WOOD_DARK);
  m.box(7, 17, 1, 18, 19, 4, WOOD);                   // the counter
  // Stores: rows of crates under tarpaulins, a stack of drums.
  for (int y = 4; y < 14; y += 5) {
    m.box(24, y, 1, 33, y + 4, 4, WOOD);
    m.box(25, y, 4, 32, y + 3, 6, WOOD_DARK);
    m.box(24, y, 6, 33, y + 4, 7, (y % 2) ? CANVAS : CANVAS_DARK);
  }
  for (int i = 0; i < 6; ++i)
    cylinder(m, 25.5f + (i % 3) * 3.0f, 18.5f + (i / 3) * 3.0f, 1.2f, 1, 5, (i % 2) ? RUST : TANK_PAINT_DARK);
  cylinder(m, 27.0f, 20.0f, 1.2f, 5, 8, TANK_PAINT);
  // A loading ramp at the front where the trucks pull up.
  m.box(4, 28, 1, 26, 34, 2, CONCRETE_DARK);
  m.box(6, 29, 2, 10, 32, 4, WOOD);
  m.box(12, 29, 2, 15, 33, 3, CANVAS);
  // Fence posts round the yard.
  for (int x = 1; x < 36; x += 5) {
    m.box(x, 0, 1, x + 1, 1, 5, WOOD_DARK);
    if (x < 3 || x > 28) m.box(x, 35, 1, x + 1, 36, 5, WOOD_DARK);
  }
  for (int y = 5; y < 36; y += 5) {
    m.box(0, y, 1, 1, y + 1, 5, WOOD_DARK);
    m.box(35, y, 1, 36, y + 1, 5, WOOD_DARK);
  }
  // The flag: whose point this is, from a long way off.
  m.box(31, 26, 1, 32, 27, 28, STEEL_DARK);
  m.box(23, 26, 21, 31, 27, 27, TEAM);
  m.box(23, 26, 23, 31, 27, 25, TEAM_LIGHT);
  return m;
}

// An American barracks: two Quonset huts, corrugated half-cylinders end on,
// a sandbagged doorway and a flag.
VoxelModel makeQuonsetBarracks(const FactionLook&) {
  VoxelModel m(36, 24, 26);
  m.box(0, 0, 0, 36, 24, 1, EARTH);
  weather(m, EARTH, EARTH_DARK, EARTH, 43, 22, 0);
  for (int hut = 0; hut < 2; ++hut) {
    // Long axis front to back (+Y), the curve across X, the door in the front end.
    const float cx = 9.5f + hut * 16.0f, r = 7.4f;
    const int y0 = 3, y1 = 19;
    for (int x = static_cast<int>(cx - r); x <= static_cast<int>(cx + r); ++x) {
      const float t = (x + 0.5f - cx) / r;
      if (std::abs(t) > 1.0f) continue;
      const int h = 1 + static_cast<int>(r * 1.1f * std::sqrt(1.0f - t * t) + 0.5f);
      for (int y = y0; y < y1; ++y)
        for (int z = 1; z < h; ++z)
          if (y == y0 || y == y1 - 1 || z == h - 1 || std::abs(t) > 0.92f)
            m.set(x, y, z, (y == y0 || y == y1 - 1) ? WOOD : ((y % 3 == 0) ? STEEL_DARK : ROOF));
    }
    const int dx = static_cast<int>(cx);
    m.box(dx - 2, y1 - 1, 1, dx + 2, y1, 6, WOOD_DARK);             // the door in the front end
    m.box(dx - 5, y1 - 1, 3, dx - 3, y1, 5, WINDOW);
    m.box(dx + 3, y1 - 1, 3, dx + 5, y1, 5, WINDOW);
    m.box(dx, y0 + 1, 8, dx + 1, y0 + 2, 12, STEEL_DARK);            // stove pipe at the back
  }
  weather(m, ROOF, ROOF_DARK, ROOF_LIGHT, 44, 16, 8);
  sandbagRow(m, 5, 20, 8, 23, 3);
  sandbagRow(m, 13, 20, 16, 23, 3);
  m.box(31, 19, 1, 32, 20, 20, STEEL_DARK);                          // flag pole
  m.box(32, 19, 15, 35, 20, 20, TEAM);
  return m;
}

VoxelModel makeBarracks(const FactionLook& look) {
  if (look.buildings == ArtStyle::American) return makeQuonsetBarracks(look);
  VoxelModel m(36, 24, 26);
  m.box(0, 0, 0, 36, 24, 1, EARTH);
  // Long hut.
  m.box(2, 3, 1, 34, 17, 10, timber(look) ? WOOD : CONCRETE);
  weather(m, WOOD, WOOD_DARK, WOOD, 41, 30, 0);
  weather(m, CONCRETE, CONCRETE_DARK, CONCRETE_LIGHT, 42);
  pitchedRoofX(m, 1, 2, 35, 18, 10, ROOF, ROOF_DARK);
  windowsAlongX(m, 4, 33, 17, 5, 5);
  m.box(16, 17, 1, 20, 18, 8, WOOD_DARK);          // door
  // Sandbagged entrance and a small parade ground.
  sandbagRow(m, 12, 19, 15, 23, 3);
  sandbagRow(m, 21, 19, 24, 23, 3);
  m.box(30, 19, 1, 31, 20, 20, STEEL_DARK);        // flag pole
  m.box(31, 19, 15, 35, 20, 20, TEAM);
  return m;
}

VoxelModel makeFactory(const FactionLook& look) {
  VoxelModel m(48, 36, 36);
  m.box(0, 0, 0, 48, 36, 1, CONCRETE_DARK);
  weather(m, CONCRETE_DARK, SOOT, CONCRETE, 51, 18, 6);
  const uint8_t wall = timber(look) ? BRICK : CONCRETE;
  m.box(2, 2, 1, 46, 26, 16, wall);
  weather(m, wall, timber(look) ? BRICK_DARK : CONCRETE_DARK, timber(look) ? BRICK : CONCRETE_LIGHT, 52);
  // Saw-tooth roof: a row of north-lit ridges.
  for (int y = 2; y < 26; y += 6)
    for (int i = 0; i < 6; ++i) {
      m.box(1, y + i, 16, 47, y + i + 1, 16 + (5 - i) / 1, ROOF);
      m.box(1, y, 16, 47, y + 1, 22, WINDOW);  // glazing on the steep side
    }
  // Big doors for tanks on the front.
  m.box(14, 25, 1, 34, 27, 13, STEEL_DARK);
  for (int x = 15; x < 34; x += 4) m.box(x, 26, 1, x + 1, 27, 13, STEEL);
  m.box(14, 25, 13, 34, 27, 15, TEAM);
  windowsAlongY(m, 4, 24, 46, 8, 4);
  // Chimney.
  cylinder(m, 42.5f, 6.5f, 2.0f, 16, 34, wall);
  cylinder(m, 42.5f, 6.5f, 2.0f, 30, 34, SOOT);
  // Finished hull on the apron.
  m.box(36, 29, 1, 44, 34, 4, TANK_PAINT_DARK);
  m.box(38, 30, 4, 42, 33, 6, TANK_PAINT);
  return m;
}

// An observation tower: timber legs braced in X, a railed platform and a roof,
// about eleven metres to the ridge (9.20: it stood nearly seventeen).
VoxelModel makeWatchtower(const FactionLook& look) {
  VoxelModel m(12, 12, 28);
  for (int x : {2, 9})
    for (int y : {2, 9}) m.box(x, y, 0, x + 1, y + 1, 20, WOOD_DARK);  // legs
  for (int z = 5; z < 19; z += 7) {                                   // cross braces
    m.box(2, 2, z, 10, 3, z + 1, WOOD);
    m.box(2, 9, z, 10, 10, z + 1, WOOD);
  }
  m.box(1, 1, 18, 11, 11, 20, WOOD);          // platform
  m.box(1, 1, 20, 11, 2, 22, WOOD_DARK);      // railing
  m.box(1, 10, 20, 11, 11, 22, WOOD_DARK);
  m.box(0, 0, 25, 12, 12, 26, ROOF);          // roof
  m.box(2, 2, 26, 10, 10, 27, ROOF_DARK);
  for (int x : {1, 10})
    for (int y : {1, 10}) m.box(x, y, 20, x + 1, y + 1, 25, WOOD_DARK);
  m.box(5, 5, 26, 7, 7, 28, TEAM);
  (void)look;
  return m;
}

VoxelModel makeAtGunPit(const FactionLook&) {
  VoxelModel m(24, 24, 8);
  // A ring of sandbags round a shallow pit.
  for (int y = 0; y < 24; ++y)
    for (int x = 0; x < 24; ++x) {
      const float dx = x + 0.5f - 12, dy = y + 0.5f - 12;
      const float d = std::sqrt(dx * dx + dy * dy);
      if (d < 11.5f) m.set(x, y, 0, d < 8.0f ? EARTH_DARK : EARTH);
      if (d >= 8.5f && d < 11.5f && !(dy > 6 && std::abs(dx) < 2.5f)) {  // gap at the back for the crew
        const int h = 3 + ((x * 7 + y * 3) % 3 == 0);
        for (int z = 1; z <= h; ++z) m.set(x, y, z, ((x + y + z) % 3) ? SANDBAG : SANDBAG_DARK);
      }
    }
  return m;
}

// A minefield as its own side sees it: turned earth over the charges and a
// warning sign on a stake (9.15).
VoxelModel makeMinefield(const FactionLook&) {
  VoxelModel m(24, 24, 12);
  const int mounds[5][2] = {{5, 6}, {14, 4}, {9, 13}, {18, 15}, {6, 19}};
  for (const auto& c : mounds)
    for (int y = c[1] - 2; y <= c[1] + 2; ++y)
      for (int x = c[0] - 2; x <= c[0] + 2; ++x) {
        const int d = std::abs(x - c[0]) + std::abs(y - c[1]);
        if (d <= 3 && x >= 0 && y >= 0 && x < 24 && y < 24) m.set(x, y, 0, d <= 1 ? EARTH_DARK : EARTH);
        if (d == 0) m.set(x, y, 1, EARTH_DARK);
      }
  m.box(19, 5, 0, 20, 6, 9, WOOD_DARK);   // the stake
  m.box(17, 5, 6, 23, 6, 10, MARK_WHITE);  // the sign
  m.box(18, 5, 7, 22, 6, 9, MARK_RED);
  return m;
}

// A liaison post: a sandbagged dugout, a radio truck's tent, a tall aerial and an
// air-recognition panel pegged out on the grass for the pilots (9.14).
VoxelModel makeAirPost(const FactionLook& look) {
  VoxelModel m = makeAtGunPit(look);
  m.box(6, 6, 1, 18, 18, 1, EARTH_DARK);
  m.box(7, 7, 1, 16, 14, 4, CANVAS);                   // the tent
  m.box(8, 8, 4, 15, 13, 5, CANVAS_DARK);
  m.box(10, 9, 5, 13, 12, 6, CANVAS_DARK);
  m.box(15, 15, 1, 18, 18, 3, WOOD);                   // radio sets on crates
  m.box(15, 15, 3, 17, 17, 4, STEEL_DARK);
  m.box(4, 18, 1, 5, 19, 14, STEEL_DARK);              // the aerial
  m.box(3, 17, 13, 6, 20, 13, STEEL);
  for (int i = 0; i < 6; ++i) {                        // recognition panel: a white cross
    m.set(18 + i / 2, 3 + i / 2, 0, MARK_WHITE);
    m.set(20 - i / 2 + 1, 3 + i / 2, 0, MARK_WHITE);
  }
  m.box(7, 15, 1, 9, 17, 6, WOOD_DARK);                // flagpole
  m.box(9, 15, 5, 12, 16, 6, TEAM);
  return m;
}

// Sandbags, wire and hedgehogs as one piece (the sidebar picture and the body).
VoxelModel makeSandbagPiece(const FactionLook&) { return makeSandbagLine(5); }
VoxelModel makeWirePiece(const FactionLook&) { return makeWireLine(5); }
VoxelModel makeHedgehogPiece(const FactionLook&) { return makeHedgehogs(0); }
VoxelModel makeStoneBridgePiece(const FactionLook&) { return makeBridgeSpan(5, false); }
VoxelModel makeWoodBridgePiece(const FactionLook&) { return makeBridgeSpan(5, true); }

// 9.29: the three knocked-about looks of a model as mesh-only frames (a blank pixel in the atlas: the 3D view draws
// the model; the classic view keeps the intact sprite).
std::array<int, 3> addDamageStates(AtlasBuilder& ab, const std::string& name, const VoxelModel& body, const VoxelPalette& pal,
                                   const BakeOptions& o, Wreckage kind) {
  std::array<int, 3> out{-1, -1, -1};
  const int vpt = std::max(1, static_cast<int>(std::lround(1.0f / o.voxelTiles)));
  uint32_t seed = 2166136261u;
  for (char c : name) seed = (seed ^ static_cast<uint8_t>(c)) * 16777619u;
  auto intact = std::make_shared<const VoxelModel>(body);  // made when first drawn, from the body as built
  for (int st = 1; st <= 3; ++st) {
    BakeOptions so = o;
    so.shadowAlpha = st == 3 ? 70 : o.shadowAlpha;
    Image blank(1, 1);
    out[static_cast<size_t>(st - 1)] =
        ab.add(std::move(blank), 0, 0,
               VoxelSourceCache::lazy([intact, st, seed, kind, vpt] { return damagedLook(*intact, st, seed, kind, vpt); }, pal, so), 0.0f);
  }
  return out;
}

// Field works that are not buildings: no knocked-about looks (they just go when destroyed).
bool hasDamageStates(const std::string& name) {
  for (const char* n : {"sandbags", "wire", "traps", "mines", "trench", "fence"})
    if (name == n) return false;
  return true;
}

// Bakes a structure: one view for the body, and 16 facings of its turret if any.
void addStructure(AtlasBuilder& ab, SpriteCatalog& cat, const std::string& name, const std::function<VoxelModel(const FactionLook&)>& make,
                  VoxelModel (*turret)(const FactionLook&) = nullptr, float voxelTiles = kStructureVoxel) {
  // An art pack's German building that has no British version stands in for
  // the British too (artFor falls back to "@ger", winter and desert included),
  // rather than a voxel building among the pack's ones.
  const bool packFirst = cat.units.count(name + "@" + firstLook().id) > 0;
  for (const FactionLook& look : looks()) {
    if (cat.units.count(name + "@" + look.id)) continue;  // an art pack provides it
    if (packFirst && look.id != firstLook().id && look.buildings != ArtStyle::Soviet) continue;
    // Only what an army fields (0.9.9): the first look is the stand-in for everyone
    // (civilian buildings and art lookups fall back to it), so it keeps the lot.
    if (look.id != firstLook().id && !wantedArt(name, look.id, false)) continue;
    const VoxelPalette pal = makePalette(look);
    const VoxelModel body = make(look);
    const VoxelModel turretModel = turret ? turret(look) : VoxelModel();
    dumpModel(name, look, body, turret ? &turretModel : nullptr, turretModel.sizeX() / 2.0f, turretModel.sizeY() / 2.0f, pal);
    UnitArt art;
    art.body.facings = 1;
    art.body.animFrames = 1;
    art.body.first = static_cast<int>(ab.count());
    BakeOptions o = unitBake(voxelTiles);
    o.pivotX = body.sizeX() / 2.0f;
    o.pivotY = body.sizeY() / 2.0f;
    o.shadowAlpha = 110;
    BakedSprite s = bakeVoxels(body, pal, o);
    ab.add(std::move(s.image), s.anchorX, s.anchorY, VoxelSourceCache().get(body, pal, o), 0.0f);
    if (hasDamageStates(name))
      art.states = addDamageStates(ab, name, body, pal, o,
                                   name.rfind("bridge", 0) == 0 || name.rfind("viaduct", 0) == 0 ? Wreckage::Bridge : Wreckage::Building);
    if (turret) {
      const VoxelModel t = turret(look);
      art.hasTurret = true;
      art.turretOffset = 0;
      art.turret.facings = 16;
      art.turret.first = static_cast<int>(ab.count());
      VoxelSourceCache turretSources;
      for (int f = 0; f < 16; ++f) {
        BakeOptions to = unitBake(voxelTiles);
        to.yawRadians = static_cast<float>(f) * kTwoPi / 16.0f;
        to.pivotX = t.sizeX() / 2.0f;
        to.pivotY = t.sizeY() / 2.0f;
        to.shadow = false;
        BakedSprite ts = bakeVoxels(t, pal, to);
        ab.add(std::move(ts.image), ts.anchorX, ts.anchorY, turretSources.get(t, pal, to), to.yawRadians);
      }
    }
    cat.units[name + "@" + look.id] = art;
  }
}

// --- Ground decals for the economy and fortifications -------------------------
// Diamond tile helpers: (u, v) in [0,1]^2 across the tile, mapped to a 64x32 image.
template <class F>
Image tileDecal(F shade) {
  const int W = 64, H = 32;
  Image img(W, H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      // Inverse of the diamond: screen (x, y) -> tile (u, v).
      const float sx = (x + 0.5f - W / 2.0f) / (W / 2.0f), sy = (y + 0.5f) / (H / 2.0f) - 1.0f;
      const float u = (sx + sy) * 0.5f + 0.5f, v = (sy - sx) * 0.5f + 0.5f;
      if (u < 0 || v < 0 || u > 1 || v > 1) continue;
      img.at(x, y) = shade(u, v, x, y);
    }
  return img;
}

// A trench segment. `mask`: bit 0 = joins +X neighbour, 1 = +Y, 2 = -X, 3 = -Y.
Image makeTrenchDecal(int mask) {
  return tileDecal([&](float u, float v, int x, int y) -> Rgba {
    // Distance to the trench's centre line(s).
    const float cu = u - 0.5f, cv = v - 0.5f;
    float d = std::sqrt(cu * cu + cv * cv);  // the hub
    if (mask & 1 && u >= 0.5f) d = std::min(d, std::abs(cv));
    if (mask & 4 && u <= 0.5f) d = std::min(d, std::abs(cv));
    if (mask & 2 && v >= 0.5f) d = std::min(d, std::abs(cu));
    if (mask & 8 && v <= 0.5f) d = std::min(d, std::abs(cu));
    const float n = fbm2(x * 0.3f, y * 0.5f, 900u + static_cast<uint32_t>(mask));
    const float dd = d + (n - 0.5f) * 0.06f;
    if (mask == 0 && d > 0.3f) return {0, 0, 0, 0};
    if (dd < 0.12f) {  // the dug channel: dark, deeper in the middle
      const float k = 0.45f + dd * 2.5f + n * 0.2f;
      return {u8(62 * k), u8(50 * k), u8(38 * k), 245};
    }
    if (dd < 0.21f) {  // parapet of thrown-up earth and sandbags
      const bool bag = hash2(x / 2, y, 77) % 4 == 0;
      const float k = 0.9f + n * 0.3f;
      return bag ? Rgba{u8(140 * k), u8(124 * k), u8(92 * k), 240} : Rgba{u8(112 * k), u8(92 * k), u8(66 * k), 230};
    }
    if (dd < 0.27f) return {u8(96 + n * 20), u8(80 + n * 16), 58, u8((0.27f - dd) / 0.06f * 170)};
    return {0, 0, 0, 0};
  });
}

// River ice (9.11). Variant 0 is the sheet itself, one flat grey-white
// diamond (the classic view lays it tile by tile; the 3D view draws solid
// quads instead). Variants 1-3 are patches laid over it: drifts of snow and
// dark cracks, transparent elsewhere, so there are no seams to show.
Image makeIceDecal(int variant) {
  if (variant == 0) return tileDecal([&](float, float, int, int) -> Rgba { return {198, 212, 220, 255}; });
  const uint32_t sd = 1300u + static_cast<uint32_t>(variant) * 17u;
  return tileDecal([&](float u, float v, int, int) -> Rgba {
    const float du = u - 0.5f, dv = v - 0.5f;
    const float r = std::sqrt(du * du + dv * dv) * 2.0f;  // 0 at the middle, 1 at the edges' midpoints
    const float n = fbm2(u * 2.5f + variant * 1.7f, v * 2.5f, sd + 5);
    const float a = std::clamp((0.75f - r) * 3.0f + (n - 0.5f) * 1.6f, 0.0f, 1.0f);
    return {230, 236, 241, u8(a * 120)};
  });
}

Image makeOilDecal(int variant) {
  return tileDecal([&](float u, float v, int x, int y) -> Rgba {
    const float n = fbm2(x * 0.16f + variant * 13.0f, y * 0.32f, 600u + static_cast<uint32_t>(variant));
    const float edge = std::min({u, v, 1 - u, 1 - v}) * 4.0f;  // fade at the tile edge
    const float a = std::clamp((n - 0.38f) * 3.2f, 0.0f, 1.0f) * std::clamp(edge + 0.35f, 0.0f, 1.0f);
    if (a <= 0.02f) return {0, 0, 0, 0};
    const float sheen = std::pow(std::clamp(n - 0.7f, 0.0f, 1.0f) * 3.3f, 3.0f);
    return {u8(18 + 70 * sheen), u8(16 + 60 * sheen), u8(14 + 76 * sheen), u8(a * 225)};
  });
}

// Rubble left by a destroyed building, `size` tiles across.
Image makeRubble(int size, uint32_t seed) {
  const int W = 64 * size, H = 32 * size;
  Image img(W, H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const float dx = (x + 0.5f) / W - 0.5f, dy = (y + 0.5f) / H - 0.5f;
      const float n = fbm2(x * 0.12f, y * 0.24f, seed);
      const float d = (std::abs(dx) + std::abs(dy)) * 2.0f + (n - 0.5f) * 0.4f;  // a diamond
      if (d >= 1.0f) continue;
      const uint32_t h = hash2(x / 2, y / 2, seed);
      const bool chunk = h % 7 == 0 && d < 0.85f;
      const float k = chunk ? 0.9f + (h % 50) / 100.0f : 0.35f + n * 0.35f;
      const Rgba c = chunk ? Rgba{u8(120 * k), u8(116 * k), u8(108 * k), 255}   // broken concrete
                           : Rgba{u8(60 * k), u8(54 * k), u8(48 * k), u8(220 * std::min(1.0f, (1.0f - d) * 4))};  // soot and ash
      img.at(x, y) = c;
    }
  return img;
}

void addEconomyDecals(AtlasBuilder& ab, SpriteCatalog& cat) {
  for (int m = 0; m < 16; ++m) cat.trench[static_cast<size_t>(m)] = ab.add(makeTrenchDecal(m), 32, 16);
  for (int v = 0; v < 4; ++v) cat.oil[static_cast<size_t>(v)] = ab.add(makeOilDecal(v), 32, 16);
  for (int v = 0; v < 4; ++v) cat.ice[static_cast<size_t>(v)] = ab.add(makeIceDecal(v), 32, 16);
  for (int s = 0; s < 3; ++s) cat.rubble[static_cast<size_t>(s)] = ab.add(makeRubble(s + 2, 70u + s), 32 * (s + 2), 16 * (s + 2));
}

// --- PNG overrides and export ---------------------------------------------------
// Team colour travels through PNG files as pure magenta: (v, 0, v) is team
// colour at brightness v. Inside the engine it is red with alpha kTeamAlpha.
Image toPngColours(const Image& src) {
  Image out = src;
  for (Rgba& c : out.px)
    if (c.a == kTeamAlpha) c = {c.r, 0, c.r, 255};
  return out;
}

Image fromPngColours(const Image& src) {
  Image out = src;
  for (Rgba& c : out.px) {
    if (c.a > 128 && c.g < 16 && c.r > 24 && std::abs(static_cast<int>(c.r) - static_cast<int>(c.b)) < 12)
      c = {static_cast<uint8_t>((c.r + c.b) / 2), 0, 0, kTeamAlpha};
    else if (c.a == kTeamAlpha)
      c.a = kTeamAlpha - 1;
  }
  return out;
}

void applyArtOverrides(AtlasBuilder& ab, const SpriteCatalog& cat, const std::string& dir, bool skipUnits = false) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return;
  // Optional anchors: {"units/tank@ger/body_f00_a0": [x, y], ...}
  nlohmann::json anchors = nlohmann::json::object();
  if (std::ifstream in(dir + "/sprites.json"); in) {
    anchors = nlohmann::json::parse(in, nullptr, false);
    if (!anchors.is_object()) {
      PNR_WARN("Art overrides: %s/sprites.json is not valid JSON; using default anchors", dir.c_str());
      anchors = nlohmann::json::object();
    }
  }
  int replaced = 0;
  forEachSprite(cat, [&](const std::string& name, int frame) {
    if (skipUnits && (name.rfind("units/", 0) == 0 || name.rfind("icons/", 0) == 0)) return;  // loaded already
    const std::string path = dir + "/" + name + ".png";
    if (!fs::exists(path, ec)) return;
    Image img;
    if (!img.loadPng(path)) {
      PNR_WARN("Art overrides: can't read %s", path.c_str());
      return;
    }
    int ax = ab.anchorX(frame), ay = ab.anchorY(frame);
    if (anchors.contains(name) && anchors[name].is_array() && anchors[name].size() == 2) {
      ax = anchors[name][0].get<int>();
      ay = anchors[name][1].get<int>();
    } else if (img.w != ab.image(frame).w || img.h != ab.image(frame).h) {
      ax = img.w / 2;  // a new size with no anchor given: stand it on its bottom-centre
      ay = img.h * 3 / 4;
    }
    ab.replace(frame, fromPngColours(img), ax, ay);
    ++replaced;
  });
  if (replaced) PNR_INFO("Art overrides: %d sprites replaced from %s", replaced, dir.c_str());
}

void exportArt(const AtlasBuilder& ab, const SpriteCatalog& cat, const std::string& dir) {
  namespace fs = std::filesystem;
  std::error_code ec;
  nlohmann::json anchors = nlohmann::json::object();
  int written = 0;
  forEachSprite(cat, [&](const std::string& name, int frame) {
    const std::string path = dir + "/" + name + ".png";
    fs::create_directories(fs::path(path).parent_path(), ec);
    if (toPngColours(ab.image(frame)).savePng(path)) ++written;
    anchors[name] = {ab.anchorX(frame), ab.anchorY(frame)};
  });
  std::ofstream(dir + "/sprites.json") << anchors.dump(1) << "\n";
  PNR_INFO("Exported %d sprites to %s", written, dir.c_str());
}


// --- Art packs -------------------------------------------------------------------------
// Loads a pack's units (see art_pack.hpp) straight into the atlas. Units it
// provides are not baked from voxels.
void loadArtPack(AtlasBuilder& ab, SpriteCatalog& cat, const std::string& dir) {
  namespace fs = std::filesystem;
  std::error_code ec;
  std::ifstream in(dir + "/sprites.json");
  if (!in) return;
  const nlohmann::json meta = nlohmann::json::parse(in, nullptr, false);
  if (!meta.is_object() || !meta.contains("_units") || !meta["_units"].is_object()) {
    PNR_WARN("Art pack %s: sprites.json has no _units block", dir.c_str());
    return;
  }
  auto two = [](int v) { return (v < 10 ? std::string("0") : std::string()) + std::to_string(v); };
  struct Want {
    std::string name;
    Image img;
    int ax = 0, ay = 0;
  };
  std::vector<Want> wants;
  std::vector<std::pair<std::string, UnitArt>> arts;
  for (const auto& [key, u] : meta["_units"].items()) {
    if (!u.is_object()) continue;
    UnitArt art;
    const std::string base = "units/" + key + "/";
    auto sheet = [&](SpriteSheet& sh, const std::string& prefix, int facings, int frames, bool single) {
      sh.facings = std::max(1, facings);
      sh.animFrames = std::max(1, frames);
      sh.first = static_cast<int>(ab.count() + wants.size());
      for (int a = 0; a < sh.animFrames; ++a)
        for (int f = 0; f < sh.facings; ++f) {
          std::string n = base + prefix;
          if (!single) n += "_f" + two(f) + (prefix == "turret" || (prefix == "corpse" && sh.animFrames == 1) ? "" : "_a" + std::to_string(a));
          wants.push_back({n, {}, 0, 0});
        }
    };
    const int facings = u.value("facings", 16), frames = u.value("frames", 1);
    sheet(art.body, "body", facings, frames, facings == 1 && frames == 1);
    if (u.contains("walk") && u["walk"].is_array() && u["walk"].size() == 3) {
      art.walkFirst = u["walk"][0].get<int>();
      art.walkFrames = u["walk"][1].get<int>();
      art.walkMs = std::max(20, u["walk"][2].get<int>());
    }
    if (u.contains("shoot") && u["shoot"].is_array() && u["shoot"].size() == 3) {
      art.shootFirst = u["shoot"][0].get<int>();
      art.shootFrames = u["shoot"][1].get<int>();
      art.shootMs = std::max(20, u["shoot"][2].get<int>());
    }
    if (u.contains("turret") && u["turret"].is_object()) {
      art.hasTurret = true;
      art.turretOffset = u["turret"].value("offset", 0.0f);
      sheet(art.turret, "turret", u["turret"].value("facings", 16), 1, false);
    }
    if (u.contains("corpse") && u["corpse"].is_object()) {
      art.hasCorpse = true;
      art.corpseMs = u["corpse"].value("ms", 100);
      sheet(art.corpse, "corpse", u["corpse"].value("facings", 4), u["corpse"].value("frames", 1), false);
    }
    if (fs::exists(dir + "/icons/" + key + ".png", ec)) {
      art.icon = static_cast<int>(ab.count() + wants.size());
      wants.push_back({"icons/" + key, {}, 0, 0});
    }
    arts.push_back({key, art});
  }
  // Read the PNGs on all cores.
  std::atomic<int> missing{0};
  auto work = [&](size_t first, size_t last, size_t, int) {
    for (size_t i = first; i < last; ++i) {
      Want& w = wants[i];
      if (!w.img.loadPng(dir + "/" + w.name + ".png")) {
        w.img = Image(1, 1);
        ++missing;
        continue;
      }
      if (meta.contains(w.name) && meta[w.name].is_array() && meta[w.name].size() == 2) {
        w.ax = meta[w.name][0].get<int>();
        w.ay = meta[w.name][1].get<int>();
      } else {
        w.ax = w.img.w / 2;
        w.ay = w.img.h * 3 / 4;
      }
      w.img = fromPngColours(w.img);
    }
  };
  jobs::system().parallelFor(wants.size(), 4, work, "Read art pack PNG");
  for (Want& w : wants) ab.add(std::move(w.img), w.ax, w.ay);
  for (auto& [key, art] : arts) cat.units[key] = art;
  PNR_INFO("Art pack %s: %zu units, %zu sprites%s", dir.c_str(), arts.size(), wants.size(),
           missing ? (" (" + std::to_string(missing.load()) + " missing)").c_str() : "");
}
}  // namespace

void addArmyArt(ArtOptions& o, const UnitTypeRegistry& types) {
  for (const FactionDef& f : types.factions().all()) {
    if (f.look.is_null()) continue;  // civilians borrow the first look
    FactionLook look;
    std::string why;
    if (!factionLookFromJson(f.id, f.look, look, why)) {
      PNR_WARN("Faction '%s': %s", f.id.c_str(), why.c_str());
      look = FactionLook{};
      look.id = f.id;
    }
    o.factions.push_back(std::move(look));
    // Its looks for one kind of country (9.18): "usa~tropical", found by artFor on such maps.
    for (const auto& [biome, bl] : f.biomeLooks) {
      FactionLook variant;
      if (!factionLookFromJson(f.id + "~" + biome, bl, variant, why)) {
        PNR_WARN("Faction '%s', look for %s: %s", f.id.c_str(), biome.c_str(), why.c_str());
        continue;
      }
      o.factions.push_back(std::move(variant));
    }
  }
  const std::string firstId = o.factions.empty() ? std::string("any") : o.factions.front().id;
  for (const UnitTypeDef& t : types.all()) {
    std::vector<std::string> ids{t.faction};
    // Nobody's (civilians, railway cars): baked once, in the first look, which everything falls back to (9.29).
    if (t.faction == "neutral" && !t.isStructure()) ids.push_back(firstId);
    if (const FactionDef* f = types.factions().get(t.faction))
      for (const auto& [biome, bl] : f->biomeLooks) ids.push_back(t.faction + "~" + biome);
    for (const std::string& id : ids) {
      o.used.push_back(t.model + "@" + id);
      if (t.isStructure()) o.used.push_back(t.model + "_camp@" + id);  // its field-camp form (9.20), where it has one
      if (t.towed()) o.used.push_back(t.model + "_deployed@" + id);   // a towed gun set up to fire (9.22)
      if (t.infantry()) {  // the same men dug in
        o.used.push_back(t.model + "_dug@" + id);
        o.used.push_back(t.model + "_bags@" + id);
      }
    }
  }
}

bool buildPlaceholderArt(SpriteCatalog& cat, std::string& error, const ArtOptions& options) {
  setLooks(options.factions);
  setUsedArt(options.used);
  const VoxelPalette pal = makePalette(firstLook());
  AtlasBuilder ab;
  for (const std::string& dir : options.packDirs) loadArtPack(ab, cat, dir);

  {
    BakeQueue q(ab);
    addUnitModels(q, cat);
    addCallInModels(q, cat);
    addTrainModels(q, cat);  // 9.29
    q.run();
  }
  // 9.29: every vehicle burnt out (the wrecks a battle leaves; wrecks laid as scenery), made when first drawn.
  for (auto& [name, art] : cat.units) {
    if (art.hasCorpse || art.body.facings != 16 || art.body.first < 0) continue;  // men, and pictures from art packs
    auto wreckOf = [&](int frame, uint32_t salt) {
      const std::shared_ptr<const VoxelSource> src = ab.voxel(frame);
      if (!src) return -1;
      BakeOptions o;
      o.voxelTiles = src->voxelTiles;
      o.pivotX = src->pivotX;
      o.pivotY = src->pivotY;
      o.ao = src->ao;
      o.grain = src->grain;
      uint32_t seed = salt;
      for (char ch : name) seed = (seed ^ static_cast<uint8_t>(ch)) * 16777619u;
      return ab.add(Image(1, 1), 0, 0, VoxelSourceCache::lazy([src, seed] { return wreckLook(src->ready(), seed); }, src->palette, o), 0.0f);
    };
    art.wreck = wreckOf(art.body.first, 2166136261u);
    if (art.hasTurret) art.wreckTurret = wreckOf(art.turret.first, 0x9e3779b9u);
  }
  addEffects(ab, cat.effects);
  addStructure(ab, cat, "yard", &makeYard);
  addStructure(ab, cat, "power", &makePowerStation);
  addStructure(ab, cat, "refinery", &makeRefinery);
  addStructure(ab, cat, "barracks", &makeBarracks);
  addStructure(ab, cat, "post_office", &makePostOffice);
  addStructure(ab, cat, "logistics_warehouse", &makeLogisticsWarehouse);
  addStructure(ab, cat, "logistics_office", &makeLogisticsOffice);
  addStructure(ab, cat, "factory", &makeFactory);
  addStructure(ab, cat, "tower", &makeWatchtower);
  addStructure(ab, cat, "bunker", &makePillbox, &makePillboxGun, kFineStructureVoxel);
  // 9.29: the gun pits, the MG nest and the flak position in fine voxels.
  addStructure(ab, cat, "atgun", [](const FactionLook& l) { return makeGunPitFine(l, 0); }, &makeAtGunFine, kFineStructureVoxel);
  addStructure(ab, cat, "flak_pit", &makeFlakPitFine, &makeFlakGunFine, kFineStructureVoxel);
  addStructure(ab, cat, "air_post", &makeAirPost);
  addStructure(ab, cat, "mines", &makeMinefield, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "sandbags", &makeSandbagPiece, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "wire", &makeWirePiece, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "traps", &makeHedgehogPiece, nullptr, kFineStructureVoxel);
  // Field camps (9.20): what an army builds far from home ("camp" in factions.json).
  addStructure(ab, cat, "yard_camp", &makeCampYard, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "power_camp", &makeCampPower, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "refinery_camp", &makeCampDepot, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "barracks_camp", &makeCampBarracks, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "post_office_camp", &makeCampPost, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "logistics_warehouse_camp", &makeCampWarehouse, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "logistics_office_camp", &makeCampOffice, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "factory_camp", &makeCampFactory, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "bunker_camp", &makeCampBunker, &makeCampBunkerGun, kFineStructureVoxel);
  {
    // Sandbag walls and wire entanglements join up with their neighbours.
    const VoxelPalette fpal = makePalette(firstLook());
    // Bridges also come as "<model>#x" and "<model>#y" (9.20): pieces of a
    // bridge running along that axis, widened toward a neighbour beside them.
    std::vector<std::string> joinedModels = {"sandbags", "wire", "fence", "bridge", "bridge_wood", "bridge#x", "bridge#y",
                                             "bridge_wood#x", "bridge_wood#y", "trench_parapet"};
    for (const char* b : {"bridge_steel", "bridge_pontoon", "bridge_bailey", "viaduct", "viaduct_steel"})  // 9.29
      for (const char* suffix : {"", "#x", "#y"}) joinedModels.push_back(std::string(b) + suffix);
    for (const std::string& model : joinedModels) {
      std::array<int, 16>& frames = cat.joined[model];
      const int axis = model.size() > 2 && model[model.size() - 2] == '#' ? (model.back() == 'x' ? 0 : 1) : -1;
      for (int mask = 0; mask < 16; ++mask) {
        const VoxelModel vm = model == "sandbags" ? makeSandbagLine(mask)
                              : model == "trench_parapet" ? makeTrenchParapet(mask)  // 9.29: drawn over the trench in 3D
                              : model == "wire"   ? makeWireLine(mask)
                              : model == "fence"  ? makeFenceLine(mask)
                              : model.rfind("bridge_steel", 0) == 0 ? makeBridgeDesign(mask, 2, axis)
                              : model.rfind("bridge_pontoon", 0) == 0 ? makeBridgeDesign(mask, 3, axis)
                              : model.rfind("bridge_bailey", 0) == 0 ? makeBridgeDesign(mask, 4, axis)
                              : model.rfind("viaduct_steel", 0) == 0 ? makeBridgeDesign(mask, 6, axis)
                              : model.rfind("viaduct", 0) == 0 ? makeBridgeDesign(mask, 5, axis)
                                                  : makeBridgeSpan(mask, model.rfind("bridge_wood", 0) == 0, axis);
        BakeOptions o = unitBake(kFineStructureVoxel);
        o.pivotX = 12;
        o.pivotY = 12;
        o.shadowAlpha = model[0] == 's' ? 110 : 60;
        BakedSprite b = bakeVoxels(vm, fpal, o);
        frames[static_cast<size_t>(mask)] =
            ab.add(std::move(b.image), b.anchorX, b.anchorY, VoxelSourceCache().get(vm, fpal, o), 0.0f);
        if (model.rfind("bridge", 0) == 0 || model.rfind("viaduct", 0) == 0) {
          const std::array<int, 3> st = addDamageStates(ab, model + std::to_string(mask), vm, fpal, o, Wreckage::Bridge);
          for (int k = 0; k < 3; ++k) cat.joinedStates[model][static_cast<size_t>(k)][static_cast<size_t>(mask)] = st[static_cast<size_t>(k)];
        }
      }
    }
  }
  addStructure(ab, cat, "cottage", &makeCottage);
  addStructure(ab, cat, "cottage_bombed", &makeCottageBombed);
  addStructure(ab, cat, "townhouse", &makeTownhouse);
  addStructure(ab, cat, "church", &makeChurch);
  addStructure(ab, cat, "ruin", &makeRuin);
  addStructure(ab, cat, "adobe", &makeAdobe);
  addStructure(ab, cat, "mg_nest", &makeMgNestFine, &makeMgFine, kFineStructureVoxel);
  addStructure(ab, cat, "howitzer_pit", &makeHowitzerPitFine, &makeHowitzerFine, kFineStructureVoxel);
  addStructure(ab, cat, "barn", &makeBarn);
  addStructure(ab, cat, "shed", &makeShed);
  addStructure(ab, cat, "izba", &makeIzba);
  addStructure(ab, cat, "warehouse", &makeWarehouse);
  addStructure(ab, cat, "well", &makeWell);
  addStructure(ab, cat, "water_tower", &makeWaterTower);
  addStructure(ab, cat, "station", &makeStation);
  addStructure(ab, cat, "farmhouse", &makeFarmhouse);
  addStructure(ab, cat, "school", &makeSchool);
  addStructure(ab, cat, "half_timber", &makeHalfTimber);
  addStructure(ab, cat, "stone_cottage", &makeStoneCottage);
  addStructure(ab, cat, "shopfront", &makeShopfront);
  addStructure(ab, cat, "apartment", &makeApartment);
  addStructure(ab, cat, "brickworks", &makeBrickworks);
  addStructure(ab, cat, "tavern", &makeTavern);
  addStructure(ab, cat, "terrace", &makeTerrace);
  addStructure(ab, cat, "manor", &makeManor);
  addStructure(ab, cat, "town_hall", &makeTownHall);
  addStructure(ab, cat, "onion_church", &makeOnionChurch);
  addStructure(ab, cat, "grain_silo", &makeGrainSilo);
  addStructure(ab, cat, "windmill", &makeWindmill);
  addStructure(ab, cat, "market", &makeMarket);
  addStructure(ab, cat, "villa", &makeVilla);
  addStructure(ab, cat, "stilt_hut", &makeStiltHut);
  addStructure(ab, cat, "radio_mast", &makeRadioMast);
  addStructure(ab, cat, "hangar", &makeHangar);
  addStructure(ab, cat, "transport_plane", &makeTransportPlane);
  addStructure(ab, cat, "steelworks", &makeSteelworks);
  addStructure(ab, cat, "ministry", &makeMinistry);
  addStructure(ab, cat, "flak_tower", &makeFlakTower);
  addStructure(ab, cat, "fort", &makeFort);
  addStructure(ab, cat, "landing_craft", &makeLandingCraft);
  addStructure(ab, cat, "crane", &makeCrane);
  addStructure(ab, cat, "uboat_pen", &makeUboatPen);
  addStructure(ab, cat, "casemate", &makeCasemate);
  addStructure(ab, cat, "pumping_station", &makePumpingStation);
  addStructure(ab, cat, "lighthouse", &makeLighthouse);
  addStructure(ab, cat, "derrick", &makeDerrick);
  addStructure(ab, cat, "oil_refinery", &makeOilRefinery);
  addStructure(ab, cat, "rowhouse", &makeRowPlaster);
  addStructure(ab, cat, "rowhouse_brick", &makeRowBrick);
  addStructure(ab, cat, "rowhouse_timber", &makeRowTimber);
  addStructure(ab, cat, "rowhouse_adobe", &makeRowAdobe);
  addStructure(ab, cat, "rowhouse_adobe_tall", &makeRowAdobeTall);
  {
    // Row houses join wall to wall with whatever row house stands next door.
    const VoxelPalette rpal = makePalette(firstLook());
    static const char* kRows[5] = {"rowhouse", "rowhouse_brick", "rowhouse_timber", "rowhouse_adobe", "rowhouse_adobe_tall"};
    for (int style = 0; style < 5; ++style) {
      std::array<int, 16>& frames = cat.joined[kRows[style]];
      for (int mask = 0; mask < 16; ++mask) {
        const VoxelModel vm = makeRowHouse(style, mask);
        BakeOptions o = unitBake(kStructureVoxel);
        o.pivotX = vm.sizeX() / 2.0f;
        o.pivotY = vm.sizeY() / 2.0f;
        o.shadowAlpha = 110;
        BakedSprite b = bakeVoxels(vm, rpal, o);
        frames[static_cast<size_t>(mask)] = ab.add(std::move(b.image), b.anchorX, b.anchorY, VoxelSourceCache().get(vm, rpal, o), 0.0f);
        const std::array<int, 3> st = addDamageStates(ab, std::string(kRows[style]) + std::to_string(mask), vm, rpal, o, Wreckage::Building);
        for (int k = 0; k < 3; ++k) cat.joinedStates[kRows[style]][static_cast<size_t>(k)][static_cast<size_t>(mask)] = st[static_cast<size_t>(k)];
      }
    }
  }
  // The town set (9.28): every civilian building of every region (baked in the first look only, like the others).
  for (const TownModel& t : townModels()) addStructure(ab, cat, t.name, [&t](const FactionLook&) { return t.make(); });
  {
    static std::vector<TownModel> camp;  // 9.29: the prisoner camp
    if (camp.empty()) addCampModels(camp);
    for (const TownModel& t : camp) addStructure(ab, cat, t.name, [&t](const FactionLook&) { return t.make(); });
  }
  addStructure(ab, cat, "bridge", &makeStoneBridgePiece, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "bridge_wood", &makeWoodBridgePiece, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "bridge_steel", [](const FactionLook&) { return makeBridgeDesign(5, 2, -1); }, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "bridge_pontoon", [](const FactionLook&) { return makeBridgeDesign(5, 3, -1); }, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "bridge_bailey", [](const FactionLook&) { return makeBridgeDesign(5, 4, -1); }, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "viaduct", [](const FactionLook&) { return makeBridgeDesign(5, 5, -1); }, nullptr, kFineStructureVoxel);
  addStructure(ab, cat, "viaduct_steel", [](const FactionLook&) { return makeBridgeDesign(5, 6, -1); }, nullptr, kFineStructureVoxel);
  addEconomyDecals(ab, cat);
  {
    // Trenches are ground decals; their "unit art" is the lone foxhole piece.
    for (const FactionLook& look : looks()) {
      if (cat.units.count(std::string("trench@") + look.id)) continue;
      UnitArt t;
      t.body.facings = 1;
      t.body.first = cat.trench[0];
      cat.units[std::string("trench@") + look.id] = t;
    }
  }

  struct PropSpec {
    PropKind kind;
    VoxelModel (*make)(int);
    int variants;
    float scale = 1.0f;  // 9.19: trees 40 % taller, nearer a tile of five metres (an oak 9 m, a jungle tree 13 m)
  };
  std::vector<PropSpec> propSpecs = {PropSpec{PropKind::Tree, &makeTree, 5, 1.4f}, PropSpec{PropKind::Pine, &makePine, 3, 1.4f},
                            PropSpec{PropKind::Bush, &makeBush, 4}, PropSpec{PropKind::Rock, &makeRock, 3},
                            PropSpec{PropKind::SnowPine, &makeSnowPine, 4, 1.4f}, PropSpec{PropKind::DeadTree, &makeDeadTree, 4, 1.4f},
                            PropSpec{PropKind::Palm, &makePalm, 4, 1.4f}, PropSpec{PropKind::Scrub, &makeScrub, 4},
                            PropSpec{PropKind::JungleTree, &makeJungleTree, 4, 1.4f}, PropSpec{PropKind::Debris, &makeDebris, 4},
                            PropSpec{PropKind::SandRock, &makeSandRock, 3}, PropSpec{PropKind::Stump, &makeStump, 3},
                            PropSpec{PropKind::Logs, &makeLogs, 3}, PropSpec{PropKind::Haystack, &makeHaystack, 3},
                            PropSpec{PropKind::Crates, &makeCrates, 4}, PropSpec{PropKind::Fence, &makeFence, 3},
                            PropSpec{PropKind::Undergrowth, &makeUndergrowth, 4}};
  for (const TownProp& t : townProps()) propSpecs.push_back({t.kind, t.make, t.variants, t.scale});
  for (const TownProp& t : expansionProps()) propSpecs.push_back({t.kind, t.make, t.variants, t.scale});  // 9.29
  for (const PropSpec& p : propSpecs) {
    for (int v = 0; v < p.variants; ++v) {
      const VoxelModel m = p.make(v);
      BakeOptions o;
      o.yawRadians = 0.7f + v * 1.9f;
      o.pivotX = m.sizeX() / 2.0f;
      o.pivotY = m.sizeY() / 2.0f;
      o.voxelTiles = kPropVoxel * p.scale;
      o.supersample = 2;
      o.outline = false;
      o.quantize = false;
      o.shadowAlpha = 110;
      BakedSprite s = bakeVoxels(m, pal, o);
      cat.props[static_cast<size_t>(p.kind)].push_back(
          ab.add(std::move(s.image), s.anchorX, s.anchorY, VoxelSourceCache().get(m, pal, o), o.yawRadians));
    }
  }

  Image white(4, 4);
  for (auto& p : white.px) p = {255, 255, 255, 255};
  cat.white = ab.add(std::move(white));
  cat.selectSmall = ab.add(makeEllipseRing(14, 7), 7, 3);
  cat.selectLarge = ab.add(makeEllipseRing(38, 19), 19, 9);
  cat.moveMarker = ab.add(makeDiamondOutline(32, 16), 16, 8);

  for (const std::string& dir : options.packDirs) applyArtOverrides(ab, cat, dir, true);  // props, effects
  for (const std::string& dir : options.overrideDirs) applyArtOverrides(ab, cat, dir);
  if (!options.exportDir.empty()) exportArt(ab, cat, options.exportDir);

  // The things drawn among everything else, every frame, stay on the first page (no texture switch for them).
  for (int i : {cat.white, cat.selectSmall, cat.selectLarge, cat.moveMarker}) ab.pin(i);
  if (ab.buildPages(SpriteCatalog::kMaxPageSize, SpriteCatalog::kMaxPages, cat.pages, cat.frames)) {
    std::string sizes;
    for (const Image& pg : cat.pages) sizes += (sizes.empty() ? "" : " + ") + std::to_string(pg.w) + "x" + std::to_string(pg.h);
    PNR_INFO("Placeholder art: %zu sprites (%.1f Mpx) packed into %zu atlas page(s): %s", ab.count(), ab.area() / 1e6,
             cat.pages.size(), sizes.c_str());
    return true;
  }
  {
    int tallest = 0, widest = 0;
    for (size_t i = 0; i < ab.count(); ++i) {
      const Image& im = ab.image(static_cast<int>(i));
      tallest = std::max(tallest, im.h);
      widest = std::max(widest, im.w);
    }
    PNR_WARN("Atlas overflow: %zu sprites, %.1f Mpx (%d pages of 8192^2 = %.1f), largest %dx%d", ab.count(), ab.area() / 1e6,
             SpriteCatalog::kMaxPages, SpriteCatalog::kMaxPages * 67.1, widest, tallest);
  }
  error = "the art does not fit in " + std::to_string(SpriteCatalog::kMaxPages) + " atlas pages of 8192x8192";
  return false;
}

}  // namespace pioneer
