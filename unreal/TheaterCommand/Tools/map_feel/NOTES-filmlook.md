# The campaign map's dark film look: what to run on the Mac (row `filmmap`)

C++ only: no material to make, no import, no rules bundle. The row counts from the game's next start, so on and off are two launches.
Four short launches, about 9 minutes, in this order, straight after each other (so that heat falls on both alike):

| | Launch | Look |
|---|---|---|
| 1 | `-TheaterSteps=<...>/Tools/map_feel/filmlook.steps.txt` | on |
| 2 | the same, with `-TheaterR2Without=filmmap` | off (the pictures "before") |
| 3 | the same as 2 | off |
| 4 | the same as 1 | on |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, his window (1441 by 878), charger in,
screen lit and unlocked. One more launch, 30 seconds, steps 001 to 003 only with `-TheaterNight`: the night map must be no darker than in his game today.

## It stays off when
0. In 013, 014 or 018 the forest reads as one black sheet.
1. In 002 to 006 an army piece, a town's name, a tag or a badge is harder to read than in the bright run at the same step, at arm's length from the screen.
2. In 002 or 004 it cannot be told at a glance who holds a piece of ground (Germany, France, Britain, Italy, the Soviet Union), or the stripes of 004 are gone.
3. In 007 or 008 the ring, the reach or the arrow is hard to find.
4. Anything is plainly wrong: ground near black, wheat-yellow patches over France or Germany, a hard line in the sea, corners so dark that a button or a name is lost.
5. Steps 010 to 012: the mean of runs 1 and 4 is more than 2 frames a second under the mean of runs 2 and 3, or any falls under 45. (The look adds no
   drawing: only numbers in the paint, the lamp and the lens. A difference is not expected.)

Off is one word in Release2Ship.cpp, the row's `true` to `false`.

## If it is only too dark or too strong
The Mac's first run (23 December, about 11 AM) was all but black over Sweden's forests. The cloud's preview shows the same: woods at 20 to 25 of 255 where the bright map has 49
to 67. The numbers were lightened that day: woods 43 to 57, unseen ground as light as in the bright map. Steps 013, 014 and 018 look at it.
Numbers can still be tried without a build, on launch 1's line: `-TheaterFilm=WoodsLight:2.4,Unseen:0.55` (lighter woods, lighter ground under the fog of war), `Contrast:1.03,Vignette:0.4`
(softer lens), `Glaze:0.85,GlazeFar:0.75` (stronger country colours). Send the pictures of the first run and of the best try to the thread "Upgrade campaign map graphics": it sets the
numbers in CampaignFilmLook.h. Until then the row stays off.

## Send back
Pictures 002 to 008, 013, 014 and 018 of launches 1 and 2 (JPEG, 90), the two night pictures 002 and 003, the frame rates of 010 to 012 for all four launches with the heat word at each start.
