// 9.28b: fences, walls and hedges as lines that link up; roads drawn as one surface that meets bridges and
// carries the road layer.
#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "pioneer/map/map.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/map/marks_raster.hpp"

using namespace pioneer;

namespace {

float lengthOf(const Barrier& b) {
  float l = 0;
  for (size_t i = 0; i + 1 < b.pts.size(); ++i) l += (b.pts[i + 1] - b.pts[i]).length();
  if (b.closed && b.pts.size() > 2) l += (b.pts.front() - b.pts.back()).length();
  return l;
}

Barrier fence(std::vector<Vec2f> pts, bool closed = false, PropKind k = PropKind::WoodFence) {
  Barrier b;
  b.kind = k;
  b.variant = 0;
  b.closed = closed;
  b.pts = std::move(pts);
  return b;
}

// The pieces of one kind, as stretches along x or y: their total length.
float pieceLength(const Map& m, PropKind k) {
  float l = 0;
  for (const Prop& p : m.props())
    if (p.piece && p.kind == k) l += p.len / 256.0f;
  return l;
}

}  // namespace

TEST_CASE("barriers: pieces fill a run exactly, corners meet, free ends get posts") {
  Map m(32, 32);
  m.addBarrier(fence({{4.0f, 4.0f}, {10.3f, 4.0f}, {10.3f, 9.6f}}));
  m.rebuildBarrierPieces();
  REQUIRE(m.barriers.size() == 1);
  // Every piece is stretched so the run is covered end to end, no gap and no overlap.
  CHECK(std::abs(pieceLength(m, PropKind::WoodFence) - lengthOf(m.barriers[0])) < 0.02f);
  int posts = 0;
  for (const Prop& p : m.props()) {
    if (!p.piece) continue;
    CHECK(p.yaw >= 0);  // every piece is turned to its run
    if (p.kind == PropKind::FencePost) ++posts;
    else CHECK(p.len / 256.0f == doctest::Approx(1.0f).epsilon(0.35));  // about a tile each
  }
  CHECK(posts == 2);  // one at each free end, none at the corner (the rails meet there)
  // A wall's pieces run on past its corners, so the corner is closed.
  Map w(32, 32);
  w.addBarrier(fence({{4, 4}, {9, 4}, {9, 9}, {4, 9}}, true, PropKind::StoneWall));
  w.rebuildBarrierPieces();
  CHECK(pieceLength(w, PropKind::StoneWall) > lengthOf(w.barriers[0]));
}

TEST_CASE("barriers: added ones link to those already there") {
  Map m(32, 32);
  // Two yards side by side: the second's side along the first's is already there, its corners are the first's.
  m.addBarrier(fence({{4, 4}, {8, 4}, {8, 8}, {4, 8}}, true));
  m.addBarrier(fence({{8.2f, 4.1f}, {12, 4}, {12, 8}, {7.9f, 7.95f}}));
  float total = 0;
  for (const Barrier& b : m.barriers) total += lengthOf(b);
  CHECK(total == doctest::Approx(16.0f + 4 + 4 + 4).epsilon(0.02));  // the shared side once
  // Its ends were pulled onto the first one's corners.
  bool onCorner = false;
  for (const Barrier& b : m.barriers)
    if (!b.closed)
      for (const Vec2f& p : {b.pts.front(), b.pts.back()}) onCorner = onCorner || ((p - Vec2f{8, 4}).length() < 0.01f);
  CHECK(onCorner);
  // A fence ending near another's side meets it, and the side gets a corner there.
  Map t(32, 32);
  t.addBarrier(fence({{4, 10}, {14, 10}}));
  t.addBarrier(fence({{9, 14}, {9.1f, 10.4f}}));
  bool tee = false;
  for (const Barrier& b : t.barriers)
    for (const Vec2f& p : b.pts) tee = tee || (std::abs(p.y - 10.0f) < 0.01f && std::abs(p.x - 9.1f) < 0.05f);
  CHECK(tee);
  // Runs of one kind meeting end to end become one, and one that closes on itself a ring.
  Map r(32, 32);
  r.addBarrier(fence({{4, 4}, {8, 4}}));
  r.addBarrier(fence({{8, 4}, {8, 8}}));
  r.addBarrier(fence({{8, 8}, {4, 8}}));
  r.addBarrier(fence({{4, 8}, {4.2f, 4.1f}}));
  REQUIRE(r.barriers.size() == 1);
  CHECK(r.barriers[0].closed);
}

TEST_CASE("barriers: cut where something stands across them, kept through a map file") {
  Map m(32, 32);
  Barrier b = fence({{4, 4}, {20, 4}});
  b.gates = {{12, 4}};
  m.addBarrier(b);
  m.cutBarriers([](Vec2f p) { return p.x > 7 && p.x < 9; });
  REQUIRE(m.barriers.size() == 2);
  float total = 0;
  for (const Barrier& x : m.barriers) total += lengthOf(x);
  CHECK(total == doctest::Approx(14.0f).epsilon(0.02));
  int gates = 0;
  for (const Barrier& x : m.barriers) gates += static_cast<int>(x.gates.size());
  CHECK(gates == 1);  // the gate stays with its part
  m.rebuildBarrierPieces();
  int gateProps = 0;
  for (const Prop& p : m.props()) gateProps += p.kind == PropKind::FieldGate;
  CHECK(gateProps == 1);
  // Through a map file: the same barriers and the very same pieces.
  MapFile f;
  std::string err;
  REQUIRE(decodeMap(encodeMap(m, {}), f, err));
  REQUIRE(f.map.barriers.size() == m.barriers.size());
  REQUIRE(f.map.props().size() == m.props().size());
  for (size_t i = 0; i < m.props().size(); ++i) {
    CHECK(f.map.props()[i].x == m.props()[i].x);
    CHECK(f.map.props()[i].len == m.props()[i].len);
    CHECK(f.map.props()[i].yaw == m.props()[i].yaw);
  }
}

TEST_CASE("towns: fences are linked runs; roads are one surface that meets the bridges and is the road layer") {
  for (uint64_t seed : {3ull, 11ull}) {
    Map m(192, 192);
    m.generate(Biome::Temperate, seed, static_cast<int>(MapLayout::Crossroads));
    INFO("seed " << seed);
    // Fences, walls and hedges come as runs (many with corners), laid as stretched pieces.
    int rings = 0, corners = 0, loose = 0;
    for (const Barrier& b : m.barriers) {
      rings += b.closed;
      corners += static_cast<int>(b.pts.size()) - 2;
    }
    for (const Prop& p : m.props())
      if (!p.piece && (p.kind == PropKind::WoodFence || p.kind == PropKind::StoneWall || p.kind == PropKind::Hedge ||
                       p.kind == PropKind::PicketFence || p.kind == PropKind::Railing))
        ++loose;
    CHECK(m.barriers.size() >= 20);
    CHECK(rings >= 2);
    CHECK(corners >= 20);
    CHECK(loose == 0);
    // No fence across a road tile.
    int onRoad = 0;
    for (const Prop& p : m.props())
      if (p.piece && p.kind != PropKind::FencePost && m.info(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT).road) ++onRoad;
    CHECK(onRoad <= static_cast<int>(m.barriers.size() / 10));
    // The road layer is what is drawn: every dry road tile lies under a road's or a street's surface.
    MarkRaster r;
    r.draw(m);
    const MarkRaster::Image& im0 = r.img[0];
    const MarkRaster::Image& im1 = r.img[1];
    int roads = 0, bare = 0;
    for (int ty = 0; ty < m.height(); ++ty)
      for (int tx = 0; tx < m.width(); ++tx) {
        const TileInfo& t = m.info(tx, ty);
        if (!t.road || t.waterDepth > -6) continue;
        ++roads;
        const size_t o0 = (static_cast<size_t>(ty * im0.ppt + im0.ppt / 2) * im0.w + tx * im0.ppt + im0.ppt / 2) * 4;
        const size_t o1 = (static_cast<size_t>(ty * im1.ppt + im1.ppt / 2) * im1.w + tx * im1.ppt + im1.ppt / 2) * 4;
        const int paved = im0.rgba[o0] + im0.rgba[o0 + 1] + im0.rgba[o0 + 2] + im1.rgba[o1] + im1.rgba[o1 + 1];
        if (paved < 64) ++bare;
      }
    CHECK(roads > 200);
    CHECK(bare * 50 <= roads);  // (a tile's middle can fall just off a curve's edge)
    // At every bridge a road's surface ends exactly at the deck's end, square.
    int ends = 0, met = 0;
    std::vector<std::pair<int, int>> deck;
    for (const Map::Lot& l : m.lots)
      if (l.kind == Map::kBridgeLot || l.kind == Map::kWoodBridgeLot) deck.push_back({l.tx, l.ty});
    for (const GroundMark& g : m.marks)
      if (!g.area && g.butt && (g.kind == MarkKind::Asphalt || g.kind == MarkKind::Dirt))
        for (const Vec2f& e : {g.pts.front(), g.pts.back()}) {
          bool atDeck = false;
          for (auto [x, y] : deck)
            atDeck = atDeck || (e.x >= x - 0.01f && e.x <= x + 1.01f && e.y >= y - 0.01f && e.y <= y + 1.01f);
          if (!atDeck) continue;
          ++ends;
          // On a deck's outer edge line (a whole tile), not somewhere inside it.
          met += std::abs(e.x - std::round(e.x)) < 0.01f || std::abs(e.y - std::round(e.y)) < 0.01f;
        }
    int bridges = 0;
    for (const Map::Lot& l : m.lots) bridges += l.kind == Map::kBridgeLot || l.kind == Map::kWoodBridgeLot;
    if (bridges > 0) CHECK(ends >= 2);
    CHECK(met == ends);
  }
}
