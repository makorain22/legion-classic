// Pioneer Engine - the colours of 9.29's expansion: what a building shows once it is knocked about, cars and buses
// of the period, railways and trains, horses, military stores and bridges of steel and boats.
#include "art_common.hpp"

namespace pioneer::art {

void addExpansionColours(VoxelPalette& p) {
  p.set(INTERIOR, {58, 52, 46, 255});    // rooms seen through a hole: dim plaster
  p.set(INTERIOR_D, {36, 32, 29, 255});
  p.set(CHARRED, {30, 25, 21, 255});     // burnt timber
  p.set(CHARRED_L, {52, 42, 34, 255});
  p.set(ASH, {112, 108, 101, 255});
  p.set(ASH_D, {84, 80, 75, 255});
  p.set(CAR_BLACK, {30, 31, 33, 255});
  p.set(CAR_MAROON, {92, 34, 32, 255});
  p.set(CAR_GREEN, {48, 72, 54, 255});
  p.set(CAR_BLUE, {44, 58, 86, 255});
  p.set(CAR_CREAM, {196, 186, 150, 255});
  p.set(CAR_GREY, {104, 106, 104, 255});
  p.set(CAR_RED, {150, 44, 36, 255});
  p.set(CHROME, {178, 182, 182, 255});
  p.set(BALLAST, {118, 112, 104, 255});
  p.set(BALLAST_D, {88, 84, 78, 255});
  p.set(SLEEPER, {70, 54, 40, 255});
  p.set(SLEEPER_D, {50, 39, 30, 255});
  p.set(RAIL_STEEL, {140, 136, 130, 255});
  p.set(LOCO_BLACK, {26, 26, 27, 255});
  p.set(LOCO_RED, {120, 36, 30, 255});
  p.set(LOCO_GREEN, {40, 64, 46, 255});
  p.set(WAGON_BROWN, {104, 62, 40, 255});
  p.set(WAGON_GREY, {96, 98, 96, 255});
  p.set(HORSE, {112, 72, 44, 255});
  p.set(HORSE_D, {78, 50, 32, 255});
  p.set(HORSE_GREY, {170, 166, 158, 255});
  p.set(MANE, {40, 30, 24, 255});
  p.set(MIL_GREEN, {78, 84, 56, 255});
  p.set(MIL_GREEN_D, {58, 63, 42, 255});
  p.set(MIL_GREY, {92, 96, 94, 255});
  p.set(MIL_GREY_D, {66, 69, 68, 255});
  p.set(MIL_SAND, {176, 156, 112, 255});
  p.set(MIL_SAND_D, {140, 124, 88, 255});
  p.set(RED_CROSS_WHITE, {222, 220, 212, 255});
  p.set(GIRDER, {84, 90, 92, 255});
  p.set(GIRDER_D, {58, 62, 64, 255});
  p.set(PONTOON, {70, 76, 66, 255});
  p.set(PONTOON_D, {50, 55, 48, 255});
  p.set(CANVAS_KHAKI, {150, 136, 100, 255});
}

}  // namespace pioneer::art
