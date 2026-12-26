# An attack on the campaign map like a war film: what to run on the Mac (row `truefight`)

ON as it comes, for the update after the one of Saturday 26 December. This one is not Brian's own pick: the thread "Upgrade campaign map graphics" chose it for him in the night of 26 December 2026, on his words "Don't wait on me for a yes" (02:49Z)
and the coordinator's word of 03:30Z, and he is told so in the morning. If he says no, set the row to false. The terms are those of his other picks: it stays only if it looks right and the map moves as smoothly as now on the MacBook Air. If not, set
the row to false and tell that thread, which tells Brian.

Code only: no content step, no new picture, no material, no import, no `TC_REBUILD`, no rules bundle. What the rules make of an attack is unchanged, and known before the first shell falls: the map shows it, and the result is told after it.

It needs `truearmies` (the armies as real men and tanks) and `truesmoke` (the billows, `M_FlakSmoke`). With either off, an attack is shown as it was: a puff of smoke, and the result at once.

What it does: after SEND THEM IN the armies that were sent go forward from where they stand, at the enemy army that stands there, or at the town, or at those whom the attack finds there. Shells burst, rounds go both ways, men fall, tanks and lorries that
are hit burn, in proportion to what the rules say was lost. After 4.4 seconds it is decided and the result comes, on its ribbon or its card. Those who won march on into the ground, those who lost come back; a beaten army marches off to where the rules have it, from where it fought. The eye goes down to it in half a second and back
to where it was after the result; it does not move if the battle is in sight already, and lets go at once if the player touches the map. Any key but those that move the eye, or a click, brings the result at once: 0.25 seconds after the press at the
earliest. An attack nobody can be seen to make (over the sea, out of a fort, with the map put away), a battle the player fights himself, and those of the computer's countries are shown as before; but where shells fall on an army the smoke is of bursts now.

It is not in runs of pictures or steps unless `-TheaterFightLook` stands beside it, so every other step file and its timing stay as they were.

`-TheaterTrueFight=0` takes it off for one launch, `-TheaterTrueFight` puts it on, whatever the row says.

## Pictures: two launches, about 6 minutes
Both with `-TheaterSteps=Tools/map_feel/truefight.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterFightLook`:

| | Words beside it | Looks |
|---|---|---|
| 1 | `-TheaterTrueFight` | the attack, new |
| 2 | `-TheaterTrueFight=0` | the attack, as it is |

## Speed: three launches, about 7 minutes, straight after each other, without the strips
A battle held still at its thickest, which is the dearest it gets, while the map is moved and zoomed over it. All with `-TheaterSteps=Tools/map_feel/truefight.steps.txt -TheaterFightLook`:

| | Words beside it | Looks |
|---|---|---|
| 3 | `-TheaterTrueFight -TheaterFightHeld=2.6` | a battle under the eye all the while |
| 4 | `-TheaterTrueFight=0` | none |
| 5 | the same as 3 | |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log says `True fight: ... armies, ... men and vehicles against ...` once a battle is seen the new way.

## It goes off when
1. In the strips of 006 and 011 a man or a tank jumps, slides sideways, runs on water, through a house or in the air; the two sides are in each other's place; a burst, a flame or a smoke is a square, a disc or a ball; the fight hides whose it is; or the eye
   jerks, stays down, or does not let go when the map is dragged.
2. After it (007, 008, 012) an army is missing, stands twice, or stands where the rules do not have it; or its flag is not with it.
3. The result comes later than 5 seconds after SEND THEM IN, or a key does not bring it.
4. The mean of 013 and 014 of launches 3 and 5 is more than 2 frames a second under launch 4, or any falls under 45. (It is seen for five to nine seconds after an attack, and one at a time.)
5. The log shows a frame over 100 ms within a second of SEND THEM IN that launch 2 has not.

## Send back
The strips of 006 and 011 of launch 1, pictures 003, 007, 008 and 012 of launches 1 and 2 (JPEG, 90), the `True fight:` lines, and the frame rates of 013 and 014 of launches 3 to 5 with the heat word at each start.

## Without the engine
`Tools/map_fight/run.sh` fights the battle by itself (600 times), sends attacks from provinces all over both maps into their neighbours through the game's own code (in every frame everybody stands on dry ground, on its top, out of the houses, and nobody
jumps; nothing is left behind), and runs the player's side of it: the result waits, comes at a key or a click, not at a key or a drag that moves the eye, and the eye goes there and back. Under a minute once built.
