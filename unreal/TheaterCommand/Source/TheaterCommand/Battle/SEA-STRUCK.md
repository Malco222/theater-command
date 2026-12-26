# Hits on ships, and a ship lost to fire (row `seastruck`, `-TheaterSeaStruck=1`)

Release 2, 24 and 25 December 2026. Every row here stays only if it passes the Mac's check below; what fails is switched off and the owner is told.

| Row | Word | State | Whose word |
|---|---|---|---|
| `seastruck` hits, smoking holes, a ship burning end to end | `-TheaterSeaStruck=1` | ON for Saturday 26 December | the owner's card of 25 December, "Add them Saturday" (ship explosions and smoke, in air and sea battles) |
| `seamagazine` a ship whose ammunition blows up breaks in two | `-TheaterSeaMagazine=1` | ON for Saturday; a switch of its own because that card did not name it | shown to the owner by name: "yes to both" (26 December 00:35Z) |
| `searock` ships rock when hit | `-TheaterSeaRock=1` | ON for Saturday | "if a boat gets hit shouldnt it rock a bit or a lot?" |
| `seawreckage` wreckage flies off them | `-TheaterSeaWreckage=1` | ON for Saturday | "i also think debris should come off", then "The debris doesn't look good" of its first film |
| `seaguns` (sea), `flyShipGuns` (air): machine guns up close | `-TheaterSeaGuns=1`, `-TheaterAirShipGuns` | ON for Saturday 26 December, once the owner has seen it beside today's; a no turns it off | "how about the machine gun fire from the ships" |
| `seagunsturn` (sea), `flyShipGunsTurn` (air): those guns turn and follow the planes | `-TheaterSeaGunsTurn=1`, `-TheaterAirShipGunsTurn` | ON for the update after Saturday 26 December's | the same words, then "yes to both" on its card (26 December 00:35Z) |
| `seasideguns` (sea), `flyShipSideGuns` (air): the bigger guns along her sides turn and fire too | `-TheaterSeaSideGuns=1`, `-TheaterAirShipSideGuns` | ON for the update after Saturday 26 December's | "make sure all cannons can move around and shoot in a realistic range of motion" (26 December 00:35Z) |
| `seagunsout` (sea), `flyShipGunsOut` (air): a gun that is hit stays silent | the rule `seagunsrule` in the ticket (`gunsOut`); `-TheaterAirShipGunsOut` | ON for the update after Saturday 26 December's | "if a gun is hit it is then out of commission and cant keep shooting" (26 December 00:35Z) |

It began with the owner's words on all graphics: "Make it look great", "Make this the new go forward standard on all graphicw".

## What was wrong

- A shell that hit a ship burst as one that hits a tank: a flash, a few sparks and a grey puff three metres wide. The camera stands 400 m off and more, and from there it is nothing at all.
- A ship lost to fire had five small fires on her deck, which stood where she had been struck and were lit again as she moved.

## What the game does with the row on

- A shell or a bomb on a ship is one rolling ball of fire, out of the filmed smoke of the ships' fires. It goes from white over orange to brown-black smoke, climbs off her deck and is left astern. How big: a heavy shell and a torpedo 25 m across, a bomb 18 or 25 m, a medium shell 13 m, a light one 8.5 m (`Content/Effects/battle-fx-sea-struck.json`; which size a hit is stands in `Content/Data/Battle/fates.json`, `sizes.sea`).
- The smoke starts with the ship's own speed and loses it in a few seconds. Laid without it, a burst on a fast ship stands astern as a black balloon.
- A ship lost to fire (fate `burn`) catches where she was last struck. The fire runs to both ends of her in some four seconds, grows for three more, and goes with her until her way is off her (`AAirStage::RideWhole`, `Battle::ShipFireMove`). Things go up along her as it reaches them. Her light on the water goes with her.
- The glow in her smoke ends where her burning deck ends (`Bit::FilmFree`). Tied to the size of the fire alone, it made orange balls in the smoke far astern.

- A hit smokes on: the hole it leaves goes on smoking, less and less, for a minute or more ("The smoke shouldn't just disappear"). The smoke gets thinner and wider as it ends; let it only get smaller and it looks as if it vanished.
- A smoke that is thinned out (far off, or with the kit's room running out in a thick fight) comes in fewer and wider puffs, never further apart than keeps them joined (`Battle::StringOf`; checked by Tools/hull_smoke, part 5). Before 26 December they were a string of separate balls behind a ship under way.
- That smoke comes out of real openings ("Shouldn't smoke be coming out of the windows? It's not just coming out a random side of the ship"): the portholes, doors, vents and gun ports nearest the hit, and the hole itself, on the side that was struck. The table is `Content/Data/Battle/ship-openings.json` (made from the ship models by `Tools/ship_openings`), the smoke `Content/Effects/battle-fx-hullsmoke.json`; `-TheaterSeaNoHullSmoke` leaves it out, to compare.
- The tall smoke of a big fire (`fire.smoke_column` in `battle-fx.json`) turns with its ship. One column stands over all the fires of a ship, and until 26 December it was only moved along with them: after a cruiser had come about by a quarter circle it rose from the water 40 m off her side. Each place it rises from now knows the fire it stands on (`Battle::TurnColumn`; on a straight course nothing changes). It rises off each of her fires in turn, its foot stays on her deck when the flames are down (it hung down her side to the sea), and the long pieces that end as haze far astern come up only as they get there: seen at once, they stood over her as the strokes of a dry brush. Checked by Tools/sea_fire (`CheckTurns`).
- Smoke that drifts close past the camera opens as it comes near (`game.film_smoke_near` in `battle-fx-sea-struck.json`, read by `Battle::LayBit`): a billow as wide as the picture has no form left, only a round edge on the sea behind it, and stood there as a ball of dark glass. A blast's own smoke does so only once its fire is out.
- Fire, smoke and water columns grow soft where they touch a ship or the sea (`SEA_TOUCH_HLSL` in M_SeaFilm and M_SeaFire, which must be made again: `TC_REBUILD=M_SeaFilm,M_SeaFire`). Before, a flat picture was cut off along a ruled line there.

## Rocking (`searock`)

`Battle/ShipRock.h`, one plain formula of the time since each blow: a torpedo makes a ship lurch away and roll back and forth, a shell makes a battleship shudder and a destroyer shake hard. Her fires, holes, guns, flag and crew move with her (`AAirStage::SetRocking`).

## Wreckage (`seawreckage`)

`Battle::ShipBits` with `Content/Effects/battle-fx-sea-shipbits.json`: torn plates, planks and splinters in the ship's own grey, that turn over in the air, trail thin smoke and splash down around her. Pieces over some four metres, or nearly black ones, read as paper cut-outs. The kit's dice go by the place and the time of a hit, not by a battle's number.

## Her magazine (`seamagazine`)

`Content/Effects/battle-fx-sea-magazine.json`, `AAirStage::Blast`, `Battle/ShipTorn`: a flash, a column of fire over her masts, great pieces thrown out, walls of spray along her sides (`surge.walls`), a cloud some 400 m high that stands for a minute, and a hull that breaks in two and goes down in halves, the sea boiling white only where it still breaks along each of them (`ShipTorn::Awash`). What burns inside her pours out of her longer part where its deck goes into the sea (`ShipTorn::Mouth`, `AAirStage::TornMouth`): thick filmed smoke with fire at its foot, some 100 m high, and white steam beside it, until she is under (`ASeaBattle::RunTrails`). Without that smoke, or with `-TheaterSeaNoHullSmoke`, a thin grey haze stands there. The column of fire wanders, and its upper half rolls out into a head `jet.head` times as wide as its stem, whose heart stays fire longest (`jet.wander`, `jet.head`; 0 and 0 is the old one, with straight sides all the way up: a chimney, red and then black), and the torn pieces are smaller, more and dull red for their first second (`glow`, `glow_s` in `battle-fx-sea-shipbits.json`), for a black one before the flame read as a hole in it. Needs `seastruck`. Off: three bursts, and she goes down whole.

## Men who leave her as she goes down

A sinking ship has two clocks. The show's count of her (`SeaShow`, `SinkFor`, 40 to 187 seconds) says when she is gone from the battle; the scene lays her under by an end of her own (`Battle/ShipEnd`, times her look's pace), 26 to 105 seconds. Men went over the side by the first, so in six whole battles about half of them dropped out of empty air where she had been. The scene now tells the show, right after `Stage->Sink`, when her hull is under and which end goes first (`Show::HullUnder`): the first men go as soon as she is seen to be going, the last a moment before the sea closes over her, from the end that still stands up, and her wreckage comes up when she goes. From a ship that rolls over they are gone before her deck is a wall (`ShipEnd::Stands`, some 12 of her end's seconds), or they would drop out of her bottom. A ship that burns out or settles, a boat that dives, and a show nobody tells are as before. Held by `Tools/ship_crew/crew_show_test.cpp`.

## The light guns up close (`seaguns`, `flyShipGuns`)

- `Battle/ShipGunPlaces.h` finds the gun: the ship models have 649 marked light guns on 44 ships, and each stream of tracers now leaves one that can bear on the aircraft and is not firing already, instead of two even rows of points along the deck. `AAirStage::LightGunAt` gives the muzzle as she leans this frame.
- `Content/Effects/battle-fx-ship-guns.json`, `Battle::DeckRound`: a short tongue of burning gas that is never twice the same and is gone before it turns brown (a flash that cools to brown looks like a puff of dust), thin gun smoke that drifts off along the deck, cases that fall beside the gun, small spurts where low fire meets the sea. Smoke within 320 m of the eye, cases within 60.
- It costs less than before: eight ships firing seen from 600 m take 383 pieces of the kit's 3,000 against 851.
- Test: `Tools/ship_guns/run.sh`, over all 44 ships.

### The guns turn (`seagunsturn`, `flyShipGunsTurn`)

Until 25 December the light guns stood as their models' maker had set them, and the tracer left many of them sideways.

- `tools/battle-models/gunmounts.py` measures each ship once and writes `Content/Models/Ships/Mounts/<Name>.json`: which points of her near form turn with each mounting, which lift besides, what it turns about, and how low its barrels may point every ten degrees round without touching anything of hers. A ship built anew needs it run again; a file that was measured on another form is refused and her guns stand still.
- `Battle/ShipGunMounts` (plain C++) says how a mounting is laid: no faster than its crew or motor swings such a gun, clear of whatever stands about it, home again after 12 seconds with nothing to follow. It holds its fire while its barrels are more than 25 degrees off the plane; while they come onto it the stream goes where the barrels point, so it walks onto the plane.
- `Battle/AirStageGuns.cpp` draws the 20 mountings nearest the eye, within 300 m, on ships in their nearest form, as pieces of their own; the rest of her hull stays one piece. The shows say whom a gun follows while it does not fire (`GunLay`, only for the ships the stage asks for). `AAirStage::LightGunPose` tells whoever serves a gun how it stands.
- For the men who serve a gun (`LightGunPose`, asked each frame):
  - It answers true only for a gun that is drawn as a piece of its own: one of those 20 or on its way home, on any finer ship in her near form that has a file in `Ships/Mounts`, with living crews or without. False is a gun that stands as it was built, `Turn` and `Raise` both nothing.
  - A mounting turns at most 85 degrees a second (the hand-swung 20 mm), 48 (German and other light flak), 40 (the 25 mm type 96) or 32 (the 40 mm), and lifts at most 60, 36, 28 or 27. It gathers way and slows again over about a fifth of a second.
  - When it stops firing it goes on following the plane it is told of (`GunLay`). With none for 12 seconds it swings home to how it was built, at 0.35 of its pace. A gun that leaves the 20 is swung home the same way before it joins the hull again (32 drawn as pieces at most).
- Looks only: the gunnery's dice, its hits and every recorded battle are the same with it on or off.
- Test: `Tools/ship_gun_mounts/run.sh`.

### Every other gun turns and fires (`seasideguns`, `flyShipSideGuns`)

A battleship's or a cruiser's second battery (23 ships, 194 mountings, 90 to 203 mm) stood as the models' makers had set it and never fired; the heavy rounds at aircraft flashed at places on her deck where no gun need be. The main turrets have always trained within their real stops (`Battle/ShipTurrets.h`).

- `gunmounts.py` measures them as it does the light guns (the list `second` in the same files). A gun in a casemate sweeps 100 degrees, one in an open turret 150 to 280, and none points through her own upper works. A gun whose maker laid its barrels in the shield of the next one swings out through it with its barrels lifted (`FreeFromRest`).
- `Battle/ShipSideGuns.h` (plain C++) is what they fire at: the nearest enemy ship on their own side within 9 or 12 km, a destroyer before a big ship, while her main guns are in the fight. A round leaves only when the barrels are within three degrees of her: every 4 seconds for a 5-inch gun, 8.5 for a 6-inch, 17 for an 8-inch. They train at 4 to 20 degrees a second.
- **They only miss.** What the battle tells of hits is her main battery's; their shells fall round the ship they are fired at (`Show::SideRound`), in room of their own, so none of the big guns' columns goes without for one of them. Their dice are their own: the battle goes the same with the eye near a ship or far from her.
- At aircraft: a heavy round (`FxKind::ShipGun`) leaves the gun that can be laid on the plane (`AAirStage::HeavyRound`), and none where none of hers can. A gun that has a plane leaves the ships be for 7 seconds. A destroyer's main guns are her heavy anti-aircraft guns: while she fires at no ship her turrets train on the aircraft and lift after them (`MainAimOf`, `TrainOnPlanes`).
- The 14 nearest the eye within 1,500 m turn, on ships in their nearest form; at most 16 are out as pieces of their own, two small drawings each.
- One round's flash and smoke: `muzzle.naval_side` and `naval_side_big` in `Content/Effects/battle-fx-sea-broadside.json`, thinner and sooner gone than a salvo's. A side of 14 firing for two minutes covers the picture twice over from 100 m, a tenth of it from 400. Heard at most every 0.9 seconds: the owner on the fleet's guns, "to many in a row sounds unrealistic".
- Tests: `Tools/ship_gun_mounts/run.sh` (`side_guns_test.cpp`: every gun of every ship), `Tools/sea_show` (`sea_guns_test.cpp`: the battle is the same), `Tools/sea_broadside` (the flash and what it costs).

### A gun that is hit is out (`seagunsout`, `flyShipGunsOut`)

- **Main turrets are the rules'.** With `gunsOut` in the ticket (`src/battle/sea/sim.ts`, `knockOut`) a heavy hit may put a turret out for good; `sea:turret` tells it, only turrets that work and bear fire, and a ship's fire falls by as much. Neither side gains by it (`tests/sea-guns-r2.test.ts`). The show lands a shell on that very turret (`Show::TurretsFor`, `FxKind::GunOut`), and it stands knocked aside, its barrels down on their stops or stuck in the air, one in three run back, and burns and smokes for one to four minutes.
- **Light guns and side guns are the picture's.** One within reach of a burst on deck (`Battle/ShipGunReach.h`: 3 to 9 m by the size of it) is out: its stream or its rounds stop, and it lies where it was thrown (`ShipGunMounts::PutOut`). What the ships' fire does to the aircraft stays the battle's own.
- `AAirStage::IsGunOut(Id, "turret.A" | "aa.7" | "sec.P1")` says so to whoever asks (the film camera, the crews).
- In the air battles a bomb that strikes a turret puts it out the same way.

It needs the filmed fires (row `seafire`) and nothing new is made for it: no material, no picture. Without the filmed fires the word is refused with a line in the log. With the row off, everything is as before; the kit's test holds the old sums.

## What it costs

In the recorded battles ships are struck at most 9 times in ten seconds (off Samar), on the whole field. That lays at most some 380 of the kit's 3,000 pieces. Two ships ablaze and three times those hits lay 2,103.

## The tests

`Tools/sea_fire/run.sh` (both compilers): `sea_struck_test.cpp` for this, `sea_fire_test.cpp` for the fires themselves. The kit is shared, so after a change also `battle_fire`, `sea_splash`, `sea_broadside`, `fx_lamps` and the air battle's `air_struck_test.cpp`. Drawn in the cloud: `Tools/fleet_sea/look` with `hits=ROW:ALONG:ACROSS:UP:AGE`, `whole=AGE`, `from=`, `deckup=`, `go=`, `over=../../Content/Effects/battle-fx-sea-struck.json`; `five=1` draws the five fires of before. In a film made of single drawings, `burnt=` has to grow with the clock, or every picture throws its own smoke.

## On the Mac

Right:
- each hit is seen from the battle's ordinary view: a ball of fire, then dark smoke that thins out within half a minute;
- the smoke of a hit stays behind a ship that sails on, and bends, not a row of separate balls;
- a ship lost to fire burns from bow to stern within ten seconds; the flames stay on her deck as she runs on, turns and slows;
- her smoke is one dark wall that trails astern, red only over the deck.

- smoke comes out of portholes, doors and the hole on the struck side, and thins away over a minute;
- a ship struck by a torpedo lurches, rolls back and comes to rest within half a minute, with everything on her;
- `seamagazine`: the cloud stands, the two halves go down apart; black smoke and steam pour from the longer one where it meets the sea, and stop when it is under.

Wrong, and the row stays off:
- flames beside her or behind her, or a fire that jumps when she turns or when the battle's speed is changed;
- orange balls in the smoke astern; a black ball that stands still in the air; a hard ruled edge where fire meets deck;
- smoke that leaves a bare wall, stops at once, or stands beside her in the air; a ship that jumps instead of rolling;
- wreckage that looks like cut paper, or hangs in the air;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.
