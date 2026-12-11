#pragma once
// Pioneer Editor - the Mission Maker's state (9.21).
//
// The Mission Maker is the editor laid out for making missions: a top bar
// (file, undo, Simple / Advanced, test, check), a mission panel down the left
// (Mission, Map, Places, Story, Goals, Waves, Campaign), the phase board along
// the bottom and the map in the middle, with no game sidebar. Every script
// edit is an undo step; the mission is saved to an autosave file now and then.

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "editor.hpp"
#include "campaign.hpp"
#include "mission_templates.hpp"
#include "pioneer/map/map_io.hpp"
#include "pioneer/sim/script.hpp"
#include "pioneer/ui/timeline.hpp"

namespace legion {

// A script edit as an undo step (mission_maker.cpp).
struct ScriptStep : History::Action {
  Editor* ed;
  pioneer::ScenarioScript before, after;
  ScriptStep(Editor* e, pioneer::ScenarioScript b, pioneer::ScenarioScript a) : ed(e), before(std::move(b)), after(std::move(a)) {}
  void set(const pioneer::ScenarioScript& s);
  void undo() override { set(before); }
  void redo() override { set(after); }
  bool survivesReload() const override { return true; }
};

enum MakerPage : int { kPageMission = 0, kPageMap, kPagePlaces, kPageStory, kPageGoals, kPageWaves, kPageSetPieces, kPageScenes, kPageCampaign, kPageCount };

// A reactive group's rule being made on the Set pieces page (9.24): it becomes a trigger.
struct GroupRule {
  std::string group;
  int when = 0;      // 0 lost percent, 1 enemy in an area, 2 attacked in an area
  int percent = 50;
  int enemy = 0;     // the enemy side looked for
  int32_t area = -1;
  int then = 0;      // 0 withdraw, 1 surrender, 2 rout, 3 counter-attack, 4 send a wave, 5 blow the bridge
  int32_t to = -1;
  int wave = -1;
};

struct Editor::Maker {
  int page = kPageMission;
  int mapTab = 0;           // Map page: 0 terrain, 1 units, 2 sides (Advanced)
  int placesTab = 0;        // Places page: 0 areas, 1 paths
  bool simple = true;       // Simple shows the everyday lines; Advanced all of them, and Lua
  bool board = true;        // the phase board is open
  float boardHeight = 230;  // at 100% interface size

  // Selection.
  int trigger = -1;     // Story page
  int goal = -1;        // Goals page
  int wave = -1;        // Waves page
  int path = -1;        // Places page
  int phase = -1;       // the phase being edited (popup from the board)
  int storyPhase = -2;  // Story page filter: -2 every phase, -1 "any phase", else that phase
  std::string storySearch;
  bool editPhase = false;

  // Undo of script edits: the script as of the last undo step.
  pioneer::ScenarioScript committed;
  bool dirty = false;

  // Autosave.
  float sinceAutosave = 0;
  uint64_t savedSerial = 0;
  std::string autosavePath;

  // Play-test.
  std::unique_ptr<pioneer::MapFile> returnFile;
  pioneer::Vec2f returnCamera;
  int testPhase = 0;
  int testDifficulty = 1;  // 0 easy, 1 normal, 2 hard

  GroupRule rule;  // the Set pieces page's reactive-group rule (9.24)
  // The Scenes page (9.23).
  int scene = -1;               // the sequence chosen
  int sceneEvent = -1;          // its event chosen on the timeline
  pioneer::ui::TimelineView sceneView;
  bool scenePlay = false;       // the playhead runs
  bool scenePreview = false;    // the map shows the scene at the playhead
  bool scenePreviewing = false; // ... and did last frame
  float scenePlayAt = 0;        // the playhead, in tenths, with fractions
  float sceneBaseZoom = 0, sceneBaseYaw = 0;  // the view when the preview began (for shots)
  std::string tplArea0, tplArea1, tplUnits = "Actors";
  std::vector<std::string> libraryFiles;

  // The checker's findings, refreshed now and then.
  std::vector<pioneer::script::Issue> issues;
  float sinceCheck = 99;
  bool showChecks = false;

  // The campaign editor: the pack being made (a folder in the user's mods).
  std::string packDir;
  std::string packId, packName, packAuthor, packVersion = "1.0", packDescription;
  CampaignInfo camp;
  int campMission = -1;
  std::string briefing;       // the chosen mission's briefing, as edited
  int briefingFor = -1;
  bool briefingDirty = false;
  bool packDirty = false;
  std::vector<std::string> campIssues;
  float sinceCampCheck = 99;
  bool campGraph = false;
  std::string newPackName = "My campaign";
  std::string lastExport, packError;
  std::vector<std::string> packFiles;  // packs to import (exports folder)
  // The guided tour.
  int tour = -1;  // the step, -1: off
  int tourAreas = 0, tourLines = 0, tourCreated = 0;
  int created = 0;  // missions made with the wizard
  uint64_t tourSerial = 0;
  bool tourTested = false;
  std::map<std::string, std::array<float, 4>> marks;  // where widgets were drawn this frame: x0, y0, x1, y1
  // The new-mission wizard.
  bool wizard = false;
  int wizStep = 0;
  int wizKind = static_cast<int>(MissionKind::Attack);
  int wizMapSource = 0;  // 0 generate, 1 a skirmish map, 2 one of your maps
  int wizSize = 2;       // index into the size list (2: standard, 256)
  int wizBiome = 0;
  int wizLayout = -1;
  int wizSeed = 1944;
  bool wizTowns = true;
  int wizMapFile = -1;
  std::vector<std::string> wizMapFiles, wizMapNames;
  int wizPlayer = 0, wizEnemy = 1, wizAlly = -1;  // playable army indices (-1: none)
  int wizDifficulty = 1;
  bool wizEnemyBuilds = false;
  int wizSupplies = 0;
  std::string wizTitle, wizBriefing;
  bool wizTitleEdited = false;
};

}  // namespace legion
