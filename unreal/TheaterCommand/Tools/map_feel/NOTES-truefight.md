# An attack on the campaign map like a war film: what to run on the Mac (row `truefight`)

ON as it comes, for the update after the one of Saturday 26 December. This one is not Brian's own pick: the thread "Upgrade campaign map graphics" chose it for him in the night of 26 December 2026, on his words "Don't wait on me for a yes" (02:49Z)
and the coordinator's word of 03:30Z, and he is told so in the morning. If he says no, set the row to false. The terms are those of his other picks: it stays only if it looks right and the map moves as smoothly as now on the MacBook Air. If not, set
the row to false and tell that thread, which tells Brian.

Code only: no content step, no new picture, no material, no import, no `TC_REBUILD`, no rules bundle. What the rules make of an attack is unchanged, and known before the first shell falls: the map shows it, and the result is told after it.

It needs `truearmies` (the armies as real men and tanks) and `truesmoke` (the billows, `M_FlakSmoke`). With either off, an attack is shown as it was: a puff of smoke, and the result at once.

What it does: after SEND THEM IN the armies that were sent go forward from where they stand, at the enemy army that stands there, or at the town, or at those whom the attack finds there. Shells burst, rounds go both ways, men fall, tanks and lorries that
are hit burn, in proportion to what the rules say was lost. After 4.4 seconds it is decided and the result comes, on its ribbon or its card. Those who won march on into the ground, those who lost come back; a beaten army marches off to where the rules have it, from where it fought. The eye goes down to it in half a second and back
to where it was after the result; it does not move if the battle is in sight already, and lets go at once if the player touches the map. Any key but those that move the eye, or a click, brings the result at once: 0.25 seconds after the press at the
earliest. An attack nobody can be seen to make (out of a fort, onto a coast without a beach, with the map put away), a battle the player fights himself, and those of the computer's countries among themselves are shown as before; but where shells fall on an army the smoke is
of bursts now.

After END MONTH the worst attack on the player in the others' month is seen the same way (`tc.Map.TrueFightMonth`, 1 as it comes; 0 leaves only the attacks he orders): the calm tour (`NOTES-month.md`) comes to the place, a line says who attacks what, the attackers go in, and only when
it is decided, 3.8 seconds later, is the war laid as that step left it. Those who won go on into the ground, and 0.8 seconds later the eye draws back to the arrows. Such a month has at most one other stop, and not one that is a raid on his own sky (that takes six seconds): over whole
wars its tour takes 6.0 to 8.7 seconds, where the same months take 14.6 in the middle and up to 18 without it. What is left out is on the month's card, as ever. SKIP, or the space bar, ends it at once. Attackers he has never seen come out of the ground they come from, without a flag
over them. Only with the calm tour and the enemy's moves on, and not in "watch every move".

A landing is seen too (`tc.Map.TrueFightLanding`, 1 as it comes; 0 shows landings as before and leaves the rest): four or five landing craft come in side by side under fire, one of them with a tank, the ramps fall on the sand, the men run out and fight their way up from the beach, and the result
comes 6.6 seconds after SEND THEM IN (5.6 where nobody holds the beach), or at any key or click. Those who won march on from the beach to where the rules have them; those who lost go back to the boats. The beach is one near the place's own town or the army that holds it, so the boats never come far from what they
are there to take. An enemy who lands on the player is seen the same way after END MONTH; such a month then has this one stop only, about 8 seconds. Ten or so coasts have no room for it (Malta, Gibraltar, Crete, Rhodes, Suez): there it is as before. No new model is read: the boats are drawn by the code.
With `trueships` on, a destroyer of the navy that lands lies off the beach (`tc.Map.TrueFightShip`, 1 as it comes; 0 takes only her off): her turrets are trained on the holders, those before her bridge and those behind it fire by turns and are heard, and she leaves as the result is told. She is one of the
map's own ships (the same model, already read), one mesh and one draw more while a landing is seen. The player has her only while a fleet of his own is on the map, and she is there only where she fits on open water, clear of the boats and in the picture: off seven coasts of eight.

A battle at sea is seen too (`tc.Map.TrueFightSea`, 1 as it comes; 0 shows them as before and leaves the rest; it needs `trueships`): when the player sends a fleet at an enemy fleet, the two come together as two lines of the map's own ships, up to five a side, steaming side by side with their turrets
trained on each other. They fire by turns, white columns rise round those who are shot at, a hit is a burst and a fire, a turret that is hit is silent from then on (Brian's own word of 26 December), and those the rules say were lost heel over and go down (at most three a side are shown, the largest first). The result comes 5 seconds after SEND THEM IN, or at
any key or click; the last of them sinks behind it, and then each fleet lies where the rules have it. In a harbour the attackers steam past those at anchor. Where the shores leave no room for two lines (a few narrow straits), or none of the enemy's ships are known, it is as before. A battle he commands
himself is not shown again. The fleets change places behind smoke: a bank of it gathers over each fleet where it lies and over both lines, is thickest after half a second, and as it thins the lines come out of it; the same again as they go home, about eleven seconds on, and then the picture is clear. The ships are the map's own models, in one mesh for each ship and one for its wake while the battle is seen, and gone after it.

What was destroyed stays destroyed until the month ends: a tank or lorry that burned out is missing from the army that lost it when that army stands or marches afterwards, and stands there again (its ranks filled up) when the new month is laid. What an army leaves behind goes in a last cloud of its own smoke,
and an abandoned camp is set on fire by those who leave it; nothing sinks into the ground. Landing craft and their destroyer come out of a smoke screen, which hides them again as they leave; the destroyer lays the fleets' own wake; a man who falls in the water goes under.

It is not in runs of pictures or steps unless `-TheaterFightLook` stands beside it, so every other step file and its timing stay as they were.

`-TheaterTrueFight=0` takes it off for one launch, `-TheaterTrueFight` puts it on, whatever the row says.

## Pictures: two launches, about 6 minutes
Both with `-TheaterSteps=Tools/map_feel/truefight.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterFightLook`:

| | Words beside it | Looks |
|---|---|---|
| 1 | `-TheaterTrueFight` | the attack, new |
| 2 | `-TheaterTrueFight=0` | the attack, as it is |

## Pictures of the enemy's attack: two launches, about 4 minutes
Both with `-TheaterSteps=Tools/map_feel/truefight-month.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterFightLook` (it needs the step `end-month<TAB>watched`, which came with the speed thread's work):

| | Words beside it | Looks |
|---|---|---|
| 6 | `-TheaterTrueFight` | Germany's attack on Poland's coast, new |
| 7 | `-TheaterTrueFight=0` | the same month, as it is |

If this part alone does not look right, set `tc.Map.TrueFightMonth` to 0 where it is made (CampaignPlayerController.cpp) and leave the row on.

## Pictures of two landings: two launches, about 5 minutes
Both with `-TheaterSteps=Tools/map_feel/truefight-landing.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterFightLook`:

| | Words beside it | Looks |
|---|---|---|
| 8 | `-TheaterTrueFight` | a landing thrown back, and one on an empty beach, new |
| 9 | `-TheaterTrueFight=0` | the same two, as they are |

If this part alone does not look right, set `tc.Map.TrueFightLanding` to 0 where it is made (CampaignLandings.cpp) and leave the row on.

## Pictures of two battles at sea: two launches, about 5 minutes
Both with `-TheaterSteps=Tools/map_feel/truefight-sea.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterFightLook`:

| | Words beside it | Looks |
|---|---|---|
| 10 | `-TheaterTrueFight` | a battle lost in the North Sea and one won in the Norwegian Sea, new |
| 11 | `-TheaterTrueFight=0` | the same two, as they are |

If this part alone does not look right, set `tc.Map.TrueFightSea` to 0 where it is made (CampaignSeaFights.cpp) and leave the row on.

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
6. (This turns only `tc.Map.TrueFightMonth` to 0.) In the strip of step 003 of launch 6 the ground changes hands before the battle is over; the army that won stands in the new ground all at once instead of marching in; the eye jumps from the battle to the arrows; or the month's look back
   takes longer than in launch 7.
7. (This turns only `tc.Map.TrueFightLanding` to 0.) In the strips of 006 and 012 of launch 8 a boat goes over land, stands in the air or under the water, or jumps; men walk on the sea; the army stands on the beach and at the town at once; or the result comes later than 7 seconds after SEND THEM IN.
8. (This turns only `tc.Map.TrueFightShip` to 0.) In the strip of 006 of launch 8 the destroyer lies on land or over a boat, her guns point away from the beach, a turret has come off its place, she comes or goes with a jump, or her smoke hides the boats.
9. (This turns only `tc.Map.TrueFightSea` to 0.) In the strips of 006 and 013 of launch 10 a ship lies on land, in another ship, in the air or under the water before she is lost; jumps, slides sideways or turns on her heel; her guns point away from the enemy or fire after they were hit; a turret has come off its
   place; ships are gone or there from one frame to the next without smoke over them, or the smoke still hides a line two seconds after the press; the ships of the two sides are in each other's place; a fleet stands twice, or is missing in 008 or 014; the result comes later than 6 seconds after SEND THEM IN; or the log shows a frame over 150 ms within two seconds of the press that launch 11 has not (the ships' models are read then).
10. In the strips of launches 1, 6 and 8 a wreck, a camp or a boat is gone or there from one frame to the next, without a cloud over it.

## Send back
The strips of 006 and 011 of launch 1, pictures 003, 007, 008 and 012 of launches 1 and 2 (JPEG, 90), the `True fight:` lines, and the frame rates of 013 and 014 of launches 3 to 5 with the heat word at each start. The strips of 006 and 012 of launch 8, and of 006 and 013 of launch 10. The strips of 003 of launches 6 and 7, and their `Smooth month:` and `Tour near him:` lines.

## Without the engine
`Tools/map_fight/run.sh` fights the battle by itself (600 times), sends attacks from provinces all over both maps into their neighbours through the game's own code (in every frame everybody stands on dry ground, on its top, out of the houses, and nobody
jumps; nothing is left behind), and runs the player's side of it: the result waits, comes at a key or a click, not at a key or a drag that moves the eye, and the eye goes there and back. Landings are sent in on every coast of both maps the same way: no boat touches the land but with its ramp, nobody stands in the water but beside his boat, and every landing ends where the rules have the army. The destroyer lies on water from bow to stern, clear of boats and fleets and in the picture, with her guns on the holders; `Tools/true_ships/run.sh` turns the turrets of every destroyer model to eight sides. Battles at sea are fought on every sea and in every harbour of Europe and on a third of the world's: every ship floats on open water clear of every other, each salvo comes from a gun that bears and was not hit, and those who go down are the ones the rules say. Then nine whole wars are played by the game's own rules with the player idle, and their months watched as he would: every month in which he was attacked has its worst attack seen, a landing as a landing, also by those he has not seen coming
(`-Blind`) and by a flag seen from afar (`-Dim`), no army stands in new ground all at once, and the look back is never longer than it was. Under a minute once built, and most of another where the rules have changed.
