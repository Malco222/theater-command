#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "TheaterStillMesh.generated.h"

struct FTheaterStillKeeps;

/**
 * (Speed, 17 November 2026.) A hand-built model that Unreal draws the way it draws a stored one.
 *
 * A UProceduralMeshComponent is handed to the drawing thread afresh every frame. For each of its sections shown, for
 * the picture, for the depth and for every shadow, a new drawing order is made, used once and thrown away (its proxy
 * has only the "dynamic" path). That is right for smoke that changes every frame, and waste for the ground, the towns,
 * the trees and the lines on the map, which are made once and then left alone for minutes at a time.
 *
 * A still mesh is a procedural mesh in everything but its proxy: it is built, coloured and shown with the same calls,
 * and drawn from the same buffers through the same vertex factory. Only its drawing orders are handed over once, when
 * it is made, and Unreal keeps them for every frame after (the "static" path, as for a stored model). The picture is
 * the same; the drawing thread's work for it each frame is a look-up instead of a rebuild.
 *
 * Making or clearing a section, a new material, a move, showing or hiding the whole: all as before (a change to the
 * model makes its proxy again, as it does for a procedural mesh). Two calls must never be used on one, because the
 * engine's procedural mesh reaches into its own kind of proxy for them: SetMeshSectionVisible and UpdateMeshSection.
 * Use a plain UProceduralMeshComponent for anything that needs them.
 *
 * Because its points cannot change under its proxy, a still mesh also tells Unreal that its shape stands (it is not
 * "deformable"), and the shadows under it are kept from frame to frame like a stored model's, where a procedural mesh's
 * are drawn again every frame (tc.Speed.StillShade; 24 December 2026). That rests on the two calls above never being
 * used on one: tests/speed-still-shade.test.ts holds it.
 *
 * tc.Speed.StillMeshes 0 draws every still mesh the old way again, from the next frame.
 *
 * (Waste, 25 December 2026: tc.Speed.LeanStill, 0 as it comes.) A procedural mesh keeps every point it was given in
 * Unreal's editing form for as long as it lives, shown or not, 152 bytes a point (three places of doubles, a colour,
 * four pairs of texture places of doubles), and a still mesh's proxy turns all of them into the chip's form again
 * each time one is made: when the model is first shown, and again every time it is hidden and shown. The map lays
 * every square of woods of the whole country and shows only those round the eye (143 squares and five million points
 * on the smaller map, 760 MB of editing copy that nothing reads while they are out of sight), and the turning-over
 * was 83 million points in three minutes of play, up to 163 ms in one frame (the Mac's logs of 24 December).
 *
 * With the switch at 1 when a model is made, the kinds named in TheaterStillMesh.cpp (the ground's tiles and the
 * squares of towns and of woods: the kinds nothing reads back) give their editing copy back at the end of the frame
 * they are laid in, and keep their points once, in the chip's form, 56 bytes a point:
 *   laid and not yet shown: set aside as plain points (what the proxy's own conversion makes of them);
 *   first shown: the proxy fills its buffers from those, by the same call as before, and from then on the model keeps
 *     the buffers themselves for the proxies that follow;
 *   hidden: the last proxy takes the buffers off the chip, as before, but what they hold of the points stays;
 *   shown again: the drawing thread sends them to the chip from there. Nothing is turned over or filled a second time.
 * The chip never holds more than it does with the switch off: a hidden model's buffers are off it, as before. And the
 * buffers are filled by the same call from points converted by the same lines, so the picture is the same to the
 * pixel. A section laid again or cleared is seen (its editing copy is back, or its box is gone) and what was kept of
 * it is let go. A section that something can stand on (laid with collision) keeps its editing copy, as before. Such a
 * model is always drawn as a still mesh, also with tc.Speed.StillMeshes 0, because the old way has nothing to read.
 *
 * With the switch at 2 the models of the armies, air groups and fleets and the aircraft on the airfields do the same
 * (26 December 2026): 4.5 million points in a great war on the whole world. They are shown and hidden by the eye's
 * height all over the world at once, so there a picture's freeze goes with the memory.
 *
 * What that asks of the rest of the game: GetProcMeshSection of such a model shows no points and no corners from the
 * end of the frame it was laid in. A count of what the model is made of asks PointsOf and CornersOf below, and the
 * pacing of what is shown in a frame asks OwedOf, which as it comes counts a hidden model's every point, switch off
 * or on (tc.Speed.LeanStillResend); nothing may read the points themselves back. tests/waste-lean-still.test.ts holds the list of who reads an editing copy.
 * Tools/lean_still/run.sh builds this file on stand-ins for the engine and compares what is drawn, and what the chip
 * holds, with the switch off and on, through thousands of models laid, shown, hidden, cleared, laid again and thrown
 * away.
 *
 * (Waste, 26 December 2026: tc.Speed.MapRuns, 0 as it comes; Campaign/MapRuns.h tells it whole.) The kinds named in
 * TheaterStillMesh.cpp that are one model over the whole world are sent to the chip only as far as they are in the picture.
 * They are drawn afresh every frame for it, a few batches each. The rivers are one of them, and their sections are shown,
 * hidden and painted again in place, which a still mesh cannot do; so with the switch on they are a still mesh made
 * with MakeTurning, which can, through ShowSection and PaintAgain and never through the engine's own two calls.
 *
 * (Waste, 26 December 2026: KeepBeside, for tc.Speed.BordersSquares.) The frontiers of the whole world are 469,082
 * points in one model, laid in sections by squares of country, and a province that changes hands lays a few of those
 * sections again. The proxy made for that turned every point of every section over again, 19 to 36 ms in one frame on the
 * Mac. A model told to keep its buffers beside its editing copy fills only the sections that were laid since the last
 * proxy, and takes the others' buffers as they stand, with the runs that tc.Speed.MapRuns has cut them into. Its editing
 * copy stays and may be read by anyone, as before, and whoever lays or clears a section need not say so.
 * Tools/border_squares/run.sh holds it to the same picture.
 */
UCLASS()
class UTheaterStillMesh : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	explicit UTheaterStillMesh(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	virtual void BeginDestroy() override;

	/** A new still mesh for Outer, named after its kind ("LandTile_12"), so that the speed census can count by kind. */
	static UTheaterStillMesh* Make(UObject* Outer, const TCHAR* Kind);

	/** (tc.Speed.MapRuns.) A still mesh whose sections may be shown, hidden and painted again in place, by the three calls
	 * below; nullptr with the switch at 0, when whatever is drawn so stays a plain procedural mesh. */
	static UTheaterStillMesh* MakeTurning(UObject* Outer, const TCHAR* Kind);
	static bool Turns(const UProceduralMeshComponent* Mesh);

	/** From now on Mesh, a still mesh, keeps each section's buffers beside its editing copy from one proxy to the next, so
	 * that a proxy made after some sections were laid again turns over and fills only those; or, asked not to, fills
	 * every section afresh, as before. At any time, on the game thread. Nothing for a mesh of another sort, one made with
	 * MakeTurning, or one that gives its editing copy back (tc.Speed.LeanStill), which has its own way. */
	static void KeepBeside(UProceduralMeshComponent* Mesh, bool bKeep);

	/** Shows or hides a section of a mesh made with MakeTurning, or of a plain procedural mesh (its own SetMeshSectionVisible). */
	static void ShowSection(UProceduralMeshComponent* Mesh, int32 Section, bool bShown);

	/** Gives the points of a section new inks and leaves the rest. False, and nothing done, for a mesh not made with
	 * MakeTurning: the caller goes by UpdateMeshSection then. */
	static bool PaintAgain(UProceduralMeshComponent* Mesh, int32 Section, const TArray<FColor>& Inks);

	/** Every still mesh's proxy made again: after tc.Speed.StillMeshes has changed, so that the change is seen at once. */
	static void RemakeAll();

	/** How many points section Section of Mesh is made of: of any procedural mesh, and of a still mesh also where the
	 * section's editing copy has been given back (tc.Speed.LeanStill). On the game thread. */
	static int32 PointsOf(UProceduralMeshComponent* Mesh, int32 Section);

	/** The same for its corners, three a triangle. */
	static int32 CornersOf(UProceduralMeshComponent* Mesh, int32 Section);

	/** What showing Mesh still costs, in points, for pacing what is shown in a frame (tc.Speed.ShowSpread). Every
	 * point of a model that keeps its editing copy, as the map counted them before. Of one that has given it back
	 * (tc.Speed.LeanStill): the points not yet in buffers, which the game's side still has to fill, and, while the
	 * model is out of the scene, the points in buffers that the drawing thread will send to the chip again, at the
	 * share tc.Speed.LeanStillResend (100 hundredths as it comes: every point, so a hidden square counts exactly as
	 * with the switch off and the squares come at the same pace). Nothing for buffers that are on the chip. */
	static int32 OwedOf(UProceduralMeshComponent* Mesh);

	/** (tc.Speed.LeanStill and KeepBeside; its own and its proxy's, nobody else's.) What is kept of the sections whose
	 * editing copy has been given back, or of all of them beside it; nullptr for a model that keeps its editing copy and
	 * nothing more, as before. */
	FTheaterStillKeeps* Keeps = nullptr;

	/** (Its own and its proxy's.) Made with MakeTurning. */
	bool bTurns = false;
};
