#pragma once

// The table's actor as far as Campaign/CampaignBigWorks.cpp knows it. Its own part of the class is cut out of the game's
// header by run.sh (big_works_members.inc), so a name or a type that no longer agrees does not compile. The same for
// Campaign/CampaignTrueSeats.cpp where TRUE_SEATS is given (Tools/true_seats/run.sh: true_seats_members.inc).

#include "engine.h"

struct FMiniatureMesh
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FColor> Colors;
	bool bTrim = false;
	TArray<FVector2D> Trim;
	FLinearColor Sooted(const FLinearColor& Clean, float Left) const { return bTrim ? FMath::Lerp(Clean, FLinearColor(0.30f, 0.28f, 0.25f), 0.25f) * Left : Clean; }
};
struct UProceduralMeshComponent
{
	FMiniatureMesh Laid;
	int32 Sections = 0, Stood = 0;
	void ClearAllMeshSections() { Laid = FMiniatureMesh(); Sections = 0; }
	void CreateMeshSection(int32, const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, const TArray<FVector2D>& U, const TArray<FColor>& C, const TArray<FProcMeshTangent>&, bool)
	{
		Laid.Vertices = V;
		Laid.Triangles = T;
		Laid.Normals = N;
		Laid.Colors = C;
		Laid.Trim = U;
		++Sections;
		++Stood;
	}
	void SetMaterial(int32, UMaterialInterface*) {}
};
struct FCampaignRegion
{
	int32 Id = 0, Factories = 0, VictoryPoints = 0;
	bool bOil = false, bPort = false;
	FVector2D Center;
	TArray<int32> Neighbors;
	std::string Name, Owner;
	bool bCapital = false; // (this and the next line: for the names' test, Tools/map_names)
	FVector2D Centroid;
	std::string Terrain, Home;
};
struct FCampaignNation
{
	FColor Color;
};
struct FCampaignMapData
{
	TArray<FCampaignRegion> Regions;
	bool IsLoaded() const { return Regions.Num() > 0; }
	int32 FindRegionAt(double X, double Y) const;
	std::map<std::string, FCampaignNation> Nations;
	const FCampaignNation* FindNation(const std::string& Tag) const { const auto It = Nations.find(Tag); return It == Nations.end() ? nullptr : &It->second; }
};
struct FLandRail
{
	int32 A = INDEX_NONE, B = INDEX_NONE;
	FVector2D At;
};
struct FLandFeatures
{
	TArray<FLandRail> Rails;
};
namespace TheaterSpeed
{
	inline double TreesSpread() { return 4.0; }
}

struct ACampaignMapActor
{
	bool bTrueFields = true; // (tc.Map.TrueFields, as the game comes)
	FCampaignMapData Data;
	FLandFeatures Land;
	bool bLandLaid = true;
	double UnitScale = 10.0, TreeSquare = 1300.0;
	TArray<FIntVector4> LastWorks;
	TMap<int32, int32> WreckedIn;
	TMap<int32, FVector2D> TownQuays;
	TArray<TArray<FVector2D>> RiverPaths;
	TArray<double> RiverBroad;
	TArray<UProceduralMeshComponent*> TreeMeshes;
	TArray<FIntPoint> TreeSquareOf;
	TArray<int32> TreesDue;
	TArray<TArray<FVector2D>> TreeClearingsKept;
	UProceduralMeshComponent TownsStand, WorksStand;
	UProceduralMeshComponent* TownMesh = &TownsStand;
	UProceduralMeshComponent* BigWorksMesh = &WorksStand;
	UMaterialInterface *SceneryMaterial = nullptr, *TownMaterial = nullptr;
	float ShownNight = 0.0f, NightNow = 0.0f;
	bool bLamplightNow = false;
	double Roll = 0.0; // how far the ground rises and falls, for a look at the footings
	std::map<int32, double> RoofsOf;
	int32 TownsBuilt = 0;
	struct FMapWord
	{
		FVector2D From, To;
		bool bRegion = false, bOverRoofs = false;
		double Height = 0.0;
		std::string Text;
	};
	TArray<FMapWord> MapWords;
	int32 WordsBuilt = 0, SquaresPlanted = 0;
	UProceduralMeshComponent SeatsStand, SeatsLie;
	UProceduralMeshComponent *SeatsMesh = &SeatsStand, *SeatsFlatMesh = &SeatsLie;
	TMap<int32, FVector2D> AirfieldSpots, AirfieldLie;
	bool bAirfieldsKnown = false;
	TSet<int32> AirfieldsUsed;
	struct FTerrain
	{
		double Cell = 1.5;
		int32 NX = 0, NY = 0;
		int32 Index(int32 I, int32 J) const { return J * NX + I; }
	} Terrain;
	struct FPaint
	{
		TArray<FColor> Ground;
	} Paint;
	std::function<double(double, double)> GroundGiven; // the ground, where it is not the made-up one

	double TownRadius(int32 RegionId) const { return RoofsOf.at(RegionId); }
	double TownSpread(int32) const { return 1.0; }
	double CivicTurn(int32) const { return 0.0; }
	double CivicNear(int32 RegionId) const { return RoofsOf.at(RegionId) + 2.4; }
	double GroundAt(double X, double Y) const { return GroundGiven ? GroundGiven(X, Y) : 1.0 + Roll * std::sin(X * 0.21) * std::cos(Y * 0.17); }
	FVector MapToWorld(double X, double Y, double Up) const { return FVector(-Y * UnitScale, X * UnitScale, Up * UnitScale); }
	FVector2D WorldToMap(const FVector& At) const { return FVector2D(At.Y / UnitScale, -At.X / UnitScale); }
	FVector SurfacePoint(double X, double Y, double Lift) const { return MapToWorld(X, Y, GroundAt(X, Y) + Lift); }
	FVector ArmySpot(int32 RegionId, int32 Slot, int32 Count = 1, bool* bOutSmall = nullptr) const;
	void BuildTowns() { ++TownsBuilt; TownsBuiltForWorks = BigWorksTownStamp(); }
#ifdef MAP_NAMES // (Tools/map_names: the game's own, cut out of its file)
	static inline bool bNamesUnder = true;
	static bool NamesUnderWanted() { return bNamesUnder; }
	static inline bool bFlagsHome = true;
	static bool FlagsHomeWanted() { return bFlagsHome; }
	bool IsInField(const FVector2D& Place) const;
	double FieldRoom(const FVector2D& Middle, double Out) const;
	void BuildWords();
#else
	void BuildWords() { ++WordsBuilt; }
#endif
	void SetNight(float, bool) {}
	void BuildTrees(const TSet<FIntPoint>* Only) { SquaresPlanted += Only->Num(); }
	void SeamLaidAgain(const UProceduralMeshComponent*) {}
	static bool BigWorksWanted();
	void ShowFactories(const TMap<int32, int32>& FromRules);
	int32 FactoriesAt(int32 RegionId) const;
#include "big_works_members.inc"
#ifdef TRUE_SEATS
#include "true_seats_members.inc"
#endif
};
