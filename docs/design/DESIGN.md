# Legion Classic – design summary

The full, living design doc is kept as a Claude doc ("Legion Classic – Design
Doc"). This file is the in-repo summary so every coding session has the
essentials. Keep both in sync when decisions change.

## Locked decisions (30 Oct 2026)

| Topic | Decision |
| --- | --- |
| Engine | Custom C++20 engine, SDL3 + OpenGL 3.3 core, Dear ImGui for editor UI |
| Target | Windows 10/11 64-bit PC; Linux possible later |
| Setting | Alternate-history 1940s–1950s |
| Factions | Germany, Russia and the United Kingdom (`gbr`, since 0.9.0) |
| Art | Gritty, realistic, Blitzkrieg-inspired; voxel-baked sprites (supersampled), replaceable by hand-drawn PNGs |
| Facings | 16 visible facings, animations at 8–10 fps (heavy retro feel) |
| Sidebar | Classic right sidebar, minimap on top |
| Language | English |
| Names | Game: Legion Classic. Engine: Pioneer Engine 2.0 |
| Code | Private GitHub repo `makorain22/legion-classic`; Windows builds via GitHub Actions |

## Top priority: the Live Scenario Editor

Like Stronghold's custom scenario editor: the battle keeps running while you
edit it. Place / delete / move anything for any player mid-battle, spawn
brushes (up to 10,000 units), possess any player, live inspector, god tools,
snapshot to scenario, and turn any sandbox into a mission with triggers.

## Economy (decided in Milestone 5)

- One resource, **supplies**, from **oil** fields. Supply trucks carry 100 oil
  (worth $500) from field to Oil Depot. Fields hold up to 255 oil per tile.
- **Power** from Power Stations; a deficit halves production speed (WW2
  defences don't need electricity, so they keep firing).
- Construction Yard builds structures (placed within build range of the
  side's own structures); Barracks trains infantry; Tank Works builds
  vehicles, supply trucks and construction trucks.
- Fortifications are bought tile by tile and placed at once.

## Balance direction (from playtesting, 30 Oct 2026)

Blitzkrieg-like: slow, deadly, combined arms.
- Infantry are inexperienced: rifles hit 70 % of the time. They can't hurt
  tanks; dedicated anti-tank units come later.
- Tanks outrange everything, kill infantry with HE and vehicles with AP, and
  will be expensive (costs arrive with the economy in Milestone 5).
- Armour has front / side / rear values (since 9.4: side 1.5x, rear 2.5x;
  a medium tank has half a heavy's health, a light tank a quarter, and only
  heavy guns pierce a heavy tank's front in full).
- Units see less far than tanks can shoot; scouts spot for the guns.
- Unit scale: true to life (soldier a third of a tile tall, medium tank a
  little over a tile long) so battles read as big.
- Milestone 7 roster: AT teams hunt tanks from cover; engineers repair;
  snipers out-range rifles; tank destroyers out-range tanks but have no
  turret; heavy tanks need an oil depot and a watchtower; artillery needs a
  watchtower (spotters) and out-ranges everything.

## Art direction

Gritty and realistic, in the spirit of Blitzkrieg: painted, blended terrain
with no visible grid; muted olive, brown and grey palette; soft shadows; fine,
weathered units with camouflage and grime and no outlines; lasting battle
damage (craters, scorch marks, wrecks, smoke). Since 0.9.1 the battlefield is
real 3D: the same voxel models drawn as meshes under a sun with shadows,
seen from any angle (the classic baked-sprite view is still a setting). Five biomes: temperate,
winter, desert, tropical, urban. Since Milestone 7, units and buildings are
detailed voxel models baked with ambient occlusion, camouflage and grime (see
`docs/ART_PIPELINE.md`); any sprite can be replaced by a PNG. Germany uses
only the plain cross, Russia the red star, Britain the white-red-white
recognition flash on vehicles and a roundel in the interface.

## Core technical rules

1. The simulation is deterministic: integers and fixed point only, seeded RNG,
   fixed 15 ticks per second. `Simulation::stateHash()` must match across runs.
2. 1 tile = 256 leptons. Angles are 0–4095; 16 facings of 256 each.
3. Tiles are 64 × 32 diamonds. Heights are stored at tile corners, 64 units per tile of height. Ground layers are a splat map at 2 × 2 texels per tile.
4. All world changes go through `Command`s queued to the simulation.
5. Game data lives in `content/` as JSON; no unit names in engine code.
6. Rendering only reads the simulation; it never changes it. The simulation
   reports shots, impacts and deaths as events; effects are drawn from those
   and may use their own random numbers.
7. Each tick runs: commands, path requests (budgeted), orders, movement,
   spatial hash, separation, vision (every 4 ticks), targeting (staggered),
   weapons, projectiles, removal of the dead.

## Milestones

1. **Foundations** – done: project, CI, loop, camera, voxel-baked sprites,
   selection, group moves, 10,000-unit stress test.
2. **Terrain and maps** – done: height mesh, blended ground layers, water,
   random countryside, .lmap files, F2 editor with terrain tools and undo.
3. **Units and combat** – done: region-checked A* with shared group routes and
   a per-tick search budget, collision via spatial hash, data-driven weapons /
   warheads / armour, turrets, shells with splash, attack and attack-move,
   per-side fog of war, battle effects, 10,000-unit battles at ~13 ms a tick.
4. **Live Scenario Editor** – done: unit palette (one / brush / block up to
   10,000), select and edit any side's units, inspector, sides and teams,
   possession, artillery / smite / heal, snapshots, shared terrain + unit undo.
   Triggers and objectives come with scenario scripting in Milestone 6.
5. **Economy and base building** – done: oil and supply trucks, power,
   structures on the grid, four production lines, sidebar with minimap,
   fortifications (trenches with cover, sandbags, wire, tank traps), stances,
   formations with right-drag fronts, unit scale pass.
6. **AI, scripting, saves and replays** – done: main menu and skirmish setup,
   a computer player inside the simulation tick (easy / normal / hard),
   triggers with areas, conditions, actions and objectives (Script tab),
   full-state saves, command-log replays.
7. **Art pipeline and content** – done: full German and Soviet rosters (MG and
   AT teams, engineers that repair, snipers, half-tracks, light / medium /
   heavy tanks, tank destroyers, howitzer and salvo rockets), detailed voxel
   models at true scale with camouflage, grime and ambient occlusion, five
   biomes with their own ground, trees, light and water, neutral villages and
   towns, PNG export / override pipeline, a bundled scenario.
   **7.5 Playtest rework** – done: rebindable keys with WASD, screen lock, FPS
   limiter, minimap zoom; supply points and depots instead of oil; cheap
   infantry; fireteams to companies (and armoured platoons to battalions)
   with NATO cards; garrisons in buildings, bunkers and trench lines; small
   arms that chip armour; fog chips.
8. **Creation tools** – done (0.8.0): content layers with mods (rules merged
   by id, art overrides, scenarios; load order with requirements; a mod picker
   on the main menu), a rules editor with live changes into the running battle
   (type and weapon numbers kept stable, deleted types kept hidden until the
   next battle), a sprite studio (removed in 0.9.1 with the move to 3D),
   saves and replays that record their
   mods and a rules fingerprint. See docs/MODDING.md.
9. **Britain, sound, tutorial, campaigns** – done (0.9.0):
   - Britain (`gbr`): 14 units, the base under British names, 11 new weapons,
     a methodical artillery doctrine for the computer, the UI theme and
     roundel, Brodie helmets and the recognition flash on the placeholder art
     (German hull shapes until British voxel models are made); saves
     renumbered by unit id.
   - Sound and music, built for immersion and size: a software mixer in the
     engine where sound follows the camera (fade, muffle and echo with
     distance; the far-off front rumbles when the fighting is out of view), a
     large-hall reverb, synthesised effects and ambience, nine orchestral
     pieces that follow the fighting near the camera.
   - Tutorial: four lessons (orders, cover and armour, digging in, base and
     supply) with hints, highlighted buttons and locked build options.
   - Campaigns: a campaign format with Markdown briefings and flags carried
     between missions; three missions each for Germany, the Soviet Union and
     Britain; progress kept per player.
   - Twelve ready-made skirmish maps, one per landscape.
   **Roadmap after Milestone 9** (8 Nov 2026, small milestones by choice;
   tuning and debugging is always the last, new milestones go in before it):
   - **9.1 3D renderer and free camera** (done, 0.9.1) – the voxel models
     drawn as real 3D meshes with depth and shadows; a camera that turns to
     any angle, tilts and zooms; everything ported from the isometric view.
     How it works: the sprite baker remembers the voxel model behind every
     sprite (`AtlasFrame::voxel`), so the 3D view draws the model wherever the
     classic view would draw the sprite. Models are greedy-meshed on first use
     (`voxel_mesh.cpp`) into one vertex buffer and drawn instanced
     (`MeshRenderer`) with the baker's shading worked out in the shader. The
     sun's shadow map is fitted to the ground in view each frame. In 3D the
     camera's "screen-world" plane is the screen itself, so the 2D overlays
     (bars, cards, brushes) are placed at projected points unchanged. Effects
     live on the flat classic plane plus a height, so the same particles are
     drawn in either view. The classic 2D view stays behind a setting.
   - **9.2 Terrain 2.0** (done, 0.9.1): per-tile speeds (`TileInfo::speed`,
     `Map::speedPercent`) in movement and path costs; the drawn ground is a
     clamped Catmull-Rom surface (`Map::heightAt`; the generator keeps
     `heightAtLinear`); rock faces (`rock_faces.cpp`) on tiles of slope ≥ 41;
     ground blending in the model shader; `Simulation::levelPlot`; graded
     roads, cut banks, escarpments and straight bridges in the generator.
     Originally: – finer ground, cliffs and overhangs, ground that
     blends round buildings, roads and wrecks; buildings level their plot and
     blend into the slope; graded roads and proper banks; bridges only between
     high banks, straight and seamless; fords crossable at half speed;
     movement that feels slopes, fords and rough ground.
   - **9.3 Intel instead of fog** (done, 0.9.1): terrain fog off;
     `GameScene::intelAt` (vision only), `structureKnown` / `spotted_` (enemy
     buildings remembered once seen, rebuilt from explored ground on load or
     side change); chips in `intel.cpp` (8-tile buckets for units, 16 for
     buildings, identified within 2x sight); card stacks in `unit_cards.cpp`;
     `UnitTypeDef::scout` (NATO "recon") and `Simulation::stepScouts`
     (`scouts.cpp`, every 6 ticks, idle scouts only). Originally: – the map is always visible, but enemy
     units and buildings show only as cards until spotted (as in R.U.S.E.);
     nearby cards merge into one stack; scouts see twice as far and fall back
     on their own when the enemy gets close.
   - **9.4 Armour and artillery** – done (10 Nov): the health scale (heavy
     640–720, medium half, light a quarter; table in the changelog); a fourth
     vehicle armour class (`soft` / `light` / `medium` / `heavy`,
     `ArmorClass` in `weapons.hpp`); three AP warheads (`ap_light`, `ap`,
     `ap_heavy`) so only heavy guns pierce heavy armour in full; shell blast
     measured from a vehicle's hull (`impact()` in `combat.cpp`), which
     ended most "aimed" shells doing nothing; side 1.5x / rear 2.5x;
     artillery 24–38 tiles; reverse gear (`reverseReach`, `wouldReverse`,
     stateless test in `stepMovement`: waypoint more than 112° off the bow
     and the path no longer than 5 tiles, 12 in contact).
   - **9.5 Formations** – done (11 Nov; the user's answer to "what feels
     wrong": shape breaks on the move, spacing and shapes, facing, controls).
     A group move creates a `CFormation` (`engine/src/sim/formation.cpp`): a
     frame that travels the route of the group's centre at the pace of its
     slowest joined member, wheeling at most 40/4096 of a turn a tick; each
     member (`CFormationMember`: offset, final goal, shape, heading) is sent
     to its slot every tick (straight line when clear, else a path). Lag
     slows the frame (full pace under 1 tile, halt at 3); stragglers beyond 7
     tiles are dropped until within 2. Slots on impassable ground are pulled
     in (offset halved twice). A Column is not a stiff frame: slots lie on
     the route itself (`routePoint`), so it snakes. Attack-move: the frame
     halts while any member has a target in range and pursues up to 8 tiles
     off its route. `COrder::faceTo` survives arrival as the post facing.
     Spacing: men 150 leptons; vehicles 3 radii abreast, 4 nose to tail.
     Saves are SIM5 (SIM4 and older still load).
   - **9.6 Economy** – done (11 Nov), `engine/src/sim/logistics.cpp`. The
     map's `supplyPoints` are logistics points (generator: `(W+H)/80` of
     them, 2..12, at least 30% of the map's short side from every home and
     22% apart, mirrored pairs, own RNG stream). `stepPoints` (every 3
     ticks): armed non-structure units within 3.5 tiles hold a point for
     their side when no enemy is there; 12 s (`kCaptureTicks`) raises the
     faction's `role: office` structure (anyone standing in its footprint is
     moved aside first), which spawns its `freeUnit` x `convoy` trucks.
     `stepConvoys` runs `CHarvester` (Seek, ToOffice, Loading 12 s, ToYard,
     Unloading 2 s; pays the truck's `capacity`). Rules: `perYard`
     (`roomFor`, checked in `canProduce` and on placing), `aura {radius,
     fireRate}` (`fireRateBonus`, applied to weapon cooldowns with a
     dithered rounding), builtAt `post` / `warehouse`. Events
     `PointCaptured`, `ConvoyArrived`. Saves are SIM6 (point states; the
     AI's capture party). The design as the user gave it: rare logistics points far from the bases: capture one
     and a logistics office sends three-truck convoys of money to your HQ
     (office and trucks can be destroyed); Post Office (small income, cheap
     levy infantry: Recruits, Volkssturm, Conscripts), Logistics Warehouse
     (middling income, supply trucks, an aura that speeds friendly fire),
     Strategic Fuel Depot (the most income, one per construction yard).
   - **9.7 AI** – done (11 Nov), `engine/src/sim/ai.cpp`. `AiPlayer::
     mainEnemy` is the nearest hostile side still standing (kept until it has
     nothing left; `toward` and the main force's targets follow it; the
     building it is going for stays the target until it is down);
     `raidEnemy` rotates through the other sides, one per raiding party
     (`raids`). Raiders (5-6, bound; mixed vehicle kinds now bind into one
     platoon) score offices, then income buildings, and attack supply trucks
     in sight. Binding: `bindGroups` splits a force into battle groups of
     about sixty (men and vehicles dealt out from flank to flank),
     `keepBound` rebinds when 15-30% stand outside a proper unit,
     `orderUnits` gives each bound unit its own formation on a front across
     the way to the target, `frontOf` is the middle of the half nearest the
     enemy. One scout (`scout`, `scoutPost`) moves between four watch points
     every 75 s. Production: `Simulation::lineSpeed` - every further
     building of the kind that builds a thing speeds its line by half (3x
     with five); the AI adds works and barracks when it has over 5000 to
     spare. Saves are SIM7. `--bench N` (with `--ai-battle`, `--sides`,
     `--ffa`, `--factions`) plays a battle without drawing and prints what
     each side did: the tool for 9.13's balance runs. The design as the user
     gave it: in free-for-all it presses the nearest enemy and raids the
     others; it binds most of its army into battle groups; it plays the new
     economy.
   - **9.8 Towns and villages** (done 12 Nov) – compact settlements: one-tile
     row houses (`neutral_row*`, lot kinds `Map::kRowLot`..+4, joined
     models by neighbour mask; every row style joins every other) in rows of
     two to five along the street with alleys between, lanes off the street
     to the church (on a green) and the inn, blocks round a yard with one way
     in, a well and a farm; the market town round the real crossing of the
     two roads (square, church and town hall facing, inn and market, school,
     station, warehouse, blocks packed from the middle out). Timber country
     (winter without a town, tropical) builds apart. Laid with its own random
     stream after the terrain, so the rest of the map is unchanged; each
     group of touching buildings is levelled to its mean height, neighbours
     within 8 of each other, the ground eased in (9 per corner); lanes and
     fronts paved. `Map::lotFootprint` is the shared footprint table.
     `generate(..., settlements)`: missions placed by hand start from open
     country. Urban maps keep their grid.
   - **9.9 The mission engine** (done 13 Nov) – inserted before the
     campaigns at the user's request ("engine work first"), with more than
     the missions strictly need, all of it in the scenario editor for modders.
     Sim: `CScripted` (name index + ScriptFlag bits: invulnerable, kept from
     the computer, untargetable, locked); per-player play area (`TileRect`,
     empty = all; human orders clamped, building refused outside, camera
     bounds, ground dimmed through the old fog shader); countdowns, markers,
     counters, kills/losses, income rate, cinematic flag, mission difficulty
     (spawn scale 70/100/135), patrols; 21 new conditions (33) and 40 new
     actions (62), `negate` per condition, `any` per trigger, `scaled` per
     spawn; `Command::text` + `TagUnits` (map placements tagged in the same
     tick as they spawn, by spawn tag and index). Computer player: ignores
     script-held units, `order` attack/defend a point (attack launches at
     once with what it has), behaviour bits (build, train, attack, raid,
     capture, fortify, scout, repair), wave scale; a side with no yard keeps
     no home guard. Saves SIM8 (mission block at the end), save files v2
     (commands carry text). UnitPlacement name/flags/stance. Maps of any
     width and height (editor *New...*, `Builder::startRect`, `findSeedRect`).
     Presentation (game/src/mission_ui.cpp): radio panel and log (L),
     countdown clocks, letterbox, camera glides, ground markers with edge
     arrows, minimap rings and dimming, script music (`GameAudio::scriptMusic`).
     Editor: all conditions and actions in grouped menus, NOT / ANY, units by
     name, inspector Mission box, five story templates, mission debugger.
     Campaigns: difficulty on the briefing page (enemy computers one step
     easier/harder), `act` and `formation` per mission. Showcase: *The
     Crossing at Dawn* (96x224). Tests: test_mission.cpp + the showcase played
     through phase by phase.
   - **9.10 Campaign: Germany** (done 13 Nov) – *The Long Road Home*, 25
     missions in five acts (Walküre, The Desert, The Don, Deep Territory, The
     Regency Falls), the main canon, four rotating formations. Built from code:
     `tools/mission_kit.hpp` (Builder for terrain, sides, set pieces; Script
     helpers for conditions, actions, objectives numbered in add order) and
     one `tools/campaign_ger_act*.cpp` per act. Carry-over flags: tiger_survived,
     brenner_men, africa_veterans, mutineers, refinery_intact, defected,
     elbe_bridges (plus oster_escaped, bir_sidra_dumps, airfield_intact,
     ice_road_stores). Eight landmark buildings (landmark_models.cpp). Tests:
     test_campaign_ger.cpp (campaign.json, every mission's script and opening,
     a bot plays all 25 to victory; tests/mission_battle.hpp shared with
     test_campaign.cpp). Deferred: coalition markings on the models (team
     colour tells the sides apart for now).
   - **9.11 Campaign: Soviet Union** (done 13 Nov) – *The Road West*, 25
     missions in five acts (The Guards, The Ring on the Don, The Dnieper,
     Through Poland, Berlin), a what-if that splits from the canon at the
     Morozovsk pocket (Feb 1947): the ring holds, Adler is taken, the Red Army
     reaches Berlin first and meets the West on the Elbe. Formations: 5th Guards
     Rifle Division (Gromov), 17th Guards Tank Brigade (Zharkov), partisan
     brigade "Za Rodinu" (Orlova), 61st Assault Engineer Brigade (Nazarov).
     Engine: river ice (`Map::setIce`, saved in .lmap; foot 70%, wheels 60%,
     tracks barred; shells with splash >= 1 tile break it and drown what
     stands there; actions freeze_water, break_ice); the brick fort landmark.
     tools/campaign_rus.hpp + campaign_rus_act1..5.cpp. Flags: guards_tanks,
     bryansk_partisans, chir_crossing, ice_road_cut, adler_captured,
     relief_stopped, kirovsk_guns, mius_breach, dam_saved, pripet_paths,
     vistula_held, rising_saved, narew_tanks, posen_guns, oder_bridgehead,
     free_germans. Old r1-r3 rebuilt as r01, r02, r10 (progress carries over).
   - **9.12 Campaign: Britain** (done 13 Nov) – *Hold Fast*, 25 missions in five
     acts (Holding the Cities, The Desert, The North, Back to the Low
     Countries, Over the Border), canon, defensive; links to g05, g06, g08,
     g16, g19, g22, g24. Formations: 2nd Bn Wessex Rifles (Kerr), 7th Armoured
     Brigade (Ashworth), No. 15 Commando (Munro), SOE (Holloway). Engine:
     flooding (`Map::flood/drain`, depth 11, old heights kept in .lmap;
     actions flood_area, drain_area); coasts (`Builder::sea`, sand beaches);
     landmarks: landing craft, harbour crane, U-boat pen, coastal casemate,
     pumping station, lighthouse. tools/campaign_gbr.hpp +
     campaign_gbr_act1..5.cpp. Flags: antwerp_docks, nijmegen_bridge,
     walcheren_guns, ridge_guns, lantern, sonnenberg_friends, narvik_ore,
     danish_rising, arnhem_bridge, rotterdam_port. Old b1-b3 rebuilt as b06,
     b07, b18. An American campaign later.
   - Also 13 Nov: range circles for every unit (T), scouts see 44-48 tiles.
   - **Roadmap change (13 Nov, after playtest round 1):** the three campaigns
     are shelved (the user builds the campaigns himself with the Mission
     Maker and sends packs for finalisation), and the engine is upgraded
     first.
   - **9.13 Engine upgrade: the Pioneer Engine 2.0** (done 25 Nov, review stop pending) – the
     engine renamed from Slave Engine and rebuilt in nine parts, deliberately
     over-engineered ("whatever you plan to add, add more"): core, data,
     simulation, scripting, UI framework, renderer, assets and audio,
     networking groundwork, tools. Decisions: Lua yes; must run on old
     hardware (OpenGL 3.3 kept, ES 3.0 possible later, graphics presets and
     auto-detect); old replays may break; multiplayer groundwork with
     hosting, LAN, dedicated server and reconnect; glTF import and export;
     multithreading with a single-thread fallback. See docs/ENGINE.md.
     - **Part 1, core (done 13 Nov):** rename (namespace `pioneer`, targets
       `pioneer_core` / `pioneer` / `pioneer_tests`, macros `PNR_*`); job
       system (`core/jobs.hpp`: work-stealing workers, `parallelFor` with
       thread-independent chunks, dependencies, `TaskGraph`, inline mode for
       one thread); profiler (`core/profiler.hpp`: `PNR_PROFILE`, per-frame
       stats, Chrome trace capture); memory tracking (`core/memory.hpp`:
       tags, counting allocator, reporters); logging channels and levels,
       ring buffer and sinks (`core/log.hpp`); developer console
       (`core/console.hpp`: commands, typed variables with flags, aliases,
       binds, completion, config files, `wait`, queued lines) with the
       engine's own commands in `core/console_core.cpp`; ImGui console and
       profiler windows (`ui/dev_ui.hpp`); game commands and hooks in
       `game/src/dev_tools.cpp`. In the sim: `Simulation::tick` is marked
       step by step and each side's vision grid is a job
       (`Simulation::stepVision`, `Vision::prepare`). `--bench` reports
       where the ticks went. Keys: ` / F9 console, F8 profiler. Tests:
       tests/test_core.cpp (18 cases, including the same battle on 1, 3 and
       4 threads). Also `core/assert.hpp` (`PNR_ASSERT`, logged and counted;
       stops debug builds only) and `core/version.hpp`.
     - **Part 2, data (done 14 Nov):** virtual file system
       (`core/vfs.hpp`: folder, zip and memory mounts layered by priority,
       mount points, case-insensitive fallback in archives, safe paths, atomic
       writes to one write mount, `diskPath()` unpacking archives into a
       content-keyed cache for path-based code, `scan()` on a worker +
       `apply()` for changes); packs (`core/pack.hpp`: zip + `pack.json`
       manifest with per-file size/CRC and one checksum, `requires` with
       version ranges and `engine`, build / readManifest / verify / extract;
       hand-zipped mod folders accepted); `ContentLayers` rebuilt on the Vfs
       (`addPack`, `addMod`, `fileSystem()`), `scanMods` lists packs,
       `resolveLoadOrder` checks versions; asset registry (`core/assets.hpp`:
       stable ids, kind, source mount, layers, version, content hash,
       uses / usedBy from scanners run on the job system, `apply()` cascading
       to users, `Cache<T>` with preload on all cores and last-good-version
       reloads); hot reload (`core/hot_reload.hpp`: watches by prefix and
       extension, background scan, settle-before-dispatch); game hooks for
       rules (via `applyRules`), sounds, campaigns and sprite overrides;
       console commands `vfs.*`, `assets.*`, `content.*`, `pack.*`, `mod.*`;
       Mods page shows packs and packs a folder mod into
       `<user>/exports/`. Zip reading is in `engine/src/core/zip_file.*`
       (miniz). Tests: `tests/test_data.cpp`; `--mods-selftest` covers hot
       reload and a packed mod end to end.
     - **Part 3, simulation (done 14 Nov):** state saved as tagged chunks
       (`core/chunks.hpp`; `SIM9`, one section per system via
       `Simulation::saveSection` / `loadSection` / `resetSection`, plain
       pools self-describing with tag and item size on `PNR_POD_POOLS`;
       SIM2..SIM8 read by the same code); canonical bytes
       (`core/reflect.hpp`: `podMask`, `forEachField`; `ByteWriter` blanks
       padding); `Simulation::digest()` per section; determinism checker
       (`sim/determinism.hpp`: `HashTrace`, `twinCheck`; replays carry a
       checksum a second, save file version 3, checked in
       `GameScene::onTick`); pathfinder rebuilt on 16-tile sectors
       (`Pathfinder::buildSector` / `linkSector` / `buildRegions`,
       incremental by sector hash), guided A* (`guideTo`: distance to the
       goal's part over the part graph, slack 8 tiles, from 12 tiles),
       route cache keyed by start tile, goal and locomotor that charges the
       first search's work, flow fields (`flowField`, `flowPath`); vision
       2.0 (`Vision::kScouted`, ground layer `kWood` / `kWoodEdge` /
       `kSmoke`, `stampRays`; `Simulation::VisionRules` set by
       `CommandType::SetVisionRules`, `CommandType::Smoke`,
       `unitVisibleTo`, `concealed`, section `VIS2`); `CCondition`
       (suppression, morale, posture, flags, experience; pool `CCND`).
       Console `sim.digest`, `sim.twincheck`, `replay.check`, `path.stats`,
       `sim.vision`, `sim.smoke`. Tests: test_state.cpp, test_path.cpp,
       test_vision.cpp; fixture tests/data/sim8_three_sides.lsav.
     - **Part 4, scripting (done 14 Nov):** script registry
       (`sim/script_registry.hpp`: `script::Entry` / `Field` / `Kind` /
       `Slot`, `conditions()`, `actions()`, `makeAction`, `check()`,
       `referenceMarkdown()`, `goalTypes()`, `sequenceTracks()`;
       docs/SCRIPT_REFERENCE.md generated); mission model in
       `ScenarioScript` (`MissionPhase`, `MissionGoal`, `MissionWave`,
       `MissionPath`, `MissionSequence`, `lua`; `Trigger::phase`), run by
       `Simulation::stepPhases` / `enterPhase` / `sendWave` / `launchWave`
       / `followPath` (mission.cpp), state in section `MIS2`; conditions
       `PhaseIs`, `PhaseElapsed`, `GoalDone`, `GoalFailed`, `ScriptSays`,
       actions `GotoPhase`, `SendWave`, `FollowPath`, `CallScript`, events
       `PhaseChanged`, `WaveArrived`; Lua 5.4 fetched from github.com/lua/lua
       (v5.4.7), built as C++ in `engine/src/lua/pioneer_lua.cpp` (fixed
       hash seed, exact `^`), sandbox and bridge in `sim/mission_lua.cpp`
       (`MissionLua`: load, step, deliver, call, ask, run, save / restore;
       `Simulation::rebuildLua`, section `LUA`); `core/events.hpp`
       (`EventBus`), `GameScene::events()`. Editor: `script_help.cpp`
       (hover help, Script reference, Check the script). Console
       `script.help`, `script.check`, `lua.run`, `lua.errors`. Tests:
       test_script_registry.cpp, test_mission_model.cpp, test_lua.cpp.
     - **Part 5, UI framework (done 14 Nov):** fonts through the VFS
       (`ui/fonts.hpp`: `loadFonts`, `setScale`, `px`, guards `Bold` /
       `Mono` / `Sized` / `Unscaled`; IBM Plex + Lucide in
       `content/fonts/` with licences; `ui/icons.hpp`, `iconList()`),
       `Settings::uiScale`, `--ui-scale`, docking, `<user>/layout.ini`;
       `ui/script_fields.hpp` (`editFields` from the registry; the editor's
       `default:` branches; `script::describe`); `ui/timeline.hpp`
       (model in `timeline_model.cpp`, widget `timeline()`);
       `ui/node_graph.hpp` (model and `layoutGraph` in `graph_model.cpp`,
       widget `nodeGraph()`); `ui/mission_views.hpp` (`phaseGraph`,
       `sequenceTimeline`, `applyTimeline`, `waveTimeline`);
       `core/strings.hpp` (`loc::StringTable`, `Strings`, `tr`, `format`,
       plural rules, pseudo-translation; `content/lang/en.json`;
       `Settings::language`); `core/interface_lua.hpp` (`InterfaceLua`,
       `InterfaceWidgets`; `ui/interface_widgets.hpp`;
       `game/src/ui_scripts.cpp`; `content/ui/battle_report.lua`;
       `<user>/ui_scripts.json`); `game/src/ui_kit.cpp` (the interface
       kit). Decision: existing interface text moves into string tables
       screen by screen as screens are rebuilt, not in one sweep. Console
       `ui.kit`, `ui.scale`, `ui.scripts`, `ui.panel`, `ui.reload`,
       `lang.list`, `lang.set`, `lang.missing`, `lang.pseudo`. Tests:
       test_ui.cpp, test_interface_lua.cpp.
     - **Part 6, renderer (done 21 Nov):** `render/graphics.hpp` (no GL:
       `gfx::Options`, presets Low/Medium/High/Ultra + Custom,
       `matchPreset`, `sanitized`, `effective`, `autoDetect(Machine)`,
       `shaderSource` for GLES 3.0, `colourBlindMatrix` from Machado et
       al. 2009); `render/device.hpp` (`queryCaps`, `RenderTarget`,
       `drawFullscreen`, `GpuTimer`); `render/post.hpp` (`PostProcess`:
       half-float scene at a render scale, 4x MSAA resolve, `light()` with
       haze from `fogNear` and ground mist, `present()` with bloom,
       exposure, shoulder, colour filter, grain, FXAA); `ShadowMap::fit`
       takes the light; `render/environment.hpp` (no GL: `SceneLook`,
       `sunDirection`, `Environment`, `Lighting`, `lightingFor`, day keys,
       sun and moon path, 8 weathers, brightness floor);
       `core/weather.hpp` (`Weather`, ids, `parseTimeOfDay`);
       `TerrainRenderer::setSun/setGroundCover/setLightTint` (slope light
       in the 3D vertex shader from per-vertex slopes, snow and wet in the
       fragment shader); `MeshRenderer::setSun` (`uDirect`);
       `render/precipitation.hpp` (instanced, wrapped in a camera box);
       `BattleFx::setWind`; `Simulation::Environment`, `hourAt`,
       `weatherChangeAt`, `setTimeOfDay`, `setWeather`, section `ENV`,
       `CommandType::SetEnvironment`; `ScenarioScript::startMinute /
       clockRate / startWeather` (`"environment"` in files); actions
       `SetTimeOfDay` / `SetWeather` with `script::Kind::TimeOfDay` /
       `Weather`; editor `drawSkySettings`; `core/debug_draw.hpp` +
       `ui/debug_view.hpp`; `App::requestScreenshot(path, false)`,
       `takingPhoto()`, `--photo`. Game: `game/src/graphics.cpp`
       (settings page, auto-detect timing, `lightingNow`,
       `prepareLighting`, console `gfx.*`, `env.*`, `debug.*`), `photo`.
       Noon-clear verified pixel-identical with the previous build. Tests:
       test_graphics.cpp, test_environment.cpp, test_debug_draw.cpp.
     - **Part 7, assets and audio (done 21 Nov):** `audio/acoustics.hpp`
       (no device: `Space` open/forest/town/valley, `spaceSound`,
       `Acoustics` grid of 4-tile cells with ground/solid/foliage,
       `classify`, `ReverbZone` with tags, `occlusion` along the line);
       mixer: `Emitter::occlusion/space`, one reverb per space with echo
       taps (open = the old hall, others skipped when idle),
       `setAcoustics`, `voiceAcoustics`, `PlayDesc::radio`;
       `audio/bank.hpp` (`SoundBank` from JSON, later files replace by
       name, `far`/`farBelow`; `EventPlayer`); `audio/voice_lines.hpp`
       (`VoiceLines` sets/cues/lines with fallback, `VoiceDirector`: one
       voice, cooldowns, priority cut-in, queue, `Subtitle`s);
       `assets/vox_file.hpp` (MagicaVoxel in/out, team colour as
       magenta); `assets/gltf.hpp` (`ModelAsset`, `Material`, .gltf/.glb
       in, .glb out, y-up/z-up, `voxelModelAsset`); `assets/skeleton.hpp`
       (`Skeleton`, `Pose`, `AnimationClip`, `sample`, `blend` with
       masks, skinning); `assets/voxel_rig.hpp` (`poseVoxels`,
       `humanoidRig` with 10 infantry clips, `assignByRegion`). Game:
       `GameAudio` on banks (`audio.json` + `banks/*.json`), voices
       (`factions` map, cues move/attack/ready/incoming/man_down/
       vehicle_lost/captured), acoustics from the map; subtitles drawn by
       `GameScene::drawSubtitles`; `Settings::voiceLines/subtitles`;
       `tools/audio/recordings.py` and `content/audio/rec/`,
       `RECORDINGS.md`. Console `audio.*`, `model.export`, `model.info`.
       Not done on purpose: soldiers still drawn from their hand-built
       frames; glTF not drawn in battle; reverb zones not in the editor.
       Tests: test_audio_part7.cpp, test_assets_part7.cpp.
     - **Part 8, networking groundwork (done 24 Nov):** `engine/net/`, in
       pioneer_core, game-agnostic: `socket.hpp` (`Address`,
       `parseAddress`, `UdpSocket`, `DatagramSocket`), `loopback.hpp`
       (`LoopbackNetwork`: latency, jitter, loss, duplicates, offline),
       `transport.hpp` (`Transport`: handshake with salts, acks with a
       32-bit field, reliable ordered pieces of 1100 bytes, unreliable,
       rate limit, timeouts, `ConnectionStats`), `session.hpp` (`Session`:
       listen or dedicated host, leader, members with data, settings,
       chat, join checks, rejoin tokens and reconnecting, app messages
       from type 32), `discovery.hpp` (beacons, `DiscoveryAnnouncer`,
       `DiscoveryBrowser`), `lockstep.hpp` (`Lockstep`, `LockstepAdapter`:
       relay turns, adaptive delay, waiting for slow players, pause,
       hashes, digest diagnosis, resync, rejoin and start by snapshot,
       leader upload to a dedicated server). Game: `net_world.hpp`
       (`encodeOrder`, `orderAllowed`, seats, `prepareOrder`, `NetWorld`,
       `loadNetRules`, `netVersion`), `net_game.hpp` (`NetGame`: host,
       join, LAN list, lobby on `SkirmishSetup`, overlay, chat, self-test),
       `GameScene::issue`, `simTick`, `netSnapshot`, `netRestore`,
       `netKey`; menus Multiplayer and Lobby; `Settings::playerName`,
       `lastServer`, `hostPort`. `server/main.cpp` = `LegionServer`.
       Console `net.*`; `--host`, `--join`, `--name`,
       `--net-selftest [dedicated]`. Tests: test_net.cpp,
       test_lockstep.cpp (a two-player Legion battle over a lossy line).
     - **Part 9, tools (done 25 Nov):** libraries `pioneer_media` (models,
       images, sound without a window: glTF, .vox, skeletons, rigs, mixer,
       decoders, banks, voice lines) and `pioneer_tools` (`engine/src/tools/`).
       `tools/validate.hpp` (`Validator`, `Check`, `Context`, `Issue`,
       `Report` with text and JSON; `addEngineChecks`: paths, json,
       references, packs, mods, sounds, audio, images, models, strings,
       scripts, fonts), `tools/cook.hpp` (`cook`: minified JSON, deterministic,
       incremental with `.cook_state.json`, `asset_index.json`, packs with
       `pack::BuildOptions::fixedTime`; `AssetIndex`, `indexOf`, `diff`),
       `tools/asset_browser_model.hpp`, `tools/model_view.hpp`
       (`OrbitCamera`, `ModelView`: clips, CPU skinning, bones),
       `tools/bank_document.hpp` (copy-on-edit into a mod's bank, undo,
       checks, save, revert); `render/model_renderer.hpp` (glTF drawn for
       the first time); `ui/tool_windows.hpp` (`AssetBrowserWindow`,
       `ModelViewerWindow`, `SoundBankWindow`, `ToolHooks`);
       `rigModelAsset` in `assets/gltf.hpp`. Game: `content_checks.cpp`
       (rules, maps, missions, campaigns), `tool_windows.cpp` (F7,
       `tools.assets`, `tools.models`, `tools.banks`, `tools.validate`, unit
       and rigged-figure model sources, `--tools-selftest`),
       `GameAudio::previewFile/previewEvent/stopPreview/bankFilesIn`; a mod
       switch reloads the sound banks. `tools/pioneer_tool/main.cpp`
       (validate, cook, checks, info, ls, deps, index, diff, pack, model,
       bank); ctest `tool_validate`, `tool_cook`, `tool_validate_cooked`;
       `pioneer_tool.exe` in the Windows package. Found and fixed: r06's MCV
       off the map (mission kit rounding). Tests: test_tools.cpp,
       test_tool_models.cpp.
     - **Review stop** (end of 9.13): the user looks over the engine before
       9.14; afterwards the engine moves to a repository of its own.
   - **9.14 Air and naval support** (added 25 Nov at the user's request;
     skirmish and missions) - **done 27 Nov** (`c394beb` sim, `20c1c31`
     screen and computer player): eight call-ins per army opened by a
     liaison post (recon, ground attack, bombing and strafing along a
     draggable line, paratroopers, supply crates, a warship's guns, a
     landing), flak pits, set pieces for scripts, Support tab, voxel planes,
     ships, landing craft and parachutes, synthesised sounds; see
     docs/ENGINE.md "call-ins". Planned as:
     - **Air call-ins, no air units** (user: "the game isnt big enough to
       afford actual planes to scale en masse"): a strike panel with charges
       and cooldowns. Strikes: bombing run (a real barrage along the pass),
       strafing run (damage along a line), rocket / dive attack on a point,
       recon flight (reveals an area for a while), supply drop (crates),
       paratroop drop (units where the parachutes land). Aircraft are drawn
       along a flight path worked out from the tick, so saves, replays and
       multiplayer stay in step; flak bursts and anti-aircraft fire can drive
       a strike off or bring a plane down (smoke trail, crash, wreck).
     - **Offshore fire support:** a destroyer or cruiser out at sea (not a
       unit to steer) whose guns can be called on the shore like artillery,
       on maps with sea within range.
     - **Landing craft as a set piece** (user: "more of a set piece rather
       than anything"): scripted craft come in from the sea, beach on sand,
       drop the ramp and land infantry and vehicles, then pull back; script
       action, editor tool, and in skirmish a landing from the sea edge as a
       call-in where the map has a coast.
     - **Where:** skirmish (a building per army unlocks and recharges the
       call-ins; offshore guns only on sea maps; the computer player uses
       them) and missions (scripts turn each call-in on or off, give
       charges, or fire them themselves).
     - The air set pieces of 7e B (flyovers, distant dogfights, shot-down
       planes) move here from Set pieces: they share the aircraft. Voxel
       aircraft per army (fighter, ground attack, bomber, transport) and
       offshore ships; no swastikas.
   - **9.15 Combat and controls** (brought forward 25 Nov at the user's
     request) - **done 27 Nov** in four parts (`0ac7450` fire orders,
     `4f7ad77` the soldier under fire, `367a62a` unit abilities, `e41a5c4`
     controls); see docs/ENGINE.md "combat and controls". Planned as:
     artillery firing at chips, attack-ground, counter-battery,
     units reacting when one of their group is hit, minefields, smoke
     shells, under-attack alert, retreat order, spotters, suppression,
     morale and prone (pinned men fire now and then), **woodland
     concealment and the RUSE-style ambush bonus** (the engine side exists
     since part 3), night and weather cutting sight (the vision rules of
     part 3 switched on where a mission or skirmish asks), idle-units
     button, a unit bar, colour-blind options, photo mode and replay
     camera (handoff 7e I-K, M, N). Engine: **unit abilities** - an order
     with a cooldown, charges or a cost (grenade, smoke, sprint, dig in,
     banzai charge ...), described as data like the script lines, drawn as
     buttons, used by the computer; the call-ins of 9.14 are the same
     machinery at army level.
   - **New armies** (added 25 Nov at the user's request: Americans, French,
     Japanese, Commonwealth). Not all as full as Germany, Russia and
     Britain (15-16 units each): each gets what makes it itself, a base,
     a computer doctrine, its look, voice set and encyclopedia, and a
     first balance against the others (the full pass is 9.20).
     - **9.16 Armies as data, and the United States** - **done 30 Nov**
       in two parts (`55ccdb7` armies as data, then the United States);
       see docs/ENGINE.md "armies as data" and MODDING.md "Armies". Both a
       Hellcat and a Jackson (user, 30 Nov). Planned as: engine first: a
       faction is data (`factions.json`: id, names, insignia, interface
       theme, colours, computer doctrine, voice set, music, soldiers' kit)
       instead of four places in the code (the faction list and its menu
       string, `ai.cpp` doctrines, `ui_style.cpp` themes, kit flags in the
       model builders); **rule inheritance** (`"base": "gbr_rifleman"`: a
       unit that differs only where it says, so armies sharing equipment
       stay short); **kit as data** for the voxel soldiers (helmet, cap,
       uniform, webbing, camouflage) and vehicle families shared between
       armies (the Sherman for the Americans, French and Commonwealth).
       Then the **United States**, full roster (~15: M1 riflemen, BAR and
       .30 cal teams, bazooka, engineers, sniper, M8, half-track, Stuart,
       Sherman 75/76, Jackson or Hellcat, Priest, Calliope, Pershing,
       Long Tom; a doctrine of firepower: artillery, call-ins, mass armour).
     - **9.17 The Commonwealth and France** - **done 30 Nov** in two parts
       (the engine pieces with the Commonwealth, then France); see
       docs/ENGINE.md "the Commonwealth and France" and MODDING.md "Combat
       keys". 13 and 14 units; flame weapons, escorts (the Kangaroo, there
       being no transports), night sight and a night doctrine; the skirmish's
       night-and-weather option fixed on the way. No voices of their own yet.
       Planned as (lighter rosters, 8-12 each).
       **Commonwealth:** on the British base by inheritance, its own men
       and kit (Canadians, Australians and New Zealanders, Indians and
       Gurkhas, South Africans): Ram and Grizzly, Kangaroo carriers, Wasp
       flamethrower carriers, Gurkha rifles; a doctrine of infantry and
       night work. **France:** the Free French in American and their own
       kit (Sherman, M10, Somua and B1 bis as veterans), Foreign Legion,
       goumiers; a doctrine of mobile columns.
     - **9.18 Japan and the Pacific** - **done 30 Nov**; see docs/ENGINE.md
       "Japan and the Pacific" and MODDING.md "Combat keys". Japan 17
       units and a spider hole, the Marines 18 units; spider holes and
       tunnels, tree snipers, lunge mines, the banzai charge (data on the
       9.15 charge), amphibious tractors as real **transports** (decided
       then: the garrison code takes a vehicle; there were none before),
       islands, atolls and beachheads, undergrowth and swamps, four Pacific
       skirmish maps, the US Army's Pacific look as a look per biome. A
       first balance with AI benches (the Marines gained the M3 75 mm GMC
       and cheaper kit after the first round). Planned as:
       **Japan** (~12): riflemen, Nambu and
       knee-mortar teams, lunge-mine and satchel men, snipers in trees,
       Ha-Go and Chi-Ha, Ho-Ni gun, Type 92 gun, naval landing forces;
       a doctrine of infiltration, night attacks and **banzai charges**
       (an ability), **spider holes and tunnels** (hidden positions that
       open fire and move men between them). **The Pacific** as a theatre:
       a jungle landscape (dense palms and undergrowth that hide men,
       swamp, coral beaches), islands and atolls in the generator, landing
       beaches for 9.14's landing craft and offshore guns, Pacific skirmish
       maps. **The Americans in the Pacific** (user, 30 Nov): a Pacific
       look for the US troops (jungle uniforms and helmet covers, chosen by
       theatre or map) and **US Marines** as their own units (riflemen,
       flamethrower and demolition men, amphibious tractors and the
       Marines' Shermans; the landings and call-ins to go with them).
   - **9.19 Sound, air formations and unit scale** - **done 30 Nov**; see
     docs/ENGINE.md "sound, air formations and unit scale". Voice sets for
     all four armies on borrowed lines, filled as soon as the recordings
     in content/audio/RECORDINGS_WANTED.md are downloaded (the workspace
     can't reach Freesound; no text-to-speech on purpose); synthesised
     sounds for the Type 92, the knee mortar and amtracs afloat; planes in
     vees spaced by their size, each at its own height, bombs still along
     the line; one scale of five metres a tile (vehicles 8 % smaller, men
     8 % bigger, trees 40 % taller, aircraft and landing craft near true
     size). Planned as (user, 30 Nov: the
     smaller changes in one milestone). **Sound additions once all the
     units are in:** voice sets for the armies still on borrowed lines
     (Commonwealth, French, Japanese, the Marines), sounds for the new
     weapons and vehicles, gaps in the existing sets; freely shippable
     only (CC0, CC BY). **Air squadrons:** planes of one call-in fly too
     close together and pile up - proper spacing and formations. **Unit
     scale:** the sizes of men, vehicles, guns and buildings against each
     other and the terrain are a bit off - one consistent scale.
   - **9.20 AI gameplay and unit balance** (user, 2 Dec: the two were one
     milestone, 9.20 and 9.21, "these two will play hand to hand" - balance
     is measured with computer-against-computer games, and every change to
     how the computer plays moves the numbers; everything after moved up
     one). **In progress, 5 Dec.** The user's brief (5 Dec, with drawings):
     no more one blob down one route and one bound wedge of infantry and
     vehicles; **attacks on several fronts at once** - a full assault on one,
     a battle of attrition with artillery on both sides on another, a raid
     on a third that can reach the base if nobody scouts it; **infantry and
     vehicles never bound together** (vehicles are faster and do most of the
     hard work, the infantry is the backbone: "decentralisation is key");
     support used realistically; **personalities** that each keep to one way
     of war (Blitz, Broad front, Raider, Defence in depth, Artillery,
     Infantry, Air power, Combined arms), picked in the skirmish lobby or at
     random weighted by army; strategies that work on every kind of map.
     Built so far: the **theatre commander** (docs/ENGINE.md "AI gameplay";
     routes found on the map as fronts, roles, task groups of one kind each,
     preparation fire and strikes before assaults, breakthroughs that push
     on or swing into a neighbour's flank, raids, a reserve, amphibious
     fronts by amtrac), personalities with production and doctrine of their
     own, a lobby choice, the bench's fronts report. Also (user, 5 Dec):
     **bridges** - a crossing is a bridge or a ford, never both side by side;
     bridges two lanes wide on the road's line, banks built up to the deck.
     **Balance**: seven rounds (docs/design/BALANCE.md: every army pair
     benched both ways round on three maps; armour 20 % faster, user 30 Nov;
     the Panzer IV, the supply drop and strafing repriced; light tanks fight
     with the armour; each army's strengths written down; a band test):
     seven armies within 0.49-0.53; Japan (0.41) turned out unable to build
     its own armour (a copied requirement) and with it, and **resolve** for
     its infantry (user, 6 Dec), stands at 0.51; the personalities balanced
     against each other. **Field camps** (user, 6 Dec, with pictures of
     Company of Heroes bases): an army abroad builds under canvas - tents,
     lorries, fuel under nets, a workshop under a fly, sandbag-and-log
     bunkers - and one at home or long settled builds in brick and concrete;
     which is data (factions.json `camp`). **Smoother models** (user, 6 Dec:
     the jagged edges): staircases of voxels are drawn as the slopes and
     diagonals they stand for. **Call-ins priced by the damage they deal**
     (strafing had returned a quarter of its price, the warship two and a
     half times; now all about 0.8-1.7); the personalities within 0.48-0.52
     of each other and the armies within 0.48-0.52 (14 rounds); the intel
     chips twice as large (user, 6 Dec). The abilities keep their cooldowns
     (they cost nothing). The
     shipped skirmish maps with road crossings were made again for the new
     bridges (user, 5 Dec), and the computer uses the spider holes' tunnels.
     Mission balance stays with the last milestone.
   - **9.21 Mission Maker foundation - done (7 Dec 2026).** Built as asked
     below, with nine templates (the eight plus an empty mission), a guided
     tour for the tutorial, checkpoints, test from any phase on any
     difficulty, the checker's problems shown in place with eight one-click
     fixes, branching campaigns on flags and packs exported as zips; the
     code-built campaigns shelved in `extras/campaign-drafts`. Guide:
     `docs/MISSION_MAKER.md`. As planned:
     **9.21 Mission Maker foundation** - **simple and intuitive first** (user,
     25 Nov: it is what the campaigns will be made with, so it comes first
     among the mission tools): a **new-mission wizard** (map, sides, the
     kind of mission, objectives) and **templates** (attack, defend, hold
     until relieved, breakthrough, escort, beach landing, raid, last
     stand); **triggers written as sentences** ("When *any of my units*
     enter *the bridge* → *phase 2 starts*") picked from lists, never
     typed; phases as columns with drag and drop; everything placed on
     the map by clicking and dragging; a **Simple / Advanced** switch
     (Advanced shows the full script set and Lua); every condition and
     action explained with an example; the checker's problems shown where
     they are with a one-click fix where there is one; test from any
     phase, checkpoints; undo everywhere and autosave; a short playable
     tutorial for the Mission Maker itself. **Campaign editor:** missions
     in order (or branching), briefings with a live preview, carried flags
     shown as links between missions, one-click pack export (handoff 7d).
   - **9.22 Battlefield and interface revamp - done (11 Dec 2026)** (user, 7 Dec:
     "the immediate change needed"; the in-game interface revamp, planned as
     9.26, merged into it, and everything after moved down one). The squealing
     "man down" cries replaced; concealment in woods removed; units seen through
     trees, roofs and hills as solid silhouettes; towed guns that unhitch and
     set up, long-range guns that hold their ground; cover from woods, rocks,
     fences, craters, wrecks and reverse slopes, and idle men stepping into it;
     the gameboard (a framed board on a war-room table, low cloud round its
     rim), 256 maps by default; ground textures at 1024 with relief; models
     re-painted (clean camouflage, weathering in patches) and damaged
     vehicles smoking; every sound a recording (planes, flak, naval guns,
     flamethrowers, SMGs, shell whistles, bullets passing, rain); a modern
     interface of floating glass panels with an objective banner, radio
     toasts and icons on the command bar. Balance round 16 after it.
   - **9.23 Cutscenes and event sequences - done (11 Dec 2026)**: scenes as
     timelines of camera, actor, effects, dialogue, screen and flow events,
     played on the simulation's ticks (saves, replays, skipping that lands in
     the right end state); intro and outro; the Mission Maker's Scenes page
     with a timeline, a live preview on the map, shots from the view, test
     from the playhead, six templates and a library.
   - **9.24 Set pieces - done (11 Dec 2026)**: civilians (towns, farms,
     refugee columns; panic and hiding; killable), prisoners and a prison
     camp, reactive-group rules, reinforcement call-ins, veterancy, the core
     force with a deployment screen, medals and the company, the campaign
     map, battle barks, the war beyond the map, sound emitters, flags over
     captured points.
   - **9.25 Sight, cover and artillery - done (11 Dec 2026)**: line of sight
     always on (buildings, wrecks, rubble, hills, smoke; woods thin it;
     garrisons see from the roof), line of fire per shot, units step out to
     get a shot; artillery as visible shells on an arc with scatter, leading,
     whistle and crater, firing at heard chips, +40 % range; the hidden-unit
     shape fixed for units in the open; the sight fan.
   - **9.26 Infantry that fight like infantry - done (11 Dec 2026)**: foot
     speed x1.5, loose uneven slots, file on roads and wedge or loose line in
     the open, cover at the end of a march, bounding overwatch, machine guns
     pinned and flanked; lorries as a look of the infantry unit (one per ten
     men, x3, never destroyed); roads quicker.
   - **9.27 Cards, unit panel and readability - done (11 Dec 2026)**: every
     unit gets a card, the unit panel with portraits (list in
     docs/PORTRAITS.md), bigger text and an interface size of 100-200 %.
   - **9.28 Towns, bases and placement - done (12 Dec 2026)**: towns laid
     out along streets with buildings at any angle, squares and places,
     farmland, paved streets with kerbs, regional styles, 96 buildings and 64
     props; bases beside roads, nothing built on roads, ground wear round
     bases; generator fixes (trees on roads, logistics points, river cliffs).
   - **9.28b Everything joins up - done (12 Dec 2026)**: fences, walls and
     hedges as self-linking lines; streets, squares, roads and bridges
     joined seamlessly with automatic kerbs; natural edges; winter yards;
     skirmish maps regenerated.
   - **9.29 Assets: the big expansion** (done 0.9.19: damage looks, fine fortifications, 30 props, vehicle settings and wrecks, railways and trains, bridge designs, prisoner camp, building colours),
     **9.30 Fortifications and base building at any angle** (the user's
     playtest notes of 11 Dec), (campaign finalisation when the user's packs
     arrive), **9.31 Big scenarios**.
   - **9.32 Tuning and debugging** – always last: playtest, missions'
     difficulty, performance, bugs, documentation, unit balance checked
     again (artillery ranges, infantry and lorry speeds).
   - Not planned: air units and controllable warships (25 Nov: call-ins and
     set pieces instead). Later: packaging and 1.0.
   - **Other platforms** (user, 7 Dec: "later in the build"). **Linux and
     Mac** with packaging, after tuning: Linux already builds and runs (CI
     to build and package the game, an AppImage or tarball); the Mac needs a
     CI runner, an app bundle, Retina and Cmd keys, Apple signing and
     notarisation, and one day Metal if Apple drops OpenGL (ANGLE over the
     OpenGL ES path the shaders already have). **Tablets, then phones**,
     after 1.0: SDL3 and the GLES 3.0 shader path are there; the work is a
     touch control scheme, a small-screen interface, memory (the game peaks
     near 2.2 GB, the atlas alone 256 MB: phones need under 1 GB), heat and
     speed on mobile graphics, and the Android and iOS projects and stores;
     the editor and creation tools stay on the desktop.

## Playtest backlog (31 Oct 2026, after Milestones 6–7)

Taken on in 0.7.5 (hard to undo): key layout and rebinding, supply points,
unit organisation, garrisons, infantry against armour, fog chips, editor
palette headings, placement grid, the quick fixes.

Taken on in 0.7.6 (the Blitzkrieg art pack was dropped from the plans on 7 Nov 2026; the importer stays in the code but nothing more is done with it): the Blitzkrieg art pack (personal use), the sidebar
redesign, the encyclopedia, the Script tab, the art pass (palette, colour
grading and vignette, long tracers, trenches over slopes, lasting corpses and
wrecks) and more content (MG nests, howitzer emplacements, six village
buildings, five kinds of map decoration). Buildings per climate come with the
art pack's winter and desert variants.

## Playtest backlog (1 Nov 2026, after 0.7.6)

Taken on in 0.7.7: trench garrisons (three men a piece, held until
evacuated); every unit selectable on its own, the whole unit through its
card; combined tank-and-infantry units and vehicle units named by role;
bigger cards with enemy cards (toggle); starting positions on opposite sides;
grid painting and civilian buildings as props in the editor; sandbag, wire
and fence lines that join up, a smooth pillbox and hedgehog tank traps;
fenced supply compounds; three more civilian buildings; bases laid out as
military posts; computer doctrines per side with raids, regrouping,
expansion and field works; faction colours for the interface.

Still open: building designs per climate for the built-in voxel art; balance
between the doctrines (in AI-against-AI games on hard the Soviets now edge
it); the computer fortifying its expansions as well as its main base.

## Sound and music (decided 7 Nov 2026)

- Immersion and grandness first. Sound follows the camera: what is in view is
  heard in full; further away it fades, loses its high end and gets wetter,
  so a fight across the map is a distant rumble rather than a quiet crackle.
  Zooming out lifts the ear. Big guns carry further than rifles (each sound's
  `range` in `content/audio/audio.json`).
- When the fighting is away from the camera, a far-off front (guns over the
  hills) fades in under the ambience in proportion to how much is going on.
- Music follows the fighting near the camera: calm pieces with silences
  between them, battle music when it flares up, back to calm after a lull of
  about twenty seconds; the menu theme, a victory fanfare and a lament.
- All sound is presentation only, never in the simulation, so it can't break
  determinism. Effects are synthesised (CC0); the music is composed in
  `tools/audio/music.py` and played by the FluidR3 GM soundfont (MIT).
