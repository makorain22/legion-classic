# Unit balance (Milestone 9.20)

Balance is measured with computer-against-computer games, so it moves with
the computer player: these numbers are for the 9.20 theatre commander.

## How it is measured

- `LegionClassic --offscreen --no-sound --ai-battle --bench 30 --seed S
  --factions A,B --personalities combined,combined`: a 30-minute skirmish on
  the random map of seed S, both sides Combined arms on hard, nothing drawn.
  The last lines are one `RESULT` line per side: personality, standing or
  defeated, what it still has (`worth`) and what it lost (`lost`), in
  supplies.
- **Score** of a side: (its worth + what the other side lost) divided by the
  same for both sides - its share of the material at the end, counting what
  it destroyed. 0.5 is even. A defeated side scores 0.
- Every pair of the eight armies plays **both ways round** (the ground of a
  seed favours one start), on **three seeds** (11, 23, 37): 168 games. Very
  few end inside 30 minutes; both computers grind each other down on every
  front, so the score is what decides.
- The scripts that ran the batches (a matrix runner and a table) were
  scratch tools; the bench output above is all they read.

## The pass so far (rounds 1-6)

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
by its favourite personality, Infantry, against Combined arms: 0.42.) Seven of the eight armies now
lie between 0.49 and 0.53, close to the noise of the measure; Japan is the
exception (below).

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

### Still to do

- **Japan** stays the weakest (0.41) whatever its prices (rounds 2-5 cut
  them by a fifth), its anti-tank kit (round 7: the lunge mine reaches 1.5
  tiles and hits 95 % of the time, its men run faster; the Chi-Ha's 47 mm
  hits harder) or its personality (Infantry: 0.42). The cause looks deeper
  than numbers - how its infantry army fights armour-heavy enemies (banzai
  charges into machine guns, lunge men who must reach a tank) - and is the
  first thing for the next session.
- Call-ins: the supply drop and the strafing run repriced (round 4); the
  others and the abilities' costs untouched so far.

## The personalities against each other

Germany against Germany, every pair of personalities both ways round, 30
minutes; round 1 on one seed, round 2 on two (112 games). Mean score against
the seven others:

| Personality | Round 1 | Round 2 (shipped) |
| --- | --- | --- |
| Defence in depth | 0.56 | 0.56 |
| Broad front | 0.46 | 0.55 |
| Artillery | 0.62 | 0.52 |
| Air power | 0.50 | 0.51 |
| Blitz | 0.41 | 0.48 |
| Infantry | 0.52 | 0.47 |
| Combined arms | 0.49 | 0.47 |
| Raider | 0.45 | 0.44 |

Between the rounds (`kTraits` in `engine/src/sim/ai_commander.cpp`): the
Artillery school built far too many guns and waited too long (guns ×3.6 →
×2.5, preparation 25 → 18 s); Blitz ran its tanks too far ahead and attacked
too thin (lead 16 → 10 waypoints, offensive at the usual strength, more
guns); Broad front got more guns (×0.7 → ×1.0); the Raider builds fewer raiders
(×3 → ×2.2) in smaller parties; Defence in depth fewer support guns (×2 →
×1.5). Raider and Defence in depth are the ones to watch.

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
| Japan | Cheap, tough, night-trained infantry, banzai charges, spider holes and hidden positions, ambushes in jungle. | Light armour and guns: little against a Sherman's front. |

## The band test

`tests/test_balance.cpp` plays the strongest against the weakest (US against
Germany and Japan, the Commonwealth against Germany, Britain against Japan)
both ways round on a small map for 14 minutes and checks each pair's score
stays between 0.3 and 0.7: a change that tips the balance far fails it.
