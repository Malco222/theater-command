#pragma once

// The table's actor as far as Campaign/CampaignRiverMouths.cpp knows it, on the engine's stand-ins of Tools/big_works/shim.

#include "engine.h"

struct FString : std::string
{
	using std::string::string;
	FString(const std::string& Of) : std::string(Of) {}
	bool IsEmpty() const { return empty(); }
	const char* operator*() const { return c_str(); }
};
struct FCampaignLake
{
	FString Name;
	TArray<FVector2D> Outline;
};
struct FLandRiver
{
	FString Name;
	TArray<FVector2D> Course;
	FString Into;
};
struct FCampaignRegion
{
	FVector2D Center;
};
struct FCampaignMapData
{
	TArray<FCampaignRegion> Regions;
	bool bWorld = false;
	double Width = 0.0, Height = 0.0;
	TArray<TArray<FVector2D>> Land;
	TArray<FCampaignLake> Lakes;
	int32 FindRegionAt(double X, double Y) const;
	bool IsCharted(double, double) const { return true; }
	static bool PointInRing(const TArray<FVector2D>& Ring, double X, double Y);
};
struct ACampaignMapActor
{
	FCampaignMapData Data;
	struct { TArray<FLandRiver> Rivers; } Land;
	struct
	{
		bool HasElevation() const { return false; }
		float MetresAt(double, double) const { return 0.0f; }
	} WorldTerrain;
	struct FFlags : std::vector<bool>
	{
		void Init(bool bAll, int32 Count) { assign(static_cast<size_t>(Count), bAll); }
		std::vector<bool>::reference operator[](int32 K) { return at(static_cast<size_t>(K)); }
	} RiverSinks;
	double WrapX(double X) const { return X; }
#ifdef TRUE_QUAYS // (Tools/true_quays)
	float GroundAt(double X, double Y) const;
	bool SeatQuay(int32 RegionId, double Reach, double Size, bool bWas, FVector2D& Quay, double& Bearing, int32& Ships);
	static bool TrueQuaysWanted();
	struct FSeatedQuay
	{
		double Reach = -1.0, Size = 0.0, OldBearing = 0.0, NowBearing = 0.0;
		FVector2D Town = FVector2D::ZeroVector, Old = FVector2D::ZeroVector, Now = FVector2D::ZeroVector;
		bool bOld = false, bHas = false;
		int32 Ships = 3;
	};
	TMap<int32, FSeatedQuay> SeatedQuays;
#else
	float GroundAt(double X, double Y) const { return ChartSeaAt(FVector2D(X, Y)) ? -0.5f : 0.6f; } // (Europe's ground as its chart draws it)
#endif
	static bool RiverMouthsWanted();
	bool ChartSeaAt(const FVector2D& At) const;
	void BoxLands() const;
	mutable TArray<FBox2D> LandBoxes;
	void CarryRiversOn();
};
