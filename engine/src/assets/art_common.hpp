#pragma once
// Pioneer Engine - shared pieces of the procedural art: the voxel palette, the
// faction looks, noise, a small modelling toolkit for vehicles, soldiers and
// props, and a parallel bake queue.
//
// Internal to the assets module (not installed with the public headers).

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "pioneer/assets/atlas.hpp"
#include "pioneer/assets/faction_look.hpp"
#include "pioneer/assets/placeholder_art.hpp"
#include "pioneer/assets/voxel.hpp"

namespace pioneer::art {

// ---------------------------------------------------------------------------
// Voxel palette. Faction colours (BASE*, CAMO*, UNIFORM*, HELMET) change per
// faction; TEAM* entries are recoloured per player by the sprite shader.
// ---------------------------------------------------------------------------
enum : uint8_t {
  TEAM = 1, TEAM_DARK = 2, TEAM_LIGHT = 3,
  BASE = 4, BASE_DARK = 5, BASE_LIGHT = 6, UNIFORM = 7, UNIFORM_DARK = 8, UNIFORM_LIGHT = 9,
  STEEL_DARK = 10, STEEL = 11, TRACK_A = 12, TRACK_B = 13, RUBBER = 14, SKIN = 15,
  HELMET = 16, GLASS = 17, LAMP = 18, BOOT = 19,
  TRUNK = 20, LEAF_DARK = 21, LEAF = 22, LEAF_LIGHT = 23, PINE = 24, PINE_DARK = 25,
  ROCK = 26, ROCK_DARK = 27, ROCK_LIGHT = 28, BUSH = 29,
  // Structures.
  CONCRETE = 30, CONCRETE_DARK = 31, CONCRETE_LIGHT = 32, BRICK = 33, BRICK_DARK = 34,
  ROOF = 35, ROOF_DARK = 36, ROOF_LIGHT = 37, WOOD = 38, WOOD_DARK = 39, WINDOW = 40, WINDOW_LIT = 41,
  SANDBAG = 42, SANDBAG_DARK = 43, EARTH = 44, EARTH_DARK = 45, RUST = 46, TANK_PAINT = 47, TANK_PAINT_DARK = 48,
  CANVAS = 49, CANVAS_DARK = 50, SOOT = 51,
  // Vehicles in detail: camouflage, mud, dust, worn edges, markings.
  CAMO_A = 52, CAMO_A_DARK = 53, CAMO_B = 54, CAMO_B_DARK = 55, MUD = 56, MUD_DARK = 57, DUST = 58,
  CHIP = 59, MARK_WHITE = 60, MARK_BLACK = 61, MARK_RED = 62, EXHAUST = 63,
  // Soldiers in detail.
  HELMET_DARK = 64, LEATHER = 65, WEBBING = 66, STOCK = 67, BLANKET = 68, CAP = 69,
  // Biome props.
  SNOW = 70, SNOW_SHADE = 71, PALM = 72, PALM_DARK = 73, PALM_TRUNK = 74, DRY_GRASS = 75, DRY_DARK = 76,
  DEAD_WOOD = 77, JUNGLE = 78, JUNGLE_DARK = 79, JUNGLE_LIGHT = 80, SAND_ROCK = 81, SAND_ROCK_DARK = 82,
  PLASTER = 83, PLASTER_DARK = 84, TILE_ROOF = 85, TILE_ROOF_DARK = 86, CACTUS = 87, BIRCH = 88,
  // The new armies (9.17): the French blue of markings, a darker skin, white kepi covers, striped robes.
  MARK_BLUE = 89, SKIN_TAN = 90, KEPI_WHITE = 91, ROBE = 92, ROBE_DARK = 93,
  // The Pacific (9.18): helmet covers in two colours, the Japanese star in yellow, flame fuel tanks, LVT grey.
  COVER_A = 94, COVER_B = 95, MARK_YELLOW = 96, FOLIAGE = 97,
  // Field camps (9.20): each army's tent canvas.
  TENT = 98, TENT_DARK = 99,
  // The town set (9.28, town_models.cpp): plasters, bricks, stone, roofs, shutters and awnings, signs, flowers,
  // gardens, farm machines, graves, trees of the south and the orchards.
  PL_CREAM = 100, PL_CREAM_D, PL_OCHRE, PL_OCHRE_D, PL_PINK, PL_PINK_D, PL_BLUE, PL_BLUE_D, PL_GREY, PL_GREY_D,
  PL_GREEN, PL_GREEN_D, WHITEWASH, WHITEWASH_D, BRICK_YELLOW, BRICK_YELLOW_D, BRICK_RED, BRICK_RED_D,
  STONE, STONE_D, STONE_L, SLATE, SLATE_D, TILE_BROWN, TILE_BROWN_D, COPPER, COPPER_D, THATCH, THATCH_D,
  TIN, TIN_D, TIMBER_RED, TIMBER_RED_D, LOG, LOG_D,
  SHUTTER_GREEN, SHUTTER_BLUE, SHUTTER_RED, SHUTTER_BROWN,
  AWNING_RED, AWNING_GREEN, AWNING_BLUE, AWNING_YELLOW, AWNING_WHITE,
  SIGN_BOARD, SIGN_GOLD, GLASS_SHOP,
  FLOWER_RED, FLOWER_YELLOW, FLOWER_WHITE, FLOWER_PURPLE,
  GRASS_MOWN, GRASS_DARK, SOIL, SOIL_D,
  PAINT_RED, PAINT_GREEN, PAINT_BLUE, PAINT_YELLOW,
  IRON, IRON_L, GRAVE, GRAVE_D, WHEAT, WHEAT_D, APPLE, WATER_BLUE, BAMBOO, BAMBOO_D, NIPA, TERRACOTTA,
  BRONZE, BRONZE_D, CHALK, POPLAR, OLIVE, CYPRESS,
  kTownColourEnd,
  // 9.29 (expansion_colours.cpp): buildings knocked about (the dark inside, charred timber, ash), cars and buses of
  // the period, railways and trains, horses, military stores, bridges of steel and boats.
  INTERIOR = kTownColourEnd, INTERIOR_D, CHARRED, CHARRED_L, ASH, ASH_D,
  CAR_BLACK, CAR_MAROON, CAR_GREEN, CAR_BLUE, CAR_CREAM, CAR_GREY, CAR_RED, CHROME,
  BALLAST, BALLAST_D, SLEEPER, SLEEPER_D, RAIL_STEEL, LOCO_BLACK, LOCO_RED, LOCO_GREEN, WAGON_BROWN, WAGON_GREY,
  HORSE, HORSE_D, HORSE_GREY, MANE,
  MIL_GREEN, MIL_GREEN_D, MIL_GREY, MIL_GREY_D, MIL_SAND, MIL_SAND_D, RED_CROSS_WHITE,
  GIRDER, GIRDER_D, PONTOON, PONTOON_D, CANVAS_KHAKI,
  kPaletteEnd
};
static_assert(kPaletteEnd <= 255, "palette entries run out at 255");
// Sets the 9.29 colours (INTERIOR..) on a palette.
void addExpansionColours(VoxelPalette& p);

// How each army looks (colours, kit, families of designs) comes from the
// "look" of factions.json (pioneer/assets/faction_look.hpp). The looks of the
// art being built: every unit model is baked once for each.
using pioneer::ArtStyle;
using pioneer::FactionLook;
const std::vector<FactionLook>& looks();
void setLooks(std::vector<FactionLook> looks);  // empty: one plain look, "any"
// The look to borrow for neutral props and civilian buildings (the first).
const FactionLook& firstLook();
// Models only some armies field (a Pershing, a Calliope) are baked only for
// the looks whose units use them: "model@faction" pairs (ArtOptions::used).
// Empty: everything for everyone. The common models ("tank", "rifleman")
// are always baked for every look.
void setUsedArt(std::vector<std::string> used);
bool wantedArt(const std::string& model, const std::string& faction, bool common);
VoxelPalette makePalette(const FactionLook& f);

Rgba scale(Rgba c, float k);
uint8_t u8(float v);
float noise2(float x, float y, uint32_t seed);
float fbm2(float x, float y, uint32_t seed);
float noise3(float x, float y, float z, uint32_t seed);

constexpr float kTwoPi = 6.2831853f;
// Scale of one voxel, in tiles. One consistent scale (9.19): **a tile is five
// metres**. Vehicles and infantry are modelled at different resolutions; the
// vehicles' voxels are chunky across and up (a Sherman comes out a third too
// wide and tall for its length), so since 9.19 vehicles are baked 8 % smaller
// and men 8 % bigger than the exact scale: a medium tank is a little over a
// tile long (5.2 m), a man stands 1.9 m, about three fifths of the tank's
// height (real: two thirds), and every vehicle, man and building lands within
// a quarter of its true size (measured from the baked models: docs/ENGINE.md,
// "one scale"). Trees are baked 40 % taller than before (placeholder_art.cpp).
constexpr float kMetresPerTile = 5.0f;
constexpr float kVehicleVoxel = 0.92f / 36.0f;
constexpr float kInfantryVoxel = 1.08f / 56.0f;
constexpr float kStructureVoxel = 1.0f / 12.0f;
constexpr float kFineStructureVoxel = 1.0f / 24.0f;
// Aircraft and boats (9.19): they were drawn at about half their size; now near
// four fifths (a fighter's span 9 m, a heavy bomber's 22 m, an LCVP 9 m). The
// formations of 9.19 space the planes by these sizes (Strike::formation).
constexpr float kAircraftVoxel = kVehicleVoxel * 1.35f;   // fighters, attack planes, reconnaissance
constexpr float kHeavyAircraftVoxel = kVehicleVoxel * 1.5f;  // bombers and transports
constexpr float kBoatVoxel = kVehicleVoxel * 1.5f;         // landing craft

BakeOptions unitBake(float voxelTiles);

// --- Modelling toolkit ---------------------------------------------------------
// Random recolour of one material into two others (percentages).
void speckle(VoxelModel& m, uint8_t from, uint8_t a, uint8_t b, uint32_t seed, int pa, int pb);
void weather(VoxelModel& m, uint8_t from, uint8_t dark, uint8_t light, uint32_t seed, int pd = 18, int pl = 8);
// A vertical cylinder (axis along Z).
void cylinder(VoxelModel& m, float cx, float cy, float r, int z0, int z1, uint8_t c);
// Cylinders along X (gun barrels) and Y (wheels).
void cylX(VoxelModel& m, float x0, float x1, float cy, float cz, float r, uint8_t c);
void cylY(VoxelModel& m, float cx, float cz, float r, float y0, float y1, uint8_t c);
// The upper half of an ellipsoid sitting on z0 (cast turrets, domes).
void dome(VoxelModel& m, float cx, float cy, float z0, float rx, float ry, float h, uint8_t c);
// A slab whose outline changes with height: at each z in [z0,z1), fills the
// rectangle shape(z) returns (x0, x1, y0, y1 as floats). Sloped armour,
// tapering casemates, roofs.
struct Rect {
  float x0, x1, y0, y1;
};
template <class F>
void slab(VoxelModel& m, int z0, int z1, F shape, uint8_t c) {
  for (int z = z0; z < z1; ++z) {
    const Rect r = shape(z);
    for (int y = static_cast<int>(r.y0 + 0.5f); y < static_cast<int>(r.y1 + 0.5f); ++y)
      for (int x = static_cast<int>(r.x0 + 0.5f); x < static_cast<int>(r.x1 + 0.5f); ++x) m.set(x, y, z, c);
  }
}
// A box with sloped faces: each face leans in by the given voxels per voxel of
// height (front = +X, rear = -X, sides = +-Y).
void armourBox(VoxelModel& m, float x0, float x1, float y0, float y1, int z0, int z1, float front, float rear,
               float side, uint8_t c);
// A run of track with road wheels between x0 and x1 on the side [y0, y1),
// height h. `frame` moves the links and turns the wheels.
struct TrackSpec {
  float x0, x1, y0, y1;
  int height;            // top of the track run
  int wheels;            // road wheels per side
  float wheelR;          // road wheel radius
  bool returnRollers;    // small rollers under the top run (German style)
  bool raisedSprocket;   // drive sprocket higher than the wheels
};
void tracks(VoxelModel& m, const TrackSpec& t, int frame);
// A road wheel with tyre, painted disc and hub, at x along the side [y0, y1).
void roadWheel(VoxelModel& m, float cx, float cz, float r, float y0, float y1, int frame, uint8_t paint = BASE_DARK);
// Recolours BASE / BASE_DARK / BASE_LIGHT with soft camouflage patches.
void camouflage(VoxelModel& m, const FactionLook& look, uint32_t seed, float scale = 0.11f);
// Mud thrown up on the running gear and lower hull, dust on top faces, worn
// edges and faded paint: everything that makes a machine look used.
void grime(VoxelModel& m, uint32_t seed, int mudHeight, float amount = 1.0f);
// Stamps a small picture onto the outermost voxels of a side (+Y side when
// right, else -Y): rows top to bottom, 'W' white, 'B' black, 'R' red, 'U'
// blue (9.17), 'T' team colour, '.' leaves the paint.
void stampSide(VoxelModel& m, float cx, int ztop, bool right, const std::vector<const char*>& rows, int yLimit = -1);
// Stamps onto the topmost voxels seen from above (roof markings, air ID).
void stampTop(VoxelModel& m, float cx, float cy, const std::vector<const char*>& rows);
// Recolours the outer shell of everything at heights [z0, z1) in team colour.
void teamBand(VoxelModel& m, int z0, int z1, int xMin = 0, int xMax = 1 << 20);
// The faction's national marking (plain cross, red star, recognition flash,
// white star), for stampSide.
const std::vector<const char*>& nationalMark(const FactionLook& look, bool small = false);

// Copies voxels with z >= zMin into `top` and the rest into `bottom`.
void splitAt(const VoxelModel& m, int zMin, VoxelModel& bottom, VoxelModel& top);

// --- Soldiers ------------------------------------------------------------------------
// The Pacific (9.18): a lunge mine on its pole, a satchel charge, a knee mortar, a flamethrower on the back.
enum class Kit : uint8_t { Rifle, Smg, MachineGun, RocketTube, AtRifle, ScopedRifle, Tools, Ammo, Bazooka, Automatic,
                           LungeMine, Satchel, KneeMortar, Flamethrower };
enum class Pose : uint8_t { Walk, Kneel, Prone, Dead };
struct SoldierSpec {
  Kit kit = Kit::Rifle;
  Pose pose = Pose::Walk;
  int frame = 0;        // walk cycle 0..3
  bool cap = false;     // field cap instead of a helmet (snipers)
  bool smock = false;   // camouflage smock
  bool aim = false;     // weapon up at the shoulder, pointing ahead (dug-in men firing)
  bool levy = false;    // levy infantry: a greatcoat, a cap and an armband instead of uniform, helmet and pack
  // The new armies' men (9.17). Headgear other than the look's helmet; a hooded, striped robe over the uniform
  // (goumiers); a kukri on the belt (Gurkhas); a darker skin.
  // Field (9.18): the Japanese field cap with its neck flaps.
  enum class Hat : uint8_t { Look, Slouch, Gurkha, Kepi, Turban, Field } hat = Hat::Look;
  bool foliage = false;  // 9.18: leaves and twigs tied on (tree snipers)
  bool robe = false;
  bool kukri = false;
  bool tan = false;
  // 9.24: plain clothes, no kit, nothing in team colour (civilians); with `dress` a skirt and a headscarf.
  bool civilian = false;
  bool dress = false;
};
// Draws one soldier facing +X with his feet centred at (ox, oy).
void soldier(VoxelModel& m, const FactionLook& look, float ox, float oy, const SoldierSpec& s);

// --- Units -------------------------------------------------------------------------
// A unit model in one animation frame: the hull and, if it has one, a turret
// that the game turns on its own around (pivotX, pivotY).
struct UnitModel {
  VoxelModel body;
  VoxelModel turret;  // empty when it has none
  float pivotX = 0, pivotY = 0;
  bool hasTurret() const { return turret.sizeX() > 0; }
};
using UnitBuilder = UnitModel (*)(const FactionLook&, int frame);
using CorpseBuilder = VoxelModel (*)(const FactionLook&, int variant);

// Bakes sprites on all cores, then adds them to the atlas in submission order.
class BakeQueue {
 public:
  explicit BakeQueue(AtlasBuilder& ab) : ab_(ab), base_(static_cast<int>(ab.count())) {}
  // Returns the atlas frame the sprite will get.
  int push(VoxelModel model, const VoxelPalette& pal, BakeOptions o, const VoxelModel* shadow = nullptr);
  int pushShadowed(VoxelModel model, VoxelModel shadow, const VoxelPalette& pal, BakeOptions o);
  void run();  // bakes everything and adds it to the atlas

 private:
  struct Job {
    VoxelModel model;
    VoxelModel shadow;
    bool ownShadow = false;
    const VoxelPalette* pal;
    BakeOptions o;
    VoxelSourcePtr source;  // for the 3D view
  };
  AtlasBuilder& ab_;
  VoxelSourceCache sources_;
  int base_;
  std::deque<Job> jobs_;
  std::deque<VoxelPalette> palettes_;
};

// Development aid (9.22): when PIONEER_DUMP_VOXELS names a folder, every unit and
// building model built is written there as <name>@<look>.vxl (sizes, cells, the
// turret and its pivot, the palette) for model sheets (tools/art/model_sheet.py).
void dumpModel(const std::string& name, const FactionLook& look, const VoxelModel& body, const VoxelModel* turret,
               float pivotX, float pivotY, const VoxelPalette& pal);

// Queues a unit in 16 facings for each faction look. `common`: every look
// gets it; otherwise only the looks whose armies use it (wantedArt).
void addUnit(BakeQueue& q, SpriteCatalog& cat, const std::string& name, UnitBuilder make, int animFrames,
             CorpseBuilder corpse = nullptr, float voxelTiles = kVehicleVoxel, bool common = true);

// Biome props and civilian buildings (world_models.cpp).
VoxelModel makeSnowPine(int v);
VoxelModel makeDeadTree(int v);
VoxelModel makePalm(int v);
VoxelModel makeScrub(int v);
VoxelModel makeJungleTree(int v);
VoxelModel makeUndergrowth(int v);  // ferns, bamboo and creepers (9.18)
VoxelModel makeDebris(int v);
VoxelModel makeSandRock(int v);
VoxelModel makeStump(int v);
VoxelModel makeLogs(int v);
VoxelModel makeHaystack(int v);
VoxelModel makeCrates(int v);
VoxelModel makeFence(int v);
// Field works at 24 voxels a tile (kFineStructureVoxel).
VoxelModel makeSandbagLine(int mask);
VoxelModel makeWireLine(int mask);
VoxelModel makeFenceLine(int mask);
VoxelModel makeHedgehogs(int v);
VoxelModel makePillbox(const FactionLook& look);
VoxelModel makePillboxGun(const FactionLook& look);
VoxelModel makeCottage(const FactionLook&);
VoxelModel makeCottageBombed(const FactionLook&);
VoxelModel makeTownhouse(const FactionLook&);
VoxelModel makeChurch(const FactionLook&);
VoxelModel makeRuin(const FactionLook&);
VoxelModel makeAdobe(const FactionLook&);
VoxelModel makeBarn(const FactionLook&);
VoxelModel makeShed(const FactionLook&);
VoxelModel makeIzba(const FactionLook&);
VoxelModel makeWarehouse(const FactionLook&);
VoxelModel makeWell(const FactionLook&);
VoxelModel makeWaterTower(const FactionLook&);
VoxelModel makeStation(const FactionLook&);
VoxelModel makeFarmhouse(const FactionLook&);
VoxelModel makeSchool(const FactionLook&);
VoxelModel makeHalfTimber(const FactionLook&);
VoxelModel makeStoneCottage(const FactionLook&);
VoxelModel makeShopfront(const FactionLook&);
VoxelModel makeApartment(const FactionLook&);
VoxelModel makeBrickworks(const FactionLook&);
VoxelModel makeTavern(const FactionLook&);
VoxelModel makeTerrace(const FactionLook&);
VoxelModel makeManor(const FactionLook&);
VoxelModel makeTownHall(const FactionLook&);
VoxelModel makeOnionChurch(const FactionLook&);
VoxelModel makeGrainSilo(const FactionLook&);
VoxelModel makeWindmill(const FactionLook&);
VoxelModel makeMarket(const FactionLook&);
VoxelModel makeVilla(const FactionLook&);
VoxelModel makeStiltHut(const FactionLook&);
// Landmarks for the campaigns (landmark_models.cpp).
VoxelModel makeRadioMast(const FactionLook&);
VoxelModel makeHangar(const FactionLook&);
VoxelModel makeTransportPlane(const FactionLook&);
VoxelModel makeSteelworks(const FactionLook&);
VoxelModel makeMinistry(const FactionLook&);
VoxelModel makeFlakTower(const FactionLook&);
VoxelModel makeFort(const FactionLook&);
VoxelModel makeLandingCraft(const FactionLook&);
VoxelModel makeCrane(const FactionLook&);
VoxelModel makeUboatPen(const FactionLook&);
VoxelModel makeCasemate(const FactionLook&);
VoxelModel makePumpingStation(const FactionLook&);
VoxelModel makeLighthouse(const FactionLook&);
VoxelModel makeDerrick(const FactionLook&);
VoxelModel makeOilRefinery(const FactionLook&);
void houseWalls(VoxelModel& m, int x0, int y0, int x1, int y1, int h, uint8_t wall, uint8_t trim, int storeys = 1);
void tiledRoof(VoxelModel& m, int x0, int y0, int x1, int y1, int z);
// A row house by style (0 plaster, 1 brick, 2 half-timbered, 3 mud brick, 4
// tall mud brick) and neighbour mask (12 voxels a tile, the tile at 2..14 of 16).
VoxelModel makeRowHouse(int style, int mask);
VoxelModel makeRowPlaster(const FactionLook&);
VoxelModel makeRowBrick(const FactionLook&);
VoxelModel makeRowTimber(const FactionLook&);
VoxelModel makeRowAdobe(const FactionLook&);
VoxelModel makeRowAdobeTall(const FactionLook&);
// Field camps (camp_models.cpp, 24 voxels a tile): the base of an army far
// from home, baked as "<model>_camp" (9.20).
VoxelModel makeCampYard(const FactionLook&);
VoxelModel makeCampPower(const FactionLook&);
VoxelModel makeCampDepot(const FactionLook&);
VoxelModel makeCampBarracks(const FactionLook&);
VoxelModel makeCampPost(const FactionLook&);
VoxelModel makeCampWarehouse(const FactionLook&);
VoxelModel makeCampOffice(const FactionLook&);
VoxelModel makeCampFactory(const FactionLook&);
VoxelModel makeCampBunker(const FactionLook&);
VoxelModel makeCampBunkerGun(const FactionLook&);
// A bridge piece by neighbour mask (24 voxels a tile), stone or timber.
VoxelModel makeBridgeSpan(int mask, bool wood, int axis = -1);

// The detailed vehicles and soldiers (unit_models.cpp).
void addUnitModels(BakeQueue& q, SpriteCatalog& cat);
// Aircraft, a warship and a landing craft for call-ins (air_models.cpp).
void addCallInModels(BakeQueue& q, SpriteCatalog& cat);

}  // namespace pioneer::art
