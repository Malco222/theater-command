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
 * the leaves' and the things' materials read (28 bytes a point for 56). The mesh is drawn the same; it has no collision
 * and no editing copy, as before.
 *
 * (25 December 2026, tc.Speed.StraightCloth: a level may carry up to seven pairs, its own beside its points, and keep
 * them and its facings whole, as the dressed men's nearer sizes ask; and the filling, which is all but a tenth of a
 * millisecond of it, may be done ahead on any thread: Prepare there, Finish on the game thread. Build is the two in one.)
 */
namespace StraightMesh
{
	/** A point as the buffers take it: Normal and Along (the tangent) of length 1, the third way across them both; the
	 * colour's bytes as they are. */
	struct FPoint
	{
		FVector3f At = FVector3f::ZeroVector;
		FVector3f Normal = FVector3f::UpVector;
		FVector3f Along = FVector3f::ForwardVector;
		FVector2f Uv = FVector2f::ZeroVector;
		FColor Colour = FColor::White;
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
		/** More than the one pair of coordinates a point: Pairs of them (1 to 7), all of a point's together in Uvs, and
		 * FPoint's Uv not read. One nought pair is laid after them: a material that asks for a pair past the last is given
		 * the last, and the engine's build has noughts there. 0: the one pair, as the ground's. */
		int32 Pairs = 0;
		TArray<FVector2f> Uvs;
		/** The coordinates kept in 32 bits a number and the facings in 16, not in half of that. */
		bool bFine = false;

		/** The triangles laid from now on are drawn with material Ink. */
		void Begin(int32 Ink);
	};

	/** A mesh's buffers filled, not yet a mesh's: made by Prepare on any thread, taken by Finish. */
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

	/** The buffers of a mesh made of these levels, the nearest first. On any thread. Not valid where a level has no
	 * triangle. bCpuAccess: the mesh's own bAllowCPUAccess. */
	FFilled Prepare(const TArray<FLevel>& Levels, bool bCpuAccess);
	/** A new mesh, its materials already given, with those buffers. On the game thread, once a mesh. False, and nothing
	 * done, where they are not valid. */
	bool Finish(UStaticMesh& Made, FFilled&& Filled);
	/** The two in one. On the game thread. */
	bool Build(UStaticMesh& Made, const TArray<FLevel>& Levels);
}
