#pragma once
// Legion Classic - the battlefield scene: the running world, the camera, unit
// control, and the editor overlay (F2) that edits the world while it runs.

#include "pioneer/render/post.hpp"
#include "pioneer/render/precipitation.hpp"
#include "pioneer/core/interface_lua.hpp"
#include "pioneer/core/events.hpp"
#include <array>
#include <deque>
#include <memory>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <imgui.h>

#include <functional>

#include "battle_fx.hpp"
#include "campaign.hpp"
#include "settings.hpp"
#include "sidebar.hpp"
#include "pioneer/assets/placeholder_art.hpp"
#include "pioneer/core/assets.hpp"
#include "pioneer/core/content.hpp"
#include "pioneer/core/hot_reload.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/platform/app.hpp"
#include "pioneer/render/camera.hpp"
#include "pioneer/render/mesh_renderer.hpp"
#include "pioneer/render/shadow.hpp"
#include "pioneer/render/sprite_renderer.hpp"
#include "pioneer/render/terrain_renderer.hpp"
#include "pioneer/sim/savefile.hpp"
#include "pioneer/sim/sequence.hpp"
#include "pioneer/sim/simulation.hpp"
#include "pioneer/core/memory.hpp"
#include "pioneer/ui/dev_ui.hpp"
#include "pioneer/ui/tool_windows.hpp"

namespace legion {

class Editor;
class Menus;
class GameAudio;
class NetGame;
class Encyclopedia;
class RulesEditor;

// A skirmish as set up in the menu.
struct SkirmishSetup {
  int mapSize = 256;  // 9.22: was 128 (the command line's --ai-battle keeps 128, for the balance bench)
  uint64_t seed = 1940;
  int biome = 0;
  int layout = -1;      // MapLayout, or -1: the seed picks
  int credits = 5000;
  int startLayout = 0;  // 0 teams on opposite sides (west / east), 1 fixed (W, E, N, S), 2 shuffled
  std::string mapFile;  // a ready-made skirmish map (full path), "" = generate one from size, biome and seed
  // How the battle sees (9.15; the simulation's VisionRules).
  bool lineOfSight = true;   // retired in 9.25: line of sight is always on (kept so old setups read)
  bool weatherSight = true;  // night and bad weather cut how far everyone sees
  struct Side {
    bool open = false;
    std::string faction = "ger";
    bool human = false;
    int difficulty = 1;  // 0 easy, 1 normal, 2 hard
    int team = 0;
    uint32_t color = 0xFF2C3AC4;
    int personality = -1;  // computer (9.20): AiPersonality, -1 = chosen at random for its army
  };
  std::array<Side, 4> sides;
};

enum class Mode { Menu, Game, Replay };

struct SceneOptions {
  int mapSize = 128;
  uint64_t seed = 1940;
  bool demo = false;         // scripted battle, for automated screenshots
  int stressUnits = 0;       // spawn this many extra units at start
  float zoom = 1.0f;
  bool showHelp = true;
  bool showDebug = false;
  bool startInEditor = false;
  std::string loadMap;       // open this .lmap at start
  bool editorDemo = false;   // scripted editor session, for automated screenshots
  bool liveDemo = false;     // scripted Live Scenario Editor session (units, battle tools)
  bool editorSelfTest = false;  // checks unit placement / undo / redo through the real editor
  std::string exportSprites;     // write every sprite as a PNG here, then quit
  bool noArtPack = false;
  int editorTab = -1, editorPage = -1;  // open the editor on this tab / script page at start
  int missionMaker = -1;         // --mission-maker [page]: open the Mission Maker at start (on this page)
  int makerKind = -1;            // --maker-demo <kind>: a mission from that template, made at start (screenshots)
  int makerWizard = -1;          // --maker-wizard <step>: the new-mission wizard open on that step (screenshots)
  int makerTrigger = -1;         // --maker-trigger <n>: that trigger chosen on the Story page (screenshots)
  std::string makerScene;        // --maker-scene <template>[@tenths]: a scene from that template in the demo mission (screenshots)
  int makerSceneAt = 0;
  bool makerSceneTest = false;   // --maker-scene-test: ... played in a test from that moment
  bool coreDemo = false;         // --core-demo: a made-up company on the deployment screen, with the campaign map (screenshots)
  int makerSetPieces = 0;        // --maker-setpieces (1) / --maker-setpieces-test (2): the demo mission with set pieces
  bool makerSelfTest = false;    // --maker-self-test: builds, tests and undoes a mission through the Mission Maker
  int makerTour = -1;            // --maker-tour <step>: the guided tour open on that step (screenshots)
  std::string makerPack;         // --maker-pack <name>: the mission put into a new pack of that name (screenshots)
  std::string encyclopedia;      // open the encyclopedia on this unit id at start (screenshots)        // ignore content/art/blitzkrieg (compare with the built-in art)
  bool gallery = false;
  bool battleDemo = false;       // two forces fighting in the open (screenshots)
  bool baseDemo = false;         // one army's base laid out, men and a lorry for scale (screenshots of the buildings)
  std::string baseStyle;         // --base-style camp|fixed: every army builds so (testing, screenshots); "": by factions.json
  int townDemo = 0;              // 1: every civilian building in rows; 2: the camera on a bridge; 3: on the steepest rock; 4: on a logistics office; 5: on the biggest village
  bool formationDemo = false;    // groups marching in each formation, for screenshots
  bool coverDemo = false;        // units in and behind the thickest wood, for silhouettes and cover (9.22)
  bool sightDemo = false;        // a house hiding a squad, artillery shells in flight, the sight fan (9.25)
  bool worksDemo = false;        // trenches and sandbag walls manned by every kind of infantry, for screenshots
  bool orgDemo = false;          // fireteams, platoons, a garrison and fog chips, for screenshots         // every unit lined up, for screenshots of the art
  bool economyDemo = false;     // scripted base building, for automated screenshots
  bool noBases = false;         // start with armies only, no bases (classic skirmish sandbox)
  bool showMenu = false;        // start at the main menu (normal start-up)
  bool aiBattle = false;        // a skirmish between two computer players
  int side = -1;                // watch from this side (player number) at the start
  float speed = 1.0f;           // starting game speed (testing)
  int layout = -1;              // map layout for generated maps (-1: from the seed)
  int sides = 2;                // --ai-battle: 2 (1v1), 3 (every side for itself) or 4 (2v2)
  bool noSound = false;         // --no-sound
  bool forceSound = false;      // --sound: sound even with --offscreen (testing)
  float uiScale = 0;            // --ui-scale: interface size for this run (0: the setting)
  std::string factions;         // --ai-battle: "ger,gbr,..." per side (default Germany v Russia)
  std::string personalities;    // --ai-battle: "blitz,raider,..." per side (default: random for each army)
  int monkey = 0;
  std::string showcase;         // record a video of an AI battle to this .mp4, camera following the fighting
  int showcaseWarm = 15 * 60 * 5;  // ticks to fast-forward first
  bool cinematic = false;
  std::string showcaseAudio;              // --showcase-audio out.f32: the showcase's sound as raw 48 kHz stereo float
  bool showcaseNoVideo = false;           // --showcase-no-video: the sound alone (the battle plays the same; nothing drawn)                 // --cinematic: the showcase as a film - the battlefield alone, the camera circling
  int showcaseSeconds = 60;               // > 0: random clicks and keys from a human seat (crash hunting)
  bool flowSelfTest = false;    // checks skirmish, save, load and replay through the real game
  int netSelfTest = 0;          // 1: hosts a multiplayer game and plays it with a second player in this process;
                                // 2: both join a dedicated server in this process (the scene leads)
  int hostPort = 0;             // --host [port]: host a multiplayer game at start
  std::string join;             // --join address[:port]: join one at start
  std::string playerName;       // --name: the name others see
  bool modsSelfTest = false;    // checks the rules editor and mods through the real game
  bool toolsSelfTest = false;   // checks the asset browser, model viewer and sound bank editor (part 9)
  std::string tool;             // open a creation tool at start: rules[:id] | sprites[:group] | mods
  std::string campaign;         // --campaign id[:mission]: open a campaign's missions, or a mission's briefing (1-based)
  std::string mission;          // --mission id:N: play mission N (1-based) of a campaign straight away
  int biome = 0;
  bool classic = false;         // --classic: the old 2D sprite view instead of 3D
  bool noShadows = false;       // --no-shadows (testing, comparisons)
  std::string gfx;              // --gfx low|medium|high|ultra: the graphics preset for this run
  bool intel = false;           // --intel: an AI battle seen with the viewing side's intel (no reveal)
  bool ffa = false;             // --ffa: an --ai-battle with every side for itself
  int bench = 0;                // --bench N: play an --ai-battle for N game minutes without drawing, print a report, quit
  float yaw = -1000, pitch = -1000;  // --yaw / --pitch: starting camera angles in degrees (screenshots)
  int threads = 0;              // --threads N: threads for the job system (0 = one per core, 1 = none)
  std::string exec;             // --exec "cmd; cmd": console commands run once the game is up
  bool profile = false;         // --profile: measure from the first frame (and open the profiler)
  std::string trace;            // --trace file.json: capture a Chrome trace (--bench: of the ticks in the middle)
  int traceFrames = 300;        // --trace-frames N: how many frames (or ticks) the trace covers
};

class GameScene final : public pioneer::Scene {
 public:
  // 9.29: a civilian building's colour wash (CStructure::colour): the tint it is drawn with. 0 picks one from its
  // place; 1 as built; 2.. kColourWashes[k - 2] (names in kColourWashNames).
  static constexpr int kColourWashCount = 6;
  static const char* const kColourWashNames[kColourWashCount + 2];
  static uint32_t colourWash(uint8_t colour, int tx, int ty);
  GameScene(pioneer::App& app, SceneOptions opt);
  ~GameScene() override;
  bool init(const std::string& contentDir, std::string& error);

  void onEvent(const SDL_Event& e, bool uiWantsMouse, bool uiWantsKeyboard) override;
  void onTick() override;
  void onUpdate(float dt, float alpha) override;
  void onRender() override;
  void onImGui() override;
  // A multiplayer battle runs at the network's pace: the lockstep pauses it.
  float timeScale() const override { return online() ? 1.0f : paused_ ? 0.0f : speed_; }
  bool wantsQuit() const override { return quit_; }

  // --- Used by the editor -------------------------------------------------
  const pioneer::SpriteCatalog& art() const { return art_; }
  pioneer::Map& map() { return map_; }
  pioneer::TerrainRenderer& terrain() { return terrain_; }
  pioneer::Simulation& sim() { return *sim_; }
  // The battle's event bus: every SimEvent of a tick is published on it after the tick (subscribe<SimEvent>).
  pioneer::EventBus& events() { return bus_; }
  const pioneer::UnitTypeRegistry& types() const { return types_; }
  pioneer::App& app() { return app_; }
  pioneer::Camera& camera() { return cam_; }
  // The Mission Maker's Scenes page: the map shows scene `seq` at `tenths` (camera and screen) as the game will (-1: stop).
  void previewScene(int32_t seq, float tenths);
  // Ground point under a screen pixel, in leptons (follows hills).
  pioneer::Vec2f groundAt(pioneer::Vec2f screenPx) const;
  pioneer::Vec2f mouse() const { return mouse_; }
  // Screen-world position of a ground point (leptons), lifted by its height.
  pioneer::Vec2f groundToScreenWorld(float lx, float ly) const;
  // A point of the world (leptons; height in height units) on the camera's
  // screen-world plane. In 3D that plane is the screen, so this is the pixel.
  pioneer::Vec2f project(float lx, float ly, float h) const;
  // World point (leptons, height units) -> 3D drawing space (tiles).
  static pioneer::Vec3f worldPoint(float lx, float ly, float h) {
    return {lx / 256.0f, ly / 256.0f, h / static_cast<float>(pioneer::HEIGHT_UNITS_PER_TILE)};
  }
  bool is3D() const { return cam_.is3D(); }
  // The ground point the camera looks at (leptons), and moving the camera to look at one.
  pioneer::Vec2f cameraFocus() const;
  void focusCamera(pioneer::Vec2f leptons);
  pioneer::MeshRenderer& meshes() { return meshes_; }
  // The 3D model an atlas frame was baked from (-1: a painted sprite).
  int meshOf(int frame);
  // Turns the 3D view from the keyboard (per frame).
  void cameraKeys(float dt);
  // A see-through model of something about to be placed (3D view), at a
  // ground point; turned as the frame was baked.
  void ghost(int frame, float lx, float ly, uint32_t team, uint32_t tint);
  // Middle mouse dragged: turn and tilt the 3D view (Shift: pan), or pan the classic one.
  void mmbDrag(float dx, float dy);
  std::vector<pioneer::UnitPlacement> exportUnits();
  // New or loaded map. `keepCamera`: stay where we are (snapshot restore).
  void replaceWorld(pioneer::MapFile&& file, bool keepCamera = false);

  // Sides of the scenario.
  std::array<pioneer::PlayerSetup, pioneer::MAX_PLAYERS>& players() { return players_; }
  std::vector<pioneer::PlayerSetup> playerList() const { return {players_.begin(), players_.end()}; }
  void applyPlayers();  // after editing players(): colours, teams
  uint8_t player() const { return player_; }
  void setPlayer(uint8_t p);  // command and watch this side
  // A player's order: into the battle, or in a multiplayer battle through the network.
  void issue(pioneer::Command c);
  // In a multiplayer battle (orders, pause and speed go through the network).
  bool online() const;
  NetGame& net();  // made on first use
  // Civilians (owner >= MAX_PLAYERS) are drawn and listed in grey.
  uint32_t teamColor(int p) const {
    return p >= 0 && p < pioneer::MAX_PLAYERS ? teamColors_[static_cast<size_t>(p)] : pioneer::rgba8(150, 150, 146);
  }
  std::string ownerName(int p) const {
    return p >= 0 && p < pioneer::MAX_PLAYERS ? players_[static_cast<size_t>(p)].name : std::string("Civilians");
  }
  Settings& settings() { return settings_; }
  GameAudio* audio() { return audio_.get(); }
  void applySettings();  // after the settings page changes something
  void saveSettings();
  // Neutral houses on the generator's village and town plots.
  void addTownBuildings(pioneer::MapFile& f) const;

  // Units.
  std::vector<pioneer::Entity>& selection() { return selection_; }
  void pruneSelection();
  // Formations (9.5). The shape the selected units move in (the commonest
  // among them); -1 when nothing that moves is selected.
  int selectionShape();
  // Gives the selection a new shape at once: on the march it re-forms on the
  // way, standing it forms up where it stands, keeping its front.
  void setFormation(pioneer::Formation f);
  pioneer::Entity pickUnit(pioneer::Vec2f screenPx, bool ownOnly) const;
  pioneer::Vec2f unitScreenWorld(uint32_t entityIndex) const;
  // Height the ground or a bridge deck stands at (height units) under (lx, ly).
  float surfaceHeight(float lx, float ly) const;
  const pioneer::UnitArt& unitArt(int type) const { return unitArt_[static_cast<size_t>(type)]; }
  bool artPack() const { return artPack_; }  // the Blitzkrieg art pack is in use
  void openEncyclopedia(int type = -1);
  void evacuateSelection();
  bool selectionCanEvacuate() const;
  // Combat orders (9.15).
  bool selectionCanFire() const;  // something selected that is ours and armed
  void startAttackGround();       // the next left click fires at the ground there
  bool attackGroundMode() const { return attackGroundMode_; }
  void retreatSelection();
  void jumpToAlert();             // the camera to the last place we were attacked
  // Unit abilities (9.15): those the selection has (at most four, in order), using one (a point to pick, or at
  // once), and the one being aimed (-1: none).
  std::vector<int> selectionAbilities() const;
  void useAbility(int ability);
  int aimingAbility() const { return abilityMode_; }
  // Controls (controls.cpp, 9.15).
  std::vector<pioneer::Entity> idleUnits() const;
  void selectIdle(bool all);
  void togglePhotoMode();
  bool photoMode() const { return photoMode_; }
  // The battlefield alone: a photo being taken, or photo mode.
  bool bareView() const { return app_.takingPhoto() || photoMode_; }
  // Replays: ride with a unit, or go where the fighting is.
  void followUnit(pioneer::Entity e) { followUnit_ = e; }
  pioneer::Entity followedUnit() const { return followUnit_; }
  bool& followAction() { return followAction_; }
  // Recent attacks on our side: ground point (leptons) and seconds since (the minimap pings them).
  std::vector<std::pair<pioneer::Vec2f, float>> recentAlerts() const {
    std::vector<std::pair<pioneer::Vec2f, float>> out;
    for (const Alert& a : alerts_) out.push_back({a.at, a.age});
    return out;
  }
  const pioneer::WeaponRegistry& weapons() const { return weapons_; }
  pioneer::SpriteRenderer& renderer() { return renderer_; }
  BattleFx& fx() { return fx_; }

  // Snapshots: the whole battle (terrain, units, sides) kept in memory.
  void takeSnapshot();
  bool hasSnapshot() const { return snapshot_ != nullptr; }
  void restoreSnapshot();

  bool& editorShowsFog() { return editorFog_; }
  void centerOn(pioneer::Vec2i leptons);
  void orderMove(pioneer::Vec2i target, pioneer::CommandType type = pioneer::CommandType::Move, int formation = -1);
  // Intel is on (9.3): the enemy shows only where our side sees it.
  bool fogEnabled() const;
  // An enemy building our side has seen (ours, allies' and villages: always).
  bool structureKnown(uint32_t e) const;
  Sidebar& sidebar() { return *sidebar_; }
  // The game's sidebar on the right, or nothing while the Mission Maker is open (9.21).
  float sidebarWidth() const;
  // Width the editor's left panel takes when it is open (9.22): the selection panel and unit bar move right of it.
  float leftInset() const;
  void setPaused(bool p) { paused_ = p; }
  float speed() const { return speed_; }
  void setSpeed(float s) { speed_ = s; }
  bool paused() const { return paused_; }
  void showStatus(const std::string& text, float seconds = 3.0f);
  const std::string& mapsDir() const { return mapsDir_; }
  const std::string& currentMapPath() const { return currentMapPath_; }
  void setCurrentMapPath(const std::string& p) { currentMapPath_ = p; }

  // --- Content, mods and creation tools (game_content.cpp) ----------------------
  const pioneer::ContentLayers& content() const { return content_; }
  pioneer::assets::Registry& assets() { return assets_; }
  // Where packs are written when no folder is named (pack.build, the Mods page).
  std::string exportsDir() const { return app_.userDir() + "exports/"; }
  // Packs one of the installed mods into exportsDir(). `file` receives the pack's path.
  bool packMod(const std::string& modId, std::string& file, std::string& error);
  const std::vector<pioneer::ModInfo>& installedMods() const { return mods_; }
  void rescanMods();
  std::string userModsDir() const { return app_.userDir() + "mods/"; }
  // Problems found with the enabled mods at the last load (shown in the Mods page).
  const std::string& modWarnings() const { return modWarnings_; }
  // Switches to these mods: reloads rules and art, then back to the main menu.
  bool setMods(const std::vector<std::string>& enabled, std::string& error);
  // The merged rules in effect (pioneer::kRuleFiles order) and their fingerprint.
  const nlohmann::json& rulesDoc(int file) const { return rules_[file]; }
  const std::string& rulesHash() const { return rulesHash_; }
  // Puts new rules into the running battle (rules editor). `notes` lists
  // what could only be kept for the next battle.
  bool applyRules(const nlohmann::json (&docs)[pioneer::kRuleFileCount], std::string& notes, std::string& error);
  // Rebuilds every sprite (after the sprite studio saved overrides).
  bool reloadArt(std::string& error);
  std::vector<std::string> scenarioDirs() const { return content_.all("scenarios/"); }
  // The model art a type would be drawn with (false: no such model).
  bool artFor(const pioneer::UnitTypeDef& t, pioneer::UnitArt& out) const;
  // The army whose look civilians and look-less armies borrow (the first with one).
  std::string firstLookId() const;
  RulesEditor& rulesEditor() { return *rulesEditor_; }
  bool creationToolOpen() const;

  // --- Game flow (frontend.cpp) ------------------------------------------------
  Mode mode() const { return mode_; }
  void startSkirmish(const SkirmishSetup& s);
  bool startScenario(const std::string& path, std::string& error);  // play a .lmap
  // Campaigns and the tutorial (campaign.hpp).
  const std::vector<CampaignInfo>& campaigns() const { return campaigns_; }
  struct SkirmishMapInfo {
    std::string path, name, description, biome;
    int size = 128;
  };
  // The ready-made skirmish maps (content/maps/skirmish/maps.json, then the mods').
  std::vector<SkirmishMapInfo> skirmishMaps() const;
  const CampaignProgress& progress() const { return progress_; }
  void saveProgress() { progress_.save(app_.userDir() + "progress.json"); }
  // The core force and the campaign map (9.24, core_force.cpp): drawn inside the caller's window.
  void drawCompany(const std::string& campaign);
  void drawCampaignMap(const CampaignInfo& c);
  bool deploying() const { return deploying_; }
  bool startMission(const std::string& campaign, int mission, std::string& error);
  const CampaignInfo* currentCampaign() const;
  int currentMission() const { return missionIndex_; }
  void resetProgress(const std::string& campaign);
  bool saveGame(const std::string& path, std::string& error);
  bool loadGame(const std::string& path, std::string& error);
  bool saveReplay(const std::string& path, std::string& error);
  bool playReplay(const std::string& path, std::string& error);
  void toMainMenu();
  void restart();
  bool hasCheckpoint() const { return !checkpoint_.empty(); }
  bool restartFromCheckpoint();  // back to the start of the latest phase
  void quit() { quit_ = true; }
  void editorOpen(bool on);
  // The Mission Maker (9.21): the editor laid out for missions, optionally with its new-mission wizard.
  void missionMakerOpen(bool wizard);
  // The next battle set up begins at this phase of its mission (a Mission Maker test).
  void setNextStartPhase(int p) { nextStartPhase_ = p; }
  // ... and is played at this difficulty (0 easy, 1 normal, 2 hard; -1 none: a skirmish).
  void setNextDifficulty(int d) { nextDifficulty_ = d; }
  void terrainEdited() { replayValid_ = false; }  // the editor changed the ground: replays can't follow
  bool replayValid() const { return replayValid_; }
  const std::string& savesDir() const { return savesDir_; }
  const std::string& replaysDir() const { return replaysDir_; }
  float replayProgress() const;
  uint32_t replayEndTick() const { return replayEnd_; }
  bool& revealMap() { return revealMap_; }
  // The scenario script being edited (the editor's Script tab).
  pioneer::ScenarioScript& scenario() { return scenario_; }
  void scenarioChanged();  // push edits to the running battle
  std::string scenarioJson() const;
  const SkirmishSetup& lastSkirmish() const { return lastSkirmish_; }

 private:
  struct Marker {
    pioneer::Vec2f pos;  // ground point, leptons
    float age = 0;
    uint32_t color = 0;
    bool slot = false;  // a small mark where one unit of a formation will stand
  };
  // A figure that floats up from where a convoy paid in.
  struct Floater {
    pioneer::Vec2f pos;  // ground point, leptons
    float age = 0;
    std::string text;
  };
  std::vector<Floater> floaters_;
  // Call-ins on screen (call_ins.cpp).
  struct Chute {
    pioneer::Vec2f at;  // leptons
    uint32_t start = 0;  // tick the man jumped
    int manFrame = -1;
    uint32_t team = 0;
  };
  std::vector<Chute> chutes_;
  float brokeShownAt_ = -100.0f;  // when "our men are breaking" was last said (9.15)
  std::unordered_set<uint32_t> heardStrikes_, bombsHeard_;
  std::unordered_set<uint64_t> crashed_;
  void queueCallIns(const pioneer::RectF& view, uint32_t& order);
  // 9.29: the ruins of fallen buildings and bridges (ruins_view.cpp).
  void drawRuins(const pioneer::RectF& view, uint32_t& order);
  // 9.29: military vehicles left on the field as scenery (Map::vehicles), abandoned or burnt out.
  void drawMapVehicles(const pioneer::RectF& view, uint32_t& order);
  void updateCallIns();
  void callInEvent(const pioneer::SimEvent& ev);
  // A front being dragged with the right button: where it is, which way it
  // faces and how wide. False while there is nothing to lay out.
  bool draggedFront(pioneer::Vec2f startPx, pioneer::Vec2f endPx, pioneer::Vec2i& mid, pioneer::Angle& facing, int32_t& width);
  void markSlots(const std::vector<pioneer::Vec2i>& slots, uint32_t color);
  struct DrawItem {
    int64_t depth;
    uint32_t order;
    int frame;
    float x, y;
    uint32_t team;
    uint32_t tint;
    // Where it stands in the world (3D view): leptons, height units, and the
    // turn in radians when it is not the frame's own (units turn smoothly).
    float lx = 0, ly = 0, h = 0;
    float yaw = 0;
    bool turned = false;
    float pitch = 0, roll = 0;
    float blend = 0;  // 3D: tiles of ground creeping up its foot
    uint32_t silhouette = 0;  // 3D: RGBA8 shape shown where something hides it (units; 9.22)
    float scale = 1.0f;       // 3D: model size on top of its own (trees a little smaller; 9.22)
    float stretch = 1.0f;     // 3D: along the model's X only (a fence piece fitted to its run; 9.28b)
  };

  pioneer::Vec2i mouseWorldLeptons() const;
  void selectInBox(pioneer::Vec2f a, pioneer::Vec2f b, bool add);
  void selectSameTypeOnScreen(pioneer::Entity like);
  bool selectableOwner(uint8_t owner) const;  // the editor's select tool can pick any side
  void queueOrder(pioneer::Command c);          // splits mixed-owner selections per owner
  void orderAttack(pioneer::Entity target);
  void rightClick(pioneer::Vec2f screenPx, bool dragged, pioneer::Vec2f dragEnd);
  // Can the side we are watching see this tile right now?
  bool watching(int32_t lx, int32_t ly) const;
  void drawGroundLayer(const pioneer::RectF& view);
  void drawStructureEffects(float dt);
  void announce(const pioneer::SimEvent& ev);
  void drawUnits(const pioneer::RectF& view);
  void refreshBridges();  // the level each bridge is laid at, when bridges come or go
  void drawHealthBar(uint32_t entity, bool selected);
  void updateCursor();
  void spawnAt(const std::string& typeId, uint8_t player, pioneer::Vec2i at, int count);
  pioneer::Vec2i findLand(pioneer::Vec2i near) const;
  // 9.28: where a starting base goes near `near`: open, dry ground clear of every road, beside one if it can be.
  pioneer::Vec2i findBaseSite(pioneer::Vec2i near) const;
  // 9.28: bases wear the ground round them as the battle goes on: trampled earth (or snow) round each building,
  // footpaths between them, tyre tracks from the workshops (ground marks, redrawn every few seconds).
  void updateGroundWear();
  struct WearSpot {
    pioneer::Vec2f at;
    float radius = 1, grown = 0;  // tiles; how far worn (0..1)
    uint8_t owner = 0;
    bool wheels = false;           // vehicles come and go: tyre tracks
    bool alive = true;
  };
  std::vector<WearSpot> wear_;
  uint32_t wearTick_ = 0;
  uint64_t wearHash_ = 0;
  void setupStartingArmies();
  void buildBase(uint8_t player, pioneer::Vec2i centre);
  void runEconomyDemo();
  void runGallery();
  void runBattleDemo();
  void runBaseDemo();
  bool campsHere(const std::string& faction) const;  // does this army build a field camp on this map (9.20)
  void runOrgDemo();
  void runWorksDemo();
  void runFormationDemo();
  void runCoverDemo();
  void runSightDemo();
  // Lorries (9.26): riding infantry drawn as their army's lorries, one for every ten men.
  static constexpr int kAboard = -2;
  void updateLorries();
  int selectionLorries() const;  // -1 no infantry of ours selected, 0 some set to walk, 1 riding when it pays
  void toggleLorries();
  int lorryOf(uint32_t e) const;  // the lorry type this man is drawn as, kAboard (not drawn), or -1 (on foot)
  int lorryType(uint16_t manType);
  std::unordered_map<uint32_t, int> lorries_;
  std::vector<int> lorryOfType_;
  void runTownDemo();
  void runBench();
  pioneer::Vec2i galleryAt_{0, 0};
  std::array<std::vector<pioneer::Entity>, 5> demoGroups_;
  pioneer::Vec2i bridgeFrom_{0, 0}, bridgeTo_{0, 0};  // --bridge-demo: the span's ends (tiles)
  void drawFormationPicker();
  bool formationPicker_ = false;
  float hudBottom_ = 8;
  float objectivesBottom_ = 8;  // under the objective banner (9.22): the clocks and hints go below it
  pioneer::Vec2f pickerScreen_;
  pioneer::Vec2i pickerTarget_;
  // Overlays over the battlefield (unit_cards.cpp).
  std::string groupName(const pioneer::CGroup& g) const;
  std::string groupSymbol(const pioneer::CGroup& g) const;
  void drawNatoSymbol(ImDrawList* dl, ImVec2 c, float scale, const std::string& nato, pioneer::Echelon e, uint32_t team,
                      float alpha, bool hostile);
  void drawWorldOverlays();
  void drawChips(ImDrawList* dl, const std::function<ImVec2(pioneer::Vec2f)>& toScreen);
  struct Chip {
    int64_t x = 0, y = 0;
    int count = 0;
    uint8_t owner = 0;
    int32_t bestCost = -1;
    std::string nato;
    bool identified = false;  // within earshot of our side: the kind of force is known
    bool structures = false;  // buildings not yet seen
  };
  // Intel (9.3): the whole map is in view; the enemy shows only where our
  // side sees it, as chips elsewhere. Enemy buildings, once seen, stay on
  // the map (dimmed while out of sight).
  std::unordered_map<uint32_t, uint32_t> spotted_;  // structure entity index -> handle generation
  int64_t lastScoutNote_ = -100000;                 // frame of the last "scout falling back" note
  uint8_t spottedFor_ = 255;                        // the side the memory belongs to
  void updateIntel();
  // 255 where our side sees now, 0 elsewhere (or 255 everywhere with intel off).
  uint8_t intelAt(int tx, int ty) const;
  std::vector<Chip> chips_;
  std::vector<uint8_t> detect_;
  int chipTimer_ = 0;
  bool showCards_ = true, showChips_ = true;
  void bindSelection();
  void expandToGroups();
  pioneer::Entity garrisonUnder(pioneer::Vec2f screenPx) const;
  void unbindSelection();
  void updateCameraBounds();
  void drawHud();
  void drawSubtitles();
  void drawHelp();
  void drawDebug();
  void runEditorDemo();
  void runLiveDemo();
  void runEditorSelfTest();
  void runMakerSelfTest();  // scripted.cpp: the Mission Maker, end to end (--maker-self-test)
  void runFlowSelfTest();
  void runModsSelfTest();
  uint64_t flowHash_ = 0;
  uint32_t flowTick_ = 0;
  void startAttract();
  void beginRecording();
  void autosaveReplay();
  std::string metaJson(const std::string& title) const;
  bool loadFromSave(pioneer::SaveFile& f, bool replay, std::string& error);
  bool rulesMatch(const nlohmann::json& meta, bool replay, std::string& error) const;
  void drawObjectives();
  int nextDifficulty_ = -1;  // the campaign difficulty for the battle about to start (-1: not a mission)
 public:
  // Mission presentation, for the editor's debugger.
  void toggleMissionDebug() { showMissionDebug_ = !showMissionDebug_; }
  bool missionDebugShown() const { return showMissionDebug_; }
 private:
  int selfTestFailures_ = 0;
  std::vector<pioneer::Vec2i> before_;
  pioneer::Vec2i moveDelta_;

  bool loadRules(std::string& error);
  pioneer::ArtOptions artOptions() const;
  pioneer::ContentLayers content_;
  std::vector<pioneer::ModInfo> mods_;
  std::string contentDir_;
  std::string modWarnings_;
  nlohmann::json rules_[pioneer::kRuleFileCount];
  std::string rulesHash_;
  bool rulesEditedLive_ = false;  // the battle runs on rules changed in it (saves note it)
  std::unique_ptr<RulesEditor> rulesEditor_;

  pioneer::App& app_;
  SceneOptions opt_;
  pioneer::Map map_;
  pioneer::UnitTypeRegistry types_;
  pioneer::WeaponRegistry weapons_;
  std::unique_ptr<pioneer::Simulation> sim_;
  pioneer::SpriteCatalog art_;
  pioneer::SpriteRenderer renderer_;
  pioneer::MeshRenderer meshes_;
  pioneer::ShadowMap shadow_;
  // --- Graphics quality (graphics.cpp) ------------------------------------------
  pioneer::PostProcess post_;
  pioneer::Precipitation precip_;   // rain and snow in the 3D view
  pioneer::gfx::Options gfx_;       // what is drawn with now: the settings, cut down to what the card can do
  pioneer::SceneLook look_;         // the light, mist and exposure of this frame
  pioneer::Lighting lighting_;      // the hour and the weather of this frame, as light (render/environment.hpp)
  pioneer::Lighting lightingNow() const;
  // Hands this frame's light to the renderers; `grade`: the biome's colour grade (rgb, saturation).
  void prepareLighting(bool piped, const float grade[4]);
  void drawDebugShapes();  // the debug shapes (core/debug_draw.hpp) over the battlefield
  void updateDebugSun(float dt);
  float debugSun_ = 0.0f;  // seconds left of debug.sun
  float grade_[4] = {1, 1, 1, 1};   // this frame's colour grade before the light: for what keeps its own brightness
  pioneer::gfx::GpuTimer gpuScene_;
  // Choosing a preset for this machine: the scene is timed over some frames at Medium.
  int detectFrames_ = -1;           // -1: not measuring
  double detectMs_ = 0;
  void initGraphics();
  void applyGraphics();             // after the settings changed
  void detectGraphics(bool measure);  // picks a preset for this machine (now by the card's name, then by timing)
  void detectFrame(double sceneMs);
  void registerGraphicsCommands();
  void registerAudioCommands();
  void registerAssetCommands();
  void registerNetCommands();  // net.* (net_game.cpp)
 public:
  void drawGraphicsSettings();      // the Settings page's part
  void setGraphicsPreset(pioneer::gfx::Preset p, bool byGame);
  const pioneer::gfx::Options& graphicsInUse() const { return gfx_; }
 private:
  std::vector<int> frameMesh_;  // atlas frame -> mesh (-2: not looked at yet)
  std::vector<DrawItem> billboards_;  // 3D: things with no model, drawn as sprites facing the camera
  std::vector<int> rockMesh_;            // per terrain chunk: its rock faces (owned mesh, reused)
  std::vector<pioneer::Vec3f> rockOrigin_;
  void updateRockFaces();
  void render3D();
  void drawOverlays(const pioneer::RectF& view, bool markers);
  void drawGround3D();
  void drawSelection3D();
  void queueItems3D();
  pioneer::Vec2f groundAt3D(pioneer::Vec2f screenPx) const;
  void lean(float lx, float ly, float yaw, float reach, float& pitch, float& roll) const;
  pioneer::TerrainRenderer terrain_;
  pioneer::Camera cam_;
  std::unique_ptr<Editor> editor_;
  std::unique_ptr<Sidebar> sidebar_;
  std::unique_ptr<Menus> menus_;
  // --- Developer tools (dev_tools.cpp): the console and the profiler ---------
  void initDevTools();
  void shutdownDevTools();
  bool devToolsEvent(const SDL_Event& e);  // true: the event was for the tools
  void updateDevTools();
  void drawDevTools();
  void registerConsoleCommands();
  void toggleConsole();
  pioneer::ui::ConsoleWindow consoleWin_;
  pioneer::ui::ProfilerWindow profilerWin_;
  bool showConsole_ = false, showProfiler_ = false;
  // The interface kit (ui_kit.cpp): the UI framework shown on the game's data.
  void drawInterfaceKit();
  void registerKitCommands();
  // Interface scripts (ui_scripts.cpp): panels drawn by Lua, from ui/*.lua.
  void initInterfaceScripts();
  void loadInterfaceScripts();
  void saveInterfaceScripts();
  void drawInterfaceScripts();
  void registerInterfaceScriptCommands();
  std::unique_ptr<pioneer::InterfaceLua> uiLua_;
  std::unique_ptr<pioneer::InterfaceWidgets> uiWidgets_;
  pioneer::EventBus::Subscription uiLuaEvents_;
  std::vector<std::string> uiPanelsOpen_;
  const void* uiLuaBattle_ = nullptr;
  bool showKit_ = false;
  int kitTab_ = -1;  // a tab to switch to (-1: leave it)
  // The tool windows (tool_windows.cpp, Pioneer part 9): asset browser (F7),
  // model viewer, sound bank editor.
  void setupToolWindows();
  void refreshToolSources();
  void drawToolWindows();
  void registerToolCommands();
  void runToolsSelfTest();
  pioneer::ui::AssetBrowserWindow assetWin_;
  pioneer::ui::ModelViewerWindow modelWin_;
  pioneer::ui::SoundBankWindow bankWin_;
  pioneer::ui::ToolHooks toolHooks_;
  bool showAssets_ = false, showModels_ = false, showBanks_ = false;
  size_t toolSourcesKey_ = 0;
  bool devToolsReady_ = false;
  std::vector<pioneer::mem::ScopedReporter> memReporters_;
  // --- Data (game_content.cpp): every file the game can read, and what
  // happens when one changes on disk while the game runs.
  pioneer::assets::Registry assets_;
  pioneer::HotReload hotReload_;
  void refreshAssets();        // after the content layers changed
  void watchContent();         // who is told about which files
  void reloadRulesFromDisk();
  void reloadSounds();
  void runDataSelfTest();      // the data half of --mods-selftest
  std::unique_ptr<GameAudio> audio_;
  float audioBedsTimer_ = 0;
  void updateAudio(float dt);
  void orderSound(bool attack);
  std::unique_ptr<Encyclopedia> encyclopedia_;
  friend class Sidebar;
  friend class Menus;
  friend class NetGame;
  std::unique_ptr<NetGame> net_;
  // One tick of the battle and what follows it (events, effects, sounds):
  // onTick's work, run by the lockstep in a multiplayer battle.
  void simTick();
  // Keys that work differently in a multiplayer battle (true: used up).
  bool netKey(const SDL_KeyboardEvent& k);
  // The battle as a save game in memory (multiplayer snapshots), and loading one.
  std::vector<uint8_t> netSnapshot() const;
  bool netRestore(const std::vector<uint8_t>& bytes, std::string& error);
  Mode mode_ = Mode::Game;
  SkirmishSetup lastSkirmish_;
  std::string lastScenarioPath_;
  std::vector<CampaignInfo> campaigns_;
  CampaignProgress progress_;
  std::string campaignId_;          // the campaign mission being played ("" = none)
  int missionIndex_ = -1;
  int missionResult_ = 0;           // 1 won, 2 lost (the debriefing shows once the banner is gone)
  // Checkpoints (9.21): the battle as it stood when the mission's latest phase
  // began, to start again from after a defeat.
  std::vector<uint8_t> checkpoint_;
  int checkpointPhase_ = -1;
  std::string checkpointName_;
  bool lostMission_ = false;        // the player was beaten: offer the checkpoint
  bool restoringCheckpoint_ = false;
  void takeCheckpoint(int phase, const std::string& name);
  void drawDefeatOptions();
  std::map<std::string, int32_t> nextFlags_;  // flags the next battle starts with
  void loadCampaigns();
  void missionOver(bool won);
  void drawDebrief();
  pioneer::SaveFile replayStart_;
  bool replayValid_ = false;
  std::vector<pioneer::Simulation::LoggedCommand> replayLog_;
  size_t replayNext_ = 0;
  std::string layoutPath_;          // where Dear ImGui keeps window positions and docking
  pioneer::EventBus bus_;           // what happens in the battle, for whoever wants to hear (see events())
  pioneer::HashTrace replayTrace_;  // the recorded game's checksums, to check the playback against
  uint32_t replayDrift_ = 0;        // the tick the playback first differed at (0: in step)
  uint32_t replayEnd_ = 0;
  pioneer::ScenarioScript scenario_;
  struct Message {
    std::string text;
    float age = 0;
  };
  std::vector<Message> messages_;
  // Mission presentation (9.9, mission_ui.cpp).
  struct Transmission {
    std::string speaker, text;
    float age = 0, duration = 6;
  };
  std::deque<Transmission> transmissions_;  // radio messages, one on screen at a time
  std::vector<std::pair<std::string, float>> radioLog_;  // the last few, for the log (F4)
  bool showRadioLog_ = false;
  pioneer::Vec2f panFrom_, panTo_;
  float panTime_ = 0, panDuration_ = 0;    // a scripted camera glide (0: none)
  float letterbox_ = 0;                    // 0..1, eased toward the cinematic state
  // Cutscenes (9.23, scene_view.cpp): the scene that has the camera, and the player's view to give back.
  void updateScenes(float dt);
  void drawScenes();
  void drawSceneItems(const std::vector<pioneer::seq::ScreenItem>& items, bool preview);
  void onSceneEvent(const pioneer::SimEvent& ev);
  float sceneTime(const pioneer::SequenceRun& r) const;  // tenths, smooth between ticks
  pioneer::seq::UnitLocator sceneLocator() const;
  void applyScenePose(const pioneer::seq::CameraPose& pose);
  int32_t sceneSeq_ = -1;
  int32_t previewSeq_ = -1;   // the Mission Maker shows this scene at previewTime_ (-1: none)
  float previewTime_ = 0;
  pioneer::Vec2f previewReturn_;  // where the view was before the preview
  pioneer::seq::CameraPose sceneStart_;
  float sceneYaw_ = 0, scenePitch_ = 0.8f, sceneZoom_ = 1;
  float sceneReturn_ = 0;        // > 0: easing back to the player's view after a scene
  bool sceneLetterbox_ = false;  // a scene in the game asked for the bars
  // Set pieces (9.24, set_pieces_view.cpp).
  void barkFor(const pioneer::SimEvent& ev, bool seen);
  void updateSetPieces(float dt);
  void drawSetPieces();
  struct Bark {
    pioneer::Vec2i at;
    std::string text;
    float age = 0;
  };
  std::vector<Bark> barks_;
  float barkGap_ = 0;
  uint32_t barkSeed_ = 0x51ed2701u;
  float warTimer_ = 2.0f, warSmoke_ = 0;
  std::vector<float> emitterTimers_;
  // The core force (9.24, core_force.cpp).
  bool coreMission() const;
  void beginDeployment();
  void finishDeployment();
  void drawDeployment();
  void recordCoreForce();
  bool deploying_ = false;
  bool coreDemo_ = false;
  void drawCoreDemo();
  std::vector<std::string> deployPick_, deployedCore_, coreNews_;
  std::vector<uint8_t> playGrid_;          // the play area as a ground shade (inside lit, outside dim)
  pioneer::TileRect playGridRect_{0, 0, -1, -2};
  uint32_t playGridRevision_ = 1;
  bool showMissionDebug_ = false;
  void onMissionEvent(const pioneer::SimEvent& ev);
  void updateMission(float dt);
  void drawMission();
  void drawMissionMarkers(ImDrawList* dl);
  void drawRangeRings(ImDrawList* dl);
  // With units of ours selected and the mouse on open ground: what they would see from there (9.25).
  void drawSightFan(ImDrawList* dl);
  std::vector<uint8_t> fanSeen_;
  pioneer::Vec2i fanAt_{-1, -1};
  int fanRadius_ = 0;
  uint32_t fanTick_ = 0;
  void drawIce3D();  // river ice on the water (9.11)  // weapon range circles on the ground
  void drawMissionDebug();
  bool missionInputBlocked() const;
  float attractTime_ = 0;
  pioneer::Vec2f attractFocus_{-1, -1};
  std::string savesDir_, replaysDir_;
  bool rmbDown_ = false, rmbDragging_ = false;
  pioneer::Vec2f rmbStart_;
  std::string banner_;
  float bannerTime_ = 0;
  std::array<uint32_t, pioneer::MAX_PLAYERS> teamColors_{};
  Settings settings_;
  std::array<pioneer::PlayerSetup, pioneer::MAX_PLAYERS> players_;
  std::unique_ptr<pioneer::MapFile> snapshot_;
  int nextStartPhase_ = 0;
  bool editorFog_ = false;
  std::vector<pioneer::UnitArt> unitArt_;  // by unit type index
  // Infantry manning field works: in a trench (bit 1, dugArt_) or behind
  // sandbags (bit 2, bagArt_), by unit type index.
  std::vector<uint8_t> postArt_;
  std::vector<pioneer::UnitArt> dugArt_, bagArt_;
  std::vector<pioneer::UnitArt> deployArt_;  // towed guns set up to fire (9.22); empty frames where none
  bool artPack_ = false;
  bool pickUnitArt(std::string& error);
  struct CardHit {
    float x0, y0, x1, y1;
    pioneer::Entity group;
    std::vector<pioneer::Entity> stack;  // a stack card: every group in it (9.3)
    std::vector<pioneer::Entity> loose;  // units in no bound unit that the card stands for (9.27)
  };
  std::vector<pioneer::Entity> cardUnitsAt(pioneer::Vec2f screenPx) const;  // every unit a click on a card selects
  std::vector<CardHit> cardHits_;  // unit cards drawn last frame, for clicks
  pioneer::Entity openStack_;        // the stack card opened by the mouse, and the area it covers open
  float openArea_[4] = {0, 0, 0, 0};
  pioneer::Entity lastCard_;
  pioneer::Entity cardAt(pioneer::Vec2f screenPx) const;
  // The groups behind the card under the mouse (several for a stack card).
  std::vector<pioneer::Entity> cardGroupsAt(pioneer::Vec2f screenPx) const;
  std::vector<bool> bridgeTypes_;         // bridge pieces: drawn at the water line, men cross on the deck
  std::vector<float> bridgeLevel_;        // per tile: the height a bridge there is laid at (0: none)
  std::vector<uint8_t> bridgeAxis_;       // per tile: 1 a bridge running along x, 2 along y (0: none)
  uint64_t bridgeSig_ = ~0ull;
  std::vector<bool> trenchTypes_;         // drawn as ground decals that join up
  BattleFx fx_;

  uint8_t player_ = 0;  // which side the mouse commands
  std::vector<pioneer::Entity> selection_;
  std::array<std::vector<pioneer::Entity>, 10> groups_;
  pioneer::Vec2f mouse_;
  bool lmbDown_ = false, dragging_ = false, mmbDown_ = false;
  pioneer::Vec2f dragStart_;
  uint64_t lastClickMs_ = 0;
  pioneer::Entity lastClicked_;
  std::vector<Marker> markers_;
  std::vector<DrawItem> drawList_;
  float alpha_ = 0;
  float time_ = 0;
  int frame_ = 0;
  bool paused_ = false;
  float speed_ = 1.0f;
  uint32_t monkeyRng_ = 12345;
  // Showcase recording.
  void showcaseStep(float dt);
  struct Hot { pioneer::Vec2i at; float t; };
  std::vector<Hot> hot_;
  float showTime_ = 0, showFocusAt_ = -100;
  int showPhase_ = 0, showFrames_ = 0;
  std::FILE* showAudio_ = nullptr;
  pioneer::Vec2f showFocus_{-1, -1};
  void monkeyStep();
  bool quit_ = false;
  bool showHelp_ = true, showDebug_ = false;
  bool attackMoveMode_ = false;  // "A": next left click attack-moves
  bool attackGroundMode_ = false;  // "V": next left click fires at the ground (9.15)
  int abilityMode_ = -1;           // an ability whose point the next left click picks (9.15)
  // Controls (9.15).
  size_t idleCursor_ = 0;
  bool photoMode_ = false, photoWasPaused_ = false;
  float photoHint_ = 0;
  std::string photoSaved_;
  pioneer::Entity followUnit_;
  bool followAction_ = false;
  pioneer::Vec2f actionAt_;
  float actionHeat_ = 0;
  void drawUnitBar();
  bool photoModeEvent(const SDL_Event& e, bool uiMouse);
  void drawPhotoHint(float dt);
  void updateReplayCamera(float dt);
  void noteAction(const pioneer::SimEvent& ev);
  // Under-attack alerts (9.15): where, and how long ago (seconds), newest last.
  struct Alert {
    pioneer::Vec2f at;
    float age = 0;
  };
  std::vector<Alert> alerts_;
  bool revealMap_ = false;       // debug: no fog of war
  bool allHealthBars_ = false;   // debug: health bars on every damaged unit
  pioneer::Entity hovered_;
  SDL_Cursor* cursorArrow_ = nullptr;
  SDL_Cursor* cursorCross_ = nullptr;
  bool crossShown_ = false;
  uint64_t lastHash_ = 0;
  std::string status_;
  float statusTime_ = 0;
  std::string mapsDir_;
  std::string currentMapPath_;
};

}  // namespace legion
