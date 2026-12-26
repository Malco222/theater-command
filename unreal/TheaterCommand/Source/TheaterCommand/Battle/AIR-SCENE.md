# The air battle's 3D scene (ruling 238: Pearl Harbor and Midway first)

The air battles thread's 3D handoff (`/mnt/project-files/air-battles/3d-handoff.md`, sections 1 to 10) built for the
3D game. The battle is the rules' (`src/battle/air` on the browser branches). This scene draws it, and so does the
battle screen over it.

## The files

| File | What it is |
|---|---|
| `AirSky.h/.cpp` | The day's sky, plain C++: the clouds from `sky.place.cloud` (scattered cumulus, or a deck), laid on a square that repeats round the eye, and the painter that turns their puffs to the eye. |
| `AirShow.h/.cpp` | The flight core, plain C++. Every aircraft of every formation flies as an aircraft flies: banked turns, no turn tighter than 210 m, at most 6 g, no sliding, speed lost in a climb. It also handles the passes and breaks, the guns, the hits, the falls, the parachutes, the flak round the boxes, the bombs and torpedoes, and the ship news when the bombs arrive. |
| `AirFeed.h/.cpp` | Reads the bridge's JSON (sky, views, after card, recordings) into the flight core's terms. Plain C++. |
| `AirDesk.h/.cpp` | The screen's words and clock: the top bar, the aim slip, the near line, the dispatches, the tags, the after card, the orders as `TC.battleOrder` takes them, and the close camera's subject. Plain C++. |
| `AirBattleState.h` | The plain state above, kept out of the actor's header. |
| `AirBattleMarks.cpp` | The strikes on the aircraft (Brian, 22 November): each of the core's hits kept on the aircraft it struck, in its own frame, and laid on its skin as a decal (`M_HitMark`) while it is near the eye. |
| `AirMarks.h/.cpp` | What stands on the ground under a raid on troops, plain C++ (release 2, item 51): the column (`place.marks`), each piece's footprint, a bomb's blast, where a counted hit's bomb comes down on its piece and every other bomb clear of them all, what a hit makes of a piece, a strafing lane and the pass flown down it, the column's light flak's bursts. |
| `AirShowTroops.cpp` | The flight core's half of a raid on troops (item 51): each `air:mark-hit` held until a drawn bomb or a strafing pass's rounds reach its piece and shown then (`MarkHit`), the bombs steered onto or off the pieces, the strafing pass flown (`air:strafe`), the column's flak (`MarkGun`). Plain C++. |
| `AirBattleTroops.cpp` | The scene's half (item 51): the column drawn on the land as copies of its army's models, its fires, wrecks and scattered men, its flak in the effects kit; `AAirBattle::CampaignLiveOn(Kind)`. |
| `AirBattle.h/.cpp` | `AAirBattle`, the scene. It feeds the core and draws what the core says: the planes, the small things, the effects kit, the stage and its ships, the cameras and the sound. |
| `AirBattleScreen.h/.cpp` | `SAirBattleScreen`, the screen. It draws the desk's words and takes the mouse and keys. |
| `AirStage.h/.cpp` | The Oahu and Midway stages (an earlier commit on this branch). |
| `SeaFace.h/.cpp` | The sea's face, plain C++ (the cloud test makes the same): the shore picture (where the water lies shut in, the trade wind's fetch, how open it lies, how far from the edge) and the whitecaps' picture the moving sea reads. |
| `AirGround.h/.cpp` | The stage's ground as painted, plain C++ (the cloud test paints the same): the grass varied and patched with red earth, the sand kept to the water's edge, the shallows darkening into the sea, the runways lifted, the ground split finer near the battle, the yard's paving as worn slabs. |
| `../../../Tools/air_show/` | The cloud test. It plays each recording through the core at 60 fps and checks the flight: g, turn radius, slip, roll, a fall for every loss, two gunners never at one window, the frame time. It also plays the screen's clock and words. `run.sh` builds and runs it; `air_show_frames.py` draws pictures of the flight. |
| `Content/Data/AirBattles/*.json` | The recorded battles, `oahu` and `midway-fleet` (ruling 238), and `bremen-b17` (a B-17 day raid of December 1943 with its Mustang escort, met by Fw 190s, over the board's own land with no stage; Brian's ask of 20 November to compare with the B-17 clip), written by `tools/air-record` on the rules branch `claude/project-thread-2bdb2m`. |
| `Content/Data/Sound/mix.json` | The sound director's mix, read by the scene (it never copies the mix's numbers). |
| `Sounds/Real/*.wav` (17 new) | The air recordings of the approved battle pack: engines by model, guns by calibre, flak, and the falls. Credits are in `credits.json` and `CREDITS.md`. |

## Running it

1. `Tools/build_sounds.sh` brings the 17 new recordings into `/Game/Campaign/Sounds/Real`. Without it the battle plays silent and nothing fails.
2. `-TheaterAirBattle=oahu`, `-TheaterAirBattle=midway-fleet` or `-TheaterAirBattle=bremen-b17` on the command line plays the recorded battle about two seconds after the table is up. The table is hidden while it plays.
3. Adding `-TheaterAirBattleShots=<folder>` takes the art director's pictures and then quits:
   - the flyover: the raid, the target, and the guard when there is one (`00-flyover-*`)
   - the approach
   - the meeting
   - riding a fighter
   - the thick of it
   - riding again
   - the chase view (`05c-chase-view`): his first fighter squadron ridden as a double click takes it, then one step
     along it, the plate reading its second aircraft
   - the ships (the overview cut to the first ship that went down)
   - the guns fire back (`06b-guns-fire-back`, release 2's item 14): 2.5 s after a ship's light guns are first laid
     on an attacker within 1.6 km of her (a battleship or a carrier where the battle has one; at Pearl Harbor the
     first such run fell on a destroyer in a nest), the camera on her, side-on to the line from her to him, the look at
     two fifths of the way from her to him and 4 degrees down: she low in the frame, he high against the sky, her
     streams and the heavy bursts between. The log says "Air battle: guns fire back picture on <ship>". The cloud test
     finds the same moment (Pearl Harbor: Nevada under a Val's dive at 7:03 of the battle; Midway: Kaga under a
     Dauntless's at 6:59). Every other picture due meanwhile waits until it is taken, as one waits for the ships.
   - the fight going on
   - the strike marks (`09-strike-marks`, item 19): 105 s after the meeting, riding the aircraft flying that has been
     struck the most (a cannon shell weighed as three rounds, a heavy shell as six). The log says "Air battle: strike
     marks picture on <model> (key N): ... strikes on it"
   - an ace's marks, when the battle has an ace or `-TheaterAceTest=` gives one (item 44; the art director's two frames):
     `12-ace-close`, 30 s after the meeting, the eye 8 m off his record (his name and first row of marks; a German's
     name and rudder bars), square to it, two metres above and a metre behind; and `12b-ace-chase`, 36 s after, the chase view behind him. The log says "Air battle: ace picture
     ... on key N"; with no ace flying, neither is taken and the log says so
   - the after card

   Each ride leaves its fighter half a second after its picture. For a film of the run, `-TheaterAirBattleRideHold=40`
   stays on the ride 40 s after it (0.5 to 300), so the film follows the fighter through the fight; a picture due
   meanwhile is taken from the ride. So a film run's stills are not a picture run's: they do not go to the art
   director as one.

   In harbour "the ships" is seen from upwind, 55 degrees off the wind, at least 700 m clear of every smoke column over
   a ship struck, sunk or moored within 800 m of her (or 0.35 of the eye's way to her, if more: at 300 m on build 1778 a
   near column out of focus filled 45 per cent of the picture, and the art director's mark is 60 per cent clear, no
   column in the near eye's fade). Where none is clear at 1.6 km the eye tries 35 and 75 degrees off the wind as well,
   then backs off and rises in steps, the nearest clear eye of any of them (the log line "the ships picture in harbour"
   gives where it stood, its heading and whether every column was kept clear).

What else the scene draws for the battle:
- Each sculpted aircraft near the eye turns its airscrews: the blades the model was built with (Battle/AirScrew finds
  them by their paint) are taken out of its near shape and a see-through blur disc turns at each hub, 1.9 turns a
  second as a film's camera sees it (`-TheaterScrewTurns=` tries another), slower on an aircraft falling. Far shapes
  keep their blades standing still (with the Battle rules card's Turning airscrews on, item 62, they do not). A blade is every paint whose name in the file's `paint_names` begins
  "blade" (the newer Kate, Val and Dauntless paint each blade in three), paint 9 in a file without names; a model's
  own painted blur disc (`blur`, `blur_tip`) is taken out with its blades, the turning disc standing in for both.
- Each aircraft goes down the way the battle names it (the air rules' `how`, 11 ways): blown apart, burning, a flamer,
  a wing or the tail torn off and fluttering down, the pilot hit (a dive, no smoke), spinning, a glide on to the sea or
  a belly landing (floating or lying a while), broken up, struck by another's wreck. The battle also says when it
  catches fire, blows apart, strikes and opens each parachute, and the scene keeps to it. A pilot hit and a glide shed
  no debris; a ditching throws a spray, not a bomb's column, and a belly landing dust with no fire.
- Hits survived show on the model in the formation's slot the battle names: sparkles, panels torn away, a puff and a
  trail, or an engine fire in the box that its crew put out.
- A dead engine smokes for as long as it is out (Brian, 20 November 15:29Z: "a lot more dark smoke strains from that
  engine and directly behind it on the tail"): each dead engine its own ribbon from its own nacelle, kinds "fire"
  while it burns, "oil" while it windmills (a liquid-cooled type white "glycol", then after 45 s the "streak", as G1
  has it), "doused" for 2 s when its
  crew put the fire out, then "streak", which never clears, after a fire is out and back in the box too. A kind
  change is a TrailStart on the same key, so the ribbon never breaks. Until the effects thread's rows land the kit
  trails the new kinds as smoke. A streak gives way, as a piece's trail does, when the room is full. Each aircraft
  out carries its dead engines, its airscrews feathered or windmilling, and its soot (0 to 1 over 30 s) for the
  modeller's soot parts when they land.
- Tracers are passed their aircraft's nation for the art director's colours (G2) once the kit takes it, named as
  the kit's rows are (us, gb, de, it, jp, su) from the recordings' USA, UK, GER, ITA, JAP and SOV; any other nation
  is drawn in the kit's default.
- Each bomber gunner lays his own gun (the art director's D6, on the Bremen film: "one gun is one stream", the box's
  streams "a web converging on the fighter", never a starburst). He leads the fighter by 55 to 105 per cent of the
  full lead, slowly changing, and wanders about it, about 0.6 degrees in a power turret and 1.8 with a hand-held gun.
  His gun follows that point about 0.2 s behind and swings no faster than 40 degrees a second in a turret, 50 by
  hand, and he holds his fire while he swings onto a new fighter more than 15 degrees off. The test counts it: no
  more than 1 in 20 pairs of gunners on one fighter lay on one spot, and 99 in 100 of the guns' frames swing at
  under 55 degrees a second (before: 1 in 15, and 145).
- Looking up, the sky is lifted toward a deep blue (the art director: never near black, about 90 to 110 luma graded;
  the Bremen film's zenith read 29, and 43 to 50 with the first lift of 0.3). Light is added on a bowl 9 km round the
  eye, none 12 degrees up and most at the zenith, tinted blue, and its strength grows with the eye's height above the
  low haze (none below 1,000 m, all of it at 7,500 m). Round 18d (the art director, 23:06Z, on build 1786's 1.3: the
  zenith still read 41, 56, 93 against her 50, 100, 150): strength 6, a greener blue (12, 110, 255), a third weaker on
  the sun's side of the sky. "-TheaterZenith=6,12" tries another strength and lowest angle; 0 turns it off. The
  picture run tries 4, 6 and 9.
- From high up the sea's flat sheet ends short of the round world's horizon, and its far edge showed as a hard straight
  line across the sky's foot, the hazed sea under it lighter than the thin-aired sky over it (the art director on build
  1778's Bremen 01: the haze should swallow the horizon). A haze band stands round the eye at 0.6 of the way to the
  edge, in the haze's own colour with the height fog over it as over the sea behind: none where it meets the sea, all of
  it from just under the edge to just over it, thinning to none 7 degrees above. It is the pale band low on the
  horizon of the trade-cumulus brief (item 3), at every height, now that the haze lies over the sky at a third
  (BattleLook::AirSkyBegin's HazeOver, 0.35; it was all of it, and the whole upper frame read as white fog, 217 to 226,
  no blue): the air above the inversion clean and the sky overhead blue. "-TheaterHazeBand=1,0,1" tries another
  strength (its brightness against the haze's; 0 turns it off) and the eye's heights from none to all of it;
  "-TheaterAirSky=,,,1" lays the haze wholly over the sky again.
- A picture run's second ride (05-ride-again, and a film's second ride) rides the other side's aircraft: on Bremen a
  German fighter.
- Past the nearest 16 parachutes, those over 600 m from the eye are left out, the farthest first.
- A ship blown up at sea takes her magazine fire down with her (about 30 s); her oil burns on where she went down.
- A cloud's shadow lies over the highest ground under it by half a metre and 4 m for each metre the ground under its
  points differs, at most 25 m (the pre-check on Bremen and Oahu): on flat land it passes over a flat field's waiting
  aircraft, not above them, and among hills it clears the ground between its points without lifting off a slope.
- A gun's burst sound stops with the gun: a take still playing is faded out when its gunner stops (a crew baled out,
  a target gone), not left to run to its end.
- The stage's ships are each fitted to her real length and beam (AirFeed::HullOf), the kit having one model a class.
- With no stage, the board's land rings are the ground (AirGround::BoardLand, 2 m up): bombs on them are land bombs,
  and aircraft crash on them rather than splash.

Mouse and keys:
- During the flyover, any click or key takes command: its shots end and a short glide brings the battle view.
- Left click takes his group in hand. Shift adds another group.
- Right click on an enemy tag attacks it. Right click on the sky patrols there.
- Drag turns the camera. The wheel draws it in and out.
- H holds, R breaks off, and C switches the close view.
- A double click on any squadron's tag, his or the enemy's, rides behind its leader (the chase view). In the close
  view a click on a tag rides that squadron; left and right arrows step from aircraft to aircraft along it, up and
  down from squadron to squadron (the plate's buttons do the same); Esc goes back to the strategy view.
- Space holds the clock or lets it run. Keys 1 to 4 set the speed.
- Esc answers KEEP FIGHTING (with no question standing, it leaves the close view). Enter presses CONTINUE.

A recorded battle shows the orders strip greyed out: it plays as it was fought.

**The clock (a reversible call, flagged to the design director).** In the 3D scene, ×1 is real time, so the aircraft fly at their true speeds (Brian: "not moving normal"). A battle second is `SKY.scale` (2) real seconds. The run-up and the run home go at ×10, and the clock is held while a question stands.

At ×1 the Pearl Harbor raid lasts about 7 real minutes, with contact about 20 s in. Midway lasts about 5 minutes, with contact about 30 s in.

**The flyover** (Brian's, approved 19 November 2026: before an air battle starts, a short cinematic flyover of both
formations, like generals surveying the field). When the battle's first groups stand, the scene plays up to three shots
on the real clock, cut one to the next, while the battle runs at ×1 under them (`AirDesk::Flyover`, in the cloud test):
- **the raid**, 5 s: the raider's biggest bomber formation, from above and just behind its trailing element (its
  plane furthest back as the shot begins and the two nearest it), so the whole raid stretches ahead of them toward
  the horizon in its vics (the art director on build 1760: the lead three alone did not read as a raid), looking down
  21 degrees at them (13 until the art director on build 1756 asked for 8 more, so the cloud field fills the lower
  half) so the sea or the cloud deck is behind them, near enough that each is about 125 px wide in the 2881 px picture
  (her "about 120"), looking square across at the raid's middle and halfway ahead to it (`RaidLookOn`; the middle
  kept in the group's frame as the shot begins, so the look never hops as a plane drops out). The cloud test holds
  the nearest three to 100 to 160 px and three quarters of the raid in the picture (Midway 9 of 11, Oahu 10 of 12;
  a formation of vics is wider than the lens at that range, so a wingman or two at its edges falls outside). The look
  is drawn back toward the trailing three before any of them would leave the picture: none more than 11 degrees under
  its middle (the bar lies 12.7 under) or 20 to its side (`RaidLow`, `RaidAside`; the pre-check's cure on round 13,
  for raids whose rearmost vic flies on a flank, where the look had turned 30 to 49 degrees off the raid's heading).
  Then the picture holds the three and about half such a raid. The eye pushes
  in from 1.2 to 0.9 of that distance and swings in behind them from out on the side away from the target (the art
  director on build 1750: the planes had been 10 to 15 px specks in a white void). The side is taken on the shot's
  first frame and kept: Bremen's raid flies straight at its target, and its heading wavering by a hundredth of a
  degree had swung the eye 310 m across the raid in one frame;
- **what it comes for**, 4.5 s: from beyond the target, the far side from the raid, pushing in from 2.6 km to 1.9 km
  and down from 650 m to 520 m, the look lifting from the target toward where the raid comes from; over a harbour
  (`place.kind` "harbour") it lifts no further than holds the target 9.5 degrees under the picture's middle, in its
  lower third (the art director on build 1750's Oahu frame, where the hills had pushed Ford Island and the ships off
  the picture's foot: some 10 degrees down at the picture's moment);
- **the guard**, 3.5 s, when the defender has fighters up: the raid's shot, on the guard's lead three (its plane
  furthest ahead and the two nearest it), each about 150 px wide, from 13 degrees above.
Then the eye glides into the strategy view over 2.5 s (0.8 s after a click or key). The screen stands in a film's
frame while it plays, black above and below, with the raid's aim as its title and the line "SURVEYING THE FIELD · CLICK
OR PRESS ANY KEY TO TAKE COMMAND" (13 point, 1.3 times its first size: the art director on build 1750); the frame draws back over the glide and the battle's own screen returns. Each eye is
kept 60 m over the stage's ground. Pearl Harbor (no American fighters up at the start) runs 9.5 s of shots, Midway
(the carriers' fighter patrols up) 13 s. `-TheaterNoFlyover` goes straight to the battle. The cloud test checks the
shots on each recording: the raid and the target shown, 14 s or less; at the raid's and the guard's pictures their
three biggest planes in the picture 120 to 180 px wide, and never fewer than three of the formation in the picture after
each shot's first second; a harbour target in the lower third at its picture; and the eye never jumping within a shot,
never under 60 m, never within 40 m of an aircraft (the formations' trailing planes pass some 85 m from it). The
pictures' moments: the raid 3 s in, the target 2.5 s into its shot, the guard 2 s into its shot.

**The size of the words** (the art director on build 1734: the tags and the running words were small at Brian's
window). Unreal draws its game screen at the window's height over 1080; the battle's screen is drawn 1.25 times that
(an `SDPIScaler` round it, in `ShowScreen`), so it keeps the same size against the window at every size and everything
on it grows together, the dark plates with their words. `-TheaterAirTextScale=` tunes it (0.75 to 2); the UI director
has the last word on the type.

**The cameras** (the art director's notes on the first Mac run, build 1720). Both fill the whole window, whatever its
shape (a camera actor keeps 16:9 and bars the rest; both have `bConstrainAspectRatio` off).
- **The overview** starts 1.1 km behind his own raid and 14 degrees above it, looking along its way (from 2.6 km the
  aircraft were specks). It follows the group in hand, else the fight, else his raid; drag turns it and the wheel draws
  it in and out (120 m to 20 km). For "the ships" picture it cuts to the first ship that went down, 1.6 km off and 24
  degrees above her in harbour, and back to the fight after it. At sea (the art director on build 1734, Midway 06) she
  fills about a third of the picture's width: a 35-degree lens 9 degrees above her, so her smoke stands up over her
  against the sky (`AAirStage::ShipLie` gives her length, bow and harbour), from upwind, looking 55 degrees off the
  wind's way, so her column streams away and across the picture off her (the art director on build 1760: from
  downwind it leaned at the eye, its nearest puffs huge and soft); of the two such eyes the one nearer her beam, and
  on a near tie her sunlit side.
  Depth of field is off in the whole game (the campaign's light trims), so it was not what made that picture soft:
  the scene is drawn at the campaign map's pixel budget (about 1077 by 668 on Brian's 2881 by 1786 window) and filled
  out by Unreal's upscaler. `-TheaterAirSize=85` draws the battle at 85 hundredths of the window's points each way, for
  timing a sharper scene; without it nothing changes. On build 1760 the column was as soft at 85 as at the map's
  budget, for 1.9 ms more of the graphics chip a frame, so the battle keeps the map's budget; the softness was the
  column leaning at the eye, hence the upwind eye.
- **The close view** rides one aircraft: of the group in hand, else one of his own side's fighters closing on what it
  fights within 2.5 km of it, the nearer and the more nearly pointed at it the better, firing first, any after a bomber
  before any after a fighter, and one coming at a bomber head-on most of all, so what it fights is in the picture with
  it or soon will be (`AirDesk::ChooseRide`; Brian on the Bremen film, 20 November: "where are the german fighters?",
  both rides had followed a Mustang and the German fighters showed as specks). The cloud test asks it each second a
  side has a fighter closing on a bomber: its pick on a bomber three times in four or more, none over 2.5 km off (on
  round 18b every time: 125 of 125 seconds at Bremen, 86 of 86 at Midway, 27 of 27 over Oahu); with none such, the busiest of his fighters near the middle of the picture, else the other side's. After 10 seconds on one it moves to another of his, but stays if that
  one is the only aircraft of his still up. A fighter is seen from 22 m behind along its path and 6 m above it,
  looking 80 m past it, so its back, its fin and the tops of its wings face the eye. A bomber is seen from 1.8 spans
  behind it, 0.55 out on the side the attack comes from and 0.45 above, looking 1.2 spans past its nose: the whole
  bomber in the lower middle of the picture, both wingtips inside it. The eye is set from the
  aircraft every frame (never eased toward it, so it cannot fall behind or swing past a turning one); only the way it
  trails is eased, over a third of a second. The horizon rolls a quarter of the bank, never past 15 degrees. A little
  motion blur (0.12). A fall, a straggle or a limp cuts to the next aircraft.
- **The chase view** (release 2; Brian, 21 November 05:52Z: "click on the squadron and then it goes to a view of one
  of the planes from behind so you can watch it. you can then move from one plane to the next if you want to see other
  planes"). A double click on a squadron's tag rides behind its leader, in the close view's camera above; the
  squadron is then his choice, kept to until he steps (no ten-second move to the fight). Its line is its aircraft
  still flying and shown, leader first and on down the formation (`AirDesk::RideLine`); left and right step along it
  and round the end (`RideStep`), up and down step to the last or next squadron's leader, his own squadrons first and
  then the enemy's (`RideSquadrons`, `RideSquadronStep`). When the aircraft ridden goes down the view cuts to the next
  of its squadron still flying, never back to the leader; with none left the view picks the fight again. A plate at
  the top right says RIDING WITH, the squadron's name (the enemy's with its country word), "Aircraft 3 of 12" and
  what it is about (wavering, heading home), with four buttons (‹ AIRCRAFT, AIRCRAFT ›, ‹ SQUADRON, SQUADRON ›);
  tags keep clear of it. While the view picks its own, the plate says THE VIEW FOLLOWS THE FIGHT. It is a view, not
  an order, so it works in a recorded battle too. The cloud test steps every squadron's line round both ways each
  second and checks a fall steps on (on Oahu, Midway and Bremen: 6,546 lines, 71,155 aircraft, 3,622 falls, 0 wrong).
- **The tug-of-war bar** (release 2; Brian, 21 November 05:55Z: "have each sides flag on either end of the bar and
  then have it be like a tug of war in real time so you can see which side is winning the raid/engagement", and
  14:58Z: "Can we put the country flags instead of country names"; the air thread's rule and the UI director's
  ruling of 14:47Z, `/mnt/project-files/ui-director/tug-of-war-bar.md`: "the battle bar is the release 1 card's bar,
  moving"). It takes the place of the strength fill and its start mark at the top middle; HOW NEAR TO BREAKING OFF
  stays under it. His flag at the left end, the enemy's at the right (the table's own, `CampaignFlags`, as the
  release 1 card draws them: 27 by 18, 8 clear of the bar; a plain chip where no table is up). His colour, a brass
  gold (C9A24A), runs from his flag and the enemy's slate (6F7B88) from theirs; they meet at the knot with the
  card's 3-pixel gap, so the side that is winning holds more of the bar, like a front line pushed toward the loser's
  flag. The colours never swap and neither is red. A pale mark at the middle; no ticks, no handle, no words.
  The knot (`AirDesk::KnotOf`) is the running form of the result the battle is judged by: x is the view's
  `sky.score.ratio` (aircraft the defender lost + what the bombs were worth + 10, over aircraft the raider lost + 10;
  1 or more a win), the knot x / (1 + x) from the raider's flag, and a defending player's the mirror (1 / x). Level
  until the first loss; it follows the views as the battle shown reaches them, eased with about 1.5 s of lag on the
  screen's clock (`KnotEase`); once the battle is over it lies at least 0.05 past the middle on the side the stamp
  names (a side that held the field won whatever the exchange said). On the recordings it ends at 0.45 on Bremen (a
  close defeat), 0.91 at Midway and 0.90 at Pearl Harbor. Until the flight core counts the losses the picture has
  shown (the air thread, after the gunnery), it can move up to a fall or two before the fall is seen. The cloud test
  checks it level before the first loss, eased, the other side's the exact mirror, and on the winner's side at the end.
  While the bombs are still to come it shows his chance (26 December 2026, the air battle tester; `KnotToCome`, with
  the plainer screen, row flyClearHud): the count holds only aircraft lost then, and a raid loses aircraft on its way in
  whatever its bombs go on to do. Over Istanbul it lay at a fifth for twelve real minutes under "Your chance now: about
  84%", and the raid was won. Of 751 raids 92 had bar and chance on different sides for 20 real seconds or more, and
  five times out of six the chance was right; now 3. It starts level and eases as ever, as the attack card's bar leans to
  the side the forecast favours; from the first bomb that counts it is the running result. In a fight for the sky
  without bombers nothing else is ever counted, so there it is the chance to the end.

**The aircraft.** A sculpted model (`Content/Models`) has two shapes: its far one (a few thousand points) for every
aircraft, and its near one (tens of thousands) made only for an aircraft within 300 m of the eye, or the one ridden,
and shown until it is 450 m off. The stand-ins have both shapes too (the plain Fighter and Bomber models carry far
parts). The eye is set before the aircraft are drawn, so a cut to a new aircraft shows it at its near shape on the
very frame of the cut. A stand-in (the nation's plain fighter or bomber, sized to the battle's span) wears
its navy's paint where the country's map colour would be: the Japanese navy's grey (A9B19F), and the American navy's
blue-grey (566A78) on the Wildcat, Dauntless, Devastator and Avenger (by either name the recording uses: "F4F" or
"Wildcat", and so on). The army's machines keep theirs. The battle
models' Kate, Val and Dauntless (`battle-models/air/*.json`) are in the same form as `Content/Models`: put there, they
replace the stand-ins with no change to the scene.

**The sea** (the stage). Round the battle, 48 km a side, the sea is a grid of 250 m squares whose colour wanders in
patches drawn out along the trade wind (from about 070, turned with the stage, so off Midway too), 3 km by 1 km and
1.5 km by 600 m (none smaller than two squares across, or the grid would draw it as speckle), and whose surface tilts
up to some 5 degrees, so the sun's
path on the water breaks into glitter; the patches fade out over the grid's last 4 km. Past it, a plain sheet in four
bands. Its colour is the deep blue below (1F577A), with a tighter sun path (roughness 0.2): looking down from 5 km the
first run's sea measured 100 to 118 of brightness, and the art director's mark is 80 or under before the grade.
A stage's land more than 25 km from the battle's aim (`AirStage::LandReach`) is not built: a fight at sea keeps
its own sea. Midway's fleet battle is fought 37.6 km from the atoll (33 km from its nearest reef, the stage's log
line on build 1760), which had stood on its horizon as a bright
lens through the haze (the art director on build 1756's Midway 05); the raid on the atoll keeps it. The
stage's log line says when its land was left out, and how far.

**Falling aircraft.** Every loss hands the effects kit its fall (`AirFall`, kit head 44af184). An aircraft blown apart
throws its debris row at once round the kit's torn fireball. One going down burning or spinning sheds pieces as it
falls (`AirFallMove` every frame, `AirFallStop` when the model is gone). The pieces fade into the ground under the
fight, or in the cloud deck for a fall begun over a drawn tile of it. A blow-up keeps only its two biggest pieces trailing fire and
smoke, because a trail holds about 240 of the kit's 3,000 puffs.

The debris has a room of 700 puffs (`AirShow::DebrisRoom`). A burning or spinning fall leaves 100 of it for the next
blow-up. Past that, a blow-up gets the older torn flame and a burning fall keeps only its trail. In the cloud test,
Midway gives all 32 falls their debris. Pearl Harbor gives 37 of 52 (10 of its 13 blow-ups), at most 685 puffs at
once. On an older kit without `AirFall`, every blow-up gets the older flame and the scene still builds.

**Smoke trails.** The scene lights up to 24 trails at once on the newer effects kit (the one whose `TrailStart`
takes a span), and 10 on an older one. A burning aircraft's own trail comes first: when the room is full, it takes the
place of the oldest piece's trail. In the cloud test at 24, no burning aircraft loses its trail in either battle
(`AirShow::TrailRoom`).

**The table while a battle is up.** The scene keeps the table's lamps and haze as they were, gives the battle the
day's light, and puts all of it back on CONTINUE. The campaign's controller still ticks under the battle. When the
pointer's province changes, the map unfolds its crowds and would stand its pieces again, at the world's origin where
the battle is. So every frame the scene puts away any piece that came back. On CONTINUE the map stands its pieces
again itself, with the crowds folded.

**The sea and the clouds' brightness (the art director on build 1732, 16:21Z, and on build 1778).** The stage's sea
paint (#1F577A, a deep blue: 1.7 times the light of build 1778's #1C4453, whose harbour read 34 of brightness and
grey-teal looking down on the ships at Pearl Harbor against the brief's 50 to 70) stands as it is under a sun up to 20
degrees high and darkens as the sun climbs, to 0.55 of it at 45 degrees and over, its hue kept (`SeaPaintUnder` in
AirStage.cpp): Pearl Harbor's morning sun at 18 degrees leaves it as it is, and Midway's (45 degrees until round 18c,
now 68 up in the east-south-east, bearing 105, for the dive bombers over the carriers at 10:20: the art director's
item 5) keeps the open sea about where build 1770 measured it (47 to 58, near her 55 to 60), a little lighter. The battle's grade takes nearly
half the colour out of the darks, so the paint carries more blue than the picture shows. The clouds' ink is 1.3 times their
paint (`CloudBright` in LaySky): through the grade the sunlit tops read 226 to 231, her mark is 238 to 245 with no more
than about one per cent of the picture at 250 or over, and the paint's top is already 252. The painter paints the
shaded sides, the bases and the shadows that much darker (`Painter::SetInk`), so only the sunlit tops rise: the bases
already pass at 140 to 155 and the deck's troughs at 12 to 18 per cent darker (her 16:31Z). `-TheaterCloudBright=`
tries another.

**The harbour's ground and yard (the art director on build 1734, 16:55Z; the historian's blocks).** Pearl Harbor's
land read as flat blocks in three plain colours with hard polygon bands, and the shallows as a mint band. The stage's
meshes now go through `AirGround::Paint` before they are built (BuildGround):
- the grass is varied in broad patches at two sizes (about 380 m and 140 m), and here and there turned toward the red
  earth of the pineapple fields' paint in patches a few hundred metres across. Over the 6 km round the harbour the
  grass's brightness spreads 5.6 luma, by the art director's measure;
- the sand keeps to the water's edge: a sand point back from it takes the grass behind it, long shore edges get a point
  10 m in, and a large all-sand triangle gets a greener middle by its distance from the coast;
- the shallows' open-sea edge takes the sea's own paint (`SeaPaintUnder` at the stage's sun), so the band darkens from
  the coast into the deep water. Midway, with its lagoon, keeps the band's edge;
- the runways stand 0.8 m clear of the land (Ford Island's strip lay at the island's own height);
- within 4 km of the battle's aim (`Focus`) the land is split until no edge is longer than 80 m and the shallows 30 m,
  each new point painted for its own place, so the mottle and the shallows' fade no longer spread across big triangles
  as stars and wedges (the art director on the first picture, 17:45Z). About 62,000 triangles more, 215,000 in all;
- the shallows fade by how far a point lies between the coast and the band's open-sea edge;
- a shore on sheltered water (the open sea's edge within 130 m: the harbour's natural shores) is the grass to the water,
  not a thin line of sand that read as a drawn outline; quays and seawalls keep their grey;
- the piers' concrete is worn (`Worn`: patches of 6 per cent at 40 m, stains to 7 per cent darker at 16 m), and there
  is no reef inside the lochs (today's mapped shoals there read as mint patches);
- by the quays, piers and seawalls (within 10 m of the works, coming back over 40 m) the shallows take the deep sea's
  paint, since a berth was dredged to the wall; along the natural shores the band's fade wanders in width (its curve's
  power 0.55 to 1.55 on 260 m noise), so it no longer reads as a glow drawn round the land (the art director on the
  second picture, 18:47Z). A sand point back from the coast, by height or past 8 m, fades to the grass as painted there.
Oahu's palette is also darker and less mint (`tools/stages/mesh.py`'s `OAHU_PAINT`: cane #5D7934, pineapple #7D5A3C,
forest #35512A, sand #CDBD95, shallows #3A6E68, reef #6C9E8E, concrete #8F8B83). The mottle finer than the points are apart is the
material's own grain (M_MapSurface's two noise samples at one tile to 1,800 m and one to 260 m, strength 0.28;
`-TheaterGroundGrain=` tries another, 0 for none).

The stage file's `yard` (from `tools/stages/yard.py`, the historian's table of 19 November) draws the 1941 Navy Yard
and Ford Island's seaplane base as grey blocks in BuildWorks:
- Dry Dock No. 1, drained and dark inside its coping, its caisson the steel end on the water. It runs 211° from the
  mouth (the historian's correction), and Pennsylvania, Cassin and Downes lie in it along that line;
- YFD-2 round Shaw, off the beach west of the dry dock where Nevada beached (the historian from three 1941 photo
  captions), Shaw bow west;
- eight shops on their concrete pads by the 1010 Dock;
- the seaplane apron at Ford Island's south end with Hangars 79, 37 and 54. The three stand-in hangars by Ford
  Island's runway are gone;
- Maryland's two 1941 mooring quays at F-5 (kind 4), where today's F-5 pier stands in the map: that pier, its two
  S378 pieces and S382 at F-12 are cut from the works (`yard.py`'s `CUT`), as later than 1941 (Maryland's and
  Raleigh's hulls lay on them).
A block's ground is the highest land under it (a shop's with its pad), and its sides go 4.5 m down (`YardSkirt`), so no
land shows through a pad and none hangs under it (the land falls 3.4 m at most under one). The pads and the apron are
paved as slabs some 10 m square, each a shade of the worn concrete (`AirGround::Paving`, about 140 luma). A ship in a
dock stands on its floor (`DockFloor`: the dry dock's ground and 0.2 m, YFD-2's pontoon at 1.5 m) and goes no lower
however she is hit. The shallows and the reef take an ink without the ground's grain (`WaterInk`).
The cloud test checks that each docked ship lies inside its dock and along it; that no hull (its outline every 5 m)
is on a block, on the land or on a pier's top, the docked ships aside; that the land under each block lies between its
skirt and its top; and that the paving's luma is 134 to 146 with a spread of 3 to 9. Its picture, with the paving:
`AIR_GROUND_DUMP=1 Tools/air_show/run.sh`, then
`STAGE=Content/Data/Stages/oahu.json python3 Tools/air_show/ground_picture.py <out>/ground-oahu.bin harbour.png -1700 -1900 900 200 1.25`.

**The battle look (the 3D builder's, `Campaign/CampaignBattleLook.h/.cpp`).** The scene calls it in five places: the
art director's grade on the scene's own camera (`Grade`, when the eye is made); the air haze, which starts 15 km out
at twice the scene's density (`AirHaze`, after the scene sets its haze, whose numbers it scales); a sky behind the
battle lit by the battle's sun, with the table's other lamps kept out of it (`AirSkyBegin`, once the key lamp faces
the sun); and `AirSkyEnd` on CONTINUE, after the hazes are put back. The two files are the builder's, byte for byte as
built in its 1732. This branch carries a copy only so that it builds alone; on any difference, the builder's own copy
wins. Its switches (`-TheaterBattleGrade=`, `-TheaterAirHaze=`, `-TheaterAirSky=`, and `-TheaterNoBattleGrade` and
`-TheaterNoAirSky` to turn them off) are described in the header.

**The sun** (the art director on build 1750's Midway 05: a hard small disc, its core 25 px or less, the glow back to the
sky's colour within about 150 px, the game-wide curve and bloom unchanged). The table's key lamp is a sun 1.5 degrees
wide, kept soft for the table's shadows, and the sky put all of its light into that disc, some two thousand times the
picture's white, which the bloom spread into a glow 700 px wide. While the battle stands (`AAirBattle::TheSun`, put
back with the table) the disc is the true sun's 0.53 degrees and holds 0.006 of the lamp's light: still near a hundred
times the white, so a hard white disc, its bloom under a hundredth of the white 150 px out. The battle's sky throws the
sun's light forward at 0.75 (Mie anisotropy; the engine's is 0.8). At 0.5, from build 1750 to 1760, the glow spread
so broad that with the sun just out of the picture it washed half the sky white (the art director on 1760's Midway
05: real haze is 0.75 to 0.8, the bright patch kept round the sun and the rest of the sky its blue-grey).
`-TheaterSun=0.53,0.006,0.75` (the disc's width in degrees, its share of the light, the haze's forward throw); the
log says "Air battle: the sun a disc ...".

**The sky.** Each battle carries its day (`sky.place.cloud`, the air thread's `sky.ts`): a cloud deck or scattered
cumulus, with one cloud base and one top. Pearl Harbor and Midway are cumulus days, as history had them: Oahu's
base 940 m and tops 2,060 m, the Mobile Force's 510 m and 1,820 m. A ticket from a rules bundle without the sky draws
cumulus at the cloud table's middle heights. `AirSky` lays the clouds once, on a 44 km square that repeats without a
seam, and draws each cloud where it lies nearest the eye. So there are clouds wherever the fight goes (at Pearl Harbor
most of the fight and the falls are 20 to 32 km short of the harbour). The scene draws them as see-through meshes of
soft puffs, in the effects kit's shape and with the same `M_Highlight`, in two rooms (`AirSky::Rooms`):

- **The near room** (`NearClouds`, 800 puffs) holds the clouds whose near edge is within 4.5 km of the eye across the
  ground, fewer when they would not fit nine tenths of it. They are turned to the eye when it has moved about a quarter
  of a degree at the nearest puff, as soon as it moves after a paint that drew nothing, and, while a drawn cloud's lift
  over high ground is still easing, for each metre the wind carries the clouds. A room with nothing in it waits.
- **The far room** (`Clouds`, 3,200 puffs: a fifth under the painter's 4,000, since the two battles draw about 2,800)
  holds the rest, and the shadows go with it. It is turned only when the eye
  has moved far enough for a far puff's turn to shift its rim by about a pixel (half a thousandth of a radian), or by a
  twenty-fifth of the nearest far puff's distance, whichever comes first; while a far cloud's lift eases, every 3 m of
  the wind's carry. Then the line between the rooms is drawn again from the eye, and both rooms are sent.
- **Why.** On the builder's Mac run of 19 November, Midway stuttered: 9 to 17 frames over 33 ms in five seconds. The
  whole field, 4,000 puffs and 132,000 points, was painted and sent 9 to 16 times a second, on the strategy camera and on
  the chase. Now the far room turns about once or twice a second and the near room, 26,400 points, as often as before.
  The cloud test flies three paths with both and checks that the far room turns a quarter as often as the whole sky did,
  or less, and that under half the points are sent. It also checks, from every test eye, that the two rooms hold
  exactly the puffs, the hearts and the shadows of the whole sky.
- **Order.** The near room is drawn just after the far one (its sort priority 5 over theirs). Every near cloud is nearer
  the eye than every far one, except for a little at the line.
- **Painted aside** (round 11, after the builder's clean Midway run on build 1758: the slowest frame's sky still 24 to
  35 ms, the far turn's paint and send of 132,000 points). The game thread asks the rooms which turn is due and hands
  the painting, and the change into the meshes' points and colours, to a pool thread, on the sky's own copy of the field
  (`SkyAside`, whose ground is a plain copy of the stage's grid, touching nothing of the engine's). The frame it is
  ready, the game thread sends it; no other turn starts while one is painting, so a turn is a frame or a few late and
  both rooms of a far turn go out together. When the eye jumps over 40 m in a frame, and over four times its last
  frame's move (a cut), the turn in hand is finished and sent and the new one painted at once, so a cut never shows
  the last shot's clouds. A glide's eased sweep is not a cut (on build 1760 it was: the flyover's glide into the
  strategy view, up to 100 m a frame, painted 170 to 230 frames at once, each battle's slowest five seconds). A step
  over 3 km is a cut whatever came before (a cut straight after a cut). The game's own glides run far faster than
  that note's 100 m (the strategy view's middle can be 70 km from the flyover's last eye: 700 m a frame), so a turn
  painted aside and shown a frame or three late was painted for an eye kilometres back, and a cloud the eye had
  since flown into could stand across the lens at full strength. So a turn painted aside is given a sweep (the
  pre-check's cure on round 12, `Painter::SetSweep`): eight frames of the eye's step along its way, and each puff
  fades by the lens (1.2 radii to 0.6) by the nearest the eye comes to it along that way. None at a cut. The
  pre-check's glides through cloud went from up to 134 frames with a disc across the lens to none. The battle's end and
  a new sky wait for the turn in hand. `-TheaterSkyAtOnce` paints every turn on the game thread, as before, to
  compare.
- **The log.** Every 5 s, `Air battle sky` gives the near and far turns, the milliseconds of a turn's painting (aside,
  or at once) and of sending on the game thread (the render thread's share of a send is not in it), the most the sky
  took of the game thread in one frame, how many turns were painted at once, how many frames found a turn still
  painting, and the line.

- **How far.** Clouds are drawn out to 20 km from the eye and thin into the haze over the last third of that. A cloud
  within 5 km is drawn with all its puffs, out to 10 km with its bigger ones, and past that with two: its veil and one
  soft lit body, which fades in as the rest fade out, so the clouds run on small toward the horizon with no empty band.
  The painter's room is 4,000 puffs (`MostPuffs`); the three battles draw about 3,100 to 3,300 at most. With no room, the farthest
  puffs are left out.
- **Cumulus** cover about three eighths of the sky: a trade-wind sky (the art director's trade-cumulus brief, 20
  November), sizes on a steep power law, about six in ten 300 to 600 m across as laid, a third 600 m to 1.5 km and one
  in seventeen 1.5 to 3.5 km (even on a log scale within each), so most of the cover comes from the few big ones; in loose streets
  along the wind about 4 km apart, narrower than the clear lanes between them, the bigger ones keeping to the streets
  and the small ones scattered in the lanes a little more. Each is a flat grey base, a lit, lumpy dome 1 to 2.5 times
  as wide as it is tall (a small one flatter all through, a rag and not a ball), a few turrets and a faint veil that
  holds it together (within the body, so it lays no pale disc on the sea; no deeper than 120 m under the base at its
  faded rim, so a flat base stays flat). Tops stop at 0.8 to 0.9 of the day's depth, one broken level under the
  inversion; one big cloud in about twenty is a tower to the day's top. Each leans 5 to 15 degrees downwind as it
  rises; its lee side is softer, thinner and smaller (ragged), its upwind side firm, and a big one has one to three
  grey fractus bits (30 to 75 m, alpha 0.3 to 0.6) at its base level downwind. They drift with the battle's wind.
  Over the target there is a clearing that stays put as they drift: a cloud carried into it thins away, and one
  carried out of it fills in, so the ships or the town stay in sight. Only small clouds stay in it (a few under 600 m,
  none of 1.5 km or more).
- **Light and shade** come from each cloud's shape: every point of a puff is lit as the point of the cloud's rounded
  body it stands for, three parts in four (a quarter from the puff's own lump), and darkened by as much of its own
  cloud as lies between it and the sun (each puff's `Shadowed`, the other lumps' depth along the way to the sun, laid
  with the cloud; up to 0.55 off): one sun on each cloud, a bright sun side and a grey-blue shade side (the brief's
  item 1). The shade side is painted bluer (150, 164, 192) and the base a little darker (122, 130, 148): through the
  grade the old 162, 170, 184 came out a neutral grey. Sunlit tops come out about 242 of brightness, down-sun sides about 165, the base from under it
  150 to 155 with a straight, crisp underside (from above, the dome hides it). The sunlit tops and sides are crisp
  over their outer fifth; the base and the far body stay soft. (The art director, 15:17Z.) A third of each point's
  light is from its own round lump as well, so a small cloud's sunlit cap grades rather than reading as a white
  pearl, and the sun ramp ends at 0.9 rather than 0.85. A lump's edges away from the sun are soft (up to 0.7 of its
  radius), those toward it crisp, and no crisp edge is narrower than about six thousandths of a radian (some six
  pixels). Each puff's ring of 16 is turned by its own part of a side, so no two puffs' corners line up, and its
  lumps are three and two to a turn (five to a turn drew a zigzag of corners). Tops in the previews 230 to 245
  (99.5th percentile), brightest 240 to 249. On a clear day each cloud of 600 m or more lays its
  shadow within 10 km of the eye, down-sun, about 27 per cent darker in the picture than what it falls on (half the
  light off at its middle: the blend is in light, and 27 per cent of light was only 13 of brightness; on the open sea
  of the low picture, 42 to 44 against 57 to 59): on the sea, and over land too (the art director, on build 1722),
  draped over the ground as a soft patch, each point of it laid 25 m over the highest ground under it and its
  neighbours so the hills do not cut through. The shadows are a mesh of their own, drawn before every other
  see-through thing whichever way the eye is (sort -40), so the ground's fires and smoke and the air fight stand in
  front of them (the review: in the clouds' mesh they were laid over the harbour's fires). The haze is Unreal's
  height fog at density 0.00045 and falloff 0.006 from 2 km (the picture tool follows the same formula).
- **Shapes** (round 18c; the art director's item 4, torn fragments in place of soft discs). Where `M_Cloud` is built
  (`Tools/build_content.py`, `build_cloud`: translucent, unlit, two-sided; run `Tools/build_content.sh` once, or
  `TC_REBUILD=M_Cloud`), each puff is one shape from a sheet of 16 the scene paints when a battle opens
  (`AirSky::MakeFragments`, 1,024 px square, about 190 ms on the pool from `Open`, waited for in `LaySky`): 10 cauliflower
  tops with torn lower edges, 4 domes (a far cloud's whole body on a flat underside) and 2 feet (a cloud's one base: a
  slab of lumps, ragged at its ends, never a pill's rounded end, fading upward into the body over it, no seam). The
  sheet holds plain numbers, the shape's light three
  ways (red: the sun to one side; green: behind the eye; blue: ahead, its thin edges bright) and its alpha; the points'
  second texture coordinate says how far the sun is behind the eye or ahead, and their colour is the cloud's light where
  they lie, from the cloud's form, none from the lump. A top is turned so its crisp side faces the sun as the sun stands
  in the picture (give or take a fifth of a right angle); a base stands upright with its underside level, all of a
  cloud's on the cloud's foot, and from under the foot each base's underside is put where the foot is in the picture
  (at most a third of the shape's height off), one line under the cloud, not a stack of saucers. A base under a taller
  body melts up into it (its dome's top and, less, its sides fade), so only its underside is crisp; a base looked down
  on fades as the eye rises over it, and a far body is a base's shape only while the eye is under the cloud's top.
  Every point is lit as the body's near face where the eye's line through it meets the body: white all over with the
  sun behind the eye, dark with the sun ahead, where the shape's bright edges show only on the cloud's own outline
  (inside it a lump's edge is a fold of the dark body); what of the cloud lies sunward darkens the faces seen less as
  the sun comes round behind the eye. A puff's rings are lit at every other point, each one between taking the mean
  of its neighbours (the face's light cost a third of a paint; a paint is back to about 3.5 ms here, and the cloud test
  times the shapes as well as the discs, both under 5 ms). Drawn from shapes a cloud has no veil (it hung by the cloud as a grey ghost seen
  from above). The item 4 mends (the art director on the round 18c sheet): a heap (a cloud whose first puff is its
  foot) draws one foot, centred under it, 0.8 of its width, and its other low puffs as round body lumps lit by their
  height, the cloud's lower third greying down to the foot; a far body drawn as a dome keeps the cloud's own height
  over width (it had been squashed into a lens, and the lenses stacked into shelves); a small cloud stands no taller
  than 0.4 of its width (its lumps floated over its base); its fractus sits on the foot, half of each bit hanging
  under it, to lee, anywhere from near the middle out. From under a cloud, or with the sun ahead, the shape's blue light is the lumps' thickness: dark at a lump's middle, lighter at its rim and in the
  seams, so the underside reads lumpy, never a flat grey cushion; with the sun ahead a big cloud's body is darker
  through its middle with its outline lit through, and a small one (a few hundred metres thick) lit through nearly all
  over. The test picture's sky is brighter toward the sun, as the game's is. A deck's tiles are drawn in shape mode too
  (only a heap's veil is left out; 18c had dropped the deck's tops). Without `M_Cloud` (or the sheet), the soft discs on `M_Highlight`, as before, with a warning in the log;
  the shadows on the sea are soft discs on `M_Highlight` always. `AIR_SKY_PICTURES=1 Tools/air_show/run.sh` draws the
  sheet (`cloud-sheet.ppm`) and eight eyes of each battle's sky, two of them low with the sun straight behind and straight
  ahead; `AIR_SKY_SUN=125,18` gives the stage's sun (Oahu 125/18, Midway 105/68), `AIR_SKY_DISCS=1` the soft discs.
- **A deck** covers most of the sky, with a few holes. It sits 1.5 to 2.5 km under the lowest bombers above 2,000 m
  (the art director). It is moved up or down to that and keeps its thickness. Over the lowest band (1,800 m) it lies
  above the bombers instead, its base 600 m over them. It reads as a floor of cells: each tile darker at its rim where
  it meets the next, with lumps of mixed size over it. A strike at ships keeps a ragged hole over the ships: its edge
  3.6 km out, give or take three tenths, in lobes and longer along the wind, the tiles thinning and breaking up over a
  kilometre across the edge, and a few small scraps of cloud in it, none within 2.4 km of the ships (falls pass
  through the scraps). A deck does not drift (from bomber height its drift could not be seen), so the hole stays over
  the ships.
- Cloud never sits lower than 300 m over the ground under it, so a cloud over a mountain is lifted with it where it
  is drawn: 300 m over the ground under its puffs' hearts, 200 m under their faded rims. The ground is looked at on a
  lattice 120 m apart (finer than the stage's 150 m cells) out past the rims, so no cell under a cloud is missed. As a
  cloud drifts over hills, the lift drawn eases toward the higher of the ground under it and 250 m downwind, up one and
  a half metres a metre of drift and down half as fast, so it rises before the high ground reaches it and never hops. A deck tile lifted so high that it would come within 1.5 km of the bombers is thinned, or left
  out where the mountain stands through.
- **Falls and the deck.** Something falling into a drawn tile ends 150 m under its top puff's middle (halfway, in a
  thin tile), so it is hidden before it ends and nothing pops from view: aircraft, pieces and parachutes alike
  (`DeckAt` in the core gives the tile drawn over a point, its foot and that hiding height, out to the scene's reach;
  `DeckZ` for `AirFall` is that height, or the ground). Through a hole, or under the foot of the tile over it (a fall
  begun under the deck, a torpedo bomber, a low fight, or one come down a hole), it goes on down to the sea or the
  ground, unless it falls into another tile on the way: over high ground, tiles side by side are lifted unlike, and
  each counts by its own foot. Under the deck's laid base no tile reaches, so it is under it for good. A fall's debris
  row sheds only while the fall is over a drawn tile above the height its pieces leave sight; once not, the row is
  let go, so no piece fades in clear air. A fall ends after 400 s at most, a parachute after 1,500.
- **Two effects kits.** The fight in the air uses the effects kit as before. A second kit (`GroundFx`) draws what
  happens under the clouds' base: bomb bursts, crashes, splashes, fires and the stage's oil smoke, and the fight's own
  tracer, hits, flak, trails, debris and torn flames while they are under it (each by where it is, with 50 m either side
  of the base before it changes kits, so nothing flickers between them; a trail carries on in the other kit at its
  full look, as of when its kind began, and does not light again). See-through things are drawn one after another,
  not by depth, so the order follows the eye. With the eye over the clouds' base under it, the ground's kit is drawn
  first, then the clouds, then the air: every cloud between the eye and something under the base hides it. The
  clouds' shadows come before all of them. Under the
  base, the air's kit comes first (what it draws there is above the base, behind the clouds), then the clouds (they
  are the sky behind), then the ground's kit. The order turns 50 m either side of the base.
- The cloud test checks the sky too: the day as read, the heights, the cover (0.31 to 0.45), the clearing kept as the
  clouds drift (when the bombs fall, at the end and two hours on), cloud round the falls far from the target, the room,
  the same sky every time, the far-to-near order and the painter's time (under 5 ms for the worst eye, the least of three middles of 15 paints so that one slow stretch
  of a shared machine does not fail it; 2.9 to 3.7 with the look round's lumps and the shadows over land, about 1.8
  times what it was when the mark was 4 ms). It checks that the shadows are laid apart
  from the puffs (none dark among them; some on a cumulus day). It checks the clearing
  on what the painter draws as well. On a cumulus day no fall or parachute ends in the air. It lays a deck under a
  4,500 m band, a deck raised to the band, a deck over the lowest band, a strike's hole, three kinds of high ground (a
  broad 2,000 m mountain, a steep ridge as steep as the Koolau, a 3,800 m peak) and a ticket with no sky. Over each
  hill, and over Oahu's own ground (the stage's grid, at Kaala and the Koolau's highest), it paints the clouds as the
  wind carries them for 20 minutes: every puff's heart 150 m over the ground under it, its rim 30 m, each cloud's foot
  300 m, and no cloud's lift changing faster than 8 m a second. An eye flying round the harbour for a minute asks for
  no more paints over the island than over the sea. It flies the battle again twice: under a test deck over the sea,
  its hole laid over the middle of where the falls begin (so some falls from above go down through it and the rest end
  in the tiles round it, whatever the day's tiles happen to leave open), and under the lowest band's deck lifted over high ground beside where the falls are thickest, so that tiles side by
  side lifted unlike are where falls are. Every end is judged against the drawn tiles found one by one: in a tile,
  under its hiding height; or on the sea or the ground; never in clear air, nothing left falling in cloud, and no
  debris row shedding in clear air. A third flight puts a sharp step in the deck where falls begin (a tile higher than
  any fall on one side, a thick low one on the other): falls that drift across must end in the low tile, and no plane,
  piece or parachute is left falling inside it. `AIR_SKY_PICTURES=1
  Tools/air_show/run.sh` also draws each battle's clouds from four eyes (one where the battle opens, far from the
  target), steeply down from 5 km, and a deck day, with a small software painter (`air_sky_picture.cpp`). Unreal's light and haze are only
  stood in for there.

**Each day's weather (round 18d; Brian, 21:53Z: "make sure the weather is different and not always cloudy").** The
recording carries each battle's sky from the rules' weather (kind, base, top and cover in eighths), and the scene lays
what it says:
- **Fair, scattered and heavy cumulus differ in character, not only in amount** (the art director, 22:37Z). A fair
  day (cover about 0.2) is small, flat, even clouds, low and few in streets; a scattered day (0.39) is as before,
  drawn from the same numbers so it does not change; a heavy day (0.55 and over) is bigger towers in clusters with wide
  gaps between, darker bases. A clear day has no low cloud.
- **Cirrus and rain** (`LayCirrus`, `LayRainShafts`). A clear day has thin cirrus 8 to 10 km up: bundles of soft
  threads along the wind aloft, fanning out and hooking at their downwind ends, round the target out to 45 km (a fair
  day a little of it, none from 0.32 of cover up). A heavy day (cover 0.45 to 0.55 and over) has up to three grey rain
  shafts under its biggest clouds, 7 km and more from the target and 5 km apart: four crossed soft sheets from inside
  the base to a mist at the ground, lagging upwind as they fall, drifting with their clouds. Neither is drawn in the
  software picture. `-TheaterCirrus=1`, `-TheaterRain=1` ask for them whatever the day; `-TheaterNoCirrus`,
  `-TheaterNoRain` turn them off.
- **The winter deck** (Bremen; the art director, 21:48Z): one lid about 1.8 to 2 km up, its tiles sunk under the top
  so nothing pokes through but the odd cell 100 to 200 m proud; bumps five times wider than tall; finer toward the
  horizon. The lid's underside is unchanged, so its clearance over high ground holds; a base puff hangs at most 170 m
  under its tile's foot.
- **The deck's shade on the ground and sea.** `AirSky::ShadeOf` works out, over the laid square, how much sun each
  point under the deck gets (a 256-square picture: about 0.16 under a tile, full sun through a hole, blurred at the
  edges), read along the sun's ray. The key light carries it as a light function (`M_DeckShade`, from
  `build_content.py`'s `build_deck_shade`; run `TC_REBUILD=M_DeckShade Tools/build_content.sh` once), so the shadow
  falls about 5 km down-sun at Bremen's 13-degree sun, and fades out over the deck's top so aircraft over it stay in
  full sun. The picture repeats past the square (the deck's tiles do too). `-TheaterNoDeckShade` turns it off. Without
  `M_DeckShade` the key light is as before, with a warning in the log.
- **The far deck.** Past 14 km a flat sheet at the deck's middle, out to 600 km, carries the deck to the horizon as a
  smooth pale sheet (from below, its base grey; from over it, its sunlit top). `-TheaterDeckSheet=` sets how solid it
  is (0.4 to 1 by cover); `-TheaterNoDeckSheet` turns it off.
- **Light bounced off the deck.** Over a deck in sun, the aircraft's bellies take light from below off its sunlit top
  (the sky light's lower half, recaptured only when it changes); under it, almost none. `-TheaterBounce=1` scales it (release 2: a sunlit deck under a winter sun throws three times what it did).
- **The sun through the air by height** (release 2; the olive drab read mustard, about 20 degrees of hue warm, on the
  Mac's check). The engine lights every surface with the sun as it reaches the sea, through the whole air: at Bremen's
  13 degrees that is about 1.45 red over green and 0.6 blue over green (the air's scatter and its ozone), which turns a
  green-brown drab mustard; the white star clips, so it hides the cast. The key light now works out its light through
  the air above each point (`bPerPixelAtmosphereTransmittance`), so a bomber at 7.5 km takes about 1.25 and 0.9, and the
  ground keeps its own. `-TheaterAirByHeight=0` lights everything as at sea level, as before. The log line after "the
  sun a disc" says which.
- **The haze over the sea** (release 2; the Mac's check: a white wall, the sea unreadable). Over a stage at sea the
  haze is pale blue (`-TheaterSeaHazeInk=0.44,0.55,0.74`, blue over red by about +15 on the frame) and starts 30 km
  out at 1.2 times the scene's density, so it whitens only at the horizon; over land (Bremen) it stays as it was
  (7.5 km, 2.6 times, its own ink).
- **Land raids' light** (the art director, 23:31Z, on build 1786's tan ground): over land with no stage (Bremen), the
  sun is 6,500 K, not 4,900, and the grade's warm gain is taken off (red and blue gain 1, in sun and under a deck), so
  the sunlit ground reads grey-green (her target: saturation 0.10 to 0.18, blue under red by 5 to 12) and the town
  grey-brown, never orange. `-TheaterKeyWarmth=4900` and `-TheaterLandGrade=red,blue` try others. Pearl Harbor and
  Midway keep their 4,900 K.

## The ships fire back (release 2)

Brian, 21 November 18:06Z: "for the ships being attacked by planes, they can fire machine gun fire and flak guns at
them just like real life". The historian's research is `/mnt/project-files/naval-battles/ship-air-defence.md` (part B
is for the scenes). The battle still decides every loss; the guns only show the fire those losses and misses came from.

- **`ShipGuns.h/.cpp`** (plain C++, shared with the sea battle scene). It holds each ship's anti-aircraft guns as her
  navy fitted them that month (`BatteryOf`: USA, Japan, Britain and the Commonwealth, Germany, Italy, the USSR,
  France, and any other navy's usual small fit, by class bb, cv, ca, dd, ss, ag). The guns change with the war: the
  American .50 calibre gives way to the 20 mm through 1942, the 40 mm comes from late 1942, and the Japanese 25 mm
  doubles and doubles again from mid 1943. The Midway carriers have their own fits. `Gunnery::Fire` lays each crew on a
  plane every frame. The heavy guns (5-inch, 12.7 cm, 4-inch, 10.5 cm and their like) are directed: time-fuzed
  bursts where the plane was going to be, mostly behind it or off to the side, at most four rounds shown a second
  (the nearest ships first). Against a torpedo plane low over the sea, they fire into the water ahead of it, and so
  do the destroyers' and battleships' low-angle main guns. The light guns (.50 calibre, 20 and 25 mm, 1.1-inch,
  40 mm, pom-pom) fire tracer streams from mounts along her decks. The streams come in bursts with their drums and
  clips changed, hose about the plane and walk across it now and then (about 1 frame in 100 on it). A few rounds are
  seen striking. The ships hold fire on a plane their own fighters are going in on.
- **The kills.** A plane the battle says the ships' guns brought down falls under the nearest ship's light guns
  (their streams go on it and a few rounds strike home as its fall begins), or, past them, to one burst of her
  heavy guns. With no ship near, it keeps the one burst it had.
- **The scene.** Streams are the kit's `AirGun` (new rows `air_guns.aa25` and `aa40`: a tracer in three for the
  20 to 25 mm; every round a big tracer, a heavy flash and a puff of smoke for the 40 mm, at about 120 a minute). Heavy
  rounds are `FxKind::ShipGun`: a flash and smoke at her deck (new muzzle rows `ship_aa` and `ship_main`, with no
  dust ring over the sea), the flak firing take after its flash by distance, then the shell's burst (`AirFlak`,
  heavy) or a splash. A ship's light guns of one kind are heard as one battery (the cannon take for 20 to 40 mm, the
  hand-held heavy take for the machine guns). Tracers are in her navy's colours.
- **Proximity fuzes.** `Hull.bProxFuze` hugs the bursts to the plane (part B2). It stays off until the rules give a
  side the `proxfuze` research.
- **The wall** (row `flyShipFlak`, item 98 below). While dive or torpedo bombers are on their runs, the heavy rounds
  shown rise from four a second to what the bearing batteries fire, within counted bounds, and the light streams to
  96, shared between the ships most under attack and nearest the eye.
- The cloud test checks every stream is from her own decks and in reach, at most 1 frame in 5 on the plane, some
  hits and some bursts, and nothing with no ships (Bremen). It prints each ship's guns and the guns that fired.

## Bomb bays and sticks (release 1)

Brian, 21 November 05:44Z: "add working doors in release 1", "have a realistic number of bombs drop from them as well
which you see and hear drop to the ground".

- **The load** (`Show::BombsOf`): B-17 12, Lancaster 14, He 111 8, B-29 20, Betty 4, SM.79 5, Avenger 4, Il-2 4, Nell 2;
  a Kate, a dive bomber and a fighter 1. Any other model by its span: over 25 m 10, over 18 m 6, else 1.
- **The doors** (`Show::Bays`, `PlaneOut::Bay`, 0 shut to 1 open). A level bomber with a stick of two or more opens
  its doors over 2.5 s (`BayOpenS`, eased at both ends: the art director, 06:48Z, motors, never a snap) on the last
  10 air seconds of its run (`BayLead`): a sea raid's view carries the run, and a land
  raid's box is timed from when it comes inside the target ring (`TargetR`, the rules' run is 45 air s there). The
  bombs leave the bay one after another, 0.15 s apart (`StickGap`), from the hinge line, moving as she moves. Doors
  held open 1.5 s after the last bomb (`StickSteady`), then shut over 2.5 s (`BayShutS`), eased, as she rolls into
  the rally turn. A jettisoned stick opens the doors at once and lets go as they come open. A dive bomber, a torpedo
  and a fighter's bomb go at once, with no doors.
- **The run held steady** (release 2; the coordinator, 21 November 13:57Z, from the films of the cut: the bomber
  banked 50 to 60 degrees as the first bomb left; the art director's figures, 14:01Z). A level bomber with a stick
  holds her heading at the drop (`RunHdg`), wings level, until 1.5 s after her last bomb: no bank past 2 degrees
  (`RunBankMost`) from her doors opening to then, in her slot or straggling. Then the box's rally turn: a
  four-engined bomber (two engines or more, or a span of 20 m or more) in her slot banks at most 20 degrees
  (`RallyBankMost`), rolling in no faster than 5 degrees a second (`HeavyRollMost`); out of her slot, 30 at most
  (`HeavyBankMost`). A falling bomber is not held. The flight core's check: "a stick let go wings level, a bomber's
  turns gentle" (at most 3 degrees on the run, 30 ever).
- **The model** (the modeller's batch, `battle-models/game-bay`): B17, Lancaster, He111 and Bomber carry `near.part`
  and `parts` (bay.port, bay.starboard: kind turn, pivot, axis, limits 0 to 85; bombs: the racked load). `TakeBay`
  lifts the doors and the load out of the near shape (sections 2, 3 and 4 of the aircraft's mesh); `Draw` turns each
  door about its hinge by `Bay` x 80 degrees when it has moved, and hides the racked load as the stick's last bomb
  leaves, so that each bomb seems to come out of it. The far shape has no bay: a bomber on its near shape stays on it
  while its doors are open. As her load goes she lifts 0.4 m over about a second (`StickLift`) and is trimmed down
  over the next six. A model without parts is drawn as before.
- **The sound.** The rules' cue for a drop (bomb_stick_01 at the moment it is let go) is no longer played there.
  Each stick's first bomb, as it lands, plays bomb_stick_01 from 0.85 s into the take (its first blast), so the take's
  blasts walk on as the stick lands; one stick take at a time, 1.5 s apart, unless a stick lands at half the distance.
  A bomb alone (a dive bomber's, a Kate's), and any bomb within 150 m, a crump of its own (mix impacts near within
  60 m, middle within 150 m, far past). All after their flash by distance / 343 s (none within 150 m, at most 3 s).
  A falling bomb whose landing is within 400 m of the eye gives its rush, bomb_release (1.76 s, ending at the
  landing; at most one each 0.7 air s), only at the battle's own x1 pace.

## The moving sea (release 2)

Brian, 21 November 05:53Z: "make the water more detailed in the pearl harbor air battle scene".

- **M_StageSea** (`Tools/build_content.py`, `build_stage_sea`; it is new, so `Tools/build_content.sh` makes it on its
  next run). The stage's sea, and the painted shallows and reef over it, keep their colours (the deep paint, its long
  patches drawn out along the trade wind, the shallows' paint); over them the water's surface moves. The ripples
  picture the campaign map's water uses (`CampaignTextures::MakeWaterBumps`, its slopes at four sizes) is read six
  times: a swell (320 and 410 m pictures, slopes from about 50 m down), a chop (64 and 80 m, from about 10 m) and
  ripples (13 and 17 m, from about 2 m), each pair at two headings off the wind (0 and 14, 25 and -18, -40 and 55
  degrees), all travelling downwind at the speed of their waves (8 to 9, about 4, about 2 m/s). The slopes are summed
  in the world's frame over the mesh's own (the patches' tilt stays). Gloss 0.07 near, 0.22 past about 6 km, where the
  waves are finer than a pixel and fold into a broader sun path (`FarDepth`, `FarLean`).
- **Gusts** (cat's-paws and slicks; the art director's notes on v2, 07:20Z): the waves picture the campaign map's sea
  uses (`CampaignTextures::MakeWaves`, its slow unevenness, alpha) laid 2.4 km to a tile across the wind and four
  times that along it (patches drawn out 3 to 5 times along the wind), riding it at 7.5 m/s. In a gust the chop and
  ripples lean up to 1.4 times as much, the water is up to 1.35 times as rough, its paint 0.88 and its specular 0.4;
  in a slick they lean 0.45 times, the water is glassy (0.3 times as rough), its paint 1.12 and specular 0.7. Off the
  sun's path a slick is lighter than a gust by about 6 levels at 4 km up (the stand-in); on it the roughness breaks
  the path into brighter and darker patches (`SlickRough`, `GustRough`, `SlickLight`, `GustDark`, `SlickSpecular`,
  `GustSpecular`). Their edges are broken into fingers some 50 to 200 m across (`GustFingers`, the same unevenness
  600 m to a tile, riding with them; the art director on v3, 08:07Z).
- **The shore picture** (`SeaFace.h/.cpp`, plain C++; `Tools/air_show/sea_face_test.cpp` checks it): worked out when
  the stage is raised (about 0.5 s on Oahu, 0.8 s on Midway) from the stage's land, reef and works, 1024 pixels a
  side over their bounds and 10 km of sea round them. Red how far the water lies from their edge; green how much of
  the whitecaps the trade wind's fetch over open water raises there (under a lee shore few for 2 to 3 km, all past
  about 6 to 10 km); blue how open the water lies to the ocean; alpha how closely land and reef shut it in (Pearl
  Harbor's lochs, Midway's lagoon). A battle fought past the land's reach (Midway's carriers) has the open sea.
- **Whitecaps** (`SeaFace::MakeFoam`, 512 pixels over 160 m, up to 300 whitecaps in rows across the wind about 20 m
  apart, never overlapping, their edges feathered over half a metre): each a short streak across the wind (most
  under 2 m, the largest 3 to 5 m, 2 to 4 times as long as it is deep, `HeadColour` 0.79/0.81/0.82) whose crest runs
  down its length over 1.8 s, only the crest's own line solid white and the foam behind it lacy, with holes
  (`HeadHold` 0.1 s, `HeadLace` 0.08 s, fading over `HeadFade` 1.2 s), and behind that a see-through, mottled,
  faintly aqua tail 2 to 4 times as long (`TailColour` 0.50/0.62/0.62, half see-through at first) that is gone 3 to
  6 s after it. (Two whitecaps that touched in the picture lit a thin white seam where a read between pixels mixed
  their two times, the art director on v3; so they are kept two pixels apart, and each one's time is carried a metre
  out round it.) The tail lies upwind of the head: the crest outruns the foam it leaves (the art director agreed). Read twice (160 and 190 m to a tile, 13 and 17 s cycles), put out of step from place to
  place (`FoamShift`) so the tiles' repeats do not break together. More of them in the gusts, none in a slick, none
  where the water is shut in, few in a lee. From 400 m out they become specks (`FoamNear`, `FoamSpan`): only a few
  break (`FarCount`), each as bright as the share of its pixel it covers (`FarShare`), so they are bright by size;
  none past 4 to 10 km (`FoamFadeFrom`, `FoamFadeSpan`). In the stand-in: low down, 2.7% of the sea more than 10
  levels lighter for the whitecaps and 1.1% more than 30 (v3 as passed: 2.8% and 1.1%); 27 to 40 specks to 10,000
  pixels at 1,500 m (v2's 25 to 31), most about 10 levels over the sea and the biggest 60 to 80.
- **Calm and colour by the shore**: inside a harbour, a loch or the lagoon no swell, the chop at 0.3 (`CalmChop`)
  and no whitecaps, the cat's-paws and ripples stay; its water greener and greyer away from its edge
  (`HarbourColour` 0.06/0.11/0.075, `HarbourShare` 0.85). Under a lee shore the swell falls to 0.3 (`LeeSwell`) with
  the fetch. On a reef flat, within about 300 m of its edge, the chop keeps more than half (`ReefChop`), and a reef
  flat or lagoon is a clearer, deeper turquoise-green over the stage's shallows paint (`ReefColour`
  0.021/0.30/0.26, `ReefShare` 0.6) with darker coral heads some tens of metres across (`CoralRead`, the waves
  picture's slow unevenness 900 m to a tile, still; `CoralDark` 0.45). (The art director on v3: Ewa's reef flat
  read as pale ice.)
- **The surf**: on a reef or shore open to the ocean, a band about 90 m wide over its edge (more on the reef than off
  it), broken into sections some hundreds of metres long that come and go (`SurfRead`: the waves picture's slow
  unevenness and swell, 520 m to a tile, coming in at 2 m/s), white as the whitecaps' heads; inside the break its
  whitewater, lacy, fading over the next 60 m toward the shore (`Wash` 0.55), so the line reads from 1,500 m.
- `AAirStage::MovingSea` sets it up; without the material the sea is drawn still as before, with a warning in the log.
  `-TheaterSeaWaves=` scales the waves' lean, the gusts and the whitecaps (0 still, 1 as made, 1.5 rougher);
  `-TheaterFlatSea` uses the old ink.
- The software stand-in of it (not the engine): `/mnt/project-files/air-battles/scene/round-water/sea-preview.png`
  and `sea-shore.png` (the lochs, the south shore's reef, Midway, whitecaps close).

## Hook lines for the 3D builder

The scene builds and plays without any of these lines. It finds each one by itself (a `requires` check).

**CampaignHUD**, so that the campaign's frame is hidden while a battle is up. Until this line is added, the frame
stays under the battle's screen.

```cpp
// CampaignHUD.h, public:
void ShowFrame(bool bShow) { if (Overlay.IsValid()) { Overlay->SetVisibility(bShow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed); } }
```

(Use the visibility the overlay has now in place of `SelfHitTestInvisible` if it is a different one.)

**CampaignMapActor and CampaignPlayerController**, so that the table stays quiet under a battle. With these lines, its
pieces stay put away whatever the pointer does, and its hover, its tips and its right button stand idle. Until they
are added, the table's hover keeps running under the battle (each province change rebuilds its highlight and gun
lines), and the scene keeps the pieces hidden itself.

```cpp
// CampaignMapActor.h, public:
/** (air battle) While a battle's scene is up, every piece stays off the table whatever the hover asks; cleared, the pieces stand again and the crowds fold up. */
void SetPutAway(bool bAway) { if (bAwayForBattle == bAway) { return; } bAwayForBattle = bAway; if (!bAway) { const bool bWere = bPiecesShown; bPiecesShown = false; SetPiecesShown(bWere); } }
bool IsPutAway() const { return bAwayForBattle; }
// CampaignMapActor.h, private, beside bPiecesShown (a name of its own: ApplyCrowds has a local bPutAway):
bool bAwayForBattle = false;

// CampaignMapActor.cpp, the first line of ApplyCrowds():
if (bAwayForBattle) { return; }
// CampaignMapActor.cpp, the first line of SetPiecesShown(bool bShown):
if (bAwayForBattle && bShown) { return; }

// CampaignPlayerController.cpp, IsTableBusy(): add to what it returns
|| (Map.IsValid() && Map->IsPutAway())
```

The lines already made on this branch:
- `CampaignGameMode.cpp`: the `-TheaterAirBattle` hook, beside the stage's.
- `CampaignSession.h/.cpp`: the public `CallBattle(Function, ArgumentsJson, OutJson, OutError)` for the live battle.

**The live battle.** For a raid from the campaign, call `GetWorld()->SpawnActor<AAirBattle>()->BeginLive(Session, Kind, Target, Ids)`. Kind is "bomb", "superiority" or "ship". This needs land's `battle-bridge.ts` and the air diff (`/mnt/project-files/air-battles/battle-bridge-air.diff`) in the rules bundle.

Under ruling 217 there is no campaign-screen button until the playtester passes the battle. Release 1.6 adds that button, switched off (item 48).

## Packaging

Stage `Content/Data` (AirBattles, Stages and Sound) with the game, as `Content/Effects` is staged. Then `Sounds/Real/credits.json` for the credits page.

## On the first build, look at

1. **Bank direction.** A plane turning right should have its right wing down. If every bank reads backwards, negate `P.Bank` in `AAirBattle::Draw` and in the close camera.
2. **Nose direction and size.** Each model is built nose toward -X and turned half round before its heading. (On build 1720 the close view's aircraft were far and nearly level with the eye, and read as seen from ahead; the stars on the P-40's wings show it was from behind. The close view now looks down on its back from 22 m.) The carrier aircraft (Kate, Val, Dauntless, Devastator, Wildcat) use the sculpted models where `Content/Models` has them; so do the Hellcat, the Me 262 and the C.202 wherever a battle names them (by those names, or "F6F", "Me 262", "C.202", "MC.202"). The Me 262 has no airscrew (the airscrew test passes a machine whose every engine is a jet when none is found). Otherwise each is the nation's plain fighter or bomber, scaled to the battle's span, in its navy's paint.
3. **The tags.** They sit over their formations, his own in cream and the enemy's in muted paper. Tags that would touch join one block: it shows two (the groups in hand, then his own, then the largest) and a "+N more groups" line, never a column. A block moved off its formation keeps a thin line to it. The near line and "x10 UNTIL THE FORMATIONS MEET" are amber on a dark plate; the aim slip and the after card wrap their lines.
4. **The clouds.** They should be white on their sunlit tops, grey under their flat bases, and soft at the edges,
   with no ring of polygon corners. The fight's smoke and tracer over the clouds should lie on them. If the clouds glare
   or vanish against the sky, their brightness is the three colours at the top of `AirSky.cpp`. If they cost too much
   time, `Placing::MostPuffs` sets their room and `Painter(12)` the sides of each puff. Midway should no longer
   stutter: the `Air battle sky` log line every 5 s gives each room's turns (near 8 to 15 a second, far about 1 to 2)
   and the game thread's milliseconds. If the far clouds seem to swim or pop as the eye moves, the far room's measure
   is `Rooms`' third and fourth numbers (0.0005 and 0.04): smaller turns it more often. The sky's painting is now off
   the game thread; `-TheaterSkyAtOnce` puts it back, to compare the log's slowest frame.
5. **Pearl Harbor's ground.** The grass mottled with patches of red earth, the beach a band along the water, the
   shallows darkening into the sea, and the yard's grey blocks with Pennsylvania standing on her dry dock's floor and
   Shaw in YFD-2 off the beach. No pad's edge floating over the land or sunk under it; the paving in slabs, not a flat
   card. If the grain shows as a pattern, `-TheaterGroundGrain=0.15` softens it.
6. **The sound.** Each formation's drone, the bursts by calibre, the flak bursts heard after their flash, and a fighter group's pass within 300 m. The loudness and distances come from mix.json's families.
7. **Round 18d's weather.** Bremen: the deck's shadow on the town and fields, about 5 km down-sun of the tiles, its
   holes' sunlit patches; the deck melting into a pale sheet at the horizon, no bright band under its far edge; the
   bombers' bellies lit a little from the deck below. The `Air battle` log says if `M_DeckShade` is missing. A clear
   day (`-TheaterWeather=0.05`): faint cirrus streaks high up, no low cloud. A heavy day (`-TheaterWeather=0.55`):
   towers in clusters, and two or three grey rain shafts off to the sides.
8. **The bomb bays.** Bremen, the camera near a B-17 box on its run: about 10 s before the bombs, both doors swing
   slowly down (2.5 s, eased) from the belly's keel to hang nearly straight down (80 degrees); twelve bombs leave
   each bomber one after another, each leaving with her speed, dropping away beneath her and nosing down over its
   first 2 to 3 s; the racked load inside gone with the last; she lifts a little; her wings stay level from the
   doors opening until about 1.5 s after the last bomb, then the doors start to shut slowly as she rolls gently into
   the rally turn (no more than about 20 degrees, rolling in over 4 s or so; never past 30). Each bomb leaves from
   inside the bay, between the doors (release 2's Mac check: they fell from the wing), and no bomber banks or twitches
   from the doors opening to the last bomb gone (the cloud test's "a stick let go wings level"). If a door turns up into
   the fuselage instead of down, the sign of the turn is wrong: negate the angle in `AirParts::TurnDoor`'s call in
   `Draw`. If a door swings about the wrong line, the pivot's mapping in
   `TakeBay` (the file's x forward, y right; the shape's nose to -X, right hand at -Y) is off. Then the stick landing:
   one rolling stick of blasts as it walks across the ground, after its flash by the distance.
9. **The moving sea** (release 2). Pearl Harbor from the close view and from the flyover: the harbour and the sea
   outside it should glitter where the sun's path lies on them, the glints moving downwind, small waves over larger
   ones, nothing seen to slide or to repeat in a grid; far off a soft broad sun path, no shimmer. Toward the sun from
   the flyover, the path broken into brighter and darker patches drawn out along the wind that drift downwind (the
   gusts); off it, the slicks a little lighter than the gusts. Low down, on the open sea, short white streaks across
   the wind breaking for a second or two with faint mottled foam left behind them, more in the gusts; from 1,500 m a
   sparse scatter of specks, none pure white; none in the lochs or Midway's lagoon, few within 2 to 3 km of Oahu's
   south shore; a broken white surf line along the reef off Ewa and round Midway's rim, whitewater inside it, the
   reef flats turquoise-green with darker coral heads. Close (40 m): the foam's edges soft, no thin white rims, the
   heads a narrow bright line with lacy foam behind (the art director's checks on v3). The `Stage:` log line gives
   the shore picture's time (about 0.5 s on Oahu); if whitecaps show in the lochs or the surf lies off the reef, the
   shore picture's placing is off: it is now carried on the sea mesh's first texture coordinate (`AAirStage::ShoreAt`,
   worked out on the CPU in doubles), as the world position on the GPU misplaced it on release 2's Mac check (whitecaps
   inside Pearl Harbor, the harbour no greener). Far off, a whitecap flashes white only at its head, never as a slab. If the waves read as too rough or too calm,
   `-TheaterSeaWaves=0.6` or `1.4` (it scales the whitecaps, the surf and the gusts too; 0 is a still sheet). If the
   glitter crawls the wrong way, the reads' heading in `MovingSea` is turned (the waves should run 070 to 250, as the
   patches do). The `Stage:` log line says if `M_StageSea` is missing.
10. **The chase view** (release 2). In any battle, double click a tag: the picture cuts (no swoop) to behind that
   squadron's leader, the plate at the top right with its name and "Aircraft 1 of N". Right arrow: a cut to the next
   aircraft, "Aircraft 2 of N"; left: back. Down and up: the next squadron's leader, his own first, then the enemy's.
   Hold right: the steps go round the squadron and back to the leader. Let one ridden go down: the next of its
   squadron, never back to the leader. Esc: the strategy view. The ‹ and › signs on the buttons come from Courier
   Prime; if they show as boxes the screen's font lacks them. If arrows turn the camera instead, something before the
   screen took the keys (the screen must have the keyboard focus, as for H and C). The picture run's
   `05c-chase-view` shows the plate; tags must not sit on it.
11. **The undersides** (release 2; the art director, 21 November 14:01Z). Bremen, a B-17 seen from below against the
   sky: her belly should read 60 to 90 (of 255) on the frame, a neutral grey with a little sky blue in it, not near
   black (the release 1 cut measures 9 to 19). Round 18d lifts the bellies with the light from the deck below (item
   7); if they still read under 60 on this base, the belly's fill from the sky is short, not the paint. Release 2's
   Mac check read 38 to 41: the sea or deck's bounce is now three times as strong, more with the sun higher
   (`WeatherAt`'s bounce; `-TheaterBounce=` scales it again).
12. **The olive drab** (release 2; the art director, 14:01Z). The same B-17's sunlit upper side should read as a
   green-brown drab, not mustard: saturation 0.15 to 0.25, red over blue by 8 to 20 (the cut measures about 110, 100,
   60, saturation 0.46). If it reads mustard, test in turn: the paint's base colour (the model's drab swatch), the
   sun's warmth on this day's weather, and the grade (the battle's grade may be missing on this base). The game-wide
   curve and bloom stay as they are. Release 2's Mac check found the warmth the sun's, through the whole air: the key
   light now takes the air above each point (`-TheaterAirByHeight=1`, "The sun through the air by height" above); if
   it still reads warm with that on, the model's drab swatch goes to the planes thread (about #4F583E).
13. **The tug-of-war bar** (release 2). Any battle, the top middle: his flag at the left end and the enemy's at the
   right, each about a line of text high, the same flags as on the battle card; gold from his flag, slate from
   theirs, meeting in the middle at the start with a small dark gap and a pale mark at the middle. As the first
   aircraft go down the meeting point slides, smoothly, never a jump; on Bremen it drifts toward his flag (the
   Germans winning) and at Midway and Pearl Harbor it swings well toward the enemy's flag once the bombs land; when
   the stamp comes it sits on the winner's side. No old strength fill, no start mark, no words beside the bar. If a
   flag shows as a dark chip, the table was not found (`AAirBattle::FlagPicture`); if the flags read squashed, the
   brush's size (96 by 64) is off for the picture the table paints.
14. **The ships fire back** (release 2). Pearl Harbor, the camera on Battleship Row once the dive bombers come down:
   short red-orange streams of .50 calibre and the 1.1-inch climbing from the ships' decks (never from the water or
   the land beside them), in bursts with gaps, hosing about the planes and nearly all passing behind them; black
   bursts of the 5-inch higher up, mostly behind and off to the side of the formations; a flash and a puff of smoke
   at a ship's side for each heavy round, the boom after it by distance. Midway, near Akagi or Hiryu as the
   Dauntlesses dive: the Japanese 25 mm in short bursts, its tracer pale yellow-white (Japan's colours in the kit), the
   12.7 cm bursts among the dive bombers. Now and then a few sparks on a plane; a plane the ships bring down starts
   its fall under their streams. If a stream starts off a ship's deck, its mounts are laid by `Hull.Long` and `Beam`
   (the stage's hull sizes, `AirFeed::ReadView`). The cloud test's `ships' guns` lines list what each ship carries.
   The picture run's `06b-guns-fire-back` is this item's frame (release 2's r2d run had none: its ships picture came
   after the raid, or on a carrier already ablaze).
15. **The screen in the close view** (release 2's Mac check: the dispatches covered the ridden aircraft in Bremen,
   Midway and Oahu 03 and 05, a tag sat on it in Oahu 05). Riding any aircraft, no dispatch line and no tag over it:
   the dispatches broken to the room left of it, else laid at the bottom right, else raised above it; the tags stepped
   off it. Their plates darker (the oldest line still reads over white cloud), the tags' and the chase plate's count
   lines in paper, no tags under the after card, and no line said twice while it is on the screen.
16. **The quays** (release 2's Mac check: Pearl Harbor's quays and walls flat tan cards). From 1 to 2 km over the navy
   yard and Ford Island, the quays' and piers' tops paved in slabs about 10 m square, each a little lighter or
   darker, with the yard's patching and stains, the slabs running along each quay (the cloud test's ground line
   counts them, and checks no crack opens between them).
17. **The cuts** (the camera and film director's note, 22 November). At each cut (the flyover's shots, a picture, a
   ride from one aircraft to the next, the jump of the strategy camera, and back to the table) cloud, flak smoke and
   the light start clean on the new shot: no smear or pumping for a frame or a few. The film opens on the flyover,
   with no frame drawn from sea level at the stage's middle first. Each cut calls SetGameCameraCutThisFrame (AirParts::
   TellCut: DrawSky's cut, the close view's cut, the view taken and given back); the eye is aimed once before it
   becomes the view.
18. **Smoke goes into the air** (Brian, 21 November 18:00Z: smoke that fades gradually; the effects kit's 2a200875).
   A flak burst stays dark to about 8 s, then greys, widens and thins, gone by 25 s; an aircraft's explosion cloud is
   gone by 30 s, a hit's puff by 6 s. As it thins it pales into the sky behind it, not into a mid grey: the log says
   "Air battle: the air's smoke pales into the sky behind it, on screen 202, 209, 221" (over the sea; 219, 224, 230
   over Bremen; greyer under a deck). If old smoke reads as a darker or lighter blot against the sky, measure the sky
   behind it and try "-TheaterSmokeSky=r,g,b" (0 to 255) with that measure (AirParts::SkyBehind).
19. **Bullet holes and damage** (Brian, 22 November 04:12Z: "if a plane gets hit make sure the bullet holes and damage
   shows on the wing or fuselage"). Rebuild the decal first: `TC_REBUILD=M_HitMark Tools/build_content.sh`. Every hit
   the flight core shows is kept on the aircraft it struck for the rest of its flight: a machine-gun strike as a stitch
   of three small holes within about a metre, a 20 or 25 mm shell as a plate-sized tear with a hole beside it, a 37 or
   40 mm as a tear a head could go through. Each hole is black, ringed by a narrow lip of torn bare metal that catches
   the light, with soot blown back over the paint round it, its edge ragged. They are drawn on the ridden aircraft and
   any within 400 m (at most 24 an aircraft, 240 in all), and stay put on the skin as it banks and rolls. Look at
   `09-strike-marks`: the marks on the wings and fuselage, none floating off the skin or lying on the airscrew disc,
   none showing through on the far side of the fuselage. A shell's tear may show on both faces of a thin wing (it went
   through). The log's first lines: "Air battle: strike marks: the first kept on ..." and "... the first laid on the
   skin of ...". If the marks are too faint at the ride's distance, say so; their sizes are in `MarkLooks`
   (AirBattleMarks.cpp). The cloud check fitted every hit in all three battles to the aircraft it struck (365 at
   Bremen, 352 at Pearl Harbor, 595 at Midway; ships' hits to the aircraft they name).
20. **Dead engines' airscrews** (the realism audit of 22 November: every airscrew turned on, dead or not). A B-17 that
   has lost an engine, seen near: that engine's airscrew either windmills at about half the others' turn, or, once
   feathered, stands still, its blades edge on to the wind (dark strips from the boss to the tips, the turning disc
   gone). The right engine: engine 1 is the port outer, as the crews counted, and the flight core's trail of smoke
   comes from the same nacelle.
21. **Every parachute** (the audit: only the nearest 16 were drawn). When three B-17s go down together some twenty to
   thirty canopies hang in the sky at once, all drawn: the near ones with their rigging, past 600 m with fewer sides,
   past 2.5 km as a plain canopy and its man. Only past 240 are the farthest left out.
22. **Clouds: a few big ones and many small** (the art director on 2b177386's frames, 22 November 04:16Z: "popcorn:
   one size, even spacing"). On Pearl Harbor and Midway (three eighths of cumulus) the big ones, 1.5 to 3.5 km across,
   are laid first and take half the cover, about a hundred of them in the 44 km square; a few hundred middling ones,
   600 m to 1.5 km, a quarter; and some 1,900 small ones, 200 to 600 m, the rest, most of them gathered round the
   bigger and a few out in the open sky. A small one is drawn out to 34 times its width (a 200 m one to about 7 km),
   so the sky draws 5 to 27 per cent fewer puffs than 2b177386's did. Look at Pearl 01, 02 and 07 and the Midway
   flyover: big heaps with small rags round them and open sky between, not a field of one size. The cloud check's
   pictures are in /mnt/project-files/air-battles/scene/round-r2e/clouds/. Build-ups over Oahu's mountains are not
   done yet.
23. **The paint flat, not shiny.** The aircraft are now painted 0.78 rough with 0.3 specular (was 0.5 and 0.45): the
   P-40's olive drab on Pearl 05 read sand, (198,180,161), where the low sun ahead glanced off its wing. Look at
   Pearl 05 and Bremen 02: olive drab reads olive drab near the art director's matte #555A47, no sand or pale sheen.
   The log says "Air battle: the aircraft's paint 0.78 rough, 0.30 specular." "-TheaterPlaneInk=0.7,0.35" tries
   others (roughness, then specular). The canopies are in the same paint, so they are duller too; say if they read
   as painted over.
24. **Haze over the sea bluer.** Over the sea (Pearl Harbor and Midway) the haze band at the horizon now takes the
   sea's haze, (0.40,0.53,0.76), not the land's, and the air's white dust is 0.6 of the battle look's. The log says
   "... the air's dust 0.60 of the battle look's over the sea". Measure the horizon on Midway 01 and Pearl 02: pale
   blue near (196,212,230), fading over less than a third of the frame, not (215,218,225). If still milky try
   "-TheaterSeaDust=0.4" and "-TheaterSeaHazeInk=0.36,0.5,0.76"; if the sea's far edge shows a line, say so. Bremen,
   over land, is unchanged.
25. **Quays grey; Battleship Row in Measure 1.** Oahu's concrete is a cool grey, 8A8D90 (was the warm 8F8B83 that
   read tan under the morning sun); the pads and aprons too, on both stages. The American ships on the stage are in
   Measure 1: Dark Gray 5-D for the kit's navy grey, and their wooden decks stained Deck Blue 20-B. The log says
   "Stage: Battleship:USA in Measure 1 ...". Look at Pearl 06: the battleships cool dark grey from above, not tan.
   The map's own miniatures keep the kit's paint.
26. **The strategy view on the aircraft.** It now follows the crowd it frames as the crowd moves and eases only a
   jump to another crowd: before, at the clock's x10 it trailed the raid by a kilometre and more, and Pearl 01,
   Midway 01 and Bremen 01 showed empty sky. It also stands at 800 m and 12 degrees down (was 1,100 m and 14). Look
   at 01, 04 and 07 in every battle: aircraft in the frame, a B-17 about 70 pixels across at 1920. The guns fire
   back picture, 06b, frames ship and aircraft with an eighth to spare (was a quarter), 350 m at the nearest.
27. **The ride's log.** While riding, the dispatches show only the last four, at least 34 characters wide beside
   the aircraft ridden. Look at 03 and 05.
28. **The strike at the player's pace** (the realism audit of 22 November, 4.2; the flight core air-r2-core). While
   bombs or torpedoes are in the air, a bomber's doors are open on its run or a dive is going down, the clock holds
   his own pace even before the formations meet and on the way home: the tag reads "THE STRIKE · RUNNING ×1". Five
   seconds after the last of it the clock eases into ×10 over three seconds and the tag goes back to "×10 UNTIL ...".
   Bremen and Midway: the bomb's rush (bomb_release) is heard as a stick falls near the eye, and not while the clock
   runs fast. The rally: the lead drops first, the rest of the box on him, then it turns home on him (the flight
   core's own rally, which replaces the scene's of e01b4c03).
29. **Akagi's column and far bomb carpets** (the effects kit's 01f2dfc7; the art director on Midway 06 and 06b). Midway
   06: a carrier lost to fire stands under a column, black and dense at her deck, leaning downwind and paling browner
   grey as it climbs to some 600 m, never a soft black ball; it is already grown when she is lost. 06b and Pearl 06:
   the ships' 25 mm and 40 mm read as soft amber hoses with a hot head every third round, thinning past 300 m, out by
   2 km and 3.5 km, no near-white. Bremen 01 and 07 and the strategy views: bombs landing far off still show (the kit's
   far form), each where the flight core lands it; near ones as before. Log: none new.
30. **No aircraft shadows past a kilometre** (AS1 of the production lead's battle-scale plan, 22 November). An aircraft
   in the air casts its shadow only within 1 km of the eye (1.1 km before one casting stops); one on the ground keeps
   it to 3 km. Look at the strategy views (01, 04, 07) and the chase: no aircraft should change its shading as it
   crosses a kilometre; if one does, "-TheaterPlaneShadowM=1500" tries a longer reach (the log then says "Air battle:
   aircraft cast shadows within ..."). Read stat unit's graphics time at Bremen 07 with and without
   "-TheaterPlaneShadowM=100000" (every aircraft casting, as before) and give both.
31. **Small clouds from above: no cotton balls** (the art director on a1acb552's frames, 22 November 08:13Z, her first
   mend). Each small cloud (100 to 600 m) is now drawn one and a half to twice as long as it is wide (one in seven to
   2.5; her trim on the r2g sheets, 11:22Z: past 2.5 they read as rice grains), its top two or three bumps, laid along
   the wind with a ragged edge, and far off its one far shape is long the same way, never a round dot. They gather: after one,
   one to five more follow downwind in a short street, with open sea between the clumps and streets; the share of the
   sky they cover is unchanged. Each casts a soft oval shadow on the sea down-sun (out to 10 km, fading over the last
   quarter). Look at Pearl 01, 04, 05c, 07 and 09 and Midway 01, 02, 04, 05c and 07: clumps and streets with open sea
   between, the shadows soft and about 0.75 of the sea's value, no hard edge and no stripes; say if any cloud still
   reads as a round dot. The cloud check's before and after sheets are in the round's `clouds/` folder.
32. **The paint flatter again** (her third mend: the P-40 read sand from above, the TBD neutral). The aircraft's paint
   is now 0.9 rough with 0.15 specular (was 0.78 and 0.3), so the sky's sheen at a grazing look no longer washes it.
   The log says "Air battle: the aircraft's paint 0.90 rough, 0.15 specular." Pearl 05: the P-40's upper wing olive
   drab about 95 to 120, red no more than green, blue about 0.65 of green; Midway's TBD blue-grey, blue 10 to 20 over
   red. If still pale, "-TheaterPlaneInk=0.95,0.08".
33. **Undersides lit by what is below** (her fourth mend: Bremen 09's B-17 wing 20 to 26 over a deck of 227). The
   aircraft alone now take a light shining straight up, the colour of what lies under them: over a sunlit cloud deck
   a near white at 0.67 (the sun is about 7); over the open sea a blue-grey at 0.23; over land a grey-green; none at
   night. It lights only faces turned down and throws no shadow; the sea, ground, ships and smoke keep their own light.
   The log says "Air battle: the light from below 0.67, (0.95,0.97,1.00), over ... (the view down 0.77 bright)."
   Bremen 09: the bellies and wing undersides 80 to 110; Pearl and Midway over the sea 40 to 60, never black.
   "-TheaterUnderLight=1.5" makes it stronger, 0 takes it away.
34. **The sea's haze bluer still** (her sixth mend: the horizon at 193,201,212). The haze over the sea is now
   (0.42, 0.60, 0.88), was (0.40, 0.53, 0.76): blue up some 18 levels at the horizon, green some 10. Midway 01 and
   Pearl 02: the horizon about 196,212,230; the fade still about 29% of the frame. "-TheaterSeaHazeInk=r,g,b" tries
   others.
35. **The strategy view framed by type** (her fifth mend: Bremen's B-17s 145 to 290 pixels, Pearl 01 and Midway 04
   10 to 25 pixel specks). The look settles on the middle of the aircraft near the crowd it follows (those within
   350 m), not on empty sky between groups, and stands off so the middle aircraft is about 70 pixels across at 1920 for
   bombers of 25 m span or more and about 45 for fighters, 250 to 1,500 m away. Each strategy picture writes a line:
   "Air battle: strategy picture <name>: N groups framed, X m off for a middle span of Y m (about Z pixels across at
   1920); of N aircraft shown the nearest ... m from the look, ... within 600 m of it; the eye ... m up." On the
   2881-wide frames a B-17 about 105 pixels, a fighter 60 or more. Send these lines with the frames.
36. **Bullet holes in walking lines** (her seventh mend; Brian, 04:12Z). A burst's first strike on an aircraft lays a
   line of holes walking across the skin: machine-gun rounds 6 to 14, 0.3 to 0.8 m apart, each a dark dot about 6 cm
   wide with a bright bare-metal rim; the same burst's later strikes add 2 or 3. A 20 mm hit lays 2, 0.5 to 1.2 m
   apart, each a 15 to 25 cm star-shaped tear. Flak lays one torn hole with splinter holes round it out to 1.5 m. The
   ride for 09 looks at the side with the most marks, from below if most are underneath. Rebuild the decal first
   (`TC_REBUILD=M_HitMark Tools/build_content.sh`: new Star and MetalColour). Look at 09: lines of small holes, not
   one big tear; none floating or on the airscrew disc.
37. **Two new pictures: a dead engine and the parachutes** (her eighth mend). `<key>-10-dead-engine.png` rides an
   aircraft flying on with an engine out (a bomber before a fighter), the eye on that engine's side, 85 s after the
   formations meet: its airscrew windmilling slowly or stopped edge-on. Log: "Air battle: dead engine picture on ...:
   engine N of M out, its airscrew windmilling (or stopped); the eye on its right (or left)", or "... no aircraft flew
   on with an engine out, so none taken." `<key>-11-parachutes.png` is taken 3 s after three or more open canopies
   first hang within 1.5 km of each other, the eye some 300 m off them: every canopy drawn. Log: "Air battle:
   parachutes picture: N open canopies within 1.5 km of the look, the eye ... m from their middle."
38. **Fires on a ship burn as a ship's** (the effects kit's Burn bOnShip, 08a18f21). Every fire the stage and the ship
   looks light on a ship (a bomb on her deck, her magazine, her end, a look's fire, its beaten-out fire) is told the
   kit as afloat, so however small or low it is it never takes a burning tank's look. Look at Pearl's and Midway's
   ships picture (06): deck fires with a ship's column, no squat tank-fire shape on a deck.
39. **Fuel balls** (the effects kit's FuelBall, the art director's head D). An aircraft flown into the ground (not a
   belly landing, not a piece of one) throws a rolling ball of burning fuel 15 to 25 m across by its size (a
   fighter's 15, a heavy's 25), then burns on as before. A bomb that bursts on an oil tank of the stage, or within 6 m of
   its wall, sends that tank up once: a ball off its roof (24 m) and a fire that burns on 30 minutes. Log: "Air
   battle: an oil tank goes up (N of M alight), a fuel ball 24 m across, D m from the bomb." The stage test
   (`-TheaterStage=midway`) throws a ball off each of Midway's six tanks.
40. **The camera keeps off a fresh fuel ball** (the camera rules' 13, the art director 22 November 08:08Z). No eye
   stays within twice a ball's width (30 to 50 m) in its first 2 s on the air clock. The close view is cut on the
   flash to another aircraft whose eye stands clear (a fighter's eye 23 m from it, a heavy's two spans); with none
   clear, the eye stands off the ball at its reach until the 2 s are out. The overview is drawn back along its own
   line until clear, the player's zoom with it. Logs: "Air battle: the close view cut on a fuel ball's flash ...
   (rule 13, cut N)", "Air battle: the overview drawn back off a fuel ball's flash, A m off to B (rule 13, cut N)".
41. **The effects drawn alongside the sky** (the production lead's FX2, the kit's TickBegin and TickEnd). Each kit's
   own frame (the air's and the ground's) is drawn on a worker while the scene paints its sky, begun once the
   frame's shells, fires and trails are given and the eye is set, ended after the sky. The sky behind the smoke
   (SetSky), asked between, comes a frame later. `-TheaterFxOneTick` puts both back on the game thread after the sky,
   as before, to compare. In a trace: AirBattle_EffectsBegin, then AirBattle_DrawSky, then AirBattle_EffectsTick (the
   wait for the workers, short when they finished under the sky).
42. **Aircraft past 300 m drawn as copies, and a light shape past 1.5 km** (AS1 of the production lead's battle-scale
   plan, 22 November: "B-17 middle shape (~1,500 triangles); instanced middle and far tiers"). Each aircraft was a
   mesh of its own, handed to the drawing thread afresh every frame, for the picture, its depth and its shadow: at 150
   aircraft, 150 of each. Now an aircraft past its near shape (300 m, 450 m going out; never the ridden one, nor one
   with its bay open) is a copy in one instanced mesh for its model and paint, sent once a frame with where each copy
   is and where it was the frame before (so the anti-aliasing and the blur see it move). Out to 1.5 km a copy is its
   far shape, as before; past 1.5 km (the battle's 55 degree lens; a narrower lens moves it out as far as it enlarges)
   its light shape: its far shape taken down to 500 to 1,500 triangles (Battle/AirLight; a B-17 7,122 to 1,499, a Kate
   11,002 to 1,500, a fighter some 1,900 to 500), within half a pixel there of the far shape (a pixel is 1.45 m at
   1.5 km), its paint lines kept. Shadows as item 30: within a kilometre, three on the ground. The near shape, the
   airscrews, the bay and the strike marks are its own mesh's, as before. Look at the strategy views (01, 04, 07) and
   the chase: no aircraft should change its paint or its outline as it crosses 300 m or 1.5 km, and none should jump
   or smear as it does. If one does, `-TheaterPlaneCopies=0` draws every aircraft on its own mesh as before, and
   `-TheaterPlaneLightM=3000` moves the light shape out. Every 10 s the log says "Air battle: N aircraft drawn as
   copies, K on their own meshes, and B bombs falling as copies, in M meshes"; the light shapes are logged as they are made ("Air battle: B17:USA's
   light shape ..."). Read Bremen's game thread and draw thread times with and without `-TheaterPlaneCopies=0`.
43. **Bombs and torpedoes falling as copies** (AS2 of the battle-scale plan). Each was a six-sided rod laid afresh in
   the small things' mesh every frame; a raid's carpets were hundreds of them rebuilt and sent each frame. Now each is
   a copy of one bomb mesh (or one torpedo mesh), the same rod in the same casing, turned along its fall and sent with
   where it was a frame before (from its speed), with the aircraft's copies. Nothing should look different: Bremen's
   sticks and Midway's torpedoes as before, no smear on a falling bomb. `-TheaterPlaneCopies=0` lays them as rods again.
   The 10 s line counts them ("and N bombs falling as copies").
44. **A named ace's victories on his aircraft** (Brian's named aces, release 2; the air thread's extra.ace, read into
   AirShow::Group as AceName, AceKills and AceBy). His group's lead aircraft (its first) wears one mark a victory in
   the victims' symbols (a cross for a German, a roundel for a Briton, a tricolour for an Italian, a red star or a cherry
   blossom for every kill where his own nation paints its own), laid on its model's kill slots under the cockpit by the
   modeller's rules (Battle/AirTally: each nation a row of its own, the commonest first, at most thirty; the oldest of a
   row a little paler), from the modeller's tally sheet as the art director passed it (Content/Data/Tally; M_TallyMark,
   built by Tools/build_content.sh when missing), the dark or light set by the paint under them. Upright on his side,
   its right toward the tail. Seen on its own mesh, fading into the paint as a mark falls under 7 pixels across and gone
   under 4 (the art director, 18:31Z: "rather than shimmer or turn into a grey block"; some 35 to 60 m off on the Mac's
   screen); soot and holes land on them as on his skin. A model with
   no kill slots flies unpainted (the log says so): today the Mustang, Hellcat, Wildcat, C.202, Devastator, Dauntless,
   Kate and Val have them; the modeller's battle-standard fighters bring them to the rest. A German pilot wears his
   kills as white bars on the rudder instead, and his name and theirs are painted as item 46 says.
   `-TheaterAces=0` paints none; `-TheaterAceTest=att:6:GER=6` gives the raid's first fighter group a test ace (def for
   the defence; more nations after a comma, `GER=14,ITA=6,UK=3`), for frames where the recording has none. Look for: the
   marks square to his side, not mirrored (the Italian tricolour green toward the nose), not floating off the skin or
   sunk into it, no shimmer as he moves off; and only on his aircraft, never moving to another when he falls.
   The picture run takes `12-ace-close` and `12b-ace-chase` of him (the art director checks only those two): the marks
   as matte as his paint and never brighter, taking its light, shade and grime; flags and roundels not sticker-bright;
   no row running on to the wing-root fillet, and no code letter or name panel over the aft end of a full row.
   His name (item 46) is painted with them.
45. **Far trails and far guns** (the battle-scale plan's AS2; the effects kit's far forms, game.air_far in
   Content/Effects/battle-fx.json, passed by the art director 19:25Z 22 November and turned on here): past 1.2 km a
   trail is laid as some 40 longer pieces, not about 128, going over by degrees across the last 15% of the range so no
   length of it changes as the eye closes in; past 1.5 km a gun lays one dash a burst along its aim instead of flying
   its rounds. With them on the scene lights up to 60 trails at once, not 24 (`-TheaterTrailRoom=` tries another, 10 to
   120); the log says "Air battle: room for 60 trails at once (the kit's far trails on, far guns on)". Look for: a far
   trail as dark and lumpy as a near one, never pale at its head, and no jump as a fighter trailing smoke closes from
   2 km to 1 km; a far gun's dashes reading as fire, not as a line drawn on the screen. To turn either off, set its
   `trails_on` or `guns_on` to 0 in battle-fx.json (and tools/battle-fx/fx.json, its source).
   Ships' far guns (Brian's Pearl Harbor picture 06b, 11 December 2026: a long cream slab over a ship at anchor's
   deck, out past her bow toward the aircraft): a far gun's dash is carried with the gun, so a ship's stayed where it
   was laid, and was laid again every 0.2 s; each mount kept one solid bar about 100 m long at gun-deck height for as
   long as she fired. Now a far gun slower than 30 m/s (`guns_still_below_mps`: a ship, or a gun on the ground) flies
   its own tracers instead (one in its row's `tracer_every`; no flash, smoke or hose, as before), no more than 600
   alight at once (`guns_still_most`; the guns farthest from the eye go without first); aircraft keep their dashes.
   Look for: from low over the water at Pearl, and at Midway, strings of separate sparks leaving a far ship toward the
   aircraft and burning out, never a bar lying over her deck. `guns_still_below_mps` 0 brings the old dashes back.
46. **A named ace's name under his cockpit, and a German's bars on his rudder** (Brian's named aces, release 2; the
   modeller's tally.name on every fighter, battle-models/air-next/ACES.md, after the art director's pass of 19:47Z 22
   November). Over his kill rows, on the line the modeller laid under the port cockpit sill: his rank short as his nation
   wrote it, his initials and surname, in plain block capitals (`F/LT T. HARLAND`, `OBLT. K. VOSSLER`, `ST. LT. I.
   VERESOV`; a carrier group's ace his navy's: `ENS.`, `LT.(JG)`, `LCDR.`, the Fleet Air Arm's `S/LT`, `LT CDR`, `CDR`;
   Japan's and the nations ACES.md gives no short ranks for, initial and surname: `T. KAWANO`). At the
   file's `cap` (5 cm; 4 on the Bf 109 and Me 262, 7 on the Hurricane, Warhawk and the plain fighters), smaller down to
   `cap_min` to fit the line, then shortened: rank and surname, then the surname alone (Battle/AirTally NameTries and
   LayName, the rules of acepanel.py). One small square a letter at its place along the line, upright, facing her skin
   there, so the name follows her curve; drawn with M_TallyMark from the letters' sheet (Content/Data/Tally/name-letters,
   Tools/name_letters.py: the modeller's hand, DejaVu Sans Bold narrowed to 0.72, 100 capitals with the accented ones the
   rules' Polish, Hungarian, Finnish and Romanian names use). One ink for the paint under the middle of the line: yellow
   D9B43A on an American machine's olive drab (dark, red and green close, both 10 or more and 1.15 times over blue, so
   the game Mustang's matte 555A47 is one), else black 1A1A1A on paint of L* 50 or more and off-white F2F0E8 under it.
   The paint under a mark, a bar or the name is the colour with the most of her skin within 2 cm about it, by area,
   not the nearest point (a rivet's or a seam's under a third of the slots). A German pilot (the painter's nation decides, as the modeller's marks.record does) wears no victims' marks on his
   side: his kills are white bars (DAD8CE) on his rudder's port face, one a kill, from the modeller's tally.rudder; the
   scene's rudders do not turn. Each part fades by its own size (a capital, a mark, a bar) from 7 px to 4. A fighter's
   marks to a row are her file's (`per_row`: the Spitfire's nine, her number covering a tenth column, 27 at most). The
   test ace without a title takes his nation's sample (`Flight Lieutenant Tom Harland`). The log says "Air battle:
   aces: "F/LT T. HARLAND" painted under Spitfire's cockpit (key N), capitals 5.0 cm, off-white ink" and "... painted as
   N bars on Bf109's rudder". The game's fighters are the modeller's battle models with the line (Brian's yes, 20:12Z
   22 November): the Spitfire, Hurricane, Bf 109, Fw 190, Zero, Yak, Warhawk and the plain fighter replace the old
   Blender sculpts, which stay in Content/Models/Old (`-TheaterOldVehicles` draws them instead, to compare and time
   only: the battle's airscrews and marks still read the new files; Tools/build_plane.py now writes there); the Mustang takes the modeller's shape and keeps the game's own paint
   and paint by date; the Hellcat, Wildcat, C.202 and Me 262 their new files; the carrier fighter the unit table names
   is new. The two what-if fighters wait for something to name them. A model without the line flies with marks only.
   Look for: the letters upright and reading from the nose aft (not mirrored), on her skin, not over the sill, the glass
   or the number; even spacing; the ink as the rule says; no shimmer as he moves off.
47. **Japan's land bombers, and a torpedo only on a torpedo run** (Brian's yes, 06:14Z 23 November: every nation's own
   aircraft). The modeller's Nell and Betty are in Content/Models byte for byte from battle-models/air; on the campaign
   map Japan's bombers are the Nell, and the Betty from 1941 (the rules' years), with rows in the map's aircraft table
   (far shape aloft, a bomber's framing, their titles). In the battle the record's G3M and G4M find them; their engines
   (AirShow ShapeOf) are where their files' sockets say fire and smoke start, about the box's middle the scene draws
   them by (the G4M's were 0.6 m outboard and 1.3 m high of the Betty's nacelles). A model whose file carries both
   loads (the Kate, the Devastator, the Nell, the Betty) is drawn with its torpedo in a torpedo group and with its
   bombs everywhere else, the map included (FMiniatureMesh::bTorpedoLoad; the loader leaves the other load's triangles
   out, every point kept for the bay, airscrews and marks); before, both hung under her at once. The SM.79 has her
   shape (three engines, the nose her second), her name SM.79 and her engine sound, but her file waits for the
   modeller's rebuild (bay, damage layers, a lighter far shape): until then Italy flies the plain bomber in her paint.
   The airscrew test takes as many screws as a file says she has engines (the SM.79's three). The twins' drone
   (EngineLoop) now also takes the Nell, the SM.79, the Wellington, the Pe-2, the LeO 451 and the plain bomber in any
   paint ("Bomber:UK"), which flew with a fighter's engine before. `-TheaterOldVehicles`
   also stands the plain machine for the C.202, Nell and Betty, so that the map's timing runs differ only by the new.
   Look for: a level Kate at Pearl with her bomb and no torpedo, a torpedo Kate with her torpedo and no bomb; a Nell
   with her bombs under her and no torpedo; fire from a Betty's nacelle, not from her wing root.
48. **FLY IT YOURSELF on the raid card** (release 1.6; Brian, 23 November 06:52Z: the campaign's air fights open as 3D
   air battles). On the raid card of a bombing raid by day (`bomb`) or a fight for the sky (`superiority`), FLY IT
   YOURSELF stands beside FLY THE RAID, as FIGHT IT YOURSELF stands beside SEND THEM IN. It is shown only when the Battle
   rules card's **Fly raids yourself** is on (`AAirBattle::CampaignLiveOn`, the rule `flyLive` in FLandLive's table,
   never sent to the land rules) and TC.airLook has a ticket for the raid as picked (weighed once a pick). The switch
   is OFF until the playtester passes it (ruling 217) and the Mac holds 45 fps; `-TheaterAirCampaignLive` turns it on
   for one run, `-TheaterAirNoCampaignLive` off, `-TheaterRulesFlip=flyLive` clicks the card's switch. Pressed, it opens
   `BeginLive(Session, Kind, Target, Ids)` with the card's own fly act (`raid:kind:target:id.id`) and puts the card
   away. At CONTINUE on the after card, `Finish` shows the table and runs `HandBack` with TC.battleEnd's answer, which
   is what TC.act answers for the raid (the rules booked it there, with the battle's losses); the controller reads it
   as `Act` does (`FCampaignSession::SettleAirLive`: ok, note, flies, view), brings the map up to date, gives the note
   and takes the eye to the target. Needs the rules bundle with TC.airLook, TC.airStart and TC.battleEnd's raid
   (battle-bridge.ts on the map branch); without them the button is simply never offered.
   Look for: the button on a day raid and on a fight for the sky, never on a night raid or a strike on shipping; the
   battle opens on the raid's own groups; after CONTINUE the map's month shows the raid flown (the groups away, the
   target's damage) and the note says what came of it; the month cannot be ended while the battle is up.

49. **The modeller's planes of 23 November in the game: the Wellington, the Pe-2, the LeO 451, the D.520, the rebuilt
   SM.79 and the rebuilt Betty** (Brian's yes, 06:14Z 23 November: every nation's own aircraft; item 48 is FLY IT
   YOURSELF, on release 1.6's line). Their files are in Content/Models byte for byte from battle-models/air, each passed
   by the art director. On the campaign map, as the rules' fighterOf and bomberOf (doctrine.ts; the air rules thread's
   4e164552 and 78e334bf): the Commonwealth's bombers are the Wellington until the Lancaster of 1942; the Soviet
   bombers the Pe-2 from 1941 (a light bomber: it waits on no heavy bomber research; the SB, the plain bomber, before);
   France's fighters the D.520 and her bombers the LeO 451 from 1940 (the MS.406 and the Amiot and Bloch, the plain
   machines, before); Italy's bombers the SM.79 from the first. Each has a row in the map's aircraft table (far shape
   aloft, its framing, its title). In the battle the rules name them by their files; the record's marks Pe-2, LeO 451
   and D.520 find them too (ModelFor). Their engines (AirShow ShapeOf) are where their files' sockets say fire and
   smoke start, about the box's middle the scene draws them by (the SM.79's three moved to her new file's: the wings'
   1.3 m inboard). The twins' drone already took them (item 47).
   - **Airscrews:** the finder (AirScrew::Find) now also takes a piece painted blade that is no blade to read on its
     own, made apart from the blade it wraps, with the screw whose disc holds all of it (a quarter of the radius either
     side of the disc): the Wellington's painted tip bands, 300 of her 876 blade triangles, were left standing still in
     the turning disc. Every other model's screws are as before.
   - **The Betty's torpedo run:** her rebuilt file hangs her torpedo half out of her belly with her bay's doors off.
     The loader (FMiniatureMesh::Sculpted) now also leaves out whatever her file's own load clip hides (load.torpedo
     or load.bombs, each track's part scaled to nothing): on a torpedo run her bombs and both doors, on a bombing run
     her torpedo. The Kate, the Devastator and the Nell leave out exactly what they did (their clips hide only the
     other load).
   - **The Pe-2's bombs and her bank:** a span under 18 m gave her a stick of one (Show::BombsOf), and a stick of one
     has no bay: her doors never opened and her one bomb left through them. Her load is now four from her fuselage bay
     (her nacelles' two are not drawn), the Wellington's nine 500 lb bombs (ten by her span before), the LeO 451's six
     by her span. And a bomber now keeps her wings level on her run and her rally turn gentle by her engines, two or
     more, not only by a span of 20 m: the Pe-2 (17.2 m) banked 21 degrees with her doors open, and so would the plain
     bomber (19.8 m). Every other bomber flies as before.
   - **Light shapes the maker cannot make:** the SM.79's first far shape had its cabin's glass and skin doubled over
     the same points (699 edges shared by more than two faces), and the light-shape maker (item 42) stopped short of its
     1,500 triangles (1,524) with the shape torn. The modeller rebuilt her far shape (09:41Z; her near shape, parts,
     sockets and clips unchanged): it now comes to 1,499 of 1,500, as clean as the others. The maker now also makes none
     for any shape it cannot take down to what was asked: that aircraft's copies past 1.5 km keep their far shape, and
     the log says so ("Air battle: <shape>'s light shape left unmade ...").
   - `-TheaterOldVehicles` stands the plain machine for all of them on the map, as for the C.202, Nell and Betty.
   - The Wellington's near shape is the heaviest in the game (113k triangles: her fabric's ridges are real shape; the
     B-17's is 23k, the Betty's 85k); it is drawn only within 300 m of the eye, as every near shape is.
   Look for: an RAF raid of 1940 or 1941 in Wellingtons, not the plain twin, her airscrews' yellow tips turning with
   them; fire from a nacelle, not a wing root; her bay doors opening and her stick falling from the bay; a Pe-2 box
   opening its doors before its stick of four, wings level; a French escort of D.520s over LeO 451s; Italy's SM.79s
   with three turning airscrews; a Betty on a torpedo run with no doors and her torpedo half out; the frame rate with a
   box of Wellingtons close to the eye.
   Not yet: a torpedo aircraft keeps her torpedo drawn after she drops it (the Kate, Devastator, Nell and Betty, as
   before this item); the racked bombs are taken away when they fall, the slung torpedo is not. And the air test, run
   on the raids recorded for this item (none is among its own), fails a few checks set for the set pieces: the rally
   check on the
   Pe-2s over Tula in June 1943 (a box 91 m across at its first bomb, 203 at most after, against 1.5 times and 30 m;
   1941's boxes pass with the same spread after) and on the SM.79s (the LeO 451's raid renamed: 151 m, 382 at most;
   the LeO 451's own, 234 and 333, passes); the cloud checks on the clearer skies of the Wellington's and 1943's
   raids; the deck checks over high ground; and, in the D.520's fight for the sky, the checks that look for a raid.

50. **A raid he flies himself always has a way out** (release 1.5, which takes FLY IT YOURSELF; the release lead's bug
   hunt, 23 November, the air twin of the ground's 039ab38c). Before, a TC.battleTick that failed was only logged: rules
   that failed on every tick never brought the battle to its end, so no after card and no CONTINUE came, and the
   campaign behind it (LiveRaid still set) took no order, key or month's end: the game had to be quit. Now Feed counts
   the ticks the rules fail, or answer with no view the scene can read, and any good one resets the count. Three or more
   in a row over 2 s (the wall clock's seconds) stop the raid where it stands, with the held note "THE RAID STOPPED HERE:
   ITS RULES FAILED. NOTHING IS BOOKED; BACK TO THE MAP IN A MOMENT"; 4 s on, WayOut closes the scene as CONTINUE does
   (Finish), with an empty result. The campaign (AirHandBack) books nothing, brings the raid card back as he left it,
   with FLY THE RAID on it and FLY IT YOURSELF not offered again for that pick, and says so. A raid whose end has come
   keeps its after card. And an end the rules fail (TC.battleEnd throws, or answers null) still gives an after card with
   CONTINUE, now one that says so ("The raid's end could not be booked"), where it was a blank card before; handed back,
   it books nothing, the same way. To see both on the Mac: `-TheaterAirRulesFailAt=40` fails every tick from battle
   second 40; `-TheaterAirRulesFailEnd` fails the end.
   Look for: the note after about 2 s of a frozen raid, the map 4 s later with the raid card up and a note under it;
   the month can be ended and the raid sent with FLY THE RAID.

51. **A raid on troops, flown in 3D** (release 2; Brian, 24 November 2026: "i want every air battle playable" and "if a
   bomber group is bombing troops instead of a factory or town and they get intercepted than i want that playable"; the
   every-kind contract, `/mnt/project-files/air-battles/every-kind/CONTRACT.md`, sections 1 to 4). Where the sky has
   marks (`place.kind` "ground", `place.marks`: the army's column the rules placed, at most 64 pieces), the scene stands
   it on the land under the planes, faced along its road: each tank, lorry, half-track and towed gun as its army's model
   (the rules' own name where the game has it, else the nation's line tank, lorry, carrier or field gun, in its paint;
   a light flak gun stands as the field gun until one is modelled), each block of men as a few of its riflemen, one
   for each `per` men left in it, two files along the road. One instanced mesh a model, shadows on for the vehicles,
   none past 12 km from the eye (`AirBattleTroops.cpp`). The flight core (`AirShowTroops.cpp`) holds each counted hit
   (`air:mark-hit`) until a drawn bomb of its group can be steered onto its piece in the air it has left (inside it for
   a wreck, a burn or a blast; beside it, within its blast, for a near miss or men scattered), or a strafing pass's
   rounds reach it, and shows it then; every other bomb of the stick comes down clear of every piece by its blast ("most
   shots miss, but every hit shows on what it struck"). An `air:strafe` sends up to four of the group down the lane:
   run in, a plunge with the guns on from 900 m to 250 m slant and the aim walking down the road, a 4 g pull-out and a
   climb away, within the flight's limits; their rounds miss every piece but the one they struck. As each hit shows, a
   vehicle set burning or wrecked goes up (FuelBall) and burns on (Burn, 600 s), a wreck wears its burnt shape, a
   damaged one smokes, a strafing pass's burn or wreck leaves a scorch (a bomb's crater is laid where it fell), a block
   of men thins and scatters; the views' words (`view.marks`) have the last say, but a wreck never changes again. The
   column's light flak (`aa` pieces, the share `view.marks.fire` mans) lays short streams on the nearest raider in its
   reach, through the effects kit as every gun, heard with the mix's cannon take. The screen speaks of the column: the
   title and the after card ("The raid on the British I Corps near Hampshire"; a card line's "the target" becomes "the
   column"), the top bar ("their column's organisation cut by 1.2% so far", from `view.marks.cut`), the aim slip ("The
   British I Corps on the march near Hampshire", "On the column so far: 1 vehicle or gun wrecked, 2 burning, 3 damaged,
   22 men lost", as the views count them); and with his fighter groups in hand over the enemy's column (never his own,
   where he defends it), STRAFE THE COLUMN in the orders strip sends `{ do: 'air:strafe', units: [...] }`. Nothing is
   told before it is drawn (the reviewer, 25 November): a hit's dispatch line and its sound come in the frame its bomb or
   rounds land, the aim slip counts a piece struck only from then (`AirDesk::Desk::Struck`, from the core's column), and
   the top bar's cut waits until every hit told up to its view has landed (`Show::MarksCut`). A near miss leaves a piece
   as it was until the views' words say it was damaged. Drawn only: the rules decide every hit, state and loss.
   The switch: the Battle rules card's **Fly raids on troops yourself** (FLandLive's rule `flyTroops`, OFF; never sent
   to the land rules: `FLandLive::Start` skips every rule whose key starts "fly"), read by
   `AAirBattle::CampaignLiveOn(Kind)` ("bomb" and "superiority" read `flyLive`, "ground" `flyTroops`).
   `-TheaterAirRuleTroops` turns it on for one run, `-TheaterAirNoRuleTroops` off. With it on, the rules are told before
   each TC.airLook and as the battle opens, `TC.airKinds(["ground"])` (the air rules thread's switch, default none; once
   more with `[]` after the row goes off), and FLY IT YOURSELF is offered on a raid on troops only where they could be
   told and TC.airLook gives a ticket (this base's rules have neither TC.airKinds nor `ground` in `FOUGHT_KINDS`, so it is
   not offered yet: the log says "the rules could not be told"); with it off nothing changes and nothing is sent. A raid with no marks never reaches any of this. The cloud test
   (`Tools/air_show/air_marks_test`, run by `run.sh` on every recording) plays a marked recording and checks every hit,
   every bomb, the pass and the words; `Tools/air_show/make_marks_recording.py` made the test's own recording from the
   day raid on Hampshire (`troops-test.json.gz` in the every-kind folder's `troops/`, with its pictures).
   Look for (the recording: gunzip it into `Content/Data/AirBattles/troops-test.json`, then `-TheaterAirBattle=troops-test`):
   the log's "a raid on troops: the column under it, 44 pieces (34 vehicles and guns, 10 blocks of men, 0 drawn as
   nothing)"; the column on its road through the aim, Matildas, lorries, 25-pounders and men, standing on the land (not
   sunk, not floating) and driving nose first along the road (if every one faces backwards, the half turn in
   `DrawTroops` is the mend); the two boxes' sticks from 394 s mostly clear of the column, and the ten hits each where
   its bomb lands: gun 30 wrecked (burnt shape, fire), lorry 28 going up and burning, near misses smoking (lorries 18 and
   27, flak gun 29), men blocks 15, 34 and 35 thinned and scattered; the dispatch "A gun of the column is wrecked on the
   road." in the frame gun 30 goes up, not before, and the aim slip and the top bar's cut rising only as the hits land;
   at 408 s four Bf 109s down the road, guns firing on the way down, pulling out some 70 m up, lorry 25 set burning by
   them (a fuel ball half as wide again: a big hit), men 14 scattered, the clock at x1 while they go in; the four light
   flak guns' short streams at the nearest raider, heard; gun 30 still wrecked after the stale word at 420 s; the aim
   slip, the top bar and the after card as above;
   45 fps or better with the whole column in view and burning; the Battle rules card's new row, OFF, its tip in full;
   FLY IT YOURSELF still on a day raid with the row off.
52. **The scramble offer: he meets an enemy raid himself** (release 2; Brian, 24 November 2026 22:21Z: "i want every air
   battle playable"; the contract, air-battles/every-kind/CONTRACT.md section 7). In the enemy's month the campaign stops
   where an enemy raid on his ground meets his fighters: TC.endMonth answers `scramble: { id, kind, target, name, nat,
   adj, words, bombers?, escorts?, fighters?, groups?, demo? }` in place of the month's card. The controller's one
   handler of the month's answer (`MonthAnswered`) takes the eye to the target and puts up a card low on the screen (AN
   ENEMY RAID, "A German raid on Kent", the rules' words): SCRAMBLE (brass), LEAVE IT TO THE STAFF, and the tick "Settle
   the rest of this month's raids". SCRAMBLE opens `BeginLiveCall(Session, "scrambleStart", ["id"])` with `HandBack` set,
   his side the defence; what TC.battleEnd answers at CONTINUE is the month's next answer and goes back through the same
   handler (another scramble, or the month's watch and card). LEAVE calls `TC.scrambleLeave(id, { rest })`, its answer
   through the same handler. An answer that is not a month's (no `steps`, no `scramble` with a string `id`: the
   stand-in's `{ ok, note }`) shows the month's answer kept aside, and the log says so. The answer's `note` is said under
   the map and again after the month's own first line ("February 1940. Your orders. That was a demonstration ..."), which
   would otherwise take its place at once (the reviewer, 25 November). The way out (an empty hand-back) calls TC.scrambleLeave(id);
   if that fails too, the month in hand is shown and logged. While the card or its battle is up: no order, no key, no
   END THE MONTH. At most three cards a month (then the rest are left with `rest: true`); at most eight stops at all.
   SCRAMBLE with a battle already up (a set piece's, a land battle's) leaves the raid to the staff, as FlyLive refuses.
   - **And over his ships:** a strike on a fleet or harbor of his own stops the month too with the row `flyDefendShips` on: item 222.
   - **The switch:** the Battle rules card's **Scramble your fighters** (`flyDefend`, `AAirBattle::DefendOn`), ON for the
     update after 26 December 2026's by Brian's pick (Release2Ship.cpp), OFF in the code;
     `-TheaterAirRuleDefend` on for a run, `-TheaterAirNoRuleDefend` off. FLandLive::Start skips every `fly` key. With
     it on, before every TC.endMonth the rules are told `TC.scrambleMode('every'|'big'|'never')`: OPTIONS' **Scramble
     offers** (EVERY RAID / BIG RAIDS ONLY / NEVER, shown with the switch on, kept with the options once changed). With
     it off nothing new is sent: the rules start at `never` at every load, and `never` is sent once only where this load
     of them was told something else before (the reviewer, 25 November: switch off, the same calls as before). Rules
     without the call are asked once and logged. A scramble that still comes with the switch off, or with Scramble
     offers NEVER, is answered at once with `scrambleLeave(id, { rest: true })`.
   - **The defender's read** (with the switch on, any battle he fights as `def`): the top bar's "now about" and HAND IT TO
     THE STAFF's chance are his (the view's `sky.chance` is the raider's), the aim slip speaks of the enemy's raid, the
     question asks to hand over "the fight", and STAY CLOSE and RANGE AHEAD are not offered (he has no bombers to
     escort). A scramble whose rules fail says his staff meets the raid, not that FLY THE RAID still sends his crews.
   - **The demonstration:** `-TheaterAirScrambleDemo` (with the switch on) asks the bridge's stand-in, TC.scrambleDemo
     (Rules/scramble-demo.ts), once after TC.endMonth's answer, and treats its offer as if the month had stopped there;
     it books nothing, and when it ends the month's real answer (kept aside) is shown. Step file:
     air-battles/every-kind/scramble/mac-steps/scramble-demo.steps.txt; the switch off, scramble-off.steps.txt beside it
     (launched with `-TheaterAirNoRuleDefend`).
   - **Its opening film** (26 December 2026, the air testers' fifth round; `AirDesk::Flyover::BeginHome`, no row: only a
     battle he defends can meet it). His side sees the raid only once it is near: in 7 of 9 recorded raids the first view
     holds his own squadrons on their fields and no raider, so the film found no raid and did not run, and SCRAMBLE went
     straight to the first shots, without the squadron taking off and without SEND YOUR FIGHTERS HIGH (which is asked in
     the film alone). Now, where no raider is in sight: what he defends (4.5 s, the target's shot, its look lifting toward
     the field), then the first squadron off its field (3.5 s, `BeginClimb`), or his fighters that are up already (the
     guard's shot); the button stands on it as on every film. With a raider in sight nothing is changed.
   - **The way home** (26 December 2026, the air testers' fifth round; a rule, `follows()` in `src/battle/air/sim.ts`, no
     row, in every air battle with bombers). Once the last bombers have bombed or turned back, a defending squadron that is
     at nobody but them and can bring no more of them down (its share for bombers fought out, or the boxes at the most
     they may lose) breaks off for home. Until then it sat on the box to the edge of the map with nothing falling, and the
     battle, and the clock's hurry on the way home, waited for it. At x1, SCRAMBLE to the end: Kent July 1940 34 minutes,
     now 15; Alsace April 1940 31, now 20; Leningrad June 1943 28, now 19; the other six of nine at most 3 minutes less.
     263 raids of the player's from saved wars, same dice: the same winner in 262, bombers lost 20,681 and 20,659.
   - **Nobody left to fight** (26 December 2026, the air testers' sixth round; two rules in `src/battle/air/sim.ts`, no
     row, tests/air-swept-r2.test.ts). 905 battles from saved wars were searched for stretches with nobody shot down.
     (1) `winding()`: a fight for the sky is over once every defender is down, gone or on its way home and none is still
     to take off. Before, the sweep circled an empty sky until its fuel ran out: Loyang, January 1941, 48 minutes at x1,
     now 2; 320 fights with the same dice: the same losses and winner in every one. (2) `lastPass()`: with the last
     bombers homeward and less than half an aircraft's worth of fight left in the whole defense, it is dealt in one last
     pass (`SKY.last` of it) and the fighters go home. Before, one lone night fighter held a raid open for two minutes on
     the rules' clock, over eight at x1. 420 night raids: the same winner in 417, bombers lost 4,982 before and 4,977
     now; 263 raids by day 261, 239 strikes on fleets 239.
   - **The month stops for good** (26 December 2026; `Rules/scramble-offer.ts`, `src/campaign/dayraid.ts`). What the
     contract left to the rules is built, the way the month stops at sea (CampaignSeaOffer.cpp): the month is played once
     with the staff's dice and put by, the war goes back to END THE MONTH, and the card comes in the month's place. LEAVE
     lays the month down as it was put by (`ScrambleLeaveAside`, on the rules' thread). SCRAMBLE: TC.battleEnd answers
     `{ ok, again: true, note, after }`, the rules keep what he fought, and `ScrambleHandBack` ends the month once more
     (`EndMonthAgain`) with it in place of the dice. The month in hand is shown only after the demonstration, which is
     told by its steps. **What stops it:** computer staffs never bombed by day where his fighters can rise (0 raids in
     168 months), so while the row is on, and only then, an enemy staff gathers fighters on a field in reach and makes
     one great raid by day with what it really has, every three months at most, and only where the fight is open (its own
     forecast 0.3 to 0.65). BIG RAIDS ONLY stops for that raid, or for a fight for the sky or an ordinary raid by day
     with 40 aircraft or more a side that is open (late in the war, American bombers with no escort over the Ruhr), at
     most once in three months all told; EVERY RAID for up to three raids by day a month; the card's tick shows there
     alone. Esc is LEAVE IT TO THE STAFF. By night next to none of
     his fighters rise, so night raids stay the staff's.
   Look for: with the switch off, nothing changes (no card, no OPTIONS row); with it on, every few months END THE MONTH
   stops on "A German raid on Kent" or its like, the battle opens with his side YOURS, and after CONTINUE the month's
   report tells of the raid with the losses the after card gave; with the demonstration, END THE
   MONTH stops on the card over Kent; SCRAMBLE opens the battle over Kent with the RAF the side marked YOURS and "now
   about" high; after CONTINUE the month's watch and card come as ever, and nothing of the battle is booked.
53. **Bomber nose art** (release 2; Brian, 25 November 2026 01:30Z: "american only"). Each American bomber wears one of
   the modeller's 200 paintings on her nose (battle-models/air/noseart, the air thread's list names.json), packed for the
   game by Tools/pack_nose_art.py into Content/Data/NoseArt (each a quarter of the modeller's size, 352 by 216, lossless,
   never otherwise altered; 11 MB in all). Only the B-17 has a panel for it (panels.json: the B-24, B-25 and B-29 are not
   modelled; the Navy's Dauntless and Devastator and the plain twin stand-in have none). The panel is laid on the game's
   own B-17, her near shape: the painting's 2.2 m from 7.2 m to 5.0 m forward of her middle, below the windscreen and
   above her grey belly, all of it on her olive with some 4 cm to spare, 2 to 5 mm off her skin; port always, and
   starboard too for one painting in eight (the brief's "a few aircraft carry it on both sides"), mirrored so that it
   reads from left to right on both sides. Drawn with M_TallyMark over the paint under it (AirBattleNoseArt.cpp), one
   small mesh of her own while she is within 300 m of the eye on her near shape, a painting read at most once a frame.
   Which painting (Battle/AirNoseArt): where a view names its group's corps (extra.corps) and the airStart board's
   place.bombers gives that corps' seats (the rules' campaign/bombers.ts; never the raid card's airLook, which strips
   them), its models wear them, the model in slot k seat k times per (the first of the seats it stands for, as the
   show's gunners name a bomber's slot), old hands first, a seat with art 0 bare. The rules do not name a box's corps
   yet, and nothing else says which group is which (the battle numbers its groups in the campaign's own order of its
   air groups, where a newer one can stand ahead of older ones, and place.bombers is keyed by corps), so its groups are
   never paired by their order; until the rules send it, and where the battle says nothing (the Bremen film, the test
   battles): each group's paintings shuffled from the battle's seed and its id and given in turn, none shared in the
   battle while any is unused, about one in five a bare nose. An aircraft keeps hers for the whole battle, but for one
   the battle names as she falls or falls out of her box (the loss's extra.bomber, the dispatch's "That was <name>"):
   whichever model the show takes for it wears that bomber's painting from then, and the one of her group that wore it
   takes hers. The show's choice of model is its own, the same with the nose art on or off. Shown, never counted.
   Off until the Mac and the art director pass it: the Battle rules card's **Bomber nose art** (FLandLive's rule
   `noseArt`, never sent to the land rules); `-TheaterAirNoseArt` on for a run, `-TheaterAirNoNoseArt` off,
   `-TheaterRulesFlip=noseArt` clicks the card's switch. Off, DrawNoseArt returns at the switch and the scene's calls
   are as before. The cloud test (Tools/air_show/air_nose_art_test.cpp, in run.sh) checks the pack, the panel against
   her near shape on both sides, and who wears what on the recordings and on two raids the rules made
   (nose_art_raid.json): one played through its first named losses, each falling model wearing the painting its loss
   names, and one whose ticket's order is not by corps.
   Look for (`-TheaterAirNoseArt`, the Bremen film, the close view on a B-17 of the 303rd): the log's "Air battle: nose
   art:" lines naming each painting and its key (and "now wears" for a bomber named as she falls); on the B-17s near
   the eye a flat sign-painter's picture on the port side of the nose under the windscreen, lettering reading left to
   right, upright, not floating off her skin nor flickering into it, none on the Mustangs or Fw 190s, a few bare noses;
   the frame rate as before.
54. **Each aircraft type's own figures** (release 2; Brian, 24 November 2026: "i want the flying to be smooth and very
   realistic" and "i want the planes flying with realistic capabilities and tactics"). The historian's table,
   `Content/Data/Air/performance.json`, holds each type's real figures (size, weight, power, speeds and heights, climb,
   turn, roll, g, dive, load and range), every figure with its source and a mark (measured, manufacturer, derived or
   uncertain). `Battle/AirPerf` reads it, finds a type by the names the scene and the rules give it, and works out the
   limits the flight core uses, each formula stated in `AirPerf.h`. Plain C++, no engine; the cloud test
   (`Tools/air_show/air_perf_test`, run by `run.sh`) checks every figure's source and mark, that every model named is
   found, and each type's limits inside their bounds. Not yet wired into the flight core (`AirShow`): until it is, every
   battle flies as before (wave 1's join, 25 November; numbered 54 by the wave-2 plan).

59. **Earned colours** (release 2; Brian, 25 November 2026 03:27Z: "unique colorings or markings like the tuskegee
   airmen"). A group the rules say has earned colours flies its nation's scheme of the art director's palette
   (Content/Data/Air/unit-colours.json, copied unchanged in substance from art-director/air-colours, fifth issue of
   25 November 12:34Z, the final one; the historian checked it twice) as far as it has earned it. The board's place.corpsMarks (airLook,
   airStart and the replays: corps, nat, scheme 0 to 15, tier 1 to 3, name) is read by AirFeed's one line
   (AirUnitColours::ReadMarks, the one small function to change if it is renamed); each view's extra.corps is already
   each group's Corps (item 51). Step 1 the spinner (the Me 262: its nose cap); a bomber's spinners and the top sixth of
   its fin. Step 2 adds a narrow band right behind the spinner (a radial's cowl front lip; a bomber's every cowl), never
   wider than the spinner is long, never the whole nose. Step 3 adds the tail in the scheme's pattern on the tail's own
   height and chord: Britain the rudder, France the fin, the rest fin and rudder; twin fins both, both faces. By night
   (place.night, or a machine with black undersides: the Lancaster, the Wellington) every colour x0.55, the cream the
   palette's grey, the pattern on the tail's top half; a winter month (the painter's, December to February) at full
   strength. Glass, crews, tyres, blades, rivets and seams, lamps, nose art and tallies are never recoloured; the
   markings stay on top, over a plain patch of the first colour on a checks or stripes tail: shaped as the marking and a
   little larger, on its own face, and only for a marking on a part its nation colours (Britain's fin flash and France's
   rudder stripes need none; Savoy's cross has one under its arms and shield, the field behind it in the pattern); by
   night only where the patch reaches the pattern's half, and then whole. The nickname is never painted.
   How: Battle/AirUnitColours (plain) finds each model's airscrews, cowls and fins once from its near shape (a newer
   file by its parts, an older one from its geometry) and lays the coat on the near and far shapes, parting triangles
   at the colours' edges. AirBattleUnitColours.cpp and .inl (Unreal): PlaneMesh's one line copies the aircraft's shape
   once per look ("Bf109:GER|colours GER 0 t3 day"), coloured, kept beside the plain one with its far shape, so every
   aircraft of a group (and any group with the same look on the same model) draws and is copied as one; its light shape
   is made from the coloured far one as any other's. A shape is checked against its model's file before it is coloured
   (one that is not its file's flies plain, and the log says so); where the near shape takes the look and the far one
   does not, the aircraft flies plain (the near shape alone has no airscrews at a distance). The coloured shapes of an earlier battle are let go at
   the next battle's first aircraft with colours on. Shown, never counted.
   Off until the art director has scored the Mac's stills: the Battle rules card's
   **Earned colours** (FLandLive's rule `unitColours`, never sent to the land rules); `-TheaterAirUnitColours` on for a
   run, `-TheaterAirNoUnitColours` off, `-TheaterRulesFlip=unitColours` clicks the card's switch. Off, UnitColoursShape
   returns at the switch and the aircraft is made exactly as before; on, a group with no row flies plain.
   The cloud test (Tools/air_show/air_unit_colours_test.cpp, in run.sh): the palette, the five patterns, the board's
   rows, all 31 aircraft models at 7 nations' schemes by day and night, steps 0 to 3, near and far (where each region
   lies, by the regions and by the file's own part names; nothing else recoloured; each patch only round its marking on
   its own face, measured from the marking as the miniatures draw it; each step adding its own; the parted triangles
   covering what they were cut from), and a hand-made raid's board. Cloud previews, the hand-made raid (unit_colours_raid.json.gz, never committed) and the
   Mac's steps: air-battles/unit-colours/r2/ (NOTES.md).
   Look for (`-TheaterAirBattle=unit_colours_raid -TheaterAirUnitColours`, the raid copied in locally as NOTES.md says):
   the log's "Air battle: earned colours:" lines (on, then each group and model with its step and scheme); the 354th's
   Mustangs with a purple spinner and a narrow orange band behind it, the 303rd's B-17s with bottle green spinners and
   fin tip, Jagdgeschwader 1's Fw 190s with an orange spinner, a purple band at the cowl's lip and the tail halved orange
   over cream; nothing else recoloured, near and far alike; on a checks or stripes tail with a marking (the Yak's star,
   the MC.202's or SM.79's cross), the marking on its own plain patch and the pattern round it; a short hitch the first time a coloured model appears (its
   file read once a battle); the frame rate as before.
   (Joined onto wave 1 on 25 November; numbered 59, after the wave-2 plan's 55 to 58.)

60. **The finer B-17** (release 2; Brian, 25 November 2026: "why don't we have the new b-17 models in the game?" and
   "it is still the old one"). The modeller's newer B-17 of 22 November (Content/Models/B17Fine.json, the file handed
   over byte for byte, sha256 5e1f3900...d0d79b: 142,896 triangles close up against the older file's 23,386, 20,514 far
   against 7,122, her own nose-art panel and kill tally) drawn in the air battles in place of the older one
   (Content/Models/B17.json, unchanged). Looks only: the rules never read either file.
   How: AAirBattle::B17FineRead reads the Battle rules card's **Finer B-17** (FLandLive's rule `b17Fine`, never sent to
   the land rules) once as a battle begins (BeginReplay, BeginLiveCall). On, ModelFor names the B-17 "B17Fine:USA", so
   every reader of the file by the shape's name (the near and far shapes, airscrews, tally, bay, earned colours) and every
   shape kept for the run is the newer one's under its own name; AirShow::SetFineB17 gives the flight core her engines
   where her file's sockets put them (fire and smoke start there); the nose art reads her panel from
   Content/Data/NoseArt/panels-fine.json (0.45 of the older panel's size each way, below her navigator's windows, on her
   coat and its rivet and seam lines: Tools/pack_nose_art.py --fine says why); her rivet and seam lines (44% of her
   close-up points) take the earned colour of the coat beside them, a shade of it as her file has them. Off (the
   default), the name, the files read and every number are what they were. The campaign map keeps the older B-17.
   Her far shape has no spinners and its cowling lips sit a ring behind the near shape's: there the nacelles' grey within
   each spinner's place stands for the spinner, and the band is laid behind the far shape's own lip (AirUnitColours::Find,
   OnShape; hers alone), so steps 1 and 2 show past 300 m as close up.
   The drawn battle with the row on is not the row-off one: her engine places also shape the flight core's airframe
   (the fighters' passes, the gunners' clear lines) and where strikes land, so in the Bremen raid the fighters make 68
   passes against 77. Counted losses and parachutes are the rules' and the same (30 and 44). Keeping the flown battle
   bit for bit would mean splitting drawn and flown engine places through the strikes, the trails and the airframe:
   tried here, it moved the drawn battle further (58 passes) and failed two show checks, so it was left for a change
   made with a compiler.
   The Mac's guard: each finer B-17 that once comes near keeps her close-up copy for the battle (some 31 to 37 MB each,
   arithmetic from the vertex layout, not measured). `-TheaterAirB17FineNear=N` (8 unless asked, 0 to 1000): at most N
   are made for bombers not ridden; each bomber ridden (the close view's, the timing eye's box rider) gets hers too and
   keeps it, so a battle holds at most N plus the bombers ridden in it. Any other finer B-17 that comes near is drawn
   with her far shape as a copy with the rest: standing blades, a painted blur disc, a closed bay, no nose art or tally,
   however near. (The first N to come near keep theirs, not the N nearest: taking a made copy down again was not written
   without a compiler.) Every bomber also keeps her own far section (about 3.5 MB each for her, 1.2 MB for the older
   B-17, arithmetic), which the guard does not limit.
   `-TheaterAirB17Fine` on for a run, `-TheaterAirNoB17Fine` off, `-TheaterRulesFlip=b17Fine` clicks the card's switch.
   The cloud test: Tools/air_show/air_b17_fine_test.cpp in run.sh (row off reads the base's bytes and numbers, row on
   reads her everywhere), and the airscrews', light shapes', nose art's, figures' and earned colours' tests take
   B17Fine.json from Content/Models with the rest; the Bremen raid is flown through the show with her engines
   (AIR_SHOW_B17_FINE=1). Notes and results: air-battles/b17-fine/NOTES.md.
   **The timing eye** (development only, for this item's run; no row, no option): `-TheaterAirTimeEye=box` rides a
   bomber in the middle of the largest bomber group from behind and above, as the close view rides a bomber (she counts
   as ridden, so she always has her close-up shape), her neighbours' close-up shapes filling the picture;
   `-TheaterAirTimeEye=far` holds the eye 1 km from that group's middle, level with it and abeam, looking at it;
   `-TheaterAirTimeEye=both` is box until two minutes after the eye takes hold, then far. Each holds from 2 s after the
   opening until the battle is over (the flyover, the picture run's rides and a click move the eye for nothing), then
   the run quits by itself 3 s later. The eye turns the speed log on (tc.Speed.Log 1, as -TheaterSpeedLog) and writes one
   line every 5 s: "Air battle: time eye box: F frames a second, worst frame W ms (the speed log's last 5.0 s); near
   shapes drawn N of M on their own meshes; close-up copies made C, of them the finer B-17's B (the most 8,
   -TheaterAirB17FineNear=N); far and light copies K; group G, Q bombers up." ("far" in place of "box" once it stands off.)
   The Mac's run (one sitting, the Mac on mains power with the window in front; 45 frames a second is the mark). The
   Bremen raid has 12 B-17s (the 303rd), not 50: what a 50-bomber raid costs stays arithmetic until such a recording
   is made (tools/air-record). Each launch runs the raid to its end, about 5 minutes:
   1. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirNoB17Fine`
   2. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirB17Fine`
   3. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirB17Fine -TheaterAirB17FineNear=1000` (no guard)
   4. stills, row on, by hand: `-TheaterAirBattle=bremen-b17 -TheaterAirB17Fine -TheaterAirNoseArt -TheaterAirNoseArtEye`
   5. earned colours still: `-TheaterAirBattle=unit_colours_raid -TheaterAirB17Fine -TheaterAirUnitColours` (the raid copied
      in locally as air-battles/unit-colours/r2/NOTES.md says; its 303rd flies B-17s).
   Pass: in runs 2 and 3, every "time eye" line's frames a second at 45 or more where run 1's is, box and far, and no
   worst frame over 100 ms after the opening that run 1 does not have. Send back from each log: every "Air battle: time
   eye" line (leave out the one that straddles the turn from box to far), the "Speed:" lines (game, draw and graphics
   chip ms, memory), "Air battle: finer B-17: on" and, if it comes, "...close-up shapes made, the most a battle keeps",
   and the warm-up's lines ("the raid's N aircraft shapes made ready ... in T ms" and "the opening held S s"): her file
   is read whole about four times, 10.3 MB, so the warm-up grows.
   By eye, row on (a still each, for the art director): a burning engine (fire and smoke on the engine that burns, not
   off the wing); the nose art close (run 4: her panel below the navigator's windows, smaller than the older one's,
   fading out as she draws off, not shimmering); the earned colours (run 5: her rivet and seam lines in the earned
   colour, not olive; past 300 m her spinners and nose band still there); the bomb bay opening and the bombs leaving it;
   the kill tally under her port window (new on screen: the older file had none); her airscrews each turning on its own
   engine; past 1.5 km her light shape (2,000 triangles); and, in run 2 if it comes, a finer B-17 the guard holds back
   within 300 m (standing blades, a closed bay) so that N can be judged. Off: the picture exactly as before.

61. **The raid camera holds steady, and each bomber keeps her place in her box** (release 2; Brian, 25 November 2026
   13:27Z: "the bomber is shaking in the video too like the fighter", and 26 November 04:11Z, watching a raid: "the
   bombing video camera is super choppy", "the german planes kept hopping forward like it was buffering"). Two rows of
   the Battle rules card, each usable without the other, both off until the Mac and the art director pass them; each
   read once as a battle opens (AAirBattle::BeginReplay, BeginLiveCall), never sent to the land rules (FLandLive::Start
   leaves every row whose key starts with "fly" out). Looks only: nothing the rules count reads either.
   **The raid camera holds steady** (FLandLive's rule `flySteadyEye`; `-TheaterAirSteadyEye` on for a run,
   `-TheaterAirNoSteadyEye` off; FAirBattleState::bSteadyEye). On, and flying smooth: the strategy camera is
   AirDesk::Overview's (soft rings, the look carried with the knot it is on, the framing eased; AimEye's three places:
   the start afresh after a ride, the crowd and framing, the look); a scroll of the wheel or trackpad glides to its zoom
   instead of stepping 15% in one frame (AirDesk::Overview::ZoomEase: its own ease, ZoomEaseS 0.3 s, in the distance's
   logarithm and never faster than ZoomMost; a notch 95% there in 0.7 s, under 0.7% of the distance a frame); in a
   picture run only (`-TheaterAirBattleShots`) the two frames after a picture is asked for step no more than a
   sixtieth of a second (not yet seen on the Mac). Off: AimEye's hard rings and Zoom as they were, to the byte. Over
   Bremen's B-17s at x1 the old camera's look jumped 20 px and more 92.6 times a real minute through the battle (106.6
   in the fight); on, 0.0.
   **Each bomber keeps her place in her box** (FLandLive's rule `flyBoxKeep`; `-TheaterAirBoxKeep` on for a run,
   `-TheaterAirNoBoxKeep` off; AirShow::Show::SetBoxKeep, on by default in the flight core so its tests fly it). On, and
   flying smooth: each bomber keeps her slot as her box loses others and only the gaps close up, by the least moves;
   her place is eased on to her slot's; every bomber in her box banks no more than RallyBankMost and rolls eased; a
   straggler drops back from where she fell out. Off: the bombers fly as 30899121 flew them, to the byte (the He 111s
   weaving 0.94 times a bomber's air minute, banked over 5 degrees 9.8% of the time; on, 0.00 and 0.0%).
   The log: as a battle opens, with either row on, "Air battle: the strategy camera is ..." names the camera in use and
   each row on or off (with both off the log is as it was); with the camera's row on, the 5 s "Air battle sky" line ends "The raid camera: the zoom N m, the eye N m off, N jumps
   of the picture over 20 px." The cloud tests (run.sh): air_smooth_probe's report and air_eye_probe's strategy camera,
   frame by frame, to the byte with both rows off (30899121's), each alone on and both on (2464374bb's for that half);
   air_zoom_test, the zoom's glide.
   Look for (`-TheaterAirSteadyEye -TheaterAirBoxKeep`, then each alone, then neither): a raid watched as a player
   watches it, no zooming and no resizing of the window, the picture going with the bombers without a jump; the
   bombers holding their boxes level; then a scroll of the zoom gliding; the opening log line and the sky line's jumps
   (only with the camera's row on: judge them near 0 by themselves, there is no count with the row off to set beside).

62. **Turning airscrews** (release 2; Brian, 26 November 2026 04:00Z: "the b-17 propellers didnt look like they were
   spinning"; on 20 November "the japanese zero's propeller didnt spin"). Past 300 m from the eye (450 going out), the
   whole of the Overview (434 to 832 m from its crowd), every aircraft is drawn from its far shape, as a copy, and that
   shape kept every blade of every airscrew standing still; on the finer B-17 and on every newer model (the Bf 109 and
   Fw 190 among them) its modeller's see-through blur disc was drawn solid too (its file's "clear" is not read, and the
   copies' paint is opaque), dark, with the still blades through it. Only the near shape turned its discs. Looks only:
   nothing the rules count reads it.
   How: AAirBattle::PropSpinOn reads the Battle rules card's **Turning airscrews** (FLandLive's rule `flyPropSpin`; its
   key begins "fly" only so that FLandLive::Start passes it over; never sent to the land rules) once a battle, as its
   first shape is made. On, every shape is kept under a key of its own (`|screws`: the shapes are kept for the whole run,
   so a battle with the row off draws what it drew before). Its far shape loses its blades and its blur disc
   (AirScrew::StripScrews finds the far mesh's screws as the near mesh's are found: the same hubs on every aircraft,
   Tools/air_show/air_prop_spin_test.cpp), and keeps everything else (boss, hub, cowl, spinner); its light shape is made
   from that, with no haze (an airscrew is 2 or 3 pixels there). The copies draw each airscrew as an even, faint haze
   (AirScrew::MakeDisc, 24 steps round, 288 triangles, colour 222224, alpha 0/70/60/0 out from the boss) on
   M_ScrewHaze, M_Highlight's look flagged for instanced meshes (Tools/build_content.py builds it when it is missing; it
   must be built on the Mac and its .uasset committed: without it the log says so once and the far shapes keep their
   blades standing, as with the row off, so that no aircraft is ever drawn with no airscrew at all). Close to, the
   turning disc keeps its 576 triangles and trails a stronger smear behind each blade (darkest at the blade, a sharp
   edge ahead, a faint haze between), near black (8, 8, 8): both inks take a point's colour bytes as linear light, with
   no Power 2.2 as M_MapSurface has, so the old disc's 30 was a mid grey. An engine dead and feathered
   still shows its blades standing still: close to as before (BladesOf), and far off its bomber leaves the copies for
   its own mesh, its far shape with the feathered screw's own blades (kept apart as they were taken out, section 6) and
   the running ones' haze (section 5). The discs and the haze sort against the clouds as the air fight's effects do (0
   seen from over the clouds' base, -30 from under it); before, a disc's 0 drew it over every cloud, the ones hiding its
   own aircraft too.
   Cost (counted, not timed): no draw call more per aircraft; one see-through draw more per copies' mesh that has haze
   (its far shape with and without shadow: at most 2 a model, about 6 in the Bremen raid; with the row unitColours on,
   each colour look is a shape of its own, so 2 a look); the light copies none. A
   B-17's far copy 5,970 opaque triangles and 1,152 of haze, against 7,122; the finer B-17's 18,202 and 1,152, against
   20,514; a Bf 109's 4,454 and 288 against 4,770. Each far shape's file is read once more as it is made (the finer
   B-17's 10.3 MB), so the warm-up grows. A bomber feathered past 300 m: its own mesh, two or three draws, while it is
   in view, and its whole far shape even past 1,500 m (not the light one).
   What it promises, and what it does not: past 300 m, all of the Overview, a B-17's airscrew is 4 to 8 pixels across
   in the picture the game draws, and its haze does not turn: no frozen blades and no black discs, a faint even blur
   (12.6 and 11.6 levels darker than the sky at 434 and 832 m in the test's painter; against dark ground, about sRGB
   80, it comes out a few levels lighter than the ground, arithmetic). Whether that reads as a turning airscrew is the
   art director's call on the Mac. Only close to (rides, under 300 m) is a turn drawn.
   `-TheaterAirPropSpin` on for a run, `-TheaterAirNoPropSpin` off, `-TheaterRulesFlip=flyPropSpin` clicks the card's
   switch. The cloud test: air_prop_spin_test in run.sh (every aircraft in Content/Models and Old: one haze a screw, no
   blade or blur triangle left far off and nothing else taken, each screw's blades kept apart; the near disc changes the
   picture 64, 51 and 36 levels of 255 a frame at 60 fps at 50, 150 and 280 m against the old disc's 13, 12 and 11,
   which the test checks fall short of 30; the haze stands 12.6 and 11.6 levels off the sky at 434 and 832 m; the row
   off read from the source: those checks count lines of text, they show the guards are there, not how they behave, so
   the Mac's run 1 against a build of the branch's base is the real proof that off is byte for byte as before) and
   air_light_test built with -DAIR_LIGHT_SCREWS (every light shape, Content/Models and Old, held within half a pixel
   of the far shape without its airscrews).
   The pictures are the test's own software painter at the scene's real scale (about 1,050 pixels across, 1,008 a
   radian), not the Mac's: TSR may even out the near smear (see-through draws write no motion), which only the Mac shows.
   The Mac's run (build_content.sh first, for M_ScrewHaze): the Bremen raid, the Overview and a ride, at 1x and at 1/2
   speed (keys 2 and 1), each launch to its end:
   1. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirNoPropSpin`
   2. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirPropSpin`
   3. `-TheaterAirBattle=bremen-b17 -TheaterAirTimeEye=both -TheaterAirPropSpin -TheaterAirB17Fine`
   4. stills by hand: `-TheaterAirBattle=bremen-b17 -TheaterAirB17Fine -TheaterAirPropSpin`, and the same without
      `-TheaterAirB17Fine`.
   Pass: run 2's "time eye" lines' frames a second within 1 of run 1's, box and far, and no worst frame over 100 ms that
   run 1 does not have; the log says "turning airscrews: on" with M_ScrewHaze, and no "are not its near ones". Send
   back the "time eye" and "Speed:" lines (draw ms against run 1), the "turning airscrews" lines and the warm-up's lines.
   By eye (a still each, for the art director): at the Overview no still Y of blades and no black disc with a yellow rim
   on any B-17, Bf 109 or Fw 190, a faint grey haze at each engine; in a ride the near discs' smear seen to turn, not
   shimmering; a bomber crossing 300 m with no jump from a turning disc to still blades; a feathered engine's blades
   standing still, near and far; from under the clouds' base, the haze and discs behind a cloud, not over it (and, a
   guess: ground smoke or rain behind a bomber may draw over its discs there, as over the air fight's tracers today);
   no ghost trail behind the haze when the camera pans with the formation (TSR, a guess); no grey checkered discs
   anywhere (M_ScrewHaze missing on a copy). Off: the picture exactly as before, compared with the branch's base.

81. **Bombers fly a tight combat box** (release 2; Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen
   B-17 raid: "why are all the bombers skattered like this? was this normal?"). It was not: the box was laid from the
   rules' own width and depth, 1,826 feet wide for Bremen's twelve and 3,547 for a group of 24, a wingman 151 to 195
   feet off his leader's wingtip, where the 8th Air Force's boxes flew 50. A row of the Battle rules card, off until
   the Mac and the art director pass it, read once as a battle opens (AAirBattle::BeginReplay, BeginLiveCall), never
   sent to the land rules (FLandLive::Start leaves every row whose key starts with "fly" out). Looks only: nothing the
   rules count reads it, and every fall, parachute and hit is the same with it on or off (the sticks drawn are the
   same on the two recorded raids of 24; over Bremen one more of the box lets hers go with it, 9 where 8 were).
   **Bombers fly a tight combat box** (FLandLive's rule `flyTightBox`; `-TheaterAirTightBox` on for a run,
   `-TheaterAirNoTightBox` off; AirShow::Show::SetTightBox, off in the flight core too). It needs the row above, each
   bomber keeps her place in her box (`flyBoxKeep`), on as well: with that one off the box is tight but a bomber
   falling out of it drops back across it, and on the three recorded Bremen raids two bombers came within 1.2 spans
   level of each other in 154 to 894 frames a battle (to 0.06 spans). The log says so as a battle opens: "Air battle:
   "Bombers fly a tight combat box" (flyTightBox) on.", and with flyBoxKeep off (or not flying smooth) the line goes
   on "; "Each bomber keeps her place in her box" (flyBoxKeep) is not flying with it, so a bomber falling out of the
   box drops back across it".
   On: a day bomber box (not by night, and not a torpedo or dive bombers' group, which flew their own runs and keep
   SlotOf's places) is laid as the real ones were (AirShow::TightSlotOf): a wingman level with his leader, 50 feet
   (TightClearM) clear of his wingtip and his tail (the B-17 Pilot Training Manual, Headquarters AAF 1943, "Formation
   Flying": "50 feet clearance between the wingtip of the lead airplane and the wing airplane", "between the tail of
   the lead airplane and the nose of the wing airplane", and "maintain this horizontal clearance whenever vertical
   clearance is less than 50 feet"); each flight 75 feet up or down from the one beside it (the 303rd Bomb Group's
   formation SOP of 15 October 1944: the high flight "high (approximately 75 feet) and to the right", the low ones
   "low (approximately 75 feet)"; "as shallow as possible"), each flight at a height of its own; the next row of
   flights 100 feet (TightRowM) behind and a whole stack 150 feet (TightStepM) (the manual's high and low squadrons,
   "150 feet above and 100 feet behind" and below); a second box of 24 in trail 50 feet behind the first's last tails
   and four stacks under it. A box the rules have shaken ("loose") opens to the 1942 group's 100 feet (TightLooseM);
   one come apart ("broken", or in a rout) twice as wide and a third higher, each bomber a little off her place.
   (Roger Freeman's Mighty Eighth War Manual, pp. 42-43, as the Wikipedia article "Combat box" quotes it: the early
   group "600 ft high, 500 ft deep, and nearly 2,500 ft across", the 27-plane box of 1945 "750 ft vertically, 650 ft
   from front to back, and 1,170 ft laterally".)
   With the box that close, three things move as well, each only with the row on. One falling out of it (a straggler,
   Show::Reconcile) first drops back level where she is till she is behind its last row (Craft::bStragOut,
   TightTailOf), and only then goes down, never down through the flight under her. A replacement for a lost place
   (FreeSlot) is made in its own lane 250 m behind the box and is not made while a straggler is still inside it
   (StragInBox; over Bremen one was made 0.03 spans from a straggler for 4 air seconds). One joining comes up her own
   lane, straight behind her place at its height (Show::TightJoin): off it, she drops back level where she is till she
   is behind the last row, crosses to her lane there and only then closes up; while the box turns to rally she waits
   behind it, flying its turn where she is (over Bremen, matching the swing of her waiting place 200 m behind the lead,
   a B-17 ahead of her box slid in across its lanes to 0.73 spans level from one of its low flight). And a fighter on a
   line through a bomber of the box within 1.5 air seconds (ClearAheadT) pulls his nose over her or pushes it under
   her, whichever side of her he is on, to pass 12 m (ClearMissM) clear (Show::ClearOfBox): only his line, never his
   target, and never on his run in, with a burst the battle counted on him or his fall told, nor with rounds in the
   air about his way (pulled out of their way regardless, over Bremen two rounds ended on a fighter with no strike
   drawn).
   Measured (air_tight_box_test, flyBoxKeep on, before and after): Bremen's twelve, 1,826 feet wide, 1,238 deep and
   289 high, to 818, 399 and 225; the nearest bomber at her own height 97 m (3.1 spans) to 60 m (1.9 spans), the
   wingtip gap 151 feet to 50 and nose to tail 115 to 50. The two recorded raids of 24 (one escorted): 3,547 feet wide,
   1,239 deep and 537 high, to 1,226, 499 and 525; wingtip gap 195 feet to 50. The closest two bombers ever came within
   50 feet of each other's height: 1.06, 1.10 and 1.10 spans level, in 9, 119 and 119 frames under 1.2 spans; on, 1.46,
   1.48 and 1.35, in none. The fighters' passes: 68, 175 and 108 to 67, 189 and 112. Still open: a fighter is drawn
   through a bomber's airframe in 2, 1 and 6 quarter seconds a battle where the box as it was had 0, 0 and 1, each on
   his run in, held on his line by rounds counted on him, or with rounds in the air about him, where a pull would
   draw a hit the rules did not count or miss one they did.
   Off: the box as it was, to the byte (air_tight_box_test's report with the row off is bd9c59553's,
   data/tight-box-off-bd9c59553.txt; air_show_test's tracks too). The cloud tests (run.sh): air_tight_box_test
   --slots (every bomber model's box, tight, shaken and broken, against the manual's clearances), Bremen and Oahu
   flown with it on (in her box, never two within 50 feet of height closer than 1.2 spans level; the nearest at her
   height at the manual's wing position; no wider than the early group's 2,500 feet; the fighters still fly their
   passes), the report with it off to the byte, and air_show_test over every recording with it on
   (AIR_SHOW_TIGHT_BOX=1).
   Look for (`-TheaterAirBoxKeep -TheaterAirTightBox`, then `-TheaterAirBoxKeep` alone): Bremen's B-17s from the
   strategy camera and from a chase on one, the box a close block of four flights stepped up and down, wingtips 50 feet
   apart; one hit falling back out of it behind and under, not down through it; a replacement coming up from behind in
   her own lane; the fighters going through and past it, over and under the bombers, not through one.
   Mended after review (each only with the row on). Over Oahu air_show_test failed two checks with it on: the fights
   drawn about the tight box put the battle's 72.9 s loss for the Zeros and its 36.2 s one for the 15th on a Zero and
   a Warhawk fighting at 410 and 519 m over the torpedo Kates (with the box as it was, on one at 3,111 m and one at
   3,429 m), and still flying at their looks' 66 and 60 degrees down, never under 35 m/s, they struck 55 and 20 s
   early; such a fall now holds its nose no steeper than the battle's time allows at that pace (Show::PilotFall). And
   the deck checks' own plays never had the row: with the deck laid where the row's falls began, a Kate hit in her
   pilots 3 m under its base reared up 90 m into a tile; the plays now carry the main play's row, and a fall begun under
   the deck's base never climbs back into it. A bomber falling out of the box again starts inside it (air:straggle
   clears Craft::bStragOut, which a straggler taken back or regained kept, letting a replacement be made in her lane).
   air_tight_box_test now also fails on any two of a kept box flying within 1.2 spans level, a straggler and one
   joining too (a joiner flown straight to her place: 95 frames over Bremen, where the in-box count stayed 0); its
   sixth argument plays the show on dice of its own. Still open: over Bremen at 30 such dice, 14 still bring a
   straggler and a joiner that close (a wingman moving up to lead her flight who falls out on her way and drops back
   along her old lane, which its replacement then comes up; one going down behind the box past the lane of a flight
   under her; one swept through a joiner waiting out the rally); holding the replacement till the straggler is clear of
   the lanes left 9 of 30, moved the rest elsewhere and failed the recording's own dice, and is not in.

82. **Gunners hold fire with a friend in the line** (release 2; Brian, 27 November 2026 01:17:18Z: "make sure the bomber
   gunners dont shoot at the other bombers when trying to hit a fighter"). Real turrets had interrupter cams and
   fire-cut zones for their own aircraft, and gunners held fire when a friendly plane was in the line. The scene's
   gunners already never fired through their own aircraft (Show::OwnClear) and no round was ever drawn through another
   aircraft (Meets keeps a stream 0.4 to 0.7 m off every airframe, and ends a miss short of one farther on), but nothing
   kept a stream off a friend by more than that. Measured with the row off (Tools/air_show/air_gun_line_test, three
   plays of each raid at the air show test's own dice, a friend being any aircraft of the gunner's side but his own: the
   bombers of his box and the others, an escort, one going down): on the Bremen raid one gunner's stream in eight (352
   of 2780) passed within 5 m of a friend's reach, 4.8% of the gunners' stream frames, with 840 rounds within 3 m of a
   friend's airframe and 140 ended within 6 m of one; on the typical join (bremen-b17-typical) one in six (1025 of
   6323), 6.5%, 2502 rounds; on the escorted join one in six (1212 of 7195), 6.9%, 2843 rounds; on the Hampshire day
   raid one in ten (377 of 3917), 3.1%, 422 rounds; Oahu 1.9% and Midway 1.2% of the frames (two plays). Of the gunners'
   kills the battle counted, 2 of 9 on the typical join and 2 of 9 on the escorted were struck by a stream that had
   crossed a friend. No strike was ever drawn on a friend, and today's checks ("no round is drawn through an aircraft
   that flies on") hold for other bombers too: what Brian saw was streams grazing them, and streams that stop on a
   bomber's skin (ended short of her) as if they struck her.
   How (on for everyone, with no row, since 11 December 2026: see the end of this item; it was first the card's row
   `flyGunLine`, read as a battle opened into AirShow::Show::SetGunLine): on, in FireGuns a bomber's gunner fires no stream whose rounds, flown as the kit flies
   them and each friend flying on as it flies (Show::FriendInLine, PassBy), pass within GunLineM (5 m) of a friend's
   reach (half her span or her length, the larger; a falling one with her fall's room), from his muzzle out to where
   that stream's rounds end (on the fighter, short of an aircraft farther on, or their tracer's life): he holds. A burst
   the battle counted is never dropped by it: GiveGunners gives it only to a window whose line to the fighter is clear
   of friends (the named bomber's other windows first, as before); a gunner carrying one whose line a friend crosses
   holds, and after GunLineWait (0.75 air s) with none of its rounds struck or on their way hands it back (Unbook), to
   be taken up by a window with a clear line; a loss whose time runs out while a window bears on its fighter with a
   friend in the line waits on for the line to clear, 0.25 s at a time, never past 30 s from when it was first held nor
   past the battle's end (the limits AwaitsGunners and Unbook already keep). Who falls, when the battle has it, and
   every hit are the battle's either way. Off (now a test's SetGunLine(false) only): the gunners fire as they had, to the byte (the
   base's track CSVs and the air show test's report, its timings aside, match the head's, every recording). With it on:
   no gunner's stream frame has a friend within 3 m of her reach of its line, and a few dozen in all (10, 22, 23 and 0
   frames of some 120,000 to 250,000 a raid) within 5 m, a friend having turned toward the line after the hold looked;
   no round within 3 m of a friend's airframe (none through, none striking, as before). The gunners fire a little less,
   one to three points of the frames a fighter is in a window's arc: Bremen 48.6% to 45.9%, typical 38.3% to 36.6%,
   escorted 40.4% to 38.1%, Hampshire 49.4% to 47.9%, Oahu 45.7% to 44.7%, Midway 41.3% to 40.8%. Of the gunners' kills
   the battle counted, 5 on the typical join waited for a friend to clear (3 handed to another window) and 2 on the
   escorted (1 handed); every loss a friend's line held was then seen struck (4 typical, 5 escorted), none shown without
   its burst. Seen struck first: typical 9 of 9 either way; escorted 7 of 9 against 9 of 9 off (over six plays 13
   against 15 of 18). The two shown with no strike were never held by the row: released at their time, as today, with no
   window bearing on their fighter, the fight having flown on differently from the moment an earlier kill waited (the
   off plays lose some the same way, 3 of 18 over six). Falls, losses and hits the same, every play.
   There is no switch or command line for it now (it had `-TheaterAirGunLine`, `-TheaterAirNoGunLine` and the card's
   row); the log as a battle opens has "Air battle: gunners hold fire with a friend in the line (a fault mended, on for
   everyone): ..." (AirBattle.cpp, GunLineSay).
   The cloud test: Tools/air_show/air_gun_line_test.cpp in run.sh, beside the others: each recording flown with the row
   off and on, the same dice, watched as the eye sees it; with it on, no gunner's stream frame with a friend within 3 m
   of her reach of its line, no gunner's round through or within 3 m of a friend's airframe, no strike on a friend, no
   gunners' kill the battle counted shown without its burst because the hold kept it, as many seen struck first as off
   (less one in ten for the dice), as many falls (run.sh flies the Bremen raid, Midway and Oahu, two plays each; on the
   escorted join, which it does not fly, that floor fails, 7 against 9, as above); and the game's text (no card row,
   no SetGunLine in AirBattle.cpp, on in the core and logged as each battle opens). Then the Bremen raid through the
   whole show with it off (AIR_SHOW_GUN_LINE=0, the old picture; every other run of the air show test flies it on, as
   the game does), every check of the air show test holding. AIR_GUN_LINE_PLAYS=N flies more plays;
   AIR_GUN_LINE_TELL=1 tells each case.
   Look for, on the Mac (`-TheaterAirBattle=bremen-b17`), from the close view on a bomber in the box as the fighters
   come through: before it, now and then a stream from a waist or tail gun ran along or past the next bomber's wing, or
   stopped on her; now none does, and the box still fires on every
   fighter that comes in. The fighters the gunners bring down still go down (the dispatch tells the same losses).
   Mended after review (row on only; off is still the head's to the byte: track CSVs and the air show and gun line
   tests' row-off reports match on Bremen, Midway and Oahu, timings aside). The hold of a loss whose time is up while a
   window bears with a friend in its line read GiveGunners' mark, made a frame earlier, only when a frame was 0.1 air s or
   shorter, so at x4 below 40 frames a second or in the x10 run home it never held; it now reads the mark of the frame
   before at any pace (Show::LineWaits). A gunner hands a counted burst back only GunLineWait after his true aim (OnAt),
   not while still ranging past the fighter where GiveGunners never looked, and only if a friend held him the frame
   before (Shot::LineLast), not a line that cleared while his gun was off it: over four row-on plays the typical join's
   hand-backs went from 4 (two while ranging, two 0.2 and 0.6 s after his last hold, one booked again to the same mount
   the next frame) to 3, the escorted join's from 1 to 0, none early or stale; seen struck first and no loss shown
   without its strike as before. run.sh now also flies the gun line test on Tools/air_show/data/bremen-b17-typical.json
   (the Content raids count no gunners' kill, so their kill checks passed as 0 of 0) with AIR_GUN_LINE_WANT_KILLS=1,
   failing unless kills are counted there and a window was passed over, a counted burst waited and one was handed back;
   and the test asks LineWaits directly at every pace from 0.033 to 2.0 air s a frame, since no play reaches that hold.
   Two rows now time each hand-back by the core's marks (Checks::GunLineMarks, row on only): none sooner than
   GunLineWait after the later of the hold's first frame and the true aim, none without a hold the frame before (that
   fixture flown three plays, as only the third hands back a burst held before its true aim).
   A fault mended, on for everyone (the design director's ruling of 28 November 2026 02:14Z, carried into the game by
   the air formation thread of 11 December 2026): AirShow::Show's bGunLine is true from the start and AAirBattle never
   sets it; the card's row `flyGunLine` and its command lines are gone. SetGunLine(false) is a test's old picture only:
   the reports run.sh holds to the byte from builds before the hold (air_smooth_probe's shake reports, air_eye_probe's
   frames, air_tight_box_test's with the tight box off) are flown with it off, and say so where they set it; every other
   test and the show's checks fly it on. The gun line test's kill fixture on the typical join flies as its numbers
   were taken, the bombers' place row off (AIR_GUN_LINE_BOXKEEP=0: 65 windows passed over, 5 counted bursts waited, 3
   handed back), and again with the tight box on (AIR_GUN_LINE_TIGHT=1: 203, 6 and 5); with the place row on and the
   tight box off the fighters there come through where no held window hands one back (148, 2 and 0), which its
   hand-back rows cannot time.

87. **The box closes up, an engine out loses her place, escorts over their bombers** (release 2; Brian, 11 December
   2026, after a raid on his Play build: the bombers should be "stacked on top of each other and front and back ...
   rather than them being all side to side"; "when bombers get shot down, the formation should tighten back up to
   remain that box coverage to protect each other"; "if an engine goes out, they start slowing down and losing their
   spot in the formation, which makes it easier to be picked off"; "the fighters that were covering the bombers were
   way out ahead ... The fighters should be flying above the bombers to protect them in a realistic manner, not way out
   in advance"). The air formation thread's work (branch air/formation; its NOTES.md in the air-fix-1211 notes).
   Three rows of the Battle rules card under "Bombers fly a tight combat box", each read once as a battle opens
   (AAirBattle, BeginReplay and BeginLiveCall, into AirShow::Show), never sent to the land rules, looks only, and with
   the tight box itself shipped on (Release2Ship; item 81 is that box, its row `flyTightBox`):
   - **The box closes up after a loss** (`flyBoxClose`; `-TheaterAirBoxClose` / `-TheaterAirNoBoxClose`;
     Show::SetBoxClose, Show::CloseUp): in the tight box, BoxCloseWait (4 air s) after a gap opens the bomber of its
     rearmost place moves up into the foremost gap, one at a time, back level behind the last row, across to the gap's
     lane and up it; the box's lead lost with his flight, the high flight's leader takes his place (the 303rd Bomb
     Group's formation SOP of 15 October 1944: "aircraft move up from the rear to fill the vacancies", "the Leader of
     the High Section takes over the Lead of the group"), never one still joining it. No move while a straggler is in
     or just behind the box in its lanes (StragNear), a wingman flies to lead her flight (LaneLeft), one joining is
     still behind the last row, or the box is on its run, rallying or broken. Off: the gaps as before.
   - **A bomber with an engine out loses her place** (`flyStragFall`; `-TheaterAirStragFall` / `-TheaterAirNoStragFall`;
     Show::SetStragFall): one the battle keeps in her box with a dead engine (its fire out, the airscrew feathered)
     sags SagBackM (25 m) back down her own lane and SagDownM (3 m) down, eased; one falling out of a tight box drops
     back level through it and, behind its last row, goes out to her own side, past its widest place and StragClearM
     (60 m) more (StragApartSpans between two going out on one side), before she goes down; the enemy fighters going in
     on a box mark an engine-out bomber a little sooner (MarkBomber). Who falls out, how far and when she is lost stay
     the battle's: sim.ts already makes a straggler the box's next loss (nextDown), and over 40 battles each (a German
     He 111 raid on Alsace, a French raid on the Ruhr) a bomber out of her formation was lost about 410 and 109 times as
     fast an aircraft-minute as one in it (0.0039 against 1.598, 0.0469 against 5.10), 53% and 42% of the losses
     stragglers first; so no rules change. Off: as before.
   - **Escorts fly over their bombers** (`flyEscortOver`; `-TheaterAirEscortOver` / `-TheaterAirNoEscortOver`;
     Show::SetEscortOver): every escort of a box made at its station over the box as the battle opens (close escort was
     made 1,500 m out level beside the box and climbed); a free sweep, which the rules place 7 km ahead of its box from
     the first second (doctrine.ts escortRoles, the 1944 role; book.ts SKY.escort.ahead), flies SweepOverM (1,500 m)
     over and SweepAheadM (1,000 m) ahead of its box, its fours spread across it and weaving, until the enemy's fighters
     are within SweepOutFrom (30 km), and then goes out to the rules' place to meet them (Doolittle's sweeps, "they
     would fly ahead, look for German fighters, and attack them where they found them": John T. Correll, "Targeting the
     Luftwaffe", Air & Space Forces Magazine, March 2018). The rules' roles and counts untouched. Off: as before.
   The log as a battle opens has a line for each row on ("Air battle: "The box closes up after a loss" (flyBoxClose)
   on.", and so on, AirBattle.cpp FormationSay); with all three off it is as it was. Off, each row is the head's to
   the byte (air_tight_box_test's report with the tight box off is still data/tight-box-off-bd9c59553.txt, the smooth
   probe's and eye probe's golden reports hold).
   With them, the tight box mended (with the box on, whether the rows are on or off; item 81's "Still open"):
   - a replacement the battle has for the box waits only for its own lane (Show::LaneBusy: one out of her place at the
     height of its lane, LaneBusyM, and within LaneBusyNear of where it comes up, now, 3 and 6 s on) and takes the first
     free place whose lane is clear (FreeSlot from a place on), where it had waited for the whole box (StragInBox and
     the rest): Bremen's box with the tight box on had flown 12.5% of the battle's bomber-seconds short of its count and
     108 air s with under half of it (all rows on, 20.4% and 275 s, 1 or 2 sticks let go of 9); now 4.5% and 0 (rows
     off) and 1.9% and 0 (rows on), 9 sticks; over the show's 30 dice at most 12.6% and 152 s (rows off) and 8.5% and
     22 s (rows on); Oahu at most 1.9% and 0;
   - one joining closes on her place no faster than JoinCloseMost (8 m/s) and eased to stop in it (JoinEase; one had
     overrun her place by 80 m at 17 m/s); a wingman does not move up from the bomb run till the box has rallied (its
     frame jumped 46 m from the lead to the box's place); the box's rally turn and a straggler's place in it are flown
     with the turn's own rate (feed-forward), a straggler's bank no more than RallyBankMost and 5 degrees (one rolled to
     30.6); a straggler held only by one joining under her;
   - no replacement is made where rounds already on their way would come through her: in the tight box InStream flies
     each round as the kit does, slowed and falling, to its own end (bSlowed; straight on, a fighter's burst a second
     out was by, and over Bremen came through a B-17 made 250 m behind her place a moment later).
   Measured (air_tight_box_test, both box rows on, against item 81's box): on the show's 30 dice, no two of a box and
   none of it flying (a straggler and one joining too) within 50 feet of height closer than 1.2 spans level, Bremen and
   Oahu, rows on and off (item 81 had 14 of 30 Bremen dice bringing a straggler and a joiner that close); Bremen's box
   818 ft wide, 399 deep, 225 high, the nearest at her height 60 m. Places with an engine out sagging: 90 over Bremen's
   30 dice, 270 over Oahu's; stragglers out to the side first: 83 and 54. The box's gaps (places none hold ahead of its
   last): on the default dice 0.37 a second on average with the rows on, 0.88 off; over 30 dice a gap open in 27% of
   Bremen's air seconds either way (one joining takes 30 to 40 s to come up 250 m), and moves up from the rear few (8
   over Bremen's 30 dice, 49 over Oahu's): mostly the battle's replacements fill the gaps, up their own lanes. Escorts
   (air_escort_test, Tools/air_show/data/bremen-b17-1944.json: Bremen's set piece of tools/air-record dated February
   1944, seed 388269, whose American escort the rules fly as a sweep): row off, the sweep's first second 7,009 m ahead
   of its box and 20 m over it, through the approach 6,991 m ahead and 20 m over; row on, made at its station, its first
   second 1,048 m ahead, 1,142 m out and 1,572 m over, through the approach 1,055 m ahead and 1,572 m over. Close escorts
   (Bremen, Oahu, Midway): off, their first second some 1,500 m out and level; on, at their station, 901 to 913 m over
   and 1,254 to 1,261 m out. The gunners in the tight box (Brian's 27 November ask, item 82; the gun line test's kill
   fixture with AIR_GUN_LINE_TIGHT=1): no round through or within 3 m of a friend's airframe, no strike on one, 213
   windows passed over for a friend in the line, 6 counted bursts waited and 5 handed back (item 82 had 203, 6 and 5).
   The cloud tests (run.sh, the block after the tight box's): air_tight_box_test on Bremen and Oahu with both box rows
   (AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1): the tight box's gates, the lead's place never given to one joining while one of
   the box flies hers, and as many as the battle has (no more than a tenth of its bomber-seconds short, no more than
   30 air s with under half of it); air_escort_test over every recording and the 1944 set piece with the escorts' row
   (each escort made at its station over its box, and through the approach over it and no more than 3 km ahead); and
   air_show_test over every recording with all four rows on (AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1
   AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1; their reports and tracks in $OUT/formation). air_tight_box_test's sixth
   argument flies the show's own dice; AIR_BOX_TELL=1 tells each episode.
   Look for, on the Mac (`-TheaterAirBattle=bremen-b17`, the rows as shipped; then `-TheaterAirNoBoxClose
   -TheaterAirNoStragFall -TheaterAirNoEscortOver` for the old picture): from behind and from the side, the box in
   four flights stacked 75 feet over and under each other and a row behind, not spread across; a bomber hit with an
   engine out, her airscrew feathered and smoking, a little back and down in her place, and one falling out going back
   and out to her side before she goes down; a bomber lost, another coming up from behind in that place's lane to fill
   it (through a rally she waits behind the box); the Mustangs over the box from the start, weaving, not ahead of it;
   on the 1944 raid the sweep over and a little ahead, going out to meet the Focke-Wulfs as they come.
   Still open: moves up from the rear are rare (above), so a box whose battle has no bombers left to send keeps a gap
   in its front rows longer than the SOP's; a replacement waits 370 m behind the box through its whole rally turn;
   air_show_test over the 1944 set piece fails the same three checks with the rows off as on (the stage ground and sky
   paint look for /Stages/oahu.json beside a recording kept outside Content, and its gunners' kills seen struck), so
   run.sh flies that recording through the escort test only.
83. **The bomb run: the doors open, the lead drops first, the doors shut once the bay is clear** (release 2; Brian, 27
   November 2026 01:18:42Z: "how about opening bomb bay doors and dropping bombs?", 01:18:50Z: "the lead plane should
   always be the one to drop first", 01:18:58Z: "then they close the bomb bay doors"). Most of it was there before
   (item 8, and the drop on the lead's), and stays as it was with the row on or off. Measured as it is
   (Tools/air_show/air_bomb_run_test, Bremen's B-17s, the row off):
   - the doors: the box's doors open together on its run (BayLead, 10 air s before the run is done): they start to open
     10.0 to 11.4 air s before her first bomb, within 0.0 air s of each other, and are full open 7.5 to 9.0 before it;
   - the lead first (Show::DropOnLead): the bomber at the head of the box (Show::BoxLead, the first place of the box
     flying hers) lets his stick go first, and each of the others hers as her bombardier sees his bombs leave,
     DropOnLeadLeast to DropOnLeadMost after his first. Over Bremen the box's lead as it set out (13) was shot down
     before the drop, and the next at its head (17) dropped first, the rest 0.67 to 1.47 air s after him (the middle
     0.87), none before; over Oahu the Kates' the same (0.93 to 1.73 s after their lead's). The 303rd Bomb Group's
     bombardiers' SOP of 15 October 1944 has it so: "all wing Bombardiers will drop their bombs on their respective
     section Leader's release", and a deputy takes the lead when he is down ("The Leader of the Low Squadron will be
     the Deputy Leader if the Leader aborts or cannot bomb before the I.P.");
   - the bombs: each leaves level with her and noses down as it falls (0.3 degrees nose down as it leaves, 7.0 a
     second into the fall, 20.0 at 3 s, 36.6 at 6 s, the middles of 96 bombs); a bomber with no bay (Oahu's Kates,
     each with her one bomb slung under her) has no doors;
   - the doors shut: they started to shut 0.03 air s after her last bomb and were shut 2.5 air s (BayShutS) later,
     where item 8 has them start "about 1.5 s after the last bomb". That is the one thing built here.
   **Bomb bay doors shut once the bay is clear** (FLandLive's rule `flyBombRun`; `-TheaterAirBombRun` on for a run,
   `-TheaterAirNoBombRun` off; AirShow::Show::SetBombRun, off in the flight core too), off until the Mac and the art
   director pass it, read once as a battle opens (AAirBattle::BeginReplay, BeginLive), never sent to the land rules.
   Looks only: nothing the rules count reads it, and no aircraft flies differently for it (air_show_test's tracks with
   it on are the tracks with it off). On, a level bomber's doors stay open StickSteady (1.5 air s) after her last
   bomb, while her bombardier sees that all her bombs have gone and she still flies wings level on her heading, and
   only then start to shut, as she rolls into her box's rally turn (Show::Bays): "the bomb bay is checked to see that
   all bombs have gone and then the doors are closed" (b17flyingfortress.de, the bombing mission), and after "Bombs
   Away" the bombardier "will take down his necessary data and close his doors and shut off the power switches" (the
   303rd's bombardiers' SOP). Over Bremen, on: they start to shut 1.53 air s after her last bomb and are shut 2.5 air s
   later (open 15.7 to 17.1 air s in all, where they were 14.2 to 15.6). Off: as before, to the byte. The log, only
   with it on: "Air battle: "Bomb bay doors shut once the bay is clear" (flyBombRun) on: each bomber's doors held open
   1.5 air s after her last bomb."
   The cloud tests (run.sh): air_bomb_run_test over Bremen and Oahu with the row on (the bomber at the head of the box
   first, none before him; the box's doors open together, within a second, and full open before her first bomb; her
   doors start to shut StickSteady after her last bomb, and are shut within BayShutS more; the bombs leave level and
   nose down), its report with the row off to the byte with ccc391215's (data/bomb-run-off-ccc391215.txt), and
   air_show_test over every recording with it on (AIR_SHOW_BOMB_RUN=1: each bay's doors shut within StickSteady and
   BayShutS of her last bomb).
   Not built, for Brian: how long before the release the real doors stood open (the run from the IP was minutes;
   here they open 10 s before, BayLead); the deputy here is the next at the head of the box, where the 303rd's was the
   low squadron's leader; and an He 111 stowed her bombs nose up in cells and they left her tail first, where here
   every bomb leaves level.
   Look for (`-TheaterAirBombRun`, then `-TheaterAirNoBombRun`): Bremen's B-17s on their run from a chase on one and
   from the strategy camera: the box's doors swinging down together; the lead's stick first, then the rest; after her
   last bomb her doors still open a breath while she flies on level, then shutting slowly as she rolls into the turn.
   Mended after review: the row's Unreal side had no cloud test (the runs above set the row on the Show directly), so
   a battle that stopped reading the card, or a row that shipped on, would have passed every check. air_bomb_run_test
   --source now reads LandLive.cpp and AirBattle.cpp, as air_b17_fine_test does for its row, and fails unless the row
   is on the card off by default (-TheaterAirNoBombRun, false, -TheaterAirBombRun) under its "fly" key, the battle
   reads flyBombRun, and BeginReplay and BeginLiveCall each set it on the Show after AirFeed::Apply, saying so in the
   log only when on. run.sh calls it on its own, outside the byte-held row-off report. Nothing in the game changed.
84. **The raids' slower pace** (Brian, 27 November 2026 01:19:44Z: "the bombers look like they are going to fast past
   the clouds", and 01:19:53Z: "lets try making the 1/2 speed the normal speed of their flight"; 26 November 04:15:36Z:
   "i still think it runs better at 1/2 speed visually"). With the Battle rules card's **Raids fly at the slower, real
   pace** on (rule `airRealPace`), the x1 he sees runs what x1/2 runs today, half of real time; the other buttons scale
   from it: x1/2 a quarter of real time, x2 real time (today's x1), x4 today's x2. The buttons' words, the keys 1 to 4
   and the top-left tag stay. The run-up's and the run home's x10 is ten battle seconds a real second, the battle's own
   pace and not a player's button, and stays; so does the hold while a question stands. The flyover runs at x1 with the
   buttons. Looks only: the same battle seconds are flown, nothing counted reads the clock, and the falling bomb's rush
   near the eye (timed for real time) is played at real time only: the x1 button off, the x2 on (Clock::AtRealTime).
   What was measured first (Tools/air_show/air_real_pace_test.cpp, the code the game runs, every recording and the He 111
   minute of data/raid-steps.json at 60 frames a second through the game's clock):
   - x1 is real time: a battle second is the board's scale of air seconds (2 in every recording), and the clock runs
     Real x speed / scale battle seconds, so an air second a real second.
   - Every bomber flies at 85.0 m/s in the scene at x1 (306 km/h, 190 mph): the rules' one bomber speed, 170 board metres
     a battle second, whatever the type. The B-17 is 6% over the top of her real 240-290 km/h true at 25,000 ft (15% over
     its middle), the He 111 inside its 300-350; the B5N, D3A, SBD and TBD fly it too. Not twice too fast.
   - The wind carries cumulus 3.6 m/s (3 east, 2 south: 4% of the bombers' speed, toward or across them by their
     course); a deck never drifts. Not the cause.
   - The clouds are the weather's: Bremen's deck tiles 1.1 to 1.4 km across (middle 1.26), 670 m apart, base 900 m and top
     2,000 m; Pearl Harbor's and Midway's cumulus 100 m to 3.5 km (by count most small: middle 170 m, the 90th 810 m),
     tops 1,820 and 2,060 m; Hampshire's 100 to 400 m, top 2,000 m.
   - What makes them rush is the height between. The box flies at 4,500 m (the rules' middle band, where these raids
     fly), the cloud tops 2.4 to 2.7 km under it; the films' B-17s at 25,000 ft (7,620 m) had 5.6 km under them. The
     fastest tenth of the clouds in the strategy view's picture (the 55 degree lens, 12 degrees down, the box framed at
     its type's width) go past at 0.24 to 0.43 degrees a second looking along the course and 0.52 to 0.58 abeam at x1;
     the same picture of a B-17 box at 25,000 ft and a true 270 km/h over the same day's clouds gives 0.14 to 0.16 and
     0.27 to 0.30. At today's x1/2: 0.12 to 0.21 and 0.26 to 0.29, the films' own. The close view: 0.25 to 0.47 at x1,
     0.13 to 0.23 at x1/2.
   So the fix is the clock, as Brian asked, and no truth fix: the box's height is the rules' own band (they count by it) and
   the clouds' heights the weather table's; a per-type cruise (the B-17's 6%) is the rules'.
   The cost: a raid takes twice as long to watch at x1. Bremen 296 real seconds at x1 off, 554 on; Pearl Harbor 472 and
   915; Midway 292 and 548 (the run-up's x10, 23 to 38 s, the same).
   How: AAirBattle::RealPaceRead reads the card's row (FLandLive's rule `airRealPace`, never sent to the land rules) once
   as a battle begins (BeginReplay, BeginLiveCall) into its clock, AirDesk::Clock::SetRealPace: the share of each button's
   pace that is run, 1 off and 0.5 on. A picture run (-TheaterAirBattleShots), the timing eye (-TheaterAirTimeEye, whose
   word is now read once in TimeEyeAsked for both) and a run of fixed steps (FApp::IsBenchmarking or
   FApp::UseFixedTimeStep: -benchmark, -UseFixedTimeStep, -Deterministic; a bare -fps=N only sets the step's length)
   keep x1 at real time whatever the row says, for their pictures, ride holds and marks are timed at it; the log says
   so ("Air battle: the slower pace: on, but this is a picture run ..."). Off (the default), the step is today's to the
   last bit (multiplied by 1), the log as it was.
   `-TheaterAirRealPace` on for a run, `-TheaterAirNoRealPace` off, `-TheaterRulesFlip=airRealPace` clicks the card's
   switch.
   The cloud test: Tools/air_show/air_real_pace_test.cpp in run.sh: the clock at every button and phase (450 cases: off as
   it was, on half wherever the player's pace runs, the same where it is held or runs x10, the tag the same), the
   Unreal side's lines from their source, and each recording flown at x1 off, x1/2 off and x1 on: x1 on is today's x1/2
   frame for frame, the bombers at half their speed a real second, and the counted results the same at every pace (a
   model falls for every aircraft lost, as many from each group, the hits and parachutes shown). The row off was proved
   byte for byte: the test built on the base (AIR_REAL_PACE_BASE) and on the row's head, and the air show, smooth flying
   and sky chip tests' outputs, the same.
   The Mac's check: `-TheaterAirBattle=bremen-b17 -TheaterAirRealPace` by hand, the box from the strategy view through the
   run-in, at x1 and x2 (x2 should look as x1 looks today); then `-TheaterAirNoRealPace` (the picture and the log as
   before). Send back "Air battle: the slower pace: on ..." and whether the bomb's rush plays at x2 and not at x1.
   Mended after review (air-r2-pace-fix): the engine steps fixed for -benchmark without setting UseFixedTimeStep (it
   reads FApp::IsBenchmarking as well), so a -benchmark run with the row on ran x1 at half of real time; RealPaceRead
   now tests both flags. And the step player's air-wait (CampaignStepPlayer), which gave up after 15 real minutes,
   waits 30 where the battle's clock runs the slower pace (FStepPlayer::AirWaitMost), for Pearl Harbor at x1 with it
   takes 915 s; its note then says "waited 30 minutes". With the row off, or on a run that keeps x1 at real time,
   every wait is 15 minutes as before, and the land-wait is untouched. The pace test reads both from their source.
   Mended on joining Brian's Play build (air/bombs, 11 December 2026, his item 23: "make the current 1/2x speed the
   default 1x speed. the planes go to fast over the clouds and doesnt look realistic"): with box keep on (flyBoxKeep,
   on in his build) the pace test failed over data/raid-steps.json, "falls 6, 7, 7 ... each group's falls the same:
   no". Nothing counted differed: raid-steps is a minute cut before the battle's end, and a loss of group 6 told in
   its last seconds was drawn falling at 258.7 s at x1/2 while x1 still held it for the guns to bear at the cut.
   The check now counts each group's losses drawn falling or still held at the end (AirShow::Show::LossesHeld, a
   read only), and lets the parachutes differ by up to ten (a B-17's crew) for each loss held at one pace and not
   the other; with nothing held at the end, as before to the letter (Bremen, Midway and Pearl Harbor: 0 held). No
   flying changed.
88. **The bomb run seen: the camera on the run, a break in the clouds over the target, and the countdown** (Brian, 11
   December 2026, of his Play build e75e34e85: "I didn't see any bomber drop any of their bombs and it would be fun to
   be able to see the bombs hitting the ground as well too as they pass", "When the bombers were over their target, I
   never saw them open the bomb bay doors or drop their bombs", and "When the bombers are flying on a raid, it should
   have a countdown how long until they're over their target and dropping their bombs").
   Why he saw none: the flight had it all. His raid of 25 November (Epirus, a live battle recorded through the rules
   bundle and played through the flight core) called its bombs at 393 to 401 battle s and ended at 488 s; the core
   drew 54 sticks, 648 bombs, every box's doors open 7.5 to 9.4 air s before its first bomb, none through shut doors,
   each lead first. The camera never looked: the strategy camera stands some 830 m off the crowd, 12 degrees down,
   so at the first bomb the ground under the box is 8.5 picture-halves below the middle, out of the picture; every
   bomber is on her far shape there (the near one, the only one with a bay, within 300 m); a 2 m bomb is a pixel or
   two; on a deck day (Epirus, Bremen) the bursts are under the cloud; and nothing turned the camera to the run.
   Item 83's lead, mended (row flyBombRun): with box keep on (flyBoxKeep) Bremen's lead and the one first in his slot
   both fell before the drop, the slot passed to a joiner, and the next by number (Show::BoxLead) dropped first from
   82 m behind the head of the box. On, the bomber nearest the box's head place drops first (Show::BoxHead, joiners
   counted; Bremen 51, Oahu's Kates their lead); off, e75e34e85's to the byte (its report kept as
   data/bomb-run-off-e75e34e85.txt, in place of item 83's ccc391215 one, its two FAILs and all).
   **The camera watches the bomb run** (rule `flyBombEye`; `-TheaterAirBombEye` / `-TheaterAirNoBombEye`):
   AirDesk::BombEye, once a battle, on the strategy camera with nothing in his hand. As his first level box's doors
   start to open (a bomber with no bay: as its first bomb goes) the eye cuts to beside the bomber who leads its drop
   (Show::RunLead: the one who let go first, the deputy in her place when she is down), a little ahead of her, three
   spans out on the side away from her box and under her, her bay in the middle of a 50 degree lens: her doors swing
   down, her stick goes first, the box's after hers, her doors shut; half an air second after they are shut (no bay:
   2.5 s after her bomb; 40 s at most) it cuts to the fall: the eye stops in the sky 400 m behind the stick's middle,
   150 m out and 50 m under it, and watches the sticks fall away from it, the box flying on above, then the bursts
   walking across the ground, the lens closing from 45 to 32 degrees as they go further off (about 2.6 km of ground
   across the picture); 6 air s after the last burst (75 s at most) the strategy camera again. A stopped eye because
   a bomb falls behind the bomber that let it go (over Bremen some 800 m by the ground): from beside her the stick and
   where it strikes are some 50 degrees apart. The bomber it goes with is drawn as the ridden one (her near shape, her
   bay). Any hand on the camera once it is on (a group picked or let go, the close view, a drag, the wheel) gives it up
   for the battle (BombEye::GiveUp); a group already in his hand as it starts is no hand on it, and a zoom still on its
   way holds it back until it is done; the flyover, a picture run and the timing eye never take it. At x1 with the slower
   pace it holds the camera some 70 to 115 real s (Bremen 106: the run 32, the fall 74).
   **A break in the clouds over the target** (rule `flyBombBreak`; `-TheaterAirBombBreak` / `-TheaterAirNoBombBreak`):
   a day level raid on land (AirFeed::BreakOver: not by night, not ships, not a fight for the sky, level bombers of
   the raider's in the first view) lays the ships' hole in a deck over its aim point (AirSky::Placing::bBreak: the
   ragged edge 3.6 km out, none within 2.6 km, its few scraps). Over Bremen's deck the fall's eye saw 12 of its box's
   108 bursts without it, 104 with it. Bombardiers bombed visually where they could see; a deck over the target sent
   them to radar ("PFF") or home: the break stands for the days the game flies by sight.
   **Countdown to the target** (rule `flyRaidClock`; `-TheaterAirRaidClock` / `-TheaterAirNoRaidClock`):
   AirDesk::RaidClock, a line under the clock's tag in SAirBattleScreen, in battle seconds as the clock counts them,
   so it runs down at every pace (the slower pace's halves, x10 in the run-up, held while a question stands): "OVER
   THE TARGET IN 4:12" (his first box still to bomb, the way to the target ring on its course at its speed), "ON THE
   BOMB RUN: BOMBS AWAY IN 0:19" (inside the ring, the rest of the rules' 45 air s run, to the view that brings the
   word), "BOMBS AWAY" 8 battle s, then the next box's "NEXT BOX ...", "LEAVING THE TARGET AREA IN 1:05" (every box
   bombed, the last still in the flak's ring) and "CLEAR OF THE TARGET AREA" 10 s; torpedo bombers "ON THE TORPEDO
   RUN: TORPEDOES AWAY IN", "TORPEDOES AWAY". A box's time in the ring is the rules' own: first seen inside, the time
   since it crossed the ring back along its course; then each view's step; a box held at its lane's end beside the
   ring (a stream of ten) on its run there. Nothing for a raid without bombers of his on their way.
   Told in real seconds since 26 December 2026 (the air playtest's find 28; Desk::SetSecond, Clock::SecondS): with the
   slower pace on, a battle second lasts four real ones at x1, so "BOMBS AWAY IN 0:22" stood before a minute and a
   half, and the count, like the clock above it, moved once in four seconds. Both now tell the real time at x1 ("BOMBS
   AWAY IN 1:28") and run second by second between the views; at x2 and x4 they run as much faster as the battle, so
   neither ever jumps when he changes the speed. air_bomb_eye_test holds it over the three recordings. Words only.
   Each row is read once as a battle opens, never sent to the land rules, said in the log only when on, and the
   release 2 ship list ships all four on, with item 84's airRealPace. Off, each is as before, to the byte: the show,
   smooth flying and sky tests in run.sh hold it (nothing of the three runs off; RunLead and the band's LeadKey are
   reads only).
   The cloud tests (run.sh): Tools/air_show/air_bomb_eye_test over each recording at x1 with the slower pace, as
   AAirBattle::Tick plays it (Bremen, Oahu, Midway; and Brian's Epirus raid by hand): the eye on the run as the first
   doors open, with the bomber who drops first, her in the middle of the picture 40 to 160 m off with the eye under
   her on every frame, her doors seen open and shut, her stick in the picture as it leaves, the fall's bombs and the
   box's bursts in the picture, seen through the deck with the break, the watch ended and never taken again; the
   countdown against the rules' own ring, drop and flak ring (Bremen: in the ring at 371 s, bombs at 394 s, counted to
   the second; the run down a battle second for each the clock runs, at x10 as at x1); and --source, the rows on the
   card and the scene's hooks. Tools/air_show/bomb_eye_picture.py draws the eye's frames and who dropped when from the
   test's dump.
   Look for (`-TheaterAirBattle=bremen-b17 -TheaterAirBombRun -TheaterAirBombEye -TheaterAirBombBreak
   -TheaterAirRaidClock`, at x1): the top bar's countdown from the start; at the doors the cut to beside the lead, her
   doors down, her stick first, the box's after; her doors shut; the cut to the fall, the sticks dropping away through
   the hole in the deck and the bursts walking across the town, plumes rising; then the strategy camera; a drag in the
   middle of it gives the camera back at once. Send back the log's "the bomb run's eye on group ..." line, the frame
   rate through the fall, and whether the doors read at the run's distance.
89. **The fighter pilots: hit and run, empty guns go home, and the word when they do** (release 2; Brian, 11 December
   2026: "the fighters fly around aimlessly and don't have direct aggressive strafing runs at the bombers, and then peel
   off. They seem to just go around in circles"; "When a fighter is out of ammo, or fuel they should leave the battle
   and go home"; "After a certain amount of fighters head home, there should be a notification that they're retreating
   back to refuel"). Three rows of the Battle rules card, each usable without the others, each read once as a battle
   opens (AAirBattle's PilotRows, after the desk begins, in BeginReplay and BeginLiveCall), never sent to the land rules;
   off in the flight core and on the card, shipped on by Release2Ship. Looks and words only: the rules' counts are
   untouched, and every loss and hit the battle counts is shown as before (held for a fighter's guns, Squeeze, FireGuns).
   **Fighters attack bombers hit and run** (FLandLive's rule `flyHitRun`; `-TheaterAirHitRun`, `-TheaterAirNoHitRun`;
   AirShow::Show::SetHitRun; AirShowHitRun.inl's FlyHitRun, PassBy, HitPerch, HitClear). Before, FlyPass flew a pass as a
   long chase from a set-up point steered on with Steer (a point carried with the box: the fighter turns round it), and
   the beat's wait as turns by the box: on Bremen, 0.17 full circles a fighter-minute about the box, 35 of 49 passes
   never fired. On, at a box in the air: from a perch out of its gunners' reach by the pass the battle names (head-on 2.6
   km ahead and 1.3 km out on its flank; the front quarter; the beam; high astern 1.1 km behind and 550 m over; close
   astern; below), S-turns there until the four's turn on the beat (or a loss owed: at once); in at full throttle, from
   behind throttled to some 50 m/s of closing inside 450 m; fire opened by the closing (450 to 800 m), bursts of 0.8 to
   1.4 s head-on, 1.2 to 2.2 s from behind; the break at the last moment (1.5 s of closing out, no nearer than 130 m,
   close astern 100), under the box (rolled past the vertical and pulled through, the Abschwung) or over it, mostly
   under; then straight out until 1.6 km off, climbing back as he goes, and back round the box's flank outside its
   gunners' reach to his perch (never a stern chase from behind it, never circling on it). The aim passes the bomber by,
   on the outside of the box (PassBy), so that his misses go into empty sky; a loss or hit the battle has counted is
   laid true as before. His wingman takes his own bomber on each pass. HitClear pushes a pass down or up past any
   aircraft his way would bring within their half spans and 15 m in the next 2.5 s. Off: FlyPass as before, to the
   byte. On Bremen with the row on: 0.03 full circles a fighter-minute, 13 of 31 passes fired; the fighters on a pass
   11.8% of the fight (19.2% before: the long chases were "on a pass" too); losses to guns seen struck first, over the
   six gunnery plays, about 18 of 29 (22 before): a hit-and-run fighter is in range less of the time, and a loss the
   battle owes him waits its 24 s (31 with one inbound) and is then shown without a strike (ReleaseUnstruck), as before.
   **Fighters with empty guns go home** (`flyGoHome`; `-TheaterAirGoHome`, `-TheaterAirNoGoHome`; SetGoHome;
   AirShowHitRun.inl's FlyHomeward). Before, a pair whose guns ran dry (SetSpent: only in the group's last 2 to 14% of
   ammunition) stood off 2.6 km from the fight, round and round, until the group went home. On: each pilot's guns run
   dry from a third of the group's ammunition left down to the last of it (his own share, Thrift), up to half the
   group's leaders counting those gone; the pair turns for home together, the wingman on his leader, on a heading away
   from the target held from the turn, at 125 m/s, letting down gently, and 7 km from the fight or 70 s on is gone from
   it for good (Leave, then flown on out of sight as one going home); no model is made in its place while half the
   group's models are still shown (Reconcile). Hurt fighters go home as before.
   **Word when fighters turn for home** (`flyHomeWords`; `-TheaterAirHomeWords`, `-TheaterAirNoHomeWords`;
   AirDesk::Desk::SetHomeWords). Once a quarter of a group's models have gone home with empty guns (two at least), the
   show says so once (air:homeward) and the desk words it "Part of the 354th Fighter Group is out of ammunition and
   heading home to rearm and refuel." (the group as the battle's own lines name it: names.ts subjectOf, ported in
   AirDesk.cpp's WhomOf, the same on 31 names); the battle's own air:spent and air:bingo lines read "... is out of
   ammunition and heading home." and "... is short of fuel and turning for home.". Off: air:homeward is never said and
   the battle's lines are as it words them.
   The log: with any of the three on, "Air battle: the fighter pilots' rows: hit and run (flyHitRun) on, ..."; all off,
   the log is as it was. Cost: no draw, mesh or effect more; FlyHitRun's HitClear looks over the box and its hunters
   within 700 m (a few dozen aircraft) once a step for each fighter on a hit-and-run pass.
   The cloud tests (run.sh): air_pass_probe with the rows on, gated, on Bremen and the raid's minute; air_show_test on
   Bremen with all three on (AIR_SHOW_PILOTS=1): every check as with them off, and the words. Every other check flies
   them off.
   Look for (`-TheaterAirBattle=bremen-b17`, then with `-TheaterAirNoHitRun -TheaterAirNoGoHome -TheaterAirNoHomeWords`):
   the Fw 190s coming in on the B-17s from behind and above (the pass the battle names there, high astern), a short
   burst, a roll away under the box or a pull up over it, straight out, then wide round its flank 1.5 to 3 km out for
   the next pass, no fighter turning circles by it; later, pairs of them leaving in a straight line and the
   dispatch "Part of ... is out of ammunition and heading home to rearm and refuel."; no fighter seen through a bomber.
90. **Shoot-downs, flak and guns** (release 2; Brian, 11 December 2026, after a raid of the 3D bombers: "I want there to
   be dramatic explosions and planes being shot down, as I don't want every air battle to be the same", "i never saw
   flak shoot down a plane or do any damage", "the fire from the machine guns didn't look that real also", "it would be
   cool to see the shell casings fall out of the machine guns on the fighters if that was realistic"). Five rows of the
   Battle rules card, each usable without the others, off in LandLive.cpp and shipped on in Release2Ship.cpp; each read
   once as a battle opens (AAirBattle's ShowRowsRead, in BeginReplay and BeginLiveCall, after LogRows), never sent to
   the land rules. Looks and words only: the rules decide every loss, its way down and who brought it down, and the
   scene draws that; nothing the rules count reads these rows. Off, each is today's picture to the byte (the cloud
   tests below).
   **Varied shoot-downs** (`flyFallLooks`; `-TheaterAirFallLooks` / `-TheaterAirNoFallLooks`;
   AirShow::Show::SetFallLooks). The kit's ruled looks (air_debris.explode by look 0 to 3, bombs aboard, and
   air_debris.ways: wing, tail, breakup, struck, collide) were never reached: the scene sent only explode, burn or spin,
   with no look, so every explosion was look 1 and a break-up was thrown as an explosion. On: each Fall carries the
   battle's look (Fx.Nth) and the part the battle names (Fx.Part, "bay" for one blown up with her bombs aboard); the Fall
   case calls the kit's 9-argument AirFall (AirParts::AirFallLook) with the way down for a wing, the tail, a break-up,
   struck or a collision, else explode, burn or spin; a burning one that blows apart on its way down sends a Blast with
   Text "look", thrown by its look as one blown up at once is, where the debris budget (S.Debris) takes it.
   **Flak that hits** (`flyFlakHits`; `-TheaterAirFlakHits` / `-TheaterAirNoFlakHits`; AirShow::Show::SetFlakHits). Off,
   a loss the battle gives to flak (1 to 4 a battle in the rules' own counts; Bremen's recording none) laid one heavy
   burst inside the airframe, with no splinters, and the dispatch never said flak; light and medium flak burst as heavy.
   On (Show::FlakKill, on its own dice): the battery's salvo bursts about her at once (heavy 2 to 4 more bursts 15 to 60
   m off; medium and light a short string along her path), the shell that hits bursts off the part the battle names
   (heavy 4 to 7 m off the skin, medium 2 to 3.5, light 1 to 2; one blown apart, broken up or struck hit square, under
   her middle) and its splinters strike that part (4 to 8, 3 to 5 or 2 to 3 Hit "flak", drawn though she is now falling,
   FlakHit::bKill); the burst never sits in a model of her box. A kill under a ship's guns stays the ships'. The
   dispatch starts "Flak: " (the UI director may want other words). Every other burst is a miss, as before.
   **Flak by its size** (`flyFlakLook`; `-TheaterAirFlakLook` / `-TheaterAirNoFlakLook`): lays
   Content/Effects/battle-fx-air-flak.json over both kits before they begin (pass 2's air_flak medium and light rows and
   their linger): a 37 mm's smaller grey puff, a 20 mm's small one, each thinning sooner; the heavy burst and its 25 s
   hang as they were. The kit's AirFlak draws a kind without its row as heavy, so without the overlay nothing changes.
   **Gun smoke trails** (`flyGunSmoke`; `-TheaterAirGunSmoke` / `-TheaterAirNoGunSmoke`): lays battle-fx-air-guns.json.
   Off, each third round's smoke was a round puff of alpha 0.07 to 0.1, some 30 m apart: unseen in the preview. On,
   within smoke_within_m (400 m) of the eye every round of a heavy machine gun or cannon smokes and every second round of
   a rifle-calibre gun (smoke_every_near), each puff drawn back along the gun's path (AirRow::SmokeSmear, Bit.Smear) so
   the puffs join into one thin grey line from the muzzle, thin there (smoke_r0_m) and widening (smoke_r1_m), alpha
   0.26 to 0.4; past 400 m as before. The flash, the one-in-five tracer and the cannon's burst on the strike are
   unchanged.
   **Falling cases** (`flyGunCases`; `-TheaterAirGunCases` / `-TheaterAirNoGunCases`): lays battle-fx-air-cases.json:
   spent cases and links from the wing guns' chutes seen out to 90 m (was 60), never under 1.6 px, glinting more; a
   bomber's hand-held waist gun (Fx.Text "hand") is sent as "<kind>/kept" and throws none (AirRowOf: the row's own,
   without cases or links), as its cases fell to the floor inside.
   The log: with any of the five on, "Air battle: "Varied shoot-downs" (flyFallLooks) on; ..." names each; with all off
   the log is as it was. The overlays are loaded by FBattleEffects::LayOver, so the Mac must have the three JSON files in
   Content/Effects (they are plain files, no .uasset).
   Cost: the flak rows add at most one burst and a few splinter hits per loss to flak (a handful a battle). The gun
   smoke is the cost: near the eye about three times the puffs a gun laid (an eight-gun fighter firing about 100 alight
   instead of 30), each a little longer-lived; they are the first thing the kit sheds when its room fills (RoomGate at
   four fifths of MaxPuffs), so the worst frame is bounded as before, but a dogfight close to the eye on the MacBook Air
   is where to look. The cases: more drawn between 60 and 90 m, shed at three fifths full as before.
   The cloud tests (run.sh): every battle with the rows off is today's report to the byte apart from the wall-clock
   lines; flak-kills (Tools/air_show/flak_kills_recording.py makes Bremen with every second bomber loss given to flak)
   runs with both core rows on (AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1): each loss to flak not under a ship's guns
   is seen hit, its splinters on her airframe, a burst beside her and its dispatch saying flak; each fall carries a look
   0 to 3 and the bombs aboard where the battle says. The pictures are tools/battle-fx/preview (`FX_FLAK_KIND=light`
   for the flak rows) and the combatfx notes folder.
   Look for (`-TheaterAirBattle=bremen-b17` with all five on, then `-TheaterAirNoFallLooks -TheaterAirNoFlakHits
   -TheaterAirNoFlakLook -TheaterAirNoGunSmoke -TheaterAirNoGunCases`): the log line; a B-17 hit by flak, the burst
   beside the engine that then burns and the dispatch "Flak: ..."; two explosions that differ, a bigger one with bombs
   aboard; a wing coming off with its shower of panels; a fighter firing close, a grey line streaming back from each
   wing's guns, cases falling from under the wings; light and medium flak small and grey. Frame times in a dogfight
   close to the eye against the off run.
85. **Far airscrews a faint blur** (release 2; Brian, 27 November 2026 01:23:16Z: "yeah the far propellers don't move
   and dont look good"; his picture of the Overview showed each far B-17's airscrew as a big solid disc with a yellow
   rim). What draws those discs: past 300 m from the eye (450 going out) every aircraft is a copy of its far shape
   (FMiniatureMesh's far mesh, AirParts::ShapeOf, StillOf, the copies' instanced mesh), all on the aircraft's own solid
   ink (M_MapSurface). The newer models' far meshes carry their modeller's blur disc, painted blur (3A3A36) with a ring
   of blur_tip (D9B224 yellow on the American and British ones, B4281F red on the Japanese), and the solid ink draws it
   as a solid disc (the file's "clear" is not read), the blades standing still behind it. That is the base's drawing,
   in every build played (a15b57beb, before "Turning airscrews"; that commit is not in this repository, and the far
   path is the same in this branch's base) and in the next one with the row `flyPropSpin` off; and with that row on
   whenever M_ScrewHaze is missing. It is not that row's drawing (its haze is grey, 222224, with no yellow), so this is
   a row of its own and that one is left as it was. On the finer B-17 the solid disc stands 108 levels of 255 off the
   sky at 434 m and 91 at 832 m, its rim 16 and 12 levels redder than blue on the disc's mean (the cloud test's own
   painter, 1,008 pixels a radian, the disc 8.2 and 4.3 pixels across). And close to, on her near shape, each hub's 84
   painted marks (decal and decal_rim, 42 and 42, about half the radius out on each blade) stayed where they were when
   the blades were taken out to turn as the disc: standing still in the turning disc, with "Turning airscrews" on or
   off. The Wellington has the same, on two hubs. Looks only: nothing the rules count reads it.
   How: AAirBattle::PropBlurOn reads the Battle rules card's **Far airscrews a faint blur** (FLandLive's rule
   `flyPropBlur`; its key begins "fly" so that FLandLive::Start passes it over; never sent to the land rules) once a
   battle, beside PropSpinOn, as its first shape is made. On, every shape is kept under a key of its own (`|blur`), and:
   - its far shape loses its blades and its blur disc as "Turning airscrews" takes them (AirScrew::StripScrews,
     TakeFarScrews; the far machinery of that row runs with either row on: ScrewHazeInk, FarScrews for one on its own
     mesh, a feathered bomber's own mesh with its blades standing, the sort against the clouds), and the copies draw
     each airscrew as a faint grey disc in their place (AirScrew::MakeBlurDisc: the haze's rings and 288 triangles,
     colour 28282A, alpha 0/30/42/0 out from the boss, the tips' band a little stronger) on M_ScrewHaze. It stands 6.3
     and 5.7 levels off the sky at 434 and 832 m (that row's haze 12.5 and 11.5), red and blue within a level: a grey
     shimmer at most, no yellow. Without M_ScrewHaze the log says so once and the far shapes stay as before.
   - its near shape loses the marks inside its discs with the blades (AirScrew::BladeDecals: the finer B-17's 336, the
     Wellington's 168, every mark either carries; no other aircraft has any, and no far mesh has a mark in a disc).
   - its near discs (the old disc, or "Turning airscrews"' smear with that row on too) carry the tips' own paint as a
     faint arc behind each blade, turning with it (AirScrew::MakeTipArcs, 384 triangles, alpha at most 100 of 255 just
     behind the blade, a faint ring between): the paint read from the file (AirScrew::TipColour: blade_tip, else
     blur_tip, where the near mesh paints it: C9A030 on the finer B-17 and the Wellington, yellow on the Dauntless,
     Devastator, Hellcat, Hurricane, Mustang, Spitfire, Warhawk and Wildcat, red on the Betty, Kate, Nell, Val and Zero;
     none, no arc, on the rest, the Bf 109 and Fw 190 among them), made linear as the aircraft's own ink makes it
     (Power 2.2), since the airscrews' ink takes a colour's bytes as light. On the old disc the tips' band is 7.4, 5.7
     and 3.6 levels toward the paint at 50, 150 and 280 m, no pixel moved more than 24 by it; only the near shape has
     it (under 300 m), never the copies.
   The near smear stays "Turning airscrews"' alone; both rows on, the far disc is this row's.
   `-TheaterAirPropBlur` on for a run, `-TheaterAirNoPropBlur` off, `-TheaterRulesFlip=flyPropBlur` clicks the card's
   switch.
   The cloud test: Tools/air_show/air_prop_blur_test.cpp in run.sh (every aircraft in Content/Models and Old: the marks
   found and nothing painted blade, blur or mark left standing in a disc with the row on; no mark in a far disc; the
   tips' paint as filed; the far disc against today's solid one and against the haze at 434 and 832 m; the tips' arc
   seen and faint at 50, 150 and 280 m on the old disc and the smear, and turning; the Unreal side's lines from their
   source). air_prop_spin_test's lines for the far guards now read the shared ones ("either row on"). The row off was
   proved on the plain C++ side: the base's and the head's air_screw_test, air_prop_spin_test and the light test built
   with AIR_LIGHT_SCREWS give the same output (AirScrew's additions are new functions only, and PaintKinds' new Decal
   list is read by nothing else); the Unreal side is read from its source, and the Mac's run 1 below against a build of
   the branch's base is the real proof.
   The Mac's run (build_content.sh first, for M_ScrewHaze): the Bremen raid with the finer B-17, the Overview and a ride:
   1. `-TheaterAirBattle=bremen-b17 -TheaterAirB17Fine -TheaterAirTimeEye=both -TheaterAirNoPropBlur`
   2. `-TheaterAirBattle=bremen-b17 -TheaterAirB17Fine -TheaterAirTimeEye=both -TheaterAirPropBlur`
   3. stills by hand: `-TheaterAirBattle=bremen-b17 -TheaterAirB17Fine -TheaterAirPropBlur`, and the same with
      `-TheaterAirPropSpin` too.
   Pass: run 1 as before (the picture and the log); run 2's "time eye" frames a second within 1 of run 1's, the log
   "far airscrews a faint blur: on" with M_ScrewHaze. By eye (a still each, for the art director): at the Overview no
   solid disc and no yellow rim on any B-17, a faint grey shimmer at each engine, or none; close to, no marks standing
   still in a turning disc, a faint yellow arc at the tips that turns; a bomber crossing 300 m with no jump that
   catches the eye from the near disc's faint arc to the far grey disc; no grey checkered discs (M_ScrewHaze missing
   on a copy). The grey and the alphas are the
   cloud painter's guess of how M_ScrewHaze lights them; the Mac's eye is the judge, and BlurRgb and BlurAlpha
   (AirScrew.h) are the numbers to turn.
   Mended after review (the test only; no game code changed, the row off as before): the cloud test's check that the
   tips' arc turns measured the arc laid over the disc, and the disc changes the tips' band by itself when it turns, so
   it passed with the arc standing still or drawn as an even ring. It now turns the arc alone over the sky (its band
   changes 2.7, 1.3 and 0.4 levels a frame at 50, 150 and 280 m; a still arc 0, an even ring 0.11 at most), checks that
   round its ring the arc is strongest just behind each blade (alpha 85 against 19, falling once a blade), and reads from
   AirBattle.cpp that the arc is laid into the turning disc's own section 0. And B1's rule that no blade mark is left
   standing was the test's own copy: the test now also reads the game's lines (the marks looked up by the triangle, the
   near shape's keep test with `!bMark`). Each new check fails on a broken copy and passes on the branch.

   **The blade marks mend (a fault in his game, no row; 27 November 2026).** The art director's P48 stills of the close
   B-17 (r2-play c6eb5a021, the same on his Play icon) showed a red disc in a white ring on her lower fuselage under the
   wing root and two small red marks under the chin. They are the makers' marks painted on each airscrew blade (paints
   decal 9E3A2F and decal_rim CFCABA, 84 triangles a hub on the finer B-17 and the Wellington; the only red-and-white
   paint in B17Fine.json, all of it inside the four airscrew discs). The near shape has taken its blades out to turn as
   a disc since release 1.5, whatever the rows, but left the marks behind, standing still about half the radius out.
   Mend: TakeScrews finds the marks (BladeDecals) always and drops them with the blades; only the tips' arc waits for
   "flyPropBlur". With the row off the near B-17 and Wellington lose those 672 still triangles and nothing else; every
   other aircraft carries no mark and is drawn as before. Test: air_prop_blur_test's "the blade marks mend" (the marks
   found before the row's test, the tips' paint inside it; fails on the old lines). The Mac's still to judge it: a close
   B-17 at the P48 nose-art eye, engines turning, no still red disc anywhere on her.
96. **Shadow in the aircraft's corners** (release 2, 15 December 2026; Brian: "use blender of whatever you need to help
   improving the graphics to make it look even more realistic"). Every aircraft was one flat colour a paint, lit by the
   sun alone: nothing darker where a wing meets the body or a nacelle the wing, so a machine read as a kit out of its
   box. Tools/plane_shade.py (Blender's ray caster, mathutils.bvhtree; `pip install bpy` or Blender's own Python) works
   out for each point of an aircraft's file how much of the sky it sees: 48 rays over its facing, out to 7 % of the
   span (0.5 to 2.2 m), a near hit counting more than a far one; a hit nearer than 3 cm is a rivet, a scribed line or a
   laid-on patch and is passed through; the airscrews, the racked bombs and the glass cast nothing; the airscrews,
   glass, lamps and blade marks take nothing. It writes the result as `shade`, a number a point (1 open, 0.40 the
   darkest), the last list of the file's `near` and `far` shapes (the far shape takes 0.8 of the nearest near points'
   that face its way), and changes no other byte. All 32 aircraft files are baked (68 s for the lot on four cores;
   `--all Content/Models`, `--check` to read one back). Row `flyPlaneShade` ("Shadow in the aircraft's corners";
   `-TheaterAirPlaneShade`, `-TheaterAirNoPlaneShade`; shipped ON in Release2Ship.cpp; looks only). On,
   AAirBattle::ShapeFor sets FMiniatureMesh::bPlaneShade while a battle's shape is made and the miniatures multiply
   each point's finished paint (in light, before it is stored) by AirLooks::ShadeKept of its shade; the shapes are kept
   under a key of their own (`|shade100`), so a battle with the row off, and the campaign map always, draw what they
   drew. The earned colours keep the shade of the paint they cover (AAirBattle::UnitColoursLay). It costs nothing a
   frame: colours only. A file with no `shade` (the Old folder's, a new model not yet baked) is drawn flat as before:
   bake a new or changed aircraft file with the tool before it ships. Development word
   `-TheaterAirPlaneShadeStrength=` (1; 0 to 1.5). Pictures of the bake alone: Tools/plane_shade_look.py (Cycles, before
   and after as the game paints her; `SHADE_ONLY=1` the shade on grey). The cloud test:
   Tools/air_show/air_plane_shade_test.cpp in run.sh. Unreal-only: CampaignMiniatures.cpp and .h, AirBattle.cpp
   (AirRowsRead, ShapeFor), AirBattleState.h, AirBattleUnitColours.cpp, LandLive.cpp, Release2Ship.cpp. Look for on the
   Mac: a B-17 and a fighter close, from above and from under: the wing roots, the nacelles' joins, the cockpit and
   under the tailplane a little darker, the open wing and fuselage as before; nothing blotched; the kill bars' ink and
   a navy stand-in's coat as before.
97. **Worn paint on aircraft** (release 2, 15 December 2026; the same ask). M_MapSurface has carried worn paint since the
   campaign's pieces (its "Wear": soft patches from 0.80 to 1.22 of the paint and chips to bare metal, laid out in the
   mesh's own space so they stay put on it), and the aircraft's ink left it at nothing. Row `flyPlaneWorn` ("Worn paint
   on aircraft"; `-TheaterAirPlaneWorn`, `-TheaterAirNoPlaneWorn`; shipped ON; looks only). On, a second ink of the
   same finish, PlaneWornInk, has "Wear" 0.55 (patches about 0.89 to 1.12 of the paint), "BlotTiling" 0.005 (one turn
   of the noise in 2 m), "ChipAt" -0.92 (unworn paint chips rarely; where the file's `wear` is high, its leading edges
   and walkways, readily), "ChipColour" aluminium and "TopLight" 0 (AirLooks' Worn numbers), and the aircraft drawn on
   their own meshes wear it (AAirBattle::SkinInk: the far and near shapes, the bay's doors and racked load, the painted
   nose art). The far copies (instances past 300 m), the bullet holes' skins and the still blades keep PlaneInk: the
   surface lays its patches in a mesh's own space, which a group of copies shares, and the patches' mean is about the
   paint's own, so nothing should step where an aircraft changes from one to the other. No new material and no cost:
   the surface samples its noise whatever "Wear" is. Not seen yet in the game: the numbers are a first guess from the
   surface's arithmetic, to be judged on the Mac's stills. Development word
   `-TheaterAirPlaneWornLook=wear,blot,chipat` tries others without a new build (wear 0 to 1, blot 0.0002 to 0.05,
   chipat -2 to 0; -2 is no chips at all). Unreal-only: AirBattle.cpp (Open), AirBattle.h, AirBattleNoseArt.cpp,
   AirBattleState.h, LandLive.cpp, Release2Ship.cpp. Look for on the Mac: a bomber and a fighter close in sunlight:
   the paint a little uneven from panel to panel, nothing like camouflage and no pattern that repeats or swims as she
   moves; bare metal only as small specks on leading edges and wing-root walkways, none glinting at a distance; no
   step in brightness as an aircraft passes 300 m; the nose art's panel not standing out from the skin round it.
95. **Close airscrews as film shows them** (release 2 pass 2 item 3, 15 December 2026, branch air2/props; Brian's Mac
   still bremen-b17-10-dead-engine: a near B-17 with an engine out reads as frozen, as if every airscrew were stopped).
   What the still shows: the only blades seen are the dead engines' (the log names engine 2; the Bremen record often
   loses 2 and 3 together), AirParts::BladesOf's still blades, opaque near-black and sharp, which is right for a stopped,
   feathered engine; the running engines' near discs (flyPropSoft's grey 46 at alpha 0.07 with thin 0.45 arcs) do not
   show at all on the bright overcast under them (the eye was over the deck, 900 to 2,000 m, so the discs are drawn
   after the clouds: their ink, not their sort). With no turning disc beside them, the still blades make the aircraft
   look stopped. Row `flyPropFilm` ("Close airscrews as film shows them"; `-TheaterAirPropFilm`, `-TheaterAirNoPropFilm`;
   a block of its own after `flyMarkFit` on the card; shipped ON in Release2Ship.cpp; looks only). On, each near
   airscrew's disc is AirLooks::MakeFilmDisc in place of flyPropSoft's, DiscOf's or flyPropSpin's, and flyPropBlur's tip
   arcs are not laid over it: a see-through veil as dark as the blades cover each ring (AirLooks::BladeCover, the
   model's own blades measured, 39 of 39 within 0.02) through a print's contrast (FilmGamma 1.5), never over 0.36;
   three soft sweeps, 0.8 to 1.6 times it in a raised cosine, where two blades' smears overlap in one frame (a 180 degree
   shutter at 24 fps is open 1/48 s, and at 1,125 to 1,294 rpm her airscrew turns about 150 degrees in it, more than its
   120 degree spacing); its tips' paint a ring (made linear for M_Highlight); no edge anywhere (the steepest step 0.055
   between points 6 degrees apart, the soft disc's 0.19). It turns at the scene's ScrewTurns, 1.9 a second, as film's
   strobe does: 22.8, 17.1 and 14.25 degrees a frame at 30, 40 and 48 fps, where the true turn, 125 to 260 degrees a
   frame, would jump or freeze. A stopped, feathered engine's still blades are AirLooks::MakeFeathered: BladesOf's blades
   point for point, cut at 0.934 of the radius so the tips wear their paint (the finer B-17's yellow), still and sharp.
   The shapes, the far copies (past 300 m) and the dead, windmilling engines' slower turn are untouched. Development
   word `-TheaterAirPropFilmStrength=` (1; 0 to 2.5, never past 0.9) darkens or lightens the veil for the Mac's eye.
   The cloud test: Tools/air_show/air_prop_film_test.cpp in run.sh (AIR_PROP_FILM_PICTURES=1: the frame sheet, the
   strobe chart and the finer B-17 before and after, Tools/air_show/air_prop_film_pictures.py). Unreal-only:
   AirBattle.cpp (PropFilmOn, PlaneNear's disc and still blades, DrawSky's sort), AirBattle.h, AirBattleState.h,
   LandLive.cpp, Release2Ship.cpp. Look for on the Mac: the dead-engine still again (the running engines a grey veil
   with soft sweeps and a yellow ring, the stopped one's blades still with yellow tips, nothing near black), the
   meeting over the overcast, a bomb run over blue sky, a Midway or Oahu fighter close; with the row off as before.
99. **Running airscrews seen over bright cloud** (release 2 pass 3, 15 December 2026, branch air3/propcloud; Brian's Mac
   stills after item 95: the film disc did not show over the white deck, where the cloud test said it would). Why the
   test and the Mac disagreed: air_prop_film_test laid the veil on the screen's levels as if they were the scene's light
   with a plain 2.2 gamma. The game blends M_Highlight in the scene's light, before the grade: the deck (218 on screen)
   sits on the filmic curve's shoulder under ColorContrast 1.42 and the default bloom, where one step of light moves the
   screen only 0.23 to 0.51 as far as the plain gamma says, and the veil's own grey (34, light 0.016) gives back 0.14
   to 0.36 of what it takes. Through the game's chain the film disc's ring (0.38 to 0.93 of the radius, what the nacelle
   leaves seen from behind) darkens the deck 3.4 to 3.7 levels at strength 1 and 5.0 to 5.4 at 1.4, where the Mac
   showed 1.1 and 3.8 on a deck whose grain is 7 (the old test said 14.7 and 21.1). Row `flyPropOverCloud` ("Running
   airscrews seen over bright cloud"; `-TheaterAirPropOverCloud`, `-TheaterAirNoPropOverCloud`; a block of its own
   after `flyPropFilm` on the card; shipped ON in Release2Ship.cpp; looks only; needs flyPropFilm for the near discs and
   flyPropBlur for the far ones). On, the near film disc is AirLooks::MakeCloudDisc: the same points, sweeps, turn and
   tip ring, but each ring's share of the light behind it eased (CloudShare: Most x (1 - exp(-Gain x share / Most)),
   Gain 5.5, Most 0.45, then the sweeps laid at half depth, never over 0.55) and the veil's grey raised to 24 (light
   0.009) so it never reads black over the sky or the sea; the tips keep their paint (TipGain 2). The far blur discs
   past 300 m are AirLooks::MakeCloudBlurDisc in the same way (a `|cloud` shape key). No material changes: colours and
   alpha only, nothing more drawn. Through the game's chain: the ring 8.2 to 10.0 levels darker over the deck (film 3.4
   to 3.7), 6.3 to 8.0 over the tops, never past 18.3 darker over blue sky, the darkest point over the deck 175; the
   far ring 9.3 to 24.4 over the deck (before 3.0 to 6.8). Off: MakeFilmDisc and MakeBlurDisc to the byte (hashes pinned
   from the base). Development word `-TheaterAirPropCloud=gain,most,floor,tipgain` (5.5,0.45,24,2) for the Mac's eye;
   `-TheaterAirPropFilmStrength=` still scales it. The test: Tools/air_show/air_prop_cloud_test.cpp in run.sh
   (AIR_PROP_CLOUD_LAW to check another law; AIR_PROP_CLOUD_PICTURES=1 for the sheet, air_prop_cloud_pictures.py).
   Unreal-only: AirBattle.cpp (PropCloudOn, CloudLawOf, ShapeFor's key, the copies' and far discs' mesh, PlaneNear's
   disc), AirBattle.h, AirBattleState.h, LandLive.cpp, Release2Ship.cpp. Look for on the Mac: the dead-engine still
   over the deck (bremen-b17-10-dead-engine: the running engines a grey veil with soft sweeps, plain over the white,
   nothing black), a bomb run over blue sky (no dark disc), Midway over the sea; with the row off as item 95.
64. **Oil and fuel at the hit, and contrails** (release 2; Brian, 26 November 2026: more of a film's dramatic detail in the
   battles). The scene side of two of the effects kit's air parts (the effects thread's fe0997e89, on its line
   d1e18fa5f: AirHit's Part, kit row `air_hit.spurt`; VapourMove and VapourStop, kit row `air_vapour`; both off in the
   kit's recipe and turned on only by the overlays the rows lay). Every new call into the kit is guarded with requires(),
   as AirParts::TrailStart is: on a kit without them the scene builds and the calls do nothing. Looks only: nothing the
   rules count reads either row. Number 62 was skipped: 61 and 63 are other branches' and 62 may be held.
   - The row **Oil and fuel at the hit** (FLandLive's rule `flyOilFilm`, off; `-TheaterAirOilFilm` on for a run,
     `-TheaterAirNoOilFilm` off). On: the Hit case of PlayEffects hands the kit the strike's own Part (fuel, oil, coolant,
     skin: the flight core's Fx Part) through AirParts::AirHit, and battle-fx-air-spurt.json is laid on both kits
     (Effects and GroundFx) before their Begin: fuel a torn white vapour whipping back past the tail, oil a thin brown
     spray, coolant a white glycol puff. Off: no Part, nothing laid, the call as it always was. The windscreen's oil film
     and the cowling's smears are to join this row later.
   - The row **Contrails** (`flyVapour`, off; `-TheaterAirVapour`, `-TheaterAirNoVapour`). On: battle-fx-air-vapour.json
     laid on both kits; in Draw's plane loop, before it parts near shapes from far copies, every aircraft shown, not
     falling, not on the ground, whose PlaneOut::Vapour is over 0 goes to the air's kit's VapourMove each frame: its place
     and velocity, Vapour as the strength, its live engines (AirShow::ShapeOf, placed as Show::Local places a point, a
     dead one left out, at most four), the laid sky's cover (AirSky::Day::CoverLaid: the kit's stand-in for humidity) and
     its span. One that trailed the frame before and does not now is told VapourStop once. The scene holds only the last
     frame's keys (in the battle's state), so a replay's clock sought back and a new battle leave nothing stale; the kit
     drops its own pieces laid after the moment.
     How Vapour is made (unchanged): AirShow.cpp's PlaneOut, `clamp((Z - TrailM) / 600, 0, 1)`, 0 falling, gone, on the
     ground or with every engine dead; TrailM is the day's height from AirFeed::TrailHeight (by the weather zone, month and
     latitude: north Europe 4,600 m in winter, 6,100 m spring and autumn, 7,600 m summer; the tropics and subtropics
     9,000 m; elsewhere 6,000, 7,300, 8,500 m), with the historian. Before this row nothing in the scene drew it (the
     flight core made it for the kit's trail to come), so nothing is drawn twice.
     `-TheaterAirTrailM=<metres>` (development only, no row) puts the day's height for a run in place of the table's
     (0: no trails); the log says both.
   For the Mac: see the branch's NOTES (air-r2-fxparts) for the legs; the bar is 45 frames a second over the worst 5 s.
91. **The aircraft's looks of 11 December** (release 2; Brian, 11 December 2026, after a raid on his Play build: "The
   B-17s ... propellers wouldn't spin when flak was going on", "instead just round circles", "The B-17s didn't have nose
   art", "None of the planes also showed bullet holes or damage when they got hit", "I also want the bombers at high
   altitude to have white vapor trails", "the round logo on the british plane was bigger than the wing", "swedens wing
   logos are wrong. it should be their color blue with the 3 gold crowns"). Branch air/planelooks; the plain arithmetic
   in Battle/AirLooks (built by the cloud test as the game builds it); each look behind a row of its own, keys beginning
   "fly" (never sent to the land rules), shipped ON in Release2Ship.cpp, off = as before to the byte. Looks only: nothing
   the rules count reads any of them.
   - **Airscrews a soft blur close to** (`flyPropSoft`; `-TheaterAirPropSoft`, `-TheaterAirNoPropSoft`). His four black
     discs were the modeller's blur disc drawn solid on the aircraft's own ink: a far shape (a B-17 past the eight finer
     ones near the eye draws hers even at 90 m), whose blur is stripped only with `flyPropSpin` or `flyPropBlur` on and
     M_ScrewHaze loaded. On: the near disc is MakeDisc's near disc recoloured, grey 46 (as light) at alpha 0.07 between
     the arcs and up to 0.45 just behind each blade (the smear: 8 at up to 0.85); a shape whose airscrews cannot be
     turned (near: none found; far: neither row, no M_ScrewHaze, or its far screws not its near ones) loses its blur
     triangles all the same (AirParts::TakeBlurOnly, AirLooks::BlurOnly: every corner a blur paint), its blades standing
     still. `flyPropBlur` (item 85) ships ON too, a new key so no card flip of his holds it off.
   - **Nose art painted on the skin** (`flyNoseArtSkin`, with `noseArt` shipped ON again). P48's grey chequer was
     M_TallyMark's picture not reaching its ink (M_TallyMark is not in the repository). On: each painting is cut into
     cells on its panel (AirLooks::PaintPanel: about 2 cm, at most 16,000 a side, the B-17's 2.7 m2 panel at 3.4 cm), each
     cell the painting's average there, clear cells left out, a vertex-coloured mesh on PlaneInk; no picture, no
     M_TallyMark. The paintings and their names are the modeller's own (Content/Data/NoseArt).
   - **Bullet holes on every aircraft near you** (`flyHitSkin`). M_HitMark is not in the repository either, and the
     decals went only on a near shape (the eight finer B-17s at most), never on the copies. On: each counted strike's
     soot (her paint darkened, drawn out toward the tail), torn bare metal and near-black hole (a star for a shell) is a
     small mesh on PlaneInk (AirLooks::LayStrike, 4 to 10 mm off the skin), on whichever shape she is drawn with, laid
     again when she changes shape; the nearest 16 struck within 400 m are held off the copies. Smoke, glycol, fuel and
     fire trails were already the flight core's; `flyOilFilm` (item 64) ships ON for the spray at the hit.
   - **Wing marks lie on the skin** (`flyMarkFit`). Every mark's size is its real one (the Spitfire's upper roundel 56 in
     across on a 1.89 m chord), and none overhangs its wing in plan (228 marks, every model, near and far); but each is a
     flat disc at its middle's tangent, and on a cambered wing its front rim stood 6.5 cm off a Spitfire's skin, 18.5 cm
     off a Lancaster's: seen from behind and above, past the wing's crest. On: each flat mark's points are moved along
     its facing onto the skin under them (AirLooks::Drape, the model's own triangles), the middle's own small lift kept.
   - **Contrails** (`flyVapour`, item 64) ships ON, with a hold: a bomber that has begun trailing keeps a faint trail
     (strength 0.05) down to 150 m under the day's height, so one flying at the height does not blink.
   - **Sweden's crowns** (a plain fix, no row). The battle never set close marks, so a Swedish aircraft wore the map's
     hand-drawn yellow disc with blue to 0.82 and no crowns. ShapeFor now builds with UnitTable's close marks, as the
     parade does (Sweden is the only "as built" country, so no other mark changes): three yellow crowns, two over one,
     each with a narrow black edge, on the blue in a yellow ring; under the wings (tops toward the leading edge) and on
     the fuselage, the upper wings only from December 1944 (hhogman.se, Swedish markings: Go 248/1940, A65/1944).
   The cloud test: Tools/air_show/air_looks_test.cpp in run.sh (AIR_LOOKS_PICTURES=1 for the before and after sheets).
   The Mac (build without build_content.sh, as Play does): the Bremen raid with the finer B-17, `-TheaterAirBattle=bremen-b17`;
   the log says each row "on"; stills: a B-17 at 50 to 150 m with engines turning (grey see-through discs, faint arcs that
   turn, no black disc), the Overview (no solid disc), her nose close (a painting, no chequer), a struck bomber at 100 to
   400 m (holes and soot), a raid over the trail height (four white trails a bomber), a Spitfire from behind and above
   (no rim past the leading edge), and a Swedish aircraft from below (crowns).
92. **The camera after Brian's play of 11 December 2026** (the camera helper, branch air/camera; his items 13, 14, 15
   and 25). Five rows of the Battle rules card (FLandLive, a block of their own after `flyBoxKeep`), each usable
   without the others, each read once as a battle opens (AAirBattle::CameraRowsRead, Battle/AirBattleCamera.cpp, after
   LogRows in BeginReplay and BeginLiveCall), never sent to the land rules; looks only: nothing the rules count reads
   any of them. All shipped ON (Release2Ship.cpp). With a row off its part is never called or returns at once, and the
   scene is as it was: the cloud goldens of run.sh are unchanged (their new switches, AirShow::Show::SetNoStall and
   the probe's AIR_PACE_EASE and AIR_NO_STALL, default off). One log line as a battle opens, "Air battle: the camera's
   rows: ...", only with one of them on.
   **The clock eases between its speeds** (`flyPaceEase`, item 14, "The planes were skipping around"; `-TheaterAirPaceEase`,
   `-TheaterAirNoPaceEase`). AirDesk::Clock::Step runs x10 until the formations meet, then the player's pace (x1 at the
   board's scale 2 is 0.5 battle seconds a real second): a twentyfold step between two frames, every aircraft's speed
   across the picture changing at once, and the strategy camera, eased on its aircraft, swinging on past them; the same
   back to x10 as the fight winds down. On, Tick runs AirDesk::PaceEase on Step's answer: the pace follows the asked one
   no faster than twentyfold a real second on a log scale (5% a frame at 60 fps, 35% on a 100 ms Mac hitch); held is
   held at once, and off held the asked pace at once. Some 2.5 battle seconds more pass in the real second after the
   meeting than at x1. Probe (the raid's minute on the game's own clock, fed live): the strategy camera's bombers off
   their place at most 23.8 px to 6.1 at 60 fps, 23.6 to 5.3 on the Mac's pacer.
   **No fighter stops in the air** (`flyNoStall`, item 14; `-TheaterAirStallMend`, `-TheaterAirNoStallMend`). A fighter on
   its firing run whose target went down that step broke off with no flying that step: it stood still in the air one
   frame, then went on (the flight core's PilotFight, Phase::Run). On (AirShow::Show::SetNoStall), that step is flown on
   as it was flying, and it breaks from the next. Probe peaks (place HI, 60 fps x1, replayed): Bremen's Fw 190 1.47 m to
   0.05, Oahu's P-40 1.22 to 0.05, Midway's Zero 1.28 to 0.05; such frames 4, 5 and 6 to none.
   **A squadron you follow stays followed** (`flyFollowKeep`, item 13, "when I was trying to watch one squadron, it would
   jump to another one randomly"; `-TheaterAirFollowKeep`, `-TheaterAirNoFollowKeep`). What jumped, from the code: in the
   close view the next aircraft of the squadron ridden inside a fuel ball's reach, or its only one left the one cut
   from, gave the view to any aircraft of his side (ChooseRide) while the plate still named his squadron; a squadron
   wiped out let go silently; a single click picked the formation nearest within 60 px of it (TagUnder's fallback),
   a double click its leader, not the aircraft clicked; in the strategy view a click on the sky emptied the hand and
   the camera went to the fight, and the enemy's squadrons could not be followed at all. On: the squadron clicked, his
   or the enemy's, is followed (FAirBattleState::Watch) in the strategy view and in the close view (AirDesk::KeepRide:
   the next of it clear of every ball, else the one ridden kept while it flies, the eye standing off the ball) until he
   clicks another, presses Esc (its plate says so: "FOLLOWING ... · ESC TO LET GO") or it has none left up: then the
   note says so and the camera takes the nearest squadron of its side and kind (AirDesk::NearestSquadron, GoneWords).
   A click takes a squadron only on its tag as drawn, or in the close view on one of its aircraft (that one ridden); a
   double click rides the aircraft under it; the sky clicked empties the hand, the camera stays. Leaving the close view
   follows the squadron ridden.
   **The defence climbs in the opening** (`flyClimbShot`, item 15, "no fighters are ever shown"; `-TheaterAirClimbShot`,
   `-TheaterAirNoClimbShot`). In a campaign raid the raider's view hides the defence until it is seen, so the flyover
   found no guard and showed the raid and the target (9.5 s). On, where the board's place.starts has defending fighters
   up as the battle opens and none is seen yet, a third shot of 3.5 s (AirDesk::Flyover::BeginClimb, Climbers): a
   squadron of the defender's main fighter (place.models) in its nation's formation of the month (fours: German,
   Finnish, RAF from mid-1941, American from 1942, Soviet from 1943, Japanese from 1944; else vics), climbing at 15 m/s
   on an 80 m/s path from the start nearest the target, its band (or just under the cloud's base where its band is in
   the cloud) toward the raid, seen from its right rear quarter (35 degrees off its tail) and 10 degrees above, so the
   wings read as wings (from astern and below they were edge-on); from 25 degrees under them, the cloud's base over
   them, when their climb would take the eye into it. Staged: drawn only in its shot (Draw adds them, keys from 900000; hidden with the shot), never counted. Set pieces: Bremen and Oahu
   (defence on the ground) and Midway (its guard seen) unchanged.
   **Click an aircraft to fly with it** (`flyLockOn`, item 25, "if you click on a plane it locks on to it and you can
   follow around it with a 360 view. if you click off it then you can move around again"; `-TheaterAirLockOn`,
   `-TheaterAirNoLockOn`). In the strategy view a click on an aircraft (not a tag; AirDesk::PlaneAt on each one's spot,
   its half span on the picture, at least 14 px) puts the eye on Battle/FreeEye's boom about it: from where the eye
   stood, gliding to four spans behind and 12 degrees above; drag turns it all the way round (and from under it to
   straight down), the wheel draws it from 6 m to 3 km, the eye never within 1.2 spans of it nor 20 m over the ground;
   the lens the strategy camera's 55 degrees across. Its label under it (AirDesk::LockLabel: type, squadron, and its
   ace's name in his group's lead), a plate top right with the keys. Shot down, the eye stays on the fall 4 s, then lets
   go; a click on the sky or Esc lets go, the eye gliding into the strategy view in 0.8 s (on the aircraft's squadron
   with the follow's row on); a click on another aircraft glides to it; C or a double click rides it.
   The cloud tests (run.sh): air_camera_test (every part against the old way it replaces, on the raid's minute and every
   recording) and air_smooth_probe's checks with AIR_PACE_EASE=1 and AIR_NO_STALL=1. Unreal-only (not compiled in the
   cloud): AirBattleCamera.cpp (new), and AirBattle.h, AirBattle.cpp (Tick, Draw, AimEye, Orbit, Zoom, PlaceTags, PickAt,
   RideAt, RideOn, Press), AirBattleScreen.cpp (Esc, the two plates), AirBattleState.h, LandLive.cpp, Release2Ship.cpp.
   Look for on the Mac: a live campaign raid with the defence up (its third shot, the Spitfires climbing, framed); the
   meeting, the clock dropping from x10 with no leap; following a squadron through the fight, a click on the sky, its
   last aircraft shot down; a lock on a bomber and on a fighter, a full turn round each, zoom in to the clearance and
   out, one followed down; each row off (`-TheaterAirNo...`) as before.
**The air rules rows in the scene (the air rules helper, release 2; Brian's list of 11 December 2026, items 19, 21 and
22).** Three rows of the Battle rules card change what the rules count, not only what the scene shows: "Fighters fly in
their real units" (flyRealUnits), "Every battle has its day" (flyDayLuck) and "Aces and veteran crews" (flyAces), off
on the card, ON in Release2Ship.cpp. AAirBattle::BeginLiveCall tells the rules all three before a battle in the air
opens (TC.airRules; with all off nothing is sent that the rules read, and the log is as it was). What the scene does
with what they send (nothing of it is in any recording today, so every golden stands):
- A fighter group's squadrons (view extra.squad, AirFeed into Group SquadOf and SquadNames): SlotOf lays the group as
  squadrons of SquadOf models, the second to the right, a little back and stepped up, the third to the left and higher,
  the next three behind, instead of boxes of 20. A Gruppe of 40 at Bremen is three Staffeln of seven models.
- A box's veteran crews still flying (extra.vets) and a fighter group's ace (extra.ace, item 44) on its desk tag:
  "41 aircraft, ace Hptm. Werner Wendt (22)", "16 aircraft, 5 veteran crews".
- The rules' lines 'air:day' (the cloud, a controller, a rendezvous, the leaders), 'air:ace' (an ace scores or falls)
  and 'air:vet' (a veteran crew's gunners score, or the crew goes down) are dispatches like any other.
- An ace's painted aircraft (item 44: his group's first) flies while the rules say he lives: PickToFall gives every
  other loss of his group to another of its aircraft while another is left. The loss the rules say was his (air:lost
  extra.aceDown, his name; the rules make it take a model) takes his aircraft, even on its way home, so it goes down
  when, and only when, the dispatch says he did. The models each group loses are the same as without an ace
  (air_ace_fall_probe in run.sh, which gives an ace to every fighter group of each recording: Bremen, Oahu and Midway,
  where two of the nine groups' first aircraft fell for a common pilot's loss before). Look for, with flyAces on in a
  campaign raid against a group with a record: his marks never go down with an aircraft unless the dispatch names him.
94. **Bombers never drawn through one another** (release 2, pass 2; Brian's Mac pictures of 11 December 2026, item 2,
   bombrun-08-t24s: on Bremen's bomb run "two B-17s drawn inside each other", wings and tails through each other). The
   boxprops helper's work (branch air2/boxprops; its NOTES.md in the air-fix-1211 notes, p2-boxprops). One row of the
   Battle rules card, **Bombers never drawn through one another** (`flyBoxApart`; `-TheaterAirBoxApart` /
   `-TheaterAirNoBoxApart`; AirShow::Show::SetBoxApart), a block of its own after `flyEscortOver`, off on the card and
   shipped ON (Release2Ship.cpp); read once as a battle opens (AirBattle.cpp BoxApartRead, after FormationSay in
   BeginReplay and BeginLiveCall), never sent to the land rules. Looks only: who is lost, when and where, and every
   count of the battle stay the rules'. One log line as a battle opens, only with it on ("Air battle: "Bombers never
   drawn through one another" (flyBoxApart) on: ...").
   How it was measured (Tools/air_show/air_box_apart_test): each recording played as AAirBattle::Tick plays it, every
   row as shipped, the slower pace, the bomb run's eye moving the show's eye, at a Mac's uneven frames (38 to 45 a
   second, a hitch now and then); every frame each two bombers' airframes skin to skin, each her model's far mesh at her
   heading, pitch and bank. The gate: none closer than 25 feet, flying or falling, half the 50 feet of wingtip and tail
   clearance the B-17 pilot was taught (Pilot Training Manual for the Flying Fortress, HQ AAF 1943), the flights 75
   feet over and under (303rd BG SOP, 15 October 1944) as item 81's box lays them. With the row off, on each
   recording's own dice: Bremen a falling B-17 through the one ahead of her, 1.7 m (on 18 of the show's 30 dice, 24
   such meetings, and on two of them two stragglers within 25 ft for 5 s and more); Oahu 9 meetings, 2,357 frames
   through each other; Midway 9 and a glider through one flying. The causes, and with the row on:
   - **A bomber going down still flying** (burning, gliding on dead engines, her pilots hit, a flamer, her tail gone)
     was given at once the speed her way down asks of her height left: from the box's 85 m/s to 120 to 141 in two or
     three seconds at the box's own height, through the bombers ahead (Bremen's: her tail gone, 124 m/s). Now she is
     never faster than her speed as she fell out with what the height she has lost gives (v squared = v0 squared + 2gh;
     PilotFall, Craft::FallZ0 and FallV0): a bomber going down has no power to spare. And she is eased out of the way
     of each bomber still flying that she would come within ApartM (40 ft) of in ApartLookS (3 air s), her sink and
     turn flown on as they are going, no faster than ApartMost (FallAside). Never another's way down: a collision is
     the battle's own ("collide", "struck").
   - **Two stragglers** dropping back came to one place behind and below the box, or crossed in height through each
     other: a straggler's place and the place she is eased to are kept StragApartM (60 ft) clear of every bomber of her
     side in her place and of every straggler who fell out before her, given way before she comes to it, never up (on
     her dead engines she could not climb), no faster than StragAsideMost (8 m/s) (StragAside, StragGiveWay).
   - **A torpedo box** going abreast for its run kept the places it had before it let down, and its aircraft crossed
     the line to theirs through the others: its places are given across the line in the order its aircraft fly. Once
     all of it is off its run its places are given again across it in the order its aircraft now fly (Band::bHomeLaid),
     and the whole box goes round for home the one way most of its places ask (Band::HomeWay): turning for a place
     behind her each by the nearer way round, two side by side had turned into each other.
   - **A bomber flying off her place** (a dive bomber joining her box or moving up in it, a place still moving, a
     straggler, on her dive or torpedo run and away from it, going home) has her way given aside of every other bomber
     she would come within AsideApartM (50 ft) of in AsideLookS (8 air s), each flown on her turn as she is turning now,
     no faster than AsideMost (8 m/s) in all, never down within AsideFloorM (60 m) of the sea or the ground nor a
     straggler up (FlyAside). Never one the battle holds to the rounds it counted (Craft::HeldTo), one shot at or told
     to fall, one on her bomb run, or one settled in her place in the box: the tight box's own places are never moved.
   With the row on, none within 25 ft over 240 plays: each recording on 40 of the show's dice at a Mac's frames, 10 at
   30, 40 and 60 frames a second, and 5 at x2 and x4. The box as tight (air_tight_box_test with both box rows and
   AIR_BOX_APART=1, against it off: Bremen's box 818 ft wide, 399 deep, 225 high, the nearest at her height 60 m, the
   wingtip gap 50 ft, the same; Oahu's level box 554 ft wide, the same; every gate passes). The counts the same
   (air_show_test over each recording with every row as shipped, the row off and on: falls the battle's 30, 54 and 33,
   parachutes, losses to guns and hits the same, and the bombers flying at the end the battle's). Off, the core is the
   head's to the byte (air_show_test's tracks over the three recordings cmp-equal to 88bb25bd7's; every golden of
   run.sh). Its cost: the flight core's frame 0.03 to 0.07 ms more on this machine, 0.09 to 0.13 ms a frame to 0.12 to
   0.20 (FlyAside looks at the bombers within reach of one off her place, a few each frame; a Mac frame is 22 to 26 ms).
   The cloud tests (run.sh, the block before "tracks in"): air_box_apart_test on each recording, the row on, at a Mac's
   frames on five dice, at 30 and 60 frames and at x4 (each must pass), and with it off on the recording's own dice
   (each must FAIL); --source for its Unreal side; air_tight_box_test on Bremen and Oahu with it on; air_show_test over
   each recording with it and every row as shipped on ($OUT/box-apart). AIR_APART_TELL=1 tells each meeting,
   AIR_APART_SNAP for the pictures. Unreal-only (not compiled in the cloud): AirBattle.cpp (BoxApartOn, BoxApartRead
   and its two calls; FLandLive::RuleNow, UE_LOG as FormationSay uses them), LandLive.cpp, Release2Ship.cpp.
   Look for, on the Mac (`-TheaterAirBattle=bremen-b17`, the rows as shipped; then `-TheaterAirNoBoxApart` for the old
   picture): on the bomb run, from the camera beside the lead, no B-17 seen inside another; a bomber shot down falling
   away below and behind the box, not running up through it; over Oahu and Midway the torpedo boxes' lines low over the
   sea with every aircraft apart, all turning for home the same way round, and the dive bombers joining their box
   clear of each other. Still open: Brian's own frame was not played again in the cloud (his Mac's frames are its own),
   so if two are still seen inside each other there with the row on, the Mac's log time and whether one of them is
   smoking say which it is; and the bomber the camera rides is drawn by its near shape, the others by their copies,
   which the cloud cannot draw.
93. **Tracers as thin sparks** (release 2; pass 2 of Brian's item 27 of 11 December 2026, "the fire from the machine
   guns didn't look that real also"; branch air2/gunfire, notes in air-fix-1211/p2-gunfire). His Bremen still showed
   each tracer a fat soft salmon dash, his Pearl Harbor still two solid pink-orange beams with blobs crossing the
   screen. Causes, found by drawing his views in the preview first: a fighter's tracer was a glow 9.6 px wide round a
   3.2 px core, a streak 1/30 s of flight (about 30 m, a bomber's length), which the Mac's upscale and bloom about
   double; a ship's light AA (aa25, aa40) joined each round to the one before by a soft hose line (fx-air r2), so a
   stream laid on an aircraft near the eye ran past it as a solid line across the screen, and aa40's tracers, every
   round, were 19 px blobs; and past game.air_far.guns_from_m (1.5 km) every gun laid a standing dash 100 m long every
   0.2 s (FarGunDash), which on a ship stood still over her deck as a cream slab (very likely the "white slabs on the
   ships" of item 4: AimEye's guns-fire-back view of a Japanese ship is past 1.5 km and shows them).
   **Tracers as thin sparks** (`flyTracerLook`; `-TheaterAirTracerLook` / `-TheaterAirNoTracerLook`; ships ON): lays
   Content/Effects/battle-fx-air-tracers.json over both kits before they begin (ShowRowsRead reads the row; LayRows lays
   it after the cases). On: a streak 1/60 s of flight (about 15 m for a .50), a glow 5.4 px round a 2.8 px core (a far
   one-fan tracer 4 px, a cannon's 1.25 times); no hose on aa25 and aa40, each round its own short spark (0.012 s,
   1.15 and 1.35 times as wide), so a ship's guns throw rising strings of separate dots that bend down and burn out;
   US and British ships' tracers red-orange (nations us.ship, gb.ship); and with game.air_far.guns_spark a far gun's
   tracer rounds fly as small one-fan sparks (Battle::FarGunSpark, in the kit), no more than guns_spark_most (300)
   alight and counted with the near tracers' room. Unchanged: one round in five a tracer on aircraft guns, every round
   on aa40, the nations' colours, the cap on a tracer's width near the eye (MostPx, held all along it: a stream 4 m
   off the eye measures body_px plus its pixel of fade), a tracer never drawn behind its muzzle. The fighters already fire in bursts of 0.4 to 2.2 s
   with rests (AirShow's squeeze), so the bursts are as they were. Off: today's picture to the byte (the kit's code
   change reads only game.air_far.guns_spark, which the shipped recipe does not set).
   The log: with it on, its own line `Air battle: "Tracers as thin sparks" (flyTracerLook) on: ...`; off, as before.
   Cost: fewer pieces than before (no hose lines; a far gun's sparks, at most 300, replace its dashes): the cloud
   test's far fight of six ships and 24 fighters held 516 pieces off and 300 on, a battleship's guns near the eye 1,942
   and 1,442.
   The cloud tests: Tools/fx_air_ten/run.sh part C (g++ and clang++), and the preview (tools/battle-fx/preview,
   FX_GUNS_EYE_PLANE and FX_GUNS_EYE_OFF to set the eye by the dive bomber, FX_AIM_YAW for a gunner's guns, FX_BURST for
   bursts). Look for (`-TheaterAirBattle=oahu` with it on, then `-TheaterAirNoTracerLook`): the log line; the ships'
   guns at Pearl Harbor as strings of small red-orange dots rising and fading, no line across the screen; a fighter's
   tracers as short thin bright flicks; far fights as small moving sparks, no standing bar over a ship's deck. Frame
   times at Pearl Harbor against the off run.
98. **Ships throw up a wall of anti-aircraft fire** (release 2 pass 3, 15 December 2026, branch air3/shipflak; Brian:
   "when the torpedo or dive bombers are going after a ship have tons of anti aircraft gun flak like real like"). Row
   `flyShipFlak` ("Ships throw up a wall of anti-aircraft fire"; `-TheaterAirShipFlak`, `-TheaterAirNoShipFlak`;
   shipped ON; looks only: the ships' gunnery has its own dice, so who falls, when and where stay the battle's). On
   (ShipGuns.h `Gunnery::bWall`, AirShow `SetShipFlak`), while any plane is on its dive or torpedo run at a ship
   (`Plane::RunAt`: a dive bomber's target, a torpedo plane's nearest ship ahead), the heavy rounds shown are what the
   bearing batteries fire, no longer at most four a second: at most `WallRoundsMost` 12 a second (banked to half
   that, so never more than 18 in any second), `WallBurstsMost` 240 bursts hanging at once (a burst hangs 25 s; the
   shares are held to nine tenths of what that room keeps up, 8.6 a second), the ships most under attack and nearest
   the eye first, the rest thinned evenly so every ship that fires shows her share. Bursts past 2.5 km from the eye
   are the kit's cheaper `heavy_far` (battle-fx-air-shipflak.json: the same size and hang, fewer lobes). The light
   streams rise to `WallStreamsMost` 96, shared between the ships the same way; every crew prefers a plane on its run,
   so several ships' streams meet on each attacker. Against a low torpedo plane the heavy guns' shells raise a splash
   wall ahead of it (`how105` splashes, at most 40 standing over 10 s), and short and spent rounds pock the sea about
   the ships (at most 4 a second, 6 in any one second, none past 6 km from the eye). A hit the battle gives the ships'
   guns has the nearest ship's streams laid on the plane as it is struck (`Gunnery::Hurt`). The far ship tracers are
   smaller and redder (Brian's 5-pearl-gun-dots-too-big): `air_guns.tracers.ship_far_px` 1.8 px times the row's
   `tracer_wide` where the far one-piece tracer was 4, and the American and British ships' far dots in
   `nations.<n>.ship_far` colours, a deep red only 1.15 times past white; Japanese, German and Italian keep their pale
   yellow, smaller; aircraft's and near tracers untouched. Sound unchanged: each ship's guns of a kind are one battery
   (`HeardKey`), the heavy booms as throttled as before. Counted in air_show_test's "the wall:" line,
   air_ship_flak_test (three fleets, every bound counted from the shots) and fx_air_ten part E (the dots, the far
   burst's cost). Off: every scene and test as before, to the byte. Development only, for judging on the Mac how
   much fire the frame carries: `-TheaterAirShipFlakMost=rounds,bursts,streams,splashes` (each given takes the place
   of the shipped bound through `Show::SetShipWallMost`, ceilings 60 a second, 1200 hanging, 256 streams, 160
   splashes; the rounds a second only tell while the bursts hanging allow them, so `=24,480,160,80` is about twice the
   shipped wall). Unreal-only: AirBattle.cpp (ShipFlakRead, Open's
   overlay, the splash wall's `how105`), AirBattleState.h, LandLive.cpp, Release2Ship.cpp. Look for on the Mac
   (`-TheaterAirBattle=oahu`, then `midway-fleet`, then each with `-TheaterAirNoShipFlak`): the log line; the sky over
   the ship under attack filling with black bursts that hang and drift, more about her than about ships nobody is
   attacking; streams from several ships crossing on each torpedo plane; a line of tall splashes ahead of a low
   torpedo plane, small pocks in the water about the ships; the far gun dots at Pearl small and red; frame times
   against the off run, on battery too.
100. **Finer bombers and attack aircraft** (release 2 pass 3, 15 December 2026, branch air3/planes; Brian: "use blender
   of whatever you need to help improving the graphics to make it look even more realistic"). The four plainest
   aircraft the game draws were the old plain build's (Tools/build_plane.py): the He 111 (Germany's level bomber in
   every air battle), the Ju 87 Stuka (the sea battle's coastal dive bombers and the land battle's German strikes), the
   Il-2 Sturmovik (the land battle's Soviet strikes) and the twin-engined plain bomber (every country's stand-in with no
   level bomber of its own: the Soviet Union before 1941, France before 1940, Poland, the Netherlands, Romania,
   Finland, China and the rest). The modeller's newer four (battle-models/air, 21 November) are brought in as models of
   their own names, as the finer B-17 was (item 60): Content/Models/He111Fine.json, StukaFine.json,
   SturmovikFine.json and BomberFine.json, by Tools/planes_fine.py (each source file pinned by sha256; `--check` reads
   the four against every list the game reads), shaded by Tools/plane_shade.py. Mended there, never by hand: the
   Stuka's coat (the modeller painted her black all over, a night finish; she takes the He 111 file's day RLM 70/71
   over 65, as the Ju 87B of 1939-41 wore) and her wing crosses (laid half off the main wing over the gap to her
   "double wing" flaperon; laid again at the same station on the main wing's own chord); the Sturmovik's far shape
   (her eight RS-82 rockets drawn whole, 7,968 of its 16,050 triangles, now 22-triangle rods). The He 111 and the plain
   bomber came over as handed. Triangles, near / far: He111Fine 76,017 / 8,962 (today 14,774 / 3,834), StukaFine
   53,736 / 11,992 (9,882 / 3,210), SturmovikFine 50,046 / 8,258 (9,306 / 2,762), BomberFine 59,660 / 5,032 (13,986 /
   3,370); past 16 km every aircraft is AirLight's 2,000-triangle light shape as before. Row `flyPlanesFine` ("Finer
   bombers and attack aircraft"; `-TheaterAirPlanesFine`, `-TheaterAirNoPlanesFine`; shipped ON in Release2Ship.cpp;
   looks only). On, AAirBattle::PlanesFineRead (beside B17FineRead, as each battle begins; off with a warning if any of
   the four files is missing) sets the battle's PlanesFineOn and AirShow::SetFinePlanes; ModelFor names the finer file
   (AirShow::FinePlaneFileOf: "Bomber" and a stand-in "Bomber:SOV" both to "BomberFine", which also draws a stand-in
   in its nation's paint where today's "Bomber:SOV:SOV" fell to the default look), and its fallback for a bomber with no
   file is "BomberFine:" + nation, sized to the battle's span as the stand-in always was; AirShow::ShapeOf puts the
   He 111's, the Stuka's and the plain bomber's engines on their files' sockets (fires, smoke and airscrew discs; spans,
   lengths and gunners' stations unchanged). At most `-TheaterAirPlanesFineNear=N` (8) of the four's close-up shapes
   are made a battle, together, apart from the finer B-17's bound (PlanesFineNearRoom, asked through B17FineNearRoom);
   the rest stay on their far shapes however near: a Kampfgruppe of 27 He 111s is at most 8 x 76,017 + 19 x 8,962 =
   778,414 triangles (today all 27 could be near, 398,898). The land battle's strikes (LandBattleAir.cpp's AirShapeOf,
   far forms only, up to eight at once) take the finer files too. Not wired: the sea battle's coastal Stukas
   (SeaBattle.cpp's ModelName keeps today's Stuka: it has no close-up bound of its own). Their rivet and seam lines take
   the coat's colour as the finer B-17's (AirUnitColours::LinesTakeCoat). The cloud test:
   Tools/air_show/air_planes_fine_test.cpp in run.sh (and the walkers of every model file: screws, light, colours,
   perf, shade). Unreal-only: AirBattle.cpp (PlanesFineRead, PlanesFineNearMost, PlanesFineNearRoom, B17FineNearRoom,
   ModelFor, ShapeFor, the opening's warm-up, PlaneMesh), AirBattle.h, AirBattleState.h, LandBattleAir.cpp,
   LandLive.cpp, Release2Ship.cpp. Look for on the Mac: an He 111 raid close to and in formation (`-TheaterAirBattle=`
   a raid with He 111s, then `-TheaterAirNoPlanesFine`), a 1939 Soviet raid's stand-ins in red stars, a land battle's
   Stuka and Sturmovik strikes: the panel lines and glazing close to, the Stuka in green over light blue with her wing
   crosses on the wing, the airscrews turning on their own engines, the engines' fires where the engines are; frame
   times against the off run.
101. **B-17 paint sheen and the silver Mustang, on today's paint** (release 2 pass 3, 15 December 2026, branch air3/metal;
   pass 2's design of 26 and 27 November, p2/ce, ported by hand; Brian, 26 November: "make the new ones work", and of
   the Mustang, 27 November: "it should be shiny silver", "metalic"). Every aircraft was drawn in one flat ink (0.9
   rough, 0.15 specular), so bare metal read as pale grey paint and nothing caught the sky. Two rows, shipped ON:
   `flyB17Sheen` ("B-17 paint sheen"; `-TheaterAirB17Sheen` / `-TheaterAirNoB17Sheen`; with the Finer B-17) and
   `flyMustangMetal` ("Silver Mustang"; `-TheaterAirMustangMetal` / `-TheaterAirNoMustangMetal`). Battle/AirSheen carries
   a point's own finish (gloss, metal) in the mesh's first texture coordinate (Carry: U how far below 0.9 her roughness
   is, V her metal) and the new material M_AirPaint (Tools/build_content.py, build_map_surface(air=True): M_MapSurface's
   own nodes, worn paint and all) turns it into roughness, specular and metal by AirSheen::Law; U = V = 0 is the ink's
   own numbers exactly, so a marking, an earned colour or any other aircraft is drawn as before. The B-17's finish is
   pass 2's sheen file, Content/Data/AirSkin/B17Fine-sheen.json, unchanged: made for B17Fine.json as it is but for the
   shade lists baked in since (air_metal_test checks the bytes), metal on her true fittings alone (steel, blade, line,
   engine, exhaust, gunmetal, hub, head; the art director, 27 November 00:16Z), her coat satin (39, floored at 0.45),
   her glass glinting; the glare guard puts her back to the flat ink where a sun under 15 to 30 degrees would mirror in
   her skin (no sand: the art director, 22 November). The Mustang's is her own file, Content/Models/MustangBare.json
   (Tools/mustang_bare.py from the air rules thread's issue-13 file, the art director's pick: E0E3E5, gloss 25 to 35,
   bare skin metal 100, her black paint satin and no metal; her own floor 0.25 and no glare guard, AirSheen::BareTune),
   drawn in place of Mustang.json (ModelFor, key `|bare`) from the month her dated file's "natural metal, black bands"
   scheme stands (April 1944, the historian's date in her file: the USAAF dropped factory camouflage early in 1944), in every
   month with the campaign's one look (Brian named her coat himself). What changed from pass 2 for today's paint: pass
   2 laid both on its worn overlay (flyB17Skin), which today's tree does not have; today's worn paint is flyPlaneWorn's
   (the near meshes' ink) and the corner shade flyPlaneShade's (baked into every file, laid on its colour by the
   miniatures). So each finish has two inks, her own mesh's with the worn paint as SkinInk has it and her far copies'
   without, as PlaneInk (InkFor); the finish takes the same baked shade only to make a nook's sheen shallower
   (AirLooks::ShadeKept under Carry's square root), never her colour again (one ink a plane, no double darkening); the
   Mustang's old contact shade, which pass 2 multiplied into her colour, is gone (Tools/plane_shade.py baked hers as
   every file's), and her 1,819 rivets, seams and lines on her black paint take that black's own paint so they stay black.
   M_AirPaint missing or older than the build (its sentinels SheenEdge 20 and FillEdition 1, read and never set): all
   three rows of items 101 and 102 off, said once. Development words: `-TheaterAirB17SheenInk=` and
   `-TheaterAirMustangMetalInk=gain,floor,spec,metal,glare,graze,metalfrom` (each optional; 0.32 the art director's
   fall-back Mustang floor if she sparkles). Not given a finish: every other aircraft, and every matt coat (a night
   coat stays matt: nothing carries a finish but these two files). The cloud tests: air_metal_test (M1 to M6, M8, M9),
   air_metal_grid with air_metal_material.py (M_AirPaint's nodes against the law, 30,720 cases). Cost: none a frame
   beyond M_AirPaint's few more sums than M_MapSurface; the texture coordinate rides the meshes the aircraft have.
   Unreal-only: AirBattle.cpp and .h, AirBattleState.h, AirBattleUnitColours.inl, LandLive.cpp, Release2Ship.cpp; the
   Mac's content build makes M_AirPaint. Look for: a B-17 close in sun, her wing tops and back with a faint cool sheen
   that moves as she turns, her glass glinting, no sand on her with a low sun ahead; the Mustangs bright silver mirroring
   the blue above and the white deck below, black bands and anti-glare panel satin, no sparkle at 300 m.
102. **Light from the sky and the cloud below on aircraft** (release 2 pass 3, 15 December 2026, branch air3/metal;
   Brian's Mac pictures of 15 December: the B-17s' sides turned from the sun read 22 to 28 of 255, nearly black, over a
   bright deck under a blue sky, where her sunlit fin is a true olive (131,121,90)). Cause: an aircraft was lit by the
   sun, the sky light's capture (its lower half laid once, SkyLowerOnce, and hardly reaching the aircraft on the Mac) and
   the UnderLight, a lamp straight up that lights only faces turned down; a side square to neither got almost nothing.
   Row `flySkyFill` ("Light from the sky and the cloud below on aircraft"; `-TheaterAirSkyFill` /
   `-TheaterAirNoSkyFill`; shipped ON). On, every aircraft ink is on M_AirPaint (PlaneInk and PlaneWornInk too, at
   nothing carried their own look) and its emissive adds the light of the two halves of the world round her (AirSheen::
   FillOf and FillLaw): the sky above, FillSky, a clear high sky's blue-white at 0.10 of the light the sun gives a face
   square to it (by the day's sky light where the eye is, WeatherSky); the deck, sea or ground below, FillBelow, the
   UnderLight's own light and tones moved into the fill (0.23 over the dark sea to 0.67 over a whole sunlit deck,
   WeatherBounce), the UnderLight then dark. A face gets lerp(below, sky, (1 + up) / 2) of her paint's colour: a belly
   exactly what the UnderLight gave it (the art director's targets on a1acb552's frames), a side half of each, a back
   mostly sky; a face square to the sun holds half of it back (FillSun's alpha, SunHold 0.5) so the sunlit side stays
   as passed; bare metal gives back no colour of its own but mirrors the same two halves by where the eye's way
   reflects, 2 (N.E) N - E (FillMirror 1), which is what makes the Mustang silver rather than grey. By night nothing.
   Over Bremen's deck the shaded side gets 0.087 of the sun's light: picture 2's 26 of 255 is about 46 (air_metal_test
   M7, from the picture's own exposure through her sunlit fin). Sources: the sky's light on a level face at a
   moderate sun is 6 to 14 % of the direct beam's (the ASHRAE clear-sky model's sky factor C, 0.058 in January to 0.136
   in July, at the ground; less at bomber height, where the sky is darker, so 0.10 is not low); the tops of a
   stratocumulus deck give back 60 to 80 % of the sun (cloud albedo, any meteorology text), so the light from below is
   if anything brighter than the UnderLight the art director set, which this keeps; wartime photographs of B-17s over
   cloud show the shaded side's olive and its markings plainly. Development word `-TheaterAirSkyFill=strength,sky,
   below,sunhold,mirror` (1, 0.10, 1, 0.5, 1; strength 0 to 3, sky 0 to 1, below 0 to 3, sunhold 0 to 1, mirror 0 to
   2): `-TheaterAirSkyFill=1.5` lifts every shaded side by half again for a still. Cost: no new light (the UnderLight is
   switched off, one directional light fewer on lighting channel 1), a dozen sums in the aircraft's pixel shader and
   two vector parameters set only when the day's light where the eye is moves. Off: the UnderLight and every ink as
   before, to the byte. The cloud tests: air_metal_test M7 and M9, air_metal_material.py. Unreal-only: AirBattle.cpp
   (Open, LightTheBattle, SkyFillSet, SheenSunSet, AirRowsRead), AirBattle.h, AirBattleState.h, LandLive.cpp,
   Release2Ship.cpp; M_AirPaint. Look for: the same three views as Brian's pictures, the shaded sides olive with their
   star and number readable, the bellies over the deck as before, the sunlit sides as before; over the sea under cloud
   the sides darker and bluer; at night as before.

103. **Bombs as the real ones were** (release 2, 22 December 2026; Brian, 16 December, with a wartime photograph of a
   B-17 letting go a tight string of ten finned bombs level from her open bay: "make the bombs look realistic"; the
   Battle rules card's row `flyBombLook`, on in Release2Ship.cpp, `-TheaterAirBombLook` / `-TheaterAirNoBombLook`). What
   was wrong: every bomb was one plain six-sided grey rod, 2 m by 0.4, and every torpedo one 5.5 m by 0.56
   (`BombCopies`, AS2); the Mac's stills of 16 December showed them as grey bars close under the B-17s. How they left
   was already right and is not touched: `Show::Bays` lets one go every 0.15 s from its station in two rows under the
   open doors, moving as the aircraft moves, and the scene stands each along its velocity, so a stick leaves level in a
   tight string and noses over as its fall steepens, which is the photograph. With the row on each is the real bomb or
   torpedo its aircraft carried, built to its own size and paint in plain C++ (Battle/AirBombs.h, no engine in it, so
   the cloud measures and Blender renders the very shapes the game draws): the US AN-M64 500 lb (1.50 m by 0.36 m, box
   fin 0.48 m across, olive drab with yellow bands at the nose, the centre of gravity and the rear of the body) and
   AN-M65 1,000 lb; the German SC 250 and SC 500 (field grey, a yellow stripe along the tail cone, strutted fins); the
   British 500 and 1,000 lb MC (dark green, red and light green nose bands, the drum tail); the Japanese navy's Type 99
   No. 25 and No. 80 (grey, green nose, braced fins); the Soviet FAB-100; an Italian 250 kg and a plain one for every
   other country (ringed fins); and the US Mark 13, the Japanese Type 91 with its wooden tail plates, and an 18 in
   torpedo. Sizes of the US, German, British and Japanese bombs from the ordnance pages read on 16 December (the
   header names them); the German and Soviet paints, the Italian bomb and the torpedoes' figures from memory, for the
   historian to check. One look for the whole war (paint never by the year). Which one: `AirBombs::LoadFor`, by the
   aircraft's model (a B-17 the 500 lb, a Dauntless the 1,000 lb, a Lancaster the British 1,000 lb, an He 111 the SC
   250, a Stuka the SC 500, a Val the 250 kg, a Kate the 800 kg or her torpedo), else by her country; the flight core
   writes it on the bomb as it leaves (`Thing::Sort`, with `Sway`, its own number, and `bTailFirst`), plain data that
   nothing the fight counts reads: the bomb's size, which decides its blast, its fall, its hit and the tally are as
   they were, and Bremen's, Oahu's and Midway's tracks are the same to the byte with the change as without. Two shapes
   each: a fine one of 300 to 510 triangles (twelve sides, the bands, lugs, nose fuze and its vane, fin struts) within
   150 m of the eye through the 55 degree lens (a narrower lens carries it as much farther as it enlarges;
   `-TheaterAirBombNearM=`), and a lighter one of 88 to 148 past it, the same length and width so the change does not
   jump. Each is an instanced copy of its kind's mesh as the rod was (`BombCopiesOf`, kept in `PlaneStills` as
   `bomb|<name>|near` and `|far`, on the plain ink, with its place a frame before), the raid's kinds made ready under
   the opening's black (`WarmShapes`). As the air takes its fins each rocks 4 to 8 degrees about its fall and steadies
   within two seconds, each bomb of a stick out of step with the next (`AirBombs::Sway`); a torpedo barely; the He
   111's and the SM.79's, stowed nose up, leave tail first and swing over in about a second. Cost: a whole group of 48
   B-17s' sticks in the air at once is 576 copies, at most 85,000 triangles were all of them the lighter shape, less
   than one fine B-17; no new material. Off: every bomb the rod's copy, to the byte. Cloud tests:
   Tools/air_show/air_bombs_test.cpp (271 checks: every shape against its drawing, whole, facing out, light enough;
   which each aircraft lets go; the rocking; the game's side from its source) and air_bombs_fly_test.cpp (Bremen, Oahu
   and Midway through the flight core: B17 the us-500, B5N the jp-800 and jp-91, D3A the jp-250, SBD the us-1000, TBD
   the us-mk13). Pictures: Tools/bomb_look.py (Blender; a B-17 with her stick of twelve as the core lays it, the old
   rod beside the new bomb, every kind in a row). Unreal-only: AirBattle.cpp (AirRowsRead, BombCopiesOf, WarmShapes,
   Draw's bomb case), AirBattle.h, AirBattleState.h, LandLive.cpp, Release2Ship.cpp. The load still hanging in
   her before it falls: item 106. Look for: beside and under a B-17 on her run, olive
   bombs with box fins and yellow bands leaving level one after another, rocking and steadying; a Stuka's single bomb;
   a Kate's torpedo with its wooden tail; far sticks as dark specks as before; frame times against the off run.

104. **The ships' wall, seen and flown into** (release 2, 22 December 2026; Brian's "tons of anti aircraft gun flak
   like real like" again, after his Mac of 16 December showed 8 to 15 black bursts in a view and
   `-TheaterAirShipFlakMost=24,480,160,80` changed nothing). Inside the row `flyShipFlak` (item 98): no new row, and
   with the row off every scene and test is as before, to the byte. What was wrong, measured in the cloud
   (Tools/air_show/air_flak_picture.cpp, a rough painter of the kit's pieces from the chase eye or a ship's deck):
   (a) the air battle draws nothing farther than `air.draw_beyond_m`, 4 km, from the eye, so on the run in the barrage
   over the fleet was not drawn at all; (b) a burst was dark for 9 s, pulled into a streak by `stretch_mps` 6, and
   gone by 25 s; (c) the director's lead was 0.65 to 0.95 of the shell's flight, so the bursts went off astern of the
   aircraft (on average 112 m astern over Midway) and the eye that follows her never saw them; (d) the fire shown was
   shared by how near the eye each ship is, not the planes she fires at. Now: a ship's burst has three forms by how
   far it is from the eye, `ship_heavy`, `heavy_far` past `ShipFlakFarM` 2.5 km and `ship_speck` past
   `ShipFlakSpeckM` 5 km (AirShow.cpp; battle-fx-air-shipflak.json), each drawn out to its own
   `air_flak.<kind>.beyond_m`, 14 km (TheaterFxCore: `Bit::OwnBeyond`, read where a burst is laid; a kind without
   one is drawn as before), blacker, stretching 2.2 m/s, dark 12 to 17 s and hanging to 50 s
   (`linger.flak.by.<kind>`); the wall's bounds `WallRoundsMost` 14, `WallBurstsMost` 650, `WallHangS` 50 (11.7 a
   second sustained); barrage fire, the director's lead `WallLeadLo` 0.9 to `WallLeadHi` 1.35 and `WallAheadShare`
   0.65 of the rounds laid on a plane on its run bursting up to `WallAheadS` 18 s of its flight farther along the
   run (never past its ship, never under `WallAheadFloorM` 80 m), scattered wider the farther ahead; a ship's fire
   shown by how near the eye the plane she is laid on is (`WallEyePlaneM` 1,200 m); and of the planes on their runs
   a director or a light gun's crew could pick, one within `WallEyePickM` 2,500 m of the eye is taken as if nearer
   (`WallEyePickLeast` 0.5). The looks only, as before: the ships' gunnery has its own dice and who falls is the
   battle's. Measured (the chase eye on a group through its attack, the bursts of the last 9 s within 1 km of the
   eye, 16 December's against now): Midway 7 and 29, 1 and 26, 4 and 14, 41 and 43, 9 and 16; Oahu 13 and 188, 17 and
   68, 42 and 86, 29 and 61, 21 and 48; bursts hanging at most 200 and 364, 174 and 502; the bursts on average 11 m
   ahead of the nearest aircraft where they were 112 m astern. The pieces: a heavy burst is 17, `ship_heavy` 11,
   `heavy_far` 8, `ship_speck` 4, so the wall's sustained fire hanging 50 s (585 bursts) holds 976 pieces where the
   four a second of before the row held 1,072 (fx_air_ten part E), and the room asked for at the painter's nine
   moments stays under 3,000 where 16 December's passed it (Midway 2,314 at most against 3,198; Oahu 2,931 against
   3,304). Tests: air_ship_flak_test (barrage: on average 252 m ahead against the old aim's 89 m astern; of two planes
   as near a ship the watched one is fired on), fx_air_ten part E (seen at 9 km, not past the reach; the pieces; the
   room). Not seen on the Mac yet. Look for (`-TheaterAirBattle=midway-fleet`, then `oahu`; follow a dive or torpedo
   squadron in): from 8 to 10 km out a field of black specks over the fleet that thickens as she closes; bursts
   opening ahead of the squadron and passed through, old ones paling behind; frame times against
   `-TheaterAirNoShipFlak`. To judge more or less fire: `-TheaterAirShipFlakMost=20,1000,160,80`.
105. **The ships' light fire seen from far, as burning sparks** (release 2, 22 December 2026, branch air4/farguns;
   Brian's Mac of 16 December, Pearl Harbor from a dive bomber 2 to 3 km out: item 98's far dashes read as red scratches
   on the water). Inside the row `flyShipFlak`: no new row; the overlay battle-fx-air-shipflak.json and the kit. What
   was wrong: a far ship's tracer was one flat dash 1.8 of the kit's pixels wide, two thirds of a point as his Mac
   draws the scene (1077 of the window's 2881, build 1734's note in AirBattle.cpp), several times as long as wide, in
   a red only 1.15 times past white, so it thinned into the sea behind it; and nothing was laid at the guns. Now
   (TheaterFxCore `ShipSparkLook`, `air_guns.tracers.ship_spark`): a far ship's tracer is a point `core_px` 3 wide
   (times the row's `tracer_wide`) and at most `long` 2.2 times that long (`Bit::LongOfWide`), `core_over` 4 times past
   white, in `nations.<n>.ship_spark.core` (a nation without one keeps its ship colours: Japanese, German and Italian
   pale yellow), and within `fringe_within_m` 2,500 m a softer fan `fringe_px` 8 wide round it in `.body`, the red. It
   slows, drops and burns out as before, and goes out where its round falls into the sea (`sea_ends`). `ship_flash`:
   each round a far mount fires flashes at the muzzle, one piece `px` 6, at most `most` 40 alight. `ship_haze`: a thin
   puff of gun smoke every `every_s` 1.5 s a mount keeps firing, none within `apart_m` 25 of one so young, at most 24.
   Only what is fired: as many sparks as tracers, a flash for a round; the looks' own dice; who is hit is the battle's.
   Heavy bursts, near guns and aircraft's guns untouched. `ship_spark.on` 0, or no such keys, or the row off: as
   before, to the byte. The pieces: Oahu from 2.4 km 196 held on average while the ships fire against 154, 371 at most
   against 300; 64 streams at once about 500 against 300, of the kit's 3,000; fringes, flashes and haze stop when the
   kit is four fifths full. Tests: Tools/fx_air_ten part F. Sketches: Tools/air_show/air_tracer_picture.cpp with
   tracer_picture.py, which puts the kit's pieces through the game's road roughly (drawn size, bloom, upscale, film
   curve); it draws the peach blobs of 15 December and the red dashes of 16 December much as the Mac did. Not seen on
   the Mac yet. Look for (`-TheaterAirBattle=oahu`, the picture oahu-06b-guns-fire-back; then `midway-fleet`): glowing
   orange points climbing from the ships and burning out, small yellow flickers along their decks, none on the water.
   **And item 205, aircraft's rounds are sparks too** (25 December 2026; a repair, no row, no asset). In the Mac's pictures of
   Midway the bullets round a carrier were thick cream bars, square at both ends. They were not the ships' but the Japanese
   fighters': aircraft's tracers had no `tail_fade`, and by day a streak is drawn straight-sided, so each was one
   even bar of the round's palest colour. Now every aircraft's round fades to nothing at its tail (`tail_fade` 1.0,
   `core_tail_fade` 0.9), is a little thinner (`body_px` 5.0 for 5.4, the cannon's `tracer_wide` 1.1 for 1.25), and burns
   orange with a pale head (body 255,150,58, core 255,214,130; Japan, Germany, Italy and any other nation. America, Britain
   and the Soviet Union keep their own colours). Only `battle-fx-air-tracers.json` and its twin in tools/battle-fx; no code.
   To turn it back for a run: `-TheaterFxSet=air_guns.cannon20.tail_fade=0,air_guns.cannon20.core_tail_fade=0`, and the same
   for `rifle` and `hmg`. Tests: Tools/fx_air_ten and Tools/fx_brisk, air_strike_test. Not seen on the Mac yet. Look for
   (`-TheaterAirBattle=midway-fleet`): short hot streaks with a bright head and no square end.

106. **Real bombs hanging in the open bay and under her** (release 2, 22 December 2026; Brian's "make the bombs look
   realistic" again). Inside the row `flyBombLook` (item 103): no new row; off, every aircraft is drawn as before, her
   shapes, their keys and the sections of her mesh. What was wrong: the doors opened on the modeller's plain shapes (the
   finer B-17: two dark bars), and twelve real bombs then fell out; the whole load hung unchanged until the last bomb had
   left, then vanished at once; and a store slung outside (Dauntless, Val, Kate, Stuka, Devastator, Nell, the Betty's
   torpedo) was part of her skin, so she flew home with it still under her. Now one law (Battle/AirBombRacks.h, plain
   C++, no list of aircraft) hangs the very bombs she lets go, from what her file says: its part `bombs` or `torpedo`,
   its `bay.port` and `bay.starboard`, and its skin.
   (a) In a bay, `HangInBay`: as many as the flight core lets go (`BombsOf`), two racks either side of the middle line
   (one, where the file's own load is a single file of bombs), nose forward, one above another, as many rows as her
   doors are long; a tail wider than its body (the American box) set a tail's length fore or aft of its neighbour's so
   that they hang closer; nose up in cells where they leave tail first (He 111, SM.79). The lowest leave first. The
   racks go on up inside her as the real ones did: a modelled bay is often lower than the real one (the finer B-17's is
   closed by the wing's skin some 0.7 m above her doors), and a bomb wholly above its roof is not drawn until it falls
   past it: of the B-17's twelve four are seen, and the other eight come down out of the dark after them.
   (b) Outside, `HangOutside`: at the file's own store, tilted as it is, the real one's back where its back was, let
   down up to 12 cm if its fins would stand in her belly; two side by side (Nell). A part that is no single store (the
   finer Sturmovik's `bombs` are eight rockets on her wings) is left as the file has it.
   (c) Each bomb leaves from its own place (`Show::HungOf`, used by `BombStation`; empty with the row off, and then
   `BaysOf`'s two rows as before) and is gone from the racks as it goes (`PlaneOut::StickAway`), so the count left always
   agrees with the count fallen. A bomber's load is drawn only while her doors are open. No aircraft flies otherwise:
   Bremen, Oahu and Midway flown side by side with and without are the same to the bit.
   Cost: section 4 of a near mesh, as the racked load was, on the falling bombs' ink. A finer B-17's open bay is 2,048
   triangles where it was 320, none with the doors shut; the eight near ones a battle makes, all open at once, 16,384
   where they were 2,560, beside the 1,143,168 of the eight aircraft. The most of any file is the Lancaster's 6,076;
   `HungMostTriangles` 6,200 bounds it (past it, the lighter shapes). Slung outside it is cheaper: 296 to 796 where the
   files' own are 996 to 4,480. Tests: air_bombs_test `--models` (every file: as many as she lets go, none in another,
   over her doors, inside her back, the lowest first; every country's bombs in the plain bomber), air_bombs_fly_test (the
   raids flown twice). Pictures: Tools/bomb_look.py `hang`. Unreal-only: AirBattle.cpp (TakeBay, FHung, Hungs, HangLoad,
   HungLeft, BombLookNow, ShapeFor's key `|hang`, PlaneMesh, PlaneNear, Draw), AirBattle.h (FPlaneMade).
   Not done: a far shape (past 300 to 450 m) with a store outside keeps its file's own plain one, before the drop and
   after, as before; the finer B-17's bay has no catwalk or racks modelled; the real B-17 hung twelve 500 lb on four
   racks (four a side inboard, two outboard), here on two. Look for: close under a B-17 as her doors open, olive bombs with
   yellow bands and box tails in the bay, the lowest going first and the bay empty when the last has gone; a Dauntless, a
   Val or a Kate close to, her real bomb or torpedo under her, and nothing there after she drops. The log says for each
   shape "load hung: N of them, M to be seen".

107. **The Lancaster from the modeller's finer file** (release 2 pass 4, 22 December 2026, branch air4/lanc). The
   fifth aircraft of item 100, inside its row `flyPlanesFine`: no new row, no new switch, no new engine call. With the
   row on she is drawn from Content/Models/LancasterFine.json; off, from Lancaster.json, untouched, with the numbers she
   had. `Tools/planes_fine.py` brings the modeller's file in (pinned by its sha256) and mends two things: her far shape,
   14,116 triangles, brought to 11,988 (the mid-upper turret's fairing, the exhaust stubs and the cabin windows drawn
   simpler far off; the near shape as made), and her instrument panel, whose top corners stood out through the
   windscreen, 0.22 m aft with its dials. `Tools/plane_shade.py` lays her corner shade (item 96). Near shape 78,912
   triangles. Her four engines in `ShapeOf` stand at her file's sockets less her near box's middle, so airscrews, fire
   and smoke sit on them. Black underside and sides kept: she is a night bomber. Her seam and rivet lines take the
   coat's colour (AirUnitColours), and she lets go the same gb-1000 as before (AirBombs).
   Cost: 120 of her, the most seen in a battle worked out here, 8 near and the rest far, are 1,973,952 triangles;
   today's file with the same 8 near 950,720, and with all 120 near 2,809,920. So she shares the row's bound of 8
   close-up shapes (`-TheaterAirPlanesFineNear=N`) and has none of her own. Frame time is for the Mac.
   Who flies her: none of the three recordings. In a campaign Britain and the Commonwealth's day bombing raids, from
   1942, once they have researched four-engined bombers; until then they fly the Wellington. Night raids are not fought
   in 3D, so no night stream is drawn. Tests: air_planes_fine_test, air_b17_fine_test, air_unit_colours_test.
   Unreal-only: AirBattle.cpp (the list of files that must be in the build, now five), LandLive.cpp and
   Release2Ship.cpp (the row's words). Not seen on the Mac yet. Look for: a deep-chested Lancaster with a tall framed
   canopy, round glazed turrets and fine panel lines; airscrews on their spinners; nothing popping at 300 to 450 m.

108. **A far shape that will not come down with its marks** (release 2 pass 4, 22 December 2026, branch air4/own; a
   fault mended, no row and no switch). Brian's Mac, 16 December, with the rows of pass 3 on and with them off:
   "Fw190:GER's light shape left unmade (908 triangles kept of 848 asked)". So every Fw 190 past LightFromM kept her far
   shape, 3,392 triangles where 848 were meant: in a raid met by 160 of them, some 400,000 triangles a frame for
   aircraft a few pixels across. The cause is not her file (its far part alone comes down, 746 of 747): it is her
   marks. The miniatures lay them on the far shape after the model's own points: a cross is three pairs of thin slabs
   one on another (FMiniatureMesh::Slab: a top, an underside and walls 6 mm high), a painted number is ribbons drawn
   both ways round (PaintedNumerals). A join in either would tear it or turn a triangle over, so neither gives up a
   triangle, and with some 700 of them the rest cannot reach what was asked. Rebuilt in the cloud from the miniatures'
   own sums (Tools/air_show/air_light_marks_test.cpp): numbered 5 she is 3,392 triangles and 848 are asked, as the Mac
   logged; this copy keeps 935 where the Mac kept 908 (the game also lays a flat mark onto the curve of the skin).
   The mend: `AirLight::Lighten` takes a speck size, and the game gives `AirLight::SpeckM`, 1.45 m, a pixel at
   LightFromM. A shape that will not come down whole is taken down again without its pieces under that size on every
   side: her six crosses and two numbers, and her own smallest fittings. She then comes down (847 of 848) and lies
   within 0.42 m, 0.29 of a pixel, of her far shape, marks and all; so for every number from 1 to 30. A shape that
   comes down whole is not touched, to the bit: every model file's light shape is what it was (air_light_test, all
   files, both compilers, the same numbers). The log says so once a shape: "... would not come down whole, so its light
   shape is made without its N pieces under 1.45 m". A far shape the taking down cannot read at all (the SM.79's of
   23 November) is still left unmade, with the old warning.
   Known and left: a marked shape that does come down whole spends part of what was asked on its marks (the Fw 190
   numbered 7: 0.77 m from her far shape, a hair over half a pixel); that is today's look for every aircraft with a
   light shape and is not changed here. "Speed: model MustangBare was read late, in the frame that asked" (the speed
   thread's line, Display): the silver Mustang's file is not on the list read ahead of a battle, so it is read once,
   120 ms, as the raid's shapes are made ready under the opening's black; nothing is seen of it, and it is left.
   Unreal-only: AirBattle.cpp's `LightOf` (the call's two more arguments and one log line). Tests:
   air_light_marks_test (9 checks), air_light_test and air_light_screws_test as before.

109. **A man at every gun** (release 2 pass 4, 22 December 2026, branch air4/crew; Brian, 26 November: every gun position
   on an aircraft manned). Counted, the finer B-17 drew nobody at her two cheek guns or her radio room gun, and the
   finer He 111 nobody at her belly gondola's guns. `Tools/plane_crew.py` adds, at the end of a near shape's lists, a
   copy of a man already in the file, his arms and legs bent at the joints to the new place. Laid: the B-17's navigator,
   seated behind the bombardier at the starboard cheek gun (one man serves both cheek guns, one at a time). He belongs
   to the body, his forearms, gloves and grips to his gun's part, as the waist gunners'. No row, no switch: he is in the
   file the row `b17Fine` reads, and nothing that was in that file moved. Her far shape is as it was (it draws no waist
   gunner either). His shade is plane_shade.py's own law for his points alone; the B-17's finish file (item 101) has his
   points too. Do not run plane_shade.py over her file again (see plane_crew.py).
   Cost: 3,566 triangles a close-up B-17 (142,896 to 146,462), 28,528 for eight.
   Made, fitted and shelved (plane_crew.py's SHELVED), because neither can be shown as a man until the modeller opens the
   skin behind the glass: the B-17's radio operator (under the radio hatch's glass her skin is whole, 0.25 m down, and
   he shows as a head and two gloves lying on it) and the He 111's belly gunner (her gondola's windows are glass laid
   on whole skin: no point of him shows from anywhere). So those two guns still fire with nobody seen at them. Also
   counted and not mended: the Pe-2's and LeO 451's belly guns, and four of the SM.79's.
   Tests: plane_crew.py --check, and every test that reads her file. Unreal-only: AirBattle.cpp, B17SheenRead's count of
   her near points (147166). Look for: a second man behind the bombardier through the nose glass and the starboard cheek
   window.

110. **Gunners of the bombers the recordings do not fly** (release 2 pass 4, 22 December 2026, branch air4/types). Faults
   mended for everyone, no row, all in AirShow.cpp; nothing Unreal-only. The three recordings fly B-17s and carrier
   aircraft, and none of what follows touches those.
   A turret that turns all the way round never fired: its arc, 0 to 360 degrees in guns.ts, was read as the remainder of
   360, nothing (`Show::Bears`, `Show::MountsOf`; now `YawSpan`). So the Lancaster's mid-upper turret and the Nell's
   dorsal turret were silent in every battle. Such an arc now has a power turret's window, on her back.
   Guns fired from the wrong place: `ShapeOf` lays every bomber's windows by one rule, and the plain bomber's dorsal
   turret was 5.7 m from its gun, the Stuka's rear gun 3.5 m, the Wellington's beam guns 2.5 m, the Nell's two dorsal
   guns 2.3 m, the Betty's dorsal 1.6 m (the Lancaster's mid-upper would have been 8.6 m). Each now stands at its
   file's sockets less the near box's middle. Not moved, for a decision, because recordings or pinned reports fly them:
   the He 111's forward belly gun (4.7 m), the B-17's ball turret (4.1 m) and the rear gunners of the carrier
   aircraft (2.6 to 4.1 m).
   Dive bombers let go too high: a dive ended at 600 m or after 60 seconds, and the last of a long line (one model to an
   aircraft, from 7 km) ran out of time: 6 of 19 Helldivers dropped at up to 940 m. The clock is now 90 s; the longest
   such dive takes 63.
   Test: air_gunners_test, with data/lancaster-day.json and data/fleet-us-1944.json. Look for: a Lancaster under attack firing from the turret aft of
   her wing, her tracers leaving the turret.

111. **Gunners' fire true to their guns** (release 2 pass 4, 22 December 2026, branch air5/guns; Brian, 11 December: "the
   fire from the machine guns didn't look that real"). Row `flyGunTrue`, shipped ON, `-TheaterAirGunTrue` /
   `-TheaterAirNoGunTrue`; read once as a battle opens (GunTrueRead, AirBattle.cpp) into `AirShow::Show::SetGunTrue`. Off:
   as before, to the byte. Looks only: who is lost and when stay the battle's.
   **Every tracer from its own gun.** `ShapeOf` lays every bomber's gun windows by one rule, so the B-17's ball turret
   fired from 4.1 m off its gun (and one in five of the ways it could fire went through her own belly), the He 111's
   forward belly gun 4.7 m, the carrier aircraft's rear guns 2.6 to 4.2 m. On, `LayTrueGuns` puts each window at its
   file's sockets (`turret.N` less the middle of the near shape's box; an aircraft drawn from the plain bomber's file, that
   file's to her own span), and `MountsOf` takes each mount's own sockets by the names the rules' row gives (`Gun::At`), so
   a mount's guns each fire from their own muzzle, all four in a Lancaster's tail. A power turret takes the window its sockets are
   nearest, so its arc is its own: before, a B-17G's chin turret, first in her rows, had the top turret's window, her top
   turret the ball's and her ball the chin's. The scene draws a stream from the
   show's `Fx::At` (AirBattle.cpp, `case AirShow::FxKind::Gun`), so nothing there changes. The files have no gun for the
   He 111's beam guns: they fire from the glass in her sides. `Shape::HullZ`: her fuselage lies lower than the middle of
   her box, which her fin takes up; a gunner's own line is held clear of her where her file has her (`OwnClear`).
   **One rear gunner.** The rules arm a carrier aircraft as her country's land bomber (guns.ts has none of her own), and she
   fired from a nose, a belly and waists she has not. On, she has the one gun at her back seat, and it fires aft of her
   beam (`RearGunOnly`: the carrier aircraft, the Stuka, the Sturmovik). His gun is still the land bomber's: a Dauntless's
   twin .30 is shown as a pair of .50s. That is the rules', left.
   **No faster than a man.** A gunner lays his gun at 40 degrees a second in a turret, 50 by hand; but a burst meant to miss
   is then stepped sideways past the fighter's edge, and as the fighter rolls or crosses his sights close in that step
   jumps. On, a line more than a tenth faster than he lays is not fired and his finger is off for 0.25 s (FireGuns; Lay's
   Shown; `Checks::SwingHolds`). Never a burst the battle counted: its hit is owed, so about one line in a thousand still jumps.
   Test: air_gunners_test (`--table` the windows, `--swing` the gunners' lines) and run.sh's last block. Look for: a B-17
   under attack from below, her tracers leaving the ball turret itself; a Dauntless or a Kate firing only from the back
   seat, only aft.

112. **See-through glass: the crews in their aircraft** (release 2 pass 4, 22 December 2026, branch air5/glass; the row
   `flyGlass`; `-TheaterAirGlass` on, `-TheaterAirNoGlass` off. Shipped OFF until its Mac pictures were seen; ON from
   23 December 2026 on Brian's ask of that day, "make sure all the planes have the same level of detail and glass
   cockpits", in a commit the Mac update takes only after its timed raid of 48 holds 60 frames a second with the row
   and the close stills read right on his MacBook Air, and leaves out otherwise). Brian's Mac,
   16 December: the finer B-17's nose is a solid blue cone, with her whole crew modelled behind it. The game painted
   glass as one more opaque paint. Counted by rays through every pane from 24 bearings: behind a B-17's glass the eye
   meets a man 14 parts in 100, the cockpit's walls 29, skin 22, fittings 6, nothing (clear through her) 15, and the
   back of a wall 14. The back of a wall is not drawn (one-sided inks), and for 8 of those 14 there is nothing beyond
   it but sky: opened alone, she would have shown holes.
   With the row on, a NEAR shape (within 300 m, kept to 450 m; ridden always) is drawn in three (Battle/AirGlass, plain
   C++): all of her but her glass as before; her panes, section 7, on a new see-through material, `M_AirGlass`
   (build_air_glass: unlit, one face, its tint, the sky and the cloud mirrored in it more toward its rim, the sun's
   glint); and her lining, section 8, the walls within 1.2 m of a pane that turn their backs to it, drawn a second time
   facing in, 5 mm inside the wall, in the file's own cockpit paint. Holes left: under 0.6 part in 100 for eleven
   aircraft measured of twelve (B-17 0.3 of 6.9); 7.7 of 58 through the SM.79's small cabin windows.
   Found on the way: in all the files but the Dauntless', Kate's and Val's, the men's heads, flying helmets and most boots are
   laid inside out (every facing pointing in), so the engine would draw the hollow far side of his head. The row turns
   them right side out as it opens the glass. The files are the modeller's and are not changed; mended there, nothing
   here would turn them again. His face may be a little dark: his
   baked shade was made with him inside out (0.53 of its light kept on the Mustang's pilot, 0.58 to 0.63 on those three).
   Not chosen: a dither or mask in the solid paint. It would have changed the two inks every aircraft shares, shimmered
   under the Mac's temporal smoothing, and still shaded the crew.
   Unchanged by it: every far shape and copy (painted glass, so the glass changes at 300 m); the older files with nobody
   in them (B17, Bomber, He111, Lancaster, Stuka, Sturmovik). Off, no shape is keyed, no section made, no material
   loaded, no light set. No model file, no flight core, no count, no date is touched.
   Cost, on: up to two more pieces drawn for each near aircraft, and 17,567 more triangles for a finer B-17 (12 parts in
   100), 2,378 for a Mustang. The frame time is for the Mac to say.
   Known: a bullet strike near a window may lie on the plane of the glass; a pane sorts as a whole with her airscrews'
   discs, so from some angles one may be drawn over the other in the wrong order.
   A type whose cockpit is not fit to be looked into can keep her painted glass while the row stays on for the rest:
   `AirGlass::StillPainted`, by the name of the file she flies from (none today), or for one run
   `-TheaterAirGlassNot=Betty,Nell`. The new B-17's glass is her own (item 120) and is not asked.
   Strikes on it (23 December 2026, the Mac's first still, the silver Mustang from 8 m: two rounds' black holes, rings of
   bare metal and soot hung in the air beside her pilot's face; and at Midway the same before the Devastator's gunner):
   a strike nearer one of her panes than her skin, or whose soot would lie over one, is a star of pale cracks round a small
   hole on the pane itself, bent with it and ending at its edge, no soot and no metal (`AirLooks::PaneStruck`,
   `LayCrack`; `FMark::bPane`), with the row "flyGlass" on or off (`AAirBattle::PanesOf`: section 7, the new B-17's own
   panes, or on painted glass the panes of her file's paints); a far shape has none. With "flyHitSkin" off, no decal there.
   Why they hung: section 1 keeps the points of what is lifted out of it (panes, doors, guns, airscrews) and the search
   for the nearest skin took them; now only corners its triangles still use.
   Every other mark of "flyHitSkin" is bent along the skin about it and ends at its edge, where a flat one stood off a
   round fuselage and past a wing's trailing edge or a canopy's rear (`LayStrike`'s Skin, `AAirBattle::LayFresh`,
   `HullAround` for the new B-17); laid once a strike (0.1 to 2 ms in the cloud) and kept (`FMark::Laid`).
   The day's last build still showed one black hole before the Mustang's pilot's face and a small ring by her wing's
   trailing edge. The first lay on what is inside her cockpit (of 500 strikes thrown about her canopy, 110 lay on her
   pilot, his sight or the lining): a place shut in on nearly every side with a pane among them is brought out along the
   way the round came, to the pane, or to the skin where that way leaves by it (`AirLooks::BringOut`; two of 500 now). The
   second lay on the edge's own thin face: a mark that does not lie whole where it was laid is moved in, a ring's width or
   two, to where it does, on the side of the wing it was struck from (`AirLooks::SeatOn`). Left: a man in an open cockpit
   can still wear a hole. air_looks_test L3b, L3c, L3d.
   (That one black hole was still there on the build after, and was no mark at all: it was the pilot's goggles, a white
   ring about a black spot. The modeller laid each glass, a pale disc, 1 mm over the end of its black cup; the files hold
   whole millimetres, and on a head tipped back that rounds the glass into the cup's end, by 1.3 mm at the worst, so either
   showed in slices. As a file is opened each glass is brought out 2 mm and smoked, to half its paint's value
   (`AirGlass::Opened::Lenses`, LensLiftM, LensKept; the painted types' packs carry the same, tools/plane-skins/skin.py). Look for:
   dark goggles on a flying helmet at 8 m, no white ring. air_glass_test G1.)
   The marks themselves drawn again the same evening (in no Mac build yet): an even bright ring in a pale disc read as a
   washer bolted on, and the disc as a sticker over a star. Now the bared metal is a flake, wide to one side, dark where
   it is bent in; the soot dark, ragged and close about it; the hole ragged; no two alike (`LayStrike`; 192 triangles a
   round as before, a shell's 452 now 668).
   Glass from afar (23 December 2026, for the update of that night; Brian's Mac the same day, a burning Lancaster
   from 45 m against a bright sky: her greenhouse and her mid-upper turret cages of bare wire). Close up a pane is seen
   by what is behind it, her men and her walls. From 45 m those are a few dots, a dome standing clear of her back has
   only sky behind it, four fifths of that came through, and nothing of the glass was left but its frames, the far
   side's lined ones with them. Now a pane's tint grows with its distance from the eye, by the pixel's depth in the
   material: `Tune::Veil` (0.16) within 12 m, evenly more to `Tune::Far` (0.80) at 60 m and beyond
   (`AirGlass::VeilFromM`, `VeilPerM`; M_AirGlass's "GlassVeilFar", "GlassVeilFromM", "GlassVeilPerM"). Looked at
   squarely it takes 0.23 of what is behind it at 8 m and at 12 as before, 0.37 at 24 m, 0.63 at 45 m, 0.82 from 60 m:
   dark smoked glass in its frames, near the painted glass her far shape takes over with at 300 m, so that change is
   smaller too. Tried on her by the same sums from the Mac picture's place (a test drawing, not the game): 0.70 from
   90 m still a cage, 0.85 from 45 m as good as painted. The new B-17's panes and the painted aircraft's are on the same
   material and take it with their defaults. The material's edition stays 1: one built before this has no
   "GlassVeilFar", is the same glass at any distance as it was, and the log says so once ("was built before its tint
   from afar"); so the Mac build needs TC_REBUILD=M_AirGlass for it, and loses nothing without. Far set to the veil
   (`-TheaterAirGlassLook=,,,,0.16`): as before. Unreal-only: four lines of AirBattle.cpp, the nodes in
   build_content.py. Look for: a Lancaster or a B-17 from 40 to 60 m against the sky, her canopy and turrets dark glass
   in frames, no sky between the bars; from 8 m her crew as clear as on 23 December. air_glass_test G3, G4, G5.
   `-TheaterAirGlassLook=veil,face,rim,glint,far` (0.16,0.08,0.85,1,0.80) for stills. Material: TC_REBUILD=M_AirGlass
   Tools/build_content.sh; missing or of another edition, said once, painted glass kept.
   Tests: air_glass_test (every aircraft file, the look, the source), air_glass_material.py (the material's nodes against
   AirGlass::Look). Unreal-only: AirBattle.cpp and .h, AirBattleState.h, LandLive.cpp, Release2Ship.cpp, build_content.py.
   Look for: the bombardier in a clear nose, two pilots behind their windows, no sky through a hull, the glass still there.
113. **Fighters press their attacks** (`flyPressOn`, "Fighters press their attacks", ships on; release 2 pass 4, 22
   December 2026; `Show::SetPressOn`; Brian, 11 December: "the fighters fly around aimlessly").
   Cause: the battle turns a raid for home on the spot as it bombs. The bombers drawn cannot; they fly on and rally on
   their lead (`BoxFrame`, `RallyFrame`), 2.5 km from the battle's place for them at once and 13 to 14 km some minutes
   later on the made-up raid lancaster-1944. Escorts out of a fight already followed the bombers as flown; every fighter
   in a fight took its perch, pass, guard, duel and place to join from the battle's place, an empty piece of sky.
   On: `LayFlown` lays each bomber box as it is flown once a frame (where, which way, how fast, how far from the
   battle's place), and everything a fighter in a fight measures from its bombers is measured from that: `ShareOut`,
   `PilotFight`, `Pressing`, `ComeIn`, `FlyPass`, `FlyGuard`, `FlyDuel`, `FlyAway`, the hit-and-run of item 16's
   `AirShowHitRun.inl`, and the place a new fighter comes in at (3,200 m behind the box, 900 beside, 600 over). The
   passes themselves are as they were: in, break, out, climb to the perch, in again, each fighter at his own time.
   A second fault, on strikes at sea: a sweep's duel was flown about its bombers' middle, on fleet-us-1944 7.6 km behind
   and 4 km below, so the Hellcats turned away and dived as the fight opened and first fired at 46.8 air s. On, an escort
   duels about its bombers only while they are within 3 km (`EscortFightM`) of the fight, else about the fight: 24.9 s.
   Measured, one play each at 60 frames a second, share of a group's firing time with a fighter within 1.5 km of its
   box: lancaster-1944 20 to 84 in 100, wellington 35 to 98, bremen-b17 51 to 79; longest with none within 2.5 km:
   169 to 4 s, 180 to 2, 80 to 11. Losses to guns seen struck on lancaster-1944: 18 of 38 to 32 of 38.
   No better for it: over six plays each, the share within 1.5 km is 83 and 81 in 100 on stuka-1940, 41 and 41 on
   Oahu, 34 and 33 on Midway (off and on); on stuka-1940 gunners' kills seen struck fell from 10 of 12 to 5 of 12.
   Not mended then (see the last paragraph): strikes at sea still have gaps of one to two minutes. The battle has one group fire on two boxes 7 km
   apart in height (torpedo planes on the water, dive bombers at 7,200 m), and few fighters can be by only one. Dive and
   torpedo bombers fly no rally, so after the turn they too are drawn 2 to 5 km from the battle's place.
   A fighter flown close through a bomber on lancaster-day (about 8 passes in 100, by air_press_test's measure) is as
   common with the row off. Off, every aircraft and effect is as it was, to the bit, on Bremen, Oahu and Midway.
   Tests: air_press_test (data/lancaster-day, fleet-us-1944 and lancaster-1944), the pass probe's gate with
   AIR_PASS_PRESS=1, air_show_test with AIR_SHOW_PRESS_ON=1. Unreal-only: AirBattle.cpp, LandLive.cpp, Release2Ship.cpp.
   Switches: `-TheaterAirPressOn`, `-TheaterAirNoPressOn`. Look for: after the bombs, the fighters still in among the
   bombers as they turn, not a crowd wheeling kilometres off.
   Strikes at sea, the same day. Causes, measured: a patrol met the raid at 7 km, the torpedo planes 6.7 km below it,
   and took 50 to 70 s to dive to them; leaders on their way home with empty guns still held a box's place, so nobody
   went there; after the drop the battle has the bombers low and turned for home while those drawn are up to 7 km off,
   some still at 7 km queuing to dive; and a fighter came round after a pass at 45 degrees of bank, a turn 5 km wide.
   On: bombers more than 2.5 km apart in height (`PartM`) are two fights and the group's leaders part between them, some
   down, the rest up, for good (`ShareOut`, `PartLevels`); a patrol closing on such a raid sends half down before they
   meet, at 80 m/s of sink at most (`PartEarly`); the last pair of either part is not the next sent home (`SetSpent`);
   dive and torpedo bombers after their attack are laid where the most of them are together (`StrewnFrame`); back from a
   pass at them a fighter comes hard round, 71 degrees of bank (`HardRoundBank`, about three g), before he climbs; and
   every dive bomber without a height of its own comes in at 5,600 m and dives from 4,500, not at the battle's 7,200.
   Raids with no dive or torpedo bombers fly to the bit as before it (seven recordings). Figures: air_press_test
   --plays. Not mended: gaps of about a minute remain where a group is down to three or four aircraft or its guns
   are nearly dry, and over Oahu, where two to four Warhawks have three boxes and an escort to fight.
   Tests: air_press_test's data/fleet-ita-1941 and midway-fleet, which fail on the show before this. Look for: over a
   fleet, some fighters going down to the torpedo planes as the raid is met, and others staying with the dive bombers.


114. **The opening shot that holds the raid, the fall that meets its time, the hit that shows** (release 2 pass 4, 22
   December 2026, branch air6/shots). Three faults mended for everyone: no row, and the three set pieces (Bremen, Oahu,
   Midway) are flown and framed as before, to the byte. None of the three shows in them; a campaign's raids are bigger and of other kinds.
   **The opening's shot of the raid** (`AirDesk::Flyover`, `Behind`) stood off by the size of its trailing three, so a
   box of 60 drawn one to one, its boxes stacked, ran out over the top: 24 of 60 He 111s in the picture, 36 of 60
   Lancasters, 30 of 54 Bettys. As the shot begins the eye now takes its stand once: as before where `RaidKept` (0.72) of
   the raid is in the picture from there all the shot, else back until `RaidHolds` (0.8) is, looking on up to the
   raid's middle where that is nearer, never past `RaidBack` (2.4) times. The push-in keeps its length in metres, so
   the eye is no faster. The nearest three are then 56 to 120 pixels wide of 2881, not 125. Level boxes laid as 100 in one
   formation still run out of the top (34 to 73 of 100; B-17s and Lancasters 85 and 88): their boxes stack 700 m high and more, and
   the farther stand would make the nearest smaller than half. The biggest recorded is 60.
   **The burning bomber** (`PilotFall`): one at the shallowest look held 30 degrees nose down, and with "Bombers never
   drawn through one another" on she gathers only the speed her height gives her, so she came down up to 22 s after the battle's 45. The
   least time down at a nose held so steep is known (her speed grows by g times its sine): where even that is later than
   the quarter of her time allowed, she steepens as far as the time left asks, 41 to 44 degrees in the raids flown, `FallSteepest` (80)
   at the most. One who can meet her time flies as she did (`Checks::FallsSteepened`), and so does
   one whose fall began over a cloud deck (`bFallOpen`): she is mostly lost to sight in it, and one that comes down a hole may still
   strike late (Bremen's one such fall is why the set pieces stay as they were). Left: a bomber whose
   pilots are hit rears up first, and from 4,500 m cannot be down in 30 s at any nose: 9 s late, one He 111 of 24.
   **The hit with no strike** (`LandOthers`): a frame's rounds on an aircraft sent one strike, from one gun. A Bf 109's wing cannon fire
   slower rounds than his machine guns; where he had her true for a frame or two at 400 m the cannon's ended on her 0.22 s
   after the only strike. Now a gun's rounds that land with no strike near them in time have their own
   (`Checks::StrikesOthers`).
   Such a strike is drawn and no more (`Landing::bOther`): it takes no turn of the burst's own strikes, is not the "struck a
   moment ago" by which a pilot holds his sight on her or a loss finds its aircraft, and begins no damage. As first joined it
   did all three, and the Spitfires of `data/raid-steps.json` flew a hair differently with every row off (the four pinned
   `shake-*` reports of run.sh, 22 December): mended the same day, the pins untouched.
   Tests: air_shots_test (`--table`, `--falls`, `--rounds` for the measures) and run.sh's last block; air_show_test's opening
   now flies the formation rows the play does (it showed every raid's boxes loose). Look for: a big level raid's opening, the whole
   box in the picture, its top squadrons under the upper bar.

115. **Guns and turrets follow their fire** (release 2 pass 4, 22 December 2026, branch air6/turrets; the row `flyGunsTurn`, shipped OFF until
   its Mac pictures; `-TheaterAirGunsTurn` / `-TheaterAirNoGunsTurn`; it needs item 111's `flyGunTrue`, and says so in the
   log where that is off). Fault: item 111 fires each gunner's burst from his own gun, but the gun drawn never moved: a
   B-17's top turret fired aft with its barrels ahead.
   With the row on, each turret and hand gun of a NEAR bomber (sixteen aircraft files, 46 mounts: 14 turrets, 32 hand
   guns) is a piece of its own, section 9 on, turned about the file's own pivot to the line its gunner has laid. The law
   is Battle/AirTurret, plain C++: the line swings no faster than he lays it (40 degrees a second a turret, 50 a hand
   gun), stays 1.5 s after his last burst, and goes back to rest. A shape coming near has its guns where they should be at once.
   Limits: a turret's lift limits in the files are read as heights over level (they are the arcs of the rules' guns.ts;
   the guns are modelled a little up or down). Hand guns are free parts with no limits in the files: 75 degrees to each
   side, 45 down, 60 up, judged, not sourced. `Clear` then holds each mount's muzzles out of her own hull, as a real
   turret's cams did: the files' limits alone let a B-17's chin turret, a Lancaster's nose and tail and both of a
   LeO 451's turrets put their muzzles inside her. It also keeps a hand gun's breech and its gunner's forearms, which are
   part of the gun, from coming out through her side: a B-17's waist guns so get 65 degrees one way and 35 the other. Her
   tail guns could then hardly move, so they turn at their mount alone, 30 degrees each way, and what is behind it, shut in
   and out of sight, stays as modelled (`bShut`). It does not look at the barrel between mount and muzzle.
   How the line gets there: `AirShow::PlaneOut::GunLines`, filled only with the row on (`TellGunLines`): the line fired
   this frame, else the line laid, else, for a bomber within 600 m of the eye, the line to the fighter within 2,000 m
   coming at his box and in his arc, so that his gun is on it when he opens fire. (Since the last paragraph below: the way the gun stands.)
   His tracers are drawn from the turned muzzle, moved in the scene (`GunSwung`; the frame before's, as effects play first).
   With `flyGlass` on as well, a turret's own panes turn with it inside section 7 and stay see-through, and the lining
   of its walls goes into its piece.
   Known: a hand
   gunner's forearms are part of his gun's piece and swing with it, his body is not: at wide angles they part from him
   (plain in a sketch of a B-17's waist at 50 degrees). Far shapes keep their guns at rest. The He 111's beam guns are
   not in her file. Fighters are never touched.
   Cost, on: one more piece drawn for each gun position of each near bomber (nine for a B-17), and 12,131 points
   worked again in a frame in which all nine move (14,460, and the panes' 2,158, with `flyGlass`); none at rest. The frame time is for the Mac to say.
   Tests: air_turret_test (every aircraft file swept over its travel, the laying, five raids flown with the row off and
   on, the scene's side from its source). Unreal-only: AirBattle.cpp and .h, AirBattleState.h,
   LandLive.cpp, Release2Ship.cpp.
   Look for: the B-17's top and ball turrets on their own tracers, no gap where a turret stands, none turning the wrong
   way, no gun through her fuselage.
   **A gunner fires when his gun bears** (branch air8/bears, the same day; on only with the row). As first built the show gave
   a gunner a fighter and he fired that frame, his gun drawn still at rest or on another: over 10 degrees off its own tracers in 11
   to 67 of 100 firing frames, and in a Kate or a Stuka half the time along a line her one gun cannot be laid on. Now the show keeps
   how every gun stands (`Show::Stands`, `SwingGun`), by the very step the scene draws it by (`AirTurret::Step`, now in
   AirTurret.h) over the same travels: `AirTurretLaws.h`, a table made from the aircraft files by `air_turret_test --laws` and held
   to them by that test. MAKE IT AGAIN when a file's guns, or her hull about them, change. A table and not the files read as they are
   drawn, so that what is flown does not ask which shapes have loaded.
   A gunner follows the nearest fighter coming at his box from 2,000 m, waiting at his gun's stop for one not yet in reach
   (`WatchFor`), wherever the eye is; of those within 700 m he takes the one he can soonest be on; he opens with his sight within
   10 degrees of his aim (`GunOpensDeg`) and his gun within 3 of the line his rounds leave by (`GunBearsDeg`), and never else.
   A fighter up to 7 degrees past his gun's travel (`GunStopsDeg`) he fires on as near as the gun goes, along the gun. A burst the
   battle counted goes to a gun that can be on it within two seconds. He holds his first burst 2.4 to 3.2 s, then fires bursts of 1 to
   1.6 with longer rests (`BurstOn`; a lone rear gunner longer), counted from when he has the fighter, not from a clock. Two of the
   rules' guns on the one gun a file has (a Betty's back) are one gunner. The step itself no longer hurries a gun over a sill:
   its guns rise first, then train. `GunLines` tells how the gun stands, so the scene (`TurnGuns`) needed no change.
   What is flown differs on from off only by what follows from the gunners' fire; the battle's losses are the same. The He 111's
   beam guns, not in her file, fire as before.
   **Guns shut in by a canopy modelled closed are left as they are** (22 December 2026, the joined batch; on only with the
   row). A Kate's, a Val's, a Stuka's and a Pe-2's rear gun cannot be laid lower than 10 degrees over level across more than
   half of their train (`AirTurret::HeldIn`: 84, 77, 58 and 74 of 100 of it; the next, an SM.79's and an He 111's, 35 at
   most): their files have the canopy closed over a gunner who flew with it slid open. Laid by that travel he sat silent
   through most passes: over Oahu, once the fighters part between the dive bombers and the torpedo planes (item 113), the
   gunners' streams fell to 76 of 100 of the row off's, under this item's own bar of four fifths. The show gives such a gun
   no law and tells no line for it (`MountAt::bHeld`): its gunner fires as he does with the row off and it is drawn as
   modelled, as today. KNOWN AND LEFT OUT: those four guns do not follow their fire until their files open the canopy
   (model work; then `air_turret_test --laws` again, and the test's line that names the four changes).
   And the test now knows the flight core's old rule for a fall (`Show::Release`): an aircraft lost with no burst to
   bring it down goes a frame later where a gun of her own fired in the frame just drawn. Since the gunners' fire is not the
   same on as off, that alone can be the first thing to part two flights (fleet-us-1944: an SB2C, frame 17,928); the
   test takes it only where those falling differ by just such aircraft (`LateFall`).
   One throw's gunfire is chance, and the bar of four fifths is no longer judged on one throw alone (found 22 December,
   after item 117: with the row flyPlanesFine on, the made-up Lancaster day gave 31,454 gun-frames of gunners' streams
   against 46,252 with this row off, and it looked like a fault of her finer file). Flown six times each way with other
   dice for the show, that raid gave 46,000 to 88,000 gun-frames with this row off and 31,000 to 88,000 with it on, 94 in
   100 on the average; with today's Lancaster file 26,000 to 79,000 and 39,000 to 72,000, and one throw in six under
   the bar there as well. Putting her engines' boxes or the fighters' marks back where today's file has them moved one
   throw's count as much as the row did (24,000 to 64,000). A fighter brought down a second sooner, and those behind him
   fly other passes. So a recording under the bar in its own throw is flown four times more each way (`Fly`'s `Throw`, the
   show's seed plus a thousand each) and the five are judged together; the Lancaster day with her finer file: 278,612
   against 338,088, 82 in 100. The test still flies that raid with the row flyPlanesFine off, as it always did, where its
   own throw is over the bar. KNOWN AND LEFT OUT: nothing here says the sky is as loud on the average to nearer than
   about one part in six; whoever turns this row on should look at the gunners' fire on the Mac, not at this number.
116. **Long flights are cut, not fast-forwarded** (release 2 pass 4, 22 December 2026; the row `flyTimeCut`, shipped ON;
   `-TheaterAirTimeCut` / `-TheaterAirNoTimeCut`). Brian, 22 December 2026 17:08Z, with a raid on his Mac's screen: "the
   bombers are still flying to fast past the clouds. i thought we fixed this". Fault: item 84 (`airRealPace`) halved the
   player's x1 and left alone the clock's own fast run, "x10 UNTIL THE FORMATIONS MEET" and "x10 UNTIL THE LAST ARE HOME"
   (`AirDesk::Clock::Step`): 10 battle seconds, 20 air seconds, a real second, forty times his x1, for 23 to 38 real
   seconds of every raid. The box's bombers then cross 2,000 to 2,300 m of sky a real second, in full view.
   With the row on the fast run is never seen. As the clock begins it the picture goes to black over 0.6 s at the
   player's own pace; under the whole black the battle is flown at the clock's x10 times 4 (`AirDesk::TimeCut::Under`:
   nobody is looking, and `Show::Advance` flies any step in pilot steps of 0.05 air s); as the formations meet, or the
   battle ends, the pace is the player's at once and the black lifts over 0.9 s. The black carries the raid's title, as
   the opening curtain does, and the cut's words: "THE FORMATIONS CLOSE · 9 MINUTES LATER", "THE FLIGHT HOME · 1 MINUTE
   LATER", the air minutes counted as they pass. A clock he holds and a question that stands lift it; the flyover and
   the strike (the clock's own hold, `StrikeHoldS`) are never cut. The clock's step is untouched: it only tells the cut
   where it stands (`FastShare`, `PlayerRun`, `Home`). The pace ease (item 14's `flyPaceEase`) is taken at once while
   the black stands or moves, as off a hold. The battle flown is the same: the same battle seconds, the same aircraft
   fallen from the same groups; only the real seconds differ (a raid 7 to 20 s shorter to watch).
   NOT for a run that is timed (`-TheaterAirBattleShots`, the timing eye, `-benchmark`, fixed steps) or that nobody
   watches (`-unattended`: the Mac's picture jobs and the film critic keep the clock's run in view, their pictures taken
   by it), unless `-TheaterAirTimeCut` asks by name; the log says which ("Air battle: long flights cut: ...").
   Measured over 23 recordings at x1 with the slower pace on, 60 frames a second: off, 20 air seconds a real second in
   view; on, never over 0.5 (the box's bombers 46 to 61 m a real second); the black stands 4.9 to 8.1 s before the
   meeting and 0.8 to 1.5 s for the flight home.
   Tests: air_time_cut_test (the law on a made clock; the three recordings given off and on; the Unreal side from its
   source). Unreal-only, never compiled in the cloud: AirBattle.cpp (Tick, RealPaceRead), AirBattleScreen.cpp (OnPaint),
   AirBattleState.h, LandLive.cpp, Release2Ship.cpp.
   Look for, in a battle he starts himself: the black within a second of taking command, the title and the minutes
   counting, the picture back as the fighters arrive, and no moment in which the clouds race. In a LIVE battle (the
   rules fed each frame, `Feed`) the hidden run asks four times the rules' work a frame: if the feed cannot keep up the
   black only stands longer (the battle time is held to what is fed); the log tells each cut as it ends ("Air battle: a
   cut ends: N air minutes flown behind the black in S real seconds"). What it does NOT change: how fast the
   clouds pass at the player's own pace. The decks' tops stand some 2.5 km under a box in the rules' MED band (4,500 m);
   a real B-17 box had 5.6 km of air under it. Drawing heavy day bombers higher is not built.

   Not all as dirty (Brian, 23 December 2026: "dont have all the planes the same levels of dirty. i dont want them all to
   look exactly the same"). paint.py works out every place of her sheets twice, as painted and as on one of her nearly new
   (a fifth of the grime, a quarter of the soot, a third of the chips, less fading), and the difference in light, in
   doublings, goes into the finish sheet's red (128 none, 32 a doubling). M_AirHull takes that much more or less of it:
   `HullWorn` -1 nearly new, 0 as painted, over 0 worn further; `HullLean`, `HullRuns` and `HullPhase` sway it across her by
   each point's alpha (`AirHullOwn::Across`, set in `AirHull::MeshOf`), so that one engine is filthy and the next is not;
   `HullMost` keeps bare chips from glowing; `HullTone` and `HullTint` darken and tint the paint itself. `DirtOf` holds a
   dozen in the order a group flies them, with her marks' whiteness and her tally to match; `DirtFor` gives a bomber hers by
   her key, and none is as worn as the next three. `HullDirts` are their inks, four a look, set by `HullDirty` on every mesh
   of hers, a torn wing's and a wreck's too.
   The first dozen ran from -0.72 to 1.45, each with a tint and a tone of its own. Brian of its picture, the same day: "the
   bombers look to dirty and mismatched now". Since then they are one squadron: `HullWorn` from -0.78 to -0.30 (all cleaner
   than the sheets are painted, none spotless: he wants her "gritty and dark not pristine"), no tint of their own, `HullTone`
   set so that all are within a twentieth of one another's light, and one or two repairs each, in olive or seldom primer,
   where there were three to six and some in bare metal. What still tells them apart is her art, letters and tally, and
   close up whose engine is the sootier. The far shape past 300 m is one for all, at most 6% lighter than any of them.
   `HullEdition` went to 2 with this (it is 3 since "InkPlain", item 120's "Any other aircraft"): M_AirHull and M_AirHullInk
   have to be made again, which brings the sheets in again as well; an older one is refused and the finer B-17 flies. `look.py --dirt N` draws the Nth.
   Her pale underside is cleaner than her olive since the evening of the same day (Brian: "the b-17 bottom looks to worn
   down"): paint.py's `PALE_` shares leave it two fifths of the wind's streaks, a quarter of the broad runs, most of the smoke behind her
   turbos and fainter joints, or the clean grey reads as a drawn grid again. That made it 15% lighter as flown (the twelve
   still within a twentieth of one another), so the far shape's three greys in B17New.json went up by as much. Changed
   sheets: a build needs `TC_REBUILD=M_AirHull,M_AirHullInk`, or she flies in the old paint and nothing says so.

117. **The Dauntless, the Kate and the Val from the modeller's finer files** (release 2 pass 4, 22 December 2026, branch
   air10/carrier). The sixth, seventh and eighth aircraft of item 100, inside its row `flyPlanesFine`: no new row, no
   new switch, no new engine call. With the row on they are drawn from Content/Models/DauntlessFine.json, KateFine.json
   and ValFine.json; off, from today's three, untouched. Why: the Pearl Harbor and Midway strikes are flown by them, and
   the modeller's files have better made men and cockpits and, on the Dauntless, a flat-paned
   framed canopy, open over her gunner, where today's hood floats clear of the fuselage. The finer Kate and Val are
   nearly today's from outside: what is new is the men and cockpits, to be seen with item 112's glass on.
   `Tools/planes_fine.py` brings the files in (each pinned by its sha256) and mends two things: the Dauntless's stars
   (0.25 m) and the Kate's wing discs, above and below (0.30 m), moved forward, whose after edges lay on the ailerons, so that every
   wing marking is wholly on the main wing; and the Dauntless's two men turned right side out (3,080 triangles faced
   into them), because her gunner sits in the open and is seen with item 112 off. The Kate's and the Val's men are left
   as handed over and turned as the glass is opened (AirGlass, Turned). `Tools/plane_shade.py` lays the corner shade.
   Discs are plain red, nothing depends on a date. Triangles, near and far: Dauntless 44,779 and 5,092 (today 28,240
   and 4,740), Kate 56,594 and 11,146 (50,438 and 11,002), Val 52,578 and 10,942 (48,440 and 10,846).
   Guns: the Dauntless's twin guns stand elsewhere in her finer file, so `LayTrueGuns` (item 111) and AirTurretLaws.h
   (item 115) have a row for each of her files, and the show takes the finer one with the row on. The Kate's and the
   Val's guns did not move. Their canopies are still modelled closed: laid level or below, the Kate's gun is shut out
   over 90 parts in 100 of its train (84 today), the Val's 84 (77), so both stay among item 115's guns shut in; the
   Dauntless's is free. Engines: unlike the Lancaster's these three keep the numbers they had. Moving the
   Dauntless's 0.35 m to her file's socket changed which Zeros fell over Midway, a fighter's aim being taken at it; her
   fire and smoke start inside her cowling as it is.
   What it does NOT change: every aircraft of the Bremen, Oahu and Midway recordings flies and falls the same to the
   last bit with the row on as off. Oahu's tracers are the same too; over Midway the Dauntless gunners' differ, fired
   from where her guns now are. With the row off all of it is as before. The bombs let go are the same.
   Cost, 8 near and the rest far: Oahu, 24 Kates and 14 Vals at once, 784,276 triangles (today's files the same way
   731,380, with all near 1,888,672); Midway, 20 Dauntlesses, 419,336 (282,800; 564,800). They share the row's bound of
   8 close-up shapes a battle (`-TheaterAirPlanesFineNear=N`): the ninth to come near stays on her far shape however
   close, 11,146 triangles for a Kate, where today's Kate would go to her near one. Over Oahu a Kate has more than 8 of
   these within 450 m, herself among them, three quarters of the time: judge on the Mac whether 12 is better there.
   Tests: air_planes_fine_test, air_turret_test, air_gunners_test, air_glass_test, air_bombs_test, air_b17_fine_test,
   air_unit_colours_test. Unreal-only: AirBattle.cpp (the list of files that must be in the build, now eight),
   LandLive.cpp and Release2Ship.cpp (the row's words). Not seen on the Mac yet. Look for: over Midway, a Dauntless's
   flat framed panes sitting on her fuselage and her gunner in the open behind twin guns, his face and helmet solid,
   his tracers leaving those guns; from behind, the hood's far inner side, which is single-skinned and may show
   as a gap; over Oahu, red discs clear of the ailerons, and any Kate close by that looks plainer than her neighbours
   (the ninth). With `-TheaterAirGlass`, men in all three cockpits. The log must not say a file "is not in the build".
118. **The backs of the men's heads** (release 2 pass 4, 22 December 2026, evening; no row, no switch, no engine call:
   four files and the tool that makes them). Brian, of the test picture of the finer Dauntless: "the gunners helmet
   isnt attached to this head". He was right. The modeller's man, in every file with such men, is a face, a neck and a
   helmet that is a shell: open below and cut away behind from the ears down, with nothing in it. From behind and
   above, where a camera riding with a dive bomber looks from, a hollow helmet stood over a thin neck with the sky
   between them. `Tools/planes_fine.py` (backs_of_heads) lays the back of the head into each helmet, in the helmet's
   leather: the part of a ball about the helmet's middle that lies behind the face, 3 mm inside the least reach of the
   shell there, so it is under the shell wherever there is shell and is seen only below its edge, down to where the
   neck goes into it, with a flat wall across its front behind the face. 192 triangles a man, added after the
   modeller's points and triangles, none of his changed; then `Tools/plane_shade.py` again. Done in the finer
   Dauntless, Kate and Val of item 117 (7 men) and in the finer Sturmovik (2). Triangles, near: Dauntless 45,163, Kate
   57,170, Val 52,962, Sturmovik 50,430.
   The Sturmovik had a second fault, in the game since 16 December: her rear gunner sits in an open cockpit and her
   men were inside out in her file, as the Dauntless's were (item 117), so he was the far inside of a hollow head with
   his face seen through it. Both her men are turned right side out in her file (3,040 triangles), by item 112's own
   law. (No recording the 3D battle shows flies a Sturmovik, so it is unlikely anyone saw him.)
   Who can be seen (rays from where the back of each head is, out past the whole aircraft; 41 files, 32 with such men):
   with the glass painted, as shipped, only these two gunners (9 and 20 parts in 100 of the rays leave the aircraft),
   and a Devastator's and two of a Wellington's men at 1 or 2. With item 112's glass on (shipped OFF) nearly every man:
   up to 23 in 100. KNOWN AND LEFT OUT: the other 28 files' men have the same hollow helmets, and their heads are
   still inside out in the files; both want mending before item 112's row is turned on. The mend here is the tool's
   for any of them (helmets_of, backs_of_heads, men_right_side_out), but each file so mended is a new file to pin.
   The country markings were never missing: the test pictures did not draw them. The game lays them from each
   file's `marks` (CampaignMiniatures.cpp, PlaneMarks), and the finer Dauntless's file names the star on both sides of
   her fuselage, above her port wing and below her starboard one.
   Tests: air_planes_fine_test (the four files' new sizes and prints), air_glass_test (the finer Sturmovik's men now
   need no turning; the Kate's and the Val's are turned as before, 3,874 and 2,703 triangles, the backs of their heads
   not among them), `planes_fine.py --check` (the back of a head in each of these four files' helmets). Look for on the
   Mac: over Midway, from ahead of and above a Dauntless, her gunner's helmet whole down to his collar.
119. **Every crew's men whole and right side out in their own files** (release 2 pass 4, 22 December 2026, late evening;
   no row, no switch; closes item 118's "known and left out"). Item 118 gave four files' men the backs of their heads and
   left 28 files with hollow helmets, and 30 with men still inside out in the file, turned only as they were read with
   item 112's glass on. Before that glass is judged on the Mac every man it shows should be whole, so all of them are
   mended now: 74 men turned in their files (97,873 triangles, by item 112's own law, which now finds nobody to turn in
   any file), and the back of a head laid into the 69 helmets that had none (192 triangles a man, 13,248), so that all
   78 of the modeller's men in the 32 files that carry them are whole. `Tools/planes_fine.py` does it: for the eight
   finer files as it brings them in (every one now, where item 118 named four), and for the 23 others where they lie
   (`--men`: every fighter, and the Betty, Devastator, LeO 451, Nell, Pe-2, SM.79 and Wellington), saying so at the end
   of each one's "about". `Tools/plane_crew.py` does it for the finer B-17 (her base turned and baked anew, her navigator
   laid, then her nine head backs; her near shape goes from 147,166 points to 148,192 and from 146,462 triangles to
   148,190, and her sheen file is made again with her). Nothing of the modeller's but his men's facings and the order of
   their triangles' corners is changed; the new points come after his.
   Turning them in the file found a second fault. `Tools/plane_shade.py` (item 96's corner shade) had been baked over
   men whose facings looked into their own heads, so the rays that ask how shut in a point is left through the inside of
   the head and found it shut in on every side: every helmet stood near the darkest the bake goes (0.40) and every face
   at 0.50, in an open cockpit as in a closed one, and stayed so whoever turned the men later. Baked again right side
   out the helmets' leather stands at 0.53 on the mean of the files (from 0.45) and the faces at 0.56 (from 0.52): a
   little lighter, most where the hood is open to the sky (a Yak's or a Mustang's pilot 0.60), least deep in a hull (the
   B-17's, 0.43). And the bake's far rule is mended: a far point took its shade from the nearest near points whatever
   they were, so the hood's frame and the sill beside a man took his (the far Zero's skin by the hood stood 0.85 for 1);
   now a far point takes it from near points of its own kind, a man's from the men, the rest from the rest. Files with
   nobody in them bake to the same number as before.
   Not touched: the plain Dauntless, Kate and Val (19 November's men are another make, whole and right side out, and
   those files are what item 117's row is pinned to when off), which therefore keep the far shade of the rule before;
   the six files with nobody in them. The bombers' men the modeller never made are still not there (a Lancaster's
   seventh, the He 111's two, the B-17's ball gunner in his shut ball).
   One source change the engine reads: `AirBattle.cpp`'s B17SheenRead names her point counts, and her near count is
   now 148,192 (air_metal_test reads the number out of the source and holds it to her file, so the two cannot part
   again). `AirGlass.h`: its words only.
   Tests: air_planes_fine_test (the eight files' new sizes and prints; its bound on a near shape goes from 80,000
   triangles to 81,000, because the Lancaster's six head backs took her from 78,912 to 80,064: said there), air_glass_test
   (no file has a man to turn; what the law does with one is its own made man's), air_b17_fine_test and air_metal_test
   (her new size, print and counts; the bare Mustang's), `planes_fine.py --check` (31 files: a helmet for each man made,
   the back of a head in each, nobody inside out, the lists one a point), `plane_crew.py --check`. Pictures, cloud
   renders with the glass see-through, before and after (the top turret of the B-17, a Spitfire's and a Zero's pilot,
   the Wellington's, the Betty's top gunner): the strip of bare neck under each helmet is gone. Look for on the Mac,
   with `-TheaterAirGlass`: from behind and above any cockpit or turret, a whole leather head down to the collar, and
   faces that are not black against a lit cockpit.
120. **The new B-17** (row `flyB17New`, "New B-17: painted skin and clear glass", shipped OFF; release 2, 22 December
   2026). Brian: "can you redo the b-17 bombers to see what it would look like in opus 5.6 now?", then, of getting her
   ready, "keep going". Nothing of this has run in Unreal yet, and it does not go on the Mac before he says so.
   What she is: the aircraft of `tools/b17-next`, modelled anew (every panel, rivet, pane and man by script, none of it
   from another's file) and brought down to what the game can carry by `tools/b17-next/game.py`, which writes all of
   `Content/Models/Hull/`: B17New.json, a model file as any other (near and far shape, parts, marks, sockets: every
   name, pivot, gun, engine and place in it is the finer B-17's, so every rule reads her as it read the finer one);
   B17New.hull, the skin that is seen close to, as the graphics card takes it: her body, two bay doors, three turrets,
   their guns and six hand guns, each at three levels (263,000 triangles, 62,000 from 24 m, 22,000 from 75 m); and six
   painted sheets of 4,096 by 4,096 (colour, relief and finish for each half of her), about 100 MB on the card.
   How she is drawn: she takes the finer B-17's place (`AirShow::FileOf`, with "Finer B-17" on; with that off the older
   one flies and the log says so). Far away she is her own far shape, painted by the corner as every aircraft is. Close
   to, in place of the near shape's sections, she hangs meshes that are made once and shared by every one of her
   (Battle/AirHull.h, AirBattleHull.inl), so a second bomber costs her triangles and no more; at most 24 are drawn close
   to at once (`-TheaterAirB17FineNear=N`). Two new materials, `M_AirHull` and `M_AirHullInk` (`Tools/build_content.py`,
   as is the bringing in of the sheets): her finish, her light and the low sun's guard are M_AirMetal's own laws, read
   from a sheet instead of from her points. Glass is item 112's M_AirGlass, whether that row is on or off.
   What the game lays on her, her country's star and bar, her group's number, a group's earned colours (item 95), is
   laid on the skin that is seen, not on the plainer shape under it: each triangle of paint is cut fine, set down on her
   curve and given the sheet's own place there, so rivets and seams show through the star, and each coat of a star
   stands clear of the one under it at all three levels (Battle/AirHullPack.h, Skin and Layer). It is worked out on the
   pool's threads as she is made and turned into a mesh over her body, one a frame. Bullet strikes find that skin too.
   Her nose art lies on her side below her cockpit, 1.54 m wide where the finer one has 1 m, clear of every window
   (`Tools/pack_nose_art.py --new`, Content/Data/NoseArt/panels-new.json). Her turrets, hand guns and bay doors are
   parts of their own and turn as items 106 and 115 turn the finer one's.
   Gritty, and each her own (23 December 2026; Brian, of her first flight on the Mac: "they look great but to shiny", "i
   want it to ne gritty and realistic", "where is the bomber group division symbols on the tail", "i want the
   individuality of each bomber to be shown"). Her sheets are painted again (`tools/b17-next/paint.py`): darker olive in
   uneven coats, mended panels, soot behind every engine and gun, oil down her nacelles and belly, seams black with
   grime; no part of her smoother than 0.62 and 0.12 thrown straight back (0.45 and 0.25 before). `AirHull::FLook` holds
   the finish and `-TheaterAirHullLook=floor,spec,tone,marks,through` tries another for a run (still too shiny: 0.8,0.06).
   Her file's one number gives way to a white square on both sides of her fin and on her starboard wing (the mark
   `USA-GROUP`, drawn near and far); on her fin all of it stands on the flat between the round of the front edge and the
   rudder (the first one hung round that edge: Brian, "the D on the tail is wrapping around the tail"). Close to, each of her wears what no other does, made up from her group and her key
   (Battle/AirHullOwn.h, laid as her stars are, one mesh an aircraft of 6,000 to 12,000 triangles): her group's letter on
   the square, her serial number and her letter in yellow, her squadron's two and her own abaft her waist window, a small
   bomb for each raid by her nose, one to six mended panels in fresh olive, primer or bare metal; and one of a dozen ways
   she is worn (below). None of it goes by the year. Past 300 m only the square, her stars and her shape are left.
   Each 24 of a bigger group fly as a group of their own, with its letter and squadrons, so no two of a raid are lettered
   alike (`AirHullOwn::Of`, counted from the group's first key, `AirShow::Show::FirstKey`). One whose name in the battle is a
   group of the war's ("303rd Bomb Group", `AirHullOwn::Named`: ten of the 1st Division, six of the 3rd) keeps its own letter
   and its own four squadrons' codes on every aircraft, up to 96 with none alike, and the 1st Division's wear theirs on a
   white triangle, 80 inches wide, in place of the square: a shape of its own ("|triangle", `FMiniatureMesh::bGroupTriangle`).
   Checked against 303rdbg.com and the lists of USAAF markings and squadron codes, 23 December 2026. From 24 m off her stars and her
   own marks are a coarser copy of about a quarter of the triangles, lifted a little more (`FarInkBend`); both are filled on
   the pool's threads, and one bomber's marks are made a mesh every fourth frame (`HullOwnEvery`), so that a box coming near
   does not hold a frame. The first of them, and any that took over 8 ms, is said in the log.
   Any other aircraft (23 December 2026; Brian: "make sure all the planes have the same level of detail and glass
   cockpits"). Any aircraft's model can wear painted sheets and clear glass as she does, a type at a time: Battle/AirHullKinds.h
   (names, finish and dirt a type), Battle/AirBattleSkins.inl (the drawing). A type is painted when
   `Content/Models/Hull/<Kind>.hull` is there, Kind the file it flies as (`MustangBare`, `Bf109`, `DauntlessFine`): her pack's
   own layout, everything seen close to in it (crew, pit, guns; the airscrews' hubs but not their blades or blur disc, which
   the scene turns), its number of near points that of `Content/Models/<Kind>.json` or it is refused and says so; a part named
   "body" always, bay doors "bay.<name>", and what turns with `flyGunsTurn` named as its gun position (and "<name>.guns"). Its
   sheets lie beside it, `<Kind>_A_Colour`, `_A_Normal`, `_A_Finish` (.png, of any size; the finish's red as `paint.py`'s
   worn), a second sheet `_B_` where it has one (without it, the pack's second kind reads the first), and one nation's own
   colours as `<Kind>_A_Colour_<NATION>`. `TC_REBUILD=M_AirHull` brings all of them in, and again after any change to one.
   Its json stays what every rule, mark, gun and strike reads; its far shape and copies are as they were, dirt of the row
   `flyPlaneGrit` and all, and its near shape, never itself drawn, has none of that dirt, for the sheets carry it: each aircraft
   wears the look of her own share (`AirHullKinds::LookOf`), so that near and far are one machine. Stars, numbers and a
   group's colours are laid on its skin as on hers, once a look for all of a type; but as worn as the sheet's dirt makes them
   there, whatever colours it has under them, and never metal ("InkPlain"): by the sheet's light, hers, a yellow nose over a black
   one on bare metal came to less than half of itself, and a cross would wear its camouflage's edges. Bombs or a torpedo slung under it
   are the scene's, not the pack's; rockets that never leave it are the pack's. A type's sheets and meshes are read when a
   battle first makes one of it, under the opening's black, and let go with the battle. What only she has (letters, raids,
   torn wings, soot meshes) is hers alone; `AirBattleHull.inl` draws her as before, and `air_hull_test` K10 holds it to that.
   The Battle rules card's row `flyPlaneSkins`, "Painted aircraft", shipped ON since Brian's yes of 23 December 2026 (`State->PlaneSkinsOn`):
   `-TheaterAirPlaneSkins` turns it on for a run, `-TheaterAirNoPlaneSkins` off, and
   `-TheaterAirSkinLook=floor,spec,tone,marks,through` tries another finish on every such type. The types are item 125's. Not
   seen on a Mac. Off, no file of one is looked for.
   KNOWN: (1) with `flyGunsTurn` on too, the show still fires by the finer one's travel (AirTurretLaws.h): her tail guns
   stop 15 degrees short of it, a cheek gun 40, her turrets up to 8 over her own back, so there a tracer can leave the
   line of a barrel. `air_turret_test --laws` with a row for her file cures it, once both rows are to ship together.
   (2) Her sheets are held whole, never streamed. (3) What she costs on a Mac is not known: judge the Bremen box and a
   ridden B-17 with the row on and off before anything else. (4) Her crew does not move.
   Off: her files are not opened, no ink is made, and every aircraft is made, drawn and flown as before.
   Tests: air_hull_test (her file, levels, stars, colours, nose art, guns, what each wears of her own, the row from its source, and any other aircraft's rules), air_hull_material
   (her two materials' nodes run against M_AirMetal's law), and the whole of run.sh. To build on a Mac:
   `TC_REBUILD=M_AirHull,M_AirHullInk Tools/build_content.sh`. Look for: panel lines, rivets and worn edges that stay
   still as she passes; her stars whole at 25, 100 and 300 m; no seam where her far shape gives way at 300 m; her bay
   doors opening on the run in; the log line "new B-17: on" with no warning after it.
123. **The new B-17 comes apart, and a dead engine burns** (row `flyTornOff`, "B-17 wings and tails that tear off", shipped
   OFF: it waits for Brian's own yes; needs `flyB17New`; release 2, 23 December 2026. Items 121 and 122 are the air thread's:
   the opening's scramble, and engines dying and bombers dropping behind). Brian: "remember i want it to feel like a movie and
   realistic with engines being show out an bombers being slowed", and "what happens if one gets shot down". Until now a
   bomber the flight core tore a wing or a tail from was drawn whole to the ground, a flat board falling beside her.
   Battle/AirHullTear.h cuts her body, once a battle and under the opening's black, into six parts at five breaks: each wing
   between its engines and outside the outer one, and her tail behind the waist guns; each break ragged by plates and rivet
   lines, the same on both sides, with torn skin, ribs, spars, stringers and cables in it and her paint burnt for a metre
   round. The flight core says what has gone and how far out (`PlaneOut::Gone`, `GoneAt`), and of a piece which part it is
   (`Thing::Part`, `PartAt`; the bits are `AirShow::PartOf`); nothing in the flying reads them back. She is then drawn from
   the parts left to her (`HullTear`), and the piece is the rest (`HullPiece`), in her own paint, stars, letters, holes and
   soot, its airscrews standing still, tumbling by its own weight (`AirHullTear::SwingOf`); at most 48 pieces, and any past
   that, or any other aircraft's, is a board as before. Her paint and her own marks are cut the same way on the thread that
   lays them (`TearInk`), and joined for what is left the first time it is asked for (`HullCut`, kept by its parts).
   A dead engine's nacelle is scorched and its soot and oil streaked back over her wing in three stages, by the flight core's
   own count (`PlaneOut::Soot`, which nothing drew before): `HullSootOf`, one engine and stage made a frame, on a thread.
   A battle sought back to before a loss makes her whole again. Off: nothing is cut, made or asked, and she falls whole.
   KNOWN: (1) not seen on a Mac: judge the cut's time in the log ("wings and tails that tear off: on"), and the frame a wing
   goes in (her paint's joining is on the game thread). (2) Only the new B-17; every other aircraft falls whole. (3) Past
   300 m she keeps her near meshes once torn (`bNearShape`), so many torn at once cost more than whole ones far off.
   Test: air_hull_test K9. Launch words `-TheaterAirTornOff`, `-TheaterAirNoTornOff`.
121. **The opening shows the defence where it waits on its fields** (release 2, 23 December 2026, night; the row
   `flyClimbShot`, "The defence climbs in the opening", on since 11 December: no new row, no new switch. Number 120 is
   the brand-new B-17's, on its own branch). Brian, 23 December: "why does the scramble fighters clip new show the
   fighters". Two faults, both in `AirDesk::Flyover::BeginClimb`.
   The first: the opening's third shot was laid only for a defence already in the air. The guard's shot needs a
   defending fighter group flying in the view; item 15's staged climb needed a start on the board that does not wait.
   But a defence with no radar waits on its fields until the raid is within 50 km of its target (the rules' ticket,
   `wait: !a.radar`), so on 18 of the 23 recordings (Bremen's and Oahu's among them) neither was laid and the opening
   cut from the target on the ground straight to the battle. Now, where the defence stands on its fields, the shot is
   the scramble: its first squadron already off the ground and climbing out toward the target it guards, sections one
   behind the other at take-off intervals (vics of three; pairs of fours for the nations that fly them, `InFours`), the
   eye low behind the last section and looking up the stream, so that the fighters are large and the sky is behind
   them. From the defender's own view it is the biggest waiting fighter group it holds, from its own field and on its
   own facing, in its own type and markings; from a raider's view, which holds none of the defence, it is the board's
   waiting start nearest the target, heading for it. Nobody rolls on the ground: the fighters' files have no
   undercarriage (a parked one lies on its belly), so the shot begins with every aircraft at least `ScrambleClear`
   (8 m) over the ground under it, the last section lowest. `ScramblePath` is the climb-out (a level run of
   `ScrambleRoll`, then a climb that steepens to `ScrambleRise` m/s and gathers speed); `ScrambleLeader` each
   section's leader along it, `ScramblePlaces` every aircraft. The eye rides behind the rear section, never under
   `ScrambleEyeClear` (62 m) over the ground nor into a cloud's base, and the look is bent to the angular middle of the
   whole squadron so that it lies as far from one edge of the picture as from the other and as far from the upper bar
   as from the lower. It is a staging for the film, as item 15's climb is: nothing of it is counted, the rules still
   scramble the defence when the raid comes within reach, and the aircraft parked on the field are behind the eye.
   The second, found while testing the first: the board's starts are named by corps and the view's groups by a count
   of their own, and the 11 December code asked whether a start was the raid's by looking its corps number up among
   the view's group numbers. In a raider's view of Bremen it took the raid's own start for the defence's (the staged
   defenders climbed at the bombers' own starting point) and passed over the defence's real one because a raiding
   group happened to carry its number. `RaidsOwn` now asks the ground: a start is the raid's where a raiding group
   names its corps, or where it lies behind a raiding group along its way in (no more than `OwnStartAhead` ahead of it,
   within `OwnStartAside` of its track).
   Unreal-only edits, not built in the cloud: `AirBattle.cpp` hands the show's ground to `BeginClimb`, says in the log
   which of the two the third shot is ("Air battle: the flyover's third shot, the defence's first squadron off its
   field" or "... the defence climbing toward the raid"), and the picture run takes its third flyover still for the
   staged shot as for the guard's; `LandLive.cpp` and `Release2Ship.cpp`, the row's words. With the scramble the
   opening is 13.0 s where it was 9.5 s (Bremen, Oahu).
   Tests: air_camera_test (`TestScramble`: the climb-out path; on every recording handed to it the view as recorded,
   the squadron's count, type and nation, drawn in its own shot only, no two within 1.2 spans, none within 8 m of the
   ground, none sinking, the lead above the last and climbing, every aircraft inside the picture and its bars with 60
   px to spare, the nearest 150 to 280 px across and the farthest 30 or more, wings seen at an angle, the eye never
   within 40 m of an aircraft, never under 60 m over the ground, never jumping, never in cloud; the raider's view from
   the defence's field and never from the raid's own start, with the raid's groups named by count and by corps;
   defences of 2 and of 7; rising ground under a low cloud base; `InFours` by nation; `TestClimb`'s own cases moved to
   what they now mean). 718 checks over the 18 made-up raids and the shipped recordings, 0 faults. Look for on the Mac:
   the third opening shot over Bremen and over Oahu (stills "00-flyover-guard"), fighters in their own markings
   climbing away from the eye in threes with sky behind the leading sections, none through the ground, and the log
   line above.

122. **An engine dies where you can see it** (release 2, 23 December 2026, night; the Battle rules card's new row
   `flyEngineOut`, shipped on in `Release2Ship.cpp`; `AirShow::Show::SetEngineOut`; -TheaterAirEngineOut on,
   -TheaterAirNoEngineOut off). Brian, 23 December: "remember i want it to feel like a movie and realistic with
   engines being show out an bombers being slowed"; his 11 December list: "if an engine goes out, they start slowing
   down and losing their spot in the formation, which makes it easier to be picked off".
   What was there, measured at his pace (the clock's x1, half the old one; 30 frames a second) over the three shipped
   recordings and the 18 made-up raids with every row as shipped: smoke or fire at once (item 3), and then nothing an
   eye could follow. A bomber out of her box was 14 to 20 real seconds losing one length (25 m) on it, 19 to 33
   losing 60 m and 30 to 45 losing 150 m, never slower than 0.76 of her box's speed; one her box kept sagged 3 m in
   10 s (`flyStragFall`); no wing moved; and her airscrew stood between one frame and the next. The speeds are the
   battle's and true to life (a four-engined bomber on three falls behind at 4.5 to 9 m/s of the battle's clock,
   which at his pace is a quarter of the wall's): it was real, in slow motion, with the moment itself missing.
   With the row on, three things, all looks:
   - **The wing.** As an engine dies the wing it hangs on goes down: `EngineDropDeg` (8 degrees) for an outer engine
     of four, 0.6 to 1.15 of that by how far out it hangs, a quarter more on a twin, over `EngineDropIn` (1.4 air s);
     her pilot brings it back over `EngineDropOut` (3.2) and holds that side `EngineHoldDeg` (2 degrees) high from
     then on (two dead on one side, the same; one on each, level). It is drawn only: `Show::BankOf` adds it to the
     bank the flying has, for `PlaneOut::Bank`, her guns' places (`Show::Local`), her rounds and her course ahead;
     nothing turns for it and no place in a box moves. On her run her wings are the bombsight's: brought level from
     `EngineLevelS` (3 air s) before her doors open and held so while they are (`Craft::LurchLevel`, `Bays`), and the
     bank she may fly comes down to the run's 2 degrees over the same seconds, not at a step as the doors open. With
     her own bank it is never past a heavy bomber's `HeavyBankMost`. An aircraft the show has one engine for drops
     no wing.
   - **The way lost.** Out of her box she loses a length of her own within `StaggerIn` (3.5 air s) besides what the
     battle has her behind (`StaggerLongs`), her place is let run back at `StaggerPull` (10 m/s2, where it was 2) for
     `StaggerFor` (8 air s), and her speed follows what she is asked in `StaggerLag` (0.8 air s, where it was 4:
     `Cmd::Lag`): thrust gone at once, not eased off. One her box keeps comes to her sag at `SagPull` (6 m/s2, where
     it was 0.3) for the same seconds. Then the battle's own distance, as before. Over the 21 recordings, every type
     alike: a length behind in 7.3 to 8.9 real seconds where it was 14.1 to 16.8, 60 m in 11.2 to 13.3 where it was
     19.4 to 25.6 (Oahu's torpedo and dive bombers, coming down to their runs: 12.7 and 16.0 where they were 19.6 and
     32.7; Midway's 60 m is as it was, her torpedo planes slowing for their drop with the rest). It is about twice the
     pace of before, a film's liberty with the first seconds only; where she ends is the battle's.
     Her heading is taken from her box's own way on, never from her place's as it runs back from her (`Steer` turns
     an aircraft by what she is asked across over what she is asked ahead; with her place going back 40 m/s the metre
     or two a second she was asked across rolled a He 111 to 18 degrees).
   - **The airscrew.** A feathered airscrew runs down over `ScrewRunDown` (3 air s, six seconds at his pace):
     `PlaneOut::DeadTurned`, one for each of `DeadEngines`, is under 0 while it still turns too fast for its blades to
     be seen (the scene keeps its disc), then the degrees its blades have turned since they first showed, at
     `ScrewSeenTurns` (4 a second) as they show and slower to their stop, and the same number from then on
     (`Show::ScrewTurned`). A windmilling one (never feathered: the single-engined types) turns as before.
   Who loses an engine, when, how far behind the battle has her and who is shot down are the battle's: on all 21
   recordings as many bombers fall from each formation with the row on as off. Which of the bombers drawn takes a
   given loss can differ, as with any row that moves an aircraft. Off: the flying, the airscrews and every report
   as they were, to the byte.
   Unreal-only edits, not built in the cloud: `AirBattle.cpp` (`EngineOutOn`, `EngineOutRead` and its two calls as
   a battle opens, a log line when on; the airscrew disc loop reads `P.DeadTurned`: a feathered blade set is shown
   only from 0 on, turned from where its disc stood); `LandLive.cpp`, the row; `Release2Ship.cpp`, its line.
   Known and left: the Sturmovik has no shape of her own in `ShapeOf` and flies as the plain twin, so she drops a
   wing for an engine she has not got (she flies no raid the game shows); soot behind a dead engine (`PlaneOut::Soot`)
   is drawn only on the new B-17 (item 123); a bomber slowing hard in a tight box is given room by `FlyAside` as
   before, and now and then rocks 15 degrees doing it.
   Tests: air_engine_out_test (the run down's law; Bremen, a made-up Lancaster raid and a He 111 raid flown at his
   pace with the row off and on: the wing toward the dead engine for 2 in 3 and more of the engines lost away from a
   run and hardly one with it off, 3 degrees at most with her doors open and her stick aboard, a length behind in 0.7
   of the time or less and 60 m in 0.8, every dead engine's run down told, hidden then turning then still, never
   back and no jump between frames, as many lost; off, nothing told, and a show never told of the row the same as
   one told it is off; the Unreal side's lines from their source; `--table` prints the figures for any recording),
   built with clang++ too. run.sh flies Bremen's and Oahu's tight boxes with the row on and every check of the show
   over the recordings given with it on beside every row as shipped. Look for on the Mac, from the squadron camera
   over Bremen: a B-17's wing dip as an engine is hit, her slide back out of the box within about ten seconds, the
   propeller's blades appearing and winding down to a stop close up, and frame times as before.
   Beside it, for the Mac's picture runs and development only (no row; nothing without the word):
   `-TheaterAirRideType=SBD` has every ride the view picks for itself taken on that aircraft type, by the name the
   battle's recording gives it (SBD, TBD, Wildcat, Zero over Midway; B5N, D3A, Warhawk, Zero over Oahu; B17, Fw190,
   Mustang over Bremen), while one of it is among those offered; with none of it left the rides are as without the
   word. In a picture run that is the still "03-ride-a-fighter" for the viewing side's types and "05-ride-again" for
   the other side's (whichever of the two sides flies the type gets it, the other still is as without the word); the
   chase-view, strike-marks, dead-engine and ace stills pick their own aircraft as before. `RideTypeOnly` in
   `AirBattle.cpp` and its one call where a ride is chosen: Unreal-only, not built in the cloud. Asked for by the Mac
   update, 23 December, to see the finer Dauntless's gunner and her stars close up (items 117 and 118).
   **The picture of the moment** (24 December 2026; a picture run only, nothing in a battle he plays). The still
   "10-dead-engine" rides a bomber whose engine is already dead, so no picture from the Mac had the wing going down or
   the airscrew winding to its stop. The picture run now has "10b-engine-dies". `Battle/AirDiesShot.h` (plain C++,
   flown by the tests) keeps every aircraft's dead engines from frame to frame; the frame a bomber shown and flying,
   her bay shut, loses her first engine, one off her centre line, the run's eye goes to her at once, on the side of
   that engine, in the ride view the dead-engine still uses. Her picture is taken `AirDiesShot::After` air seconds
   later, 1.9 with the show's numbers as shipped: her wing 7.3 of its 8 degrees down and only just on its way back,
   the airscrew at an eighth of its speed, a turn and a half an air second, its blades seen. It is taken only if it
   shows what it is for: the airscrew feathered and its blades told as seen, and her wing 3 degrees or more down
   toward it (`WingLeast`). If not, or if she falls, goes out of sight, opens her bay or loses the ride first, she
   is let go and the next bomber's first engine is waited for. The eye goes to her only once the formations have
   met, with the row on, with no ride, ships, guns or parachutes picture holding it and none due within 8 real
   seconds (`DiesClear`); from then until her picture is taken or she is let go every other picture waits, two
   seconds at a time, as a ride picture waits for the ships picture. Measured by `air_engine_out_test` at his pace:
   over Bremen two such bombers are let go first (one of them for an airscrew that windmills unfeathered), the
   third has it, 61 air seconds after the run up, her wing 5.9 degrees down and the blades turning 9 degrees a frame;
   taken each as it comes the raid has 3 such moments, the Lancasters' 4, the Heinkels' 10; with the row off none.
   On the Mac the eye will mostly be another picture's at Bremen's first, so look for her in the log: "engine dies
   picture: the eye on key N", then "engine dies picture on key N: her wing X degrees down", or "let go". The lines
   in `AAirBattle::TakeShots`, the eye's side in the ride view, and the new members are Unreal-only, not built in
   the cloud; `air_engine_out_test` T4 pins them. Not yet seen on the Mac.
124. **Aircraft that look flown** (release 2, 23 December 2026, small hours; the Battle rules card's new row
   `flyPlaneGrit`, ON in `Release2Ship.cpp` since Brian's yes on his card, 23 December 12:41Z, which the card ties to
   its looking right on his MacBook Air on Saturday 26 December (shipped OFF until then); -TheaterAirPlaneGrit on for
   a run, -TheaterAirNoPlaneGrit off; `Battle/AirGrit.h/.cpp`, plain C++. Number 123 is the brand-new B-17's torn
   wings, on its own branch). Brian, 23 December: "i want it to ne gritty and realistic", "remember i want it to be
   gritty and dark not pristine unless they are hit". On his Mac the evening before the new B-17 flew dark and
   streaked and the silver P-51 beside her chalk white and clean.
   What was there: every other aircraft is painted from her file a point at a time by the miniatures
   (`FMiniatureMesh::Sculpted`): a paint's flat colour, the file's `soot` toward its twelfth paint (0.72 at most),
   then the row `flyPlaneShade`'s baked shade. The files' soot is a true map of where the stains lay (back from the
   exhausts, under the belly, behind the guns, along the hinge lines) but faint: on about one coat point in twelve,
   0.02 to 0.05 of the way to soot on the average over those (the old plain He 111, Lancaster, Stuka and Sturmovik
   0.04 to 0.18). The silver Mustang's skin is E0E3E5. Nothing else dirtied an aircraft.
   What is laid, with the row on, three numbers a point (`AirGrit::Mark`), worked out from the file's own lists
   (points, facings, paints, soot, wear, shade) once a shape and laid on the point's finished paint after its soot
   and before its shade:
   - the stains: the file's own soot brought up (2 of 100 becomes 0.07 to 0.23 of the way to soot; 0.16 to 0.26 on
     the average over a file's sooted points, the old plain files' 0.22 to 0.42), in streaks 1.4 m by 0.16 m fore
     and aft; a rivet or a seam takes the stain of the skin it lies on, a fitting most of it;
   - the film: grime (sRGB 62, 54, 44) in streaks 3.0 m by 0.24 m fore and aft, 0.12 to 0.63 of the way to it and
     0.35 on the average; a third more on what faces the ground, more in corners by the file's baked shade and where
     the file says crews have worn the paint; dirt in the seams (0.13 on the average: none in places, up to
     0.29 in others) and round the rivets (0.05, up to 0.11). Both are the B-17 thread's eye on the first pictures, 23 December: the streaks
     were 1.8 m long and sat on a fin, a metre and a bit from front to back, as soft patches up and down it (cloud
     shadow, not stains: dirt runs back with the air), and seams dirtied evenly at 0.30 stood out more on a pale or a
     bare metal skin than they do today, as a grid drawn on her (on dark paint a seam is near the grime's colour
     already and the dirt in it hardly shows). Of nine streak patterns the one was kept that leaves no side of the
     silver Mustang, the Zero, the Fw 190 or the Spitfire cleaner than the rest of her;
   - the tone: 6% of her light lost everywhere and up to 22% more panel by panel (bricks 0.75 m by 0.60 m).
   A day finish keeps 0.45 to 0.57 of her coat's light on the average (a night bomber's black, darker than the
   grime, 0.74 to 0.86), no point under a twelfth, her far shape within 0.07 of her near one. Never touched: glass,
   the men, lamps, tyres, blades and blur, engines seen through the cowling, torn metal, the cockpit's inside.
   Her markings (every point laid past the file's own) take the dirt of the coat's nearest point under them, the
   file's own soot with it (`AirGrit::Under`, within 0.3 m, on a far shape's sparse wing within 0.9 m), and are
   dulled a little more (`Dull`), so none reads as a sticker. Dirt is matt: the share of her shine a point keeps
   (`ShineKept`; about half on the average) goes with the model (`FMiniatureMesh::GritShine`) and `SheenOnto` makes
   the finer B-17's and the silver Mustang's sheen that much shallower, so the Mustang comes out dull, streaked
   metal, not flat grey. Earned colours are dirtied as the paint they cover (`AirUnitColours::Paint`'s `Grit`).
   Each aircraft her own share of it (Brian, 23 December 12:44Z, the hour the row went into his game: "dont have
   all the planes the same levels of dirty. i dont want them all to look exactly the same"). One painted shape a
   type had given every Mustang of a squadron the same streaks at the same strength, to the point. Now a law
   carries which of five shares an aircraft flies with (`AirGrit::Law::Own`, `OwnMany`, `Shares`): each lays the
   stains, the film, the seams' dirt and the tone by its own numbers and with streaks, patches, blots and panels
   in places of its own (of sixteen patterns tried for each share on all 41 files, one that leaves no side much
   cleaner than the other, 0.80 at the least, and the far shape within 0.07 of the near one).
   One squadron, one paint (Brian, 13:58Z, of the first set of shares, which went from a machine not long from
   the depot to one overdue for a wash, 0.67 down to 0.33 of her coat's light, and of the new B-17s' own dozen
   kinds of wear beside them: "the bombers look to dirty and mismatched now"; the measure was agreed with the
   B-17 thread that hour). Share 0, the dirt as built, is now the most worn of a type and no share lays anything
   more strongly: share 1 is the freshest (soot 0.60, film 0.93, seams 0.90, tone 0.96 of as built), share 2
   smoking engines on a skin a little cleaner (1.00, 0.93, 0.95, 0.99), share 3 a skin as worn behind cleaner
   engines (0.65, 0.98, 1.00, 0.99), share 4 between (0.80, 0.95, 0.92, 0.97). So that such small steps are the
   shares' and not chance's, a share is evened in `AirGrit::Lay`: where its streaks, patches and panels happen to
   lie had moved a coat's light by a twentieth and more either way, as much as the shares are meant to differ by,
   so what her stains, her film and her panels' tone come to over her coat is brought to share 0's (within a
   fiftieth; point for point, not by her paint's colours) and then laid by her share's strengths. A day finish
   keeps, of her coat's light: share 0 0.45 to 0.57, share 3 0.46 to 0.57, shares 2 and 4 0.47 to 0.58, share 1
   0.49 to 0.58; the freshest of a type is lighter than her most worn by a sixteenth of her light on the middle
   aircraft of the 41 (0.02 on the old plain B-17 and He 111, 0.13 on the camouflaged plain fighter, Hurricane,
   Yak and finer Sturmovik, whose pale undersides count for more), a night bomber's by 0.03 at most, and no share
   is darker than share 0 by a hundredth. None is clean: no share lays under half of anything. Share 0
   is the dirt every aircraft carried before, to the byte (the test pins it), with the key it had. An aircraft's
   share is her number in the battle's (`AirGrit::OwnOf(PlaneOut::Key)`: 0 2 4 1 3 and round again, so two
   numbered one after the other never match and any five in a row are all five), the same wherever her shape is
   asked for: `PlaneMesh`, the opening's `WarmShapes` (a side not yet in the air is made ready in every share),
   her earned colours. Each share is a shape of its own a type, near and far (`ShapeFor`'s new last argument; the
   key's `|grit<n>` takes the share above its five strengths), so the far copies of a type are drawn in up to five
   groups where they were one, and the opening waits once a run for up to four more painted shapes a type: by the
   Mac's log of 22 December about 0.12 s each for a fighter and 0.2 s for a Kate or a Val, some 1.5 s more for
   Bremen's three fighter types and some 4 s for Oahu's six (the raw files are read once, as before). Development
   only: `-TheaterAirPlaneGritOwn=1` gives every aircraft of a type the same dirt as before, 2 to 5 that many
   shares, for the Mac's eye and its clock. The new B-17 is left alone as before; the B-17 thread gives her her own.
   Nothing is random from run to run and nothing depends on who flies her: an aircraft's number gives her share. No
   model file is changed; colours only, worked out once a shape, nothing each frame. Off: nothing of it runs and
   every point, key and shape is as before, to the byte. The new B-17 (item 120) carries her dirt on her own
   painted sheets and is left alone: she does go through the miniatures' build (her far shape, and the colours her
   marks and earned colours take from her near one), so the battle never sets the flag for her and gives her earned
   colours no marks (`AirGrit::OwnPaint`: anything in Content/Models/Hull/, and B17New by name; the Mac update
   manager's find on the joined tree, 23 December). With flyB17New off the finer B-17 takes the dirt like the rest.
   Shipped a step lighter (`AirGrit::Shipped`, 14:40Z that day). The calmer new B-17s, each keeping 22 to 70 in
   100 of her sheets' dirt and every one cleaner than her paint of that morning, Brian called "much better"
   (14:28Z). Beside them an escort as dirty as built would be the dirtiest thing in the sky, and on bare metal
   the stains at full strength read as smudges. So the row flies at 0.70 of the stains and the film and 0.80 of
   the seams and the panels' tone (`FAirBattleState::PlaneGritLaw = AirGrit::Shipped()`); her markings are dulled
   as built. A `Law()` is still the dirt as built, which every measure above is of and which
   `-TheaterAirPlaneGritLook=1,1,1,1` flies again. Measured on the 41 files: every share of every aircraft keeps
   more of her coat's light than the same share as built, by 0.10 to 0.12 by day and 0.02 to 0.06 on a night
   bomber; a day finish's most worn keeps 0.57 to 0.67 where 0.45 to 0.57; a type's shares stay within a tenth
   of one another with share 0 the most worn; the darkest point keeps 0.17; near and far within 0.05. Whether
   that is the right weight beside the new B-17 is the Mac's to say (one still of her beside a Mustang).
   For the Mac's eye, development only: `-TheaterAirPlaneGritLook=soot,film,lines,tone,marks`, each 0 to 2 and
   optional ("1,0.6" lays the film at six tenths; what is left out stays as shipped), a shape key for each (`|grit<n>`).
   Unreal-only edits, not built in the cloud: `Campaign/CampaignMiniatures.h/.cpp` (`bPlaneGrit`, `PlaneGritBy`,
   `GritShine`; `FRaw::GritRoles` read from the file's `paint_names`; the key's `|grit` term; the marks laid in
   `Sculpted`'s aircraft branch, the markings after them; `Stamp` carries the shine), `AirBattleState.h`
   (`PlaneGritOn`, `PlaneGritLaw`), `AirBattle.cpp` (`AirRowsRead` reads the row and the word; `ShapeFor`'s key and
   the miniatures' statics set and put back; `SheenOnto`'s last argument and its four calls),
   `AirBattleUnitColours.cpp` (the marks given to `Paint`), `LandLive.cpp` (the row), `Release2Ship.cpp` (its line).
   On the MacBook Air (23 December 2026) all five shares held 60 frames a second in a raid of 48, but the opening's
   black grew from 4.2 to 4.6 s to 8.2 to 9.0, all of it in the shapes made ready, so two are shipped
   (`AirGrit::OwnShipped`, 5.7 to 6.2 s): the most worn and the freshest. More wait for a cheaper way to make a share.
   For the shares, the same day and not built in the cloud either: `CampaignMiniatures.h/.cpp` (`PlaneGritOwn`, read
   into the law before its key), `AirBattleState.h` (`PlaneGritOwns`, `UnitColoursOwn`), `AirBattle.h/.cpp`
   (`ShapeFor`'s last argument `Own` and the law it keys and tells the miniatures by; `PlaneMesh`'s and
   `WarmShapes`' calls; `AirRowsRead` reads `-TheaterAirPlaneGritOwn=` and logs the count),
   `AirBattleUnitColours.cpp` (`UnitColoursFor` notes the aircraft's share, `UnitColoursLay` lays by it).
   Any cloud build line that names `AirUnitColours.cpp` now needs `AirGrit.cpp` beside it (run.sh's seven have it).
   Known and left: the nose art and the tally are meshes of their own and stay clean; the panels of tone are the
   dirt's own bricks, not the model's panel lines; the six old plain files (B17, Bomber, He111, Lancaster, Stuka,
   Sturmovik) name no paints and are read by the plain build's eighteen; a streak can be no finer than the skin's
   own points (a wing's lie about 13 cm apart); a black earned colour comes out a little lighter under grime, as
   dust on black does; only the air battle sets the flag, so aircraft on the campaign map, in the parade and on the
   sea battle's decks are painted clean as before.
   Tests: air_grit_test, 54 checks over all 41 aircraft files, near and far, built with clang++ too (every paint
   name placed; strengths of nought paint every point as today to the byte; marks the same run to run, in bounds,
   never on glass, men or blades; a faint stain brought up in streaks, a rivet in a streak stained with its skin; the
   film thicker underneath, in corners and seams, 14.7 times as uneven across as along; panels of one tone, up to a
   fifth apart; every coat darker, none black, far as near; markings with the skin's dirt; earned colours dirtied
   point for point; the Unreal side's lines from their source; `--table` prints each file's figures, `--dump` and
   `--under` feed the test pictures). Pictures of all 41 clean and dirtied, markings painted:
   /mnt/project-files/air-fix-1211/p16-grit/. Look for on the Mac, over Bremen from the squadron camera and close:
   the silver Mustang and a Fw 190 beside the new B-17 (do they belong to the same war), the stains running back
   from the exhausts, the star no cleaner than the skin round it, no glint off a stained panel; then the same at
   `-TheaterAirPlaneGritLook=1,0.6` and `1,1.4` to choose the film's weight; frame times as before.
129. **Old smoke the eye rides over** (release 2, 23 December 2026; no row and no engine call: one key of
   `Content/Effects/battle-fx.json`, read by the effects kit as the battle opens). On Brian's Mac of 23 December the smoke
   under a burning Lancaster ridden from 45 m read as two flat translucent boards with ruled edges, and a B-17's band of
   smoke had a ruler-straight upper edge. It is not her own smoke, which paints as billows from there. It is the OLD smoke
   of aircraft burning ahead in the stream: after `thin_after_s` a trail keeps one piece in six, each then some 50 m long and
   up to 10 m to a side, laid flat to the screen; the eye that rides over or through one sees a huge flat wedge. The
   distance rule of 22 November (`game.trail_near_eye_fade_m`, `_looms`, `_least_m`) only takes away what is within 38 m,
   so the wedge stood at 40 to 150 m.
   The rule: `game.trail_near_eye_wide` [0.06, 0.22] fades a trail by how wide it LOOMS (half its width over its distance
   from the eye), at any distance: all of it under 0.06, none of it from 0.22, each end of a strip by its own. It is the
   distance rule's own fade (`Battle::TrailNearK`), by width in the picture. It only ever takes away: no strip is moved or
   reshaped, no end is denser than before, and an end that looms under 0.06 is laid to the byte as before. Without the
   key there is no such rule and every frame is as it was (to leave it out of a build, delete the key). It applies where
   the distance rule does: aircraft trails, contrails and gun smoke smears; never a light, a flash, or a ship's funnel plume.
   Measured by the kit's own test (`Tools/fx_air_ten`, part G; the eye 16 m over and 10 m aside of the line a bomber burning
   600 m ahead flew): the smoke within 150 m covers 0.32 of the picture without the rule and 0.10 with it (overlaps counted
   again, each triangle by how dense it is). A bomber burning 1.3 km ahead: 0.15 and 0.08. Plain smoke, a narrow trail:
   0.08 and 0.07. The ridden bomber keeps her own smoke (96% of every corner laid, the rest where it passes the eye; her
   picture from 45 m is the same to the pixel) and so does the 60 m rear quarter shot (97%); from 300 m abeam the frame is
   the same to the byte.
   What it does not do: a wide old trail seen along its length from further off is still a flat wedge, only fainter near
   the eye; rounder old smoke needs the pieces themselves to billow, which is not this. Tried and dropped the same day:
   also narrowing a strip's dense core where it looms (a thin dark line ran down the middle of the piece nearest the eye,
   whose middle point keeps the piece's own density while its far end has none); 0.08 to 0.3 (too little); 0.05 to 0.16
   (it thinned the ridden bomber's own smoke).
   Tests: `bash Tools/fx_air_ten/run.sh` (g++ and clang++, the same numbers from both); the six other tools that build the
   kit pass unchanged (air_show's ship flak test, fx_lamps, air_ground, convoy_looks, sea_show, sea_waves). Look for, on
   the Mac: a burning bomber ridden inside a bomber stream (the Lancaster's ride stills, Bremen's `10-dead-engine`): thin
   haze low in the picture where the boards were; the smoke of the ridden bomber herself as before. Not yet seen there.
130. **Old smoke as a rope of billows** (release 2, 24 December 2026; no row and no engine call: four keys a row of
   `air_trails` in `Content/Effects/battle-fx.json`, read by the effects kit as the battle opens). What item 129 left:
   from a few hundred metres to one side, the old smoke of a burning bomber was a flat paper fan. After `thin_after_s` a
   trail is its long bars, one piece in six, each one smooth strip 50 m long (192 m where it was laid with its aircraft
   over 1.2 km from the eye), with ruled sides and an angular fold at every join.
   The rule: `old_lumps` 5 (on `fire`, `fuel`, `smoke` and `oil`; no other row has it) lays round lumps along each such
   bar, more on a far-form bar by its length, never over 8. Each sits at its own place in the strip's length, on the
   strip's own bowed line, the one to the one side of it and the next to the other by `old_lumps_off` [0.1, 0.45] of the
   strip's half width there; it is `old_lumps_r` [0.5, 0.85] of that half width in size, `old_lumps_alpha` 0.55 as dense
   as the strip is there and of the colour it is there, and comes in once the strip is `old_lumps_px` 40 pixels wide.
   They are the kit's own lumps (`Bit::Lumps`, here `bLumpsAlong`), counted and thinned by the pool every puff's lumps
   share (`game.lumps_most` 48 pieces, the widest first; `lumps_px_most`; `lumps_least_ink`): no new cost law, and never
   more than 8 on each of 48 pieces in a frame.
   Where they are not: on the young trail (they come in between a bar showing whole, `join_by` of `thin_after_s` old,
   and as long again, so the trail as tuned is as it was); on a bar seen end on (`AlongSeen`: none within 7 degrees of
   the trail's line, all from 30: the strip is drawn short and thin there, and round lumps, which no angle shortens,
   piled from every bar down the trail into a black ball round the aircraft ahead, the view an eye in a bomber stream has
   all the time); where item 129's rule or the distance rule has taken the strip from near the eye; and at an end of a
   bar that has begun to let go of the piece next to it (gone by a tenth of the way: the far end lets go by the older
   piece's clock, and the test found faint lumps left standing up to 108 m off the end of a bar that had shortened).
   They melt as any lumps do before the bar itself draws in (`lumps_from`).
   Nothing else is laid differently: every piece laid before is laid still, where it was and as dense. Without the keys,
   or with `old_lumps` 0, every frame is as it was (the kit's code with the keys out passes parts A to G unchanged, and
   part H lays the two frames). To leave it out of a build: take the four `old_lumps` keys out of a row.
   Measured by the kit's own test (`Tools/fx_air_ten`, part H; what each check measured is in `old-lumps.txt`, the same
   counts from g++ and clang++): 250 m abeam of a bomber burning on two engines, looking at her smoke 800 m behind her, 33
   pieces before and 178 now, 145 of them lumps on 33 strips, the densest 0.49, the nearest 501 m behind her; a smoking
   bomber's, 31 and 121; smoke laid in its far form, from 300 m, 29 and 117. Down the trail from 16 m over it: 5 lumps,
   none over 200 m ahead, under a five-hundredth of the ink they have abeam (with the end-on guard out: 105 lumps, 47 of them
   over 200 m ahead, seven tenths of that ink). Riding 16 m over it: none within 40 m of the eye. From 60 m beside the
   young trail: none nearer than 341 m behind her (with the guard out: 160 m).
   What it does not do: seen from just over a trail and along it, the old smoke is the soft fan it was (the lumps are out,
   end on); each lump is a round fan flat to the screen, as every puff of the kit is; where lumps ride, the old trail is
   a little darker than before. The bars' lumps take places in the pool of 48: in a frame with more wide puffs than that,
   the widest keep theirs, as before.
   Tried and dropped the same day: swelling a near-form bar's two sides point by point (`Bit::Billow`, which the far form
   has): thorns, a triangle at every point, and a dark line down the middle.
   Tests: `bash Tools/fx_air_ten/run.sh` (141 checks; g++ and clang++ print the same lines). With `AlongSeen` and the
   young trail's guard taken out of a copy of the kit, three of part H's checks fail: down the trail, riding over it,
   beside the young trail. Look for, on the Mac: a bomber burning a few hundred metres off in the stream, seen from the
   side or from a rear quarter: her old smoke a lumpy rope with a broken edge where the smooth wedge was; the aircraft
   straight ahead not ringed in black. Not yet seen there.
125. **The other aircraft painted the new B-17's way** (release 2, 23 December 2026; the row `flyPlaneSkins`, shipped ON
   since Brian's yes, 23 December: "Add the repainted planes", if they look right and big raids stay smooth on his Mac; the game's half is item 120's "Any other aircraft"). Brian, 23
   December, right after "much better" on the calmer bombers: "make sure all the planes have the same level of detail
   and glass cockpits". The forty aircraft files have triangles enough (a fighter's near shape 27,600 to 43,100); what
   they lack beside the new B-17 is a painted skin: each point wears one flat colour, and panel lines and rivets are
   thin shapes laid over it. So the shapes stay as they are, and each is painted: `tools/plane-skins/skin.py KIND`
   lays the file's own near shape flat on one sheet (xatlas), paints the file's own lines and rivets INTO the sheet
   with the wear the new B-17's sheets carry (panels a little apart in tone, a film thicker underneath and in corners,
   exhaust, gun smoke and oil running back in the airflow from the file's own sockets and stacks), and writes
   `Content/Models/Hull/<Kind>.hull` (TCHULL02, `Battle/AirHullPack.h`, unchanged) with `<Kind>_A_Colour.png`,
   `_A_Normal.png`, `_A_Finish.png`, 2,048 a side. No aircraft file, rule, gun or test of another item changes.
   The pack: one group, "body" (a fighter does not come apart, and its airscrew blades and blur stay the game's own);
   three levels (the near shape as it is, then the new B-17's two coarser errors, taking over at 24 m and 75 m); three
   kinds: skin on the sheet with white points, fittings and crew of one colour each reading a square of a row of eight
   finishes kept at the sheet's top, and glass, which is what `AirGlass::Open` calls a pane (asked of the game's own
   law through `air_glass_test --taken`), with the walls behind it drawn again facing inward and her men turned right
   side out, so a painted type needs nothing of the row `flyGlass` close up.
   Painted AT ITS DIRTIEST: the game shows each of a squadron a share of the sheet's dirt (`AirHullOwn::DirtOf`, by
   `AirHullKinds::LookOf`), so the tool sets the film where the MIDDLE share shows what the far shape shows at the
   shipped law of item 124 (the silver Mustang: 0.62 of her coat's light), and the Finish sheet's red never passes 128
   on bare metal (over it reads as a chip). Unit colours, stars and numbers are laid by the game from the near shape's
   repainted triangles, so nose, boss and bands stay skin.
   Camouflage (the files wear it as one flat colour a point, so an edge ran along triangles): the tool finds a file's
   colours and lays them again on the sheet by a law a type, straight-edged splinter, a hard ragged edge or a sprayed one
   (`SPLINTER`, `EDGED`, `GRADED` in skin.py), mottles and the belly's edge sprayed. Colours are the file's own, none
   by date. A pale coat takes weaker lines, or it reads as a drawn grid; soot is brown-grey, not black.
   What turns is a group of its own about the file's own pivot, as the game turns it by name: `flexgun.N` with its gunner's
   hands, `turret.N` and `turret.N.guns`, `bay.port` and `bay.starboard`. Bombs and torpedoes are the scene's.
   Painted (29, all but the two stand-ins, `Fighter` and `Bomber`, which wear their colours by nation): the silver Mustang,
   Bf 109, Fw 190, Me 262, Stuka, He 111, Zero, Kate, Val, Betty, Nell, C.202, SM.79, D.520, LeO 451, Spitfire, Hurricane,
   Lancaster, Wellington, Mustang, Hellcat, Wildcat, Warhawk, Dauntless, Devastator, the carrier fighter, Yak, Sturmovik and
   Pe-2 (the finer files where item 100 has one). Fighters 2,048 a side, 4 to 7 MB in the repository; the four-engined and
   the larger twin-engined up to 14. All 29, 227 MB. A pack is made from the file beside it: after any change to a
   file's near shape (its men, by Tools/men_inside.py) make its pack again, or the game refuses it, and if only
   places moved and no point was added, it flies the old ones without a word.
   `tools/plane-skins/shot.py KIND today|0|1|2 VIEW OUT.png` draws one as the game would, today's file or a level of the
   pack, in one light, with its country's marks (needs bpy): test pictures for judging by eye, not the Mac's.
   A changed sheet needs `TC_REBUILD=M_AirHull`.
   Found on the Mac on 24 December: a torn ghost star on a Mustang's right wing, on top, where her file has none. A marking is a
   slab, and `Layer::Set` laid its inner face on the skin that faces the same way: the far side of any wing or fin thinner than
   `MarkReach` (20 cm). 24 of the 29 types had it. A marking's face is now left out where the skin nearest to it is turned away
   from it. No switch: it is the marks of `flyPlaneSkins` and the new B-17.
   Later that day, laying a disc and a bar in every place every type is marked: that rule still let slivers through at the edges
   of fins (SM.79 0.08 m2, D.520, LeO 451, the carrier fighter, C.202, the Lancaster), where a marking hangs past the skin and
   nothing on its own side is nearer, and it left a bare strip 4 cm high across the Zero's tail number, whose nearest skin is the
   underside of her tailplane's root. Now what lies under the skin it found is laid only if that is her nearest skin and it is not
   past that skin's edge; what lies over it is left out only if her nearest skin faces the other way outright (a Pe-2's dive brake).
   The Hellcat's number moved 13 cm forward in her file, off the root of her tailplane.
   Found on the way: `AirGlass::Open` lines every wall within reach behind a pane, also a file's own inner wall that
   already faces the room; that copy faces outward a little under the skin, unseen close up, but a coarser level's
   skin cuts into it (a green wall on the Mustang's side past 75 m). The pack lines only walls that turn their back to
   the room (the middle of the panes within reach): 1,814 of her 2,438.
   Tests: `air_skins_test` (run.sh, clang++ too), over every pack but the new B-17's: reads whole and was written from
   the file beside it; her body, and a group for each part that turns; three levels, each coarser, with skin and fittings; skin on the sheet, never in the
   squares; corners wound to face out, facings a unit long and square to the sheet's right; her box inside the file's
   and as wide; glass at every level; three sheets square and alike; and a marking on one side of a wing laid on that side
   alone. `air_hull_test` K11 lays every type's stars and a group's colours on
   its skin, and a disc and a bar in each place it is marked: whole on their own
   side, nothing on the other. Not yet: a look on the Mac, the cost of several painted types at once on the MacBook Air.
   Known and left: at the coarsest level the canopy's rim is jagged along the sill (seen from 75 m on); a wing's
   panels are the lines' own cells, so a panel crossed by no line is one tone; wheels are up in the file, so none are
   drawn; the far shape (beyond 300 m) is the file's own with item 124's dirt, and the change from sheet to points is
   not yet seen on the Mac. Test pictures (cloud renders, country markings painted, not Mac pictures):
   /mnt/project-files/air-fix-1211/p18-skins/.
126. **Every man inside his aircraft** (release 2, 23 December 2026; no row, no switch, no engine call: `Tools/men_inside.py`
   and eleven model files). Brian, of the silver Mustang: "the plilots arm is coming through the plane". The modeller sat
   one man of one size in every cockpit. Rays cast off every triangle of every man in the 35 files with a crew, near and far,
   stopped by all of her but the men and with her glass counted as a wall, found eleven cockpits narrower or lower than he is:
   the silver Mustang's and the finer Sturmovik's pilots' left elbows; both pilots' elbows and their seats' corners on the
   Betty, the Nell and the twin-engined bomber; the top gunners' helmets of the last two; the tops of both SM.79 pilots'
   helmets, through the roof; and a sliver of shoulder and a corner of the seat on the Hurricane, the Fw 190, the carrier
   fighter, the plain fighter and the Warhawk. It stands so with painted glass and with clear glass alike.
   The mend is in the files, near shape and far: a man whose helmet stood through goes down whole, by 4 to 8 cm (a gunner's
   hands stay on his grips and his arms reach); two pilots side by side go 2 to 5 cm toward each other; and what is still
   too wide is pressed in against the side, never nearer than 18 mm, the more the further out it lay, the inner half of
   him as it was. Only points and facings change, and the corner shade baked again after (Tools/plane_shade.py). No
   point, triangle, part, gun, socket or count is added, dropped or moved. The gun on the SM.79's hump, which rides over
   those two helmets, may now point 2.5 to 5 degrees lower ahead and to either side (`AirTurretLaws.h`, made again by its test;
   seen with `flyGunsTurn` on alone).
   Left as they are, seen by rights: the gunners in the open (Dauntless, Devastator, Sturmovik), the open waist and beam
   windows (B-17, Wellington), the He 111's upper hood open behind, the padding of a cockpit's rim. The slit under the hood's
   foot on the Betty, the Nell and the twin-engined bomber shows a finger of a pilot's waist inside it.
   The SM.79's windscreen, badly closed in the modeller's file (a hole over each pilot), is item 132's.
   The first run left the glasses of the moved men's goggles where they had been, 2 to 8 cm off them (Betty, Nell, SM.79, the
   twin-engined bomber: eighteen glasses): moved after them the same evening. `air_glass_test` G1 finds a cup under every glass.
   Tests: `python Tools/men_inside.py --check Content/Models` (any Python with bpy, 2 minutes); air_planes_fine_test pins the
   eleven files. Look for: a clean side below the Mustang's canopy, whole roofs, elbows behind the glass.
127. **An airfield under the take-off, in sunlight; and no hard line across the country** (release 2, 23 December 2026,
   evening; the Battle rules card's new row `flyHomeField`, "An airfield under the take-off", shipped ON, inside
   `flyClimbShot`; `-TheaterAirNoHomeField` and `-TheaterAirHomeField` for one run). The Mac's own pictures of item 121's
   scramble that day: "the take-off scene is nearly black, smeared ground, no airfield". Three causes: the shot lies 15 to
   40 km from the target, where the country's picture has 24 or 96 m a point; nothing was ever built there; and Bremen's deck
   is unbroken, so its shade (`AirSky::DeckShade`) left the ground a sixth of the sun.
   **The field** (`Battle/AirField.h`, `.cpp`: plain C++, no engine): set out in metres from where the squadron stood, along
   its take-off (`Flyover::Home`). Its ground is three pictures, 0.5 m a point near to and 10 m far off, painted by the
   country's own painter with the field laid over it: runway, joints, tyre marks, mended craters, taxiing track, hard
   standings, worn grass. What stands on it is built (`Build`): hangars, one burnt out, a watch office, huts, earth-banked
   pens, lorries, flak posts, crews; the woods, hedges and houses round it are raised off the picture. Fifteen of the
   squadron's own fighters stand in the pens, before the hangars and taxiing out, drawn as any aircraft
   (`HomeFighters`), on wheels the field gives them, for their files have none. Nothing of it is counted.
   **In the scene** (`Battle/AirBattleHome.cpp`): asked for once the battle's own ground is laid, painted and built on a pool
   thread at the background's priority (`HomeAsk`), then laid hidden, a piece a frame (`HomeLay`): 11 pieces for Bremen, 328,000
   faces. It is shown with the third shot and through the glide after it, and all of it, pictures too, is let go
   when the glide ends (`HomeGone`). If it is not ready when the shot begins it is left out whole and the log says so; a picture
   run waits for it. A battle whose ground no painter painted (Oahu's own stage) keeps item 121's shot as it was.
   **The sunlight** (`HomeSun`, `AirSky::OpenOver`): a gap in the deck's shade over the field, whole for 1,300 m and closed 1,500 m
   on, laid with the battle's shade picture as the flyover begins. It stays for the battle: the field is far behind it.
   **The hard line.** The live raid at x4 showed a straight seam across the ground, sharp fields one side and smeared the
   other: the edge of `AirLand`'s 8 m picture against the 24 m one. Each picture's last kilometres are now painted ever
   coarser, to the next one's step at the edge (`AirLand::Frame::Rim`, `StepAt`: 3 km of the 8 m picture, 9 km of the 24 m
   one). For everyone, no row.
   Trap: `FAirLandMade` moved from AirBattle.cpp to `AirBattleLand.h`, for two files need it.
   Tests: air_field_test (366 checks over the eight recordings with a scramble and seven nations). Look for on the Mac:
   Bremen's opening from 9.5 s to the glide's end (still "00-flyover-guard"), the lines "the take-off's field, ..." with its
   seconds and "the take-off's field gets ... of the sun", and no jump in frames as it is laid; and the ground of a live
   raid at x4.
128. **What falls off an aircraft is that aircraft** (release 2, 23 December 2026, evening; the Battle rules card's new row
   `flyRealWreck`, "Wreckage cut from the aircraft", shipped ON; `-TheaterAirNoRealWreck` and `-TheaterAirRealWreck` for one
   run). The Mac's own picture of Bremen that day had "a flat grey-green board" under a burning wing. Every piece of every
   aircraft but the new B-17 was that: one flat box (`Things.Box`, AirBattle.cpp's `ThingKind::Piece`), as long as the wing it
   stood for, up to 14 m, laid afresh each frame, so that it also left ragged ghosts of itself.
   **The cut** (`Battle/AirWreck.h`, `.cpp`: plain C++, no engine): her wings, tail and fuselage are cut out of the shape she is
   drawn by, in her own paint and marks. The tear is ragged, the same line on both its sides; her plates are bent and burnt
   toward it, bare metal at its very edge; behind it her own section stands as a dark frame, broken stringers and a wing's two
   spars sticking out of it. A piece of no named part is a scrap, four of each kind: a panel of skin (under a tenth of her
   span), a slab of wing with both its skins, and, one of an explosion, her nose. Every size goes by her span.
   **In the scene** (`Battle/AirBattleWreck.inl`, after `AirBattleHull.inl`'s way of letting a piece go): a piece told of is cut
   on the pool's threads (1 to 90 ms), aircraft that break up alike sharing one cut, and is not drawn until it is, a few
   frames inside the burst that threw it. Then it hangs on a mesh of its own that is only moved, so it blurs as it should.
   Within 350 m through the lens it is cut from her near shape, farther from her far one. At most 72 at once, 14 of them
   near; new meshes wait once a frame's have taken 2 ms; panels past 1,200 m and slabs past 3,500 m are left out.
   **What is left of her** (`WreckRest`): one that lost a wing or her tail and still falls (`PlaneOut::Gone`) kept both wings
   until now. Within 2,500 m she is drawn as what is left of her, cut at the same line, her strikes put by and the
   airscrews of the wing that went gone with it.
   The new B-17's wings, tail and fuselage are her own breaks (item 123) while `flyTornOff` is on; only her scraps are these.
   (A painted type's piece wore her model file's paint, not her sheets', and a falling wing had no airscrew: item 133.)
   Tests: air_wreck_test (over 12,000 checks: every part and scrap of all 42 aircraft files, near shape and far). Look for on the Mac:
   any aircraft breaking up near the eye (Bremen's Fw 190s and Bf 109s, a Lancaster over the Ruhr), no flat board anywhere, no
   jump in frames as one breaks up, and the lines "wreckage cut from the aircraft: ..." with each cut's faces and time.
131. **A raid opens without standing still** (release 2, 24 December 2026; no row, no switch, no new asset). In all four raid
   runs of the Mac's night of 24 December the picture stood for 1.2 to 2.5 s two seconds into the flyover, just after 24 close-up
   B-17s were hung in one frame (found by the speed thread).
   **What stood** (thirteen raid logs of 23 December laid side by side): the draw thread. In the nine where the ground was still being
   painted it had frames of 0.5 to 1.2 s, and the last of them ended 0.35 to 0.47 s before the ground was laid, which is what the
   last picture's smaller copies took: as the painter's last loop did. In the four where the ground was done first, the same 24
   bombers cost three or four frames of 0.10 to 0.18 s, as long as the laying of one bomber's own marks. So the hanging itself is cheap; the
   wait was for the pool (this is read off the logs' times, not seen in a trace). The painter's loops had the background's priority already, but went 64 rows a piece, and the engine puts such pieces together into
   batches: one held its thread for 0.5 s and more. The opening's black, which lifts once frames come quick, waited on the same.
   **The painter in small strokes** (`Battle/AirBands.h`): two rows of paint a piece, 32 of shadow, each a batch of its own
   (`EParallelForFlags::Unbalanced`); the smaller copies of each picture the same way (`CampaignTextures::MakeLevels`, bAside), which
   were one thread's 0.4 s. The take-off's field (item 127) too.
   **And more than twice as fast** (`Battle/AirLand.cpp`'s `Memo`): what neighbouring points share is kept, not worked out anew (a
   noise's corners, the seeds round a cell, a field's lie, its strips), and what cannot show at a point is not asked for. Bremen's three
   pictures on 4 threads off the Mac: 10.96 s before, 4.4 to 4.9 now; the longest stroke 614 ms before, 14 now. On the live raid of
   23 December the ground came 2.3 s after the black had lifted: it should be there with it now.
   **A bomber's own marks two at a time, the nearest first** (`HullOwnBegin`, `HullOwnAtOnce`): all two dozen of a box were
   asked in one frame and filled the pool. They are ready no later, for their meshes are made one every four frames as before.
   Not a byte of any picture changes. air_ground's test holds that: 16 paintings of Bremen to b519bae2's painter (without the rims of
   item 127, which that item had left failing), four with their rims to 54767a26's, and 256 rows whole, by 32 and by 2.
   Look for on the Mac: "Air battle ground: ... painted aside in ..." well under its old 8 to 9 s; no frame over 200 ms in the three
   seconds after "24 close-up shapes made" (the timing eye jumps into the box 2.0 s into the flyover, `-TheaterAirTimeEye`; in a
   played raid it comes when the player goes to the formation); and "the opening held ..." no longer than before. Not timed on a Mac yet.
132. **The SM.79 has a cabin** (release 2, 24 December 2026; no row, no switch, no engine call: `Tools/sm79_cabin.py`, her model
   file, her pack and her sheets). Brian, 23 December: "make sure all the planes have the same level of detail and glass
   cockpits"; hers was the one that did not. The modeller laid her hump, her pilots' cabin and her roof as three bodies
   through one another, and the roof came out on top: sheet metal where her windscreen and side windows are, slivers of
   glass standing out of it, and a dorsal gun out of a closed hump with nobody behind it. The tool cuts away all of her above the
   shoulder from the wing's leading edge to behind the hump, near shape and far, and lays one skin there by the same three-view
   the modeller measured: a framed windscreen with a middle post, two side windows and two rear windows a side, the open step
   at the hump's end, and behind the glass a panel, a wheel before each pilot with his arms to it, a floor and a bulkhead.
   Her dorsal gunner is her second pilot's shape stood in his opening, his hands at a gun that now has a breech. Near
   90,621 triangles (86,974 before), far 9,344 (11,028).
   With it: her pack and three sheets painted again (a changed sheet needs `TC_REBUILD=M_AirHull`; json and pack go together,
   or the game refuses the pack), her row in `AirTurretLaws.h` for the gun over the cabin, which clears the wider roof at 20 to
   25 degrees down where it was 22.5 to 30, and her pin in air_planes_fine_test. `men_inside.py` knows her gunner stands in
   the open by rights, `planes_fine.py` her three crew. `tools/plane-skins/shot.py` drew every number twice as high as the
   game does (`PaintedNumerals`: the mark's radius is its whole height), which had looked like a fault of the Wellington and
   the Lancaster and was none.
   Tests: planes_fine, glass, turret, gunners, skins, looks, wreck, bombs, perf, unit colours, box apart, shots, engine out.
   Look for: the sky seen through her cabin from abeam, two pilots, a gunner behind the hump. Known: a hair line on the left of
   her deck ahead of the windscreen, where the new skin laps the old.
133. **A painted aircraft's wing falls in the paint it flew in, with its airscrews** (release 2, 24 December 2026; inside the row
   `flyRealWreck`, no new row, switch or asset). Item 125 painted the 29 types; item 128 cut their pieces out of the model
   file's plain shape. So near the eye a wing changed its paint in the frame it parted: soft-edged camouflage for sharp, no
   wear, no plate edges, and an engine with no airscrew on it.
   **The cut** (`AirWreck::TakeHull`, `TakeInk`): out of the pack she is drawn by, each point keeping its place on her sheet, and
   out of what is laid over her, so that a star that the tear runs through is torn with the skin under it. What is new (her
   frames, bars, the insides of her plates) reads the sheet's one white square (`Hull.White`) in its own colour. The burnt edge
   is laid over the sheet's colour, so it is a lighter black there than on a plain one. One mesh with a section an ink (`ByInk`).
   **Its ink** (`WreckPaint`): the four she wears herself, with her own share of dirt, not copies. Only a piece first told of
   within 350 m through the lens, cut from her first level within 24 m and from her second farther out; the new B-17's scraps
   always from her second, her first is 259,000 triangles. One shot down before her marks are laid falls without them, and the
   log says so.
   **Airscrews** (`AirWreck::Screw`, `AirParts::StoppedScrew`): a part takes those whose hubs are on it, standing still, each
   stopped at another angle: the same blades her near disc shows when an engine is out. On what is left of her they are discs
   that turn, as before.
   What is laid on her skin (`FLaying::Ink`, `Far`) is now kept while the row is on, where it was let go once its mesh was made.
   Off, all of that as before; and the plain types' cuts are the same to the byte (40 of 40 compared, built with clang++), but
   for the airscrews on them.
   Tests: air_wreck_test (now over 16,000 checks) cuts all 29 painted types and the new B-17 with a mark on each wing: every
   point on a sheet, her skin where it was on it, marks and airscrews on the right part and no other, all of it in its four
   inks. `AirBattleWreck.inl` was built against a stand-in for the engine with g++ and clang++ and run on packs: 13 to 63 ms a
   cut on a thread. Not built by Unreal yet.
   Look for on the Mac: "wreckage cut from the aircraft: ... in her painted sheets" with its times (a mesh well under 5 ms); a
   Lancaster's or a Heinkel's wing falling near the eye in the same green and brown as the rest of her, her cross or roundel on
   it, its airscrew still.
134. **The Zero's number is on her fin** (release 2, 24 December 2026; her model file's own list of marks, nothing else: no row, no
   new pack, no asset). It stood on her rear fuselage behind the tailplane's root: 4 parts in 10 of it hidden from straight
   abeam and nearly all from a little above, in the plain paint as in the new. It is now where hers were worn, the middle of
   the fin ahead of the rudder's hinge, as high as before. Looked at the same way, from abeam and 20 degrees up, down, ahead
   and behind, no other painted type hides any of its number from abeam.
   `build_plane.py` takes a third figure in a type's `code` for a number on the fin, its height.
   With it: air_hull_test's own-side check (K11) had laid a number's place at twice its size (a number's radius is its whole
   height), and keeps the old place too, for the ledge beside it. `shot.py` draws a number in the type's own ink.
   Look for: a black number on a grey Zero's fin, both sides, whole; white on a green one.
135. **Paint laid straight in** (release 2, 24 December 2026; `Battle/AirHullPack.h`, one line in `AirHull.cpp`: no row, no asset).
   A marking was set down at the skin nearest to each of its points. Beside a raised rib that is the rib's edge, so a line of
   skin about a centimetre wide stayed bare along each: a Wellington's number was crossed by a dozen of them (1,794 of 1,948
   square centimetres laid; now 1,946). Each point now goes straight in from where the marking stands off her (`Straight`),
   and the nearest skin still says which side of her it is on. One way for each whole coat (`WaysOf`): with each triangle's own,
   two neighbours set their shared edge down in two places and a hairline of the coat below showed along a star's spokes.
   `CoatsUnder` is as it was, its search for the coats made a function of its own (`CoatsOf`).
   Tests: air_hull_test K11 now asks 98.5 in a hundred of every marking on its own side (it was 93; the least is 99.0), and
   the new B-17's star has no point of a wrong coat.
   Look for: a Wellington's number and roundel from the side, close: whole, with no fine slanting lines through them.
136. **The nearest bombers are the detailed ones, and their letters are there first** (release 2, 24 December 2026; inside the rows
   "flyB17New" and "flyPlaneSkins": no new row, no asset). Two faults, both read from the Mac's night of 24 December.
   A battle kept 24 close-up shapes of the B-17, a bound from when each had one of her own, 31 to 37 MB. It went to the first 24
   to come near and to no other: in 10 of the night's 18 raids it was used up, two seconds into the flyover in a raid of 48, and
   the other half of the box stayed on the plain far shape however near the eye came, unless it rode one. The new B-17 and every
   painted type of the finer eight draw their type's own meshes, so the bound is now on how many are near at once (24, as many
   as were ever drawn before) and goes to the nearest: `Battle/AirNearest.h`, `NearRoomFor` before each frame's aircraft. Another
   takes a place only where she is nearer than 0.85 of its distance, so two as far as each other never change places. At most
   six have theirs hung in one frame (all 24 in one took 19 ms). A type with its rows off, or whose meshes could not be made,
   keeps the old count.
   What each B-17 wears of her own (item 120's letters, number and panels) was asked for once she was near, 100 to 150 ms on a
   thread, so a cut to her showed her bare for half a second. `HullAhead` now asks for every bomber of the raid while she is
   still far off, one at a time and only while none near is waiting, once the opening's own painting is done (the country's and
   the take-off field's): some 7 s for a raid of 48. At most 64, about 1.8 MB each. The log says when all are laid.
   Tests: air_nearest_test, new (33 checks): the eye flown along a box of 48 meets no plain bomber within 90 m (by the old
   count, 2,869 pictures of one). Not built by Unreal yet, not on the Mac.
   Look for: in a raid of 48, the bombers beside the one you ride all with guns, glass and rivets, also after many presses of
   AIRCRAFT >; a cut to a B-17 with her letters on her from its first frame. "-TheaterAirB17FineNear=48" doubles the room, if
   the Mac has the time to spare; the frames after a cut into the box are the ones to time.
   **And item 206, near by how near she looks** (25 December 2026; a repair, no row, no asset). In the Mac's look back at Bremen
   one of two B-17s beside each other had an empty white triangle on her fin and airscrews that stood still: 320 m off, she
   was on her far shape, which has the triangle but not her group's letter. The shot's lens is 34 degrees and narrows to 18,
   so she looked as near as one at 190 m does through the battle's own 55. `AirNearest::Seen` now counts the lens: a B-17 or a
   painted bomber is drawn close to from 300 m times what the lens enlarges, at most twice as far (`LensMost`), and still only
   the nearest two dozen at once. Through the battle's own lens, or a wider one, nothing changes; nor for fighters, which are
   small at that distance. `-TheaterAirNoNearLens` turns it off for a run; the log says "a bomber drawn close to by how near she
   looks through a long lens". Tests: air_nearest_test N7. Not built by Unreal yet, not on the Mac. Look for: the look back
   and the parachute shot, every B-17 as big as your thumb with the letter in her triangle and turning airscrews.
137. **The Wildcat's number stands clear of her star** (release 2, 24 December 2026; two model files' lists of marks, nothing else).
   It stood ahead of the star, 23 cm into its white bar. It is now behind it, on the rear fuselage, tilted as the skin is there.
   The Mustang's moves 5 cm aft: a number of two figures touched her star's edge. Measured on all 41 files that carry a number:
   none is nearer its star, cross or roundel than 4 cm.
   Tests: air_looks_test L4c. Look for: a whole white number between the Wildcat's star and her tail, both sides.
138. **Every painted aircraft has a number of her own** (release 2, 24 December 2026; Brian, 23 December: "i want the
   individuality of each bomber to be shown"; inside the row "flyPlaneSkins": no new row, no pack, no sheet, no asset). Item 120
   gave each new B-17 her letters. Every other type of a battle wore one number: its marks are painted once for all of it.
   `FMiniatureMesh::Numbers` notes where a model's number stands, `SkinPaint` leaves it out of the type's marks, and each
   aircraft has her own laid in that place, in that ink, by `AirHullKinds::NumberFor` her key: 1 to 99, no two alike in any 99
   that follow one another. It goes through the B-17's own queue (`HullOwns`, item 136): ahead of need, one at a time after the
   opening's painting, at most 128 ahead, and a mesh every four frames. 20 to 80 ms on a thread each, 800 to 7,200 triangles.
   A part of her that falls with her fuselage or tail on it, and what is left of her, wear it too; those cuts are hers alone.
   A far shape (from 300 m) and its copies keep the type's number: nobody can read it there.
   The log's line of item 136 ends "Painted aircraft: each one's own number laid: N of them, M before."
   Tests: air_hull_test K10, air_wreck_test. Run against a stand-in for the engine over all 29 types: the number lies where the
   type's did, to the last point, and is there on the first frame near. Not built by Unreal yet, not on the Mac.
   Look for: two or three Spitfires, Mustangs or Lancasters side by side, each with a different number, also right after a cut.
139. **The target lies in the sun** (release 2, 24 December 2026; inside the row "flyBombBreak": no new row, no asset). The Mac's
   night of 24 December: Bremen under the clouds near black at half past twelve. The break in the deck lets the eye see the
   city, but the light that comes through it falls down-sun, 6 km off under Bremen's 13 degree sun, so the city itself lay in
   the deck's shade with a sixth of the sun. `AirSky::OpenTarget` lets all of it through to the target out to 4.5 km from the
   aim, faded into the deck's shade over 3.5 km more, as `HomeSun` does for the take-off's field; it is laid with the deck's
   shade (`LayDeckShade`) and again when the field's own gap is opened. Only a land target with a break has it: ships under
   a deck (`bShips`) are as they were.
   The log: "the target under its break in the clouds gets 1.00 of the sun".
   Tests: air_bomb_eye_test, on Bremen's and the Lancasters' raids, at a sun 13, 30 and 60 degrees up: over 0.98 of the sun
   on every burst in the picture and within 4 km of the aim, the deck's own shade from 9 km out, nothing darker anywhere.
   Look for: the city's streets, river and fields to be told apart in the bomb run and after the bombs have struck.
140. **Bombs no longer stand on the city in square bars** (release 2, 24 December 2026; `far.bombs` in
   `Content/Effects/battle-fx.json`, `FarPart` in the effects kit, one call in the air battle: no row, no asset). A bomber's
   nine to twelve bombs strike some 13 m apart, and each laid the same cloud 60 m across, so a stick was one even bar with
   straight sides and square ends, and white. Now no two clouds are alike (`loose` on a part: its width, its place, its tint,
   its climb), and one to three smaller ones roll out of each in its first two seconds. `ground_light.town` 0.45: brick dust
   and soot, not flour. Only a part that stands for one bomb; a part drawn out along a row (the land battles') is as it was.
   What a bomb strikes: the flight core knows only the open sea, so a bomb in the Weser threw up earth and left a crater in
   the water. `AAirBattle::BombGround` asks the painted country (`Painter::What`, about a microsecond) and gives the kit
   "town", "woods", "water" or "earth" (`AirLand::BurstsOn`); a stage's ground is earth as before.
   To leave the look out: take the `loose` and `ground_light` keys out; every bomb then lays the pieces it laid.
   Tests: `Tools/fx_air_ends` (the bombs), air_field_test (the grounds).
   Look for: a ragged gray cloud over the city that grows and drifts, white columns where a stick crosses the river.
141. **A smoke trail's end** (release 2, 24 December 2026; the effects kit, and `game.trail_fray` in battle-fx.json: no row, no
   asset). The Mac's black slab behind a bomber, its square cut and the ruled edges at Oahu and behind the Lancaster were four
   faults of `TheaterFxCore`:
   - when a crew puts a fire out, or smoke catches fire, the trail goes on as another kind and the kit forgot which of its
     long lengths hung behind it: every old short piece came back to stand in for its length, so the whole trail turned twice
     as dark, in square steps. Each run of a trail now keeps the count of its own (`RunGone`, `NewRun`, `Bit::Run`);
   - the first piece of the new kind started where the aircraft was, a gap of up to 190 m behind her from far off. It now
     reaches back to the last piece of the old, and shows, pales and comes up by both ends' own clocks;
   - a trail's last length ended square. It now thins toward its last piece and is slowly eaten back (`trail_fray`: over 1 s of
     flight, 1.5 s after the end; over 4 s of it, 6 s after): fire put out, aircraft gone, or a place given up to another trail.
     Smoke handed from one kit to the other as she falls through the cloud's base does not fray (`TrailStop(Id, true)`);
   - where a strip's side bows out more than its neighbour, its two fans were laid back over themselves, a dark ruled line
     along the trail. A point drawn in past the line from the strip's middle to its next corner is now held on that line.
   To leave the fray out: take `trail_fray` out. The other three have no key: they are faults.
   Tests: `Tools/fx_air_ends`, new: 18 checks, 13 of which the kit fails as it was. A fire put out 2.5 km off: the largest step
   along the trail 0.4 pixels, before 10.6; the fold's 0.2, before 62.9. `Tools/battle_fire/golden-film-off.txt` is made again.
   Look for: a bomber whose crew puts out an engine: the black trail stays, turns white at the engine and thins away.
   **And item 203, the same smoke at the clouds' base** (25 December 2026; a repair, no row, no asset). In the Mac's pictures of
   that night trails still ended in a square cut in mid-air, or had a clean gap with two square ends (Midway). Over the clouds'
   base one effects kit draws and under it another; an aircraft that fell past it (510 m up at Midway, 26 of them in that one
   battle) was stopped in the first and started anew in the second. The long lengths that outlive the young smoke ended at the last
   of them, up to 100 m short of the place, and the new ones began past it, so six seconds later there was the gap.
   - Handed over now (`TrailTake`, `AAirBattle::HandTrail`): the kit it leaves closes its smoke with the next piece that falls
     due, and the kit it comes to reaches back to that very piece, as wide, dark and old. It has to be a piece that falls due by
     itself: one laid just for this, a metre past the last, left a notch.
   - What it left behind hears how it goes on (`TrailTell`): cut shorter as the fall gathers speed, and frayed with it at its end.
   - A trail stopped and lit again in one moment (an aircraft that smokes begins to fall) goes on; before, it left a gap too.
   - A stopped trail's filmed pieces thin with its strip; before, a loose tuft of them hung past its end.
   Off: -TheaterAirOldTrailEnds (the clouds' base as before; the last two are faults of the kit and have no switch). The log
   says it once a battle: "a trail of smoke passes the clouds' base".
   Tests: `Tools/fx_air_ends`, 34 checks and the scene's side: no gap and no step where it passed, for fire, smoke and streak.
   Look for: Midway, aircraft falling to the sea: each black trail one line from where she was hit to where she is, thinning away
   at its old end. Wrong: a gap about 500 m up, a square end, a darker band where it passed.
142. **Wheeler Field under the American take-off** (release 2, 24 December 2026; inside the row "flyHomeField": no new row, no
   asset). The Mac's night of 24 December, Oahu: the Warhawks took off over bare golden hills. Items 121 and 127 lay a field only
   over a country the painter painted; a stage's land is a mesh, a point every 150 m, made to be seen from the raid's height.
   `Battle/AirStageLand` paints that same land from close to, for that shot alone, by the stage's own colours: where it is
   green, sugar cane and pineapple in plots with rows and red dirt lanes; where it is red earth, fields newly planted; where
   dark, forest; wooded gulches between them, plantation camps, the town of Wahiawa and the reservoir where the map has them.
   Toward the last picture's edge it runs out into the stage's own colours. The pictures lie on the land's own triangles
   (`Under`) and all that stands there is lifted onto the slope (`Drape`), so nothing hangs in the air or sinks.
   - The squadron takes off along the stage's own runway (`Flyover::SetStrips`: 70 degrees by the compass at Wheeler), no
     longer straight at the harbour; so the shot looks north-east over the field to the mountains, not into the low sun.
   - `Site.bUntouched`: the field as it stood that morning, no hangar burnt, no craters, no flak posts, fourteen Warhawks
     wing to wing in two rows on the apron, two in pens and four taxiing out; palms along the huts.
   - The stage's bare gray strip there is left out while the field shows (`ShowRunwayBy`): each runway of a stage is a mesh of
     its own now (`AirGround::TakePaint`), eleven faces to three on Midway, fifteen to seven on Oahu.
   - No field where the land is too steep or at the water's edge (Ford Island, Haleiwa): the shot is as it was.
   It is asked for as the flyover begins, 9.5 s before its shot, for there is no ground of the battle's own to wait for.
   The log: "the take-off's field, USA: ... faces in ... pieces, ... laid ... s before its shot", or why there is none.
   Tests: air_field_test, over the Oahu stage itself (`Tools/air_show/stage_ground.h` reads and paints a stage as the scene does).
   Look for: the first picture of the third shot: a runway under them, hangars and rows of parked fighters to the left, green
   and red fields beyond, no gray slab across the grass, no edge where the painted ground ends; the glide away clean.
143. **The take-off's shot waits for its field** (release 2, 24 December 2026; inside the row "flyHomeField": no new row, no asset).
   In one of the Mac's runs of 24 December Bremen's third shot came without its airfield. A field over a painted country can be
   asked for only once the battle's own ground is laid; that run's ground was late, the field was asked for 2.4 s before its shot,
   and a field still being made as its shot begins is left out whole. Item 131's faster painter makes that rare (both together 7 s
   on four cloud threads, 9.5 s are there), but a warm Mac may still be late.
   - `Flyover::Clock`: while the field is being painted or laid (`HomeMaking`), the opening's clock stands 1 ms before the cut to
     the third shot, `FieldWait` = 3 s of real time at most, and goes on with the very frame that has the field whole. Only that
     clock stands: the eye rests where the second shot ends anyway, and the bombers, flak and clouds of the picture go on.
   - A field made in time, a stage without one, an opening without a scramble, the row off: the clock is as it was.
   - Later than 3 s: left out whole as before.
   The log: "the take-off's shot waited ... s for its field", or, left out, how long it had waited.
   Tests: air_field_test, on all eight recordings with a scramble: no wait; 1.2 s late is 1.2 s of wait with the eye at rest; never
   made is 3 s, also at a picture a second.
144. **The dark film look in the air** (release 2, 24 December 2026; row "flyFilmLook", "The dark film look in the air", OFF
   by Brian's pick of 24 December, "Keep today's look"; `-TheaterAirFilmLook` / `-TheaterAirNoFilmLook`). His words of 23 December: "gritty and dark not
   pristine", "like a 3d movie production". What the Mac's pictures of 24 December measure: half of a raid's picture over Bremen
   lies above 204 to 221 of 255; the silver Mustang's side is 226 to 240, white paint; Oahu's Zero 235 on a paint of 143. The
   battles' grade leaves the light as it comes (0 stops) at a contrast of 1.42; the land battles were taken half a stop down on
   22 November, the air never was.
   `Battle/AirFilmLook.h`, laid over the grade as the eye is made (`AAirBattle::FilmLook`): over land 1.05 stops down at a
   contrast of 1.30 and the darks (light up to 0.28) given 1.75 times their light back, so only what is bright comes down.
   A pale sky of 221 comes to 164, a cloud's lit top of 245 to 217 (more between the two than before), 24 (the city under its
   deck, smoke, a hull's shaded side) to 18. At sea and over an island, darker already, about half of that. By night nothing.
   A plain stop down was tried first: it took the city under its deck and the sea near the eye down to 12.
   `Tools/air_film/film_lens.py` writes out the grade and the engine's film curve, takes a picture of the Mac's back to its
   light and develops it with other numbers, so a lens can be judged on the Mac's own pictures before anything is built:
   `film_lens.py picture.jpg out.jpg --new "stops=-0.8 contrast=1.2"` (over land add `--old "red=1 blue=1"`). `--check` holds
   the two lenses to the above, reading the header. The words over a picture darken with it there; in the game they do not.
   Numbers to try on the Mac: `-TheaterAirFilm=stops,contrast,darkgain,darkmost,darks,middles,brights,red,blue`, empty = its own.
   Cost: none, the same step with other numbers. The log: "the dark film look is on (over land): ...", or that night leaves it out.
   Look for: Bremen by day, from above and riding a Mustang: a steel sky, clouds with shape, metal that is grey; a B-17's
   letters and star still read; the city under the deck no darker than hard to see; flames still bright. Wrong: a murky
   picture, enemies lost against the sky, the menus darker.
145. **The city burns after the bombs, and one last look back at it** (release 2, 24 December 2026; Brian, that day: "realistic
   like I'm watching a World War II movie"; the new row "flyCityBurns", on by Brian's pick
   of 24 December, off again if it looks wrong or slows battles on the Mac; no new asset, no material).
   In the Mac's pictures of 24 December Bremen's bombs burst, their dust drifted off, and the city stood as it had before.
   - Which bombs light a fire (`Battle/AirCityFire`): only a bomb that lands among houses and works, now and then one in a wood
     (`AirLand::BurstsOn`, item 140); never on water or a field. The chance is saved up from bomb to bomb, so a raid lights
     about as many every time (Bremen's 24 bombers 6 or 7, a raid of hundreds of bombs 16, the most); no two within 130 m; each
     catches 0.6 to 5 s after its bomb, 55 to 130 m across.
   - What one looks like: the effects kit's oil fire of a new kind, "city" (`oil_fires.city` in battle-fx.json), in the ground's
     own kit, so clouds pass over it. New keys, each 0 = as before for every other kind: `take_s` and `take_from` (it takes hold:
     small at first, whole after 20 s), `flame_beyond_m` (its flames and low smoke drawn past the scene's 4 km: without it nothing of
     them shows from the bombers' height), `flame_over` and `flame_glow` (the flames through the foot of their own smoke). Its
     smoke stands some 800 m high as the raid leaves, well over a kilometre at the end, leaning down the wind, paler and thinner aloft.
   - The look back (`Battle/AirLookBack`): once a battle, 55 s after the first fire was lit (25 s when the fight has wound down),
     the strategy camera is taken for seven real seconds: ahead of the raid's foremost bombers and a little above them, back past
     one of them at the burning target, through a lens that closes in slowly. Of the bombers in front it goes with the one that
     has the most others in the picture round her (Bremen 3 or 4 together, a raid of forty 6 to 8). Never over the bomb run's own shots, a cut's black, the close
     view, a ridden aircraft or a question; never with his hand on the camera in the last 6 s; none where fewer than two fires burn
     or a deck lies between. A pick, a drag or the wheel ends it for good. The clock keeps the player's pace through it, and the
     top line says "THE TARGET BURNS BEHIND THEM".
   - The scene's side: AirBattleCity.cpp; the shot is laid by `BombEyeAim`, as the bomb run's eye is.
   Off (-TheaterAirNoCityBurns): the scene as it was. On for a run: -TheaterAirCityBurns. The log says each fire and the look
   back's beginning and end.
   Its flames and smoke are the sea battles' filmed ones since item 151.
   With the dark film look (item 144) flames and lit smoke come out about a stop darker; the smoke is laid a grey to stand it.
   Tests: air_city_burn_test, every recorded raid played as the scene plays it (seven burn; Midway's, Oahu's and the two short ones do
   not), at most 1,650 of the kit's 3,000 pieces.
   Look for: at Bremen, from the bomb run's eye, small flames among the streets as the dust goes, then columns leaning one way; the look
   back with one B-17 large and low in the picture, others behind her, and the smoke beyond; no hard square of smoke, no flame floating over a roof line.
146. **The camera keeps to the fight** (release 2, 24 December 2026; Brian, that day: "easy and fun yet realistic like I'm
   watching a World War II movie"; the new row "flyHoldFight", a repair with a switch; no asset, no material).
   In the Mac's pictures of 24 December (Bremen, Midway, Oahu) the strategy camera, with nothing chosen, looked at cloud with one
   to three specks in it, the bombers and those after them somewhere else. It went with the thickest crowd of all who fight, and
   as the fighters strewed over kilometres it left the bombers for them.
   - What it holds now (`Battle/AirHold`): one formation (its aircraft within 15 spans of one of them) or one fighter and those within
     260 m, whichever is worth the most: a formation counts its aircraft, twice the enemy's fighters at it, more while it has its
     bombs, more if it is his own; a fighter counts the company it has, the enemy's above its own. It keeps to that until it is
     gone, or something else has been half as good again for 4 s, never within 12 s of the last change nor within 6 s of his hand on
     the camera. Farther than 900 m off is a cut, told to the renderer (log: "the camera goes over to group ...").
   - How near: three in four of what is held fit in 72% of the picture (three in five homeward); no nearer than an aircraft of 130
     pixels at 1920, no farther than the old framing. His own zoom, turn and tilt multiply that as before.
   - A squadron he follows (a click, or the end of a ride) stays his: of a scattered fighter squadron the one with company is
     looked at, changed at most every 30 s. Several squadrons in his hand and none followed: as it was.
   - The scene's side: AirBattleHold.cpp, asked in `AimEye`'s strategy camera; the easing is `AirDesk::Overview`'s (its Step takes the
     distance to stand at).
   Measured over twelve recorded battles at x1, before and now: all but empty 0 to 25% of the time, now 0 to 1%; nothing larger than
   60 pixels up to 72%, now up to 14%; the largest aircraft 53 to 110 pixels in the middle case, now 80 to 146; and the eye goes evenly (the
   uneven part of its step in the 99th of 100 frames 0.7 to 29 px, now 0.4 to 5.4). No cut in eight battles, one to seven in the rest.
   Off (-TheaterAirNoHoldFight): the camera as it was. On for a run: -TheaterAirHoldFight.
   Mended after the Mac's first look at Bremen, that afternoon: once the bombs, and again once the look back, was over the camera took two far
   fighters for exactly 12 s before it went back to the bombers. A fight now has at least five aircraft about the fighter looked at
   (`FightLeast`); fewer are a duel and count no more than `Duel`. His own bombers homeward and left alone count more than that
   (`Homeward`), a duel is left after 4 s for something better, not 12, and a shot of the game's own that is over gives back the
   formation it was taken from. And on the way home the picture drew out after two or three wounded bombers that fell behind until
   all seven were small: nine in ten had to fit, now three in five (`FitsHomeward`), and three in four on the way in (`Fits`).
   Not in it: the dives and torpedo runs on ships (item 149).
   Tests: air_hold_test, every recorded battle played with both cameras side by side, the law on made-up skies, and the source.
   Look for: at Bremen, from the opening to the end, a formation whose engines can be counted; at Midway the bombers, not cloud;
   no sweep across empty sky; with a squadron followed, its pilot in his fight.
147. **A group's letter in the middle of its triangle** (release 2, 24 December 2026; a repair, no row). Brian: "The C on the
   bomber isn't centered". The letters are laid in her file's frame, her nose at +X; the white shape is laid by
   CampaignMiniatures.cpp on points whose X and Y run the other way, and the triangle's foot was moved along X there with the
   sign of the file. So on her fin the triangle stood 0.24 m ahead of its letter, and on her wing it pointed aft with the letter
   on its apex. The squares are the same both ways round and were right. The cloud test laid its own triangle in the file's
   frame, so it saw nothing.
   Now `AirHullOwn::GroupShape` is the one place that knows the shape, in the file's frame; the game turns her mark into it and
   each point back, and the test lays the same. A letter's strokes are also cut off at its own box where they ran more than
   2 cm past it: the points of an M, an N, a V and a W reached up to 15 cm lower than any other letter.
   Tests: air_hull_test, every letter A to Z on both sides of her fin and on her wing, on a square and on a triangle: at most
   9 mm to one side, at least 10 cm of white all round it.
   Look for, on the Mac: Bremen with the 303rd: C in the middle of the triangle on her fin; on her starboard wing, from above,
   a triangle that points ahead with the C upright in it. It moves a mark only: no pack, sheet or TC_REBUILD.
148. **Ships are struck as the bombs land** (release 2, 24 December 2026; the new row "flyShipStruck", a repair with a switch; no
   asset, no material). The battle counts a dive strike's hits in the moment its bombers come over the ships, and the show held each
   for a fixed 30 air s. A dive from 4,400 m takes 35 to 50 air s to its bomb, one from 7,100 m up to 80. So at Midway, at x1, Haruna
   blew up 13 real seconds before the first bomb was let go, over an American fleet of 1944 a minute and a half; the bombs then
   came down round ships nothing had been wrong with.
   - What the battle has stays the battle's: which ships are hit, how often, and how each ends. Only when, and by which bomb.
   - The divers go at the ships that are hit first (`Show::DiveMarks`), two at each at least where there are enough, the later
     ones shared between those and the nearest others. One whose ship lies too far off for a dive flies on level until she is
     under her (`DiveRunInMost`, 45 air s at most).
   - Each aims off for the way her bomb falls behind her line of sight, at the place it is to come down (`DiveAim`): on the deck if
     it carries a hit, else in the sea 14 to 54 m clear of her side and of every other hull. No bomb is moved more than 24 m
     from where it would have fallen. The first bomb at a ship misses where others are still to come.
   - The hit, and the end that goes with it, comes in the frame its bomb lands (`ShowBlow`); on a deck there is no column of water.
     One no drawn bomb is left to carry (its diver shot down, more hits than divers) comes 2 air s after the last, once the
     strike's first bomb is down; none waits past 150 air s.
   - Torpedoes keep their fixed wait (14 air s): it agrees with what is drawn.
   - **Level bombers too** (26 December 2026). Their hits had kept a fixed wait of 26 air s, and the sticks fell where they fell: over
     21 strikes flown from saved wars a ship blew up 12 to 19 air s before a box's first bomb was down, 3 to 5 km from the
     nearest, and not one of 58 hits had a bomb near her. Now a box's sticks are laid as they fall, in the pattern they have,
     across the ship it is after (`AimLevel`, `LayOnFleet`): the largest it hits within 900 m of where they would come down, else its
     quarry, else the nearest; where it hits others, a bomber or two lay theirs on each (1,500 m at the most). The bomb nearest her
     carries the hit, the rest fall in the sea clear of every hull. A hit that no stick of its own box can reach goes to another
     box's that falls nearest that ship (`HandBlow`). All 58 now come in the frame of their bomb.
   - The rules' side of it (src/battle/air/ships.ts, sim.ts; every win figure as before, to the ship): a fleet at sea steams closed up,
     as fleets under air attack did (it lay spread over 13 km); each level box goes for the best ship in its own lane; and a hit goes to
     the ship of the class drawn that lies nearest where that box's bombs come down.
   - **Torpedoes one ship after another** (`SpaceTorpedoes`): a strike that struck several had them all in one frame, so
     five ships of a carrier fleet went up at once. Now 3 air s apart, those that end first, the larger of two first, the last
     no more than 12 after the first, so that the film (item 149) can go from each to the next; a second one on the same ship half a second after her last.
   Measured at x1, the first bomb let go and the hits, in real seconds: Midway 462, then 477, 505 and 568 (before: 449, all three); Oahu
   871, then 889 to 915 (before: 858, all); an Italian fleet of 1941 535 and 584 (449); an American one of 1944 693 and 702 (616).
   Off (-TheaterAirNoShipStruck): the show as it was, to the byte. On for a run: -TheaterAirShipStruck. The log: "Ships are struck as
   the bombs land" as the battle opens.
   Not in it: along the deck the stage's burst stands where its own draw puts it (`AAirStage::Hit`), up to 100 m from the bomb.
   (26 December 2026, a repair without a row: a crew sent to dive flies out of it like a dive bomber whatever she is built as,
   Show::Fit: five g, 300 m, 90 degrees. British carrier dive bombers of 1941 on, Swordfish and Barracuda, kept a level
   bomber's two g and went 1,400 to 1,900 m under the sea before they came up; now they level off at about 335 m.)
   Tests: air_ship_struck_test, over the recorded sea battles as the scene plays them, the row off and on, with more hits than
   bombers and with none; the level bombers' over data/strikes/level-fleet.json (a Pacific fleet of 1943, no torpedo or dive bomber).
   Look for: at Midway, bombs falling, the first a tall splash beside Kaga, then a burst on her deck as the next comes down; Tone and Haruna the
   same. Wrong: a ship that blows up with no bomb over her, or a splash through a deck.
149. **The attacks on ships, filmed** (release 2, 24 December 2026; Brian, that day: "realistic like I'm watching a World War II
   movie"; the new row "flyShipFilm", on by Brian's pick of that day, on his card's terms; it needs "flyShipStruck", item 148; no asset, no
   material).
   The two moments a raid on a fleet is for were never seen: the strategy camera holds the formations (item 146), so the torpedo
   planes went in and the bombs came down out of the picture.
   - The torpedo run, once a battle, in one take (`Battle/AirShipFilm`): behind the torpedo plane that passes nearest the ship that is
     struck, never lower than 12 m over the sea, past her at that ship, from 3 air s before the drop until the torpedo has gone
     home; the eye lets her go before she would not fit the picture, and loses its way in a second.
   - The dive, twice at the most, the second only for a ship's end: behind a dive bomber whose bomb will strike, down past her at
     the ship, from 4.6 air s before she lets go to 1.4 after; then a cut to an eye low over the sea off the ship's side, on the side
     the sun lights, which looks up a little and goes slowly round her as the bomb comes down; held 5 real s after she is struck, 7.5
     where that ends her.
   - **A ship alone, as she is struck** (26 December 2026; `TryStrike`): the takes above ride along with one torpedo plane and two dive
     bombers a battle, and every other ship was struck, burned and sank out of the picture or 8 to 22 % of its width (the film critic:
     "Dive bombers hit a cruiser", seven seconds with neither to be seen). Now, 0.7 to 2.2 air s before the next ship is struck,
     a cut to the low eye off her side, which holds her for 3 real s after, 4.5 where that ends her; four a battle at the most, the
     worthiest first (a big ship's end, an end, a hit), a second between two. She fills 38 to 51 % of the picture as she is hit. The bomb run's eye
     lends it the picture while its bombs fall (`BombEye::Lends`, `Lend`) and has it back after, with a cut; where none are left
     falling, that shot is over.
   - As the bomb run's eye: only for the strategy camera, never over another shot, with his hand off the camera for 6 s, no cloud
     between. A pick, a drag or the wheel ends it, and none is taken again that battle. The clock keeps the player's pace. The top
     line says "THE TORPEDO PLANES GO IN", "THE DIVE BOMBERS GO DOWN" and "THE BOMBS COME DOWN".
   - The torpedoes' tracks (`AirTorpedoTracks`; the kit's trail "torpedo_track"): a white line on the sea that shows 12 air s before
     the hit and reaches her side in the moment she is struck; two more pass ahead of her bow and astern. A trail's new key
     `windage` 0 keeps it on the water where the wind takes smoke; without the key every trail drifts as before. With the row on
     the stage's torpedo column goes up on the side the track came from (`ShipStruckSide`).
   - The scene's side: AirBattleShipFilm.cpp; the shot is laid by `BombEyeAim`.
   At Midway at x1 three takes of 23 to 37 real s. Off (-TheaterAirNoShipFilm): the camera as it was, no tracks. On for a run:
   -TheaterAirShipFilm (with -TheaterAirShipStruck). The log says each take, behind what, on which ship.
   Tests: air_ship_film_test, every recorded battle as the scene plays it; Tools/battle_fire for the `windage` key.
   Look for: at Midway and Oahu at x1, a Devastator or a Kate low over the sea with the ship beyond her, a white track running in, the
   column at the ship's side; the nose-down view past a Dauntless, then the ship from the sea and the bomb on her deck. Wrong: the
   eye in the sea or in an aircraft, a ship that is not struck, a jerk where the eye goes from the aircraft to the ship.
150. **A vapour trail near the eye** (release 2, 24 December 2026; `cut_near`, `turn_deg` and `turn_within_m` in battle-fx.json's
   `air_vapour`: no row, no asset). The Mac over Bremen: a fighter's white trail passing close to the camera was one flat white sheet
   over a third of the screen. A strip of a trail fades near the eye by how far its two ENDS are, and a strip is up to 380 m long:
   where its middle passed the lens its ends were far off, so nothing faded.
   - `cut_near`: a strip that comes near enough to fade is drawn as short lengths along its own bend, 8 m where it is nearest and
     twice as long at each step away, each end fading by its own distance. A crossed trail 5 to 25 m off covered 0.44 to 0.49 of the
     picture; now 0.10 to 0.11. 72 bombers and 24 fighters take at most 112 lengths. Where nothing is near the frame is the same to the byte.
   - `turn_deg` 12: an aircraft that turns within 4 km of the eye lays its next strip as its way has come round by that much, so a
     fighter's circle is a curve. In a 4 g turn two strips met at 62 degrees.
   To leave them out: set `cut_near` and `turn_deg` to 0.
   Tests: `Tools/fx_air_ten` part I, 22 checks.
   Look for: escorts crossing over the bombers at Bremen: thin white trails that go by like mist, round where they turn, no white sheet, no sharp corner.
151. **The sea's filmed fire on the ground and on ships** (release 2, 24 December 2026; the new row "flyGroundFire", on by Brian's
   pick of that day for the new fire and smoke in air battles, on the card's terms; it needs M_SeaFire, which the sea battles have
   built already: no new asset, no TC_REBUILD).
   The Mac over Bremen: from the bombers the burning city's drawn flames read as orange confetti; at Midway a carrier ablaze carried five
   small flames, all alike, in a row, under a soft brown smear. Item 145's fires, the ships' and the burning oil's are laid in the
   ground's own effects kit, which kept the old fire when the aircraft got theirs ("airfire").
   - `GroundFx->SetFilm(true)` once the kit has begun: standing flames and rolling smoke from the sea battles' sheet. The kit for the
     aircraft keeps `OfferFilmFires`; the two never meet in one kit.
   - The city: its flames are drawn as far off as `flame_beyond_m` says and in front of the foot of their own smoke;
     `film_every_s` 0.9, for a filmed piece has an edge and at the drawn smoke's 1.6 s the column broke into balls; `film_ink` 1.2.
   - A ship ablaze (`oil_fires.ablaze`): `film_ink` 0.7, black well up; her five deck fires 0.45 to 1.0 of her beam, no two alike. (Replaced
     the same day by item 152's one fire along all of her.)
   Without the film nothing reads the new keys. 5 to 16 fires take 760 to 2,280 of the kit's 3,000 pieces at the battle's end, 290 to 820
   while the bombs' dust still hangs; a carrier ablaze 460, before 650.
   Off (-TheaterAirNoGroundFire), or without M_SeaFire: every frame as before. On for a run: -TheaterAirGroundFire. The log: "filmed fire on
   the ground and on ships: on", then the kit's "fires and their smoke from the filmed sheet (M_SeaFire)".
   Tests: air_city_burn_test (the film, and every recorded raid with it), Tools/battle_fire, Tools/sea_fire.
   Look for: Bremen from the bomb run's end to the look back, low broken lines of flame at the foot of black columns that lean and join;
   Midway's carriers under one black column with fires along the deck. Wrong: a flat black hole with no shape in it, flames floating
   beside their smoke, separate balls of smoke, or fewer pictures a second than with -TheaterAirNoGroundFire.
152. **A burning carrier like a film's, and the finer ships under the bombers** (release 2, 24 December 2026; Brian, on a test drawing of
   item 151's carrier: "The carrier burning looks really bad", "Make it look great", "Make this the new go forward standard on all
   graphicw"; the fire is part of the row "flyGroundFire", the ships are the new row "flyFineShips", on; M_SeaFire, and M_ShipSteel built
   again for its ink: TC_REBUILD=M_ShipSteel).
   What was wrong: the air battles still drew the older, plain ships (only the fleet action asked for the finer ones), and a ship lost to
   fire had five round fires in a row under one thin stalk of smoke that stood there whole from the first frame.
   - **One fire along her** (the effects kit's `ShipFire` and the row `oil_fires.wall`; `AAirStage::BurnWhole`): fourteen heads along
     the deck in place of one, their puffs by turns, so the smoke is one wall leaning down the wind; flames along the deck and, where
     the deck stands 12 m or more over the sea (a flight deck), out of her sides as well; two lamps along her on the eye's side for the hull
     and the sea; the smoke's underside lit where flames are under it. The keys from `line` on are the row's own (TheaterFxCore.h, OilRow).
     It grows from the hits that lit it, about 75 m high after 5 s and 450 m after 90.
   - **Explosions along her** (`AAirStage::Explosions`): a carrier has eleven, nine of them in the first half minute or so and the last at 75 s,
     balls of petrol and bomb bursts by turns, no two together at one place; another ship has the first four. Then no more.
   - **The finer ships** (`SetFineShips`, as the fleet action has them; `ShipFineCore::NameForNamed`): Akagi, Kaga, Soryu, Hiryu and
     Arizona are drawn as themselves; another named ship as one of her kind within 5% of her length and 12% of her beam (Tone and Chikuma,
     the Oahu cruisers, the old battleships as Arizona); one with none of her size (Haruna, Kirishima, Utah, Cassin, Downes, Shaw,
     Narwhal) keeps the older model fitted to her. Bombs and torpedoes leave holes and soot, and her fire burns her deck black along its length and
     from side to side (`ShipScarCore::BurntOf`, a mark of its own kind in the ink: soot alone left a pale flight deck spotted like a coat
     of camouflage; the sea battles' marks are the same to the byte).
     Clean paint, as Brian picked for the sea.
   - **Where it meets the deck** (`line_foot`): from above a flame's foot comes round toward the eye, for its picture has the straight foot of
     a fire seen from its side; and the smoke hangs over her deck and is never cut by it.
   The fleet action never asks for either: its ships burn as they did (`SetWholeFires` is the air battle's alone), and the kit's older
   fires, drawn and filmed, are the same to the byte.
   At most 322 pieces a carrier, 1,260 for four at once, of the kit's 3,000.
   Off: the ships -TheaterAirNoFineShips; the fire goes with -TheaterAirNoGroundFire. On for a run: -TheaterAirFineShips. The log: "the sea
   battles' finer ships: on", then a line for each ship and what she is drawn as.
   Tests: air_city_burn_test ("a ship ablaze from end to end", and the scene's side), Tools/ship_fine (the names), Tools/battle_fire, Tools/sea_fire.
   Look for: at Midway, Akagi with her downturned funnel, and after the dive bombers fire along her deck and out of her sides, balls of flame one
   after another, black smoke off all her length, her side and the sea lit orange, her deck black. Wrong: flames hanging beside her
   or over the sea, separate stalks of smoke, a ship that floats or sits too deep, a deck fire inside the hull, a jerk as a ship comes near
   (her nearest form being read), or fewer pictures a second than with -TheaterAirNoFineShips.
   **And item 208, decks that are wood again** (25 December 2026; a repair, no row, no asset). In the Mac's pictures of Midway Kaga's flight deck was one flat cream sheet from bow to stern, no line on it, the red on it salmon.
   The models' wood is as pale as the sea battles' softer light wants it; the air battles' lens is set for dark aircraft on a bright sky, and there a deck in the noon sun lay past where the film goes flat (worked back with
   Tools/air_film/film_lens.py: 254, 236, 187 of 255 drawn, 249, 233, 194 measured). Now each ship read for an air battle by day has her deck's paint ("planks", "flight") brought down to weathered wood, about 204, 167, 116 on the screen,
   and the red, the white and the lines at half their light, so that they stand clear on it (`ShipFineCore::Paints::ForTheAir`, asked for by `AAirStage::PaintDecksForTheAir`). It is still clean paint, as the owner picked: no grain, no
   dirt. Blue and grey decks, the hulls, the guns and all of the sea battles' ships are untouched, and so are the older models. Cost: none, a ship's paints are changed once as she is read. TC_REBUILD: nothing.
   Off: -TheaterAirPaleDecks. The log: "ships' decks are weathered wood in the sun". Tests: Tools/ship_fine (every ship's decks: under the limit, still wood, the lines twice as bright, no other paint touched, never asked for at sea).
   Picture 48 in /mnt/project-files/air-raid-looks-1224/, drawn in the cloud with that lens. Look for: at Midway, from above, a tan deck with white lines and red and white stripes at the stern. Wrong: orange or chocolate decks, or men and
   aircraft on it hard to see. Not seen on the Mac yet.
   **And item 209, a flag on every ship** (25 December 2026; a repair, no row, no asset). The sea battles' ships fly their nations' flags; the air battles' flew none, since only the sea battle asked its stage for them. Now by day the air
   battle asks too (`AAirStage::SetFlags`), and each warship and merchant has the same cloth at the same place on her mast or staff (Battle/SeaFlags), torn a little more by each hit; a submarine flies none, and by night they are down. They
   blow the way the ships' smoke drifts, 6 m/s of wind [EST]; a ship at sea makes way by her wake while she herself stands still (item 196), so her way is told to her flag from there and it streams aft. The sea battles keep their own wind,
   and their flags are as they were. Cost: some 90 points a ship laid again each frame while one is wide enough to be a point of the picture; from a raid's height none is, and nothing is laid or drawn (which the sea battles gain too).
   TC_REBUILD: nothing (M_Flag is there). Off: -TheaterAirNoShipFlags. The log: "a flag on every ship", then "the flag "JAP" on 9 ships" and the like. Tests: Tools/sea_flags (asked for by day only, before the ships are laid; the smoke's
   wind; a flag streams aft with the wind ahead, abeam and astern). Picture 49 in /mnt/project-files/air-raid-looks-1224/, drawn in the cloud. Look for: low over a carrier, her flag at the mast behind the island, moving, streaming aft.
   Wrong: a flag in the air beside its mast, one that streams forward, or one that stays behind when a ship goes down. Not seen on the Mac yet.
153. **A quarter of the town on fire, house to house** (release 2, 24 December 2026; Brian of the burning carrier: "Make it look great",
   "Make this the new go forward standard on all graphicw"; no row of its own: it is item 145's city, flyCityBurns, with item 151's filmed
   fire, flyGroundFire. With flyGroundFire off the city burns as item 145 has it).
   What was wrong: six round camp fires, each under its own stalk of smoke, on houses that stayed whole; from the bombardier's eye
   straight above, small orange candles on pale dust (the Mac's pictures of 24 December).
   - **What burns** (`Battle/AirCityBlaze`): a fire starts where its bomb struck and goes from house to house, quickly along a row and
     slowly over a street, farther down the wind, never on water. Half of it burns within 2.5 s, for the bombs opened those houses, all of
     it by 38 s. Two that meet are one wider fire: all of a raid's share one map of what is burnt. The near ground picture is
     painted under them twice a second, each fire's box alone: a house glows in the way of embers and then stands black and roofless.
   - **How many, how big** (`AirCityFire::Tune::Blocks`): 130 to 280 m across, twelve at most, closer together than item 145's, lit
     within two seconds of the bombs; over Bremen eight fires and about 18 hectares.
   - **Its flames** (the effects kit's `BlockFire` and the row `oil_fires.block`): on the houses the map says burn, up to 36 a fire, each
     as the fire reaches it. `house_flame` shows only the lower part of a flame's picture, for the upper is a smoke of its own and a
     street of them read as a row of torches. `house_glow_young` lights the bombs' dust from inside for the first half minute. All
     the smoke is one: half of it short and black over the roofs, the rest a pall that pales as it climbs.
   - **The look back** (item 145): from 5.9 km off, a lens that pushes in from 34 to 18 degrees, so the fire fills a good third of the
     picture with a B-17 beside it. Still seven real seconds (3.5 air seconds in the log).
   - **When the kit is full** (a night raid of 700 bombs): fires, and all that gives light, now go in before the bombs' far dust.
     Before, the dust took all 3,000 pieces and the nearest flames were dropped. A picture that is not full is the same.
   At most about 1,250 pieces over Bremen by themselves, 2,200 for the most a raid can light, of the kit's 3,000. Catching a fire costs one frame 3 to 9 ms
   (a cloud machine), painting all of them about 0.1 ms twice a second, and the picture's boxes are sent.
   Off: -TheaterAirNoGroundFire (item 145's fires), -TheaterAirNoCityBurns (none). The log is item 145's.
   Tests: air_city_burn_test ("fires that go from house to house", then every recorded raid, then the scene's side), Tools/battle_fire,
   Tools/sea_fire (the kit's other fires, the same to the byte).
   Look for: the dust orange from inside before the bombardier's view ends; in the look back one burning quarter by the river under one
   leaning pall, black at its foot. Wrong: a black or glowing square on the ground, soot on the river, flames standing off the burnt
   houses, single torches with stalks, a jerk as the bombs land (the fires being caught), or a smooth orange fog over it.
154. **The target seen close: one house at a time** (release 2, 24 December 2026; the row flySharpTown, ON for Brian's "Make this the new
   go forward standard on all graphicw", on the terms of the card for the burning city: only if it looks right and battles stay smooth on the
   MacBook Air, else off and Brian is told).
   What was wrong: under the bomb sight and in the look back the city was one painted point for every 8 m, a blur (the Mac's pictures of
   24 December show it too), so item 153's fires read as many small flames of one size sprinkled on a map, the houses' shells could
   not be made out, and flames filmed from the side lay on the roofs like stickers.
   - **The picture** (`Battle/AirBattleTown`, `AirLand::TownFrame`): the 4 km round the aim painted once more at 2 m a point by the same
     painter, laid 0.6 m over the country's near sheet on that sheet's own cells. Asked for once the country lies and the
     take-off's field is done with; painted on the pool's threads at the background's priority (5 s of one cloud core in all). If a fire
     already burns by then it is left out, and the log says so. Bombs that fell meanwhile leave their holes on it as it is laid.
   - **What the painter draws only finer than 4 m a point** (`AirLand.cpp`, `CloseUp`): an old town's crooked plots, roofs with their two slopes,
     yards with their wings. Two old faults show at that size and are mended there: churches that stood in the river, and the
     moat's ponds where it crosses it. At 8 m and coarser every picture is the same to the byte (Tools/air_ground).
   - **What burns** (`Battle/AirCityHouses`): item 153's way from house to house (now shared, `AirCitySpread.h`), but each house is its own:
     the fire breaks through its roof and the rooms glow, great blocks brightest and up to four minutes long, the small ones between a
     quarter to one and a half; the streets stay dark. Then walls round black rooms, some grey with ash. Outside the great blocks it passes by one house in ten. No
     water burns. A fire that could reach past the picture's edge burns on the near picture as before.
   - **Its light** (`M_AirTown`, new in Tools/build_content.py): the picture's fourth byte says how hot a point glows, and the material
     shines it `Fire` times (tc.Battle.TownFire, 2.5). Without the material the houses burn unlit, and the log says that.
   - **Its flames** (`oil_fires.block`): a few great ones on the hottest blocks, many small ones between. `house_above` 0.15: to an eye
     straight above, a flame filmed from the side fades to a trace and the glow in the houses is the fire.
   - **The bombs' dust and spray** (`far.bombs`): `ground_lingers.town` 0.35, for the dust hung pale before the fires for two
     minutes; `ground_light.water` 0.42 and looser spouts, for a stick of bombs in the river was a row of white balls. These two hold
     with the row off as well, and Midway's bombs in the sea seen from far above have the looser, greyer spouts too.
   Costs: 21 MB kept for its points and 22 MB on the chip; catching a fire 3 to 5 ms in its one frame, painting one 0.3 ms twice a second (a
   cloud machine). The kit's pieces are as item 153's.
   Off: -TheaterAirNoSharpTown (the ground as item 153 has it). On for a run: -TheaterAirSharpTown. The log: "the target seen close
   (flySharpTown): 4.1 km square at 2 m a point, painted aside in ... s, laid ... s after it was asked for".
   TC_REBUILD: nothing the first time (M_AirTown is made when missing); TC_REBUILD=M_AirTown after a change to it.
   Tests: air_city_burn_test ("the target seen close: one house at a time", every recorded raid, the scene's side), Tools/fx_air_ends (the
   dust and the river), Tools/air_ground, Tools/battle_fire and Tools/sea_fire (the same to the byte), graph_pin.py.
   Look for: roofs and yards sharp under the bomb sight; rows of houses glowing with dark streets between them, bright through the
   smoke; in the look back glowing blocks by the river, black shells beside them. Wrong: a sharp square with an edge where the coarse town
   begins, the ground flickering as the eye moves (the two sheets fighting), a jerk in the flyover as it is laid, burning houses that are
   white or plain orange paint (turn tc.Battle.TownFire down or up), black squares, or fewer pictures a second than without it.
   **And item 204, no more orange bricks** (25 December 2026; a repair, no row, no asset). In the Mac's pictures of Bremen the burning
   blocks were flat grids of orange brick with no flame over them, under soft orange balls. Three causes. The beams of a burning roof were
   painted as every third texel (6 m): even stripes, brick courses from the air; the fire now lies in uneven heaps, a dull red round
   them, black between, and its walls stand dark against it. The flames faded from a look 33 degrees down on, so the camera that rides down
   with the bombs saw them half gone: oil_fires.block.house_above_from 0.8 (53 degrees) keeps them whole there, and 8 great and 20 small
   ones stand over a fire for 5 and 12 (house_wide_m, line_tall, house_flame go with it). And the light over a young fire
   (house_glow_young) lay in front of the smoke as a disc: half as strong now, wider, over every second house.
   "-TheaterAirOldBlocks" paints and seats them as before; the flames' own numbers go back with
   "-TheaterFxSet=oil_fires.block.house_above_from=0.55,oil_fires.block.house_glow_young.0=0.26". The log says "burning houses glow in
   heaps". Test: air_city_burn_test ("the glow has no rows in it", "and stand whole to a camera that looks down at them aslant"). A crashed
   aircraft's fire and the ships' keep theirs. Not seen on the Mac yet.
155. **The words wait for the bombs** (release 2, 24 December 2026; a mend of item 148's row flyShipStruck, ON; no row of its own).
   What was wrong: at Midway the line at the top said "sunk: 3" and gave the staff's odds for a won battle while the torpedoes were still in
   the water (the Mac's film of 24 December). The battle counts all that a raid's bombs will do in the moment they are let go, and the
   screen told it 58 to 65 real seconds before the picture did: a film with its ending read out first.
   - **What has landed** (`AirShow::Show::Landed`, told to `AirDesk::Desk` each frame): the share of the raid's bombs that are down, with
     about a stick still to come for each bomber on her run with her doors open; which ships have been seen struck, and which seen to sink.
   - **What the words do with it**: ships hit and sunk are counted as they are seen; what the bombs count for, who is ahead, and the staff's
     chance go up with them, on a town with the bombs that land. Until then the line says "The attack on the ships is going in", or "The
     bombs are falling" over a town. A railway cut or a works wrecked is told once half the bombs are down, and its smoke rises then.
   - **What stays the battle's own**: the odds in the question "Hand the raid to the staff?", since the player decides by them; and at
     the battle's end every number is the battle's, whatever has been drawn.
   Off: flyShipStruck off, or -TheaterAirNoShipStruck: every word as before, to the byte.
   Tests: air_ship_struck_test ("the words wait for the bombs", on Midway, Oahu, Bremen and the fleets), Tools/air_screen/hud_words.sh.
   Look for: at Midway the line at the top counts a carrier only as she is hit in the picture, one after another. Wrong: "sunk" before a hit is
   seen, a count that stands still after the last carrier is hit, or numbers on the closing screen other than the battle's report.
156. **An aircraft blowing up, and a fire put out, in filmed smoke** (release 2, 24 December 2026; with the filmed fires, row airfire, ON;
   no row of its own). The owner of the burning carrier's first picture: "Make this the new go forward standard on all graphics".
   What was wrong, on the Mac's films of 24 December: the instant a bomber blew up she was "a stack of brown bubbles", since the torn
   fireball's clumps have one colour each and a hard edge; and where an engine's fire went out, the extinguisher's white strip lay as a
   solid band from the wing to past her tail.
   - **The blast** (`TheaterFxCore`'s `FilmBlast`, in place of `TornFireball`): 22 to 39 billows of the sea fire's filmed smoke, each one
     billow for its whole life. Born white-hot and thrown out from the middle, its skin goes through orange and red to black within about a
     second while the fire still shows in its folds, and then it is the black smoke that hangs, thinning over half a minute. A thick middle
     and four to six arms of smaller and smaller billows, so she tears and is never a ball. The burning pieces, sparks and lamp are as they were.
     The trick, for whoever wants it elsewhere: a filmed smoke piece's own colour may be brighter than white and its under-glow (Films()'
     sixth number) may pass 1, so smoke can be alight without a new material. `air_debris.explode.film_s` (0.4) is how long the
     fire lasts, `film_hot` (1) how bright; neither is written in the recipe.
   - **The fire put out** (`air_trails.doused` and `.streak`: `film_colour`, `film_alpha`, `film_over_s`, `film_long`): the same torn billows as the fire's,
     going from its black to a dirty grey within a second and on into the dead engine's thin smoke, one trail without a seam. Nothing white.
     Every engine that is out trails this streak now, near the eye; far off it is the soft strip it was.
   Off: tc.Battle.AirFire 0, or the row airfire: both as before, to the byte. TC_REBUILD: nothing.
   Tests: Tools/battle_fire ("blows up": white-hot at once, black in three seconds, one to three spans across, gone in fifteen to forty
   seconds, no two alike; "a fire put out": nothing paler than a mid grey, no gap, no step in its shade), Tools/fx_air_ends, fx_air_ten,
   fx_lamps, sea_fire, convoy_looks. Pictures: 16 and 17 in /mnt/project-files/air-raid-looks-1224/.
   Look for: over Bremen or Midway a flash, a ragged orange burst with black arms, a black cloud left behind the formation. Wrong: brown
   or cream balls with an edge, a square or a cut edge in the fireball, a white strip behind a dead engine, fewer pictures a second with
   several going up at once.
157. **The note under the pointer goes away** (release 2, 24 December 2026; row flyClearHud, ON). What was wrong: "303rd Bomb Group ...
   Click to watch it" stood over the picture for as long as the mouse lay still. Now what the pointer rests on says what it is after a fifth
   of a second, stays twice as long as it takes to read (4 to 12 s), fades, and comes again when the mouse moves; a click ends it at once. A
   squadron that flies under a mouse lying still says nothing. (`AirHudWords::HintShown`, `SAirBattleScreen::PaintHint`; it goes by the
   clock on the wall, so it goes while the battle is paused too.)
   Tests: Tools/air_screen/hud_words.sh. Look for: rest the mouse on a card, and in about ten seconds the note is gone.
158. **Staying with a ship** (release 2, 24 December 2026; the row flyLockOn, ON, which until now took aircraft only). What was wrong: the best
   thing in a raid on ships is a carrier burning, and there was no way to look at her. The filmed attack (item 149) lets her go after some seconds,
   and the strategy camera hangs kilometres off. Now a click on a ship takes the eye down to her.
   - **The click** (`AAirBattle::ShipUnder`, `AirShipStay::ShipAt`): a squadron's mark and an aircraft are taken first; then the ship whose
     line from bow to stern lies nearest the pointer, 9 pixels off at most where she is small. A pointer that rests on her says "Akagi, aircraft
     carrier, hit. Click to stay with her." LOCK ON (J) pressed while an attack is filmed from off a ship's side stays with that ship.
   - **The way down** (`AAirBattle::AimShip`, the eye of `Battle/FreeEye` with settings of its own, `AirShipStay::Boom`): 5 s at the longest and no
     faster turn than 82 degrees a second; it goes over the sea toward her and not down to the water and up again. From one ship to the next in
     up to 6 s, or one cut where she is far across the fleet.
   - **The first look** (`AirShipStay::ViewOf`): 1.6 of her lengths off and 13 degrees down on her, her side to the eye, never down
     wind of her in her own smoke, rather her sunlit side, and from 34 degrees where another ship lies alongside.
   - **Then it is his**: a drag turns the eye all round her, the wheel draws it in to 40 m or out to 12 km. It keeps out of her hull and her
     masts (12 m at the nearest) and off the sea (7 m). A click on the sky or Esc lets go, and the eye glides back.
   - **The words**: a plate at the top right, "STAYING WITH: Akagi · aircraft carrier · hit", and her name on the water before her. "Hit" and
     "lost" come as they are seen in the picture (item 155), so a player who watches her sees the word change with the hit. The plate goes
     under the raid's two lines at the top where the two would meet, for an aircraft's too.
   Off: the row flyLockOn, or -TheaterAirNoShipStay (aircraft only, as before). The log: "the camera stays with ship ...".
   TC_REBUILD: nothing.
   Tests: air_ship_stay_test (every ship of four fleets, from the strategy camera's heights; the scene's side), air_camera_test,
   Tools/air_screen/run.sh ... ship=<id> over=<id> (the plate and the note, drawn).
   Look for: at Midway after the first hits, rest the pointer on a burning carrier, click, and be beside her in about four seconds
   with her whole length in the picture and her smoke going away from the eye; drag round her. Wrong: the eye in the smoke, in the water
   or through her side, a click on the open sea that takes a ship, a click on a ship that does nothing, or a jerk as the eye arrives.
159. **The breaking waves** (release 2, 24 December 2026; Battle/AirCaps.h, `AAirStage::AirWaves`). What was wrong: on the Mac's films of
   Midway the open sea was strewn with torn paper. M_StageSea's whitecaps were made to be seen from high over Pearl Harbor; from a few
   hundred metres each stood as a flat white chip, all of about one size, two hundredths of the water under them, and past a kilometre and a
   half the sea was empty, with an edge between. Now, for an air battle's sea only:
   - the whitecaps' picture is read once smaller and once larger, so a few great breakers lie among many small ones;
   - each is torn into foam with holes in it by the sea battles' own lace (`AAirStage::TearCaps`, Battle/SeaFoamInk.inl; the row seafoam
     need not be on, and its state changes nothing here);
   - a crest goes dull more slowly and leaves grey foam twice as long; under a hundredth of the water is foam;
   - they turn into faint specks bit by bit between 500 m and 3.3 km, so the gusts can be read on the water from the strategy camera.
   Pearl Harbor, Midway's set piece and the sea battles keep theirs. Off: -TheaterAirOldCaps.
   **TC_REBUILD=M_StageSea**: a sea made before 24 December cannot tear them; then they are of many sizes and fewer, but whole. The log
   says which: "Stage: the breaking waves of many sizes ..., torn into foam" or "whole: M_StageSea was made before it could".
   Tests: air_caps_test (the material's own sums over 300 m of sea: a third as many great white places, twice as many small ones; the
   names of its numbers against Tools/build_content.py). Picture: 18 in /mnt/project-files/air-raid-looks-1224/, tool beside it.
   (Low over the sea the torn ones still stood as scraps of paper on the Mac: item 178 has them now.)
   Look for: at Midway, low over the fleet, small broken crests of many sizes with a large one here and there; from high up, faint
   flecks thinning out toward the haze. Wrong: white rectangles, an empty sea beyond some distance, flecks that glitter or crawl as the
   camera moves, or fewer pictures a second over open sea than with -TheaterAirOldCaps.
160. **Columns of water** (release 2, 24 December 2026; with the sea battles' row splashfilm and the ground's filmed fire, flyGroundFire).
   What was wrong, on the Mac's Midway of 24 December: a torpedo's column was white splinters above and a black clump below, two halves badly
   joined. Now everything that falls into the sea of an air battle throws up the sea battles' own column, a simulated burst of drops from
   launch to mist (`TheaterFx::Battle::FilmColumn`, M_SeaFilm, Tools/sea_splash):
   - a torpedo in a ship's side sea_torpedo, a bomb of 500 kg and more sea_heavy11, a lighter one sea_bomb250, a 5-inch shell fired into the
     sea before torpedo planes sea_light, an aircraft by its span sea_medium or sea_light (`SeaSplashRows::InTheAir`). An aircraft put down
     on the water under control, and a scrap of one, keep the few metres of spray they had;
   - they are seen from where the bombers are: battle-fx-air-splash.json lies over the sea battles' two overlays and says how far
     (a size's `spout.beyond_m`, 6 to 12 km), since the ground's kit draws nothing else past 4 km. So a filmed bomb in the water has no far form beside it.
   Off: -TheaterAirOldSplash, or the row splashfilm: every column as before. The log: "torpedoes, bombs and aircraft in the sea throw up ...".
   TC_REBUILD: nothing of its own; M_SeaFilm is made with the sea battles' row, and without it a line in the log says the columns are painted.
   Tests: air_struck_test, Tools/sea_splash. Picture: 19 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway a tall white column that climbs past the flight deck in about two seconds, dark only at its foot, falls back as
   mist and leaves a ring of foam. Wrong: splinters, a square edge, a column that blinks out as the camera draws off, or white scraps left in the air.
161. **A ship's fire runs along her** (release 2, 24 December 2026; with the filmed fires, flyGroundFire, and the burning ships of item 152).
   What was wrong, on the same films: from one still to the next, a second, the whole after half of the carrier stood in flame at its full
   height and ended in a straight upright edge, since her fire was lit as one already six seconds old. Now:
   - it breaks out where she was last struck (`FShipLooks::StruckAt`: her looks' last burst, column or fire on her), or, with no blow
     known, at a place of her own;
   - it runs from there to both ends of the part of her that burns in 3.5 s, gathering way as it goes, with a ragged front, each stretch
     growing up over 3 s after the front has passed; toward both ends it burns less than half as high (oil_fires.wall: `run_s`,
     `run_grow_s`, `run_ragged_s`, `run_ends`; `TheaterFx::Battle::ShipFire`'s last argument, From);
   - her petrol and her bombs go up just behind that front, toward her bow and her stern by turns (`ShipFireRun::Edge`), and nothing of
     her deck is burnt black before the fire has come to it.
   Effects/ShipFireRun.h has the front's place by the second, for the kit and the scene alike.
   Off: -TheaterShipFireAtOnce. TC_REBUILD: nothing. Tests: air_struck_test (no flame and no smoke where the front has not come, all of it by
   4.4 s, no jump from one frame to the next). Picture: 20.
   Look for: at Midway the hit, a ball of fire, and flames running both ways along the deck from there, her aircraft going up as it
   reaches them; four or five seconds until all of her burns, lower at the ends. Wrong: the whole deck alight at once, flames that stand apart from
   where she was hit, a straight end, or a black deck before the flames.
162. **Bombs on a deck, and burning petrol** (release 2, 24 December 2026; with the ground's filmed fire, flyGroundFire). What was
   wrong: a bomb that hit a ship was drawn as a shell on a tank's armour, some sparks and one grey puff three metres wide, nothing at all from where an air
   battle is watched; and the fuel that goes up on a deck was a flat yellow flower with an edge. Now, from the filmed smoke:
   - **the bomb** (`DeckBurst`, a size's `deck`: across_m, fire_s, climb_m, scraps ...): a white-hot ball that tears open, rolls through
     orange into its own black smoke within about a second and climbs, thinning over a quarter of a minute; burning scraps arc out of it.
     A 500 kg bomb's is about 30 m wide, a 250 kg one's 20, a 6-inch shell's 11;
   - **the petrol** (`FuelBall`, `fuel_ball.filmed`): the same, rounder and blacker, by its own width.
   battle-fx-air-struck.json lies over the ground kit's recipe alone, so land and sea battles keep theirs. For the sea battles it needs the
   same overlay on their kit, no code.
   Off: -TheaterAirOldBursts. The log: "bombs on a ship's deck and burning petrol from the filmed smoke". TC_REBUILD: nothing.
   Tests: air_struck_test (fire first, smoke after, so wide and so high, 23 to 56 pieces; as it was without the overlay, to the byte), fx_lamps, battle_fire. Picture: 21.
   Look for: each hit on a carrier's deck seen from a kilometre off as a flash and a ball of fire that turns black. Wrong: a ball with an edge, a
   cream or brown bubble, a cut edge at the deck, or fewer pictures a second as several go up.
163. **The bombs ridden down** (release 2, 24 December 2026; with "The camera watches the bomb run", flyBombEye, and for the bursts with the
   ground's filmed fire, flyGroundFire). What was wrong, on the Mac's Bremen of 24 December: once the bombs were gone the camera hung 4 km up and
   looked at a dark map for over a minute; of 108 bombs the first fifteen were drawn as they struck, as one pale smudge with chalk white scraps in
   the river; and it left as the first houses caught. Now, for a level raid on a town:
   - **the ride** (`AirDesk::BombEye`, Ride...): the eye goes down beside the lead's own stick, 12 m from the nearest bomb and a little over
     it, where each is seen from the side and up to seven hang in one picture; it draws off low over the town, never under 1,100 m, so
     that every burst falls inside the picture, and stays while the target burns (`Stays`, `Burning`); over ships it goes down with the
     stick that strikes the ship that matters most, not the lead's, and looks at her (26 December 2026);
   - **the clock** runs on by itself while there is only the fall to see, up to three times the player's pace, and is back at his own before
     the first bomb strikes (`Quicken`; the clock's words: THE BOMBS FALL, THE TARGET BURNS). Release to the last burst: 45 s, was 74;
   - **the lens** opens 0.9 of a stop on the way down through the hole over the target, and is as it was when the shot ends (`Iris`);
   - **the bursts** (battle-fx-air-bombs.json, `far.bombs.filmed`, `TheaterFx::Battle::FilmStrike`): every bomb a flash in a column of dark
     dust from the filmed smoke, for ten pieces or so each; all 108 of Bremen's stand at once in at most 1,700 of the kit's 3,000;
   - **the river**: the flight core takes a river for dry land, and the sea's white column glared on a dark town. A bomb there now throws up
     a muddy one (the row `river_bomb`, FAirBattleState::bRiverMud);
   - the first smoke of a burning house is black and grey (oil_fires.block `film_glow` and `film_reach_m` in battle-fx.json; no more
     red-brown bubbles over the dust).
   Off: -TheaterAirOldBombFall (the eye, the clock and the lens), -TheaterAirOldBombDust (the bursts and the mud). TC_REBUILD: nothing.
   The log: "the bombs are ridden down", "a raid's bombs on a town from the filmed smoke", and at the end "the bomb run's eye ends at air ... s:
   ... bursts seen, ... fires alight".
   A trap for later: the bombs of one stick hang one under another and the LOWER lag behind, so from behind the string is seen end on, a bomb 40
   points long on a Mac's window; from beside it is 140.
   Tests: air_bomb_ride_test (seven recorded raids, at one and four times the pace: how near, how large, how many in the picture, how
   fast the eye turns, that every burst is seen, the clock and the lens), air_struck_test. Picture: 22 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen the string of bombs falling away beside you out of the grey under the clouds, the town coming up, flashes marching across it, a
   row of muddy columns in the river, dust, then houses alight and one dark smoke. Wrong: a bomb that fills the picture or passes through the
   camera, the eye inside a cloud, a jump in the light as the shot ends, bursts that come faster than a man could count sticks, or fewer
   pictures a second as they strike than with -TheaterAirOldBombDust.
164. **Clouds from real-looking shapes** (release 2, 24 December 2026; for every air battle). What was wrong, on the Mac's Midway of 24
   December: the cumulus were soap bubbles, smooth round lumps with an edge drawn round each, lilac on their shaded sides, and past 5 km
   small white caps hung in the air over them. Every puff of cloud is cut from one sheet of sixteen shapes, so the sheet was the fault. Now:
   - **the sheet** (Content/Effects/air-clouds-4x4.png, 2,048 dots a side) holds twelve bodies of cloud worked out in the round by
     Tools/film_clouds: piled lumps broken up by billows of five sizes, torn where they dry out, with the sun's light walked through
     them from three sides. Its layout, its four numbers a dot and each shape's mean light are the painted sheet's (AirSky::MakeFragments), so the
     painter, the chip and both materials take it as it is. The four shapes of a closed deck are still the painted ones: made in the
     round they looked like fish scales from above;
   - **the laying** (AirSky::Placing::bFilm): a cloud's far lumps stand on one another and its caps on them, so nothing hangs loose from
     afar; a lump is shaded less by its own cloud, now that each has light and shade of its own; the shaded sides are a plain blue-grey;
   - read and given its smaller copies on the pool, as the painted one was (some 21 MB on the chip, was 5).
   The land and the sea battles still cut theirs from the painted sheet.
   Off: -TheaterAirOldClouds (all of it), or the file taken away. TC_REBUILD: nothing. To make the sheet again: Tools/film_clouds/make.sh.
   The log: "the clouds are cut from the sheet of real-looking clouds (air-clouds-4x4.png), 2048 dots a side".
   Tests: Tools/film_clouds/make.sh check (the layout, the light, one body to a shape, nothing hanging, no black under a clear edge).
   Picture: 23 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway torn, billowing clouds with sunlit tops and flat grey undersides. Wrong: a dark or bright line round a cloud, the same cloud
   seen twice side by side, a green or lilac shade, crawling edges far off, or fewer pictures a second than with -TheaterAirOldClouds.
165. **The painters out of the picture's way** (release 2, 24 December 2026; for every air battle). What was wrong, on the Mac's raids of
   23 and 24 December: the flyover stuck, up to 374 ms at a time, and the ground changed under the eye 1.2 to 1.4 s after the black had
   lifted. Item 131 cut the ground's painting into small strokes; but the thread that begins such a loop keeps to it to its end, and the
   laying of an aircraft type's paint has no strokes at all (0.2 to 6.9 s). One of each took both of the engine's two background threads, and
   the draw thread's own small jobs waited behind them. In ten logs, the first 15 s of the flyover: 11 stands, 5.0 s in all, in the 47 s with
   such a job running; 7, 0.6 s in all, in the 103 s without. (Read off the logs' times, not seen in a trace.) Now:
   - **threads of their own** (`Battle/AirHands.h`, `AirBands::Aside`): the ground, the take-off's field, the target town, the aircraft's
     paint, their own marks, a dead engine's soot and the sheet of cloud shapes are painted on two threads at the lowest priority that
     nobody else's work stands behind. A thread that is free helps with a loop already begun before it takes up a new job, so the ground
     comes first. They end when there is nothing left to paint;
   - **four of them under the black** (`AirBands::Hurry`, from Open to WarmDone), when nothing moves yet: the ground, and the paint of the
     aircraft in the first shots, are meant to be there as it lifts;
   - the game's closing waits for the job at hand and lets go of the rest (`AirBands::GoHome`), as the engine's pool did.
   Not a byte of any picture changes. The clouds' own turns stay in the engine's pool: they are short, and the frame waits for them at a cut.
   Off: -TheaterAirPoolPaint (all of it: in the engine's pool, as before). -TheaterAirHands=N: N threads in place of two (1 to 6).
   TC_REBUILD: nothing. The log: "its ground, towns and aircraft are painted on 2 threads of their own, 4 under the opening's black", and the
   ground's line ends "(on threads of its own)".
   Tests: Tools/air_hands/run.sh (each job and each step of a loop once, never more hands than allowed, no hand waited for, closing, and a
   stand-in for the pool with the opening's jobs in it: a frame's small job waits 501 ms there, 1 to 3 ms with the painters apart; with the
   thread and the address sanitizer too). Tools/air_hands/opening_stands.py reads the game's logs.
   Look for: "the ground: laid" at or below nought in opening_stands.py, was +1.2 to +1.4 s; no stand marked P; the ground whole as the black
   lifts. Wrong: the black held longer than with -TheaterAirPoolPaint, fewer frames a second in the first 15 s, or the bombers in their
   old paint for longer.
166. **A shorter black before the battle** (release 2, 24 December 2026; for every air battle). What was wrong, on the Mac's raids of 24
   December: the first air battle of a run stood 5.1 to 6.5 s behind its black, of which one frame of 4.4 to 4.8 s. In that frame the raid's
   model files were read one after another on the game's thread (0.1 to 0.27 s each, and each twice, once for its far form and once
   for its near one: 1.3 s at Bremen, 1.9 s at Midway), and the new B-17 was cut into the parts she may lose and those filled
   (up to 1.0 s). Now:
   - **the files read at once** (`AAirBattle::ReadModels`, `FMiniatureMesh::ReadTogether`): as the battle opens, on up to four threads of their
     own, each file parsed once for both forms. The names are the groups' and the board's, as WarmShapes goes by them (`FileFor`,
     which ModelFor asks too). The frame that builds a shape takes what is there and waits for what is not; a file nobody
     thought of is read when it is asked for, as before;
   - **the new B-17 cut on a thread** (`AirHull::TearAside`, begun in Open where the row flyTornOff is on), all her pieces filled there too; only
     the engine's own part of each mesh is left for the game's thread, last of all under the black (`HullTearReady`);
   - **no new B-17 made where none flies** (`HullFlies`): Midway's black held 1.1 s for her three meshes and her torn parts. Should one turn up
     that no group and no board named, she is made as she first comes close, as with the opening's black switched off.
   Not a point of any shape changes. Painting the shapes stays on the game's thread: it keeps tables of its own.
   Off: -TheaterAirReadLate (the files as before; the cutting stays on its thread). TC_REBUILD: nothing. The log: "4 aircraft model files read at
   once on other threads while the battle opens", for each "Speed: model Mustang read aside in 190 ms, with others; waited for 0 ms", and
   "cut and filled in 900 ms on a thread, waited for 0 ms, their meshes made in 60 ms" (the numbers here are examples).
   Tests: air_metal_test, air_planes_fine_test and air_hull_test hold the source to it. Run over the three recordings with stand-ins for the engine,
   ReadModels names just the files the Mac's logs of 24 December had read late: four at Bremen, five and one torpedo load at Midway.
   Look for: "made ready under the opening's black ... in N ms" well under the 3,300 to 3,600 of 24 December, "the opening held" under its
   5.1 to 6.5 s, and no "was read late" with an aircraft's name. Wrong: an aircraft that is missing or is a plain stand-in, or a
   longer black than with -TheaterAirReadLate.
167. **The sun on the sea** (release 2, 24 December 2026; Battle/AirShine.h, `AAirStage::AirShine`). What was wrong, on the Mac's Midway of 24
   December: over the diving bombers' shoulders the sun lay on the sea as a patch of hard white lumps some metres across, with dead dark
   water round it, and from a bomber's height as a white disc. M_StageSea's drawn waves lean a sixth as much as a fresh breeze's (mean square
   slope 0.006, against Cox and Munk's 0.041), the water between them was as smooth as glass, and it gave back three times what
   water does. Now, for an air battle's sea only:
   - the drawn chop leans 1.6 times as much and the ripples three times: the patch is wider, made of fine points, and thins out into
     single sparks;
   - the water between them is rougher, and more so the farther off (from 2.5 km on), so that the gleam is soft where the waves are too
     fine to draw; a slick is no longer a mirror;
   - looked at straight down it gives back a fiftieth of the light, as water does.
   Pearl Harbor, Midway's set piece and the sea battles keep theirs. Off: -TheaterAirOldShine. TC_REBUILD: nothing (all of it numbers the
   material has had since November). The log: "Stage: the sun on the sea in fine sparkle".
   Tests: air_shine_test (the water's slopes at five distances against a real sea's; how much of the sun's patch is burnt white; the
   names of its numbers against Tools/build_content.py). Picture: 24 in /mnt/project-files/air-raid-looks-1224/, tool beside it.
   Look for: at Midway, in the dive bombers' shot from above and in any view toward the sun, a silver field of small points, brightest in its
   middle and fading outward, the ships and aircraft dark and easy to see against it. Wrong: white lumps, a milky grey sheet, points that
   crawl or flicker so that the eye tires, or a sea that looks like crumpled foil from low down.
168. **A target on land at noon** (release 2, 24 December 2026; for every raid by day on a target with no stage of its own). What was wrong, on
   the Mac's raid on Bremen of 24 December (2:13 to 2:27 pm), with the break in the clouds and all of the sun let through (item 139):
   - **the city near black at midday** (its old town 32 of 255 under bright cloud). The country is flat sheets, and flat ground gets no more
     of the sun than its height gives: 13 degrees up, a fifth. Now its sheets are lit as if they leaned toward the sun until they get
     four fifths of its light (`Battle/AirGroundLight.h`, `AAirBattle::LandNormal`): the country and its rim, the target seen close and the take-off's
     field alike, so that no edge shows between them. The clouds' shade falls on them as before, a sun over 53 degrees up changes
     nothing, and neither the sky, the clouds, the aircraft nor the exposure is touched. Not by night, and not on Oahu, whose land has slopes of its own.
     By the picture's own numbers Bremen gets 0.82 of the light it is painted for, where it got 0.31; the old town lands near 55 of 255.
   - **balls of cotton over the city**: the scraps of cloud left in the break were two or three round lumps each, and from 5 km off only the
     first was drawn. With the real-looking clouds' sheet (item 164) each is a torn rag of the deck's own make: four thin sheets
     strung along the wind, all of them drawn from any distance. They hang where they did. Without that sheet they are as they were.
   Off: -TheaterAirOldGroundLight (the ground's light); the rags go with item 164's -TheaterAirOldClouds. -TheaterGroundLight=0.6 tries another share.
   TC_REBUILD: nothing. The log: "Air battle ground: the country gets 0.80 of the sun's light, 0.22 lying flat under a sun 13 degrees up".
   Tests: air_noon_ground_test (every sun from 4 to 90 degrees; the rags over 40 skies; the scene's side), air_sky_chip_test (the rags on the graphics
   chip as the painter has them). Picture: 25 in /mnt/project-files/air-raid-looks-1224/.
   Look for: from the bomb sight and in the look back, streets, roofs, river and fields told apart at a glance, still a grey winter's
   day; the fires and the smoke still the brightest and the darkest things in it. Wrong: a town as bright as the clouds, a square of other brightness
   round the target or the take-off's field, hangars that look dark on pale grass, or white balls over the city.
169. **The bomb run over a defended city** (release 2, 25 December 2026; for every raid by day on a target on land). What was wrong, on the Mac's
   Bremen of 24 December: the half minute before the bombs fall was one B-17 alone on an empty sky. The eye stood beside her and looked up past
   her, so that of a box of fifty one or two others were in it; and the battle tells of flak only while no fighters are engaged and
   stops two kilometres short of the target, so that the best defended place in the raid was its quietest.
   - **the guns round the target** (`Battle/AirFlakField.h`, `AirShow::Show::SetFlakField`): once the battle has told of heavy guns at a box of level
     bombers, one to six batteries a box fire salvos of four at it as long as it is in their reach. Every second one lays a barrage a quarter
     of a kilometre to two and a half ahead of it, the others aim, each salvo nearer than the last. No burst harms anyone: what is hit the battle
     decides, as before. None lies within 1.4 spans of an aircraft, 45 m of the eye or 100 m of the ground; 320 hang at most; they have dice of
     their own, so that nothing else in the raid changes. Not over ships (they have their own guns), and not by night.
   - **her box behind her** (`AirDesk::BombEye::SetCrowd`): for each bomber it goes with, the eye takes the stand off her front quarter that shows the most of
     the others behind her, none of them before her or near the eye, and on the side the sun lights (`SetSun`: from the other her olive paint is a black
     shape) unless that costs some six of them. It drifts round her toward her nose while the run lasts.
     Others in the picture on average, before and now: 2.6 and 4.9 (bremen-b17), 5.5 and 7.0 (bremen-b17-typical), 3.0 and 7.7 (bremen-b17-1944),
     2.1 and 3.0 (he111-1940), 6.0 and 6.0 (lancaster-day), 5.0 and 3.9 (leo-1940, whose lit side is the emptier one).
   Off: -TheaterAirOldFlakField, -TheaterAirOldBombRun. The field goes with row flyShipFlak too, whose cheap far bursts it needs. TC_REBUILD: nothing.
   The log: "over a target on land the batteries fire salvos and a barrage", "the bomb run is filmed with the lead's box behind her", and as the run's eye ends "the guns round the
   target have laid 600 bursts, 320 of them hanging at once at most".
   Tests: air_flak_field_test (the batteries alone; five raids and a fleet, each with and without). Picture: 26 in /mnt/project-files/air-raid-looks-1224/.
   Look for: on the run to the target a sky with black bursts before, among and behind the bombers, the older ones grey rags, four to ten
   bombers in the picture, the sun on their sides. Wrong: a burst inside a wing, a wall of smoke that hides the lead, a bomber through the eye, a jump
   of the picture, or fewer pictures a second than the same raid with -TheaterAirOldFlakField.
170. **An anti-aircraft burst seen close** (release 2, 25 December 2026; Content/Effects/battle-fx-air-flakfilm.json, `TheaterFx::Battle::FlakPuff`). What was wrong:
   near the eye a burst was a soft blue-grey blur with no edge. Now it is made of the sea fire's filmed billows: a blink of dark red fire in its heart, black within
   half a second, a hard knot some 20 m across with knobs on it and up to two short legs, longer one way than the others; it boils for a
   second, hangs, swells to twice its size, greys, and is torn to rags along the wind, gone in 25 to 50 s. Light guns' bursts are the same, small and grey.
   Ten pieces near the eye, four beyond 1.2 km over land (2.5 km at sea), two beyond 5 km: these are filmed too, for the raid flies on into them. In the worst view of
   six raids some 1,260 of the kit's 3,000 pieces; over a fleet with its whole wall of fire in the picture 1,060, where the painted ones took 680.
   Only with a filmed fire (row airfire, flyGroundFire): without one, or without the file, every puff is as it was, to the byte. Off: -TheaterAirOldFlakPuffs.
   TC_REBUILD: nothing. New content: the one JSON file.
   Tests: air_flak_field_test, part D. Picture: 26.
   Look for: in any flight through flak, over Bremen and over Midway's ships, small black hard-edged bursts with a red wink as they go off, no two alike.
   Wrong: a grey blur, a brown ball, a burst that glows for longer than a blink, or one that vanishes all at once.
171. **A ship that is struck rocks, and sheds** (release 2, 25 December 2026; the owner, of ships that are hit: "if a boat gets hit shouldnt it rock a bit or a lot?" and
   "i also think debris should come off"). What was wrong: at Midway a carrier took a torpedo as a pier does. The water stood up beside her and she
   never stirred; a bomb on her deck gave fire, smoke and a score of glowing scraps, gone in two seconds.
   - **she rocks** (`Battle/ShipRock.h`, engine-free; `AAirStage::SetRocking`, `Jolt`, `RockShips`): each blow sets her moving by her own weight. A torpedo lifts her side: a fleet carrier lurches
     3.2 degrees away from it in 3.3 s, comes back 2.3 degrees the other way and rolls on, less each time, at her own 15 s; a destroyer 8.4 and 6.3 degrees, at 8 s. Struck
     forward her bow goes up, struck aft it goes down. Every blow shakes her from end to end for some seconds. A bomb on her deck hardly rolls a big ship (0.7 degrees),
     one in the sea close beside her (`NearMiss`) and her own petrol and bombs going up do so a little, her magazine most. In between they ride the swell: a carrier 0.7 degrees
     at most, a destroyer 1.9; none in harbour. It lies on top of the list and trim her flooding gives her, is worked out from the clock alone, and leaves alone every ship that
     somebody steers: the sea battles are as they were. A ship whose move nobody could see (a third of a point of the picture) is not moved.
   - **she sheds** (`TheaterFx::Battle::ShipBits`, Content/Effects/battle-fx-air-shipbits.json, `FShipLooks::Bits`): with each blow rafts of her deck planking up to 10 m long, planks,
     plates and splinters go up over her mast, turn end over end, come down round her for five to ten seconds, a few of them alight and
     trailing smoke, and splash into the sea (out of the filmed water with the row splashfilm). A bomb some 180 to 260 of the kit's 3,000 pieces for a few
     seconds, a torpedo 60, a magazine 550; a whole strike of nine bombs and four torpedoes in six seconds 490 at once. They have dice of their own: every
     other burst is as it was, to the byte.
   Off: -TheaterAirNoShipRock and -TheaterAirNoShipDebris, each by itself. TC_REBUILD: nothing. New content: the one JSON file.
   The log: "Air battle: ships ride the swell, and rock when they are struck" and "Air battle: what strikes a ship tears deck, planks and plates off her".
   Tests: air_ship_rock_test (the motion of a carrier and a destroyer; each blow's pieces, their height, how long they fly; the scene's side). Picture 27 and a clip in
   /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway, as a bomb strikes, torn planking wheeling up through the smoke and falling into the sea beside her; as a torpedo strikes, her whole length leaning slowly
   away and back, her red bottom showing on the high side. Wrong: a ship that jumps from one lie to another, one that rocks like a toy boat, flames that
   stand in the air beside a deck that has rolled from under them, pieces that hang in the sky, or fewer pictures a second than with both switched off.
172. **The target city on streets of its own** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphicw", and "realistic like I'm
   watching a World War II movie"). From the bomb sight and from the formation the town was a sheet of corduroy: within a quarter every street ran the same way, as far
   apart as the next, with one house drawn over and over along it, up to a kilometre without a corner. Now each quarter is cut into streets and
   blocks (Battle/AirTownPlan.h: a net of polygons halved again and again, crooked by a few degrees, each half a block as long and as deep as its kind is) and every
   block is something: closed rows round a yard, rows of small houses with their gardens, houses in gardens of their own, works with saw-toothed halls, chimneys and yards,
   allotments, a square with a church, a school with its playground, a football ground, a green. The old town keeps its crooked lanes. Houses face their own street
   and differ in roof, width and height; behind them lie gardens, sheds and trees (Battle/AirLandTown.inl, a part of AirLand.cpp's painter).
   - The plan of Bremen is as it was: river, walls, station, docks, parks, main roads and railways lie where they lay; the streets go round them. A bomb finds there what it
     found before 94 times in a hundred (the town is ragged at its edge now).
   - The station has platforms and tracks, the airfield worn grass, a runway, a track round it and hangars, the river meadows ditches and willows.
   - In Asia a town wears what that country's villages wear: grey tile in Japan, iron and palm in the south (AirLandClimate's roofs). It wore German red.
   - The coarse pictures (8 and 24 m a point) are as light as the sharp one over the same ground, in winter and in summer: the seam round the sharp picture was a step of up to
     a third before.
   - A bridge is painted 2.4 m high instead of 8: a fire takes whatever stands 3 m high for a house (AirCityHouses) and could burn its way out over the river on it.
   - It costs nothing: painted as fast as before (Bremen's 4 km at 4 m in 0.3 s on four threads, both), the streets laid in 0.05 to 0.1 s more, all of it off the
     game's thread, and no more texels on the chip.
   Off: -TheaterAirOldTown (the rows as before, every picture to the byte). TC_REBUILD: nothing. New content: none.
   The log: "Air battle ground: the town has streets of its own: 11376 blocks, 191 squares, 248 schools, 796 works among them" (Bremen's; other numbers elsewhere).
   Tests: Tools/air_ground/run.sh (air_town_test: the net of streets by itself; Bremen and a made-up town against the older painter: how often a square of town repeats itself, 0.40
   before and 0.21 now; what a bomb finds; nothing in the river; the coarse pictures' light; the same bytes with g++ and clang++; and air_ground_test, every older picture to the
   byte), air_city_burn_test and air_bomb_ride_test, which now play over the new town. Picture 28 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen from the bomb run on, a city like a wartime reconnaissance photograph: no two blocks alike, streets that bend, long shadows off tall houses, factories
   by the railways, green gaps. Wrong: a sheet of one pattern, a square seam where the sharp picture ends, houses or a church standing in the river, white or grey blocks without
   houses in the middle of the town, a flicker in the houses as the camera moves (finer pattern than before: then say so, the cure lies in the picture's smaller copies), or the raid's
   opening standing still longer than with the switch off.
173. **What a blow tears off a ship, as a film; and smoke that thins away** (release 2, 25 December 2026; the owner, of the clips of struck ships: "The debris doesn't look good" and "The
   smoke shouldn't just disappear"). What was wrong with item 171's pieces: each was a flat scrap, all much of a size and nearly black, so together they hung over the ship like
   confetti, the rafts looked like combs, and a white column under every one stood along her side like a row of teeth. Real wreckage is thousands of fragments, most too small to
   have a shape, thrown fast, stopped by the air within a second, and only a few great pieces.
   - **the blast** (`Tools/ship_debris`: debris.cpp, sheet.py, make_sheet.sh; T_ShipDebris.png, 4096 by 4096): 6,500 fragments thrown out of a deck by numbers, each slowed by its size,
     tumbling and blurred by its speed, the hot ones drawing ragged arcs of smoke that the air stirs, rendered lit from three sides, 56 pictures over 7.5 s. In the game it is one
     piece that shows the film (Bit::Film 7), as wide as the recipe's film_m says: 96 to 122 m for a thousand-pound bomb.
   - **the great pieces** (Film 8): a sheet of deck on its beams, a bent plate, a length of catwalk, splintered timbers, modelled and rendered in 32 poses each. Three to seven to a
     blow, 2.4 to 8.5 m long, they turn over, go up over her mast and are down in the sea within seven seconds. At most two of them throw up water, low and broad; the
     others only beat the sea white, and the small ones patter down round her.
   - It costs less: a bomb 12 to 16 of the kit's 3,000 pieces where item 171's took 190 to 260, a magazine 33 for 550. They have dice of their own: every other burst is as it was, to
     the byte.
   - **the smoke** (the sea battles' work, SEA-STRUCK.md; the rows thins, spreads and wound of battle-fx-air-struck.json): the hole a bomb or a torpedo leaves smokes on for the better
     part of a minute, thick and dark at first and with fire in it, thinner and paler as it burns down; the burst's cloud keeps its foot on it, leans with the wind, spreads and thins to
     nothing. Before, the cloud let go of the deck after four seconds and went out as a whole.
   - The fireball on a deck no longer flings out small puffs of its own: they went black at once and hung beside it like cotton.
   It needs M_SeaFilm made again (TC_REBUILD=M_SeaFilm brings in the new sheet): with an older one the log says "no sheet of a ship's debris in this material" and item 171's flat pieces fly.
   M_SeaFilm is now taken whenever the recipe has a film_m row, with the row splashfilm off too (then without its columns of water).
   Off: -TheaterAirNoShipDebris (no debris at all, as before item 171). New content: T_ShipDebris.png; battle-fx-air-shipbits.json and battle-fx-air-struck.json are changed.
   The log: "Battle effects: fires and their smoke from the filmed sheet (M_SeaFilm, and the columns of water from theirs, and a ship's debris from its own)".
   Tests: air_ship_rock_test, part B2 (each kind of blow: one blast, how many great pieces, how high and how long they fly, that each shows a picture there is, nothing left
   hanging; a kit without the sheet or a recipe without film_m as before) and its --source part (the material and the kit agree on the sheet); Tools/battle_fire/chip_check.py sea.
   Clip 29 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway, as a bomb strikes, brown dust and splinters bursting out of the deck in a star of ragged arcs that rain down within five seconds, two or three great pieces wheeling
   over it; afterwards smoke that stays on the deck where it burns and drifts off paler and paler. Wrong: a square edge or a hard rim round the burst, pieces that are white, black or
   transparent all over, a picture of flames or water where debris should be (the sheet is not the one the kit thinks), brown bursts in front of a torpedo's water, a cloud that goes out at once,
   or fewer pictures a second than with -TheaterAirNoShipDebris.
174. **The country as it lies** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphicw"). What was wrong: round the town the country was a
   clean quilt. Every field was one flat colour with a ruled edge, a wood a flat sheet of mauve with dark blots, a farm a ring with a red spot in it, and a small river's meadows
   the teeth of a zip, all of one length. The fields' lines stay where they were; what fills them is new (Battle/AirLandCountry.inl, painted by the same painter):
   - **woods in stands**: rides and older, crooked lines cut a wood into pieces of one kind and one age, old oak and beech with the brown floor between bare crowns in December, poles,
     thickets, spruce and pine that stay dark, now and then a felling with a few trees left;
   - **worked fields**: one soil runs on under many of them, with damp hollows and dry backs, so a hedge no longer divides two paints; furrows lie along a field's length, and here and there the
     plough has done only half of it;
   - **hedges** with trees in them and gaps, lone trees in the pastures; **farms** as a yard with a house, barns and sheds round it, trees on the weather side and an orchard on the other;
   - **river meadows** as wide as the river made them, here broad and there none.
   Measured over Bremen: of a hundred squares of 25 m, 18 were one flat colour in December and 25 in June; now 3 of a hundred in both. The painting takes 1.25 to 1.4 times as long as before,
   off the game's thread; nothing is added to a frame.
   Off: -TheaterAirOldCountry (then as before, to the byte). The log: "Air battle ground: the country as it lies, woods in stands, worked fields, hedges, farms and river meadows". New content:
   none; TC_REBUILD: nothing.
   Tests: Tools/air_ground/run.sh (air_country_test: off as before to the byte; flat squares; the coarse pictures and the sharp ones agree in brightness in every month; the time it takes).
   Look for: on the way in to Bremen, dark woods with paths and lighter pieces in them, fields with a grain to them, farms with their buildings. Wrong: a pattern that repeats, a
   square seam where the sharp picture ends, woods that go black or grey as the camera climbs, a flicker in the furrows as it moves, or an opening that stands still longer than with the switch off.
175. **A dead engine burns off and is done** (release 2, 25 December 2026; the owner, of planes in the air battles: "once an engine is out an done shouldnt it eventually stop smoking?", and "the propeller will stop"). What
   was wrong: the dark streak a dead engine trails never cleared, by design, for as long as she flew; and one whose airscrew the crew could not feather poured heavy smoke all the way home with
   the airscrew turning like a windmill. Now, on every aircraft with two engines or more, by the air clock (at x1 an air second is two of the owner's):
   - **the smoke** is heavy while there is something to burn: oil for 9 s, 15 s where the airscrew windmills and drives its pump on, coolant for 14 s. Then it goes over to a trail of its own (the
     recipe's air_trails.spent), thinner and paler, that comes in puffs and is gone 14 s later. A fire that was put out goes the same way from the extinguisher's puff;
   - **the propeller**: one that windmills seizes 24 s after its engine died, dry of oil, runs down over 2.2 s and stands. A feathered one stands as before, and no crew says that it
     feathered one that seized;
   - an engine that died stays dead. A bomber hit out of her box twice had the first one running again once the second was hit. How she flies is as the battle tells it.
   A fire nobody puts out burns on, and a single engine that is hit and still turns smokes on. Where a hit looks for somebody to light, a burnt-off aircraft still counts as one that trails,
   so every hit is shown on the same aircraft as before. Looks only; nothing is counted from it, and less is drawn.
   Off: -TheaterAirSmokeForever (as before, to the byte). The log: "Air battle: a dead engine burns off its oil: its smoke thins to nothing and stops, and an airscrew that windmills seizes".
   New content: none (battle-fx.json has the new trail); TC_REBUILD: nothing.
   Tests: air_engine_spent_test in Tools/air_show/run.sh (nine recordings: every dead engine's trail thins and stops in its time, none starts again of itself, every windmill stands, off as
   before); Tools/fx_air_ends (the trail drawn: thinner every second, nothing left hanging).
   Look for: over Bremen, a bomber that drops back with an engine out: dark smoke for half a minute, then puffs, then clean air behind a propeller that stands still. Wrong: smoke cut off all at
   once, a clean engine whose propeller spins on, a propeller that stops while its engine still burns, or an engine that comes back to life.
176. **Crews who bail out** (release 2, 25 December 2026; the owner: "remember parachutes and realistic graphics if they can bail out"). What was wrong: a parachute appeared in the air under a falling aircraft, a
   cone on a stick, 1.6 s later open, and was gone as it touched the ground. How many get out and when each canopy opens is the battle's, and stays so. Now each is a man (AirShow::Show::SetBail,
   Battle/AirBail.h, no engine lines in it):
   - **his way out**: a fighter's pilot and a carrier plane's crew climb out of the seat and go over the side, the hood gone first; a heavy bomber's men by the nose hatch, the bomb bay, the side door and
     the tail hatch, a two-engined one's by the floor, the nose and the side, one after another, each hatch's door off with the first. He goes at her speed, is slowed by the air as a man is, turns over
     as he falls, and passes her tail wide of it, however she spins;
   - **his canopy**: he pulls after a free fall of 0.6 to 2.3 air seconds; the silk streams out in half a second, fills from the crown in 0.8, squids and springs, and is full on the battle's own
     moment, to the frame, with the crack of it there; it swings him, less and less, and carries him with the smoke's wind at 6 to 10 m/s down;
   - **down**: on land he folds at the knees and the silk falls over downwind; in the sea it spreads on the water beside a man in a yellow vest. Seen for 150 air s;
   - **what is drawn**: a man of 1.75 m in his air force's flying clothes, helmet, goggles, life vest and harness, risers, 24 lines and 24 gores of silk with the sun through it: some 6,000 triangles within
     60 m, 1,400 at 400 m, 480 at 1.2 km and 100 far off, all in the one mesh of small things.
   Mended the same day (found by the thread "Make air battles grand and epic"): tan patches like windows stood in a canopy for the half second it filled. Which side of the silk is seen was asked by the way
   from the hem's middle, wrong wherever the silk looks down or folds in; now the order of its points gives it, all over. Within 60 m the canopy has 18 rings, no longer 10, so its top is round.
   A man too near the ground for an open canopy leaves sooner, and from under 100 m is not shown: nobody is ever seen to come to harm, as before. Looks only; the dice are thrown as they were, so every
   aircraft, hit and fire goes as before. The crews' radio counts him for the aircraft he left (Thing::Man.From), no longer for the nearest falling one.
   Off: -TheaterAirOldChutes (as before, to the byte). The log: "Air battle: crews who bail out leave by their own hatches and come down under parachutes that stream out and fill".
   New content: none; TC_REBUILD: nothing.
   Tests: Tools/air_bail/run.sh (Bremen, Midway, Oahu: off to the byte; as many men as the battle lets out, each full canopy on its moment, none down without one, 2 m or more from her tail; the same
   way at 15 frames a second as at 120; every point and facing of what is drawn).
   Look for: over Bremen, a B-17 going down with a string of men behind her, and their canopies opening one by one. Wrong: a man who stands still in the air, one who goes through her wing or tail, a
   canopy black on the sunlit side or see-through from one side, lines that do not meet the silk or the man, a parachute that pops from nothing to full, or fewer pictures a second than with
   -TheaterAirOldChutes.
177. **Smoke comes out of a ship's own openings** (release 2, 25 December 2026; the owner, of the clip of a struck carrier: "Shouldn't smoke be coming out of the windows? It's not just coming out a random side of the
   ship"). What was wrong: each hit smoked from its hole in the deck alone, and a carrier lost to fire had flames at places on her side that the effects kit chose by chance, on blank plate. Now:
   - **where**: the sea battles' table (SEA-STRUCK.md, Battle/ShipOpenings, Content/Data/Battle/ship-openings.json) has every porthole, door, casemate, hangar shutter, hangar end and lift of the 44 finer
     ships, read off their models. A hit's openings are chosen in FShipLooks::Smoke, for this battle and the sea battles alike: the hole, then up to seven near it, each later and thinner the
     farther the smoke has to come;
   - **a carrier that burns from end to end** (AAirStage::OpenWhole, Battle/ShipFireMouths.h): fourteen of her openings on both sides, the hangar's ends and shutters first, each from when the fire has
     run along her to it. The kit's own flames on her side are put out (ShipFireShut);
   - **how it looks** (the kit's HullSmoke, rows hull_smoke of battle-fx-hullsmoke.json): it is pushed out flat, rolls along under what stands out over it, a flight deck or a gun gallery, comes round
     its edge and climbs from there; what the wind blows on to her side stays against the plates until it is up past them, and never goes in through them. While it is thick, flames stand in the
     opening, in a hangar's end on its floor, and light it. Smoke and flames ride with her, list and all, and none comes out under water.
   It costs a carrier ablaze some 570 of the kit's 3,000 pieces, a hit about 150; fewer from afar, and fewer when the kit is full.
   Off: -TheaterAirNoHullSmoke (as before, to the byte). The log: "Air battle: a ship that is hit smokes out of her own windows, doors, hangars and gun ports" and "Ship looks: smoke comes out of ships'
   openings". New content: battle-fx-hullsmoke.json and ship-openings.json; TC_REBUILD: nothing. An older ship with no finer model smokes from the hole alone.
   Tests: Tools/hull_smoke/run.sh (off to the byte; every puff out of 170 openings followed for its whole life, in still air and with 8 m/s on that side; the carrier's fourteen; the cost), Tools/ship_openings/run.sh.
   Clip and picture 30 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway, a carrier struck by a bomb: within five seconds smoke rolls out of the shutters along her hangar and from under the after end of her flight deck, with fire behind it. Wrong: smoke
   that starts on blank plate, a puff cut off along a straight line where it meets her side, smoke coming up through the flight deck, a glowing disc in an opening, or fewer pictures a second than
   with -TheaterAirNoHullSmoke.
180. **Straight into the fight** (release 2, 25 December 2026; the row `flyStraightIn`, shipped ON; it needs `flyTimeCut`). Brian, 03:47Z: "i dont
   like the minute later count down before the battle", "it is just a waste of time". What stood there: the opening film ran out, its
   camera glided 2.5 s to the strategy view, and then item 116's black stood with the raid's title and THE FORMATIONS CLOSE · 1 MINUTE
   LATER, 2 MINUTES LATER until they met: 4.0 s on the Mac on 23 December, 5 to 8 s over ten recordings, 9 to 12 s from the film's last picture to the fight.
   Now the film goes dark over its own last quarter second, or the quarter second after a key (`AAirBattle::FilmCuts`); under the black the film is put away with
   no glide (`FilmStep`) and the same battle seconds are flown as fast as the machine can, 30 ms of them a frame (`StraightOn`:
   steps of 0.8 battle s, of 0.2 once the rules, a second ahead, say they meet); it stays dark until frames come quickly again, 0.12 s of them, never
   past 1 s, and lifts over half a second at his own pace, the camera put on the fight and not swept to it. No title, no words, no count. The flight home
   goes the same way. Of the effects of hidden steps only what begins, ends or stays is played (`AirDesk::KeepLasting`), so no minute of flak
   sounds in one bang. The old fast run is never seen, the results are the same, and with the row off everything is item 116's to the byte.
   Whoever lays something along a flight frame by frame (the contrails) finds steps of up to 1.6 air seconds inside one frame: hook it in after `S.Show.Advance`
   in `StraightOn` too.
   Tests: `air_straight_in_test` (the blink's law; ten recordings from the film to the end with the row off and on: 0.9 to 1.6 s from the film to the
   fight, nothing in view past his pace, the same aircraft fallen, the meeting not flown past; what a hidden step leaves; the scene's side);
   Tools/air_screen draws it (rows=flyStraightIn, film, cut=, lift=).
   Off: -TheaterAirNoStraightIn, or the Battle rules card. In a run nobody watches: -TheaterAirTimeCut with it. The log: "Air battle: a cut ends: 10.1
   air minutes flown behind the black in 0.9 real seconds".
   Look for: a live raid of his own, once with the film let run out and once ended with a key: a blink, then both formations in the picture
   and the fight on. Wrong: a jerk or a half-built picture as the black lifts, the camera sweeping across the country, a bang of many shells at once, or a black that stands for more than two seconds.
178. **Waves that break like waves** (release 2, 25 December 2026; Battle/AirBreakers.h, AirCaps.h, `AAirStage::AirWaves`). What was wrong, on the MacBook Air's Midway of 24 December, low over the sea: the breaking waves
   lay on the water like scraps of torn paper, item 159 or not. The whitecaps' picture that every stage reads (SeaFace::MakeFoam) paints a wave as an oval of one white with a cut edge; tearing it with the lace only made
   smaller scraps with cut edges. Now an air battle has a picture of its own, painted once as its stage is raised (1,024 points for 160 m, some 0.15 s):
   - each wave is a **crest** that bows across the wind, thick where it topples, patchy along it, a long one breaking in lengths; its front is the only quick edge it has;
   - **behind it** foam lies in strands that thin out up the wind to nothing;
   - most are 1 to 3 m wide and faint, a few up to 12 m; a crest is a shade off white, and the foam it leaves has the water's own colour, paler.
   The material is the same and so are its sums: a crest still runs, goes dull and leaves its foam as in item 159, and far off they turn to faint flecks. The lace tears them only a quarter as much.
   Pearl Harbor's and Midway's set pieces and the sea battles keep theirs.
   Off: -TheaterAirCutCaps (item 159's torn ones), -TheaterAirOldCaps (the sea as made). The log: "Stage: the breaking waves' own picture painted in N ms" and "Stage: each breaking wave a crest with its foam behind it".
   New content: none; TC_REBUILD: nothing of its own (with a sea made before 24 December they are whole, and still no chips).
   Tests: air_caps_test (the picture: the same each time, foam behind each crest and none before it, no two waves touching, no seam; the material's sums over 300 m of sea: each white crest in more than twice the pale foam
   a torn chip had, no more of the sea white; every name against Tools/build_content.py). Picture 32 in /mnt/project-files/air-raid-looks-1224/, tool sea-waves-tool beside it.
   Look for: at Midway, along the camera over the wave tops, small curved crests with a soft tail, here and there a big one. Wrong: a white patch with a cut edge all round, round dots in rows, a tail on the side the wind
   blows to, or fewer pictures a second over open sea than with -TheaterAirCutCaps.
179. **Engine smoke that rolls, and a flame that starts as a tongue** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphics"). What was wrong, on the drawing table's film of a crew
   that bails out: only a burning engine's smoke came from the filmed pictures. A smoking or dead engine's was still a soft strip, and seen from ahead of her, as the chasing camera sees it, a comb of grey spikes;
   every aircraft's old smoke was a rope of soft balls; and near by (item 185's camera, 45 m) the flame began at the engine with a straight bright edge, like a strip cut from paper, over a pale disc. Now, in one recipe
   laid over the others (Content/Effects/battle-fx-air-enginesmoke.json) and only where filmed fires are on:
   - **a smoking engine, a leaking one, a dead one** (smoke, oil, streak, spent, doused) trail the same filmed billows as a fire, from the engine on, brown grey or nearly black by the kind;
   - **old smoke** of every kind that burns or smokes hangs in filmed lumps, fading in from 28 pixels wide, and a length of it that points at the eye is one soft round (LayRound), not a dash;
   - **the flame** begins narrow and thin over a slim yellow heart and is at its full strength some 2.5 m on (film_tongue, Battle::LayStream); the loose soft balls at its tips are gone.
     A burning tank's flame, 20 m and longer, was a pipe with square shoulders 7 m behind the engine at first: it is a short flame at the root now, with the long one widening out of it (Battle::FilmStreams, Bit::TongueLong; picture 37).
   A holed radiator's white vapour is as it was: filmed, it was a rope.
   Cost: over the three recordings on average fewer pieces than before (Bremen 144 to 141, Midway 70 to 65, Oahu 34 to 26) and a little less time; one aircraft that only smokes has some 170 where it had 100.
   Off: -TheaterAirOldEngineSmoke (as before, to the byte). The log: "Air battle: the smoke of hit engines and old smoke rolls and hangs as filmed smoke". New content: that recipe; TC_REBUILD: nothing.
   Tests: air_engine_smoke_test (from ahead no spikes where there were 47 to 139; no soft strip at the engine; no soft balls; the flame's root; the pieces; without filmed fires soft pieces alone; vapour to the byte).
   Pictures 34 and 35 in /mnt/project-files/air-raid-looks-1224/, tool bail-out-tool beside them.
   Look for: at Bremen, a B-17 with a dead engine seen from ahead and beside: smoke that rolls off the nacelle and thins out behind her. Wrong: spikes or a comb behind an aircraft that comes toward the camera, a chain of
   discs, a gap between the engine and its smoke, a yellow ball hanging off a burning engine, or fewer pictures a second than with -TheaterAirOldEngineSmoke.
190. **Each picture of the ground under a name of its own** (release 2, 25 December 2026; items 180 to 185 are on other branches; found and mended by the Mac update manager on the MacBook Air's own flights). What was wrong: at the take-off the ground between
   the airfield's fine picture and the woods was black. Its three pictures were all called AirHomePicture_0: a free name was asked of the battle, while the pictures are kept in the transient package, and the engine drops
   the number a name ends in, so each was made over the one before while its sheet still wore it. The country's own three (AirLandPicture) had the same fault, so craters and scorched ground went into the wrong one, and
   so had the flags of a stage's ships. The free name is asked for in the package that keeps the picture now. A fault mended: no switch, and nothing to rebuild with TC_REBUILD.
   Tests: tests/air-picture-names-r2.test.ts (every Battle/Air*.cpp: no picture kept in the transient package with a name asked for elsewhere).
   Look for: green or snowy fields right up to the woods at the take-off; at Bremen, craters and scorched ground where the bombs fell; each ship's own flag at Midway. Wrong: black ground, or the log's "waiting for resource
   cleanup" on a picture of the air battle's.
191. **An aircraft that crashes burns** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphics"). What was wrong: a heavy bomber flown into the ground was a 250 kg bomb's ring of painted
   spikes, a ball of fire for half a second, then one tall yellow flame like a candle's with no smoke over it, for 1,600 of the kit's pieces; one that went into the sea alight left nothing but a splash. Now, in one recipe
   laid on the ground's kit (Content/Effects/battle-fx-air-crash.json; `TheaterFx::Battle::AirCrash`, `FBattleEffects::AirCrash`, `AAirBattle::WreckBurns`) and only where the ground's filmed fire is on (row flyGroundFire):
   - **her petrol** goes up in rolling balls along the way she was going, one where she struck and two smaller ones on from it, with earth thrown up ahead of her and scraps flung on past, some alight;
   - **her wreck** lies in flames under a black column that leans down the wind: a heavy for 240 seconds of the battle's clock, a fighter for 110. She leaves a crater on the painted country;
   - **a fighter** is about half as wide as a heavy and her smoke thinner; **a wing or a tail** (8 m and more) throws earth and burns 45 s; a smaller scrap is a puff of dust; a **belly landing** is dust along her slide, no fire;
   - **in a river** she goes up out of a column of water; **in the sea** only one that came down alight (AirShow's Fx::Text "fire" on the Splash): her petrol burns on the water for 70 s, a fighter's 40.
   At most eight heavies and six smaller wrecks burn at once; the next puts the oldest out, and its smoke stands on. Rule 13's ball is wider, for these roll on and climb.
   Cost: a heavy some 100 pieces at most where she had 1,600; 25 bombers and 34 smaller wrecks in five minutes at most 1,110 together, of the kit's 3,000.
   Off: -TheaterAirOldCrash (as before, to the byte), or without filmed fire. The log: "Air battle: an aircraft that crashes goes up in burning petrol and lies burning under her own smoke". New content: that recipe;
   TC_REBUILD: nothing. In the same head: the soft strip of dark smoke with a square end under a burning engine's flame, seen from 45 m by item 185's camera, is gone (item 179's switch).
   Tests: air_crash_test (along her way; the pieces; each kind; how it ends; a hard day's wrecks in the kit's room; off to the byte; no number that is none; the scene's side), air_engine_smoke_test (no such strip).
   Picture 36 in /mnt/project-files/air-raid-looks-1224/, tool crash-tool beside it.
   Look for: at Bremen, a bomber that goes down: a rolling ball of fire on along her way, then a wreck in flames under a tall black column, still there minutes later; from the bombers' height a few thin black columns with a spark at
   the foot. At Midway, a plane that falls burning: fire on the water where she went in. Wrong: painted spikes, a lone candle's flame, grey balls, fire on a belly landing, a fire that hangs over the sea or the ground, or fewer pictures a
   second as one strikes than with -TheaterAirOldCrash.
190a. **Distant aircraft keep their paint** (release 2, 25 December 2026; the row "Paint on distant aircraft", flyFarPaint, ON since
   Brian's pick "Add all three", 25 December, and off again if the Mac shows it wrong or slow; Battle/AirFar.h, AirBattleFar.inl,
   tools/plane-skins/far.py, Content/Models/Hull/Far; Brian: "find ways to make the graphics in the
   game better but also removing waste"). What was wrong: past 300 m a painted aircraft (items 120 and 125) fell to her model file's far shape,
   one flat colour a point: her camouflage, wear and panel lines went out at once. And that far shape has more triangles than the painted
   level drawn nearer in: a Stuka some 12,000 at 300 m, where close to she has 4,839 on her third level. In a raid nearly every aircraft is past 300 m.
   Now, for the new B-17 and every type with a pack:
   - **her own painted skin, taken further down**, three levels, from 300, 700 and 1,500 m: the Stuka 1,807, 914 and 405 triangles, the Bf 109
     982, 524 and 225, the Wellington 3,374, 1,567 and 803, the new B-17 9,876, 5,027 and 2,834. A skin taken down shrinks, so each is let out
     again until it reaches as far as she does; no level is more than two pixels short of her outline. Panes are painted on, dark;
   - **her stars, number and group's colours** are laid on each level by themselves (AirFar::Make), on a thread of the painters', in bigger pieces
     the farther it is. On a skin this coarse a smoothed facing says little: paint is laid by the way each triangle faces;
   - **copies**: one mesh a shape and level, and one of her airscrews' haze (out to 1,500 m, as before). How worn she is goes with her copy as
     six numbers, so nothing changes at 300 m but how fine she is. M_AirHullFar and M_AirHullFarInk are M_AirHull's sums without her rivets'
     relief and the chips' edges, which are under a pixel there.
   Two things a copy cannot show: a stopped airscrew's blades (her own mesh shows them, with nothing else of her on it) and the holes in one
   that has been hit (she stays close to out to 450 m). Until her paint there is laid, or where anything of it is missing, she is drawn as
   before; the light shape (item AS1's, from 1,500 m) is not used for a painted one.
   Found on the way, mended only with the row on: under a narrow lens the light shape's distance moved the wrong way, so that a zoomed eye saw
   the plainest shape nearer than the open one did.
   Off: the row, or -TheaterAirNoFarPaint; for a run on: -TheaterAirFarPaint. TC_REBUILD: nothing (M_AirHullFar and M_AirHullFarInk are made when
   missing). M_AirHull and M_AirHullInk ask by default for three small blank sheets (AirBlank_A) in place of the B-17's three of 4,096, so that
   loading either no longer loads those; TC_REBUILD=M_AirHull,M_AirHullInk makes them so, but brings every aircraft's sheets in again and takes
   minutes: it can wait for a day when they are made anyway. The log: "Air battle: paint on distant aircraft: on", then for each
   shape "9876 triangles from 300 m, 5027 from 700 m and 2834 from 1500 m, with its markings (its far shape in plain paint: 15947)" (more
   by her markings than the numbers above). NOT compiled in the cloud.
   Parts, for tc.Speed.ProbeHide and the bills: AirPlaneFar0, AirPlaneFar1, AirPlaneFar2, AirPlaneFarHaze.
   Tests: air_far_test (every pack: outline, panes, a star on each side of each wing, levels, the scene's side), air_hull_material.py (the two materials
   against the near one's sums). Against the real painted aircraft seen from as far, by a plain renderer, mean difference of 255 over her:
   at 300 m the B-17 21.6 before and 2.9 now, the Bf 109 24.3 and 5.0; at 700 m 19.6 and 4.0, 17.9 and 6.0; past 1,500 m about even.
   Look for: a bomber stream whose far aircraft are as worn and as different from each other as the near ones, and no change of
   colour as one passes 300 m. Wrong: a star that flickers or shows through a wing, a gap in an outline, an aircraft that turns lighter or
   darker or glossier at 300, 700 or 1,500 m, or airscrews that vanish at 300 m. In the first battle after it is switched on, short stops as
   its new paints are first seen are the engine making them ready, once.
192. **What a round leaves on the aircraft it strikes** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphics", and of planes that are hit: "i like the debris coming off the planes when
   hit"). What was wrong: a 20 mm shell was a painted star of three points, then a soft black blob shaped like a spade and a round clod or two; a machine gun's round one white chip, near by a paper cut-out. Now, in one recipe
   laid on the air battle's kits (Content/Effects/battle-fx-air-strike.json; `TheaterFx::Battle::StrikeFilm`) and only where the kit has a filmed fire on:
   - **a shell** bursts in a white flash and a torn ball of fire a metre or two across, out in a blink, whose smoke stays hanging where she was struck while she flies on out of it; the hole trails grey smoke for a quarter to
     half a second; sparks fly; and two to five torn sheets of her skin turn over and glint as they fall behind;
   - **a bullet or a flak splinter** is a glowing spark with a wisp of pale smoke, now and then a spark or a flake of paint;
   - **a ship's 25 and 40 mm shells** burst as shells do. Before, they struck as bullets, for the kit has no row of its own for them.
   When, where and how often a round strikes is the battle's, as before; so are the marks on her skin, the spray of oil or fuel out of the hole (flyOilFilm) and the sound.
   Cost: a shell some 18 pieces at most near by where it had 10, from 450 m off three; over Bremen's whole raid, seen from beside a bomber that is struck seven times, 143 pieces on average against 142 and at most 622 against 618.
   Off: -TheaterAirOldStrikes (as before, to the byte), or without filmed fire. The log: "Air battle: a shell that strikes an aircraft bursts in fire and torn smoke and tears off her skin". New content: that recipe; TC_REBUILD: nothing.
   Tests: air_strike_test (left behind and never ahead of her; the hole's smoke; her skin; each kind of round; from far off; a long fight; off to the byte; no number that is none; the scene's side).
   Picture 38 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen, a B-17 with a fighter behind her: a flash on her wing, a ball of fire that is smoke before it is past her tail, thin grey smoke out of the hole, bits of metal that glint. At Midway, a bomber in the ships' fire
   struck by the same bursts. Wrong: a star of points, a black spade, a ball of fire that flies along with her, a white chip, sheets of metal as large as a door, or fewer pictures a second than with -TheaterAirOldStrikes.
193. **Sunlight on an aircraft's smoke** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphics"). What was wrong: the filmed smoke of item 179 has light from the side, from above
   and from behind it, but none from behind the eye, so with the sun at the camera's back, or level with the smoke, a trail was one flat grey from edge to edge. Now every point of a billow is lit by the way it faces, as round
   as a barrel across the trail and half as round along it: up to half as bright again on the sun's side, down to a third in its own shadow, a little light from the sky on top (`game.smoke_form` in
   Content/Effects/battle-fx-air-enginesmoke.json; `TheaterFx::Battle::FormGain`). An old length's lumps come in before its billows have thinned (`old_lumps_from`), so that it never shows as a flat bar between them.
   Only aircraft's smoke: the ships', the city's and the bursts' are as they were.
   **Mended with it, in every trail**: when the near end of a long old length lay beside the eye, faded to nothing, and its far end was in sight, its strength was shared by nothing and the whole length was one solid dark block
   from the picture's edge inwards (30 of 6,800 looks beside one bomber over Bremen, 85 of 6,500 at Midway). This part has no switch.
   Cost: over Bremen and Midway as many pieces on average as before, give or take one, at most 465 against 447 beside a bomber hit hard.
   Off: -TheaterAirOldEngineSmoke (with all of item 179; the solid block stays mended). New content: none, two keys in that recipe; TC_REBUILD: nothing.
   Tests: air_engine_smoke_test, part F (the sun's side brighter than the shadow's; a lit top and a dark underside, level beside it; of as many pieces; 160 looks beside an old trail, no solid block).
   Bremen and Midway with the keys taken out are the same to the byte as at 5293438e6, but for the looks that had the block.
   Picture 39 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen, a B-17 with a dead engine, seen from beside or above: smoke with a lit upper side and a dark lower one, rolling. Wrong: smoke black all over with the sun behind the camera, pale as steam, or a line where
   light and dark meet along the whole trail.
194. **Torn cloud and small clouds** (release 2, 25 December 2026; the Mac's own pictures of that night: "one ragged white column at the right, like cotton wool"). What was wrong: a scrap of cloud in the break over the target
   (item 168) was four sheets, each a third to a half solid, that lay over each other as plates with cut edges; seen along the wind they stood one behind the other as a white column. And the small clouds at sea were pressed flat over a
   solid dark base: saucers on plates, one like the next, in rows before the big ones. Now, only with the real-looking clouds' sheet:
   - **a scrap** is nine sheets of mixed sizes, 5 to 14 hundredths solid, wider apart, so that they only add up in its middle; all nine in a line hide half of what is behind them;
   - **a small cloud's** body is domed, its base narrower and half see-through.
   Each cloud stands where it did, as wide and as tall, of as many lumps; a scrap has five more. The big ones are untouched.
   Off: -TheaterAirOldClouds (as before, to the byte; it takes all of item 164's clouds with it). TC_REBUILD: nothing.
   Tests: air_noon_ground_test (the scraps; the small ones over 20 skies), air_sky_chip_test (the graphics chip draws what the painter draws), air_show_test.
   Picture 40 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen, over the city, thin torn wisps with the streets showing through; at Midway, small round clouds between the big ones. Wrong: a white column or plate over the city, a flat dark lens under a small cloud.
195. **Bomb craters** (release 2, 25 December 2026; the Mac's own pictures of that night, the square at Bremen). What was wrong: every bomb left the same round dark spot in a round ring, so a stick of bombs was a row of like
   ovals, and where several fell together the ground went black. Now each hole is torn its own way (`Painter::Crater`, asked for by `AirLand::Place::bCraters`): of another size and outline, some longer than wide, a few metres off its
   stick's line; earth thrown out in tongues and clods, or, among houses, the pale rubble of the walls it brought down; the low sun on the heap's near side and on the pit's far wall. The near picture and the finer one over the
   town have the same hole. Where the bombs fall, their bursts and fires are the battle's, as before.
   Cost: 0.17 ms a bomb on the finer picture here.
   Off: -TheaterAirOldCraters (as before, to the byte). TC_REBUILD: nothing; new content: none.
   Tests: air_crater_test (Tools/air_ground/run.sh): the older one to the byte; 200 bombs, 200 craters; its light; many on one spot; in two pictures; its box; its cost; the scene's side.
   Picture 41 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Bremen, after the bombs: torn holes with pale rubble round them, no two alike. Wrong: rows of like ovals, a black patch, a crater on the river.
196. **Ships that make way** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphicw"; the Mac's own pictures of that night, a carrier at Midway standing on the sea as if parked). What was wrong: the
   rules give a ship one place for the whole battle, for the bombs are aimed at it, and she was drawn there with still water round her. Now every ship on the open sea has a wave at her bow, white water along her sides and a wake about
   a kilometre long behind her in one slow curve, all of them the same way, and the foam runs aft past her (`Battle/AirWakes.h`; laid by `Battle/SeaFoam.h` and drawn with M_SeaFoam, both the sea battles' own and untouched). She stays
   where the battle has her: the water goes by. Warships 25 knots, a submarine 16, a merchant 10.
   - a bomb costs her a fifth of her speed, a torpedo nearly half, over a minute, and her wake shortens and thins with it; one the battle keeps afloat goes on at a third of her speed at the least;
   - one that is lost stops within a minute and a half (within half a minute where she blows up), and the last of her wake runs out astern and fades.
   Her speed is for the water alone: nothing in the battle asks for it. None in a harbour, a dock or on a stage of a harbour (Pearl, Oahu); none for the sea battles, whose ships steam and have their own.
   Cost: all 20 ships of Midway 3,100 to 4,900 points in one sheet, 0.3 to 0.5 ms here to lay, and laid again only when the water has gone by about a point of the picture (every frame beside a ship, some twice a second from 3 km up at x1).
   Off: -TheaterAirNoWakes (as before). Without M_SeaFoam: none, and the log says so. The log: "Air battle: ships at sea make bow waves and wakes". New content: none; TC_REBUILD: nothing where the row seafoam's M_SeaFoam is built.
   Tests: air_wakes_test (her way at any run of frames; struck, lost, wound back; the recorded fleet with its foam; the scene's side).
   Picture 42 in /mnt/project-files/air-raid-looks-1224/.
   Look for: at Midway, from the dive bombers' height, white lines behind every ship; low beside a carrier, a torn white wave at her bow; the burning ones without. Wrong: foam that slides over a ship's deck, a wake with a cut edge, foam seen
   through a cloud below the camera, foam brighter than the breaking waves, or one that stutters aft in steps.
197. **Hills and valleys of cloud** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphicw"; the Mac's own pictures of that night, the raids on Bremen and the Rhineland). What was wrong: the deck
   under the bombers was one flat lid whose tiles all had the same light, 218 to 240 of 255 on the Mac: a white sheet, on which the battle's grade left nothing to see. Now its tiles stand on slow swells along the wind with heaps 2.2 km
   and lumps 1.1 km across on them (`Hills` in Battle/AirSky.cpp, asked for by `AirSky::Placing::bHills`), up to 420 m from hollow to crown or 0.38 of the deck's thickness, and each has the sun its place has: a crown's near side white, its
   far side and the hollow behind it blue. The winter sun over Germany stands 13 degrees up, so the shade is long; under a high sun it is less. Four tiles in five have a lump on them, one in five before.
   Every tile lies where it did, as wide and as thick: the same gaps, the same hole over the target, the same shade on the ground. The far sheet that carries the deck on to the horizon is a fifth less bright, as its tiles are taken
   together (`Field::HillsMean`). The sky over it is untouched. By day only; the land and sea battles' decks never ask for it.
   Cost: about 17 in 100 more lumps of cloud in the picture (1,310 against 1,104 at Bremen), laid once; no new points sent, no change to the text the graphics chip runs.
   Off: -TheaterAirFlatDeck (as before, to the byte); -TheaterAirOldClouds takes it too. The log: "Air battle: the deck has hills and valleys, the sun on their near sides". New content: none; TC_REBUILD: nothing.
   Tests: air_noon_ground_test (36 skies: the tiles' places, the deck's room, the light toward and away from the sun, the laid square's edge, the lumps drawn, the scene's side); air_sky_chip_test (the graphics chip draws them as the painter does).
   Picture 43 in /mnt/project-files/air-raid-looks-1224/, drawn in the cloud and toned by a curve fitted to the Mac's own picture of Bremen.
   Look for: at Bremen, from the bombers' height, rows of white crowns with blue hollows between them. Wrong: single tiles that stand out like tiles, a hard line where the far sheet begins, hollows as dark as the ground in the gaps.
   **And item 207, clouds with relief seen from over them** (25 December 2026; a repair, no row, no asset). In the Mac's pictures of Midway the scattered clouds under the aircraft were white cotton balls: every top seen from above lay
   where the battle's grade goes flat, so nothing on it showed (8 to 36 of 100 of the cloud's dots over 235 of 255 there). Two changes, for cumulus alone (`AirSky::Placing::bRelief`). Each lump's light is spread out, high and sunward
   ones brighter, low and lee ones darker, no two alike, and it is darker where it meets the next (`Puff::Lit`, `Puff::Trough`). And as the eye climbs from the clouds' foot to just over their tops their paint comes down to half
   (`AirSky::DimFrom`), where the grade is steep: white crowns, grey hollows, shaded sides, nothing burnt out. From under them they are painted as bright as ever. Each cloud lies where it did, with as many lumps; the deck, the night and
   the land and sea battles' skies are untouched. Only numbers in the clouds' table change, not the text the graphics chip runs: TC_REBUILD: nothing. Cost: none.
   Off: -TheaterAirWhiteClouds (as before, to the byte); -TheaterAirOldClouds takes it too. The log: "the clouds have relief seen from over them".
   Tests: air_noon_ground_test ("single clouds seen from over them": how far the lumps stand apart in the picture, none burnt out, no lump moved, the low eye's light, the scene's side); air_sky_chip_test (the chip draws it as the
   painter does). Picture 47 in /mnt/project-files/air-raid-looks-1224/, drawn in the cloud and toned as the Mac's own picture. Look for: at Midway, from over the clouds, heaps with grey folds. Wrong: grey, dirty clouds, or clouds that
   visibly darken as the camera climbs past them. Not seen on the Mac yet.
198. **Cloud out to the horizon** (release 2, 25 December 2026; the owner: "Make this the new go forward standard on all graphicw"; the Mac's own pictures of that night). What was wrong: the deck's tiles end 14 to 20 km from the eye, and past them it went
   on as one plain sheet, a blank white band a fifth of the picture high between the clouds and the sky. Now the hills and hollows of item 197 go on over that sheet from 14 km out to 80, thinning from 30: two flat rings round the eye
   (`AAirBattle::LayDeckTops`), the cloud and over it the sun on it, in the drawn tiles' two paints. Each has one picture of the whole laid square from above (`AirSky::FarTopsOf`, 512 dots a side, 86 m a dot), which repeats as the
   square does; so what is seen far off is what the tiles show when the eye gets there, the broad breaks and the hole over the target too. Small gaps are closed in it: from low over them a cloud's height hides the gap behind it.
   The plain sheet stays under it and goes on alone past 80 km into the haze. The rings move with the eye 60 m at a time, and the picture stays where it is over the ground. Seen from over the deck alone; from under it all is as before.
   Cost: the pictures are painted once a battle on the painters' threads, 0.08 s here, and shown when they are done (a picture run waits for them); 1,584 triangles each; two more see-through layers over the band past 14 km; 2.8 MB.
   Off: -TheaterAirPlainFarDeck (as before); gone with the hills too (-TheaterAirFlatDeck, -TheaterAirOldClouds). By day only, never in the land or sea battles. The log: "Air battle: the deck's hills go on past the drawn tiles".
   New content: none (it draws with M_Cloud); TC_REBUILD: nothing.
   Tests: air_noon_ground_test (8 skies: sunny where the tiles are sunny, blue where they are in shade, open where the break is, no line where it repeats, the scene's side).
   Picture 44 in /mnt/project-files/air-raid-looks-1224/, drawn in the cloud and toned by a curve fitted to the Mac's own picture of Bremen.
   Look for: at Bremen, from the bombers' height, cloud that rolls on to the horizon. Wrong: a pattern that slides or stutters as the eye moves, a ring round the eye where it begins, stripes that shimmer, tops seen from under the deck.
200. **Fly the night raid** (release 2, 25 December 2026; the owner's "keep going" to the idea: "searchlights sweeping, colored target flares falling, bombers seen as black shapes against the burning city"; the row
   "flyNight", "Fly night raids yourself", **on by his pick of 25 December 2026 20:24Z, "Let me fly night raids"**, for the update after 26 December, only if it looks right and battles stay smooth on his MacBook Air; off for one run: -TheaterAirNoRuleNight, on: -TheaterAirRuleNight). Until now the staff settled every night raid on paper.
   **The rules** (src/battle/air/night.ts, data/battle/air-night.json; nothing of it exists for any other raid): FLY IT YOURSELF on a night raid, with three choices. BOMB ON THE RED flares as they lie, or WAIT FOR THE GREEN, which
   mostly lie nearer, at the price of a circle under the guns. CORKSCREW, which shakes off a night fighter or a searchlight, and nobody can bomb while it lasts. The height, as before. Without an order it is the raid card's own
   night (200 raids: Britain on Bremen loses 4.5 bombers, the card says 4.7; Germany on Lorraine 7.1, 6.8); used well the orders save about a quarter of the losses. Tests: tests/air-night.test.ts.
   **The flying** (AirShowNight.inl, for a group the night has told of, Group::Dark; every other battle to the byte as it was): a loose stream in place of the box, each at her own height and heading; the circle for the green flown
   as a circle; the corkscrew a real weave, 48 degrees to each side; every crew lets go for herself on the flares (half the bombs within 400 m of them) and turns for home alone; nobody nearer another than 59 m.
   **The lights** (AirNight.h/.cpp, engine-free; AirBattleNight.cpp lays them): four searchlights for each the ticket counts, round the target and mostly on the way in. They sweep; when the rules say a group is held, the bluish
   master lamp snaps to one bomber of it and five others swing over to make the cone, and they stay on her until she is let go or has fallen. A cloud stops a beam. Target flares burst 900 m up, pour down as a bunch of burning
   candles and burn on the ground for three minutes, renewed until the last has bombed. Fire bombs: white points that burn down to red. A photograph's flash for each stick, at most two a second. Bursts among the bombers, none
   on one, and light tracer that dies far below. All of it looks: nothing the rules count reads any of it.
   **The dark** (AirBattleNight.cpp; Rig, LightOf): the key light becomes the moon, ahead of the raid and to the right, low, at 0.03 to 0.24 of the day's; the sky's light a tenth to a quarter; the open sky a hundredth to three;
   the stars and the moon are the sea battles' own dome (SeaNightDome). The day's lens (contrast 1.42) drowns a night in black, so a night has a grade of its own, 0.7 stops open. Smoke, haze and clouds are toned to it.
   The burning city has a lamp over it, which lights the streets and the bombers' undersides: with that they stand black against the fires.
   The haze behind the bombers is a moonlit blue (Rig::Haze): at half of it the player's own camera, some 800 m behind them, showed black shapes on black.
   **His clock and his camera.** The jump past the quiet flight in (flyTimeCut, flyStraightIn; the clock's x10) ran until the formations meet, and by night the first fighter may come only over the target: both flares, the
   searchlights and the choice between the flares passed under the black. It ends now as his foremost bombers are 13 km from the target (AirDesk::Desk::AtTheLights, LightsM: a kilometre before the rules drop the first flares, some
   20 real seconds at x1), "THE TARGET AHEAD · RUNNING ×1". The strategy camera (flyHoldFight, AirHold) looked at the thickest part of a formation, which in a loose stream is another from one frame to the next: it stays with one
   bomber's company now (Find::Lead). The camera over the day's recordings is to the byte as it was.
   By day the jump ends the same way since 26 December 2026, at the reach of the target's guns (Sky::FlakR and GunsM, 12.5 km), where no fighter has met the raid by then: 13 of 59 recorded day raids and strikes meet none, and there the
   screen was black from the opening film to the bombs. 52 of the 69 bombers those raids lost fell to the guns behind it; now 19, and such a raid takes 4.5 real minutes instead of 2.9 (the row quietpass passes what is quiet in it).
   **The N key by night** (flyNextMoment, AirMoments). It passed no quiet stretch over before the first fighter, so for six real minutes, the circle for the green among them, it did nothing. By night the quiet counts from the
   target's lights on, a circling formation is quiet until it is round, and no stretch goes on over the fall of the green (AirMoments::FlaresIn). The plate says "SEARCHLIGHTS AND FLAK UNTIL THE GREEN FLARES", or "UNTIL THE TARGET".
   Over the recorded raid two presses pass 68 of 93 quiet battle seconds, no fight, bomb run or fall of the flares among them. By day it is as it was. Test: Tools/air_screen/moments.sh.
   **The bombs filmed, and N up to their doors** (26 December 2026, found by the air battle tester in 18 recorded night raids). A formation that waited for the green opened its bomb doors on the circle, 1 to 13 battle seconds before
   anything fell or a whole circle too soon: the battle's one shot of the bombs (item 163) was spent on empty bays and the real ones fell unseen. The run is counted from the flares the formation goes for now, and stands still
   while it circles (AirShow::NightRun): the doors open some 5 battle seconds before the call. Every bomber of a stream drops for herself, and the shot stayed on one town until the last stick was down, 76 to 84 real seconds at x1:
   it goes on to the fires 10 air seconds after the first burst whatever still falls (BombEye::BurstMostS, Enough), 90 to 93 seconds in all where it was 116 to 169, and the clock hurries home without waiting for the last sticks.
   By day a box is down in three air seconds and nothing changes: 18 recorded raids to the second. N passes the run from the target's ring to the bomb doors too, by day and by night ("... UNTIL THE BOMB DOORS OPEN"), and the
   defender is told of "THE ENEMY'S BOMBERS ... ON THEIR BOMB RUN", which only dive bombers and torpedo planes had set off. NEXT TIME has one lesson of the night: red flares 1.5 km wide or more, bombed on without waiting.
   Tests: air_night_test (the bomb run filmed), Tools/air_screen/moments.sh, next_time.sh.
   Cost, here: the lights' step 0.12 ms a frame, 2.2 ms once; their shapes 25,000 to 36,000 points in six meshes, filled on a worker; at most six lamps without shadows; up to four screens of see-through light laid over each other
   where a beam passes the eye. **Not measured on the Mac.** Off, the looks alone: -TheaterAirPlainNight. For pictures: -TheaterAirMoon=0 to 1.
   New content: none (it draws with M_Beam and M_Glow, the sea's). TC_REBUILD: nothing; the rules bundle is new (Tools/build_rules.sh). Never yet through Unreal's own compiler; checked against stand-ins for its types.
   The log: "Air battle: a raid by night ("Fly the night raid", flyNight): 6 searchlight batteries, the moon 0.55, ..." and "Air battle: the first target flares are down at air ... s".
   To see it soon: -TheaterAirBattle=../../../Tools/air_show/data/night-bremen (48 Lancasters on Bremen, October 1943, recorded with the row on; it needs no switch). He sees it from battle second 330: the red flares 335, a bomber held 341 to 353,
   the green 395, corkscrews 437 to 467 and 512 to 542, the bombs 450 to 490.
   Tests: air_night_test (the recorded raid flown five ways, once more with every setting the game gives, and through the game's own clock at x1; both compilers alike; the scene's side), air_hold_test (his camera over it),
   tests/air-night.test.ts. Pictures and a clip, drawn in the cloud from the same lists: /mnt/project-files/air-night-raid-1225/.
   Look for: stars and a moon over the clouds; beams that sweep, then five or six meeting on one bomber; green candles pouring down; the bombers dark over the glow. Wrong: a sky as bright as day or a picture all black, a square or a hard
   edge where a beam or a glow ends, rings in a glow, a beam that jumps, the caught bomber half white, stars in front of a cloud or a wing, flares or beams still there in the next battle, by day.

181. **A trail from every engine** (release 2, 25 December 2026; the owner: "i want the air battles to be grand and epic feeling", "how about vapor trails for bombers at high levels", "make it
   realistic and cinimatic feeling"; the row "flyGrandTrails", "Vapor trails from every engine"). (Items 174 to 180 are two other threads' and come with their branches.) The kit's contrails (item 64)
   are a strip a piece in a room of 2,000, made for a few fighters: a box of 48 bombers with kilometres of trail behind each would want tens of thousands. Here a trail is the line of places its aircraft
   has been, and one ribbon is drawn through them (Battle/AirVapour, engine-free; Battle/AirBattleVapour.cpp puts it in the scene).
   - **Calm, so that the aircraft are what the eye goes to** (the owner of the first ones, 25 December 2026, 13:49Z: "i think the vapor trails are cool but kinda distracting"). The first ones were four hard, solid
     white lines an aircraft, whole 50 m behind her: a box of dark bombers sat on a wall of white. Now each trail is seen through (Look::Ice, 0.18 of a solid one), has no edge (the chip's Body), begins 45 to 80 m behind the
     engine and is whole only 320 m farther on, thins out from an eighth of its life on, and a raid of more than twelve bombers shares the white of twelve among them (Look::Crowd, Trails::Share: each has by the root of
     their number less, 0.5 at 48).
   - Each engine draws a thin line, no two alike in where they begin and how much is in them. Within some 350 m the lines of each wing are drawn into that wing's tip vortex, four become two; within one kilometre
     the two run together into one lumpy band that spreads, sinks some 65 m and wanders with the air. It hangs 28 air seconds in dry air, 60 in damp (the day's cloud cover), four to five kilometres behind a B-17.
   - A fighter leaves one line, and it stays where he flew: turns stand in the sky as curls.
   - A raid met on its way has its trail behind it from the first picture. A trail ends where its aircraft falls, and thins out there the longer the air has had it.
   - It is lit as a round thing, in its material alone (M_AirVapour, unlit, two-sided; Battle/AirVapourChip.inl is its text, and the cloud's test runs the same): bright toward the sun, blue in the shade,
     burning white where the eye looks toward the sun through it. Near the eye, where it is dense, its lumps stand out as on a rope, the side away from the sun is dark and the seam between
     two lines darker still; far off, where it is thin, that evens out. Its lumps are a sheet made by arithmetic at the first battle that needs it (256 by 1,024): no picture in the repository.
   - The whole sky's trails are one mesh of one section, at most 9,000 quads (up to 2,300 over Bremen), laid each frame on a worker thread between Draw and the frame's end: 0.2 to 0.8 ms a frame there on the average, 2 at the most
     in the cloud, 0.04 ms on the game's own thread. The Mac's price is not known yet.
   - Near the eye it fades (from 55 m), so that no trail is ever a sheet over the lens (item 150).
   - It forms at the day's own trail height, as before (AirFeed::TrailHeight: 4,600 m over north Germany in winter, 7,600 in summer), and nowhere lower.
   It needs flyVapour on, and M_AirVapour, which Tools/build_content.sh makes where it is missing (TC_REBUILD: nothing the first time, M_AirVapour after a change of its text, as on 25 December 14:00Z; no Mac had it before that). Without the material the log says so and
   the kit's contrails are drawn. With the row on the kit's are not drawn as well. Off: -TheaterAirNoGrandTrails (item 64's contrails, to the byte). For a run: -TheaterAirGrandTrails.
   To try by eye: tc.Battle.TrailBright and tc.Battle.TrailThick (1 as drawn).
   **Trap for whoever flies the show in a loop of its own** (item 180's StraightOn): the places are taken after each S.Show.Advance, so `TrailsFly();` belongs behind every such call; without it a trail has one
   straight piece over what was flown there.
   Which raids trail at all is item 182's. The log: "Air battle: "Vapor trails from every engine" (flyGrandTrails) on: from 4600 m up, each hangs 60 s"; with nobody to trail that day, from 0 m up.
   Tests: air_vapour_test (made-up aircraft, the sheet, the chip's text, every recording, the scene's side).
   Look for: over Bremen in December, from the opening on, clear air behind every B-17, then soft white lines that join into a pale ribbon and are gone some kilometres back, and faint curls where the fighters turn. Wrong: white so dense that a bomber in front of it is
   lost, a line that starts at the wing itself, a ribbon with a hard edge or one that turns with the camera like a card, a zigzag or a gap in it, trails in front of clouds that lie nearer, black trails, a square pattern in them, or fewer
   pictures a second than with -TheaterAirNoGrandTrails.
182. **A raid drawn as high as it flew, and not every raid high** (release 2, 25 December 2026; the same ask, and of the calmer trails of item 181 "the new vapor trails looks much better", "dont always have them on, only a high level
   missions or some groups of bombers higher than others"; the row "flyHighRaid", "Bombers at their real height"). The rules start every raid in the middle one of their three bands, 4,500 m, whatever
   flies it; trails form from 4,600 m up at the lowest: no bomber ever left one, in eleven recordings not for one second. Now a raid by day on a target on land is one of three kinds (Battle/AirHeights.h, Level):
   - **a high mission**, one in four: at the height such bombers flew (AirHeights::FlownAt, with the record it is from): the B-17 at 7,900 m, the Lancaster at 5,900, the He 111 at 5,200, the SM.79 at 5,400, the G4M at 7,300, the G3M
     at 6,400. All of it trails, and so do the fighters up there;
   - **a mixed one**, three in ten: at the same height just under the air that keeps a trail, its high squadrons (the box's three flights stepped up on the lead's right, 9 of 24) flying 300 m, 1,000 feet, over the rest and alone
     trailing, with the fighters above them (AirShow::Group::StepUp, TightSlotOf; the trails whole within 120 m of that air's floor instead of 600, Show::TrailWholeM);
   - **an ordinary one**, all others: half as far over the rules' band (the B-17 at 6,200 m) in dry air. Nobody trails, fighters neither.
   Which one is by the battle's title, date and place (AirHeights::NumberOf), so the same battle is the same kind every time it is opened; no dice of the scene's move. The day's height for trails (AirFeed::TrailHeight) is kept to: where
   it is over the raid, none is a high one, so nobody trails in a warm sky. A fight for the sky alone is a high one, drawn at 7,000, one time in four, else at 5,750. A raid of light or medium bombers, a strike on ships, a raid on troops
   and a night raid keep the rules' heights, and nobody trails over them.
   - Everything in the battle goes up by one rising curve: the ground stays the ground, what was above stays above, a climb is a climb.
   - Looks only: the bands, the odds, every number on the screen and the clouds are the rules' own (Group::CountAlt), and the battle ends the same.
   - With it a bomb falls longer, by the root of the height (a third over Bremen). While only the bombs fall the clock runs so much quicker still (BombEye::SetFar, Raise::FallsLonger; with the row off 1, nothing
     changes): the bombs ridden down over Bremen take 47 real seconds from release to the last look at x1, for 44 from the rules' height; without it 53. At the bursts the clock is the player's own, as before.
   - The city is seen from farther up: the look back at it burning from 8.2 km for 4.7, seven of its eight fires in the picture.
   Off: -TheaterAirNoHighRaid. A run of one kind: -TheaterAirRaidLevel=high, mixed or ordinary. By their own number the recordings are: Content/Data/AirBattles/bremen-b17 a mixed one, Tools/air_show/data/bremen-b17-1944 a high mission,
   lancaster-day and he111-1940 ordinary ones. TC_REBUILD: nothing. The log: "Air battle: the raid is drawn at 7900 m, its high squadrons fly over the rest and trail"; over ships and troops "no high mission".
   Tests: air_vapour_test (the three kinds over 4,000 raids and every recording); air_bomb_ride_test and air_bail_film_test --high and --mixed; air_box_apart_test with AIR_APART_LEVEL. Look for: on a high mission B-17s far above the clouds
   with their trails, the ground hazy and small; on a mixed one nine of them up over the rest with white behind them and clean sky behind the others. Wrong: escorts or fighters that hang below the bombers they fly with, a height on the
   screen that has changed, bombs that burst in the air, trails on every raid, trails that blink.
183. **The big shots a raid opens with** (release 2, 25 December 2026; "grand and epic", and "why is the bomber movie showing only a few bombers?"; the row "flyGrandOpen", "Grand opening shots"). The opening's
   first shot stood behind the raid's last three aircraft for 5 s. In its place two (Battle/AirGrand, in AirDesk::Flyover::BeginGrand):
   - 7.5 s: from 25 m beside one bomber of the raid's sunny side, her crew in their windows, away ahead and up without a cut until every bomber of the raid is in the picture with its trail behind it. The eye flies with
     the raid; its distance grows by the same share each second, so that the box is felt to grow; another group of bombers within 4 km is held too.
   - 3.5 s: from 185 m under them (a wide formation from farther down), over the clouds, looking up as they come over, through a wider lens (68 degrees).
   The target's shot and the third follow as they were, 6 s later: whoever asks when the raid's part ends asks Flyover::RaidEnds(), not RaidLong. A raid of fewer than three bombers opens as before. The player ends it with a key as
   ever. Off: -TheaterAirNoGrandOpen. TC_REBUILD: nothing. The log: "Air battle: the grand opening ("Grand opening shots", flyGrandOpen): 11.0 s of the raid, from beside aircraft N."
   Tests: air_grand_test, over every recorded raid. The picture run's 00-flyover-raid (at 3 s) is taken in the middle of the first shot.
   Look for: at Bremen a B-17 filling the picture, then the whole box. Wrong: a wing through the lens, a bomber that changes its look as the eye draws away (its far shape taken too near), a jump, or some of the raid
   outside the picture as the shot ends.
184. **Every aircraft drawn** (release 2, 25 December 2026; the same question; the row "flyFullRaid", "Every aircraft drawn"). The rules draw at most 150 aircraft a battle, all sides together, and let one stand for several beyond that:
   over Bremen 24 B-17s for 48, 233 aircraft shown as 117. On, up to 400 are drawn one for one (src/battle/air/drawn.ts; the 3D game tells the rules before each battle, TC.airDrawn). A bigger battle has one stand
   for two. No count, loss or verdict moves (tests/battle-air-scale.test.ts), nor the numbers on the screen.
   A recording shows as many as it was made with: Content/Data/AirBattles/bremen-b17.json, which the test flights replay, draws 12 B-17s for 48, with this row or without. Tools/air_show/data/grand/bremen-48.json is
   that raid fought with every aircraft drawn: copied into Content/Data/AirBattles/ for a run, `-TheaterAirBattle=bremen-48` plays it.
   What it costs: in the cloud the flight core takes 0.5 ms a frame for 233 aircraft, 3.2 at the worst. The Mac's price for drawing twice as many is NOT known: price this row by itself before it is on.
   Off: -TheaterAirNoFullRaid. TC_REBUILD: nothing; the rules bundle is new (Tools/build_rules.sh). The log: "Air battle: "Every aircraft drawn" (flyFullRaid) on: the rules answer {"drawn":400}".
   Tests: tests/air-drawn.test.ts. Look for: the raid card's 48 bombers, and 48 in the sky.
185. **A crew that bails out, filmed** (release 2, 25 December 2026; "make it realistic and cinimatic feeling", "remember parachutes"; the row "flyBailFilm", "A crew bails out, filmed"). Crews leave by their own hatches and come
   down under real parachutes (item 176), but the strategy camera holds the formations from a kilometre off, where a man is less than a dot. Once a battle it is taken for one crew, in one take (Battle/AirBailFilm,
   AirBattleBailFilm.cpp), 14 to 19 real seconds at x1:
   - beside her: off a bomber going down, a little behind and over her, as the first man drops away behind (2 to 7 s). From the sunny side and low (11 degrees over her) where it can; but **no man is to look as if he fell
     through her fire**, so Begin tries both sides at five heights (Overs, to 54 degrees) and takes the first from which neither of her first two men passes before her flames (PastFlames, from the doors, the wind and where the
     fall's trail starts), and as she rolls and dives the eye rises or sinks round her to keep it so for the next man (RiseClear). A crew who would be seen before them for longer than half a real second from everywhere is
     left alone, and the next one is looked at;
   - with the next man out: the bomber flies on out of the picture, the eye closes in to 25 m as he falls, looks up his lines as they stream so that the silk fills inside the picture, stands 28 m
     off man and canopy, and goes slowly round under him, looking up past him at the rest of the raid (8 s once his canopy is full).
   Only a bomber of whom four or more get out, still going 60 m a second or more over the ground, over the deck with room under her: in a flat spin she and her men come down side by side. One that has slowed by the time
   the next man leaves, or a man already far behind her, is cut to instead. The eye goes with him on springs, so nothing jolts it, and never nearer her than a span.
   Never while the bomb run's eye, the look back or the attacks on ships have the camera, nor with a box 4.6 km or less from the target on its way in, for the bomb run's eye takes it there. Picking a group, a drag or the
   wheel ends it for the battle. Some battles have no such crew, and nothing is filmed: in two of eight recorded raids where a crew of four or more got out.
   It reads Show::Things() and Planes() and changes nothing in the show. It needs item 176's crews (off with -TheaterAirOldChutes). Off: -TheaterAirNoBailFilm; for a run: -TheaterAirBailFilm. TC_REBUILD: nothing.
   The log: "Air battle: a crew bails out, filmed: begins at air 714.5 s (bomber 19, 7 men)." and "... over at air 723.0 s, 8.5 air seconds, man 1, his canopy seen full."
   To see it soon: -TheaterAirBattle=../../../Tools/air_show/data/bail-soon -TheaterAirBailFilm at x1, hands off the camera: the take begins 45 to 65 real seconds in (sooner where the opening film is skipped) and lasts 19 (cut from
   Tools/air_show/data/grand/bremen-48.json, battle seconds 320 to 365).
   Tests: air_bail_film_test, over every recorded raid at both heights (no man where her flames are for half a second, most in 0.0 to 0.4). Look for: at Bremen (bremen-b17) about 24 real minutes in at x1, the burning bomber large on the right, the first man already behind her, then the second
   man near enough to see him turn over, his canopy streaming out and filling. Wrong: the bomber's far shape close up, a man who jumps from one picture to the next, a wing across the lens, the camera swinging fast, a man
   seen against the flames.
181b. **A first order from the opening film** (release 2, 25 December 2026; the row `flyFirstOrders`, ON for the update after 26 December's by Brian's pick, 25 December 2026 13:58Z, "Add all nine"; it needs `flyClearHud`).
   Item 180 takes the player from the film into the fight, so there was no moment for the one order that decides it: height. Bombing raids flown in the cloud
   were won 76 times in 100 with the fighters sent high from the start, 66 without; for the defender 50 against 33 (1,176 raids or more for each figure). Now the film has one button on the picture's
   lower edge, SEND YOUR FIGHTERS HIGH (U, or a click on it), and runs on: any other key or click takes command as before. His word is kept
   (`AirFirstOrders::FirstWord`) and carried out after each step of the show, the hidden ones under the blink too (`AAirBattle::FirstWordStep`): each
   fighter squadron is sent up once, as soon as it flies, while it can still be above them in time; one that would be caught on the way up stays as it
   is. As they meet a note says what came of it. Nothing waits for the answer: a first form of this row held the sky for up to 20 seconds and was
   never in his game. The film asks nobody who has no fighters, and never in a recording.
   **It stands from battle to battle** (26 December 2026; the air tester: a defender's raids won 55 of 72 with the word, 36 without, and who skips the film never
   sees its button): once given it is kept in this Mac's settings (`TheaterCommand.AirBattle`, `FightersHighFirst`), the next film opens with YOUR FIGHTERS GO HIGH,
   AS LAST TIME, it is carried out as the film ends or is skipped, and a note says so; U in the film takes it back, for good. A run with
   -TheaterAirFirstOrders neither reads nor needs what was kept, so it begins alike every time. Draw it: film=1 lasttime=1.
   Tests: Tools/air_screen/first_orders.sh (who is asked, who is sent and when, and that every step of the show is followed by it); Tools/air_screen draws it
   (rows=flyClearHud,flyFirstOrders live film, word, press=u).
   Off: -TheaterAirNoFirstOrders. In a run nobody watches: -TheaterAirFirstOrders, with Tools/air_screen/first-orders.steps.txt. The log: "Air battle: his word in the
   opening film", "1 of his fighter squadrons sent up at battle second 1.2, on his word in the film: they climb".
   Look for: the button read at a glance and not in the way of the film; after U the film still running; the fight opening with his fighters above
   and their dive. Wrong: the film ended by U, or the note saying they come from above while they are seen climbing.
   Before the battle, on the campaign's raid card (row `flySendEscort`, ON by the same pick): the staff proposes the bombers alone, so the raid he flies
   without looking further is lost nearly always. Above FLY THE RAID the card says what his fighters in reach would change, in its own two forecasts, and
   SEND FIGHTERS TOO adds them all (Rules/campaign-bridge.ts `raidEscortOf`, tests/raid-escort-offer-r2; CampaignHUD draws it; Tools/air_screen/send-escort.steps.txt).
   After it, on the result's card (row `flyOrderWords`): where the day went badly (a loss or A NARROW VICTORY; a win stamped A VICTORY has no lesson, as on land), NEXT TIME gives one thing to do better, taken from his orders and the dives
   told (`AirNextTime::Ledger`, `Tip`): bombers alone, half his fighters low or sent away from the bombers, a climb with the fight on, the film's button passed
   by, a defence he only watched. Each stands on 392 test raids or more; where nothing he did is known to have cost him the card says nothing.
   Tests: Tools/air_screen/next_time.sh; Tools/air_screen draws it (rows=flyClearHud,flyOrderWords live card at=9999, gave=<order>;<order>).
199. **One going down that hits another** (release 2, 25 December 2026; the owner: "if a plane is spiring out of of formation and going down it can hit and take down another plane", "have the other planes aware and try to avoid if
   possible", "but have the physics be real that they can hit each other", "enemy planes going down can take out bombers to if they cant control it"; the row "flyCrashes", "Falling planes can hit others", shipped on). Until now a falling
   aircraft was steered round the rest (item 94), and a bomber "struck by a falling aircraft" was only words.
   **The rules** (switch 'crash', src/battle/air/crash.ts; told as a battle opens, AirRulesArgs): each way down out of its pilot's hands is flown through the box step by step; where wing or fuselage of the one touches the other's, that
   bomber's crew has the time it takes to see it and pull; one who is not clear by then is lost too, told as a loss of her own ("struck", with the loss that struck her). No chance is written down for it anywhere. Over 240 raids: one
   or two struck in most, 3 to 4 in 100 more bombers lost, the winner hardly ever another.
   **The show** (Show::SetCrashes, Battle/AirShowCrash.inl): which of the drawn bombers fall is the scene's, by whose guns were on them, so the two are brought together here:
   - the one to strike is one that comes near a bomber of that box by itself (Strikes, StrikesEasily); where none does yet, the loss waits for one, 36 air seconds at the most, a minute for a fighter, whose pilots press in meanwhile;
   - her way down is laid to the bomber and the moment that ask the least of it, clear of all the others (EasiestMeeting), and bent there a little all the way (BendToMeet): 1 to 15 m/s2, 28 for a fighter; a fighter keeps the way it had
     when it was hit (bCarry) and does not drop like a stone;
   - the two touch, airframe on airframe (MeetNow), and go through one another step by step (Grind; the owner, the same day, of the first film: "when the bomber hits the other bomber it should have ripped off the wing not the tail", "use the
     physics to make it realistic", "that german fighter should have ripped through the middle of the bomber in half"). Each is a fuselage and a wing with a weight along them (Hulk). What they meet with is the energy of the two weights at the
     speed the one goes past the other; it is spent, by the metre, tearing whichever of the two parts is the weaker where they touch, and both are slowed by it. A part torn through goes: a wing cut, or snapped by a blow across it, a fuselage
     cut in two behind the wing, a tail; a fuselage torn a quarter through does not hold either. So one that comes down on a wing takes that wing off, a fighter diving into a fuselage goes through it, she breaks in two and it blows up a few
     metres on the other side, and two bombers spring apart instead of going down inside one another. The weights are the aircraft's; what a kilogram of torn metal takes (20 kJ) and how much stronger the wing's middle and weaker the rear
     fuselage are, are estimates, said so there: no measured figures were found;
   - two bombers do not go down side by side as one either (26 December, found by the air battle tester in the film collision-physics.mp4, and in the game's own scene the same: they came apart at 3 m/s, one before the other in the picture for
     three seconds, with nothing to see where they touched). What was pressed together springs apart at 19 m/s, and the air takes them from one another, at 9 or more, until they are 16 m apart skin to skin (SpringTo, PartBy, ApartTo; by eye). Over
     sixteen runs of the recorded raid their middles are 32 to 52 m apart two air seconds on, before it 25 to 45;
   - and as they tear at one another it is told (FxKind::Tear, 20 times an air second at the most, at two places): the scene lays torn skin, dust and, from a wing, petrol along what gives (AirHit "tear", Content/Effects/battle-fx-air-tear.json, laid
     with the row alone; TheaterFxCore StrikeFilm's Row). Most of the sheets are a hand wide, a few as wide as a door, the dust thin;
   - so that the blow can be told, a bomber's way down is laid to a wing or the fuselage of the other rather than to her nose or tail, a fighter's across her middle rather than along her;
   - nobody is seen to jump into it or out of its fire (item 185: nobody comes to harm in the picture): a fighter's pilot is out 1.2 air seconds before the two meet; the crew of a bomber coming down jump before that or 1.6 after; those of one
     that is struck stay 1.6, and those of one cut in two 3, till she has fallen clear, and leave the half they are in (JumpBefore, JumpAfter, LetClear). A canopy may open that much after the battle's own time;
   - every other bomber's pilots see what comes down at them 3.5 air seconds off, after the time it takes them (WatchFallers, PickDodge, FlyDodge): they bank to 38 degrees at the most and pull away, up to 24 m, and slide back.
   A loss that finds nobody (one in 40, a fighter's where the box is nearly gone) is shown as an ordinary one.
   Off, the show is as it was to the last byte (every aircraft and effect of nine battles compared). The flight core costs about 0.1 ms a frame more in the cloud; the Mac's price is not known. Off: -TheaterAirNoCrashes; for a run:
   -TheaterAirCrashes. TC_REBUILD: nothing; the rules bundle is new (Tools/build_rules.sh). A recording made without the switch has nobody struck, and only the pilots who get out of the way: to see one,
   -TheaterAirBattle=../../../Tools/air_show/data/collide/bremen -TheaterAirCrashes (three struck: about battle seconds 356, 379 and 383, give or take a few seconds by the frame rate; the second by a fighter).
   The log: "Air battle: "Falling planes can hit others" (flyCrashes) on: ...", and in the rules' answer "crash":true.
   Tests: tests/battle-air-crash.test.ts; air_collide_test (also: a hit on a wing takes that wing, a fighter into her middle cuts her in two, two bombers come well clear of one another, their tearing is told); air_box_apart_test with AIR_APART_CRASH=1 (nobody else within 25 ft flying, 20 ft falling). Look for: a B-17 rolling down onto the next flight, the wing of the one below
   folding off where she is hit, the men beside them standing on a wing to get clear. Wrong: a falling aircraft that turns toward another like a missile, two that touch and fly on, a bomber that jumps aside.
201. **The first attack, filmed** (release 2, 25 December 2026; the owner: "i want the air battles to be grand and epic feeling", "make it realistic and cinimatic feeling"; the row "flyClashFilm", "The first attack, filmed", on since his card of 25 December, "Add both close-ups", for the update after 26 December's).
   The moment a raid turns on, enemy fighters going in at the bombers, was a few dots from the strategy camera, a kilometre off. Once a battle the camera is taken for it (Battle/AirClashFilm, AirBattleClashFilm.cpp), 8 to 31 real
   seconds at x1, in up to four takes:
   - **in with the first**: 27 m behind a fighter as he goes in, the formation growing before him (2.6 to 5 air seconds);
   - **beside the bomber he comes at**: off her far side, she large in the picture and he beyond her, larger and larger, his guns firing, until he rolls away under her; held a moment longer. Where he has brought her down she is
     watched as she goes, until the first of her crew leaves her: a crew that bails out, filmed (item 185), may begin there;
   - **in with the next**, where another goes in soon after: behind him until he has fired and rolls away, or she he goes for is out of the picture;
   - **along the bombers**: a cut to the side of one of them (of the six nearest her, the place with the most of the others beyond her, seen from a little below against the sky), as they fly on through the flak, for 3.1 air seconds.
     (The first draft had the eye slacken behind him instead and drift up to them: drawn, it was eleven seconds of looking down on small bombers.)
   Only for a formation of five bombers or more, where someone is truly going in at one of them (his way passes her within 350 m). From beside her the eye tries three distances, six heights and six ways round, and takes the
   first with the sun behind it, no cloud between and no other aircraft near.
   Nor is a place taken in the smoke of a bomber who burns, hers among them (Battle/AirLee.h, 26 December 2026: item 212 has the measure): over Alsace the eye was put 62 m behind a burning Heinkel, 13 m off her path, and there was nothing but black smoke
   in the middle of the picture for four and a half seconds, she inside it. Now it stands abreast of her, and the same smoke streams off behind her across the picture.
   Where he sets one of her engines on fire and she flies on, it is mostly the one on his side, and the eye is off the other: her own body hid the fire in four of the five recorded raids where it happened (26 December 2026). So once he is past
   the eye goes over her back, or under her where that is nearer or the only way that is clear, to 30 degrees round her in 2.2 air seconds (FireHigh, FireS): the burning engine comes up from behind her body, its smoke streaming off across the
   country far below. It stays until 3.8 air seconds after it set off (FireStayS), eight beside her in all at the most (FireMostS), and she is held a little before the middle of the picture, her smoke behind it (SeeFire; where on her she burns is
   Show::PlaneOut::Burns).
   Never while another shot has the camera, nor with a box 4.6 km or less from the target on its way in. Picking a group, a drag or the wheel ends it for the battle. The clock keeps the player's pace meanwhile ("THE FIGHTERS ATTACK").
   Nor is it begun while the crew of a bomber going down is about to jump and theirs is still to be filmed (item 185; AirBailFilm::Waits, Show::CrewsToLeave): fighters go in again, those men jump once. (Over Bremen it began as such a bomber fell
   and had the camera as her crew left, and the battle had no other: found with the three films on together, 26 December.)
   Behind him the look leans from him toward her, so that both are in it: 17 degrees off him at the most, and 12 up or down (HimOff, HimUnder: the picture is wider than high). By the first alone one who came up at her from below slid out at
   the bottom of it for three seconds (the Lancasters by day, 26 December).
   It reads Show::Planes() and changes nothing in the show. Off: -TheaterAirNoClashFilm; for a run: -TheaterAirClashFilm. TC_REBUILD: nothing.
   The log: "Air battle: the first attack, filmed: begins at air ... s, behind fighter ... as he goes in at bomber ...", "... beside bomber ...", "... in with fighter ...", "... along the bombers, off bomber ...", "... over at air ... s".
   Tests: air_clash_film_test, over thirteen recorded raids at both heights, and the scene's side from its source; air_films_together_test, with items 185 and 202 on beside it. Look for: the near shapes of the fighter and the bomber (no far shape close up), his tracers going past the lens toward
   her, a wall of bombers against the sky as it ends. Wrong: a wing across the lens, the camera swinging fast, the eye inside a cloud, a fighter who only flies past.
202. **A collision, filmed** (release 2, 25 December 2026; the owner: "if a plane is spiring out of of formation and going down it can hit and take down another plane", "use the physics to make it realistic"; the row "flyCrashFilm",
   "A collision, filmed", on since his card of 25 December, "Add both close-ups", for the update after 26 December's).
   Where one going down strikes another (item 199) the strategy camera, a kilometre off, shows a few dots that touch. Once a battle the camera is taken for it (Battle/AirCrashFilm, AirBattleCrashFilm.cpp), 6 to 13 real seconds at x1, in one take:
   it flies off the side of the bomber about to be struck, she large in the picture and the one who comes down at her in it too, from 1.3 to 2.9 air seconds before they meet; and stays with what is left of her for 3.4 more, or until the first of
   her crew has left her: a crew that bails out, filmed (item 185), may begin there. The eye tries three distances, eight heights and eighteen ways round her, and takes the one that has them both with the sun on her, no cloud between, nobody
   near and nothing across his way down.
   One less than 28 m across, a medium bomber or a fighter (SmallM; 26 December 2026), is filmed from 50 m where a Fortress is from 80, and her wreck was out of the picture before the eye had turned after it, a second or two of it nothing but sky
   (a Heinkel over London, a Wellington over Berlin; the row had only ever been tested with Fortresses). The eye goes down with a small one's wreck nearly all the way, also past the next in the formation as long as that brings it no nearer to her
   than staying would, slowing to a stop where it would; and the shot is over as her wreck nears the edge of the picture. The wreck is in it on every frame, and the eye turns 9 to 12 degrees a second for 25 (20 where it had to stop). Fortresses and Lancasters are filmed as before, to the byte.
   Who strikes whom is the show's own (Show::CrashesToCome only tells it), and nothing of the show is changed by being watched. It needs the row "flyCrashes". Never while another shot has the camera, nor with a box 4.6 km or less from the
   target on its way in. Picking a group, a drag or the wheel ends it for the battle. The clock keeps the player's pace meanwhile ("ONE OF THEM IS OUT OF CONTROL", then "A COLLISION").
   Off: -TheaterAirNoCrashFilm; for a run: -TheaterAirCrashFilm -TheaterAirCrashes -TheaterAirBattle=../../../Tools/air_show/data/collide/bremen. TC_REBUILD: nothing.
   The log: "Air battle: a collision, filmed: begins at air ... s, beside bomber ... as ... comes down at her.", "... they meet at air ... s.", "... over at air ... s".
   Tests: air_crash_film_test, and the scene's side from its source. Look for: her near shape before they meet and her torn one after, the torn part drifting off in the picture. Wrong: the eye swinging fast, the one who falls shown only as he
   hits her, a wing across the lens, the camera staying with an empty sky.
210. **The camera looks into the fight** (release 2, 26 December 2026; the owner: "i want the air battles to be grand and epic feeling", "make it more realistic, and dramatic battles"; the row "flyFightView", "The camera looks into the
   fight", on for the update after 26 December's, switched on for him overnight on his "Don't wait on me for a yes"; he may drop it).
   Picking a fighter squadron holds the camera close behind one of its aircraft, looking wherever she is flying: on the Mac's own pictures of 25 December two fighters and empty cloud, with hundreds of aircraft in the air. With the row on
   the camera goes round her to the side with the most of the battle behind her (Battle/AirView, AirBattleView.cpp): every aircraft and ship in the picture counts by how large it would be there, the sun in the picture takes a little off, and
   going far round costs a little. It starts there at a cut, then drifts with what it looks at (3 degrees a second at the most) and goes round (9 at the most) only where another side has shown 1.6 times as much for 4 seconds, not again for
   15; sooner where all but nothing is behind her. Which of the squadron it holds (AirHold) counts by the same: the one with the battle behind her.
   His hand on the camera, a drag or letting go of a locked aircraft, ends it until the next squadron is picked. A bomber group is seen as before, from behind along its trails (but for where item 212 begins on one); so are the films' own shots, the ships', the guns' and the parachutes'.
   And the fighter held stays in the picture (AirView::Keep, 26 December 2026, the film critic's sheet of that day, find A14: "the nearest fighter slides behind the caption and out of the picture"). The look is on the middle of her and those about her,
   and she herself, who turns hardest, was out of the picture 6 to 16 % of the time over eleven recorded raids and out of it or at its edge 12 to 29 %. Past the inner half of it the look now goes along with her, softly: 0 to 2 % and 1 to 7 %, and at four and ten
   times the pace a third to a half of what it was. Over to another of her squadron it goes at a walk; whole at once on a cut. Nothing of it over a formation.
   Off: -TheaterAirNoFightView; for a run: -TheaterAirFightView. With the row off AirHold's sums are the same to the byte. TC_REBUILD: nothing.
   The log: "Air battle: "The camera looks into the fight" (flyFightView) on: ..."; each going round at Verbose.
   Measured over thirteen recorded raids, a fighter squadron followed from start to end: the middle count of aircraft twelve pixels or larger in the picture went from 2 to 10 over Bremen, 4 to 25 in a raid of a hundred, 8 to 42 over London; the share
   of the time with two or fewer from 70 % to 20 % and mostly under 11 %. Strikes on ships as before (the ships fill the picture already). Nought to five times round a battle.
   Tests: air_view_test. Look for: bombers and other fighters behind her within a second of picking her. Wrong: the camera swinging fast or back and forth, coming round after he has moved it himself, the sun straight in the lens.
211. **Rough air** (release 2, 26 December 2026; the owner: "make it more realistic, and dramatic battles"; the row "flyRoughAir", "Rough air and close bursts rock the planes", on for the update after 26 December's, switched on for him overnight on his "Don't wait on me for a yes"; he may drop it).
   The core flies each aircraft along a clean line, and a heavy shell bursting thirty metres off a wing left her as level as on rails. With the row on something is laid over her where she is DRAWN (Battle/AirRough, AirBattleRough.cpp):
   - **the gusts**: swells of rising and sinking air, 78 to 940 m from crest to crest, that stand in the sky while the aircraft fly through them. So one lifts, and the one 240 m behind her lifts where she did, a second or two later: it runs back
     through a formation as a gust does through corn. A bomber is lifted or sunk half a metre in the middle and a metre now and then, and rolled up to two or three degrees; a fighter half of it; a little more about the clouds' tops than high over them;
   - **her pilot's hands**: a slow swing about her place, each her own;
   - **bursts**: a heavy shell within 75 m, or an aircraft blowing apart within 160, shoves her away from it (2.2 m at the most) and brings up the wing on its side (one 25 m off by some thirteen degrees, one 40 m off by eight); she is fought back level in some six seconds. (The first drafts
     tipped her by six and nine: drawn, neither was much to be seen.) A light shell is a puff to her.
   All of it together never takes her more than 2.6 m off her place or 18 degrees off her level, so that nobody in close order comes near another; half of it on the bomb run, a third where she is hauled round hard, none falling, on the ground or
   under 80 m. Her guns' flashes, her smoke and what strikes her are played on her as she is drawn (Carry); what is out in the air stays there. The flight core, the rules and who is hit know nothing of it.
   Off: -TheaterAirNoRoughAir; for a run: -TheaterAirRoughAir. Off, each is where the show has it, and nothing of it runs. TC_REBUILD: nothing.
   The log: "Air battle: "Rough air and close bursts rock the planes" (flyRoughAir) on."; at Verbose each burst that throws somebody.
   Measured over fifteen recorded raids: lifted or sunk 0.46 to 0.52 m in the middle, 1.05 one time in twenty; no two brought more than 2.6 m nearer to one another; 95 to 661 shoves a battle.
   Tests: air_rough_test. Look for: a wave running back through the box as it flies, a bomber heaving as a shell bursts beside her and coming back. Wrong: one that jerks, all of them bobbing together, smoke or guns' flashes beside the aircraft they
   belong to, one shaken as she stands on the ground.
212. **The camera goes about the battle** (release 2, 26 December 2026; the owner: "i want the air battles to be grand and epic feeling", "more realistic, and dramatic battles"; the row "flyRoam", "The camera goes about the battle", on for the
   update after 26 December's, switched on for him overnight on his "Don't wait on me for a yes"; he may drop it).
   Eleven whole raids were played through with the hands off the controls: each film of a moment (items 163, 185, 201, 202) plays once, and between them the picture was one formation from one side for one to six minutes on end, ten in the biggest.
   With the row on and nobody's hand on the mouse or a key for ten seconds, the picture is cut to another place in the battle for some 4 to 10 real seconds, once or twice, and back to where he had it for 13 (Battle/AirRoam, AirBattleRoam.cpp):
   - **beside** one of a formation, the others beyond her and the fighters going through them; a formation flying **past** a place in the sky; the **whole fight** from some way off; **behind a fighter** after another or going in at a bomber; the
     **two of them** from the side, he with his guns on the other; and **with one that goes down**, as she falls away;
   - never the same twice running, the kind longest not seen first, the place with the most to see in it (each aircraft counts by how large it is there, a fighter for 2.2 bombers); a fall whenever there is a new one, and none twice. Where the
     aircraft it is beside or behind is shot down, the next shot is her fall;
   - a **fight between fighters alone** is seen from beside one in the thick of it, 50 to 100 m off him, the others beyond him: they are half as large as bombers and strewn wide, and from some way off the whole of it was specks in an empty sky (the
     tester, 26 December 2026: 23 such pictures; over 60 raids 152 real seconds with nobody of 60 pixels in them, now next to none). The whole fight about bombers has for its middle those of them at one height (LevelM), and is not begun where nobody will be 60 pixels large. Two from the side only where he stands 90 pixels large, and a chase that would be over in a moment counts for less;
   - where his own picture has stood twice as long as it should, for want of anything else, the last kind will do again, one bomber by herself is enough to go beside, and less to see is enough (AnyWorth);
   - none is begun with his bombers within 3,350 m of the target and their bomb doors still shut: the bomb run's eye takes the picture at some 3,000, and would cut it off after a moment;
   - the eye keeps clear of every other aircraft, the ground and the deck of cloud, draws aside for one that comes up on it, and ends a shot in which there is next to nothing left to see.
   Any movement of the mouse, a button or a key gives him back his own camera on the next frame, where and as he had it; then it waits twice as long, and after the third time it lets him be for the battle. A line says so once a battle. It
   comes after everything: never while another film, the bomb run's eye, a card or a question has the picture, nor with a squadron in his hand or followed, nor while a crew is about to bail out whose film is still to come. The clock is his: a
   shot of this neither holds it back nor hurries it.
   **His own picture of a formation** begins from the side with the most of the other side's fighters about it (AirView::Told::bBox: as they will be over the next five seconds; a fighter near him counts for three), where it was always the same
   side; it stays there, does not go round, and from the first time he turns the camera himself the way he looks at one is his for the battle. And of a formation that flies in two parts, some of its squadrons 300 to 400 m over the others (as the row
   flyHighRaid draws them), it holds the larger part (AirHold::Told::bPart: those within 5.5 spans of one another by way of others between them; it keeps to the part it holds until the other has half as many again): with both in it the eye stood 830 m
   off, with clouds in the middle of the picture and specks at the top and the bottom of it; now 450.
   **Where they fly too loose for that** (the tester, 26 December 2026, eleven battles from saved wars: by night the middle of the picture was empty dark 49 % of the time over Berlin, 99 over Albania, 19 over Luxembourg; and over Berlin a lone
   fighter was held for 44 s with nine bombers up) the look is on ONE of the bombers, 100 pixels of 1920 large, the others about her where they are (AirHold::Alone): the one with the most of the others in a picture of her (About). It stays with
   her until she is lost, until nobody has been about her for four seconds while another has company, or until three have flown near one another for four; over to one who wasn't in the picture is a cut. Bombers strewn too wide to be a formation at
   all (never three within 450 m) count each by herself for more than any duel. Nobody in the middle of the picture now: under 1 % in all five night raids. By night (Group::Dark), row or no row, the lead lost and the next with company miles down
   the stream is a cut: over Baden the picture raced 8 km in two seconds, 496 pixels in one frame.
   **It goes over less often**: in a sky of fighters alone a duel is held for twelve seconds, not four, and from a formation to a fight elsewhere only once that has been better for eight, not four (AirHold::FightS). Changes over Luxembourg 23 for
   41 in 519 s, Semarang 37 for 56 in 671, Calais 19 for 23 in 496. His eye on the lone fighter who is lost still goes over at once.
   **It stays with one end of a long line**: torpedo planes fly home from a strike in a line abreast, thirty of them 120 m apart, and as many are about any of them as about the next, so the thickest part of the formation was now at one end, now at the
   other, and the look ran up and down four kilometres of it (the strike in the Atlantic, its first flight under this camera, 26 December 2026: 308 pixels from one frame to the next). The middle stays with the one it was found about while three quarters
   of the most are about her (AirHold::MidKeep), and she lost, goes to the nearest to her: 21 pixels at the most, 5 cuts for 12, nothing of 60 pixels in the picture 9 % of the time for 33.
   **It goes where the guns are firing** (AirRoam::Press, 26 December 2026): over 23 recorded raids 69 in a hundred of its pictures beside a formation, and 68 of one that flies past, had no gun firing in them. The bombers with an enemy fighter going in at them, who
   will be within 600 m in 2.6 air seconds, and those within 160 m of them, are looked at first now, and a picture of them counts for up to twice as much; and an attack about to begin is gone to from seven seconds of his own picture on, not thirteen. With fire in
   them: beside a formation 41 for 31, flying past 43 for 32, the whole fight 45 for 41, and a quarter more chases; where nobody fires in the picture, in most cases no gun was firing in the whole sky.
   And with nobody at the bombers it goes to the fighters first (PressSome, the same day, the film critic's find A13: "the whole fight" was calm bombers with not a gun firing): behind one who is after another, or the two of them from the side, before beside a formation,
   ahead of it or about it. Over twenty raids a fifth of its pictures were calm bombers, no fighter in them and no fire, now a sixth; the rest of those are while nobody is fighting anywhere. Tried and left out, each worth nothing: looking further ahead for an attack
   (five air seconds for 2.6), a fight between fighters for "the whole fight", and leaving a calm picture early for an attack that begins elsewhere.
   **It stays out of the smoke** (Battle/AirLee.h, 26 December 2026): a bomber on fire who flies on leaves black smoke along her path, and beside a formation over Bremen the eye flew ten metres deep in it for eight seconds, two thirds of the middle of the
   picture black. Measured over 11 raids full of burning bombers: 10 to 20 m off her path and less than 100 m behind her it hides two thirds of the middle of the picture, from 20 m on next to nothing. So no place is taken within 24 m of the path of one who burns
   (and 4 more for each 100 m behind her), for the four air seconds until it has thinned, whoever she is; but for a fall it goes down with (Down), whose smoke is what there is to see. It is rare: before, 22 in some 35,500 half seconds of 34 raids were hidden, and
   nine of those the first attack of one raid; after, none stays hidden for two seconds.
   **Down with dive bombers it cuts** (AirHold::OtherAways; found and mended by the thread that tests the air battles, 26 December 2026): a group of them is strewn over two kilometres of height, and within one group nothing cut, so when those it was on went down on
   the ships the picture swept 1.9 km across an empty sky in a second and a half (the China Fleet, March 1944; 11 such sweeps in 48 strikes). With none of those it was on a frame ago in it, and their middle more than one and a half times its own distance away, it is a cut.
   **In a battle of fighters alone his own picture is a glance** (SpecksHomeS, SpecksAnyS; 26 December 2026): the strategy camera shows a squadron of fighters with the most of the fight about it, from some 200 m, 60 to 100 pixels of 1280 the largest. Painted, a
   sweep over Luxembourg from start to end, its second half was that picture for 26 seconds in 33, and up to a minute on end where it was cut from one squadron to the next each twelve: nothing worth 2.2 (WorthLeast) was to be found, and thirteen seconds had to pass
   first. With no bomber in the air it stands eight seconds now, and from eleven on any shot will do. Over eleven recorded sweeps: his own 45 % of the time to 39, 60 seconds on end at the most to 27, the largest aircraft in the picture 195 pixels to 238 in the middle.
   **No picture stands for a blink** (AAirBattle::PictureStands, 26 December 2026): 23 recorded raids watched cut by cut, hands off, had 38 pictures of under 2.5 real seconds between two others, 13 of them of half a second or less: a shot had run its time and the
   next one was about to have the picture, or one that could have waited began as soon as his own was back. Now each frame, before any film is watched, it is reckoned how long the picture has stood since it was last cut, whoever has it (AirRoam::Stands):
   - a film that can wait does until that is 2.6 s (StandS): the first attack, a shot of this. A collision does not (made to wait, the one in the recorded raid of the collide test was missed): where one is known to come, some three air seconds before, no
     shot of this is begun any more and the one that is on stays until then (AirCrashFilm::Waits). The look back at the city would begin and waits the same way, and holds the clock meanwhile (S.bLookWaits), or the run home would be cut to black under it;
   - a shot of this or of the first attack that has run its time stays, some seconds at the most, while the bomb run's eye (his bombers within 3,200 m of the target) or a crew who bail out (within four real seconds) are to have the picture at once (bNear). A crew's film
     can only begin in the first half air second after its first man has jumped (AirBailFilm::FirstS to LateS): the first attack's is over as he goes, never later;
   - one that is on stays while the picture goes black for the cut past a quiet stretch (bDarkens), and none is begun before it is whole again.
   Now six such pictures in the 23, none of half a second but two within the bomb run's own eye (Baden), and every film that was there before still is. With the row off nothing of it is stepped, and the films begin as they did.
   It reads Show::Planes() and changes nothing in the show. Off: -TheaterAirNoRoam; for a run: -TheaterAirRoam. Off, the picture is as before to the byte. TC_REBUILD: nothing.
   The log: "Air battle: "The camera goes about the battle" (flyRoam) on: ..."; "Air battle: the camera about the battle: <what>, from air ... s (aircraft ..., ...)." for each; "... his hand, back to his own (...)".
   Measured over the recorded raids, hands off: his own picture stands 13 to 15 s at the most with formations about (30 at Midway), where it stood 97 to 598; over 60 raids, sweeps of fighters among them, never 40. A shot stands 8 to 9 s in the middle, a chase 6.6, two from the side 4.4; hardly one is over within three. An enemy
   fighter to be seen in his picture of a formation: 29 % of the time to 42 over Bremen, 34 to 44 with the Lancasters, 35 to 57 in the raid of the LeOs. One look for a place, once a cut: 1 to 6 ms of the cloud's core, 11 at the
   most in the largest raids (each aircraft's way is worked out once for it, AirRoam::Fliers; before, three times that, for the same shots).
   Tests: air_roam_test (every raid three times: without it, with it, and with his hand on the mouse now and then; no other film is lost to it, no picture stands for a blink between two others), and the scene's side from its source. Look for, on the Mac: Bremen
   from the first fight on, the mouse left alone for two minutes, then moved: the cuts, the fighters going through the bombers, his own camera back at once. Wrong: a hitch at a cut, a far shape seen close up, an aircraft through the lens, a shot
   that goes on with an empty sky, a cut while he has the mouse in his hand.
213. **The sea strikes the ships** (release 2, 26 December 2026; the owner, of ships at sea: "Make the waves dynamic hitting the hull", "So it just isn't gliding"; the row "flyHullSea", "Waves strike the ships' sides", on for the update after 26 December's,
   switched on overnight on the owner's "Don't wait on me for a yes", not picked for air battles; the owner may drop it). The sea battles' row is hullsea; how it works is HULL-SEA.md's.
   Under an air battle a ship swayed by a table (item 171) and the sea met her side in a ruled line, for her wake (item 196) is the only water that moved. With the row on, near the eye:
   - she rides waves: within 3.5 km of the eye they begin to carry her in place of the table, within 2.5 km wholly (Battle/AirHullSea.h, ShareAt, Mixed). She keeps her place, so the waves are asked for where she would have come to by now
     (AirWakes::Fleet::CameOf): she meets them as fast as she steams, and more slowly once she is struck. What a bomb does to her (item 171) lies on top, and the less she rides them the more she has filled, as before;
   - for the nearest within 1.4 km the water at her sides is worked out: the wakes' sheet stands higher and foams there (TellHull), and is then laid again in every picture instead of every few (LayWakes);
   - and on the nearest five within 900 m a thin sheet on her plating shows the water that climbs and runs off (M_HullWash, translucent order -45, over the wakes' -46).
   A raid seen from high up works out none of it. The waves are as strong as the stage's sea is drawn (7.5 m/s where no battle gives it a wind) and run the smoke's way (AirSky::Wind). Its light is the wakes' (LightWakes). Not for ships in harbour, in dock or
   steered, nor for submarines; one that is going down keeps riding, without water on her plating. The code: Battle/AirStageHull.cpp, StageHull.h.
   How she moves against the table, five minutes at 12 m/s: a destroyer rolls 3.0 degrees in the middle for 0.95 and pitches 0.63 for 0.38; a cruiser rolls as before and pitches 0.30 for 0.14; a carrier the same, 0.17 for 0.08.
   Off: -TheaterAirNoHullSea; for a run: -TheaterAirHullSea -TheaterAirBattle=midway-fleet. TC_REBUILD=M_HullWash (the sea battles' own, no other). With M_HullWash missing, a warning and all as before.
   The log: "Air battle: waves carry the ships near you and climb their sides ...".
   Ships at sea are fought over in the recorded battle of Midway only: the campaign settles strikes on ships by the staff (SHIP_KINDS in src/battle/air/ticket.ts), so in play it shows once those can be flown.
   Tests: Tools/hull_sea (a ship that keeps her place rides exactly as one that steams; how the two rides are mixed; the scene's side from its source). Look for: from a torpedo plane's height, white water breaking along a carrier's side and falling back, a
   destroyer rolling beside her. Wrong: a sheet of water standing off her plates or left behind as she leans, the foam jumping at her side, a ship that starts as the eye comes near.
214. **The survivors fly home** (release 2, 26 December 2026; the owner: "i want the air battles to be grand and epic feeling", "more realistic, and dramatic battles"; the row "flyLastShot"; Battle/AirLastShot, AirBattleLast.cpp, AirShow::Show::FlyOn).
   Whole raids played through to the end: with the rules' last word the clock stops, and until now every aircraft hung still in the air for the four seconds before the result's card, and behind it for as long as he read. Now those who are left fly on
   the way they were going, level, at the x1 button's pace, for ten minutes; nobody fires, and nobody is struck down any more. The camera begins close beside the last of his bombers (or of his fighters, or of the other side's where he has none left or
   there is no clear way to go with his), falls back and climbs behind her over 26 s until she and those she flies with are small in the sky, and sinks so that they stand over the card. One with an engine out is the likelier to be chosen; one alone,
   or on fire, only where there is nobody else; one whose squadron is down or out of the battle never, for it is gone from the sky in a moment.
   The smoke of one that burns is behind her from the first picture (SmokeWhole). The run home is hurried through in steps of ten air seconds, and the kit begins a trail anew that was silent for more than half a second: the shot opened beside a burning bomber
   with a stump of smoke at her engines that grew as he watched, as if she had caught fire that moment. Now what she flew unseen, up to 30 air seconds of it, is laid behind her once, at the third move after the hurry (before that the kit still has the old eye,
   and lays the leaner smoke of a far trail). The same wherever else a stretch is hurried through, or a hitch leaps over half an air second. 0.1 to 0.2 ms a trail on the cloud's core.
   It adds no waiting: the result comes when it came. With the row flyStraightIn the shot begins under the black of the run home, which lifts on it. A drag, a zoom or a pick gives him his own camera, over the same flying picture; riding or locked on
   an aircraft he flies on home with that one, and there is no shot. The battle's own time, the desk, the live rules and what is booked stand where they stood: only the show is flown on, on views made up of the last one.
   Off: -TheaterAirNoLastShot; for a run: -TheaterAirLastShot. Off, the show is never asked for more than its last view, and the picture is as before to the byte. TC_REBUILD: nothing.
   The log: "Air battle: "The survivors fly home" (flyLastShot) on: ..."; "Air battle: the last shot, from beside aircraft ..., at air ... s."; "... no last shot: ..."; "... the last shot given up after ... real s: the camera is his."
   Measured over 59 recorded battles, as either side: a shot in every one where anybody is left in the air; she whom it begins beside stays in the picture to the end; it turns 9 degrees a second at the most, and no aircraft comes nearer the eye than 38 m. The way it will go is tried out before it is chosen: one that would have to swing round, making room
   for another, is left for the next best (a sweep in which nobody met had swung at 27 degrees a second). One search for whom to begin beside, once a battle, 7 ms at the most on the cloud's core. In one, a fight of fighters alone, every squadron had broken off by the end: there is no shot, and the last of them fly out of the picture.
   Tests: air_last_test (every raid played to its end and flown on for a minute and a half, once for each side), and the scene's side from its source. Look for, on the Mac: Bremen to its end, hands off, then the card closed late: the bombers going on
   over the card, their trails and engine smoke with them, the smoke whole as the black lifts. Wrong: a hitch as the battle ends, an aircraft that hangs, jumps or fires after the result, the eye in a cloud, an empty sky behind the card.
215. **Strikes on ships, flown by the player anywhere at sea** (release 2, 26 December 2026; the owner, 24 November: "i want every air battle playable"; the row "flyShips", "Fly strikes on ships yourself", ON in release 2's list by
   the owner's pick of 26 December 11:41Z, "Let me fly the attacks", which covers strikes on harbors too; the update after 26 December's, if his Mac draws them smoothly).
   The rules for a strike on ships are ruling 238's and drove the set pieces only: from the campaign neither a fleet at sea nor a harbor was offered, and the scene had ships over Pearl Harbor's and Midway's stages alone (with no stage no ship is
   drawn at all). With the row on, FLY IT YOURSELF stands on the raid card of a strike on a fleet:
   - **the open sea** (AAirStage, key "sea"): the board's reader names it where a fleet's strike has ships and no stage (AirFeed). It is Midway's sea as the strike on the carriers has it, with no island and no file (ReadStage), so the ships, their
     crews, guns, wakes, fires and flags are all as there. The sun stands where it does at that latitude in that month at half past noon (place.lat, SetOpenSun), kept between 18 and 68 degrees up, the two suns this water was painted under;
   - **harbors**: Pearl Harbor and Midway on their own stages, every other one on a bay laid on its province's coast (item 219);
   - a "fleet" of over a hundred escorts strung out over an ocean (the Western Approaches: 255 to 344) stays with the staff, and the card says why (ticket.ts STRIKE_MOST);
   - land fighters that wait on a far shore's fields are not drawn until they are up, and there is no take-off shot: no land is drawn there.
   - **every bomber counts** (the row "everyhit", "Every bomber counts against ships", ON by the air tester's own choice, not the owner's pick; an Options switch, bridge act everyhitrule): a strike sank at most 35 % of the ships it found, all classes cut
     down together, so a ship alone got away two times in three from any number of bombers, and 190 bombers sank a carrier among four destroyers less often than 60 did. Now each class has its own limit (data/campaign/everyhit.json, src/campaign/everyhit.ts);
     one bomber more never sinks less. Held against eleven strikes of 1941 to 1945; 398 strikes from saved wars fought both ways: won 123, cards 125 (without it 113 and 117). tests/every-hit-r2. The scene draws what the rules sink and needs nothing new.
   The ships he sees go down are gone from the enemy's fleet, to the ship. On for a run: -TheaterAirRuleShips. Off, every strike goes to the staff as before. TC_REBUILD: nothing; a new rules bundle.
   The log: "Air battle: a strike on a fleet at sea ("Fly strikes on ships yourself", flyShips): the open sea, latitude ..., the sun ... degrees up." and "Stage: sea raised, ...".
   Replays: -TheaterAirBattle=../../../Tools/air_show/data/strikes/atlantic (32 ships; torpedo planes and dive bombers off carriers) and .../strikes/black-sea (64 ships, 450 bombers from land: **the one to time**, Midway has 20 ships).
   A great raid, for the cards' row flyWingCards (it needs more than nine squadrons a side): .../data/great-raid/ruhr (2,510 bombers and 544 fighters in 28 formations on the Ruhr, February 1947; 28 cards become 16).
   Tests: tests/air-strikes-flown.test.ts, air-strikes-flown-pacific.test.ts; air_ship_film_test over the Atlantic's (a torpedo run and a dive filmed). Look for: the fleet in its ring on open water, wakes, its guns opening as the raid comes in, a sea
   lit from one side. Wrong: an empty sea, a ship on dry land, aircraft standing on the water far off, a dark sea or one white with glare.
   **And as the testers' round of 26 December had it** (778 strikes from 79 saved wars through the campaign's own door, no crash; fleets won 284 for the raid card's 278, bombers lost 29,051 for 30,196). Mended, no row:
   - a ship seen to go down stays gone: two strikes in 389 told of a carrier or a cruiser sunk that the campaign still had afloat, because the law's count for a class can fall again as more bombs come down (src/battle/air/ships.ts drop);
   - the result's card names the fleet and what of it is sunk ("One carrier, 1 cruiser and 1 destroyer of the Home Fleet are sunk."), where it named the sea zone and no ship; "Force H" has no "the" (src/campaign/airfought.ts, air.ts, airwar.ts);
   - a big raid's card listed every veteran crew lost, 79 of them in seven lines: now the four most flown and the rest as a number, and the aces who scored nothing together (src/battle/air/aces.ts).
   Tests: battle-air-ships, air-after-card-r2, air-rules-aces.
   **Battleships and carriers by name** (26 December, no row): in a strike flown from the campaign they carry the names of the campaign's own ships in that fleet (src/campaign/hulls.ts `fleetHulls`, src/battle/air/ships.ts `nameShips`, called by
   the bridge's airBegin; the same names every month until one goes down). "The battleship North Carolina blows up." for "An American battleship blows up."; several at once "The carrier Indomitable and 6 more enemy ships are sinking or wrecked."
   (AirHudWords `Told::Ships`); the result card "The battleship North Carolina and 3 destroyers of the Pacific Fleet are sunk."; and the campaign's card for a great ship lost marks the very ones he saw go down (`FoughtAir.hulls`, `nameLosses`),
   where it drew names of its own. The pointer's hint over a ship and the card of the ship he stays with (item 158) have the name too. Cruisers, destroyers, and two light carriers counted as one go without. Nothing counts by a name.
   Tests: air-strikes-flown, hulls, Tools/air_screen/hud_words.sh.
   Three words of the screen from the same strikes (26 December 2026). One fleet's cards say what each flies ("CARRIER
   FIGHTERS", "TORPEDO PLANES", "DIVE BOMBERS": AirWings::OneFleet), where each was cut by itself to a different length; two
   fleets of his keep their names. The small map drops "THE WATERS" ("OFF THE BONINS": AirHudWords::MapPlace). And the amber
   line under the goal names whose mark it is (AirDesk::NearSays, sky.near.of): "Your escort is short of ammunition" while the
   escort still fights, "Your bombers are near turning back", and none once every bomber has bombed or turned back. "Your raid
   is near breaking off" stood for ten minutes over bombers that flew on without their escort, bombed and won. The enemy's
   dispatch does the same in a raid on him: "The German escort is short of ammunition." is his chance at the bombers.
   Bombs that hit nothing (26 December 2026): "No ship hit" waits until the last bomb and torpedo is down and the last hit seen
   (AirDesk::StillFalling, from AirShow::Fallen::bComing, the show's own StrikeOn), and the goal turns to BRING YOUR AIRCRAFT
   HOME with it. Bombs that sink nothing count for nothing, so nothing was held back, and it stood there while they fell, over
   ships struck ten seconds later. The card says what he saw (FoughtAir.struck): "No ship of the Mobile Fleet was hit.", "One
   ship ... was hit, but not sunk."; before, the average of many such raids, "did the Mobile Fleet little harm".
   Won with nothing sunk, it says it counts for the aircraft shot down alone, stamped "Little gained". And WHO BREAKS OFF FIRST
   comes up with the fight: over a fleet with no fighter up it stood between two empty bars from the first second to the last.
   The countdown keeps to it too (RaidClock::Line, bFalling): "BOMBS AND TORPEDOES AWAY" until the last is down, not "LEAVING
   THE TARGET AREA IN 1:13" over dive bombers still in their dives (0 frames in six strikes; before, up to 338 in one).
216. **Vapor off the wingtips** (release 2, 26 December 2026; the owner: "make it more realistic, and dramatic battles"; the row "flyTipVapor"; Battle/AirTips, AirBattleTips.cpp, laid by AirBattleVapour.cpp).
   A fighter in the show pulls up to 6 g as he turns in at a bomber or away from one, and nothing in the picture said so: from behind he only tilts. The air that spills round a wing's tip spins, the harder she pulls the faster, and in its core damp
   air shows its water: two thin white lines from the very tips, back along the way she came. They are seen from 3.6 g in damp air by the deck of cloud to 5.2 g in dry air high above it (whole 1.7 g on), not under 60 m/s; each place of them
   lives 0.7 air seconds, going from a rope 10 cm thick to 80 cm and to nothing; past 420 m from the eye they fade, past 800 there are none, nor against the lens. A pull is read from how her way changes from frame to frame, over 0.08 s, the same at
   every frame rate; over a cut of the clock nothing is joined. The tips are the drawn model's own (AAirBattle::WingTipsOf), and she is taken as she is drawn, rough air and all (item 211).
   Kept small on purpose, as the trails were made to be (item 181, "cool but kinda distracting"): nothing in level flight or an ordinary turn, never off a heavy bomber, 2 to 6 % of the fighters' time in the recorded battles.
   The ribbons are item 181's corners in item 181's mesh, material and draw, after its own: no draw call and no material of its own, some hundreds of corners at the most; without the row flyGrandTrails there is nothing of it.
   Looks only. Off: -TheaterAirNoTipVapor; for a run: -TheaterAirTipVapor. Off, the mesh is as before to the byte. TC_REBUILD: nothing.
   The log: "Air battle: "Vapor off the wingtips" (flyTipVapor) on: from ... g at the deck of cloud (... m), ... g at 8,000 m."
   Tests: air_tips_test (the law on made-up turns; every recorded raid), and the scene's side from its source. Look for, on the Mac: Bremen, riding with a fighter as he turns in at the bombers and rolls away: two thin lines from his wingtips in the
   hardest of the turn alone. Wrong: a line that hangs on after he has levelled out, stands off the tip, crosses the sky at a cut, flickers, or lies over the picture as a sheet.
217. **Bombers alone against the airfields** (release 2, 26 December 2026; the air battle tester's find 12). A fight for the sky may be flown by bombers with no fighter along, and the staff proposes just that where no fighter reaches (six in ten).
   Their bombs on the airfields counted for nothing until the campaign booked them: the screen read BEHIND SO FAR to the last second and YOU LOST, and the card then DECISIVE VICTORY without a reason (92 of 371). Now the rules' score counts them as
   they fall (sim.ts score, as staffChance weighs them), and the place says so (place.fields: "alone", or "both" with fighters along; AirFeed::Sky bFields, bFieldsAlone). Alone it is "The raid on the airfields of ...": HIT THE AIRFIELDS OF ... AND GET
   HOME, "Airfield damage worth N aircraft", the guns' ring on the small map, and the card tells what burned on the ground. No row: a repair. TC_REBUILD: nothing; a new rules bundle. Tests: tests/air-fields-raid.test.ts, Tools/air_screen/hud_words.sh.
218. **How high the bombers fly is a choice** (release 2, 26 December 2026; a repair of the rules, no row). The orders HIGH and LOW for the bombers moved what the guns, the searchlights and the fighters did to them and nothing of their bombs, so HIGH
   was right every time and LOW never. Bombs from high up now count 0.8 of the middle height's and from low down 1.15, by day over a target on land (data/battle/air-day.json "height") and by night (air-night.json "height", where the figures
   measured stand). A raid that gets no such order flies at the middle, as the raid card reckons, and is the same to the byte. Not on ships or on troops. The button's sentence says it with bombers in hand (AirHudWords::HintOf), and the result's card
   where most of them bombed from ("From high up, the bombs fell wider."). Tests: air-night, air-rules-day, air_hud_words_test. Look for: HIGH where the guns are many, LOW over a place nobody defends.
   Mended with it, the night's own camera (item 146's hold): when the shot of the bombs ends, the picture begins again where most of the stream is. It went back to the one bomber it had been on, with two about her of 47 in the air (AirHold::Best,
   Told::bCut); air_hold_test over the night raid on Bremen.
219. **Strikes on harbors, flown by the player anywhere in the world** (release 2, 26 December 2026; the owner, 24 November: "i want every air battle playable"; on item 215's row "flyShips", ON by the owner's pick of 26 December). A raid on ships in port could be flown over
   Pearl Harbor and Midway alone. Now each of the campaign's ports has a harbor:
   - **the bay** (the rules, src/battle/air/harbours.ts; the real naval ports by name and place, data/battle/air-harbours.json: Taranto for Apulia, Wilhelmshaven for Bremen): on the province's own coast as the map draws it, at the point nearest the real port, as big as
     the ships that lie there need. A headland either side, rock breakwaters across the mouth, a quay with sheds and cranes along the back, piers, oil tanks; the big ships at anchor in the middle, the destroyers nested, the rest along the piers. It is made up, the same each time; no real harbor's
     plan is claimed. 601 of 609 ports have one (the rest lie up narrow rivers: the staff flies it, and the card says why);
   - **the land** is a raid on land's own painted country (Board.Painted(), stage key "harbour"), cut along the shore (Battle/AirShore, AAirBattle::CutToCoast) over the sea battle's moving water, with a wall at the quay and a beach elsewhere. The town, a goods yard and works stand behind the quay (AirLand, Place::Bay and Quay);
   - **the works** (AAirStage::BuildWorks, kinds 5 to 7): breakwaters of tipped rock, no two stones alike and dark where the sea wets them (AirShore::Tipped, some 13,000 flat faces in Taranto's), dock cranes, lighthouses, gabled warehouses, and on the quays rails, strings of wagons and stacked goods (AirShore::OnTheQuay);
   - **the torpedo planes** come in low over the breakwater and let go inside. The rules call every drop at 2,200 m from the target, which in a harbor lies outside the breakwater. The show knows what stands there (Show::Works), flies them on until open water lies ahead of them, 850 m from the ships' middle or less, and
     has the torpedoes strike as much later (Show::RunOnOf). Without Works nothing is changed: 18 recorded battles are the same to the bit;
   - the camera, the guns, the bombs' bursts, the fires in the town and the wrecks know land from water there by the board's own land.
   **The raid card where nobody has scouted the target** (its own mend, no row; src/campaign/airwar.ts chanceRange): it printed the worst that could wait there as if it were the chance: "0%" on strikes that were then won (58 of the tester's 98 under 10%: 1.3 wins promised, 20 won). It now gives the range, "0 to 96%, not scouted". The
   staff still decides by the worst end.
   **Raids in Asia and the Pacific had no coast** (its own mend, no row; src/battle/air/ground.ts): the board read an older chart, of the Americas, so every raid there was flown over endless inland country. It reads the campaign's own chart now.
   TC_REBUILD: nothing; a new rules bundle. New files: Battle/AirShore, Battle/AirBattleHarbour. The log: "Air battle: a strike on a fleet in harbor: Taranto, on the coast as the map has it (...)" and "Air battle: Taranto: ... breakwaters, piers, sheds and cranes, ... oil tanks, ... stretches of shore round the bay."
   Replay: -TheaterAirBattle=../../../Tools/air_show/data/strikes/taranto (30 ships; torpedo planes and dive bombers off carriers). **The one to time against Bremen by day**: it is that raid's country, with a sea and ships besides.
   Tests: air_harbor_test, air_ship_film_test over Taranto's (the torpedo run filmed in over the breakwater), tests/air-harbors.test.ts (every port: nobody aground, on a pier or in another), air-strikes-flown and air-strikes-flown-pacific. Look for: ships inside the breakwaters, a shore that meets the water with no gap or
   floating edge, the town behind the quay. Wrong: a white or empty quay, water painted on dry land, a square edge of country on the sea, a torpedo plane that drops outside the breakwater, a crane hanging or in the water off the quay.
220. **Fighters fire on every pass** (release 2, 26 December 2026; the owner: "make it more realistic, and dramatic battles", "the fighters fly around aimlessly"; the row "flyPassFire"; AirShow::Show::SetPassFire).
   A raid on London watched hands off to its end: rich for four minutes, then dull for eight, with fighters all about the bombers. They flew their passes to a hundred metres of her, their sights on her, and turned away without a round: 48 close passes of 83.
   Three causes, the first by far the greatest. (1) An aircraft whose fall is a moment off is marked (Craft::FallDue), so that nobody's rounds are drawn about it as it goes and its own guns stop. A loss that waits a frame for that (Release) and then takes
   another aircraft, or that no model stands for at all (one model stands for several aircraft), left the mark where it was, for good: the room kept about her grew to 80 m, no gun fired into it, a tight box lost half its fighters' fire to one such bomber, and
   her own gunners never fired again. Over London 12 bombers were so marked by the end. Now the mark comes off with the loss (Spared). (2) The battle deals a raid's losses by its forecast and, those dealt, holds its squadrons in the fight with nobody named in
   their fire: their pilots had no leave to shoot. With rounds left they fire, and go by, as every burst does that scores nothing. (3) One who began his run two kilometres off was called away at 18 s, half a kilometre short: closing on her he has 34 s; and one
   whose group is given another box in the middle of his pass flies it out first (FliesOut). The battle over (FlyOn), nobody opens fire by this any more.
   Who is hit, who is lost and when are the battle's as before: as many fall in every recorded raid; of the hits the battle counts more are seen struck by a burst (London 50 for 32 of 254), where the rest show with nobody firing. The bombers' gunners fire two to
   three times as many bursts over a long raid (London 2,602 for 930), inside the most tracers drawn at once.
   Looks only. Off: -TheaterAirNoPassFire; for a run: -TheaterAirPassFire. Off, the show is as before to the byte. TC_REBUILD: nothing.
   The log: "Air battle: "Fighters fire on every pass" (flyPassFire) on: ...".
   With the row, what all that fire looks like is finer too (Content/Effects/battle-fx-air-fine.json, laid last on both kits; the film critic's sheet of 26 December, A8, A10, A15): a far bullet is a thin streak and not a pale dot (one_fan_px 2.4 for 4, half as
   long again); a hit or dead engine's smoke streams off in one torn trail, where seen from below its billows did not meet and it hung as a string of beads (film_long); a burning one's is thick and thin by turns, where it was a plait (smoke_heave); a holed
   radiator's white vapour begins from nothing at the engine, where it began in a square end across the cowling (young_s). As many pieces are drawn as before. Off, the file is not laid and the kits draw to the byte as before (a raid of 436 pictures compared).
   Tests: air_engine_smoke_test, part I. Look for: a bomber with a dead engine seen from below or abeam. Wrong: a burning engine's billows smeared into long streaks close up.
   Tests: air_pass_fire_test (raids flown with it on and off: silent passes, falls, hits seen, nobody through a bomber, off to the byte), and the scene's side from its source. Look for, on the Mac: a long raid's second half, riding with a bomber: fighters that come
   in firing and gunners that answer. Wrong: tracers through a bomber that take no effect, a fighter flown through one, a slower picture than a run with -TheaterAirNoPassFire.

221. **A fight for the sky ends, and quiet stretches pass by themselves** (release 2, 26 December 2026; the owner on waits: "it is just a waste of time").
   - The end: once no defender is left to fight, the sweep turns for home where it can be seen (sim.ts `winding`, `sweptHome`) and says so ("No enemy fighter is left to fight over Belfort: your fighters turn for home."). The goal reads THE FIGHT IS OVER: YOUR FIGHTERS ARE GOING HOME, the line under the title The fighting is over, and WHO BREAKS OFF FIRST goes with its two bars (`Head().bWinding`). Nobody can meet anybody any more, so the result stays what it was.
   - The quiet: the row "quietpass" ("Quiet stretches skip themselves while you watch", on land and in the air; ON by this thread's choice overnight, the owner may drop it; needs the key N, rows nextmoment and flyNextMoment). ScreenRest::QuietPass counts the real seconds in which nothing happens and nothing is touched: 8 in the air, 20 where there is still flak to look at, 20 on land. The last five are counted on N's own plate (ALL QUIET, SKIPPING AHEAD IN 3), then N is pressed for him. A touch of the mouse or a key begins the count again; it never runs while the game stands paused, while he rides close or is locked on to an aircraft, in the opening film, while one of the air battle's own shots is on (a crew getting out, the look back at the burning town: items 185 and 145; the last fight is often over by then), or while his whole army falls back (that asks him).
   - Under fire (AirMoments::ByItself; the air tester's 186 battles flown by one who touches nothing: by night 70 aircraft fell unseen in the stretches passed over, over the fleets 77): by night it never presses itself while the guns are at the bombers, a new loss of either side begins the wait anew, and one that falls while it passes the quiet over gives the battle back. N pressed by hand goes on: he asked for it.
   - Held by Tools/air_screen/moments.sh and Tools/land_live/moments.sh (recorded battles played by one who touches nothing: nothing he should have seen goes by) and Tools/land_screen/stepback.sh (the land scene's own code).

222. **He leads the fighters over his own ships** (release 2, 26 December 2026; the owner, 24 November: "i want every air battle playable"; the row "flyDefendShips", "Scramble over your ships", ON in release 2's list as the thread's recommendation, the owner's card open: his pick decides).
   Until now an enemy strike on a fleet of his never stopped the month: the scramble offer (item 52) took raids on his ground only, so his carriers' fighters met every strike on his carriers with his staff, and he read of a lost carrier in the month's news.
   - **The rules** (Rules/scramble-offer.ts): TC.scrambleMode(mode, { ships: true }). Told so, a strike on a fleet of his at sea, or on his ships in a harbor of his own, that his fighters go up to meet may be the month's stop, inside item 52's allowance (one stop in three months under "big"; a great raid by day that comes in the same month still takes its place). Under "big" it must go for a carrier or a battleship of his, with 20 bombers and 20 of his fighters or more, and be open (the raider's chance 10 to 90 in 100). The offer carries `kind: "fleet"` or `"harbour"`, the fleet's name, and for a fleet at sea `target: -1` and `at: [x, y]`, its sea's place on the map. Told nothing of ships, no month stops for one and the month is the same to the byte.
   - **The card** (CampaignPlayerController.cpp OfferScramble, ScrambleTitle; FScrambleOffer::bAtSea, At): the eye goes to the fleet's sea; "A Japanese strike on your Pacific Carrier Fleet" ("... on your ships at Malta", "... on Force H"), and the rules' words: "Japanese aircraft are heading for the Pacific Carrier Fleet in the Philippine Sea (1 carrier and 1 destroyer): about 42 bombers, with 24 fighters as escort. About 30 of your fighters can rise to meet them (Pacific Carrier Fleet carrier fighters). Your staff fears it gets through: it would turn it back only about 25 times in 100."
   - **The battle** is item 215's open sea (or item 219's harbor) with his side the defender: KEEP THE BOMBERS OFF THE SHIPS · BOMBERS ARRIVE IN 4:02, then TORPEDOES IN THE WATER IN 0:18, MAKE THEM PAY ON THEIR WAY HOME; "Ships hit: 2, ablaze: 1"; the ships he sees go down are gone from his fleet, to the ship, and the month is played on with that.
   - **The switch**: AAirBattle::DefendShipsOn, which needs "Scramble your fighters" (flyDefend) and "Fly strikes on ships yourself" (flyShips) on too; -TheaterAirRuleDefendShips on for a run, -TheaterAirNoRuleDefendShips off. OPTIONS' Scramble offers (EVERY RAID, BIG RAIDS ONLY, NEVER) holds for it as for raids on his ground. Off: his staff meets every strike on his ships, as before. TC_REBUILD: nothing; a new rules bundle.
   - **How often, how fair** (26 December 2026, saved wars with "Every bomber counts against ships" on): rare with today's computer admirals, who mostly strike fleets no fighter covers or come in overwhelming numbers. Thirty staged strikes, four throws each, flown from his side: the raider won as often as the card said (card .23 won .25; .62 won .5; .78 won .75), and his fighters sent high first turned back about one strike in four that was lost with no order given.
   Tests: tests/scramble-offer.test.ts ("a strike on his own ships"). NOT COMPILED where it was written (CampaignSession, CampaignPlayerController, CampaignView.h, AirBattle.cpp/.h, LandLive.cpp, Release2Ship.cpp).
   Look for on the Mac: the card low on the screen with the fleet's sea above it; the opening shot over his own ships with his fighters going up off the carriers; the goal line and the count of his ships hit.
223. **Torpedo planes let go from wave-top, by their own height** (release 2, 26 December 2026; the owner: "make it more realistic"; a mend, no row: smooth flying, SetSmooth, which the game always flies).
   Found flying a British carrier strike from a saved war (Tools/air_show/data/strikes/atlantic.json): 56 Swordfish let their torpedoes go from 22 to 32 m, where 10 to 25 is a drop a torpedo survives. Every type did it less.
   - **The cause**: the battle moves a torpedo group from one height band to another some 12 km out and back up as its torpedoes go, and the show has its own let-down for them (Heights: 150 m at 10 km, wave-top at 3 km). Show::GroupVelocity reads a group's climb off the battle's views, so a pilot steered to her place was told her group was climbing as its torpedoes were about to go, and, slowing for the drop, she was behind her place besides: she never came down the last metres.
   - **The mend** (AirShow.cpp): from the second half of her run a torpedo plane comes down by her own height alone, her own angle and nothing else (PilotTorpedo), and so does one hurt and fallen out of her group (FlyPlace, the straggler's branch), who kept the 6 m she fell out with and let hers go from 28 m.
   - **Tried and taken back** (456b65bd5): GroupVelocity giving the drawn height's own rate for every group whose height the show draws. The glide was smooth all the way down, but GroupVelocity is also every fighter's view of a box and every aircraft's place in its formation, and the fights at sea went differently: air_press_test red over fleet-ita-1941 and midway-fleet, wingmen 410 m apart over Oahu with flyBoxApart, rear gunners' tracers ahead of the beam with flyGunTrue, air_tight_box_test's report with the box off no longer the stored one.
   - **Still there**, for that reason: where the battle's band steps, about 60 air seconds (3 km for a Swordfish) before the drop, each plane noses down 13 degrees, some 65 m under her glide, and comes back to it within 9 air seconds. The drawn rate given to the torpedo group's own aircraft alone (FlyPlace and PilotTorpedo) takes it out and air_press_test passes, but two counts turn red (Oahu "under a deck, falls begun above it end in it", the Atlantic "losses to guns are seen struck first") and Oahu's wingmen go from 313 to 377 m: a study of its own.
   - **Checked** (Tools/air_show/air_show_test beside the build before): the Atlantic's 56 let go from 19.2 to 20.1 m (before 22.2 to 32.5), Midway's six Devastators 18.0 to 19.4 (19.8 to 22.3), Oahu's nine Kates 18.0 to 19.6 (18.3 to 20.0), Taranto's five Avengers 19.1 to 19.3 (21.5 to 22.2); none under 5 m. Over Oahu, Bremen and level bombers on a fleet every other aircraft flies as before; over Midway the fights around the Devastators' last seconds differ by a pass or two (wingmen 226.9 and 226.5 m). air_press_test gives the figures it gave. Flown as release 1.5 flew it (SetSmooth off), nothing changes.
   Look for on the Mac: each torpedo plane level and at wave-top as her torpedo goes, none letting go from higher than her neighbours.
224. **A field in deep forest stands no more trees than a field may** (release 2, 26 December 2026; a mend, no row).
   Tools/air_show/air_field_test holds a take-off field (item 127) to 420,000 faces. Under the fighters' sweep over Luxembourg (data/fighters-1942.json) the woods round the field stood 21,216 trees in 881,107 faces: every 7 m cell of the shot's wedge wooded out to 2,100 m.
   - **The mend** (AirField.cpp Build; AirField::TreeFacesMost, 340,000 faces of trees): the trees are gathered first, then stood. Where they are over, the ones inside a wood are made cheaper and the ones at its edge toward the eye (bare ground within four cells that way) stand as ever, because from the take-off's height a wood a kilometre off is its front rows and the tops of the rest. Inside, past 1,200 m, each is its crown's mass alone (Builder::Tuft, 12 faces for 50); if that is not enough, from 700 to 1,200 m one cell in two as the far ones always were; then the far ones thinner by steps, their crowns wider.
   - **Checked**: that field 312,319 faces and 19,372 trees, the same woods in the cloud's drawing from the shot's own eye; five other recordings' fields compared are the same mesh to the byte (bremen-b17, bremen-b17-1944, he111-1940, leo-1940, oahu), and every recording's count of faces, trees and houses is as it was. air_field_test: 529 checks, none failed, g++ and clang++.
   Look for on the Mac: a scramble from a field in the Ardennes, Finland or the Black Forest opens as quickly as one from Kent, with woods all round the field to the horizon.
