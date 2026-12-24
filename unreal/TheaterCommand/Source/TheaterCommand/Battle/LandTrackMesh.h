#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "LandTrackMesh.generated.h"

/** The places of a track's points for one frame, just as the graphics chip's buffer holds them: filled on the game
 * thread, then only read (by the drawing thread, and by a proxy made while they are the last). */
using FLandTrackPlaces = TSharedPtr<TArray<FVector3f>, ESPMode::ThreadSafe>;

/**
 * (Speed, 24 December 2026: tc.Speed.LeanTracks.) A tank's track: a procedural mesh whose first section, the near level
 * with every link of its own, can also be sent the lean way.
 *
 * A track near the lens has its 74 to 107 links posed for her run each frame: 9,400 to 17,100 points, of which only the
 * 12 bytes of their place change. The procedural mesh takes them as FProcMeshVertex, some 150 bytes each, copies the whole
 * section twice on the game thread and has the drawing thread turn every point over into four buffers. With eight or nine
 * tracks in the picture that is some 17 MB copied three times over a frame, most of what the vehicles cost the game
 * thread in the film's close shots.
 *
 * Sent the lean way, the places alone go straight into the chip's own buffer. All else (facing, colours, the ink's
 * places, triangles, the far level) is written once, from the sections, in the procedural mesh's own formats. The same
 * points, colours, inks and bounds, so the same picture.
 *
 * It is a plain procedural mesh until the first Send, and again after Plain: that is UProceduralMeshComponent's own
 * drawing, untouched by the lean way.
 */
UCLASS()
class ULandTrackMesh : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	/** Room for so many points, out of a pool all the tracks share: places nobody reads any more, or new ones. */
	static FLandTrackPlaces Spare(TArray<FLandTrackPlaces>& Pool, int32 Points);

	/** Whether the lean way can send so many points: the first section has just these. */
	bool Takes(int32 Points);

	/** The first section's points from now on, and the box round them. On the game thread. */
	void Send(const FLandTrackPlaces& Places, const FBox& Round);

	/** Drawn as a procedural mesh again, the first section with the places sent last. An UpdateMeshSection may follow at once. */
	void Plain();

	bool IsLean() const { return Last.IsValid(); }

	/** The procedural mesh's, and to be called in its place: that one reaches into its own kind of proxy without asking
	 * which kind stands. */
	void SetMeshSectionVisible(int32 Section, bool bShow);

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	FLandTrackPlaces Last; // (the places the first section shows now; none: it is drawn as a procedural mesh)
	FBox LastRound = FBox(ForceInit); // (round them, and round the other sections)
	bool bLeanProxy = false; // (the proxy made last is the lean one, so it takes places)
};
