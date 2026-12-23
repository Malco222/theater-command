# Crew radio: the cues

Release 2. Brian, 15 December 2026: "if you get close to a plane can we hear their radio conversation between the men on
the plane?", "have different voices for each position on the plane and have the voices sound real not robotic", "have
the bombidear say 2 minutes to bomb run when 2 minutes out. then bomb bay doors open when its time and then bombs away
when dropping bombs", "with the fighters i want to hear inter squaderon chatter", "find free voices on the internet to
use".

Every line is written for this game, in each nation's own language and its airmen's own words of the time (their
brevity words, their names for the enemy's aircraft). Nothing is taken from a film, a series or a game.

A **pack** is one nation's voices and lines (`packs/<key>.py`; `book.py` gathers them into
`Content/Data/Radio/crew-radio.json`, which the game and the cloud test read). The game picks the pack by the
aircraft's nation (`NATIONS` in `book.py`); a nation with no pack is silent.

## Seats and voices

A bomber's crew are **seats** (`pilot`, `copilot`, `bombardier`, `navigator`, `engineer`, `radio`, `ball`, `waistL`,
`waistR`, `tail`, or a pack's own), each with its own voice. A pack has up to three **crews**: `heavy` (four engines),
`medium` (two or three) and `light` (one). Each crew lists its seats, which seat mans each gunner's station of the
show (`nose chin top radio ball waistL waistR tail`, `AirShow::Shape::Stations`), and its **sectors**: which seat calls
an enemy at each clock (1 to 12, 12 dead ahead) and height (`hi`, `lv`, `lo`).

A fighter's pilots are slots `f0` (the leader) to `f3` of a flight of four, each with his own voice.

## Cues

`C` is a clock, two digits (`01` to `12`); `H` is `hi`, `lv` or `lo`; `N` an engine (`1` to `4` from the left as he sits,
`L` and `R` on a twin, `S` a single); `K` an enemy kind (`bf109 fw190 me262 zero c202 spitfire hurricane mustang
warhawk wildcat hellcat yak d520`; bombers `bomber`). A cue a pack lacks is simply not said.

Bomber crew (each line names the seat that says it):

| cue | when | who |
|---|---|---|
| `spot.C.H` | an enemy fighter comes within reach | the seat its sector names |
| `type.K` | after a spot, what they are | the same seat |
| `meet` | the first enemy fighters close in | pilot |
| `warn.S` | an enemy is making a pass at seat S's side | engineer (or copilot) |
| `fire` | his gunner opens up | that seat |
| `smoke` | his rounds hit one that flies on | that seat |
| `kill` | a fighter he fired at goes down | that seat |
| `killok.S` | after seat S's kill | pilot |
| `hit` | rounds strike his bomber | pilot or copilot |
| `hit.P` | ... where (P: `nose tail wingL wingR body top`) | the seat nearest |
| `imhit` | a gunner hit (a heavy strike near his station) | that seat |
| `enghit.N` | an engine dies | copilot (pilot on a single) |
| `feather.N` | its airscrew feathered | pilot |
| `engfire.N` | an engine burns | engineer (copilot) |
| `ext` | after an engine fire | pilot |
| `fireout` | the fire is out (air:fireout) | copilot |
| `frienddown` | a bomber of his side falls nearby, not one the battle names | a gunner |
| `named.NNN` | a bomber of his formation the battle names falls (`PlaneOut::NamedArt`, the nose art's number, three digits): "The Windy City's going down!" | the gunner the line names; her chutes after are his |
| `countchutes` | after frienddown or named | pilot or copilot |
| `chutes.n` | once the chutes are out: as many as the battle gives that loss (1 to 10) | the gunner who called her down |
| `nochutes` | none got out | the same gunner |
| `pos.sun.C` | an enemy diving on the box from within 25 degrees of the sun | engineer (tail behind) |
| `pos.headon` | one coming at the nose, within 20 degrees of dead ahead and level | bombardier, navigator, pilot |
| `pos.under` | one climbing at his bomber from below | a waist gunner or the ball |
| `pos.tail` | one closing from dead astern | tail |
| `pos.dive` | one diving on his bomber steeply from above | engineer |
| `pos.through` | one that has just passed through the formation | engineer, waist, tail |
| `pos.lowsqn` / `pos.highsqn` / `pos.lead` | the enemy attacking the box's low or high squadron, or its lead | a gunner who can see it |
| `pos.us` | the enemy has picked his own bomber | copilot, engineer, tail |
| `pos.strag` | the enemy on a straggler of his group | tail, waist |
| `pos.away.lo` / `pos.away.hi` | the one who made a pass breaks off below / climbs away | tail, ball, engineer |
| `pos.reform` | enemy fighters ahead, out of reach, forming for another pass | bombardier, pilot |
| `pos.wait` | enemy fighters astern, out of reach, keeping station | tail |
| `pos.climb` | enemy fighters below and climbing toward the box | ball, bombardier |
| `pos.many` | eight or more enemy fighters close in at once | copilot, bombardier |
| `pos.pair` | two coming in on one pass together | engineer, tail |
| `pos.escort` | his escort engaging the enemy close by | engineer, tail |
| `enemydown` | an enemy fighter falls nearby (not his kill) | a gunner |
| `flak` | flak bursts ahead of the box | bombardier |
| `flaknear` | a burst close by | any |
| `flakthick` | a lot of it | copilot |
| `flakhit` | flak splinters strike his bomber | copilot |
| `escort.C` | his own fighters close by, above | engineer |
| `friends` | first escort seen | pilot |
| `twomin` | two minutes from the bombs (the box's flight time to its drop) | bombardier |
| `twominack` | after twomin | pilot |
| `onemin` | a minute out | bombardier |
| `yours` | his doors begin to open | pilot |
| `gotit` | after yours | bombardier |
| `doors` | the doors are full open | bombardier |
| `doorsack` | after doors | radio |
| `leaddrop` | the box's lead lets go (just before his own) | bombardier |
| `away` | his own first bomb leaves | bombardier |
| `bayclear` | his last bomb has left | radio |
| `doorsshut` | the doors shut | bombardier |
| `rally` | the run done | pilot |
| `home` | after rally | navigator |
| `straggle` | his bomber falls out of the box | pilot |
| `stragradio` | after straggle | radio |
| `goingdown` | his bomber is falling | pilot |
| `bail` | after goingdown (the alarm bell, a real recording, owed) | pilot |
| `bailball` | after bail | copilot |
| `bailgo` | each seat as he goes | each seat |
| `check` | a lull | pilot |
| `checkin` | each seat in turn, after check | each seat |
| `lull` | a quiet moment | any |

The `pos.*` calls are said only when they say more than a clock would (Brian, 15 December: "actually call out where
the fighters are for the bombers not just generic clock numbers", "dont do it all the time but when it makes sense"):
the director says one only when its picture plainly holds, never the same one twice running, and not more often than
one in three spots.

Fighter flight (`f0` to `f3`):

| cue | when | who |
|---|---|---|
| `spot.C.H` | enemy fighters within reach | f0, f2 |
| `spotb.C.H` | enemy bombers within reach | f0 |
| `type.K` | after a spot | the same pilot |
| `tanks` | an escort meets the enemy | f0 |
| `attack` | the flight goes in (its task "attacking") | f0, f2 |
| `break.S.D` | an enemy on slot S's tail (D `L` or `R`) | his wingman |
| `ontail` | an enemy on his own tail | that pilot |
| `cover` | he goes after the one on his partner's tail | that pilot |
| `firing` | his guns open | that pilot |
| `kill` | his victim goes down | that pilot |
| `killok.S` | after slot S's kill | f0 (f1 for f0) |
| `hit` | he is hit | that pilot |
| `homeammo` | out of rounds, going home | that pilot |
| `homehit` | hit, going home | that pilot |
| `homeall` | the flight turns for home | f0 |
| `falling` | he is going down | that pilot |
| `bail` | after falling | that pilot |
| `matedown.S` | slot S goes down | f0 (f1 for f0) |
| `bigdown` | a bomber he guards goes down | any |
| `escortlull` | a quiet moment by his bombers | f0 |
| `regroup` | the fight over, form up | f0 |
| `lull` | a quiet moment | any |
