#include "pioneer/map/map_io.hpp"
#include "pioneer/sim/ai.hpp"

#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include <miniz.h>
#include <nlohmann/json.hpp>

namespace pioneer {

namespace {
void putU32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}
uint32_t getU32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
}  // namespace

std::vector<uint8_t> encodeMap(const Map& map, const std::vector<UnitPlacement>& units,
                               const std::vector<PlayerSetup>& players, const std::string& scriptJson) {
  nlohmann::json j;
  j["engine"] = "Pioneer Engine 2.0";
  j["name"] = map.name;
  j["author"] = map.author;
  j["description"] = map.description;
  j["width"] = map.width();
  j["height"] = map.height();
  j["waterLevel"] = map.waterLevel();
  j["biome"] = biomeId(map.biome);
  if (map.anyIce()) {  // river ice (9.11): runs of frozen tiles, [row, first column, length]
    auto& ice = j["ice"] = nlohmann::json::array();
    for (int y = 0; y < map.height(); ++y)
      for (int x = 0; x < map.width();) {
        if (!map.iced(x, y)) {
          ++x;
          continue;
        }
        int n = 0;
        while (x + n < map.width() && map.iced(x + n, y)) ++n;
        ice.push_back({y, x, n});
        x += n;
      }
  }
  if (!map.floodMemory().empty()) {  // flooded land (9.12): [corner index, height before]
    auto& fl = j["flooded"] = nlohmann::json::array();
    for (const auto& [i, h] : map.floodMemory()) fl.push_back({i, h});
  }
  auto& sp = j["supplyPoints"] = nlohmann::json::array();
  for (const Vec2i& p : map.supplyPoints) sp.push_back({p.x, p.y});
  auto& props = j["props"] = nlohmann::json::array();
  for (const Prop& p : map.props()) {
    if (p.piece) continue;  // made again from the barriers
    if (p.yaw >= 0) props.push_back({static_cast<int>(p.kind), p.variant, p.x, p.y, p.yaw});
    else props.push_back({static_cast<int>(p.kind), p.variant, p.x, p.y});
  }
  if (!map.railways.empty()) {  // 9.29: [[x0, y0, x1, y1...]] in leptons
    auto& rs = j["railways"] = nlohmann::json::array();
    for (const Railway& r : map.railways) {
      nlohmann::json pts = nlohmann::json::array();
      for (const Vec2f& p : r.pts) {
        pts.push_back(static_cast<int>(std::lround(p.x * LEPTONS_PER_TILE)));
        pts.push_back(static_cast<int>(std::lround(p.y * LEPTONS_PER_TILE)));
      }
      rs.push_back(std::move(pts));
    }
  }
  if (std::any_of(map.marks.begin(), map.marks.end(), [](const GroundMark& g) { return !g.wear && !g.rail; })) {  // 9.28: [kind, area, half width x100, dir, x0 x100, y0 x100, x1, y1...]
    auto& ms = j["marks"] = nlohmann::json::array();
    for (const GroundMark& g : map.marks) {
      if (g.wear || g.rail) continue;
      nlohmann::json a = nlohmann::json::array({static_cast<int>(g.kind), g.area ? 1 : g.butt ? 2 : 0, static_cast<int>(std::lround(g.halfWidth * 100)), g.dir});
      for (const Vec2f& p : g.pts) {
        a.push_back(static_cast<int>(std::lround(p.x * 100)));
        a.push_back(static_cast<int>(std::lround(p.y * 100)));
      }
      ms.push_back(std::move(a));
    }
  }
  if (!map.vehicles.empty()) {  // 9.29: military vehicles as scenery
    auto& vs = j["vehicles"] = nlohmann::json::array();
    for (const MapVehicle& v : map.vehicles)
      vs.push_back({{"type", v.type}, {"x", v.x}, {"y", v.y}, {"yaw", v.yaw}, {"turret", v.turret}, {"look", v.look}});
  }
  if (!map.barriers.empty()) {  // 9.28b: [kind, variant, closed, [x0, y0, x1, y1...]] and its gates [[x, y...]], in leptons
    auto& bs = j["barriers"] = nlohmann::json::array();
    for (const Barrier& b : map.barriers) {
      nlohmann::json a = nlohmann::json::array({static_cast<int>(b.kind), b.variant, b.closed ? 1 : 0});
      nlohmann::json pts = nlohmann::json::array(), gates = nlohmann::json::array();
      for (const Vec2f& p : b.pts) {
        pts.push_back(static_cast<int>(std::lround(p.x * LEPTONS_PER_TILE)));
        pts.push_back(static_cast<int>(std::lround(p.y * LEPTONS_PER_TILE)));
      }
      for (const Vec2f& g : b.gates) {
        gates.push_back(static_cast<int>(std::lround(g.x * LEPTONS_PER_TILE)));
        gates.push_back(static_cast<int>(std::lround(g.y * LEPTONS_PER_TILE)));
      }
      a.push_back(std::move(pts));
      if (!gates.empty()) a.push_back(std::move(gates));
      bs.push_back(std::move(a));
    }
  }
  auto& us = j["units"] = nlohmann::json::array();
  for (const UnitPlacement& u : units) {
    nlohmann::json uj{{"type", u.type}, {"owner", u.owner}, {"x", u.x}, {"y", u.y}, {"facing", u.facing}, {"health", u.health}};
    if (!u.name.empty()) uj["name"] = u.name;
    if (u.flags) uj["flags"] = u.flags;
    if (u.stance) uj["stance"] = u.stance;
    if (u.rotated) uj["rotated"] = true;
    if (u.colour) uj["colour"] = u.colour;
    us.push_back(std::move(uj));
  }
  auto& ps = j["players"] = nlohmann::json::array();
  for (const PlayerSetup& p : players) {
    nlohmann::json pj{{"name", p.name}, {"faction", p.faction}, {"color", p.color}, {"team", p.team},
                      {"active", p.active}, {"human", p.human}, {"startX", p.startX}, {"startY", p.startY},
                      {"credits", p.credits}, {"difficulty", p.difficulty}};
    if (p.personality < static_cast<uint8_t>(AiPersonality::Count)) pj["personality"] = aiPersonalityId(static_cast<AiPersonality>(p.personality));
    ps.push_back(std::move(pj));
  }
  if (!scriptJson.empty()) {
    nlohmann::json sj = nlohmann::json::parse(scriptJson, nullptr, false);
    if (!sj.is_discarded()) j["script"] = std::move(sj);
  }
  const std::string header = j.dump();

  std::vector<uint8_t> raw;
  raw.reserve(header.size() + map.heights().size() * 2 + map.splatData().size() + 16);
  putU32(raw, static_cast<uint32_t>(header.size()));
  raw.insert(raw.end(), header.begin(), header.end());
  for (uint16_t h : map.heights()) {
    raw.push_back(static_cast<uint8_t>(h & 0xff));
    raw.push_back(static_cast<uint8_t>(h >> 8));
  }
  raw.insert(raw.end(), map.splatData().begin(), map.splatData().end());
  raw.insert(raw.end(), map.oilData().begin(), map.oilData().end());

  mz_ulong compSize = mz_compressBound(static_cast<mz_ulong>(raw.size()));
  std::vector<uint8_t> comp(compSize);
  mz_compress2(comp.data(), &compSize, raw.data(), static_cast<mz_ulong>(raw.size()), MZ_BEST_COMPRESSION);
  comp.resize(compSize);

  std::vector<uint8_t> out = {'L', 'M', 'A', 'P'};
  putU32(out, MAP_FILE_VERSION);
  putU32(out, static_cast<uint32_t>(raw.size()));
  putU32(out, static_cast<uint32_t>(comp.size()));
  out.insert(out.end(), comp.begin(), comp.end());
  return out;
}

bool decodeMap(const std::vector<uint8_t>& bytes, MapFile& out, std::string& error) {
  if (bytes.size() < 16 || std::memcmp(bytes.data(), "LMAP", 4) != 0) {
    error = "not a Legion Classic map file";
    return false;
  }
  const uint32_t version = getU32(&bytes[4]);
  if (version == 0 || version > MAP_FILE_VERSION) {
    error = "map was made by a newer version of the game (format " + std::to_string(version) + ")";
    return false;
  }
  const uint32_t rawSize = getU32(&bytes[8]);
  const uint32_t compSize = getU32(&bytes[12]);
  if (compSize != bytes.size() - 16 || rawSize > 512u * 1024 * 1024) {
    error = "map file is damaged (bad sizes)";
    return false;
  }
  std::vector<uint8_t> raw(rawSize);
  mz_ulong got = rawSize;
  if (mz_uncompress(raw.data(), &got, &bytes[16], compSize) != MZ_OK || got != rawSize) {
    error = "map file is damaged (cannot decompress)";
    return false;
  }

  if (raw.size() < 4) {
    error = "map file is damaged (no header)";
    return false;
  }
  const uint32_t headerLen = getU32(raw.data());
  if (4 + static_cast<size_t>(headerLen) > raw.size()) {
    error = "map file is damaged (header size)";
    return false;
  }
  nlohmann::json j = nlohmann::json::parse(raw.begin() + 4, raw.begin() + 4 + headerLen, nullptr, false);
  if (j.is_discarded()) {
    error = "map file is damaged (header JSON)";
    return false;
  }
  try {
    const int w = j.at("width").get<int>(), h = j.at("height").get<int>();
    if (w < MAP_MIN_SIZE || h < MAP_MIN_SIZE || w > MAP_MAX_SIZE || h > MAP_MAX_SIZE || w % MAP_SIZE_STEP ||
        h % MAP_SIZE_STEP) {
      error = "map has an unsupported size";
      return false;
    }
    Map& m = out.map;
    m.resize(w, h);
    const size_t heightBytes = m.heights().size() * 2;
    const size_t splatBytes = m.splatData().size();
    const size_t oilBytes = version >= 2 ? m.oilData().size() : 0;
    const size_t need = 4 + static_cast<size_t>(headerLen) + heightBytes + splatBytes + oilBytes;
    if (raw.size() != need) {
      error = "map file is damaged (terrain size)";
      return false;
    }
    const uint8_t* p = raw.data() + 4 + headerLen;
    for (size_t i = 0; i < m.heights().size(); ++i) m.heights()[i] = static_cast<uint16_t>(p[i * 2] | (p[i * 2 + 1] << 8));
    std::memcpy(m.splatData().data(), p + heightBytes, splatBytes);
    if (oilBytes) std::memcpy(m.oilData().data(), p + heightBytes + splatBytes, oilBytes);

    m.name = j.value("name", "Untitled");
    m.author = j.value("author", "");
    m.description = j.value("description", "");
    m.setWaterLevel(j.value("waterLevel", uint16_t{0}));
    if (!parseBiome(j.value("biome", std::string("temperate")), m.biome)) m.biome = Biome::Temperate;
    m.supplyPoints.clear();
    for (const auto& pj : j.value("supplyPoints", nlohmann::json::array()))
      if (pj.is_array() && pj.size() == 2) m.supplyPoints.push_back({pj[0].get<int32_t>(), pj[1].get<int32_t>()});
    for (const auto& pj : j.value("props", nlohmann::json::array())) {
      const int kind = pj.at(0).get<int>();
      if (kind < 0 || kind >= static_cast<int>(PropKind::Count)) continue;
      Prop pr{static_cast<PropKind>(kind), pj.at(1).get<uint8_t>(), pj.at(2).get<int32_t>(), pj.at(3).get<int32_t>()};
      if (pj.size() > 4) pr.yaw = static_cast<int16_t>(pj.at(4).get<int>() & ANGLE_MASK);
      m.props().push_back(pr);
    }
    m.marks.clear();
    for (const auto& mj : j.value("marks", nlohmann::json::array())) {
      if (!mj.is_array() || mj.size() < 4) continue;
      const int kind = mj.at(0).get<int>();
      if (kind < 0 || kind >= static_cast<int>(MarkKind::Count)) continue;
      GroundMark g;
      g.kind = static_cast<MarkKind>(kind);
      g.area = mj.at(1).get<int>() == 1;
      g.butt = mj.at(1).get<int>() == 2;  // 9.28b: a line with square ends
      g.halfWidth = mj.at(2).get<int>() / 100.0f;
      g.dir = static_cast<uint8_t>(mj.at(3).get<int>());
      for (size_t i = 4; i + 1 < mj.size(); i += 2) g.pts.push_back({mj[i].get<int>() / 100.0f, mj[i + 1].get<int>() / 100.0f});
      if (g.pts.size() >= 2) m.marks.push_back(std::move(g));
    }
    ++m.marksRevision;
    m.vehicles.clear();
    for (const auto& vj : j.value("vehicles", nlohmann::json::array())) {
      if (!vj.is_object() || !vj.contains("type")) continue;
      MapVehicle v;
      v.type = vj.value("type", std::string());
      v.x = std::clamp(vj.value("x", 0), 0, std::max(0, m.widthLeptons() - 1));
      v.y = std::clamp(vj.value("y", 0), 0, std::max(0, m.heightLeptons() - 1));
      v.yaw = static_cast<int16_t>(vj.value("yaw", 0) & ANGLE_MASK);
      v.turret = static_cast<int16_t>(vj.value("turret", 0) & ANGLE_MASK);
      v.look = static_cast<uint8_t>(std::clamp(vj.value("look", 0), 0, 1));
      if (!v.type.empty()) m.vehicles.push_back(std::move(v));
    }
    m.barriers.clear();
    for (const auto& bj : j.value("barriers", nlohmann::json::array())) {
      if (!bj.is_array() || bj.size() < 4 || !bj.at(3).is_array()) continue;
      const int kind = bj.at(0).get<int>();
      if (kind < 0 || kind >= static_cast<int>(PropKind::Count)) continue;
      Barrier b;
      b.kind = static_cast<PropKind>(kind);
      b.variant = bj.at(1).get<uint8_t>();
      b.closed = bj.at(2).get<int>() != 0;
      const auto& pts = bj.at(3);
      constexpr float L = LEPTONS_PER_TILE;
      for (size_t i = 0; i + 1 < pts.size(); i += 2) b.pts.push_back({pts[i].get<int>() / L, pts[i + 1].get<int>() / L});
      if (bj.size() > 4 && bj.at(4).is_array())
        for (size_t i = 0; i + 1 < bj.at(4).size(); i += 2) b.gates.push_back({bj.at(4)[i].get<int>() / L, bj.at(4)[i + 1].get<int>() / L});
      if (b.pts.size() >= 2) m.barriers.push_back(std::move(b));
    }
    m.railways.clear();
    for (const auto& rj : j.value("railways", nlohmann::json::array())) {
      if (!rj.is_array()) continue;
      Railway r;
      for (size_t i = 0; i + 1 < rj.size(); i += 2)
        r.pts.push_back({rj[i].get<int>() / static_cast<float>(LEPTONS_PER_TILE), rj[i + 1].get<int>() / static_cast<float>(LEPTONS_PER_TILE)});
      if (r.pts.size() >= 2) m.railways.push_back(std::move(r));
    }
    m.dropPropsOffMap();
    m.rebuildBarrierPieces();
    m.rebuildRailPieces();
    out.units.clear();
    for (const auto& uj : j.value("units", nlohmann::json::array())) {
      UnitPlacement u;
      u.type = uj.at("type").get<std::string>();
      u.owner = uj.value("owner", uint8_t{0});
      u.x = uj.at("x").get<int32_t>();
      u.y = uj.at("y").get<int32_t>();
      u.facing = uj.value("facing", uint16_t{0});
      u.health = uj.value("health", -1);
      u.name = uj.value("name", std::string());
      u.flags = uj.value("flags", uint8_t{0});
      u.stance = uj.value("stance", uint8_t{0});
      u.rotated = uj.value("rotated", false);
      u.colour = static_cast<uint8_t>(std::clamp(uj.value("colour", 0), 0, 255));
      out.units.push_back(std::move(u));
    }
    out.players.clear();
    for (const auto& pj : j.value("players", nlohmann::json::array())) {
      if (out.players.size() >= 8) break;
      PlayerSetup p;
      p.name = pj.value("name", "Player " + std::to_string(out.players.size() + 1));
      p.faction = pj.value("faction", "ger");
      p.color = pj.value("color", p.color);
      p.team = static_cast<uint8_t>(pj.value("team", 0) % 8);
      p.active = pj.value("active", false);
      p.human = pj.value("human", true);
      p.startX = pj.value("startX", -1);
      p.startY = pj.value("startY", -1);
      p.credits = pj.value("credits", 5000);
      p.difficulty = static_cast<uint8_t>(std::clamp(pj.value("difficulty", 1), 0, 2));
      AiPersonality per;
      if (parseAiPersonality(pj.value("personality", std::string()), per)) p.personality = static_cast<uint8_t>(per);
      out.players.push_back(std::move(p));
    }
    out.scriptJson = j.contains("script") ? j["script"].dump() : std::string();
    m.recomputeInfo();
    {
      std::vector<std::pair<uint32_t, uint16_t>> mem;
      for (const auto& f : j.value("flooded", nlohmann::json::array()))
        if (f.is_array() && f.size() == 2) mem.push_back({f[0].get<uint32_t>(), f[1].get<uint16_t>()});
      m.setFloodMemory(std::move(mem));
    }
    for (const auto& run : j.value("ice", nlohmann::json::array()))
      if (run.is_array() && run.size() == 3) {
        const int y = run[0].get<int>(), x = run[1].get<int>(), n = run[2].get<int>();
        m.setIce(x, y, x + n - 1, y, true);
      }
  } catch (const nlohmann::json::exception& e) {
    error = std::string("map file is damaged: ") + e.what();
    return false;
  }
  return true;
}

bool saveMap(const std::string& path, const Map& map, const std::vector<UnitPlacement>& units, std::string& error) {
  return saveMap(path, map, units, {}, error);
}

bool saveMap(const std::string& path, const Map& map, const std::vector<UnitPlacement>& units,
             const std::vector<PlayerSetup>& players, std::string& error, const std::string& scriptJson) {
  const std::vector<uint8_t> bytes = encodeMap(map, units, players, scriptJson);
  // Write to a temporary file first, so a crash never leaves a half-written map.
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) {
      error = "cannot write " + path;
      return false;
    }
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!f) {
      error = "disk full or write error: " + path;
      return false;
    }
  }
  std::remove(path.c_str());
  if (std::rename(tmp.c_str(), path.c_str()) != 0) {
    error = "cannot replace " + path;
    return false;
  }
  return true;
}

bool loadMap(const std::string& path, MapFile& out, std::string& error) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    error = "cannot open " + path;
    return false;
  }
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return decodeMap(bytes, out, error);
}

}  // namespace pioneer
