#include "pioneer/assets/ground_textures.hpp"

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

#include "pioneer/core/rng.hpp"

namespace pioneer {

namespace {

// Seamless value noise: lattice coordinates wrap at `px` x `py` cells.
struct TileNoise {
  uint32_t seed;

  float lattice(int x, int y, int px, int py) const {
    x = ((x % px) + px) % px;
    y = ((y % py) + py) % py;
    return static_cast<float>(hash2(x, y, seed) & 0xffff) / 65535.0f;
  }
  static float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }

  // u, v in [0, 1): one texture repeat.
  float value(float u, float v, int px, int py) const {
    const float x = u * px, y = v * py;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = fade(x - x0), fy = fade(y - y0);
    const float a = lattice(x0, y0, px, py), b = lattice(x0 + 1, y0, px, py);
    const float c = lattice(x0, y0 + 1, px, py), d = lattice(x0 + 1, y0 + 1, px, py);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
  }

  float fbm(float u, float v, int cells, int octaves, float gain = 0.5f) const {
    float sum = 0, norm = 0, amp = 1;
    for (int o = 0; o < octaves; ++o) {
      sum += amp * TileNoise{seed + 977u * o}.value(u, v, cells, cells);
      norm += amp;
      amp *= gain;
      cells *= 2;
    }
    return sum / norm;
  }

  // Ridged noise: sharp creases, good for cracks and veins.
  float ridged(float u, float v, int cells, int octaves) const {
    float sum = 0, norm = 0, amp = 1;
    for (int o = 0; o < octaves; ++o) {
      const float n = TileNoise{seed + 31u * o}.value(u, v, cells, cells);
      sum += amp * (1.0f - std::abs(n * 2 - 1));
      norm += amp;
      amp *= 0.5f;
      cells *= 2;
    }
    return sum / norm;
  }
};

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float smooth(float a, float b, float x) {
  const float t = clamp01((x - a) / (b - a));
  return t * t * (3 - 2 * t);
}

struct Col {
  float r, g, b;
};
Col mix(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Col scale(Col c, float k) { return {c.r * k, c.g * k, c.b * k}; }
Col ramp(Col dark, Col mid, Col light, float t) {
  t = clamp01(t);
  return t < 0.5f ? mix(dark, mid, t * 2) : mix(mid, light, (t - 0.5f) * 2);
}
Rgba toRgba(Col c, float height) {
  auto ch = [](float v) { return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f); };
  return {ch(c.r), ch(c.g), ch(c.b), ch(height * 255.0f)};
}

struct Style {
  Col dark, mid, light;
};

// 9.22: the palettes a little richer, the greens less olive, the soils warmer.
const Style kStyles[LAYER_COUNT] = {
    {{46, 70, 28}, {72, 100, 40}, {108, 128, 58}},     // grass
    {{108, 98, 58}, {140, 128, 80}, {170, 158, 104}},  // dry grass
    {{84, 66, 46}, {114, 92, 64}, {144, 120, 88}},     // dirt
    {{44, 36, 27}, {62, 52, 39}, {86, 74, 56}},        // mud
    {{140, 124, 92}, {170, 154, 118}, {196, 182, 146}},// sand
    {{74, 72, 68}, {106, 102, 96}, {142, 138, 130}},   // rock
    {{176, 186, 198}, {210, 217, 226}, {238, 242, 247}},// snow
    {{110, 96, 72}, {140, 124, 96}, {168, 152, 120}},  // dirt road
};

// A stone in the height and colour fields: a rounded lump at (cx, cy) (pixels, wrapping), radius r.
void stone(std::vector<float>& h, std::vector<Col>& col, int size, float cx, float cy, float r, float lift, Col c) {
  const int x0 = static_cast<int>(std::floor(cx - r - 1)), x1 = static_cast<int>(std::ceil(cx + r + 1));
  const int y0 = static_cast<int>(std::floor(cy - r - 1)), y1 = static_cast<int>(std::ceil(cy + r + 1));
  for (int y = y0; y <= y1; ++y)
    for (int x = x0; x <= x1; ++x) {
      const float dx = (x + 0.5f - cx) / r, dy = (y + 0.5f - cy) / (r * 0.8f);
      const float d2 = dx * dx + dy * dy;
      if (d2 >= 1.0f) continue;
      const int wx = ((x % size) + size) % size, wy = ((y % size) + size) % size;
      const size_t i = static_cast<size_t>(wy) * size + wx;
      const float dome = std::sqrt(1.0f - d2) * lift;
      if (dome > h[i] - 0.35f) {
        h[i] = std::max(h[i], 0.35f + dome);
        col[i] = mix(col[i], c, std::min(1.0f, 1.6f - d2));
      }
    }
}

Image makeLayer(Layer layer, int size) {
  const Style& st = kStyles[static_cast<int>(layer)];
  const uint32_t seed = 1000u + static_cast<uint32_t>(layer) * 7919u;
  const TileNoise n{seed}, n2{seed + 5}, n3{seed + 11};
  const size_t N = static_cast<size_t>(size) * size;
  std::vector<float> h(N, 0.5f);  // height 0..1: blending between layers, and the relief lighting below
  std::vector<Col> col(N);
  const float px = size / 1024.0f;  // detail sizes are given for a 1024 texture

  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const size_t i = static_cast<size_t>(y) * size + x;
      const float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
      const float big = n.fbm(u, v, 4, 4);
      const float mid = n2.fbm(u, v, 16, 3);
      const float fine = n3.fbm(u, v, 64, 2);
      const float grain = (hash2(x, y, seed + 3) & 255) / 255.0f;
      float t = big * 0.5f + mid * 0.55f + fine * 0.15f - 0.12f + (grain - 0.5f) * 0.14f;
      Col c;
      float height = 0.5f;
      switch (layer) {
        case Layer::Grass:
        case Layer::DryGrass: {
          // Clumps and the soil showing between them; the blades are drawn over this below (strokes).
          // Clover and the odd wild flower in the green.
          const float clump = TileNoise{seed + 19}.fbm(u, v, 24, 3);
          const float blade = TileNoise{seed + 17}.fbm(u, v, 96, 2);
          t += (clump - 0.5f) * 0.6f + (blade - 0.5f) * 0.25f;
          c = ramp(st.dark, st.mid, st.light, t);
          if (layer == Layer::Grass) {
            const float clover = TileNoise{seed + 23}.fbm(u, v, 12, 2);
            if (clover > 0.66f) c = mix(c, {62, 96, 46}, 0.35f);  // clover, a cooler green
            const uint32_t f = hash2(x / 3, y / 3, seed + 29) % 4000;
            if (f < 3) c = mix(c, {226, 218, 150}, 0.75f);        // buttercups and daisies, very few
            else if (f < 5) c = mix(c, {196, 120, 150}, 0.6f);
          }
          height = 0.30f + clump * 0.40f + blade * 0.15f + (grain - 0.5f) * 0.06f;
          break;
        }
        case Layer::Dirt:
        case Layer::Road: {
          c = ramp(st.dark, st.mid, st.light, t);
          height = 0.30f + big * 0.25f + fine * 0.15f;
          if (layer == Layer::Road) {
            // Two worn wheel ruts along the road's length (u), packed and darker, with a grassy crown between.
            const float across = std::fmod(v * 4.0f, 1.0f);
            const float rut = std::exp(-std::pow((across - 0.30f) / 0.07f, 2.0f)) + std::exp(-std::pow((across - 0.70f) / 0.07f, 2.0f));
            c = scale(c, 1.0f - rut * 0.14f);
            height -= rut * 0.18f;
            const float crown = std::exp(-std::pow((across - 0.5f) / 0.06f, 2.0f)) * smooth(0.45f, 0.7f, mid);
            c = mix(c, {96, 104, 56}, crown * 0.45f);
          } else {
            const float crack = n3.ridged(u, v, 10, 3);  // dried, cracked earth in places
            if (crack > 0.86f && big > 0.5f) {
              c = scale(c, 0.72f);
              height -= 0.12f;
            }
          }
          break;
        }
        case Layer::Mud: {
          const float puddle = n3.fbm(u, v, 6, 3);
          c = ramp(st.dark, st.mid, st.light, t);
          const float tracks = TileNoise{seed + 27}.value(u, v * 0.5f + u * 0.2f, 8, 96);  // churned by boots and tracks
          c = scale(c, 0.9f + tracks * 0.18f);
          height = 0.12f + puddle * 0.3f + tracks * 0.08f;
          if (puddle < 0.38f) {  // standing water in the hollows: dark, smooth, a sky-grey sheen
            const float k = smooth(0.38f, 0.30f, puddle);
            c = mix(c, {52, 56, 54}, 0.55f * k);
            c = mix(c, {112, 118, 116}, 0.18f * k * fine);
            height = 0.08f;
          }
          break;
        }
        case Layer::Sand: {
          // Soft wind ripples, short and wavering (a long stretch read as smearing), and fine grains.
          const float ripple = TileNoise{seed + 31}.value(u + mid * 0.08f, v + big * 0.05f, 14, 40);
          const float speck = (hash2(x, y, seed + 33) & 255) / 255.0f;
          c = ramp(st.dark, st.mid, st.light, t * 0.7f + 0.15f + (speck - 0.5f) * 0.10f);
          c = scale(c, 0.96f + ripple * 0.06f);
          height = 0.2f + big * 0.2f + ripple * 0.10f;
          break;
        }
        case Layer::Rock: {
          // Facets and cracks, lichen in the hollows.
          const float crack = n3.ridged(u, v, 6, 4);
          const float facet = TileNoise{seed + 33}.value(u, v, 10, 10);
          c = ramp(st.dark, st.mid, st.light, t * 0.8f + facet * 0.3f);
          height = 0.5f + big * 0.3f + facet * 0.15f;
          if (crack > 0.80f) {
            c = scale(c, 0.55f);
            height -= 0.25f;
          }
          c = mix(c, {104, 108, 70}, smooth(0.62f, 0.82f, TileNoise{seed + 37}.fbm(u, v, 8, 3)) * 0.4f);   // moss
          c = mix(c, {170, 168, 140}, smooth(0.78f, 0.9f, TileNoise{seed + 39}.fbm(u, v, 20, 2)) * 0.35f); // pale lichen
          break;
        }
        case Layer::Snow: {
          const float drift = TileNoise{seed + 43}.fbm(u, v * 0.6f, 6, 3);
          c = ramp(st.dark, st.mid, st.light, big * 0.5f + mid * 0.3f + drift * 0.3f);
          if ((hash2(x, y, seed + 41) % 1000) < 5) c = {252, 253, 255};  // glints
          height = 0.3f + drift * 0.45f + fine * 0.05f;
          break;
        }
        default: c = ramp(st.dark, st.mid, st.light, t);
      }
      col[i] = c;
      h[i] = clamp01(height);
    }

  // Grass blades: short strokes at every angle (mostly upright in the picture's sense, leaning either way), lighter
  // and darker than the ground, a little raised. Drawn wrapping, so the texture still tiles.
  Rng rng(seed + 101);
  if (layer == Layer::Grass || layer == Layer::DryGrass) {
    const int count = static_cast<int>(size * size / 9);
    const Col tipLight = layer == Layer::Grass ? Col{132, 150, 74} : Col{198, 186, 128};
    const Col tipDark = layer == Layer::Grass ? Col{38, 58, 24} : Col{98, 86, 52};
    for (int k = 0; k < count; ++k) {
      const float x0 = rng.range(0, size * 16) / 16.0f, y0 = rng.range(0, size * 16) / 16.0f;
      const float ang = (rng.below(1000) / 1000.0f) * 6.2831853f;
      const float len = (2.0f + rng.below(1000) / 1000.0f * 5.0f) * px * 1.4f;
      const bool light = rng.below(100) < 55;
      const float k0 = 0.18f + rng.below(1000) / 1000.0f * 0.30f;
      const Col tone = light ? tipLight : tipDark;
      const int steps = std::max(2, static_cast<int>(len * 1.5f));
      for (int sidx = 0; sidx <= steps; ++sidx) {
        const float f = static_cast<float>(sidx) / steps;
        const int xx = ((static_cast<int>(x0 + std::cos(ang) * len * f) % size) + size) % size;
        const int yy = ((static_cast<int>(y0 + std::sin(ang) * len * f) % size) + size) % size;
        const size_t i = static_cast<size_t>(yy) * size + xx;
        col[i] = mix(col[i], tone, k0 * (0.5f + 0.5f * f));  // stronger towards the tip
        h[i] = std::min(1.0f, h[i] + (light ? 0.05f : -0.03f));
      }
    }
  }
  // Stones and pebbles: raised, so the relief lights them (dirt, road, rock and a few in the grass).
  auto scatter = [&](int count, float rMin, float rMax, Col base) {
    for (int k = 0; k < count; ++k) {
      const float cx = rng.range(0, size * 64) / 64.0f, cy = rng.range(0, size * 64) / 64.0f;
      const float r = (rMin + (rMax - rMin) * (rng.below(1000) / 1000.0f)) * px;
      const float tone = 0.8f + rng.below(400) / 1000.0f;
      stone(h, col, size, cx, cy, std::max(1.0f, r), 0.45f, scale(base, tone));
    }
  };
  switch (layer) {
    case Layer::Dirt: scatter(900, 1.5f, 4.5f, {150, 138, 116}); break;
    case Layer::Road: scatter(1400, 1.2f, 3.5f, {160, 150, 130}); break;
    case Layer::Rock: scatter(140, 6.0f, 16.0f, {126, 122, 114}); break;
    case Layer::Grass: scatter(60, 1.5f, 3.0f, {130, 124, 110}); break;
    case Layer::Sand: scatter(80, 1.0f, 2.2f, {176, 164, 140}); break;
    default: break;
  }

  // The relief: light from the upper left over the height field, baked in (soft, so the ground still lights by
  // the hour in the shader). Seamless: neighbours wrap.
  Image img(size, size);
  const float strength = layer == Layer::Snow ? 1.4f : layer == Layer::Mud ? 1.2f
                       : (layer == Layer::Grass || layer == Layer::DryGrass) ? 0.9f : 2.2f;
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      auto H = [&](int xx, int yy) { return h[static_cast<size_t>((yy + size) % size) * size + (xx + size) % size]; };
      const float gx = (H(x + 1, y) - H(x - 1, y)), gy = (H(x, y + 1) - H(x, y - 1));
      const float light = std::clamp(1.0f + (gx * 0.7f + gy * 0.7f) * strength * (1024.0f / size) * 0.5f, 0.70f, 1.25f);
      const size_t i = static_cast<size_t>(y) * size + x;
      img.at(x, y) = toRgba(scale(col[i], light), h[i]);
    }
  return img;
}

Image makeMacro(int size) {
  Image img(size, size);
  const TileNoise a{71}, b{73}, c{79};
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
      const float tone = a.fbm(u, v, 3, 5, 0.55f);
      const float hue = b.fbm(u, v, 5, 3);
      const float ripple = c.fbm(u, v, 12, 3) * 0.6f + TileNoise{83}.value(u, v, 48, 12) * 0.4f;
      img.at(x, y) = {static_cast<uint8_t>(tone * 255), static_cast<uint8_t>(hue * 255),
                      static_cast<uint8_t>(ripple * 255), 255};
    }
  return img;
}

}  // namespace

GroundTextureSet makeGroundTextures(int size) {
  GroundTextureSet set;
  set.size = size;
  // Each layer on its own thread (9.22: 1024 textures with relief take a moment).
  set.layers.resize(LAYER_COUNT);
  std::vector<std::thread> workers;
  for (int l = 0; l < LAYER_COUNT; ++l)
    workers.emplace_back([&set, l, size] { set.layers[static_cast<size_t>(l)] = makeLayer(static_cast<Layer>(l), size); });
  set.macro = makeMacro(size);
  for (std::thread& w : workers) w.join();
  return set;
}

}  // namespace pioneer
