# The Mission Maker

The Mission Maker is where missions and campaigns are made. Open it from the
main menu (**Mission Maker**). It is the scenario editor laid out for
missions: a bar along the top, the mission panel down the left, the phase
board along the bottom and the map in the middle, with no game sidebar.

New to it? **Help → Take the tour** walks you through making a small mission
in about five minutes; every step goes on by itself once you have done it.

## Your first mission

1. **The wizard.** The Mission Maker opens with the new-mission wizard
   (later: **File → New mission...**).
   - *Kind of mission*: Attack, Defend, Hold until relieved, Breakthrough,
     Escort, Beach landing, Raid, Last stand, or an empty mission. Hover a card
     to see what it makes.
   - *Map*: a new map (size, landscape, layout, seed, villages) or one that
     exists (the skirmish maps and your own). A beach landing makes a
     beachhead, with the sea along your edge.
   - *Sides*: your army, the enemy, an ally if you like; how hard the enemy
     computer plays; whether it may build a base and train (off: it fights
     with what the mission gives it, like a garrison); your supplies.
   - *Name*: the title and the opening words shown as the battle begins.
   **Create** builds the whole mission: the places, the phases, the goals,
   the waves, both forces on the map and the triggers that tie them together.
2. **Test it.** Press **Test** on the top bar. You play it as a player would.
   **F2**, or the bar at the top of the screen, brings you back to the
   Mission Maker exactly as you left it. The little arrow beside Test plays it
   on easy, normal or hard, or from a later phase.
3. **Change it**, page by page (below), and test again.
4. **Save it**: **File → Save as...** (Ctrl+S after that). The mission is also
   autosaved to `maps/autosave/` every minute and a half while you work.

Every change can be undone: **Ctrl+Z**, **Ctrl+Y** (or the arrows on the top
bar), the script as well as the terrain and the units. Undo of the script and
the terrain survives a test.

## The top bar

| | |
| --- | --- |
| **File** | New mission (the wizard), open, save, save as; the campaign page; leave |
| **Undo, redo** | Ctrl+Z, Ctrl+Y |
| **Simple / Advanced** | Simple shows the everyday pieces; Advanced every condition and action there is, the full side settings, set-piece flags and the mission's Lua script |
| **Test** | Play from the start; the arrow: easy / normal / hard, or from a phase |
| **Problems** | The checker, always watching (below) |
| **Phases** | Shows or hides the phase board |
| **Help** | The tour, the script reference |

## The pages

- **Mission** – title, author, opening words; the sides (name, army, who
  plays it, ally or enemy, supplies in Advanced); difficulty; the hour and the
  weather.
- **Map** – the terrain tools and placing units, as in the scenario editor
  (and the full sides tab in Advanced). Units placed here can be named in the
  inspector, so triggers can find them.
- **Places** – **areas** and **paths**. Drag on the map to draw an area;
  click one to choose it, drag it to move it, drag a corner to resize it.
  Paths: **New path**, then click on the map to add points, drag a point to
  move it, right-click to take it away. A path can loop (a patrol).
- **Story** – the triggers (below).
- **Goals** – objectives the game keeps score of by itself: destroy, reach,
  clear, hold, survive, escort, protect. Each begins with its phase and can do
  things when it is done or fails.
- **Waves** – units that arrive together: which, how many on **easy, normal
  and hard** side by side, where, after how long, how often, and what they do
  on arrival (attack or move to an area, follow a path). The page says what
  sends each wave, and sends one as a phase begins with one click.
- **Set pieces** – civilians, the prison camp, reinforcement call-ins,
  sound emitters, the war beyond the map, veterancy and the core force, and
  rules for reactive groups (below).
- **Scenes** – cutscenes and scripted scenes on a timeline (below).
- **Campaign** – putting missions together (below).

## Triggers as sentences

A trigger is a sentence: *When* something is so, *then* something happens.

> **When** Germany has at least **3 units** in **the Bridge**: **phase
> 'Across the river'** begins and Germany hears on the radio **"Command: Hold
> the bridge."**

The gold words are blanks: click one to pick something else from a list —
a side, an area, a unit type, a phase, a wave, a number. Nothing is typed but
the words people read (messages, radio, objective names).

- **+ when...** adds a condition, **+ then...** an action. The lists can be
  searched; hover a line for what it does, an example and the usual mistakes.
- *all of these / any one of these*: whether every condition must hold, or one.
- *happens once / every time*: a trigger that repeats fires each time its
  conditions hold again (at most once a second).
- A trigger belongs to **the whole mission** or to **one phase**; it is only
  watched while its phase is on.
- **Ready-made...** adds the usual pieces (briefing, capture an area,
  reinforcements, set pieces, a clock, a cinematic opening...).
- In Advanced: **not** turns a condition round, actions can be put in order,
  and **Lua script...** holds code for what triggers can't say (see the Lua
  chapter of `SCRIPT_REFERENCE.md`).

Every condition and action, with its sentence, is in
[`SCRIPT_REFERENCE.md`](SCRIPT_REFERENCE.md).

## Phases

The phase board along the bottom shows the mission as columns, one per phase,
with its goals (green) and triggers (blue) as cards. The first column holds
what belongs to the whole mission.

- **Drag a card** to another column to move it into that phase.
- **Click a phase's name** to change it: when it begins (after which phase,
  on which conditions — a new phase begins when the last one's goals are
  done), what happens as it begins, and its music. Two phases after the same
  one are a branch: whichever's conditions hold first begins.
- Right-click a phase's name to move it earlier or later, or delete it; every
  line that names a phase is renumbered.
- **+ Phase** adds one.

## The checker

The button on the top bar counts the problems the checker finds as you work.
Click it for the list: **Show** takes you to the place; some can be fixed with
one click:

| Problem | Fix |
| --- | --- |
| A trigger is switched off and nothing switches it on | Switch it on |
| A trigger has no conditions | Fire it at the start |
| Nothing sends a wave | Send it as the mission begins |
| A wave comes several times with no time between | A minute apart |
| A trigger waits for a clock that an earlier one stops | Move it up |
| An area reaches beyond the map | Pull it onto the map |
| A line has no area | Use the first area |
| Nothing says Victory | Win when every goal is done |

Problems also show where they are: on the trigger's card and above its
sentences, on the goal, the wave, the path, the area and the phase's column.
The checker also finds places units can't reach (cliffs, water), names that
nothing carries, clocks never started, Lua that doesn't compile and more.

## Difficulty

Players choose easy, normal or hard. The difference is made once, by numbers:
waves bring the counts set for each difficulty, and *units appear* lines
marked *scale with difficulty* bring 70% on easy and 135% on hard. On the
Mission page, **Enemy computers also play a step easier or harder** adds a
change of the computers' level on top (off for new missions).

## Checkpoints

As each phase begins, the battle is kept. After a defeat the player can
**restart from the checkpoint** instead of from the beginning — in scenarios,
in campaign missions and in your tests.

## Set pieces

- **Reactive groups.** Choose a named group, *when* (it has lost so many of
  its men; the enemy is in an area), and *then* (withdraw to an area,
  surrender, break and run, counter-attack an area, call a wave, blow the
  bridge in an area), and **Add the rule**: it becomes a trigger on the Story
  page, where you can change it like any other. Chain rules for layered
  defences: the outpost withdraws to the main line, the main line surrenders.
- **Civilians.** *People in an area* (townsfolk or farm people, how many,
  whether they come out again after hiding) or a *refugee column* along a
  path. Use the counters `civilians_killed`, `civilians_hidden` and
  `civilians_evacuated` in triggers (Counter at least): "if 5 civilians are
  killed, the mission is lost".
- **Prisoners.** Choose the prison camp area. Men surrender by the Surrender
  action or a group's rule; the counters `prisoners`, `prisoners_in_camp`,
  `prisoners_freed` and the condition *Prisoners held* follow them.
- **Reinforcement call-ins.** A name, the units (`ger_rifleman*6,
  ger_halftrack`), the side, the cost, the wait between calls, how many
  times (-1: no limit), where they arrive (an area at a map edge) and where
  they go. A script can bring one in free with *Call reinforcements*.
- **Sounds and the war beyond the map.** Distant guns or a great battle all
  round the map; sound emitters (a sound id, an area, how often).
- **Veterancy and the core force.** Switch veterancy on for experience and
  ranks. For a campaign's core force set the **slots** (how many of the
  player's company may come), the **core areas** they arrive in, and whether
  the mission's own survivors **join** the company afterwards. Missions with
  slots open with the deployment screen.

A campaign's missions can carry a place on the campaign map: `"map_pos":
[x, y]` (0 to 1) in campaign.json; without it they are laid out in order.

## Scenes

A scene is a timeline of events: the camera moving, units acting,
explosions, radio, titles. Make one **from a template** (choose the main
place, a second place and the name of the units that act in it) or start
**empty**, then shape it on the **timeline** that takes the phase board's
place while the page is open.

- **Six tracks.** *Camera*: cut, pan, dolly along a path, orbit, crane, zoom,
  follow a unit, shake. *Actors*: named units spawn, move (walk, run, fight
  on the way), turn, stop, go prone, get in and out, fire, are hurt, die,
  explode, surrender, go into buildings and come out. *Effects*: explosions
  (only the look, or harming), barrages, smoke, fire, collapse, demolish a
  bridge, a flyover, a flare, gun flashes. *Dialogue*: radio, subtitles,
  voice lines, sounds, music, ambience. *Screen*: fades, title cards,
  captions, arrows / lines / rings drawn on the map, objectives, letterbox.
  *Flow*: wait, wait for (named units arrived, dead or alive, a flag or a
  counter, a phase, an objective - giving up after a while), branch (jump
  to another time if something holds), do (fire a trigger, start a phase or
  another scene, call Lua, set a flag, win or lose), end.
- **Editing.** Click an event to edit its fields on the left (hover any
  field for its help). Drag events along the timeline; drag the end of a bar
  to make it longer; double-click a track to add an event there; Delete
  removes the chosen one.
- **Seeing it.** Drag the playhead, or press **Play**: the map shows the
  scene at that moment as the game will - the camera where the scene puts
  it, fades, titles, captions, subtitles, overlays, the letterbox. Units
  don't move in the preview: **Test from here** plays the mission with the
  scene starting at the playhead (F2 comes back).
- **Shot here.** Untick *Show on the map*, frame a shot with the camera
  (turn, tilt, zoom), and press **Shot here**: a camera cut to exactly that
  view at the playhead (it adds a small area named *Shot 1*, *Shot 2*...).
- **When it plays.** *As the mission begins* (the intro), *on victory,
  before the debrief* (the outro), or *when a trigger or a phase plays it*
  with the **Play scene** action. The page says when nothing plays a scene
  and adds the action to a phase's start with one click.
- **Cutscene or not.** A *cutscene* takes the camera: letterbox, no orders,
  and the player can skip it (Space or Enter) unless you untick *Can be
  skipped* - skipping still does what was left to happen in the world. A
  scene that isn't a cutscene plays while the player plays on.
- **Actors.** The units a scene orders about belong to it while it plays: no
  one else commands them. When it ends they go back to their side, unless
  *Keep actors* is ticked.
- **Library.** *Save to library* keeps a scene for other missions (in the
  open pack, so it travels with it; else in your own folder); *Library...*
  brings one in.

Areas, paths, triggers and scenes are named by their names in a scene: rename
one and the checker tells you which scenes lost it.

## Campaigns and packs

The **Campaign** page puts missions together and sends them as one pack.

1. **Make a pack** (a name). It is kept in your mods folder
   (`<user>/mods/<pack>/`), laid out as a mod, so switching it on under
   **Mods and creation tools** plays the campaign at once.
2. Give the campaign a title and its army.
3. Open or make a mission and press **Add the mission open now**: it is saved
   into the campaign as its next mission (from then on, Save writes it there).
   **Open it in the Mission Maker** goes back to a mission of the campaign.
4. For each mission: its act and formation, place and date, and its
   **briefing**, written in Markdown (`# title`, `## heading`, `- bullet`,
   `> quote`, a blank line between paragraphs) beside a preview as players
   will see it.
5. **After it is won**: the next in the list, another mission, or the end;
   and **branches**: *if flag `bridge_blown` is at least 1, go to 'The long way
   round'*. A mission's script sets flags with *campaign flag ... becomes*; later
   missions read them (*campaign flag ... is at least*, *as many units as flag
   ... says*).
6. **Graph** shows the missions as boxes: what follows what (branches in
   blue), and dashed links where a flag set in one mission is read in a later
   one.
7. **Ready to send?** lists what is missing: maps, briefings, a Victory and
   a Defeat in each mission, flags read that no earlier mission sets,
   branches to missions that aren't there.
8. **Export the pack** writes it as one zip in the exports folder, ready to
   send. **Import a pack** (on the Campaign page with no pack open) unpacks
   one from the exports folder into your mods to work on.

The files, for the curious:

```
<pack>/mod.json
<pack>/campaigns/<campaign>/campaign.json
<pack>/campaigns/<campaign>/<mission>.lmap
<pack>/campaigns/<campaign>/<mission>.md
```

`campaign.json` is described in [`MODDING.md`](MODDING.md).

## Keys

| | |
| --- | --- |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+S | Save |
| F2 | Back from a test |
| [ ] | Brush size (Map page) |
| , . | Turn the unit being placed |
| Space | Pause (the battle stands still while you make a mission) |
