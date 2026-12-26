#pragma once

// A small stand-in for the pieces of Unreal that Battle/LandCloth.cpp's making of meshes and Battle/StraightMesh.cpp are
// written with, so that both run in the cloud as they stand and what they fill can be set side by side (run.sh; and
// Tools/quick_field, for the field's own meshes, over more of the same in its laid_stub.h). It copies
// no engine code: only the names, and what is known of them. BuildFromMeshDescriptions fills a level as Unreal 5.8's fast
// build does (eight pairs of coordinates a point, the third way worked out across the other two, colours through linear
// light and back, the triangles by their polygon group and in their order there, one section a group that has any). Not for
// the game.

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

/** (Unreal's %s is a wide text; UTF8_TO_TCHAR's here is one that owns its letters) */
template <class A> A StubSaid(A Of) { return Of; }
inline const TCHAR* StubSaid(const std::wstring& Of) { return Of.c_str(); }
template <class... A> std::wstring StubText(const TCHAR* Format, const A&... Args)
{
	std::wstring Wide(Format);
	for (size_t At = Wide.find(L"%s"); At != std::wstring::npos; At = Wide.find(L"%s", At + 3)) Wide.insert(At + 1, 1, L'l');
	wchar_t Out[2048];
	return std::swprintf(Out, 2048, Wide.c_str(), StubSaid(Args)...) >= 0 ? std::wstring(Out) : Wide;
}
template <class... A> void StubLog(const TCHAR* Format, A... Args)
{
	if (Stub::bTell) std::printf("  %ls\n", StubText(Format, Args...).c_str());
}

template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }
template <class T> struct TNumericLimits { static constexpr T Max() { return std::numeric_limits<T>::max(); } };

constexpr int32 INDEX_NONE = -1;
template <int32 N> struct TInlineAllocator {};
template <class T, class = void> class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> Of) : V(Of) {}
	int32 Num() const { return static_cast<int32>(V.size()); }
	bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); }
	T* GetData() { return V.data(); }
	const T* GetData() const { return V.data(); }
	T& Add_GetRef(T&& One) { V.push_back(std::move(One)); return V.back(); }
	int32 Add(const T& One) { V.push_back(One); return Num() - 1; }
	int32 Add(T&& One) { V.push_back(std::move(One)); return Num() - 1; }
	void AddUnique(const T& One) { if (std::find(V.begin(), V.end(), One) == V.end()) V.push_back(One); }
	T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	void Append(std::initializer_list<T> Of) { V.insert(V.end(), Of.begin(), Of.end()); }
	void Append(TArray&& Of) { for (T& One : Of.V) V.push_back(std::move(One)); Of.V.clear(); }
	void RemoveAtSwap(int32 At) { check(IsValidIndex(At)); if (At + 1 < Num()) V[static_cast<size_t>(At)] = std::move(V.back()); V.pop_back(); }
	void RemoveSingleSwap(const T& One) { const auto It = std::find(V.begin(), V.end(), One); if (It != V.end()) RemoveAtSwap(static_cast<int32>(It - V.begin())); }
	template <class F> int32 RemoveAllSwap(const F& Goes) { const int32 Were = Num(); for (int32 K = 0; K < Num();) { if (Goes((*this)[K])) RemoveAtSwap(K); else ++K; } return Were - Num(); }
	template <class F> int32 IndexOfByPredicate(const F& Is) const { for (int32 K = 0; K < Num(); ++K) if (Is((*this)[K])) return K; return INDEX_NONE; }
	void Init(const T& One, int32 N) { V.assign(static_cast<size_t>(N), One); }
	void Reset() { V.clear(); }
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
	T& FindOrAdd(const K& Key) { T* Has = Find(Key); return Has ? *Has : Put(Key, T()); }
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
	TArray<T> Array() const { TArray<T> Out; for (const T& One : S) Out.Add(One); return Out; }
	auto begin() const { return S.begin(); }
	auto end() const { return S.end(); }

private:
	std::set<T> S;
};

template <class T> class TUniquePtr
{
public:
	TUniquePtr() = default;
	explicit TUniquePtr(T* Of) : P(Of) {}
	TUniquePtr(std::nullptr_t) {}
	explicit operator bool() const { return P != nullptr; }
	T& operator*() const { return *P; }
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P.get(); }
	T* Get() const { return P.get(); }

private:
	std::unique_ptr<T> P;
};
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... With) { return TUniquePtr<T>(new T(std::forward<A>(With)...)); }
enum class ESPMode { NotThreadSafe, ThreadSafe };
template <class T, ESPMode = ESPMode::ThreadSafe> class TSharedPtr
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::shared_ptr<T> Of) : P(std::move(Of)) {}
	TSharedPtr(std::nullptr_t) {}
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	T* Get() const { return P.get(); }
	explicit operator bool() const { return P != nullptr; }
	bool IsValid() const { return P != nullptr; }
	void Reset() { P.reset(); }

private:
	std::shared_ptr<T> P;
};
template <class T, ESPMode Mode = ESPMode::ThreadSafe> TSharedPtr<T, Mode> MakeShared() { return TSharedPtr<T, Mode>(std::make_shared<T>()); }

struct FMath
{
	template <class T> static T Max(T X, T Y) { return X > Y ? X : Y; }
	template <class T> static T Min(T X, T Y) { return X < Y ? X : Y; }
	template <class T> static T Max3(T X, T Y, T Z) { return Max(X, Max(Y, Z)); }
	template <class T> static T Clamp(T X, T Lo, T Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Lerp(T X, T Y, double By) { return static_cast<T>(X + (Y - X) * By); }
	static int32 RoundToInt32(float X) { return static_cast<int32>(std::floor(X + 0.5f)); }
	static int32 RoundToInt32(double X) { return static_cast<int32>(std::floor(X + 0.5)); }
	template <class T> static int32 RoundToInt(T X) { return RoundToInt32(X); }
	static int32 FloorToInt32(float X) { return static_cast<int32>(std::floor(X)); }
	static double Tan(double X) { return std::tan(X); }
	static double DegreesToRadians(double X) { return X * (3.14159265358979323846 / 180.0); }
	static double RadiansToDegrees(double X) { return X * (180.0 / 3.14159265358979323846); }
	static float Pow(float X, float P) { return std::pow(X, P); }
};

struct FVector3f
{
	float X = 0.0f, Y = 0.0f, Z = 0.0f;
	FVector3f() = default;
	FVector3f(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector3f ZeroVector, UpVector, ForwardVector, RightVector, OneVector;
	FVector3f operator*(float K) const { return FVector3f(X * K, Y * K, Z * K); }
	FVector3f operator/(float K) const { return *this * (1.0f / K); }
	FVector3f operator-(const FVector3f& O) const { return FVector3f(X - O.X, Y - O.Y, Z - O.Z); }
	FVector3f& operator+=(const FVector3f& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; }
	bool Normalize(float Tolerance = 1.e-8f)
	{
		const float Sum = SizeSquared();
		if (Sum <= Tolerance) return false;
		*this = *this * (1.0f / std::sqrt(Sum));
		return true;
	}
	static float DotProduct(const FVector3f& A, const FVector3f& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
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
inline const FVector3f FVector3f::RightVector(0.0f, 1.0f, 0.0f);
inline const FVector3f FVector3f::OneVector(1.0f, 1.0f, 1.0f);
struct FVector2f { float X = 0.0f, Y = 0.0f; FVector2f() = default; FVector2f(float InX, float InY) : X(InX), Y(InY) {} static const FVector2f ZeroVector; };
inline const FVector2f FVector2f::ZeroVector(0.0f, 0.0f);
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	explicit FVector(double Of) : X(Of), Y(Of), Z(Of) {}
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	explicit FVector(const FVector3f& Of) : X(static_cast<double>(Of.X)), Y(static_cast<double>(Of.Y)), Z(static_cast<double>(Of.Z)) {}
	static const FVector ZeroVector, UpVector;
	FVector operator+(const FVector& O) const { return FVector(X + O.X, Y + O.Y, Z + O.Z); }
	FVector operator-(const FVector& O) const { return FVector(X - O.X, Y - O.Y, Z - O.Z); }
	FVector operator*(double K) const { return FVector(X * K, Y * K, Z * K); }
	FVector operator/(double K) const { return FVector(X / K, Y / K, Z / K); }
	FVector& operator+=(const FVector& O) { return *this = *this + O; }
	FVector& operator/=(double K) { return *this = *this / K; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
};
inline const FVector FVector::ZeroVector(0.0, 0.0, 0.0);
inline const FVector FVector::UpVector(0.0, 0.0, 1.0);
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
	static const FLinearColor White, Black;
	FColor ToFColor(bool) const { return FColor(Back(R), Back(G), Back(B), static_cast<uint8>(std::floor(static_cast<double>(A) * 255.0 + 0.5))); }
};
inline const FLinearColor FLinearColor::White(1.0f, 1.0f, 1.0f);
inline const FLinearColor FLinearColor::Black(0.0f, 0.0f, 0.0f);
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
struct FQuat // (the few things the ground's leaning growth asks of it; a turn about the upright is all a rotator is here)
{
	double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0;
	static const FQuat Identity;
	FQuat operator*(const FQuat& O) const { return { W * O.X + X * O.W + Y * O.Z - Z * O.Y, W * O.Y - X * O.Z + Y * O.W + Z * O.X, W * O.Z + X * O.Y - Y * O.X + Z * O.W, W * O.W - X * O.X - Y * O.Y - Z * O.Z }; }
	static FQuat FindBetweenVectors(const FVector& A, const FVector& B)
	{
		const double Lengths = std::sqrt((A.X * A.X + A.Y * A.Y + A.Z * A.Z) * (B.X * B.X + B.Y * B.Y + B.Z * B.Z));
		const FQuat Q = { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X, Lengths + A.X * B.X + A.Y * B.Y + A.Z * B.Z };
		const double Long = std::sqrt(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W);
		return { Q.X / Long, Q.Y / Long, Q.Z / Long, Q.W / Long };
	}
};
inline const FQuat FQuat::Identity;
struct FRotator
{
	double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
	FRotator() = default;
	FRotator(double P, double Y, double R) : Pitch(P), Yaw(Y), Roll(R) {}
	FQuat Quaternion() const { check(Pitch == 0.0 && Roll == 0.0); const double Half = Yaw * 3.14159265358979323846 / 360.0; return { 0.0, 0.0, std::sin(Half), std::cos(Half) }; }
	static const FRotator ZeroRotator;
};
inline const FRotator FRotator::ZeroRotator;
struct FTransform // (what it was made of, kept as given)
{
	FRotator Turn;
	FQuat Way;
	FVector At = FVector(0.0), Size = FVector(1.0);
	FTransform() = default;
	FTransform(const FQuat& InWay, const FVector& InAt, const FVector& InSize) : Way(InWay), At(InAt), Size(InSize) {}
	FTransform(const FRotator& InTurn, const FVector& InAt, const FVector& InSize) : Turn(InTurn), At(InAt), Size(InSize) {}
	static const FTransform Identity;
};
inline const FTransform FTransform::Identity;

struct FString
{
	std::wstring S;
	FString() = default;
	FString(const TCHAR* Of) : S(Of) {}
	FString(const std::wstring& Of) : S(Of) {}
	const TCHAR* operator*() const { return S.c_str(); }
	friend FString operator+(const FString& A, const TCHAR* B) { return FString(A.S + B); }
	friend FString operator+(const TCHAR* A, const FString& B) { return FString(A + B.S); }
	friend FString operator/(const FString& A, const FString& B) { return FString(A.S + L"/" + B.S); }
	bool EndsWith(const TCHAR* With) const { return S.ends_with(With); }
	friend bool operator<(const FString& A, const FString& B) { return A.S < B.S; }
	template <class... A> static FString Printf(const TCHAR* Format, A... Args) { return FString(StubText(Format, Args...)); }
};
inline std::wstring UTF8_TO_TCHAR(const char* Of) { return std::wstring(Of, Of + std::strlen(Of)); }
struct FName { std::wstring S; FName() = default; FName(const TCHAR* Of) : S(Of) {} explicit FName(const FString& Of) : S(Of.S) {} };

// --- things of the engine's that the men's meshes hang on ---
class UObject { public: virtual ~UObject() = default; };
template <class T> struct TObjectPtr { T* P = nullptr; TObjectPtr() = default; TObjectPtr(T* Of) : P(Of) {} operator T*() const { return P; } T* operator->() const { return P; } T* Get() const { return P; } bool operator!=(std::nullptr_t) const { return P != nullptr; } bool operator==(const TObjectPtr& O) const { return P == O.P; } friend bool operator==(T* A, const TObjectPtr& B) { return A == B.P; } };
template <class T> struct TWeakObjectPtr { T* P = nullptr; TWeakObjectPtr() = default; TWeakObjectPtr(T* Of) : P(Of) {} T* Get() const { return P; } bool IsValid() const { return P != nullptr; } void Reset() { P = nullptr; } T* operator->() const { return P; } };
template <class T, class F> T* Cast(F* Of) { return dynamic_cast<T*>(Of); }
struct UClass {};
struct StubKept { static inline std::vector<std::unique_ptr<UObject>> All; };
template <class T> T* StubNew() { T* One = new T(); StubKept::All.emplace_back(One); return One; }
/** Every object made by a name, in the order of the making. */
struct StubNamed { static inline std::vector<std::pair<std::wstring, UObject*>> All; };
template <class T> T* NewObject(UObject*, const FName& Name) { check(IsInGameThread()); T* One = StubNew<T>(); StubNamed::All.emplace_back(Name.S, One); return One; }
inline FName MakeUniqueObjectName(UObject*, UClass*, const FName& Of) { return Of; }
constexpr int LOAD_NoWarn = 1, LOAD_Quiet = 2;
class UWorld;
class AActor : public UObject { public: UWorld* GetWorld() const { return nullptr; } };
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
	std::vector<std::vector<uint32>> Triangles; // (a group)
	std::vector<FName> Slots;
	int32 Vertices = 0;
	FPolygonGroupID CreatePolygonGroup() { Triangles.emplace_back(); return { { static_cast<int32>(Triangles.size()) - 1 } }; }
	void ReserveNewVertices(int32) {}
	void ReserveNewVertexInstances(int32) {}
	void ReserveNewTriangles(int32) {}
	FVertexID CreateVertex() { return { { Vertices++ } }; }
	FVertexInstanceID CreateVertexInstance(const FVertexID& Of) { CornerOf.push_back(Of.V); return { { static_cast<int32>(CornerOf.size()) - 1 } }; }
	void CreateTriangle(const FPolygonGroupID& Group, TArrayView<const FVertexInstanceID> Three) { for (int32 K = 0; K < Three.Count; ++K) Triangles[static_cast<size_t>(Group.V)].push_back(static_cast<uint32>(Three.At[K].V)); }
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
	int32 GetNumLODs() const { return Drawn.IsValid() ? Drawn->LODResources.Num() : 0; }
	void InitResources() { check(IsInGameThread() && !bInited); bInited = true; }
	void CalculateExtendedBounds() { bExtended = true; }
	const FBoxSphereBounds& GetBounds() const { check(bExtended); return Drawn->Bounds; }
	void CreateBodySetup() {}
	UBodySetup* GetBodySetup() { return &Body; }
	FMeshSectionInfoMap& GetSectionInfoMap() { return Infos; }
	void SetPositiveBoundsExtension(const FVector& To) { PositiveBoundsExtension = To; }
	void SetNegativeBoundsExtension(const FVector& To) { NegativeBoundsExtension = To; }

	void BuildFromMeshDescriptions(const TArray<const FMeshDescription*>& Levels, const FBuildMeshDescriptionsParams& Params)
	{
		check(IsInGameThread() && Params.bFastBuild && Levels.Num() > 0 && Levels.Num() <= MAX_STATIC_MESH_LODS);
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
			for (uint32 K = 0; K < MAX_STATIC_TEXCOORDS; ++K) Ways.SetVertexUV(I, K, K < From.Uv.size() ? From.Uv[K][I] : FVector2f::ZeroVector);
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
			Section.MaterialIndex = G; // (each group's slot is the material of its number: LandCloth's one, LandBattle's two)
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
			Infos.Set(L, To.Sections.Num(), { G, true, true });
			To.Sections.Add(Section);
		}
		To.IndexBuffer.SetIndices(Corners, Highest > TNumericLimits<uint16>::Max() ? EIndexBufferStride::Force32Bit : EIndexBufferStride::Force16Bit);
	}
};

enum class ECollisionEnabled { NoCollision };
namespace EComponentMobility { enum Type { Movable }; }
class UMeshComponent : public USceneComponent
{
public:
	std::map<int32, UMaterialInterface*> Paints;
	bool bShadow = true, bVisible = true, bRegistered = false;
	void SetupAttachment(USceneComponent*) {}
	void SetMaterial(int32 At, UMaterialInterface* To) { Paints[At] = To; }
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCanEverAffectNavigation(bool) {}
	void SetCastShadow(bool b) { bShadow = b; }
	void SetMobility(EComponentMobility::Type) {}
	void SetVisibility(bool b) { bVisible = b; }
	void RegisterComponent() { check(IsInGameThread() && !bRegistered); bRegistered = true; }
};
enum class EShadowCacheInvalidationBehavior { Auto, Rigid, Static };
class UStaticMeshComponent : public UMeshComponent
{
public:
	UStaticMesh* Mesh = nullptr;
	EShadowCacheInvalidationBehavior ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Auto;
	int32 WorldPositionOffsetDisableDistance = 0;
	bool bBends = true;
	int32 Forced = 0;
	bool bGone = false;
	static UClass* StaticClass() { static UClass One; return &One; }
	void SetStaticMesh(UStaticMesh* To) { Mesh = To; }
	UStaticMesh* GetStaticMesh() const { return Mesh; }
	void SetForcedLodModel(int32 To) { Forced = To; }
	void DestroyComponent() { check(IsInGameThread() && !bGone); bGone = true; }
	void SetEvaluateWorldPositionOffset(bool b) { bBends = b; }
};
class UInstancedStaticMeshComponent : public UStaticMeshComponent
{
public:
	int32 Numbers = 0, CulledFrom = 0, CulledTo = 0;
	bool bSwaps = false;
	std::vector<FTransform> Places;
	static UClass* StaticClass() { static UClass One; return &One; }
	void SetNumCustomDataFloats(int32 N) { Numbers = N; }
	void SetRemoveSwap() { bSwaps = true; }
	void SetHasPerInstancePrevTransforms(bool) {}
	void SetCullDistances(int32 From, int32 To) { CulledFrom = From; CulledTo = To; }
	void AddInstances(const TArray<FTransform>& Them, bool, bool) { check(IsInGameThread() && bRegistered); Places.insert(Places.end(), Them.begin(), Them.end()); }
};

struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
enum class EParallelForFlags { None, Unbalanced, ForceSingleThread };
/** Real threads: whoever is free takes the next, the caller among them. */
template <class F> void ParallelFor(int32 Count, F&& Do, EParallelForFlags How = EParallelForFlags::None)
{
	std::atomic<int32> Next{ 0 };
	const auto Work = [&]() { for (int32 K = Next++; K < Count; K = Next++) Do(K); };
	std::vector<std::thread> Helpers;
	for (int K = 1; K < (How == EParallelForFlags::ForceSingleThread ? 1 : Stub::Cores); ++K) Helpers.emplace_back(Work);
	Work();
	for (std::thread& One : Helpers) One.join();
}
namespace TheaterSpeed { inline bool bStraight = false; inline bool StraightCloth() { return bStraight; } }
