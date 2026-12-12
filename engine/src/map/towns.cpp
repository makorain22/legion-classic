// Pioneer Engine - towns, villages and farmland (9.28).
//
// Settlements are laid out along streets, not on the tile grid: a street is a
// line at any angle, curving where its road curves, and every building stands
// square to the street in front of it (its front, the model's +Y face, to the
// street), so rows of houses follow a bending road and side streets leave it
// at any angle. Buildings are lots turned by their street (Map::Lot::yaw);
// the simulation lays each one on the tiles its turned footprint covers
// (Map::rotatedFootprint), which this generator uses too, so a lot that fits
// here fits there.
//
// What a settlement has: a main street (the road through it), side streets
// and lanes off it, a square in a town; terraces of narrow houses and shops in
// the middle, town houses round them, cottages and farms with gardens at the
// edges; the town's places (church and churchyard, school and playing field,
// park, cemetery, allotments, sports ground, station, works, a manor in its
// grounds); yards and gardens behind the houses with their clutter; lamps,
// benches, post boxes and pumps along the streets. Round about: fields
// (ploughed, sown, stubble, pasture, orchards, vineyards, olive groves) with
// hedges, walls or fences, and farmsteads along the roads. The country roads
// themselves are dressed: paved main roads, dirt tracks with ruts, ditches,
// hedgerows and poplars, telegraph poles, signposts at the crossroads.
//
// Each region builds in its own style (pioneer/map/town_catalog.hpp): west
// European towns in plaster, brick and half-timber; eastern towns in painted
// plaster with log villages; timber country; the Mediterranean in whitewash
// and mud brick; the tropics on stilts; the ruined city in blocks.

#include "towns.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "pioneer/core/rng.hpp"
#include "pioneer/map/town_catalog.hpp"

namespace pioneer::gen {
namespace {

constexpr float kPi = 3.14159265f;

float dot(Vec2f a, Vec2f b) { return a.x * b.x + a.y * b.y; }
Vec2f norm(Vec2f a) {
  const float l = a.length();
  return l > 1e-6f ? a / l : Vec2f{1, 0};
}
Vec2f perp(Vec2f a) { return {-a.y, a.x}; }

float segDist(Vec2f p, Vec2f a, Vec2f b, float* t = nullptr) {
  const Vec2f d = b - a;
  const float l2 = dot(d, d);
  const float k = l2 > 0 ? std::clamp(dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
  if (t) *t = k;
  return (a + d * k - p).length();
}

// A line with its running length, for walking along it.
struct Path {
  std::vector<Vec2f> pts;
  std::vector<float> cum;
  void finish() {
    cum.assign(pts.size(), 0.0f);
    for (size_t i = 1; i < pts.size(); ++i) cum[i] = cum[i - 1] + (pts[i] - pts[i - 1]).length();
  }
  float length() const { return cum.empty() ? 0.0f : cum.back(); }
  size_t segAt(float s) const {
    size_t i = 0;
    while (i + 2 < pts.size() && cum[i + 1] < s) ++i;
    return i;
  }
  Vec2f at(float s) const {
    if (pts.size() < 2) return pts.empty() ? Vec2f{} : pts[0];
    s = std::clamp(s, 0.0f, length());
    const size_t i = segAt(s);
    const float l = std::max(1e-6f, cum[i + 1] - cum[i]);
    return pts[i] + (pts[i + 1] - pts[i]) * ((s - cum[i]) / l);
  }
  Vec2f tangent(float s) const {
    if (pts.size() < 2) return {1, 0};
    // Over a tile or so either side, so a building stands square to the street's run, not to one kink.
    const Vec2f a = at(std::max(0.0f, s - 1.0f)), b = at(std::min(length(), s + 1.0f));
    return norm(b - a);
  }
  float dist(Vec2f p, float* along = nullptr) const {
    float best = 1e9f, bestS = 0;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
      float t = 0;
      const float d = segDist(p, pts[i], pts[i + 1], &t);
      if (d < best) best = d, bestS = cum[i] + (cum[i + 1] - cum[i]) * t;
    }
    if (along) *along = bestS;
    return best;
  }
};

// A rectangle turned in the plane: centre, axes, half sizes (tiles).
struct Obb {
  Vec2f c, ax, ay;
  float hw, hh;
  bool overlaps(const Obb& o, float gap) const {
    const Vec2f axes[4] = {ax, ay, o.ax, o.ay};
    const Vec2f d = o.c - c;
    for (const Vec2f& a : axes) {
      const float ra = hw * std::abs(dot(ax, a)) + hh * std::abs(dot(ay, a));
      const float rb = o.hw * std::abs(dot(o.ax, a)) + o.hh * std::abs(dot(o.ay, a));
      if (std::abs(dot(d, a)) >= ra + rb + gap) return false;
    }
    return true;
  }
};

// A piece the builder can lay: a lot kind, its footprint, its role and regions.
struct Piece {
  uint8_t kind;
  uint8_t w, h;
  uint8_t styles;
  TownRole role;
  uint8_t weight;
};

// What a zone of a settlement builds, by role (weights).
struct Mix {
  TownRole role;
  int weight;
};

enum Zone : uint8_t { kCore, kInner, kOuter, kVillage, kHamlet, kCity };

class Towns {
 public:
  Towns(Map& m, const TownInput& in) : m_(m), in_(in), W(m.width()), H(m.height()), rng_(in.seed ^ 0x7A3D5C91E0B4F263ull) {}
  void run();

 private:
  Map& m_;
  const TownInput& in_;
  const int W, H;
  Rng rng_;
  uint8_t style_ = kStyleWest;
  bool winter_ = false, desert_ = false, tropical_ = false, urban_ = false;
  std::vector<Piece> pieces_;
  // What stands on each tile: 0 nothing, 1 a building, 2 a street, 3 a yard or a place's ground, 4 a field.
  std::vector<uint8_t> occ_;
  std::vector<uint8_t> trees_;  // trees on the tile (from the woods already planted)
  std::vector<uint8_t> bridgeNear_;   // within ten tiles of a bridge: the ground there is never eased in
  std::vector<uint8_t> bridgeBlock_;  // within six: nothing is built, no street laid
  std::vector<Obb> obbs_;
  std::vector<std::vector<int>> obbGrid_;  // per 8 x 8 tiles: the buildings touching it
  struct Street {
    Path path;
    float hw = 0.6f;    // carriageway, either side of the line
    float walk = 0.0f;  // pavement beyond it
    MarkKind surface = MarkKind::Cobbles;
    bool kerb = false;
    bool country = false;  // a stretch of the country road (already marked)
    bool dropped = false;  // 9.28b: nobody built on it: left out
  };
  std::vector<Street> streets_;
  std::vector<Path> roads_;  // the layout's roads
  // 9.28b: the bridges, end to end along their middle line (`a` to `b`, `hw` half their width), and the road
  // each carries (-1: none found).
  struct Span {
    Vec2f a, b;
    float hw = 1.0f;
    int road = -1;
  };
  std::vector<Span> spans_;
  void bridgeRoads();
  bool onDeck(Vec2f p, Vec2f* end = nullptr) const;
  void finishMarks();
  void roadLayerFromMarks();
  std::vector<Vec2i> centres_;
  // Marks, by layer, put on the map in this order at the end.
  std::vector<GroundMark> fieldMarks_, yardMarks_, roadMarks_, walkMarks_, streetMarks_, squareMarks_, kerbMarks_, lineMarks_;
  std::vector<Prop> props_;
  int lotsMade_ = 0;

  size_t at(int x, int y) const { return static_cast<size_t>(y) * W + x; }
  bool in(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H; }
  float rf(float lo, float hi) { return lo + (hi - lo) * static_cast<float>(rng_.below(10001)) / 10000.0f; }
  int ri(int lo, int hi) { return static_cast<int>(rng_.range(lo, hi)); }
  bool chance(int pct) { return static_cast<int>(rng_.below(100)) < pct; }

  void setupPieces();
  const Piece* pick(TownRole role, int maxW, int maxH);
  // The lot kind of a piece by id, if this region builds it (else -1).
  int kindOf(const char* id) const;
  const Piece* pickZone(Zone z, int maxW);
  bool freeTile(int x, int y, bool allowYard = false) const {
    return in(x, y) && !in_.bad[at(x, y)] && (occ_[at(x, y)] == 0 || (allowYard && occ_[at(x, y)] >= 3));
  }
  bool clearOfStreets(const Obb& b, float margin) const;

  // Lays a building of `kind` with its middle at `c`, its front to `front` (a unit vector). Returns the lot's
  // index, or -1 when it doesn't fit.
  int place(uint8_t kind, Vec2f c, Vec2f front, float gap, bool overYards = false);
  Obb obbOf(uint8_t w, uint8_t h, Vec2f c, Vec2f front) const;
  void claim(const Obb& b, uint8_t what, bool overwrite = false);
  bool areaFree(const Obb& b, bool allowYard = false) const;

  void prop(PropKind k, Vec2f p, float yaw = -1.0f, int variant = -1);
  // 9.29: a roll of the dice from the place itself, not the generator's stream: what 9.29 adds to a town leaves
  // everything that was there before exactly as it was (the same seed still makes the same town, plus the new).
  static uint32_t spot(Vec2f p, uint32_t salt) {
    return hash32(static_cast<uint32_t>(static_cast<int>(p.x * 16.0f)) * 73856093u ^ static_cast<uint32_t>(static_cast<int>(p.y * 16.0f)) * 19349663u ^
                  salt * 83492791u);
  }
  static bool spotChance(Vec2f p, uint32_t salt, uint32_t percent) { return spot(p, salt) % 100 < percent; }
  void propLine(PropKind k, Vec2f a, Vec2f b, int skipEvery = 0, int variants = 0);
  void rectMark(std::vector<GroundMark>& to, MarkKind k, const Obb& b, float dirRad = 0.0f);
  void lineMark(std::vector<GroundMark>& to, MarkKind k, const std::vector<Vec2f>& pts, float hw);
  void fenceAround(const Obb& b, PropKind k, int gapSide = -1);
  // 9.28b: a fence, wall or hedge as a line (linked to those already there; see Map::addBarrier).
  void barrier(PropKind k, std::vector<Vec2f> pts, bool closed = false, std::vector<Vec2f> gates = {}, uint8_t variant = 255);

  int addStreet(const std::vector<Vec2f>& pts, float hw, float walk, MarkKind surface, bool kerb);
  void markStreet(const Street& s);
  bool streetLine(Vec2f from, Vec2f dir, float len, float hw, std::vector<Vec2f>& out);

  void frontage(int street, int side, float s0, float s1, Zone z);
  void backYard(int lot, const Obb& b, Zone z);
  void frontProps(int lot, const Obb& b, TownRole role);

  // Places: each a building and the ground that goes with it, beside a street.
  bool placeBeside(int street, int side, float s, uint8_t kind, float setback, int& lot, Obb& box);
  bool church(int street, int side, float s);
  bool school(int street, int side, float s);
  bool park(Vec2f c, Vec2f along);
  bool cemetery(Vec2f c, Vec2f along);
  bool allotments(Vec2f c, Vec2f along);
  bool sportsGround(Vec2f c, Vec2f along);
  bool station(int street, int side, float s);
  bool works(int street, int side, float s);
  bool manor(int road, float s, int side);
  bool farmstead(Vec2f c, Vec2f front);
  bool grounds(int street, int side, float s, uint8_t kind);

  void settlement(Vec2f c, int road, float along, int size);
  void townCentre(Vec2f c, const std::vector<int>& roadIdx);
  void city();
  void fields();
  void farmsteads();
  void mills();
  void countryRoads();
  void level();
  void finish();
};

// ---------------------------------------------------------------------------
// The catalogue
// ---------------------------------------------------------------------------
void Towns::setupPieces() {
  const auto& tp = townPieces();
  for (size_t i = 0; i < tp.size(); ++i)
    if (tp[i].weight > 0)
      pieces_.push_back({static_cast<uint8_t>(Map::kTownLot + i), tp[i].w, tp[i].h, tp[i].styles, tp[i].role, tp[i].weight});
  // The buildings of 9.8 and before, as their regions use them (their fronts face +Y too).
  using R = TownRole;
  constexpr uint8_t Wst = kStyleWest, E = kStyleEast, T = kStyleTimber, S = kStyleSouth, P = kStyleTropical, C = kStyleCity;
  const Piece legacy[] = {
      {0, 2, 2, Wst, R::Cottage, 6},       {2, 2, 2, Wst | C, R::TownHouse, 5}, {3, 3, 3, Wst, R::Church, 6},
      {6, 2, 2, Wst | E | T, R::Farm, 8},  {7, 1, 1, Wst | E | T | S, R::Farm, 6}, {8, 2, 2, E | T, R::Cottage, 10},
      {9, 3, 2, Wst | E | C, R::Industry, 6}, {13, 3, 2, Wst | E, R::Farmhouse, 6}, {14, 3, 2, Wst | E | T, R::School, 6},
      {15, 2, 2, Wst, R::Cottage, 8},      {16, 2, 2, Wst, R::Cottage, 6},       {17, 2, 2, Wst | C, R::Shop, 6},
      {18, 2, 2, C | Wst, R::TownHouse, 5}, {19, 3, 2, Wst | E | C, R::Industry, 5}, {20, 3, 2, Wst | E, R::Public, 6},
      {21, 3, 2, Wst | C, R::TownHouse, 5}, {22, 3, 2, Wst | E, R::Estate, 6},  {23, 3, 3, Wst | E | C, R::Public, 3},
      {24, 3, 3, E | T, R::Church, 8},     {25, 1, 1, E | Wst, R::Farm, 4},      {26, 1, 1, Wst, R::Farm, 3},
      {27, 2, 2, S, R::Shop, 8},           {28, 3, 3, S, R::Estate, 8},          {29, 2, 2, P, R::Cottage, 12},
      {5, 2, 2, S, R::Cottage, 12},        {1, 2, 2, C, R::Ruin, 6},             {4, 2, 2, C, R::Ruin, 8},
  };
  for (const Piece& p : legacy) pieces_.push_back(p);
}

const Piece* Towns::pick(TownRole role, int maxW, int maxH) {
  int total = 0;
  for (const Piece& p : pieces_)
    if (p.role == role && (p.styles & style_) && p.w <= maxW && p.h <= maxH) total += p.weight;
  if (total <= 0) return nullptr;
  int r = static_cast<int>(rng_.below(static_cast<uint32_t>(total)));
  for (const Piece& p : pieces_) {
    if (p.role != role || !(p.styles & style_) || p.w > maxW || p.h > maxH) continue;
    if ((r -= p.weight) < 0) return &p;
  }
  return nullptr;
}

int Towns::kindOf(const char* id) const {
  const int i = townPieceIndex(id);
  if (i < 0 || !(townPieces()[static_cast<size_t>(i)].styles & style_)) return -1;
  return Map::kTownLot + i;
}

const Piece* Towns::pickZone(Zone z, int maxW) {
  using R = TownRole;
  static const Mix core[] = {{R::Shop, 42}, {R::Terrace, 26}, {R::TownHouse, 26}, {R::Public, 6}};
  static const Mix inner[] = {{R::Terrace, 32}, {R::TownHouse, 34}, {R::Shop, 14}, {R::Cottage, 14}, {R::Public, 6}};
  static const Mix outer[] = {{R::Cottage, 60}, {R::TownHouse, 14}, {R::Farmhouse, 10}, {R::Shop, 6}, {R::Industry, 10}};
  static const Mix village[] = {{R::Cottage, 56}, {R::Farmhouse, 18}, {R::Shop, 10}, {R::Terrace, 8}, {R::Farm, 8}};
  static const Mix hamlet[] = {{R::Cottage, 50}, {R::Farmhouse, 28}, {R::Farm, 22}};
  static const Mix cityMix[] = {{R::TownHouse, 34}, {R::Terrace, 24}, {R::Ruin, 30}, {R::Public, 8}, {R::Shop, 4}};
  const Mix* mix = core;
  size_t n = 4;
  switch (z) {
    case kCore: mix = core, n = std::size(core); break;
    case kInner: mix = inner, n = std::size(inner); break;
    case kOuter: mix = outer, n = std::size(outer); break;
    case kVillage: mix = village, n = std::size(village); break;
    case kHamlet: mix = hamlet, n = std::size(hamlet); break;
    case kCity: mix = cityMix, n = std::size(cityMix); break;
  }
  int total = 0;
  for (size_t i = 0; i < n; ++i) total += mix[i].weight;
  int r = static_cast<int>(rng_.below(static_cast<uint32_t>(total)));
  size_t chosen = 0;
  for (size_t i = 0; i < n; ++i)
    if ((r -= mix[i].weight) < 0) {
      chosen = i;
      break;
    }
  // That role, or the next ones in the list when this region has none of it.
  for (size_t k = 0; k < n; ++k)
    if (const Piece* p = pick(mix[(chosen + k) % n].role, maxW, 3)) return p;
  return pick(TownRole::Cottage, maxW, 3);
}

// ---------------------------------------------------------------------------
// Geometry on the map
// ---------------------------------------------------------------------------
bool Towns::clearOfStreets(const Obb& b, float margin) const {
  // The corners, the middle of each side and the centre: none on a street or its pavement.
  const Vec2f pts[9] = {b.c,
                        b.c + b.ax * b.hw + b.ay * b.hh, b.c + b.ax * b.hw - b.ay * b.hh,
                        b.c - b.ax * b.hw + b.ay * b.hh, b.c - b.ax * b.hw - b.ay * b.hh,
                        b.c + b.ax * b.hw, b.c - b.ax * b.hw, b.c + b.ay * b.hh, b.c - b.ay * b.hh};
  for (const Street& s : streets_)
    for (const Vec2f& p : pts)
      if (s.path.dist(p) < s.hw + s.walk + margin) return false;
  return true;
}

Obb Towns::obbOf(uint8_t w, uint8_t h, Vec2f c, Vec2f front) const {
  // The building's own +Y is its front; its +X runs along the street.
  const Vec2f ay = front, ax = {front.y, -front.x};
  return {c, ax, ay, w * 0.5f, h * 0.5f};
}

bool Towns::areaFree(const Obb& b, bool allowYard) const {
  const float r = std::sqrt(b.hw * b.hw + b.hh * b.hh) + 1;
  for (int y = static_cast<int>(b.c.y - r); y <= static_cast<int>(b.c.y + r); ++y)
    for (int x = static_cast<int>(b.c.x - r); x <= static_cast<int>(b.c.x + r); ++x) {
      const Vec2f d = Vec2f{x + 0.5f, y + 0.5f} - b.c;
      if (std::abs(dot(d, b.ax)) > b.hw || std::abs(dot(d, b.ay)) > b.hh) continue;
      if (!freeTile(x, y, allowYard)) return false;
    }
  return true;
}

void Towns::claim(const Obb& b, uint8_t what, bool overwrite) {
  const float r = std::sqrt(b.hw * b.hw + b.hh * b.hh) + 1;
  for (int y = static_cast<int>(b.c.y - r); y <= static_cast<int>(b.c.y + r); ++y)
    for (int x = static_cast<int>(b.c.x - r); x <= static_cast<int>(b.c.x + r); ++x) {
      if (!in(x, y)) continue;
      const Vec2f d = Vec2f{x + 0.5f, y + 0.5f} - b.c;
      if (std::abs(dot(d, b.ax)) > b.hw || std::abs(dot(d, b.ay)) > b.hh) continue;
      uint8_t& o = occ_[at(x, y)];
      if (o == 0 || (overwrite && o != 1 && o != 2)) o = what;
    }
}

int Towns::place(uint8_t kind, Vec2f c, Vec2f front, float gap, bool overYards) {
  const Vec2i fp = Map::lotFootprint(kind);
  const Obb b = obbOf(static_cast<uint8_t>(fp.x), static_cast<uint8_t>(fp.y), c, front);
  if (b.c.x < 3 || b.c.y < 3 || b.c.x > W - 3 || b.c.y > H - 3) return -1;
  // Never over another building (with `gap` to spare)...
  const int gx0 = std::max(0, static_cast<int>(c.x - 6) / 8), gy0 = std::max(0, static_cast<int>(c.y - 6) / 8);
  const int gx1 = std::min((W - 1) / 8, static_cast<int>(c.x + 6) / 8), gy1 = std::min((H - 1) / 8, static_cast<int>(c.y + 6) / 8);
  const int gw = (W + 7) / 8;
  for (int gy = gy0; gy <= gy1; ++gy)
    for (int gx = gx0; gx <= gx1; ++gx)
      for (int o : obbGrid_[static_cast<size_t>(gy) * gw + gx])
        if (obbs_[static_cast<size_t>(o)].overlaps(b, gap)) return -1;
  // ...nor on a street or its pavement...
  if (!clearOfStreets(b, -0.03f)) return -1;
  // ...and its tiles (as the simulation will lay them) free, dry and not too steep.
  const float yawRad = std::atan2(front.x, -front.y);
  const int yaw = static_cast<int>(std::lround(yawRad / (2 * kPi) * ANGLE_FULL)) & ANGLE_MASK;
  const Vec2i lc{static_cast<int>(std::lround(c.x * LEPTONS_PER_TILE)), static_cast<int>(std::lround(c.y * LEPTONS_PER_TILE))};
  std::vector<Vec2i> tiles;
  Map::rotatedFootprint(lc, fp.x, fp.y, static_cast<uint16_t>(yaw), tiles);
  if (tiles.empty()) return -1;
  for (const Vec2i& t : tiles) {
    if (!freeTile(t.x, t.y, overYards)) return -1;
    const TileInfo& ti = m_.info(t.x, t.y);
    if (ti.slope > 22 || ti.waterDepth > -12) return -1;
  }
  Map::Lot l;
  l.tx = lc.x >> LEPTON_SHIFT;
  l.ty = lc.y >> LEPTON_SHIFT;
  l.x = lc.x;
  l.y = lc.y;
  l.yaw = static_cast<int16_t>(yaw);
  l.kind = kind;
  m_.lots.push_back(l);
  for (const Vec2i& t : tiles) occ_[at(t.x, t.y)] = 1;
  const int idx = static_cast<int>(obbs_.size());
  obbs_.push_back(b);
  for (int gy = std::max(0, static_cast<int>(c.y - 4) / 8); gy <= std::min((H - 1) / 8, static_cast<int>(c.y + 4) / 8); ++gy)
    for (int gx = std::max(0, static_cast<int>(c.x - 4) / 8); gx <= std::min((W - 1) / 8, static_cast<int>(c.x + 4) / 8); ++gx)
      obbGrid_[static_cast<size_t>(gy) * gw + gx].push_back(idx);
  // Nothing growing through the roof.
  std::erase_if(m_.props(), [&](const Prop& p) {
    const Vec2f d = Vec2f{p.x / 256.0f, p.y / 256.0f} - b.c;
    return std::abs(dot(d, b.ax)) < b.hw + 0.4f && std::abs(dot(d, b.ay)) < b.hh + 0.4f;
  });
  ++lotsMade_;
  return static_cast<int>(m_.lots.size()) - 1;
}

void Towns::prop(PropKind k, Vec2f p, float yaw, int variant) {
  const int tx = static_cast<int>(p.x), ty = static_cast<int>(p.y);
  if (!in(tx, ty) || occ_[at(tx, ty)] == 1 || m_.info(tx, ty).waterDepth > -8) return;
  Prop pr;
  pr.kind = k;
  pr.variant = static_cast<uint8_t>(variant >= 0 ? variant : static_cast<int>(rng_.below(4)));
  pr.x = static_cast<int32_t>(p.x * 256.0f);
  pr.y = static_cast<int32_t>(p.y * 256.0f);
  if (yaw > -0.5f) pr.yaw = static_cast<int16_t>(static_cast<int>(std::lround(yaw / (2 * kPi) * ANGLE_FULL)) & ANGLE_MASK);
  props_.push_back(pr);
}

// One line prop per tile from a to b, each turned along the line.
void Towns::barrier(PropKind k, std::vector<Vec2f> pts, bool closed, std::vector<Vec2f> gates, uint8_t variant) {
  Barrier b;
  b.kind = k;
  b.variant = variant;
  b.closed = closed;
  b.pts = std::move(pts);
  b.gates = std::move(gates);
  m_.addBarrier(std::move(b));
}

void Towns::propLine(PropKind k, Vec2f a, Vec2f b, int skipEvery, int variants) {
  if (propIsBarrier(k)) {  // 9.28b: laid as one run, its pieces fitted to it
    barrier(k, {a, b});
    return;
  }
  const Vec2f d = b - a;
  const float len = d.length();
  if (len < 0.5f) return;
  const Vec2f u = d / len;
  const float yaw = std::atan2(u.y, u.x);
  const int n = std::max(1, static_cast<int>(std::lround(len)));
  for (int i = 0; i < n; ++i) {
    if (skipEvery && i % skipEvery == skipEvery - 1) continue;
    const Vec2f p = a + u * ((i + 0.5f) * len / n);
    prop(k, p, yaw, variants ? static_cast<int>(rng_.below(static_cast<uint32_t>(variants))) : -1);
  }
}

void Towns::rectMark(std::vector<GroundMark>& to, MarkKind k, const Obb& b, float dirRad) {
  // No lawns in the desert: beaten earth for pitches and grounds, dry stubble for grazing.
  if (desert_ && k == MarkKind::Mown) k = MarkKind::Dirt;
  if (desert_ && k == MarkKind::Pasture) k = MarkKind::Stubble;
  GroundMark g;
  g.kind = k;
  g.area = true;
  float d = std::fmod(dirRad, kPi);
  if (d < 0) d += kPi;
  g.dir = static_cast<uint8_t>(std::clamp(static_cast<int>(d / kPi * 255.0f), 0, 255));
  g.pts = {b.c - b.ax * b.hw - b.ay * b.hh, b.c + b.ax * b.hw - b.ay * b.hh, b.c + b.ax * b.hw + b.ay * b.hh,
           b.c - b.ax * b.hw + b.ay * b.hh};
  to.push_back(std::move(g));
}

void Towns::lineMark(std::vector<GroundMark>& to, MarkKind k, const std::vector<Vec2f>& pts, float hw) {
  if (pts.size() < 2) return;
  GroundMark g;
  g.kind = k;
  g.halfWidth = hw;
  g.pts = pts;
  to.push_back(std::move(g));
}

// A fence (or wall, or hedge) round a rectangle; `gapSide` (0 front, 1 back, 2 +x, 3 -x) gets a way in: a gate
// (a gap between piers in a wall). One closed run, so its corners meet.
void Towns::fenceAround(const Obb& b, PropKind k, int gapSide) {
  const Vec2f c[4] = {b.c - b.ax * b.hw + b.ay * b.hh, b.c + b.ax * b.hw + b.ay * b.hh, b.c + b.ax * b.hw - b.ay * b.hh,
                      b.c - b.ax * b.hw - b.ay * b.hh};
  // front (+Y) c0-c1, +X side c1-c2, back c2-c3, -X side c3-c0
  const int sideOf[4] = {0, 2, 1, 3};
  std::vector<Vec2f> gates;
  for (int e = 0; e < 4; ++e)
    if (sideOf[e] == gapSide) gates.push_back((c[e] + c[(e + 1) % 4]) * 0.5f);
  barrier(k, {c[0], c[1], c[2], c[3]}, true, gates);
}

// ---------------------------------------------------------------------------
// Streets
// ---------------------------------------------------------------------------
int Towns::addStreet(const std::vector<Vec2f>& pts, float hw, float walk, MarkKind surface, bool kerb) {
  Street s;
  s.path.pts = pts;
  s.path.finish();
  s.hw = hw;
  s.walk = walk;
  s.surface = surface;
  s.kerb = kerb;
  streets_.push_back(s);
  markStreet(streets_.back());
  return static_cast<int>(streets_.size()) - 1;
}

void Towns::markStreet(const Street& s) {
  // The carriageway on top of the pavement band, the kerbs along its edges; the road layer under the lot, so it
  // is a road to the men and machines on it too.
  // (Its marks are made at the end, when every street is known: see finishMarks.)
  const float reach = s.hw + s.walk;
  const float L = s.path.length();
  for (float a = 0; a <= L; a += 0.35f) {
    const Vec2f p = s.path.at(a);
    for (int y = static_cast<int>(p.y - reach - 1); y <= static_cast<int>(p.y + reach + 1); ++y)
      for (int x = static_cast<int>(p.x - reach - 1); x <= static_cast<int>(p.x + reach + 1); ++x) {
        if (!in(x, y)) continue;
        const float d = (Vec2f{x + 0.5f, y + 0.5f} - p).length();
        if (d <= std::max(reach + 0.15f, s.hw + 0.5f) && occ_[at(x, y)] != 1) occ_[at(x, y)] = 2;
        if (d <= s.hw + 0.5f && occ_[at(x, y)] != 1 && m_.info(x, y).waterDepth < -6 && !bridgeBlock_[at(x, y)]) {
          // The road layer under the carriageway (the pavement is a road to men anyway): never under a house front.
          for (int q = 0; q < 4; ++q) {
            uint8_t* w = m_.splat(x * SPLAT_PER_TILE + (q & 1), y * SPLAT_PER_TILE + (q >> 1));
            const float sx = x + ((q & 1) + 0.5f) / SPLAT_PER_TILE, sy = y + ((q >> 1) + 0.5f) / SPLAT_PER_TILE;
            if ((Vec2f{sx, sy} - p).length() > s.hw + 0.1f) continue;
            for (int l = 0; l < LAYER_COUNT; ++l) w[l] = l == static_cast<int>(Layer::Road) ? 255 : 0;
          }
        }
      }
  }
  // Nothing growing in the street.
  std::erase_if(m_.props(), [&](const Prop& p) {
    const Vec2f q{p.x / 256.0f, p.y / 256.0f};
    if (q.x < 0 || q.y < 0) return false;
    return s.path.dist(q) < reach + 0.35f;
  });
}

// A street from `from` along `dir`, bending a little, as far as it can go on open, dry ground (at most `len`).
bool Towns::streetLine(Vec2f from, Vec2f dir, float len, float hw, std::vector<Vec2f>& out) {
  out.clear();
  out.push_back(from);
  Vec2f p = from, d = norm(dir);
  const float bend = rf(-0.05f, 0.05f);
  for (float a = 1.0f; a <= len; a += 1.0f) {
    const float c = std::cos(bend), s = std::sin(bend);
    d = norm({d.x * c - d.y * s, d.x * s + d.y * c});
    const Vec2f q = p + d;
    const int tx = static_cast<int>(q.x), ty = static_cast<int>(q.y);
    bool ok = in(tx, ty) && !in_.bad[at(tx, ty)] && occ_[at(tx, ty)] != 1 && m_.info(tx, ty).slope <= 22;
    // Not into another street, past its start.
    if (ok && a > 2.5f)
      for (const Street& st : streets_)
        if (st.path.dist(q) < st.hw + st.walk + hw + 0.6f) ok = false;
    if (!ok) break;
    p = q;
    if (static_cast<int>(a) % 3 == 0) out.push_back(p);
  }
  if ((p - out.back()).length() > 0.3f) out.push_back(p);
  float total = 0;
  for (size_t i = 1; i < out.size(); ++i) total += (out[i] - out[i - 1]).length();
  return total >= 4.0f;
}

// ---------------------------------------------------------------------------
// Houses along a street
// ---------------------------------------------------------------------------
void Towns::frontage(int si, int side, float s0, float s1, Zone z) {
  const bool terraced = (z == kCore || z == kInner || z == kCity) && !tropical_ && !(style_ & (kStyleTimber | kStyleSouth));
  float s = s0;
  int misses = 0;
  while (s < s1 && misses < 40) {
    const Street& st = streets_[static_cast<size_t>(si)];
    const Piece* pc = pickZone(z, std::max(1, static_cast<int>(s1 - s)));
    if (!pc) break;
    const float w = pc->w;
    const float mid = s + w * 0.5f;
    if (mid > st.path.length()) break;
    const Vec2f t = st.path.tangent(mid);
    const Vec2f n = perp(t) * static_cast<float>(side);  // from the street out to this side
    const bool detached = !terraced || pc->role == TownRole::Cottage || pc->role == TownRole::Farmhouse ||
                          pc->role == TownRole::Farm || pc->role == TownRole::Industry;
    const float setback = detached ? (z == kHamlet || z == kVillage ? rf(0.5f, 1.6f) : rf(0.2f, 0.9f)) : 0.08f;
    const float edge = st.hw + st.walk + setback;
    int lot = -1;
    // Wall to wall: a nudge along the street when the last house's wall and this one's round to the same tile.
    for (float nudge : {0.0f, 0.12f, 0.25f, 0.4f}) {
      const float m2 = mid + nudge;
      if (m2 > st.path.length()) break;
      const Vec2f c = st.path.at(m2) + n * (edge + pc->h * 0.5f);
      lot = place(pc->kind, c, n * -1.0f, detached ? 0.4f : -0.04f);
      if (lot >= 0) {
        s += nudge;
        break;
      }
      if (detached) break;
    }
    if (lot < 0) {
      // A smaller one, a step on.
      s += 0.5f;
      ++misses;
      continue;
    }
    misses = 0;
    const Obb b = obbs_.back();
    backYard(lot, b, z);
    frontProps(lot, b, pc->role);
    s += w + (detached ? rf(0.4f, z == kHamlet ? 2.8f : 1.3f) : 0.0f);
  }
}

void Towns::backYard(int lot, const Obb& b, Zone z) {
  (void)lot;
  const bool town = z == kCore || z == kInner || z == kCity;
  const float depth = town ? rf(1.0f, 2.2f) : rf(2.0f, 4.5f);
  const float wide = b.hw + (town ? 0.0f : rf(0.0f, 1.0f));
  Obb y{b.c - b.ay * (b.hh + depth * 0.5f), b.ax, b.ay, wide, depth * 0.5f};
  if (!areaFree(y)) {
    y.hh = depth * 0.25f;
    y.c = b.c - b.ay * (b.hh + y.hh);
    if (!areaFree(y)) return;
  }
  claim(y, 3);
  // The ground: a paved or earth yard in town, a garden or a farmyard outside.
  const int r = static_cast<int>(rng_.below(100));
  const float dirRad = std::atan2(b.ax.y, b.ax.x);
  if (tropical_) rectMark(yardMarks_, r < 50 ? MarkKind::Trodden : MarkKind::Garden, y, dirRad);
  else if (desert_) rectMark(yardMarks_, r < 60 ? MarkKind::Gravel : MarkKind::Garden, y, dirRad);
  else if (town) rectMark(yardMarks_, r < 45 ? MarkKind::Gravel : r < 75 ? MarkKind::Trodden : MarkKind::Garden, y, dirRad);
  else rectMark(yardMarks_, r < 55 ? MarkKind::Garden : r < 80 ? MarkKind::Mown : MarkKind::Trodden, y, dirRad);
  // Its edge: walls in town and the south, hedges, fences and palings in the country.
  PropKind edge = PropKind::WoodFence;
  if (desert_) edge = PropKind::StoneWall;
  else if (tropical_) edge = PropKind::WoodFence;
  else if (town) edge = chance(60) ? PropKind::StoneWall : PropKind::WoodFence;
  else if (style_ & kStyleWest) edge = r % 3 == 0 ? PropKind::Hedge : r % 3 == 1 ? PropKind::PicketFence : PropKind::WoodFence;
  else edge = PropKind::WoodFence;
  const Vec2f back0 = y.c - y.ax * y.hw - y.ay * y.hh, back1 = y.c + y.ax * y.hw - y.ay * y.hh;
  // One run round the back and, mostly, the sides up to the house (shared with the neighbours' where they meet).
  if (!town || chance(40)) barrier(edge, {back0 + y.ay * (2 * y.hh), back0, back1, back1 + y.ay * (2 * y.hh)});
  else barrier(edge, {back0, back1});
  // Clutter.
  static const PropKind townStuff[] = {PropKind::LaundryLine, PropKind::Barrels, PropKind::Bicycle, PropKind::HandCart,
                                       PropKind::Logs, PropKind::Outhouse, PropKind::Kennel, PropKind::RoseBush};
  static const PropKind countryStuff[] = {PropKind::LaundryLine, PropKind::Logs, PropKind::Beehive, PropKind::AppleTree,
                                          PropKind::VegPatch, PropKind::ChickenCoop, PropKind::Wheelbarrow, PropKind::Outhouse,
                                          PropKind::Kennel, PropKind::FarmCart, PropKind::HandPump, PropKind::Haycock};
  static const PropKind southStuff[] = {PropKind::OliveTree, PropKind::Barrels, PropKind::LaundryLine, PropKind::HandCart,
                                        PropKind::Sacks, PropKind::Cypress};
  static const PropKind tropicStuff[] = {PropKind::Palm, PropKind::Barrels, PropKind::LaundryLine, PropKind::Sacks, PropKind::Bush};
  static const PropKind winterStuff[] = {PropKind::Logs, PropKind::Logs, PropKind::Outhouse, PropKind::FarmCart, PropKind::Kennel,
                                         PropKind::WellSweep, PropKind::Haycock};
  const PropKind* list = countryStuff;
  size_t n = std::size(countryStuff);
  if (town) list = townStuff, n = std::size(townStuff);
  if (desert_) list = southStuff, n = std::size(southStuff);
  if (tropical_) list = tropicStuff, n = std::size(tropicStuff);
  if (winter_ && !town) list = winterStuff, n = std::size(winterStuff);
  const int count = town ? ri(0, 2) : ri(1, 3);
  for (int i = 0; i < count; ++i) {
    const PropKind k = list[rng_.below(static_cast<uint32_t>(n))];
    const Vec2f p = y.c + y.ax * rf(-y.hw * 0.7f, y.hw * 0.7f) + y.ay * rf(-y.hh * 0.6f, y.hh * 0.6f);
    const bool turned = k == PropKind::LaundryLine || k == PropKind::VegPatch || k == PropKind::FarmCart || k == PropKind::HandCart;
    prop(k, p, turned ? std::atan2(b.ax.y, b.ax.x) + (chance(50) ? 0.0f : kPi * 0.5f) : -1.0f);
  }
  // 9.29: a woodpile against the back fence, a horse and cart in a farmyard, a motorbike in a town yard.
  const float along = std::atan2(y.ax.y, y.ax.x);
  if (!desert_ && !tropical_ && spotChance(y.c, 1, town ? 15 : 40))
    prop(PropKind::Woodpile, y.c - y.ay * (y.hh * 0.75f) + y.ax * (y.hw * 0.4f), along, static_cast<int>(spot(y.c, 2) % 2));
  if (!town && !desert_ && !tropical_ && spotChance(y.c, 3, 10))
    prop(PropKind::HorseCart, y.c + y.ax * (y.hw * 0.2f), along + (spot(y.c, 4) % 2 ? kPi : 0.0f), static_cast<int>(spot(y.c, 5) % 2));
  if (town && spotChance(y.c, 6, 8)) prop(PropKind::Motorbike, y.c + y.ay * (y.hh * 0.3f), along, static_cast<int>(spot(y.c, 7) % 2));
}

void Towns::frontProps(int lot, const Obb& b, TownRole role) {
  const uint8_t kind = m_.lots[static_cast<size_t>(lot)].kind;
  const char* id = Map::lotBuildingId(kind);
  const Vec2f front = b.c + b.ay * (b.hh + 0.45f);
  const float along = std::atan2(b.ax.y, b.ax.x);
  auto is = [&](const char* s) { return std::strstr(id, s) != nullptr; };
  if (is("cafe")) {
    for (float x = -b.hw + 0.6f; x < b.hw - 0.4f; x += 1.1f) prop(PropKind::CafeTable, front + b.ax * x + b.ay * 0.3f, -1, static_cast<int>(rng_.below(2)));
    prop(PropKind::Parasol, front + b.ay * 0.5f, -1, 1);
  } else if (is("grocer") || is("souk") || is("trading")) {
    prop(PropKind::Sacks, front + b.ax * (b.hw * 0.5f), along);
    prop(PropKind::Barrels, front - b.ax * (b.hw * 0.5f), -1);
  } else if (is("tavern")) {
    prop(PropKind::CafeTable, front + b.ax * 0.8f, -1, 0);
    prop(PropKind::CafeTable, front - b.ax * 0.8f, -1, 0);
    prop(PropKind::Barrels, front + b.ax * (b.hw - 0.3f), -1);
  } else if (is("garage")) {
    prop(PropKind::OilDrums, front + b.ax * (b.hw - 0.4f) + b.ay * 0.4f, -1);
  } else if (is("smithy")) {
    prop(PropKind::FarmCart, front + b.ay * 0.7f, along + kPi * 0.5f, 0);
  } else if (role == TownRole::Shop && chance(30)) {
    prop(chance(50) ? PropKind::Bicycle : PropKind::HandCart, front + b.ax * rf(-b.hw * 0.6f, b.hw * 0.6f), along);
  }
}

// ---------------------------------------------------------------------------
// Places
// ---------------------------------------------------------------------------
bool Towns::placeBeside(int si, int side, float s, uint8_t kind, float setback, int& lot, Obb& box) {
  const Street& st = streets_[static_cast<size_t>(si)];
  if (s < 0 || s > st.path.length()) return false;
  const Vec2i fp = Map::lotFootprint(kind);
  const Vec2f t = st.path.tangent(s), n = perp(t) * static_cast<float>(side);
  for (float nudge : {0.0f, 1.0f, -1.0f, 2.0f, -2.0f, 3.0f}) {
    const float sv = s + nudge;
    if (sv < 0 || sv > st.path.length()) continue;
    const Vec2f c = st.path.at(sv) + n * (st.hw + st.walk + setback + fp.y * 0.5f);
    lot = place(kind, c, n * -1.0f, 0.5f);
    if (lot >= 0) {
      box = obbs_.back();
      return true;
    }
  }
  return false;
}

// A church facing the street, its churchyard round it: graves in rows, a wall, a few dark trees.
bool Towns::church(int si, int side, float s) {
  const Piece* pc = pick(TownRole::Church, 4, 4);
  if (!pc) return false;
  int lot;
  Obb b;
  if (!placeBeside(si, side, s, pc->kind, 1.2f, lot, b)) return false;
  Obb yard{b.c - b.ay * 1.2f, b.ax, b.ay, b.hw + 2.2f, b.hh + 2.4f};
  if (!areaFree(yard, true)) yard = {b.c - b.ay * 0.6f, b.ax, b.ay, b.hw + 1.2f, b.hh + 1.4f};
  claim(yard, 3);
  rectMark(yardMarks_, MarkKind::Mown, yard, std::atan2(b.ax.y, b.ax.x));
  lineMark(yardMarks_, MarkKind::Gravel, {b.c + b.ay * b.hh, yard.c + b.ay * yard.hh}, 0.35f);
  const PropKind wall = desert_ ? PropKind::StoneWall : tropical_ ? PropKind::PicketFence : winter_ ? PropKind::WoodFence : PropKind::StoneWall;
  fenceAround(yard, wall, 0);
  if (pc->kind == Map::kTownLot + townPieceIndex("neutral_mosque")) return true;  // no graves round a mosque
  for (float gy = -yard.hh + 0.6f; gy < yard.hh - 0.4f; gy += 0.9f)
    for (float gx = -yard.hw + 0.6f; gx < yard.hw - 0.4f; gx += 0.8f) {
      const Vec2f p = yard.c + yard.ax * gx + yard.ay * gy;
      const Vec2f d = p - b.c;
      if (std::abs(dot(d, b.ax)) < b.hw + 0.5f && std::abs(dot(d, b.ay)) < b.hh + 0.6f) continue;  // the church itself
      if (std::abs(gx) < 0.6f && gy > 0) continue;  // the path to the door
      if (rng_.below(100) < 30) continue;
      const int r = static_cast<int>(rng_.below(100));
      prop(r < 55 ? PropKind::Gravestone : r < 85 ? PropKind::GraveCross : PropKind::Tomb, p, std::atan2(b.ax.y, b.ax.x),
           static_cast<int>(rng_.below(4)));
    }
  const PropKind tree = desert_ ? PropKind::Cypress : tropical_ ? PropKind::Palm : winter_ ? PropKind::SnowPine : PropKind::Cypress;
  for (int k = 0; k < 3; ++k)
    prop(tree, yard.c + yard.ax * (yard.hw - 0.5f) * (k % 2 ? 1.0f : -1.0f) - yard.ay * (yard.hh - 0.6f - k * 1.2f), -1);
  return true;
}

// A school and its playing field: a pitch with its lines and goals, railings round it.
bool Towns::school(int si, int side, float s) {
  const Piece* pc = pick(TownRole::School, 4, 3);
  if (!pc) return false;
  int lot;
  Obb b;
  if (!placeBeside(si, side, s, pc->kind, 0.8f, lot, b)) return false;
  // The field behind it, or beside it.
  for (int attempt = 0; attempt < 3; ++attempt) {
    Obb f = attempt == 0 ? Obb{b.c - b.ay * (b.hh + 3.4f), b.ax, b.ay, std::max(4.5f, b.hw + 1.0f), 3.0f}
            : attempt == 1 ? Obb{b.c + b.ax * (b.hw + 4.0f), b.ax, b.ay, 3.5f, std::max(2.8f, b.hh + 0.5f)}
                           : Obb{b.c - b.ax * (b.hw + 4.0f), b.ax, b.ay, 3.5f, std::max(2.8f, b.hh + 0.5f)};
    if (!areaFree(f)) continue;
    claim(f, 3);
    const float dirRad = std::atan2(f.ax.y, f.ax.x);
    rectMark(yardMarks_, MarkKind::Mown, f, dirRad);
    // The pitch: its touchlines, halfway line and centre, lengthways along the longer side.
    const bool longX = f.hw >= f.hh;
    const Vec2f L = longX ? f.ax : f.ay, Sx = longX ? f.ay : f.ax;
    const float hl = (longX ? f.hw : f.hh) - 0.5f, hs = (longX ? f.hh : f.hw) - 0.5f;
    const Vec2f c0 = f.c - L * hl - Sx * hs, c1 = f.c + L * hl - Sx * hs, c2 = f.c + L * hl + Sx * hs, c3 = f.c - L * hl + Sx * hs;
    lineMark(lineMarks_, MarkKind::Chalk, {c0, c1, c2, c3, c0}, 0.05f);
    lineMark(lineMarks_, MarkKind::Chalk, {f.c - Sx * hs, f.c + Sx * hs}, 0.05f);
    std::vector<Vec2f> ring;
    for (int a = 0; a <= 16; ++a) ring.push_back(f.c + L * (std::cos(a * kPi / 8) * 0.9f) + Sx * (std::sin(a * kPi / 8) * 0.9f));
    lineMark(lineMarks_, MarkKind::Chalk, ring, 0.05f);
    const float gy = std::atan2(Sx.y, Sx.x);
    prop(PropKind::Goalposts, f.c - L * (hl - 0.1f), gy, 0);
    prop(PropKind::Goalposts, f.c + L * (hl - 0.1f), gy + kPi, 0);
    fenceAround(f, desert_ ? PropKind::StoneWall : PropKind::Railing, attempt == 0 ? 0 : -1);
    prop(PropKind::Swing, b.c + b.ax * (b.hw + 1.0f) + b.ay * 0.5f, std::atan2(b.ax.y, b.ax.x));
    prop(PropKind::Flagpole, b.c + b.ay * (b.hh + 0.8f) - b.ax * (b.hw - 0.4f));
    return true;
  }
  return true;
}

// A town park: lawns, gravel walks crossing it, a bandstand, benches, trees, flowers, railings.
bool Towns::park(Vec2f c, Vec2f along) {
  const Vec2f ax = norm(along), ay = perp(ax);
  Obb p{c, ax, ay, rf(3.5f, 5.0f), rf(3.0f, 4.5f)};
  if (!areaFree(p) || !clearOfStreets(p, 0.2f)) return false;
  claim(p, 3);
  rectMark(yardMarks_, MarkKind::Mown, p, std::atan2(ax.y, ax.x));
  const Vec2f k[4] = {p.c - ax * p.hw - ay * p.hh, p.c + ax * p.hw - ay * p.hh, p.c + ax * p.hw + ay * p.hh, p.c - ax * p.hw + ay * p.hh};
  lineMark(yardMarks_, MarkKind::Gravel, {k[0], k[2]}, 0.3f);
  lineMark(yardMarks_, MarkKind::Gravel, {k[1], k[3]}, 0.3f);
  if (const Piece* b = pick(TownRole::Park, 2, 2)) place(b->kind, p.c, ay, 0.3f, true);
  for (int i = 0; i < 4; ++i) {
    const Vec2f q = p.c + (k[i] - p.c) * 0.55f;
    prop(PropKind::Bench, q, std::atan2(ay.y, ay.x) + i * kPi * 0.5f, 0);
    prop(PropKind::FlowerBed, p.c + (k[i] - p.c) * 0.3f, std::atan2(ax.y, ax.x), static_cast<int>(rng_.below(3)));
  }
  const PropKind tree = winter_ ? PropKind::SnowPine : desert_ ? PropKind::Palm : tropical_ ? PropKind::Palm : PropKind::Tree;
  for (int i = 0; i < 8; ++i) {
    const Vec2f q = p.c + ax * rf(-p.hw + 0.5f, p.hw - 0.5f) + ay * rf(-p.hh + 0.5f, p.hh - 0.5f);
    prop(i < 2 && !winter_ && !desert_ ? PropKind::Willow : tree, q);
  }
  if (chance(50)) prop(PropKind::Statue, p.c + ax * (p.hw * 0.6f), std::atan2(ay.y, ay.x), static_cast<int>(rng_.below(3)));
  fenceAround(p, desert_ ? PropKind::StoneWall : PropKind::Railing, 0);
  return true;
}

// A cemetery outside the town: walls, rows of graves, cypresses, a little chapel.
bool Towns::cemetery(Vec2f c, Vec2f along) {
  const Vec2f ax = norm(along), ay = perp(ax);
  Obb p{c, ax, ay, rf(3.5f, 5.5f), rf(3.0f, 4.5f)};
  if (!areaFree(p) || !clearOfStreets(p, 0.3f)) return false;
  claim(p, 3);
  rectMark(yardMarks_, MarkKind::Mown, p, std::atan2(ax.y, ax.x));
  lineMark(yardMarks_, MarkKind::Gravel, {p.c + ay * p.hh, p.c - ay * p.hh}, 0.3f);
  if (!desert_ && !tropical_) {
    if (const Piece* ch = pick(TownRole::Chapel, 1, 2)) place(ch->kind, p.c - ay * (p.hh - 1.2f), ay, 0.2f, true);
  }
  for (float gy = -p.hh + 0.7f; gy < p.hh - 0.5f; gy += 0.8f)
    for (float gx = -p.hw + 0.6f; gx < p.hw - 0.4f; gx += 0.7f) {
      if (std::abs(gx) < 0.6f) continue;
      if (rng_.below(100) < 18) continue;
      const int r = static_cast<int>(rng_.below(100));
      prop(r < 50 ? PropKind::Gravestone : r < 88 ? PropKind::GraveCross : PropKind::Tomb, p.c + ax * gx + ay * gy,
           std::atan2(ax.y, ax.x), static_cast<int>(rng_.below(4)));
    }
  for (int i = 0; i < 6; ++i) prop(winter_ ? PropKind::SnowPine : PropKind::Cypress, p.c + ax * ((i % 2 ? 1 : -1) * (p.hw - 0.4f)) + ay * (-p.hh + 1 + i * 1.2f));
  fenceAround(p, PropKind::StoneWall, 0);
  return true;
}

// Allotments: a patchwork of vegetable plots, sheds, water butts, a fence round them.
bool Towns::allotments(Vec2f c, Vec2f along) {
  const Vec2f ax = norm(along), ay = perp(ax);
  Obb p{c, ax, ay, rf(3.0f, 4.5f), rf(2.5f, 3.5f)};
  if (!areaFree(p) || !clearOfStreets(p, 0.2f)) return false;
  claim(p, 3);
  for (float gx = -p.hw; gx < p.hw - 0.9f; gx += 2.0f)
    for (float gy = -p.hh; gy < p.hh - 0.9f; gy += 1.6f) {
      const Obb plot{p.c + ax * (gx + 1.0f) + ay * (gy + 0.8f), ax, ay, 0.9f, 0.7f};
      rectMark(yardMarks_, chance(70) ? MarkKind::Garden : MarkKind::Mown, plot, std::atan2(ax.y, ax.x) + (chance(50) ? kPi * 0.5f : 0.0f));
      if (chance(20)) prop(PropKind::Outhouse, plot.c + ax * 0.6f, std::atan2(ax.y, ax.x));
      else if (chance(15)) prop(PropKind::Barrels, plot.c, -1, 0);
    }
  fenceAround(p, PropKind::WoodFence, 0);
  return true;
}

// A sports ground: a pitch, its stand and clubhouse along one side.
bool Towns::sportsGround(Vec2f c, Vec2f along) {
  const Vec2f ax = norm(along), ay = perp(ax);
  Obb p{c, ax, ay, 5.5f, 4.0f};
  if (!areaFree(p) || !clearOfStreets(p, 0.3f)) return false;
  claim(p, 3);
  rectMark(yardMarks_, MarkKind::Mown, p, std::atan2(ax.y, ax.x));
  const Vec2f k0 = p.c - ax * 4.6f - ay * 2.6f, k1 = p.c + ax * 4.6f - ay * 2.6f, k2 = p.c + ax * 4.6f + ay * 2.6f, k3 = p.c - ax * 4.6f + ay * 2.6f;
  lineMark(lineMarks_, MarkKind::Chalk, {k0, k1, k2, k3, k0}, 0.05f);
  lineMark(lineMarks_, MarkKind::Chalk, {p.c - ay * 2.6f, p.c + ay * 2.6f}, 0.05f);
  prop(PropKind::Goalposts, p.c - ax * 4.5f, std::atan2(ay.y, ay.x), 0);
  prop(PropKind::Goalposts, p.c + ax * 4.5f, std::atan2(ay.y, ay.x) + kPi, 0);
  if (const int k = kindOf("neutral_grandstand"); k >= 0) place(static_cast<uint8_t>(k), p.c + ay * 3.4f, ay * -1.0f, 0.1f, true);
  if (const int k = kindOf("neutral_clubhouse"); k >= 0) place(static_cast<uint8_t>(k), p.c - ay * 3.5f + ax * 3.0f, ay, 0.1f, true);
  fenceAround(p, PropKind::WoodFence, 1);
  return true;
}

// The station by its road: the building, a goods shed, the water tower, a signal box, a gravel yard.
bool Towns::station(int si, int side, float s) {
  int lot;
  Obb b;
  if (!placeBeside(si, side, s, 12, 1.0f, lot, b)) return false;
  Obb yard{b.c - b.ay * (b.hh + 2.2f), b.ax, b.ay, b.hw + 3.0f, 2.0f};
  if (areaFree(yard)) {
    claim(yard, 3);
    rectMark(yardMarks_, MarkKind::Gravel, yard, 0);
    if (const int k = kindOf("neutral_goods_shed"); k >= 0) place(static_cast<uint8_t>(k), yard.c + b.ax * (b.hw + 1.5f), b.ay, 0.2f, true);
    if (const int k = kindOf("neutral_signal_box"); k >= 0) place(static_cast<uint8_t>(k), yard.c - b.ax * (b.hw + 2.0f), b.ay, 0.2f, true);
    place(11, yard.c - b.ax * (b.hw + 0.5f) - b.ay * 0.6f, b.ay, 0.2f, true);  // the water tower
    for (int i = 0; i < 3; ++i) prop(PropKind::StreetLamp, yard.c + b.ax * (-b.hw + i * b.hw) - b.ay * 0.9f, -1, 0);
    prop(PropKind::HandCart, yard.c + b.ay * 0.4f, std::atan2(b.ax.y, b.ax.x), 1);
    prop(PropKind::Sacks, yard.c + b.ax * 1.2f + b.ay * 0.5f, -1);
  }
  return true;
}

// The works at the edge of a town: a factory hall and its chimney, a warehouse, a yard of coal and crates; or a
// sawmill, a brewery, a gasworks.
bool Towns::works(int si, int side, float s) {
  const Piece* pc = pick(TownRole::Industry, 4, 3);
  if (!pc) return false;
  int lot;
  Obb b;
  if (!placeBeside(si, side, s, pc->kind, 1.0f, lot, b)) return false;
  const char* id = Map::lotBuildingId(pc->kind);
  Obb yard{b.c - b.ay * (b.hh + 2.0f), b.ax, b.ay, b.hw + 1.0f, 1.8f};
  if (!areaFree(yard)) return true;
  claim(yard, 3);
  rectMark(yardMarks_, std::strstr(id, "sawmill") ? MarkKind::Trodden : MarkKind::Gravel, yard, 0);
  if (std::strstr(id, "factory")) {
    if (const int k = kindOf("neutral_chimney_stack"); k >= 0) place(static_cast<uint8_t>(k), yard.c + b.ax * (yard.hw - 0.6f), b.ay, 0.05f, true);
    prop(PropKind::CoalHeap, yard.c - b.ax * (yard.hw * 0.5f), -1);
    prop(PropKind::BrickStack, yard.c, -1);
  } else if (std::strstr(id, "sawmill")) {
    for (int i = 0; i < 3; ++i) prop(PropKind::TimberStack, yard.c + b.ax * (-1.5f + i * 1.5f), std::atan2(b.ax.y, b.ax.x));
    prop(PropKind::Logs, yard.c + b.ay * 0.8f, -1);
  } else {
    prop(PropKind::OilDrums, yard.c + b.ax * 0.8f, -1);
    prop(PropKind::Crates, yard.c - b.ax * 0.8f, -1);
    prop(PropKind::Barrels, yard.c, -1);
  }
  fenceAround(yard, PropKind::WoodFence, 0);
  return true;
}

// A big building in its grounds: an orphanage, a hospital.
bool Towns::grounds(int si, int side, float s, uint8_t kind) {
  int lot;
  Obb b;
  if (!placeBeside(si, side, s, kind, 2.2f, lot, b)) return false;
  Obb g{b.c - b.ay * 0.6f, b.ax, b.ay, b.hw + 1.6f, b.hh + 2.0f};
  if (!areaFree(g, true)) return true;
  claim(g, 3);
  rectMark(yardMarks_, MarkKind::Mown, g, std::atan2(b.ax.y, b.ax.x));
  lineMark(yardMarks_, MarkKind::Gravel, {b.c + b.ay * b.hh, g.c + b.ay * g.hh}, 0.4f);
  for (int i = 0; i < 4; ++i) {
    prop(PropKind::RoseBush, b.c + b.ay * (b.hh + 0.6f) + b.ax * (i < 2 ? -1.0f : 1.0f) * (1.0f + (i % 2)), -1, static_cast<int>(rng_.below(2)));
    prop(winter_ ? PropKind::SnowPine : PropKind::Tree, g.c + b.ax * ((i % 2 ? 1 : -1) * (g.hw - 0.5f)) - b.ay * (g.hh - 0.6f - (i / 2) * 1.5f));
  }
  prop(PropKind::Bench, b.c + b.ay * (b.hh + 1.2f) + b.ax * 1.5f, std::atan2(b.ax.y, b.ax.x) + kPi, 0);
  fenceAround(g, PropKind::Railing, 0);
  return true;
}

// A manor (or a château, a plantation house) at the end of its drive, with lawns, a garden, outbuildings.
bool Towns::manor(int road, float s, int side) {
  const Path& r = roads_[static_cast<size_t>(road)];
  const Piece* pc = pick(TownRole::Estate, 4, 3);
  // The big house only (not its lodge or stables).
  for (int tries = 0; tries < 6 && pc && (pc->w < 3); ++tries) pc = pick(TownRole::Estate, 4, 3);
  if (!pc || pc->w < 3) return false;
  const Vec2f t = r.tangent(s), n = perp(t) * static_cast<float>(side);
  const float driveLen = rf(8.0f, 13.0f);
  const Vec2f gate = r.at(s) + n * 2.0f;
  const Vec2f house = gate + n * (driveLen + pc->h * 0.5f);
  Obb grounds{gate + n * ((driveLen + pc->h + 3.0f) * 0.5f), Vec2f{n.y, -n.x}, n * -1.0f, pc->w * 0.5f + 4.5f, (driveLen + pc->h + 3.0f) * 0.5f};
  if (!areaFree(grounds) || !clearOfStreets(grounds, 0.5f)) return false;
  const int lot = place(pc->kind, house, n * -1.0f, 0.5f);
  if (lot < 0) return false;
  const Obb hb = obbs_.back();
  claim(grounds, 3);
  rectMark(yardMarks_, MarkKind::Mown, grounds, std::atan2(t.y, t.x));
  lineMark(yardMarks_, MarkKind::Gravel, {r.at(s) + n * 0.8f, house - n * (pc->h * 0.5f + 0.2f)}, 0.45f);
  // Poplars (cypresses in the south, palms in the tropics) along the drive.
  const PropKind avenue = desert_ ? PropKind::Cypress : tropical_ ? PropKind::Palm : winter_ ? PropKind::SnowPine : PropKind::Poplar;
  for (float a = 1.0f; a < driveLen - 0.5f; a += 1.6f)
    for (int sd = -1; sd <= 1; sd += 2) prop(avenue, gate + n * a + perp(n) * (sd * 1.1f));
  // Flower beds before the house, a garden behind with hedges, the outbuildings.
  for (int sd = -1; sd <= 1; sd += 2) prop(PropKind::FlowerBed, house - n * (pc->h * 0.5f + 1.4f) + perp(n) * (sd * 1.8f), std::atan2(t.y, t.x), 0);
  if (const int k = kindOf("neutral_gatehouse"); k >= 0) place(static_cast<uint8_t>(k), gate + n * 0.8f + perp(n) * 2.0f, n * -1.0f, 0.2f, true);
  if (const int k = kindOf("neutral_stables"); k >= 0) place(static_cast<uint8_t>(k), house + perp(n) * (hb.hw + 2.0f) + n * 0.5f, perp(n) * -1.0f, 0.3f, true);
  if (const int k = kindOf("neutral_orangery"); k >= 0) place(static_cast<uint8_t>(k), house - perp(n) * (hb.hw + 2.0f) + n * 0.5f, perp(n), 0.3f, true);
  if (const int k = kindOf("neutral_gazebo"); k >= 0) place(static_cast<uint8_t>(k), house + n * (hb.hh + 2.0f) + perp(n) * 2.5f, n * -1.0f, 0.3f, true);
  for (int i = 0; i < 6; ++i)
    prop(desert_ ? PropKind::OliveTree : tropical_ ? PropKind::Palm : PropKind::AppleTree,
         house + n * (hb.hh + 1.6f + (i / 3) * 1.4f) + perp(n) * (-2.0f + (i % 3) * 2.0f));
  fenceAround(grounds, desert_ ? PropKind::StoneWall : (style_ & kStyleWest) ? PropKind::Railing : PropKind::WoodFence, 0);
  return true;
}

// A farmstead: the farmhouse, a barn and sheds round a yard, the machines in it, a paddock.
bool Towns::farmstead(Vec2f c, Vec2f front) {
  const Piece* fh = pick(TownRole::Farmhouse, 3, 2);
  if (!fh) fh = pick(TownRole::Cottage, 2, 2);
  if (!fh) return false;
  const Vec2f ay = norm(front), ax = {ay.y, -ay.x};
  Obb yard{c - ay * 2.5f, ax, ay, 4.5f, 4.0f};
  if (!areaFree(yard) || !clearOfStreets(yard, 0.4f)) return false;
  if (place(fh->kind, c + ay * 0.5f, ay, 0.4f) < 0) return false;
  claim(yard, 3);
  rectMark(yardMarks_, tropical_ || desert_ ? MarkKind::Trodden : chance(50) ? MarkKind::Trodden : MarkKind::Gravel,
           Obb{yard.c - ay * 0.8f, ax, ay, 3.0f, 2.4f}, 0);
  // A barn across the back of the yard, sheds down the side (facing in).
  if (const Piece* barn = pick(TownRole::Farm, 4, 2)) place(barn->kind, yard.c - ay * 3.0f, ay, 0.3f, true);
  for (int sd = -1; sd <= 1; sd += 2)
    if (chance(70))
      if (const Piece* shed = pick(TownRole::Farm, 3, 1)) place(shed->kind, yard.c + ax * (sd * 3.6f) - ay * 0.6f, ax * static_cast<float>(-sd), 0.3f, true);
  // What stands about in a farmyard.
  const float ya = std::atan2(ax.y, ax.x);
  if (!tropical_ && !desert_ && chance(55)) prop(PropKind::Tractor, yard.c + ax * rf(-1.5f, 1.5f) - ay * 0.8f, ya + rf(-0.6f, 0.6f), static_cast<int>(rng_.below(3)));
  else prop(PropKind::FarmCart, yard.c - ay * 0.8f, ya + rf(-0.6f, 0.6f), static_cast<int>(rng_.below(3)));
  if (!tropical_ && chance(50)) prop(chance(50) ? PropKind::Plough : PropKind::Harrow, yard.c + ax * 2.0f - ay * 2.0f, ya, static_cast<int>(rng_.below(2)));
  if (!desert_ && !tropical_) {
    prop(chance(50) ? PropKind::HayBales : PropKind::Haystack, yard.c - ax * 2.4f - ay * 1.8f, ya);
    prop(PropKind::MilkChurns, c + ay * 1.6f + ax * 1.6f, ya, static_cast<int>(rng_.below(2)));
    if (chance(60)) prop(PropKind::ChickenCoop, yard.c + ax * 2.6f, ya + kPi * 0.5f);
    if (chance(40)) prop(PropKind::HayWagon, yard.c - ax * 1.0f - ay * 2.2f, ya, static_cast<int>(rng_.below(2)));
  }
  prop(PropKind::Trough, yard.c + ax * 0.5f + ay * 1.0f, ya, static_cast<int>(rng_.below(2)));
  // The paddock beside the yard.
  Obb pad{yard.c + ax * (yard.hw + 2.6f), ax, ay, 2.4f, 3.0f};
  if (areaFree(pad) && clearOfStreets(pad, 0.3f)) {
    claim(pad, 3);
    rectMark(fieldMarks_, MarkKind::Pasture, pad, 0);
    fenceAround(pad, desert_ ? PropKind::StoneWall : PropKind::WoodFence, 2);
  }
  return true;
}

// ---------------------------------------------------------------------------
// Settlements
// ---------------------------------------------------------------------------
// A village (size 0 hamlet, 1 village, 2 big village, 3 town) along road `road` around `c`.
void Towns::settlement(Vec2f c, int road, float along, int size) {
  const Path& r = roads_[static_cast<size_t>(road)];
  const float reach = size == 0 ? rf(5, 7) : size == 1 ? rf(9, 13) : size == 2 ? rf(13, 17) : rf(18, 24);
  const float s0 = std::max(0.0f, along - reach), s1 = std::min(r.length(), along + reach);
  // The main street: the road through the settlement. In a town it gets pavements and kerbs and is paved; in a
  // village it is the road as it runs (its country dressing), with a narrow pavement in the bigger western ones.
  // (Only the dry stretch round the middle: a street ends at the river, the crossing is the road's.)
  float lo = along, hi = along;
  auto dryAt = [&](float a) {
    const Vec2f p = r.at(a);
    const int tx = static_cast<int>(p.x), ty = static_cast<int>(p.y);
    return in(tx, ty) && m_.info(tx, ty).waterDepth < -8 && !bridgeBlock_[at(tx, ty)];
  };
  if (!dryAt(along)) return;
  while (lo - 1.0f >= s0 && dryAt(lo - 1.0f)) lo -= 1.0f;
  while (hi + 1.0f <= s1 && dryAt(hi + 1.0f)) hi += 1.0f;
  std::vector<Vec2f> main;
  for (float a = lo; a <= hi; a += 1.0f) main.push_back(r.at(a));
  if (main.size() < 4) return;
  const bool town = size >= 3;
  const bool westish = (style_ & (kStyleWest | kStyleEast | kStyleCity)) != 0;
  MarkKind surface = desert_ || tropical_ ? MarkKind::Dirt : (style_ & kStyleTimber) ? MarkKind::Dirt : MarkKind::Asphalt;
  if (town && westish) surface = MarkKind::Cobbles;
  const float walk = town && westish ? 0.55f : size == 2 && (style_ & kStyleWest) ? 0.35f : 0.0f;
  const int mainIdx = addStreet(main, 0.95f, walk, surface, walk > 0);
  streets_[static_cast<size_t>(mainIdx)].country = !town;
  centres_.push_back({static_cast<int>(c.x), static_cast<int>(c.y)});
  const Zone mainZone = town ? kCore : size == 0 ? kHamlet : kVillage;
  const float L = streets_[static_cast<size_t>(mainIdx)].path.length();
  const float mid = along - lo;
  // Side streets off the main street.
  std::vector<int> sides;
  const int nSide = size == 0 ? ri(0, 1) : size == 1 ? ri(2, 3) : size == 2 ? ri(3, 5) : ri(6, 9);
  for (int k = 0; k < nSide; ++k) {
    const float sv = std::clamp(mid + rf(-reach * 0.75f, reach * 0.75f), 2.0f, L - 2.0f);
    const int sd = chance(50) ? 1 : -1;
    const Vec2f t = streets_[static_cast<size_t>(mainIdx)].path.tangent(sv);
    Vec2f dir = perp(t) * static_cast<float>(sd);
    const float ang = rf(-0.35f, 0.35f);
    dir = {dir.x * std::cos(ang) - dir.y * std::sin(ang), dir.x * std::sin(ang) + dir.y * std::cos(ang)};
    const Street& ms = streets_[static_cast<size_t>(mainIdx)];
    const Vec2f start = ms.path.at(sv) + perp(t) * (sd * (ms.hw + ms.walk * 0.5f));
    std::vector<Vec2f> pts;
    const float len = town ? rf(10, 18) : rf(6, 12);
    const float hw = town ? 0.55f : 0.45f;
    if (!streetLine(start, dir, len, hw, pts)) continue;
    const MarkKind ss = desert_ || tropical_ || (style_ & kStyleTimber) ? MarkKind::Dirt
                        : town ? (chance(70) ? MarkKind::Cobbles : MarkKind::Asphalt)
                               : (chance(60) ? MarkKind::Gravel : MarkKind::Dirt);
    const bool paved = ss == MarkKind::Cobbles || ss == MarkKind::Asphalt;
    sides.push_back(addStreet(pts, hw, town && paved ? 0.32f : 0.0f, ss, town && paved));
  }
  // The town's places first (they need the room), then the houses along every street.
  if (town) {
    if (!sides.empty()) school(sides[0], chance(50) ? 1 : -1, rf(3, 6));
    if (sides.size() > 1) church(sides[1], chance(50) ? 1 : -1, rf(2, 5));
    if (sides.size() > 2) {
      const int g = pick(TownRole::Hospital, 4, 3) ? pick(TownRole::Hospital, 4, 3)->kind : 0;
      if (g) grounds(sides[2], chance(50) ? 1 : -1, rf(4, 7), static_cast<uint8_t>(g));
    }
    if (sides.size() > 3) works(sides[3], chance(50) ? 1 : -1, rf(5, 9));
  } else if (size >= 1) {
    // A village church on its own lane, its churchyard round it.
    if (!sides.empty()) church(sides[0], chance(50) ? 1 : -1, rf(2, 4));
    else church(mainIdx, chance(50) ? 1 : -1, mid + rf(-2, 2));
  }
  // A few public buildings on the main street of a town (police, post, the inn).
  if (town)
    for (int k = 0; k < 3; ++k) {
      const Piece* pb = pick(TownRole::Public, 3, 3);
      if (pb) {
        int lot;
        Obb b;
        placeBeside(mainIdx, chance(50) ? 1 : -1, mid + rf(-reach * 0.6f, reach * 0.6f), pb->kind, 0.05f, lot, b);
      }
    }
  if (size >= 1 && !town && chance(70)) {  // the village inn or store
    const Piece* pb = chance(50) ? pick(TownRole::Public, 3, 2) : pick(TownRole::Shop, 2, 2);
    if (pb) {
      int lot;
      Obb b;
      if (placeBeside(mainIdx, chance(50) ? 1 : -1, mid + rf(-3, 3), pb->kind, 0.4f, lot, b)) frontProps(lot, b, pb->role);
    }
  }
  // Houses: the main street from the middle out (the middle the densest), then the side streets.
  for (int sd = -1; sd <= 1; sd += 2) {
    if (town) {
      frontage(mainIdx, sd, std::max(0.0f, mid - reach * 0.45f), std::min(L, mid + reach * 0.45f), kCore);
      frontage(mainIdx, sd, 0.0f, std::max(0.0f, mid - reach * 0.45f), kInner);
      frontage(mainIdx, sd, std::min(L, mid + reach * 0.45f), L, kInner);
    } else {
      frontage(mainIdx, sd, 0.0f, L, mainZone);
    }
  }
  for (int si : sides)
    for (int sd = -1; sd <= 1; sd += 2) {
      const float sl = streets_[static_cast<size_t>(si)].path.length();
      frontage(si, sd, 1.2f, town ? sl * 0.6f : sl, town ? kInner : mainZone);
      if (town) frontage(si, sd, sl * 0.6f, sl, kOuter);
    }
  // Lamps along the paved streets, a pump or a well in a village, a sign at each end of the street.
  for (size_t k = static_cast<size_t>(mainIdx); k < streets_.size(); ++k) {
    const Street& st = streets_[k];
    if (st.walk <= 0) continue;
    for (float a = 1.5f; a < st.path.length() - 1.0f; a += 5.5f) {
      const Vec2f p = st.path.at(a), t = st.path.tangent(a);
      const int sd = (static_cast<int>(a / 5.5f) % 2) ? 1 : -1;
      prop(PropKind::StreetLamp, p + perp(t) * (sd * (st.hw + st.walk - 0.15f)), std::atan2(t.y, t.x) + (sd > 0 ? kPi * 0.5f : -kPi * 0.5f),
           town ? 1 : 0);
    }
    // 9.29: cars, vans and the odd lorry or bus parked at the kerb, between the lamps, facing the way the traffic goes.
    if (desert_ || tropical_) continue;
    for (float a = 4.25f; a < st.path.length() - 2.0f; a += 5.5f) {
      const Vec2f p = st.path.at(a), t = st.path.tangent(a);
      const uint32_t roll = spot(p, 11) % 100;
      const int sd = spot(p, 12) % 2 ? 1 : -1;
      const float yaw = std::atan2(t.y, t.x) + (sd > 0 ? 0.0f : kPi);
      const Vec2f q = p + perp(t) * (sd * std::max(0.3f, st.hw - 0.24f));
      const int v = static_cast<int>(spot(p, 13) % 4);
      if (town) {
        if (roll < 22) prop(PropKind::Car, q, yaw, v);
        else if (roll < 28) prop(PropKind::Van, q, yaw, v % 2);
        else if (roll < 30) prop(PropKind::Lorry, q, yaw, v % 2);
        else if (roll < 31 && st.hw > 0.9f) prop(PropKind::Bus, q, yaw, v % 2);
      } else if (roll < 8) {
        prop(roll < 5 ? PropKind::HorseCart : PropKind::Car, q, yaw, roll < 5 ? v % 2 : v);
      }
    }
  }
  if (!desert_ && !tropical_)
    for (int e = 0; e < 2; ++e) {
      const float a = e == 0 ? 0.6f : L - 0.6f;
      const Street& ms = streets_[static_cast<size_t>(mainIdx)];
      const Vec2f t = ms.path.tangent(a);
      prop(PropKind::TownSign, ms.path.at(a) + perp(t) * (ms.hw + ms.walk + 0.4f), std::atan2(t.y, t.x) + (e ? kPi : 0.0f), 0);
    }
  if (size >= 1 && !town) {
    const Street& ms = streets_[static_cast<size_t>(mainIdx)];
    const Vec2f t = ms.path.tangent(mid);
    const Vec2f p = ms.path.at(mid) + perp(t) * ((chance(50) ? 1 : -1) * (ms.hw + 0.7f));
    if (winter_ || (style_ & kStyleTimber)) prop(PropKind::WellSweep, p, std::atan2(t.y, t.x));
    else if (!desert_ && !tropical_) prop(chance(50) ? PropKind::HandPump : PropKind::Wayside, p, std::atan2(t.y, t.x));
    // 9.29: the east's roadside cross at the end of the street; a well with a roof by a western village's green.
    const Vec2f q = ms.path.at(std::max(1.0f, mid - 6.0f)) - perp(t) * (ms.hw + 0.9f);
    if ((winter_ || (style_ & (kStyleTimber | kStyleEast))) && spotChance(q, 21, 60)) prop(PropKind::Shrine, q, std::atan2(t.y, t.x), 0);
    else if ((style_ & kStyleWest) && !desert_ && !tropical_ && spotChance(q, 22, 45)) prop(PropKind::WellHouse, q, std::atan2(t.y, t.x), 0);
  }
  // Round a town: its park, cemetery, allotments, sports ground, station; a manor near a big village or town.
  if (town) {
    const Vec2f t = streets_[static_cast<size_t>(mainIdx)].path.tangent(mid);
    const Vec2f n = perp(t);
    auto tryPlace = [&](auto&& fn) {
      for (int tries = 0; tries < 10; ++tries) {
        const float a = rf(reach * 0.3f, reach * 1.1f), b = rf(5.0f, reach * 0.9f);
        const Vec2f p = c + t * (chance(50) ? a : -a) + n * (chance(50) ? b : -b);
        if (fn(p, chance(50) ? t : n)) return true;
      }
      return false;
    };
    if (!desert_) tryPlace([&](Vec2f p, Vec2f d) { return park(p, d); });
    tryPlace([&](Vec2f p, Vec2f d) { return cemetery(p, d); });
    if (!desert_ && !tropical_) tryPlace([&](Vec2f p, Vec2f d) { return allotments(p, d); });
    if (!tropical_) tryPlace([&](Vec2f p, Vec2f d) { return sportsGround(p, d); });
    if (!tropical_ && !desert_) station(mainIdx, chance(50) ? 1 : -1, chance(50) ? std::min(L - 3.0f, mid + reach * 0.8f) : std::max(3.0f, mid - reach * 0.8f));
  } else if (size >= 1 && chance(35)) {
    for (int tries = 0; tries < 6; ++tries) {
      const float a = rf(4.0f, 9.0f), b = rf(4.0f, 8.0f);
      const Vec2f t = r.tangent(along), n = perp(t);
      if (cemetery(c + t * (chance(50) ? a : -a) + n * (chance(50) ? b : -b), t)) break;
    }
  }
  if (size >= 2 && (style_ & (kStyleWest | kStyleEast | kStyleTropical | kStyleSouth)) && chance(size >= 3 ? 70 : 40)) {
    const float a = chance(50) ? std::min(r.length() - 4.0f, along + reach + rf(6, 14)) : std::max(4.0f, along - reach - rf(6, 14));
    manor(road, a, chance(50) ? 1 : -1);
  }
}

// The market town where the two main roads cross: a square in the middle, the town hall and the church on it.
void Towns::townCentre(Vec2f c, const std::vector<int>& roadIdx) {
  const Path& r0 = roads_[static_cast<size_t>(roadIdx[0])];
  float along = 0;
  r0.dist(c, &along);
  const Vec2f t = r0.tangent(along), n = perp(t);
  // The square, before the streets are laid (so the houses stand round it).
  const float hw = rf(3.2f, 4.2f), hh = rf(3.0f, 4.0f);
  Obb sq{c, t, n, hw, hh};
  claim(sq, 2, true);
  // 9.28b: a ring of flagstones (the pavement round it), the middle cobbled or paved over everything that runs
  // into it: the streets and roads meet the square instead of crossing it, kerbs round its middle and the mouths.
  rectMark(walkMarks_, MarkKind::Flagstones, sq, 0);
  const Obb inner{c, t, n, hw - 0.55f, hh - 0.55f};
  rectMark(squareMarks_, MarkKind::Cobbles, inner, 0);
  const Vec2f k[4] = {c - t * hw - n * hh, c + t * hw - n * hh, c + t * hw + n * hh, c - t * hw + n * hh};
  for (int y = static_cast<int>(c.y - hw - hh); y <= static_cast<int>(c.y + hw + hh); ++y)
    for (int x = static_cast<int>(c.x - hw - hh); x <= static_cast<int>(c.x + hw + hh); ++x) {
      if (!in(x, y)) continue;
      const Vec2f d = Vec2f{x + 0.5f, y + 0.5f} - c;
      if (std::abs(dot(d, t)) > hw || std::abs(dot(d, n)) > hh) continue;
      for (int q = 0; q < 4; ++q) {
        uint8_t* w = m_.splat(x * SPLAT_PER_TILE + (q & 1), y * SPLAT_PER_TILE + (q >> 1));
        for (int l = 0; l < LAYER_COUNT; ++l) w[l] = l == static_cast<int>(Layer::Road) ? 255 : 0;
      }
    }
  std::erase_if(m_.props(), [&](const Prop& p) {
    const Vec2f d = Vec2f{p.x / 256.0f, p.y / 256.0f} - c;
    return std::abs(dot(d, t)) < hw + 0.5f && std::abs(dot(d, n)) < hh + 0.5f;
  });
  // What stands on it: a fountain or a monument, lamps, benches, trees, a market on one side.
  prop(chance(50) ? PropKind::Fountain : PropKind::Statue, c, std::atan2(t.y, t.x), static_cast<int>(rng_.below(3)));
  for (int i = 0; i < 4; ++i) {
    prop(PropKind::StreetLamp, c + (k[i] - c) * 0.88f, -1, 0);
    prop(PropKind::Bench, c + (k[i] - c) * 0.45f, std::atan2(t.y, t.x) + i * kPi * 0.5f, 0);
    if (!winter_) prop(desert_ ? PropKind::Palm : PropKind::Tree, c + (k[i] - c) * 0.7f);
  }
  for (float x = -hw + 1.2f; x < hw - 1.0f; x += 1.7f) prop(PropKind::MarketStall, c + t * x - n * (hh - 1.2f), std::atan2(t.y, t.x), static_cast<int>(rng_.below(4)));
  prop(PropKind::AdColumn, k[1] + (c - k[1]) * 0.1f, -1, 0);
  prop(PropKind::PostBox, k[3] + (c - k[3]) * 0.1f, -1, static_cast<int>(rng_.below(2)));
  if (style_ & (kStyleWest | kStyleCity)) prop(PropKind::Kiosk, k[2] + (c - k[2]) * 0.12f, -1, 0);
  // The town hall on one side of the square, facing it (the side the roads leave free), the church on another.
  std::vector<std::pair<Vec2f, Vec2f>> sides = {{n, t}, {n * -1.0f, t}, {t, n}, {t * -1.0f, n}};
  bool hall = false, kirk = false;
  for (const auto& [out, along] : sides)
    for (float lat : {0.0f, 2.6f, -2.6f, 4.0f, -4.0f, 5.5f, -5.5f}) {
      const float reachOut = (std::abs(dot(out, t)) > 0.5f ? hw : hh) + 1.7f + (std::abs(lat) > 3.0f ? 0.8f : 0.0f);
      const Vec2f at = c + out * reachOut + along * lat;
      if (!hall) {
        const int hallKind = desert_ && kindOf("neutral_colonial_office") >= 0 ? kindOf("neutral_colonial_office") : 23;
        if (place(static_cast<uint8_t>(hallKind), at, out * -1.0f, 0.2f) >= 0) {
          hall = true;
          break;
        }
        continue;
      }
      if (!kirk) {
        const Piece* ch = pick(TownRole::Church, 2, 4);
        if (ch && place(ch->kind, c + out * ((std::abs(dot(out, t)) > 0.5f ? hw : hh) + 0.3f + ch->h * 0.5f) + along * lat, out * -1.0f, 0.2f) >= 0) {
          kirk = true;
          break;
        }
      }
    }
  (void)roadIdx;
}

// The ruined city: a grid of streets every 12 tiles (as the ground layers have it), blocks of houses facing out on
// all four sides round their courtyards, a few blocks left as squares or burnt-out parks.
void Towns::city() {
  // The streets, as marks: asphalt with pavements and kerbs.
  for (int gy = 0; gy <= H; gy += 12) {
    const float y = static_cast<float>(gy);
    std::vector<Vec2f> pts;
    for (int x = 0; x <= W; x += 4) pts.push_back({static_cast<float>(x), y});
    const int i = addStreet(pts, 0.8f, 0.45f, MarkKind::Asphalt, true);
    streets_[static_cast<size_t>(i)].country = false;
  }
  for (int gx = 0; gx <= W; gx += 12) {
    const float x = static_cast<float>(gx);
    std::vector<Vec2f> pts;
    for (int y = 0; y <= H; y += 4) pts.push_back({x, static_cast<float>(y)});
    addStreet(pts, 0.8f, 0.45f, MarkKind::Asphalt, true);
  }
  // Each block: houses along its four sides, facing the streets.
  for (int by = 0; by + 12 <= H; by += 12)
    for (int bx = 0; bx + 12 <= W; bx += 12) {
      const Vec2f c{bx + 6.0f, by + 6.0f};
      bool homeNear = false;
      for (const Vec2i& h : in_.homes) homeNear = homeNear || (std::abs(c.x - h.x) < 16 && std::abs(c.y - h.y) < 16);
      if (homeNear) continue;
      const int r = static_cast<int>(rng_.below(100));
      if (r < 10) {  // a square
        Obb sq{c, {1, 0}, {0, 1}, 3.8f, 3.8f};
        if (areaFree(sq)) {
          claim(sq, 3);
          rectMark(walkMarks_, MarkKind::Flagstones, sq, 0);
          prop(chance(50) ? PropKind::Statue : PropKind::Fountain, c, 0, static_cast<int>(rng_.below(3)));
          for (int i = 0; i < 6; ++i) prop(PropKind::Debris, c + Vec2f{rf(-3, 3), rf(-3, 3)});
        }
        continue;
      }
      if (r < 18) {  // a burnt-out park
        Obb p{c, {1, 0}, {0, 1}, 3.8f, 3.8f};
        if (areaFree(p)) {
          claim(p, 3);
          rectMark(yardMarks_, MarkKind::Pasture, p, 0);
          for (int i = 0; i < 7; ++i) prop(chance(60) ? PropKind::DeadTree : PropKind::Tree, c + Vec2f{rf(-3.3f, 3.3f), rf(-3.3f, 3.3f)});
          fenceAround(p, PropKind::Railing, 0);
        }
        continue;
      }
      // Four street fronts: (edge line start, along, outward normal).
      struct Side {
        Vec2f a, along, out;
      } sidesB[4] = {{{bx + 1.65f, by + 1.33f}, {1, 0}, {0, -1}}, {{bx + 10.67f, by + 1.65f}, {0, 1}, {1, 0}},
                     {{bx + 10.35f, by + 10.67f}, {-1, 0}, {0, 1}}, {{bx + 1.33f, by + 10.35f}, {0, -1}, {-1, 0}}};
      for (const Side& sd : sidesB) {
        float s = 0;
        int misses = 0;
        while (s < 8.7f && misses < 12) {
          const Piece* pc = pickZone(kCity, std::max(1, static_cast<int>(8.7f - s)));
          if (!pc) break;
          const Vec2f cc = sd.a + sd.along * (s + pc->w * 0.5f) - sd.out * (pc->h * 0.5f);
          const int lot = place(pc->kind, cc, sd.out, 0.02f);
          if (lot < 0) {
            s += 0.5f;
            ++misses;
            continue;
          }
          misses = 0;
          s += pc->w;
        }
      }
      // The courtyard.
      Obb yard{c, {1, 0}, {0, 1}, 2.4f, 2.4f};
      if (areaFree(yard)) {
        claim(yard, 3);
        rectMark(yardMarks_, chance(50) ? MarkKind::Gravel : MarkKind::Trodden, yard, 0);
        for (int i = 0; i < 2; ++i) prop(chance(50) ? PropKind::Debris : PropKind::Crates, c + Vec2f{rf(-1.8f, 1.8f), rf(-1.8f, 1.8f)});
      }
    }
  // Rubble and lamps along the streets.
  for (const Street& st : streets_)
    for (float a = 2.0f; a < st.path.length(); a += 6.0f) {
      const Vec2f p = st.path.at(a), t = st.path.tangent(a);
      if (chance(60)) prop(PropKind::StreetLamp, p + perp(t) * (st.hw + st.walk - 0.15f), std::atan2(t.y, t.x) + kPi * 0.5f, 1);
      if (chance(25)) prop(PropKind::Debris, p + perp(t) * rf(-0.6f, 0.6f));
      // 9.29: a fought-over city - fallen walls in heaps, burnt-out cars, shell craters, a tram left where it stopped.
      const Vec2f q = st.path.at(a + 3.0f), tq = st.path.tangent(a + 3.0f);
      const uint32_t roll = spot(q, 31) % 100;
      const float side = (spot(q, 32) % 2 ? 1.0f : -1.0f) * std::max(0.3f, st.hw - 0.3f);
      if (roll < 14) prop(PropKind::RubblePile, q + perp(tq) * (side + (side > 0 ? 0.4f : -0.4f)), std::atan2(tq.y, tq.x), static_cast<int>(spot(q, 33) % 3));
      else if (roll < 22) prop(PropKind::Car, q + perp(tq) * side, std::atan2(tq.y, tq.x) + (spot(q, 34) % 2 ? kPi : 0.0f), 4);
      else if (roll < 27) prop(PropKind::BombCrater, q, std::atan2(tq.y, tq.x), static_cast<int>(spot(q, 35) % 2));
      else if (roll < 29 && st.hw > 1.0f) prop(PropKind::Tram, q, std::atan2(tq.y, tq.x), 0);
    }
}

// Water mills on the rivers near the villages: the wheel to the water, the door to the land.
void Towns::mills() {
  const int kind = kindOf("neutral_watermill");
  if (kind < 0 || in_.rivers.empty()) return;
  for (const Vec2i& c : centres_) {
    if (!chance(55)) continue;
    // The nearest river bank within 18 tiles of the settlement.
    for (const Polyline& rv : in_.rivers) {
      Path p;
      p.pts = rv.pts;
      p.finish();
      float along = 0;
      const float d = p.dist({c.x + 0.5f, c.y + 0.5f}, &along);
      if (d > 18.0f) continue;
      const Vec2f at = p.at(along), t = p.tangent(along);
      Vec2f toLand = norm(Vec2f{c.x + 0.5f, c.y + 0.5f} - at);
      if (dot(toLand, perp(t)) < 0) toLand = perp(t) * -1.0f;
      else toLand = perp(t);
      // Out from the river's edge: the first spot that fits, its +X (the wheel) to the water.
      for (float out = rv.halfWidth + 2.0f; out < rv.halfWidth + 6.0f; out += 0.5f) {
        const Vec2f mc = at + toLand * out;
        const Vec2f ax = toLand * -1.0f, front{-ax.y, ax.x};
        if (place(static_cast<uint8_t>(kind), mc, front, 0.5f) >= 0) {
          prop(PropKind::Logs, mc + toLand * 1.6f, -1);
          prop(PropKind::Sacks, mc + front * 1.4f, std::atan2(t.y, t.x));
          break;
        }
      }
      break;
    }
  }
}

// Farmsteads along the roads, out in the country.
void Towns::farmsteads() {
  if (roads_.empty() || urban_) return;
  const int want = std::max(1, W * H / (128 * 128)) * (desert_ ? 2 : tropical_ ? 2 : 4);
  for (int k = 0, tries = 0; k < want && tries < want * 12; ++tries) {
    const Path& r = roads_[rng_.below(static_cast<uint32_t>(roads_.size()))];
    const float a = rf(4.0f, r.length() - 4.0f);
    const Vec2f p = r.at(a), t = r.tangent(a);
    bool far = true;
    for (const Vec2i& c : centres_) far = far && (std::abs(c.x - p.x) > 18 || std::abs(c.y - p.y) > 18);
    if (!far) continue;
    const int sd = chance(50) ? 1 : -1;
    const Vec2f n = perp(t) * static_cast<float>(sd);
    // The farmhouse faces the road across its own front garden; a track leads in.
    const Vec2f c = p + n * rf(3.5f, 6.0f);
    if (farmstead(c, n * -1.0f)) {
      lineMark(roadMarks_, MarkKind::Dirt, {p + n * 1.0f, c - n * 1.2f}, 0.4f);
      centres_.push_back({static_cast<int>(c.x), static_cast<int>(c.y)});
      ++k;
    }
  }
}

// Fields: rectangles along the roads, turned with them, wherever the ground is open: ploughed, sown, stubble,
// pasture, orchards, vineyards and olive groves, hedged or walled or fenced as the region does it.
void Towns::fields() {
  if (urban_ || roads_.empty()) return;
  for (const Path& r : roads_) {
    for (int side = -1; side <= 1; side += 2) {
      float a = rf(2.0f, 8.0f);
      while (a < r.length() - 4.0f) {
        const float len = rf(7.0f, desert_ ? 12.0f : 16.0f), depth = rf(8.0f, 18.0f);
        const float sm = a + len * 0.5f;
        const Vec2f t = r.tangent(sm), n = perp(t) * static_cast<float>(side);
        const float off = rf(2.4f, 3.4f);
        const Obb f{r.at(sm) + n * (off + depth * 0.5f), t, n, len * 0.5f - 0.3f, depth * 0.5f};
        a += len + rf(0.0f, 4.0f);
        // Open ground only: no houses, streets, places, water or start areas, and not in a wood.
        int tiles = 0, treed = 0, blocked = 0;
        const float rr = std::sqrt(f.hw * f.hw + f.hh * f.hh) + 1;
        for (int y = static_cast<int>(f.c.y - rr); y <= static_cast<int>(f.c.y + rr) && blocked == 0; ++y)
          for (int x = static_cast<int>(f.c.x - rr); x <= static_cast<int>(f.c.x + rr); ++x) {
            const Vec2f d = Vec2f{x + 0.5f, y + 0.5f} - f.c;
            if (std::abs(dot(d, f.ax)) > f.hw || std::abs(dot(d, f.ay)) > f.hh) continue;
            if (!in(x, y) || in_.bad[at(x, y)] || occ_[at(x, y)] != 0 || m_.info(x, y).slope > 26) {
              ++blocked;
              break;
            }
            ++tiles;
            treed += trees_[at(x, y)] > 0;
          }
        if (blocked || tiles < 20 || treed * 100 > tiles * 18) continue;
        if (!clearOfStreets(f, 0.4f)) continue;
        if (chance(18)) continue;  // some open ground left as it is
        claim(f, 4);
        // Out with the trees inside (the ones along its edge stay as hedgerow trees).
        std::erase_if(m_.props(), [&](const Prop& p) {
          const Vec2f d = Vec2f{p.x / 256.0f, p.y / 256.0f} - f.c;
          return std::abs(dot(d, f.ax)) < f.hw - 0.4f && std::abs(dot(d, f.ay)) < f.hh - 0.4f;
        });
        const float dirRad = std::atan2((chance(65) ? f.ay : f.ax).y, (chance(65) ? f.ay : f.ax).x);
        const int pick = static_cast<int>(rng_.below(100));
        PropKind edge = PropKind::Count;
        if (style_ & kStyleWest) edge = chance(70) ? PropKind::Hedge : PropKind::WoodFence;
        else if (style_ & kStyleSouth) edge = chance(70) ? PropKind::StoneWall : PropKind::Count;
        else if (style_ & (kStyleEast | kStyleTimber)) edge = chance(25) ? PropKind::WoodFence : PropKind::Count;
        if (desert_) {
          if (pick < 30) {  // an olive grove
            rectMark(fieldMarks_, MarkKind::Stubble, f, dirRad);
            for (float y = -f.hh + 1; y < f.hh - 0.5f; y += 2.2f)
              for (float x = -f.hw + 1; x < f.hw - 0.5f; x += 2.2f) prop(PropKind::OliveTree, f.c + f.ax * x + f.ay * y);
          } else if (pick < 50) {  // a vineyard
            rectMark(fieldMarks_, MarkKind::Ploughed, f, std::atan2(f.ax.y, f.ax.x));
            for (float y = -f.hh + 0.8f; y < f.hh - 0.5f; y += 1.2f) propLine(PropKind::VineRow, f.c - f.ax * (f.hw - 0.5f) + f.ay * y, f.c + f.ax * (f.hw - 0.5f) + f.ay * y);
          } else {
            rectMark(fieldMarks_, pick < 80 ? MarkKind::Crop : MarkKind::Stubble, f, dirRad);
          }
        } else if (tropical_) {
          if (pick < 45) {  // a coconut plantation
            rectMark(fieldMarks_, MarkKind::Pasture, f, dirRad);
            for (float y = -f.hh + 1; y < f.hh - 0.5f; y += 2.0f)
              for (float x = -f.hw + 1; x < f.hw - 0.5f; x += 2.0f) prop(PropKind::Palm, f.c + f.ax * x + f.ay * y);
          } else {
            rectMark(fieldMarks_, pick < 75 ? MarkKind::Crop : MarkKind::Garden, f, dirRad);
          }
          edge = PropKind::Count;
        } else {
          MarkKind k = MarkKind::Ploughed;
          if (pick < 28) k = MarkKind::Ploughed;
          else if (pick < 56) k = MarkKind::Crop;
          else if (pick < 72) k = MarkKind::Stubble;
          else if (pick < 92) k = MarkKind::Pasture;
          else k = MarkKind::Mown;
          if (k == MarkKind::Mown && (style_ & kStyleWest) && !winter_) {  // an orchard
            rectMark(fieldMarks_, MarkKind::Mown, f, dirRad);
            for (float y = -f.hh + 1; y < f.hh - 0.5f; y += 1.8f)
              for (float x = -f.hw + 1; x < f.hw - 0.5f; x += 1.8f) prop(PropKind::AppleTree, f.c + f.ax * x + f.ay * y, -1, static_cast<int>(rng_.below(3)));
          } else {
            rectMark(fieldMarks_, k, f, dirRad);
          }
          // What is left in the fields.
          if (k == MarkKind::Stubble)
            for (int i = 0; i < ri(2, 6); ++i) prop(chance(50) ? PropKind::Haycock : PropKind::HayBales, f.c + f.ax * rf(-f.hw + 1, f.hw - 1) + f.ay * rf(-f.hh + 1, f.hh - 1), dirRad);
          if (k == MarkKind::Crop && chance(25)) prop(PropKind::Scarecrow, f.c + f.ax * rf(-2, 2) + f.ay * rf(-2, 2), dirRad);
          if (k == MarkKind::Ploughed && chance(12)) prop(PropKind::Plough, f.c + f.ax * rf(-2, 2), dirRad + kPi * 0.5f, 0);
          if (k == MarkKind::Pasture && chance(40)) prop(PropKind::Trough, f.c + f.ax * rf(-2, 2) + f.ay * rf(-2, 2), dirRad, 0);
        }
        // Its edges: the road side with a gate, one or two others.
        if (edge != PropKind::Count) {
          const Vec2f c[4] = {f.c - f.ax * f.hw - f.ay * f.hh, f.c + f.ax * f.hw - f.ay * f.hh, f.c + f.ax * f.hw + f.ay * f.hh,
                              f.c - f.ax * f.hw + f.ay * f.hh};
          // The road side (the -ay edge, nearest the road), with a gate in it.
          const Vec2f mid = (c[0] + c[1]) * 0.5f;
          // One run from the road side round as far as it goes (a gate in the road side), linked to the
          // neighbouring fields' edges.
          const bool side = chance(60), far = chance(40);
          std::vector<Vec2f> run{c[0], c[1]};
          if (side) run.push_back(c[2]);
          if (side && far) run.push_back(c[3]);
          barrier(edge, run, false, {mid});
          if (!side && far) barrier(edge, {c[2], c[3]});
          if (edge == PropKind::Hedge && chance(50))  // hedgerow oaks
            for (int i = 0; i < 2; ++i) prop(PropKind::Tree, c[1] + (c[2] - c[1]) * rf(0.2f, 0.8f));
        }
      }
    }
  }
}

// The country roads: paved main roads (gravel shoulders) and dirt tracks with ruts, ditches beside them, hedgerows
// and poplar avenues, telegraph poles along the main roads, signposts at the crossroads.
void Towns::countryRoads() {
  for (size_t ri0 = 0; ri0 < roads_.size(); ++ri0) {
    const Path& r = roads_[ri0];
    const bool main = ri0 < 2 && !(style_ & (kStyleTimber | kStyleTropical));
    // The road in dry stretches (a ford's water carries no marks; a bridge has its deck), split where it runs
    // between houses: there even a farm track is made up (gravel and tar, no ruts, no ditches).
    auto built = [&](Vec2f p) {
      for (int dy = -3; dy <= 3; ++dy)
        for (int dx = -3; dx <= 3; ++dx) {
          const int x = static_cast<int>(p.x) + dx, y = static_cast<int>(p.y) + dy;
          if (in(x, y) && occ_[at(x, y)] == 1) return true;
        }
      return false;
    };
    struct Run {
      std::vector<Vec2f> pts;
      bool town = false;
      std::vector<Vec2f> deckEnds;  // its ends at a bridge's deck (they end square there, widened to the deck)
    };
    std::vector<Run> runs(1);
    bool onBridge = false;
    Vec2f deckEnd;
    for (float a = 0; a <= r.length(); a += 0.5f) {
      const Vec2f p = r.at(a);
      const int tx = static_cast<int>(p.x), ty = static_cast<int>(p.y);
      // 9.28b: the surface stops exactly at a bridge's end and starts again at its other end.
      Vec2f end;
      if (onDeck(p, &end)) {
        if (!onBridge && !runs.back().pts.empty()) {
          runs.back().pts.push_back(end);
          runs.back().deckEnds.push_back(end);
          runs.emplace_back();
        }
        onBridge = true;
        deckEnd = end;
        continue;
      }
      const bool dry = in(tx, ty) && m_.info(tx, ty).waterDepth < -6;
      if (onBridge) {
        onBridge = false;
        if (dry) {
          // (from the deck's far end, which `end` was not: the one nearer here)
          Vec2f far = deckEnd;
          for (const Span& sp : spans_)
            if ((sp.a - deckEnd).length() < 0.01f || (sp.b - deckEnd).length() < 0.01f)
              far = (p - sp.a).length() < (p - sp.b).length() ? sp.a : sp.b;
          if (!runs.back().pts.empty()) runs.emplace_back();
          runs.back().pts.push_back(far);
          runs.back().deckEnds.push_back(far);
        }
      }
      if (!dry) {
        if (!runs.back().pts.empty()) runs.emplace_back();
        continue;
      }
      const bool town = built(p);
      if (!runs.back().pts.empty() && runs.back().town != town && runs.back().pts.size() > 1) {
        const Vec2f last = runs.back().pts.back();
        runs.emplace_back();
        runs.back().pts.push_back(last);  // (overlapping a point, so the surface runs on unbroken)
      }
      runs.back().town = town;
      runs.back().pts.push_back(p);
    }
    auto roadLine = [&](MarkKind k, const std::vector<Vec2f>& pts, float hw) {
      if (pts.size() < 2) return;
      lineMark(roadMarks_, k, pts, hw);
      roadMarks_.back().butt = true;
    };
    auto nearDeckEnd = [&](Vec2f q, float reach) {
      for (const Span& sp : spans_)
        if ((q - sp.a).length() < reach || (q - sp.b).length() < reach) return true;
      return false;
    };
    for (const Run& rn : runs) {
      const auto& run = rn.pts;
      if (run.size() < 2) continue;
      const bool paved = (main || rn.town) && !desert_;
      if (paved) {
        roadLine(MarkKind::Gravel, run, 0.98f);
        roadLine(MarkKind::Asphalt, run, rn.town && !main ? 0.72f : 0.66f);
      } else {
        roadLine(MarkKind::Dirt, run, 0.98f);
        if (!rn.town)
          for (int sd = -1; sd <= 1; sd += 2) {
            std::vector<Vec2f> rut;
            for (size_t i = 0; i < run.size(); ++i) {
              const Vec2f t = norm(run[std::min(i + 1, run.size() - 1)] - run[i > 0 ? i - 1 : 0]);
              rut.push_back(run[i] + perp(t) * (sd * 0.3f));
            }
            roadLine(MarkKind::Ruts, rut, 0.07f);
          }
      }
      // At a bridge the tar widens to the deck's width over the last few metres (an apron), so the road meets
      // the deck's end edge to edge.
      if (paved)
        for (const Vec2f& e : rn.deckEnds) {
          const bool atStart = (run.front() - e).length() < 0.01f;
          const Vec2f in = atStart ? run[1] : run[run.size() - 2];
          const Vec2f u = norm(e - in), n = perp(u);
          const Vec2f f = e - u * 2.5f;
          GroundMark g;
          g.kind = MarkKind::Asphalt;
          g.area = true;
          g.pts = {f - n * 0.66f, f + n * 0.66f, e + n * 0.98f, e - n * 0.98f};
          roadMarks_.push_back(std::move(g));
        }
      if (!desert_ && !tropical_ && !rn.town)
        for (int sd = -1; sd <= 1; sd += 2) {  // the ditches (not up to a bridge: its embankment is there)
          std::vector<Vec2f> ditch;
          for (size_t i = 0; i < run.size(); ++i) {
            const Vec2f t = norm(run[std::min(i + 1, run.size() - 1)] - run[i > 0 ? i - 1 : 0]);
            const Vec2f q = run[i] + perp(t) * (sd * 1.35f);
            if (nearDeckEnd(q, 4.0f)) {
              if (ditch.size() >= 2) roadLine(MarkKind::Pasture, ditch, 0.22f);
              ditch.clear();
              continue;
            }
            ditch.push_back(q);
          }
          if (ditch.size() >= 2) roadLine(MarkKind::Pasture, ditch, 0.22f);
        }
    }
    // Furniture along it, outside the settlements.
    auto inTown = [&](Vec2f p) {
      for (const Vec2i& c : centres_)
        if (std::abs(c.x - p.x) < 16 && std::abs(c.y - p.y) < 16) return true;
      return false;
    };
    const bool poplars = main && (style_ & kStyleWest) && !winter_ && chance(60);
    float hedgeRun = 0;
    bool hedgeOn = false;
    // The hedgerows on either side, gathered into runs (each laid as one barrier when it breaks off).
    const PropKind hedgeKind = (style_ & kStyleSouth) ? PropKind::StoneWall : (style_ & kStyleWest) ? PropKind::Hedge : PropKind::WoodFence;
    std::vector<Vec2f> hedge[2];
    auto flush = [&](int side) {
      if (hedge[side].size() >= 2) barrier(hedgeKind, hedge[side]);
      hedge[side].clear();
    };
    for (float a = 2.0f; a < r.length() - 2.0f; a += 1.0f) {
      const Vec2f p = r.at(a), t = r.tangent(a);
      const int tx = static_cast<int>(p.x), ty = static_cast<int>(p.y);
      if (inTown(p) || !in(tx, ty) || m_.info(tx, ty).waterDepth > -10) {
        flush(0), flush(1);
        continue;
      }
      const float yaw = std::atan2(t.y, t.x);
      if (main && static_cast<int>(a) % 9 == 0 && !tropical_) prop(PropKind::TelegraphPole, p + perp(t) * 2.4f, yaw + kPi * 0.5f, 0);
      if (poplars && static_cast<int>(a) % 3 == 0)
        for (int sd = -1; sd <= 1; sd += 2) prop(PropKind::Poplar, p + perp(t) * (sd * 2.0f), -1);
      if (hedgeRun <= 0) {
        hedgeOn = (style_ & kStyleWest) ? chance(55) : (style_ & kStyleSouth) ? chance(25) : chance(12);
        hedgeRun = rf(8.0f, 30.0f);
      }
      hedgeRun -= 1.0f;
      for (int side = 0; side < 2; ++side) {
        const Vec2f q = p + perp(t) * ((side ? 1.0f : -1.0f) * 1.85f);
        const int qx = static_cast<int>(q.x), qy = static_cast<int>(q.y);
        if (hedgeOn && !poplars && in(qx, qy) && occ_[at(qx, qy)] != 1 && occ_[at(qx, qy)] != 2) hedge[side].push_back(q);
        else flush(side);
      }
    }
    flush(0), flush(1);
  }
  // Signposts where roads cross or meet, out in the country; a wayside shrine at some.
  for (size_t i = 0; i < roads_.size(); ++i)
    for (size_t j = i + 1; j < roads_.size(); ++j)
      for (float a = 0; a < roads_[i].length(); a += 1.0f) {
        const Vec2f p = roads_[i].at(a);
        if (roads_[j].dist(p) > 1.2f) continue;
        bool town = false;
        for (const Vec2i& c : centres_) town = town || (std::abs(c.x - p.x) < 12 && std::abs(c.y - p.y) < 12);
        if (!town) {
          const Vec2f t = roads_[i].tangent(a);
          prop(PropKind::Signpost, p + perp(t) * 1.9f + t * 1.9f, std::atan2(t.y, t.x), static_cast<int>(rng_.below(2)));
          if (!desert_ && !tropical_ && chance(40)) prop(PropKind::Wayside, p - perp(t) * 2.2f - t * 2.0f, std::atan2(t.y, t.x), static_cast<int>(rng_.below(2)));
        }
        a += 6.0f;
      }
}

// Every row, block and building stands level (a terrace on a slope is a terrace of broken roofs): each group of
// touching buildings is set at the mean height of its ground and the land round about is eased in.
void Towns::level() {
  const int CX = W + 1, CY = H + 1;
  const int32_t wl = m_.waterLevel();
  std::vector<int32_t> comp(occ_.size(), -1);
  std::vector<int64_t> sum;
  std::vector<int32_t> count;
  std::vector<Vec2i> stack;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      if (occ_[at(x, y)] != 1 || comp[at(x, y)] >= 0) continue;
      const int32_t id = static_cast<int32_t>(sum.size());
      sum.push_back(0);
      count.push_back(0);
      comp[at(x, y)] = id;
      stack.push_back({x, y});
      while (!stack.empty()) {
        const Vec2i t = stack.back();
        stack.pop_back();
        sum[static_cast<size_t>(id)] += m_.corner(t.x, t.y) + m_.corner(t.x + 1, t.y) + m_.corner(t.x, t.y + 1) + m_.corner(t.x + 1, t.y + 1);
        count[static_cast<size_t>(id)] += 4;
        for (int oy = -1; oy <= 1; ++oy)
          for (int ox = -1; ox <= 1; ++ox) {
            const int nx = t.x + ox, ny = t.y + oy;
            if (!in(nx, ny) || occ_[at(nx, ny)] != 1 || comp[at(nx, ny)] >= 0) continue;
            comp[at(nx, ny)] = id;
            stack.push_back({nx, ny});
          }
      }
    }
  if (sum.empty()) return;
  // Each building group stands level at its mean height (never under the flood line); the land round it is
  // eased to it by relaxation: no corner may differ from a neighbour by more than a step that is 9 by the
  // buildings and grows with the distance from them, so the cut or fill fades into the hillside instead of
  // ending in a step (9.28 fix: the old six-corner ramp left a wall where it stopped, by a river a cliff).
  // Banks under the flood line and a bridge's works stay as they are, the ramps run down to them.
  std::vector<int32_t> fixed(static_cast<size_t>(CX) * CY, -1);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const int32_t c = comp[at(x, y)];
      if (c < 0) continue;
      const int32_t l = std::max(static_cast<int32_t>(sum[static_cast<size_t>(c)] / count[static_cast<size_t>(c)]), wl + 14);
      for (int q = 0; q < 4; ++q) fixed[static_cast<size_t>(y + (q >> 1)) * CX + x + (q & 1)] = l;
    }
  constexpr int kReach = 16;
  std::vector<uint8_t> dist(fixed.size(), 255);
  std::vector<int> q;
  for (size_t i = 0; i < fixed.size(); ++i)
    if (fixed[i] >= 0) {
      dist[i] = 0;
      q.push_back(static_cast<int>(i));
      m_.setCorner(static_cast<int>(i % CX), static_cast<int>(i / CX), static_cast<uint16_t>(std::clamp(fixed[i], 0, 65535)));
    }
  for (size_t k = 0; k < q.size(); ++k) {
    const int i = q[k], cx = i % CX, cy = i / CX, d = dist[static_cast<size_t>(i)];
    if (d >= kReach) continue;
    for (int oy = -1; oy <= 1; ++oy)
      for (int ox = -1; ox <= 1; ++ox) {
        const int x = cx + ox, y = cy + oy;
        if (x < 0 || y < 0 || x >= CX || y >= CY || dist[static_cast<size_t>(y) * CX + x] != 255) continue;
        dist[static_cast<size_t>(y) * CX + x] = static_cast<uint8_t>(d + 1);
        q.push_back(y * CX + x);
      }
  }
  // The anchors: corners nothing here may move.
  std::vector<uint8_t> anchor(fixed.size(), 0);
  for (size_t i = 0; i < fixed.size(); ++i) {
    if (dist[i] == 255 || fixed[i] >= 0) continue;
    const int cx = static_cast<int>(i % CX), cy = static_cast<int>(i / CX);
    anchor[i] = m_.corner(cx, cy) < wl + 8 || bridgeNear_[at(std::min(cx, W - 1), std::min(cy, H - 1))];
  }
  for (int pass = 0; pass < 24; ++pass) {
    bool changed = false;
    for (int dir = 0; dir < 2; ++dir)
      for (int k = 0; k < CX * CY; ++k) {
        const int i = dir == 0 ? k : CX * CY - 1 - k;
        const int d = dist[static_cast<size_t>(i)];
        if (d == 0 || d == 255 || anchor[static_cast<size_t>(i)]) continue;
        const int cx = i % CX, cy = i / CX;
        const int step = 9 + std::max(0, d - 4) * 6;
        int32_t lo = -1000000, hi = 1000000;
        for (int oy = -1; oy <= 1; ++oy)
          for (int ox = -1; ox <= 1; ++ox) {
            const int x = cx + ox, y = cy + oy;
            if ((ox == 0 && oy == 0) || x < 0 || y < 0 || x >= CX || y >= CY) continue;
            const int32_t n = m_.corner(x, y);
            lo = std::max(lo, n - step);
            hi = std::min(hi, n + step);
          }
        const int32_t h = m_.corner(cx, cy);
        int32_t v = lo > hi ? (lo + hi) / 2 : std::clamp(h, lo, hi);
        v = std::max(v, wl + 8);
        if (std::abs(v - h) > 0) {
          m_.setCorner(cx, cy, static_cast<uint16_t>(std::clamp(v, 0, 65535)));
          changed = true;
        }
      }
    if (!changed) break;
  }
}

// 9.28b: the streets' marks, now every street is known. A street nobody built on (a lane to nowhere) is left out.
// The pavements first (all of them), the carriageways over them, narrow before wide, so where streets meet the
// side street's surface runs into the main one's and cuts the pavement there; a carriageway ending at another
// street is carried on into it, so the two join; one running on as the country road ends square, the road's tar
// widening to meet it.
void Towns::finishMarks() {
  std::vector<uint8_t> used(streets_.size(), 0);
  for (size_t i = 0; i < streets_.size(); ++i) {
    const Street& st = streets_[i];
    for (const Obb& b : obbs_)
      if (st.path.dist(b.c) < st.hw + st.walk + std::max(b.hw, b.hh) + 2.5f) {
        used[i] = 1;
        break;
      }
  }
  // Streets nobody built on: their road layer goes too (see roadLayerFromMarks), and the barriers may cross them.
  for (size_t i = streets_.size(); i-- > 0;)
    if (!used[i]) streets_[i].dropped = true;
  std::vector<std::pair<float, GroundMark>> carriage;
  for (size_t i = 0; i < streets_.size(); ++i) {
    const Street& st = streets_[i];
    if (st.dropped) continue;
    if (st.walk > 0 && st.path.pts.size() >= 2) {
      lineMark(walkMarks_, MarkKind::Flagstones, st.path.pts, st.hw + st.walk);
      walkMarks_.back().butt = true;
    }
    if (st.country && st.walk <= 0) continue;  // the country road's own surface is the street's
    std::vector<Vec2f> pts = st.path.pts;
    const float L = st.path.length();
    for (int end = 0; end < 2; ++end) {
      const Vec2f e = end == 0 ? pts.front() : pts.back();
      const Vec2f out = end == 0 ? st.path.tangent(0) * -1.0f : st.path.tangent(L);
      // Into another street it meets.
      float into = 0;
      for (size_t j = 0; j < streets_.size(); ++j) {
        if (j == i || streets_[j].dropped) continue;
        const Street& o = streets_[j];
        const float d = o.path.dist(e);
        if (d < o.hw + o.walk + 0.25f) into = std::max(into, std::min(2.0f, d + 0.15f));
      }
      if (into > 0) {
        if (end == 0) pts.insert(pts.begin(), e + out * into);
        else pts.push_back(e + out * into);
        continue;
      }
      // Running on as a road: the road's tar widens to the street's width.
      for (const Path& r : roads_) {
        float a = 0;
        if (r.dist(e, &a) > 0.4f) continue;
        const Vec2f beyond = e + out * 2.5f;
        if (r.dist(beyond) > 0.8f || st.path.dist(beyond) < 1.5f) continue;
        const Vec2f n = perp(out);
        GroundMark g;
        g.kind = desert_ ? MarkKind::Dirt : MarkKind::Asphalt;
        g.area = true;
        g.pts = {e - n * st.hw, e + n * st.hw, beyond + n * 0.68f, beyond - n * 0.68f};
        roadMarks_.push_back(std::move(g));
        break;
      }
    }
    GroundMark g;
    g.kind = st.surface;
    g.halfWidth = st.hw;
    g.butt = true;
    g.pts = std::move(pts);
    carriage.push_back({st.hw, std::move(g)});
  }
  std::stable_sort(carriage.begin(), carriage.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
  for (auto& [w, g] : carriage) streetMarks_.push_back(std::move(g));
}

// 9.28b: the road layer (what units move on as road) made to match the drawn streets and roads: road where their
// surface covers most of a cell, the verge where it doesn't (the layout's old road line round a bridge, a lane
// left out). Under water (fords) it stays as it was.
void Towns::roadLayerFromMarks() {
  constexpr int Q = 4;  // samples a tile (two a splat cell each way)
  std::vector<float> cov(static_cast<size_t>(W * Q) * (H * Q), 0.0f);
  auto stamp = [&](const GroundMark& g) {
    if (g.kind == MarkKind::Ruts || g.kind == MarkKind::Pasture || g.kind == MarkKind::Kerb) return;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const Vec2f& q : g.pts) x0 = std::min(x0, q.x), y0 = std::min(y0, q.y), x1 = std::max(x1, q.x), y1 = std::max(y1, q.y);
    const float m = g.area ? 0.0f : g.halfWidth;
    const int sx0 = std::max(0, static_cast<int>((x0 - m) * Q)), sx1 = std::min(W * Q - 1, static_cast<int>((x1 + m) * Q));
    const int sy0 = std::max(0, static_cast<int>((y0 - m) * Q)), sy1 = std::min(H * Q - 1, static_cast<int>((y1 + m) * Q));
    for (int y = sy0; y <= sy1; ++y)
      for (int x = sx0; x <= sx1; ++x) {
        const Vec2f p{(x + 0.5f) / Q, (y + 0.5f) / Q};
        bool inside = false;
        if (g.area) {
          for (size_t i = 0, j = g.pts.size() - 1; i < g.pts.size(); j = i++) {
            const Vec2f a = g.pts[i], c = g.pts[j];
            if ((a.y > p.y) != (c.y > p.y) && p.x < (c.x - a.x) * (p.y - a.y) / (c.y - a.y) + a.x) inside = !inside;
          }
        } else {
          for (size_t i = 0; i + 1 < g.pts.size() && !inside; ++i) {
            const Vec2f a = g.pts[i], d = g.pts[i + 1] - a;
            const float l2 = std::max(1e-6f, dot(d, d));
            const float t = dot(p - a, d) / l2;
            if (g.butt && ((i == 0 && t < 0) || (i + 2 == g.pts.size() && t > 1))) continue;
            inside = (a + d * std::clamp(t, 0.0f, 1.0f) - p).length() <= g.halfWidth;
          }
        }
        if (inside) cov[static_cast<size_t>(y) * W * Q + x] = 1.0f;
      }
  };
  for (const auto* v : {&roadMarks_, &streetMarks_, &squareMarks_})
    for (const GroundMark& g : *v) stamp(g);
  const Layer base = winter_ ? Layer::Snow : desert_ ? Layer::Sand : urban_ ? Layer::Dirt : Layer::Grass;
  const std::vector<uint8_t> before(m_.splatData().begin(), m_.splatData().end());
  const int SW = W * SPLAT_PER_TILE, SH = H * SPLAT_PER_TILE;
  auto oldAt = [&](int x, int y) { return &before[(static_cast<size_t>(y) * SW + x) * LAYER_COUNT]; };
  for (int y = 0; y < SH; ++y)
    for (int x = 0; x < SW; ++x) {
      const int tx = x / SPLAT_PER_TILE, ty = y / SPLAT_PER_TILE;
      if (m_.info(tx, ty).waterDepth > -6) continue;
      float c = 0;
      for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) c += cov[static_cast<size_t>(y * 2 + j) * W * Q + x * 2 + i];
      c *= 0.25f;
      uint8_t* w = m_.splat(x, y);
      const bool road = c >= 0.5f && occ_[at(tx, ty)] != 1;
      if (!road && w[static_cast<int>(Layer::Road)] == 0) continue;
      // The verge: what grows round about (the commonest other layer in the cells near by), else the biome's own.
      int sum[LAYER_COUNT] = {};
      for (int oy = -3; oy <= 3; ++oy)
        for (int ox = -3; ox <= 3; ++ox) {
          const int nx = x + ox, ny = y + oy;
          if (nx < 0 || ny < 0 || nx >= SW || ny >= SH) continue;
          const uint8_t* o = oldAt(nx, ny);
          for (int l = 0; l < LAYER_COUNT; ++l)
            if (l != static_cast<int>(Layer::Road)) sum[l] += o[l];
        }
      int verge = static_cast<int>(base);
      for (int l = 0; l < LAYER_COUNT; ++l)
        if (sum[l] > sum[verge]) verge = l;
      for (int l = 0; l < LAYER_COUNT; ++l) w[l] = 0;
      if (road) {
        w[static_cast<int>(Layer::Road)] = 160;
        w[verge] = 95;
      } else {
        w[verge] = 255;
      }
    }
}

void Towns::finish() {
  finishMarks();
  // Trees, bushes and rocks off every road and street (9.28 generator fix: trees stood in the roads).
  std::erase_if(m_.props(), [&](const Prop& p) {
    const Vec2f q{p.x / 256.0f, p.y / 256.0f};
    for (const Path& r : roads_)
      if (r.dist(q) < 1.25f) return true;
    return false;
  });
  // The furniture, then the marks in the order they are drawn: fields, worn ground, roads, pavements, streets,
  // kerbs, chalk.
  for (const Prop& p : props_) {
    const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
    if (in(tx, ty) && occ_[at(tx, ty)] == 1) continue;  // a building went up there afterwards
    m_.props().push_back(p);
  }
  // Furniture standing in a street (a lamp misplaced at a junction) goes.
  std::erase_if(m_.props(), [&](const Prop& p) {
    if (p.kind != PropKind::StreetLamp && p.kind != PropKind::TownSign && p.kind != PropKind::Signpost && p.kind != PropKind::TelegraphPole &&
        p.kind != PropKind::Hedge && p.kind != PropKind::StoneWall && p.kind != PropKind::WoodFence && p.kind != PropKind::Poplar)
      return false;
    const Vec2f q{p.x / 256.0f, p.y / 256.0f};
    for (const Street& s : streets_)
      if (s.path.dist(q) < s.hw + 0.05f) return true;
    for (const Path& r : roads_)
      if (r.dist(q) < 1.0f) return true;
    return false;
  });
  // Fences, walls and hedges: not across a road, a street, a house or water (the parts there go).
  {
    // Where the streets and roads run, on a grid of quarter tiles.
    constexpr int Q = 4;
    std::vector<uint8_t> paved(static_cast<size_t>(W * Q) * (H * Q), 0);
    auto stamp = [&](const Path& path, float reach) {
      for (size_t i = 0; i + 1 < path.pts.size(); ++i) {
        const Vec2f a = path.pts[i], z = path.pts[i + 1];
        const int x0 = std::max(0, static_cast<int>((std::min(a.x, z.x) - reach) * Q)), x1 = std::min(W * Q - 1, static_cast<int>((std::max(a.x, z.x) + reach) * Q));
        const int y0 = std::max(0, static_cast<int>((std::min(a.y, z.y) - reach) * Q)), y1 = std::min(H * Q - 1, static_cast<int>((std::max(a.y, z.y) + reach) * Q));
        const Vec2f d = z - a;
        const float l2 = std::max(1e-6f, dot(d, d));
        for (int y = y0; y <= y1; ++y)
          for (int x = x0; x <= x1; ++x) {
            const Vec2f q{(x + 0.5f) / Q, (y + 0.5f) / Q};
            const float t = std::clamp(dot(q - a, d) / l2, 0.0f, 1.0f);
            if ((a + d * t - q).length() < reach) paved[static_cast<size_t>(y) * W * Q + x] = 1;
          }
      }
    };
    for (const Street& s : streets_)
      if (!s.dropped) stamp(s.path, s.hw + 0.12f);
    for (const Path& r : roads_) stamp(r, 1.05f);
    m_.cutBarriers([&](Vec2f q) {
      // (Floored, not truncated: a point a little off the map's top or left edge is off it.)
      const int qx = static_cast<int>(std::floor(q.x * Q)), qy = static_cast<int>(std::floor(q.y * Q));
      if (qx < 0 || qy < 0 || qx >= W * Q || qy >= H * Q) return true;
      const int tx = qx / Q, ty = qy / Q;
      if (occ_[at(tx, ty)] == 1 || m_.info(tx, ty).waterDepth > -6) return true;
      return paved[static_cast<size_t>(qy) * W * Q + qx] != 0;
    });
  }
  roadLayerFromMarks();
  // The marks in the order they are drawn (within each picture the later on top): fields, yards, pavements, the
  // roads over them, the streets over those (narrow first), the squares, kerbs, chalk.
  for (auto* v : {&fieldMarks_, &yardMarks_, &walkMarks_, &roadMarks_, &streetMarks_, &squareMarks_, &kerbMarks_, &lineMarks_})
    for (GroundMark& g : *v) m_.marks.push_back(std::move(g));
  ++m_.marksRevision;
  if (std::getenv("PIONEER_DEBUG_TOWN"))
    std::fprintf(stderr, "towns: %d lots, %zu props, %zu marks, %zu streets, %zu settlements\n", lotsMade_, m_.props().size(),
                 m_.marks.size(), streets_.size(), centres_.size());
}

// 9.28b: a road over a bridge runs onto it along the bridge's own line (bridges stand square to the map, the road
// came at its own angle and off to one side): round each bridge the road is replaced by a curve onto the abutment,
// straight across the deck and a curve back, so its surface meets the deck's end square and in line.
void Towns::bridgeRoads() {
  spans_.clear();
  const auto isBridge = [](uint8_t k) { return k == Map::kBridgeLot || k == Map::kWoodBridgeLot; };
  std::vector<uint8_t> seen(m_.lots.size(), 0);
  for (size_t i = 0; i < m_.lots.size(); ++i) {
    if (seen[i] || !isBridge(m_.lots[i].kind)) continue;
    std::vector<size_t> todo{i};
    seen[i] = 1;
    int x0 = m_.lots[i].tx, x1 = x0, y0 = m_.lots[i].ty, y1 = y0;
    while (!todo.empty()) {
      const Map::Lot l = m_.lots[todo.back()];
      todo.pop_back();
      x0 = std::min(x0, l.tx), x1 = std::max(x1, l.tx), y0 = std::min(y0, l.ty), y1 = std::max(y1, l.ty);
      for (size_t j = 0; j < m_.lots.size(); ++j)
        if (!seen[j] && isBridge(m_.lots[j].kind) && std::abs(m_.lots[j].tx - l.tx) + std::abs(m_.lots[j].ty - l.ty) == 1) {
          seen[j] = 1;
          todo.push_back(j);
        }
    }
    Span sp;
    if (x1 - x0 >= y1 - y0) {
      sp.a = {static_cast<float>(x0), (y0 + y1 + 1) * 0.5f};
      sp.b = {static_cast<float>(x1 + 1), (y0 + y1 + 1) * 0.5f};
      sp.hw = (y1 - y0 + 1) * 0.5f;
    } else {
      sp.a = {(x0 + x1 + 1) * 0.5f, static_cast<float>(y0)};
      sp.b = {(x0 + x1 + 1) * 0.5f, static_cast<float>(y1 + 1)};
      sp.hw = (x1 - x0 + 1) * 0.5f;
    }
    spans_.push_back(sp);
  }
  for (Span& sp : spans_) {
    const Vec2f mid = (sp.a + sp.b) * 0.5f;
    int best = -1;
    float bd = 6.0f;
    for (size_t r = 0; r < roads_.size(); ++r) {
      const float d = roads_[r].dist(mid);
      if (d < bd) bd = d, best = static_cast<int>(r);
    }
    if (best < 0) continue;
    Path& r = roads_[static_cast<size_t>(best)];
    float aA = 0, aB = 0;
    r.dist(sp.a, &aA);
    r.dist(sp.b, &aB);
    Vec2f ea = sp.a, eb = sp.b;
    if (aA > aB) std::swap(aA, aB), std::swap(ea, eb);
    const Vec2f u = norm(eb - ea);
    constexpr float kApproach = 6.0f, kStraight = 2.0f;
    const float s0 = std::max(0.0f, aA - kApproach), s1 = std::min(r.length(), aB + kApproach);
    std::vector<Vec2f> np;
    auto add = [&](Vec2f q) {
      if (np.empty() || (np.back() - q).length() > 0.05f) np.push_back(q);
    };
    for (size_t i = 0; i < r.pts.size() && r.cum[i] < s0; ++i) add(r.pts[i]);
    auto curve = [&](Vec2f p0, Vec2f t0, Vec2f p3, Vec2f t3) {
      const float d = (p3 - p0).length();
      const Vec2f p1 = p0 + t0 * (d / 3), p2 = p3 - t3 * (d / 3);
      for (int k = 0; k <= 10; ++k) {
        const float t = k / 10.0f, w = 1 - t;
        add(p0 * (w * w * w) + p1 * (3 * w * w * t) + p2 * (3 * w * t * t) + p3 * (t * t * t));
      }
    };
    if (s0 > 0) curve(r.at(s0), r.tangent(s0), ea - u * kStraight, u);
    else add(ea - u * kStraight);
    add(ea);
    add(eb);
    if (s1 < r.length()) curve(eb + u * kStraight, u, r.at(s1), r.tangent(s1));
    else add(eb + u * kStraight);
    for (size_t i = 0; i < r.pts.size(); ++i)
      if (r.cum[i] > s1) add(r.pts[i]);
    r.pts = std::move(np);
    r.finish();
    sp.road = best;
  }
}

// On a bridge's deck (between its ends, within its width); `end` gets the nearer end.
bool Towns::onDeck(Vec2f p, Vec2f* end) const {
  for (const Span& sp : spans_) {
    const Vec2f d = sp.b - sp.a;
    const float L = d.length();
    if (L < 1e-3f) continue;
    const Vec2f u = d / L;
    const float along = dot(p - sp.a, u), off = std::abs(dot(p - sp.a, perp(u)));
    if (along > 0.0f && along < L && off < sp.hw + 0.3f) {
      if (end) *end = along < L * 0.5f ? sp.a : sp.b;
      return true;
    }
  }
  return false;
}

void Towns::run() {
  const Biome b = m_.biome;
  winter_ = b == Biome::Winter;
  desert_ = b == Biome::Desert;
  tropical_ = b == Biome::Tropical;
  urban_ = b == Biome::Urban;
  style_ = urban_ ? kStyleCity
           : desert_ ? kStyleSouth
           : tropical_ ? kStyleTropical
           : winter_ ? (m_.layout == MapLayout::Forest ? kStyleTimber : kStyleEast)
           : m_.layout == MapLayout::Steppe ? kStyleEast
                                            : kStyleWest;
  setupPieces();
  occ_.assign(static_cast<size_t>(W) * H, 0);
  trees_.assign(occ_.size(), 0);
  bridgeNear_.assign(occ_.size(), 0);
  bridgeBlock_.assign(occ_.size(), 0);
  for (const Prop& p : m_.props()) {
    const int tx = p.x >> LEPTON_SHIFT, ty = p.y >> LEPTON_SHIFT;
    if (in(tx, ty) && propIsTree(p.kind)) trees_[at(tx, ty)] = std::min(255, trees_[at(tx, ty)] + 1);
  }
  obbGrid_.assign(static_cast<size_t>((W + 7) / 8) * ((H + 7) / 8), {});
  for (const Polyline& r : in_.roads) {
    Path p;
    p.pts = r.pts;
    p.finish();
    if (p.length() > 2) roads_.push_back(std::move(p));
  }
  bridgeRoads();
  // The roads themselves are never built on (9.28 generator fix: buildings and compounds in the roads).
  for (const Path& r : roads_)
    for (float a = 0; a <= r.length(); a += 0.4f) {
      const Vec2f p = r.at(a);
      for (int y = static_cast<int>(p.y - 2); y <= static_cast<int>(p.y + 2); ++y)
        for (int x = static_cast<int>(p.x - 2); x <= static_cast<int>(p.x + 2); ++x)
          if (in(x, y) && (Vec2f{x + 0.5f, y + 0.5f} - p).length() < 1.25f) occ_[at(x, y)] = 2;
    }
  // Nothing near a bridge: its abutments and embankments are set to the deck's height and must stay so.
  for (const Map::Lot& l : m_.lots)
    if (l.kind == Map::kBridgeLot || l.kind == Map::kWoodBridgeLot)
      for (int y = l.ty - 10; y <= l.ty + 10; ++y)
        for (int x = l.tx - 10; x <= l.tx + 10; ++x)
          if (in(x, y)) {
            bridgeNear_[at(x, y)] = 1;
            if (std::abs(x - l.tx) <= 6 && std::abs(y - l.ty) <= 6) {
              bridgeBlock_[at(x, y)] = 1;
              if (occ_[at(x, y)] == 0) occ_[at(x, y)] = 2;
            }
          }
  // And nothing on ground painted as road (a bridge's approaches, the city's streets).
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      int road = 0, total = 0;
      for (int q = 0; q < 4; ++q) {
        const uint8_t* w = m_.splat(x * SPLAT_PER_TILE + (q & 1), y * SPLAT_PER_TILE + (q >> 1));
        road += w[static_cast<int>(Layer::Road)];
        for (int l = 0; l < LAYER_COUNT; ++l) total += w[l];
      }
      if (road * 2 >= total) occ_[at(x, y)] = 2;
    }
  if (urban_) {
    city();
    level();
    finish();
    return;
  }
  // The market town where the main roads cross.
  if (in_.centralTown && roads_.size() >= 2) {
    Vec2f cross{W * 0.5f, H * 0.5f};
    float bestD = 1e9f, bestA = 0;
    for (float a = roads_[0].length() * 0.3f; a < roads_[0].length() * 0.7f; a += 0.5f) {
      const float d = roads_[1].dist(roads_[0].at(a));
      if (d < bestD) bestD = d, cross = roads_[0].at(a), bestA = a;
    }
    bool clear = true;
    for (const Vec2i& h : in_.homes) clear = clear && (std::abs(cross.x - h.x) > 22 || std::abs(cross.y - h.y) > 22);
    // Where the roads cross by the river (the bridge is the crossing), the town stands back from it: its middle
    // slides along either road to the nearest dry stretch with room for the square.
    auto dryRun = [&](int ri, float a) {
      const Path& r = roads_[static_cast<size_t>(ri)];
      if (a < 6 || a > r.length() - 6) return false;
      for (float o = -6; o <= 6; o += 1) {
        const Vec2f p = r.at(a + o);
        const int tx = static_cast<int>(p.x), ty = static_cast<int>(p.y);
        if (!in(tx, ty) || m_.info(tx, ty).waterDepth > -8 || bridgeBlock_[at(tx, ty)] || bridgeNear_[at(tx, ty)]) return false;
      }
      return true;
    };
    float alongOn[2] = {bestA, 0};
    roads_[1].dist(cross, &alongOn[1]);
    int centreRoad = -1;
    float centreA = 0;
    for (float o = 0; o <= 28 && centreRoad < 0; o += 1)
      for (int ri = 0; ri < 2 && centreRoad < 0; ++ri)
        for (float sg : {1.0f, -1.0f})
          if (dryRun(ri, alongOn[ri] + sg * o)) {
            centreRoad = ri, centreA = alongOn[ri] + sg * o;
            break;
          }
    if (clear && centreRoad >= 0) {
      const Vec2f c = roads_[static_cast<size_t>(centreRoad)].at(centreA);
      townCentre(c, {centreRoad, 1 - centreRoad});
      settlement(c, centreRoad, centreA, 3);
      // The other road's street through the same town (its houses, side streets), from its nearest dry point.
      const int other = 1 - centreRoad;
      float a1 = 0;
      roads_[static_cast<size_t>(other)].dist(c, &a1);
      for (float o = 0; o <= 12; o += 1) {
        if (dryRun(other, a1 + o)) { a1 += o; break; }
        if (dryRun(other, a1 - o)) { a1 -= o; break; }
      }
      if (roads_[static_cast<size_t>(other)].dist(c) < 30) settlement(c, other, a1, 3);
    }
  }
  // Villages along the roads.
  if (!roads_.empty()) {
    const int villages = std::max(1, W * H / (128 * 128)) * (desert_ ? 4 : tropical_ ? in_.hamletScale + 2 : in_.hamletScale + 1);
    for (int v = 0; v < villages; ++v) {
      const int ri0 = v % static_cast<int>(roads_.size());
      const Path& road = roads_[static_cast<size_t>(ri0)];
      for (int tries = 0; tries < 24; ++tries) {
        const float a = rf(road.length() * 0.08f, road.length() * 0.92f);
        const Vec2f p = road.at(a);
        const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
        if (!in(x, y) || x < 12 || y < 12 || x >= W - 12 || y >= H - 12) continue;
        bool room = true;
        for (const Vec2i& o : centres_) room = room && std::max(std::abs(o.x - x), std::abs(o.y - y)) >= (tries < 16 ? 30 : 22);
        int good = 0;
        for (int dy = -5; dy <= 5; ++dy)
          for (int dx = -5; dx <= 5; ++dx) good += !in_.bad[at(x + dx, y + dy)];
        if (!room || good < 90) continue;
        const int size = chance(28) ? 0 : chance(62) ? 1 : 2;
        // A big village that is the map's only sizeable place becomes a small town.
        const bool town = size == 2 && !in_.centralTown && v == 0 && (style_ & (kStyleWest | kStyleEast)) && chance(70);
        settlement(p, ri0, a, town ? 3 : size);
        break;
      }
    }
  }
  mills();
  farmsteads();
  countryRoads();
  fields();
  level();
  finish();
}

}  // namespace

void buildTowns(Map& map, const TownInput& in) {
  Towns t(map, in);
  t.run();
}

}  // namespace pioneer::gen
