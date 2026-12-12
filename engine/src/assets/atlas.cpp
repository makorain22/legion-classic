#include "pioneer/assets/atlas.hpp"

#include <algorithm>
#include <numeric>

namespace pioneer {

namespace {
constexpr int kPad = 1;  // transparent gap so neighbours never bleed
}

int AtlasBuilder::add(Image image, int anchorX, int anchorY) {
  items_.push_back({std::move(image), anchorX, anchorY, nullptr, 0.0f});
  return static_cast<int>(items_.size() - 1);
}

int AtlasBuilder::add(Image image, int anchorX, int anchorY, std::shared_ptr<const VoxelSource> voxel, float yaw) {
  items_.push_back({std::move(image), anchorX, anchorY, std::move(voxel), yaw});
  return static_cast<int>(items_.size() - 1);
}

long long AtlasBuilder::area() const {
  long long a = 0;
  for (const Item& it : items_) a += static_cast<long long>(it.image.w + kPad) * (it.image.h + kPad);
  return a;
}

bool AtlasBuilder::pack(int size, const std::vector<size_t>& which, int page, Image* atlas,
                        std::vector<AtlasFrame>* frames) const {
  std::vector<size_t> order = which;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return items_[a].image.h > items_[b].image.h; });
  if (atlas) *atlas = Image(size, size);
  int x = kPad, y = kPad, shelfH = 0;
  const float inv = 1.0f / static_cast<float>(size);
  for (size_t idx : order) {
    const Image& img = items_[idx].image;
    if (x + img.w + kPad > size) {
      x = kPad;
      y += shelfH + kPad;
      shelfH = 0;
    }
    if (y + img.h + kPad > size || img.w + 2 * kPad > size) return false;
    if (atlas) atlas->blit(img, x, y);
    if (frames)
      (*frames)[idx] = {x * inv,        y * inv, (x + img.w) * inv, (y + img.h) * inv,
                        img.w,          img.h,   items_[idx].anchorX, items_[idx].anchorY,
                        items_[idx].voxel, items_[idx].yaw, page};
    x += img.w + kPad;
    shelfH = std::max(shelfH, img.h);
  }
  return true;
}

bool AtlasBuilder::build(int size, Image& atlas, std::vector<AtlasFrame>& frames) const {
  std::vector<size_t> all(items_.size());
  std::iota(all.begin(), all.end(), size_t{0});
  frames.assign(items_.size(), {});
  return pack(size, all, 0, &atlas, &frames);
}

bool AtlasBuilder::buildPages(int maxSize, int maxPages, std::vector<Image>& pages, std::vector<AtlasFrame>& frames) const {
  pages.clear();
  frames.assign(items_.size(), {});
  // Everything still to place, tallest first (ties by index, so the result never depends on the sort).
  std::vector<size_t> left(items_.size());
  std::iota(left.begin(), left.end(), size_t{0});
  std::stable_sort(left.begin(), left.end(), [&](size_t a, size_t b) { return items_[a].image.h > items_[b].image.h; });
  for (int page = 0; page < maxPages && !left.empty(); ++page) {
    // The smallest square that holds the lot.
    for (int size = std::min(1024, maxSize); size <= maxSize; size *= 2)
      if (pack(size, left, page, nullptr, nullptr)) {
        pages.emplace_back();
        return pack(size, left, page, &pages.back(), &frames);
      }
    // Too much: this page takes all but the tallest `k` unpinned sprites, the fewest that make the rest fit.
    std::vector<size_t> loose;  // positions in `left` of the sprites that may move on
    for (size_t i = 0; i < left.size(); ++i)
      if (page > 0 || !items_[left[i]].pinned) loose.push_back(i);
    auto split = [&](size_t k, std::vector<size_t>& here, std::vector<size_t>& later) {
      here.clear();
      later.clear();
      std::vector<uint8_t> moved(left.size(), 0);
      for (size_t j = 0; j < k && j < loose.size(); ++j) moved[loose[j]] = 1;
      for (size_t i = 0; i < left.size(); ++i) (moved[i] ? later : here).push_back(left[i]);
    };
    std::vector<size_t> here, later;
    size_t lo = 1, hi = loose.size();
    split(hi, here, later);
    if (!pack(maxSize, here, page, nullptr, nullptr)) return false;  // even the pinned ones alone don't fit
    while (lo < hi) {  // the fewest moved on: more moved never makes the rest harder to pack
      const size_t mid = lo + (hi - lo) / 2;
      split(mid, here, later);
      if (pack(maxSize, here, page, nullptr, nullptr)) hi = mid;
      else lo = mid + 1;
    }
    split(lo, here, later);
    pages.emplace_back();
    if (!pack(maxSize, here, page, &pages.back(), &frames)) return false;
    left = later;
  }
  return left.empty();
}

}  // namespace pioneer
