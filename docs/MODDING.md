# Modding Legion Classic

Everything a battle is made of comes from data: unit, building and weapon
rules, sprites and scenarios. A **mod** is a folder that changes some of that
data. The game itself is never edited; mods sit on top of it and can be
switched on and off from the main menu.

You can make mods with the two **creation tools** in the game (the rules
editor) or by hand with any text editor and paint
program. Both make the same files.

## Where mods live

| Folder | What goes there |
| --- | --- |
| `mods\` next to `LegionClassic.exe` | Mods that come with the game (the example mod). |
| `%APPDATA%\Makorain\LegionClassic\mods\` | Your own mods. The creation tools save here. A mod here with the same folder name as one beside the exe replaces it. |

**Main menu → Mods and creation tools** lists every mod. Tick the ones you
want, put them in order with the arrows, and press **Apply**: the game reloads
its rules and art and starts a fresh battle behind the menu. Your choice is
remembered. **Open mods folder** opens your own mods folder; **Create mod**
makes an empty one.

## Editing while the game runs (new in 0.9.2)

Leave the game open beside your text editor. When you save a `rules\*.json`
file of the game or of a mod that is switched on, the battle on screen takes
the change in within a couple of seconds ("Rules reloaded from disk"), the
same way *Apply* in the rules editor does. A file that can't be read (a
missing bracket, a half-finished save) is reported and nothing changes.
Sounds (`audio\`), campaigns (`campaigns\`), sprite overrides (`art\`),
interface scripts (`ui\`) and string tables (`lang\`) reload too. `content.hotreload 0` in the console switches this off;
`content.check` looks at once instead of waiting.

## A mod as one file: packs (new in 0.9.2)

To hand a mod to somebody, pack it: **Mods → pick the mod → Pack into one
file**, or `mod.pack my_mod` in the console. That writes
`%APPDATA%\Makorain\LegionClassic\exports\my_mod-1.0.pnpack`. Whoever gets
it drops the file into their mods folder and ticks it on the Mods page like
any other mod; nothing needs unpacking.

- A pack is a zip with a `pack.json` listing every file with its size and
  checksum. `pack.verify <file>` in the console tells whether a pack is whole;
  `pack.info <file>` shows what it says about itself; `pack.extract <file>
  <folder>` turns it back into a folder.
- A plain `.zip` of a mod folder works as well (with the folder itself inside
  the zip or without).
- If your mods folder holds both `my_mod\` and `my_mod.pnpack`, the folder is
  used: it is the copy you can edit.
- A pack cannot be changed by the creation tools. Unpack it into a folder to
  work on it.

**Saying what a mod needs** (in `mod.json`; packing copies it into the pack):

```json
{"name": "Elite Infantry", "version": "2.1",
 "requires": ["example_veterans >= 1.2", "my_maps"],
 "engine": ">=2.0"}
```

`requires` lists other mods by id, each optionally with a version: `>= 1.2`
(at least), `= 1.0` (exactly), `^1.2` (1.2 or newer, but not 2.0), `~1.2`
(1.2.x). A required mod that is not switched on, or too old, is named on the
Mods page; `engine` keeps a mod made for a newer version of the game from
loading on an older one.

## What a mod folder holds

```
my_mod\
  mod.json            name, version, author, description, requires
  rules\
    units.json        changes to units           (all three are optional)
    buildings.json    changes to buildings
    weapons.json      changes to weapons and warheads
  art\                PNG sprites that replace the game's (same names as --export-sprites)
    sprites.json      anchors for those PNGs (optional)
  scenarios\          .lmap missions added to "Play a scenario"
  campaigns\<id>\     a campaign: campaign.json, mission .lmap files, briefings (.md)
  maps\skirmish\      ready-made skirmish maps and their maps.json
  audio\              sounds and music that replace the game's (same paths as content\audio)
                      and an audio.json to change or add sounds
  ui\                 .lua files that draw panels of your own (see "Panels of your own")
  lang\               string tables: words for the interface, new languages (see "Words and languages")
  fonts\              ui-regular.ttf, ui-bold.ttf, mono.ttf to replace the interface's fonts
```

A campaign folder holds `campaign.json`:

```json
{"id": "my_war", "title": "My War", "faction": "gbr", "order": 10,
 "description": "Shown on the Campaigns page.",
 "missions": [{"id": "m1", "title": "First Day", "map": "m1.lmap", "briefing": "m1.md",
               "place": "Normandy", "date": "June 1946",
               "act": "Act I - The Landings", "formation": "2nd Battalion"}]}
```

Missions are ordinary scenarios made in the editor (Script tab). A mission is
won with the *Victory* action; *Set campaign flag* stores a number that later
missions can test with *Campaign flag at least*. Briefings are Markdown: `#`
title, `##` headings, `-` bullets, `>` quotes. A mod's campaign with the same
id as the game's replaces it.

A mission can also carry `"act"` (the part of the story it belongs to: the
Missions page lists missions under their act) and `"formation"` (who the
player commands in it), both shown on the list and the briefing. The player
picks a difficulty on the briefing page (not for a campaign marked
`"tutorial": true`): enemy computer sides play a step easier or harder than
the map says, and *Spawn units* actions ticked "more on hard, fewer on easy"
bring 70% / 100% / 135% of their number. A mission whose script says
`"computer_follows_difficulty": false` (the Mission Maker's *Enemy computers
also play a step easier or harder*, off for new missions) keeps its
computers' level and makes the difference by numbers alone.

**What comes next (9.21).** After a mission is won the campaign goes on to
the next mission in the list, unless the mission says otherwise:

```json
{"id": "m1", "title": "The Bridge", "map": "m1.lmap", "briefing": "m1.md",
 "branches": [{"flag": "bridge_blown", "at_least": 1, "next": "m3"}],
 "next": "m2"}
```

The first branch whose campaign flag is at least its number wins; else
`"next"` (a mission's id, or `"end"`: the campaign ends there); else the next
in the list. The missions a player can choose are the first, every one won,
and the one each won mission led to, so a branch not taken stays shut.
Campaigns without `next` or `branches` play as before.

The **Mission Maker** (main menu) writes all of this for you: see
[`MISSION_MAKER.md`](MISSION_MAKER.md). Its packs are mod folders in your mods
folder, exported as a zip with a `pack.json` manifest.

The three campaigns built in 9.10-9.12 were shelved in 9.21: they live on in
`extras/campaign-drafts/`, laid out as a mod (not shipped; copy it into the
mods folder to play them).

## Making missions: the trigger language (Milestone 9.9)

A mission's script is a list of **triggers**: *when* its conditions hold
(all of them, or any one if the trigger is marked "any one"), *then* its
actions run in order. A trigger fires once, or repeats (at most once a
second). Any condition can be negated ("not"). Everything runs inside the
simulation, so missions save, load and replay exactly. The script is stored in
the map as JSON (ids below); the editor's Script tab edits all of it, with
every line written out as a sentence.

**Named units and set pieces.** Select units in the editor and use the
inspector's *Mission* box: give them a name (several can share one), and tick
*Invulnerable* (takes no damage until a script lets it), *Not for the
computer* (the computer player never commands it), *Not a target* (enemies
never pick it) or *Locked from orders* (its own player can't command it), and
a stance. These are saved with the map (`"name"`, `"flags"`, `"stance"` on a
unit) and are in place from the first tick. Scripts can do the same at any
time. This is how a mission sets a scene: tanks that can't die shelling a
village while the story is told, released to fight (and die) when the
counter-attack comes.

Actions marked *units* pick their units **by name** (text field) or **by
side, area and unit type**.

**The full reference is [SCRIPT_REFERENCE.md](SCRIPT_REFERENCE.md)**: every
condition and action with its fields, an example and the usual mistakes,
written by the game from its own registry (the tables below are the short
form). The same help is in the editor: hover a line in the "+" menus, or
open *Script reference* in the Script tab. *Check the script* there looks
for mistakes, including places units can't reach.

**Beyond triggers (new in 0.9.2).** A script can also hold **phases**
(stages of the mission, with branches; triggers can belong to one),
**goals** (objectives the game keeps score of: destroy, reach, clear, hold,
survive, escort, protect), **waves** (reinforcements with counts for each
difficulty and orders on arrival) and **paths** (routes units follow), and a
**Lua script** for whatever triggers can't say. They are described in the
"mission model" and "Lua" chapters of the reference. Until the Mission Maker
(Milestone 9.21) brings screens for them, they are written in the map file's
script JSON (`phases`, `goals`, `waves`, `paths`, `lua`).

### Conditions

| Id | Holds when |
| --- | --- |
| `always` | from the start |
| `timer` | `value` seconds have passed (since the trigger last fired, if it repeats) |
| `trigger_fired` | trigger `trigger` has fired, at least `value` seconds ago |
| `countdown_done` | the countdown `text` has run out |
| `countdown_below` | the countdown `text` is running with at most `value` seconds left |
| `counter_at_least` / `counter_at_most` | mission counter `text` is at least / at most `value` |
| `flag_at_least` | campaign flag `text` is at least `value` |
| `objective_done` / `objective_failed` | objective number `value` (from 0) is done / failed |
| `difficulty_at_least` | the mission is played at `value` (0 easy, 1 normal, 2 hard) or harder |
| `chance` | `value` percent of the times it is checked (deterministic: replays the same) |
| `units_in_area` | `player` has at least `value` units (of `unit`, or any) in `area` |
| `no_units_in_area` | `player` has none |
| `units_in_area_at_most` | `player` has at most `value` |
| `area_controlled` | `player` and its allies have at least `value` units in `area` and no enemy has any |
| `unit_count_at_least` / `unit_count_at_most` | on the whole map |
| `structures_at_least` / `structures_at_most` | structures (of `unit`, or any but field works) in `area` (-1: the map) |
| `health_below` | `player`'s units in `area` have less than `value` percent of their health in total |
| `in_cover` | `player` has at least `value` men in buildings, bunkers or trenches |
| `named_alive` / `named_dead` | a unit named `text` is alive / none is |
| `named_in_area` | at least `value` units named `text` are in `area` |
| `named_health_below` | a unit named `text` has less than `value` percent of its health |
| `player_defeated` | `player` is defeated |
| `supplies` / `supplies_at_most` | `player` has at least / at most `value` supplies |
| `kills_at_least` / `losses_at_least` | `player` has destroyed / lost at least `value` units and structures |
| `allied_with` | `player` is allied with player `value` |
| `order_given` | a human `player` has given `value` orders of kind `order` (tutorials) |

### Actions

| Id | Does |
| --- | --- |
| `message` | shows `text` to `player` |
| `transmission` | a radio message: `text` = `"Speaker: words"`, shown `value` seconds (0: long enough to read), typed out with a radio sound; kept in the radio log (L) |
| `add_objective` | objective `text` (optional if `value` 1), marked on the map at `area` while open |
| `complete_objective` / `fail_objective` / `hide_objective` | objective number `value` |
| `victory` / `defeat` | `player` (and its allies) win / `player` loses |
| `hint` / `highlight` | the tutorial panel / a glowing interface element |
| `cinematic` | letterbox and no orders for `player` (`value` 1), or back to play (0) |
| `camera_to` / `camera_pan` | cut / glide `player`'s view to `area` (over `value` seconds) |
| `mark_area` / `clear_marker` | a marker named `text` on `area` and the minimap (`value` 0 goal, 1 danger, 2 note); clear one (empty: all) |
| `play_sound` | a sound from audio.json, at `area` or everywhere |
| `play_music` | `calm`, `battle`, `victory`, `defeat`, `menu` or a piece by title; held until a `play_music` with empty text |
| `spawn_units` | `value` of `unit` for `player` in `area` (`"scaled": true`: by difficulty) |
| `spawn_named` | the same, and they are called `text` |
| `spawn_from_flag` | as many `unit` as campaign flag `text` says (at most `value`): survivors carried over |
| `move_units` / `attack_move` | *units* go to `area2` |
| `patrol` | *units* walk between `area` and `area2` until given other orders |
| `garrison` / `evacuate` | infantry (*units*) go into the buildings and trenches in `area2` / men in `area` come out |
| `bind_units` | *units* bind into a fighting unit |
| `set_stance` | *units* take stance `value` (0 aggressive, 1 hold ground, 2 hold fire) |
| `change_owner` | *units* go over to `player2` |
| `kill_units` / `damage_units` / `set_health` | destroy / take `value`% of maximum health / set health to `value`% (these hurt invulnerable units too) |
| `name_units` | `player`'s units in `area` (of `unit`) are called `text` (at most `value`; 0: all) |
| `set_invulnerable` / `set_ai_control` / `set_targetable` / `set_locked` | the set-piece switches on *units* (`value` 1: invulnerable / the computer may command them / a target / locked) |
| `ai_attack` / `ai_defend` / `ai_free` | the computer playing `player` sends its main force at `area` / holds and defends `area` / chooses for itself again |
| `ai_behaviour` | the computer may (`value` 1) or may not (0) `build`, `train`, `attack`, `raid`, `capture`, `fortify`, `scout` or `repair` |
| `ai_wave_size` | it attacks with `value` percent of its usual force (0: usual) |
| `set_computer` | `player` is played by the computer (`value` difficulty) or a human (-1) |
| `set_alliance` | `player` becomes an ally (`value` 1) or an enemy (0) of `player2`: betrayals, defections |
| `set_play_area` | the battle is confined to `area` (-1: the whole map) for `player`: orders, building and the camera stay inside, the rest of the ground is dimmed. Grow it as the operation develops |
| `reveal_area` | `player` sees `area` for good |
| `barrage` | `value` shells of weapon `text` (default `howitzer_105`) on `area`, fired by `player` |
| `freeze_water` / `break_ice` | the water in `area` freezes (men and wheels cross it, tracks can't) / the ice in `area` breaks and whatever stands on it goes under |
| `flood_area` / `drain_area` | the land in `area` floods, waist deep (men wade it, vehicles can't cross it) / is pumped dry again to its old height |
| `add_logistics_point` | a new logistics point in the middle of `area` (an airdrop, a depot found) |
| `give_supplies` / `set_income_rate` | supplies to `player` / its income at `value` percent |
| `lock_build` / `unlock_build` | `player` can't / can build `unit` (any: everything) |
| `countdown` / `stop_countdown` / `pause_countdown` | a clock on screen labelled `text`, `value` seconds; take it away; pause (`value` 1) or run on |
| `set_counter` / `add_counter` | mission counter `text` |
| `set_flag` / `add_flag` | campaign flag `text` (kept when the mission is won) |
| `enable_trigger` / `disable_trigger` | switch trigger `trigger` on or off |
| `fire_trigger` / `reset_trigger` | run trigger `trigger`'s actions now / let it fire again |

The Script tab's *Mission debugger* shows every trigger with when it fired,
the clocks, counters and flags, what each computer player has been told and
the named units, while the battle runs. *The Crossing at Dawn* (in the
scenarios folder) uses most of the above; open it in the editor to see how.

Maps needn't be square: *New...* in the editor takes a width and a height
of your own (steps of 32 tiles), for missions along a road, a coast or a
valley.

**Landmarks for stories.** Besides the civilian houses, the editor has
buildings made for missions: `neutral_radio_mast`, `neutral_hangar`,
`neutral_transport_plane`, `neutral_steelworks`, `neutral_ministry` (a
garrison of forty), `neutral_derrick`, `neutral_refinery`, and the Reich's
`ger_flak_tower` (heavy guns, a garrison of twenty, 9000 health; it has no
`builtAt`, so nobody can build it). Give any of them to a side and name it,
and a script can make it a target, a prize or something to protect. The
Germany campaign's 25 missions are worked examples: open any of them from
`campaigns/ger/` in the editor.

`mod.json`:

```json
{
  "name": "Heavy Armour",
  "version": "1.0",
  "author": "you",
  "description": "Tanks take longer to kill.",
  "requires": []
}
```

`requires` lists the folder names of mods that must load first. The game puts
each mod after the ones it needs and says so if one is missing. A mod whose
`mod.json` can't be read is listed as broken and can't be enabled.

## How rule files merge

A mod's rule file says **only what it changes**. Entries are matched by `id`
(units, buildings, weapons) or by name (warheads):

```json
{
  "units": [
    { "id": "ger_heavy_tank", "health": 4000 },
    { "id": "rus_sniper", "_remove": true },
    { "id": "ger_veteran", "name": "Veteran Grenadier", "model": "rifleman", ... }
  ]
}
```

* An entry with an existing id changes just the fields it names. Everything
  else stays as the game (or an earlier mod) had it.
* Lists inside an entry (`weapons`, `requires`, `blocks`) are replaced whole.
* Objects inside an entry (`turret`, a warhead's `facing`) merge field by field.
* `"_remove": true` deletes the entry. On a field, `{"_remove": true}` clears
  that field back to its default.
* A new id adds a new unit, building or weapon.
* `"base": "<id>"` starts an entry as a copy of another (see below).
* Mods load in the order shown in the Mods page; where two change the same
  field, the later one wins.

Every field is explained in the `_comment` at the top of the game's own
`content\rules\*.json`, and in the rules editor (hover a field's name).

The game checks the merged rules when it loads them: an unknown weapon, a
`requires` naming a building that doesn't exist, a model with no art, a
duplicate id. A broken mod never stops the game starting: the mods are switched
off for that run and the Mods page says why.

## Built on another entry: `"base"` (new in 0.9.5, Milestone 9.16)

Any entry of a rule list - a unit, building, weapon, call-in, ability or
faction - may start as a copy of another of the same list and say only what
differs:

```json
{ "id": "usa_sherman_76", "base": "usa_medium_tank", "name": "Sherman (76 mm)",
  "model": "sherman_76", "weapons": ["cannon_76m1", "mg_light"], "cost": 1050 }
```

The copy takes every field of its base, then its own fields merge over them as
a mod's do (objects key by key, lists replaced whole). Bases may chain; a base
that doesn't exist or leads back to itself is an error naming the entry. Bases
are resolved after the mods are merged, so a mod that changes
`gbr_medium_tank`'s health changes every tank built on it - unless that tank
says otherwise. The American army in the game's own files is written this way:
most of it is the British entries with a new name, weapon and price. Mind
the links a copy inherits: a British base's `requires`, `deploysTo` and
`freeUnit` still name British buildings until the copy gives its own. The
validator (`pioneer_tool validate`) flags a type that requires another army's
building, since no side could ever make it (9.20: the game's own Chi-Ha,
Ho-Ni and Type 92 gun had shipped that way).

## Armies: `rules/factions.json` (new in 0.9.5, Milestone 9.16)

Who fights is data. Each entry of `factions.json` is an army; the menus list
the `playable` ones in the file's order, and units belong to one through their
`"faction"`. A mod adds an army with a new entry (and its units), or changes
one by id like any rule:

| Field | What |
| --- | --- |
| `name`, `adjective`, `short`, `army` | "United States", "American", "US" (narrow buttons), "US Army". |
| `playable` | Offered in the menus (false for civilians). |
| `insignia` | The interface emblem: `cross`, `star`, `roundel`, `white_star`, `maple`, `lorraine` (9.17), `sun`, `anchor` (9.18). |
| `voices` | A voice set of `audio/audio.json`. |
| `music` | Battle tracks it favours (titles or file names). |
| `doctrine` | How the computer fights with it: `infantryShare`, `waveScale`, `stream`, `fortify` (0-3), `raidSize`, `regroupLoss`, `guns`, `callIns` (0-3, 1 ordinary), `night` (0-3, 9.17: how much sooner it attacks once night or bad weather hides it - where the skirmish's *night and weather* option is on), `weights` - preferences by unit id or model name, on top of each unit's `aiWeight` - and `personalities` (9.20): how often each of the computer's personalities is drawn for this army when the skirmish leaves it to chance, e.g. `{"blitz": 4, "combined": 3, "artillery": 1}` (ids `combined`, `blitz`, `broad_front`, `raider`, `defence`, `artillery`, `infantry`, `air_power`; unlisted ones weigh 1, 0 never). A personality shifts the doctrine a little (Defence in depth digs in more, Air power is keener on call-ins, Raider sends bigger raids, Artillery keeps more guns at home) and decides what it builds and how it fights. |
| `theme` | Interface colours, `[r, g, b]` or `[r, g, b, a]`: `plate`, `plateDark`, `plateLight`, `inset`, `brass`, `brassDim`, `stencil`, `stencilDim`, `stripe`, `stripeLight`. |
| `look` | The voxel art (below). |
| `camp` | Where the army lives under canvas (9.20): biome ids (`["desert"]`) or `"all"`. On maps of those biomes its base buildings are **field camps** - tents, lorries, fuel under camouflage nets, a workshop under a canvas fly, a bunker of sandbags and logs - drawn from `<model>_camp` art (the built-in models `yard`, `power`, `refinery`, `barracks`, `post_office`, `logistics_warehouse`, `logistics_office`, `factory`, `bunker` have it); elsewhere it builds in brick and concrete. Only the look changes: the buildings' rules are the same. Shipped: the US Army, the Marines and the Commonwealth everywhere, Britain everywhere but the desert (Egypt was its old base), Germany in the desert (the Afrika Korps), the Soviet Union in the desert and the tropics, France in the snow, Japan in the desert. `--base-style camp\|fixed` forces either for every army (testing). |
| `biomeLooks` | Looks for one kind of country (9.18), by biome id (`temperate`, `winter`, `desert`, `tropical`, `urban`): each gives only what differs from `look` there. `{"tropical": {"uniform": [...], "helmetCover": [...]}}` is the US Army's Pacific look. Baked as `<model>@<faction>~<biome>` for the models the army fields, and used on maps of that biome. An army `"base"`d on another inherits them; `"biomeLooks": {"_remove": true}` drops them. |

`look` dresses every built-in model for the army - each one is baked once per
army as `<model>@<faction>`:

* Colours: `base` (paint), `uniform`, `helmet`, `webbing`, `blanket`, `cap`;
  `camouflage` (two colours laid in patches) or `fade` (plain paint worn in
  two colours); `tent` (9.20): the canvas of its field camps (US olive drab,
  British khaki, Afrika Korps sand), also the garnish of their camouflage nets.
* `helmetCover` (9.18): two colours of camouflage helmet covers, laid in
  blotches over the helmets (the Marines).
* Kit: `helmetShape` (`flared`, `round`, `brodie`, `m1`, and since 9.18 `type90` - the Japanese helmet with its star and neck flap), `crewHat` (`cap`,
  `padded`, `beret`, `tanker`), `antiTank` (`rocket`, `rifle`, `bazooka`),
  `marking` and `wingMarking` (`cross`, `star`, `flash`, `white_star`,
  `roundel`, `star_bar`, and since 9.17 `maple`, `lorraine` - the cross of
  Lorraine, the tricolour on small vehicles - and `cocarde`, the French
  roundel; since 9.18 `sun`, the hinomaru; `none`).
* Families of designs: `vehicles`, `aircraft` and `buildings` - `german`,
  `soviet`, `british`, `american` or (9.18) `japanese` - decide what a `tank`, a `halftrack`, a
  `plane_bomber` or a `barracks` looks like. `families` takes single slots from
  another family: a Commonwealth army in British kit with Shermans is
  `"vehicles": "british", "families": {"tank": "american"}`.

Models only one army fields (`firefly`, `sherman_76`, `calliope`, `m36`,
`long_tom`, `bar_team`; since 9.17 `ram`, `kangaroo`, `wasp`, `marmon`,
`somua`, `b1bis`, `m10`, and the men `digger` - slouch hat and Owen gun -,
`gurkha`, `kepi` - the Legion's white kepi - and `goumier` - striped robe and
turban -; since 9.18 `amtrac`, `amtank`, `sherman_usmc`, `zippo`, and the men
`lunge_mine`, `satchel`, `knee_mortar`, `tree_sniper` and `flamethrower` -, each man with his `_dug` and `_bags` posts) are named directly as a unit's `model` and baked only
for the armies whose units use them. An army without a `look` borrows the
first one; units of a faction the file doesn't list still play, with the
default doctrine. `pioneer_tool validate` checks every look and doctrine.

## Armour classes (changed in 0.9.1, Milestone 9.4)

A unit's `armor` is one of `infantry`, `soft` (cars, carriers, lorries,
self-propelled guns), `light`, `medium`, `heavy` (tanks by weight; casemate
tank destroyers are `heavy`) or `structure`. Each warhead gives a percentage
against each. `soft` is new: before 9.4 cars were `light`, light tanks
`medium` and medium tanks `heavy`. A mod written for the old classes still
loads (a warhead without a `soft` column uses its `light` one for soft
vehicles), but its units keep the class they name, so check them against the
new meanings. Armour-piercing guns now use one of three warheads: `ap_light`,
`ap` or `ap_heavy`. Since 9.20 the aircraft guns of strafing runs use their own warhead,
`strafe` (men 100 %, light vehicles 60 %, medium 12 %, heavy 4 %, buildings
15 %): armour-piercing rounds did a quarter damage to men and bullets nothing
to vehicles, so neither suited guns raking a column.

## Income, logistics and levies (new in 0.9.1, Milestone 9.6)

These keys in `buildings.json` and `units.json` drive the economy:

| Key | On | Meaning |
| --- | --- | --- |
| `income` | a structure | Supplies a minute for as long as it stands. |
| `perYard` | a structure | How many of it a side may have for each Construction Yard it owns (0 or absent: no limit). |
| `aura` | a structure | `{ "radius": tiles, "fireRate": percent }`: friendly units within the radius fire that much faster. The best aura in reach counts; they don't add up. |
| `role` | a structure | `post`, `warehouse`, `fuel` are the income buildings (the computer builds them by role); `office` is the building that goes up on a captured logistics point (one per army, `cost` 0, never built from the sidebar); `yard` is where convoys pay in. |
| `convoy` | an `office` | How many trucks an office keeps running. |
| `freeUnit` | a structure | The unit that arrives with it (an office gets `convoy` of them). |
| `capacity` | a unit | A supply truck: the supplies it pays in each trip. A unit with a `capacity` runs convoys. |
| `builtAt` | a unit | Now also `post` (the Post Office: levy infantry) and `warehouse` (the Logistics Warehouse: supply trucks), besides `barracks`, `factory` and `yard`. |

A mod that still has a building with the old role `depot` loads, but nothing
earns on a supply point any more: give it an `income` and a `perYard`
instead. Maps keep their `supplyPoints` list; those are the logistics points
now.

## Call-ins: air and naval support (new in 0.9.3, Milestone 9.14)

Call-ins live in `buildings.json` under `"support"`, a list beside
`"units"`; a mod's list merges into the game's by `id` like units do.

```json
"support": [
  {"id": "ger_bombing", "faction": "ger", "name": "He 111 bombing raid", "kind": "bombing",
   "requires": ["ger_air_post"], "cost": 1100, "charges": 1, "recharge": 300, "cooldown": 30,
   "planes": 3, "shots": 6, "weapon": "bomb_250", "length": 10, "speed": 100, "delay": 6, "aaChance": 10,
   "description": "Bombers fly a line across the target..."}
]
```

| Key | Meaning |
| --- | --- |
| `kind` | `bombing` and `strafing` (a line, `length` tiles, `shots` per plane), `attack` (`shots` per plane round one point, `radius`), `recon` (reveals `radius` tiles for `duration` seconds), `supply` (`crates` worth `crateValue` each; anyone may take them), `paradrop` and `landing` (`units`), `naval` (`shots` over `duration` seconds within `radius`; only within `seaRange` tiles of open sea). |
| `aircraft` | `fighter`, `attack`, `bomber`, `transport` or `recon`: the model drawn (defaults by kind). |
| `requires` | Structures that open it: while the side owns one, it recharges. Leave it out for a call-in only a mission's script opens. |
| `cost`, `charges`, `recharge`, `cooldown` | Supplies per call; how many it holds; seconds for each new charge (they start empty); seconds between calls. |
| `planes` (1-8), `speed` (leptons a tick), `delay` (seconds before they come) | The flight. |
| `weapon` | From `weapons.json`: what the bombs, guns, rockets or shells do. |
| `units` | `["ger_rifleman*8", "ger_mg_team*2"]`: who jumps or comes ashore. |
| `aaChance` | Percent chance a flak gun under the flight brings a plane down, each second. |
| `model` | Optional: the ship or boat model. |

A weapon with `"antiAir": true` fires at planes overhead (and at the ground
as usual). The game's armies each have a liaison post (`role: "airpost"`,
one per construction yard) and a flak pit (`model: "flak_pit"`); the
computer player builds those by role and model.

## Combat keys (new in 0.9.4, Milestone 9.15)

| Key | On | Meaning |
| --- | --- | --- |
| `"smoke": seconds` | a weapon | Its rounds lay a smoke cloud where they land, as wide as their burst. |
| `"spotter": true` | a unit | An observer: indirect fire on what it sees lands half as wide. |
| `"flame": true` | a weapon | A flamethrower (9.17): drawn as a jet of fire with burning ground where it lands, and men in trenches, behind sandbags, dug in or in a building get no protection from it. Give it `"projectile": "shell"`, a short range and a little splash, and a warhead strong against infantry (the game's is `flame`). |
| `"nightSight": percent` | a unit | Night-trained men (9.17): it keeps that share of the sight night and bad weather take away (60: at night, where others see 55 %, it sees 82 %). |
| `"resolve": percent` | a unit | Men who fight to the last (9.20): that share of the suppression they take, and of the morale they lose under fire or when friends fall close by, is shrugged off (0-90). The Japanese infantry have 40 (the Naval Landing Force 50). |
| `"escort": {"radius": tiles, "cover": percent}` | a unit | An armoured carrier (9.17): friendly infantry within the radius (up to 6 tiles) take that much less damage. The best escort counts; they don't add up. |
| `"expend": true` | a weapon | Used once and the man with it (9.18): a lunge mine. The firer dies with the shot. |
| `"stayHidden": true` | a unit | A tree sniper (9.18): hidden in woods and jungle (at their edge too) and firing doesn't give him away; enemies within three tiles, or scouts, still find him. |
| `"spiderHole": {"reveal": tiles, "tunnel": tiles}` | a fortification with `garrison` | A hidden position (9.18): the enemy sees neither it nor the men in it until one of his units comes within `reveal` tiles (up to 8), a scout sees it, or the men open fire (and for six seconds after). Holes of one side within `tunnel` tiles (up to 40) of each other are joined: men in one ordered to occupy another go underground and come up there, unable to fire for the time the crawl takes. Make it a trench piece (`"category": "fortification"`, `cover`, `garrison`, `"targetable": false`) to have the men sit in it. |
| `"locomotor": "amphibious"` | a unit | Tracks on land, and swims in water of any depth (9.18): amphibious tractors. What stops tracks stops it. |
| `"garrison": men` | a unit | A transport (9.18): infantry board it (an `Occupy` order on it), ride inside, and get out (`Unload`) only where there is dry ground beside it. Knocked out ashore, the men bail out at half health; sunk at sea, they are lost. |
| `"sightHeight": tiles` | a structure | Line of sight (9.25): how high it stands above the ground, for what it hides behind it (0 to 8). Left out: houses and halls 1.5, pillboxes 0.6, gun pits 0.3, bunkers 0.45, trenches, wire, mines, spider holes and bridges 0. Churches and water towers have 3, ruins 0.8. |
| `"arc": true` | a weapon | Fired high on an arc (9.25): indirect at any range (needs no line of fire, only a friendly eye on the target, else fires at its chip, wider), drawn as a shell in flight with a whistle before it lands. Howitzers, mortars, rocket artillery. |
| `"mine": {"weapon": id, "against": "infantry" \| "vehicles" \| "any"}` | a fortification | A minefield: unseen by the enemy, goes off under the first enemy of that kind (then is gone); enemy engineers (`repair` > 0) lift it. Give it `"blocks": []`, `"autoTarget": false`, `"targetable": false`. |

Indirect fire (shells reaching 12 tiles or more) gives the gun away to the
enemy for three seconds. Suppression, morale, prone and pinned, and the
ambush volley need no keys: they apply to every infantry unit.

## Unit abilities (new in 0.9.4, Milestone 9.15)

`units.json` has an `"abilities"` list beside `"units"` (mods merge it by
`id`); a unit lists up to four by id: `"abilities": ["grenade", "sprint"]`.

| Key | Meaning |
| --- | --- |
| `kind` | `throw` (one round of `weapon` at a point within `range` tiles; out of reach, the unit walks up first), `barrage` (`shots` rounds of `weapon` over `duration` seconds), `sprint` (`percent` faster for `duration`), `dig_in` (`percent` less damage until it moves), `charge` (`percent` faster for `duration` toward a point, deaf to fire, half as hard again at close quarters), `rally` (men within `radius` tiles: suppression gone, morale steadied, the broken stop running). |
| `cooldown` | Seconds before the same unit may use it again. |
| `charges` | Uses a battle (0 or absent: no limit). |
| `cost` | Supplies a use. |
| `name`, `icon`, `description` | The tooltip, the button's label, the text. |

## The rules editor

Open it from **Mods and creation tools**, or from the Live Scenario Editor
(F2 → **Battle** tab → **Rules editor**) while you play.

* Four tabs: **Units**, **Buildings**, **Weapons**, **Warheads**. Search and
  filter by side on the left; **New**, **Copy** and **Delete** below the search.
* The form shows every field with what it means (hover the name). Fields not
  set show the default in grey; the **–** button beside a field clears it back
  to the default.
* Fields you changed turn gold; hover one to see what it was. In the list, `*`
  marks a changed entry and `+` a new one.
* **What it adds up to** works out the numbers that matter: damage per second
  against each kind of armour (with the HE round a gun switches to against
  infantry), range, speed in tiles per second, health per 100 supplies, and
  what needs or carries it.
* **Live** (on by default) puts every change into the running battle as soon
  as the rules check out: change a tank's armour and the next shell that hits
  it uses the new number. **Apply to battle** does it by hand.
  * Units already on the map get the new health cap, guns, turrets and supply
    loads at once.
  * A unit or weapon deleted mid-battle stays for what is already on the map,
    but nobody can build it any more. It goes in the next battle.
  * A building's footprint and what it blocks change in the next battle, not
    under buildings already standing (the bar at the bottom says so).
  * A battle whose rules were changed can't be saved as a replay.
* **Save to mod** writes only the differences from the rules below that mod
  into its `rules\` folder. Pick one of your own mods in the **Mod** box, or
  type a name and press **Make**. If the mod isn't enabled yet, it is switched
  on from the next start or mod change.
* **Undo all changes** goes back to the rules as they were when you opened the
  editor.

## Sprites (the classic view)

The sprite studio was removed in 0.9.1: the battle is now drawn in 3D from the
voxel models, so a repainted sprite only shows in the classic 2D view and on
the sidebar's pictures. Sprite overrides in a mod's `art/` folder still load
(see [ART_PIPELINE.md](ART_PIPELINE.md)), and `--export-sprites` still writes
the sprites out for painting.

## Panels of your own: interface scripts (new in 0.9.2)

A file `ui/<name>.lua` in your mod can put a window on screen. It is Lua,
but a different Lua from a mission's script: it **looks and draws, and
cannot change the battle**. That is why it may do things a mission script
may not (random numbers, the clock) and why it never breaks a replay.

```lua
-- ui/losses.lua
local lost = 0

on("unit_died", function(e)
  if e.owner == game.player then lost = lost + 1 end
end)
on("battle_started", function() lost = 0 end)

panel{
  title = "Losses",
  draw = function()
    ui.heading(lost .. " lost")
    ui.text("Supplies: " .. game.supplies)
    saved.note = ui.input("Note", saved.note or "")
    if ui.button("Reset") then lost = 0 end
  end
}
```

Open it with `ui.panel "Losses"` in the console or from `ui.kit` (tab
Scripts); it is open again at the next start. The game's own example is
`content/ui/battle_report.lua`.

| You write | It does |
| --- | --- |
| `panel{title=, draw=, open=}` | Declares a window. `draw` runs every frame while it is open. Titles must differ. |
| `on("event", function(e) ... end)` | Hears an event (table below). |
| `ui.text(s)`, `ui.heading(s)`, `ui.faint(s)`, `ui.good(s)`, `ui.warn(s)`, `ui.bad(s)`, `ui.mono(s)` | A line of text in that style. |
| `ui.button(label)` | A button; true in the frame it is clicked. |
| `v = ui.checkbox(label, v)` | A tick box; returns the value (and whether it changed). |
| `v = ui.slider(label, v, min, max)` | A slider. |
| `v = ui.input(label, v)` | A line of text to type. |
| `ui.progress(0..1, label)` | A bar. |
| `ui.same_line()`, `ui.separator()`, `ui.tooltip(s)` | Layout; a tooltip for the widget before it. |
| `game.<name>` | Reads the battle (list below). Writing to it is an error. |
| `saved` | A table kept between runs (numbers, text, true/false and tables of them). |
| `tr("key")` | A word from the string tables (below). |
| `console("speed 2")` | Runs a console line and returns what it printed. Not while the script loads. |
| `log(...)` | Writes to the game's log. |

`game`: `in_battle`, `tick`, `seconds`, `player` (the side you command, from
0), `supplies`, `selected` (how many units), `phase`, `phase_name`,
`phase_seconds`, `fps`, `clock`, `language`.

Events, each with `e.owner`, `e.x`, `e.y` (tiles), `e.amount`, `e.text`, and
`e.unit` (a unit id) where a unit is concerned: `battle_started`,
`battle_ended`, `unit_died`, `unit_ready`, `structure_placed`,
`structure_sold`, `player_defeated`, `player_won`, `message`,
`transmission`, `objectives_changed`, `group_formed`, `point_captured`,
`convoy_arrived`, `countdown_done`, `phase_changed`, `wave_arrived`.

A mistake is written to the log and shown by `ui.scripts`; the game goes
on. A panel that fails three frames running is closed until you open it
again. Scripts are read again when you save the file, so you can write one
with the game open. There is no `require`, `io` or `os`.

## Words and languages (new in 0.9.2)

The interface is being moved to string tables: files `lang/<id>.json`.

```json
{ "language": "ms", "name": "Bahasa Melayu",
  "strings": {
    "settings": { "display": { "interface_size": "Saiz antara muka" } },
    "my_mod.tanks_ready": "{n|# kereta kebal} sedia"
  } }
```

* A mod's `lang/en.json` is laid **over** the game's, key by key: add your
  own words under a prefix of your own, or change the game's.
* A file for another language makes that language appear in Settings →
  Display. Whatever it lacks is shown in English.
* `{name}` is filled in by the game. `{n|# unit|# units}` picks a form by
  the number; `#` is the number. English, German and most others give two
  forms; Malay, Japanese, Chinese and others one; Russian, Ukrainian,
  Polish, Czech three (one, few, many). The rule follows the language id;
  `"plural": "slavic"` (or `none`, `one-other`, `french`, `polish`,
  `czech`) sets it by hand.
* `lang.missing` lists what your language hasn't translated and any key you
  misspelt; `lang.pseudo 1` shows which text on screen comes from the
  tables at all. **Most of the game's text is not in the tables yet**: it
  moves over as each screen is rebuilt, so a full translation is not
  possible today. The keys that exist are in `content/lang/en.json`.
* The game's fonts (`fonts/ui-regular.ttf`, `ui-bold.ttf`, `mono.ttf`) cover
  Latin, Cyrillic and Greek. A mod can replace them with files of the same
  names, for another script or another look; put the font's licence beside it.

## Checking a mod: pioneer_tool and the asset browser (new in 0.9.2)

`pioneer_tool` comes with the game. Before you share a mod, let it look:

```
pioneer_tool validate --mod my_mod            the game's content with your mod on top
pioneer_tool validate --mod my_mod --notes    ... and the notes too
pioneer_tool validate --mods DIR --mod my_mod a mod (a folder or a pack) from another mods folder
```

It names every problem with the file, the place in it and what is wrong:
JSON that doesn't parse (line and column), a key written twice, a file
named but not there (or spelt in other capitals: that works on Windows and
fails on Linux), sounds with unknown or out-of-range fields, recordings that
don't decode, broken models, text keys a language has that English
doesn't, interface scripts that don't load, rules that don't fit together,
units off a map, mission scripts with mistakes, campaigns with missing maps
or briefings. Errors are what will go wrong; warnings what probably isn't
meant; notes are worth knowing. `pioneer_tool checks` lists the checks;
`--only sounds,references` runs some of them.

In the game, **F7** opens the asset browser: every file, which layer it
comes from and which mod replaces it, what it uses and what uses it.
**Check** runs the same checks and marks the files. `kind:sound`,
`from:my_mod`, `is:problem`, `is:missing` and plain words filter the tree.

`pioneer_tool diff old.pnpack new.pnpack` lists what changed between two
versions of a mod - a start for its release notes.

## Sounds of your own: the sound bank editor (new in 0.9.2)

`tools.banks` in the console opens the sound bank editor. Choose one of your
mods at the top: edits go into `audio/banks/edits.json` in it. Pick a sound,
change its volume, range, pitch or limits, add recordings (any `.ogg` or
`.wav` under `audio/`, the game's or your mod's) and press **Play** to hear
it as the game would. **Save** (Ctrl+S) writes the file; the game picks it up
at once. The game's own files are never changed: your mod carries only the
sounds you changed, and **Revert** takes a sound out of it again. Undo and
redo with Ctrl+Z and Ctrl+Y.

Models: `tools.models` opens the model viewer with every unit; infantry can
be seen on the skeleton in every pose, and **Export .glb** takes any of them
to Blender.

## The console, for testing a mod

Press **`** or **F9** in the game. For mod work the useful lines are:

| Type | To |
| --- | --- |
| `cheats 1` | Allow the testing commands below |
| `spawn my_new_tank 4` | Put units under the mouse (Tab lists every unit and building id, your mod's included) |
| `credits 20000`, `side 1`, `reveal` | Give a side supplies, command another side, see everything |
| `speed 8`, `pause`, `restart` | Run the battle fast, stop it, start again |
| `log.level content debug` | Make the content loader say more in the log |
| `vfs.which rules/units.json` | Show every copy of a file, the game's and each mod's; the last one listed is the one in use |
| `assets.info campaigns/my_war/campaign.json` | Show what a file uses and what uses it; a map or briefing the campaign names but that is not there is marked MISSING |
| `mod.list`, `mod.pack my_mod` | List the mods; pack one into a single file |
| `tools.validate`, `tools.assets`, `tools.banks`, `tools.models` | Check the content; open the asset browser (F7), the sound bank editor, the model viewer |
| `bind f6 "spawn my_new_tank 4"` | Put a line you type often on a key |

Lines you want at every start (binds, `cheats 1`) go in `autoexec.cfg` in the
user folder. The full list of commands is in [ENGINE.md](ENGINE.md).

## Saves, replays and mods

Saved games and replays record the mods they were made with and a fingerprint
of the rules.

* Loading a **saved game** needs the same mods enabled; the game says which.
  If a mod was edited since, the game still loads and units take the new rules.
* A **replay** needs exactly the same rules, or it would play out differently;
  it is refused otherwise.

## A worked example

`mods\example_veterans` comes with the game. It makes grenadiers cost 12
instead of 10, makes rifles a little more accurate, and adds a **Veteran
Grenadier** that the barracks trains once you have a watchtower. Its whole
rules folder is two short files. Enable it in the Mods page to try it.

## Line of sight, artillery and infantry (0.9.14-0.9.16, Milestones 9.25-9.27)

- Sight and fire are cast over each tile's ground plus whatever stands on it (`sightHeight`, wrecks, rubble); woods
  cost a tile of reach each, smoke stops it. Garrisons see from their building's roof.
- Infantry foot speeds in `units.json` were raised by half in 9.26 (riflemen 10 to 15): a mod's own infantry will
  look slow beside them until it does the same.
- Lorries for riding infantry are the army's supply lorry: the first wheeled unit of the faction with a `capacity`.
  An army without one shows its men as they are, riding.
- Roads: tiles that are mostly road get `TileInfo::road` and move wheels at 130 %, men and tracks at 110 %.
- Portraits for the unit panel: `art/portraits/<unit id>.png` in `content/` or a mod (list: `docs/PORTRAITS.md`).

## Towns, turned buildings and ground marks (0.9.17, Milestone 9.28)

- **The town set**: 96 neutral buildings (`neutral_<piece>` in `rules/buildings.json`) and 64 new map props. The
  generator's catalogue of pieces (footprint, regional styles, role, how often it is picked) is
  `engine/src/map/town_catalog.cpp`; the buildings' entries are written by `tools/town/town_buildings.py`
  (`python3 tools/town/town_buildings.py`), and `tests/test_content.cpp` checks that the entries, the catalogue and
  the models agree. A mod may change the entries' numbers (health, garrison, sight height) freely; a footprint
  must stay what the catalogue says.
- **Buildings at any angle**: a map lot or a placed unit can carry a turn (`yaw`, 0-4095 a full turn). Map files
  store it as a fifth number on a prop, `"rotated": true` on a unit (its `facing` is then its exact turn). A
  turned building holds the tiles whose middles lie inside its turned footprint.
- **Ground marks**: a map file's `"marks"` array paints the ground: `[kind, area, half width x 100, direction,
  x0 x 100, y0 x 100, ...]` - a line (area 0) or a filled polygon (area 1) in tiles. Kinds: asphalt, cobbles,
  flagstones, kerb, dirt, gravel, trodden, ruts, ploughed, crop, mown, chalk, garden, stubble, pasture.
  Direction (0-255 a half turn) runs the furrows of fields.
- **Roads**: no player may place a building (other than a fortification) on a road tile.
- Testing: `PIONEER_DEBUG_TOWN=1` prints the generator's town statistics; `LEGION_WEAR_DEMO=1` wears the ground
  round every base as if it had stood three minutes; `--town-demo` shows every civilian building
  (`LEGION_GALLERY_ROW=n` moves the camera n rows down it).

## Barriers and joined surfaces (0.9.18, Milestone 9.28b)

- **Barriers**: a map file's `"barriers"` array holds fences, walls, hedges, railings and vine rows as lines:
  `[prop kind, variant (255: mixed), closed (0/1), [x0, y0, x1, y1, ...]]` with an optional fifth element, the
  gates `[[x, y, ...]]`, all in leptons (256 a tile). The props along them are not saved: the game lays them when
  the map loads, each piece stretched to fit its run (a new prop field `len`), posts (`fence_post`, a new prop
  kind) at free ends and gates. Fence-like props placed one by one in older maps still load as they were.
- Joining (`Map::addBarrier`): an end within 0.55 tile of another barrier's corner moves onto it, else onto its
  side (which gets a corner there); a corner within 0.3 of another's corner is that corner; parts lying within
  0.3 of an existing, parallel barrier are dropped; runs of the same kind and look meeting end to end merge.
- **Marks**: a line mark's second number 2 means square ends (`[kind, 2, half width, ...]`). Kerbs need no
  marks: the terrain draws one wherever flagstones meet asphalt or cobbles. Worn and grown kinds (trodden, dirt,
  pasture, lawns, gardens, fields) are drawn with soft, ragged edges. On a map with marks, the road ground layer
  is not drawn where marks are; it only says where units move as on a road.

## Damage looks, props, vehicles, railways and bridges (0.9.19, Milestone 9.29)

- **Damage states**: every structure has four looks, picked by health (intact from 70 %, damaged from 35 %, badly
  damaged below, a ruin when it falls). They are made from the building's own voxel model, so a modded building
  gets them for nothing. Rules side: a building's `garrison` is its room intact; damaged it holds three quarters,
  badly damaged half (rounded up). Field works (sandbags, wire, traps, mines, trenches, spider holes) leave no ruin.
- **New prop kinds** (map files store props by number; these come after `fence_post`): `car` (5 variants, 4 burnt
  out), `van`, `lorry`, `bus`, `tram`, `motorbike`, `horse_cart`, `rubble_pile`, `bomb_crater`, `burnt_tree`,
  `woodpile`, `well_house`, `gateway`, `shrine`, `fuel_drums`, `ammo_crates`, `tent`, `field_kitchen`, `radio_post`,
  `aid_station`, `supply_dump`, `hedgehog`, `road_block`, `mil_signpost`, `sandbag_pile`, `abandoned_gun`, and the
  barriers `dragons_teeth`, `wire_fence`, `concertina`, `wattle` (lay them in `"barriers"` like fences). Railway
  pieces (`rail_track`, `rail_crossing`, `rail_bridge`, `buffer_stop`) are laid from the railways and not saved;
  `rail_signal` may be placed.
- **Scenery vehicles**: a map file's `"vehicles"` array: `{"type": "<unit id>", "x", "y" (leptons), "yaw",
  "turret" (0-4095, the turret's turn from the hull's), "look": 0 abandoned | 1 burnt out}`. A **capturable**
  vehicle is a unit placed with owner 255 and flag 32 (`kScriptCapturable`, with 4 and 2: not a target, not for
  the computer) and stance 2; the Mission Maker's inspector sets all that ("Vehicle setting").
- **Railways**: `"railways": [[x0, y0, x1, y1, ...], ...]` in leptons. Number = position in the list (Send a
  train uses it). Units of the rules with `"train": true` are railway cars (they may have `"speed": 0`); the
  trains' make-up is fixed in `engine/src/sim/trains.cpp` and uses `neutral_locomotive`, `neutral_tender`,
  `neutral_boxcar`, `neutral_flatcar`, `neutral_tanker_wagon`, `neutral_coach`, `neutral_armoured_wagon`,
  `neutral_flak_wagon` (change their numbers freely; keep the ids).
- **Bridges**: `"bridge": true` buildings with the models `bridge`, `bridge_wood`, `bridge_steel`,
  `bridge_pontoon`, `bridge_bailey`, `viaduct`, `viaduct_steel`; `"bridgeLift"` (height units, 64 a tile) raises
  the deck above its banks (the two viaducts use 48: their models have the longer piers for it).
- **Placements**: a unit in a scenario may carry `"colour"` (a civilian building's wash: 0 automatic, 1 as built,
  2-7 cream, ochre, rose, blue-grey, sage, smoke grey).
- **Scripts**: actions `send_train` (value: railway, player: side, player2: 0 goods, 1 supply, 2 armoured,
  3 evacuation, 4 flak, 5 a locomotive; text: the cars' name; scaled: from the far end) and `stop_train` (text,
  value 0 stop / 1 run on). Event `vehicle_captured` for interface scripts.
- Testing: console `batter <percent> [radius] [x y]`; `--damage-demo`, `--rail-demo`; in the tests,
  `LEGION_MODEL_PNG=<folder> LEGION_MODELS=<model>,prop:<kind>,joined:<set>,wreck:<model>` bakes pictures of
  models, `LEGION_DAMAGE_PNG=<folder>` the damage looks of a few buildings.
