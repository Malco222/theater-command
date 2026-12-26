#!/bin/bash
# night-speed.sh: the speed thread's measurements on the night's game, best on a Mac already hot from battles (straight after
# night-2-timed.sh, no rest). Nothing of the game is switched on, built or kept by it; no row is judged by it.
# Since 24 Dec 15:50Z, after the day's flights on the Mac: forty-six pieces (speed-pipes-vin since 24 Dec 17:13Z, speed-warm-vin since 24 Dec 18:07Z, speed-warmlean-vin since 24 Dec 18:55Z; the three with the game's own names of what is first drawn, tc.Speed.WarmTell, since 24 Dec 19:48Z; speed-prints-vin and speed-marks-vin since 24 Dec 21:20Z; speed-walls-vin and speed-houses-vin since 24 Dec 23:19Z, last; speed-twins-vin and the pairs speed-shells-nor with speed-spikes-nor and speed-shells-pro with speed-spikes-pro since 25 Dec, for the night of 26 Dec; speed-crowns-nor second, its stand-in trio speed-far1-nor, speed-far0-nor, speed-far2-nor, and speed-crowns-pro since 25 Dec 03:58Z, for that night too; speed-crowns2k-nor by its name only; speed-wired-nor since 25 Dec 04:20Z, after speed-hold60-vin, and speed-wiredbill-nor by its name only; speed-hidden-nor since 25 Dec 05:40Z, after speed-straight-nor; the city's trio speed-city1-kha, speed-city0-kha, speed-city2-kha and speed-cityparts-kha since 25 Dec 06:26Z, after speed-crowns-pro), each done once (marks/),
# most wanted first, so the list can be cut from the end; about 225 minutes in all (of the far crowns' four Normandy pieces either the one flies or the trio, by what the
# game has: with the trio 3 minutes more). What the day changed:
#   - Flown and read, so no longer in the night's own list (each still flies by its name): speed-size-full and speed-size-small (the
#     picture at 85 hundredths looks the same at Vinnitsa and gives 40.5 to 47.0 frames a second), speed-kindbill-vin, speed-shade-vin,
#     speed-gpu-vin.
#   - THE ENGINE'S BILL SLOWS THE GAME: with -csvGpuStats and the two rhi.Metal.Sample settings a frame takes 3.5 to 6 ms longer in
#     every view (the same game, the same heat, four minutes apart on 24 December: the general's fight 20.7 ms unbilled, 25.2 billed;
#     the quiet view 60 a second unbilled, 50 billed). A billed run says what a pass costs beside another pass; whether a way is worth
#     a frame is read from UNBILLED turns, with base windows of their own. speed-gear-vin says which part of the gear costs.
#     CORRECTED 25 Dec: those two launches did not draw the same picture. A billed launch never read the game's saved picture levels
#     and drew at the engine's own (lens effects, effects, bounced light and reflections all at 3; the game Brian plays has 2, 2, 1, 1),
#     so part or all of the 3.5 to 6 ms is the heavier picture and not the bill's gear. From 25 Dec price() gives every billed launch
#     the game's saved levels by name (see above price()): the first billed piece of the night of 26 Dec beside an unbilled one says what
#     the gear itself costs. Bills of 24 and 25 Dec compare with each other, not with a bill flown from here on.
#   - Frames are whole refreshes of the 60 Hz screen even with r.VSync 0 (16.77 or 33.34 ms each): between 30 and 60 the picture is an
#     uneven mix of the two, so "does the fight HOLD 60" is the question, and speed-hold60-vin asks it: on a warm Mac the general's
#     fight needs about 3.7 ms less of 20.
#   - New, and only in a game that has the switch: speed-leaves-vin, speed-leaves-off and speed-leaves-on (tc.Speed.StillLeaves).
#   - The processor is at the limit too: in the general's fight the game thread reads 12 to 17 ms a frame of the 16.7 a steady 60 allows
#     (the live news' pump, the men, the smoke's sending), and the RHI thread 6 to 7.5 where the quiet view has 1.6. phases.py beside this
#     script lays any unbilled log out five seconds at a time (game, the battle's tick and its jobs, RHI, draw, chip): read it beside
#     viewbill.py for every piece in turns, since a way that lightens the chip alone cannot hold 60 where the game thread is over.
#     At the player's own pace the game thread's largest named job in the fight is the effects' end (1.7 to 2.6 ms, at worst 24): in a
#     game that has the gauge, "phases.py <log> smoke" splits it into its wait for the kit's worker, its sending and what was asked of
#     the kit meanwhile, with the worker's own time for the kit's Draw beside them.
# THE SECOND gives the figure a bar on another thread's row asks for (farcrowns: at most 2 frames a second lost); the Mac update manager judges by it, not this script.
# THE FIRST DECIDES A SWITCH, with the day's pair (row picturesize passes at Vinnitsa); before 24 Dec 15:50Z the first three did: Brian picked "Draw busy battles smaller" on 24 December (row picturesize,
# tc.Speed.Size, ON in this update) "only if battles look right on your Mac"; the first two are pictures and need no warm Mac. (The night of 24 December ran speed-parts-vin and speedlooks before its 1:20 AM cut: read, and no
# longer in the list. What they said: the picture at 85 hundredths gives Normandy 40 to 46 frames a second where it is
# heaviest and Vinnitsa 35 to 43; shadows 4 ms and instanced meshes 3 ms of Vinnitsa's 18; the smoke's see-through pass
# nothing there. Read by the view on screen (viewbill.py; a reading of 06:53Z that the general's view holds 60 even hot was
# wrong: it took the general's view in the fight for a tracking shot): Vinnitsa's general's view makes 60 only before the
# shooting; in the fight it makes 46 to 51 and the film's close shots 36 to 38. The picture at 85 hundredths lifts the close
# shots (40 to 47) and hardly the general's view in the fight (51 to 52.5), where shadows off saves 4.3 ms and instanced
# meshes off 3.6. Tula, 23 December: 33 in the general's view in the fight, 36 in the film.)
#   speed-hold60-vin  8 min  CAN THE GENERAL'S FIGHT HOLD 60: Vinnitsa's step run, unbilled, three settings in turns with the game as built
#                            between every two, so that each has five windows or so in the general's fight (seven settings had three, and a
#                            window swings by 1 to 2 ms; each way alone has a piece of its own or was timed on 24 December). "unseen": the
#                            picture at 85 hundredths (row picturesize held down, Brian's pick) with the lean ways (LeanTracks, LeanPuffs,
#                            NewsCores, each in a game that has it): what could be given with nothing more to ask. "all": those, the
#                            shadows' soft edge at 4 rays of 2 samples (a little coarser at shadow edges) and what the wind bends out of the
#                            map of movement (tc.Speed.StillLeaves 3, in a game that has it): both could show, pairs before either is a
#                            switch. "plain": the engine's plainer upscaler as a bound (it shows). Read "unseen" and "all" against "base" in
#                            the general's view in the fight (viewbill.py --windows): 60 held or not, and how many ms short. And the fight
#                            is HELD twice in the general's view (100 and 140 s after the field is laid), a still under each setting
#                            (speed/holdpairs: "all" beside "base" is the pair to look at, "unseen" beside "base" must show the size alone)
#                            and, in a game with the held timing (its log says "held still:"), the chip's ms on the STANDING picture under
#                            each, read twice: beside the windows just before the hold that says whether a fight is slow by what is in the
#                            picture or by what moves and is sent again each frame. In a game that says so, each held reading ends with
#                            the RHI thread's ms and the draw calls a frame, and each moving window has the same on a line of its own
#                            ("sent in window"): draw calls alike and the RHI thread's time not, and it is what is sent anew
#                            each frame. held.py beside this script lays it out one row a setting, moving beside held, in this summary
#   speed-own-nor     8 min  A LAND BATTLE IN BRIAN'S OWN WINDOW, for the first time (since 25 Dec, for the night of 26 Dec; right after
#                            speed-wired-nor, the same battle in the test window, so the two stand side by side in one night's heat).
#                            Every timed land flight so far used the test window, 1441 by 878 pixels; he plays in a fine window of 2881
#                            by 1786, drawn at half its lines and filled out. Sizes that go by the window's pixels (the men's, the
#                            ships'), the lettering at every pixel and the last doubling are dearer there, and no bill has shown by how
#                            much. Flown with run.sh's "plain" words (the Play icon's own: his window, his options, his war files, which
#                            run.sh checks are left as they were), Normandy live with the walk pressed in code, unbilled, one thing set:
#                            tc.Speed.TidyBattle=1, the clear-out kept out of the fight (it takes one or two frames of some 20 ms out
#                            of a battle, nothing a five-second line shows). ownside.py beside this script sets it beside the test
#                            window's flight half minute by half minute; tidybill.py says where every clear-out fell and what the
#                            switch's own lines said (held off, let go, the memory piled up meanwhile); the dressed men's line says how
#                            many men his window draws at each size. The picture's size may change in it (row picturesize acts in a
#                            game with the Play icon's words): the reader counts the changes
#   speed-ownfilm-vin 6 min  tc.Speed.PictureSizes PRICED AND SHOWN, in his own window (plain words, far down the list): Vinnitsa's
#                            fight through the film camera, whose close shots are the only place men stand at the two finer sizes
#                            (in the test window's logs of 24 December Normandy's walk has every man at the farthest size, the film a
#                            handful finer), in turns of 2.5 s settled and 2 s measured, as built against the switch, and held three
#                            times (30, 80 and 130 real seconds after the field is laid, as speed-film-vin is) for a still under each:
#                            ownpairs/held-<n>-<setting>.png, the pairs that show whether anyone could see it; they stay PNGs, six of
#                            his window's size. Stopped at 300 s. Not flown in a game without the switch
#   speed-fastbattle 4 to 12 min  BY NAME ONLY (26 Dec)  WHETHER THE BIGGEST CAMPAIGN BATTLES CAN BE WATCHED AT x4: Bryansk, October 1941, 56 units, as
#                            the game comes; and only if its clock stands or falls behind, twice more, with the clock eased and the drawn men
#                            moved on every other step (tc.Speed.EasePace, tc.Speed.WideStride), and with the clock eased alone. fastbattle.py says
#                            for each how much of x4 was kept, how often the picture stood and for how long, and what a battle second took the rules
#   speed-monthwait   5 min  BY NAME ONLY (25 Dec)  HOW LONG A MONTH'S END KEEPS HIM WAITING LATE IN A WAR on the whole world, never timed on a Mac:
#                            two saved wars (Switzerland, March 1944; Germany, September 1943), two months ended in each. monthends.py beside
#                            this script says for each month the rules' seconds (13 to 29 reckoned), the frames a second meanwhile (they
#                            play in a helper of their own, so the map should go on at its pace) and the longest frame as the new month is laid.
#                            A step run, no picture to judge. Beside it whichcores.py notes twice a second on which of the Mac's cores the rules'
#                            helper works (proc_pid_rusage: it only reads). On 24 December America's month ends of spring 1942 took 17.5 to 20.1 s,
#                            twice a cloud machine's time, the helper at work all along: slow cores, a hot chip or neither, the table says which
#   speed-monthwait-calm 5 min  BY NAME ONLY (25 Dec)  THE SAME FLIGHT DRAWN AT 30 FRAMES A SECOND (t.MaxFPS=30, for this launch alone): whether the
#                            months get shorter when the game leaves the rules more of the chip and of its heat. Read against speed-monthwait,
#                            flown straight before it. Nothing to judge by eye
#   speed-worldmoves  5 min  BY NAME ONLY (25 Dec)  THE COUNT OF THE COUNTRIES ON END THE MONTH (tc.UI.WorldMoves, OFF until Brian has seen it on a
#                            picture of his Mac): speed-monthwait's flight with the count shown, and beside each month's own picture one taken while
#                            the month is played, about half way: step-NNN-waiting.png in the run's folder, four of them. To
#                            judge by eye: the button's words, the hand of its dial and the line under them. Only in a game that has the switch
#                            and rules that tell
#   speed-months-jsc  3 min  BY NAME ONLY (25 Dec), NO LAUNCH OF THE GAME: the same four months in the Mac's own JavaScript shell, which is what the
#                            game's helper is, with the installed version's rules, with the shorter wait (the thread "Shorten the wait
#                            between months"; its card is still open) and with that thread's third round on top, in turns: how much shorter
#                            on this Mac, and whether all leave the same war behind to the letter. Reads the installed rules out of git;
#                            three copies (44 MB) lie in speed/months while it
#                            runs and are taken away. It ends by itself after 7 minutes at the latest
#   speed-openwar    10 min  BY NAME ONLY (25 Dec)  QUICKER OPENINGS OF A WAR AND QUICKER BUTTONS, for the night after Saturday 26 December's: five
#                            switches of the whole-game thread, all 0 as they come (tc.Speed.PiecesTogether, LandQuick, LandOnce, HeightsOnce,
#                            PressAside). One step run on the whole world: four late wars opened in one sitting, then nine buttons of
#                            pages pressed. Flown three times, as built, with the five on, as built again, so that the first and the third
#                            say how far two launches differ by themselves. openwar.py beside this script sets the three side by side.
#                            On 24 December: the first war's frame 3.5 s, of it the pieces' models 1.1 s and the rivers and railways 0.7 s;
#                            0.7 s of rivers again with every later war; a button 66 ms on average, 162 at worst. TO LOOK AT, since two of
#                            the five have never run: speed-openwar-2's pictures beside speed-openwar-1's, the same numbers. Steps 2, 5, 6, 8
#                            and 9: every river, ice in January, the bridges at Kiev and Lublin whole or blown as built; step 3: the armies'
#                            pieces; the nine buttons' pages. What HeightsOnce gives back (about 100 MB with 19 fine sheets kept) is NOT read
#                            here: that takes a long flight over the map. Only in a game that has all five
#   speed-groundstop  6 min  BY NAME ONLY (25 Dec)  WHY THE PICTURE STANDS STILL ON THE WHOLE-WORLD MAP: 2 s as the map first appears, 3 s more just after
#                            a war opens, 1 to 3 s when the eye goes to a part of the world it has not seen (58 stops in 50 flights of 24
#                            December). By the logs' times the draw thread waits for one of the engine's four workers while all four model
#                            the fine ground there. One step run (ground_stop/: a war begun in China, four far places looked at), launched
#                            five times, the ground modelled another way each time by tc.Speed.QuietModel, which this game has had since
#                            November: as built, 3 (threads of its own), 2 (the workers, at the background's priority), 1 (one worker a
#                            sheet), as built again. In a game with ways of its own for it (5) that is flown second. groundstop.py beside this
#                            script says for each how long the picture stood, where, and how much later the ground came: a way without the
#                            stops whose ground comes hardly later is the cure. The same ground whichever, so there is nothing to look at
#   speed-groundahead 9 min  BY NAME ONLY (25 Dec)  THE GAME STARTED SOONER, for the night after Saturday 26 December's: two switches of the
#                            whole-game thread, both 0 as they come and read once, as the game's module starts, so priced by launches.
#                            tc.Speed.GroundAhead (0db98f449) begins the campaign map's ground on threads of its own some 1.7 s before the
#                            campaign table asks for it. tc.Speed.AssetsAhead (4aef2c6ca) begins the engine's search through its 13,577
#                            asset files there, for which the engine's last step stood still: in the 93 launches of 24 December either
#                            about 0.55 or about 2.1 s, the long one in 48 of them, like the toss of a coin. The whole world, a war begun
#                            and two places looked at (ground_ahead/): as built, ground, assets, both, then the same four backwards, so a
#                            Mac that warms through the piece warms each side alike (a game with one of the two: as built and with it
#                            in turns), and in a game with tc.Speed.RiversNear once more with the ground and the rivers.
#                            ITS CONDITION: a launch with AssetsAhead that has not written "Engine is initialized" 60 s after its log
#                            began is stopped (as run.sh stops a flight as planned), no further launch flies with it, and the switch
#                            stays 0: the whole-game thread is told. startspan.py beside this script reads the logs, each switch by
#                            itself, launches compared only where the other was set alike. NOT by the engine's own total: that ran from
#                            11 to 27 s on 24 December, nearly all of the swing in the 4.6 to 12.6 s before the game's module is loaded,
#                            which no switch of the game's can touch. The ground's price is the module's first line to "Campaign table
#                            built" (five whole-world launches within 0.16 s, 7.83 to 7.99); the assets' is the engine's last step,
#                            from its last library to "Engine is initialized" (0.7 or 2.2 s as built); what else a switch slows shows
#                            in the module's first line to the last step. Told too: a head start thrown away, a switch that did not
#                            act, a search run inside the call or done twice, launches at another heat. TO LOOK AT: speed-groundahead-2's
#                            three pictures beside speed-groundahead-1's, the same ground (the cloud's 38 runs were the same to the byte)
#   speed-bladesnear-cha 5 min BY NAME ONLY (26 Dec)  WHETHER RICE WITH ITS SINGLE BLADES ONLY NEAR THE EYE IS A GAIN (the graphics thread's
#                            tc.Speed.BladesNear, 0 as it comes: cf49d1734 on claude/project-thread-5fwj7q; it leaves itself out of a game
#                            without it), for a night after Saturday 26 December's. It trades points for draws and nobody knows which way
#                            the Mac falls. ONE launch of the land thread's rice ticket, Changsha in June (china-june.json, which must lie
#                            in the night's scenes: it leaves itself out without it), begun with 2 (the lean meshes made, every patch held
#                            whole), the switch turned to 1 and back every 6 s under a placed eye 2 m up standing in the thickest rice the
#                            cloud's fight of that ticket found (2232, 264: some 5,450 patches laid round it, 600 in the picture), then the
#                            same eye riding 432 m east through unbroken rice at 16 km an hour. bladesnear.py beside this script (it
#                            wants eyeturns.py and plainmen.py beside it) says standing and riding apart: A GAIN, A TRADE, A WASH or A LOSS,
#                            the chip's saving against what the game thread and the draw thread pay
#   speed-bladeslook-cha 6 min BY NAME ONLY (26 Dec)  THE SAME RICE TO LOOK AT, the other half of its bar: the ticket twice, the switch at 1
#                            and at 2 from the launch, the same eye standing 24 s and then riding 108 m, a still every second, no
#                            timing: shots/speed-bladeslook-cha-lean against -whole, still for still. WRONG is a line or a change of
#                            texture across the rice 25 to 30 m out, flatter or papery rice past it, a 16 m square that changes as the
#                            eye comes on, shimmer in the far rice that -whole has not; look first at the top edge of a plot against
#                            the water 25 to 40 m out. The graphics thread's and the land thread's to judge
#   speed-cornnear-pro 5 min  BY NAME ONLY (26 Dec)  THE SAME SWITCH FOR WHEAT AND RYE: past 25 m of the eye a bundle keeps one of its five blades
#                            (e807f212e on claude/project-thread-rwqi9j; it leaves itself out of a game that thins the rice alone). ONE launch of Prokhorovka's
#                            live battle, seed 17, begun with 2, turned to 1 and back under the corn pair's two eyes in its wheat, 88 s each.
#                            Nothing more is drawn or changed as the eye moves than today, so there is no ride. bladesnear.py reads it too
#   speed-cornlook-pro 5 min  BY NAME ONLY (26 Dec)  THE SAME WHEAT TO LOOK AT: two launches, at 1 and at 2, the eye standing 24 s and then riding
#                            108 m, a still every second: shots/speed-cornlook-pro-lean against -whole
#   speed-drops-rain   8 min  BY NAME ONLY (26 Dec)  WHAT RAIN THAT HOLDS ONLY THE DROPS THAT SHOW SAVES (the graphics thread's cut of the
#                            falling drops' meshes, no switch, in the build as it is from cf49d1734 on): Vinnitsa's ticket twice, rain at
#                            0.45 by -TheaterLandFall, without and with -TheaterLandFallWhole, one eye 2.2 m up before a cottage for
#                            150 s. Two launches differ by the Mac's heat by more than this saves, so in EACH the whole fall is hidden in
#                            turns (tc.Speed.ProbeHide=WeatherFall_) and fallpair.py beside this script (eyeturns.py and plainmen.py
#                            beside it) takes the whole fall's cost less the cut one's. Expect little, by the graphics thread's own
#                            word: under some 0.08 ms it shows nothing; it also tells that the cut costs nothing
#   speed-drops-snow   8 min  BY NAME ONLY (26 Dec)  THE SAME FOR SNOW at 0.35, on the land thread's ticket of Orel in January (it leaves
#                            itself out without the ticket), one eye 3 m up over the open ground east of the wood
#   speed-snowmud-orel 5 min  BY NAME ONLY (25 Dec)  WHAT SNOW TORN INTO MUD COSTS (the land thread's row snowmud, on as a repair: 9ff588922 on
#                            claude/project-thread-96pic9; it leaves itself out of a game without it), for a night after Saturday 26
#                            December's. The row adds no part: the ground's one paint works the rags and clods out dot by dot, so nothing
#                            can be hidden. tc.Speed.ProbePaint turns the paint's own number inside one fight (FieldHow.x:1@1.25: snow
#                            as before the row, only where the row's 1.25 stands) under two placed eyes at Orel in January, the general's
#                            height and 3 m up; paintturns.py beside this script (it wants eyeturns.py beside it) gives each eye's price
#                            with its error. In the cloud that field lies under deep snow (1.00) and little shows through
#   speed-snowthaw-orel 5 min BY NAME ONLY (25 Dec)  THE SAME WHERE THE ROW WORKS HARDEST: the same ticket with its month made April (a copy
#                            beside the logs; the land thread's file is not touched), when by the cloud's count the snow lies thin (0.35)
#                            and earth and grass show all over. It says NO READING, and is not marked, where no snow lies in it at all
#   speed-snowbare-orel 5 min BY NAME ONLY (25 Dec)  AND OREL IN JANUARY WITHOUT THE ROW (-TheaterR2Without=snowmud), the same eyes: its
#                            stills beside speed-snowmud-orel's (shots/), and the two launches' own pictures side by side, which under
#                            some 2 ms say nothing (two launches differ by the Mac's heat) and are the check that nothing large hides
#                            outside the turns. Fly it after speed-snowmud-orel
#   speed-rulesahead  6 min  BY NAME ONLY (25 Dec)  THE RULES BEGUN BEFORE THE CAMPAIGN TABLE, for a night after Saturday 26 December's (the whole-game
#                            thread's tc.Speed.RulesAhead, 0 as it comes: a942dbfd4 and fbe7f07d9 on claude/project-thread-9ilk9l; it leaves
#                            itself out of a game without it). The rules' helper is started before the table and reads its 14 MB book
#                            beside it. All it can give is the game thread's wait from "Campaign table built" to "Bringing up level for
#                            play": 0.215 to 0.273 s in the Mac's 46 full logs of 23 December, so it is priced by that wait, not by a
#                            launch's total. Six launches of speed-groundahead's sitting on the whole world: as built, with it, as built,
#                            with it, with it, as built. rulesspan.py beside this script reads the logs: each launch's wait, the table's
#                            own seconds (a table built more slowly with a helper reading beside it would eat the gain) and what the
#                            rules said of their start; A GAIN, NO GAIN, A LOSS or NOT TO BE TOLD. ITS CONDITION: a launch with the
#                            switch that has not written "Bringing up level for play" 60 s after "Campaign table built" is stopped, no
#                            further launch flies with it, and the switch stays 0: the whole-game thread is told. No word of the piece
#                            changes tc.UI.HomeFront, BuildDoor, HoldOrder or WorldMoves (such a launch throws the head start away)
#   speed-mapmesh-sea 5 min  BY NAME ONLY (26 Dec)  WHETHER THE CAMPAIGN MAP PAYS FOR RIVERS, BORDERS, RAILWAYS, WORKS AND BUILDINGS NOBODY CAN SEE
#                            (asked by the graphics thread): each is one model for the whole chart and is sent whole wherever the eye is. One
#                            launch on the whole world, the view held over the middle of the North Sea with none of them in it, the five hidden
#                            in turns, as played and at the window's full size; mapturns.py. Under 0.5 ms of the chip nothing is built; over it
#                            the graphics thread builds a switch that sends only the stretches in the picture. Flies on any game with the probe
#   speed-mapmesh-ger 5 min  BY NAME ONLY (26 Dec)  THE SAME OVER GERMANY at the campaign's opening height, waste and picture together
#   speed-mapmesh-top 5 min  BY NAME ONLY (26 Dec)  THE SAME FROM THE VERY TOP, only in a game with tc.Speed.MapRuns (46ddd781d of the graphics thread). In
#                            such a game all three turn that switch between 2 and 1 in the same launch, so that one flight tells the price and
#                            the saving. If the sea names under 0.5 ms the other two are not needed
#   speed-mapbill-mid 5 min  BY NAME ONLY (26 Dec)  WHERE THE CHIP'S TIME GOES ON THE CAMPAIGN MAP, PASS BY PASS (asked by the graphics thread: the
#                            chip was billed so in battles only, and some 14 ms a frame of the map are explained by no piece on it). The view
#                            held over Berlin at the campaign's opening height with the engine's bill running: the upscaler, the shadows, the
#                            paint, the light and the lens, each by itself; then what of each is the sea's, the land's and the models',
#                            hidden in turns, and what grows with the picture's size. Stopped by its own .stop file once the engine's table is
#                            written. The bill slows the game, so its frames a second are no reading. Flies on any game with the probe
#                            In a game with the graphics thread's tc.Speed.PlainLand (84caeb780 on claude/project-thread-rwqi9j, 0 as it
#                            comes: the land's paint, the heaviest of the game, without the parts that never show) both launches begin with
#                            it at 1 and the bill is of today's paint (0) all the same: two turns more give the leaner one as played (plain)
#                            and at the window's full size (bigplain), and plainland.py says what it saves, beside the land not drawn at
#                            all; IT PAYS from 0.3 ms on. 7 minutes each then. Its three paints must have been made on the Mac
#                            (Tools/build_content.sh does, for each that is missing), else it says NO READING and is not marked.
#                            It also has the engine list one frame's passes, to tell whether its debug drawing (0.2 to 0.4 ms of the chip
#                            for nothing one sees, in the battle lists of 24 December) runs in the game too; so do the tornbill flights.
#   speed-mapbill-top 5 min  BY NAME ONLY (26 Dec)  THE SAME FROM THE VERY TOP, where most of the picture is sea
#   speed-mapbill-oldsea 5 min BY NAME ONLY (26 Dec) THE SAME FROM THE TOP WITHOUT THE ROW truesea (the map graphics thread's new sea, 508 sums a dot
#                            for 307), set beside speed-mapbill-top: fly it right after that one. Leaves itself out in a game without the row
#   speed-tornbill-pro 6 min BY NAME ONLY (26 Dec)  WHAT THE GROUND TORN UP BY SHELLS AND TRACKS COSTS THE CHIP, PASS BY PASS (asked by the graphics
#                            thread). Prokhorovka's live battle, seed 17, ONE launch with the engine's bill running, one placed eye 70 m up over
#                            the most torn ground from battle second 204 on, held past the end of the fight: the shell holes hidden in turns, the
#                            vehicles' marks hidden, the holes without their shadows and, in a game with tc.Speed.FarHolesBare, that switch at 1
#                            against 2. Stopped by its own .stop file once the engine's table is written. Flies on any game with the probe
#   speed-tornbill-nor 6 min BY NAME ONLY (26 Dec)  THE SAME IN NORMANDY, seed 11, from battle second 201 on
#   speed-onedepthmake-nor  30 to 50 min  BY NAME ONLY (26 Dec)  MAKES SHADERS, MEASURES NOTHING: every paint of the game once more for the next piece,
#                            into the engine's store beside today's (nothing of the game changes, nothing is compiled of ours). Wants 8 GB
#                            free on the disk (a guess). Warms the Mac on every core: fly it at a night's end, or pieces that are not timed after it
#   speed-onedepth-nor 14 min BY NAME ONLY (26 Dec)  DOES THE GAME DRAW EVERY SOLID SHAPE TWICE FOR NOTHING (asked by the graphics thread; the
#                            first drawing takes 2.3 to 3.7 ms of the chip, forced by a part of the engine the game does not use). Normandy's
#                            live battle, seed 11, four launches, as built, drawn once, drawn once, as built, the engine's bill running,
#                            three held eyes: the general's height, on foot, on foot in tall grass. onedepth.py sets the passes side by
#                            side eye by eye and says IT PAYS, MIXED or DEARER. It may lose where leaves lie over leaves. AFTER speed-onedepthmake-nor,
#                            on that night or a later one with the same build; nothing goes into the game by it: that would be asked of Brian
#   speed-beet-nor    4 min  BY NAME ONLY (26 Dec)  WHAT A FIELD OF BEET COSTS (the land thread's row beetrows, in Saturday 26 December's update:
#                            off if it costs more than 2 frames a second; asked by the graphics thread, which counted it the heaviest clutter
#                            of all, 4.6 million triangles round an eye). Normandy's live battle, seed 11, one launch, the beet hidden in turns
#                            under two placed eyes of 80 s in the thickest of it, at man height and 8 m up; eyeturns.py reads it. The dearest
#                            place there is, not a battle's usual view: from the general's height no beet is drawn
#                            (in a game with the graphics thread's far beet, tc.Speed.LeavesNear, acd574e03 on claude/project-thread-rwqi9j:
#                            the same launch also says what its far leaf gives back, the eyes standing 112 s each; 5 min)
#   speed-beet-vin    4 min  BY NAME ONLY (26 Dec)  THE SAME IN VINNITSA'S STRIPS of beet (its ticket, June): two thirds as much round the eye
#   speed-continueahead 7 min BY NAME ONLY (26 Dec)  THE SAVED WAR READ WHILE THE OPENING SCREEN IS LOOKED AT, for a night after Saturday 26
#                            December's (the whole-game thread's tc.Speed.ContinueAhead, 0 as it comes: 4e1a3c39d on
#                            claude/project-thread-an58ml; it leaves itself out of a game without it). Four launches on the whole world,
#                            without, with, with, without: CONTINUE pressed on a late German war at the first opening screen, the war
#                            looked at, one month ended. continuespan.py beside this script reads the job ReadSavedWar (all the switch can
#                            give; 276 ms at the median on 24 December) and whether the war opened, and the war a month later, are the
#                            same to the letter of their saves: A GAIN, A LOSS, NOT TO BE TOLD, or ANOTHER WAR, and then the switch stays 0.
#                            It borrows the test runs' own save, campaign-pictures-whole.json, and puts it back; no file of the player's
#   speed-rowsfirst   7 min  BY NAME ONLY (26 Dec)  A NEW WAR SET UP AND DRAWN ONCE, NOT TWICE, for a night after Saturday 26 December's (the whole-game
#                            thread's tc.Speed.RowsFirst, 0 as it comes: a1a602cd6, bundle after-5-rows-first; it leaves itself out of a game
#                            without it). What the game stands for between BEGIN and the table: 53 to 297 ms on 24 December, 834 and 886 as
#                            Japan, 841 at Anything goes. Four launches on the whole world, as history began and at Anything goes, each once
#                            beginning without the switch and once with it; in each, Germany's war and Japan's begun five times, the switch
#                            turned between them. rowsfirst.py beside this script reads the log's line "the campaign was set up in" and
#                            whether it is the same war: A GAIN, A LOSS, NOT TO BE TOLD, or ANOTHER WAR, and then the switch stays 0
#   speed-calmtour    9 min  BY NAME ONLY (25 Dec)  THE CALM TOUR AFTER A MONTH'S END, WHERE THE EYE GOES AFTER EACH STOP, for a night after
#                            Saturday 26 December's (tc.Speed.SteadyGlide, 0 as it comes; it leaves itself out in a game without it). Each
#                            stop of the tour near the player lays the whole war as it stood at that step in the frame that sends the eye
#                            on, and the month's last picture is laid in the frame that sends it home: 0.4 to 0.6 s on the whole world
#                            by the whole-game thread's reading of the logs of 24 December. The eye eases by its frame's seconds, so the
#                            frame after such a stall is the whole way in one step: a cut where Brian's calm tour meant a glide. No
#                            flight has shown it, since a flight's month skips the watch a second in. Here the month is ended WATCHED
#                            (month_wait/calm-tour.steps.txt, "end-month watched": the step player answers the month's screens and
#                            lets the tour play): Germany, September to November 1943, the whole world, TWO launches, the switch 0 and
#                            then 1. calmtour.py beside this script reads the game's own lines "Tour near him: ..." and "Calm travel:
#                            a frame of N ms ... the eye went H hundredths of the way it had left in one step": stop by stop, then THE
#                            CALM TOUR IS CUT, THE EYE GLIDES or NOTHING TO CURE HERE for each launch. It also gives the first figures
#                            of the stops' own long frames. Unmarked where a launch has NO READING (no tour, or none calm). Nothing
#                            is judged by eye: a still shows no glide
#   speed-farholes-pro  6 min  BY NAME ONLY (25 Dec)  WHAT THE FAR SHELL HOLES' BARE LEVEL SAVES LATE IN A FIGHT, for a night after Saturday 26 December's and
#                            only in a game that has the graphics thread's tc.Speed.FarHolesBare (7d6064646 on claude/project-thread-5fwj7q; 0 as it
#                            comes, nobody's pick needed: nothing is meant to be seen). A settled piece of the holes gets a second level without the
#                            loose soil that does not stand out (57 % of a hole's triangles), drawn from 250 m on. The holes pile up, so the price
#                            grows with the fight and a pair in the first minute shows nothing. ONE launch of Prokhorovka's live battle, seed 17,
#                            that begins with 2 (made, held whole), two eyes 70 m up from battle second 120 to 228 (near over the most torn ground, then the
#                            whole field of holes from the south), the switch turned to 1 and back, the launch's own picture between every
#                            two (1.5 s a window, settled 0.5 s). farholes.py beside this script (it wants eyeturns.py and plainmen.py there) tells
#                            each eye: what the far level saves of the chip, what it does to the game thread and the draw thread (it must add nothing
#                            there), how many holes lay and how many baked pieces a turn set free; the eyes together: A GAIN THE SPEED THREAD CAN
#                            READ, or NO GAIN TO BE SEEN; and the slowest bakes, to hold against a launch without the switch. Unmarked where a launch
#                            has NO READING. The bar for 1 by default is that gain AND the same pictures (speed-farholes-ride)
#   speed-farholes-nor  6 min  BY NAME ONLY (25 Dec)  THE SAME IN NORMANDY's live battle, seed 11, from battle second 201 to 282: the whole field of holes
#                            from behind the attack, then the defence's west end
#   speed-farholes-ride 9 min  BY NAME ONLY (25 Dec)  THE CHANGE OF LEVEL TO LOOK AT: Prokhorovka twice, the switch at 1 and at 2 from the launch, ONE placed
#                            eye 70 m up riding 420 m straight in over the most torn ground from battle second 170, a still every second
#                            through the usual 50 degree lens. No timing: shots/speed-farholes-ride-bare against -whole, still for still. WRONG is a
#                            patch of holes changing from one still to the next, a line across the field some 250 m out, far holes swept clean, or
#                            small shadows lost far off. The graphics thread's and the land thread's to judge
#   speed-farholes-snow 8 min  BY NAME ONLY (25 Dec)  THE SAME TO LOOK AT UNDER SNOW, where dark clods on white are what could show: the land thread's ticket
#                            of Orel in January twice (1, then 2), one eye held 70 m up over the open ground east of the wood from battle second 150
#                            to 200, a still every 5 s: shots/speed-farholes-snow-bare against -whole. It leaves itself out without the ticket
#   speed-farholes-city 8 min  BY NAME ONLY (25 Dec)  AND IN A CITY's pale dust: the land thread's ticket of Kharkov in July twice, one eye held 70 m up over
#                            the western suburb's yards from battle second 170 to 220, a still every 5 s
#   speed-farholes-dusk 9 min  BY NAME ONLY (25 Dec)  AND UNDER A LOW SUN, where baked holes throw shadows and the cloud's painter throws none (the graphics
#                            thread's MAC-FLIGHTS.md part 8: far holes must not lose a stubble of small shadows): Prokhorovka's live battle, seed 17,
#                            twice at seven in the evening by the land thread's launch word -TheaterLandHour=19, the rows hours and longshadows asked
#                            on for the run (without the low sun's own light the ground goes nearly black). The sun stands 8 degrees up in the
#                            west-north-west, a clod of 0.3 m throws 2 m of shadow; one eye held 70 m up looking north, across that light, over the
#                            most torn ground from battle second 170 to 228, a still every 5 s
#   speed-keepships    12 min BY NAME ONLY (25 Dec)  A FLEET MADE AGAIN KEEPS THE SHIPS THAT STAND THERE, for a night after Saturday 26 December's
#                            (the map graphics thread's tc.Speed.KeepShips, 0 as it comes, 1 to try: 08ede14fc on
#                            claude/project-thread-e1kzau; it leaves itself out in a game without it, whose step player has no "set", or
#                            whose tree has no Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz). ONE launch of at most 15
#                            minutes on the whole world: the Pacific run's America of March 1942 (37 fleets, 30 seen whole) opened
#                            FOUR times, the switch 0, 1, 1, 0 by a step before each opening, tc.Speed.PiecesSpread held at 0, and
#                            Switzerland's war of March 1944 for a moment between two of them, so that every fleet is made again. Each
#                            time a view of the seas round Britain is held still (eight looks at London from far in a row; without
#                            the switch a fleet at sea is handed to the draw thread every frame), then March and April are played
#                            with their tours. piecesspread.py --switch=tc.Speed.KeepShips: the draw thread's ms a frame in the view
#                            held still, twin by twin, and the frame that lays each month with ShowFleets and the longest single
#                            piece made in it. KSMORE=<name=value,...> adds settings to the launch.
#   speed-deckplanes   12 min BY NAME ONLY (26 Dec)  WHAT THE MAP'S ARMY AND FLEET PIECES COST, AND THEIR DECKS' FIGHTERS IN A PLAIN FORM, for
#                            a night after Saturday 26 December's (the graphics thread's tc.Speed.DeckPlanes, 0 as it comes, 1 to try:
#                            ae0a44dfa on claude/project-thread-rwqi9j; it leaves itself out in a game without it, whose step player has
#                            no "set", or whose tree has not the two saved wars). A fleet's deck fighters come in a unit card's finest
#                            form, some 28,000 to 45,000 triangles each. ONE launch of at most 15 minutes on the whole world, the map
#                            drawn at its window's full size: the war of speed-keepships opened FOUR times, the switch 0, 1, 1, 0 by a
#                            step before each opening, Switzerland's war for a moment between two of them. Each time the Peloponnese
#                            from far is held still (the most ships' triangles in one picture), with the pieces, without their models
#                            (tc.Speed.ProbeHide=Body+Hull) and with them again, then March is played with its tour. piecesspread.py
#                            --switch=tc.Speed.DeckPlanes: what the models cost the chip each way, whether the census shows fewer
#                            triangles with the switch, and the frame that lays the month. Under some 0.3 ms at 0 the graphics thread
#                            asks for no more. DPMORE=<name=value,...> adds settings to the launch.
#   speed-borders     16 min BY NAME ONLY (26 Dec)  THE STOP AS A PROVINCE FALLS, for a night after Saturday 26 December's (the whole-game
#                            thread's tc.Speed.BordersSquares, 0 as it comes, 1 to try: 32c3c4103 on claude/project-thread-an58ml; it leaves
#                            itself out in a game without it, or whose step player has no "set" or no watched month). One province that
#                            falls had every border line of the world turned over: frames of 89 to 105 ms on 24 December. ONE launch of
#                            at most 22 minutes on the whole world: Germany's war of September 1943 opened FOUR times, the switch 0, 1, 1,
#                            0 by a step before each opening. Each time Berlin from far is held still, with the borders and without them
#                            (tc.Speed.ProbeHide=Borders), at tc.Speed.MapRuns 0 and 1, then September is played with its tour and October
#                            hurried: 35 provinces change hands. bordersquares.py: how many layings of the borders were a stop of 50 ms or
#                            more each way, their own ms, the points handed over, and what the squares' draws cost the draw thread while
#                            the map stands still (over 0.3 ms a frame asks for larger squares, one number). In a game with that thread's
#                            tc.Speed.RestSpread (f1b5447a6, 0 as it comes) November and December are played too, the rest of the table
#                            laid in one frame or in parts (2), each month twice each way: the longest frame, and the part that made it;
#                            December with its tour, for the stops the camera makes there (28c8a40ab) (11 minutes without the two). In a
#                            game with its tc.Speed.PaintPatches (ad89c53fb, 0 as it comes) September and October take turns with that,
#                            each month twice each way, once with either kind of borders, in the same minutes: paintpatches.py says what
#                            the map's paint takes as ground changes hands (77 ms at the median and 175 at worst on 24 December) and as
#                            the season turns, and whether its many small boxes show on the draw thread. BQMORE=<name=value,...> adds
#                            settings to the launch.
#   speed-leanpieces    8 min BY NAME ONLY (26 Dec)  THE HITCH AS THE EYE GOES DOWN OVER THE ARMIES AND UP AGAIN, for a night after Saturday 26
#                            December's (the whole-game thread's tc.Speed.LeanStill 2, 0 as it comes: 0c9abdac7 on
#                            claude/project-thread-an58ml; it leaves itself out in a game without it, or whose step player has no "set").
#                            At 7,000 units the shadows of all pieces near are switched in one frame and every point of their models is
#                            turned over: 33 ms of a frame of 39 to 48 on 24 December, down and up again. ONE launch of at most 13
#                            minutes on the whole world: Germany's war of September 1943 opened FOUR times, the switch 1, 2, 2, 1 by a
#                            step before each opening (at 1 the pieces are as at 0, and the ground, towns and woods lean in all four),
#                            Switzerland's war for a moment between two of them, so that every piece is made again. Each time the wheel
#                            is turned from 19,990 units to the ground and back, twice, over Vienna. zoomride.py: the frames over 33 ms
#                            of a ride and the longest, the hand-over's ms and points, whether the switch reached the pieces, each turn
#                            by itself. The memory needs two launches (speed-leanstill-nor's way). LPMORE=<name=value,...> adds settings.
#   speed-piecesspread 12 min BY NAME ONLY (25 Dec)  THE MAP'S ARMIES AND FLEETS MADE ONLY WHERE THEY ARE SEEN, for a night after Saturday 26
#                            December's (the map graphics thread's tc.Speed.PiecesSpread, 0 as it comes, 3 the value to try: cb2666cd7 on
#                            claude/project-thread-e1kzau; it leaves itself out in a game without it, or whose step player has no "set").
#                            A month's end made some 180 of the world's 310 pieces again in the frame that lays the war, 270 to 360 ms
#                            of it on the Mac. ONE launch of at most 15 minutes on the whole world: Germany's September and October 1943
#                            with their tours left to play, FOUR times, the switch 0, 3, 3, 0 by a step between them, so every frame
#                            has its twin in the same launch. piecesspread.py: the frame that lays each month (game thread, ShowArmies,
#                            the pieces made in it and the longest single one), each stop of the tour, the war's opening, the frames
#                            in the eye's calm travel, and what KeepPieces takes in the frames after (a great fleet made whole in one
#                            frame is what could speak against the switch). PSMORE=<name=value,...> adds settings to the launch.
#   speed-quickstart  1 min  BY NAME ONLY (25 Dec)  THE SECONDS BEFORE THE ENGINE IS STARTED AT ALL, for a night after Saturday 26 December's, in a tree
#                            that has the whole-game thread's Tools/quick_start (its 4bd265d1c on claude/project-thread-9ilk9l: a kit, and a patch to
#                            the Play icon that is NOT laid on). NO LAUNCH, and both of the kit's scripts only read. The Play icon does four things at
#                            every double-click before Unreal is started (the build tool, the rules' bundle, the music's and the sounds' stamps), some
#                            4 to 5 s where nothing changed, by one Mac figure and the cloud's. fresh.sh key says whether the quick look that would
#                            take their place can write its note on this tree, or what stands in the way; time.sh prices the four and the quick look
#                            three times (the rules bundled into a temporary file). The build tool is asked only with QSBUILD=1: on a tree that is not
#                            built it would COMPILE. QSTREE=<a game's folder> looks at another tree with the kit in it, for one the tree the Play icon
#                            starts. Marked where time.sh gave a run's line. The patch goes on the Play icon only with Brian's yes, which is not asked
#                            here.
#   speed-launchtrim 11 min  BY NAME ONLY (25 Dec)  THE GAME STARTED WITHOUT THE ENGINE ADD-ONS IT NEVER TOUCHES, for a night after Saturday 26
#                            December's: the whole-game thread's launch trim (8cd7f0c8b on claude/project-thread-9ilk9l, Tools/launch_trim),
#                            a TRIAL and no game code. A launch mounts 263 of Unreal's plugins and loads 250 libraries out of them, 2.5 s
#                            of every launch by the 46 full logs of 23 December; the game's code links one. Unreal's plugin manager reads
#                            a launch word, -DisablePlugins=A,B,C, seen in 5.4's source only: whether this Mac's 5.8.4 takes it is the
#                            first thing told (its own PluginManager.cpp is looked into where the engine's source is installed, then
#                            the first launch's log). speed-groundahead's sitting, EIGHT launches: as built (its own log gives the kit's
#                            trimwords.py the plugins this engine mounts), list B (everything but three kept plugins) and list A (what
#                            is foreign to a running Mac game) ONCE EACH TO THROW AWAY, since a first launch with another set of plugins
#                            may make shaders anew, then B, A, A, B and as built again. trimread.py of the kit reads them: the plugins
#                            and libraries gone and their seconds, the asset search's files and seconds, the engine's total over the
#                            set only, and THE WORD WAS NOT TAKEN, STILL MOUNTED, DID NOT START, NEW IN ITS LOG (with list B a warning
#                            about InterchangePipelines classes is expected), IT WORKED AT SHADERS. ITS CONDITIONS: a judged launch
#                            with a word that has not written "Engine is initialized" after 60 s is stopped (a thrown-away one after
#                            150 s) and that LIST is not flown again (the other still is: list A is the careful one); neither is a list
#                            the engine mounted every plugin under; not begun under 2500 MB free, and no further launch with a word once
#                            those have taken 800 MB of the disk (shaders made anew go into the cache store). TO LOOK AT: the three pictures of the launches with list B
#                            (speed-launchtrim-4, -7) beside those as built (-1, -8): the same. Nothing of this goes onto the game's
#                            own launch line by this piece: that is the Mac update manager's, and Brian is asked first
#   speed-lookswith-vin, speed-looksbare-vin  5 min each  BY NAME ONLY (25 Dec)  WHICH OF THE NEW LOOKS IS THE DEAR ONE, for Saturday 26 December's
#                            night, when a pair "every look in" and "every look out" (looks-1/2, vin-1/2) is more than 2 frames a second apart, or
#                            cannot be told for the heat: the two launches, the one WITH first, straight after one another. Vinnitsa's ticket with
#                            nobody at a side under three placed eyes (the general's height over the river; the standing corn; low on the bank by
#                            the bridge), what each of six looks draws hidden in turns with the launch's own picture between every two (2 s a
#                            window, settled 1 s): the ground (fieldrows), the grass and corn (thickgrass), the sky (filmsky), the river and its reeds
#                            (riverwater), what is built (wallwork), the tracks (trackprints). The second launch hides the same parts with the
#                            six rows off, so a part's cost with its look less its cost without is the look's own price. lookprice.py beside
#                            this script tells it: each look in each view with its error, the dearest first, and the fewest to take off so that
#                            the rest stays within 2 frames a second. It judges no row; it names the row to try. Not told: openshot, hours,
#                            trenches, longshadows (laid only in the general's own view), shell bursts, rain, snow, city, desert, rice
#   speed-cornwith-pro, speed-cornbare-pro  4 min each  BY NAME ONLY (25 Dec)  THE THICK GRASS WHERE IT WEIGHS MOST: A LOW EYE IN STANDING CORN. The
#                            graphics thread counted Saturday's tree in the cloud (25 December, /mnt/project-files/art-waste/reports/
#                            saturday-looks.md part 4): the row thickgrass is lighter in triangles than the grass before it everywhere, and from
#                            70 m up it sends nothing, but its cards are see-through-tested: at man height in Prokhorovka's corn the cards alone
#                            send 9.3 pictures of such dots where the old solid corn's whole view sent 2.7 (Vinnitsa, where the pair above
#                            stands in the corn, 2.6 to 3.8; Normandy 1.2). So the pair above does not price the row's dear place. These two
#                            launches, the one WITH first, straight after one another: Prokhorovka's live battle (seed 17, wheat round both
#                            eyes), nobody in command, under the count's two film shots at man height, 60 s each in the quiet first two minutes
#                            (1500/960 looking at 1500/1000, a 45 degree lens; 1530/1010 looking at 1480/1030, a 40 degree lens; both 2.2 m
#                            up), the grass and corn hidden in turns with the launch's own picture between every two (2 s a window, settled
#                            1 s): about fifteen pairs an eye. The second launch does the same with the row off, so what the grass costs with
#                            the row less what it costs without is the row's own price there; lookprice.py tells it with its give or take and
#                            says what 2 frames a second are in that view. Each launch is stopped at 240 s. It judges no row. A launch that
#                            hid nothing under an eye (no grass there) ends unmarked
#   speed-grandwar-pro  7 min  BY NAME ONLY (25 Dec)  WHAT THE WAR ON THE SKYLINE AND THE SMOKE OVER A LONG FIGHT COST, for the night after Saturday
#                            26 December's, which has them on (the grand thread, 26 Dec: their price decides whether they stay): the rows farfront (smoke columns, far
#                            barrages and gun flashes beyond the field's edge, one mesh LandFarWar) and battlesmoke (the smoke of shells, guns
#                            and burning tanks gathered in banks, one mesh LandBanks) of the thread "Make land battles grand and epic". The
#                            speed thread's budget for both together is 0.4 ms of the chip in the general's view and 0.6 ms in the film's,
#                            which no pair of flights can tell (two launches differ by 2 ms from the heat alone). So ONE launch: Prokhorovka's
#                            live battle, seed 17, nobody in command, both rows on by their trial words, under four placed eyes of 60 s: the
#                            general's height from battle second 50, low as the film stands from 96, then the same two again from 150 and 198,
#                            when smoke has gathered. Each mesh is hidden in turns, and both, the launch's own
#                            picture between every two (1 s a window, settled 1 s). grandprice.py beside this script tells each view: the far war,
#                            the banks, both together WITHIN or OVER that view's budget, or NOT TO BE TOLD. Not told: the thicker haze (the
#                            same fog pass), the grand opening and the film's big shots (a camera's path). The eyes were set by that battle fought
#                            in the cloud with every rule the game ships (26 Dec: the lines meet from second 47, it ends at 231; until
#                            then they stood by a fight without those rules, which lasted to 333), not flown: each eye's first still says whether
#                            skyline and smoke stood in it, and the reader says if the fight ended sooner than in the cloud
#   speed-grandworst-pro 7 min  BY NAME ONLY (25 Dec)  THE SAME WHERE THE TWO LOOKS FILL THE PICTURE, beside speed-grandwar-pro and on its terms (the
#                            night after Saturday 26 December's). That piece's eyes stand
#                            where the armies meet. The land thread counted, in the same battle fought in the cloud, how much of the
#                            picture its cards cover, coat over coat; counted again on 26 Dec with the game's own rules: 20 to 60 % under those
#                            four eyes, 23 to 30 % on the field's mean, but some 115 % low at 1800, 1100 and 105 % from 70 m there while the armies
#                            close (seconds 40 to 136), and 115 % and 105 % at 1900, 1100 after that, each looking due north: the worst of a
#                            100 m grid and twelve headings, a 40 degree lens. The budget
#                            should hold there too. So the same battle once more under four eyes: the first place low from second 50 and high from
#                            96, the second low from 150 and high from 198, the same turns, each looking as the count looked (the low eye 0.02 rad
#                            upward, so at 10 m over the ground 400 m off; the high one 0.12 rad down, so at 22 m). grandprice.py --worst reads
#                            it. OVER here while speed-grandwar-pro is WITHIN is the land thread's to cure (thinner smoke near the lens), no word
#                            against the rows
#   speed-grandfires-pro 7 min  BY NAME ONLY (26 Dec)  WHAT BURNING FIELDS COST, beside the two grand pieces above and on their terms: the grand
#                            thread's row fieldfires (ripe wheat and dry grass that catch fire round burning tanks), on since 26 December with
#                            farfront and battlesmoke for the update after Saturday 26 December's, so their price decides whether they stay. ONE
#                            launch of the same battle under four eyes round its fires: 45 m from one, 45 m from another, the general's height over
#                            the second, the general's height over a third. Hidden in turns: the flames and their smoke (one mesh LandFieldFires), the
#                            black ground (LandBurnt, a mesh for each 32 m), and, every second time, those with the skyline and the banks, which
#                            the budgets of 0.4 and 0.6 ms are for together. grandprice.py --fires tells each, how near a field burned to what each eye looks at, and the
#                            game thread's own ms for them. The eyes were chosen by that battle fought in the cloud with every
#                            rule the game ships (26 Dec: the first ones, set the night before, stood by a fight without those rules, whose fires lay
#                            elsewhere): flames and smoke lie some 3.4 coats over the picture under the first two, 1.9 under the third, 1.6 under
#                            the last. OVER here is the land thread's to cure
#                            (thinner smoke near the lens first). A launch in which no field burned before an eye is not marked
#   speed-townschanged 13 min BY NAME ONLY (25 Dec)  ONLY THE CHANGED TOWNS LAID AGAIN, for the night after Saturday 26 December's: the whole-game
#                            thread's tc.Speed.TownsChanged, 0 as it comes. Whenever one town of the campaign map changes, every town is
#                            raised again and every square of country laid afresh: 203 to 278 ms of the game thread on the whole world on
#                            24 December and 48 to 120 ms more handing the models over, twice as a sitting's first war opens and again
#                            when a yard is seated or a works wrecked. One step run on the whole world (four wars opened, two months played,
#                            Berlin looked at from near, the middle and far, Kiev before and after the month that wrecks one of its works: the
#                            first month of the Pacific run's America of March 1942, by the rules played in the cloud and the Mac's log of 24
#                            December; Germany's month of January 1944 wrecks none), flown four times: the switch off, on, on, off.
#                            townsbuilt.py beside this script reads the game's own line "Towns built in N ms: raised in N, ..." building
#                            by building: SPARES, NOT TO BE TOLD, or NO READING (and then unmarked). It also tells, from the flights
#                            without the switch, how a building splits between raising and laying, which no log told before. TO LOOK
#                            AT: the steps' pictures with the switch beside those without, the same towns. Only in a game that has it
#   speed-plainmen-vin  6 min  BY NAME ONLY (25 Dec)  WHAT THE FAR MEN'S PLAINER BODY SAVES, for the night after Saturday 26 December's and only in a
#                            game that has the graphics thread's tc.Speed.PlainMen (aadd76e7c on claude/project-thread-5fwj7q; 0 as it comes, nobody's pick
#                            needed: nothing is meant to be seen). A far dressed man gets a body of 0.63 of the points and 0.83 of the triangles, worn
#                            under 26 of the window's lines tall; its guess is 0.2 to 0.35 ms of the chip, which no pair of flights can tell. So ONE launch
#                            of Vinnitsa that begins with 2 (made, worn by no one), two eyes at the general's height (over the river, then along the
#                            defence's line from the west), the switch turned to 1 and back, the launch's own picture between every two (1.5 s a window,
#                            settled 0.5 s). plainmen.py beside this script tells each eye: what the body saves of the chip, what it does to the game
#                            thread and the draw thread (it must add nothing there), how many men wore it; then the eyes together: A GAIN THE SPEED
#                            THREAD CAN READ, or NO GAIN TO BE SEEN. The bar for 1 by default is that gain AND the same pictures (speed-plainmen-ride)
#   speed-plainmen-nor  6 min  BY NAME ONLY (25 Dec)  THE SAME IN NORMANDY's live battle, seed 11, where every man is at the farthest size from the
#                            general's height: behind the attack, then behind the defence
#   speed-plainmen-ride 5 min  BY NAME ONLY (25 Dec)  THE HAND-OVER TO LOOK AT (asked by the land thread): Normandy twice, the switch at 1 and at 2 from
#                            the launch, ONE placed eye riding 95 m straight in over kneeling, firing men from battle second 208, a still every
#                            second. No timing: shots/speed-plainmen-ride-worn against -made, still for still. WRONG is a man's tone or outline jumping
#                            from one still to the next, or a row of men changing together. The graphics thread's and the land thread's to judge
#   speed-landopen   9 min  BY NAME ONLY (25 Dec)  THE WAIT AND THE STOPS AS A LAND BATTLE OPENS, for the night after Saturday 26 December's: from the
#                            click the map stands still 3 to 8 s, then the field shows for a third of a second and stands still three to seven
#                            times more (26 openings of 24 December). Normandy's live battle opened five times, nobody in command, one placed eye
#                            among the men for eight seconds and out: without either switch, with tc.Speed.StraightCloth (the men's meshes made over
#                            all the cores: the first piece, 1.2 s there, should fall under half), with that and tc.Speed.BattleCard (a title card
#                            before it all until the picture runs), with the first and tc.Speed.QuickField=15 (the field itself laid over all the
#                            cores: the wait from the click, 7.4 s there, should fall by some three; left out in a game without it), and without
#                            any again. The ship list's rows straightcloth and battlecard set both
#                            on (Brian's card of 25 December), so each launch names what it flies. landopen.py beside this script tells it, firstpiece.py the parts of
#                            it. TO LOOK AT: the stills of speed-landopen-2 and -4 beside speed-landopen-1's, every man dressed the same and in -4
#                            every field, hedge, tree and house where it stood; and in
#                            speed-landopen-3's folder normandy-1944-warm-shelf.png, the card itself as Slate draws it (a still taken behind it,
#                            which costs that launch one stop). Only in a game that has the two
#   speed-pictures   4 min  BY NAME ONLY (25 Dec), THE LAST STEP OF AN UPDATE MORE THAN A TEST: every picture of the project made ready for this
#                            Mac's chip once (-TheaterPicturesAhead; Campaign/PicturesAhead.h), so that no plane or tank is met for the first
#                            time in a battle: the first Wellington stood the picture for 4.3 s on 24 December, the first LeO 451 for 2.6 s.
#                            The launch loads one after another, says how many had to be made and quits by itself; a second launch says whether
#                            they were kept (it should make none). It leaves 1.5 GB of the disk alone. First time some minutes, after an
#                            update as long as its new pictures take. Only in a game that knows the word
#   speed-wired-nor   7 min  WHAT STUTTERS NORMANDY ON A WARM MAC, THE CHIP'S HEAT OR THE MAC'S MEMORY: Normandy's live battle as built,
#                            unbilled, nothing set, and beside it wiredwatch.py notes the Mac's memory five times a second and the graphics
#                            driver's own counts every 0.4 s (vm_stat, ioreg, sysctl iogpu once: all three only read, none needs a right
#                            beyond the user's, nothing on the Mac is set or changed; the watcher is stopped by its number when the flight
#                            ends and stops itself with this script). Normandy's one-second stutters (the chip five to ten times slower
#                            with nothing made, in rows 4.3 s apart, on a warm Mac only) were read as the fanless Mac holding its chip back.
#                            The second reading (25 December, from reports of other Metal programs and of Unreal 5.8 on Apple silicon):
#                            since macOS 15 the system takes a program's graphics memory out of residency some seconds after its last
#                            declared use and wires it back at the next, and every pass waits meanwhile. wiredstorm.py sets the readings
#                            under the log's stutters: wired memory moving by hundreds of MB in step with them and the chip idle inside
#                            them is the memory; wired memory level and the chip busy is the heat. Its last line says which the numbers
#                            fit; the speed thread judges. IT NEEDS A WARM MAC (no stutter, no reading: its line says the heat levels
#                            met; fly it again by name straight after other battles). The readings stay in speed/wired/ (under 1 MB).
#                            MEMWATCH=1 before the command sets the same watcher beside every flight of any pieces named.
#   speed-wiredbill-nor 7 min  by its name only: the same flight with the engine's bill of the first 12,000 frames (-csvGpuStats and the
#                            shadow maps' counts), so that stormbill.py says of each stutter in them whether every pass slowed alike
#                            (the chip as a whole: either reading) or a few passes (the game's own drawing); about 20 MB more on the disk
#   speed-leanstill-nor 7 min  WHAT THE LEAN STILL MODELS LEAVE OF THE MAC'S MEMORY UNDER A BATTLE (since 25 Dec 06:02Z, after speed-own-nor): the
#                            whole-game thread's tc.Speed.LeanStill (off as it comes) lets the campaign table's largest still models, the
#                            ground's tiles and the squares of towns and woods, give Unreal's editing copy of their points back, 96 bytes
#                            a point. The table lies put away under every battle, so that is memory a battle never uses. speed-wired-nor's
#                            flight again with the switch on by name (it is read as a model is made), the watcher beside it; memside.py
#                            beside this script sets the two flights' readings side by side: pages free, wired down and in the compressor
#                            at the run's middle, pages pressed and written out over the run. RIGHT: the same battle, the same picture,
#                            more room. Two launches differ by some 150 MB themselves; under that the reader says so. The stutters are
#                            counted as speed-wired-nor's are: fewer would be the lead worth a second night. A game without the switch
#                            leaves this piece out, unmarked
#   speed-lean-gen    6 min  the lean ways of speed-lean-vin in the general's view (Vinnitsa's step run), where the smoke is thickest: the
#                            day's bills put the fight's extra time beside the smoke's sending there and beside the vehicles' drawing in the film
#   speed-leaves-vin  7 min  WHAT tc.Speed.StillLeaves GIVES, unbilled, Vinnitsa's step run: "grass" (1), "trees" (2), "both" (3) in turns.
#                            Expected 0.3 to 0.6 ms of the general's fight for "both"; under 0.3 it is not worth its look. Each turn
#                            makes the proxies of some 30 to 60 kinds of copies again (the log says how many): settled 2.5 s. The fight
#                            is also HELD twice (100 and 140 s): in a game with the held timing the chip's ms on the standing picture
#                            under each, read twice, is the finest reading of what the switch saves (two readings of one setting say
#                            how far a difference of a few tenths can be trusted); the stills (speed/leafpairs) must be alike
#   speed-leaves-off, speed-leaves-on  4 min each  HOW IT LOOKS, and only worth flying if speed-leaves-vin gave 0.3 ms or more: the day's
#                            size pair's own launch and cameras, once as built and once with tc.Speed.StillLeaves=3. A still cannot say: leaves
#                            stand still in a held view. Look in the film's photographs and the six cameras' rows of stills at the NEAREST
#                            leaves, grass and corn while they sway: blurred, doubled or crawling against "off". sizelook.py reads the two
#                            folders as it read the size pair's (its "crawl" figure is the one). Nothing here judges it: pictures for Brian
#   speed-pipes-vin   5 min  WHAT FREEZES A BATTLE'S FIRST SECONDS: the picture stood for a second as a battle began and for half a second at the
#                            film's first close shot, in every run alike. In the day's billed step run Unreal's own count says why: pipelines (PSOs)
#                            made at the moment of drawing, 11 as the first tree went down, 15 in the six frames after the film's first cut. This is
#                            that billed step run again WITHOUT the cure (tc.Speed.WarmField=0 by name, since the ship list sets it on from 26 Dec),
#                            with the engine's settings for making pipelines ahead printed at frame 700. No ProfileGPU trees, no rhi.Metal.Sample
#                            settings. The engine's own account of each pipeline made late (r.PSOPrecache.Validation) is not in the editor's binary
#                            (Mac, 24 Dec), so a game with tc.Speed.WarmTell is asked for its own: a line for each kind of mesh and paint the Mac
#                            draws for the first time after the battle's opening (Battle/LandBattleTell.cpp). Printed (pipes.py beside this
#                            script): each burst, when it came and what had just happened, and under it the names the game gave there: what a
#                            cure has to ask for ahead of time. Its frame rate is not a reading. Needs nothing in the game
#                            (25 Dec) Under it the plain verdict of fightstart.py beside this script, from the log's long frames alone: A FREEZE,
#                            A HITCH or SMOOTH as the fight begins, at the first thing knocked down and at the film's first close cut. The
#                            same reader takes any land battle's log, a sitting Brian played himself too: python3 -I fightstart.py <logs>
#   speed-warm-vin    5 min  DOES THE CURE WORK: the same billed step run as speed-pipes-vin with tc.Speed.WarmField=1: as the field comes up the game
#                            hangs a sheet of 2 mm in each paint its own meshes wear round the eye, outside the picture, with a fallen copy of each
#                            kind of tree (Battle/LandBattleWarm.cpp), so that the Mac makes those shaders and pipelines at the opening. Read beside
#                            speed-pipes-vin, the same run without it (pipes.py prints both alike): "In the battle after that" should fall from
#                            some 28 pipelines in 4 bursts and 1.3 s of standing picture to 24 in 6 and a third of a second or less (the Mac, 24 Dec:
#                            none in the 198 frames after the fight began), "As the field came up" grows by what moved there, and the game's own
#                            line says which paints hung and how long the opening took for it. THE ROW warmfield STAYS ON ONLY IF THIS REPEATS
#                            (Brian's card of 24 Dec 19:46Z); if the freeze at the fight's start is back, tell the speed thread and the row goes
#                            off. The bursts left (the film's first close cuts) now have the game's names under them: the next sheets to hang.
#                            A game without the switch leaves this piece out, unmarked
#   speed-pipes2-vin  5 min  BY NAME ONLY (25 Dec)  WHAT THE MAC KEEPS FROM ONE LAUNCH TO THE NEXT: speed-pipes-vin's launch again, word for word. In
#                            the night of 24 to 25 Dec neither freeze flight froze: the first fallen tree was the same work as on the 24th by the
#                            engine's own bill (9 shaders, 8 pipelines, 61,000 copies laid again) and took 23 ms, not 991. What differed: on the
#                            24th the disk was under 2 GiB free and the engine's cache store refused every write (915 in that flight, six in the
#                            frozen second), so no launch could keep what it prepared. FLY speed-pipes-vin FIRST AFTER A NEW BUILD AND THIS ONE
#                            RIGHT AFTER IT, with 3 GB or more free: the first pays for whatever the build made new (25 Dec: 14.9 s at the launch,
#                            3.8 s as the field came up, 71 ms a shader), the second should find it kept (21 ms a shader four minutes later).
#                            Printed after pipes.py's reading: both flights' sums side by side. Since 25 Dec the speed log also says when the
#                            engine was at work on shaders (two lines, Campaign/ShaderSpell.h); pipes.py sets each spell under its burst
#   speed-coldpipes-vin, speed-coldwarm-vin, speed-coldagain-vin  5 min each  BY NAME ONLY (25 Dec)  THE FREEZE ASKED BACK ON PURPOSE, as far as launch
#                            words can: the billed step run drawn in a colour format of the scene's picture that no flight or sitting on this Mac
#                            has used (r.SceneColorFormat 1, ten bits a colour; 0, eight bits, for the middle one; the game draws in 3, the bills
#                            before 25 Dec in 4), so that every pipeline of the lit picture is new to the Mac's own store of them, whatever was
#                            flown before. coldpipes: tc.Speed.WarmField=0, does the fight's start freeze again when the pipelines are new.
#                            coldwarm: tc.Speed.WarmField=1 in the other format, does the cure take it out of the fight when all is new.
#                            coldagain: coldpipes' launch again, after it: does the Mac keep pipelines from one launch to the next (set beside
#                            coldpipes as speed-pipes2-vin is beside speed-pipes-vin). THE PICTURE OF THESE THREE IS NOT TO BE JUDGED (bright
#                            parts clip, colours band). What they do NOT make new: the shaders themselves (the engine's cache store keeps those
#                            by their text, whatever the format) and the passes without a colour picture (depth, shadows). So a smooth coldpipes
#                            with pipelines made says the freeze of 24 Dec was not the chip's pipelines but shaders compiled anew, which only a
#                            store that cannot write brings back. Each says whether its format took (the engine's own word at frame 706); a
#                            flight whose format did not take is a plain one
#                            (and a test for ONE night a build: what a format's flights made the Mac may keep, so the same format is
#                            new only until it has been flown)
#   speed-coldjobs-vin, speed-coldjobswarm-vin  about 8 min each, 25 at most  BY NAME ONLY (25 Dec)  THE FREEZE ASKED BACK ON PURPOSE, THE NEARER WAY,
#                            AND THE PAIR THAT DECIDES THE ROW warmfield: a plain step run of Vinnitsa (no bill) with the engine's stores of
#                            compiled shaders switched off for materials (launch word -nomaterialshaderddc, and r.ShaderCompiler.JobCacheDDC=0
#                            in the -TheaterSet word), so that the Mac compiles everything the battle draws as if it had kept nothing: the
#                            state of 24 Dec, when the disk was full and the store took no write. coldjobs: tc.Speed.WarmField=0, the first
#                            thing knocked down should freeze as it did then. coldjobswarm: tc.Speed.WarmField=1, the cure should have its
#                            paints compiled at the opening and the fight smooth. Read fightstart.py's three lines of each: A FREEZE at THE
#                            FIRST THING KNOCKED DOWN without the cure and SMOOTH there with it is the card's "shows the same". NEVER FLOWN
#                            BY 25 DEC, and what the two words do is not read in the engine's source (only their names were found there), so
#                            each flight says first whether it was A COLD START or NOT (the battle's own wait for its materials, the speed
#                            log's spells of shader work); a flight that was not cold is a plain one. While the battle waits the screen says
#                            GETTING THE BATTLEFIELD READY, up to four minutes. They write no shader into the store, and what they compile
#                            is gone with the launch, so they can be flown any night. FLY THEM AFTER EVERY TIMED FLIGHT OF THE NIGHT OR GIVE
#                            THE MAC ITS REST AFTER THEM: minutes of compiling on every core warm it. Needs the speed log's two lines
#                            (Campaign/ShaderSpell.h) in the built game
#   speed-coldall-vin, speed-coldallwarm-vin  perhaps half an hour each, 45 min at most  BY NAME ONLY (25 Dec)  the same pair with the launch word
#                            -noshaderddc alone: every store of shaders off from the first moment, the engine's own too, so the launch
#                            itself compiles for a long time before anything shows. ONLY where coldjobs said NOT A COLD START, and only in a
#                            night with an hour to spare
#   speed-twins-vin   5 min  DOES THE NEXT CURE WORK: speed-warm-vin again with tc.Speed.WarmTwins=1 beside tc.Speed.WarmField=1. What the shelf
#                            left (Mac, 24 Dec): the film's first close shot of men stood 115 ms and its first close shot of a vehicle 153 ms,
#                            each with one paint first drawn. Those are instanced meshes of kinds no instance of which is in the opening's
#                            picture (a dressed man's nearer levels wear M_LandCloth, his farthest M_LandClothFar; what is laid only near the
#                            eye), and in a game run from the editor's binary a paint's shaders come at its first draw. With the switch the
#                            shelf also holds a twin, a thousandth of its size, of every kind of instanced mesh the battle has made, drawn yet
#                            or not. Read beside speed-warm-vin (pipes.py prints both alike): "In the battle after that" should lose the two
#                            bursts at the film's first cuts to a track shot and a tank shot (24 pipelines in 6 bursts, a third of a second,
#                            on 24 Dec), "As the field came up" grows by the twins' own, and the game's second line names the kinds twinned.
#                            The names still under a burst (tc.Speed.WarmTell) say what no twin covered. The opening must not be much longer:
#                            the shelf's line gives its seconds beside speed-warm-vin's. Nothing is switched on by this piece: the variable
#                            comes 0 and has no row. A game without the switch leaves this piece out, unmarked
#   speed-warmlean-vin 5 min DOES THE CURE HOLD WITH THE LEAN WAYS, AND DOES ANYTHING OF IT SHOW: speed-warm-vin again with the lean ways on beside
#                            it (tc.Speed.LeanTracks, LeanPuffs, NewsCores, as this game has them). With them a track's links and the smoke are
#                            drawn by the game's own proxies and not the procedural mesh's, and whether a sheet hung as a plain procedural mesh
#                            spares THEIR pipelines is not known: read "In the battle after that" beside speed-warm-vin's. Alike: the cure and the
#                            lean ways can go on together. More bursts here: the names under them say which kind the shelf must hang as well,
#                            before both are switched on. In a game with tc.Speed.WarmTell this flight also takes ONE STILL while the shelf hangs
#                            (vinnitsa-...-warm-shelf.png among its step pictures; the log's line says where): look at it for a speck or a dark
#                            dot near the middle and the top of the picture; there should be none. (Taken here and not in speed-warm-vin, whose
#                            opening is timed.) A game without the switch or without tc.Speed.LeanTracks leaves this piece out, unmarked
#   speed-crowns-nor, speed-crowns-pro  3 min each  WHAT THE WOODS OUT TO THE SKYLINE COST (the land thread's row farcrowns, ON as a repair since 25 Dec: past the
#                            trees' reach every tree stands on to 3,200 m as some 25 plain triangles with no picture and no shadow, up to
#                            1.5 million triangles from Normandy's hill). The land thread and the Mac update manager hold the row to a bar:
#                            it stays ON only if the Mac loses at most 2 FRAMES A SECOND with it. Two launches cannot settle a bar that
#                            fine (the night of 24 December's filmtrees pair read 59.1 against 58.3 cool and 50.9 against 52.3 warm: the
#                            heat between two launches is as large as the bar), the row is laid with the field, and the far crowns are a
#                            further level of the trees' own instanced components, so the probe cannot hide them by name. So ONE launch,
#                            unbilled, Normandy's live battle under the land thread's hill eye (the view a battle opens with: 1400/1130,
#                            70 m up, looking at 1200/1380) for 120 s, the row on by its trial word, and the land thread's live switch
#                            (tc.Battle.FarCrowns, 0: every tree's reach pulled back to where it ends without the row; the trees are
#                            drawn anew at a change, so each window settles 3 s) in turns with the launch's own picture between every
#                            two: about eleven pairs of windows. eyeturns.py reads them: its line "SO what "near" leaves out costs ..."
#                            gives the chip's ms and, at its end, the FRAMES A SECOND gained without the far crowns with their own
#                            error: that figure is what the bar asks for. Stills every 24 s, with the far woods and without, on the
#                            Mac. It judges nothing itself. speed-crowns-pro is the same over Prokhorovka (1200/300, 120 m up, looking
#                            north at 1200/820): few trees, a small price expected; Normandy decides, so it flies far down the list. If
#                            Normandy's price is over the bar, the far crowns' reach is the first thing to try (3,200 m as it comes):
#                            speed-crowns2k-nor, by its name only and not in the night's list, is the same launch with
#                            -TheaterLandFarTreesTo=2000. A game without the switch flies the trio below instead
#   speed-crowns-vin  4 min  BY NAME ONLY (25 Dec)  THE SAME WHERE THE FAR CROWNS WEIGH MOST. The graphics thread counted Saturday's tree in the
#                            cloud (25 December, /mnt/project-files/art-waste/reports/saturday-looks.md): Normandy is the row's LIGHT case.
#                            Farmland with spruce woods has about twice its far crowns in one picture: Vinnitsa in July 13,600 in the long
#                            view (285,000 triangles more, 30 %) and 17,200 at man height (501,000 more, 57 %), the same under snow and
#                            round a city. So a pass at Normandy's hill does not say the farmland passes. ONE launch of Vinnitsa's ticket,
#                            nobody in command, under two eyes of 100 s: the long view that was counted (Normandy's place and gaze, 70 m
#                            up) and the count's film shot at man height (1530/1010, 2.2 m up, looking at 1480/1030, a 40 degree lens),
#                            the row on by its trial word and the live switch in turns as in Normandy: about ten pairs an eye.
#                            eyeturns.py's line SO of each eye ends with the frames a second gained without the far crowns and their
#                            error, the figure for the bar. Unmarked where the far crowns were not laid or the switch did not act
#   speed-fartrees-snow 7 min BY NAME ONLY (26 Dec)  WHICH FAR TREES THE CHIP LIKES BETTER, for a game with the graphics thread's 576f442dc: past a
#                            kilometer a tree is a trunk and three crossed cards of leaves now, 9 triangles, for a solid of 25 to 50. In the
#                            cloud that is 27 to 41 % fewer triangles in a view over woods, but the cards are see-through: over spruces they
#                            paint 1.3 to 1.4 pictures' worth of dots where the solids painted half of one. Only the Mac can weigh the two.
#                            ONE launch that carries both kinds (-TheaterLandFarSolids), three pictures in turns: "base" the new trees, "near"
#                            none past the trees' reach (tc.Battle.FarCrowns 0), "solid" the old ones (2), the new ones between every two.
#                            Vinnitsa's ticket moved to January, nobody in command, the two eyes of speed-crowns-vin (the long view, then man
#                            height), 80 battle seconds each: eight pairs an eye for each. Read eyeturns.py's two lines SO of each eye: what the
#                            far trees cost at all (the row farcrowns' bar: at most 2 frames a second lost), and what the new ones cost over
#                            the old. If the old are cheaper by more than the give-or-take, the graphics thread trims the cards or goes back.
#                            Unmarked where the trees were not laid or either switch did not act
#   speed-fartrees-vin 7 min BY NAME ONLY (26 Dec)  the same in June, when the woods are in full leaf
#   speed-fartrees-nor 5 min BY NAME ONLY (26 Dec)  the same over Normandy from the hill of speed-crowns-nor, twelve pairs for each
#   speed-woodshade-snow 9 min BY NAME ONLY (26 Dec)  WHAT THE WOODS' SHADOWS FROM THE GENERAL'S HEIGHT COST (the graphics thread's row woodshade,
#                            db6309bf3, OFF until Brian has seen it and the Mac has priced it): past the distance where a tree stops throwing a
#                            shadow, an unseen stand-in of four triangles throws it, out to 800 m. By count that is next to nothing; what the
#                            wider area costs that the shadow map now fills and keeps, only the Mac can say, and it is filled anew for each strip of
#                            ground that comes into view. So ONE launch with the row on by its trial word: Vinnitsa's ticket moved to January (54,000
#                            trees, a low sun, long shadows), nobody in command, an eye that stands 200 m up over the thickest woods by the
#                            fight (the highest a placed eye goes) for 76 battle seconds, then rides a kilometer sideways over them and back,
#                            then down to 110 m and up again, 30 each; tc.Battle.WoodShade to 0 and back all the while. Read woodshade.py's two
#                            lines SO against the bar (the speed thread's: at most 0.4 ms a frame standing and 0.6 moving, of the chip and of each
#                            thread). Its last line says which stills show the shadows and which don't: the same view both ways from the Mac itself.
#                            Unmarked where the row was not laid, the switch did not act or one half of the price is missing
#   speed-woodshade-nor 9 min BY NAME ONLY (26 Dec)  the same over Normandy's hedgerows and orchards in July (49,000 trees)
#   speed-far1-nor, speed-far0-nor, speed-far2-nor  2 min each  the same question where the game has no live switch: three launches straight
#                            after one another under the same eye for 75 s, the row on by its trial word, off by it, and on again, each
#                            with two settings that change nothing ("base" and "same") in turns, so every launch has windows of 2 s to
#                            read and its own measure of how much two windows differ by nothing. eyetrio.py (beside this script) reads
#                            the three once the last has flown: frames a second and the chip's ms with the row and without, and the
#                            drift between the two launches WITH the row, which is the heat's share and bounds what the three can say
#                            (a price under that drift is no price). Left out, unmarked, where the game has the switch
#   speed-city1-kha, speed-city0-kha, speed-city2-kha  3 min each  WHAT A CITY'S FAR BLOCKS COST WITH THEIR WINDOWS (since 25 Dec 06:26Z; the land
#                            thread's row cityfar, ON as a repair in its ffcd42b0f: past 240 m a city's buildings keep windows, torn
#                            plaster and holed roofs where they were blank boxes, and wear a plainest level from 700 m; by its own count
#                            a town's edge draws a little less than before, a capital of 13,000 buildings 1.8 million triangles all
#                            round the eye where it drew 1.1). No city has been timed on this Mac. The row is laid with the field, so
#                            three launches as the far crowns' trio, on the land thread's ticket of Kharkov in July ($S, its
#                            land-fix/mac/tickets) from its own hill (its PICTURES-NEXT.md 20b, the eye held 75 s): the row on by its
#                            trial word, off by it, on again; eyetrio.py reads the three. The bar is the far crowns': at most 2 frames
#                            a second lost (this script judges no row). Each launch says if the row was not as asked
#   speed-cityparts-kha 4 min  WHAT THE CITY'S BUILDINGS COST THERE AT ALL, AND THEIR SHADOWS ALONE, inside one launch: the same hill for two
#                            minutes, the launch's own picture, then every part of the city's kit (LandThing_City...) throwing no shadow
#                            (tc.Speed.ProbeNoShade), then hidden (tc.Speed.ProbeHide), in turns; eyeturns.py reads each against the
#                            base windows beside it. A building throws its shadow out to 1,200 m with whichever level the eye draws, so
#                            the far blocks' windows and patches are drawn again into the shadows: if the shadows' share is large, that
#                            is where a saving lies that changes nothing to the eye (told to the land thread, whose files they are)
#   speed-city1-war, speed-city0-war, speed-city2-war  3 min each  BY NAME ONLY, not in the night's own list  THE SAME TRIO FOR A CAPITAL
#                            (since 25 Dec 09:0xZ): Kharkov has 4,262 buildings and 189,000 triangles in its farthest ring; the land
#                            thread's largest city, warsaw-capital-august.json (13,059 buildings), has over a million there, and the row
#                            cityfar is what put windows and holed roofs on them. Its eye stands at the city's south-west corner, 80 m up,
#                            and looks along the avenue over nearly all of it (the worst case, by the land thread's count: 10,565
#                            buildings past 1,200 m, 9,063 of them in the picture). So Kharkov's trio prices the row for a middling
#                            city, this one where it costs most. The ticket must lie beside Kharkov's in $S
#   speed-cityparts-war 4 min  BY NAME ONLY  THE CAPITAL'S BUILDINGS AT ALL, AND THEIR SHADOWS ALONE, as speed-cityparts-kha. There 85 in 100
#                            of the far buildings stand past the shadow's end at 1,200 m, so the shadows' share should be small and
#                            the plainest level itself the cost: if so, the saving is a still plainer level or whole blocks as one
#                            piece (the land thread's offer), not the shadows
#   speed-shells-nor, speed-spikes-nor, speed-shells-pro, speed-spikes-pro  3.5 min each  WHAT A BARRAGE COSTS AS MOVING PICTURES: the land
#                            thread's row shellfilm draws a shell that bursts in the ground as ONE piece showing a film of a simulated burst,
#                            where the kit drew some 900 pieces (in the cloud a barrage of 75 shells has 45% of the pieces and about 37% of
#                            the kit's processor time). Not known: the chip's side, for the one piece is large and see-through close to the
#                            lens. The row's variable can be turned inside a launch, but not fairly (the land thread, 25 Dec): a burst's
#                            smoke stays 15 to 38 s, so after the switch goes on the older bursts are still drawn piece by piece, and after
#                            it goes off the filmed ones are gone at once. So TWO launches of the same live battle (Normandy, then
#                            Prokhorovka), no seed named in either: "shells" with -TheaterR2With=shellfilm from the start, "spikes" with
#                            -TheaterR2Without=shellfilm (the fan of separate spikes, whatever the row is by then), each with the engine's
#                            bill. Two placed eyes, one straight after the other, on the ground the battle shells first (the land thread's
#                            count: about 40 shells in 75 s round 1050/1370, about 30 round 1690/1385): from battle second 2 a player's
#                            view of a barrage, 55 m back and 10 m up; from second 58 the worst case, 25 m back and 3 m up, where one
#                            piece fills the picture. gpupair.py (beside this script) reads a pair once its second launch has flown: battle
#                            second for battle second from 30 s on (the older bursts on the field in both), what the chip's passes (the
#                            smoke's is GPU/Translucency) and the game thread's parts take without the films and with them. Its line "ALL
#                            PASSES but" is the heat between the two launches; its first lines say whether both saw the same shells and
#                            how many pieces the kit drew (-TheaterFxRoomLog). Five stills a launch (battle seconds 2.5, 26.5, 50.5, 58.5,
#                            82.5): the same moments as spikes and as films, on the Mac. Frame rates are no reading (billed). Nothing here
#                            judges the row. A game without the row (the land thread's 7876b38ce) leaves all four out, unmarked
#   speed-gear-vin    5 min  WHAT THE BILL'S GEAR COSTS: the engine's bill of Vinnitsa's step run WITHOUT the two rhi.Metal.Sample settings.
#                            Beside the day's vin-gpu (with them) and speed-hold60-vin's base windows (no bill at all), view by view
#                            (viewbill.py): if the passes are still priced and the frames are near the unbilled ones, later bills fly so
#   speed-size-full, speed-size-small  4 min each  DOES IT LOOK RIGHT: the same Vinnitsa fight twice (the bridge-line launch, no side), once as a
#                            test run always is, at full size, once with the switch held down at its least, 85 hundredths each way (2 = in any
#                            run, asked for 60 a second, which this fight never makes). While the film cuts its first two minutes the window is
#                            photographed about every half second (film-<clock>.jpg: the camera moving, and the change of size itself in the
#                            first seconds of "small"); then six placed cameras stand in the live fight, a still every half second of battle
#                            (field-eye<NN>-<nn>.jpg), the same in both. The two folders side by side: sizelook.py beside this script. What to
#                            look for: leaves and grass gone soft or crawling, ghost trails behind men and tanks, far soldiers smeared into the
#                            ground, edges in steps, a jump of the whole picture when the size changes. Lettering and cards must be as sharp in
#                            both. Looks wrong: row picturesize back to false in Release2Ship.cpp, and Brian is told
#   speed-size-tula   5 min  WHAT IT DOES where Brian's card could not say: Tula, the slowest battle, with the switch as it ships (2 = in any
#                            run, 50 a second asked), beside the turns of the next piece. The log says each change of size and why
#   speed-straight-nor 11 min DOES IT CURE THE HITCHES: Normandy's live battle launched with tc.Speed.StraightMesh=1 (its ground, trees, hedges and
#                            houses handed straight to the drawing buffers, not through Unreal's editing format), then turns of 10 s through
#                            the battle: "base" is this launch's own, so the switch ON; "old" is the switch off, as the game is built. Printed
#                            (settle.py beside this script): the seconds the field takes to lay, against 1.54, 2.29 and 3.92 as built on the
#                            night of 24 December, and the frames held up by a settled patch of shell holes under each setting (27 a minute
#                            on a warm Mac, 21 ms each, as built). And three held views (straightpairs/held-<n>-base.png) at the same seconds
#                            as speed-trim-stills' (trimpairs/held-<n>-base.png, the game as built): the ground, the holes, the trees, hedges
#                            and houses must look the same. A game without the switch leaves this piece out, unmarked. A game that has
#                            tc.Speed.SettleAhead takes a third turn, "ahead": base, with each settled patch worked out on another core
#                            and only laid by the game's thread. A patch settling holds up seven in ten of all the hitches in the
#                            Mac's land battles (24 December), so the reader also says what it cost a frame in each setting, whole
#                            and at worst: ahead against base is what the other core takes off, base against old what the straight
#                            way does. The three stills held under "ahead" must show the same ground. A fourth, "news", is base with
#                            the battle's news read by its three readers at once (tc.Speed.NewsCores): the next commonest hitch, 10 to
#                            18 ms at a time (LandPumpLive, printed beside the settling)
#   speed-hidden-nor  7 min  WHAT IS HIDDEN BEHIND OTHER THINGS IS STILL DRAWN: by the art thread's count 39 to 87 hundredths of Normandy's triangles
#                            are copies of trees, hedges and houses wholly behind others. A land battle switches the chip's hidden-thing questions
#                            off as it opens (r.AllowOcclusionQueries 0), so nothing is left out but what is outside the picture. Normandy's live
#                            battle with four settings in turns of 4.5 s: "base" the game as built; "hidden" the engine's test of each copy against
#                            last frame's depths, done on the chip (r.InstanceCulling.OcclusionCull, a preview feature by the engine's own word);
#                            "both" that with r.InstanceCulling.OcclusionQueries, which an outside report says it needs; "classic" the questions
#                            the battle switches off (on 23 November the questions cost the Mac about 4 frames a second, asked on the processor
#                            for thousands of single men and props; those are instanced copies now, so the turn says whether that still
#                            holds; the chip's own test asks nothing of the processor). Read: the sums by setting (frame and chip ms against base), any "names no console variable"
#                            line (the engine on the Mac lacks it: then that setting is base again), and twelve stills in hiddenpairs
#                            (held-<n>-<setting>.png at the seconds of speed-straight-nor's): a tree or house missing under a setting is a copy left
#                            out wrongly. Nothing is switched on by this piece and no setting of it could become a switch on stills alone: a
#                            still cannot show copies popping in as the eye moves, so a gain of half a millisecond or more is a lead for a filmed
#                            pair and Brian's look, and less than that closes the question
#   speed-looks-tula  5 min  the picture at 85 hundredths against the game as built, in turns through the town fight at Tula,
#                            the slowest battle and the one Brian's card of 24 December could not speak for
#   speed-lean-vin    7 min  the same film fight as the next piece, the lean ways taking turns, alone and all together ("all"): a near
#                            tank's track links ("leantracks", tc.Speed.LeanTracks), the smoke's points ("leanpuffs", tc.Speed.LeanPuffs) and the
#                            battle's news shared over the cores ("newscores", tc.Speed.NewsCores, in a game that has it). The same
#                            picture either way, so read the game thread's and the drawing thread's ms, not only the frames: in the film the game
#                            thread is as slow as the chip. A game without tc.Speed.LeanTracks (d5f29d419) leaves this piece out, unmarked
#   speed-film-vin    8 min  the whole Vinnitsa fight through the FILM camera, the slowest view of a land battle now: the night of 24 December's
#                            bridge-line (the same launch, with three placed eyes) made 28 to 34 frames a second in the thick of the fight at
#                            heat 1 to 2, the chip at 26 to 35 ms, where the general's view makes 46 to 51. The step runs give a setting only two
#                            or three windows in the film; here every window is the film's. In turns: the picture at 85 hundredths ("size85"),
#                            the shadows' soft edge at 4 rays of 2 samples ("rays4") and with none ("smrt0", the bound), no soft shade where
#                            things meet ("ao0", the bound), its reach round a thing 1 m for 2 ("depthr1"), its quality 50 for 70
#                            ("depthq50"), everything see-through at half size ("halfsmoke": smoke, dust, fire and the sky's clouds), every
#                            tree and hedge at its second level of detail ("treelod1", a bound). The launch has no side (the staffs fight),
#                            the film cuts all through at about twice the clock; it is stopped at 420 s. Three held shots with a still under each setting
#                            (speed/filmpairs, 27 stills; 30 in a game with tc.Speed.SkyOnce). "skyonce": the clouds painted once for twice; its
#                            stills must be the same as "base" to the eye. If the log says "this M_CloudTurned was made before it", the
#                            material was not built again and the turn measures nothing. Also in speed-parts-nor.
#   speed-filmkinds-vin 6 min  the same film, WHAT in the picture costs it: the clouds, the smoke and fire, the ground's clutter, everything standing
#                            on the field (trees, hedges, houses, clutter), the men, each left out in turn, and the standing things' shadows and the
#                            near vehicles' and men's shadows taken in turn, by the speed thread's two measuring settings (in the game from commit
#                            414f0bc75 on; a game built without it leaves this piece out, unmarked)
#   speed-kinds-vin   5 min  WHOSE shadows and whose instanced meshes cost Vinnitsa's general's view in the fight its 4.3 and 3.6 ms:
#                            the far vehicles' pieces (about 70 vehicles as 130 copies, each hull 5,000 to 8,000 triangles at one
#                            level of detail, all sent moving every frame), the felled trees, the standing trees and hedges. Each
#                            kind's shadow taken, or the kind left out whole, in turn, by the speed thread's own two measuring
#                            settings (tc.Speed.ProbeHide, tc.Speed.ProbeNoShade: in the game from commit 414f0bc75 on; a game
#                            built without it leaves this piece out, unmarked, and loses no time)
#   speed-fars-vin    6 min  the far vehicles' shadows thrown by coarse copies of their pieces (tc.Speed.FarShade, off as it comes; in the
#                            game from commits 2522c9076 and 1ced09fbe on; a game built without them leaves this piece out, unmarked):
#                            "shade1" half the triangles with the shadow's outline within 10 cm, "shade2" a third within 15 cm, "box"
#                            each piece's box of 24 triangles (a measuring level, not a look: what the triangles alone cost; what is
#                            left of speed-kinds-vin's "tankshade" is the casters and the pages let go), and, in a game with
#                            tc.Speed.FarShadeTurns, "turns2" the shade1 copies moved half of them a frame (half the pages). In turns, each settled 2.5 s
#                            (a level's shapes are made on workers each time the level comes round). And the fight held three times
#                            (55 s after the field is laid in the film's close shots; 100 and 140 s in the general's view, with about
#                            135 far pieces driving) for a still under each: the art director's pairs, the game as built against
#                            shade1 and shade2 (farpairs/held-<n>-<setting>.png; the box's still shows that the levels act)
#   speed-gpu-vin     5 min  the engine's own bill of the graphics chip, pass by pass, at Vinnitsa (Unreal's CSV profile), with the
#                            shadow maps' own counts a frame (category VSM: pages drawn afresh and why, casters drawn) and, at four
#                            frames, the engine's list of every tree and hedge mesh drawn that frame, in the picture and into the
#                            shadows, by level of detail (foliage.LogFoliageFrame; read with foliagebill.py)
#   speed-shade-vin   5 min  WHICH part of the shadows' work costs the 4 ms at Vinnitsa, each changed in turn by a setting of
#                            Unreal's own: "smrt0" no soft-edge rays at all (the whole filtering, a cost a pixel), "rays4" 4 rays of
#                            2 samples for the battle's 8 of 4, "nomove" the redrawing under moving things (a debug setting: their
#                            shadows stand still, which is the test), "bias0" the finer-than-the-picture pages (1.5 levels coarser),
#                            "treelod1" every tree and hedge at its second level of detail, in the picture and in the shadows (an
#                            upper bound for what lighter near trees could save). None is a switch for the game as it stands;
#                            rays4 and bias0 could become one after pairs.
#   speed-turnbill-vin 5 min what single settings of Unreal's save, PASS BY PASS (the engine's bill and the turns together): the upscaler's
#                            parts, the wind's motion, the shadows' rays and small casters. Read with gputurns.py beside this script
#   speed-kindbill-vin 5 min what each KIND of thing on the field costs in every pass, and the drawing threads: trees and houses, clutter, men, vehicles,
#                            near vehicles alone (some 60 parts each, every one gone through each frame), torn ground with its ruts and felled trees, smoke
#   speed-parts-nor   7 min  what Normandy's frame is made of, the same four parts in turns through the live battle: it is the one
#                            battle that is slow in the general's own view (38 to 43 frames a second at its thick end), and has
#                            never been taken apart
#   speed-trim-stills 7 min  Normandy held at three moments (one mid-fight, two in its thickest smoke), a still of each under the game
#                            as built, smoke at half size, the plainer upscaler, the picture at 85, bias0 and radius03;
#                            the same six take turns through the whole battle, which prices half-size smoke at its thick end
#   speed-gpu-tula    5 min  the same bill at Tula
#   speed-gpu-samar   4 min  BY NAME ONLY (in no night's own list until a night has room for it): the first bill of the graphics chip in a
#                            SEA battle, pass by pass: Samar launched as the night's own samar flights launch it, in the test window, at the
#                            game's saved picture levels. Until 25 Dec every bill and every saving was a land battle's. A sea or air flight
#                            that holds 60 a second says 14.0 ms for the chip whatever its true load (so did every one of 24 Dec), so only
#                            the bill says how near the sea is to a frame's 16.7 ms and what water, foam, smoke and fires each take.
#                            Read: gpubill.py's own lines under the flight (the frame's times, then every pass by its mean).
#   speed-gpu-oahu    9 min  BY NAME ONLY: the same over Pearl Harbor, launched as the air looks' flight of it is (the slowest air battle of
#                            24 Dec's flights: 55 frames a second in the middle, the slowest tenth 50, the chip 16.0 ms; Bremen, Midway and
#                            the B-17 raid held 59). The bill's first 16,000 frames, most of the raid. Leaves itself out where the game has
#                            no Content/Data/AirBattles/oahu.json.
#   speed-parts-oahu  9 min  BY NAME ONLY: WHAT EACH PART OF THE PEARL HARBOR RAID'S PICTURE COSTS THE CHIP, pass by pass, inside one launch:
#                            the same flight with the engine's bill running while whole kinds of part are left out in turn (the clouds, the
#                            cloud shadows and haze, the sea, the island, its works, the ships, the aircraft, the smoke and fire) and, last,
#                            while island, ships and aircraft throw no shadow. Each window 1.5 s settled and 2 s timed, the launch's own
#                            picture between every two. Kinds as the census of 24 Dec's flight names them; a setting whose probe took no
#                            part is told (a name changed: the census lines of the same log say the new one). Only in a game whose
#                            Look/WholeLook.cpp knows -TheaterLookTimeFrom= (an air raid and a sea battle lay no field, so the turns begin
#                            by the clock, 25 s after the game's start). Read: gputurns.py's lines under the flight.
#   speed-parts-samar 4 min  BY NAME ONLY: the same off Samar (the sea, the foam, the ships, the aircraft, the smoke and fire, and the
#                            ships' and aircraft's shadows), each window 1 s settled and 1.5 s timed: the battle is three minutes long.
#                            In a game with tc.Speed.TightFilm (the sea battles' thread, 26 Dec: the pieces of filmed smoke, fire and water
#                            cut to what their pictures show, 0 as it comes) both flights turn that too, as "tight": what the see-through
#                            pass saves is its worth, "nofx" the most it could be.
#                            Off Samar tc.Speed.PlainSea 1 takes a turn as well, as "plain", where the game has it (speed-plainsea-oahu).
#   speed-plainsea-oahu 9 min BY NAME ONLY (26 Dec)  WHAT PEARL HARBOR'S SEA COSTS WITHOUT THE PAINT THAT NEVER SHOWS, for a night after Saturday 26
#                            December's (the graphics thread's tc.Speed.PlainSea, 0 as it comes, live: 4c43fb387 on
#                            claude/project-thread-rwqi9j; it leaves itself out in a game without it). Pearl Harbor is the least smooth air
#                            battle of 24 December, held back by the chip, and its water is what differs from the raids over land. The raid
#                            launched as speed-airsky-oahu launches it but with the switch at 2, so that the sea lies in its 196 blocks; the
#                            engine's bill running, today's paint (0) between every two of far (2), near (1) and nosea (the sea hidden: the
#                            most any paint could give), two views held for a still under each. plainsea.py: what all passes saved, the
#                            share of the sea's whole price, IT PAYS from 0.3 ms on. Its five paints must have been made on the Mac
#                            (Tools/build_content.sh does, for each that is missing), else it says NO READING and is not marked.
#   speed-plainsea-midway 9 min BY NAME ONLY (26 Dec)  the same over the open sea off Midway, where there is no shore at all and the paint loses most.
#   speed-airsky-oahu  9 min  BY NAME ONLY (25 Dec)  WHAT THE AIR BATTLES' TWO CLOUD CUTS SAVE THE CHIP, for the night after Saturday 26 December's:
#                            the graphics thread's tc.Speed.AirSkyOnce (every puff painted once at the strength of two coats, half the
#                            triangles) and tc.Speed.AirSkyTrim (only the pieces of the cloud mesh that hold puffs are drawn, none while no
#                            puff can stand in the picture), both 0 as they come and live (cc3d4f215 of claude/project-thread-5fwj7q). The
#                            Pearl Harbor raid launched as speed-parts-oahu launches it, the engine's bill running, with once, trim and both
#                            taking turns, the launch's own picture between every two (1.5 s settled, 2 s timed), and two views held for a
#                            still under every setting (45 and 150 s after the turns begin). Read: airsky.py's lines under the flight: the
#                            see-through pass and all passes, setting by setting; whether the game laid the mesh that way; whether the
#                            Mac's M_CloudTurned is too old for the single coat. speed-parts-oahu's "noclouds" is the most either can
#                            save. The held stills (speed/<night>/skypairs/<piece>) are for the eye: one view's stills must be one picture.
#   speed-airsky-bremen 9 min BY NAME ONLY (25 Dec)  the same over Bremen, where a cloud deck lies under the bombers (held at 60 and 180 s)
#   speed-airsky-whole 7 min  BY NAME ONLY (25 Dec)  the raid on Bremen once more, unbilled, with BOTH cuts on from the launch (asked for by the
#                            graphics thread): the one flight in which the lean cloud mesh is laid as the battle opens (the turns above always
#                            begin from the old mesh), and the one long enough for the game's own count every 30 s (how many of the 15
#                            pieces were drawn, in how many frames no cloud at all). Read: airsky.py's lines; the raid's first still must
#                            show its clouds.
#   speed-brisk-bremen  8 min  BY NAME ONLY (25 Dec)  WHAT tc.Speed.BriskPuffs SAVES THE PROCESSOR IN AN AIR RAID, unbilled: the raid on Bremen with
#                            the effects kit's old and new ways of working out a puff's points taking turns, ten seconds each. The kit's own
#                            ms a frame is read from the speed log's five-second lines by jobturns.py, since the turns' own lines say only
#                            what the whole game thread took. On 24 Dec the kit took 1.95 ms there (2.8 at the most), done by the game
#                            thread itself: a third less is expected from the cloud, 0.6 ms, and the switch is worth a row from 0.3 ms on.
#                            The same picture either way (Tools/fx_brisk holds every place and byte), so no stills. How far to trust it:
#                            the reader over 24 December's own Bremen flight, turns made up over a game that changed nothing, says 0.01
#                            to 0.05 ms saved. Only in a game that has the switch
#                            (26 Dec) Three ways in turns now where the game has tc.Speed.PuffsCores, today's between every two: brisk (as
#                            above), cores (brisk and the puffs shared over the spare cores), all (both, tc.Speed.LeanPuffs, and
#                            tc.Speed.HoldAway, which leaves the hidden campaign map's work: MapUpdate, 1.3 ms on 24 Dec). The scene's own
#                            parts by name, and what its long pictures are made of (stutters.py), are printed after. A closer
#                            look at the noon's three Bremen flights of 24 Dec: from about 80 s after the launch to 280 s, over the target,
#                            the kit took 5 to 11.7 ms and the game thread 10 to 21, and the picture fell to 41 to 54 a second; before and
#                            after, 1 to 3 ms and 59 to 60. Those minutes are read on their own (the reports beside which today's way took
#                            4 ms or more). WORTH ASKING BRIAN if all takes 2 ms or more off the game line there
#   speed-quickplanes   8 min  BY NAME ONLY (26 Dec, asked for by the thread on the whole game's speed)  THE BLACK BEFORE AN AIR BATTLE OPENS: the raid
#                            on Bremen four times, each a launch of its own (an aircraft's shapes are kept for the whole run): as it comes, with
#                            tc.Speed.QuickPlanes (her meshes straight into the drawing buffers, a painted type's near shape made once), with
#                            tc.Speed.AirFileOnce and tc.Speed.ModelFlat beside it, and as it comes again. Three end 18 s after the opening; the
#                            second flies on until three engines' soot is made. In eleven raids of 24 Dec the picture stood black for 5.1 to
#                            7.9 s (13.5 on a warm Mac), 2.8 to 3.6 s of it the aircraft made one after another; the wait itself swings by a
#                            second from launch to launch, the aircraft's line by a tenth, so THE AIRCRAFT'S LINE JUDGES IT. About 0.6 to 0.9 s
#                            less is expected of the first switch, 1.0 to 1.4 s more of the second.
#                            THE SOOT behind a burning B-17's engine is a mesh made in sight: 79 of them in those eleven raids, 27 ms in the
#                            middle and 81 at the most, 36 of them in a long frame of 62 ms in the middle. The graphics thread's e8bf3ad5b
#                            makes it on other cores since; raidopening.py tells its ms and its long frames, a few ms and none where that holds
#                            TO LOOK AT: at 1 a part takes its paint by number, at 0 by its slot's name; a wrong one would show at the B-17's
#                            turrets, doors and glass (the second launch's rides are all on B-17s) and on painted planes farther than 300 m
#   speed-seaturns      8 min BY NAME ONLY (26 Dec)  WHAT FOUR SWITCHES TAKE OFF THE GAME THREAD IN A SEA BATTLE'S FIGHT, unbilled (asked for by the
#                            graphics thread: in the Mac's sea logs of 24 Dec the game thread held the picture back, 15 to 18 ms, in 53 windows
#                            of 7 of 12 launches): the two battle lines from ten seconds before the first salvo to the end (about six and a
#                            half minutes, played as watched), settings in turns of ten seconds each with today's way between every two:
#                              aside  tc.Speed.SeaAside (the smoke and fire drawn on another core while the foam is laid, as in the air)
#                              puffs  tc.Speed.LeanPuffs and BriskPuffs     all  these three and tc.Speed.HoldAway
#                              foam   tc.Speed.LeanFoam 2, where the game has it (the graphics thread's: the ships' foam worked out on the spare cores), and then in all too
#                            Read by jobturns.py from the speed log's named jobs (SeaTick is the whole scene). It leaves itself out in a game
#                            without tc.Speed.SeaAside. The same picture under every one, so no stills are taken
#   speed-brisk-vin   7 min  BY NAME ONLY (25 Dec)  the same through Vinnitsa's step run, where another core lays the smoke while the
#                            game thread goes on: look at EffectsWait (what the game thread still stands and waits) beside
#                            EffectsKitOnWorker. A fifth less is expected of the second, 0.4 to 0.8 ms of a core; a fight's smoke comes
#                            and goes, so the reading is coarser here (0.2 to 0.3 ms "saved" over a flight that changed nothing)
#   speed-allsame-vin  7 min  BY NAME ONLY (26 Dec)  WHAT EVERY SAVING THAT CHANGES NO PICTURE GIVES TOGETHER, in the film of Vinnitsa's fight, the
#                            slowest view of a land battle: the game as built and all of them on at once, in turns of ten seconds: tc.Speed.
#                            LeanTracks, StraightMesh, SettleAhead, LeanPuffs, BriskPuffs, PuffsCores and NewsCores, each only where the game has it.
#                            They need no turns of their own, since each has its own job in the speed log: a near tank's track links LandDrawArmour,
#                            a settled patch of shell holes LandSettleTorn, the smoke the EffectsKit's three, the battle's news LandPumpLive and
#                            LandArmour. AND THE CAMERA'S CUTS: the grass laid round the new spot in one frame (LandClutter, its making alone
#                            LandClutterMade) goes over the cores with NewsCores since d2c798770. speed-straight-nor cannot show that: its walk
#                            never leaves the general's view (no cut in any such log of 24 Dec), where this film cuts 10 times a minute
#                            (3 to 4 ms at the middle, 12 to 25 at the most). settle.py prints them by setting, over the windows
#                            with a cut in them. How far to trust it, by turns made up over three films of 24 Dec that changed nothing: a job's
#                            ms to about 0.5, the whole game thread's only to 1 to 3 and the pictures to 2 a second, since every shot costs
#                            something else. So add up the jobs. The chip took 19 to 24 ms a frame there and the game thread 11 to 14:
#                            expect fewer stutters of it, not many more pictures a second
#   speed-parts-tula  5 min  what Tula's frame is made of: shadows, instanced meshes, the smoke's see-through pass and the soft
#                            shade left out in turn, each settled 2.5 s (a ShowFlag's change is followed by a storm of 1 to 2 s
#                            late in a fight on a hot Mac: with a settle of 1 s the night of 24 December read late savings too high)
#   speed-trims-vin   5 min  trims that might be kept, at Vinnitsa: smoke at half size, the plainer upscaler, the picture
#                            at half size, the two battle looks, bloom and grain
#   speed-prints-vin  5 min  WHAT THE VEHICLES' MARKS COST AS REAL PRINTS (the land thread's row trackprints, OFF until Brian has seen it;
#                            only in a game that has it). A row cannot be turned inside a launch, and two launches' frames a second
#                            say nothing under some 2 ms (the heat between them, a frame a whole refresh); what a row DRAWS can be
#                            hidden inside one. Vinnitsa's ticket with nobody at a side, ONE placed eye held 72 s low at the bridge
#                            end where the crossing is scored with marks (noon-vin's eye 14 of 24 December, from 172 s), the marks
#                            hidden in turns (tc.Speed.ProbeHide=LandRuts+LandTorn1_: the hot strips and the baked pieces), the
#                            launch's own picture between every two, each settled 2.5 s; three stills of the eye. eyeturns.py beside
#                            this script reads each hidden window against the base windows beside it, inside the eye only: what the
#                            printed marks cost in that view, to a few tenths of a millisecond. Decides nothing on Saturday
#   speed-marks-vin   5 min  the same launch with the game as built (painted bands): what today's marks cost there; eyeturns.py with
#                            both logs gives the difference, which is the prints' own price
#   speed-walls-vin   5 min  WHAT HOUSES AND WALLS COST IN REAL STONE, PLASTER AND WOOD (the land thread's row wallwork, OFF until Brian has
#                            seen it; only in a game that has it and names a tile's buildings LandBuilt<n>). The same way as the prints:
#                            Vinnitsa's ticket with nobody at a side, TWO placed eyes of 72 s, the land thread's own, worked out in the
#                            cloud: from 60 s a cottage 20 m off that fills two fifths of the picture (the dearest view for the chip's
#                            pixels: the row lays seven picture reads on every point of it), from 134 s the village from 12 m up (many
#                            houses, their broken stone and frayed roofs: triangles). Everything men built is hidden in turns
#                            (tc.Speed.ProbeHide: the tiles' sheds, garden walls and bridges, every kind of house, the ricks), the
#                            launch's own picture between every two; three stills of each eye. Decides nothing on Saturday
#   speed-houses-vin  5 min  the same launch with the game as built (smooth paint): what today's houses cost in the two views; eyeturns.py
#                            with both logs gives the difference under each eye, which is the new surface's own price
# The picture flickers every few seconds in all of them, and whole parts of it vanish in the "parts" runs: that is the test.
# No picture of these runs is for anybody but the speed thread. Left in ~/Claude Game/tonight/speed/, which it reads there.
. "$HOME/Claude Game/tonight/tool/night-lib.sh"
# (26 Dec) The battles flown from a file of their own lie beside this script (scenes/) and in the built game's tree: each is put into the night's folder where it is
# not there yet, so that a flight does not leave itself out for a file nobody carried over. One that is there stays as it is.
scenes() { local f; mkdir -p "$S"; for f in "$(dirname "$0")/scenes"/*.json "$T/speed_night/scenes"/*.json; do [ -e "$f" ] && [ ! -e "$S/${f##*/}" ] && cp "$f" "$S/"; done; return 0; }
scenes
# (24 December, 13:30Z, for a daytime window on the Mac: names of pieces given on the command line are done in that order and no others, as
#   bash night-speed.sh speed-size-full speed-size-small speed-shade-vin
# with marks of their own (marks/now-<piece>) and a folder of their own (speed/now), so the night's own list finds nothing done before)
NOW=""; O="$D/speed"; [ $# -gt 0 ] && { NOW="${AS:-now-}"; O="$D/speed/${NOW%-}"; }; mkdir -p "$O/gpu" # (AS=now2- before the command: a second flight of a piece the same day)
# Every launch goes through here. Until 24 December the game held the two materials of the men dressed in cloth by nothing before the first men came: a clear-out of
# Unreal's in that gap (tc.Speed.TidyAside asks for one behind the opening) and all the battle's men were drawn the old way, undressed, in 32 of 65 logged battles. So a
# game without the mend (its LandCloth.cpp says "held from here on") is flown with that clear-out not asked for; and every run says which men it drew.
KEEP=""; grep -q "held from here on" "$P/Source/TheaterCommand/Battle/LandCloth.cpp" 2>/dev/null || KEEP="tc.Speed.TidyAside=0"
undressed() { grep -q "the men dressed in cloth ON" "$D/logs/$1.log" 2>/dev/null && ! grep -q "the men dressed in cloth: .* parts made now" "$D/logs/$1.log"; }
# The Mac's memory noted beside a flight (since 25 Dec 04:20Z; wiredwatch.py beside this script: vm_stat five times a second and the graphics driver's counts
# by ioreg every 0.4 s, both only read): for the piece speed-wired-nor, and for every flight of a command begun with MEMWATCH=1. The watcher is stopped by its
# own number as the flight ends; it also stops itself when this script is gone and after 900 s.
WATCHER="$(dirname "$0")/wiredwatch.py"; [ -e "$WATCHER" ] || WATCHER="$D/tool/wiredwatch.py"
# The Mac's own state round every flight (since 24 Dec 22:20Z): room on the disk, swap in use before and after, and how often the
# engine's cache store refused a write ("Insufficient Storage (507)" from ZenLocal: none in a flight of 24 Dec 16:59Z, 1,072 in
# one of 19:15Z, when the disk had about 1 GB free). A flight that swapped while its partner did not is set beside it with that said.
swapped() { sysctl -n vm.swapusage 2>/dev/null | sed -E 's/.*used = ([0-9.]+[KMG]).*/\1/' | head -1; }
state() { local n="$1" was="$2" f now z=0; f=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}'); now=$(swapped)
  [ -e "$D/logs/$n.log" ] && z=$(grep -c 'Insufficient Storage (507)' "$D/logs/$n.log")
  echo "    $n: the Mac: ${f:-?} MB free on the disk, swap in use ${was:-?} before and ${now:-?} after, the engine's cache store refused $z writes"; }
fly() { local a c w set=0 n="$2" s0 wp=""; w=(); for a in "$@"; do case "$a" in -TheaterSet=*) set=1; a="$a${KEEP:+,$KEEP}";; esac; w+=("$a"); done
  s0=$(swapped); [ $set = 0 ] && [ -n "$KEEP" ] && w+=("-TheaterSet=$KEEP")
  if [ -n "$MEMWATCH" ] && [ -e "$WATCHER" ]; then mkdir -p "$O/wired"; python3 -I "$WATCHER" "$O/wired/$n.tsv" 900 $$ & wp=$!; fi
  "${w[@]}"; c=$?
  if [ -n "$wp" ]; then kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null
    echo "    $n: the Mac's memory noted beside it: $(grep -c "$(printf '\tvm\t')" "$O/wired/$n.tsv" 2>/dev/null) readings, $(grep -c "$(printf '\tgpu\t')" "$O/wired/$n.tsv" 2>/dev/null) of the graphics driver ($(grep -m1 '^# sysctl iogpu' "$O/wired/$n.tsv" 2>/dev/null | cut -c3-240))"; fi
  if undressed "$n"; then echo "    $n: THE MEN WERE DRAWN UNDRESSED: not to be set beside a run that has them dressed"; elif grep -q "the men dressed in cloth" "$D/logs/$n.log" 2>/dev/null; then echo "    $n: the men dressed in cloth, as they should be"; fi   # (a sea or air flight has no men on a field: nothing said)
  state "$n" "$s0"; return $c; }
PARTS="-TheaterLookTime=base|shadows:ShowFlag.DynamicShadows=0|instanced:ShowFlag.InstancedStaticMeshes=0|smoke:ShowFlag.Translucency=0|softshade:ShowFlag.AmbientOcclusion=0"
LOOKS="-TheaterLookTime=base|size85:r.ScreenPercentage=64"
SHADES="-TheaterLookTime=base|smrt0:r.Shadow.Virtual.SMRT.RayCountDirectional=0|rays4:r.Shadow.Virtual.SMRT.RayCountDirectional=4,r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=2|nomove:r.Shadow.Virtual.Cache.DebugSkipDynamicPageInvalidation=1|bias0:r.Shadow.Virtual.ResolutionLodBiasDirectional=0,r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving=0|treelod1:foliage.ForceLOD=1"
KINDS="-TheaterLookTime=base|tankshade:tc.Speed.ProbeNoShade=LandCrowd|notanks:tc.Speed.ProbeHide=LandCrowd|felledshade:tc.Speed.ProbeNoShade=LandFelled|treeshade:tc.Speed.ProbeNoShade=LandThing|notrees:tc.Speed.ProbeHide=LandThing"
FILM="-TheaterLookTime=base|size85:r.ScreenPercentage=64|rays4:r.Shadow.Virtual.SMRT.RayCountDirectional=4,r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=2|smrt0:r.Shadow.Virtual.SMRT.RayCountDirectional=0|ao0:r.AmbientOcclusionLevels=0|depthr1:tc.Look.DepthRadius=1|depthq50:tc.Look.DepthQuality=50|halfsmoke:r.SeparateTranslucencyScreenPercentage=50|treelod1:foliage.ForceLOD=1"
# (the clouds painted once for twice, the same picture: only in a game that has the switch; needs M_CloudTurned built again)
PARTSN="$PARTS"; if grep -q "tc.Speed.SkyOnce" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then
  FILM="$FILM|skyonce:tc.Speed.SkyOnce=1"; PARTSN="$PARTS|skyonce:tc.Speed.SkyOnce=1"; fi
# (the smoke's points written straight for the chip, the same picture: only in a game that has the switch)
if grep -q "tc.Speed.LeanPuffs" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then PARTSN="$PARTSN|leanpuffs:tc.Speed.LeanPuffs=1"; fi
# (the lean ways, in the film's fight, where nearly all near tracks are: the same picture; each only in a game that has it, "all" of them together last)
LEAN="-TheaterLookTime=base|leantracks:tc.Speed.LeanTracks=1"; LEANALL="tc.Speed.LeanTracks=1"
# tc.Speed.WarmTell (a measurement's tool; a game with it): the pipeline pieces ask the game to name each kind of mesh and paint first drawn after a battle's
# opening, which pipes.py sets under the bursts, and the last of them for one still while the opening's shelf hangs
TELL=""; TELLSTILL=""; if grep -q "tc.Speed.WarmTell" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then TELL=",tc.Speed.WarmTell=1"; TELLSTILL=",tc.Speed.WarmTell=2"; fi
if grep -q "tc.Speed.LeanPuffs" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then LEAN="$LEAN|leanpuffs:tc.Speed.LeanPuffs=1"; LEANALL="$LEANALL,tc.Speed.LeanPuffs=1"; fi
if grep -q "tc.Speed.NewsCores" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then LEAN="$LEAN|newscores:tc.Speed.NewsCores=1"; LEANALL="$LEANALL,tc.Speed.NewsCores=1"; fi
LEAN="$LEAN|all:$LEANALL"
FILMKINDS="-TheaterLookTime=base|nosky:tc.Speed.ProbeHide=LandClouds+LandNearClouds|nofx:tc.Speed.ProbeHide=BattleEffects|noclutter:tc.Speed.ProbeHide=LandThing_Clut|nothings:tc.Speed.ProbeHide=LandThing|nomen:tc.Speed.ProbeHide=LandCloth+LandMan|thingshade:tc.Speed.ProbeNoShade=LandThing|nearshade:tc.Speed.ProbeNoShade=LandBody+LandCloth+LandMan"
FARS="-TheaterLookTime=base|shade1:tc.Speed.FarShade=1|shade2:tc.Speed.FarShade=2|box:tc.Speed.FarShade=9"
if grep -q "tc.Speed.FarShadeTurns" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then FARS="$FARS|turns2:tc.Speed.FarShade=1,tc.Speed.FarShadeTurns=2"; fi
# (24 Dec 15:50Z) what could give the general's fight its 60 back without a change anybody sees, in turns and then together; and the new switch by itself
RAYS4="r.Shadow.Virtual.SMRT.RayCountDirectional=4,r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=2"
# (speed-hold60-vin's three: "unseen" what Brian's pick and the ways nobody sees give together, "all" those and the two that could show, "plain" a bound)
UNSEEN="r.ScreenPercentage=64"
if grep -q "tc.Speed.LeanTracks" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then UNSEEN="$UNSEEN,$LEANALL"; fi
HOLDALL="$UNSEEN,$RAYS4"
if grep -q "tc.Speed.StillLeaves" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then HOLDALL="$HOLDALL,tc.Speed.StillLeaves=3"; fi
HOLD="-TheaterLookTime=base|unseen:$UNSEEN|all:$HOLDALL|plain:r.AntiAliasingMethod=2"
LEAVES="-TheaterLookTime=base|grass:tc.Speed.StillLeaves=1|trees:tc.Speed.StillLeaves=2|both:tc.Speed.StillLeaves=3"
TRIMS="-TheaterLookTime=base|halfsmoke:r.SeparateTranslucencyScreenPercentage=50|plainupscale:r.AntiAliasingMethod=2|size50:r.ScreenPercentage=50|nolooks:tc.Look.Crisp=0,tc.Look.Depth=0|noglow:ShowFlag.Bloom=0,ShowFlag.Grain=0,ShowFlag.LensFlares=0"
# one fight with the settings taking turns, each settled for the seconds given second; its whole log kept, the sums and any setting the game did not know printed
turns() { local n="$1" settle="$2" c; shift 2; fly "$D/tool/timed.sh" "$n" 660 take "$@" -TheaterFightEveryLook "-TheaterLookTimeSettle=$settle" -TheaterLookTimeMeasure=2; c=$?; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"
  grep -E "Whole look timing: (THE WHOLE BATTLE|no such setting|[0-9]+ settings read)" "$D/logs/$n.log" | clean | cut -c1-330
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the whole Vinnitsa fight through the film camera (night-3-looks.sh's bridge-line launch without its placed eyes: no side, the staffs fight, the film cuts all
# through), the settings taking turns; the game does not end it soon enough itself, so it is stopped at the limit given third and the last sums so far are
# printed. speed-film-vin also holds the film three times (30, 80 and 130 real seconds after the field is laid: whatever shot the film is on) for a still
# under each of its settings, filmpairs/held-<n>-<setting>.png: the art director's pairs for the ones that could become a switch (rays4, depthr1,
# depthq50, halfsmoke, size85); no probe setting is in that launch (a paused view does not run the probe)
film() { local n="$1" settle="$2" limit="$3" c; shift 3; mkdir -p "$O/filmpairs"; fly "$D/tool/timed.sh" "$n" "$limit" take "-TheaterLandTicket=$T/land_fix/scenes/vinnitsa.json" -TheaterLandSide=none "-TheaterLookTimeSettle=$settle" -TheaterLookTimeMeasure=2 "$@"; c=$?; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)" "$D/logs/$n.log" | clean | cut -c1-330
  grep -E "Whole look timing: (THE WHOLE BATTLE|so far)" "$D/logs/$n.log" | clean | cut -c1-330 | tail -9
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed, $(grep -c 'the film cuts' "$D/logs/$n.log") cuts of the film, $(ls "$O/filmpairs" 2>/dev/null | grep -c "^held-.*\.png$") stills in filmpairs (27 after speed-film-vin), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the engine's CSV profiler with the chip's timings and the shadow maps' counts (category VSM, off as it comes), asked for on the command line (its frame rate is not a reading; the header row of the .csv stands at its END)
# The five frames asked for a pass-by-pass tree and a list of the trees drawn, by the as-built runs' frame numbers (Vinnitsa 24 Dec, Tula 23 Dec): 1500 the general's
# view before the shooting (58 to 60 a second); 3600 and 4250 in the film's close shots (Vinnitsa's track shots of 0 and of 43, 30 to 38; Tula's track shots of 2, 28 to 33);
# 5200 and 6300 after the step file has left the film: the general's view in the fight (Vinnitsa 45 to 49; Tula 33 to 37 from frame 5,300). A run that makes more frames
# a second reaches a view later in frames, so the log's own "the film cuts" and "the general's view has a still asked" lines say which view each fell in.
G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=6500 "-csvExecCmds=1500:ProfileGPU,3600:ProfileGPU,4250:ProfileGPU,5200:ProfileGPU,6300:ProfileGPU,1510:foliage.LogFoliageFrame,3610:foliage.LogFoliageFrame,4260:foliage.LogFoliageFrame,5210:foliage.LogFoliageFrame,6310:foliage.LogFoliageFrame" "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1,r.ProfileGPU.ShowUI=0")
# (25 Dec) THE BILL'S LAUNCH DREW ANOTHER GAME THAN BRIAN PLAYS. Asked for on the command line, the engine's CSV profiler starts before the engine knows which
# game it runs ("Doing a boot time capture"), and from then on the whole launch keeps its Saved folder under ~/Library/Application Support/Epic/UnrealEngine/5.8
# and not in the game's own folder (the Mac's logs of 24 Dec: every billed launch reads its Editor.ini there, every other launch in the game's Saved). So a
# billed launch never read the game's saved picture levels (GameUserSettings.ini) and drew at the engine's own, all at 3: bounced light and reflections 3 where
# the game has 1, lens effects (PostProcess) 3 for 2, effects 3 for 2, which also makes the picture's colour buffer twice as wide (r.SceneColorFormat 4 for 3) and
# doubles the smoke's spawn rate. Every bill up to 25 Dec priced that heavier picture, and "the bill slows the game by 3.5 to 6 ms" set a billed launch beside
# an unbilled one of other levels. From here on price() reads the game's saved levels and gives them to the launch by name, in its one -TheaterSet word (the
# game reads only one, so the words of a piece and of G are joined into it). Not given: the picture's size, the upscaler's level and the shadows' level, which
# the game sets itself by code (a value given here would outrank the game's own at a battle's start). BILLLEVELS=engine before the command flies a bill as it
# flew until 25 Dec, for a like-for-like repeat of an older one.
levels() { local f; [ "${BILLLEVELS:-saved}" = engine ] && return 0
  for f in "$P/Saved/Config/MacEditor/GameUserSettings.ini" "$P/Saved/Config/Mac/GameUserSettings.ini"; do [ -e "$f" ] || continue
    tr -d '\r' < "$f" | grep -E '^sg\.(ViewDistance|GlobalIllumination|Reflection|PostProcess|Texture|Effects|Foliage|Shading|Landscape)Quality=[0-9]+$' | sort -u | paste -s -d, -; return 0; done; }
flewat() { grep -a -o 'Section \[[A-Za-z]*Quality@[0-9]\]' "$1" 2>/dev/null | tr -d '[]' | awk '{ split($2, a, "@"); v[a[1]] = a[2] } END { if (!("EffectsQuality" in v)) { printf "nothing (the log names no picture level)"; exit }; printf "bounced light %s, reflections %s, lens effects %s, effects %s", v["GlobalIlluminationQuality"], v["ReflectionQuality"], v["PostProcessQuality"], v["EffectsQuality"] }'; }
price() { local n="$1" f a q sets="" w=(); shift; q="$(levels)"
  for a in "$@" -TheaterFightEveryLook "${G[@]}"; do case "$a" in -TheaterSet=*) sets="${sets:+$sets,}${a#-TheaterSet=}";; *) w+=("$a");; esac; done
  [ -z "$q" ] || sets="${sets:+$sets,}$q"; [ -z "$sets" ] || w+=("-TheaterSet=$sets")
  touch "$O/gpu/$n.began"; fly "$D/tool/timed.sh" "$n" 660 take "${w[@]}"; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/gpu/"
  if [ -n "$q" ]; then echo "    $n: billed at the game's own saved picture levels, given by name ($(echo "$q" | sed 's/sg\.//g; s/Quality//g')); the log's last word: $(flewat "$O/gpu/$n.log")"
  elif [ "${BILLLEVELS:-saved}" = engine ]; then echo "    $n: BILLED AT THE ENGINE'S OWN PICTURE LEVELS, as every bill until 25 Dec (BILLLEVELS=engine): a heavier picture than the game Brian plays; the log's last word: $(flewat "$O/gpu/$n.log")"
  else echo "    $n: NO SAVED PICTURE LEVELS FOUND under $P/Saved/Config: BILLED AT THE ENGINE'S OWN, a heavier picture than the game Brian plays; the log's last word: $(flewat "$O/gpu/$n.log"). Tell the speed thread"; fi
  f=$(find "$P/Saved/Profiling/CSV" "$HOME/Library/Application Support/Epic/UnrealEngine/5.8/Saved/Profiling/CSV" -name "Profile*.csv" -newer "$O/gpu/$n.began" 2>/dev/null | sort | tail -1)
  if [ -n "$f" ]; then mv "$f" "$O/gpu/$n.csv"; else echo "    $n: NO CSV FILE"; return 1; fi
  echo "    $n: $(wc -l < "$O/gpu/$n.csv") rows; $(grep -a 'GPU/' "$O/gpu/$n.csv" | tail -1 | tr ',' '\n' | grep -c '^GPU/') parts priced; lines of the chip's trees in the log: $(grep -a -c 'LogRHI: Display' "$O/gpu/$n.log"), of tree and hedge meshes drawn: $(grep -a -c 'cast shadow:' "$O/gpu/$n.log")"; }
# settings taking turns WITH the engine's bill running: what each saves pass by pass, to a tenth of a millisecond (a whole frame's time swings by one or two with the
# shot on screen; a pass does not). Read by gputurns.py. "turnbill": Unreal's own settings of the picture's upscaler (res0 no look back at old frames, flick0 no
# watch for flicker, field0 plainer edges in motion, aa1 all of the engine's middle quality), velo0 (what sways in the wind hands over no motion), rays4, rad03;
# "kindbill": whole kinds of part left out in turn (tc.Speed.ProbeHide: only in a game with 414f0bc75). None is a switch for the game as it stands.
TURNBILL="-TheaterLookTime=base|res0:r.TSR.Resurrection=0|flick0:r.TSR.ShadingRejection.Flickering=0|field0:r.TSR.ReprojectionField=0|aa1:r.TSR.ReprojectionField=0,r.TSR.ShadingRejection.Flickering=0,r.TSR.History.UpdateQuality=1|velo0:r.Velocity.EnableVertexDeformation=0|rays4:r.Shadow.Virtual.SMRT.RayCountDirectional=4,r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=2|rad03:r.Shadow.RadiusThreshold=0.03"
# (the game's own switch beside velo0: only its pass by pass reading tells whether the trees left the map of movement for the depth pass)
if grep -q "tc.Speed.StillLeaves" "$P/Source/TheaterCommand/Campaign/TheaterSpeed.cpp" 2>/dev/null; then TURNBILL="$TURNBILL|leaves:tc.Speed.StillLeaves=3"; fi
KINDBILL="-TheaterLookTime=base|nothings:tc.Speed.ProbeHide=LandThing|noclutter:tc.Speed.ProbeHide=LandThing_Clut|nomen:tc.Speed.ProbeHide=LandCloth+LandMan|notanks:tc.Speed.ProbeHide=LandCrowd+LandBody|nobodies:tc.Speed.ProbeHide=LandBody|noground:tc.Speed.ProbeHide=LandTorn+LandDug+LandCraters+LandRuts+LandFelled|nofx:tc.Speed.ProbeHide=BattleEffects"
bills() { local n="$1" settle="$2" c b G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=8500 "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1"); shift 2; # (price() reads this G; 8,500 frames are most of the fight)
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"
  price "$n" "-TheaterSteps=$S/vinnitsa.steps.txt" "-TheaterLookTimeSettle=$settle" -TheaterLookTimeMeasure=2 "$@"; c=$?
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)" "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-230
  if [ -e "$b" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ | cut -c1-140 | head -120; fi; return $c; }
# held views for the trims that change the picture (real seconds after the field is laid, holds not counted: 125 is the x1 fight with about 1,400 pieces of smoke drawn, 305 and 330 the x4 fight's thickest, 2,500 to 2,900, in the day's Normandy runs, whose fight is over at 347)
STILLS="-TheaterLookTime=base|halfsmoke:r.SeparateTranslucencyScreenPercentage=50|plainupscale:r.AntiAliasingMethod=2|size85:r.ScreenPercentage=64|bias0:r.Shadow.Virtual.ResolutionLodBiasDirectional=0,r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving=0|radius03:r.Shadow.RadiusThreshold=0.03"
stills() { local c; mkdir -p "$O/trimpairs"; fly "$D/tool/timed.sh" nor-trims 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterLookTimeSettle=2 -TheaterLookTimeMeasure=2.5 -TheaterLookTimeHold=125,305,330 "-TheaterLookTimeStills=$O/trimpairs" "$STILLS"; c=$?
  [ -e "$D/logs/nor-trims.log" ] || return 1; cp "$D/logs/nor-trims.log" "$O/"; grep -E "Whole look timing: (THE WHOLE BATTLE|no such setting|view [0-9]+ held)" "$D/logs/nor-trims.log" | clean | cut -c1-330
  echo "    nor-trims: $(ls "$O/trimpairs" 2>/dev/null | grep -c '\.png$') stills of 18"; return $c; }
# the far vehicles' coarse shadows: turns through Vinnitsa's fight, and three held views with a still under each level (no probe setting in this
# launch: the probe is put back from the player's tick, which a held, paused view does not run)
fars() { local c n=speed-fars-vin; mkdir -p "$O/farpairs"; fly "$D/tool/timed.sh" "$n" 660 take "-TheaterSteps=$S/vinnitsa.steps.txt" -TheaterFightEveryLook -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 -TheaterLookTimeHold=55,100,140 "-TheaterLookTimeStills=$O/farpairs" "$FARS"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"
  grep -E "Whole look timing: (THE WHOLE BATTLE|no such setting|view [0-9]+ held)" "$D/logs/$n.log" | clean | cut -c1-330
  grep -E "Land battle crowd, far shadows" "$D/logs/$n.log" | clean | cut -c1-420 | tail -4
  echo "    $n: $(grep -c 'throws its far shadow by a coarse copy' "$D/logs/$n.log") coarse copies made, $(grep -c 'keeps its own far shadow' "$D/logs/$n.log") pieces kept their own; $(ls "$O/farpairs" 2>/dev/null | grep -c '\.png$') stills of 12 (15 with turns2); $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# tc.Speed.Size to look at (Brian's term of 24 December): "full" the game as a test run draws it, "small" the switch held down at 85 hundredths. The window's
# photographs begin at the film's first cut and end at the first placed camera; the placed cameras' numbers are the film's own shots of the night of
# 24 December (a watch shot of men firing, one down a street, the whole field from 120 m, a track shot) and that night's two cameras at the bridge
# (24 Dec 15:50Z: the same launch serves the leaves pair, eyes_once <name> <settings or none> <folder under speed/>; the size pair flies as it did)
size_once() { local set=""; [ "$1" = small ] && set="tc.Speed.Size=2,tc.Speed.SizeAim=60"; eyes_once "speed-size-$1" "$set" size; }
leaves_once() { local set="" c; [ "$1" = on ] && set="tc.Speed.StillLeaves=3"; eyes_once "speed-leaves-$1" "$set" leaves; c=$?; grep -E "tc.Speed.StillLeaves" "$D/logs/speed-leaves-$1.log" 2>/dev/null | clean | cut -c1-230; return $c; }
eyes_once() { local n="$1" set="$2" sub="$3" r c id i w; w=(); [ -n "$set" ] && w=("-TheaterSet=$set"); mkdir -p "$D/shots/$n" "$O/$sub"
  fly "$D/tool/run.sh" "$n" 420 take "-TheaterLandTicket=$T/land_fix/scenes/vinnitsa.json" -TheaterLandSide=none "-TheaterLandEyes=131/7/2350/1252/3/2366.7/1258.5/1.2/32,148/7/1431/925/6.5/1394/967/1.2/24,184/8/1249/666/120/1277/1156/0/55,198/6/1534/1266/2.5/1522.4/1237/1.2/17,212/8/1640/915/16/1616/975/0/40,234/8/1590/955/2.5/1622/955/1.2/40" ${w[@]+"${w[@]}"} & r=$!
  ( until grep -qa "the film cuts" "$D/logs/$n.log" 2>/dev/null; do kill -0 $r 2>/dev/null || exit; sleep 0.5; done
    id="$("$TC/tools/winid/winid" | tail -1 | awk '{print $1}')"; [ -n "$id" ] || exit
    for i in $(seq 110); do kill -0 $r 2>/dev/null || exit; grep -qa "placed eye 00 from" "$D/logs/$n.log" && exit
      screencapture -x -o -l "$id" "$D/shots/$n/film-$(perl -MTime::HiRes=time -e 'printf "%.2f", time').png"; sleep 0.4; done ) &
  wait $r; c=$?; wait; "$D/tool/jpg.sh" "$n"; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/$sub/"
  grep -E "Speed: the picture is drawn at|placed eye [0-9]+ from" "$D/logs/$n.log" | clean | cut -c1-230
  echo "    $n: $(ls "$D/shots/$n" | grep -c '^film-') photographs of the film, $(ls "$D/shots/$n" | grep -c -- '-eye[0-9]') stills of the six cameras (about 88)"; return $c; }
size_look() { local c n="speed-size-$1"; size_once "$1"; c=$?; if undressed "$n"; then echo "    $n: once more"; mv "$D/logs/$n.log" "$D/logs/$NOW$n-undressed.log"; mv "$D/shots/$n" "$D/shots/$NOW$n-undressed"
  size_once "$1"; c=$?; fi; return $c; }
leaves_look() { local c n="speed-leaves-$1"; leaves_once "$1"; c=$?; if undressed "$n"; then echo "    $n: once more"; mv "$D/logs/$n.log" "$D/logs/$NOW$n-undressed.log"; mv "$D/shots/$n" "$D/shots/$NOW$n-undressed"
  leaves_once "$1"; c=$?; fi; return $c; }
# the first bills at sea and in the air, by name only (speed-gpu-samar, speed-gpu-oahu): price() gives the launch the game's saved picture levels and takes
# the CSV; billed() prints the head of gpubill.py's reading of it (the whole capture: the frame's own times, then the chip's passes by their mean and by
# thirds; the rest with: python3 -I gpubill.py <the csv in speed/<prefix>/gpu>)
billed() { local b; b="$(dirname "$0")/gpubill.py"; [ -e "$b" ] || b="$D/tool/gpubill.py"; [ -e "$O/gpu/$1.csv" ] || return 1
  if [ -e "$b" ]; then python3 -I "$b" "$O/gpu/$1.csv" -t 10 | cut -c1-150 | head -23; else echo "    $1: no gpubill.py beside this script or in the night's tools: read $O/gpu/$1.csv with it"; fi; }
seabill() { local G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=11000); price samar-gpu -TheaterSeaBattle=samar "-TheaterSeaBattleShots={OUT}" || return 1; billed samar-gpu; }
airbill() { local G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=16000); price oahu-gpu -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A || return 1; billed oahu-gpu; }
# what the parts of a raid's and of a fleet's picture cost the chip, PASS BY PASS, inside one launch (by name only: speed-parts-oahu, speed-parts-samar): the
# engine's bill running while whole kinds of part are left out in turn (tc.Speed.ProbeHide) or throw no shadow (tc.Speed.ProbeNoShade). An air raid and a sea
# battle lay no field, so the turns begin by the clock (-TheaterLookTimeFrom=, seconds after the game's start); gputurns.py sets each window's rows of the CSV
# against the base windows on either side of it. The kinds are the starts of the parts' names as the census of 24 December's flights printed them (a ship of
# the stage is an unnamed ProceduralMeshComponent or a ShipFineComponent). A flight that holds 60 a second reads 14.0 ms for the chip in every window, so
# the windows' own lines say nothing there: the bill's passes do.
OAHUPARTS="-TheaterLookTime=base|noclouds:tc.Speed.ProbeHide=AirClouds|nohaze:tc.Speed.ProbeHide=AirCloudShadows+AirHazeBand|nosea:tc.Speed.ProbeHide=StageSea|noland:tc.Speed.ProbeHide=Stage_land+Stage_shallows+Stage_reef|noworks:tc.Speed.ProbeHide=StageWorks+Stage_works|noships:tc.Speed.ProbeHide=ProceduralMeshComponent+ShipFineComponent|noplanes:tc.Speed.ProbeHide=AirPlane+AirHull+AirScrew+AirWreck+AirSmallThings|nofx:tc.Speed.ProbeHide=BattleEffects|noshade:tc.Speed.ProbeNoShade=Stage+AirPlane+AirHull+AirWreck+ProceduralMeshComponent+ShipFineComponent"
SAMARPARTS="-TheaterLookTime=base|nosea:tc.Speed.ProbeHide=StageSea|nofoam:tc.Speed.ProbeHide=SeaFoam+SeaMarks|noships:tc.Speed.ProbeHide=ShipFineComponent+ProceduralMeshComponent+SeaWreck|noplanes:tc.Speed.ProbeHide=SeaPlane|nofx:tc.Speed.ProbeHide=BattleEffects|noshade:tc.Speed.ProbeNoShade=ShipFineComponent+ProceduralMeshComponent+SeaPlane+SeaWreck"
# (26 Dec, asked for by the sea battles' thread: its tc.Speed.TightFilm, live and 0 as it comes, cuts every near piece of filmed smoke, fire and water to what its
# picture shows; one more turn in both flights where the game has it, beside "nofx", the most that anything done to the smoke can save)
tight() { has "tc.Speed.TightFilm" Campaign/TheaterSpeed.cpp && printf '%s' "|tight:tc.Speed.TightFilm=1"; }
# (and the graphics thread's plainer sea off Samar, tc.Speed.PlainSea 1, live too: a fleet action has no far form, so 1 is all there is)
plain() { has "tc.Speed.PlainSea" Campaign/TheaterSpeed.cpp && printf '%s' "|plain:tc.Speed.PlainSea=1"; }
partsbill() { local n="$1" frames="$2" settle="$3" measure="$4" c b took asked G; shift 4
  G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 "-csvCaptureFrames=$frames" "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1")
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"
  price "$n" -TheaterLookTimeFrom=25 "-TheaterLookTimeSettle=$settle" "-TheaterLookTimeMeasure=$measure" "$@"; c=$?
  [ -e "$O/gpu/$n.log" ] || return 1
  grep -a -E "Whole look timing: (no such setting|[0-9]+ settings read)" "$O/gpu/$n.log" | clean | cut -c1-230
  asked=$(grep -a -c 'Speed probe: tc.Speed.Probe' "$O/gpu/$n.log"); took=$(grep -a -c -E 'Speed probe: tc.Speed.ProbeHide "[^"]*" hid [1-9]|Speed probe: .* took the shadow of [1-9]' "$O/gpu/$n.log")
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$O/gpu/$n.log") windows timed; the probe was laid $asked times and took a part in $took of them"
  grep -a 'Speed probe: tc.Speed.Probe' "$O/gpu/$n.log" | clean | awk '{ h = $0; sub(/^.*ProbeHide "/, "", h); sub(/" hid .*$/, "", h); s = $0; sub(/^.*ProbeNoShade "/, "", s); sub(/" took .*$/, "", s); k = (h == "" ? "no shadow of " s : "hidden " h); n[k]++
    if ($0 !~ /hid 0 parts \(0 copies\); tc\.Speed\.ProbeNoShade "[^"]*" took the shadow of 0 parts/) t[k]++ }
    END { for (k in n) if (!t[k]) print "    TOOK NOTHING in any of its " n[k] " windows (a name changed? this log\047s census lines name the parts): " k }' | sort | cut -c1-230 | head -10
  if [ -e "$b" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ | cut -c1-140 | head -150; else echo "    $n: no gputurns.py beside this script or in the night's tools, or no CSV: read $O/gpu/$n.csv and the log with it"; fi; return $c; }
# (25 Dec) what the air battles' two cloud cuts save the chip (the graphics thread's tc.Speed.AirSkyOnce and tc.Speed.AirSkyTrim, both live and 0 as they come):
# a raid billed with the three settings in turns, the launch's own picture between every two, and two views held for a still under each setting (seconds
# after the turns begin; a turn lays the cloud mesh anew, a hitch that falls inside the settling). gputurns.py's every line goes into a file beside the
# bill, and airsky.py says of it what the see-through pass and all passes saved and whether the game laid the mesh that way. Its name first, the held
# seconds second, then the raid's words
AIRSKY="-TheaterLookTime=base|once:tc.Speed.AirSkyOnce=1|trim:tc.Speed.AirSkyTrim=1|both:tc.Speed.AirSkyOnce=1,tc.Speed.AirSkyTrim=1"
airsky() { local n="$1" hold="$2" c b s r="" G; shift 2
  G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=16000 "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1")
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"; s="$(dirname "$0")/airsky.py"; [ -e "$s" ] || s="$D/tool/airsky.py"; mkdir -p "$O/skypairs/$n"
  price "$n" -TheaterLookTimeFrom=25 -TheaterLookTimeSettle=1.5 -TheaterLookTimeMeasure=2 "-TheaterLookTimeHold=$hold" "-TheaterLookTimeStills=$O/skypairs/$n" "$@" "$AIRSKY"; c=$?
  [ -e "$O/gpu/$n.log" ] || return 1
  grep -a -E "Whole look timing: (no such setting|[0-9]+ settings read|[0-9]+ views to hold|view [0-9]+ held)|Air battle sky: tc.Speed.AirSkyOnce is on, but" "$O/gpu/$n.log" | clean | awk '!seen[$0]++' | cut -c1-230 | head -8
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$O/gpu/$n.log") windows timed, $(ls "$O/skypairs/$n" 2>/dev/null | grep -c '^held-') held stills in $O/skypairs/$n"
  if [ -e "$b" ] && [ -e "$s" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ -v > "$O/gpu/$n.turns.txt" 2>&1; r="$(python3 -I "$s" "$O/gpu/$n.log" "$O/gpu/$n.turns.txt" | cut -c1-300 | head -30)"; echo "$r"
  else echo "    $n: no gputurns.py or airsky.py beside this script or in the night's tools, or no CSV: read $O/gpu/$n.csv and the log with them"; fi
  case "$r" in *"NO READING"*|*"OLDER THAN THE SINGLE COAT"*) c=1;; esac # (a flight that priced nothing, or not the single coat, is not marked as flown)
  return $c; }
# (26 Dec) what a raid's sea costs the chip without the paint that never shows (the graphics thread's tc.Speed.PlainSea): launched at 2, so that the sea
# lies in blocks, with today's paint between every two settings. Its name first, the held seconds second, then the raid's words
PLAINSEA="-TheaterLookTime=base:tc.Speed.PlainSea=0|far:tc.Speed.PlainSea=2|near:tc.Speed.PlainSea=1|nosea:tc.Speed.ProbeHide=StageSea"
plainsea() { local n="$1" hold="$2" c b s r="" G; shift 2
  G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=16000 "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1")
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"; s="$(dirname "$0")/plainsea.py"; [ -e "$s" ] || s="$D/tool/plainsea.py"; mkdir -p "$O/seapairs/$n"
  price "$n" -TheaterSet=tc.Speed.PlainSea=2 -TheaterLookTimeFrom=25 -TheaterLookTimeSettle=1.5 -TheaterLookTimeMeasure=2 "-TheaterLookTimeHold=$hold" "-TheaterLookTimeStills=$O/seapairs/$n" "$@" "$PLAINSEA"; c=$?
  [ -e "$O/gpu/$n.log" ] || return 1
  grep -a -E "Whole look timing: (no such setting|[0-9]+ settings read|[0-9]+ views to hold|view [0-9]+ held)" "$O/gpu/$n.log" | clean | awk '!seen[$0]++' | cut -c1-230 | head -8
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$O/gpu/$n.log") windows timed, $(ls "$O/seapairs/$n" 2>/dev/null | grep -c '^held-') held stills in $O/seapairs/$n"
  if [ -e "$b" ] && [ -e "$s" ] && [ -e "$(dirname "$s")/airsky.py" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ -v > "$O/gpu/$n.turns.txt" 2>&1; r="$(python3 -I "$s" "$O/gpu/$n.log" "$O/gpu/$n.turns.txt" | cut -c1-300 | head -30)"; echo "$r"
  else echo "    $n: no gputurns.py, plainsea.py or airsky.py beside this script or in the night's tools, or no CSV: read $O/gpu/$n.csv and the log with them"; fi
  case "$r" in *"NO READING"*) c=1;; esac # (a flight that priced nothing is not marked as flown)
  return $c; }
# (26 Dec, asked for by the thread on the whole game's speed) the black before an air battle opens, with and without the three switches that go at it, in launches of
# their own: an aircraft's shapes are kept for the whole run, so turns inside one launch would time the first way only. openstop ends a launch by its .stop file, the
# way run.sh stops a flight as planned: 18 s after the opening held (the flyover's three stills are taken by then), or, with a number of soot streaks wanted, once
# that many are made (or OPENCAP s after the opening, 330 as it comes)
openstop() { local n="$1" soot="${2:-0}" L="$D/logs/$1.log" t so; while kill -0 $$ 2>/dev/null; do t=""
    while [ -e "$L" ]; do kill -0 $$ 2>/dev/null || return   # (a launch put aside as void and flown again is watched again: its log is gone first)
      if [ ! -e "$W/$n.stop" ] && grep -a -q "Air battle: the opening held" "$L"; then [ -n "$t" ] || t=$(date +%s); so=$(( $(date +%s) - t ))
        if [ "$soot" = 0 ]; then [ $so -ge "${OPENAFTER:-18}" ] && touch "$W/$n.stop"
        elif [ $so -ge "${OPENCAP:-330}" ] || [ "$(grep -a -c "Air battle: the soot behind the new B-17" "$L")" -ge "$soot" ]; then sleep "${OPENREST:-6}"; touch "$W/$n.stop"; fi; fi
      sleep "${OPENPOLL:-2}"; done
    sleep "${OPENPOLL:-2}"; done; }
quickplanes() { local n="$1" b way set i=0 c=0 r wp told=() ways="none quick" air=Battle/AirBattle.cpp old=tc.Speed.QuickPlanes=0 all=tc.Speed.QuickPlanes=1; mkdir -p "$O/quickplanes"
  b="$(dirname "$0")/raidopening.py"; [ -e "$b" ] || b="$D/tool/raidopening.py"; [ -e "$b" ] || { echo "    $n: no raidopening.py beside this script or in the night's tools"; return 1; }
  has '"tc.Speed.AirFileOnce"' $air && { old="$old,tc.Speed.AirFileOnce=0"; all="$all,tc.Speed.AirFileOnce=1"; }
  has '"tc.Speed.ModelFlat"' Campaign/CampaignMiniatures.cpp && { old="$old,tc.Speed.ModelFlat=0"; all="$all,tc.Speed.ModelFlat=1"; }
  [ "$all" = tc.Speed.QuickPlanes=1 ] || ways="$ways all"
  for way in $ways none; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    case $way in quick) set="tc.Speed.QuickPlanes=1${old#tc.Speed.QuickPlanes=0}"; told+=("$O/quickplanes/$n-$i.log=quick planes");; all) set="$all"; told+=("$O/quickplanes/$n-$i.log=all that go at the wait");;
      *) set="$old"; told+=("$O/quickplanes/$n-$i.log=as it comes");; esac
    openstop "$n-$i" $([ $way = quick ] && echo 3 || echo 0) & wp=$!
    fly "$D/tool/timed.sh" "$n-$i" 480 take -TheaterAirBattle=bremen-b17 "-TheaterAirBattleShots={OUT}" -TheaterAirRideType=B17 -TheaterFightEveryLook "-TheaterSet=$set"; r=$?
    kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; [ -e "$D/logs/$n-$i.log" ] || return 1; cp "$D/logs/$n-$i.log" "$O/quickplanes/"; "$D/tool/jpg.sh" "$n-$i" 2>/dev/null
    [ $r = 0 ] || c=$r
    grep -a "names no console variable" "$D/logs/$n-$i.log" | clean | cut -c1-200 | head -3; echo "    $n-$i: $set, $(ls "$D/shots/$n-$i" 2>/dev/null | grep -c .) stills, heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  r="$(python3 -I "$b" "${told[@]}" | cut -c1-330)"; echo "$r"; case "$r" in *"NO READING"*) echo "    $n: not marked, to be flown again once the cause is known"; c=1;; esac
  echo "    $n: TO LOOK AT, quick planes ($n-2) beside as it comes ($n-1): the flyover's stills of the same names, and in $n-2 the rides on a B-17: her turrets, doors and glass, the soot behind an engine, and the fighters and bombers farther than 300 m: every part in its own paint"
  return $c; }
# (25 Dec, asked for by the graphics thread) the raid on Bremen with both cloud cuts on from the launch, unbilled: the battle's first laying must be the
# lean one, the trim's own count is read from its lines every 30 s, and the photographer's first still shows whether the clouds were there; its name first
airskywhole() { local n="$1" c s r=""; s="$(dirname "$0")/airsky.py"; [ -e "$s" ] || s="$D/tool/airsky.py"; mkdir -p "$O/gpu"
  fly "$D/tool/timed.sh" "$n" 470 take -TheaterAirBattle=bremen-b17 "-TheaterAirBattleShots={OUT}" -TheaterFightEveryLook -TheaterSet=tc.Speed.AirSkyOnce=1,tc.Speed.AirSkyTrim=1; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/gpu/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -a -E "Air battle sky: (every puff painted|tc.Speed.AirSkyOnce is on, but)" "$D/logs/$n.log" | clean | awk '!seen[$0]++' | cut -c1-230 | head -4
  if [ -e "$s" ]; then r="$(python3 -I "$s" "$O/gpu/$n.log" | cut -c1-300 | head -8)"; echo "$r"; else echo "    $n: no airsky.py beside this script or in the night's tools: read $O/gpu/$n.log with it"; fi
  case "$r" in *"NO READING"*|*"OLDER THAN THE SINGLE COAT"*) c=1;; esac # (a raid that did not open lean, or without the single coat, is not marked as flown)
  echo "    $n: $(ls "$D/shots/$n" 2>/dev/null | grep -c .) stills (the first must show the raid's clouds), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# (25 Dec) what a setting saves of the processor's named jobs: two settings in turns, each long enough (ten seconds) to hold a whole five-second line of the
# speed log, read by jobturns.py. Its name first, the limit in seconds second, the setting third, then the launch's words
jobturns() { local n="$1" limit="$2" set="$3" c b; shift 3; b="$(dirname "$0")/jobturns.py"; [ -e "$b" ] || b="$D/tool/jobturns.py"; mkdir -p "$O/jobs"
  fly "$D/tool/timed.sh" "$n" "$limit" take "$@" -TheaterFightEveryLook -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=7.5 "-TheaterLookTime=base|$set"; c=$?; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/jobs/"
  grep -a -E "Whole look timing: (no such setting|[0-9]+ settings read)" "$O/jobs/$n.log" | clean | cut -c1-230
  if [ -e "$b" ]; then python3 -I "$b" "$O/jobs/$n.log" ${JOBSOF:-} ${THICK:-} | sed 's/^/    /' | cut -c1-120; else echo "    $n: no jobturns.py beside this script or in $D/tool: read $O/jobs/$n.log with it"; fi
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# (26 Dec) what the long pictures of a flight are made of, by the innermost job that holds each: of 24 December's air battles a fifth had no cause the log could give
stutters() { local n="$1" b; b="$(dirname "$0")/stutters.py"; [ -e "$b" ] || b="$D/tool/stutters.py"; [ -e "$b" ] && [ -e "$O/jobs/$n.log" ] || return 0
  echo "    $n: what held the game thread in its long pictures:"; python3 -I "$b" "$O/jobs/$n.log" | sed 's/^/    /' | cut -c1-120; }
# (26 Dec) every saving of the processor's that changes no picture, on at once and in turns with the game as built, through the film of a fight: its name, then the setting
allsame() { local n="$1" c b JOBSOF="LandTick LandDrawArmour LandPumpLive LandArmour LandMen LandSettleTorn LandClutter LandClutterMade LandEffectsEnd EffectsKitOnWorker EffectsWait EffectsSend"
  jobturns "$n" 420 "$2" "-TheaterLandTicket=$TICKET" -TheaterLandSide=none; c=$?; [ -e "$O/jobs/$n.log" ] || return 1
  b="$(dirname "$0")/settle.py"; [ -e "$b" ] || b="$D/tool/settle.py"
  if [ -e "$b" ]; then python3 -I "$b" "$O/jobs/$n.log" | cut -c1-300; else echo "    no settle.py beside this script or in $D/tool: read $O/jobs/$n.log with it"; fi
  stutters "$n"; echo "    $n: $(grep -a -c 'the film cuts' "$O/jobs/$n.log") cuts of the film"; return $c; }
# (26 Dec, asked for by the graphics thread) the same through a sea battle's guns, where a hot Mac's game thread holds the picture back: the two battle lines
# from ten seconds before the first salvo to the end, played as Brian would watch it (no pictures, no skips; the scene's own bench word closes the game), the
# speed switches of the sea in turns; its name, then any words more for the launch. "all" is every one of them with the put-away table left alone
seaturns() { local n="$1" t r c foam="" JOBSOF="--with=SeaTick SeaTick SeaMarks EffectsKitHere EffectsKitOnWorker EffectsWait EffectsSend SeaStep SeaStage SeaHull SeaWater SeaWrecks SeaSound MapUpdate"; shift
  local puffs="tc.Speed.LeanPuffs=1,tc.Speed.BriskPuffs=1"; if has "tc.Speed.LeanFoam" Campaign/TheaterSpeed.cpp; then foam="tc.Speed.LeanFoam=2"; fi
  t="$(jobturns "$n" 620 "aside:tc.Speed.SeaAside=1|puffs:$puffs${foam:+|foam:$foam}|all:tc.Speed.SeaAside=1,$puffs,tc.Speed.HoldAway=1${foam:+,$foam}" -TheaterSeaBattle=two-lines -TheaterSeaBattleFrom=245 -TheaterSeaBench=15,end -TheaterLookTimeFrom=25 "$@")"; c=$?; echo "$t"
  [ -e "$O/jobs/$n.log" ] || return 1
  grep -a -E "Sea battle: (frame times over|threads over|.*; quitting)" "$O/jobs/$n.log" | clean | cut -c1-260 | head -5
  # (SeaAside took only where the game thread waited for the other core: with the row realsea on there is no foam to lay meanwhile, and it stands aside)
  r="$(printf '%s\n' "$t" | awk '/^ *aside: /{on=1; next} /^ *[a-z]+: [0-9]+ reports/{on=0} on && $1=="EffectsKitOnWorker"{print $2=="never" ? "no" : "yes"}')"
  case "$r" in yes) ;; no) echo "    $n: THE KIT NEVER WENT TO THE OTHER CORE under aside (the real water on, or the switch did not reach the scene): its figures say nothing of tc.Speed.SeaAside"; c=1;;
    *) echo "    $n: no reading of aside in this flight: not marked, to be flown again"; c=1;; esac
  echo "    $n: how to read it: the game line says whether a battle gets smoother, the named jobs why: aside is worth SeaTick's saving; puffs EffectsKitHere's and EffectsSend's; foam (where flown) SeaMarks's; the put-away table MapUpdate's under all. WORTH ASKING BRIAN if all takes 2 ms or more off the game line"; return $c; }
# the engine's bill without the two rhi.Metal.Sample settings: what the gear itself costs (price() reads this G)
gear() { local G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=8500); price speed-gear-vin "-TheaterSteps=$S/vinnitsa.steps.txt"; }
# (25 Dec, the freeze asked back on purpose) what two launches of one piece made at first use, side by side: the launch's own first frames, the field's
# coming up, the battle after it, the engine's work on shaders; the later flight first named, then the earlier one it is read against
kept() { local x b n="$1" first="$2"; b="$(dirname "$0")/pipes.py"; [ -e "$b" ] || b="$D/tool/pipes.py"
  if [ ! -e "$b" ] || [ ! -e "$O/gpu/$first.csv" ] || [ ! -e "$O/gpu/$n.csv" ]; then echo "    $n: not set beside $first (no pipes.py, or one of the two has no CSV: fly $first first, in the same night)"; return 0; fi
  echo "    $n beside $first, what each launch made at first use (the same launch words but for what the names say):"
  for x in "$first" "$n"; do echo "      $x:"; python3 -I "$b" "$O/gpu/$x.csv" "$O/gpu/$x.log" | grep -E "^ +[01]-[0-9]+ |As the field came up|In the battle after that|The engine's own work on shaders|no lines of the engine's work" | cut -c1-230 | sed 's/^ */        /'; done
  echo "      (kept by the Mac from one launch to the next: the later flight's lost ms far under the earlier one's, at the launch and as the field came up)"; }
# whether a cold flight's launch words took: the colour format of the scene's picture as the engine gives it at frame 706 (its name, the format asked)
coldsaid() { local n="$1" want="$2" got; got=$(grep -a -E 'r\.SceneColorFormat = "?[0-9]' "$O/gpu/$n.log" 2>/dev/null | head -1 | sed -E 's/.*r\.SceneColorFormat = "?([0-9]+).*/\1/')
  if [ "$got" = "$want" ]; then echo "    $n: the scene's picture was drawn in colour format $want, which no flight or sitting on this Mac had drawn in before the freeze test: the lit picture's pipelines are new to it"
  else echo "    $n: THE COLOUR FORMAT WAS NOT SET (asked $want, the engine gives '${got:-nothing}'): this flight is a plain one and says nothing of a cold start"; fi; }
# (25 Dec) THE FREEZE ASKED BACK ON PURPOSE, THE NEARER WAY: a plain step run (no bill: while a battle waits for its materials the frames run on, up to four
# minutes of them by the land battle's own note of 21 Nov, and a bill of 8,500 frames would end before the fight) with the engine's stores of compiled shaders
# switched off for materials, so that everything the battle draws is compiled on this machine as on a Mac that kept nothing. Its name, 0 or 1 for the cure
# (tc.Speed.WarmField), then the launch's own words: coldjobs gives -nomaterialshaderddc with r.ShaderCompiler.JobCacheDDC=0 in the -TheaterSet word (set as the
# campaign table begins to be laid: the engine's own shaders are read from the store as ever, the launch is the usual one); coldall gives -noshaderddc (every
# store off from the first moment: the engine's own shaders too, a far longer launch). NEVER FLOWN BY 25 DEC: the two launch words and the variable are in the
# engine's files by name (a names-only search on the Mac, 25 Dec), what they do is my reading, not read there. So each flight says itself whether it was cold:
# the battle's own wait for its materials (0.2 s with all kept, 25 Dec) and the speed log's spells of shader work (Campaign/ShaderSpell.h)
coldjobs() { local n="$1" cure="$2" c f q sets ready waits left sp L; shift 2; f="$(dirname "$0")/fightstart.py"; [ -e "$f" ] || f="$D/tool/fightstart.py"
  q="$(levels)"; sets="tc.Speed.WarmField=$cure$TELL"; case " $* " in *" -noshaderddc "*) ;; *) sets="$sets,r.ShaderCompiler.JobCacheDDC=0";; esac; [ -z "$q" ] || sets="$sets,$q"
  fly "$D/tool/timed.sh" "$n" "${COLDLIMIT:-1500}" take "-TheaterSteps=$S/vinnitsa.steps.txt" -TheaterFightEveryLook "-TheaterSet=$sets" "$@"; c=$?
  L="$D/logs/$n.log"; [ -e "$L" ] || return 1; cp "$L" "$O/"
  ready=$(grep -a -o 'Land battle: the materials ready after [0-9.]* s' "$L" | head -1 | sed -E 's/.*after ([0-9.]+) s/\1/')
  waits=$(grep -a -c 'Land battle: waiting for the materials' "$L"); sp=$(grep -a -c 'Speed: shader jobs under way' "$L")
  left=$(grep -a -o 'Land battle: waiting for the materials, [0-9]* shader jobs left' "$L" | head -1 | sed -E 's/.*materials, ([0-9]+) .*/\1/')
  if [ "$waits" -gt 0 ] || awk -v w="${ready:-0}" 'BEGIN{exit !(w+0 >= 3)}'; then
    echo "    $n: A COLD START: the battle waited ${ready:-over 240} s for its materials (${left:-0} shader jobs still to do 5 s in; 0.2 s and none with all kept, 25 Dec), and the speed log has $sp spells of the engine's work on shaders"
  else echo "    $n: NOT A COLD START (the battle's materials were ready after ${ready:-no wait at all}${ready:+ s}; $sp spells of shader work in the speed log): the engine did not take the launch's words, or reads them only at its own start. This flight is a plain one and says nothing of the freeze"; fi
  grep -a 'Speed: shader jobs done' "$L" | clean | cut -c1-200 | head -14 | sed 's/^/      /'
  echo "    $n: $(grep -a -c 'Land battle: first drawn at' "$L") kinds of mesh and paint first drawn after the opening, named by the game (tc.Speed.WarmTell); the engine's cache store refused $(grep -a -c 'Insufficient Storage (507)' "$L") writes (with its stores of shaders off this flight should write none of those)"
  [ "$cure" = 0 ] || grep -a -E "Land battle: the opening hung" "$L" | clean | cut -c1-420 | head -2
  if [ -e "$f" ]; then python3 -I "$f" "$L" | grep -E "the cure (ON|off)|THE (FIGHT BEGINS|FIRST THING|FILM'S FIRST)" | cut -c1-250; else echo "    $n: no fightstart.py beside this script or in $D/tool: read in the speed thread"; fi
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null): minutes of compiling on every core warm this Mac, so no timed flight right after this one"; return $c; }
# pipelines made at the moment of drawing: the billed step run (price() reads this G), read by pipes.py; its name first, then any words more for the launch
# (speed-pipes-vin: tc.Speed.WarmField off by name; speed-warm-vin: on; speed-warmlean-vin: on with the lean ways; each with tc.Speed.WarmTell where the game has it)
pipes() { local c b f n="$1" G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=8500 "-csvExecCmds=700:r.PSOPrecaching,702:r.PSOPrecache.Components,703:r.PSOPrecache.ProxyCreationWhenPSOReady,704:r.PSOPrecache.ProxyCreationDelayStrategy,705:r.PSOPrecache.Resources,706:r.SceneColorFormat")
  shift; b="$(dirname "$0")/pipes.py"; [ -e "$b" ] || b="$D/tool/pipes.py"; f="$(dirname "$0")/fightstart.py"; [ -e "$f" ] || f="$D/tool/fightstart.py"; price "$n" "-TheaterSteps=$S/vinnitsa.steps.txt" "$@"; c=$?
  echo "    $n: $(grep -a -c 'Land battle: first drawn at' "$O/gpu/$n.log" 2>/dev/null) kinds of mesh and paint first drawn after the opening, named by the game (tc.Speed.WarmTell: none where the game has none or the launch did not ask)"
  if [ -e "$b" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" | cut -c1-230 | head -70; else echo "    $n: no pipes.py beside this script or in $D/tool, or no CSV: read in the speed thread"; fi
  # (25 Dec) when the engine was at work on materials' shaders, by the speed log's own two lines (Campaign/ShaderSpell.h): a freeze inside such a spell is compiling
  echo "    $n: $(grep -a -c 'Speed: shader jobs under way' "$O/gpu/$n.log" 2>/dev/null) spells of the engine's own work on shaders by the speed log (none where nothing was compiled or fetched, or in a game without the lines)"
  grep -a 'Speed: shader jobs done' "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-200 | head -12 | sed 's/^/      /'
  # (25 Dec) the plain verdict beside the pipelines' count: did the picture stand as the fight began, at the first thing knocked down, at the film's first close cut
  if [ -e "$f" ] && [ -e "$O/gpu/$n.log" ]; then python3 -I "$f" "$O/gpu/$n.log" | grep -E "the cure (ON|off)|THE (FIGHT BEGINS|FIRST THING|FILM'S FIRST)" | cut -c1-250; else echo "    $n: no fightstart.py beside this script or in $D/tool: read in the speed thread"; fi; return $c; }
# what the Mac does with the game's graphics memory under Normandy's stutters: the live battle as built with the watcher beside it (fly() starts and stops it), then
# wiredstorm.py sets its readings under the log's stutters. A word after the name makes it the billed flight (the engine's bill of the first 12,000 frames).
wired() { local n="$1" bill="$2" c b sb L G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=12000); mkdir -p "$O/wired"
  b="$(dirname "$0")/wiredstorm.py"; [ -e "$b" ] || b="$D/tool/wiredstorm.py"; sb="$(dirname "$0")/stormbill.py"; [ -e "$sb" ] || sb="$D/tool/stormbill.py"
  [ -e "$WATCHER" ] || { echo "    $n: no wiredwatch.py beside this script or in $D/tool: nothing would be noted, not flown"; return 1; }
  if [ -n "$bill" ]; then MEMWATCH=1 price "$n" -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"; c=$?; L="$O/gpu/$n.log"
  else MEMWATCH=1 fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"; c=$?; [ -e "$D/logs/$n.log" ] && cp "$D/logs/$n.log" "$O/wired/"; L="$O/wired/$n.log"; fi
  [ -e "$L" ] || return 1
  if [ -e "$b" ] && [ -e "$O/wired/$n.tsv" ]; then python3 -I "$b" "$L" "$O/wired/$n.tsv" | cut -c1-330 | sed -n "1,36p"; else echo "    $n: no wiredstorm.py beside this script or in $D/tool, or no readings: read in the speed thread"; fi
  if [ -n "$bill" ] && [ -e "$sb" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$sb" "$O/gpu/$n.csv" -x 2.0 | cut -c1-230 | sed -n "1,40p"; fi
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# (25 Dec) A MONTH'S END LATE IN A WAR (month_wait/ beside this script, in the test copy's Tools: the night's folder of tools has files only). monthwait flies the
# game over two saved wars of the whole world, four months ended; months.py times the same months in the Mac's own JavaScript shell, the game shut, with the
# installed rules, with the shorter wait and with its third round, in turns
MONTHS="$(dirname "$0")/month_wait"; [ -e "$MONTHS/months.py" ] || MONTHS="$T/speed_night/month_wait"
monthwait() { local n="$1" c b f k kp=""; b="$(dirname "$0")/monthends.py"; [ -e "$b" ] || b="$D/tool/monthends.py"; mkdir -p "$O/months"
  k="$(dirname "$0")/whichcores.py"; [ -e "$k" ] || k="$D/tool/whichcores.py"; [ -e "$k" ] || k="$T/speed_night/whichcores.py" # (which of the Mac's cores the rules work on meanwhile: only read)
  for f in sui-1944-03-late-war ger-1943-09-late-war; do gunzip -c "$MONTHS/$f.json.gz" > "$O/months/$f.json" || return 1; done; cp "$MONTHS/month-wait.steps.txt" "$O/months/" || return 1
  [ -e "$k" ] && { python3 -I "$k" watch "$D/logs/$n.log" "$O/months/$n.cores.tsv" 900 $$ & kp=$!; }
  fly "$D/tool/timed.sh" "$n" 600 take "-TheaterSteps=$O/months/month-wait.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -n "$kp" ] && { kill "$kp" 2>/dev/null; wait "$kp" 2>/dev/null; }
  rm -f "$O/months/sui-1944-03-late-war.json" "$O/months/ger-1943-09-late-war.json"; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  if [ -e "$b" ]; then python3 -I "$b" "$O/months/$n.log" | cut -c1-230; else grep -a "over endMonth" "$O/months/$n.log" | clean; fi
  [ -e "$O/months/$n.cores.tsv" ] && python3 -I "$k" table "$O/months/$n.cores.tsv" "$O/months/$n.log" | cut -c1-230
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the switch as it ships, through the town fight at Tula
size_ships() { local n=speed-size-tula c; mkdir -p "$O/size"; fly "$D/tool/timed.sh" "$n" 660 take "-TheaterSteps=$S/tula.steps.txt" -TheaterFightEveryLook -TheaterSet=tc.Speed.Size=2; c=$?; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/size/"
  grep -E "Speed: the picture is drawn at" "$D/logs/$n.log" | clean | cut -c1-230
  echo "    $n: $(grep -c 'Speed: the picture is drawn at' "$D/logs/$n.log") changes of size, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# four wars opened in one sitting and nine buttons, three launches: as built, with the whole-game thread's five switches, as built again
OPENWAR="$(dirname "$0")/open_war"; [ -e "$OPENWAR/open-war.steps.txt" ] || OPENWAR="$T/speed_night/open_war"
OPENSET="tc.Speed.PiecesTogether=1,tc.Speed.LandQuick=1,tc.Speed.LandOnce=1,tc.Speed.HeightsOnce=1,tc.Speed.PressAside=2" # (2: in a run of steps too)
openwar() { local n="$1" b f i c=0 r; b="$(dirname "$0")/openwar.py"; [ -e "$b" ] || b="$D/tool/openwar.py"; [ -e "$b" ] || b="$T/speed_night/openwar.py"; mkdir -p "$O/openwar"
  for f in "$MONTHS/ger-1943-09-late-war" "$OPENWAR/ger-1944-01-late-war" "$MONTHS/sui-1944-03-late-war"; do gunzip -c "$f.json.gz" > "$O/openwar/${f##*/}.json" || return 1; done
  cp "$OPENWAR/open-war.steps.txt" "$O/openwar/" || return 1
  for i in 1 2 3; do [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    if [ $i = 2 ]; then openwar_once "$n-$i" "-TheaterSet=$OPENSET"; else openwar_once "$n-$i"; fi; r=$?; [ $r = 0 ] || c=$r; done
  rm -f "$O/openwar/"*-late-war.json; python3 -I "$b" "$O/openwar" "$n-1" "$n-2" "$n-3" | cut -c1-230; return $c; }
openwar_once() { local n="$1" c; fly "$D/tool/timed.sh" "$n" 420 take "-TheaterSteps=$O/openwar/open-war.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/openwar/"; cp "$D/shots/$n/steps.jsonl" "$O/openwar/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/openwar/$n.log" | clean | cut -c1-200 | head -8; echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# only the squares of towns that changed laid again (the whole-game thread's tc.Speed.TownsChanged, 0 as it comes; read at every building of the towns): three
# wars opened in one sitting and a month played, four launches, the switch off, on, on, off, so that each way has two and neither has the first launch alone.
# The game writes a line at every building with the switch off too; townsbuilt.py sets them side by side, with the long frames they fall in
townschanged() { local n="$1" b f i=0 c=0 r way told; b="$(dirname "$0")/townsbuilt.py"; [ -e "$b" ] || b="$D/tool/townsbuilt.py"; [ -e "$b" ] || b="$T/speed_night/townsbuilt.py"; mkdir -p "$O/towns"; told=()
  for f in "$MONTHS/ger-1943-09-late-war" "$OPENWAR/ger-1944-01-late-war" "$MONTHS/sui-1944-03-late-war" "$T/pacific_run/saves/usa-1942-03-landings-on"; do gunzip -c "$f.json.gz" > "$O/towns/${f##*/}.json" || return 1; done
  cp "$OPENWAR/towns-changed.steps.txt" "$O/towns/" || return 1
  for way in 0 1 1 0; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    towns_once "$n-$i" "-TheaterSet=tc.Speed.TownsChanged=$way"; r=$?; [ $r = 0 ] || c=$r; told+=("$n-$i=$way"); done
  rm -f "$O/towns/"*-late-war.json "$O/towns/usa-1942-03-landings-on.json"; r="$(python3 -I "$b" "$O/towns" "${told[@]}" | cut -c1-420)"; echo "$r"
  case "$r" in *"NO READING"*) c=1;; esac # (flights that priced nothing are not marked as flown)
  return $c; }
towns_once() { local n="$1" c; fly "$D/tool/timed.sh" "$n" 540 take "-TheaterSteps=$O/towns/towns-changed.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/towns/"; cp "$D/shots/$n/steps.jsonl" "$O/towns/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/towns/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'Towns built in' "$O/towns/$n.log") buildings of the towns told, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the stops while the fine ground of a new part of the world is modelled: one step run, launched once for every way of modelling it (tc.Speed.QuietModel)
GROUND="$(dirname "$0")/ground_stop"; [ -e "$GROUND/ground-stop.steps.txt" ] || GROUND="$T/speed_night/ground_stop"
groundstop() { local n="$1" b way i=0 c=0 r ways="0 3 2 1 0" told=(); b="$(dirname "$0")/groundstop.py"; [ -e "$b" ] || b="$D/tool/groundstop.py"; [ -e "$b" ] || b="$T/speed_night/groundstop.py"; mkdir -p "$O/groundstop"
  cp "$GROUND/ground-stop.steps.txt" "$O/groundstop/" || return 1; has "tc.Speed.SheetHands" Campaign/TheaterSpeed.cpp && ways="0 5 3 2 0"
  for way in $ways; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    if [ $way = 0 ]; then groundstop_once "$n-$i"; r=$?; told+=("$n-$i=as built"); else groundstop_once "$n-$i" "-TheaterSet=tc.Speed.QuietModel=$way"; r=$?; told+=("$n-$i=tc.Speed.QuietModel=$way"); fi; [ $r = 0 ] || c=$r; done
  python3 -I "$b" "$O/groundstop" "${told[@]}" | cut -c1-230; return $c; }
groundstop_once() { local n="$1" c; fly "$D/tool/timed.sh" "$n" 240 take "-TheaterSteps=$O/groundstop/ground-stop.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/groundstop/"; cp "$D/shots/$n/steps.jsonl" "$O/groundstop/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/groundstop/$n.log" | clean | cut -c1-200 | head -8; echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the game started sooner: the whole-game thread's tc.Speed.GroundAhead is read once, as the module starts, so the same short sitting is launched as built and with it in turns
AHEAD="$(dirname "$0")/ground_ahead"; [ -e "$AHEAD/ground-ahead.steps.txt" ] || AHEAD="$T/speed_night/ground_ahead"
# (the ways: G the ground ahead, A the assets ahead, R the rivers near, - as built; a launch keeps its number where one is left out)
groundahead() { local n="$1" b way i=0 c=0 r set ways bad="" g="" a="" told=(); b="$(dirname "$0")/startspan.py"; [ -e "$b" ] || b="$D/tool/startspan.py"; [ -e "$b" ] || b="$T/speed_night/startspan.py"; mkdir -p "$O/groundahead"
  cp "$AHEAD/ground-ahead.steps.txt" "$O/groundahead/" || return 1; has "tc.Speed.GroundAhead" Campaign/GroundAhead.cpp && g=1; has "tc.Speed.AssetsAhead" LaunchAhead.cpp && a=1
  if [ -n "$g" ] && [ -n "$a" ]; then ways="- G A GA GA A G -"; elif [ -n "$a" ]; then ways="- A - A"; else ways="- G - G"; fi
  [ -n "$g" ] && has "tc.Speed.RiversNear" Campaign/CampaignMapActor.cpp && ways="$ways GR"
  for way in $ways; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    set=""; case "$way" in *G*) set="tc.Speed.GroundAhead=1";; esac
    case "$way" in *A*) [ -n "$bad" ] && { echo "    $n-$i: left out: no further launch with tc.Speed.AssetsAhead after the one that did not come up"; continue; }; set="${set:+$set,}tc.Speed.AssetsAhead=1";; esac
    case "$way" in *R*) set="$set,tc.Speed.RiversNear=1";; esac
    if [ -z "$set" ]; then groundahead_once "$n-$i"; r=$?; told+=("$n-$i=as built"); else groundahead_once "$n-$i" "-TheaterSet=$set"; r=$?; told+=("$n-$i=$set"); fi; [ $r = 0 ] || c=$r
    case "$way" in *A*) if ! grep -a -q "Engine is initialized" "$D/logs/$n-$i.log" 2>/dev/null; then bad=1; c=1
      echo "    $n-$i: THE GAME DID NOT COME UP WITH tc.Speed.AssetsAhead (no \"Engine is initialized\" in its log): THE SWITCH STAYS 0, and the whole-game thread is to be told"; fi;; esac; done
  python3 -I "$b" "$O/groundahead" "${told[@]}" | cut -c1-420; return $c; }
# (the whole-game thread's condition for tc.Speed.AssetsAhead: a launch that has not written "Engine is initialized" 60 s after its log began is
# stopped by its .stop file, the way run.sh stops a flight as planned; a launch put aside as void and flown again is watched again)
initcap() { local n="$1" k; while :; do k=0; while [ ! -e "$D/logs/$n.log" ]; do sleep 1; done
    while [ $k -lt ${INITCAP:-60} ] && [ -e "$D/logs/$n.log" ] && ! grep -a -q "Engine is initialized" "$D/logs/$n.log" 2>/dev/null; do sleep 1; k=$((k + 1)); done
    [ $k -ge ${INITCAP:-60} ] && [ -e "$D/logs/$n.log" ] && { touch "$W/$n.stop"; echo "    $n: NO \"Engine is initialized\" ${INITCAP:-60} s AFTER ITS LOG BEGAN: STOPPED"; }
    while [ -e "$D/logs/$n.log" ]; do sleep 2; done; done; }
groundahead_once() { local n="$1" c wp=""; case " ${*:2} " in *tc.Speed.AssetsAhead=1*) initcap "$n" & wp=$!;; esac
  fly "$D/tool/timed.sh" "$n" 150 take "-TheaterSteps=$O/groundahead/ground-ahead.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -n "$wp" ] && { kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; }
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/groundahead/"; cp "$D/shots/$n/steps.jsonl" "$O/groundahead/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/groundahead/$n.log" | clean | cut -c1-200 | head -8; echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the seconds before the engine is started at all: the whole-game thread's quick start (Tools/quick_start of the tree looked at: a kit, and a patch to the Play
# icon that is not laid on). No launch; fresh.sh key and time.sh only read. QSTREE: another game's folder than the built game's; QSBUILD=1: the build tool too
quickstart() { local n="$1" g="${QSTREE:-$P}" q o c w=(); q="$g/Tools/quick_start"; mkdir -p "$O/quickstart"; o="$O/quickstart/$n"
  [ -e "$q/fresh.sh" ] && [ -e "$q/time.sh" ] || { echo "    $n: no Tools/quick_start in $g"; return 1; }
  if [ "${QSBUILD:-0}" = 1 ]; then w=(--with-build); echo "    $n: the tree looked at: $g; the build tool is asked too (QSBUILD=1)"
  else echo "    $n: the tree looked at: $g; the build tool is not asked (QSBUILD=1 asks it, and on a tree that is not built it would compile)"; fi
  bash "$q/fresh.sh" key > "$o.key.txt" 2>&1; c=$?
  if [ $c = 0 ]; then echo "    $n: the quick look can write its note on this tree ($(grep -c . "$o.key.txt") lines, kept in $o.key.txt)"
  else echo "    $n: THE QUICK LOOK CAN WRITE NO NOTE ON THIS TREE (exit $c). What stands in the way, for the whole-game thread:"; clean < "$o.key.txt" | cut -c1-300 | head -12 | sed 's/^/      /'; fi
  bash "$q/time.sh" "${w[@]}" > "$o.time.txt" 2>&1; c=$?
  clean < "$o.time.txt" | cut -c1-300 | head -14 | sed 's/^/      /'
  grep -q "^run 1:" "$o.time.txt" || { echo "    $n: time.sh gave no line of a run (exit $c): not marked"; return 1; }
  grep -q "IT FAILED" "$o.time.txt" && echo "    $n: ONE OF THE FOUR FAILED IN A RUN: its seconds are no price"
  echo "    $n: nothing of the game was changed and nothing is on the Play icon. The patch goes on only with Brian's yes; heat at the end $("$TC/heat/heat" 2>/dev/null)"; return 0; }
# the game started without the engine add-ons it never touches: the whole-game thread's launch trim (Tools/launch_trim of the built game's own tree), a word on the
# launch line and no game code. The ways: - as built, B and A the kit's two lists, t a first launch with a list, thrown away (it may make shaders anew)
TRIM="$T/launch_trim"; ENGSRC="/Users/Shared/Epic Games/UE_5.8/Engine/Source/Runtime/Projects/Private/PluginManager.cpp"
launchtrim() { local n="$1" way kind word long why L i=0 c=0 r wb="" wa="" f0 f1 m0 m1 stop="" bad="" src="${TRIMENG:-$ENGSRC}" told=(); mkdir -p "$O/launchtrim"; cp "$AHEAD/ground-ahead.steps.txt" "$O/launchtrim/" || return 1
  if [ ! -e "$src" ]; then echo "    $n: no engine source at $src: the first launch with a word says whether this engine takes it"
  elif grep -q "DisablePlugins" "$src"; then echo "    $n: this engine's plugin manager names the word in its source ($(grep -c "DisablePlugins" "$src") lines of $(basename "$src"))"
  else echo "    $n: THIS ENGINE'S PLUGIN MANAGER DOES NOT NAME DisablePlugins IN ITS SOURCE ($src): no launch flown, and the whole-game thread is to be told"; return 0; fi
  f0=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}'); f0=${TRIMFREE:-${f0:-9999}}
  [ "$f0" -ge 2500 ] || { echo "    $n: not begun: $f0 MB free on the disk, and a first launch with another set of plugins may make shaders anew into the cache store (2500 MB and more)"; return 1; }
  for way in - Bt At B A A B -; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    case "$way" in -) kind="as built"; word=""; L="";; B*) kind="list B"; word="$wb"; L=B;; *) kind="list A"; word="$wa"; L=A;; esac
    case "$way" in *t) kind="$kind, its first launch (not judged)";; esac
    if [ -n "$L" ]; then why="$stop"; case "$bad" in *"$L"*) why="list $L is not flown again after its launch above";; esac
      [ -z "$why" ] || { echo "    $n-$i ($kind): left out: $why"; continue; }; fi
    case "$way" in -) launchtrim_once "$n-$i" 0 150;; *t) launchtrim_once "$n-$i" "${TRIMCAP1:-150}" 300 "$word";; *) launchtrim_once "$n-$i" "${TRIMCAP:-60}" 150 "$word";; esac; r=$?
    [ $r = 0 ] || c=$r; [ -e "$O/launchtrim/$n-$i.log" ] || { echo "    $n-$i: no log: nothing more flown"; c=1; break; }; told+=("$kind=$O/launchtrim/$n-$i.log")
    if [ $i = 1 ]; then m0=$(grep -a -c "LogPluginManager: Mounting" "$O/launchtrim/$n-1.log")
      wb=$(python3 -I "$TRIM/trimwords.py" --list B "$O/launchtrim/$n-1.log" 2>/dev/null | head -1); wa=$(python3 -I "$TRIM/trimwords.py" --list A "$O/launchtrim/$n-1.log" 2>/dev/null | head -1)
      case "$wb" in -DisablePlugins=*) ;; *) echo "    $n: the first launch's log names no mounted plugin ($m0 lines): the words are from the kit's own list of 23 December"
        wb=$(python3 -I "$TRIM/trimwords.py" --list B 2>/dev/null | head -1); wa=$(python3 -I "$TRIM/trimwords.py" --list A 2>/dev/null | head -1);; esac
      case "$wb$wa" in -DisablePlugins=*-DisablePlugins=*) ;; *) echo "    $n: trimwords.py wrote no word: nothing more flown"; c=1; break;; esac
      long=""; [ ${#wb} -gt 4000 ] && long=" (over 4,000: if the engine cuts the word its last names stay mounted, and trimread.py says STILL MOUNTED)"
      echo "    $n: as built $m0 plugins mounted; list B asks $(echo "$wb" | tr ',' '\n' | grep -c .) off in ${#wb} letters$long, list A $(echo "$wa" | tr ',' '\n' | grep -c .) in ${#wa}"; continue; fi
    [ -n "$L" ] || continue
    m1=$(grep -a -c "LogPluginManager: Mounting" "$O/launchtrim/$n-$i.log"); f1=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}'); f1=${TRIMFREE1:-${f1:-$f0}}
    echo "    $n-$i ($kind): $m1 plugins mounted for $m0 as built, shader compiler lines $(grep -a -c -E "LogShaderCompilers|ShaderCompileWorker" "$O/launchtrim/$n-$i.log") (as built $(grep -a -c -E "LogShaderCompilers|ShaderCompileWorker" "$O/launchtrim/$n-1.log")), $f1 MB free ($f0 before the piece)"
    if ! grep -a -q "Engine is initialized" "$O/launchtrim/$n-$i.log"; then bad="$bad$L"; c=1
      echo "    $n-$i: THE GAME DID NOT COME UP WITH LIST $L (no \"Engine is initialized\" in its log): no further launch with that list, and the whole-game thread is to be told"
    elif [ "${m0:-0}" -gt 0 ] && [ "$m1" -ge "$m0" ]; then bad="$bad$L"
      echo "    $n-$i: THE WORD WAS NOT TAKEN: every plugin is mounted all the same with list $L. No further launch with that list; if the other list fares the same, this engine reads no -DisablePlugins: the whole-game thread is to be told"; fi
    if [ $((f0 - f1)) -ge 800 ]; then stop="the launches with a word have taken $((f0 - f1)) MB of the disk"; c=1
      echo "    $n-$i: THE LAUNCHES WITH A WORD HAVE TAKEN $((f0 - f1)) MB OF THE DISK (shaders made anew into the cache store, most likely): no further launch with a word; the whole-game thread and the Mac update manager are to be told"; fi; done
  [ ${#told[@]} -gt 1 ] && python3 -I "$TRIM/trimread.py" "${told[@]}" | cut -c1-420 | head -90
  if [ -e "$O/launchtrim/$n-4.log" ] || [ -e "$O/launchtrim/$n-5.log" ]; then echo "    $n: TO LOOK AT: the three pictures of $n-4 and $n-7 (list B), or of $n-5 and $n-6 (list A) where B was left out, beside $n-1's and $n-8's (as built): the same"
  else echo "    $n: no judged launch flew with a list: no pictures to compare"; fi
  echo "    $n: a list that passes goes nowhere by this piece: the game's own launch line is the Mac update manager's, and Brian is asked first"; return $c; }
# (a launch with a word is watched as tc.Speed.AssetsAhead's are: stopped where it has not come up after so many seconds; a first launch with a list gets longer, it may work at shaders)
launchtrim_once() { local n="$1" cap="$2" lim="$3" c wp=""; [ -n "${4:-}" ] && { INITCAP="$cap" initcap "$n" & wp=$!; }
  fly "$D/tool/timed.sh" "$n" "$lim" take "-TheaterSteps=$O/launchtrim/ground-ahead.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar ${4:+"$4"}; c=$?
  [ -n "$wp" ] && { kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; }
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/launchtrim/"; cp "$D/shots/$n/steps.jsonl" "$O/launchtrim/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/launchtrim/$n.log" | clean | cut -c1-200 | head -8; echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the calm tour after a month's end (25 Dec): the eye's travel between the tour's stops and home, without and with tc.Speed.SteadyGlide. The months are ended
# "watched" (the step player lets the tour play), so the stops of the tour near him and the frames that lay the war at each are in a flight for the first time
calmtour() { local n="$1" w c=0 r b kind told=(); b="$(dirname "$0")/calmtour.py"; [ -e "$b" ] || b="$D/tool/calmtour.py"; mkdir -p "$O/months"
  [ -e "$b" ] || { echo "    $n: no calmtour.py beside this script or in the night's tools"; return 1; }
  for w in 0 1; do [ $w = 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$w: not begun, too late"; c=1; break; }
    gunzip -c "$MONTHS/ger-1943-09-late-war.json.gz" > "$O/months/ger-1943-09-late-war.json" || return 1; cp "$MONTHS/calm-tour.steps.txt" "$O/months/" || return 1
    fly "$D/tool/timed.sh" "$n-$w" 480 take "-TheaterSteps=$O/months/calm-tour.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.SteadyGlide=$w"; r=$?
    rm -f "$O/months/ger-1943-09-late-war.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n-$w.log" ] || { echo "    $n-$w: no log"; c=1; break; }; cp "$D/logs/$n-$w.log" "$O/months/"
    grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n-$w.log" | clean | cut -c1-200 | head -8
    kind="as it comes"; [ $w = 1 ] && kind="with tc.Speed.SteadyGlide"; told+=("$kind=$O/months/$n-$w.log"); echo "    $n-$w: heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  [ ${#told[@]} -gt 0 ] || return 1
  r=$(python3 -I "$b" "${told[@]}" | cut -c1-330); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: a launch told nothing of the tour: not marked, to be flown again"; c=1;; esac
  [ ${#told[@]} = 2 ] || c=1
  echo "    $n: nothing here is judged by eye (a still shows no glide). Whether the switch goes on is asked of Brian with these lines, by the speed thread"; return $c; }
# a land battle opened and left, five times: the wait from the click, the stops after the field, with and without the three switches that go at them
landopen() { local n="$1" b f way i=0 c=0 r told=() logs=() quick= bare=tc.Speed.StraightCloth=0,tc.Speed.BattleCard=0; has "tc.Speed.QuickField" Campaign/TheaterSpeed.cpp && quick=tc.Speed.StraightCloth=1,tc.Speed.BattleCard=0,tc.Speed.QuickField=15; b="$(dirname "$0")/landopen.py"; [ -e "$b" ] || b="$D/tool/landopen.py"; [ -e "$b" ] || b="$T/speed_night/landopen.py"; f="$(dirname "$0")/firstpiece.py"; [ -e "$f" ] || f="$D/tool/firstpiece.py"; mkdir -p "$O/landopen"
  for way in "$bare" tc.Speed.StraightCloth=1,tc.Speed.BattleCard=0 "tc.Speed.StraightCloth=1,tc.Speed.BattleCard=1$TELLSTILL" $quick "$bare"; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    fly "$D/tool/timed.sh" "$n-$i" 240 take -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none -TheaterLandEyesEvery=2 -TheaterLandEyes=3/8/1106/1018/3/922/1202/7/55 "-TheaterSet=$way"; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$n-$i.log" ] || return 1; cp "$D/logs/$n-$i.log" "$O/landopen/"; case "$way" in "$bare") told+=("$n-$i=without any");; *Card=1*) told+=("$n-$i=both, behind the card");; *QuickField=15) told+=("$n-$i=the field over the cores");; *) told+=("$n-$i=the cloth over the cores");; esac; logs+=("$O/landopen/$n-$i.log"); echo "    $n-$i: heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  python3 -I "$b" "$O/landopen" "${told[@]}" | cut -c1-230; [ -e "$f" ] && python3 -I "$f" "${logs[@]}" | cut -c1-260 >"$O/landopen/firstpiece.txt"; return $c; }
# every picture of the project made ready once, and a second launch that should find them all kept (-TheaterPicturesAhead)
pictures() { local n="$1" i c=0 r; for i in 1 2; do [ $i = 2 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-2: no time left, not flown"; break; }
    fly "$D/tool/timed.sh" "$n-$i" $([ $i = 1 ] && echo 900 || echo 400) plain -TheaterPicturesAhead; r=$?; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n-$i.log" ] || return 1
    grep -a "Pictures ahead: .* ready in " "$D/logs/$n-$i.log" | clean | cut -c1-260; echo "    $n-$i: the engine says it built $(grep -a -c "LogTexture: .*Building texture" "$D/logs/$n-$i.log")"
    [ $i = 1 ] && grep -a -E "Pictures ahead: .* took [0-9]+ ms" "$D/logs/$n-$i.log" | sed -E 's/.*Pictures ahead: //' | sort -t' ' -k3 -n -r | head -8 | sed 's/^/      /'; done; return $c; }
# a land battle in Brian's own window: run.sh's "plain" words in place of "take" (no window asked for, not unattended, his own options and war files, which run.sh
# checks are left as they were). The walk is pressed in code and the game quits itself when it is done ("the walk done ... the game quits"). The test window's
# flight of the same battle is the wired piece's, looked for among this night's logs, and set beside it by ownside.py
own() { local n="$1" c b t other f; b="$(dirname "$0")/ownside.py"; [ -e "$b" ] || b="$D/tool/ownside.py"; t="$(dirname "$0")/tidybill.py"; [ -e "$t" ] || t="$D/tool/tidybill.py"; mkdir -p "$O/own"
  fly "$D/tool/timed.sh" "$n" 660 plain -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterSet=tc.Speed.TidyBattle=1; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/own/"
  grep -a -E "LogTheater: (Display|Warning): Window: " "$O/own/$n.log" | clean | cut -c1-230 | head -3
  grep -a -q "Window: 1441 by 878" "$O/own/$n.log" && echo "    $n: THIS FLEW IN THE TEST WINDOW, not his own: run.sh's plain words did not give his window"
  other=""; for f in "$O/wired/speed-wired-nor.log" "$D/speed/wired/speed-wired-nor.log" "$D/logs/${NOW}speed-wired-nor.log" "$D/logs/speed-wired-nor.log"; do [ -e "$f" ] && { other="$f"; break; }; done
  if [ -e "$b" ]; then python3 -I "$b" "$O/own/$n.log" ${other:+"$other"} | cut -c1-240 | sed -n "1,44p"; [ -n "$other" ] || echo "    $n: no test-window flight of Normandy among this night's logs: set beside one in the speed thread"
  else echo "    $n: no ownside.py beside this script or in $D/tool: read in the speed thread"; fi
  if [ -e "$t" ]; then python3 -I "$t" "$O/own/$n.log" | cut -c1-240 | sed -n "1,16p"; else echo "    $n: no tidybill.py beside this script or in $D/tool: read in the speed thread"; fi
  echo "    $n: the picture's size changed $(grep -a -c 'Speed: the picture is drawn at' "$O/own/$n.log") times, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# tc.Speed.PictureSizes in his own window, where alone it acts: the film at Vinnitsa (film()'s launch with plain words), as built against the switch in turns, held
# three times for a still under each setting
ownfilm() { local n="$1" c; mkdir -p "$O/ownpairs"
  fly "$D/tool/timed.sh" "$n" 300 plain "-TheaterLandTicket=$T/land_fix/scenes/vinnitsa.json" -TheaterLandSide=none -TheaterSet=tc.Speed.TidyBattle=1 "-TheaterLookTime=base|sizes:tc.Speed.PictureSizes=1" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 -TheaterLookTimeHold=30,80,130 "-TheaterLookTimeStills=$O/ownpairs"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"
  grep -a -E "LogTheater: (Display|Warning): Window: " "$O/$n.log" | clean | cut -c1-230 | sed -n "2p"
  grep -a -q "Window: 1441 by 878" "$O/$n.log" && echo "    $n: THIS FLEW IN THE TEST WINDOW, where the switch does nothing: run.sh's plain words did not give his window"
  grep -a -E "Whole look timing: (THE WHOLE BATTLE|no such setting|[0-9]+ settings read|view [0-9]+ held)|names no console variable" "$O/$n.log" | clean | cut -c1-330 | head -12
  grep -a "dressed men a frame" "$O/$n.log" | clean | sed -E 's/.*near to far: ([0-9, ]+);.*/\1/' | awk -F', ' '{ if ($1 + $2 > m) m = $1 + $2; a += $1; b += $2; n++ } END { if (n) printf "    the dressed men at the two finer sizes: %.1f and %.1f a frame over %d lines, the most in one line %d%s\n", a / n, b / n, n, m, (m > 0 ? "" : ": NONE AT ALL, so the turns say nothing of the men") }'
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$O/$n.log") windows timed, $(grep -a -c 'the film cuts' "$O/$n.log") cuts of the film, $(ls "$O/ownpairs" 2>/dev/null | grep -c '^held-.*\.png$') stills of 6 in ownpairs, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# tc.Speed.StraightMesh: the opening made with it, then the holes settled with it and without it in turns, and with it on another core (tc.Speed.SettleAhead) and the battle's news shared over the cores (tc.Speed.NewsCores) where the game has those
straight() { local n=speed-straight-nor c b turns="base|old:tc.Speed.StraightMesh=0"; has "tc.Speed.SettleAhead" Campaign/TheaterSpeed.cpp && turns="$turns|ahead:tc.Speed.SettleAhead=1"; has "tc.Speed.NewsCores" Campaign/TheaterSpeed.cpp && turns="$turns|news:tc.Speed.NewsCores=1"; mkdir -p "$O/straightpairs"; b="$(dirname "$0")/settle.py"; [ -e "$b" ] || b="$D/tool/settle.py"
  fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterSet=tc.Speed.StraightMesh=1 "-TheaterLookTime=$turns" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=9 -TheaterLookTimeHold=125,305,330 "-TheaterLookTimeStills=$O/straightpairs"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"; grep -E "names no console variable|Whole look timing: (no such setting|view [0-9]+ held)" "$D/logs/$n.log" | clean | cut -c1-230
  if [ -e "$b" ]; then python3 -I "$b" "$O/$n.log" | cut -c1-300; else echo "    no settle.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: $(ls "$O/straightpairs" 2>/dev/null | grep -c '^held-.*-base\.png$') stills of 3 with the switch on, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# things wholly hidden behind others (the art thread's count of 25 Dec: 39 to 87 hundredths of Normandy's triangles): a land battle asks the chip no questions about
# what is hidden (r.AllowOcclusionQueries 0, set as the battle opens), so every copy inside the picture's edges is drawn. Normandy's live battle with the engine's
# own ways of leaving hidden copies out taking turns: each copy tested on the chip against last frame's depths ("hidden", a preview feature by the engine's own
# word; "both" with the queries' variable that an outside report names beside it), and the classic questions ("classic"). Three held views with a still under
# each setting: a copy left out wrongly shows there as a hole. A still cannot show copies popping in as the eye moves, so a gain here is a lead and no switch.
hidden() { local n=speed-hidden-nor c; mkdir -p "$O/hiddenpairs"
  fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" "-TheaterLookTime=base|hidden:r.InstanceCulling.OcclusionCull=1|both:r.InstanceCulling.OcclusionCull=1,r.InstanceCulling.OcclusionQueries=1|classic:r.AllowOcclusionQueries=1" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 -TheaterLookTimeHold=125,305,330 "-TheaterLookTimeStills=$O/hiddenpairs"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"; grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read|view [0-9]+ held)" "$D/logs/$n.log" | clean | cut -c1-230
  grep -E "Whole look timing: (THE WHOLE BATTLE|so far)" "$D/logs/$n.log" | clean | cut -c1-330 | tail -6
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$D/logs/$n.log") windows timed, $(ls "$O/hiddenpairs" 2>/dev/null | grep -c '^held-.*\.png$') stills of 12 in hiddenpairs, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# (25 Dec) what the whole-game thread's lean still models (tc.Speed.LeanStill, read as a model is made, so by name at the launch) leave of the Mac's memory under a land
# battle: speed-wired-nor's flight again with the switch on, the watcher beside it; memside.py sets the two flights' readings side by side. The table is put away under a
# battle, so nothing of it is in the picture, and the flight's stutters are counted as speed-wired-nor's are.
leanstill() { local n="$1" c b m other f; mkdir -p "$O/wired"
  b="$(dirname "$0")/wiredstorm.py"; [ -e "$b" ] || b="$D/tool/wiredstorm.py"; m="$(dirname "$0")/memside.py"; [ -e "$m" ] || m="$D/tool/memside.py"
  [ -e "$WATCHER" ] || { echo "    $n: no wiredwatch.py beside this script or in $D/tool: nothing would be noted, not flown"; return 1; }
  MEMWATCH=1 fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterSet=tc.Speed.LeanStill=1; c=$?; [ -e "$D/logs/$n.log" ] && cp "$D/logs/$n.log" "$O/wired/"
  [ -e "$O/wired/$n.log" ] || return 1
  echo "    $n: $(grep -a -c 'Speed: tc.Speed.LeanStill set to 1 (-TheaterSet)' "$O/wired/$n.log") line says the switch was set by name (1 is right; 0: the game did not take it and this flight is speed-wired-nor again)"
  if [ -e "$b" ] && [ -e "$O/wired/$n.tsv" ]; then python3 -I "$b" "$O/wired/$n.log" "$O/wired/$n.tsv" | cut -c1-330 | sed -n "1,12p"; else echo "    $n: no wiredstorm.py beside this script or in $D/tool, or no readings: read in the speed thread"; fi
  other=""; for f in "$O/wired/speed-wired-nor.tsv" "$D/speed/wired/speed-wired-nor.tsv"; do [ -e "$f" ] && { other="$f"; break; }; done
  if [ -e "$m" ] && [ -n "$other" ] && [ -e "$O/wired/$n.tsv" ]; then python3 -I "$m" "$other" "$O/wired/$n.tsv" | cut -c1-300 | sed -n "1,8p"
  else echo "    $n: no memside.py beside this script or in $D/tool, or no readings of speed-wired-nor from this night to set beside it: read in the speed thread"; fi
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# what a row's own effects cost where no part of them can be hidden by name and its variable cannot fairly be turned inside a launch: the filmed shell bursts (the land
# thread's row shellfilm; a burst's smoke outlasts any turn). Two launches of one live battle under the same placed eyes, no seed named, with the engine's bill running
# (price() reads this G; no ProfileGPU trees, no rhi.Metal.Sample settings): the row on from the start by its trial word, and off by it. Its name first, the live battle
# second, the eyes third, the trial word fourth, the pair's other launch fifth. Once both have flown gpupair.py reads them, battle second for battle second from 30 s on
shellpair() { local n="$1" live="$2" eye="$3" word="$4" other="$5" c b stills with without G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=8500)
  b="$(dirname "$0")/gpupair.py"; [ -e "$b" ] || b="$D/tool/gpupair.py"
  stills=$(echo "$eye" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }') # (a still half a second into each eye and every 24 s after)
  price "$n" "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterFxRoomLog "$word"; c=$?
  [ -e "$O/gpu/$n.log" ] || return 1; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -a -E "Land battle: placed eye [0-9]+ (from|done)|Battle effects: (fires .*, shell bursts |M_LandFilm is missing)" "$O/gpu/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -8
  if [ "$word" = -TheaterR2With=shellfilm ]; then with="$n"; without="$other"
    grep -a -q "shell bursts from theirs (M_LandFilm)" "$O/gpu/$n.log" || echo "    $n: THE FILMED BURSTS WERE NOT DRAWN (the log has no 'shell bursts from theirs (M_LandFilm)': M_LandFilm not built?): both launches of this pair are of bursts piece by piece"
  else with="$other"; without="$n"
    ! grep -a -q "shell bursts from theirs (M_LandFilm)" "$O/gpu/$n.log" || echo "    $n: THE FILMED BURSTS WERE DRAWN in the launch that should have none (-TheaterR2Without=shellfilm did not hold): both launches of this pair are of films"; fi
  if [ ! -e "$O/gpu/$other.csv" ] || [ ! -e "$O/gpu/$n.csv" ]; then echo "    $n: the pair is read once $other has flown too"
  elif [ -e "$b" ]; then python3 -I "$b" "$O/gpu/$without.csv" "$O/gpu/$without.log" "$O/gpu/$with.csv" "$O/gpu/$with.log" GPU/ Theater/ from=30 | cut -c1-200 | head -60
  else echo "    $n: no gpupair.py beside this script or in $D/tool: read in the speed thread"; fi
  echo "    $n: $(grep -a -c 'Battle effects room' "$O/gpu/$n.log") lines of the kit's own counts, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
SHELLSNOR="2/56/1050/1315/10/1050/1370/1/55,58/32/1050/1345/3/1050/1370/1/55"; SHELLSPRO="2/56/1690/1330/10/1690/1385/1/55,58/32/1690/1360/3/1690/1385/1/55"
TICKET="$T/land_fix/scenes/vinnitsa.json" # (the film's fight is the land thread's ticket of Vinnitsa in the built game's own tree)
# AN EYE'S SECONDS ARE THE BATTLE'S, both numbers, and at the battle's own pace one of them lasts two real ones (LandBattleState.h's Life; on the Mac on 24 December 5
# took 11.2 and 9 took 22.2, the stills' hitches in them); up to an eye the game runs at four times that. The windows of the turns, the time between two stills and a
# launch's limit are REAL seconds. Until 26 Dec the eyes here were counted as real seconds, and nine launches would have run into their limits
# a kind of part priced under ONE placed eye held long, or under several one after another with a comma between them (a row cannot be turned inside a launch; what it
# draws can be hidden): Vinnitsa's ticket with nobody at a side,
# its name first, the eye's numbers second, the kinds tc.Speed.ProbeHide takes third, then any words more; a still of the eye every 24 s (under whichever setting is laid
# then: with the marks and without), the windows inside the eye read by eyeturns.py beside this script; a log named in BESIDE (the other launch of the pair, the one with the row: read first) is read with it
eyeturns() { local n="$1" eye="$2" kinds="$3" c b stills; shift 3; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eye" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }') # (a still half a second into each eye and every 24 s after)
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=$kinds" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 "$@"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|the vehicles' marks (as real prints|are painted as before)|the buildings, walls and bridges in stone)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -10
  grep -E "Speed probe: " "$D/logs/$n.log" | clean | sed -E 's/ProbeHide "([^"+]*\+[^"+]*)\+[^"]*"/ProbeHide "\1+..."/' | cut -c1-200 | tail -2 # (a long list of kinds by its first two: what was hid stays inside the line)
  if [ -e "$b" ]; then python3 -I "$b" ${BESIDE:+"$BESIDE"} "$O/eyes/$n.log" | cut -c1-260 | head -30; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# what the far crowns cost (the land thread's row farcrowns; its and the Mac update manager's bar: at most 2 frames a second lost). Its name first, the live battle
# second, the eye third; the row on by its trial word whatever it is by then, and the land thread's live switch in turns (0: the trees' reach as without the row)
CROWNVAR="tc.Battle.FarCrowns"; CROWNFILE="Battle/LandBattle.cpp"; CROWNSNOR="2/120/1400/1130/70/1200/1380/2/55"; CROWNSPRO="2/120/1200/300/120/1200/820/2/55"; FARNOR="2/75/1400/1130/70/1200/1380/2/55"
crowns() { local n="$1" live="$2" eye="$3" c c2 b stills; shift 3; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eye" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns "-TheaterLookTime=base|near:$CROWNVAR=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2 "$@"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|[0-9]+ trees stand on past)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -8
  grep -q "trees stand on past" "$D/logs/$n.log" || echo "    $n: THE FAR CROWNS WERE NOT LAID (the log has no 'trees stand on past': the row's trial word did not hold): both settings are the same picture, no reading"
  c2=$(grep -c 'Land battle: the trees drawn to' "$D/logs/$n.log")
  if [ "$c2" -lt 2 ]; then echo "    $n: THE SWITCH $CROWNVAR ACTED $c2 TIMES (the log's 'Land battle: the trees drawn to'): both settings are the same picture, no reading"
  else echo "    $n: the switch acted $c2 times; its last two: $(grep 'Land battle: the trees drawn to' "$D/logs/$n.log" | tail -2 | clean | sed -E 's/^.*Land battle: //' | cut -c1-90 | tr '\n' ';')"; fi
  if [ -e "$b" ]; then python3 -I "$b" "$O/eyes/$n.log" | cut -c1-260 | head -12; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: the row's bar is at most 2 frames a second lost: read 'frames a second without it' and its 'give or take' in the line SO above (this script judges no row)"
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the far crowns where they weigh most (the graphics thread's count of 25 December: farmland with spruce woods has about twice Normandy's far crowns in a picture):
# Vinnitsa's ticket, nobody in command, the long view that was counted and then the count's film shot at man height. A function of its own, so that not a word of
# Normandy's launch changes on the eve of its night
CROWNSVIN="4/50/1400/1130/70/1200/1380/2/55,58/50/1530/1010/2.2/1480/1030/1.2/40"
crownsvin() { local n="$1" c c2 b stills; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$CROWNSVIN" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$CROWNSVIN" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns "-TheaterLookTime=base|near:$CROWNVAR=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|[0-9]+ trees stand on past)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -10
  grep -q "trees stand on past" "$D/logs/$n.log" || { echo "    $n: THE FAR CROWNS WERE NOT LAID (the log has no 'trees stand on past': the row's trial word did not hold): both settings are the same picture, no reading"; c=1; }
  c2=$(grep -c 'Land battle: the trees drawn to' "$D/logs/$n.log")
  if [ "$c2" -lt 2 ]; then echo "    $n: THE SWITCH $CROWNVAR ACTED $c2 TIMES (the log's 'Land battle: the trees drawn to'): both settings are the same picture, no reading"; c=1
  else echo "    $n: the switch acted $c2 times; its last two: $(grep 'Land battle: the trees drawn to' "$D/logs/$n.log" | tail -2 | clean | sed -E 's/^.*Land battle: //' | cut -c1-90 | tr '\n' ';')"; fi
  if [ -e "$b" ]; then python3 -I "$b" "$O/eyes/$n.log" | cut -c1-260 | head -16; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: the row's bar is at most 2 frames a second lost: read 'frames a second without it' and its 'give or take' in each eye's line SO above, beside speed-crowns-nor's (this script judges no row)"
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the far trees in leaves against the old solids and against none, inside one launch (the graphics thread's 576f442dc): its name, the eyes, then the battle's own
# words. A function of its own too: Saturday's flights keep every word of theirs
FARTREESVIN="4/80/1400/1130/70/1200/1380/2/55,88/80/1530/1010/2.2/1480/1030/1.2/40"
fartrees() { local n="$1" eyes="$2" c none old b stills; shift 2; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "$@" "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns -TheaterLandFarSolids "-TheaterLookTime=base|near:$CROWNVAR=0|solid:$CROWNVAR=2" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|[0-9]+ trees stand on past)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -10
  grep -q "trees stand on past" "$D/logs/$n.log" || { echo "    $n: THE FAR TREES WERE NOT LAID (the log has no 'trees stand on past'): all three are the same picture, no reading"; c=1; }
  none=$(grep -c "Land battle: the trees drawn to .*($CROWNVAR 0)" "$D/logs/$n.log"); old=$(grep -c "Land battle: the trees drawn to .*($CROWNVAR 2)" "$D/logs/$n.log")
  if [ "$none" -lt 2 ] || [ "$old" -lt 2 ]; then echo "    $n: THE SWITCH $CROWNVAR DID NOT ACT AS ASKED (no far trees $none times, the old solids $old): no reading of the one that is missing"; c=1
  else echo "    $n: turned to no far trees $none times and to the old solids $old times"; fi
  if [ -e "$b" ]; then python3 -I "$b" "--instead=solid:the old solid trees" "$O/eyes/$n.log" | cut -c1-260 | head -20; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: the row's bar is at most 2 frames a second lost: read 'frames a second without it' in each eye's line SO of \"near\" (this script judges no row)"
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the same where the game has no live switch: one launch of three (with, without, with again), two settings that change nothing in turns; its name first, the live
# battle second, the eye third, the row's trial word fourth, then the three launches' names in their order (eyetrio.py reads them once the last has flown)
fartrio() { local n="$1" live="$2" eye="$3" word="$4" one="$5" two="$6" three="$7" c b; b="$(dirname "$0")/eyetrio.py"; [ -e "$b" ] || b="$D/tool/eyetrio.py"; mkdir -p "$O/eyes"
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "$word" "-TheaterLookTime=base|same" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=2; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|[0-9]+ trees stand on past)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
  if [ "$word" = -TheaterR2With=farcrowns ]; then grep -q "trees stand on past" "$D/logs/$n.log" || echo "    $n: THE FAR CROWNS WERE NOT LAID in a launch that should have them (the log has no 'trees stand on past')"
  else ! grep -q "trees stand on past" "$D/logs/$n.log" || echo "    $n: THE FAR CROWNS WERE LAID in the launch that should have none (-TheaterR2Without=farcrowns did not hold)"; fi
  if [ ! -e "$O/eyes/$one.log" ] || [ ! -e "$O/eyes/$two.log" ] || [ ! -e "$O/eyes/$three.log" ]; then echo "    $n: the three are read once $one, $two and $three have all flown"
  elif [ -e "$b" ]; then python3 -I "$b" "$O/eyes/$one.log" "$O/eyes/$two.log" "$O/eyes/$three.log" | cut -c1-260 | head -16
  else echo "    $n: no eyetrio.py beside this script or in $D/tool: read in the speed thread"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the woods' shadows from the general's height (the graphics thread's row woodshade, db6309bf3), inside one launch: its name, the eyes (one that stands, two that ride
# sideways, two that come down and go up: the shadow map keeps what stands still, so a view that moves pays more than one held still), then the battle's own words.
# The eyes look where the cloud's count of both fields found the most trees past their own shadows from 200 m up: 1,700 to 2,300 in Vinnitsa's picture, 1,400 to 2,600
# in Normandy's. A window is measured for 4 s, not 2: the price looked for is small beside a fight's swing
WOODSVIN="4/76/1500/570/200/1500/800/2/50,83/30/1000/570/200/1500/800/2/50/2000/570/200,116/30/2000/570/200/1500/800/2/50/1000/570/200,149/30/1500/570/200/1500/800/2/50/1500/675/110,182/30/1500/675/110/1500/800/2/50/1500/570/200"
WOODSNOR="4/76/1837/1337/200/2000/1500/2/50,83/30/1483/1691/200/2000/1500/2/50/2191/983/200,116/30/2191/983/200/2000/1500/2/50/1483/1691/200,149/30/1837/1337/200/2000/1500/2/50/1912/1412/110,182/30/1912/1412/110/2000/1500/2/50/1837/1337/200"
woodshade() { local n="$1" eyes="$2" c b r stills; shift 2; b="$(dirname "$0")/woodshade.py"; [ -e "$b" ] || b="$D/tool/woodshade.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 660 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=woodshade "-TheaterLookTime=base|bare:tc.Battle.WoodShade=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=4; c=$?
  [ -e "$D/logs/$n.log" ] || { echo "    $n: the launch left no log"; return 1; }; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|rides|done)|[0-9]+ trees of [0-9]+ kinds throw)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -16
  if [ ! -e "$b" ] || [ ! -e "$(dirname "$b")/eyeturns.py" ] || [ ! -e "$(dirname "$b")/plainmen.py" ]; then echo "    $n: no woodshade.py with eyeturns.py and plainmen.py beside this script or in $D/tool: read the log in the speed thread"; return 1; fi
  r="$(python3 -I "$b" "$O/eyes/$n.log" | cut -c1-900 | head -20)"; echo "$r"; [ -n "$r" ] || { echo "    $n: woodshade.py said nothing: not marked"; c=1; }
  case "$r" in *"NO READING"*) c=1;; esac # (a launch that priced nothing is not marked as flown)
  case "$r" in *"== standing: NOT TOLD"*|*"== moving: NOT TOLD"*) echo "    $n: ONE HALF OF THE PRICE IS MISSING (it is asked standing and moving): not marked"; c=1;; esac
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# what a city's far blocks cost with their windows (the land thread's row cityfar, ON as a repair; the bar as the far crowns': at most 2 frames a second lost), on that
# thread's own ticket of Kharkov and from its own hill (its PICTURES-NEXT.md, 20b), held for 75 s. The row is laid with the field and has no live switch, so three launches
# as fartrio's: its name first, the row's trial word second, then the three launches' names in their order (eyetrio.py reads them once the last has flown)
CITYTICKET="$S/kharkov-city-july.json"; CITYEYE="2/75/1500/500/80/1500/1300/2/55"; CITYPARTSEYE="2/120/1500/500/80/1500/1300/2/55"; CITYKINDS="LandThing_City"
# (which city a piece flies, by its name's last word: kha is Kharkov in July, the middling city; war is the land thread's capital of 13,059 buildings from its
# south-west corner, 80 m up, looking along the avenue at 1203/962, flown BY NAME ONLY. Set for every city piece, so that one city's ticket never stays for the next.)
cityset() { case "$1" in
    war) CITYTICKET="$S/warsaw-capital-august.json"; CITYEYE="2/75/100/100/80/1203/962/2/55"; CITYPARTSEYE="2/120/100/100/80/1203/962/2/55";;
    *) CITYTICKET="$S/kharkov-city-july.json"; CITYEYE="2/75/1500/500/80/1500/1300/2/55"; CITYPARTSEYE="2/120/1500/500/80/1500/1300/2/55";;
  esac; }
CITYHELD="city blocks with windows from the hill is held back for this run"
citytrio() { local n="$1" word="$2" one="$3" two="$4" three="$5" c b; b="$(dirname "$0")/eyetrio.py"; [ -e "$b" ] || b="$D/tool/eyetrio.py"; mkdir -p "$O/eyes"
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYEYE" -TheaterLandEyesEvery=24 "$word" "-TheaterLookTime=base|same" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=2; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|the ground's things: )" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
  if [ "$word" = -TheaterR2With=cityfar ]; then ! grep -q "$CITYHELD" "$D/logs/$n.log" || echo "    $n: THE ROW cityfar WAS HELD BACK in a launch that should have it (the log says so)"
  else grep -q "$CITYHELD" "$D/logs/$n.log" || echo "    $n: THE ROW cityfar WAS NOT HELD BACK in the launch that should be without it (-TheaterR2Without=cityfar did not hold: no price)"; fi
  if [ ! -e "$O/eyes/$one.log" ] || [ ! -e "$O/eyes/$two.log" ] || [ ! -e "$O/eyes/$three.log" ]; then echo "    $n: the three are read once $one, $two and $three have all flown"
  elif [ -e "$b" ]; then python3 -I "$b" "$O/eyes/$one.log" "$O/eyes/$two.log" "$O/eyes/$three.log" | cut -c1-260 | head -16
    echo "    $n: the row's bar is at most 2 frames a second lost: read the row's price and the DRIFT in the lines above (this script judges no row)"
  else echo "    $n: no eyetrio.py beside this script or in $D/tool: read in the speed thread"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# what the city's buildings cost there at all, and what their shadows cost alone, inside ONE launch: the same hill for two minutes, the launch's own picture, then every
# part of the city's kit throwing no shadow (tc.Speed.ProbeNoShade), then hidden (tc.Speed.ProbeHide), in turns; eyeturns.py reads each against the base windows beside it
cityparts() { local n="$1" c b stills; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$CITYPARTSEYE" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYPARTSEYE" -TheaterLandEyesEvery=24 -TheaterR2With=cityfar "-TheaterLookTime=base|noshade:tc.Speed.ProbeNoShade=$CITYKINDS|hidden:tc.Speed.ProbeHide=$CITYKINDS" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|the ground's things: )" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
  grep -E 'Speed probe: .*ProbeNoShade "[^"]' "$D/logs/$n.log" | clean | cut -c1-200 | tail -1; grep -E 'Speed probe: tc.Speed.ProbeHide "[^"]' "$D/logs/$n.log" | clean | cut -c1-200 | tail -1
  grep -q 'Speed probe: .* hid [1-9]' "$D/logs/$n.log" || echo "    $n: THE PROBE HID NOTHING (no part's name begins with $CITYKINDS: not a city's field, or the kit's names changed): no reading"
  if [ -e "$b" ]; then python3 -I "$b" "$O/eyes/$n.log" | cut -c1-260 | head -14; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
MARKSEYE="172/72/1355/890/4/1383/900/2.2/45"; MARKS="LandRuts+LandTorn1_"
# (what wears M_LandWall with the row wallwork, by the start of its part's name: a tile's own buildings, LandHouse's nine kinds of house (LandField's Kinds), and of the east
# kit's models the one its paints call built, the rick. Parts hidden that wear another paint do no harm: both launches hide the same, and their difference is the surface's)
WALLSEYE="60/72/1375/1487/2.2/1375/1467/2/65,134/72/1470/1470/12/1431/1477/2/55"
WALLS="LandBuilt+LandThing_Farmhouse+LandThing_Barn+LandThing_Byre+LandThing_Church+LandThing_House+LandThing_Izba+LandThing_Khata+LandThing_Burnt+LandThing_Desert+LandThing_Haystack"
# what each new look costs by itself (Brian's sixteen of 25 December, six of which a picture's parts can tell): Vinnitsa once more with nobody at a side, three placed
# eyes of 40 battle seconds, each part hidden three or four times under each (the general's height over the river and the bridge; the standing corn; low on the bank by the bridge,
# where the tracks run), and what each look draws hidden in turns. Its name first, -TheaterR2With= or -TheaterR2Without= with the six second. The two launches hide the
# same parts, so what a part costs with its look less what it costs without is the look's own price (lookprice.py beside this script)
LOOKSEYE="4/40/1450/760/70/1450/1160/2/60,86/40/1772/737/3/1642/962/7/55,166/40/1355/890/4/1383/900/2.2/45"; LOOKSROWS="fieldrows,thickgrass,filmsky,riverwater,wallwork,trackprints"
LOOKSGRASS="LandThing_TallGrass+LandThing_Wheat+LandThing_Stalks+LandThing_Sward+LandThing_Tuft+LandThing_Flowers+LandThing_Poppies+LandThing_Fern+LandThing_Rosette+LandThing_Stubble+LandThing_Beet+LandThing_Clut"
LOOKSTURNS="base|ground:tc.Speed.ProbeHide=LandGround|grass:tc.Speed.ProbeHide=$LOOKSGRASS|sky:tc.Speed.ProbeHide=LandFilmSky+LandClouds+LandNearClouds|river:tc.Speed.ProbeHide=LandRiver+LandThing_Reed|walls:tc.Speed.ProbeHide=$WALLS|tracks:tc.Speed.ProbeHide=$MARKS"
looksturns() { local n="$1" rows="$2" c b first=""; b="$(dirname "$0")/lookprice.py"; [ -e "$b" ] || b="$D/tool/lookprice.py"; mkdir -p "$O/eyes"
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$LOOKSEYE" -TheaterLandEyesEvery=60 "$rows" "-TheaterLookTime=$LOOKSTURNS" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ (from|done)|M_Land(Fields|FieldTracks|Tracks|Grass|FilmSky|River|Wall) is missing" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-200 | head -12
  [ "$n" = speed-lookswith-vin ] || { [ -e "$O/eyes/speed-lookswith-vin.log" ] && first="$O/eyes/speed-lookswith-vin.log"; }
  if [ -e "$b" ]; then python3 -I "$b" ${first:+"$first"} "$O/eyes/$n.log" | cut -c1-260 | head -40; else echo "    $n: no lookprice.py beside this script or in $D/tool: read the log in the speed thread"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the thick grass where it weighs most (the graphics thread's count of 25 December: a low eye in Prokhorovka's standing corn sends 9.3 pictures of see-through-tested
# dots for the corn's cards alone): Prokhorovka's live battle with nobody in command under the count's two film shots at man height, in the quiet first two minutes,
# the grass and corn hidden in turns. Its name first, -TheaterR2With=thickgrass or -TheaterR2Without=thickgrass second; lookprice.py reads the pair as it reads the six
CORNEYES="4/34/1500/960/2.2/1500/1000/1.2/45,42/34/1530/1010/2.2/1480/1030/1.2/40"; CORNVIEWS="at man height in the corn, looking up the field|at man height in the corn, looking along it"
cornturns() { local n="$1" rows="$2" c b r first=""; b="$(dirname "$0")/lookprice.py"; [ -e "$b" ] || b="$D/tool/lookprice.py"; mkdir -p "$O/eyes"
  fly "$D/tool/timed.sh" "$n" 240 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$CORNEYES" -TheaterLandEyesEvery=30 "$rows" "-TheaterLookTime=base|grass:tc.Speed.ProbeHide=$LOOKSGRASS" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ (from|done)|M_LandGrass is missing" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-200 | head -8
  [ "$n" = speed-cornwith-pro ] || { [ -e "$O/eyes/speed-cornwith-pro.log" ] && first="$O/eyes/speed-cornwith-pro.log"; }
  if [ ! -e "$b" ]; then echo "    $n: no lookprice.py beside this script or in $D/tool: read the log in the speed thread"
  elif ! grep -q -- "--views=" "$b"; then echo "    $n: the lookprice.py at $b is an older one (no --views): take this script's own beside it"; c=1
  else r=$(python3 -I "$b" "--views=$CORNVIEWS" ${first:+"$first"} "$O/eyes/$n.log" | cut -c1-260 | head -24); echo "$r"
    case "$r" in *"NO READING"*|*"NOT TOLD"*|*"CUT SHORT"*|*"no such eye"*) echo "    $n: a launch that told nothing of the grass under an eye: not marked, to be flown again"; c=1;; esac; fi
  if [ "$n" = speed-cornwith-pro ]; then echo "    $n: this launch alone says what all the grass and corn cost there, the most the row can cost; its price is told after speed-cornbare-pro, which is to fly straight after it"
  else echo "    $n: these two eyes are the row's dearest place by the graphics thread's count (a low eye inside standing corn), not a battle's usual view: from the general's height the row sends nothing. A figure for the land thread and the Mac update manager beside the looks pair's (this script judges no row)"; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# what the far dressed men's plainer body saves the chip (the thread "Improve graphics while cutting waste": tc.Speed.PlainMen, 0 as it comes; 1 a plainer body is
# made as each set of men is first dressed, 0.63 of the points and 0.83 of the triangles of the farthest size, and worn by men under 26 of the window's lines tall;
# 2 made, worn by no one; live between 1 and 2). Its guess is 0.2 to 0.35 ms of the 1.32 ms all the men cost at Vinnitsa, which no pair of flights can tell. So ONE
# launch that begins with 2, under two placed eyes at the general's height, 70 m up, where every man is past the mark (the timed window's 878 lines: about 65 m off at
# the 50 degree lens), the switch turned to 1 and back, the launch's own picture between every two (1.5 s a window, settled 0.5 s: the men change bodies in the next
# frame): the same meshes made, the same men placed, only the body drawn differs. The eyes were set by both battles fought in the cloud (25 Dec), not flown: at
# Vinnitsa over the river looking at the middle of the defence (about 2,100 men in the view) and then from the west along its line (3,900 to 5,400); in Normandy
# behind the attack (1,600 to 1,900) and then behind the defence (about 1,650). Its name first, the eyes second, then the battle's own words
PLAINVIN="4/60/1450/760/70/1450/1160/2/60,126/60/700/1000/70/1500/1300/2/55"; PLAINNOR="6/66/1450/100/70/1450/800/2/55,140/66/1440/1750/70/1440/1150/2/55"
PLAINTURNS="base|worn:tc.Speed.PlainMen=1"
plainmen() { local n="$1" eyes="$2" c b r="" stills; shift 2; b="$(dirname "$0")/plainmen.py"; [ -e "$b" ] || b="$D/tool/plainmen.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 60) + 1 } END { print s + 0 }') # (a still half a second into each eye and every 60 s after)
  fly "$D/tool/timed.sh" "$n" 480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.PlainMen=2 "-TheaterLookTime=$PLAINTURNS" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|the far dressed men's plainer body)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -10
  if [ -e "$b" ]; then r="$(python3 -I "$b" "$O/eyes/$n.log" | cut -c1-360 | head -24)"; echo "$r"; else echo "    $n: no plainmen.py beside this script or in $D/tool: read the log in the speed thread"; fi
  case "$r" in *"NO READING"*) c=1;; esac # (a launch that priced nothing is not marked as flown)
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the hand-over itself, which only the Mac can show (asked by the land thread, 25 Dec 20:01Z: a man whose shading jumps as he takes or leaves the plainer body is
# noticed even at 13 lines): Normandy's live battle, seed 11, twice, once with the switch at 1 from the launch and once with 2 to hold it against, under ONE placed
# eye that RIDES straight in over kneeling, firing men, 3 m up, from 130 m to 35 m off the point looked at (twice to half the hand-over's 65 m in the timed window
# at this 50 degree lens), 95 m in 58 battle seconds, a still every second, half a battle second. The place was set by that battle fought in the cloud (25 Dec): from second 200 to 270 some 45
# attackers kneel and fire round 1245, 1025 among 400 lying and creeping, facing north; the eye comes at them from the north, 20 degrees off their front.
# No timing: the stills are the reading, still for still by their numbers (the same battle second in both launches). 232 stills in all, so it is not begun with
# under 1500 MB free on the disk
PLAINRIDE="208/58/1290/1147/3/1245/1025/1/50/1257/1058/3"
plainride() { local n="$1" way i r c=0 worn f; mkdir -p "$O/eyes"
  f=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}') # (232 stills: some 0.5 GB as they are written, by a guess of 2 MB a still, before jpg.sh makes them smaller)
  [ "${f:-9999}" -ge 1500 ] || { echo "    $n: not begun: $f MB free on the disk, and its 232 stills want room (1500 MB and more)"; return 1; }
  for way in worn=1 made=2; do i="$n-${way%=*}"; [ "$way" = made=2 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $i: not begun, too late"; c=1; break; }
    fly "$D/tool/timed.sh" "$i" 420 take -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none "-TheaterLandEyes=$PLAINRIDE" -TheaterLandEyesEvery=1 "-TheaterSet=tc.Speed.PlainMen=${way#*=}"; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$i.log" ] || return 1; cp "$D/logs/$i.log" "$O/eyes/"; "$D/tool/jpg.sh" "$i" 2>/dev/null
    grep -E "names no console variable|Land battle: (placed eye [0-9]+ (from|rides|done)|the far dressed men's plainer body)" "$D/logs/$i.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
    grep -q "Land battle: placed eye 00 rides to" "$D/logs/$i.log" || { echo "    $i: THE EYE DID NOT RIDE (no 'placed eye 00 rides to' in the log): its stills are of one place, no reading of the hand-over"; c=1; }
    worn="$(sed -n '/Land battle: placed eye 00 from/,$p' "$D/logs/$i.log" | grep -o 'of the farthest [0-9]* a frame in the plainer body' | sed -E 's/[^0-9]+([0-9]+).*/\1/' | tr '\n' ' ')"
    echo "    $i: of the farthest men, a frame in the plainer body, the game's own lines under the eye one after another (every 10 s): ${worn:-no such line}"
    [ "$way" = worn=1 ] && case " $worn" in *" "[1-9]*) ;; *) echo "    $i: NOBODY WORE THE PLAINER BODY under the ride (no body made, or the switch did not hold): its stills show today's men, no reading of the hand-over"; c=1;; esac
    echo "    $i: $(ls "$D/shots/$i" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the ride (116), heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  echo "    $n: TO LOOK AT, still for still by their numbers (ls | sort -V; the same battle second in both): shots/$n-worn against shots/$n-made. RIGHT: nobody can name the still in which a man changed. WRONG: a man's tone, his helmet's glint or his outline jumping from one still to the next where the other launch's does not, or a row of men changing together. The graphics thread's MAC-FLIGHTS.md part 7 has the rest; its and the land thread's to judge"; return $c; }
# what the grand land battle's two drawn looks cost the chip (the thread "Make land battles grand and epic": row farfront, the war on the skyline, one mesh
# "LandFarWar", and row battlesmoke, the smoke over a long fight, one mesh "LandBanks"; the speed thread's budget for both together is 0.4 ms in the
# general's view and 0.6 ms in the film's): Prokhorovka's live battle, seed 17, nobody in command, both rows on by their trial words whatever they are
# by then, under four placed eyes of 30 battle seconds, 60 real ones (the general's height behind the attack's middle, low as the film stands 350 m short of
# where the lines meet, then the same two again once smoke has gathered; each mesh has five turns under every eye), each mesh hidden in turns, and both, the
# launch's own picture between every two. The places are by that battle fought in the cloud with every rule the game ships (26 Dec, the land battle testers' kit
# on the joined line um/after-5): the lines meet from second 47 and it ends at 231. The reader warns if the Mac's fight is over under its eyes
GRANDEYES="50/30/1550/330/70/1550/1150/2/55,96/30/1520/800/2.5/1560/1250/2/38,150/30/1550/330/70/1550/1150/2/55,198/30/1520/800/2.5/1560/1250/2/38"
GRANDTURNS="base|far:tc.Speed.ProbeHide=LandFarWar|banks:tc.Speed.ProbeHide=LandBanks|both:tc.Speed.ProbeHide=LandFarWar+LandBanks"
# the same battle where the two looks cover most of the picture (the land thread's count, a 100 m grid and twelve headings, a 40 degree lens, taken again on 26 Dec
# in the battle with the game's own rules: over seconds 40 to 136 most at 1800, 1100 looking due north, 116 % of the picture, coat over coat, from 2.5 m up and
# 105 % from 70 m; over 136 to 232 at 1900, 1100, 114 and 103 %; the field's mean is 23 to 30 %): each place low and then high; the gaze is the count's
# own (the land thread, 25 Dec 19:53Z: the low eye looked 0.02 rad upward, the high one 0.12 rad down, the ground at both ends taken as level), so the
# point 400 m off is looked at 10 m over its ground from the low place and 22 m from the high one; the shares hold for that gaze only
GRANDWORST="50/30/1800/1100/2.5/1800/1500/10/40,96/30/1800/1100/70/1800/1500/22/40,150/30/1900/1100/2.5/1900/1500/10/40,198/30/1900/1100/70/1900/1500/22/40"
# the same battle where its fields burn (26 Dec; the same thread's row fieldfires: flames and smoke one mesh "LandFieldFires", the black ground "LandBurnt"). Which
# shell sets a field on fire goes by the battle's own seed AND by the fight's rules: with 17 and the rules the game ships fields catch at 1274, 1393 near second 30,
# at 1606, 621 near 45, at 1774, 1189 and 2050, 962 near 165 (the same fight without those rules, or with other dice, has them elsewhere: a place found in
# the film maker's pictures or in Tools/land_live's plain fight may show no fire here)
GRANDFIRES="60/34/1279/1418/9/1318/1395/3/50,108/34/1640/685/9/1640/640/3/50,156/32/1790/640/70/1640/640/2/55,196/32/2210/962/70/2060/962/2/55"
FIREALL="all:tc.Speed.ProbeHide=LandFarWar+LandBanks+LandFieldFires+LandBurnt" # (every second hidden turn: the budgets are for all of it together)
FIRETURNS="base|$FIREALL|fires:tc.Speed.ProbeHide=LandFieldFires|$FIREALL|burnt:tc.Speed.ProbeHide=LandBurnt"
# (its name first; then the eyes, the five where the armies meet if none are given, the reader's word for them, the rows turned on, the turns, and a still
# under an eye every so many seconds)
grandwar() { local n="$1" eyes="${2:-$GRANDEYES}" how="${3:-}" rows="${4:-farfront,battlesmoke}" turns="${5:-$GRANDTURNS}" every="${6:-60}" c b r=""; b="$(dirname "$0")/grandprice.py"; [ -e "$b" ] || b="$D/tool/grandprice.py"; mkdir -p "$O/eyes"
  fly "$D/tool/timed.sh" "$n" 480 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=$every "-TheaterR2With=$rows" "-TheaterLookTime=$turns" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=1; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ (from|done)|Land battle look: (M_LandVeil is missing|the war beyond the field|a field has caught fire)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -20
  if [ -e "$b" ]; then r="$(python3 -I "$b" ${how:+"$how"} "$O/eyes/$n.log" | cut -c1-480 | head -36)"; echo "$r"; else echo "    $n: no grandprice.py beside this script or in $D/tool: read the log in the speed thread"; fi
  case "$r" in *"NO READING"*) c=1;; esac # (a launch that priced nothing is not marked as flown)
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($(echo "$eyes" | tr ',' '\n' | awk -F/ -v e="$every" '{ s += int((2 * $2 - 0.5) / e) + 1 } END { print s + 0 }')), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# a campaign battle too big for the speed it is watched at (26 Dec; the land battle testers' find, borne out by the logs of 22 December: Tula, 28 units at x4, the
# rules 250 to 300 ms over each half battle second where 250 are there). The biggest fields hold 56: the ticket beside this script is Germany's October of 1941,
# seed 3, sixteen corps' worth at Bryansk, attacked by him with nobody at the keys (his staff leads), fought in the cloud in 220 to 365 ms a battle second on a
# machine about twice the Mac's speed at this. The placed eye at battle second 196 is only the way to x4: the game runs at four times the pace to within 6 s of
# the next eye, and quits after the last. Launch 1 as the game comes; if the Mac keeps up there is nothing to mend and the other two are not flown. Launch 2 with
# both cures (tc.Speed.EasePace, tc.Speed.WideStride), 3 with the first alone. whichcores.py notes beside each on which cores the rules work
FASTDIR="$(dirname "$0")/fast_battle"; [ -e "$FASTDIR/bryansk-1941-10.json" ] || FASTDIR="$T/speed_night/fast_battle"
FASTEYES="196/2/1500/300/60/1500/1000/2/55"
fastbattle() { local n="$1" b c=0 r i said=""; b="$(dirname "$0")/fastbattle.py"; [ -e "$b" ] || b="$D/tool/fastbattle.py"; [ -e "$b" ] || b="$T/speed_night/fastbattle.py"; mkdir -p "$O/fast"
  cp "$FASTDIR/bryansk-1941-10.json" "$O/fast/" || return 1 # (the game wants its whole path)
  for i in 1 2 3; do [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    case $i in 1) fastbattle_once "$n-1";; 2) fastbattle_once "$n-2" "-TheaterSet=tc.Speed.EasePace=1,tc.Speed.WideStride=1";; 3) fastbattle_once "$n-3" "-TheaterSet=tc.Speed.EasePace=1";; esac; r=$?; [ $r = 0 ] || c=$r
    if [ $i = 1 ]; then said="$(python3 -I "$b" "$O/fast/$n-1.log" | cut -c1-360)"; case "$said" in *"KEEPS UP"*) echo "$said"; return $c;; *"NO READING"*) echo "$said"; return 1;; esac; fi; done
  said="$(python3 -I "$b" "$O/fast/$n-1.log" "$O/fast/$n-2.log" "$O/fast/$n-3.log" | cut -c1-360)"; echo "$said"; case "$said" in *"NO READING"*) c=1;; esac; return $c; }
fastbattle_once() { local n="$1" c k kp=""; shift; k="$(dirname "$0")/whichcores.py"; [ -e "$k" ] || k="$D/tool/whichcores.py"; [ -e "$k" ] || k="$T/speed_night/whichcores.py"
  [ -e "$k" ] && { python3 -I "$k" watch "$D/logs/$n.log" "$O/fast/$n.cores.tsv" 400 $$ & kp=$!; }
  fly "$D/tool/timed.sh" "$n" 360 take "-TheaterLandTicket=$O/fast/bryansk-1941-10.json" -TheaterLandSide=att -TheaterLandNoDeploy -TheaterLandAfterBreak=end "-TheaterLandEyes=$FASTEYES" -TheaterLandEyesEvery=60 "$@"; c=$?
  [ -n "$kp" ] && { kill "$kp" 2>/dev/null; wait "$kp" 2>/dev/null; }
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/fast/"
  [ -e "$O/fast/$n.cores.tsv" ] && python3 -I "$k" table "$O/fast/$n.cores.tsv" "$O/fast/$n.log" | cut -c1-230
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
has() { grep -q "$1" "$P/Source/TheaterCommand/$2" 2>/dev/null; } # (whether the built game has it: asked of its own source, read only)
out() { echo "[$(date +%T)] $1: $2: left out, not marked"; }
# rice with its single blades only near the eye (26 Dec; the graphics thread's tc.Speed.BladesNear, built at the land thread's asking, 0 as it comes; 1 on: a patch
# of rice keeps its 32 thin blades only in the carpet's 16 m squares within 25 m of the eye and is its cards and one blade past them, 74 triangles for 384; 2 made
# and every patch held whole; live between 1 and 2, a launch begun with 0 stays 0). It saves the chip points and costs the draw thread up to 18 more draws a pass and
# the game thread 45 to 109 more places changed in the instanced meshes a metre the eye moves, so its price is taken standing AND riding. The land thread's rice
# ticket (Changsha in June) was fought in the cloud with nobody in command (26 Dec; it ends at second 263) and its 2.1 million patches of rice counted square by
# square with the game's own field: the eye stands 2 m up at 2232, 264 looking east along the rice (some 5,450 patches laid round it; 598 in the picture, 177 of
# them lean with 1), and rides from there 432 m east to 2664, 264 in 48 battle seconds, 96 real ones, a tank's 16 km an hour, with no square on the way without rice (594 patches in the
# picture at its middle, 602 at its end). ONE launch begun with 2, turned to 1 and back, the launch's own picture between every two (settled 2.5 s, in which the
# carpet lays the turned squares again and the game says its count; measured 3.5 s). Its name first, rice or corn, the eyes; the battle and its rows after
# The same switch thins the corn (wheat and rye; the graphics thread's second half of it, 26 Dec): the bundles past the carpet's shadowed squares, 25 m of the eye,
# keep one of their five blades, 34 triangles for 74. Those squares have meshes of their own already, so no draw and no change of mesh is added and it is priced
# standing only: Prokhorovka's live battle, seed 17, under the corn pair's own two eyes in its wheat (1500, 960 and 1530, 1010), held 44 battle seconds each. The turn takes the
# nine meshes out and puts them in again in one long frame, which falls in the 2.5 s before each window
BLADESEYES="20/48/2232/264/2/2950/264/1.2/60,72/48/2232/264/2/2950/264/1.2/60/2664/264/2"; BLADESLOOK="20/12/2232/264/2/2950/264/1.2/60,40/24/2232/264/2/2950/264/1.2/60/2340/264/2"
BLADESTICKET="china-june.json"; BLADESROWS="-TheaterR2With=rice,thickgrass"
CORNNEAREYES="4/44/1500/960/2.2/1500/1000/1.2/45,52/44/1530/1010/2.2/1480/1030/1.2/40"; CORNLOOK="4/12/1500/930/2.2/1500/1200/1.2/45,24/24/1500/930/2.2/1500/1200/1.2/45/1500/1038/2.2"
bladesnear() { local n="$1" plant="$2" eyes="$3" c b r="" stills; shift 3; b="$(dirname "$0")/bladesnear.py"; [ -e "$b" ] || b="$D/tool/bladesnear.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterSet=tc.Speed.BladesNear=2 "-TheaterLookTime=base|lean:tc.Speed.BladesNear=1" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=$([ "$plant" = rice ] && echo 3.5 || echo 2); c=$?
  [ -e "$D/logs/$n.log" ] || { echo "    $n: the launch left no log"; return 1; }; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|rides|done)|the ground's look)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | sed -E "s/the ground's look: ([^(]*)\(.*(month [0-9]+); snow lying [0-9.]+\)/the ground's look: \1(\2)/" | cut -c1-200 | head -9
  grep "Land battle: single blades only near the eye (tc.Speed.BladesNear [0-9])\(: [0-9]* kinds\|, the corn: [0-9]* unshadowed\)" "$D/logs/$n.log" | clean | cut -c1-230 | tail -2
  if [ ! -e "$b" ] || [ ! -e "$(dirname "$b")/eyeturns.py" ] || [ ! -e "$(dirname "$b")/plainmen.py" ]; then echo "    $n: no bladesnear.py with eyeturns.py and plainmen.py beside this script or in $D/tool: read the log in the speed thread"; return 1; fi
  r="$(python3 -I "$b" "$O/eyes/$n.log" | cut -c1-420 | head -24)"; echo "$r"; [ -n "$r" ] || { echo "    $n: bladesnear.py said nothing: not marked"; c=1; }
  case "$r" in *"NO READING"*) c=1;; esac # (a launch that priced nothing is not marked as flown)
  case "$r" in *"== standing: NOT TOLD"*|*"== riding: NOT TOLD"*) echo "    $n: ONE HALF OF THE PRICE IS MISSING (rice is asked standing and riding: its cost is in the squares that change as the eye moves): not marked"; c=1;; esac
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(grep -c "$([ "$plant" = rice ] && echo 'single blades only near the eye turned from' || echo 'unshadowed meshes given their')" "$D/logs/$n.log") turns of the switch in the game, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills, under whichever value was laid then), heat at the end $("$TC/heat/heat" 2>/dev/null); whether 1 becomes what it comes with is the land thread's and the speed thread's to say, with the pictures of speed-bladeslook-cha (rice) and speed-cornlook-pro (wheat): one switch thins both"; return $c; }
# the same rice to look at, which only the Mac can show whole (it smooths the picture over time and the blades sway: the cloud's painter does neither): the ticket
# twice, the switch at 1 from the launch and at 2 to hold it against, the same eye standing 12 battle seconds (shimmer) and then riding the first 108 m of the way in 24
# (a square changing as the eye comes on), a still every second, half a battle second, and no timing: the stills are the reading, still for still by their numbers (the same battle
# second in both launches). Its 144 stills want room, so it is not begun with under 1000 MB free on the disk. Its name first, rice or corn, the eyes, the battle
# after. The corn's eye rides 108 m north through the same wheat, where a square is meant to turn whole at 21 m, as its shadow appears there today
bladeslook() { local n="$1" plant="$2" eyes="$3" way i r c=0 f stills lean said count; shift 3; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 1) + 1 } END { print s + 0 }')
  f=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}') # (some 0.3 GB as they are written, by a guess of 2 MB a still, before jpg.sh makes them smaller)
  [ "${f:-9999}" -ge 1000 ] || { echo "    $n: not begun: $f MB free on the disk, and its $((2 * stills)) stills want room (1000 MB and more)"; return 1; }
  if [ "$plant" = rice ]; then said=': [1-9][0-9]* kinds'; count='patches laid whole and [0-9]* lean'; else said=', the corn: [1-9][0-9]* unshadowed meshes'; count='and [0-9]* in the unshadowed (lean)'; fi
  for way in lean=1 whole=2; do i="$n-${way%=*}"; [ "$way" = whole=2 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $i: not begun, too late"; c=1; break; }
    fly "$D/tool/timed.sh" "$i" 300 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=1 "-TheaterSet=tc.Speed.BladesNear=${way#*=}"; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$i.log" ] || { echo "    $i: the launch left no log"; return 1; }; cp "$D/logs/$i.log" "$O/eyes/"; "$D/tool/jpg.sh" "$i" 2>/dev/null
    grep -E "names no console variable|Land battle: (placed eye [0-9]+ (from|rides|done)|single blades only near the eye \(tc.Speed.BladesNear [0-9]\)(: [0-9]+ kinds|, the corn: [0-9]+ unshadowed))" "$D/logs/$i.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -8
    grep -q "Land battle: placed eye 01 done" "$D/logs/$i.log" || { echo "    $i: THE RIDE WAS CUT SHORT (no 'placed eye 01 done' in the log: the fight ended under it, or the launch did): its last stills are missing"; c=1; }
    grep -q "Land battle: placed eye 01 rides to" "$D/logs/$i.log" || { echo "    $i: THE EYE DID NOT RIDE (no 'placed eye 01 rides to' in the log): its stills are of one place, no reading of a square that changes"; c=1; }
    grep -q "single blades only near the eye (tc.Speed.BladesNear ${way#*=})$said" "$D/logs/$i.log" || { echo "    $i: NO $(echo "$plant" | tr a-z A-Z) WITH SINGLE BLADES AT ${way#*=} IN THIS LAUNCH (a game without the switch, a field without it, or the value was not taken): no reading of the change"; c=1; }
    lean="$(grep -o "$count" "$D/logs/$i.log" | grep -o '[0-9][0-9]*' | sort -n | tail -1)"; lean="${lean:-0}"
    echo "    $i: at the most $lean $([ "$plant" = rice ] && echo patches || echo bundles) laid lean, by the game's own count every 30 s"
    if [ "$way" = lean=1 ]; then [ "${lean:-0}" -gt 0 ] || { echo "    $i: NOTHING WAS EVER LAID LEAN: both launches draw the same $plant, no reading of the change"; c=1; }
    else [ "${lean:-0}" = 0 ] || { echo "    $i: THE $plant WAS LAID LEAN IN THE LAUNCH THAT SHOULD HOLD IT WHOLE: nothing to hold the other against"; c=1; }; fi
    echo "    $i: $(ls "$D/shots/$i" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  echo "    $n: TO LOOK AT, still for still by their numbers (ls | sort -V; the same battle second in both): shots/$n-lean against shots/$n-whole. Eye 00 stands, eye 01 rides. RIGHT: the same field, and nobody can name the still in which a square of $plant changed. WRONG: a line or a change of texture across the $plant some 25 to 30 m out; $plant that is flatter, thinner or more like paper past it; a 16 m square that changes from one still to the next as the eye comes on; shimmer in the far $plant of the standing eye that -whole has not. $([ "$plant" = rice ] && echo "Look first at the top edge of a plot against the water or a bund, 25 to 40 m out: with 1 a few single tips over that edge are missing." || echo "Its squares turn whole at 21 m, where their shadows appear today; the differences the cloud found were single dots 25 to 70 m out.") The graphics thread's and the land thread's to judge; a difference that is seen is a new look, and Brian is asked with pictures first"; return $c; }
# falling rain and snow that hold only the drops that show (26 Dec; the graphics thread's cut of the drops' meshes at the land thread's asking, no switch:
# -TheaterLandFallWhole makes every layer whole again, 66,231 drops of rain for the 29,867 a strength of 0.45 can show, 90,938 flakes for the 31,917 of 0.35). The
# drops that show are the same either way; what goes is the arithmetic of up to 236,000 points a frame nobody sees, perhaps a few hundredths of a millisecond, and
# two launches differ by the Mac's heat by far more. So the pair is flown as two launches in each of which the WHOLE FALL is hidden in turns (tc.Speed.ProbeHide
# takes the layers by their own names, WeatherFall_) under one placed eye held 76 battle seconds, and the saving is the whole fall's cost less the cut fall's, each from its own
# launch. -TheaterLandFall sets what falls whatever the day. Its name first, the ticket, what falls and how hard, the eye. The stills (every 15 s, about half of
# them in a turn that hides the fall) only show that drops fall in both: the same streaks in the same places want a held clock, the graphics thread's own stills
FALLRAINEYE="20/76/1375/1487/2.2/1375/1467/2/65"; FALLSNOWEYE="20/76/1760/1000/3/1760/1200/2/55"
fallturns() { local n="$1" ticket="$2" fall="$3" eye="$4" way i r c=0 b stills word flown=0; b="$(dirname "$0")/fallpair.py"; [ -e "$b" ] || b="$D/tool/fallpair.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eye" | awk -F/ '{ print int((2 * $2 - 0.5) / 15) + 1 }')
  for way in cut whole; do i="$n-$way"; word=""; [ "$way" = whole ] && word=-TheaterLandFallWhole; [ "$way" = whole ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $i: not begun, too late"; c=1; break; }
    fly "$D/tool/timed.sh" "$i" 420 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=15 "-TheaterLandFall=$fall" "-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=WeatherFall_" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=2 ${word:+"$word"}; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$i.log" ] || { echo "    $i: the launch left no log"; break; }; cp "$D/logs/$i.log" "$O/eyes/"; flown=$((flown + 1)); "$D/tool/jpg.sh" "$i" 2>/dev/null
    grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|rain and snow seen falling)" "$D/logs/$i.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-200 | head -5
    echo "    $i: $(grep -o 'the meshes hold [0-9]* of [0-9]* drops ([^)]*)' "$D/logs/$i.log" | tail -1 | grep . || echo 'no line of the meshes and their drops in the log')"
    grep -E "Speed probe: " "$D/logs/$i.log" | clean | cut -c1-200 | tail -1
    echo "    $i: $(grep -c 'Whole look timing: window' "$D/logs/$i.log") windows timed in the whole run, $(ls "$D/shots/$i" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  if [ ! -e "$b" ] || [ ! -e "$(dirname "$b")/eyeturns.py" ] || [ ! -e "$(dirname "$b")/plainmen.py" ]; then echo "    $n: no fallpair.py with eyeturns.py and plainmen.py beside this script or in $D/tool: read the logs in the speed thread"; return 1; fi
  if [ "$flown" != 2 ]; then [ "$flown" = 0 ] || python3 -I "$b" "$O/eyes/$n-cut.log" | cut -c1-420 | head -8; echo "    $n: $flown of the two launches flown, and the saving is the difference between them: not marked"; return 1; fi
  r="$(python3 -I "$b" "$O/eyes/$n-cut.log" "$O/eyes/$n-whole.log" | cut -c1-420 | head -14)"; echo "$r"
  case "$r" in *"== SO the cut saves"*) ;; *) echo "    $n: no saving told by this pair: not marked, to be flown again once the cause is known"; c=1;; esac
  return $c; }
# what a look costs that the ground's own paint draws (25 Dec; the land thread's row snowmud, snow torn into mud by tanks and boots). No part is added for it, so
# tc.Speed.ProbeHide has nothing to hide: tc.Speed.ProbePaint turns the paint's number that asks for it (the fields' FieldHow begins with 1.25 in place of snow's 1),
# in turns with the launch's own picture under two placed eyes: the general's height over the open ground east of the wood, then 3 m up over the same ground,
# looking north. Its name first, the ticket second; further words after. What the turns cannot hold (work the chip's program does whatever the number says, and
# what the row lays into the fields' map as the battle opens) the launch without the row is flown for, the two set side by side by BESIDE.
SNOWEYES="20/40/1760/860/70/1780/1230/2/55,100/40/1760/1000/3/1760/1200/2/55"; SNOWWORD="FieldHow.x:1@1.25"
paintturns() { local n="$1" ticket="$2" c b stills r; shift 2; b="$(dirname "$0")/paintturns.py"; [ -e "$b" ] || b="$D/tool/paintturns.py"; mkdir -p "$O/eyes"
  stills=$(echo "$SNOWEYES" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 24) + 1 } END { print s + 0 }')
  fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$SNOWEYES" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|plain:tc.Speed.ProbePaint=$SNOWWORD" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 "$@"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: (placed eye [0-9]+ (from|done)|the ground's look)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | sed -E "s/the ground's look: ([^(]*)\(.*(month [0-9]+; snow lying [0-9.]+)\)/the ground's look: \1(\2)/" | cut -c1-200 | head -8
  if [ ! -e "$b" ] || [ ! -e "$(dirname "$b")/eyeturns.py" ]; then echo "    $n: no paintturns.py with eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; return 1; fi
  r=$(python3 -I "$b" ${BESIDE:+"$BESIDE"} "$O/eyes/$n.log" | cut -c1-300 | head -40); echo "$r"
  if [ -n "${SNOWBARE:-}" ]; then case "$r" in *"$n.log"*"== SO the look's paint work"*) echo "    $n: THE ROW WAS LAID in the launch that should have none (-TheaterR2Without=snowmud did not hold): no launch without it, not marked"; c=1;; esac
  else case "$r" in *"== SO the look's paint work"*) ;; *) echo "    $n: no price of the row from this launch: not marked, to be flown again once the cause is known"; c=1;; esac; fi
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null); whether the row stays is the land thread's and the update manager's to say (this script judges no row)"; return $c; }
# what the campaign map sends that nobody can see (26 Dec, asked by the graphics thread): Rivers, Borders, Railways, Works, Buildings and their copies over the seam are
# one model each for the whole chart, so each is sent whole wherever the eye is, by the Mac's census some 1.9 of the 2.3 to 2.8 million triangles on screen. One view
# is held still by the photographer's timing rounds and the five are hidden in turns (tc.Speed.ProbeHide), once as the map is played and once at the window's full size:
# as played the map holds its 60 frames with the chip near 14 ms, and a chip with time to spare may run slower and hide a saving. Two launches. The sea: the
# middle of the North Sea, low; by the chart's own outline no land stands in that picture from a window of 1.55 to 1 up (timed.sh's is 1.64), so all the five cost there is
# waste, and time-base and time-hidden must be ONE picture. Germany at the campaign's own opening height: waste and picture together. Its name first, the view after
MAPFIVE="Rivers+Borders+Railways+Works+Buildings+OverSeam"
# In a game with the graphics thread's tc.Speed.MapRuns (26 Dec, 0 as it comes: only the stretches in the picture are sent) the launch is
# begun with 2, all made ready and sent whole as today, and two settings more turn it to 1: what it gives stands beside what it could give, in one launch
mapmesh() { local n="$1" look="$2" c b r runs="" more="" rounds=8; b="$(dirname "$0")/mapturns.py"; [ -e "$b" ] || b="$D/tool/mapturns.py"; [ -e "$b" ] || b="$T/speed_night/mapturns.py"; mkdir -p "$O/map"
  if has "tc.Speed.MapRuns" Campaign/TheaterStillMesh.cpp; then runs="-TheaterSet=tc.Speed.MapRuns=2"; more="|runs:tc.Speed.MapRuns=1|bigruns:size=100,tc.Speed.MapRuns=1"; rounds=6; fi
  fly "$D/tool/timed.sh" "$n" 420 take -TheaterWorld -TheaterFar -TheaterR2RowsAsShipped -TheaterScreenSize=medium -TheaterGrand=GER,0 "-TheaterLook=$look" -TheaterTimeRounds=$rounds $runs \
    "-TheaterTime=base|hidden:tc.Speed.ProbeHide=$MAPFIVE|big:size=100|bighidden:size=100,tc.Speed.ProbeHide=$MAPFIVE$more"; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/map/"
  grep -a -E "Timing: (no such setting|[0-9]+ settings)" "$O/map/$n.log" | clean | cut -c1-160 | head -4
  if [ -e "$b" ]; then r=$(python3 -I "$b" "$O/map/$n.log" | cut -c1-330); echo "$r"; else echo "    $n: no mapturns.py beside this script or in $D/tool: read the log in the speed thread"; return 1; fi
  case "$r" in *"NO READING"*) echo "    $n: no price from this launch: not marked, to be flown again once the cause is known"; c=1;; esac
  echo "    $n: to look at: shots/$n/time-base beside time-hidden$(case "$n" in *-sea) echo ": over the open sea they must be one picture, else the view shows some of the five and the figure is not all waste";; esac); heat at the end $("$TC/heat/heat" 2>/dev/null)"
  [ -z "$runs" ] || echo "    $n: to look at: time-base beside time-runs: one picture to the dot, clouds and sea aside, and nothing missing at an edge"; return $c; }
# where the chip's time goes on the campaign map, PASS BY PASS (26 Dec, asked by the graphics thread). By its fit of the Mac's logs of 22 and 24 December some 14 ms of the
# chip's frame on the map are explained by no piece on it: they are the picture itself, and nobody has their bill, for the engine's bill was flown in battles only. ONE
# launch holds one view still (-TheaterTime, the photographer's turns: settled 2 s, timed 4 s) with the bill running, the launch's own picture between every two of: the sea
# hidden (the world's, the fine sheets'), the land hidden, the models hidden (the country-wide five, armies and fleets), and the map at its window's full size. The passes
# with nothing hidden are the bill; what a hidden kind takes out of a pass is its share of it (what stood behind it is then painted instead, so a share is told a little
# low). gputurns.py --bill reads both. "Sea" is also the start of Seats and Searchlights, small things. THE END is speed-tornbill's: the engine writes its table once its
# 10,000 frames are reached, some four rounds, and tornstop then stops the launch. Its name first, the view, more words after
MAPBILLTURNS="base|nosea:tc.Speed.ProbeHide=WorldSea+Sea+SheetSea|base|noland:tc.Speed.ProbeHide=Terrain+LandTile|base|nomodels:tc.Speed.ProbeHide=$MAPFIVE+Body+Hull|base|big:size=100"
# (26 Dec) the land's leaner paint (tc.Speed.PlainLand, read for every picture) takes its turns first, so that a table that ends within a round has them. The launch
# begins with it at 1, for then the new paints are read while the map loads and no window is spoiled by their first reading; every other turn says 0 by name, so that
# the bill and all shares are of today's paint
landturns() { local all="tc.Speed.PlainLand=0"; echo "base:$all|plain:tc.Speed.PlainLand=1|base:$all|bigplain:size=100,tc.Speed.PlainLand=1|$(echo "$MAPBILLTURNS" | tr '|' '\n' | sed -e "/:/s/\$/,$all/" -e "/:/!s/\$/:$all/" | paste -s -d '|' -)"; }
mapbill() { local n="$1" look="$2" c b s r="" l="" wp frames=10000 cap="${TORNCAP:-480}" turns="$MAPBILLTURNS" land=() beside=() G; shift 2; mkdir -p "$O/gpu"
  if [ "$n" != speed-mapbill-oldsea ] && has "tc.Speed.PlainLand" Campaign/TheaterSpeed.cpp; then turns="$(landturns)"; land=(-TheaterSet=tc.Speed.PlainLand=1); frames=15000; cap="${TORNCAP:-600}"; fi
  G=(-csvGpuStats "$DEBUGASK" -csvCompression=0 -csvCaptureFrames=$frames "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1,r.ProfileGPU.ShowUI=0")
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"; s="$(dirname "$0")/plainland.py"; [ -e "$s" ] || s="$D/tool/plainland.py"
  TORNCAP="$cap" tornstop "$n" & wp=$!
  price "$n" ${land[@]+"${land[@]}"} -TheaterWorld -TheaterFar -TheaterR2RowsAsShipped -TheaterScreenSize=medium -TheaterGrand=GER,0 "-TheaterLook=$look" -TheaterTimeRounds=8 "-TheaterTime=$turns" "$@"; c=$?
  kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; rm -f "$O/gpu/$n.log-began"
  [ -e "$O/gpu/$n.log" ] || return 1; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -a -E "Timing: (no such setting|[0-9]+ settings)|The campaign map's sea: " "$O/gpu/$n.log" | clean | cut -c1-160 | sort -u | head -5
  grep -a -o 'Speed probe: tc.Speed.ProbeHide "[^"]*" hid [0-9]* parts' "$O/gpu/$n.log" | sort -u | cut -c1-200 | head -8
  if [ "$n" = speed-mapbill-oldsea ]; then
    if [ -e "$O/gpu/speed-mapbill-top.csv" ] && [ -e "$O/gpu/speed-mapbill-top.log" ]; then beside=(--beside "$O/gpu/speed-mapbill-top.csv" "$O/gpu/speed-mapbill-top.log"); else echo "    $n: speed-mapbill-top has not flown in this night: the bill stands alone"; fi
    ! grep -a -q "The campaign map's sea: dark water" "$O/gpu/$n.log" || { echo "    $n: THE NEW SEA WAS DRAWN in the launch that should have the old one (-TheaterR2Without=truesea did not hold)"; c=1; }; fi
  if [ -e "$b" ] && [ -e "$O/gpu/$n.csv" ]; then r="$(python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ --bill ${beside[@]+"${beside[@]}"} | cut -c1-150 | head -130)"; echo "$r"; else echo "    $n: no gputurns.py beside this script or in the night's tools, or no table (its frames were not reached): no bill"; fi
  case "$r" in *"== THE BILL of the base windows"*"== nosea: "*) ;; *) echo "    $n: no bill of the map from this launch: not marked, to be flown again once the cause is known"; c=1;; esac
  if [ ${#land[@]} != 0 ]; then
    if [ -e "$b" ] && [ -e "$s" ] && [ -e "$(dirname "$s")/airsky.py" ] && [ -e "$O/gpu/$n.csv" ]; then python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ -v > "$O/gpu/$n.turns.txt" 2>&1; l="$(python3 -I "$s" "$O/gpu/$n.log" "$O/gpu/$n.turns.txt" | cut -c1-400 | head -20)"; echo "$l"
    else echo "    $n: no plainland.py or airsky.py beside this script or in the night's tools, or no table: the land's leaner paint is not read"; fi
    case "$l" in *"NO READING"*|"") c=1;; esac # (the land's paint is what the flight stands early in the night for: not marked without it)
    echo "    $n: to look at: shots/$n/time-base beside time-plain, time-big beside time-bigplain: one picture but for sea, clouds and what moves"; fi
  [ ${#beside[@]} = 0 ] || echo "    $n: the column beside is the new sea's launch; the two launches differ by the Mac's heat too: a pass that has nothing to do with the sea (the upscaler) says by how much"
  debugpass "$n"
  echo "    $n: $(grep -a -c 'Timing: round' "$O/gpu/$n.log") windows timed, heat at the end $("$TC/heat/heat" 2>/dev/null). The bill slows the game: its frames a second and its whole frame are no reading of the map"; return $c; }
# what the ground torn up by shells and tracks costs the chip, PASS BY PASS, late in a fight (26 Dec; the bill the graphics thread asked for beside its far holes). The
# only figure so far is of all torn ground at once with the felled trees and the ground's dug parts, at Vinnitsa on 24 December (three windows: the shadow pages 0.7 ms,
# the base pass 0.6, the depth pass before it 0.25, with 1,200 to 1,600 parts hidden). Here ONE launch with the engine's bill running, under one placed eye that stands
# still from battle second 204 or 201 on, 70 m up over the most torn ground (speed-farholes' first eye, set by the shells of the battle fought in the cloud; Prokhorovka's is over at 231 there, so most of its turns are of the field at rest): the shell
# holes hidden in turns (LandTorn0 settled, LandCraters still soft), the vehicles' marks hidden (LandTorn1, LandRuts), the holes drawn but throwing no shadow, and, in a
# game with the graphics thread's tc.Speed.FarHolesBare, that switch at 1 against 2. Each settled 1.2 s, timed 1.5 s, the launch's own picture between every two.
# THE END: the battle's clock stands still 8 s after the fight is over, so the eye (given twice, 180 s being the most one takes) never ends and the last windows are of
# a field at rest with every hole in it; the engine writes its table only once its frames are reached, so the launch is stopped by its .stop file, the way run.sh stops
# a flight as planned, when the table is whole (a launch timed.sh flies again is watched again), or after 480 s without one. Its name first, the eye, the battle after
TORNPRO="204/180/1700/900/70/1700/1300/2/55,384/180/1700/900/70/1700/1300/2/55"; TORNNOR="201/180/1150/800/70/1250/1300/2/60,381/180/1150/800/70/1250/1300/2/60"
TORNTURNS="-TheaterLookTime=base|noholes:tc.Speed.ProbeHide=LandTorn0+LandCraters|nomarks:tc.Speed.ProbeHide=LandTorn1+LandRuts|holeshade:tc.Speed.ProbeNoShade=LandTorn0+LandCraters"
tornstop() { local n="$1" f t was=""; while kill -0 $$ 2>/dev/null; do
    while [ ! -e "$D/logs/$n.log" ]; do kill -0 $$ 2>/dev/null || return; sleep "${TORNPOLL:-2}"; done; touch "$O/gpu/$n.log-began"; t=$(date +%s)
    while [ -e "$D/logs/$n.log" ]; do kill -0 $$ 2>/dev/null || return
      f=$(find "$P/Saved/Profiling/CSV" "$HOME/Library/Application Support/Epic/UnrealEngine/5.8/Saved/Profiling/CSV" -name "Profile*.csv" -newer "$O/gpu/$n.log-began" 2>/dev/null | sort | tail -1)
      [ -n "$f" ] && [ "$f" != "$was" ] && tail -c 4000 "$f" | grep -a -q "HasHeaderRowAtEnd" && { was="$f"; touch "$W/$n.stop"; }
      [ $(( $(date +%s) - t )) -ge "${TORNCAP:-480}" ] && [ ! -e "$W/$n.stop" ] && { touch "$W/$n.stop"; echo "    $n: no table after ${TORNCAP:-480} s (its frames were not reached): stopped"; }
      sleep "${TORNPOLL:-2}"; done; done; }
# (26 Dec) A PASS THAT DRAWS NOTHING. In the only lists of passes the Mac has ever written (vin-gpu, 24 December, five frames) the engine's own drawing for people who
# debug shaders (Debug Drawing, ShaderPrint::DrawView) takes 0.23, 0.28, 0.29, 0.30 and 0.39 ms of the chip, twice the pass that keeps fire orange, and shows nothing.
# As it comes the engine leaves it off (r.ShaderPrint 0), so something in that launch turned it on: every bill has asked for the shadow maps' figures too
# (-csvCategories=VSM), and those have a debug drawing of their own. If that is it, the game has nothing to win and the battles' bills read their lens passes a little
# too dear. If not, it is drawn in every picture Brian sees. So these launches leave that word out, have the engine say r.ShaderPrint and list one frame's passes
DEBUGASK="-csvExecCmds=2490:r.ShaderPrint,2500:ProfileGPU"
debugpass() { local n="$1" L="$O/gpu/$1.log" ms was; [ -e "$L" ] || return 0
  was="$(grep -a -o 'r\.ShaderPrint = "[^"]*" *LastSetBy: *[A-Za-z]*' "$L" | tail -1 | tr -s ' \t' ' ')"
  ms="$(LC_ALL=C grep -a 'Debug Drawing' "$L" | LC_ALL=C sed 's/ ms[^0-9]*Debug Drawing.*$//; s/.*[^0-9.]//' | paste -s -d ' ' -)"
  if ! grep -a -q 'GPU Profile for Frame' "$L"; then echo "    $n: the engine listed no passes (ProfileGPU at frame 2500): whether its debug drawing runs in the game is still open"
  elif [ -n "$ms" ]; then echo "    $n: THE ENGINE'S DEBUG DRAWING RUNS WITHOUT THE SHADOW MAPS' FIGURES TOO: $ms ms of the chip in the frame listed, for nothing one sees (${was:-r.ShaderPrint not told}). So it most likely runs in the game as played. Tell the speed thread: one setting as the game starts should take it out"
  else echo "    $n: the engine's debug drawing is not in this launch (${was:-r.ShaderPrint not told}): the word -csvCategories=VSM brought it. Nothing to win in the game; bills flown with that word read GPU/Postprocessing 0.2 to 0.4 ms too dear"; fi; }
tornbill() { local n="$1" eyes="$2" c b e r="" h="" wp turns="$TORNTURNS" two=() G; shift 2; mkdir -p "$O/gpu"
  G=(-csvGpuStats "$DEBUGASK" -csvCompression=0 -csvCaptureFrames=13000 "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1,r.ProfileGPU.ShowUI=0")
  b="$(dirname "$0")/gputurns.py"; [ -e "$b" ] || b="$D/tool/gputurns.py"; e="$(dirname "$0")/eyeturns.py"; [ -e "$e" ] || e="$D/tool/eyeturns.py"
  if has "tc.Speed.FarHolesBare" Battle/LandCraterFar.cpp; then turns="$turns|bare:tc.Speed.FarHolesBare=1"; two=(-TheaterSet=tc.Speed.FarHolesBare=2); fi
  tornstop "$n" & wp=$!
  price "$n" "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 "$turns" -TheaterLookTimeSettle=1.2 -TheaterLookTimeMeasure=1.5 ${two[@]+"${two[@]}"}; c=$?
  kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; rm -f "$O/gpu/$n.log-began"
  [ -e "$O/gpu/$n.log" ] || return 1; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -a -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ from" "$O/gpu/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
  if [ -e "$e" ]; then h="$(python3 -I "$e" "$O/gpu/$n.log" | sed 's/; THE EYE WAS CUT SHORT.*$/; held on purpose until the launch was stopped/' | cut -c1-300 | head -24)"; echo "$h"; fi
  if [ -e "$b" ] && [ -e "$O/gpu/$n.csv" ]; then r="$(python3 -I "$b" "$O/gpu/$n.csv" "$O/gpu/$n.log" GPU/ --eye | cut -c1-140 | head -90)"; echo "$r"; else echo "    $n: no gputurns.py beside this script or in the night's tools, or no table (its 13,000 frames were not reached): the lines above are the whole frame's only"; fi
  case "$h" in *"NOTHING OF LandTorn0+LandCraters WAS HIDDEN"*|*"NOTHING WAS HIDDEN"*) r="";; esac
  case "$r" in *"== noholes: "*"== nomarks: "*|*"== nomarks: "*"== noholes: "*) ;; *) echo "    $n: no bill of the torn ground from this launch: not marked, to be flown again once the cause is known"; c=1;; esac
  echo "    $n: how to read it: Basepass and Prepass are the holes' and marks' own drawing, ShadowDepths their shadow pages (the marks throw none but on snow). Where a hole is dug the ground has a gap, so a hidden hole takes a little of the ground's own paint with it: noholes is the most the holes cost"
  debugpass "$n"
  echo "    $n: $(grep -a -c 'Whole look timing: window' "$O/gpu/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# (26 Dec, asked by the graphics thread) EVERY SOLID SHAPE DRAWN ONCE. As built the engine draws the field for depth and movement first ("PrePass DDM_AllOpaqueNoVelocity
# (Forced by Nanite)" in the Mac's lists of 24 December, 2.3 to 3.7 ms of the chip) and again to paint it (2.9 to 4.6). Apple's chips find the hidden points of solid
# shapes themselves (WWDC 2020, session 10632), so the first drawing buys nothing there; under cut-out leaves and grass it does, for without it every layer may run its
# whole paint. The game has no Nanite mesh, no decal and no virtual texture, the three that force it. The words are the engine's project settings, given to the launch
# alone (-ini:); nothing of the game is changed, and run.sh puts Saved/Config back after every launch. They make EVERY shader anew, so a first launch only makes them
# (they stay in the engine's store beside today's): speed-onedepthmake-nor, by itself, for it warms the Mac on every core. Then speed-onedepth-nor: as built, once,
# once, as built, so that a Mac that cools or warms evenly favors neither. One battle, Normandy's, for the hedgerows are where it could lose: the graphics thread counted
# the layers of leaves and grass the chip would have to paint and set the three eyes by them (art-waste/reports/depth-pass.md and depth-pass-eyes.jpg): 2.1 pictures from
# the general's height, 3.3 on foot at an ordinary spot, 7.0 on foot in a meadow before a hedgerow, the worst of 60 spots, against 0.07 over open fields. The third eye is held until the engine's table is written, and tornstop then ends the launch
ONEDEPTHWORDS="-ini:Engine:$(for w in Nanite=0 DBuffer=0 VirtualTextures=0 VelocityOutputPass=1 EarlyZPass=0; do printf '[/Script/Engine.RendererSettings]:r.%s,' "$w"; done | sed 's/,$//')"
ONEDEPTHEYES="4/18/500/200/45/500/368/0/31.7,26/18/787/390/1.7/819.4/390/0/38.8,48/150/382/1071/1.7/382/1103.4/0/38.8"
onedepthfree() { local f; f=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}'); f=${ONEDEPTHFREE:-${f:-99999}}; [ "$f" -ge "$2" ] && return 0
  echo "    $1: not begun: $f MB free on the disk, and every shader made anew wants room ($2 MB and more, a guess): the engine's store refuses to write on a full disk, and the next launch would make them all again"; return 1; }
onedepthmake() { local n="$1" q c L i jobs; onedepthfree "$n" 8000 || return 1; mkdir -p "$O/onedepth"; q="$(levels)"
  for i in 1 2; do [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; return 1; }
    fly "$D/tool/run.sh" "$n-$i" "${COLDLIMIT:-3000}" take -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none "-TheaterLandEyes=$ONEDEPTHEYES" -TheaterLandEyesEvery=60 ${q:+"-TheaterSet=$q"} "$ONEDEPTHWORDS"; c=$?
    L="$D/logs/$n-$i.log"; [ -e "$L" ] || return 1; cp "$L" "$O/onedepth/"
    jobs="$(grep -a -o 'Speed: shader jobs done: at most [0-9]* under way over [0-9.]* s' "$L" | awk '{ s += $(NF-1); k++ } END { printf "%d spells of making shaders, %d s in all", k, s }')"
    echo "    $n-$i: $jobs; the battle's $(grep -a -o 'materials ready after [0-9.]* s' "$L" | head -1 | grep . || echo 'materials were never told ready'); the store refused $(grep -a -c 'Insufficient Storage (507)' "$L") writes; heat at the end $("$TC/heat/heat" 2>/dev/null)"
    # (a second launch is wanted only where the first was still at it as it ended, or its battle began without its paints: it finds the first one's work and makes the rest)
    [ $c = 0 ] || return $c; case "$(grep -a 'Speed: shader jobs' "$L" | tail -1)" in *"shader jobs under way"*) continue;; esac; grep -a -q 'materials ready after' "$L" && break; done
  echo "    $n: the shaders are made. Give the Mac its rest or fly pieces that are not timed before speed-onedepth-nor"; return $c; }
onedepth() { local n="$1" b i=0 way c=0 r wp G two=() told=(); onedepthfree "$n" 4000 || return 1; mkdir -p "$O/gpu"
  b="$(dirname "$0")/onedepth.py"; [ -e "$b" ] || b="$D/tool/onedepth.py"; [ -e "$b" ] || { echo "    $n: no onedepth.py beside this script or in the night's tools"; return 1; }
  [ -e "$O/onedepth/speed-onedepthmake-nor-1.log" ] || echo "    $n: speed-onedepthmake-nor has not flown in this night's folder: unless it did on another night, the launches drawn once make their shaders under the eyes and do not count"
  G=(-csvGpuStats -csvCompression=0 -csvCaptureFrames=8500 "-csvExecCmds=2590:r.Nanite,2591:r.DBuffer,2592:r.VirtualTextures,2593:r.VelocityOutputPass,2594:r.EarlyZPass,2600:ProfileGPU" "-TheaterSet=rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1,r.ProfileGPU.ShowUI=0")
  for way in built once once built; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    two=(); [ $way = once ] && two=("$ONEDEPTHWORDS"); tornstop "$n-$i" & wp=$!
    price "$n-$i" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none "-TheaterLandEyes=$ONEDEPTHEYES" -TheaterLandEyesEvery=60 ${two[@]+"${two[@]}"}; r=$?; [ $r = 0 ] || c=$r
    kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; rm -f "$O/gpu/$n-$i.log-began"; "$D/tool/jpg.sh" "$n-$i" 2>/dev/null; told+=("$n-$i=$way")
    grep -a -E 'r\.(Nanite|DBuffer|VirtualTextures|VelocityOutputPass|EarlyZPass) = "' "$O/gpu/$n-$i.log" 2>/dev/null | clean | tr -s ' \t' ' ' | cut -c1-70 | sort -u | paste -s -d ';' - | sed "s/^/    $n-$i: /"
    echo "    $n-$i: heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  r="$(python3 -I "$b" "$O/gpu" "${told[@]}" | cut -c1-330)"; echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: not marked, to be flown again once the cause is known"; c=1;; *"== eye "*) ;; *) c=1;; esac
  echo "    $n: eye 0 the general's height, eye 1 on foot at an ordinary spot, eye 2 on foot in a meadow before a hedgerow (the most layers of grass of 60 spots counted)"
  echo "    $n: to look at side by side: the stills of shots/$n-1 (as built) and shots/$n-2 (drawn once), the same eyes at the same battle seconds: leaves, grass, men, holes in tanks, shadows, what trembles or smears as the wind moves it"
  return $c; }

# what a field of beet costs (26 Dec, asked by the graphics thread; the land thread's row beetrows, ON since Saturday 26 December's update as a repair, to go off if it
# costs more than 2 frames a second): a metre of a beet row is 471 triangles with no simpler form until it stops at 46 m, 4.6 million of them all round an eye in the
# middle of a field, the heaviest clutter counted. It has a name of its own, LandThing_Beet, so it is hidden in turns inside ONE launch, the launch's own picture
# between every two (settled 1 s: the probe walks twice a second). Two eyes a launch, both where the cloud's count of the finished field finds the beet thickest near
# the middle: at man height among the plants and from 8 m up over the same spot, the film camera's; from the general's height none is drawn. Normandy at 1616, 1168
# (9,800 pieces within 46 m, 1,670 of them in the view) and Vinnitsa's strips at 1936, 1296 (6,570 and 1,660). In a game with the graphics thread's far beet
# (tc.Speed.LeavesNear, 0 as it comes: past 20 m a leaf is one flat sheet, 192 triangles for 471, for some more draws; 2 made and held whole, live between 1 and 2) the
# launch begins with 2 and a third setting turns it to 1 (settled 2 s: the squares are laid anew), so that one flight says what the beet costs and what of it the far leaf gives back; each eye then stands
# 56 battle seconds for 40. Its name first, the eyes, the battle after
BEETNOR="4/40/1616/1168/1.7/1576/1168/1/60,48/40/1616/1168/8/1576/1168/0.5/60"; BEETVIN="4/40/1936/1296/1.7/1916/1331/1/60,48/40/1936/1296/8/1916/1331/0.5/60"
beetturns() { local n="$1" eyes="$2" c b r="" turns="-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=LandThing_Beet" two=() settle=1; shift 2; b="$(dirname "$0")/eyeturns.py"; [ -e "$b" ] || b="$D/tool/eyeturns.py"; mkdir -p "$O/eyes"
  if [ -e "$P/Source/TheaterCommand/Battle/LandLeavesNear.cpp" ]; then turns="$turns|lean:tc.Speed.LeavesNear=1"; two=(-TheaterSet=tc.Speed.LeavesNear=2); settle=2; eyes="$(echo "$eyes" | sed 's#/40/#/56/#g; s#,48/#,64/#')"; fi
  fly "$D/tool/timed.sh" "$n" 420 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=beetrows "$turns" "-TheaterLookTimeSettle=$settle" -TheaterLookTimeMeasure=1.5 ${two[@]+"${two[@]}"}; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ (from|done)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-200 | head -6
  grep "Speed probe: .*hid [0-9]* parts" "$D/logs/$n.log" | clean | cut -c1-160 | tail -1
  grep "Land battle: folded leaves only near the eye (tc.Speed.LeavesNear" "$D/logs/$n.log" | clean | cut -c1-230 | sed -n '1p;$p'
  if [ -e "$b" ]; then r=$(python3 -I "$b" "$O/eyes/$n.log" | cut -c1-300 | head -20); echo "$r"; else echo "    $n: no eyeturns.py beside this script or in $D/tool: read the log in the speed thread"; fi
  case "$r" in *"SO what tc.Speed.ProbeHide"*) ;; *) echo "    $n: no price of the beet from this launch (no beet found under the eyes, or the launch was cut short): not marked, to be flown again once the cause is known"; c=1;; esac
  echo "    $n: this is the most the row can cost, in its dearest place: without it tufts of grass stand there, which are not free either. The bar of 2 frames a second is about 1.3 ms a frame where the game runs at 40, 0.6 where it holds 60. The row is the land thread's and the Mac update manager's to judge; a simpler far leaf (a third of the triangles less, tried in the cloud by the graphics thread) is worth building only if this is dear"
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes, heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the saved war read while the opening screen is looked at (26 Dec; the whole-game thread's tc.Speed.ContinueAhead, 0 as it comes; 2 for runs of steps, 1 is for the
# player's hand only): all it can give is the job ReadSavedWar in the frame CONTINUE stands in, 122 to 540 ms of an opening of 1 to 3 s in the Mac's logs of 24 December,
# so it is priced by that job and by launches, "- C C -": CONTINUE pressed at the FIRST opening screen of a launch (a war opened by its file is not the one read
# ahead), then the war looked at and one month ended, whose digests must be the same. THE SAVE: a run with -TheaterShots= keeps its whole-world war in
# Saved/Campaign/campaign-pictures-whole.json and never in one of the player's files; a late war is put there, and what stood there is put aside and put back at
# the end (a script killed in between leaves it in continue-aside, and the piece's next flight puts it back). The month's end writes the war of October over it, and
# timed.sh flies a launch again by itself when somebody touches the Mac: so the war is laid there anew at every log that begins, some ten seconds before the game
# reads it. Its name first
CONTAHEAD="$(dirname "$0")/continue_ahead"; [ -e "$CONTAHEAD/continue-ahead.steps.txt" ] || CONTAHEAD="$T/speed_night/continue_ahead"
CONTSAVE="$P/Saved/Campaign/campaign-pictures-whole.json"
continuewar() { local n="$1" was="" now; while kill -0 $$ 2>/dev/null; do now=$(ls -i "$D/logs/$n.log" 2>/dev/null | awk '{print $1}')
    [ -n "$now" ] && [ "$now" != "$was" ] && { cp "$O/continue/war.json" "$CONTSAVE"; was="$now"; }; sleep ${CONTPOLL:-1}; done; }
continueback() { [ -d "$D/continue-aside" ] || return 0; if [ -e "$D/continue-aside/none" ]; then rm -f "$CONTSAVE"; else cp -p "$D/continue-aside/save.json" "$CONTSAVE" || return 1; fi
  rm -f "$D/continue-aside/none" "$D/continue-aside/save.json"; rmdir "$D/continue-aside"; }
continueahead_once() { local n="$1" c wp; cp "$O/continue/war.json" "$CONTSAVE" || return 1; continuewar "$n" & wp=$!
  fly "$D/tool/timed.sh" "$n" 240 take "-TheaterSteps=$O/continue/continue-ahead.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/continue/"; cp "$D/shots/$n/steps.jsonl" "$O/continue/$n.steps.jsonl" 2>/dev/null
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/continue/$n.log" | clean | cut -c1-200 | head -8; grep -a "Continue ahead: " "$O/continue/$n.log" | clean | cut -c1-260 | head -4
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
continueahead() { local n="$1" b way i=0 c=0 r told=(); b="$(dirname "$0")/continuespan.py"; [ -e "$b" ] || b="$D/tool/continuespan.py"; [ -e "$b" ] || b="$T/speed_night/continuespan.py"; mkdir -p "$O/continue"
  [ -e "$b" ] || { echo "    $n: no continuespan.py beside this script or in the night's tools"; return 1; }
  cp "$CONTAHEAD/continue-ahead.steps.txt" "$O/continue/" && gunzip -c "$MONTHS/ger-1943-09-late-war.json.gz" > "$O/continue/war.json" || return 1
  continueback || return 1; mkdir "$D/continue-aside" || return 1; mkdir -p "$(dirname "$CONTSAVE")"
  if [ -e "$CONTSAVE" ]; then cp -p "$CONTSAVE" "$D/continue-aside/save.json" || { rm -f "$D/continue-aside/save.json"; rmdir "$D/continue-aside"; return 1; }; else : > "$D/continue-aside/none"; fi
  for way in - C C -; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    if [ "$way" = - ]; then continueahead_once "$n-$i"; r=$?; told+=("$n-$i=as built"); else continueahead_once "$n-$i" -TheaterSet=tc.Speed.ContinueAhead=2; r=$?; told+=("$n-$i=tc.Speed.ContinueAhead=2"); fi; [ $r = 0 ] || c=$r; done
  continueback || { echo "    $n: THE TEST RUNS' OWN SAVE COULD NOT BE PUT BACK: it is $D/continue-aside/save.json"; c=1; }; rm -f "$O/continue/war.json"
  r=$(python3 -I "$b" "$O/continue" "${told[@]}" | cut -c1-520); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: no price of the switch from these launches: not marked, to be flown again once the cause is known"; c=1;; *"THE SWITCH STAYS 0"*) c=1;; esac
  echo "    $n: to look at side by side: steps 1 to 5 in shots/$n-1 (without) and shots/$n-2 (with). Whether the switch goes on is the whole-game thread's to say with these lines"; return $c; }
# a new war set up and drawn once instead of twice (26 Dec; the whole-game thread's tc.Speed.RowsFirst, 0 as it comes, read each time a war is begun): all it can
# give is the one call the game's own thread waits for, "Rules: the campaign was set up in N ms", so it is turned between wars begun one after another in ONE
# sitting. But a player begins one war a sitting, and the rules run slower the first time (in the cloud Japan at Anything goes 1.9 s for 1.1): so four launches,
# each history once with the first war as it comes and once with the switch, "0 1 1 0" for each country after that. rows_first/rows-first.steps.txt stands as the
# launch as history began, the switch at 0 first; the others are made of it, 0 and 1 changed about, and at Anything goes the two countries, so that Japan, who
# has the most to gain there, is that launch's first war. Its name first
ROWSF="$(dirname "$0")/rows_first"; [ -e "$ROWSF/rows-first.steps.txt" ] || ROWSF="$T/speed_night/rows_first"
rowsfirst() { local n="$1" b i=0 c=0 r one way dial m told=() swap=(); b="$(dirname "$0")/rowsfirst.py"; [ -e "$b" ] || b="$D/tool/rowsfirst.py"; [ -e "$b" ] || b="$T/speed_night/rowsfirst.py"; mkdir -p "$O/rowsfirst"
  [ -e "$b" ] || { echo "    $n: no rowsfirst.py beside this script or in the night's tools"; return 1; }
  for one in 0,3 0,5 1,5 1,3; do i=$((i + 1)); m="$n-$i"; way="${one%,*}"; dial="${one#*,}"; [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $m: not begun, too late"; c=1; break; }
    swap=(-e '/^$/d'); [ "$way" = 1 ] && swap+=(-e 's/RowsFirst=0/RowsFirst=x/' -e 's/RowsFirst=1/RowsFirst=0/' -e 's/RowsFirst=x/RowsFirst=1/')
    [ "$dial" = 5 ] && swap+=(-e '/^start/s/GER/XXX/' -e '/^start/s/JAP/GER/' -e '/^start/s/XXX/JAP/')
    sed "${swap[@]}" "$ROWSF/rows-first.steps.txt" > "$O/rowsfirst/$m.steps.txt" || return 1
    fly "$D/tool/timed.sh" "$m" 300 take "-TheaterSteps=$O/rowsfirst/$m.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterHistory=$dial" "-TheaterSet=tc.Speed.RowsFirst=$way"; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$m.log" ] || { echo "    $m: no log"; c=1; continue; }; cp "$D/logs/$m.log" "$O/rowsfirst/"; cp "$D/shots/$m/steps.jsonl" "$O/rowsfirst/$m.steps.jsonl" 2>/dev/null; told+=("$m=$one")
    grep -a "Steps: .*MISSING" "$O/rowsfirst/$m.log" | clean | cut -c1-200 | head -4
    echo "    $m: $(grep -a -c 'Rules: the campaign was set up in' "$O/rowsfirst/$m.log") wars begun (10 is right), heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  r=$(python3 -I "$b" "$O/rowsfirst" "${told[@]}" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: no price of the switch from these launches: not marked, to be flown again once the cause is known"; c=1;; *"THE SWITCH STAYS 0"*) c=1;; esac
  echo "    $n: to look at side by side: the pictures of the start steps in shots/$n-1 to -4, the same country's all alike in one launch. Whether the switch goes on is the whole-game thread's to say with these lines"; return $c; }
# the rules begun before the campaign table (25 Dec; the whole-game thread's tc.Speed.RulesAhead, 0 as it comes, read as the launch has it): all it can give is the
# game thread's wait from "Campaign table built" to "Bringing up level for play", 0.215 to 0.273 s in the Mac's 46 full logs of 23 December, so it is priced by that
# wait and by launches: the shortest sitting on the whole world (speed-groundahead's steps) as built and with it, "- R - R R -", so that neither side has only the
# launches that came first. No launch word of the piece touches tc.UI.HomeFront, BuildDoor, HoldOrder or WorldMoves: a launch that changes one of them by
# -TheaterSet= throws the head start away, by the whole-game thread's own word. Its name first
# (the whole-game thread's condition: a launch with the switch that has not written "Bringing up level for play" 60 s after "Campaign table built" is stopped by
# its .stop file, the way run.sh stops a flight as planned, no further launch flies with it and the switch stays 0; a launch flown again is watched again. The
# engine's earlier line "Bringing World ... up for play" stands before the table and is another text)
rulescap() { local n="$1" k; while :; do k=0; while [ ! -e "$D/logs/$n.log" ]; do sleep 1; done
    while [ -e "$D/logs/$n.log" ] && ! grep -a -q "Campaign table built" "$D/logs/$n.log" 2>/dev/null; do sleep 1; done
    while [ $k -lt ${RULESCAP:-60} ] && [ -e "$D/logs/$n.log" ] && ! grep -a -q "Bringing up level for play" "$D/logs/$n.log" 2>/dev/null; do sleep 1; k=$((k + 1)); done
    [ $k -ge ${RULESCAP:-60} ] && [ -e "$D/logs/$n.log" ] && { touch "$W/$n.stop"; echo "    $n: NO \"Bringing up level for play\" ${RULESCAP:-60} s AFTER \"Campaign table built\": STOPPED"; }
    while [ -e "$D/logs/$n.log" ]; do sleep 2; done; done; }
rulesahead_once() { local n="$1" c wp=""; case " ${*:2} " in *tc.Speed.RulesAhead=1*) rulescap "$n" & wp=$!;; esac
  fly "$D/tool/timed.sh" "$n" 150 take "-TheaterSteps=$O/rulesahead/ground-ahead.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"; c=$?
  [ -n "$wp" ] && { kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; }
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/rulesahead/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/rulesahead/$n.log" | clean | cut -c1-200 | head -8; grep -a "Rules ahead: " "$O/rulesahead/$n.log" | clean | cut -c1-260 | head -3
  echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
rulesahead() { local n="$1" b way i=0 c=0 r bad="" told=(); b="$(dirname "$0")/rulesspan.py"; [ -e "$b" ] || b="$D/tool/rulesspan.py"; [ -e "$b" ] || b="$T/speed_night/rulesspan.py"; mkdir -p "$O/rulesahead"
  [ -e "$b" ] || { echo "    $n: no rulesspan.py beside this script or in the night's tools"; return 1; }
  cp "$AHEAD/ground-ahead.steps.txt" "$O/rulesahead/" || return 1
  for way in - R - R R -; do i=$((i + 1)); [ $i -gt 1 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $n-$i: not begun, too late"; c=1; break; }
    if [ "$way" = - ]; then rulesahead_once "$n-$i"; r=$?; told+=("$n-$i=as built")
    elif [ -n "$bad" ]; then echo "    $n-$i: left out: no further launch with tc.Speed.RulesAhead after the one that did not come up"; continue
    else rulesahead_once "$n-$i" -TheaterSet=tc.Speed.RulesAhead=1; r=$?; told+=("$n-$i=tc.Speed.RulesAhead=1")
      if ! grep -a -q "Bringing up level for play" "$D/logs/$n-$i.log" 2>/dev/null; then bad=1; c=1
        echo "    $n-$i: THE GAME DID NOT COME UP WITH tc.Speed.RulesAhead (no \"Bringing up level for play\" in its log): THE SWITCH STAYS 0, and the whole-game thread is to be told"; fi; fi
    [ $r = 0 ] || c=$r; done
  r=$(python3 -I "$b" "$O/rulesahead" "${told[@]}" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*|*"DID NOT COME UP"*) echo "    $n: no price of the switch from these launches: not marked, to be flown again once the cause is known"; c=1;; esac
  echo "    $n: whether the switch goes on is the whole-game thread's to say with these lines"; return $c; }
# what the far shell holes' bare level saves the chip late in a fight (the thread "Improve graphics while cutting waste": tc.Speed.FarHolesBare, 0 as it comes; 1 a
# settled piece of the holes is baked with a second level, without the loose soil that does not stand out, drawn from where its nearest point is 250 m off; 2 made,
# held whole; live between 1 and 2, and a launch begun with 0 gives the level only to pieces baked after a turn). The holes of a battle pile up and have no end
# distance, so their price grows with the fight: ONE launch that begins with 2, under two placed eyes at the general's height, 70 m up, late in it,
# the switch turned to 1 and back, the launch's own picture between every two (1.5 s a window, settled 0.5 s: a piece changes its level in the next frame). The eyes
# were set by both live battles fought in the cloud, not flown, by the shells that had landed by then (rifles and machine guns apart; a hole belongs to
# the 64 m square its middle is in, and that square's nearest point is what the 250 m are measured to). At Prokhorovka, seed 17, with every rule the game ships
# (26 Dec: 455 holes by second 120, 825 by 178, 1,118 by 228; the fight ends at 231, and until then the eyes stood past its end), first over the most
# torn ground round 1700, 1300 (167 in the picture as the eye begins, all but one past the 250 m, and 348 as it ends), then from the south over the whole field of holes
# (704 of the 825, 687 of them past it, and 997 at the end); in Normandy, seed 11 (25 Dec: 518 holes
# by second 200, 755 by 260; the fight ends at 287, and at 293 with the game's rules), from behind the attack over the whole field (449 of 518, 434 past it), then over the defence's west end (228,
# 208 past it). Its name first, the eyes second, the launch's limit third, then the battle's own words
FARHOLESPRO="120/50/1700/900/70/1700/1300/2/55,178/50/1600/500/70/1600/1200/2/60"; FARHOLESNOR="201/40/1400/500/70/1400/1150/2/60,242/40/1150/800/70/1250/1300/2/60"
FARHOLESTURNS="base|bare:tc.Speed.FarHolesBare=1"
farholes() { local n="$1" eyes="$2" limit="$3" c b r="" stills; shift 3; b="$(dirname "$0")/farholes.py"; [ -e "$b" ] || b="$D/tool/farholes.py"; mkdir -p "$O/eyes"
  stills=$(echo "$eyes" | tr ',' '\n' | awk -F/ '{ s += int((2 * $2 - 0.5) / 60) + 1 } END { print s + 0 }') # (a still half a second into each eye and every 60 s after)
  fly "$D/tool/timed.sh" "$n" "$limit" take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.FarHolesBare=2 "-TheaterLookTime=$FARHOLESTURNS" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=1.5; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/eyes/"; "$D/tool/jpg.sh" "$n" 2>/dev/null
  grep -E "names no console variable|Whole look timing: (no such setting|[0-9]+ settings read)|Land battle: placed eye [0-9]+ (from|done)" "$D/logs/$n.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -8
  grep "Land battle: far holes bare (tc.Speed.FarHolesBare [0-9])" "$D/logs/$n.log" | clean | cut -c1-230 | tail -2
  if [ -e "$b" ]; then r="$(python3 -I "$b" "$O/eyes/$n.log" | cut -c1-420 | head -24)"; echo "$r"; [ -n "$r" ] || { echo "    $n: farholes.py said nothing (it wants eyeturns.py and plainmen.py beside it): not marked"; c=1; }
  else echo "    $n: no farholes.py beside this script or in $D/tool: read the log in the speed thread"; fi
  case "$r" in *"NO READING"*) c=1;; esac # (a launch that priced nothing is not marked as flown)
  echo "    $n: $(grep -c 'Whole look timing: window' "$D/logs/$n.log") windows timed in the whole run, $(grep -c 'far holes bare (tc.Speed.FarHolesBare) turned from' "$D/logs/$n.log") turns of the switch in the game, $(ls "$D/shots/$n" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eyes ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; return $c; }
# the change of level itself, which only the Mac can show whole (a piece of the holes is up to 64 m across and changes as one, in the frame in which its nearest edge
# passes the 250 m; and baked holes throw shadows, which the cloud's painter does not): a battle fought twice, once with the switch at 1 from the launch and once
# with 2 to hold it against, under ONE placed eye, a still every so often and no timing: the stills are the reading, still for still by their numbers (the same
# battle second in both launches). Four such pieces, each set by its battle fought in the cloud (25 Dec), not flown. THE RIDE: Prokhorovka's live battle, seed 17,
# the eye at the general's height RIDING straight in over the most torn ground, 70 m up, from 520 m to 100 m short of the point looked at (1700, 1320), 420 m in
# 58 battle seconds, a still every second, through the usual 50 degree lens the 250 m are meant for; 422 holes are in the picture as it begins at second 170, 366 of them
# past the 250 m, and of the 61 left in it at the end all but ten have come inside. SNOW and a CITY, where the cloud's pictures did show dark clods and sooty spray vanishing
# on white before the rule that keeps a hole's loose soil where its tone stands out: the land thread's tickets of Orel in January (its fight ends at second 208;
# the eye over the open ground east of the wood from second 150, 79 holes in the picture then and 111 at second 200, all but seven past the 250 m) and of Kharkov
# in July (ends at 230; over the western suburb's yards from second 170, 288 holes in the picture then and some 370 at 220, all but seven past it), a still every
# 5 s. DUSK, for the shadows: Prokhorovka's live battle again at seven in the evening (the land thread's -TheaterLandHour=19, local sun time: in July the sun
# stands 7.5 degrees up at bearing 295 there and the picture's sun is held at 8, so a clod of 0.3 m throws 2.1 m of shadow to the east-south-east), the pricing
# piece's second eye, which looks due north: the light comes from the left and a little ahead, the shadows lie across the picture and are longest to the eye;
# 322 holes in it at second 170, 292 of them past the 250 m and the nearest whole either way, to hold the far ones against. Its name first, the eye, the
# seconds between two stills and the launch's limit, then the battle's own words; FHLOWSUN=1 before it asks the log for the low sun's own light (the hours row's
# line), without which the launch is no evening and stays unmarked. A ride's 232 stills want room, so it is not begun with under 1500 MB free on the disk
FARHOLESRIDE="170/58/1700/800/70/1700/1320/2/50/1700/1220/70"; FARHOLESSNOW="150/50/1760/860/70/1780/1230/2/55"; FARHOLESCITY="170/50/700/900/70/720/1290/2/55"
FARHOLESDUSK="170/58/1700/900/70/1700/1300/2/55"
farholeslook() { local n="$1" eye="$2" every="$3" limit="$4" way i r c=0 f made stills rides; shift 4; mkdir -p "$O/eyes"
  stills=$(echo "$eye" | awk -F/ -v e="$every" '{ print int((2 * $2 - 0.5) / e) + 1 }'); rides=$(echo "$eye" | awk -F/ '{ print (NF > 9) + 0 }')
  f=$(df -k "$HOME" 2>/dev/null | awk 'NR==2{print int($4/1024)}') # (a ride's 232 stills: some 0.5 GB as they are written, by a guess of 2 MB a still, before jpg.sh makes them smaller)
  [ "${f:-9999}" -ge 1500 ] || [ "$stills" -lt 60 ] || { echo "    $n: not begun: $f MB free on the disk, and its $((2 * stills)) stills want room (1500 MB and more)"; return 1; }
  for way in bare=1 whole=2; do i="$n-${way%=*}"; [ "$way" = whole=2 ] && [ "$(date +%s)" -ge "$END" ] && { echo "    $i: not begun, too late"; c=1; break; }
    fly "$D/tool/timed.sh" "$i" "$limit" take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eye" "-TheaterLandEyesEvery=$every" "-TheaterSet=tc.Speed.FarHolesBare=${way#*=}"; r=$?; [ $r = 0 ] || c=$r
    [ -e "$D/logs/$i.log" ] || return 1; cp "$D/logs/$i.log" "$O/eyes/"; "$D/tool/jpg.sh" "$i" 2>/dev/null
    grep -E "names no console variable|Land battle: placed eye [0-9]+ (from|rides|done)" "$D/logs/$i.log" | grep -v "ship list\|ommand line\|commandline" | clean | cut -c1-230 | head -6
    grep -q "Land battle: placed eye 00 done" "$D/logs/$i.log" || { echo "    $i: THE EYE WAS CUT SHORT (no 'placed eye 00 done' in the log: the fight ended under it, or the launch did): its last stills are missing"; c=1; }
    [ "$rides" = 0 ] || grep -q "Land battle: placed eye 00 rides to" "$D/logs/$i.log" || { echo "    $i: THE EYE DID NOT RIDE (no 'placed eye 00 rides to' in the log): its stills are of one place, no reading of the change"; c=1; }
    [ -z "${FHLOWSUN:-}" ] || { echo "    $i: $(grep -o 'Land battle look: [a-z ]*, cover [0-9.]* (overcast [0-9.]*), clouds from [0-9]* m; the sun [0-9]* degrees up' "$D/logs/$i.log" | tail -1 | cut -c19- | grep . || echo 'no line of the sky and the sun in the log')"
      grep -q "Land battle look: a low sun's light (lowsun, release 2)" "$D/logs/$i.log" || { echo "    $i: THE LOW SUN'S OWN LIGHT IS NOT IN THIS LAUNCH (no 'a low sun's light' in the log: the hour was not taken, or the rows hours and longshadows did not come on): its stills are no evening"; c=1; }; }
    made="$(grep -o 'far holes bare (tc.Speed.FarHolesBare [0-9]): [0-9]* pieces' "$D/logs/$i.log" | awk '{ s += $(NF-1) } END { print s + 0 }')"
    echo "    $i: $made pieces of the holes baked with a far level in the whole launch, by the game's own lines every 10 s; at the last $(grep 'far holes bare (tc.Speed.FarHolesBare [0-9])' "$D/logs/$i.log" | tail -1 | grep -o '[0-9]* holes lie in all' || echo 'no such line')"
    [ "${made:-0}" -gt 0 ] || { echo "    $i: NO PIECE OF THE HOLES WAS BAKED WITH A FAR LEVEL (a game without the switch, or it did not hold): both launches draw the same holes, no reading of the change"; c=1; }
    echo "    $i: $(ls "$D/shots/$i" 2>/dev/null | grep -c -- '-eye[0-9]') stills of the eye ($stills), heat at the end $("$TC/heat/heat" 2>/dev/null)"; done
  echo "    $n: TO LOOK AT, still for still by their numbers (ls | sort -V; the same battle second in both): shots/$n-bare against shots/$n-whole. RIGHT: the same picture to the eye, dark bowls and pale rings of thrown soil, under snow the dark clods still lying on the white, and nobody can name the still in which a patch of holes changed. WRONG: far holes swept clean or smoother than near ones; specks gone from snow or pale dust in -bare that -whole has; a line across the field some 250 m out where holes change; a whole patch changing from one still to the next in -bare where -whole's does not; a stubble of small shadows lost far off. The graphics thread's MAC-FLIGHTS.md part 8 has the rest; its and the land thread's to judge"; return $c; }
# the campaign map's pieces made where they are seen (25 Dec; the map graphics thread's tc.Speed.PiecesSpread): ONE launch, the same two months of one
# war played four times, the switch 0, 3, 3, 0 by the step "set" between them, each month's tour left to play. Two launches differ by the Mac's heat;
# the same war opened again in one launch plays the same months, so each frame has its twin. Its name first
piecesspread() { local n="$1" r c=0 b; b="$(dirname "$0")/piecesspread.py"; [ -e "$b" ] || b="$D/tool/piecesspread.py"; mkdir -p "$O/months"
  [ -e "$b" ] || { echo "    $n: no piecesspread.py beside this script or in the night's tools"; return 1; }
  gunzip -c "$MONTHS/ger-1943-09-late-war.json.gz" > "$O/months/ger-1943-09-late-war.json" || return 1; cp "$MONTHS/pieces-spread.steps.txt" "$O/months/" || return 1
  fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/pieces-spread.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0${PSMORE:+,$PSMORE}"; r=$?
  rm -f "$O/months/ger-1943-09-late-war.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n.log" ] || { echo "    $n: no log"; return 1; }; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'set to .* (a step of the step player)' "$O/months/$n.log") times the switch was set by a step, $(grep -a -c 'over endMonth' "$O/months/$n.log") months ended, heat at the end $("$TC/heat/heat" 2>/dev/null)"
  r=$(python3 -I "$b" "$O/months/$n.log" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of the switch: not marked, to be flown again"; c=1;; esac
  echo "    $n: the pictures to set side by side are in shots/$n. Whether the switch goes on, and at what value, is the map graphics thread's to say with these lines"; return $c; }
# the same for the fleets' ships kept where they stand (the map graphics thread's tc.Speed.KeepShips): America's war of March 1942, a view of the seas round Britain
# held still and two months, four times in one launch, 0, 1, 1, 0. The war comes from the game tree's Pacific run and is taken away again. Between two blocks
# Switzerland's war is opened for a moment (26 Dec): a fleet whose ships are the same as before is not made again when a war is opened, and would keep the way before
keepships() { local n="$1" r c=0 b w=usa-1942-03-landings-on v=sui-1944-03-late-war; b="$(dirname "$0")/piecesspread.py"; [ -e "$b" ] || b="$D/tool/piecesspread.py"; mkdir -p "$O/months"
  [ -e "$b" ] || { echo "    $n: no piecesspread.py beside this script or in the night's tools"; return 1; }
  gunzip -c "$T/pacific_run/saves/$w.json.gz" > "$O/months/$w.json" || return 1; gunzip -c "$MONTHS/$v.json.gz" > "$O/months/$v.json" || return 1; cp "$MONTHS/keep-ships.steps.txt" "$O/months/" || return 1
  fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/keep-ships.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.KeepShips=0,tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0${KSMORE:+,$KSMORE}"; r=$?
  rm -f "$O/months/$w.json" "$O/months/$v.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n.log" ] || { echo "    $n: no log"; return 1; }; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'tc.Speed.KeepShips set to .* (a step of the step player)' "$O/months/$n.log") times the switch was set by a step, $(grep -a -c 'over endMonth' "$O/months/$n.log") months ended, $(grep -a -c 'Steps: .* look-at London far: ' "$O/months/$n.log") looks at London done, heat at the end $("$TC/heat/heat" 2>/dev/null)"
  r=$(python3 -I "$b" --switch=tc.Speed.KeepShips "$O/months/$n.log" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of the switch: not marked, to be flown again"; c=1;; esac
  echo "    $n: the pictures to set side by side are in shots/$n (the eight of London of each block, and those after each month). Whether the switch goes on is the map graphics thread's to say with these lines"; return $c; }
# what the map's army and fleet pieces cost, and the fighters on the ships' decks in a plain form (26 Dec; the graphics thread's tc.Speed.DeckPlanes): the same war
# four times in one launch, 0, 1, 1, 0, Switzerland's between two of them; the Peloponnese held still with the pieces, without their models and with them again
deckplanes() { local n="$1" r c=0 b w=usa-1942-03-landings-on v=sui-1944-03-late-war; b="$(dirname "$0")/piecesspread.py"; [ -e "$b" ] || b="$D/tool/piecesspread.py"; mkdir -p "$O/months"
  [ -e "$b" ] || { echo "    $n: no piecesspread.py beside this script or in the night's tools"; return 1; }
  gunzip -c "$T/pacific_run/saves/$w.json.gz" > "$O/months/$w.json" || return 1; gunzip -c "$MONTHS/$v.json.gz" > "$O/months/$v.json" || return 1; cp "$MONTHS/deck-planes.steps.txt" "$O/months/" || return 1
  fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/deck-planes.steps.txt" -TheaterScreenSize=medium -TheaterMapSize=100 -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.DeckPlanes=0,tc.Speed.SteadyGlide=0${DPMORE:+,$DPMORE}"; r=$?
  rm -f "$O/months/$w.json" "$O/months/$v.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n.log" ] || { echo "    $n: no log"; return 1; }; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'tc.Speed.DeckPlanes set to .* (a step of the step player)' "$O/months/$n.log") times the switch was set by a step, $(grep -a -c 'over endMonth' "$O/months/$n.log") months ended, $(grep -a -c 'Steps: .* look-at Peloponnese far: ' "$O/months/$n.log") looks at the Peloponnese done, heat at the end $("$TC/heat/heat" 2>/dev/null)"
  echo "    $n: the battleships as they were built, by the log: a country twice, some 38,000 triangles at 0 and 10,400 at 1 (once only: the switch did not reach her)"
  grep -a -o "Model Battleship:[A-Z]* built: .*" "$O/months/$n.log" | clean | cut -c1-120 | sort -u | head -8
  r=$(python3 -I "$b" --switch=tc.Speed.DeckPlanes "$O/months/$n.log" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of the switch: not marked, to be flown again"; c=1;; esac
  echo "    $n: the pictures to set side by side are in shots/$n (the Peloponnese of each block, with the pieces and without). THE BAR IS THE GRAPHICS THREAD'S: if the models cost under some 0.3 ms at 0, nothing more is asked of them; over it, what the switch spares is for that thread to weigh, with part 13 of its MAC-FLIGHTS.md for what is right and wrong in the pictures"; return $c; }
# the hitch as the eye goes down over the armies and up again (26 Dec; the whole-game thread's tc.Speed.LeanStill 2: the pieces' models keep their points in the
# chip's form, so a shadow switched turns none of them over): Germany's war of September 1943 opened four times in one launch, 1, 2, 2, 1, Switzerland's between two of
# them, the wheel turned from 19,990 units to the ground and back twice each time. zoomride.py beside this script reads it. Its name first
leanpieces() { local n="$1" r c=0 b w=ger-1943-09-late-war v=sui-1944-03-late-war; b="$(dirname "$0")/zoomride.py"; [ -e "$b" ] || b="$D/tool/zoomride.py"; [ -e "$b" ] || b="$T/speed_night/zoomride.py"; mkdir -p "$O/months"
  [ -e "$b" ] || { echo "    $n: no zoomride.py beside this script or in the night's tools"; return 1; }
  gunzip -c "$MONTHS/$w.json.gz" > "$O/months/$w.json" || return 1; gunzip -c "$MONTHS/$v.json.gz" > "$O/months/$v.json" || return 1; cp "$MONTHS/lean-pieces.steps.txt" "$O/months/" || return 1
  fly "$D/tool/timed.sh" "$n" 780 take "-TheaterSteps=$O/months/lean-pieces.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.LeanStill=1,tc.Speed.SteadyGlide=0${LPMORE:+,$LPMORE}"; r=$?
  rm -f "$O/months/$w.json" "$O/months/$v.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n.log" ] || { echo "    $n: no log"; return 1; }; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'tc.Speed.LeanStill set to .* (a step of the step player)' "$O/months/$n.log") times the switch was set by a step (3 is right), $(grep -a -c 'Steps: .* wheel ' "$O/months/$n.log") turns of the wheel (60 is right), heat at the end $("$TC/heat/heat" 2>/dev/null)"
  r=$(python3 -I "$b" "$O/months/$n.log" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of the switch: not marked, to be flown again"; c=1;; esac
  echo "    $n: the pictures to set side by side are in shots/$n. WORTH ASKING BRIAN if the longest frame of a ride falls from over 33 ms to under it in both twins; whether the switch goes on is the whole-game thread's to say with these lines"; return $c; }
# a held view beside the same view moving, one row a setting (held.py beside this script: what standing still saves of the chip's and the RHI thread's time)
heldtable() { local b; b="$(dirname "$0")/held.py"; [ -e "$b" ] || b="$D/tool/held.py"; [ -e "$1" ] || return 0
  if [ -e "$b" ]; then python3 -I "$b" "$1" | cut -c1-170 | head -24; else echo "    no held.py beside this script or in $D/tool: read the log in the speed thread"; fi; }
# the stop of a frame as a province falls (26 Dec; the whole-game thread's tc.Speed.BordersSquares: the borders laid by squares of country, only those near the
# province): Germany's war of September 1943 opened four times in one launch, 0, 1, 1, 0, Berlin from far held still with the borders and without them, then two
# months. bordersquares.py beside this script reads it. Its name first
borders() { local n="$1" r c=0 m=8 q=0 b p x='/^$/d' y='/^$/d' w=ger-1943-09-late-war; b="$(dirname "$0")/bordersquares.py"; [ -e "$b" ] || b="$D/tool/bordersquares.py"; [ -e "$b" ] || b="$T/speed_night/bordersquares.py"; mkdir -p "$O/months"
  [ -e "$b" ] && [ -e "$(dirname "$b")/piecesspread.py" ] || { echo "    $n: no bordersquares.py, or no piecesspread.py beside it, in this script's folder or in the night's tools"; return 1; }
  gunzip -c "$MONTHS/$w.json.gz" > "$O/months/$w.json" || return 1
  # (November and December, the rest of the table in parts, only in a game with the whole-game thread's tc.Speed.RestSpread; the turns of
  # its tc.Speed.PaintPatches, September 0, 1, 0, 1 and October 1, 0, 1, 0, only in a game with that)
  if has "tc.Speed.RestSpread" Campaign/CampaignPlayerController.cpp; then m=16; else x='/^# (the rest of the table: from here)$/,/^# (the rest of the table: to here)$/d'; fi
  if has "tc.Speed.PaintPatches" Campaign/CampaignMapActor.cpp; then q=1; else y='/tc\.Speed\.PaintPatches=/d'; fi
  sed -e "$x" -e "$y" "$MONTHS/borders-squares.steps.txt" > "$O/months/borders-squares.steps.txt" || return 1
  fly "$D/tool/timed.sh" "$n" 1320 take "-TheaterSteps=$O/months/borders-squares.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.BordersSquares=0,tc.Speed.SteadyGlide=0${BQMORE:+,$BQMORE}"; r=$?
  rm -f "$O/months/$w.json"; [ $r = 0 ] || c=$r; [ -e "$D/logs/$n.log" ] || { echo "    $n: no log"; return 1; }; cp "$D/logs/$n.log" "$O/months/"
  grep -a -E "Steps: .*(MISSING|NOT AS EXPECTED)" "$O/months/$n.log" | clean | cut -c1-200 | head -8
  echo "    $n: $(grep -a -c 'tc.Speed.BordersSquares set to .* (a step of the step player)' "$O/months/$n.log") times the switch was set by a step (3 is right), $(grep -a -c 'over endMonth' "$O/months/$n.log") months ended ($m is right), heat at the end $("$TC/heat/heat" 2>/dev/null)"
  r=$(python3 -I "$b" "$O/months/$n.log" | cut -c1-420); echo "$r"
  case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of the switch: not marked, to be flown again"; c=1;; esac
  if [ $q = 1 ]; then p="$(dirname "$b")/paintpatches.py"
    if [ -e "$p" ]; then r=$(python3 -I "$p" "$O/months/$n.log" | cut -c1-420); echo "$r"
      case "$r" in *"NO READING"*) echo "    $n: the launch told nothing of tc.Speed.PaintPatches: not marked, to be flown again"; c=1;; esac
      echo "    $n: for tc.Speed.PaintPatches set the last picture of September of the first opening beside the fourth's, and the second's beside the third's, and October's the same way: the same countries' colors, wash and stripes. WRONG would be a province in its old holder's color, a square edge in the paint, or stripes as strong in the snow as in summer. Right, and the switch's own mend: ground beside a siege a shade cleaner at 1"
    else echo "    $n: no paintpatches.py beside bordersquares.py: tc.Speed.PaintPatches took its turns, and the log in $O/months can still be read with it"; fi; fi
  echo "    $n: the pictures to set side by side are in shots/$n (Berlin from far, and after each month): WRONG would be a frontier missing, drawn twice, or left at its old place. WORTH ASKING BRIAN if the stops are gone or fewer in both twins and the draws stay under their bar; whether the switch goes on is the whole-game thread's to say with these lines. The same for tc.Speed.RestSpread: the last picture of a month must show the same table at 0 and at 1"; return $c; }
piece() { local n="$1"; case "$n" in
  speed-size-full|speed-size-small) if [ -e "$TICKET" ]; then once "$NOW$n" size_look "${n##*-}"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-size-tula) once "$NOW$n" size_ships;;
  speed-hold60-vin) mkdir -p "$O/holdpairs"; once "$NOW$n" turns "$n" 1.5 "-TheaterSteps=$S/vinnitsa.steps.txt" "$HOLD" -TheaterLookTimeHold=100,140 "-TheaterLookTimeStills=$O/holdpairs"
    grep -E "Whole look timing: view [0-9]+(, .*held still| held)" "$O/$n.log" 2>/dev/null | clean | cut -c1-240 | head -18; heldtable "$O/$n.log";;
  speed-lean-gen) if has "tc.Speed.LeanTracks" Campaign/TheaterSpeed.cpp; then once "$NOW$n" turns "$n" 1 "-TheaterSteps=$S/vinnitsa.steps.txt" "$LEAN"
    else out "$n" "this game has no tc.Speed.LeanTracks yet (d5f29d419 not built in)"; fi;;
  speed-leaves-vin) if has "tc.Speed.StillLeaves" Campaign/TheaterSpeed.cpp; then mkdir -p "$O/leafpairs"; once "$NOW$n" turns "$n" 2.5 "-TheaterSteps=$S/vinnitsa.steps.txt" "$LEAVES" -TheaterLookTimeHold=100,140 "-TheaterLookTimeStills=$O/leafpairs"
    grep -E "tc.Speed.StillLeaves turned" "$O/$n.log" 2>/dev/null | clean | cut -c1-200 | head -6; grep -E "Whole look timing: view [0-9]+(, .*held still| held)" "$O/$n.log" 2>/dev/null | clean | cut -c1-240 | head -18; heldtable "$O/$n.log"
    else out "$n" "this game has no tc.Speed.StillLeaves yet (cdde2506d not built in)"; fi;;
  speed-leaves-off|speed-leaves-on) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif has "tc.Speed.StillLeaves" Campaign/TheaterSpeed.cpp; then once "$NOW$n" leaves_look "${n##*-}"
    else out "$n" "this game has no tc.Speed.StillLeaves yet (cdde2506d not built in)"; fi;;
  speed-gear-vin) once "$NOW$n" gear;;
  speed-pipes-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL"; else once "$NOW$n" pipes "$n"; fi;;
  speed-pipes2-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL"; kept "$n" speed-pipes-vin
    else out "$n" "this game has no tc.Speed.WarmField yet"; fi;;
  speed-coldpipes-vin|speed-coldagain-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL,r.SceneColorFormat=1"; coldsaid "$n" 1
    [ "$n" != speed-coldagain-vin ] || kept "$n" speed-coldpipes-vin
    else out "$n" "this game has no tc.Speed.WarmField yet"; fi;;
  speed-coldwarm-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELL,r.SceneColorFormat=0"; coldsaid "$n" 0
    grep -a -E "Land battle: the opening hung" "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-420 | head -2
    else out "$n" "this game has no tc.Speed.WarmField yet"; fi;;
  speed-coldjobs-vin|speed-coldjobswarm-vin|speed-coldall-vin|speed-coldallwarm-vin) if has "Speed: shader jobs under way" Campaign/TheaterSpeed.cpp; then
      case "$n" in speed-coldjobs-vin) once "$NOW$n" coldjobs "$n" 0 -nomaterialshaderddc;; speed-coldjobswarm-vin) once "$NOW$n" coldjobs "$n" 1 -nomaterialshaderddc;;
        speed-coldall-vin) COLDLIMIT=2700 once "$NOW$n" coldjobs "$n" 0 -noshaderddc;; *) COLDLIMIT=2700 once "$NOW$n" coldjobs "$n" 1 -noshaderddc;; esac
    else out "$n" "this game has not the speed log's two lines on shader work (Campaign/ShaderSpell.h), without which the flight could not say whether it was cold"; fi;;
  speed-warm-vin) if has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELL"
    grep -a -E "Land battle: the opening hung" "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-420 | head -2
    else out "$n" "this game has no tc.Speed.WarmField yet"; fi;;
  speed-twins-vin) if has "tc.Speed.WarmTwins" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1,tc.Speed.WarmTwins=1$TELL"
    grep -a -E "Land battle: the opening('s shelf held| hung)" "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-900 | head -3
    else out "$n" "this game has no tc.Speed.WarmTwins yet (the speed thread's twins not built in)"; fi;;
  speed-crowns-vin) if ! has '"farcrowns"' Release2Ship.cpp; then out "$n" "this game has no row farcrowns yet (the land thread's 2ef102e5f not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif ! has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has no live switch $CROWNVAR for the far crowns: no price of them inside one launch"
    elif [ -e "$TICKET" ]; then once "$NOW$n" crownsvin "$n"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-woodshade-snow|speed-woodshade-nor) if ! has '"woodshade"' Release2Ship.cpp || ! has "tc.Battle.WoodShade" Battle/LandBattle.cpp; then out "$n" "this game has no row woodshade yet (the graphics thread's db6309bf3 not built in)"
    elif [ "$n" = speed-woodshade-nor ]; then once "$NOW$n" woodshade "$n" "$WOODSNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11
    elif [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    else mkdir -p "$O/eyes"; sed 's/"June 1944"/"January 1944"/' "$TICKET" > "$O/eyes/vinnitsa-january.json"
      if grep -q '"January 1944"' "$O/eyes/vinnitsa-january.json"; then once "$NOW$n" woodshade "$n" "$WOODSVIN" "-TheaterLandTicket=$O/eyes/vinnitsa-january.json"
      else out "$n" "the ticket at $TICKET names no \"June 1944\" to make January of"; fi; fi;;
  speed-fartrees-snow|speed-fartrees-vin|speed-fartrees-nor) if ! has "TheaterLandFarSolids" "$CROWNFILE"; then out "$n" "this game's far trees come in one kind (no -TheaterLandFarSolids: the graphics thread's 576f442dc not built in)"
    elif [ "$n" = speed-fartrees-nor ]; then once "$NOW$n" fartrees "$n" "$CROWNSNOR" -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"
    elif [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif [ "$n" = speed-fartrees-vin ]; then once "$NOW$n" fartrees "$n" "$FARTREESVIN" "-TheaterLandTicket=$TICKET" -TheaterLandSide=none
    else mkdir -p "$O/eyes"; sed 's/"June 1944"/"January 1944"/' "$TICKET" > "$O/eyes/vinnitsa-january.json"
      if grep -q '"January 1944"' "$O/eyes/vinnitsa-january.json"; then once "$NOW$n" fartrees "$n" "$FARTREESVIN" "-TheaterLandTicket=$O/eyes/vinnitsa-january.json" -TheaterLandSide=none
      else out "$n" "the ticket at $TICKET names no \"June 1944\" to make January of"; fi; fi;;
  speed-crowns-nor|speed-crowns-pro|speed-crowns2k-nor) if ! has '"farcrowns"' Release2Ship.cpp; then out "$n" "this game has no row farcrowns yet (the land thread's 2ef102e5f not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif ! has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has no live switch $CROWNVAR for the far crowns: speed-far1-nor, speed-far0-nor and speed-far2-nor fly in Normandy's place"
    elif [ "$n" = speed-crowns-pro ]; then once "$NOW$n" crowns "$n" prokhorovka-1943 "$CROWNSPRO"
    elif [ "$n" = speed-crowns2k-nor ]; then once "$NOW$n" crowns "$n" normandy-1944 "$CROWNSNOR" -TheaterLandFarTreesTo=2000
    else once "$NOW$n" crowns "$n" normandy-1944 "$CROWNSNOR"; fi;;
  speed-far1-nor|speed-far0-nor|speed-far2-nor) if ! has '"farcrowns"' Release2Ship.cpp; then out "$n" "this game has no row farcrowns yet (the land thread's 2ef102e5f not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has the live switch $CROWNVAR: speed-crowns-nor prices the far crowns inside one launch"
    elif [ "$n" = speed-far0-nor ]; then once "$NOW$n" fartrio "$n" normandy-1944 "$FARNOR" -TheaterR2Without=farcrowns speed-far1-nor speed-far0-nor speed-far2-nor
    else once "$NOW$n" fartrio "$n" normandy-1944 "$FARNOR" -TheaterR2With=farcrowns speed-far1-nor speed-far0-nor speed-far2-nor; fi;;
  speed-city1-kha|speed-city0-kha|speed-city2-kha|speed-cityparts-kha|speed-city1-war|speed-city0-war|speed-city2-war|speed-cityparts-war) cty="${n##*-}"; cityset "$cty"
    if ! has '"cityfar"' Release2Ship.cpp; then out "$n" "this game has no row cityfar yet (the land thread's ffcd42b0f not built in)"
    elif [ ! -e "$CITYTICKET" ]; then out "$n" "no ticket at $CITYTICKET (the land thread's land-fix/mac/tickets/$(basename "$CITYTICKET"))"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif [ "$n" = "speed-cityparts-$cty" ]; then if has "tc.Speed.ProbeNoShade" Campaign/TheaterSpeed.cpp && has '"CityRow2Holed"' Battle/LandCity.cpp; then once "$NOW$n" cityparts "$n"
      else out "$n" "this game has no tc.Speed.ProbeNoShade, or its city kit's parts are not named LandThing_City... any more"; fi
    elif [ "$n" = "speed-city0-$cty" ]; then once "$NOW$n" citytrio "$n" -TheaterR2Without=cityfar "speed-city1-$cty" "speed-city0-$cty" "speed-city2-$cty"
    else once "$NOW$n" citytrio "$n" -TheaterR2With=cityfar "speed-city1-$cty" "speed-city0-$cty" "speed-city2-$cty"; fi;;
  speed-shells-nor|speed-spikes-nor|speed-shells-pro|speed-spikes-pro) if ! has '"shellfilm"' Release2Ship.cpp; then out "$n" "this game has no row shellfilm yet (the land thread's 7876b38ce not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    else case "$n" in
      speed-shells-nor) once "$NOW$n" shellpair "$n" normandy-1944 "$SHELLSNOR" -TheaterR2With=shellfilm speed-spikes-nor;;
      speed-spikes-nor) once "$NOW$n" shellpair "$n" normandy-1944 "$SHELLSNOR" -TheaterR2Without=shellfilm speed-shells-nor;;
      speed-shells-pro) once "$NOW$n" shellpair "$n" prokhorovka-1943 "$SHELLSPRO" -TheaterR2With=shellfilm speed-spikes-pro;;
      *) once "$NOW$n" shellpair "$n" prokhorovka-1943 "$SHELLSPRO" -TheaterR2Without=shellfilm speed-shells-pro;; esac; fi;;
  speed-warmlean-vin) if ! has "tc.Speed.WarmField" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.WarmField yet"
    elif has "tc.Speed.LeanTracks" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELLSTILL,$LEANALL"
    grep -a -E "Land battle: (the opening hung|a still of the picture while the opening's shelf hangs)" "$O/gpu/$n.log" 2>/dev/null | clean | cut -c1-420 | head -3
    else out "$n" "this game has no tc.Speed.LeanTracks yet (d5f29d419 not built in)"; fi;;
  speed-wired-nor) once "$NOW$n" wired "$n";;
  speed-worldmoves) if ! has "tc.UI.WorldMoves" Campaign/CampaignPlayerController.cpp; then out "$n" "this game has no tc.UI.WorldMoves yet"
    elif ! grep -q "TC_HOST_MONTH_PROGRESS" "$P/Content/Rules/campaign-rules.js"; then out "$n" "these rules tell no count yet"
    elif [ ! -e "$MONTHS/month-wait.steps.txt" ]; then out "$n" "no month_wait folder beside this script or in $T/speed_night"; else once "$NOW$n" monthwait "$n" -TheaterWorldMoves; fi;;
  speed-townschanged) if ! has "tc.Speed.TownsChanged" Campaign/CampaignMapActor.cpp; then out "$n" "this game has no tc.Speed.TownsChanged yet (the whole-game thread's 3ed21c434 on claude/project-thread-9ilk9l, not built in)"
    elif [ ! -e "$OPENWAR/towns-changed.steps.txt" ] || [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no open_war and month_wait folders beside this script or in $T/speed_night"
    elif [ ! -e "$T/pacific_run/saves/usa-1942-03-landings-on.json.gz" ]; then out "$n" "this game's tree has no Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz, the war whose first month wrecks a works"; else once "$NOW$n" townschanged "$n"; fi;;
  speed-mapmesh-sea|speed-mapmesh-ger|speed-mapmesh-top) if ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has 'TEXT("TheaterTime=")' Campaign/CampaignPhotographer.cpp; then out "$n" "this game has no tc.Speed.ProbeHide or no timing rounds for the map"
    else case "$n" in *-sea) once "$NOW$n" mapmesh "$n" "@360,610:0.25";; *-top) if has "tc.Speed.MapRuns" Campaign/TheaterStillMesh.cpp; then once "$NOW$n" mapmesh "$n" "Berlin:1"; else out "$n" "this game has no tc.Speed.MapRuns"; fi;; *) once "$NOW$n" mapmesh "$n" "Berlin:0.45";; esac; fi;;
  speed-mapbill-mid|speed-mapbill-top|speed-mapbill-oldsea) if ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has 'TEXT("TheaterTime=")' Campaign/CampaignPhotographer.cpp; then out "$n" "this game has no tc.Speed.ProbeHide or no timing rounds for the map"
    else case "$n" in *-mid) once "$NOW$n" mapbill "$n" "Berlin:0.45";; *-top) once "$NOW$n" mapbill "$n" "Berlin:1";; *) if has '"truesea"' Release2Ship.cpp; then once "$NOW$n" mapbill "$n" "Berlin:1" -TheaterR2Without=truesea; else out "$n" "this game has no row truesea: speed-mapbill-top is the old sea already"; fi;; esac; fi;;
  speed-tornbill-pro|speed-tornbill-nor) if ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the probe and the thinned stills together yet"
    elif [ "$n" = speed-tornbill-nor ]; then once "$NOW$n" tornbill "$n" "$TORNNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11
    else once "$NOW$n" tornbill "$n" "$TORNPRO" -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17; fi;;
  speed-onedepthmake-nor|speed-onedepth-nor) if ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the placed eyes' thinned stills yet"
    elif [ "$n" = speed-onedepthmake-nor ]; then once "$NOW$n" onedepthmake "$n"; else once "$NOW$n" onedepth "$n"; fi;;
  speed-beet-nor|speed-beet-vin) if ! has '"beetrows"' Release2Ship.cpp; then out "$n" "this game has no row beetrows yet (the land thread's, in the update of Saturday 26 December)"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the probe and the thinned stills together yet"
    elif [ "$n" = speed-beet-nor ]; then once "$NOW$n" beetturns "$n" "$BEETNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11
    elif [ -e "$TICKET" ]; then once "$NOW$n" beetturns "$n" "$BEETVIN" "-TheaterLandTicket=$TICKET"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-continueahead) if ! has "tc.Speed.ContinueAhead" Campaign/CampaignSession.cpp; then out "$n" "this game has no tc.Speed.ContinueAhead yet (the whole-game thread's 4e1a3c39d on claude/project-thread-an58ml, not built in)"
    elif [ ! -e "$CONTAHEAD/continue-ahead.steps.txt" ] || [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no continue_ahead or month_wait folder beside this script or in $T/speed_night"; else once "$NOW$n" continueahead "$n"; fi;;
  speed-rowsfirst) if ! has "tc.Speed.RowsFirst" Campaign/CampaignSession.cpp; then out "$n" "this game has no tc.Speed.RowsFirst yet (the whole-game thread's a1a602cd6, bundle after-5-rows-first, not built in)"
    elif [ ! -e "$ROWSF/rows-first.steps.txt" ]; then out "$n" "no rows_first folder beside this script or in $T/speed_night"; else once "$NOW$n" rowsfirst "$n"; fi;;
  speed-openwar) if ! has "tc.Speed.LandQuick" Campaign/CampaignMapActor.cpp || ! has "tc.Speed.PressAside" Campaign/CampaignPlayerController.cpp; then out "$n" "this game has not the whole-game thread's five switches yet (87a8458f8 not built in)"
    elif [ ! -e "$OPENWAR/open-war.steps.txt" ] || [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no open_war and month_wait folders beside this script or in $T/speed_night"; else once "$NOW$n" openwar "$n"; fi;;
  speed-landopen) if has "tc.Speed.StraightCloth" Campaign/TheaterSpeed.cpp && has "tc.Speed.BattleCard" Campaign/TheaterSpeed.cpp; then once "$NOW$n" landopen "$n"; else out "$n" "this game has not the two switches yet (tc.Speed.StraightCloth, tc.Speed.BattleCard)"; fi;;
  speed-pictures) if has "TheaterPicturesAhead" Campaign/PicturesAhead.cpp; then once "$NOW$n" pictures "$n"; else out "$n" "this game does not know -TheaterPicturesAhead yet"; fi;;
  speed-groundstop) if ! has "tc.Speed.QuietModel" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.QuietModel"
    elif [ ! -e "$GROUND/ground-stop.steps.txt" ]; then out "$n" "no ground_stop folder beside this script or in $T/speed_night"; else once "$NOW$n" groundstop "$n"; fi;;
  speed-bladesnear-cha|speed-bladeslook-cha) if ! has "tc.Speed.BladesNear" Battle/LandBladesNear.cpp; then out "$n" "this game has no tc.Speed.BladesNear yet (the thread Improve graphics while cutting waste, cf49d1734 on claude/project-thread-5fwj7q, not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp || ! has "placed eye %02d rides to" Battle/LandBattle.cpp; then out "$n" "this game has not the thinned stills of a placed eye, or no riding eye, yet"
    elif ! has '"rice"' Release2Ship.cpp || ! has '"thickgrass"' Release2Ship.cpp; then out "$n" "this game has no rows rice and thickgrass: no rice with single blades to price"
    elif [ ! -e "$S/$BLADESTICKET" ]; then out "$n" "no ticket at $S/$BLADESTICKET (the land thread's rice ticket of Changsha in June: land-fix/mac/tickets/china-june.json in the project's shared folder)"
    elif [ "$n" = speed-bladesnear-cha ]; then once "$NOW$n" bladesnear "$n" rice "$BLADESEYES" "-TheaterLandTicket=$S/$BLADESTICKET" "$BLADESROWS"
    else once "$NOW$n" bladeslook "$n" rice "$BLADESLOOK" "-TheaterLandTicket=$S/$BLADESTICKET" "$BLADESROWS"; fi;;
  speed-cornnear-pro|speed-cornlook-pro) if ! has "tc.Speed.BladesNear" Battle/LandBladesNear.cpp || ! grep -rqs "unshadowed meshes given their" "$P/Source/TheaterCommand/Battle"; then out "$n" "this game does not thin the corn with tc.Speed.BladesNear yet (the switch's second half, e807f212e on claude/project-thread-rwqi9j, not built in: cf49d1734 has the rice alone)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp || ! has "placed eye %02d rides to" Battle/LandBattle.cpp; then out "$n" "this game has not the thinned stills of a placed eye, or no riding eye, yet"
    elif ! has '"thickgrass"' Release2Ship.cpp; then out "$n" "this game has no row thickgrass: no corn with single blades to price"
    elif [ "$n" = speed-cornnear-pro ]; then once "$NOW$n" bladesnear "$n" corn "$CORNNEAREYES" -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 "-TheaterLandScript={OUT}" -TheaterR2With=thickgrass
    else once "$NOW$n" bladeslook "$n" corn "$CORNLOOK" -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 "-TheaterLandScript={OUT}" -TheaterR2With=thickgrass; fi;;
  speed-drops-rain|speed-drops-snow) if ! has "TheaterLandFallWhole" Battle/LandBattleWeather.cpp; then out "$n" "this game's falling drops are not cut yet (no -TheaterLandFallWhole: the thread Improve graphics while cutting waste, cf49d1734 on claude/project-thread-5fwj7q, not built in)"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has no tc.Speed.ProbeHide, or not the thinned stills of a placed eye, yet"
    elif [ "$n" = speed-drops-rain ]; then if [ -e "$TICKET" ]; then once "$NOW$n" fallturns "$n" "$TICKET" rain,0.45 "$FALLRAINEYE"; else out "$n" "no ticket at $TICKET"; fi
    elif [ -e "$S/orel-january.json" ]; then once "$NOW$n" fallturns "$n" "$S/orel-january.json" snow,0.35 "$FALLSNOWEYE"; else out "$n" "no ticket at $S/orel-january.json"; fi;;
  speed-snowmud-orel|speed-snowthaw-orel|speed-snowbare-orel) if ! has "tc.Speed.ProbePaint" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.ProbePaint yet (the speed thread's commit of 25 December on claude/project-thread-ui9xg3 not built in)"
    elif ! has '"snowmud"' Release2Ship.cpp; then out "$n" "this game has no row snowmud yet (the land thread's 9ff588922 on claude/project-thread-96pic9 not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif [ ! -e "$S/orel-january.json" ]; then out "$n" "no ticket at $S/orel-january.json"
    elif [ "$n" = speed-snowmud-orel ]; then BESIDE="" once "$NOW$n" paintturns "$n" "$S/orel-january.json" -TheaterR2With=snowmud
    elif [ "$n" = speed-snowbare-orel ]; then BESIDE=""; [ -e "$O/eyes/speed-snowmud-orel.log" ] && BESIDE="$O/eyes/speed-snowmud-orel.log"; SNOWBARE=1 once "$NOW$n" paintturns "$n" "$S/orel-january.json" -TheaterR2Without=snowmud
    else mkdir -p "$O/eyes"; sed 's/"January 1943"/"April 1943"/' "$S/orel-january.json" > "$O/eyes/orel-april.json"
      if grep -q '"April 1943"' "$O/eyes/orel-april.json" && ! grep -q '"January 1943"' "$O/eyes/orel-april.json"; then BESIDE="" once "$NOW$n" paintturns "$n" "$O/eyes/orel-april.json" -TheaterR2With=snowmud
      else out "$n" "the ticket at $S/orel-january.json names no \"January 1943\" to make April of"; fi; fi;;
  speed-rulesahead) if ! has "tc.Speed.RulesAhead" Campaign/CampaignSession.cpp; then out "$n" "this game has no tc.Speed.RulesAhead yet (the whole-game thread's a942dbfd4 on claude/project-thread-9ilk9l, not built in)"
    elif [ ! -e "$AHEAD/ground-ahead.steps.txt" ]; then out "$n" "no ground_ahead folder beside this script or in $T/speed_night"; else once "$NOW$n" rulesahead "$n"; fi;;
  speed-farholes-pro|speed-farholes-nor|speed-farholes-ride|speed-farholes-snow|speed-farholes-city|speed-farholes-dusk) if ! has "tc.Speed.FarHolesBare" Battle/LandCraterFar.cpp; then out "$n" "this game has no tc.Speed.FarHolesBare yet (the thread Improve graphics while cutting waste, 7d6064646 on claude/project-thread-5fwj7q, not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the thinned stills of a placed eye yet"
    elif [ "$n" = speed-farholes-ride ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESRIDE" 1 420 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17
    elif [ "$n" = speed-farholes-snow ]; then if [ -e "$S/orel-january.json" ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESSNOW" 5 480 "-TheaterLandTicket=$S/orel-january.json"; else out "$n" "no ticket at $S/orel-january.json"; fi
    elif [ "$n" = speed-farholes-city ]; then if [ -e "$S/kharkov-city-july.json" ]; then once "$NOW$n" farholeslook "$n" "$FARHOLESCITY" 5 540 "-TheaterLandTicket=$S/kharkov-city-july.json"; else out "$n" "no ticket at $S/kharkov-city-july.json"; fi
    elif [ "$n" = speed-farholes-dusk ]; then if has "TheaterLandHour=" Battle/LandBattle.cpp && has '"hours"' Release2Ship.cpp && has '"longshadows"' Release2Ship.cpp; then
        FHLOWSUN=1 once "$NOW$n" farholeslook "$n" "$FARHOLESDUSK" 5 420 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandHour=19 -TheaterR2With=hours,longshadows
      else out "$n" "this game has no -TheaterLandHour=, or no rows hours and longshadows: an evening's sun without its own light leaves the ground nearly black"; fi
    elif [ "$n" = speed-farholes-nor ]; then once "$NOW$n" farholes "$n" "$FARHOLESNOR" 500 -TheaterLandLive=normandy-1944 -TheaterLandSeed=11
    else once "$NOW$n" farholes "$n" "$FARHOLESPRO" 560 -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17; fi;;
  speed-keepships) if ! has "tc.Speed.KeepShips" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.KeepShips (the map graphics thread's 08ede14fc on claude/project-thread-e1kzau)"
    elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has '"watched"' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game's step player has no set step or no watched month (the speed thread's branch)"
    elif [ ! -e "$MONTHS/keep-ships.steps.txt" ]; then out "$n" "no keep-ships.steps.txt in the month_wait folder beside this script or in $T/speed_night"
    elif [ ! -e "$T/pacific_run/saves/usa-1942-03-landings-on.json.gz" ]; then out "$n" "this game's tree has no Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz, the war with the fleets"
    elif [ ! -e "$MONTHS/sui-1944-03-late-war.json.gz" ]; then out "$n" "no sui-1944-03-late-war.json.gz in the month_wait folder: the war opened between two blocks"; else once "$NOW$n" keepships "$n"; fi;;
  speed-deckplanes) if ! has "tc.Speed.DeckPlanes" Campaign/CampaignMiniatures.cpp; then out "$n" "this game has no tc.Speed.DeckPlanes (the graphics thread's ae0a44dfa on claude/project-thread-rwqi9j)"
    elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has '"watched"' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game's step player has no set step or no watched month (the speed thread's branch)"
    elif [ ! -e "$MONTHS/deck-planes.steps.txt" ]; then out "$n" "no deck-planes.steps.txt in the month_wait folder beside this script or in $T/speed_night"
    elif [ ! -e "$T/pacific_run/saves/usa-1942-03-landings-on.json.gz" ]; then out "$n" "this game's tree has no Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz, the war with the fleets"
    elif [ ! -e "$MONTHS/sui-1944-03-late-war.json.gz" ]; then out "$n" "no sui-1944-03-late-war.json.gz in the month_wait folder: the war opened between two blocks"; else once "$NOW$n" deckplanes "$n"; fi;;
  speed-borders) if ! has "tc.Speed.BordersSquares" Campaign/CampaignMapActor.cpp; then out "$n" "this game has no tc.Speed.BordersSquares (the whole-game thread's 32c3c4103 on claude/project-thread-an58ml)"
    elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has '"watched"' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game's step player has no set step or no watched month (the speed thread's branch)"
    elif [ ! -e "$MONTHS/borders-squares.steps.txt" ]; then out "$n" "no borders-squares.steps.txt in the month_wait folder beside this script or in $T/speed_night"
    elif [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no ger-1943-09-late-war.json.gz in the month_wait folder: the war in which the provinces fall"
    else once "$NOW$n" borders "$n"; fi;;
  speed-leanpieces) if ! has "LeanPieceKinds" Campaign/TheaterStillMesh.cpp; then out "$n" "this game's tc.Speed.LeanStill has no value 2 (the whole-game thread's 0c9abdac7 on claude/project-thread-an58ml)"
    elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has 'TEXT("wheel")' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game's step player has no set step or no wheel (the speed thread's branch)"
    elif [ ! -e "$MONTHS/lean-pieces.steps.txt" ]; then out "$n" "no lean-pieces.steps.txt in the month_wait folder beside this script or in $T/speed_night"
    elif [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ] || [ ! -e "$MONTHS/sui-1944-03-late-war.json.gz" ]; then out "$n" "no ger-1943-09-late-war.json.gz or no sui-1944-03-late-war.json.gz in the month_wait folder: the war, and the one opened between two blocks"
    else once "$NOW$n" leanpieces "$n"; fi;;
  speed-piecesspread) if ! has "tc.Speed.PiecesSpread" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.PiecesSpread (the map graphics thread's cb2666cd7 on claude/project-thread-e1kzau)"
    elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has '"watched"' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game's step player has no set step or no watched month (the speed thread's branch)"
    elif [ ! -e "$MONTHS/pieces-spread.steps.txt" ] || [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no pieces-spread.steps.txt or saved war in the month_wait folder beside this script or in $T/speed_night"; else once "$NOW$n" piecesspread "$n"; fi;;
  speed-quickstart) if [ ! -e "${QSTREE:-$P}/Tools/quick_start/fresh.sh" ]; then out "$n" "no Tools/quick_start in ${QSTREE:-$P} (the whole-game thread's 4bd265d1c on claude/project-thread-9ilk9l)"; else once "$NOW$n" quickstart "$n"; fi;;
  speed-calmtour) if ! has "tc.Speed.SteadyGlide" Campaign/TheaterSpeed.cpp || ! has '"watched"' Campaign/CampaignStepPlayer.cpp; then out "$n" "this game has no tc.Speed.SteadyGlide, or its step player no watched month"
    elif [ ! -e "$MONTHS/calm-tour.steps.txt" ] || [ ! -e "$MONTHS/ger-1943-09-late-war.json.gz" ]; then out "$n" "no calm-tour.steps.txt or saved war in the month_wait folder beside this script or in $T/speed_night"; else once "$NOW$n" calmtour "$n"; fi;;
  speed-launchtrim) if [ ! -e "$TRIM/trimwords.py" ] || [ ! -e "$TRIM/trimread.py" ]; then out "$n" "this game's tree has no Tools/launch_trim yet (the whole-game thread's 8cd7f0c8b on claude/project-thread-9ilk9l)"
    elif [ ! -e "$AHEAD/ground-ahead.steps.txt" ]; then out "$n" "no ground_ahead folder beside this script or in $T/speed_night"; else once "$NOW$n" launchtrim "$n"; fi;;
  speed-groundahead) if ! has "tc.Speed.GroundAhead" Campaign/GroundAhead.cpp && ! has "tc.Speed.AssetsAhead" LaunchAhead.cpp; then out "$n" "this game has neither tc.Speed.GroundAhead nor tc.Speed.AssetsAhead of the whole-game thread yet (0db98f449, 4aef2c6ca not built in)"
    elif [ ! -e "$AHEAD/ground-ahead.steps.txt" ]; then out "$n" "no ground_ahead folder beside this script or in $T/speed_night"; else once "$NOW$n" groundahead "$n"; fi;;
  speed-monthwait) if [ -e "$MONTHS/month-wait.steps.txt" ]; then once "$NOW$n" monthwait "$n"; else out "$n" "no month_wait folder beside this script or in $T/speed_night"; fi;;
  speed-monthwait-calm) if [ -e "$MONTHS/month-wait.steps.txt" ]; then once "$NOW$n" monthwait "$n" -TheaterSet=t.MaxFPS=30; else out "$n" "no month_wait folder beside this script or in $T/speed_night"; fi;;
  speed-months-jsc) if [ -e "$MONTHS/months.py" ]; then once "$NOW$n" python3 -I "$MONTHS/months.py" "$P" "$O/months" 420; echo "    $n: heat at the end $("$TC/heat/heat" 2>/dev/null)"; else out "$n" "no month_wait folder beside this script or in $T/speed_night"; fi;;
  speed-own-nor) if has "tc.Speed.TidyBattle" Campaign/TheaterSpeed.cpp; then once "$NOW$n" own "$n"; else out "$n" "this game has no tc.Speed.TidyBattle yet"; fi;;
  speed-ownfilm-vin) if ! has "tc.Speed.PictureSizes" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.PictureSizes yet"
    elif [ -e "$TICKET" ]; then once "$NOW$n" ownfilm "$n"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-wiredbill-nor) once "$NOW$n" wired "$n" bill;;
  speed-leanstill-nor) if has "tc.Speed.LeanStill" Campaign/TheaterStillMesh.cpp; then once "$NOW$n" leanstill "$n"; else out "$n" "this game has no tc.Speed.LeanStill yet (the whole-game thread's 95f81118f not built in)"; fi;;
  speed-straight-nor) if has "tc.Speed.StraightMesh" Campaign/TheaterSpeed.cpp; then once "$NOW$n" straight; else out "$n" "this game has no tc.Speed.StraightMesh yet (ded03c5f7 not built in)"; fi;;
  speed-hidden-nor) if has "TheaterLookTimeHold" Look/WholeLook.cpp; then once "$NOW$n" hidden; else out "$n" "this game cannot hold a view under each setting yet (-TheaterLookTimeHold)"; fi;;
  speed-looks-tula) once "$NOW$n" turns "$n" 1 "-TheaterSteps=$S/tula.steps.txt" "$LOOKS";;
  speed-film-vin) if [ -e "$TICKET" ]; then once "$NOW$n" film "$n" 1 420 -TheaterLookTimeHold=30,80,130 "-TheaterLookTimeStills=$O/filmpairs" "$FILM"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-filmkinds-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then once "$NOW$n" film "$n" 2 330 "$FILMKINDS"; grep -E "Speed probe: " "$O/$n.log" 2>/dev/null | clean | cut -c1-200 | head -16
    else out "$n" "this game has no tc.Speed.ProbeHide yet (414f0bc75 not built in)"; fi;;
  speed-lean-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif has "tc.Speed.LeanTracks" Campaign/TheaterSpeed.cpp; then once "$NOW$n" film "$n" 1 420 "$LEAN"
    else out "$n" "this game has no tc.Speed.LeanTracks yet (d5f29d419 not built in)"; fi;;
  speed-kinds-vin) if has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then once "$NOW$n" turns "$n" 2.5 "-TheaterSteps=$S/vinnitsa.steps.txt" "$KINDS"; grep -E "Speed probe: " "$O/$n.log" 2>/dev/null | clean | cut -c1-200 | head -12
    else out "$n" "this game has no tc.Speed.ProbeHide yet (414f0bc75 not built in)"; fi;;
  speed-fars-vin) if has "tc.Speed.FarShade" Campaign/TheaterSpeed.cpp && has "FLandCrowd::HeldTick" Battle/LandCrowd.cpp; then once "$NOW$n" fars
    else out "$n" "this game has no tc.Speed.FarShade with its paused turn yet (2522c9076 and 1ced09fbe not built in)"; fi;;
  speed-gpu-vin) once "$NOW$n" price vin-gpu "-TheaterSteps=$S/vinnitsa.steps.txt";;
  speed-turnbill-vin) once "$NOW$n" bills "$n" 1 "$TURNBILL";;
  speed-kindbill-vin) if has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then once "$NOW$n" bills "$n" 2 "$KINDBILL"; else out "$n" "this game has no tc.Speed.ProbeHide yet (414f0bc75 not built in)"; fi;;
  speed-shade-vin) once "$NOW$n" turns "$n" 1 "-TheaterSteps=$S/vinnitsa.steps.txt" "$SHADES";;
  speed-parts-nor) once "$NOW$n" turns "$n" 2.5 -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" "$PARTSN";;
  speed-trim-stills) once "$NOW$n" stills;;
  speed-gpu-tula) once "$NOW$n" price tula-gpu "-TheaterSteps=$S/tula.steps.txt";;
  speed-gpu-samar) once "$NOW$n" seabill;;
  speed-gpu-oahu) if [ -e "$P/Content/Data/AirBattles/oahu.json" ]; then once "$NOW$n" airbill; else out "$n" "this game has no Content/Data/AirBattles/oahu.json"; fi;;
  speed-parts-oahu|speed-parts-samar) if ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n" "this game's timing turns begin only on a land battle's field (no -TheaterLookTimeFrom= in Look/WholeLook.cpp)"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.ProbeHide"
    elif [ "$n" = speed-parts-samar ]; then once "$NOW$n" partsbill "$n" 11000 1 1.5 -TheaterSeaBattle=samar "-TheaterSeaBattleShots={OUT}" "$SAMARPARTS$(tight)$(plain)"
    elif [ ! -e "$P/Content/Data/AirBattles/oahu.json" ]; then out "$n" "this game has no Content/Data/AirBattles/oahu.json"
    else once "$NOW$n" partsbill "$n" 16000 1.5 2 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A "$OAHUPARTS$(tight)"; fi;;
  speed-airsky-oahu|speed-airsky-bremen|speed-airsky-whole) if ! has "tc.Speed.AirSkyOnce" Battle/AirBattleSkyLean.cpp || ! has "tc.Speed.AirSkyTrim" Battle/AirBattleSkyLean.cpp; then out "$n" "this game has not the air battles' cloud cuts yet (the graphics thread's cc3d4f215 on claude/project-thread-5fwj7q, not built in)"
    elif ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n" "this game's timing turns begin only on a land battle's field (no -TheaterLookTimeFrom= in Look/WholeLook.cpp)"
    elif [ "$n" != speed-airsky-oahu ] && [ ! -e "$P/Content/Data/AirBattles/bremen-b17.json" ]; then out "$n" "this game has no Content/Data/AirBattles/bremen-b17.json"
    elif [ "$n" = speed-airsky-whole ]; then once "$NOW$n" airskywhole "$n"
    elif [ "$n" = speed-airsky-bremen ]; then once "$NOW$n" airsky "$n" 60,180 -TheaterAirBattle=bremen-b17
    elif [ ! -e "$P/Content/Data/AirBattles/oahu.json" ]; then out "$n" "this game has no Content/Data/AirBattles/oahu.json"
    else once "$NOW$n" airsky "$n" 45,150 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A; fi;;
  speed-plainsea-oahu|speed-plainsea-midway) if ! has "tc.Speed.PlainSea" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.PlainSea yet (the graphics thread's 4c43fb387 on claude/project-thread-rwqi9j)"
    elif ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n" "this game's timing turns begin only on a land battle's field (no -TheaterLookTimeFrom= in Look/WholeLook.cpp)"
    elif [ "$n" = speed-plainsea-midway ] && [ ! -e "$P/Content/Data/AirBattles/midway-fleet.json" ]; then out "$n" "this game has no Content/Data/AirBattles/midway-fleet.json"
    elif [ "$n" = speed-plainsea-midway ]; then once "$NOW$n" plainsea "$n" 45,150 -TheaterAirBattle=midway-fleet "-TheaterAirBattleShots={OUT}"
    elif [ ! -e "$P/Content/Data/AirBattles/oahu.json" ]; then out "$n" "this game has no Content/Data/AirBattles/oahu.json"
    else once "$NOW$n" plainsea "$n" 45,150 -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A; fi;;
  speed-seaturns) if ! has "tc.Speed.SeaAside" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.SeaAside yet (65202d7a5 on claude/project-thread-1nb7sz)"
    elif ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n" "this game's timing turns begin only on a land battle's field (no -TheaterLookTimeFrom= in Look/WholeLook.cpp)"
    elif [ ! -e "$P/Content/Data/SeaBattles/two-lines.json" ]; then out "$n" "this game has no Content/Data/SeaBattles/two-lines.json"
    else once "$NOW$n" seaturns "$n"; fi;;
  speed-quickplanes) if has '"tc.Speed.QuickPlanes"' Battle/AirHull.cpp; then once "$NOW$n" quickplanes "$n"; else out "$n" "this game has no tc.Speed.QuickPlanes yet (the thread Continue making the whole game faster, 783a09b4e)"; fi;;
  speed-allsame-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif ! has "tc.Speed.LeanTracks" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.LeanTracks yet (d5f29d419 not built in)"
    else set="all:tc.Speed.LeanTracks=1"; for v in StraightMesh SettleAhead LeanPuffs BriskPuffs PuffsCores NewsCores; do if has "\"tc.Speed.$v\"" Campaign/TheaterSpeed.cpp; then set="$set,tc.Speed.$v=1"; fi; done
      once "$NOW$n" allsame "$n" "$set"; fi;;
  speed-brisk-bremen|speed-brisk-vin) if ! has "tc.Speed.BriskPuffs" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.BriskPuffs yet"
    elif [ "$n" = speed-brisk-vin ]; then once "$NOW$n" jobturns "$n" 660 brisk:tc.Speed.BriskPuffs=1 "-TheaterSteps=$S/vinnitsa.steps.txt"
    elif ! has "TheaterLookTimeFrom=" Look/WholeLook.cpp; then out "$n" "this game's timing turns begin only on a land battle's field (no -TheaterLookTimeFrom= in Look/WholeLook.cpp)"
    elif [ ! -e "$P/Content/Data/AirBattles/bremen-b17.json" ]; then out "$n" "this game has no Content/Data/AirBattles/bremen-b17.json"
    else set="brisk:tc.Speed.BriskPuffs=1"; if has "tc.Speed.PuffsCores" Campaign/TheaterSpeed.cpp; then set="$set|cores:tc.Speed.BriskPuffs=1,tc.Speed.PuffsCores=1|all:tc.Speed.BriskPuffs=1,tc.Speed.PuffsCores=1,tc.Speed.LeanPuffs=1,tc.Speed.HoldAway=1"; fi
      THICK=--over=EffectsKitOnWorker:4 JOBSOF="EffectsKitOnWorker EffectsWait EffectsSend AirTick AirShow AirEffects AirDraw AirSky MapUpdate" \
        once "$NOW$n" jobturns "$n" 470 "$set" -TheaterAirBattle=bremen-b17 -TheaterLookTimeFrom=25; stutters "$n"; fi;;
  speed-parts-tula) once "$NOW$n" turns "$n" 2.5 "-TheaterSteps=$S/tula.steps.txt" "$PARTS";;
  speed-trims-vin) once "$NOW$n" turns "$n" 1 "-TheaterSteps=$S/vinnitsa.steps.txt" "$TRIMS";;
  speed-prints-vin|speed-marks-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.ProbeHide yet (414f0bc75 not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif [ "$n" = speed-marks-vin ]; then BESIDE=""; [ -e "$O/eyes/speed-prints-vin.log" ] && BESIDE="$O/eyes/speed-prints-vin.log"; once "$NOW$n" eyeturns "$n" "$MARKSEYE" "$MARKS"
    elif has '"trackprints"' Release2Ship.cpp; then BESIDE=""; once "$NOW$n" eyeturns "$n" "$MARKSEYE" "$MARKS" -TheaterR2With=trackprints
      [ ! -e "$O/eyes/$n.log" ] || grep -q "the vehicles' marks as real prints" "$O/eyes/$n.log" || echo "    $n: THE PRINTS WERE NOT DRAWN (the log has no 'the vehicles' marks as real prints': M_LandTracks not built?): this reading is of the painted bands"
    else out "$n" "this game has no row trackprints yet (the land thread's ebc19edd9 not built in)"; fi;;
  speed-walls-vin|speed-houses-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.ProbeHide yet (414f0bc75 not built in)"
    elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game's placed eyes take a still every second (no -TheaterLandEyesEvery: f63e2859d not built in)"
    elif ! has 'TEXT("LandBuilt")' Battle/LandBattle.cpp; then out "$n" "this game's sheds, walls and bridges have no name of their own for the probe (the land thread's 845451788 not built in)"
    elif [ "$n" = speed-houses-vin ]; then BESIDE=""; [ -e "$O/eyes/speed-walls-vin.log" ] && BESIDE="$O/eyes/speed-walls-vin.log"; once "$NOW$n" eyeturns "$n" "$WALLSEYE" "$WALLS"
    elif has '"wallwork"' Release2Ship.cpp; then BESIDE=""; once "$NOW$n" eyeturns "$n" "$WALLSEYE" "$WALLS" -TheaterR2With=wallwork
      [ ! -e "$O/eyes/$n.log" ] || grep -q 'in stone, limewash, slate and wood ("wallwork")' "$O/eyes/$n.log" || echo "    $n: THE NEW SURFACE WAS NOT DRAWN (the log has no 'in stone, limewash, slate and wood (\"wallwork\")': M_LandWall not built?): this reading is of the smooth paint"
    else out "$n" "this game has no row wallwork yet (the land thread's 003c3f670 not built in)"; fi;;
  speed-lookswith-vin|speed-looksbare-vin) if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp || ! has 'TEXT("LandBuilt")' Battle/LandBattle.cpp; then out "$n" "this game has not the probe, the thinned stills and the buildings' name together yet"
    elif ! has '"fieldrows"' Release2Ship.cpp || ! has '"riverwater"' Release2Ship.cpp || ! has '"trackprints"' Release2Ship.cpp; then out "$n" "this game has not the six looks yet (the land thread's rows of 24 December)"
    elif [ "$n" = speed-looksbare-vin ]; then once "$NOW$n" looksturns "$n" "-TheaterR2Without=$LOOKSROWS"; else once "$NOW$n" looksturns "$n" "-TheaterR2With=$LOOKSROWS"; fi;;
  speed-cornwith-pro|speed-cornbare-pro) if ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the probe and the thinned stills together yet"
    elif ! has '"thickgrass"' Release2Ship.cpp; then out "$n" "this game has no row thickgrass yet (the land thread's thick grass and standing corn)"
    elif [ "$n" = speed-cornbare-pro ]; then once "$NOW$n" cornturns "$n" "-TheaterR2Without=thickgrass"; else once "$NOW$n" cornturns "$n" "-TheaterR2With=thickgrass"; fi;;
  speed-plainmen-vin|speed-plainmen-nor|speed-plainmen-ride) if ! has "tc.Speed.PlainMen" Battle/LandClothPlain.cpp; then out "$n" "this game has no tc.Speed.PlainMen yet (the thread Improve graphics while cutting waste, aadd76e7c on claude/project-thread-5fwj7q, not built in)"
    elif [ "$n" = speed-plainmen-ride ]; then once "$NOW$n" plainride "$n"
    elif [ "$n" = speed-plainmen-nor ]; then once "$NOW$n" plainmen "$n" "$PLAINNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11
    elif [ -e "$TICKET" ]; then once "$NOW$n" plainmen "$n" "$PLAINVIN" "-TheaterLandTicket=$TICKET"; else out "$n" "no ticket at $TICKET"; fi;;
  speed-grandwar-pro|speed-grandworst-pro|speed-grandfires-pro) if ! has '"farfront"' Release2Ship.cpp || ! has '"battlesmoke"' Release2Ship.cpp || ! has 'TEXT("LandBanks")' Battle/LandBattleWar.cpp; then out "$n" "this game has not the rows farfront and battlesmoke yet (the thread Make land battles grand and epic, claude/project-thread-5feua7, not built in)"
    elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp || ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n" "this game has not the probe and the thinned stills yet"
    elif [ "$n" = speed-grandworst-pro ]; then once "$NOW$n" grandwar "$n" "$GRANDWORST" --worst
    elif [ "$n" = speed-grandfires-pro ]; then if has '"fieldfires"' Release2Ship.cpp && has 'TEXT("LandFieldFires")' Battle/LandBattleWar.cpp; then once "$NOW$n" grandwar "$n" "$GRANDFIRES" --fires farfront,battlesmoke,fieldfires "$FIRETURNS" 20; else out "$n" "this game has not the row fieldfires yet (the same thread, 579efddc9)"; fi
    else once "$NOW$n" grandwar "$n"; fi;;
  speed-fastbattle) if ! has "tc.Speed.EasePace" Campaign/TheaterSpeed.cpp || ! has "tc.Speed.WideStride" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.EasePace and tc.Speed.WideStride yet (claude/project-thread-1nb7sz, 26 December)"
    elif ! grep -q "wide(stride)" "$P/Content/Rules/land-rules.js" 2>/dev/null; then out "$n" "this game's land rules (Content/Rules/land-rules.js) do not know the wide stride yet: Tools/build_land_rules.sh"
    elif [ ! -e "$FASTDIR/bryansk-1941-10.json" ]; then out "$n" "no ticket at $FASTDIR/bryansk-1941-10.json"
    else once "$NOW$n" fastbattle "$n"; fi;;
  *) echo "[$(date +%T)] $n: NO SUCH PIECE";; esac; }
[ $# -gt 0 ] || set -- speed-size-tula speed-crowns-nor speed-far1-nor speed-far0-nor speed-far2-nor speed-hold60-vin speed-wired-nor speed-own-nor speed-leanstill-nor speed-pipes-vin speed-warm-vin speed-twins-vin speed-lean-vin speed-lean-gen speed-warmlean-vin speed-shells-nor speed-spikes-nor speed-shells-pro speed-spikes-pro speed-leaves-vin speed-crowns-pro speed-city1-kha speed-city0-kha speed-city2-kha speed-cityparts-kha speed-straight-nor speed-hidden-nor speed-leaves-off speed-leaves-on speed-looks-tula speed-film-vin speed-ownfilm-vin speed-filmkinds-vin speed-turnbill-vin speed-gear-vin speed-kinds-vin speed-fars-vin speed-parts-nor speed-trim-stills speed-gpu-tula speed-parts-tula speed-trims-vin speed-prints-vin speed-marks-vin speed-walls-vin speed-houses-vin
# (a daytime run's log and pictures put aside under now-<name>: run.sh begins no run whose log is there already, so the night's would be left out)
aside() { local n; [ -n "$NOW" ] || return 0; for n in "$@"; do [ -e "$D/logs/$n.log" ] && [ ! -e "$D/logs/$NOW$n.log" ] && mv "$D/logs/$n.log" "$D/logs/$NOW$n.log"
  [ -e "$D/shots/$n" ] && [ ! -e "$D/shots/$NOW$n" ] && mv "$D/shots/$n" "$D/shots/$NOW$n"; done; return 0; }
for name in "$@"; do piece "$name"; aside "$name" vin-gpu tula-gpu samar-gpu oahu-gpu nor-trims; done
part "night-speed done"; ls -la "$O" "$O/size" "$O/gpu" "$O/pairs" "$O/trimpairs" "$O/farpairs" "$O/filmpairs" "$O/straightpairs" "$O/eyes" 2>/dev/null | cut -c1-160
