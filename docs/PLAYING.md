# Playing Legion Classic (build 0.9.0)

Double-click `LegionClassic.exe`. No installation is needed; keep the `content`
and `mods` folders next to the exe.

Windows may show a SmartScreen warning the first time because the game isn't
code-signed yet: choose **More info → Run anyway**.

## The encyclopedia

**K** (or F4, or the button on the sidebar, or the main menu) opens the
encyclopedia: every unit, building and defence of each side with its picture,
cost, armour, speed, sight, and damage a minute against each kind of armour.
With the mouse over a build button, K opens that unit's page.

## What's in this build

The game opens on the **main menu**, over a live battle between two computer
players on a random map.

- **Tutorial: Basic Training.** New to the game? Start here: four short
  lessons (giving orders, cover and armour, digging in, building a base).
  Hints appear at the top of the screen and the button you need glows.
- **Campaigns.** Three campaigns of 25 missions each, five acts apiece, four
  formations taking turns:
  - **Germany, *The Long Road Home*** (the main story): from the failed coup of
    July 1944 to the fall of the regency in Berlin in 1948.
  - **Britain, *Hold Fast*** (the same war): the cities of the Low Countries
    held at a terrible price, Libya beside Sonnenberg's Germans, Norway and
    Denmark, then over the border with allies to the armistice on Lüneburg
    Heath. Several missions show a German one from the other side.
  - **The Soviet Union, *The Road West*** (a what-if): the ring at Morozovsk
    holds, the coalition's army group surrenders, and the Red Army drives
    across the Dnieper, through Poland and over the Oder to Berlin and the Elbe.
  Read the briefing, then Begin. Missions open one
  after another, and what you achieve in one can help in a later one (a tank
  that survives comes back, men you save fight again, a bridge you take
  brings more allies).
  Progress is kept in `progress.json` in the user folder; *Start again* on a
  campaign's page forgets it. Choose **easy, normal or hard** on the briefing
  page: it sets how many reinforcements the enemy brings and how sharp the
  enemy computer plays.
- **What a mission can do.** Missions tell their story as they go: radio
  messages from your officers appear at the lower left (press **L** for the
  radio log), a clock at the top of the screen counts down to what's coming,
  goals and dangers are marked on the ground and the minimap (an arrow at the
  screen's edge points to the ones out of view), and the battlefield can open
  up as the operation develops: ground outside the current area of operations
  is dimmed, and you can't send units or build there yet. During a scene with
  black bars the camera is the mission's; Esc and pause still work.
- **The Crossing at Dawn** (Scenarios): a short mission that shows all this.

- **Skirmish.** Pick one of twelve ready-made **maps** (one for every
  landscape, villages placed), or a new random map: then pick a map size, a biome (temperate, winter, desert, tropical
  or urban), a seed, the starting supplies and up to four sides. Each side is
  you or the computer (easy, normal or hard, and for the computer its
  **personality** - see *The computer player*), its army, on a team of
  your choice. **Landscape**: river valley, front line river, confluence,
  lakeland, crossroads, ridge, marshes, great lake, open steppe, deep forest,
  hill country or twin rivers, or *Random* to let the seed pick (the menu
  shows which). **Starting positions**: *Opposite sides* (the default: teams
  face each other across the map, as in Company of Heroes), *Fixed* or
  *Shuffled*. Every side starts with a base laid out like a military post (a
  compound with a parade ground, barracks, power, a post office and a
  logistics warehouse, sandbags and MG nests across the front, wire and tank traps
  beyond) and a small force on its parade ground; villages and towns stand
  between them.
- **Play a scenario.** Missions that come with the game (*Kalach Crossing*:
  take a village in the snow, hold it, then destroy the Soviet base) and any
  map you saved in the editor.
- **Mission Maker** (9.21): make missions and campaigns. A wizard builds a
  mission from a template (attack, defend, hold until relieved,
  breakthrough, escort, beach landing, raid, last stand); triggers read as
  sentences whose gold words are picked from lists; phases are columns on a
  board; Test plays it and F2 comes back. **Help → Take the tour** shows you
  round. The guide: [`MISSION_MAKER.md`](MISSION_MAKER.md).
- **Load game**, **Replays**, **Scenario editor** (opens the editor on a fresh
  map) and **Quit**.
- **Campaigns** come as packs made with the Mission Maker: put one in the mods
  folder and switch it on under *Mods and creation tools*. (The campaigns of
  9.10-9.12 are shelved for now.)

**Checkpoints.** In a mission with phases the battle is kept as each phase
begins; after a defeat you can restart from that checkpoint instead of from
the beginning.

In a game, **Esc** (or F10) opens the menu: resume, save, load, save a replay
of this game, restart, back to the main menu, or quit. **Tab** switches the
side you command, and **F2** opens the Live Scenario Editor while the battle
keeps running.

### The computer player

The computer plays by the same rules you do: it pays for everything and only
gives ordinary orders. Each side fights to **its own doctrine**:

- **Germany** builds fewer, better units (its tanks and tank destroyers
  first), digs a trench line and wires the approach, and sends
  reinforcements forward as bound units.
- **Russia** masses riflemen and T-34s, leans on artillery, attacks with bigger
  forces and feeds new troops into an attack as they arrive.
- **Britain** is methodical: an observation post goes up early to bring on the
  Sextons and an extra 5.5-inch gun pit, the front is dug in and wired, and it
  waits to attack with bigger set-piece forces than the others, falling back
  sooner to save lives (it regroups at 40% of its strength, the others at 30%).
  Bren teams and carriers are its favourite light kit.

**How it fights (since 9.20): fronts, not one blob.** At the start it reads
the map for the ways to your base - a different crossing, pass or lane each,
up to two on small maps, three on most, four on big ones (one on easy) - and
treats each as a **front**. While it builds up its strength it holds a line
on every front; once strong enough it goes over to the **offensive**: a
**main effort** on one front (or on all of them, for the broad-front kinds),
the others **held** - often a battle of attrition, guns against guns - and a
**raid** down a flank. A raid nobody spots can reach your base. A front that
breaks through pushes on to your base or swings into the flank of a
neighbouring front that is stuck; a front that is losing pulls back to its
last line and gets the next reinforcements; an offensive that has been bled
white goes back to holding while the next one is built up.

**Infantry and armour are never bound together.** Its army is dealt out as
**task groups of one kind each**: infantry lines (the backbone - they
advance in bounds, take ground, hold it in houses and trenches), armour
groups that move at their own speed (they wait behind the infantry while the
guns prepare an assault, then go in from the side; on a holding front they
counter-attack whatever pushes onto the line), batteries that stand behind
the line in range and shell what the front can see (before every assault,
and all the time where the front is stuck), raiding parties of fast
machines, and a reserve of armour kept back for an attack on its base or a
front that gives way. Its call-ins go where the commander wants them: on the
enemy in front of an assault about to go in, else on a stuck or losing front.
On islands and beachheads, where the way over is by water, its infantry
board amtracs and are put ashore. Men in spider holes use the tunnels: a hole
about to be overrun empties underground into a quiet one, and an empty hole
you walk past fills with men who come up beside you unseen.

**Personalities.** Each computer side keeps to one way of war, chosen in the
skirmish menu beside its army (or *Random*: one its army favours - the
Germans lean to Blitz and Combined arms, the Soviets to Broad front,
Artillery and Infantry, the British to Artillery, the Americans to Air power,
the French to Raider, the Japanese to Infantry and Defence in depth):

- **Combined arms** - one main effort, the other fronts held, a raid on a
  flank. The all-rounder.
- **Blitz** - tanks massed on the weakest front, fast and deep, little
  patience; it pushes on to your base or swings into your flank.
- **Broad front** - pressure on every front at once, artillery duels, a slow
  grinding advance.
- **Raider** - many small raids and feints after your supply lines and your
  base, raids by infantry too; it avoids fair fights.
- **Defence in depth** - digs in and lets you break on its lines, then
  counter-attacks with a big armour reserve.
- **Artillery** - guns before everything; every push goes in behind a long
  barrage.
- **Infantry** - masses of cheap infantry, ambushes (men lying low in the
  woods hold their fire until you are close), attacks on many fronts.
- **Air power** - wins through call-ins: a liaison post early, strikes
  before every assault.

A **scout car** watches the fronts in turn (so a raid coming down one is
seen), falling back when the enemy comes close; what it sees, the guns can
shell. A **home guard** mans the base's trenches and bunkers, and damaged
vehicles go home for repairs. Its units are bound too - squads and platoons
of men, platoons of tanks - so most of its army carries the firepower bonus
of a unit, but never men and machines in one.

**With several enemies** (every side for itself) it takes the **nearest as its
main enemy** and keeps its fronts on that one until it is beaten, then
turns on the next nearest. Meanwhile its **raiding parties take the other
sides in turn**, a different one each time they set out, so nobody is left in
peace. It keeps **expanding**: post offices, warehouses and a fuel
depot behind its headquarters, a **party of infantry sent to take the nearest
free logistics point** (and an MG nest beside each office it wins), lost
supply trucks replaced, and later a second Construction Yard on a quieter
part of the map, which lets it build more of each. When money piles up
faster than it can spend it, it puts up more Tank Works and Barracks to speed
its lines. **Easy** thinks slowly, fights on one front and attacks with small
forces without waiting for its guns; **hard** thinks fast, fortifies more,
times its assaults with its guns and strikes, and attacks sooner and harder.
You can hand any side to the computer in the editor's Sides tab, even
mid-battle.

### Saving, loading and replays

- **Save** from the in-game menu at any moment; **Load game** lists your saves
  with their date and game time. A loaded game carries on exactly as it was.
- **Replays.** Every game is recorded. *Save replay* in the in-game menu keeps
  it; your last game is always kept as `last_game`. A replay plays the battle
  back exactly as it happened: Play / Pause, speed 1× to 8×, **Tab** to watch
  another side, **V** to reveal the whole map. (A game you changed with the
  editor while playing can't be replayed, because the editor's changes aren't
  part of the record.)
- Saves (`.lsav`), replays (`.lrep`) and your maps (`.lmap`) live in
  `%APPDATA%\Makorain\LegionClassic\` (`saves`, `replays`, `maps`).

### Multiplayer

- **Multiplayer** on the main menu. Type your name, then either **Host**
  (others join you) or type the host's address and **Join**. Games on your
  own network appear in the list by themselves: click **Join**.
- **Over the internet** the host forwards UDP port 47800 on their router
  to their computer and tells the others their public address (or everyone
  uses a VPN such as Tailscale or ZeroTier, then it works like a LAN). A
  different port: change it before hosting, and join with `address:port`.
- **The lobby.** The host chooses the map size, landscape, seed and
  supplies, and what each of the four sides is: closed, open for a player,
  or a computer (easy, normal, hard), and the teams. Each player picks an
  open side and an army (or watches), and presses **Ready**. When everyone
  is ready the host presses **Start the battle**. Chat at the bottom.
- **Everyone needs the same version and the same mods** (the lobby refuses
  a player whose rules differ, and says so). A password is optional.
- **In the battle:** **Enter** opens the chat line (Enter sends, Esc closes);
  **P** pauses for everyone and anyone can go on; the game speed is fixed;
  saving, the editor and console cheats are off. The bottom-left corner
  shows your ping (the host sees the players and the delay).
- **When something goes wrong:** if a player's computer is slow, everyone
  waits for it with a banner saying so; if a player's connection drops, the
  others play on and the player is brought back into the battle when the
  connection returns (within two minutes). If the computers ever disagree
  about the battle, the out-of-step one is sent the host's battle and play
  goes on (the log says which part of the battle differed - please report
  it).
- **Dedicated server:** `LegionServer` (next to the game) hosts without
  playing: `LegionServer --name "Friday battles" --password tiger`. The
  first player to join leads the lobby and starts the battle. Options:
  `--port`, `--max`, `--mods a,b`, `--no-lan`; `--help` lists them.

### The armies

Every army fields the same kinds of unit, built its own way: German armour is
boxy and camouflaged in three colours, Soviet armour sloped and plain green,
British armour plain service brown with the white-red-white recognition flash
(British soldiers wear the flat Brodie helmet), American armour olive drab
with the white star (GIs in M1 helmets), Commonwealth armour olive green under
the maple leaf, French armour American olive drab under the cross of Lorraine,
Japanese armour khaki-brown under camouflage with the hinomaru (Type 90
helmets), the US Marines' olive drab with their helmets in camouflage covers. The table gives German / Soviet figures; the British
differences follow it.

**Bases abroad and at home** (9.20). An army fighting far from home lives
under canvas: its headquarters is a wall tent with the national marking on
the roof and a radio lorry under a camouflage net, its barracks squad
tents, its fuel depot drums and cans in sandbagged bays under nets, its
tank workshop a canvas fly over a tank and an A-frame hoist, its bunkers
sandbags and logs. At home, or where it has held the land for years, the
same buildings stand in brick and concrete. The Americans, the Marines and
the Commonwealth camp everywhere; the British everywhere but the desert
(Egypt was their base for decades); the Germans in the desert (the Afrika
Korps, under sand-coloured canvas); the Soviets only far from the Eastern
Front; the French only in the snows of the east; the Japanese, long
garrisoned in China and on the islands, build. The buildings cost and do
the same either way.

![Field camps of the US Army, the Afrika Korps and Britain, and Japan's established base in the jungle](images/field_camps.jpg)

| Unit | Built at | Cost | Notes |
| --- | --- | --- | --- |
| Rifleman / Grenadier | Barracks | 9 / 8 | Cheap, hit 7 shots in 10. Only scratch armour: it takes about thirty of them to wear down a heavy tank. |
| MG Team | Barracks | 40 / 36 | A heavy machine gun: shreds infantry at 6.5 tiles. |
| AT Team | Barracks | 50 | Panzerschreck (Germany: big hit, short range) or anti-tank rifle (Russia: longer range, small hits that only bite on light armour and flanks). Hunts tanks from cover. |
| Engineer (Pioneer / Sapper) | Barracks | 30 | Unarmed. Repairs friendly vehicles and buildings: right-click them; idle engineers repair anything damaged nearby. In a bunker, tower, trench or wall of sandbags they keep it, and the field works right round it, in repair. |
| Sniper | Barracks (needs a Watchtower) | 80 | Sees 11 tiles, kills a man with almost every shot at 9.5 tiles. |
| Scout Car | Tank Works | 400 | Fast, sees far: spots for the guns. Thin-skinned (80 hit points). |
| Half-track | Tank Works | 450 | Quick, machine gun on a pivot; proof against rifles for a while, not against any gun. |
| Light Tank | Tank Works | 550 | 37 / 45 mm gun. Fast and cheap, a quarter of a heavy tank's health; its gun does little to a medium tank's front and next to nothing to a heavy's. |
| Medium Tank | Tank Works (needs a Logistics Warehouse) | 850 / 800 | The backbone: 75 / 76 mm gun, HE against infantry. Half a heavy tank's health; needs numbers or a flank against a heavy. |
| Tank Destroyer | Tank Works (needs a Logistics Warehouse) | 1100 / 1000 | No turret, heavy armour, a long gun that goes through a heavy tank's front. Must turn to fire. Two of them beat a heavy tank. |
| Artillery | Tank Works (needs a Watchtower) | 1200 | Germany: 105 mm howitzer (28 tiles). Russia: rocket truck firing salvoes of 8 rockets (24 tiles) that blanket an area. Needs spotters; dies to anything that reaches it. |
| Heavy Tank | Tank Works (needs a Strategic Fuel Depot and a Watchtower) | 2000 | 88 / 122 mm gun at 10.5–11.5 tiles, armour that shrugs off light guns and blunts medium ones: it falls to numbers, to tank destroyers, or to a shot from behind. |
| Construction Truck | Tank Works | 3000 | Unfolds into a new Construction Yard. |
| Volkssturm / Conscripts / Recruits | Post Office | 4 / 3 / 4 | Levy infantry: an old rifle, 55 health, slow and wild shots at 4.5 tiles. Weak one by one, cheap enough to mass: for holding trenches, taking logistics points and soaking up fire. Click for one, Shift-click for five. |
| Supply Truck | Logistics Warehouse | 300 | Unarmed. Runs between a logistics office and your headquarters with 400 supplies a trip. A new one goes to whichever office is short of a truck. |

**The British** build the same base under their own names (Drill Hall, Tank
Workshop, Observation Post, Pillbox, 6-pdr Gun Pit, Vickers Nest,
Slit Trench, Dannert Wire, Anti-Tank Cubes) and field:

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| Rifleman | Rifleman | 10 | The Lee-Enfield fires faster than other rifles (1.3 s against 1.5 s). |
| Bren Team | MG Team | 40 | Lighter than an MG 42 or a Maxim (6 tiles) but more accurate and quicker on its feet. |
| PIAT Team | AT Team | 50 | Short (4 tiles), slow to reload, hits hard enough for side and rear shots. |
| Royal Engineer | Engineer | 30 | As the others. |
| Dingo Scout Car | Scout Car | 400 | The fastest thing on wheels. |
| Universal Carrier | Half-track | 400 | Cheaper and quicker than a half-track, thinner skinned. |
| Crusader | Light Tank | 600 | A 6-pounder: the best gun on a light tank. |
| Cromwell | Medium Tank | 850 | Fast, with a dual-purpose 75 mm: good HE, weaker AP than the German 75. |
| Sherman Firefly | Tanks (needs a Strategic Fuel Depot and an Observation Post) | 1150 | A Sherman with the 17-pounder: the British answer to heavy tanks. |
| Achilles | Tank Destroyer | 1050 | The 17-pounder in an open turret on a fast, thin hull. |
| Sexton | Artillery | 1100 | A 25-pounder: 26 tiles, fires every 4 s (the German 105 every 6.3 s). |
| Churchill | Heavy Tank | 1800 | The toughest thing on tracks (720 hit points), very slow, only a 75 mm gun. |
| Construction Lorry | Construction Truck | 3000 | Unfolds into a Construction Yard. |

The British *Medium Gun Emplacement* mounts a 5.5-inch gun: 38 tiles, the
longest reach on the field.

**The United States** (9.16) build in olive drab under the white star:
Quonset Barracks, Ordnance Depot, Army Post Office, Quartermaster Depot, Air
Support Party, Foxholes, Concertina Wire, Hedgehogs, a .50 cal Nest and a
155 mm Howitzer Pit. Their computer player fights with **firepower**: guns and
rockets in every attack, air support early and often, armour in mass, few
field works.

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| GI Rifleman | Rifleman | 12 | The semi-automatic M1 Garand: a little less per round, many more rounds. |
| BAR Team | Infantry | 35 | A Browning Automatic Rifle that keeps up with the riflemen: the squad's base of fire. |
| .30 cal Team | MG Team | 40 | A tripod machine gun: holds a line against infantry. |
| Bazooka Team | AT Team | 45 | Light and quick to reload, deadly from the side. |
| Combat Engineer, Sniper | Specialists | 30, 80 | As the others. |
| M8 Greyhound | Scout Car | 450 | Six wheels and a 37 mm gun: kills other scouts. |
| M3 Half-track | Half-track | 450 | A .50 calibre on a ring mount: murder on men and lorries. |
| M5 Stuart | Light Tank | 550 | Fast and reliable, 37 mm. |
| M4 Sherman | Medium Tank | 850 | Reliable, good HE; needs numbers or a flank against heavy armour. |
| Sherman (76 mm) | Tanks (needs a Fuel Dump) | 1100 | The longer gun in a bigger turret. |
| M18 Hellcat | Tank Destroyer | 1000 | The fastest tracked vehicle on the field, 76 mm in an open turret; can't take a hit. |
| M36 Jackson | Support (needs a Fuel Dump and an Observation Post) | 1400 | A 90 mm in an open turret: deals with any tank at range. |
| M7 Priest | Artillery | 1150 | A 105 mm howitzer that keeps up with the armour. |
| Calliope | Support (needs a Fuel Dump and an Observation Post) | 1550 | A Sherman with sixty rocket tubes: twelve rockets at once over 22 tiles, then a long reload. |
| M26 Pershing | Heavy Tank | 2000 | A 90 mm gun, thick front, a medium's speed. |
| Long Tom | Support (needs a Fuel Dump and an Observation Post) | 1800 | The 155 mm gun behind its tractor: 42 tiles, the longest reach on the field; slow and blind. |
| Replacements | Post Office | 4 | Levy infantry. |

Call-ins: Lightning reconnaissance, Thunderbolt rockets, Flying Fortress
carpet bombing (four bombers, heavy bombs: keep your men clear), Mustang
strafing, an airborne drop, Skytrain supplies, a US Navy destroyer and a
Higgins boat landing.

**The Commonwealth** (9.17) is the British army's cousins: Canadians,
Australians, the Indian Army's Gurkhas and machine-gunners, South African
armoured cars. Its base is the British one under other names (Depot Hut Lines,
Field Post Office, Ordnance Depot, RCAF Forward Control); its armour is olive
green under the red maple leaf, its soldiers in Brodie helmets and khaki
slouch hats. Its computer player is an **infantry army that works at night**:
big infantry attacks with Kangaroos beside them, and it goes in sooner once
darkness or bad weather hides it (with *night and weather* on in the skirmish
options).

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| Canadian Rifleman | Rifleman | 10 | The British regular with the Lee-Enfield. |
| Australian Infantry | Infantry | 13 | The Owen gun: deadly up close, short-ranged; sees a little further at night. |
| Gurkha Rifleman | Infantry (needs an Observation Post) | 18 | Tough, night-trained (keeps most of his sight in the dark) and the **kukri charge**: forty per cent faster, deaf to fire, half as hard again at close quarters. |
| Vickers Team | MG Team | 45 | A water-cooled heavy machine gun: slow, reaches further than a Bren. |
| PIAT Team, Sapper | AT Team, Engineer | 50, 30 | As the British. |
| Marmon-Herrington | Scout Car | 450 | A South African armoured car with a 2-pounder. |
| Wasp | Half-track (needs an Observation Post) | 550 | A carrier with a **flamethrower**: four tiles, and trenches, sandbags, digging in and buildings give no protection from it. |
| Kangaroo | Recon & transport (needs a Logistics Warehouse) | 650 | A turretless Ram: medium armour and a machine gun, and **infantry beside it (two tiles) take a third less damage**. |
| Ram II | Tanks (needs a Logistics Warehouse) | 700 | The Canadian cruiser: a 6-pounder in a cast hull, cheaper than a Sherman. |
| Grizzly | Medium Tank | 850 | The Canadian-built Sherman, 75 mm. |
| Sherman Firefly | Tanks (needs a Fuel Depot and an Observation Post) | 1150 | The 17-pounder: the Tiger-killer. |
| Sexton | Artillery | 1100 | The 25-pounder on a Canadian Ram chassis. |
| Reinforcements | Post Office | 4 | Levy infantry. |

Call-ins: an RCAF Spitfire over the target, Typhoon rockets, a Halifax raid,
Spitfire strafing, the Canadian paratroopers, Dakota supplies, a Canadian
destroyer and an assault landing with Wasps.

**France** (9.17) is the Free French: American vehicles and uniforms under the
cross of Lorraine, with the Foreign Legion, Moroccan goumiers and the tanks of
1940 brought back into the fight. Its base is the American one under French
names (Caserne, Casemate, Air Liaison Post). Its computer player fights in
**mobile columns**: half-tracks, armoured cars and Shermans together,
reinforcements fed into an attack already under way, little digging.

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| Fusilier | Rifleman | 11 | The M1 Garand, like a GI. |
| Legionnaire | Infantry (needs an Observation Post) | 16 | The white kepi: more health than any rifleman, rally and dig in. |
| Goumier | Infantry | 13 | Fast, night-trained, and the **raid**: a rush with the knife, sixty per cent faster, deaf to fire, hard at close quarters. |
| FM 24/29 Team | MG Team | 38 | The French light machine gun: keeps up with the section. |
| Bazooka Team, Sapeur | AT Team, Engineer | 45, 30 | As the Americans. |
| M8 Greyhound, M3 Half-track | Scout Car, Half-track | 450 | The spahis' cars and the marching regiments' half-tracks. |
| Somua S35 | Tanks (needs a Quartermaster Depot) | 650 | The best tank of 1940: a cast hull and a good 47 mm. |
| M4A2 Sherman | Medium Tank | 850 | The 2nd Armoured Division's Shermans. |
| M10 Wolverine | Tank Destroyer | 950 | A 3-inch gun in an open turret. |
| Char B1 bis | Heavy Tank | 1500 | A 75 mm in the hull and a 47 mm in the turret, thick armour, very slow. |
| M7 Priest | Artillery | 1150 | The 105 mm that keeps up with the columns. |
| FFI Volunteers | Post Office | 4 | The Resistance joining the army: levy infantry. |

Call-ins: a Lightning of the 2/33 over the target, Thunderbolt rockets, a
Marauder raid, Spitfire strafing, an SAS drop, Dakota supplies, a French
cruiser and a landing in force with goumiers.

Neither army has voices of its own yet: both use the British voice set until
freely licensed (CC0 / CC BY) recordings are found.

**Japan** (9.18) is an infantry army of the jungle and the night. Its armour is
light and khaki-brown under green and earth camouflage with the hinomaru, its
soldiers in Type 90 helmets with their cloth neck flaps; its base is the British
pattern under Japanese names (Arsenal, Lookout Tower, Log Bunker, Liaison Post),
and it digs **spider holes**. Its infantry have **resolve** (9.20): they shrug
off two-fifths of the suppression and of the morale loss others suffer under
fire (the Naval Landing Force half), so they keep their heads up and fight on
where others go to ground or break. Its computer player builds mostly
infantry, goes in at night, charges with the banzai over the last few tiles,
and digs in and hides everywhere it holds.

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| Infantryman | Rifleman | 8 | The Arisaka; tough (115 health), night-trained, and the **banzai charge**: seventy per cent faster for eight seconds, deaf to fire, half as hard again at close quarters. |
| Naval Landing Force | Infantry (needs a Lookout Tower) | 13 | Picked men with submachine guns; banzai. |
| Type 92 Machine-Gun Team | MG Team | 38 | Slow-firing, steady and accurate, seven tiles. |
| Grenade Discharger Team | Infantry | 35 | The "knee mortar": lobs grenades nine tiles over cover and into foxholes. |
| Lunge Mine Man | AT Team | 16 | A shaped charge on a pole: goes through any armour - and **the man dies with it**. |
| Satchel Charge Team | Infantry (needs a Lookout Tower) | 30 | Leaves a charge on a tank, a bunker or a gun that lets him close. |
| Engineer | Engineer | 30 | As the others; also digs spider holes. |
| Tree Sniper | Sniper (needs a Lookout Tower) | 80 | In woods and jungle **he stays hidden when he fires**: only men within three tiles, or scouts, find him. Night-trained. |
| Type 97 Te-Ke | Scout Car | 380 | A tracked tankette with a 37 mm. |
| Type 1 Ho-Ha | Half-track | 420 | A machine gun and thin plates. |
| Type 95 Ha-Go | Light Tank | 450 | Quick and reliable, 37 mm; nothing against a Sherman's front. |
| Type 97 Chi-Ha | Medium Tank (needs a Supply Depot) | 620 | The Shinhoto with the 47 mm: hurts a Sherman from the side. |
| Type 1 Ho-Ni I | Tank Destroyer (needs a Supply Depot) | 800 | A 75 mm in an open casemate: keep infantry away from it. |
| Type 92 10 cm Gun | Artillery (needs a Lookout Tower) | 950 | 32 tiles behind its tractor. |
| Reservists | Post Office | 4 | Levy infantry, night-trained, banzai. |
| **Spider Hole** | Field works (needs a Barracks) | 25 | A covered hole for two men (70 % cover). **The enemy sees neither it nor the men in it** until he comes within two tiles, a scout looks at it, or they open fire. Holes within 14 tiles of each other are **joined by tunnels**: men in one ordered into another (right-click it) go underground and come up there, unseen; they can't fire until they have crawled the distance. |

Call-ins: Dinah reconnaissance, Val dive-bombing, a Betty raid, Zero strafing,
the Teishin paratroopers, Ki-57 supplies, an Imperial Navy destroyer and a
Daihatsu landing of the naval landing force with a Ha-Go.

**The US Marines** (9.18) are the American army's cousins for the Pacific:
American kit in sage-green herringbone twill, M1 helmets in **camouflage
covers**, and amphibians. Their base is the American one under Marine names
(Tent Camp, Motor Pool, Shore Party Dump, Coconut-Log Pillbox). Their
computer player makes **amphibious assaults**: the navy's guns and the air wing
first, then infantry with flamethrowers and demolitions alongside the tanks.
Marine infantry have **resolve** (9.20): they shrug off three-tenths of the
suppression and morale loss others suffer under fire.

| Unit | Slot | Cost | Notes |
| --- | --- | --- | --- |
| Marine Rifleman | Rifleman | 9 | The Garand; a little tougher than a GI. |
| BAR Team, .30 cal Team, Bazooka Team | Infantry | 32, 36, 45 | As the Army's (a little cheaper, 9.20). |
| Flamethrower Team | Infantry | 40 | An M2 flamethrower: three tiles, and no cover helps against it - spider holes, bunkers and caves included. |
| Demolition Team | Infantry (needs an Observation Post) | 35 | Satchel and pole charges for bunkers and tanks. |
| Pioneer, Scout-Sniper | Specialists | 30, 80 | As the others. |
| **LVT-4 Amtrac** | Recon & transport (needs a Shore Party Dump) | 520 | **Swims**: crosses the sea, lagoons and rivers of any depth. **Carries six men** - right-click it with infantry selected to board; *E* (evacuate) puts them out, but only where there is dry ground beside it. Men beside it take a quarter less damage. Sunk at sea, it takes its men with it; knocked out ashore, they bail out hurt. |
| LVT(A)-4 Amtank | Tanks (needs a Shore Party Dump) | 620 | An amtrac with a 75 mm howitzer in an open turret: swims in with the first wave. |
| M4A2 Sherman | Medium Tank | 800 | Planks on the sides against hand-placed charges, wading trunks. |
| M4A3R3 Zippo | Tanks (needs an Observation Post) | 880 | A flame gun in place of the 75: five tiles of burning fuel. |
| M3 75 mm GMC | Support | 700 | A field gun on a half-track: the Marines' tank destroyer. |
| M7 Priest, M8 Greyhound, M3 Half-track | | | As the Army's. |

Call-ins: Avenger reconnaissance, Corsair rockets, Dauntless dive-bombing,
Hellcat strafing, a Paramarine drop, Skytrain supplies, a **battleship
bombardment** (longer and heavier than a destroyer's) and an **amtrac wave**
(the amtracs stay ashore with the company).

**The Pacific look** (9.18): on tropical maps the US Army wears its jungle
kit too - herringbone-twill green and camouflage helmet covers. (An army's look
for one kind of country is data: `biomeLooks` in `factions.json`.)

### Biomes, villages and towns

Random maps come in five biomes, each with its own ground, trees and light:

- **Temperate**: green fields, oak and pine woods, a river, villages of houses in rows.
- **Winter**: deep snow, snowy pines and dead trees, a frozen river.
- **Desert**: sand and gravel, rock outcrops, palms along a narrow green river,
  mud-brick houses.
- **Tropical**: dense jungle with **undergrowth that hides men like a wood**,
  palms, broad muddy rivers, **swamps** of shallow pools and mud, stilt-house
  hamlets. Nearly half the random tropical seeds give a **Pacific landscape**
  (9.18): an **island** ringed by beaches, an **atoll** - a ring of coral round a
  lagoon, reef flats outside that men wade and tracks cross, channels across the
  ring, a causeway over the lagoon - or a **beachhead** with the sea along the
  west edge. Coral-sand beaches, palms along the shore, open sea for the ships
  and the landings. (These three landscapes can be picked for any biome in the
  skirmish setup.) Four Pacific skirmish maps: Betio Atoll, Peleliu, Guadalcanal
  and Bougainville.
- **Urban**: a grid of streets filled with town houses, churches, cottages and
  ruins, debris everywhere.

Houses, churches and ruins belong to nobody. They block movement and line of
advance like any building, **infantry beside them take 30 % less damage**, and
nobody shoots them unless ordered to (right-click one to shell it). They show
grey on the minimap.

### The economy

- **Supplies** ($, top of the sidebar, with your income a minute beside it) pay
  for everything. Your Construction Yard brings in a trickle ($120 a minute).
- **Three buildings earn a steady income**, each more than the last, and each
  construction yard you own allows only so many of them (the button shows how
  many stand out of how many you may have):

  | Building | Cost | Income a minute | For each yard | Also |
  | --- | --- | --- | --- | --- |
  | Post Office | 400 | 180 | 3 | Calls up levy infantry (Volkssturm, Conscripts, Recruits). |
  | Logistics Warehouse | 900 | 360 | 2 | Builds supply trucks. Friendly units within 14 tiles fire a tenth faster. Needed for the Tank Works and medium tanks. |
  | Strategic Fuel Depot | 1600 | 720 | 1 | Needed for heavy tanks. |

  A second Construction Yard doubles what you may build, which is the reason
  to expand.
- **Logistics points** are where the big money is. A map has only a few (two
  to a dozen, by its size), scattered at random, far from every base and from
  each other, in pairs mirrored through the middle of the map so that in a
  duel neither side has them nearer. They show as LOGISTICS POINT on the
  ground and as gold squares on the minimap.
  - **Taking one:** put armed troops within about three tiles of it and keep
    the enemy away. After **twelve seconds** held alone (a bar under the label
    fills in your colour; nobody gains while both sides are there, and the
    hold lapses when you leave) a **Logistics Office** goes up in the compound
    and **three supply trucks** arrive with it.
  - **Convoys:** the trucks load at the office (twelve seconds), drive to your
    nearest Construction Yard and pay in **$400 each**, then go back for
    more: a figure floats up over the yard and a till rings. A point near
    your base pays faster than a far one; all of them pay more than any
    building.
  - **Losing it:** the office (700 health) and the trucks (110, unarmed) can
    be destroyed. Kill the trucks and the money stops until they are
    replaced: build Supply Trucks at a Logistics Warehouse; each goes to an
    office that is short of one (or right-click an office with trucks
    selected). Destroy the office and the point is free again for whoever
    holds it next; trucks left without an office wait, and take up with the
    next office you win. You can build defences beside an office.
  - A truck you move by hand goes back to its run eight seconds after it
    stops.
- **Power.** Most structures use power; Power Stations make it (the bar under
  your supplies). Short of power, everything takes twice as long to build.
- **Building.** On the sidebar's **Build** tab, click a structure. It is paid
  for as it goes up; when it says READY, click it again and put it down near
  your other structures (a green footprint means it fits; a grid shows the
  tiles around the cursor, red where the ground is too steep or wet).
  Structures need others first: the Barracks and the Post Office need a Power
  Station, the Logistics Warehouse a Post Office, the Tank Works and the Fuel
  Depot a Warehouse, and so on (hover a greyed-out button to see what's
  missing).
- **More buildings, faster lines.** Each line (structures, defences, infantry,
  vehicles) builds one thing at a time, but **every further building of the
  kind that does the work speeds it up by half**: a second Barracks trains
  infantry one and a half times as fast, a third twice as fast, and so on up
  to three times the speed with five. The same goes for Tank Works
  (vehicles), Construction Yards (structures and defences), Post Offices
  (levies) and Logistics Warehouses (supply trucks). The price of what is
  built doesn't change: this is how a big income is turned into a big army.
  Hover a button to see the speed its line is working at.
- **Training.** The **Train** and **Vehicles** tabs queue infantry at the Barracks
  and vehicles at the Tank Works. Infantry are cheap: a Grenadier costs $10.
  Click for one man, **Shift-click for a fireteam of five**; right-click
  cancels. Select a barracks or works and right-click the ground to set where
  new units go; that building becomes the one they come out of.
- **Construction Truck.** Built at the Tank Works; press **Ctrl+D** (or G, or
  right-click it) to unfold it into a new Construction Yard wherever there is
  room.
- **Selling.** The **Sell** button, then click your structures, returns half their
  cost.
- **Defeat.** A side with no units and no structures left (trenches and walls
  don't count) is defeated. The last side standing wins.

### Fireteams, platoons and companies

Soldiers fight as units, as real armies do:

- **Fireteams form by themselves.** Five men of the same kind standing close
  together, not yet in a unit, become a fireteam (a fireteam of five trained
  together forms at the rally point).
- **Bigger units are bound by hand.** Select the men or fireteams and press
  **Ctrl+B**: 10 or more make a squad, 20 a platoon, 100 a company. Vehicles
  bind the same way: 5 make an armoured platoon, 15 a company, 50 a battalion,
  named for what they are (reconnaissance, tank destroyer, artillery battery,
  mechanised...); kinds too few to make a unit of their own are put together
  in one mixed unit (two scout cars, two half-tracks and a light tank make a
  platoon). **Tanks and infantry bound together** make a combined unit:
  a mechanised platoon, a battle group or an armoured regiment (a vehicle
  counts as four men towards its size), and it fights harder still.
  **Ctrl+U** disbands the selected unit.
- **Bigger units hit harder.** Members of a fireteam fire 5 % harder, a squad
  10 %, a platoon 15 %, a company 30 %. Armour gains less (3 %, 6 %, 10 %).
- **Every man and vehicle is still its own.** Clicking a soldier or box-selecting
  picks just those, whatever unit they belong to. To take the **whole unit**,
  click its **card**; double-click the card to centre the view on it. Men who
  wander far stay members.
  Casualties wear a unit down: a company that falls to 20 men becomes a
  platoon, a platoon at 10 a squad, a squad at 5 a fireteam; a fireteam down to
  one man breaks up.
- **Unit cards.** Each unit carries a card above it in NATO style: the frame in
  your colour (a diamond for the enemy), the branch inside (a cross for
  infantry, an oval for armour, a slash for recon, a dot for artillery...),
  the size above (Ø fireteam, • squad, ••• platoon, | company, || battalion), and
  a name such as *Fireteam Bravo* or *2nd Platoon*, its strength and a health
  bar. Cards overlap neatly when units stand together. Enemy cards show too
  (turn them off in Settings → Display, *Show enemy unit cards*). Hovering a
  soldier or vehicle shows its type, its unit and its strength.

### Holding buildings, bunkers, trenches and sandbags

- **Right-click a building or bunker** with infantry selected to send them in
  (houses, churches and ruins hold 6 to 30 men; a bunker 4; a watchtower 1).
  Men inside take **half damage** and shoot out at full strength. A badge
  shows how many are inside.
- **The more men, the more fortified it looks:** sandbags go up along the
  front, then a side, then all round, and the men take a little less damage
  still (45 %, then 40 %).
- **To come out,** give the men inside any move order: click the building to
  select them, then right-click where they should go.
- If the building is destroyed, the men inside are thrown out and hurt.
- **Right-click a trench** with infantry selected to man it: each piece of
  trench holds **up to three men**. They spread along the whole trench line,
  drop into it and **stay there**: move orders don't pull them out. Press
  **Evacuate** (E, or the sidebar button) with them selected to climb out.
  Men in a trench take 60 % less damage. They are drawn down in it, waist
  deep behind its lip of earth, and come up to fire.
- **Sandbags are manned the same way:** right-click a wall of sandbags (or
  just beside it) with infantry. Three men to a piece, spread along the
  wall, kneeling behind it; they take half damage and stay until evacuated.
- **Pioneers (engineers) in a work keep it in repair:** a bunker, tower,
  trench or sandbag wall they hold, and the field works right round it.

### Villages, towns and bridges

Villages and towns are compact, the way they stand in Europe: narrow houses
built **wall to wall in rows** along the street, lanes leading off between
them, blocks closed round a courtyard, the church at the end of its lane, a
farm at the end of the street. A market town has a square where its roads
cross, with the church and the town hall facing each other across it. Each
row house holds three or four men, so a street is a line of strongpoints and
a block is a small fortress with one way into its yard.

Skirmish maps grow villages that fit their country: half-timbered and stone
cottages, inns, manors, windmills and town halls in the west; log houses,
grain silos and onion-domed churches in the snow; mud-brick houses, market
stalls and courtyard villas in the desert; terraces, corner shops, apartment
blocks and factories in towns; stilt houses in the jungle. Every one can be
held by infantry. Where a road crosses a river it does so on a **bridge**
(stone, or timber in the snow and the jungle) **or** at a **ford** - never
both side by side (9.20). On a river two or more roads cross, about every
other crossing is a bridge; a river crossed only once keeps its ford, so it
can always be crossed. Bridges are two lanes wide, on the road's own line,
their ends set into banks built up to the deck and the road eased down from
them. Anything can cross a bridge; it is never shot at unless you order it
(force-fire), and when a span falls whatever is on it goes into the river -
the water under a bridge is deep, so a blown bridge closes that crossing.

### Towns, farms and roads (9.28)

Random maps grow towns the way real ones grow. The **main street** follows
the road through the place, with side streets and lanes off it; every
house faces its street and turns with it, so on a diagonal or curving road
the houses stand at an angle too. Terraces stand **wall to wall** in the
middle of a town, detached houses with front gardens further out, farms at
the edge. Behind the houses are **yards and gardens** with fences, hedges,
sheds and washing lines - low cover for men.

Where the main roads cross is the **market town**: a square with a fountain
or statue and market stalls, the town hall and the church facing it, and
around it the places a town has - school and playing field, church and
graveyard, park, cemetery, allotments, sports ground, station, hospital,
manor and its grounds, works, a mill on the river, inn, cafés, shops and a
garage. Outside the towns lie **farms and fields** behind hedges, walls and
fences: ploughland, crops, pasture, orchards, vineyards, olive groves.

Town streets are cobbled or paved, with **pavements and kerbs**; main roads
are gravel and asphalt with ditches, telegraph poles and poplars; farm
tracks are dirt with ruts. Each region builds in its own style: brick,
plaster and half-timber in the west, wood and onion domes in the east, log
houses in the snowy forests, whitewash, mud brick and courtyards in the
desert, stilts and thatch in the tropics.

**Your base** starts on open, level ground beside a road - never on the
road; nothing can be built on a road. The ground round it wears as the
battle goes on: trodden mud (slush in winter) round the buildings,
footpaths between them, tyre ruts to the factories and depots.

Fences, walls and hedges run unbroken, their corners closed, a post at
each free end and a gate where there is a way through. Where streets meet,
the side street runs into the main one and the kerb follows the corner;
roads run onto the bridges in line with them (9.28b). The skirmish maps
that come with the game have all of this.

In the editor (Terrain tab, Props), pick a fence, wall, hedge, railing or
row of vines and **drag** from one end to the other: it is laid as one run
and joins any fence it meets (its end onto a corner or a side; a run along
an existing one is not doubled). The eraser cuts a gap in it.

### What you can't see: chips

Black ground has never been seen and dimmed ground isn't watched now. But
your troops hear and glimpse movement beyond their sight (about twice as
far). Enemy forces there show as **chips**, like counters on a map table: the
taller the stack and the more question marks, the more of them (a handful,
about a platoon, about a company, more), and the symbol on top is the most
valuable thing among them; a force not made out yet shows a large **?**
(9.20: chips are drawn about twice as large as before, bold-edged, and keep
their size at a distance, so they stand out on the map). Chips can't be
shot; send someone to look.

### Fortifications and defences (Defend tab)

| | What it does |
| --- | --- |
| Trench | Dig a line (click, drag, release). Each piece holds three men, who take 60 % less damage and stay until evacuated (E). Wheeled vehicles can't cross it. |
| Sandbags | A low line of sandbags; pieces join up into a wall. Infantry right beside it take 40 % less damage; right-click it with infantry to man it (three men a piece, half damage, they stay until evacuated). Vehicles can't cross it; infantry climb over. |
| Barbed wire | Stops infantry; vehicles drive through. |
| Tank traps | Stop vehicles; infantry walk through. |
| MG Bunker | A machine-gun pillbox that shreds infantry. |
| Anti-Tank Gun Pit | A dug-in gun with a long reach against tanks. |
| Watchtower | Sees 13 tiles: spots for your guns. |

Fortifications are bought and placed on the spot, a tile at a time; bunkers,
guns and towers are built and placed like other structures.

### Fire orders, counter-battery and alerts (9.15)

- **Fire here** (V, or the button under the formations) shells a point
  whether anything is seen there or not.
- A gun firing **indirectly** (artillery, mortars and rockets: 12 tiles or
  more) shows itself to every enemy for three seconds, flash and sound
  giving it away, and the enemy's guns in range answer it.
  A man hidden in woods who opens fire is seen for three seconds too.
- When one man of a bound unit is hit, the whole unit answers.
- **Under attack** away from where you are looking: a message, a red ring
  on the minimap, and Ctrl+Space takes you there.
- **Retreat** (H) pulls the selection back to the nearest construction
  yard without stopping to fight.
- Smoke rounds lay a cloud nobody sees through.

### Under fire: suppression, morale, ambushes, mines (9.15)

- Rounds landing close get men's heads down. **Prone** (from 400 of 1000,
  an orange strip under the health bar): half speed, 30 % harder to hit, fire
  more slowly. **Pinned** (from 850, red): they won't move and fire only now
  and then. It wears off once the firing stops. Machine guns and artillery
  pin; flank pinned men instead of walking into them.
- **Morale** falls under heavy fire and when friends die close by. Men who
  break run for the nearest construction yard until they steady.
- **Ambush:** a unit unseen for ten seconds while holding its fire (stance
  *Hold fire*) or hidden deep in a wood is marked white beside its health bar:
  its first volley hits three times as hard, six times against what it is
  made for (an anti-tank team on a tank).
- **Mines** (Defend tab, *Field works*): anti-personnel mines go off under
  enemy infantry, anti-tank mines under vehicles. The enemy can't see them;
  their engineers find and lift mines they walk up to. Your engineers show you
  the enemy's mines within three tiles.
- **Observers:** snipers and scout cars watching a target halve the scatter
  of your artillery on it.
- Skirmish options: *Hills hide*, *Night and weather* (darkness, rain, snow
  and mist shorten everyone's sight). Woods hide nobody (9.22): what is in
  sight is seen, trees or not. Only Japan's tree snipers and spider holes stay
  hidden until someone comes close.
- **Silhouettes** (9.22): a unit hidden behind trees, a roof or a hill shows
  through as a solid shape in its side's colour - yours always, enemies while
  seen. Options > Interface sets how strong (0: off).
- **Towed guns** (9.22): the Long Tom and the Type 92 unhitch and set up
  when they stop (about five seconds) and can only fire set up; told to move,
  they pack up first. Every gun that reaches 20 tiles or more starts on
  *Hold*: it answers fire from where it stands and never drives off after
  an attacker.
- **The interface** (9.22): supplies and power top right, the minimap under
  them, production down the right; the command bar along the bottom (stance,
  formation, special orders, abilities); what you have selected bottom left -
  click a kind there to keep just those. Your objective and the battle's
  clock sit in a banner at the top (hover over it for the whole list);
  messages arrive as radio cards on the left; every order has an icon.
- **Cover** (9.22): woods (more at their edge), rocks, logs, crates, rubble
  and fences shelter men; vehicles get half of it, hull-down. Idle units that
  come under fire run a few paces to the best cover near by - put them on
  *Hold* to keep them exactly where they are. The battle makes its own:
  **shell craters** from artillery and bombs (25 %, for the rest of the
  battle) and **knocked-out vehicles** (30 % while the wreck stands). Men just
  behind a **fold in the ground** from the enemy take 30 % less from direct
  fire - a reverse slope. Badly damaged vehicles smoke.

### The unit bar, idle units, photo mode and the replay camera (9.15)

Along the bottom of the battlefield, the **unit bar** shows each control
group (1 to 9: its number, size and commonest unit; click to select, again
to look) and how many of your units are **idle** (click or **.** for the
next, Shift for all). It can be turned off under Settings → Display, which
also has **Colours**: red-green or blue-yellow safe colours for the sides,
health bars and markers (besides the graphics' whole-picture colour filter).

**Photo mode** (P) hides the interface and pauses the battle so you can
frame a picture with the camera keys and mouse; F12 or Enter saves it to
your user folder.

In a **replay**, click a unit to ride with it (*Let go* or click the ground
to stop), or tick **Follow the fighting** (F) to let the camera go where
shells are landing and men are falling. P works there too.

### Unit abilities (9.15)

Under the orders, a button for each ability the selection has (**Alt+1..4**).
Abilities that need a point (grenades, smoke, a charge, a barrage) wait for a
left click (Shift: again; Esc cancels); the rest act at once. A button shows
how many of the selected have it ready, and the seconds until the next.

| Ability | Who | What |
| --- | --- | --- |
| Grenades | riflemen, engineers, levies | Up to four tiles: out of reach, they walk up first. Best on men in buildings or bunched up. |
| Smoke grenades | riflemen, engineers | A screen nobody sees through for half a minute. |
| Sprint | riflemen, MG and AT teams, levies | 60 % faster for eight seconds. |
| Dig in | MG and AT teams, engineers, snipers | 35 % less damage until they move. |
| Rally | German and British riflemen | Men within five tiles shake off suppression; the broken stop running. |
| Hurrah! | Soviet riflemen | A charge at the point: half as fast again, deaf to fire, half as hard again at close quarters. Once a battle. |
| Smoke barrage | artillery | Four smoke rounds on a point. |

### Call-ins (Support tab)

Build your army's **liaison post** (Luftwaffe Liaison Post, Air Army
Liaison, RAF Forward Control; one for each construction yard) and the
**Support** tab fills with call-ins. Each charges up while the post stands
(the dots show charges; the bar, the next one) and costs supplies when you
use it. Click one, then click the battlefield:

| Call-in | What comes |
| --- | --- |
| Reconnaissance | A plane over the target: you see everything there for a while, men in woods included. |
| Ground attack | Stukas, Il-2s or Typhoons on one point: tanks, guns, strongpoints (each Stuka drops two bombs since 9.20). |
| Bombing raid, strafing run | Bombers or fighters along a line. Click, or **drag** to choose the line they fly. Since 9.20 a strafing run costs 400, fires half as many rounds again over a wider spread, and its guns tear into men in the open and light vehicles (tanks shrug most of it off). |
| Paratroopers | A platoon dropped where you point. |
| Supply drop | Crates: whoever reaches one first gets its supplies (four crates of 300 for 300; since 9.20 it is no longer free). |
| Warship | Shells on targets near the open sea (1100 since 9.20; the Marines' battleship 1500). |
| Landing | Landing craft put a company ashore on the nearest beach. |

Shift-click to call again without picking it from the tab; right-click or
Esc cancels. **Flak pits** (Emplacements) fire at enemy planes overhead and
can bring them down; a raid that loses half its planes turns for home.
Since 9.19 the planes of a call-in fly a proper formation - a vee of three, or
vees in trail, wingtip clear of wingtip, each plane at its own height - and are
drawn nearer their true size; the bombs still fall in a narrow carpet along the
line you chose.
Missions may give or take call-ins whatever you have built.

### Moving and fighting

- **Formations.** A group you send somewhere **marches as one body**: it
  forms up, moves at the pace of its slowest member and keeps its shape all
  the way, so tanks no longer arrive a minute ahead of their infantry. Armour
  goes in front, other vehicles behind it, infantry at the back. Men stand a
  couple of paces apart; vehicles keep a hull's width between them and more
  nose to tail.
  - **Shapes** (sidebar *Orders*, or **Z** for the next one): Box, Line (one
    rank for a handful, two for a platoon, three beyond), Column (two abreast),
    Wedge and Loose. The button that is lit is the shape the selected units
    are in. **Picking a shape re-forms them at once**: where they stand,
    keeping their front, or on the way if they are marching. The shape stays
    with the units, not with the sidebar: every later move uses it.
  - **A column follows the road.** Every rank takes the route the head took,
    so a column bends round corners and files across bridges and through
    gaps. The other shapes wheel as a body, and draw their flanks in where
    the ground is too narrow, opening out again beyond.
  - **Laying out a front:** hold the right button and drag. Marks show where
    every unit will stand and a short line shows which way the front will
    face (away from where the units are now); the length of the drag sets the
    width. The first rank stands on the line.
  - **Keeping together:** the body waits for members that fall behind, and
    sets off without one that starts far away (it catches up). On an
    **attack-move** the whole formation halts to fight when anyone has a
    target in range, closes with an enemy near its route together, then goes
    on. A member given another order, halted or sent indoors simply leaves
    the march.
  - **Fronts are kept.** Units turn to their front when they arrive, and turn
    back to it a few seconds after a fight. Vehicles sent a short way back
    reverse as a body, guns to the enemy.
  - A formation sent to the edge of the map stands just inside it.
- **Stances** (sidebar *Orders*):
  - **Aggressive** (the default): fight back when shot, even on the march,
    then carry on; go after attackers they can't reach.
  - **Hold**: return fire from where they stand, never move on their own.
  - **Hold fire**: don't shoot unless ordered to attack (ambushes).
- **Forced march: Alt + right-click.** Units ignore enemy fire until they
  arrive. Use it to retreat.

### How combat works

- **Weapons and armour.** Rifles and machine guns cut infantry down but barely
  scratch tanks (a heavy tank shrugs off a squad; thirty men firing for half a
  minute wear it down); AT teams, anti-tank guns and tanks kill them. Riflemen are green troops: they miss about 3 shots in 10, so
  firefights take time. Tanks outrange everything (about 10 tiles) and hit
  hard: armour-piercing shells against vehicles, and high-explosive shells with
  a wide blast against infantry, so infantry without armour support gets
  crushed. Shells fly and scatter with distance: one that lands on a
  vehicle's hull hits it in full, a near miss does less, a long shot may do
  nothing. Closing the range pays.
- **Armour on one scale.** A medium tank has half its army's heavy tank's
  health, a light tank a quarter. Guns come in three weights: light guns (37
  and 45 mm, anti-tank rifles) do a quarter of their damage to a heavy tank's
  front; medium guns (75 and 76 mm, the 6-pounder, rocket teams) about half;
  heavy guns (88 and 122 mm, tank destroyers, the 17-pounder, anti-tank gun
  pits) go through in full. A heavy tank beats two mediums head on: bring
  four, bring tank destroyers, or get behind it.
- **Front, side and rear armour.** A shell into a tank's flank does 1.5×
  damage; one into its rear does 2.5×. Flanking pays.
- **Reverse gear.** Order a vehicle a short way to its rear (up to 5 tiles;
  up to 12 while it is in a fight) and it backs up, slower than it drives,
  keeping its front armour and its gun towards the enemy. Order it further
  and it turns round.
- **Artillery** reaches 24–28 tiles (emplaced guns 34–38), far beyond its
  own sight: it fires at whatever your side can see.
- **Spotting.** Tanks see about 8 tiles, less than their gun range; scout cars
  see 44–48. Every unit shoots at whatever its side (and its allies) can see,
  so put scouts forward to let the tanks fire at full range.
- **Ice and floods.** Frozen rivers carry men (at 70%) and lorries (60%) but
  not tanks. Heavy shells and rocket salvoes break the ice where they land,
  and whoever stands there goes under. Flooded land is waist deep: men wade
  it at half pace, vehicles can't cross it until it is pumped dry.
- **Range circles.** Selected units, and the unit under the mouse, show a
  circle on the ground: how far their guns reach (green yours, blue allies,
  red enemies in sight). Scouts add a dotted circle for how far they see. A
  gun pit or bunker being placed shows the reach it will have. **T** cycles
  between the selection, every unit in view, and off (also in Settings >
  Game).
- **Orders.** Right-click an enemy to attack it: your units drive into range,
  chase it if it moves, and stop when it dies. **Attack-move** (press **Ctrl+A** or **F**,
  then left-click the ground, or pick it in the Ctrl+right-click menu) advances to a point and
  stops to fight anything met on the way. A plain move ignores the enemy
  (tanks still shoot on the move with their turrets; infantry don't).
- **Intel.** The whole map is always in view; the enemy isn't. Enemy units
  are shown only where one of your units can see them, and can only be shot
  when seen. Out of sight, their forces show as **chips**: counters standing
  roughly where they are, bigger the more there are (few, some, many, a host).
  A chip near your units (within twice their sight) shows what kind of force
  it is; further off it is just a "?". Enemy buildings are square counters
  until one of your units has seen them; then they stay on the map, dimmed
  while nobody is watching. **Tab** switches the side you command and the
  side whose view you see.
- **Card stacks.** Unit cards close together merge into one stack card
  ("5 units"). Hover over it or select it to open the list of cards inside;
  click it to select them all.
- **Scouts** (scout cars) see about twice as far as anything else. Left
  standing, a scout falls back a few tiles by itself when an armed enemy comes
  within 6 tiles, and keeps watching from there. Give it orders and it goes
  where it is told.
- **Aftermath.** Destroyed vehicles burn and smoke for about 20 seconds and
  stay on the field as blackened wrecks; fallen soldiers stay for a while;
  shells leave craters and scorch marks.

## Sight, artillery and infantry (9.25-9.27)

- **What hides what.** Houses, churches, bunkers, wrecks, rubble, hills and smoke hide whatever is behind them;
  woods thin sight. An enemy behind a building shows as a chip. Put men in a tall building to see over the
  rooftops. Your units only shoot what they have a clear line to; told to attack something hidden from them, they
  step out to where they can see it.
- **Sight from the cursor.** With units selected, the ground under the mouse shows what they would see from there:
  lit where they would see, shaded where something would hide it (Settings > Interface to turn it off).
- **Artillery.** Howitzers, mortars, the M7 Priest and the rocket trucks fire shells you can watch arc across the
  sky. They land where they were aimed, and they hit everyone there, your own men included; a target that moves
  in time is missed. Guns fire at what any of your units sees, or at the chips they hear, wider.
- **Infantry** walk faster, spread out, take a file along roads and a wedge or loose line in the open, take cover
  when they stop, and go forward under fire by turns: half firing, half running to the next cover. A squad
  facing a machine gun pins it or goes round its flank.
- **Lorries.** Infantry sent a long way with no enemy near ride in lorries (one for every ten men), three times as
  fast, and get down near the enemy, when shot at, or at the end. **U** (or the Lorries button) keeps them on
  foot; again lets them ride.
- **Cards** float over every unit now, bound or not. **The unit panel** shows a portrait, a big health bar and
  what the unit is doing. **Text** is bigger; Settings > Display > Interface size goes to 200 %.

## The 3D battlefield

Since 0.9.1 the battle is drawn in real 3D. Every unit, building, tree and
field work is its voxel model drawn as a mesh, lit by the sun and casting
shadows on the ground and on each other; hills hide what is behind them.
The camera turns all the way round and tilts from a low view across the field
to almost straight down; the wheel zooms smoothly towards the mouse. Vehicles
lean with the slopes they drive over. Smoke, fire, flashes and tracers hang
in the air and face the camera; craters, scorch marks, oil and trenches lie
on the ground. Unit cards, health bars and the editor's brushes stay flat on
the screen.

**One scale** (9.19): a tile is five metres. A medium tank is a little over a
tile long, a man stands about two metres, a cottage is two tiles across and
two storeys high, an oak nine metres; every vehicle, man and building is drawn
within about a quarter of its true size against the others (the voxel
vehicles run a little wide and tall, so they are drawn 8 % smaller and the men
8 % bigger than the exact scale). Trees are taller than before, aircraft and
landing craft close to their true size.

The ground matters too (Milestone 9.2): slopes slow everything,
mud bogs down wheels, sand and snow slow vehicles, and fords and wading are
half speed (bridges and roads are full speed). Ground too steep to climb is
rock: cliffs, some with overhanging ledges. New buildings level their plot.
Bridges stand only where both banks are high, straight across beside the
ford.

The old 2D view is still there: **Settings → Display → 3D battlefield** off
(or `--classic`).

### Time of day and weather

A mission can be fought at any hour and in any weather: moonlit night, first
light with mist lying in the valleys, a low sun throwing long shadows, golden
evening and dusk; clear skies, clouds whose shadows drift across the field,
overcast, rain, storm, snow, blizzard and mist. The sun crosses the sky and
the shadows follow it; in some missions the clock runs, so dawn breaks (or
night falls) while you fight. Rain and snow fall in the 3D view, the ground
gets wet or white, and smoke drifts with the wind. It is only the look:
your men see and move as they do on a clear day. Missions made before this
are fought at noon under a clear sky, as they always were.

To try it in any battle, open the console: `env.time 06:15`,
`env.time 18:00 60` (from six in the evening, an hour a minute),
`env.weather rain 30` (rain coming in over half a minute).

### Graphics quality

**Settings → Display → Graphics quality** (shown while the 3D battlefield is
on). The first time the game runs it picks a quality for your machine by
drawing the battlefield for a moment and timing it; **Choose for this
machine** does that again.

| Quality | For |
| --- | --- |
| Low | Old and slow machines: exactly the picture before these options existed, no shadows |
| Medium | Shadows, haze and mist, clouds' shadows; edges smoothed the fast way |
| High | Sharper shadows, a glow round fire and flashes, the best edge smoothing, full rain and snow |
| Ultra | As High with the sharpest shadows |

Below it every option can be set on its own (the quality then says
*Custom*): shadows and how sharp, *Effects over the picture* (haze, mist,
glow: needs a graphics card that can draw them), glow, smoothed edges, mist
in low ground, clouds' shadows, *Battlefield resolution* (draw the
battlefield smaller and stretch it, for a slow card; the interface stays
sharp), *Rain and snow in the air* (none, thin, full) and a **Colour
filter** for red-weak, green-weak or blue-weak sight. `--gfx low` (or
medium, high, ultra) uses a quality for one run without changing your
settings.

## Sound and music

Sound follows your view. Fighting on screen is loud and sharp; a battle
further off is quieter, duller and echoes; scroll toward it to hear it
properly. When the fighting is out of view altogether you hear the front in
the distance, guns over the hills, louder the more there is going on.
Zooming out lifts you up: everything is a little more distant.

The music follows the fighting near you: quiet pieces (with silences
between them) while all is calm, the battle music when a fight flares up
near the camera, back to calm after a lull. Victory and defeat have their
own. **Settings > Sound** has volumes for the battle, orders (radio and
whistles), music, ambience and the interface, and shows what is playing.

Every army has its voice set (9.19): German, Soviet, British and American
recordings; the Commonwealth, France, Japan and the Marines have sets of their
own, so far with a few lines (the Marines' "Corpsman!", "Hit 'em!" and
"Incoming!", a Commonwealth "Ready for duty!", a French "Oui !") and more to
come (`content/audio/RECORDINGS_WANTED.md` lists the missing lines). Where a
line is missing the Commonwealth and the French borrow the British ones, the
Marines the American ones, and the Japanese are heard only in wordless cries. New sounds in 9.19: the
slow, stuttering bursts of the Japanese Type 92, the pop of the knee mortar, and
amtracs churning through the water.

Since 9.22 every sound is a recording: the call-ins' planes, falling bombs,
flak and naval guns, flamethrowers, submachine guns of their own, a shell's
whistle just before it lands near you, rounds cracking past when they miss
close by, and rain and thunder in rainy battles.

## Controls

Every key can be changed under **Settings → Controls** (main menu or Esc).
These are the defaults:

| Input | Action |
| --- | --- |
| Left click | Select a soldier, vehicle or building (Shift: add or remove) |
| Left click on a unit card | Select the whole unit (double-click: centre on it) |
| Left drag | Box-select your units |
| Double-click | Select all units of that type on screen |
| Left click on a building your men hold | Select the men inside |
| Right click | Move; on a visible enemy: attack it; on a building or bunker with infantry: go in; on (or beside) a trench or sandbags: man it; with engineers on a damaged friend: repair it; with a barracks or works selected: rally point |
| Right drag | Lay out the front: where it is, how wide, facing which way (marks show every unit's place) |
| Z | Next formation for the selected units (they re-form at once) |
| Ctrl+right click | Choose a formation (and move or attack-move) for this order |
| Alt+right click | Forced march (don't stop to fight) |
| W A S D, arrow keys, screen edges | Scroll |
| Ctrl+A, then left click (or F) | Attack-move to that point (Esc or right click cancels) |
| V, then left click | Fire at the ground there: a wood, a crossroads, a chip in the fog (guns move into range and keep firing until given another order) |
| H | Retreat: back to the nearest construction yard at a forced march |
| U | Lorries: infantry ride on long marches / keep to their feet (9.26) |
| Ctrl+Space (or J) | Go to the last place you were attacked (again: the one before) |
| . (full stop) | Select the next idle unit and look at it; Shift+. selects every idle unit |
| Alt+1 … Alt+4 | The selection's abilities, as on the buttons under the orders |
| P | Photo mode: the interface hidden and the battle paused; F12 or Enter takes a photo, P or Esc goes back |
| Ctrl+S (or X) | Stop |
| E (or Ctrl+E) | Evacuate: the selected men climb out of their trench or from behind their sandbags |
| Ctrl+D (or G) | Deploy a construction truck |
| Ctrl+B | Bind the selection into a squad, platoon or company (vehicles: platoon, company, battalion) |
| Ctrl+U | Disband the selected unit |
| Ctrl+Shift+A | Select all your units |
| Ctrl+1…9 / 1…9 | Set / recall a control group |
| Tab | Switch which side you command (and see) |
| L | Radio log: the mission's messages so far |
| T | Range circles: selection, every unit in view, off |
| Home or C | Centre the view on the selection |
| Sidebar minimap | Click/drag to look; right-click to send the selection; wheel or + / − to zoom (1× to 8×) |
| Middle mouse drag | Turn the view (sideways) and tilt it (up and down); classic view: pan |
| Shift + middle mouse drag | Pan |
| Q / R | Turn the view left / right |
| Page Up / Page Down | Tilt the view up / down |
| Backspace | Reset the view (the classic angle, zoom 1×) |
| Mouse wheel | Zoom (towards the mouse); classic view: 0.5× / 1× / 2× |
| Space | Pause (in a cutscene: skip it; Enter skips too) |
| + / − | Game speed (0.25× to 8×) |
| I | Show / hide the game info panel |
| Esc or F10 | Menu: save, load, replays, settings, restart, quit |
| F1 | Show / hide the controls panel |
| F2 | Open / close the map editor (its own keys, Ctrl+S save and Ctrl+D duplicate, win while it's open) |
| F3 | Debug panel: spawn tools (up to 10,000 units at once), reveal map, all health bars, simulation timings |
| F11 or Alt+Enter | Fullscreen |
| F12 | Screenshot |
| ` (the key under Esc) or F9 | Developer console |
| F8 | Profiler: where each frame's time goes |

**Settings → Display** sets the frame rate limit (30 to 240, or unlimited;
144 by default), vsync, whether the mouse is kept inside the window while you
play (on by default, so edge scrolling always works), edge scrolling, scroll
speed, the info panel, unit cards (and whether enemy cards show) and intel
chips, and **Interface size** (90% to 200%): how large the menus, the editor
and tool windows are drawn. The battle sidebar keeps its own size for now.
Tool windows (console, profiler, the editor's reference windows) can be
docked: hold **Shift** while dragging one onto another or to a screen edge.
They are where you left them at the next start. The sidebar wears your side's colours: field grey for the Germans,
khaki for the Soviets, service brown and stone (with the roundel) for the British.

Screenshots, settings and the log file (`legion.log`) are saved in
`%APPDATA%\Makorain\LegionClassic\`.

## The developer console

Press **`** (the key under Esc) or **F9** anywhere, menus included. The
console shows the game's log and takes commands; **Tab** completes what you
are typing, **Up/Down** bring back earlier lines, **Esc** closes it.

| Type | To |
| --- | --- |
| `help`, `find speed`, `cmdlist`, `cvarlist` | See what there is and what it does |
| `speed 4`, `pause`, `restart`, `screenshot` | Control the battle |
| `status`, `hash`, `map`, `goto 64 64` | Look at the battle: sides and supplies, the state checksum, the map, move the camera |
| `r.showfps 1` | Show frames per second in the corner (remembered) |
| `net.status`, `net.host`, `net.join 192.168.1.20`, `net.say hello` | Multiplayer: the session and the link, host, join, chat |
| `sys.threads 1` | Use no extra threads (old machines); `0` = one per core (remembered) |
| `con.height 0.6` | How far down the console reaches (remembered) |
| `profiler` (or F8) | Open the profiler; `prof.capture 300` writes a trace file you can send with a bug report |
| `log.level ai debug` | Make one part of the game say more in the log |
| `mem.report`, `jobs.info` | Memory by system; what the worker threads did |
| `sim.vision woodland 1`, `sim.vision los 1`, `sim.vision sight 60`, `sim.smoke 64 64` | Try the new sight rules: men in woods seen only by scouts, hills hiding ground, weather, a smoke cloud (all off in normal play) |
| `sim.twincheck 30`, `sim.digest`, `replay.check`, `path.stats` | For bug reports: prove the battle is repeatable, checksums by system, whether a replay still matches, what the pathfinder did |
| `ui.scale 130` | Interface size for now (the lasting setting is in Settings → Display) |
| `env.time 06:15`, `env.time 18:00 60`, `env.weather snow 30` | The time of day (and how fast the clock runs) and the weather in this battle |
| `gfx.info`, `gfx.preset high`, `gfx.set bloom 0` | Graphics: what the card can do and what is set; a quality; one option |
| `photo` | Save the battlefield alone, without the interface or markers |
| `debug.sun`, `debug.areas`, `debug.clear` | Show where the light comes from; the mission's areas as boxes; take such drawings away |
| `ui.panel "Battle report"` | Open a panel made by an interface script (`ui.scripts` lists them; mods add their own) |
| `ui.kit` | The interface kit: fonts and icons, every script line, the timeline and the mission's phases as a graph |
| `bind f6 "speed 8"` | Run any command on a key; `unbind f6` |
| `alias fast "speed 8"` | Give a command a name of your own |
| `cheats 1`, then `spawn ger_heavy_tank 3`, `credits 9999`, `reveal`, `kill`, `side 1` | Testing tools: units under the mouse, supplies, see everything, destroy the selection, command another side |

Settings marked *remembered* are written to `console.cfg` in the user folder
when the game closes. Lines of your own (binds, aliases) belong in a file
called `autoexec.cfg` beside it: the game runs it at every start and never
overwrites it.

## Mods and creation tools

**Main menu → Mods and creation tools** switches mods on and off and opens
the two creation tools:

- **Rules editor**: every unit, building, weapon and warhead as a form, with
  each field explained and the numbers that matter worked out (damage per
  second against each armour, speed, health per supply). Changes go into the
  battle behind the menu, or the one you are playing, as you type. **Save to
  mod** keeps them as a mod.
A mod can also be a single file, a **pack** (`.pnpack`): drop it into your
mods folder and it appears in the list. **Pack into one file** on the Mods
page turns one of your folder mods into a pack to send to somebody (it lands
in the `exports` folder beside your saves). While the game runs it watches
its files: a rules file you edit and save is in the battle a moment later.

The rules editor is also on the editor's **Battle** tab (F2). A mod is a folder of rule
changes, sprites and scenarios; the game ships with a small example,
*Veteran Grenadiers*. Saved games remember their mods. Everything about making
mods is in [MODDING.md](MODDING.md).

## Live Scenario Editor (F2)

The editor opens as a panel on the left while the battle keeps running. Build
a scenario, drop in armies, set them fighting, and change anything while they
fight. Press Space (or untick *Paused* on the Battle tab) to freeze time. The
editor shows everything; tick *Show what the player's side would know
(intel) while editing* on the Battle tab to see what the side you command
knows.

Every change to terrain and units goes into one undo history (100 steps):
**Ctrl+Z** undoes, **Ctrl+Y** redoes, even mid-battle. Undoing a placement
removes those units again; undoing a delete brings them back where they were.

### Terrain tab

| Tool | What it does |
| --- | --- |
| Logistics points | Click to add a logistics point (the side that holds it gets an office and convoys); Shift-click removes the nearest |
| Raise / Lower | Build hills or dig valleys and riverbeds |
| Smooth | Soften bumps and sharp edges |
| Flatten | Level the ground to the height where the stroke started |
| Roughen | Add natural unevenness |
| Paint ground | Grass, dry grass, dirt, mud, sand, rock, snow, dirt road; edges blend naturally. Tick **Grid** (or press G) to paint whole tiles, a square the brush size wide, for exact edges |
| Place props | Click for one tree, bush, rock, palm, snowy pine, dead tree, jungle tree, scrub, debris, sandstone, stump, log pile, haystack, crates or fence; drag to scatter. **Civilian buildings** (houses, churches, barns, the railway station, farmhouse, school, inn, manor, town hall, windmill, factory, market, stilt house...) and **bridge pieces** (stone or timber; lay them across a river tile by tile and they join up) are here too, placed one at a time; they belong to nobody |
| Erase props | Remove props inside the brush |
| Water level | Water fills every part of the map below this height |

### Units tab

- **Place units.** Choose the side, then a unit from the palette. It is
  listed under headings: infantry, vehicles, base buildings, defences and
  fortifications (civilian buildings are on the Terrain tab, with the props).
  Pick one heading from the list to see only that kind; tick *Every faction*
  to mix factions. While placing a building, a grid shows the tiles around the
  cursor. Structures go down exactly on the grid,
  free and anywhere there's room. Pick how:
  - **One**: one unit per click.
  - **Brush**: drag to paint units across an area (size and density sliders).
  - **Block**: one click places a formed block of 2 to 10,000 units.
  
  Set the facing with the compass or **,** and **.**. A see-through preview
  follows the mouse; red means the unit can't stand there (water, cliffs).
- **Select & edit.** Click or box-select units of *any* side. Drag selected
  units to move them. Then:
  - **Delete** (or the Delete key), **Duplicate** (Ctrl+D), **Kill** (destroyed
    as in battle, with wrecks; can't be undone), **Stop**.
  - **Turn left / right** (or , and .).
  - **Give to** a side: units change sides on the spot.
  - **Set health** to any percentage.
- **Inspector.** With one unit selected: its type, side, health, position,
  facing, current order, route, target and weapon reload. With many: a count
  per type and side with their average health.

Right-click still gives orders while you edit. If the selection mixes sides,
each side's units get the order as their own.

### Sides tab

Up to 8 sides. For each: whether it's in the scenario, name, faction
(Germany, Russia or Britain), colour, team, starting supplies (*Give now* sets them in
the running battle too), and whether a human or the computer (easy, normal, hard) plays
it; the change takes effect at once. Sides on the same **team**
are allies: they share vision and never shoot each other. **Start view here**
sets where that side's camera starts. **Command this side** hands you control
of it (Tab also cycles through the sides).

### Battle tab

- **Creation tools**: the rules editor (see
  [MODDING.md](MODDING.md)); rule changes take effect in this battle at once.
- **Scenario**: name, author and a briefing / description saved with the map.
- **Time**: pause and game speed.
- **Snapshot**: *Take snapshot* remembers the whole battle (terrain, every
  unit's position and health, the sides). *Restore* rewinds to it, so you can
  play a fight out, rewind, and try it again.
- **Battle tools**:
  - **Artillery**: click to call a 105 mm barrage onto the brush area
    (choose the number of rounds). It hurts every side.
  - **Smite**: destroys everything under the brush.
  - **Heal**: restores units under the brush to full health (undoable).
- **Clear wrecks, bodies and craters**, **Select all units**, **Heal all**.

### Script tab: triggers and objectives

Scenarios come alive with **triggers**: *when these conditions are all true, do
these actions*. Everything runs inside the simulation, so scripted scenarios
save, load and replay exactly.

- **Areas.** Draw named rectangles on the map (*Draw area*, then drag). Triggers
  refer to them by name. They're outlined on the map while the Script tab is
  open.
- **Conditions** (33): time, clocks, counters, campaign flags, objectives
  and difficulty; units, structures and their health in an area, an area
  held with no enemy in it; named units alive, dead, in an area or hurt;
  sides defeated, their supplies, kills, losses and alliances. Any condition
  can be negated ("not"), and a trigger can fire on **any one** of its
  conditions instead of all of them.
- **Actions** (66): messages, radio messages, objectives (marked on the map),
  victory and defeat; cinematic letterbox, camera cuts and glides, markers,
  sounds and music; spawning units (also named, by difficulty, or as many as
  a campaign flag says), moving, patrolling, garrisoning, binding, damaging,
  healing, destroying, handing over units; set pieces (invulnerable, kept
  from the computer, never targeted, locked from orders); telling a computer
  player to attack or defend a place and what it may do (build, train,
  attack, raid, capture, fortify, scout, repair) and how big its attacks are;
  alliances made and broken; the play area; artillery barrages; freezing
  water and breaking the ice; flooding and draining land; logistics points;
  income; clocks, counters and flags; firing and resetting triggers.
  The full list is in docs/MODDING.md.
- **Ready-made triggers** on the Quick start page include a set piece
  (unkillable until released), a held position with a clock, a cinematic
  opening and the operation widening.
- **Units tab, inspector:** give the selected units a name for the script
  and make them set pieces (invulnerable, not for the computer, not a
  target, locked from orders), and set their stance.
- **Mission debugger** (Script tab): every trigger and when it fired, the
  clocks, counters and flags, what each computer player has been told.
- A trigger fires once, or **repeats** (at most once a second) while its
  conditions hold. Triggers can start switched off and be switched on by
  others, which chains a mission into stages.
- Objectives appear at the top left of the screen for the side they belong to,
  ticked (green) when done and marked [!] (red) when failed.

Edit triggers during play: the battle keeps what has already fired.

### Keys in the editor

| Input | Action |
| --- | --- |
| Left click / drag | Use the current tool |
| [ / ] | Smaller / larger brush |
| , / . | Turn the units being placed or the selection |
| Delete | Delete the selected units |
| Ctrl+D | Duplicate the selected units |
| Esc | While placing: back to Select |
| Ctrl+Z / Ctrl+Y | Undo / redo |
| Ctrl+S | Save |

### Files

**New…** makes a flat or random map from 64 × 64 up to 1024 × 1024 tiles, in
any of the five biomes, with or without villages and towns, or a width and
height of your own (long maps for missions along a road or a coast).
**Save as…** and **Open…** use your maps folder,
`%APPDATA%\Makorain\LegionClassic\maps\`. Scenario files (`.lmap`) store the
terrain, water, props, every unit (position, facing, health), the sides and
the scenario details and its triggers, so you can share them.

## Command-line options

`--host [port]` (host a multiplayer game and open the lobby), `--join address[:port]`, `--name Erich` (the
name others see), `--fullscreen`, `--windowed 1920x1080`, `--map 256` (map size in tiles, up to
1024), `--seed 1234` (different random map), `--biome winter` (temperate,
winter, desert, tropical, urban), `--zoom 2`, `--classic` (the old 2D sprite
view), `--yaw 200 --pitch 35` (start with the view turned and tilted, in
degrees), `--spawn 5000` (extra units at
start), `--demo` (the two armies attack each other), `--no-bases` (armies only,
no bases), `--debug` (open the debug panel), `--editor` (start with the editor
open), `--open path\to\map.lmap` (start on a saved map), `--menu` (the main
menu; the default when started with no options), `--ai-battle` (watch two
computer players; add `--side 1` to watch from the Soviet side, `--sides 3` for every side for itself, `--sides 4`
for two against two, and `--factions gbr,rus` (or `ger,gbr,rus,gbr` with four
sides) to choose who plays each side, `--personalities blitz,raider` to choose how -
`combined`, `blitz`, `broad_front`, `raider`, `defence`, `artillery`, `infantry`, `air_power`;
with `--bench 30` it plays the battle without drawing and prints each side's fronts, groups,
a `RESULT` line and what each side has and lost by type), `--gallery` (every unit and building lined up, for looking
at the art; with `--factions gbr` one army only), `--works-demo` (trenches and sandbag walls
manned by every kind of infantry), `--town-demo` (every civilian building), `--village-demo` (the camera on the biggest village or town), `--bridge-demo`
(with `--ai-battle --layout 0`: a column crossing a bridge), `--org-demo` (a platoon, an armoured platoon, a held building and
intel chips), `--intel` (with `--ai-battle`: watch with the first side's intel), `--export-sprites folder` (write every sprite as a PNG for
repainting; see [ART_PIPELINE.md](ART_PIPELINE.md)), `--tool rules:ger_medium_tank`,
or `--tool mods` (open a creation tool at start),
`--mods-selftest` (checks the rules editor and mods through the
real game), `--no-sound`, `--campaign gbr` or `--campaign gbr:2` (open a
campaign, or a mission's briefing), `--mission tutorial:1` (play a mission
straight away), `--threads 1` (no extra threads, for old machines; `0`, the
default, uses one per processor core), `--exec "speed 4; r.showfps 1"` (console
commands to run once the game is up), `--profile` (measure from the first
frame and open the profiler), `--trace out.json` with `--trace-frames 300`
(write a trace of the first frames, or with `--bench` of the middle of the
battle; open it in chrome://tracing or ui.perfetto.dev).

## Knocked-about buildings, captured vehicles and trains (0.9.19)

- **Buildings show their damage**: damaged, badly damaged, and a ruin when they fall. A damaged building holds
  three quarters of the men it held, a badly damaged one half - the rest come out - and its holed walls stop less.
  Men take cover in a ruin's rubble.
- **Abandoned vehicles** in a mission (no crew, nobody's colours) can be taken: walk infantry up to one with no
  enemy infantry as close, and it fights for you.
- **Trains** run on the railways: an armoured train fights; knock out the locomotive to stop a train, destroy a
  car while it runs to derail it.
- Nothing can be built on a railway, as on a road. Buses, lorries, tents and heaps of rubble hide what is behind them.
