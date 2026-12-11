// Pioneer Engine - the detailed unit models: soldiers and fighting vehicles of
// both armies, built voxel by voxel and baked in 16 facings.
//
// Vehicles: one voxel = 1/36 tile (about 14 cm at true scale). Soldiers: one
// voxel = 1/56 tile. Every model faces +X; the hull sits centred in its grid
// so the grid centre is the unit's position. Turrets are separate models in
// the same grid that the game turns around their ring.
//
// Markings are the plain national cross, the red star, the British
// white-red-white recognition flash and the American white star only. Which
// family a "tank" or a "halftrack" is, the soldiers' helmets and the crews'
// headgear come from each army's look in factions.json (faction_look.hpp).

#include <algorithm>
#include <cmath>

#include "art_common.hpp"
#include "pioneer/core/rng.hpp"

namespace pioneer::art {

namespace {

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
// A straight round bar between two points (elevated guns, rocket rails).
void bar(VoxelModel& m, float x0, float y0, float z0, float x1, float y1, float z1, float r, uint8_t c) {
  const float len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
  const int steps = std::max(1, static_cast<int>(len * 2.5f));
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const float cx = x0 + (x1 - x0) * t, cy = y0 + (y1 - y0) * t, cz = z0 + (z1 - z0) * t;
    const float rr = std::max(r, 0.5f);
    for (int z = static_cast<int>(cz - rr - 1); z <= static_cast<int>(cz + rr + 1); ++z)
      for (int y = static_cast<int>(cy - rr - 1); y <= static_cast<int>(cy + rr + 1); ++y)
        for (int x = static_cast<int>(cx - rr - 1); x <= static_cast<int>(cx + rr + 1); ++x) {
          const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz;
          if (dx * dx + dy * dy + dz * dz <= rr * rr) m.set(x, y, z, c);
        }
  }
}

// Cuts away everything outside an ellipse in plan (cast turrets, rounded bustles).
void roundPlan(VoxelModel& m, float cx, float cy, float rx, float ry, int z0, int z1, bool rearOnly = false) {
  for (int z = z0; z < z1; ++z)
    for (int y = 0; y < m.sizeY(); ++y)
      for (int x = 0; x < m.sizeX(); ++x) {
        if (rearOnly && x + 0.5f > cx) continue;
        const float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
        if (dx * dx + dy * dy > 1.0f) m.set(x, y, z, 0);
      }
}

void hollow(VoxelModel& m, int x0, int y0, int z0, int x1, int y1, int z1) { m.box(x0, y0, z0, x1, y1, z1, 0); }

// A crewman's head and shoulders standing in a hatch.
void crewman(VoxelModel& m, const FactionLook& look, float cx, float cy, int z) {
  const int x = static_cast<int>(cx), y = static_cast<int>(cy);
  m.box(x - 1, y - 1, z, x + 2, y + 2, z + 1, UNIFORM_DARK);  // shoulders
  m.box(x, y, z + 1, x + 1, y + 1, z + 3, SKIN);                // head
  m.box(x - 1, y, z + 1, x, y + 1, z + 2, UNIFORM_DARK);
  // German black cap with headphones; Soviet padded leather helmet; British
  // black beret; the American tanker's ribbed helmet.
  switch (look.crewHat) {
    case pioneer::CrewHat::Cap: m.box(x, y, z + 2, x + 1, y + 1, z + 3, MARK_BLACK); break;
    case pioneer::CrewHat::Padded: m.box(x, y, z + 2, x + 1, y + 1, z + 3, LEATHER); break;
    case pioneer::CrewHat::Beret:
      m.box(x, y, z + 2, x + 1, y + 1, z + 3, MARK_BLACK);
      m.set(x - 1, y, z + 2, MARK_BLACK);  // the beret pulled over to one side
      break;
    case pioneer::CrewHat::Tanker:
      m.box(x, y, z + 2, x + 1, y + 1, z + 3, LEATHER);
      m.set(x - 1, y, z + 2, LEATHER);  // the padded back of the helmet
      m.set(x + 1, y, z + 2, STEEL_DARK);  // goggles pushed up
      break;
  }
}

void headlight(VoxelModel& m, int x, int y, int z) {
  m.set(x, y, z, STEEL_DARK);
  m.set(x + 1, y, z, LAMP);
}

// Spare track links bolted on as extra armour.
void spareLinks(VoxelModel& m, int x, int y0, int y1, int z0, int z1) {
  for (int y = y0; y < y1; ++y)
    for (int z = z0; z < z1; ++z) m.set(x, y, z, ((y + z) % 3 == 0) ? TRACK_B : TRACK_A);
}

// Pioneer tools along a fender: a jack, a shovel, a pick.
void fenderTools(VoxelModel& m, int x0, int y, int z) {
  m.box(x0, y, z, x0 + 4, y + 1, z + 1, STEEL_DARK);
  m.box(x0 + 6, y, z, x0 + 13, y + 1, z + 1, STOCK);
  m.box(x0 + 13, y, z, x0 + 15, y + 1, z + 1, STEEL);
}

void finish(UnitModel& um, const FactionLook& look, uint32_t seed, int mudHeight, float dirt = 1.0f) {
  camouflage(um.body, look, seed);
  grime(um.body, seed, mudHeight, dirt);
  if (um.hasTurret()) {
    camouflage(um.turret, look, seed);  // same coordinates: the patterns line up
    grime(um.turret, seed + 1, 0, dirt * 0.8f);
  }
}

UnitModel britishCrusader(const FactionLook&, int);
UnitModel britishChurchill(const FactionLook&, int);
UnitModel britishAchilles(const FactionLook&, int);
UnitModel britishSexton(const FactionLook&, int);
UnitModel britishCarrier(const FactionLook&, int);
UnitModel britishDingo(const FactionLook&, int);
UnitModel britishLorry(const FactionLook&, int);
UnitModel britishWorkshop(const FactionLook&, int);
UnitModel americanSherman(const FactionLook&, int);
UnitModel americanStuart(const FactionLook&, int);
UnitModel americanPershing(const FactionLook&, int);
UnitModel americanHellcat(const FactionLook&, int);
UnitModel americanPriest(const FactionLook&, int);
UnitModel americanHalftrack(const FactionLook&, int);
UnitModel americanGreyhound(const FactionLook&, int);
UnitModel americanFuelTruck(const FactionLook&, int);
UnitModel americanWorkshop(const FactionLook&, int);
UnitModel japaneseHaGo(const FactionLook&, int);  // the Pacific (9.18)
UnitModel japaneseChiHa(const FactionLook&, int);
UnitModel japaneseHoNi(const FactionLook&, int);
UnitModel japaneseTeKe(const FactionLook&, int);
UnitModel japaneseHoHa(const FactionLook&, int);
UnitModel japaneseType92(const FactionLook&, int);
UnitModel japaneseType92Deployed(const FactionLook&, int);

UnitModel blank(int gx, int gy, int gz, bool turret) {
  UnitModel um;
  um.body = VoxelModel(gx, gy, gz);
  if (turret) um.turret = VoxelModel(gx, gy, gz);
  um.pivotX = gx / 2.0f;
  um.pivotY = gy / 2.0f;
  return um;
}

// ---------------------------------------------------------------------------
// Medium tanks
// ---------------------------------------------------------------------------
// German: a boxy hull with an upright front, side skirts, a slab-sided turret
// with a commander's cupola and a long 75 mm gun.
UnitModel germanMedium(const FactionLook& look, int f) {
  const int GX = 76, GY = 24, GZ = 26;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 19, X1 = 57;  // hull, centred
  for (float y0 : {1.0f, 18.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 9, 8, 1.8f, true, true}, f);
  b.box(X0 + 1, 6, 2, X1 - 1, 18, 9, BASE_DARK);           // lower hull
  armourBox(b, X1 - 7, X1 - 1, 6, 18, 2, 9, -0.35f, 0, 0, BASE_DARK);  // nose plate
  b.box(X0 - 1, 0, 9, X1 + 1, 24, 10, BASE);               // track guards
  armourBox(b, X0 + 1, X1 - 3, 2, 22, 10, 15, 0, 0.3f, 0.05f, BASE);  // superstructure
  b.box(X1 - 4, 3, 10, X1 - 3, 21, 15, BASE_DARK);         // upright driver's plate
  b.box(X1 - 4, 13, 12, X1 - 3, 17, 13, STEEL_DARK);       // driver's visor
  b.box(X1 - 4, 5, 11, X1 - 3, 8, 14, STEEL);              // hull MG ball
  cylX(b, X1 - 3, X1 - 1, 6.5f, 12.5f, 0.5f, STEEL_DARK);
  spareLinks(b, X1 - 2, 4, 20, 9, 11);
  for (int x = X0 + 3; x < X0 + 14; x += 2) b.box(x, 6, 15, x + 1, 18, 16, STEEL_DARK);  // engine grilles
  cylY(b, X0 - 1, 7.5f, 1.3f, 8, 16, EXHAUST);             // muffler
  b.box(X0 - 2, 11, 7, X0 - 1, 13, 9, RUST);
  fenderTools(b, X0 + 6, 1, 10);
  fenderTools(b, X0 + 14, 22, 10);
  headlight(b, X1, 3, 10);
  headlight(b, X1, 20, 10);
  // Side skirts on hangers, one plate lost in battle.
  for (int s = 0; s < 5; ++s) {
    const int x = X0 + 3 + s * 7;
    if (s != 3) b.box(x, 0, 4, x + 6, 1, 10, BASE);
    if (s != 1) b.box(x, 23, 4, x + 6, 24, 10, BASE);
  }
  b.box(X0 + 3, 0, 10, X1 - 3, 1, 11, STEEL_DARK);         // skirt rails
  b.box(X0 + 3, 23, 10, X1 - 3, 24, 11, STEEL_DARK);
  stampSide(b, X0 + 20, 14, false, nationalMark(look, true));
  stampSide(b, X0 + 20, 14, true, nationalMark(look, true));

  // Turret.
  const float tc = 34.0f;
  armourBox(t, tc - 8, tc + 7, 5, 19, 15, 21, 0.25f, 0.15f, 0.35f, BASE);
  t.box(static_cast<int>(tc) - 12, 7, 16, static_cast<int>(tc) - 8, 17, 20, BASE);  // stowage bin
  t.box(static_cast<int>(tc) + 7, 9, 16, static_cast<int>(tc) + 9, 15, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 9, tc + 26, 12, 18, 0.85f, BASE_DARK);       // 75 mm L/48
  cylX(t, tc + 26, tc + 29, 12, 18, 1.3f, BASE_DARK);       // muzzle brake
  t.set(static_cast<int>(tc) + 27, 12, 18, STEEL_DARK);
  cylX(t, tc + 9, tc + 11, 14.5f, 17, 0.45f, STEEL_DARK);   // coaxial MG
  cylinder(t, tc - 4, 15.5f, 2.3f, 21, 22, BASE);           // cupola
  cylinder(t, tc - 4, 15.5f, 1.5f, 22, 23, STEEL_DARK);
  crewman(t, look, tc - 4, 15.5f, 22);
  t.box(static_cast<int>(tc) + 1, 7, 21, static_cast<int>(tc) + 4, 10, 22, BASE_LIGHT);  // loader's hatch
  teamBand(t, 17, 18, 0, static_cast<int>(tc) + 7);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 1101, 8);
  return um;
}

// Soviet: sloped plates all round, five big road wheels, a rounded cast
// turret set well forward, fuel drums on the hull sides.
UnitModel sovietMedium(const FactionLook& look, int f) {
  const int GX = 70, GY = 24, GZ = 25;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 15, X1 = 55;
  for (float y0 : {0.0f, 19.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 10, 5, 3.3f, false, false}, f);
  b.box(X0 + 1, 5, 2, X1 - 2, 19, 10, BASE_DARK);
  armourBox(b, X1 - 9, X1 - 3, 5, 19, 3, 10, -0.6f, 0, 0, BASE_DARK);  // lower glacis
  armourBox(b, X0 + 1, X1 + 0.5f, 1, 23, 10, 15, 1.7f, 0.9f, 0.55f, BASE);  // sloped upper hull
  b.box(X1 - 6, 13, 11, X1 - 4, 17, 12, BASE_LIGHT);       // driver's hatch on the glacis
  b.box(X1 - 5, 5, 11, X1 - 4, 8, 13, STEEL);              // hull MG
  cylX(b, X1 - 4, X1 - 2, 6.5f, 12, 0.5f, STEEL_DARK);
  spareLinks(b, X1 - 3, 4, 9, 10, 11);
  spareLinks(b, X1 - 3, 15, 20, 10, 11);
  cylX(b, X0 + 2, X0 + 10, 2.0f, 13.5f, 1.5f, BASE_DARK);   // external fuel drums
  cylX(b, X0 + 2, X0 + 10, 22.0f, 13.5f, 1.5f, BASE_DARK);
  for (int x = X0 + 3; x < X0 + 11; x += 2) b.box(x, 8, 14, x + 1, 16, 15, STEEL_DARK);  // engine louvres
  cylY(b, X0, 9, 0.9f, 7, 9, EXHAUST);
  cylY(b, X0, 9, 0.9f, 15, 17, EXHAUST);
  b.box(X0 + 12, 1, 11, X0 + 22, 2, 12, STEEL_DARK);       // tow cable
  b.box(X0 + 12, 22, 11, X0 + 22, 23, 12, STEEL_DARK);
  headlight(b, X1 - 2, 3, 11);

  const float tc = 37.0f;
  armourBox(t, tc - 9, tc + 7, 4, 20, 15, 21, 0.55f, 0.45f, 0.55f, BASE);
  roundPlan(t, tc - 1, 12, 9.0f, 8.3f, 15, 22);
  t.box(static_cast<int>(tc) + 5, 9, 16, static_cast<int>(tc) + 8, 15, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 8, tc + 12, 12, 18, 1.15f, BASE_DARK);       // gun sleeve
  cylX(t, tc + 12, tc + 24, 12, 18, 0.8f, BASE_DARK);       // 76 mm
  t.box(static_cast<int>(tc) - 6, 7, 21, static_cast<int>(tc) + 1, 17, 22, BASE_LIGHT);  // big hatch
  crewman(t, look, tc - 3, 12, 21);
  stampSide(t, tc - 1, 20, false, nationalMark(look, true));
  stampSide(t, tc - 1, 20, true, nationalMark(look, true));
  teamBand(t, 16, 17, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 2202, 9, 1.3f);
  return um;
}

UnitModel britishCromwell(const FactionLook& look, int f);
UnitModel mediumTank(const FactionLook& look, int f) {
  switch (look.styleFor("tank")) {
    case ArtStyle::Japanese: return japaneseChiHa(look, f);
    case ArtStyle::British: return britishCromwell(look, f);
    case ArtStyle::American: return americanSherman(look, f);
    case ArtStyle::Soviet: return sovietMedium(look, f);
    default: return germanMedium(look, f);
  }
}

// ---------------------------------------------------------------------------
// Light tanks
// ---------------------------------------------------------------------------
UnitModel lightTank(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("light_tank");
  if (st == ArtStyle::Japanese) return japaneseHaGo(look, f);
  if (st == ArtStyle::British) return britishCrusader(look, f);
  if (st == ArtStyle::American) return americanStuart(look, f);
  const int GX = 58, GY = 22, GZ = 21;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 14, X1 = 44;
  if (st != ArtStyle::Soviet) {
    // A riveted Czech-built chassis: four big road wheels, upright plates.
    for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 8, 4, 2.6f, true, true}, f);
    b.box(X0 + 1, 6, 2, X1 - 1, 16, 8, BASE_DARK);
    b.box(X0, 0, 8, X1, 22, 9, BASE);
    b.box(X0 + 2, 3, 9, X1 - 3, 19, 13, BASE);
    b.box(X1 - 6, 11, 9, X1 - 3, 19, 14, BASE);             // driver's box
    b.box(X1 - 3, 13, 11, X1 - 2, 17, 12, STEEL_DARK);
    b.box(X1 - 3, 4, 10, X1 - 2, 7, 12, STEEL);
    cylX(b, X1 - 2, X1, 5.5f, 11, 0.45f, STEEL_DARK);
    for (int x = X0 + 3; x < X1 - 3; x += 3)                // rivets
      for (int y : {3, 18}) b.set(x, y, 12, STEEL_DARK);
    cylY(b, X0 - 1, 7, 1.0f, 8, 14, EXHAUST);
    fenderTools(b, X0 + 4, 0, 9);
    headlight(b, X1, 2, 9);
    stampSide(b, X0 + 12, 13, false, nationalMark(look, true));
    stampSide(b, X0 + 12, 13, true, nationalMark(look, true));
    const float tc = 30;
    armourBox(t, tc - 5, tc + 5, 5, 17, 13, 18, 0.1f, 0.1f, 0.15f, BASE);
    t.box(static_cast<int>(tc) + 5, 8, 14, static_cast<int>(tc) + 6, 14, 17, BASE_DARK);
    cylX(t, tc + 6, tc + 15, 11, 15.5f, 0.6f, BASE_DARK);   // 37 mm
    cylX(t, tc + 6, tc + 8, 13.5f, 15, 0.4f, STEEL_DARK);
    cylinder(t, tc - 2, 13, 1.8f, 18, 19, BASE);
    crewman(t, look, tc - 2, 13, 18);
    teamBand(t, 15, 16, 0, static_cast<int>(tc) + 5);
    um.pivotX = tc;
  } else {
    // A small, sloped Soviet light tank with a faceted turret.
    for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 7, 5, 2.1f, true, false}, f);
    b.box(X0 + 1, 6, 2, X1 - 1, 16, 8, BASE_DARK);
    armourBox(b, X1 - 7, X1 - 2, 6, 16, 2, 8, -0.5f, 0, 0, BASE_DARK);
    armourBox(b, X0, X1 + 1, 1, 21, 8, 12, 1.5f, 0.6f, 0.4f, BASE);
    b.box(X1 - 5, 12, 9, X1 - 4, 15, 10, BASE_LIGHT);
    cylY(b, X0, 7, 0.8f, 9, 13, EXHAUST);
    b.box(X0 + 4, 1, 9, X0 + 12, 2, 10, STEEL_DARK);
    headlight(b, X1 - 2, 3, 9);
    const float tc = 31;
    armourBox(t, tc - 5, tc + 5, 6, 16, 12, 17, 0.5f, 0.4f, 0.5f, BASE);
    t.box(static_cast<int>(tc) + 3, 9, 13, static_cast<int>(tc) + 6, 13, 16, BASE_DARK);
    cylX(t, tc + 6, tc + 16, 11, 14.5f, 0.6f, BASE_DARK);   // 45 mm
    t.box(static_cast<int>(tc) - 3, 8, 17, static_cast<int>(tc) + 1, 12, 18, BASE_LIGHT);
    crewman(t, look, tc - 1, 12, 17);
    stampSide(t, tc, 16, false, nationalMark(look, true));
    stampSide(t, tc, 16, true, nationalMark(look, true));
    teamBand(t, 13, 14, 0, static_cast<int>(tc) + 3);
    um.pivotX = tc;
  }
  um.pivotY = 11;
  finish(um, look, 3303, 7, st == ArtStyle::Soviet ? 1.3f : 1.0f);
  return um;
}

// ---------------------------------------------------------------------------
// Heavy tanks
// ---------------------------------------------------------------------------
UnitModel heavyTank(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("heavy_tank");
  if (st == ArtStyle::Japanese) return japaneseChiHa(look, f);
  if (st == ArtStyle::British) return britishChurchill(look, f);
  if (st == ArtStyle::American) return americanPershing(look, f);
  const int GX = 96, GY = 30, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 25, X1 = 71;
  if (st != ArtStyle::Soviet) {
    // The big cat: a slab-sided box on interleaved wheels, the long 88.
    for (float y0 : {1.0f, 23.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 6, 11, 8, 3.4f, false, true}, f);
    // Second row of wheels, set in and between the first.
    for (int i = 0; i < 7; ++i) {
      const float wx = X0 + 9.6f + i * 4.55f;
      for (float y0 : {2.2f, 24.2f}) roadWheel(b, wx, 4.5f, 3.4f, y0, y0 + 3.6f, f);
    }
    b.box(X0 + 1, 7, 2, X1 - 1, 23, 11, BASE_DARK);
    b.box(X0 - 1, 0, 11, X1 + 1, 30, 12, BASE);
    b.box(X0 + 1, 1, 12, X1 - 2, 29, 17, BASE);               // superstructure over the tracks
    armourBox(b, X1 - 6, X1, 7, 23, 3, 11, -0.4f, 0, 0, BASE_DARK);
    b.box(X1 - 2, 15, 14, X1 - 1, 20, 15, STEEL_DARK);        // visor
    b.box(X1 - 2, 6, 13, X1 - 1, 9, 16, STEEL);
    cylX(b, X1 - 1, X1 + 1, 7.5f, 14.5f, 0.5f, STEEL_DARK);
    for (int x = X0 + 3; x < X0 + 15; x += 2) b.box(x, 8, 17, x + 1, 22, 18, STEEL_DARK);
    cylY(b, X0 - 1, 9, 1.4f, 9, 12, EXHAUST);
    cylY(b, X0 - 1, 9, 1.4f, 18, 21, EXHAUST);
    fenderTools(b, X0 + 8, 1, 12);
    fenderTools(b, X0 + 20, 28, 12);
    b.box(X0 + 4, 1, 12, X0 + 30, 2, 13, STEEL_DARK);         // tow cable
    headlight(b, X1, 4, 12);
    headlight(b, X1, 25, 12);
    stampSide(b, X0 + 30, 16, false, nationalMark(look, true));
    stampSide(b, X0 + 30, 16, true, nationalMark(look, true));
    const float tc = 46;
    armourBox(t, tc - 10, tc + 9, 5, 25, 17, 24, 0.05f, 0, 0.12f, BASE);
    roundPlan(t, tc + 1, 15, 11.5f, 10.2f, 17, 25, true);     // horseshoe rear
    t.box(static_cast<int>(tc) - 16, 9, 18, static_cast<int>(tc) - 10, 21, 22, BASE);  // stowage bin
    t.box(static_cast<int>(tc) + 9, 9, 18, static_cast<int>(tc) + 12, 21, 23, BASE_DARK);  // mantlet
    cylX(t, tc + 12, tc + 38, 15, 20.5f, 1.0f, BASE_DARK);    // 88 mm
    cylX(t, tc + 12, tc + 18, 15, 20.5f, 1.3f, BASE_DARK);
    cylX(t, tc + 38, tc + 42, 15, 20.5f, 1.6f, BASE_DARK);    // muzzle brake
    t.box(static_cast<int>(tc) + 39, 14, 20, static_cast<int>(tc) + 41, 16, 21, STEEL_DARK);
    cylinder(t, tc - 4, 20, 2.6f, 24, 26, BASE);              // cupola
    crewman(t, look, tc - 4, 20, 25);
    t.box(static_cast<int>(tc) + 2, 7, 24, static_cast<int>(tc) + 6, 11, 25, BASE_LIGHT);
    teamBand(t, 19, 20, 0, static_cast<int>(tc) + 9);
    um.pivotX = tc;
  } else {
    // The breakthrough tank: long hull, stepped glacis, huge cast turret,
    // a 122 mm gun with a double-baffle brake.
    for (float y0 : {1.0f, 23.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 6, 11, 6, 3.3f, true, false}, f);
    b.box(X0 + 1, 7, 2, X1 - 1, 23, 11, BASE_DARK);
    armourBox(b, X1 - 9, X1 - 2, 7, 23, 3, 11, -0.6f, 0, 0, BASE_DARK);
    b.box(X0 - 1, 0, 11, X1 + 1, 30, 12, BASE);
    armourBox(b, X0 + 1, X1 + 0.5f, 1, 29, 12, 17, 1.2f, 0.7f, 0.3f, BASE);
    b.box(X1 - 5, 14, 13, X1 - 4, 18, 14, STEEL_DARK);
    cylX(b, X0 + 1, X0 + 11, 2.5f, 14.5f, 1.6f, BASE_DARK);   // fuel drums
    cylX(b, X0 + 1, X0 + 11, 27.5f, 14.5f, 1.6f, BASE_DARK);
    for (int x = X0 + 3; x < X0 + 13; x += 2) b.box(x, 9, 17, x + 1, 21, 18, STEEL_DARK);
    cylY(b, X0 - 1, 10, 1.1f, 10, 12, EXHAUST);
    cylY(b, X0 - 1, 10, 1.1f, 18, 20, EXHAUST);
    spareLinks(b, X1 - 3, 5, 12, 12, 13);
    b.box(X0 + 8, 1, 12, X0 + 26, 2, 13, STEEL_DARK);
    headlight(b, X1 - 1, 4, 12);
    const float tc = 49;
    armourBox(t, tc - 11, tc + 9, 4, 26, 17, 24, 0.6f, 0.5f, 0.6f, BASE);
    roundPlan(t, tc - 1, 15, 11.0f, 10.6f, 17, 25);
    t.box(static_cast<int>(tc) + 7, 10, 18, static_cast<int>(tc) + 11, 20, 23, BASE_DARK);
    cylX(t, tc + 11, tc + 16, 15, 20.5f, 1.35f, BASE_DARK);
    cylX(t, tc + 16, tc + 40, 15, 20.5f, 1.05f, BASE_DARK);  // 122 mm
    cylX(t, tc + 40, tc + 42, 15, 20.5f, 1.8f, BASE_DARK);   // double-baffle brake
    cylX(t, tc + 43, tc + 45, 15, 20.5f, 1.8f, BASE_DARK);
    cylX(t, tc + 42, tc + 43, 15, 20.5f, 1.05f, BASE_DARK);
    cylinder(t, tc - 5, 20, 2.4f, 24, 25, BASE);
    crewman(t, look, tc - 5, 20, 25);
    t.box(static_cast<int>(tc) - 6, 8, 24, static_cast<int>(tc) - 2, 12, 25, BASE_LIGHT);
    stampSide(t, tc - 2, 23, false, nationalMark(look, false));
    stampSide(t, tc - 2, 23, true, nationalMark(look, false));
    teamBand(t, 18, 19, 0, static_cast<int>(tc) + 7);
    um.pivotX = tc;
  }
  um.pivotY = 15;
  finish(um, look, 4404, 10, st == ArtStyle::Soviet ? 1.3f : 1.0f);
  return um;
}

// ---------------------------------------------------------------------------
// Tank destroyers: no turret, the gun in a low casemate.
// ---------------------------------------------------------------------------
UnitModel tankDestroyer(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("tank_destroyer");
  if (st == ArtStyle::Japanese) return japaneseHoNi(look, f);
  if (st == ArtStyle::British) return britishAchilles(look, f);
  if (st == ArtStyle::American) return americanHellcat(look, f);
  const int GX = 78, GY = 24, GZ = 21;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  if (st != ArtStyle::Soviet) {
    const int X0 = 20, X1 = 58;
    for (float y0 : {1.0f, 18.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 9, 8, 1.8f, true, true}, f);
    b.box(X0 + 1, 6, 2, X1 - 1, 18, 9, BASE_DARK);
    armourBox(b, X1 - 8, X1, 6, 18, 2, 9, -0.6f, 0, 0, BASE_DARK);
    b.box(X0 - 1, 0, 9, X1 + 1, 24, 10, BASE);
    armourBox(b, X0 + 1, X1 + 1, 2, 22, 10, 16, 1.6f, 0.5f, 0.55f, BASE);  // low, steeply sloped casemate
    dome(b, X1 - 7, 10, 11, 2.6f, 2.6f, 3.2f, BASE_DARK);     // pig's-head mantlet
    cylX(b, X1 - 6, X1 + 18, 10, 13, 0.85f, BASE_DARK);       // 75 mm L/70
    b.box(X1 - 9, 15, 15, X1 - 6, 19, 16, STEEL_DARK);        // gunner's periscope
    for (int x = X0 + 3; x < X0 + 12; x += 2) b.box(x, 7, 15, x + 1, 17, 16, STEEL_DARK);
    crewman(b, look, X0 + 14, 15, 15);
    cylY(b, X0 - 1, 7.5f, 1.2f, 8, 16, EXHAUST);
    for (int s = 0; s < 5; ++s) {
      const int x = X0 + 3 + s * 7;
      if (s != 2) b.box(x, 0, 4, x + 6, 1, 10, BASE);
      b.box(x, 23, 4, x + 6, 24, 10, BASE);
    }
    stampSide(b, X0 + 14, 14, false, nationalMark(look, true));
    stampSide(b, X0 + 14, 14, true, nationalMark(look, true));
    teamBand(b, 13, 14, X0, X1 - 12);
    finish(um, look, 5505, 8);
  } else {
    const int X0 = 18, X1 = 58;
    for (float y0 : {0.0f, 19.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 10, 5, 3.3f, false, false}, f);
    b.box(X0 + 1, 5, 2, X1 - 2, 19, 10, BASE_DARK);
    armourBox(b, X1 - 9, X1 - 3, 5, 19, 3, 10, -0.6f, 0, 0, BASE_DARK);
    armourBox(b, X0 + 1, X1 + 0.5f, 1, 23, 10, 18, 1.4f, 0.4f, 0.45f, BASE);  // casemate on the hull
    dome(b, X1 - 9, 12, 13, 2.4f, 2.4f, 3.0f, BASE_DARK);
    cylX(b, X1 - 8, X1 + 16, 12, 15, 0.9f, BASE_DARK);        // 85 mm
    cylinder(b, X0 + 16, 17, 2.0f, 18, 19, BASE);             // commander's cupola
    crewman(b, look, X0 + 16, 17, 18);
    cylX(b, X0 + 2, X0 + 10, 2.0f, 13.5f, 1.5f, BASE_DARK);
    cylX(b, X0 + 2, X0 + 10, 22.0f, 13.5f, 1.5f, BASE_DARK);
    cylY(b, X0, 9, 0.9f, 7, 9, EXHAUST);
    cylY(b, X0, 9, 0.9f, 15, 17, EXHAUST);
    stampSide(b, X0 + 22, 16, false, nationalMark(look, true));
    stampSide(b, X0 + 22, 16, true, nationalMark(look, true));
    teamBand(b, 14, 15, X0, X1 - 14);
    finish(um, look, 5606, 9, 1.3f);
  }
  return um;
}

// ---------------------------------------------------------------------------
// Artillery: a self-propelled howitzer, and a truck with a rocket rack.
// ---------------------------------------------------------------------------
void truckWheel(VoxelModel& m, float cx, float r, float y0, float y1, int f) {
  roadWheel(m, cx, r, r, y0, y1, f, STEEL_DARK);
}

UnitModel artillery(const FactionLook& look, int f);
// The "artillery" model set up to fire, for the armies whose gun is towed (9.22); the rest are self-propelled and
// look the same either way.
UnitModel artilleryDeployed(const FactionLook& look, int f) {
  if (look.styleFor("artillery") == ArtStyle::Japanese) return japaneseType92Deployed(look, f);
  return artillery(look, f);
}

UnitModel artillery(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("artillery");
  if (st == ArtStyle::Japanese) return japaneseType92(look, f);
  if (st == ArtStyle::British) return britishSexton(look, f);
  if (st == ArtStyle::American) return americanPriest(look, f);
  if (st != ArtStyle::Soviet) {
    const int GX = 66, GY = 22, GZ = 22;
    UnitModel um = blank(GX, GY, GZ, false);
    VoxelModel& b = um.body;
    const int X0 = 18, X1 = 48;
    for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 8, 5, 2.4f, true, true}, f);
    b.box(X0 + 1, 6, 2, X1 - 1, 16, 8, BASE_DARK);
    b.box(X0, 0, 8, X1, 22, 9, BASE);
    armourBox(b, X1 - 12, X1 + 1, 3, 19, 9, 12, 1.2f, 0, 0.2f, BASE);  // engine deck in front
    // The open fighting compartment at the back.
    b.box(X0, 2, 9, X0 + 18, 20, 15, BASE);
    hollow(b, X0 + 1, 3, 10, X0 + 17, 19, 15);
    b.box(X0 + 1, 3, 9, X0 + 17, 19, 10, BASE_DARK);
    // 105 mm howitzer, elevated.
    b.box(X0 + 8, 8, 10, X0 + 14, 14, 14, STEEL_DARK);         // cradle
    bar(b, X0 + 12, 11, 13.5f, X0 + 40, 11, 19.5f, 1.15f, BASE_DARK);
    bar(b, X0 + 39, 11, 19.3f, X0 + 42, 11, 19.9f, 1.6f, BASE_DARK);  // muzzle brake
    b.box(X0 + 15, 6, 12, X0 + 16, 16, 17, BASE);             // gun shield
    crewman(b, look, X0 + 5, 6, 11);
    crewman(b, look, X0 + 4, 15, 11);
    b.box(X0 + 2, 15, 10, X0 + 6, 18, 12, WOOD);              // ammunition boxes
    cylY(b, X0 - 1, 6, 1.0f, 8, 14, EXHAUST);
    headlight(b, X1, 2, 9);
    stampSide(b, X0 + 9, 14, false, nationalMark(look, true));
    stampSide(b, X0 + 9, 14, true, nationalMark(look, true));
    teamBand(b, 12, 13, X0, X0 + 18);
    finish(um, look, 6707, 7);
    return um;
  }
  // A six-wheeled truck with a rack of rocket rails over the bed.
  const int GX = 60, GY = 20, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 10, X1 = 50;
  for (float wx : {X0 + 5.0f, X0 + 11.0f, X1 - 6.0f})
    for (float y0 : {0.0f, 17.0f}) truckWheel(b, wx, 2.8f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 17, 5, STEEL_DARK);                 // chassis
  b.box(X1 - 15, 2, 5, X1 - 8, 18, 12, BASE);                 // cab
  b.box(X1 - 14, 2, 12, X1 - 8, 18, 13, BASE_DARK);
  b.box(X1 - 9, 3, 8, X1 - 8, 17, 11, GLASS);                 // windscreen
  armourBox(b, X1 - 8, X1, 5, 15, 5, 10, 0.4f, 0, 0.3f, BASE);  // bonnet
  b.box(X1 - 1, 6, 5, X1, 14, 9, STEEL_DARK);                  // radiator
  b.box(X1 - 9, 1, 5, X1 - 1, 3, 6, BASE_DARK);                // mudguards
  b.box(X1 - 9, 17, 5, X1 - 1, 19, 6, BASE_DARK);
  // Launcher: a frame raised at the front, eight rails with rockets.
  b.box(X0 + 2, 5, 5, X0 + 4, 15, 9, STEEL_DARK);             // rear mount
  b.box(X1 - 18, 5, 5, X1 - 16, 15, 13, STEEL_DARK);          // front prop
  for (int r = 0; r < 4; ++r) {
    const float y = 6.0f + r * 2.6f;
    bar(b, X0 + 1, y, 10.0f, X1 - 12, y, 15.5f, 0.55f, STEEL_DARK);  // rail
    bar(b, X0 + 2, y, 11.1f, X1 - 14, y, 16.5f, 0.7f, STEEL);        // rocket on top
    bar(b, X0 + 2, y, 9.0f, X1 - 14, y, 14.5f, 0.7f, STEEL);         // and one beneath
  }
  b.box(X1 - 16, 2, 13, X1 - 9, 18, 14, CANVAS_DARK);         // tarpaulin rolled on the cab roof
  stampSide(b, X1 - 12, 11, false, nationalMark(look, true));
  stampSide(b, X1 - 12, 11, true, nationalMark(look, true));
  teamBand(b, 12, 13, X1 - 15, X1 - 8);
  finish(um, look, 6808, 6, 1.3f);
  return um;
}

// ---------------------------------------------------------------------------
// Half-tracks: wheels in front, tracks behind, an MG on a pivot (the turret).
// ---------------------------------------------------------------------------
UnitModel halftrack(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("halftrack");
  if (st == ArtStyle::Japanese) return japaneseHoHa(look, f);
  if (st == ArtStyle::British) return britishCarrier(look, f);
  if (st == ArtStyle::American) return americanHalftrack(look, f);
  const int GX = 56, GY = 22, GZ = 20;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 48;
  for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X0 + 25.0f, y0, y0 + 5, 7, 6, 1.9f, false, true}, f);
  for (float y0 : {1.0f, 18.0f}) truckWheel(b, X1 - 5, 2.6f, y0, y0 + 3, f);
  if (st != ArtStyle::Soviet) {
    armourBox(b, X0 + 1, X1 - 8, 4.5f, 17.5f, 3, 9, 0, 0, -0.45f, BASE);  // lower hull flares out
    armourBox(b, X0 + 1, X1 - 8, 1.8f, 20.2f, 9, 13, 0.0f, 0, 0.4f, BASE);  // upper hull leans in
    armourBox(b, X1 - 9, X1 + 1, 5, 17, 4, 11, 0.9f, 0, 0.45f, BASE);       // angled engine cover
  } else {
    b.box(X0 + 1, 3, 3, X1 - 8, 19, 13, BASE);                               // boxy armoured body
    b.box(X1 - 9, 5, 4, X1, 17, 11, BASE);
    for (int y = 6; y < 16; y += 2) b.box(X1, y, 5, X1 + 1, y + 1, 10, STEEL_DARK);  // radiator louvres
    cylY(b, X1 + 1.5f, 5, 1.2f, 4, 18, STEEL_DARK);                           // unditching roller
  }
  hollow(b, X0 + 2, 4, 9, X1 - 10, 18, 14);                     // open troop compartment
  b.box(X0 + 2, 4, 8, X1 - 10, 18, 9, BASE_DARK);
  b.box(X1 - 6, 0, 8, X1 - 1, 4, 9, BASE_DARK);                 // front mudguards
  b.box(X1 - 6, 18, 8, X1 - 1, 22, 9, BASE_DARK);
  b.box(X0 - 1, 0, 7, X0 + 25, 1, 8, BASE_DARK);                // track guards / stowage bins
  b.box(X0 - 1, 21, 7, X0 + 25, 22, 8, BASE_DARK);
  b.box(X1 - 11, 7, 12, X1 - 10, 15, 13, STEEL_DARK);           // driver's visor slit
  for (int i = 0; i < 3; ++i) crewman(b, look, X0 + 6 + i * 6, i % 2 ? 7 : 14, 9);
  headlight(b, X1, 4, 10);
  headlight(b, X1, 17, 10);
  stampSide(b, X0 + 14, 12, false, nationalMark(look, true));
  stampSide(b, X0 + 14, 12, true, nationalMark(look, true));
  teamBand(b, 11, 12, X0 + 1, X1 - 10);
  // MG and shield on the pivot at the front of the compartment.
  const float pc = X1 - 12.0f;
  t.box(static_cast<int>(pc) + 1, 8, 13, static_cast<int>(pc) + 2, 14, 16, BASE);
  cylX(t, pc - 1, pc + 7, 11, 14.5f, 0.45f, STEEL_DARK);
  crewman(t, look, pc - 2, 11, 12);
  um.pivotX = pc;
  um.pivotY = 11;
  finish(um, look, 7909, 7);
  return um;
}

// ---------------------------------------------------------------------------
// Scout cars: four wheels, an open turret with a machine gun.
// ---------------------------------------------------------------------------
UnitModel scoutCar(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("scoutcar");
  if (st == ArtStyle::Japanese) return japaneseTeKe(look, f);
  if (st == ArtStyle::British) return britishDingo(look, f);
  if (st == ArtStyle::American) return americanGreyhound(look, f);
  const int GX = 46, GY = 18, GZ = 17;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 7, X1 = 39;
  for (float wx : {X0 + 6.0f, X1 - 7.0f})
    for (float y0 : {0.0f, 15.0f}) truckWheel(b, wx, 2.6f, y0, y0 + 3, f);
  if (st != ArtStyle::Soviet) {
    armourBox(b, X0, X1, 3.5f, 14.5f, 3, 8, -0.5f, -0.4f, -0.4f, BASE);   // faceted lower body
    armourBox(b, X0 + 2, X1 - 2, 1.5f, 16.5f, 8, 12, 0.9f, 0.6f, 0.5f, BASE);
  } else {
    armourBox(b, X0 + 2, X1, 3, 15, 3, 7, -0.3f, -0.3f, -0.3f, BASE);
    armourBox(b, X0 + 1, X1 + 1, 2, 16, 7, 12, 1.4f, 1.1f, 0.6f, BASE);  // steeply sloped plates
  }
  b.box(X0 + 2, 0, 6, X0 + 10, 3, 7, BASE_DARK);                 // mudguards
  b.box(X0 + 2, 15, 6, X0 + 10, 18, 7, BASE_DARK);
  b.box(X1 - 11, 0, 6, X1 - 3, 3, 7, BASE_DARK);
  b.box(X1 - 11, 15, 6, X1 - 3, 18, 7, BASE_DARK);
  b.box(X1 - 7, 6, 10, X1 - 6, 12, 11, STEEL_DARK);             // driver's slit
  headlight(b, X1 - 1, 3, 7);
  headlight(b, X1 - 1, 14, 7);
  stampSide(b, X0 + 8, 10, false, nationalMark(look, true));
  stampSide(b, X0 + 8, 10, true, nationalMark(look, true));
  const float tc = 21;
  if (st != ArtStyle::Soviet) {
    armourBox(t, tc - 5, tc + 5, 4, 14, 12, 15, 0.35f, 0.35f, 0.35f, BASE);
    roundPlan(t, tc, 9, 5.2f, 5.2f, 12, 15);
  } else {
    cylinder(t, tc, 9, 4.0f, 12, 15, BASE);
  }
  hollow(t, static_cast<int>(tc) - 3, 6, 13, static_cast<int>(tc) + 3, 12, 15);
  cylX(t, tc, tc + 10, 9, 14, 0.5f, STEEL_DARK);
  crewman(t, look, tc - 1, 9, 13);
  teamBand(t, 12, 13);
  um.pivotX = tc;
  um.pivotY = 9;
  finish(um, look, 8010, 6);
  return um;
}

// ---------------------------------------------------------------------------
// Supply trucks (an oil tank on the bed) and construction trucks.
// ---------------------------------------------------------------------------
void truckCab(VoxelModel& b, ArtStyle st, int X1, int GY) {
  const int y0 = 2, y1 = GY - 2;
  // Soviet trucks of the time had wooden cabs; German ones steel.
  const bool wood = st == ArtStyle::Soviet;
  const uint8_t cab = wood ? WOOD : BASE;
  b.box(X1 - 14, y0, 5, X1 - 8, y1, 12, cab);
  b.box(X1 - 14, y0, 12, X1 - 8, y1, 13, wood ? WOOD_DARK : BASE_DARK);
  b.box(X1 - 9, y0 + 1, 8, X1 - 8, y1 - 1, 11, GLASS);
  b.box(X1 - 14, y0, 8, X1 - 13, y0 + 1, 11, GLASS);
  armourBox(b, X1 - 8, X1, y0 + 2.5f, y1 - 2.5f, 5, 10, 0.3f, 0, 0.2f, BASE);  // bonnet
  b.box(X1 - 1, y0 + 4, 5, X1, y1 - 4, 9, STEEL_DARK);
  // Rounded front mudguards.
  for (int yy : {y0 - 2, y1}) {
    b.box(X1 - 8, yy, 6, X1 - 1, yy + 2, 7, BASE_DARK);
    b.box(X1 - 7, yy, 7, X1 - 2, yy + 2, 8, BASE_DARK);
  }
  headlight(b, X1, y0 + 1, 8);
  headlight(b, X1, y1 - 2, 8);
}

UnitModel supplyTruck(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("truck");
  if (st == ArtStyle::British || st == ArtStyle::Japanese) return britishLorry(look, f);
  if (st == ArtStyle::American) return americanFuelTruck(look, f);
  const int GX = 50, GY = 18, GZ = 17;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 44;
  for (float wx : {X0 + 5.0f, X0 + 11.0f, X1 - 6.0f})
    for (float y0 : {0.0f, 15.0f}) truckWheel(b, wx, 2.7f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 15, 5, STEEL_DARK);
  truckCab(b, st, X1, GY);
  // The tank: a rounded drum along the bed, with a walkway and filler caps.
  cylX(b, X0, X1 - 15, 9, 9.5f, 4.6f, BASE_DARK);
  b.box(X0 + 2, 7, 14, X1 - 17, 11, 15, STEEL_DARK);
  for (int x : {X0 + 6, X0 + 16}) cylinder(b, x, 9, 1.2f, 14, 16, STEEL);
  for (int x : {X0 + 3, X0 + 13, X0 + 22}) b.box(x, 4, 4, x + 1, 14, 14, STEEL_DARK);  // straps
  b.box(X0 - 1, 7, 6, X0, 11, 9, STEEL);                       // valve
  teamBand(b, 6, 7, X0, X1 - 15);
  stampSide(b, X1 - 11, 11, false, nationalMark(look, true));
  stampSide(b, X1 - 11, 11, true, nationalMark(look, true));
  finish(um, look, 9111, 5, 1.2f);
  return um;
}

UnitModel constructionTruck(const FactionLook& look, int f) {
  const ArtStyle st = look.styleFor("mcv");
  if (st == ArtStyle::British || st == ArtStyle::Japanese) return britishWorkshop(look, f);
  if (st == ArtStyle::American) return americanWorkshop(look, f);
  const int GX = 62, GY = 22, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 56;
  for (float wx : {X0 + 6.0f, X0 + 13.0f, X0 + 22.0f, X1 - 7.0f})
    for (float y0 : {0.0f, 19.0f}) truckWheel(b, wx, 3.0f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 19, 6, STEEL_DARK);
  truckCab(b, st, X1, GY);
  // A folded workshop under canvas, with a crane on top.
  b.box(X0, 2, 6, X1 - 15, 20, 15, CANVAS);
  b.box(X0, 2, 6, X1 - 15, 20, 7, CANVAS_DARK);
  for (int x = X0 + 2; x < X1 - 15; x += 6) b.box(x, 2, 7, x + 1, 20, 15, CANVAS_DARK);  // ribs
  b.box(X0 + 4, 9, 15, X0 + 7, 13, 18, STEEL_DARK);            // crane base
  b.box(X0 + 5, 10, 18, X1 - 16, 12, 19, STEEL);               // jib folded forward
  b.box(X1 - 18, 10, 15, X1 - 17, 12, 18, STEEL_DARK);
  b.box(X0 - 1, 4, 4, X0, 18, 6, STEEL_DARK);                   // outrigger
  teamBand(b, 9, 10, X0, X1 - 15);
  finish(um, look, 9212, 6, 1.2f);
  return um;
}

// ---------------------------------------------------------------------------
// Infantry
// ---------------------------------------------------------------------------
UnitModel single(const FactionLook& look, int f, Kit kit, bool cap = false, bool smock = false, bool levy = false) {
  UnitModel um;
  um.body = VoxelModel(20, 12, 21);
  SoldierSpec s;
  s.kit = kit;
  s.frame = f;
  s.cap = cap;
  s.smock = smock;
  s.levy = levy;
  soldier(um.body, look, 10, 6, s);
  return um;
}

UnitModel rifleman(const FactionLook& look, int f) { return single(look, f, Kit::Rifle); }
UnitModel sniper(const FactionLook& look, int f) { return single(look, f, Kit::ScopedRifle, true, true); }
// Levy infantry (Volkssturm, conscripts, recruits): a rifle and whatever they came in.
UnitModel levy(const FactionLook& look, int f) { return single(look, f, Kit::Rifle, true, false, true); }
UnitModel engineer(const FactionLook& look, int f) { return single(look, f, Kit::Tools); }
// Civilians (9.24): plain clothes, nothing in hand, no team colour.
UnitModel civilianModel(const FactionLook& look, int f, bool dress) {
  UnitModel um;
  um.body = VoxelModel(20, 12, 21);
  SoldierSpec s;
  s.frame = f;
  s.civilian = true;
  s.dress = dress;
  soldier(um.body, look, 10, 6, s);
  return um;
}
UnitModel civilian(const FactionLook& look, int f) { return civilianModel(look, f, false); }
UnitModel civilianWoman(const FactionLook& look, int f) { return civilianModel(look, f, true); }

UnitModel team(const FactionLook& look, int f, Kit lead, Kit second) {
  UnitModel um;
  um.body = VoxelModel(24, 20, 21);
  SoldierSpec a;
  a.kit = lead;
  a.frame = f;
  soldier(um.body, look, 13, 6, a);
  SoldierSpec b;
  b.kit = second;
  b.frame = (f + 2) % 4;  // out of step
  soldier(um.body, look, 9, 14, b);
  return um;
}

UnitModel mgTeam(const FactionLook& look, int f) { return team(look, f, Kit::MachineGun, Kit::Ammo); }
// What an army's anti-tank men carry (the look's "antiTank").
Kit antiTankKit(const FactionLook& look) {
  switch (look.antiTank) {
    case pioneer::AntiTankKit::Rifle: return Kit::AtRifle;
    case pioneer::AntiTankKit::Bazooka: return Kit::Bazooka;
    default: return Kit::RocketTube;
  }
}
UnitModel atTeam(const FactionLook& look, int f) { return team(look, f, antiTankKit(look), Kit::Rifle); }

VoxelModel corpseOne(const FactionLook& look, int) {
  VoxelModel m(22, 12, 6);
  SoldierSpec s;
  s.pose = Pose::Dead;
  soldier(m, look, 11, 6, s);
  return m;
}

VoxelModel corpseTwo(const FactionLook& look, int) {
  VoxelModel m(24, 20, 6);
  SoldierSpec s;
  s.pose = Pose::Dead;
  soldier(m, look, 12, 6, s);
  s.kit = Kit::Ammo;
  soldier(m, look, 10, 14, s);
  return m;
}


// ---------------------------------------------------------------------------
// British vehicles: Daimler Dingo, Universal Carrier, Crusader, Cromwell,
// Sherman Firefly, Achilles, Sexton, Churchill and Bedford lorries. Plain
// service-drab paint, the white-red-white recognition flash, black berets.
// ---------------------------------------------------------------------------
// American-pattern running gear (Sherman, M10, Sexton): three bogies a side,
// two small wheels each under a sprung bracket, a raised front sprocket.
void vvss(VoxelModel& b, float x0, float x1, int f) {
  for (float y0 : {0.0f, 21.0f}) {
    tracks(b, {x0, x1, y0, y0 + 5, 9, 6, 2.0f, true, true}, f);
    const float step = (x1 - x0 - 6) / 3.0f;
    for (int k = 0; k < 3; ++k) {
      const int bx = static_cast<int>(x0 + 3 + step * k + step * 0.5f);
      const int yo = y0 < 1 ? 0 : static_cast<int>(y0) + 4;
      b.box(bx - 3, yo, 3, bx + 3, yo + 1, 6, STEEL_DARK);     // bogie bracket
      b.box(bx - 1, yo, 6, bx + 1, yo + 1, 8, STEEL_DARK);     // volute spring
    }
  }
}

// The cast, rounded hull front of the Sherman family.
void shermanNose(VoxelModel& b, int X0, int X1) {
  b.box(X0 + 1, 5, 2, X1 - 3, 21, 9, BASE_DARK);
  for (int z = 2; z < 8; ++z) {                               // final-drive housing, round in section
    const float dz = (z - 4.5f) / 3.5f;
    const int out = static_cast<int>(std::sqrt(std::max(0.0f, 1.0f - dz * dz)) * 4.0f);
    b.box(X1 - 4, 4, z, X1 - 3 + out, 22, z + 1, BASE_DARK);
  }
  for (int y = 6; y < 21; y += 4) b.box(X1, y, 4, X1 + 1, y + 1, 6, STEEL_DARK);  // housing bolts
}

UnitModel britishDingo(const FactionLook& look, int f) {
  const int GX = 42, GY = 18, GZ = 15;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 34;
  for (float wx : {X0 + 5.0f, X1 - 6.0f})
    for (float y0 : {0.0f, 15.0f}) truckWheel(b, wx, 2.5f, y0, y0 + 3, f);
  armourBox(b, X0, X1, 3, 15, 3, 7, -0.35f, -0.3f, -0.25f, BASE);
  armourBox(b, X0 + 1, X1, 3, 15, 7, 10, 1.8f, 0.7f, 0.35f, BASE);   // low, steeply sloped deck
  hollow(b, X0 + 9, 5, 8, X1 - 9, 13, 10);                           // the open crew compartment
  b.box(X0 + 9, 5, 7, X1 - 9, 13, 8, BASE_DARK);
  b.box(X0 + 6, 3, 9, X0 + 9, 15, 10, CANVAS_DARK);                  // folded sliding roof
  b.box(X1 - 9, 6, 9, X1 - 8, 12, 10, STEEL_DARK);                  // driver's visor flap
  for (int y0 : {0, 15}) {                                           // flat mudguards
    b.box(X0 + 1, y0, 6, X0 + 10, y0 + 3, 7, BASE_DARK);
    b.box(X1 - 11, y0, 6, X1 - 1, y0 + 3, 7, BASE_DARK);
  }
  cylY(b, X0 + 16, 6.5f, 1.8f, 15, 16.6f, RUBBER);                   // spare wheel on the side
  b.box(X0 - 1, 6, 4, X0, 12, 7, STEEL_DARK);                        // engine grille at the back
  headlight(b, X1 - 1, 4, 7);
  headlight(b, X1 - 1, 13, 7);
  stampSide(b, X0 + 7, 8, false, nationalMark(look, true));
  stampSide(b, X0 + 7, 8, true, nationalMark(look, true));
  // A Bren on a pintle, the commander behind it.
  const float pc = X0 + 18.0f;
  t.box(static_cast<int>(pc), 8, 9, static_cast<int>(pc) + 1, 10, 11, STEEL_DARK);
  cylX(t, pc - 1, pc + 6, 9, 11.5f, 0.45f, STEEL_DARK);
  t.box(static_cast<int>(pc) + 1, 9, 12, static_cast<int>(pc) + 2, 10, 13, STEEL_DARK);  // curved magazine
  crewman(t, look, pc - 2, 9, 9);
  teamBand(t, 9, 10);
  teamBand(b, 7, 8, X0, X1 - 12);
  um.pivotX = pc;
  um.pivotY = 9;
  finish(um, look, 8111, 6);
  return um;
}

UnitModel britishCarrier(const FactionLook& look, int f) {
  const int GX = 48, GY = 22, GZ = 15;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 39;
  for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 6, 3, 2.1f, false, false}, f);
  // A small open steel box: crew front and back, the engine down the middle.
  b.box(X0 + 1, 4, 2, X1 - 1, 18, 9, BASE);
  armourBox(b, X1 - 7, X1, 4, 18, 2, 9, 0.5f, 0, 0, BASE);
  hollow(b, X0 + 2, 5, 4, X1 - 6, 17, 9);
  b.box(X0 + 2, 5, 3, X1 - 6, 17, 4, BASE_DARK);
  b.box(X0 + 11, 9, 4, X0 + 21, 13, 10, BASE_DARK);                 // engine housing between the crew
  for (int x = X0 + 12; x < X0 + 21; x += 2) b.box(x, 9, 10, x + 1, 13, 11, STEEL_DARK);
  b.box(X1 - 7, 4, 9, X1 - 2, 11, 11, BASE);                        // the gunner's raised box at the front
  b.box(X0 - 1, 0, 6, X1 + 1, 1, 7, BASE_DARK);                     // track guards
  b.box(X0 - 1, 21, 6, X1 + 1, 22, 7, BASE_DARK);
  for (int x : {X0 + 3, X0 + 6}) b.box(x, 1, 7, x + 2, 3, 10, BASE_DARK);  // jerrycans on the side
  b.box(X0 + 1, 18, 7, X0 + 10, 21, 9, BLANKET);                    // bedrolls
  b.box(X0, 6, 7, X0 + 1, 16, 9, STEEL_DARK);                       // rear tow plate
  crewman(b, look, X1 - 9, 14, 5);                                  // driver
  crewman(b, look, X0 + 5, 8, 5);
  crewman(b, look, X0 + 5, 14, 5);
  headlight(b, X1 - 1, 5, 8);
  headlight(b, X1 - 1, 16, 8);
  stampSide(b, X0 + 14, 8, false, nationalMark(look, true));
  stampSide(b, X0 + 14, 8, true, nationalMark(look, true));
  teamBand(b, 8, 9, X0 + 1, X1 - 7);
  // The Bren through the front plate.
  const float pc = X1 - 5.0f;
  cylX(t, pc - 2, pc + 7, 7.5f, 10, 0.45f, STEEL_DARK);
  t.box(static_cast<int>(pc), 7, 11, static_cast<int>(pc) + 1, 8, 12, STEEL_DARK);
  crewman(t, look, pc - 3, 7.5f, 7);
  um.pivotX = pc;
  um.pivotY = 7.5f;
  finish(um, look, 8212, 6, 1.2f);
  return um;
}

// Christie tanks: five big road wheels a side, no return rollers.
UnitModel britishCrusader(const FactionLook& look, int f) {
  const int GX = 68, GY = 24, GZ = 21;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 14, X1 = 54;
  for (float y0 : {1.0f, 18.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 8, 5, 3.3f, false, false}, f);
  b.box(X0 + 1, 6, 2, X1 - 2, 18, 8, BASE_DARK);
  armourBox(b, X1 - 7, X1, 6, 18, 2, 8, -0.7f, 0, 0, BASE_DARK);    // stepped nose
  b.box(X0 - 1, 0, 8, X1 + 1, 24, 9, BASE);                          // track guards
  b.box(X0, 0, 5, X1, 1, 8, BASE);                                   // sand shields over the top run
  b.box(X0, 23, 5, X1, 24, 8, BASE);
  armourBox(b, X0 + 1, X1 - 2, 2, 22, 9, 12, 0.5f, 0.3f, 0.1f, BASE);  // long, low hull
  b.box(X1 - 8, 13, 12, X1 - 4, 19, 13, BASE_LIGHT);                 // driver's hatch, offset right
  b.box(X1 - 3, 14, 10, X1 - 2, 18, 11, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 15; x += 2) b.box(x, 5, 12, x + 1, 19, 13, STEEL_DARK);  // engine louvres
  b.box(X0 + 4, 9, 12, X0 + 12, 15, 14, BASE_DARK);                  // air cleaner housing
  cylY(b, X0 - 1, 7, 1.0f, 6, 9, EXHAUST);
  cylY(b, X0 - 1, 7, 1.0f, 15, 18, EXHAUST);
  b.box(X0 + 18, 1, 9, X0 + 30, 2, 10, STEEL_DARK);                  // tow cable
  headlight(b, X1, 3, 9);
  headlight(b, X1, 20, 9);
  stampSide(b, X0 + 16, 11, false, nationalMark(look, true));
  stampSide(b, X0 + 16, 11, true, nationalMark(look, true));
  // A low, many-sided turret with a broad mantlet and the 6-pounder.
  const float tc = 34.0f;
  armourBox(t, tc - 8, tc + 6, 4, 20, 12, 17, 0.7f, 0.5f, 0.6f, BASE);
  roundPlan(t, tc - 1, 12, 9.5f, 8.6f, 12, 17);
  t.box(static_cast<int>(tc) + 5, 7, 12, static_cast<int>(tc) + 8, 17, 16, BASE_DARK);   // mantlet
  cylX(t, tc + 8, tc + 23, 12, 14.5f, 0.6f, BASE_DARK);              // 6-pdr
  cylX(t, tc + 8, tc + 10, 9.5f, 14.5f, 0.4f, STEEL_DARK);           // Besa
  t.box(static_cast<int>(tc) - 12, 7, 13, static_cast<int>(tc) - 8, 17, 16, BASE);       // turret bin
  t.box(static_cast<int>(tc) - 5, 6, 17, static_cast<int>(tc) + 1, 18, 18, BASE_LIGHT);  // split hatch
  crewman(t, look, tc - 3, 12, 17);
  cylinder(t, tc - 6, 5, 0.5f, 17, 22, STEEL_DARK);                  // wireless aerial
  teamBand(t, 14, 15, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 4401, 7);
  return um;
}

UnitModel britishCromwell(const FactionLook& look, int f) {
  const int GX = 72, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 16, X1 = 55;
  for (float y0 : {0.0f, 21.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 10, 5, 3.6f, false, false}, f);
  b.box(X0 + 1, 5, 2, X1 - 1, 21, 10, BASE_DARK);
  b.box(X1 - 2, 4, 3, X1, 22, 14, BASE);                             // upright nose plate
  b.box(X0, 0, 10, X1, 26, 15, BASE);                                // slab sides over the tracks
  b.box(X0, 0, 10, X1, 1, 11, BASE_DARK);                            // their lower edge in shadow
  b.box(X0, 25, 10, X1, 26, 11, BASE_DARK);
  for (int x = X0 + 4; x < X1 - 2; x += 5)                           // bolted side panels
    for (int y : {0, 25}) b.set(x, y, 13, STEEL_DARK);
  b.box(X1 - 1, 15, 12, X1, 20, 13, STEEL_DARK);                     // driver's visor
  b.box(X1 - 1, 5, 11, X1, 8, 13, STEEL);                            // hull Besa
  cylX(b, X1, X1 + 2, 6.5f, 12, 0.45f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 16; x += 2) b.box(x, 4, 15, x + 1, 22, 16, STEEL_DARK);  // engine deck louvres
  b.box(X0 - 3, 5, 9, X0, 21, 14, BASE_DARK);                        // the big exhaust cowl at the back
  cylY(b, X0 - 2, 11, 1.1f, 7, 10, EXHAUST);
  cylY(b, X0 - 2, 11, 1.1f, 16, 19, EXHAUST);
  b.box(X1 - 6, 0, 15, X1 - 1, 3, 16, BASE_DARK);                    // front mudguards
  b.box(X1 - 6, 23, 15, X1 - 1, 26, 16, BASE_DARK);
  fenderTools(b, X0 + 18, 0, 15);
  headlight(b, X1, 2, 13);
  headlight(b, X1, 23, 13);
  stampSide(b, X0 + 20, 14, false, nationalMark(look, true));
  stampSide(b, X0 + 20, 14, true, nationalMark(look, true));
  // A square, flat-sided turret with a bolted face plate.
  const float tc = 35.0f;
  t.box(static_cast<int>(tc) - 8, 5, 15, static_cast<int>(tc) + 6, 21, 21, BASE);
  t.box(static_cast<int>(tc) + 6, 4, 15, static_cast<int>(tc) + 7, 22, 21, BASE_DARK);   // face plate, wider than the turret
  for (int y = 5; y < 22; y += 4) t.set(static_cast<int>(tc) + 7, y, 20, STEEL_DARK);    // its bolts
  t.box(static_cast<int>(tc) + 7, 10, 16, static_cast<int>(tc) + 9, 16, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 9, tc + 24, 13, 18, 0.8f, BASE_DARK);                 // 75 mm
  cylX(t, tc + 24, tc + 25, 13, 18, 1.0f, BASE_DARK);
  cylX(t, tc + 9, tc + 11, 10, 18, 0.4f, STEEL_DARK);                // coaxial Besa
  t.box(static_cast<int>(tc) - 13, 6, 16, static_cast<int>(tc) - 8, 20, 20, BASE);       // stowage bin
  t.box(static_cast<int>(tc) - 13, 6, 20, static_cast<int>(tc) - 8, 20, 21, CANVAS_DARK);  // tarpaulin on it
  for (int y : {4, 21}) t.box(static_cast<int>(tc) + 2, y, 18, static_cast<int>(tc) + 4, y + 1, 20, STEEL_DARK);  // smoke dischargers
  cylinder(t, tc - 3, 15, 2.2f, 21, 22, BASE);                       // commander's cupola
  crewman(t, look, tc - 3, 15, 22);
  t.box(static_cast<int>(tc) - 4, 6, 21, static_cast<int>(tc), 10, 22, BASE_LIGHT);      // loader's hatch
  cylinder(t, tc - 7, 6, 0.5f, 21, 26, STEEL_DARK);                  // aerial
  teamBand(t, 18, 19, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4502, 8);
  return um;
}

// The Sherman hull, shared by the Firefly.
void shermanHull(VoxelModel& b, const FactionLook& look, int X0, int X1, int f) {
  vvss(b, static_cast<float>(X0), static_cast<float>(X1), f);
  shermanNose(b, X0, X1);
  armourBox(b, X1 - 15, X1, 2, 24, 9, 16, 1.7f, 0, 0.25f, BASE);    // the sloped glacis
  armourBox(b, X0, X1 - 13, 1, 25, 9, 16, 0, 0.6f, 0.15f, BASE);    // upper hull
  b.box(X0 - 1, 1, 9, X1 - 13, 25, 10, BASE_DARK);                   // sponson lip
  b.box(X1 - 11, 5, 14, X1 - 7, 10, 15, BASE_LIGHT);                 // driver's hatches on the glacis
  b.box(X1 - 11, 16, 14, X1 - 7, 21, 15, BASE_LIGHT);
  b.box(X1 - 8, 4, 13, X1 - 6, 8, 14, STEEL);                        // bow MG
  cylX(b, X1 - 6, X1 - 4, 6, 13.5f, 0.45f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 12; x += 2) b.box(x, 6, 16, x + 1, 20, 17, STEEL_DARK);  // engine deck
  b.box(X0 - 2, 5, 6, X0, 21, 12, BASE_DARK);                        // rear plate and exhaust deflector
  b.box(X0 + 16, 1, 16, X0 + 26, 3, 17, WOOD);                       // spare track blocks on the hull side
  headlight(b, X1 - 3, 3, 10);
  headlight(b, X1 - 3, 22, 10);
  stampSide(b, X0 + 14, 14, false, nationalMark(look, true));
  stampSide(b, X0 + 14, 14, true, nationalMark(look, true));
}

UnitModel britishFirefly(const FactionLook& look, int f) {
  const int GX = 96, GY = 26, GZ = 26;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 24, X1 = 62;
  shermanHull(b, look, X0, X1, f);
  // A rounded cast turret, the armoured wireless box hung on its back, and
  // the very long 17-pounder (its muzzle half painted to hide the length).
  const float tc = 43.0f;
  armourBox(t, tc - 8, tc + 7, 4, 22, 16, 22, 0.4f, 0.45f, 0.45f, BASE);
  roundPlan(t, tc, 13, 8.6f, 9.0f, 16, 22);
  t.box(static_cast<int>(tc) - 15, 6, 16, static_cast<int>(tc) - 7, 20, 21, BASE);       // wireless box
  t.box(static_cast<int>(tc) + 6, 8, 16, static_cast<int>(tc) + 9, 18, 21, BASE_DARK);   // mantlet
  cylX(t, tc + 9, tc + 38, 13, 18.5f, 0.75f, BASE_DARK);             // 17-pdr
  cylX(t, tc + 26, tc + 38, 13, 18.5f, 0.75f, MARK_WHITE);           // the light half of the countershading
  for (int x = static_cast<int>(tc) + 27; x < static_cast<int>(tc) + 38; x += 3) cylX(t, x, x + 1, 13, 18.5f, 0.8f, BASE_DARK);
  cylX(t, tc + 38, tc + 41, 13, 18.5f, 1.3f, BASE_DARK);             // muzzle brake
  t.set(static_cast<int>(tc) + 39, 13, 18, STEEL_DARK);
  cylinder(t, tc - 2, 17, 2.3f, 22, 23, BASE);                       // cupola
  crewman(t, look, tc - 2, 17, 23);
  t.box(static_cast<int>(tc) - 3, 6, 22, static_cast<int>(tc) + 1, 10, 23, BASE_LIGHT);
  cylinder(t, tc - 12, 7, 0.5f, 21, 26, STEEL_DARK);                 // aerial
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4603, 8);
  return um;
}

// The M10's angular hull, shared by the Achilles and the Jackson.
void m10Hull(VoxelModel& b, const FactionLook& look, int X0, int X1, int f) {
  vvss(b, static_cast<float>(X0), static_cast<float>(X1), f);
  shermanNose(b, X0, X1);
  // The M10's angular hull: everything sloped, bolt-on armour bosses.
  armourBox(b, X0, X1, 1, 25, 9, 15, 1.8f, 0.9f, 0.7f, BASE);
  for (int x = X0 + 4; x < X1 - 6; x += 6)
    for (int y : {2, 23}) b.set(x, y, 12, STEEL_DARK);
  b.box(X1 - 12, 6, 14, X1 - 8, 11, 15, BASE_LIGHT);                 // drivers' hatches
  b.box(X1 - 12, 15, 14, X1 - 8, 20, 15, BASE_LIGHT);
  for (int x = X0 + 2; x < X0 + 11; x += 2) b.box(x, 7, 15, x + 1, 19, 16, STEEL_DARK);
  b.box(X0 - 2, 6, 6, X0, 20, 11, BASE_DARK);
  headlight(b, X1 - 3, 3, 10);
  headlight(b, X1 - 3, 22, 10);
  stampSide(b, X0 + 13, 13, false, nationalMark(look, true));
  stampSide(b, X0 + 13, 13, true, nationalMark(look, true));
}

UnitModel britishAchilles(const FactionLook& look, int f) {
  const int GX = 96, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 24, X1 = 62;
  m10Hull(b, look, X0, X1, f);
  // An open-topped, five-sided turret, the counterweights hung on its back.
  const float tc = 42.0f;
  armourBox(t, tc - 8, tc + 7, 3, 23, 15, 21, 1.0f, 0.3f, 0.7f, BASE);
  hollow(t, static_cast<int>(tc) - 6, 6, 16, static_cast<int>(tc) + 4, 20, 21);
  t.box(static_cast<int>(tc) - 6, 6, 15, static_cast<int>(tc) + 4, 20, 16, BASE_DARK);
  t.box(static_cast<int>(tc) - 13, 6, 16, static_cast<int>(tc) - 8, 20, 19, BASE_DARK);  // counterweights
  t.box(static_cast<int>(tc) + 6, 9, 16, static_cast<int>(tc) + 10, 17, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 10, tc + 37, 13, 18, 0.75f, BASE_DARK);               // 17-pdr
  cylX(t, tc + 37, tc + 40, 13, 18, 1.3f, BASE_DARK);
  t.set(static_cast<int>(tc) + 38, 13, 18, STEEL_DARK);
  crewman(t, look, tc - 2, 8, 16);
  crewman(t, look, tc - 2, 17, 16);
  b.box(X0 + 4, 3, 15, X0 + 12, 6, 16, CANVAS_DARK);                 // rolled tarpaulin
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4704, 8);
  return um;
}

UnitModel britishSexton(const FactionLook& look, int f) {
  const int GX = 76, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 16, X1 = 54;
  vvss(b, static_cast<float>(X0), static_cast<float>(X1), f);
  shermanNose(b, X0, X1);
  armourBox(b, X1 - 12, X1, 2, 24, 9, 14, 1.2f, 0, 0.1f, BASE);     // glacis
  // A tall open box over the hull, the 25-pounder offset to the right.
  b.box(X0, 1, 9, X1 - 10, 25, 18, BASE);
  hollow(b, X0 + 1, 2, 10, X1 - 11, 24, 18);
  b.box(X0 + 1, 2, 9, X1 - 11, 24, 10, BASE_DARK);
  b.box(X1 - 13, 9, 10, X1 - 9, 17, 16, STEEL_DARK);                 // gun cradle
  bar(b, X1 - 11, 13, 15, X1 + 13, 13, 18.5f, 1.0f, BASE_DARK);      // 25-pdr, elevated a little
  bar(b, X1 + 11, 13, 18.2f, X1 + 14, 13, 18.7f, 1.5f, BASE_DARK);   // muzzle brake
  crewman(b, look, X0 + 6, 6, 10);
  crewman(b, look, X0 + 10, 19, 10);
  crewman(b, look, X0 + 16, 7, 10);
  b.box(X0 + 2, 15, 10, X0 + 7, 23, 13, WOOD);                       // ammunition boxes
  b.box(X0, 0, 17, X1 - 10, 2, 18, CANVAS_DARK);                     // tarpaulin rolled on the rim
  for (int x = X0 + 2; x < X0 + 9; x += 2) b.box(x, 1, 18, x + 1, 25, 19, STEEL_DARK);  // tarpaulin hoops
  b.box(X0 - 2, 5, 6, X0, 21, 12, BASE_DARK);
  headlight(b, X1 - 3, 3, 10);
  headlight(b, X1 - 3, 22, 10);
  stampSide(b, X0 + 10, 16, false, nationalMark(look, true));
  stampSide(b, X0 + 10, 16, true, nationalMark(look, true));
  teamBand(b, 15, 16, X0, X1 - 10);
  finish(um, look, 4805, 7);
  return um;
}

UnitModel britishChurchill(const FactionLook& look, int f) {
  const int GX = 102, GY = 30, GZ = 26;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 23, X1 = 77;
  // Tracks run right round the hull sides, many small wheels hidden behind
  // the panniers; only the top run and the horns at each end show.
  for (float y0 : {0.0f, 24.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 6, 14, 11, 1.6f, true, true}, f);
  for (int y0 : {0, 29}) {
    b.box(X0 + 4, y0, 3, X1 - 4, y0 + 1, 12, BASE);                  // pannier plate
    for (int x = X0 + 7; x < X1 - 6; x += 4) b.box(x, y0, 3, x + 2, y0 + 1, 4, STEEL_DARK);  // mud chutes
    const int dx = (X0 + X1) / 2;
    b.box(dx - 3, y0, 5, dx + 3, y0 + 1, 11, BASE_DARK);             // escape door
    b.set(dx + 2, y0, 8, STEEL);
  }
  b.box(X0 + 2, 6, 3, X1 - 2, 24, 15, BASE_DARK);                    // hull between the tracks
  b.box(X0 + 2, 6, 15, X1 - 2, 24, 16, BASE);                        // deck
  b.box(X1 - 3, 6, 4, X1 - 1, 24, 15, BASE);                         // upright nose
  b.box(X1 - 1, 16, 12, X1, 21, 13, STEEL_DARK);                     // driver's visor
  b.box(X1 - 1, 8, 11, X1, 11, 13, STEEL);                           // Besa ball
  cylX(b, X1, X1 + 2, 9.5f, 12, 0.45f, STEEL_DARK);
  for (int x = X0 + 4; x < X0 + 18; x += 2) b.box(x, 8, 16, x + 1, 22, 17, STEEL_DARK);  // engine louvres
  for (int y0 : {0, 24}) b.box(X0 + 3, y0, 14, X0 + 14, y0 + 6, 17, BASE);  // air intakes on the track tops
  b.box(X0 - 1, 9, 6, X0 + 2, 21, 13, BASE_DARK);                    // rear plate
  cylY(b, X0 - 1, 11, 1.0f, 10, 13, EXHAUST);
  cylY(b, X0 - 1, 11, 1.0f, 17, 20, EXHAUST);
  fenderTools(b, X0 + 22, 0, 15);
  headlight(b, X1 - 1, 7, 14);
  headlight(b, X1 - 1, 22, 14);
  stampSide(b, X0 + 14, 11, false, nationalMark(look, true), 1);
  stampSide(b, X0 + 14, 11, true, nationalMark(look, true), 28);
  // The heavy turret of the Mark VII, cast, with the 75 mm.
  const float tc = 52.0f;
  armourBox(t, tc - 9, tc + 8, 6, 24, 16, 23, 0.25f, 0.25f, 0.3f, BASE);
  roundPlan(t, tc, 15, 10.0f, 9.6f, 16, 23);
  t.box(static_cast<int>(tc) + 7, 11, 17, static_cast<int>(tc) + 10, 19, 22, BASE_DARK);  // mantlet
  cylX(t, tc + 10, tc + 25, 15, 19.5f, 0.8f, BASE_DARK);
  cylX(t, tc + 25, tc + 26, 15, 19.5f, 1.0f, BASE_DARK);
  cylX(t, tc + 10, tc + 12, 12, 19.5f, 0.4f, STEEL_DARK);
  cylinder(t, tc - 3, 19, 2.4f, 23, 24, BASE);
  crewman(t, look, tc - 3, 19, 24);
  t.box(static_cast<int>(tc) - 4, 8, 23, static_cast<int>(tc), 12, 24, BASE_LIGHT);
  t.box(static_cast<int>(tc) - 13, 9, 17, static_cast<int>(tc) - 9, 21, 21, BASE);       // stowage bin
  cylinder(t, tc - 9, 8, 0.5f, 22, 26, STEEL_DARK);
  teamBand(t, 20, 21, 0, static_cast<int>(tc) + 7);
  um.pivotX = tc;
  um.pivotY = 15;
  finish(um, look, 4906, 10, 1.1f);
  return um;
}

// A Bedford cab-forward cab: the driver sits over the engine behind a flat
// two-pane windscreen.
void bedfordCab(VoxelModel& b, int X1, int GY) {
  const int y0 = 2, y1 = GY - 2;
  b.box(X1 - 9, y0, 5, X1, y1, 14, BASE);
  b.box(X1 - 9, y0, 14, X1, y1, 15, BASE_DARK);                      // roof
  b.box(X1 - 1, y0 + 1, 10, X1, y1 - 1, 13, GLASS);                  // windscreen
  b.box(X1 - 1, GY / 2, 10, X1, GY / 2 + 1, 13, BASE);               // its centre bar
  b.box(X1 - 1, y0 + 3, 5, X1, y1 - 3, 9, STEEL_DARK);               // grille
  b.box(X1 - 6, y0, 10, X1 - 2, y0 + 1, 13, GLASS);                  // door windows
  b.box(X1 - 6, y1 - 1, 10, X1 - 2, y1, 13, GLASS);
  for (int yy : {y0 - 2, y1}) {                                      // round mudguards over the front wheels
    b.box(X1 - 8, yy, 6, X1 - 1, yy + 2, 7, BASE_DARK);
    b.box(X1 - 7, yy, 7, X1 - 2, yy + 2, 8, BASE_DARK);
  }
  headlight(b, X1, y0 + 1, 7);
  headlight(b, X1, y1 - 2, 7);
}

UnitModel britishLorry(const FactionLook& look, int f) {
  const int GX = 50, GY = 18, GZ = 17;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 44;
  for (float wx : {X0 + 8.0f, X1 - 5.0f})
    for (float y0 : {0.0f, 15.0f}) truckWheel(b, wx, 3.0f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 15, 5, STEEL_DARK);
  bedfordCab(b, X1, GY);
  // A fuel tanker body, with a rack of jerrycans behind.
  cylX(b, X0 + 4, X1 - 10, 9, 9.5f, 4.4f, BASE_DARK);
  b.box(X0 + 6, 7, 14, X1 - 12, 11, 15, STEEL_DARK);
  for (int x : {X0 + 10, X0 + 20}) cylinder(b, x, 9, 1.2f, 14, 16, STEEL);
  b.box(X0, 3, 5, X0 + 4, 15, 6, STEEL_DARK);
  for (int y = 4; y < 14; y += 3) b.box(X0, y, 6, X0 + 3, y + 2, 10, BASE_DARK);  // jerrycans
  teamBand(b, 6, 7, X0 + 4, X1 - 10);
  stampSide(b, X1 - 5, 13, false, nationalMark(look, true));
  stampSide(b, X1 - 5, 13, true, nationalMark(look, true));
  finish(um, look, 9313, 5, 1.2f);
  return um;
}

UnitModel britishWorkshop(const FactionLook& look, int f) {
  const int GX = 62, GY = 22, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 56;
  for (float wx : {X0 + 6.0f, X0 + 14.0f, X1 - 6.0f})
    for (float y0 : {0.0f, 19.0f}) truckWheel(b, wx, 3.2f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 19, 6, STEEL_DARK);
  bedfordCab(b, X1, GY);
  // A box-bodied workshop with roll-up sides, a crane on the back.
  b.box(X0, 2, 6, X1 - 11, 20, 16, BASE);
  b.box(X0, 2, 16, X1 - 11, 20, 17, BASE_DARK);
  b.box(X0 + 4, 1, 9, X1 - 15, 2, 14, CANVAS_DARK);                  // rolled side shutters
  b.box(X0 + 4, 20, 9, X1 - 15, 21, 14, CANVAS_DARK);
  b.box(X0 + 18, 1, 7, X0 + 22, 2, 9, WOOD);                         // fold-down steps
  b.box(X0 + 2, 8, 17, X0 + 6, 14, 19, STEEL_DARK);                  // crane slewing ring
  bar(b, X0 + 4, 11, 19, X1 - 14, 11, 21, 0.8f, STEEL);              // jib laid forward
  b.box(X1 - 15, 10, 17, X1 - 14, 12, 21, STEEL_DARK);               // jib rest
  b.box(X0 - 1, 4, 4, X0, 18, 6, STEEL_DARK);                        // outrigger
  teamBand(b, 10, 11, X0, X1 - 11);
  stampSide(b, X1 - 5, 13, false, nationalMark(look, true));
  stampSide(b, X1 - 5, 13, true, nationalMark(look, true));
  finish(um, look, 9414, 6, 1.2f);
  return um;
}

// ---------------------------------------------------------------------------
// American vehicles (9.16): M8 Greyhound, M3 half-track, M5 Stuart, M4
// Shermans with the 75 and the 76, M18 Hellcat, M36 Jackson, M7 Priest, the
// Calliope rocket Sherman, M26 Pershing, the Long Tom behind its tractor and
// GMC lorries. Olive drab, the white star, tankers in ribbed helmets.
// ---------------------------------------------------------------------------
// The white star on an engine deck, for the aircraft overhead.
void airStar(VoxelModel& b, const FactionLook& look, float cx, float cy) {
  if (look.marking == pioneer::Marking::WhiteStar || look.marking == pioneer::Marking::StarBar)
    stampTop(b, cx, cy, nationalMark(look, true));
}

// A .50 calibre on a pintle at (x, y), its barrel at height z.
void fiftyCal(VoxelModel& m, float x, float y, int z) {
  m.box(static_cast<int>(x), static_cast<int>(y), z - 3, static_cast<int>(x) + 1, static_cast<int>(y) + 1, z, STEEL_DARK);
  cylX(m, x - 2, x + 7, y, z + 0.5f, 0.45f, STEEL_DARK);
  m.box(static_cast<int>(x) - 2, static_cast<int>(y), z, static_cast<int>(x) - 1, static_cast<int>(y) + 1, z + 1, STEEL);
  m.set(static_cast<int>(x) + 1, static_cast<int>(y) + 1, z, STEEL_DARK);  // ammunition box
}

// The cast 75 mm turret: low and round, the bustle rounded off, a split hatch
// and a .50 on the roof. tc is the ring's centre along X.
void shermanTurret75(VoxelModel& t, const FactionLook& look, float tc, int z0) {
  armourBox(t, tc - 9, tc + 6, 5, 21, z0, z0 + 6, 0.5f, 0.45f, 0.5f, BASE);
  roundPlan(t, tc - 1, 13, 8.6f, 8.2f, z0, z0 + 7);
  t.box(static_cast<int>(tc) + 4, 8, z0 + 1, static_cast<int>(tc) + 7, 18, z0 + 5, BASE_DARK);  // rotor shield
  cylX(t, tc + 7, tc + 21, 13, z0 + 2.5f, 0.8f, BASE_DARK);           // 75 mm M3
  cylX(t, tc + 7, tc + 9, 15.5f, z0 + 2.5f, 0.4f, STEEL_DARK);        // coaxial .30
  t.box(static_cast<int>(tc) - 5, 14, z0 + 6, static_cast<int>(tc) - 1, 19, z0 + 7, BASE_LIGHT);  // split hatch
  crewman(t, look, tc - 3, 16.5f, z0 + 6);
  fiftyCal(t, tc - 6, 9, z0 + 9);
  cylinder(t, tc - 9, 7, 0.5f, z0 + 5, z0 + 11, STEEL_DARK);          // aerial
  teamBand(t, z0 + 3, z0 + 4, 0, static_cast<int>(tc) + 5);
}

UnitModel americanSherman(const FactionLook& look, int f) {
  const int GX = 82, GY = 26, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  const int X0 = 22, X1 = 60;
  shermanHull(um.body, look, X0, X1, f);
  airStar(um.body, look, X0 + 7, 13);
  const float tc = 40.0f;
  shermanTurret75(um.turret, look, tc, 16);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4901, 8);
  return um;
}

// The Sherman with the long 76: the bigger, flat-sided T23 turret and a muzzle brake.
UnitModel americanSherman76(const FactionLook& look, int f) {
  const int GX = 94, GY = 26, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& t = um.turret;
  const int X0 = 28, X1 = 66;
  shermanHull(um.body, look, X0, X1, f);
  airStar(um.body, look, X0 + 7, 13);
  const float tc = 46.0f;
  armourBox(t, tc - 10, tc + 7, 4, 22, 16, 23, 0.35f, 0.3f, 0.35f, BASE);
  roundPlan(t, tc - 2, 13, 10.5f, 9.2f, 16, 23, true);               // the rounded bustle
  t.box(static_cast<int>(tc) + 6, 8, 17, static_cast<int>(tc) + 9, 18, 22, BASE_DARK);   // mantlet
  cylX(t, tc + 9, tc + 32, 13, 19.5f, 0.75f, BASE_DARK);             // 76 mm M1
  cylX(t, tc + 32, tc + 35, 13, 19.5f, 1.25f, BASE_DARK);            // muzzle brake
  t.set(static_cast<int>(tc) + 33, 13, 19, STEEL_DARK);
  cylinder(t, tc - 4, 17, 2.4f, 23, 24, BASE);                       // vision cupola
  cylinder(t, tc - 4, 17, 1.6f, 24, 25, STEEL_DARK);
  crewman(t, look, tc - 4, 17, 24);
  t.box(static_cast<int>(tc) - 4, 6, 23, static_cast<int>(tc), 10, 24, BASE_LIGHT);      // loader's hatch
  fiftyCal(t, tc - 8, 9, 26);
  cylinder(t, tc - 11, 6, 0.5f, 22, 28, STEEL_DARK);
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4902, 8);
  return um;
}

// The Calliope: a 75 mm Sherman with a frame of sixty rocket tubes over the
// turret, turning and elevating with the gun.
UnitModel americanCalliope(const FactionLook& look, int f) {
  const int GX = 82, GY = 28, GZ = 33;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& t = um.turret;
  const int X0 = 22, X1 = 60;
  VoxelModel hull(GX, GY, GZ);
  shermanHull(hull, look, X0, X1, f);
  for (int z = 0; z < GZ; ++z)  // the Sherman hull is 26 wide: shift it into the wider grid
    for (int y = 0; y < GY - 1; ++y)
      for (int x = 0; x < GX; ++x)
        if (const uint8_t c = hull.get(x, y, z)) um.body.set(x, y + 1, z, c);
  airStar(um.body, look, X0 + 7, 14);
  const float tc = 40.0f;
  VoxelModel turret(GX, GY, GZ);
  shermanTurret75(turret, look, tc, 16);
  for (int z = 0; z < GZ; ++z)
    for (int y = 0; y < GY - 1; ++y)
      for (int x = 0; x < GX; ++x)
        if (const uint8_t c = turret.get(x, y, z)) t.set(x, y + 1, z, c);
  // The launcher: a box of tubes on arms from the turret sides, tilted up a little.
  for (int y : {2, 25}) bar(t, tc - 2, y + 0.5f, 18, tc - 2, y + 0.5f, 25, 0.6f, STEEL_DARK);  // side arms
  bar(t, tc + 10, 14, 18.5f, tc + 8, 14, 24, 0.6f, STEEL_DARK);      // linked to the gun barrel
  for (int x = static_cast<int>(tc) - 9; x < static_cast<int>(tc) + 12; ++x) {
    const int lift = (x - static_cast<int>(tc) + 9) / 8;             // the front rides higher
    for (int y = 2; y < 26; ++y)
      for (int z = 24 + lift; z < 29 + lift; ++z) {
        const bool mouth = x == static_cast<int>(tc) + 11 && (y % 2) && (z % 2);
        t.set(x, y, z, mouth ? MARK_BLACK : ((y + z) % 2 ? STEEL : STEEL_DARK));
      }
  }
  um.pivotX = tc;
  um.pivotY = 14;
  finish(um, look, 4903, 8);
  return um;
}

// The M5 Stuart: four road wheels on two bogies, a raised idler, a sloped
// glacis, twin engines under a flat deck, a small turret with its radio bustle.
UnitModel americanStuart(const FactionLook& look, int f) {
  const int GX = 62, GY = 22, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 15, X1 = 47;
  for (float y0 : {0.0f, 17.0f}) {
    tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 8, 4, 2.2f, true, true}, f);
    const int yo = y0 < 1 ? 0 : static_cast<int>(y0) + 4;
    for (int bx : {X0 + 9, X1 - 9}) b.box(bx - 3, yo, 3, bx + 3, yo + 1, 6, STEEL_DARK);  // bogie brackets
  }
  b.box(X0 + 1, 5, 2, X1 - 1, 17, 8, BASE_DARK);
  armourBox(b, X1 - 11, X1, 2, 20, 8, 13, 1.6f, 0, 0.25f, BASE);     // sloped glacis
  armourBox(b, X0, X1 - 10, 1, 21, 8, 13, 0, 0.7f, 0.35f, BASE);     // sponsons with sloped sides
  b.box(X0 - 1, 0, 8, X1 - 3, 22, 9, BASE_DARK);                     // track guards
  b.box(X1 - 8, 4, 12, X1 - 5, 8, 13, BASE_LIGHT);                   // drivers' hatches
  b.box(X1 - 8, 14, 12, X1 - 5, 18, 13, BASE_LIGHT);
  b.box(X1 - 3, 4, 10, X1 - 2, 7, 12, STEEL);                        // bow .30
  cylX(b, X1 - 2, X1, 5.5f, 11, 0.4f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 10; x += 2) b.box(x, 5, 13, x + 1, 17, 14, STEEL_DARK);  // engine grilles
  b.box(X0 - 2, 5, 6, X0, 17, 11, BASE_DARK);                        // rear plate
  headlight(b, X1 - 1, 2, 9);
  headlight(b, X1 - 1, 19, 9);
  stampSide(b, X0 + 12, 12, false, nationalMark(look, true));
  stampSide(b, X0 + 12, 12, true, nationalMark(look, true));
  airStar(b, look, X0 + 5, 11);
  const float tc = 31.0f;
  armourBox(t, tc - 5, tc + 5, 5, 17, 13, 18, 0.3f, 0.2f, 0.35f, BASE);
  t.box(static_cast<int>(tc) - 10, 6, 14, static_cast<int>(tc) - 5, 16, 18, BASE);       // radio bustle
  t.box(static_cast<int>(tc) + 5, 8, 14, static_cast<int>(tc) + 7, 14, 17, BASE_DARK);   // mantlet
  cylX(t, tc + 7, tc + 17, 11, 15.5f, 0.55f, BASE_DARK);             // 37 mm
  cylX(t, tc + 7, tc + 9, 13, 15.5f, 0.35f, STEEL_DARK);             // coaxial .30
  t.box(static_cast<int>(tc) - 3, 7, 18, static_cast<int>(tc) + 1, 15, 19, BASE_LIGHT);  // split hatch
  crewman(t, look, tc - 1, 13, 18);
  fiftyCal(t, tc - 3, 7, 21);
  teamBand(t, 15, 16, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 11;
  finish(um, look, 4911, 7);
  return um;
}

// The M26 Pershing: six big wheels on torsion bars, return rollers, a low
// hull with a long sloped glacis, a big cast turret and the 90 mm.
UnitModel americanPershing(const FactionLook& look, int f) {
  const int GX = 100, GY = 30, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 26, X1 = 72;
  for (float y0 : {1.0f, 23.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 6, 10, 6, 3.2f, true, true}, f);
  b.box(X0 + 1, 7, 2, X1 - 1, 23, 10, BASE_DARK);
  armourBox(b, X1 - 16, X1, 2, 28, 10, 16, 1.9f, 0, 0.15f, BASE);    // long sloped glacis
  armourBox(b, X0, X1 - 15, 1, 29, 10, 16, 0, 0.4f, 0.05f, BASE);    // hull over the tracks
  b.box(X0 - 1, 0, 10, X1 - 2, 30, 11, BASE_DARK);                   // fenders
  b.box(X1 - 13, 5, 15, X1 - 9, 10, 16, BASE_LIGHT);                 // drivers' hatches
  b.box(X1 - 13, 20, 15, X1 - 9, 25, 16, BASE_LIGHT);
  b.box(X1 - 8, 5, 13, X1 - 6, 9, 14, STEEL);                        // bow .30
  cylX(b, X1 - 6, X1 - 4, 7, 13.5f, 0.45f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 16; x += 2) b.box(x, 6, 16, x + 1, 24, 17, STEEL_DARK);  // engine deck grilles
  b.box(X0 - 2, 6, 6, X0, 24, 13, BASE_DARK);
  cylY(b, X0 - 2, 10, 1.2f, 8, 11, EXHAUST);
  cylY(b, X0 - 2, 10, 1.2f, 19, 22, EXHAUST);
  fenderTools(b, X0 + 10, 0, 11);
  b.box(X0 + 4, 29, 11, X0 + 30, 30, 12, STEEL_DARK);                // tow cable
  headlight(b, X1 - 2, 3, 12);
  headlight(b, X1 - 2, 26, 12);
  stampSide(b, X0 + 22, 15, false, nationalMark(look, false));
  stampSide(b, X0 + 22, 15, true, nationalMark(look, false));
  airStar(b, look, X0 + 9, 15);
  const float tc = 48.0f;
  armourBox(t, tc - 12, tc + 9, 4, 26, 16, 24, 0.5f, 0.2f, 0.45f, BASE);
  roundPlan(t, tc - 1, 15, 12.5f, 11.0f, 16, 25);
  t.box(static_cast<int>(tc) - 17, 8, 17, static_cast<int>(tc) - 12, 22, 22, BASE);      // long bustle
  t.box(static_cast<int>(tc) + 8, 10, 17, static_cast<int>(tc) + 12, 20, 23, BASE_DARK); // mantlet
  cylX(t, tc + 12, tc + 40, 15, 20.5f, 0.95f, BASE_DARK);            // 90 mm M3
  cylX(t, tc + 40, tc + 42, 15, 20.5f, 1.6f, BASE_DARK);             // double-baffle brake
  cylX(t, tc + 43, tc + 45, 15, 20.5f, 1.6f, BASE_DARK);
  cylX(t, tc + 42, tc + 43, 15, 20.5f, 0.95f, BASE_DARK);
  cylinder(t, tc - 5, 20, 2.6f, 24, 25, BASE);                       // cupola
  crewman(t, look, tc - 5, 20, 25);
  t.box(static_cast<int>(tc) - 6, 7, 24, static_cast<int>(tc) - 2, 11, 25, BASE_LIGHT);
  fiftyCal(t, tc - 10, 20, 27);
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 8);
  um.pivotX = tc;
  um.pivotY = 15;
  finish(um, look, 4921, 10);
  return um;
}

// The M18 Hellcat: long, low and fast on five wheels a side, an open-topped
// turret with the 76 and its muzzle brake.
UnitModel americanHellcat(const FactionLook& look, int f) {
  const int GX = 90, GY = 24, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 22, X1 = 64;
  for (float y0 : {0.0f, 19.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 8, 5, 2.8f, true, true}, f);
  b.box(X0 + 1, 5, 2, X1 - 1, 19, 8, BASE_DARK);
  armourBox(b, X1 - 12, X1, 1, 23, 8, 13, 1.6f, 0, 0.35f, BASE);     // sloped glacis
  armourBox(b, X0, X1 - 11, 1, 23, 8, 13, 0, 0.5f, 0.45f, BASE);     // low hull with sloped sides
  b.box(X1 - 9, 5, 12, X1 - 6, 9, 13, BASE_LIGHT);                   // drivers' hatches
  b.box(X1 - 9, 15, 12, X1 - 6, 19, 13, BASE_LIGHT);
  for (int x = X0 + 2; x < X0 + 13; x += 2) b.box(x, 6, 13, x + 1, 18, 14, STEEL_DARK);
  b.box(X0 - 2, 5, 6, X0, 19, 11, BASE_DARK);
  b.box(X0 + 14, 0, 9, X0 + 26, 1, 11, BLANKET);                     // bedrolls on the hull side
  b.box(X0 + 4, 21, 12, X0 + 12, 23, 14, CANVAS_DARK);
  headlight(b, X1 - 2, 3, 10);
  headlight(b, X1 - 2, 20, 10);
  stampSide(b, X0 + 16, 11, false, nationalMark(look, true));
  stampSide(b, X0 + 16, 11, true, nationalMark(look, true));
  airStar(b, look, X0 + 6, 12);
  const float tc = 42.0f;
  armourBox(t, tc - 9, tc + 6, 3, 21, 13, 19, 0.9f, 0.5f, 0.75f, BASE);
  hollow(t, static_cast<int>(tc) - 7, 5, 14, static_cast<int>(tc) + 4, 19, 19);
  t.box(static_cast<int>(tc) - 7, 5, 13, static_cast<int>(tc) + 4, 19, 14, BASE_DARK);
  t.box(static_cast<int>(tc) - 13, 6, 14, static_cast<int>(tc) - 9, 18, 18, BASE);       // stowage on the turret's back
  t.box(static_cast<int>(tc) + 5, 8, 14, static_cast<int>(tc) + 8, 16, 18, BASE_DARK);   // mantlet
  cylX(t, tc + 8, tc + 32, 12, 16.5f, 0.7f, BASE_DARK);              // 76 mm M1
  cylX(t, tc + 32, tc + 35, 12, 16.5f, 1.2f, BASE_DARK);             // muzzle brake
  t.set(static_cast<int>(tc) + 33, 12, 16, STEEL_DARK);
  crewman(t, look, tc - 3, 8, 14);
  crewman(t, look, tc - 3, 16, 14);
  fiftyCal(t, tc - 9, 18, 21);                                       // on the ring at the back
  teamBand(t, 16, 17, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 4931, 7);
  return um;
}

// The M36 Jackson: the M10 hull under a big round open-topped turret, its
// heavy bustle balancing the 90 mm.
UnitModel americanJackson(const FactionLook& look, int f) {
  const int GX = 104, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 30, X1 = 68;
  m10Hull(b, look, X0, X1, f);
  airStar(b, look, X0 + 6, 13);
  const float tc = 48.0f;
  armourBox(t, tc - 9, tc + 8, 3, 23, 15, 22, 0.6f, 0.2f, 0.6f, BASE);
  roundPlan(t, tc, 13, 9.5f, 10.2f, 15, 22);
  hollow(t, static_cast<int>(tc) - 6, 6, 16, static_cast<int>(tc) + 5, 20, 22);
  t.box(static_cast<int>(tc) - 6, 6, 15, static_cast<int>(tc) + 5, 20, 16, BASE_DARK);
  t.box(static_cast<int>(tc) - 15, 6, 16, static_cast<int>(tc) - 8, 20, 21, BASE);       // the bustle
  t.box(static_cast<int>(tc) + 7, 9, 16, static_cast<int>(tc) + 11, 17, 21, BASE_DARK);  // mantlet
  cylX(t, tc + 11, tc + 41, 13, 18.5f, 0.9f, BASE_DARK);             // 90 mm M3
  cylX(t, tc + 41, tc + 44, 13, 18.5f, 1.4f, BASE_DARK);             // muzzle brake
  t.set(static_cast<int>(tc) + 42, 13, 18, STEEL_DARK);
  crewman(t, look, tc - 2, 9, 16);
  crewman(t, look, tc - 2, 17, 16);
  fiftyCal(t, tc - 11, 18, 23);
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 7);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 4941, 8);
  return um;
}

// The M7 Priest: a 105 mm howitzer in an open box on the Sherman's running
// gear, offset to the left, with the round machine-gun pulpit at the front right.
UnitModel americanPriest(const FactionLook& look, int f) {
  const int GX = 78, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 16, X1 = 54;
  vvss(b, static_cast<float>(X0), static_cast<float>(X1), f);
  shermanNose(b, X0, X1);
  armourBox(b, X1 - 12, X1, 2, 24, 9, 14, 1.3f, 0, 0.1f, BASE);     // glacis
  b.box(X0, 1, 9, X1 - 10, 25, 16, BASE);                            // the open box, lower than a Sexton's
  hollow(b, X0 + 1, 2, 10, X1 - 11, 24, 16);
  b.box(X0 + 1, 2, 9, X1 - 11, 24, 10, BASE_DARK);
  b.box(X1 - 13, 4, 10, X1 - 9, 12, 15, STEEL_DARK);                 // gun cradle, left of centre
  bar(b, X1 - 11, 8, 14, X1 + 10, 8, 17.5f, 1.15f, BASE_DARK);       // 105 mm M2
  bar(b, X1 + 9, 8, 17.3f, X1 + 11, 8, 17.7f, 1.4f, BASE_DARK);
  cylinder(b, X1 - 13, 19, 3.2f, 10, 19, BASE);                      // the pulpit
  hollow(b, X1 - 15, 17, 14, X1 - 11, 22, 19);
  fiftyCal(b, X1 - 12, 19, 21);
  crewman(b, look, X0 + 5, 6, 10);
  crewman(b, look, X0 + 9, 17, 10);
  crewman(b, look, X1 - 14, 19, 14);
  b.box(X0 + 2, 15, 10, X0 + 7, 23, 13, WOOD);                       // ammunition boxes
  b.box(X0 - 2, 5, 6, X0, 21, 12, BASE_DARK);
  headlight(b, X1 - 3, 3, 10);
  headlight(b, X1 - 3, 22, 10);
  stampSide(b, X0 + 10, 15, false, nationalMark(look, true));
  stampSide(b, X0 + 10, 15, true, nationalMark(look, true));
  teamBand(b, 14, 15, X0, X1 - 10);
  finish(um, look, 4951, 7);
  return um;
}

// The M3 half-track: a square armoured body, the unditching roller at the
// front, a ring mount with a .50 over the cab.
UnitModel americanHalftrack(const FactionLook& look, int f) {
  const int GX = 60, GY = 22, GZ = 20;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 50;
  for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X0 + 22.0f, y0, y0 + 5, 7, 4, 2.0f, false, true}, f);
  for (float y0 : {1.0f, 18.0f}) truckWheel(b, X1 - 7, 2.7f, y0, y0 + 3, f);
  b.box(X0 + 1, 3, 3, X1 - 13, 19, 12, BASE);                        // the square troop body
  armourBox(b, X1 - 14, X1 - 2, 5, 17, 4, 10, 0.5f, 0, 0.35f, BASE); // bonnet
  b.box(X1 - 15, 3, 9, X1 - 13, 19, 13, BASE);                       // the cab's armoured visors
  b.box(X1 - 14, 5, 11, X1 - 13, 17, 12, STEEL_DARK);
  for (int y = 6; y < 16; y += 2) b.box(X1 - 2, y, 5, X1 - 1, y + 1, 9, STEEL_DARK);  // radiator louvres
  cylY(b, X1, 4, 1.5f, 4, 18, STEEL_DARK);                           // unditching roller
  hollow(b, X0 + 2, 4, 6, X1 - 15, 18, 12);                          // open top
  b.box(X0 + 2, 4, 5, X1 - 15, 18, 6, BASE_DARK);
  b.box(X1 - 9, 0, 8, X1 - 3, 3, 9, BASE_DARK);                      // mudguards
  b.box(X1 - 9, 19, 8, X1 - 3, 22, 9, BASE_DARK);
  b.box(X0, 0, 8, X0 + 22, 1, 11, BASE_DARK);                        // stowage racks along the sides
  b.box(X0, 21, 8, X0 + 22, 22, 11, BASE_DARK);
  for (int x : {X0 + 3, X0 + 9}) b.box(x, 0, 11, x + 3, 1, 13, BLANKET);
  b.box(X0 - 1, 6, 5, X0, 16, 11, BASE_DARK);                        // rear door
  for (int i = 0; i < 3; ++i) crewman(b, look, X0 + 5 + i * 6, i % 2 ? 7 : 14, 7);
  headlight(b, X1 - 2, 4, 9);
  headlight(b, X1 - 2, 17, 9);
  stampSide(b, X0 + 13, 10, false, nationalMark(look, true));
  stampSide(b, X0 + 13, 10, true, nationalMark(look, true));
  airStar(b, look, X1 - 8, 11);
  teamBand(b, 10, 11, X0 + 1, X1 - 15);
  // The ring mount over the cab.
  const float pc = X1 - 16.0f;
  for (int a = 0; a < 16; ++a) {
    const float ang = a * kTwoPi / 16.0f;
    t.set(static_cast<int>(pc + std::cos(ang) * 4.0f), static_cast<int>(11 + std::sin(ang) * 4.0f), 14, STEEL_DARK);
  }
  fiftyCal(t, pc + 2, 11, 16);
  crewman(t, look, pc - 1, 11, 12);
  um.pivotX = pc;
  um.pivotY = 11;
  finish(um, look, 4971, 7);
  return um;
}

// The M8 Greyhound: six wheels, a low boat-shaped hull and an open-topped
// round turret with a 37 mm.
UnitModel americanGreyhound(const FactionLook& look, int f) {
  const int GX = 50, GY = 20, GZ = 17;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 7, X1 = 43;
  for (float wx : {X0 + 6.0f, X0 + 13.0f, X1 - 7.0f})
    for (float y0 : {0.0f, 17.0f}) truckWheel(b, wx, 2.7f, y0, y0 + 3, f);
  armourBox(b, X0, X1, 3, 17, 3, 8, -0.6f, -0.4f, -0.3f, BASE);      // boat-shaped lower hull
  armourBox(b, X0 + 1, X1, 2, 18, 8, 11, 1.6f, 0.7f, 0.5f, BASE);
  b.box(X0 + 2, 0, 7, X1 - 2, 3, 8, BASE_DARK);                      // long mudguards with stowage boxes
  b.box(X0 + 2, 17, 7, X1 - 2, 20, 8, BASE_DARK);
  b.box(X0 + 4, 0, 8, X0 + 10, 2, 10, BASE);
  b.box(X0 + 4, 18, 8, X0 + 10, 20, 10, BASE);
  b.box(X1 - 6, 6, 10, X1 - 5, 14, 11, STEEL_DARK);                  // drivers' visors
  headlight(b, X1 - 1, 3, 7);
  headlight(b, X1 - 1, 16, 7);
  stampSide(b, X0 + 9, 9, false, nationalMark(look, true));
  stampSide(b, X0 + 9, 9, true, nationalMark(look, true));
  airStar(b, look, X0 + 6, 10);
  const float tc = 23;
  cylinder(t, tc, 10, 5.0f, 11, 15, BASE);
  hollow(t, static_cast<int>(tc) - 3, 7, 12, static_cast<int>(tc) + 3, 13, 15);
  t.box(static_cast<int>(tc) + 4, 8, 12, static_cast<int>(tc) + 6, 12, 15, BASE_DARK);   // mantlet
  cylX(t, tc + 6, tc + 15, 10, 13.5f, 0.55f, BASE_DARK);             // 37 mm
  crewman(t, look, tc - 1, 10, 12);
  fiftyCal(t, tc - 4, 13, 16);
  teamBand(t, 12, 13);
  um.pivotX = tc;
  um.pivotY = 10;
  finish(um, look, 4981, 6);
  return um;
}

// The GMC "Jimmy": a long bonnet, a soft-topped cab, six wheels.
void gmcCab(VoxelModel& b, int X1, int GY) {
  const int y0 = 2, y1 = GY - 2;
  b.box(X1 - 15, y0, 5, X1 - 9, y1, 11, BASE);                       // cab body
  b.box(X1 - 15, y0, 11, X1 - 9, y1, 13, CANVAS);                    // the canvas top
  b.box(X1 - 10, y0 + 1, 9, X1 - 9, y1 - 1, 12, GLASS);              // fold-flat windscreen
  armourBox(b, X1 - 9, X1, y0 + 2.5f, y1 - 2.5f, 5, 10, 0.2f, 0, 0.25f, BASE);  // long bonnet
  b.box(X1 - 1, y0 + 3, 5, X1, y1 - 3, 9, STEEL_DARK);               // grille guard
  for (int yy : {y0 - 2, y1}) {                                      // flat mudguards
    b.box(X1 - 9, yy, 7, X1 - 1, yy + 2, 8, BASE_DARK);
  }
  headlight(b, X1, y0 + 1, 8);
  headlight(b, X1, y1 - 2, 8);
}

UnitModel americanFuelTruck(const FactionLook& look, int f) {
  const int GX = 52, GY = 18, GZ = 17;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 46;
  for (float wx : {X0 + 5.0f, X0 + 11.0f, X1 - 6.0f})
    for (float y0 : {0.0f, 15.0f}) truckWheel(b, wx, 2.8f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 15, 5, STEEL_DARK);
  gmcCab(b, X1, GY);
  cylX(b, X0, X1 - 16, 9, 9.5f, 4.5f, BASE_DARK);                    // the tank, elliptical
  b.box(X0 + 2, 7, 14, X1 - 18, 11, 15, STEEL_DARK);
  for (int x : {X0 + 6, X0 + 14, X0 + 22}) cylinder(b, x, 9, 1.1f, 14, 16, STEEL);
  b.box(X0 - 1, 4, 4, X0, 14, 7, STEEL_DARK);                        // rear valves
  teamBand(b, 6, 7, X0, X1 - 16);
  stampSide(b, X1 - 12, 10, false, nationalMark(look, true));
  stampSide(b, X1 - 12, 10, true, nationalMark(look, true));
  finish(um, look, 4991, 5, 1.2f);
  return um;
}

UnitModel americanWorkshop(const FactionLook& look, int f) {
  const int GX = 62, GY = 22, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 6, X1 = 56;
  for (float wx : {X0 + 6.0f, X0 + 13.0f, X1 - 7.0f})
    for (float y0 : {0.0f, 19.0f}) truckWheel(b, wx, 3.0f, y0, y0 + 3, f);
  b.box(X0, 3, 3, X1 - 2, 19, 6, STEEL_DARK);
  gmcCab(b, X1, GY);
  // A cargo bed under bows and canvas, a wrecker's boom folded on top.
  b.box(X0, 2, 6, X1 - 16, 20, 14, CANVAS);
  for (int x = X0 + 1; x < X1 - 16; x += 5) b.box(x, 2, 6, x + 1, 20, 15, CANVAS_DARK);  // bows
  b.box(X0, 2, 6, X1 - 16, 20, 7, BASE_DARK);
  b.box(X0 + 3, 9, 14, X0 + 7, 13, 17, STEEL_DARK);                  // boom pivot
  bar(b, X0 + 5, 11, 17, X1 - 17, 11, 19, 0.8f, STEEL);              // boom laid forward
  b.box(X0 - 1, 4, 4, X0, 18, 6, STEEL_DARK);
  teamBand(b, 9, 10, X0, X1 - 16);
  stampSide(b, X1 - 12, 10, false, nationalMark(look, true));
  stampSide(b, X1 - 12, 10, true, nationalMark(look, true));
  finish(um, look, 4992, 6, 1.2f);
  return um;
}

// The Long Tom: the 155 mm gun limbered up behind its M4 tractor, the barrel
// drawn back along the trails.
// The Long Tom's M4 high-speed tractor between x T0 and T0 + 30, its sides at y dy + 1 and dy + 23: tracks, a
// high boxy body, a canvas top. `crew`: the driver and his mate aboard.
void longTomTractor(VoxelModel& b, const FactionLook& look, int T0, int dy, int f, bool crew) {
  const int T1 = T0 + 30;
  for (float y0 : {1.0f, 18.0f}) tracks(b, {T0 + 0.0f, T1 + 0.0f, y0 + dy, y0 + dy + 5, 7, 4, 2.2f, true, true}, f);
  b.box(T0 + 1, dy + 5, 2, T1 - 1, dy + 19, 8, BASE_DARK);
  b.box(T0, dy + 1, 8, T1, dy + 23, 13, BASE);
  b.box(T0 + 4, dy + 2, 13, T1 - 6, dy + 22, 17, CANVAS);            // the crew's canvas top
  b.box(T1 - 6, dy + 3, 13, T1 - 5, dy + 21, 16, GLASS);
  b.box(T1 - 1, dy + 6, 6, T1, dy + 18, 12, STEEL_DARK);             // radiator
  b.box(T0 - 1, dy + 8, 6, T0 + 3, dy + 16, 9, WOOD);                // ammunition locker at the back
  if (crew)
    for (int i = 0; i < 2; ++i) crewman(b, look, T1 - 10 - i * 7, dy + (i ? 7 : 16), 13);
  headlight(b, T1, dy + 3, 11);
  headlight(b, T1, dy + 20, 11);
  stampSide(b, T0 + 14, 12, false, nationalMark(look, true));
  stampSide(b, T0 + 14, 12, true, nationalMark(look, true));
  teamBand(b, 11, 12, T0, T1);
}

// A gunner standing at a towed gun, at the vehicles' scale (9.22): about 13 voxels tall, facing +X. `kneel` sets him
// lower (laying the gun); `shell` gives him a round in his arms (the loader).
void gunner(VoxelModel& m, float cx, float cy, bool kneel, bool shell) {
  const int x = static_cast<int>(cx), y = static_cast<int>(cy);
  const int legs = kneel ? 2 : 5;
  m.box(x, y - 1, 0, x + 1, y, legs, UNIFORM_DARK);                  // legs
  m.box(x, y + 1, 0, x + 1, y + 2, legs, UNIFORM_DARK);
  m.box(x, y - 1, 0, x + 2, y + 2, 1, BOOT);
  m.box(x - 1, y - 1, legs, x + 2, y + 2, legs + 4, UNIFORM);         // body
  m.box(x - 1, y - 1, legs + 3, x + 2, y + 2, legs + 4, WEBBING);
  m.box(x, y, legs + 4, x + 1, y + 1, legs + 6, SKIN);               // head
  m.box(x - 1, y - 1, legs + 6, x + 2, y + 2, legs + 7, HELMET);     // helmet
  if (shell) bar(m, x + 1.5f, y - 0.5f, legs + 2.5f, x + 1.5f, y + 1.5f, legs + 2.5f, 0.8f, MARK_YELLOW);
  else m.box(x + 1, y - 2, legs + 2, x + 3, y - 1, legs + 3, UNIFORM);  // an arm out to the gun
}

UnitModel americanLongTom(const FactionLook& look, int f) {
  const int GX = 96, GY = 24, GZ = 20;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  // The tractor at the front.
  const int T0 = 62;
  longTomTractor(b, look, T0, 0, f, true);
  // The limber, hooked on.
  b.box(T0 - 6, 11, 4, T0, 13, 5, STEEL_DARK);                       // tow bar
  for (float y0 : {2.0f, 19.0f}) truckWheel(b, T0 - 9, 2.6f, y0, y0 + 3, f);
  b.box(T0 - 12, 4, 5, T0 - 6, 20, 7, BASE_DARK);
  // The carriage: split trails closed together, the bogie under the breech.
  bar(b, T0 - 10, 9, 6, 24, 9, 8, 1.0f, BASE_DARK);
  bar(b, T0 - 10, 15, 6, 24, 15, 8, 1.0f, BASE_DARK);
  for (float wx : {12.0f, 19.0f})
    for (float y0 : {1.0f, 19.0f}) truckWheel(b, wx, 3.2f, y0, y0 + 4, f);
  b.box(10, 5, 4, 26, 19, 9, BASE_DARK);                             // bogie frame and cradle
  b.box(14, 6, 9, 24, 18, 12, BASE);                                 // the breech and recoil gear
  bar(b, 24, 12, 11, T0 - 8, 12, 10, 1.25f, BASE_DARK);              // the long 155 mm barrel, drawn back
  bar(b, 10, 12, 11, 14, 12, 11, 1.6f, STEEL_DARK);                  // breech ring
  finish(um, look, 4993, 6, 1.2f);
  return um;
}

// The Long Tom set up to fire (9.22): unhitched, the trails spread wide and dug in, the barrel raised over the
// front, the crew at work; the tractor parked behind the trails.
UnitModel americanLongTomDeployed(const FactionLook& look, int f) {
  const int GX = 120, GY = 40, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const float cy = GY / 2.0f;
  longTomTractor(b, look, 0, 8, f, false);
  // Split trails in a wide V from the carriage back to their spades.
  bar(b, 60, cy - 3, 5, 34, 4, 3, 1.0f, BASE_DARK);
  bar(b, 60, cy + 3, 5, 34, GY - 4, 3, 1.0f, BASE_DARK);
  b.box(31, 2, 0, 35, 7, 4, STEEL_DARK);                              // spades, dug in
  b.box(31, GY - 7, 0, 35, GY - 2, 4, STEEL_DARK);
  b.box(30, 1, 0, 37, 8, 1, EARTH_DARK);                              // the earth thrown up over them
  b.box(30, GY - 8, 0, 37, GY - 1, 1, EARTH_DARK);
  // The carriage on its bogie, jacked up level.
  for (float y0 : {cy - 10, cy + 6}) truckWheel(b, 64, 3.2f, y0, y0 + 4, f);
  b.box(56, cy - 6, 3, 72, cy + 6, 8, BASE_DARK);
  b.box(60, cy - 4, 8, 70, cy + 4, 12, BASE);                         // cradle and recoil gear
  b.box(54, cy - 2, 9, 61, cy + 2, 13, STEEL_DARK);                   // the breech, open for loading
  // The long 155 mm barrel, raised at about fifteen degrees.
  bar(b, 62, cy, 12, GX - 3, cy, 22, 1.3f, BASE_DARK);
  bar(b, GX - 6, cy, 21, GX - 2, cy, 22.5f, 1.6f, STEEL_DARK);       // muzzle
  bar(b, 64, cy, 13.5f, 84, cy, 18, 1.0f, BASE);                      // recoil cylinders along the top
  // Ammunition by the trails, and the crew at work.
  b.box(40, cy - 3, 0, 46, cy + 3, 3, WOOD);
  for (int i = 0; i < 3; ++i) bar(b, 41.5f, cy - 2 + i * 2, 3.5f, 45.5f, cy - 2 + i * 2, 3.5f, 0.8f, MARK_YELLOW);
  gunner(b, 50, cy, false, true);          // the loader with a round
  gunner(b, 58, cy - 9, true, false);      // laying the gun
  gunner(b, 58, cy + 9, false, false);
  gunner(b, 44, cy + 8, false, false);     // the chief of section
  teamBand(b, 7, 8, 56, 72);
  finish(um, look, 4994, 5, 1.2f);
  return um;
}

UnitModel barTeam(const FactionLook& look, int f) { return team(look, f, Kit::Automatic, Kit::Rifle); }

// ---------------------------------------------------------------------------
// Dug-in infantry: the same men down in a trench, or kneeling behind a low
// wall of bags, each with his own stretch of parapet in front so he reads as
// dug in whichever way he faces. Frame 0 keeps low, frame 1 is up and firing.
// ---------------------------------------------------------------------------
enum class Post : uint8_t { Trench, Bags };

float hashf(uint32_t a, uint32_t b) { return (hash32(a * 2654435761u ^ (b + 0x9e3779b9u)) & 0xFFFF) / 65535.0f; }

// A sandbag at soldier scale (about 50 x 30 x 15 cm).
void smallBag(VoxelModel& m, float cx, float cy, float cz, bool alongX, uint32_t seed) {
  const float hx = alongX ? 2.6f : 1.6f, hy = alongX ? 1.6f : 2.6f, hz = 1.1f;
  const float tone = hashf(seed, 3);
  const uint8_t col = tone < 0.55f ? SANDBAG : tone < 0.85f ? SANDBAG_DARK : DRY_GRASS;
  for (int z = static_cast<int>(cz - hz - 1); z <= static_cast<int>(cz + hz + 1); ++z)
    for (int y = static_cast<int>(cy - hy - 1); y <= static_cast<int>(cy + hy + 1); ++y)
      for (int x = static_cast<int>(cx - hx - 1); x <= static_cast<int>(cx + hx + 1); ++x) {
        const float dx = (x + 0.5f - cx) / hx, dy = (y + 0.5f - cy) / hy, dz = (z + 0.5f - cz) / hz;
        if (std::pow(std::abs(dx), 2.4f) + std::pow(std::abs(dy), 2.4f) + dz * dz <= 1.0f)
          m.set(x, y, z, std::abs(dz) > 0.6f && hashf(seed + x * 7 + y, 5) < 0.3f ? static_cast<uint8_t>(SANDBAG_DARK) : col);
      }
}

// The parapet in front of a man (or two) at x = fx, spanning y0..y1.
void parapet(VoxelModel& m, Post post, int fx, int y0, int y1, uint32_t seed) {
  const float mid = (y0 + y1) * 0.5f, half = (y1 - y0) * 0.5f;
  if (post == Post::Trench) {
    // Thrown-up earth, curving back at the ends, a few bags along the top.
    for (int y = y0 - 2; y <= y1 + 2; ++y) {
      const float t = std::abs(y + 0.5f - mid) / (half + 2.0f);
      const int bend = static_cast<int>(t * t * 4.0f);
      const int h = t > 0.85f ? 1 : 2;
      for (int x = fx - bend; x < fx - bend + 4; ++x)
        for (int z = 0; z < h + (x == fx - bend + 1 ? 1 : 0); ++z)
          m.set(x, y, z, hashf(seed + x * 13 + y * 7, z) < 0.35f ? static_cast<uint8_t>(EARTH_DARK) : static_cast<uint8_t>(EARTH));
    }
    for (float y = static_cast<float>(y0); y <= y1; y += 5.4f) smallBag(m, fx + 1.5f, y + 1.5f, 3.0f, false, seed++);
  } else {
    // Three courses of bags in a shallow arc, laid in a stretcher bond.
    for (int course = 0; course < 3; ++course)
      for (float y = static_cast<float>(y0 - 3) + (course & 1) * 2.6f; y <= y1 + 3; y += 5.2f) {
        const float t = std::abs(y - mid) / (half + 3.0f);
        smallBag(m, fx + 1.6f - t * t * 4.0f, y, 1.1f + course * 2.1f, false, seed++);
      }
  }
}

UnitModel dugIn(const FactionLook& look, int f, Post post, Kit lead, Kit second, bool cap = false, bool smock = false,
                bool levy = false, SoldierSpec dress = {}) {
  const bool pair = second != lead || lead == Kit::MachineGun;
  const int GX = 30, GY = pair ? 24 : 16, GZ = 20;
  UnitModel um;
  um.body = VoxelModel(GX, GY, GZ);
  VoxelModel& m = um.body;
  const bool up = f == 1;
  // How far each man sits below the ground line.
  const int sink = post == Post::Trench ? (up ? 7 : 10) : (up ? 0 : 3);
  const int cx = 13;  // the men's feet, front to back
  auto place = [&](float cy, SoldierSpec s) {
    VoxelModel man(GX, GY, 24);
    soldier(man, look, cx, cy, s);
    for (int z = sink; z < 24; ++z)
      for (int y = 0; y < GY; ++y)
        for (int x = 0; x < GX; ++x)
          if (const uint8_t c = man.get(x, y, z)) m.set(x, y, z - sink, c);
  };
  SoldierSpec a;
  a.kit = lead;
  a.cap = cap;
  a.smock = smock;
  a.levy = levy;
  a.aim = up;
  a.frame = 0;
  // The new armies' dress (9.17): headgear, robe, kukri and skin for every man of the post.
  auto dressed = [&](SoldierSpec& x) {
    x.hat = dress.hat;
    x.robe = dress.robe;
    x.kukri = dress.kukri;
    x.tan = dress.tan;
  };
  dressed(a);
  const float leadY = pair ? GY * 0.5f - 4.5f : GY * 0.5f;
  const int fx = cx + 4;
  if (lead == Kit::MachineGun) {
    // The gun lies on the parapet on its bipod; the gunner behind it, the
    // loader beside him with a belt.
    a.kit = Kit::Ammo;
    a.aim = false;
    place(leadY, a);
    SoldierSpec b = a;
    place(leadY + 8, b);
    const int zg = post == Post::Trench ? 4 : 6;
    m.box(cx + 1, static_cast<int>(leadY), zg, cx + 12, static_cast<int>(leadY) + 1, zg + 1, STEEL_DARK);  // barrel and receiver
    m.box(cx, static_cast<int>(leadY), zg, cx + 3, static_cast<int>(leadY) + 1, zg + 1, STOCK);
    m.box(cx + 3, static_cast<int>(leadY) - 1, zg - 1, cx + 6, static_cast<int>(leadY) + 2, zg + 1, STEEL_DARK);
    m.set(cx + 9, static_cast<int>(leadY) - 1, zg - 1, STEEL_DARK);  // bipod
    m.set(cx + 9, static_cast<int>(leadY) + 1, zg - 1, STEEL_DARK);
    m.box(cx + 4, static_cast<int>(leadY) + 1, zg, cx + 5, static_cast<int>(leadY) + 4, zg + 1, BASE_LIGHT);  // the belt
    if (up) m.set(cx + 12, static_cast<int>(leadY), zg, LAMP);  // muzzle glow
    parapet(m, post, fx + 2, static_cast<int>(leadY) - 3, static_cast<int>(leadY) + 10, 811u + f);
  } else {
    place(leadY, a);
    if (pair) {
      SoldierSpec b;
      b.kit = second;
      b.aim = up;
      dressed(b);
      place(leadY + 9, b);
    }
    parapet(m, post, fx + (lead == Kit::RocketTube || lead == Kit::AtRifle || lead == Kit::Bazooka ? 1 : 0), static_cast<int>(leadY) - 3,
            static_cast<int>(leadY) + (pair ? 12 : 3), 523u + static_cast<uint32_t>(lead) * 17u + f);
  }
  return um;
}

UnitModel dugRifleman(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle); }
UnitModel dugSniper(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::ScopedRifle, Kit::ScopedRifle, true, true); }
UnitModel dugEngineer(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Smg, Kit::Smg); }
UnitModel dugMg(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::MachineGun, Kit::Ammo); }
UnitModel dugAt(const FactionLook& look, int f) {
  return dugIn(look, f, Post::Trench, antiTankKit(look), Kit::Rifle);
}
UnitModel bagRifleman(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle); }
UnitModel dugLevy(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle, true, false, true); }
UnitModel bagLevy(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle, true, false, true); }
UnitModel bagSniper(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::ScopedRifle, Kit::ScopedRifle, true, true); }
UnitModel bagEngineer(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Smg, Kit::Smg); }
UnitModel bagMg(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::MachineGun, Kit::Ammo); }
UnitModel bagAt(const FactionLook& look, int f) {
  return dugIn(look, f, Post::Bags, antiTankKit(look), Kit::Rifle);
}
UnitModel dugBar(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Automatic, Kit::Rifle); }
UnitModel bagBar(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Automatic, Kit::Rifle); }


// ---------------------------------------------------------------------------
// The Commonwealth and the French (9.17): the Canadian Ram and its turretless
// Kangaroo, the Wasp flamethrower carrier, the South African Marmon-Herrington
// armoured car; the Somua S35 and Char B1 bis of 1940 and the M10 the Free
// French fought with. Their men: Australians in slouch hats with Owen guns,
// Gurkhas with the kukri, riflemen in the white kepi, goumiers in robes.
// ---------------------------------------------------------------------------
// The Ram's hull: the M3's running gear under a cast upper hull with rounded
// sides and a door in each.
void ramHull(VoxelModel& b, const FactionLook& look, int X0, int X1, int f) {
  vvss(b, static_cast<float>(X0), static_cast<float>(X1), f);
  shermanNose(b, X0, X1);
  armourBox(b, X1 - 13, X1, 2, 24, 9, 16, 1.4f, 0, 0.3f, BASE);     // the cast nose, more upright than a Sherman's
  armourBox(b, X0, X1 - 11, 1, 25, 9, 17, 0, 0.5f, 0.45f, BASE);    // high, round-shouldered upper hull
  b.box(X0 - 1, 1, 9, X1 - 11, 25, 10, BASE_DARK);
  for (int y : {1, 24}) b.box(X0 + 15, y, 11, X0 + 20, y + 1, 15, BASE_DARK);  // the side doors
  for (int y : {1, 24}) b.set(X0 + 19, y, 13, STEEL);                          // their handles
  b.box(X1 - 10, 15, 15, X1 - 6, 20, 16, BASE_LIGHT);                // driver's hatch
  for (int x = X0 + 2; x < X0 + 12; x += 2) b.box(x, 6, 17, x + 1, 20, 18, STEEL_DARK);  // engine deck
  b.box(X0 - 2, 5, 6, X0, 21, 12, BASE_DARK);
  headlight(b, X1 - 3, 3, 10);
  headlight(b, X1 - 3, 22, 10);
  stampSide(b, X0 + 9, 15, false, nationalMark(look, true));
  stampSide(b, X0 + 9, 15, true, nationalMark(look, true));
}

UnitModel canadianRam(const FactionLook& look, int f) {
  const int GX = 82, GY = 26, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 22, X1 = 60;
  ramHull(b, look, X0, X1, f);
  // The small machine-gun turret on the left front of the hull.
  cylinder(b, X1 - 9, 6, 2.6f, 17, 20, BASE);
  cylX(b, X1 - 7, X1 - 3, 6, 18.5f, 0.45f, STEEL_DARK);
  // A cast turret with a broad, flat mantlet and the 6-pounder.
  const float tc = 40.0f;
  armourBox(t, tc - 8, tc + 6, 5, 21, 17, 23, 0.5f, 0.5f, 0.5f, BASE);
  roundPlan(t, tc - 1, 13, 8.2f, 8.0f, 17, 23);
  t.box(static_cast<int>(tc) + 5, 7, 18, static_cast<int>(tc) + 8, 19, 22, BASE_DARK);   // mantlet
  cylX(t, tc + 8, tc + 23, 13, 20, 0.6f, BASE_DARK);                 // 6-pdr
  cylX(t, tc + 8, tc + 10, 9.5f, 20, 0.4f, STEEL_DARK);              // coaxial Browning
  cylinder(t, tc - 3, 16, 2.0f, 23, 24, BASE);                       // cupola
  crewman(t, look, tc - 3, 16, 24);
  t.box(static_cast<int>(tc) - 4, 6, 23, static_cast<int>(tc), 10, 24, BASE_LIGHT);
  cylinder(t, tc - 8, 7, 0.5f, 22, 27, STEEL_DARK);                  // aerial
  teamBand(t, 20, 21, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 5101, 8);
  return um;
}

// The Kangaroo: a Ram with the turret taken off and a section of infantry in
// the hull. Bench seats, an open ring, a Browning on the front.
UnitModel canadianKangaroo(const FactionLook& look, int f) {
  const int GX = 80, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 20, X1 = 58;
  ramHull(b, look, X0, X1, f);
  hollow(b, X0 + 10, 4, 11, X1 - 13, 22, 17);                        // where the turret was: an open well
  b.box(X0 + 10, 4, 10, X1 - 13, 22, 11, BASE_DARK);
  for (int k = 0; k < 4; ++k) {                                      // the section, helmets above the rim
    SoldierSpec s;
    s.frame = k;
    s.kit = Kit::Rifle;
    VoxelModel man(GX, GY, 24);
    soldier(man, look, X0 + 14.0f + (k / 2) * 8, k % 2 ? 17.0f : 9.0f, s);
    for (int z = 6; z < 24; ++z)
      for (int y = 0; y < GY; ++y)
        for (int x = 0; x < GX; ++x)
          if (const uint8_t c = man.get(x, y, z); c && z - 6 + 10 < GZ) b.set(x, y, z - 6 + 10, c);
  }
  b.box(X0 + 8, 1, 16, X0 + 12, 25, 18, BLANKET);                    // kit piled on the engine deck
  teamBand(b, 15, 16, X0, X1 - 12);
  // A Browning on a pintle at the front of the well.
  const float pc = X1 - 14.0f;
  t.box(static_cast<int>(pc), 12, 17, static_cast<int>(pc) + 1, 14, 20, STEEL_DARK);
  cylX(t, pc - 1, pc + 6, 13, 20.5f, 0.45f, STEEL_DARK);
  um.pivotX = pc;
  um.pivotY = 13;
  finish(um, look, 5102, 8);
  return um;
}

// The Wasp: a Universal Carrier with the fuel tank behind and the flame gun
// through the front plate.
UnitModel canadianWasp(const FactionLook& look, int f) {
  UnitModel um = britishCarrier(look, f);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 39;
  hollow(b, X0, 6, 7, X0 + 6, 16, 12);                               // the rear crew seats give way to the fuel tank
  cylY(b, X0 + 3, 10, 3.0f, 5, 17, STEEL);                           // the big fuel tank across the back
  cylY(b, X0 + 3, 10, 3.0f, 10, 11, STEEL_DARK);                     // its band
  b.box(X0 + 3, 10, 13, X0 + 4, 12, 14, STEEL_DARK);                 // the filler
  bar(b, X0 + 5, 11, 9, X1 - 6, 9, 9, 0.5f, RUBBER);                 // the hose along the floor
  t = VoxelModel(t.sizeX(), t.sizeY(), t.sizeZ());
  const float pc = X1 - 5.0f;
  cylX(t, pc - 2, pc + 9, 7.5f, 10, 0.75f, STEEL_DARK);              // the flame projector: a thick tube
  cylX(t, pc + 8, pc + 10, 7.5f, 10, 1.0f, STEEL);                   // its nozzle
  t.set(static_cast<int>(pc) + 10, 7, 10, LAMP);                     // the igniter's flicker
  crewman(t, look, pc - 3, 7.5f, 7);
  return um;
}

// The Marmon-Herrington: a South African armoured car on a Ford truck chassis,
// a faceted welded hull, four wheels and a small open turret with a 2-pounder.
UnitModel marmonHerrington(const FactionLook& look, int f) {
  const int GX = 52, GY = 20, GZ = 18;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 8, X1 = 44;
  for (float wx : {X0 + 6.0f, X1 - 7.0f})
    for (float y0 : {0.0f, 17.0f}) truckWheel(b, wx, 3.0f, y0, y0 + 3, f);
  b.box(X0 + 1, 3, 3, X1 - 1, 17, 5, STEEL_DARK);
  armourBox(b, X0, X1, 2.5f, 17.5f, 5, 9, -0.4f, -0.4f, -0.3f, BASE);  // flared lower hull
  armourBox(b, X0 + 1, X1, 3, 17, 9, 13, 1.5f, 0.6f, 0.45f, BASE);    // faceted upper hull, sloped all round
  b.box(X1 - 5, 7, 11, X1 - 4, 13, 12, STEEL_DARK);                   // driver's visor
  b.box(X0 - 1, 5, 6, X0, 15, 10, STEEL_DARK);                        // rear grille
  for (int y0 : {0, 17}) {                                            // mudguards over the wheels
    b.box(X0 + 2, y0, 8, X0 + 11, y0 + 3, 9, BASE_DARK);
    b.box(X1 - 12, y0, 8, X1 - 2, y0 + 3, 9, BASE_DARK);
  }
  b.box(X0 + 14, 0, 7, X0 + 20, 2, 10, WOOD);                         // sand channels on the side
  b.box(X0 + 14, 18, 7, X0 + 20, 20, 10, WOOD);
  headlight(b, X1 - 1, 4, 9);
  headlight(b, X1 - 1, 15, 9);
  stampSide(b, X0 + 9, 11, false, nationalMark(look, true));
  stampSide(b, X0 + 9, 11, true, nationalMark(look, true));
  // The open, eight-sided turret.
  const float tc = 24.0f;
  armourBox(t, tc - 6, tc + 5, 4, 16, 13, 17, 0.6f, 0.6f, 0.6f, BASE);
  hollow(t, static_cast<int>(tc) - 4, 6, 14, static_cast<int>(tc) + 3, 14, 17);
  t.box(static_cast<int>(tc) + 4, 7, 13, static_cast<int>(tc) + 6, 13, 16, BASE_DARK);   // mantlet
  cylX(t, tc + 6, tc + 17, 10, 15, 0.55f, BASE_DARK);                // 2-pdr
  cylX(t, tc + 6, tc + 8, 7.5f, 15, 0.4f, STEEL_DARK);               // Bren beside it
  crewman(t, look, tc - 1, 10, 14);
  teamBand(t, 14, 15);
  um.pivotX = tc;
  um.pivotY = 10;
  finish(um, look, 5103, 6, 1.3f);
  return um;
}

// The Somua S35: a rounded cast hull, a skirt over the running gear and a
// cast APX turret with the short 47 mm and a cupola.
UnitModel somuaS35(const FactionLook& look, int f) {
  const int GX = 70, GY = 24, GZ = 25;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 15, X1 = 55;
  for (float y0 : {0.0f, 19.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, 9, 8, 2.0f, false, true}, f);
  for (int y0 : {0, 23}) b.box(X0 + 3, y0, 3, X1 - 6, y0 + 1, 8, BASE);  // the armoured skirt over the bogies
  for (int y0 : {0, 23})
    for (int x = X0 + 6; x < X1 - 7; x += 6) b.box(x, y0, 3, x + 2, y0 + 1, 4, STEEL_DARK);  // mud chutes
  b.box(X0 + 1, 5, 2, X1 - 1, 19, 9, BASE_DARK);
  armourBox(b, X0, X1, 1, 23, 8, 15, 1.5f, 1.2f, 0.9f, BASE);        // the cast hull, rounded every way
  roundPlan(b, X1 - 7, 12, 8.0f, 11.0f, 8, 14, false);
  b.box(X1 - 7, 14, 14, X1 - 4, 18, 15, STEEL_DARK);                 // driver's visor
  for (int x = X0 + 2; x < X0 + 11; x += 2) b.box(x, 6, 14, x + 1, 18, 15, STEEL_DARK);  // engine grille
  b.box(X0 - 1, 9, 9, X0 + 1, 15, 12, BASE_DARK);                    // the tail
  headlight(b, X1 - 2, 4, 11);
  stampSide(b, X0 + 13, 13, false, nationalMark(look, true));
  stampSide(b, X0 + 13, 13, true, nationalMark(look, true));
  const float tc = 36.0f;
  armourBox(t, tc - 7, tc + 5, 6, 18, 15, 21, 0.6f, 0.6f, 0.6f, BASE);
  roundPlan(t, tc - 1, 12, 6.8f, 6.4f, 15, 21);
  t.box(static_cast<int>(tc) + 4, 10, 16, static_cast<int>(tc) + 6, 15, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 6, tc + 15, 12, 18, 0.6f, BASE_DARK);                 // 47 mm SA35
  cylX(t, tc + 6, tc + 8, 14.5f, 18, 0.4f, STEEL_DARK);              // coaxial MG
  cylinder(t, tc - 2, 12, 2.2f, 21, 24, BASE);                       // the tall cupola
  dome(t, tc - 2, 12, 24, 2.2f, 2.2f, 1, BASE_DARK);
  crewman(t, look, tc - 7, 12, 17);                                  // the commander out of the rear hatch
  teamBand(t, 18, 19, 0, static_cast<int>(tc) + 4);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 5201, 8);
  return um;
}

// The Char B1 bis: tall, long, its tracks running right round the hull; a
// 75 mm howitzer low in the right of the bow and a 47 mm in the turret.
UnitModel charB1bis(const FactionLook& look, int f) {
  const int GX = 100, GY = 30, GZ = 30;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 22, X1 = 76;
  for (float y0 : {0.0f, 23.0f}) tracks(b, {X0 + 0.0f, X1 + 0.0f, y0, y0 + 7, 16, 12, 1.8f, true, true}, f);
  for (int y0 : {0, 29}) {
    b.box(X0 + 6, y0, 4, X1 - 6, y0 + 1, 13, BASE);                  // the side plates hiding the bogies
    for (int x = X0 + 8; x < X1 - 8; x += 5) b.box(x, y0, 4, x + 2, y0 + 1, 5, STEEL_DARK);  // mud chutes
    b.box(X0 + 20, y0, 7, X0 + 26, y0 + 1, 12, BASE_DARK);           // the side door
  }
  b.box(X0 + 3, 7, 3, X1 - 3, 23, 18, BASE);                         // the tall box of the hull between the tracks
  armourBox(b, X1 - 10, X1 - 1, 7, 23, 12, 19, 1.0f, 0, 0, BASE);    // a short sloped glacis
  b.box(X0 + 3, 7, 18, X1 - 10, 23, 19, BASE_DARK);
  // The bow howitzer in its casemate on the right.
  b.box(X1 - 4, 15, 7, X1, 22, 12, BASE_DARK);
  cylX(b, X1, X1 + 7, 18.5f, 9.5f, 1.0f, BASE_DARK);
  b.box(X1 - 4, 9, 13, X1 - 1, 13, 15, STEEL_DARK);                  // driver's visor beside it
  for (int x = X0 + 4; x < X0 + 18; x += 2) b.box(x, 9, 19, x + 1, 21, 20, STEEL_DARK);  // the engine louvres
  b.box(X0, 9, 8, X0 + 3, 21, 14, BASE_DARK);                        // the tail
  headlight(b, X1 - 1, 8, 15);
  stampSide(b, X0 + 34, 12, false, nationalMark(look, true));
  stampSide(b, X0 + 34, 12, true, nationalMark(look, true));
  // The cast APX4 turret, small for the hull, with the 47 mm SA35.
  const float tc = 50.0f;
  armourBox(t, tc - 7, tc + 5, 9, 21, 19, 25, 0.6f, 0.6f, 0.6f, BASE);
  roundPlan(t, tc - 1, 15, 6.8f, 6.4f, 19, 25);
  t.box(static_cast<int>(tc) + 4, 13, 20, static_cast<int>(tc) + 6, 18, 24, BASE_DARK);
  cylX(t, tc + 6, tc + 15, 15, 22, 0.6f, BASE_DARK);
  cylX(t, tc + 6, tc + 8, 17.5f, 22, 0.4f, STEEL_DARK);
  cylinder(t, tc - 2, 15, 2.2f, 25, 28, BASE);                       // cupola
  dome(t, tc - 2, 15, 28, 2.2f, 2.2f, 1, BASE_DARK);
  crewman(t, look, tc - 7, 15, 21);
  teamBand(t, 22, 23, 0, static_cast<int>(tc) + 4);
  teamBand(b, 16, 17, X0 + 4, X1 - 10);
  um.pivotX = tc;
  um.pivotY = 15;
  finish(um, look, 5202, 9);
  return um;
}

// The M10 the Free French fought with: the Achilles' hull and open turret with
// the 3-inch gun - shorter, no muzzle brake, wedge-shaped counterweights.
UnitModel frenchM10(const FactionLook& look, int f) {
  const int GX = 90, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 24, X1 = 62;
  m10Hull(b, look, X0, X1, f);
  airStar(b, look, X0 + 6, 13);
  const float tc = 42.0f;
  armourBox(t, tc - 8, tc + 7, 3, 23, 15, 21, 1.0f, 0.3f, 0.7f, BASE);
  hollow(t, static_cast<int>(tc) - 6, 6, 16, static_cast<int>(tc) + 4, 20, 21);
  t.box(static_cast<int>(tc) - 6, 6, 15, static_cast<int>(tc) + 4, 20, 16, BASE_DARK);
  armourBox(t, tc - 14, tc - 8, 6, 20, 15, 20, 0, 1.2f, 0, BASE_DARK);  // wedge counterweights
  t.box(static_cast<int>(tc) + 6, 9, 16, static_cast<int>(tc) + 10, 17, 20, BASE_DARK);  // mantlet
  cylX(t, tc + 10, tc + 30, 13, 18, 0.7f, BASE_DARK);                // 3-inch M7
  cylX(t, tc + 29, tc + 31, 13, 18, 0.9f, BASE_DARK);
  crewman(t, look, tc - 2, 8, 16);
  crewman(t, look, tc - 2, 17, 16);
  fiftyCal(t, tc - 6, 20, 21);
  teamBand(t, 19, 20, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 5203, 8);
  return um;
}

// The new armies' men.
SoldierSpec dressOf(SoldierSpec::Hat hat, bool robe = false, bool kukri = false, bool tan = false) {
  SoldierSpec d;
  d.hat = hat;
  d.robe = robe;
  d.kukri = kukri;
  d.tan = tan;
  return d;
}
UnitModel dressed(const FactionLook& look, int f, Kit kit, const SoldierSpec& d) {
  UnitModel um;
  um.body = VoxelModel(20, 12, 21);
  SoldierSpec s = d;
  s.kit = kit;
  s.frame = f;
  soldier(um.body, look, 10, 6, s);
  return um;
}
const SoldierSpec kDigger = dressOf(SoldierSpec::Hat::Slouch);
const SoldierSpec kGurkha = dressOf(SoldierSpec::Hat::Gurkha, false, true, true);
const SoldierSpec kKepi = dressOf(SoldierSpec::Hat::Kepi);
const SoldierSpec kGoumier = dressOf(SoldierSpec::Hat::Turban, true, false, true);
UnitModel digger(const FactionLook& look, int f) { return dressed(look, f, Kit::Smg, kDigger); }
UnitModel gurkha(const FactionLook& look, int f) { return dressed(look, f, Kit::Rifle, kGurkha); }
UnitModel kepiRifleman(const FactionLook& look, int f) { return dressed(look, f, Kit::Rifle, kKepi); }
UnitModel goumier(const FactionLook& look, int f) { return dressed(look, f, Kit::Rifle, kGoumier); }
UnitModel dugDigger(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Smg, Kit::Smg, false, false, false, kDigger); }
UnitModel bagDigger(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Smg, Kit::Smg, false, false, false, kDigger); }
UnitModel dugGurkha(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle, false, false, false, kGurkha); }
UnitModel bagGurkha(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle, false, false, false, kGurkha); }
UnitModel dugKepi(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle, false, false, false, kKepi); }
UnitModel bagKepi(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle, false, false, false, kKepi); }
UnitModel dugGoumier(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle, false, false, false, kGoumier); }
UnitModel bagGoumier(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle, false, false, false, kGoumier); }
VoxelModel corpseDressed(const FactionLook& look, const SoldierSpec& d) {
  VoxelModel m(22, 12, 6);
  SoldierSpec s = d;
  s.pose = Pose::Dead;
  soldier(m, look, 11, 6, s);
  return m;
}
VoxelModel corpseGurkha(const FactionLook& look, int) { return corpseDressed(look, kGurkha); }
VoxelModel corpseGoumier(const FactionLook& look, int) { return corpseDressed(look, kGoumier); }

// ---------------------------------------------------------------------------
// The Pacific (9.18): Japanese armour, the Marines' amphibians and Shermans
// ---------------------------------------------------------------------------
// The Japanese bell-crank bogies: pairs of small road wheels under a long arm, the sprocket high in front.
void bellCrank(VoxelModel& b, float x0, float x1, int y0, int y1, int f, int wheels) {
  tracks(b, {x0, x1, static_cast<float>(y0), static_cast<float>(y1), 7, wheels, 1.8f, true, true}, f);
  const int yo = y0 < 1 ? 0 : y1 - 1;
  for (int k = 0; k < wheels / 2; ++k) {  // the arms joining each pair
    const float cx = x0 + 4 + (x1 - x0 - 8) * (k + 0.5f) / (wheels / 2);
    b.box(static_cast<int>(cx) - 3, yo, 3, static_cast<int>(cx) + 3, yo + 1, 4, STEEL_DARK);
  }
}
// Rivet heads along a line (the riveted Japanese hulls).
void rivets(VoxelModel& b, int x0, int x1, int y, int z) {
  for (int x = x0; x < x1; x += 3) b.set(x, y, z, BASE_DARK);
}

// The Type 95 Ha-Go: a small light tank, a riveted hull with the driver's cab stepped out at the front and a small
// turret off to the left with the 37 mm.
UnitModel japaneseHaGo(const FactionLook& look, int f) {
  const int GX = 56, GY = 20, GZ = 21;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 14, X1 = 44;
  for (int y0 : {0, 16}) bellCrank(b, X0 + 0.0f, X1 + 0.0f, y0, y0 + 4, f, 4);
  b.box(X0 + 1, 4, 2, X1 - 1, 16, 8, BASE_DARK);
  b.box(X0, 1, 8, X1 - 2, 19, 12, BASE);                              // the riveted superstructure
  armourBox(b, X1 - 9, X1, 3, 17, 8, 12, 1.2f, 0, 0.2f, BASE);       // the stepped nose
  b.box(X1 - 8, 11, 12, X1 - 4, 17, 15, BASE);                        // the driver's cab, raised on the right
  b.box(X1 - 4, 12, 13, X1 - 3, 16, 14, STEEL_DARK);                  // its vision slit
  b.box(X1 - 8, 3, 12, X1 - 5, 7, 13, BASE_LIGHT);                    // the hull MG's blister
  cylX(b, X1 - 5, X1 - 2, 5, 12.5f, 0.4f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 9; x += 2) b.box(x, 4, 12, x + 1, 16, 13, STEEL_DARK);  // engine louvres
  b.box(X0 - 2, 3, 6, X0, 17, 10, BASE_DARK);                         // exhaust and silencer at the back
  cylY(b, X0 - 1, 10, 1.2f, 2, 17, RUST);
  rivets(b, X0 + 1, X1 - 3, 1, 11);
  rivets(b, X0 + 1, X1 - 3, 18, 11);
  stampSide(b, X0 + 11, 11, false, nationalMark(look, true));
  stampSide(b, X0 + 11, 11, true, nationalMark(look, true));
  const float tc = 29.0f;
  roundPlan(t, tc, 7, 5.0f, 4.6f, 12, 17);                            // the turret, offset to the left
  t.box(static_cast<int>(tc) - 6, 5, 13, static_cast<int>(tc) - 4, 10, 16, BASE);  // the rear MG mount
  cylX(t, tc + 4, tc + 13, 7, 14.5f, 0.5f, BASE_DARK);               // 37 mm Type 94
  dome(t, tc - 1, 7, 17, 2.2f, 2.2f, 1, BASE_DARK);                   // the cupola
  crewman(t, look, tc - 1, 7, 17);
  teamBand(t, 15, 16, 0, static_cast<int>(tc) + 4);
  um.pivotX = tc;
  um.pivotY = 7;
  finish(um, look, 5301, 7);
  return um;
}

// The Type 97 Chi-Ha (Shinhoto): a riveted hull with the long engine deck, a bigger turret with the high-velocity
// 47 mm and the radio's hoop aerial round it.
UnitModel japaneseChiHa(const FactionLook& look, int f) {
  const int GX = 70, GY = 24, GZ = 25;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 16, X1 = 54;
  for (int y0 : {0, 19}) bellCrank(b, X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, f, 6);
  b.box(X0 + 1, 5, 2, X1 - 1, 19, 9, BASE_DARK);
  b.box(X0, 1, 9, X1 - 3, 23, 14, BASE);
  armourBox(b, X1 - 11, X1, 3, 21, 9, 14, 1.5f, 0, 0.2f, BASE);      // the nose plates
  b.box(X1 - 10, 13, 14, X1 - 5, 20, 16, BASE);                       // the driver's position
  b.box(X1 - 5, 14, 14, X1 - 4, 18, 15, STEEL_DARK);
  b.box(X1 - 10, 4, 14, X1 - 7, 8, 15, BASE_LIGHT);                   // the hull MG
  cylX(b, X1 - 7, X1 - 4, 6, 14.5f, 0.4f, STEEL_DARK);
  for (int x = X0 + 2; x < X0 + 13; x += 2) b.box(x, 5, 14, x + 1, 19, 15, STEEL_DARK);  // the long engine deck
  cylY(b, X0 + 4, 15, 1.2f, 1, 4, RUST);                              // the silencers along the left
  cylY(b, X0 + 8, 15, 1.2f, 1, 4, RUST);
  b.box(X0 - 2, 4, 6, X0, 20, 12, BASE_DARK);
  rivets(b, X0 + 1, X1 - 3, 1, 13);
  rivets(b, X0 + 1, X1 - 3, 22, 13);
  stampSide(b, X0 + 16, 13, false, nationalMark(look, true));
  stampSide(b, X0 + 16, 13, true, nationalMark(look, true));
  const float tc = 34.0f;
  armourBox(t, tc - 8, tc + 5, 5, 19, 14, 20, 0.5f, 0.4f, 0.5f, BASE);
  t.box(static_cast<int>(tc) - 12, 7, 15, static_cast<int>(tc) - 8, 17, 19, BASE);  // the bustle
  t.box(static_cast<int>(tc) + 5, 9, 15, static_cast<int>(tc) + 7, 15, 19, BASE_DARK);
  cylX(t, tc + 7, tc + 21, 12, 17, 0.6f, BASE_DARK);                  // 47 mm Type 1
  cylinder(t, tc - 3, 12, 2.0f, 20, 22, BASE);                        // the cupola
  for (int a = 0; a < 20; ++a) {                                      // the hoop aerial round the turret
    const float ang = a * kTwoPi / 20.0f;
    t.set(static_cast<int>(tc - 2 + std::cos(ang) * 8.0f), static_cast<int>(12 + std::sin(ang) * 8.0f), 21, STEEL_DARK);
  }
  crewman(t, look, tc - 3, 12, 20);
  teamBand(t, 17, 18, 0, static_cast<int>(tc) + 5);
  um.pivotX = tc;
  um.pivotY = 12;
  finish(um, look, 5303, 8);
  return um;
}

// The Type 1 Ho-Ni I: a Chi-Ha chassis with an open casemate at the front and the Type 90 75 mm field gun.
UnitModel japaneseHoNi(const FactionLook& look, int f) {
  const int GX = 76, GY = 24, GZ = 22;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 16, X1 = 54;
  for (int y0 : {0, 19}) bellCrank(b, X0 + 0.0f, X1 + 0.0f, y0, y0 + 5, f, 6);
  b.box(X0 + 1, 5, 2, X1 - 1, 19, 9, BASE_DARK);
  b.box(X0, 1, 9, X1 - 3, 23, 13, BASE);
  armourBox(b, X1 - 11, X1, 3, 21, 9, 13, 1.5f, 0, 0.2f, BASE);
  // The casemate: three sloped plates round the gun, open at the top and the back.
  armourBox(b, X1 - 20, X1 - 6, 3, 21, 13, 19, 0.9f, 0, 0.6f, BASE);
  hollow(b, X1 - 19, 5, 13, X1 - 8, 19, 19);
  b.box(X1 - 8, 9, 14, X1 - 6, 15, 18, BASE_DARK);                    // the gun shield
  bar(b, X1 - 14, 12, 16, X1 + 12, 12, 16, 0.85f, BASE_DARK);         // 75 mm Type 90
  bar(b, X1 + 10, 12, 16, X1 + 12, 12, 16, 1.1f, STEEL_DARK);         // muzzle brake
  b.box(X1 - 16, 9, 13, X1 - 11, 15, 16, STEEL);                      // breech
  for (int i = 0; i < 2; ++i) crewman(b, look, X1 - 17 + i * 5, i ? 7 : 17, 13);
  for (int x = X0 + 2; x < X0 + 13; x += 2) b.box(x, 5, 13, x + 1, 19, 14, STEEL_DARK);
  b.box(X0 - 2, 4, 6, X0, 20, 12, BASE_DARK);
  rivets(b, X0 + 1, X1 - 3, 1, 12);
  rivets(b, X0 + 1, X1 - 3, 22, 12);
  stampSide(b, X0 + 10, 12, false, nationalMark(look, true));
  stampSide(b, X0 + 10, 12, true, nationalMark(look, true));
  teamBand(b, 11, 12, X0, X1 - 20);
  finish(um, look, 5305, 8);
  return um;
}

// The Type 97 Te-Ke tankette: tiny, a short hull, a one-man turret with the 37 mm.
UnitModel japaneseTeKe(const FactionLook& look, int f) {
  const int GX = 46, GY = 18, GZ = 18;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 11, X1 = 36;
  for (int y0 : {0, 14}) bellCrank(b, X0 + 0.0f, X1 + 0.0f, y0, y0 + 4, f, 4);
  b.box(X0 + 1, 4, 2, X1 - 1, 14, 7, BASE_DARK);
  b.box(X0, 1, 7, X1 - 2, 17, 11, BASE);
  armourBox(b, X1 - 8, X1, 2, 16, 7, 11, 1.4f, 0, 0.3f, BASE);
  b.box(X1 - 7, 9, 11, X1 - 4, 15, 13, BASE);                         // the driver's hood
  b.box(X0 - 1, 3, 5, X0, 15, 9, BASE_DARK);
  rivets(b, X0 + 1, X1 - 3, 1, 10);
  rivets(b, X0 + 1, X1 - 3, 16, 10);
  stampSide(b, X0 + 7, 10, false, nationalMark(look, true));
  stampSide(b, X0 + 7, 10, true, nationalMark(look, true));
  const float tc = 22.0f;
  roundPlan(t, tc, 8, 4.0f, 3.8f, 11, 15);
  cylX(t, tc + 3, tc + 10, 8, 13, 0.45f, BASE_DARK);
  crewman(t, look, tc - 1, 8, 15);
  teamBand(t, 13, 14, 0, static_cast<int>(tc) + 3);
  um.pivotX = tc;
  um.pivotY = 8;
  finish(um, look, 5307, 6);
  return um;
}

// The Type 1 Ho-Ha: a half-track with an angular armoured body, open on top, wheels at the front.
UnitModel japaneseHoHa(const FactionLook& look, int f) {
  const int GX = 62, GY = 22, GZ = 19;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 8, X1 = 52;
  for (float y0 : {1.0f, 16.0f}) tracks(b, {X0 + 0.0f, X0 + 24.0f, y0, y0 + 5, 7, 4, 2.0f, false, true}, f);
  for (float y0 : {1.0f, 18.0f}) truckWheel(b, X1 - 7, 2.6f, y0, y0 + 3, f);
  armourBox(b, X0 + 1, X1 - 13, 2, 20, 3, 12, 0, 0.4f, 0.4f, BASE);  // the angular body, sides leaning in
  armourBox(b, X1 - 14, X1 - 2, 5, 17, 4, 10, 0.7f, 0, 0.35f, BASE); // the bonnet
  b.box(X1 - 15, 3, 9, X1 - 13, 19, 13, BASE);
  b.box(X1 - 14, 5, 11, X1 - 13, 17, 12, STEEL_DARK);
  hollow(b, X0 + 2, 4, 6, X1 - 15, 18, 12);
  b.box(X0 + 2, 4, 5, X1 - 15, 18, 6, BASE_DARK);
  for (int i = 0; i < 3; ++i) crewman(b, look, X0 + 5 + i * 7, i % 2 ? 7 : 14, 7);
  cylX(b, X1 - 17, X1 - 12, 11, 13.5f, 0.4f, STEEL_DARK);             // the MG over the cab
  rivets(b, X0 + 2, X1 - 14, 2, 10);
  rivets(b, X0 + 2, X1 - 14, 19, 10);
  headlight(b, X1 - 2, 5, 8);
  headlight(b, X1 - 2, 16, 8);
  stampSide(b, X0 + 13, 10, false, nationalMark(look, true));
  stampSide(b, X0 + 13, 10, true, nationalMark(look, true));
  teamBand(b, 10, 11, X0 + 1, X1 - 15);
  finish(um, look, 5309, 7);
  return um;
}

// The Type 92 10 cm gun behind its Type 98 Ro-Ke tractor: a long barrel on a split-trail carriage.
// The Type 98 Ro-Ke tractor between x T0 and T0 + 24, its sides at y dy + 1 and dy + 21.
void type98Tractor(VoxelModel& b, const FactionLook& look, int T0, int dy, int f, bool crew) {
  const int T1 = T0 + 24;
  for (int y0 : {1, 16}) bellCrank(b, T0 + 0.0f, T1 + 0.0f, y0 + dy, y0 + dy + 5, f, 4);
  b.box(T0 + 1, dy + 5, 2, T1 - 1, dy + 17, 8, BASE_DARK);
  b.box(T0, dy + 2, 8, T1, dy + 20, 12, BASE);
  b.box(T0 + 3, dy + 3, 12, T1 - 7, dy + 19, 15, CANVAS);            // the crew's canvas hood
  b.box(T1 - 7, dy + 4, 12, T1 - 6, dy + 18, 14, GLASS);
  if (crew)
    for (int i = 0; i < 2; ++i) crewman(b, look, T1 - 11 - i * 6, dy + (i ? 6 : 15), 12);
  stampSide(b, T0 + 10, 11, false, nationalMark(look, true));
  stampSide(b, T0 + 10, 11, true, nationalMark(look, true));
  teamBand(b, 10, 11, T0, T1);
}

UnitModel japaneseType92(const FactionLook& look, int f) {
  const int GX = 86, GY = 22, GZ = 18;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int T0 = 58;
  type98Tractor(b, look, T0, 0, f, true);
  b.box(T0 - 5, 10, 4, T0, 12, 5, STEEL_DARK);                        // tow bar
  bar(b, T0 - 8, 8, 6, 22, 8, 7, 0.9f, BASE_DARK);                    // trails
  bar(b, T0 - 8, 14, 6, 22, 14, 7, 0.9f, BASE_DARK);
  for (float y0 : {1.0f, 17.0f}) truckWheel(b, 16, 3.4f, y0, y0 + 4, f);
  b.box(11, 5, 4, 23, 17, 8, BASE_DARK);
  b.box(13, 7, 8, 21, 15, 11, BASE);                                  // breech and recoil gear
  b.box(18, 5, 6, 22, 17, 12, BASE_DARK);                             // the shield
  bar(b, 22, 11, 10, T0 - 8, 11, 9, 1.05f, BASE_DARK);                // the long 105 mm barrel, drawn back
  finish(um, look, 5311, 6, 1.2f);
  return um;
}

// The Type 92 set up to fire (9.22): trails spread, the shield forward, the long barrel raised; the tractor behind.
UnitModel japaneseType92Deployed(const FactionLook& look, int f) {
  const int GX = 100, GY = 36, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const float cy = GY / 2.0f;
  type98Tractor(b, look, 0, 7, f, false);
  bar(b, 52, cy - 3, 5, 30, 4, 3, 0.9f, BASE_DARK);                   // trails
  bar(b, 52, cy + 3, 5, 30, GY - 4, 3, 0.9f, BASE_DARK);
  b.box(27, 2, 0, 31, 6, 3, STEEL_DARK);
  b.box(27, GY - 6, 0, 31, GY - 2, 3, STEEL_DARK);
  b.box(26, 1, 0, 33, 7, 1, EARTH_DARK);
  b.box(26, GY - 7, 0, 33, GY - 1, 1, EARTH_DARK);
  for (float y0 : {cy - 9, cy + 5}) truckWheel(b, 56, 3.4f, y0, y0 + 4, f);
  b.box(50, cy - 6, 4, 62, cy + 6, 8, BASE_DARK);
  b.box(52, cy - 4, 8, 60, cy + 4, 11, BASE);                         // breech and recoil gear
  b.box(60, cy - 7, 5, 63, cy + 7, 14, BASE_DARK);                    // the shield
  bar(b, 56, cy, 11, GX - 3, cy, 19, 1.05f, BASE_DARK);               // the long 105 mm barrel, raised
  b.box(36, cy - 3, 0, 42, cy + 3, 3, WOOD);                          // ammunition
  gunner(b, 46, cy, false, true);
  gunner(b, 52, cy - 9, true, false);
  gunner(b, 52, cy + 9, false, false);
  gunner(b, 40, cy + 7, false, false);
  teamBand(b, 7, 8, 50, 62);
  finish(um, look, 5312, 5, 1.2f);
  return um;
}

// The LVT amphibious tractors: a boat-shaped box on tracks with W-shaped grousers that paddle in the water.
void lvtHull(VoxelModel& b, const FactionLook& look, int X0, int X1, int GY, int f) {
  for (int y0 : {0, GY - 5}) {
    tracks(b, {X0 + 0.0f, X1 + 0.0f, static_cast<float>(y0), static_cast<float>(y0 + 5), 9, 0, 1.5f, false, false}, f);
    for (int x = X0 + 2 + (f & 1); x < X1 - 2; x += 3) b.box(x, y0 < 1 ? 0 : y0 + 4, 1, x + 1, y0 < 1 ? 1 : y0 + 5, 8, TRACK_B);  // grousers
  }
  b.box(X0, 4, 2, X1, GY - 4, 7, BASE_DARK);
  armourBox(b, X0, X1, 1, GY - 1, 7, 14, 0, 0.3f, 0.5f, BASE);       // the pontoon hull, wide and square
  armourBox(b, X1 - 6, X1 + 3, 2, GY - 2, 3, 13, -1.0f, 0, 0.3f, BASE);  // the bow, sloping back from the waterline
  rivets(b, X0 + 1, X1 - 1, 1, 12);
  rivets(b, X0 + 1, X1 - 1, GY - 2, 12);
  stampSide(b, X0 + 14, 12, false, nationalMark(look, true));
  stampSide(b, X0 + 14, 12, true, nationalMark(look, true));
}

// The LVT-4 "Water Buffalo": the cab and engine at the front, an open cargo well for a platoon, a ramp at the
// back, machine guns on rails round the well.
UnitModel marineAmtrac(const FactionLook& look, int f) {
  const int GX = 74, GY = 26, GZ = 20;
  UnitModel um = blank(GX, GY, GZ, false);
  VoxelModel& b = um.body;
  const int X0 = 10, X1 = 62;
  lvtHull(b, look, X0, X1, GY, f);
  b.box(X1 - 14, 3, 14, X1 - 2, GY - 3, 17, BASE);                    // the cab
  b.box(X1 - 3, 5, 15, X1 - 2, GY - 5, 16, GLASS);
  hollow(b, X0 + 2, 3, 9, X1 - 15, GY - 3, 14);                       // the cargo well
  b.box(X0 + 2, 3, 8, X1 - 15, GY - 3, 9, WOOD);
  b.box(X0 - 2, 4, 3, X0, GY - 4, 13, BASE_DARK);                     // the ramp, raised
  for (int i = 0; i < 4; ++i) crewman(b, look, X0 + 6 + i * 8, i % 2 ? 7 : GY - 8, 9);
  fiftyCal(b, X1 - 16, 4, 16);
  fiftyCal(b, X1 - 16, GY - 5, 16);
  cylX(b, X0 + 4, X0 + 9, 3, 15, 0.4f, STEEL_DARK);                   // the .30s on the rails
  cylX(b, X0 + 4, X0 + 9, GY - 4, 15, 0.4f, STEEL_DARK);
  teamBand(b, 13, 14, X0, X1 - 14);
  finish(um, look, 5401, 7, 0.6f);
  return um;
}

// The LVT(A)-4 amtank: the same hull decked over, the M8's open-topped turret with the 75 mm pack howitzer.
UnitModel marineAmtank(const FactionLook& look, int f) {
  const int GX = 72, GY = 26, GZ = 24;
  UnitModel um = blank(GX, GY, GZ, true);
  VoxelModel& b = um.body;
  VoxelModel& t = um.turret;
  const int X0 = 10, X1 = 60;
  lvtHull(b, look, X0, X1, GY, f);
  b.box(X0 + 1, 2, 14, X1 - 2, GY - 2, 15, BASE_DARK);                // the deck
  b.box(X1 - 8, 5, 15, X1 - 4, 10, 16, BASE_LIGHT);                   // drivers' hatches
  b.box(X1 - 8, 16, 15, X1 - 4, 21, 16, BASE_LIGHT);
  const float tc = 30.0f;
  for (int z = 15; z < 21; ++z)                                       // the open-topped round turret
    for (int a = 0; a < 36; ++a) {
      const float ang = a * kTwoPi / 36.0f;
      t.set(static_cast<int>(tc + std::cos(ang) * 7.0f), static_cast<int>(13 + std::sin(ang) * 7.0f), z, BASE);
    }
  t.box(static_cast<int>(tc) + 5, 10, 16, static_cast<int>(tc) + 8, 16, 20, BASE_DARK);  // the mantlet
  cylX(t, tc + 8, tc + 15, 13, 18, 0.75f, BASE_DARK);                 // 75 mm howitzer
  crewman(t, look, tc - 2, 10, 15);
  crewman(t, look, tc - 2, 16, 15);
  fiftyCal(t, tc - 6, 13, 21);
  teamBand(t, 18, 19, 0, static_cast<int>(tc) + 6);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 5403, 7, 0.6f);
  return um;
}

// The Marines' Sherman: planks of wood bolted along the hull sides against magnetic mines and satchel charges,
// the deep-wading trunk on the engine deck for the run in to the beach.
void marineDress(VoxelModel& b, int X0, int X1) {
  for (int y : {0, 25})
    for (int x = X0 + 2; x < X1 - 14; x += 3) b.box(x, y, 10, x + 2, y + 1, 16, WOOD);
  b.box(X0 - 3, 9, 12, X0 + 1, 17, 22, BASE_DARK);                    // the wading trunk over the exhausts
}
UnitModel marineSherman(const FactionLook& look, int f) {
  UnitModel um = americanSherman(look, f);
  marineDress(um.body, 22, 60);
  return um;
}
// The M4A3R3 "Zippo": the flamethrower in place of the 75 - a short, thick tube.
UnitModel marineZippo(const FactionLook& look, int f) {
  const int GX = 82, GY = 26, GZ = 28;
  UnitModel um = blank(GX, GY, GZ, true);
  const int X0 = 22, X1 = 60;
  shermanHull(um.body, look, X0, X1, f);
  marineDress(um.body, X0, X1);
  airStar(um.body, look, X0 + 7, 13);
  const float tc = 40.0f;
  VoxelModel& t = um.turret;
  shermanTurret75(t, look, tc, 16);
  for (int x = static_cast<int>(tc) + 10; x < static_cast<int>(tc) + 22; ++x)  // the 75's barrel taken off...
    for (int y = 11; y <= 15; ++y)
      for (int z = 16; z <= 21; ++z)
        if (t.get(x, y, z) == BASE_DARK) t.set(x, y, z, 0);
  cylX(t, tc + 7, tc + 15, 13, 18.5f, 1.2f, BASE_DARK);               // ...and the flame gun's short tube
  t.set(static_cast<int>(tc) + 15, 13, 18, RUST);
  um.pivotX = tc;
  um.pivotY = 13;
  finish(um, look, 5405, 8);
  return um;
}

// The Pacific's soldiers.
const SoldierSpec kField = dressOf(SoldierSpec::Hat::Field);
SoldierSpec treeSniperDress() {
  SoldierSpec d = dressOf(SoldierSpec::Hat::Field);
  d.foliage = true;
  d.smock = true;
  return d;
}
const SoldierSpec kTreeSniper = treeSniperDress();
const SoldierSpec kLook = dressOf(SoldierSpec::Hat::Look);
UnitModel lungeMine(const FactionLook& look, int f) { return dressed(look, f, Kit::LungeMine, kLook); }
UnitModel satchelMan(const FactionLook& look, int f) { return dressed(look, f, Kit::Satchel, kLook); }
UnitModel kneeMortar(const FactionLook& look, int f) { return team(look, f, Kit::KneeMortar, Kit::Rifle); }
UnitModel treeSniper(const FactionLook& look, int f) { return dressed(look, f, Kit::ScopedRifle, kTreeSniper); }
UnitModel flamethrower(const FactionLook& look, int f) { return team(look, f, Kit::Flamethrower, Kit::Rifle); }
UnitModel dugLunge(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle); }
UnitModel bagLunge(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle); }
UnitModel dugSatchel(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Smg, Kit::Smg); }
UnitModel bagSatchel(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Smg, Kit::Smg); }
UnitModel dugKnee(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Rifle, Kit::Rifle); }
UnitModel bagKnee(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Rifle, Kit::Rifle); }
UnitModel dugTreeSniper(const FactionLook& look, int f) {
  return dugIn(look, f, Post::Trench, Kit::ScopedRifle, Kit::ScopedRifle, false, false, false, kTreeSniper);
}
UnitModel bagTreeSniper(const FactionLook& look, int f) {
  return dugIn(look, f, Post::Bags, Kit::ScopedRifle, Kit::ScopedRifle, false, false, false, kTreeSniper);
}
UnitModel dugFlame(const FactionLook& look, int f) { return dugIn(look, f, Post::Trench, Kit::Smg, Kit::Rifle); }
UnitModel bagFlame(const FactionLook& look, int f) { return dugIn(look, f, Post::Bags, Kit::Smg, Kit::Rifle); }

}  // namespace

// ---------------------------------------------------------------------------
// Soldiers. One voxel = 1/56 tile; a man stands 18 voxels tall.
// ---------------------------------------------------------------------------
void soldier(VoxelModel& m, const FactionLook& look, float ox, float oy, const SoldierSpec& s) {
  const int X = static_cast<int>(std::floor(ox)) - 1;  // body spans X..X+3 front to back
  const int Y = static_cast<int>(std::floor(oy)) - 2;  // and Y..Y+4 side to side
  if (s.civilian) {
    // Townsfolk and farm people (9.24): a jacket or a dress, a cap or a headscarf, empty hands.
    const uint8_t coat = s.dress ? BLANKET : CANVAS_DARK, legs = s.dress ? BLANKET : WOOD_DARK;
    if (s.pose == Pose::Dead || s.pose == Pose::Prone) {
      m.box(X - 6, Y + 1, 0, X - 1, Y + 3, 1, legs);
      m.box(X - 1, Y, 0, X + 4, Y + 4, 2, coat);
      m.box(X + 4, Y + 1, 0, X + 6, Y + 3, 2, SKIN);
      return;
    }
    static const int kStride[4] = {0, 1, 0, -1};
    const int st = kStride[s.frame & 3];
    const int bob = st == 0 ? 1 : 0;
    for (int side = 0; side < 2; ++side) {
      const int ly = Y + side * 2, sw = side == 0 ? st : -st;
      m.box(X + 1 + sw, ly, 0, X + 3 + sw, ly + 2, 2, BOOT);
      m.box(X + 1 + sw, ly, 2, X + 3 + sw, ly + 2, 8 + bob, legs);
    }
    const int zt = 8 + bob;
    if (s.dress) m.box(X, Y, 3, X + 3, Y + 4, zt, coat);  // the skirt
    m.box(X, Y, zt, X + 3, Y + 4, zt + 6, coat);
    m.box(X + 1, Y - 1, zt + 1, X + 2, Y, zt + 6, coat);  // arms hanging
    m.box(X + 1, Y + 4, zt + 1, X + 2, Y + 5, zt + 6, coat);
    m.set(X + 1, Y - 1, zt, SKIN);
    m.set(X + 1, Y + 4, zt, SKIN);
    const int zh = zt + 6;
    m.box(X + 1, Y + 1, zh, X + 3, Y + 3, zh + 3, SKIN);
    if (s.dress) {
      m.box(X, Y + 1, zh + 1, X + 3, Y + 3, zh + 4, CANVAS);  // headscarf
      m.box(X, Y + 1, zh, X + 1, Y + 3, zh + 1, CANVAS);
    } else {
      m.box(X + 1, Y + 1, zh + 2, X + 3, Y + 3, zh + 3, LEATHER);  // flat cap and its peak
      m.box(X + 3, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, LEATHER);
    }
    return;
  }
  const uint8_t tunic = s.robe ? ROBE : s.levy ? BLANKET : UNIFORM, trousers = s.levy ? CANVAS_DARK : UNIFORM_DARK;
  const uint8_t skin = s.tan ? SKIN_TAN : SKIN;

  if (s.pose == Pose::Dead || s.pose == Pose::Prone) {
    // Lying along X, head toward +X.
    const int z = 0;
    m.box(X - 6, Y + 1, z, X - 1, Y + 3, z + 1, trousers);     // legs
    m.box(X - 7, Y + 1, z, X - 6, Y + 3, z + 2, BOOT);
    m.box(X - 1, Y, z, X + 4, Y + 4, z + 2, tunic);             // torso
    m.box(X, Y + 1, z + 2, X + 3, Y + 3, z + 3, TEAM_DARK);     // pack
    m.box(X + 4, Y + 1, z, X + 6, Y + 3, z + 2, skin);          // head
    if (s.pose == Pose::Dead) {
      m.box(X + 7, Y + 3, z, X + 9, Y + 5, z + 1, HELMET);  // helmet rolled away
      m.box(X - 2, Y + 5, z, X + 7, Y + 6, z + 1, STOCK);       // dropped rifle
      m.box(X + 1, Y - 1, z, X + 3, Y, z + 1, skin);            // flung arm
    } else {
      m.box(X + 4, Y + 1, z + 2, X + 6, Y + 3, z + 3, HELMET);
      m.box(X + 6, Y + 2, z + 1, X + 12, Y + 3, z + 2, STEEL_DARK);
    }
    return;
  }

  // Walking: legs swing, the body bobs at mid-stride.
  static const int kStride[4] = {0, 2, 0, -2};
  const int st = kStride[s.frame & 3];
  const int bob = (st == 0) ? 1 : 0;
  // Legs.
  for (int side = 0; side < 2; ++side) {
    const int ly = Y + side * 2;
    const int sw = side == 0 ? st : -st;
    m.box(X + 1 + sw, ly, 0, X + 3 + sw, ly + 2, 2, BOOT);                  // boots
    m.box(X + 1 + sw, ly, 2, X + 3 + sw, ly + 2, 5, trousers);              // shins
    m.box(X + 1 + sw / 2, ly, 5, X + 3 + sw / 2, ly + 2, 8 + bob, trousers);  // thighs
  }
  const int zt = 8 + bob;  // waist
  // Torso and kit.
  m.box(X, Y, zt, X + 3, Y + 4, zt + 6, tunic);
  if (s.smock) speckle(m, tunic, CAMO_A, CAMO_B, 4141u, 30, 22);
  if (s.robe) {
    // The djellaba: a long hooded robe in brown and dark stripes, down to the shins, the hood thrown back.
    m.box(X, Y, 3, X + 3, Y + 4, zt, ROBE);
    for (int z = 3; z < zt + 6; z += 3) m.box(X, Y, z, X + 3, Y + 4, z + 1, ROBE_DARK);
    m.box(X - 1, Y + 1, zt + 4, X, Y + 3, zt + 6, ROBE_DARK);  // the hood on the back
  }
  m.box(X, Y, zt, X + 3, Y + 4, zt + 1, LEATHER);                // belt
  m.box(X + 2, Y, zt + 1, X + 3, Y + 1, zt + 2, LEATHER);        // ammunition pouches
  m.box(X + 2, Y + 3, zt + 1, X + 3, Y + 4, zt + 2, LEATHER);
  if (s.kukri) {
    m.box(X - 1, Y + 3, zt - 1, X, Y + 4, zt + 1, LEATHER);  // the kukri's scabbard, curved back along the hip
    m.set(X - 2, Y + 3, zt - 1, LEATHER);
    m.set(X, Y + 3, zt + 1, WOOD_DARK);                       // its handle
  }
  m.set(X + 2, Y + 1, zt + 3, WEBBING);                          // braces
  m.set(X + 2, Y + 2, zt + 4, WEBBING);
  if (s.levy) {
    // No pack: a long coat, and an armband and a sash in team colour so the side reads from above.
    m.box(X, Y, zt - 2, X + 3, Y + 4, zt, tunic);                // coat skirts
    m.box(X, Y, zt + 5, X + 2, Y + 4, zt + 6, TEAM);
    m.box(X + 1, Y, zt + 3, X + 2, Y + 1, zt + 5, TEAM_DARK);
  } else {
    // Pack and rolled blanket in team colour: the side reads from above.
    m.box(X - 1, Y + 1, zt + 2, X, Y + 3, zt + 5, TEAM_DARK);
    m.box(X - 1, Y, zt + 5, X + 1, Y + 4, zt + 6, TEAM);
    m.set(X - 1, Y + 3, zt + 1, STOCK);                          // entrenching tool
  }
  // Head and helmet.
  const int zh = zt + 6;
  m.box(X + 1, Y + 1, zh, X + 3, Y + 3, zh + 3, skin);
  m.set(X + 1, Y + 1, zh + 1, skin);
  if (s.hat == SoldierSpec::Hat::Slouch || s.hat == SoldierSpec::Hat::Gurkha) {
    // The slouch hat (Australians) and the Gurkha's hat: a wide felt brim and a tall crown. The Australians pin
    // the left side up; the Gurkha wears it flat, tilted, the crown pinched.
    const bool pinned = s.hat == SoldierSpec::Hat::Slouch;
    m.box(X - 1, pinned ? Y + 1 : Y - 1, zh + 2, X + 5, Y + 5, zh + 3, CAP);
    m.box(X, Y, zh + 3, X + 4, Y + 4, zh + 4, CAP);
    m.box(X + 1, Y + 1, zh + 4, X + 3, Y + 3, zh + 5, CAP);
    m.box(X, Y, zh + 3, X + 1, Y + 4, zh + 4, TEAM_DARK);  // the puggaree band, in team colour
    if (pinned) m.box(X + 1, Y, zh + 3, X + 3, Y + 1, zh + 5, CAP);  // the brim turned up against the crown
    else m.set(X + 2, Y + 2, zh + 5, HELMET_DARK);                // the pinch in the crown
  } else if (s.hat == SoldierSpec::Hat::Kepi) {
    // The kepi: a white cover over a tall flat-topped crown, a short peak, the neck cloth behind.
    m.box(X + 1, Y + 1, zh + 2, X + 3, Y + 3, zh + 5, KEPI_WHITE);
    m.box(X + 3, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, BOOT);       // black peak
    m.box(X, Y + 1, zh, X + 1, Y + 3, zh + 3, KEPI_WHITE);         // couvre-nuque
    m.box(X + 1, Y + 1, zh + 2, X + 2, Y + 3, zh + 3, TEAM_DARK);  // band in team colour
  } else if (s.hat == SoldierSpec::Hat::Turban) {
    // A wound turban (the goumier's rezza) in the robe's dark brown.
    m.box(X, Y, zh + 2, X + 4, Y + 4, zh + 3, ROBE_DARK);
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, ROBE_DARK);
    m.box(X, Y + 1, zh + 2, X + 1, Y + 3, zh + 3, TEAM_DARK);  // the loose end, in team colour
  } else if (s.hat == SoldierSpec::Hat::Field) {
    // The Japanese field cap: a soft crown, a short peak, the four-tailed neck cloth hanging behind (9.18).
    m.box(X + 1, Y + 1, zh + 2, X + 3, Y + 3, zh + 4, CAP);
    m.box(X + 3, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, CAP);
    m.box(X, Y, zh, X + 1, Y + 4, zh + 3, CAP);
    m.set(X + 3, Y + 2, zh + 3, MARK_YELLOW);  // the star
  } else if (s.cap || s.levy) {
    m.box(X + 1, Y + 1, zh + 2, X + 3, Y + 3, zh + 3, CAP);
    m.box(X + 3, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, CAP);      // peak
  } else if (look.helmetShape == pioneer::HelmetShape::Brodie) {
    m.box(X - 1, Y, zh + 2, X + 5, Y + 4, zh + 3, HELMET);       // the wide flat brim of the Brodie helmet
    m.box(X, Y - 1, zh + 2, X + 4, Y + 5, zh + 3, HELMET);
    m.box(X - 1, Y, zh + 2, X, Y + 4, zh + 3, HELMET_DARK);      // brim edge in shade
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, HELMET);   // shallow crown
  } else if (look.helmetShape == pioneer::HelmetShape::M1) {
    m.box(X, Y, zh + 2, X + 4, Y + 4, zh + 3, HELMET);           // the M1: a deep round pot with a narrow brim all round
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, HELMET);
    m.set(X, Y, zh + 2, HELMET_DARK);                            // netting and the brim's shade
    m.set(X + 3, Y + 3, zh + 2, HELMET_DARK);
    m.set(X + 2, Y + 1, zh + 4, HELMET_DARK);
  } else if (look.helmetShape == pioneer::HelmetShape::Type90) {
    // The Type 90: low and round, the star in front, a cloth neck flap behind (9.18).
    m.box(X, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, HELMET);
    m.box(X + 1, Y, zh + 2, X + 3, Y + 4, zh + 3, HELMET);
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, HELMET_DARK);
    m.set(X + 3, Y + 2, zh + 2, MARK_YELLOW);
    m.box(X, Y, zh, X + 1, Y + 4, zh + 2, CAP);
  } else if (look.helmetShape == pioneer::HelmetShape::Round) {
    m.box(X, Y + 1, zh + 2, X + 4, Y + 3, zh + 3, HELMET);       // round helmet
    m.box(X + 1, Y, zh + 2, X + 3, Y + 4, zh + 3, HELMET);
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, HELMET);
  } else {
    m.box(X, Y, zh + 2, X + 4, Y + 4, zh + 3, HELMET);           // flared helmet
    m.box(X, Y, zh + 2, X + 1, Y + 4, zh + 3, HELMET_DARK);      // deep neck guard
    m.box(X + 1, Y + 1, zh + 3, X + 3, Y + 3, zh + 4, HELMET);
  }
  // Camouflage covers over the helmets (9.18), and leaves tied on for the tree snipers.
  if (look.helmetCover && s.hat == SoldierSpec::Hat::Look && !s.cap && !s.levy)
    for (int z = zh + 2; z <= zh + 4; ++z)
      for (int y = Y - 1; y <= Y + 5; ++y)
        for (int x = X - 1; x <= X + 5; ++x) {
          const uint8_t c = m.get(x, y, z);
          if (c != HELMET && c != HELMET_DARK) continue;
          const uint32_t h = (static_cast<uint32_t>(x * 7 + y * 13 + z * 5)) % 5;
          m.set(x, y, z, h < 2 ? COVER_A : h < 4 ? COVER_B : HELMET_DARK);
        }
  if (s.foliage) {
    m.set(X + 1, Y, zh + 4, FOLIAGE);
    m.set(X + 2, Y + 3, zh + 4, FOLIAGE);
    m.set(X, Y + 2, zh + 5, FOLIAGE);
    m.set(X + 1, Y - 1, zt + 5, FOLIAGE);
    m.set(X + 1, Y + 4, zt + 5, FOLIAGE);
    m.set(X - 1, Y + 2, zt + 4, FOLIAGE);
  }
  // Arms and the weapon.
  const int za = zt + 3;  // hands
  auto arms = [&](int fwd) {
    m.box(X + 1, Y - 1, za, X + 2, Y, zt + 6, tunic);
    m.box(X + 1, Y + 4, za, X + 2, Y + 5, zt + 6, tunic);
    m.box(X + 2, Y - 1, za, X + 2 + fwd, Y, za + 1, tunic);
    m.box(X + 2, Y + 4, za, X + 2 + fwd, Y + 5, za + 1, tunic);
    m.set(X + 2 + fwd, Y - 1, za, skin);
    m.set(X + 2 + fwd, Y + 4, za, skin);
  };
  if (s.aim && (s.kit == Kit::Rifle || s.kit == Kit::ScopedRifle || s.kit == Kit::Smg || s.kit == Kit::Ammo ||
                s.kit == Kit::Automatic)) {
    // Shouldered and laid on the target: both arms forward to the stock.
    const int zs = zt + 5;
    m.box(X + 1, Y - 1, zs - 1, X + 2, Y, zt + 6, tunic);
    m.box(X + 2, Y - 1, zs - 1, X + 5, Y, zs, tunic);
    m.set(X + 5, Y - 1, zs - 1, skin);
    m.box(X + 2, Y + 3, zs - 1, X + 4, Y + 4, zs, tunic);
    if (s.kit == Kit::Smg) {
      m.box(X + 1, Y + 2, zs, X + 8, Y + 3, zs + 1, STEEL_DARK);
    } else {
      m.box(X, Y + 2, zs, X + 7, Y + 3, zs + 1, STOCK);
      m.box(X + 7, Y + 2, zs, X + 11, Y + 3, zs + 1, STEEL_DARK);
      if (s.kit == Kit::ScopedRifle) m.box(X + 3, Y + 2, zs + 1, X + 6, Y + 3, zs + 2, STEEL_DARK);
    }
    return;
  }
  switch (s.kit) {
    case Kit::Rifle:
    case Kit::ScopedRifle:
      arms(2);
      m.box(X - 1, Y + 3, za + 1, X + 6, Y + 4, za + 2, STOCK);  // rifle held across the body
      m.box(X + 6, Y + 3, za + 1, X + 9, Y + 4, za + 2, STEEL_DARK);
      if (s.kit == Kit::ScopedRifle) m.box(X + 3, Y + 3, za + 2, X + 6, Y + 4, za + 3, STEEL_DARK);
      break;
    case Kit::Smg:
      arms(2);
      m.box(X + 1, Y + 2, za + 1, X + 7, Y + 3, za + 2, STEEL_DARK);
      break;
    case Kit::MachineGun:
      arms(1);
      // MG carried over the right shoulder.
      m.box(X - 2, Y + 4, zt + 6, X + 9, Y + 5, zt + 7, STEEL_DARK);
      m.box(X - 3, Y + 4, zt + 5, X - 1, Y + 5, zt + 7, STOCK);
      m.set(X + 6, Y + 4, zt + 5, STEEL_DARK);  // bipod legs
      break;
    case Kit::RocketTube:
      arms(2);
      // Rocket launcher on the shoulder, with its blast shield.
      cylX(m, X - 6, X + 8, Y + 4.5f, zt + 6.5f, 0.85f, BASE_DARK);
      m.box(X + 3, Y + 3, zt + 5, X + 4, Y + 6, zt + 9, BASE_DARK);
      break;
    case Kit::Bazooka:
      arms(2);
      // The bazooka: a long bare tube on the shoulder, no shield, a flared mouth at the back.
      cylX(m, X - 6, X + 9, Y + 4.5f, zt + 6.5f, 0.75f, BASE_DARK);
      m.box(X - 7, Y + 4, zt + 6, X - 6, Y + 6, zt + 8, BASE_DARK);
      m.box(X + 2, Y + 4, zt + 4, X + 3, Y + 5, zt + 6, STOCK);  // grip
      break;
    case Kit::Automatic:
      arms(2);
      // An automatic rifle carried at the hip: a heavy barrel and a box magazine underneath.
      m.box(X - 1, Y + 3, za + 1, X + 5, Y + 4, za + 2, STOCK);
      m.box(X + 5, Y + 3, za + 1, X + 10, Y + 4, za + 2, STEEL_DARK);
      m.set(X + 4, Y + 3, za, STEEL_DARK);  // magazine
      m.set(X + 9, Y + 3, za, STEEL_DARK);  // bipod folded
      break;
    case Kit::AtRifle:
      arms(1);
      // A very long anti-tank rifle over the shoulder.
      m.box(X - 3, Y + 4, zt + 6, X + 13, Y + 5, zt + 7, STEEL_DARK);
      m.box(X - 3, Y + 4, zt + 5, X + 1, Y + 5, zt + 6, STOCK);
      m.set(X + 12, Y + 4, zt + 7, STEEL);
      break;
    case Kit::Tools:
      arms(1);
      m.box(X + 1, Y + 5, za - 3, X + 4, Y + 7, za, WOOD);       // tool chest in the right hand
      m.box(X + 2, Y + 5, za, X + 3, Y + 7, za + 1, STEEL_DARK);
      m.box(X - 2, Y + 1, zt + 1, X - 1, Y + 2, zt + 8, STOCK);  // pick handle on the pack
      m.box(X - 2, Y, zt + 7, X - 1, Y + 4, zt + 8, STEEL);
      break;
    case Kit::LungeMine:
      arms(3);
      // The lunge mine: a cone of explosive on the end of a long pole, held out in front (9.18).
      m.box(X - 2, Y + 2, za + 1, X + 10, Y + 3, za + 2, WOOD);
      m.box(X + 10, Y + 1, za, X + 12, Y + 4, za + 3, BASE_DARK);
      m.set(X + 12, Y + 2, za + 1, STEEL_DARK);
      break;
    case Kit::Satchel:
      arms(1);
      // A satchel charge in the hand and another slung, a carbine on the back (9.18).
      m.box(X + 2, Y + 5, za - 3, X + 5, Y + 6, za, CANVAS);
      m.box(X + 2, Y + 5, za, X + 4, Y + 6, za + 1, LEATHER);
      m.box(X + 3, Y - 1, zt + 1, X + 4, Y + 1, zt + 3, CANVAS);
      m.box(X - 1, Y + 1, zt + 2, X, Y + 2, zt + 7, STOCK);
      break;
    case Kit::KneeMortar:
      arms(2);
      // The Type 89 discharger: a short tube on a curved base plate, carried across the body (9.18).
      cylX(m, X + 1, X + 7, Y + 3.5f, za + 1.5f, 0.75f, STEEL_DARK);
      m.box(X, Y + 3, za, X + 2, Y + 5, za + 1, STEEL);
      break;
    case Kit::Flamethrower:
      arms(2);
      // Two fuel tanks and a gas bottle on the back, the gun held at the hip (9.18).
      cylinder(m, X - 1.5f, Y + 1.0f, 0.9f, zt + 1, zt + 7, BASE_DARK);
      cylinder(m, X - 1.5f, Y + 3.0f, 0.9f, zt + 1, zt + 7, BASE_DARK);
      m.set(X - 1, Y + 2, zt + 7, STEEL);
      m.box(X, Y + 3, za + 1, X + 9, Y + 4, za + 2, STEEL_DARK);
      m.set(X + 9, Y + 3, za + 2, RUST);  // the igniter
      break;
    case Kit::Ammo:
      arms(1);
      m.box(X + 1, Y + 5, za - 3, X + 3, Y + 6, za, BASE_DARK);  // ammunition boxes
      m.box(X + 1, Y - 2, za - 3, X + 3, Y - 1, za, BASE_DARK);
      m.box(X - 1, Y + 3, za + 1, X + 5, Y + 4, za + 2, STOCK);  // slung carbine
      break;
  }
}

void addUnitModels(BakeQueue& q, SpriteCatalog& cat) {
  addUnit(q, cat, "rifleman", &rifleman, 4, &corpseOne, kInfantryVoxel);
  addUnit(q, cat, "mg_team", &mgTeam, 4, &corpseTwo, kInfantryVoxel);
  addUnit(q, cat, "at_team", &atTeam, 4, &corpseTwo, kInfantryVoxel);
  addUnit(q, cat, "engineer", &engineer, 4, &corpseOne, kInfantryVoxel);
  addUnit(q, cat, "sniper", &sniper, 4, &corpseOne, kInfantryVoxel);
  addUnit(q, cat, "civilian", &civilian, 4, nullptr, kInfantryVoxel);
  addUnit(q, cat, "civilian_woman", &civilianWoman, 4, nullptr, kInfantryVoxel);
  // The same men dug in: "<model>_dug" in a trench, "<model>_bags" behind sandbags.
  addUnit(q, cat, "levy", &levy, 4, &corpseOne, kInfantryVoxel);
  addUnit(q, cat, "levy_dug", &dugLevy, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "levy_bags", &bagLevy, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "rifleman_dug", &dugRifleman, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "mg_team_dug", &dugMg, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "at_team_dug", &dugAt, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "engineer_dug", &dugEngineer, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "sniper_dug", &dugSniper, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "rifleman_bags", &bagRifleman, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "mg_team_bags", &bagMg, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "at_team_bags", &bagAt, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "engineer_bags", &bagEngineer, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "sniper_bags", &bagSniper, 2, nullptr, kInfantryVoxel);
  addUnit(q, cat, "bar_team", &barTeam, 4, &corpseTwo, kInfantryVoxel, false);  // an automatic rifle and his loader
  addUnit(q, cat, "bar_team_dug", &dugBar, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "bar_team_bags", &bagBar, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "scoutcar", &scoutCar, 3);
  addUnit(q, cat, "halftrack", &halftrack, 4);
  addUnit(q, cat, "light_tank", &lightTank, 4);
  addUnit(q, cat, "tank", &mediumTank, 4);
  // Models only some armies field: baked for the looks whose units use them.
  addUnit(q, cat, "firefly", &britishFirefly, 4, nullptr, kVehicleVoxel, false);  // the Sherman with the 17-pounder
  addUnit(q, cat, "sherman_76", &americanSherman76, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "calliope", &americanCalliope, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "m36", &americanJackson, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "long_tom", &americanLongTom, 3, nullptr, kVehicleVoxel, false);
  // Towed guns set up to fire (9.22): "<model>_deployed", baked for the armies whose rules tow that gun.
  addUnit(q, cat, "long_tom_deployed", &americanLongTomDeployed, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "artillery_deployed", &artilleryDeployed, 1, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "heavy_tank", &heavyTank, 4);
  addUnit(q, cat, "tank_destroyer", &tankDestroyer, 4);
  addUnit(q, cat, "artillery", &artillery, 4);
  addUnit(q, cat, "truck", &supplyTruck, 3);
  addUnit(q, cat, "mcv", &constructionTruck, 3);
  // The Commonwealth and the French (9.17): baked only for the armies whose rules use them.
  addUnit(q, cat, "digger", &digger, 4, &corpseOne, kInfantryVoxel, false);  // Australians: slouch hat, Owen gun
  addUnit(q, cat, "digger_dug", &dugDigger, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "digger_bags", &bagDigger, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "gurkha", &gurkha, 4, &corpseGurkha, kInfantryVoxel, false);
  addUnit(q, cat, "gurkha_dug", &dugGurkha, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "gurkha_bags", &bagGurkha, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "kepi", &kepiRifleman, 4, &corpseOne, kInfantryVoxel, false);
  addUnit(q, cat, "kepi_dug", &dugKepi, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "kepi_bags", &bagKepi, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "goumier", &goumier, 4, &corpseGoumier, kInfantryVoxel, false);
  addUnit(q, cat, "goumier_dug", &dugGoumier, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "goumier_bags", &bagGoumier, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "ram", &canadianRam, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "kangaroo", &canadianKangaroo, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "wasp", &canadianWasp, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "marmon", &marmonHerrington, 3, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "somua", &somuaS35, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "b1bis", &charB1bis, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "m10", &frenchM10, 4, nullptr, kVehicleVoxel, false);
  // The Pacific (9.18).
  addUnit(q, cat, "lunge_mine", &lungeMine, 4, &corpseOne, kInfantryVoxel, false);
  addUnit(q, cat, "lunge_mine_dug", &dugLunge, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "lunge_mine_bags", &bagLunge, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "satchel", &satchelMan, 4, &corpseOne, kInfantryVoxel, false);
  addUnit(q, cat, "satchel_dug", &dugSatchel, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "satchel_bags", &bagSatchel, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "knee_mortar", &kneeMortar, 4, &corpseTwo, kInfantryVoxel, false);
  addUnit(q, cat, "knee_mortar_dug", &dugKnee, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "knee_mortar_bags", &bagKnee, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "tree_sniper", &treeSniper, 4, &corpseOne, kInfantryVoxel, false);
  addUnit(q, cat, "tree_sniper_dug", &dugTreeSniper, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "tree_sniper_bags", &bagTreeSniper, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "flamethrower", &flamethrower, 4, &corpseTwo, kInfantryVoxel, false);
  addUnit(q, cat, "flamethrower_dug", &dugFlame, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "flamethrower_bags", &bagFlame, 2, nullptr, kInfantryVoxel, false);
  addUnit(q, cat, "amtrac", &marineAmtrac, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "amtank", &marineAmtank, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "sherman_usmc", &marineSherman, 4, nullptr, kVehicleVoxel, false);
  addUnit(q, cat, "zippo", &marineZippo, 4, nullptr, kVehicleVoxel, false);
}

}  // namespace pioneer::art
