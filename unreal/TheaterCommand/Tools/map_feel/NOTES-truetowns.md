# Worn, lived-in towns on the campaign map: what to run on the Mac (row `truetowns`)

ON by the project coordinator's choice of 24 December 2026 (20:09Z). It is NOT Brian's pick: Brian may say no until Friday 25 December, 8 PM Boston, and then the row goes to false in Release2Ship.cpp. The terms:
in Saturday night's update (26 December), and it stays only if it looks right and the map moves as smoothly as now on the MacBook Air. If not, set it to false and tell the thread "Upgrade campaign map graphics",
which tells Brian.

Content step, with the editor and the game closed: `Tools/build_content.sh` makes one new material, `M_MapTown`, because it is missing (it goes with the `TC_REBUILD=M_Land` of NOTES-trueland.md, in the same run).
After a later change to it: `TC_REBUILD=M_MapTown`. No other material changed, `M_MapWoods` and `M_MapShade` stay as they are. No import, no rules bundle, no new picture: the towns' sheet, 2048 by 1024, is painted by
the game as the map opens, on another core. Without `M_MapTown` the plain towns stand and the log says `True towns: ... M_MapTown is missing`.

What it does: every wall, roof, street and yard of a town is cut from that one sheet: tiles with patches, slates, tar, rows of windows with soot under their sills, factory brick, cobbles. Each house takes its own
place on it and its own share of soot. Most houses have chimneys. The buildings a player adds to a town, the big works' halls (row `bigworks`), the coast's flak and the town in the raid's picture wear it too. With
`truewoods` on, the trees in a town are the woods' own and the houses stand on trodden, darker ground. No house, lamp or chimney smoke has moved. About a fifth more points in the towns than before.
Not dressed: the bridges, the airfields, armies and ships.

The row counts from the game's next start. Five short launches, about 11 minutes, straight after each other, all with `"-TheaterBombedAt=Berlin:hard;Magdeburg"`:

| | Steps | Words beside it | Looks |
|---|---|---|---|
| 1 | `truetowns.steps.txt` | none | the worn towns |
| 2 | the same | `-TheaterR2Without=truetowns` | as it was |
| 3 | the same, 001 to 003 and 011 to 013 | the same as 2 | as it was |
| 4 | the same, 001 to 003 and 011 to 013 | none | the worn towns |
| 5 | the same, 001 to 005 | `-TheaterNight` | the worn towns, by night |

If the night is short: 1, 4 of NOTES-trueland.md's launches already show these towns; then 2 and 3 above are enough to price them.
Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log of 1 must say `The campaign map's land: towns with painted fronts and soot` and `The campaign map's sheet of ...` for the towns, and nothing of a missing M_MapTown.

## It stays off when
1. In 005 to 009 a wall or roof is smeared, stretched, checkered, see-through or black; windows lie on their side or upside down; houses float or sink; the dark ground covers streets, a river or a railway; or a
   thin bright line runs along the roofs.
2. In 004, 009 or 010 a town, a name, a number tag, a factory sign or a flag is harder to find or read than in launch 2, or the windows crawl like ants as the camera moves.
3. In 009 the big works no longer stand out from the houses. Brian asked for factories that are easy to notice.
4. The mean of launches 1 and 4 over 011 to 013 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45.
5. The start of a war, a load, a turn of the season or a town changing hands stands still longer than in launch 2 by more than a tenth of a second.

By night (launch 5) the lit panes are the game's old ones and do not always lie on a painted window. That is known and is no reason to leave the row off, unless it looks wrong from the height of 004.

## If it is only a little off
Numbers can be tried without a build, on launch 1's line: `-TheaterTrueLandLook=Towns:1.2` (lighter towns; 0.8 darker), `TownGround:0.4` (fainter dark ground), `TownTrees:0.9` (smaller trees).

## Send back
Pictures 004 to 010 of launches 1 and 2, 004 and 005 of 5 (JPEG, 90), and the frame rates of 011 to 013 for launches 1 to 4 with the heat word at each start.

## Without the engine
`Tools/true_towns/run.sh [a commit]` builds the game's own towns and gift buildings, checks where every point lies on the sheet, and with a commit that the towns are its towns, point for point, with the row off.
`Tools/true_land/run.sh` checks the sheet, the trees and the trodden ground, `Tools/big_works/run.sh` the halls.
