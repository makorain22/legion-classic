#pragma once
// Pioneer Engine - towns, villages and farmland (9.28). Internal to the map module: Map::generateTerrain hands the
// town builder its roads, rivers and the ground it may not build on.

#include <cstdint>
#include <functional>
#include <vector>

#include "pioneer/map/map.hpp"

namespace pioneer::gen {

struct Polyline {
  std::vector<Vec2f> pts;  // tiles
  float halfWidth = 1.0f;
};

struct TownInput {
  uint64_t seed = 0;
  std::vector<Polyline> roads;   // the layout's roads, the main ones first
  std::vector<Polyline> rivers;
  std::vector<uint8_t> bad;      // per tile: never built on (the rim, steep or wet ground, the starting areas, fords)
  std::vector<Vec2i> homes;      // where the sides start (tiles): kept clear
  bool centralTown = false;      // a market town where the two main roads cross
  int hamletScale = 3;           // villages per 128 x 128
};

// Lays out every settlement, its streets, yards and lots, the farmland round them, and dresses the country roads:
// writes Map::lots (turned to their streets), props, marks, the road layer under the streets, and levels the
// ground under the buildings.
void buildTowns(Map& map, const TownInput& in);

}  // namespace pioneer::gen
