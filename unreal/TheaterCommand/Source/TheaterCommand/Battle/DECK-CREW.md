# The crew on the deck (rows `deckcrew` and `flyDeckCrew`; battle stations: `crewstations` and `flyCrewStations`)

Release 2, 25 December 2026. The owner that day: "What about soldiers on deck", "Should they be jumping off if going down?", "lets make the sailors look more detailed when up close". Both rows are ON for the update of Saturday 26 December: the owner's pick of 25 December, 13:49Z, "Add the living sailors", on the card "Add living sailors to the ships in your WW2 game?" (they stay only if they look right and battles stay smooth on the MacBook Air).

At sea: `deckcrew`, `-TheaterSeaDeckCrew=1`, only with the finer ships (`-TheaterSeaFineShips=1`); without them it is refused with a line in the log. In the air battles: `flyDeckCrew` on the Battle rules card, `-TheaterAirDeckCrew` / `-TheaterAirNoDeckCrew`, only with `flyFineShips`.

## What was wrong

The ship modeller stood 8 to 328 figures on every finer ship (4,285 on the 44), each at his work, but as part of her steel: they never move, and only a ship in the nearest form has them (two at most). Every ship past those had empty decks. The men in the water after a sinking came from nowhere.

## What the game does with a row on

- **At work.** Every figure is a living man at the same place with the same job: gunners at the light guns' sights, loaders with clips, lookouts with glasses, officers on the bridge, men who walk the deck. The still figures are left out of the near form. When a light gun fires, its own crew serve it and the others stand ready with a round in hand.
- **Struck.** The men near the hit go down, some for good; the rest duck and get up again. Two teams run hoses to the fire, by the ladders, and stay at it while it burns. A shell on a main turret's roof is told as that (`Happening::Roof`, `Crew::StrikeRoof`): the men of the light gun up there fall, wherever the turret points, and the gun with them (`GunOut`), and the hoses go to the deck beside it. Until 26 December they stood to their gun on a turret that was blown in.
- **Water from a shell** (only with the row `seadrench`, `SEA-GRAND.md`). A miss close beside her throws a column 20 to 75 m high. The men its water comes down on crouch until it is over (`Crew::Water`), and those who stand farther off, up to one and a half times its height, for a moment. A man in a gun's seat stays there, three in four at her sights do, and half of those who run. Nobody is hurt or goes anywhere for it.
- **Room to duck** (26 December, after that night's update). A man who crouches with his arms over his head reaches half a metre ahead of his soles and a foot behind them, and in a gun's tub his back or his head came out through her wall: of the 4,285 men 833 had a shoulder or a head in her steel. His crew file now says where he has room (`ducks`: metres ahead of his post and to its right, degrees to the right), found by `stations.cpp` with his body held to her plating line by line (`Tools/ship_crew/ducks.h`), at every way his gun may lie, and clear of the others about him; he steps there as he goes down and back as he gets up (`Post::DuckX`, `Man::Tuck`, `Tucked`). A fourth number, 0, says that he has none: 58 men, who only bow their heads under their arms (`Move::Hunch`) or stay in their seats. 148 are left in her steel, most of them where she was built around them (seats, loaders between a gun and its locker). Whoever is struck down falls as before.
- **Lost.** Everyone leaves by the high side: up the ladders to that rail, over it in a jump or down a rope, and swims clear. Only the men at a rail with nothing but water below, or no more than a ledge of her side, go over, and one at a time from each place; those behind them, and those on a boat deck, on a bridge or in a gun's tub, come down and move up as places fall free, each on a spot of his own. A ship with less than a minute has no order: men go where they are, over either rail, and the rest pour out of her doors, three or four a second, until the sea is in them or her deck is too steep (since 26 December most ships sunk at sea go so: `Show::HullUnder`, SEA-STRUCK.md). More come up from below than stand on deck, as many as the scene will show in the water. Whoever is seen to fall is a man who stood at that rail, up to 12 m along it from where the show has him go (`FromTheRail`): he falls where he stood and swims back over the next half minute; where nobody stood and it would be noticed, no man falls, and one more comes up in the water. A ship whose magazine goes gives nobody time. He falls from the height he stood at in his own time (`SeaSailors::JumpHeight`), whether the show's man is in the sea yet or not, and forty men side by side fall forty ways: some straight down, some off the rail in a stride, some with their legs still going, each leaning a little more the farther he falls (`Crew::Place`). In one pose they hung in the air like dolls.
- They ride with her: list, trim, roll, a part of her that breaks off, a turret that trains with men on its roof.

**Which gun.** Each post in a crew file says which light gun it is of (`gun`, the N of the model's socket `aa.N`), found by `stations.cpp` from where the man stands: 0.4 to 5.2 m behind the muzzle, no more than 2.2 m to its side, below it, facing much as it does. All light guns of the 44 ships have a crew but six of `Cruiser_SOV`'s 20. `AAirStage::LightGunAt`, which gives every burst of tracer a real gun, tells the crew (`CrewGunFires`), and asks how many men still stand there (`CrewAtGun`), so that a gun whose men are down is taken last. A ship never told of a gun (the row for the light guns' streams off) has all her gunners work while she fires, as before.

**At a gun that turns** (rows `seagunsturn`, `flyShipGunsTurn`; `SEA-STRUCK.md`, "The guns turn"). `AAirStage::LightGunPose` says each frame how a gun drawn as a piece of its own lies; `Crew::Lay` takes that and the crew goes with her:
- whoever sits on her or stands on her platform is carried with her exactly (1,254 men);
- the man at an Oerlikon's shoulder rests goes round as she goes, by side-steps a third of a metre long, and gets down under her as she points above 26 degrees;
- the rest (loaders, the gun captain) stay where they are until she is a quarter to four fifths of a metre round from them, then walk after her, or run where she is far ahead.

How far round each has room is in his crew file (`goes`): every ten degrees, how often 15 cm nearer to her he has to step to clear a tub's wall, a locker or a guard rail, or that there is no room. 143 of the 775 who go on foot cannot go all the way; such a man stops at the end of his ground and waits there with his clip. Where that man is her gunner (22 guns on 8 ships), `CrewAtGun` answers 0 while she points where he cannot follow, so another gun fires.

A gun that has leapt more than 20 degrees since the last picture (a film's cut) has her crew about her at once, also when the stage lays its ships twice in one picture with the clock unchanged. `AAirStage::CrewStandsAtGun` tells whoever films a gun where each of its men stands now, how he faces and how high his eyes are.

**Near the eye.** The men who stand tallest in the picture are drawn in real cloth: a draped jumper and trousers, a sewn life jacket of their navy's kind with its tapes, a hat or a helmet, and one of eight faces with skin, brows and hair. It is what the ground battle's soldiers near the camera wear (`LAND-CLOTH.md`'s ink and file), made for six navies by `Tools/battle_units/cloth_men/sailors.py`. From about 25 to 40 m on by the lens a man is under 50 points tall and drawn as before; no difference shows there. Loose sleeves and a life jacket are thicker than the plain body, so in every move but sitting, climbing and swimming the arms stand a little out from the sides (`ShipCrewMen.cpp`, `ArmsOut`), for the plain men too: the one changes to the other without a jump. What a man holds (a clip, a hose's nozzle, glasses) stays the plain body's. While a navy's file is still being read, or if it or its ink is missing, her men stay plain and the log says so.

**His own camera.** In a sea battle he commands, the wheel stopped 40 m from what he looks at, where a man is some 75 points tall and has no face. Turned on there while he looks at a ship with a living crew, it now brings him alongside her (`SeaDeckEye`, `SeaLiveEye::Keeper`): like a cameraman in a boat that keeps station on her, 20 m off to begin with, 7 m at the nearest, where a man is a third to two thirds of the picture tall. He looks along her deck from a slant, not square at her plating, and a wall round everything of hers, smooth enough to slide along, keeps him a metre off her. The page for his hands is `SEA-LIVE.md`.

At sea the men in the water are the show's as before (`SeaShow::Show::Men`). The crew only says which of its men each jumper is, so the one at the rail and the one who falls are the same; he leaps out from where that man stood to where the show has him go in, at one pace for as long as he falls (over in the first 0.6 seconds, as it was, he was shot eight metres sideways off a ship that had rolled far). Nobody leaps from a rail more than a deck's height over the lowest near it, as a bridge's wing (`RailPlace::bHigh`): as she rolled over, such a man came out of the sky eight metres across her. From a carrier's flight deck they do go.

**Down her side.** As she rolls over, the side that comes up is no wall any more but a slope, and nobody leaps from the rail above it. Once her plates there face up by 27 degrees (`SlopeFrom`), the men at that rail climb over it, sit down on her side and slide down it to the sea (`Man::Is::OnSide`, `Move::Slip`): whoever the show has jump then, and the others each in his own time, sooner the farther she lies over. What they slide on is `RailPlace::Plates`: how far out her steel stands every half metre down from that place at the rail to her bilge, read off her model and evened out. The pace is that of a man on wet steel, by the slope and by how well he holds on (0.34 to 0.50 of his weight), up to 6 m a second. It ends where the sea has him, where her plates turn in under her at the bilge or the stern (from there he falls, still sitting for the first half second), or where she rolls back. `Fleet::Slides` tells the scene where such a man is; the show's own man for him is not drawn until he goes in, and comes up there (`FromTheRail`). A carrier has no such places: her men stand on galleries and a flight deck that reach out past her side. A submarine's tanks are round, so there it begins at a smaller list. A man at a rail with no plates under it slips off as before when the deck is too steep to stand on (`Up.Z` under 0.64).

He goes under as he sits, till his head is gone (`Loose::bGoes`), and comes up out of the sea a second later, a hand's breadth too high and down again (`SeaSailors::StillUnder`, `Aboard::bFromBelow`). Until 26 December every man in the water began with the clip of one who drops in feet first, whose first picture is a man upright with the sea at his soles: a man who had slid down her side stood up on the water before he sank. In a sea battle the show's own man who jumps on his feet still has that clip, since he comes down upright into its first picture; whoever the crew draws (`Fleet::Swim`) goes under as he fell, in the clothes he wore aboard, and has lost his helmet and coat when he comes up. The clip was left to those who fell some way from the end of her plates for half a day more, and they stood on the sea in a swimmer's cap (426.6 seconds into the test battle `3 1 att 14 FRA ITA`). On her side his legs lie out along her plates, first one knee and then the other coming up as his heels feel for a hold (`Slips` in `ShipCrewMen.cpp`): his seat's clip is a man's on a raft's tube and had him on a chair that was not there.

In the air battles nobody else shows them, and the crew's men jump and swim of themselves.

Each man who goes in throws up a splash where he is near enough for it to show (7 points of the picture tall): a filmed column of water as a shell's is, but 1.1 to 1.9 m high, the row `man_over` of `Content/Effects/battle-fx-crew.json`. Only with the filmed columns on (row `splashfilm`); painted in pieces so small they are white ghosts, so without the film there is none. In the wind a column of that height would lie down flat, so the kit reads one more number, `lean`, how much of the wind a filmed column takes (0.12 here; every other row as before).

All of it is looks. Which ship is struck or lost, and how many men are in the water, stay the battle's.

## Where it is

| File | What |
| --- | --- |
| `Content/Models/Ships/Crew/<Name>.json` | Every man's post and the guard rails, read off the near form by `Tools/ship_crew/stations.cpp`, and where at those rails and on all her decks a man has no room by her steel (`steel.h`; `tight`): whoever walks a beat keeps out of those cells, and whoever runs to a fire or to a rail goes round them where he can, and how far round his gun each man can go (`goes`, `mounts`; the guns' measures are `Ships/Mounts/<Name>.json`): the game knows her decks by half metres only, off her middle form, and would stand men in the walls of gun tubs. After a change to a finer ship or her mounts' file, or to the way places are laid along a rail (`LayRail`): run it again. `Content/Data/SeaAboard.json` is then old too (`Tools/sea_aboard/bake.sh`). |
| `ShipCrewCore` | One crew from frame to frame (no engine). |
| `ShipCrewMen` | The sailor's 46 moves, 724 poses, and the rig they are made on (no engine). |
| `ShipCrewFleet` | Which ships' men are seen, how finely, and where each stands in the scene (no engine). |
| `ShipCrewCloth` | A navy's dressed sailor in all 724 poses, and which men of a frame are drawn so, how finely and on which line of the bones' picture (no engine). |
| `ShipCrewDress` | Their drawing: file read and laid out beside the game, one mesh made a frame, instanced on `M_LandCloth`. |
| `Content/Models/Soldiers/Cloth/soldier_<NAVY>_sailor.json`, `T_Cloth_<NAVY>_sailor_*` | The dressed sailor and his pictures. The pictures come in only when their ink is made again: `TC_REBUILD=M_LandCloth`. |
| `ShipCrew` | The drawing: one pose picture a body and size, instanced meshes on `M_LandCrowd`, hoses and ropes as rods, a hose's water as many thin ones: threads that part, lumps and drops (`ShipCrew::Stream`). Within 260 m of the eye, with the fling's film there, only the stream's bright heart is rods and the rest is the effects kit's (below). |
| `AirStageCrew.cpp` | The stage's side: each ship's lie, strikes and loss told to her crew. `Hit`, `Sink`, `Advance` and `LayFine` call it. |
| `SeaDeckEye` | The camera beside a deck: what a model gives for it (`ShapeOf`: her wall, her rail, where her men stand) and the view (no engine). `AAirStage::BesideShip` hands the shapes to the scene. |
| `ShipFineCore::LeaveOut` | The still figures taken out of a near form. |
| `SeaBattle` `TellCrews`, `FromTheRail` | The show's leaving ships told to the crews, its jumpers begun at the rail, and their splashes. |

A figure's points in a ship's near form are named by number in her crew file. If the form is another one than the file is of, the count of points differs, the figures stay and the log says so.

## Battle stations

Rows `crewstations` (sea battles; needs `deckcrew`) and `flyCrewStations` (air battles; needs `flyDeckCrew`), both ON for the update after Saturday 26 December's: the owner's pick of 25 December, 20:48Z, "Make sailors run to their guns", on the card "Make sailors run to their guns when a ship's alarm rings?" (they stay only if they look right and battles stay smooth on the MacBook Air, else off and the owner is told). In one launch without them: `-TheaterSeaCrewStations=0`, `-TheaterAirNoCrewStations`.

**What one sees.** As a battle opens only the watch is at its posts: the lookouts and officers, three light guns in ten with all their men, one man in four of the others. The rest sit together on the deck, stand and talk, lean on the rail, or are below. The gong rings, and everyone runs to his own post: forward along her starboard side and aft along her port side as navies have it, up her stairs a foot to a tread with his hands on the rails, up ladders a foot to a rung, over the wall of a gun tub that has no gap, out of her doors. There he puts his helmet on and takes up his work. The last man of the slowest ship is there after some 66 seconds, half of the men of every ship within 17.

**When it rings.** At sea with the ship alarm's gong, a second after the battle opens, or at the first contact if that is sooner (`ASeaBattle::TellCrews`). In the air on each ship by herself when the enemy's aircraft are within 7 km of her, or 1.5 km for one that was surprised, her guns not half manned (`AAirBattle::CrewsToStations`). A gun that fires, a hit or a loss calls them too. A ship first seen after it rang is met with her men as far on as they would be.

**The crews' own clock** (`AAirStage::CrewClock`). The quiet before the first shot runs at up to eight times the pace and leaps at the film's cuts. A ship can be seen so, a running man cannot. Until somebody fires no more time passes for the men than for whoever watches; from then on as much as for the battle.

| File | What |
| --- | --- |
| `Content/Models/Ships/Stations/<Name>.json` | Where each man is before the gong and his whole way from there, the doors they come out of, and the few ladders thought of where a post has none of her own. |
| `Tools/ship_crew/ways.cpp` | Works them out off her near form: her steel laid into columns a fifth of a metre wide, her ladders and stairs found by their rungs and treads, her doors by their paint. The files are old after a change to a ship, a crew file or `ShipDecks`; `run.sh` says so. |
| `ShipCrewStations` | Reads them (no engine). |
| `ShipCrewCore` `Cruise`, `Call`, `Runs`, `Clears` | At ease, the call, the run, and walls and ledges as one movement of the whole body, one man after the other. |
| `ShipCrewCore` `Heads`, `Free`, `Next` | The last metre of a ladder, up and down; the men on it a man's height apart; the queue before it. |
| `ShipCrewMen` `Mount`, `Descend`, `Rungs`, `Crest`, `Board`, `Vault`, `Mantle`, `Hop`, `SitDeck`, `Rise`, `Don` | The movements for it. |
| `AAirStage::CrewRuns` | Who is running and where, for a camera that would film them. |

**The hoses' water** starts at the mouth of the nozzle in the man's hands: `NozzleAhead`, `NozzleRight`, `NozzleOver` and `NozzleRise` (`ShipCrewCore.h`) are measured on the drawn man, and `ship_crew_test` holds them against every navy's body in every pose of the move. It flies as thrown water does (`FlightOf`: real gravity, no faster than 16 m/s) and its line bends with the ship's lean where men hold it (`Carried`). From a few metres off thin rods look like needles, and against a fire like black ones, so near the eye the rods end before the top of the arc (`Stream`, `bFilmed`) and `Fleet::End` says where each hose is instead (`Picture::Spouts`). `AAirStage::ShowCrews` hands those to `FBattleEffects::HoseWater`: torn shreds of white water that widen along the arc, drops beside it, a splash where it lands and steam. A shred is seen for a third of the way only and lies along the stream there; one that lasted the whole flight stood across the arc at both its ends. The shreds are sorted up to 4 m nearer than they are, or the flames the water goes into are drawn over its last half. About 150 pieces a hose near by, a quarter of that far off. Held by `Tools/sea_splash` ("a hose").

**Ladders.** `Rungs` is one round of 0.6 m, two rungs, and his height on the ladder says where in it he is, so his boots and fists stay on the rungs they are on. It ends 0.90 m under a deck, where he goes over into `Crest`: his hands on two grab bars over the ladder's head, one foot on the deck, then the other, and he walks. The bars are drawn with the ladder (`ShipCrewFleet`), also over a ladder of hers whose own bars end at the deck. Where the ladder leads over a rim at least 0.62 m high (a tub, a platform with a bulwark) there are none: from 1.40 m under it he goes into `Board`, both hands on the top rung, one leg over and then the other. Down a ladder it is the same the other way round, his back to the drop first. Two men on one ladder are at least 1.65 m apart, nobody starts up one that others come down, and those who wait stand in a line before it; after 20 seconds of waiting a man goes all the same.

**Over a wall.** `Vault` takes a second and a half: both hands on the rim, the right leg over it with the knee out to the side, a moment astride with his seat on it, the left leg, and only then the drop. The pose is made for a wall of 1.05 m and a step of 0.6 m; a higher or a lower one, or a wider step, moves him as a whole (`HighAt`, `AcrossAt`), so that at the rim it is always the same. For this he has to know where in the step the wall stands, 0.2 to 0.3 m off its middle on one in five: the number with the stretch "over something" in the stations files (`Stretch::Edge`). Where the floor inside lies less than 0.6 m under the rim he climbs up onto it (`Mantle`) and does not sit. The next man starts when the one before him is off the rim.

**Who stays at his post.** Whoever has no way there that a man could go: side galleries of carriers close under the flight deck, tubs on the roof of a turret, and a post with only one place to come from. 416 of 4,285 men on the 44 ships.

**Known.** On submarines a man or two run through the conning tower's steel on their way, seen only from close beside it. Doors open when the first man comes; before the gong they are shut where the ship's model has a door leaf there.

`battle_stations_test.cpp` (in `run.sh`) plays it on every ship: all men at their posts in 75 seconds, nobody at a gun without his helmet, nobody stuck or in another man, men on a ladder a man's height apart, a bar for each hand over every ladder's head, struck and lost on the way there. `ship_crew_cloth_test.cpp` holds the movements themselves: always a hand and a foot on the ladder, no limb through a wall's steel on six kinds of wall, never without a hand on the rim before both legs are over.

## What it costs

At most 640 men are drawn, the nearest 150 with all their detail (about 1,400 points); then about 520 points, then 100, and none under 4.6 points of the picture tall, which is some 450 to 650 m off by the lens. A crew out of sight costs nothing; one that comes into sight is played on from what befell her.

In cloth at most 5 men at the finest size (some 23,000 points), 20 at the next (8,000) and 60 at the third (2,600). With no ship within 40 m of the eye it is nobody and costs nothing. `tc.Battle.CrewCloth 0` draws every sailor plain within the same launch, to price it.

In the cloud, one frame of some fifteen ships before the eye takes 0.07 to 0.18 ms on the game's thread, and a navy's pose pictures 21 MB. What the Mac's chip takes is not known yet.

Two moments fall in one frame: a hit, when her fire party is picked, and her loss, when every man looks for his way to the rail. On one cloud core a hit takes 1.4 ms on average and 3.7 at most, a loss 6.6 and 22 (Yamato 15). Until 26 December they took about twice and one and a half times as long (Yamato's loss 44), for the same men on the same ways: a way's corners are now asked once for all who come by them (`Field::Hop`), and no way is looked for farther than it is read.

## The tests

`Tools/ship_crew/run.sh`, both compilers and the address checker: the crew files against the ships, every man of all 44 ships through a battle (on a deck, no leaps, no man stuck), that nobody who goes over falls through a deck of hers, stands on a ledge of her side to do it, or (but for a man in 25) waits inside another, that as she rolls over the men at her high rail slide down her plates (on them within 1.6 m, no faster than 6 m a second, from the first list to the sea or the end of the plates) and the scene is told where each one is until he is in the sea, that the loaders at the gun that fires work and the others wait, that with every light gun swinging to and fro for half a minute each man on a gun is where it has taken him, the gunner at his rests, the loaders about her and nobody inside her or outside a guard rail, the picking of who is drawn, every navy's dressed sailor in every pose against the plain one (no farther out than 0.2 m) and who is drawn so in a crowd of 140, and the show's jumpers leaving by the side the crew gathers at. `Tools/ship_fine/run.sh` holds the leaving out of the figures. Not held anywhere in the cloud: `ShipCrew.cpp`, `ShipCrewDress.cpp`, `StraightMesh.cpp`, `AirStageCrew.cpp` and the scenes' calls, which need Unreal.

`deck_eye_test.cpp` (in the same run) flies the camera beside every one of the 44 ships while she rolls and turns and his hands are thrown about: never nearer to her than its wall, no jolt, men in the picture where he begins. `Tools/sea_live/run.sh` plays whole battles with it (the manner `deck`): in and out by the wheel, past other ships, as she is struck.

Drawn in the cloud: `Tools/ship_crew/crew_moment.cpp` writes the men of a moment for `Tools/fleet_sea/look`.

## On the Mac

`Tools/ship_crew/mac/crew.drive.txt` with `Tools/sea_live/mac/line.json` (`-TheaterSeaLive=`, `-TheaterSeaLiveDrive=`, `-TheaterSeaLivePictures=`) plays a battle by itself and takes 16 pictures: 01 as it opens, 02 from 40 m, then alongside a ship (03 to 06, and in the fight 09 to 11), off her again (07), riding her (08), the film (12 to 15) and the end.

Right:
- the two ships nearest the camera have no man twice: no still figure beside a living one;
- men stand on the deck, not in it or over it, also as she rolls and as she lists; the ones on a turret's roof turn with it;
- after a hit two lines of hose run to the fire and water plays on it, a jet that breaks up, not a white tube;
- on a ship that goes down slowly a crowd stands at the high rail and thins as men go over, and the splashes are under that rail, no higher than a man, upright and gone in a second and a half;
- pictures 03 to 06 and 09 to 11 stand close beside a deck, 04 and 10 with men a third of the picture tall or more, none of them inside a hull or with the sea racing by;
- with the camera at a gun, 5 to 15 m off, the men have woven cloth, tied life jackets, hats and faces, no two neighbours the same; going out past 40 m nobody seen to change;
- one gun of a row fires: the men at it hand it clips, those at the next stand and wait;
- with the turning guns on too, a gun that follows a plane takes the men in its seats with it, the man at an Oerlikon's rests steps round behind it with his hands on it, and the loaders come after; as the film cuts to a gun its men are already about it;
- the log says "a living crew on every finer ship's deck" and, for each navy, "Ships' crews: the ... sailor read and posed".

Wrong, and the row stays off:
- men white, black or stretched into spikes (the pose picture), or all in one pose;
- a man near the eye who is grey all over or whose cloth is one flat colour (the pictures are not in: `TC_REBUILD=M_LandCloth`), who has two heads or none, or whose clip hangs beside his hands;
- a line "none for ... her figures stay as they are" for any ship;
- men beside the ship as she turns or sinks, or left in the air where she was;
- a hitch of more than two frames as a battle opens or a ship is lost;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.

With battle stations on as well (row `crewstations`), right:
- in the first seconds men sit and stand about the decks of the ships near the eye and few guns are manned; at the gong they run, and within a minute every gun has its men, helmets on;
- on stairs the feet are on the treads and the hands on the rails; at a ladder's head the hands are on two bars; over a gun tub's wall a man sits astride for a moment, and one man climbs at a time;
- the running looks the same while the clock runs fast before the first shot, and after a cut.

Wrong, and that row goes off: men who run through walls or in the air beside a stair, a leg or an arm that comes out of a gun tub's wall, a crowd that stands still at a door or a ladder, a gun that fires with nobody at it, men who jump from one place to another at a cut of the film while a ship stays in the picture.
