#include "Battle/StraightMesh.h"

#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "RenderUtils.h"
#include "StaticMeshResources.h"

namespace
{
	/** A level's buffers filled as UStaticMesh::BuildFromMeshDescription fills them. (Unreal can also keep a second list
	 * of triangles for depth alone and a third wound the other way, r.SupportDepthOnlyIndexBuffers and
	 * r.SupportReversedIndexBuffers. Both are off as it comes and in this game; a mesh without them is drawn from its one
	 * list, so they are not made here even where they are asked for: the same picture.) */
	void Fill(FStaticMeshLODResources& To, const StraightMesh::FLevel& From)
	{
		const uint32 Count = static_cast<uint32>(From.Points.Num());
		FPositionVertexBuffer& Places = To.VertexBuffers.PositionVertexBuffer;
		FStaticMeshVertexBuffer& Ways = To.VertexBuffers.StaticMeshVertexBuffer;
		FColorVertexBuffer& Paints = To.VertexBuffers.ColorVertexBuffer;
		Places.Init(Count, true);
		if (From.bFine)
		{
			Ways.SetUseFullPrecisionUVs(true);
			Ways.SetUseHighPrecisionTangentBasis(true);
		}
		Ways.Init(Count, static_cast<uint32>(1 + From.MoreUvs.Num()), true);
		Paints.Init(Count, true);
		for (uint32 I = 0; I < Count; ++I)
		{
			const StraightMesh::FPoint& P = From.Points[static_cast<int32>(I)];
			Places.VertexPosition(I) = P.At;
			Ways.SetVertexTangents(I, P.Along, FVector3f::CrossProduct(P.Normal, P.Along).GetSafeNormal(), P.Normal);
			Ways.SetVertexUV(I, 0, P.Uv);
			for (int32 C = 0; C < From.MoreUvs.Num(); ++C)
			{
				Ways.SetVertexUV(I, static_cast<uint32>(C + 1), From.MoreUvs[C][static_cast<int32>(I)]);
			}
			Paints.VertexColor(I) = P.Colour;
		}
		To.bHasColorVertexData = true;

		uint32 Highest = 0;
		for (int32 S = 0; S < From.Sections.Num(); ++S)
		{
			const int32 First = From.Sections[S].First, End = S + 1 < From.Sections.Num() ? From.Sections[S + 1].First : From.Corners.Num();
			if (End - First < 3)
			{
				continue; // (nothing in it: no section, as Unreal leaves it out)
			}
			uint32 Least = TNumericLimits<uint32>::Max(), Most = 0;
			for (int32 C = First; C < End; ++C)
			{
				Least = FMath::Min(Least, From.Corners[C]);
				Most = FMath::Max(Most, From.Corners[C]);
			}
			FStaticMeshSection& Section = To.Sections.AddDefaulted_GetRef();
			Section.FirstIndex = static_cast<uint32>(First);
			Section.NumTriangles = static_cast<uint32>((End - First) / 3);
			Section.MinVertexIndex = Least;
			Section.MaxVertexIndex = Most;
			Section.MaterialIndex = From.Sections[S].Ink;
			Section.bEnableCollision = true;
			Section.bCastShadow = true;
			Highest = FMath::Max(Highest, Most);
		}
		To.IndexBuffer.SetIndices(From.Corners, Highest > TNumericLimits<uint16>::Max() ? EIndexBufferStride::Force32Bit : EIndexBufferStride::Force16Bit);
	}

	/** The box round the points that a triangle uses, and from its middle the sphere (FMeshDescription::GetBounds). */
	FBoxSphereBounds BoundsOf(const StraightMesh::FLevel& Level)
	{
		TArray<bool> bUsed;
		bUsed.SetNumZeroed(Level.Points.Num());
		for (const uint32 C : Level.Corners)
		{
			bUsed[static_cast<int32>(C)] = true;
		}
		FBox Box(ForceInit);
		for (int32 I = 0; I < bUsed.Num(); ++I)
		{
			if (bUsed[I])
			{
				Box += FVector(Level.Points[I].At);
			}
		}
		FBoxSphereBounds Bounds(ForceInit);
		Box.GetCenterAndExtents(Bounds.Origin, Bounds.BoxExtent);
		for (int32 I = 0; I < bUsed.Num(); ++I)
		{
			if (bUsed[I])
			{
				Bounds.SphereRadius = FMath::Max((FVector(Level.Points[I].At) - Bounds.Origin).Size(), Bounds.SphereRadius);
			}
		}
		return Bounds;
	}
}

void StraightMesh::FLevel::Begin(int32 Ink)
{
	FSection& Section = Sections.AddDefaulted_GetRef();
	Section.Ink = Ink;
	Section.First = Corners.Num();
}

bool StraightMesh::Build(UStaticMesh& Made, const TArray<FLevel>& Levels)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(StraightMesh::Build);
	check(IsInGameThread() && !Made.AreRenderingResourcesInitialized());
	if (Levels.Num() == 0 || Levels.Num() > MAX_STATIC_MESH_LODS)
	{
		return false;
	}
	for (const FLevel& Level : Levels)
	{
		if (Level.Points.Num() == 0 || Level.Corners.Num() < 3 || Level.Corners.Num() % 3 != 0 || Level.Sections.Num() == 0)
		{
			return false;
		}
		for (const TArray<FVector2f>& Channel : Level.MoreUvs)
		{
			if (Channel.Num() != Level.Points.Num() || Level.MoreUvs.Num() > 7) // (Unreal keeps eight pairs a point at most)
			{
				return false;
			}
		}
	}
	// (from here on as UStaticMesh::BuildFromMeshDescriptions does with bFastBuild, no commit and no simple collision, step
	// by step, Unreal 5.8's: were one of its steps to change with a new Unreal, this is where it would be followed)
	Made.NeverStream = true;
	Made.bDoFastBuild = true;
	Made.SetRenderData(MakeUnique<FStaticMeshRenderData>());
	FStaticMeshRenderData& Drawn = *Made.GetRenderData();
	Drawn.AllocateLODResources(Levels.Num());
	for (int32 L = 0; L < Levels.Num(); ++L)
	{
		Drawn.LODResources[L].IndexBuffer.TrySetAllowCPUAccess(Made.bAllowCPUAccess);
		Fill(Drawn.LODResources[L], Levels[L]);
	}
	bool bRays = Made.bSupportRayTracing;
#if !WITH_EDITOR
	bRays = bRays && IsRayTracingAllowed();
#endif
	if (bRays)
	{
		Drawn.InitializeRayTracingRepresentationFromRenderingLODs();
	}
	Made.InitResources();
	Drawn.Bounds = BoundsOf(Levels[0]);
	Made.CalculateExtendedBounds();
	for (int32 L = 0; L < Levels.Num(); ++L)
	{
		Drawn.ScreenSize[L].Default = FMath::Pow(0.75f, static_cast<float>(L));
	}
	Made.CreateBodySetup();
	if (UBodySetup* Body = Made.GetBodySetup())
	{
		Body->InvalidatePhysicsData();
	}
#if WITH_EDITOR
	for (int32 L = 0; L < Levels.Num(); ++L)
	{
		const FStaticMeshLODResources& Level = Drawn.LODResources[L];
		for (int32 S = 0; S < Level.Sections.Num(); ++S)
		{
			FMeshSectionInfo Info;
			Info.MaterialIndex = Level.Sections[S].MaterialIndex;
			Info.bEnableCollision = Level.Sections[S].bEnableCollision;
			Info.bCastShadow = Level.Sections[S].bCastShadow;
			Made.GetSectionInfoMap().Set(L, S, Info);
		}
	}
#endif
	return true;
}
