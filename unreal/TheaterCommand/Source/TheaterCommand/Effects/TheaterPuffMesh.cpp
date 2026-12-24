#include "Effects/TheaterPuffMesh.h"

#include "DynamicMeshBuilder.h"
#include "Engine/Engine.h"
#include "LocalVertexFactory.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveUniformShaderParametersBuilder.h"
#include "PrimitiveViewRelevance.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "StaticMeshResources.h"

#include <atomic>

namespace
{
	constexpr int32 FilmsAPoint = 4; // (the texture places of a procedural mesh's point)

	/**
	 * The kit's mesh on the drawing thread, fed the lean way: every section of the component in one set of buffers, in
	 * the same formats and through the same vertex factory as the procedural mesh's own proxy, drawn in one piece as far as
	 * the last frame holds puffs.
	 */
	class FTheaterPuffProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		/** On the game thread. The sections are all alike, and there is at least one (UTheaterPuffMesh::CreateSceneProxy asks). */
		FTheaterPuffProxy(UTheaterPuffMesh* Component, const FTheaterPuffFrameRef& InFirst, int32 PuffsASection)
			: FPrimitiveSceneProxy(Component)
			, VertexFactory(GetScene().GetFeatureLevel(), "FTheaterPuffProxy")
			, MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform()))
			, First(InFirst)
		{
			const int32 Sections = Component->GetNumSections();
			const FProcMeshSection& Alike = *Component->GetProcMeshSection(0);
			const int32 Points = Alike.ProcVertexBuffer.Num();
			PointsAPuff = Points / PuffsASection;
			CornersAPuff = Alike.ProcIndexBuffer.Num() / PuffsASection;
			Room = Sections * PuffsASection;

			// The points: their places and colours come with the frames; the rest is written here for good, turned into
			// the chip's format as the procedural mesh's proxy does it.
			TArray<FDynamicMeshVertex> Vertices;
			Vertices.SetNumUninitialized(Sections * Points);
			IndexBuffer.Indices.Reserve(Sections * Alike.ProcIndexBuffer.Num());
			for (int32 Section = 0; Section < Sections; ++Section)
			{
				const uint32 Base = static_cast<uint32>(Section * Points);
				for (int32 Point = 0; Point < Points; ++Point)
				{
					const FProcMeshVertex& From = Alike.ProcVertexBuffer[Point];
					FDynamicMeshVertex& To = Vertices[static_cast<int32>(Base) + Point];
					To.Position = FVector3f(From.Position);
					To.Color = From.Color;
					To.TextureCoordinate[0] = FVector2f(From.UV0); // (where the picture lies on a puff's points)
					for (int32 Which = 1; Which < MAX_STATIC_TEXCOORDS; ++Which)
					{
						To.TextureCoordinate[Which] = FVector2f::ZeroVector; // (and what it shows: nothing, until a frame says so)
					}
					To.TangentX = FVector3f(From.Tangent.TangentX);
					To.TangentZ = FVector3f(From.Normal);
					To.TangentZ.Vector.W = From.Tangent.bFlipTangentY ? -127 : 127;
				}
				for (const uint32 Corner : Alike.ProcIndexBuffer)
				{
					IndexBuffer.Indices.Add(Base + Corner);
				}
			}
			VertexBuffers.InitFromDynamicVertex(&VertexFactory, Vertices, FilmsAPoint);
			BeginInitResource(&VertexBuffers.PositionVertexBuffer);
			BeginInitResource(&VertexBuffers.StaticMeshVertexBuffer);
			BeginInitResource(&VertexBuffers.ColorVertexBuffer);
			BeginInitResource(&IndexBuffer);
			BeginInitResource(&VertexFactory);

			Material = Component->GetMaterial(0); // (one ink for every section: FBattleEffects hangs it so)
			if (!Material)
			{
				Material = UMaterial::GetDefaultMaterial(MD_Surface);
			}
		}

		virtual ~FTheaterPuffProxy() override
		{
			VertexBuffers.PositionVertexBuffer.ReleaseResource();
			VertexBuffers.StaticMeshVertexBuffer.ReleaseResource();
			VertexBuffers.ColorVertexBuffer.ReleaseResource();
			IndexBuffer.ReleaseResource();
			VertexFactory.ReleaseResource();
		}

		/** On the drawing thread, after the buffers were made and before the first picture: the frame that stood when this
		 * proxy was made (a new material, or the mesh shown again, between two frames of the kit). */
		virtual void CreateRenderThreadResources(FRHICommandListBase& RHICmdList) override
		{
			if (First.IsValid())
			{
				Take(RHICmdList, *First);
				First.Reset();
			}
		}

		/** On the drawing thread: these puffs from now on. */
		void Take(FRHICommandListBase& RHICmdList, const FTheaterPuffFrame& Frame)
		{
			Puffs = FMath::Min(Frame.Puffs, Room);
			if (Puffs <= 0)
			{
				return;
			}
			// (only as far as there are puffs. What lies past them in a buffer is whatever the chip's driver left there, so
			// nothing past them is ever drawn: GetDynamicMeshElements goes by Puffs)
			const uint32 Points = static_cast<uint32>(Puffs * PointsAPuff);
			Write(RHICmdList, VertexBuffers.PositionVertexBuffer.VertexBufferRHI, Frame.Places.GetData(), Points * sizeof(FVector3f));
			Write(RHICmdList, VertexBuffers.ColorVertexBuffer.VertexBufferRHI, Frame.Colours.GetData(), Points * sizeof(FColor));
			FStaticMeshVertexBuffer& Spots = VertexBuffers.StaticMeshVertexBuffer;
			if (Frame.Films.Num() > 0)
			{
				Write(RHICmdList, Spots.TexCoordVertexBuffer.VertexBufferRHI, Frame.Films.GetData(), Points * FilmsAPoint * sizeof(FVector2DHalf));
				bFilmed = true;
			}
			else if (bFilmed)
			{
				// (the last picture has gone out: the whole room's plain ones again, once)
				Write(RHICmdList, Spots.TexCoordVertexBuffer.VertexBufferRHI, Spots.GetTexCoordData(), static_cast<uint32>(Spots.GetTexCoordSize()));
				bFilmed = false;
			}
		}

		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			if (Puffs <= 0)
			{
				return;
			}
			const bool bWireframe = AllowDebugViewmodes() && ViewFamily.EngineShowFlags.Wireframe;
			const FMaterialRenderProxy* Ink = Material->GetRenderProxy();
			if (bWireframe)
			{
				FColoredMaterialRenderProxy* Lines = new FColoredMaterialRenderProxy(GEngine->WireframeMaterial ? GEngine->WireframeMaterial->GetRenderProxy() : nullptr, FLinearColor(0.0f, 0.5f, 1.0f));
				Collector.RegisterOneFrameMaterialProxy(Lines);
				Ink = Lines;
			}
			for (int32 View = 0; View < Views.Num(); ++View)
			{
				if (!(VisibilityMap & (1u << View)))
				{
					continue;
				}
				// (the batch the procedural mesh's proxy makes for each section, once for them all)
				FMeshBatch& Mesh = Collector.AllocateMesh();
				FMeshBatchElement& Element = Mesh.Elements[0];
				FDynamicPrimitiveUniformBuffer& Uniforms = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
				FPrimitiveUniformShaderParametersBuilder Builder;
				BuildUniformShaderParameters(Builder);
				Uniforms.Set(Collector.GetRHICommandList(), Builder);
				Element.PrimitiveUniformBufferResource = &Uniforms.UniformBuffer;
				Element.IndexBuffer = &IndexBuffer;
				Element.FirstIndex = 0;
				Element.NumPrimitives = static_cast<uint32>(Puffs * CornersAPuff / 3);
				Element.MinVertexIndex = 0;
				Element.MaxVertexIndex = static_cast<uint32>(Puffs * PointsAPuff - 1);
				Mesh.bWireframe = bWireframe;
				Mesh.VertexFactory = &VertexFactory;
				Mesh.MaterialRenderProxy = Ink;
				Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
				Mesh.Type = PT_TriangleList;
				Mesh.DepthPriorityGroup = SDPG_World;
				Mesh.bCanApplyViewModeOverrides = false;
				Collector.AddMesh(View, Mesh);
			}
		}

		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
		{
			// (the procedural mesh's own)
			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = IsShown(View);
			Result.bShadowRelevance = IsShadowCast(View);
			Result.bDynamicRelevance = true;
			Result.bRenderInMainPass = ShouldRenderInMainPass();
			Result.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask();
			Result.bRenderCustomDepth = ShouldRenderCustomDepth();
			Result.bTranslucentSelfShadow = bCastVolumetricTranslucentShadow;
			MaterialRelevance.SetPrimitiveViewRelevance(Result);
			Result.bVelocityRelevance = DrawsVelocity() && Result.bOpaque && Result.bRenderInMainPass;
			return Result;
		}

		virtual bool CanBeOccluded() const override
		{
			return !MaterialRelevance.bDisableDepthTest;
		}

		virtual uint32 GetMemoryFootprint() const override
		{
			return static_cast<uint32>(sizeof(*this) + GetAllocatedSize());
		}

	private:
		static void Write(FRHICommandListBase& RHICmdList, FRHIBuffer* Buffer, const void* From, uint32 Bytes)
		{
			void* To = RHICmdList.LockBuffer(Buffer, 0, Bytes, RLM_WriteOnly);
			FMemory::Memcpy(To, From, Bytes);
			RHICmdList.UnlockBuffer(Buffer);
		}

		FStaticMeshVertexBuffers VertexBuffers;
		FDynamicMeshIndexBuffer32 IndexBuffer;
		FLocalVertexFactory VertexFactory;
		UMaterialInterface* Material = nullptr;
		FMaterialRelevance MaterialRelevance;
		FTheaterPuffFrameRef First;
		int32 PointsAPuff = 0;
		int32 CornersAPuff = 0;
		int32 Room = 0; // (puffs)
		int32 Puffs = 0; // (the drawing thread's, as the next: how many the buffers hold now)
		bool bFilmed = false; // (the texture places are a frame's, not the plain ones)
	};
}

void FTheaterPuffFrame::Open(int32 InPuffs, int32 PointsAPuff, bool bFilmed)
{
	Puffs = FMath::Max(InPuffs, 0);
	const int32 Points = Puffs * PointsAPuff;
	// (emptied first, so that a frame that must grow does not carry its old points over)
	Places.Reset();
	Places.SetNumUninitialized(Points, EAllowShrinking::No);
	Colours.Reset();
	Colours.SetNumUninitialized(Points, EAllowShrinking::No);
	Films.Reset();
	Films.SetNumUninitialized(bFilmed ? Points * FilmsAPoint : 0, EAllowShrinking::No);
}

FTheaterPuffFrameRef UTheaterPuffMesh::Spare()
{
	for (const FTheaterPuffFrameRef& Frame : Frames)
	{
		if (Frame.IsUnique())
		{
			// (the drawing thread let go of it: all it read there comes before what is written here now)
			std::atomic_thread_fence(std::memory_order_acquire);
			return Frame;
		}
	}
	return Frames.Add_GetRef(MakeShared<FTheaterPuffFrame, ESPMode::ThreadSafe>());
}

void UTheaterPuffMesh::Send(const FTheaterPuffFrameRef& Frame, const FBox& Round, int32 InPuffsASection)
{
	check(IsInGameThread() && Frame.IsValid());
	const bool bNew = !Last.IsValid();
	Last = Frame;
	LastRound = Round;
	PuffsASection = InPuffsASection;
	if (bNew)
	{
		MarkRenderStateDirty(); // (another proxy: it takes this frame as it is made)
	}
	else if (SceneProxy && bLeanProxy && !IsRenderStateDirty())
	{
		FTheaterPuffProxy* Proxy = static_cast<FTheaterPuffProxy*>(SceneProxy);
		ENQUEUE_RENDER_COMMAND(TheaterPuffFrame)([Proxy, Frame](FRHICommandListImmediate& RHICmdList)
		{
			Proxy->Take(RHICmdList, *Frame);
		});
	}
	// (as the procedural mesh after an update of a section)
	UpdateBounds();
	MarkRenderTransformDirty();
}

void UTheaterPuffMesh::Plain()
{
	if (!Last.IsValid())
	{
		return;
	}
	Last.Reset();
	Frames.Reset();
	UpdateBounds();
	MarkRenderStateDirty();
}

void UTheaterPuffMesh::SetMeshSectionVisible(int32 Section, bool bShow)
{
	if (!bLeanProxy)
	{
		Super::SetMeshSectionVisible(Section, bShow);
	}
	else if (FProcMeshSection* Held = GetProcMeshSection(Section))
	{
		Held->bSectionVisible = bShow; // (the sections' own proxy reads it as it is made)
	}
}

FPrimitiveSceneProxy* UTheaterPuffMesh::CreateSceneProxy()
{
	const FProcMeshSection* Alike = Last.IsValid() && GetNumSections() > 0 ? GetProcMeshSection(0) : nullptr;
	bLeanProxy = Alike && PuffsASection > 0 && Alike->ProcVertexBuffer.Num() >= PuffsASection && Alike->ProcIndexBuffer.Num() >= PuffsASection * 3;
	if (!bLeanProxy)
	{
		return Super::CreateSceneProxy();
	}
	return new FTheaterPuffProxy(this, Last, PuffsASection);
}

FBoxSphereBounds UTheaterPuffMesh::CalcBounds(const FTransform& LocalToWorld) const
{
	if (!Last.IsValid())
	{
		return Super::CalcBounds(LocalToWorld);
	}
	// (the procedural mesh's own sum, on the frame's box)
	const FBoxSphereBounds Local = LastRound.IsValid ? FBoxSphereBounds(LastRound) : FBoxSphereBounds(FVector::ZeroVector, FVector::ZeroVector, 0.0);
	FBoxSphereBounds Made(Local.TransformBy(LocalToWorld));
	Made.BoxExtent *= BoundsScale;
	Made.SphereRadius *= BoundsScale;
	return Made;
}
