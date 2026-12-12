#pragma once
// Pioneer Editor - the Live Scenario Editor, opened with F2 over the running world.
//
// Everything is edited while the battle runs (pause with Space):
//   Terrain   sculpting, ground painting, water, props
//   Units     place units for any side (single, brush, block), select any
//             unit, move / rotate / convert / heal / delete / duplicate it,
//             and inspect what it is doing
//   Sides     up to 8 players: name, faction, colour, team, start view;
//             take command of any side
//   Battle    scenario info, pause and speed, snapshots, artillery, smite,
//             heal, fog preview
// Terrain and unit edits share one undo history (Ctrl+Z / Ctrl+Y). Unit edits
// go through simulation commands, so they stay deterministic.

#include "pioneer/ui/fonts.hpp"
#include "pioneer/ui/script_fields.hpp"
#include "pioneer/sim/script_registry.hpp"
#include "pioneer/sim/sequence.hpp"
#include "pioneer/map/map_io.hpp"
#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "history.hpp"
#include "pioneer/map/map.hpp"
#include "pioneer/math/vec.hpp"
#include "pioneer/render/sprite_renderer.hpp"
#include "pioneer/sim/simulation.hpp"

namespace legion {

struct GroupRule;  // mission_maker.hpp

class GameScene;

enum class Tool {
  Raise, Lower, Smooth, Flatten, Roughen, Paint, Props, Erase, Oil,  // terrain
  PlaceUnits, SelectUnits,                                     // units
  Artillery, Smite, Heal,                                      // battle ("god") tools
  Area,                                                        // scenario areas (Script tab)
  Path,                                                        // mission paths, point by point (Mission Maker)
  Count
};

enum class PlaceMode { Single, Brush, Block };

class Editor {
 public:
  // The editor panel's width: it grows with the interface size.
  static float panelWidth() { return 310.0f * pioneer::ui::scale(); }
  // What the editor covers on the left of the screen now (the battle's own
  // panels go to the right of it).
  float leftWidth() const;

  // --- The Mission Maker (9.21, mission_maker.cpp) -----------------------------
  // The editor laid out for making missions: a top bar, a full-height mission
  // panel on the left, the phase board along the bottom, and no game sidebar.
  void openMissionMaker(bool wizard);
  bool missionMaker() const { return maker_; }        // the editor is in its Mission Maker layout
  bool makerOpen() const { return active_ && maker_; }
  bool makerTesting() const { return makerTesting_; }  // playing the mission from the Mission Maker
  void startMakerTest(int fromPhase);
  void endMakerTest();       // back to the Mission Maker exactly as it was
  void drawMakerTestBar();   // the bar shown while a test runs (the scene draws it with the editor closed)
  void setMakerPage(int page);
  void startMakerTour(int step = 0);  // the guided tour of the Mission Maker
  // A scene from a template in the open mission, on the Scenes page at `tenths` (or tested from there) - screenshots, self-test.
  void makerSceneDemo(const std::string& tpl, int tenths, bool test);
  // The demo mission with civilians, a reinforcement call-in, the war beyond the map and veterancy (9.24).
  void makerSetPiecesDemo(bool test);
  void showMakerWizard(int step = 0);
  void makerDemo(int kind, int trigger);  // a mission from a template at once, that trigger chosen (screenshots)
  void makerEdited();        // the script was changed from code: an undo step as the panels make one
  // The campaign editor from code (self-test): make a pack, put the open mission in it, export it.
  bool makerPackTest(const std::string& name, std::string& exported, std::string& error);

  explicit Editor(GameScene& scene);
  ~Editor();

  bool active() const { return active_; }
  void setActive(bool on);
  // Opens a tab (0 terrain .. 4 script); for the script tab, `page` picks its page (screenshots).
  void showTab(int tab, int page = -1) {
    tab_ = tabRequest_ = tab;
    if (page >= 0) scriptPage_ = page;
    if (page == 2) selectedTrigger_ = 0;
  }

  // Returns true when the editor used the event (so the game ignores it).
  bool onEvent(const SDL_Event& e, bool uiWantsMouse, bool uiWantsKeyboard);
  void update(float dt);
  void renderWorld(pioneer::SpriteRenderer& r);  // brush outline, ghosts, in the world pass
  void imgui();
  void onWorldReplaced();  // new or loaded map: clear history (a play-test's return keeps terrain and script steps)
  void onSimTick(const std::vector<pioneer::SpawnRecord>& spawned);
  // While the select tool is out, box and click selection pick any side's units.
  bool selectsAnyOwner() const { return active_ && tool_ == Tool::SelectUnits; }

  // Tools, exposed for automated tests and scripted screenshots.
  void setTool(Tool t);
  Tool tool() const { return tool_; }
  void setBrush(float radiusTiles, float strength) { radius_ = radiusTiles; strength_ = strength; }
  void setPaintLayer(pioneer::Layer l) { paintLayer_ = l; }
  void setPlaceUnit(const std::string& typeId, uint8_t owner, PlaceMode mode, int blockCount = 25);
  void setPlaceFacing(int facing) { placeFacing_ = facing & 15; }
  void strokeAt(pioneer::Vec2f groundLeptons, float dt);  // one brush application
  void beginStroke();
  void endStroke();
  bool save(const std::string& path);
  bool load(const std::string& path);
  void undo();
  void redo();
  bool canUndo() const { return history_.canUndo(); }
  bool canRedo() const { return history_.canRedo(); }
  // Unit operations on the scene's selection (all undoable).
  void deleteSelection();
  void duplicateSelection();
  void rotateSelection(int steps);
  void setSelectionOwner(uint8_t owner);
  void setSelectionHealth(float fraction);
  void moveSelection(pioneer::Vec2i delta);
  void artilleryAt(pioneer::Vec2i at);

 private:
  struct PresenceAction;
  struct EditAction;
  friend struct PresenceAction;
  friend struct EditAction;

  // terrain (editor.cpp)
  void applyHeightTool(pioneer::Vec2f c, float dt);
  void applyPaint(pioneer::Vec2f c, float dt);
  void applyProps(pioneer::Vec2f c, float dt);
  void applyErase(pioneer::Vec2f c);
  void applyOil(pioneer::Vec2f c, float dt);
  void afterTerrainEdit(int tx0, int ty0, int tx1, int ty1, bool heights, bool splat);
  void applyRegion(const History::Region& r);
  void drawToolPanel();
  void drawTerrainTab();
  void drawNewMapDialog();
  void drawOpenDialog();
  void drawSaveAsDialog();
  std::string sanitize(const std::string& name) const;
  bool isTerrainTool() const { return tool_ <= Tool::Oil; }

  // units (unit_tools.cpp)
  void drawUnitsTab();
  void drawSidesTab();
  void drawBattleTab();
  void drawScriptTab();
  bool drawSkySettings(pioneer::ScenarioScript& s);  // script_tab.cpp
  // script_help.cpp: help from the script registry.
  bool helpSelectable(const pioneer::script::Entry& e);  // a menu line with the entry's help on hover
  void drawScriptReference();
  void drawScriptCheck();
  void runScriptCheck();
  bool showScriptRef_ = false, showScriptCheck_ = false;
  std::string scriptRefFilter_;
  std::vector<pioneer::script::Issue> scriptIssues_;
  void renderAreas(pioneer::SpriteRenderer& r);
  void drawAreaLabels();
  bool editCondition(pioneer::Condition& c);
  void drawMissionProperties();
  bool pickByName_ = false;  // Script tab: the action being edited picks its units by name
  static const char* condGroup(int g);
  static const char* actionGroup(int g);
  static std::vector<int> condOrder();    // condition types in menu order; -n-1 = heading n
  static std::vector<int> actionOrder();
  pioneer::Entity unitNameFor_;
  std::string unitNameEdit_;
  bool editAction(pioneer::Action& a);
  bool playerCombo(const char* label, uint8_t& p, bool allowAny);
  bool areaCombo(const char* label, int32_t& area);
  bool unitCombo(const char* label, int32_t& type, bool allowAny);
  bool triggerCombo(const char* label, int32_t& trigger);
  void drawInspector();
  void drawUnitPalette();
  void applyUnitBrush(pioneer::Vec2f c, float dt);
  void applyGodTool(pioneer::Vec2f c, float dt);
  void renderUnitGhosts(pioneer::SpriteRenderer& r, pioneer::Vec2f mouseGround);
  void beginUnitStroke();
  void endUnitStroke();
  bool placeable(int type, pioneer::Vec2i at) const;
  // Queues a SpawnList for `action` entries [first, end) and remembers the tag.
  void spawnFor(const std::shared_ptr<PresenceAction>& action, size_t first);
  void removeEntities(const std::vector<pioneer::Entity>& units);
  void queueEdits(std::vector<pioneer::UnitEdit> edits);
  pioneer::Entity resolve(pioneer::Entity e) const;  // follows respawns made by undo/redo
  std::vector<pioneer::SpawnSpec> specsOf(const std::vector<pioneer::Entity>& units) const;
  void pushEdit(const std::string& label, std::vector<pioneer::UnitEdit> before, std::vector<pioneer::UnitEdit> after);
  bool facingPicker(const char* id, int& facing);
  void unitIcon(int type, uint8_t owner, float size);

  // The Mission Maker (mission_maker.cpp, mission_story.cpp, mission_wizard.cpp).
  struct Maker;
  friend struct ScriptStep;
  std::unique_ptr<Maker> mk_;
  bool maker_ = false;
  bool makerTesting_ = false;
  bool keepHistory_ = false;  // the next world replacement keeps terrain and script undo
  void drawMissionMaker();
  void drawMakerTopBar();
  void drawMakerPanel();
  void drawMakerMissionPage(bool& changed);
  void drawMakerMapPage();
  void drawMakerPlacesPage(bool& changed);
  void drawMakerStoryPage(bool& changed);
  void drawMakerGoalsPage(bool& changed);
  void drawMakerWavesPage(bool& changed);
  void drawMakerSetPiecesPage(bool& changed);  // 9.24, mission_setpieces.cpp
  pioneer::Trigger groupRuleTrigger(const GroupRule& r) const;
  void drawMakerScenesPage(bool& changed);  // 9.23, mission_scenes.cpp
  void drawSceneTimeline(bool& changed);
  bool sceneField(const pioneer::seq::Param& p, pioneer::MissionSequence::Event& e);
  std::vector<std::string> knownUnitNames() const;
  std::string sceneLibraryDir() const;
  void stopScenePreview();
  void drawMakerCampaignPage();
  // The campaign editor (mission_campaign.cpp): a pack being made is a mod
  // folder in the user's mods, holding one campaign.
  bool openPack(const std::string& dir);
  bool createPack(const std::string& name);
  void savePack();
  bool addMissionToCampaign();  // the mission open in the Mission Maker joins the campaign
  void drawCampaignGraph();
  void drawBriefingPreview(const std::string& markdown);
  void drawPhaseBoard(bool& changed);
  void drawPhaseEditor(bool& changed);
  void drawMakerWizard();
  void drawMakerChecks();
  // The guided tour of the Mission Maker (mission_tour.cpp): steps that wait for you to do each thing.
  void drawMakerTour();
  void tourMark(const char* id);  // remembers where the last item was drawn, for the tour to point at
  // The checker's findings about one trigger, phase, wave, goal, path or area, where it is edited, with fix buttons.
  bool drawIssuesHere(int where, int index);
  int issueCount(int where, int index) const;
  bool drawTriggerSentences(pioneer::Trigger& t, bool& changed);
  bool lineMenu(bool action, int& pickedType);  // the "+ when..." / "+ then..." menus
  void makerCommit();        // end of frame: a finished script edit becomes an undo step
  void makerAutosave(float dt);
  void createFromWizard();
  void remapPhases(const std::vector<int>& oldToNew);
  pioneer::MapFile currentFile();
  pioneer::ui::ScriptFieldContext fieldContext() const;
  pioneer::script::SentenceContext sentenceContext() const;

  GameScene& scene_;
  History history_;
  bool active_ = false;
  Tool tool_ = Tool::Raise;
  int tab_ = 0;
  int tabRequest_ = -1;  // select this tab next frame (setTool from code)
  float radius_ = 4.0f;     // tiles
  float strength_ = 40.0f;  // 1..100
  bool softEdge_ = true;
  bool gridPaint_ = false;  // paint whole tiles in a square, snapped to the grid
  pioneer::Layer paintLayer_ = pioneer::Layer::Dirt;
  pioneer::PropKind propKind_ = pioneer::PropKind::Tree;
  float propDensity_ = 20.0f;  // props per second while dragging
  // 9.29: a military vehicle laid as scenery with the Props tool (-1: props), abandoned (0) or burnt out (1).
  int sceneryType_ = -1;
  bool railMode_ = false;                       // 9.29: the Props tool lays a railway (drag from point to point)
  std::vector<pioneer::Railway> railwaysBefore_;
  int sceneryLook_ = 0;
  // The inspector's setting for selected vehicles: owned by their side, capturable, or scenery.
  void drawVehicleSetting(const std::vector<pioneer::Entity>& units);
  float propAccum_ = 0;
  // 9.28b: a fence, wall or hedge drawn by dragging: where the drag began, and the barriers as they were then
  // (the line is laid again over them as the mouse moves, so it shows linked as it will be).
  bool barrierDrag_ = false;
  pioneer::Vec2f barrierFrom_;
  std::vector<pioneer::Barrier> barriersBefore_;
  bool stroking_ = false;
  float flattenTarget_ = 0;
  std::vector<float> fineHeights_;  // float copy during a stroke, so small changes add up
  uint32_t strokeCounter_ = 0;

  // Unit placement.
  int placeType_ = 0;
  uint8_t placeOwner_ = 0;
  PlaceMode placeMode_ = PlaceMode::Single;
  int placeFacing_ = 2;     // 0..15
  int blockCount_ = 25;
  float unitDensity_ = 12;  // units per second while brushing
  float unitAccum_ = 0;
  bool paletteAllFactions_ = false;
  int paletteCategory_ = 0;  // 0 = everything, else 1 + UnitCategory
  std::shared_ptr<PresenceAction> placing_;  // the brush stroke in progress

  // Select-tool dragging.
  bool movePending_ = false, moving_ = false;
  pioneer::Vec2f moveStartMouse_;
  pioneer::Vec2f moveStartGround_;
  pioneer::Entity moveClicked_;

  // Battle tools.
  int strikeRounds_ = 12;
  // Script tab.
  int selectedTrigger_ = -1;
  int editingCond_ = -1, editingAction_ = -1;  // Script tab: the line opened for editing
  int scriptPage_ = 0;                          // Script tab: 0 quick start, 1 areas, 2 triggers, 3 objectives
  std::string describeCondition(const pioneer::Condition& c) const;
  std::string describeAction(const pioneer::Action& a) const;
  void addTemplate(int which);
  void drawTriggerPage(bool& changed);
  void drawAreaPage(bool& changed);
  int selectedArea_ = -1;
  bool drawingArea_ = false;
  pioneer::Vec2i areaStart_, areaEnd_;
  // Dragging the selected area (Mission Maker): 1 moves it, 2..5 pull a corner.
  int areaDrag_ = 0;
  pioneer::ScriptArea areaDragFrom_;
  int selectedPath_ = -1, pathPoint_ = -1;  // the path being drawn and the point being dragged
  void removePathPoint();
  float godAccum_ = 0;
  uint32_t nextTag_ = 1;
  std::unordered_map<uint32_t, std::weak_ptr<PresenceAction>> pendingTags_;
  std::unordered_map<uint64_t, pioneer::Entity> remap_;  // old entity -> respawned entity
  uint32_t selectTag_ = 0;  // units spawned under this tag get selected (duplicate)
  struct HealStroke {
    std::vector<pioneer::UnitEdit> before, after;
    std::vector<uint64_t> seen;
  } heal_;

  bool showNew_ = false, showOpen_ = false, showSaveAs_ = false;
  int newSizeIndex_ = 2;  // 256 x 256 (9.22)
  bool newCustom_ = false;   // width and height of your own (long maps for missions)
  int newW_ = 128, newH_ = 320;
  int newTerrain_ = 1;
  // Civilian buildings always belong to nobody, whichever side is chosen.
  uint8_t placingOwner() const;
 public:
  bool placingStructure() const;  // the placement grid is shown
 private:
  bool oilClickDone_ = false;  // supply point tool: one change per click
  int newSeed_ = 1940;
  int newBiome_ = 0;
  int newLayout_ = -1;
  bool newTowns_ = true;
  char nameBuf_[96] = "";
  std::vector<std::string> mapFiles_;
  std::string lastError_;
};

}  // namespace legion
