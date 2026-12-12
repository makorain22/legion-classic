#pragma once
// Pioneer Engine - the map.
//
// Terrain is stored the way the renderer and the simulation both need it:
//   * Heights at tile corners, (w+1) x (h+1), in height units (64 per tile).
//   * Ground layers as a "splat map": 2 x 2 texels per tile, each texel
//     holding a weight (0..255) for each of the 8 layers. The renderer blends
//     the layer textures with these weights, so there is no visible tile grid.
//   * A water level: water fills everything below it.
//   * Derived per-tile info (slope, water depth) for movement rules.
//   * Props: trees, rocks and other decorative objects.

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <functional>
#include <vector>

#include "pioneer/math/vec.hpp"

#include "pioneer/core/fixed.hpp"
#include "pioneer/sim/unit_types.hpp"

namespace pioneer {

constexpr int32_t HEIGHT_UNITS_PER_TILE = 64;
constexpr int SPLAT_PER_TILE = 2;  // splat texels per tile, per axis
constexpr int MAP_MIN_SIZE = 32;
constexpr int MAP_MAX_SIZE = 1024;
constexpr int MAP_SIZE_STEP = 32;  // map sizes are multiples of the render chunk

enum class Layer : uint8_t { Grass = 0, DryGrass, Dirt, Mud, Sand, Rock, Snow, Road, Count };
constexpr int LAYER_COUNT = static_cast<int>(Layer::Count);
const char* layerName(Layer l);

// Kinds are stored by number in map files: new kinds go at the end.
enum class PropKind : uint8_t {
  Tree = 0, Pine, Bush, Rock,
  SnowPine, DeadTree, Palm, Scrub, JungleTree, Debris, SandRock,
  Stump, Logs, Haystack, Crates, Fence,
  Undergrowth,  // 9.18: ferns, bamboo and creepers under the jungle canopy - it hides men like a wood
  // 9.28: the town set - street furniture, yards, farms, churchyards, parks and orchards.
  StreetLamp, Bench, Fountain, Statue, MarketStall, Signpost, TelegraphPole, PostBox, AdColumn, Kiosk,
  FlowerBed, HandPump, Barrels, Sacks, HandCart, Bicycle, CafeTable, Parasol, LaundryLine, Beehive,
  Kennel, Wheelbarrow, ChickenCoop, Outhouse, Tractor, Plough, Harrow, HayWagon, Thresher, HayBales,
  MilkChurns, Trough, Scarecrow, FieldGate, WoodFence, StoneWall, Hedge, PicketFence, Railing, Gravestone,
  GraveCross, Tomb, Wayside, Goalposts, Swing, Flagpole, AppleTree, Poplar, Willow, Cypress,
  OliveTree, VineRow, RoseBush, PetrolPump, OilDrums, CoalHeap, TimberStack, BrickStack, WellSweep, TownSign,
  Bollard, Haycock, VegPatch, FarmCart,
  FencePost,  // 9.28b: the post at a fence's free end or by a gate (made from barriers, see Barrier)
  // 9.29: vehicles of the period, what a battle leaves, an army's stores, and four more barriers.
  Car, Van, Lorry, Bus, Tram, Motorbike, HorseCart,
  RubblePile, BombCrater, BurntTree, Woodpile, WellHouse, Gateway, Shrine,
  FuelDrums, AmmoCrates, Tent, FieldKitchen, RadioPost, AidStation, SupplyDump, Hedgehog, RoadBlock, MilSignpost,
  SandbagPile, AbandonedGun,
  DragonsTeeth, WireFence, Concertina, Wattle,
  // 9.29: railways - pieces made from Map::railways (track, level crossings, bridge spans), and their furniture.
  RailTrack, RailCrossing, RailBridge, BufferStop, RailSignal,
  Count
};
const char* propKindName(PropKind k);
const char* propKindId(PropKind k);  // file-name style: "snow_pine"

// A decorative map object (tree, rock). Positions are in leptons.
struct Prop {
  PropKind kind = PropKind::Tree;
  uint8_t variant = 0;
  int32_t x = 0, y = 0;
  // 9.28: which way it is turned (an Angle, 0..4095), or -1 for the variant's own turn. Fences, walls and hedges
  // run along their edge, benches face the street, a tractor stands as it was left.
  int16_t yaw = -1;
  // 9.28b: a piece of a barrier (fence, wall, hedge) is stretched along its X to this length (1/256 tile; 0: as
  // made), so the pieces of a run meet exactly; `piece` marks props made from Map::barriers (never saved: they
  // are made again from the barriers).
  uint16_t len = 0;
  uint8_t piece = 0;
};
// Trees, as the woods count them: a tile with one and at least three treed tiles round it is woodland.
bool propIsTree(PropKind k);

// 9.28: the ground's own markings, drawn over the ground layers: streets paved with asphalt or cobbles, flagstone
// pavements and their kerbs, dirt tracks, yards, ploughed and sown fields, lawns and pitches, gardens. Shapes, not
// tiles, so a street can run at any angle and curve. Only the look: movement still reads the ground layers (the
// generator paints Layer::Road under streets as before). Kinds are stored by number in map files: new kinds go at
// the end.
enum class MarkKind : uint8_t {
  Asphalt = 0, Cobbles, Flagstones, Kerb,  // paved (crisp edges)
  Dirt, Gravel, Trodden, Ruts,             // worn ground
  Ploughed, Crop, Mown,                    // fields and lawns (turned by `dir`)
  Chalk, Garden, Stubble, Pasture,         // lines on pitches, vegetable plots, harvested fields, rough grazing
  Count
};
const char* markKindId(MarkKind k);
struct GroundMark {
  MarkKind kind = MarkKind::Asphalt;
  bool area = false;      // a closed outline (else a line of `halfWidth` either side)
  float halfWidth = 0.5f; // tiles, for lines
  uint8_t dir = 0;        // the furrows' or rows' direction (0..255 = half a turn), for fields and gardens
  bool wear = false;      // ground worn by a battle's bases (made by the game as it goes; never saved with the map)
  bool butt = false;      // 9.28b: a line ending square at its ends (a street running on as a road, a bridge's end)
  bool rail = false;      // 9.29: a railway's ballast (made from Map::railways; never saved with the map)
  std::vector<Vec2f> pts; // tiles
};

// 9.28b: a fence, wall, hedge or row of vines as a line: the props along it are made from it (Map::rebuildBarrier-
// Pieces), every piece stretched so the run is unbroken, corners meeting and posts at the free ends. Barriers
// added with Map::addBarrier link up with those already there: an end near another barrier's corner or side is
// pulled onto it, a run along an existing one is left out, runs of the same kind meeting end to end become one.
struct Barrier {
  PropKind kind = PropKind::WoodFence;
  uint8_t variant = 255;         // the pieces' look; 255 = each piece its own (picked from its place)
  bool closed = false;           // the last point joins the first
  std::vector<Vec2f> pts;        // tiles
  std::vector<Vec2f> gates;      // points on it where a gate (or a gap a gate wide) stands
};
// 9.29: a military vehicle left on the field as scenery (the Mission Maker's "decoration" setting): drawn from its
// unit type's art, abandoned or burnt out. It gives cover and hides what is behind it like a wreck, and nobody can
// use it. (The other settings, capturable and owned, are units: see kScriptCapturable.)
struct MapVehicle {
  std::string type;     // a unit type id ("ger_panzer4")
  int32_t x = 0, y = 0; // leptons
  int16_t yaw = 0;      // an Angle (0..4095)
  int16_t turret = 0;   // the turret's turn from the hull's
  uint8_t look = 0;     // 0 abandoned, 1 burnt out
};

// 9.29: a railway line through the map: its points (tiles), the track laid along them as pieces (Prop::piece 2:
// track, level crossings where it crosses a road, girder spans over water, buffer stops at its ends) on a bed of
// ballast (GroundMark::rail). Trains run along it (Simulation::trains). Saved with the map.
struct Railway {
  std::vector<Vec2f> pts;
};

// The props laid as barriers: fences, walls, hedges, railings, rows of vines.
bool propIsBarrier(PropKind k);
// 9.29: how high a prop stands for sight, in height units (64 a tile, five metres): what stands behind a bus, a
// lorry or a heap of rubble is hidden from a man's eye (Simulation::kEyeMan) beyond it. 0: it hides nothing.
int32_t propSightHeight(PropKind k);

// Derived per-tile data, refreshed whenever the terrain changes.
struct TileInfo {
  uint16_t slope = 0;     // max - min corner height, in height units
  int16_t waterDepth = 0; // water level - average height (positive = under water)
  // How fast each locomotor (foot, wheeled, tracked) crosses the tile, in
  // percent of its full speed: slopes, mud, sand and snow slow it, wading and
  // fords halve it (Milestone 9.2).
  uint8_t speed[kLocomotorCount] = {100, 100, 100, 100};
  bool ford = false;      // a road crossing water at ground level
  bool road = false;      // 9.25/9.26: mostly road: faster than open ground (wheels most), see Map::kRoadSpeed
};

// Movement rules (Milestone 3 moves these to data files per unit type).
struct TerrainRules {
  uint16_t maxSlope[kLocomotorCount] = {40, 22, 30, 30};  // per Locomotor: foot, wheeled, tracked, amphibious
  int16_t maxWaterDepth[kLocomotorCount] = {12, 0, 4, 30000};  // amphibians swim (9.18)
};

// The look and lie of the land: ground colours, trees, water, weather.
enum class Biome : uint8_t { Temperate = 0, Winter, Desert, Tropical, Urban, Count };
const char* biomeName(Biome b);
const char* biomeId(Biome b);
bool parseBiome(const std::string& s, Biome& out);

// The lie of the land a random map is built around.
enum class MapLayout : uint8_t {
  RiverValley = 0, FrontLine, Confluence, Lakeland, Crossroads, Ridge,
  Marshes, GreatLake, Steppe, Forest, HillCountry, TwinRivers,
  // The Pacific (9.18): an island ringed by the sea, an atoll round its lagoon (coral reef flats outside, channels
  // across), a beachhead with the sea along the west edge.
  Island, Atoll, Beachhead, Count
};
const char* mapLayoutName(MapLayout l);
// The layout a seed picks when none is chosen: one of the twelve inland layouts (as before 9.18)...
MapLayout layoutForSeed(uint64_t seed);
// ...and in a biome: in the tropics nearly half the seeds give an island, an atoll or a beachhead (9.18).
MapLayout layoutForSeed(uint64_t seed, Biome b);
// Islands, atolls and beachheads: the layouts with open sea.
bool layoutHasSea(MapLayout l);

class Map {
 public:
  Map() = default;
  Map(int width, int height, uint16_t baseHeight = 256) { resize(width, height, baseHeight); }

  // Resets to a flat grass map. Sizes are rounded to multiples of 32.
  void resize(int width, int height, uint16_t baseHeight = 256);
  static int roundSize(int s);

  int width() const { return width_; }
  int height() const { return height_; }
  int32_t widthLeptons() const { return width_ * LEPTONS_PER_TILE; }
  int32_t heightLeptons() const { return height_ * LEPTONS_PER_TILE; }
  bool inBounds(int tx, int ty) const { return tx >= 0 && ty >= 0 && tx < width_ && ty < height_; }

  // --- Heights (corners) --------------------------------------------------
  int cornersX() const { return width_ + 1; }
  int cornersY() const { return height_ + 1; }
  uint16_t corner(int cx, int cy) const { return heights_[static_cast<size_t>(cy) * cornersX() + cx]; }
  void setCorner(int cx, int cy, uint16_t h) { heights_[static_cast<size_t>(cy) * cornersX() + cx] = h; }
  std::vector<uint16_t>& heights() { return heights_; }
  const std::vector<uint16_t>& heights() const { return heights_; }
  // Ground the simulation reshaped (a building's plot): tile rectangles,
  // inclusive, for the renderer to pick up. Never saved.
  struct TileRect {
    int x0, y0, x1, y1;
  };
  void noteHeightEdit(TileRect r) { heightEdits_.push_back(r); }
  std::vector<TileRect> takeHeightEdits() { return std::exchange(heightEdits_, {}); }
  uint16_t maxHeight() const;

  // Height under a point, in height units x 256 (sub-unit precision). Deterministic.
  int32_t heightAtFine(int32_t lx, int32_t ly) const;
  // Same, as a float in height units (for rendering only).
  float heightAt(float lx, float ly) const;
  // Straight between the corners (what heightAt was before 9.2): the
  // generator decides on this, so maps come out as they always did.
  float heightAtLinear(float lx, float ly) const;

  // --- Ground layers (splat) ----------------------------------------------
  int splatW() const { return width_ * SPLAT_PER_TILE; }
  int splatH() const { return height_ * SPLAT_PER_TILE; }
  uint8_t* splat(int sx, int sy) { return &splat_[(static_cast<size_t>(sy) * splatW() + sx) * LAYER_COUNT]; }
  const uint8_t* splat(int sx, int sy) const {
    return &splat_[(static_cast<size_t>(sy) * splatW() + sx) * LAYER_COUNT];
  }
  std::vector<uint8_t>& splatData() { return splat_; }
  const std::vector<uint8_t>& splatData() const { return splat_; }
  // Adds `amount` (0..255) of a layer to a texel; other layers shrink so the total stays 255.
  void paint(int sx, int sy, Layer layer, int amount);
  void fillLayer(Layer layer);
  Layer dominantLayer(int sx, int sy) const;

  // --- Water --------------------------------------------------------------
  uint16_t waterLevel() const { return waterLevel_; }  // 0 = no water
  void setWaterLevel(uint16_t w) { waterLevel_ = w; }

  // --- Derived info and movement -----------------------------------------
  const TileInfo& info(int tx, int ty) const { return info_[static_cast<size_t>(ty) * width_ + tx]; }
  void recomputeInfo() { recomputeInfo(0, 0, width_ - 1, height_ - 1); }
  void recomputeInfo(int tx0, int ty0, int tx1, int ty1);  // inclusive tile range
  // Just the speeds (after painting the ground layers).
  void recomputeSpeeds(int tx0, int ty0, int tx1, int ty1);
  bool passable(int tx, int ty, Locomotor loco) const;
  // Roads are quicker than open ground (9.26): percent of full speed per locomotor on a level road.
  static constexpr uint8_t kRoadSpeed[kLocomotorCount] = {110, 130, 110, 100};
  // Percent of full speed on this tile (10..130: roads give more than 100); bridge decks are full speed.
  int speedPercent(int tx, int ty, Locomotor loco) const {
    if (!inBounds(tx, ty)) return 100;
    if (blocks_[static_cast<size_t>(ty) * width_ + tx] & kDeck) return 100;
    return info(tx, ty).speed[static_cast<int>(loco)];
  }
  TerrainRules& rules() { return rules_; }
  // Increases whenever terrain passability may have changed (editor, load).
  uint32_t revision() const { return revision_; }

  // --- Buildings and fortifications ----------------------------------------
  // Per tile: bit n set = impassable for Locomotor n; kOccupied = a structure
  // stands here (nothing else may be built on it). Owned by the simulation:
  // never saved with the map, rebuilt from the buildings on load.
  static constexpr uint8_t kOccupied = 0x80;
  // A bridge deck: crossable whatever the water or slope beneath it.
  static constexpr uint8_t kDeck = 0x40;
  uint8_t block(int tx, int ty) const { return blocks_[static_cast<size_t>(ty) * width_ + tx]; }
  void setBlock(int tx, int ty, uint8_t bits) {
    blocks_[static_cast<size_t>(ty) * width_ + tx] = bits;
    ++revision_;
  }
  void clearBlocks() {
    std::fill(blocks_.begin(), blocks_.end(), uint8_t{0});
    ++revision_;
  }
  std::vector<uint8_t>& blockData() { return blocks_; }
  void blocksChanged() { ++revision_; }
  // Ground a building could stand on: dry, gently sloped, unoccupied.
  bool buildable(int tx, int ty) const;

  // --- Oil (the resource) ----------------------------------------------------
  // Units of crude oil in the ground per tile, 0..255. Supply trucks pump it
  // out; a tile is used up when it reaches 0.
  uint8_t oil(int tx, int ty) const { return oil_[static_cast<size_t>(ty) * width_ + tx]; }
  void setOil(int tx, int ty, uint8_t v) { oil_[static_cast<size_t>(ty) * width_ + tx] = v; }
  std::vector<uint8_t>& oilData() { return oil_; }
  const std::vector<uint8_t>& oilData() const { return oil_; }
  // --- River ice (9.11) ---------------------------------------------------------------
  // Frozen water: men and wheels cross it (slowly), tracks are too heavy for it.
  // Only tiles under water take ice. Saved with the map (and so in saves).
  bool iced(int tx, int ty) const { return inBounds(tx, ty) && ice_[static_cast<size_t>(ty) * width_ + tx] != 0; }
  // Freezes (or thaws) every water tile in the rectangle; returns the tiles changed.
  int setIce(int x0, int y0, int x1, int y1, bool frozen);
  bool anyIce() const;
  std::vector<uint8_t>& iceData() { return ice_; }
  const std::vector<uint8_t>& iceData() const { return ice_; }
  // --- Flooding (9.12) -----------------------------------------------------------------
  // Opened sluices and cut dykes: the land in a tile rectangle sinks just under
  // the water, shallow enough for men to wade but not for wheels or tracks.
  // The old heights are remembered (and saved with the map) so drain() can put
  // them back. Both return the corners changed and note a height edit.
  int flood(int x0, int y0, int x1, int y1);
  int drain(int x0, int y0, int x1, int y1);
  static constexpr int kFloodDepth = 11;  // height units under the water: as deep as men can wade (12)
  const std::vector<std::pair<uint32_t, uint16_t>>& floodMemory() const { return floodMemory_; }
  void setFloodMemory(std::vector<std::pair<uint32_t, uint16_t>> m) { floodMemory_ = std::move(m); }
  // --- Supply points ---------------------------------------------------------------
  // Sites where a Supply Depot can be built; a depot on one earns supplies.
  // Stored in tiles (the point's centre tile). Saved with the map.
  std::vector<Vec2i> supplyPoints;
  // Adds a natural-looking oil field: richest in the middle, ragged edges.
  void addOilField(int cx, int cy, int radius, uint32_t seed);

  // --- Props ---------------------------------------------------------------
  std::vector<Prop>& props() { return props_; }
  const std::vector<Prop>& props() const { return props_; }

  // --- Metadata --------------------------------------------------------------
  std::string name = "Untitled";
  std::string author;
  std::string description;

  // Random landscape: gentle hills, a river, dirt roads, fields and woods.
  void generateCountryside(uint64_t seed);
  void generateTerrain(uint64_t seed, Biome b, int layout, bool settlements = true);
  // Random landscape in a biome (temperate countryside, snowy steppe, desert,
  // jungle, ruined town) around a layout (river valley, lakes, a ridge...;
  // -1: the seed picks one). Sets `biome` and `layout`. Without `settlements`
  // the land is left as open country: no villages or towns, no ground
  // levelled or paved for them (bridges are still laid).
  void generate(Biome b, uint64_t seed, int layout = -1, bool settlements = true);
  Biome biome = Biome::Temperate;
  MapLayout layout = MapLayout::RiverValley;

  // Building plots chosen by the generator for villages and towns (neutral
  // houses the game places when a skirmish starts). Not saved with the map.
  struct Lot {
    int tx = 0, ty = 0;  // footprint centre tile
    uint8_t kind = 0;    // 0 cottage, 1 bombed cottage, 2 town house, 3 church, 4 ruin, 5 adobe,
                         // 6 barn, 7 shed, 8 log house, 9 warehouse, 10 well, 11 water tower,
                         // 12 railway station, 13 farmhouse, 14 school, then the variants
                         // in lotBuildingId; 30..34 row houses (one tile, built wall to wall);
                         // kBridgeLot / kWoodBridgeLot are bridge pieces
    // 9.28: a building turned to its street: `yaw` (an Angle) and its exact centre in leptons. -1: on the grid.
    int16_t yaw = -1;
    int32_t x = 0, y = 0;
  };
  static constexpr uint8_t kRowLot = 30, kRowLots = 5;  // plaster, brick, half-timbered, mud brick, tall mud brick
  static constexpr uint8_t kBridgeLot = 40, kWoodBridgeLot = 41;
  // 9.28: the town set, from kTownLot on: lot kind kTownLot + i is townPiece(i).
  static constexpr uint8_t kTownLot = 50;
  // The neutral building type a lot of this kind becomes ("neutral_cottage"...).
  static const char* lotBuildingId(uint8_t kind);
  // Its footprint in tiles; the lot's tile is the footprint's middle (an even
  // side has it on the corner of that tile, as for any building).
  static Vec2i lotFootprint(uint8_t kind);
  std::vector<Lot> lots;

  // 9.28: the tiles a building turned by `yaw` covers: the tiles whose middles lie inside its footprint
  // (footW along its own x, footH along its own y) round `centre` (leptons), with `grow` leptons to spare on every
  // side. Integer maths only (the simulation lays buildings out with it). `bbox` gets the tile rectangle round them.
  static void rotatedFootprint(Vec2i centre, int footW, int footH, uint16_t yaw, std::vector<Vec2i>& tiles,
                               TileRect* bbox = nullptr, int grow = 0);

  // 9.28: the ground's markings (streets, pavements, fields...), drawn in this order. Saved with the map.
  std::vector<GroundMark> marks;
  // Bumped whenever `marks` changes, so the renderer draws them again.
  uint32_t marksRevision = 0;

  // 9.28b: fences, walls and hedges as lines (saved with the map; their props are made from them).
  std::vector<Barrier> barriers;
  std::vector<MapVehicle> vehicles;  // 9.29: military vehicles as scenery
  std::vector<Railway> railways;     // 9.29
  // Lays the railways' pieces and ballast again (after railways change or a map is loaded).
  void rebuildRailPieces();
  // A railway's length in tiles, and the point and the way it runs at `s` tiles along it (clamped to its ends).
  float railLength(size_t line) const;
  Vec2f railPoint(size_t line, float s, Vec2f* dir = nullptr) const;
  // Cuts the railways where `cut` is true (the eraser): the rest stays, as separate lines.
  void cutRailways(const std::function<bool(Vec2f)>& cut);
  // The deck of a railway bridge over water stands this high above the water, in height units.
  static constexpr int32_t kRailDeckLift = 14;
  // A railway on the tile (no building may stand on it; laid by rebuildRailPieces).
  bool onRailway(int tx, int ty) const {
    return inBounds(tx, ty) && static_cast<size_t>(ty) * width_ + tx < railTiles_.size() && railTiles_[static_cast<size_t>(ty) * width_ + tx];
  }
  // The generator (9.29): on some maps a railway runs across from edge to edge, round the towns and over the
  // rivers on girder spans, the ground graded under it. Returns whether it laid one.
  bool layRailway(uint64_t seed, Biome b, MapLayout layout);
  // Adds a barrier, linked to those already there (see Barrier; `link` false: as it is). Returns how many runs
  // it became (0: all of it was already there). Call rebuildBarrierPieces() after a batch.
  int addBarrier(Barrier b, bool link = true);
  // Removes the parts of every barrier where `cut` is true (sampled every 0.1 tile), e.g. a road or an eraser.
  template <class F>
  void cutBarriers(F&& cut) {
    std::vector<Barrier> out;
    for (Barrier& b : barriers) splitBarrier(b, [&](Vec2f p) { return cut(p); }, out);
    barriers = std::move(out);
  }
  // The props of every barrier, made again (the old pieces go).
  void rebuildBarrierPieces();
  // Props standing off the map go (generation and loading do this).
  void dropPropsOffMap();

 private:
  int width_ = 0, height_ = 0;
  std::vector<uint16_t> heights_;
  std::vector<uint8_t> railTiles_;  // 9.29: tiles a railway crosses
  std::vector<TileRect> heightEdits_;
  std::vector<uint8_t> splat_;
  std::vector<TileInfo> info_;
  std::vector<uint8_t> blocks_;
  std::vector<uint8_t> oil_;
  std::vector<uint8_t> ice_;
  std::vector<std::pair<uint32_t, uint16_t>> floodMemory_;  // corner index -> height before the flood
  std::vector<Prop> props_;
  static void splitBarrier(const Barrier& b, const std::function<bool(Vec2f)>& cut, std::vector<Barrier>& out);
  uint16_t waterLevel_ = 0;
  TerrainRules rules_;
  uint32_t revision_ = 0;
};

}  // namespace pioneer
