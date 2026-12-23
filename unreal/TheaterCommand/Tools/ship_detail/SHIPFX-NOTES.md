# Ship effects, round 1: the sea scene's part of items 10 and 11

Branch `ship-fx-r1`, built on 2d920883 (ship skin round 1c). 26 November 2026. Committed after the review fixes below.

**Joined on 22 December 2026 with the dramatic splashes. What differs from the text below on this branch:**
- `AAirStage::Hit(Id, Strike, Now, ColumnRow = "", Side = 0.0)` and `FShipLooks::Hit(..., Now, ColumnRow = "", Side = 0.0)`:
  the splashes' column row comes before the side. The air battle's call is as it was.
- This kit has the sea lamps and the naval muzzle rows, so `-TheaterSeaGunSmoke=1` is taken here, not refused. `RuleOf`,
  `HasSeaLamps` and `NavalRow` are the release 2 sea's one copy.
- 26 of the sea's 56 switches are built.

Why: more drama where ships are hit (the dramatic moments' list, items 10 and 11).
The effects thread leads (`/mnt/project-files/effects-r2/dramatic-moments/HANDOFF-sea.md`, `TEN-BRIEFS.md` items 10
and 11). This round builds only the sea scene's own parts. It adds no kit code: no change to Battle/TheaterFx*,
BattleEffects* or the fx json.

All three new switches are **off by default**. With every switch off, the sea scene and the air scene (Pearl Harbor,
Midway and the air battle's ships, which share AirStage) draw exactly what they drew before, byte for byte. Each switch
stays off until the Mac frame check (45 fps) and the art director pass it.

The three rows are in `Battle/SeaLookSwitches.h` and `Tools/sea_waves/switches_scan.py`, each with bBuilt true because
the scene reads them. The "Sea look:" line now reads "17 of the release 2 sea's 42 switches built".

## The switches

### `-TheaterSeaTrueSide=1`: she lists toward the side that was hit (item 10, part 1)

- **Today (off):** a hit's look (Battle/Fates via ShipLooks) rolls which side she lists to and which side the
  torpedo's column rises on. Half the time that is the wrong side.
- **On:** the scene passes the side the torpedo or shell actually struck. The look is still drawn by the picker
  exactly as before (same dice, same memory). Then, after the draw, `ShipTrueSide::Apply` turns the resolved side
  values: every `list` and `column` step's B, and the look's `side` dial.
- **Her side, and the roll of her end:** at every hit struck on a known side, `FShipLooks::Hit` keeps that side as
  hers (`FShipLooks::SideOf`), whether or not the look names a side (splinters, a turret hit, a fire fought and her bow
  stove in name none). Her other side-taking steps (glances, the reel camera) and the roll of her end
  (`AAirStage::Sink` reads `Looks.SideOf`) follow it, so **her end rolls to the side she was last struck on**. A hit of
  no known side (a bomb on her deck) keeps the side its own look drew, as today.
  - Review fix: before, a look with no side dial dropped the known side, and her end rolled to the side her end's own
    look drew. Over the 12 recordings 4 ends rolled away from the side she was last struck on (Two lines ships 768 and
    770, Light ships 896, convoy-hunted 3904). Now 0. With the switch off (Side 0) the code path is as before.
- **The drawn frame:** the side is worked out in the frame the stage draws her in, not SeaShow's frame. The scene
  swaps SeaShow's X and Y as it draws (`ASeaBattle::WorldVector`). The stage turns her model, whose bow points along
  its own -X, onto her heading plus 180 degrees (`AAirStage::Steer`). So SeaShow's starboard is the model's -Y, and a
  positive list (FRotator roll) lowers the model's +Y side, which is her port side. `AAirStage::SideOf` returns +1 for
  port (+Y) and -1 for starboard.
- **Where the side comes from:** SeaShow now puts the side that was struck on the hit's Fx, in `Fx::Normal`: a level
  unit vector pointing out of the side that was hit, in SeaShow's frame.
  - TorpedoHit: from the torpedo track that ran into her. This side was already worked out at SeaShow.cpp:1069.
  - ShellHit: the side that faced the gun, from where the round was fired, or else from where the firing piece is.
  - BombHit for an aerial torpedo: the side where it struck.
  - A bomb on her deck has no side. Its Normal is zero, so the look keeps the side it rolled.

  `ASeaBattle::StruckSide` hands the Normal to the stage through WorldVector.
- **Code:**
  - New file Battle/ShipTrueSide.h, with `OfWay` and `Apply`.
  - `AAirStage::Hit(..., double Side = 0.0)` and the new `AAirStage::SideOf`.
  - `FShipLooks::Hit(..., double Side = 0.0)`.
  - SeaBattle's ShellHit, BombHit and TorpedoHit cases pass `bTrueSide ? StruckSide(E) : 0.0`.
- **The air scene's torpedo column** (`AAirStage::Hit` when there are no looks): the column also rises on the given
  side. The random draw `Shown.FRand()` is still taken, so every later draw is the same as before.

### `-TheaterSeaGunSmoke=1`: a salvo's smoke hangs (item 11, part 2)

- **Today (off):** in seed mode a salvo's turret muzzles use the land rows, `howitzer` (180 mm and up) or `tank_gun`.
  Their smoke is gone by 10 s.
- **On:** the salvo uses `SeaParts::NavalRow(E.Size, E.What)`: `naval_heavy` from 280 mm, `naval_medium` from 150 mm
  (or a "ca" from 127 mm), and `naval_light` otherwise. Under the kit's `linger.gun.by.naval_*`, their smoke hangs 45,
  30 and 15 s. NavalRow and the sea-lamps test are copied word for word from bb0d367bf, the release 2 head.
- **Only where the kit has its sea lamps:** the test is `SeaParts::HasSeaLamps<FBattleEffects>()`, the same test that
  release 2's field mode uses. **This tree's kit has neither the lamps nor the naval rows.** Here the switch is refused:
  the log gives a warning, the "Sea look:" line says `-TheaterSeaGunSmoke=0 (asked)`, and the scene keeps today's
  rows. The switch first works after the join with release 2 (effects head 884c03b7 and later).
- **At the join:** bb0d367bf already defines `RuleOf`, `HasSeaLamps` and `NavalRow` in SeaParts. Keep one copy of
  each. The row pick then becomes:

  ```
  (bFieldDay && SeaParts::HasSeaLamps<FBattleEffects>()) || bGunSmoke ? SeaParts::NavalRow(E.Size, E.What) : E.Size >= 180.0 ? TEXT("howitzer") : TEXT("tank_gun")
  ```

  `bGunSmoke` already includes the lamps test.
- **Code:**
  - `SeaLookSwitches::TakeOnOffWhere`, a new helper. It takes a 0/1 switch only where the build can draw it.
  - SeaBattle's OpenOn and the Salvo case.

### `-TheaterSeaLimpLooks=1`: a ship leaving the line plays a look for a ship out of the fight (item 10, part 7)

- **Today (off):** the "out" looks in fates.json (`ship.limp_burning`, `ship.limp_bow`, `ship.limp_steam`) never play.
  ShipLooks only builds "worn" blows (hits) and "lost" blows (her end).
- **On:** SeaShow's `LeaveLine` Fx calls `AAirStage::Out(Id, LastStrike, Now)`. That calls the new
  `FShipLooks::Out`, which makes a blow with Result "out" using her family (a merchant uses the transports' "ap") and
  the weapon of her last blow (the scene remembers it in `LastStrike`; with none, a bomb). The look is queued like a
  hit's look:
  - burning, with a 3 to 8 degree list;
  - down by the bow (trim and settle);
  - or steam and black funnel smoke, with a 1 to 4 degree list.

  The list adds to what she has, toward the side her looks have her on already (`FShipLooks::SideOf`, with
  `-TheaterSeaTrueSide=1` or without). If none of her looks has named a side yet, it goes to the side its own look
  draws.
- **Its own picker:** the out look is drawn from `FShipLooks::OutPicker`, made in `Begin` from the looks seed (XOR a
  constant) and dropped in `End`. It never draws from the hits' and ends' picker, so with this switch on alone every
  hit's and end's look, on every ship, is drawn exactly as with it off; only the ship leaving the line gets her new
  look. (Review fix: before, the out look came from the shared picker, whose count seeds every later blow's dice, so
  every hit look after the first ship left the line changed, on ships that never left it. The own picker has none of
  the shared picker's "sticky" side memory, which is why the side now comes from `SideOf`.)
- **The room:** the out look's fires and steam share the scene's room with every other look (`MostFiresAll` 20,
  `MostLeaks` 6, `MostCookOffs` 3), as any hit's do. In a crowded moment another ship's later fire or steam can wait
  for room. No look is drawn differently.
- Nothing happens for a ship that is gone, going down, or has no looks. This is sea scene only: the air battle never
  calls Out.
- **Cost:** one look for each ship that leaves the line. That is 2 in Light ships, 2 in Two lines, and 0 in Samar and
  the convoy nights. Each look adds at most two fires, or one steam vent and one smoke.

### Oil leaks, recorded only (item 10, part 2): `SeaShow::OilLeak`

- One record for each hole her fuel oil runs out of:
  - each torpedo that strikes her (SeaShow's torpedoes and aerial torpedoes);
  - each heavy shell (300 mm and up) that strikes her, when the side it struck is known;
  - each bomb that bursts close aboard, within 12 m of her side (`OilLeak::CloseAboard`).

  A torpedo plane's miss holes nothing, because it runs on. A close bomb holes her even when the kit has no room for
  its splash.
- **Numbers:** hashed from the battle's seed, her key, the hole's number on her and its kind. There is no Roll draw.
  - Rate as holed: a torpedo hole 0.6 to 1, a heavy shell's 0.2 to 0.45, a close bomb's 0.1 to 0.3.
  - Life: 600 to 1,800 s (10 to 30 minutes).
  - The rate falls smoothly, as the square of the share of its life left. It never rises.
  - It stops when SeaShow sends her down (`Until`). A hole made after she has gone down stops at once.
- **Fields:**
  - Ship: her key.
  - Hole: from 0.
  - What: "torpedo", "shell_heavy" or "bomb".
  - Along: a share of her length from amidships, plus toward the bow.
  - Side: +1 starboard, -1 port, in SeaShow's frame. **Not the drawn frame: swap through WorldVector and SideOf, as
    TrueSide does.**
  - From, Rate0, Life, Until, and `RateAt(T)`.
- **Read-only:** through `Show::OilLeaks()`. Nothing draws them yet. `Show::bKeepLeaks` (true, as made) exists so the
  cloud test can play a battle without them and hold the two runs to the same show, frame for frame.
- **`-TheaterSeaOilLane=` is not read and has no row yet.** Its row in SeaLookSwitches.h and switches_scan.py comes in
  the next round, with the strip that draws the leaks. Adding the row now would break the rule that a switch is
  marked built only when the scene reads it.

## Cost counts for the Mac

### Gun smoke under `-TheaterSeaGunSmoke=1`, at most

Puffs are counted from the release 2 recipe (bb0d367bf):
- muzzle.naval_heavy: 18 cloud puffs plus 10 ring puffs for each call;
- naval_medium: 14 plus 8;
- naval_light: 10.

Linger (`linger.gun.by`): full for 3, 2 or 1 s, gone by 45, 30 or 15 s. Half the puffs stay to the end (keep 0.5);
the other half leave over the first third of the tail (go_by 0.33). One muzzle call is made per turret: 3 for a
battleship, 2 for any other ship. A boat's gun and a merchant's gun use another row.

Every puff is assumed kept until its cloud ends, with none shed for room, so these are upper bounds. The kit's whole
puff room is 3000 (`game.max_puffs`).

| Battle | Big-gun salvos (heavy / medium / light row) | Muzzle calls | Most puffs hanging at once | Mean over the firing | Today's land rows: calls' smoke standing at most |
|---|---|---|---|---|---|
| **Two lines** (37 ships, 5 battleships, 9 heavy cruisers) | 1108 (50 / 190 / 868) | 2266 | **1592** at 330 s (158 calls' smoke standing) | 1009 | 94, gone by 10 s |
| Light ships (35 ships) | 1080 (34 / 113 / 933) | 2194 | 1397 at 287 s (142 calls) | 877 | 93 |
| Samar (36 ships) | 320 (12 / 64 / 244) | 652 | 1187 at 286 s (109 calls) | 704 | 70 |
| Convoy nights and wolf packs | 1 to 17 | 2 to 34 | 20 to 40 | 4 to 14 | 2 to 4 |

**For the Mac:** at Two lines the gun smoke alone could hold about 1,600 puffs, about half the kit's room of 3000, for
long stretches. That is 158 calls' smoke standing at once, against 94 today, and it now lasts 45 s instead of 10. The
effects thread's planned cap of about 250 hanging gun-smoke puffs, shed first past four fifths of the room (item 11,
part 3), will bind hard at this size. Test the frame on Two lines and Light ships first, with and without that cap.

### Oil leaks (for the effects thread's sea_leak cap of 6 ships and 200 points a ship)

| Battle | Holes (torpedo / heavy shell / close bomb) | Ships holed | Stopped as she went down | Still running at the end |
|---|---|---|---|---|
| Light ships | 25 (6 / 19 / 0) | 12 | 9 | 16 |
| Two lines | 18 (5 / 13 / 0) | 7 | 1 | 17 |
| Samar | 18 (16 / 0 / 2) | 5 | 0 | 18 |
| Convoy nights and wolf packs | 0 to 2 | 0 to 2 | 0 to 1 | 0 to 1 |

The cap of 6 leaking ships will be reached in Light ships (12 holed) and Two lines (7). Decide which ships keep a lane:
the eye's nearest, or the heaviest flow.

### True side

There is no cost: the look is turned once, at the hit.

## Cloud checks

All are in the existing runners. Use g++; ship_detail uses both g++ and clang++. The new sea_show checks were also
syntax-checked with clang++.

### `Tools/sea_show` (sea_show_test, every recording)

- **Every hit's side across her, and the same side as the stage draws her.** Level, unit length, across her, and a
  torpedo's on the side its track struck.
- **A torpedo from port lists her to port, and from starboard to starboard, as the stage draws her.**
  - Every family, every 15 degrees of heading, both sides.
  - The look is drawn by the game's own picker from fates.json and turned by `ShipTrueSide::Apply`, with the side
    from `ShipTrueSide::OfWay`.
  - Her list is eased in by `Fates::Hull`, and her model is turned with the engine's own FRotator matrix
    (pitch = trim, yaw, roll = list).
  - The check finds the side of her waterline that goes down.
  - Result: 678 of 678, port 339 of 339, starboard 339 of 339. Without the turn, only 339 of 678.
- **The side turned after the draw: every pick the same.** Two pickers on one seed, 240 blows; the picks are alike
  except for the turned B values and the `side` dial.
- **The side's frame is the game's own.** The test reads the game's source for WorldVector, where the stage is laid,
  Steer, HeadingToYaw, MoveShip, SideOf, the stage's Hit, and the turn after the draw in FShipLooks::Hit and Out. It
  also confirms the air battle's call is unchanged.
- **A ship out of the fight: the table's limp looks when she leaves the line, never from a hit or her end.**
  - Out blows: 120 of 120 draw a limp look, and all three looks are drawn.
  - Hits and ends: no limp look from "worn" or "lost".
  - In the source: the out blow is there, the scene has one call to Out and it sits under its switch, and the air
    battle has none.
- **Oil leaks:**
  - the same every run, and the same at half the frame rate;
  - hashed (worked out again they match; from another seed they differ) and in range;
  - each falls to nothing and never rises;
  - each stops as she goes down, and runs on only while she is afloat;
  - there is one for each torpedo and each heavy shell that struck;
  - the show is the same without them, frame for frame. Each frame's print covers ships, effects (Normal included),
    aircraft, torpedoes, men and slicks.
- **The gun smoke count above,** printed for each recording.
- **Track files:** for all 12 recordings, sea_show_test's track files (every ship, every frame) are byte-identical to
  a run of 2d920883 from before this change.

### `Tools/sea_waves/measure_test`

- 42 switches.
- The three new switches marked built.
- The "Sea look:" lines.
- A check of the three switches: TrueSide and LimpLooks are on only when asked as 1; GunSmoke is refused and said as
  0 where the kit cannot draw it.
- A source check: the three are read in OpenOn, each behind its own switch, before the battle is read.

### `switches_scan`, `graph_pin`, `pearl_pin`

These pass unchanged. In pearl_pin, AirStage's MoveShip and Steer bodies are untouched.

## What the next round needs from effects

- **sea_leak (the oil-lane core):** reads `Show::OilLeaks()`, using `RateAt(T)` for the flow. Note the Side frame
  above. The scene then:
  - lays the strip in DrawMarks with the slick paint, rebuilt every frame (the marks pool is off in today's
    build), under `-TheaterSeaOilLane=1` (the row comes then);
  - adds `OilFire "burning"` with a scene cap of 3, once a ship is burning, leaking and under 1.5 m/s for 20 s.
- **DeckDrench and DeckWash** (`sea_splash.drench` and `sea_splash.runoff`):
  - for `-TheaterSeaDrench` (a column falling 6 to 12 m off her side, and the look's 3 m column);
  - for `-TheaterSeaAwash`: past about 8 degrees of list, call DeckWash along her low edge. Her list is
    `FShipLooks::Pose`, and a positive list lowers the model's +Y side (port), so under TrueSide the low edge is the
    side that was hit.
- **DeckBrass and CasesRide** (`deck_cases`) for `-TheaterSeaBrass`: put the ship's key on the Gun Fx (SeaShow.h's
  Gun Key is the stream today) and call CasesRide once a frame. Rolling to the low side uses the same list sign.
- **`ground_cases.not_on: ["water"]`** stops the false case thrown by seed-mode big turrets ("howitzer"). This is
  effects alone. Under `-TheaterSeaGunSmoke=1` the naval rows throw no such case: in the release 2 recipe, only mg,
  at_gun and howitzer have a `ground_cases` row.
- **The cap and shedding for hanging gun smoke** (item 11, part 3). See the Two lines count above.

## What the air thread should know

- `AAirStage::Hit(Id, Strike, Now, Side = 0.0)` and `FShipLooks::Hit(..., Side = 0.0)` gained an optional last
  argument. The air battle's call is unchanged: `Stage->Hit(E.Key, AirParts::Wide(E.What), Now)` is at AirBattle.cpp:6461
  in this tree and 6492 on bb0d367bf. With Side 0, Pearl Harbor, Midway and the air battle's ships draw exactly as
  before, and the torpedo column's random draw is still taken.
- These are new, and the air scene never calls them: `AAirStage::SideOf(Id, WorldWay)`, `AAirStage::Out(...)` and
  `FShipLooks::Out(...)`.
- **True-side lists at Pearl Harbor or Midway:** pass `Stage->SideOf(Id, Way)` as Side, where `Way` is a world
  direction from her middle toward the side that was hit (for example, toward where the torpedo run came from). It
  returns +1 for her port side (the model's +Y) and -1 for starboard, as she is drawn.
- **Item 11's brass** (`-TheaterSeaBrass`, next round) touches ShipGuns, which the air scene's harbour ships share.
  ShipGuns is not touched this round.

## Where things are in this tree (the brief's line numbers are on bb0d367bf)

| What | bb0d367bf | This tree |
|---|---|---|
| The salvo's Gun row | SeaBattle.cpp:2943 | SeaBattle.cpp:2720 |
| SeaShow TorpedoHit | SeaShow.cpp:1023 | SeaShow.cpp:1078 |
| SeaShow ShellHit | SeaShow.cpp:3570 | SeaShow.cpp:1305ff and 3635 |
| Close bombs | SeaShow.cpp:3796-3800 | SeaShow.cpp:3841-3885 |
| The air battle's Hit | AirBattle.cpp:6492 | AirBattle.cpp:6461 |
