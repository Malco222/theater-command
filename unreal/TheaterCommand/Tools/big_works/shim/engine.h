#pragma once

// The engine's stand-ins for Campaign/CampaignBigWorks.cpp and Campaign/CampaignTrueSeats.cpp, so that works_draw.cpp and
// Tools/true_seats/seats_draw.cpp build the game's own files with no engine: its vectors, colours, lists and maps, as much of them as that file touches, written to do what the engine's do.
// (The engine is z up and left-handed; its random stream is the engine's own two numbers.)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <vector>

using int32 = std::int32_t;
using uint32 = std::uint32_t;
using uint8 = std::uint8_t;
using TCHAR = char;
#define TEXT(X) X
#define INDEX_NONE (-1)
#define UE_DOUBLE_TWO_PI 6.283185307179586476925286766559
#define UE_LOG(Category, Verbosity, Format, ...) std::printf(Format "\n" __VA_OPT__(, ) __VA_ARGS__)
#define THEATER_SPEED_SCOPE(Name)

struct FMath
{
	static double Cos(double X) { return std::cos(X); }
	static double Sin(double X) { return std::sin(X); }
	static double DegreesToRadians(double X) { return X * UE_DOUBLE_TWO_PI / 360.0; }
	static double RadiansToDegrees(double X) { return X * 360.0 / UE_DOUBLE_TWO_PI; }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double Sqrt(double X) { return std::sqrt(X); }
	static double Pow(double X, double Y) { return std::pow(X, Y); }
	static double Square(double X) { return X * X; }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	template <class T, class U> static T Lerp(const T& A, const T& B, U K) { return A + (B - A) * K; }
	template <class T> static T Clamp(T X, T Low, T High) { return X < Low ? Low : X > High ? High : X; }
	static int32 CeilToInt32(double X) { return static_cast<int32>(std::ceil(X)); }
	static int32 FloorToInt32(double X) { return static_cast<int32>(std::floor(X)); }
	static int32 RoundToInt32(double X) { return static_cast<int32>(std::floor(X + 0.5)); }
};

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	static const FVector2D ZeroVector;
	FVector2D operator+(const FVector2D& V) const { return { X + V.X, Y + V.Y }; }
	FVector2D operator-(const FVector2D& V) const { return { X - V.X, Y - V.Y }; }
	FVector2D operator*(double S) const { return { X * S, Y * S }; }
	bool operator==(const FVector2D& V) const { return X == V.X && Y == V.Y; }
	FVector2D GetSafeNormal() const { const double L = std::hypot(X, Y); return L > 1.0e-8 ? FVector2D(X / L, Y / L) : FVector2D(); }
	static double Distance(const FVector2D& A, const FVector2D& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
	static double DistSquared(const FVector2D& A, const FVector2D& B) { return (A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y); }
};
inline const FVector2D FVector2D::ZeroVector;

struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector ZeroVector, UpVector, ForwardVector, RightVector;
	FVector operator+(const FVector& V) const { return { X + V.X, Y + V.Y, Z + V.Z }; }
	FVector operator-(const FVector& V) const { return { X - V.X, Y - V.Y, Z - V.Z }; }
	FVector operator-() const { return { -X, -Y, -Z }; }
	FVector operator*(double S) const { return { X * S, Y * S, Z * S }; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	FVector GetSafeNormal() const { const double L = std::sqrt(X * X + Y * Y + Z * Z); return L > 1.0e-8 ? *this * (1.0 / L) : FVector(); }
	static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	static FVector CrossProduct(const FVector& A, const FVector& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
};
inline const FVector FVector::ZeroVector{}, FVector::UpVector{ 0.0, 0.0, 1.0 }, FVector::ForwardVector{ 1.0, 0.0, 0.0 }, FVector::RightVector{ 0.0, 1.0, 0.0 };

enum EForceInit { ForceInit };
struct FBox2D
{
	FVector2D Min, Max;
	FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax) {}
	explicit FBox2D(EForceInit) : Min(1.0e9, 1.0e9), Max(-1.0e9, -1.0e9) {}
	void operator+=(const FVector2D& P) { Min = FVector2D(std::fmin(Min.X, P.X), std::fmin(Min.Y, P.Y)); Max = FVector2D(std::fmax(Max.X, P.X), std::fmax(Max.Y, P.Y)); }
	bool IsInside(const FVector2D& P) const { return P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y; }
};
#define PI 3.1415926535897932
#define check(X)
struct FIntPoint
{
	int32 X = 0, Y = 0;
	FIntPoint() = default;
	FIntPoint(int32 InX, int32 InY) : X(InX), Y(InY) {}
	bool operator<(const FIntPoint& P) const { return X != P.X ? X < P.X : Y < P.Y; }
};
struct FIntVector
{
	int32 X = 0, Y = 0, Z = 0;
	FIntVector() = default;
	FIntVector(int32 InX, int32 InY, int32 InZ) : X(InX), Y(InY), Z(InZ) {}
};
struct FIntVector4
{
	int32 X = 0, Y = 0, Z = 0, W = 0;
};

struct FColor
{
	uint8 R = 0, G = 0, B = 0, A = 255;
	static FColor FromHex(const char* Hex)
	{
		unsigned int Whole = 0;
		std::sscanf(Hex, "%x", &Whole);
		FColor Out;
		Out.R = static_cast<uint8>(Whole >> 16);
		Out.G = static_cast<uint8>((Whole >> 8) & 255u);
		Out.B = static_cast<uint8>(Whole & 255u);
		return Out;
	}
};
struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& C) : R(In(C.R)), G(In(C.G)), B(In(C.B)), A(static_cast<float>(C.A) / 255.0f) {}
	FLinearColor operator*(float S) const { return { R * S, G * S, B * S, A * S }; }
	FLinearColor operator+(const FLinearColor& C) const { return { R + C.R, G + C.G, B + C.B, A + C.A }; }
	FLinearColor operator-(const FLinearColor& C) const { return { R - C.R, G - C.G, B - C.B, A - C.A }; }
	FLinearColor GetClamped() const { return { FMath::Clamp(R, 0.0f, 1.0f), FMath::Clamp(G, 0.0f, 1.0f), FMath::Clamp(B, 0.0f, 1.0f), FMath::Clamp(A, 0.0f, 1.0f) }; }
	FColor ToFColor(bool) const { FColor C; C.R = Out(R); C.G = Out(G); C.B = Out(B); C.A = static_cast<uint8>(A * 255.0f); return C; }
	static float In(uint8 L) { const double C = L / 255.0; return static_cast<float>(C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4)); }
	static uint8 Out(float V) { const double C = V; return static_cast<uint8>(std::floor((C <= 0.0031308 ? C * 12.92 : 1.055 * std::pow(C, 1.0 / 2.4) - 0.055) * 255.0 + 0.5)); }
};

template <class T>
struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return static_cast<int32>(this->size()); }
	bool IsValidIndex(int32 K) const { return K >= 0 && K < Num(); }
	int32 Add(const T& One) { this->push_back(One); return Num() - 1; }
	template <class... Parts> void Emplace(Parts&&... Each) { this->push_back(T{ std::forward<Parts>(Each)... }); }
	template <class Test> bool ContainsByPredicate(Test Holds) const { return std::any_of(this->begin(), this->end(), Holds); }
	T& AddDefaulted_GetRef() { this->emplace_back(); return this->back(); }
	bool Contains(const T& One) const { return std::find(this->begin(), this->end(), One) != this->end(); }
	void AddUnique(const T& One) { if (!Contains(One)) { Add(One); } }
	void Append(const TArray& Others) { this->insert(this->end(), Others.begin(), Others.end()); }
	void Append(const T* From, int32 Count) { this->insert(this->end(), From, From + Count); }
	void SetNum(int32 Count) { this->resize(static_cast<size_t>(Count)); }
	void Reset(int32 = 0) { this->clear(); }
	const T& Last() const { return this->back(); }
	T* GetData() { return this->data(); }
	T& operator[](int32 K) { return this->at(static_cast<size_t>(K)); }
	const T& operator[](int32 K) const { return this->at(static_cast<size_t>(K)); }
};
template <class K, class V>
struct TMap
{
	std::map<K, V> Held;
	V& Add(const K& Key, const V& Value) { return Held[Key] = Value; }
	V* Find(const K& Key) { const auto It = Held.find(Key); return It == Held.end() ? nullptr : &It->second; }
	const V* Find(const K& Key) const { const auto It = Held.find(Key); return It == Held.end() ? nullptr : &It->second; }
	V FindRef(const K& Key) const { const V* Found = Find(Key); return Found ? *Found : V(); }
	V& FindOrAdd(const K& Key) { return Held[Key]; }
	V& operator[](const K& Key) { return Held.at(Key); }
	int32 Num() const { return static_cast<int32>(Held.size()); }
	void Reset() { Held.clear(); }
	bool OrderIndependentCompareEqual(const TMap& Other) const { return Held == Other.Held; }
};
template <class K, class V>
struct TPair
{
	K Key;
	V Value;
};
template <class T> using TFunctionRef = std::function<T>;
template <class T> T&& MoveTemp(T& One) { return std::move(One); }
template <class Do> void ParallelFor(int32 Count, Do Each) { for (int32 I = 0; I < Count; ++I) { Each(I); } }
template <class T>
struct TSet
{
	std::set<T> Held;
	void Add(const T& One) { Held.insert(One); }
	bool Contains(const T& One) const { return Held.count(One) > 0; }
	int32 Num() const { return static_cast<int32>(Held.size()); }
};

inline uint32 HashCombine(uint32 A, uint32 C) { return A * 31u + C * 2654435761u + (C >> 7); }
inline uint32 GetTypeHash(int32 V) { return static_cast<uint32>(V); }
inline uint32 GetTypeHash(double V) { std::uint64_t Bits = 0; std::memcpy(&Bits, &V, sizeof V); return static_cast<uint32>(Bits) + static_cast<uint32>(Bits >> 32) * 23u; }
inline uint32 GetTypeHash(float V) { uint32 Bits = 0; std::memcpy(&Bits, &V, sizeof V); return Bits; }
inline uint32 GetTypeHash(const FVector2D& V) { return HashCombine(GetTypeHash(V.X), GetTypeHash(V.Y)); }
inline uint32 GetTypeHash(const FIntVector& V) { return HashCombine(GetTypeHash(V.X), HashCombine(GetTypeHash(V.Y), GetTypeHash(V.Z))); }

struct FRandomStream
{
	uint32 Seed;
	explicit FRandomStream(int32 InSeed) : Seed(static_cast<uint32>(InSeed)) {}
	float FRand() { Seed = Seed * 196314165u + 907633515u; const uint32 Bits = 0x3F800000u | (Seed >> 9); float F = 0.0f; std::memcpy(&F, &Bits, sizeof F); return F - 1.0f; }
	float FRandRange(float Low, float High) { return Low + (High - Low) * FRand(); }
};
template <class T>
struct TAutoConsoleVariable
{
	T Now;
	TAutoConsoleVariable(const char*, T First, const char*) : Now(First) {}
	T GetValueOnGameThread() const { return Now; }
};
struct FCommandLine { static const char* Get() { return ""; } };
struct FParse
{
	static bool Param(const char*, const char*) { return true; }
	static bool Value(const char*, const char*, int32&) { return false; }
};
struct FPlatformTime { static double Seconds() { return 0.0; } };
struct FProcMeshTangent {};
struct UMaterialInterface {};
