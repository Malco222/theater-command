#pragma once

// More of Tools/straight_cloth's small stand-in for Unreal, as far as Battle/LandBattle.cpp's LayField and LayThings and the
// class they are of (Battle/LandBattle.h) ask for it (laid_test.cpp). Names only, no engine code. Not for the game.

#include "../straight_cloth/stub.h"

#include <clocale>
#include <functional>

using int8 = std::int8_t;
using uint64 = std::uint64_t;
using SIZE_T = std::size_t;

// (the header tool's words)
#define UCLASS(...)
#define USTRUCT(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define GENERATED_BODY()
#define THEATERCOMMAND_API
#define LAND_SCOPE(Name)

template <class F> using TFunction = std::function<F>;
class UPrimitiveComponent;
class UWorld
{
public:
	bool IsPaused() const { return false; }
};
struct EEndPlayReason { enum Type { Quit }; };

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	static const FVector2D ZeroVector;
};
inline const FVector2D FVector2D::ZeroVector(0.0, 0.0);
struct FBox2D
{
	FVector2D Min, Max;
	bool bIsValid = false;
	FBox2D() = default;
	explicit FBox2D(EForceInit) {}
	FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax), bIsValid(true) {}
};
struct FVector4 { double X = 0.0, Y = 0.0, Z = 0.0, W = 0.0; FVector4() = default; FVector4(double InX, double InY, double InZ, double InW) : X(InX), Y(InY), Z(InZ), W(InW) {} };
struct FQuat { double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0; static const FQuat Identity; };
inline const FQuat FQuat::Identity;
struct FProcMeshTangent {};
class FBattleEffects {};
class FWeatherFall {};

// --- the command line: the words the test gives ---
struct FCommandLine
{
	static inline std::wstring Words;
	static const TCHAR* Get() { return Words.c_str(); }
};
struct FParse
{
	static size_t After(const TCHAR* In, const TCHAR* Key)
	{
		const std::wstring All = std::wstring(L" ") + In, Asked = std::wstring(L" -") + Key;
		const size_t At = All.find(Asked);
		return At == std::wstring::npos ? At : At - 1 + Asked.size();
	}
	static bool Param(const TCHAR* In, const TCHAR* Key)
	{
		const size_t At = After(In, Key);
		return At != std::wstring::npos && (In[At] == 0 || In[At] == L' ');
	}
	static bool Value(const TCHAR* In, const TCHAR* Key, FString& Out, bool = true)
	{
		const size_t At = After(In, Key);
		if (At == std::wstring::npos) return false;
		const std::wstring Rest(In + At);
		Out = FString(Rest.substr(0, Rest.find(L' ')));
		return true;
	}
	template <class N> requires std::is_arithmetic_v<N> static bool Value(const TCHAR* In, const TCHAR* Key, N& Out)
	{
		FString Text;
		if (!Value(In, Key, Text)) return false;
		Out = static_cast<N>(std::wcstod(*Text, nullptr));
		return true;
	}
};

// --- the ticker (what is given to it is never called here) ---
struct FTickerDelegate
{
	template <class T, class F> static FTickerDelegate CreateWeakLambda(T*, F&&) { return {}; }
};
struct FTSTicker
{
	static FTSTicker& GetCoreTicker() { static FTSTicker One; return One; }
	int AddTicker(const FTickerDelegate&, float) { return 0; }
};

// --- actors and what hangs on them ---
class UHierarchicalInstancedStaticMeshComponent : public UInstancedStaticMeshComponent {};
class UProceduralMeshComponent : public UMeshComponent
{
public:
	TArray<FVector> P, N;
	TArray<FColor> C;
	TArray<int32> T;
	static UClass* StaticClass() { static UClass One; return &One; }
	void CreateMeshSection(int32, const TArray<FVector>& InP, const TArray<int32>& InT, const TArray<FVector>& InN, const TArray<FVector2D>&, const TArray<FColor>& InC, const TArray<FProcMeshTangent>&, bool) { P = InP; T = InT; N = InN; C = InC; }
	void ClearMeshSection(int32 Section) { Cleared.push_back(Section); }
	void ClearAllMeshSections() { Cleared.push_back(0); }
	std::vector<int32> Cleared;
};
template <class T> T* NewObject(UObject* Owner, const UClass*, const FName& Name) { return NewObject<T>(Owner, Name); }

namespace TheaterSpeed
{
	inline bool bStraightMesh = false;
	inline int32 Quick = 0, Still = 0;
	inline bool StraightMesh() { return bStraightMesh; }
	inline int32 QuickField() { return Quick; }
	inline int32 StillLeaves() { return Still; }
	inline bool KeepShade() { return false; }
}
