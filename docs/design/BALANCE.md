# Unit balance (Milestone 9.20)

Balance is measured with computer-against-computer games, so it moves with
the computer player: these numbers are for the 9.20 theatre commander.

## How it is measured

- `LegionClassic --offscreen --no-sound --ai-battle --bench 30 --seed S
  --factions A,B --personalities combined,combined`: a 30-minute skirmish on
  the random map of seed S, both sides Combined arms on hard, nothing drawn.
  The last lines are one `RESULT` line per side: personality, standing or
  defeated, what it still has (`worth`) and what it lost (`lost`), in
  supplies; then a `TYPES` line per side with each unit type standing/lost,
  `LOSTTO` (the worth it lost, by the weapon of the killing blow), `HITBY`
  (the worth of health each weapon took from it) and `CALLED` (the support
  powers it used).
- **Score** of a side: (its worth + what the other side lost) divided by the
  same for both sides - its share of the material at the end, counting what
  it destroyed. 0.5 is even. A defeated side scores 0.
- Every pair of the eight armies plays **both ways round** (the ground of a
  seed favours one start), on **three seeds** (11, 23, 37): 168 games. Very
  few end inside 30 minutes; both computers grind each other down on every
  front, so the score is what decides.
- The scripts that ran the batches (a matrix runner and a table) were
  scratch tools; the bench output above is all they read.

## The pass so far (rounds 1-14)

Mean score of each army against the seven others (three seeds, except the
baseline, which had one):

| Army | Baseline (5 Dec) | Round 1 | Round 2 | Round 3 | Round 4 | Round 6 (shipped, + Japan round 7) |
| --- | --- | --- | --- | --- | --- | --- |
| United States | 0.55 | 0.57 | 0.55 | 0.55 | 0.54 | 0.53 |
| Commonwealth | 0.51 | 0.53 | 0.52 | 0.53 | 0.50 | 0.52 |
| Soviet Union | 0.51 | 0.52 | 0.53 | 0.53 | 0.53 | 0.52 |
| France | 0.52 | 0.53 | 0.53 | 0.53 | 0.52 | 0.51 |
| Britain | 0.51 | 0.50 | 0.50 | 0.49 | 0.50 | 0.51 |
| Germany | 0.43 | 0.46 | 0.48 | 0.47 | 0.50 | 0.50 |
| US Marines | 0.52 | 0.49 | 0.48 | 0.47 | 0.49 | 0.50 |
| Japan | 0.45 | 0.41 | 0.42 | 0.42 | 0.44 | 0.41 |

(Rounds 5 and 7 benched only Japan's pairs: 0.42 and 0.41; Japan played
by its favourite personality, Infantry, against Combined arms: 0.42.)

**Round 9 (Japan's pairs, 42 games): Japan 0.51** - cw 0.48, fra 0.50, gbr
0.50, ger 0.50, rus 0.49, usa 0.52, usmc 0.56. All eight armies now lie
between 0.49 and 0.53 (Japan's opponents' means move by a hundredth or two
with it), close to the noise of the measure.

**Round 10 (6 Dec, every pair both ways on two seeds, 107 of 112 games -
five were lost to a full machine while pictures were taken):** cw 0.52, usa
0.52, fra 0.52, gbr 0.50, rus 0.50, jpn 0.50, ger 0.49, **usmc 0.46**. With
Japan whole the Marines lost what they had won from it (0.56 → 0.42 against
Japan). **Rounds 11-12 (the Marines' pairs, 41 games): 0.48** - cw 0.48, fra
0.49, gbr 0.47, ger 0.52, jpn 0.46, rus 0.46, usa 0.48.

**Round 13 (7 Dec, after the call-ins were repriced, all 112 games):** usa
0.52, rus 0.52, gbr 0.52, cw 0.51, fra 0.51, jpn 0.49, usmc 0.48, **ger 0.47**
(the cheaper, deadlier strafing run favours the armies with many cheap men).
**Round 14 (the pairs of Germany and the Marines, 28 games each):** the German
grenadier 10 → 9: **Germany 0.48**; the Marines' .30 cal team 40 → 36 and BAR
team 35 → 32: **the Marines 0.48**. All eight armies within 0.48-0.52.

Round 10, army against army (row's score against the column):

|  | cw | fra | gbr | ger | jpn | rus | usa | usmc |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **cw** | - | 0.50 | 0.52 | 0.51 | 0.54 | 0.49 | 0.50 | 0.60 |
| **fra** | 0.50 | - | 0.51 | 0.49 | 0.53 | 0.52 | 0.51 | 0.56 |
| **gbr** | 0.48 | 0.49 | - | 0.50 | 0.54 | 0.53 | 0.50 | 0.49 |
| **ger** | 0.49 | 0.51 | 0.50 | - | 0.49 | 0.48 | 0.45 | 0.48 |
| **jpn** | 0.46 | 0.47 | 0.46 | 0.51 | - | 0.50 | 0.50 | 0.58 |
| **rus** | 0.51 | 0.48 | 0.47 | 0.52 | 0.50 | - | 0.48 | 0.53 |
| **usa** | 0.50 | 0.49 | 0.50 | 0.55 | 0.50 | 0.52 | - | 0.57 |
| **usmc** | 0.40 | 0.44 | 0.51 | 0.52 | 0.42 | 0.47 | 0.43 | - |

Round 6, army against army (row's score against the column):

|  | cw | fra | gbr | ger | jpn | rus | usa | usmc |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **cw** | - | 0.48 | 0.53 | 0.51 | 0.62 | 0.52 | 0.47 | 0.52 |
| **fra** | 0.52 | - | 0.48 | 0.46 | 0.59 | 0.49 | 0.50 | 0.54 |
| **gbr** | 0.47 | 0.52 | - | 0.49 | 0.62 | 0.53 | 0.48 | 0.46 |
| **ger** | 0.49 | 0.54 | 0.51 | - | 0.57 | 0.45 | 0.47 | 0.49 |
| **jpn** | 0.38 | 0.41 | 0.38 | 0.43 | - | 0.40 | 0.42 | 0.45 |
| **rus** | 0.48 | 0.51 | 0.47 | 0.55 | 0.60 | - | 0.50 | 0.52 |
| **usa** | 0.53 | 0.50 | 0.52 | 0.53 | 0.58 | 0.50 | - | 0.54 |
| **usmc** | 0.48 | 0.46 | 0.54 | 0.51 | 0.55 | 0.48 | 0.46 | - |

Single pairs swing by about ±0.05 from one batch to the next with no change
at all (the battles go differently), so only the means and large gaps say
much.

### What changed

- **Round 1** (user, 30 Nov: faster movement for some units): every medium
  and heavy tank and tank destroyer 20 % faster (the Panzer IV 18 → 22, the
  Tiger 13 → 16, the Sherman 20 → 24, the Churchill 11 → 13 ...); armour now
  outruns infantry clearly and the commander's armour groups lead. Germany
  and Japan dig in a little less (doctrine `fortify` 3 → 2: a trench line
  and wire, no tank traps), Germany goes over to the offensive sooner
  (`waveScale` 130 → 115), Japan regroups at 25 % instead of 20 %; the US
  keeps one extra gun pit at home instead of two.
- **Round 2**: the Panzer IV was dearer and frailer than a Sherman (900, 320
  health against 850, 380): benched at 860 and 370; the German tank
  destroyer 1100 → 1000. The Chi-Ha 720 → 660, the Ho-Ni 950 → 880, the
  Ha-Go 480 → 450, the Japanese infantryman 9 → 8. The GI 11 → 12, the
  76 mm Sherman 1050 → 1100, the Jackson 1350 → 1400, the Calliope 1400 →
  1550.
- **Round 3**: the Japanese infantryman 115 health (from 100), the Naval
  Landing Force 120 (110), the Type 92 MG team 42 → 38, the Chi-Ha 330
  health (300); the Marine rifleman 11 → 10, the Amtank 680 → 620; the
  Hellcat 950 → 1000; the German MG team 40 → 36.
- **Round 4**: the Panzer IV as shipped, 800 and 320 health (the armour rule
  of 9.4, a medium tank half its army's heavy, stays; the price carries the
  change). **Call-ins**: the supply drop costs 300 (it was free: four crates
  of 300 every four minutes, which favoured the armies keenest on call-ins),
  the strafing run 400 → 450. Japan: infantry share 70 → 60 %, the lunge
  mine 20 → 16, the Ho-Ni picked more often.
- **Round 5** (Japan only): the Ho-Ni 800, the Type 92 gun 950, the Chi-Ha
  620, the Naval Landing Force 13.
- **Round 6** (the computer player): light tanks fight with the armour
  instead of raiding (Japan, whose tanks are mostly light, threw them away on
  raids - 22 in one game); a beaten raid isn't sent straight back (75 s);
  raiders turn back only when outgunned two to one; armies that live by
  their guns get a battery out first; men in spider holes use the tunnels.
- **Round 7** (Japan only): the lunge mine 1.5 tiles, 95 % (1 tile, 85 %),
  the lunge man 13 (11), the Type 1 47 mm 80 damage (70).
- **Round 8** (Japan only; user, 6 Dec: "isnt there a way to boost the
  infantry?"): a new unit stat, **resolve** - the share of suppression and
  of morale loss a unit shrugs off: Japanese infantry 40, the Naval Landing
  Force 50, recruits 30. The computer's banzai charge goes in from 5 tiles
  (8: the men ran into machine guns across open ground). 0.42. An infantry
  share of 75 % without light and medium tanks made it worse (0.41) and was
  dropped.
- **Round 9 - the real cause**: the bench's new `TYPES` line showed Japan
  building 89 Ha-Gos, 69 half-tracks, 38 tankettes - and not one Chi-Ha,
  Ho-Ni or Type 92 gun. Those three took `requires` from the British types
  they are `base`d on (`gbr_warehouse`, `gbr_tower`), buildings no Japanese
  side can own, so nobody - computer or player - could ever build them, and
  every price change to them in rounds 2-5 did nothing. They now require
  Japan's own warehouse and tower; the validator and a test catch a type
  that needs another army's building. With its real armour Japan scores
  0.51 (0.41), its losses in vehicles even with Britain's instead of twice
  them. The round 2-5 prices of those three stand as benched here.
- **Round 10**: everything benched again with Japan whole (above).
- **Rounds 11-12** (the Marines): the computer builds half as many
  flamethrower teams (`usmc_flamethrower` weight 2 → 1: on open ground they
  died 137 times in one game), Marine infantry have **resolve** 30 (their
  famous tenacity; Japan's is 40), the Marine rifleman 10 → 9. 0.46 → 0.48.

### Still to do

- Germany and the Marines (0.48) sit a little under the others (Germany
  weakest against the Soviets and Americans, 0.41-0.44). For the tuning
  milestone, with a third seed.
- Call-ins: the supply drop and the strafing run repriced (round 4); the
  others and the abilities' costs untouched so far.

## The personalities against each other

Germany against Germany, every pair of personalities both ways round, 30
minutes; round 1 on one seed, round 2 on two (112 games). Mean score against
the seven others:

| Personality | Round 1 | Round 2 | Round 3 (shipped) |
| --- | --- | --- | --- |
| Defence in depth | 0.56 | 0.56 | 0.52 |
| Broad front | 0.46 | 0.55 | 0.52 |
| Air power | 0.50 | 0.51 | 0.51 |
| Artillery | 0.62 | 0.52 | 0.51 |
| Raider | 0.45 | 0.44 | 0.50 |
| Combined arms | 0.49 | 0.47 | 0.48 |
| Infantry | 0.52 | 0.47 | 0.48 |
| Blitz | 0.41 | 0.48 | 0.48 |

Between the rounds (`kTraits` in `engine/src/sim/ai_commander.cpp`): the
Artillery school built far too many guns and waited too long (guns ×3.6 →
×2.5, preparation 25 → 18 s); Blitz ran its tanks too far ahead and attacked
too thin (lead 16 → 10 waypoints, offensive at the usual strength, more
guns); Broad front got more guns (×0.7 → ×1.0); the Raider builds fewer raiders
(×3 → ×2.2) in smaller parties; Defence in depth fewer support guns (×2 →
×1.5). Round 3 (6 Dec): the Raider builds still fewer fast raiders (×2.2 →
×1.65) and more armour (×0.9 → ×1.1), its raids a vehicle smaller; Defence in
depth fewer infantry (×1.1 → ×1.05), guns (×1.3 → ×1.2) and support guns
(×1.5 → ×1.2). All eight now lie within 0.48-0.52.

## The call-ins (9.20)

Measured by what each call-in tears off the enemy for what it costs: ten
30-minute games across the armies, one side of each by the Air power
personality (which calls them most), the bench's `HITBY` (the worth of
health each weapon took) against `CALLED` (what was spent). Damage, not
killing blows: a machine gun wounds many men whom a rifle then finishes, and
counted by kills the strafing run looked worthless.

| Call-in | Before (6 Dec) | After |
| --- | --- | --- |
| Ground attack | 1.51 (the Stuka's single bomb 0.75 by kills) | 1.42 |
| Bombing raid | 1.22 | 1.36 |
| Warship | 2.60 | 1.65 |
| Strafing run | 0.23 by kills; the American and Marine runs almost nothing | about 0.8 |

What changed: strafing - 18 rounds a plane instead of 12 (the American and
Marine Thunderbolts and Hellcats 20 instead of 14), a wider spread (0.75 tiles
from 0.45-0.5), a warhead of its own (`strafe`: men 100 %, light vehicles
60 %, tanks little), cannon 65 and machine guns 50 damage, 400 instead of 450;
the Soviet Il-2 strafes with its 23 mm cannon instead of machine guns; the
Stuka attack drops two 250 kg bombs a plane instead of one 500 kg; aircraft
rockets 220 damage (260); the warship 1100 (900) with five-sixths of the
shells, the Marines' battleship 1500 (1300). Recon, paratroopers, supplies and
landings do their work by other means and were left as they are. A strafing
run caught in the open still wipes out most of a platoon (test in
`tests/test_support.cpp`); in battle it mostly finds men in cover, and part
of its worth is the pinning, which no number here counts.

## Each army's strengths (as the computer plays them)

| Army | Strong at | Weak at |
| --- | --- | --- |
| United States | Firepower: artillery (Priest, Calliope, Long Tom), call-ins early and often, many reliable Shermans and fast tank destroyers. | Few field works; the Calliope and Long Tom are dear and fragile. |
| Soviet Union | Mass: cheap riflemen and conscripts, T-34s in numbers, rocket artillery; reinforcements fed straight into an attack. | Thin AT infantry (the anti-tank rifle); little quality armour early. |
| France | Mobile columns: half-tracks, armoured cars and Shermans together, wide raids. | Little digging; a short roster of guns. |
| Commonwealth | Infantry with carriers beside them (Kangaroo escort), night work, Gurkhas and Wasps close in, the Firefly. | Light vehicles early; relies on the British base. |
| Britain | Methodical set-piece attacks behind guns (Sexton, 5.5-inch pit), a dug-in and wired front, saves lives (regroups at 40 %). | Slow to get going; the Churchill is slow even after round 1. |
| US Marines | Amphibious assault: flamethrowers and demolitions, amtracs, the navy's guns and the air wing. | Inland, on dry maps, much of its kit (amtracs) is worth less. |
| Germany | Quality armour (Panzer IV, tank destroyer, Tiger), MG and AT teams. | Fewer, dearer units; a slow start to its income. |
| Japan | Cheap, tough, night-trained infantry with resolve (shrugs off suppression), banzai charges, spider holes and hidden positions, ambushes in jungle; the Chi-Ha and Ho-Ni in support. | Light armour and guns: little against a Sherman's front. |

## The band test

`tests/test_balance.cpp` plays the strongest against the weakest (US against
Germany and Japan, the Commonwealth against Germany, Britain against Japan)
both ways round on a small map for 14 minutes and checks each pair's score
stays between 0.3 and 0.7: a change that tips the balance far fails it.

## Round 15 (9.22): after concealment, towed guns, cover and the new maps

Three seeds (11, 23, 37), every pair both ways, 168 games, on the 9.22 part 5
build (concealment in woods gone, towed guns that set up, long-range guns that
hold their ground, ground cover and units taking it, thinner woods). No unit
numbers were changed: every army is inside the band.

| Army | Score |
| --- | --- |
| United States | 0.510 |
| Commonwealth | 0.511 |
| Soviet Union | 0.482 |
| France | 0.506 |
| Britain | 0.498 |
| Germany | 0.491 |
| US Marines | 0.494 |
| Japan | 0.503 |

The Soviet Union is nearest the edge (its infantry masses lost the woods'
concealment); watch it in tuning. Japan rose from the bottom.

## Round 16 (9.22): after craters, wrecks and reverse slopes

The same 168 games (three seeds, both ways round) on the finished 9.22 build:
battle cover (craters 25 %, wrecks 30 %, reverse slopes 30 % against direct
fire) favoured the armies with the most artillery. First run: usa 0.521,
cw 0.496, rus 0.524, fra 0.512, gbr 0.497, ger 0.508, **usmc 0.466**,
**jpn 0.477**. Changes: Marine rifleman 9 → 8, Marine Sherman 800 → 760;
Japanese MG team 38 → 35, Chi-Ha 620 → 590; Soviet Katyusha 1200 → 1260,
American artillery 1150 → 1210. That put France at 0.524; Somua 650 → 680,
French MG team 38 → 40 (its 42 games run again).

| Army | Score |
| --- | --- |
| United States | 0.513 |
| France | 0.511 |
| Japan | 0.504 |
| Britain | 0.500 |
| US Marines | 0.500 |
| Soviet Union | 0.494 |
| Commonwealth | 0.489 |
| Germany | 0.489 |
