# What a miss throws up (rows `splashfilm` and `seafling`)

The owner, 25 December 2026, 21:22Z: "Make the water missed shots dramatic", "With water splashing out everywhere". Until then a miss
was one straight column (`splashfilm`, 24 December): it climbed, hung and fell where it stood, and nothing flew sideways.

## What the game does with `seafling` on (`-TheaterSeaFling=1`, needs `splashfilm`)

| | |
|---|---|
| The burst | Beside its column every shell, bomb and torpedo in the sea flings fans, fingers and strings of water out on every side, about twice as wide as the column is and nearly as high, which rain down again round it for some 5 s (8-inch) to 7 s (a battleship's shell). |
| Big shells | From the 8-inch up there are two bursts, one before the column and one behind it, of different size and a moment apart, so that it stands in the middle of its own water. |
| Aboard | Close beside a ship (to 0.7 of the column's height: 25 m for an 8-inch shell, 45 m for a battleship's) it comes down on her 1 to 5 s later: two to six low bursts on her decks and roofs, her near side first, which go on with her as she steams through. |
| The air battles | Their bombs, torpedoes and aircraft in the sea have the bursts too, by the same switch; not the falls aboard. |

Off, and where `M_SeaFilm` has no picture of it, every column is laid as before, to the last corner.

Nearly every shell that misses now throws up its water. The show has room for so many columns at once (`SeaShow::ColumnRoom`): 14, and 6 of them more than 3.5 km off, was right while a column took 300 to 450 of the kit's 3,000 pieces. A filmed one takes 34, so with the fling's film there the room is 48 and 36 (`Filmed`): 590 to 820 pieces at once in the great recorded battles. Within 400 m of the eye no more than 7 stand (and the 6 the film camera keeps when it waits for a salvo): each paints much of the picture, and without that limit the worst moment beside Samar's ships painted it ten times over, against seven before. Before, near half of the shells of a big battle found it full and fell with nothing to see, some 160 m from the film camera, which had gone there for them. Of the splashes farther than 900 m no more are heard than before (`Heard`).

## A wave on a ship's side (row `hullsea`)

With the row `hullsea` on, waves strike the ships' sides (`HULL-SEA.md`). Each hard strike (`FHullSeaScene::TakeHits`, taken only by
`FHeavyWeather::Step`) now throws a smaller sheet of the same filmed water off her plates: `FleetSpray::Spray::Sides` decides (the 4 ships nearest
the eye, 3 to 5 m high as the wave runs up her, never over 0.6 of her bridge, 0.9 s of rest for each side, none where a bow sheet still falls, 40
pieces at once at the most), `TheaterFx::Battle::SideSpray` lays it: five narrow pieces, each thrown outward by its own share. It needs the row
`seaspray` too; with either off nothing is thrown.

- Trap: a piece beside a hull, seen from ahead, ends at a ruled upright line where her plates cut it. Narrower ones at slants of their own only soften
  that; what cures it is `FilmBeam`: to an eye that looks along her the piece moves out until its own thin edge lies along her plates. The sheets off
  her bow do the same.
- Trap: water that stands still in the sea beside her bow is swallowed as she widens aft and goes by. It goes on with her at 0.7 to 0.85 of her speed.

## Where it is

- The film: `Tools/sea_splash/splash.cpp` simulates a hit's drops one by one (kind `fling`: 36 fans of jets, one in six far greater, 80
  single strings, a low crown), `sheet.py` packs two films of 32 pictures, 512 by 256 each, into `T_SeaFling.png` (`make_sheet.sh fling`, a
  minute on four cores).
- The kit: `TheaterFx::Battle::SetFilmFling`, `FilmColumn` (the pieces, film 9 of `LayColumn`), `WaterAboard`; `FBattleEffects::SetFilm` reads the switch.
- The foot: the last water hangs as mist over the sea it fell on, and whole to the end the roots of a salvo's columns and bursts stood under it as a row
  of bright knobs along a ruled line. `sea.column.foot_goes` (`battle-fx-sea-splashes.json`, 0.85) is how much of the foot is gone by then.
- The material: `M_SeaFilm`'s texture `Fling` (`Tools/build_content.py`, `build_sea_film`): **made again with TC_REBUILD=M_SeaFilm**. An older one
  says in the log "no sheet of flung water in this material" and the columns stand as before.
- Where it meets a ship: spray is as deep as it is wide, so it fades over up to 22 m before a ship's side (`TouchWaterShare`, `TouchWaterMost` in
  `sea_touch`), less the more the eye looks down on it. Over 6 m, as smoke and fire do, a near miss seen along the deck was cut by the plates at an
  upright line and hid the men at the rail whole. **Made again with TC_REBUILD=M_SeaFilm**; an older one cuts it as before.
- The falls aboard: `SeaDeluge.h` (which ship, where and when; engine-free), `FHeavyWeather::Deluge` (lays them on the deck that stands there).
  Each stands on level deck as wide as itself (`Fall::Across`, `AAirStage::DeckUnder` with `ShipDecks::Seat`, 0.03 ms a fall): laid on the one point
  under it, one in ten stood on a lamp or a funnel's rim, most of its foot in the air, a white shelf with a ruled edge. Its foot always fades out.
- A column a few metres off a ship: its picture turns to the eye, so to an eye that looks along her half of it stood inside her, cut by her
  plates at a ruled line. `SeaDeluge::Beside` says off which side it stands and how far; `FHeavyWeather::Beside` tells the kit right before the
  column is laid (`StandsBeside`), and `LayColumn` moves it out as it widens, as far as its water would reach in and no further. An eye
  square to her side sees it where it struck. No row: a repair (test: `Tools/sea_splash`, "beside a ship").

## A colour for each ship (row `seadye`, `-TheaterSeaDye=1`, needs `-TheaterSeaSplashes=1`; OFF: the owner saw it on 26 December and doesn't like each ship having a color of its own)

The big guns' shells of the American, British, French and Japanese navies carried a little dye, another for each ship, so that a gunner could
tell his own columns from those of the ship beside him. `SeaDye.h` gives every battleship and heavy cruiser of those four navies (200 mm and
over, but not the 46 cm) a colour that no other ship of the battle has, in the order in which they open fire: six at the most, the rest white, and
white for German, Italian and Soviet ships. The show writes it on the splash (`SeaShow`, `E.Text`), the scene hands it to
`FBattleEffects::ShellOfSize`, and the kit colours the column with it (`TheaterFx::Battle::DyeOf`, shared with `SeaSplash`; the colours stand in
`battle-fx.json`, `sea_splash.dyes`, and `dye_film` is their share where the column is a film).

- The body takes the colour, the crown and the falling mist are paler, the white water it leaves is stained. What comes down on a deck, and
  the water beside a hit, stay white.
- At full strength a filmed column looks like paint, at less than half red reads as dirty pink. Green and yellow run together unless the
  yellow is golden.
- It costs nothing: the same pieces, other colours. No new material.
- With one ship in hand the line of her orders says "HER MISSES SPLASH RED", with a dot of that colour, from her first salvo on (`Stand::Dyes`,
  `SeaAdmiralPaint`): without it nobody knows whose shells fall short.
- Tests: `Tools/sea_show/sea_guns_test.cpp` (who has which colour, and that a recorded battle keeps to it). Pictures:
  `Tools/fleet_sea/look shells=ROW:AWAY:ASIDE:AGE::DYE`.

## Traps

- A string of drops that flies at the eye is seen end on and hangs there as white balls: the more a jet comes at the eye, the wider the
  simulation strews its drops and the less they hide.
- Spurts where the water lands read as a row of teeth, or as pebbles; a low haze reads as water.
- Two dice throws in one call come in another order on the Mac's compiler: every throw stands on its own line.
- `SeaShow`'s headings run clockwise from the board's north: ahead is (sin, cos).

## What it costs, and the tests

It adds one piece to a small shell's column and two to a big one's, and takes away its first four low splashes, so a miss asks for one piece more of the
kit's room at the most (33 for 32); a fall aboard is one piece for 2 to 3 s. `Tools/sea_splash/run.sh` holds all of this over every row and every recorded battle.

Its price is the picture it paints, not the pieces: about four times as much of the screen as the columns alone. Measured over two
recorded battles with a lens that stands 200 m from every shell that falls, the water covers half a screen on average (the columns alone
a tenth) and five screens, one over the other, at the worst moment (the columns one and a half, the old strips up to 2.7); from 860 m a thirtieth of a
screen, and 0.6 at the worst. If Samar is too slow with it, the second burst behind the big shells' columns is the first to go
(`FilmColumn`).

Not seen on the Mac yet: to look at there are a salvo beside a cruiser from 200 m, a near miss from her deck, and Samar's frames a second.
