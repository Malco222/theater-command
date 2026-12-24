#pragma once

#include "CoreMinimal.h"
#include "Math/Vector2DHalf.h"
#include "ProceduralMeshComponent.h"
#include "TheaterPuffMesh.generated.h"

/** One frame of the effects kit's puffs, just as the graphics chip's buffers hold them: written once, by the worker that
 * drew them, then only read (by the drawing thread, and by a proxy made while it is the last). */
struct FTheaterPuffFrame
{
	TArray<FVector3f> Places; // (in the mesh's own places, which are the world's)
	TArray<FColor> Colours;
	TArray<FVector2DHalf> Films; // (four a point, as the mesh has them; empty while no puff shows a picture)
	int32 Puffs = 0;
	FBox Round = FBox(ForceInit); // (round all their points)

	/** Room for so many puffs, filled by the caller; the memory of the frame before is kept. */
	void Open(int32 InPuffs, int32 PointsAPuff, bool bFilmed);
};
using FTheaterPuffFrameRef = TSharedPtr<FTheaterPuffFrame, ESPMode::ThreadSafe>;

/**
 * (Speed, 24 December 2026: tc.Speed.LeanPuffs.) The effects kit's mesh, all the smoke, fire, dust and tracers of a battle:
 * a procedural mesh that can also be fed the lean way.
 *
 * A procedural mesh's points are sent as FProcMeshVertex, some 150 bytes each with four texture places, a normal and a
 * tangent that never change, all in doubles. The game thread copies them twice over a section, the drawing thread turns
 * each into the chip's format and writes four whole buffers a section: forty a frame for a full battle. At Normandy's
 * thickest that is most of the 7 to 8 ms the game thread spends on the kit's frame on a warm Mac.
 *
 * Fed the lean way, the worker that drew the puffs writes them straight in the chip's format (12 bytes of place and 4 of
 * colour a point), the game thread passes that frame on without touching it, and the drawing thread copies two blocks, only
 * as far as there are puffs. The mesh is one piece where it was up to ten, with the sections' own triangles in their own
 * order, so the puffs are still laid far to near; the normals, tangents and the pictures' places are written once. The same
 * points, colours, material and bounds, so the same picture.
 *
 * It is drawn from the sections it holds until the first Send, and again after Plain: those are UProceduralMeshComponent's
 * and untouched by the lean way. The sections must be alike (as FBattleEffects::MakeSections makes them), each with room for
 * PuffsASection puffs whose points and triangles lie one puff after another.
 */
UCLASS()
class UTheaterPuffMesh : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	/** A frame to write into: one that nobody reads any more, or a new one. On the game thread; it may then be filled
	 * anywhere, and is given to Send. */
	FTheaterPuffFrameRef Spare();

	/** The puffs to draw from now on, and the box round them (which the mesh's bounds and its place among other
	 * see-through things go by). PuffsASection: how many each of its sections has room for. On the game thread. */
	void Send(const FTheaterPuffFrameRef& Frame, const FBox& Round, int32 InPuffsASection);

	/** Drawn from its sections again, as they were last updated. */
	void Plain();

	bool IsLean() const { return Last.IsValid(); }

	/** The procedural mesh's, and to be called in its place: that one reaches into its own kind of proxy without asking
	 * whether another is about to be made, and after Plain the lean one stands until the frame's end. */
	void SetMeshSectionVisible(int32 Section, bool bShow);

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	TArray<FTheaterPuffFrameRef> Frames; // (the three or four that go round: one being written, one or two on their way, the last)
	FTheaterPuffFrameRef Last; // (what the mesh shows now; none: it is drawn from its sections)
	FBox LastRound = FBox(ForceInit);
	int32 PuffsASection = 0;
	bool bLeanProxy = false; // (the proxy made last is the lean one, so it takes frames)
};
