#pragma once

// A small stand-in for the pieces of Unreal that Battle/LandCloth.cpp's making of meshes and Battle/StraightMesh.cpp are
// written with, so that both run in the cloud as they stand and what they fill can be set side by side (run.sh). It copies
// no engine code: only the names, and what is known of them. BuildFromMeshDescriptions fills a level as Unreal 5.8's fast
// build does (eight pairs of coordinates a point, the third way worked out across the other two, colours through linear
// light and back, triangles in their order, one section a material). Not for the game.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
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
using int64 = std::int64_t;
using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using TCHAR = wchar_t;

#define TEXT_IN(X) L##X
#define TEXT(X) TEXT_IN(X)
#define WITH_EDITOR 1
#define MAX_STATIC_MESH_LODS 8
#define MAX_STATIC_TEXCOORDS 8
#define TRACE_CPUPROFILER_EVENT_SCOPE(Name)
#define check(X) do { if (!(X)) { std::printf("check failed: %s\n", #X); std::abort(); } } while (false)
#define UE_LOG(Category, Verbosity, Format, ...) StubLog(Format, ##__VA_ARGS__)

// Which thread is the game's, and how many cores there are.
struct Stub
{
	static inline std::thread::id Game;
	static inline int Cores = 4;
	static inline bool bTell = false;
	static inline int Meshes = 0; // (alive)
};
inline bool IsInGameThread() { return std::this_thread::get_id() == Stub::Game; }

template <class... A> void StubLog(const TCHAR* Format, A... Args)
{
	wchar_t Out[1024];
	if (Stub::bTell && std::swprintf(Out, 1024, Format, Args...) > 0) std::printf("  %ls\n", Out);
}

template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }
template <class T> struct TNumericLimits { static constexpr T Max() { return std::numeric_limits<T>::max(); } };

template <class T> class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> Of) : V(Of) {}
	int32 Num() const { return static_cast<int32>(V.size()); }
	bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); }
	int32 Add(const T& One) { V.push_back(One); return Num() - 1; }
	int32 Add(T&& One) { V.push_back(std::move(One)); return Num() - 1; }
	void AddUnique(const T& One) { if (std::find(V.begin(), V.end(), One) == V.end()) V.push_back(One); }
	T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	void Append(std::initializer_list<T> Of) { V.insert(V.end(), Of.begin(), Of.end()); }
	void Reserve(int32 N) { V.reserve(static_cast<size_t>(N)); }
	void SetNum(int32 N) { V.resize(static_cast<size_t>(N)); }
	// (filled with a pattern, so that a number nobody wrote is not nought by luck)
	void SetNumUninitialized(int32 N) { V.resize(static_cast<size_t>(N)); if (N > 0) std::memset(static_cast<void*>(V.data()), 0xCD, V.size() * sizeof(T)); }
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
};
template <class A, class B> struct TPair { A Key; B Value; };
template <class K, class T> class TMap
{
public:
	T& Add(const K& Key, const T& Value) { return Put(Key, T(Value)); }
	T& Add(const K& Key, T&& Value) { return Put(Key, std::move(Value)); }
	T* Find(const K& Key) { const auto It = At.find(Key); return It == At.end() ? nullptr : &All[It->second].Value; }
	const T* Find(const K& Key) const { const auto It = At.find(Key); return It == At.end() ? nullptr : &All[It->second].Value; }
	void Reserve(int32 N) { All.reserve(static_cast<size_t>(N)); }
	int32 Num() const { return static_cast<int32>(All.size()); }
	auto begin() const { return All.begin(); }
	auto end() const { return All.end(); }

private:
	T& Put(const K& Key, T&& Value)
	{
		const auto It = At.find(Key);
		if (It != At.end()) { All[It->second].Value = std::move(Value); return All[It->second].Value; }
		At[Key] = All.size();
		All.push_back({ Key, std::move(Value) });
		return All.back().Value;
	}
	std::map<K, size_t> At;
	std::vector<TPair<K, T>> All;
};
template <class T> class TSet
{
public:
	void Add(const T& One, bool* bAlready = nullptr) { const bool bNew = S.insert(One).second; if (bAlready) *bAlready = !bNew; }
	bool Contains(const T& One) const { return S.count(One) > 0; }
	int32 Num() const { return static_cast<int32>(S.size()); }

private:
	std::set<T> S;
};

template <class T> class TUniquePtr
{
public:
	TUniquePtr() = default;
	explicit TUniquePtr(T* Of) : P(Of) {}
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P.get(); }
	T* Get() const { return P.get(); }

private:
	std::unique_ptr<T> P;
};
template <class T> TUniquePtr<T> MakeUnique() { return TUniquePtr<T>(new T()); }
template <class T> class TSharedPtr
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::shared_ptr<T> Of) : P(std::move(Of)) {}
	T* operator->() const { return P.get(); }
	explicit operator bool() const { return P != nullptr; }
	bool IsValid() const { return P != nullptr; }
	void Reset() { P.reset(); }

private:
	std::shared_ptr<T> P;
};
template <class T> TSharedPtr<T> MakeShared() { return TSharedPtr<T>(std::make_shared<T>()); }

struct FMath
{
	template <class T> static T Max(T X, T Y) { return X > Y ? X : Y; }
	template <class T> static T Min(T X, T Y) { return X < Y ? X : Y; }
	template <class T> static T Max3(T X, T Y, T Z) { return Max(X, Max(Y, Z)); }
	template <class T> static T Clamp(T X, T Lo, T Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	static int32 RoundToInt32(float X) { return static_cast<int32>(std::floor(X + 0.5f)); }
	static float Pow(float X, float P) { return std::pow(X, P); }
};

struct FVector3f
{
	float X = 0.0f, Y = 0.0f, Z = 0.0f;
	FVector3f() = default;
	FVector3f(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector3f ZeroVector, UpVector, ForwardVector;
	FVector3f operator*(float K) const { return FVector3f(X * K, Y * K, Z * K); }
	float SizeSquared() const { return X * X + Y * Y + Z * Z; }
	FVector3f GetSafeNormal(float Tolerance = 1.e-8f, const FVector3f& IfZero = ZeroVector) const
	{
		const float Sum = SizeSquared();
		if (Sum == 1.0f) return *this;
		if (Sum < Tolerance) return IfZero;
		return *this * (1.0f / std::sqrt(Sum));
	}
	static FVector3f CrossProduct(const FVector3f& A, const FVector3f& B) { return FVector3f(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
};
inline const FVector3f FVector3f::ZeroVector(0.0f, 0.0f, 0.0f);
inline const FVector3f FVector3f::UpVector(0.0f, 0.0f, 1.0f);
inline const FVector3f FVector3f::ForwardVector(1.0f, 0.0f, 0.0f);
struct FVector2f { float X = 0.0f, Y = 0.0f; FVector2f() = default; FVector2f(float InX, float InY) : X(InX), Y(InY) {} static const FVector2f ZeroVector; };
inline const FVector2f FVector2f::ZeroVector(0.0f, 0.0f);
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	explicit FVector(double Of) : X(Of), Y(Of), Z(Of) {}
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	explicit FVector(const FVector3f& Of) : X(static_cast<double>(Of.X)), Y(static_cast<double>(Of.Y)), Z(static_cast<double>(Of.Z)) {}
	static const FVector ZeroVector;
	FVector operator+(const FVector& O) const { return FVector(X + O.X, Y + O.Y, Z + O.Z); }
	FVector operator-(const FVector& O) const { return FVector(X - O.X, Y - O.Y, Z - O.Z); }
	FVector operator*(double K) const { return FVector(X * K, Y * K, Z * K); }
	FVector operator/(double K) const { return FVector(X / K, Y / K, Z / K); }
	FVector& operator+=(const FVector& O) { return *this = *this + O; }
	FVector& operator/=(double K) { return *this = *this / K; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
};
inline const FVector FVector::ZeroVector(0.0, 0.0, 0.0);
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
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& C) : R(Of(C.R)), G(Of(C.G)), B(Of(C.B)), A(static_cast<float>(C.A) / 255.0f) {}
	static float Of(uint8 V) { const double S = V / 255.0; return static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4)); }
	static uint8 Back(float V) { const double L = std::clamp(static_cast<double>(V), 0.0, 1.0), S = L <= 0.0031308 ? L * 12.92 : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055; return static_cast<uint8>(std::floor(S * 255.0 + 0.5)); }
	FColor ToFColor(bool) const { return FColor(Back(R), Back(G), Back(B), static_cast<uint8>(std::floor(static_cast<double>(A) * 255.0 + 0.5))); }
};
struct FVector4f { FLinearColor Of; FVector4f() = default; explicit FVector4f(const FLinearColor& In) : Of(In) {} };
enum EForceInit { ForceInit };
struct FBox
{
	FVector Min, Max;
	bool bValid = false;
	explicit FBox(EForceInit) {}
	FBox& operator+=(const FVector& P)
	{
		Min = bValid ? FVector(std::min(Min.X, P.X), std::min(Min.Y, P.Y), std::min(Min.Z, P.Z)) : P;
		Max = bValid ? FVector(std::max(Max.X, P.X), std::max(Max.Y, P.Y), std::max(Max.Z, P.Z)) : P;
		bValid = true;
		return *this;
	}
	void GetCenterAndExtents(FVector& Centre, FVector& Extent) const { Extent = (Max - Min) * 0.5; Centre = Min + Extent; }
};
struct FBoxSphereBounds { FVector Origin, BoxExtent; double SphereRadius = 0.0; FBoxSphereBounds() = default; explicit FBoxSphereBounds(EForceInit) {} };
struct FTransform { static const FTransform Identity; };
inline const FTransform FTransform::Identity;

struct FString
{
	std::wstring S;
	FString() = default;
	FString(const TCHAR* Of) : S(Of) {}
	FString(const std::wstring& Of) : S(Of) {}
	const TCHAR* operator*() const { return S.c_str(); }
	friend FString operator+(const FString& A, const TCHAR* B) { return FString(A.S + B); }
	friend bool operator<(const FString& A, const FString& B) { return A.S < B.S; }
	static FString Printf(const TCHAR*, const TCHAR* A, const TCHAR*) { return FString(A); }
};
inline std::wstring UTF8_TO_TCHAR(const char* Of) { return std::wstring(Of, Of + std::strlen(Of)); }
struct FName { std::wstring S; FName() = default; FName(const TCHAR* Of) : S(Of) {} };

// --- things of the engine's that the men's meshes hang on ---
class UObject { public: virtual ~UObject() = default; };
template <class T> struct TObjectPtr { T* P = nullptr; TObjectPtr() = default; TObjectPtr(T* Of) : P(Of) {} operator T*() const { return P; } T* Get() const { return P; } bool operator==(const TObjectPtr& O) const { return P == O.P; } };
template <class T> struct TWeakObjectPtr { T* P = nullptr; TWeakObjectPtr() = default; TWeakObjectPtr(T* Of) : P(Of) {} T* Get() const { return P; } bool IsValid() const { return P != nullptr; } void Reset() { P = nullptr; } T* operator->() const { return P; } };
template <class T, class F> T* Cast(F* Of) { return dynamic_cast<T*>(Of); }
struct UClass {};
struct StubKept { static inline std::vector<std::unique_ptr<UObject>> All; };
template <class T> T* StubNew() { T* One = new T(); StubKept::All.emplace_back(One); return One; }
template <class T> T* NewObject(UObject*, const FName&) { check(IsInGameThread()); return StubNew<T>(); }
inline FName MakeUniqueObjectName(UObject*, UClass*, const FName& Of) { return Of; }
constexpr int LOAD_NoWarn = 1, LOAD_Quiet = 2;
class AActor : public UObject {};
class USceneComponent : public UObject {};
class UMaterialInterface : public UObject {};
class UTexture2D;
class UMaterialInstance : public UMaterialInterface {};
class UMaterialInstanceDynamic : public UMaterialInstance
{
public:
	static UMaterialInstanceDynamic* Create(UMaterialInterface*, UObject*) { return StubNew<UMaterialInstanceDynamic>(); }
	void CopyParameterOverrides(UMaterialInstance*) {}
	void SetTextureParameterValue(const TCHAR*, UTexture2D*) {}
	void SetScalarParameterValue(const TCHAR*, float) {}
	void SetVectorParameterValue(const TCHAR*, const FLinearColor&) {}
};
enum { PF_A32B32G32R32F, TC_HDR_F32, TF_Nearest, TA_Clamp, LOCK_READ_WRITE };
struct FMemory { static void Memcpy(void* To, const void* From, int64 Bytes) { std::memcpy(To, From, static_cast<size_t>(Bytes)); } };
struct FTexture2DMipMap { struct { std::vector<char> Bytes; void Lock(int) {} void* Realloc(int64 N) { Bytes.resize(static_cast<size_t>(N)); return Bytes.data(); } void Unlock() {} } BulkData; };
struct FTexturePlatformData { TArray<FTexture2DMipMap> Mips; };
class UTexture2D : public UObject
{
public:
	FTexturePlatformData Data;
	int CompressionSettings = 0, Filter = 0, AddressX = 0, AddressY = 0;
	bool SRGB = true, NeverStream = false;
	static UTexture2D* CreateTransient(int32, int32, int) { UTexture2D* One = StubNew<UTexture2D>(); One->Data.Mips.SetNum(1); return One; }
	FTexturePlatformData* GetPlatformData() { return &Data; }
	void UpdateResource() {}
};
template <class T> T* LoadObject(UObject*, const TCHAR*, const TCHAR*, int) { static T One; return &One; }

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

// --- the editing format, as far as LandCloth writes it ---
struct FElementId { int32 V = -1; };
struct FVertexID : FElementId {};
struct FVertexInstanceID : FElementId {};
struct FPolygonGroupID : FElementId {};
template <class I, class T> struct TStubList { std::vector<T>* Of; T& operator[](const I& At) const { if (Of->size() <= static_cast<size_t>(At.V)) Of->resize(static_cast<size_t>(At.V) + 1); return (*Of)[static_cast<size_t>(At.V)]; } };
struct FMeshDescription
{
	std::vector<FVector3f> At, Normal, Along;
	std::vector<float> Sign;
	std::vector<FVector4f> Colour;
	std::vector<std::vector<FVector2f>> Uv; // (a channel, then a corner)
	std::vector<int32> CornerOf;
	std::vector<uint32> Triangles;
	std::vector<FName> Slots;
	int32 Vertices = 0;
	FPolygonGroupID CreatePolygonGroup() { return { { 0 } }; }
	void ReserveNewVertices(int32) {}
	void ReserveNewVertexInstances(int32) {}
	void ReserveNewTriangles(int32) {}
	FVertexID CreateVertex() { return { { Vertices++ } }; }
	FVertexInstanceID CreateVertexInstance(const FVertexID& Of) { CornerOf.push_back(Of.V); return { { static_cast<int32>(CornerOf.size()) - 1 } }; }
	void CreateTriangle(const FPolygonGroupID&, TArrayView<const FVertexInstanceID> Three) { for (int32 K = 0; K < Three.Count; ++K) Triangles.push_back(static_cast<uint32>(Three.At[K].V)); }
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
		void SetNumChannels(int32 N) { Of->Uv.resize(static_cast<size_t>(N)); }
		void Set(const FVertexInstanceID& At, int32 Channel, const FVector2f& To)
		{
			std::vector<FVector2f>& One = Of->Uv[static_cast<size_t>(Channel)];
			if (One.size() <= static_cast<size_t>(At.V)) One.resize(static_cast<size_t>(At.V) + 1);
			One[static_cast<size_t>(At.V)] = To;
		}
	};
	FUvs GetVertexInstanceUVs() { return { &D }; }
};

struct UBodySetup { void InvalidatePhysicsData() {} };
struct FStaticMaterial { FStaticMaterial(UMaterialInterface*, const FName&) {} };
struct FMeshSectionInfo { int32 MaterialIndex = 0; bool bEnableCollision = false, bCastShadow = false; };
struct FMeshSectionInfoMap { std::map<std::pair<int32, int32>, FMeshSectionInfo> M; void Set(int32 L, int32 S, const FMeshSectionInfo& To) { M[{ L, S }] = To; } };
class UStaticMesh : public UObject
{
public:
	static UClass* StaticClass() { static UClass One; return &One; }
	bool NeverStream = false, bDoFastBuild = false, bAllowCPUAccess = false, bSupportRayTracing = true, bInited = false, bExtended = false;
	FVector PositiveBoundsExtension, NegativeBoundsExtension;
	TArray<FStaticMaterial> Materials;
	TUniquePtr<FStaticMeshRenderData> Drawn;
	UBodySetup Body;
	FMeshSectionInfoMap Infos;
	struct FBuildMeshDescriptionsLODParams { bool bUseFullPrecisionUVs = false, bUseHighPrecisionTangentBasis = false; };
	struct FBuildMeshDescriptionsParams { bool bMarkPackageDirty = true, bBuildSimpleCollision = false, bCommitMeshDescription = true, bFastBuild = false; TArray<FBuildMeshDescriptionsLODParams> PerLODOverrides; };
	TArray<FStaticMaterial>& GetStaticMaterials() { return Materials; }
	bool AreRenderingResourcesInitialized() const { return bInited; }
	void SetRenderData(TUniquePtr<FStaticMeshRenderData>&& Of) { Drawn = std::move(Of); }
	FStaticMeshRenderData* GetRenderData() const { return Drawn.Get(); }
	void InitResources() { check(IsInGameThread() && !bInited); bInited = true; }
	void CalculateExtendedBounds() { bExtended = true; }
	void CreateBodySetup() {}
	UBodySetup* GetBodySetup() { return &Body; }
	FMeshSectionInfoMap& GetSectionInfoMap() { return Infos; }
	void SetPositiveBoundsExtension(const FVector& To) { PositiveBoundsExtension = To; }
	void SetNegativeBoundsExtension(const FVector& To) { NegativeBoundsExtension = To; }

	void BuildFromMeshDescriptions(const TArray<const FMeshDescription*>& Levels, const FBuildMeshDescriptionsParams& Params)
	{
		check(IsInGameThread() && Params.bFastBuild && Levels.Num() == 1);
		const FMeshDescription& From = *Levels[0];
		NeverStream = bDoFastBuild = true;
		Drawn = MakeUnique<FStaticMeshRenderData>();
		Drawn->AllocateLODResources(1);
		FStaticMeshLODResources& To = Drawn->LODResources[0];
		const uint32 Count = static_cast<uint32>(From.CornerOf.size());
		To.IndexBuffer.TrySetAllowCPUAccess(bAllowCPUAccess);
		To.VertexBuffers.PositionVertexBuffer.Init(Count, true);
		To.VertexBuffers.ColorVertexBuffer.Init(Count, true);
		FStaticMeshVertexBuffer& Ways = To.VertexBuffers.StaticMeshVertexBuffer;
		Ways.SetUseFullPrecisionUVs(Params.PerLODOverrides[0].bUseFullPrecisionUVs);
		Ways.SetUseHighPrecisionTangentBasis(Params.PerLODOverrides[0].bUseHighPrecisionTangentBasis);
		Ways.Init(Count, MAX_STATIC_TEXCOORDS, true);
		FBox Box(ForceInit);
		std::vector<bool> Used(Count, false);
		for (const uint32 C : From.Triangles) Used[C] = true;
		for (uint32 I = 0; I < Count; ++I)
		{
			To.VertexBuffers.PositionVertexBuffer.VertexPosition(I) = From.At[static_cast<size_t>(From.CornerOf[I])];
			Ways.SetVertexTangents(I, From.Along[I], FVector3f::CrossProduct(From.Normal[I], From.Along[I]).GetSafeNormal() * From.Sign[I], From.Normal[I]);
			for (uint32 K = 0; K < MAX_STATIC_TEXCOORDS; ++K) Ways.SetVertexUV(I, K, K < From.Uv.size() ? From.Uv[K][I] : FVector2f::ZeroVector);
			To.VertexBuffers.ColorVertexBuffer.VertexColor(I) = From.Colour[I].Of.ToFColor(true);
			if (Used[I]) Box += FVector(To.VertexBuffers.PositionVertexBuffer.VertexPosition(I));
		}
		To.bHasColorVertexData = true;
		TArray<uint32> Corners;
		FStaticMeshSection Section;
		Section.NumTriangles = static_cast<uint32>(From.Triangles.size() / 3);
		Section.MinVertexIndex = TNumericLimits<uint32>::Max();
		for (const uint32 C : From.Triangles)
		{
			Corners.Add(C);
			Section.MinVertexIndex = std::min(Section.MinVertexIndex, C);
			Section.MaxVertexIndex = std::max(Section.MaxVertexIndex, C);
		}
		Section.bEnableCollision = Section.bCastShadow = true;
		To.Sections.Add(Section);
		To.IndexBuffer.SetIndices(Corners, Section.MaxVertexIndex > TNumericLimits<uint16>::Max() ? EIndexBufferStride::Force32Bit : EIndexBufferStride::Force16Bit);
		if (bSupportRayTracing) Drawn->InitializeRayTracingRepresentationFromRenderingLODs();
		InitResources();
		Box.GetCenterAndExtents(Drawn->Bounds.Origin, Drawn->Bounds.BoxExtent);
		for (uint32 I = 0; I < Count; ++I)
		{
			if (Used[I]) Drawn->Bounds.SphereRadius = std::max((FVector(To.VertexBuffers.PositionVertexBuffer.VertexPosition(I)) - Drawn->Bounds.Origin).Size(), Drawn->Bounds.SphereRadius);
		}
		CalculateExtendedBounds();
		Drawn->ScreenSize[0].Default = 1.0f;
		Infos.Set(0, 0, { 0, true, true });
	}
};

enum class ECollisionEnabled { NoCollision };
namespace EComponentMobility { enum Type { Movable }; }
class UInstancedStaticMeshComponent : public USceneComponent
{
public:
	UStaticMesh* Mesh = nullptr;
	UMaterialInterface* Paint = nullptr;
	bool bShadow = true;
	int32 Numbers = 0;
	static UClass* StaticClass() { static UClass One; return &One; }
	void SetupAttachment(USceneComponent*) {}
	void SetStaticMesh(UStaticMesh* To) { Mesh = To; }
	void SetMaterial(int32, UMaterialInterface* To) { Paint = To; }
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCanEverAffectNavigation(bool) {}
	void SetCastShadow(bool b) { bShadow = b; }
	void SetNumCustomDataFloats(int32 N) { Numbers = N; }
	void SetRemoveSwap() {}
	void SetMobility(EComponentMobility::Type) {}
	void SetHasPerInstancePrevTransforms(bool) {}
	void SetVisibility(bool) {}
	void RegisterComponent() {}
};

struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
enum class EParallelForFlags { None, Unbalanced };
/** Real threads: whoever is free takes the next, the caller among them. */
template <class F> void ParallelFor(int32 Count, F&& Do, EParallelForFlags = EParallelForFlags::None)
{
	std::atomic<int32> Next{ 0 };
	const auto Work = [&]() { for (int32 K = Next++; K < Count; K = Next++) Do(K); };
	std::vector<std::thread> Helpers;
	for (int K = 1; K < Stub::Cores; ++K) Helpers.emplace_back(Work);
	Work();
	for (std::thread& One : Helpers) One.join();
}
namespace TheaterSpeed { inline bool bStraight = false; inline bool StraightCloth() { return bStraight; } }
