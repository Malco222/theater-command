#include "Battle/SeaFoamMesh.h"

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
	/** So many and a quarter more, in whole steps: a ship more, or one that comes nearer the eye, is no new buffer. */
	int32 RoomFor(int32 Wanted)
	{
		constexpr int32 Step = 4096;
		return (Wanted + Wanted / 4 + Step - 1) / Step * Step;
	}

	/** The asides told, for so many points: a list of another length the procedural mesh would leave out. */
	TArray<FVector2D>& AsMany(TArray<FVector2D>& Asides, int32 Points)
	{
		if (Asides.Num() > 0)
		{
			Asides.SetNumZeroed(Points);
		}
		return Asides;
	}

	/**
	 * The foam on the drawing thread, fed the lean way: one set of buffers in the same formats and through the same vertex
	 * factory as the procedural mesh's own proxy, drawn as far as the last frame goes.
	 */
	class FSeaFoamProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		/** On the game thread. */
		FSeaFoamProxy(USeaFoamMesh* Component, const FSeaFoamFrameRef& InFirst, int32 InPoints, int32 InCorners)
			: FPrimitiveSceneProxy(Component)
			, VertexFactory(GetScene().GetFeatureLevel(), "FSeaFoamProxy")
			, MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform()))
			, First(InFirst)
			, RoomPoints(InPoints)
			, RoomCorners(InCorners)
		{
			// The places, colours and texture places come with the frames. Which way a point faces is written here for good,
			// turned into the chip's format as the procedural mesh's proxy does it: straight up, as DrawMarks lays every one.
			const FProcMeshTangent Along;
			TArray<FDynamicMeshVertex> Vertices;
			Vertices.SetNumUninitialized(RoomPoints);
			for (FDynamicMeshVertex& To : Vertices)
			{
				To.Position = FVector3f::ZeroVector;
				To.Color = FColor(0, 0, 0, 0);
				for (int32 Which = 0; Which < MAX_STATIC_TEXCOORDS; ++Which)
				{
					To.TextureCoordinate[Which] = FVector2f::ZeroVector;
				}
				To.TangentX = FVector3f(Along.TangentX);
				To.TangentZ = FVector3f(FVector::UpVector);
				To.TangentZ.Vector.W = Along.bFlipTangentY ? -127 : 127;
			}
			IndexBuffer.Indices.SetNumZeroed(RoomCorners);
			VertexBuffers.InitFromDynamicVertex(&VertexFactory, Vertices, FSeaFoamFrame::SpotsAPoint);
			BeginInitResource(&VertexBuffers.PositionVertexBuffer);
			BeginInitResource(&VertexBuffers.StaticMeshVertexBuffer);
			BeginInitResource(&VertexBuffers.ColorVertexBuffer);
			BeginInitResource(&IndexBuffer);
			BeginInitResource(&VertexFactory);

			Material = Component->GetMaterial(0);
			if (!Material)
			{
				Material = UMaterial::GetDefaultMaterial(MD_Surface);
			}
		}

		virtual ~FSeaFoamProxy() override
		{
			VertexBuffers.PositionVertexBuffer.ReleaseResource();
			VertexBuffers.StaticMeshVertexBuffer.ReleaseResource();
			VertexBuffers.ColorVertexBuffer.ReleaseResource();
			IndexBuffer.ReleaseResource();
			VertexFactory.ReleaseResource();
		}

		/** On the drawing thread, after the buffers were made and before the first picture: the frame that stood when this
		 * proxy was made. */
		virtual void CreateRenderThreadResources(FRHICommandListBase& RHICmdList) override
		{
			if (First.IsValid())
			{
				Take(RHICmdList, *First);
				First.Reset();
			}
		}

		/** On the drawing thread: this foam from now on. */
		void Take(FRHICommandListBase& RHICmdList, const FSeaFoamFrame& Frame)
		{
			const int32 Sent = Frame.Places.Num(), Listed = Frame.Corners.IsValid() ? Frame.Corners->Num() : 0;
			if (Sent == 0 || Listed == 0 || Sent > RoomPoints || Listed > RoomCorners)
			{
				Points = Corners = 0; // (more than there is room for never comes: USeaFoamMesh::Send makes another proxy first)
				return;
			}
			// (only as far as there is foam. What lies past it in a buffer is whatever the chip's driver left there, so nothing
			// past it is ever drawn: GetDynamicMeshElements goes by Points and Corners)
			Write(RHICmdList, VertexBuffers.PositionVertexBuffer.VertexBufferRHI, Frame.Places.GetData(), static_cast<uint32>(Sent) * sizeof(FVector3f));
			Write(RHICmdList, VertexBuffers.ColorVertexBuffer.VertexBufferRHI, Frame.Colours.GetData(), static_cast<uint32>(Sent) * sizeof(FColor));
			Write(RHICmdList, VertexBuffers.StaticMeshVertexBuffer.TexCoordVertexBuffer.VertexBufferRHI, Frame.Spots.GetData(), static_cast<uint32>(Sent * FSeaFoamFrame::SpotsAPoint) * sizeof(FVector2DHalf));
			if (Frame.Corners != Held)
			{
				Held = Frame.Corners;
				Write(RHICmdList, IndexBuffer.IndexBufferRHI, Held->GetData(), static_cast<uint32>(Listed) * sizeof(int32));
			}
			Points = Sent;
			Corners = Listed;
		}

		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			if (Corners <= 0)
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
				// (the batch the procedural mesh's proxy makes for its section)
				FMeshBatch& Mesh = Collector.AllocateMesh();
				FMeshBatchElement& Element = Mesh.Elements[0];
				FDynamicPrimitiveUniformBuffer& Uniforms = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
				FPrimitiveUniformShaderParametersBuilder Builder;
				BuildUniformShaderParameters(Builder);
				Uniforms.Set(Collector.GetRHICommandList(), Builder);
				Element.PrimitiveUniformBufferResource = &Uniforms.UniformBuffer;
				Element.IndexBuffer = &IndexBuffer;
				Element.FirstIndex = 0;
				Element.NumPrimitives = static_cast<uint32>(Corners / 3);
				Element.MinVertexIndex = 0;
				Element.MaxVertexIndex = static_cast<uint32>(Points - 1);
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
		FSeaFoamFrameRef First;
		FSeaFoamCorners Held; // (the drawing thread's, as the next two: the corners the buffer holds now)
		int32 Points = 0, Corners = 0;
		int32 RoomPoints = 0, RoomCorners = 0;
	};
}

void FSeaFoamFrame::Open(int32 Points)
{
	// (emptied first, so that a frame that must grow does not carry its old points over)
	Places.Reset();
	Places.SetNumUninitialized(Points, EAllowShrinking::No);
	Colours.Reset();
	Colours.SetNumUninitialized(Points, EAllowShrinking::No);
	Spots.Reset();
	Spots.SetNumUninitialized(Points * SpotsAPoint, EAllowShrinking::No);
	Corners.Reset();
	Round = FBox(ForceInit);
}

FSeaFoamFrameRef USeaFoamMesh::Spare()
{
	for (const FSeaFoamFrameRef& Frame : Frames)
	{
		if (Frame.IsUnique())
		{
			// (the drawing thread let go of it: all it read there comes before what is written here now)
			std::atomic_thread_fence(std::memory_order_acquire);
			return Frame;
		}
	}
	return Frames.Add_GetRef(MakeShared<FSeaFoamFrame, ESPMode::ThreadSafe>());
}

void USeaFoamMesh::Send(const FSeaFoamFrameRef& Frame)
{
	check(IsInGameThread() && Frame.IsValid() && Takes());
	const int32 Points = Frame->Places.Num(), Corners = Frame->Corners.IsValid() ? Frame->Corners->Num() : 0;
	const bool bNew = !Last.IsValid(), bLarger = Points > RoomPoints || Corners > RoomCorners;
	Last = Frame;
	if (bLarger)
	{
		RoomPoints = FMath::Max(RoomPoints, RoomFor(Points));
		RoomCorners = FMath::Max(RoomCorners, RoomFor(Corners));
	}
	if (bNew || bLarger)
	{
		MarkRenderStateDirty(); // (another proxy: it takes this frame as it is made)
	}
	else if (SceneProxy && bLeanProxy && !IsRenderStateDirty())
	{
		FSeaFoamProxy* Proxy = static_cast<FSeaFoamProxy*>(SceneProxy);
		ENQUEUE_RENDER_COMMAND(SeaFoamFrame)([Proxy, Frame](FRHICommandListImmediate& RHICmdList)
		{
			Proxy->Take(RHICmdList, *Frame);
		});
	}
	// (as the procedural mesh after an update of a section)
	UpdateBounds();
	MarkRenderTransformDirty();
}

void USeaFoamMesh::Plain()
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

void USeaFoamMesh::CreateMeshSection(int32 Section, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& Spots, const TArray<FColor>& Colours, const TArray<FProcMeshTangent>& Tangents, bool bCollision)
{
	Plain();
	Super::CreateMeshSection(Section, Points, Triangles, Normals, Spots, AsMany(Asides, Points.Num()), TArray<FVector2D>(), TArray<FVector2D>(), Colours, Tangents, bCollision);
	Asides.Reset();
}

void USeaFoamMesh::ClearMeshSection(int32 Section)
{
	Plain();
	Super::ClearMeshSection(Section);
}

FPrimitiveSceneProxy* USeaFoamMesh::CreateSceneProxy()
{
	bLeanProxy = Last.IsValid() && RoomPoints > 0 && RoomCorners > 0;
	if (!bLeanProxy)
	{
		return Super::CreateSceneProxy();
	}
	return new FSeaFoamProxy(this, Last, RoomPoints, RoomCorners);
}

FBoxSphereBounds USeaFoamMesh::CalcBounds(const FTransform& LocalToWorld) const
{
	if (!Last.IsValid())
	{
		return Super::CalcBounds(LocalToWorld);
	}
	// (the procedural mesh's own sum, on the frame's box)
	const FBoxSphereBounds Local = Last->Round.IsValid ? FBoxSphereBounds(Last->Round) : FBoxSphereBounds(FVector::ZeroVector, FVector::ZeroVector, 0.0);
	FBoxSphereBounds Made(Local.TransformBy(LocalToWorld));
	Made.BoxExtent *= BoundsScale;
	Made.SphereRadius *= BoundsScale;
	return Made;
}
