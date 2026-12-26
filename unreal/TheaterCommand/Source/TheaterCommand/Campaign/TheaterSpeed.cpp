#include "Campaign/TheaterSpeed.h"

#include "TheaterCommand.h"
#include "Async/Async.h" // (AsyncThread: a fine sheet modelled on a thread of its own, tc.Speed.QuietModel)
#include "CoreGlobals.h" // (IsInGameThread)
#include "Campaign/PictureSize.h" // (tc.Speed.Size's arithmetic)
#include "Campaign/ProbePaint.h" // (tc.Speed.ProbePaint's reading)
#include "Campaign/ShaderSpell.h" // (when the engine was at work on materials' shaders: two lines of the speed log)
#include "Campaign/SlowedMacWords.h" // (whether the command line is the Play icon's own)
#include "Campaign/TheaterStillMesh.h"
#include "Campaign/WastedPictures.h" // (tc.Speed.Waste's rule)
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h" // (GEngine->ForceGarbageCollection: tc.Speed.TidyAside)
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h" // (a model's triangles: the census of instanced kinds)
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SceneView.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Materials/MaterialInstanceDynamic.h" // (tc.Speed.ProbePaint: a paint's own numbers)
#include "Misc/ScopeLock.h"
#include "Misc/ScopeRWLock.h" // (FRWLock)
#include "Misc/App.h" // (FApp::IsUnattended: a test's run keeps the engine's clear-out every minute, tc.Speed.TidyAside)
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h" // (GConfig, the scalability file: which quality group names a setting, tc.Speed.LeanLand's lift)
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "RHIStats.h" // (GNumDrawCallsRHI, GNumPrimitivesDrawnRHI: what the chip was sent a frame, the speed log's own line)
#include "ShaderCompiler.h" // (GShaderCompilingManager: how many shader jobs are under way, the speed log's two lines of them)
#include "UObject/UObjectGlobals.h" // (FCoreUObjectDelegates: the engine's clearing out of what is no longer used)
#include "UObject/UObjectIterator.h"
#include <atomic>
#if PLATFORM_MAC
#include <sys/resource.h> // (setpriority, PRIO_DARWIN_THREAD, PRIO_DARWIN_BG: tc.Speed.QuietModel 4; getrusage: the machine's line)
#include <mach/mach.h> // (host_processor_info: how busy the chip's cores are, every program's work together)
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#include <mach/vm_map.h>
#include <pthread.h> // (pthread_from_mach_thread_np, pthread_getname_np: the names of the game's own threads)
#include <notify.h> // (notify_register_check, notify_get_state: the system's own word on how hot it is)
#include <mach/mach_time.h> // (mach_timebase_info: a process's time is told in the chip's own ticks, not nanoseconds)
// (proc_pid_rusage, the time another process has had: the rules' helper. Declared here as libproc.h declares it, and
// not by including that header, which brings sys/param.h's MIN, MAX and the rest into this file. Its types and
// RUSAGE_INFO_V2 are sys/resource.h's, above.)
extern "C" int proc_pid_rusage(int pid, int flavor, rusage_info_t* buffer);
#endif

CSV_DEFINE_CATEGORY(Theater, true);

namespace
{
	TAutoConsoleVariable<int32> CVarSpeedLog(
		TEXT("tc.Speed.Log"), 0,
		TEXT("1 writes the speed log every five seconds: frames, the map's jobs, the rules' calls (as -TheaterSpeedLog)."));
	TAutoConsoleVariable<int32> CVarTownSquares(
		TEXT("tc.Speed.TownSquares"), 1,
		TEXT("1 cuts the towns into squares of country, so that only those in view are drawn; 0 builds them in one piece, as before."));
	TAutoConsoleVariable<int32> CVarTownShadows(
		TEXT("tc.Speed.TownShadows"), 1,
		TEXT("(for measuring only: it changes the picture) 0 stops the near towns throwing shadows."));
	TAutoConsoleVariable<int32> CVarSmokeTrim(
		TEXT("tc.Speed.SmokeTrim"), 1,
		TEXT("1 sends only as much of the smoke as is in use to the graphics chip each frame; 0 sends all of it, as before."));
	TAutoConsoleVariable<int32> CVarRulesMemo(
		TEXT("tc.Speed.RulesMemo"), 1,
		TEXT("1 answers the odds and the like from the last asking while nothing has changed; 0 asks the rules every time."));
	TAutoConsoleVariable<int32> CVarTrainShadows(
		TEXT("tc.Speed.TrainShadows"), 1,
		TEXT("(for measuring only: it changes the picture) 0 stops the trains throwing shadows."));
	TAutoConsoleVariable<int32> CVarOneEye(
		TEXT("tc.Speed.OneEye"), 1,
		TEXT("1 works out the eye's view once for all the names and plates laid over the map; 0 works it out again for every point, as before."));
	TAutoConsoleVariable<int32> CVarStillMeshes(
		TEXT("tc.Speed.StillMeshes"), 1,
		TEXT("1 draws the hand-built models that are made once and left alone (the ground, towns, trees, the lines on the map) through Unreal's kept drawing orders; 0 makes their drawing orders again every frame, as before."));
	TAutoConsoleVariable<int32> CVarHoldersLock(
		TEXT("tc.Speed.HoldersLock"), 1,
		TEXT("1 lets ground change hands without waiting for the world's fine sheets still being modelled (a sheet in the making has the change painted in before it is shown); 0 waits for them, as before."));
	TAutoConsoleVariable<int32> CVarKeptHeights(
		TEXT("tc.Speed.KeptHeights"), 1,
		TEXT("1 keeps the points the frontiers, the front line and the enemy's reach are laid on, until a fine sheet stands up or goes over them; 0 works every point out again each time, as before."));
	TAutoConsoleVariable<int32> CVarDressSteps(
		TEXT("tc.Speed.DressSteps"), 1,
		TEXT("1 dresses a fine sheet a little at a time (about 8 ms a frame, one sheet at a time); 0 dresses every ready sheet whole in one frame, as before."));
	TAutoConsoleVariable<int32> CVarRegionGrid(
		TEXT("tc.Speed.RegionGrid"), 1,
		TEXT("1 finds the province at a place among those whose bounds reach into its square of the map; 0 looks through every province, as before. The same province either way."));
	TAutoConsoleVariable<int32> CVarRiverInks(
		TEXT("tc.Speed.RiverInks"), 1,
		TEXT("1 darkens or lightens the rivers' inks where the haze has moved; 0 draws every river again, as before."));
	TAutoConsoleVariable<int32> CVarFrontWeights(
		TEXT("tc.Speed.FrontWeights"), 1,
		TEXT("1 draws the weight of the front line the eye is at when the front changes, and the other weight a frame after; 0 draws both at once, as before."));
	TAutoConsoleVariable<int32> CVarBordersKept(
		TEXT("tc.Speed.BordersKept"), 1,
		TEXT("1 keeps the frontier lines' points from one drawing to the next and hands only the kinds of line that changed to the graphics chip again; 0 lays and hands over every line each time, as before. The same lines either way."));
	TAutoConsoleVariable<int32> CVarPictureOnce(
		TEXT("tc.Speed.PictureOnce"), 1,
		TEXT("1 makes a picture read without smoothing that way from the first; 0 makes it smoothed and then again unsmoothed, waiting for the drawing thread, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarFogAside(
		TEXT("tc.Speed.FogAside"), 1,
		TEXT("1 lays the haze beyond the map on another thread when it moves and puts it on the table a picture a frame after; 0 lays it all in the frame of the press, as before."));
	TAutoConsoleVariable<int32> CVarModelWarm(
		TEXT("tc.Speed.ModelWarm"), 1,
		TEXT("1 reads the model files the table could ask for on a thread of its own, one at a time at the lowest priority, so that a month's frame finds them read; 0 reads each in the frame that first asks, as before. The same models and paints either way."));
	TAutoConsoleVariable<int32> CVarModelWarmMB(
		TEXT("tc.Speed.ModelWarmMB"), 400,
		TEXT("The megabytes of read models after which the queue stops reading the files no nation is named for; 0 reads only those."));
	TAutoConsoleVariable<int32> CVarModelWarmSea(
		TEXT("tc.Speed.ModelWarmSea"), 0,
		TEXT("1 also reads ahead, with the nations' own machines, the carrier aircraft a sea battle can show (Wildcat, Hellcat, Dauntless, Devastator, Kate, Val), so that the first of each over a fleet is not read in the frame that shows it; 0 leaves them to that frame, as before. The same models and paints either way."));
	TAutoConsoleVariable<int32> CVarFineAside(
		TEXT("tc.Speed.FineAside"), 1,
		TEXT("1 makes the smaller copies of a fine sheet's pictures on the thread that models it; 0 in the frame that dresses it, as before."));

	TAutoConsoleVariable<int32> CVarSheetShelf(
		TEXT("tc.Speed.SheetShelf"), 12,
		TEXT("How many fine sheets of the world the eye has left are kept on a shelf (their modelling kept, their tiles taken down), to be stood up again without being modelled again; 0 drops them whole, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarTileTime(
		TEXT("tc.Speed.TileTime"), 4,
		TEXT("The ms of tiles of ground stood up in one frame, over every sheet together, after which the rest wait for the next frame (one is always stood up); 0 stands up five a sheet whatever they take, as before."));
	TAutoConsoleVariable<int32> CVarQuietModel(
		TEXT("tc.Speed.QuietModel"), 0,
		TEXT("(for measuring first) How a fine sheet is modelled. 0: on the engine's pool with its loops spread over every spare core, as before. 1: its loops on its one pool thread. 2: its loops spread at the background's priority. 3: on a thread of its own at the lowest priority, its loops on that thread. 4: as 3, and on a Mac that thread is marked as background work, which the system keeps to the efficiency cores. 5: as 3, with helpers of the sheet's own for its loops (tc.Speed.SheetHands), so that none of the engine's workers is at the ground. The same ground whichever; it comes later the quieter it is made."));
	TAutoConsoleVariable<int32> CVarSheetHands(
		TEXT("tc.Speed.SheetHands"), 2,
		TEXT("With tc.Speed.QuietModel 5: how many helpers of its own, at the lowest priority, a fine sheet has beside the thread that models it (up to 6; two sheets are modelled at a time). Read as a sheet is begun."));
	TAutoConsoleVariable<int32> CVarFontRoom(
		TEXT("tc.Speed.FontRoom"), 1,
		TEXT("1 gives Unreal eight pages for the letters it has cut, where it had one and threw every letter away when a second was wanted; 0 leaves it at one, as before. Read as the table is laid. The same letters either way."));
	TAutoConsoleVariable<int32> CVarSkyTrim(
		TEXT("tc.Speed.SkyTrim"), 1,
		TEXT("1 draws a land battle's clouds only as far as their mesh holds puffs, and not at all while none can stand in the picture; 0 has the graphics chip work through the whole mesh every frame, empty places and all, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarSkyOnce(
		TEXT("tc.Speed.SkyOnce"), 0,
		TEXT("(for measuring first) 1 paints each puff of a land battle's clouds once, at the strength two coats of the same paint leave, on half the triangles and half the dots; 0 paints it twice running, both faces of every triangle, as before. The same picture either way. Needs M_CloudTurned made since 24 December 2026; an older one is painted twice."));
	TAutoConsoleVariable<int32> CVarStraightMesh(
		TEXT("tc.Speed.StraightMesh"), 0,
		TEXT("(for measuring first) 1 hands a land battle's ground, trees, hedges, houses and settled shell holes straight to the buffers Unreal draws from; 0 takes them through Unreal's slow editing format first, as before. Read as each mesh is made. The same picture either way."));
	TAutoConsoleVariable<int32> CVarSettleAhead(
		TEXT("tc.Speed.SettleAhead"), 0,
		TEXT("(for measuring first) 1 works out a settled piece of a land battle's torn ground (shell holes, vehicles' marks, dug earth) on another core and only hands it to the graphics chip on the game's own thread, a frame or two later; 0 works it out on the game's own thread, which the picture waits for, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarStraightCloth(
		TEXT("tc.Speed.StraightCloth"), 0,
		TEXT("(for measuring first) 1 works out the meshes of a land battle's dressed men over all the cores and hands them straight to the buffers Unreal draws from, as new kinds of men come; 0 makes them one after another through Unreal's slow editing format, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarLeanPuffs(
		TEXT("tc.Speed.LeanPuffs"), 0,
		TEXT("(for measuring first) 1 writes the points of a battle's smoke, fire, dust and tracers once, by the worker that draws them, just as the graphics chip holds them; 0 sends them through Unreal's procedural mesh, copied four times over, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarBriskPuffs(
		TEXT("tc.Speed.BriskPuffs"), 0,
		TEXT("(for measuring first) 1 works out all the points of a puff of a battle's smoke, fire, dust and tracers together, a step at a time, and reads once the lines of the effects' recipe that every frame asks for; 0 works out one point after another and looks the lines up again each frame, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarTightFilm(
		TEXT("tc.Speed.TightFilm"), 0,
		TEXT("(for measuring first) 1 cuts each near piece of a battle's filmed fire, smoke, water and shell bursts to the shape of what its picture shows, so the graphics chip does not work out its empty edges; 0 draws the picture's whole square, as before. The same picture either way. Read each frame."));
	TAutoConsoleVariable<int32> CVarPuffsCores(
		TEXT("tc.Speed.PuffsCores"), 0,
		TEXT("(for measuring first) 1 shares the laying of a land or air battle's smoke, flak, fire and tracers over the spare cores, a stretch of the puffs each; 0 has one core lay them all, one after another, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarLeanTracks(
		TEXT("tc.Speed.LeanTracks"), 0,
		TEXT("(for measuring first) 1 sends of a near tank's moving track links only where their points are now, straight into the graphics chip's buffer; 0 sends the whole track through Unreal's procedural mesh each frame, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarLeanFoam(
		TEXT("tc.Speed.LeanFoam"), 0,
		TEXT("(for measuring first) 2 works out the foam of a sea battle's ships over the spare cores, a ship to each, and writes it straight into the graphics chip's buffers; 1 writes it so, worked out by the game thread, one ship after another; 0 works it out so and sends it through Unreal's procedural mesh, made anew for every picture, as before. The same picture each way."));
	TAutoConsoleVariable<int32> CVarSwimmersMoved(
		TEXT("tc.Speed.SwimmersMoved"), 0,
		TEXT("(for measuring first) 1 sends of the men in the water at sea only where they are now; 0 makes all the copies of a pose again for every picture in which one of them moved, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarPlainSea(
		TEXT("tc.Speed.PlainSea"), 0,
		TEXT("(for measuring first) 1 paints a battle's sea without the parts that never show there: in the air the mirrored sky, which is told to do nothing, and over open sea the surf, the reef and the harbour; 2 also lays an air battle's sea in blocks, and leaves the breaking waves out where all of a block lies too far off for any to show (the blocks are laid as the battle opens); 0 works all of it out at every point of the water, as before. The same picture each way."));
	TAutoConsoleVariable<int32> CVarPlainLand(
		TEXT("tc.Speed.PlainLand"), 0,
		TEXT("(for measuring first) 1 paints each sheet of the campaign map's land without the parts that never show on it: over Europe the square fields of the New World, the rivers painted into the land beyond, the tropics' canopy; 0 works all of it out at every point of the land, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarNewsCores(
		TEXT("tc.Speed.NewsCores"), 0,
		TEXT("(for measuring first) 1 shares a live land battle's news of its men and vehicles over the spare cores as each piece of it comes in, the vehicles' posing and the men's places for the camera each frame, and the grass and stones laid round a new spot as the camera cuts to it; 0 has the game thread do all of it, one after another, as before. The same battle and the same picture either way."));
	TAutoConsoleVariable<int32> CVarSpareLight(
		TEXT("tc.Speed.SpareLight"), 1,
		TEXT("1 leaves out a piece of lighting Unreal works out every frame for lit smoke and lit glass, which nothing in this game reads (r.TranslucencyLightingVolume 0); 0 has it worked out, as before. Read as the table is laid. The same picture either way."));
	TAutoConsoleVariable<int32> CVarKeepShade(
		TEXT("tc.Speed.KeepShade"), 1,
		TEXT("1 draws again only the shadow of the tree or hedge a vehicle knocked down; 0 the shadow of every tree of its kind on the field, for a hundred frames, as before. Read as a land battle opens. The same picture either way."));
	TAutoConsoleVariable<int32> CVarBareParts(
		TEXT("tc.Speed.BareParts"), 1,
		TEXT("1 has Unreal pass over the many own parts of a tank or lorry that is far off and drawn by her light copies, for they have nothing to draw; 0 has each of them looked at every frame, once for the picture and once for the shadows, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarTornShade(
		TEXT("tc.Speed.TornShade"), 1,
		TEXT("1 has the tracks a tank presses into bare ground, two centimetres high, cast no shadow of their own (in snow, where their rims are heaped, they do), so that a new piece of track no longer has the shadows round it drawn again; 0 as before. Read as a land battle opens."));
	TAutoConsoleVariable<int32> CVarSpareMen(
		TEXT("tc.Speed.SpareMen"), 1,
		TEXT("1 leaves out work on a land battle's men that nothing reads: a far man's bones are not laid on the field one by one, the ground is not asked again for a man who has not moved, and only its height is asked where its slope is not wanted; 0 as before. Read as a land battle opens. Every man the same to the bit either way."));
	TAutoConsoleVariable<int32> CVarPlainPiece(
		TEXT("tc.Speed.PlainPiece"), 1,
		TEXT("1 reads the two long lists of plain numbers in each piece of a land battle fought live, the moving men's places now and the kept points of the men who only moved, as they go and not into a tree of some 25,000 small parts a piece; 0 as before. Read as a live land battle opens. The battle laid from the pieces is the same to the bit either way."));
	TAutoConsoleVariable<int32> CVarStandOne(
		TEXT("tc.Speed.StandOne"), 1,
		TEXT("1 stands one ready fine sheet a frame, the next the frame after; 0 stands every ready one in the same frame, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarShowSpread(
		TEXT("tc.Speed.ShowSpread"), 80000,
		TEXT("How many points of the towns' and the trees' squares are newly shown in one frame when the eye crosses a height at which they change (the nearest squares first, one always), the rest the frames after; 0 shows every square in the same frame, as before. The same picture either way, a few frames later."));
	TAutoConsoleVariable<int32> CVarMonthQuick(
		TEXT("tc.Speed.MonthQuick"), 1,
		TEXT("1 lays a new month the short way: only the ice on the rivers, the bridges' rivers looked for near them, the works and airfields built once, the mud over the cores, and the season in a frame of its own; 0 the long way, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarSkyAside(
		TEXT("tc.Speed.SkyAside"), 1,
		TEXT("1 works a changed sky out on another thread (the weather's picture of the whole table and every smaller copy of it, each province's sky, the borders between the skies) and lays it on the table a few frames after; 0 does it all in the frame that asks, as before. The same sky either way."));
	TAutoConsoleVariable<int32> CVarMonthSpread(
		TEXT("tc.Speed.MonthSpread"), 1,
		TEXT("1 spreads the month's turn: the season's masks sent only when the winter changes, snow's paint only in the box it moved in, and the rest of the table and the save a frame and two after; 0 does it all in the month's frame, as before. The same picture either way."));
	TAutoConsoleVariable<int32> CVarSidesKept(
		TEXT("tc.Speed.SidesKept"), 1,
		TEXT("1 lays the sides view once on a mesh of its own, keeps it while it is put away and recolours it where the sides changed; 0 lays it afresh on every press, as before. The same picture either way."));
	TAutoConsoleVariable<float> CVarSidesFade(
		TEXT("tc.Speed.SidesFade"), 0.18f,
		TEXT("(with tc.Speed.SidesKept) The seconds the sides view takes to come up and go away, its wash fading in and out, so that the step is never a jump (the art director: covered by a 0.15 to 0.2 s cross-fade); 0 shows and hides it at once, as before. A long frame counts as a thirtieth of a second, so a stall never eats the fade."));
	TAutoConsoleVariable<float> CVarTreesSpread(
		TEXT("tc.Speed.TreesSpread"), 6.0f,
		TEXT("The ms a frame the woods may take to turn for the month (autumn, winter, spring): the squares in sight first, then the nearest, a few a frame; 0 plants every square again in the month's frame, as before (SeasonTrees, about 155 ms in run 8). The same woods either way, the far ones a moment later."));
	TAutoConsoleVariable<int32> CVarTreesEven(
		TEXT("tc.Speed.TreesEven"), 1,
		TEXT("(with tc.Speed.TreesSpread) 1 turns the woods for the month a square at a time while the frame's ms last, the planting by the clock and what a square in sight costs after it (handed to the draw thread and sent to the chip) by its points, one square always; 0 picks a frame's squares by what a square's planting has cost on average, as before (frames of 60 to 90 ms after a month's end on the Mac, 23 December 2026). The same woods either way, the squares in sight first."));
	TAutoConsoleVariable<float> CVarParkedSpread(
		TEXT("tc.Speed.ParkedSpread"), 6.0f,
		TEXT("The ms a frame the airfields' parked aircraft may take to be made as the eye comes close: the fields in reach with none yet are made the nearest to the eye's point first, the making counted by the clock and what comes after it (handed to the draw thread and sent to the chip) by the aircraft's points, one field always, the rest the frames after; 0 makes every field in reach in the same frame, as before (57 to 82 ms on the Mac, 23 December 2026). The same aircraft either way, rising out of the ground a few frames later."));
	TAutoConsoleVariable<int32> CVarStillShade(
		TEXT("tc.Speed.StillShade"), 1,
		TEXT("1 tells Unreal that a still model's shape cannot change while it stands (the campaign map's ground, towns, works, camps and flags), so that the shadows under it are drawn once and kept; 0 has every shadow under every still model drawn again every frame, as before. A model whose paint moves its points or cuts its shape out is left as before. A change is seen at once. The same picture either way."));
	TAutoConsoleVariable<int32> CVarPieceShade(
		TEXT("tc.Speed.PieceShade"), 1,
		TEXT("1 gives an army's or a fleet's model on the campaign map, when it is made again, the shadow the map last gave the piece (none from far off, none away from where the eye looks); 0 has every model made again throw a shadow from any height until the eye has been close to the piece and left it, as before. A piece the eye has just been close to is the same either way."));
	TAutoConsoleVariable<int32> CVarPieceStill(
		TEXT("tc.Speed.PieceStill"), 1,
		TEXT("1 makes the model of an army, an air fleet or a fleet in harbour on the campaign map a still model, drawn like a stored one and its shadow kept while it stands; only a fleet at sea, whose wake is shown, hidden and bent, keeps a plain hand-built one. 0 makes every piece's model a plain hand-built one, as before. Read as a piece's model is made. The same picture either way."));
	TAutoConsoleVariable<float> CVarPiecesSpread(
		TEXT("tc.Speed.PiecesSpread"), 0.0f,
		TEXT("The ms a frame that new models of the campaign map's armies and fleets may take where nobody can see them, once the war has changed under them (3 is the measure to try): a piece in sight is made at once, as before; the others wear their old models until their turn, the nearest to the eye's point first, and are made in the frame they come into sight at the latest. 0 makes them all in the frame that lays the war, as before (some 180 at a month's end on the whole world, 270 to 360 ms on the Mac, 24 December 2026). The same pieces either way. Off until the Mac has timed it."));
	TAutoConsoleVariable<int32> CVarKeepShips(
		TEXT("tc.Speed.KeepShips"), 0,
		TEXT("1 keeps the ships of a fleet on the campaign map when only its number, its plate or what it is about has changed, and makes only its colours, its plate and, as it puts to sea or comes into harbour, its wake again; the wake lies in a mesh of its own, so that a fleet's ships are a still model at sea as in harbour, drawn like a stored one. 0 makes the whole fleet again for any change, as before (a fleet costs as much to make as two to ten armies, and in two of three made again at a month's end the same ships stood there before), with ships and wake in one plain hand-built model at sea. Read as a fleet is made. The same picture either way. Off until the Mac has timed it."));
	TAutoConsoleVariable<int32> CVarCardAside(
		TEXT("tc.Speed.CardAside"), 1,
		TEXT("1 stands the attack card the moment the army is ordered at enemy ground and fills its forecast a frame or a few later, worked out on the rules' own thread (it took 150 ms of the press's frame); 0 works the forecast out in the press's frame, as before. The same card either way."));
	TAutoConsoleVariable<int32> CVarHandAhead(
		TEXT("tc.Speed.HandAhead"), 1,
		TEXT("1 asks the rules what an army will ask as it is taken in hand (whether it stands, where it can reach, what the trains can do, what a gate keeps, its province's orders) while the pointer rests on its flag, on the rules' own thread, so the press finds them answered (they took 15 to 20 ms of the press's frame); 0 asks them in the press's frame, as before. The same answers either way."));
	TAutoConsoleVariable<int32> CVarBargainsAhead(
		TEXT("tc.Speed.BargainsAhead"), 0,
		TEXT("1 asks the rules for the map's look at the bargains (TC.bargainsLook) together with an order that changes the war: on the rules' own thread with an order answered there, and inside the press's own long frame with a month ended at once, so the frame that shows the war again finds it answered (it took 4 ms of that frame on average on the Mac, 38 after a month's end); 0 asks it in the frame after the order, as before. The same look either way. Needs tc.Speed.RulesMemo. Off until the Mac has timed it."));
	TAutoConsoleVariable<float> CVarLanesSpread(
		TEXT("tc.Speed.LanesSpread"), 0.0f,
		TEXT("The ms a frame the bargains' trade lanes and border tints may take to be put on the ground when they are laid again as the eye rises or comes down (on each 8.5% of its height; 13 to 26 ms of that one frame on the Mac): their points are stood on the ground over the frames that follow, a run of up to 256 at the least a frame, and the mesh's sections are made together once all stand, the ribbons laid before showing until then; the next laying waits for the one under way. 0 lays them in the frame that asks, as before. The same ribbons either way. A run that only takes pictures lays them at once. Off until the Mac has timed it."));
	TAutoConsoleVariable<int32> CVarWarSpread(
		TEXT("tc.Speed.WarSpread"), 1,
		TEXT("1 begins a war from the opening screen under a plate: the rules start it a few frames after the press, and the table is laid a step a frame before the war is entered (map run 8: 1.2 to 1.4 s of laying in a 2.2 to 2.5 s frame); 0 does it all in the press's frame, as before. The same table either way."));
	TAutoConsoleVariable<int32> CVarSaveAside(
		TEXT("tc.Speed.SaveAside"), 1,
		TEXT("1 writes the month's save out on the rules' own thread and onto the disk on a worker thread, a frame or a few after the month (some 2.3 MB of text by August 1944); 0 writes it in the month's frames, as before. The same file either way."));
	TAutoConsoleVariable<int32> CVarNationsAside(
		TEXT("tc.Speed.NationsAside"), 1,
		TEXT("1 works the opening screen's list of countries out on the rules' own thread while the screen says so (a later year is history played up to it: 0.7 to 1 s for 1941 in a cloud run); 0 works it out in the press's frame, as before. The same list either way."));
	TAutoConsoleVariable<int32> CVarMonthAside(
		TEXT("tc.Speed.MonthAside"), 0,
		TEXT("1 plays the other nations' months and reads their answer on the rules' own thread when he ends his, so the table's frames go on meanwhile (1.0 to 1.7 s on the whole-world map in a cloud run, 0.35 to 0.8 s on Europe and the Americas), and the watch or the month's card follows once they are in; 0 plays them in the press's frame, as before. A run that takes pictures plays them at once. The same month either way."));
	TAutoConsoleVariable<int32> CVarPicturesAside(
		TEXT("tc.Speed.PicturesAside"), 1,
		TEXT("1 stands a card at once and takes its unit pictures not yet taken one a frame after it, each laid in its place (the arsenal or a province's raise list opened for the first time took them all in the press's frame); 0 takes them all in the press's frame, as before. A run that takes pictures takes them at once. The same pictures either way, a few frames later."));
	TAutoConsoleVariable<int32> CVarTidyAside(
		TEXT("tc.Speed.TidyAside"), 1,
		TEXT("1 has Unreal clear out what is no longer used every five minutes, where it did every 61 s in one frame of 40 to 63 ms, and at once behind any pause of a quarter of a second that the game already has (a load, a month's end); 0 leaves it every 61 s, as before. A test's run (-unattended) keeps its 61 s and has the second half only. Read as the table is laid. The same picture either way."));
	TAutoConsoleVariable<int32> CVarTidyBattle(
		TEXT("tc.Speed.TidyBattle"), 0,
		TEXT("(for measuring first, with tc.Speed.TidyAside) 0 (as it comes): while a battle's scene has the picture the clear-out is asked for behind any pause of a quarter of a second, and the engine's own clock asks for it as on the table, as before. 1: once one clear-out has been done behind the scene's own load (or 45 s after the scene took the picture) no pause is taken for it, and in a player's game the engine's clock is held off, until the scene is put away; the clear-out then comes behind the way back to the table. One is still asked for in the open with the game two gigabytes over its least. 2: and a test's run (-unattended) has its clock held off too, to measure what a player's game would do. Why: on the Mac, 24 December 2026, a stop of 266 ms in a fight was followed at once by a frame of 247 ms of which the clear-out was 229. The same picture either way."));
	TAutoConsoleVariable<int32> CVarHoldAway(
		TEXT("tc.Speed.HoldAway"), 0,
		TEXT("(for measuring first) 0 (as it comes): under an air or a sea battle the table that is put away has its lettering, standards and smoke worked out every frame all the same, 1.0 to 1.9 ms of the game thread, as before. 1: while it is put away that work is left, and done once with the last view asked as it is brought back, as under a land battle since November. The same picture either way."));
	TAutoConsoleVariable<int32> CVarSeaAside(
		TEXT("tc.Speed.SeaAside"), 0,
		TEXT("(for measuring first) 1 has another core draw a sea battle's smoke, fire and splashes while the game thread lays the ships' foam, as air and land battles do; 0 does the one after the other on the game thread, as before. The same picture either way, but for the first frame of a new shot, whose foam 0 still lays for the last one's eye."));
	TAutoConsoleVariable<int32> CVarEasePace(
		TEXT("tc.Speed.EasePace"), 0,
		TEXT("(for measuring first) 0 (as it comes): in a live land battle whose rules cannot keep up with x2 or x4, the clock runs at full pace into the end of what they have decided and stands there until the next half second is in, about three times a second, as before. 1: it slows as what is decided runs short and picks up again as the rules get ahead, so the battle flows a little slower than asked and never in jerks. x1 is left as it is. Read every frame."));
	TAutoConsoleVariable<int32> CVarWideStride(
		TEXT("tc.Speed.WideStride"), 0,
		TEXT("(for measuring first) 0 (as it comes): a live land battle's drawn men are moved on at every step of the rules, ten times a battle second, as before. 1: above x1, every other step only while the rules take more than seven tenths of the time there is (about two thirds of their work is left); at x4 he still sees every man at twice as many places a real second as at x1. 2: above x1, every other step at any size of battle, to measure. The fight is the same to the letter. Read every piece."));
	TAutoConsoleVariable<int32> CVarPictureSizes(
		TEXT("tc.Speed.PictureSizes"), 0,
		TEXT("(for measuring first) 0 (as it comes): a land battle's men and an air battle's ships take their finer forms by how many of the WINDOW's pixels they stand, as before. 1: by how many of the pixels the picture is drawn in, where the window is a fine one filled from a picture of half its lines (r.SecondaryScreenPercentage.GameViewport under 100): the men's two finer sizes and a ship's middle form begin where they would in a plain window of the picture's size. A man's farthest size and a ship's nearest form keep the window's measure. Nothing changes in a window drawn pixel for pixel. Read every frame."));

	TAutoConsoleVariable<int32> CVarFrameCap(
		TEXT("tc.Speed.FrameCap"), 0,
		TEXT("0 leaves the frames free, as before (a cool Mac draws 80 to 97 pictures a second for a screen that shows 60, and the chip's work for the rest is only heat). 20 to 240 holds the game to that many frames a second (t.MaxFPS, set by code: a value set by hand or by -TheaterSet stays); -1 has each frame wait for the screen's refresh (r.VSync 1). Seen at once; set back to 0, both are put back as they stood. The same picture either way. A capped game sleeps between frames, and macOS stretches the sleeps when the screen is dark or the window hidden: time it on a lit screen, the window in front."));

	TAutoConsoleVariable<int32> CVarWaste(
		TEXT("tc.Speed.Waste"), 0,
		TEXT("0 draws as many pictures as the Mac can, wherever the window is, as before. 1 draws none that nobody sees: a hair over the screen's sixty a second at most; thirty where no key, button or mouse has been touched for ten seconds on the start screen or thirty on the map, with nothing under way, free again in the frame of the first touch; ten where the window has stood behind another for two seconds and a half (thirty while a battle or the month runs on it). Put in force as tc.Speed.FrameCap is, and a lower cap stands. Only in a game played from the Play icon: a run with a test's words on its command line keeps the frames it had; 2 has it in any run. The same picture either way. Set by release 2's ship list."));

	TAutoConsoleVariable<int32> CVarSize(
		TEXT("tc.Speed.Size"), 0,
		TEXT("0 draws the picture at the size the window gives it, as before. 1 lets the size follow the graphics chip: where two seconds together make too few frames (under tc.Speed.SizeAim, or a lower cap in force) and the chip is the reason, the picture is drawn a little smaller, at most a tenth each way at a step and never under tc.Speed.SizeLeast of its own size, and filled out by Unreal's upscaler as it always is; it comes back a small step at a time, on trial, once the frames hold. The lettering is not touched. Only in a land battle (tc.Speed.SizeTable 1: on the campaign's table, at sea and in the air too), and only in a game played from the Play icon; 2 has it in any run. Not with -TheaterLandSize or -TheaterAirSize, which set the same size. It changes the picture a little in the heaviest minutes: not on without the art director's pairs and the hot Mac's times."));
	TAutoConsoleVariable<float> CVarSizeAim(
		TEXT("tc.Speed.SizeAim"), 50.0f,
		TEXT("tc.Speed.Size: the frames a second it works for (30 to 60), where no lower cap is in force."));
	TAutoConsoleVariable<float> CVarSizeLeast(
		TEXT("tc.Speed.SizeLeast"), 0.85f,
		TEXT("tc.Speed.Size: the least the picture is drawn at, as a share of its own size each way (0.7 to 1)."));
	TAutoConsoleVariable<int32> CVarSizeTable(
		TEXT("tc.Speed.SizeTable"), 0,
		TEXT("tc.Speed.Size: 0 lets the size follow the chip in a land battle alone; the campaign's table, the sea and the air keep the size the window gives them (on the table at 85 hundredths the men counts on the army flags blur: Mac, 22 December 2026). 1 has it everywhere, as it was until 24 December. Seen at once."));

	TAutoConsoleVariable<int32> CVarHighMap(
		TEXT("tc.Speed.HighMap"), 0,
		TEXT("0 draws the campaign's table the same way from every height, as before. 1 (or more), from high up: over 16,000 the lamp throws no shadows, for from there only the pieces' poles and plates still throw one, a pixel or two long; the railways are not handed to the graphics chip where their ink has faded to nothing (over 12,500); and over 14,000 the chip is no longer asked of each model whether another hides it, for on a table looked down on none does. The hot MacBook Air on 22 December 2026, the whole-world view: 52.1 frames a second at 0, 59.7 with all three. The shadows are the whole gain: the other two by themselves gave none (that was 1 until then, and 2 was all three). In any run, so that -TheaterTime can price it."));

	TAutoConsoleVariable<int32> CVarPace(
		TEXT("tc.Speed.Pace"), 0,
		TEXT("0 leaves the frames as tc.Speed.FrameCap has them, as before. 1 keeps a steady pace by the Mac's own word on its heat: while the Mac is cool nothing is touched; when it says it is warming (moderate, 1 of 4) the game holds itself to tc.Speed.PaceWarm frames a second, and when it says heavy (2 of 4) or worse, to tc.Speed.PaceHot. A step is lifted again once the Mac has said the lower level for tc.Speed.PaceRest seconds together, and twice as long each time it warms again soon after one was lifted; a lifted step the game cannot hold is taken back (tc.Speed.PaceTrial). A Mac with no fan slows its own chip about half a minute after it says heavy, by a quarter to nearly a half: a game that asks less of it before then keeps an even pace where it had 60 and then a fall. The same picture either way. Where the machine does not tell its heat, nothing is done."));
	TAutoConsoleVariable<int32> CVarPaceWarm(
		TEXT("tc.Speed.PaceWarm"), 50,
		TEXT("tc.Speed.Pace: the frames a second the game holds itself to while the Mac says moderate heat (20 to 240; 0 none). A lower tc.Speed.FrameCap stands."));
	TAutoConsoleVariable<int32> CVarPaceHot(
		TEXT("tc.Speed.PaceHot"), 45,
		TEXT("tc.Speed.Pace: the frames a second the game holds itself to while the Mac says heavy heat or worse (20 to 240; 0 none). A lower tc.Speed.FrameCap stands."));
	TAutoConsoleVariable<float> CVarPaceRest(
		TEXT("tc.Speed.PaceRest"), 60.0f,
		TEXT("tc.Speed.Pace: the seconds the Mac must say a lower heat, together, before one step of the pace is lifted (5 to 600). Twice as long for each relapse, to eight times, and to four times where lifted steps fall at once on trial one after another. Once the Mac has said nominal heat for a plain rest together, what was learnt of a warm Mac is let go; the relapses of steps lifted on nominal itself are kept."));
	TAutoConsoleVariable<float> CVarPaceTrial(
		TEXT("tc.Speed.PaceTrial"), 150.0f,
		TEXT("tc.Speed.Pace: a step just lifted is on trial for this many seconds (15 to 600; 0 no trial), counted from 3 s after the lift, in stretches of five seconds. If the game makes under 95 in 100 of the frames a second the lifted step asks in any one stretch, the step is taken back; if it had held a stretch first and then fell, that is a relapse and the rest before the next lift is doubled. No further step is lifted while one is on trial. A step that falls in its first stretch is no relapse, but such falls one after another are spaced: the plain rest, twice it, then four times it. Frames that are no word on the chip's pace are left out: a hitch of three frames' time or more (60 ms where 50 a second are asked), a frame with the game's window not in front, one whose wait for the cap overran by 2 ms or more; a stretch with over a tenth of its seconds left out is not judged, and a trial with over a tenth of its seconds left out ends unjudged, the lift standing. A trial's line gives the hitches left out on trial beside those of the same span before the lift, and the frames over 33 ms of both. (The Mac's word on its heat is coarse: it has said moderate while its chip was still slowed, and the chip slows 25 to 110 s after the work rises. The trial is the check that a lift had room, and it lasts as long as the Mac takes to answer.) No trial where the cap the lift leaves is not the pace's own (a lift to none, or to tc.Speed.FrameCap's own cap), or is no higher."));
	TAutoConsoleVariable<int32> CVarPaceTry(
		TEXT("tc.Speed.PaceTry"), -1,
		TEXT("tc.Speed.Pace, for a test: the heat the pace is told (0 nominal, 1 moderate, 2 heavy) in place of the Mac's own word; -1 the Mac's own."));
	TAutoConsoleVariable<float> CVarPaceTryFor(
		TEXT("tc.Speed.PaceTryFor"), 0.0f,
		TEXT("tc.Speed.Pace, for a test: the seconds tc.Speed.PaceTry's heat is told, counted from the pace's first read of it; after them the pace is told nominal heat, until tc.Speed.PaceTry is given another value (-1, or another heat, which begins the seconds again). 0: for good. So that one run from the command line walks a step up, the rest, a lift and its trial: tc.Speed.PaceTry=2, tc.Speed.PaceTryFor=30, tc.Speed.PaceRest=10, tc.Speed.PaceTrial=20."));

	TAutoConsoleVariable<int32> CVarLeanLand(
		TEXT("tc.Speed.LeanLand"), 0,
		TEXT("0 leaves a land battle's frame as it was. 1 lays the settings in tc.Speed.LeanLandSet as the battle sets its light and lifts them as it ends: a lighter frame for the battle alone, the map and the sea as they were. Each is laid at the rank it already had (a quality group's, or code's), so that nothing is held against a later change of the group; one set by hand or by -TheaterSet is left alone. Read as the battle begins. It changes the picture a little: not on without the art director's pairs."));
	TAutoConsoleVariable<FString> CVarLeanLandSet(
		TEXT("tc.Speed.LeanLandSet"),
		TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional:-0.75;r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving:-0.75;r.Shadow.Virtual.SMRT.RayCountDirectional:4;r.Shadow.Virtual.SMRT.SamplesPerRayDirectional:2;r.TSR.History.UpdateQuality:1;r.TSR.RejectionAntiAliasingQuality:1"),
		TEXT("tc.Speed.LeanLand: the settings laid, as name:value;name:value (so that -TheaterSet, which parts at commas and the first equals sign, can carry it as one word). As it stands: the sun's shadow detail half way from the battle's to the map's, the soft shadow's rays halved, the upscaler's lighter history. The speed hunter's S1b on the Mac prices and pictures this same set as 'lean'."));
	TAutoConsoleVariable<int32> CVarFarShade(
		TEXT("tc.Speed.FarShade"), 0,
		TEXT("0 (as it comes) leaves a far vehicle's shadow to her far pieces, as before. 1: past the hand-over each piece of 1,200 triangles or more throws its shadow by a coarse copy of itself that is never drawn (Battle/FarShade.h: about half the triangles, the shadow's outline within 0.10 m of the piece's own from any sun, which Tools/far_shade holds every model to). 2: a bolder copy (a third of the triangles, within 0.15 m). 9: the piece's bounding box, a measuring level only (what the shadow pages cost apart from the triangles drawn into them). Read every frame, so a timing run can turn it inside one fight; the copies are made on a worker the first time a level is asked, and until one is ready the piece throws its own shadow. Off until the Mac has timed it and pictured it."));
	TAutoConsoleVariable<int32> CVarFarShadeTurns(
		TEXT("tc.Speed.FarShadeTurns"), 1,
		TEXT("(with tc.Speed.FarShade; for measuring first) 1 (as it comes): every coarse copy that throws far vehicles' shadows is given its new places every frame. 2: the copies take turns, half of them one frame and half the next, so that half the shadow pages under driving vehicles are drawn again in a frame; a shadow is then at most a frame behind her vehicle, some 15 cm at the battle's own pace and four times that at x4, seen from 140 m or more. 3 and 4: a third and a quarter of them. Read every frame."));
	TAutoConsoleVariable<int32> CVarStillLeaves(
		TEXT("tc.Speed.StillLeaves"), 0,
		TEXT("0 (as it comes): what the wind bends in a land battle writes its bending into the picture's map of movement every frame, as before. 1: the grass, corn and flowers round the eye write none; 2: the trees, hedges and shrubs write none; 3: neither. They sway as ever and are drawn in the plain depth pass instead; the nearest leaves may blur or shimmer, so it is off until the Mac has timed and pictured it. Read every frame."));
	TAutoConsoleVariable<int32> CVarWarmField(
		TEXT("tc.Speed.WarmField"), 0,
		TEXT("0 (as it comes): a land battle's own meshes have their paints' shaders and pipelines made the first time one is drawn, in the fight, as before. 1: as the field comes up a small sheet in each of those paints is hung round the eye, outside the picture, with one fallen copy of each kind of tree and a plate of roots, so that the Mac does that work at the opening. Read once, as a land battle's first frame is drawn. Off until the Mac has timed it."));
	TAutoConsoleVariable<int32> CVarWarmTwins(
		TEXT("tc.Speed.WarmTwins"), 0,
		TEXT("(with tc.Speed.WarmField) 0 (as it comes): the opening's shelf holds sheets for the battle's own meshes and fallen copies of what can be knocked down, as before. 1: and one twin, a thousandth of its size, of every kind of instanced mesh the battle has made by then, drawn yet or not: the men's nearer cloth, what is laid only near the eye, a tree's nearest level. In a game run from the editor's binary a paint's shaders come the first time a mesh in it is drawn, also for the engine's own kinds of mesh, so the film's first close shot of men and of a vehicle each stood a tenth of a second (Mac, 24 December 2026). Nothing of it is in the picture. Read once, as a land battle's first frame is drawn. Off until the Mac has timed it."));
	TAutoConsoleVariable<int32> CVarWarmTell(
		TEXT("tc.Speed.WarmTell"), 0,
		TEXT("A measurement's tool, 0 as it comes and never a look of the game's. 1: through a land battle every kind of mesh and paint the Mac draws for the first time after the battle's opening is named in the log as it comes, with the part that wore it, the battle's second and whether in the picture or outside it (a kind tc.Speed.WarmField's shelf stood for is drawn in the opening and not named). 2: and one still is taken while that shelf hangs, into the run's picture folder. Read once, as a land battle's first frame is drawn."));
	TAutoConsoleVariable<int32> CVarQuickField(
		TEXT("tc.Speed.QuickField"), 0,
		TEXT("(for measuring first) How a land battle's field is made ready, in the seconds before it shows. 0: all of it on the game's own thread, one thing after another, as before. The sum of 1 the soldiers' files read on the other cores while the ground is shaped, 2 the ground shaped over the cores, 4 its meshes and its trees', hedges' and houses' worked out over the cores, 8 the models of its tanks, guns and lorries read over the cores; 15 all four. Read as a battle opens. The same field either way."));
	TAutoConsoleVariable<int32> CVarBattleCard(
		TEXT("tc.Speed.BattleCard"), 0,
		TEXT("0 (as it comes): from the click on a land battle the campaign's map stands still until the field is laid, and the field stands still again a few times as its men and vehicles come, as before. 1: the battle's name and date stand on black meanwhile, from before the field is laid until its picture runs smoothly, and the battle's clock waits with them. Read as a battle the player fights opens (Battle/LandBattleCard.cpp); -TheaterNoBattleCard leaves it out of a run. Off until it has been seen on the Mac."));
	TAutoConsoleVariable<int32> CVarSteadyGlide(
		TEXT("tc.Speed.SteadyGlide"), 0,
		TEXT("0 (as it comes): the campaign eye's calm travel (the tour of the enemy's month near you, the way home after it, a moment at the front) eases by each frame's own length, so a frame that stood still a third of a second while the war was laid carries the eye most or all of its way in one step, as before. 1: on a calm travel a long frame counts as a thirtieth of a second, so the eye sets off from where it stood once the table moves again, and the way home keeps its second and a half of travel. The same table either way; only where the eye stands in the frames after a stall. The log's lines \"Calm travel: a frame of N ms ...\" are written either way."));
	TAutoConsoleVariable<FString> CVarProbeHide(
		TEXT("tc.Speed.ProbeHide"),
		TEXT(""),
		TEXT("A measurement's tool, empty as it comes and never a look of the game's. While it is set, the kinds of part it names are left out of the picture and of the shadows: the starts of their names as the speed census prints them, without the owner, joined by plus signs (LandCrowd+LandFelled). Emptied or changed, every part is put back as it was. For -TheaterLookTime's turns, which price a kind inside one fight."));
	TAutoConsoleVariable<FString> CVarProbeNoShade(
		TEXT("tc.Speed.ProbeNoShade"),
		TEXT(""),
		TEXT("(as tc.Speed.ProbeHide) While it is set, the kinds of part it names throw no shadow and are drawn as ever: the price of a kind's shadows alone. Emptied or changed, every part throws its shadow again."));
	TAutoConsoleVariable<FString> CVarProbePaint(
		TEXT("tc.Speed.ProbePaint"),
		TEXT(""),
		TEXT("A measurement's tool, empty as it comes and never a look of the game's. While it is set, every paint that the game itself has told the number it names has one part of that number made the value given, only where it is what follows an @: FieldHow.x:1@1.25 makes the first part of the fields' FieldHow 1 where it is 1.25 (snow as it lay before the row snowmud, whose paints have 1.25; bare ground's 0 and sand's 2 are left), several joined by plus signs. So a look that a paint's own arithmetic draws, with no part to hide, is priced inside one fight (-TheaterLookTime's turns). Emptied or changed, every paint has its number back as the game told it. A word that is misspelt is not read at all."));

	FRWLock HoldersGuard; // (tc.Speed.HoldersLock: see TheaterSpeed::FHoldersRead)

	thread_local int32 QuietHere = 0; // (tc.Speed.QuietModel: this thread is modelling a fine sheet quietly, and how)
	thread_local TheaterSheetCrew::FCrew* CrewHere = nullptr; // (tc.Speed.QuietModel 5: and its helpers, while no loop of its is under way)

	// (What was made, counted on whichever thread made it; read and cleared on the game thread.)
	std::atomic<int32> MadeNow[static_cast<int32>(TheaterSpeed::EMade::Count)];
	int32 MadeFrame[static_cast<int32>(TheaterSpeed::EMade::Count)] = {}; // (the frame just ended)
	int64 MadeWindow[static_cast<int32>(TheaterSpeed::EMade::Count)] = {}; // (the summary's five seconds)
	int32 SheetsModelling = 0, SheetsStanding = 0, SheetsShelved = 0; // (as the map last said)
	int32 WindowModelling = 0; // (frames of the five seconds in which a sheet was being modelled)
	int32 WindowSlowModelling = 0; // (...and how many of the frames over 33 ms those were, not beside the step player's look)
	uint64 GarbageBegan = 0; // (when the engine began clearing out what is no longer used, while logging)
	double TidiedAt = 0.0; // (tc.Speed.TidyAside: when the engine last cleared out, or was last asked to, by the machine's clock)
	double FrameSeenAt = 0.0; // (...and when the last frame was counted, by the same clock: a pause is told by the clock, not by the game's time)
	double TidyWeighedAt = 0.0; // (...when the game's memory was last read for it, once a second)
	double TidyLowMB = 0.0; // (...and the least the game has held since the engine last cleared out)
	bool bTidyOwed = false; // (...and the game holds half a gigabyte over that least: the next pause is taken, whenever the last clear-out was)
	double SceneSince = 0.0; // (tc.Speed.TidyBattle: when a battle's scene took the picture, by the machine's clock; 0 on the table)
	double TidyDoneAt = 0.0; // (...when the engine last cleared out in fact, by the same clock: an ask is not yet a clear-out)
	float TidyEveryWas = 0.0f; // (...and the engine's own wait between clear-outs as it was found when held off for the scene; 0 while not held off)
	double TidyLeftSaidAt = 0.0; // (...and when the log last said that a pause was left untaken)

	// (The machine's own state, for the log's line on it: see ReadMachine.)
	struct FMachineReading
	{
		double Clock = 0.0; // (the machine's clock at the reading)
		double GameSeconds = 0.0; // (the seconds of a core's time this program has had since it began, all its threads together)
		uint64 BusyTicks = 0; // (every core's ticks at work since the machine started, every program's)
		uint64 AllTicks = 0; // (...and at work or idle)
		int32 Cores = 0;
		bool bValid = false;
		double HelperSeconds = 0.0; // (the seconds of a core's time the rules' helpers have had, those running and those ended)
		bool bHelperTold = false; // (...and whether there is or has been one to tell of)
	};
	FMachineReading MachineWas; // (as it stood at the last five seconds' end)
	TMap<uint64, double> ThreadsWas; // (...and each of the game's own threads, by the system's number for it: the seconds of a core it had had)
	FCriticalSection HelpersGuard; // (the rules' helpers: FRulesHost tells of them from whichever thread makes or ends it)
	TArray<int32> Helpers; // (...the processes running now)
	double HelpersEndedSeconds = 0.0; // (...and the time those since ended had had, so that the sum never falls)
	bool bHelperEver = false;
	FCriticalSection KindsGuard;
	TMap<FName, FIntPoint> KindsNow; // (still models handed over since the last frame's count, by kind: how many, and their points)

	/** The line of what was made: "5 tiles of ground stood up, 7 still models handed over (29575 points), ...". */
	template <typename TCount>
	FString MadeLine(const TCount* Made)
	{
		static const TCHAR* const One[] = {
			TEXT("tile of ground stood up"), TEXT("still model handed to the draw thread"), TEXT(""), TEXT("piece's shadow switched"),
			TEXT("fine sheet's modelling ended"), TEXT("fine sheet stood down to the shelf"), TEXT("fine sheet stood up from the shelf"), TEXT("fine sheet dropped whole") };
		static const TCHAR* const Many[] = {
			TEXT("tiles of ground stood up"), TEXT("still models handed to the draw thread"), TEXT(""), TEXT("pieces' shadows switched"),
			TEXT("fine sheets' modelling ended"), TEXT("fine sheets stood down to the shelf"), TEXT("fine sheets stood up from the shelf"), TEXT("fine sheets dropped whole") };
		FString Line;
		for (int32 Index = 0; Index < static_cast<int32>(TheaterSpeed::EMade::Count); ++Index)
		{
			if (Index == static_cast<int32>(TheaterSpeed::EMade::StillPoints) || Made[Index] <= 0)
			{
				continue;
			}
			Line += FString::Printf(TEXT("%s%lld %s"), Line.IsEmpty() ? TEXT("") : TEXT(", "), static_cast<long long>(Made[Index]), Made[Index] == 1 ? One[Index] : Many[Index]);
			if (Index == static_cast<int32>(TheaterSpeed::EMade::StillModels))
			{
				Line += FString::Printf(TEXT(" (%lld points)"), static_cast<long long>(Made[static_cast<int32>(TheaterSpeed::EMade::StillPoints)]));
			}
		}
		return Line;
	}

	bool bLogging = false;
	uint64 SlateBegan = 0; // (when Slate's tick began this frame, while logging)

	struct FSlot
	{
		FString Name;
		uint64 Frame = 0; // this frame's time so far
		uint64 Total = 0; // over the summary's five seconds
		uint64 Worst = 0; // the most in any one frame of them
		int32 Calls = 0;
		int32 FrameCalls = 0; // how often it ran in this frame so far...
		uint64 FrameLongest = 0; // ...and the longest single run of those
	};
	TArray<FSlot>& Slots()
	{
		static TArray<FSlot> Each;
		return Each;
	}

	struct FRulesTally
	{
		int32 Calls = 0;
		int32 FromMemo = 0;
		double Total = 0.0;
		double Worst = 0.0;
	};
	TMap<FString, FRulesTally>& RulesTallies()
	{
		static TMap<FString, FRulesTally> Each;
		return Each;
	}

	double WindowClock = 0.0;
	int32 WindowFrames = 0;
	int32 WindowSlow = 0;
	int32 WindowSlowBeside = 0; // (of those, the ones in or just after a frame the step player looked at the game)
	bool bLookedBefore = false; // (the step player worked in the frame before this one)
	FShaderSpell ShaderJobs; // (the engine's work on materials' shaders, frame by frame: Campaign/ShaderSpell.h)
	double WindowWorst = 0.0;
	double WindowGame = 0.0, WindowDraw = 0.0, WindowChip = 0.0;
	double WindowRHI = 0.0; // (the RHI thread's, where there is one: none, and its work is the draw thread's)
	double WindowSent = 0.0, WindowSentTriangles = 0.0; // (draw calls and triangles sent to the chip, the engine's own count of the last frame it has read)
	double WindowIdle = 0.0, WindowOverslept = 0.0; // (ms the engine waited to keep to a cap, and by how much its waits overran what it asked)
	int32 WindowInFront = 0; // (frames in which the game's window was the one in front)
	int32 CapInForce = 0; // (tc.Speed.FrameCap: what this file last put in force: 0 nothing, N frames a second, -1 the screen's refresh)
	bool bCapSetMax = false, bCapSetSync = false; // (...whether it set t.MaxFPS or r.VSync itself, and so has them to put back)
	float CapMaxWas = 0.0f; // (...t.MaxFPS as it stood before)
	int32 CapSyncWas = 0; // (...and r.VSync)
	enum class ECapOf : uint8 { FrameCap, Pace, Waste };
	ECapOf CapOf = ECapOf::FrameCap; // (...and which switch asked for the cap in force: tc.Speed.FrameCap, tc.Speed.Pace or tc.Speed.Waste)
	FWastedPictures Waste; // (tc.Speed.Waste: since when the window has been behind, and what the last answer rests on)
	bool bTableStart = false, bTableUnderWay = false; // (...what the table is doing, as the player's tick last said: NoteTable)
	bool bWasteFront = false; // (...whether the window was in front at the last look)
	double WasteFrontAt = 0.0; // (...and since when: coming forward counts as a touch)
	FPictureSize PictureSize; // (tc.Speed.Size)
	float SizeOwn = 0.0f; // (...r.ScreenPercentage as the game set it by itself; 0: not read yet)
	float SizeLaid = 0.0f; // (...and as this file last laid it: anything else read back is somebody's new setting)
	double SizeFrameLast = 0.0; // (...when its last frame was)
	bool bSizeLandBattle = false; // (...and whether a land battle is on, from its lay of the lighter frame to its lift: LayLeanLand, LiftLeanLand)
	/** tc.Speed.HighMap: a setting laid while the eye is high, and how it stood before. */
	struct FHighTrim
	{
		const TCHAR* Name;
		const TCHAR* Trimmed;
		int32 From; // (the switch's least value that lays it)
		double Above; // (the eye's height it is laid over; lifted 1,500 under it)
		bool bLaid = false;
		FString Was = FString();
		// (how the setting itself reads once Trimmed is laid. 24 December 2026: the lift compared the setting's reading with
		// Trimmed, and Unreal 5.8 reads r.AllowOcclusionQueries, a yes or no, as "false" where "0" was laid: so the queries
		// never came back once the eye had been over 14,000, at any height, until a land battle or a restart; the Mac's
		// logs of the 23rd say "the eye 3944 over the table: r.AllowOcclusionQueries false". r.ShadowQuality, a number,
		// did come back.)
		FString Reads = FString();
		EConsoleVariableFlags By = ECVF_SetByScalability;
	};
	FHighTrim HighTrims[] = {
		{ TEXT("r.AllowOcclusionQueries"), TEXT("0"), 1, 14000.0 },
		{ TEXT("r.ShadowQuality"), TEXT("0"), 1, 16000.0 } };
	int32 PaceLevel = 0; // (tc.Speed.Pace: the step in force: 0 none, 1 the warm pace, 2 the hot one)
	int32 PaceHeat = -1; // (...the heat it was last told: the Mac's own word, or tc.Speed.PaceTry's)
	int32 PaceRelapses = 0; // (...how many times running the Mac warmed again soon after a step was lifted, to three)
	int32 PaceCoolRelapses = 0; // (...and how many of them after a step lifted while the Mac said nominal: nominal heat does not let these go)
	bool bPaceLiftCool = false; // (...whether the step last lifted was lifted while the Mac said nominal)
	int32 PaceFalls = 0; // (...how many lifted steps running fell in their first stretch on trial, to three: the tries are spaced)
	double PaceNominalSince = 0.0; // (...since when the Mac has said nominal heat; 0: it does not; -1: it has for a plain rest, and the longer rests were let go)
	double PaceReadAt = 0.0; // (...when the heat was last read: once a second)
	double PaceLowerSince = 0.0; // (...since when the heat has been below the step in force; 0: it is not)
	double PaceLiftedAt = 0.0; // (...when a step was last lifted and not yet weighed as held or relapsed; 0: none is)
	double PaceTryBegan = 0.0; // (...when tc.Speed.PaceTry's heat was first read, for tc.Speed.PaceTryFor; 0: none is told)
	int32 PaceTryWas = -1; // (...and the heat it told at the last read: another one begins its seconds again)
	double PaceTrialFrom = 0.0; // (...a step just lifted is on trial: from when its frames are counted; 0: none is)
	double PaceTrialLast = 0.0; // (...when the last frame of the trial was seen)
	double PaceTrialSeconds = 0.0; // (...the seconds the frames counted in the stretch under way took: a frame of three frames' time or more is a hitch, no frame of the pace's)
	int32 PaceTrialFrames = 0; // (...and how many they were)
	int32 PaceTrialAsks = 0; // (...the frames a second the lifted step is to hold)
	int32 PaceTrialBlocks = 0; // (...how many stretches of five seconds have been judged)
	double PaceTrialLowest = 0.0; // (...and the fewest frames a second any of them made)
	double PaceTrialOut = 0.0; // (...and the seconds of frames left out of the count: long ones, the window not in front, the cap's wait overrun)
	double PaceTrialStretchOut = 0.0; // (...those of them in the stretch under way)
	/** tc.Speed.Pace: when each long frame of a kind was, the last twenty minutes of them, so that a trial can set its own beside those before its lift. */
	struct FPaceMarks
	{
		TArray<double> At; // (the newest last)
		double Since = 0.0; // (since when none is missing)
		int32 Most = 4096; // (kept at most: the oldest quarter goes, and Since with it)

		void Begin(double Now)
		{
			At.Reset();
			Since = Now;
		}
		void Add(double Now)
		{
			int32 Old = 0; // (twenty minutes covers the longest trial and the same span before its lift)
			while (Old < At.Num() && At[Old] < Now - 1210.0)
			{
				++Old;
			}
			if (At.Num() - Old >= Most)
			{
				Old += Most / 4;
			}
			if (Old > 0)
			{
				Since = FMath::Max(Since, At[Old - 1]);
				At.RemoveAt(0, Old);
			}
			At.Add(Now);
		}
		/** How many fell after From and up to To. */
		int32 In(double From, double To) const
		{
			int32 Count = 0;
			for (const double Each : At)
			{
				Count += Each > From && Each <= To ? 1 : 0;
			}
			return Count;
		}
	};
	FPaceMarks PaceHitches; // (...the hitches: a frame of three frames' time or more with the window in front: a lift's own are told from the game's)
	FPaceMarks PaceOver33; // (...and the frames over 33 ms, the speed log's own count of a long frame, for the guardian's reads)
	double PaceFrameLast = 0.0; // (...and when the last frame was seen)
	struct FLeanKept
	{
		FString Name, Was, Laid;
		EConsoleVariableFlags By = ECVF_SetByScalability;
	};
	TArray<FLeanKept> LeanKept; // (tc.Speed.LeanLand: each setting laid: as it stood before, as it read once laid, and the rank it was laid at)
	TMap<FString, FString> LeanGroups; // (...and each quality group's level, sg.*, as the lay found it)
	TArray<FString> LeanSayNames; // (...the settings the log is to read back two seconds after a lay or a lift)
	double LeanSayAt = 0.0; // (...and when; 0: nothing owed)
	bool bLeanSayLaid = false; // (...after a lay, or after a lift)
	int32 Summaries = 0;
	// (the last five seconds the log closed, its frames a second and worst frame, for a reader that prints them beside
	// its own counts: TheaterSpeed::LastWindow, the air battle's timing eye)
	double LastWindowClock = 0.0, LastWindowRate = 0.0, LastWindowWorstMs = 0.0;

	double Ms(uint64 Cycles)
	{
		return FPlatformTime::ToMilliseconds64(Cycles);
	}

	/**
	 * What is drawn: every part of the world that is registered and shown, how many throw shadows, and the largest
	 * meshes. Then what was on screen in that moment (drawn in the last quarter of a second), kind by kind: a kind is
	 * the owner's class and the part's name without its number ("CampaignMapActor.LandTile", "ArmyPiece.Cloth"). Each
	 * section of a hand-built model is one drawing order per pass; a still one's are kept from frame to frame, the others'
	 * are made again every frame.
	 */
	void Census(UWorld* World)
	{
		struct FEntry
		{
			FString Name;
			int32 Points = 0;
			int32 Triangles = 0;
			int32 Sections = 0;
			bool bShadow = false;
		};
		struct FKind
		{
			int32 Parts = 0;
			int32 Sections = 0;
			int32 Shadowed = 0;
			int64 Triangles = 0;
			int32 Placed = 0; // (an instanced kind's copies, in sight or not)
			bool bStill = false;
			bool bMesh = false;
			bool bInstanced = false;
		};
		TArray<FEntry> Meshes;
		TMap<FString, FKind> Kinds;
		int32 Parts = 0, Shown = 0, Shadowed = 0, Instanced = 0, Instances = 0;
		int64 Points = 0, Triangles = 0, ShadowTriangles = 0;
		int32 OnScreen = 0, OnScreenShadowed = 0, OnScreenMeshes = 0, OnScreenStill = 0, OnScreenSections = 0, StillSections = 0, DrawnOffScreen = 0;
		const double Now = World->GetTimeSeconds();
		const bool bStillOn = TheaterSpeed::StillMeshes();
		for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
		{
			UPrimitiveComponent* Part = *It;
			if (!Part || Part->GetWorld() != World || !Part->IsRegistered())
			{
				continue;
			}
			++Parts;
			if (!Part->IsVisible())
			{
				continue;
			}
			++Shown;
			const bool bShadow = Part->CastShadow != 0;
			Shadowed += bShadow ? 1 : 0;
			const bool bOnScreen = Now - Part->GetLastRenderTimeOnScreen() <= 0.25;
			DrawnOffScreen += !bOnScreen && Now - Part->GetLastRenderTime() <= 0.25 ? 1 : 0;
			FKind* Kind = nullptr;
			if (bOnScreen)
			{
				++OnScreen;
				OnScreenShadowed += bShadow ? 1 : 0;
				const FString Key = FString::Printf(TEXT("%s.%s"), Part->GetOwner() ? *Part->GetOwner()->GetClass()->GetName() : TEXT("-"), *Part->GetFName().GetPlainNameString());
				Kind = &Kinds.FindOrAdd(Key);
				++Kind->Parts;
				Kind->Shadowed += bShadow ? 1 : 0;
			}
			if (UProceduralMeshComponent* Mesh = Cast<UProceduralMeshComponent>(Part))
			{
				FEntry Entry;
				Entry.Name = Mesh->GetOwner() ? FString::Printf(TEXT("%s.%s"), *Mesh->GetOwner()->GetName(), *Mesh->GetName()) : Mesh->GetName();
				Entry.bShadow = bShadow;
				for (int32 Index = 0; Index < Mesh->GetNumSections(); ++Index)
				{
					const FProcMeshSection* Section = Mesh->GetProcMeshSection(Index);
					// (25 December 2026: asked of the still mesh, which also knows a section whose editing copy has been
					// given back, tc.Speed.LeanStill; of any other model, and with the switch off, the same two numbers as before)
					const int32 Corners = UTheaterStillMesh::CornersOf(Mesh, Index);
					if (Section && Section->bSectionVisible && Corners > 0)
					{
						Entry.Points += UTheaterStillMesh::PointsOf(Mesh, Index);
						Entry.Triangles += Corners / 3;
						++Entry.Sections;
					}
				}
				Points += Entry.Points;
				Triangles += Entry.Triangles;
				ShadowTriangles += bShadow ? Entry.Triangles : 0;
				if (Kind)
				{
					const bool bStill = bStillOn && Mesh->IsA<UTheaterStillMesh>();
					Kind->bMesh = true;
					Kind->bStill = bStill;
					Kind->Sections += Entry.Sections;
					Kind->Triangles += Entry.Triangles;
					++OnScreenMeshes;
					OnScreenStill += bStill ? 1 : 0;
					OnScreenSections += Entry.Sections;
					StillSections += bStill ? Entry.Sections : 0;
				}
				if (Entry.Points > 0)
				{
					Meshes.Add(MoveTemp(Entry));
				}
			}
			else if (const UInstancedStaticMeshComponent* Copies = Cast<UInstancedStaticMeshComponent>(Part))
			{
				++Instanced;
				Instances += Copies->GetInstanceCount();
				if (Kind)
				{
					// (an instanced kind's load: every copy it holds and their triangles at the model's finest level. A
					// model with one level is drawn with all of them however small it stands; a clustered kind draws only
					// the copies in sight, each cluster at the level its distance picks.)
					const UStaticMesh* Model = Copies->GetStaticMesh();
					Kind->bInstanced = true;
					Kind->Placed += Copies->GetInstanceCount();
					Kind->Triangles += Model ? static_cast<int64>(Model->GetNumTriangles(0)) * Copies->GetInstanceCount() : 0;
				}
			}
		}
		Meshes.Sort([](const FEntry& A, const FEntry& B) { return A.Points > B.Points; });
		UE_LOG(LogTheater, Display, TEXT("Speed census: %d parts registered, %d shown, %d of them throwing shadows; procedural meshes shown: %lld points, %lld triangles (%lld throwing shadows); %d instanced parts with %d copies"),
			Parts, Shown, Shadowed, Points, Triangles, ShadowTriangles, Instanced, Instances);
		for (int32 Index = 0; Index < FMath::Min(Meshes.Num(), 16); ++Index)
		{
			const FEntry& Each = Meshes[Index];
			UE_LOG(LogTheater, Display, TEXT("Speed census:   %s: %d points, %d triangles, %d section%s%s"),
				*Each.Name, Each.Points, Each.Triangles, Each.Sections, Each.Sections == 1 ? TEXT("") : TEXT("s"), Each.bShadow ? TEXT(", throws shadows") : TEXT(""));
		}
		UE_LOG(LogTheater, Display, TEXT("Speed census, on screen: %d parts (%d throwing shadows); %d hand-built with %d sections, %d of them still with %d sections; %d more drawn only off screen (into a shadow)"),
			OnScreen, OnScreenShadowed, OnScreenMeshes, OnScreenSections, OnScreenStill, StillSections, DrawnOffScreen);
		TArray<TPair<FString, FKind>> ByKind;
		for (const TPair<FString, FKind>& Each : Kinds)
		{
			ByKind.Emplace(Each.Key, Each.Value);
		}
		ByKind.Sort([](const TPair<FString, FKind>& A, const TPair<FString, FKind>& B)
		{
			return A.Value.Sections != B.Value.Sections ? A.Value.Sections > B.Value.Sections : A.Value.Parts > B.Value.Parts;
		});
		FString Line;
		for (int32 Index = 0; Index < FMath::Min(ByKind.Num(), 24); ++Index)
		{
			const FKind& Each = ByKind[Index].Value;
			Line += FString::Printf(TEXT("%s%s %d"), Line.IsEmpty() ? TEXT("") : TEXT("; "), *ByKind[Index].Key, Each.Parts);
			if (Each.bMesh)
			{
				Line += FString::Printf(TEXT(" (%d sections, %lldk triangles%s)"), Each.Sections, (Each.Triangles + 500) / 1000, Each.bStill ? TEXT(", still") : TEXT(""));
			}
			else if (Each.bInstanced)
			{
				Line += FString::Printf(TEXT(" (%d copies, %lldk triangles at the finest level)"), Each.Placed, (Each.Triangles + 500) / 1000);
			}
			Line += Each.Shadowed > 0 ? FString::Printf(TEXT(" [%d throw shadows]"), Each.Shadowed) : FString();
		}
		UE_LOG(LogTheater, Display, TEXT("Speed census, on screen by kind: %s"), *Line);
	}
}

namespace TheaterSpeed
{
	bool IsLogging()
	{
		return bLogging;
	}

	bool TownSquares()
	{
		return CVarTownSquares.GetValueOnGameThread() != 0;
	}

	bool TownShadows()
	{
		return CVarTownShadows.GetValueOnGameThread() != 0;
	}

	bool SmokeTrim()
	{
		return CVarSmokeTrim.GetValueOnGameThread() != 0;
	}

	bool RulesMemo()
	{
		return CVarRulesMemo.GetValueOnGameThread() != 0;
	}

	bool TrainShadows()
	{
		return CVarTrainShadows.GetValueOnGameThread() != 0;
	}

	bool OneEye()
	{
		return CVarOneEye.GetValueOnGameThread() != 0;
	}

	bool FineAside()
	{
		return CVarFineAside.GetValueOnGameThread() != 0;
	}

	bool StillMeshes()
	{
		// (read where a mesh's proxy is made, which may be off the game thread)
		return CVarStillMeshes.GetValueOnAnyThread() != 0;
	}

	bool HoldersLock()
	{
		return CVarHoldersLock.GetValueOnGameThread() != 0;
	}

	bool KeptHeights()
	{
		return CVarKeptHeights.GetValueOnGameThread() != 0;
	}

	bool DressSteps()
	{
		return CVarDressSteps.GetValueOnGameThread() != 0;
	}

	bool FogAside()
	{
		return CVarFogAside.GetValueOnGameThread() != 0;
	}

	int32 ModelWarm()
	{
		return CVarModelWarm.GetValueOnGameThread();
	}

	int32 ModelWarmMB()
	{
		return CVarModelWarmMB.GetValueOnGameThread();
	}

	int32 ModelWarmSea()
	{
		return CVarModelWarmSea.GetValueOnGameThread();
	}

	bool RegionGrid()
	{
		return CVarRegionGrid.GetValueOnAnyThread() != 0; // (asked on the sheets' threads too)
	}

	bool RiverInks()
	{
		return CVarRiverInks.GetValueOnGameThread() != 0;
	}

	bool FrontWeights()
	{
		return CVarFrontWeights.GetValueOnGameThread() != 0;
	}

	bool PictureOnce()
	{
		return CVarPictureOnce.GetValueOnGameThread() != 0;
	}

	bool BordersKept()
	{
		return CVarBordersKept.GetValueOnGameThread() != 0;
	}

	int32 SheetShelf()
	{
		return FMath::Clamp(CVarSheetShelf.GetValueOnGameThread(), 0, 24);
	}

	double TileTime()
	{
		return FMath::Clamp(CVarTileTime.GetValueOnGameThread(), 0, 1000);
	}

	int32 QuietModel()
	{
		return FMath::Clamp(CVarQuietModel.GetValueOnGameThread(), 0, 5);
	}

	int32 SheetHands()
	{
		return QuietModel() == 5 ? FMath::Clamp(CVarSheetHands.GetValueOnGameThread(), 0, 6) : 0;
	}

	bool StandOne()
	{
		return CVarStandOne.GetValueOnGameThread() != 0;
	}

	int32 ShowSpread()
	{
		return FMath::Clamp(CVarShowSpread.GetValueOnGameThread(), 0, 100000000);
	}

	bool SkyTrim()
	{
		return CVarSkyTrim.GetValueOnGameThread() != 0;
	}

	bool SkyOnce()
	{
		return CVarSkyOnce.GetValueOnGameThread() != 0;
	}

	bool BareParts()
	{
		return CVarBareParts.GetValueOnGameThread() != 0;
	}

	bool LeanPuffs()
	{
		return CVarLeanPuffs.GetValueOnGameThread() != 0;
	}

	bool BriskPuffs()
	{
		return CVarBriskPuffs.GetValueOnGameThread() != 0;
	}

	bool PuffsCores()
	{
		return CVarPuffsCores.GetValueOnGameThread() != 0;
	}

	bool NewsCores()
	{
		return CVarNewsCores.GetValueOnGameThread() != 0;
	}

	bool TightFilm()
	{
		return CVarTightFilm.GetValueOnGameThread() != 0;
	}

	bool LeanTracks()
	{
		return CVarLeanTracks.GetValueOnGameThread() != 0;
	}

	int32 LeanFoam()
	{
		return CVarLeanFoam.GetValueOnGameThread();
	}

	bool SwimmersMoved()
	{
		return CVarSwimmersMoved.GetValueOnGameThread() != 0;
	}

	int32 PlainSea()
	{
		return CVarPlainSea.GetValueOnGameThread();
	}

	int32 PlainLand()
	{
		return CVarPlainLand.GetValueOnGameThread();
	}

	bool StraightMesh()
	{
		return CVarStraightMesh.GetValueOnGameThread() != 0;
	}

	bool SettleAhead()
	{
		return CVarSettleAhead.GetValueOnGameThread() != 0;
	}

	bool StraightCloth()
	{
		return CVarStraightCloth.GetValueOnGameThread() != 0;
	}

	bool TornShade()
	{
		return CVarTornShade.GetValueOnGameThread() != 0;
	}

	bool SpareMen()
	{
		return CVarSpareMen.GetValueOnGameThread() != 0;
	}

	bool PlainPiece()
	{
		return CVarPlainPiece.GetValueOnGameThread() != 0;
	}

	bool KeepShade()
	{
		return CVarKeepShade.GetValueOnGameThread() != 0;
	}

	int32 FarShade()
	{
		const int32 Level = CVarFarShade.GetValueOnGameThread();
		return Level == 1 || Level == 2 || Level == 9 ? Level : 0;
	}

	int32 FarShadeTurns()
	{
		return FMath::Clamp(CVarFarShadeTurns.GetValueOnGameThread(), 1, 4);
	}

	int32 StillLeaves()
	{
		return CVarStillLeaves.GetValueOnGameThread() & 3;
	}

	bool WarmField()
	{
		return CVarWarmField.GetValueOnGameThread() != 0;
	}

	bool WarmTwins()
	{
		return CVarWarmTwins.GetValueOnGameThread() != 0;
	}

	int32 QuickField()
	{
		return CVarQuickField.GetValueOnGameThread();
	}

	bool BattleCard()
	{
		return CVarBattleCard.GetValueOnGameThread() != 0;
	}

	// (Speed, 25 December 2026: tc.Speed.SteadyGlide. The whole-game thread's reading of the Mac's logs of 24 December:
	// each stop of the calm tour lays the whole war as it stood at that step, some 0.4 s of one frame on the whole world,
	// and the month's last picture is 0.6 s more as the eye is sent home. The eye eases by Dist * min(seconds * rate, 1):
	// at the calm tour's rate of 3.75 a frame of 0.27 s and more is the whole way in one step, so the travel Brian asked
	// to be calm (16 December 2026: "right now its very choppy, clunky") is a cut on the very frames it was made for.
	// With the switch a frame counts for a thirtieth of a second at most: an eighth of the way that is left.)
	float GlideStep(float DeltaSeconds)
	{
		return CVarSteadyGlide.GetValueOnGameThread() != 0 ? FMath::Min(DeltaSeconds, SteadyGlideStep) : DeltaSeconds;
	}

	void NoteGlide(float DeltaSeconds, double Left, double Far, float Rate)
	{
		// (a long frame with a way still to go; under a fiftieth of the eye's own distance the eye has as good as arrived)
		if (DeltaSeconds > 0.1f && Left > 0.02 * FMath::Max(Far, 1.0))
		{
			const double Took = FMath::Max(FApp::GetDeltaTime(), static_cast<double>(DeltaSeconds)); // (the world's own seconds stop at 0.4)
			UE_LOG(LogTheater, Display, TEXT("Calm travel: a frame of %.0f ms fell in the eye's travel, and the eye went %.0f hundredths of the way it had left in one step (tc.Speed.SteadyGlide %d)"),
				Took * 1000.0, 100.0f * FMath::Clamp(GlideStep(DeltaSeconds) * Rate, 0.0f, 1.0f), CVarSteadyGlide.GetValueOnGameThread() != 0 ? 1 : 0);
		}
	}

	bool HoldAway()
	{
		return CVarHoldAway.GetValueOnGameThread() != 0;
	}

	bool SeaAside()
	{
		return CVarSeaAside.GetValueOnGameThread() != 0;
	}

	bool EasePace()
	{
		return CVarEasePace.GetValueOnGameThread() != 0;
	}

	int32 WideStride()
	{
		return FMath::Clamp(CVarWideStride.GetValueOnGameThread(), 0, 2);
	}

	double PictureShare()
	{
		if (CVarPictureSizes.GetValueOnGameThread() == 0)
		{
			return 1.0;
		}
		// (the share of the window's lines the picture is drawn in: the player's controller sets it to 50 in a fine
		// window, where two of the window's pixels a point are filled from one of the picture's)
		static IConsoleVariable* const Filled = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SecondaryScreenPercentage.GameViewport"));
		const double Hundredths = Filled ? static_cast<double>(Filled->GetFloat()) : 100.0;
		// (0 is the engine's "as the screen asks": the window's own measure then, as before)
		return Hundredths > 0.0 && Hundredths < 100.0 ? FMath::Clamp(Hundredths / 100.0, 0.4, 1.0) : 1.0;
	}

	int32 WarmTell()
	{
		return FMath::Clamp(CVarWarmTell.GetValueOnGameThread(), 0, 2);
	}

	bool MonthQuick()
	{
		return CVarMonthQuick.GetValueOnGameThread() != 0;
	}

	bool SkyAside()
	{
		return CVarSkyAside.GetValueOnGameThread() != 0;
	}

	bool MonthSpread()
	{
		return CVarMonthSpread.GetValueOnGameThread() != 0;
	}

	bool SidesKept()
	{
		return CVarSidesKept.GetValueOnGameThread() != 0;
	}

	bool WarSpread()
	{
		return CVarWarSpread.GetValueOnGameThread() != 0;
	}

	bool CardAside()
	{
		return CVarCardAside.GetValueOnGameThread() != 0;
	}

	bool HandAhead()
	{
		return CVarHandAhead.GetValueOnGameThread() != 0;
	}

	bool BargainsAhead()
	{
		return CVarBargainsAhead.GetValueOnGameThread() != 0;
	}

	double LanesSpread()
	{
		return FMath::Clamp(static_cast<double>(CVarLanesSpread.GetValueOnGameThread()), 0.0, 1000.0);
	}

	bool SaveAside()
	{
		return CVarSaveAside.GetValueOnGameThread() != 0;
	}

	bool NationsAside()
	{
		return CVarNationsAside.GetValueOnGameThread() != 0;
	}

	bool MonthAside()
	{
		return CVarMonthAside.GetValueOnGameThread() != 0;
	}

	bool PicturesAside()
	{
		return CVarPicturesAside.GetValueOnGameThread() != 0;
	}

	bool PictureRun()
	{
		const TCHAR* Line = FCommandLine::Get();
		return FCString::Strifind(Line, TEXT("TheaterShots=")) != nullptr && FCString::Strifind(Line, TEXT("TheaterSteps=")) == nullptr;
	}

	double TreesSpread()
	{
		return FMath::Clamp(static_cast<double>(CVarTreesSpread.GetValueOnGameThread()), 0.0, 1000.0);
	}

	bool TreesEven()
	{
		return CVarTreesEven.GetValueOnGameThread() != 0;
	}

	double ParkedSpread()
	{
		return FMath::Clamp(static_cast<double>(CVarParkedSpread.GetValueOnGameThread()), 0.0, 1000.0);
	}

	bool StillShade()
	{
		// (read where a mesh's proxy is made, which may be off the game thread)
		return CVarStillShade.GetValueOnAnyThread() != 0;
	}

	bool PieceShade()
	{
		return CVarPieceShade.GetValueOnGameThread() != 0;
	}

	bool PieceStill()
	{
		return CVarPieceStill.GetValueOnGameThread() != 0;
	}

	double PiecesSpread()
	{
		return FMath::Clamp(static_cast<double>(CVarPiecesSpread.GetValueOnGameThread()), 0.0, 1000.0);
	}

	bool KeepShips()
	{
		return CVarKeepShips.GetValueOnGameThread() != 0;
	}

	float SidesFade()
	{
		return FMath::Clamp(CVarSidesFade.GetValueOnGameThread(), 0.0f, 2.0f);
	}

	FQuietModelling::FQuietModelling(int32 How)
		: Was(QuietHere)
	{
		QuietHere = How;
	}

	FQuietModelling::~FQuietModelling()
	{
		QuietHere = Was;
	}

	FModelLoop ModelLoop(EParallelForFlags AsEver)
	{
		// (1, 3 and 4 keep the loop to the thread it is on, and so does 5 where it has no helpers free: a loop inside a
		// loop; 2 spreads it at the background's priority)
		return { QuietHere == 2 ? EParallelForFlags::BackgroundPriority : QuietHere != 0 ? EParallelForFlags::ForceSingleThread : AsEver, QuietHere == 5 ? CrewHere : nullptr };
	}

	void ParallelFor(int32 Num, TFunctionRef<void(int32)> Body, FModelLoop How)
	{
		if (!How.Crew)
		{
			::ParallelFor(Num, Body, How.Flags); // (as before)
			return;
		}
		CrewHere = nullptr; // (one loop at a time: one inside this one runs on the thread it is met on)
		How.Crew->Do(Num, &Body, [](const void* Loop, int32_t Index) { (*static_cast<const TFunctionRef<void(int32)>*>(Loop))(Index); });
		CrewHere = How.Crew;
	}

	TFuture<void> ModelAside(int32 How, TUniqueFunction<void()> Work, int32 Hands)
	{
		if (How == 5 && Hands > 0)
		{
			// The sheet's thread as with 3, and its helpers with it (Campaign/SheetCrew.h). They stand idle between its
			// loops, and are gone before the future says that the sheet is done.
			return AsyncThread([Hands, Mine = MoveTemp(Work)]()
			{
				TheaterSheetCrew::FCrew Crew;
				TArray<TFuture<void>> Helpers;
				for (int32 Hand = 0; Hand < Hands; ++Hand)
				{
					Helpers.Add(AsyncThread([&Crew]()
					{
						const FQuietModelling Alone(1); // (a loop inside a helper's row runs on the helper)
						Crew.Serve();
					}, 8 * 1024 * 1024, TPri_Lowest));
				}
				CrewHere = &Crew;
				Mine();
				CrewHere = nullptr;
				Crew.Close();
				for (const TFuture<void>& Helper : Helpers)
				{
					Helper.Wait();
				}
			}, 8 * 1024 * 1024, TPri_Lowest);
		}
		if (How >= 3)
		{
			// A thread of its own for this one sheet, at the lowest priority the engine has, so that the frame's own
			// threads are before it for the fast cores. (Its stack is given room: the engine's pool threads, where the
			// modelling has always run, are not small.) With 4, on a Mac, the thread also tells the system that it is
			// background work, which Apple's chips keep to their efficiency cores. Its loops run on it alone (ModelLoop).
			return AsyncThread([How, Mine = MoveTemp(Work)]()
			{
#if PLATFORM_MAC
				if (How == 4)
				{
					setpriority(PRIO_DARWIN_THREAD, 0, PRIO_DARWIN_BG);
				}
#endif
				Mine();
			}, 8 * 1024 * 1024, TPri_Lowest);
		}
		return Async(EAsyncExecution::ThreadPool, MoveTemp(Work)); // (as before)
	}

	void NoteMade(EMade What, int32 HowMany)
	{
		if (bLogging && What < EMade::Count)
		{
			MadeNow[static_cast<int32>(What)].fetch_add(HowMany, std::memory_order_relaxed);
		}
	}

	void NoteStillKind(FName Kind, int32 Points)
	{
		if (bLogging)
		{
			FScopeLock Lock(&KindsGuard);
			FIntPoint& Count = KindsNow.FindOrAdd(Kind, FIntPoint::ZeroValue);
			++Count.X;
			Count.Y += Points;
		}
	}

	void NoteSheets(int32 Modelling, int32 Standing, int32 Shelved)
	{
		SheetsModelling = Modelling;
		SheetsStanding = Standing;
		SheetsShelved = Shelved;
	}

	FHoldersRead::FHoldersRead()
		: bHeld(!IsInGameThread())
	{
		if (bHeld)
		{
			HoldersGuard.ReadLock();
		}
	}

	void FHoldersRead::Release()
	{
		if (bHeld)
		{
			HoldersGuard.ReadUnlock();
			bHeld = false;
		}
	}

	FHoldersChange::FHoldersChange(bool bNeeded)
		: bHeld(bNeeded)
	{
		if (bHeld)
		{
			HoldersGuard.WriteLock();
		}
	}

	void FHoldersChange::Release()
	{
		if (bHeld)
		{
			HoldersGuard.WriteUnlock();
			bHeld = false;
		}
	}

	FEye::FEye(const APlayerController* InPlayer)
		: Player(InPlayer)
	{
		// (As UGameplayStatics::ProjectWorldToScreen does it, once.)
		if (!Player || !OneEye())
		{
			return;
		}
		const ULocalPlayer* const Local = Player->GetLocalPlayer();
		if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport)
		{
			return;
		}
		FSceneViewProjectionData Projection;
		if (Local->GetProjectionData(Local->ViewportClient->Viewport, Projection))
		{
			ViewProjection = Projection.ComputeViewProjectionMatrix();
			Rect = Projection.GetConstrainedViewRect();
			bOwn = true;
		}
	}

	// (Release 2, the far side: where the eye looks along the world's +Y and how far round the world is; see RoundWorld.
	// The game's own thread only.)
	static double SeamEyeAlong = 0.0, SeamSpan = 0.0;

	void RoundWorld(double EyeAlong, double Span)
	{
		SeamEyeAlong = EyeAlong;
		SeamSpan = FMath::Max(Span, 0.0);
	}

	/** How far along the world's +Y a place is moved to stand in the turn of the world nearest the eye (0 where the world does not go round). */
	static double TurnToEye(double Along)
	{
		return SeamSpan > 0.0 ? FMath::RoundToDouble((SeamEyeAlong - Along) / SeamSpan) * SeamSpan : 0.0;
	}

	bool FEye::Project(const FVector& World, FVector2D& OutScreen) const
	{
		// (the point in the turn of the world nearest the eye, where the world goes round; as given where it does not)
		return ProjectSeen(SeamSpan > 0.0 ? FVector(World.X, World.Y + TurnToEye(World.Y), World.Z) : World, OutScreen);
	}

	bool FEye::ProjectWith(const FVector& Middle, const FVector& World, FVector2D& OutScreen) const
	{
		return ProjectSeen(SeamSpan > 0.0 ? FVector(World.X, World.Y + TurnToEye(Middle.Y), World.Z) : World, OutScreen);
	}

	bool FEye::ProjectSeen(const FVector& Seen, FVector2D& OutScreen) const
	{
		if (!bOwn)
		{
			return Player && Player->ProjectWorldLocationToScreen(Seen, OutScreen, false);
		}
		// (The controller's own way then lets PostProcessWorldToScreen have its say; the campaign's controller leaves
		// it as the engine has it, which says yes and changes nothing.)
		return FSceneView::ProjectWorldToScreen(Seen, Rect, ViewProjection, OutScreen);
	}

	int32 SlotFor(const TCHAR* Name)
	{
		TArray<FSlot>& Each = Slots();
		const int32 Found = Each.IndexOfByPredicate([Name](const FSlot& Slot) { return Slot.Name == Name; });
		if (Found != INDEX_NONE)
		{
			return Found;
		}
		FSlot& Slot = Each.AddDefaulted_GetRef();
		Slot.Name = Name;
		return Each.Num() - 1;
	}

	void AddTime(int32 Slot, uint64 Cycles)
	{
		TArray<FSlot>& Each = Slots();
		if (Each.IsValidIndex(Slot))
		{
			Each[Slot].Frame += Cycles;
			++Each[Slot].Calls;
			++Each[Slot].FrameCalls;
			Each[Slot].FrameLongest = FMath::Max(Each[Slot].FrameLongest, Cycles);
		}
	}

	// (Speed, 25 December 2026: the step player's "set	tc.NAME=VALUE".) One of the game's own console variables set
	// between two steps of a step run, so that one sitting plays the same months both ways of a switch: two launches
	// differ by the Mac's heat and by what its disk holds ready, the second war of one launch by neither. Only names
	// that begin with "tc." are taken: a step file prices the game's switches and sets nothing of the engine's.
	bool SetByStep(const FString& NameIsValue, FString& OutSays)
	{
		FString Name, Value;
		if (!NameIsValue.Split(TEXT("="), &Name, &Value))
		{
			OutSays = TEXT("not tc.NAME=VALUE");
			return false;
		}
		Name.TrimStartAndEndInline();
		Value.TrimStartAndEndInline();
		IConsoleVariable* Variable = Name.StartsWith(TEXT("tc.")) ? IConsoleManager::Get().FindConsoleVariable(*Name) : nullptr;
		if (!Variable)
		{
			OutSays = TEXT("no console variable of the game's by that name");
			UE_LOG(LogTheater, Warning, TEXT("Speed: a step names no console variable of the game's called %s"), *Name);
			return false;
		}
		const FString Was = Variable->GetString();
		Variable->Set(*Value, ECVF_SetByConsole);
		OutSays = FString::Printf(TEXT("%s, was %s"), *Variable->GetString(), *Was);
		UE_LOG(LogTheater, Display, TEXT("Speed: %s set to %s, was %s (a step of the step player)"), *Name, *Variable->GetString(), *Was);
		return true;
	}

	void NoteRulesCall(const FString& Function, double Seconds, bool bFromMemo)
	{
		if (!bLogging)
		{
			return;
		}
		FRulesTally& Tally = RulesTallies().FindOrAdd(Function);
		++Tally.Calls;
		Tally.FromMemo += bFromMemo ? 1 : 0;
		Tally.Total += Seconds * 1000.0;
		Tally.Worst = FMath::Max(Tally.Worst, Seconds * 1000.0);
		if (Seconds > 0.015)
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: the rules took %.1f ms over %s"), Seconds * 1000.0, *Function);
		}
	}

	// (Speed: tc.Speed.TidyAside, the second half.) The clear-out is a frame of 40 to 63 ms. Behind a pause the game
	// already has (a frame of over a quarter of a second: a load, a month's end) it is not seen, and the engine then
	// counts its five minutes from there. So after such a frame it is asked for at once, for the frame that follows,
	// unless it was done or asked for in the last half minute: a month's end is several long frames, and one clear-out
	// serves them all. It only sets the engine's own flag (UEngine::ForceGarbageCollection, no full purge): the engine
	// does it in its own place in the next frame, as it does when its clock runs out.
	// (Mended after the builder's capture 3 of 18 November, build 1688. A tenth of a second took in the game's own
	// stutters, 100 and 140 ms, and made each of them 40 ms longer: a quarter of a second takes the loads and the
	// months' ends and leaves those. And the half minute does not hold when a clear-out is owed, see TidyWhenHeavy:
	// a second load inside the half minute left its 900 MB to be cleared out in the open.)
	// (Speed: tc.Speed.TidyBattle. Whether the clear-out waits for a battle's end: the switch asked, a scene with the
	// picture, and its opening over. In the opening the field or the sky comes up, in frames of a second and more, and
	// the clear-out behind those takes away what the table left: so the opening lasts until one clear-out has been
	// DONE since the scene took the picture (an ask alone is not counted: the engine may put it off a frame, and a
	// longer wait set meanwhile would cancel it), and five seconds at the least; with none done, 45 s, by which time
	// no battle has begun its fight.)
	static const double TidyOpeningLeast = 5.0, TidyOpeningMost = 45.0;
	static bool TidyWaitsForBattle(double Now)
	{
		if (CVarTidyBattle.GetValueOnGameThread() == 0 || CVarTidyAside.GetValueOnGameThread() == 0 || SceneSince <= 0.0)
		{
			return false;
		}
		const double In = Now - SceneSince;
		return In > TidyOpeningMost || (In > TidyOpeningLeast && TidyDoneAt > SceneSince);
	}

	static void TidyBehind(double FrameTook)
	{
		if (FrameTook > 0.25 && TidyWaitsForBattle(FPlatformTime::Seconds()))
		{
			// (a stop in a fight is not made longer: on the Mac, 24 December 2026, a frame of 247 ms behind a stop of 266.
			// Said at most every ten seconds: a row of long frames is one stop.)
			if (bLogging && FPlatformTime::Seconds() - TidyLeftSaidAt > 10.0)
			{
				TidyLeftSaidAt = FPlatformTime::Seconds();
				UE_LOG(LogTheater, Display, TEXT("Speed: a pause of %.0f ms in a battle is not taken for the engine's clear-out, which waits for the battle's end (tc.Speed.TidyBattle)"), FrameTook * 1000.0);
			}
			return;
		}
		if (FrameTook > 0.25 && CVarTidyAside.GetValueOnGameThread() != 0 && GEngine && (bTidyOwed || FPlatformTime::Seconds() - TidiedAt > 30.0))
		{
			TidiedAt = FPlatformTime::Seconds(); // (asked: not asked again for half a minute, whatever comes of it, unless one is owed again)
			bTidyOwed = false;
			GEngine->ForceGarbageCollection(false);
			if (bLogging)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the engine's clear-out is asked for behind a pause of %.0f ms (tc.Speed.TidyAside)"), FrameTook * 1000.0);
			}
		}
	}

	// (...and its bound.) What waits to be cleared out is held in memory until it is. In the builder's capture 2 of
	// 18 November (build 1684, run F) a journey that stood 6,900 tiles and handed 8,440 models over in three minutes
	// with no clear-out held 600 MB more at its end than the same journey cleared every minute: about 200 MB a
	// minute, at a pace no player keeps. So the wait is not left to the clock alone. The game's memory is read once
	// a second, and when it stands half a gigabyte over the least it has been since the last clear-out, one is OWED:
	// the next pause is taken for it whenever the last was. Only at two gigabytes over is it asked for in the open.
	// (Mended after capture 3, run I, where it was asked for in the open at half a gigabyte. Four loads in half a
	// minute left 935 MB, so a list of loads was cleared out every half minute, wherever the eye was, in frames of
	// 97 and 138 ms on a slowed Mac: more often than Unreal's own minute and for longer. The memory a load brings
	// is not waste either, and the first clear-out of every run was for the world itself, 1,300 MB of it.)
	static void TidyWhenHeavy(double Now)
	{
		if (Now - TidyWeighedAt < 1.0)
		{
			return;
		}
		TidyWeighedAt = Now;
		const double HoldsMB = static_cast<double>(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024.0);
		if (TidyLowMB <= 0.0 || HoldsMB < TidyLowMB)
		{
			TidyLowMB = HoldsMB;
			return;
		}
		if (CVarTidyAside.GetValueOnGameThread() == 0 || !GEngine)
		{
			return;
		}
		const double OverMB = HoldsMB - TidyLowMB;
		if (OverMB > 2000.0 && Now - TidiedAt > 30.0)
		{
			TidiedAt = Now;
			bTidyOwed = false;
			GEngine->ForceGarbageCollection(false);
			if (bLogging)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the engine's clear-out is asked for with the game holding %.0f MB, %.0f over its least since the last (tc.Speed.TidyAside)"), HoldsMB, OverMB);
			}
		}
		else if (OverMB > 500.0 && !bTidyOwed)
		{
			bTidyOwed = true;
			if (bLogging)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the engine's clear-out is owed, the game holding %.0f MB, %.0f over its least since the last: the next pause is taken for it (tc.Speed.TidyAside)"), HoldsMB, OverMB);
			}
		}
	}

	// (Speed: tc.Speed.TidyBattle, the engine's own clock. Told every frame whether a battle's scene has the picture,
	// by the player's tick through TrimHighMap. In a battle's fight the engine's own wait between clear-outs is held
	// off, an hour, and put back as it was found when the scene is put away or the switch is taken off: the engine has
	// then waited longer than its wait and clears out in the next frame, behind the way back to the table, and one is
	// owed besides, so that the way back's own pause is taken whenever the last was. In a test's run only where the
	// switch is 2: a test keeps its minute, which is what finds an object held too loosely (see the first half).)
	static void NoteSceneForTidy(bool bScene)
	{
		const double Now = FPlatformTime::Seconds();
		if (bScene && SceneSince <= 0.0)
		{
			SceneSince = Now;
		}
		else if (!bScene)
		{
			SceneSince = 0.0;
		}
		const int32 Asked = CVarTidyBattle.GetValueOnGameThread();
		const bool bHoldOff = TidyWaitsForBattle(Now) && (Asked >= 2 || !FApp::IsUnattended());
		if (bHoldOff == (TidyEveryWas > 0.0f))
		{
			return;
		}
		static const TCHAR* const EveryName = TEXT("gc.TimeBetweenPurgingPendingKillObjects");
		IConsoleVariable* const Between = IConsoleManager::Get().FindConsoleVariable(EveryName);
		if (!Between)
		{
			return;
		}
		if (bHoldOff)
		{
			// (the wait as found is kept whatever comes of the set, so that it is tried once a scene and put back the same)
			const float Was = Between->GetFloat();
			TidyEveryWas = FMath::Max(Was, 1.0f);
			if (Was < 3600.0f)
			{
				Between->Set(3600.0f, ECVF_SetByCode);
			}
			UE_LOG(LogTheater, Display, TEXT("Speed: the engine's own clear-out is held off while the battle stands, %s %.0f where it was %.0f (tc.Speed.TidyBattle)"), EveryName, Between->GetFloat(), Was);
		}
		else
		{
			Between->Set(TidyEveryWas, ECVF_SetByCode);
			// (what waited: the game's memory now against the least it held since the last clear-out, which is the most a
			// battle without one has piled up)
			const double HoldsMB = static_cast<double>(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024.0);
			UE_LOG(LogTheater, Display, TEXT("Speed: the engine's own clear-out is let go again, %s back at %.0f, and one is owed; the game holds %.0f MB, %.0f over its least since the last (tc.Speed.TidyBattle)"),
				EveryName, Between->GetFloat(), HoldsMB, TidyLowMB > 0.0 ? FMath::Max(HoldsMB - TidyLowMB, 0.0) : 0.0);
			TidyEveryWas = 0.0f;
			bTidyOwed = true;
		}
	}

	/** The seconds of a core's time a process has had since it began, user's and system's together; under 0 where it is not told. HelpersGuard held. */
	static double ProcessSeconds(int32 ProcessId)
	{
#if PLATFORM_MAC
		struct rusage_info_v2 Info;
		if (proc_pid_rusage(ProcessId, RUSAGE_INFO_V2, reinterpret_cast<rusage_info_t*>(&Info)) == 0)
		{
			// (the two times are in the chip's own ticks, mach_absolute_time's: 125/3 ns each on Apple's chips, 1 on Intel's)
			static mach_timebase_info_data_t Base = { 0, 0 };
			if (Base.denom == 0)
			{
				mach_timebase_info(&Base);
			}
			if (Base.denom != 0)
			{
				return static_cast<double>(Info.ri_user_time + Info.ri_system_time) * static_cast<double>(Base.numer) / static_cast<double>(Base.denom) * 1e-9;
			}
		}
#endif
		return -1.0;
	}

	void NoteRulesHelper(int32 ProcessId, bool bBegun)
	{
		FScopeLock Lock(&HelpersGuard);
		if (bBegun)
		{
			Helpers.AddUnique(ProcessId);
			bHelperEver = true;
		}
		else if (Helpers.Remove(ProcessId) > 0)
		{
			HelpersEndedSeconds += FMath::Max(ProcessSeconds(ProcessId), 0.0); // (its last reading, while it still runs)
		}
	}

	// (The second speed detective's, 18 November 2026, after capture 3: four runs on build 1688 in which the same
	// work on the same view took the graphics chip 12 ms at the first run's start and 21 to 25 ms from its second
	// minute to the fourth run's end, and the same load's SetLand 224, 293, 386 and 367 ms. The Mac has no fan and
	// slows its own chip when it is hot, which is the likeliest reading, or another program was busy: the log could
	// not say which.
	// So each five seconds the log has a line on the machine: the system's own word on its heat, and how many of the
	// chip's cores were kept busy by the game and by everything else. Read on a Mac alone, with no cost to a frame.)
	static FMachineReading ReadMachine()
	{
		FMachineReading Seen;
		Seen.Clock = FPlatformTime::Seconds();
		{
			// (The rules' helper is a process of its own, the JavaScript shell FRulesHost starts: its work is not in this
			// program's time, and was counted among "other programs", against the quiet a fair timing asks for. The
			// speed guardian, 28 November.)
			FScopeLock Lock(&HelpersGuard);
			Seen.bHelperTold = bHelperEver;
			Seen.HelperSeconds = HelpersEndedSeconds;
			for (const int32 ProcessId : Helpers)
			{
				Seen.HelperSeconds += FMath::Max(ProcessSeconds(ProcessId), 0.0);
			}
		}
#if PLATFORM_MAC
		struct rusage Usage;
		if (getrusage(RUSAGE_SELF, &Usage) == 0)
		{
			Seen.GameSeconds = static_cast<double>(Usage.ru_utime.tv_sec) + static_cast<double>(Usage.ru_utime.tv_usec) * 1e-6
				+ static_cast<double>(Usage.ru_stime.tv_sec) + static_cast<double>(Usage.ru_stime.tv_usec) * 1e-6;
		}
		static const host_t Host = mach_host_self();
		natural_t CoreCount = 0;
		processor_info_array_t Info = nullptr;
		mach_msg_type_number_t InfoCount = 0;
		if (host_processor_info(Host, PROCESSOR_CPU_LOAD_INFO, &CoreCount, &Info, &InfoCount) == KERN_SUCCESS && Info != nullptr)
		{
			const processor_cpu_load_info_data_t* Load = reinterpret_cast<const processor_cpu_load_info_data_t*>(Info);
			for (natural_t Core = 0; Core < CoreCount; ++Core)
			{
				const uint64 AtWork = static_cast<uint64>(Load[Core].cpu_ticks[CPU_STATE_USER]) + static_cast<uint64>(Load[Core].cpu_ticks[CPU_STATE_SYSTEM])
					+ static_cast<uint64>(Load[Core].cpu_ticks[CPU_STATE_NICE]);
				Seen.BusyTicks += AtWork;
				Seen.AllTicks += AtWork + static_cast<uint64>(Load[Core].cpu_ticks[CPU_STATE_IDLE]);
			}
			Seen.Cores = static_cast<int32>(CoreCount);
			Seen.bValid = CoreCount > 0;
			vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(Info), static_cast<vm_size_t>(InfoCount) * sizeof(integer_t));
		}
#endif
		return Seen;
	}

	// (Speed, 24 December 2026.) The engine's own times for its game, drawing and RHI threads hold their waiting for one
	// another and for the chip: in the film's close shots at Vinnitsa the drawing thread reads 24 to 30 ms, and neither
	// that nor Unreal's CSV profile says how much of it is work. The system knows what each thread has had of a core. So,
	// beside the machine's line, one for the threads. On a Mac alone, and only while the speed log is written.
	/** Every thread of the game's own: the system's number for it, its name, and the seconds of a core it has had since it began. */
	struct FThreadReading
	{
		uint64 Id = 0;
		FString Name;
		double Seconds = 0.0;
	};
	static TArray<FThreadReading> ReadThreads()
	{
		TArray<FThreadReading> Seen;
#if PLATFORM_MAC
		thread_act_array_t Threads = nullptr;
		mach_msg_type_number_t ThreadCount = 0;
		if (task_threads(mach_task_self(), &Threads, &ThreadCount) != KERN_SUCCESS || Threads == nullptr)
		{
			return Seen;
		}
		for (mach_msg_type_number_t K = 0; K < ThreadCount; ++K)
		{
			thread_identifier_info_data_t Number;
			mach_msg_type_number_t NumberCount = THREAD_IDENTIFIER_INFO_COUNT;
			thread_basic_info_data_t Had;
			mach_msg_type_number_t HadCount = THREAD_BASIC_INFO_COUNT;
			if (thread_info(Threads[K], THREAD_IDENTIFIER_INFO, reinterpret_cast<thread_info_t>(&Number), &NumberCount) == KERN_SUCCESS
				&& thread_info(Threads[K], THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&Had), &HadCount) == KERN_SUCCESS)
			{
				FThreadReading& One = Seen.AddDefaulted_GetRef();
				One.Id = Number.thread_id;
				One.Seconds = static_cast<double>(Had.user_time.seconds) + static_cast<double>(Had.system_time.seconds)
					+ (static_cast<double>(Had.user_time.microseconds) + static_cast<double>(Had.system_time.microseconds)) * 1e-6;
				char Name[128] = { 0 };
				if (const pthread_t Of = pthread_from_mach_thread_np(Threads[K]))
				{
					pthread_getname_np(Of, Name, sizeof(Name));
				}
				One.Name = Name[0] != 0 ? FString(UTF8_TO_TCHAR(Name)) : FString(TEXT("no name"));
			}
			mach_port_deallocate(mach_task_self(), Threads[K]);
		}
		vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(Threads), static_cast<vm_size_t>(ThreadCount) * sizeof(thread_act_t));
#endif
		return Seen;
	}

	/** "GameThread 12.3, RHIThread 8.1, 3 of Foreground Worker 14.2, ...": the milliseconds of a core a frame each had since Was, the most first,
	 * threads of one name but for their number together; Was is brought up to now. Empty where nothing is told, and the first time. */
	static FString ThreadsLine(TMap<uint64, double>& Was, double Frames)
	{
		const TArray<FThreadReading> Seen = ReadThreads();
		TMap<FString, TPair<int32, double>> Kinds;
		TMap<uint64, double> Now;
		for (const FThreadReading& One : Seen)
		{
			Now.Add(One.Id, One.Seconds);
			const double* Before = Was.Find(One.Id);
			const double Ms = FMath::Max(One.Seconds - (Before ? *Before : 0.0), 0.0) * 1000.0 / Frames;
			if (Ms < 0.005)
			{
				continue; // (asleep all through)
			}
			FString Kind = One.Name;
			while (Kind.Len() > 1 && (FChar::IsDigit(Kind[Kind.Len() - 1]) || Kind[Kind.Len() - 1] == TEXT('#') || Kind[Kind.Len() - 1] == TEXT(' ')))
			{
				Kind.LeftChopInline(1);
			}
			TPair<int32, double>& Sum = Kinds.FindOrAdd(Kind, TPair<int32, double>(0, 0.0));
			++Sum.Key;
			Sum.Value += Ms;
		}
		const bool bFirst = Was.Num() == 0;
		Was = MoveTemp(Now);
		FString Line;
		if (bFirst || Kinds.Num() == 0)
		{
			return Line;
		}
		Kinds.ValueSort([](const TPair<int32, double>& A, const TPair<int32, double>& B) { return A.Value > B.Value; });
		int32 Told = 0, RestThreads = 0;
		double Rest = 0.0;
		for (const TPair<FString, TPair<int32, double>>& OfKind : Kinds)
		{
			if (Told < 9 && OfKind.Value.Value >= 0.05)
			{
				Line += FString::Printf(TEXT("%s%s%s %.1f"), Told > 0 ? TEXT(", ") : TEXT(""), OfKind.Value.Key > 1 ? *FString::Printf(TEXT("%d of "), OfKind.Value.Key) : TEXT(""), *OfKind.Key, OfKind.Value.Value);
				++Told;
			}
			else
			{
				RestThreads += OfKind.Value.Key;
				Rest += OfKind.Value.Value;
			}
		}
		return RestThreads > 0 ? Line + FString::Printf(TEXT("; %d more together %.1f"), RestThreads, Rest) : Line;
	}

	/** The system's own word on its heat: 0 nominal, 1 moderate, 2 heavy, 3 trapping, 4 sleeping; -1 where it is not told. */
	static int32 ReadHeat()
	{
#if PLATFORM_MAC
		// (the level the system's own heat keeper publishes, which needs no leave to read; the coarser "thermal state" a
		// program is offered calls both moderate and heavy "fair")
		static int Token = 0;
		static const bool bRegistered = notify_register_check("com.apple.system.thermalpressurelevel", &Token) == NOTIFY_STATUS_OK;
		uint64_t Level = 0;
		if (bRegistered && notify_get_state(Token, &Level) == NOTIFY_STATUS_OK)
		{
			return static_cast<int32>(Level);
		}
#endif
		return -1;
	}

	void ApplyCommandLineSets()
	{
		// ("-TheaterSet=tc.Speed.SheetShelf=0,tc.Speed.QuietModel=1": console variables set from the command line, once,
		// for a run of the step player with one of the switches the other way. -TheaterTime tries settings against
		// each other with the eye held in one place, which never takes a fine sheet down or brings new ground up.
		// Done as the table begins to be laid (ACampaignMapActor::BuildMap), so that a switch read only in the laying
		// is set in time: the pre-checker's note on 0108ac6, where it was done at the first frame, after the laying.)
		static bool bSetAsked = false;
		if (!bSetAsked)
		{
			bSetAsked = true;
			FString Asked;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSet="), Asked, false))
			{
				TArray<FString> Each;
				Asked.ParseIntoArray(Each, TEXT(","), true);
				for (const FString& One : Each)
				{
					FString Name, Value;
					if (!One.Split(TEXT("="), &Name, &Value))
					{
						continue;
					}
					Name.TrimStartAndEndInline();
					Value.TrimStartAndEndInline();
					if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name))
					{
						Variable->Set(*Value, ECVF_SetByConsole);
						UE_LOG(LogTheater, Display, TEXT("Speed: %s set to %s (-TheaterSet)"), *Name, *Value);
					}
					else
					{
						UE_LOG(LogTheater, Warning, TEXT("Speed: -TheaterSet names no console variable called %s"), *Name);
					}
				}
			}
			// (Speed: tc.Speed.FontRoom, after the command line's sets so that one of them can turn it off.) Unreal keeps
			// the letters it has cut on pages 1024 points square and, with one page allowed, throws every letter away
			// when a second page is wanted ("FontCache flush requested. Reason: Large atlases out of space; 2/1
			// Textures"), then cuts them all again and lays every panel out afresh: a 25 to 45 ms frame about ten times
			// in a two-minute journey over the world, in the builder's capture of 18 November (build 1680). The names
			// lettered on the map at their two largest sizes do not fit one page with everything else. Eight pages are
			// allowed here (8 MB at most). The pre-checker read the engine: the number is read each time a page is
			// added (FontCache.cpp 30 to 55, TextureAtlas.cpp 446 to 475), so setting it here is in time.
			if (CVarFontRoom.GetValueOnGameThread() != 0)
			{
				static const TCHAR* const PagesName = TEXT("Slate.MaxFontAtlasPagesBeforeFlush");
				if (IConsoleVariable* Pages = IConsoleManager::Get().FindConsoleVariable(PagesName))
				{
					if (Pages->GetInt() < 8)
					{
						Pages->Set(8, ECVF_SetByCode);
						UE_LOG(LogTheater, Display, TEXT("Speed: %s set to %d (tc.Speed.FontRoom)"), PagesName, Pages->GetInt());
					}
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Speed: tc.Speed.FontRoom found no console variable called %s"), PagesName);
				}
			}
			// (Speed, 23 December 2026: tc.Speed.SpareLight.) Every frame Unreal lights two boxes of air round the eye, by
			// every lamp and the sky, for whatever see-through thing in them asks how it is lit. Nothing here asks: the
			// smoke, the clouds, the glass, the water's foam and the lines on the map are all drawn in the light painted
			// into them (Tools/build_content.py makes every see-through material unlit). So the chip's time for it was
			// spent for nothing, on the map and in the battles alike. A see-through material that is ever made LIT needs
			// this put back, or it is drawn black. (Set by code, so a quality group or a launch's own word still rules
			// where it is stronger.)
			if (CVarSpareLight.GetValueOnGameThread() != 0)
			{
				static const TCHAR* const VolumeName = TEXT("r.TranslucencyLightingVolume");
				if (IConsoleVariable* Volume = IConsoleManager::Get().FindConsoleVariable(VolumeName))
				{
					if (Volume->GetInt() != 0)
					{
						Volume->Set(0, ECVF_SetByCode);
						UE_LOG(LogTheater, Display, TEXT("Speed: %s set to %d (tc.Speed.SpareLight)"), VolumeName, Volume->GetInt());
					}
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Speed: tc.Speed.SpareLight found no console variable called %s"), VolumeName);
				}
			}
			// (Speed: tc.Speed.TidyAside, the first half.) Every 61.1 s exactly Unreal clears out what is no longer used,
			// all in one frame, and under the editor's program that is every object the editor has as well as the game's:
			// a frame of 40 to 63 ms wherever the eye is and whatever the player is doing, eleven times in the five runs
			// of the builder's capture of 18 November (build 1680; "EngineClearOut" in the long-frame line). A hundred and
			// eighty stutters in a three-hour evening. It is asked for every five minutes here. What waits longer to be
			// cleared is what a journey drops: at most the pictures of the fine sheets dropped from the shelf in those
			// minutes, 15 to 20 MB each. The second half is in NoteFrame.
			// (Not in a test's run, "-unattended": there the clear-out every minute is what finds an object held too
			// loosely, as it found the effects kit's materials on 18 November, and a two-minute run with the wait at
			// five minutes would never clear out at all. A test keeps its minute, and by the second half clears out
			// behind its loads as well, which is more often than before. A timing run that wants an evening's wait
			// asks for it: -TheaterSet=gc.TimeBetweenPurgingPendingKillObjects=300.)
			if (CVarTidyAside.GetValueOnGameThread() != 0 && !FApp::IsUnattended())
			{
				static const TCHAR* const EveryName = TEXT("gc.TimeBetweenPurgingPendingKillObjects");
				const float Every = 300.0f;
				if (IConsoleVariable* Between = IConsoleManager::Get().FindConsoleVariable(EveryName))
				{
					if (Between->GetFloat() < Every)
					{
						Between->Set(Every, ECVF_SetByCode);
						UE_LOG(LogTheater, Display, TEXT("Speed: %s set to %.0f (tc.Speed.TidyAside)"), EveryName, Between->GetFloat());
					}
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Speed: tc.Speed.TidyAside found no console variable called %s"), EveryName);
				}
			}
		}
	}

	bool HighMap()
	{
		return CVarHighMap.GetValueOnGameThread() > 0;
	}

	void TrimHighMap(double Height, bool bScene, bool bLandBattle)
	{
		NoteSceneForTidy(bScene); // (tc.Speed.TidyBattle: the one place the player's tick says every frame whether a battle's scene has the picture)
		if (bLandBattle)
		{
			return; // (the battle sets the same settings for itself and puts them back as it found them, laid or not)
		}
		const int32 Asked = CVarHighMap.GetValueOnGameThread();
		for (FHighTrim& Trim : HighTrims)
		{
			const bool bWant = Asked >= Trim.From && !bScene && Height > (Trim.bLaid ? Trim.Above - 1500.0 : Trim.Above);
			if (bWant == Trim.bLaid)
			{
				continue;
			}
			IConsoleVariable* const Variable = IConsoleManager::Get().FindConsoleVariable(Trim.Name);
			if (!Variable)
			{
				continue;
			}
			const uint32 Rank = static_cast<uint32>(Variable->GetFlags()) & static_cast<uint32>(ECVF_SetByMask);
			if (bWant)
			{
				if (Rank > static_cast<uint32>(ECVF_SetByCode))
				{
					continue; // (set by hand or by -TheaterSet: it stands)
				}
				// (at the rank it has, so that nothing is held against its quality group: as tc.Speed.LeanLand lays its own)
				Trim.Was = Variable->GetString();
				Trim.By = static_cast<EConsoleVariableFlags>(FMath::Max(Rank, static_cast<uint32>(ECVF_SetByScalability)));
				Variable->Set(Trim.Trimmed, Trim.By);
				Trim.Reads = Variable->GetString();
			}
			else if (Rank <= static_cast<uint32>(ECVF_SetByCode) && Variable->GetString() == Trim.Reads)
			{
				Variable->Set(*Trim.Was, static_cast<EConsoleVariableFlags>(FMath::Max(Rank, static_cast<uint32>(Trim.By))));
			}
			Trim.bLaid = bWant;
			UE_LOG(LogTheater, Display, TEXT("Speed: the eye %.0f over the table: %s %s (tc.Speed.HighMap)"), Height, Trim.Name, *Variable->GetString());
		}
	}

	/** tc.Speed.LeanLand: the log owes a line on what the settings now kept stand at, two seconds from now (SayLeanLand). */
	static void OweLeanSay(bool bLaid)
	{
		LeanSayNames.Reset();
		for (const FLeanKept& Kept : LeanKept)
		{
			LeanSayNames.Add(Kept.Name);
		}
		bLeanSayLaid = bLaid;
		LeanSayAt = LeanSayNames.Num() > 0 ? FPlatformTime::Seconds() + 2.0 : 0.0;
	}

	/**
	 * tc.Speed.LeanLand: a land battle's lighter frame. (The speed hunter's finding 1, 27 November, as the speed guardian's
	 * audit left it: a frame must cost the chip about 15.5 ms or less, flat out on a cool Mac, to hold 45 frames a second
	 * on a hot one; Prokhorovka's costs about 14 and Normandy's 18 to 19.7.) Laid by the battle after everything of its
	 * own is set (its light: the shadows' quality group at 3; its picture's size), and lifted as it ends before the
	 * battle puts its own trims back, so that the group's change back to the map's finds every setting at the group's
	 * rank. A setting is laid at the rank it already has, never a higher: Unreal ignores a lower rank's set after a
	 * higher one's, and a setting of the shadows' group laid by code would keep the battle's value on the map, and the
	 * map's at sea, for the rest of the evening. bBattleLight false: the battle keeps the map's light
	 * (-TheaterLandMapLight) and nothing is laid over it.
	 */
	void LayLeanLand(bool bBattleLight)
	{
		LiftLeanLand(); // (never two laid: a battle begun before the last one's end was seen)
		bSizeLandBattle = true; // (tc.Speed.Size: a land battle is on from here to its lift, whichever of this file's switches are on)
		if (CVarLeanLand.GetValueOnGameThread() == 0)
		{
			return;
		}
		if (!bBattleLight)
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: the land battle's lighter frame not laid: the battle keeps the map's light, -TheaterLandMapLight (tc.Speed.LeanLand)"));
			return;
		}
		TArray<FString> Each;
		CVarLeanLandSet.GetValueOnGameThread().ParseIntoArray(Each, TEXT(";"), true);
		// (each quality group's level as it stands now, for the lift: see LeanGroupLaidAgain)
		LeanGroups.Reset();
		IConsoleManager::Get().ForEachConsoleObjectThatStartsWith(FConsoleObjectVisitor::CreateLambda(
			[](const TCHAR* GroupName, IConsoleObject* Object)
			{
				if (const IConsoleVariable* Group = Object ? Object->AsVariable() : nullptr)
				{
					LeanGroups.Add(FString(GroupName), Group->GetString());
				}
			}), TEXT("sg."));
		FString Laid;
		for (const FString& One : Each)
		{
			FString Name, Value;
			if (!One.Split(TEXT(":"), &Name, &Value))
			{
				continue;
			}
			Name.TrimStartAndEndInline();
			Value.TrimStartAndEndInline();
			IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name);
			if (!Variable)
			{
				UE_LOG(LogTheater, Warning, TEXT("Speed: tc.Speed.LeanLandSet names no console variable called %s"), *Name);
				continue;
			}
			const uint32 RankNow = static_cast<uint32>(Variable->GetFlags()) & static_cast<uint32>(ECVF_SetByMask);
			if (RankNow > static_cast<uint32>(ECVF_SetByCode))
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: %s left at %s, set by hand or by -TheaterSet (tc.Speed.LeanLand)"), *Name, *Variable->GetString());
				continue;
			}
			FLeanKept Kept;
			Kept.Name = Name;
			Kept.Was = Variable->GetString();
			Kept.By = static_cast<EConsoleVariableFlags>(FMath::Max(RankNow, static_cast<uint32>(ECVF_SetByScalability)));
			Variable->Set(*Value, Kept.By);
			Kept.Laid = Variable->GetString(); // (as it reads once laid: the lift puts back only a setting that still reads so)
			Laid += FString::Printf(TEXT("%s%s %s (was %s)"), Laid.IsEmpty() ? TEXT("") : TEXT(", "), *Name, *Kept.Laid, *Kept.Was);
			if (Kept.Laid != Kept.Was)
			{
				LeanKept.Add(MoveTemp(Kept)); // (one that reads as it did is not this file's to put back)
			}
		}
		UE_LOG(LogTheater, Display, TEXT("Speed: the land battle's lighter frame laid: %s (tc.Speed.LeanLand)"), Laid.IsEmpty() ? TEXT("nothing") : *Laid);
		OweLeanSay(true);
	}

	/**
	 * tc.Speed.LeanLand: true where a quality group (sg.*) has changed its level since the lay and, at the level it has
	 * now, names this setting in the scalability file: the group has laid the setting again, though it may read the same
	 * as this file laid it (the group's value at that level and the lean one the same number). Such a setting is the
	 * group's now and is not put back. Nothing changes a group's level during a battle but a hand at the console.
	 */
	static bool LeanGroupLaidAgain(const FString& Name)
	{
		for (const TPair<FString, FString>& Group : LeanGroups)
		{
			const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Group.Key);
			FString Names;
			if (Variable && Variable->GetString() != Group.Value && GConfig
				&& GConfig->GetString(*FString::Printf(TEXT("%s@%s"), *Group.Key.RightChop(3), *Variable->GetString()), *Name, Names, GScalabilityIni))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * tc.Speed.LeanLand: each setting laid goes back to how it stood, at the rank it was laid at, if it still reads as
	 * this file laid it. One that reads otherwise was changed since by something else (its quality group laid again, a
	 * hand at the console): its value is that change's, and what stood before the battle is stale; it is left and named.
	 * So is one that reads the same but whose quality group has changed its level since and names it at the new level
	 * (LeanGroupLaidAgain: the group's value there and the lean one the same number).
	 * One that still reads as laid but has since been given a higher rank at or below code's is put back at that rank,
	 * which it holds already (a set at the rank it was laid at would be ignored without a word); above code's, a hand
	 * set it, and it is left. What is read back is what the line counts.
	 */
	void LiftLeanLand()
	{
		bSizeLandBattle = false; // (tc.Speed.Size: the battle is over, and its next frame puts the picture back at its own size)
		int32 Back = 0;
		FString Left;
		for (int32 Index = LeanKept.Num() - 1; Index >= 0; --Index)
		{
			const FLeanKept& Kept = LeanKept[Index];
			IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Kept.Name);
			if (!Variable)
			{
				Left += FString::Printf(TEXT("%s%s gone"), Left.IsEmpty() ? TEXT("") : TEXT(", "), *Kept.Name);
				continue;
			}
			const uint32 RankNow = static_cast<uint32>(Variable->GetFlags()) & static_cast<uint32>(ECVF_SetByMask);
			const bool bAsLaid = Variable->GetString() == Kept.Laid;
			const bool bGroupAgain = bAsLaid && RankNow == static_cast<uint32>(ECVF_SetByScalability) && LeanGroupLaidAgain(Kept.Name);
			if (bAsLaid && !bGroupAgain && RankNow <= static_cast<uint32>(ECVF_SetByCode))
			{
				Variable->Set(*Kept.Was, static_cast<EConsoleVariableFlags>(FMath::Max(RankNow, static_cast<uint32>(Kept.By))));
				if (Variable->GetString() == Kept.Was)
				{
					++Back;
					continue;
				}
			}
			Left += FString::Printf(TEXT("%s%s left at %s (%s)"), Left.IsEmpty() ? TEXT("") : TEXT(", "), *Kept.Name, *Variable->GetString(),
				!bAsLaid ? TEXT("changed since it was laid") : bGroupAgain ? TEXT("its quality group laid again since")
				: RankNow > static_cast<uint32>(ECVF_SetByCode) ? TEXT("set by hand since") : TEXT("the set was not taken"));
		}
		if (LeanKept.Num() > 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: the land battle's lighter frame lifted, %d of %d settings as they stood%s%s (tc.Speed.LeanLand)"),
				Back, LeanKept.Num(), Left.IsEmpty() ? TEXT("") : TEXT("; "), *Left);
			OweLeanSay(false);
		}
		LeanKept.Reset();
		LeanGroups.Reset();
	}

	/**
	 * tc.Speed.LeanLand: what the settings stand at two seconds after a lay or a lift, for the log. (A quality group lays
	 * its own settings when its level changes, and the battle changes the shadows' level just before the lay and just
	 * after the lift. The line after a lay shows that the lay stood and was not laid over a frame later; the line after
	 * a lift shows the map's own values back, which the battle's trims put there after this file's lift.)
	 */
	static void SayLeanLand(double Now)
	{
		if (LeanSayAt <= 0.0 || Now < LeanSayAt)
		{
			return;
		}
		LeanSayAt = 0.0;
		FString Stand;
		for (const FString& Name : LeanSayNames)
		{
			const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name);
			Stand += FString::Printf(TEXT("%s%s %s"), Stand.IsEmpty() ? TEXT("") : TEXT(", "), *Name, Variable ? *Variable->GetString() : TEXT("gone"));
		}
		UE_LOG(LogTheater, Display, TEXT("Speed: the land battle's lighter frame, two seconds after it was %s: %s (tc.Speed.LeanLand)"),
			bLeanSayLaid ? TEXT("laid") : TEXT("lifted"), *Stand);
		LeanSayNames.Reset();
	}

	/** tc.Speed.Pace: the plain rest, the seconds of a lower heat before a step is lifted. */
	static double PaceRestPlain()
	{
		return static_cast<double>(FMath::Clamp(CVarPaceRest.GetValueOnGameThread(), 5.0f, 600.0f));
	}

	/**
	 * tc.Speed.Pace: the seconds of a lower heat before a step is lifted, now. Twice as long for each relapse (to eight
	 * times); and where lifted steps have fallen at once on trial, one after another, the tries are spaced: the plain
	 * rest after the first, twice it after the second, four times from the third, and no longer. What was learnt of a
	 * warm Mac is let go once the Mac has said nominal heat for a plain rest together (TickPace); the relapses of
	 * steps lifted on that very word are not, or a Mac that cools at 50 and warms again let go would swing for good.
	 */
	static double PaceRestNow()
	{
		const int32 Doubled = FMath::Max3(FMath::Clamp(PaceRelapses, 0, 3), FMath::Clamp(PaceCoolRelapses, 0, 3), FMath::Clamp(PaceFalls - 1, 0, 2));
		return PaceRestPlain() * static_cast<double>(1 << Doubled);
	}

	/** tc.Speed.Pace: the frames a second a step of the pace asks the game to hold itself to; 0 none. */
	static int32 PaceCapAt(int32 Level)
	{
		const int32 Asked = Level >= 2 ? CVarPaceHot.GetValueOnGameThread() : Level == 1 ? CVarPaceWarm.GetValueOnGameThread() : 0;
		return Asked <= 0 ? 0 : FMath::Clamp(Asked, 20, 240);
	}

	/**
	 * The cap wanted with the pace at a step: N frames a second, 0 none, -1 the screen's refresh; and whether it is the
	 * pace's. tc.Speed.FrameCap's own, unless the pace asks for fewer frames than it: the pace's cap where there is none,
	 * or under a higher one, or under the screen's refresh where it is below 60 (a pace of 60 or more would only take
	 * the refresh's place with a sleep). With the pace off or the Mac cool the pace asks for nothing and this is
	 * tc.Speed.FrameCap's as it was. One rule, for ApplyFrameCap and for the trial of a lifted step.
	 */
	static int32 CapWanted(int32 Level, bool& bPaced)
	{
		const int32 Asked = CVarFrameCap.GetValueOnGameThread();
		const int32 Want = Asked < 0 ? -1 : Asked == 0 ? 0 : FMath::Clamp(Asked, 20, 240);
		const int32 Paced = PaceCapAt(Level);
		bPaced = Paced > 0 && (Want == 0 || (Want < 0 && Paced < 60) || (Want > 0 && Paced < Want));
		return bPaced ? Paced : Want;
	}

	/** The switch's name, for the log. */
	static const TCHAR* CapName(ECapOf Of)
	{
		return Of == ECapOf::Pace ? TEXT("tc.Speed.Pace") : Of == ECapOf::Waste ? TEXT("tc.Speed.Waste") : TEXT("tc.Speed.FrameCap");
	}

	bool IsPlayersRun()
	{
		// (the words typed, not those release 2's ship list adds as the game starts)
		static const bool bPlayers = !FApp::IsUnattended() && !SlowedMacWords::IsTestRun(FCommandLine::GetOriginal());
		return bPlayers;
	}

	void NoteTable(bool bStartScreen, bool bUnderWay)
	{
		bTableStart = bStartScreen;
		bTableUnderWay = bUnderWay;
	}

	/** tc.Speed.Waste: the pictures a second worth drawing now; 0 where it asks for nothing. (See WastedPictures.h.) */
	static int32 WasteCapNow()
	{
		const int32 Asked = CVarWaste.GetValueOnGameThread();
		if (Asked <= 0 || (Asked == 1 && !IsPlayersRun()) || !FSlateApplication::IsInitialized())
		{
			Waste = FWastedPictures();
			bWasteFront = false;
			return 0;
		}
		const FSlateApplication& Slate = FSlateApplication::Get();
		const double Now = FPlatformTime::Seconds();
		const bool bFront = Slate.IsActive();
		if (bFront && !bWasteFront)
		{
			WasteFrontAt = Now; // (come forward by the Dock or Command and Tab: no key of ours, and a touch all the same)
		}
		bWasteFront = bFront;
		return Waste.Cap(Now, bFront, Now - FMath::Max(Slate.GetLastUserInteractionTime(), WasteFrontAt), bTableStart, bTableUnderWay);
	}

	/**
	 * tc.Speed.Size: one frame for the picture's size (see PictureSize.h, which has the arithmetic). The game sets
	 * r.ScreenPercentage itself when its window changes size; whatever is read that this file did not lay is taken for
	 * its new own size, and the share begins again at the whole of it.
	 */
	static void TickPictureSize(double Now)
	{
		static IConsoleVariable* const Drawn = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		if (!Drawn)
		{
			return;
		}
		const int32 Asked = CVarSize.GetValueOnGameThread();
		const float Stands = Drawn->GetFloat();
		const bool bOurs = SizeLaid > 0.0f && FMath::IsNearlyEqual(Stands, SizeLaid, 0.01f);
		// (where: a land battle, whose heaviest minutes it is for; the table too only where tc.Speed.SizeTable asks)
		const bool bHere = bSizeLandBattle || CVarSizeTable.GetValueOnGameThread() != 0;
		if (Asked <= 0 || (Asked == 1 && !IsPlayersRun()) || !bHere)
		{
			if (bOurs && PictureSize.Share < 1.0)
			{
				Drawn->Set(SizeOwn, ECVF_SetByCode);
				UE_LOG(LogTheater, Display, TEXT("Speed: the picture is drawn at its own size again, r.ScreenPercentage %.1f (%s)"), Drawn->GetFloat(),
					Asked > 0 && !bHere ? TEXT("tc.Speed.Size: the land battle is over") : TEXT("tc.Speed.Size 0"));
			}
			SizeOwn = SizeLaid = 0.0f;
			SizeFrameLast = 0.0;
			PictureSize.Rest();
			return;
		}
		if (!bOurs)
		{
			SizeOwn = SizeLaid = Stands;
			PictureSize.Rest();
		}
		const double Took = SizeFrameLast > 0.0 ? Now - SizeFrameLast : 0.0;
		SizeFrameLast = Now;
		if (SizeOwn <= 0.0f)
		{
			return; // (0: Unreal's own choice of size, which this does not know)
		}
		static const IConsoleVariable* const MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
		const double Cap = MaxFPS ? static_cast<double>(MaxFPS->GetFloat()) : 0.0;
		PictureSize.Aim = static_cast<double>(FMath::Clamp(CVarSizeAim.GetValueOnGameThread(), 30.0f, 60.0f));
		PictureSize.Least = static_cast<double>(FMath::Clamp(CVarSizeLeast.GetValueOnGameThread(), 0.7f, 1.0f));
		// (a fair frame: the window in front, the cap's wait kept to within 2 ms as the pace has it, and not one of the
		// thirty a second of a game nobody has touched, which say nothing of what the chip can keep up)
		const bool bInFront = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
		const bool bFair = bInFront && !(CapOf == ECapOf::Waste && CapInForce < 60) && !(FApp::GetIdleTime() > 0.0 && FApp::GetIdleTimeOvershoot() >= 0.002);
		const double ChipMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		const double ShareWas = PictureSize.Share;
		const FPictureSize::EStep Step = PictureSize.Frame(Now, Took, ChipMs, Cap, bFair);
		if (Step == FPictureSize::EStep::None)
		{
			return;
		}
		Drawn->Set(SizeOwn * static_cast<float>(PictureSize.Share), ECVF_SetByCode);
		SizeLaid = SizeOwn * static_cast<float>(PictureSize.Share);
		const bool bTaken = FMath::IsNearlyEqual(Drawn->GetFloat(), SizeLaid, 0.01f);
		UE_LOG(LogTheater, Display, TEXT("Speed: the picture is drawn at %.0f hundredths of its own size, was %.0f (%s; the chip %.1f ms, %.0f frames a second asked): r.ScreenPercentage %.1f%s (tc.Speed.Size)"),
			PictureSize.Share * 100.0, ShareWas * 100.0,
			Step == FPictureSize::EStep::Down ? TEXT("two seconds fell short") : Step == FPictureSize::EStep::Up ? TEXT("a step up, on trial") : TEXT("the step up taken back"),
			ChipMs, PictureSize.Asked(Cap), Drawn->GetFloat(), bTaken ? TEXT("") : TEXT(", set by hand or by -TheaterSet"));
	}

	/** tc.Speed.Pace: no lifted step is on trial. */
	static void EndPaceTrial()
	{
		PaceTrialFrom = PaceTrialLast = PaceTrialSeconds = PaceTrialLowest = PaceTrialOut = PaceTrialStretchOut = 0.0;
		PaceTrialFrames = PaceTrialAsks = PaceTrialBlocks = 0;
	}

	/**
	 * tc.Speed.Pace: what a trial's line says of the hitches it left out: those on trial beside those of the same span
	 * before the lift. (The speed guardian, 28 November: a lift can bring hitches of its own, new ground streamed in
	 * at more frames a second, and the tenth rule would not see eight of 60 ms in five seconds. A player feels a
	 * hitch more than a slow average. Told, and marked where the lift has twice as many and two more; the step is
	 * not taken back for it until the Mac's S2 has shown how far two spans of one battle differ by themselves. The
	 * frames over 33 ms beside them are the count the guardian's reads make, over the same spans.)
	 */
	static FString PaceHitchesSaid(double Now)
	{
		const double Lift = PaceTrialFrom - 3.0;
		const double Span = FMath::Max(Now - PaceTrialFrom, 0.0);
		const double SeenFrom = FMath::Max3(Lift - Span, PaceHitches.Since, PaceOver33.Since);
		const double SpanBefore = FMath::Max(Lift - SeenFrom, 0.0);
		const int32 OnTrial = PaceHitches.In(PaceTrialFrom, Now);
		const int32 Before = PaceHitches.In(SeenFrom, Lift);
		const bool bSameSpan = SpanBefore >= Span - 1.0;
		return FString::Printf(TEXT("; hitches left out: %d in %.0f s on trial, %d in the %.0f s before the lift%s; frames over 33 ms: %d on trial, %d before"), OnTrial, Span, Before, SpanBefore,
			bSameSpan && OnTrial >= 2 * Before && OnTrial >= Before + 2 ? TEXT(", twice as many and two more: the lift may bring hitches of its own") : TEXT(""),
			PaceOver33.In(PaceTrialFrom, Now), PaceOver33.In(SeenFrom, Lift));
	}

	/**
	 * tc.Speed.Pace: the step the Mac's heat asks for, read once a second. (The speed hunter's finding 1, 27 November, as
	 * the speed guardian's audit of 28 November left it: in all seven of Prokhorovka's legs in the Mac's P56 the chip's
	 * time for a frame passed 19 ms 30 to 35 s after the Mac first said heavy heat, and a frame on the settled hot chip
	 * takes 1.37 to 1.46 times the cool one. The first clash falls in the same seconds and is part of that fall. The
	 * game had kept the chip nine parts in ten busy from the first minute.) A step up is taken at once. A step down is
	 * taken one at a time, after the heat has been lower for the rest asked, and the rest is doubled each time the Mac
	 * warms again within two rests of a lift, so that the pace settles on what the Mac can keep up and does not swing.
	 *
	 * The Mac's word is coarse, and a lower word does not mean a cooler chip (the audit: moderate while the chip was
	 * still slowed, heavy for 100 s with no step; the guardian's P64b, 28 November: 17.0 ms at heat 1 against 17.4 at
	 * heat 2, and runs of heat 1 of 65 to 95 s three times in twenty minutes). So a lifted step is on trial
	 * (tc.Speed.PaceTrial, 150 s): the frames made under the lifted cap are counted in stretches of five seconds, the
	 * budget's own measure, and the first stretch under 95 in 100 of the cap takes the step back; a step that had held
	 * a stretch before it fell counts as a relapse, one that fell at once does not, but falls at once one after another
	 * are spaced (see where it is judged, and PaceRestNow). The trial lasts minutes and not seconds because the Mac
	 * answers more work in 25 to 110 s (P64: 13.7 to 18.8 ms within 45 s of heat 2): a lift can hold for a quarter of a
	 * minute and sag in the next. No further step is lifted while one is on trial. Only a lift that leaves the pace's
	 * own cap in force is tried (hot to warm): a cap of tc.Speed.FrameCap's, or none, is not the pace's to judge.
	 * Frames the system held are left out of the count (the window not in front, the cap's wait overrun), and
	 * hitches (three frames' time or more); a stretch with over a tenth of its seconds left out is not judged, and a trial with over a
	 * tenth of its seconds left out, or with no five seconds counted, ends unjudged, the lift standing. Nominal heat
	 * for a plain rest together lets the longer rests learnt of a warm Mac go: it is the Mac's real word for cool
	 * (the relapses of steps lifted on nominal itself are kept, and counted apart). The engine's idle time
	 * under a cap is no measure of room for this: it is the game thread's wait, and a chip with a millisecond to spare
	 * under the cap shows the same wait as one with ten. ApplyFrameCap puts the cap in force.
	 *
	 * (Called once a frame from the player's tick, which does not run while the engine is paused: the whole-look
	 * timing's held views. A gap of more than five seconds between reads is taken for such a pause or a long hitch: its
	 * unseen seconds are not counted as rest nor as nominal heat, a trial's stretch under way is begun again, and the
	 * seconds go with the trial's left out.)
	 */
	static void TickPace(double Now)
	{
		if (CVarPace.GetValueOnGameThread() == 0)
		{
			if (PaceLevel != 0)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the pace is let go (tc.Speed.Pace 0)"));
			}
			PaceLevel = 0;
			PaceHeat = -1;
			PaceRelapses = PaceCoolRelapses = PaceFalls = 0;
			bPaceLiftCool = false;
			PaceReadAt = PaceLowerSince = PaceLiftedAt = PaceTryBegan = PaceNominalSince = 0.0;
			PaceTryWas = -1;
			PaceHitches.Begin(0.0);
			PaceOver33.Begin(0.0);
			PaceFrameLast = 0.0;
			EndPaceTrial();
			return;
		}
		// (A hitch: a frame of three frames' time or more, 60 ms where 50 a second are asked, with the game's window in
		// front. Five seconds or more is a pause, not a hitch. Kept whether or not a step is on trial, so that a trial
		// can set its own beside those before its lift.)
		const bool bInFront = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
		const double Hitch = 3.0 / static_cast<double>(FMath::Max(PaceTrialAsks > 0 ? PaceTrialAsks : PaceCapAt(1), 20));
		{
			const double FrameTook = PaceFrameLast > 0.0 ? Now - PaceFrameLast : 0.0;
			if (PaceFrameLast <= 0.0)
			{
				PaceHitches.Begin(Now);
				PaceOver33.Begin(Now);
				PaceOver33.Most = 16384; // (a chip sagged under 30 a second makes every frame one: nine minutes of them)
			}
			PaceFrameLast = Now;
			if (FrameTook < 5.0 && bInFront)
			{
				if (FrameTook >= Hitch)
				{
					PaceHitches.Add(Now);
				}
				if (FrameTook > 0.0334)
				{
					PaceOver33.Add(Now);
				}
			}
		}
		if (PaceTrialFrom > 0.0 && Now >= PaceTrialFrom)
		{
			const double Took = PaceTrialLast > 0.0 ? Now - PaceTrialLast : 0.0;
			PaceTrialLast = Now;
			// (A frame the system held is no word on the chip. A game under a cap sleeps between frames, and macOS
			// stretches the sleeps when the screen is dark or the window hidden: capture 4's run Q, 21 to 26 frames a
			// second at nominal heat. The engine's wait before this frame and its overrun are the same NoteFrame reads
			// for the held-frames line. 2 ms: the engine's own wait lands well inside that on a lit screen; the line's
			// "waits overran by" on a capped run is the check of it.)
			// (Nor is a hitch: a frame of three frames' time or more, 60 ms where 50 a second are asked. A chip slowed by
			// its heat makes every frame longer, 22 to 27 ms for 20, and those are counted; a lone long frame is a load,
			// the engine's clear-out, the step player's look, and comes at any cap. Counted, two frames of 180 ms in
			// five seconds read as 46 a second and took back a step that had held: the Mac's own click run, C3.)
			const double Overran = FApp::GetIdleTime() > 0.0 ? FMath::Max(FApp::GetIdleTimeOvershoot(), 0.0) : 0.0;
			if (Took > 0.0 && Took < Hitch && bInFront && Overran < 0.002)
			{
				PaceTrialSeconds += Took;
				++PaceTrialFrames;
			}
			else
			{
				PaceTrialOut += Took; // (in full: a pause's unseen seconds are no part of what the trial saw)
				PaceTrialStretchOut += Took;
			}
		}
		if (PaceReadAt > 0.0 && Now - PaceReadAt < 1.0)
		{
			return;
		}
		static const TCHAR* const Steps[] = { TEXT("none"), TEXT("the warm pace"), TEXT("the hot pace") };
		if (PaceReadAt > 0.0 && Now - PaceReadAt > 5.0)
		{
			PaceLowerSince = PaceNominalSince = 0.0;
			PaceTrialOut += PaceTrialSeconds; // (the stretch begun again: what it had counted is not judged)
			PaceTrialLast = PaceTrialSeconds = PaceTrialStretchOut = 0.0;
			PaceTrialFrames = 0;
		}
		PaceReadAt = Now;
		const int32 Told = CVarPaceTry.GetValueOnGameThread();
		int32 Tried = Told;
		bool bTryOver = false; // (tc.Speed.PaceTryFor's seconds are up: the heat told is nominal, not tc.Speed.PaceTry's)
		if (Tried < 0)
		{
			PaceTryBegan = 0.0;
		}
		else
		{
			if (PaceTryBegan <= 0.0 || Told != PaceTryWas)
			{
				PaceTryBegan = Now; // (a first heat told, or another one: its seconds begin)
			}
			const double TryFor = static_cast<double>(CVarPaceTryFor.GetValueOnGameThread());
			if (TryFor > 0.0 && Now - PaceTryBegan >= TryFor)
			{
				Tried = 0; // (the told heat's seconds are up: nominal from here, for the rest, the lift and its trial)
				bTryOver = true;
			}
		}
		PaceTryWas = Told;
		PaceHeat = Tried >= 0 ? Tried : ReadHeat();
		const int32 Want = FMath::Clamp(PaceHeat, 0, 2); // (not told: none)
		const int32 Was = PaceLevel;
		if (Want > 0)
		{
			PaceNominalSince = 0.0;
		}
		else if (PaceNominalSince == 0.0)
		{
			PaceNominalSince = Now;
		}
		else if (PaceNominalSince > 0.0 && Now - PaceNominalSince >= PaceRestPlain())
		{
			// (Nominal for a plain rest together is the Mac's real word for cool, where a lower word of the warm ones
			// is not (the speed guardian, 28 November). What the pace had learnt of relapses and falls was learnt of a
			// warm Mac and is let go, once for each spell of nominal: the game is not held at 45 on a cool Mac long
			// after the battle, and the next battle begins with the plain rest. Not let go: the relapses of steps
			// lifted on nominal itself. A Mac that cools to nominal at 50 and warms again 40 s after it is let go
			// would otherwise swing every two minutes for the whole sitting, and those rests are what stops it.)
			const double RestWas = PaceRestNow();
			const int32 Relapses = PaceRelapses, Falls = PaceFalls;
			PaceRelapses = PaceFalls = 0;
			if (PaceRestNow() < RestWas)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the pace: the Mac has said nominal heat for %.0f s: the longer rest learnt of a warm Mac is let go (%d relapses, %d falls at once), a step is lifted after %.0f s of lower heat, was %.0f (tc.Speed.Pace)"),
					Now - PaceNominalSince, Relapses, Falls, PaceRestNow(), RestWas);
			}
			PaceNominalSince = -1.0;
		}
		FString Found; // (what a trial found, where it takes the step back)
		FString Trial; // (the trial a lift begins)
		const double TrialFor = static_cast<double>(FMath::Clamp(CVarPaceTrial.GetValueOnGameThread(), 15.0f, 600.0f));
		const double Stretch = 5.0; // (the budget's own measure: the lowest five seconds)
		if (PaceTrialFrom > 0.0 && CVarPaceTrial.GetValueOnGameThread() <= 0.0f)
		{
			EndPaceTrial(); // (trials switched off while one was open: it ends unjudged, and the lift stands)
		}
		if (PaceTrialFrom > 0.0 && Now >= PaceTrialFrom && Want <= PaceLevel)
		{
			const int32 Asks = PaceTrialAsks;
			const double Since = Now - (PaceTrialFrom - 3.0); // (seconds since the lift)
			const IConsoleVariable* MaxNow = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
			if (!bCapSetMax || CapInForce != Asks || !MaxNow || !FMath::IsNearlyEqual(MaxNow->GetFloat(), static_cast<float>(Asks), 0.5f))
			{
				// (the lifted cap was not taken, t.MaxFPS set by hand or at or under it already, or it has changed since,
				// by the switches or by a hand at the console, which this file's own marks do not see: the frames
				// counted are another cap's and say nothing of this step)
				UE_LOG(LogTheater, Display, TEXT("Speed: the pace: the lifted step's trial not judged, its %d frames a second not a cap the game put in force (tc.Speed.Pace)"), Asks);
				EndPaceTrial();
			}
			else
			{
				// (The frames left out are the ones the player saw late. Where they are more than a tenth of a trial the
				// trial ends unjudged, and where they are more than a tenth of a stretch the stretch is not judged: a
				// lifted step is not to pass on a hand-picked remainder, at a cap the player did not get, nor to fall
				// on one. The speed guardian, 28 November.)
				double Rate = 0.0;
				bool bFell = false;
				if (PaceTrialSeconds >= Stretch)
				{
					if (PaceTrialStretchOut <= 0.1 * (PaceTrialSeconds + PaceTrialStretchOut))
					{
						Rate = static_cast<double>(PaceTrialFrames) / PaceTrialSeconds;
						PaceTrialLowest = PaceTrialBlocks == 0 ? Rate : FMath::Min(PaceTrialLowest, Rate);
						++PaceTrialBlocks;
						bFell = Rate < 0.95 * static_cast<double>(Asks);
					}
					else
					{
						PaceTrialOut += PaceTrialSeconds; // (not judged: its seconds go with the ones left out)
					}
					PaceTrialSeconds = PaceTrialStretchOut = 0.0;
					PaceTrialFrames = 0;
				}
				if (bFell)
				{
					// (A step that held a stretch and then fell is the Mac answering the lift with heat: a relapse, and
					// the rest is doubled, so that the pace does not swing. One that fell in its first stretch never had
					// the room, the chip still slowed or the scene too heavy for it on any chip: it is taken back and
					// is no relapse, so that the pace lets go soon after the scene lightens and not eight minutes
					// after. But the Mac's word can flip between moderate and heavy for twenty minutes over a chip that
					// stays slowed (P64b), and a try a minute for a whole sitting is eight seconds of uneven pace a
					// minute where evenness is the point: falls at once, one after another, are spaced, the plain rest,
					// then twice, then four times it and no longer. See PaceRestNow.)
					const bool bHeldFirst = PaceTrialBlocks >= 2;
					Found = FString::Printf(TEXT("the lifted step made %.1f frames a second in five seconds, %.0f s after it was lifted, where %d were asked, and is taken back%s%s; "),
						Rate, Since, Asks, bHeldFirst ? TEXT(", a relapse: it had held at first") : TEXT(""), *PaceHitchesSaid(Now));
					EndPaceTrial();
					PaceLevel = FMath::Min(PaceLevel + 1, 2);
					if (bHeldFirst)
					{
						int32& Relapses = bPaceLiftCool ? PaceCoolRelapses : PaceRelapses;
						Relapses = FMath::Min(Relapses + 1, 3);
					}
					PaceFalls = bHeldFirst ? 0 : FMath::Min(PaceFalls + 1, 3);
					PaceLiftedAt = 0.0; // (this lift is weighed)
					PaceLowerSince = 0.0; // (the rest begins again below)
				}
				else if (PaceTrialOut > 0.1 * TrialFor)
				{
					UE_LOG(LogTheater, Display, TEXT("Speed: the pace: the lifted step's trial not judged, %.0f s of frames left out in %.0f s, over a tenth of its %.0f s (a hitch of three frames' time or more, the window not in front, or the wait for the cap overrun): the lift stands%s (tc.Speed.Pace)"),
						PaceTrialOut, Since, TrialFor, *PaceHitchesSaid(Now));
					EndPaceTrial();
				}
				else if (Now - PaceTrialFrom >= TrialFor)
				{
					if (PaceTrialBlocks > 0)
					{
						UE_LOG(LogTheater, Display, TEXT("Speed: the pace: %s holds, its lowest five seconds %.1f frames a second of %d stretches in %.0f s where %d were asked, %.0f s of frames left out%s (tc.Speed.Pace)"),
							Steps[PaceLevel], PaceTrialLowest, PaceTrialBlocks, Since, Asks, PaceTrialOut, *PaceHitchesSaid(Now));
						PaceFalls = 0;
					}
					else
					{
						UE_LOG(LogTheater, Display, TEXT("Speed: the pace: the lifted step's trial not judged, no five seconds of frames counted in %.0f s, %.0f s left out (a hitch of three frames' time or more, the window not in front, or the wait for the cap overrun): the lift stands%s (tc.Speed.Pace)"), Since, PaceTrialOut, *PaceHitchesSaid(Now));
					}
					EndPaceTrial();
				}
			}
		}
		if (Want > PaceLevel)
		{
			if (PaceLiftedAt > 0.0)
			{
				// (one lift is weighed once: a relapse if the Mac warms again within two rests of it, or while the step is
				// still on trial, which at the plain rest runs half a minute longer than two rests; held if later)
				const bool bRelapse = PaceTrialFrom > 0.0 || Now - PaceLiftedAt < 2.0 * PaceRestNow();
				int32& Relapses = bPaceLiftCool ? PaceCoolRelapses : PaceRelapses; // (counted with the word the step was lifted on)
				Relapses = bRelapse ? FMath::Min(Relapses + 1, 3) : FMath::Max(Relapses - 1, 0);
				PaceLiftedAt = 0.0;
			}
			PaceLevel = Want;
			PaceLowerSince = 0.0;
			EndPaceTrial();
		}
		else if (Want < PaceLevel)
		{
			if (PaceLowerSince <= 0.0)
			{
				PaceLowerSince = Now;
			}
			else if (Now - PaceLowerSince >= PaceRestNow() && PaceTrialFrom <= 0.0) // (and no step on trial: one at a time)
			{
				bool bPacedBefore = false, bPacedAfter = false;
				const int32 Before = CapWanted(PaceLevel, bPacedBefore);
				--PaceLevel;
				const int32 After = CapWanted(PaceLevel, bPacedAfter);
				PaceLiftedAt = Now;
				bPaceLiftCool = Want <= 0;
				PaceLowerSince = Want < PaceLevel ? Now : 0.0;
				// (On trial only where the cap the lift leaves is the pace's own: hot to warm. A lift that hands the cap
				// back to tc.Speed.FrameCap, or to none, is not tried against a number the game may never have made
				// on a cool chip: Normandy makes 51 to 55 a second flat out and cool, under tc.Speed.FrameCap 60.)
				if (CVarPaceTrial.GetValueOnGameThread() > 0.0f && bPacedAfter && Before > 0 && After > Before)
				{
					PaceTrialFrom = Now + 3.0;
					PaceTrialAsks = After;
					Trial = FString::Printf(TEXT("; the lifted step is on trial for %.0f s, no further step lifted meanwhile: taken back if one of their stretches of five seconds makes under %.1f frames a second"), TrialFor, 0.95 * static_cast<double>(After));
				}
			}
		}
		else
		{
			PaceLowerSince = 0.0;
		}
		if (PaceLevel != Was)
		{
			const int32 Cap = PaceCapAt(PaceLevel);
			const FString Asks = Cap > 0 ? FString::Printf(TEXT("the pace asks for no more than %d frames a second"), Cap) : FString(TEXT("the pace asks for nothing, the frames as tc.Speed.FrameCap has them"));
			const FString HeatSaid = PaceHeat < 0 ? FString(TEXT("heat not told")) : FString::Printf(TEXT("heat %d of 4"), PaceHeat);
			const double Rest = PaceRestNow();
			const double RestCool = PaceRestPlain() * static_cast<double>(1 << FMath::Clamp(PaceCoolRelapses, 0, 3)); // (what nominal heat leaves of it)
			const FString Cool = Rest > RestCool ? FString::Printf(TEXT(", %.0f s once the Mac has said nominal for %.0f s"), RestCool, PaceRestPlain()) : FString();
			UE_LOG(LogTheater, Display, TEXT("Speed: the pace: %s, was %s (%s%s): %s%s; a step is lifted after %.0f s of lower heat%s%s (tc.Speed.Pace)"),
				Steps[PaceLevel], Steps[Was], *HeatSaid, bTryOver ? TEXT(", told once tc.Speed.PaceTryFor's seconds were up") : Tried >= 0 ? TEXT(", told by tc.Speed.PaceTry") : TEXT(""), *Found, *Asks, Rest, *Cool, *Trial);
		}
	}

	/**
	 * tc.Speed.FrameCap: puts the cap asked for in force when the switch changes, and takes it off again. With the switch
	 * at 0 from the start nothing is touched. (Capture 4, 19 November: nothing in the game's code or settings limited its
	 * frames, and run Q's cap was asked for by -TheaterSet=t.MaxFPS=60. Set here by code, a value set by hand or by
	 * -TheaterSet outranks it and stays: what is read back says which.)
	 */
	static void ApplyFrameCap()
	{
		// (tc.Speed.Pace: its cap where it asks for fewer frames than tc.Speed.FrameCap does: see CapWanted. And
		// tc.Speed.Waste's where it asks for fewer than both.)
		bool bPaced = false;
		int32 Want = CapWanted(PaceLevel, bPaced);
		ECapOf Of = bPaced ? ECapOf::Pace : ECapOf::FrameCap;
		const int32 Wasted = WasteCapNow();
		if (Wasted > 0 && (Want == 0 || (Want < 0 && Wasted < 60) || (Want > 0 && Wasted < Want)))
		{
			Want = Wasted;
			Of = ECapOf::Waste;
		}
		if (Want == CapInForce)
		{
			CapOf = Of; // (the same cap, and whose it is now: the pace's 45 under a tc.Speed.FrameCap since set to 45, or the other way)
			return;
		}
		const TCHAR* const Why = CapName(Of);
		const TCHAR* const WhyWas = CapName(CapOf); // (whose cap is put back)
		CapOf = Of;
		static const TCHAR* const MaxName = TEXT("t.MaxFPS");
		static const TCHAR* const SyncName = TEXT("r.VSync");
		IConsoleVariable* MaxFPS = IConsoleManager::Get().FindConsoleVariable(MaxName);
		IConsoleVariable* Sync = IConsoleManager::Get().FindConsoleVariable(SyncName);
		// What was put in force before goes back to how it stood (a value set by hand since stays: it outranks code).
		if (bCapSetMax && MaxFPS)
		{
			MaxFPS->Set(CapMaxWas, ECVF_SetByCode);
			UE_LOG(LogTheater, Display, TEXT("Speed: %s put back to %.0f (%s)"), MaxName, MaxFPS->GetFloat(), WhyWas);
		}
		if (bCapSetSync && Sync)
		{
			Sync->Set(CapSyncWas, ECVF_SetByCode);
			UE_LOG(LogTheater, Display, TEXT("Speed: %s put back to %d (%s)"), SyncName, Sync->GetInt(), WhyWas);
		}
		bCapSetMax = bCapSetSync = false;
		CapInForce = Want;
		if (Want > 0)
		{
			if (!MaxFPS)
			{
				UE_LOG(LogTheater, Warning, TEXT("Speed: %s found no console variable called %s"), Why, MaxName);
				return;
			}
			CapMaxWas = MaxFPS->GetFloat(); // (read after this file's own earlier cap is put back: never a value it set)
			if (Of != ECapOf::FrameCap && CapMaxWas > 0.0f && CapMaxWas <= static_cast<float>(Want))
			{
				// (the pace, and tc.Speed.Waste, only ever ask for fewer frames: a limit already at or under their own, a
				// tester's or a player's, is not raised because the Mac is warming)
				UE_LOG(LogTheater, Display, TEXT("Speed: %s left at %.0f, at or under the %d asked already (%s)"), MaxName, CapMaxWas, Want, Why);
				return;
			}
			MaxFPS->Set(static_cast<float>(Want), ECVF_SetByCode);
			bCapSetMax = FMath::IsNearlyEqual(MaxFPS->GetFloat(), static_cast<float>(Want), 0.5f);
			UE_LOG(LogTheater, Display, TEXT("Speed: %s %s %.0f%s (%s)"), MaxName, bCapSetMax ? TEXT("set to") : TEXT("left at"), MaxFPS->GetFloat(),
				bCapSetMax ? TEXT("") : TEXT(", set by hand or by -TheaterSet"), Why);
		}
		else if (Want < 0)
		{
			if (!Sync)
			{
				UE_LOG(LogTheater, Warning, TEXT("Speed: %s found no console variable called %s"), Why, SyncName);
				return;
			}
			CapSyncWas = Sync->GetInt();
			Sync->Set(1, ECVF_SetByCode);
			bCapSetSync = Sync->GetInt() == 1;
			UE_LOG(LogTheater, Display, TEXT("Speed: %s %s %d%s (%s)"), SyncName, bCapSetSync ? TEXT("set to") : TEXT("left at"), Sync->GetInt(),
				bCapSetSync ? TEXT("") : TEXT(", set by hand or by -TheaterSet"), Why);
		}
	}

	bool LastWindow(double& Seconds, double& FramesASecond, double& WorstMs)
	{
		Seconds = LastWindowClock;
		FramesASecond = LastWindowRate;
		WorstMs = LastWindowWorstMs;
		return LastWindowClock > 0.0;
	}

	/**
	 * tc.Speed.ProbeHide and tc.Speed.ProbeNoShade: a measurement's tool, nothing of the game's. A timed run's turns
	 * (-TheaterLookTime) can leave out a whole show flag, which says what all shadows or all instanced meshes cost, not
	 * whose they are. These two take one kind of part out (the far vehicles' pieces, the felled trees, the standing
	 * ones), or its shadow alone, inside one fight: a kind is the start of a part's name as the census prints it. The
	 * world is walked twice a second while either is set, since a fight makes new parts (a tree felled, torn ground
	 * baked); a part is hidden by its hidden-in-game mark, which no land battle's own code lays or lifts on these
	 * kinds, so the game's own showing and hiding goes on untouched beneath it. Emptied or changed, every part still
	 * alive is put back: shown again, its shadow thrown again. (A kind whose shadow the game itself turns on and off
	 * as the eye moves, a man's, is put back to throwing one until the game's next word on it.)
	 */
	static void TickProbe(UWorld* World, double Now)
	{
		struct FProbed
		{
			TWeakObjectPtr<UPrimitiveComponent> Taken;
			bool bHid = false; // (hidden by the probe; else its shadow was taken)
		};
		static TArray<FProbed> ProbeTaken;
		static FString ProbeHideLaid, ProbeShadeLaid;
		static double ProbeNextWalk = 0.0;
		static int32 ProbeWalks = 0, ProbeLater = 0;
		const FString HideAsked = CVarProbeHide.GetValueOnGameThread();
		const FString ShadeAsked = CVarProbeNoShade.GetValueOnGameThread();
		if (HideAsked.IsEmpty() && ShadeAsked.IsEmpty() && ProbeHideLaid.IsEmpty() && ProbeShadeLaid.IsEmpty())
		{
			return; // (as it comes: nothing asked and nothing to put back)
		}
		if (HideAsked != ProbeHideLaid || ShadeAsked != ProbeShadeLaid)
		{
			int32 Back = 0;
			for (const FProbed& Each : ProbeTaken)
			{
				if (UPrimitiveComponent* Alive = Each.Taken.Get())
				{
					if (Each.bHid)
					{
						Alive->SetHiddenInGame(false);
					}
					else
					{
						Alive->SetCastShadow(true);
					}
					++Back;
				}
			}
			if (ProbeTaken.Num() > 0)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed probe: %d of %d parts put back as they were (%d of them taken after the first walk)"), Back, ProbeTaken.Num(), ProbeLater);
			}
			ProbeTaken.Reset();
			ProbeHideLaid = HideAsked;
			ProbeShadeLaid = ShadeAsked;
			ProbeNextWalk = 0.0;
			ProbeWalks = ProbeLater = 0;
		}
		if ((HideAsked.IsEmpty() && ShadeAsked.IsEmpty()) || !World || Now < ProbeNextWalk)
		{
			return;
		}
		ProbeNextWalk = Now + 0.5;
		TArray<FString> HideKinds, ShadeKinds;
		HideAsked.ParseIntoArray(HideKinds, TEXT("+"), true);
		ShadeAsked.ParseIntoArray(ShadeKinds, TEXT("+"), true);
		int32 Hid = 0, HidCopies = 0, Unshaded = 0, UnshadedCopies = 0;
		for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
		{
			UPrimitiveComponent* Part = *It;
			if (!Part || Part->GetWorld() != World || !Part->IsRegistered())
			{
				continue;
			}
			const bool bMayHide = HideKinds.Num() > 0 && !Part->bHiddenInGame;
			const bool bMayUnshade = ShadeKinds.Num() > 0 && Part->CastShadow != 0;
			if (!bMayHide && !bMayUnshade)
			{
				continue;
			}
			const FString PartKind = Part->GetFName().GetPlainNameString();
			const auto Named = [&PartKind](const TArray<FString>& Starts)
			{
				for (const FString& Start : Starts)
				{
					if (PartKind.StartsWith(Start, ESearchCase::CaseSensitive))
					{
						return true;
					}
				}
				return false;
			};
			const UInstancedStaticMeshComponent* Instanced = Cast<UInstancedStaticMeshComponent>(Part);
			const int32 CopiesHere = Instanced ? Instanced->GetInstanceCount() : 0;
			if (bMayHide && Named(HideKinds))
			{
				FProbed& One = ProbeTaken.AddDefaulted_GetRef();
				One.Taken = Part;
				One.bHid = true;
				Part->SetHiddenInGame(true);
				++Hid;
				HidCopies += CopiesHere;
			}
			else if (bMayUnshade && Named(ShadeKinds))
			{
				FProbed& One = ProbeTaken.AddDefaulted_GetRef();
				One.Taken = Part;
				Part->SetCastShadow(false);
				++Unshaded;
				UnshadedCopies += CopiesHere;
			}
		}
		if (ProbeWalks++ == 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Speed probe: tc.Speed.ProbeHide \"%s\" hid %d parts (%d copies); tc.Speed.ProbeNoShade \"%s\" took the shadow of %d parts (%d copies)"),
				*HideAsked, Hid, HidCopies, *ShadeAsked, Unshaded, UnshadedCopies);
		}
		else
		{
			ProbeLater += Hid + Unshaded;
		}
	}

	/**
	 * tc.Speed.ProbePaint: the third measuring tool, for a look that a paint's own arithmetic draws. Hiding a part
	 * (tc.Speed.ProbeHide) prices what is drawn; snow torn into mud, the fields' rows or a wet street are no parts: the
	 * ground's one paint works them out dot by dot, and asks one of its numbers whether to. So this turns that number,
	 * inside one fight, on every paint the game itself has told it (a paint that only has it from its parent is not this
	 * look's, and is left), and where the word says so only on one that has the look's own value (FieldHow.x:1@1.25: a
	 * field with no snow keeps its 0). The paints are walked twice a second while it is set, since a fight makes new ones (ground a
	 * shell dug); one the game tells its number anew meanwhile is laid again, and what the game said then is what it gets
	 * back. Emptied or changed, every paint still alive has its number back, unless the game has told it another since.
	 * What it cannot price: work the chip's program does whatever the number says (a compiler may do both sides of a
	 * small choice and pick); that is in every frame, with the look and without, and only two builds side by side show it.
	 */
	static void TickProbePaint(double Now)
	{
		struct FPainted
		{
			TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
			FName Number;
			FLinearColor Was = FLinearColor::Black;
			FLinearColor Laid = FLinearColor::Black;
		};
		static TArray<FPainted> PaintTaken;
		static FString PaintLaid;
		static std::vector<ProbePaint::Ask> PaintAsks;
		static double PaintNextWalk = 0.0;
		static int32 PaintWalks = 0, PaintLater = 0, PaintAgain = 0;
		const FString Asked = CVarProbePaint.GetValueOnGameThread();
		if (Asked.IsEmpty() && PaintLaid.IsEmpty())
		{
			return; // (as it comes: nothing asked and nothing to put back)
		}
		const auto ToldOf = [](UMaterialInstanceDynamic* Paint, const FName& Number) -> const FVectorParameterValue*
		{
			return Paint->VectorParameterValues.FindByPredicate([&Number](const FVectorParameterValue& Each)
			{
				return Each.ParameterInfo.Name == Number && Each.ParameterInfo.Association == EMaterialParameterAssociation::GlobalParameter;
			});
		};
		if (Asked != PaintLaid)
		{
			int32 Back = 0, Told = 0;
			for (const FPainted& Each : PaintTaken)
			{
				UMaterialInstanceDynamic* Alive = Each.Paint.Get();
				if (!Alive)
				{
					continue;
				}
				const FVectorParameterValue* Is = ToldOf(Alive, Each.Number);
				if (Is && Is->ParameterValue.Equals(Each.Laid, 1.e-6f))
				{
					Alive->SetVectorParameterValue(Each.Number, Each.Was);
					++Back;
				}
				else
				{
					++Told; // (the game has told it another since: that stands)
				}
			}
			if (PaintTaken.Num() > 0)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed probe: %d of %d paints have their numbers back as the game told them (%d laid after the first walk, %d laid again; %d the game told anew, left)"),
					Back, PaintTaken.Num(), PaintLater, PaintAgain, Told);
			}
			PaintTaken.Reset();
			PaintAsks.clear();
			PaintLaid = Asked;
			PaintNextWalk = 0.0;
			PaintWalks = PaintLater = PaintAgain = 0;
			if (!Asked.IsEmpty())
			{
				std::string Why;
				if (!ProbePaint::Read(std::string(TCHAR_TO_UTF8(*Asked)), PaintAsks, &Why))
				{
					UE_LOG(LogTheater, Warning, TEXT("Speed probe: tc.Speed.ProbePaint \"%s\" is not read (%s): nothing is laid"), *Asked, UTF8_TO_TCHAR(Why.c_str()));
				}
			}
		}
		if (PaintAsks.empty() || Now < PaintNextWalk)
		{
			return;
		}
		PaintNextWalk = Now + 0.5;
		const std::vector<std::string> Names = ProbePaint::Names(PaintAsks);
		int32 Laid = 0, Already = 0;
		FString Said;
		for (const std::string& Name : Names)
		{
			const FName Number(UTF8_TO_TCHAR(Name.c_str()));
			int32 Here = 0, So = 0;
			FLinearColor First = FLinearColor::Black, Made = FLinearColor::Black, Left = FLinearColor::Black;
			for (TObjectIterator<UMaterialInstanceDynamic> It; It; ++It)
			{
				UMaterialInstanceDynamic* Paint = *It;
				if (!IsValid(Paint) || Paint->HasAnyFlags(RF_ClassDefaultObject))
				{
					continue;
				}
				const FVectorParameterValue* Told = ToldOf(Paint, Number);
				if (!Told)
				{
					continue;
				}
				const FLinearColor Is = Told->ParameterValue;
				float Parts[4] = { Is.R, Is.G, Is.B, Is.A };
				const bool bChanges = ProbePaint::Lay(PaintAsks, Name, Parts);
				const FLinearColor Wanted(Parts[0], Parts[1], Parts[2], Parts[3]);
				FPainted* Mine = PaintTaken.FindByPredicate([Paint, &Number](const FPainted& Each) { return Each.Paint.Get() == Paint && Each.Number == Number; });
				if (Mine)
				{
					if (bChanges)
					{
						Mine->Was = Is; // (the game told it anew while the probe held it)
						Mine->Laid = Wanted;
						Paint->SetVectorParameterValue(Number, Wanted);
						++PaintAgain;
					}
					continue;
				}
				if (!bChanges)
				{
					if (So++ == 0)
					{
						Left = Is;
					}
					continue;
				}
				FPainted& One = PaintTaken.AddDefaulted_GetRef();
				One.Paint = Paint;
				One.Number = Number;
				One.Was = Is;
				One.Laid = Wanted;
				Paint->SetVectorParameterValue(Number, Wanted);
				if (Here++ == 0)
				{
					First = Is;
					Made = Wanted;
				}
			}
			Laid += Here;
			Already += So;
			if (PaintWalks == 0)
			{
				Said += Here > 0
					? FString::Printf(TEXT(" %s made (%.3f, %.3f, %.3f, %.3f) on %d paints, the first of which had (%.3f, %.3f, %.3f, %.3f), and %d more are left as they are;"),
						*Number.ToString(), Made.R, Made.G, Made.B, Made.A, Here, First.R, First.G, First.B, First.A, So)
					: So > 0
						? FString::Printf(TEXT(" %s changed on no paint (%d were told it and are left as they are, the first with (%.3f, %.3f, %.3f, %.3f): the look it asks for is not laid here);"),
							*Number.ToString(), So, Left.R, Left.G, Left.B, Left.A)
						: FString::Printf(TEXT(" %s changed on no paint (0 were told it and are left as they are: no paint here has such a number);"), *Number.ToString());
			}
		}
		if (PaintWalks++ == 0)
		{
			Said.RemoveFromEnd(TEXT(";"));
			UE_LOG(LogTheater, Display, TEXT("Speed probe: tc.Speed.ProbePaint \"%s\":%s"), *PaintLaid, *Said);
		}
		else
		{
			PaintLater += Laid;
		}
	}

	void NoteFrame(float DeltaSeconds, UWorld* World)
	{
		ApplyCommandLineSets(); // (in case no table was laid first: it is done once)
		TickPace(FPlatformTime::Seconds()); // (tc.Speed.Pace: the step the Mac's heat asks for, which the cap below puts in force)
		SayLeanLand(FPlatformTime::Seconds()); // (tc.Speed.LeanLand: the line owed two seconds after a lay or a lift)
		ApplyFrameCap(); // (after the command line's sets, so that -TheaterSet=tc.Speed.FrameCap=60 is in force from the first frame)
		TickPictureSize(FPlatformTime::Seconds()); // (tc.Speed.Size: after the cap, which says how many frames are asked)
		TickProbe(World, FPlatformTime::Seconds()); // (tc.Speed.ProbeHide, tc.Speed.ProbeNoShade: nothing unless a measurement sets one)
		TickProbePaint(FPlatformTime::Seconds()); // (tc.Speed.ProbePaint: nothing unless a measurement sets it)
		// (Speed: tc.Speed.TidyAside, the second half. The frame just ended by the machine's own clock, which the game's
		// speed and its pauses do not stretch; and when the engine last cleared out, whoever asked.)
		const double SeenNow = FPlatformTime::Seconds();
		const double FrameTook = FrameSeenAt > 0.0 ? SeenNow - FrameSeenAt : 0.0;
		FrameSeenAt = SeenNow;
		{
			static bool bTidyHooked = false;
			if (!bTidyHooked)
			{
				bTidyHooked = true;
				FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([]()
				{
					if (IsInGameThread())
					{
						TidiedAt = FPlatformTime::Seconds();
						TidyDoneAt = TidiedAt; // (tc.Speed.TidyBattle: done, not only asked)
						TidyLowMB = 0.0; // (the least is found afresh: what was cleared goes over the frames that follow)
						bTidyOwed = false;
					}
				});
			}
			TidyWhenHeavy(SeenNow);
		}
		// (a change of tc.Speed.StillMeshes or of tc.Speed.StillShade is seen at once: every still mesh's proxy is made
		// again, of the kind now asked for and saying of its shape what is now asked)
		{
			static int32 StillWas = -1;
			static int32 ShadeWas = -1;
			const int32 StillNow = CVarStillMeshes.GetValueOnGameThread();
			const int32 ShadeNow = CVarStillShade.GetValueOnGameThread() != 0 ? 1 : 0;
			if ((StillWas != -1 && StillNow != StillWas) || (ShadeWas != -1 && ShadeNow != ShadeWas))
			{
				UTheaterStillMesh::RemakeAll();
			}
			StillWas = StillNow;
			ShadeWas = ShadeNow;
		}
		static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterSpeedLog"));
		const bool bWas = bLogging;
		bLogging = bAsked || CVarSpeedLog.GetValueOnGameThread() != 0;
		TArray<FSlot>& Each = Slots();
		if (!bLogging || !bWas)
		{
			// (nothing is counted while the log is off, and a new five seconds begins when it comes on)
			for (FSlot& Slot : Each)
			{
				Slot = FSlot{ Slot.Name };
			}
			RulesTallies().Reset();
			WindowClock = WindowWorst = WindowGame = WindowDraw = WindowChip = WindowRHI = WindowSent = WindowSentTriangles = 0.0;
			WindowFrames = WindowSlow = WindowSlowBeside = 0;
			WindowIdle = WindowOverslept = 0.0;
			WindowInFront = 0;
			for (int32 Index = 0; Index < static_cast<int32>(EMade::Count); ++Index)
			{
				MadeNow[Index].store(0, std::memory_order_relaxed);
				MadeFrame[Index] = 0;
				MadeWindow[Index] = 0;
			}
			WindowModelling = WindowSlowModelling = 0;
			MachineWas = FMachineReading();
			ThreadsWas.Reset();
			TidyBehind(FrameTook); // (with no log there is no telling the step player's looks apart: a test's pause serves as well)
			return;
		}
		// (The second speed detective's, 18 November 2026. The engine clears out what is no longer used about once a
		// minute, in one go, and with the editor's program under the game that is every object the editor has: a frame
		// of 45 ms with no job of ours in it, twice in the builder's sweep of build 1634, 61 s apart. Timed as a job.)
		static bool bGarbageHooked = false;
		if (!bGarbageHooked)
		{
			bGarbageHooked = true;
			const int32 GarbageSlot = SlotFor(TEXT("EngineClearOut"));
			FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([]()
			{
				GarbageBegan = bLogging && IsInGameThread() ? FPlatformTime::Cycles64() : 0;
			});
			FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([GarbageSlot]()
			{
				if (GarbageBegan != 0 && IsInGameThread())
				{
					AddTime(GarbageSlot, FPlatformTime::Cycles64() - GarbageBegan);
				}
				GarbageBegan = 0;
			});
		}
		// What was made in the frame just ended.
		bool bAnyMade = false;
		for (int32 Index = 0; Index < static_cast<int32>(EMade::Count); ++Index)
		{
			MadeFrame[Index] = MadeNow[Index].exchange(0, std::memory_order_relaxed);
			MadeWindow[Index] += MadeFrame[Index];
			bAnyMade |= MadeFrame[Index] > 0;
		}
		TMap<FName, FIntPoint> KindsFrame; // (...and the still models among it, by kind)
		{
			FScopeLock Lock(&KindsGuard);
			KindsFrame = MoveTemp(KindsNow);
			KindsNow.Reset();
		}
		// (Slate's tick, its laying out and painting of every panel, is timed from its own start and end.)
		static bool bSlateHooked = false;
		if (!bSlateHooked && FSlateApplication::IsInitialized())
		{
			bSlateHooked = true;
			const int32 SlateSlot = SlotFor(TEXT("Slate"));
			FSlateApplication::Get().OnPreTick().AddLambda([](float)
			{
				SlateBegan = bLogging ? FPlatformTime::Cycles64() : 0;
			});
			FSlateApplication::Get().OnPostTick().AddLambda([SlateSlot](float)
			{
				if (SlateBegan != 0)
				{
					AddTime(SlateSlot, FPlatformTime::Cycles64() - SlateBegan);
					SlateBegan = 0;
				}
			});
		}
		// A long frame is named at once: every job that took a share of it, the longest first. (The jobs are counted
		// from one start of the player's tick to the next, which is the frame just ended give or take its edges: a
		// press's work can fall in the line before or the line after.)
		// (Speed, 17 November, the design director's b414: every frame over 33 ms is named, not only those over 100 ms
		// or with a job over 40, and a frame in which the step player looked at the game, or the one after it, where its
		// picture is taken, is marked: its time is the harness's, which a player does not pay.)
		static const int32 LookSlot = SlotFor(TEXT("HarnessLook"));
		const bool bLookedNow = Each.IsValidIndex(LookSlot) && Each[LookSlot].Frame > 0;
		const bool bBeside = bLookedNow || bLookedBefore;
		bLookedBefore = bLookedNow;
		// (A pause that is the step player's own look is not one a player has: with the log on, where the looks are
		// known, the clear-out is not hidden behind them, so that a measured run tells what an evening's play will.)
		TidyBehind(bBeside ? 0.0 : FrameTook);
		{
			uint64 Longest = 0;
			for (const FSlot& Slot : Each)
			{
				Longest = FMath::Max(Longest, Slot.Frame);
			}
			if (DeltaSeconds > 0.0334f || Ms(Longest) > 20.0)
			{
				TArray<const FSlot*> Heavy;
				for (const FSlot& Slot : Each)
				{
					if (Ms(Slot.Frame) >= 0.5)
					{
						Heavy.Add(&Slot);
					}
				}
				Heavy.Sort([](const FSlot& A, const FSlot& B) { return A.Frame > B.Frame; });
				FString Jobs;
				for (const FSlot* Slot : Heavy)
				{
					Jobs += FString::Printf(TEXT("%s%s %.1f"), Jobs.IsEmpty() ? TEXT("") : TEXT(", "), *Slot->Name, Ms(Slot->Frame));
				}
				UE_LOG(LogTheater, Display, TEXT("Speed: a long frame, %.0f ms (game %.1f, draw %.1f, graphics chip %.1f ms)%s; its jobs in ms (inner jobs counted in their outer ones too): %s"),
					DeltaSeconds * 1000.0, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
					bBeside ? TEXT(" [beside the step player's look]") : TEXT(""), Jobs.IsEmpty() ? TEXT("none of the timed jobs") : *Jobs);
				// (A line of its own, so that the line above reads as it did: what was made in that frame, which the
				// draw thread then has to take in, and whether new ground was being modelled on the other cores.)
				if (DeltaSeconds > 0.0334f && (bAnyMade || SheetsModelling > 0))
				{
					const FString Made = MadeLine(MadeFrame);
					UE_LOG(LogTheater, Display, TEXT("Speed: made in that frame: %s%s%d fine sheet%s being modelled on other threads"),
						*Made, Made.IsEmpty() ? TEXT("") : TEXT("; "), SheetsModelling, SheetsModelling == 1 ? TEXT("") : TEXT("s"));
				}
				// (And which still models those were: in the capture of 18 November a jump of the eye handed 130 models
				// of half a million points to the draw thread in one frame, 35 to 56 ms, and the log could not say whose.)
				if (DeltaSeconds > 0.0334f && KindsFrame.Num() > 0)
				{
					KindsFrame.ValueSort([](const FIntPoint& A, const FIntPoint& B) { return A.Y > B.Y; });
					FString Kinds;
					int32 Shown = 0;
					for (const TPair<FName, FIntPoint>& Kind : KindsFrame)
					{
						if (++Shown > 6)
						{
							break;
						}
						Kinds += FString::Printf(TEXT("%s%s %d (%d points)"), Kinds.IsEmpty() ? TEXT("") : TEXT(", "), *Kind.Key.ToString(), Kind.Value.X, Kind.Value.Y);
					}
					UE_LOG(LogTheater, Display, TEXT("Speed: still models of that frame by kind, the most points first: %s"), *Kinds);
				}
				// (25 December 2026, a line of its own once more: a job that ran more than once in that frame and took 20 ms
				// of it together, how often it ran and its longest single run. A month's end makes some 180 of the map's
				// army pieces in one frame, and the line above gives their sum alone: whether that was 180 of 2 ms or one
				// great fleet of 40 could not be told.)
				{
					FString Often;
					for (const FSlot* Slot : Heavy)
					{
						if (Slot->FrameCalls > 1 && Ms(Slot->Frame) >= 20.0)
						{
							Often += FString::Printf(TEXT("%s%s %d times (the longest %.1f ms)"), Often.IsEmpty() ? TEXT("") : TEXT(", "), *Slot->Name, Slot->FrameCalls, Ms(Slot->FrameLongest));
						}
					}
					if (!Often.IsEmpty())
					{
						UE_LOG(LogTheater, Display, TEXT("Speed: jobs of that frame run more than once: %s"), *Often);
					}
				}
			}
		}
		// (25 December) Whether the engine was at work on materials' shaders in this frame. A game run from the editor's
		// binary asks for a material's shaders as it is first drawn: fetched from the engine's cache store in a few ms,
		// or compiled on this machine, a tenth of a second each and more. The Mac's logs of 24 and 25 December could not
		// tell which of the two a fight's first fallen tree had been (a second on the 24th, with the disk too full for
		// the store to keep anything; 23 ms on the 25th). A long frame between these two lines is the engine's compiling.
		{
			const int32 JobsNow = GShaderCompilingManager ? GShaderCompilingManager->GetNumRemainingJobs() : 0;
			const FShaderSpell::ESaid Said = ShaderJobs.Frame(JobsNow, DeltaSeconds);
			if (Said == FShaderSpell::ESaid::Began)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: shader jobs under way, %d as of this frame: a material first drawn is being fetched from the engine's cache store or compiled on this machine"), ShaderJobs.Most);
			}
			else if (Said == FShaderSpell::ESaid::Ended)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: shader jobs done: at most %d under way over %.2f s (%d frames, the longest %.0f ms, %d of them over 33 ms); none for %d frames since"),
					ShaderJobs.Most, ShaderJobs.Seconds, ShaderJobs.Frames, ShaderJobs.Worst, ShaderJobs.Slow, FShaderSpell::QuietFrames);
			}
		}
		WindowModelling += SheetsModelling > 0 ? 1 : 0;
		WindowSlowModelling += SheetsModelling > 0 && DeltaSeconds > 0.0334f && !bBeside ? 1 : 0;
		// The frame just ended: its time, and each job's share of it.
		for (FSlot& Slot : Each)
		{
			Slot.Total += Slot.Frame;
			Slot.Worst = FMath::Max(Slot.Worst, Slot.Frame);
			Slot.Frame = 0;
			Slot.FrameCalls = 0;
			Slot.FrameLongest = 0;
		}
		WindowClock += DeltaSeconds;
		++WindowFrames;
		WindowSlow += DeltaSeconds > 0.0334f ? 1 : 0;
		WindowSlowBeside += DeltaSeconds > 0.0334f && bBeside ? 1 : 0;
		WindowWorst = FMath::Max(WindowWorst, static_cast<double>(DeltaSeconds));
		WindowGame += FPlatformTime::ToMilliseconds(GGameThreadTime);
		WindowDraw += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		WindowRHI += FPlatformTime::ToMilliseconds(GRHIThreadTime);
		WindowChip += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		// (plain numbers the draw thread writes once a frame; read here a frame or two late, which a five seconds' mean does not see)
		WindowSent += GNumDrawCallsRHI[0];
		WindowSentTriangles += GNumPrimitivesDrawnRHI[0];
		{
			// (the engine's own wait to keep to a cap, in the frame just ended, and by how much the system's sleep overran it)
			const double Idle = FApp::GetIdleTime();
			WindowIdle += Idle * 1000.0;
			WindowOverslept += Idle > 0.0 ? FMath::Max(FApp::GetIdleTimeOvershoot(), 0.0) * 1000.0 : 0.0;
			WindowInFront += FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive() ? 1 : 0;
		}
		if (WindowClock < 5.0 || WindowFrames < 2)
		{
			return;
		}

		const double Frames = WindowFrames;
		LastWindowClock = WindowClock;
		LastWindowRate = Frames / WindowClock;
		LastWindowWorstMs = WindowWorst * 1000.0;
		UE_LOG(LogTheater, Display, TEXT("Speed: %.1f s, %.1f frames a second (worst frame %.1f ms; %d of %d over 33 ms, %d of those beside the step player's look); game %.1f ms, draw %.1f ms, graphics chip %.1f ms"),
			WindowClock, Frames / WindowClock, WindowWorst * 1000.0, WindowSlow, WindowFrames, WindowSlowBeside, WindowGame / Frames, WindowDraw / Frames, WindowChip / Frames);
		// (Speed, 18 November 2026: a line of its own, so that the line above reads as it did. Is the draw thread's time
		// its own, or the RHI's too? With no RHI thread, the RHI's work is done on the draw thread and counted there.)
		UE_LOG(LogTheater, Display, TEXT("Speed: RHI thread %.1f ms a frame%s"), WindowRHI / Frames,
			GRHIThreadTime == 0 && WindowRHI <= 0.0 ? TEXT(" (none: its work is in the draw thread's time)") : TEXT(""));
		// (Speed, 24 December 2026: how much the chip was sent, a line of its own. The film's close shots held the draw and RHI
		// threads as long as the chip (draw 32 ms, RHI 12, chip 33 at 30 frames a second), where the general's high view does
		// not: a frame of many separate parts is held by their number, not by its pixels, and only this count tells the two
		// apart in a log. The engine's own count of the last frame it has read, every pass together, shadows too.)
		if (WindowSent > 0.0)
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: sent to the graphics chip a frame: %.0f draw calls, %.0f thousand triangles"), WindowSent / Frames, WindowSentTriangles / Frames / 1000.0);
		}
		{
			// (The machine's line, a line of its own as the RHI thread's is: see ReadMachine. Nothing where neither is told.)
			const FMachineReading Machine = ReadMachine();
			const int32 Heat = ReadHeat();
			static const TCHAR* const HeatNames[] = { TEXT("nominal"), TEXT("moderate"), TEXT("heavy"), TEXT("trapping"), TEXT("sleeping") };
			const FString HeatWord = Heat < 0 ? FString(TEXT("not told"))
				: Heat < static_cast<int32>(UE_ARRAY_COUNT(HeatNames)) ? FString::Printf(TEXT("%s (%d of 4)"), HeatNames[Heat], Heat)
				: FString::Printf(TEXT("%d"), Heat);
			if (Machine.bValid && MachineWas.bValid && Machine.AllTicks > MachineWas.AllTicks && Machine.BusyTicks >= MachineWas.BusyTicks && Machine.Clock > MachineWas.Clock)
			{
				const double BusyCores = static_cast<double>(Machine.Cores) * static_cast<double>(Machine.BusyTicks - MachineWas.BusyTicks) / static_cast<double>(Machine.AllTicks - MachineWas.AllTicks);
				const double GameCores = FMath::Max(Machine.GameSeconds - MachineWas.GameSeconds, 0.0) / (Machine.Clock - MachineWas.Clock);
				// (the rules' helper apart, where there is or has been one: the line's first part reads as it did, and
				// "other programs" no longer holds the game's own helper)
				const double HelperCores = FMath::Max(Machine.HelperSeconds - MachineWas.HelperSeconds, 0.0) / (Machine.Clock - MachineWas.Clock);
				const FString Helper = Machine.bHelperTold ? FString::Printf(TEXT("; the game's rules helper %.3f, counted with neither"), HelperCores) : FString();
				UE_LOG(LogTheater, Display, TEXT("Speed: the machine: heat %s; of its %d cores the game kept %.1f busy and other programs %.1f%s"),
					*HeatWord, Machine.Cores, GameCores, FMath::Max(BusyCores - GameCores - HelperCores, 0.0), *Helper);
			}
			else if (Heat >= 0)
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: the machine: heat %s"), *HeatWord);
			}
			MachineWas = Machine;
			const FString Threads = ThreadsLine(ThreadsWas, Frames);
			if (!Threads.IsEmpty())
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: its threads at work, ms of a core a frame, their waiting left out: %s"), *Threads);
			}
		}
		{
			// (Speed: tc.Speed.FrameCap. The held frames' line, a line of its own as the machine's is. A capped game sleeps
			// between frames, and macOS stretches those sleeps when the screen is dark or the window hidden: capture 4's
			// run Q fell to 21 to 26 frames a second at nominal heat with 0.7 cores busy. This says whether a run had the
			// lit screen and the window in front that a timing with a cap wants.)
			const IConsoleVariable* MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
			const IConsoleVariable* Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
			const float MaxNow = MaxFPS ? MaxFPS->GetFloat() : 0.0f;
			const int32 SyncNow = Sync ? Sync->GetInt() : 0;
			FString Cap = CapInForce > 0 ? FString::Printf(TEXT("%d a second"), CapInForce) : CapInForce < 0 ? FString(TEXT("the screen's refresh")) : FString(TEXT("none"));
			if (CVarPace.GetValueOnGameThread() != 0)
			{
				// (tc.Speed.Pace on: its step, and whether the cap in force is its own. Off, the line is as it was.)
				// (its cap is its own only where t.MaxFPS took it: one set by hand, or lower already, stands in its place)
				Cap += FString::Printf(TEXT(", tc.Speed.Pace at step %d of 2%s"), PaceLevel,
					CapOf != ECapOf::Pace ? TEXT("") : bCapSetMax && FMath::IsNearlyEqual(MaxNow, static_cast<float>(CapInForce), 0.5f) ? TEXT(" and the cap its own") : TEXT(" and its cap not in force, t.MaxFPS standing as it was set elsewhere"));
			}
			if (CapOf == ECapOf::Waste)
			{
				Cap += Waste.Why == FWastedPictures::EWhy::Behind ? TEXT(", tc.Speed.Waste's, the window behind another")
					: Waste.Why == FWastedPictures::EWhy::Idle ? TEXT(", tc.Speed.Waste's, nobody at the keys") : TEXT(", tc.Speed.Waste's, what the screen can show");
			}
			UE_LOG(LogTheater, Display, TEXT("Speed: held frames: tc.Speed.FrameCap %s (t.MaxFPS %.0f, r.VSync %d); the engine waited %.1f ms a frame to keep to it, its waits overran by %.1f; the game's window in front in %d of %d frames"),
				*Cap, MaxNow, SyncNow, WindowIdle / Frames, WindowOverslept / Frames, WindowInFront, WindowFrames);
			const double Rate = Frames / WindowClock;
			if (MaxNow > 0.0f && Rate < 0.8 * MaxNow && WindowIdle / Frames > 5.0)
			{
				UE_LOG(LogTheater, Warning, TEXT("Speed: %.1f frames a second under a cap of %.0f while the engine waited %.1f ms a frame: held longer than the cap asks. Is the screen dark or the game's window hidden? A timing with a cap wants a lit screen and the window in front."),
					Rate, MaxNow, WindowIdle / Frames);
			}
		}
		TArray<const FSlot*> Busy;
		for (const FSlot& Slot : Each)
		{
			if (Slot.Calls > 0)
			{
				Busy.Add(&Slot);
			}
		}
		Busy.Sort([](const FSlot& A, const FSlot& B) { return A.Total > B.Total; });
		FString Line;
		for (const FSlot* Slot : Busy)
		{
			Line += FString::Printf(TEXT("%s%s %.2f (worst %.1f)"), Line.IsEmpty() ? TEXT("") : TEXT(", "), *Slot->Name, Ms(Slot->Total) / Frames, Ms(Slot->Worst));
		}
		if (!Line.IsEmpty())
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: ms a frame (jobs inside others are counted in both): %s"), *Line);
		}
		{
			// (What was made in those five seconds; how the fine sheets stand; and how the long frames fell: in the frames
			// while new ground was being modelled, or in the others. A line of its own, as the RHI thread's is.)
			const FString Made = MadeLine(MadeWindow);
			UE_LOG(LogTheater, Display, TEXT("Speed: made: %s; fine sheets now: %d standing, %d on the shelf, %d being modelled; new ground was being modelled in %d of the %d frames, and %d of the %d over 33 ms not beside the step player's look fell in those; the game holds %.0f MB of memory"),
				Made.IsEmpty() ? TEXT("nothing") : *Made, SheetsStanding, SheetsShelved, SheetsModelling, WindowModelling, WindowFrames, WindowSlowModelling, WindowSlow - WindowSlowBeside,
				static_cast<double>(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024.0));
		}
		FString Rules;
		for (const TPair<FString, FRulesTally>& Tally : RulesTallies())
		{
			Rules += FString::Printf(TEXT("%s%s %d (%d from memo) %.1f ms each, worst %.1f"), Rules.IsEmpty() ? TEXT("") : TEXT("; "), *Tally.Key, Tally.Value.Calls, Tally.Value.FromMemo,
				Tally.Value.Total / FMath::Max(Tally.Value.Calls, 1), Tally.Value.Worst);
		}
		if (!Rules.IsEmpty())
		{
			UE_LOG(LogTheater, Display, TEXT("Speed: rules calls: %s"), *Rules);
		}
		if (Summaries++ % 6 == 0 && World)
		{
			Census(World);
		}
		for (FSlot& Slot : Each)
		{
			Slot = FSlot{ Slot.Name };
		}
		RulesTallies().Reset();
		WindowClock = WindowWorst = WindowGame = WindowDraw = WindowChip = WindowRHI = WindowSent = WindowSentTriangles = 0.0;
		WindowFrames = WindowSlow = WindowSlowBeside = 0;
		WindowIdle = WindowOverslept = 0.0;
		WindowInFront = 0;
		for (int32 Index = 0; Index < static_cast<int32>(EMade::Count); ++Index)
		{
			MadeWindow[Index] = 0;
		}
		WindowModelling = WindowSlowModelling = 0;
	}
}
