// Legion Classic - entry point.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "pioneer/platform/crash.hpp"
#include <cstring>
#include <string>

#include "game_scene.hpp"
#include "pioneer/assets/art_pack.hpp"
#include "pioneer/core/assert.hpp"
#include "pioneer/core/jobs.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/core/version.hpp"
#include "pioneer/platform/app.hpp"
#include "pioneer/sim/unit_types.hpp"

namespace {
void usage() {
  PNR_INFO("Options: --windowed WxH | --fullscreen | --map N | --seed N | --zoom 0.5|1|2 | --spawn N\n"
           "         --offscreen --frames N --screenshot out.png --demo --fixed-dt --no-help --debug\n"
           "         --dump-atlas atlas.png --editor --open map.lmap --editor-demo --live-demo\n"
           "         --tool rules[:unit_id]|mods --mods-selftest --tools-selftest\n"
           "         --menu --ai-battle --side N --biome temperate|winter|desert|tropical|urban --gallery --base-demo [--base-style camp|fixed] --works-demo --formation-demo --cover-demo --sight-demo --town-demo --village-demo --damage-demo --rail-demo --bridge-demo --logistics-demo\n"
           "         --showcase out.mp4 [--showcase-warm SECONDS --showcase-seconds N --cinematic --fps 30]\n"
           "         --maker-scene TEMPLATE[@TENTHS] | --maker-scene-test TEMPLATE[@TENTHS] (a scene in the Mission Maker demo: shown, or tested)\n"
           "         --maker-setpieces | --maker-setpieces-test (the demo mission with set pieces) --core-demo (deployment, company, campaign map)\n"
           "         --factions ger,rus[,..] --personalities blitz,raider[,..] (who plays each side of an --ai-battle, and how)\n"
           "         --ffa (every side for itself) --bench MINUTES (an --ai-battle played without drawing; prints what each side did)\n"
           "         --threads N (job system: 0 = one per core, 1 = no extra threads) --exec \"console commands\"\n"
           "         --profile (measure from the start) --trace out.json [--trace-frames N] (Chrome trace of the first frames, or of a --bench)\n"
           "         --export-sprites DIR (write every sprite as PNG for repainting; see docs/ART_PIPELINE.md)\n"
           "         --import-blitzkrieg DATA (make the Blitzkrieg art pack from the game's Data folder)");
}

// Renders the Blitzkrieg art pack into content/art/blitzkrieg (no window needed).
int importBlitzkrieg(const std::string& dataDir, const std::string& contentDir) {
  pioneer::BlitzkriegImport job;
  job.dataDir = dataDir;
  job.mappingFile = contentDir + "art/blitzkrieg.json";
  job.outDir = contentDir + "art/blitzkrieg";
  pioneer::UnitTypeRegistry types;
  std::string error;
  if (!types.loadFile(contentDir + "rules/buildings.json", error)) {
    std::fprintf(stderr, "Can't read the building rules: %s\n", error.c_str());
    return 1;
  }
  for (const pioneer::UnitTypeDef& t : types.all())
    if (t.isStructure()) job.footprints[t.model] = {t.footW, t.footH};
  std::string report;
  std::printf("Importing Blitzkrieg art from %s ...\n", dataDir.c_str());
  if (!pioneer::importBlitzkrieg(job, error, report)) {
    std::fprintf(stderr, "Import failed: %s\n", error.c_str());
    return 1;
  }
  std::printf("%s", report.c_str());
  std::printf("Blitzkrieg is (c) Nival and licensed for non-commercial use only: keep this pack to yourself.\n");
  return 0;
}
}  // namespace

int main(int argc, char** argv) {
  pioneer::AppConfig cfg;
  cfg.title = "Legion Classic";
  legion::SceneOptions opt;
  std::string dumpAtlas, importDir;
  // Started with no options (double-click): the main menu.
  opt.showMenu = argc <= 1;

  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--offscreen") cfg.offscreen = true;
    else if (a == "--frames") cfg.maxFrames = std::atoi(next());
    else if (a == "--screenshot") cfg.screenshotOnExit = next();
    else if (a == "--photo") {  // as --screenshot, of the battlefield alone (no interface, no markers over units)
      cfg.screenshotOnExit = next();
      cfg.screenshotWithoutInterface = true;
    }
    else if (a == "--fixed-dt") cfg.fixedFrameTime = true;
    else if (a == "--fps") {  // as --fixed-dt, at this many frames a second (30: a showcase records every frame)
      cfg.fixedFrameTime = true;
      cfg.fixedFps = std::clamp(std::atoi(next()), 10, 240);
    }
    else if (a == "--fullscreen") cfg.fullscreen = true;
    else if (a == "--windowed") std::sscanf(next(), "%dx%d", &cfg.width, &cfg.height);
    else if (a == "--map") opt.mapSize = std::max(16, std::min(1024, std::atoi(next())));
    else if (a == "--seed") opt.seed = std::strtoull(next(), nullptr, 10);
    else if (a == "--zoom") opt.zoom = static_cast<float>(std::atof(next()));
    else if (a == "--classic") opt.classic = true;
    else if (a == "--no-shadows") opt.noShadows = true;
    else if (a == "--gfx") opt.gfx = next();
    else if (a == "--ui-scale") opt.uiScale = static_cast<float>(std::atof(next()));
    else if (a == "--intel") opt.intel = true;
    else if (a == "--ffa") opt.ffa = true;
    else if (a == "--bench") {
      opt.bench = std::max(1, std::atoi(next()));
      opt.aiBattle = true;
    }
    else if (a == "--yaw") opt.yaw = static_cast<float>(std::atof(next()));
    else if (a == "--pitch") opt.pitch = static_cast<float>(std::atof(next()));
    else if (a == "--spawn") opt.stressUnits = std::atoi(next());
    else if (a == "--demo") opt.demo = true;
    else if (a == "--no-help") opt.showHelp = false;
    else if (a == "--debug") opt.showDebug = true;
    else if (a == "--dump-atlas") dumpAtlas = next();
    else if (a == "--editor") opt.startInEditor = true;
    else if (a == "--editor-demo") opt.editorDemo = true;
    else if (a == "--live-demo") opt.liveDemo = true;
    else if (a == "--editor-selftest") opt.editorSelfTest = true;
    else if (a == "--mission-maker") opt.missionMaker = std::max(0, opt.missionMaker);
    else if (a == "--maker-page") opt.missionMaker = std::atoi(next());
    else if (a == "--maker-demo") {
      opt.makerKind = std::atoi(next());
      opt.missionMaker = std::max(0, opt.missionMaker);
    }
    else if (a == "--maker-wizard") {
      opt.makerWizard = std::atoi(next());
      opt.missionMaker = std::max(0, opt.missionMaker);
    }
    else if (a == "--maker-trigger") opt.makerTrigger = std::atoi(next());
    else if (a == "--core-demo") opt.coreDemo = true;
    else if (a == "--maker-setpieces" || a == "--maker-setpieces-test") {
      opt.makerSetPieces = a == "--maker-setpieces-test" ? 2 : 1;
      opt.missionMaker = std::max(0, opt.missionMaker);
      if (opt.makerKind < 0) opt.makerKind = 1;
    }
    else if (a == "--maker-scene" || a == "--maker-scene-test") {
      // TEMPLATE[@TENTHS]: a scene from the template in the demo mission, shown at that moment (or tested from it).
      const std::string v = next();
      const size_t at = v.find('@');
      opt.makerScene = v.substr(0, at);
      opt.makerSceneAt = at == std::string::npos ? 0 : std::atoi(v.c_str() + at + 1);
      opt.makerSceneTest = a == "--maker-scene-test";
      opt.missionMaker = std::max(0, opt.missionMaker);
      if (opt.makerKind < 0) opt.makerKind = 1;
    }
    else if (a == "--maker-self-test") opt.makerSelfTest = true;
    else if (a == "--maker-pack") opt.makerPack = next();
    else if (a == "--maker-tour") opt.makerTour = std::atoi(next());
    else if (a == "--economy-demo") opt.economyDemo = true;
    else if (a == "--gallery") opt.gallery = true;
    else if (a == "--battle-demo") opt.battleDemo = true;
    else if (a == "--base-demo") opt.baseDemo = true;
    else if (a == "--base-style") opt.baseStyle = next();
    else if (a == "--org-demo") opt.orgDemo = true;
    else if (a == "--works-demo") opt.worksDemo = true;
    else if (a == "--formation-demo") opt.formationDemo = true;
    else if (a == "--cover-demo") opt.coverDemo = true;
    else if (a == "--sight-demo") opt.sightDemo = true;
    else if (a == "--town-demo") opt.townDemo = 1;
    else if (a == "--bridge-demo") opt.townDemo = 2;
    else if (a == "--cliff-demo") opt.townDemo = 3;
    else if (a == "--logistics-demo") opt.townDemo = 4;
    else if (a == "--village-demo") opt.townDemo = 5;
    else if (a == "--damage-demo") opt.townDemo = 6;  // 9.29: the village knocked about, every damage state
    else if (a == "--rail-demo") opt.townDemo = 7;    // 9.29: a railway with trains on it
    else if (a == "--export-sprites") opt.exportSprites = next();
    else if (a == "--import-blitzkrieg") importDir = next();
    else if (a == "--no-art-pack") opt.noArtPack = true;
    else if (a == "--encyclopedia") opt.encyclopedia = next();
    else if (a == "--editor-tab") {
      opt.startInEditor = true;
      std::sscanf(next(), "%d.%d", &opt.editorTab, &opt.editorPage);
    }
    else if (a == "--no-bases") opt.noBases = true;
    else if (a == "--menu") opt.showMenu = true;
    else if (a == "--ai-battle") opt.aiBattle = true;
    else if (a == "--side") opt.side = std::atoi(next());
    else if (a == "--speed") opt.speed = static_cast<float>(std::atof(next()));
    else if (a == "--monkey") opt.monkey = std::atoi(next());
    else if (a == "--sides") opt.sides = std::atoi(next());
    else if (a == "--factions") opt.factions = next();
    else if (a == "--personalities") opt.personalities = next();
    else if (a == "--no-sound") opt.noSound = true;
    else if (a == "--sound") opt.forceSound = true;
    else if (a == "--layout") opt.layout = std::atoi(next());
    else if (a == "--showcase") {
      opt.showcase = next();
      opt.aiBattle = true;
    } else if (a == "--showcase-warm") opt.showcaseWarm = std::atoi(next()) * 15;
    else if (a == "--showcase-seconds") opt.showcaseSeconds = std::atoi(next());
    else if (a == "--cinematic") opt.cinematic = true;
    else if (a == "--showcase-audio") {
      opt.showcaseAudio = next();
      opt.forceSound = true;
    } else if (a == "--showcase-no-video") opt.showcaseNoVideo = true;
    else if (a == "--flow-selftest") opt.flowSelfTest = true;
    else if (a == "--net-selftest") {
      opt.netSelfTest = 1;
      if (i + 1 < argc && std::string(argv[i + 1]) == "dedicated") {
        opt.netSelfTest = 2;
        ++i;
      }
    }
    else if (a == "--host") opt.hostPort = (i + 1 < argc && argv[i + 1][0] != '-') ? std::atoi(next()) : 47800;
    else if (a == "--join") opt.join = next();
    else if (a == "--name") opt.playerName = next();
    else if (a == "--mods-selftest") {
      opt.modsSelfTest = true;
      opt.aiBattle = true;
    } else if (a == "--tools-selftest") {
      opt.toolsSelfTest = true;
      opt.aiBattle = true;
    } else if (a == "--tool") opt.tool = next();
    else if (a == "--threads") opt.threads = std::max(0, std::atoi(next()));
    else if (a == "--exec") opt.exec = next();
    else if (a == "--profile") opt.profile = true;
    else if (a == "--trace") opt.trace = next();
    else if (a == "--trace-frames") opt.traceFrames = std::max(1, std::atoi(next()));
    else if (a == "--campaign") opt.campaign = next();
    else if (a == "--mission") opt.mission = next();
    else if (a == "--biome") {
      pioneer::Biome b;
      if (pioneer::parseBiome(next(), b)) opt.biome = static_cast<int>(b);
    }
    else if (a == "--open") opt.loadMap = next();
    else if (a == "--help" || a == "-h") { usage(); return 0; }
    else PNR_WARN("Unknown option: %s", a.c_str());
  }

  if (!importDir.empty()) {
    std::string contentDir = "content/";
    if (const char* base = SDL_GetBasePath()) contentDir = std::string(base) + "content/";
    return importBlitzkrieg(importDir, contentDir);
  }

  pioneer::App app;
  if (!app.init(cfg)) return 1;
  pioneer::log::init((app.userDir() + "legion.log").c_str());
  pioneer::crash::install(app.userDir(), "0.9.0");
  PNR_INFO("Legion Classic 0.9.0 on " PIONEER_ENGINE_NAME " " PIONEER_VERSION_STRING);
  PNR_INFO("Job system: %d thread(s)", pioneer::jobs::init(opt.threads));
  // A failed check goes into the crash report's notes; debug builds stop there.
  pioneer::setAssertHandler([](const char* expression, const char* file, int line, const char* message) {
    char note[512];
    std::snprintf(note, sizeof note, "Check failed: %s %s at %s:%d", expression, message, file, line);
    pioneer::crash::note(note);
#ifdef NDEBUG
    return pioneer::AssertAction::Continue;
#else
    return pioneer::AssertAction::Stop;
#endif
  });

  std::string contentDir = "content/";
  if (const char* base = SDL_GetBasePath()) contentDir = std::string(base) + "content/";

  int exitCode = 0;
  {
    // The scene owns GPU resources, so it must be destroyed before the
    // OpenGL context (app.shutdown()).
    legion::GameScene scene(app, opt);
    std::string error;
    if (!scene.init(contentDir, error)) {
      PNR_ERROR("Startup failed: %s", error.c_str());
      if (!cfg.offscreen)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Legion Classic", ("Could not start:\n" + error).c_str(),
                                 app.window());
      exitCode = 1;
    } else {
      if (!dumpAtlas.empty())
        for (size_t pg = 0; pg < scene.art().pages.size(); ++pg) {
          // atlas.png, atlas_1.png, atlas_2.png... (9.29: the art is on several pages)
          std::string f = dumpAtlas;
          if (pg > 0) {
            const size_t dot = f.rfind('.');
            f = dot == std::string::npos ? f + "_" + std::to_string(pg) : f.substr(0, dot) + "_" + std::to_string(pg) + f.substr(dot);
          }
          scene.art().pages[pg].savePng(f);
        }
      if (opt.exportSprites.empty()) app.run(scene);  // exporting sprites: done once the art is built
    }
  }
  app.shutdown();
  pioneer::jobs::shutdown();
  pioneer::log::shutdown();
  return exitCode;
}
