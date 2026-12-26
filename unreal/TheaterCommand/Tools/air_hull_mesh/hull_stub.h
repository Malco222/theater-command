#pragma once

// A small stand-in for Unreal: what Battle/AirHull.cpp and Battle/StraightMesh.cpp ask of the engine and no more, so that the
// game's own files are compiled and run in the cloud (hull_mesh_test.cpp; and Tools/quick_planes). Names only, no engine
// code: BuildFromMeshDescriptions fills a level as what is known of Unreal's fast build has it (eight pairs of coordinates a
// point, the third way worked out across the other two, colours through linear light and back, the triangles by their polygon
// group and in their order there, one section a group that has any, on the material of the group's slot). Not for the game.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using int32 = std::int32_t;
using uint32 = std::uint32_t;
using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint64 = std::uint64_t;
using TCHAR = wchar_t;
#define TEXT_IN(X) L##X
#define TEXT(X) TEXT_IN(X)
#define UTF8_TO_TCHAR(X) std::wstring(X, X + std::strlen(X)).c_str()
#define WITH_EDITOR 1
#define MAX_STATIC_MESH_LODS 8
#define MAX_STATIC_TEXCOORDS 8
#define TRACE_CPUPROFILER_EVENT_SCOPE(Name)
#define check(X) do { if (!(X)) { std::printf("check failed: %s\n", #X); std::abort(); } } while (false)

/** Which thread is the game's (the one the test begins on). */
inline const std::thread::id StubGame = std::this_thread::get_id();
inline bool IsInGameThread() { return std::this_thread::get_id() == StubGame; }
template <class T> struct TNumericLimits { static constexpr T Max() { return std::numeric_limits<T>::max(); } };
/** A console variable: the test turns it by its name. */
struct StubVars { static inline std::map<std::wstring, std::atomic<int32>*> All; };
template <class T> struct TAutoConsoleVariable
{
	mutable std::atomic<int32> Now;
	TAutoConsoleVariable(const TCHAR* Name, T At, const TCHAR*) : Now(At) { StubVars::All[Name] = &Now; }
	T GetValueOnAnyThread() const { return Now; }
	T GetValueOnGameThread() const { return Now; }
};

template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }

template <class T> class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> Of) : V(Of) {}
	int32 Num() const { return static_cast<int32>(V.size()); }
	bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); }
	T* GetData() { return V.data(); }
	const T* GetData() const { return V.data(); }
	int32 Add(const T& One) { V.push_back(One); return Num() - 1; }
	int32 Add(T&& One) { V.push_back(std::move(One)); return Num() - 1; }
	T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	template <class... A> T& Emplace_GetRef(A&&... With) { V.emplace_back(std::forward<A>(With)...); return V.back(); }
	template <class... A> int32 Emplace(A&&... With) { V.emplace_back(std::forward<A>(With)...); return Num() - 1; }
	void Append(const TArray& Of) { V.insert(V.end(), Of.V.begin(), Of.V.end()); }
	void Reserve(int32 N) { V.reserve(static_cast<size_t>(N)); }
	void Empty() { V = {}; }
	void SetNum(int32 N) { V.resize(static_cast<size_t>(N)); }
	void SetNumZeroed(int32 N) { V.assign(static_cast<size_t>(N), T()); }
	decltype(auto) operator[](int32 At) { check(IsValidIndex(At)); return V[static_cast<size_t>(At)]; }
	decltype(auto) operator[](int32 At) const { check(IsValidIndex(At)); return V[static_cast<size_t>(At)]; }
	auto begin() { return V.begin(); }
	auto end() { return V.end(); }
	auto begin() const { return V.begin(); }
	auto end() const { return V.end(); }

private:
	std::vector<T> V;
};
template <class T> struct TArrayView
{
	T* At = nullptr;
	int32 Count = 0;
	TArrayView(T* InAt, int32 InCount) : At(InAt), Count(InCount) {}
	TArrayView(TArray<T>& Of) : At(Of.GetData()), Count(Of.Num()) {}
	int32 Num() const { return Count; }
	T* begin() const { return At; }
	T* end() const { return At + Count; }
};
template <class A, class B> struct TPair { A Key; B Value; };
template <class K, class T> class TMap
{
public:
	void Add(const K& Key, const T& Value) { FindOrAdd(Key) = Value; }
	T* Find(const K& Key) { for (TPair<K, T>& One : All) if (One.Key == Key) return &One.Value; return nullptr; }
	const T* Find(const K& Key) const { return const_cast<TMap*>(this)->Find(Key); }
	T& FindOrAdd(const K& Key) { if (T* Has = Find(Key)) return *Has; All.push_back({ Key, T() }); return All.back().Value; }
	void Remove(const K& Key) { All.erase(std::remove_if(All.begin(), All.end(), [&Key](const TPair<K, T>& One) { return One.Key == Key; }), All.end()); }
	int32 Num() const { return static_cast<int32>(All.size()); }
	auto begin() { return All.begin(); }
	auto end() { return All.end(); }
	struct FIterator
	{
		std::vector<TPair<K, T>>& Of;
		size_t At = 0;
		explicit operator bool() const { return At < Of.size(); }
		FIterator& operator++() { ++At; return *this; }
		T& Value() const { return Of[At].Value; }
		void RemoveCurrent() { Of.erase(Of.begin() + static_cast<std::ptrdiff_t>(At)); --At; }
	};
	FIterator CreateIterator() { return { All }; }

private:
	std::vector<TPair<K, T>> All;
};
template <class T> class TSet
{
public:
	void Add(const T& One) { S.insert(One); }
	bool Contains(const T& One) const { return S.count(One) > 0; }

private:
	std::set<T> S;
};

enum class ESPMode { NotThreadSafe, ThreadSafe };
template <class T, ESPMode Mode = ESPMode::ThreadSafe> class TSharedPtr
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::nullptr_t) {}
	explicit TSharedPtr(std::shared_ptr<T> Of) : P(std::move(Of)) {}
	template <class O> TSharedPtr(const TSharedPtr<O, Mode>& Of) : P(Of.Kept()) {}
	T* operator->() const { return P.get(); }
	T& operator*() const { check(P); return *P; }
	T* Get() const { return P.get(); }
	bool IsValid() const { return P != nullptr; }
	void Reset() { P.reset(); }
	const std::shared_ptr<T>& Kept() const { return P; }

private:
	std::shared_ptr<T> P;
};
template <class T, ESPMode Mode> class TWeakPtr
{
public:
	TWeakPtr() = default;
	explicit TWeakPtr(const TSharedPtr<T, Mode>& Of) : P(Of.Kept()) {}
	TSharedPtr<T, Mode> Pin() const { return TSharedPtr<T, Mode>(P.lock()); }

private:
	std::weak_ptr<T> P;
};
template <class T, ESPMode Mode> TSharedPtr<T, Mode> MakeShared() { return TSharedPtr<T, Mode>(std::make_shared<T>()); }
template <class T> class TUniquePtr
{
	using FEach = std::remove_extent_t<T>;

public:
	TUniquePtr() = default;
	TUniquePtr(std::nullptr_t) {}
	explicit TUniquePtr(std::unique_ptr<T>&& Of) : P(std::move(Of)) {}
	bool IsValid() const { return P != nullptr; }
	FEach* Get() const { return P.get(); }
	FEach* operator->() const { return P.get(); }
	FEach& operator*() const { return *P; }
	FEach& operator[](int32 At) const { return P.get()[At]; }

private:
	std::unique_ptr<T> P;
};
template <class T> TUniquePtr<T> MakeUnique() { return TUniquePtr<T>(std::make_unique<T>()); }
template <class T> TUniquePtr<T> MakeUnique(size_t N) { return TUniquePtr<T>(std::make_unique<T>(N)); }
template <class T> struct TWeakObjectPtr
{
	T* P = nullptr;
	TWeakObjectPtr& operator=(T* Of) { P = Of; return *this; }
	T* Get() const { return P; }
	bool IsValid() const { return P != nullptr; }
};
template <class T> struct TObjectPtr
{
	T* P = nullptr;
	TObjectPtr(T* Of) : P(Of) {}
	T* Get() const { return P; }
};

struct FMath
{
	template <class T> static T Max(T X, T Y) { return X > Y ? X : Y; }
	template <class T> static T Min(T X, T Y) { return X < Y ? X : Y; }
	template <class T> static T Clamp(T X, T Lo, T Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	static double Tan(double X) { return std::tan(X); }
	static float Pow(float X, float P) { return std::pow(X, P); }
	static double DegreesToRadians(double X) { return X * (3.14159265358979323846 / 180.0); }
};

struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	explicit FVector(double Of) : X(Of), Y(Of), Z(Of) {}
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	explicit FVector(const struct FVector3f& Of);
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	static const FVector ZeroVector;
	FVector operator+(const FVector& O) const { return FVector(X + O.X, Y + O.Y, Z + O.Z); }
	FVector operator-(const FVector& O) const { return FVector(X - O.X, Y - O.Y, Z - O.Z); }
	FVector operator*(double K) const { return FVector(X * K, Y * K, Z * K); }
	FVector operator/(double K) const { return FVector(X / K, Y / K, Z / K); }
};
inline const FVector FVector::ZeroVector(0.0, 0.0, 0.0);
struct FVector3f
{
	float X = 0.0f, Y = 0.0f, Z = 0.0f;
	FVector3f() = default;
	FVector3f(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
	explicit FVector3f(const FVector& Of) : X(static_cast<float>(Of.X)), Y(static_cast<float>(Of.Y)), Z(static_cast<float>(Of.Z)) {}
	static const FVector3f ZeroVector, UpVector, ForwardVector, RightVector;
	FVector3f operator-() const { return FVector3f(-X, -Y, -Z); }
	FVector3f operator*(float K) const { return FVector3f(X * K, Y * K, Z * K); }
	FVector3f GetSafeNormal(float Tolerance = 1.e-8f, const FVector3f& IfZero = ZeroVector) const
	{
		const float Sum = X * X + Y * Y + Z * Z;
		if (Sum == 1.0f) return *this;
		if (Sum < Tolerance) return IfZero;
		const float K = 1.0f / std::sqrt(Sum);
		return FVector3f(X * K, Y * K, Z * K);
	}
	static FVector3f CrossProduct(const FVector3f& A, const FVector3f& B) { return FVector3f(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
};
inline const FVector3f FVector3f::ZeroVector(0.0f, 0.0f, 0.0f);
inline const FVector3f FVector3f::UpVector(0.0f, 0.0f, 1.0f);
inline const FVector3f FVector3f::ForwardVector(1.0f, 0.0f, 0.0f);
inline const FVector3f FVector3f::RightVector(0.0f, 1.0f, 0.0f);
inline FVector::FVector(const FVector3f& Of) : X(static_cast<double>(Of.X)), Y(static_cast<double>(Of.Y)), Z(static_cast<double>(Of.Z)) {}
struct FVector2f
{
	float X = 0.0f, Y = 0.0f;
	FVector2f() = default;
	FVector2f(float InX, float InY) : X(InX), Y(InY) {}
	static const FVector2f ZeroVector;
};
inline const FVector2f FVector2f::ZeroVector(0.0f, 0.0f);
struct FVector2D { double X = 0.0, Y = 0.0; FVector2D() = default; FVector2D(double InX, double InY) : X(InX), Y(InY) {} };
struct FColor
{
	uint8 R = 0, G = 0, B = 0, A = 0;
	FColor() = default;
	FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : R(InR), G(InG), B(InB), A(InA) {}
	static const FColor White;
};
inline const FColor FColor::White(255, 255, 255, 255);
struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor() = default;
	explicit FLinearColor(const FColor& C) : R(Of(C.R)), G(Of(C.G)), B(Of(C.B)), A(static_cast<float>(C.A) / 255.0f) {}
	static float Of(uint8 V)
	{
		static const std::vector<float> All = []() { std::vector<float> Out; for (int I = 0; I < 256; ++I) { const double S = I / 255.0; Out.push_back(static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4))); } return Out; }();
		return All[V];
	}
	static uint8 Back(float V) { const double L = std::clamp(static_cast<double>(V), 0.0, 1.0), S = L <= 0.0031308 ? L * 12.92 : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055; return static_cast<uint8>(std::floor(S * 255.0 + 0.5)); }
	FColor ToFColor(bool) const { return FColor(Back(R), Back(G), Back(B), static_cast<uint8>(std::floor(static_cast<double>(A) * 255.0 + 0.5))); }
};
struct FVector4f { FLinearColor Of; FVector4f() = default; explicit FVector4f(const FLinearColor& In) : Of(In) {} };
enum EForceInit { ForceInit };
struct FBox
{
	FVector Min, Max;
	uint8 IsValid = 0;
	explicit FBox(EForceInit) {}
	FBox(const FVector& InMin, const FVector& InMax) : Min(InMin), Max(InMax), IsValid(1) {}
	FBox& operator+=(const FVector& P)
	{
		Min = IsValid ? FVector(std::min(Min.X, P.X), std::min(Min.Y, P.Y), std::min(Min.Z, P.Z)) : P;
		Max = IsValid ? FVector(std::max(Max.X, P.X), std::max(Max.Y, P.Y), std::max(Max.Z, P.Z)) : P;
		IsValid = 1;
		return *this;
	}
	void GetCenterAndExtents(FVector& Centre, FVector& Extent) const { Extent = (Max - Min) * 0.5; Centre = Min + Extent; }
};
struct FBoxSphereBounds
{
	FVector Origin, BoxExtent;
	double SphereRadius = 0.0;
	FBoxSphereBounds() = default;
	explicit FBoxSphereBounds(EForceInit) {}
	FBox GetBox() const { return FBox(Origin - BoxExtent, Origin + BoxExtent); }
};

struct FString
{
	std::wstring S;
	FString() = default;
	FString(const TCHAR* Of) : S(Of) {}
	const TCHAR* operator*() const { return S.c_str(); }
	friend FString operator/(const FString& A, const TCHAR* B) { return FString((A.S + L"/" + B).c_str()); }
	friend FString operator/(const FString& A, const FString& B) { return A / *B; }
	friend bool operator==(const FString& A, const FString& B) { return A.S == B.S; }
	template <class... A> static FString Printf(const TCHAR* Format, A... With)
	{
		wchar_t Room[1024];
		std::wstring As(Format); // (the engine's %s is this library's %ls)
		for (size_t At = 0; (At = As.find(L"%s", At)) != std::wstring::npos; At += 3) As.replace(At, 2, L"%ls");
		std::swprintf(Room, 1024, As.c_str(), With...);
		return FString(Room);
	}
};
struct FName { std::wstring S; FName() = default; FName(const TCHAR* Of) : S(Of) {} };
struct FPaths { static inline std::wstring Content; static FString ProjectContentDir() { return FString(Content.c_str()); } };
enum { FILEREAD_Silent };
struct FFileHelper
{
	static bool LoadFileToArray(TArray<uint8>& Into, const TCHAR* From, int)
	{
		const std::wstring Wide(From);
		std::ifstream In(std::string(Wide.begin(), Wide.end()), std::ios::binary);
		if (!In) return false;
		const std::string All((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		Into.SetNum(static_cast<int32>(All.size()));
		std::memcpy(Into.GetData(), All.data(), All.size());
		return true;
	}
};
#define UE_LOG(Category, Verbosity, Format, ...) do { (void)sizeof(std::swprintf(nullptr, 0, Format, ##__VA_ARGS__)); } while (false)
struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };

// --- threads ---
template <class T> struct TFuture
{
	std::future<T> Of;
	bool IsReady() const { return Of.valid() && Of.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }
	void Wait() const { Of.wait(); }
};
enum class EParallelForFlags { None, ForceSingleThread };
/** How many loops were spread over other threads than their own (LaySoot's must not be: it is on a painters' thread). */
inline std::atomic<int> StubSpread{ 0 };
template <class F> void ParallelFor(int32 Count, F&& Do, EParallelForFlags How = EParallelForFlags::None)
{
	if (How == EParallelForFlags::ForceSingleThread)
	{
		for (int32 I = 0; I < Count; ++I) Do(I);
		return;
	}
	++StubSpread;
	std::vector<std::thread> Hands;
	for (int32 I = 0; I < Count; ++I) Hands.emplace_back([&Do, I]() { Do(I); });
	for (std::thread& Hand : Hands) Hand.join();
}
enum EThreadPriority { TPri_BelowNormal };
template <class F> TFuture<void> StubThread(F&& Do) { return { std::async(std::launch::async, std::forward<F>(Do)) }; }
template <class F> TFuture<void> AsyncThread(F&& Do, uint32, EThreadPriority) { return StubThread(std::forward<F>(Do)); }
enum class EAsyncExecution { ThreadPool };
/** The pool's threads held (a busy machine), as long as it is up. */
inline std::atomic<bool> StubHold{ false };
template <class F> TFuture<void> Async(EAsyncExecution, F&& Do)
{
	return StubThread([Its = std::forward<F>(Do)]() { while (StubHold) std::this_thread::sleep_for(std::chrono::milliseconds(1)); Its(); });
}
namespace AirBands { template <class F> TFuture<void> Aside(F&& Do) { return StubThread(std::forward<F>(Do)); } }

// --- the editing format, and a mesh made of it ---
struct FElementId { int32 V = -1; };
struct FVertexID : FElementId {};
struct FVertexInstanceID : FElementId {};
struct FPolygonGroupID : FElementId {};
template <class I, class T> struct TStubList
{
	std::vector<T>* Of;
	T& operator[](const I& At) const { if (Of->size() <= static_cast<size_t>(At.V)) Of->resize(static_cast<size_t>(At.V) + 1); return (*Of)[static_cast<size_t>(At.V)]; }
};
struct FMeshDescription
{
	std::vector<FVector3f> At, Normal, Along;
	std::vector<float> Sign;
	std::vector<FVector4f> Colour;
	std::vector<FVector2f> Uv;
	std::vector<int32> CornerOf;
	std::vector<std::vector<uint32>> Triangles; // (a group)
	std::vector<FName> Slots;
	int32 Vertices = 0;
	FPolygonGroupID CreatePolygonGroup() { Triangles.emplace_back(); return { { static_cast<int32>(Triangles.size()) - 1 } }; }
	void ReserveNewVertices(int32 N) { At.reserve(At.size() + static_cast<size_t>(N)); }
	void ReserveNewVertexInstances(int32) {}
	void ReserveNewTriangles(int32) {}
	FVertexID CreateVertex() { return { { Vertices++ } }; }
	FVertexInstanceID CreateVertexInstance(const FVertexID& Of) { CornerOf.push_back(Of.V); return { { static_cast<int32>(CornerOf.size()) - 1 } }; }
	void CreateTriangle(const FPolygonGroupID& Group, TArrayView<const FVertexInstanceID> Three)
	{
		check(Three.Count == 3 && Three.At[0].V != Three.At[1].V && Three.At[1].V != Three.At[2].V && Three.At[2].V != Three.At[0].V);
		for (int32 K = 0; K < Three.Count; ++K) Triangles[static_cast<size_t>(Group.V)].push_back(static_cast<uint32>(Three.At[K].V));
	}
};
struct FStaticMeshAttributes
{
	FMeshDescription& D;
	explicit FStaticMeshAttributes(FMeshDescription& In) : D(In) {}
	void Register() {}
	TStubList<FVertexID, FVector3f> GetVertexPositions() { return { &D.At }; }
	TStubList<FVertexInstanceID, FVector3f> GetVertexInstanceNormals() { return { &D.Normal }; }
	TStubList<FVertexInstanceID, FVector3f> GetVertexInstanceTangents() { return { &D.Along }; }
	TStubList<FVertexInstanceID, float> GetVertexInstanceBinormalSigns() { return { &D.Sign }; }
	TStubList<FVertexInstanceID, FVector4f> GetVertexInstanceColors() { return { &D.Colour }; }
	TStubList<FPolygonGroupID, FName> GetPolygonGroupMaterialSlotNames() { return { &D.Slots }; }
	struct FUvs
	{
		FMeshDescription* Of;
		void SetNumChannels(int32) {}
		void Set(const FVertexInstanceID& At, int32, const FVector2f& To) { TStubList<FVertexInstanceID, FVector2f>{ &Of->Uv }[At] = To; }
	};
	FUvs GetVertexInstanceUVs() { return { &D }; }
};

class UObject { public: virtual ~UObject() = default; };
class UMaterialInterface : public UObject {};
class UMaterialInstanceDynamic : public UMaterialInterface {};
struct UClass {};

// --- a mesh's drawing buffers ---
struct FPositionVertexBuffer { std::vector<FVector3f> V; void Init(uint32 N, bool) { V.assign(N, FVector3f()); } FVector3f& VertexPosition(uint32 I) { return V[I]; } };
struct FColorVertexBuffer { std::vector<FColor> V; void Init(uint32 N, bool) { V.assign(N, FColor()); } FColor& VertexColor(uint32 I) { return V[I]; } };
struct FStaticMeshVertexBuffer
{
	bool bFullUvs = false, bHighTangents = false;
	uint32 Pairs = 0;
	std::vector<FVector3f> X, Y, Z;
	std::vector<FVector2f> Uv;
	void SetUseFullPrecisionUVs(bool b) { bFullUvs = b; }
	void SetUseHighPrecisionTangentBasis(bool b) { bHighTangents = b; }
	void Init(uint32 N, uint32 Coordinates, bool) { Pairs = Coordinates; X.assign(N, {}); Y.assign(N, {}); Z.assign(N, {}); Uv.assign(static_cast<size_t>(N) * Coordinates, FVector2f(9.0f, 9.0f)); }
	void SetVertexTangents(uint32 I, const FVector3f& Along, const FVector3f& Across, const FVector3f& Normal) { X[I] = Along; Y[I] = Across; Z[I] = Normal; }
	void SetVertexUV(uint32 I, uint32 K, const FVector2f& To) { check(K < Pairs); Uv[static_cast<size_t>(I) * Pairs + K] = To; }
};
enum class EIndexBufferStride { Force16Bit, Force32Bit };
struct FRawStaticIndexBuffer { TArray<uint32> V; EIndexBufferStride Stride = EIndexBufferStride::Force16Bit; bool bCpu = true; void TrySetAllowCPUAccess(bool b) { bCpu = b; } void SetIndices(const TArray<uint32>& Of, EIndexBufferStride To) { V = Of; Stride = To; } };
struct FStaticMeshSection { int32 MaterialIndex = 0; uint32 FirstIndex = 0, NumTriangles = 0, MinVertexIndex = 0, MaxVertexIndex = 0; bool bEnableCollision = false, bCastShadow = false; };
struct FStaticMeshLODResources
{
	struct { FPositionVertexBuffer PositionVertexBuffer; FStaticMeshVertexBuffer StaticMeshVertexBuffer; FColorVertexBuffer ColorVertexBuffer; } VertexBuffers;
	FRawStaticIndexBuffer IndexBuffer;
	TArray<FStaticMeshSection> Sections;
	bool bHasColorVertexData = false;
};
struct FPerPlatformFloat { float Default = 0.0f; };
class FStaticMeshRenderData
{
public:
	TArray<FStaticMeshLODResources> LODResources;
	FPerPlatformFloat ScreenSize[MAX_STATIC_MESH_LODS];
	FBoxSphereBounds Bounds;
	bool bRays = false;
	void AllocateLODResources(int32 N) { LODResources.SetNum(N); }
	void InitializeRayTracingRepresentationFromRenderingLODs() { bRays = true; }
};
struct UBodySetup { void InvalidatePhysicsData() {} };
struct FStaticMaterial { UMaterialInterface* Ink; std::wstring Slot; FStaticMaterial(UMaterialInterface* InInk, const FName& InSlot) : Ink(InInk), Slot(InSlot.S) {} };
struct FMeshSectionInfo { int32 MaterialIndex = 0; bool bEnableCollision = false, bCastShadow = false; };
struct FMeshSectionInfoMap { std::map<std::pair<int32, int32>, FMeshSectionInfo> M; void Set(int32 L, int32 S, const FMeshSectionInfo& To) { M[{ L, S }] = To; } };
class UStaticMesh : public UObject
{
public:
	static UClass* StaticClass() { static UClass One; return &One; }
	bool NeverStream = false, bDoFastBuild = false, bAllowCPUAccess = false, bSupportRayTracing = true, bInited = false, bExtended = false;
	FVector More = FVector(-1.0), Less = FVector(-1.0); // (the bounds' extensions)
	TArray<FStaticMaterial> Materials;
	TUniquePtr<FStaticMeshRenderData> Drawn;
	UBodySetup Body;
	FMeshSectionInfoMap Infos;
	/** How many of the editing format's sections had a material other than their group's number. */
	static inline int32 OtherNumbers = 0;
	struct FBuildMeshDescriptionsLODParams { bool bUseFullPrecisionUVs = false, bUseHighPrecisionTangentBasis = false; };
	struct FBuildMeshDescriptionsParams { bool bMarkPackageDirty = true, bBuildSimpleCollision = false, bCommitMeshDescription = true, bFastBuild = false; TArray<FBuildMeshDescriptionsLODParams> PerLODOverrides; };
	TArray<FStaticMaterial>& GetStaticMaterials() { return Materials; }
	bool AreRenderingResourcesInitialized() const { return bInited; }
	void SetRenderData(TUniquePtr<FStaticMeshRenderData>&& Of) { Drawn = std::move(Of); }
	FStaticMeshRenderData* GetRenderData() const { return Drawn.Get(); }
	void InitResources() { check(IsInGameThread() && !bInited); bInited = true; }
	void CalculateExtendedBounds() { bExtended = true; }
	const FBoxSphereBounds& GetBounds() const { check(bExtended); return Drawn->Bounds; }
	void CreateBodySetup() {}
	UBodySetup* GetBodySetup() { return &Body; }
	FMeshSectionInfoMap& GetSectionInfoMap() { return Infos; }
	void SetPositiveBoundsExtension(const FVector& To) { More = To; }
	void SetNegativeBoundsExtension(const FVector& To) { Less = To; }
	void BuildFromMeshDescriptions(const TArray<const FMeshDescription*>& Levels, const FBuildMeshDescriptionsParams& Params)
	{
		check(IsInGameThread() && Params.bFastBuild && !Params.bCommitMeshDescription && !Params.bBuildSimpleCollision && Levels.Num() > 0 && Levels.Num() <= MAX_STATIC_MESH_LODS);
		NeverStream = bDoFastBuild = true;
		Drawn = MakeUnique<FStaticMeshRenderData>();
		Drawn->AllocateLODResources(Levels.Num());
		for (int32 L = 0; L < Levels.Num(); ++L)
		{
			const bool bAsked = Params.PerLODOverrides.IsValidIndex(L);
			FillLevel(L, *Levels[L], bAsked && Params.PerLODOverrides[L].bUseFullPrecisionUVs, bAsked && Params.PerLODOverrides[L].bUseHighPrecisionTangentBasis);
			Drawn->ScreenSize[L].Default = std::pow(0.75f, static_cast<float>(L));
		}
		if (bSupportRayTracing) Drawn->InitializeRayTracingRepresentationFromRenderingLODs();
		InitResources();
		// (the nearest level's bounds: the box round the points that a triangle uses, and from its middle the sphere)
		const FMeshDescription& From = *Levels[0];
		std::vector<bool> Used(From.CornerOf.size(), false);
		for (const std::vector<uint32>& Group : From.Triangles) for (const uint32 C : Group) Used[C] = true;
		FPositionVertexBuffer& Places = Drawn->LODResources[0].VertexBuffers.PositionVertexBuffer;
		FBox Box(ForceInit);
		for (uint32 I = 0; I < Used.size(); ++I) if (Used[I]) Box += FVector(Places.VertexPosition(I));
		Box.GetCenterAndExtents(Drawn->Bounds.Origin, Drawn->Bounds.BoxExtent);
		for (uint32 I = 0; I < Used.size(); ++I)
		{
			if (Used[I]) Drawn->Bounds.SphereRadius = std::max((FVector(Places.VertexPosition(I)) - Drawn->Bounds.Origin).Size(), Drawn->Bounds.SphereRadius);
		}
		CalculateExtendedBounds();
	}

private:
	void FillLevel(int32 L, const FMeshDescription& From, bool bFullUvs, bool bHighTangents)
	{
		FStaticMeshLODResources& To = Drawn->LODResources[L];
		const uint32 Count = static_cast<uint32>(From.CornerOf.size());
		To.IndexBuffer.TrySetAllowCPUAccess(bAllowCPUAccess);
		To.VertexBuffers.PositionVertexBuffer.Init(Count, true);
		To.VertexBuffers.ColorVertexBuffer.Init(Count, true);
		FStaticMeshVertexBuffer& Ways = To.VertexBuffers.StaticMeshVertexBuffer;
		Ways.SetUseFullPrecisionUVs(bFullUvs);
		Ways.SetUseHighPrecisionTangentBasis(bHighTangents);
		Ways.Init(Count, MAX_STATIC_TEXCOORDS, true);
		for (uint32 I = 0; I < Count; ++I)
		{
			To.VertexBuffers.PositionVertexBuffer.VertexPosition(I) = From.At[static_cast<size_t>(From.CornerOf[I])];
			Ways.SetVertexTangents(I, From.Along[I], FVector3f::CrossProduct(From.Normal[I], From.Along[I]).GetSafeNormal() * From.Sign[I], From.Normal[I]);
			for (uint32 K = 0; K < MAX_STATIC_TEXCOORDS; ++K) Ways.SetVertexUV(I, K, K == 0 ? From.Uv[I] : FVector2f::ZeroVector);
			To.VertexBuffers.ColorVertexBuffer.VertexColor(I) = From.Colour[I].Of.ToFColor(true);
		}
		To.bHasColorVertexData = true;
		TArray<uint32> Corners;
		uint32 Highest = 0;
		for (int32 G = 0; G < static_cast<int32>(From.Triangles.size()); ++G)
		{
			const std::vector<uint32>& Group = From.Triangles[static_cast<size_t>(G)];
			if (Group.empty()) continue;
			FStaticMeshSection Section;
			Section.MaterialIndex = -1;
			for (int32 M = Materials.Num() - 1; M >= 0; --M) Section.MaterialIndex = Materials[M].Slot == From.Slots[static_cast<size_t>(G)].S ? M : Section.MaterialIndex;
			check(Section.MaterialIndex >= 0);
			OtherNumbers += Section.MaterialIndex != G ? 1 : 0;
			Section.FirstIndex = static_cast<uint32>(Corners.Num());
			Section.NumTriangles = static_cast<uint32>(Group.size() / 3);
			Section.MinVertexIndex = TNumericLimits<uint32>::Max();
			for (const uint32 C : Group)
			{
				Corners.Add(C);
				Section.MinVertexIndex = std::min(Section.MinVertexIndex, C);
				Section.MaxVertexIndex = std::max(Section.MaxVertexIndex, C);
			}
			Section.bEnableCollision = Section.bCastShadow = true;
			Highest = std::max(Highest, Section.MaxVertexIndex);
			Infos.Set(L, To.Sections.Num(), { Section.MaterialIndex, true, true });
			To.Sections.Add(Section);
		}
		To.IndexBuffer.SetIndices(Corners, Highest > TNumericLimits<uint16>::Max() ? EIndexBufferStride::Force32Bit : EIndexBufferStride::Force16Bit);
	}
};
inline FName MakeUniqueObjectName(UObject*, UClass*, const FName& Of) { return Of; }
struct StubKept { static inline std::vector<std::unique_ptr<UObject>> All; };
template <class T> T* NewObject(UObject*, const FName&) { T* One = new T(); StubKept::All.emplace_back(One); return One; }
