#pragma once

// The engine's stand-ins for the still mesh (Campaign/TheaterStillMesh.cpp), so that lean_test.cpp builds the game's own
// file with no engine and plays it: as much of Unreal's procedural mesh, of its render resources, of its scene and of
// its three threads as that file touches, written to do what the engine's do and to complain where the engine would
// fall over or draw rubbish (a buffer let go off the drawing thread, let go twice, never let go, or drawn from after it
// was let go). Written from Unreal 5.8's ProceduralMeshComponent.cpp, PrimitiveSceneProxy.h and StaticMeshResources.h as
// the game's files use them. It proves the file's own logic, not that it builds on the Mac: that is the pre-check's.
// (Tools/map_runs plays the same file on it with tc.Speed.MapRuns: views, their edges, and what is drawn afresh for one
// frame, view by view, came in for that on 26 December 2026. Tools/border_squares builds the map's own border functions
// on it: the lists' other calls, sums of places and the four texture places of a section came in for that the same day.)

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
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
/** A buffer as the chip holds it. */
struct FRHIBuffer
{
	void* Held = nullptr;
	uint32 Bytes = 0;
	bool bLocked = false;
};
enum EResourceLockMode { RLM_WriteOnly };
struct FRHICommandListBase
{
	void* LockBuffer(FRHIBuffer* Buffer, uint32 Offset, uint32 Bytes, EResourceLockMode);
	void UnlockBuffer(FRHIBuffer* Buffer);
};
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
inline void* FRHICommandListBase::LockBuffer(FRHIBuffer* Buffer, uint32 Offset, uint32 Bytes, EResourceLockMode)
{
	Stand::Check(Stand::Thread == Stand::Drawing && Buffer && Buffer->Held && !Buffer->bLocked && Offset + Bytes <= Buffer->Bytes, "a buffer written to that the chip does not hold, or past its end");
	Buffer->bLocked = true;
	return static_cast<unsigned char*>(Buffer->Held) + Offset;
}
inline void FRHICommandListBase::UnlockBuffer(FRHIBuffer* Buffer)
{
	Stand::Check(Buffer->bLocked, "a buffer unlocked that nobody had locked");
	Buffer->bLocked = false;
}
struct FMemory
{
	static void Memcpy(void* To, const void* From, SIZE_T Bytes) { std::memcpy(To, From, Bytes); }
};
struct FPlatformTime
{
	static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
	static uint64 Cycles64() { return static_cast<uint64>(std::chrono::steady_clock::now().time_since_epoch().count()); }
	static double GetSecondsPerCycle64() { return static_cast<double>(std::chrono::steady_clock::period::num) / static_cast<double>(std::chrono::steady_clock::period::den); }
};
namespace Stand
{
	inline std::vector<std::string> Said; // the log's lines
	inline void Say(const char* Format, ...)
	{
		char Line[1024];
		va_list Rest;
		va_start(Rest, Format);
		std::vsnprintf(Line, sizeof(Line), Format, Rest);
		va_end(Rest);
		Said.emplace_back(Line);
	}
}
#define UE_LOG(Category, Verbosity, Format, ...) Stand::Say(Format __VA_OPT__(, ) __VA_ARGS__)
#define ENQUEUE_RENDER_COMMAND(Name) Stand::Enqueue
#define MoveTemp(What) std::move(What)
inline bool IsInGameThread() { return Stand::Thread == Stand::Game; }
inline bool IsInRenderingThread() { return Stand::Thread == Stand::Drawing; }

// ---- lists, words, numbers ----

template <class T> class TArray
{
	using FHeld = std::conditional_t<std::is_same_v<T, bool>, std::deque<bool>, std::vector<T>>; // (a vector of bools gives no bool& out)

public:
	TArray() = default;
	TArray(const T* From, int32 Count) : Held(From, From + Count) {}
	int32 Num() const { return static_cast<int32>(Held.size()); }
	void SetNumUninitialized(int32 Count) { Held.resize(static_cast<size_t>(Count)); }
	void SetNum(int32 Count) { Held.resize(static_cast<size_t>(Count)); }
	void SetNumZeroed(int32 Count) { Held.resize(static_cast<size_t>(Count), T()); }
	void Init(const T& One, int32 Count) { Held.assign(static_cast<size_t>(Count), One); }
	void Empty() { FHeld().swap(Held); } // (as the engine's: its memory goes back)
	void Reset() { Held.clear(); }
	void Reserve(int32 Count) { Held.reserve(static_cast<size_t>(Count)); }
	int32 Add(const T& One) { Held.push_back(One); return Num() - 1; }
	template <class... TGiven> void Emplace(TGiven&&... Given) { Held.emplace_back(std::forward<TGiven>(Given)...); }
	T& AddDefaulted_GetRef() { Held.emplace_back(); return Held.back(); }
	void Append(const TArray& Other) { Held.insert(Held.end(), Other.Held.begin(), Other.Held.end()); }
	void RemoveAt(int32 Index)
	{
		Stand::Check(IsValidIndex(Index), "a list's entry taken out past its end");
		Held.erase(Held.begin() + Index);
	}
	void Sort() { std::sort(Held.begin(), Held.end()); }
	template <class TBefore> void Sort(TBefore Before) { std::sort(Held.begin(), Held.end(), Before); }
	template <class TIs> int32 IndexOfByPredicate(TIs Is) const
	{
		const auto Found = std::find_if(Held.begin(), Held.end(), Is);
		return Found == Held.end() ? -1 : static_cast<int32>(Found - Held.begin());
	}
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
	FHeld Held;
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
	static const FVector2D ZeroVector;
	FVector2D operator+(const FVector2D& B) const { return FVector2D{ X + B.X, Y + B.Y }; }
	FVector2D operator-(const FVector2D& B) const { return FVector2D{ X - B.X, Y - B.Y }; }
	FVector2D operator*(double By) const { return FVector2D{ X * By, Y * By }; }
	FVector2D operator/(double By) const { return FVector2D{ X / By, Y / By }; }
	double Size() const { return std::sqrt(X * X + Y * Y); }
	static double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }
	static double DotProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
};
inline const FVector2D FVector2D::ZeroVector{};
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	static const FVector UpVector, OneVector;
	FVector operator-(const FVector& B) const { return FVector{ X - B.X, Y - B.Y, Z - B.Z }; }
	/** The way that stands on both. */
	FVector operator^(const FVector& B) const { return FVector{ Y * B.Z - Z * B.Y, Z * B.X - X * B.Z, X * B.Y - Y * B.X }; }
	bool operator==(const FVector& B) const { return X == B.X && Y == B.Y && Z == B.Z; }
	bool Equals(const FVector& B, double Tolerance) const { return std::fabs(X - B.X) <= Tolerance && std::fabs(Y - B.Y) <= Tolerance && std::fabs(Z - B.Z) <= Tolerance; }
	static double Dist(const FVector& A, const FVector& B) { return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z)); }
};
inline const FVector FVector::UpVector{ 0.0, 0.0, 1.0 };
inline const FVector FVector::OneVector{ 1.0, 1.0, 1.0 };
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
struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor(float InR, float InG, float InB) : R(InR), G(InG), B(InB) {}
};
/** How a model stands in the world: rows, as the engine's, the place in the fourth. */
struct FMatrix
{
	double M[4][4] = { { 1.0, 0.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0, 0.0 }, { 0.0, 0.0, 1.0, 0.0 }, { 0.0, 0.0, 0.0, 1.0 } };
	FVector GetOrigin() const { return FVector{ M[3][0], M[3][1], M[3][2] }; }
	bool Equals(const FMatrix& Other, double Tolerance) const
	{
		for (int Row = 0; Row < 4; ++Row)
		{
			for (int Column = 0; Column < 4; ++Column)
			{
				if (std::fabs(M[Row][Column] - Other.M[Row][Column]) > Tolerance)
				{
					return false;
				}
			}
		}
		return true;
	}
	FVector TransformPosition(const FVector& V) const
	{
		return FVector{ V.X * M[0][0] + V.Y * M[1][0] + V.Z * M[2][0] + M[3][0], V.X * M[0][1] + V.Y * M[1][1] + V.Z * M[2][1] + M[3][1], V.X * M[0][2] + V.Y * M[1][2] + V.Z * M[2][2] + M[3][2] };
	}
};
/** Where a model stands: moved and grown, and as unturned as everything on the map's table (none of the tests turns one). */
struct FQuat
{
	bool IsIdentity(double = 0.0) const { return true; }
};
struct FTransform
{
	FVector Place, Size = FVector::OneVector;
	FQuat GetRotation() const { return FQuat(); }
	const FVector& GetLocation() const { return Place; }
	const FVector& GetScale3D() const { return Size; }
	bool Equals(const FTransform& Other, double Tolerance) const { return Place.Equals(Other.Place, Tolerance) && Size.Equals(Other.Size, Tolerance); }
};
struct FTranslationMatrix : FMatrix
{
	explicit FTranslationMatrix(const FVector& To)
	{
		M[3][0] = To.X;
		M[3][1] = To.Y;
		M[3][2] = To.Z;
	}
};
/** A plane as the engine's: what lies on the side its way points to is outside. */
struct FPlane
{
	double X = 0.0, Y = 0.0, Z = 0.0, W = 0.0;
};
/** A picture's edges as planes. */
struct FConvexVolume
{
	std::vector<FPlane> Planes;
	/** As the engine's: no, only where the whole box lies outside of one plane. */
	bool IntersectBox(const FVector& Origin, const FVector& Extent) const
	{
		for (const FPlane& Each : Planes)
		{
			const double Out = Origin.X * Each.X + Origin.Y * Each.Y + Origin.Z * Each.Z - Each.W;
			if (Out > Extent.X * std::fabs(Each.X) + Extent.Y * std::fabs(Each.Y) + Extent.Z * std::fabs(Each.Z))
			{
				return false;
			}
		}
		return true;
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
	virtual void Gone() {}
	void ReleaseResource()
	{
		Stand::Check(Stand::Thread == Stand::Drawing, "a buffer let go off the drawing thread");
		if (bHeld)
		{
			bHeld = false;
			--Stand::Resources;
			Stand::ChipBytes -= Bytes();
			Gone();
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
	FRHIBuffer* VertexBufferRHI = nullptr; // (the engine holds a counted pointer; it is empty while the chip holds nothing)
	virtual int64 Bytes() const override { return static_cast<int64>(Inks.size() * sizeof(FColor)); }
	virtual void Sent() override
	{
		OnTheChip.Held = Inks.data();
		OnTheChip.Bytes = static_cast<uint32>(Inks.size() * sizeof(FColor));
		VertexBufferRHI = &OnTheChip;
	}
	virtual void Gone() override { VertexBufferRHI = nullptr; }
	void BindColorVertexBuffer(const FVertexFactory*, FStaticMeshDataType& Data) const
	{
		Stand::Check(IsInitialized(), "a buffer bound that the chip does not hold");
		Data.Inks = this;
		Data.InksMade = Made;
	}

private:
	FRHIBuffer OnTheChip;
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
	template <class T> bool IsA() const { return dynamic_cast<const T*>(this) != nullptr; }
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
template <class T, class TFrom> const T* Cast(const TFrom* From)
{
	return dynamic_cast<const T*>(From);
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

enum EConsoleVariableFlags { ECVF_Default, ECVF_RenderThreadSafe };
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
	TAutoConsoleVariable(const TCHAR* Name, T Default, const TCHAR*, EConsoleVariableFlags = ECVF_Default) : Value(Default) { Stand::Switches.emplace_back(Name, &Value); }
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
	virtual ~FMaterialRenderProxy() = default;
	const UMaterialInterface* Of = nullptr;
};
/** One material in another colour, for one frame. */
struct FColoredMaterialRenderProxy : FMaterialRenderProxy
{
	FColoredMaterialRenderProxy(const FMaterialRenderProxy* Parent, const FLinearColor&) { Of = Parent ? Parent->Of : nullptr; }
};
class UMaterialInterface : public UObject
{
public:
	UMaterialInterface() { Proxy.Of = this; }
	bool bMasked = false; // (the test's: a material that cuts its shape out)
	bool bMovesPoints = false; // (the test's: one that moves its points)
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
class UEngine
{
public:
	UMaterial* WireframeMaterial = nullptr;
};
inline UEngine TheEngine;
inline UEngine* GEngine = &TheEngine;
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
struct FViewMatrices
{
	FVector Eye;
	const FVector& GetViewOrigin() const { return Eye; }
};
struct FSceneView
{
	FConvexVolume ViewFrustum;
	FViewMatrices ViewMatrices;
};
struct FEngineShowFlags
{
	bool Wireframe = false;
};
struct FSceneViewFamily
{
	FEngineShowFlags EngineShowFlags;
};
inline bool AllowDebugViewmodes() { return true; }
/** What the chip is told of a model besides its points, made for one frame. */
struct FPrimitiveUniformShaderParametersBuilder
{
	int32 OfSerial = 0;
};
struct FPrimitiveUniformBuffer
{
	int32 OfSerial = 0;
};
class FDynamicPrimitiveUniformBuffer
{
public:
	void Set(FRHICommandListBase&, const FPrimitiveUniformShaderParametersBuilder& Builder) { UniformBuffer.OfSerial = Builder.OfSerial; }
	FPrimitiveUniformBuffer UniformBuffer;
};
enum EPrimitiveType { PT_TriangleList };
enum ESceneDepthPriorityGroup { SDPG_World };
struct FMeshBatchElement
{
	const FIndexBuffer* IndexBuffer = nullptr;
	uint32 FirstIndex = 0, NumPrimitives = 0, MinVertexIndex = 0, MaxVertexIndex = 0;
	const FPrimitiveUniformBuffer* PrimitiveUniformBufferResource = nullptr;
};
struct FMeshBatch
{
	FMeshBatchElement Elements[1];
	const FLocalVertexFactory* VertexFactory = nullptr;
	const FMaterialRenderProxy* MaterialRenderProxy = nullptr;
	bool ReverseCulling = false, bWireframe = false;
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
/** What the models drawn afresh hand over for one frame, view by view, in their order. */
class FMeshElementCollector
{
public:
	FMeshBatch& AllocateMesh()
	{
		Batches.emplace_back();
		return Batches.back();
	}
	void AddMesh(int32 View, FMeshBatch& Mesh)
	{
		Stand::Check(Mesh.VertexFactory && Mesh.Elements[0].IndexBuffer && Mesh.MaterialRenderProxy && Mesh.Elements[0].PrimitiveUniformBufferResource, "a frame's batch with nothing to draw from");
		Stand::Check(Mesh.Elements[0].NumPrimitives > 0, "a frame's batch without a triangle");
		Added.emplace_back(View, &Mesh);
	}
	template <class T> T& AllocateOneFrameResource()
	{
		OneFrame.emplace_back();
		return OneFrame.back();
	}
	void RegisterOneFrameMaterialProxy(FMaterialRenderProxy* Proxy) { Proxies.emplace_back(Proxy); }
	FRHICommandListBase& GetRHICommandList() { return List; }
	std::vector<std::pair<int32, const FMeshBatch*>> Added; // (the test's to read)

private:
	std::deque<FMeshBatch> Batches;
	std::deque<FDynamicPrimitiveUniformBuffer> OneFrame;
	std::vector<std::unique_ptr<FMaterialRenderProxy>> Proxies;
	FRHICommandListBase List;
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
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>&, const FSceneViewFamily&, uint32, FMeshElementCollector&) const {}
	const FMatrix& GetLocalToWorld() const { return StandsHere; }
	void BuildUniformShaderParameters(FPrimitiveUniformShaderParametersBuilder& Builder) const { Builder.OfSerial = OfSerial; }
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
	FMatrix StandsHere; // (the drawing thread's, once the proxy is made)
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
		uint32 Triangles = 0, MaxPoint = 0, First = 0;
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
			To.Orders.push_back(FKeptOrder{ Mesh.VertexFactory, Mesh.Elements[0].IndexBuffer, Mesh.MaterialRenderProxy, Mesh.Elements[0].NumPrimitives, Mesh.Elements[0].MaxVertexIndex, Mesh.Elements[0].FirstIndex });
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

	/** One proxy's drawing in one view, as the scene goes about it: its kept orders where it says that it is drawn the
	 * kept way, or what it hands over for this frame alone. */
	struct FShown
	{
		const FPrimitiveSceneProxy* Proxy = nullptr;
		bool bAfresh = false;
		std::vector<FKeptOrder> Orders;
	};
	inline std::vector<FShown> DrawnIn(const std::vector<const FSceneView*>& Views, size_t Which, const FSceneViewFamily& Family)
	{
		const EThread Was = Thread;
		Thread = Drawing;
		std::vector<FShown> Out;
		TArray<const FSceneView*> List;
		for (const FSceneView* Each : Views)
		{
			List.Add(Each);
		}
		for (const FInScene& Each : Scene)
		{
			const FPrimitiveViewRelevance How = Each.Proxy->GetViewRelevance(Views[Which]);
			Check(How.bStaticRelevance != How.bDynamicRelevance, "a model drawn both ways in one frame, or neither");
			FShown Next;
			Next.Proxy = Each.Proxy;
			Next.bAfresh = How.bDynamicRelevance;
			if (How.bStaticRelevance)
			{
				Next.Orders = Each.Orders;
			}
			else
			{
				FMeshElementCollector Collector;
				Each.Proxy->GetDynamicMeshElements(List, Family, 1u << Which, Collector);
				for (const std::pair<int32, const FMeshBatch*>& Batch : Collector.Added)
				{
					Check(Batch.first == static_cast<int32>(Which), "a batch for a view that was not asked for");
					const FMeshBatchElement& Element = Batch.second->Elements[0];
					Check(Element.PrimitiveUniformBufferResource->OfSerial == Each.Proxy->OfSerial, "a batch that says it is another model's");
					// (a wire-frame's ink goes with the frame: what is kept is the material behind it)
					Next.Orders.push_back(FKeptOrder{ Batch.second->VertexFactory, Element.IndexBuffer, Batch.second->bWireframe ? nullptr : Batch.second->MaterialRenderProxy, Element.NumPrimitives, Element.MaxVertexIndex, Element.FirstIndex });
				}
			}
			Out.push_back(std::move(Next));
		}
		Thread = Was;
		return Out;
	}
}

// ---- components ----

class FRegisterComponentContext;
class AActor : public UObject
{
};
namespace ECollisionEnabled
{
	enum Type { NoCollision };
}
class UActorComponent : public UObject
{
public:
	AActor* GetOwner() const { return dynamic_cast<AActor*>(Outer); }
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
		if (bNew != CastShadow)
		{
			CastShadow = bNew;
			MarkRenderStateDirty();
		}
	}
	/** As the engine's: a move goes to the proxy that stands, and no new one is made. */
	void SetStands(const FMatrix& To)
	{
		Stands = To;
		if (FPrimitiveSceneProxy* Its = SceneProxy)
		{
			Stand::Enqueue([Its, To](FRHICommandListImmediate&) { Its->StandsHere = To; });
		}
	}
	/** (Its place on the table is its place in the world: every model of the tests hangs from the root.) */
	void SetRelativeTransform(const FTransform& To)
	{
		Relative = To;
		FMatrix Place;
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			Place.M[Axis][Axis] = Axis == 0 ? To.Size.X : Axis == 1 ? To.Size.Y : To.Size.Z;
			Place.M[3][Axis] = Axis == 0 ? To.Place.X : Axis == 1 ? To.Place.Y : To.Place.Z;
		}
		SetStands(Place);
	}
	const FTransform& GetRelativeTransform() const { return Relative; }
	const FTransform& GetComponentTransform() const { return Relative; }
	void SetupAttachment(UObject*) {}
	void SetCollisionEnabled(ECollisionEnabled::Type) {}
	void SetTranslucentSortPriority(int32 To)
	{
		if (To != TranslucencySortPriority)
		{
			TranslucencySortPriority = To;
			MarkRenderStateDirty();
		}
	}
	int32 TranslucencySortPriority = 0;
	bool CastShadow = true;
	FMatrix Stands;
	bool IsVisible() const { return bVisible; }
	FPrimitiveSceneProxy* SceneProxy = nullptr;

private:
	bool bVisible = true;
	FTransform Relative;
};
inline FPrimitiveSceneProxy::FPrimitiveSceneProxy(const UPrimitiveComponent* InComponent) : OfSerial(InComponent->Serial), StandsHere(InComponent->Stands)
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
			All.bUsesWorldPositionOffset = All.bUsesWorldPositionOffset || (Each && Each->bMovesPoints);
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
		const TArray<FVector2D> None;
		CreateMeshSection(SectionIndex, Vertices, Triangles, Normals, UV0, None, None, None, VertexColors, Tangents, bCreateCollision);
	}
	void CreateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0,
		const TArray<FVector2D>& UV1, const TArray<FVector2D>& UV2, const TArray<FVector2D>& UV3, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision)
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
			Vertex.UV1 = UV1.Num() == NumVerts ? UV1[VertIdx] : FVector2D();
			Vertex.UV2 = UV2.Num() == NumVerts ? UV2[VertIdx] : FVector2D();
			Vertex.UV3 = UV3.Num() == NumVerts ? UV3[VertIdx] : FVector2D();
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
	/** The engine's own two calls that change a section in place: what the game's side keeps, and an order to the
	 * proxy, which they take for the engine's own without asking. */
	void SetMeshSectionVisible(int32 SectionIndex, bool bNewVisibility);
	bool IsMeshSectionVisible(int32 SectionIndex) const { return SectionIndex < ProcMeshSections.Num() && ProcMeshSections[SectionIndex].bSectionVisible; }
	void UpdateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents);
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

		/** (The engine's own is drawn afresh every frame, each shown section whole.) */
		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView*) const override
		{
			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = Result.bDynamicRelevance = Result.bRenderInMainPass = true;
			return Result;
		}
		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily&, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			for (const FPart& Part : Parts)
			{
				for (int32 View = 0; Part.Factory && Part.bShown && View < Views.Num(); ++View)
				{
					if (!(VisibilityMap & (1u << View)))
					{
						continue;
					}
					FDynamicPrimitiveUniformBuffer& Uniforms = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
					FPrimitiveUniformShaderParametersBuilder Builder;
					BuildUniformShaderParameters(Builder);
					Uniforms.Set(Collector.GetRHICommandList(), Builder);
					FMeshBatch& Mesh = Collector.AllocateMesh();
					Mesh.Elements[0].PrimitiveUniformBufferResource = &Uniforms.UniformBuffer;
					Mesh.Elements[0].IndexBuffer = &Part.Corners;
					Mesh.Elements[0].NumPrimitives = static_cast<uint32>(Part.Corners.Indices.Num() / 3);
					Mesh.Elements[0].MaxVertexIndex = Part.Buffers.PositionVertexBuffer.GetNumVertices() - 1;
					Mesh.VertexFactory = Part.Factory.get();
					Mesh.MaterialRenderProxy = Part.Ink->GetRenderProxy();
					Collector.AddMesh(View, Mesh);
				}
			}
		}
		void Show(int32 Index, bool bShown)
		{
			if (static_cast<size_t>(Index) < Parts.size())
			{
				Parts[static_cast<size_t>(Index)].bShown = bShown;
			}
		}
		/** (The inks: the only thing that the game changes so.) */
		void Take(FRHICommandListBase& RHICmdList, int32 Index, const TArray<FProcMeshVertex>& Points)
		{
			if (static_cast<size_t>(Index) >= Parts.size() || !Parts[static_cast<size_t>(Index)].Factory || Parts[static_cast<size_t>(Index)].Buffers.PositionVertexBuffer.Places.size() != static_cast<size_t>(Points.Num()))
			{
				return;
			}
			FRHIBuffer* Buffer = Parts[static_cast<size_t>(Index)].Buffers.ColorVertexBuffer.VertexBufferRHI;
			FColor* To = static_cast<FColor*>(RHICmdList.LockBuffer(Buffer, 0, static_cast<uint32>(Points.Num()) * 4u, RLM_WriteOnly));
			for (int32 Point = 0; Point < Points.Num(); ++Point)
			{
				To[Point] = Points[Point].Color;
			}
			RHICmdList.UnlockBuffer(Buffer);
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
inline void UProceduralMeshComponent::SetMeshSectionVisible(int32 SectionIndex, bool bNewVisibility)
{
	if (SectionIndex >= ProcMeshSections.Num())
	{
		return;
	}
	ProcMeshSections[SectionIndex].bSectionVisible = bNewVisibility;
	if (SceneProxy)
	{
		Stand::FPlainProxy* Its = dynamic_cast<Stand::FPlainProxy*>(SceneProxy);
		Stand::Check(Its != nullptr, "the engine's SetMeshSectionVisible on a model whose proxy is not the engine's");
		if (Its)
		{
			Stand::Enqueue([Its, SectionIndex, bNewVisibility](FRHICommandListImmediate&) { Its->Show(SectionIndex, bNewVisibility); });
		}
	}
}
inline void UProceduralMeshComponent::UpdateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents)
{
	if (SectionIndex >= ProcMeshSections.Num() || Vertices.Num() != ProcMeshSections[SectionIndex].ProcVertexBuffer.Num())
	{
		return;
	}
	TArray<FProcMeshVertex>& Points = ProcMeshSections[SectionIndex].ProcVertexBuffer;
	for (int32 Point = 0; Point < Points.Num(); ++Point)
	{
		Points[Point].Position = Vertices[Point];
		Points[Point].Normal = Normals.Num() == Points.Num() ? Normals[Point] : Points[Point].Normal;
		Points[Point].UV0 = UV0.Num() == Points.Num() ? UV0[Point] : Points[Point].UV0;
		Points[Point].Color = VertexColors.Num() == Points.Num() ? VertexColors[Point] : Points[Point].Color;
		Points[Point].Tangent = Tangents.Num() == Points.Num() ? Tangents[Point] : Points[Point].Tangent;
	}
	if (SceneProxy)
	{
		Stand::FPlainProxy* Its = dynamic_cast<Stand::FPlainProxy*>(SceneProxy);
		Stand::Check(Its != nullptr, "the engine's UpdateMeshSection on a model whose proxy is not the engine's");
		if (Its)
		{
			Stand::Enqueue([Its, SectionIndex, Points](FRHICommandListImmediate& RHICmdList) { Its->Take(RHICmdList, SectionIndex, Points); });
		}
	}
}
