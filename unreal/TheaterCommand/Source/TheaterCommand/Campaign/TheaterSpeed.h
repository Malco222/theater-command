#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h" // (TFuture: ModelAside)
#include "Async/ParallelFor.h" // (EParallelForFlags)
#include "Campaign/SheetCrew.h" // (a fine sheet's own helpers, tc.Speed.QuietModel 5)
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CsvProfiler.h"

class UWorld;
class APlayerController;

/**
 * (Speed, 17 November 2026. Brian: "how do we make the game run more smooth, its not very easy and enjoyable to
 * play".) What the frame costs, and the switches for the changes made to bring that down.
 *
 * The log: "-TheaterSpeedLog" on the command line, or "tc.Speed.Log 1" at the console, writes a few lines every
 * five seconds: the frames a second, the worst frame and how many went over 33 ms, the game, draw and graphics
 * chip times, how long each of the map's jobs took a frame, and every call into the rules with what it cost. Every
 * thirty seconds it adds a count of what is drawn: how many parts, how many throw shadows, and the largest meshes;
 * and of what was on screen in that moment, kind by kind (land tiles, town squares, the pieces' parts and so on).
 * (18 November 2026.) A long frame is followed by "made in that frame": the tiles of ground stood up, the still models
 * handed to the draw thread and their points, the pieces whose shadow was switched, and how many fine sheets were being
 * modelled on other threads just then. Every five seconds "made:" has their sum, how the fine sheets stand (standing,
 * on the shelf, being modelled), how many of the long frames fell while new ground was being modelled, and how much
 * memory the game holds. Each fine
 * sheet says how long its modelling took. Two more jobs are timed: EngineClearOut (the engine's own clearing out of
 * what is no longer used, about once a minute) and StillModelHandOver (the still models made ready for the draw thread
 * at the frame's end).
 *
 * The same jobs are also timed for Unreal's own frame recorder ("-csvCaptureFrames=600", or "csvprofile start" and
 * "csvprofile stop" at the console), in its "Theater" columns, beside the engine's own game, draw and chip times.
 *
 * The switches, each a console variable so that "-TheaterTime=" can try them against each other in one run, and
 * "-TheaterSet=tc.Speed.SheetShelf=0,tc.Speed.QuietModel=1" can set any of them for a whole run of the step player:
 *   tc.Speed.TownSquares  1 (default): the towns are cut into squares of country, so that only those in view are
 *                         drawn and only those near a change are drawn again into the shadows. 0: one piece, as before.
 *   tc.Speed.SmokeTrim    1 (default): only as much of the smoke's mesh as is in use is sent to the graphics chip
 *                         each frame. 0: all of it, as before.
 *   tc.Speed.RulesMemo    1 (default): the odds and the like, asked again of the rules for the same army and the
 *                         same place with nothing changed between, are answered from the last asking. 0: always asked.
 *   tc.Speed.OneEye       1 (default): the names, plates and lamps laid over the map work out the eye's view once for
 *                         all their points. 0: the controller works the whole view out again for every point, as before.
 *   tc.Speed.FineAside    1 (default): the smaller copies of a fine sheet's pictures are made on the thread that models
 *                         the sheet, not in the frame that dresses it. 0: in that frame, as before.
 *   tc.Speed.StillMeshes  1 (default): the hand-built models that are made once and then left alone (the ground's
 *                         tiles, the towns, the trees, the world's lines and works, the pieces' flags and turf) are
 *                         drawn through Unreal's kept drawing orders (UTheaterStillMesh). 0: their drawing orders are
 *                         made again every frame, for every pass and every shadow, as before.
 *   tc.Speed.HoldersLock  1 (default): ground changing hands no longer waits for the world's fine sheets that are still
 *                         being modelled on other threads (up to two seconds on the press, in America). Their few reads
 *                         of whose each province is are kept apart from the change by a lock held for a moment, and a
 *                         sheet that was in the making has the ground that changed painted again before it is shown.
 *                         0: the change waits for every sheet in the making to be finished, as before.
 *   tc.Speed.KeptHeights  1 (default): the points the frontiers, the front line and the enemy's reach are laid on are
 *                         worked out once and kept (ACampaignMapActor::SurfacePointKept), until a fine sheet stands up
 *                         or goes over them. 0: every point is worked out again each time a line is laid, as before.
 *   tc.Speed.FogAside     1 (default): when the haze moves, the staff's paper beyond the map (the world's picture of
 *                         it and each fine sheet's) is laid on another thread and put on the table one picture a frame
 *                         after, a frame or three later than before. 0: all laid in the frame of the press, as before.
 *   tc.Speed.ModelWarm    1 (default): the models' files (the JSON of Content/Models) the table could ask for, those of the
 *                         nations on the table this year and the next first, are read and parsed one at a time on a thread of
 *                         its own at the lowest priority, and put in the table one a frame, so that a month's frame finds its
 *                         new models read (a big aircraft file took 0.37 s to read in the frame that showed it first). A
 *                         model asked for while its file is being read waits for that read; one not read ahead is read in
 *                         the frame that asks, and named in the speed log ("was read late"). 0: each read in the frame that
 *                         first asks, as before. The same models and paints either way.
 *   tc.Speed.ModelWarmMB  400 (default): the megabytes of read models after which the queue stops reading the files that no
 *                         nation on the table is named for; 0 reads only those.
 *   tc.Speed.ModelWarmSea 0 (default, until the Mac has timed it; 25 December 2026, from the Mac's sea flights of the 24th):
 *                         1 puts in that queue, after the nations' own machines, the carrier aircraft a sea battle's strikes
 *                         and covering fighters fly (Wildcat, Hellcat, Dauntless, Devastator, Kate, Val; Seafire, Avenger,
 *                         Skua and Swordfish once they have files). No table of the map names them, so the first to come over a
 *                         fleet was read in the frame that showed it, in sight: one frame of 92 ms for a Dauntless off Samar.
 *                         Some 4 MB held for each, read once in a sitting whether a sea battle comes or not. A battle begun
 *                         by a launch word opens before the queue has run and shows nothing of it: the proof is a campaign
 *                         launch's lines "Speed: model Dauntless read aside in N ms". 0: read in the frame that first shows
 *                         one, as before. The same models and paints either way.
 *   tc.Speed.RegionGrid   1 (default): the province at a place is looked for among those whose bounds reach into its
 *                         square of the map (FCampaignMapData::FindRegionAt), the same province as before. 0: every
 *                         province is looked at, as before.
 *   tc.Speed.RiverInks    1 (default): where the haze moves, the rivers' inks are darkened or lightened in place
 *                         (ACampaignMapActor::RecolourRivers). 0: every river is drawn again, as before.
 *   tc.Speed.FrontWeights 1 (default): when the front changes, the weight of the front line the eye is at is drawn,
 *                         and the other weight (the staff map's, or the working one) a frame after. 0: both at once.
 *   tc.Speed.DressSteps   1 (default): a fine sheet built on another thread is dressed (its pictures and paints made)
 *                         a little at a time, about 8 ms a frame and one sheet at a time, before its tiles are stood up
 *                         out of sight as ever. 0: every sheet that is ready is dressed whole in one frame, as before.
 *   tc.Speed.BordersKept  1 (default): the frontier and province lines' points are kept from one drawing to the next
 *                         (ACampaignMapActor::BuildBordersKept), laid again only where a fine sheet has changed the
 *                         ground under them, and only the kinds of line that changed are handed to the graphics chip
 *                         again. 0: every line of the world is laid and handed over again each time, as before. Needs
 *                         tc.Speed.KeptHeights. The same lines either way.
 *   tc.Speed.PictureOnce  1 (default): a picture that is read without smoothing (the lie of the land, the fields) is
 *                         made that way from the first. 0: it is made smoothed and then made again unsmoothed, as
 *                         before, and the second making waits for the drawing thread to catch up with the frames it
 *                         has in hand (DressPaint, about 32 ms of every fine sheet in the builder's logs). The same
 *                         picture either way.
 * (The second speed detective's, 18 November 2026: the whole world smooth.)
 *   tc.Speed.SheetShelf   12 (default): a fine sheet of the world the eye has left is stood down as before (after twenty
 *                         seconds, or one once the eye is above the height the sheets are for), but what was modelled
 *                         for it (its heights, paint, pictures) is kept on a shelf, up to this many sheets, the longest
 *                         unwanted dropped first. Wanted again, its tiles are stood up from the shelf in a few frames:
 *                         it is not modelled again (some seconds on every spare core, in the builder's logs of build
 *                         1634). The same picture either way. 0: dropped whole and modelled again, as before.
 *                         (A sheet kept is 60 to 80 MB by the pre-checker's count of its arrays. Measured on the Mac
 *                         on 18 November, build 1680: with four and six on the shelf the game held 40 to 100 MB more
 *                         than without, about 15 to 20 MB a sheet. The shelf was 6 then; it is 12 now because the eye
 *                         at playing height has 12 sheets standing, and going up past their height and coming down
 *                         again modelled the other six afresh. The log's "made:" line says what the game holds.)
 *                         A sheet whose ground changed hands while it lay on the shelf has that ground painted when it
 *                         comes off, one such sheet a frame.
 *   tc.Speed.TileTime     4 (default): the tiles of ground stood up in one frame, over every sheet together, are stopped
 *                         for that frame once they have taken this many ms (one is always stood up; never more than
 *                         five a sheet, as before). The rest come the next frame; the tiles they replace stay until
 *                         then, as they always have. 0: five a sheet whatever they take, as before (30 ms in one frame
 *                         of the builder's sweep of build 1634).
 *   tc.Speed.QuietModel   0 (default, as before): a fine sheet's modelling spreads its loops over every spare core.
 *                         1: each sheet is modelled on its one thread, two sheets on two, and the other cores are left
 *                         to the frame; the fine ground comes later. 2: its loops are spread as before, but at the
 *                         background's priority. FOR MEASURING FIRST: whether the modelling is what makes the draw
 *                         thread's long frames while new ground comes up, and which of the two cures it at the least
 *                         wait for the ground ("Speed: fine sheet ... was modelled in ... s" says the wait). The same
 *                         ground whichever.
 *                         (Measured 18 November, build 1680: neither 1 nor 2 helped. While a sheet is modelled the
 *                         game, draw and RHI threads each take about twice as long over the same work, and a frame is
 *                         ten times as likely to run over 33 ms, with the loops spread, single or at the background's
 *                         priority alike: the modelling thread itself is in the frame's way.)
 *                         3: each sheet on a thread of its own at the engine's lowest priority, its loops on that
 *                         thread. 4: as 3, and on a Mac the thread is marked as background work, which Apple's chips
 *                         keep to their efficiency cores, leaving the fast ones to the frame. STILL FOR MEASURING.
 *                         5 (25 December 2026): as 3, with helpers of its own for the loops (Campaign/SheetCrew.h; how
 *                         many: tc.Speed.SheetHands), so that the ground comes about as soon as with 0 while none of the
 *                         engine's workers is at it. In the logs of 24 December the picture of the whole-world map stood
 *                         still for 0.4 to 3.2 s, 58 times, each time inside the seconds in which sheets were modelled on
 *                         all four of the Mac's workers and until they were done: the draw thread waits there for a small
 *                         job of its own. STILL FOR MEASURING (speed-groundstop of Tools/speed_night/night-speed.sh).
 *   tc.Speed.SheetHands   2 (default): with tc.Speed.QuietModel 5, the helpers a fine sheet has beside the thread that
 *                         models it, up to 6. (Two sheets are modelled at a time.) Read as a sheet is begun.
 *   tc.Speed.FontRoom     1 (default): Unreal is allowed eight pages for the letters it has cut (Slate's font cache;
 *                         Slate.MaxFontAtlasPagesBeforeFlush), where it had one and threw every letter away each time a
 *                         second was wanted: a 25 to 45 ms frame about ten times in a two-minute journey (the same
 *                         capture). Read once, as the table is laid. 0: one page, as before. The same letters either way.
 *   tc.Speed.SkyTrim      1 (default, 23 December 2026): a land battle's clouds are drawn only as far as their one mesh
 *                         holds puffs (it has room for the fullest sky, 576,000 triangles; over a field some six places
 *                         in ten stand empty), and not at all in a frame whose picture no puff can stand in, as when the
 *                         eye looks down on the field (AirSky::Chip::AnySeen; the battle's log says how many frames had
 *                         none). 0: the whole mesh every frame, as before. The same picture either way.
 *   tc.Speed.SkyOnce      0 (default). 1: each puff of a land battle's clouds is painted once. The clouds' mesh holds both
 *                         faces of every triangle, one straight after the other, and their material is seen from both
 *                         sides, so each dot was painted twice running, the same colour at the same strength s; one coat
 *                         at 1 - (1 - s)^2 leaves the same picture for half the triangles and half the dots (a film shot's
 *                         clouds come to 0.9 of a whole picture painted, 2.8 at most, over Vinnitsa's 31 shots). It
 *                         needs M_CloudTurned made since 24 December 2026 (its "Twice"); an older one is painted twice,
 *                         and the log says so. May be turned while a battle stands. STILL FOR MEASURING.
 *   tc.Speed.StraightMesh 0 (default). 1: a land battle's ground, its trees, hedges, houses and clutter, its old wrecks'
 *                         root plates and each settled piece of its torn ground go straight into the buffers Unreal draws
 *                         from (Battle/StraightMesh.h), and no longer through Unreal's editing format, which a game never
 *                         needs. A patch of shell holes is made again as a whole each time one more shell lands in it and
 *                         it settles: 21 ms on average and 46 at most in one frame at Normandy (the Mac, 24 December
 *                         2026), most of the late frames there that are the game thread's; and it is part of the seconds a
 *                         battle takes to open. Read as each mesh is made. The same points, triangles, colours and
 *                         settings, so the same picture, on half the memory a point. STILL FOR MEASURING.
 *   tc.Speed.LeanPuffs    0 (default). 1: the points of a battle's smoke, fire, dust and tracers (land, sea and air) are
 *                         written once, by the worker that draws them, in the form the graphics chip holds them, and sent
 *                         as two blocks only as long as there are puffs (Effects/TheaterPuffMesh.h). Before, each went
 *                         through Unreal's procedural mesh: some 150 bytes a point, 16 of them new, copied twice by the
 *                         game thread and turned over one by one by the drawing thread. At Normandy's thickest that is
 *                         most of the 7 to 8 ms a frame the kit takes of the game thread on a warm Mac (24 December
 *                         2026). Read each frame, so it may be turned while a battle stands. The same points, colours,
 *                         order and bounds, so the same picture. STILL FOR MEASURING.
 *   tc.Speed.BriskPuffs   0 (default). 1: the kit that lays a battle's smoke, fire, dust and tracers (land, sea and air)
 *                         works out all the points of a puff together, a step at a time, which the processor can do two or
 *                         four at once, where it went from point to point asking of each what kind of piece it is; and
 *                         the rows of the recipe that every frame asks for by name, about a hundred lines, are read once
 *                         (Effects/TheaterFxBrisk.inl, Battle::SetBrisk). The kit's Draw is 2 to 4 ms of a core a frame in
 *                         a busy battle on the Mac and up to 5.5 on a hot one (25 December 2026); in the air the game
 *                         thread does it itself, as the scene asks for the frame's end at once. In the cloud a fifth less
 *                         of it on land, three tenths in the air and at sea. The same sums on the same numbers: every
 *                         place and byte is held to the old way's by Tools/fx_brisk. Read each frame. STILL FOR MEASURING.
 *   tc.Speed.TightFilm    0 (default). 1: a near piece of a battle's filmed fire, smoke, water or shell burst (land, sea
 *                         and air) is cut to the shape of what its picture shows at that moment, twelve corners as
 *                         now, where it was the picture's whole square with its empty edges (Effects/TheaterFxTight.inl,
 *                         Battle::SetTightFilm). In a ship's close smoke the chip lays eleven layers over the whole
 *                         screen, of which seven show nothing (the cloud's drawing, 26 December 2026). The spots that show
 *                         something are drawn as before, with the same material; the kit's Draw does a little more on its
 *                         worker. Tools/film_cuts. Read each frame. STILL FOR MEASURING.
 *   tc.Speed.PuffsCores   0 (default). 1: that kit lays a frame's puffs over several cores, in up to 24 stretches each
 *                         into a sheet of its own, then puts the sheets one behind the other, and the points are turned
 *                         into the graphics chip's form (LeanPuffs) over the cores too (Battle::SetRun, Effects/
 *                         TheaterFxCore). Over the target of a big raid the kit took 7 to 11.7 ms a frame at the mean and
 *                         15 to 54 at worst on the Mac (24 December 2026, Bremen), half of the frame, and the game thread
 *                         waited for all of it: 41 to 54 pictures a second there, 59 to 60 before and after. In the cloud
 *                         half of what BriskPuffs leaves, on four cores. Land and air alone: a scene must say that its
 *                         ground may be asked from several cores at once (SetGroundShared), and the sea's may not. The
 *                         same picture to the last bit (Tools/fx_cores). Read each frame. STILL FOR MEASURING.
 *   tc.Speed.LeanTracks   0 (default). 1: the links of a near tank's tracks, posed for her run every frame, are sent as
 *                         their points' places alone, straight into the graphics chip's buffer (Battle/LandTrackMesh.h).
 *                         Before, the whole track went through Unreal's procedural mesh: 9,400 to 17,100 points of some
 *                         150 bytes, 12 of them new, copied twice by the game thread and turned over one by one by the
 *                         drawing thread. In the film's close shots at Vinnitsa up to nine tracks are posed a frame, and
 *                         the vehicles take 3.4 ms of the game thread against 0.7 in the general's view (the Mac, 24
 *                         December 2026). A tank that burns is sent whole. Read each frame, so it may be turned while a
 *                         battle stands. The same points, colours and bounds, so the same picture. STILL FOR MEASURING.
 *   tc.Speed.LeanFoam     0 (default). The torn foam round a sea battle's ships (Battle/SeaFoam) is worked out anew for each
 *                         picture, 6,000 to 20,000 points of it, 40,000 in the largest fights. 1: they are written once in the
 *                         form the graphics chip holds them and copied into buffers that stay (Battle/SeaFoamMesh.h). Before,
 *                         each went through Unreal's procedural mesh, some 150 bytes a point, and the mesh left the scene and
 *                         came into it again for every picture. 2: the same, and the ships' foam is worked out over the spare
 *                         cores, for no ship's asks for another's. In 7 of the Mac's 12 sea flights of 24 December 2026 the
 *                         slow moments, 47 to 53 pictures a second, waited for the game thread; there the foam's sums are 1 to
 *                         4 ms of a cloud core a picture all battle long, before anything is sent. Read each frame, so it may
 *                         be turned while a battle stands. The same points to the last bit, the same triangles in the same
 *                         order and the same bounds (Tools/lean_foam: 11 battles whole, 14,600 pictures), so the same picture.
 *                         STILL FOR MEASURING.
 *   tc.Speed.SwimmersMoved 0 (default). 1: of the men in the water at sea who are drawn as copies of a pose, only their
 *                         places are sent when they move, as for every other crowd in the game. Before, one man who had
 *                         moved a centimetre had all the copies of his pose leave the scene and come into it again: every
 *                         pose, every picture, while the eye was within 350 m of them, as in the films of sinking ships.
 *                         Read each frame. The same men in the same places, so the same picture. STILL FOR MEASURING.
 *   tc.Speed.PlainSea     0 (default). M_StageSea is one paint for every battle's water, and the graphics chip works out all of it at
 *                         every point: the mirrored sky, which an air battle tells to do nothing; the surf, the reef and the
 *                         harbour, where there is no land; the breaking waves, where their own fade leaves none, past 10 km. 1:
 *                         a battle's sea takes one of five plainer forms of the paint, without the parts that come to nothing in
 *                         it (Battle/PlainSea.h). 2: an air battle's sea is also laid in 196 blocks, and a block all of which
 *                         lies past the fade takes the form without the breaking waves. On the Mac's logs of 24 December 2026
 *                         Pearl Harbor is the least smooth air battle, 16 ms on the chip against 13 to 14.9 over land; of 459
 *                         sums a point 409 are left there near and 204 far, over open sea 321 and 124, a fleet action's 371.
 *                         Read each frame, so it may be turned while a battle stands, but for the blocks, which are laid as the
 *                         battle opens: launch with 2 and turn between 2, 1 and 0. The same picture (Tools/plain_sea). Needs the
 *                         five made once on the Mac (Tools/build_content.sh); without them the whole paint stands, and the game
 *                         says so in its log. STILL FOR MEASURING.
 *   tc.Speed.PlainLand    0 (default). M_Land, the paint of all the campaign map's land, is the heaviest in the game, and the graphics
 *                         chip works out all of it at every point of land: over Germany too the New World's square fields, the
 *                         rivers painted into the land beyond Europe, the tropics' canopy, straw beside a blue country, each of
 *                         which a number or a picture has made nought there. 1: each sheet of the land takes the leanest of three
 *                         plainer forms that its own pictures let it wear (Campaign/PlainLand.h), without the parts that come to
 *                         nothing on it: of 801 sums and 28 pictures a point 251 and 20 are left over Europe, 563 and 24 beyond
 *                         it, 690 and 27 where the fields are squares. On the Mac's logs of 22 and 24 December 2026 most of the
 *                         chip's time on the map, 13.8 ms, is explained by no piece that stands on it. Read each frame, so it may
 *                         be turned while the map stands. The same picture (Tools/plain_land). Needs the three made once on the
 *                         Mac (Tools/build_content.sh); without them M_Land stands, and the game says so in its log. STILL FOR
 *                         MEASURING.
 *   tc.Speed.NewsCores    0 (default). 1: a live land battle's news is shared over the Mac's cores. The rules send it in
 *                         pieces, up to half a battle second of every man and vehicle at a time, and the game thread read
 *                         each three times over, one after another: for the recording, for the men (LandMen) and for the
 *                         vehicles (LandKit), where every vehicle on the move is worked out again from a little before.
 *                         In the fight at Vinnitsa that is 3.4 ms a frame and 9 to 10 in the frames a big piece lands in
 *                         (the Mac, 24 December 2026). With 1 the recording and the men are each read on a worker while
 *                         the game thread has the vehicles, those worked out over the spare cores, and all three are done
 *                         before the frame goes on; the vehicles' posing each frame, and the working out of where every man
 *                         stands for the camera's questions (LandParts::PlaceMovers, 1.1 ms a frame there), are spread the
 *                         same way. So are the grass and the stones round a new spot, as the camera cuts to it: some 30
 *                         squares of 16 m made in that one frame (LandClutterMade in the speed log), 9 to 16 ms on the Mac's
 *                         logs of 24 December. Read each frame, so it may be turned while a battle stands. Every man, vehicle,
 *                         event and blade the same to the bit (Tools/land_news, Tools/land_field). STILL FOR MEASURING.
 *   tc.Speed.SpareLight   1 (default, 23 December 2026): the light Unreal works out every frame for lit see-through things
 *                         in the air round the eye is left out (r.TranslucencyLightingVolume 0): every see-through
 *                         material of the game's is unlit, so nothing reads it. Read once, as the table is laid. 0: it is
 *                         worked out, as before. The same picture either way.
 *   tc.Speed.KeepShade    1 (default, 23 December 2026): when a vehicle knocks a tree or a hedge shrub down, only the
 *                         shadow it cast where it stood is drawn again. A kind's thousands of standing copies are one
 *                         part to Unreal, and to move one of them made the shadows of them all be drawn every frame for
 *                         the next hundred frames: with some six down a second (Vinnitsa on the Mac, 23 December) the
 *                         woods' shadows were never kept through a fight. LandBattleTopple.cpp, WipeShade. Read as a
 *                         land battle opens. 0: as before. The same picture either way.
 *   tc.Speed.BareParts    1 (default, 23 December 2026): a far vehicle is drawn by her kind's instanced pieces (LandCrowd)
 *                         and her own 28 to 62 parts have nothing to draw, but Unreal still went through each of them every
 *                         frame, for the picture and again for the shadows: some 1,700 on screen at Vinnitsa for 260 with
 *                         something in them, and 1,000 more in the shadows alone (the census of 23 December). Such a part
 *                         is given a drawing distance of nothing, and is passed over by its bounds; its whole distance
 *                         again the frame she comes near. LandBattle.cpp, DrawArmour. 0: as before. The same picture
 *                         either way.
 *   tc.Speed.TornShade    1 (default, 23 December 2026): the marks of tracks and wheels lie 2 to 4 cm over the ground
 *                         (LandCrater::Ruts) and cast no shadow. Each new piece, up to four times a second a patch, made
 *                         its patch's mesh afresh, and Unreal lets go of the shadows kept under a mesh that is made or
 *                         thrown away: at Vinnitsa with the vehicles on the move, over some 50,000 m2 of the field a
 *                         second (counted in the cloud on the game's own code), and again under each piece as it
 *                         settled. What shadow a mark had beside it is left to the picture's contact shadows. In snow
 *                         the marks keep theirs: their rims are heaped 5 cm. And a settled piece of the shell holes'
 *                         ground says from the first that it stands still, so its shadow is kept at once and not drawn
 *                         with the moving things' for a hundred frames. LandBattle.cpp, MakeRuts and SettleTorn. Read as
 *                         a land battle opens. 0: as before.
 *   tc.Speed.SpareMen     1 (default, 23 December 2026): work on a land battle's men that nothing reads is left out
 *                         (LandMen::Crowd::SetSpare). Each man's 30 to 48 bones were laid on the field every frame, though
 *                         a far man is drawn from his bank's pose or bent by the graphics chip from his own axes, and only
 *                         his head and chest are asked for (the camera's questions); they are laid when asked for, one
 *                         bone or all. The drawn ground was asked five times over for every man every frame (its height
 *                         and, for its slope, four more beside it), though only a man lying down is turned onto the
 *                         slope, and most men have not moved since the frame before: its height alone is asked for a
 *                         man who stands, and not again where he stands still until the torn ground changes
 *                         (LandCrater::Field::Edits). Counted in the cloud on the game's own code, Vinnitsa's 6,300 men:
 *                         a frame's work on them to about a third (on one core 29 to 36 ms before, 9 to 11 after), every
 *                         man, his skin and his events the same to the bit (Tools/land_spare). LandBattle.cpp, MakeMen.
 *                         Read as a land battle opens. 0: as before.
 *   tc.Speed.PlainPiece   1 (default, 23 December 2026): each piece of a land battle fought live is read as it goes where it
 *                         is plain numbers (LandFeed::AppendDelta's bQuick). Twenty pieces a real second arrive at x4, at
 *                         Vinnitsa some 104 KB each, and nine tenths of a piece are two lists: each moving man's place now
 *                         and the kept points of the men who only moved. Read into a tree, each of those numbers was a
 *                         part of 136 bytes with lists of its own, some 25,000 parts a piece made and thrown away on the
 *                         game thread. They are read straight into flat numbers by the tree's own number reader; the men
 *                         with more to tell and the rest of the piece are read into trees as before, and all of it is
 *                         taken by the same code in the same order. A piece the quick reader does not know for sound and
 *                         plain is read whole by the tree, and faulted in the tree's words. Tools/land_piece plays
 *                         recorded battles both ways side by side: the battle laid is the same to the bit after every
 *                         piece. LandBattleLive.cpp, PumpLive; the count is said as a live battle closes. Read as a live
 *                         land battle opens. 0: as before.
 *   tc.Speed.StandOne     1 (default): one ready fine sheet is stood a frame, and the next the frame after. Standing a
 *                         sheet stands the coarse sheet's tiles round it afresh and hands them and its own to the draw
 *                         thread: 25 to 30 ms, and two stood in one frame made a 45 ms one (the same capture). 0: every
 *                         ready sheet in the same frame, as before. The same picture either way.
 *   tc.Speed.ShowSpread   80000 (default): when the eye crosses a height at which the towns change form (10,800 and
 *                         11,600) or the trees come and go (7,200), the squares newly shown are handed to the draw
 *                         thread that many points a frame, the nearest to the eye's point first and one always, and the
 *                         rest the frames after. All 105 squares of towns went in the one frame: a million points and
 *                         50 to 64 ms on every zoom through that height (the builder's capture 2 of 18 November, build
 *                         1684, where the log first named them). 0: every square in the same frame, as before. The same
 *                         picture either way; the far squares come up to a fifth of a second later.
 *   tc.Speed.TidyAside    1 (default): Unreal clears out what is no longer used every five minutes, and at once behind
 *                         any pause of a quarter of a second the game already has (a load, a month's end), where it
 *                         did every 61.1 s in one frame of 40 to 63 ms wherever the eye was: eleven such frames in the
 *                         five runs of the same capture. Read once, as the table is laid (gc.TimeBetweenPurgingPending-
 *                         KillObjects). 0: every 61.1 s, as before. The same picture either way. A test's run
 *                         ("-unattended") keeps its 61.1 s, which is what finds an object held too loosely, and is
 *                         cleared out behind its loads as well; a timing run asks for the five minutes by -TheaterSet.
 *                         When the game holds half a gigabyte over its least since the last clear-out, one is owed and
 *                         the next pause is taken for it whenever the last was; only at two gigabytes over is it asked
 *                         for in the open (mended after capture 3, where half a gigabyte asked in the open and a list
 *                         of loads was cleared out every half minute, in frames of 97 and 138 ms).
 *   tc.Speed.TidyBattle   (with tc.Speed.TidyAside) 0 (default): in a battle as on the table, as before. 1: once one
 *                         clear-out has been done behind a battle scene's own load (or 45 s after the scene took the
 *                         picture) no pause is taken for the clear-out, and in a player's game the engine's own
 *                         clock is held off (an hour), until the scene is put away: the
 *                         wait is then put back as it was found, the engine clears out in the next frame, behind the
 *                         way back to the table, and one is owed besides. Two gigabytes over the least still asks in
 *                         the open. 2: a test's run ("-unattended") has its clock held off as well, to measure what a
 *                         player's game does; at 1 a test keeps its minute. Why: the Mac's logs of 24 December 2026.
 *                         A stop of 266 ms in a Vinnitsa fight was followed at once by a frame of 247 ms, 229 of them
 *                         the clear-out, and behind a battle's load the clear-out was 170 to 180 ms; in a quiet live
 *                         battle it is about 21 ms a time. The same picture either way. Off until the Mac has timed it.
 *   tc.Speed.HoldAway     0 (default): the table put away under an air or a sea battle has its per-frame work done all
 *                         the same (ACampaignMapActor::UpdateForCamera: the lettering, the standards, the smoke; 1.0
 *                         to 1.9 ms of the game thread a frame by the whole-game thread's reading of 25 December 2026),
 *                         as before. 1: left while it is put away, and done once with the last view asked as it is
 *                         brought back, which is what a land battle has asked for itself since November (HoldUpdates).
 *                         The same picture either way. Off until the Mac has timed it.
 *   tc.Speed.EasePace     0 (default): a live land battle's clock runs at the speed asked into the end of what the rules
 *                         have decided, and stands there until the next half second of battle is in, as before. 1: above
 *                         x1 it slows as what is decided runs short (ALandBattle::LiveClock, LandLivePace::Ease), so a
 *                         battle too big for x4 flows at the pace its rules can hold. Why: Tula on the Mac, 22 December
 *                         2026, 28 units at x4, the rules 250 to 300 ms over each half battle second where 250 are
 *                         there; campaign battles hold twice as many units. Off until the Mac has timed it.
 *   tc.Speed.WideStride   0 (default): a live land battle's drawn men are moved on and looked at every step of the rules,
 *                         as before. 1: above x1, every other step while the rules take more than seven tenths of the
 *                         time there is (LandLivePace::Stride, Drill.wide in src/battle/land/drill.ts): 57 to 71 % of
 *                         the rules' time in the cloud, and the fight the same to the letter (Tools/land_live/pace.sh).
 *                         2: every other step always, to measure. Off until the Mac has timed it.
 *   tc.Speed.SeaAside     0 (default): a sea battle lays its foam and marks (ASeaBattle::DrawMarks) and draws the
 *                         effects kit's frame (FBattleEffects::Tick) one after the other on the game thread, as
 *                         before. 1: the kit draws on another core (TickBegin, TickEnd, as an air and a land battle have
 *                         done since November) and DrawMarks, which asks nothing of it, is done meanwhile, so the game
 *                         thread waits for the longer of the two and not for both. Nothing else is done between the
 *                         two ends. DrawMarks then comes after the eye is aimed: the foam is laid for this frame's
 *                         eye, not the last one's, which shows only in the first frame of a new shot. With the real
 *                         water (row realsea) DrawMarks has nothing to lay, and all is as at 0. Why: the graphics
 *                         thread's reading of 26 December 2026 of the Mac's twelve sea logs. On a hot Mac the game
 *                         thread holds a sea battle back, 15 to 18 ms in 53 windows, where the chip has room; timed in
 *                         the cloud the foam is 2 to 4 ms of it the whole battle long and the kit 2 to 4 once the guns
 *                         fire. Off until the Mac has timed it.
 *   tc.Speed.PictureSizes 0 (default): a land battle's men (ALandBattle::DrawMen) and an air battle's ships
 *                         (AAirStage::ShowFine) take their forms by how many of the window's pixels they stand, as
 *                         before. 1: where the window is a fine one filled from a picture of half its lines (Brian's
 *                         2881 by 1786, drawn at 1441 by 893 and filled out; r.SecondaryScreenPercentage.GameViewport
 *                         50), the men's two finer sizes and a ship's middle form go by the picture's pixels, so they
 *                         begin where they do in a plain window of the picture's size, the one every timed flight used
 *                         (1441 by 878). The art thread's find of 25 December 2026: in his window the finer men stood
 *                         twice as far out as meant, 270,000 to 330,000 triangles of men in close shots against
 *                         150,000 to 200,000. A man's farthest size and a ship's nearest form keep the window's
 *                         measure: those would show. Nothing changes in a window drawn pixel for pixel. Off until the
 *                         Mac has timed it and its stills have been laid side by side.
 * (Release 2, map run 7, 22 November 2026: the month's turn and the Y key's sides view.)
 *   tc.Speed.MonthSpread  1 (default): the month's turn is spread. The season's masks picture is sent again only when
 *                         the winter's hardness has changed (in summer it had not, and the whole picture and its smaller
 *                         copies went again every month); where the snow's weight on occupied ground moves, only the
 *                         box of the provinces it moved on is painted and sent, as ground changing hands is, not the
 *                         world; and the rest of the table (works, scars, the front line, the haze and so on) and the
 *                         campaign's monthly save come a frame and two frames after the new holders and the armies.
 *                         0: all of it in the month's frame, as before. The same picture either way.
 *   tc.Speed.MonthQuick   1 (default, 22 December 2026, from Brian's own sittings of 8, 10 and 15 December, where a month's
 *                         end held the map still for 370 to 580 ms): the month is laid the short way. The rivers are not
 *                         laid again for the winter: only the ice moves, and only the paints of the ribbons with it
 *                         (SeasonRivers, 160 to 350 ms). A bridge's river is looked for only along the stretches of river
 *                         within its reach (ShowWorks, 54 to 250 ms). The provinces' works and airfields are built once
 *                         and not two or three times (ShowBuildings). The mud's wash is made over the cores (ShowMud, 42
 *                         to 110 ms). And the season has a frame of its own after the armies'. 0: as before. The same
 *                         picture either way, but for a river near a shore beyond Europe (see SetSeason).
 *   tc.Speed.RestSpread   0 (default, 26 December 2026, from the Mac's 143 logs of 24 December, where the rest of the table
 *                         after a month's end was one frame of 153 ms at the middle on the map of the whole world and 721
 *                         at worst, its largest single part about 46). 1: the rest of the table (tc.Speed.MonthSpread's
 *                         second frame, and an order's: tc.Speed.PictureFirst) is laid in thirteen parts in the same order,
 *                         as many a frame as fit in about 8 ms, one at least. The rivers, painted once for the season's ice
 *                         and once more where the haze moved, are painted once. Orders, the next END MONTH, the save, a
 *                         step file and a picture wait for the last part, as they waited for the one frame. An order that
 *                         changes little takes no frame more. The same table either way, about a sixth of a second later.
 *                         2: so are the stops of the month's tour (tc.UI.SmoothMonth: up to three a month), each of which
 *                         laid its whole war in one frame, some 0.4 s on the map of the whole world, just as the eye set
 *                         off. Read each time, so it can be turned within a launch. With any value the log has one line a
 *                         month's end and one a stop, "A month laid on the table" and "A stop of the tour laid on the
 *                         table": its frames, the longest and the part that made it.
 *   tc.Speed.SkyAside     1 (default, 23 December 2026, from the campaign logs of the Mac's run of that day, where a
 *                         month's end on the map of the whole world stood 70 to 163 ms in ACampaignMapActor::ShowSky,
 *                         a job the speed log did not name): when a sky changes, the weather's picture of the whole
 *                         table (2315 by 1274 points round the world) with every smaller copy of it, each province's
 *                         sky and the borders between the skies are worked out on another thread and laid on the table
 *                         a few frames after, as tc.Speed.FogAside lays the haze; the first time, the two weather
 *                         pictures (rain and snow, 137 to 176 ms of UpdateSky) are made there too. A picture and a step
 *                         wait for it. 0: all in the frame that asks, as before. The same sky either way.
 *   tc.Speed.SidesKept    1 (default): the sides view (the Y key's third view) is laid once on a mesh of its own and
 *                         kept while it is put away; shown again it is only recoloured, province by province, where the
 *                         sides have changed. It was laid afresh over the whole world on every press (ShowSides 211 ms
 *                         in run 7). 0: laid afresh every time, as before. The same picture either way.
 *   tc.Speed.SidesFade    0.18 (default): with SidesKept, the sides view's wash fades in and out over this many seconds,
 *                         a long frame counted as a thirtieth, so the step is never a jump even where a frame stalls.
 *                         0: at once, as before.
 * (Release 2, map run 8, 22 November 2026: what was left of the month's frame.)
 *   tc.Speed.TreesSpread  6 (default): the woods' turn for the month (SeasonTrees, about 155 ms in a month that changes
 *                         the leaves) is planted a few squares a frame, about 6 ms of them, the squares in sight first
 *                         and then the nearest; a square out of sight is not drawn, so it can wait. 0: every square in
 *                         the month's frame, as before. The same woods either way.
 *   tc.Speed.TreesEven    1 (default, 24 December 2026, from the Mac's campaign logs of 23 December: while the woods
 *                         turned, five to nine frames in a row took 60 to 90 ms): with TreesSpread, the squares go one at
 *                         a time while the frame's ms last, not so many as a square's average cost allowed (the squares
 *                         in sight go first and are the dearest: 12 to 28 ms where 6 were meant). The planting is counted
 *                         by the clock, and what a square in sight costs after it, handed to the draw thread at the
 *                         frame's end and sent to the chip (more than as much again, and never counted), by its points.
 *                         One square always. A picture and a look step wait for the turn (AreFineSheetsComing). 0: as
 *                         before. The same woods either way.
 *   tc.Speed.ParkedSpread 6 (default, 24 December 2026, from the Mac's map logs of 23 December: as the eye came down by
 *                         a country of many airfields, 16 to 18 fields had their parked aircraft made in the one frame,
 *                         270 to 340 thousand points and a frame of 57 to 82 ms): the fields in reach with no aircraft
 *                         yet are made the nearest to the eye's point first while about 6 ms last, counted as the
 *                         woods' turn counts (TreesEven), one field always; the rest the frames after, and their
 *                         aircraft begin to come up out of the ground in the frame they are made. A picture and a look
 *                         step wait for them (AreFineSheetsComing). 0: every field in the same frame, as before. The
 *                         same aircraft either way.
 *   tc.Speed.StillShade   1 (default, 24 December 2026, read in Unreal 5.8's virtual shadow maps): a drawn model tells
 *                         Unreal whether its shape can change while it stands, and says yes unless told otherwise. Under
 *                         a model that says yes the kept shadows are let go every frame and drawn again, with all that
 *                         moves there: right for a skinned man, and for the still models (UTheaterStillMesh) it meant
 *                         that the shadows under the whole table were drawn afresh every frame, for the table's ground
 *                         is one of them, and every town, camp and flag with it. A still model's points cannot change
 *                         under its proxy (TheaterStillMesh.h), so it says no, as Unreal's own stored models do: its
 *                         shadow is drawn when it is made, shown, moved or thrown away, which Unreal hears of by itself,
 *                         and kept between. Not where a paint moves the points or cuts the shape out (wind sway, a
 *                         masked paint): that may change with time, and stays as before. A change of the switch is
 *                         seen at once (every still model's proxy is made again). 0: as before. The same picture
 *                         either way.
 *   tc.Speed.PieceShade   1 (default, 24 December 2026): the table gives a piece a shadow only near what the eye looks
 *                         at, and none from over 7,000 (ACampaignMapActor::UpdateForCamera, AArmyPiece::SetShadows), and
 *                         the piece remembers which. But a piece whose model was made again (its strength changed by a
 *                         thousand men, snow came or went, a camp was dug: most armies at the front, most months) got a
 *                         new body that threw a shadow whatever the piece remembered, and the table, for which nothing
 *                         had changed, never took it off. Until the eye had been close to that piece and gone again, its
 *                         whole model was drawn into the shadow maps every frame, from any height the lamp throws
 *                         shadows at; a body is hand-built, so its shadow is never kept (TheaterStillMesh.h). The longer
 *                         a war ran, the more pieces did. The new body is given the shadow the piece remembers, as its
 *                         camp and a fleet's ships always were. AArmyPiece::Rebuild. 0: as before. Seen only as shadows
 *                         gone that the table's own rule never meant: under pieces away from where the eye looks.
 *   tc.Speed.PieceStill   1 (default, 24 December 2026): a piece's body, its largest model by far (up to 85,000 points an
 *                         army, 135 of them in sight in a great war), was a plain procedural mesh, because a fleet at
 *                         sea shows, hides and bends its wake's sections in it, which a still model must never be asked
 *                         (TheaterStillMesh.h). But an army, an air fleet and a fleet in harbour have no wake: their
 *                         bodies are made once and left alone until they are made again. Those are still models now:
 *                         drawn from kept orders like the ground and the towns, not handed to the draw thread afresh
 *                         every frame, and with tc.Speed.StillShade their shadows kept while they stand. A fleet at sea
 *                         keeps its plain body, reached for its wake through AArmyPiece::WakeBody alone. Read as a
 *                         piece's model is made (AArmyPiece::Rebuild). 0: as before. The same picture either way.
 *   tc.Speed.PiecesSpread 0 (default, until the Mac has timed it; 25 December 2026, from the Mac's logs of the 24th, where
 *                         ShowArmies was 270 to 360 ms of a month's end on the whole world): the ms a frame that the new
 *                         models of armies and fleets nobody can see may take. A month changes some 180 of the 310 pieces
 *                         in something they show, and each was made again whole in the frame that laid the war, most of
 *                         them far from anything on the screen. With the switch on, 3 being the measure to try, a piece
 *                         in sight is made at once, as before; the others only note what they stand for and are made in
 *                         the frames after, the nearest first, so many ms a frame (one that takes more than its frame's
 *                         share is paid back by frames that make none), or in the frame in which they come into sight, if
 *                         that is sooner: last thing in each frame, with the camera where the picture is taken from,
 *                         nothing in sight is owed. The same as a war opens, before anybody has looked at it, and for the
 *                         pieces sent to join an army, which are never made where nobody sees them go
 *                         (Campaign/CampaignPiecesSpread.cpp, AArmyPiece::StandFor). 0: all in the frame that lays the
 *                         war, as before. The same pieces, to the point, either way: Tools/pieces_spread. In the speed
 *                         log BuildPiece is one piece made, whichever way, and KeepPieces the frames after.
 *   tc.Speed.KeepShips    0 (default, until the Mac has timed it; 25 December 2026). A fleet's piece shows three ships at
 *                         the most, however many it has, and they are nearly all of what it costs: 43,000 to 240,000
 *                         points, 4 to 20 ms in the cloud where an army of the old look takes 2. All of them were made
 *                         again whenever anything on its plate changed. On the whole world 16 or so of 35 fleets are made
 *                         again at a month's end; in 8 to 11 of those the very same ships stood there before, and in 3
 *                         to 5 more nothing but the wake came or went. With the switch on those ships stay
 *                         (AArmyPiece::ShipsAsked says what they were built from), and the wake lies in a plain mesh of
 *                         its own beside them (AArmyPiece::WakeBody), so that it can come and go, and so that a fleet's
 *                         ships are a still model at sea too, not handed to the draw thread afresh every frame. 0: as
 *                         before. The same picture either way, but that the see-through wake is put in order among
 *                         other see-through things by its own middle, a few units from where the two together had
 *                         theirs. Tools/pieces_spread proves the rest to the point.
 * (Release 2, the UI director's bar of 22 November 2026: every press answers within a tenth of a second.)
 *   tc.Speed.CardAside    1 (default): the attack card stands the moment the army is ordered at enemy ground, named
 *                         and in the two sides' colours, the staff at work on the odds; its forecast (previewAttack,
 *                         the staff's widening with it) is worked out on the rules' own thread, as an order's answer is,
 *                         and fills the card a frame or a few later. 0: the forecast in the press's frame, as before.
 *                         The same card either way.
 *   tc.Speed.HandAhead    1 (default, 24 December 2026, from the Mac's campaign logs of the 23rd, where the frame in
 *                         which an army was taken in hand was 42 to 72 ms long, 15 to 20 of it the rules' answers):
 *                         while the pointer rests on one of the player's flags that is not in hand, what its army will
 *                         ask of the rules as it is taken up (stands, reach, railShow, gateLeft, province) is asked on
 *                         the rules' own thread, beside the war, and kept as tc.Speed.RulesMemo keeps a question's
 *                         answer, so the press finds them answered (FCampaignSession::HandAhead). They are questions:
 *                         nothing in the war changes, the table takes every key and press meanwhile, and anything else
 *                         asked of the rules that is not already kept waits for them first. Needs tc.Speed.RulesAside
 *                         and tc.Speed.RulesMemo. 0: asked in the press's frame, as before. The same answers either way.
 *   tc.Speed.BargainsAhead 0 (default, until the Mac has timed it; 25 December 2026, a lead of the thread "Make the whole
 *                         game run faster" from the Mac's logs of the 23rd and 24th: 81 asks of 4.3 ms on average, 37.9
 *                         at worst, the first after a month's end, each in the frame that shows the war again): the
 *                         map's look at the bargains (TC.bargainsLook, Campaign/BargainCalls.cpp) is asked together with
 *                         an order that changes the war and kept as tc.Speed.RulesMemo keeps a question's answer, so
 *                         BargainLayer::ShowOnMap finds it answered. With an order answered on the rules' own thread
 *                         (FCampaignSession::Order) it is asked there, after the hand's questions; with a month ended
 *                         at once (FCampaignSession::EndMonth) it is asked in the press's own frame, which is a pause
 *                         of a second or more already. The look is asked once an order, as before (the rules keep each
 *                         bargain's last sea way from look to look), only sooner; where something forgets the kept
 *                         answers in between, the map asks again as it always has. Needs tc.Speed.RulesMemo. 0: asked
 *                         in the frame after the order, as before. The same look either way.
 *   tc.Speed.LanesSpread  0 (default, until the Mac has timed it; 25 December 2026, from the Mac's logs of the 23rd and
 *                         24th: the bargains' trade lanes and border tints, laid again on each 8.5% of the eye's height
 *                         (Campaign/BargainLayer.cpp, BargainMeshes), took 13 to 26 ms of that one frame, 110 times in a
 *                         frame of over 33 ms and at every such step of a zoom besides): the ms a frame their points
 *                         may take to be put on the ground (five questions of the ground a point). The shapes are
 *                         worked out in the frame that asks, the points stood over the frames that follow (a run of up
 *                         to 256 at the least a frame), and once all stand the three sections are made together, as at
 *                         once; until then the ribbons laid before are shown, and the next laying waits for the one
 *                         under way, so they are never more than one laying behind the eye. The first laying for a
 *                         map, a new book of bargains and the tints laid again alone are at once as before, and so is
 *                         every laying in a run that only takes pictures. 0: in the frame that asks, as before. The
 *                         same ribbons either way. The speed log has a line for every laying, at once or over frames:
 *                         its points, the ground's ms and the sections'.
 *   tc.Speed.WarSpread    1 (default): a war begun or continued from the opening screen puts a plate over the screen at
 *                         once; the rules start it a few frames on, and the table is laid under the plate a step a
 *                         frame (the land, the towns, the holders, the armies, the works, the season, the war's marks,
 *                         the sides view), then the war is entered. In map run 8 the first laying took 1.2 to 1.4 s
 *                         inside a 2.2 to 2.5 s frame. 0: all in the press's frame, as before. The same table either way.
 *   tc.Speed.SaveAside    1 (default): the month's own save (the war written out each month, some 2.3 MB of text by
 *                         August 1944, 9 to 11 ms of a frame in February 1941 in map run 8 and about twice that by 1944)
 *                         is written out on the rules' own thread, as an order's answer is, and onto the disk on a worker
 *                         thread, a frame or a few later. A save at once (the opening screen's, on leaving the game)
 *                         waits for one still being written, and a save still out is never written over a later one.
 *                         0: all in the month's frame, as before. The same file either way.
 *   tc.Speed.NationsAside 1 (default): the opening screen's list of countries (TC.grand: a later year is history
 *                         played up to it with the new dice, 0.7 to 1 s for January 1941 in a cloud run, and more for
 *                         each year later) is worked out on the rules' own thread, as an order's answer is, while the
 *                         screen says so; it is asked when a year is picked and every time the screen opens, Escape
 *                         from the war included, where it was worked out in the press's frame. 0: in the press's
 *                         frame (a year picked: three frames after it), as before. The same list either way.
 *   tc.Speed.MonthAside   0 (default, until the Mac has timed it): the other nations' months, played when he ends his
 *                         (TC.endMonth: 0.35 to 0.8 s on the Europe-and-Americas chart and 1.0 to 1.7 s on the whole-world
 *                         map in a cloud run, the far map's answer some 1.9 MB of text) are played and read on the rules'
 *                         own thread, as an order's answer is, so the table's frames go on while they are; the bell rings
 *                         at the press as before, and the watch or the month's card follows once they are in. The table
 *                         takes no order meanwhile (IsAnswering), and a step run waits for it (IsBusyForSteps). A run that
 *                         takes pictures plays it at once. 1 on; 0 in the press's frame, as before. The same month either way.
 *   tc.Speed.PicturesAside 1 (default): a card's unit pictures (the arsenal's, a province's raise list, the bigger
 *                         unit card, a page's machines, a fleet's ships) that have not been taken yet are each a model
 *                         built and photographed in the studio, and a card opened for the first time took all of them in
 *                         the press's frame. The card now stands at once with each picture's place kept at its size, and
 *                         the pictures are taken one a frame after it (PortraitOwed in the log), each appearing in its
 *                         place. A run that takes pictures takes them at once. 0: all in the press's frame, as before.
 *                         The same pictures either way, a few frames later.
 * (Release 2, 22 December 2026, from the logs of Brian's own sittings: a start screen that cost 17 to 28 ms of the game's
 * thread a frame, an older copy left drawing behind his game for six hours, and an evening on the battery's Low Power
 * Mode. Each 0 here and set to 1 by release 2's ship list.)
 *   tc.Speed.CalmMenus    1: a card that is drawn smaller to fit (the start screen, the month's card, the research
 *                         chart) keeps the scale it found while nothing it rests on has changed, so that its text is
 *                         measured once a frame at the one scale it is drawn at and keeps its shaping (SFitBox,
 *                         SteadyLayout.h). 0: Unreal's own box, which measures all of it twice a frame, at full size and
 *                         at its scale, every line shaped afresh each time. The same picture either way.
 *   tc.Speed.Waste        1: no pictures drawn that nobody sees (WastedPictures.h): 62 a second at most, 30 where nobody
 *                         has touched anything for a while and nothing is under way, 10 where the window stands behind
 *                         another (30 with a battle or the month on it). Put in force as tc.Speed.FrameCap is; a lower
 *                         cap stands. 1 only in a game played from the Play icon (IsPlayersRun): a test's run keeps the
 *                         frames it always had. 2: in any run. 0: as before.
 *   tc.Speed.Tell         1: says once, quietly, that Low Power Mode is on or another copy of the game is open
 *                         (SlowedMac.h). 0: nothing said.
 * And those that are off until a run on the Mac says otherwise:
 *   tc.Speed.Size         0 (default): the picture drawn at the size the window gives it. 1: that size follows the
 *                         graphics chip (PictureSize.h): two seconds that fall short of tc.Speed.SizeAim (50), or of a
 *                         lower cap, with the chip the reason, take it down by at most a tenth, never under
 *                         tc.Speed.SizeLeast (0.85) of its own, and it comes back a small step at a time, each on
 *                         trial for twelve seconds. The lettering keeps every pixel. As Waste, 1 is the Play icon's
 *                         game alone and 2 any run. In a land battle alone (since 24 December 2026; tc.Speed.SizeTable 1
 *                         has it on the campaign's table, at sea and in the air too, where at 85 hundredths the men
 *                         counts on the table's army flags blur). It changes the picture a little in the heaviest
 *                         minutes: off until the hot Mac's times and the art director's pairs.
 *   tc.Speed.FrameCap     0 (default): the frames are free, as before. A cool Mac draws 80 to 97 pictures a second
 *                         for a screen that shows 60 (capture 4, runs K to N), and the chip's work for the rest is only
 *                         heat, on a Mac with no fan. 20 to 240: the game holds itself to that many frames a second
 *                         (t.MaxFPS, set by code: a value set by hand or by -TheaterSet stays as it is). -1: each frame
 *                         waits for the screen's own refresh instead (r.VSync 1). Seen at once; set back to 0, both are
 *                         put back as they stood. The same picture either way. A capped game sleeps between frames, and
 *                         macOS stretches those sleeps when the screen is dark or the window hidden (capture 4's void
 *                         run Q, 21 to 26 frames a second): so a timing with a cap wants a lit screen and the window in
 *                         front, and the log's line on held frames (below) says whether it had them.
 *   tc.Speed.Pace         0 (default): nothing, as before. 1: a steady pace by the Mac's own word on its heat (the
 *                         speed hunter's finding 1, 27 November: in all eleven fair legs of the Mac's P56 the chip's
 *                         time for a frame stepped up by a quarter to nearly a half 25 to 35 s after the Mac first said
 *                         heavy heat, whatever the battle was doing; the same battle second read 60 frames a second in
 *                         the leg whose heat came nine seconds later and 48 in the other two). While the Mac is cool
 *                         nothing is touched. When it says moderate the game holds itself to tc.Speed.PaceWarm frames
 *                         a second (50), and when it says heavy or worse, to tc.Speed.PaceHot (45): the cap is put in
 *                         force as tc.Speed.FrameCap's is, and a lower tc.Speed.FrameCap stands. A step is lifted once
 *                         the Mac has said the lower level for tc.Speed.PaceRest seconds together (60), twice as long
 *                         for each time it warmed again soon after a lift. The Mac's word is coarse (the speed
 *                         guardian's audit, 28 November: moderate while the chip was still slowed, and the chip
 *                         answers more work in 25 to 110 s), so a lifted step is on trial for tc.Speed.PaceTrial
 *                         seconds (150; 0 none), judged in stretches of five seconds: the first stretch under 95 in
 *                         100 of the frames the lifted step asks takes the step back (a relapse if it had held a
 *                         stretch first; no relapse if it fell at once, but such falls one after another are tried
 *                         again after the plain rest, twice it, then four times it), and no further step is lifted
 *                         while one is on trial. Only a lift that leaves the pace's own cap is tried. Frames the
 *                         system held (the window not in front, the cap's wait overrun) and hitches (three frames'
 *                         time or more) are left out; a stretch or a trial with over a tenth of its seconds left
 *                         out is not judged, and the lift stands. Once the Mac has said nominal heat for a plain rest together
 *                         the longer rests learnt of a warm Mac are let go: that is its real word for cool (the
 *                         relapses of steps lifted on nominal itself are kept). The pace
 *                         only ever asks for fewer frames: it does not take the place of the screen's refresh unless
 *                         its cap is under 60, and a t.MaxFPS already at or under its cap is left. tc.Speed.PaceTry
 *                         (0, 1, 2; -1 the Mac's own) tells the pace a heat for a test, for tc.Speed.PaceTryFor seconds
 *                         (0: for good) and nominal after, so that one run walks a lift. The same picture either way;
 *                         nothing is done where the machine does not tell its heat. With the switch off the log is as
 *                         it was, letter for letter. It is ticked from the player's tick, which stands still while the
 *                         engine is paused (the whole-look timing's held views): so does the pace.
 *   tc.Speed.LeanLand     0 (default): nothing, as before. 1: a land battle lays the settings in
 *                         tc.Speed.LeanLandSet (name:value;name:value) once everything of its own is set and lifts
 *                         them as it ends: a lighter frame for the battle alone. As it stands the set is the sun's shadow detail
 *                         half way from the battle's to the map's, the soft shadow's rays halved and the upscaler's
 *                         lighter history, the set the Mac's S1b prices and pictures as "lean". Each setting is laid
 *                         at the rank it already has, so nothing is held against a later change of its quality group;
 *                         one set by hand or by -TheaterSet is left alone. The lift puts back only a setting that
 *                         still reads as it was laid and whose quality group has not been laid again since: one
 *                         changed since is left and named, and the line counts what was read back. Not laid where the battle keeps the map's light (-TheaterLandMapLight). It
 *                         changes the picture a little: off until the art director has passed the pairs.
 *   tc.Speed.HighMap      0 (default): nothing, as before. 1 (or more): from high up, over 16,000 the lamp throws no
 *                         shadows (r.ShadowQuality 0): from there only the pieces' poles and plates still throw one, a
 *                         pixel or two long; the railways, whose ink has faded to nothing over 12,500, are not drawn at
 *                         all; and over 14,000 the graphics chip is not asked of every model whether another hides it
 *                         (r.AllowOcclusionQueries 0, as a land battle has it). Each is laid at the rank it has and put
 *                         back 1,500 lower, or as a sea or air battle takes the view. The hot MacBook Air, 22 December
 *                         2026: 52.1 frames a second without, 59.7 with; the shadows are the whole gain (until then 1
 *                         was the other two, which gave none, and 2 all three).
 * And the log's line on held frames, each five seconds: the cap in force, how long the engine waited each frame to
 * keep to it and by how much its waits overran what it asked, and in how many frames the game's window was in front.
 * And the log's line on the machine itself, each five seconds, on a Mac: the system's own word on its heat (nominal,
 * moderate, heavy, trapping, sleeping: a Mac with no fan slows its own chip when it is hot) and how many of the chip's
 * cores the game and the other programs kept busy; and, where the rules run in their helper, the helper's own share
 * after them (it is a process of its own, and was counted among the other programs until 28 November). Capture 3's four runs were on a Mac that slowed part way through
 * the first, and nothing in the log said so but the chip's time for the same view.
 * And two for measuring only, which change the picture and are not to be left off without the art director:
 *   tc.Speed.TownShadows  1 (default): the near towns throw shadows. 0: they do not.
 *   tc.Speed.TrainShadows 1 (default): the trains throw shadows. 0: they do not.
 * And two more for measuring only, empty as they come and never a look of the game's (24 December 2026):
 *   tc.Speed.ProbeHide    While it is set, the kinds of part it names are left out of the picture and of the shadows:
 *                         the starts of their names as the census prints them, joined by plus signs
 *                         (LandCrowd+LandFelled). What one kind costs inside one fight (-TheaterLookTime's turns),
 *                         where a show flag only says what all shadows or all instanced meshes cost. Emptied or
 *                         changed, every part is put back as it was.
 *   tc.Speed.ProbeNoShade The same for a kind's shadows alone: it is drawn as ever and throws none.
 * And a third for measuring only, empty as it comes (25 December 2026):
 *   tc.Speed.ProbePaint   While it is set, one part of a number of a paint's is made the value given, on every paint
 *                         the game itself has told that number: FieldHow.x:1@1.25 makes the fields' FieldHow begin
 *                         with 1 where it begins with 1.25 (snow as before the row snowmud); several joined by plus signs. What
 *                         a look costs that a paint's own arithmetic draws, with no part to hide. Emptied or changed,
 *                         every paint has its number back. Its reading is Campaign/ProbePaint.h, proved in the cloud
 *                         by Tools/probe_paint.
 * And one that is off until the Mac has timed and pictured it (24 December 2026):
 *   tc.Speed.FarShade     0 (default): a far vehicle's shadow is thrown by her far pieces, as before: 5,000 to 8,000
 *                         triangles a hull, drawn again into the shadow pages every frame she drives. 1: by a coarse
 *                         copy of each piece that is never drawn itself (Battle/FarShade.h, FLandCrowd::ShadeTwins):
 *                         about half the triangles, the shadow's outline within 0.10 m of the piece's own from any
 *                         sun (Tools/far_shade/run.sh checks every model). 2: a bolder copy, a third of the
 *                         triangles. 9: the piece's box, to measure what the shadow pages cost apart from the
 *                         triangles. Read every frame.
 *   tc.Speed.FarShadeTurns 1 (default): with tc.Speed.FarShade, every coarse copy is given its new places every frame.
 *                         2 to 4: the copies take turns, one in so many a frame, so that as small a share of the
 *                         shadow pages under driving vehicles is drawn again in a frame; a shadow is then a frame or
 *                         more behind her vehicle (some 15 cm a frame at x1, 60 at x4). STILL FOR MEASURING.
 *   tc.Speed.StillLeaves  0 (default): whatever the wind bends in a land battle is drawn into the picture's map of
 *                         movement every frame, as Unreal does for every material that moves its own points: the
 *                         whole wood and the grass a second time a frame, the far trees too, which do not sway at
 *                         all (Vinnitsa's general's view on the Mac, 24 December 2026: 1.3 of that pass's 1.9 ms).
 *                         1: the grass, corn and flowers round the eye write none. 2: the trees, hedges and shrubs
 *                         write none. 3: neither. They sway as ever and are drawn in the plain depth pass instead;
 *                         the smoothing between frames then takes a swaying leaf for a still one, which may blur
 *                         or shimmer the nearest leaves: TO BE LOOKED AT on the Mac before anybody is given it.
 *                         Read every frame (ALandBattle::TurnStillLeaves: the copies' proxies are made again when
 *                         it turns, for a measurement's turns; never in play).
 *   tc.Speed.WarmField    0 (default): a land battle's own meshes (a vehicle's body and tracks, a man near the eye,
 *                         the smoke and dust, a muzzle's flare, the marks of tracks) have their shaders and pipelines
 *                         made by the Mac the first time one of them is drawn, in the middle of the fight: Unreal
 *                         prepares a paint ahead for its own kinds of mesh as they are registered, and the game's
 *                         procedural meshes are not of those kinds. On the Mac, 24 December 2026, Vinnitsa stood
 *                         still for about a second (five frames of 200 to 240 ms) a second into the fight, as the
 *                         first tree went over and threw its earth, and for 0.4 s at the film's first close shot.
 *                         1: as the field comes up, one small sheet in each paint those meshes wear is hung round
 *                         the eye for a second or so, its two triangles of 2 mm behind and above the lens where no
 *                         picture holds them, and with them one fallen copy of each of the field's kinds of tree
 *                         and one plate of roots, as a knock-down makes them; so the same work is done while the
 *                         picture still stands at the opening. Nothing of it is in the picture. Read once, as a
 *                         land battle's first frame is drawn. LandBattleWarm.cpp. Timed on the Mac once, 24 December
 *                         2026 (the fifth test build, Vinnitsa's billed step run): no pipeline made in the 198
 *                         frames after the fight began (11 before) and none of the five standing frames; the field
 *                         no longer in coming up. The variable comes 0; the ship list's row "warmfield" sets it on
 *                         (Brian's card of 24 December 2026), for as long as the Mac's nights show the same.
 *   tc.Speed.WarmTwins    (with tc.Speed.WarmField) 0 (default): the opening's shelf holds what it held. 1: and one
 *                         twin of every kind of instanced mesh the battle has made by then, whether one of the kind
 *                         is drawn yet or not: two copies a thousandth of their size behind and above the lens, in
 *                         the kind's own mesh and paints, with its shadow, its custom depth, its moving or standing
 *                         and its wind. Why: Unreal asks for an instanced mesh's pipelines as the mesh is
 *                         registered, but in a game run from the editor's binary a paint's shaders come only when
 *                         a mesh in it is first drawn, so a kind no instance of which is in the opening's picture
 *                         has its shaders and pipelines made in the fight after all. On the Mac, 24 December 2026,
 *                         with the shelf hung: the film's first close shot of men stood 115 ms and its first close
 *                         shot of a vehicle 153 ms, each with one paint first drawn; the men's nearer levels wear
 *                         M_LandCloth where the farthest, the only one in the general's view, wears M_LandClothFar
 *                         (Battle/LandCloth). Kinds are told apart by their paints, their ways and the layout of
 *                         their mesh's points; while the shelf hangs the battle's parts are looked through again
 *                         every few frames, for a live battle's men come with its first piece. A twin draws its
 *                         mesh's nearest level alone. Nothing of it is in the picture. Read once, as a land
 *                         battle's first frame is drawn. LandBattleWarm.cpp. Not timed on the Mac: off until it is.
 *   tc.Speed.WarmTell     0 (default): nothing. A measurement's tool and never a look of the game's. 1: through a
 *                         land battle every kind of mesh and paint the Mac draws for the first time after the
 *                         battle's opening is named in the log as it comes ("Land battle: first drawn at ..."),
 *                         with the part that wore it, the battle's second, whether in the picture or outside it
 *                         (a shadow, the picture's edge) and whether the kind was on the field since the opening,
 *                         so that a freeze the frame recorder shows at a moment of the fight has the names of what
 *                         was new there; the engine's own account of pipelines made late (r.PSOPrecache.Validation)
 *                         is not in the editor's binary the game is run from (Mac, 24 December 2026). A kind
 *                         tc.Speed.WarmField's shelf stood for is drawn in the opening, and not named. 2: and one
 *                         still is taken while that shelf hangs, into the run's picture folder, to show that
 *                         nothing of it is in the picture. Read once, as a land battle's first frame is drawn.
 *                         LandBattleTell.cpp.
 *   tc.Speed.SettleAhead  0 (default). 1: a piece of a land battle's torn ground that has stood unchanged for three
 *                         seconds is worked out for its static mesh on another core, two pieces at a time, and the game
 *                         thread only lays it, a frame or two later (ALandBattle::TornMadeAhead, Battle/StraightMesh.h's
 *                         Prepare and Finish). Before, the game thread did it all: 20.8 ms a piece at Normandy, 22.5 over
 *                         a frame's mean in the middle of 1,202 of the 1,740 five-second windows with a hitch in all the
 *                         Mac's land battles (24 December 2026), the commonest stutter there is. tc.Speed.StraightMesh
 *                         takes most of that away where it stands; this halves what it leaves (0.21 ms a piece for 0.44 in
 *                         the cloud, over a stand-in for Unreal: Tools/settle_ahead, which holds every piece of two played
 *                         battles to the same points and triangles, to the bit). Read once a frame.
 *   tc.Speed.StraightCloth 0 (default). 1: the meshes of a land battle's dressed men, their bodies, heads and helmets at
 *                         every size, are worked out and laid in the form the graphics chip reads over all the cores at
 *                         once, and the game thread only finishes them (Battle/LandCloth.cpp's MakeReady,
 *                         Battle/StraightMesh.h's Prepare and Finish). Before, the game thread made them one after
 *                         another through Unreal's editing format, some 4 ms a mesh: that is what the picture stands for
 *                         as a battle's first men come, a third of a second for 92 meshes at Vinnitsa and a whole one for
 *                         266 at Normandy, and a sixth again in the middle of that fight as men of two new kinds arrive
 *                         (the Mac, 24 December 2026). Read as men come. The same points, triangles, colours and
 *                         settings in the same order, held to the old way's by Tools/straight_cloth, so the same
 *                         picture, on less memory a point (four or five pairs of coordinates for eight). Since 25
 *                         December 2026 the ship list's row "straightcloth" sets it on, by Brian's card, while the Mac
 *                         shows no fault of it.
 *   tc.Speed.BattleCard   0 (default). 1: a land battle the player fights opens behind a title card, its name and date on
 *                         black, which goes up before the field is laid and clears once the men and vehicles are there
 *                         and eight frames in a row were quick; the battle's clock stands with it. Before, the
 *                         campaign's map stood still 3 to 8 s after the click, and then the field, shown for a blink,
 *                         stood still again three to seven times, 0.8 to 2.2 s in all (26 battles' openings on the Mac,
 *                         24 December 2026). It hides those waits and does not shorten them. The first of these switches
 *                         that the player sees: Brian's card of 25 December 2026, "Show the name and date", and since then
 *                         the ship list's row "battlecard" sets it on, while the Mac shows no fault of it.
 *                         "-TheaterNoBattleCard" leaves it out of a run. Read as a battle opens.
 *                         Battle/LandBattleCard.cpp, Battle/BattleOpening.h (when it may lift), Tools/battle_card.
 *   tc.Speed.QuickField   0 (default). What is done on more than one core between the click on a land battle and its field, the
 *                         one long frame in which the campaign's map (or tc.Speed.BattleCard's black) stands still: 7.4 s
 *                         at Normandy, 3 to 4 elsewhere, all of it on the game thread (the Mac, 24 December 2026). The sum of
 *                         1: the soldiers' files and their gore twins read, posed and dressed by the engine's workers from
 *                         before the ground is begun (Battle/LandSoldiers.h; 1.35 of Normandy's seconds, one file after
 *                         another before); 2: the ground's rows, parcels, tiles and trees shared out over the cores
 *                         (LandField::Field::Share; 1.2 s); 4: the ground's meshes, the clutter's sample, the things' kinds and
 *                         their meshes' buffers worked out over the cores, and only finished on the game thread, past
 *                         Unreal's editing format as tc.Speed.StraightMesh does (Battle/StraightMesh.h's Prepare and Finish;
 *                         4.2 s with the laying itself); 8: the models of its tanks, guns and lorries read and painted
 *                         over the cores, a model each (LandKit::Battle::Load; 0.15 to 0.6 s). 15: all four. The same ground to
 *                         the bit (Tools/quick_field), the same men and vehicles, the same meshes and copies in the same
 *                         order. Read as a battle opens; the log's lines
 *                         "Land battle: the ground's things by their parts" and those that name this switch say what each
 *                         took.
 * (25 December 2026, the calm tour of a month's end; found by the whole-game thread in the Mac's logs of 24 December.)
 *   tc.Speed.SteadyGlide  0 (default): the campaign eye's calm travel eases by each frame's own length. A stop of the
 *                         tour near the player lays the whole war as it stood at that step in the frame that sends
 *                         the eye on (some 0.4 s on the whole world), and the month's last picture is laid in the frame
 *                         that sends it home (0.6 s): the frame after such a stall carries the eye most or all of its
 *                         way in one step, a cut where the calm tour (tc.UI.SmoothMonth) meant a glide. 1: on a calm
 *                         travel (the tour, the way home, a moment at the front) a long frame counts as a thirtieth of
 *                         a second (as the sides view's fade has it), so the eye sets off from where it stood once the
 *                         table moves again; and the way home's second and a half is of travel, not of the clock.
 *                         Nothing drawn changes. The log's
 *                         lines "Calm travel: a frame of N ms fell in the eye's travel ..." are written either way,
 *                         in a flight and in a played month alike.
 * And the census's line of kinds on screen gives an instanced kind's copies and their triangles at the model's finest
 * level (a far vehicle's piece has one level, and is drawn with all of them however small it stands).
 */
CSV_DECLARE_CATEGORY_EXTERN(Theater);

namespace TheaterSpeed
{
	/** True while the speed log is being written (read once a frame, on the game thread). */
	bool IsLogging();

	/** ("-TheaterSet=name=value,...") Sets the console variables the command line names, once: as the table begins to be laid. */
	void ApplyCommandLineSets();

	/** Whether this is a game somebody plays: started with the Play icon's own words and no others of the game's (a
	 * test, a film or a timing has more, or -unattended). Game thread first, the same answer all run. */
	bool IsPlayersRun();

	/** tc.Speed.Waste: what the table is doing, told by the player's tick just before NoteFrame: whether the start screen
	 * is up, and whether something is under way that is watched with no hand on it (a battle, the month, a film). */
	void NoteTable(bool bStartScreen, bool bUnderWay);

	/** tc.Speed.HighMap: whether it is on; and its settings laid or lifted for the eye's height over the table, told once a
	 * frame by the player's tick with whether a battle's or a raid's camera has the view, and whether it is a land battle's. */
	bool HighMap();
	void TrimHighMap(double Height, bool bScene, bool bLandBattle);

	/** Once a frame, from the player's controller: keeps the frame count, and writes the summary when it is due. */
	void NoteFrame(float DeltaSeconds, UWorld* World);

	/** The rules' helper (the JavaScript shell FRulesHost starts, a process of its own): begun (true), or about to be
	 * ended (false, told while it still runs). The log's line on the machine then gives its work as a figure of its
	 * own, "; the game's rules helper 0.007, counted with neither", and no longer among "other programs". Any thread. */
	void NoteRulesHelper(int32 ProcessId, bool bBegun);

	/** tc.Speed.LeanLand: a land battle's lighter frame, laid once the battle has set everything of its own (its light,
	 * its picture's size) and lifted as it ends, before the battle's own trims are put back. Nothing with the switch
	 * at 0, and nothing where the battle keeps the map's light (bBattleLight false: -TheaterLandMapLight). */
	void LayLeanLand(bool bBattleLight);
	void LiftLeanLand();
	/** The last five seconds the log closed (its line "Speed: N s, F frames a second (worst frame W ms ..."): false before
	 * the first. For a reader that prints them beside its own counts, so that there is one meter (the air battle's
	 * timing eye, -TheaterAirTimeEye, which turns the log on). Game thread. */
	bool LastWindow(double& Seconds, double& FramesASecond, double& WorstMs);

	/** A call into the rules has been answered: how long it took, and whether it was answered from the memo. */
	void NoteRulesCall(const FString& Function, double Seconds, bool bFromMemo);

	/** The switches above, as they stand now. */
	bool TownSquares();
	bool TownShadows();
	bool SmokeTrim();
	bool RulesMemo();
	bool TrainShadows();
	bool OneEye();
	bool FineAside();
	bool StillMeshes(); // (on any thread)
	bool HoldersLock();
	bool KeptHeights();
	bool DressSteps();
	bool FogAside();
	int32 ModelWarm(); // 1 reads the model files ahead on a thread of its own, 0 in the frame that first asks, as before
	int32 ModelWarmMB(); // the megabytes of read models after which the queue leaves the files no nation is named for
	int32 ModelWarmSea(); // (tc.Speed.ModelWarmSea) 1 also queues the carrier aircraft a sea battle can show; 0 leaves them to the frame that first shows one
	bool RegionGrid();
	bool RiverInks();
	bool FrontWeights();
	bool PictureOnce();
	bool BordersKept();
	int32 SheetShelf(); // how many fine sheets are kept on the shelf: 0 for none, as before
	double TileTime(); // the ms of tiles stood up in a frame: 0 for no limit, as before
	int32 QuietModel(); // 0 as before, 1 one thread a sheet, 2 the background's priority, 3 its own lowest thread, 4 and background work on a Mac, 5 as 3 with helpers of its own
	int32 SheetHands(); // (tc.Speed.SheetHands) those helpers: 0 without tc.Speed.QuietModel 5
	bool StandOne();
	bool SkyTrim(); // (tc.Speed.SkyTrim) a land battle's clouds drawn only where they could be seen: false the whole mesh, as before
	bool SkyOnce(); // (tc.Speed.SkyOnce) a land battle's clouds painted once, at the strength of two coats: false twice, as before
	bool LeanPuffs(); // (tc.Speed.LeanPuffs) the effects kit's points written straight in the graphics chip's form: false through the procedural mesh's sections, as before
	bool BriskPuffs(); // (tc.Speed.BriskPuffs) the effects kit's puffs worked out all points at once: false one after another, as before
	bool PuffsCores(); // (tc.Speed.PuffsCores) the effects kit's puffs laid over several cores: false one after another on one, as before
	bool NewsCores(); // (tc.Speed.NewsCores) a live land battle's pieces read by their three readers at once, and the vehicles worked out and posed over the cores: false one after another on the game thread, as before
	bool TightFilm(); // (tc.Speed.TightFilm) the effects kit's filmed pieces cut to what their pictures show: false whole squares, as before
	bool LeanTracks(); // (tc.Speed.LeanTracks) a near track's links sent as places alone, straight to the chip's buffer: false the whole track, as before
	int32 LeanFoam(); // (tc.Speed.LeanFoam) a sea battle's foam: 0 through the procedural mesh, as before; 1 straight to the chip's buffers; 2 and worked out over the cores
	bool SwimmersMoved(); // (tc.Speed.SwimmersMoved) of the men in the water only their places sent: false every copy of a pose made again, as before
	int32 PlainSea(); // (tc.Speed.PlainSea) a battle's sea: 0 the whole paint everywhere, as before; 1 without the parts that never show; 2 and an air battle's in blocks, the far ones without breaking waves
	int32 PlainLand(); // (tc.Speed.PlainLand) the campaign map's land: 0 the whole paint everywhere, as before; 1 each sheet without the parts of it that never show there
	bool StraightMesh(); // (tc.Speed.StraightMesh) a land battle's still meshes handed straight to the drawing buffers: false through the editing format, as before
	bool SettleAhead(); // (tc.Speed.SettleAhead) a land battle's settled torn ground worked out on another core: false on the game thread, as before
	bool StraightCloth(); // (tc.Speed.StraightCloth) the dressed men's meshes worked out over the cores and handed straight to the drawing buffers: false one after another through the editing format, as before
	bool BareParts(); // (tc.Speed.BareParts) a far vehicle's own empty parts passed over: false as before
	bool TornShade(); // (tc.Speed.TornShade) the tracks' marks cast no shadow, and settled torn ground stands still: false as before
	bool SpareMen(); // (tc.Speed.SpareMen) the men's work that nothing reads left out (LandMen::Crowd::SetSpare): false as before
	bool PlainPiece(); // (tc.Speed.PlainPiece) a live land battle's pieces: their two long lists read as they go (LandFeed::AppendDelta): false whole into a tree, as before
	bool KeepShade(); // (tc.Speed.KeepShade) a felled tree's shadow alone drawn again, not its whole kind's: false as before
	int32 FarShade(); // (tc.Speed.FarShade) a far vehicle's shadow thrown by a coarse copy of her pieces, and how coarse (1, 2; 9 her box): 0 by the pieces, as before
	int32 FarShadeTurns(); // (tc.Speed.FarShadeTurns) those copies given their new places one in so many a frame: 1 all, as before
	int32 StillLeaves(); // (tc.Speed.StillLeaves) what the wind bends leaves out of the picture's map of movement: 1 the grass round the eye, 2 trees and shrubs, 3 both; 0 none, as before
	bool WarmField(); // (tc.Speed.WarmField) the paints of a land battle's own meshes drawn once outside the picture as the field comes up: false as before
	bool WarmTwins(); // (tc.Speed.WarmTwins, with tc.Speed.WarmField) and a twin of every kind of instanced mesh the battle has made, drawn yet or not: false as before
	int32 QuickField(); // (tc.Speed.QuickField) a land battle's field made ready over the cores: the sum of 1 the soldiers' files, 2 the ground, 4 the meshes, 8 the vehicles' models; 0 all on the game thread, as before
	bool BattleCard(); // (tc.Speed.BattleCard) a live land battle opens behind a title card, from before its field is laid until its picture runs: false the map and then the field standing still, as before
	constexpr float SteadyGlideStep = 1.0f / 30.0f; // (tc.Speed.SteadyGlide) the most seconds one frame counts for on the eye's calm travel
	float GlideStep(float DeltaSeconds); // (tc.Speed.SteadyGlide) the seconds a frame counts for on the eye's calm travel: its own, as before, or at most SteadyGlideStep
	void NoteGlide(float DeltaSeconds, double Left, double Far, float Rate); // (tc.Speed.SteadyGlide) the log's line when a long frame fell in a calm travel with a way still to go
	bool HoldAway(); // (tc.Speed.HoldAway) the table's per-frame work left while it is put away under an air or a sea battle: false done all the same, as before
	bool SeaAside(); // (tc.Speed.SeaAside) a sea battle's effects kit drawn on another core while its foam is laid: false one after the other, as before
	bool EasePace(); // (tc.Speed.EasePace) a live land battle's clock above x1 slows while what the rules have decided runs short: false it runs into the end of it and stands, as before
	int32 WideStride(); // (tc.Speed.WideStride) a live land battle's drawn men above x1: 0 moved on at every step of the rules, as before, 1 every other one while the rules are short of time, 2 every other one always
	double PictureShare(); // (tc.Speed.PictureSizes) the share of the window's lines the picture is drawn in, 0.4 to 1, for a battle's sizes that go by pixels: 1 the window's own measure, as before
	int32 WarmTell(); // (tc.Speed.WarmTell; a measurement's tool) 1 the kinds of mesh and paint first drawn after a land battle's opening named in the log, 2 and a still while the opening's shelf hangs: 0 neither, as before
	int32 ShowSpread(); // the points of towns' and trees' squares newly shown in a frame: 0 for no limit, as before
	bool MonthSpread();
	bool MonthQuick(); // (tc.Speed.MonthQuick) a new month laid the short way: false as before
	bool SkyAside(); // (tc.Speed.SkyAside) a changed sky worked out off the game thread and laid a few frames after: false in the frame that asks, as before
	bool SidesKept();
	float SidesFade(); // (tc.Speed.SidesFade) the seconds the sides view fades in and out over: 0 at once, as before
	double TreesSpread(); // (tc.Speed.TreesSpread) the ms a frame the woods' month turn may take: 0 all in the month's frame, as before
	bool TreesEven(); // (tc.Speed.TreesEven) the woods' turn a square at a time while the frame's ms last, those in sight counted by their points too: false by a square's average cost, as before
	double ParkedSpread(); // (tc.Speed.ParkedSpread) the ms a frame the airfields' parked aircraft may take to be made as the eye comes close: 0 all in one frame, as before
	bool StillShade(); // (tc.Speed.StillShade; on any thread) a still model says its shape cannot change, so its shadow is kept: false drawn again every frame, as before
	bool PieceShade(); // (tc.Speed.PieceShade) a piece's model made again keeps the shadow the table gave the piece: false throws one until the eye has been close, as before
	bool PieceStill(); // (tc.Speed.PieceStill) a piece's body without a wake is a still model: false a plain procedural mesh, as before
	double PiecesSpread(); // (tc.Speed.PiecesSpread) the ms a frame new models of armies and fleets nobody can see may take: 0 all in the frame that lays the war, as before
	bool KeepShips(); // (tc.Speed.KeepShips) a fleet made again keeps the ships that stand there where they are the ones it asks for: false all of it made again, as before
	bool CardAside(); // (tc.Speed.CardAside) the attack card's forecast asked on the rules' thread: false in the press's frame, as before
	bool HandAhead(); // (tc.Speed.HandAhead) what an army asks as it is taken in hand, asked ahead on the rules' thread while the pointer rests on its flag: false in the press's frame, as before
	bool BargainsAhead(); // (tc.Speed.BargainsAhead) the map's look at the bargains asked together with an order that changes the war: false in the frame after it, as before
	double LanesSpread(); // (tc.Speed.LanesSpread) the ms a frame the bargains' ribbons may take to be put on the ground when the eye's height asks for them again: 0 all in the frame that asks, as before
	bool WarSpread(); // (tc.Speed.WarSpread) a war begun is laid a step a frame under a plate: false all in the press's frame, as before
	bool SaveAside(); // (tc.Speed.SaveAside) the month's save written out off the game thread: false in the month's frames, as before
	bool NationsAside(); // (tc.Speed.NationsAside) the opening screen's countries worked out on the rules' thread: false in the press's frame, as before
	bool MonthAside(); // (tc.Speed.MonthAside) the other nations' months played and read on the rules' thread: false in the press's frame, as before
	bool PicturesAside(); // (tc.Speed.PicturesAside) a card's unit pictures not yet taken are taken one a frame after it stands: false all in its frame, as before
	/**
	 * A run that only takes pictures ("-TheaterShots=<folder>" with no "-TheaterSteps="): the photographer arranges each
	 * picture the moment it asks, so the switches above that spread a press over frames (WarSpread, NationsAside,
	 * PicturesAside) keep it at once there. A step run puts its pictures in a -TheaterShots= folder too, but its step
	 * player waits while the table is busy (IsBusyForSteps, a war being laid or a list being worked out among it), so it
	 * plays them as a player meets them: the Mac's A/B of each switch is a step run. (Map run 9, 23 November: with this
	 * read as any -TheaterShots= run, WarSpread's B laid the war at once and could not be measured.)
	 */
	bool PictureRun();

	/**
	 * (tc.Speed.QuietModel.) Stood on a thread while it models a fine sheet quietly: the loops under it that would
	 * spread over the cores (ModelLoop) run on that thread alone (1, 3, 4), or spread at the background's priority (2),
	 * or are shared with the sheet's own helpers (5).
	 * Elsewhere, and with the switch off, they spread as they always have.
	 */
	struct FQuietModelling
	{
		explicit FQuietModelling(int32 How); // (QuietModel's number, read on the game thread and brought here)
		~FQuietModelling();
		FQuietModelling(const FQuietModelling&) = delete;
		FQuietModelling& operator=(const FQuietModelling&) = delete;

	private:
		int32 Was = 0;
	};
	/** What a loop of a sheet's modelling is told: the engine's own word on it, or the helpers that share it. */
	struct FModelLoop
	{
		EParallelForFlags Flags = EParallelForFlags::None;
		TheaterSheetCrew::FCrew* Crew = nullptr;
	};
	/**
	 * How a loop of a sheet's modelling is to run on this thread: spread over the cores as ever (AsEver: the loop's own
	 * word for that), or, under an FQuietModelling, as that asks.
	 */
	FModelLoop ModelLoop(EParallelForFlags AsEver = EParallelForFlags::None);
	/** The engine's ParallelFor for a loop with ModelLoop's word (found by that word's type): the engine's own, or shared with the crew. */
	void ParallelFor(int32 Num, TFunctionRef<void(int32)> Body, FModelLoop How);
	/**
	 * (tc.Speed.QuietModel.) Sets a fine sheet's modelling going aside and returns the future that says when it is
	 * done: on the engine's pool as before (0, 1, 2), or on a thread of its own at the lowest priority (3, 4, 5), with
	 * so many helpers beside it, of the same priority, for the loops under an FQuietModelling of 5.
	 */
	TFuture<void> ModelAside(int32 How, TUniqueFunction<void()> Work, int32 Hands = 0);

	/**
	 * What was made in a frame, for the speed log (on any thread): a long frame is followed by a line of these, and
	 * every five seconds has their sum. Counted only while the log is written.
	 */
	enum class EMade : uint8
	{
		Tiles, // tiles of ground stood up (BuildLandTile)
		StillModels, // still models handed to the draw thread (a UTheaterStillMesh's proxy made)
		StillPoints, // ...and their points
		ShadowFlips, // pieces whose body began or stopped throwing a shadow (its model is handed over again)
		SheetsModelled, // fine sheets whose modelling ended
		SheetsShelved, // fine sheets stood down onto the shelf
		SheetsFromShelf, // ...and taken off it again
		SheetsDropped, // fine sheets dropped whole
		Count
	};
	void NoteMade(EMade What, int32 HowMany = 1);
	/** A still model of this kind ("LandTile", "TreeSquare") was handed to the draw thread, with so many points: a long frame's line names the kinds. */
	void NoteStillKind(FName Kind, int32 Points);
	/** Once a frame, from the map: how many fine sheets are being modelled, stand, and lie on the shelf. */
	void NoteSheets(int32 Modelling, int32 Standing, int32 Shelved);

	/**
	 * (tc.Speed.HoldersLock.) Whose each province is (its holder, its lawful owner and the League's members) is changed
	 * only on the game thread, in ACampaignMapActor::SetHolders, and read on the threads that model the world's fine
	 * sheets as well. A reader stands an FHoldersRead while it reads them (its tables of who holds what, a moment's
	 * work, not the painting that follows); the change stands an FHoldersChange while it writes them. On the game
	 * thread a reader takes nothing, as nothing can change them there while it reads.
	 */
	struct FHoldersRead
	{
		FHoldersRead();
		~FHoldersRead() { Release(); }
		/** Done reading, before the end of the block. */
		void Release();
		FHoldersRead(const FHoldersRead&) = delete;
		FHoldersRead& operator=(const FHoldersRead&) = delete;

	private:
		bool bHeld = false;
	};
	struct FHoldersChange
	{
		/** Only where some sheet is being modelled: otherwise there is nobody to keep out. */
		explicit FHoldersChange(bool bNeeded);
		~FHoldersChange() { Release(); }
		void Release();
		FHoldersChange(const FHoldersChange&) = delete;
		FHoldersChange& operator=(const FHoldersChange&) = delete;

	private:
		bool bHeld = false;
	};

	/**
	 * The eye's view, worked out once and then used for as many points as are wanted: the same answer, to the bit, as
	 * APlayerController::ProjectWorldLocationToScreen(Point, Out, false), which works the whole view out again (the
	 * camera's settings copied, the lens and the screen's shape) for every single point. Make one where a job projects
	 * many points in one go, and not across frames: the camera moves. With tc.Speed.OneEye 0, or where the view cannot
	 * be had, each point is asked of the controller as before.
	 */
	struct FEye
	{
		explicit FEye(const APlayerController* InPlayer);
		bool Project(const FVector& World, FVector2D& OutScreen) const;
		/**
		 * The same for one point of a thing with several (a letter of a word, a corner of a box): in the turn of the world
		 * nearest the eye for the thing's own middle, whichever turn the point itself is nearest in. A thing that lies
		 * over the line half a world from the eye, counted point by point, was torn between two turns, and what was drawn
		 * between its points ran right across the screen: a letter of SARGASSO SEA was a bright line over China.
		 */
		bool ProjectWith(const FVector& Middle, const FVector& World, FVector2D& OutScreen) const;

	private:
		bool ProjectSeen(const FVector& Seen, FVector2D& OutScreen) const;
		const APlayerController* Player = nullptr;
		FMatrix ViewProjection = FMatrix::Identity;
		FIntRect Rect;
		bool bOwn = false;
	};

	/**
	 * (Release 2, the far side: the art director's seam-2, 25 November 2026.) The whole world's chart goes round, and
	 * what the screen draws at a place on the table (a town's plate, a country's name, a badge over a harbour) is given
	 * at the place's own turn of the world, counted from the chart's seam at 141 W. Looked at from the other side of
	 * the seam, that is a whole world from the eye: California had no name from over Hawaii. Told where the eye looks
	 * along the table's east (the world's +Y) and how far round the world is, FEye::Project counts every point in the
	 * turn of the world nearest the eye. Span 0 (a table with edges, and every table until this is called) leaves each
	 * point as it is given, and the answer the same to the bit. The map tells it every frame (UpdateForCamera).
	 */
	void RoundWorld(double EyeAlong, double Span);

	/** (for THEATER_SPEED_SCOPE) */
	int32 SlotFor(const TCHAR* Name);
	void AddTime(int32 Slot, uint64 Cycles);

	/**
	 * (the step player's "set	tc.NAME=VALUE", 25 December 2026) Sets one of the game's own console variables between two
	 * steps, so that one sitting plays the same months both ways of a switch. False, and why in OutSays, where the words
	 * are not NAME=VALUE or name no variable beginning with "tc."; else what it is now and what it was.
	 */
	bool SetByStep(const FString& NameIsValue, FString& OutSays);

	/** Times what is left of the block it stands in, while the speed log is being written. */
	struct FScope
	{
		explicit FScope(int32 InSlot)
			: Slot(InSlot), Start(IsLogging() ? FPlatformTime::Cycles64() : 0)
		{
		}
		~FScope()
		{
			if (Start != 0)
			{
				AddTime(Slot, FPlatformTime::Cycles64() - Start);
			}
		}
		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;

	private:
		int32 Slot;
		uint64 Start;
	};
}

/** Times the rest of the block, under a name: in the speed log, and in the frame recorder's "Theater" columns. */
#define THEATER_SPEED_SCOPE(Name) \
	CSV_SCOPED_TIMING_STAT(Theater, Name); \
	static const int32 UE_JOIN(TheaterSpeedSlot_, __LINE__) = TheaterSpeed::SlotFor(TEXT(#Name)); \
	const TheaterSpeed::FScope UE_JOIN(TheaterSpeedScope_, __LINE__)(UE_JOIN(TheaterSpeedSlot_, __LINE__))
