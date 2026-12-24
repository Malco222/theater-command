#include "Battle/LandTrackMesh.h"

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
#include <memory>
#include <vector>

namespace
{
	constexpr int32 SpotsAPoint = 4; // (the texture places of a procedural mesh's point)

	/** The track on the drawing thread, sent the lean way: a set of buffers a section, in the same formats and through the
	 * same vertex factory as the procedural mesh's own proxy; of the first one, the places are written again as they come. */
	class FLandTrackProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		/** On the game thread. Now: the first section's places, one for each of its points (ULandTrackMesh::CreateSceneProxy
		 * asks). */
		FLandTrackProxy(ULandTrackMesh* Component, const TArray<FVector3f>& Now)
			: FPrimitiveSceneProxy(Component)
			, MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform()))
		{
			for (int32 Section = 0; Section < Component->GetNumSections(); ++Section)
			{
				Pieces.push_back(std::make_unique<FPiece>(GetScene().GetFeatureLevel()));
				FPiece& Piece = *Pieces.back();
				const FProcMeshSection& From = *Component->GetProcMeshSection(Section);
				Piece.bShown = From.bSectionVisible;
				if (From.ProcIndexBuffer.Num() == 0 || From.ProcVertexBuffer.Num() == 0)
				{
					continue; // (an empty one: no buffers, and nothing drawn)
				}
				// (each point turned into the chip's format as the procedural mesh's proxy does it)
				TArray<FDynamicMeshVertex> Vertices;
				Vertices.SetNumUninitialized(From.ProcVertexBuffer.Num());
				for (int32 Point = 0; Point < Vertices.Num(); ++Point)
				{
					const FProcMeshVertex& Was = From.ProcVertexBuffer[Point];
					FDynamicMeshVertex& To = Vertices[Point];
					To.Position = Section == 0 ? Now[Point] : FVector3f(Was.Position);
					To.Color = Was.Color;
					To.TextureCoordinate[0] = FVector2f(Was.UV0);
					To.TextureCoordinate[1] = FVector2f(Was.UV1);
					To.TextureCoordinate[2] = FVector2f(Was.UV2);
					To.TextureCoordinate[3] = FVector2f(Was.UV3);
					for (int32 Which = SpotsAPoint; Which < MAX_STATIC_TEXCOORDS; ++Which)
					{
						To.TextureCoordinate[Which] = FVector2f::ZeroVector;
					}
					To.TangentX = FVector3f(Was.Tangent.TangentX);
					To.TangentZ = FVector3f(Was.Normal);
					To.TangentZ.Vector.W = Was.Tangent.bFlipTangentY ? -127 : 127;
				}
				Piece.Corners.Indices = From.ProcIndexBuffer;
				Piece.Points = Vertices.Num();
				Piece.Buffers.InitFromDynamicVertex(&Piece.Factory, Vertices, SpotsAPoint);
				BeginInitResource(&Piece.Buffers.PositionVertexBuffer);
				BeginInitResource(&Piece.Buffers.StaticMeshVertexBuffer);
				BeginInitResource(&Piece.Buffers.ColorVertexBuffer);
				BeginInitResource(&Piece.Corners);
				BeginInitResource(&Piece.Factory);
				Piece.Ink = Component->GetMaterial(Section);
				if (!Piece.Ink)
				{
					Piece.Ink = UMaterial::GetDefaultMaterial(MD_Surface);
				}
			}
		}

		virtual ~FLandTrackProxy() override
		{
			for (const std::unique_ptr<FPiece>& Piece : Pieces)
			{
				Piece->Buffers.PositionVertexBuffer.ReleaseResource();
				Piece->Buffers.StaticMeshVertexBuffer.ReleaseResource();
				Piece->Buffers.ColorVertexBuffer.ReleaseResource();
				Piece->Corners.ReleaseResource();
				Piece->Factory.ReleaseResource();
			}
		}

		/** On the drawing thread: the first section's points from now on. */
		void Take(FRHICommandListBase& RHICmdList, const TArray<FVector3f>& Places)
		{
			FPiece& Piece = *Pieces.front();
			if (Piece.Points == 0 || Places.Num() != Piece.Points)
			{
				return;
			}
			const uint32 Bytes = static_cast<uint32>(Places.Num()) * sizeof(FVector3f);
			FRHIBuffer* Buffer = Piece.Buffers.PositionVertexBuffer.VertexBufferRHI;
			void* To = RHICmdList.LockBuffer(Buffer, 0, Bytes, RLM_WriteOnly);
			FMemory::Memcpy(To, Places.GetData(), Bytes);
			RHICmdList.UnlockBuffer(Buffer);
		}

		/** On the drawing thread. */
		void Show(int32 Section, bool bShow)
		{
			if (static_cast<size_t>(Section) < Pieces.size())
			{
				Pieces[static_cast<size_t>(Section)]->bShown = bShow;
			}
		}

		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			const bool bWireframe = AllowDebugViewmodes() && ViewFamily.EngineShowFlags.Wireframe;
			FColoredMaterialRenderProxy* Lines = nullptr;
			if (bWireframe)
			{
				Lines = new FColoredMaterialRenderProxy(GEngine->WireframeMaterial ? GEngine->WireframeMaterial->GetRenderProxy() : nullptr, FLinearColor(0.0f, 0.5f, 1.0f));
				Collector.RegisterOneFrameMaterialProxy(Lines);
			}
			for (const std::unique_ptr<FPiece>& Piece : Pieces)
			{
				if (!Piece->bShown || Piece->Points == 0)
				{
					continue;
				}
				for (int32 View = 0; View < Views.Num(); ++View)
				{
					if (!(VisibilityMap & (1u << View)))
					{
						continue;
					}
					// (the batch the procedural mesh's proxy makes for each section)
					FMeshBatch& Mesh = Collector.AllocateMesh();
					FMeshBatchElement& Element = Mesh.Elements[0];
					FDynamicPrimitiveUniformBuffer& Uniforms = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
					FPrimitiveUniformShaderParametersBuilder Builder;
					BuildUniformShaderParameters(Builder);
					Uniforms.Set(Collector.GetRHICommandList(), Builder);
					Element.PrimitiveUniformBufferResource = &Uniforms.UniformBuffer;
					Element.IndexBuffer = &Piece->Corners;
					Element.FirstIndex = 0;
					Element.NumPrimitives = static_cast<uint32>(Piece->Corners.Indices.Num() / 3);
					Element.MinVertexIndex = 0;
					Element.MaxVertexIndex = static_cast<uint32>(Piece->Points - 1);
					Mesh.bWireframe = bWireframe;
					Mesh.VertexFactory = &Piece->Factory;
					Mesh.MaterialRenderProxy = Lines ? Lines : Piece->Ink->GetRenderProxy();
					Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
					Mesh.Type = PT_TriangleList;
					Mesh.DepthPriorityGroup = SDPG_World;
					Mesh.bCanApplyViewModeOverrides = false;
					Collector.AddMesh(View, Mesh);
				}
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
		struct FPiece
		{
			explicit FPiece(ERHIFeatureLevel::Type Level)
				: Factory(Level, "FLandTrackProxy")
			{
			}

			FStaticMeshVertexBuffers Buffers;
			FDynamicMeshIndexBuffer32 Corners;
			FLocalVertexFactory Factory;
			UMaterialInterface* Ink = nullptr;
			int32 Points = 0;
			bool bShown = true; // (the drawing thread's, once the proxy is made)
		};

		std::vector<std::unique_ptr<FPiece>> Pieces; // (one a section, in the component's order)
		FMaterialRelevance MaterialRelevance;
	};
}

FLandTrackPlaces ULandTrackMesh::Spare(TArray<FLandTrackPlaces>& Pool, int32 Points)
{
	FLandTrackPlaces Found;
	for (const FLandTrackPlaces& Each : Pool)
	{
		if (Each.IsUnique())
		{
			// (the drawing thread let go of it: all it read there comes before what is written here now)
			std::atomic_thread_fence(std::memory_order_acquire);
			Found = Each;
			break;
		}
	}
	if (!Found.IsValid())
	{
		Found = Pool.Add_GetRef(MakeShared<TArray<FVector3f>, ESPMode::ThreadSafe>());
	}
	// (emptied first, so that places that must grow do not carry the old ones over)
	Found->Reset();
	Found->SetNumUninitialized(Points, EAllowShrinking::No);
	return Found;
}

bool ULandTrackMesh::Takes(int32 Points)
{
	const FProcMeshSection* Near = GetNumSections() > 0 ? GetProcMeshSection(0) : nullptr;
	return Near && Points > 0 && Near->ProcVertexBuffer.Num() == Points;
}

void ULandTrackMesh::Send(const FLandTrackPlaces& Places, const FBox& Round)
{
	check(IsInGameThread() && Places.IsValid() && Takes(Places->Num()));
	const bool bNew = !Last.IsValid();
	Last = Places;
	LastRound = Round;
	for (int32 Section = 1; Section < GetNumSections(); ++Section)
	{
		LastRound += GetProcMeshSection(Section)->SectionLocalBox;
	}
	if (bNew)
	{
		MarkRenderStateDirty(); // (another proxy: it takes these places as it is made)
	}
	else if (SceneProxy && bLeanProxy && !IsRenderStateDirty())
	{
		FLandTrackProxy* Proxy = static_cast<FLandTrackProxy*>(SceneProxy);
		ENQUEUE_RENDER_COMMAND(LandTrackPlaces)([Proxy, Places](FRHICommandListImmediate& RHICmdList)
		{
			Proxy->Take(RHICmdList, *Places);
		});
	}
	// (as the procedural mesh after an update of a section)
	UpdateBounds();
	MarkRenderTransformDirty();
}

void ULandTrackMesh::Plain()
{
	if (!Last.IsValid())
	{
		return;
	}
	// (the first section never saw the places sent lately: they are laid in it now, and its box with them. The procedural
	// mesh leaves its proxy alone while another is about to be made)
	TArray<FVector> Points;
	Points.Reserve(Last->Num());
	for (const FVector3f& Place : *Last)
	{
		Points.Add(FVector(Place));
	}
	Last.Reset();
	MarkRenderStateDirty();
	UpdateMeshSection(0, Points, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

void ULandTrackMesh::SetMeshSectionVisible(int32 Section, bool bShow)
{
	if (!bLeanProxy)
	{
		Super::SetMeshSectionVisible(Section, bShow);
		return;
	}
	if (FProcMeshSection* Held = GetProcMeshSection(Section))
	{
		Held->bSectionVisible = bShow; // (a proxy made after this reads it)
		if (SceneProxy && !IsRenderStateDirty())
		{
			FLandTrackProxy* Proxy = static_cast<FLandTrackProxy*>(SceneProxy);
			ENQUEUE_RENDER_COMMAND(LandTrackShow)([Proxy, Section, bShow](FRHICommandListImmediate&)
			{
				Proxy->Show(Section, bShow);
			});
		}
	}
}

FPrimitiveSceneProxy* ULandTrackMesh::CreateSceneProxy()
{
	bLeanProxy = Last.IsValid() && Takes(Last->Num());
	if (!bLeanProxy)
	{
		return Super::CreateSceneProxy();
	}
	return new FLandTrackProxy(this, *Last);
}

FBoxSphereBounds ULandTrackMesh::CalcBounds(const FTransform& LocalToWorld) const
{
	if (!Last.IsValid())
	{
		return Super::CalcBounds(LocalToWorld);
	}
	// (the procedural mesh's own sum, on the box round the places)
	const FBoxSphereBounds Local = LastRound.IsValid ? FBoxSphereBounds(LastRound) : FBoxSphereBounds(FVector::ZeroVector, FVector::ZeroVector, 0.0);
	FBoxSphereBounds Made(Local.TransformBy(LocalToWorld));
	Made.BoxExtent *= BoundsScale;
	Made.SphereRadius *= BoundsScale;
	return Made;
}
