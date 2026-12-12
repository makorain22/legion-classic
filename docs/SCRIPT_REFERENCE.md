# Script reference

Every condition and action a Legion Classic mission can use. This file is written by the game from its own script registry (`engine/src/sim/script_registry.cpp`): don't edit it by hand, run the tests with `LEGION_WRITE_DOCS=1` instead.

A trigger fires when all its conditions hold (or any one, if set so) and then runs its actions in order, once, or again and again if it repeats. Any condition can be turned round with *not*. The names in `code` are the ids used in map files and in Lua.

## Conditions

### Time and chance

#### Always (`always`)

True from the first moment of the mission.

*Reads:* when the mission begins

*Example:* A trigger with only this condition runs its actions at the start: the opening radio message, the first objectives.

*Watch out:* On a repeating trigger it fires once a second for ever.

#### Timer (`timer`)

True once this many seconds have passed since the mission began; on a repeating trigger, since it last fired.

*Reads:* when {value} have passed

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Seconds | `value` | seconds | How long to wait. |

*Example:* Timer 300: the counter-attack comes five minutes in. Repeating with Timer 90: a patrol every minute and a half.

*Watch out:* It counts from the start of the mission, not from when the trigger was switched on. To count from an event, add 'Trigger fired' with a delay, or use a countdown.

#### Chance (`chance`)

True this share of the times it is checked. The dice are the simulation's, so a replay rolls the same.

*Reads:* when a {value} chance comes up

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Percent | `value` | percent | How often it is true. |

*Example:* Timer 120, repeating, Chance 50: every two minutes, a raid half the time.

*Watch out:* On a trigger that doesn't repeat it is rolled three times a second until it comes up, which is soon: pair it with a repeating timer.

### Units

#### Units in area (`units_in_area`)

True while the side has at least this many units in the area.

*Reads:* when {player} has at least {value} {unit} in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| Area | `area` | area | The area it looks at. |
| At least | `value` | number | How many units. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* Side 0 has 5 units in 'Bridge': the bridge is reached.

*Watch out:* Buildings in the area count too (field works don't) unless a unit type is chosen. Allies of the side are not counted: add a condition for each, with 'Any one'.

#### No units in area (`no_units_in_area`)

True while the side has no unit (of the type) in the area.

*Reads:* when {player} has no {unit} left in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| Area | `area` | area | The area it looks at. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* The enemy has no units in 'Village': the village is cleared.

*Watch out:* True at once if the side never had units there. Buildings count as units unless a unit type is chosen: a side with a house in the area still has something there.

#### Unit count at most (`unit_count_at_most`)

True while the side has at most this many units on the whole map.

*Reads:* when {player} has at most {value} {unit} left on the map

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| At most | `value` | number | How many units. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* Side 1 has at most 0 units: the enemy force is destroyed. At most 3 tanks: time to send the reserve.

*Watch out:* Buildings count too (field works don't) unless a unit type is chosen, so 'at most 0' waits for the last building as well. A side that has not arrived yet has 0: it is true before the first wave lands.

#### Unit count at least (`unit_count_at_least`)

True while the side has at least this many units on the whole map.

*Reads:* when {player} has at least {value} {unit} on the map

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| At least | `value` | number | How many units. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* Side 0 has 40 'ger_rifleman': the build-up is complete.

*Watch out:* Buildings count too (field works don't) unless a unit type is chosen.

#### Units in area at most (`units_in_area_at_most`)

True while the side has at most this many units in the area.

*Reads:* when {player} has at most {value} {unit} in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| Area | `area` | area or none | An area, or none for the whole map. |
| At most | `value` | number | How many units. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* The enemy has at most 2 units in 'Ridge': the ridge is as good as taken.

*Watch out:* Buildings count too (field works don't) unless a unit type is chosen.

#### Area controlled (`area_controlled`)

True while the side and its allies have at least this many units in the area and no enemy has any.

*Reads:* when {player} holds {area} with at least {value} units and no enemy there

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Area | `area` | area | The area it looks at. |
| At least | `value` | number | How many units. |

*Example:* Side 0 controls 'Crossroads' with 4 units: hold it for the clock to run.

*Watch out:* A single enemy straggler hiding in the area keeps it false.

#### Health below (`health_below`)

True while the side's units (of the type) in the area have, together, less than this share of their full health.

*Reads:* when {player}'s {unit} in {area} are below {value} health together

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it counts, or every side together. |
| Area | `area` | area | The area it looks at. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Below | `value` | percent | Percent of their full health in total. |

*Example:* The garrison in 'Fort' is below 40%: it surrenders.

*Watch out:* Also true when there are no such units in the area (none left).

### Sides

#### Player defeated (`player_defeated`)

True once the side has been defeated (nothing left, or a script said so).

*Reads:* when {player} is defeated

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |

*Example:* Side 2 is defeated: the allied garrison has fallen, fail the objective.


#### Supplies at least (`supplies`)

True while the side has at least this many supplies.

*Reads:* when {player} has at least {value} supplies

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At least | `value` | number | Supplies. |

*Example:* Side 0 has 3000 supplies: enough is stockpiled for the offensive.


#### Kills at least (`kills_at_least`)

True once the side has destroyed at least this many enemy units and structures.

*Reads:* when {player} has destroyed at least {value} enemies

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At least | `value` | number | Kills. |

*Example:* Side 0 has 30 kills: the enemy calls in armour.

*Watch out:* Field works are not counted.

#### Losses at least (`losses_at_least`)

True once the side has lost at least this many units and structures.

*Reads:* when {player} has lost at least {value} units

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At least | `value` | number | Losses. |

*Example:* Side 0 has lost 40: the attack is called off.

*Watch out:* Field works are not counted.

#### Supplies at most (`supplies_at_most`)

True while the side has at most this many supplies.

*Reads:* when {player} has at most {value} supplies

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At most | `value` | number | Supplies. |

*Example:* Side 0 has at most 200: send the supply convoy.


#### Allied with (`allied_with`)

True while the side is allied with another.

*Reads:* when {player} is allied with {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| With side | `value` | side 0-7 | The other side. |

*Example:* Side 2 is allied with side 0: the mutineers have come over.


### Mission state

#### Trigger fired (`trigger_fired`)

True once another trigger has fired, at least so many seconds ago.

*Reads:* when {trigger} fired at least {value} ago

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Trigger | `trigger` | trigger | The trigger that must have fired. |
| Seconds ago | `value` | seconds | How long ago, at least (0: as soon as it has). |

*Example:* 'Bridge taken' fired 20 s ago: the enemy answers twenty seconds after the bridge falls.

*Watch out:* It stays true after the other trigger has fired (for one that repeats, the delay counts from its latest firing). Triggers are referred to by number: deleting or reordering triggers by hand in a map file moves the numbers.

#### Countdown ran out (`countdown_done`)

True once the countdown of this name has run out.

*Reads:* when the clock {text} runs out

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Countdown | `text` | text | The countdown's name. |

*Example:* 'Relief arrives' has run out: victory.

*Watch out:* A trigger that stops or restarts the countdown hides this from every trigger after it in the list. Put the trigger that reacts to the clock running out before any that stop it.

#### Countdown below (`countdown_below`)

True while the countdown is running with at most this many seconds left.

*Reads:* when the clock {text} has at most {value} left

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Countdown | `text` | text | The countdown's name. |
| Seconds left | `value` | seconds | At most this many. |

*Example:* 'Evacuation' below 60 s: the last train whistles.

*Watch out:* False once it has run out: use 'Countdown done' for that.

#### Counter at least (`counter_at_least`)

True while a mission counter is at least this value.

*Reads:* when counter {text} is at least {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Counter | `text` | text | The counter's name. |
| At least | `value` | number | Its value. |

*Example:* 'trucks_through' at least 5: enough supplies arrived.

*Watch out:* A counter nobody has set is 0.

#### Counter at most (`counter_at_most`)

True while a mission counter is at most this value.

*Reads:* when counter {text} is at most {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Counter | `text` | text | The counter's name. |
| At most | `value` | number | Its value. |

*Example:* 'lives' at most 0: the mission is lost.

*Watch out:* A counter nobody has set is 0, so 'at most 0' is true from the start.

#### Objective done (`objective_done`)

True once the objective is done.

*Reads:* when {value} is done

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Objective | `value` | objective number | Its number: the first objective a script adds is 0, the next 1... |

*Example:* Objective 0 is done: add objective 1.


#### Objective failed (`objective_failed`)

True once the objective has failed.

*Reads:* when {value} has failed

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Objective | `value` | objective number | Its number: the first objective a script adds is 0, the next 1... |

*Example:* Objective 2 failed: the bridge is lost, change the plan.


#### Difficulty at least (`difficulty_at_least`)

True if the mission is played at this difficulty or harder.

*Reads:* when the mission is played on {value} or harder

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Difficulty | `value` | easy/normal/hard | The campaign setting. |

*Example:* At least hard: an extra wave. With 'not': a helping hand on easy.


### Campaign and tutorials

#### Men in cover (`in_cover`)

True while the side has at least this many men inside buildings, bunkers or trenches.

*Reads:* when {player} has at least {value} men in cover

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At least | `value` | number | How many men. |

*Example:* Tutorial: six men in cover, go on to the next lesson.


#### Order given (`order_given`)

True once the (human) side has given at least this many orders of a kind.

*Reads:* when {player} has given {order} orders at least {value} times

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| At least | `value` | number | How many orders. |
| Order | `order` | order or any | The kind of order, or any. |

*Example:* Tutorial: the player has given one attack-move order.

*Watch out:* Orders by the computer and by scripts are not counted.

#### Campaign flag at least (`flag_at_least`)

True if a campaign flag is at least this value. Flags are kept from mission to mission.

*Reads:* when campaign flag {text} is at least {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Flag | `text` | text | The flag's name. |
| At least | `value` | number | Its value. |

*Example:* Flag 'tiger_survived' at least 1: the Tiger from the last mission joins this one.

*Watch out:* A flag set in this mission counts at once; flags only reach later missions if this one is won.

### Named units

#### Named unit alive (`named_alive`)

True while a unit with this name is alive.

*Reads:* when {text} is alive

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text | The name the units were given (Name units, Spawn named, or in the editor's inspector). |

*Example:* 'Adler' is alive (with 'not': Adler is lost).

*Watch out:* With no unit of that name it is false, so 'not Named alive' fires at once if the name is misspelt or the unit has not arrived yet.

#### Named unit dead (`named_dead`)

True when no unit with this name is alive.

*Reads:* when {text} is dead

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text | The name the units were given (Name units, Spawn named, or in the editor's inspector). |

*Example:* 'Flak tower' is dead: the way is open.

*Watch out:* Also true before units of that name exist. Guard it with 'Trigger fired' (the trigger that spawns them).

#### Named unit in area (`named_in_area`)

True while at least this many units with the name are in the area.

*Reads:* when at least {value} of {text} are in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text | The name the units were given (Name units, Spawn named, or in the editor's inspector). |
| Area | `area` | area | The area it looks at. |
| At least | `value` | number | How many. |

*Example:* 'Convoy' has 3 units in 'Depot': the convoy got through.


#### Named unit hurt (`named_health_below`)

True while a unit with the name has less than this share of its health.

*Reads:* when {text} is below {value} health

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text | The name the units were given (Name units, Spawn named, or in the editor's inspector). |
| Below | `value` | percent | Percent of full health. |

*Example:* 'Command tank' below 30%: it pulls out.


### Structures

#### Structures at most (`structures_at_most`)

True while the side has at most this many structures (of the type) in the area or on the map.

*Reads:* when {player} has at most {value} {unit} buildings in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side, or every side. |
| At most | `value` | number | How many structures. |
| Unit type | `unit` | unit type or any | Only this type of structure, or any but field works. |
| Area | `area` | area or none | An area, or none for the whole map. |

*Example:* Side 1 has at most 0 'ger_flak_tower' in 'Airfield': the guns are silenced.

*Watch out:* With no type, field works (wire, trenches, sandbags) are not counted.

#### Structures at least (`structures_at_least`)

True while the side has at least this many structures (of the type) in the area or on the map.

*Reads:* when {player} has at least {value} {unit} buildings in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side, or every side. |
| At least | `value` | number | How many structures. |
| Unit type | `unit` | unit type or any | Only this type of structure, or any but field works. |
| Area | `area` | area or none | An area, or none for the whole map. |

*Example:* Side 0 has 2 barracks: the base is established.

*Watch out:* With no type, field works are not counted.

### Mission model

#### Phase is (`phase_is`)

True while the mission is in this phase.

*Reads:* when the mission is in phase {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Phase | `value` | phase number | The phase's number: the first phase is 0. |

*Example:* Phase is 2 (with 'not': any phase but the second).

*Watch out:* A trigger can simply belong to a phase instead: then it is only checked while that phase is current.

#### Phase running for (`phase_elapsed`)

True once the current phase has been running this many seconds.

*Reads:* when the phase has run for {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Seconds | `value` | seconds | Since the phase began. |

*Example:* Phase running for 120 s: two minutes into the defence, the tanks arrive.

*Watch out:* It is about whichever phase is current. Put the trigger in the phase you mean.

#### Goal done (`goal_done`)

True once a goal of the mission model is done.

*Reads:* when the goal {value} is done

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Goal | `value` | goal number | The goal's number: the first goal is 0. |

*Example:* Goal 0 done: the bridge is taken, go to the next phase.

*Watch out:* Goals can run actions of their own when done; this condition is for everything else that should wait on one.

#### Goal failed (`goal_failed`)

True once a goal of the mission model has failed.

*Reads:* when the goal {value} has failed

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Goal | `value` | goal number | The goal's number: the first goal is 0. |

*Example:* Goal 1 failed: the convoy is lost.


#### Script says (`script_says`)

True when a function of the mission's Lua script returns true.

*Reads:* when the Lua function {text} says yes

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Function | `text` | text | The name of a global function of the mission's Lua script. |

*Example:* Script says 'flank_is_open': a test too involved for conditions, written in Lua.

*Watch out:* The function is called three times a second while the trigger waits: keep it cheap, and don't change the world from it.

### Support (call-ins)

#### Call-in ready (`support_ready`)

True while a side's call-in is open and has a charge ready to use.

*Reads:* when {player}'s call-in {text} is ready

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose call-in. |
| Call-in | `text` | call-in id | The call-in's id in the rules (buildings.json, "support"). |

*Example:* Call-in ready 'ger_stuka' for side 0: tell the player the Stukas can be called.

*Watch out:* Ready does not mean affordable: the side may still lack the supplies it costs.

#### Call-in used (`support_used`)

True once a side has called a call-in (or any, if left empty) this many times.

*Reads:* when {player} has called {text} at least {value} times

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose call-ins. |
| Call-in | `text` | call-in id or empty | The call-in's id, or empty for any. |
| Times | `value` | number | At least this many calls. |

*Example:* Call-in used 'gbr_typhoon' 1 time: the first rocket attack went in, carry on with the briefing.


### Cutscenes

#### Scene playing (`sequence_playing`)

True while a sequence (a cutscene or a scripted scene) of the mission is playing.

*Reads:* when scene {value} is playing

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Sequence | `value` | sequence number | The sequence's number: the first sequence is 0. |

*Example:* Scene playing 'Counter-attack': hold the next wave back until the scene is over.


#### Scene played (`sequence_done`)

True once a sequence has played to its end (or been skipped) at least once.

*Reads:* when scene {value} has played

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Sequence | `value` | sequence number | The sequence's number: the first sequence is 0. |

*Example:* Scene played 'Briefing': the attack begins after the opening scene.

*Watch out:* A scene that is stopped by Stop scene without skipping never counts as played.

### Reactive groups and prisoners

#### Group lost (`named_lost_percent`)

True once the units of a name have lost so many percent of the most there ever were (killed, or given up).

*Reads:* when {text} have lost {value} of their men

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text | The group's name. |
| Lost | `value` | percent | At least this many percent of them gone. |

*Example:* 'Outpost' lost 50 %: they fall back to the main line.

*Watch out:* The most there were is counted once a second from the moment the name is given: name a group before the fighting starts.

#### Prisoners held (`prisoners_at_least`)

True while a side holds so many prisoners (men who surrendered with that side's men nearest), in an area or anywhere.

*Reads:* when {player} holds at least {value} prisoners in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side holding them. |
| Prisoners | `value` | number | At least this many. |
| Area | `area` | area or none | Where (or anywhere). |

*Example:* Side 0 holds 10 prisoners in 'Prison camp': the round-up is done.

*Watch out:* Prisoners are freed when their own side comes within three tiles with no guard about. The counters 'prisoners', 'prisoners_in_camp' and 'prisoners_freed' count them too.

## Actions

### Messages and story

#### Message (`message`)

Shows a line of text to a side, or to everyone.

*Reads:* then {player} reads {text}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Text | `text` | text | The words. |

*Example:* "Enemy armour sighted to the north."

*Watch out:* For a speaker's voice with the radio panel use Radio message instead.

#### Radio message (`transmission`)

A radio message: the speaker's name and words appear in the radio panel, typed out, with the radio sound.

*Reads:* then {player} hears on the radio {text}, shown {value:as long as it needs}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Text | `text` | text | Speaker: words. |
| Seconds shown | `value` | seconds | How long it stays (0: by its length). |

*Example:* "Oster: The bridge must hold until nightfall."

*Watch out:* Write 'Speaker: words'.

### Objectives

#### Add objective (`add_objective`)

Adds an objective to a side's list. With an area it is marked on the map while open.

*Reads:* then {player} gets the {value:main|optional} objective {text} at {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Text | `text` | text | What the player must do. |
| Optional | `value` | on/off | A secondary objective. |
| At area | `area` | area or none | Where it is, to mark on the map (or none). |

*Example:* "Take the bridge" at 'Bridge'. Objectives are numbered in the order they are added, from 0.

*Watch out:* The number is the order of adding at run time, not the order of triggers in the list: add objectives in a fixed order, or the wrong one gets completed.

#### Complete objective (`complete_objective`)

Marks an objective as done.

*Reads:* then {value} is done

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Objective | `value` | objective number | Its number: the first objective a script adds is 0, the next 1... |

*Example:* Complete objective 0.


#### Fail objective (`fail_objective`)

Marks an objective as failed.

*Reads:* then {value} fails

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Objective | `value` | objective number | Its number: the first objective a script adds is 0, the next 1... |

*Example:* Fail objective 1: the convoy was lost.


#### Hide objective (`hide_objective`)

Takes an objective off the list.

*Reads:* then {value} is taken off the list

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Objective | `value` | objective number | Its number: the first objective a script adds is 0, the next 1... |

*Example:* Hide objective 1 when the plan changes.


### Winning and losing

#### Victory (`victory`)

The side and its allies win the mission.

*Reads:* then {player} wins

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Who wins. |

*Example:* After the last objective: Victory for side 0.

*Watch out:* A script with a Victory action switches off the usual win (all enemies destroyed): make sure it can be reached. Campaign flags set earlier in the mission are kept only if this is reached.

#### Defeat (`defeat`)

The side loses the mission.

*Reads:* then {player} loses

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Who loses. |

*Example:* 'Adler' is dead: Defeat for side 0.


### Units

#### Spawn units (`spawn_units`)

Creates units for a side in an area.

*Reads:* then {value} {unit} of {player} appear in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose they are. |
| Area | `area` | area | Where they appear. |
| Unit type | `unit` | unit type | What to create. |
| How many | `value` | number | Units to create. |
| Scale with difficulty | `scaled` | on/off | 70% as many on easy, 135% on hard. |

*Example:* 8 'rus_rifleman' for side 1 in 'North road': a wave arrives.

*Watch out:* They appear standing in the area with no orders: follow with Attack-move.

#### Change owner (`change_owner`)

The units go over to another side.

*Reads:* then {units} go over to {player2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| New side | `player2` | side 0-7 | Their new side. |

*Example:* Side 3's units in 'Barracks' go over to side 0: the garrison defects.


#### Destroy units (`kill_units`)

Destroys the units as if killed in battle (wrecks and bodies remain).

*Reads:* then {units} are destroyed

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* Kill 'Bridge charge': the bridge goes up.

*Watch out:* It kills invulnerable units too. To remove units without a trace there is no action yet: move them off first.

### Sides and supplies

#### Give supplies (`give_supplies`)

Adds supplies to a side (a negative number takes them away).

*Reads:* then {player} gets {value} supplies

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Supplies | `value` | number | How many (negative: lose). |

*Example:* Side 0 gains 2000: the supply drop landed.


#### Set alliance (`set_alliance`)

Makes two sides allies, or enemies.

*Reads:* then {player} becomes {value:the enemy|an ally} of {player2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| With side | `player2` | side 0-7 | The side it joins or leaves. |
| Allied | `value` | on/off | On: allies. Off: enemies. |

*Example:* Side 3 becomes an ally of side 0: the garrison changes sides.


#### Income rate (`set_income_rate`)

The side's income runs at this share of normal.

*Reads:* then {player}'s income runs at {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Percent | `value` | percent | Of normal income. |

*Example:* Side 0 at 50%: the supply line is cut.


### Camera and sound

#### Reveal area (`reveal_area`)

The side sees the area from now on.

*Reads:* then {player} can see {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Area | `area` | area | The area it looks at. |

*Example:* Reveal 'Enemy HQ' to side 0 when the spy reports.

*Watch out:* It can't be hidden again.

#### Move camera (`camera_to`)

Jumps a side's view to an area.

*Reads:* then {player}'s view jumps to {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Area | `area` | area | The area it looks at. |

*Example:* Camera to 'Bridge' when it is blown.

*Watch out:* For a glide use Camera pan.

#### Cinematic (`cinematic`)

Letterbox bars and no orders for a side, or back to play.

*Reads:* then {player}'s screen {value:goes back to play|turns cinematic}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Cinematic | `value` | on/off | On or off. |

*Example:* On for the opening pan, off when it ends.

*Watch out:* Always pair an 'on' with an 'off' that is certain to fire: the player can do nothing meanwhile.

#### Pan camera (`camera_pan`)

A side's view glides to an area over some seconds.

*Reads:* then {player}'s view glides to {area} over {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Area | `area` | area | The area it looks at. |
| Seconds | `value` | seconds | How long the glide takes. |

*Example:* Pan to 'Enemy column' over 6 s.


#### Mark area (`mark_area`)

Puts a named marker on an area and the minimap.

*Reads:* then {player} sees a {value:goal|danger|note} marker {text} on {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Area | `area` | area | The area it looks at. |
| Name | `text` | text | The marker's name, shown on the map. |
| Kind | `value` | goal/danger/note | How it is drawn. |

*Example:* Mark 'Bridge' as a goal, 'Minefield' as danger.


#### Clear marker (`clear_marker`)

Removes a marker (empty name: all of them).

*Reads:* then the marker {text} is taken away

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Name | `text` | text (may be empty) | The marker's name. |

*Example:* Clear 'Bridge' once it is taken.


#### Play sound (`play_sound`)

Plays a sound for a side, at an area or everywhere.

*Reads:* then {player} hears {text} at {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Sound | `text` | text | A sound of audio.json. |
| At area | `area` | area or none | Where it sounds from (or everywhere). |

*Example:* 'explosion_large' at 'Bridge'.


#### Play music (`play_music`)

Plays a piece or a mood, held until released.

*Reads:* then {player} hears the music {text}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Music | `text` | text (may be empty) | A track, or calm, battle, victory, defeat, menu (empty: automatic). |

*Example:* 'battle' for the assault; empty to let the music follow the fighting again.


### Orders

#### Attack-move units (`attack_move`)

The units attack-move to an area: they march there and fight what they meet.

*Reads:* then {units} attack towards {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| To area | `area2` | area | Where they go. |

*Example:* Side 1's units in 'North road' attack-move to 'Village'.

*Watch out:* Units held by 'Set locked' still obey scripts. Nothing happens if no unit matches: check the area covers where they were spawned.

#### Move units (`move_units`)

The units move to an area without stopping to fight.

*Reads:* then {units} move to {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| To area | `area2` | area | Where they go. |

*Example:* 'Convoy' moves to 'Depot'.

*Watch out:* For a route with several legs chain triggers with 'Named in area', or use a path (mission model).

#### Set stance (`set_stance`)

The units take a stance.

*Reads:* then {units} {value:are aggressive|hold their ground|hold their fire}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Stance | `value` | aggressive/hold ground/hold fire | How they behave on their own. |

*Example:* 'Ambush party' holds fire.


#### Patrol (`patrol`)

The units walk between two areas until given other orders.

*Reads:* then {units} patrol to {area2} and back

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| To area | `area2` | area | The other end of the beat. |

*Example:* 'Sentries' patrol between 'Gate' and 'Depot'.


#### Garrison (`garrison`)

The infantry go into buildings, bunkers or trenches in an area (their side's or empty).

*Reads:* then {units} take cover in {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Buildings in | `area2` | area | Where the buildings are. |

*Example:* Side 1's men in 'Village' garrison 'Village'.


#### Evacuate (`evacuate`)

Men inside buildings in the area come out.

*Reads:* then the men of {player} in {area} come out of their buildings

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose men. |
| Area | `area` | area | Buildings in this area. |

*Example:* Evacuate 'Farm' when it catches fire.


#### Bind units (`bind_units`)

The units are bound into one fighting unit (squad, platoon...).

*Reads:* then {units} are bound into one fighting unit

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* Bind the wave so it marches as one body.


### Triggers

#### Enable trigger (`enable_trigger`)

Switches a trigger on.

*Reads:* then {trigger} is switched on

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Trigger | `trigger` | trigger | The trigger to switch on. |

*Example:* Enable 'Counter-attack' once the village is taken.


#### Disable trigger (`disable_trigger`)

Switches a trigger off: it is not checked until switched on again.

*Reads:* then {trigger} is switched off

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Trigger | `trigger` | trigger | The trigger to switch off. |

*Example:* Disable 'Patrols' when the alarm is raised.


#### Fire trigger (`fire_trigger`)

Runs another trigger's actions now; it counts as fired.

*Reads:* then {trigger} runs now

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Trigger | `trigger` | trigger | The trigger to run. |

*Example:* Fire 'Alarm' from several triggers.

*Watch out:* Its conditions are not checked.

#### Reset trigger (`reset_trigger`)

A trigger can fire again as if it never had, and is switched on.

*Reads:* then {trigger} can fire again

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Trigger | `trigger` | trigger | The trigger to reset. |

*Example:* Reset 'Wave' to send it once more.


### Computer player

#### Set computer player (`set_computer`)

Hands a side to the computer at a difficulty, or back to a human.

*Reads:* then {player} is played by {value:a human|the computer (easy)|the computer (normal)|the computer (hard)}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Played by | `value` | human/easy/normal/hard | Who plays it. |

*Example:* Side 2 is played by the computer, normal.

*Watch out:* On hard, the campaign already raises hostile computers one level.

#### Computer: attack area (`ai_attack`)

The computer playing a side sends its main force against an area, at once, with what it has.

*Reads:* then the computer playing {player} attacks {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Area | `area` | area | The target. |

*Example:* Side 1's computer attacks 'Bridgehead'.

*Watch out:* The side must be played by the computer (Set computer).

#### Computer: defend area (`ai_defend`)

The computer playing a side keeps its main force in an area and defends it.

*Reads:* then the computer playing {player} defends {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Area | `area` | area | What to hold. |

*Example:* Side 2's computer defends 'Town'.


#### Computer: free hand (`ai_free`)

The computer playing a side chooses its own targets again.

*Reads:* then the computer playing {player} picks its own targets

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |

*Example:* After the scripted assault: AI free.


#### Computer: behaviour (`ai_behaviour`)

Allows or forbids one thing the computer does: build, train, attack, raid, capture, fortify, scout, repair.

*Reads:* then the computer playing {player} {value:may not|may} {text}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Behaviour | `text` | text | build, train, attack, raid, capture, fortify, scout or repair. |
| Allowed | `value` | on/off | On: it may. |

*Example:* A garrison's computer may not build or train: it fights with what it has.


#### Computer: attack size (`ai_wave_size`)

The computer playing a side attacks with this share of its usual force.

*Reads:* then the computer playing {player} attacks with {value} of its force

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Percent | `value` | percent | Of its usual attack size (0: usual). |

*Example:* 50%: probing attacks early on.


### Interface (tutorials)

#### Show hint (`hint`)

Shows text in a side's hint panel until the next hint. The first line is the title; empty text closes the panel.

*Reads:* then {player} sees the hint {text}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Text | `text` | text (may be empty) | Title on the first line, then the hint. |

*Example:* "Digging in\nSelect your riflemen and right-click the trench."


#### Highlight interface (`highlight`)

Makes an interface element glow for a side (empty: none).

*Reads:* then {player}'s interface element {text} glows

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Element | `text` | text (may be empty) | Which element. |

*Example:* 'tab.train', 'build:gbr_power', 'order.evacuate', 'minimap'.


#### Lock building (`lock_build`)

The side can't build a type (or anything).

*Reads:* then {player} can no longer build {unit}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Unit type | `unit` | unit type or any | The type to forbid, or everything. |

*Example:* Lock everything, then unlock the barracks: build this first.


#### Unlock building (`unlock_build`)

The side can build a type (or everything) again.

*Reads:* then {player} can build {unit} again

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | The side it is about. |
| Unit type | `unit` | unit type or any | The type to allow, or everything. |

*Example:* Unlock 'gbr_barracks'.


### Campaign

#### Set campaign flag (`set_flag`)

Sets a campaign flag. The campaign keeps it for later missions when this one is won.

*Reads:* then campaign flag {text} becomes {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Flag | `text` | text | The flag's name. |
| Value | `value` | number | What to set it to. |

*Example:* 'tiger_survived' = 1 if 'Tiger' is alive at the end.

*Watch out:* Set it before the Victory action in the same trigger, or in an earlier one.

#### Add to campaign flag (`add_flag`)

Adds to a campaign flag.

*Reads:* then campaign flag {text} goes up by {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Flag | `text` | text | Its name. |
| Add | `value` | number | How much. |

*Example:* 'defected' + 4 for each battalion that comes over.


#### Spawn from campaign flag (`spawn_from_flag`)

Creates as many units as a campaign flag says.

*Reads:* then as many {unit} as flag {text} says (at most {value}) appear for {player} in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose they are. |
| Area | `area` | area | Where they appear. |
| Unit type | `unit` | unit type | What to create. |
| Flag | `text` | text | The flag that says how many. |
| At most | `value` | number | The most to create (0: 50). |
| Scale with difficulty | `scaled` | on/off | 70% as many on easy, 135% on hard. |

*Example:* As many 'ger_rifleman' as 'brenner_men' (at most 30) in 'Camp'.


### Clocks and counters

#### Start countdown (`countdown`)

Starts (or restarts) a clock on screen that counts down.

*Reads:* then a clock {text} starts at {value} for {player}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Countdown | `text` | text | Its name, shown beside the clock. |
| Seconds | `value` | seconds | How long it runs. |
| Side | `player` | side 0-7 or everyone | Who sees it. |

*Example:* 'Relief arrives' at 600 s, shown to everyone.

*Watch out:* Restarting a clock that has run out hides 'Countdown done' from later triggers.

#### Stop countdown (`stop_countdown`)

Removes a clock.

*Reads:* then the clock {text} is taken away

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Countdown | `text` | text | Its name. |

*Example:* Stop 'Bridge demolition' when the charges are found.

*Watch out:* Later triggers no longer see it as done.

#### Pause countdown (`pause_countdown`)

Pauses a clock, or lets it run on.

*Reads:* then the clock {text} {value:runs on|is paused}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Countdown | `text` | text | Its name. |
| Paused | `value` | on/off | Paused, or running. |

*Example:* Pause 'Evacuation' during a cutscene.


#### Set counter (`set_counter`)

Sets a mission counter.

*Reads:* then counter {text} becomes {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Counter | `text` | text | Its name. |
| Value | `value` | number | What to set it to. |

*Example:* 'lives' = 3.


#### Add to counter (`add_counter`)

Adds to a mission counter (a negative number takes away).

*Reads:* then counter {text} goes up by {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Counter | `text` | text | Its name. |
| Add | `value` | number | How much. |

*Example:* 'trucks_through' + 1 each time a truck reaches the depot.


### Map and terrain

#### Set play area (`set_play_area`)

Confines the battle to an area for a side (or everyone): orders, building and the camera stay inside. No area: the whole map.

*Reads:* then the battle for {player} is confined to {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 or everyone | The side it is for, or everyone. |
| Area | `area` | area or none | The play area, or none for the whole map. |

*Example:* Start in 'Valley'; widen to 'Valley and town' when the bridge is taken.

*Watch out:* Units already outside stay where they are.

#### Add logistics point (`add_logistics_point`)

A new logistics point appears in the middle of an area.

*Reads:* then a logistics point appears in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | The area it looks at. |

*Example:* A point at 'Rail yard' when the line is repaired.


#### Freeze water (`freeze_water`)

The water in an area freezes: men and wheels can cross it, tracks can't. Shells break it.

*Reads:* then the water in {area} freezes

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | The area it looks at. |

*Example:* Freeze 'River' when winter comes.


#### Break the ice (`break_ice`)

The ice in an area breaks up; whatever stands on it goes into the water.

*Reads:* then the ice in {area} breaks

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | The area it looks at. |

*Example:* Break 'Ford' when the thaw sets in.


#### Flood the land (`flood_area`)

The land in an area floods waist deep: men wade, vehicles can't cross.

*Reads:* then {area} floods

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | The area it looks at. |

*Example:* Flood 'Polder' when the dyke is blown.

*Watch out:* Units standing there that can't wade are lost.

#### Drain the land (`drain_area`)

Flooded land in an area is pumped dry again.

*Reads:* then {area} is drained

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | The area it looks at. |

*Example:* Drain 'Polder' when the pumping station is taken.


### Set pieces

#### Name units (`name_units`)

Gives a name to a side's units in an area (of a type). Named units can be picked by name in conditions and actions.

*Reads:* then {value:all} of {player}'s {unit} in {area} are called {text}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose units. |
| Area | `area` | area | Units in this area. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Name | `text` | text | The name to give. |
| At most | `value` | number | How many to name (0: all). |

*Example:* Side 0's 'ger_heavy_tank' in 'Start' are called 'Tiger'.


#### Invulnerable (`set_invulnerable`)

The units take no damage, or can be hurt again. For set pieces that must survive until the story lets them die.

*Reads:* then {units} {value:can be hurt again|can't be hurt}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Invulnerable | `value` | on/off | On or off. |

*Example:* 'Column' is invulnerable until the ambush trigger.

*Watch out:* Kill units and Damage units still hurt them.

#### Computer control (`set_ai_control`)

The computer may command the units, or leaves them to the script.

*Reads:* then {units} {value:are left to the script|are commanded by the computer}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Computer commands them | `value` | on/off | On: the computer may use them. |

*Example:* 'Reserve' is held back from the computer until phase two.


#### Targetable (`set_targetable`)

Enemies pick the units as targets on their own, or ignore them.

*Reads:* then {units} {value:are ignored by the enemy|are targets again}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Targetable | `value` | on/off | On: enemies shoot at them. |

*Example:* 'Staff car' can't be targeted during the opening.

*Watch out:* A player can still order an attack on them.

#### Locked from orders (`set_locked`)

The owning player can't give the units orders, or can again.

*Reads:* then {units} {value:take orders again|take no orders}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Locked | `value` | on/off | On: the player can't command them. |

*Example:* 'Escort' is locked while it follows the script.


#### Set health (`set_health`)

Sets the units' health to a share of their maximum.

*Reads:* then {units} have {value} of their health

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Health | `value` | percent | Percent of maximum. |

*Example:* 'Wrecked column' at 20%.


#### Damage units (`damage_units`)

The units lose a share of their maximum health; they can die of it.

*Reads:* then {units} lose {value} of their health

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Damage | `value` | percent | Percent of maximum health lost. |

*Example:* Damage 'Bunker' by 50% when the bombers pass.


#### Artillery barrage (`barrage`)

Shells fall on an area.

*Reads:* then {value} shells of {text} fired by {player} fall on {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | Where they fall. |
| Shells | `value` | number | How many. |
| Fired by | `player` | side 0-7 or everyone | The side that fires (for kills and return fire), or nobody's guns. |
| Weapon | `text` | text (may be empty) | Which gun's shell (empty: a field gun). |

*Example:* 20 shells on 'Trench line', fired by side 1.


#### Spawn named units (`spawn_named`)

Creates units and gives them a name in one go.

*Reads:* then {value} {unit} of {player} called {text} appear in {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose they are. |
| Area | `area` | area | Where they appear. |
| Unit type | `unit` | unit type | What to create. |
| How many | `value` | number | Units to create. |
| Name | `text` | text | The name they get. |
| Scale with difficulty | `scaled` | on/off | 70% as many on easy, 135% on hard. |

*Example:* 3 'ger_heavy_tank' in 'Hill' called 'Tigers'.


### Mission model

#### Go to phase (`goto_phase`)

The mission moves to a phase: its on-entry actions run, its triggers and goals begin.

*Reads:* then phase {value} begins

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Phase | `value` | phase number | The phase's number: the first phase is 0. |

*Example:* When the bridge is blown: go to phase 'Ford crossing' instead of 'Over the bridge'.

*Watch out:* Triggers that belong to the phase left stop being checked at once, even later ones in the same check.

#### Send wave (`send_wave`)

Sends a wave of the mission model: after its delay its units arrive where it says, as often as it says, and carry out its orders.

*Reads:* then the wave {value} is sent

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Wave | `value` | wave number | The wave's number: the first wave is 0. |

*Example:* Send wave 'Northern attack' when the village falls.

*Watch out:* Sending a wave that is still coming sends it a second time alongside the first.

#### Follow path (`follow_path`)

The units follow a path of the mission model point by point, to its end (or round and round, if the path loops).

*Reads:* then {units} follow the path {value} {player2:without stopping|fighting on the way}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| Path | `value` | path number | The path's number: the first path is 0. |
| On the way | `player2` | march/fight | March, or fight what they meet. |

*Example:* 'Convoy' follows path 'Supply road'.

*Watch out:* They go on to the next point when all of them have arrived or stopped. Any other order takes units off the path for good.

#### Call script (`call_script`)

Calls a function of the mission's Lua script, passing it a number.

*Reads:* then the Lua function {text} is called with {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Function | `text` | text | The name of a global function of the mission's Lua script. |
| Number | `value` | number | Passed to the function. |

*Example:* Call script 'reinforce' with 3: Lua decides what arrives.

*Watch out:* An error in the function is reported (console: lua.errors) and the mission goes on.

### Time and weather

#### Set the time of day (`set_time_of_day`)

The time of day jumps to the hour given, and from then on the clock runs at the speed given: the light, the sun's shadows and the mist follow it, from dawn through noon and dusk to moonlit night.

*Reads:* then the time becomes {text}, the clock running {value} times as fast

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Time | `text` | time hh:mm | hh:mm on the 24-hour clock (05:30, 21:00). |
| Clock | `value` | number | How many times as fast as the battle the day runs from now (0: the clock stands still; 60: an hour a minute). |

*Example:* 05:30 with the clock at 30: dawn breaks over the first two minutes of the attack.

*Watch out:* Only the look changes: units see and move as before. The jump shows at once; to let night fall slowly, set the clock running instead. The time and weather a battle begins in are set on the editor's Quick start page.

#### Set the weather (`set_weather`)

The weather turns to another over some seconds: the light, the mist, rain or snow in the air, wet or snowy ground.

*Reads:* then the weather turns to {text} over {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Weather | `text` | clear/fair/overcast/rain/storm/snow/blizzard/mist | clear, fair, overcast, rain, storm, snow, blizzard or mist. |
| Over | `value` | seconds | How long the change takes (0: at once). |

*Example:* Turn to 'rain' over 90 s when the attack begins; to 'mist' at once for a dawn crossing.

*Watch out:* Only the look changes: units see and move as before. Rain and snow fall in the 3D view, as much as the player chooses (Settings > Display > Graphics quality > Rain and snow in the air).

### Support (call-ins)

#### Open or close a call-in (`support_enable`)

Opens a call-in to a side, closes it, or leaves it to the rules (open while the side has the structure it needs, such as a liaison post).

*Reads:* then {player}'s call-in {text} is {value:closed|open|left to the rules}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose call-in. |
| Call-in | `text` | call-in id | The call-in's id in the rules, or 'all' for every one. |
| Open | `value` | closed/open/by the rules | Closed, open, or as the rules say. |

*Example:* Open 'ger_stuka' for side 0 when the airfield is taken; close 'all' for side 1 during the opening.

*Watch out:* Opening gives no charge by itself: charges come back over the call-in's recharge time, or set them with Set call-in charges.

#### Set call-in charges (`support_charges`)

Sets how many charges of a call-in a side holds (up to its most).

*Reads:* then {player}'s call-in {text} holds {value} charges

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose call-in. |
| Call-in | `text` | call-in id | The call-in's id in the rules, or 'all'. |
| Charges | `value` | number | How many. |

*Example:* Side 0 gets 2 charges of 'rus_il2' at the start of phase 2.

*Watch out:* The call-in must also be open for the side to use them.

#### Call in support (`support_call`)

The call-in comes down on an area now, for a side: no supplies, no charge, whether open or not. For scripted bombardments, an air raid that opens the battle, paratroops dropping on a phase.

*Reads:* then {player}'s call-in {text} comes down on {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose planes or ships. |
| Call-in | `text` | call-in id | The call-in's id in the rules. |
| Area | `area` | area | The target. |

*Example:* 'gbr_naval_guns' on 'Beach defences' for side 0 at the start of the landing.

*Watch out:* The planes take a few seconds to arrive (their delay in the rules) and fly in from the side's side of the map. Flak still fires at them. Naval guns and landings need open sea within reach.

#### Landing from the sea (`landing`)

Landing craft come in from the open sea, beach near the area, put the units ashore and pull back.

*Reads:* then landing craft put {text} of {player} ashore near {area}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose men. |
| Area | `area` | area | Where to land (the nearest beach to it). |
| Units | `text` | units: id*count, id*count | Unit types and how many, separated by commas: ger_rifleman*6, ger_halftrack. |

*Example:* 'gbr_rifleman*12, gbr_bren*2, gbr_carrier*2' for side 0 near 'Gold Beach'.

*Watch out:* There must be open sea (deep water joined to the map's edge) with a beach next to it within reach of the area. The units arrive with no orders: follow with Attack-move.

#### Planes fly over (`flyover`)

Planes fly over an area: the look and the sound of air power, nothing more.

*Reads:* then {value} {player2} planes of {player} fly over {area} from {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose army they belong to (their look). |
| Area | `area` | area | What they fly over. |
| Planes | `value` | number | How many. |
| Aircraft | `player2` | fighter/attack/bomber/transport/recon | Which planes: their look follows the side's army. |
| From area | `area2` | area | Where they come from (or none: from the side's side of the map). |

*Example:* 3 bombers of side 0 over 'Town' from 'Coast': the raid goes in somewhere ahead.


#### Dogfight overhead (`dogfight`)

Fighters fight over an area for a while: tracer, engines, a plane falling now and then. Only the look.

*Reads:* then fighters of {player} fight over {area} for {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose army the friendly fighters belong to. |
| Area | `area` | area | Where. |
| Lasting | `value` | seconds | How long. |

*Example:* A dogfight over 'Ridge' for 40 s while the attack begins.


#### Plane comes down (`plane_crash`)

A plane comes down in an area, trailing smoke, and burns where it falls. Only the look.

*Reads:* then a {player2} plane of {player} comes down in {area} from {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Side | `player` | side 0-7 | Whose plane (its look). |
| Area | `area` | area | Where it falls. |
| Aircraft | `player2` | fighter/attack/bomber/transport/recon | Which planes: their look follows the side's army. |
| From area | `area2` | area | Where it flies in from (or none). |

*Example:* A bomber of side 1 comes down in 'Wood' after the flak opens up.


### Cutscenes

#### Play scene (`play_sequence`)

A sequence of the mission starts: a cutscene that takes the camera (letterbox, no orders until it ends or is skipped), or a scene that plays out while the player goes on playing.

*Reads:* then scene {value} plays

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Sequence | `value` | sequence number | The sequence's number: the first sequence is 0. |

*Example:* Play 'Bridge blown' as phase 3 begins; play 'Counter-attack' (not cinematic) when the village falls.

*Watch out:* Playing a scene that is already playing starts it again from the beginning. A mission's intro and outro play by themselves (set on the Scenes page): they need no action.

#### Stop scene (`stop_sequence`)

Stops a sequence that is playing, or skips it to its end (what was still to happen in the world happens at once).

*Reads:* then scene {value} stops ({player2:stopped where it is|skipped to its end})

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Sequence | `value` | sequence number | The sequence's number, or -1 for every one playing. |
| How | `player2` | stop/skip to its end | Stop it where it is, or skip to its end. |

*Example:* Skip 'Column arrives' when the player attacks early.

*Watch out:* Stopping (not skipping) leaves undone what the scene had not yet done.

### Reactive groups and prisoners

#### Surrender (`surrender`)

The units give up: hands up, they stop fighting and nobody shoots them. The nearest enemy is their captor: they follow his men about, and into the prison camp if the mission has one (Set pieces page).

*Reads:* then {units} surrender

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* When 'Garrison' has lost 70 %: they surrender.

*Watch out:* Their own side frees them by coming within three tiles with no guard about. Vehicles don't surrender.

#### Withdraw (`withdraw`)

A fighting withdrawal: the units fall back to an area at a forced march, then hold their ground there.

*Reads:* then {units} withdraw to {area2}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |
| To area | `area2` | area | Where they fall back to. |

*Example:* When 'Outpost' has lost half its men: they withdraw to 'Main line'.

*Watch out:* They don't stop to fight on the way. Men in trenches stay put: Evacuate them first.

#### Rout (`rout`)

The units break and run for home, deaf to orders, until their nerve comes back.

*Reads:* then {units} break and run

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Unit name | `text` | text (may be empty) | Act on the units with this name. Leave empty to pick them by side, area and type instead. |
| Side | `player` | side 0-7 or everyone | Whose units, or every side's (when not picked by name). |
| In area | `area` | area or none | Units in this area, or anywhere on the map. |
| Unit type | `unit` | unit type or any | Only this type of unit, or any. |

*Example:* When the bridge falls, 'Rearguard' routs.

*Watch out:* Routing men recover by themselves once they are safe (their morale climbs back).

#### Demolish bridges (`demolish`)

The bridges in an area are blown: whatever stands on them goes into the river.

*Reads:* then the bridges in {area} are blown

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Area | `area` | area | Where the bridges are. |

*Example:* When the first tank reaches 'East bank', demolish 'Bridge'.

*Watch out:* Only bridges: other buildings fall to Destroy units.

#### Call reinforcements (`call_reinforcements`)

A reinforcement call-in of the mission (Set pieces page) arrives now, free: no supplies, no wait, no charge used.

*Reads:* then reinforcement call-in {value} arrives

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Call-in | `value` | number | Its number: the first is 0. |

*Example:* Call reinforcement 0 as phase 2 begins: the relief column drives in.


### Railways

#### Send a train (`send_train`)

A train runs along a railway of the map from its start (or its far end): it gathers speed, runs to the end of the line and stops at the buffers - or runs off the map where the line leaves it. Its cars are units of the side (an armoured train's wagons fight); they carry the name, so 'Named units' conditions follow the train.

*Reads:* then a {player2} of {player} named {text} runs along railway {value}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Railway | `value` | number | The railway's number: the first is 0. |
| Side | `player` | side 0-7 | Whose train it is. |
| Train | `player2` | goods train/supply train/armoured train/evacuation train/flak train/locomotive | What runs: the cars of each kind are fixed. |
| Name | `text` | text | The name its cars carry, for conditions and Stop a train. |
| From the far end | `scaled` | on/off | Runs from the line's end back to its start. |

*Example:* Phase 2: send a supply train named 'Supply train' along railway 0; the player must stop it before it leaves the map.

*Watch out:* Lose the locomotive and the train rolls to a stop. A car destroyed while it runs derails the train. Railways are numbered in the order they were laid (the Map page draws them; the generator lays at most one).

#### Stop a train (`stop_train`)

The trains with this name stop where they are (braking as a train does), or run on again.

*Reads:* then the train {text} {value:stops|runs on}

| Field | In files | Kind | What |
| --- | --- | --- | --- |
| Name | `text` | text | The name the train's cars carry. |
| What | `value` | stop/run on | Stop it, or set it running again. |

*Example:* When the ambush is sprung: stop 'Supply train'.

*Watch out:* A train with its locomotive gone, or derailed, never runs again.

## The mission model

Beside triggers a mission can hold phases, paths, waves, goals and sequences as data of their own, in the script's `phases`, `paths`, `waves`, `goals` and `sequences` lists. All are numbered from 0 in the order they are listed.

### Phases

A mission with phases is always in exactly one of them, starting in the first. A phase begins by itself when the phase it follows (`from`: -1 the one before it, -2 any, or a number) is current and its `enter` conditions hold (all, or `any` one); a phase without conditions begins only by *Go to phase*. Two phases that follow the same one with different conditions make a branch: the first whose conditions hold wins. As a phase begins its `on_enter` actions run and its `music` (a track or mood) starts. A trigger with a `phase` is checked only while that phase is current. In a phase's own conditions *Timer* counts from the moment the current phase began.

### Paths

A named list of `points` (tiles), with `loop` to go round for ever. *Follow path* and waves use them.

### Waves

Units that arrive together: `units` (a type and three counts: easy, normal, hard), the `player` they belong to, the `area` they appear in, `delay` seconds after being sent, `times` they come and the `interval` between, and what they do: `order` `stay`, `attack_to` or `move_to` the `target` area, `along_path` or `attack_along_path` the `path`. `unit_name` names them (else `wave:<name>`), `flags` makes them set pieces (1 invulnerable, 2 kept from the computer, 4 untargetable, 8 locked), `stance` and `bind` as for the actions.

### Goals

A goal shows as an objective and keeps its own score. It begins with its `phase` (-1: with the mission) and runs its `on_done` or `on_fail` actions when it ends.

| Type | Done / failed | Area | Value | Unit name |
| --- | --- | --- | --- | --- |
| `destroy` | Done when every unit of the name is dead. |  |  | yes |
| `reach` | Done when the side has at least so many units in the area. | yes | Units (at least 1) |  |
| `clear` | Done when the side has units in the area and no enemy of it has any. | yes |  |  |
| `hold` | Done when the side has controlled the area (as for Clear) for so many seconds without a break. | yes | Seconds |  |
| `survive` | Done so many seconds after the goal began. |  | Seconds |  |
| `escort` | Done when at least so many units of the name are in the area; failed if all of them are dead. | yes | Units (at least 1) | yes |
| `protect` | Failed when no unit of the name is left alive; done when its phase ends. |  |  | yes |

### Sequences

A sequence is a timeline of events on tracks, for cutscenes and scripted scenes (the Mission Maker's Scenes page). It has a `name`; `cinematic` (letterbox, no orders, the camera taken; else it plays while the player goes on playing); `skippable` (Space or Esc); `role` (`intro`: plays as the mission begins, `outro`: plays on victory before the debrief); `release` (its actors go back to their side when it ends). Each event has `at` (tenths of a second from the start), a `track`, a `kind` and `params` (texts, by key). Areas, paths, triggers and other sequences are named by their names (or numbers). It plays on the simulation's ticks: saves, replays and multiplayer see the same scene. Waits stop its timeline, branches jump in it. Units it orders about are its actors: the player can't order them and the computer leaves them alone while it plays. Skipping does at once what was still to happen in the world (units are put where they were going), leaving out what would only have been seen.

| Track | What | Kinds of event |
| --- | --- | --- |
| `camera` | Where the view is and how it moves. | cut, pan, dolly, orbit, crane, zoom, follow, shake |
| `actor` | What named units do. | spawn, despawn, move, turn, stop, prone, mount, dismount, fire, damage, die, explode, surrender, enter, leave |
| `effects` | Things that happen on the map. | explosion, barrage, smoke, fire, collapse, demolish, flyover, flare, flash |
| `dialogue` | Words, sound and music. | radio, subtitle, voice, sound, music, ambience |
| `screen` | What lies over the picture. | fade, title, caption, overlay, objective, letterbox |
| `flow` | The order of things. | wait, wait_for, branch, action, end |

#### The camera track

**Cut** (`cut`): The view jumps to an area at once. *Example:* Cut to 'Bridge', zoom 1.4, turned 30 degrees: the opening shot.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `to` |  | Where the view jumps to. |
| Zoom | `zoom` |  | How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was. |
| Turn | `turn` | 0 | Degrees to turn the view round the spot (0: as the player had it). |
| Height | `pitch` |  | Degrees the view looks down from (15 low over the ground .. 80 from above). Empty: as it was. |

**Pan** (`pan`): The view glides to an area, easing in and out. *Example:* Pan to 'Village' over 6 s as the column sets off.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `to` |  | Where the view glides to. |
| Seconds | `seconds` | 4 | How long it takes, in seconds. |
| Zoom | `zoom` |  | How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was. |

**Dolly along a path** (`dolly`): The view travels along a path of the mission, smoothly through its points. *Example:* Dolly along 'River road' over 12 s: the camera follows the route the attack will take.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Path | `path` |  | The path to travel along (Places page). |
| Seconds | `seconds` | 8 | How long it takes, in seconds. |
| Zoom | `zoom` |  | How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was. |

**Orbit** (`orbit`): The view circles round a spot. *Example:* Orbit 'Church' 120 degrees over 10 s while the title shows.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `to` |  | The spot to circle (empty: where the view is). |
| Seconds | `seconds` | 8 | How long it takes, in seconds. |
| Degrees | `degrees` | 90 | How far round it goes (negative: the other way). |

**Crane** (`crane`): The view rises or sinks: it looks down more steeply or more level. *Example:* Crane up to 70 degrees over 5 s to show the whole valley.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Seconds | `seconds` | 4 | How long it takes, in seconds. |
| Height | `pitch` | 60 | Degrees the view looks down from at the end (15 low .. 80 from above). |
| Zoom | `zoom` |  | How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was. |

**Zoom** (`zoom`): The view moves nearer or farther. *Example:* Zoom to 2 over 3 s onto the tank.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Seconds | `seconds` | 2 | How long it takes, in seconds. |
| Zoom | `zoom` | 1.5 | How near at the end (1: the player's own view). |

**Follow** (`follow`): The view keeps a named unit in the middle until the next camera event. *Example:* Follow 'Lead tank' as it crosses the bridge.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The unit to follow (the first alive of that name). |
| Seconds | `seconds` | 6 | How long it is drawn on the timeline. |
| Zoom | `zoom` |  | How near at the end: 1 is the player's own view, 2 twice as near, 0.5 twice as far. Empty: as it was. |

**Shake** (`shake`): The view shakes, strongly at first and dying away. *Example:* Shake 1.5 s at strength 60 as the bridge goes up.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Seconds | `seconds` | 1.5 | How long it takes, in seconds. |
| Strength | `strength` | 50 | Percent: 20 a distant blast, 100 a shell next door. |

#### The actor track

**Spawn** (`spawn`): New units appear in an area and get a name, for the scene and after it. *Example:* Spawn 4 'ger_rifleman' of side 1 in 'Wood edge' called 'Patrol'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Name | `unit` |  | The name they get. |
| Unit type | `type` |  | What to create. |
| How many | `count` | 1 | How many units. |
| Side | `side` | 1 | Whose they are. |
| Area | `at` |  | Where they appear. |

**Despawn** (`despawn`): Named units vanish without a trace (no wrecks, no losses counted). *Example:* Despawn 'Messenger' once he has gone into the house.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

**Move** (`move`): Named units go to an area, or along a path. *Example:* 'Patrol' walks to 'Bridge'; 'Panzers' fight their way along 'Main road'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Area | `to` |  | Where they go (or give a path). |
| Path | `path` |  | Or a path to follow, point by point. |
| How | `how` | walk | walk: a march; run: a forced march, not stopping; fight: attack what they meet on the way. (walk/run/fight) |

**Turn** (`turn`): Named units turn to face an area. *Example:* 'Gun crew' turn towards 'Ridge'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Area | `to` |  | What to face. |

**Stop** (`stop`): Named units stop what they are doing: no more moving or firing. *Example:* 'Patrol' stops at the edge of the wood.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

**Go prone** (`prone`): Named men throw themselves down, as under heavy fire; they get up again when it is quiet. *Example:* 'Patrol' goes prone as the first shots crack.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

**Get in** (`mount`): Named men board a vehicle or go into a building with a name. *Example:* 'Squad' gets into 'Amtrac 1'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Into | `into` |  | The named vehicle or building. |

**Get out** (`dismount`): The men inside the named vehicles or buildings come out. *Example:* 'Amtrac 1' unloads on the beach.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The vehicle or building, by name. |

**Fire** (`fire`): Named units open fire at an area or at other named units, and keep firing until stopped or given other orders. *Example:* 'Battery' fires at 'Village'; 'Sniper' fires at 'Officer'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Area | `to` |  | Where to fire (or give a target). |
| At units | `target` |  | Or named units to fire at. |

**Damage** (`damage`): Named units lose part of their health (they can die of it). *Example:* 'Lead tank' takes 60 percent: it limps on, smoking.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Percent | `percent` | 50 | Of their full health. |

**Die** (`die`): Named units are destroyed, as in battle (bodies, wrecks). *Example:* 'Officer' falls as the sniper fires.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

**Explode** (`explode`): Named units blow up with a blast that hurts what stands around them. *Example:* 'Ammo truck' explodes.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Blast | `weapon` |  | The blast, as a weapon id (empty: a heavy shell). |

**Surrender** (`surrender`): Named units give up: hands up, they stop fighting and can be led away as prisoners. *Example:* 'Garrison' surrenders when the last bunker falls.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

**Go into buildings** (`enter`): Named men go into the buildings, bunkers or trenches in an area. *Example:* 'Defenders' take to the houses in 'Square'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |
| Area | `at` |  | Where the buildings are. |

**Come out** (`leave`): Named men inside buildings come out. *Example:* 'Defenders' come out with their hands up.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Units | `unit` |  | The units: the name they were given (Name units, Spawn named, a wave, or an actor spawned earlier). |

#### The effects track

**Explosion** (`explosion`): A blast in the middle of an area: only the look, or real damage. *Example:* An explosion at 'Fuel dump', harming: it really goes up.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |
| Blast | `weapon` |  | The blast, as a weapon id (empty: a heavy shell). |
| Harms | `harm` | no | no: only the look and the sound; yes: a real shell that hurts what is there. (no/yes) |

**Barrage** (`barrage`): Shells rain down across an area (real ones: they hurt). *Example:* 12 shells on 'Trench line', fired by side 0.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |
| Shells | `shells` | 8 | How many. |
| Shell | `weapon` |  | As a weapon id (empty: a field gun). |
| Side | `side` | 0 | Who fires them (for kills). |

**Smoke** (`smoke`): A smoke cloud covers an area: no one sees into or through it. *Example:* Smoke on 'Ford' for 40 s to cover the crossing.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |
| Seconds | `seconds` | 30 | How long it lasts. |

**Fire** (`fire`): Flames and a column of smoke rise in an area: only the look. *Example:* 'Farm' burns for two minutes after the shelling.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |
| Seconds | `seconds` | 60 | How long it burns. |

**Collapse** (`collapse`): The buildings in an area fall in (men inside are hurt and thrown out). *Example:* The church in 'Square' collapses.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |

**Demolish bridge** (`demolish`): The bridges in an area are blown: whatever is on them goes into the river. *Example:* 'Bridge' is demolished as the first tank reaches it.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |

**Flyover** (`flyover`): Planes fly over an area: only the look and the sound. *Example:* 3 bombers of side 0 over 'Town' from 'Coast'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | What they fly over. |
| From | `from` |  | Where they come from (empty: the side's side of the map). |
| Planes | `planes` | 3 | How many (1-8). |
| Aircraft | `aircraft` | bomber | Which planes (their look follows the side's army). (fighter/attack/bomber/transport/recon) |
| Side | `side` | 0 | Whose army they belong to. |

**Flare** (`flare`): A flare goes up over an area and lights it as it falls. *Example:* A flare over 'No man's land' at 02:00.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |

**Gun flashes** (`flash`): Guns flash and thunder in an area for a while: only the look and the sound. *Example:* Flashes over 'Ridge' for 20 s: the barrage beyond the hill.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Area | `at` |  | Where: an area of the mission. |
| Seconds | `seconds` | 10 | How long it takes, in seconds. |

#### The dialogue track

**Radio** (`radio`): A radio message, in the radio panel and the log. *Example:* HQ: 'Tanks sighted on the north road.'

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Speaker | `who` | HQ | Who speaks (shown before the words). Empty: no name. |
| Words | `text` |  | The words. |
| Seconds | `seconds` |  | How long it shows (empty: long enough to read). |

**Subtitle** (`subtitle`): Words at the bottom of the picture: what someone on screen says. *Example:* Sergeant: 'Keep your heads down!'

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Speaker | `who` |  | Who speaks (shown before the words). Empty: no name. |
| Words | `text` |  | The words. |
| Seconds | `seconds` |  | How long they show (empty: long enough to read). |

**Voice** (`voice`): A spoken line (a sound of the mission's pack), with its words as a subtitle if given. *Example:* Play 'vo_brief_01' with 'Captain: Move out.'

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Sound | `sound` |  | The sound to play. |
| Speaker | `who` |  | Who speaks (shown before the words). Empty: no name. |
| Words | `text` |  | Its words, for the subtitle (empty: none). |
| Seconds | `seconds` |  | How long the subtitle shows. |

**Sound** (`sound`): A sound plays, at an area or everywhere. *Example:* Church bells in 'Village'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Sound | `sound` |  | The sound. |
| Area | `to` |  | Where (empty: everywhere). |

**Music** (`music`): The music changes: a track, a mood (calm, battle, victory, defeat), or back to automatic. *Example:* Music 'battle' as the ambush is sprung.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Music | `music` |  | A track or mood; empty: automatic again. |

**Ambience** (`ambience`): A sound for the background of the scene, at an area or everywhere (wind, a crowd, distant guns). *Example:* Ambience 'amb_forest' in 'Wood' while the patrol waits.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Sound | `sound` |  | The sound. |
| Area | `to` |  | Where (empty: everywhere). |

#### The screen track

**Fade** (`fade`): The picture fades to black (or white), or back from it. *Example:* Fade in over 2 s at the start; fade out over 3 s at the end.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Fade | `to` | in | out: to black; in: back to the picture. (in/out) |
| Seconds | `seconds` | 2 | How long it takes, in seconds. |
| Colour | `colour` | black | What it fades to. (black/white) |

**Title card** (`title`): A title in the middle of the picture, with a line under it: a chapter, an act, the mission's name. *Example:* 'Act I - The Bridge', under it 'Arnhem, 17 September 1944'.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Words | `text` |  | The title. |
| Under it | `sub` |  | A smaller line under it (empty: none). |
| Seconds | `seconds` | 5 | How long it takes, in seconds. |

**Caption** (`caption`): A line of words on the picture: a place and a date, a note. *Example:* 'Kursk salient, July 1943' at the bottom left.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Words | `text` |  | The words. |
| Where | `place` | bottom | Where on the picture. (bottom/top/middle) |
| Seconds | `seconds` | 6 | How long it takes, in seconds. |

**Map overlay** (`overlay`): An arrow, a line or a ring drawn on the map, as on a briefing map. *Example:* A red arrow from 'Start' to 'Bridge': the line of attack.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Shape | `shape` | arrow | arrow: from one area to another (or along a path); line: along a path or between areas; ring: round an area. (arrow/line/ring) |
| From | `from` |  | Where it starts (rings: the area to ring). |
| To | `to` |  | Where it ends (arrows and lines). |
| Path | `path` |  | Or along a path (arrows and lines). |
| Label | `text` |  | Words beside it (empty: none). |
| Colour | `colour` | red | Its colour. (red/blue/white/gold/green) |
| Seconds | `seconds` | 8 | How long it shows (0: to the end of the scene). |

**Objective** (`objective`): A new objective for a side, with its pop-up. *Example:* 'Take the bridge' for side 0.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Words | `text` |  | What to do. |
| Side | `side` | 0 | Whose objective. |
| Optional | `optional` | no | An optional objective? (no/yes) |

**Letterbox** (`letterbox`): Black bars at the top and bottom, on or off (scenes played in the game without taking control). *Example:* Letterbox on for a scripted counter-attack the player watches while playing.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Bars | `to` | on | on or off. (on/off) |

#### The flow track

**Wait** (`wait`): The timeline stands still for a while (the world goes on). *Example:* Wait 3 s for the tanks to arrive.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Seconds | `seconds` | 3 | How long the timeline stops. |

**Wait for** (`wait_for`): The timeline stands still until something is true (or for at most so long). *Example:* Wait for 'Patrol' arrived at 'Bridge', giving up after 60 s.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Wait until | `test` | arrived | What to look at: named units arrived in an area, all dead, any alive; a campaign flag or a mission counter at least a number; the mission in a phase; an objective done. (arrived/dead/alive/flag/counter/phase/objective) |
| Units | `unit` |  | For arrived, dead, alive: the name of the units. |
| Area | `to` |  | For arrived: the area. |
| Flag | `name` |  | For flag and counter: its name. |
| Number | `value` | 1 | Flag, counter: at least this. Phase, objective: its number. Arrived: at least this many (0: 1). |
| Give up after | `limit` | 60 | Carry on anyway after this many seconds (0: wait for ever). |

**Branch** (`branch`): Tests something once and jumps to another time in the scene, or carries on. *Example:* If flag 'bridge_blown' is at least 1, jump to 30 s (the ford version), else carry on.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| If | `test` | arrived | What to test, once, when the timeline reaches it (as for Wait for). (arrived/dead/alive/flag/counter/phase/objective) |
| Units | `unit` |  | For arrived, dead, alive: the name of the units. |
| Area | `to` |  | For arrived: the area. |
| Flag | `name` |  | For flag and counter: its name. |
| Number | `value` | 1 | Flag, counter: at least this. Phase, objective: its number. Arrived: at least this many (0: 1). |
| Then jump to | `goto` |  | If it holds: the time (seconds from the start) to carry on from. Empty: carry on. |
| Else jump to | `else` |  | If not: the time to carry on from. Empty: carry on. |

**Do** (`action`): Does something outside the scene: fires a trigger, starts a phase or another scene, calls Lua, sets a flag, wins or loses. *Example:* Do: go to phase 2 once the column has crossed.

| Field | Key | Default | What |
| --- | --- | --- | --- |
| Do | `do` | trigger | What to do. (trigger/phase/sequence/script/flag/victory/defeat) |
| Which | `target` |  | Trigger, sequence (by name or number), Lua function, or flag name. |
| Number | `value` | 0 | Phase number; the flag's value; the number for Lua. |
| Side | `side` | 0 | Victory and defeat: whose. |

**End** (`end`): The scene ends here, whatever comes after it. *Example:* End after a branch that skipped the long version.

## Lua

A mission can carry a Lua 5.4 script (the script's `lua` text). It runs inside the simulation, so it is sandboxed to be exactly repeatable: no files, clock or operating system; `pairs` walks keys in a fixed order (numbers, then texts); random numbers come from the game's own dice; a call may run at most 5 million steps and the script use at most 32 MB.

**Rules.** Define functions at the top level and act on the world only from them. Keep whatever must survive a save in the global table `state` (numbers, texts, true/false and tables): nothing else is saved, and on loading the script is run again and `state` put back.

**Actions and conditions.** Every action above is a function taking a table of its fields by the names in the *In files* column, every condition a function of the table `is` that returns true or false:

```lua
function on_start()
  spawn_named{player = 1, area = "North road", unit = "rus_rifleman", value = 8, text = "Raiders"}
  attack_move{text = "Raiders", area2 = "Bridge"}
  after(90, "second_wave", 12)
end
function second_wave(n)
  if is.units_in_area{player = 0, area = "Bridge", value = 1} then
    spawn_units{player = 1, area = "North road", unit = "rus_rifleman", value = n}
  end
end
```

Areas, triggers, phases, waves and paths may be given by name or number, goals by their text, unit types by id, sides as a number or `"all"`, choices by their word. A misspelt field or name is an error that says what the choices were. Add `['not'] = true` to a condition's table to turn it round.

**Handlers** the game calls if the script defines them: `on_start()`, `on_second()`, `on_unit_died(type, owner, x, y)`, `on_phase(number, name)`, `on_countdown(name)`, `on_wave(name, units, owner)`, `on_defeated(side)`, `on_objectives()`. Triggers, phases and goals call any function with the *Call script* action and ask one with the *Script says* condition.

**Functions.** `tick()`, `seconds()`, `phase()` (number, name), `difficulty()` (number, name), `count(side[, area[, unit]])`, `named(name)` (how many alive), `supplies(side)`, `flag(name)`, `counter(name)`, `objective(number)`, `goal(number or text)`, `random(n)` / `random(a, b)`, `after(seconds, "function"[, number or text])`, `log(...)`; from Lua itself `pairs`, `ipairs`, `select`, `type`, `tostring`, `tonumber`, `pcall`, `error`, `assert`, `setmetatable` (no `__gc`, no `__mode`), the `string` and `table` libraries, and `math.floor`, `ceil`, `abs`, `sqrt`, `min`, `max`, `tointeger`, `random`, `huge`, `maxinteger`, `mininteger`. `^` is exact for whole powers only. Prefer whole numbers.

Errors don't stop the mission: they are logged and listed by `lua.errors` in the console; `lua.run <code>` tries a line.
