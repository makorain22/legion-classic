// Pioneer Engine - railway cars (9.29): a steam locomotive and its tender, goods and flat wagons, a tank wagon, a
// passenger coach, and the armoured train's wagons (one with a tank's turret, one with a flak gun). Unit models at
// the vehicles' scale (about 39 voxels a tile, 13 cm a voxel), facing +X; baked once, in the first army's look
// (they belong to nobody: a mission gives a train to a side).
#include "expansion_models.hpp"

#include <algorithm>
#include <cmath>

#include "pioneer/core/rng.hpp"

namespace pioneer::art {

namespace {

constexpr int kW = 26;          // a car's width across (a little over 3 m)
constexpr float kAxleZ = 3.4f;  // wheel centres

// The underframe every car stands on: a frame of beams, two bogies (or axles) of wheels, buffers at both ends,
// a little of the team's colour on the solebar (the side the train fights for).
void underframe(VoxelModel& m, int x0, int x1, bool bogies) {
  const int y0 = 3, y1 = kW - 3;
  m.box(x0, y0, 6, x1, y1, 8, LOCO_BLACK);
  m.box(x0, y0, 7, x1, y0 + 1, 8, TEAM_DARK);
  m.box(x0, y1 - 1, 7, x1, y1, 8, TEAM_DARK);
  auto axle = [&](float x) {
    for (int y : {y0 + 1, y1 - 3}) cylY(m, x, kAxleZ, 3.2f, static_cast<float>(y), static_cast<float>(y + 2), STEEL_DARK);
    m.box(static_cast<int>(x) - 1, y0 + 1, 3, static_cast<int>(x) + 1, y1 - 1, 4, STEEL_DARK);
  };
  if (bogies) {
    for (float c : {x0 + 9.0f, x1 - 9.0f}) {
      axle(c - 4.0f);
      axle(c + 4.0f);
      m.box(static_cast<int>(c) - 6, y0, 4, static_cast<int>(c) + 6, y0 + 1, 6, LOCO_BLACK);
      m.box(static_cast<int>(c) - 6, y1 - 1, 4, static_cast<int>(c) + 6, y1, 6, LOCO_BLACK);
    }
  } else {
    axle(x0 + 8.0f);
    axle(x1 - 8.0f);
  }
  for (int x : {x0 - 2, x1}) {  // buffers and the coupling
    for (int y : {y0 + 2, y1 - 4}) cylX(m, static_cast<float>(x), static_cast<float>(x + 2), y + 1.0f, 7.0f, 1.3f, STEEL);
    m.box(x, kW / 2 - 1, 6, x + 2, kW / 2 + 1, 7, IRON);
  }
}

UnitModel locomotive(const FactionLook&, int frame) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(92, kW, 40);
  const int y0 = 3, y1 = kW - 3, cy = kW / 2;
  m.box(6, y0, 6, 86, y1, 9, LOCO_BLACK);  // the frame and running board
  m.box(86, y0, 5, 88, y1, 10, LOCO_RED);  // the buffer beam
  for (int y : {y0 + 2, y1 - 4}) cylX(m, 88, 91, y + 1.0f, 7.5f, 1.4f, STEEL);
  // Driving wheels, four a side, coupled; the pony truck in front.
  const float drivers[4] = {28, 39, 50, 61};
  for (float x : drivers)
    for (int y : {y0, y1 - 2}) {
      cylY(m, x, 5.6f, 5.2f, static_cast<float>(y), static_cast<float>(y + 2), LOCO_BLACK);
      cylY(m, x, 5.6f, 4.2f, static_cast<float>(y) - 0.01f, static_cast<float>(y + 2) + 0.01f, LOCO_RED);
      cylY(m, x, 5.6f, 1.0f, static_cast<float>(y) - 0.6f, static_cast<float>(y + 2) + 0.6f, STEEL);
    }
  const float crank = frame * 1.5708f;  // the coupling rods go round as it runs
  for (int y : {y0 - 1, y1}) {
    const float dz = std::sin(crank) * 2.2f, dx = std::cos(crank) * 2.2f;
    m.box(static_cast<int>(28 + dx), y, static_cast<int>(5.6f + dz), static_cast<int>(61 + dx) + 1, y + 1, static_cast<int>(5.6f + dz) + 1, STEEL);
  }
  for (float x : {74.0f, 81.0f})
    for (int y : {y0 + 1, y1 - 3}) cylY(m, x, 3.0f, 2.8f, static_cast<float>(y), static_cast<float>(y + 2), STEEL_DARK);
  // The boiler, the smokebox, the chimney and the domes.
  cylX(m, 26, 82, cy, 17, 8.6f, LOCO_BLACK);
  for (int x = 30; x < 80; x += 9) cylX(m, static_cast<float>(x), static_cast<float>(x + 1), cy, 17, 8.9f, STEEL_DARK);  // boiler bands
  cylX(m, 78, 86, cy, 17, 8.3f, LOCO_BLACK);
  cylX(m, 85, 86, cy, 17, 6.0f, STEEL_DARK);  // the smokebox door
  cylinder(m, 80, cy, 2.6f, 24, 32, LOCO_BLACK);   // the chimney
  cylinder(m, 80, cy, 3.1f, 31, 33, STEEL_DARK);
  dome(m, 60, cy, 25, 3.4f, 3.4f, 4.0f, LOCO_BLACK);  // steam dome
  dome(m, 46, cy, 25, 3.0f, 3.0f, 3.2f, BRONZE);      // sand dome
  for (int y : {y0, y1 - 1}) m.box(74, y, 9, 84, y + 1, 14, LOCO_BLACK);  // cylinders
  // The cab: sides with windows, a roof, a number plate in the train's colours.
  m.box(6, y0, 9, 26, y1, 31, LOCO_BLACK);
  m.box(8, y0 + 1, 10, 24, y1 - 1, 30, 0);
  for (int y : {y0, y1 - 1}) {
    m.box(12, y, 20, 18, y + 1, 26, GLASS);
    m.box(14, y, 13, 19, y + 1, 16, TEAM);
  }
  m.box(25, y0 + 2, 20, 26, y1 - 2, 27, GLASS);
  m.box(5, y0 - 1, 31, 27, y1 + 1, 33, LOCO_BLACK);
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

UnitModel tender(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(60, kW, 30);
  underframe(m, 4, 56, false);
  for (float x : {20.0f, 40.0f})
    for (int y : {4, kW - 6}) cylY(m, x, kAxleZ, 3.2f, static_cast<float>(y), static_cast<float>(y + 2), STEEL_DARK);
  m.box(4, 3, 8, 56, kW - 3, 24, LOCO_BLACK);
  m.box(6, 5, 20, 52, kW - 5, 24, 0);  // the coal space
  for (int y = 5; y < kW - 5; ++y)
    for (int x = 6; x < 52; ++x) {
      const int h = 21 + static_cast<int>(2.0f * std::sin(x * 0.2f) * std::cos(y * 0.4f) + (hash32(static_cast<uint32_t>(x * 31 + y)) % 3) * 0.5f);
      for (int z = 20; z < h; ++z) m.set(x, y, z, (hash32(static_cast<uint32_t>(x + y * 77 + z)) % 4) ? SOOT : CHARRED_L);
    }
  m.box(52, 8, 24, 56, kW - 8, 27, LOCO_BLACK);  // the water filler
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

UnitModel boxcar(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(72, kW, 34);
  underframe(m, 4, 68, false);
  m.box(4, 2, 8, 68, kW - 2, 30, WAGON_BROWN);
  for (int x = 6; x < 68; x += 6) m.box(x, 1, 8, x + 1, kW - 1, 30, (x / 6) % 2 ? WOOD_DARK : WAGON_BROWN);  // the ribs
  for (int y : {1, kW - 2}) m.box(30, y, 9, 42, y + 1, 28, WOOD_DARK);  // the sliding doors
  for (int x = 4; x < 68; ++x) {  // a curved roof
    m.box(x, 3, 30, x + 1, kW - 3, 31, CAR_GREY);
    m.box(x, 6, 31, x + 1, kW - 6, 32, CAR_GREY);
  }
  m.box(8, 1, 22, 16, 2, 26, MARK_WHITE);  // the railway's lettering
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

UnitModel flatcar(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(72, kW, 30);
  underframe(m, 4, 68, true);
  m.box(4, 2, 8, 68, kW - 2, 10, WOOD);
  for (int x = 6; x < 68; x += 8) m.box(x, 1, 8, x + 1, 2, 12, IRON);  // stanchions
  // The load: something big under a tarpaulin, lashed down.
  for (int x = 10; x < 62; ++x)
    for (int y = 4; y < kW - 4; ++y) {
      const float dx = (x - 36) / 27.0f, dy = (y - kW / 2.0f) / 10.0f;
      const int h = 10 + static_cast<int>(12.0f * std::sqrt(std::max(0.0f, 1.0f - dx * dx * dx * dx)) * std::sqrt(std::max(0.0f, 1.0f - dy * dy * dy * dy)));
      for (int z = 10; z < h; ++z) m.set(x, y, z, (x / 5 + z / 4) % 2 ? CANVAS_KHAKI : CANVAS_DARK);
    }
  for (int x : {18, 36, 54}) m.box(x, 3, 10, x + 1, kW - 3, 23, LEATHER);  // the lashings
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

UnitModel tankerWagon(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(64, kW, 32);
  underframe(m, 4, 60, false);
  cylX(m, 6, 58, kW / 2.0f, 17, 9.0f, LOCO_BLACK);
  for (float x : {7.0f, 57.0f}) cylX(m, x - 1, x, kW / 2.0f, 17, 9.4f, STEEL_DARK);  // the end caps
  cylinder(m, 32, kW / 2.0f, 2.6f, 24, 29, LOCO_BLACK);  // the dome
  m.box(20, 3, 14, 44, 4, 18, MARK_WHITE);
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

UnitModel coach(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(96, kW, 34);
  underframe(m, 4, 92, true);
  m.box(4, 2, 8, 92, kW - 2, 29, LOCO_GREEN);
  m.box(4, 2, 8, 92, kW - 2, 12, LOCO_BLACK);
  for (int x = 10; x < 88; x += 8)
    for (int y : {2, kW - 3}) m.box(x, y, 17, x + 5, y + 1, 25, GLASS);
  for (int x : {5, 90})
    for (int y : {2, kW - 3}) m.box(x, y, 12, x + 2, y + 1, 27, WOOD_DARK);  // the doors at the ends
  for (int x = 4; x < 92; ++x) {
    m.box(x, 3, 29, x + 1, kW - 3, 30, CAR_GREY);
    m.box(x, 6, 30, x + 1, kW - 6, 31, CAR_GREY);
  }
  u.pivotX = m.sizeX() / 2.0f;
  u.pivotY = m.sizeY() / 2.0f;
  return u;
}

// The armoured wagon: sloped armour all round, firing slits, a tank's turret on the roof (it turns on its own).
UnitModel armouredWagon(const FactionLook& look, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(72, kW, 40);
  underframe(m, 4, 68, true);
  for (int z = 8; z < 26; ++z) {
    const int in = z > 20 ? (z - 20) : 0;
    m.box(3 + in, 1 + in, z, 69 - in, kW - 1 - in, z + 1, (z % 5 == 0) ? BASE_DARK : BASE);
  }
  for (int x = 10; x < 64; x += 9)
    for (int y : {1, kW - 2}) m.box(x, y, 15, x + 3, y + 1, 17, WINDOW);  // firing slits
  m.box(3, 1, 8, 69, 2, 10, TEAM);
  m.box(3, kW - 2, 8, 69, kW - 1, 10, TEAM);
  camouflage(m, look, 913u);
  // The turret: a round cupola with a long gun.
  VoxelModel& t = u.turret;
  t = VoxelModel(72, kW, 40);
  const float tx = 36, tyc = kW / 2.0f;
  for (int z = 26; z < 33; ++z) cylinder(t, tx, tyc, 7.5f - (z - 26) * 0.3f, z, z + 1, z == 32 ? BASE_DARK : BASE);
  cylX(t, tx + 6, tx + 30, tyc, 29.5f, 1.2f, STEEL_DARK);
  cylX(t, tx + 6, tx + 10, tyc, 29.5f, 2.2f, BASE_DARK);
  t.box(static_cast<int>(tx) - 2, static_cast<int>(tyc) - 2, 33, static_cast<int>(tx) + 2, static_cast<int>(tyc) + 2, 35, BASE_DARK);
  u.pivotX = tx;
  u.pivotY = tyc;
  return u;
}

// The flak wagon: a flat wagon, sandbags round a light flak gun on its pedestal (it turns on its own).
UnitModel flakWagon(const FactionLook&, int) {
  UnitModel u;
  VoxelModel& m = u.body;
  m = VoxelModel(64, kW, 34);
  underframe(m, 4, 60, true);
  m.box(4, 2, 8, 60, kW - 2, 10, WOOD);
  for (int x = 6; x < 58; ++x)
    for (int y : {2, 3, kW - 4, kW - 3})
      for (int z = 10; z < 15; ++z) m.set(x, y, z, ((x / 3 + z) % 3) ? SANDBAG : SANDBAG_DARK);
  for (int y = 2; y < kW - 2; ++y)
    for (int x : {5, 6, 57, 58})
      for (int z = 10; z < 15; ++z) m.set(x, y, z, ((y / 3 + z) % 3) ? SANDBAG : SANDBAG_DARK);
  m.box(8, 4, 10, 14, 10, 13, MIL_GREEN_D);  // ready ammunition
  VoxelModel& t = u.turret;
  t = VoxelModel(64, kW, 34);
  const float tx = 32, tyc = kW / 2.0f;
  cylinder(t, tx, tyc, 2.0f, 10, 16, STEEL_DARK);
  t.box(static_cast<int>(tx) - 3, static_cast<int>(tyc) - 3, 16, static_cast<int>(tx) + 3, static_cast<int>(tyc) + 3, 18, TANK_PAINT);
  for (int i = 0; i < 14; ++i) {
    const int x = static_cast<int>(tx + i * 0.7f), z = static_cast<int>(17 + i * 0.85f);
    t.box(x, static_cast<int>(tyc) - 1, z, x + 1, static_cast<int>(tyc) + 1, z + 1, i > 11 ? STEEL : STEEL_DARK);
  }
  t.box(static_cast<int>(tx) - 5, static_cast<int>(tyc) - 4, 16, static_cast<int>(tx) - 4, static_cast<int>(tyc) + 4, 22, TANK_PAINT_DARK);
  u.pivotX = tx;
  u.pivotY = tyc;
  return u;
}

}  // namespace

void addTrainModels(BakeQueue& q, SpriteCatalog& cat) {
  addUnit(q, cat, "locomotive", &locomotive, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "tender", &tender, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "boxcar", &boxcar, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "flatcar", &flatcar, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "tanker_wagon", &tankerWagon, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "coach", &coach, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "armoured_wagon", &armouredWagon, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "flak_wagon", &flakWagon, 1, nullptr, kVehicleVoxel, false);
}

}  // namespace pioneer::art
