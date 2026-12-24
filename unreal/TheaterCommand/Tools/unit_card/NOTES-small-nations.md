# Small countries' own tanks and planes, and worn paint on the unit cards: what to run on the Mac (rows `ownmachines` and `cardpaint`)

Brian, 24 December 2026, of the Greek tank and fighter on the BUILD screen: "What are these? They look old compared to our new onee". ON by the project coordinator's choice of 24 December 2026 (21:42Z). It is NOT Brian's
pick: Brian may say no until Friday 25 December, 8 PM Boston, and then both rows go to false in Release2Ship.cpp. The terms: in Saturday night's update (26 December), and each stays only if it looks right and battles stay
smooth on the MacBook Air. If not, set that row to false and tell the thread "Upgrade small countries' tanks and planes", which tells Brian.

Content step, with the editor and the game closed: `TC_REBUILD=M_LandArmour,M_AirHull`, both already in Saturday's list. M_LandArmour takes in the new tanks' sheets, M_AirHull a tint that leaves bare metal alone (the hull's
edition stays 3, so M_AirHullInk need not be made again for this). No rules bundle changed.
Room: 76 files, about 150 MB, and all of them are drawn: the `.hull` files ARE the painted aircraft, the three pictures beside each are its paint, the JSON files are the shapes far off, on the map and in the land battles.

| Row | What it does |
|---|---|
| `ownmachines` | Some fifty countries shared one plain tank, fighter and bomber. Now each has a machine it really had, in its own paint and emblem: Greece the Vickers tank and the PZL P.24, Finland the Fokker D.21, Sweden the Skoda tank and the Gladiator, China the Polikarpov I-16, Brazil the Stuart and the Curtiss Hawk. Cards, map, land, air and sea battles. The Soviet light tank at Prokhorovka is a BT-7. Only looks: no name, number or rule changes. |
| `cardpaint` | The pictures on the unit cards wear the battles' worn paint, for every country, Germany too. A machine's picture is the old flat one for about a second the first time it is asked for, then the worn one takes its place. |

## Runs already on the night's list that show them, at no extra launch
| Run | Look at |
|---|---|
| `Tools/raise_board/build-screen.steps.txt` | 005 and 006 the German tank, 022 to 025 GREECE (the tank and fighter Brian asked about), 029 America, 033 Sweden, 038 China, 041 Hungary, 047 Romania. The first picture after a war begins (003, 021, 028, 032, 037) may still catch a flat card: the next one must not |
| Prokhorovka, any launch | two companies of Soviet light tanks, now BT-7s |

## Two short runs of our own (about 10 minutes; the first matters more)
1. **Romanian tanks, about 3 minutes.** 23 Skoda tanks attack in June 1942, a battle written for this picture. Live, no side played, four eyes, the game quits after the last:
   `"-TheaterLandTicket=$T/unit_card/scenes/romania-1942.json" -TheaterLandSide=none -TheaterLandSeed=11 -TheaterSpeedLog "-TheaterLandEyes=28/5/1200.5/587/2.6/1172/565/1.2/42,60/5/1317/685/2.6/1290/659/1.2/42,drive-att/80/5/14/2.2/0/40,drive-att/125/6/16/2.4/0/40"`
   (`$T` is the Tools folder, with the folder for the stills as the other `-TheaterLandEyes` runs have it.)
2. **A Greek raid on Finland, 6 to 8 minutes, only if there is time.** First `Tools/unit_card/scenes/small-raid.sh`, which writes a recording beside itself (never shipped; delete it after). Then
   `-TheaterAirBattle=../../../Tools/unit_card/scenes/small-raid -TheaterAirBattleShots=<folder> -TheaterAirRideType=Bomber:GRE -TheaterSpeedLog`. 60 Blenheims, 30 P.24s and 48 Fokker D.21s, about Bremen's numbers.

## `ownmachines` goes off if
1. A tank or plane is grey, black, see-through, lilac or pink, turned inside out, floating, sunk, or has a piece missing (a wing, a track, an airscrew).
2. A small country's machine carries another country's mark (a German cross on a Greek plane), or none where the old plain one had one.
3. In run 2, or in any campaign battle of the night, an airscrew, a gun flash or a burning engine stands beside the plane and not on it.
4. Run 1 falls more than 2 frames a second under Vinnitsa's own live launch, or run 2 more than 2 under Bremen's, at like heat.
5. The log says of one of the new types that its hull or sheet is missing: `P24`, `Gladiator`, `D21`, `MS406`, `I16`, `Hawk75`, `C200`, `Blenheim`; `T26`, `LT38`, `R35`, `Stuart`, `BT7`, `HaGo`.

## `cardpaint` goes off if
1. A card is empty, black, or so dark that the tank cannot be told from the ground of the card; or so bright that the paint is white.
2. A picture is still flat in the second still of the same screen, or a machine stands cut off, too small or off the middle.
3. The BUILD screen opens more than half a second slower than with `-TheaterR2Without=cardpaint`, or the pictures come in one after another for longer than about five seconds.
4. The log says `Worn cards: ... (her flat picture stands)` for more than a type or two.

Right and known: the biplane Gladiator has struts and wires; the rudders of countries like Greece are plain, since the game has no stripes for them; a Greek plane is dusty khaki over a pale belly, darker than the old one.
The new paint has never run in Unreal. What was seen so far are test pictures, whose light differs a little.

## Send back
003 to 006 and 021 to 025 of the BUILD screen, 029, 033, 038, 047, all stills of run 1 and six of run 2 with the nearest planes (JPEG, 90), and the frame rates with the heat word at each start.

## Without the engine
`Tools/unit_card/run.sh` puts together all 149 machines the cards can show, in worn paint. `Tools/air_show/run.sh` flies three raids of small countries with the row off and on (air_own_machines_test): as many fall.
`Tools/land_armour/run.sh`, `Tools/land_kit/run.sh` and `Tools/land_hulk/run.sh` check the new tanks as the battles draw them.
