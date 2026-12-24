# Hits on ships, and a ship lost to fire (row `seastruck`, `-TheaterSeaStruck=1`)

Release 2, 24 December 2026. The row is ON by the project coordinator's choice of that day, not the owner's word, who can still say no. It is for the update after that of Saturday 26 December, and stays only if it passes the Mac's check below.
It began with the owner's words of that day on all graphics: "Make it look great", "Make this the new go forward standard on all graphicw".

## What was wrong

- A shell that hit a ship burst as one that hits a tank: a flash, a few sparks and a grey puff three metres wide. The camera stands 400 m off and more, and from there it is nothing at all.
- A ship lost to fire had five small fires on her deck, which stood where she had been struck and were lit again as she moved.

## What the game does with the row on

- A shell or a bomb on a ship is one rolling ball of fire, out of the filmed smoke of the ships' fires. It goes from white over orange to brown-black smoke, climbs off her deck and is left astern. How big: a heavy shell and a torpedo 25 m across, a bomb 18 or 25 m, a medium shell 13 m, a light one 8.5 m (`Content/Effects/battle-fx-sea-struck.json`; which size a hit is stands in `Content/Data/Battle/fates.json`, `sizes.sea`).
- The smoke starts with the ship's own speed and loses it in a few seconds. Laid without it, a burst on a fast ship stands astern as a black balloon.
- A ship lost to fire (fate `burn`) catches where she was last struck. The fire runs to both ends of her in some four seconds, grows for three more, and goes with her until her way is off her (`AAirStage::RideWhole`, `Battle::ShipFireMove`). Things go up along her as it reaches them. Her light on the water goes with her.
- The glow in her smoke ends where her burning deck ends (`Bit::FilmFree`). Tied to the size of the fire alone, it made orange balls in the smoke far astern.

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

Wrong, and the row stays off:
- flames beside her or behind her, or a fire that jumps when she turns or when the battle's speed is changed;
- orange balls in the smoke astern; a black ball that stands still in the air; a hard ruled edge where fire meets deck;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.
