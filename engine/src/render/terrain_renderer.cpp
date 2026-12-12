#include "pioneer/render/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "pioneer/assets/ground_textures.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/math/iso.hpp"
#include "pioneer/render/shadow.hpp"

namespace pioneer {

namespace {

constexpr float kPxPerUnit = iso::HEIGHT_PX_PER_TILE / HEIGHT_UNITS_PER_TILE;
constexpr float kTexScale = 1.0f / 4.0f;  // ground textures repeat every 4 tiles

struct Vertex {
  float sx, sy;  // screen-world position
  float tx, ty;  // tile coordinates (texture and splat lookups)
  float z;       // height in tiles (depth sorting)
  float extra;   // terrain: light; water: depth in height units
  float dx = 0, dy = 0;  // terrain: the slope (height change per tile), so the 3D view can light it from any sun
  float lit = 0;         // 1: lit by the slope (ground); 0: keeps `extra` (skirts, water)
};

const char* kCommonVertex = R"(#version 330 core
layout(location = 0) in vec2 aScreen;
layout(location = 1) in vec2 aTile;
layout(location = 2) in float aZ;
layout(location = 3) in float aExtra;
layout(location = 4) in vec3 aSlope;
uniform vec2 uCamera;
uniform vec2 uHalf;
uniform vec2 uViewport;
uniform float uZoom;
uniform float uDepthMax;
out vec2 vTile;
out float vExtra;
out vec3 vWorld;
out float vFlat;
void main() {
  vWorld = vec3(0.0);
  vFlat = 1.0 / sqrt(aSlope.x * aSlope.x + aSlope.y * aSlope.y + 1.0);
  vec2 s = (aScreen - uCamera) * uZoom + uHalf;
  // Distance toward the viewer: farther tiles and lower ground are deeper.
  float d = (aTile.x + aTile.y) * 0.6124 + aZ * 0.5;
  float z = 1.0 - 2.0 * clamp(d / uDepthMax, 0.0, 1.0);
  gl_Position = vec4(s.x / uViewport.x * 2.0 - 1.0, 1.0 - s.y / uViewport.y * 2.0, z, 1.0);
  vTile = aTile;
  vExtra = aExtra;
}
)";

// The same vertices drawn through a 3D camera: aTile and aZ are the world
// position in tiles.
const char* k3DVertex = R"(#version 330 core
layout(location = 0) in vec2 aScreen;
layout(location = 1) in vec2 aTile;
layout(location = 2) in float aZ;
layout(location = 3) in float aExtra;
layout(location = 4) in vec3 aSlope;  // height change per tile in x and y; 1 if lit by it
uniform mat4 uViewProj;
uniform vec3 uLight;     // towards the sun (or the moon)
uniform float uRelight;  // 1: light the slopes from uLight (else as baked: the classic sun)
uniform float uDirect;   // share of the light straight from it
out vec2 vTile;
out float vExtra;
out vec3 vWorld;
out float vFlat;
void main() {
  vWorld = vec3(aTile, aZ);
  gl_Position = uViewProj * vec4(vWorld, 1.0);
  vTile = aTile;
  float nl = sqrt(aSlope.x * aSlope.x + aSlope.y * aSlope.y + 1.0);
  vFlat = 1.0 / nl;
  vExtra = aExtra;
  if (uRelight > 0.5 && aSlope.z > 0.5) {
    // As the chunk builder bakes it, from this light: flat ground is 1, slopes
    // facing the light brighter, slopes facing away darker; softer under cloud.
    float lambert = (-aSlope.x * uLight.x - aSlope.y * uLight.y + uLight.z) / nl;
    vExtra = clamp(1.0 + (lambert - uLight.z) * 1.9 * uDirect, 0.42, 1.35);
  }
}
)";

const char* kTerrainFragment = R"(#version 330 core
in vec2 vTile;
in float vExtra;
in vec3 vWorld;
in float vFlat;
uniform sampler2DShadow uShadowMap;
uniform mat4 uShadowMat;
uniform float uShadowOn;
uniform float uShadowDark;
uniform sampler2DArray uLayers;
uniform sampler2D uSplat0;
uniform sampler2D uSplat1;
uniform sampler2D uMacro;
uniform vec2 uMapSize;
uniform float uTexScale;
uniform sampler2D uFog;
uniform vec3 uTint;
uniform float uSat;
uniform float uWet;   // rain on the ground (0..1)
uniform float uSnow;  // snow on the ground (0..1)
// 9.28: the ground's markings (streets, pavements, yards, fields), four images over the map.
uniform sampler2D uMark0;  // asphalt, cobbles, flagstones, kerb
uniform sampler2D uMark1;  // dirt, gravel, trodden, ruts
uniform sampler2D uMark2;  // ploughed, crop, mown, direction
uniform sampler2D uMark3;  // chalk, garden, stubble, pasture
uniform float uMarksOn;
uniform float uWinter;     // the biome lies under snow: fields and streets show through it
uniform vec3 uCrop;        // the colour of the standing crop in this biome
uniform int uVerge;        // 9.28b: the ground layer beside a road (what shows where the road layer is hidden)
out vec4 fragColor;
// 9.28b: the carriageway at a point (asphalt and cobbles); a pavement beside it gets a kerb.
float carriageAt(vec2 u) { vec4 m = texture(uMark0, u); return m.r + m.g; }
// Worn and grown ground fades out over a band (the marks are drawn feathered); a noise threshold across the band
// makes a ragged edge.
float ragged(float cov, float n) { return clamp((cov - (0.15 + 0.7 * n)) * 5.0 + 0.5, 0.0, 1.0) * step(0.003, cov); }
float mh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// Cobbles: rows of rounded setts, each its own shade, dark joints between.
vec3 cobbleCol(vec2 t) {
  vec2 g = t * vec2(6.0, 8.0);
  g.x += mod(floor(g.y), 2.0) * 0.5;
  vec2 f = fract(g) - 0.5;
  float r = mh(floor(g));
  float e = max(abs(f.x) * 1.05, abs(f.y));
  float stone = 1.0 - smoothstep(0.33, 0.47, e);
  vec3 c = mix(vec3(0.40, 0.38, 0.35), vec3(0.57, 0.54, 0.49), r) * (0.92 + 0.25 * (0.5 - length(f)));
  return mix(vec3(0.22, 0.21, 0.20), c, stone);
}
// Flagstones: big square slabs with thin joints.
vec3 flagCol(vec2 t) {
  vec2 g = t * 3.0;
  g.x += mod(floor(g.y), 2.0) * 0.5;
  vec2 f = fract(g);
  float j = smoothstep(0.02, 0.06, f.x) * smoothstep(0.02, 0.06, f.y);
  return mix(vec3(0.34, 0.33, 0.31), vec3(0.60, 0.58, 0.54) * (0.9 + 0.18 * mh(floor(g))), j);
}
// Fog of war: unexplored ground is black, explored ground out of sight is
// darkened and drained of colour, visible ground is untouched.
vec3 applyFog(vec3 col, float v) {
  vec3 dim = mix(vec3(dot(col, vec3(0.30, 0.59, 0.11))), col, 0.45) * 0.48;
  return v < 0.5 ? dim * smoothstep(0.0, 0.5, v) : mix(dim, col, smoothstep(0.5, 1.0, v));
}
)" PIONEER_SHADOW_GLSL R"(
void main() {
  vec2 suv = vTile / uMapSize;
  vec4 s0 = texture(uSplat0, suv);
  vec4 s1 = texture(uSplat1, suv);
  float w[8] = float[8](s0.r, s0.g, s0.b, s0.a, s1.r, s1.g, s1.b, s1.a);
  vec2 uv = vTile * uTexScale;
  // 9.28b: on a map with marks the streets and roads are drawn by them; the road layer under and beside them (a
  // coarse, blurred band) is not shown there: its weight goes to the verge.
  if (uMarksOn > 0.5 && w[7] > 0.004) {
    float near = 0.0;
    vec2 o = vec2(0.45) / uMapSize;
    for (int i = 0; i < 5; ++i) {
      vec2 q = suv + (i == 0 ? vec2(0.0) : vec2((i & 1) == 1 ? o.x : -o.x, i < 3 ? o.y : -o.y));
      vec4 a = texture(uMark0, q), b = texture(uMark1, q);
      near = max(near, a.r + a.g + a.b + a.a + b.r + b.g);
    }
    float hide = smoothstep(0.02, 0.3, near) * w[7];
    w[7] -= hide;
    float rest = 0.0;
    for (int i = 0; i < 7; ++i) rest += w[i];
    if (rest < 0.05) w[uVerge] += hide;
  }

  // Height-based blending: where two layers meet, the "taller" texture wins,
  // giving ragged natural edges instead of soft smears.
  vec4 c[8];
  float hb[8];
  float top = 0.0;
  // Each layer is also sampled at a second, larger scale, turned, and the two mixed by a slow noise (9.22): the
  // repeat of the texture disappears.
  vec2 uv2 = mat2(0.83, -0.56, 0.56, 0.83) * uv * 0.37 + vec2(0.31, 0.17);
  float swap = smoothstep(0.30, 0.70, texture(uMacro, vTile / 41.0 + vec2(0.7, 0.3)).g);
  for (int i = 0; i < 8; ++i) {
    if (w[i] > 0.004) {
      c[i] = mix(texture(uLayers, vec3(uv, float(i))), texture(uLayers, vec3(uv2, float(i))), swap * 0.55);
      hb[i] = w[i] + c[i].a * 0.45;
    } else {
      c[i] = vec4(0.0);
      hb[i] = 0.0;
    }
    top = max(top, hb[i]);
  }
  vec3 col = vec3(0.0);
  float total = 0.0;
  for (int i = 0; i < 8; ++i) {
    float k = max(hb[i] - top + 0.22, 0.0);
    col += c[i].rgb * k;
    total += k;
  }
  col /= max(total, 1e-4);

  // Large-scale patchiness so the ground never looks tiled.
  float tone = texture(uMacro, vTile / 29.0).r;
  float tone2 = texture(uMacro, vTile / 9.7 + vec2(0.37, 0.11)).r;
  float hue = texture(uMacro, vTile / 17.0 + vec2(0.5, 0.2)).g;
  col *= 0.78 + 0.34 * tone + 0.16 * (tone2 - 0.5);
  // Patches drift between greener and browner, like trampled, uneven fields.
  col = mix(col, col * vec3(1.06, 1.01, 0.86), clamp((hue - 0.55) * 2.0, 0.0, 1.0) * 0.5);
  col = mix(col, col * vec3(0.90, 1.05, 0.92), clamp((0.45 - hue) * 2.0, 0.0, 1.0) * 0.5);

  if (uMarksOn > 0.5) {
    vec4 m0 = texture(uMark0, suv), m1 = texture(uMark1, suv), m2 = texture(uMark2, suv), m3 = texture(uMark3, suv);
    // Under snow the marks take the snow lying round them (the ground's own colour here), so a yard or a lawn
    // shows no edge, only what is worn into it.
    vec3 snowy = uWinter > 0.5 ? col : vec3(0.80, 0.82, 0.86) * (0.92 + 0.12 * tone);
    float en = texture(uMacro, vTile / 2.3 + vec2(0.61, 0.27)).r * 0.6 + texture(uMacro, vTile / 0.8 + vec2(0.11, 0.83)).g * 0.4;
    // Grown and worn ground: ragged edges.
    m2.rgb = vec3(ragged(m2.r, en), ragged(m2.g, en), ragged(m2.b, en));
    m3.gba = vec3(ragged(m3.g, en), ragged(m3.b, en), ragged(m3.a, en));
    m1.r = ragged(m1.r, en);
    m1.g = ragged(m1.g, en * 0.6 + 0.2);
    // Fields, lawns and gardens, the furrows and rows along their direction.
    float fw = m2.r + m2.g + m2.b + m3.g + m3.b + m3.a;
    if (fw > 0.004) {
      float th = m2.a * 3.14159;
      float across = dot(vTile, vec2(-sin(th), cos(th)));
      float furrow = 0.5 + 0.5 * sin(across * 6.2832 * 4.0);
      vec3 soil = texture(uLayers, vec3(uv, 2.0)).rgb;
      vec3 grass = texture(uLayers, vec3(uv, 0.0)).rgb;
      vec3 ploughed = soil * mix(0.62, 1.05, furrow);
      vec3 crop = uCrop * (0.80 + 0.22 * (0.5 + 0.5 * sin(across * 6.2832 * 5.0))) * (0.9 + 0.2 * tone2);
      vec3 mown = grass * (1.10 + 0.08 * step(0.5, fract(across * 0.5)));
      vec3 garden = mix(soil * 0.8, vec3(0.28, 0.40, 0.18), step(0.55, fract(across * 3.0)));
      vec3 stubble = vec3(0.66, 0.58, 0.38) * (0.86 + 0.18 * furrow);
      vec3 pasture = grass * (0.82 + 0.2 * tone2);
      if (uWinter > 0.5) {
        // Under snow: the furrows of ploughland and the rows of a crop still show as ridges; lawns, gardens and
        // grazing lie white.
        vec3 ridged = snowy * (0.88 + 0.14 * furrow);
        ploughed = mix(ridged, ploughed, 0.22);
        crop = mix(ridged, crop, 0.18);
        mown = snowy;
        garden = mix(snowy * 0.97, garden, 0.08);
        stubble = mix(snowy * (0.95 + 0.06 * furrow), stubble, 0.12);
        pasture = snowy;
      }
      vec3 fc = (ploughed * m2.r + crop * m2.g + mown * m2.b + garden * m3.g + stubble * m3.b + pasture * m3.a) / fw;
      col = mix(col, fc, min(fw, 1.0));
    }
    // Worn ground: tracks, yards, trampled earth, wheel ruts.
    // Trodden ground comes and goes in patches at its edges (and thins out in the middle of a big yard).
    float patch = tone2 + (texture(uMacro, vTile / 3.1 + vec2(0.13, 0.71)).r - 0.5) * 0.5;
    m1.b *= smoothstep(0.05, 0.75, m1.b * 0.9 + (patch - 0.5) * 0.7) * (0.78 + 0.22 * tone);
    float ww = m1.r + m1.g + m1.b + m1.a;
    if (ww > 0.004) {
      vec3 dirt = texture(uLayers, vec3(uv, 2.0)).rgb * 0.92;
      vec3 gravel = mix(texture(uLayers, vec3(uv, 4.0)).rgb, texture(uLayers, vec3(uv, 5.0)).rgb, 0.5) * (1.02 + 0.1 * mh(floor(vTile * 12.0)));
      vec3 mud = texture(uLayers, vec3(uv, 3.0)).rgb;
      vec3 ruts = mud * 0.66;
      if (uWinter > 0.5) {
        // Packed snow with the earth showing through where it is worn most.
        dirt = mix(snowy * 0.93, dirt, 0.16 + 0.22 * patch);
        gravel = mix(snowy * 0.97, gravel, 0.08 + 0.10 * patch);
        mud = mix(snowy * 0.90, mud, 0.20 + 0.30 * patch);
        ruts = mix(snowy * 0.76, ruts, 0.45);
      }
      vec3 wc = (dirt * m1.r + gravel * m1.g + mud * m1.b + ruts * m1.a) / ww;
      col = mix(col, wc, min(ww, 1.0));
    }
    // Paving. A pavement (flagstones) beside a carriageway gets a kerb along the edge, wherever they meet: along
    // a street, round a corner, across the mouth of a side street (9.28b: kerbs are no longer drawn as lines).
    if (m0.b > 0.02) {
      vec2 o = vec2(0.08) / uMapSize;
      float c = max(max(carriageAt(suv + vec2(o.x, 0.0)), carriageAt(suv - vec2(o.x, 0.0))),
                    max(carriageAt(suv + vec2(0.0, o.y)), carriageAt(suv - vec2(0.0, o.y))));
      c = max(c, max(max(carriageAt(suv + o * 0.7), carriageAt(suv - o * 0.7)),
                     max(carriageAt(suv + vec2(o.x, -o.y) * 0.7), carriageAt(suv + vec2(-o.x, o.y) * 0.7))));
      float kb = clamp(min(m0.b, c) * 2.0, 0.0, 1.0) * clamp(1.0 - (m0.r + m0.g) * 1.5, 0.0, 1.0) * m0.b;
      m0.b -= kb;
      m0.a += kb;
    }
    float pw = m0.r + m0.g + m0.b + m0.a;
    if (pw > 0.004) {
      vec3 asphalt = vec3(0.29, 0.29, 0.30) * (0.86 + 0.22 * tone2) * (0.95 + 0.1 * mh(floor(vTile * 20.0)));
      vec3 kerb = vec3(0.66, 0.64, 0.60);
      vec3 pc = (asphalt * m0.r + cobbleCol(vTile) * m0.g + flagCol(vTile) * m0.b + kerb * m0.a) / pw;
      if (uWinter > 0.5) pc = mix(pc, snowy * 0.9, 0.38 * (0.6 + 0.8 * tone2));
      col = mix(col, pc, min(pw, 1.0));
    }
    col = mix(col, vec3(0.86, 0.86, 0.82), m3.r);  // chalk lines
  }

  // The weather on the ground: snow settles where it is flat enough (in
  // ragged patches at the edge), rain darkens everything. Then the biome's
  // light (and, drawn without the pipeline, the hour's) over all of it.
  if (uSnow > 0.0) {
    // Never quite all of it: tracks, field edges and roads still show through.
    float lie = smoothstep(0.80, 0.93, vFlat + (tone2 - 0.5) * 0.12 + (tone - 0.5) * 0.06);
    float k = uSnow * lie * (0.62 + 0.22 * smoothstep(0.3, 0.7, tone2));
    col = mix(col, vec3(0.78, 0.80, 0.85) * (0.92 + 0.12 * tone), k);
  }
  if (uWet > 0.0) col *= mix(vec3(1.0), vec3(0.70, 0.72, 0.76), uWet);
  // The biome's light: cold winter blue, hot desert glare, drained ruins.
  col = mix(vec3(dot(col, vec3(0.30, 0.59, 0.11))), col, uSat) * uTint;
  col *= vExtra;  // slope lighting
  if (uShadowOn > 0.5) col *= mix(uShadowDark, 1.0, sunShadow(uShadowMap, uShadowMat, vWorld));
  col = applyFog(col, texture(uFog, vTile / uMapSize).r);
  fragColor = vec4(col, 1.0);
}
)";

// The gameboard (9.22): the map's cut sides, its frame and the table it stands on. aExtra: the material (0 earth
// wall, 1 water wall, 2 frame top, 3 frame side, 4 table); aSlope: the face's normal.
const char* kBoardVertex = R"(#version 330 core
layout(location = 0) in vec2 aScreen;
layout(location = 1) in vec2 aTile;
layout(location = 2) in float aZ;
layout(location = 3) in float aExtra;
layout(location = 4) in vec3 aSlope;
uniform mat4 uViewProj;
out vec3 vWorld;
out vec3 vNormal;
flat out int vMat;
void main() {
  vWorld = vec3(aTile, aZ);
  gl_Position = uViewProj * vec4(vWorld, 1.0);
  vNormal = aSlope;
  vMat = int(aExtra + 0.5);
}
)";

const char* kBoardFragment = R"(#version 330 core
in vec3 vWorld;
in vec3 vNormal;
flat in int vMat;
uniform vec3 uLight;
uniform float uDirect;
uniform vec3 uTint;
uniform float uSat;
uniform sampler2D uMacro;
uniform vec2 uMapSize;
uniform float uBase;
uniform vec3 uRoom;
uniform vec3 uEarth;   // the biome's soil, for the cut sides
out vec4 fragColor;
void main() {
  vec3 n = normalize(vNormal);
  float grain = texture(uMacro, vWorld.xy / 23.0 + vWorld.z * 0.07).r;
  vec3 col;
  if (vMat == 0) {
    // Cut earth in layers: topsoil, then clay and gravel bands, darker towards the table.
    float h = vWorld.z - uBase;
    float band = fract(h * 1.7 + grain * 0.6);
    col = mix(uEarth * 0.62, uEarth * 1.05, smoothstep(0.15, 0.55, band) - smoothstep(0.75, 0.95, band) * 0.5);
    col *= 0.70 + 0.30 * clamp(h / 3.0, 0.0, 1.0);
  } else if (vMat == 1) {
    // Water seen through the board's glass side.
    col = mix(vec3(0.10, 0.20, 0.24), vec3(0.20, 0.34, 0.36), grain);
  } else if (vMat == 2 || vMat == 3) {
    // The frame: dark walnut along its length, a brass line along the inner edge of the top.
    vec2 along = abs(n.x) > 0.5 ? vWorld.yz : (vMat == 2 ? vec2(vWorld.x, vWorld.y) : vWorld.xz);
    float g = texture(uMacro, vec2(along.x * 0.04, along.y * 2.3)).g;
    col = mix(vec3(0.16, 0.09, 0.05), vec3(0.30, 0.18, 0.10), g);
    if (vMat == 2) {
      float inner = min(min(vWorld.x, uMapSize.x - vWorld.x), min(vWorld.y, uMapSize.y - vWorld.y));
      float dist = -inner;  // tiles out from the map's edge
      if (dist > 0.18 && dist < 0.34) col = vec3(0.62, 0.48, 0.22);
    }
  } else {
    // The table: dark steel-blue, a faint chart grid near the board, the room's dark beyond.
    vec2 out2 = max(vec2(0.0), max(-vWorld.xy, vWorld.xy - uMapSize));
    float d = length(out2);
    col = mix(vec3(0.10, 0.12, 0.13), vec3(0.16, 0.17, 0.18), grain);
    vec2 gp = abs(fract(vWorld.xy / 4.0) - 0.5);
    float line = 1.0 - smoothstep(0.47, 0.49, max(gp.x, gp.y));
    col += vec3(0.05, 0.06, 0.06) * (1.0 - line) * (1.0 - smoothstep(6.0, 40.0, d));
    col = mix(col, uRoom, smoothstep(14.0, 120.0, d));
  }
  float lambert = max(0.0, dot(n, uLight));
  float lit = lambert * uDirect + (1.0 - uDirect) * 0.62;
  col *= 0.50 + 0.62 * lit;
  col = mix(vec3(dot(col, vec3(0.30, 0.59, 0.11))), col, uSat) * uTint;
  fragColor = vec4(col, 1.0);
}
)";

// Rim clouds (9.22): a ring of quads round the board; aTile the position, aZ the height, aExtra how far out
// across the ring (0 at the frame, 1 at its outer edge).
const char* kCloudVertex = R"(#version 330 core
layout(location = 0) in vec2 aScreen;
layout(location = 1) in vec2 aTile;
layout(location = 2) in float aZ;
layout(location = 3) in float aExtra;
uniform mat4 uViewProj;
out vec2 vTile;
out float vAcross;
void main() {
  vTile = aTile;
  vAcross = aExtra;
  gl_Position = uViewProj * vec4(aTile, aZ, 1.0);
}
)";

const char* kCloudFragment = R"(#version 330 core
in vec2 vTile;
in float vAcross;
uniform sampler2D uMacro;
uniform float uTime;
uniform vec3 uCloud;
uniform float uDensity;
out vec4 fragColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  vec2 u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
  float v = 0.0, a = 0.5;
  for (int k = 0; k < 5; ++k) { v += a * vnoise(p); p = p * 2.03 + vec2(17.0, 9.0); a *= 0.5; }
  return v;
}
void main() {
  // Soft billows: smooth noise drifting slowly, two scales moving different ways.
  vec2 p = vTile * 0.045;
  float n = fbm(p + vec2(uTime * 0.012, uTime * 0.007)) * 0.7 + fbm(p * 1.9 - vec2(uTime * 0.009, -uTime * 0.013)) * 0.3;
  float puff = smoothstep(0.38, 0.70, n);
  // Thin at the frame (the board stays clear), thickest a little way out, gone at the ring's far edge.
  float band = smoothstep(0.0, 0.25, vAcross) * (1.0 - smoothstep(0.5, 1.0, vAcross));
  float alpha = puff * band * uDensity;
  if (alpha < 0.01) discard;
  vec3 col = uCloud * (0.80 + 0.30 * smoothstep(0.4, 0.9, n));  // brighter tops
  fragColor = vec4(col, alpha);
}
)";

const char* kWaterFragment = R"(#version 330 core
in vec2 vTile;
in float vExtra;  // depth in height units (64 per tile)
in vec3 vWorld;
uniform sampler2D uMacro;
uniform sampler2D uFog;
uniform vec2 uMapSize;
uniform float uTime;
uniform vec3 uShallow;
uniform vec3 uDeep;
uniform float uIce;
out vec4 fragColor;
// Fog of war: unexplored ground is black, explored ground out of sight is
// darkened and drained of colour, visible ground is untouched.
vec3 applyFog(vec3 col, float v) {
  vec3 dim = mix(vec3(dot(col, vec3(0.30, 0.59, 0.11))), col, 0.45) * 0.48;
  return v < 0.5 ? dim * smoothstep(0.0, 0.5, v) : mix(dim, col, smoothstep(0.5, 1.0, v));
}
void main() {
  float d = vExtra;
  if (d <= 0.0) discard;
  float r1 = texture(uMacro, vTile * 0.11 + vec2(uTime * 0.010, uTime * 0.006)).b;
  float r2 = texture(uMacro, vTile * 0.19 - vec2(uTime * 0.007, -uTime * 0.009)).b;
  float r = r1 * 0.55 + r2 * 0.45;
  vec3 col = mix(uShallow, uDeep, smoothstep(3.0, 45.0, d));
  col += (r - 0.5) * 0.10 * (1.0 - uIce);
  col += pow(clamp(r, 0.0, 1.0), 7.0) * 0.35 * (1.0 - uIce);  // glints
  // Ice: pale, cracked, still.
  float crack = smoothstep(0.47, 0.5, r1) * (1.0 - smoothstep(0.5, 0.53, r1));
  col = mix(col, vec3(0.70, 0.76, 0.80) - crack * 0.18 + (r2 - 0.5) * 0.06, uIce * smoothstep(1.0, 12.0, d));
  float shore = 1.0 - smoothstep(0.0, 4.0, d);
  col = mix(col, vec3(0.50, 0.47, 0.38), shore * 0.45 * smoothstep(0.35, 0.65, r));
  float alpha = mix(0.25, 0.92, smoothstep(0.0, 18.0, d));
  alpha = mix(alpha, 0.96, uIce * smoothstep(0.0, 6.0, d));
  float fog = texture(uFog, vTile / uMapSize).r;
  col = applyFog(col, fog);
  alpha = mix(1.0, alpha, smoothstep(0.0, 0.5, fog));  // the shroud is opaque
  fragColor = vec4(col, alpha);
}
)";

const char* kDepthFragment = R"(#version 330 core
void main() {}
)";

// How each biome tints the ground and colours its water.
struct BiomeLight {
  float tint[3];
  float saturation;
  float shallow[3], deep[3];
  float ice;
};
const BiomeLight& biomeLight(Biome b) {
  static const BiomeLight k[] = {
      {{1.03f, 1.00f, 0.92f}, 0.88f, {0.29f, 0.32f, 0.22f}, {0.09f, 0.16f, 0.17f}, 0.0f},  // temperate: warm, worn
      {{0.98f, 1.01f, 1.07f}, 0.80f, {0.40f, 0.46f, 0.50f}, {0.16f, 0.22f, 0.28f}, 0.85f},  // winter: frozen
      {{1.07f, 1.00f, 0.88f}, 0.95f, {0.30f, 0.36f, 0.28f}, {0.08f, 0.21f, 0.23f}, 0.0f},  // desert: oasis teal
      {{0.97f, 1.05f, 0.92f}, 1.12f, {0.26f, 0.30f, 0.18f}, {0.07f, 0.16f, 0.13f}, 0.0f},  // tropical: murky
      {{0.96f, 0.96f, 0.95f}, 0.72f, {0.25f, 0.27f, 0.24f}, {0.08f, 0.12f, 0.13f}, 0.0f},  // urban
  };
  return k[static_cast<int>(b) % static_cast<int>(Biome::Count)];
}

void setupVao(GLuint vao, GLuint vbo, GLuint ibo) {
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  if (ibo) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
  const GLsizei stride = sizeof(Vertex);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, sx)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, tx)));
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, z)));
  glEnableVertexAttribArray(3);
  glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, extra)));
  glEnableVertexAttribArray(4);
  glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, dx)));
  glBindVertexArray(0);
}

void setCameraUniforms(const gl::Shader& s, const Camera& cam, float depthMax) {
  const Vec2f c = cam.snappedCenter();
  glUniform2f(s.uniform("uCamera"), c.x, c.y);
  glUniform2f(s.uniform("uHalf"), std::floor(cam.viewportW() * 0.5f), std::floor(cam.viewportH() * 0.5f));
  glUniform2f(s.uniform("uViewport"), static_cast<float>(cam.viewportW()), static_cast<float>(cam.viewportH()));
  glUniform1f(s.uniform("uZoom"), cam.zoom());
  glUniform1f(s.uniform("uDepthMax"), depthMax);
}
}  // namespace

struct TerrainRenderer::Chunk {
  int cx = 0, cy = 0;
  RectF bounds;
  float zMin = 0, zMax = 0;  // heights in tiles (3D culling)
  GLuint vao = 0, vbo = 0;
  GLuint waterVao = 0, waterVbo = 0;
  GLsizei waterVerts = 0;
  bool dirty = true;
  ~Chunk() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (waterVbo) glDeleteBuffers(1, &waterVbo);
    if (waterVao) glDeleteVertexArrays(1, &waterVao);
  }
};

TerrainRenderer::TerrainRenderer() = default;
TerrainRenderer::~TerrainRenderer() {
  chunks_.clear();
  if (skirtVbo_) glDeleteBuffers(1, &skirtVbo_);
  if (skirtVao_) glDeleteVertexArrays(1, &skirtVao_);
  if (cloudVbo_) glDeleteBuffers(1, &cloudVbo_);
  if (cloudVao_) glDeleteVertexArrays(1, &cloudVao_);
  if (indexBuffer_) glDeleteBuffers(1, &indexBuffer_);
}

bool TerrainRenderer::init(std::string& error) {
  if (!terrainShader_.compile(kCommonVertex, kTerrainFragment, error)) return false;
  if (!waterShader_.compile(kCommonVertex, kWaterFragment, error)) return false;
  if (!terrain3D_.compile(k3DVertex, kTerrainFragment, error)) return false;
  if (!water3D_.compile(k3DVertex, kWaterFragment, error)) return false;
  if (!board3D_.compile(kBoardVertex, kBoardFragment, error)) return false;
  if (!clouds3D_.compile(kCloudVertex, kCloudFragment, error)) return false;
  if (!depth3D_.compile(k3DVertex, kDepthFragment, error)) return false;

  const GroundTextureSet tex = makeGroundTextures(1024);  // 9.22: was 512; relief baked in
  layers_.create(tex.layers);
  macro_.create(tex.macro, {true, true, true});

  // Every chunk shares one index buffer: a (32 x kSub)^2 grid of quads.
  std::vector<uint16_t> idx;
  const int G = kChunk * kSub, n = G + 1;
  for (int y = 0; y < G; ++y)
    for (int x = 0; x < G; ++x) {
      const uint16_t a = static_cast<uint16_t>(y * n + x), b = static_cast<uint16_t>(a + 1);
      const uint16_t c = static_cast<uint16_t>(a + n), d = static_cast<uint16_t>(c + 1);
      // Alternate the split diagonal so lighting has no directional bias.
      if ((x + y) & 1) idx.insert(idx.end(), {a, b, d, a, d, c});
      else idx.insert(idx.end(), {a, b, c, b, d, c});
    }
  glGenBuffers(1, &indexBuffer_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(idx.size() * sizeof(uint16_t)), idx.data(),
               GL_STATIC_DRAW);
  indexCount_ = static_cast<GLsizei>(idx.size());
  return true;
}

void TerrainRenderer::setMap(const Map& map) {
  map_ = &map;
  chunksX_ = map.width() / kChunk;
  chunksY_ = map.height() / kChunk;
  chunks_.clear();
  for (int cy = 0; cy < chunksY_; ++cy)
    for (int cx = 0; cx < chunksX_; ++cx) {
      auto c = std::make_unique<Chunk>();
      c->cx = cx;
      c->cy = cy;
      chunks_.push_back(std::move(c));
    }
  splat0_.allocate(map.splatW(), map.splatH(), {true, false, false});
  splat1_.allocate(map.splatW(), map.splatH(), {true, false, false});
  splatDirty_[0] = 0;
  splatDirty_[1] = 0;
  splatDirty_[2] = map.splatW() - 1;
  splatDirty_[3] = map.splatH() - 1;
  const size_t tiles = static_cast<size_t>(map.width()) * map.height();
  fog_.allocate(map.width(), map.height(), {true, false, false});
  fogTarget_.assign(tiles, 255);
  fogCur_.assign(tiles, 255);
  fogPixels_.assign(tiles, 0xFFFFFFFFu);
  fog_.update(0, 0, map.width(), map.height(), fogPixels_.data());
  fogRevision_ = UINT32_MAX;
  fogOn_ = false;
  fogAnimating_ = false;
  marksRevision_ = UINT32_MAX;  // drawn on the next update
  update();
}

void TerrainRenderer::markMarksDirty(int tx0, int ty0, int tx1, int ty1) {
  if (marksDirty_[0] > marksDirty_[2]) {
    marksDirty_[0] = tx0, marksDirty_[1] = ty0, marksDirty_[2] = tx1, marksDirty_[3] = ty1;
  } else {
    marksDirty_[0] = std::min(marksDirty_[0], tx0), marksDirty_[1] = std::min(marksDirty_[1], ty0);
    marksDirty_[2] = std::max(marksDirty_[2], tx1), marksDirty_[3] = std::max(marksDirty_[3], ty1);
  }
}

void TerrainRenderer::uploadMarks(int tx0, int ty0, int tx1, int ty1) {
  tx0 = std::max(0, tx0), ty0 = std::max(0, ty0);
  tx1 = std::min(map_->width() - 1, tx1), ty1 = std::min(map_->height() - 1, ty1);
  if (tx0 > tx1 || ty0 > ty1) return;
  for (int k = 0; k < 4; ++k) {
    const MarkRaster::Image& im = marks_.img[k];
    const int x0 = tx0 * im.ppt, y0 = ty0 * im.ppt, w = (tx1 - tx0 + 1) * im.ppt, h = (ty1 - ty0 + 1) * im.ppt;
    if (x0 == 0 && y0 == 0 && w == im.w && h == im.h) {
      markTex_[k].update(0, 0, w, h, im.rgba.data());
      continue;
    }
    std::vector<uint8_t> part(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
      std::copy_n(im.rgba.begin() + (static_cast<size_t>(y0 + y) * im.w + x0) * 4, static_cast<size_t>(w) * 4, part.begin() + static_cast<size_t>(y) * w * 4);
    markTex_[k].update(x0, y0, w, h, part.data());
  }
}

void TerrainRenderer::bindMarks(const gl::Shader& sh) const {
  for (int k = 0; k < 4; ++k) markTex_[k].bind(8 + k);
  glUniform1i(sh.uniform("uMark0"), 8);
  glUniform1i(sh.uniform("uMark1"), 9);
  glUniform1i(sh.uniform("uMark2"), 10);
  glUniform1i(sh.uniform("uMark3"), 11);
  glUniform1f(sh.uniform("uMarksOn"), marksAny_ ? 1.0f : 0.0f);
  const Biome b = map_ ? map_->biome : Biome::Temperate;
  glUniform1f(sh.uniform("uWinter"), b == Biome::Winter ? 1.0f : 0.0f);
  glUniform1i(sh.uniform("uVerge"), b == Biome::Winter ? int(Layer::Snow) : b == Biome::Desert ? int(Layer::Sand) : b == Biome::Urban ? int(Layer::Dirt) : int(Layer::Grass));
  static const float kCrop[5][3] = {{0.70f, 0.60f, 0.32f}, {0.62f, 0.58f, 0.44f}, {0.70f, 0.62f, 0.38f},
                                    {0.40f, 0.50f, 0.22f}, {0.62f, 0.56f, 0.34f}};
  const float* c = kCrop[static_cast<int>(b) % 5];
  glUniform3f(sh.uniform("uCrop"), c[0], c[1], c[2]);
}

void TerrainRenderer::setFog(const std::vector<uint8_t>* grid, uint32_t revision) {
  if (!map_) return;
  const bool on = grid != nullptr && grid->size() == fogTarget_.size();
  if (on == fogOn_ && (!on || revision == fogRevision_)) return;
  fogOn_ = on;
  fogRevision_ = revision;
  if (!on) {
    std::fill(fogTarget_.begin(), fogTarget_.end(), 255);
  } else {
    const auto& g = *grid;
    for (size_t i = 0; i < g.size(); ++i)
      fogTarget_[i] = (g[i] & 1) ? 255 : (g[i] & 2) ? 128 : 0;
  }
  fogAnimating_ = true;
}

void TerrainRenderer::updateFog(float dt) {
  if (!fogAnimating_) return;
  // About a fifth of a second for a full fade.
  const int step = std::max(1, static_cast<int>(dt * 1300.0f));
  bool changed = false, moving = false;
  for (size_t i = 0; i < fogCur_.size(); ++i) {
    const int c = fogCur_[i], t = fogTarget_[i];
    if (c == t) continue;
    const int n = c < t ? std::min(t, c + step) : std::max(t, c - step);
    fogCur_[i] = static_cast<uint8_t>(n);
    fogPixels_[i] = 0xFF000000u | (static_cast<uint32_t>(n) * 0x010101u);
    changed = true;
    moving |= n != t;
  }
  if (changed) fog_.update(0, 0, map_->width(), map_->height(), fogPixels_.data());
  fogAnimating_ = moving;
}

uint8_t TerrainRenderer::fogAt(int tx, int ty) const {
  if (!map_ || !map_->inBounds(tx, ty)) return 0;
  return fogCur_[static_cast<size_t>(ty) * map_->width() + tx];
}

void TerrainRenderer::markHeightsDirty(int tx0, int ty0, int tx1, int ty1) {
  if (!map_) return;
  // Neighbouring chunks too: lighting at a chunk edge uses the next corners.
  // (and the smooth surface reaches two corners out).
  const int c0x = std::max(0, (tx0 - 3) / kChunk), c0y = std::max(0, (ty0 - 3) / kChunk);
  const int c1x = std::min(chunksX_ - 1, (tx1 + 3) / kChunk), c1y = std::min(chunksY_ - 1, (ty1 + 3) / kChunk);
  for (int cy = c0y; cy <= c1y; ++cy)
    for (int cx = c0x; cx <= c1x; ++cx) chunks_[static_cast<size_t>(cy) * chunksX_ + cx]->dirty = true;
}

void TerrainRenderer::markSplatDirty(int sx0, int sy0, int sx1, int sy1) {
  if (splatDirty_[0] > splatDirty_[2]) {
    splatDirty_[0] = sx0;
    splatDirty_[1] = sy0;
    splatDirty_[2] = sx1;
    splatDirty_[3] = sy1;
  } else {
    splatDirty_[0] = std::min(splatDirty_[0], sx0);
    splatDirty_[1] = std::min(splatDirty_[1], sy0);
    splatDirty_[2] = std::max(splatDirty_[2], sx1);
    splatDirty_[3] = std::max(splatDirty_[3], sy1);
  }
}

void TerrainRenderer::markWaterDirty() {
  for (auto& c : chunks_) c->dirty = true;
}

void TerrainRenderer::uploadSplat(int sx0, int sy0, int sx1, int sy1) {
  sx0 = std::max(0, sx0);
  sy0 = std::max(0, sy0);
  sx1 = std::min(map_->splatW() - 1, sx1);
  sy1 = std::min(map_->splatH() - 1, sy1);
  if (sx0 > sx1 || sy0 > sy1) return;
  const int w = sx1 - sx0 + 1, h = sy1 - sy0 + 1;
  std::vector<uint8_t> a(static_cast<size_t>(w) * h * 4), b(a.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t* s = map_->splat(sx0 + x, sy0 + y);
      const size_t o = (static_cast<size_t>(y) * w + x) * 4;
      for (int k = 0; k < 4; ++k) {
        a[o + k] = s[k];
        b[o + k] = s[4 + k];
      }
    }
  splat0_.update(sx0, sy0, w, h, a.data());
  splat1_.update(sx0, sy0, w, h, b.data());
}

void TerrainRenderer::update() {
  if (!map_) return;
  if (map_->marksRevision != marksRevision_) {
    // Every mark again (a new map, or marks loaded or made).
    marksRevision_ = map_->marksRevision;
    marks_.allocate(map_->width(), map_->height());
    marks_.draw(*map_);
    for (int k = 0; k < 4; ++k) {
      const MarkRaster::Image& im = marks_.img[k];
      markTex_[k].allocate(im.w, im.h, {true, false, false});
      markTex_[k].update(0, 0, im.w, im.h, im.rgba.data());
    }
    marksAny_ = !map_->marks.empty();
    marksDirty_[0] = 1, marksDirty_[2] = 0;
  } else if (marksDirty_[0] <= marksDirty_[2]) {
    marks_.drawRegion(*map_, marksDirty_[0], marksDirty_[1], marksDirty_[2], marksDirty_[3]);
    uploadMarks(marksDirty_[0], marksDirty_[1], marksDirty_[2], marksDirty_[3]);
    marksAny_ = marksAny_ || !map_->marks.empty();
    marksDirty_[0] = 1, marksDirty_[2] = 0;
  }
  if (splatDirty_[0] <= splatDirty_[2]) {
    uploadSplat(splatDirty_[0], splatDirty_[1], splatDirty_[2], splatDirty_[3]);
    splatDirty_[0] = 1;
    splatDirty_[2] = 0;
  }
  bool any = false;
  for (auto& c : chunks_)
    if (c->dirty) {
      buildChunk(*c);
      c->dirty = false;
      any = true;
    }
  if (any) {
    const float maxZ = std::max<float>(map_->maxHeight(), map_->waterLevel()) / HEIGHT_UNITS_PER_TILE;
    depthMax_ = (map_->width() + map_->height()) * 0.6124f + maxZ * 0.5f + 4.0f;
    buildSkirt();
  }
}

// The 3D view can look past the edge of the map: the ground carries on, flat
// at the height of the edge, wearing the edge's ground textures (the splat and
// fog lookups clamp there).
void TerrainRenderer::setBoardEdge(bool on) {
  if (board_ == on) return;
  board_ = on;
  if (map_) buildSkirt();
}

void TerrainRenderer::roomColour(float out[3]) {
  out[0] = 0.035f;
  out[1] = 0.040f;
  out[2] = 0.045f;
}

void TerrainRenderer::buildSkirt() {
  const Map& m = *map_;
  const int W = m.width(), H = m.height();
  constexpr float kReach = 160.0f;
  if (board_) {
    // The gameboard: the map's sides cut straight down to a table a little below its lowest point, a frame round
    // its foot, the table out to the far distance.
    const float water = static_cast<float>(m.waterLevel()) / HEIGHT_UNITS_PER_TILE;
    float lo = water > 0 ? water : 1e9f;
    for (int y = 0; y <= H; ++y)
      for (int x = 0; x <= W; ++x)
        if (x == 0 || y == 0 || x == W || y == H) lo = std::min(lo, static_cast<float>(m.corner(x, y)) / HEIGHT_UNITS_PER_TILE);
    const float base = lo - 0.9f, frameW = 1.3f, lip = 0.10f, bevel = 0.14f;
    boardBase_ = base;
    std::vector<Vertex> v;
    auto vert = [](float x, float y, float z, float mat, float nx, float ny, float nz) {
      Vertex r{0, 0, x, y, z, mat};
      r.dx = nx;
      r.dy = ny;
      r.lit = nz;
      return r;
    };
    auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) { v.insert(v.end(), {a, b, c, a, c, d}); };
    auto ground = [&](int x, int y) { return static_cast<float>(m.corner(x, y)) / HEIGHT_UNITS_PER_TILE; };
    auto top = [&](int x, int y) { return std::max(ground(x, y), water) + lip; };  // the frame's inner edge
    const float tb = base - 0.02f;
    // A frame round the board at the height of its edge (a board's rim, not a tray's wall): a lip over the cut
    // ground, a bevelled top a frame's width wide, and a thick wooden side down to the table. One stretch between
    // map corners (x0, y0) and (x1, y1), its outside towards (nx, ny).
    auto stretch = [&](int x0, int y0, int x1, int y1, float nx, float ny) {
      const float t0 = top(x0, y0), t1 = top(x1, y1);
      const float ox = nx * frameW, oy = ny * frameW;
      const float bz = 0.93f;  // the bevel tilts the top a little outward
      // The lip: from the frame's inner edge down to the ground (or the water) at the board's edge.
      quad(vert(x0, y0, t0, 3, -nx, -ny, 0), vert(x1, y1, t1, 3, -nx, -ny, 0), vert(x1, y1, std::max(ground(x1, y1), water), 3, -nx, -ny, 0),
           vert(x0, y0, std::max(ground(x0, y0), water), 3, -nx, -ny, 0));
      // The top, falling a little outward.
      quad(vert(x0, y0, t0, 2, nx * 0.36f, ny * 0.36f, bz), vert(x1, y1, t1, 2, nx * 0.36f, ny * 0.36f, bz),
           vert(x1 + ox, y1 + oy, t1 - bevel, 2, nx * 0.36f, ny * 0.36f, bz), vert(x0 + ox, y0 + oy, t0 - bevel, 2, nx * 0.36f, ny * 0.36f, bz));
      // The outer side down to the table.
      quad(vert(x0 + ox, y0 + oy, t0 - bevel, 3, nx, ny, 0), vert(x1 + ox, y1 + oy, t1 - bevel, 3, nx, ny, 0),
           vert(x1 + ox, y1 + oy, tb, 3, nx, ny, 0), vert(x0 + ox, y0 + oy, tb, 3, nx, ny, 0));
    };
    for (int x = 0; x < W; ++x) {
      stretch(x + 1, 0, x, 0, 0, -1);
      stretch(x, H, x + 1, H, 0, 1);
    }
    for (int y = 0; y < H; ++y) {
      stretch(0, y, 0, y + 1, -1, 0);
      stretch(W, y + 1, W, y, 1, 0);
    }
    // The four corners: a square of top at the corner's height and its two outer sides.
    const int cs[4][2] = {{0, 0}, {W, 0}, {0, H}, {W, H}};
    for (const auto& c : cs) {
      const float sx = c[0] == 0 ? -1.0f : 1.0f, sy = c[1] == 0 ? -1.0f : 1.0f;
      const float t = top(c[0], c[1]) - bevel, x = static_cast<float>(c[0]), y = static_cast<float>(c[1]);
      const float X = x + sx * frameW, Y = y + sy * frameW;
      quad(vert(x, y, t + bevel, 2, 0, 0, 1), vert(X, y, t, 2, 0, 0, 1), vert(X, Y, t, 2, 0, 0, 1), vert(x, Y, t, 2, 0, 0, 1));
      quad(vert(X, y, t, 3, sx, 0, 0), vert(X, Y, t, 3, sx, 0, 0), vert(X, Y, tb, 3, sx, 0, 0), vert(X, y, tb, 3, sx, 0, 0));
      quad(vert(x, Y, t, 3, 0, sy, 0), vert(X, Y, t, 3, 0, sy, 0), vert(X, Y, tb, 3, 0, sy, 0), vert(x, Y, tb, 3, 0, sy, 0));
    }
    const float fw = static_cast<float>(W), fh = static_cast<float>(H), o = frameW;
    // The table, from the frame out.
    const float r = kReach;
    quad(vert(-r, -r, tb, 4, 0, 0, 1), vert(fw + r, -r, tb, 4, 0, 0, 1), vert(fw + r, -o, tb, 4, 0, 0, 1), vert(-r, -o, tb, 4, 0, 0, 1));
    quad(vert(-r, fh + o, tb, 4, 0, 0, 1), vert(fw + r, fh + o, tb, 4, 0, 0, 1), vert(fw + r, fh + r, tb, 4, 0, 0, 1),
         vert(-r, fh + r, tb, 4, 0, 0, 1));
    quad(vert(-r, -o, tb, 4, 0, 0, 1), vert(-o, -o, tb, 4, 0, 0, 1), vert(-o, fh + o, tb, 4, 0, 0, 1), vert(-r, fh + o, tb, 4, 0, 0, 1));
    quad(vert(fw + o, -o, tb, 4, 0, 0, 1), vert(fw + r, -o, tb, 4, 0, 0, 1), vert(fw + r, fh + o, tb, 4, 0, 0, 1),
         vert(fw + o, fh + o, tb, 4, 0, 0, 1));
    // The rim's cloud: a ring from just outside the frame to kRing tiles out, a little above the rim.
    {
      float rim = water;
      for (int y = 0; y <= H; ++y)
        for (int x = 0; x <= W; ++x)
          if (x == 0 || y == 0 || x == W || y == H) rim = std::max(rim, ground(x, y));
      cloudHeight_ = rim + 1.6f;
      constexpr float kRing = 22.0f;
      std::vector<Vertex> c;
      auto cv = [&](float x, float y, float across) { return Vertex{0, 0, x, y, cloudHeight_, across}; };
      auto cq = [&](Vertex a, Vertex b, Vertex cc, Vertex d) { c.insert(c.end(), {a, b, cc, a, cc, d}); };
      const float i0 = frameW * 0.6f, i1 = i0 + kRing;
      // Four sides, each split along its length so the ring bends round the corners as a square.
      cq(cv(-i0, -i0, 0), cv(fw + i0, -i0, 0), cv(fw + i1, -i1, 1), cv(-i1, -i1, 1));
      cq(cv(fw + i0, -i0, 0), cv(fw + i0, fh + i0, 0), cv(fw + i1, fh + i1, 1), cv(fw + i1, -i1, 1));
      cq(cv(fw + i0, fh + i0, 0), cv(-i0, fh + i0, 0), cv(-i1, fh + i1, 1), cv(fw + i1, fh + i1, 1));
      cq(cv(-i0, fh + i0, 0), cv(-i0, -i0, 0), cv(-i1, -i1, 1), cv(-i1, fh + i1, 1));
      if (!cloudVao_) {
        glGenVertexArrays(1, &cloudVao_);
        glGenBuffers(1, &cloudVbo_);
        setupVao(cloudVao_, cloudVbo_, 0);
      }
      glBindBuffer(GL_ARRAY_BUFFER, cloudVbo_);
      glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(c.size() * sizeof(Vertex)), c.data(), GL_STATIC_DRAW);
      cloudVerts_ = static_cast<GLsizei>(c.size());
    }
    if (!skirtVao_) {
      glGenVertexArrays(1, &skirtVao_);
      glGenBuffers(1, &skirtVbo_);
      setupVao(skirtVao_, skirtVbo_, 0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, skirtVbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(Vertex)), v.data(), GL_STATIC_DRAW);
    skirtVerts_ = static_cast<GLsizei>(v.size());
    return;
  }
  auto hc = [&](int x, int y) {
    return std::max<float>(m.corner(std::clamp(x, 0, W), std::clamp(y, 0, H)), m.waterLevel()) / HEIGHT_UNITS_PER_TILE;
  };
  std::vector<Vertex> v;
  auto vert = [&](float x, float y, float z) { return Vertex{0, 0, x, y, z, 0.92f}; };
  auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) { v.insert(v.end(), {a, b, c, a, c, d}); };
  for (int x = 0; x < W; ++x) {  // north (y = 0) and south (y = H) edges
    quad(vert(x, 0, hc(x, 0)), vert(x + 1, 0, hc(x + 1, 0)), vert(x + 1, -kReach, hc(x + 1, 0)), vert(x, -kReach, hc(x, 0)));
    quad(vert(x, H, hc(x, H)), vert(x + 1, H, hc(x + 1, H)), vert(x + 1, H + kReach, hc(x + 1, H)), vert(x, H + kReach, hc(x, H)));
  }
  for (int y = 0; y < H; ++y) {  // west and east
    quad(vert(0, y, hc(0, y)), vert(0, y + 1, hc(0, y + 1)), vert(-kReach, y + 1, hc(0, y + 1)), vert(-kReach, y, hc(0, y)));
    quad(vert(W, y, hc(W, y)), vert(W, y + 1, hc(W, y + 1)), vert(W + kReach, y + 1, hc(W, y + 1)), vert(W + kReach, y, hc(W, y)));
  }
  // The four corners.
  const float corners[4][4] = {{0, 0, -1, -1}, {static_cast<float>(W), 0, 1, -1}, {0, static_cast<float>(H), -1, 1},
                               {static_cast<float>(W), static_cast<float>(H), 1, 1}};
  for (const auto& c : corners) {
    const float z = hc(static_cast<int>(c[0]), static_cast<int>(c[1]));
    quad(vert(c[0], c[1], z), vert(c[0] + c[2] * kReach, c[1], z), vert(c[0] + c[2] * kReach, c[1] + c[3] * kReach, z),
         vert(c[0], c[1] + c[3] * kReach, z));
  }
  if (!skirtVao_) {
    glGenVertexArrays(1, &skirtVao_);
    glGenBuffers(1, &skirtVbo_);
    setupVao(skirtVao_, skirtVbo_, 0);
  }
  glBindBuffer(GL_ARRAY_BUFFER, skirtVbo_);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(Vertex)), v.data(), GL_STATIC_DRAW);
  skirtVerts_ = static_cast<GLsizei>(v.size());
}

void TerrainRenderer::buildChunk(Chunk& c) {
  const Map& m = *map_;
  rebuilt_.push_back(c.cy * chunksX_ + c.cx);
  const int n = kChunk * kSub + 1;
  const int x0 = c.cx * kChunk, y0 = c.cy * kChunk;

  // Light from the upper left, matching the sprites.
  const float lx = -0.35f, ly = 0.45f, lz = 0.80f;
  const float ll = std::sqrt(lx * lx + ly * ly + lz * lz);
  const float Lx = lx / ll, Ly = ly / ll, Lz = lz / ll;

  std::vector<Vertex> verts(static_cast<size_t>(n) * n);
  RectF b{1e9f, 1e9f, -1e9f, -1e9f};
  float zMin = 1e9f, zMax = -1e9f;
  auto hc = [&](int x, int y) {
    return static_cast<float>(m.corner(std::clamp(x, 0, m.width()), std::clamp(y, 0, m.height())));
  };
  // The smooth ground, in height units, at a point in tiles.
  auto hs = [&](float tx, float ty) {
    return m.heightAt(std::clamp(tx, 0.0f, static_cast<float>(m.width())) * LEPTONS_PER_TILE,
                      std::clamp(ty, 0.0f, static_cast<float>(m.height())) * LEPTONS_PER_TILE);
  };
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      const float tx = x0 + static_cast<float>(x) / kSub, ty = y0 + static_cast<float>(y) / kSub;
      // Corners themselves come straight from the map (heightAt clamps just inside it).
      const bool onCorner = x % kSub == 0 && y % kSub == 0;
      const float h = onCorner ? hc(x0 + x / kSub, y0 + y / kSub) : hs(tx, ty);
      Vec2f s = iso::worldToScreen(tx * LEPTONS_PER_TILE, ty * LEPTONS_PER_TILE);
      s.y -= h * kPxPerUnit;
      // Normal from the smooth surface half a tile either side.
      const float dx = (hs(tx + 0.5f, ty) - hs(tx - 0.5f, ty)) / HEIGHT_UNITS_PER_TILE;
      const float dy = (hs(tx, ty + 0.5f) - hs(tx, ty - 0.5f)) / HEIGHT_UNITS_PER_TILE;
      const float nl = std::sqrt(dx * dx + dy * dy + 1.0f);
      const float lambert = (-dx * Lx - dy * Ly + Lz) / nl;
      const float light = std::clamp(1.0f + (lambert - Lz) * 1.9f, 0.42f, 1.35f);
      verts[static_cast<size_t>(y) * n + x] = {s.x, s.y, tx, ty, h / HEIGHT_UNITS_PER_TILE, light, dx, dy, 1.0f};
      b.x0 = std::min(b.x0, s.x);
      b.y0 = std::min(b.y0, s.y);
      b.x1 = std::max(b.x1, s.x);
      b.y1 = std::max(b.y1, s.y);
      zMin = std::min(zMin, h / HEIGHT_UNITS_PER_TILE);
      zMax = std::max(zMax, h / HEIGHT_UNITS_PER_TILE);
    }
  if (!c.vao) {
    glGenVertexArrays(1, &c.vao);
    glGenBuffers(1, &c.vbo);
    setupVao(c.vao, c.vbo, indexBuffer_);
  }
  glBindBuffer(GL_ARRAY_BUFFER, c.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(Vertex)), verts.data(),
               GL_STATIC_DRAW);

  // Water surface over every tile that dips below the water level.
  std::vector<Vertex> water;
  const float wl = m.waterLevel();
  if (wl > 0) {
    for (int y = 0; y < kChunk; ++y)
      for (int x = 0; x < kChunk; ++x) {
        const int tx = x0 + x, ty = y0 + y;
        const float lo = std::min({hc(tx, ty), hc(tx + 1, ty), hc(tx, ty + 1), hc(tx + 1, ty + 1)});
        if (lo >= wl) continue;
        auto wv = [&](int ax, int ay) {
          Vec2f s = iso::worldToScreen(static_cast<float>(ax * LEPTONS_PER_TILE), static_cast<float>(ay * LEPTONS_PER_TILE));
          s.y -= wl * kPxPerUnit;
          b.y0 = std::min(b.y0, s.y);
          return Vertex{s.x, s.y, static_cast<float>(ax), static_cast<float>(ay), wl / HEIGHT_UNITS_PER_TILE,
                        wl - hc(ax, ay)};
        };
        const Vertex v00 = wv(tx, ty), v10 = wv(tx + 1, ty), v01 = wv(tx, ty + 1), v11 = wv(tx + 1, ty + 1);
        water.insert(water.end(), {v00, v10, v11, v00, v11, v01});
      }
  }
  c.waterVerts = static_cast<GLsizei>(water.size());
  if (!water.empty()) {
    if (!c.waterVao) {
      glGenVertexArrays(1, &c.waterVao);
      glGenBuffers(1, &c.waterVbo);
      setupVao(c.waterVao, c.waterVbo, 0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, c.waterVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(water.size() * sizeof(Vertex)), water.data(),
                 GL_STATIC_DRAW);
  }
  c.bounds = b;
  c.zMin = zMin;
  c.zMax = std::max(zMax, wl / HEIGHT_UNITS_PER_TILE);
}

void TerrainRenderer::draw(const Camera& cam, float timeSeconds) {
  drawn_ = 0;
  if (!map_) return;
  const RectF view = cam.visibleWorld(8);

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);

  terrainShader_.use();
  setCameraUniforms(terrainShader_, cam, depthMax_);
  glUniform1i(terrainShader_.uniform("uLayers"), 0);
  glUniform1i(terrainShader_.uniform("uSplat0"), 1);
  glUniform1i(terrainShader_.uniform("uSplat1"), 2);
  glUniform1i(terrainShader_.uniform("uMacro"), 3);
  glUniform2f(terrainShader_.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
  glUniform1f(terrainShader_.uniform("uTexScale"), kTexScale);
  glUniform1i(terrainShader_.uniform("uFog"), 4);
  const BiomeLight& light = biomeLight(map_->biome);
  glUniform3f(terrainShader_.uniform("uTint"), light.tint[0] * tint_[0], light.tint[1] * tint_[1], light.tint[2] * tint_[2]);
  glUniform1f(terrainShader_.uniform("uSat"), light.saturation * tintSat_);
  glUniform1f(terrainShader_.uniform("uWet"), wet_);
  glUniform1f(terrainShader_.uniform("uSnow"), snow_);
  glUniform1i(terrainShader_.uniform("uShadowMap"), kShadowUnit);
  glUniform1f(terrainShader_.uniform("uShadowOn"), 0.0f);
  layers_.bind(0);
  splat0_.bind(1);
  splat1_.bind(2);
  macro_.bind(3);
  fog_.bind(4);
  bindMarks(terrainShader_);
  for (const auto& c : chunks_) {
    if (!c->bounds.intersects(view)) continue;
    glBindVertexArray(c->vao);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_SHORT, nullptr);
    ++drawn_;
  }

  if (map_->waterLevel() > 0) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    waterShader_.use();
    setCameraUniforms(waterShader_, cam, depthMax_);
    glUniform1i(waterShader_.uniform("uMacro"), 0);
    glUniform1f(waterShader_.uniform("uTime"), timeSeconds);
    glUniform1i(waterShader_.uniform("uFog"), 1);
    glUniform3f(waterShader_.uniform("uShallow"), light.shallow[0], light.shallow[1], light.shallow[2]);
    glUniform3f(waterShader_.uniform("uDeep"), light.deep[0], light.deep[1], light.deep[2]);
    glUniform1f(waterShader_.uniform("uIce"), light.ice);
    glUniform2f(waterShader_.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
    macro_.bind(0);
    fog_.bind(1);
    for (const auto& c : chunks_) {
      if (!c->waterVerts || !c->bounds.intersects(view)) continue;
      glBindVertexArray(c->waterVao);
      glDrawArrays(GL_TRIANGLES, 0, c->waterVerts);
    }
  }

  glBindVertexArray(0);
  glDepthMask(GL_TRUE);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

namespace {
// True when the box lies wholly outside one side of the view.
bool outsideView(const Mat4& vp, float x0, float y0, float z0, float x1, float y1, float z1) {
  int out[6] = {0, 0, 0, 0, 0, 0};
  for (int i = 0; i < 8; ++i) {
    const Vec4f c = vp * Vec4f{(i & 1) ? x1 : x0, (i & 2) ? y1 : y0, (i & 4) ? z1 : z0, 1.0f};
    out[0] += c.x < -c.w;
    out[1] += c.x > c.w;
    out[2] += c.y < -c.w;
    out[3] += c.y > c.w;
    out[4] += c.z < -c.w;
    out[5] += c.z > c.w;
  }
  for (int k : out)
    if (k == 8) return true;
  return false;
}
}  // namespace

bool TerrainRenderer::chunkVisible(const Chunk& c, const Mat4& vp) const {
  const float x0 = static_cast<float>(c.cx * kChunk), y0 = static_cast<float>(c.cy * kChunk);
  return !outsideView(vp, x0, y0, c.zMin - 0.1f, x0 + kChunk, y0 + kChunk, c.zMax + 0.1f);
}

void TerrainRenderer::draw3D(const Camera& cam, float timeSeconds, const ShadowMap* shadow) {
  drawn_ = 0;
  if (!map_) return;
  const Mat4& vp = cam.viewProj();

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);

  terrain3D_.use();
  glUniformMatrix4fv(terrain3D_.uniform("uViewProj"), 1, GL_FALSE, vp.m);
  glUniform1i(terrain3D_.uniform("uLayers"), 0);
  glUniform1i(terrain3D_.uniform("uSplat0"), 1);
  glUniform1i(terrain3D_.uniform("uSplat1"), 2);
  glUniform1i(terrain3D_.uniform("uMacro"), 3);
  glUniform2f(terrain3D_.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
  glUniform1f(terrain3D_.uniform("uTexScale"), kTexScale);
  glUniform1i(terrain3D_.uniform("uFog"), 4);
  const BiomeLight& light = biomeLight(map_->biome);
  glUniform3f(terrain3D_.uniform("uTint"), light.tint[0] * tint_[0], light.tint[1] * tint_[1], light.tint[2] * tint_[2]);
  glUniform1f(terrain3D_.uniform("uSat"), light.saturation * tintSat_);
  glUniform3f(terrain3D_.uniform("uLight"), sun_.x, sun_.y, sun_.z);
  glUniform1f(terrain3D_.uniform("uRelight"), relight_ ? 1.0f : 0.0f);
  glUniform1f(terrain3D_.uniform("uDirect"), direct_);
  glUniform1f(terrain3D_.uniform("uWet"), wet_);
  glUniform1f(terrain3D_.uniform("uSnow"), snow_);
  if (shadow) shadow->setUniforms(terrain3D_, kShadowUnit, true, direct_ == 1.0f ? 0.52f : 1.0f - 0.48f * direct_);
  else {
    glUniform1i(terrain3D_.uniform("uShadowMap"), kShadowUnit);
    glUniform1f(terrain3D_.uniform("uShadowOn"), 0.0f);
  }
  layers_.bind(0);
  splat0_.bind(1);
  splat1_.bind(2);
  macro_.bind(3);
  fog_.bind(4);
  bindMarks(terrain3D_);
  for (const auto& c : chunks_) {
    if (!chunkVisible(*c, vp)) continue;
    glBindVertexArray(c->vao);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_SHORT, nullptr);
    ++drawn_;
  }
  if (skirtVerts_ && board_) {
    board3D_.use();
    glUniformMatrix4fv(board3D_.uniform("uViewProj"), 1, GL_FALSE, vp.m);
    glUniform3f(board3D_.uniform("uLight"), sun_.x, sun_.y, sun_.z);
    glUniform1f(board3D_.uniform("uDirect"), direct_);
    glUniform3f(board3D_.uniform("uTint"), light.tint[0] * tint_[0], light.tint[1] * tint_[1], light.tint[2] * tint_[2]);
    glUniform1f(board3D_.uniform("uSat"), light.saturation * tintSat_);
    glUniform1i(board3D_.uniform("uMacro"), 3);
    glUniform2f(board3D_.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
    glUniform1f(board3D_.uniform("uBase"), boardBase_);
    float room[3];
    roomColour(room);
    glUniform3f(board3D_.uniform("uRoom"), room[0], room[1], room[2]);
    static const float kEarth[5][3] = {{0.40f, 0.30f, 0.20f}, {0.36f, 0.30f, 0.26f}, {0.60f, 0.48f, 0.32f},
                                       {0.38f, 0.26f, 0.17f}, {0.36f, 0.33f, 0.30f}};
    const float* e = kEarth[static_cast<int>(map_->biome) % 5];
    glUniform3f(board3D_.uniform("uEarth"), e[0], e[1], e[2]);
    glBindVertexArray(skirtVao_);
    glDrawArrays(GL_TRIANGLES, 0, skirtVerts_);
  } else if (skirtVerts_) {
    glBindVertexArray(skirtVao_);
    glDrawArrays(GL_TRIANGLES, 0, skirtVerts_);
  }
  glBindVertexArray(0);
}

void TerrainRenderer::bindGround(const gl::Shader& s, int u) const {
  if (!map_) return;
  layers_.bind(u);
  splat0_.bind(u + 1);
  splat1_.bind(u + 2);
  macro_.bind(u + 3);
  glUniform1i(s.uniform("uLayers"), u);
  glUniform1i(s.uniform("uSplat0"), u + 1);
  glUniform1i(s.uniform("uSplat1"), u + 2);
  glUniform1i(s.uniform("uMacro"), u + 3);
  glUniform2f(s.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
  glUniform1f(s.uniform("uTexScale"), kTexScale);
  const BiomeLight& light = biomeLight(map_->biome);
  glUniform3f(s.uniform("uTint"), light.tint[0] * tint_[0], light.tint[1] * tint_[1], light.tint[2] * tint_[2]);
  glUniform1f(s.uniform("uSat"), light.saturation * tintSat_);
  glActiveTexture(GL_TEXTURE0);
}

void TerrainRenderer::drawBoardClouds(const Camera& cam, float timeSeconds) {
  if (!map_ || !board_ || !cloudVerts_) return;
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  clouds3D_.use();
  glUniformMatrix4fv(clouds3D_.uniform("uViewProj"), 1, GL_FALSE, cam.viewProj().m);
  glUniform1i(clouds3D_.uniform("uMacro"), 0);
  glUniform1f(clouds3D_.uniform("uTime"), timeSeconds);
  // White in the light, greyer under an overcast or a storm, by the biome's tint.
  const BiomeLight& light = biomeLight(map_->biome);
  const float k = 0.62f + 0.32f * direct_;
  glUniform3f(clouds3D_.uniform("uCloud"), k * light.tint[0] * tint_[0], k * light.tint[1] * tint_[1], k * light.tint[2] * tint_[2]);
  glUniform1f(clouds3D_.uniform("uDensity"), 0.66f);
  macro_.bind(0);
  glBindVertexArray(cloudVao_);
  glDrawArrays(GL_TRIANGLES, 0, cloudVerts_);
  glBindVertexArray(0);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
}

void TerrainRenderer::drawWater3D(const Camera& cam, float timeSeconds) {
  if (!map_ || map_->waterLevel() == 0) return;
  const Mat4& vp = cam.viewProj();
  const BiomeLight& light = biomeLight(map_->biome);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  glDepthFunc(GL_LEQUAL);
  water3D_.use();
  glUniformMatrix4fv(water3D_.uniform("uViewProj"), 1, GL_FALSE, vp.m);
  glUniform1i(water3D_.uniform("uMacro"), 0);
  glUniform1f(water3D_.uniform("uTime"), timeSeconds);
  glUniform1i(water3D_.uniform("uFog"), 1);
  glUniform3f(water3D_.uniform("uShallow"), light.shallow[0], light.shallow[1], light.shallow[2]);
  glUniform3f(water3D_.uniform("uDeep"), light.deep[0], light.deep[1], light.deep[2]);
  glUniform1f(water3D_.uniform("uIce"), light.ice);
  glUniform2f(water3D_.uniform("uMapSize"), static_cast<float>(map_->width()), static_cast<float>(map_->height()));
  macro_.bind(0);
  fog_.bind(1);
  for (const auto& c : chunks_) {
    if (!c->waterVerts || !chunkVisible(*c, vp)) continue;
    glBindVertexArray(c->waterVao);
    glDrawArrays(GL_TRIANGLES, 0, c->waterVerts);
  }
  glBindVertexArray(0);
  glDepthMask(GL_TRUE);
}

void TerrainRenderer::drawDepth(const Mat4& vp) {
  if (!map_) return;
  depth3D_.use();
  glUniformMatrix4fv(depth3D_.uniform("uViewProj"), 1, GL_FALSE, vp.m);
  for (const auto& c : chunks_) {
    if (!chunkVisible(*c, vp)) continue;
    glBindVertexArray(c->vao);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_SHORT, nullptr);
  }
  glBindVertexArray(0);
}

void TerrainRenderer::heightRange(float& zMin, float& zMax) const {
  zMin = 0;
  zMax = 0;
  bool first = true;
  for (const auto& c : chunks_) {
    zMin = first ? c->zMin : std::min(zMin, c->zMin);
    zMax = first ? c->zMax : std::max(zMax, c->zMax);
    first = false;
  }
}

void TerrainRenderer::setSun(Vec3f towardsLight, float direct) {
  sun_ = towardsLight;
  direct_ = std::clamp(direct, 0.0f, 1.0f);
  const Vec3f c = sunDirection();
  relight_ = !(direct_ == 1.0f && sun_.x == c.x && sun_.y == c.y && sun_.z == c.z);
}

void TerrainRenderer::setGroundCover(float wet, float snow) {
  wet_ = std::clamp(wet, 0.0f, 1.0f);
  snow_ = std::clamp(snow, 0.0f, 1.0f);
}

void TerrainRenderer::setLightTint(float r, float g, float b, float saturation) {
  tint_[0] = r;
  tint_[1] = g;
  tint_[2] = b;
  tintSat_ = saturation;
}

}  // namespace pioneer
