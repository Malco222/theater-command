# The crew on the deck (rows `deckcrew` and `flyDeckCrew`)

Release 2, 25 December 2026. The owner that day: "What about soldiers on deck", "Should they be jumping off if going down?". Both rows are OFF until the owner's yes on their card.

At sea: `deckcrew`, `-TheaterSeaDeckCrew=1`, only with the finer ships (`-TheaterSeaFineShips=1`); without them it is refused with a line in the log. In the air battles: `flyDeckCrew` on the Battle rules card, `-TheaterAirDeckCrew` / `-TheaterAirNoDeckCrew`, only with `flyFineShips`.

## What was wrong

The ship modeller stood 8 to 328 figures on every finer ship (4,285 on the 44), each at his work, but as part of her steel: they never move, and only a ship in the nearest form has them (two at most). Every ship past those had empty decks. The men in the water after a sinking came from nowhere.

## What the game does with a row on

- **At work.** Every figure is a living man at the same place with the same job: gunners at the light guns' sights, loaders with clips, lookouts with glasses, officers on the bridge, men who walk the deck. The still figures are left out of the near form. When her light guns fire, their crews serve them.
- **Struck.** The men near the hit go down, some for good; the rest duck and get up again. Two teams run hoses to the fire, by the ladders, and stay at it while it burns.
- **Lost.** Everyone leaves by the high side: up the ladders to that rail, over it in a jump or down a rope, and swims clear. A ship with less than a minute has no order: men go where they are. More come up from below than stand on deck, as many as the scene will show in the water. A ship whose magazine goes gives nobody time.
- They ride with her: list, trim, roll, a part of her that breaks off, a turret that trains with men on its roof.

At sea the men in the water are the show's as before (`SeaShow::Show::Men`). The crew only says which of its men each jumper is, so the one at the rail and the one who falls are the same; for his first 0.6 seconds the jumper is eased from where that man stood. In the air battles nobody else shows them, and the crew's men jump and swim of themselves.

Each man who goes in throws up a splash where he is near enough for it to show (7 points of the picture tall): a filmed column of water as a shell's is, but 1.1 to 1.9 m high, the row `man_over` of `Content/Effects/battle-fx-crew.json`. Only with the filmed columns on (row `splashfilm`); painted in pieces so small they are white ghosts, so without the film there is none. In the wind a column of that height would lie down flat, so the kit reads one more number, `lean`, how much of the wind a filmed column takes (0.12 here; every other row as before).

All of it is looks. Which ship is struck or lost, and how many men are in the water, stay the battle's.

## Where it is

| File | What |
| --- | --- |
| `Content/Models/Ships/Crew/<Name>.json` | Every man's post and the guard rails, read off the near form by `Tools/ship_crew/stations.cpp`. After a change to a finer ship: run it again. |
| `ShipCrewCore` | One crew from frame to frame (no engine). |
| `ShipCrewMen` | The sailor's 31 moves, 454 poses, and the rig they are made on (no engine). |
| `ShipCrewFleet` | Which ships' men are seen, how finely, and where each stands in the scene (no engine). |
| `ShipCrew` | The drawing: one pose picture a body and size, instanced meshes on `M_LandCrowd`, hoses and ropes as rods, a hose's water as many thin ones: threads that part, lumps and drops (`ShipCrew::Stream`). |
| `AirStageCrew.cpp` | The stage's side: each ship's lie, strikes and loss told to her crew. `Hit`, `Sink`, `Advance` and `LayFine` call it. |
| `ShipFineCore::LeaveOut` | The still figures taken out of a near form. |
| `SeaBattle` `TellCrews`, `FromTheRail` | The show's leaving ships told to the crews, its jumpers begun at the rail, and their splashes. |

A figure's points in a ship's near form are named by number in her crew file. If the form is another one than the file is of, the count of points differs, the figures stay and the log says so.

## What it costs

At most 640 men are drawn, the nearest 150 with all their detail (about 1,400 points); then about 520 points, then 100, and none under 4.6 points of the picture tall, which is some 450 to 650 m off by the lens. A crew out of sight costs nothing; one that comes into sight is played on from what befell her.

In the cloud, one frame of some fifteen ships before the eye takes 0.07 to 0.18 ms on the game's thread, and a navy's pose pictures 15 MB. What the Mac's chip takes is not known yet.

## The tests

`Tools/ship_crew/run.sh`, both compilers and the address checker: the crew files against the ships, every man of all 44 ships through a battle (on a deck, no leaps, no man stuck), the picking of who is drawn, and the show's jumpers leaving by the side the crew gathers at. `Tools/ship_fine/run.sh` holds the leaving out of the figures. Not held anywhere in the cloud: `ShipCrew.cpp`, `AirStageCrew.cpp` and the scenes' calls, which need Unreal.

Drawn in the cloud: `Tools/ship_crew/crew_moment.cpp` writes the men of a moment for `Tools/fleet_sea/look`.

## On the Mac

Right:
- the two ships nearest the camera have no man twice: no still figure beside a living one;
- men stand on the deck, not in it or over it, also as she rolls and as she lists; the ones on a turret's roof turn with it;
- after a hit two lines of hose run to the fire and water plays on it, a jet that breaks up, not a white tube;
- on a ship that goes down slowly a crowd stands at the high rail and thins as men go over, and the splashes are under that rail, no higher than a man, upright and gone in a second and a half;
- the log says "a living crew on every finer ship's deck" and, for each navy, "Ships' crews: the ... sailor read and posed".

Wrong, and the row stays off:
- men white, black or stretched into spikes (the pose picture), or all in one pose;
- a line "none for ... her figures stay as they are" for any ship;
- men beside the ship as she turns or sinks, or left in the air where she was;
- a hitch of more than two frames as a battle opens or a ship is lost;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.
