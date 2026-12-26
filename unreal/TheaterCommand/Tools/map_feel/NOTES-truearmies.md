# Armies in the field on the campaign map: what to run on the Mac (row `truearmies`)

ON as it comes, by Brian's pick of 25 December 2026, 21:31Z ("Show real tanks and soldiers", on a card of the thread "Upgrade campaign map graphics"), for the update after the one of Saturday 26 December. The terms: it stays only if it looks
right and the map moves as smoothly as now on the MacBook Air. If not, set the row to false and tell that thread, which tells Brian.

Code only: no content step, no new picture, no material, no import, no rules bundle, no `TC_REBUILD`.

What it does: an army is no longer five bronze giants on a painted disc. Each corps stands as what it is, round the army's flag: tanks, half-tracks, guns with their crews, horsemen, bridge builders, forts, men in two loose files, with their
lorries and tents behind them. They face the enemy, or the nearest border. The ground under them is trodden brown, with the ruts of what rolled in. They keep to dry land, out of rivers, towns, airfields and woods, and stand closer where a
country is small. An army you send off marches down the road, vehicles first, each man and tank by himself, and camps again where it halts. Over a short way it goes as it stands; over a long one it falls into a column first. Its road goes round a town, not over the roofs. No vehicle stands or drives in another. Flag, number, name, medals and tags are what they were. The flag stands behind its troops, whichever
way the map is turned. An army that is only glimpsed is a flag alone, as before; so is one on a rock with no room (Malta, the Azores).
From the height he plays at the troops are drawn up to 1.55 times their size, so that they can be told apart; close to, the nearest armies get their finer models.

The switch is read once a launch: `-TheaterTrueArmies` for on, `-TheaterTrueArmies=0` for off, whatever the row says. Four short launches, about 9 minutes, straight after each other:

| | Steps | Words beside it | Looks |
|---|---|---|---|
| 1 | `truearmies.steps.txt` | `-TheaterTrueArmies` | the armies in the field |
| 2 | the same | `-TheaterTrueArmies=0` | as it was |
| 3 | the same, 001 to 003 and 012 to 014 | the same as 2 | as it was |
| 4 | the same, 001 to 003 and 012 to 014 | `-TheaterTrueArmies` | the armies in the field |

And one march as a film, 24 pictures: `-TheaterTrueArmies "-TheaterLook=@731,858:0.35:0:0:0:Moravia:-:Upper Silesia" "-TheaterClip=24,0.15"` in Germany's September 1939.
Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log of 1 must say `The campaign map's armies: standing in the field, and marching down its roads`, that of 2 `figures on painted discs`.

## It goes off when
1. In 005, 007, 009 or 010 a man or a vehicle hangs in the air, is sunk to the waist, lies on his side, stands in a river, in the sea or in a house, or is black or white; or a tank has no tracks, turret or gun.
2. In 004 or 006 it is harder than in launch 2 to say where an army stands, whose it is and how strong it is, or khaki and grey men are lost on their ground.
3. In 011 the troops crawl like ants as the camera moves, or a flag, a number, a name or a factory sign is harder to read than in launch 2.
4. In 007 the picked army has no bright ring, in 008 it still has one, or a click on the troops does not pick their army.
5. In the film or in 018 a vehicle drives through another or over a town's roofs, or an army slides, jumps, leaves men or its flag behind, marches through the air or over water, or stands twice.
6. The mean of launches 1 and 4 over 012 to 014 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45.
7. The start of a war, a load or the end of a month stands still longer than in launch 2 by more than a tenth of a second. An army is laid in about 2 ms here, 11 ms for one in twenty and 50 ms at the most, a few milliseconds a frame,
   the nearest first: in `-TheaterSpeedLog` the lines are `LayTroops`, `BuildTroops` and `MarchTroops`.

Known, and no reason to leave it off unless it looks wrong from the height of 004: a flag's pole can stand in a river while its troops stand on the bank; an army with a second one in its province stands closer together.

## Send back
Pictures 004 to 011 and 018 of launches 1 and 2 and the film (JPEG, 90), the frame rates of 012 to 014 for launches 1 to 4 with the heat word at each start, and the three speed lines of launch 1.

## Without the engine
`Tools/true_armies/run.sh [a commit]` builds the game's own army pieces, camps, towns and ground against stand-ins, puts an army in every province of Europe and of the whole world, then three in each, checks each man's and vehicle's
place, marches them, and with a commit (`2f0e01ce6`, the last one before this work) that with the switch off every piece is its piece, point for point. Under a minute.
`Tools/map_names/run.sh` checks with the switch off and on that no name lies across an army.
