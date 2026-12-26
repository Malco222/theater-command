#pragma once

// The campaign map's table with nothing on it but its frontier lines, for border_test.cpp: the map actor's own border
// functions and the keeper of its twins over the world's seam (cut out of the game's sources by cut.py), on the
// stand-ins of Tools/lean_still/shim for the engine and with the game's own still mesh. What is made up here is the
// ground's height, with fine sheets that stand up and go, and what the two functions ask of the engine besides.

#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"

#include <cstdlib>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

#define UPROPERTY(...)
constexpr int32 INDEX_NONE = -1;
enum EForceInit { ForceInit };
inline bool operator==(const FString& A, const FString& B) { return A.Text == B.Text; }
inline bool operator!=(const FString& A, const FString& B) { return A.Text != B.Text; }

struct FMath
{
	static double Max(double A, double B) { return A > B ? A : B; }
	static int32 Max(int32 A, int32 B) { return A > B ? A : B; }
	static double Min(double A, double B) { return A < B ? A : B; }
	static int32 FloorToInt32(double A) { return static_cast<int32>(std::floor(A)); }
	static int32 CeilToInt32(double A) { return static_cast<int32>(std::ceil(A)); }
	static double FloorToDouble(double A) { return std::floor(A); }
	static double CeilToDouble(double A) { return std::ceil(A); }
};
struct FBox2D
{
	FVector2D Min, Max;
	bool bIsValid = false;
	explicit FBox2D(EForceInit) {}
	FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax), bIsValid(true) {}
	FBox2D& operator+=(const FVector2D& P)
	{
		Min = bIsValid ? FVector2D{ FMath::Min(Min.X, P.X), FMath::Min(Min.Y, P.Y) } : P;
		Max = bIsValid ? FVector2D{ FMath::Max(Max.X, P.X), FMath::Max(Max.Y, P.Y) } : P;
		bIsValid = true;
		return *this;
	}
	FBox2D ExpandBy(double By) const { return FBox2D(FVector2D{ Min.X - By, Min.Y - By }, FVector2D{ Max.X + By, Max.Y + By }); }
	bool IsInside(const FVector2D& P) const { return P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y; }
};
struct FIntPoint
{
	int32 X = 0, Y = 0;
	FIntPoint(int32 InX, int32 InY) : X(InX), Y(InY) {}
	bool operator==(const FIntPoint& B) const { return X == B.X && Y == B.Y; }
};
inline uint32 GetTypeHash(uint64 A) { return static_cast<uint32>((A * 0x9e3779b97f4a7c15ull) >> 32); }
inline uint32 GetTypeHash(int32 A) { return static_cast<uint32>(A); }
inline uint32 GetTypeHash(const FColor& A) { return static_cast<uint32>(A.R) << 16 | static_cast<uint32>(A.G) << 8 | A.B | static_cast<uint32>(A.A) << 24; }
inline uint32 HashCombine(uint32 A, uint32 B) { return static_cast<uint32>(Stand::Mix(A, B) * 0x9e3779b97f4a7c15ull >> 32); }
inline uint32 GetTypeHash(const FVector& A)
{
	uint64 Parts[3];
	std::memcpy(Parts, &A, sizeof(Parts));
	return HashCombine(HashCombine(GetTypeHash(Parts[0]), GetTypeHash(Parts[1])), GetTypeHash(Parts[2]));
}
inline uint32 GetTypeHash(const FIntPoint& A) { return HashCombine(static_cast<uint32>(A.X), static_cast<uint32>(A.Y)); }
inline uint32 PointerHash(const void* A) { return GetTypeHash(static_cast<uint64>(reinterpret_cast<size_t>(A))); }
template <class TKey, class TValue> class TMap
{
	struct FHash
	{
		size_t operator()(const TKey& Key) const { return GetTypeHash(Key); }
	};
	std::unordered_map<TKey, TValue, FHash> Held;

public:
	int32 Num() const { return static_cast<int32>(Held.size()); }
	void Reset() { Held.clear(); }
	TValue& FindOrAdd(const TKey& Key) { return Held[Key]; }
	const TValue* Find(const TKey& Key) const
	{
		const auto Found = Held.find(Key);
		return Found == Held.end() ? nullptr : &Found->second;
	}
	void Add(const TKey& Key, const TValue& Value) { Held.insert_or_assign(Key, Value); }
	void Remove(const TKey& Key) { Held.erase(Key); }
};
template <class T> class TObjectPtr
{
	T* Held = nullptr;

public:
	TObjectPtr() = default;
	TObjectPtr(T* From) : Held(From) {}
	T* Get() const { return Held; }
	operator T*() const { return Held; }
	T* operator->() const { return Held; }
};
/** An ink by its name, sixteen bits a letter pair; the two ways of taking it (as light or as written) are two inks. */
struct FHexInk
{
	uint32 Said = 0;
	FColor ToFColor(bool bSRGB) const { return FColor{ static_cast<uint8>(Said), static_cast<uint8>(Said >> 8), static_cast<uint8>(Said >> 16), static_cast<uint8>(bSRGB ? 255 : 254) }; }
};
inline FHexInk FromHex(const TCHAR* Hex) { return FHexInk{ static_cast<uint32>(std::strtoul(Hex, nullptr, 16)) }; }

#include "chart_records.inl"

struct FCampaignMapData
{
	TArray<FCampaignRegion> Regions;
	std::unordered_map<std::string, FCampaignNation> Nations;
	double Width = 0.0, Height = 0.0, WorldWidth = 0.0, WorldMinX = 0.0;
	bool bWorld = false, bFar = false;
	FBox2D Charted = FBox2D(ForceInit);
	std::unordered_map<int64, std::vector<int32>> Near; // (the provinces by squares of twenty units)

	const FCampaignNation* FindNation(const FString& Tag) const
	{
		const auto Found = Nations.find(Tag.Text);
		return Found == Nations.end() ? nullptr : &Found->second;
	}
	static int64 Square(double X, double Y) { return static_cast<int64>(std::floor(X / 20.0)) * 100000 + static_cast<int64>(std::floor(Y / 20.0)); }
	void Rule()
	{
		Near.clear();
		for (const FCampaignRegion& Region : Regions)
		{
			for (double X = std::floor(Region.Bounds.Min.X / 20.0) * 20.0; X <= Region.Bounds.Max.X; X += 20.0)
			{
				for (double Y = std::floor(Region.Bounds.Min.Y / 20.0) * 20.0; Y <= Region.Bounds.Max.Y; Y += 20.0)
				{
					Near[Square(X, Y)].push_back(Region.Id);
				}
			}
		}
	}
	/** As the game's: the first province that holds the place, in this turn of the world or in the ones beside it. */
	int32 FindRegionAt(double InX, double Y) const
	{
		for (int32 Turn = 0; Turn <= (bWorld ? 2 : 0); ++Turn)
		{
			const double X = InX + (Turn == 1 ? -WorldWidth : Turn == 2 ? WorldWidth : 0.0);
			const auto Found = Near.find(Square(X, Y));
			if (Found == Near.end())
			{
				continue;
			}
			for (const int32 Id : Found->second)
			{
				const FCampaignRegion& Region = Regions[Id];
				if (!Region.Bounds.IsInside(FVector2D{ X, Y }))
				{
					continue;
				}
				for (const TArray<FVector2D>& Ring : Region.Polygons)
				{
					bool bInside = false;
					for (int32 i = 0, j = Ring.Num() - 1; i < Ring.Num(); j = i++)
					{
						if ((Ring[i].Y > Y) != (Ring[j].Y > Y) && X < (Ring[j].X - Ring[i].X) * (Y - Ring[i].Y) / (Ring[j].Y - Ring[i].Y) + Ring[i].X)
						{
							bInside = !bInside;
						}
					}
					if (bInside)
					{
						return Region.Id;
					}
				}
			}
		}
		return INDEX_NONE;
	}
};

struct FCampaignMeshBuffers;
class ACampaignMapActor : public AActor
{
public:
	FCampaignMapData Data;
	static constexpr double UnitScale = 10.0;
	float VerticalScale = 1.0f;
	UObject* Root = nullptr;
	TObjectPtr<UProceduralMeshComponent> BorderMesh;
	TObjectPtr<UMaterialInterface> InkMaterial, ProvinceInk, ProvincePaleInk;
	/** The fine sheets that stand: the ground in each is another than the coarse one's. */
	std::vector<std::pair<FBox2D, double>> Sheets;

	double WrapX(double X) const;
	bool OverSeam() const;
	FVector MapToWorld(double X, double Y, double Height = 0.0) const;
	float GroundAt(double X, double Y) const
	{
		const double Kept = WrapX(X);
		double Ground = 6.0 * std::sin(Kept * 0.11) + 5.0 * std::cos(Y * 0.07 + Kept * 0.03) + 2.0;
		for (const std::pair<FBox2D, double>& Sheet : Sheets)
		{
			Ground += Sheet.first.IsInside(FVector2D{ Kept, Y }) ? Sheet.second * std::sin(Kept * 1.3 + Y * 0.9) : 0.0;
		}
		return static_cast<float>(Ground);
	}
	FVector SurfacePointOver(double X, double Y, double Lift) const;
	FVector SurfacePointKept(double X, double Y, double Lift) const;
	void SeamLaidAgain(const UProceduralMeshComponent* Of);
	void BuildBorders();
#include "map_members.inl"
};
extern double SeamSight;
extern int32 BorderSquareMost;
