#pragma once

// The engine's stand-ins for the sea's foam sent the lean way (tc.Speed.LeanFoam, 26 December 2026), so that lean_foam_test.cpp
// builds the game's own Battle/SeaFoamMesh.cpp, and its own DrawMarks, LayFoam, LayFoamLean and SendFoam, with no engine and plays
// them. What DrawMarks needs comes from Tools/sea_waves/marks_shim.h. This adds what that file and its mesh touch: components
// that make their proxy again at a frame's end when their render state is dirty, a drawing thread that does what it was sent
// in the order it was sent, some frames late, the chip's buffers, and what a proxy hands over for a frame. Written from Unreal
// 5.8's ProceduralMeshComponent.cpp, PrimitiveSceneProxy.h and StaticMeshResources.h as the game's files use them, and to
// complain where the engine would fall over or draw rubbish: a buffer written to before the chip has it, past its end or off the
// drawing thread; and what lies in a buffer past the last writing is filled with rubbish, as the driver may leave it.
// It proves the files' own logic, not that they build on the Mac: that is the update manager's test build.

// (these two the engine has with more to them than marks_shim.h needs: they stand below)
#define UProceduralMeshComponent FMarksMesh
#define TSharedPtr TMarksSharedPtr
#include "../../sea_waves/marks_shim.h"
#undef UProceduralMeshComponent
#undef TSharedPtr

#include <atomic>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

using int8 = std::int8_t;
using SIZE_T = std::size_t;
#define UCLASS(...)
#define GENERATED_BODY() \
public: \
	using Super = UProceduralMeshComponent; \
private:
#define check(What) Stand::Check(static_cast<bool>(What), "check(" #What ")")

namespace Stand
{
	/** Which thread the code now running is on. */
	enum EThread { Game, Drawing };
	inline thread_local EThread Thread = Game;
	inline std::atomic<long long> Faults{ 0 };
	inline void Check(bool bHolds, const char* What)
	{
		if (!bHolds && Faults.fetch_add(1) < 20)
		{
			std::printf("  FAULT  %s\n", What);
		}
	}
}
inline bool IsInGameThread() { return Stand::Thread == Stand::Game; }

enum class ESPMode { NotThreadSafe, ThreadSafe };
template <class T, ESPMode Mode = ESPMode::ThreadSafe>
class TSharedPtr : public std::shared_ptr<T>
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::nullptr_t) {}
	TSharedPtr(std::shared_ptr<T> From) : std::shared_ptr<T>(std::move(From)) {}
	bool IsValid() const { return this->get() != nullptr; }
	bool IsUnique() const { return this->use_count() == 1; }
	void Reset() { this->reset(); }
};
template <class T, ESPMode Mode = ESPMode::ThreadSafe, class... A>
TSharedPtr<T, Mode> MakeShared(A&&... With)
{
	return TSharedPtr<T, Mode>(std::make_shared<T>(std::forward<A>(With)...));
}

// ---- numbers ----

enum EForceInit { ForceInit };
struct FVector2f
{
	float X = 0.0f, Y = 0.0f;
	FVector2f() = default;
	FVector2f(float InX, float InY) : X(InX), Y(InY) {}
	explicit FVector2f(const FVector2D& From) : X(static_cast<float>(From.X)), Y(static_cast<float>(From.Y)) {}
	static const FVector2f ZeroVector;
};
inline const FVector2f FVector2f::ZeroVector;
/** Two halves, each the nearest half to the float it was made from, as the chip's own turning has it. */
struct FVector2DHalf
{
	_Float16 X = 0, Y = 0;
	FVector2DHalf() = default;
	FVector2DHalf(const FVector2f& From) : X(static_cast<_Float16>(From.X)), Y(static_cast<_Float16>(From.Y)) {}
};
struct FVector3f
{
	float X = 0.0f, Y = 0.0f, Z = 0.0f;
	FVector3f() = default;
	explicit FVector3f(const FVector& From) : X(static_cast<float>(From.X)), Y(static_cast<float>(From.Y)), Z(static_cast<float>(From.Z)) {}
	static const FVector3f ZeroVector;
};
inline const FVector3f FVector3f::ZeroVector;
struct FBox
{
	FVector Min, Max;
	uint8 IsValid = 0;
	FBox() = default;
	explicit FBox(EForceInit) {}
	FBox& operator+=(const FVector& P)
	{
		Min = IsValid ? FVector(std::min(Min.X, P.X), std::min(Min.Y, P.Y), std::min(Min.Z, P.Z)) : P;
		Max = IsValid ? FVector(std::max(Max.X, P.X), std::max(Max.Y, P.Y), std::max(Max.Z, P.Z)) : P;
		IsValid = 1;
		return *this;
	}
	FBox& operator+=(const FBox& Other)
	{
		if (Other.IsValid)
		{
			*this += Other.Min;
			*this += Other.Max;
		}
		return *this;
	}
};
struct FTransform
{
	FVector Moved;
};
struct FBoxSphereBounds
{
	FVector Origin, BoxExtent;
	double SphereRadius = 0.0;
	FBoxSphereBounds() = default;
	FBoxSphereBounds(const FVector& InOrigin, const FVector& InExtent, double InRadius) : Origin(InOrigin), BoxExtent(InExtent), SphereRadius(InRadius) {}
	explicit FBoxSphereBounds(const FBox& Box) : Origin((Box.Min + Box.Max) * 0.5), BoxExtent((Box.Max - Box.Min) * 0.5)
	{
		SphereRadius = std::sqrt(BoxExtent.X * BoxExtent.X + BoxExtent.Y * BoxExtent.Y + BoxExtent.Z * BoxExtent.Z);
	}
	FBoxSphereBounds TransformBy(const FTransform& By) const { return FBoxSphereBounds(Origin + By.Moved, BoxExtent, SphereRadius); }
	bool operator==(const FBoxSphereBounds& B) const { return Origin == B.Origin && BoxExtent == B.BoxExtent && SphereRadius == B.SphereRadius; }
};
struct FLinearColor
{
	FLinearColor(float, float, float) {}
};
struct FPackedNormal
{
	struct
	{
		int8 X = 0, Y = 0, Z = 127, W = 127;
	} Vector;
	FPackedNormal& operator=(const FVector3f& From)
	{
		const auto Pack = [](float Part) { return static_cast<int8>(std::lround(std::fmin(std::fmax(Part, -1.0f), 1.0f) * 127.0f)); };
		Vector.X = Pack(From.X);
		Vector.Y = Pack(From.Y);
		Vector.Z = Pack(From.Z);
		Vector.W = 127;
		return *this;
	}
};
struct FMemory
{
	static void Memcpy(void* To, const void* From, SIZE_T Bytes) { std::memcpy(To, From, Bytes); }
};

// ---- the cores: ParallelFor over three workers and the thread that asks ----

enum class EParallelForFlags { None, Unbalanced };
class FStandCores
{
public:
	static FStandCores& Get()
	{
		static FStandCores One;
		return One;
	}
	void Do(int32 InCount, const std::function<void(int32)>& Job)
	{
		std::unique_lock<std::mutex> Lock(Gate);
		Count = InCount;
		Next = 0;
		Doing = &Job;
		Busy = static_cast<int>(Hands.size());
		++Round;
		Lock.unlock();
		Come.notify_all();
		Work(Job);
		Lock.lock();
		Done.wait(Lock, [this] { return Busy == 0; });
		Doing = nullptr;
	}
	std::atomic<long long> Elsewhere{ 0 }; // (jobs that another core than the asking one did)

private:
	FStandCores()
	{
		for (int K = 0; K < 3; ++K)
		{
			Hands.emplace_back([this] { Wait(); });
		}
	}
	~FStandCores()
	{
		{
			std::lock_guard<std::mutex> Lock(Gate);
			bEnd = true;
		}
		Come.notify_all();
		for (std::thread& Each : Hands)
		{
			Each.join();
		}
	}
	int32 Work(const std::function<void(int32)>& Job)
	{
		int32 Mine = 0;
		for (int32 K; (K = Next.fetch_add(1)) < Count; ++Mine)
		{
			Job(K);
		}
		return Mine;
	}
	void Wait()
	{
		int Seen = 0;
		std::unique_lock<std::mutex> Lock(Gate);
		for (;;)
		{
			Come.wait(Lock, [&] { return bEnd || Round != Seen; });
			if (bEnd)
			{
				return;
			}
			Seen = Round;
			const std::function<void(int32)>& Job = *Doing;
			Lock.unlock();
			Elsewhere += Work(Job);
			Lock.lock();
			if (--Busy == 0)
			{
				Done.notify_one();
			}
		}
	}
	std::vector<std::thread> Hands;
	std::mutex Gate;
	std::condition_variable Come, Done;
	const std::function<void(int32)>* Doing = nullptr;
	std::atomic<int32> Next{ 0 };
	int32 Count = 0;
	int Busy = 0, Round = 0;
	bool bEnd = false;
};
inline void ParallelFor(int32 Count, const std::function<void(int32)>& Job, EParallelForFlags) { FStandCores::Get().Do(Count, Job); }

// ---- the drawing thread, the chip's buffers ----

struct FRHIBuffer
{
	std::vector<unsigned char> Held;
	bool bLocked = false;
};
enum EResourceLockMode { RLM_WriteOnly };
struct FRHICommandListBase
{
	void* LockBuffer(FRHIBuffer* Buffer, uint32 Offset, uint32 Bytes, EResourceLockMode)
	{
		Stand::Check(Stand::Thread == Stand::Drawing && Buffer && !Buffer->bLocked && Offset == 0 && Bytes > 0 && Bytes <= Buffer->Held.size(), "a buffer written to that the chip does not hold, or past its end");
		std::fill(Buffer->Held.begin() + Bytes, Buffer->Held.end(), static_cast<unsigned char>(0xCD));
		Buffer->bLocked = true;
		return Buffer->Held.data();
	}
	void UnlockBuffer(FRHIBuffer* Buffer) { Buffer->bLocked = false; }
};
struct FRHICommandListImmediate : FRHICommandListBase
{
};
namespace Stand
{
	inline std::deque<std::function<void(FRHICommandListImmediate&)>> Orders;
	inline void Enqueue(std::function<void(FRHICommandListImmediate&)> Order) { Orders.push_back(std::move(Order)); }
	/** The drawing thread does what it was sent, as far as Left orders before the last. */
	inline void Pump(size_t Left)
	{
		Thread = Drawing;
		while (Orders.size() > Left)
		{
			const std::function<void(FRHICommandListImmediate&)> Order = std::move(Orders.front());
			Orders.pop_front();
			FRHICommandListImmediate Now;
			Order(Now);
		}
		Thread = Game;
	}
	inline int Held = 0; // (render resources that hold the chip's memory now)
}
#define ENQUEUE_RENDER_COMMAND(Name) Stand::Enqueue

class FRenderResource
{
public:
	virtual ~FRenderResource() { Stand::Check(!bHeld, "a buffer thrown away while the chip still holds it"); }
	void InitResource()
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a buffer made on the chip off the drawing thread");
		if (!bHeld)
		{
			bHeld = true;
			++Stand::Held;
			Make();
		}
	}
	void ReleaseResource()
	{
		Stand::Check(Stand::Thread == Stand::Drawing && bHeld, "a buffer let go off the drawing thread, or that was never made");
		bHeld = false;
		--Stand::Held;
	}
	virtual void Make() {}
	bool IsHeld() const { return bHeld; }

private:
	bool bHeld = false;
};
inline void BeginInitResource(FRenderResource* Resource)
{
	Stand::Enqueue([Resource](FRHICommandListImmediate&) { Resource->InitResource(); });
}
template <class T>
void StandSend(FRHIBuffer& To, const std::vector<T>& From)
{
	To.Held.resize(From.size() * sizeof(T));
	std::memcpy(To.Held.data(), From.data(), To.Held.size());
}

#define MAX_STATIC_TEXCOORDS 8
struct FDynamicMeshVertex
{
	FVector3f Position;
	FVector2f TextureCoordinate[MAX_STATIC_TEXCOORDS];
	FPackedNormal TangentX, TangentZ;
	FColor Color;
};
struct FPositionVertexBuffer : FRenderResource
{
	std::vector<FVector3f> Kept;
	FRHIBuffer OnTheChip;
	FRHIBuffer* VertexBufferRHI = nullptr;
	virtual void Make() override
	{
		StandSend(OnTheChip, Kept);
		VertexBufferRHI = &OnTheChip;
	}
};
struct FColorVertexBuffer : FRenderResource
{
	std::vector<FColor> Kept;
	FRHIBuffer OnTheChip;
	FRHIBuffer* VertexBufferRHI = nullptr;
	virtual void Make() override
	{
		StandSend(OnTheChip, Kept);
		VertexBufferRHI = &OnTheChip;
	}
};
struct FStaticMeshVertexBuffer : FRenderResource
{
	std::vector<FPackedNormal> KeptWays; // (two a point)
	std::vector<FVector2DHalf> KeptSpots;
	uint32 Each = 0;
	FRHIBuffer Ways;
	struct
	{
		FRHIBuffer OnTheChip;
		FRHIBuffer* VertexBufferRHI = nullptr;
	} TexCoordVertexBuffer;
	virtual void Make() override
	{
		StandSend(Ways, KeptWays);
		StandSend(TexCoordVertexBuffer.OnTheChip, KeptSpots);
		TexCoordVertexBuffer.VertexBufferRHI = &TexCoordVertexBuffer.OnTheChip;
	}
};
struct FIndexBuffer : FRenderResource
{
	FRHIBuffer OnTheChip;
	FRHIBuffer* IndexBufferRHI = nullptr;
};
struct FDynamicMeshIndexBuffer32 : FIndexBuffer
{
	struct FList
	{
		std::vector<uint32> D;
		void SetNumZeroed(int32 N) { D.assign(static_cast<size_t>(N), 0u); }
	} Indices;
	virtual void Make() override
	{
		StandSend(OnTheChip, Indices.D);
		IndexBufferRHI = &OnTheChip;
	}
};
namespace ERHIFeatureLevel
{
	enum Type { SM6 };
}
enum EShaderPlatform { SP_METAL };
struct FStaticMeshVertexBuffers;
struct FLocalVertexFactory : FRenderResource
{
	FLocalVertexFactory(ERHIFeatureLevel::Type, const char*) {}
	const FStaticMeshVertexBuffers* From = nullptr;
};
struct FStaticMeshVertexBuffers
{
	FPositionVertexBuffer PositionVertexBuffer;
	FStaticMeshVertexBuffer StaticMeshVertexBuffer;
	FColorVertexBuffer ColorVertexBuffer;
	/** As the engine's: the points copied into the three buffers here, and an order sent to the drawing thread that makes them on
	 * the chip and tells the factory where to read. (A proxy asks for each to be made once more, which does nothing then.) */
	void InitFromDynamicVertex(FLocalVertexFactory* Factory, TArray<FDynamicMeshVertex>& Vertices, uint32 NumTexCoords)
	{
		StaticMeshVertexBuffer.Each = NumTexCoords;
		for (const FDynamicMeshVertex& Point : Vertices)
		{
			PositionVertexBuffer.Kept.push_back(Point.Position);
			ColorVertexBuffer.Kept.push_back(Point.Color);
			StaticMeshVertexBuffer.KeptWays.push_back(Point.TangentX);
			StaticMeshVertexBuffer.KeptWays.push_back(Point.TangentZ);
			for (uint32 Which = 0; Which < NumTexCoords; ++Which)
			{
				StaticMeshVertexBuffer.KeptSpots.push_back(FVector2DHalf(Point.TextureCoordinate[Which]));
			}
		}
		FStaticMeshVertexBuffers* Self = this;
		Stand::Enqueue([Factory, Self](FRHICommandListImmediate&)
		{
			Self->PositionVertexBuffer.InitResource();
			Self->StaticMeshVertexBuffer.InitResource();
			Self->ColorVertexBuffer.InitResource();
			Factory->From = Self;
			Factory->InitResource();
		});
	}
};

// ---- materials, and what a proxy hands over for a frame ----

struct FMaterialRenderProxy
{
	virtual ~FMaterialRenderProxy() = default;
	const UMaterialInterface* Of = nullptr;
};
struct FColoredMaterialRenderProxy : FMaterialRenderProxy
{
	FColoredMaterialRenderProxy(const FMaterialRenderProxy*, const FLinearColor&) {}
};
/** (marks_shim.h's materials are nothing but themselves: their render proxies are kept here, asked for on the drawing thread) */
inline const FMaterialRenderProxy* UMaterialInterface::GetRenderProxy() const
{
	static std::unordered_map<const UMaterialInterface*, FMaterialRenderProxy> All;
	FMaterialRenderProxy& One = All[this];
	One.Of = this;
	return &One;
}
enum EMaterialDomain { MD_Surface };
class UMaterial : public UMaterialInterface
{
public:
	static UMaterial* GetDefaultMaterial(EMaterialDomain)
	{
		static UMaterial One;
		return &One;
	}
};
class UEngine
{
public:
	UMaterialInterface* WireframeMaterial = nullptr;
};
inline UEngine TheEngine;
inline UEngine* GEngine = &TheEngine;
struct FPrimitiveViewRelevance
{
	bool bDrawRelevance = false, bShadowRelevance = false, bDynamicRelevance = false, bRenderInMainPass = false, bUsesLightingChannels = false, bRenderCustomDepth = false, bTranslucentSelfShadow = false, bVelocityRelevance = false, bOpaque = false;
};
struct FMaterialRelevance
{
	bool bDisableDepthTest = false;
	void SetPrimitiveViewRelevance(FPrimitiveViewRelevance&) const {}
};
struct FSceneView
{
};
struct FSceneViewFamily
{
	struct
	{
		bool Wireframe = false;
	} EngineShowFlags;
};
inline bool AllowDebugViewmodes() { return true; }
struct FPrimitiveUniformShaderParametersBuilder
{
};
struct FDynamicPrimitiveUniformBuffer
{
	void Set(FRHICommandListBase&, const FPrimitiveUniformShaderParametersBuilder&) {}
	int UniformBuffer = 0;
};
enum EPrimitiveType { PT_TriangleList };
enum ESceneDepthPriorityGroup { SDPG_World };
struct FMeshBatchElement
{
	const int* PrimitiveUniformBufferResource = nullptr;
	const FIndexBuffer* IndexBuffer = nullptr;
	uint32 FirstIndex = 0, NumPrimitives = 0, MinVertexIndex = 0, MaxVertexIndex = 0;
};
struct FMeshBatch
{
	FMeshBatchElement Elements[1];
	bool bWireframe = false, ReverseCulling = false, bCanApplyViewModeOverrides = true;
	const FLocalVertexFactory* VertexFactory = nullptr;
	const FMaterialRenderProxy* MaterialRenderProxy = nullptr;
	EPrimitiveType Type = PT_TriangleList;
	ESceneDepthPriorityGroup DepthPriorityGroup = SDPG_World;
};
class FMeshElementCollector
{
public:
	FMeshBatch& AllocateMesh()
	{
		Batches.emplace_back();
		return Batches.back();
	}
	template <class T>
	T& AllocateOneFrameResource()
	{
		Uniforms.emplace_back();
		return Uniforms.back();
	}
	void RegisterOneFrameMaterialProxy(FMaterialRenderProxy* Proxy) { Proxies.emplace_back(Proxy); }
	FRHICommandListBase& GetRHICommandList() { return List; }
	void AddMesh(int32, FMeshBatch& Batch) { Added.push_back(&Batch); }
	std::vector<const FMeshBatch*> Added;

private:
	std::deque<FMeshBatch> Batches;
	std::deque<FDynamicPrimitiveUniformBuffer> Uniforms;
	std::vector<std::unique_ptr<FMaterialRenderProxy>> Proxies;
	FRHICommandListBase List;
};
struct FSceneInterface
{
	ERHIFeatureLevel::Type GetFeatureLevel() const { return ERHIFeatureLevel::SM6; }
	EShaderPlatform GetShaderPlatform() const { return SP_METAL; }
};

class UProceduralMeshComponent;
class FPrimitiveSceneProxy
{
public:
	explicit FPrimitiveSceneProxy(const UProceduralMeshComponent*) { Stand::Check(Stand::Thread == Stand::Game, "a proxy made on the drawing thread"); }
	virtual ~FPrimitiveSceneProxy() { Stand::Check(Stand::Thread == Stand::Drawing, "a proxy thrown away off the drawing thread"); }
	virtual SIZE_T GetTypeHash() const = 0;
	virtual void CreateRenderThreadResources(FRHICommandListBase&) {}
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const = 0;
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView*) const { return FPrimitiveViewRelevance(); }
	virtual bool CanBeOccluded() const { return true; }
	virtual uint32 GetMemoryFootprint() const { return 0; }
	FSceneInterface& GetScene() const
	{
		static FSceneInterface One;
		return One;
	}
	void BuildUniformShaderParameters(FPrimitiveUniformShaderParametersBuilder&) const {}
	bool IsLocalToWorldDeterminantNegative() const { return false; }
	bool IsShown(const FSceneView*) const { return true; }
	bool IsShadowCast(const FSceneView*) const { return false; }
	bool ShouldRenderInMainPass() const { return true; }
	bool ShouldRenderCustomDepth() const { return false; }
	bool DrawsVelocity() const { return false; }
	uint8 GetLightingChannelMask() const { return 1; }
	static uint8 GetDefaultLightingChannelMask() { return 1; }
	SIZE_T GetAllocatedSize() const { return 0; }
	bool bCastVolumetricTranslucentShadow = false;
};

// ---- the procedural mesh as a component ----

/** marks_shim.h's sections, with the component round them: its bounds, and its proxy, made again at a frame's end when something
 * asked for that. */
class UProceduralMeshComponent : public FMarksMesh
{
public:
	virtual ~UProceduralMeshComponent() = default;
	int32 GetNumSections() const { return static_cast<int32>(ProcMeshSections.size()); }
	void CreateMeshSection(int32 Section, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& Spots, const TArray<FColor>& Colours, const TArray<FProcMeshTangent>& Tangents, bool bCollision)
	{
		const TArray<FVector2D> None;
		CreateMeshSection(Section, Points, Triangles, Normals, Spots, None, None, None, Colours, Tangents, bCollision);
	}
	void CreateMeshSection(int32 Section, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& Spots, const TArray<FVector2D>& Spots1, const TArray<FVector2D>& Spots2, const TArray<FVector2D>& Spots3, const TArray<FColor>& Colours, const TArray<FProcMeshTangent>& Tangents, bool bCollision)
	{
		FMarksMesh::CreateMeshSection(Section, Points, Triangles, Normals, Spots, Spots1, Spots2, Spots3, Colours, Tangents, bCollision);
		UpdateBounds();
		MarkRenderStateDirty();
	}
	void ClearMeshSection(int32 Section)
	{
		if (Section < GetNumSections())
		{
			FMarksMesh::ClearMeshSection(Section);
			UpdateBounds();
			MarkRenderStateDirty();
		}
	}
	void SetMaterial(int32 Element, UMaterialInterface* Material)
	{
		const int Before = Dirtied;
		FMarksMesh::SetMaterial(Element, Material);
		if (Dirtied != Before)
		{
			MarkRenderStateDirty();
		}
	}
	FMaterialRelevance GetMaterialRelevance(EShaderPlatform) const { return FMaterialRelevance(); }
	virtual FPrimitiveSceneProxy* CreateSceneProxy();
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const
	{
		FBox All(ForceInit);
		for (const FProcMeshSection& Each : ProcMeshSections)
		{
			if (Each.SectionLocalBox.bValid)
			{
				All += Each.SectionLocalBox.Min;
				All += Each.SectionLocalBox.Max;
			}
		}
		FBoxSphereBounds Made = (All.IsValid ? FBoxSphereBounds(All) : FBoxSphereBounds(FVector::ZeroVector, FVector::ZeroVector, 0.0)).TransformBy(LocalToWorld);
		Made.BoxExtent = Made.BoxExtent * BoundsScale;
		Made.SphereRadius *= BoundsScale;
		return Made;
	}
	void UpdateBounds() { Bounds = CalcBounds(FTransform()); }
	void MarkRenderStateDirty() { bStateDirty = true; }
	void MarkRenderTransformDirty() { bPlaceDirty = true; }
	bool IsRenderStateDirty() const { return bStateDirty; }
	/** The frame's end: a new proxy, where one was asked for, and the bounds told to the one that stands. */
	void EndOfFrame()
	{
		if (bStateDirty)
		{
			Leave();
			UpdateBounds();
			SceneProxy = CreateSceneProxy();
			++Proxies;
			if (FPrimitiveSceneProxy* In = SceneProxy)
			{
				Stand::Enqueue([this, In, Round = Bounds](FRHICommandListImmediate& List)
				{
					In->CreateRenderThreadResources(List);
					Shown = In;
					ShownBounds = Round;
				});
			}
			else
			{
				Stand::Enqueue([this, Round = Bounds](FRHICommandListImmediate&) { ShownBounds = Round; });
			}
		}
		else if (bPlaceDirty)
		{
			Stand::Enqueue([this, Round = Bounds](FRHICommandListImmediate&) { ShownBounds = Round; });
		}
		bStateDirty = bPlaceDirty = false;
	}
	/** Out of the scene. */
	void Leave()
	{
		if (FPrimitiveSceneProxy* Out = SceneProxy)
		{
			Stand::Enqueue([this, Out](FRHICommandListImmediate&)
			{
				Shown = nullptr;
				delete Out;
			});
			SceneProxy = nullptr;
		}
	}
	FBoxSphereBounds Bounds;
	double BoundsScale = 1.0;
	FPrimitiveSceneProxy* SceneProxy = nullptr;
	int Proxies = 0; // (how many times it was asked for a new one)
	// (the drawing thread's: what is in the scene now)
	const FPrimitiveSceneProxy* Shown = nullptr;
	FBoxSphereBounds ShownBounds;

private:
	bool bStateDirty = false, bPlaceDirty = false;
};

/** The engine's own proxy for it, as far as one section goes: the points turned into the chip's form, as
 * ConvertProcMeshToDynMeshVertex does it, in buffers of its own. */
class FStandProcProxy final : public FPrimitiveSceneProxy
{
public:
	virtual SIZE_T GetTypeHash() const override { return 1; }
	explicit FStandProcProxy(UProceduralMeshComponent* Component) : FPrimitiveSceneProxy(Component), Factory(ERHIFeatureLevel::SM6, "FStandProcProxy")
	{
		const FProcMeshSection& From = Component->ProcMeshSections[0];
		TArray<FDynamicMeshVertex> Vertices;
		for (const FProcMeshVertex& Point : From.ProcVertexBuffer)
		{
			FDynamicMeshVertex To;
			To.Position = FVector3f(Point.Position);
			To.Color = Point.Color;
			To.TextureCoordinate[0] = FVector2f(Point.UV0);
			To.TextureCoordinate[1] = FVector2f(Point.UV1);
			To.TangentX = FVector3f(Point.Tangent.TangentX);
			To.TangentZ = FVector3f(Point.Normal);
			To.TangentZ.Vector.W = Point.Tangent.bFlipTangentY ? -127 : 127;
			Vertices.Add(To);
		}
		Corners.Indices.D = From.ProcIndexBuffer;
		Buffers.InitFromDynamicVertex(&Factory, Vertices, 4);
		BeginInitResource(&Buffers.PositionVertexBuffer);
		BeginInitResource(&Buffers.StaticMeshVertexBuffer);
		BeginInitResource(&Buffers.ColorVertexBuffer);
		BeginInitResource(&Corners);
		BeginInitResource(&Factory);
		Material = Component->GetMaterial(0) ? Component->GetMaterial(0) : UMaterial::GetDefaultMaterial(MD_Surface);
	}
	virtual ~FStandProcProxy() override
	{
		Buffers.PositionVertexBuffer.ReleaseResource();
		Buffers.StaticMeshVertexBuffer.ReleaseResource();
		Buffers.ColorVertexBuffer.ReleaseResource();
		Corners.ReleaseResource();
		Factory.ReleaseResource();
	}
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>&, const FSceneViewFamily&, uint32, FMeshElementCollector& Collector) const override
	{
		FMeshBatch& Mesh = Collector.AllocateMesh();
		Mesh.VertexFactory = &Factory;
		Mesh.MaterialRenderProxy = Material->GetRenderProxy();
		Mesh.bCanApplyViewModeOverrides = false;
		Mesh.Elements[0].IndexBuffer = &Corners;
		Mesh.Elements[0].NumPrimitives = static_cast<uint32>(Corners.Indices.D.size() / 3);
		Mesh.Elements[0].MaxVertexIndex = static_cast<uint32>(Buffers.PositionVertexBuffer.Kept.size() - 1);
		Collector.AddMesh(0, Mesh);
	}

private:
	FStaticMeshVertexBuffers Buffers;
	FDynamicMeshIndexBuffer32 Corners;
	FLocalVertexFactory Factory;
	UMaterialInterface* Material = nullptr;
};
inline FPrimitiveSceneProxy* UProceduralMeshComponent::CreateSceneProxy()
{
	// (as the engine's: a section without points or corners has nothing on the drawing thread)
	return GetNumSections() == 0 || ProcMeshSections[0].ProcVertexBuffer.empty() || ProcMeshSections[0].ProcIndexBuffer.empty() ? nullptr : new FStandProcProxy(this);
}

// ---- the switch ----

namespace TheaterSpeed
{
	inline int32 Lean = 0;
	inline int32 LeanFoam() { return Lean; }
}
