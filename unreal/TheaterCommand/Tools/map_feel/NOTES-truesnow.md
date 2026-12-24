# The campaign map's snow that looks like snow: what to run on the Mac (row `truesnow`)

No content step: no new material and no new picture. The C++ build alone. No import, no rules bundle.
The row ships ON by Brian's pick of 24 December 2026: "only if it looks right and the map moves as smoothly as now on your MacBook Air". If this run fails, its row in Release2Ship.cpp goes back to
false and the thread "Upgrade campaign map graphics" is told, so that Brian hears it.

What it does: today January's snow is a dusting of fifteen parts in a hundred over the whole plain. On the film look's brown earth it is sand over Manchuria, pink over Hokkaido
and next to nothing over Russia. With the row on the snow lies in drifts, thick on about two thirds of the ground and nearly gone from the rest, in the grey of old snow. Where it lies
and in which months is not changed, nor are the mountains' caps, the trees and the rivers' ice.

The row counts from the game's next start, so on and off are two launches. Seven short launches, about 13 minutes, straight after each other:

| | Steps | Words | Snow |
|---|---|---|---|
| 1 | `truesnow.steps.txt` | `-TheaterSeason=5 -TheaterTrueSnow` | new |
| 2 | the same | `-TheaterSeason=5 -TheaterTrueSnow=0` | as it was (the pictures "before") |
| 3 | the same | `-TheaterSeason=5 -TheaterTrueSnow=0` | as it was |
| 4 | the same | `-TheaterSeason=5 -TheaterTrueSnow` | new |
| 5 | `truesnow-east.steps.txt` | `-TheaterWorld -TheaterSeason=5 -TheaterTrueSnow` | new |
| 6 | the same | `-TheaterWorld -TheaterSeason=5 -TheaterTrueSnow=0` | as it was |
| 7 | `truesnow.steps.txt`, 001 to 007 | `-TheaterSeason=5 -TheaterTrueSnow -TheaterNight` | new, by night |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log of 1 must say `The campaign map's snow: drifts and bare patches`, that of 2 `an even dusting`.

## It stays off when
1. In 004 of launch 1 Germany, Poland, Sweden, Finland and the Soviet Union cannot be told apart at a glance, where they can in launch 2.
2. In 005 to 008 a town's name, a tag, a badge, a track or an army piece is harder to read than in launch 2 at the same step.
3. In any picture the snow is white or glares, shows squares, bars or a ruled edge, or a line where one sheet of ground meets the next (5: 004 to 006).
4. In launch 7 the snow by night is brighter than the towns' lights, or the night map reads as day.
5. Steps 009 and 010: the mean of launches 1 and 4 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45. (Nothing more is drawn; a difference is not
   expected.) Also: the month's turn into December, January and March must not stand still for longer than it does today.

## If it is only a little off
Numbers can be tried without a build, on launch 1's line: `-TheaterTrueSnowLook=Cover:0.3` (less snow), `Spread:0.2` (more even), `Red:0.27,Green:0.32,Blue:0.4` (darker),
`Stripe:0.3` (occupied ground's stripes plainer). All names are in Campaign/CampaignSnowLook.h.

# With it, in the same launches: four repairs that have no switch

Look at them in the pictures above; they stay whatever becomes of the snow.
- Chesapeake Bay: no near-white sheet as a month turns (the scene `wake-again`, 007, 012, 017 of 24 December) nor in step 009 of the eastern file. Its shores went coarse while the
  camera was on the far side of the world and sank under the sea's white shore line; a sheet of ground the eye has left keeps its fine tiles now until it is put away.
- No bright line south of Shanghai (step 007 of the eastern file; `look4` of 24 December). It was one letter of SARGASSO SEA, torn round the world behind the eye.
- Rivers over unseen land are dark steel, not black strokes, and begin as a thread (step 008 of the eastern file; the Seine at `look-at Paris near`).
- The province under the pointer is lit gently: it was a pale slab, grey 147 on ground at 53 (`haze-1-soft` 010 and 011 of 24 December).

## Send back
Pictures 004 to 008 of launches 1 and 2, all of 5 and 6, 004 to 006 of 7 (JPEG, 90), and the frame rates of 009 and 010 for launches 1 to 4 with the heat word at each start.
