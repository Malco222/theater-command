# A bombing raid on the campaign map like a war film: what to run on the Mac (rows `trueraid`, `flakring`, `nightraid`)

ON by Brian's pick of 26 December 2026, 02:25Z ("Add the new raids"), for the update after the one of 26 December. They stay only if they look right and the map moves as smoothly as now on the MacBook Air. If not, the row stays false and that thread
tells Brian. Three rows; any of them can go in without the others, but `nightraid` shows its new look only together with `trueraid`.

Code and the rules' bundle (one number more in the answer to an air order: which airfield the fighters that meet the raid fly from): no content step, no new picture, no material, no import, no `TC_REBUILD`. What the rules make of a raid is unchanged: its losses, its damage, the 11 seconds it takes and the report half a second after it.

- `trueraid` (`tc.Map.TrueRaid`): a raid is no longer three giant bombers that slide there and back. Up to nine bombers fly in the formation of their own country, with their fighters round them. The lead bomber drops first; the bombs are seen to
  fall and burst across the town. A bomber the rules count as lost is hit, burns, falls out of the formation, breaks up on the ground and burns there; some of the crew get out under parachutes. Enemy fighters take off from the airfield their group is based at, come in from behind and above, and fly home to
  that field and land (Brian, 26 December, 02:27Z: "from the airfield around the city not the city center", "And return to the air field too"); where the rules name none, from the town's own, else the nearest their country holds. They stand on
  that field's runway at full size before the raid comes, roll, take off along it one behind the other, land on it again and stand parked beside it for as long as the player looks there (they are put away once he has looked elsewhere). The raid's dashed line runs from the edge of its airfield to the edge of the town. The flak
  bursts are torn and dark. When the player orders the raid, the eye moves in on the target after two seconds, and leaves at once if the player touches the map. In a run of pictures or steps it does so only with `-TheaterRaidLook`.
- `flakring` (`tc.Look.FlakRing`): the anti-aircraft guns of a town stand in round pits of sandbags in a ring round it, each with a gun and its crew, and turn after the bombers and fire at them: a tongue of fire with a glow, the barrel thrown back, a blast of smoke that drifts off, dust round the pit and the shell going up, each gun about four
  times a raid and never two as one (Brian, 26 December, 02:28Z: "during the day raid why aren't the flak guns not doing shooting animations"). Before, they stood in a row beside the town.
  The great powers' capitals and chief factory towns have guns from the war's first day.
- `nightraid` (`tc.Look.NightRaid`): a raid the crews fly by night is watched by night. With `trueraid`: target flares hang over the town, searchlights in a ring reach up for the bombers, streams of light flak climb, and the fires, the bomb bursts
  and a burning bomber light the streets and the smoke for real. Without `trueraid` it is November's night: six short beams in the town and painted firelight.

`-TheaterTrueRaid`, `-TheaterFlakRing` and `-TheaterNightRaid` put each on for one launch, whatever the rows say; `-TheaterNightRaid` makes every raid a raid by night, for its picture. `-TheaterFlak=3` gives the target three batteries, `-TheaterMet=GER` has
German fighters meet the raid.

## Pictures: four launches, about 12 minutes
All with `-TheaterSteps=Tools/map_feel/trueraid.steps.txt -FilmCritic -FilmCriticStrip=12,12 -TheaterFlak=3 -TheaterMet=GER -TheaterRaidLook`:

| | Words beside it | Looks |
|---|---|---|
| 1 | `-TheaterTrueRaid -TheaterFlakRing` | the raid by day, new |
| 2 | nothing | the raid by day, as it is |
| 3 | `-TheaterTrueRaid -TheaterFlakRing -TheaterNightRaid` | the raid by night, new |
| 4 | `-TheaterNightRaid` | the raid by night, November's |

## Speed: three launches, about 6 minutes, straight after each other, without the strips
A raid held still over its target, as close as the eye can go, which is the dearest it gets. All with `-TheaterNation=UK -TheaterOnly=31k2-raid-close -TheaterRaidAt=0.56 -TheaterRaidFixed -TheaterFlak=3 -TheaterMet=GER -TheaterTimeRounds=3`:

| | Words beside it | Looks |
|---|---|---|
| 5 | `-TheaterTrueRaid -TheaterFlakRing "-TheaterTime=new\|newb"` | by day, new |
| 6 | `"-TheaterTime=old\|oldb"` | by day, as it is |
| 7 | `-TheaterTrueRaid -TheaterFlakRing -TheaterNightRaid "-TheaterTime=lamps8:tc.Map.RaidLamps=8\|lamps4:tc.Map.RaidLamps=4\|lamps0:tc.Map.RaidLamps=0\|lamps8b:tc.Map.RaidLamps=8"` | by night, with eight, four and no real lamps |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log says `True raid: ... machines ...` once a raid flies the new way, and `Flak ring (tc.Look.FlakRing): ... towns with guns` once the pits are laid.

## They go off when
1. `trueraid`: in the strip of 1 a fighter comes out of the middle of the town or goes back into it, a machine jumps, flies backwards or through another, stands still in the air, or is black or white; a bomb falls beside the way its bomber flies or bursts in the sea while the bomber is over land; a burst, a
   flame or a trail is a square, a disc or a ball; the eye jerks, or does not let go when the map is dragged; or what the raid does is harder to see than in 2.
2. `trueraid`: 5 is more than 2 frames a second under 6, or under 45. (45 is the map's floor; the raid stands over a town for four seconds.)
3. `flakring`: in 003 or 004 a pit lies in a river, on a road, in a house or half in a hill, a man hangs in the air, or the pits hide the town's name, its flag or an army; in the strip of 1 no gun can be seen to fire, a flash is a ball or a square, or the smoke of the guns hides the bombers; or 013 or 014 of launch 1 is more than 2 frames a second under launch 2.
   And `trueraid` again: a fighter swells out of a dot, flies off across its runway instead of along it, or is gone after it has landed; or two machines fly through each other in the turn for home.
4. `nightraid`: in the strip of 3 the land, the borders or whose country it is cannot be made out; the lit streets are plain white or plain orange; the flares or the light flak are green or big balls; the beams stand on water; or the night comes or
   goes with a jump.
5. `nightraid`: `lamps8` of 7 is under 45, or more than 2 under `lamps0`. Then try `lamps4`: if that passes, set the default of `tc.Map.RaidLamps` (CampaignRaidNight.cpp) to 4; if not, to 0, which gives the painted firelight back.

## Send back
The strips of 1 to 4 (step 007), pictures 003, 004 and 012 of launches 1 and 2 (JPEG, 90), the frame rates of 013 and 014 of launches 1 and 2, and the `Timing: MIDDLE OF` lines of 5 to 7 with the heat word at each start.

## Without the engine
`Tools/map_raid/run.sh` flies the game's own raids over the game's own map against stand-ins, by day and by night, on the map of Europe and the whole world: every bomb, burst, wreck, lamp, flare and tracer round is checked, and that the guns
stand clear and turn after the raid. Under a minute once built.
