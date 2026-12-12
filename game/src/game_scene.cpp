#include "game_scene.hpp"
#include "pioneer/core/bytes.hpp"
#include "pioneer/sim/savefile.hpp"
#include "net_game.hpp"

#include "encyclopedia.hpp"
#include "game_audio.hpp"
#include "ui_style.hpp"

#include <glad/gl.h>
#include <map>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "pioneer/core/strings.hpp"
#include "pioneer/ui/fonts.hpp"
#include "pioneer/sim/factions.hpp"

#include "editor.hpp"
#include "menus.hpp"
#include "rules_editor.hpp"
#include "pioneer/core/debug_draw.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/core/rng.hpp"
#include "pioneer/math/iso.hpp"

using namespace pioneer;

namespace legion {

namespace {
constexpr float kEdgeScrollPx = 6.0f;
constexpr float kScrollSpeed = 1100.0f;  // screen pixels per second
constexpr float kPxPerUnit = iso::HEIGHT_PX_PER_TILE / HEIGHT_UNITS_PER_TILE;

ImVec4 toImVec(uint32_t c) {
  return ImVec4((c & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, ((c >> 16) & 0xff) / 255.0f, 1.0f);
}
}  // namespace

namespace {
std::array<PlayerSetup, MAX_PLAYERS> defaultPlayers() {
  const uint32_t colors[MAX_PLAYERS] = {rgba8(196, 58, 44),  rgba8(52, 96, 196),  rgba8(66, 160, 72),
                                        rgba8(214, 184, 62), rgba8(220, 120, 40), rgba8(132, 72, 180),
                                        rgba8(60, 170, 170), rgba8(210, 210, 200)};
  std::array<PlayerSetup, MAX_PLAYERS> p;
  for (int i = 0; i < MAX_PLAYERS; ++i) {
    p[static_cast<size_t>(i)].name = "Player " + std::to_string(i + 1);
    p[static_cast<size_t>(i)].faction = i % 2 ? "rus" : "ger";
    p[static_cast<size_t>(i)].color = colors[i];
    p[static_cast<size_t>(i)].team = static_cast<uint8_t>(i);
  }
  p[0].name = "Germany";
  p[0].active = true;
  p[1].name = "Russia";
  p[1].active = true;
  return p;
}
}  // namespace

GameScene::GameScene(App& app, SceneOptions opt) : app_(app), opt_(opt) {
  players_ = defaultPlayers();
  for (int i = 0; i < MAX_PLAYERS; ++i) teamColors_[static_cast<size_t>(i)] = players_[static_cast<size_t>(i)].color;
  showHelp_ = opt.showHelp;
  showDebug_ = opt.showDebug;
}

GameScene::~GameScene() {
  if (net_) net_->leave("closed the game");
  net_.reset();
  saveInterfaceScripts();
  uiLuaEvents_ = {};
  shutdownDevTools();
  if (cursorArrow_) SDL_DestroyCursor(cursorArrow_);
  if (cursorCross_) SDL_DestroyCursor(cursorCross_);
}

bool GameScene::init(const std::string& contentDir, std::string& error) {
  contentDir_ = contentDir;
  // Settings first: they say which mods to load and whether to use the art pack.
  const bool firstStart = !settings_.load(app_.userDir() + "settings.json");
  if (!loadRules(error)) {
    if (settings_.mods.empty()) return false;
    // A broken mod must not keep the game from starting: start without mods and say why.
    const std::string why = error;
    settings_.mods.clear();
    if (!loadRules(error)) return false;
    modWarnings_ += "The mods were switched off: " + why + "\n";
    PNR_WARN("Mods switched off: %s", why.c_str());
  }
  // The interface's fonts come from the content (a mod may bring its own), at the size the player chose.
  pioneer::ui::loadFonts(*content_.fileSystem(), 17.0f);  // 9.27: bigger text everywhere (was 15 px at 100 %)
  pioneer::ui::setScale(opt_.uiScale > 0 ? opt_.uiScale : settings_.uiScale);
  // The interface's words, in the player's language over English (mods add their own).
  {
    std::string why;
    if (!pioneer::loc::strings().load(*content_.fileSystem(), settings_.language, &why) && !why.empty())
      PNR_WARN("Language '%s': %s", settings_.language.c_str(), why.c_str());
  }
  initInterfaceScripts();
  if (!app_.offscreen()) {
    // Where tool windows were left (and how they were docked) is remembered between runs.
    layoutPath_ = app_.userDir() + "layout.ini";
    ImGui::GetIO().IniFilename = layoutPath_.c_str();
  }
  const ArtOptions artOpt = artOptions();
  artPack_ = !artOpt.packDirs.empty();
  if (!buildPlaceholderArt(art_, error, artOpt)) return false;
  if (!renderer_.init(error)) return false;
  if (!terrain_.init(error)) return false;
  if (!meshes_.init(error)) return false;
  initGraphics();  // what the card can do, post-processing, the preset (and the shadow map at its size)
  renderer_.setAtlas(art_.pages, art_.frames);
  frameMesh_.assign(art_.frames.size(), -2);
  renderer_.setWhiteFrame(art_.white);
  if (std::getenv("LEGION_MESH_ALL")) {
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < art_.frames.size(); ++i) meshOf(static_cast<int>(i));
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    PNR_INFO("Meshed %zu models in %.0f ms: %.1f MB, %.0fk triangles", meshes_.meshCount(), ms, meshes_.vertexBytes() / 1048576.0,
             meshes_.vertexBytes() / 20.0 / 3.0 / 1000.0);
  }

  if (!pickUnitArt(error)) return false;
  loadCampaigns();
  // Sound: base content then each mod's audio folder (a mod's file replaces the game's).
  GameAudio::sCapture = !opt_.showcaseAudio.empty();
  audio_ = std::make_unique<GameAudio>();
  if (!opt_.noSound && (!app_.offscreen() || opt_.forceSound)) {
    std::string aerr;
    if (!audio_->init(content_.all("audio/"), aerr)) PNR_WARN("Sound off: %s", aerr.c_str());
    ui::setClickSound([this](bool tab) { audio_->ui(tab ? "ui_tab" : "ui_click"); });
  }
  fx_.init(&art_, &unitArt_, &types_, &weapons_, [](float lx, float ly) { return iso::worldToScreen(lx, ly); },
           [this](float lx, float ly) { return map_.heightAt(lx, ly) * kPxPerUnit; });
  if (!app_.offscreen()) {
    cursorArrow_ = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    cursorCross_ = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
  }

  mapsDir_ = app_.userDir() + "maps/";
  savesDir_ = app_.userDir() + "saves/";
  replaysDir_ = app_.userDir() + "replays/";
  std::error_code ec;
  for (const std::string& d : {mapsDir_, savesDir_, replaysDir_}) std::filesystem::create_directories(d, ec);
  if (firstStart) {
    showHelp_ = opt_.showHelp;  // first start: show the controls once
    settings_.save(app_.userDir() + "settings.json");
  } else {
    showHelp_ = false;
  }
  applySettings();
  initDevTools();
  watchContent();
  editor_ = std::make_unique<Editor>(*this);
  sidebar_ = std::make_unique<Sidebar>(*this);
  menus_ = std::make_unique<Menus>(*this);
  encyclopedia_ = std::make_unique<Encyclopedia>(*this);
  rulesEditor_ = std::make_unique<RulesEditor>(*this);

  cam_.setViewport(app_.pixelWidth(), app_.pixelHeight());
  cam_.set3D(settings_.view3D && !opt_.classic);
  if (cam_.is3D()) {
    cam_.setZoom3D(opt_.zoom);
    if (opt_.yaw > -999) cam_.setYaw(opt_.yaw * 0.01745329f);
    if (opt_.pitch > -999) cam_.setPitch(opt_.pitch * 0.01745329f);
  } else if (opt_.zoom >= 2.0f) {
    cam_.zoomStep(+1, {0, 0}), cam_.zoomStep(+1, {0, 0});
  } else if (opt_.zoom <= 0.5f) {
    cam_.zoomStep(-1, {0, 0});
  }

  speed_ = std::clamp(opt_.speed, 0.25f, 16.0f);
  if (opt_.showMenu) {
    startAttract();
  } else if (opt_.aiBattle || opt_.flowSelfTest || opt_.monkey > 0) {
    SkirmishSetup s;
    s.seed = opt_.seed;
    s.biome = opt_.biome;
    s.mapSize = opt_.mapSize;
    s.layout = opt_.layout;
    s.sides[0] = {true, opt_.side == 1 ? "rus" : "ger", opt_.flowSelfTest || opt_.monkey > 0, 2, 0, rgba8(196, 58, 44)};
    s.sides[1] = {true, "rus", false, 2, 1, rgba8(52, 96, 196)};
    if (opt_.sides == 3) {  // every side for itself
      s.sides[2] = {true, "gbr", false, 2, 2, rgba8(220, 180, 40)};
    } else if (opt_.sides >= 4) {
      s.sides[2] = {true, "ger", false, 2, 0, rgba8(220, 180, 40)};
      s.sides[3] = {true, "rus", false, 2, 1, rgba8(60, 170, 80)};
    }
    if (opt_.ffa)  // --ffa: every side for itself (four of them with --sides 4)
      for (size_t i = 0; i < s.sides.size(); ++i) s.sides[i].team = static_cast<int>(i);
    // --factions gbr,rus[,ger,gbr]: who plays each side.
    {
      size_t i = 0, at = 0;
      const std::string& f = opt_.factions;
      while (at < f.size() && i < s.sides.size()) {
        const size_t comma = std::min(f.find(',', at), f.size());
        const std::string id = f.substr(at, comma - at);
        if (types_.factions().find(id) >= 0) s.sides[i].faction = id;
        ++i;
        at = comma + 1;
      }
    }
    // --personalities blitz,raider[,..]: how each computer side makes war (9.20).
    {
      size_t i = 0, at = 0;
      const std::string& f = opt_.personalities;
      while (at < f.size() && i < s.sides.size()) {
        const size_t comma = std::min(f.find(',', at), f.size());
        AiPersonality per;
        if (parseAiPersonality(f.substr(at, comma - at), per)) s.sides[i].personality = static_cast<int>(per);
        ++i;
        at = comma + 1;
      }
    }
    startSkirmish(s);
    speed_ = std::clamp(opt_.speed, 0.25f, 16.0f);  // (a new skirmish starts at 1x: --speed asks for more)
    if (opt_.bench > 0) {
      runBench();
      quit_ = true;
    }
    if (opt_.side >= 0 && opt_.side < MAX_PLAYERS && players_[opt_.side].active) {
      setPlayer(static_cast<uint8_t>(opt_.side));
      if (players_[player_].startX >= 0) centerOn({players_[player_].startX, players_[player_].startY});
    }
  } else if (!opt_.loadMap.empty()) {
    MapFile f;
    if (!loadMap(opt_.loadMap, f, error)) return false;
    currentMapPath_ = opt_.loadMap;
    replaceWorld(std::move(f));
  } else {
    MapFile f;
    f.map.resize(opt_.mapSize, opt_.mapSize);
    f.map.generate(static_cast<Biome>(opt_.biome), opt_.seed, opt_.layout);
    f.map.name = "Random countryside";
    addTownBuildings(f);
    replaceWorld(std::move(f));
    setupStartingArmies();
    sim_->tick();  // apply the spawn commands
    beginRecording();
  }
  if (!opt_.showMenu) menus_->close();
  if (opt_.startInEditor) editor_->setActive(true);
  if (opt_.editorTab >= 0) editor_->showTab(opt_.editorTab, opt_.editorPage);
  if (opt_.missionMaker >= 0) {
    editor_->openMissionMaker(false);
    if (opt_.makerKind >= 0) editor_->makerDemo(opt_.makerKind, opt_.makerTrigger);
    if (!opt_.makerPack.empty()) {
      std::string zip, err;
      if (!editor_->makerPackTest(opt_.makerPack, zip, err)) PNR_WARN("--maker-pack: %s", err.c_str());
    }
    editor_->setMakerPage(opt_.missionMaker);
    if (!opt_.makerScene.empty()) editor_->makerSceneDemo(opt_.makerScene, opt_.makerSceneAt, opt_.makerSceneTest);
    if (opt_.makerSetPieces) editor_->makerSetPiecesDemo(opt_.makerSetPieces == 2);
    if (opt_.coreDemo) {
      // A company of six (one wounded) for a mission with four slots, in the demo mission (screenshots of 9.24).
      CoreForce f;
      const std::string a = players_[0].faction;
      f.units = {{"u1", a + "_rifleman", "Sgt Weber", 720, 7, false, 1, {"Gallantry Star", "Valour Cross", "Steadfast Ribbon", "Campaign Bar"}},
                 {"u2", a + "_mg_team", "Kranz and Ott", 340, 4, false, 0, {"Gallantry Star", "Steadfast Ribbon"}},
                 {"u3", a + "_rifleman", "Pvt Hahn", 120, 2, true, 1, {"Wound Badge"}},
                 {"u4", a + "_at_team", "Lt Brandt's team", 60, 1, false, 0, {}},
                 {"u5", a + "_rifleman", "Recruit 5", 0, 0, false, 0, {}},
                 {"u6", a + "_mg_team", "Recruit 6", 0, 0, false, 0, {}}};
      f.emblem = "pine";
      progress_.core["core_demo"] = f;
      campaignId_ = "core_demo";
      missionIndex_ = 0;
      scenario_.coreSlots = 4;
      scenario_.veterancy = true;
      editor_->setActive(false);
      coreDemo_ = true;
      beginDeployment();
    }
    if (opt_.makerWizard >= 0) editor_->showMakerWizard(opt_.makerWizard);
    if (opt_.makerTour >= 0) editor_->startMakerTour(opt_.makerTour);
  }
  if (!opt_.encyclopedia.empty()) encyclopedia_->open(types_.find(opt_.encyclopedia));
  if (!opt_.tool.empty()) {
    const size_t colon = opt_.tool.find(':');
    const std::string which = opt_.tool.substr(0, colon), arg = colon == std::string::npos ? "" : opt_.tool.substr(colon + 1);
    if (which == "rules") {
      rulesEditor_->open();
      if (!arg.empty()) rulesEditor_->select(types_.find(arg) >= 0 && types_.get(types_.find(arg)).isStructure() ? RulesEditor::Buildings
                                             : types_.find(arg) >= 0 ? RulesEditor::Units : RulesEditor::Weapons, arg);
    } else if (which == "mods") {
      menus_->showMods();
    }
  }
  auto split = [](const std::string& s) {
    const size_t c = s.find(':');
    return std::pair<std::string, int>{s.substr(0, c), c == std::string::npos ? 0 : std::atoi(s.c_str() + c + 1)};
  };
  if (!opt_.campaign.empty()) {
    const auto [id, n] = split(opt_.campaign);
    if (n > 0) menus_->openBriefing(id, n - 1);
    else menus_->openCampaign(id);
  }
  if (!opt_.mission.empty()) {
    const auto [id, n] = split(opt_.mission);
    std::string err;
    if (!startMission(id, std::max(1, n) - 1, err)) PNR_WARN("--mission %s: %s", opt_.mission.c_str(), err.c_str());
    else menus_->close();
  }
  PNR_INFO("Map %dx%d, %zu props, %zu units", map_.width(), map_.height(), map_.props().size(), sim_->unitCount());
  return true;
}

// Men in the selection (or in the selected buildings and trenches) come out.
void GameScene::evacuateSelection() {
  pruneSelection();
  if (selection_.empty()) return;
  Command c;
  c.type = CommandType::Unload;
  c.player = player_;
  c.units = selection_;
  queueOrder(std::move(c));
}

bool GameScene::selectionCanFire() const {
  Registry& reg = sim_->registry();
  for (Entity e : selection_)
    if (reg.alive(e) && reg.has<CCombat>(e) && reg.get<CUnit>(e).owner == player_ &&
        !types_.get(reg.get<CUnit>(e).type).weapons.empty())
      return true;
  return false;
}

void GameScene::startAttackGround() {
  pruneSelection();
  attackGroundMode_ = selectionCanFire();
  attackMoveMode_ = false;
  if (sidebar_) sidebar_->cancel();
}

std::vector<int> GameScene::selectionAbilities() const {
  std::vector<int> out;
  Registry& reg = sim_->registry();
  for (Entity e : selection_) {
    if (!reg.alive(e) || reg.get<CUnit>(e).owner != player_) continue;
    for (int a : types_.get(reg.get<CUnit>(e).type).abilities)
      if (std::find(out.begin(), out.end(), a) == out.end() && out.size() < static_cast<size_t>(kMaxAbilities)) out.push_back(a);
  }
  return out;
}

void GameScene::useAbility(int ability) {
  pruneSelection();
  if (ability < 0 || static_cast<size_t>(ability) >= types_.abilities().size()) return;
  const AbilityDef& ab = types_.abilities().get(ability);
  if (abilityNeedsTarget(ab.kind)) {
    abilityMode_ = ability;
    attackMoveMode_ = attackGroundMode_ = false;
    if (sidebar_) sidebar_->cancel();
    return;
  }
  Command c;
  c.type = CommandType::UseAbility;
  c.player = player_;
  c.units = selection_;
  c.unitType = static_cast<uint16_t>(ability);
  queueOrder(std::move(c));
}

void GameScene::retreatSelection() {
  pruneSelection();
  if (selection_.empty()) return;
  Command c;
  c.type = CommandType::Retreat;
  c.player = player_;
  c.units = selection_;
  queueOrder(std::move(c));
  showStatus("Falling back", 2);
  if (audio_) audio_->onOrder(false, 0, 0, 0, 0);
}

// Lorries (9.26): the selected infantry either ride on long marches (as usual) or keep to their feet. If any of them
// are set to walk, they all go back to riding; else they all walk (and get down now).
int GameScene::selectionLorries() const {
  Registry& reg = sim_->registry();
  int men = 0, walking = 0;
  for (Entity e : selection_) {
    if (!reg.alive(e) || !reg.has<CUnit>(e)) continue;
    const CUnit& u = reg.get<CUnit>(e);
    if (u.owner != player_ || !types_.get(u.type).infantry()) continue;
    ++men;
    if (const CCondition* c = reg.pool<CCondition>().tryGet(e.index); c && (c->flags & CCondition::kStayOnFoot)) ++walking;
  }
  return men == 0 ? -1 : walking > 0 ? 0 : 1;
}

void GameScene::toggleLorries() {
  pruneSelection();
  const int now = selectionLorries();
  if (now < 0) return;
  Command c;
  c.type = CommandType::SetMounted;
  c.player = player_;
  c.units = selection_;
  c.amount = now == 0 ? 2 : 0;
  queueOrder(std::move(c));
  showStatus(now == 0 ? "Lorries for long marches" : "On foot", 2);
}

void GameScene::jumpToAlert() {
  if (alerts_.empty()) {
    showStatus("No recent attacks", 1.5f);
    return;
  }
  // Newest first; pressing again goes to the one before.
  const Alert a = alerts_.back();
  alerts_.pop_back();
  alerts_.insert(alerts_.begin(), a);
  centerOn({static_cast<int32_t>(a.at.x), static_cast<int32_t>(a.at.y)});
}

bool GameScene::selectionCanEvacuate() const {
  Registry& reg = sim_->registry();
  for (Entity e : selection_) {
    if (!reg.alive(e)) continue;
    if (reg.has<CGarrisoned>(e)) return true;
    if (const CGarrison* g = reg.pool<CGarrison>().tryGet(e.index); g && !g->occupants.empty()) return true;
  }
  return false;
}

void GameScene::openEncyclopedia(int type) {
  // With nothing pointed at, open on the first selected unit.
  if (type < 0 && !selection_.empty() && sim_->registry().alive(selection_.front()))
    type = sim_->registry().get<CUnit>(selection_.front()).type;
  encyclopedia_->open(type);
}

void GameScene::replaceWorld(MapFile&& file, bool keepCamera) {
  const Vec2f camera = cam_.is3D() ? cameraFocus() : cam_.center();
  selection_.clear();
  for (auto& g : groups_) g.clear();
  markers_.clear();
  fx_.clear();
  wear_.clear();
  wearTick_ = 0;
  wearHash_ = 0;
  map_ = std::move(file.map);
  map_.recomputeInfo();
  {
    std::string err;
    if (!pickUnitArt(err)) PNR_WARN("%s", err.c_str());
  }
  sim_ = std::make_unique<Simulation>(map_, types_, weapons_, opt_.seed);
  sim_->setFlags(std::move(nextFlags_));
  nextFlags_.clear();
  if (nextStartPhase_ > 0) sim_->startAtPhase(nextStartPhase_);  // a Mission Maker test from a later phase
  nextStartPhase_ = 0;
  terrain_.setMap(map_);
  if (audio_) {
    audio_->setBiome(map_.biome);
    audio_->setMap(&map_);
    if (mode_ != Mode::Menu) audio_->newBattle();
  }
  players_ = defaultPlayers();
  for (size_t i = 0; i < file.players.size() && i < players_.size(); ++i) players_[i] = file.players[i];
  if (nextDifficulty_ >= 0) {
    // A campaign mission at the chosen difficulty: the script's scaled
    // reinforcements follow it, and enemy computers play a step easier or
    // harder, unless the mission says they don't (9.21: difficulty done once).
    sim_->setMissionDifficulty(static_cast<uint8_t>(nextDifficulty_));
    bool computerFollows = true;
    if (!file.scriptJson.empty()) {
      const nlohmann::json sj = nlohmann::json::parse(file.scriptJson, nullptr, false);
      if (sj.is_object()) computerFollows = sj.value("computer_follows_difficulty", true);
    }
    const int shift = computerFollows ? nextDifficulty_ - 1 : 0;  // off: the computers keep the level the mission gives them
    uint8_t humanTeam = 255;
    for (const PlayerSetup& p : players_)
      if (p.active && p.human && humanTeam == 255) humanTeam = p.team;
    for (PlayerSetup& p : players_)
      if (p.active && !p.human && p.team != humanTeam)
        p.difficulty = static_cast<uint8_t>(std::clamp(static_cast<int>(p.difficulty) + shift, 0, 2));
  }
  applyPlayers();
  // Command the first human side (or keep the current one when it's still in play).
  if (!keepCamera || !players_[player_].active) {
    int pick = -1;
    for (uint8_t i = 0; i < MAX_PLAYERS && pick < 0; ++i)
      if (players_[i].active && players_[i].human) pick = i;
    for (uint8_t i = 0; i < MAX_PLAYERS && pick < 0; ++i)
      if (players_[i].active) pick = i;
    if (pick >= 0 && (!keepCamera || !players_[player_].active)) player_ = static_cast<uint8_t>(pick);
  }
  // Units exactly as saved: position, facing and health; then, in the same
  // tick, the names, script flags and stances missions give them.
  {
    constexpr uint32_t kPlacedTag = 0x504C4344;  // "PLCD"
    Command c;
    c.type = CommandType::SpawnList;
    c.tag = kPlacedTag;
    std::vector<Command> tags;
    for (const UnitPlacement& u : file.units) {
      const int t = types_.find(u.type);
      if (t < 0) {
        PNR_WARN("Map uses unknown unit type '%s' - skipped", u.type.c_str());
        continue;
      }
      if (!u.name.empty() || u.flags || u.stance || u.colour) {
        Command tag;
        tag.type = CommandType::TagUnits;
        tag.player = NEUTRAL_OWNER;
        tag.tag = kPlacedTag;
        tag.indexBase = static_cast<uint32_t>(c.spawns.size());
        tag.text = u.name;
        tag.count = 0xFF;
        tag.amount = u.flags;
        tag.radius = u.stance ? u.stance + 1 : 0;
        tag.unitType = u.colour ? static_cast<uint16_t>(u.colour + 1) : 0;  // 9.29: a building's colour wash
        tags.push_back(std::move(tag));
      }
      c.spawns.push_back({static_cast<uint16_t>(t), u.owner, {u.x, u.y}, static_cast<Angle>(u.facing | (u.rotated ? kExactYaw : 0)), u.health});
    }
    if (!c.spawns.empty()) sim_->queue(std::move(c));
    for (Command& t : tags) sim_->queue(std::move(t));
  }
  // Computer players and the scenario script.
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    if (!players_[i].active || players_[i].human) continue;
    Command c;
    c.type = CommandType::SetController;
    c.player = i;
    c.amount = players_[i].difficulty;
    if (players_[i].personality < static_cast<uint8_t>(AiPersonality::Count)) c.radius = players_[i].personality + 1;
    sim_->queue(std::move(c));
  }
  if (!file.scriptJson.empty()) {
    const nlohmann::json sj = nlohmann::json::parse(file.scriptJson, nullptr, false);
    scenario_ = sj.is_discarded() ? ScenarioScript{} : scriptFromJson(sj, &types_);
  } else {
    scenario_ = ScenarioScript{};
  }
  sim_->setScript(scenario_, false);
  messages_.clear();
  banner_.clear();
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    Command c;
    c.type = CommandType::SetCredits;
    c.player = i;
    c.amount = players_[i].credits;
    sim_->queue(std::move(c));
  }
  sim_->tick();  // apply teams, supplies and spawns
  updateCameraBounds();
  if (keepCamera) {
    if (cam_.is3D()) focusCamera(camera);
    else cam_.setCenter(camera);
  } else {
    const PlayerSetup& me = players_[player_];
    if (me.startX >= 0) centerOn({me.startX, me.startY});
    else centerOn({map_.widthLeptons() / 2, map_.heightLeptons() / 2});
  }
  // What a mission's script did on its very first tick (radio, camera, music, cinematic).
  for (const SimEvent& ev : sim_->events())
    switch (ev.type) {
      case EventType::ScriptMessage: case EventType::ObjectivesChanged: case EventType::CameraTo: case EventType::Hint:
      case EventType::Highlight: case EventType::Transmission: case EventType::CinematicChanged: case EventType::CameraPan:
      case EventType::PlaySound: case EventType::PlayMusic: case EventType::PlayAreaChanged:
      case EventType::SequenceStarted: case EventType::SequenceEnded: case EventType::SceneEffect:
        announce(ev);
        break;
      default:
        break;
    }
  if (editor_) editor_->onWorldReplaced();
  if (sidebar_) sidebar_->cancel();
  if (!restoringCheckpoint_) {
    checkpoint_.clear();
    checkpointPhase_ = -1;
    // Begun at a later phase (a Mission Maker test): that is the first checkpoint.
    const int ph = sim_->missionPhase();
    if (mode_ == Mode::Game && ph > 0 && ph < static_cast<int>(scenario_.phases.size()))
      takeCheckpoint(ph, scenario_.phases[static_cast<size_t>(ph)].name);
  }
  lostMission_ = false;
  chutes_.clear();
  brokeShownAt_ = -100.0f;
  photoMode_ = false;
  followUnit_ = {};
  followAction_ = false;
  actionHeat_ = 0;
  heardStrikes_.clear();
  bombsHeard_.clear();
  crashed_.clear();
  beginRecording();
}

void GameScene::applyPlayers() {
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    PlayerSetup& p = players_[i];
    p.color |= 0xFF000000u;
    teamColors_[i] = ui::sideColour(p.color, i);
    if (sim_) {
      Command c;
      c.type = CommandType::SetTeam;
      c.player = i;
      c.count = p.team;
      sim_->queue(std::move(c));
    }
  }
}

void GameScene::setPlayer(uint8_t p) {
  if (p >= MAX_PLAYERS) return;
  player_ = p;
  selection_.clear();
  attackMoveMode_ = false;
  showStatus("Now commanding " + players_[p].name + " (you see what they see)", 2.5f);
}

void GameScene::takeSnapshot() {
  snapshot_ = std::make_unique<MapFile>();
  snapshot_->map = map_;
  snapshot_->units = exportUnits();
  snapshot_->players = playerList();
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) snapshot_->players[i].credits = sim_->playerState(i).credits;
  showStatus("Snapshot taken: " + std::to_string(snapshot_->units.size()) + " units", 2.5f);
}

void GameScene::restoreSnapshot() {
  if (!snapshot_) return;
  MapFile copy;
  copy.map = snapshot_->map;
  copy.units = snapshot_->units;
  copy.players = snapshot_->players;
  const uint8_t me = player_;
  const uint64_t t0 = SDL_GetTicksNS();
  replaceWorld(std::move(copy), true);
  PNR_INFO("Snapshot restored in %.0f ms", (SDL_GetTicksNS() - t0) / 1e6);
  if (players_[me].active) player_ = me;
  showStatus("Snapshot restored", 2.5f);
}

std::vector<UnitPlacement> GameScene::exportUnits() {
  std::vector<UnitPlacement> out;
  Registry& reg = sim_->registry();
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    // Civilians come from the mission's civilian zones each time it starts (9.24): never placed units.
    if (sim_->scriptFlags(reg.handle(e)) & kScriptCivilian) continue;
    const CPosition& p = reg.pool<CPosition>().get(e);
    UnitPlacement pl{types_.get(u.type).id, u.owner, p.x, p.y, reg.pool<CFacing>().get(e).angle, u.health};
    const Entity h = reg.handle(e);
    pl.name = sim_->unitName(h);
    pl.flags = sim_->scriptFlags(h);
    pl.stance = static_cast<uint8_t>(u.stance);
    if (const CStructure* st = reg.pool<CStructure>().tryGet(e); st && st->turned) {  // 9.28: turned to its street
      pl.facing = st->yaw;
      pl.rotated = true;
    }
    if (const CStructure* st = reg.pool<CStructure>().tryGet(e)) pl.colour = st->colour;  // 9.29
    out.push_back(std::move(pl));
  }
  return out;
}

void GameScene::showStatus(const std::string& text, float seconds) {
  status_ = text;
  statusTime_ = seconds;
}

// Showcase: fast-forward into the game, then record it at normal speed with
// the camera easing to wherever the fiercest fighting is.
void GameScene::showcaseStep(float dt) {
  showTime_ += dt;
  paused_ = false;
  std::erase_if(hot_, [&](const Hot& h) { return showTime_ - h.t > 6.0f; });
  if (showPhase_ == 0) {
    speed_ = 16;
    if (sim_->tickCount() < static_cast<uint32_t>(opt_.showcaseWarm)) return;
    speed_ = 1;
    showPhase_ = 1;
    if (opt_.cinematic) {
      photoMode_ = true;  // the battlefield alone: no interface, rings or markers
      selection_.clear();
    }
    const int fps = app_.frameRate();
    if (!opt_.showcaseNoVideo) app_.startRecording(opt_.showcase, std::max(1, fps / 30), 30);  // 30 fps of game time
    if (!opt_.showcaseAudio.empty() && audio_ && audio_->live()) {
      showAudio_ = std::fopen(opt_.showcaseAudio.c_str(), "wb");
      audio_->mixer().setBusVolume(audio::Bus::Music, 0.0f);  // the film brings its own
      audio_->mixer().setBusVolume(audio::Bus::Ui, 0.0f);
    }
  }
  ++showFrames_;
  if (showAudio_) {  // this frame's share of the sound, in step with the picture
    const int rate = audio_->mixer().sampleRate();
    const int fps = app_.frameRate();
    const int frames = static_cast<int>(static_cast<int64_t>(showFrames_) * rate / fps - static_cast<int64_t>(showFrames_ - 1) * rate / fps);
    std::vector<float> buf(static_cast<size_t>(frames) * 2);
    audio_->mixer().mix(buf.data(), frames);
    std::fwrite(buf.data(), sizeof(float), buf.size(), showAudio_);
  }
  if (showFrames_ >= opt_.showcaseSeconds * app_.frameRate()) {
    app_.stopRecording();
    if (showAudio_) std::fclose(showAudio_);
    showAudio_ = nullptr;
    quit_ = true;
    return;
  }
  // A new place to look every eight seconds, or when it has gone quiet here.
  const int32_t T = LEPTONS_PER_TILE;
  const float hold = opt_.cinematic ? 7.0f : 8.0f;
  int hereCount = 0;
  for (const Hot& h : hot_)
    if (showFocus_.x >= 0 && std::abs(h.at.x - showFocus_.x) < 10 * T && std::abs(h.at.y - showFocus_.y) < 10 * T) ++hereCount;
  if (showTime_ - showFocusAt_ > hold || (showTime_ - showFocusAt_ > 3.0f && hereCount == 0) || showFocus_.x < 0) {
    int best = 0;
    Vec2i pick{-1, -1};
    for (const Hot& a : hot_) {
      int n = 0;
      for (const Hot& b : hot_) n += std::abs(a.at.x - b.at.x) < 10 * T && std::abs(a.at.y - b.at.y) < 10 * T;
      if (n > best) best = n, pick = a.at;
    }
    if (pick.x < 0 && showFocus_.x < 0) pick = {players_[player_].startX, players_[player_].startY};
    // A film stays with a fight until somewhere else is clearly fiercer (or here has gone quiet).
    if (opt_.cinematic && showFocus_.x >= 0 && hereCount > 0 && best < hereCount * 3 / 2 + 2) pick = {-1, -1};
    if (pick.x >= 0) {
      if (opt_.cinematic && showFocus_.x < 0) focusCamera({static_cast<float>(pick.x), static_cast<float>(pick.y)});  // open on the fight
      showFocus_ = {static_cast<float>(pick.x), static_cast<float>(pick.y)};
      showFocusAt_ = showTime_;
      // Select our men there, as a player would.
      selection_.clear();
      for (uint32_t e : sim_->registry().pool<CUnit>().entities()) {
        if (opt_.cinematic) break;
        const CUnit& u = sim_->registry().pool<CUnit>().get(e);
        const CPosition& p = sim_->registry().pool<CPosition>().get(e);
        if (u.owner == player_ && !types_.get(u.type).isStructure() && std::abs(p.x - pick.x) < 9 * T && std::abs(p.y - pick.y) < 9 * T)
          selection_.push_back(sim_->registry().handle(e));
      }
    }
  }
  if (showFocus_.x >= 0 && cam_.is3D()) {
    const Vec2f c = cameraFocus();
    // A film eases more gently, and circles slowly round what it watches.
    const float k = std::min(1.0f, dt * (opt_.cinematic ? 0.55f : 1.1f));
    focusCamera({c.x + (showFocus_.x - c.x) * k, c.y + (showFocus_.y - c.y) * k});
    if (opt_.cinematic) {
      cam_.rotate(dt * 0.07f, 0.0f);
      cam_.setZoom3D(opt_.zoom * (1.0f + 0.12f * std::sin(showTime_ * 0.3f)));  // drifting in and out
    }
  } else if (showFocus_.x >= 0) {
    const Vec2f want = groundToScreenWorld(showFocus_.x, showFocus_.y);
    const Vec2f c = cam_.center();
    const float k = std::min(1.0f, dt * 1.1f);
    cam_.setCenter({c.x + (want.x - c.x) * k, c.y + (want.y - c.y) * k});
  }
}

// Crash hunting: random mouse and keyboard input, as a restless player would
// give it. Never quits, saves or opens files.
void GameScene::monkeyStep() {
  auto rnd = [&](uint32_t n) {
    monkeyRng_ = monkeyRng_ * 1664525u + 1013904223u;
    return n ? (monkeyRng_ >> 8) % n : 0u;
  };
  const float W = static_cast<float>(app_.pixelWidth()), H = static_cast<float>(app_.pixelHeight());
  if (rnd(120) == 0) {  // look at something of ours again
    std::vector<Vec2i> mine;
    for (uint32_t e : sim_->registry().pool<CUnit>().entities())
      if (sim_->registry().pool<CUnit>().get(e).owner == player_)
        mine.push_back({sim_->registry().pool<CPosition>().get(e).x, sim_->registry().pool<CPosition>().get(e).y});
    if (!mine.empty()) centerOn(mine[rnd(static_cast<uint32_t>(mine.size()))]);
  }
  for (int i = 0; i < opt_.monkey; ++i) {
    SDL_Event e{};
    const uint32_t what = rnd(100);
    // Keep the cursor mostly on the battlefield, sometimes on the sidebar.
    const float x = rnd(4) == 0 ? W - 1 - static_cast<float>(rnd(280)) : static_cast<float>(rnd(static_cast<uint32_t>(W - 300)));
    const float y = static_cast<float>(rnd(static_cast<uint32_t>(H)));
    if (what < 45) {
      e.type = SDL_EVENT_MOUSE_MOTION;
      e.motion.x = x;
      e.motion.y = y;
      SDL_WarpMouseInWindow(nullptr, x, y);
      SDL_PushEvent(&e);
    } else if (what < 80) {
      const uint8_t button = rnd(3) == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
      e.type = SDL_EVENT_MOUSE_MOTION;
      e.motion.x = x;
      e.motion.y = y;
      SDL_PushEvent(&e);
      e = SDL_Event{};
      e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
      e.button.button = button;
      e.button.down = true;
      e.button.clicks = static_cast<uint8_t>(1 + (rnd(5) == 0));
      e.button.x = x;
      e.button.y = y;
      SDL_PushEvent(&e);
      // Sometimes a drag.
      const float x2 = rnd(3) == 0 ? x + static_cast<float>(rnd(300)) - 150 : x;
      const float y2 = rnd(3) == 0 ? y + static_cast<float>(rnd(200)) - 100 : y;
      e = SDL_Event{};
      e.type = SDL_EVENT_MOUSE_MOTION;
      e.motion.x = x2;
      e.motion.y = y2;
      SDL_PushEvent(&e);
      e = SDL_Event{};
      e.type = SDL_EVENT_MOUSE_BUTTON_UP;
      e.button.button = button;
      e.button.x = x2;
      e.button.y = y2;
      SDL_PushEvent(&e);
    } else if (what < 85) {
      e.type = SDL_EVENT_MOUSE_WHEEL;
      e.wheel.y = rnd(2) ? 1.0f : -1.0f;
      e.wheel.mouse_x = x;
      e.wheel.mouse_y = y;
      SDL_PushEvent(&e);
    } else {
      // A bound action, but never the menu, the editor, screenshots or fullscreen.
      const InputAction a = static_cast<InputAction>(rnd(ACTION_COUNT));
      if (a == InputAction::Menu || a == InputAction::Editor || a == InputAction::Screenshot ||
          a == InputAction::Debug || a == InputAction::Pause || a == InputAction::SpeedDown)
        continue;
      const KeyCombo& k = settings_.keys[static_cast<size_t>(a)][rnd(2)];
      if (k.empty()) continue;
      SDL_Keymod mod = SDL_KMOD_NONE;
      if (k.mods & kModCtrl) mod = static_cast<SDL_Keymod>(mod | SDL_KMOD_LCTRL);
      if (k.mods & kModShift) mod = static_cast<SDL_Keymod>(mod | SDL_KMOD_LSHIFT);
      if (k.mods & kModAlt) mod = static_cast<SDL_Keymod>(mod | SDL_KMOD_LALT);
      if (rnd(4) == 0 && !(k.mods & kModCtrl)) {  // number keys: control groups
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = static_cast<SDL_Keycode>(SDLK_1 + rnd(9));
        e.key.mod = rnd(2) ? SDL_KMOD_LCTRL : SDL_KMOD_NONE;
        e.key.down = true;
        SDL_PushEvent(&e);
        continue;
      }
      e.type = SDL_EVENT_KEY_DOWN;
      e.key.key = k.key;
      e.key.mod = mod;
      e.key.down = true;
      SDL_PushEvent(&e);
      e.type = SDL_EVENT_KEY_UP;
      e.key.down = false;
      SDL_PushEvent(&e);
    }
  }
}

void GameScene::updateCameraBounds() {
  const float w = static_cast<float>(map_.width()), h = static_cast<float>(map_.height());
  if (sim_ && sim_->playAreaLimited(player_) && mode_ != Mode::Menu && !editor_->active()) {
    // A mission's play area: the camera stays over it, with a little to spare.
    const TileRect r = sim_->playArea(player_);
    cam_.setBounds3D({std::max(0.0f, r.x0 - 6.0f), std::max(0.0f, r.y0 - 6.0f), std::min(w, r.x1 + 7.0f), std::min(h, r.y1 + 7.0f)});
  } else {
    cam_.setBounds3D({0, 0, w, h});
  }
  const float lift = map_.maxHeight() * kPxPerUnit;
  cam_.setBounds({-h * iso::HALF_W, -lift, w * iso::HALF_W, (w + h) * iso::HALF_H});
}

Vec2i GameScene::findLand(Vec2i near) const {
  const int cx = near.x / LEPTONS_PER_TILE, cy = near.y / LEPTONS_PER_TILE;
  for (int r = 0; r < 40; ++r)
    for (int dy = -r; dy <= r; ++dy)
      for (int dx = -r; dx <= r; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
        bool ok = true;
        for (int oy = -2; oy <= 2 && ok; ++oy)
          for (int ox = -2; ox <= 2 && ok; ++ox) ok = map_.passable(cx + dx + ox, cy + dy + oy, Locomotor::Wheeled);
        if (ok) return {(cx + dx) * LEPTONS_PER_TILE + 128, (cy + dy) * LEPTONS_PER_TILE + 128};
      }
  return near;
}

void GameScene::spawnAt(const std::string& typeId, uint8_t player, Vec2i at, int count) {
  const int t = types_.find(typeId);
  if (t < 0 || count <= 0) return;
  Command c;
  c.type = CommandType::Spawn;
  c.unitType = static_cast<uint16_t>(t);
  c.player = player;
  c.target = at;
  c.count = static_cast<uint16_t>(std::min(count, 65535));
  c.facing = player == 0 ? angleOfFacing(2) : angleOfFacing(10);
  sim_->queue(std::move(c));
}

// A starting base laid out like a military post: headquarters in the middle
// of a beaten-earth yard, barracks and workshops in rows behind it, a road
// to the gate, a sandbagged front with MG nests and watchtowers at the
// corners, wire and tank traps beyond, all facing the enemy.
void GameScene::buildBase(uint8_t player, Vec2i centre) {
  const int32_t T = LEPTONS_PER_TILE;
  const std::string f = players_[player].faction;
  // Forward: towards the middle of the map, along the nearer axis.
  const int32_t dx = map_.widthLeptons() / 2 - centre.x, dy = map_.heightLeptons() / 2 - centre.y;
  const int fx = std::abs(dx) >= std::abs(dy) ? (dx >= 0 ? 1 : -1) : 0;
  const int fy = fx == 0 ? (dy >= 0 ? 1 : -1) : 0;
  const int sx = -fy, sy = fx;  // to the side
  auto at = [&](int fwd, int side) { return Vec2i{centre.x + (fwd * fx + side * sx) * T, centre.y + (fwd * fy + side * sy) * T}; };
  // Placed one at a time, each on the nearest clear ground to its planned spot.
  auto add = [&](const std::string& id, int fwd, int side, int search = 6) {
    const int t = types_.find(f + "_" + id);
    if (t < 0) return;
    const Vec2i want = at(fwd, side);
    for (int r = 0; r <= search; ++r)
      for (int oy = -r; oy <= r; ++oy)
        for (int ox = -r; ox <= r; ++ox) {
          if (std::max(std::abs(ox), std::abs(oy)) != r) continue;
          const Vec2i p{want.x + ox * T, want.y + oy * T};
          if (!sim_->canPlace(t, sim_->footprintOrigin(t, p))) continue;
          Command c;
          c.type = CommandType::SpawnList;
          c.spawns.push_back({static_cast<uint16_t>(t), player, p, angleOfFacing(fx > 0 ? 0 : fx < 0 ? 8 : fy > 0 ? 4 : 12), -1});
          sim_->queue(std::move(c));
          sim_->tick();
          return;
        }
  };
  // Ground: a beaten-earth compound and a road from the gate to headquarters.
  auto paintTile = [&](Vec2i l, Layer layer, int amount) {
    const int tx = l.x / T, ty = l.y / T;
    if (!map_.inBounds(tx, ty)) return;
    for (int j = 0; j < SPLAT_PER_TILE; ++j)
      for (int i = 0; i < SPLAT_PER_TILE; ++i) map_.paint(tx * SPLAT_PER_TILE + i, ty * SPLAT_PER_TILE + j, layer, amount);
  };
  for (int fwd = -8; fwd <= 10; ++fwd)
    for (int side = -9; side <= 9; ++side) {
      const int edge = std::max(std::abs(side) - 7, std::max(-fwd - 6, fwd - 8));
      paintTile(at(fwd, side), Layer::Dirt, edge <= 0 ? 150 : edge == 1 ? 80 : 30);
    }
  for (int fwd = -1; fwd <= 16; ++fwd) {
    paintTile(at(fwd, 0), Layer::Road, 255);
    paintTile(at(fwd, 1), Layer::Road, 200);
  }
  for (int side = -7; side <= 7; ++side) paintTile(at(3, side), Layer::Road, 180);  // the cross street
  {
    const Vec2i a = at(-10, -11), b = at(18, 11);
    terrain_.markSplatDirty(std::min(a.x, b.x) / T * SPLAT_PER_TILE, std::min(a.y, b.y) / T * SPLAT_PER_TILE,
                            std::max(a.x, b.x) / T * SPLAT_PER_TILE + 1, std::max(a.y, b.y) / T * SPLAT_PER_TILE + 1);
  }
  // Clear the woods off the compound.
  {
    const Vec2i a = at(-9, -10), b = at(16, 10);
    const int32_t x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x), y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
    std::erase_if(map_.props(), [&](const Prop& p) { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; });
  }
  // Buildings in rows.
  add("yard", 0, -3);
  add("barracks", 5, -5);
  add("power", -5, -6);
  add("power", -5, -3);
  // Income from the start: a post office and a logistics warehouse behind the headquarters.
  add("post", -5, 3);
  add("warehouse", -5, 7);
  // The front: sandbags with a gate on the road, MG nests either side of
  // it, watchtowers at the corners, wire and tank traps beyond.
  for (int side = -8; side <= 8; ++side)
    if (std::abs(side) > 2) add("sandbags", 11, side, 0);
  add("mg_nest", 11, -2, 1);
  add("mg_nest", 11, 3, 1);
  add("tower", 10, -9, 1);
  add("tower", 10, 9, 1);
  add("tower", -8, -9, 1);
  for (int side = -9; side <= 9; side += 1)
    if (std::abs(side) > 3 && side % 4 != 0) add("wire", 13, side, 0);
  for (int side : {-6, -5, 5, 6}) add("traps", 15, side, 0);
}

// Selecting one man of a bound unit selects the whole unit (Alt: just him).
void GameScene::expandToGroups() {
  if ((SDL_GetModState() & SDL_KMOD_ALT) != 0) return;
  Registry& reg = sim_->registry();
  std::vector<Entity> out;
  for (Entity e : selection_) {
    if (!reg.alive(e)) continue;
    if (const CGroup* g = sim_->groupOf(e)) {
      for (Entity m : g->members)
        if (reg.alive(m) && std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
    } else if (std::find(out.begin(), out.end(), e) == out.end()) {
      out.push_back(e);
    }
  }
  selection_ = std::move(out);
}

Entity GameScene::cardAt(Vec2f screenPx) const {
  const float ps = app_.pixelScale();
  const float x = screenPx.x / ps, y = screenPx.y / ps;
  Registry& reg = sim_->registry();
  for (auto it = cardHits_.rbegin(); it != cardHits_.rend(); ++it) {
    if (x < it->x0 || x > it->x1 || y < it->y0 || y > it->y1 || !reg.alive(it->group)) continue;
    if (reg.has<CGroup>(it->group) && selectableOwner(reg.get<CGroup>(it->group).owner)) return it->group;
    if (reg.has<CUnit>(it->group) && selectableOwner(reg.get<CUnit>(it->group).owner)) return it->group;  // loose units (9.27)
  }
  return kNullEntity;
}

std::vector<Entity> GameScene::cardUnitsAt(Vec2f screenPx) const {
  const float ps = app_.pixelScale();
  const float x = screenPx.x / ps, y = screenPx.y / ps;
  Registry& reg = sim_->registry();
  std::vector<Entity> out;
  for (auto it = cardHits_.rbegin(); it != cardHits_.rend(); ++it) {
    if (x < it->x0 || x > it->x1 || y < it->y0 || y > it->y1) continue;
    for (Entity g : it->stack.empty() && it->loose.empty() ? std::vector<Entity>{it->group} : it->stack)
      if (reg.alive(g) && reg.has<CGroup>(g) && selectableOwner(reg.get<CGroup>(g).owner))
        for (Entity m : reg.get<CGroup>(g).members)
          if (reg.alive(m) && std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
    for (Entity m : it->loose)
      if (reg.alive(m) && reg.has<CUnit>(m) && selectableOwner(reg.get<CUnit>(m).owner) && std::find(out.begin(), out.end(), m) == out.end())
        out.push_back(m);
    if (!out.empty()) return out;
  }
  return out;
}

std::vector<Entity> GameScene::cardGroupsAt(Vec2f screenPx) const {
  const float ps = app_.pixelScale();
  const float x = screenPx.x / ps, y = screenPx.y / ps;
  Registry& reg = sim_->registry();
  for (auto it = cardHits_.rbegin(); it != cardHits_.rend(); ++it) {
    if (x < it->x0 || x > it->x1 || y < it->y0 || y > it->y1) continue;
    std::vector<Entity> out;
    for (Entity g : it->stack.empty() ? std::vector<Entity>{it->group} : it->stack)
      if (reg.alive(g) && reg.has<CGroup>(g) && selectableOwner(reg.get<CGroup>(g).owner)) out.push_back(g);
    if (!out.empty()) return out;
  }
  return {};
}

void GameScene::bindSelection() {
  pruneSelection();
  if (selection_.size() < 2) return;
  Command c;
  c.type = CommandType::BindGroup;
  c.player = player_;
  c.units = selection_;
  issue(std::move(c));
}

void GameScene::unbindSelection() {
  pruneSelection();
  if (selection_.empty()) return;
  Command c;
  c.type = CommandType::UnbindGroup;
  c.player = player_;
  c.units = selection_;
  issue(std::move(c));
  showStatus("Unit disbanded", 2);
}

void GameScene::setupStartingArmies() {
  const int32_t T = LEPTONS_PER_TILE;
  const int mid = map_.height() / 2;
  if (!opt_.demo && !opt_.noBases && map_.width() >= 96) {
    // Bases next to each side's home oil fields; the armies wait in front.
    const Vec2i gb = findLand({map_.width() * 17 / 100 * T, mid * T}), rb = findLand({map_.width() * 83 / 100 * T, mid * T});
    buildBase(0, gb);
    buildBase(1, rb);
  }
  // The demo battle starts with the armies a short drive apart.
  const bool bases = !opt_.demo && !opt_.noBases && map_.width() >= 96;
  const int west = map_.width() * (opt_.demo ? 50 : bases ? 40 : 14) / 128,
            east = map_.width() * (opt_.demo ? 78 : bases ? 88 : 114) / 128;
  const Vec2i g = findLand({west * T, mid * T}), r = findLand({east * T, mid * T});
  spawnAt("ger_medium_tank", 0, {g.x, g.y - 4 * T}, 6);
  spawnAt("ger_scout_car", 0, {g.x + 5 * T, g.y + 4 * T}, 4);
  spawnAt("ger_rifleman", 0, {g.x - 4 * T, g.y + 4 * T}, 20);
  spawnAt("rus_medium_tank", 1, {r.x, r.y + 4 * T}, 6);
  spawnAt("rus_scout_car", 1, {r.x - 5 * T, r.y - 4 * T}, 4);
  spawnAt("rus_rifleman", 1, {r.x + 4 * T, r.y - 4 * T}, 20);
  if (opt_.stressUnits > 0) {
    spawnAt("ger_rifleman", 0, {map_.width() / 3 * T, map_.height() / 3 * T}, opt_.stressUnits / 2);
    spawnAt("rus_medium_tank", 1, {map_.width() * 2 / 3 * T, map_.height() * 2 / 3 * T},
            opt_.stressUnits - opt_.stressUnits / 2);
  }
  if (opt_.demo) centerOn({(g.x + r.x) / 2, (g.y + r.y) / 2});
  else if (bases) centerOn({map_.width() * 21 / 100 * T, mid * T});
  else centerOn({g.x + 6 * T, g.y});
}

void GameScene::centerOn(Vec2i l) { focusCamera({static_cast<float>(l.x), static_cast<float>(l.y)}); }

void GameScene::focusCamera(Vec2f l) {
  if (!cam_.is3D()) {
    cam_.setCenter(groundToScreenWorld(l.x, l.y));
    return;
  }
  const float h = std::max<float>(map_.heightAt(l.x, l.y), map_.waterLevel());
  cam_.setTarget(worldPoint(l.x, l.y, h));
}

Vec2f GameScene::cameraFocus() const {
  if (cam_.is3D()) return {cam_.target().x * 256.0f, cam_.target().y * 256.0f};
  return groundAt({cam_.viewportW() * 0.5f, cam_.viewportH() * 0.5f});
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------
Vec2f GameScene::groundToScreenWorld(float lx, float ly) const { return project(lx, ly, map_.heightAt(lx, ly)); }

Vec2f GameScene::project(float lx, float ly, float h) const {
  if (!cam_.is3D()) {
    Vec2f s = iso::worldToScreen(lx, ly);
    s.y -= h * kPxPerUnit;
    return s;
  }
  Vec2f s;
  cam_.project(worldPoint(lx, ly, h), s);
  return s;
}

Vec2f GameScene::groundAt(Vec2f screenPx) const {
  if (cam_.is3D()) return groundAt3D(screenPx);
  // Start on flat ground, then refine using the height found there.
  const Vec2f w = cam_.screenToWorld(screenPx);
  Vec2f l = iso::screenToWorld(w);
  for (int i = 0; i < 8; ++i) {
    const float h = map_.heightAt(l.x, l.y) * kPxPerUnit;
    l = iso::screenToWorld({w.x, w.y + h});
  }
  return l;
}

// A bridge is laid level, as high as the higher of its banks; its deck stands
// this far above that (the deck's voxels are 1/24 tile).
constexpr float kUnitsPerFineVoxel = static_cast<float>(HEIGHT_UNITS_PER_TILE) / 24.0f;
constexpr float kDeckLift = (kBridgeDeckZ - kBridgePierDepth) * kUnitsPerFineVoxel;

float GameScene::surfaceHeight(float lx, float ly) const {
  const float h = map_.heightAt(lx, ly);
  const int tx = static_cast<int>(lx) >> LEPTON_SHIFT, ty = static_cast<int>(ly) >> LEPTON_SHIFT;
  if (map_.iced(tx, ty) && map_.waterLevel() > h) return map_.waterLevel();  // standing on the ice
  if (!map_.inBounds(tx, ty) || bridgeLevel_.size() != static_cast<size_t>(map_.width()) * map_.height()) return h;
  const float level = bridgeLevel_[static_cast<size_t>(ty) * map_.width() + tx];
  return level > 0 ? level + kDeckLift : h;
}

void GameScene::refreshBridges() {
  Registry& reg = sim_->registry();
  uint64_t sig = 1469598103934665603ull;
  for (uint32_t e : reg.pool<CStructure>().entities()) {
    const uint16_t t = reg.pool<CUnit>().get(e).type;
    if (t < bridgeTypes_.size() && bridgeTypes_[t]) sig = (sig ^ e) * 1099511628211ull;
  }
  const size_t tiles = static_cast<size_t>(map_.width()) * map_.height();
  if (sig == bridgeSig_ && bridgeLevel_.size() == tiles) return;
  bridgeSig_ = sig;
  bridgeLevel_.assign(tiles, 0.0f);
  bridgeAxis_.assign(tiles, 0);
  auto isBridge = [&](int x, int y) {
    const Entity o = sim_->structureAt(x, y);
    if (!o.valid()) return false;
    const uint16_t t = reg.get<CUnit>(o).type;
    return t < bridgeTypes_.size() && bridgeTypes_[t];
  };
  std::vector<uint8_t> seen(tiles, 0);
  for (int y = 0; y < map_.height(); ++y)
    for (int x = 0; x < map_.width(); ++x) {
      if (seen[static_cast<size_t>(y) * map_.width() + x] || !isBridge(x, y)) continue;
      // One bridge: every piece joined to this one, laid at the highest bank.
      std::vector<Vec2i> comp, stack{{x, y}};
      seen[static_cast<size_t>(y) * map_.width() + x] = 1;
      float level = static_cast<float>(map_.waterLevel());
      int32_t lift = 0;  // 9.29: a viaduct stands higher than its banks
      while (!stack.empty()) {
        const Vec2i t = stack.back();
        stack.pop_back();
        comp.push_back(t);
        level = std::max(level, map_.heightAt(t.x * 256.0f + 128, t.y * 256.0f + 128));
        lift = std::max(lift, types_.get(reg.get<CUnit>(sim_->structureAt(t.x, t.y)).type).bridgeLift);
        for (const Vec2i d : {Vec2i{1, 0}, Vec2i{-1, 0}, Vec2i{0, 1}, Vec2i{0, -1}}) {
          const int nx = t.x + d.x, ny = t.y + d.y;
          if (!map_.inBounds(nx, ny) || seen[static_cast<size_t>(ny) * map_.width() + nx] || !isBridge(nx, ny)) continue;
          seen[static_cast<size_t>(ny) * map_.width() + nx] = 1;
          stack.push_back({nx, ny});
        }
      }
      // Which way it runs: the longer side of the ground it covers (a wide
      // bridge is two rows of pieces; its pieces widen toward each other).
      int x0 = comp[0].x, x1 = x0, y0 = comp[0].y, y1 = y0;
      for (const Vec2i& t : comp) x0 = std::min(x0, t.x), x1 = std::max(x1, t.x), y0 = std::min(y0, t.y), y1 = std::max(y1, t.y);
      const uint8_t axis = x1 - x0 >= y1 - y0 ? 1 : 2;
      level += static_cast<float>(lift);
      for (const Vec2i& t : comp) {
        bridgeLevel_[static_cast<size_t>(t.y) * map_.width() + t.x] = std::max(level, 1.0f);
        bridgeAxis_[static_cast<size_t>(t.y) * map_.width() + t.x] = axis;
      }
    }
}

Vec2f GameScene::unitScreenWorld(uint32_t e) const {
  Registry& reg = sim_->registry();
  const CPosition& p = reg.pool<CPosition>().get(e);
  const CPrevPosition& q = reg.pool<CPrevPosition>().get(e);
  const float lx = q.x + (p.x - q.x) * alpha_, ly = q.y + (p.y - q.y) * alpha_;
  return project(lx, ly, surfaceHeight(lx, ly));  // up on the deck when crossing a bridge
}

Vec2i GameScene::mouseWorldLeptons() const {
  const Vec2f l = groundAt(mouse_);
  return {static_cast<int32_t>(std::lround(l.x)), static_cast<int32_t>(std::lround(l.y))};
}

// A building under the mouse holding men of the side we command.
Entity GameScene::garrisonUnder(Vec2f screenPx) const {
  Registry& reg = sim_->registry();
  const Vec2f g = groundAt(screenPx);
  const int tx = static_cast<int>(g.x) >> LEPTON_SHIFT, ty = static_cast<int>(g.y) >> LEPTON_SHIFT;
  const Entity b = sim_->structureAt(tx, ty);
  if (!b.valid() || !reg.has<CGarrison>(b)) return kNullEntity;
  for (Entity m : reg.get<CGarrison>(b).occupants)
    if (reg.alive(m) && selectableOwner(reg.get<CUnit>(m).owner)) return b;
  return kNullEntity;
}

Entity GameScene::pickUnit(Vec2f screenPx, bool ownOnly) const {
  Registry& reg = sim_->registry();
  const Vec2f w = cam_.screenToWorld(screenPx);
  Entity best;
  int64_t bestDepth = INT64_MIN;
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    if (reg.pool<CGarrisoned>().has(e) && !sim_->inTrench(reg.handle(e))) continue;  // inside a building: picked through it
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (ownOnly && !selectableOwner(u.owner)) continue;
    if (u.owner != player_) {
      const CPosition& lp = reg.pool<CPosition>().get(e);
      if (!watching(lp.x, lp.y)) continue;  // can't click what you can't see
    }
    const UnitTypeDef& d = types_.get(u.type);
    const CPosition& p = reg.pool<CPosition>().get(e);
    if (d.isStructure()) {
      // Structures: the ground under the mouse is inside the footprint (or the tall part above it).
      const Vec2f g = groundAt(screenPx);
      const CStructure& st = reg.pool<CStructure>().get(e);
      const bool onFoot = g.x >= st.tx * 256.0f && g.y >= st.ty * 256.0f && g.x < (st.tx + st.w) * 256.0f &&
                          g.y < (st.ty + st.h) * 256.0f;
      const Vec2f s = unitScreenWorld(e);
      // In 3D the boxes grow and shrink with the distance.
      const float k = cam_.is3D() ? cam_.scaleAt(worldPoint(static_cast<float>(p.x), static_cast<float>(p.y), map_.heightAt(static_cast<float>(p.x), static_cast<float>(p.y)))) : 1.0f;
      const float hw = d.footW * 12.0f * k, hh = (d.footH * 10.0f + 18.0f) * k;
      const bool onBody = d.category != UnitCategory::Fortification && std::abs(w.x - s.x) < hw && w.y < s.y && w.y > s.y - hh;
      if (!onFoot && !onBody) continue;
    } else {
      const Vec2f s = unitScreenWorld(e);
      const float k = cam_.is3D() ? std::max(0.6f, cam_.scaleAt(worldPoint(static_cast<float>(p.x), static_cast<float>(p.y), surfaceHeight(static_cast<float>(p.x), static_cast<float>(p.y))))) : 1.0f;
      const float hw = std::max(7.0f, d.radius * 0.2f) * k;
      const float hh = hw * 0.85f;
      if (std::abs(w.x - s.x) > hw || std::abs(w.y - (s.y - hh * 0.6f)) > hh) continue;
    }
    // Prefer units over the structure they stand in front of, then the frontmost.
    int64_t depth = iso::depthKey(p.x, p.y);
    if (cam_.is3D()) {
      // Nearest the camera wins.
      Vec2f px;
      float z = 1;
      cam_.project(worldPoint(static_cast<float>(p.x), static_cast<float>(p.y), surfaceHeight(static_cast<float>(p.x), static_cast<float>(p.y))), px, &z);
      depth = -static_cast<int64_t>(z * 1e9);
    }
    depth += d.isStructure() ? 0 : (int64_t{1} << 40);
    if (depth > bestDepth) {
      bestDepth = depth;
      best = reg.handle(e);
    }
  }
  return best;
}

void GameScene::selectInBox(Vec2f a, Vec2f b, bool add) {
  if (!add) selection_.clear();
  const RectF box = RectF::fromPoints(a, b);
  Registry& reg = sim_->registry();
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    if (!selectableOwner(reg.pool<CUnit>().get(e).owner)) continue;
    // Box selection picks units, not buildings (except with the editor's select tool).
    if (types_.get(reg.pool<CUnit>().get(e).type).isStructure() && !editor_->selectsAnyOwner()) continue;
    const Vec2f s = cam_.worldToScreen(unitScreenWorld(e));
    if (!box.contains({s.x, s.y - 6})) continue;
    if (reg.pool<CGarrisoned>().has(e) && !sim_->inTrench(reg.handle(e))) continue;
    const Entity h = reg.handle(e);
    if (std::find(selection_.begin(), selection_.end(), h) == selection_.end()) selection_.push_back(h);
  }
}

void GameScene::selectSameTypeOnScreen(Entity like) {
  Registry& reg = sim_->registry();
  if (!reg.alive(like)) return;
  const uint16_t type = reg.get<CUnit>(like).type;
  selection_.clear();
  const RectF view{0, 0, static_cast<float>(app_.pixelWidth()), static_cast<float>(app_.pixelHeight())};
  for (uint32_t e : reg.pool<CUnit>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (!selectableOwner(u.owner) || u.type != type) continue;
    if (view.contains(cam_.worldToScreen(unitScreenWorld(e)))) selection_.push_back(reg.handle(e));
  }
}

void GameScene::pruneSelection() {
  Registry& reg = sim_->registry();
  std::erase_if(selection_, [&](Entity e) { return !reg.alive(e); });
}

bool GameScene::selectableOwner(uint8_t owner) const {
  return owner == player_ || (editor_ && editor_->selectsAnyOwner());
}

void GameScene::queueOrder(Command c) {
  // Each side's units are ordered separately (editor selections can mix sides).
  Registry& reg = sim_->registry();
  std::array<std::vector<Entity>, MAX_PLAYERS> byOwner;
  for (Entity e : c.units)
    if (reg.alive(e)) byOwner[reg.get<CUnit>(e).owner % MAX_PLAYERS].push_back(e);
  for (uint8_t p = 0; p < MAX_PLAYERS; ++p) {
    if (byOwner[p].empty()) continue;
    Command part = c;
    part.player = p;
    part.units = std::move(byOwner[p]);
    issue(std::move(part));
  }
}

int GameScene::selectionShape() {
  pruneSelection();
  Registry& reg = sim_->registry();
  int counts[static_cast<int>(Formation::Count)] = {};
  int movers = 0;
  for (Entity e : selection_)
    if (types_.get(reg.get<CUnit>(e).type).speed > 0) {
      ++counts[static_cast<int>(sim_->shapeOf(e))];
      ++movers;
    }
  if (!movers) return -1;
  int best = 0;
  for (int f = 1; f < static_cast<int>(Formation::Count); ++f)
    if (counts[f] > counts[best]) best = f;
  return best;
}

void GameScene::markSlots(const std::vector<Vec2i>& slots, uint32_t color) {
  if (slots.size() < 2 || slots.size() > 400) return;
  for (const Vec2i& p : slots) markers_.push_back({{static_cast<float>(p.x), static_cast<float>(p.y)}, 0, color, true});
}

void GameScene::setFormation(Formation f) {
  pruneSelection();
  Registry& reg = sim_->registry();
  std::vector<Entity> movers;
  for (Entity e : selection_)
    if (types_.get(reg.get<CUnit>(e).type).speed > 0 && !reg.has<CGarrisoned>(e)) movers.push_back(e);
  if (movers.empty()) return;
  static const char* names[] = {"Box", "Line", "Column", "Wedge", "Loose"};
  Command c;
  c.player = player_;
  c.units = movers;
  c.formation = f;
  if (const CFormation* march = sim_->formationOf(movers.front())) {
    // On the march: the same destination in the new shape.
    c.type = reg.get<COrder>(movers.front()).type == OrderType::AttackMove ? CommandType::AttackMove : CommandType::Move;
    c.target = march->dest;
  } else {
    // Standing: form up where they are, keeping the front they have.
    int64_t cx = 0, cy = 0;
    for (Entity e : movers) {
      cx += reg.get<CPosition>(e).x;
      cy += reg.get<CPosition>(e).y;
    }
    const Vec2i centre{static_cast<int32_t>(cx / static_cast<int64_t>(movers.size())),
                       static_cast<int32_t>(cy / static_cast<int64_t>(movers.size()))};
    int votes[FACINGS] = {};
    for (Entity e : movers) {
      const COrder& o = reg.get<COrder>(e);
      ++votes[facingOf(o.faceTo >= 0 ? static_cast<Angle>(o.faceTo) : reg.get<CFacing>(e).angle)];
    }
    int front = 0;
    for (int i = 1; i < FACINGS; ++i)
      if (votes[i] > votes[front]) front = i;
    c.type = CommandType::Move;
    c.formFacing = angleOfFacing(front);
    // A given front puts the first rank on the target: shift it so the whole
    // formation is centred on where the group stands.
    c.target = centre;
    const std::vector<Vec2i> slots = sim_->formationPreview(movers, centre, f, c.formFacing, 0);
    if (!slots.empty()) {
      int64_t sx = 0, sy = 0;
      for (const Vec2i& p : slots) {
        sx += p.x;
        sy += p.y;
      }
      c.target = {centre.x * 2 - static_cast<int32_t>(sx / static_cast<int64_t>(slots.size())),
                  centre.y * 2 - static_cast<int32_t>(sy / static_cast<int64_t>(slots.size()))};
    }
  }
  markSlots(sim_->formationPreview(movers, c.target, f, c.formFacing, 0), ui::uiGood());
  queueOrder(std::move(c));
  showStatus(std::string("Formation: ") + names[static_cast<int>(f)], 1.5f);
}

void GameScene::orderMove(Vec2i target, CommandType type, int formation) {
  pruneSelection();
  if (selection_.empty()) return;
  Command c;
  c.type = type;
  c.player = player_;
  c.target = target;
  c.units = selection_;
  c.formation = static_cast<Formation>(formation >= 0 ? formation : std::max(0, selectionShape()));
  c.forced = (SDL_GetModState() & SDL_KMOD_ALT) != 0;  // Alt: forced march, don't stop to fight
  markSlots(sim_->formationPreview(c.units, target, c.formation, -1, 0), type == CommandType::AttackMove ? ui::uiBad() : ui::uiGood());
  queueOrder(std::move(c));
  orderSound(type == CommandType::AttackMove);
  markers_.push_back({{static_cast<float>(target.x), static_cast<float>(target.y)}, 0,
                      type == CommandType::AttackMove ? ui::uiBad() : ui::uiGood()});
}

bool GameScene::draggedFront(Vec2f startPx, Vec2f endPx, Vec2i& mid, Angle& facing, int32_t& width) {
  Registry& reg = sim_->registry();
  const Vec2f a = groundAt(startPx), b = groundAt(endPx);
  mid = {static_cast<int32_t>((a.x + b.x) * 0.5f), static_cast<int32_t>((a.y + b.y) * 0.5f)};
  // The front faces away from where the units are now.
  int64_t cx = 0, cy = 0, n = 0;
  for (Entity e : selection_)
    if (reg.alive(e) && types_.get(reg.get<CUnit>(e).type).speed > 0) {
      cx += reg.get<CPosition>(e).x;
      cy += reg.get<CPosition>(e).y;
      ++n;
    }
  if (!n) return false;
  cx /= n;
  cy /= n;
  float nx = -(b.y - a.y), ny = b.x - a.x;  // a normal to the line
  if (nx * (static_cast<float>(mid.x) - static_cast<float>(cx)) + ny * (static_cast<float>(mid.y) - static_cast<float>(cy)) < 0) {
    nx = -nx;
    ny = -ny;
  }
  facing = atan2Angle(static_cast<int32_t>(ny * 64), static_cast<int32_t>(nx * 64));
  width = static_cast<int32_t>(std::hypot(b.x - a.x, b.y - a.y));
  return true;
}

void GameScene::orderAttack(Entity target) {
  pruneSelection();
  if (selection_.empty() || !sim_->registry().alive(target)) return;
  Command c;
  c.type = CommandType::Attack;
  c.player = player_;
  c.targetUnit = target;
  c.units = selection_;
  queueOrder(std::move(c));
  orderSound(true);
  const CPosition& p = sim_->registry().get<CPosition>(target);
  markers_.push_back({{static_cast<float>(p.x), static_cast<float>(p.y)}, 0, ui::uiBad()});
}

// Right mouse button released. A click: attack an enemy under the mouse,
// send trucks to oil, set a rally point for factories, or move. A drag: move
// into the chosen formation with its front along the dragged line.
void GameScene::rightClick(Vec2f start, bool dragged, Vec2f end) {
  pruneSelection();
  if (selection_.empty()) return;
  Registry& reg = sim_->registry();
  const bool ctrl = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
  if (ctrl && !dragged) {  // Ctrl+right-click: pick how to get there
    formationPicker_ = true;
    pickerScreen_ = start;
    pickerTarget_ = mouseWorldLeptons();
    return;
  }
  if (dragged) {
    Vec2i mid;
    Angle facing = 0;
    int32_t width = 0;
    if (!draggedFront(start, end, mid, facing, width)) return;
    Command c;
    c.type = ctrl ? CommandType::AttackMove : CommandType::Move;
    c.player = player_;
    c.target = mid;
    c.units = selection_;
    c.formation = static_cast<Formation>(std::max(0, selectionShape()));
    c.formFacing = facing;
    c.formWidth = width;
    c.forced = (SDL_GetModState() & SDL_KMOD_ALT) != 0;
    markSlots(sim_->formationPreview(c.units, mid, c.formation, c.formFacing, c.formWidth), ctrl ? ui::uiBad() : ui::uiGood());
    queueOrder(std::move(c));
    orderSound(ctrl);
    markers_.push_back({{static_cast<float>(mid.x), static_cast<float>(mid.y)}, 0,
                        ctrl ? ui::uiBad() : ui::uiGood()});
    return;
  }
  Entity hit = pickUnit(start, false);
  // Infantry: right-click a building or bunker to go in, a trench or a wall
  // of sandbags to man it (on it or right next to it).
  if (!hit.valid() || !sim_->isTrench(hit)) {
    bool men = false;
    for (Entity e : selection_) men = men || types_.get(reg.get<CUnit>(e).type).infantry();
    if (men && !hit.valid()) {
      const Vec2f g = groundAt(start);
      const int tx = static_cast<int>(std::floor(g.x / 256.0f)), ty = static_cast<int>(std::floor(g.y / 256.0f));
      float best = 200.0f;  // leptons from the piece's middle
      for (int y = ty - 1; y <= ty + 1; ++y)
        for (int x = tx - 1; x <= tx + 1; ++x) {
          const Entity o = sim_->structureAt(x, y);
          if (!o.valid() || !sim_->isTrench(o) || !sim_->allied(reg.get<CUnit>(o).owner, player_)) continue;
          const float d = std::hypot(g.x - (x * 256.0f + 128), g.y - (y * 256.0f + 128));
          if (d < best) best = d, hit = o;
        }
    }
  }
  if (hit.valid()) {
    const UnitTypeDef& hd = types_.get(reg.get<CUnit>(hit).type);
    const bool shelter = hd.garrison > 0 && (reg.get<CUnit>(hit).owner >= MAX_PLAYERS || sim_->allied(reg.get<CUnit>(hit).owner, player_));
    const bool trench = hd.category == UnitCategory::Fortification && hd.cover > 0 && sim_->allied(reg.get<CUnit>(hit).owner, player_);
    std::vector<Entity> men, others;
    for (Entity e : selection_) (types_.get(reg.get<CUnit>(e).type).infantry() ? men : others).push_back(e);
    if ((shelter || trench) && !men.empty() && !(SDL_GetModState() & SDL_KMOD_CTRL)) {
      Command c;
      c.type = CommandType::Occupy;
      c.player = player_;
      c.units = men;
      c.targetUnit = hit;
      issue(std::move(c));
      const CPosition& hp = reg.get<CPosition>(hit);
      markers_.push_back({{static_cast<float>(hp.x), static_cast<float>(hp.y)}, 0, rgba8(236, 200, 96)});
      if (others.empty()) return;
      const std::vector<Entity> keep = selection_;
      selection_ = others;
      rightClick(start, dragged, end);
      selection_ = keep;
      return;
    }
  }
  if (hit.valid() && !sim_->allied(reg.get<CUnit>(hit).owner, player_) && types_.get(reg.get<CUnit>(hit).type).targetable) {
    orderAttack(hit);
    return;
  }
  // Engineers: right-click a damaged friendly vehicle or building to mend it.
  if (hit.valid()) {
    std::vector<Entity> engineers;
    for (Entity e : selection_)
      if (reg.alive(e) && sim_->canRepair(e, hit) && types_.get(reg.get<CUnit>(e).type).repair > 0) engineers.push_back(e);
    if (!engineers.empty()) {
      Command c;
      c.type = CommandType::Repair;
      c.player = player_;
      c.units = engineers;
      c.targetUnit = hit;
      issue(std::move(c));
      const CPosition& hp = reg.get<CPosition>(hit);
      markers_.push_back({{static_cast<float>(hp.x), static_cast<float>(hp.y)}, 0, rgba8(120, 200, 255)});
      std::vector<Entity> others;
      for (Entity e : selection_)
        if (std::find(engineers.begin(), engineers.end(), e) == engineers.end()) others.push_back(e);
      if (others.empty()) return;
      // Everyone else takes the click as usual.
      const std::vector<Entity> keep = selection_;
      selection_ = others;
      rightClick(start, dragged, end);
      selection_ = keep;
      return;
    }
  }
  const Vec2i g = mouseWorldLeptons();
  std::vector<Entity> trucks, producers, deployers, rest;
  for (Entity e : selection_) {
    if (reg.has<CHarvester>(e)) trucks.push_back(e);
    else if (reg.has<CProducer>(e)) producers.push_back(e);
    else if (hit == e && types_.get(reg.get<CUnit>(e).type).deploysTo >= 0) deployers.push_back(e);
    else rest.push_back(e);
  }
  // Supply trucks: right-click one of your logistics offices to put them on its run.
  const bool onOffice = hit.valid() && reg.get<CUnit>(hit).owner == player_ && types_.get(reg.get<CUnit>(hit).type).role == "office";
  if (!trucks.empty() && onOffice) {
    Command c;
    c.type = CommandType::Harvest;
    c.player = player_;
    c.units = trucks;
    c.targetUnit = hit;
    issue(std::move(c));
    showStatus(sim_->officeTrucks(hit) >= std::max(1, types_.get(reg.get<CUnit>(hit).type).convoy)
                   ? "That office has all the trucks it can use: they go where one is short"
                   : "Supply trucks assigned to the office",
               2.5f);
    trucks.clear();
  }
  rest.insert(rest.end(), trucks.begin(), trucks.end());
  if (!producers.empty()) {
    Command c;
    c.type = CommandType::SetRally;
    c.units = producers;
    c.target = g;
    issue(std::move(c));
    markers_.push_back({{static_cast<float>(g.x), static_cast<float>(g.y)}, 0, rgba8(236, 200, 96)});
  }
  if (!deployers.empty()) {
    Command c;
    c.type = CommandType::Deploy;
    c.units = deployers;
    issue(std::move(c));
  }
  if (!rest.empty()) {
    const auto keep = selection_;
    selection_ = rest;
    orderMove(g, ctrl ? CommandType::AttackMove : CommandType::Move);
    selection_ = keep;
  }
}

// A cutscene shows what its camera looks at, hidden or not (9.23): the scene is the mission maker's to tell.
bool GameScene::fogEnabled() const { return !revealMap_ && !missionInputBlocked() && (!editor_->active() || editorFog_); }

bool GameScene::watching(int32_t lx, int32_t ly) const {
  return !fogEnabled() || sim_->vision().visible(player_, lx >> LEPTON_SHIFT, ly >> LEPTON_SHIFT);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
void GameScene::onEvent(const SDL_Event& e, bool uiMouse, bool uiKeys) {
  const float ps = app_.pixelScale();
  if (e.type == SDL_EVENT_MOUSE_MOTION) mouse_ = {e.motion.x * ps, e.motion.y * ps};
  if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP)
    mouse_ = {e.button.x * ps, e.button.y * ps};

  // Rebinding a key on the settings page.
  if (menus_->capturingKey()) {
    if (e.type == SDL_EVENT_KEY_DOWN) menus_->captureKey(e.key);
    return;
  }
  // The developer console and profiler work everywhere, menus included.
  if (devToolsEvent(e)) return;
  if (mode_ != Mode::Menu && !menus_->wantsInput() && photoModeEvent(e, uiMouse)) return;  // photo mode (9.15)
  // Menus take everything while open; in the main menu the battle behind is scenery.
  if (mode_ == Mode::Menu || menus_->wantsInput()) {
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE && mode_ != Mode::Menu) menus_->close();
    return;
  }
  // Replays: look around, but no orders.
  if (mode_ == Mode::Replay) {
    if (e.type == SDL_EVENT_KEY_DOWN && !uiKeys) {
      const SDL_Keycode k = e.key.key;
      if (settings_.pressed(InputAction::Menu, e.key)) menus_->openInGameMenu();
      else if (settings_.pressed(InputAction::PhotoMode, e.key)) togglePhotoMode();
      else if (k == SDLK_F) {
        followAction_ = !followAction_;
        followUnit_ = {};
        showStatus(followAction_ ? "Following the fighting" : "Free camera", 1.5f);
      } else if (k == SDLK_V) revealMap_ = !revealMap_;
      else if (settings_.pressed(InputAction::Pause, e.key)) paused_ = !paused_;
      else if (settings_.pressed(InputAction::SpeedUp, e.key)) speed_ = std::min(16.0f, speed_ * 2);
      else if (settings_.pressed(InputAction::SpeedDown, e.key)) speed_ = std::max(0.25f, speed_ / 2);
      else if (settings_.pressed(InputAction::NextSide, e.key))
        for (int i = 1; i <= MAX_PLAYERS; ++i) {
          const uint8_t p = static_cast<uint8_t>((player_ + i) % MAX_PLAYERS);
          if (players_[p].active) {
            player_ = p;
            showStatus("Watching " + players_[p].name, 2);
            break;
          }
        }
    }
    if (e.type == SDL_EVENT_MOUSE_MOTION && mmbDown_) mmbDrag(e.motion.xrel * ps, e.motion.yrel * ps);
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_MIDDLE) mmbDown_ = true;
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_MIDDLE) mmbDown_ = false;
    if (e.type == SDL_EVENT_MOUSE_WHEEL && !uiMouse && e.wheel.y != 0) cam_.zoomStep(e.wheel.y > 0 ? +1 : -1, mouse_);
    // Click a unit to ride with it; click the ground to let go (9.15).
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT && !uiMouse) {
      followUnit_ = pickUnit(mouse_, false);
      if (followUnit_.valid()) {
        followAction_ = false;
        showStatus("Following " + types_.get(sim_->registry().get<CUnit>(followUnit_).type).name, 1.5f);
      }
    }
    return;
  }
  // A mission's cinematic: the script has the camera; the menu, pause and speed keys still work.
  if (missionInputBlocked()) {
    if (e.type == SDL_EVENT_KEY_DOWN && !uiKeys && !e.key.repeat &&
        (e.key.key == SDLK_SPACE || e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && sim_->canSkipSequence()) {
      Command c;  // through the order queue: replays and the other seats skip at the same tick
      c.type = CommandType::SkipSequence;
      c.player = player_;
      issue(c);
    } else if (e.type == SDL_EVENT_KEY_DOWN && !uiKeys) {
      if (settings_.pressed(InputAction::Menu, e.key)) menus_->openInGameMenu();
      else if (settings_.pressed(InputAction::Pause, e.key)) paused_ = !paused_;
      else if (settings_.pressed(InputAction::SpeedUp, e.key)) speed_ = std::min(16.0f, speed_ * 2);
      else if (settings_.pressed(InputAction::SpeedDown, e.key)) speed_ = std::max(0.25f, speed_ / 2);
    }
    lmbDown_ = rmbDown_ = mmbDown_ = dragging_ = rmbDragging_ = false;
    return;
  }
  // The editor gets first look at input while it is open, then the sidebar's
  // placement and sell modes.
  if (editor_->onEvent(e, uiMouse, uiKeys)) return;
  if (!editor_->makerOpen() && sidebar_->onEvent(e, uiMouse)) return;

  switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
      if (mmbDown_) mmbDrag(e.motion.xrel * ps, e.motion.yrel * ps);
      if (lmbDown_ && !dragging_ && (mouse_ - dragStart_).length() > 6.0f) dragging_ = true;
      if (rmbDown_ && !rmbDragging_ && (mouse_ - rmbStart_).length() > 14.0f) rmbDragging_ = true;
      break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      if (uiMouse) break;
      if (e.button.button == SDL_BUTTON_LEFT) {
        if (abilityMode_ >= 0) {
          pruneSelection();
          Command c;
          c.type = CommandType::UseAbility;
          c.player = player_;
          c.units = selection_;
          c.unitType = static_cast<uint16_t>(abilityMode_);
          c.target = mouseWorldLeptons();
          queueOrder(std::move(c));
          orderSound(true);
          markers_.push_back({{static_cast<float>(c.target.x), static_cast<float>(c.target.y)}, 0, ui::uiBad()});
          if (!(SDL_GetModState() & SDL_KMOD_SHIFT)) abilityMode_ = -1;
          break;
        }
        if (attackGroundMode_) {
          attackGroundMode_ = false;
          pruneSelection();
          Command c;
          c.type = CommandType::AttackGround;
          c.player = player_;
          c.units = selection_;
          c.target = mouseWorldLeptons();
          queueOrder(std::move(c));
          orderSound(true);
          markers_.push_back({{static_cast<float>(c.target.x), static_cast<float>(c.target.y)}, 0, ui::uiBad()});
          break;
        }
        if (attackMoveMode_) {
          attackMoveMode_ = false;
          const Entity hit = pickUnit(mouse_, false);
          if (hit.valid() && sim_->registry().get<CUnit>(hit).owner != player_) orderAttack(hit);
          else orderMove(mouseWorldLeptons(), CommandType::AttackMove);
          break;
        }
        lmbDown_ = true;
        dragging_ = false;
        dragStart_ = mouse_;
      } else if (e.button.button == SDL_BUTTON_RIGHT) {
        if (attackMoveMode_ || attackGroundMode_ || abilityMode_ >= 0) {
          attackMoveMode_ = attackGroundMode_ = false;
          abilityMode_ = -1;
          break;
        }
        // Decided on release: a click orders, a drag lays out a formation front.
        rmbDown_ = true;
        rmbDragging_ = false;
        rmbStart_ = mouse_;
      } else if (e.button.button == SDL_BUTTON_MIDDLE) {
        mmbDown_ = true;
      }
      break;

    case SDL_EVENT_MOUSE_BUTTON_UP:
      if (e.button.button == SDL_BUTTON_MIDDLE) mmbDown_ = false;
      if (e.button.button == SDL_BUTTON_RIGHT && rmbDown_) {
        rmbDown_ = false;
        rightClick(rmbStart_, rmbDragging_, mouse_);
        rmbDragging_ = false;
      }
      if (e.button.button == SDL_BUTTON_LEFT && lmbDown_) {
        lmbDown_ = false;
        const bool add = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
        if (dragging_) {
          selectInBox(dragStart_, mouse_, add);
        } else if (const Entity card = cardAt(mouse_); card.valid()) {
          // A unit card: the whole bound unit (double-click: and look at it).
          const uint64_t now = SDL_GetTicks();
          if (!add) selection_.clear();
          for (Entity m : cardUnitsAt(mouse_))  // a stack card: every unit in it (9.27: units in no bound unit too)
            if (std::find(selection_.begin(), selection_.end(), m) == selection_.end()) selection_.push_back(m);
          if (card == lastCard_ && now - lastClickMs_ < 350 && !selection_.empty())
            centerOn({sim_->registry().get<CPosition>(selection_.front()).x, sim_->registry().get<CPosition>(selection_.front()).y});
          lastCard_ = card;
          lastClickMs_ = now;
        } else {
          const Entity hit = pickUnit(mouse_, true);
          const uint64_t now = SDL_GetTicks();
          if (hit.valid() && hit == lastClicked_ && now - lastClickMs_ < 350) {
            selectSameTypeOnScreen(hit);
          } else if (hit.valid()) {
            if (!add) selection_.clear();
            auto it = std::find(selection_.begin(), selection_.end(), hit);
            if (it == selection_.end()) selection_.push_back(hit);
            else if (add) selection_.erase(it);
          } else if (const Entity house = garrisonUnder(mouse_); house.valid()) {
            // A building our men hold: select the men inside.
            if (!add) selection_.clear();
            for (Entity m : sim_->registry().get<CGarrison>(house).occupants)
              if (sim_->registry().alive(m)) selection_.push_back(m);
          } else if (!add) {
            selection_.clear();
          }
          lastClicked_ = hit;
          lastClickMs_ = now;
        }
        dragging_ = false;
      }
      break;

    case SDL_EVENT_MOUSE_WHEEL:
      if (!uiMouse && e.wheel.y != 0) cam_.zoomStep(e.wheel.y > 0 ? +1 : -1, mouse_);
      break;

    case SDL_EVENT_KEY_DOWN: {
      if (uiKeys) break;
      if (online() && netKey(e.key)) break;
      const SDL_Keycode k = e.key.key;
      const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
      const Settings& K = settings_;
      if (K.pressed(InputAction::Menu, e.key)) {
        if (k == SDLK_ESCAPE && encyclopedia_->isOpen()) encyclopedia_->close();
        else if (k == SDLK_ESCAPE && formationPicker_) formationPicker_ = false;
        else if (k == SDLK_ESCAPE && (attackMoveMode_ || attackGroundMode_ || abilityMode_ >= 0)) {
          attackMoveMode_ = attackGroundMode_ = false;
          abilityMode_ = -1;
        }
        else if (k == SDLK_ESCAPE && !selection_.empty()) selection_.clear();
        else menus_->openInGameMenu();
      } else if (K.pressed(InputAction::AttackMove, e.key)) {
        pruneSelection();
        attackMoveMode_ = !selection_.empty();
        attackGroundMode_ = false;
      } else if (K.pressed(InputAction::AttackGround, e.key)) {
        startAttackGround();
      } else if (K.pressed(InputAction::Retreat, e.key)) {
        retreatSelection();
      } else if (K.pressed(InputAction::Lorries, e.key)) {
        toggleLorries();
      } else if (K.pressed(InputAction::LastAlert, e.key)) {
        jumpToAlert();
      } else if (K.pressed(InputAction::SelectIdle, e.key) || (k == SDLK_PERIOD && (e.key.mod & SDL_KMOD_SHIFT))) {
        selectIdle((e.key.mod & SDL_KMOD_SHIFT) != 0);
      } else if (K.pressed(InputAction::PhotoMode, e.key)) {
        togglePhotoMode();
      } else if (K.pressed(InputAction::Help, e.key)) {
        showHelp_ = !showHelp_;
      } else if (K.pressed(InputAction::Encyclopedia, e.key)) {
        if (encyclopedia_->isOpen()) encyclopedia_->close();
        else openEncyclopedia(sidebar_->hoveredType() >= 0 ? sidebar_->hoveredType() : -1);
      } else if (K.pressed(InputAction::Editor, e.key)) {
        if (editor_->makerTesting()) editor_->endMakerTest();  // back from a Mission Maker test
        else if (!editor_->makerOpen()) editor_->setActive(!editor_->active());
      } else if (K.pressed(InputAction::Debug, e.key)) {
        showDebug_ = !showDebug_;
      } else if (K.pressed(InputAction::RadioLog, e.key)) {
        showRadioLog_ = !showRadioLog_;
      } else if (K.pressed(InputAction::RangeRings, e.key)) {
        // Selection -> every unit -> off -> selection.
        settings_.rangeRings = settings_.rangeRings == 1 ? 2 : settings_.rangeRings == 2 ? 0 : 1;
        static const char* names[] = {"Range circles off", "Range circles: selection and the unit under the mouse",
                                      "Range circles: every unit in view"};
        showStatus(names[settings_.rangeRings]);
        saveSettings();
      } else if (K.pressed(InputAction::ToggleInfo, e.key)) {
        settings_.showInfoPanel = !settings_.showInfoPanel;
        saveSettings();
      } else if (K.pressed(InputAction::Screenshot, e.key)) {
        const std::time_t t = std::time(nullptr);
        char name[64];
        std::strftime(name, sizeof name, "screenshot_%Y%m%d_%H%M%S.png", std::localtime(&t));
        app_.requestScreenshot(app_.userDir() + name);
        showStatus(std::string("Screenshot saved to ") + app_.userDir() + name, 4);
      } else if (K.pressed(InputAction::Pause, e.key)) {
        paused_ = !paused_;
      } else if (K.pressed(InputAction::NextSide, e.key)) {
        for (int i = 1; i <= MAX_PLAYERS; ++i) {  // next active side
          const uint8_t p = static_cast<uint8_t>((player_ + i) % MAX_PLAYERS);
          if (players_[p].active) {
            setPlayer(p);
            break;
          }
        }
      } else if (K.pressed(InputAction::NextFormation, e.key)) {
        const int shape = selectionShape();
        if (shape >= 0) setFormation(static_cast<Formation>((shape + 1) % static_cast<int>(Formation::Count)));
      } else if (K.pressed(InputAction::Stop, e.key)) {
        pruneSelection();
        Command c;
        c.type = CommandType::Stop;
        c.units = selection_;
        issue(std::move(c));
      } else if (K.pressed(InputAction::SelectAll, e.key)) {
        selection_.clear();
        Registry& reg = sim_->registry();
        for (uint32_t i : reg.pool<CUnit>().entities())
          if (reg.pool<CUnit>().get(i).owner == player_) selection_.push_back(reg.handle(i));
      } else if (K.pressed(InputAction::Deploy, e.key)) {
        pruneSelection();
        Command c;
        c.type = CommandType::Deploy;
        c.units = selection_;
        issue(std::move(c));
      } else if (K.pressed(InputAction::Evacuate, e.key)) {
        evacuateSelection();
      } else if (K.pressed(InputAction::BindGroup, e.key)) {
        bindSelection();
      } else if (K.pressed(InputAction::UnbindGroup, e.key)) {
        unbindSelection();
      } else if (k == SDLK_DELETE && !editor_->active() && showDebug_) {  // debug only
        Command c;
        c.type = CommandType::Remove;
        c.units = selection_;
        issue(std::move(c));
        selection_.clear();
      } else if (K.pressed(InputAction::CentreSelection, e.key) && !selection_.empty()) {
        pruneSelection();
        if (!selection_.empty()) {
          const CPosition& p = sim_->registry().get<CPosition>(selection_.front());
          centerOn({p.x, p.y});
        }
      } else if (k >= SDLK_1 && k <= SDLK_4 && (e.key.mod & SDL_KMOD_ALT)) {
        // Alt+1..4: the selection's abilities, as on the buttons (9.15).
        const std::vector<int> list = selectionAbilities();
        const size_t i = static_cast<size_t>(k - SDLK_1);
        if (i < list.size()) useAbility(list[i]);
      } else if (k >= SDLK_0 && k <= SDLK_9) {
        const size_t g = static_cast<size_t>(k - SDLK_0);
        if (ctrl) {
          pruneSelection();
          groups_[g] = selection_;
        } else {
          std::erase_if(groups_[g], [&](Entity x) { return !sim_->registry().alive(x); });
          selection_ = groups_[g];
        }
      } else if (K.pressed(InputAction::SpeedUp, e.key)) {
        speed_ = std::min(8.0f, speed_ * 2);
      } else if (K.pressed(InputAction::SpeedDown, e.key)) {
        speed_ = std::max(0.25f, speed_ / 2);
      }
      break;
    }
    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Simulation & per-frame update
// ---------------------------------------------------------------------------
void GameScene::editorOpen(bool on) { editor_->setActive(on); }
void GameScene::missionMakerOpen(bool wizard) { editor_->openMissionMaker(wizard); }
float GameScene::sidebarWidth() const { return editor_ && editor_->makerOpen() ? 0.0f : Sidebar::kWidth; }

// The player's order heard: a radio click, a whistle for an infantry attack, an engine.
void GameScene::orderSound(bool attack) {
  if (!audio_ || mode_ != Mode::Game) return;
  Registry& reg = sim_->registry();
  int inf = 0, veh = 0;
  float x = 0, y = 0;
  for (Entity e : selection_) {
    if (!reg.alive(e)) continue;
    const UnitTypeDef& d = types_.get(reg.get<CUnit>(e).type);
    if (d.isStructure()) continue;
    (d.infantry() ? inf : veh)++;
    const CPosition& p = reg.get<CPosition>(e);
    x += static_cast<float>(p.x);
    y += static_cast<float>(p.y);
  }
  const int n = inf + veh;
  if (n == 0) return;
  audio_->onOrder(attack, inf, veh, x / n / LEPTONS_PER_TILE, y / n / LEPTONS_PER_TILE);
}

// Where the ear is, and what is moving and burning around it.
void GameScene::updateAudio(float dt) {
  if (!audio_ || !sim_) return;
  pioneer::audio::Listener ear;
  const Vec2f g = cam_.is3D() ? cameraFocus() : iso::screenToWorld(cam_.center());
  ear.x = g.x / LEPTONS_PER_TILE;
  ear.y = g.y / LEPTONS_PER_TILE;
  ear.zoom = cam_.zoom();
  ear.viewTiles = static_cast<float>(cam_.viewportW()) / (2.0f * cam_.zoom()) / 45.25f;
  audioBedsTimer_ -= dt;
  static AudioBeds beds;
  if (audioBedsTimer_ <= 0) {
    audioBedsTimer_ = 0.2f;
    beds = AudioBeds{};
    Registry& reg = sim_->registry();
    const float r2 = (ear.viewTiles * 1.3f) * (ear.viewTiles * 1.3f);
    auto& movers = reg.pool<CMover>();
    for (uint32_t e : movers.entities()) {
      if (!movers.get(e).active || !reg.pool<CUnit>().has(e)) continue;
      const CPosition& p = reg.pool<CPosition>().get(e);
      const float x = static_cast<float>(p.x) / LEPTONS_PER_TILE, y = static_cast<float>(p.y) / LEPTONS_PER_TILE;
      if ((x - ear.x) * (x - ear.x) + (y - ear.y) * (y - ear.y) > r2) continue;
      const UnitTypeDef& d = types_.get(reg.pool<CUnit>().get(e).type);
      if (d.infantry()) {
        ++beds.marching;
        beds.marchX += x;
        beds.marchY += y;
      } else if (d.locomotor == Locomotor::Amphibious && map_.inBounds(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT) &&
                 map_.info(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT).waterDepth > 0) {
        ++beds.afloat;  // an amtrac swimming: the engine under the churn of its tracks in the water (9.19)
        beds.afloatX += x;
        beds.afloatY += y;
      } else if (d.locomotor == Locomotor::Wheeled) {
        ++beds.wheeled;
        beds.wheeledX += x;
        beds.wheeledY += y;
      } else {
        ++beds.tracked;
        beds.trackedX += x;
        beds.trackedY += y;
      }
    }
    auto& structs = reg.pool<CStructure>();
    for (uint32_t e : structs.entities()) {
      const CUnit& u = reg.pool<CUnit>().get(e);
      const UnitTypeDef& d = types_.get(u.type);
      if (d.category == UnitCategory::Fortification || u.health * 10 > d.maxHealth * 4) continue;
      const CPosition& p = reg.pool<CPosition>().get(e);
      const float x = static_cast<float>(p.x) / LEPTONS_PER_TILE, y = static_cast<float>(p.y) / LEPTONS_PER_TILE;
      if ((x - ear.x) * (x - ear.x) + (y - ear.y) * (y - ear.y) > r2) continue;
      ++beds.burning;
      beds.fireX += x;
      beds.fireY += y;
    }
    auto centre = [](int n, float& x, float& y) {
      if (n > 0) {
        x /= static_cast<float>(n);
        y /= static_cast<float>(n);
      }
    };
    centre(beds.marching, beds.marchX, beds.marchY);
    centre(beds.wheeled, beds.wheeledX, beds.wheeledY);
    centre(beds.tracked, beds.trackedX, beds.trackedY);
    centre(beds.burning, beds.fireX, beds.fireY);
    centre(beds.afloat, beds.afloatX, beds.afloatY);
    // Rain on the land (9.22): a storm adds thunder. Snow and mist are quiet.
    const auto w = static_cast<pioneer::Weather>(sim_->environment().weather);
    beds.rain = w == pioneer::Weather::Storm ? 2 : w == pioneer::Weather::Rain ? 1 : 0;
  }
  if (player_ < players_.size()) {
    const FactionDef* army = types_.factions().get(players_[player_].faction);
    audio_->setVoiceFaction(players_[player_].faction, army ? army->voices : std::string());
    if (army) audio_->setFavouredMusic(army->music);
  }
  audio_->update(dt, ear, mode_ == Mode::Menu, menus_ && menus_->inGameMenuOpen(), paused_, speed_, beds);
}

void GameScene::applySettings() {
  ui::setColourBlind(settings_.colourSafe);
  for (int i = 0; i < MAX_PLAYERS; ++i)
    teamColors_[static_cast<size_t>(i)] = ui::sideColour(players_[static_cast<size_t>(i)].color | 0xFF000000u, i);
  app_.setFpsLimit(settings_.fpsLimit);
  app_.setVsync(settings_.vsync);
  if (audio_) {
    AudioVolumes v;
    v.master = settings_.volMaster;
    v.sfx = settings_.volEffects;
    v.voice = settings_.volVoices;
    v.music = settings_.volMusic;
    v.ambience = settings_.volAmbience;
    v.ui = settings_.volInterface;
    audio_->setVolumes(v);
    audio_->setVoiceOptions(settings_.voiceLines, settings_.subtitles);
  }
  // Switching between the 3D view and the classic one keeps looking at the same place.
  const bool want3D = settings_.view3D && !opt_.classic;
  if (want3D != cam_.is3D() && sim_) {
    const Vec2f f = cameraFocus();
    cam_.set3D(want3D);
    updateCameraBounds();
    focusCamera(f);
  }
}

void GameScene::saveSettings() { settings_.save(app_.userDir() + "settings.json"); }

void GameScene::onTick() {
  if (net_ && net_->tick()) return;  // a multiplayer battle: the lockstep runs simTick()
  simTick();
}

bool GameScene::online() const { return net_ && net_->inBattle() && mode_ == Mode::Game; }

NetGame& GameScene::net() {
  if (!net_) net_ = std::make_unique<NetGame>(*this);
  return *net_;
}

void GameScene::issue(Command c) {
  if (online()) {
    net_->submit(c);
    return;
  }
  sim_->queue(std::move(c));
}

void GameScene::simTick() {
  // Replays feed the recorded orders in at the tick they were given.
  if (mode_ == Mode::Replay) {
    if (sim_->tickCount() >= replayEnd_) {
      if (!paused_) showStatus("End of the replay", 5);
      paused_ = true;
      return;
    }
    while (replayNext_ < replayLog_.size() && replayLog_[replayNext_].tick <= sim_->tickCount())
      sim_->queueInternal(replayLog_[replayNext_++].cmd);
  }
  if (opt_.demo && sim_->tickCount() == 3) {
    Registry& reg = sim_->registry();
    std::vector<Entity> ger, rus;
    for (uint32_t i : reg.pool<CUnit>().entities())
      (reg.pool<CUnit>().get(i).owner == 0 ? ger : rus).push_back(reg.handle(i));
    const int32_t T = LEPTONS_PER_TILE;
    // Both sides advance on each other, fighting whatever they meet.
    selection_ = ger;
    if (!ger.empty() && !rus.empty()) {
      const CPosition& gp = reg.get<CPosition>(ger.front());
      const CPosition& rp = reg.get<CPosition>(rus.front());
      orderMove({rp.x + 4 * T, rp.y}, CommandType::AttackMove);
      Command c;
      c.type = CommandType::AttackMove;
      c.player = 1;
      c.units = rus;
      c.target = {gp.x - 4 * T, gp.y};
      sim_->queue(std::move(c));
    }
  }
  sim_->tick();
  if (mode_ == Mode::Replay && !replayDrift_) {
    // A replay made by other rules or another version stops matching the
    // game it recorded: say so once, rather than show a battle that never was.
    const HashTrace::Mismatch m = replayTrace_.check(*sim_);
    if (m.found) {
      replayDrift_ = m.tick;
      PNR_WARN_CH(Sim, "Replay out of step at tick %u: recorded %016llx, now %016llx", m.tick,
                  static_cast<unsigned long long>(m.expected), static_cast<unsigned long long>(m.got));
      showStatus("This replay no longer matches the game it recorded (from " + std::to_string(m.tick / 900) + ":" +
                     (m.tick / 15 % 60 < 10 ? "0" : "") + std::to_string(m.tick / 15 % 60) +
                     "). It was made with other rules or another version.",
                 8);
    }
  }
  editor_->onSimTick(sim_->spawnLog());
  updateCallIns();
  const auto& events = sim_->events();
  for (const SimEvent& ev : events) bus_.publish(ev);
  bus_.dispatch();
  for (const SimEvent& ev : events) {
    const bool seen = watching(ev.at.x, ev.at.y) || (ev.type == EventType::Fire && watching(ev.from.x, ev.from.y));
    fx_.onEvent(ev, seen, teamColors_);
    if (audio_) audio_->onEvent(ev, *sim_, player_, mode_ == Mode::Game);
    announce(ev);
    callInEvent(ev);
    barkFor(ev, seen);
    if (seen || mode_ == Mode::Replay) noteAction(ev);
    if (!opt_.showcase.empty() && (ev.type == EventType::Impact || ev.type == EventType::UnitDied) && seen)
      hot_.push_back({ev.at, showTime_});
    if (mode_ == Mode::Menu && (ev.type == EventType::Impact || ev.type == EventType::UnitDied) && (frame_ % 90 == 0 || attractFocus_.x < 0))
      attractFocus_ = {static_cast<float>(ev.at.x), static_cast<float>(ev.at.y)};
    if (ev.type == EventType::StructurePlaced) {
      // Clear trees and rocks from under a new structure.
      const UnitTypeDef& d = types_.get(ev.unitType);
      const int32_t x0 = ev.at.x - d.footW * 128, y0 = ev.at.y - d.footH * 128;
      std::erase_if(map_.props(), [&](const Prop& p) {
        return !p.piece && p.x >= x0 && p.y >= y0 && p.x < x0 + d.footW * 256 && p.y < y0 + d.footH * 256;
      });
      // Fences and walls across the plot go too (the rest of each run stays whole, its ends get posts).
      bool cut = false;
      const float fx0 = x0 / 256.0f, fy0 = y0 / 256.0f;
      map_.cutBarriers([&](Vec2f q) {
        const bool in = q.x >= fx0 && q.y >= fy0 && q.x < fx0 + d.footW && q.y < fy0 + d.footH;
        cut = cut || in;
        return in;
      });
      if (cut) map_.rebuildBarrierPieces();
    }
  }
}

// Messages for the side being commanded.
void GameScene::announce(const SimEvent& ev) {
  switch (ev.type) {
    case EventType::UnitReady:
      if (ev.owner != player_) break;
      if (mode_ != Mode::Game) break;
      if (types_.get(ev.unitType).isStructure()) showStatus("Construction complete: " + types_.get(ev.unitType).name + " ready to place", 3);
      else showStatus(types_.get(ev.unitType).name + " ready", 2);
      break;
    case EventType::CannotBuild: {
      if (ev.owner != player_) break;
      const UnitTypeDef& d = types_.get(ev.unitType);
      if (sim_->playerState(player_).credits < d.cost) showStatus("Not enough supplies", 2.5f);
      else if (d.deploysTo >= 0) showStatus("Can't deploy here: needs flat, open ground", 2.5f);
      else showStatus("Can't build " + d.name + " there", 2.5f);
      break;
    }
    case EventType::UnderAttack: {
      if (ev.owner != player_ || mode_ != Mode::Game) break;
      const Vec2f at{static_cast<float>(ev.at.x), static_cast<float>(ev.at.y)};
      // A fight already flagged close by: just bring it up to date.
      for (Alert& a : alerts_)
        if (std::hypot(a.at.x - at.x, a.at.y - at.y) < 20.0f * LEPTONS_PER_TILE) {
          a = {at, 0};
          return;
        }
      alerts_.push_back({at, 0});
      if (alerts_.size() > 8) alerts_.erase(alerts_.begin());
      // Said only when the fight is off screen: on screen you can see it.
      if (!watching(ev.at.x, ev.at.y)) {
        const UnitTypeDef& d = types_.get(ev.unitType);
        showStatus(std::string(d.isStructure() ? "Our base is under attack" : "Our units are under attack") + "  (Ctrl+Space: go there)", 3);
        if (audio_) audio_->ui("ui_denied");
      }
      break;
    }
    case EventType::VehicleCaptured:  // 9.29
      if (mode_ != Mode::Game) break;
      if (ev.owner == player_) showStatus("Our men have taken an abandoned " + types_.get(ev.unitType).name + ": it fights for us now", 4);
      else if (!sim_->allied(ev.owner, player_) && sim_->vision().visible(player_, ev.at.x >> LEPTON_SHIFT, ev.at.y >> LEPTON_SHIFT))
        showStatus("The enemy has taken an abandoned " + types_.get(ev.unitType).name, 3);
      break;
    case EventType::PointCaptured:
      if (mode_ != Mode::Game) break;
      if (ev.owner == player_) showStatus("Logistics point taken: the office is up and three supply trucks are on their way", 4);
      else if (sim_->allied(ev.owner, player_)) showStatus("An ally has taken a logistics point", 3);
      break;
    case EventType::ConvoyArrived:
      if (ev.owner == player_ || revealMap_) {
        char txt[32];
        std::snprintf(txt, sizeof txt, "+$%d", ev.amount);
        floaters_.push_back({{static_cast<float>(ev.at.x), static_cast<float>(ev.at.y)}, 0, txt});
      }
      break;
    case EventType::ScoutFallsBack:
      // Once in a while, not for every scout every time.
      if (ev.owner == player_ && mode_ == Mode::Game && frame_ - lastScoutNote_ > 600) {
        lastScoutNote_ = frame_;
        showStatus("Scout falling back: enemy close", 2.5f);
      }
      break;
    case EventType::ScriptMessage:
      if (ev.owner == ANY_PLAYER || ev.owner == player_) messages_.push_back({ev.text, 0});
      break;
    case EventType::ObjectivesChanged:
      if (ev.owner == ANY_PLAYER || sim_->allied(ev.owner, player_)) showStatus("Objectives updated", 2.5f);
      break;
    case EventType::CameraTo:
      if ((ev.owner == ANY_PLAYER || ev.owner == player_) && ev.at.x >= 0 && mode_ == Mode::Game) {
        panDuration_ = 0;
        centerOn(ev.at);
      }
      break;
    case EventType::Transmission:
    case EventType::CinematicChanged:
    case EventType::CameraPan:
    case EventType::PlaySound:
    case EventType::PlayMusic:
    case EventType::CountdownDone:
    case EventType::PlayAreaChanged:
      onMissionEvent(ev);
      break;
    case EventType::SequenceStarted:
    case EventType::SequenceEnded:
    case EventType::SceneEffect:
      onSceneEvent(ev);
      break;
    case EventType::PhaseChanged:
      // (The chapter card belongs to the cutscene tools of 9.22; for now the phase is announced in a line.)
      if (mode_ != Mode::Menu && ev.amount > 0 && !ev.text.empty()) showStatus(ev.text, 5.0f);
      if (mode_ == Mode::Game && ev.amount > 0) takeCheckpoint(ev.amount, ev.text);
      PNR_INFO_CH(Script, "Phase %d: %s", ev.amount, ev.text.c_str());
      break;
    case EventType::WaveArrived:
      PNR_DEBUG_CH(Script, "Wave '%s': %d units for side %u", ev.text.c_str(), ev.amount, ev.owner);
      break;
    case EventType::PlayerWon:
      if (mode_ == Mode::Menu) break;
      banner_ = sim_->allied(ev.owner, player_) ? "VICTORY" : players_[ev.owner].name + " wins";
      if (!sim_->allied(ev.owner, player_) && players_[player_].human) {
        banner_ = "DEFEAT";
        lostMission_ = true;
      }
      bannerTime_ = 8;
      if (audio_ && mode_ == Mode::Game) audio_->endOfBattle(sim_->allied(ev.owner, player_));
      if (mode_ == Mode::Game) missionOver(sim_->allied(ev.owner, player_));
      break;
    case EventType::PlayerDefeated: {
      if (mode_ == Mode::Menu) break;
      banner_ = players_[ev.owner].name + " has been defeated";
      bannerTime_ = 6;
      // Last side standing (with its allies) wins.
      bool enemiesLeft = false;
      for (uint8_t p = 0; p < MAX_PLAYERS; ++p)
        if (players_[p].active && !sim_->allied(p, player_) && !sim_->playerState(p).defeated) enemiesLeft = true;
      // A mission whose script declares victory decides for itself when it is won.
      bool scripted = false;
      for (const Trigger& t : scenario_.triggers)
        for (const Action& a : t.actions) scripted = scripted || a.type == ActionType::Victory;
      if (ev.owner == player_) {
        banner_ = "DEFEAT";
        lostMission_ = true;
      }
      else if (!enemiesLeft && !scripted && !sim_->playerState(player_).defeated) banner_ = "VICTORY";
      else if (scripted && ev.owner != player_) {
        banner_.clear();  // the enemy's last wave is gone, not the enemy
        break;
      }
      if (audio_ && mode_ == Mode::Game && (banner_ == "VICTORY" || banner_ == "DEFEAT")) audio_->endOfBattle(banner_ == "VICTORY");
      if (mode_ == Mode::Game && (banner_ == "VICTORY" || banner_ == "DEFEAT")) missionOver(banner_ == "VICTORY");
      break;
    }
    default:
      break;
  }
}

// Damaged buildings smoke and burn.
void GameScene::drawStructureEffects(float dt) {
  if (dt <= 0) return;
  Registry& reg = sim_->registry();
  auto& structs = reg.pool<CStructure>();
  for (uint32_t e : structs.entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    const UnitTypeDef& d = types_.get(u.type);
    if (d.category == UnitCategory::Fortification) continue;
    const float hp = static_cast<float>(u.health) / std::max(1, d.maxHealth);
    if (hp > 0.6f) continue;
    const CPosition& p = reg.pool<CPosition>().get(e);
    if (!watching(p.x, p.y)) continue;
    fx_.emitDamage({p.x, p.y}, d.footW, 1.0f - hp, dt);
  }
  // Damaged vehicles (9.22, 7b): a thin smoke from the engine deck below half
  // strength, thicker as they get worse. Enemies only while seen.
  auto& units = reg.pool<CUnit>();
  for (uint32_t e : units.entities()) {
    if (structs.has(e)) continue;
    const CUnit& u = units.get(e);
    const UnitTypeDef& d = types_.get(u.type);
    if (d.infantry() || d.isStructure()) continue;
    const float hp = static_cast<float>(u.health) / std::max(1, d.maxHealth);
    if (hp > 0.5f || u.health <= 0) continue;
    const CPosition& p = reg.pool<CPosition>().get(e);
    if (!watching(p.x, p.y)) continue;
    if (!sim_->allied(u.owner, player_) && !sim_->unitVisibleTo(player_, e)) continue;
    fx_.emitDamage({p.x, p.y}, 0, (0.5f - hp) * 1.2f, dt * 0.5f);
  }
}

void GameScene::onUpdate(float dt, float alpha) {
  pioneer::debug::DebugDraw::global().endFrame(dt);  // last frame's shapes have been drawn
  updateDebugSun(dt);
  updateDevTools();
  if (net_) net_->update();
  hotReload_.update(content_.fileSystem(), dt, &assets_);
  if (opt_.monkey > 0) monkeyStep();
  if (!opt_.showcase.empty() && mode_ == Mode::Game) showcaseStep(dt);
  alpha_ = alpha;
  time_ += dt;
  cam_.setViewport(app_.pixelWidth(), app_.pixelHeight());

  Vec2f pan;
  const bool* keys = SDL_GetKeyboardState(nullptr);
  const SDL_Keymod mods = SDL_GetModState();
  const bool inMenu = mode_ == Mode::Menu || menus_->wantsInput();
  if (!ImGui::GetIO().WantTextInput && !inMenu) {
    if (settings_.held(InputAction::ScrollLeft, keys, mods)) pan.x -= 1;
    if (settings_.held(InputAction::ScrollRight, keys, mods)) pan.x += 1;
    if (settings_.held(InputAction::ScrollUp, keys, mods)) pan.y -= 1;
    if (settings_.held(InputAction::ScrollDown, keys, mods)) pan.y += 1;
  }
  // Edge scrolling works over the sidebar and panels too (they touch the
  // screen edges), but not while dragging a slider or a window.
  if (!app_.offscreen() && settings_.edgeScroll && !inMenu && SDL_GetMouseFocus() == app_.window() && !mmbDown_ &&
      !ImGui::IsAnyItemActive()) {
    const float w = static_cast<float>(app_.pixelWidth()), h = static_cast<float>(app_.pixelHeight());
    if (mouse_.x <= kEdgeScrollPx) pan.x -= 1;
    if (mouse_.x >= w - 1 - kEdgeScrollPx) pan.x += 1;
    if (mouse_.y <= kEdgeScrollPx) pan.y -= 1;
    if (mouse_.y >= h - 1 - kEdgeScrollPx) pan.y += 1;
  }
  // Screen lock: the cursor stays in the window while playing.
  const bool lock = settings_.mouseLock && !inMenu;
  if (lock != app_.mouseLock()) app_.setMouseLock(lock);
  if (pan.x != 0 || pan.y != 0) cam_.pan(pan * (kScrollSpeed * settings_.scrollSpeed * dt));
  if (!ImGui::GetIO().WantTextInput && !inMenu) cameraKeys(dt);
  if (cam_.is3D()) {
    // The camera rides over the ground: its target follows the height below it.
    const Vec3f t = cam_.target();
    const float ground = std::max<float>(map_.heightAt(t.x * 256.0f, t.y * 256.0f), map_.waterLevel()) / HEIGHT_UNITS_PER_TILE;
    const float k = std::min(1.0f, dt * 4.0f);
    if (std::abs(ground - t.z) > 1e-3f) cam_.setTarget({t.x, t.y, t.z + (ground - t.z) * k});
  }

  ++frame_;
  updateAudio(dt);
  if (mode_ == Mode::Menu) {
    // The menu's battle: drift slowly over the field; start another when it's decided.
    attractTime_ += dt;
    // Ease toward wherever the fighting is (or a base, before it starts).
    const float k = std::min(1.0f, dt * 0.4f);
    if (cam_.is3D()) {
      const Vec2f c = cameraFocus();
      focusCamera({c.x + (attractFocus_.x - c.x) * k, c.y + (attractFocus_.y - c.y) * k});
      cam_.rotate(dt * 0.035f, 0);  // and slowly circle the field
    } else {
      const Vec2f want = groundToScreenWorld(attractFocus_.x, attractFocus_.y);
      const Vec2f c = cam_.center();
      cam_.setCenter({c.x + (want.x - c.x) * k, c.y + (want.y - c.y) * k});
    }
    if (attractTime_ > 600 || sim_->playerState(0).defeated || sim_->playerState(1).defeated) startAttract();
  }
  for (Message& m : messages_) m.age += dt;
  std::erase_if(messages_, [](const Message& m) { return m.age > 14.0f; });
  if (opt_.editorDemo) runEditorDemo();
  if (opt_.liveDemo) runLiveDemo();
  if (opt_.editorSelfTest) runEditorSelfTest();
  if (opt_.makerSelfTest) runMakerSelfTest();
  if (opt_.economyDemo) runEconomyDemo();
  if (opt_.gallery) runGallery();
  if (opt_.battleDemo) runBattleDemo();
  if (opt_.baseDemo) runBaseDemo();
  if (opt_.orgDemo) runOrgDemo();
  if (opt_.worksDemo) runWorksDemo();
  if (opt_.formationDemo) runFormationDemo();
  if (opt_.coverDemo) runCoverDemo();
  if (opt_.sightDemo) runSightDemo();
  if (opt_.townDemo) runTownDemo();
  if (opt_.flowSelfTest) runFlowSelfTest();
  if (opt_.netSelfTest && frame_ == 30) net().startSelfTest(opt_.netSelfTest == 2);
  if (frame_ == 3 && (opt_.hostPort > 0 || !opt_.join.empty())) {
    std::string err;
    const std::string name = opt_.playerName.empty() ? settings_.playerName : opt_.playerName;
    const bool ok = opt_.hostPort > 0 ? net().host(name, static_cast<uint16_t>(opt_.hostPort), "", err)
                                      : net().join(opt_.join, name, "", err);
    if (ok) {
      if (mode_ != Mode::Menu) toMainMenu();  // the lobby is over the menu's battle
      menus_->openMultiplayer();
    } else showStatus("Multiplayer: " + err, 8);
  }
  if (opt_.modsSelfTest) runModsSelfTest();
  if (opt_.toolsSelfTest) runToolsSelfTest();
  editor_->update(dt);
  sidebar_->update(dt);
  drawStructureEffects(dt * timeScale());
  if (bannerTime_ > 0) bannerTime_ -= dt;
  // Ground the battle reshaped (levelled building plots).
  for (const Map::TileRect& r : map_.takeHeightEdits()) terrain_.markHeightsDirty(r.x0, r.y0, r.x1, r.y1);
  updateGroundWear();
  terrain_.update();
  updateRockFaces();
  // Intel instead of fog (9.3): the ground is never darkened - except outside
  // a mission's play area (and the mission's camera, radio and clocks).
  updateMission(dt);
  updateScenes(dt);
  updateSetPieces(dt);
  updateIntel();
  terrain_.updateFog(dt);
  fx_.update(dt * timeScale());
  fx_.trackShells(*sim_, alpha_, dt * timeScale());  // shells in flight on their arcs (9.25)
  hovered_ = app_.offscreen() || ImGui::GetIO().WantCaptureMouse ? Entity{} : pickUnit(mouse_, false);
  updateCursor();

  for (Marker& m : markers_) m.age += dt;
  if (attackMoveMode_ || attackGroundMode_ || abilityMode_ >= 0) {
    pruneSelection();
    if (selection_.empty()) {
      attackMoveMode_ = attackGroundMode_ = false;
      abilityMode_ = -1;
    }
  }
  updateReplayCamera(dt);
  for (Alert& a : alerts_) a.age += dt;
  std::erase_if(alerts_, [](const Alert& a) { return a.age > 60.0f; });
  std::erase_if(markers_, [](const Marker& m) { return m.age > (m.slot ? 1.2f : 0.6f); });
  for (Floater& f : floaters_) f.age += dt;
  std::erase_if(floaters_, [](const Floater& f) { return f.age > 2.2f; });
  if (statusTime_ > 0) statusTime_ -= dt;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void GameScene::onRender() {
  if (!opt_.showcase.empty() && (showPhase_ == 0 || opt_.showcaseNoVideo) && mode_ == Mode::Game) {  // fast-forwarding to the recording: nothing to see
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    return;
  }
  if (cam_.is3D()) {
    render3D();
    return;
  }
  glClearColor(0.05f, 0.05f, 0.045f, 1.0f);
  glClearDepth(1.0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  renderer_.resetStats();
  pruneSelection();

  {
    // Colour grade per biome: worn, slightly faded colours like period film.
    static const float kGrade[5][4] = {
        {1.03f, 1.00f, 0.93f, 0.86f},  // temperate
        {0.97f, 1.00f, 1.05f, 0.82f},  // winter
        {1.05f, 1.00f, 0.90f, 0.90f},  // desert
        {1.00f, 1.03f, 0.95f, 0.94f},  // tropical
        {0.98f, 0.98f, 0.97f, 0.74f},  // urban
    };
    static const float kNone[4] = {1, 1, 1, 1};
    // The classic view has no pipeline: the hour and the weather go into the colours.
    prepareLighting(false, settings_.atmosphere ? kGrade[static_cast<int>(map_.biome) % 5] : kNone);
  }
  terrain_.draw(cam_, time_);
  renderer_.beginWorld(cam_);

  const RectF view = cam_.visibleWorld(120);
  const bool fog = fogEnabled();
  const BattleFx::FogAt fogAt = [&](int tx, int ty) -> uint8_t { return fog ? intelAt(tx, ty) : 255; };

  drawGroundLayer(view);
  fx_.drawGround(renderer_, view, fogAt);
  for (Entity e : selection_) {
    const UnitTypeDef& d = types_.get(sim_->registry().get<CUnit>(e).type);
    if (d.isStructure()) {
      // Structures: mark the corners of the footprint.
      const CStructure& st = sim_->registry().get<CStructure>(e);
      for (int cy : {st.ty, st.ty + st.h})
        for (int cx : {st.tx, st.tx + st.w}) {
          const Vec2f s = groundToScreenWorld(cx * 256.0f, cy * 256.0f);
          renderer_.rect(std::floor(s.x) - 2, std::floor(s.y) - 1, 5, 3, ui::uiGood());
        }
      continue;
    }
    const Vec2f s = unitScreenWorld(e.index);
    renderer_.sprite(d.radius > 60 ? art_.selectLarge : art_.selectSmall, s.x, s.y, kWhite, ui::uiGood());
  }
  drawUnits(view);
  renderer_.flush();
  renderer_.setGrade(grade_[0], grade_[1], grade_[2], grade_[3]);  // fire and flashes keep their brightness at night
  fx_.drawAir(renderer_, view, fogAt);
  if (!bareView()) drawOverlays(view, true);
}

// Health bars, order markers, the editor's and sidebar's tools, a formation
// front being dragged, the selection box. In 3D these are flat on the screen.
void GameScene::drawOverlays(const RectF& view, bool markers) {
  // Health bars: the selection, the unit under the mouse, and (debug) every damaged unit.
  Registry& reg = sim_->registry();
  for (Entity e : selection_) drawHealthBar(e.index, true);
  if (hovered_.valid() && reg.alive(hovered_) &&
      std::find(selection_.begin(), selection_.end(), hovered_) == selection_.end())
    drawHealthBar(hovered_.index, false);
  if (allHealthBars_) {
    auto& units = reg.pool<CUnit>();
    for (size_t i = 0; i < units.size(); ++i) {
      const uint32_t e = units.entities()[i];
      const CUnit& u = units.data()[i];
      if (u.health >= types_.get(u.type).maxHealth) continue;
      const CPosition& p = reg.pool<CPosition>().get(e);
      if (u.owner != player_ && !watching(p.x, p.y)) continue;
      if (view.contains(unitScreenWorld(e))) drawHealthBar(e, false);
    }
  }

  for (const Marker& m : markers_) {
    if (!markers) break;
    const float life = m.slot ? 1.2f : 0.6f;
    const uint8_t alpha = static_cast<uint8_t>(255 * std::max(0.0f, 1.0f - m.age / life));
    const Vec2f ms = groundToScreenWorld(m.pos.x, m.pos.y);
    const uint32_t col = (m.color & 0x00FFFFFFu) | (uint32_t(alpha) << 24);
    if (m.slot) renderer_.rect(std::floor(ms.x) - 2, std::floor(ms.y) - 2, 4, 4, col);  // where one unit will stand
    else renderer_.sprite(art_.moveMarker, ms.x, ms.y, kWhite, col);
  }
  editor_->renderWorld(renderer_);
  sidebar_->renderWorld(renderer_);
  // A formation front being dragged out: the line, a mark where every unit
  // will stand, and a tick showing which way the front will face.
  if (rmbDragging_ && !selection_.empty()) {
    const Vec2f a = groundAt(rmbStart_), b = groundAt(mouse_);
    const int n = std::clamp(static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) / 40.0f), 2, 200);
    for (int i = 0; i <= n; ++i) {
      const float t = static_cast<float>(i) / n;
      const Vec2f s = groundToScreenWorld(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
      renderer_.rect(std::floor(s.x) - 1, std::floor(s.y) - 1, 3, 3, ui::uiGood());
    }
    Vec2i mid;
    Angle facing = 0;
    int32_t width = 0;
    if (draggedFront(rmbStart_, mouse_, mid, facing, width)) {
      const int shape = std::max(0, selectionShape());
      const std::vector<Vec2i> slots = sim_->formationPreview(selection_, mid, static_cast<Formation>(shape), facing, width);
      if (slots.size() <= 600)
        for (const Vec2i& p : slots) {
          const Vec2f s = groundToScreenWorld(static_cast<float>(p.x), static_cast<float>(p.y));
          renderer_.rect(std::floor(s.x) - 3, std::floor(s.y) - 3, 6, 6, rgba8(20, 40, 16, 200));
          renderer_.rect(std::floor(s.x) - 2, std::floor(s.y) - 2, 4, 4, rgba8(190, 255, 150));
        }
      const float fx = static_cast<float>(cosQ16(facing)) / 65536.0f, fy = static_cast<float>(sinQ16(facing)) / 65536.0f;
      for (int i = 1; i <= 6; ++i) {  // the way the front faces
        const Vec2f s = groundToScreenWorld(static_cast<float>(mid.x) + fx * 60.0f * i, static_cast<float>(mid.y) + fy * 60.0f * i);
        renderer_.rect(std::floor(s.x) - 1, std::floor(s.y) - 1, 3, 3, rgba8(236, 200, 96));
      }
    }
  }
  renderer_.flush();

  if (dragging_) {
    renderer_.beginScreen(app_.pixelWidth(), app_.pixelHeight());
    const RectF r = RectF::fromPoints(dragStart_, mouse_);
    renderer_.rect(r.x0, r.y0, r.width(), r.height(), rgba8(120, 236, 96, 28));
    renderer_.rectOutline(std::floor(r.x0), std::floor(r.y0), std::floor(r.width()), std::floor(r.height()), 1,
                          ui::uiGood());
    renderer_.flush();
  }
}

// Oil stains and trenches: flat on the ground, under everything else.
void GameScene::drawGroundLayer(const RectF& view) {
  const bool fog = fogEnabled();
  // Visible tile range: the corners of the view, mapped to the ground.
  const float vw = static_cast<float>(app_.pixelWidth()), vh = static_cast<float>(app_.pixelHeight());
  int tx0 = map_.width(), ty0 = map_.height(), tx1 = 0, ty1 = 0;
  for (Vec2f c : {Vec2f{0, 0}, Vec2f{vw, 0}, Vec2f{0, vh + 200}, Vec2f{vw, vh + 200}, Vec2f{0, -200}, Vec2f{vw, -200}}) {
    const Vec2f g = groundAt(c);
    tx0 = std::min(tx0, static_cast<int>(g.x / 256) - 2);
    ty0 = std::min(ty0, static_cast<int>(g.y / 256) - 2);
    tx1 = std::max(tx1, static_cast<int>(g.x / 256) + 2);
    ty1 = std::max(ty1, static_cast<int>(g.y / 256) + 2);
  }
  tx0 = std::max(0, tx0);
  ty0 = std::max(0, ty0);
  tx1 = std::min(map_.width() - 1, tx1);
  ty1 = std::min(map_.height() - 1, ty1);
  auto fogTint = [&](int tx, int ty, float alpha) -> uint32_t {
    float k = 1.0f;
    if (fog) {
      const uint8_t f = terrain_.fogAt(tx, ty);
      if (f == 0) return 0;
      k = f < 128 ? 0.48f * f / 128.0f : 0.48f + 0.52f * (f - 128) / 127.0f;
    }
    const uint8_t c = static_cast<uint8_t>(255 * k);
    return rgba8(c, c, c, static_cast<uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255));
  };
  for (int ty = ty0; ty <= ty1; ++ty)  // river ice, at the water's surface (9.11)
    for (int tx = tx0; tx <= tx1; ++tx) {
      if (!map_.iced(tx, ty)) continue;
      const Vec2f s = project(tx * 256.0f + 128, ty * 256.0f + 128, map_.waterLevel());
      if (!view.contains(s)) continue;
      renderer_.sprite(art_.ice[0], s.x, s.y, kWhite, kWhite);
      if (hash2(tx, ty, 11) % 4 == 0) renderer_.sprite(art_.ice[1 + hash2(tx, ty, 13) % 3], s.x, s.y, kWhite, kWhite);
    }
  for (int ty = ty0; ty <= ty1; ++ty)
    for (int tx = tx0; tx <= tx1; ++tx) {
      const uint8_t oil = map_.oil(tx, ty);
      if (!oil) continue;
      const Vec2f s = groundToScreenWorld(tx * 256.0f + 128, ty * 256.0f + 128);
      if (!view.contains(s)) continue;
      const uint32_t tint = fogTint(tx, ty, 0.35f + oil / 255.0f * 0.65f);
      if (tint) renderer_.sprite(art_.oil[hash2(tx, ty, 5) & 3], s.x, s.y, kWhite, tint);
    }
  // Trenches join up with their neighbours.
  Registry& reg = sim_->registry();
  for (uint32_t e : reg.pool<CStructure>().entities()) {
    const CUnit& u = reg.pool<CUnit>().get(e);
    if (u.type >= trenchTypes_.size() || !trenchTypes_[u.type]) continue;
    const CStructure& st = reg.pool<CStructure>().get(e);
    if (st.tx < tx0 || st.tx > tx1 || st.ty < ty0 || st.ty > ty1) continue;
    if (fog && !structureKnown(e)) continue;
    auto isTrench = [&](int x, int y) {
      const Entity o = sim_->structureAt(x, y);
      return o.valid() && trenchTypes_[reg.get<CUnit>(o).type];
    };
    const int mask = (isTrench(st.tx + 1, st.ty) ? 1 : 0) | (isTrench(st.tx, st.ty + 1) ? 2 : 0) |
                     (isTrench(st.tx - 1, st.ty) ? 4 : 0) | (isTrench(st.tx, st.ty - 1) ? 8 : 0);
    const float cx = st.tx * 256.0f + 128, cy = st.ty * 256.0f + 128;
    const Vec2f s = groundToScreenWorld(cx, cy);
    const uint32_t tint = fogTint(st.tx, st.ty, 1.0f);
    // Draped over the ground, so trenches follow slopes instead of floating.
    const float h0 = static_cast<float>(map_.heightAt(cx, cy));
    if (tint)
      renderer_.spriteDraped(art_.trench[static_cast<size_t>(mask)], s.x, s.y, tint, 8, [&](float dx, float dy) {
        // Screen offset back to ground (on the flat), then the height there.
        const float lx = cx + (dx / 32.0f + dy / 16.0f) * 128.0f, ly = cy + (dy / 16.0f - dx / 32.0f) * 128.0f;
        return (static_cast<float>(map_.heightAt(lx, ly)) - h0) * kPxPerUnit;
      });
  }
}

// Units, wrecks and props, sorted back to front. Vehicles with turrets are two
// sprites: the hull, then the turret on top at its own pivot and facing.
void GameScene::drawUnits(const RectF& view) {
  Registry& reg = sim_->registry();
  refreshBridges();
  const bool fog = fogEnabled();
  drawList_.clear();
  uint32_t order = 0;
  const bool threeD = cam_.is3D();
  for (const Prop& p : map_.props()) {
    if (!threeD) {
      const Vec2f flat = iso::worldToScreen(static_cast<float>(p.x), static_cast<float>(p.y));
      if (flat.x < view.x0 || flat.x > view.x1 || flat.y < view.y0 || flat.y > view.y1 + 400) continue;
    }
    float ph = map_.heightAt(static_cast<float>(p.x), static_cast<float>(p.y));
    // 9.29: a railway's girder span stands on its piers with the deck just above the water (the model's deck is 44
    // of its voxels up, two height units each).
    if (p.kind == PropKind::RailBridge) ph = std::max(ph, static_cast<float>(map_.waterLevel() + Map::kRailDeckLift)) - 44.0f * 2.0f;
    const Vec2f s = project(static_cast<float>(p.x), static_cast<float>(p.y), ph);
    if (!view.contains(s)) continue;
    uint32_t tint = kWhite;
    if (fog) {
      const uint8_t f = terrain_.fogAt(p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT);
      if (f == 0) continue;
      const float k = f < 128 ? 0.48f * f / 128.0f : 0.48f + 0.52f * (f - 128) / 127.0f;
      const uint8_t c = static_cast<uint8_t>(255 * k);
      tint = rgba8(c, c, c);
    }
    const auto& variants = art_.props[static_cast<size_t>(p.kind)];
    drawList_.push_back({iso::depthKey(p.x, p.y), order++, variants[p.variant % variants.size()], s.x, s.y, kWhite, tint,
                         static_cast<float>(p.x), static_cast<float>(p.y), ph});
    drawList_.back().blend = 0.06f;  // grass round the trunk or stone
    if (threeD && p.yaw >= 0) {  // 9.28: turned to its edge, its street, its yard
      drawList_.back().yaw = static_cast<float>(p.yaw) * (6.2831853f / ANGLE_FULL);
      drawList_.back().turned = true;
      if (p.len) drawList_.back().stretch = p.len / 256.0f;  // a barrier's piece, fitted to its run
    }
    // Trees a size smaller (9.22): the woods read as woods without swallowing what stands among them.
    switch (p.kind) {
      case PropKind::Tree:
      case PropKind::Pine:
      case PropKind::SnowPine:
      case PropKind::Palm:
      case PropKind::JungleTree:
      case PropKind::DeadTree: drawList_.back().scale = 0.82f; break;
      default: break;
    }
  }
  // Logistics points: a fenced compound with crates and fuel drums, a gate in
  // front; the office of whoever takes it goes up inside.
  if (auto fence = art_.joined.find("fence"); fence != art_.joined.end()) {
    constexpr int R = 3;  // compound: 7 x 7 tiles, fence on the border
    for (const Vec2i& sp : map_.supplyPoints) {
      const Vec2f c = groundToScreenWorld(sp.x * 256.0f + 128, sp.y * 256.0f + 128);
      if (c.x < view.x0 - 300 || c.x > view.x1 + 300 || c.y < view.y0 - 200 || c.y > view.y1 + 300) continue;
      auto onFence = [&](int x, int y) {
        const int dx = x - sp.x, dy = y - sp.y;
        if (std::abs(dx) > R || std::abs(dy) > R || (std::abs(dx) != R && std::abs(dy) != R)) return false;
        return !(dy == R && (dx == 0 || dx == 1));  // the gate
      };
      auto put = [&](int frame, float lx, float ly) {
        const int tx = static_cast<int>(lx) >> LEPTON_SHIFT, ty = static_cast<int>(ly) >> LEPTON_SHIFT;
        uint32_t tint = kWhite;
        if (fog) {
          const uint8_t f = terrain_.fogAt(tx, ty);
          if (f == 0) return;
          const float k = f < 128 ? 0.48f * f / 128.0f : 0.48f + 0.52f * (f - 128) / 127.0f;
          const uint8_t g = static_cast<uint8_t>(255 * k);
          tint = rgba8(g, g, g);
        }
        const float gh = map_.heightAt(lx, ly);
        const Vec2f s = project(lx, ly, gh);
        drawList_.push_back({iso::depthKey(static_cast<int32_t>(lx), static_cast<int32_t>(ly)), order++, frame, s.x, s.y,
                             kWhite, tint, lx, ly, gh});
      };
      for (int y = sp.y - R; y <= sp.y + R; ++y)
        for (int x = sp.x - R; x <= sp.x + R; ++x) {
          if (!onFence(x, y) || !map_.inBounds(x, y) || map_.info(x, y).waterDepth > -8) continue;
          if (sim_->structureAt(x, y).valid()) continue;  // a building stands there
          const int mask = (onFence(x + 1, y) ? 1 : 0) | (onFence(x, y + 1) ? 2 : 0) | (onFence(x - 1, y) ? 4 : 0) | (onFence(x, y - 1) ? 8 : 0);
          put(fence->second[static_cast<size_t>(mask)], x * 256.0f + 128, y * 256.0f + 128);
        }
      // Stores in the corners.
      const auto& crates = art_.props[static_cast<size_t>(PropKind::Crates)];
      if (!crates.empty()) {
        const int corners[4][2] = {{-2, -2}, {2, -2}, {-2, 2}, {2, 2}};
        for (int k = 0; k < 4; ++k) {
          const int x = sp.x + corners[k][0], y = sp.y + corners[k][1];
          if (sim_->structureAt(x, y).valid() || !map_.inBounds(x, y)) continue;
          put(crates[static_cast<size_t>(k) % crates.size()], x * 256.0f + 128 + (k % 2 ? 40 : -40), y * 256.0f + 128);
        }
      }
    }
  }
  for (const BattleFx::Wreck& w : fx_.wrecks()) {
    if (w.bodyFrame < 0) continue;  // a burning ruin: only fire and smoke
    const float wh = map_.heightAt(static_cast<float>(w.lx), static_cast<float>(w.ly));
    const Vec2f s = project(static_cast<float>(w.lx), static_cast<float>(w.ly), wh);
    if (!view.contains(s)) continue;
    float k = 1.0f;
    if (fog) {
      const uint8_t f = terrain_.fogAt(w.lx >> LEPTON_SHIFT, w.ly >> LEPTON_SHIFT);
      if (f == 0) continue;
      k = f < 128 ? 0.48f * f / 128.0f : 0.48f + 0.52f * (f - 128) / 127.0f;
    }
    // Burnt-out hulks: blackened, still faintly showing their markings.
    const uint8_t c = static_cast<uint8_t>(std::clamp(92.0f * k, 0.0f, 255.0f));
    const uint32_t tint = rgba8(c, static_cast<uint8_t>(c * 0.92f), static_cast<uint8_t>(c * 0.85f));
    const int64_t depth = iso::depthKey(w.lx, w.ly);
    // 9.29: in 3D the burnt-out model itself (rust and soot already in it), the turret knocked askew.
    const bool burnt = threeD && w.wreckBody >= 0;
    const uint8_t lc = static_cast<uint8_t>(std::clamp(235.0f * k, 0.0f, 255.0f));
    const uint32_t lit = burnt ? rgba8(lc, lc, lc) : tint;
    drawList_.push_back({depth, order++, burnt ? w.wreckBody : w.bodyFrame, s.x, s.y, w.team, lit, static_cast<float>(w.lx),
                         static_cast<float>(w.ly), wh});
    drawList_.back().blend = 0.07f;  // a wreck settles into the ground
    if (burnt) {
      drawList_.back().yaw = w.yaw;
      drawList_.back().turned = true;
    }
    if (w.turretFrame >= 0) {
      const float tx = w.lx + w.turretShift.x, ty = w.ly + w.turretShift.y;
      const Vec2f t = groundToScreenWorld(tx, ty);
      // The turret sits on the hull: in 3D, at the hull's ground height.
      const bool burntTurret = burnt && w.wreckTurret >= 0;
      drawList_.push_back({depth, order++, burntTurret ? w.wreckTurret : w.turretFrame, t.x, t.y, w.team, lit, tx, ty, wh});
      if (burntTurret) {
        drawList_.back().yaw = w.turretYaw;
        drawList_.back().turned = true;
      }
    }
  }
  drawRuins(view, order);
  drawMapVehicles(view, order);
  auto& units = reg.pool<CUnit>();
  auto& turrets = reg.pool<CTurret>();
  auto& combats = reg.pool<CCombat>();
  updateLorries();
  for (size_t i = 0; i < units.size(); ++i) {
    const uint32_t e = units.entities()[i];
    const CUnit& u = units.data()[i];
    if (reg.pool<CGarrisoned>().has(e) && !sim_->inTrench(reg.handle(e))) continue;  // inside a building (men in trenches show)
    // Men riding (9.26): one in ten is drawn as his unit's lorry, the rest are aboard it.
    const int lorry = lorryOf(e);
    if (lorry == kAboard) continue;
    const CPosition& p = reg.pool<CPosition>().get(e);
    const UnitTypeDef& def = types_.get(u.type);
    uint32_t tint = kWhite;
    if (def.isStructure()) {
      if (u.type < trenchTypes_.size() && trenchTypes_[u.type]) {
        // Drawn on the ground layer; in 3D its parapets stand on the lips too (9.29).
        if (threeD)
          if (auto j = art_.joined.find("trench_parapet"); j != art_.joined.end()) {
            if (fog && !sim_->allied(u.owner, player_) && u.owner < MAX_PLAYERS && !structureKnown(e)) continue;
            const float gh = map_.heightAt(static_cast<float>(p.x), static_cast<float>(p.y));
            const Vec2f s = project(static_cast<float>(p.x), static_cast<float>(p.y), gh);
            if (!view.contains(s)) continue;
            const int mask = sim_->fieldworkMask(reg.handle(e));
            DrawItem it{iso::depthKey(p.x, p.y) - 1, order++, j->second[static_cast<size_t>(mask & 15)], s.x, s.y, kWhite, kWhite,
                        static_cast<float>(p.x), static_cast<float>(p.y), gh};
            it.blend = 0.05f;
            drawList_.push_back(it);
          }
        continue;
      }
      // Enemy structures show once our side has seen them (dimmed while out of sight).
      if (fog && !sim_->allied(u.owner, player_) && u.owner < MAX_PLAYERS) {
        if (!structureKnown(e)) continue;
        if (!sim_->vision().visible(player_, p.x >> LEPTON_SHIFT, p.y >> LEPTON_SHIFT)) tint = rgba8(170, 170, 170);
      }
      // Fade in as it goes up.
      const uint32_t age = sim_->tickCount() - reg.pool<CStructure>().get(e).builtTick;
      if (age < 12) tint = (tint & 0x00FFFFFFu) | (static_cast<uint32_t>(60 + age * 16) << 24);
    } else if (fog && !sim_->allied(u.owner, player_) && !sim_->unitVisibleTo(player_, e)) {
      continue;
    }
    const CPrevPosition& prev = reg.pool<CPrevPosition>().get(e);
    float ulx = prev.x + (p.x - prev.x) * alpha_, uly = prev.y + (p.y - prev.y) * alpha_;
    float uh = surfaceHeight(ulx, uly);  // up on the deck when crossing a bridge
    // An amphibian afloat (9.18): on the water, the hull a little under it.
    if (def.locomotor == Locomotor::Amphibious && map_.waterLevel() > 0) uh = std::max(uh, map_.waterLevel() - 5.0f);
    const bool bridge = u.type < bridgeTypes_.size() && bridgeTypes_[u.type];
    if (bridge) {
      // Laid level across the river, its piers reaching down into the water;
      // drawn behind whatever crosses it.
      const size_t ti = static_cast<size_t>(p.y >> LEPTON_SHIFT) * map_.width() + (p.x >> LEPTON_SHIFT);
      const float level = ti < bridgeLevel_.size() && bridgeLevel_[ti] > 0 ? bridgeLevel_[ti] : static_cast<float>(map_.waterLevel());
      ulx = static_cast<float>(p.x);
      uly = static_cast<float>(p.y);
      uh = level - kBridgePierDepth * kUnitsPerFineVoxel - static_cast<float>(def.bridgeLift);  // (a viaduct's piers are longer)
    } else if (def.isStructure()) {
      uh = map_.heightAt(ulx, uly);
    }
    const Vec2f s = project(ulx, uly, uh);
    if (!view.contains(s)) continue;
    const CFacing& f = reg.pool<CFacing>().get(e);
    const CAnim& a = reg.pool<CAnim>().get(e);
    const UnitArt& art = unitArt_[lorry >= 0 ? static_cast<uint16_t>(lorry) : u.type];
    // Structures sort by their front corner, so units behind them are hidden by them.
    const int64_t depth = bridge              ? iso::depthKey(p.x - 128, p.y - 128) - 1
                          : def.isStructure() ? iso::depthKey(p.x + def.footW * 96, p.y + def.footH * 96) - 1
                                              : iso::depthKey(p.x, p.y);
    const int facing = facingOf(f.angle);
    int anim = a.moving ? a.frame : 0;
    if (art.walkFrames > 0) {
      // Sprite art: time-driven walk cycle, each man out of step with the next.
      const int phase = static_cast<int>((e * 2654435761u) >> 28);
      anim = 0;
      if (a.moving) {
        anim = art.walkFirst + (static_cast<int>(time_ * 1000.0f / art.walkMs) + phase) % art.walkFrames;
      } else if (art.shootFrames > 0 && !def.weapons.empty()) {
        if (const CCombat* cb = combats.tryGet(e); cb && cb->target.valid()) {
          // Aim at the target; play the shot just after the weapon fires.
          const int cooldown = weapons_.get(def.weapons[0]).cooldown;
          const float since = (static_cast<float>(cooldown - cb->cooldown[0]) + alpha_) * (1000.0f / TICKS_PER_SECOND);
          const int step = static_cast<int>(since / art.shootMs);
          anim = art.shootFirst + (step >= 0 && step < art.shootFrames ? step : 0);
        }
      }
    }
    int bodyFrame = art.body.frame(facing, anim);
    if (const CCondition* cond = reg.pool<CCondition>().tryGet(e);
        ((cond && (cond->posture == Posture::Prone || cond->posture == Posture::Pinned)) || sim_->abilityShelterPercent(e) < 100) &&
        u.type < postArt_.size() && (postArt_[u.type] & 1) && !reg.pool<CGarrisoned>().has(e)) {
      // Heads down under fire (9.15): drawn low, as men in a scrape.
      const CCombat* cb = combats.tryGet(e);
      bodyFrame = dugArt_[u.type].body.frame(facing, cb && cb->target.valid() ? 1 : 0);
    }
    // A towed gun set up (9.22): from halfway through setting up until halfway through packing up.
    if (const CDeploy* dp = reg.pool<CDeploy>().tryGet(e); dp && u.type < deployArt_.size() && deployArt_[u.type].body.facings > 0) {
      const bool up = dp->state == CDeploy::kDeployed ||
                      (dp->state == CDeploy::kDeploying && dp->ticks * 2 <= def.deployTicks) ||
                      (dp->state == CDeploy::kPacking && dp->ticks * 2 > def.packTicks);
      if (up) bodyFrame = deployArt_[u.type].body.frame(facing, 0);
    }
    if (const CGarrisoned* gar = reg.pool<CGarrisoned>().tryGet(e); gar && u.type < postArt_.size()) {
      // Manning a trench or a sandbag wall: drawn dug in, up to fire when
      // there is something to shoot at.
      const bool bags = reg.alive(gar->building) && types_.get(reg.get<CUnit>(gar->building).type).targetable;
      if (postArt_[u.type] & (bags ? 2 : 1)) {
        const CCombat* cb = combats.tryGet(e);
        const bool firing = cb && cb->target.valid();
        bodyFrame = (bags ? bagArt_ : dugArt_)[u.type].body.frame(facing, firing ? 1 : 0);
      }
    }
    if (def.isStructure()) {
      // Sandbag walls and wire join up with neighbours of the same kind.
      // Bridge pieces use the set for the way their bridge runs (9.20).
      std::string jkey = def.model;
      if (bridge) {
        const size_t ti = static_cast<size_t>(reg.pool<CStructure>().get(e).ty) * map_.width() + reg.pool<CStructure>().get(e).tx;
        const uint8_t ax = ti < bridgeAxis_.size() ? bridgeAxis_[ti] : 0;
        if (ax) jkey += ax == 1 ? "#x" : "#y";
      }
      if (auto j = art_.joined.find(jkey); j != art_.joined.end()) {
        const CStructure& st = reg.pool<CStructure>().get(e);
        // (Row houses of every style join each other; the rest only their own kind.)
        const bool row = def.model.rfind("rowhouse", 0) == 0;
        auto same = [&](int x, int y) {
          const Entity o = sim_->structureAt(x, y);
          if (!o.valid()) return false;
          const std::string& om = types_.get(reg.get<CUnit>(o).type).model;
          return row ? om.rfind("rowhouse", 0) == 0 : om == def.model;
        };
        const int mask = (same(st.tx + 1, st.ty) ? 1 : 0) | (same(st.tx, st.ty + 1) ? 2 : 0) | (same(st.tx - 1, st.ty) ? 4 : 0) |
                         (same(st.tx, st.ty - 1) ? 8 : 0);
        bodyFrame = j->second[static_cast<size_t>(mask)];
        // 9.29: knocked about, in the 3D view (the classic view darkens the sprite, below).
        if (const int state = sim_->damageState(reg.handle(e)); state > 0 && threeD)
          if (auto js = art_.joinedStates.find(jkey); js != art_.joinedStates.end())
            if (const int f = js->second[static_cast<size_t>(state - 1)][static_cast<size_t>(mask)]; f >= 0) bodyFrame = f;
      } else if (const int state = sim_->damageState(reg.handle(e)); state > 0 && threeD && art.states[static_cast<size_t>(state - 1)] >= 0) {
        bodyFrame = art.states[static_cast<size_t>(state - 1)];  // 9.29: damaged, then badly damaged
      }
      // 9.29: a civilian building's colour wash.
      if (def.faction == "neutral" && !bridge)
        if (const CStructure* cs = reg.pool<CStructure>().tryGet(e)) {
          const uint32_t w = colourWash(cs->colour, cs->tx, cs->ty);
          auto ch = [&](int sh) { return static_cast<uint32_t>(((tint >> sh) & 0xFF) * ((w >> sh) & 0xFF) / 255) << sh; };
          tint = ch(0) | ch(8) | ch(16) | (tint & 0xFF000000u);
        }
      // The classic view has no knocked-about sprites: the building darkens instead.
      if (!threeD)
        if (const int state = sim_->damageState(reg.handle(e)); state > 0) {
          const float k = state == 1 ? 0.84f : 0.66f;
          auto ch = [&](int sh) { return static_cast<uint32_t>(((tint >> sh) & 0xFF) * k) << sh; };
          tint = ch(0) | ch(8) | ch(16) | (tint & 0xFF000000u);
        }
    }
    DrawItem body{depth, order++, bodyFrame, s.x, s.y, teamColor(u.owner), tint, ulx, uly, uh};
    if (def.isStructure() && !bridge) body.blend = def.footW * def.footH >= 2 ? 0.14f : 0.07f;  // set into the ground
    if (threeD && def.isStructure()) {
      // A building turned to its street (9.28) stands at its own angle.
      if (const CStructure* st = reg.pool<CStructure>().tryGet(e); st && st->turned) {
        body.yaw = static_cast<float>(st->yaw) * (6.2831853f / ANGLE_FULL);
        body.turned = true;
      }
    }
    const float hullYaw = static_cast<float>(f.angle) * (6.2831853f / ANGLE_FULL);
    if (threeD && !def.isStructure() && art.body.facings > 1) {
      // Units turn smoothly; vehicles lean with the slope they stand on.
      body.yaw = hullYaw;
      body.turned = true;
      if (!def.infantry() && !reg.pool<CGarrisoned>().has(e)) lean(ulx, uly, hullYaw, std::max(40.0f, def.radius * 0.9f), body.pitch, body.roll);
    }
    // Hidden behind a tree, a roof or a hill, a unit still shows as a solid shape in its side's colour (9.22):
    // the player's own always, enemies only while seen (unseen ones never get this far).
    if (threeD && !def.isStructure() && settings_.silhouettes > 0 && !bareView()) {
      const uint32_t a = static_cast<uint32_t>(std::clamp(settings_.silhouettes, 0, 100) * 255 / 100);
      body.silhouette = (teamColor(u.owner) & 0x00FFFFFFu) | (a << 24);
    }
    drawList_.push_back(body);
    if (art.hasTurret) {
      const CTurret* t = turrets.tryGet(e);
      const int tf = t ? facingOf(t->angle) : facing;
      // The pivot turns with the hull's drawn facing, so it stays on the hull.
      const float ang = threeD && !def.isStructure() ? hullYaw : static_cast<float>(angleOfFacing(facing)) * (6.2831853f / ANGLE_FULL);
      const float lx = ulx + std::cos(ang) * art.turretOffset;
      const float ly = uly + std::sin(ang) * art.turretOffset;
      const Vec2f ts = groundToScreenWorld(lx, ly);
      DrawItem turret{depth, order++, art.turret.frame(tf, 0), std::round(ts.x), std::round(ts.y), teamColor(u.owner), tint,
                      lx, ly, uh};
      if (threeD) {
        turret.yaw = t ? static_cast<float>(t->angle) * (6.2831853f / ANGLE_FULL) : hullYaw;
        turret.turned = true;
        // On a leaning hull the turret rides up or down with the deck.
        turret.pitch = body.pitch;
        turret.roll = body.roll;
        turret.h += std::sin(body.pitch) * art.turretOffset / 256.0f * HEIGHT_UNITS_PER_TILE;
        turret.silhouette = body.silhouette;
      }
      drawList_.push_back(turret);
    }
  }
  // Occupied buildings are fortified: sandbags go up along the front, then a
  // side, then all round, as more men move in.
  for (uint32_t b : reg.pool<CGarrison>().entities()) {
    const Entity bh = reg.handle(b);
    const int level = sim_->garrisonLevel(bh);
    if (level == 0 || !reg.has<CStructure>(bh) || sim_->isTrench(bh)) continue;
    if (reg.get<CStructure>(bh).turned) continue;  // (bags go along grid edges; a turned house has none)
    const CGarrison& g = reg.get<CGarrison>(bh);
    if (g.occupants.empty() || !reg.alive(g.occupants.front())) continue;
    const uint8_t owner = reg.get<CUnit>(g.occupants.front()).owner;
    if (fog && !sim_->allied(owner, player_) && !sim_->vision().visible(player_, reg.get<CStructure>(bh).tx, reg.get<CStructure>(bh).ty)) continue;
    const int bagType = types_.find(players_[owner % MAX_PLAYERS].faction + "_sandbags");
    if (bagType < 0) continue;
    const UnitArt& bag = unitArt_[static_cast<size_t>(bagType)];
    const CStructure& st = reg.get<CStructure>(bh);
    // Bag walls along the sides: rows along X on the front and back, along Y on the sides.
    std::vector<std::pair<Vec2i, int>> spots;
    for (int x = st.tx; x < st.tx + st.w; ++x) spots.push_back({{x, st.ty + st.h}, 5});              // front
    if (level >= 2) for (int y = st.ty; y < st.ty + st.h; ++y) spots.push_back({{st.tx + st.w, y}, 10});  // a side
    if (level >= 3) {
      for (int y = st.ty; y < st.ty + st.h; ++y) spots.push_back({{st.tx - 1, y}, 10});
      for (int x = st.tx; x < st.tx + st.w; ++x) spots.push_back({{x, st.ty - 1}, 5});
    }
    const auto wall = art_.joined.find("sandbags");
    for (const auto& [t, mask] : spots) {
      if (!map_.inBounds(t.x, t.y) || sim_->structureAt(t.x, t.y).valid()) continue;
      const float lx = t.x * 256.0f + 128, ly = t.y * 256.0f + 128;
      const float gh = map_.heightAt(lx, ly);
      const Vec2f s = project(lx, ly, gh);
      if (!view.contains(s)) continue;
      const int frame = wall != art_.joined.end() ? wall->second[static_cast<size_t>(mask)] : bag.body.frame(0, 0);
      drawList_.push_back({iso::depthKey(static_cast<int32_t>(lx), static_cast<int32_t>(ly)), order++, frame, s.x, s.y,
                           teamColor(owner), kWhite, lx, ly, gh});
    }
  }
  queueCallIns(view, order);
  if (threeD) {
    queueItems3D();
    return;
  }
  std::sort(drawList_.begin(), drawList_.end(), [](const DrawItem& a, const DrawItem& b) {
    return a.depth != b.depth ? a.depth < b.depth : a.order < b.order;
  });
  for (const DrawItem& d : drawList_) renderer_.sprite(d.frame, d.x, d.y, d.team, d.tint);
}

void GameScene::drawHealthBar(uint32_t e, bool selected) {
  if (lorryOf(e) == kAboard) return;  // aboard a lorry: its bearer's bar stands for the load (9.26)
  Registry& reg = sim_->registry();
  const CUnit& u = reg.pool<CUnit>().get(e);
  const UnitTypeDef& def = types_.get(u.type);
  const Vec2f s = unitScreenWorld(e);
  const bool big = def.radius > 60;
  float w = big ? 24.0f : 10.0f;
  float y = std::floor(s.y) - (big ? 24.0f : 17.0f);
  if (def.isStructure()) {
    w = std::max(12.0f, (def.footW + def.footH) * 10.0f);
    y = std::floor(s.y) - (def.footW + def.footH) * 8.0f - 22.0f;
  }
  if (cam_.is3D()) {
    // Above the model's top, sized with the distance (within reason).
    const CPosition& p = reg.pool<CPosition>().get(e);
    const float lx = static_cast<float>(p.x), ly = static_cast<float>(p.y);
    const float h = def.isStructure() ? map_.heightAt(lx, ly) : surfaceHeight(lx, ly);
    const float k = std::clamp(cam_.scaleAt(worldPoint(lx, ly, h)), 0.7f, 1.6f);
    float tall = def.isStructure() ? 0.35f + (def.footW + def.footH) * 0.22f : big ? 0.55f : 0.42f;
    if (const int mesh = meshOf(unitArt_[u.type].body.first); mesh >= 0) tall = meshes_.meshHeight(mesh) + 0.08f;
    const Vec2f top = project(lx, ly, h + tall * HEIGHT_UNITS_PER_TILE);
    w = std::floor(w * k);
    y = std::floor(top.y) - 6.0f;
  }
  const float x = std::floor(s.x - w / 2);
  const float frac = std::clamp(static_cast<float>(u.health) / def.maxHealth, 0.0f, 1.0f);
  const uint32_t col = frac > 0.6f ? ui::uiGood() : frac > 0.3f ? ui::uiMiddling() : ui::uiBad();
  renderer_.rect(x - 1, y - 1, w + 2, 4, rgba8(10, 10, 8, selected ? 255 : 200));
  renderer_.rect(x, y, std::max(1.0f, std::floor(w * frac)), 2, col);
  // Under fire (9.15): suppression as an orange strip below (red once pinned), white while it waits in ambush.
  if (const CCondition* c = reg.pool<CCondition>().tryGet(e)) {
    if (c->suppression > 0 && def.infantry()) {
      const float sup = std::min(1.0f, c->suppression / 1000.0f);
      renderer_.rect(x - 1, y + 3, w + 2, 3, rgba8(10, 10, 8, 200));
      renderer_.rect(x, y + 4, std::max(1.0f, std::floor(w * sup)), 1,
                     c->posture == Posture::Pinned ? rgba8(235, 70, 50) : rgba8(240, 150, 50));
    }
    if ((c->flags & CCondition::kAmbush) && u.owner == player_) renderer_.rect(x + w + 2, y - 1, 3, 4, rgba8(240, 240, 230, 230));
    // A white flag over men who gave up (9.24).
    if (c->flags & CCondition::kSurrendered) {
      renderer_.rect(x + w / 2, y - 12, 1, 11, rgba8(60, 50, 40, 255));
      renderer_.rect(x + w / 2 + 1, y - 12, 7, 5, rgba8(245, 245, 240, 255));
    }
  }
  // Rank (9.24, missions with veterancy): gold chevrons left of the bar.
  if (const int r = sim_->rank(e); r > 0)
    for (int k = 0; k < r; ++k) renderer_.rect(x - 6, y - 1 + k * 3 - (r - 1), 4, 2, rgba8(236, 200, 96, 255));
}

void GameScene::updateCursor() {
  if (!cursorCross_) return;
  bool cross = attackMoveMode_ || attackGroundMode_ || abilityMode_ >= 0;
  if (!cross && !selection_.empty() && hovered_.valid() && sim_->registry().alive(hovered_))
    cross = sim_->registry().get<CUnit>(hovered_).owner != player_;
  if (cross != crossShown_) {
    SDL_SetCursor(cross ? cursorCross_ : cursorArrow_);
    crossShown_ = cross;
  }
}

// ---------------------------------------------------------------------------
// Interface (Dear ImGui for now; the pixel-art HUD arrives with Milestone 5)
// ---------------------------------------------------------------------------
void GameScene::onImGui() {
  if (mode_ == Mode::Menu) {
    menus_->draw();
    encyclopedia_->draw();
    rulesEditor_->draw();
    drawDevTools();
    return;
  }
  showCards_ = settings_.showCards;
  showChips_ = settings_.showChips;
  if (photoMode_) {
    // Photo mode (9.15): nothing over the battlefield but a hint that fades.
    drawPhotoHint(ImGui::GetIO().DeltaTime);
    menus_->draw();
    drawDevTools();
    return;
  }
  if (settings_.atmosphere) {
    // A soft dark vignette round the battlefield.
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    const float w = io.DisplaySize.x - (sim_->cinematic(player_) ? 0.0f : sidebarWidth()), h = io.DisplaySize.y, e = std::min(w, h) * 0.22f;
    const ImU32 dark = IM_COL32(8, 7, 4, 120), clear = IM_COL32(8, 7, 4, 0);
    bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(w, e), dark, dark, clear, clear);
    bg->AddRectFilledMultiColor(ImVec2(0, h - e), ImVec2(w, h), clear, clear, dark, dark);
    bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(e, h), dark, clear, clear, dark);
    bg->AddRectFilledMultiColor(ImVec2(w - e, 0), ImVec2(w, h), clear, dark, dark, clear);
  }
  drawWorldOverlays();
  if (!bareView()) drawDebugShapes();
  if (!editor_->makerOpen()) drawHud();  // the Mission Maker has its own bar
  // A tutorial's hint and the interface element it points at.
  ui::setHighlight(mode_ != Mode::Menu ? sim_->highlight(player_) : std::string());
  if (mode_ == Mode::Game && !sim_->cinematic(player_) && !editor_->makerOpen()) {
    pioneer::ui::Unscaled asDesigned;  // the sidebar is laid out in fixed pixels until the interface revamp
    sidebar_->draw();
  }
  if (mode_ == Mode::Game) editor_->imgui();
  if (mode_ == Mode::Game) editor_->drawMakerTestBar();
  if (!editor_->makerOpen()) drawObjectives();
  drawSetPieces();
  drawMission();
  drawScenes();  // over the letterbox: the skip hint sits in its bar
  drawSubtitles();
  if (net_ && mode_ == Mode::Game) net_->drawOverlay();
  drawDebrief();
  drawDeployment();
  drawCoreDemo();
  drawDefeatOptions();
  if (mode_ != Mode::Menu && !sim_->hint(player_).empty()) {
    const ImGuiIO& io = ImGui::GetIO();
    const float w = std::min(520.0f, io.DisplaySize.x - sidebarWidth() - 40);
    ui::hintPanel(sim_->hint(player_), (io.DisplaySize.x - sidebarWidth() - w) * 0.5f, std::max(54.0f, objectivesBottom_), w);
  }
  encyclopedia_->draw();
  rulesEditor_->draw();
  menus_->draw();
  if (bannerTime_ > 0 && !banner_.empty()) {
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float scale = banner_ == "VICTORY" || banner_ == "DEFEAT" ? 3.0f : 1.8f;
    const ImVec2 ts = ImGui::CalcTextSize(banner_.c_str());
    const ImVec2 p((io.DisplaySize.x - sidebarWidth() - ts.x * scale) * 0.5f, io.DisplaySize.y * 0.28f);
    const uint8_t a = static_cast<uint8_t>(std::min(1.0f, bannerTime_) * 255);
    dl->AddRectFilled(ImVec2(p.x - 20, p.y - 10), ImVec2(p.x + ts.x * scale + 20, p.y + ts.y * scale + 10), IM_COL32(0, 0, 0, a / 2));
    dl->AddText(nullptr, ImGui::GetFontSize() * scale, p, IM_COL32(236, 200, 96, a), banner_.c_str());
  }
  if (showHelp_ && !missionInputBlocked()) drawHelp();
  if (showDebug_) drawDebug();
  if (formationPicker_) drawFormationPicker();
  drawUnitBar();
  drawDevTools();
}

// Ctrl+right-click: a small menu at the cursor to move or attack-move there
// in a chosen formation.
void GameScene::drawFormationPicker() {
  const float ps = app_.pixelScale();
  ImGui::SetNextWindowPos(ImVec2(pickerScreen_.x / ps, pickerScreen_.y / ps), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowBgAlpha(0.92f);
  ImGui::Begin("##formations", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  static const char* names[] = {"Box", "Line", "Column", "Wedge", "Loose"};
  int pick = -1;
  bool attack = false;
  ImGui::TextColored(ImVec4(0.92f, 0.78f, 0.36f, 1), "Move");
  ImGui::SameLine(110);
  ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "Attack-move");
  for (int i = 0; i < 5; ++i) {
    ImGui::PushID(i);
    if (ImGui::Button(names[i], ImVec2(100, 0))) pick = i;
    ImGui::SameLine(110);
    if (ImGui::Button((std::string(names[i]) + "##a").c_str(), ImVec2(100, 0))) {
      pick = i;
      attack = true;
    }
    ImGui::PopID();
  }
  if (ImGui::Button("Cancel", ImVec2(210, 0))) formationPicker_ = false;
  const bool clickedAway = (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)) &&
                           !ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
  ImGui::End();
  if (pick >= 0) {
    orderMove(pickerTarget_, attack ? CommandType::AttackMove : CommandType::Move, pick);
    formationPicker_ = false;
  } else if (clickedAway) {
    formationPicker_ = false;
  }
}

// Mission objectives and scenario messages, under the HUD box.
// After a campaign mission: what next.
void GameScene::drawDebrief() {
  if (mode_ != Mode::Game || missionResult_ <= 0 || missionResult_ > 2 || bannerTime_ > 0 || menus_->wantsInput()) return;
  const CampaignInfo* c = currentCampaign();
  if (!c || missionIndex_ < 0) return;
  const bool won = missionResult_ == 1;
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - sidebarWidth()) * 0.5f, io.DisplaySize.y * 0.4f), ImGuiCond_Always,
                          ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(440, 0));
  ImGui::SetNextWindowBgAlpha(0.92f);
  ImGui::Begin("##debrief", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  ImGui::TextColored(won ? ImVec4(0.93f, 0.78f, 0.38f, 1) : ImVec4(1, 0.5f, 0.4f, 1), "%s",
                     won ? "MISSION ACCOMPLISHED" : "MISSION FAILED");
  ImGui::TextUnformatted(c->missions[static_cast<size_t>(missionIndex_)].title.c_str());
  ImGui::Separator();
  // What comes next may depend on what happened (9.21: branches on campaign flags).
  static const std::map<std::string, int32_t> noFlags;
  auto fl = progress_.flags.find(c->id);
  const int next = nextMission(*c, static_cast<size_t>(missionIndex_), fl == progress_.flags.end() ? noFlags : fl->second);
  const bool last = next < 0;
  if (won && last) ImGui::TextWrapped("That was the last mission of %s.", c->title.c_str());
  // What became of the company (9.24).
  if (won && !coreNews_.empty()) {
    ImGui::TextColored(ImVec4(0.93f, 0.78f, 0.38f, 1), "Your company");
    for (size_t i = 0; i < coreNews_.size() && i < 10; ++i) ImGui::BulletText("%s", coreNews_[i].c_str());
    if (coreNews_.size() > 10) ImGui::TextDisabled("... and %zu more", coreNews_.size() - 10);
    ImGui::Separator();
  }
  const std::string id = c->id;
  if (won && !last) {
    if (ImGui::Button(("Next: " + c->missions[static_cast<size_t>(next)].title).c_str(), ImVec2(-1, 30))) {
      toMainMenu();
      menus_->openBriefing(id, next);
    }
  }
  if (!won && !checkpoint_.empty()) {
    const std::string label = "Restart from the checkpoint: phase " + std::to_string(checkpointPhase_ + 1);
    if (ImGui::Button(label.c_str(), ImVec2(-1, 30))) {
      restartFromCheckpoint();
      ImGui::End();
      return;
    }
  }
  if (!won && ImGui::Button("Try again", ImVec2(-1, 30))) {
    restart();
    ImGui::End();
    return;
  }
  if (ImGui::Button(c->tutorial ? "Back to the tutorial" : "Back to the campaign", ImVec2(-1, 26))) {
    toMainMenu();
    menus_->openCampaign(id);
  }
  if (ImGui::Button("Stay on the battlefield", ImVec2(-1, 26))) missionResult_ = 3;
  ImGui::End();
}

// --- Checkpoints (9.21) -----------------------------------------------------------
void GameScene::takeCheckpoint(int phase, const std::string& name) {
  if (online() || !sim_) return;
  SaveFile f;
  f.metaJson = metaJson(map_.name + ", phase " + std::to_string(phase + 1));
  f.mapBytes = encodeMap(map_, {}, playerList(), scenarioJson());
  ByteWriter w;
  sim_->saveState(w);
  f.stateBytes = std::move(w.bytes());
  checkpoint_ = encodeSaveFile(f, false);
  checkpointPhase_ = phase;
  checkpointName_ = name;
  PNR_INFO("Checkpoint at phase %d (%s), %zu bytes", phase + 1, name.c_str(), checkpoint_.size());
}

bool GameScene::restartFromCheckpoint() {
  if (checkpoint_.empty()) return false;
  SaveFile f;
  std::string err;
  if (!decodeSaveFile(checkpoint_, f, false, err)) {
    PNR_WARN("Checkpoint unreadable: %s", err.c_str());
    return false;
  }
  // The campaign mission (or scenario) being played stays the same.
  const std::string campaign = campaignId_, scenario = lastScenarioPath_, path = currentMapPath_;
  const int mission = missionIndex_;
  const std::vector<uint8_t> keep = checkpoint_;
  restoringCheckpoint_ = true;
  const bool ok = loadFromSave(f, false, err);
  restoringCheckpoint_ = false;
  if (!ok) {
    PNR_WARN("Checkpoint failed to load: %s", err.c_str());
    return false;
  }
  checkpoint_ = keep;
  campaignId_ = campaign;
  missionIndex_ = mission;
  lastScenarioPath_ = scenario;
  currentMapPath_ = path;
  missionResult_ = 0;
  lostMission_ = false;
  banner_.clear();
  bannerTime_ = 0;
  paused_ = false;
  showStatus("Back at the checkpoint: phase " + std::to_string(checkpointPhase_ + 1) + ", " + checkpointName_, 4);
  return true;
}

// Beaten: start the phase again, or the whole mission.
void GameScene::drawDefeatOptions() {
  if (mode_ != Mode::Game || !lostMission_ || bannerTime_ > 0 || menus_->wantsInput() || online()) return;
  if (currentCampaign() && missionIndex_ >= 0) return;  // the debriefing offers them
  if (scenario_.empty()) return;                        // a skirmish: nothing to go back to
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - sidebarWidth()) * 0.5f, io.DisplaySize.y * 0.4f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(440, 0));
  ImGui::SetNextWindowBgAlpha(0.92f);
  ImGui::Begin("##defeat", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "MISSION FAILED");
  ImGui::TextUnformatted(map_.name.c_str());
  ImGui::Separator();
  if (!checkpoint_.empty()) {
    const std::string label = "Restart from the checkpoint: phase " + std::to_string(checkpointPhase_ + 1) + ", " + checkpointName_;
    if (ImGui::Button(label.c_str(), ImVec2(-1, 30))) {
      restartFromCheckpoint();
      ImGui::End();
      return;
    }
  }
  if (editor_->makerTesting()) {
    if (ImGui::Button("Back to the Mission Maker", ImVec2(-1, 26))) editor_->endMakerTest();
  } else if (ImGui::Button("Restart the mission", ImVec2(-1, 26))) {
    restart();
    ImGui::End();
    return;
  }
  if (ImGui::Button("Stay on the battlefield", ImVec2(-1, 26))) lostMission_ = false;
  ImGui::End();
}

// Interface iteration 2 (9.22): the open objective and the battle clock in a
// glass banner at the top centre of the battlefield (the whole list when the
// mouse is over it), and mission messages as radio toasts down the left side.
float GameScene::leftInset() const { return editor_ && editor_->active() ? editor_->leftWidth() : 0.0f; }

void GameScene::drawObjectives() {
  objectivesBottom_ = 8;
  if (!sim_ || mode_ != Mode::Game || app_.takingPhoto()) return;
  const ImGuiIO& io = ImGui::GetIO();
  const bool cine = sim_->cinematic(player_);
  const float left = editor_->active() ? editor_->leftWidth() : 0.0f;
  const float viewW = io.DisplaySize.x - (cine ? 0.0f : sidebarWidth());
  std::vector<const Objective*> mine;
  for (const Objective& o : sim_->objectives())
    if ((o.player == ANY_PLAYER || sim_->allied(o.player, player_)) && o.state != 3) mine.push_back(&o);
  // The banner: the first open objective that isn't optional (else the first open one).
  const Objective* lead = nullptr;
  int open = 0;
  for (const Objective* o : mine)
    if (o->state == 0) {
      ++open;
      if (!lead || (lead->optional && !o->optional)) lead = o;
    }
  if (!mine.empty() && !cine) {
    const int secs = static_cast<int>(sim_->tickCount() / TICKS_PER_SECOND);
    char clockText[32];
    std::snprintf(clockText, sizeof clockText, "%d:%02d", secs / 60, secs % 60);
    const std::string head = lead ? (lead->optional ? "OPTIONAL OBJECTIVE" : "OBJECTIVE") : "ALL OBJECTIVES DONE";
    const std::string text = lead ? lead->text : std::string("Hold on until the battle is decided.");
    const std::string more = open > 1 ? "+" + std::to_string(open - 1) + " more" : std::string();
    const float small = ImGui::GetFontSize() * 0.82f, big = ImGui::GetFontSize() * 1.15f;
    ImFont* font = ImGui::GetFont();
    const float tw = font->CalcTextSizeA(big, FLT_MAX, 0, text.c_str()).x;
    const float cw = font->CalcTextSizeA(big, FLT_MAX, 0, clockText).x;
    const float w = std::clamp(tw + cw + 92, 340.0f, std::min(760.0f, viewW - left - 40));
    const float x = left + (viewW - left - w) * 0.5f, y = 8;
    const float h = small + big + 18;
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##objbanner", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                             ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ui::panel(dl, ImVec2(x, y), ImVec2(x + w, y + h), false, 6.0f);
    const ImU32 accent = ui::kBrass;
    ui::pictogram(dl, lead ? ui::Picto::Target : ui::Picto::Hold, ImVec2(x + 24, y + h * 0.5f), 22, accent);
    dl->AddText(font, small, ImVec2(x + 46, y + 6), accent, head.c_str());
    if (!more.empty())
      dl->AddText(font, small, ImVec2(x + 52 + font->CalcTextSizeA(small, FLT_MAX, 0, head.c_str()).x, y + 6), ui::kStencilDim, more.c_str());
    dl->PushClipRect(ImVec2(x + 40, y), ImVec2(x + w - cw - 30, y + h), true);
    dl->AddText(font, big, ImVec2(x + 46, y + 8 + small), ui::kStencil, text.c_str());
    dl->PopClipRect();
    // The battle clock, right, under a stopwatch.
    dl->AddLine(ImVec2(x + w - cw - 24, y + 8), ImVec2(x + w - cw - 24, y + h - 8), IM_COL32(255, 255, 255, 30), 1.0f);
    ui::pictogram(dl, ui::Picto::Clock, ImVec2(x + w - 12 - cw * 0.5f, y + 4 + small * 0.5f), small * 1.1f, ui::kStencilDim);
    dl->AddText(font, big, ImVec2(x + w - 12 - cw, y + 8 + small), ui::kStencil, clockText);
    const bool hovered = ImGui::IsWindowHovered();
    ImGui::End();
    ImGui::PopStyleVar();
    objectivesBottom_ = y + h + 6;
    // Over the banner: every objective, done, failed and open.
    if (hovered) {
      ImGui::SetNextWindowPos(ImVec2(x, y + h + 4));
      ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, 600));
      ImGui::SetNextWindowBgAlpha(0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      ImGui::Begin("##objlist", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs);
      const ImVec2 p0 = ImGui::GetWindowPos(), sz = ImGui::GetWindowSize();
      ui::panel(ImGui::GetWindowDrawList(), p0, ImVec2(p0.x + sz.x, p0.y + sz.y), false, 6.0f);
      for (const Objective* o : mine) {
        const ImVec4 c = o->state == 1 ? ImGui::ColorConvertU32ToFloat4(ui::uiGood())
                       : o->state == 2 ? ImGui::ColorConvertU32ToFloat4(ui::uiBad())
                                       : ImGui::ColorConvertU32ToFloat4(ui::kStencil);
        ImGui::TextColored(c, "%s  %s%s", o->state == 1 ? "Done" : o->state == 2 ? "Failed" : "Open ", o->text.c_str(),
                           o->optional ? "  (optional)" : "");
      }
      ImGui::End();
      ImGui::PopStyleVar(2);
    }
  }
  // Radio toasts: each message a card with a radio set, sliding in and fading out.
  float ty = std::max(hudBottom_, 8.0f);
  const float tx = left + 8;
  ImDrawList* fg = ImGui::GetForegroundDrawList();
  ImFont* font = ImGui::GetFont();
  int shown = 0;
  for (auto it = messages_.rbegin(); it != messages_.rend() && shown < 4; ++it, ++shown) {
    const Message& m = *it;
    const float a = std::clamp(std::min(m.age * 5.0f, 14.0f - m.age), 0.0f, 1.0f);
    const float slide = (1.0f - std::clamp(m.age * 5.0f, 0.0f, 1.0f)) * -40.0f;
    const float wrap = 380.0f;
    const ImVec2 ts = font->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, wrap, m.text.c_str());
    const float w = ts.x + 54, h = std::max(ts.y + 16, 36.0f);
    const ImVec2 a0(tx + slide, ty), a1(tx + slide + w, ty + h);
    const auto alpha = [&](ImU32 c) { return (c & 0x00FFFFFFu) | (static_cast<ImU32>(((c >> 24) & 255) * a) << 24); };
    fg->AddRectFilled(ImVec2(a0.x + 2, a0.y + 3), ImVec2(a1.x + 2, a1.y + 3), alpha(IM_COL32(0, 0, 0, 70)), 6);
    fg->AddRectFilled(a0, a1, alpha(IM_COL32(20, 24, 26, 215)), 6);
    fg->AddRectFilled(a0, ImVec2(a0.x + 3, a1.y), alpha(ui::kBrass), 2);
    fg->AddRect(a0, a1, alpha(IM_COL32(255, 255, 255, 34)), 6);
    ui::pictogram(fg, ui::Picto::Radio, ImVec2(a0.x + 22, a0.y + h * 0.5f), 20, alpha(ui::kBrass));
    fg->AddText(font, ImGui::GetFontSize(), ImVec2(a0.x + 42, a0.y + (h - ts.y) * 0.5f), alpha(ui::kStencil), m.text.c_str(), nullptr, wrap);
    ty += h + 6;
  }
}

void GameScene::drawHud() {
  const bool editing = editor_->active();
  const bool transient = paused_ || speed_ != 1.0f || attackMoveMode_ || attackGroundMode_ || abilityMode_ >= 0 || statusTime_ > 0;
  if (!settings_.showInfoPanel && !transient) {
    hudBottom_ = 8;
    return;
  }
  ImGui::SetNextWindowPos(ImVec2(editing ? editor_->leftWidth() + 8 : 8, 8));
  ImGui::SetNextWindowBgAlpha(0.82f);
  ImGui::Begin("##hud", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
  if (settings_.showInfoPanel) {
    ImGui::TextColored(ImVec4(0.92f, 0.78f, 0.36f, 1), "LEGION CLASSIC");
    ImGui::SameLine();
    ImGui::TextDisabled("Pioneer Engine 2.0  |  build 0.9.0");
    ImGui::Text("Map: %s (%dx%d)", map_.name.c_str(), map_.width(), map_.height());
    ImGui::Text("Commanding:");
    ImGui::SameLine();
    ImGui::TextColored(toImVec(teamColors_[player_]), "%s", players_[player_].name.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("(Tab)");
    ImGui::Text("Selected: %zu   Units: %zu", selection_.size(), sim_->unitCount());
  }
  if (paused_) ImGui::TextColored(ImVec4(1, 0.6f, 0.3f, 1), "PAUSED (Space)");
  else if (speed_ != 1.0f) ImGui::TextColored(ImVec4(1, 0.85f, 0.4f, 1), "Speed x%.2g", speed_);
  if (attackMoveMode_) ImGui::TextColored(ImVec4(1, 0.45f, 0.35f, 1), "ATTACK-MOVE: left-click a destination (Esc cancels)");
  if (attackGroundMode_) ImGui::TextColored(ImVec4(1, 0.45f, 0.35f, 1), "FIRE AT GROUND: left-click a point (Esc cancels)");
  if (abilityMode_ >= 0 && static_cast<size_t>(abilityMode_) < types_.abilities().size())
    ImGui::TextColored(ImVec4(1, 0.75f, 0.35f, 1), "%s: left-click a point, up to %.0f tiles off (Shift: again; Esc cancels)",
                       types_.abilities().get(abilityMode_).name.c_str(), types_.abilities().get(abilityMode_).range / 256.0);
  if (statusTime_ > 0) ImGui::TextColored(ImVec4(0.6f, 0.95f, 0.6f, 1), "%s", status_.c_str());
  if (settings_.showInfoPanel)
    ImGui::TextDisabled(editing ? "F2 close editor   F1 help   I hide" : "F2 editor   F1 help   F3 debug   I hide");
  hudBottom_ = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y + 6;
  ImGui::End();
}

// What the player's men say, written out at the bottom of the battlefield
// (and, for a foreign language, what it means underneath).
void GameScene::drawSubtitles() {
  if (!audio_ || mode_ != Mode::Game || app_.takingPhoto()) return;
  const std::vector<pioneer::audio::Subtitle> subs = audio_->subtitles();
  if (subs.empty()) return;
  const ImGuiIO& io = ImGui::GetIO();
  const bool cine = sim_ && sim_->cinematic(player_);
  const float viewW = io.DisplaySize.x - (cine ? 0.0f : sidebarWidth());
  ImDrawList* fg = ImGui::GetForegroundDrawList();
  const float now = static_cast<float>(ImGui::GetTime());
  (void)now;
  float y = io.DisplaySize.y - (cine ? io.DisplaySize.y * 0.11f + 18 : 150);
  const auto& loc = pioneer::loc::strings();
  for (auto it = subs.rbegin(); it != subs.rend(); ++it) {
    const std::string speaker = loc.resolve(it->speaker) + (it->radio ? " (radio)" : "");
    const std::string& text = loc.resolve(it->text);
    const std::string& meaning = loc.resolve(it->meaning);
    const ImVec2 ss = ImGui::CalcTextSize((speaker + ":  ").c_str());
    const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
    const ImVec2 ms = meaning.empty() ? ImVec2(0, 0) : ImGui::CalcTextSize(meaning.c_str());
    const float w = std::max(ss.x + ts.x, ms.x) + 24, h = ts.y + (meaning.empty() ? 0 : ms.y + 2) + 10;
    const float x = (viewW - w) * 0.5f;
    y -= h;
    fg->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(12, 11, 8, 170), 4);
    fg->AddText(ImVec2(x + 12, y + 5), IM_COL32(236, 200, 110, 255), (speaker + ":").c_str());
    fg->AddText(ImVec2(x + 12 + ss.x, y + 5), IM_COL32(240, 236, 224, 255), text.c_str());
    if (!meaning.empty()) fg->AddText(ImVec2(x + 12 + (w - 24 - ms.x) * 0.5f, y + 7 + ts.y), IM_COL32(170, 166, 150, 255), meaning.c_str());
    y -= 4;
  }
}

void GameScene::drawHelp() {
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - sidebarWidth() - 8, 8), ImGuiCond_Always, ImVec2(1, 0));
  ImGui::SetNextWindowBgAlpha(0.85f);
  ImGui::Begin("Controls (F1)", &showHelp_,
               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
  auto row = [](const char* key, const char* what) {
    ImGui::TextColored(ImVec4(0.92f, 0.78f, 0.36f, 1), "%-16s", key);
    ImGui::SameLine();
    ImGui::TextUnformatted(what);
  };
  if (editor_->active()) {
    row("Left click/drag", "Use the current tool");
    row("Ctrl+Z / Ctrl+Y", "Undo / redo (terrain and units)");
    row("[ / ]", "Brush size");
    row(", / .", "Turn the units being placed / selected");
    row("Delete", "Delete selected units (undoable)");
    row("Ctrl+D", "Duplicate selected units");
    row("Esc", "Placing units: back to Select");
    row("Ctrl+S", "Save scenario");
    row("Right click", "Orders the selection (each side's own units)");
    row("F2", "Close the editor");
    ImGui::Separator();
  }
  row("Left click", "Select a unit (Shift: add/remove)");
  row("Left drag", "Box-select your units");
  row("Double-click", "Select all of that type on screen");
  row("Right click", "Move; on an enemy: attack it");
  row("  engineers", "Right-click a damaged friend: repair it");
  row("Right drag", "Lay out the front: where, how wide, facing which way");
  row("Z", "Next formation (or the buttons under Orders)");
  row("A, then click", "Attack-move (fight on the way)");
  row("Ctrl+right click", "Menu: move or attack-move in a chosen formation");
  row("Ctrl+1..9 / 1..9", "Set / recall control group");
  row("Ctrl+A", "Select all your units");
  row("S", "Stop");
  row("Tab", "Command (and see as) the other side");
  row("Arrows / edges", "Scroll the map");
  if (cam_.is3D()) {
    row("Middle drag", "Turn and tilt the view");
    row("Shift+middle drag", "Pan the map");
    row("Q / R", "Turn the view");
    row("Page Up / Down", "Tilt the view");
    row("Backspace", "Reset the view");
    row("Mouse wheel", "Zoom");
  } else {
    row("Middle drag", "Pan the map");
    row("Mouse wheel", "Zoom 0.5x / 1x / 2x");
  }
  row("Home", "Centre on selection");
  row("Space", "Pause");
  row("+ / -", "Game speed");
  row("Delete", "Remove selected units");
  row("F2", "Map editor");
  row("Esc / F10", "Menu: save, load, replays");
  row("F11 / Alt+Enter", "Fullscreen");
  row("F12", "Screenshot");
  ImGui::End();
}

void GameScene::drawDebug() {
  ImGui::SetNextWindowPos(ImVec2(editor_->active() ? editor_->leftWidth() + 8 : 8, 170), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowBgAlpha(0.88f);
  ImGui::Begin("Debug & spawn tools (F3)", &showDebug_, ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::Text("%.0f fps  (%.2f ms)%s", app_.fps(), app_.frameMs(), app_.simBehind() ? "  SIM SLOWED" : "");
  ImGui::Text("Tick %u   units %zu   sprites %zu   draw calls %zu", sim_->tickCount(), sim_->unitCount(),
              renderer_.spritesThisFrame(), renderer_.drawCallsThisFrame());
  ImGui::Text("Map %dx%d   terrain chunks %zu/%zu   zoom %.1fx", map_.width(), map_.height(),
              terrain_.chunksDrawnLastFrame(), terrain_.chunkCount(), cam_.zoom());
  if (cam_.is3D())
    ImGui::Text("3D: %zu models (%.1f MB)  %zu drawn  %.0fk triangles  turn %.0f  tilt %.0f", meshes_.meshCount(),
                meshes_.vertexBytes() / 1048576.0, meshes_.instancesLastFrame(), meshes_.trianglesLastFrame() / 1000.0,
                cam_.yaw() * 57.2958f, cam_.pitch() * 57.2958f);
  const Vec2i m = mouseWorldLeptons();
  const int tx = m.x / LEPTONS_PER_TILE, ty = m.y / LEPTONS_PER_TILE;
  if (map_.inBounds(tx, ty)) {
    const TileInfo& ti = map_.info(tx, ty);
    ImGui::Text("Mouse tile %d,%d  height %.0f  slope %u  water %d", tx, ty,
                map_.heightAt(static_cast<float>(m.x), static_cast<float>(m.y)), ti.slope,
                std::max<int>(0, ti.waterDepth));
  }
  ImGui::Checkbox("Paused", &paused_);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(120);
  ImGui::SliderFloat("Speed", &speed_, 0.25f, 8.0f, "x%.2f", ImGuiSliderFlags_Logarithmic);
  ImGui::Checkbox("Reveal map", &revealMap_);
  ImGui::SameLine();
  ImGui::Checkbox("All health bars", &allHealthBars_);
  const SimStats& st = sim_->stats();
  ImGui::Text("Sim ms: path %.2f  orders %.2f  move %.2f  hash %.2f  push %.2f", st.msPaths, st.msOrders, st.msMove,
              st.msSpatial, st.msSeparation);
  ImGui::Text("        vision %.2f  target %.2f  fire %.2f  shells %.2f", st.msVision, st.msTargeting, st.msWeapons,
              st.msProjectiles);
  ImGui::Text("Path searches %u (queue %u)   shells in flight %u   effects %zu / %zu", st.pathSearches, st.pathQueue,
              st.projectiles, fx_.particleCount(), fx_.decalCount());
  if (ImGui::Button("State hash")) lastHash_ = sim_->stateHash();
  if (lastHash_) {
    ImGui::SameLine();
    ImGui::Text("%016llx", static_cast<unsigned long long>(lastHash_));
  }

  ImGui::SeparatorText("Spawn at screen centre (preview of the Live Editor)");
  const Vec2f c = groundAt({static_cast<float>(app_.pixelWidth()) / 2, static_cast<float>(app_.pixelHeight()) / 2});
  const Vec2i at{static_cast<int32_t>(c.x), static_cast<int32_t>(c.y)};
  static int typeIndex = 0;
  ImGui::SetNextItemWidth(200);
  if (ImGui::BeginCombo("Unit", types_.get(typeIndex).id.c_str())) {
    for (int i = 0; i < static_cast<int>(types_.size()); ++i)
      if (ImGui::Selectable(types_.get(i).id.c_str(), i == typeIndex)) typeIndex = i;
    ImGui::EndCombo();
  }
  const std::string& id = types_.get(typeIndex).id;
  for (int n : {1, 10, 100, 1000, 10000}) {
    char label[32];
    std::snprintf(label, sizeof label, "+%d", n);
    if (ImGui::Button(label)) spawnAt(id, player_, at, n);
    ImGui::SameLine();
  }
  ImGui::NewLine();
  if (ImGui::Button("Remove all units")) {
    Command cmd;
    cmd.type = CommandType::Remove;
    Registry& reg = sim_->registry();
    for (uint32_t i : reg.pool<CUnit>().entities()) cmd.units.push_back(reg.handle(i));
    sim_->queue(std::move(cmd));
    selection_.clear();
  }
  ImGui::End();
}

// Lorries (9.26): which riding men are drawn as their unit's lorry (one for every ten, counted in each formation or
// group by entity order) and which ride unseen in it. Worked out once a frame, before units are drawn.
void GameScene::updateLorries() {
  lorries_.clear();
  Registry& reg = sim_->registry();
  std::map<uint64_t, std::vector<uint32_t>> bodies;
  for (uint32_t e : reg.pool<CCondition>().entities()) {
    if (!sim_->mounted(e) || !reg.pool<CUnit>().has(e)) continue;
    uint64_t key = (uint64_t{1} << 40) | e;
    if (const CFormationMember* fm = reg.pool<CFormationMember>().tryGet(e); fm && fm->formation.valid()) key = fm->formation.index;
    else if (const CGroupMember* gm = reg.pool<CGroupMember>().tryGet(e); gm && gm->group.valid()) key = (uint64_t{1} << 32) | gm->group.index;
    bodies[key].push_back(e);
  }
  for (auto& [key, men] : bodies) {
    std::sort(men.begin(), men.end());
    for (size_t k = 0; k < men.size(); ++k) {
      const CUnit& u = reg.pool<CUnit>().get(men[k]);
      lorries_[men[k]] = k % 10 == 0 ? lorryType(u.type) : kAboard;
    }
  }
}

int GameScene::lorryOf(uint32_t e) const {
  if (lorries_.empty()) return -1;
  const auto it = lorries_.find(e);
  return it == lorries_.end() ? -1 : it->second;
}

// The lorry an army carries its men in: its supply lorry (Opel Blitz, ZIS-5, Bedford, GMC, Isuzu, Laffly...). The
// men themselves if the army has none.
int GameScene::lorryType(uint16_t manType) {
  if (lorryOfType_.size() != types_.size()) lorryOfType_.assign(types_.size(), -3);
  int& t = lorryOfType_[manType];
  if (t != -3) return t;
  t = manType;
  const std::string& faction = types_.get(manType).faction;
  for (size_t i = 0; i < types_.size(); ++i) {
    const UnitTypeDef& d = types_.get(static_cast<int>(i));
    if (d.faction == faction && !d.isStructure() && d.locomotor == Locomotor::Wheeled && d.capacity > 0 && !d.hidden) {
      t = static_cast<int>(i);
      break;
    }
  }
  return t;
}

}  // namespace legion
