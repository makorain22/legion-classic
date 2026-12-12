#pragma once
// Pioneer Engine - texture atlas packing.
// Many small sprites are packed into one large texture so thousands of units
// can be drawn in a handful of GPU calls.

#include <memory>
#include <vector>

#include "pioneer/assets/image.hpp"

namespace pioneer {

struct VoxelSource;

struct AtlasFrame {
  float u0 = 0, v0 = 0, u1 = 0, v1 = 0;  // texture coordinates
  int w = 0, h = 0;                      // size in pixels
  int anchorX = 0, anchorY = 0;          // pixel that sits on the object's position
  // The voxel model this sprite was baked from (null for painted sprites),
  // and the turn it was baked at: the 3D view draws the model instead.
  std::shared_ptr<const VoxelSource> voxel;
  float voxelYaw = 0;
  // 9.29: the atlas page (texture) the sprite is on. The art outgrew one 8192x8192 texture: the tallest sprites
  // (buildings, trees) spill onto further pages; the small ones the interface draws all the time stay on page 0.
  int page = 0;
};

class AtlasBuilder {
 public:
  // Returns the frame index the image will have after build().
  int add(Image image, int anchorX = 0, int anchorY = 0);
  // A sprite baked from a voxel model (see voxel.hpp), remembered for the 3D view.
  int add(Image image, int anchorX, int anchorY, std::shared_ptr<const VoxelSource> voxel, float yaw);

  // Packs everything into a square atlas of `size` pixels. Returns false if
  // it doesn't fit.
  bool build(int size, Image& atlas, std::vector<AtlasFrame>& frames) const;
  // 9.29: packs everything into as few square pages of at most `maxSize` pixels as it takes (at most `maxPages`).
  // Everything on one page when it fits (the smallest size that holds it, as build()); else the tallest sprites
  // move to later pages, each as small as holds what it got. Pinned sprites always stay on page 0.
  bool buildPages(int maxSize, int maxPages, std::vector<Image>& pages, std::vector<AtlasFrame>& frames) const;
  // Keeps a sprite on page 0 (the white block, selection rings: drawn among everything else, every frame).
  void pin(int i) { items_[static_cast<size_t>(i)].pinned = true; }
  // The voxel model a sprite was baked from (null for painted ones).
  const std::shared_ptr<const VoxelSource>& voxel(int i) const { return items_[static_cast<size_t>(i)].voxel; }
  // The packed area of everything, in pixels (with the gaps).
  long long area() const;

  size_t count() const { return items_.size(); }
  const Image& image(int i) const { return items_[static_cast<size_t>(i)].image; }
  int anchorX(int i) const { return items_[static_cast<size_t>(i)].anchorX; }
  int anchorY(int i) const { return items_[static_cast<size_t>(i)].anchorY; }
  // Swaps in a different picture for a frame (art overrides), before build().
  // The voxel model stays: the 3D view keeps drawing it.
  void replace(int i, Image image, int anchorX, int anchorY) {
    Item& it = items_[static_cast<size_t>(i)];
    it.image = std::move(image);
    it.anchorX = anchorX;
    it.anchorY = anchorY;
  }

 private:
  struct Item {
    Image image;
    int anchorX, anchorY;
    std::shared_ptr<const VoxelSource> voxel;
    float yaw = 0;
    bool pinned = false;
  };
  // Shelf-packs the items `which` (tallest first) into a page of `size`; false if they don't fit.
  bool pack(int size, const std::vector<size_t>& which, int page, Image* atlas, std::vector<AtlasFrame>* frames) const;
  std::vector<Item> items_;
};

}  // namespace pioneer
