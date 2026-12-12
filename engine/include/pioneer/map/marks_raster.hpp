#pragma once
// Pioneer Engine - the ground's markings as pictures (9.28): the shapes in
// Map::marks drawn into four RGBA images the terrain shader lays over the
// ground layers. Each channel is one kind's coverage (0..255), antialiased at
// the edges; fields also write their furrows' direction.
//
//   image 0 (fine):  asphalt, cobbles, flagstones, kerb
//   image 1:         dirt, gravel, trodden, ruts
//   image 2:         ploughed, crop, mown, direction (0..255 = half a turn)
//   image 3:         chalk, garden, stubble, pasture
//
// Image 0 has `ppt` texels a tile; the others half as many. No graphics: the
// renderer uploads what this draws.

#include <cstdint>
#include <vector>

#include "pioneer/map/map.hpp"

namespace pioneer {

struct MarkRaster {
  struct Image {
    int w = 0, h = 0, ppt = 1;    // texels across, down, and to a tile
    std::vector<uint8_t> rgba;     // w * h * 4
  };
  Image img[4];
  // Texels a tile for image 0 on a map of this size: as fine as fits 2048 across.
  static int finePpt(int mapW, int mapH);
  // Sizes the images for the map (cleared).
  void allocate(int mapW, int mapH);
  // Draws every mark (all of them, or only those touching the tile rectangle, which is cleared first).
  void draw(const Map& map);
  void drawRegion(const Map& map, int tx0, int ty0, int tx1, int ty1);
};

// Which image and channel a kind is drawn into.
void markChannel(MarkKind k, int& image, int& channel);

}  // namespace pioneer
