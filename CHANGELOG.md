# Changelog

## 0.9.19 (Milestone 9.29: assets, the big expansion)

- **Every building is knocked about in four looks**: intact, damaged (windows blown in, shell holes, tiles off the
  roof, scorching), badly damaged (the roof fallen in with charred rafters across the gap, walls breached, a corner
  down, rubble inside) and a **ruin** (walls a storey high at most, ragged along the top, the inside a heap of
  rubble and burnt timber). Every civilian building, base building, bunker and bridge piece has them, made from its
  own model (hollowed into rooms with floors behind the walls, then broken), so any new building gets them too.
  - The states are rules, not only looks: a damaged building (below 70 % of its health) holds three quarters of
    its men, a badly damaged one (below 35 %) half - **the rest get out** as it crosses the line - and walls with
    holes in them shelter the men inside less. A building that falls **leaves its ruin standing** where it was
    (saved with the battle); men take cover in its rubble; building on the spot clears it away.
  - Bridges lose their railings and the edges of their deck, then their span (the piers stay).
  - The classic 2D view darkens damaged buildings and lays their rubble where they fell.
- **Fortifications in fine voxels**: the anti-tank gun pit, the howitzer emplacement, the MG nest and the flak
  position remodelled at twice the detail: rings of sandbags laid in courses, timber revetting, spoil heaped
  outside, camouflage nets on poles, ammunition, shells and spent cases; the guns on real carriages and mounts
  (split trails, spoked wheels, shields, recoil sleeves, muzzle brakes) with their crews. **Trenches stand up in
  3D** with earth parapets, revetting boards and duckboards; the bunker's dome is turfed over.
- **Thirty new props**: cars (one burnt out), vans, lorries, buses, a tram, motorbikes and horse carts of the
  period; heaps of rubble, shell craters and burnt trees; woodpiles, wells with roofs, gateways and roadside
  shrines; an army's stores - fuel drums, ammunition crates, tents, a field kitchen, a radio post, an aid station,
  supply dumps, Czech hedgehogs, road blocks, military signs, sandbag piles, abandoned guns; and four more lines to
  draw: **dragon's teeth, wire fences, concertina wire and wattle hurdles**. All give cover; **buses, lorries, vans,
  tents and heaps of rubble hide what stands behind them**. Towns park cars, vans and the odd bus at the kerb,
  villages a horse and cart; the east gets roadside crosses; cities heaps of rubble, burnt-out cars, craters and
  stranded trams. (Towns a seed made before are unchanged under the new things.)
- **Military vehicles have a setting** in the Mission Maker's inspector: **owned** by their side, **capturable**
  (abandoned, no crew: it neither fires nor is fired at, and the first side whose infantry walk up to it - with no
  enemy infantry as close - takes it and it fights for them), or **scenery** (abandoned or burnt out, laid with the
  Props tool or made from a unit; nobody can use it; it gives cover like a wreck).
- **Every vehicle of every army burns out properly**: the wrecks a battle leaves are now burnt-out models (rust and
  soot, glass, tyres and canvas gone, holes punched through, the turret knocked askew) instead of darkened copies.
- **Railways and trains.** Lines run across about two random maps in five, round the towns and the bases, over
  rivers on girder spans, the ground graded under them: track laid along them in pieces (smooth through curves),
  ballast, level crossings, buffer stops. The Map page lays them by dragging and Erase cuts them; nothing is built
  on a railway. **Trains** run on them: goods, supply, armoured, evacuation and flak trains, their cars real units
  (locomotive, tender, goods and flat wagons, tank wagons, coaches, an armoured wagon with a turret, a flak wagon)
  that fight, burn and leave wrecks. A train gathers way, runs to the buffers or off the map, rolls to a stop with
  its engine gone and **derails** if a car is destroyed at speed. New script actions **Send a train** and **Stop a
  train**; the cars carry the train's name, so the named-unit conditions follow it.
- **Bridges of five more designs**: steel girders on concrete piers, a pontoon bridge on boats, a Bailey bridge,
  and two **high viaducts** (stone arches, steel) whose deck stands well above the water.
- **A prisoner camp**: long huts, a guard tower with a searchlight, the gate and guardhouse, the cookhouse.
- **Building colours**: civilian buildings take a light colour wash (cream, ochre, rose, blue-grey, sage, smoke
  grey), picked from where they stand unless the Mission Maker picks one, so a street of the same house reads as
  many.
- The art no longer has to fit one 8192 x 8192 texture: it is packed into **pages**, the biggest sprites spilling
  onto a second when the first is full. Knocked-about looks and wrecks are made only when first drawn (start-up
  doesn't pay for them).
- For testers: console `batter <percent> [radius] [x y]` knocks buildings (or the selection) down to that much of
  their health; `--damage-demo` and `--rail-demo` show the new looks.

## 0.9.18 (Milestone 9.28b: everything joins up)

- **Fences, walls and hedges link up by themselves.** They are laid as lines now, not as loose one-tile pieces:
  every piece is stretched to fit, so a run has no gaps, corners meet and close, free ends and gates get a post
  (stone piers for walls and railings). A new fence ending near another one joins it: onto its corner, or onto
  its side; one laid along an existing fence is left out (two yards side by side share one fence), and runs of
  the same kind meeting end to end become one. Gates sit in the run. In the editor (Terrain tab, Props), a fence,
  wall, hedge, railing or vine row is **drawn by dragging** from one point to another and links up the same way;
  the eraser cuts the line and leaves the rest whole. A building placed in a battle cuts the fence across its
  plot.
- **Streets, roads and squares join seamlessly.** Pavements lie under the carriageways, so where streets meet the
  side street runs into the main one and cuts the pavement; a street running on as a country road ends square
  and the road's tar widens to meet it; roads meet a town square instead of crossing it. **Kerbs are drawn
  automatically** wherever a pavement meets a carriageway: along streets, round corners, across the mouths of
  side streets. The old blurred grey road band no longer shows under or beside the drawn roads.
- **Bridges are seamless.** The road runs onto each bridge along the bridge's own line and its surface meets the
  deck's end edge to edge, widened to the deck; no ditches running into the embankments; no heap of rock beside
  the abutments.
- **Natural ground has natural edges**: yards, tracks, lawns, gardens and fields fade out raggedly instead of
  ending in ruled lines. **Under snow**, yards, lawns and gardens lie white like the snow round them, ploughland
  and crops show as ridges, trodden ground and tracks as packed snow with earth showing through.
- Lanes no house was built on are left out. The ground units move on as road is now exactly the drawn roads.
- **The 16 skirmish maps are made again** with all of this (and without the old ring-shaped hamlets).
- Fixes found by the Windows build: props laid just past the map's edge (a roadside poplar, a town sign, urban
  debris) are dropped, and the fence trimming no longer reads past its grid there.

## 0.9.17 (Milestone 9.28: towns, bases and placement)

- **Towns rebuilt from the street up.** Settlements are now laid out the way real ones grow: a main street where
  the road runs through, side streets off it, back lanes behind. Houses face their street and follow it, whatever
  its angle - **buildings now stand at any angle**, turned to diagonal and curving roads, not only square to the
  map. Terraces stand wall to wall in the middle, detached houses with front gardens further out, farms on the
  edge. Back yards and gardens have fences, hedges, washing lines, sheds, hen coops and vegetable patches.
- **A town square** where the main roads cross (moved off the bridge when the crossing is at the river), with a
  fountain or a statue, lamps, benches, market stalls, and the town hall and the church facing it.
- **Places, not just houses**: a church with its graveyard and wall, a school with its playing field, a park, a
  cemetery, allotments, a sports ground with a stand, a railway station with goods shed and signal box, a hospital
  or orphanage in its grounds, a manor with its drive, avenue, stables and orchard, a works with its yard, a mill
  on the river with its wheel, police station, post office, inn, cafés with tables out front, and shops: bakery,
  butcher, chemist, barber, cobbler, garage with petrol pumps.
- **Farmland**: ploughed fields and crops with their furrows, stubble, pasture, orchards, vineyards, olive groves
  and plantations, behind hedges, stone walls or fences with gates; farmsteads with barns, silos, haystacks,
  tractors, ploughs, carts and hay wagons.
- **Roads**: cobbled or paved town streets with **pavements and kerbs**; gravel and asphalt main roads; dirt
  tracks with wheel ruts; ditches, telegraph poles, poplars and hedgerows along the country roads; signposts and
  wayside shrines at junctions.
- **160 new town pieces**: 96 buildings (terraced, narrow and town houses, shops, cottages, farmhouses, public
  buildings, churches and chapels, school, hospital, industry, farm buildings, park pavilions and ruins) and 64
  props (lamps, benches, fountains, statues, stalls, fences, walls, hedges, gravestones, farm machinery, fruit trees,
  poplars, cypresses and more). Every building can be held by infantry.
- **Regional styles**: west European (plaster, brick, half-timber, slate), east European (wood, onion domes,
  plank fences; also on the steppe), timber country in the snowy forests (log houses), the south on desert maps
  (whitewash and mud brick, courtyard houses, souks, olive presses, no lawns) and the tropics (stilts and thatch,
  plantations), and the city on urban maps.
- **The ground is drawn**: cobbles, flagstones, asphalt, gravel, kerbs, chalk lines, furrowed fields, crops,
  mown grass and gardens are painted onto the terrain, in both views.
- **Bases beside the road.** Skirmish bases are set on open, level land next to a road, never on it, and nothing
  can be built on a road. **The ground round a base wears** as it stands: trodden mud (slush in the snow)
  spreading round the buildings, footpaths between them, tyre ruts to the vehicle buildings.
- **Generator fixes**: no trees on roads; logistics compounds beside a road, never across one or at a river
  crossing; no more river cliffs (banks are graded down to the water, and the ground levelled under a village
  eases into the hillside instead of ending in a wall); the market town no longer goes missing when its roads
  cross at the river.
- The generator's town statistics switch is now `PIONEER_DEBUG_TOWN=1` (was `LEGION_DEBUG_TOWN`).
- The shipped skirmish maps are unchanged; their towns are the old ones until they are generated again.

## 0.9.16 (Milestone 9.27: cards, unit panel and readability)

- **Every unit has a card.** Cards used to float only over bound units (fireteams, platoons, battle groups), so
  anything the computer had not bound - a lone tank, a gun, a sniper, a small detachment - had none. Now units in
  no bound unit get a card too: one per kind and side for those standing together. Clicking it selects them.
- **The unit panel is bigger and clearer**, and has room for a **portrait**: until real art is drawn it shows the
  unit's own model lit on a dark backdrop; a PNG at `content/art/portraits/<unit id>.png` (256 x 320) takes its
  place. `docs/PORTRAITS.md` lists every portrait wanted: unit id, name, army, kind and file. The panel's lines:
  name, kind and its unit; health as a thick bar with the numbers on it; stance and cover; riding or on foot;
  pinned, prone or under fire; experience; every weapon with its reach.
- **Bigger text everywhere** (17 px at 100 %, was 15), and the **interface size** setting now runs from 100 to
  200 %. The battle panels (supplies, minimap, production, selection, command bar) grow with the text instead of
  clipping it. Text on the battlefield (cards, labels, garrison counts, mission markers) has a dark shadow under it.

## 0.9.15 (Milestone 9.26: infantry that fight like infantry)

- **Men on foot are half as fast again.**
- **No more drill-square lines.** Men keep three to six metres apart, each a little off his mark. A body of men
  left in the plain block shape picks its own: a **file along a road**, a **wedge** (a squad) or a **loose line**
  (more) across the open. A shape you choose is kept. At the end of a march each man takes the nearest cover by
  his place: a wall, a crater, a wreck, the edge of a wood.
- **Fire and movement.** On contact men close in from cover to cover. When the fight drags on they press forward
  by **bounding overwatch**: one team lies where it is and keeps the enemy's heads down while the other runs to
  the next cover, then they swap, every four seconds.
- **Machine guns.** Squads don't walk into one: with a neighbour at the same gun, one squad pins it while the
  other works round its flank; on its own a squad goes round itself.
- **Lorries.** Lorries are how infantry look on a long march, not units: men sent twenty tiles or more with no
  enemy near climb aboard (one lorry for every ten men, the army's own: Opel Blitz, ZIS-5, Bedford, GMC, Isuzu,
  Laffly...), go about **three times as fast**, quicker still on roads, and get down near the enemy, when shot at,
  after a recent fight or near the end of the march. A lorry is never bought and never destroyed on its own: hits
  hurt the men as usual and put them on their feet at once. Riding men don't fire. The new **Lorries / On foot**
  order (U) keeps a unit walking or lets it ride again. The computer's infantry ride the same way.
- **Roads are quicker** than the open field: wheels 130 %, men and tracks 110 % (fords and slopes still slow them).
  Route finding prefers them.

## 0.9.14 (Milestone 9.25: sight, cover and artillery)

- **Line of sight, always.** Houses, halls, churches, bunkers, wrecks, rubble, hills and smoke hide what lies behind
  them; woods thin sight as it passes through them (each wooded tile costs a tile of reach). An enemy behind a
  building is a chip, not a man. Men holding a building see from its roof, so a church tower looks over the
  village; high ground sees over low. (The skirmish option "Hills hide" is gone: it is always so. The console's
  `sim.vision los 0` turns it off for testing.)
- **Line of fire.** A unit only shoots what it has a clear line to: not through a house, a hulk, a heap of rubble,
  smoke or more than two tiles of wood. Told to attack something it can't hit from where it stands, it steps to a
  spot with a clear shot nearby, or closes in.
- **Artillery fires real shells.** Howitzers, mortars, self-propelled guns, gun pits and rocket artillery fire on an
  arc: the shell is drawn in flight (rockets with a smoke trail), slow enough to follow, longer the farther it
  goes. It lands at the aimed point with scatter and hits everything in the blast - friend, foe, buildings - not
  a chosen man; a target that moves off in time is missed, so gunners lead a moving target. A whistle comes before
  it lands, and a crater after. Guns on an arc need no line of fire, only someone of their side to see the target;
  failing that they fire at where they hear it (its chip, within twice the sight of one of their units), wider.
  They won't drop a shell where their own men stand. **Ranges up 40 %** for these guns.
- **Buildings knocked down leave rubble**: cover for men, and it hides a little.
- **The see-through shape of hidden units** showed on units standing in the open (seen on the M7 Priest; all units
  had it): it showed parts of a model hidden by the model itself. Now the shape shows only where a building, a tree,
  a hill or another object hides the unit.
- New setting **Sight from the cursor**: with units selected, the ground they would see from the spot under the
  mouse is lit faintly and what would be hidden from them is shaded.
- Data: `"sightHeight"` (tiles) on structures; `"arc": true` on weapons. See MODDING.md.
- `--sight-demo`: a house hiding a squad, an M7 Priest shelling a point far off, a rocket truck's trails, the sight fan.

## 0.9.13 (Milestone 9.24: set pieces)

- **Civilians.** A mission can have people living in it: townsfolk and farm
  people walk about their area and, when shells land or bullets fly near
  them, run for the nearest house and vanish into it (out again after a quiet
  minute); a **refugee column** walks a road off the map. Nobody aims at
  civilians and no condition counts them as anyone's force, but stray fire
  kills them: the counters `civilians_killed`, `civilians_hidden` and
  `civilians_evacuated` let a mission fail when too many die or reward
  getting a column out. New figures: a man in a jacket and cap, a woman in a
  dress and headscarf.
- **Prisoners.** Men who surrender put their hands up and fight no more;
  nobody shoots them. The nearest enemy is their captor: they follow his men
  about, and into the mission's **prison camp** when brought near it. Their
  own side frees them by coming close with no guard about. A white flag shows
  over them. Counters `prisoners`, `prisoners_in_camp`, `prisoners_freed`;
  the condition **Prisoners held**.
- **Reactive groups.** New lines: **Group lost** (a named group has lost so
  many percent of its men) and the actions **Surrender**, **Withdraw** (a
  fighting withdrawal to another area, holding there), **Rout**, **Demolish
  bridges** and **Call reinforcements**. The Mission Maker's new **Set
  pieces** page builds rules in one go: "when *Outpost* has lost half its
  men, it withdraws to *Main line*" - or surrenders, breaks, counter-attacks,
  calls a wave, blows the bridge - written as a trigger on the Story page.
- **Reinforcement call-ins.** Missions can give the player call-ins from a
  map edge: units, a cost in supplies, a wait between calls, how many times;
  a panel in the game calls them in.
- **Veterancy** (missions that switch it on): kills give experience;
  regular, veteran and elite men (gold chevrons) fire a little faster and
  take a little less damage. Skirmish is unchanged.
- **The core force.** A campaign's own men carry over from mission to
  mission. A mission with core slots opens with a **deployment screen**: pick
  who goes in (the wounded sit out); they arrive in the mission's core areas.
  After a win the survivors keep their experience, the badly hurt sit out the
  next mission, the dead are gone, the mission's own survivors can join, and
  **medals** are given out (Wound Badge, Gallantry Star, Valour Cross,
  Steadfast Ribbon, Campaign Bar), all listed in the debrief. The campaign
  page has **Your company** (rename your men, pick the company's emblem) and
  the **campaign map** (the missions where they happened, the course of the
  war, the next push, the company).
- **Ambience.** **Battle barks** over your men ("Contact!", "Man down!",
  "Fall back!", "They're giving up!"; Options > Interface to switch off);
  **the war beyond the map** (gun flashes on the horizon, smoke columns, a
  distant rumble; distant or a great battle); **sound emitters** (a sound now
  and again in an area: bells, a river, dogs); **flags over captured
  logistics points** in their side's colour.
- `--maker-setpieces` / `--maker-setpieces-test` dress the demo mission with
  set pieces; the Mission Maker self-test tests one. 6 new tests.

## 0.9.12 (Milestone 9.23: cutscenes and event sequences)

- **Scenes play in the game.** A mission can hold scenes: timelines of events
  on six tracks - the **camera** (cut, pan, dolly along a path, orbit, crane,
  zoom, follow a unit, shake), **actors** (named units spawn, move, turn,
  stop, go prone, get in and out, fire, are hurt, die, blow up, surrender, go
  into buildings and come out), **effects** (explosions for the look or for
  real, barrages, smoke, fire, collapsing buildings, blown bridges, planes
  overhead, flares, gun flashes), **dialogue** (radio, subtitles, voice
  lines, sounds, music, ambience), the **screen** (fades, chapter cards,
  captions, arrows, lines and rings drawn on the map, objectives, letterbox)
  and **flow** (wait, wait until something is true, branch, do something
  else - a trigger, a phase, another scene, Lua, a flag, victory - end).
- A **cutscene** takes the camera: letterbox, no orders, nothing over the
  battlefield but the scene; **Space or Enter skips** it, and whatever was
  still to happen in the world happens at once (units are put where they were
  going). A scene that isn't a cutscene plays out while you go on playing - a
  counter-attack, a convoy, a radio exchange - and may ask for the bars
  without taking the controls. After a cutscene the view eases back to your
  own angle and distance.
- An **intro** plays as the mission begins and an **outro** on victory,
  before the debrief. Any scene can be played by the new **Play scene**
  action (from a trigger, a phase's start or a goal), stopped or skipped by
  **Stop scene**, and waited on with **Scene playing** / **Scene played**.
- Scenes run on the simulation's ticks: saves, replays and multiplayer see
  the same scene, and a game loaded in the middle of one carries on with the
  camera and titles where they were. The units a scene orders about are its
  actors: you can't order them and the computer leaves them alone until it
  ends (they go back afterwards, unless the scene keeps them).
- **The Mission Maker's Scenes page.** The list of scenes, when each plays,
  whether it is a cutscene; every event's fields with their help; the
  **timeline** along the bottom (drag events, stretch them, double-click a
  track to add one, Delete to remove); **drag the playhead or press Play to
  see the scene on the map** exactly as the game will show it; **Shot here**
  turns the view you framed into a camera cut; **Test from here** plays it
  for real from the playhead. Six templates (establishing flyover, column
  arrives, bridge blown, ambush, surrender, artillery preparation) and a
  **library** of your own scenes (kept in the open pack, so they travel with
  it). The checker knows scenes: areas, paths, unit types, triggers and
  scenes they name that don't exist, moves that go nowhere, waits that never
  give up.
- The script reference (docs/SCRIPT_REFERENCE.md) describes every kind of
  event and field. `--maker-scene TEMPLATE[@TENTHS]` and
  `--maker-scene-test` make a scene in the demo mission for screenshots; the
  Mission Maker self-test previews, plays and skips one.

## 0.9.11 (Milestone 9.22: battlefield and interface revamp - in progress)

- **Part 1 - quick fixes.** The cry when one of your men falls was a 4-second
  clip of five grunts back to back, heard as one long squeal over and over
  (Germany, the Soviet Union and Japan used it); it is now five single cries,
  one at a time, at most one every four seconds. **Concealment in woods is
  gone**: men among the trees are seen like anyone else in sight (the skirmish
  option and `sim.vision woodland` are removed; old files asking for it are
  read and ignored). Japan's tree snipers and spider holes still hide.
- **Part 2 - seeing your units.** Where trees, a roof or a hill hide a unit,
  its shape shows through as a solid shape in its side's colour: your own
  always, enemies only while you see them. Options > Interface: "Units behind
  trees and buildings" sets how strong (0 turns it off). `--cover-demo` puts
  units in the thickest wood of a map for a look.
- **Part 3 - towed guns and artillery.** The Long Tom and Japan's Type 92
  stop, unhitch and set up before they fire (a few seconds; their tractor
  parks behind the spread trails, the crew at the gun) and pack up again
  before they move. **Long-range guns hold their ground**: every gun that
  reaches 20 tiles or more starts on Hold and never drives off after what
  shoots it; the computer keeps its batteries where they are and moves them
  only when the enemy is out of reach, too close, or unknown.
- **Part 4 - using cover.** The ground gives cover now: 25 % deep in a wood,
  35 % at its edge, rocks 35 %, logs and crates 30 %, rubble 25 %, fences
  and undergrowth 20 %, hay, bushes and stumps a little. Vehicles get half of
  it, hull-down. **Idle units in a fight take cover**: shot at, pinned or with
  an enemy in reach, men in the open run a few paces to the best spot within
  three tiles (spreading over several rather than crowding one), vehicles
  within two. Units on Hold, guns, flamethrowers, scouts and men inside stay
  where they are.
- **Part 5 - maps.** **The gameboard**: past the edge of the map, the map is
  a model on a war-room table - a walnut frame with a brass line at the
  height of its edge, a thick wooden side down to a dark table with a faint
  chart grid, fading into the room (Options > Graphics, "Gameboard"; off, the
  ground carries on as before). **Bigger maps**: skirmishes, the Mission
  Maker's wizard and the editor start at 256 x 256 (128 is "small"; 384 is
  new); the 16 skirmish maps are remade at 256 (the islands 192). **Less
  clutter**: woods with room between the trees and far fewer lone trees (a
  256 map now holds about as many props as a 128 jungle did), trees drawn a
  size smaller.
- **Part 6 - ground textures.** Remade at 1024 (twice the detail) with
  relief: every layer has a height field and is lit from the upper left, so
  stones, ruts and clods stand up. Grass is drawn blade by blade, with clover
  and a few wild flowers; dirt has pebbles and dried cracks; roads have two
  worn ruts and a grassy crown; mud is churned with standing water; rock has
  facets, moss and lichen; snow lies in drifts. The ground mixes each texture
  with a larger, turned copy of itself, so the repeat no longer shows.
- **Part 7 - unit models, first pass (shading).** Every voxel model (units,
  buildings, props) is lit with more care: a fine bevel on each voxel's edges
  (fading out when zoomed far out; not on leaves, where it made canopies look
  tiled), a sun highlight on steel, tracks, glass and lamps, and a cool rim
  light that stands units off the ground. Options can turn it off
  (`MeshRenderer::setPolish`). Polishing the models themselves, army by army,
  is still to come. The new sand texture's ripples were too long and read as
  smearing; they are shorter and softer now, with fine grains.
- **Part 7b - models.** Every vehicle's paint is redone: camouflage in broad,
  clean-edged patches, plain paint fading in large soft patches, dust in
  drifts on the top faces, mud in tongues up the running gear and only the
  odd chipped edge (until now each voxel was weathered on its own, and every
  hull read as confetti at game zoom). Concrete, brick and plaster weather in
  rain streaks and stains instead of single dark and light voxels. **Damaged
  vehicles smoke**: below half strength a thin smoke rises from the engine
  deck, thicker as they get worse (enemies only while seen). Model sheets for
  checking models: run with `PIONEER_DUMP_VOXELS=<folder>` and
  `tools/art/model_sheet.py`.
- **Craters, wrecks and reverse slopes as cover.** Heavy high explosive
  (artillery, bombs, the big guns' HE) leaves a crater that gives 25 % cover
  for the rest of the battle; a knocked-out vehicle's hulk gives 30 % while
  its wreck stands (8 minutes). A man or vehicle just behind a fold in the
  ground from the shooter takes 30 % less from direct fire (a reverse slope).
  Craters and wrecks are kept in saves and replays. **Low cloud drifts round
  the gameboard's rim**, over the table just outside the frame.
- **Balance round 16** (after craters, wrecks and reverse slopes, 168
  games): Marine rifleman 9 → 8, Marine Sherman 800 → 760; Japanese MG team
  38 → 35, Chi-Ha 620 → 590; Katyusha 1200 → 1260, American artillery 1150 →
  1210; Somua 650 → 680, French MG team 38 → 40. All eight armies 0.489-0.513.
- **Part 8 - sounds.** Everything that was still synthesised is now a real
  recording: the call-ins' fighters and bombers flying over (a Bf 109, a P-47,
  an Fw 190, a Lancaster, a B-24), falling bombs, flak, naval guns, the
  flamethrowers, Japan's Type 92 (a Maxim and other slow heavy guns), the knee
  mortar and the amtrac in the water. **New sounds:** submachine guns have
  their own (a PPSh, an MP40, an MP38; the Owen and the Type 100 use it); a
  shell from far off **whistles down just before it lands** near the camera;
  rounds that miss close by **crack and whizz past** now and then; **rain**
  falls in rainy battles and a **storm** rumbles with thunder. New engine
  loops (a Sherman with a T-26's tracks, an old army truck), four more engine
  revs, and a new far-off battle under the fighting away from the camera. The
  interface sounds are Kenney's Interface Sounds. All recordings are CC0 or
  CC BY, credited in `content/audio/RECORDINGS.md`; made by
  `tools/audio/recordings_922.py`.
- **Part 9 - the interface, first new iteration.** The sidebar is gone: the
  battlefield has the whole screen, with floating dark-glass panels - supplies
  and power top right with the minimap under them, production down the right
  in a grid of cards (three to a row), a two-row command bar along the bottom
  (stance and formation; special orders and abilities), and a selection panel
  bottom left: one unit in full (picture, health, experience, stance, cover,
  whether a gun is set up) or a card per kind with counts and health (click a
  card to keep just those). The control groups sit above it. New font:
  Barlow Semi Condensed. The whole interface - menus, buttons, tabs, windows -
  is restyled to match: slate glass, thin light edges, the army's colour as
  the accent.

## 0.9.10 (Milestone 9.21: the Mission Maker)

- **Interface, second iteration.** **Objective banner**: the open objective
  and the battle clock in a glass banner at the top centre (the whole list,
  done and failed included, when the mouse is over it); mission clocks and
  hints sit below it. **Radio toasts**: mission messages slide in as cards
  with a radio set down the left side, four at most. **Icons on the command
  bar** for every stance, formation and order (icons alone, with the name as
  a tooltip, when the bar is narrow). **Encyclopedia**: an army list instead
  of ten cramped tabs, a bigger window and a bigger picture; the armour
  names were one class off ("Soft" was missing: a Churchill read as
  "Structure"), and so were the columns of the weapons table. **Editor
  (F2)**: the selection panel, unit bar and command bar move right of the
  editor's panel instead of showing through it.
- **The Mission Maker** (main menu): the editor laid out for making missions,
  with no game sidebar - a top bar, a mission panel down the left (Mission,
  Map, Places, Story, Goals, Waves, Campaign) and the phase board along the
  bottom. **Simple / Advanced**: the everyday pieces, or every line there is
  and the mission's Lua script. Guide: `docs/MISSION_MAKER.md`.
- **New-mission wizard and templates**: the kind of mission, the map (new or
  existing), the sides, a name. Attack, defend, hold until relieved,
  breakthrough, escort, beach landing, raid, last stand (or empty) build the
  places, phases, goals, waves, triggers and both forces, for any army.
- **Triggers as sentences**: "When *Germany* has at least *3 units* in *the
  Bridge*: *phase 2* begins". The gold words are picked from lists; nothing is
  typed but the words players read.
- **Phases as columns**: goals and triggers as cards, dragged between phases;
  each phase's start and opening actions edited in place.
- **Places by click and drag**: areas drawn, moved and resized on the map;
  paths drawn point by point. **Waves** with easy / normal / hard counts side
  by side.
- **Test** from the start or any phase, on any difficulty; F2 comes back
  exactly as you left it. **Undo everywhere** (the script too, and across
  tests); **autosave**.
- **The checker** shows problems where they are and fixes the common ones in
  one click.
- **Checkpoints**: after a defeat, restart from the start of the latest phase.
- **Difficulty done once**: new missions make easy and hard by numbers of
  units; enemy computers no longer also step up on hard unless the mission
  asks for it.
- **Campaign editor**: missions in order or branching on campaign flags,
  briefings with a live preview, the flags carried between missions drawn
  as links, checks before sending, one-click pack export (a zip) and import.
- **A guided tour** (Help → Take the tour): a small mission made step by step.
- The three campaigns of 9.10-9.12 are **shelved** in `extras/campaign-drafts`
  (a mod, not shipped); campaigns now come as packs.
- Mission kit: river banks and ford approaches graded up to the land.

## 0.9.9 (Milestone 9.20: AI gameplay and unit balance)

- **Field camps** (user, 6 Dec, with pictures of Company of Heroes bases: "it
  kinda doesnt fit the theme of armies in foreign fronts"). An army fighting
  far from home now builds under canvas: a command post of wall tents with
  its marking on the roof and a radio lorry under a camouflage net, billets
  of squad tents, a fuel dump of drums and cans in sandbagged bays under
  nets with a tanker at the pump, a supply dump of crates under tarpaulins,
  a field workshop - a canvas fly over a tank and an A-frame hoist lifting
  its engine - a generator behind a blast wall, a field post office, and
  bunkers of sandbags and logs. At home, or where it has held the land for
  years, it builds in brick and concrete as before. The Americans, the
  Marines and the Commonwealth camp everywhere; Britain everywhere but the
  desert; Germany in the desert (sand-coloured canvas, the Afrika Korps); the
  Soviet Union and France only far from home; Japan, long garrisoned in China
  and on the islands, builds. Data: `camp` and the look's `tent` colour in
  `factions.json`. Built to scale beside the men and lorries (a man nine
  voxels, a lorry 28, at 24 voxels a tile); `--base-demo` shows a base.
- **Smoother models** (user, 6 Dec: "the jagged edges"): in the 3D view a
  staircase of voxels is drawn as the slope it stands for - pitched and
  hipped roofs, tent canvas, sloped armour, rounded turrets, cliffs and tree
  crowns - and a staircase in plan as a diagonal (drums, towers, round pits).
  Boxes keep their square edges; nothing opens up (tested as closed surfaces).
- The watchtower is about eleven metres high (it stood nearly seventeen).
- **Personalities, round 3**: the Raider builds fewer fast raiders and more
  armour, Defence in depth fewer infantry and guns: all eight personalities
  within 0.48-0.52 against each other (from 0.44-0.56).
- **Call-ins priced by what they do** (measured by the damage each deals for
  its cost): strafing runs were nearly worthless (a quarter of their price;
  the American machine guns almost nothing) - now more rounds over a wider
  spread with a warhead of their own that tears into men and light vehicles,
  for 400; the Il-2 strafes with its cannon; the Stuka drops two bombs; the
  warship, which earned two and a half times its price, costs 1100 and fires
  fewer shells; aircraft rockets a little lighter. Every call-in now returns
  between about 0.8 and 1.7 times its price.
- **Balance rounds 13-14** (after the call-ins): the German grenadier 9 (10),
  the Marines' .30 cal team 36 (40) and BAR team 32 (35): all eight armies
  within 0.48-0.52.
- **Chips stand out** (user, 6 Dec: "right now its hard to notice them"): the
  counters for unseen enemy forces are about twice as large, bold-edged, with
  a large question mark on a force not yet made out and larger labels, and
  they no longer shrink in the distance.
- The bench names what killed each side's losses (`LOSTTO`: worth by weapon -
  every death now carries the weapon of the killing blow), the worth of
  health each weapon took (`HITBY`) and the support powers each side called
  in (`CALLED`).
- **Balance round 10** (all pairs again with Japan whole): seven armies at
  0.49-0.52; the Marines, who had won their points from the broken Japan,
  fell to 0.46 - now 0.48 with **resolve** for their infantry (30), a
  cheaper rifleman (9) and fewer flamethrower teams from the computer.

- **The computer fights on several fronts** (user, 5 Dec: "the AI always
  attacks like this - very monotonous"). It reads the map for the ways to
  your base - each crossing, pass or lane a front of its own (two to four by
  map size; one on easy) - and gives each a role: a main effort, a holding
  front where the two sides grind at each other with their guns, a raid down
  a flank that can reach your base if nobody scouts it. A front that breaks
  through pushes on or swings into the flank of a stuck neighbour; a losing
  front pulls back and is fed first; a spent offensive goes back to holding
  while the next is built up.
- **Infantry and armour are never bound together any more**: the army is
  dealt out as task groups of one kind each - infantry lines that advance in
  bounds and hold what they take, armour that moves at its own pace (waiting
  while the guns prepare an assault, then going in from the side), batteries
  that shell what the front sees, raiding parties, an armour reserve at home.
  Call-ins go where an assault is about to go in, or where a front is stuck.
  On amphibious maps the infantry board amtracs and are put ashore.
- **Personalities**: Combined arms, Blitz, Broad front, Raider, Defence in
  depth, Artillery, Infantry and Air power, each keeping to its own way of
  war (what it builds, which fronts get what, how patient it is). Chosen per
  computer side in the skirmish menu (and the network lobby), or *Random* -
  drawn by the army's own weights (`doctrine.personalities` in
  `factions.json`). `--personalities blitz,raider` for computer battles.
- **Spider holes used as they were meant to be**: men in a hole about to be
  overrun go underground to a quiet one, and an empty hole the enemy walks
  past fills with men from another (not on easy).
- **The personalities balanced against each other** (Germany against
  Germany, every pair): from 0.41-0.62 to 0.44-0.56 - the Artillery school
  builds fewer guns and waits less, Blitz keeps its tanks closer and attacks
  in strength, Broad front brings more guns.
- **Difficulty that feels different**: easy fights on one front and attacks
  without waiting for its guns; hard times its assaults with guns and strikes.
- **Bridges** (user, 5 Dec): a road crosses a river on a bridge *or* at a
  ford, never both side by side; rivers crossed by several roads get a bridge
  at about every other crossing, a river crossed once keeps its ford. Bridges
  are two lanes wide on the road's own line, the banks built up to the deck
  and the road eased down from it; the water under a bridge is deep, so a
  blown bridge closes the crossing. The eight shipped skirmish maps with
  roads over rivers were made again with the new bridges (user, 5 Dec: Orel
  Valley, The Narew Line, Two Waters, Kursk Crossroads, Hürtgen, Ardennes
  Heights, Rhine and Ruhr, Bougainville); nothing else on them changed.
- **Balance, first pass** (docs/design/BALANCE.md: every army pair benched
  both ways round on three maps, 168 games a round): medium and heavy tanks
  and tank destroyers **20 % faster** (user, 30 Nov); the Panzer IV cheaper
  (900 → 800: it was dearer and frailer than a Sherman), the German tank
  destroyer 1000; Germany and Japan dig in a little less; cheaper and
  tougher Japanese infantry and armour; a few US items dearer, a few Marine
  ones cheaper; the supply drop is no longer free (300) and the strafing run
  costs 450; light tanks fight with the armour instead of raiding. After six
  rounds seven of the eight armies score between 0.49 and 0.53 (from
  0.43-0.55); Japan, behind at 0.41 whatever its prices, turned out to be
  missing its armour (below). A test holds the strongest and weakest pairs in a band.
- **Fix: Japan could never build its Chi-Ha, Ho-Ni or Type 92 gun** (6 Dec):
  they took their `requires` from the British tanks they are based on, so
  they waited for a British warehouse or tower no Japanese side can own -
  for the computer and the player alike. They need Japan's own now; the
  validator flags a type that needs another army's building, and a test
  checks every army. With its real armour **Japan scores 0.51** against the
  other seven (0.41): all eight armies now lie between 0.49 and 0.53.
- **Resolve** (user, 6 Dec: "isnt there a way to boost the infantry?"): a new
  unit stat, the share of suppression and morale loss shrugged off. Japanese
  infantry have 40 (the Naval Landing Force 50, recruits 30): pinned less,
  they keep firing and keep coming. The computer's banzai charge now goes in
  from 5 tiles, not 8, so the men don't cross open ground into machine guns.
- The bench (`--bench`) prints each computer's personality, fronts and
  groups, a `RESULT` line per side and a `TYPES` line (each unit type
  standing/lost); saves keep the commanders' fronts and
  groups (section AIC).
- The roadmap is renumbered (user, 2 Dec): AI gameplay and unit balance are
  one milestone, 9.20; the Mission Maker is 9.21 ... tuning 9.27.

## 0.9.8 – in progress (Milestone 9.19: sound, air formations and unit scale)

- **Fix: the game would not start** (2 Dec): with the Pacific armies the art
  outgrew its 8192x8192 atlas ("the art does not fit"). Civilian buildings were
  baked in every army's look and every army baked buildings it never fields;
  now only the first look keeps the lot (everyone else's buildings fall back to
  it, as they were drawn anyway). Buildings take 16.5 Mpx instead of 40, the
  whole atlas 49 of its 67; a test bakes the shipped armies so it can't recur.
- **Cinematic showcases** (2 Dec): `--showcase out.mp4 --cinematic` films a
  computer battle as a trailer shot - the battlefield alone, the camera easing
  to the fiercest fight, staying with it, slowly circling and drifting in and
  out. `--fps 30` records every frame of a 30 fps clock (half the drawing);
  `--showcase-audio out.f32` writes the battle's own sound in step with the
  picture (raw 48 kHz stereo float), and `--showcase-no-video` gets that sound
  alone in a minute or two - the battle replays exactly, so it matches a
  picture recorded earlier. Nothing is drawn while it fast-forwards.
- **Voice sets for every army** (30 Nov): the Commonwealth, France, Japan and
  the US Marines have sets of their own (`en_cw`, `fr`, `ja`, `en_usmc`),
  filled from freely licensed recordings as soon as they are downloaded -
  `content/audio/RECORDINGS_WANTED.md` lists the 23 lines and how to add them
  (`tools/audio/recordings.py` takes them from there). Until then the
  Commonwealth and the French borrow the British lines, the Marines the
  American ones, and the Japanese are heard only in wordless cries.
- **First recordings for the new sets** (2 Dec): the Marines shout "Corpsman!",
  "Hit 'em!", "Incoming!" and "Fire, right side!", the Commonwealth answers
  "Ready for duty!", the French "Oui !" (Freesound, CC0 and CC BY 4.0). Freesound
  has no usable Japanese military speech and almost no French.
- **New sounds** (synthesised, CC0): the Type 92's slow, stuttering bursts, the
  knee mortar's pop, and amtracs churning through the water (a bed of its own
  while they swim).
- **Air formations**: the planes of a call-in fly a proper vee (or vees in
  trail), spaced by their size so no two overlap, each at its own height; the
  bombs still fall in a narrow carpet along the chosen line.
- **One scale**: a tile is five metres. Vehicles are drawn 8 % smaller and men
  8 % bigger (the voxel vehicles ran wide and tall), trees 40 % taller,
  aircraft and landing craft near their true size; every vehicle, man and
  building now lies within about a quarter of its real size against the
  others. Every sprite except the buildings' changes.
- Fixed: `tools/audio/recordings.py` dropped the American voice set and the
  faction map when it was run again.

## 0.9.7 – in progress (Milestone 9.18: Japan and the Pacific, with the US Marines)

- **Japan** (30 Nov): an infantry army of the jungle and the night - riflemen
  with the Arisaka and the **banzai charge**, the naval landing force,
  Type 92 machine guns, **knee mortars**, **lunge-mine men** (the charge
  goes through any armour, and the man with it), satchel-charge teams, **tree
  snipers** (hidden in woods and jungle even when they fire), the Te-Ke, the
  Ho-Ha, the Ha-Go, the Chi-Ha, the Ho-Ni I and the Type 92 10 cm gun; a base
  on the British pattern under Japanese names, eight call-ins (Dinah, Val,
  Betty, Zero, Teishin paratroopers, Ki-57 supplies, a destroyer, a Daihatsu
  landing), khaki-brown armour under camouflage with the hinomaru, Type 90
  helmets with their neck flaps, Zeros and Bettys. **Spider holes**: a covered
  hole for two men that the enemy doesn't see - nor the men in it - until he
  is two tiles off, a scout looks or they open fire; holes within 14 tiles are
  **joined by tunnels** (order men from one into another and they go
  underground). Its computer player feeds infantry into the attack as it
  comes, goes in at night, charges, and digs in and hides.
- **The US Marines** (30 Nov): Marine riflemen, BAR, machine-gun and bazooka
  teams, **flamethrower** and demolition teams, scout-snipers, the **LVT-4
  amtrac** - it swims, and carries six men (the first transport: right-click
  it to board, E to get out where there is dry ground; sunk at sea it takes
  them with it) - the LVT(A)-4 amtank, the planked M4A2 Sherman, the **Zippo**
  flame tank and the M3 75 mm GMC; the American base under Marine names, eight
  call-ins (Avenger, Corsair, Dauntless, Hellcat, Paramarines, Skytrains, a
  **battleship bombardment**, an **amtrac wave**), helmets in camouflage covers.
  Its computer player makes amphibious assaults: guns and air first, then
  infantry with flamethrowers and tanks.
- **The Pacific look**: on tropical maps the US Army wears jungle green and
  helmet covers (`biomeLooks` in `factions.json`: a look per kind of country).
- **The Pacific** in the map generator: **islands**, **atolls** (coral reef
  flats men wade and tracks cross, channels across the ring, a lagoon and a
  causeway) and **beachheads**, with open sea for the ships and landings;
  coral-sand beaches lined with palms, **undergrowth that hides men** like a
  wood, swamps of shallow pools. Nearly half the random tropical seeds give a
  coast; the three landscapes can be chosen for any biome. Four Pacific
  skirmish maps: Betio Atoll, Peleliu, Guadalcanal, Bougainville.
- **New rule keys**: units `"locomotor": "amphibious"`, `"garrison"` on a
  vehicle (a transport), `"spiderHole": {"reveal", "tunnel"}`,
  `"stayHidden"`; weapons `"expend"`; looks `helmetShape` `type90`, `marking`
  `sun`, family `japanese`, `helmetCover`; factions `biomeLooks`, insignia
  `sun` and `anchor`; prop `undergrowth`.
- Neither new army has its own voices yet (British and American lines; 9.19).
  A first balance against the six other armies with AI benches; the full
  pass is 9.21.

## 0.9.6 – in progress (Milestone 9.17: the Commonwealth and France)

- **The Commonwealth** (30 Nov): Canadians, Australians, the Indian Army's
  Gurkhas and Vickers gunners, South African armoured cars - Canadian
  riflemen, Australian infantry with the Owen gun, Gurkha riflemen (night
  sight and the kukri charge), Vickers and PIAT teams, sappers, the
  Marmon-Herrington, the **Wasp** flamethrower carrier, the **Kangaroo**
  (infantry beside it take a third less damage), the Ram, the Grizzly, the
  Firefly and the Sexton; a British-pattern base under Commonwealth names,
  eight call-ins (RCAF Spitfires and Typhoons, Halifaxes, Canadian
  paratroopers, a Canadian destroyer, an assault landing), olive green under
  the maple leaf, Brodie helmets and slouch hats. Its computer player is an
  infantry army that **attacks at night**.
- **France** (30 Nov): the Free French in American kit with their own -
  fusiliers with the Garand, **legionnaires** in the white kepi, Moroccan
  **goumiers** (night sight and the knife raid), FM 24/29 and bazooka teams,
  sapeurs, Greyhounds and half-tracks, the **Somua S35** and the **Char B1
  bis** of 1940, the M4A2 Sherman, the M10 and the Priest; an American-pattern
  base under French names, eight call-ins (the 2/33's Lightning,
  Thunderbolts, Marauders, Spitfires, an SAS drop, a French cruiser, a
  landing with goumiers), olive drab under the cross of Lorraine. Its
  computer player fights in **mobile columns**.
- **New rule keys**: weapons `"flame": true` (burning fuel: no cover, no
  digging in, no building protects from it; a jet of fire on screen and a
  new synthesised sound), units `"nightSight"` (night-trained men) and
  `"escort"` (armoured carriers shelter the infantry beside them), doctrine
  `"night"`; markings `maple`, `lorraine`, `cocarde` and emblems `maple`,
  `lorraine`. `--battle-demo` takes `--factions a,b`.
- **Fixed:** the skirmish option *night and weather* never took effect (the
  vision rules dropped it); night and bad weather now cut sight as intended.
- **Roadmap** (user, 30 Nov): 9.18 also gives the Americans a Pacific look
  and adds the US Marines; new 9.19 *Sound, air formations and unit scale*
  (voice sets and sounds once all units are in, spaced-out squadrons, one
  consistent unit scale) and 9.20 *AI gameplay*; unit balance (now with
  faster movement for some units) moves to 9.21, the Mission Maker to 9.22,
  tuning stays last as 9.28.
- Neither new army has its own voices yet (British lines until freely
  licensed recordings are found). A first balance against the other four
  armies with AI benches; the full pass is 9.21.

## 0.9.5 – in progress (Milestone 9.16: armies as data, and the United States)

- **Part 1, armies as data** (30 Nov): `rules/factions.json`, a fourth rule
  file merged by id through the mods: each army's names, whether it is
  playable, insignia, voices, favoured music, the computer's doctrine (with
  unit preferences and a new keenness on call-ins), interface theme and voxel
  look. The engine names no army any more: the faction list, the doctrines,
  the interface themes and the model builders' faction switches all read it.
  **Rule inheritance:** `"base": "<id>"` makes an entry a copy of another that
  changes only what it says (units, buildings, weapons, call-ins, abilities,
  factions). **Kit and families as data:** helmets, crew headgear, anti-tank
  kit, markings, colours and the family of vehicles, aircraft and buildings
  each army fields, per slot if need be (Shermans for the Commonwealth later).
  The German, Soviet and British art is unchanged to the pixel, and the
  computer plays them exactly as before.
- **Part 2, the United States** (30 Nov): a full army - GI riflemen with the
  Garand, BAR and .30 cal teams, bazookas, engineers, snipers, M8 Greyhound,
  M3 half-track, Stuart, Shermans with the 75 and the 76, Hellcat and Jackson,
  Priest, Calliope, Pershing and the Long Tom - with its own base (Quonset
  barracks), eight call-ins (Lightning, Thunderbolt, Flying Fortress, Mustang,
  airborne, Skytrain, destroyer, Higgins boats), voxel models in olive drab
  under the white star, B-17s and P-38s, an olive-drab interface, an American
  voice set and encyclopedia entries. Its computer player fights with
  firepower: guns, rockets and air support early and often, armour in mass,
  few field works. A first balance against the others (the full pass is
  9.19).

## 0.9.4 – in progress (Milestone 9.15: combat and controls)

- **Part 1, fire orders** (27 Nov): **fire at the ground** (V, or *Fire
  here*): guns move into range of a point and keep shelling it, seen or not.
  **Counter-battery:** a gun firing indirectly (12 tiles or more) is shown to
  every enemy for three seconds and their guns in range answer; men hidden in
  woods who open fire give themselves away likewise. A bound unit answers
  together when one of it is hit. **Under-attack alert** (off-screen fights:
  a message, a ring on the minimap, Ctrl+Space or J to go there). **Retreat**
  (H): back to the nearest construction yard at a forced march. Weapons may
  fire **smoke** (`"smoke": seconds`), laying a cloud as wide as their burst.
- **Part 2, the soldier under fire** (27 Nov): **suppression** – rounds landing
  close (high explosive most) get men's heads down: from 400 they go prone
  (slower, harder to hit, slower to fire, drawn low), from 850 they are pinned
  (they won't move and fire only now and then); it wears off when the firing
  stops (an orange strip under the health bar). **Morale** wears down under
  heavy fire and when friends die close by; men who break run for their base
  until they steady. **Ambush:** a unit unseen for ten seconds while holding
  its fire or hidden in woods gets one volley at three times the damage, six
  times against what its weapons are made for. **Minefields** (Defend tab):
  anti-personnel and anti-tank mines, unseen by the enemy, lifted by enemy
  engineers who walk up to them; the computer lays anti-tank mines on its
  approach. **Observers** (snipers, scout cars) halve the scatter of artillery
  on what they watch. Skirmish options: **concealment in woods** (on), **hills
  hide** and **night and weather** cutting sight (on).
- **Part 3, unit abilities** (27 Nov): buttons under the orders (Alt+1..4)
  for what the selection can do: **grenades** (walked up to if out of reach),
  **smoke grenades**, **sprint**, **dig in** (less damage until moving),
  **rally** (men round the sergeant get up, the broken stop running),
  **Hurrah!** for Soviet riflemen (a charge: faster, deaf to fire, harder at
  close quarters) and a **smoke barrage** for the guns. Each has a cooldown,
  and may have limited uses and a price. The computer uses them: grenades on
  men in buildings or bunched up, smoke when pinned, sprints on long marches,
  digging in while it waits, rallies, charges, smoke over enemies who have
  its men pinned. Abilities are data (`"abilities"` in `units.json`).
- **Part 4, controls** (27 Nov): the **unit bar** along the bottom (control
  groups and idle units); **next idle unit** (`.`, Shift: all); **photo mode**
  (P: no interface, paused, F12 or Enter for a photo); the **replay camera**
  (click a unit to ride with it, or follow the fighting with F); **colour-blind
  safe colours** for sides, health bars and markers (Settings → Display).

## 0.9.3 – in progress (Milestone 9.14: air and naval support)

- **Call-ins** (27 Nov, part 1: the rules and the simulation). Aircraft are
  not units: you call them in, they fly across, do their job and leave.
  Each army has eight call-ins, opened by its new **liaison post** (one per
  construction yard) and recharging while it stands: recon flight, ground
  attack, bombing raid and strafing run (drag to choose the line), paratroop
  drop, supply drop (crates go to whoever reaches them first), a warship's
  guns, and a landing from the sea. Ships only reach targets near open sea;
  landing craft need a beach.
- **Flak.** New anti-aircraft gun pits per army (2 cm Flak 38, 61-K,
  Bofors). Every gun under a flight's path gets a chance at each plane once a
  second; a raid that loses half its planes turns for home, and the wrecks
  come down burning.
- **Missions:** call-ins are opened, closed, charged and called free from
  triggers (*Open or close a call-in*, *Set call-in charges*, *Call in
  support*), with two new conditions (*Call-in ready*, *Call-in used*). Set
  pieces for scripts only: *Landing from the sea* (any units), *Planes fly
  over*, *Dogfight overhead*, *Plane comes down*.
- Call-ins are data: `"support"` in `buildings.json`, merged by id from mods
  like everything else. Saves carry them (section `SUPP`).
- **Part 2: on screen** (27 Nov). A **Support** tab in the sidebar with every
  call-in, its charges, the next charge coming and its price; aiming on the
  battlefield (a ring, a line you can drag for bombers and fighters, the beach
  a landing will make for), with the reason when it can't be called there.
  Planes in five roles for each army fly over with their shadows below,
  warships lie off the coast and fire, landing craft run in, paratroopers and
  crates come down under canopies, flak tracers and black bursts fill the sky,
  and planes that are hit come down burning. New sounds, synthesised like the
  rest (CC0): engines passing overhead, flak bursts, falling bombs, a
  warship's guns.
- **The computer player** builds a liaison post and flak, and calls in strikes
  on enemies it can see (never on its own men), recon over your base,
  paratroopers ahead of its attacks and supplies when short.
- Console: `callin <id> [side] [centre]` (cheat). The `--bench` report lists
  the call-ins each side used.

## 0.9.2 – in progress (Milestone 9.13: the Pioneer Engine)

- **The engine has a new name: Pioneer Engine 2.0** (was Slave Engine 1.0).
  Maps, saves and replays are unchanged. Milestone 9.13 rebuilds the engine's
  foundations in nine parts; [docs/ENGINE.md](docs/ENGINE.md) describes them.
- **Part 1, the core** (13 Nov):
  - **Every processor core put to work.** A job system shares work between
    threads and still gives exactly the same battle as one thread (a test
    plays a battle on one, three and four threads and compares the result).
    Each side's vision and the baking of sprites run on it now; pathfinding
    and loading follow in the next parts. Old machines: `--threads 1` (or
    `sys.threads 1` in the console) uses no extra threads at all.
  - **Developer console** (**`** or **F9**): commands and variables by name,
    Tab completion, history, key binds (`bind f6 "profiler"`), aliases,
    `exec` files, and a filterable view of the log. Settings marked as saved
    go to `console.cfg`; your own lines go in `autoexec.cfg`. Cheats for
    testing (`spawn`, `credits`, `reveal`, `kill`, `side`) need `cheats 1`.
  - **Profiler** (**F8**): frame-time history, every measured step with its
    calls, total, own and longest time, a timeline per thread, memory by
    system and the job system's counters. `prof.capture` (or `--trace
    out.json`) writes a Chrome trace. `--bench` now ends with where the
    ticks went.
  - **Logging by channel** (core, sim, ai, path, script, map, render, audio,
    net ...), each with its own level: `log.level path debug`.
  - **Memory by system:** `mem.report`.
  - New options: `--threads N`, `--exec "commands"`, `--profile`, `--trace
    file.json`, `--trace-frames N`. `r.showfps 1` shows frames per second.
- **Part 2, data** (14 Nov):
  - **Mods as one file.** *Mods > Pack into one file* (or `mod.pack <id>` in
    the console) turns a mod's folder into a `.pnpack` you can send to
    somebody; they drop it into their mods folder and switch it on like any
    other mod. The game reads it straight out of the file. A pack carries a
    list of its files with checksums (`pack.verify` says whether it is
    whole), and can say what it needs: `"requires": ["veterans >= 1.2"]`,
    `"engine": ">=2.0"`. A plain zip of a mod folder works too. The Mission
    Maker will export campaigns in this format.
  - **Changes on disk reach the running game.** Edit a rules file of the
    game or of an enabled mod in any text editor and the battle in front of
    you takes it in within a couple of seconds; a half-saved or mistyped
    file is reported and changes nothing. Sounds, the campaign list and
    sprite overrides reload the same way. `content.hotreload 0` switches it
    off.
  - **A virtual file system** underneath: folders, packs and files in
    memory layered by priority, one tree of paths, safe against paths that
    try to leave it.
  - **An asset registry:** every file the game can read with its kind,
    where it comes from, a version, and what it uses and is used by
    (`assets.info campaigns/tutorial/campaign.json`). A campaign that names
    a map that is not there shows it as missing.
  - Console: `vfs.mounts`, `vfs.ls`, `vfs.which`, `vfs.cat`, `assets.stats`,
    `assets.list`, `assets.info`, `content.check`, `content.watches`,
    `pack.build`, `pack.info`, `pack.verify`, `pack.extract`, `mod.list`,
    `mod.pack`.
- **Part 3, the simulation** (14 Nov):
  - **Saves that survive new features.** A saved game is now a set of
    labelled sections, one per system. A later version that adds a system
    adds a section; older saves still load, and every save made since 0.7
    still does.
  - **Replays check themselves.** A replay carries a checksum of the battle
    for every second. Played back under other rules or another version it
    tells you from which minute it no longer matches, instead of showing a
    battle that never happened. *Replays recorded before this build may stop
    matching, because routes are found differently now.*
  - **Routes on big maps.** The pathfinder knows the map as sectors and
    which connect, so a unit sent across a river heads for the ford at once
    instead of searching the whole bank first (3.4 times less work on a test
    map, same routes in length). Putting up or losing a building re-reads
    only the ground around it. The same trip asked twice is remembered.
  - **Sight can hide things** (all off until missions and 9.15 switch them
    on): men inside woods seen only by scouts, hills hiding what is behind
    them, weather shortening every sight range, and smoke nobody sees
    through. Try `sim.vision woodland 1`, `sim.vision los 1`,
    `sim.vision sight 60` and `sim.smoke <x> <y>` in the console.
  - Units can carry suppression, morale, posture and experience (unused
    until 9.15).
  - Flow fields for crowds; 1,500 units fighting take under a millisecond a
    tick on the test machine.
  - Console: `sim.digest`, `sim.twincheck`, `replay.check`, `path.stats`,
    `sim.vision`, `sim.smoke`.
- **Part 4, scripting** (14 Nov):
  - **Help for every script line.** In the editor's Script tab, hover any
    condition or action in the "+" menus to read what it does, its fields,
    an example and the usual mistakes. *Script reference* opens all of it in
    a searchable window; `docs/SCRIPT_REFERENCE.md` is the same on paper.
  - **Check the script** (Script tab) finds mistakes before you play: areas
    and triggers that don't exist, names no unit carries, objectives never
    added, clocks stopped before they are read, and **places units can't
    reach from where they are sent**, the fault behind the cliff-walled
    fords of the first playtest.
  - **Missions as phases, goals, waves and paths.** The engine now runs
    these as things of their own: a mission moves through phases (with
    branches), goals keep their own score (destroy, reach, clear, hold,
    survive, escort, protect), waves arrive with counts per difficulty and
    carry out their orders, units follow drawn paths. They live in the map
    file today; the screens to edit them come with the Mission Maker (9.20).
  - **Lua scripting** for missions, sandboxed so replays, saves and
    multiplayer stay exact: every action and condition is a Lua function
    (`spawn_units{player = 1, area = "North road", unit = "rus_rifleman",
    value = 8}`), with handlers such as `on_start()` and
    `on_unit_died(...)`. A mistake in a script is reported and the mission
    goes on. See the "Lua" chapter of the script reference.
  - Cutscene sequences can be stored in missions (they are played from 9.21).
  - Console: `script.help`, `script.check`, `lua.run`, `lua.errors`.
- **Part 5, the UI framework** (14 Nov):
  - **Real text.** The interface is set in IBM Plex Sans (with a mono face
    for the console and an icon font), sharp at any size, replacing the
    small built-in bitmap font.
  - **Interface size** (Settings → Display, 90% to 200%) for large or dense
    screens. Menus, the editor and tool windows follow it; the battle
    sidebar keeps its size until the in-game interface is redone.
  - **Tool windows dock** (hold Shift while dragging one onto another or to
    a screen edge) and stay where you left them between runs.
  - **The new script lines can be edited.** *Go to phase*, *Send wave*,
    *Follow path*, *Call script* and the phase, goal and Lua conditions are
    in the Script tab's "+" menus. Their panels are drawn from the script
    registry, as will every line added from now on.
  - **Building blocks for the Mission Maker:** a timeline (tracks, items,
    playhead, snapping) and a graph that lays itself out (a mission's phases
    and what leads from one to the next). `ui.kit` in the console shows
    them on the current mission.
  - **Panels by mods, in Lua.** A file in `ui/` can draw its own window,
    reading the battle and hearing its events without being able to change
    it. Try `ui.panel "Battle report"`. See MODDING.md, "Panels of your own".
  - **Ready for translation.** The interface's words can come from language
    files (`lang/en.json`), with plural rules for a dozen language families
    and a fallback to English; mods can add languages. The existing screens
    are moved over as they are rebuilt, so for now only English ships.
  - Console: `ui.kit`, `ui.scale`, `ui.scripts`, `ui.panel`, `ui.reload`,
    `lang.list`, `lang.set`, `lang.missing`, `lang.pseudo`.
- **Part 6, the renderer** (21 Nov):
  - **Time of day.** Battles can be fought at any hour: moonlit night, first
    light with mist in the valleys, a low warm sun with long shadows, golden
    evening, dusk. The sun crosses the sky and shadows follow it; the clock
    can stand still or run (dawn can break during an attack). Night stays
    readable.
  - **Weather:** clear, fair with clouds whose shadows drift over the
    ground, overcast, rain, storm, snow, blizzard and mist. Rain and snow
    fall in the 3D view, the ground gets wet or white, smoke drifts with the
    wind, and one weather turns into another over as long as the mission
    says. Only the look: units see and move as before.
  - **For mission makers:** the time and weather a battle begins in
    (Script → Quick start → *Time and weather*), and two new actions under
    *The battlefield*: *Set the time of day* and *Set the weather* (also in
    Lua). Existing missions are unchanged: noon, clear.
  - **Graphics quality** (Settings → Display, with the 3D battlefield on):
    Low, Medium, High and Ultra, chosen for your machine the first time the
    game runs (*Choose for this machine* does it again). Low draws exactly
    as before and suits old machines; higher presets add sharper shadows,
    haze and mist, glow round fire and flashes, smoother edges and more rain
    and snow. Every option can be set on its own; `--gfx low` for one run.
  - **Colour filter** for red-weak, green-weak and blue-weak sight.
  - **Photos:** `photo` in the console saves the battlefield alone, with no
    interface or markers.
  - Console: `gfx.info`, `gfx.preset`, `gfx.set`, `env.time`,
    `env.weather`, `photo`, `debug.draw`, `debug.clear`, `debug.channel`,
    `debug.sun`, `debug.areas`.
- **Part 7, assets and audio** (21 Nov):
  - **Real recordings.** The battle's sounds are now field recordings
    instead of synthesised ones: rifles, machine guns, anti-tank guns, tank
    guns, artillery and mortars, explosions near and far, ricochets, tank
    and truck engines, marching, fire, collapsing buildings, the land in
    every biome and the far-off front. Several are of the very weapons in
    the game (Lee-Enfield, Mauser 98k, MG42, Bren, 37 mm and 6-pounder
    anti-tank guns). All freely licensed (CC0 or CC BY), credited in
    `content/audio/RECORDINGS.md`. Distant gunfire uses distant
    recordings, not quieter near ones.
  - **Your men talk.** They answer orders over the radio, shout when shells
    land nearby, call for a medic when a comrade falls; with **subtitles**
    (German and Russian lines with what they mean). Settings → Sound:
    *Voice lines* and *Subtitles*.
  - **The land shapes the sound.** Woods, streets and valleys each ring in
    their own way (slapback off house fronts, echoes off the slopes), and a
    hill or houses between the camera and a fight muffle it: scroll over the
    ridge to hear it open up.
  - **For modders:** sound banks (`audio/banks/*.json`; a mod replaces one
    sound by name), voice sets in a few lines of JSON, MagicaVoxel `.vox`
    and glTF `.glb` export of any unit (`model.export`), glTF import,
    skeletal animation and posed voxel figures in the engine.
  - Console: `audio.info`, `audio.play`, `audio.say`, `audio.acoustics`,
    `audio.space`, `model.export`, `model.info`.
- **Part 8, networking groundwork** (24 Nov):
  - **Multiplayer.** *Multiplayer* on the main menu: host a game, join one
    by its address, or pick one from the games found on your network. In
    the lobby the host chooses the map and the four sides (closed, open for
    a player, or a computer at any difficulty); each player picks an open
    side and its army, chats, and says when ready; the host starts. Up to
    four sides, any mix of players and computers.
  - **Fair and in step.** Every computer runs the same battle; only orders
    travel. Orders are checked on every computer: nobody can command
    another side's units or spawn anything. The state is checked every
    second; a computer that falls out of step is told which part of the
    battle differed and is sent the battle again, and play goes on.
  - **Bad lines.** Lost data is sent again; the game keeps a turn or two in
    hand on slow lines and needs none on a LAN; a slow computer makes
    everyone wait (with a banner saying for whom); a player whose
    connection drops is brought back into the battle when it returns (two
    minutes), while the others play on.
  - **In the battle:** **Enter** to chat; **P** pauses for everyone (anyone
    can go on); no game speed, editor, saving or console cheats.
  - **Dedicated server:** `LegionServer` runs games without graphics
    (`--port`, `--name`, `--password`, `--max`, `--mods`); the first player
    to join leads and starts.
  - Console: `net.status`, `net.host`, `net.join`, `net.leave`, `net.say`.
    Command line: `--host [port]`, `--join address`, `--name`.
- **Part 9, tools** (25 Nov):
  - **`pioneer_tool`**, the content tool, beside the game:
    `pioneer_tool validate` checks the content and any mods (sixteen checks:
    JSON, file references, names that break on Windows, sound banks and
    voice lines, every sound and image decoding, models, string tables,
    interface scripts, packs and mod.json, and Legion's own: rules, maps,
    mission scripts, campaigns), naming the file, the place in it and what
    is wrong. `pioneer_tool cook` makes the content ready to ship as a folder
    and a pack - the same bytes every time, redoing only what changed - with
    an index to compare releases (`pioneer_tool diff`). Also `info`, `ls`,
    `deps`, `pack`, `model` (convert .gltf/.vox to .glb), `bank`. The build
    checks the content with it on every change.
  - **The asset browser (F7):** every file of the game and the mods as a
    tree; filter by words, kind, mod, missing, problems; where a file comes
    from and which mod replaces it; what it uses and what uses it (click
    through, back and forth); **Check** marks every problem; a look inside
    (text, images, maps, sounds to play, models, bank files).
  - **The model viewer:** any unit, any .glb/.gltf/.vox, turned with the
    mouse; animations with a timeline; bones, grid, team colour; export to
    .glb. Infantry also as figures on the skeleton, walking, running,
    kneeling, going prone and falling.
  - **The sound bank editor:** every sound as the game layers them; change
    volume, range, pitch, limits, files and far recordings, hear the result
    at once, and save into a mod of your own (the game's files are never
    touched; undo, revert).
  - **Fixed:** the construction truck in *The Chir* stood half a tile off
    the top of the map; switching a mod on now brings in its sounds at once
    (before, only after a restart).
  - Console: `tools.assets`, `tools.models`, `tools.banks`,
    `tools.validate`.

## 0.9.1 – in progress (edits after Milestone 9; Milestones 9.1–9.12)

- **Range circles** (13 Nov): selected units and the unit under the mouse
  show how far their guns reach as a circle on the ground, green for yours,
  blue for allies, red for enemies in sight; scouts add a dotted circle for
  their sight; a defensive building being placed shows its reach. **T**
  cycles selection / every unit in view / off (Settings > Game).
- **Scouts see twice as far again:** scout cars 48 tiles (Russia 44).
- **Milestone 9.11, the Soviet campaign *The Road West*** (13 Nov): 25
  missions in five acts, a what-if that splits from *The Long Road Home* at
  the Morozovsk pocket: the ring holds, the coalition's army group
  surrenders, and the Red Army goes on over the Dnieper, through Poland (here
  it comes to Warsaw's rising) and over the Oder to Berlin, ending with the
  meeting on the Elbe. Four formations, briefings, carry-over flags; a bot
  plays all 25 to victory in the tests. Old Soviet missions 1-3 became 1, 2
  and 10, and a win of an old mission counts for the new one.
- **River ice:** frozen water carries men and lorries but not tanks; heavy
  shells and rocket salvoes break it, drowning whoever stands there. Script
  actions *Freeze water* and *Break the ice*.
- **Milestone 9.12, the British campaign *Hold Fast*** (13 Nov): 25 missions
  in five acts on the German campaign's timeline: Antwerp, Nijmegen,
  Walcheren and the cities held in 1944-45; the desert beside Sonnenberg;
  Narvik, Trondheim, Esbjerg and the Danish rising; the polders, Arnhem,
  Hellenthal, Rotterdam and the Reichswald; the Rhine, the Ruhr, the Elbe
  bridges, Hamburg and Lüneburg Heath. Old British missions 1-3 became 6, 7
  and 18.
- **Floods and coasts:** script actions *Flood the land* and *Drain the land*
  (waist deep: men wade, vehicles can't cross); missions can have a coastline
  with beaches. New landmarks: brick fort, landing craft, harbour crane,
  U-boat pen, coastal casemate (it has to be taken), pumping station,
  lighthouse.

- **Fixed a crash** in skirmish (seen in a 1v1v1 at high game speed, and
  probably the old "2v2 crash after five minutes"): a man killed inside a
  building stayed on its occupant list until the next tick, and the
  renderer read his owner from a deleted unit. A dead man now leaves the
  list at once, and the renderer checks anyway. Regression test added.
- `--ai-battle --sides 3`: every side for itself.
- **Men dug in look dug in.** Every kind of infantry of every army has two
  new models: down in a trench, waist deep behind its own lip of earth, and
  kneeling behind bags, each keeping low or up and firing. Men manning a
  trench now stand along its channel instead of on the decal.
- **Sandbags can be manned** like trenches: right-click a wall (or right
  beside it) with infantry. Three men a piece, behind the bags, half damage,
  they stay until evacuated. Vehicles can't cross sandbags; infantry climb
  over. Tutorial 3 now teaches it with the Bren teams (and its second wave
  no longer brings an MG 42 that out-ranged the trench).
- **Pioneers repair what they hold:** an engineer in a bunker, tower, trench
  or sandbag wall mends it and the field works right round it.
- **British vehicles have their own models:** Daimler Dingo, Universal
  Carrier, Crusader, Cromwell, Sherman Firefly (its own model, with the
  countershaded 17-pounder), Achilles, Sexton, Churchill, and Bedford lorries
  for the supply and construction trucks.
- **Fifteen more civilian buildings:** half-timbered house, stone cottage,
  corner shop, apartment block, factory, inn, terraced row, manor, town hall,
  onion-domed church, grain silo, windmill, market stalls, courtyard villa,
  stilt house. Villages pick them by climate; the jungle has villages now.
- **Bridges** where roads cross rivers, stone or timber, laid level on arches
  or trestles. Anything crosses on the deck; destroy a span and whatever is on
  it goes into the river. Bridge pieces are in the editor with the civilian
  buildings. Skirmish maps regenerated with the new villages and bridges.
- Demos for screenshots: `--works-demo`, `--town-demo`, `--bridge-demo`,
  `--gallery --factions gbr`.

### Milestone 9.1: the 3D renderer and free camera

- **The battlefield is real 3D.** Every voxel model the game used to bake into
  sprites (units in each frame of their animations, turrets, the fallen,
  dug-in men, buildings, field works, bridges, trees and props) is now drawn
  as a mesh: greedy-meshed on first use, lit by the sun with the same shading
  the sprites had (darker near the ground, crowded corners darker, a grain
  per voxel), team colours and markings straight from the palette, drawn
  with GPU instancing. The sprite baker remembers which model every sprite
  came from, so nothing in the art had to change.
- **Shadows:** the sun casts real shadows from models and hills onto the
  ground and onto each other (Settings > Game > Shadows).
- **Free camera:** turn all the way round and tilt from low across the field
  to almost straight down (middle mouse drag, or Q / R and Page Up / Page
  Down); zoom smoothly towards the mouse; Shift + middle drag pans;
  Backspace resets the view. Hills hide what is behind them.
- Units turn smoothly instead of in 16 steps; vehicles lean with the slopes
  they drive over; turrets turn on their hulls.
- Smoke, fire, flashes and explosions are camera-facing sprites placed in the
  world; tracers are streaks between muzzle and target; craters, scorch
  marks, oil stains, trenches, selection rings and move markers lie on the
  ground. Health bars, unit cards, chips and the editor's brushes stay flat
  on the screen.
- Picking works by casting a ray from the mouse to the ground; the minimap
  shows the ground the camera sees.
- The ground carries on past the edge of the map, so a low view never looks
  into a void. Far-off models use coarser meshes (a quarter and a sixteenth
  of the triangles), ground textures are filtered for low angles, and edges
  are smoothed with 4x multisampling where the driver offers it.
- Placement ghosts (sidebar and Live Scenario Editor) are see-through models.
- Saves keep where the camera looks and how it is turned (older saves still
  load). The menu's battle slowly circles the field.
- **The classic 2D view stays** behind a switch: Settings > Game > 3D
  battlefield, or `--classic`. `--yaw` and `--pitch` (degrees) start the 3D
  view at an angle, for screenshots.
- Replays: reveal the map with **V** (R now turns the view).
### Milestone 9.2: terrain 2.0

- **Ground sets the pace.** Every tile has a speed for foot, wheels and
  tracks: slopes slow everything (down to 65% at the steepest climb), mud
  bogs wheels down (60%) and slows tracks and men, sand and snow slow
  vehicles, and **fords and wading are half speed** while staying open to
  everything. Bridges and roads are full speed. Paths weigh it: a truck goes
  round a mud field by the road when that is quicker, and shortcuts never cut
  back across slower ground.
- **Smooth ground:** the 3D ground is a smooth surface through the height
  corners, drawn at twice the old resolution, with soft normals; units,
  decals and picking all stand on the same surface.
- **Cliffs and overhangs:** ground too steep to climb is covered in voxel
  rock, banded stone with a turf, snow, sand or moss cap on the crest and
  ledges jutting out over the face below. Ridge and Hill country maps get
  escarpments: hillsides stepping up in terraces with rock faces between
  (never across a road).
- **Ground blends round things:** earth, grass, snow or sand creeps up the
  foot of buildings, wrecks, trees and rocks in a ragged line.
- **Building plots are levelled:** a new building flattens its plot and the
  ground round it eases into the slope (at most 14 height units per tile).
  Buildings may now go on slightly steeper ground (30).
- **Graded roads:** road beds are smoothed along their length, shoulders
  eased in.
- **River banks:** rivers sit in a cut, a short steep bank out of the water
  and the valley above it; the bank is cut away where a road comes down to a
  ford.
- **Bridges (playtest edit 1):** only where both banks stand well above the
  water, laid straight across square to the map beside the ford, the deck at
  the higher bank's height and both ends set level into the banks with a
  stretch of road on. Bridges near a base are no longer cut in half.
- All bundled maps (skirmish, campaigns, tutorial, Kalach) are rebuilt with
  the new ground. Replays from before 9.2 no longer play back the same.
- `--cliff-demo` puts the camera on the most rock on the map.

### Milestone 9.3: intel instead of fog

- **No more fog of war.** The whole map is always in view: ground, woods,
  villages, the lie of the land. What you don't see is the enemy.
- **Intel chips (playtest edit 6, as in R.U.S.E.):** enemy forces out of
  sight of all your units show as counters standing roughly where they are,
  sized by roughly how many (few, some, many, a host). Within twice a unit's
  sight a chip also shows the kind of force (its NATO symbol); further off it
  is just a "?". Enemy buildings show as square counters until one of your
  units has had them in sight; after that they stay on the map, dimmed while
  out of sight, and on the minimap. Far chips are drawn smaller in 3D.
- **Card stacks (playtest edit 3):** unit cards close together on screen
  merge into one stack card ("5 units") with the cards behind it peeking out.
  Hover or select a stack and it opens into a list of the cards in it;
  clicking the stack selects all of them.
- **Scouts (playtest edit 11):** scout cars see about twice as far as other
  units (22 to 24 tiles). A scout standing watch that sees an armed enemy come
  within 6 tiles falls back 5 tiles straight away from it and keeps watching
  from there: no shooting match, and it doesn't leave the area. Orders you
  give it are never overridden. A status note says when one falls back.
- The editor shows everything; *Show what the player's side would know* on
  the Battle tab shows the intel view. Saves rebuild what each side has seen
  from its explored ground. `--intel` watches an `--ai-battle` with the
  first side's intel instead of seeing everything.

- **The sprite studio is removed** (for now): play no longer uses the baked
  sprites. Sprite overrides in mods still load for the classic view and the
  sidebar pictures; `--export-sprites` still works.

### Milestone 9.4: armour and artillery

- **Armour is lighter, on one scale.** In every army a medium tank has half
  its heavy tank's health and a light tank a quarter, and the heavies came
  down too: German Heavy Tank 640 (was 950), Breakthrough Tank 680 (1000),
  Churchill 720 (1150); mediums 320 / 340 / 360 (Firefly 360); lights 160 /
  170 / 180. Tank destroyers 300 (Achilles 240), half-tracks 130 (Universal
  Carrier 110), scout cars 80, self-propelled artillery 120, construction
  trucks 400.
- **Four kinds of vehicle armour** instead of three: *soft* (cars, carriers,
  lorries, self-propelled guns: bullets hurt them), *light*, *medium* and
  *heavy* (heavy tanks and the casemate tank destroyers). Units now carry the
  class their name says.
- **Three weights of armour-piercing shot.** Light guns (37 and 45 mm,
  anti-tank rifles) do a quarter of their damage to a heavy tank's front and
  60% to a medium; medium guns (75 and 76 mm, the 6-pounder, Panzerschreck
  and PIAT) do 55% to a heavy; only the heavy guns (88 and 122 mm, the long
  75, the 85 mm, the 17-pounder and the anti-tank gun pits) go through at
  full weight. A heavy tank beats two medium tanks head on and falls to
  four, to a pair of tank destroyers, or to anything that gets behind it.
- **Shells hit what they land on.** A shell's blast is now measured from a
  vehicle's hull instead of its centre point, so a round that lands on a
  tank hits it. Before, about two shells in three aimed at a tank eight
  tiles off did nothing, which is most of why armour felt so hard to kill.
  Long shots still scatter and lose force; closing the range pays.
- Side hits now count 1.5 times and rear hits 2.5 times (were 1.6 and 4.5):
  with the lighter armour a flank shot still decides a duel without ending
  it in one round. Panzerschreck 100 damage (was 130), PIAT 95 (was 120);
  the German 75 mm fires as fast as the Soviet 76.
- **Artillery reaches half as far again:** 105 mm howitzer 28 tiles (was
  18), rocket truck 24 (16), Sexton 26 (17); the emplaced 150 mm 36 (22),
  122 mm 34 (21) and 5.5-inch 38 (24). It still needs someone to see the
  target, and scouts now see far enough to do it.
- **Reverse gear.** A vehicle sent a short way to its rear (up to 5 tiles, or
  up to 12 while it is shooting or being shot at) backs up at 60% speed
  instead of turning round, so its front armour and its gun stay on the
  enemy. Further than that it turns and drives.

### Milestone 9.5: formations

- **A group marches as one body.** Sending several units somewhere used to
  give each its own path and its own speed, so the shape only appeared at
  the far end, if at all. Now the group forms up and moves as a formation at
  the pace of its slowest member, turning with its route and holding its
  shape the whole way. Tanks and their infantry arrive together.
- **Cohesion:** the body slows and then waits for members that fall behind;
  one that starts far off is not waited for and catches up on the way. Where
  the ground narrows the flanks draw in and open out again beyond.
- **Columns follow the road:** in Column every rank takes the route the head
  took, bending round corners and filing over bridges and through gaps.
- **Attack-move as a body:** the formation halts to fight when anyone has a
  target in range, closes with an enemy near its route together, and carries
  on afterwards.
- **Spacing:** men a couple of paces apart; vehicles a hull's width apart
  side by side and more nose to tail. Line is one rank for a handful, two for
  a platoon, three beyond; a small Wedge is a true chevron. A formation sent
  to the map's edge stands inside it instead of piling up on the border.
- **Facing:** units keep the front they were given: they turn to it on
  arrival and turn back to it a few seconds after a fight. A group sent a
  short way to its rear reverses as a body.
- **Controls:** the formation buttons now show the shape the selected units
  are in and **re-form them at once** when clicked (standing or on the
  march); the shape belongs to the units and is used for every later move.
  **Z** steps to the next shape. Dragging a front with the right button
  shows a mark where every unit will stand and which way the front faces.
- Saved games are format SIM5 (marches in progress are saved); older saves
  still load. `--formation-demo` for screenshots.

### Milestone 9.6: the economy

- **Supply points and Supply Depots are gone.** Money now comes from three
  buildings in the base and from convoys out on the map (playtest edits 13
  and 14).
- **Three income buildings**, each paying more than the last, and each
  construction yard you own allows only so many of them (the button shows
  how many stand of how many you may have):
  - **Post Office** ($400, +180 a minute, three for each yard). Calls up
    **levy infantry**: Volkssturm (Germany), Conscripts (Soviet Union),
    Recruits (Britain). An old rifle, 55 health, slow and wild shooting at
    4.5 tiles, $3 or $4 a man: weak one by one, cheap enough to mass.
    Shift-click orders five.
  - **Logistics Warehouse** ($900, +360 a minute, two for each yard). Builds
    **supply trucks**, and friendly units within 14 tiles of it fire a tenth
    faster. The Tank Works and medium tanks need one.
  - **Strategic Fuel Depot** ($1600, +720 a minute, one for each yard).
    Heavy tanks (and the Firefly) need one.
- **Logistics points:** a map has only a few (two to a dozen by its size),
  placed at random, far from every base and from each other, in pairs
  mirrored through the middle of the map so a duel is even. Hold one alone
  with armed troops for twelve seconds and a **Logistics Office** goes up
  there with **three supply trucks**. The trucks load at the office, drive
  to your nearest Construction Yard and pay in $400 each, trip after trip:
  more than any building earns. A bar under the point's label shows who is
  taking it; nobody gains while both sides stand there.
- **Convoys can be cut.** The office (700 health) and the trucks (110,
  unarmed) can be destroyed. Lost trucks are replaced from a Logistics
  Warehouse and go to whichever office is short of one; with the office
  gone the point is free for whoever holds it next, and trucks left without
  one wait for the next office you win. A truck you move by hand goes back
  to its run after eight seconds.
- **The computer plays it:** post offices, warehouses and a fuel depot
  behind its headquarters, a party of infantry sent to take the nearest
  free logistics point with an MG nest beside each office it wins, lost
  trucks replaced, and its raiders go for enemy offices.
- Every army's base starts with a post office and a warehouse. New models
  for the post office, warehouse, logistics office and supply trucks; a
  till rings and a figure floats up when a convoy pays in; a status note
  and a sound when a point is taken.
- Tutorial lesson 4 teaches the post office, the warehouse and taking a
  logistics point; campaign missions and all bundled maps are rebuilt with
  logistics points. Briefings updated.
- The editor's *Supply points* tool is now *Logistics points*. Rules: new
  keys `perYard`, `aura`, `convoy`, `capacity`, roles `post`, `warehouse`,
  `fuel`, `office`, and `builtAt` `post` / `warehouse` (docs/MODDING.md).
- Saved games are format SIM6 (who is taking each point, convoys on the
  road); older saves still load. `--logistics-demo` for screenshots.
- The sidebar's building plates fit beside the scrollbar, and a name too
  long for its plate goes on two lines.

### Milestone 9.7: the computer player

- **Every side for itself (playtest edit 4).** With more than one enemy the
  computer takes the nearest as its **main enemy** and keeps its main force
  on that one until it is beaten, then turns on the next nearest. Its
  **raiding parties take the other sides in turn**, a different one each
  time they set out, so nobody is left alone. Before, both its main force
  and its raiders went for whoever was nearest.
- **It fights in bound units (playtest edit 5).** The force gathering at its
  staging point is bound as it gathers; an attack goes in as **battle groups
  of about sixty**, tanks and infantry shared out among them; reinforcements
  come up as units of their own, in proper batches; raiders, the home guard
  and the parties sent for logistics points are bound too. In test battles
  80 to 90% of its army now stands in a squad, platoon or battle group (it
  was under half, the rest in the fireteams men form by themselves) and the
  average firepower bonus is about 8% (was 5 to 6%).
- **Its attacks arrive.** Each battle group marches as its own formation,
  side by side on a front of up to forty tiles, instead of the whole army as
  one body hundreds strong that formed up again every time its target
  shifted and never got there. The main force now sees a target through
  until it is down, and judges where its front is by its leading half, not
  by reinforcements still on the road. Three-sided test games that stood
  undecided after half an hour now mostly end within it.
- **Raiders** go out five or six strong (enough to bind into an armoured
  platoon), go for logistics offices first, then post offices, warehouses
  and fuel depots, and shoot up supply trucks they catch in the open.
- **A scout on watch:** the computer (not on easy) keeps one scout car out
  in front, moving between four watch points every minute or so and falling
  back when the enemy comes close. Its guns shell what the scout sees.
- **More buildings, faster lines.** Every further Barracks, Tank Works,
  Construction Yard, Post Office or Logistics Warehouse speeds the line it
  works on by half, up to three times the speed with five; prices stay the
  same. With the new economy a side could earn far more than one line could
  spend (the computer sat on tens of thousands); now income turns into
  armies. The computer adds works and barracks when its money piles up. A
  button's tooltip shows the speed its line is working at.
- **Binding:** vehicles of kinds too few to make a unit of their own now
  bind into one mixed platoon (two scout cars, two half-tracks and a light
  tank, say).
- Saved games are format SIM7; older saves still load.
- `--bench N` plays an `--ai-battle` for N game minutes without drawing and
  prints what each side did every two minutes (income, convoys, army, how
  much of it is bound, whom it fired on); thirty minutes take a few seconds.
  `--ffa` makes every side its own team (`--sides 3` or `4`).

### Milestone 9.9: the mission engine

- **Missions can tell a story as they play.** Radio messages from named
  speakers, typed out at the lower left with a radio sound (L opens the radio
  log); clocks at the top of the screen counting down to what's coming;
  cinematic scenes with black bars, the camera gliding where the mission
  wants it; goals and dangers marked on the ground and the minimap, with an
  arrow at the screen's edge pointing to those out of view; the music chosen
  by the mission when it matters.
- **Set pieces.** Units can be named and made invulnerable, kept from the
  computer, ignored by enemies or locked from their own player's orders,
  from the editor or by a script at any moment, so a mission can set its
  scene (heavy tanks that can't die shelling a village) and then let them
  loose to fight and die when the story says.
- **The computer player takes orders from the mission:** attack this place,
  defend that one, don't build, don't attack yet, attack with half the usual
  force, choose for yourself again. It leaves units a script holds alone. A
  computer side without a base keeps no home guard (it used to keep every
  man at home).
- **A battlefield that opens up:** a mission can confine the battle to one
  area (orders, building and the camera stay inside; the rest of the ground
  is dimmed) and widen it as the operation develops.
- **The trigger language** grows from 12 conditions and 22 actions to 33 and
  62: named units, areas held, structures, health, clocks, counters,
  objectives, difficulty, chance, kills and losses, alliances; patrols,
  garrisons, barrages, alliances made and broken, new logistics points,
  income rates, firing and resetting triggers, survivors carried over by
  campaign flag and more. Any condition can be negated, and a trigger can
  fire on any one of its conditions. Full reference in docs/MODDING.md.
- **Scenario editor:** every new condition and action, in grouped menus and
  written out as sentences; units picked by name or by side and area; a
  *Mission* box in the inspector for names and set-piece switches; five new
  ready-made triggers (a set piece, a hold with a clock, a cinematic
  opening, an enemy attack on an area, the operation widening); a **mission
  debugger** showing every trigger, clock, counter, flag and what each
  computer has been told while the battle runs.
- **Maps of any width and height** (steps of 32 tiles): long strips for
  missions along a road, a coast or a valley. *New...* in the editor takes
  them.
- **Campaign difficulty:** easy, normal or hard on the briefing page. Enemy
  computers play a step easier or harder, and reinforcements marked for it
  come in at 70% / 100% / 135%. Missions can be grouped into acts and say
  which formation the player commands.
- **The Crossing at Dawn**, a short scenario on a 96 × 224 map that shows the
  new pieces at work.
- Saves are SIM8 (older ones still load); save and replay files are version
  2 (older replays still play).

### Milestone 9.8: towns and villages

- **Villages and towns are built the way they stand in Europe:** narrow
  houses wall to wall in rows along the street, lanes leading off it between
  them, blocks closed round a courtyard, the church at the end of its lane on
  a small green, the inn down another, a well, a farm at the end of the
  street with its barn, shed and ricks. A village takes a fraction of the
  ground the scattered hamlets did and has several times as many buildings.
- **The market town** sits where the roads really cross: a paved square with
  the church and the town hall facing each other across it, the inn and the
  market stalls on the other road, both streets lined with houses, blocks
  packed in behind them from the middle outwards, a school, a station and a
  warehouse among them.
- **Five row houses** (one tile each; they join into terraces, round corners
  and round whole blocks with whatever row house stands next door): plastered
  town house, brick shop and lodgings, half-timbered house, mud-brick house
  and a tall mud-brick one. Three or four men each; in the editor with the
  civilian buildings.
- By climate: plaster, brick and half-timber in the west; mud brick in the
  desert, with the odd courtyard villa; in the snow and the jungle, log
  houses and stilt huts stand apart along the street, as close together.
- Every row stands level and close in height to its neighbours, the ground
  eased in round it; lanes, squares and the strip in front of the houses are
  paved, yards are bare earth with a tree or crates; no trees through roofs.
  Nothing is built near the starting areas, logistics points, fords or
  bridges, and no lane or yard is ever shut in.
- Big urban maps keep their city grid.
- Missions whose buildings are all placed by hand start from open country
  (`generate(..., settlements = false)`). All bundled maps rebuilt.
- `--village-demo`: the camera on the biggest settlement (`LEGION_DEBUG_TOWN=1`
  prints a plan of each one).

### Milestone 9.10: the Germany campaign, *The Long Road Home*

- **Twenty-five missions in five acts, July 1944 to June 1948**, replacing
  the three old German missions (Kalach, the Ice Road and the Donets are
  rebuilt as missions 9, 10 and 12). The coup of 20 July 1944 fails; its
  officers fight on from exile as the Free German Army, in the desert beside
  the British, on the Don, in the Alpine valleys, and come home to bring down
  the regency in Berlin. Four formations take turns: Bataillon Brenner,
  Kampfgruppe Sonnenberg, Kampfgruppe Adler and Gruppe Weiss. The Germany
  campaign is the main canon; the British campaign's *Gap at Hellenthal* is
  now dated October 1947 to match.
- **Longer missions that develop.** Every mission has several phases: the
  battlefield opens up, new objectives arrive by radio, allied and enemy
  computer sides attack on cue, set pieces stand invulnerable until the story
  lets them loose. Maps of every shape: 96x320 mountain roads, a 384x96 coast
  road, a 320x256 Berlin. Three-way battles against the Reich and the
  Soviets; garrisons that change sides when the radio tells them to.
- **What you keep matters later.** Campaign flags carry over: the Tiger from
  Kalach, the men who reach the Alpine valleys, the Africa veterans, the
  Mius mutineers, an intact refinery, the battalions that defect, the Elbe
  bridges you save (more British tanks in Berlin).
- **New landmark buildings** for the story, all in the editor: radio mast,
  hangar, transport plane, steel works, ministry, flak tower (Reich, can't be
  built, has to be taken), oil derrick and refinery.
- Briefings for every mission; acts and formations on the Missions page.
- Tests: every mission loads, its script references are sound, its opening
  plays without a loss; a bot plays all 25 through to victory, phase by
  phase, in about half a minute (`LEGION_PLAYTHROUGH=g01,g02` picks some,
  `none` skips).
- Missions are built from code (`make_content content/ ger`, one file per act
  in `tools/campaign_ger_act*.cpp` on the shared `tools/mission_kit.hpp`).

## 0.9.0 – Milestone 9: Britain, sound, tutorial, campaigns (7 Nov 2026)

- **Sound and music**, built for immersion and size. A new audio module in
  the engine mixes up to 72 voices through a large-hall reverb and a limiter.
  Sound follows the camera: fighting in view is loud and sharp; further away
  it fades, dulls and echoes, and zooming out lifts the ear. When the battle
  is away from the camera, a far-off front rumbles in under the ambience.
  Every weapon has its firing and impact sound (rifles, Brens and MG 42s,
  anti-tank weapons, small, medium and large guns, howitzers, rockets),
  plus wrecks burning, buildings collapsing, construction, engines,
  marching men, whistles and the radio when you give orders, and the
  interface. Wind and birds, snow, desert, jungle or ruins by biome.
- **Nine orchestral pieces**, composed for the game: the main theme
  *Legion*, three calm pieces, three battle pieces, a victory fanfare and a
  lament. The music follows the fighting near the camera, with long
  crossfades. Settings has a Sound tab with six volumes. `--no-sound`.
- **Tutorial: Basic Training.** Four short lessons on a training ground,
  first on the main menu: giving orders, cover and armour, digging in, and
  building a base. Hints appear at the top of the screen, the button you
  need glows, and the build options open up as you go.
- **Campaigns.** Germany (*Kampfgruppe Adler*: Kalach Crossing, The Ice
  Road, Breakthrough on the Donets), the Soviet Union (*Guards Rifle Corps*:
  Sokolovo, The Bridgehead, Iron Storm) and Britain (*The Desert Rats*:
  Point 64, Operation Lantern, The Gap at Hellenthal). Each mission has a
  briefing; missions open one after another; progress is kept in
  `progress.json` in the user folder. What you achieve carries over: the
  Tiger that survives Kalach comes back, the six-pounders saved at Point 64
  turn up as Sextons later. A debriefing offers the next mission or another
  try.
- **Twelve skirmish maps**, one for every landscape, with villages and
  hamlets placed, chosen from a new *Map* list in Skirmish (or a new random
  map as before).
- **Scripting for missions** (Script tab and `.lmap`): new conditions *Unit
  count at least*, *Men in cover*, *Order given*, *Campaign flag at least*,
  and *Trigger fired* can wait some seconds; new actions *Show hint*,
  *Highlight interface*, *Lock building*, *Unlock building*, *Set campaign
  flag*. A mission whose script declares victory is no longer won just by
  wiping out an enemy wave. Saves are now SIM4 (SIM3 and SIM2 still load).
- `tools/make_content.cpp` (was `make_scenarios.cpp`) builds the tutorial,
  the campaign missions, the bundled scenario and the skirmish maps;
  `tools/audio/` makes the sound and music. `--campaign id[:mission]` and
  `--mission id:N` open a campaign or start a mission.

- **A third army: Britain** (`gbr`). Fourteen units, mirroring the German and
  Soviet roster with British kit and its own guns: Rifleman (rapid-fire
  Lee-Enfield), Bren Team, PIAT Team, Royal Engineer, Sniper, Dingo Scout
  Car, Universal Carrier, Crusader (6-pounder), Cromwell (75 mm), Sherman
  Firefly and Achilles (17-pounder), Sexton (25-pounder), Churchill (the
  toughest tank in the game) and Construction Lorry; the base under British
  names, with a Pillbox, a 6-pdr Gun Pit, a Vickers Nest and a 5.5-inch
  Medium Gun Emplacement. Eleven new weapons in `weapons.json`.
- **British doctrine** for the computer: an early observation post to bring
  on the guns, Sextons in every attack and an extra gun pit, a trench line
  and wire, big set-piece attacks, falling back sooner. Every side's computer
  now puts up a watchtower by the eighth minute, so heavy tanks, snipers and
  artillery come into its games.
- **Skirmish, the editor's Sides tab, the rules editor and the encyclopedia**
  offer Britain. The sidebar wears service brown and stone with an RAF-style
  roundel. Placeholder art: British soldiers in Brodie helmets and
  battledress; vehicles in plain service brown with the white-red-white
  recognition flash on the German hull shapes (British models to come).
- **Saves carry their unit list** (meta `types`) and are renumbered by id on
  loading, so adding units (a new army, a mod) no longer breaks older saves;
  0.8.0 saves load with the British taken into account.
- `--factions gbr,rus[,ger,gbr]` chooses the armies of an `--ai-battle`.

## 0.8.0 – Milestone 8: creation tools and mods (6 Nov 2026)

- **Mods.** A mod is a folder of rule changes, sprites and scenarios that sits
  on top of the game without changing it. *Main menu → Mods and creation
  tools* lists them: tick, order and **Apply**, and the game reloads its rules
  and art. Mod rule files name only what they change (matched by id; a new id
  adds a unit; `"_remove": true` deletes one); mods can require other mods and
  load after them. A broken mod never stops the game starting. Your own mods
  live in `%APPDATA%\Makorain\LegionClassic\mods\`; the game ships with an
  example, *Veteran Grenadiers*. See docs/MODDING.md.
- **Rules editor.** Every unit, building, weapon and warhead as a form, every
  field explained, changed fields in gold with what they were. It works out
  damage per second against each armour, speed, health per supply, and what
  needs or carries each thing. Changes are checked as you type and go straight
  into the running battle (the one behind the menu, or yours, from the editor's
  Battle tab): units already fighting take their new health, guns and turrets.
  **Save to mod** writes only the differences.
- **Sprite studio.** Every sprite set: units turned through 16 facings and
  animated, in any side's colours on any ground; whole sheets frame by frame;
  hue / saturation / brightness recolouring (winter whitewash, desert sand);
  anchor nudging; export for painting and PNG import, straight into a mod.
- **Saves and replays remember their mods** and a fingerprint of the rules:
  a game made with other mods says which to enable; a replay needs the very
  same rules.
- `--tool rules|sprites|mods` opens a creation tool at start;
  `--mods-selftest` runs the tools through the real game.

## 0.7.8 – Map variety, crash reports (6 Nov 2026)

- **Twelve landscapes for random maps:** river valley, front line river (a
  river between the sides with three fords), confluence, lakeland,
  crossroads (a market town where two roads cross), ridge (high ground
  crossed at passes), marshes (shallow pools men can wade, causeway roads),
  great lake, open steppe (dry gullies), deep forest, hill country and twin
  rivers. Choose one in Skirmish and the editor's New map (*Landscape*), or
  leave it on *Random* and the seed picks one; every seed varies the rest
  (where rivers wind, how many lakes, roads, woods and villages). Rivers bend
  round the starting areas, which stay dry and level; roads ford every river.
- **Crash reports:** a crash writes `legion-crash.txt` and
  `legion-crash.dmp` beside `legion.log`; Windows builds ship
  `LegionClassic.pdb` so reports name the exact place.
- The computer digs its trench line, wire and tank traps even when short of
  supplies, and only where it may build.
- Trench lines join only pieces of the same side.
- **Showcase videos:** `--showcase out.mp4` records a computer battle with a
  camera that follows the fighting (`--showcase-warm`, `--showcase-seconds`).

## 0.7.7 – Playtest rework: trenches, unit cards, bases, computer doctrines, field works (1 Nov 2026)

From the 0.7.6 playtest.

- **Trenches hold men.** Each piece of trench takes up to three men, who drop
  into it and stay there (60 % less damage); move orders don't pull them out.
  **Evacuate** (E or Ctrl+E, or the sidebar button) brings them out. Men in
  trenches show, can be picked and box-selected.
- **Every unit is its own.** Clicking or box-selecting picks just those men or
  vehicles, whatever unit they belong to; **click a unit card** to select the
  whole unit, double-click it to centre on it.
- **Combined units.** Tanks and infantry bound together (Ctrl+B) become a
  mechanised platoon, battle group or armoured regiment, with a bigger fire
  bonus; vehicles alone are named by role (armoured, reconnaissance, tank
  destroyer, artillery battery/battalion/regiment, mechanised).
- **Bigger unit cards** with symbol, name, strength, a health bar and a team
  stripe, stacked neatly; enemy cards show too (Settings → Display toggle).
- **Starting positions** for skirmish: opposite sides (default; teams face
  each other across the map), fixed, or shuffled.
- **Bases laid out as military posts:** a compound with roads and a parade
  ground, barracks and power behind, the depot on the nearest supply point,
  a sandbag line with a gate and MG nests across the front, watchtowers,
  wire and tank traps beyond.
- **Computer player rework.** Each side fights to its own doctrine: the
  Germans build fewer, better units, bind them into battle groups and fortify
  in depth; the Soviets mass riflemen and T-34s, lean on artillery and stream
  reinforcements into an attack. The main force attacks (often by a flank),
  regroups and digs in when hurt instead of running home, then goes again.
  Fast vehicles raid the weakest enemy depots. A home guard mans the base
  trenches and bunkers; damaged vehicles go home for repairs. It expands to
  distant supply points (with MG nests beside them), builds a second yard,
  and digs trench lines, wire and tank traps across its approach. It binds
  its forces into units, so its cards mean something.
- **Fortification art:** sandbags as a low line that joins up into walls;
  barbed wire as a post-and-wire fence; hedgehog tank traps; a smooth
  concrete pillbox instead of the blocky bunker (finer voxels for all field
  works). Supply points are fenced compounds with crates where a depot goes,
  not circles.
- **More buildings:** a railway station, a farmhouse and a school, in towns
  and villages and in the art pack.
- **Live Scenario Editor:** grid painting (G) for exact terrain edges;
  civilian buildings are placed from the Props panel and belong to nobody.
- **Faction colours:** the sidebar and encyclopedia wear field grey for the
  Germans and khaki for the Soviets, with painted stripes and the side's
  emblem (a plain cross; a red star). The menus stay olive.
- Saves are version SIM3; 0.7.6 saves still load. `--side N` watches an
  `--ai-battle` from another side.

## 0.7.6 – Blitzkrieg art pack, new interface, encyclopedia, more content (31 Oct 2026)

- **Blitzkrieg art pack (personal use).** `--import-blitzkrieg <Data folder>`
  reads Blitzkrieg's own models, sprites and textures (released by Nival for
  non-commercial use) and renders an art pack into `content/art/blitzkrieg`:
  26 units, 18 base and civilian buildings, emplacements, fortifications,
  trees and decorations, with winter and desert paint for those maps. Vehicles
  in 16 facings with turrets and a team pennant; infantry with walk, firing
  and falling animations; two-man teams composed. Not committed or shipped
  with the builds (licence); the importer and mapping are. Switch it off in
  Settings → Display.
- **Sidebar redesign** in the period style: steel plates and rivets, a header
  for supplies and power, picture tabs, bigger build buttons grouped under
  headings (Base, Production, Emplacements, Field works, Infantry,
  Specialists, Recon & transport, Tanks, Support…), plate buttons for orders.
- **Encyclopedia** (K / F4, sidebar, main menu): every unit and building with
  picture, numbers and damage a minute against each armour.
- **Script tab:** a quick-start page with ready-made triggers (briefing,
  capture an area, victory, reinforcements, counter-attack, defeat); triggers
  read as WHEN … THEN … sentences, each line opened to edit in place; an
  objectives page with their numbers.
- **New content:** MG nests and howitzer emplacements for both sides; barns,
  sheds, log houses, warehouses, wells and water towers in villages and towns;
  tree stumps, log piles, haystacks, crates and fences on the map. Unit
  descriptions.
- **Art pass:** colour grading per biome and a vignette (Settings →
  Atmosphere); German voxel paint darker, Soviet uniforms khaki; long tracer
  streaks; trenches follow slopes; corpses stay ten minutes (and fall when hit),
  burnt-out wrecks eight.
- Infantry sprites walk on time with each man out of step, aim at their
  target and play the shot when they fire.

## 0.7.5 – Playtest rework: controls, economy, unit organisation, garrisons, fog chips (31 Oct 2026)

From playtest feedback, the changes that are hard to undo come first.

- **Controls:** every key can be rebound (Settings → Controls), saved with
  your settings. WASD scrolls alongside the arrows; commands moved to Ctrl:
  attack-move Ctrl+A (or F), stop Ctrl+S (or X), deploy Ctrl+D (or G), select
  all Ctrl+Shift+A. Ctrl+right-click opens a formation picker (move or
  attack-move in box, line, column, wedge or loose).
- **Fixes:** edge scrolling works over the sidebar and panels; the mouse is
  kept inside the window while playing (screen lock, can be turned off); the
  main menu is centred; a frame rate limiter (default 144, or unlimited) and
  vsync setting; minimap zoom (1×–8×, buttons and wheel); the editor started
  from the main menu no longer leaves the menu open and swallowing input;
  the editor's map size list is fixed; the game info panel is hidden by
  default (I toggles it) and the controls panel shows only on first start.
- **Economy:** oil and supply trucks are gone. Supply points on every random
  map (two by each start, more in the middle); a Supply Depot on one earns
  $600 a minute, anywhere on the map; the yard trickles $120. The computer
  claims the nearest free points. Income shows on the sidebar; points show on
  the ground and minimap. Editor tool to place them.
- **Cheaper infantry and fortifications:** Grenadiers $10 (Riflemen $8), MG
  teams $40, AT teams $50, engineers $30, snipers $80; train one man or a
  fireteam of five. Sandbags and trenches $5, wire $3, tank traps $10.
- **Unit organisation:** fireteams of five form automatically; bind by hand
  (Ctrl+B) into squads (10), platoons (20) and companies (100), or armoured
  platoons (5), companies (15) and battalions (50); Ctrl+U disbands.
  Firepower bonus by size; casualties demote (a company becomes a platoon at
  20); members stay members however far they go. Selecting one selects the
  unit. NATO-style cards with branch and size marks and automatic names;
  hover readout with type, unit and strength.
- **Garrisons:** infantry occupy civilian buildings (6–30 men), bunkers (4) and
  watchtowers (1), take half damage inside and fire out; sandbags go up in
  three stages as more men move in. Men are thrown out, hurt, if the building
  falls. Right-clicking a trench mans the whole trench line.
- **Small arms against armour:** damage is counted in hundredths of a hit
  point, so rifles chip at tanks: about thirty men wear a heavy tank down.
- **Fog chips (R.U.S.E style):** enemy forces detected beyond sight (twice
  each unit's sight) show as stacks of chips: the size gives a rough count,
  the symbol the most valuable unit.
- **Editor:** the unit palette is grouped under headings (infantry, vehicles,
  base buildings, defences, fortifications, civilian buildings); a placement
  grid around the cursor when placing buildings (also from the sidebar).
- Saves from 0.7.0 don't load (the saved state now holds units, garrisons and
  income).
- 71 unit tests (adds fireteams, binding and demotion, garrisons, small arms
  against armour, supply depots).

## 0.7.0 – Milestones 6 and 7: computer player, scripting, saves and replays; art and content (31 Oct 2026)

**Milestone 6: the computer player, scenario scripting, saves and replays**

- Main menu over a live battle between two computer players; skirmish setup
  (map size, biome, seed, supplies, up to four sides: human or computer at
  easy / normal / hard, faction, team); scenario list; load game; replays;
  in-game menu (Esc / F10: resume, save, load, save replay, restart, main
  menu, quit).
- Computer player that plays by the rules, inside the simulation tick (so its
  games replay exactly): power first, then depots, barracks, works and extra
  production; defences; supply trucks per depot; a mixed army at a staging
  point; base defence; growing attack waves that attack buildings directly
  with units that can hurt them; falls back when worn down. Easy, normal and
  hard differ in thinking speed, wave size and fortification.
- Scenario scripting: named areas, triggers (all conditions, then actions,
  once or repeating), 8 conditions and 17 actions (messages, objectives,
  victory / defeat, spawns, supplies, reveal, attack-move / move, change
  owner, kill, switch triggers, hand a side to the computer, camera).
  Objectives shown on screen. Script tab in the editor, editable mid-battle.
- Saves: the full simulation state (every component, paths, vision, script
  progress, the computer players) in compressed `.lsav` files; a loaded game
  continues bit for bit.
- Replays: the starting state plus every command with its tick, in `.lrep`
  files; the last game is kept automatically. Play / pause, 1×–8×, watch any
  side, reveal the map.
- Scenario files v2 store the triggers.

**Milestone 7: art pipeline and content**

- Full roster for Germany and Russia: riflemen, MG teams, AT teams
  (Panzerschreck / anti-tank rifle), engineers, snipers; scout cars,
  half-tracks, light, medium and heavy tanks, tank destroyers, artillery
  (105 mm howitzer / rocket truck), supply and construction trucks. New
  weapons including 37 / 45 / 75 L70 / 85 / 88 / 122 mm guns, heavy MGs,
  scoped rifles and salvo rockets (`burst`: 8 rockets rippled a tick apart).
- Engineers repair friendly vehicles and buildings (right-click), and look
  for damaged ones nearby when idle. The computer keeps engineers at home.
- New detailed voxel art at true scale (vehicles 1/36 tile per voxel,
  soldiers 1/56): sloped or slab armour, tracks with road wheels and turning
  sprockets, return rollers, side skirts, mantlets and muzzle brakes,
  commanders in hatches, fuel drums, tools, spare track links; German
  three-tone camouflage and plain Soviet green; mud, dust, chipped paint;
  plain cross and red star markings; soldiers with helmets, packs, webbing and
  their weapons (MG and AT teams are two men). The baker adds ambient
  occlusion and grain, and bakes on all CPU cores; sprites are trimmed.
- Five biomes for random maps: temperate, winter (snow, snowy pines, frozen
  river), desert (sand, rock, palms, narrow green rivers), tropical (jungle,
  broad muddy rivers) and urban (a street grid of town houses, churches,
  cottages and ruins). Each has its own ground, trees, light and water.
- Civilian buildings (cottage, bombed cottage, town house, church, ruin,
  mud-brick house): neutral, blocking, give infantry beside them 30 % cover,
  attacked only on orders, grey on the minimap. Villages and towns are placed
  on random maps; the editor places them as neutral.
- PNG art pipeline: `--export-sprites` writes every sprite as a PNG with its
  anchor; PNGs in `content/art/` replace generated sprites by name (team
  colour painted in magenta). See `docs/ART_PIPELINE.md`.
- Editor: new maps in any biome with or without villages; new props in the
  palette; civilian buildings always listed.
- A bundled scenario, *Kalach Crossing* (winter): take a village, hold it
  against a counter-attack, destroy the Soviet base.
- `--gallery` lines up every unit and building; `--biome` picks the biome.
- 66 unit tests (adds saves, replays, triggers, the computer player, the
  roster, salvo fire, repairs, biomes, neutral buildings, the bundled scenario).

## 0.5.0 – Milestone 5: Economy, base building and fortifications (31 Oct 2026)

- Economy: supplies from oil. Supply trucks pump oil fields and drive it to an
  Oil Depot; fields run dry. Random maps get mirrored home and contested
  fields. Power stations power the base; low power halves build speed.
- Structures on the tile grid (they block movement and paths go round them):
  Construction Yard, Power Station, Oil Depot, Barracks, Tank Works,
  Watchtower, MG Bunker, Anti-Tank Gun Pit, for Germany and Russia.
- Fortifications: trenches (60 % cover for infantry, join up into lines,
  stop wheeled vehicles), sandbags (40 % cover beside them), barbed wire (stops
  infantry), tank traps (stop vehicles). Dragged out as lines.
- Production: four lines per side (buildings, defences, infantry, vehicles),
  paid as work progresses, with prerequisites, build range, rally points and
  a primary factory. Construction trucks unfold into yards. Selling refunds
  half. A side with nothing left is defeated; victory / defeat banners.
- Classic right sidebar: supplies, power bar, minimap (fog, units, camera,
  click to look, right-click to send), build tabs with progress, READY and
  queue counts, placement ghosts with green / red footprints, sell mode.
- Unit behaviour (playtest feedback): stances (aggressive, hold, hold fire);
  units shot on the march stop to fight back, idle ones go after attackers out
  of reach; Alt+right-click forced march.
- Formations: box, line, column, wedge, loose; right-drag to set the front
  line's position, width and facing; armour in front of infantry in mixed
  groups; units turn to face the front on arrival.
- Pathfinding keeps off riverbanks, cliff edges and building corners.
- Unit scale (playtest feedback): vehicles about 10 % smaller, infantry about
  half their old size, true to life next to tanks, trees and buildings; soft,
  outline-free sprites.
- Structures: build-up fade, dust, smoke and fire when damaged, rubble and a
  burning ruin when destroyed. Enemy structures stay on the map once seen.
- Editor: buildings, defences and fortifications in the palette (with a kind
  filter), oil-field brush (undoable), starting supplies per side.
- Scenario files v2: oil layer and supplies (v1 files still open).
- 61 unit tests (adds structures, production, power, oil, trucks, deploy, sell,
  trenches and cover, defeat, formations, stances, return fire).


## 0.4.0 – Milestone 4: Live Scenario Editor (30 Oct 2026)

- The editor (F2) is now the Live Scenario Editor, in four tabs: Terrain,
  Units, Sides and Battle. Everything works while the battle runs.
- Unit placement for any side from a palette with unit icons: one at a time,
  a brush that paints units over an area, or a formed block of up to 10,000.
  A see-through preview shows facing and where units can't stand.
- Select units of any side; drag to move them; delete, duplicate, kill, stop,
  turn, give to another side, set health. Live inspector shows a unit's
  health, order, route, target and weapon reload, or a breakdown of a group.
- One undo history for terrain and units (100 steps). Unit undo works mid-
  battle and follows units through delete / restore cycles.
- Sides: up to 8, with name, faction, colour, team (allies share vision and
  don't fight), human / computer flag and camera start. Take command of any
  side; Tab cycles through them.
- Battle tools: 105 mm artillery barrage, smite, heal brush; pause and speed;
  snapshot and restore of the whole battle; fog-of-war preview; clear wrecks.
- Scenario files now store sides and the briefing; older maps still open.
- Simulation commands for the editor (exact spawns with a spawn log, edits,
  kill, strike, teams) keep everything deterministic.
- Balance, from playtest feedback: riflemen miss 30 % of shots; tank guns
  reach 9.5–10 tiles, hit harder and switch to high-explosive shells against
  infantry; armour has front / side / rear values (a rear hit knocks out a
  medium tank in one shot); scout cars see farther; allies share vision.
- `--editor-selftest` drives the real editor through place, undo, redo,
  delete, move, give and snapshot, and checks the battlefield after each step.
- 41 unit tests (adds editor commands, teams, artillery, rear armour, HE
  switching, side round-trips, undo actions).


## 0.3.0 – Milestone 3: Pathfinding, combat and fog of war (30 Oct 2026)

- Pathfinding for huge maps: A* over the tile grid per movement type (foot,
  wheeled, tracked) with region labels, so impossible trips are rejected at
  once and clicks on water or cliffs go to the nearest reachable spot. Paths
  are smoothed into straight runs.
- Group orders: one shared route per group, formation slots at the
  destination, and a per-tick search budget so ordering 5,000 units never
  freezes the game. Units that get stuck re-plan; failed searches back off.
- Collision: units keep their spacing (vehicles nearly their full width,
  infantry closer) using a spatial hash; pushes never shove units into water
  or cliffs.
- Combat: weapons, warheads and armour classes from `content/rules/weapons.json`.
  Rifles, machine guns and 75/76 mm tank guns; instant-hit weapons roll for
  accuracy, shells fly, scatter and burst with splash damage.
- Turrets turn independently of the hull, one facing step at a time; tanks
  fire on the move, infantry stop to shoot.
- Orders: attack (chases a moving target), attack-move (stops to fight anything
  on the way, then carries on), move, stop. Right-click an enemy to attack;
  A or Ctrl+right-click to attack-move.
- Fog of war per side: unexplored ground is black, explored ground out of view
  is dimmed, edges fade smoothly. Enemies are hidden and can't be targeted
  unless seen. Tab switches side and view; the editor reveals everything.
- Battle effects: muzzle flashes, tracers, shell bursts with thrown earth and
  sparks, craters and scorch marks, fallen infantry, and burning wrecks
  pouring black smoke before leaving blackened hulks.
- Tanks and scout cars are now baked as separate hull and turret sprites.
- Debug panel: per-step simulation timings, path statistics, reveal map,
  health bars on every damaged unit.
- Performance: a 10,000-unit battle (7,000 infantry, 3,000 tanks) on a
  512 × 512 map averages about 13 ms per simulation tick (66 ms budget).
- 34 unit tests (adds pathfinding, group movement, combat, vision and
  determinism of whole battles).


## 0.2.0 – Milestone 2: Terrain, maps and the editor shell (30 Oct 2026)

- New art direction: gritty and realistic in the spirit of Blitzkrieg.
- Terrain is now a lit height mesh with eight blended ground layers (grass,
  dry grass, dirt, mud, sand, rock, snow, dirt road): procedural seamless
  textures, height-based blending and large-scale tone variation, so no tile
  grid shows.
- Animated water with depth-based colour, shoreline fade and glints; a depth
  buffer lets hills hide what is behind them.
- Random countryside: rolling hills, a winding river in a gentle valley with
  muddy banks, two dirt roads with fords, woods, scrub and rocks.
- Trees, bushes and rocks rebuilt at double detail with soft, supersampled
  edges and no outlines.
- Units and props follow the terrain; mouse picking works on hills; units
  stop at cliffs and deep water (per movement type).
- Map files (.lmap): compressed, versioned, safe against damaged files; store
  terrain, water, props, units and map info.
- Map editor (F2) over the running world: raise, lower, smooth, flatten,
  roughen, paint ground, place and erase props, water level, brush size and
  strength, 100-step undo/redo, new / open / save.
- Maps from 64 × 64 to 1024 × 1024; a 1024 map with 100,000 trees starts in
  about 2 seconds.
- 24 unit tests (map maths, painting, passability, file round-trips and
  corruption, undo/redo across chunk borders).


## 0.1.0 – Milestone 1: Foundations (30 Oct 2026)

- Slave Engine core: deterministic fixed-point maths, integer CORDIC atan2,
  seeded PCG random numbers, entity/component storage with generation-checked
  handles, logging.
- Simulation at a fixed 15 ticks per second: spawn / move / stop / remove
  commands, 16-step visible turning, group moves in formation, state hash.
- Renderer: SDL3 window, OpenGL 3.3 core, instanced sprite batching, team-colour
  shader, chunked terrain, pixel-snapped camera with 0.5× / 1× / 2× zoom.
- Voxel baker: renders voxel models into isometric sprites with three-tone
  shading, lit edges, outline and drop shadow, in 16 facings.
- Placeholder art for Germany and Russia (medium tank, scout car, rifleman),
  trees, pines, bushes, rocks and procedural grass, meadow and dirt tiles.
- Random countryside maps up to 1024 × 1024 tiles.
- Controls: click and box select, double-click select-by-type, right-click move,
  control groups, side switching, pause, game speed, fullscreen, screenshots.
- Debug panel with spawn tools (up to 10,000 units at once).
- 13 unit tests, including a determinism test with 1,000 moving units.
- GitHub Actions: Windows build and tests on every push.
