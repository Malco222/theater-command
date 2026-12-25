#pragma once

// The engine's stand-ins for the still mesh (Campaign/TheaterStillMesh.cpp), so that lean_test.cpp builds the game's own
// file with no engine and plays it: as much of Unreal's procedural mesh, of its render resources, of its scene and of
// its three threads as that file touches, written to do what the engine's do and to complain where the engine would
// fall over or draw rubbish (a buffer let go off the drawing thread, let go twice, never let go, or drawn from after it
// was let go). Written from Unreal 5.8's ProceduralMeshComponent.cpp, PrimitiveSceneProxy.h and StaticMeshResources.h as
// the game's files use them. It proves the file's own logic, not that it builds on the Mac: that is the pre-check's.

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using int8 = std::int8_t;
using int32 = std::int32_t;
using int64 = std::int64_t;
using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using SIZE_T = std::size_t;
using TCHAR = char;
#define TEXT(X) X
#define UCLASS(...)
#define GENERATED_BODY() \
public: \
	using Super = UProceduralMeshComponent; \
	static UClass* StaticClass() { static UClass Class; return &Class; } \
private:

class FPrimitiveSceneProxy;
class UPrimitiveComponent;
struct FRHICommandListBase {};
struct FRHICommandListImmediate : FRHICommandListBase {};

namespace Stand
{
	/** Which thread the code now running is on: the game's, the drawing thread, or a worker that makes render state at
	 * the frame's end (Unreal may do that off the game thread). */
	enum EThread { Game, Drawing, Worker };
	inline EThread Thread = Game;
	inline int64 Faults = 0;
	inline void Check(bool bHolds, const char* What)
	{
		if (!bHolds)
		{
			++Faults;
			if (Faults <= 20)
			{
				std::printf("FAULT: %s\n", What);
			}
		}
	}

	// What the test counts.
	inline int64 Resources = 0; // render resources that hold the chip's memory now
	inline int64 Factories = 0; // sections' vertex factories alive now
	inline int64 Proxies = 0; // proxies alive now
	inline int64 ChipBytes = 0; // the chip's memory held now
	inline int64 Fills = 0, PointsSent = 0; // sections filled into buffers on the game's side, and their points
	inline int64 Uploads = 0, PointsUploaded = 0; // sections' points sent to the chip on the drawing thread, the first time or again

	// The orders sent to the drawing thread, carried out there in the order they were sent.
	inline std::deque<std::function<void(FRHICommandListImmediate&)>> Orders;
	template <class TOrder> void Enqueue(TOrder&& Order)
	{
		if (Thread == Drawing)
		{
			FRHICommandListImmediate Now;
			Order(Now);
		}
		else
		{
			Orders.emplace_back(std::forward<TOrder>(Order));
		}
	}
	/** The drawing thread carries out up to AtMost of the orders waiting. */
	inline void Pump(size_t AtMost)
	{
		const EThread Was = Thread;
		Thread = Drawing;
		for (size_t Done = 0; Done < AtMost && !Orders.empty(); ++Done)
		{
			std::function<void(FRHICommandListImmediate&)> Order = std::move(Orders.front());
			Orders.pop_front();
			FRHICommandListImmediate Now;
			Order(Now);
		}
		Thread = Was;
	}

	inline uint64 Mix(uint64 Sum, uint64 More)
	{
		Sum ^= More + 0x9e3779b97f4a7c15ull + (Sum << 6) + (Sum >> 2);
		return Sum;
	}
	inline uint64 MixBytes(uint64 Sum, const void* From, size_t Bytes)
	{
		const unsigned char* Each = static_cast<const unsigned char*>(From);
		for (size_t At = 0; At < Bytes; ++At)
		{
			Sum = (Sum ^ Each[At]) * 0x100000001b3ull;
		}
		return Sum;
	}
}
#define ENQUEUE_RENDER_COMMAND(Name) Stand::Enqueue
#define MoveTemp(What) std::move(What)
inline bool IsInGameThread() { return Stand::Thread == Stand::Game; }
inline bool IsInRenderingThread() { return Stand::Thread == Stand::Drawing; }

// ---- lists, words, numbers ----

template <class T> class TArray
{
public:
	int32 Num() const { return static_cast<int32>(Held.size()); }
	void SetNumUninitialized(int32 Count) { Held.resize(static_cast<size_t>(Count)); }
	void SetNum(int32 Count) { Held.resize(static_cast<size_t>(Count)); }
	void Empty() { std::vector<T>().swap(Held); } // (as the engine's: its memory goes back)
	void Reset() { Held.clear(); }
	int32 Add(const T& One) { Held.push_back(One); return Num() - 1; }
	bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < Num(); }
	T& operator[](int32 Index) { Stand::Check(IsValidIndex(Index), "a list read past its end"); return Held[static_cast<size_t>(Index)]; }
	const T& operator[](int32 Index) const { Stand::Check(IsValidIndex(Index), "a list read past its end"); return Held[static_cast<size_t>(Index)]; }
	T* GetData() { return Held.data(); }
	const T* GetData() const { return Held.data(); }
	SIZE_T GetAllocatedSize() const { return Held.capacity() * sizeof(T); }
	auto begin() { return Held.begin(); }
	auto end() { return Held.end(); }
	auto begin() const { return Held.begin(); }
	auto end() const { return Held.end(); }

private:
	std::vector<T> Held;
};

struct FString
{
	std::string Text;
	const TCHAR* operator*() const { return Text.c_str(); }
};
struct FName
{
	std::string Text;
	FName() = default;
	FName(const TCHAR* In) : Text(In) {}
	/** "LandTile_12" is of the kind "LandTile". */
	FString GetPlainNameString() const
	{
		const size_t Bar = Text.rfind('_');
		return FString{ Bar == std::string::npos ? Text : Text.substr(0, Bar) };
	}
};
struct FCString
{
	static int32 Strcmp(const TCHAR* A, const TCHAR* B) { return std::strcmp(A, B); }
};

struct FVector2D
{
	double X = 0.0, Y = 0.0;
};
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
};
struct FVector2f
{
	float X = 0.0f, Y = 0.0f;
	FVector2f() = default;
	explicit FVector2f(const FVector2D& From) : X(static_cast<float>(From.X)), Y(static_cast<float>(From.Y)) {}
};
struct FVector3f
{
	float X = 0.0f, Y = 0.0f, Z = 0.0f;
	FVector3f() = default;
	explicit FVector3f(const FVector& From) : X(static_cast<float>(From.X)), Y(static_cast<float>(From.Y)), Z(static_cast<float>(From.Z)) {}
};
struct FColor
{
	uint8 B = 0, G = 0, R = 0, A = 255;
};
struct FBox
{
	FVector Min, Max;
	uint8 IsValid = 0;
	void Init() { Min = Max = FVector(); IsValid = 0; }
	FBox& operator+=(const FVector& Point)
	{
		if (!IsValid)
		{
			Min = Max = Point;
			IsValid = 1;
		}
		else
		{
			Min = FVector{ std::fmin(Min.X, Point.X), std::fmin(Min.Y, Point.Y), std::fmin(Min.Z, Point.Z) };
			Max = FVector{ std::fmax(Max.X, Point.X), std::fmax(Max.Y, Point.Y), std::fmax(Max.Z, Point.Z) };
		}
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
/** A way packed into four bytes, as the chip takes it. */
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

// ---- the procedural mesh's editing form ----

struct FProcMeshTangent
{
	FVector TangentX{ 1.0, 0.0, 0.0 };
	bool bFlipTangentY = false;
};
struct FProcMeshVertex
{
	FVector Position;
	FVector Normal{ 0.0, 0.0, 1.0 };
	FProcMeshTangent Tangent;
	FColor Color;
	FVector2D UV0, UV1, UV2, UV3;
};
struct FProcMeshSection
{
	TArray<FProcMeshVertex> ProcVertexBuffer;
	TArray<uint32> ProcIndexBuffer;
	FBox SectionLocalBox;
	bool bEnableCollision = false;
	bool bSectionVisible = true;
	void Reset()
	{
		ProcVertexBuffer.Empty();
		ProcIndexBuffer.Empty();
		SectionLocalBox.Init();
		bEnableCollision = false;
		bSectionVisible = true;
	}
};

// ---- the chip's buffers ----

#define MAX_STATIC_TEXCOORDS 8
struct FDynamicMeshVertex
{
	FVector3f Position;
	FVector2f TextureCoordinate[MAX_STATIC_TEXCOORDS];
	FPackedNormal TangentX, TangentZ;
	FColor Color;
};
namespace ERHIFeatureLevel
{
	enum Type { SM5 };
}
enum EShaderPlatform { SP_METAL };

class FRenderResource
{
public:
	FRenderResource() = default;
	FRenderResource(const FRenderResource&) = delete;
	FRenderResource& operator=(const FRenderResource&) = delete;
	virtual ~FRenderResource() { Stand::Check(!bHeld, "a buffer thrown away while it still holds the chip's memory"); }
	void InitResource()
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a buffer filled off the drawing thread");
		if (!bHeld)
		{
			bHeld = true;
			++Made; // (what the chip holds of it now is another thing than it held before: who was bound to the old must be bound anew)
			++Stand::Resources;
			Stand::ChipBytes += Bytes();
			Sent();
		}
	}
	void InitResource(FRHICommandListBase&) { InitResource(); }
	int32 Made = 0;
	virtual void Sent() {}
	void ReleaseResource()
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a buffer let go off the drawing thread");
		if (bHeld)
		{
			bHeld = false;
			--Stand::Resources;
			Stand::ChipBytes -= Bytes();
		}
	}
	bool IsInitialized() const { return bHeld; }
	virtual int64 Bytes() const { return 0; }

private:
	bool bHeld = false;
};
inline void BeginInitResource(FRenderResource* Resource)
{
	Stand::Enqueue([Resource](FRHICommandListImmediate&) { Resource->InitResource(); });
}

class FVertexFactory : public FRenderResource
{
};
class FPositionVertexBuffer;
class FStaticMeshVertexBuffer;
class FColorVertexBuffer;
/** What a vertex factory reads from: each buffer, and which making of it on the chip it was bound to. */
struct FStaticMeshDataType
{
	const FPositionVertexBuffer* Places = nullptr;
	const FStaticMeshVertexBuffer* Ways = nullptr;
	const FStaticMeshVertexBuffer* Spots = nullptr;
	const FStaticMeshVertexBuffer* LightSpots = nullptr;
	const FColorVertexBuffer* Inks = nullptr;
	int32 PlacesMade = 0, WaysMade = 0, SpotsMade = 0, LightMade = 0, InksMade = 0, LightIndex = -1;
};
class FPositionVertexBuffer : public FRenderResource
{
public:
	std::vector<FVector3f> Places;
	uint32 GetNumVertices() const { return static_cast<uint32>(Places.size()); }
	virtual int64 Bytes() const override { return static_cast<int64>(Places.size() * sizeof(FVector3f)); }
	virtual void Sent() override
	{
		++Stand::Uploads;
		Stand::PointsUploaded += static_cast<int64>(Places.size());
	}
	void BindPositionVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.Places = this;
		Data.PlacesMade = Made;
	}
};
class FStaticMeshVertexBuffer : public FRenderResource
{
public:
	std::vector<FPackedNormal> Ways; // (two a point)
	std::vector<FVector2f> Spots; // (Each of them a point)
	uint32 Each = 0;
	virtual int64 Bytes() const override { return static_cast<int64>(Ways.size() * sizeof(FPackedNormal) + Spots.size() * sizeof(FVector2f)); }
	void BindTangentVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.Ways = this;
		Data.WaysMade = Made;
	}
	void BindPackedTexCoordVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data, int32 = -1) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.Spots = this;
		Data.SpotsMade = Made;
	}
	void BindLightMapVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data, int32 LightMapCoordinateIndex) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.LightSpots = this;
		Data.LightMade = Made;
		Data.LightIndex = LightMapCoordinateIndex;
	}
};
class FColorVertexBuffer : public FRenderResource
{
public:
	std::vector<FColor> Inks;
	virtual int64 Bytes() const override { return static_cast<int64>(Inks.size() * sizeof(FColor)); }
	void BindColorVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.Inks = this;
		Data.InksMade = Made;
	}
};
class FIndexBuffer : public FRenderResource
{
};
class FDynamicMeshIndexBuffer32 : public FIndexBuffer
{
public:
	TArray<uint32> Indices;
	virtual int64 Bytes() const override { return static_cast<int64>(Indices.Num()) * 4; }
};
class FLocalVertexFactory : public FVertexFactory
{
public:
	struct FDataType : FStaticMeshDataType
	{
	};
	FLocalVertexFactory(ERHIFeatureLevel::Type, const char*) { ++Stand::Factories; }
	virtual ~FLocalVertexFactory() override { --Stand::Factories; }
	void SetData(FRHICommandListBase&, const FDataType& InData)
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a vertex factory told its buffers off the drawing thread");
		Data = InData;
	}
	FDataType Data; // (the buffers it reads, bound on the drawing thread)
};
struct FStaticMeshVertexBuffers
{
	FPositionVertexBuffer PositionVertexBuffer;
	FStaticMeshVertexBuffer StaticMeshVertexBuffer;
	FColorVertexBuffer ColorVertexBuffer;

	/** As the engine's: the points copied into the three buffers here, and an order sent to the drawing thread that
	 * fills them on the chip and binds the vertex factory to them. */
	void InitFromDynamicVertex(FLocalVertexFactory* VertexFactory, TArray<FDynamicMeshVertex>& Vertices, uint32 NumTexCoords = 1, uint32 LightMapIndex = 0)
	{
		Stand::Check(NumTexCoords > 0 && NumTexCoords < MAX_STATIC_TEXCOORDS && LightMapIndex < NumTexCoords, "texture places asked for that the buffers cannot hold");
		++Stand::Fills;
		Stand::PointsSent += Vertices.Num();
		StaticMeshVertexBuffer.Each = NumTexCoords;
		for (const FDynamicMeshVertex& Point : Vertices)
		{
			PositionVertexBuffer.Places.push_back(Point.Position);
			StaticMeshVertexBuffer.Ways.push_back(Point.TangentX);
			StaticMeshVertexBuffer.Ways.push_back(Point.TangentZ);
			for (uint32 Which = 0; Which < NumTexCoords; ++Which)
			{
				StaticMeshVertexBuffer.Spots.push_back(Point.TextureCoordinate[Which]);
			}
			ColorVertexBuffer.Inks.push_back(Point.Color);
		}
		FStaticMeshVertexBuffers* Self = this;
		Stand::Enqueue([VertexFactory, Self, LightMapIndex](FRHICommandListImmediate& RHICmdList)
		{
			Self->PositionVertexBuffer.InitResource(RHICmdList);
			Self->StaticMeshVertexBuffer.InitResource(RHICmdList);
			Self->ColorVertexBuffer.InitResource(RHICmdList);
			FLocalVertexFactory::FDataType Data;
			Self->PositionVertexBuffer.BindPositionVertexBuffer(VertexFactory, Data);
			Self->StaticMeshVertexBuffer.BindTangentVertexBuffer(VertexFactory, Data);
			Self->StaticMeshVertexBuffer.BindPackedTexCoordVertexBuffer(VertexFactory, Data);
			Self->StaticMeshVertexBuffer.BindLightMapVertexBuffer(VertexFactory, Data, static_cast<int32>(LightMapIndex));
			Self->ColorVertexBuffer.BindColorVertexBuffer(VertexFactory, Data);
			VertexFactory->SetData(RHICmdList, Data);
			VertexFactory->InitResource(RHICmdList);
		});
	}
};

// ---- objects ----

class UClass
{
};
struct FObjectInitializer
{
	static const FObjectInitializer& Get()
	{
		static FObjectInitializer One;
		return One;
	}
};
class UObject
{
public:
	virtual ~UObject() = default;
	virtual void BeginDestroy() {}
	FName GetFName() const { return Name; }
	FName Name;
	UObject* Outer = nullptr;
	int32 Serial = 0; // (the test's: the same object has the same number in both of its worlds)
	bool bGarbage = false;
};
namespace Stand
{
	inline std::vector<UObject*> Objects; // every object alive, in the order made
	inline int32 Made = 0;
}
inline FName MakeUniqueObjectName(UObject*, UClass*, FName Base)
{
	return FName((Base.Text + "_" + std::to_string(Stand::Made)).c_str());
}
template <class T> T* NewObject(UObject* Outer, FName Name = FName("Object"))
{
	T* One = new T();
	One->Name = Name;
	One->Outer = Outer;
	One->Serial = ++Stand::Made;
	Stand::Objects.push_back(One);
	return One;
}
template <class T, class TFrom> T* Cast(TFrom* From)
{
	return dynamic_cast<T*>(From);
}
template <class T> class TObjectIterator
{
public:
	TObjectIterator() { Seek(); }
	explicit operator bool() const { return At < Stand::Objects.size(); }
	TObjectIterator& operator++()
	{
		++At;
		Seek();
		return *this;
	}
	T* operator->() const { return static_cast<T*>(Stand::Objects[At]); }

private:
	void Seek()
	{
		while (At < Stand::Objects.size() && (Stand::Objects[At]->bGarbage || !dynamic_cast<T*>(Stand::Objects[At])))
		{
			++At;
		}
	}
	size_t At = 0;
};

template <class T> class TAutoConsoleVariable;
namespace Stand
{
	inline std::vector<std::pair<std::string, int32*>> Switches; // (the test sets a console variable by its name)
	inline void Set(const char* Name, int32 To)
	{
		bool bFound = false;
		for (const std::pair<std::string, int32*>& Each : Switches)
		{
			if (Each.first == Name)
			{
				*Each.second = To;
				bFound = true;
			}
		}
		Check(bFound, "the test set a console variable that the game's file does not have");
	}
}
template <class T> class TAutoConsoleVariable
{
public:
	TAutoConsoleVariable(const TCHAR* Name, T Default, const TCHAR*) : Value(Default) { Stand::Switches.emplace_back(Name, &Value); }
	T GetValueOnGameThread() const
	{
		Stand::Check(Stand::Thread == Stand::Game, "a console variable read for the game thread off it");
		return Value;
	}
	T GetValueOnAnyThread() const { return Value; }

private:
	T Value;
};

// ---- materials, and what a proxy hands to the scene ----

class UMaterialInterface;
struct FMaterialRenderProxy
{
	const UMaterialInterface* Of = nullptr;
};
class UMaterialInterface : public UObject
{
public:
	UMaterialInterface() { Proxy.Of = this; }
	bool bMasked = false; // (the test's: a material that cuts its shape out)
	FMaterialRenderProxy* GetRenderProxy() const { return const_cast<FMaterialRenderProxy*>(&Proxy); }

private:
	FMaterialRenderProxy Proxy;
};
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
struct FPrimitiveViewRelevance
{
	bool bDrawRelevance = false, bShadowRelevance = false, bStaticRelevance = false, bDynamicRelevance = false, bRenderInMainPass = false;
	bool bUsesLightingChannels = false, bRenderCustomDepth = false, bTranslucentSelfShadow = false, bVelocityRelevance = false, bOpaque = true;
};
struct FMaterialRelevance
{
	bool bUsesWorldPositionOffset = false, bUsesDisplacement = false, bUsesPixelDepthOffset = false, bMasked = false, bDisableDepthTest = false;
	void SetPrimitiveViewRelevance(FPrimitiveViewRelevance& Out) const { Out.bOpaque = true; }
};
struct FSceneView
{
};
enum EPrimitiveType { PT_TriangleList };
enum ESceneDepthPriorityGroup { SDPG_World };
struct FMeshBatchElement
{
	const FIndexBuffer* IndexBuffer = nullptr;
	uint32 FirstIndex = 0, NumPrimitives = 0, MinVertexIndex = 0, MaxVertexIndex = 0;
};
struct FMeshBatch
{
	FMeshBatchElement Elements[1];
	const FLocalVertexFactory* VertexFactory = nullptr;
	const FMaterialRenderProxy* MaterialRenderProxy = nullptr;
	bool ReverseCulling = false;
	EPrimitiveType Type = PT_TriangleList;
	ESceneDepthPriorityGroup DepthPriorityGroup = SDPG_World;
	bool bCanApplyViewModeOverrides = true;
	int32 LODIndex = -1;
};
class FStaticPrimitiveDrawInterface
{
public:
	virtual ~FStaticPrimitiveDrawInterface() = default;
	virtual void ReserveMemoryForMeshes(int32 MeshNum) = 0;
	virtual void DrawMesh(const FMeshBatch& Mesh, float ScreenSize) = 0;
};
class FSceneInterface
{
public:
	EShaderPlatform GetShaderPlatform() const { return SP_METAL; }
	ERHIFeatureLevel::Type GetFeatureLevel() const { return ERHIFeatureLevel::SM5; }
};

class FPrimitiveSceneProxy
{
public:
	explicit FPrimitiveSceneProxy(const UPrimitiveComponent* InComponent);
	virtual ~FPrimitiveSceneProxy()
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a proxy thrown away off the drawing thread");
		--Stand::Proxies;
	}
	FPrimitiveSceneProxy(const FPrimitiveSceneProxy&) = delete;
	virtual SIZE_T GetTypeHash() const = 0;
	virtual void DrawStaticElements(FStaticPrimitiveDrawInterface*) {}
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView*) const { return FPrimitiveViewRelevance(); }
	virtual bool CanBeOccluded() const { return true; }
	virtual uint32 GetMemoryFootprint() const { return 0; }
	FSceneInterface& GetScene() const
	{
		static FSceneInterface One;
		return One;
	}
	bool IsShown(const FSceneView*) const { return true; }
	bool IsShadowCast(const FSceneView*) const { return true; }
	bool ShouldRenderInMainPass() const { return true; }
	uint8 GetLightingChannelMask() const { return 1; }
	static uint8 GetDefaultLightingChannelMask() { return 1; }
	bool ShouldRenderCustomDepth() const { return false; }
	bool DrawsVelocity() const { return false; }
	bool IsLocalToWorldDeterminantNegative() const { return false; }
	SIZE_T GetAllocatedSize() const { return 0; }
	int32 OfSerial = 0; // (the test's: whose proxy this is)
	bool SaysDeformable() const { return bHasDeformableMesh; }

protected:
	bool bStaticElementsAlwaysUseProxyPrimitiveUniformBuffer = false;
	bool bHasDeformableMesh = true;
	bool bCastVolumetricTranslucentShadow = false;
};

// ---- the scene on the drawing thread ----

namespace Stand
{
	/** A drawing order kept by the scene: where it reads from, for as long as the proxy stands. */
	struct FKeptOrder
	{
		const FLocalVertexFactory* Factory = nullptr;
		const FIndexBuffer* Corners = nullptr;
		const FMaterialRenderProxy* Ink = nullptr;
		uint32 Triangles = 0, MaxPoint = 0;
	};
	struct FInScene
	{
		FPrimitiveSceneProxy* Proxy = nullptr;
		std::vector<FKeptOrder> Orders;
	};
	inline std::vector<FInScene> Scene;
	inline std::vector<FPrimitiveSceneProxy*> Coming, Going;
	inline bool bThrowAwayLate = false; // (whether a proxy taken out is thrown away after the new ones are put in, or before)

	class FTaker final : public FStaticPrimitiveDrawInterface
	{
	public:
		explicit FTaker(FInScene& InTo) : To(InTo) {}
		virtual void ReserveMemoryForMeshes(int32 MeshNum) override { Reserved = MeshNum; }
		virtual void DrawMesh(const FMeshBatch& Mesh, float) override
		{
			Check(Mesh.VertexFactory && Mesh.Elements[0].IndexBuffer && Mesh.MaterialRenderProxy, "a drawing order with nothing to draw from");
			To.Orders.push_back(FKeptOrder{ Mesh.VertexFactory, Mesh.Elements[0].IndexBuffer, Mesh.MaterialRenderProxy, Mesh.Elements[0].NumPrimitives, Mesh.Elements[0].MaxVertexIndex });
			Check(static_cast<int32>(To.Orders.size()) <= Reserved, "more drawing orders than room was asked for");
		}

	private:
		FInScene& To;
		int32 Reserved = 0;
	};

	/** On the drawing thread, before a picture: the proxies taken out and put in since the last one (as the engine
	 * gathers them and deals with them together). */
	inline void SceneUpdate()
	{
		const EThread Was = Thread;
		Thread = Drawing;
		std::vector<FPrimitiveSceneProxy*> Thrown;
		for (FPrimitiveSceneProxy* Out : Going)
		{
			// (one that came and went between two pictures was never in the scene)
			Coming.erase(std::remove(Coming.begin(), Coming.end(), Out), Coming.end());
			for (size_t At = 0; At < Scene.size(); ++At)
			{
				if (Scene[At].Proxy == Out)
				{
					Scene.erase(Scene.begin() + static_cast<std::ptrdiff_t>(At));
					break;
				}
			}
			if (bThrowAwayLate)
			{
				Thrown.push_back(Out);
			}
			else
			{
				delete Out;
			}
		}
		Going.clear();
		for (FPrimitiveSceneProxy* In : Coming)
		{
			Scene.push_back(FInScene{ In, {} });
			FTaker Taker(Scene.back());
			In->DrawStaticElements(&Taker);
		}
		Coming.clear();
		for (FPrimitiveSceneProxy* Out : Thrown)
		{
			delete Out;
		}
		Thread = Was;
	}

	/** The picture: every order of every proxy in the scene, read through to the chip's buffers. A sum that is the same
	 * for the same picture, whatever proxy or buffer holds it. */
	uint64 Picture(int64& OutPoints, uint64& OutWay);
}

// ---- components ----

class FRegisterComponentContext;
class UActorComponent : public UObject
{
public:
	bool IsRegistered() const { return bRegistered; }
	/** As the engine's: only for a component that is registered and has its render state; then it is made again at the frame's end. */
	void MarkRenderStateDirty()
	{
		if (bRegistered && bRenderStateCreated)
		{
			bRenderStateDirty = true;
		}
	}
	/** As the engine's: its render state is made at once. */
	void RegisterComponent()
	{
		bRegistered = true;
		CreateRenderState_Concurrent(nullptr);
	}
	/** As the engine's: out of the world, its render state with it. */
	void UnregisterComponent()
	{
		if (bRegistered)
		{
			if (bRenderStateCreated)
			{
				DestroyRenderState_Concurrent();
			}
			bRegistered = false;
			bRenderStateDirty = false;
		}
	}
	/** As the engine's: out of the world, told that it is destroyed, and left for the clear-out. */
	void DestroyComponent()
	{
		UnregisterComponent();
		OnComponentDestroyed(false);
		bGarbage = true;
	}
	/** At the frame's end, for a component something has changed: its render state thrown away and made again. */
	void RecreateRenderState_Concurrent()
	{
		if (bRenderStateCreated)
		{
			DestroyRenderState_Concurrent();
		}
		if (bRegistered)
		{
			CreateRenderState_Concurrent(nullptr);
		}
		bRenderStateDirty = false;
	}
	virtual void CreateRenderState_Concurrent(FRegisterComponentContext*) { bRenderStateCreated = true; }
	virtual void DestroyRenderState_Concurrent() { bRenderStateCreated = false; }
	virtual void OnComponentDestroyed(bool) {}
	bool HasRenderState() const { return bRenderStateCreated; }
	bool bRegistered = false, bRenderStateDirty = false, bRenderStateCreated = false;
};

class UPrimitiveComponent : public UActorComponent
{
public:
	virtual FPrimitiveSceneProxy* CreateSceneProxy() { return nullptr; }
	virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context) override
	{
		UActorComponent::CreateRenderState_Concurrent(Context);
		// (only a component that is shown is put into the scene)
		if (bVisible)
		{
			SceneProxy = CreateSceneProxy();
			if (FPrimitiveSceneProxy* In = SceneProxy)
			{
				Stand::Enqueue([In](FRHICommandListImmediate&) { Stand::Coming.push_back(In); });
			}
		}
	}
	virtual void DestroyRenderState_Concurrent() override
	{
		if (FPrimitiveSceneProxy* Out = SceneProxy)
		{
			Stand::Enqueue([Out](FRHICommandListImmediate&) { Stand::Going.push_back(Out); });
			SceneProxy = nullptr;
		}
		UActorComponent::DestroyRenderState_Concurrent();
	}
	void SetVisibility(bool bNew)
	{
		if (bNew != bVisible)
		{
			bVisible = bNew;
			MarkRenderStateDirty();
		}
	}
	void SetCastShadow(bool bNew)
	{
		if (bNew != bCastShadow)
		{
			bCastShadow = bNew;
			MarkRenderStateDirty();
		}
	}
	bool IsVisible() const { return bVisible; }
	FPrimitiveSceneProxy* SceneProxy = nullptr;

private:
	bool bVisible = true, bCastShadow = true;
};
inline FPrimitiveSceneProxy::FPrimitiveSceneProxy(const UPrimitiveComponent* InComponent) : OfSerial(InComponent->Serial)
{
	Stand::Check(Stand::Thread != Stand::Drawing, "a proxy made on the drawing thread");
	++Stand::Proxies;
}

class UMeshComponent : public UPrimitiveComponent
{
public:
	UMaterialInterface* GetMaterial(int32 Index) const { return Index >= 0 && static_cast<size_t>(Index) < Materials.size() ? Materials[static_cast<size_t>(Index)] : nullptr; }
	void SetMaterial(int32 Index, UMaterialInterface* To)
	{
		if (static_cast<size_t>(Index) >= Materials.size())
		{
			Materials.resize(static_cast<size_t>(Index) + 1, nullptr);
		}
		if (Materials[static_cast<size_t>(Index)] != To)
		{
			Materials[static_cast<size_t>(Index)] = To;
			MarkRenderStateDirty();
		}
	}
	/** As the engine's: what its materials ask of the drawing, taken together. */
	FMaterialRelevance GetMaterialRelevance(EShaderPlatform) const
	{
		FMaterialRelevance All;
		for (const UMaterialInterface* Each : Materials)
		{
			All.bMasked = All.bMasked || (Each && Each->bMasked);
		}
		return All;
	}

private:
	std::vector<UMaterialInterface*> Materials;
};

class UProceduralMeshComponent : public UMeshComponent
{
public:
	explicit UProceduralMeshComponent(const FObjectInitializer& = FObjectInitializer::Get()) {}

	/** As the engine's (ProceduralMeshComponent.cpp): the section begun afresh, each point with what was given for it
	 * or the engine's own filling, the box grown round them, the corners kept three by three where all three name a
	 * point. Then the bounds, the collision and a new proxy. */
	void CreateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0,
		const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision)
	{
		if (SectionIndex >= ProcMeshSections.Num())
		{
			ProcMeshSections.SetNum(SectionIndex + 1);
		}
		FProcMeshSection& NewSection = ProcMeshSections[SectionIndex];
		NewSection.Reset();
		const int32 NumVerts = Vertices.Num();
		NewSection.ProcVertexBuffer.SetNum(NumVerts);
		for (int32 VertIdx = 0; VertIdx < NumVerts; ++VertIdx)
		{
			FProcMeshVertex& Vertex = NewSection.ProcVertexBuffer[VertIdx];
			Vertex.Position = Vertices[VertIdx];
			Vertex.Normal = Normals.Num() == NumVerts ? Normals[VertIdx] : FVector{ 0.0, 0.0, 1.0 };
			Vertex.UV0 = UV0.Num() == NumVerts ? UV0[VertIdx] : FVector2D();
			Vertex.Color = VertexColors.Num() == NumVerts ? VertexColors[VertIdx] : FColor{ 255, 255, 255, 255 };
			Vertex.Tangent = Tangents.Num() == NumVerts ? Tangents[VertIdx] : FProcMeshTangent();
			NewSection.SectionLocalBox += Vertex.Position;
		}
		int32 NumTriIndices = Triangles.Num();
		NumTriIndices = (NumTriIndices / 3) * 3;
		for (int32 IndexIdx = 0; IndexIdx < NumTriIndices; ++IndexIdx)
		{
			NewSection.ProcIndexBuffer.Add(static_cast<uint32>(Triangles[IndexIdx] < 0 ? 0 : Triangles[IndexIdx] >= NumVerts ? NumVerts - 1 : Triangles[IndexIdx]));
		}
		NewSection.bEnableCollision = bCreateCollision;
		UpdateLocalBounds();
		UpdateCollision();
		MarkRenderStateDirty();
	}
	void ClearMeshSection(int32 SectionIndex)
	{
		if (SectionIndex < ProcMeshSections.Num())
		{
			ProcMeshSections[SectionIndex].Reset();
			UpdateLocalBounds();
			UpdateCollision();
			MarkRenderStateDirty();
		}
	}
	void ClearAllMeshSections()
	{
		ProcMeshSections.Empty();
		UpdateLocalBounds();
		UpdateCollision();
		MarkRenderStateDirty();
	}
	int32 GetNumSections() const { return ProcMeshSections.Num(); }
	FProcMeshSection* GetProcMeshSection(int32 SectionIndex) { return SectionIndex < ProcMeshSections.Num() ? &ProcMeshSections[SectionIndex] : nullptr; }

	/** The engine's own proxy: every section turned over from the editing copy, every time one is made. */
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;

	FBox LocalBounds; // (what the engine keeps: the boxes of the sections, added up)
	uint64 CollisionSum = 0; // (what the engine would stand things on: the points and corners of the sections with collision)
	bool bUseAsyncCooking = false;

private:
	void UpdateLocalBounds()
	{
		FBox LocalBox;
		for (const FProcMeshSection& Section : ProcMeshSections)
		{
			LocalBox += Section.SectionLocalBox;
		}
		LocalBounds = LocalBox;
	}
	/** As the engine's GetPhysicsTriMeshData: the points of every section with collision, read from the editing copy. */
	void UpdateCollision()
	{
		uint64 Sum = 0;
		for (const FProcMeshSection& Section : ProcMeshSections)
		{
			if (Section.bEnableCollision)
			{
				for (const FProcMeshVertex& Point : Section.ProcVertexBuffer)
				{
					Sum = Stand::MixBytes(Sum, &Point.Position, sizeof(Point.Position));
				}
				Sum = Stand::MixBytes(Sum, Section.ProcIndexBuffer.GetData(), static_cast<size_t>(Section.ProcIndexBuffer.Num()) * 4);
				Sum = Stand::Mix(Sum, static_cast<uint64>(Section.ProcVertexBuffer.Num()));
			}
		}
		CollisionSum = Sum;
	}
	TArray<FProcMeshSection> ProcMeshSections;
};

namespace Stand
{
	/** The engine's own proxy for a procedural mesh, as far as the picture goes: the same buffers, filled the same way
	 * from the editing copy (ConvertProcMeshToDynMeshVertex), its own to let go. */
	class FPlainProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}
		explicit FPlainProxy(UProceduralMeshComponent* Component) : FPrimitiveSceneProxy(Component)
		{
			for (int32 Index = 0; Index < Component->GetNumSections(); ++Index)
			{
				const FProcMeshSection* Source = Component->GetProcMeshSection(Index);
				Parts.emplace_back();
				if (!Source || Source->ProcIndexBuffer.Num() == 0 || Source->ProcVertexBuffer.Num() == 0)
				{
					continue;
				}
				FPart& Part = Parts.back();
				Part.Factory = std::make_unique<FLocalVertexFactory>(ERHIFeatureLevel::SM5, "FPlainProxy");
				TArray<FDynamicMeshVertex> Vertices;
				Vertices.SetNumUninitialized(Source->ProcVertexBuffer.Num());
				for (int32 Point = 0; Point < Vertices.Num(); ++Point)
				{
					const FProcMeshVertex& From = Source->ProcVertexBuffer[Point];
					FDynamicMeshVertex& To = Vertices[Point];
					To.Position = FVector3f(From.Position);
					To.Color = From.Color;
					To.TextureCoordinate[0] = FVector2f(From.UV0);
					To.TextureCoordinate[1] = FVector2f(From.UV1);
					To.TextureCoordinate[2] = FVector2f(From.UV2);
					To.TextureCoordinate[3] = FVector2f(From.UV3);
					To.TangentX = FVector3f(From.Tangent.TangentX);
					To.TangentZ = FVector3f(From.Normal);
					To.TangentZ.Vector.W = From.Tangent.bFlipTangentY ? -127 : 127;
				}
				Part.Corners.Indices = Source->ProcIndexBuffer;
				Part.Buffers.InitFromDynamicVertex(Part.Factory.get(), Vertices, 4);
				BeginInitResource(&Part.Corners);
				Part.Ink = Component->GetMaterial(Index) ? Component->GetMaterial(Index) : UMaterial::GetDefaultMaterial(MD_Surface);
				Part.bShown = Source->bSectionVisible;
			}
		}
		virtual ~FPlainProxy() override
		{
			for (FPart& Part : Parts)
			{
				Part.Buffers.PositionVertexBuffer.ReleaseResource();
				Part.Buffers.StaticMeshVertexBuffer.ReleaseResource();
				Part.Buffers.ColorVertexBuffer.ReleaseResource();
				Part.Corners.ReleaseResource();
				if (Part.Factory)
				{
					Part.Factory->ReleaseResource();
				}
			}
		}
		virtual void DrawStaticElements(FStaticPrimitiveDrawInterface* PDI) override
		{
			PDI->ReserveMemoryForMeshes(static_cast<int32>(Parts.size()));
			for (const FPart& Part : Parts)
			{
				if (!Part.Factory || !Part.bShown)
				{
					continue;
				}
				FMeshBatch Mesh;
				Mesh.Elements[0].IndexBuffer = &Part.Corners;
				Mesh.Elements[0].NumPrimitives = static_cast<uint32>(Part.Corners.Indices.Num() / 3);
				Mesh.Elements[0].MaxVertexIndex = Part.Buffers.PositionVertexBuffer.GetNumVertices() - 1;
				Mesh.VertexFactory = Part.Factory.get();
				Mesh.MaterialRenderProxy = Part.Ink->GetRenderProxy();
				PDI->DrawMesh(Mesh, FLT_MAX);
			}
		}

	private:
		struct FPart
		{
			FStaticMeshVertexBuffers Buffers;
			FDynamicMeshIndexBuffer32 Corners;
			std::unique_ptr<FLocalVertexFactory> Factory;
			UMaterialInterface* Ink = nullptr;
			bool bShown = true;
		};
		std::deque<FPart> Parts; // (a deque: a part never moves once made, and the orders sent to the drawing thread point at it)
	};

	/** OutWay: how each is drawn besides (whether its proxy says its shape stands), which is no part of the picture. */
	inline uint64 Picture(int64& OutPoints, uint64& OutWay)
	{
		const EThread Was = Thread;
		Thread = Drawing;
		// (by whose proxy it is, so that the order the proxies came in does not matter)
		std::vector<std::pair<int32, uint64>> Sums, Ways;
		OutPoints = 0;
		for (const FInScene& Each : Scene)
		{
			uint64 Sum = Mix(0, static_cast<uint64>(Each.Proxy->OfSerial));
			Ways.emplace_back(Each.Proxy->OfSerial, Each.Proxy->SaysDeformable() ? 1 : 0);
			for (const FKeptOrder& Order : Each.Orders)
			{
				const FStaticMeshDataType& Data = Order.Factory->Data;
				const FDynamicMeshIndexBuffer32* Corners = static_cast<const FDynamicMeshIndexBuffer32*>(Order.Corners);
				const bool bAllBound = Data.Places && Data.Ways && Data.Spots && Data.LightSpots && Data.Inks && Data.LightIndex == 0;
				Check(bAllBound, "a model drawn through a vertex factory that was not told all its buffers");
				const bool bAllHeld = bAllBound && Order.Factory->IsInitialized() && Data.Places->IsInitialized() && Data.Ways->IsInitialized() && Data.Inks->IsInitialized() && Corners->IsInitialized();
				Check(!bAllBound || bAllHeld, "a model drawn from buffers the chip does not hold (never filled, or let go under the scene)");
				if (!bAllHeld)
				{
					continue;
				}
				Check(Data.PlacesMade == Data.Places->Made && Data.WaysMade == Data.Ways->Made && Data.SpotsMade == Data.Spots->Made && Data.LightMade == Data.LightSpots->Made && Data.InksMade == Data.Inks->Made,
					"a model drawn through a binding to buffers that the chip has since been sent anew");
				Sum = MixBytes(Sum, Data.Places->Places.data(), Data.Places->Places.size() * sizeof(FVector3f));
				Sum = MixBytes(Sum, Data.Ways->Ways.data(), Data.Ways->Ways.size() * sizeof(FPackedNormal));
				Sum = MixBytes(Sum, Data.Spots->Spots.data(), Data.Spots->Spots.size() * sizeof(FVector2f));
				Sum = MixBytes(Sum, Data.Inks->Inks.data(), Data.Inks->Inks.size() * sizeof(FColor));
				Sum = MixBytes(Sum, Corners->Indices.GetData(), static_cast<size_t>(Corners->Indices.Num()) * 4);
				Sum = Mix(Sum, static_cast<uint64>(Order.Ink->Of->Serial));
				Sum = Mix(Sum, (static_cast<uint64>(Order.Triangles) << 32) | Order.MaxPoint);
				Check(Order.Triangles * 3 == static_cast<uint32>(Corners->Indices.Num()) && Order.MaxPoint + 1 == Data.Places->GetNumVertices(), "a drawing order that does not fit its buffers");
				OutPoints += static_cast<int64>(Data.Places->Places.size());
			}
			Sums.emplace_back(Each.Proxy->OfSerial, Sum);
		}
		Thread = Was;
		std::sort(Sums.begin(), Sums.end());
		std::sort(Ways.begin(), Ways.end());
		uint64 All = 0;
		for (const std::pair<int32, uint64>& Each : Sums)
		{
			All = Mix(All, Each.second);
		}
		OutWay = 0;
		for (const std::pair<int32, uint64>& Each : Ways)
		{
			OutWay = Mix(Mix(OutWay, static_cast<uint64>(Each.first)), Each.second);
		}
		return All;
	}
}
inline FPrimitiveSceneProxy* UProceduralMeshComponent::CreateSceneProxy()
{
	return new Stand::FPlainProxy(this);
}
