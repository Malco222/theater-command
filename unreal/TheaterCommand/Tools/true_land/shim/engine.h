#pragma once

// The engine's stand-ins for the campaign map's fourth look (Campaign/CampaignTrueLand.cpp, CampaignTrueWoods.cpp and what
// run.sh cuts out of CampaignMapActor.cpp), so that land_test.cpp builds the game's own files with no engine: as much of
// its vectors, colours, lists, words and meshes as they touch, written to do what the engine's do. The engine is z up and
// left-handed. (Tools/big_works/shim is the same for the great works.)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <strings.h>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using int32 = std::int32_t;
using int64 = std::int64_t;
using uint32 = std::uint32_t;
using uint8 = std::uint8_t;
using TCHAR = char;
#define TEXT(X) X
#define INDEX_NONE (-1)
#define PI (3.1415926535897932f)
#define UE_DOUBLE_PI (3.141592653589793238462643383279502884197169399)
#define UPROPERTY(...)
extern int32 Warned; // how many warnings and errors the game's code has written
#define UE_DOUBLE_HALF_PI (1.5707963267948966192313216916398)
#define MAX_int32 0x7fffffff
#define UE_DOUBLE_TWO_PI (6.283185307179586476925286766559)
#define UE_LOG(Category, Verbosity, Format, ...) ((void)(Log##Verbosity && ++Warned), std::printf(Format "\n" __VA_OPT__(, ) __VA_ARGS__))
constexpr bool LogLog = false, LogDisplay = false, LogWarning = true, LogError = true;

struct FMath
{
	static double Cos(double X) { return std::cos(X); }
	static double Sin(double X) { return std::sin(X); }
	static double Tan(double X) { return std::tan(X); }
	static double Sqrt(double X) { return std::sqrt(X); }
	static double Asin(double X) { return std::asin(X); }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double RadiansToDegrees(double X) { return X * (180.0 / 3.14159265358979323846); }
	static double Fmod(double X, double Y) { return std::fmod(X, Y); }
	static bool IsNearlyZero(double X) { return std::abs(X) < 1.0e-8; }
	static double Exp(double X) { return std::exp(X); }
	static double Pow(double X, double Y) { return std::pow(X, Y); }
	static double Frac(double X) { return X - std::floor(X); }
	static double FloorToDouble(double X) { return std::floor(X); }
	static float Sin(float X) { return std::sin(X); }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Square(T X) { return X * X; }
	template <class T> static T DegreesToRadians(T X) { return X * (T(3.14159265358979323846) / T(180)); }
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	template <class T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
	template <class T> static T Clamp(T X, T Low, T High) { return X < Low ? Low : X > High ? High : X; }
	template <class T, class U> static T Lerp(const T& A, const T& B, U K) { return static_cast<T>(A + (B - A) * K); }
	static double SmoothStep(double A, double B, double X) { const double T = X < A ? 0.0 : X >= B ? 1.0 : (X - A) / (B - A); return T * T * (3.0 - 2.0 * T); }
	static float SmoothStep(float A, float B, float X) { const float T = X < A ? 0.0f : X >= B ? 1.0f : (X - A) / (B - A); return T * T * (3.0f - 2.0f * T); }
	static int32 CeilToInt32(double X) { return static_cast<int32>(std::ceil(X)); }
	static int32 FloorToInt32(double X) { return static_cast<int32>(std::floor(X)); }
	static int32 RoundToInt32(double X) { return static_cast<int32>(std::floor(X + 0.5)); }
	static int32 DivideAndRoundUp(int32 A, int32 B) { return (A + B - 1) / B; }
};
template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }
enum EForceInit { ForceInit };

struct FVector2D
{
	bool operator==(const FVector2D& B) const { return X == B.X && Y == B.Y; }
	double X, Y;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	static const FVector2D ZeroVector;
	FVector2D operator+(const FVector2D& V) const { return { X + V.X, Y + V.Y }; }
	FVector2D operator-(const FVector2D& V) const { return { X - V.X, Y - V.Y }; }
	FVector2D operator*(double S) const { return { X * S, Y * S }; }
	FVector2D operator/(double S) const { return { X / S, Y / S }; }
	double Size() const { return std::hypot(X, Y); }
	double SizeSquared() const { return X * X + Y * Y; }
	FVector2D GetSafeNormal() const { const double L = Size(); return L > 1.0e-8 ? FVector2D(X / L, Y / L) : FVector2D(0.0, 0.0); }
	static double DotProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
	static double DistSquared(const FVector2D& A, const FVector2D& B) { return (A - B).SizeSquared(); }
	static double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }
};
inline const FVector2D FVector2D::ZeroVector(0.0, 0.0);

struct FVector
{
	double X, Y, Z;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector ZeroVector, UpVector, RightVector;
	FVector operator+(const FVector& V) const { return { X + V.X, Y + V.Y, Z + V.Z }; }
	FVector operator-(const FVector& V) const { return { X - V.X, Y - V.Y, Z - V.Z }; }
	FVector operator*(double S) const { return { X * S, Y * S, Z * S }; }
	FVector GetSafeNormal2D() const { const double L = std::hypot(X, Y); return L > 1.0e-8 ? FVector(X / L, Y / L, 0.0) : FVector(0.0, 0.0, 0.0); }
	FVector operator^(const FVector& V) const { return { Y * V.Z - Z * V.Y, Z * V.X - X * V.Z, X * V.Y - Y * V.X }; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	bool Equals(const FVector& V, double By) const { return std::abs(X - V.X) <= By && std::abs(Y - V.Y) <= By && std::abs(Z - V.Z) <= By; }
	FVector GetSafeNormal() const { const double L = Size(); return L > 1.0e-8 ? *this * (1.0 / L) : FVector(0.0, 0.0, 0.0); }
	void FindBestAxisVectors(FVector& A, FVector& B) const
	{
		const FVector First = std::abs(Z) > std::abs(X) && std::abs(Z) > std::abs(Y) ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0);
		A = (First - *this * DotProduct(First, *this)).GetSafeNormal();
		B = A ^ *this;
	}
	static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	static double Distance(const FVector& A, const FVector& B) { return (A - B).Size(); }
	static double DistSquared(const FVector& A, const FVector& B) { const FVector V = A - B; return V.X * V.X + V.Y * V.Y + V.Z * V.Z; }
	static double DistSquared2D(const FVector& A, const FVector& B) { return (A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y); }
};
inline const FVector FVector::ZeroVector(0.0, 0.0, 0.0), FVector::UpVector(0.0, 0.0, 1.0), FVector::RightVector(0.0, 1.0, 0.0);
struct FIntPoint
{
	int32 X, Y;
	FIntPoint() = default;
	FIntPoint(int32 InX, int32 InY) : X(InX), Y(InY) {}
	bool operator==(const FIntPoint& P) const { return X == P.X && Y == P.Y; }
};

struct FColor
{
	uint8 B, G, R, A;
	FColor() = default;
	FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : B(InB), G(InG), R(InR), A(InA) {}
	static FColor FromHex(const char* From) { const unsigned long All = std::strtoul(From, nullptr, 16); return FColor(static_cast<uint8>((All >> 16) & 255), static_cast<uint8>((All >> 8) & 255), static_cast<uint8>(All & 255)); }
	bool operator==(const FColor& C) const { return R == C.R && G == C.G && B == C.B && A == C.A; }
};
struct FLinearColor
{
	float R, G, B, A;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& C) : R(In(C.R)), G(In(C.G)), B(In(C.B)), A(static_cast<float>(C.A) / 255.0f) {}
	static const FLinearColor White, Black;
	FLinearColor operator*(float S) const { return { R * S, G * S, B * S, A * S }; }
	FLinearColor operator+(const FLinearColor& C) const { return { R + C.R, G + C.G, B + C.B, A + C.A }; }
	FLinearColor operator-(const FLinearColor& C) const { return { R - C.R, G - C.G, B - C.B, A - C.A }; }
	FLinearColor& operator+=(const FLinearColor& C) { return *this = *this + C; }
	FLinearColor GetClamped() const { return { FMath::Clamp(R, 0.0f, 1.0f), FMath::Clamp(G, 0.0f, 1.0f), FMath::Clamp(B, 0.0f, 1.0f), FMath::Clamp(A, 0.0f, 1.0f) }; }
	FColor ToFColor(bool bPicture) const { auto Byte = [bPicture](float V) { return static_cast<uint8>(std::floor(FMath::Clamp(bPicture ? Out(V) : V, 0.0f, 1.0f) * 255.0f + 0.5f)); }; return { Byte(R), Byte(G), Byte(B), static_cast<uint8>(FMath::Clamp(A, 0.0f, 1.0f) * 255.0f + 0.5f) }; }
	static float In(uint8 L) { const float C = static_cast<float>(L) / 255.0f; return C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f); }
	static float Out(float C) { return C <= 0.0031308f ? C * 12.92f : 1.055f * std::pow(C, 1.0f / 2.4f) - 0.055f; }
};
inline const FLinearColor FLinearColor::White(1.0f, 1.0f, 1.0f), FLinearColor::Black(0.0f, 0.0f, 0.0f);

template <int32 N> struct TInlineAllocator {};
struct FNoAllocator {};
template <class T, class TKept = FNoAllocator>
struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return static_cast<int32>(this->size()); }
	bool IsValidIndex(int32 K) const { return K >= 0 && K < Num(); }
	T* GetData() { return this->data(); }
	const T* GetData() const { return this->data(); }
	int32 Add(const T& One) { this->push_back(One); return Num() - 1; }
	T& AddDefaulted_GetRef() { this->emplace_back(); return this->back(); }
	bool Contains(const T& One) const { return std::find(this->begin(), this->end(), One) != this->end(); }
	void AddUnique(const T& One) { if (!Contains(One)) { Add(One); } }
	template <class TIs> bool ContainsByPredicate(TIs Is) const { return std::any_of(this->begin(), this->end(), Is); }
	template <class TIs> const T* FindByPredicate(TIs Is) const { const auto At = std::find_if(this->begin(), this->end(), Is); return At == this->end() ? nullptr : &*At; }
	template <class TIs> int32 RemoveAll(TIs Is) { const auto From = std::remove_if(this->begin(), this->end(), Is); const int32 Gone = static_cast<int32>(this->end() - From); this->erase(From, this->end()); return Gone; }
	void Append(std::initializer_list<T> Others) { this->insert(this->end(), Others.begin(), Others.end()); }
	void Append(const TArray& Others) { this->insert(this->end(), Others.begin(), Others.end()); }
	void SetNum(int32 Count) { this->resize(static_cast<size_t>(Count)); }
	void SetNumUninitialized(int32 Count) { this->resize(static_cast<size_t>(Count)); }
	void Init(const T& One, int32 Count) { this->assign(static_cast<size_t>(Count), One); }
	void Reserve(int32 Count) { this->reserve(static_cast<size_t>(Count)); }
	void Reset() { this->clear(); }
	T& Last() { return this->back(); }
	const T& Last() const { return this->back(); }
	template <class TLess> void Sort(TLess Less) { std::sort(this->begin(), this->end(), Less); }
	template <class TLess> void StableSort(TLess Less) { std::stable_sort(this->begin(), this->end(), Less); }
	T& operator[](int32 K) { return this->at(static_cast<size_t>(K)); }
	const T& operator[](int32 K) const { return this->at(static_cast<size_t>(K)); }
};
struct FBox
{
	FVector Min, Max;
	explicit FBox(const TArray<FVector>& Points) : Min(Points[0]), Max(Points[0])
	{
		for (const FVector& P : Points)
		{
			Min = FVector(std::min(Min.X, P.X), std::min(Min.Y, P.Y), std::min(Min.Z, P.Z));
			Max = FVector(std::max(Max.X, P.X), std::max(Max.Y, P.Y), std::max(Max.Z, P.Z));
		}
	}
};
struct FBox2D
{
	FVector2D Min, Max;
	bool bIsValid;
	explicit FBox2D(EForceInit) : Min(0.0, 0.0), Max(0.0, 0.0), bIsValid(false) {}
	FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax), bIsValid(true) {}
	FBox2D& operator+=(const FVector2D& P)
	{
		Min = bIsValid ? FVector2D(std::min(Min.X, P.X), std::min(Min.Y, P.Y)) : P;
		Max = bIsValid ? FVector2D(std::max(Max.X, P.X), std::max(Max.Y, P.Y)) : P;
		bIsValid = true;
		return *this;
	}
	bool Intersect(const FBox2D& B) const { return !(Min.X > B.Max.X || B.Min.X > Max.X || Min.Y > B.Max.Y || B.Min.Y > Max.Y); }
	bool IsInside(const FVector2D& P) const { return P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y; }
	FBox2D ExpandBy(double W) const { return { FVector2D(Min.X - W, Min.Y - W), FVector2D(Max.X + W, Max.Y + W) }; }
};

struct FString
{
	std::string Is;
	FString() = default;
	FString(const char* From) : Is(From) {}
	const char* operator*() const { return Is.c_str(); }
	FString operator+(const char* More) const { return FString((Is + More).c_str()); }
	void ParseIntoArray(TArray<FString>& Out, const char* At) const
	{
		for (size_t From = 0; From <= Is.size();)
		{
			const size_t To = std::min(Is.find(At, From), Is.size());
			if (To > From) { Out.Add(FString(Is.substr(From, To - From).c_str())); }
			From = To + 1;
		}
	}
	bool Split(const char* At, FString* Left, FString* Right) const
	{
		const size_t To = Is.find(At);
		if (To == std::string::npos) { return false; }
		*Left = FString(Is.substr(0, To).c_str());
		*Right = FString(Is.substr(To + 1).c_str());
		return true;
	}
};
struct FRandomStream
{
	uint32 Seed;
	explicit FRandomStream(int32 From) : Seed(static_cast<uint32>(From)) {}
	float FRandRange(float Low, float High) { Seed = Seed * 196314165u + 907633515u; return Low + (High - Low) * static_cast<float>(Seed >> 9) / 8388608.0f; }
	float FRand() { return FRandRange(0.0f, 1.0f); }
	int32 RandRange(int32 Low, int32 High) { const int32 Range = High - Low + 1; return Low + (Range > 0 ? FMath::Min(static_cast<int32>(FRand() * static_cast<float>(Range)), Range - 1) : 0); }
};
struct FName { FName(const char*) {} };
struct FCString
{
	static float Atof(const char* From) { return std::strtof(From, nullptr); }
	static int32 Stricmp(const char* A, const char* B) { return strcasecmp(A, B); }
};
template <class T>
struct TAutoConsoleVariable
{
	T Now;
	TAutoConsoleVariable(const char*, T First, const char*) : Now(First) {}
	T GetValueOnAnyThread() const { return Now; }
};
/** The words the game was started with. */
extern std::string Words;
struct FCommandLine { static const char* Get() { return Words.c_str(); } };
struct FParse
{
	static bool Param(const char* In, const char* Word) { return (std::string(In) + " ").find(std::string("-") + Word + " ") != std::string::npos; }
	static bool Said(const char* In, const char* Word, std::string& Out)
	{
		const char* At = std::strstr(In, Word);
		if (!At) { return false; }
		At += std::strlen(Word);
		Out.assign(At, std::strcspn(At, " "));
		return true;
	}
	static bool Value(const char* In, const char* Word, int32& Out) { std::string W; return Said(In, Word, W) && (Out = std::atoi(W.c_str()), true); }
	static bool Value(const char* In, const char* Word, FString& Out, bool) { return Said(In, Word, Out.Is); }
};
struct FPlatformTime { static double Seconds(); };

template <class T> struct TFuture;
template <> struct TFuture<void>
{
	std::shared_ptr<std::thread> Runs;
	bool IsValid() const { return Runs != nullptr; }
	void Wait() const { if (Runs && Runs->joinable()) { Runs->join(); } }
};
enum class EAsyncExecution { ThreadPool };
template <class TDo> TFuture<void> Async(EAsyncExecution, TDo Do) { TFuture<void> Out; Out.Runs = std::make_shared<std::thread>(Do); return Out; }
template <class TDo> void ParallelFor(int32 Count, TDo Do) { for (int32 K = 0; K < Count; ++K) { Do(K); } }

template <class T> struct TObjectPtr
{
	T* Is = nullptr;
	TObjectPtr() = default;
	TObjectPtr(T* From) : Is(From) {}
	operator T*() const { return Is; }
	T* operator->() const { return Is; }
	T* Get() const { return Is; }
};
struct UTexture2D {};
struct UMaterialInterface {};
struct UMaterialInstanceDynamic : UMaterialInterface
{
	std::vector<std::pair<std::string, float>> Numbers;
	static UMaterialInstanceDynamic* Create(UMaterialInterface*, void*) { return new UMaterialInstanceDynamic; }
	void SetScalarParameterValue(const char* Name, float Value) { Numbers.emplace_back(Name, Value); }
	void SetTextureParameterValue(const char*, UTexture2D*) {}
};
/** Which materials the game finds. */
extern bool bMaterialsMade;
template <class T> T* LoadObject(void*, const char*) { static T One; return bMaterialsMade ? &One : nullptr; }
struct USceneComponent {};
struct FProcMeshTangent {};
enum class ECollisionEnabled { NoCollision };
struct UProceduralMeshComponent
{
	struct FSection { TArray<FVector> Points; TArray<int32> Faces; TArray<FVector2D> Places; TArray<FColor> Colours; };
	std::vector<FSection> Sections;
	int32 TranslucencySortPriority = 0, Made = 0;
	bool bShown = true;
	void SetupAttachment(USceneComponent*) {}
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCastShadow(bool) {}
	void SetTranslucencySortDistanceOffset(float) {}
	void RegisterComponent() {}
	void SetVisibility(bool bNow) { bShown = bNow; }
	void SetMaterial(int32, UMaterialInterface*) {}
	void CreateMeshSection(int32 Which, const TArray<FVector>& P, const TArray<int32>& F, const TArray<FVector>& N, const TArray<FVector2D>& U, const TArray<FColor>& C, const TArray<FProcMeshTangent>&, bool)
	{
		++Made;
		if (static_cast<size_t>(Which) >= Sections.size()) { Sections.resize(static_cast<size_t>(Which) + 1); }
		Sections[static_cast<size_t>(Which)] = FSection{ P, F, U, C };
		if (N.Num() != P.Num() || C.Num() != P.Num() || (U.Num() != 0 && U.Num() != P.Num())) { std::printf("a mesh's lists are not of one length\n"); ++Warned; }
	}
	void CreateMeshSection(int32 Which, const TArray<FVector>& P, const TArray<int32>& F, const TArray<FVector>& N, const TArray<FVector2D>& U, const TArray<FVector2D>& U1, const TArray<FVector2D>& U2, const TArray<FVector2D>&, const TArray<FColor>& C, const TArray<FProcMeshTangent>& T, bool bCollides)
	{
		CreateMeshSection(Which, P, F, N, U, C, T, bCollides);
		if (U1.Num() != P.Num() || U2.Num() != P.Num()) { std::printf("a card's corners are not as many as its points\n"); ++Warned; }
	}
	void UpdateMeshSection(int32 Which, const TArray<FVector>& P, const TArray<FVector>&, const TArray<FVector2D>& U, const TArray<FColor>& C, const TArray<FProcMeshTangent>&)
	{
		FSection& One = Sections.at(static_cast<size_t>(Which));
		if (One.Points.Num() != P.Num() || U.Num() != P.Num() || C.Num() != P.Num()) { std::printf("a mesh is told new points, and not as many as it has\n"); ++Warned; }
		One.Points = P;
		One.Places = U;
		One.Colours = C;
	}
};
