#pragma once

#include "CoreMinimal.h"

class FStaticMeshRenderData;
class UStaticMesh;

/**
 * (Speed, 24 December 2026: tc.Speed.StraightMesh.) A mesh the game makes for itself, handed straight to the buffers
 * Unreal draws from.
 *
 * Until then every such mesh was first written into Unreal's editing format (FMeshDescription), which keeps a list of
 * its neighbours for every point, corner and triangle so that a modelling tool can change them, and Unreal read the
 * drawing buffers out of that again (UStaticMesh::BuildFromMeshDescriptions, its fast build). That is right for a tool
 * and slow for a game: a part of a field torn by up to 24 shell holes, 7,000 triangles on average and up to 18,000,
 * held the game for 21 ms on average and up to 46 each time it settled after one more shell (Normandy on the Mac, 24
 * December: 69 of the 81 late frames that were the game thread's), and a battle's ground and things take some four
 * seconds to lay.
 *
 * Here the same points and triangles go into the same buffers, in the same order, with the same settings and by the same
 * calls as in that fast build; only the editing format is left out. The one difference: that build keeps eight pairs of
 * texture coordinates a point whatever it is given, seven of them nought, and here it is the one pair that the ground's,
 * the leaves' and the things' materials read (28 bytes a point for 56), or as many as a level is given (MoreUvs). The mesh
 * is drawn the same; it has no collision and no editing copy, as before.
 */
namespace StraightMesh
{
	/** A point as the buffers take it: Normal and Along (the tangent) of length 1, the third way across them both; the
	 * colour's bytes as they are. Side: 1 the third way as the cross of the two has it, -1 the other way round, where a
	 * picture lies mirrored (one sheet over both halves of an aircraft). */
	struct FPoint
	{
		FVector3f At = FVector3f::ZeroVector;
		FVector3f Normal = FVector3f::UpVector;
		FVector3f Along = FVector3f::ForwardVector;
		FVector2f Uv = FVector2f::ZeroVector;
		FColor Colour = FColor::White;
		float Side = 1.0f;
	};

	/** One level of detail: its points, and its triangles by section. */
	struct FLevel
	{
		/** The triangles from corner First on, up to the next section's, drawn with the mesh's material number Ink. */
		struct FSection
		{
			int32 Ink = 0;
			int32 First = 0;
		};
		TArray<FPoint> Points;
		TArray<uint32> Corners; // (three a triangle: numbers in Points)
		TArray<FSection> Sections;
		/** Further texture coordinates past a point's own Uv, a list a channel, each as long as Points (none: the one pair). */
		TArray<TArray<FVector2f>> MoreUvs;
		/** Texture coordinates kept whole and facings fine, as a man near the eye needs; else in halfs and bytes. */
		bool bFine = false;

		/** The triangles laid from now on are drawn with material Ink. */
		void Begin(int32 Ink);
	};

	/** A mesh's buffers filled, not yet a mesh's (25 December 2026, tc.Speed.StraightCloth): the filling is all but a tenth
	 * of a millisecond of a mesh's making, and may be done ahead on any thread. Made by Prepare there, taken by Finish on
	 * the game thread. */
	class FFilled
	{
	public:
		FFilled();
		~FFilled();
		FFilled(FFilled&& Other);
		FFilled& operator=(FFilled&& Other);
		bool IsValid() const { return Drawn.IsValid(); }

	private:
		friend FFilled Prepare(const TArray<FLevel>& Levels, bool bCpuAccess);
		friend bool Finish(UStaticMesh& Made, FFilled&& Filled);
		TUniquePtr<FStaticMeshRenderData> Drawn;
		FBoxSphereBounds Bounds;
	};

	/** Every level has its points, its triangles and its coordinates, whole. */
	bool Sound(const TArray<FLevel>& Levels);
	/** The buffers of a mesh made of these levels, the nearest first. On any thread. Not valid where they are not Sound.
	 * bCpuAccess: the mesh's own bAllowCPUAccess. */
	FFilled Prepare(const TArray<FLevel>& Levels, bool bCpuAccess);
	/** A new mesh, its materials already given, with those buffers. On the game thread, once a mesh. False, and nothing
	 * done, where they are not valid. */
	bool Finish(UStaticMesh& Made, FFilled&& Filled);
	/** The two in one. On the game thread. */
	bool Build(UStaticMesh& Made, const TArray<FLevel>& Levels);
}
