#pragma once

#include "CoreMinimal.h"
#include "Math/Vector2DHalf.h"
#include "ProceduralMeshComponent.h"
#include "SeaFoamMesh.generated.h"

/** The corners of the foam's triangles, one list as long as its shape holds: never written again once it is given away. */
using FSeaFoamCorners = TSharedPtr<TArray<int32>, ESPMode::ThreadSafe>;

/** One picture's foam, just as the graphics chip's buffers hold it: written once, then only read (by the drawing thread,
 * and by a proxy made while it is the last). */
struct FSeaFoamFrame
{
	static constexpr int32 SpotsAPoint = 4; // (the texture places of a procedural mesh's point)

	TArray<FVector3f> Places; // (in the mesh's own places, which are the world's)
	TArray<FColor> Colours;
	TArray<FVector2DHalf> Spots; // (SpotsAPoint a point; the ink reads the first: the sky in the water, the sun on the foam; and the second: SeaFoam::Point's Aside)
	FSeaFoamCorners Corners;     // (three to a triangle, in the order they are drawn)
	FBox Round = FBox(ForceInit); // (round all the points)

	/** Room for so many points, filled by the caller; the memory of the frame before is kept. */
	void Open(int32 Points);
};
using FSeaFoamFrameRef = TSharedPtr<FSeaFoamFrame, ESPMode::ThreadSafe>;

/**
 * (Speed, 26 December 2026: tc.Speed.LeanFoam.) The mesh of a sea battle's foam: a procedural mesh that can also be fed the
 * lean way.
 *
 * The foam is worked out anew for each picture, 6,000 to 40,000 points of it. Through CreateMeshSection each is copied twice as
 * an FProcMeshVertex of some 150 bytes, the drawing thread turns each into the chip's format, and as the section is new the
 * mesh leaves the scene and comes into it again with buffers made for this one picture. Fed the lean way, the points are written
 * once in the chip's own format, the drawing thread copies them into buffers that stay, and the list of triangles goes only
 * when it is another. The same points, colours, triangles, ink and bounds, so the same picture.
 *
 * It is a plain procedural mesh until the first Send, and again once a section is made or cleared.
 */
UCLASS()
class USeaFoamMesh : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	/** Whether it can be fed the lean way: its ink hangs on the section that the first foam made. */
	bool Takes() const { return GetNumSections() > 0; }

	/** A frame to write into: one that nobody reads any more, or a new one. On the game thread; it may then be filled
	 * anywhere, and is given to Send. */
	FSeaFoamFrameRef Spare();

	/** The foam to draw from now on (none, where the frame has no points). On the game thread. */
	void Send(const FSeaFoamFrameRef& Frame);

	/** Drawn from its section again, as that was last made. */
	void Plain();

	bool IsLean() const { return Last.IsValid(); }

	/** How far aside of itself each point's foam lies (SeaFoam::Point's AsideX and AsideY, from the first point on; none for the
	 * points past the last of them): for the next section that is made. */
	void Spread(TArray<FVector2D>&& InAsides) { Asides = MoveTemp(InAsides); }

	/** The procedural mesh's, and to be called in their place: what was sent the lean way goes, and the section is drawn. */
	void CreateMeshSection(int32 Section, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& Spots, const TArray<FColor>& Colours, const TArray<FProcMeshTangent>& Tangents, bool bCollision);
	void ClearMeshSection(int32 Section);

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	TArray<FVector2D> Asides;        // (told by Spread, for the next section)
	TArray<FSeaFoamFrameRef> Frames; // (the three or four that go round: one being written, one or two on their way, the last)
	FSeaFoamFrameRef Last;           // (what the mesh shows now; none: it is drawn from its section)
	int32 RoomPoints = 0, RoomCorners = 0; // (how many the lean proxy's buffers hold; more, and it is made again with larger ones)
	bool bLeanProxy = false;         // (the proxy made last is the lean one, so it takes frames)
};
