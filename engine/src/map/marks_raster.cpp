#include "pioneer/map/marks_raster.hpp"

#include <algorithm>
#include <cmath>

namespace pioneer {

void markChannel(MarkKind k, int& image, int& channel) {
  const int i = static_cast<int>(k);
  // 0..3 paved, 4..7 worn, 8..10 fields (channel 3 of image 2 is the direction), 11..14 the rest.
  if (i < 8) {
    image = i / 4;
    channel = i % 4;
  } else if (i < 11) {
    image = 2;
    channel = i - 8;
  } else {
    image = 3;
    channel = i - 11;
  }
}

int MarkRaster::finePpt(int mapW, int mapH) { return std::clamp(2048 / std::max(1, std::max(mapW, mapH)), 2, 8); }

void MarkRaster::allocate(int mapW, int mapH) {
  const int fine = finePpt(mapW, mapH);
  for (int k = 0; k < 4; ++k) {
    Image& im = img[k];
    im.ppt = k == 0 ? fine : std::max(1, fine / 2);
    im.w = mapW * im.ppt;
    im.h = mapH * im.ppt;
    im.rgba.assign(static_cast<size_t>(im.w) * im.h * 4, 0);
  }
}

namespace {

struct Box {
  float x0, y0, x1, y1;
};

Box boundsOf(const GroundMark& g) {
  Box b{1e9f, 1e9f, -1e9f, -1e9f};
  for (const Vec2f& p : g.pts) b = {std::min(b.x0, p.x), std::min(b.y0, p.y), std::max(b.x1, p.x), std::max(b.y1, p.y)};
  const float m = g.area ? 0.1f : g.halfWidth + 0.1f;
  return {b.x0 - m, b.y0 - m, b.x1 + m, b.y1 + m};
}

float segDist(Vec2f p, Vec2f a, Vec2f b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  const float l2 = dx * dx + dy * dy;
  const float t = l2 > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0f, 1.0f) : 0.0f;
  const float ex = a.x + dx * t - p.x, ey = a.y + dy * t - p.y;
  return std::sqrt(ex * ex + ey * ey);
}

// Lays coverage `a` (0..1) of channel `ch` over texel `o` of an image: the other kinds drawn there before shrink
// under it (the last mark drawn shows on top).
void over(MarkRaster::Image& im, size_t o, int ch, float a, bool dirChannel, uint8_t dir) {
  if (a <= 0.0f) return;
  uint8_t* t = &im.rgba[o * 4];
  const int keep = 255 - static_cast<int>(a * 255.0f + 0.5f);
  const int chans = dirChannel ? 3 : 4;
  for (int c = 0; c < chans; ++c) t[c] = static_cast<uint8_t>(t[c] * keep / 255);
  t[ch] = static_cast<uint8_t>(std::min(255, t[ch] + 255 - keep));
  if (dirChannel && a >= 0.25f) t[3] = dir;
}

// 9.28b: how soft a kind's edge is, in tiles: paving is crisp, worn and grown ground fades out over a band the
// terrain shader breaks up with noise, so a yard or a track has a ragged edge rather than a ruled one.
float featherOf(MarkKind k) {
  switch (k) {
    case MarkKind::Trodden: return 0.55f;
    case MarkKind::Pasture: return 0.45f;
    case MarkKind::Dirt: return 0.30f;
    case MarkKind::Mown: return 0.22f;
    case MarkKind::Stubble: return 0.20f;
    case MarkKind::Garden: return 0.16f;
    case MarkKind::Gravel: return 0.14f;
    case MarkKind::Ploughed:
    case MarkKind::Crop: return 0.12f;
    case MarkKind::Ruts: return 0.05f;
    default: return 0.0f;
  }
}

void drawMark(MarkRaster::Image& im, const GroundMark& g, int ch, bool dirChannel, int rx0, int ry0, int rx1, int ry1) {
  Box b = boundsOf(g);
  const float s = static_cast<float>(im.ppt);
  const float feather = featherOf(g.kind);
  b = {b.x0 - feather, b.y0 - feather, b.x1 + feather, b.y1 + feather};
  const int x0 = std::max(rx0, static_cast<int>(std::floor(b.x0 * s))), y0 = std::max(ry0, static_cast<int>(std::floor(b.y0 * s)));
  const int x1 = std::min(rx1, static_cast<int>(std::ceil(b.x1 * s))), y1 = std::min(ry1, static_cast<int>(std::ceil(b.y1 * s)));
  if (x0 > x1 || y0 > y1) return;
  const float texel = std::max(1.0f / s, feather);  // the width of the edge: a texel (antialiased), or the feather
  if (!g.area) {
    // A line: per segment, the texels near it; a texel's coverage is the best of its segments'.
    std::vector<float> cov;
    std::vector<size_t> touched;
    const int bw = x1 - x0 + 1;
    cov.assign(static_cast<size_t>(bw) * (y1 - y0 + 1), 0.0f);
    for (size_t i = 0; i + 1 < g.pts.size(); ++i) {
      const Vec2f a = g.pts[i], c = g.pts[i + 1];
      const float m = g.halfWidth + texel;
      const bool first = i == 0, lastSeg = i + 2 == g.pts.size();
      const int sx0 = std::max(x0, static_cast<int>(std::floor((std::min(a.x, c.x) - m) * s)));
      const int sy0 = std::max(y0, static_cast<int>(std::floor((std::min(a.y, c.y) - m) * s)));
      const int sx1 = std::min(x1, static_cast<int>(std::ceil((std::max(a.x, c.x) + m) * s)));
      const int sy1 = std::min(y1, static_cast<int>(std::ceil((std::max(a.y, c.y) + m) * s)));
      for (int y = sy0; y <= sy1; ++y)
        for (int x = sx0; x <= sx1; ++x) {
          const Vec2f p{(x + 0.5f) / s, (y + 0.5f) / s};
          if (g.butt && (first || lastSeg)) {
            // Square ends: nothing beyond the line's first and last points (softened over a texel).
            const float dx = c.x - a.x, dy = c.y - a.y, L = std::sqrt(dx * dx + dy * dy);
            if (L > 1e-5f) {
              const float along = ((p.x - a.x) * dx + (p.y - a.y) * dy) / L;
              if ((first && along < -texel * 0.5f) || (lastSeg && along > L + texel * 0.5f)) continue;
            }
          }
          const float d = segDist(p, a, c);
          const float k = std::clamp((g.halfWidth - d) / texel + 0.5f, 0.0f, 1.0f);
          if (k <= 0.0f) continue;
          float& v = cov[static_cast<size_t>(y - y0) * bw + (x - x0)];
          if (v == 0.0f) touched.push_back(static_cast<size_t>(y - y0) * bw + (x - x0));
          v = std::max(v, k);
        }
    }
    for (size_t t : touched) {
      const int x = x0 + static_cast<int>(t % bw), y = y0 + static_cast<int>(t / bw);
      if (x < 0 || y < 0 || x >= im.w || y >= im.h) continue;
      over(im, static_cast<size_t>(y) * im.w + x, ch, cov[t], dirChannel, g.dir);
    }
    return;
  }
  // An area: inside by the even-odd rule, the edge softened over a texel.
  const size_t n = g.pts.size();
  for (int y = y0; y <= y1; ++y)
    for (int x = x0; x <= x1; ++x) {
      if (x < 0 || y < 0 || x >= im.w || y >= im.h) continue;
      const Vec2f p{(x + 0.5f) / s, (y + 0.5f) / s};
      bool in = false;
      float d = 1e9f;
      for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const Vec2f a = g.pts[i], c = g.pts[j];
        if ((a.y > p.y) != (c.y > p.y) && p.x < (c.x - a.x) * (p.y - a.y) / (c.y - a.y) + a.x) in = !in;
        d = std::min(d, segDist(p, a, c));
      }
      const float k = std::clamp((in ? d : -d) / texel + 0.5f, 0.0f, 1.0f);
      over(im, static_cast<size_t>(y) * im.w + x, ch, k, dirChannel, g.dir);
    }
}

}  // namespace

void MarkRaster::draw(const Map& map) {
  if (img[0].w != map.width() * img[0].ppt || img[0].h != map.height() * img[0].ppt || img[0].rgba.empty())
    allocate(map.width(), map.height());
  drawRegion(map, 0, 0, map.width() - 1, map.height() - 1);
}

void MarkRaster::drawRegion(const Map& map, int tx0, int ty0, int tx1, int ty1) {
  if (img[0].rgba.empty()) allocate(map.width(), map.height());
  tx0 = std::max(0, tx0), ty0 = std::max(0, ty0);
  tx1 = std::min(map.width() - 1, tx1), ty1 = std::min(map.height() - 1, ty1);
  if (tx0 > tx1 || ty0 > ty1) return;
  for (int k = 0; k < 4; ++k) {
    Image& im = img[k];
    for (int y = ty0 * im.ppt; y < (ty1 + 1) * im.ppt; ++y)
      std::fill(im.rgba.begin() + (static_cast<size_t>(y) * im.w + tx0 * im.ppt) * 4,
                im.rgba.begin() + (static_cast<size_t>(y) * im.w + (tx1 + 1) * im.ppt) * 4, uint8_t{0});
  }
  for (const GroundMark& g : map.marks) {
    if (g.pts.size() < 2) continue;
    Box b = boundsOf(g);
    const float f = featherOf(g.kind);
    b = {b.x0 - f, b.y0 - f, b.x1 + f, b.y1 + f};
    if (b.x1 < tx0 || b.y1 < ty0 || b.x0 > tx1 + 1 || b.y0 > ty1 + 1) continue;
    int image = 0, ch = 0;
    markChannel(g.kind, image, ch);
    Image& im = img[image];
    drawMark(im, g, ch, image == 2, tx0 * im.ppt, ty0 * im.ppt, (tx1 + 1) * im.ppt - 1, (ty1 + 1) * im.ppt - 1);
  }
}

}  // namespace pioneer
