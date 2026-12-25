# The campaign map's land as it lies: what to run on the Mac (rows `truewoods`, `truefields`, `truerivers`, `truesmoke`)

All four ship ON by Brian's pick of 24 December 2026, "Add the realistic look": "only if it looks right and the map moves as smoothly as it does now on your MacBook Air. Any of the
four parts that fails stays off, and I tell you." Each is a row of its own, so each can go back to false in Release2Ship.cpp without the others. Tell the thread "Upgrade campaign map
graphics" what stayed on, so that Brian hears it.

One content step first, with the editor and the game closed: `TC_REBUILD=M_Land Tools/build_content.sh`. It makes two new materials, `M_MapWoods` and `M_MapShade` (built because they are
missing), and `M_Land` once more. Commit the three .uasset files with the others. Then the C++ build. No import, no rules bundle, no new picture: the sheets are painted by the game as
the map opens, on other cores, about half a second each.
Without `M_MapWoods` the old trees stand; without the new `M_Land` the old quilt lies; the log says either. With the four rows off the map is as it was: `M_Land`'s two new numbers
stand at what was fixed in it before.

What they do:
- `truewoods`: every tree is one flat picture that turns to the eye, painted leaf by leaf, on a soft shade of its own; the woods have glades, ragged edges and a dark floor; copses stand among the fields
  and alders along the rivers. Four points a tree where a ball or a cone had twenty to thirty-five, and about twice the trees.
- `truefields`: Europe's farmland in strips and small fields, village by village, with hedges and tracks. Beyond Europe the old pattern stays.
- `truerivers`: Europe's rivers swell and narrow, their banks are ragged and damp, sand lies inside their bends. They stay blue.
- `truesmoke`: chimneys, wrecks, sieges, burning prizes, bombed towns, battles and sinking ships smoke in painted billows with flames under them. Ships' funnels, marching dust and gun flashes stay as they were.

The rows count from the game's next start. Eight short launches, about 17 minutes, straight after each other:

| | Steps | Words beside `"-TheaterBombedAt=Berlin:hard;Magdeburg"` | Looks |
|---|---|---|---|
| 1 | `trueland.steps.txt` | none | all four |
| 2 | the same | `-TheaterR2Without=truewoods,truefields,truerivers,truesmoke` | as it was (the pictures "before") |
| 3 | the same, 001 to 003 and 012 to 014 | the same as 2 | as it was |
| 4 | the same, 001 to 003 and 012 to 014 | none | all four |
| 5 | the same, 001 to 003 and 012 to 014 | `-TheaterR2Without=truesmoke` | without the smoke |
| 6 | the same, 001 to 003 and 012 to 014 | `-TheaterR2Without=truewoods` | without the woods |
| 7 | `trueland-winter.steps.txt` | `-TheaterSeason=5` | all four, January |
| 8 | `trueland.steps.txt`, 001 to 005 | `-TheaterNight` | all four, by night |

Launches 5 and 6 are needed only if 1 and 4 are slower than 2 and 3: they tell which row it is.
Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log of 1 must say `The campaign map's land:` four times (trees with leaves, fields in strips, rivers with banks, smoke in billows), three times `The campaign map's sheet of ...: painted in`, and nothing of a missing
M_MapWoods, M_MapShade or M_FlakSmoke, nor of M_Land made before it.

## `truewoods` stays off when
1. In 005 to 007 trees are cut-out cards (seen edge on, floating, framed, all leaning one way), flicker as the camera moves, or stand in rivers, on railways, in towns or under army pieces.
2. In 004, 009 or 011 the woods are a black sheet, or a name, a tag, a flag or the front line is harder to read over them than in launch 2.
3. The mean of launches 1 and 4 over 012 to 014 is more than 2 frames a second under the mean of 2 and 3 and launch 6 is not, or any falls under 45.
4. The start of a war, a load or a turn of the season stands still longer than in launch 2 by more than a tenth of a second.

## `truefields` stays off when
1. In 004 or 010 the farmland crawls or shimmers as the camera moves, shows a net, or repeats like wallpaper, or a country's colour is harder to tell than in launch 2.

M_Land has one more number since the Mac's afternoon of 24 December, `FieldsFogged`, so it must be made once more (`TC_REBUILD=M_Land`), also where that afternoon's was kept: under the fog of war the fields sink halfway into the haze, where they had
stood out of it like pale tiles. An M_Land without it draws as that afternoon. `-TheaterTrueLandLook=FieldsFogged:0.7` hides them more.

## `truerivers` stays off when
1. In 007 or 008 a river has a gap, a fold, a step or a spike, runs through a hill, or reads as a road.
2. In 006, 007 or 008 a bridge lies on dry land, a track runs over open water outside the houses, a train drives beside its track or through a bridge's iron, or a bend of a track looks torn off.

New with this row since the Mac's afternoon of 24 December (Campaign/CampaignBridges.cpp, no content step): every bridge stands where a track really meets the river as it is drawn. The rules' crossings under a railway are three bows of iron
between stone towers, blown ones have their middle bow in the water; a railway's other rivers have a small iron truss each; a crossing with no track is the stone road bridge of before, square over its river. Tracks may bend a little (up to 7
map units at one place in Europe) so that the bend does not lie on the bridge. The log says `Bridges: seated on the rivers as they are drawn`, for Europe about 59 under a railway, 52 by road, 48 of the railways' own. Sand lies on the inside of
some bends (the Vistula above and below Warsaw, 007). With the row off the old bridges stand where they stood.

## `truesmoke` stays off when
1. In 004, 005 or 008 a puff shows a square edge, pops in or out, or smoke hides an army, a name or the front line.
2. The mean of launches 1 and 4 over 012 to 014 is more than 2 frames a second under the mean of 2 and 3 and launch 5 is not, or any falls under 45.

## If it is only a little off
Numbers can be tried without a build, on launch 1's line, with commas between: `-TheaterTrueLandLook=Leaf:1.15` (lighter leaves), `Floor:0.5` and `Shade:0.45` (less dark under the trees), `Close:0.8` (thinner woods),
`Fields:0.7,FieldsNear:0.8` (fainter fields), `WaterBlue:0.11` (bluer rivers), `Damp:0.35` (paler banks), `Smoke:0.8`, `Flames:0.8`. All names are in Campaign/CampaignTrueLand.h.

## Send back
Pictures 004 to 011 of launches 1 and 2, all of 7, 004 and 005 of 8 (JPEG, 90), and the frame rates of 012 to 014 for launches 1 to 6 with the heat word at each start.

## Without the engine
`Tools/true_land/run.sh` builds and runs the game's own code for all four and counts faults; `draw_smoke.py` beside it draws the billows of a small scene.
