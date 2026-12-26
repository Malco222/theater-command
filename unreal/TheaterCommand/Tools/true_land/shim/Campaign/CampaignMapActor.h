#pragma once

// The table's actor as far as the map's fourth look knows it. The look's own members are cut out of the game's header by
// cut.py (true_land_members.inc), so a name or a type that no longer agrees does not compile.

#include <map>
#include <set>

#include "../engine.h"

template <class K, class V>
struct TMap : std::map<K, V>
{
	V& FindOrAdd(const K& Key) { return (*this)[Key]; }
};
struct FMiniatureMesh;
struct AArmyPiece
{
	FVector At{ 0.0, 0.0, 0.0 }, Camp{ 0.0, 0.0, 0.0 };
	bool bCamps = false;
	bool IsHidden() const { return false; }
	FVector GetActorLocation() const { return At; }
	FVector GetActorScale3D() const { return FVector(1.0, 1.0, 1.0); }
	double GetBaseRadius() const { return 34.0; }
	bool IsInCamp() const { return bCamps; }
	bool IsMarching() const { return false; }
	FVector GetCampFire() const { return Camp; }
	int32 GetRegionId() const { return 3; }
};
struct FCampaignRegion
{
	int32 Id = 0, Factories = 0;
	FVector2D Center{ 0.0, 0.0 };
};
struct FCampaignMapData
{
	TArray<FCampaignRegion> Regions;
	double Width = 0.0, Height = 0.0;
	bool bWorld = false;
	double WorldWidth = 0.0;
	std::function<int32(double, double)> Whose; // (which province a place is, where a test has them)
	bool IsLoaded() const { return true; }
	int32 FindRegionAt(double X, double Y) const { return Whose ? Whose(X, Y) : 0; }
};
struct FCampaignTerrain
{
	int32 NX = 0, NY = 0;
	double Cell = 1.5;
	TArray<float> Height;
	TArray<std::int16_t> Region;
	int32 Index(int32 I, int32 J) const { return J * NX + I; }
};
struct FCampaignGround
{
	TArray<FColor> Ground, Masks, Cover;
};
struct FLandRiver { std::string Name; TArray<FVector2D> Course; };
struct FLandCrossing { int32 A = INDEX_NONE, B = INDEX_NONE, River = INDEX_NONE; FVector2D At{ 0.0, 0.0 }; };
struct FLandRail { int32 A = INDEX_NONE, B = INDEX_NONE; FVector2D At{ 0.0, 0.0 }; };
struct FLandFeatures
{
	TArray<FLandRiver> Rivers;
	TArray<FLandCrossing> Crossings;
	TArray<FLandRail> Rails;
};
struct FCampaignMeshBuffers
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FColor> Colors;
	int32 AddVertex(const FVector& At, const FVector&, const FColor& Ink) { Colors.Add(Ink); return Vertices.Add(At); }
	void AddTriangleFacingUp(int32 A, int32 B, int32 C)
	{
		const FVector Facing = (Vertices[B] - Vertices[C]) ^ (Vertices[A] - Vertices[C]);
		Triangles.Append({ A, Facing.Z >= 0.0 ? B : C, Facing.Z >= 0.0 ? C : B });
	}
};

struct FTrueSquare;
struct ACampaignMapActor
{
	static double ArmyClearing(int32) { return 7.8; } // (tc.Map.TrueArmies off: the clearing of old)
	static constexpr double UnitScale = 10.0;
	FCampaignMapData Data;
	FCampaignTerrain Terrain;
	FCampaignGround Paint;
	FLandFeatures Land;
	struct FLandSheet { TArray<TArray<float>> Heights; TArray<FIntPoint> Sizes; } HomeLand;
	TArray<FVector2D> GunClearings;
	TArray<FIntPoint> TreeSquareOf;
	TArray<int32> TreesDue;
	double TreeSquare = 0.0;
	TArray<TArray<FVector2D>> TreeClearingsKept, RiverPaths;
	TArray<TArray<double>> RiverHalf;
	TArray<double> RiverBroad;
	TArray<int32> ShownDown;
	int32 TreeLook = 0;
	float WinterHard = 0.0f, Moon = 0.0f, NightNow = 0.0f, FrontLineGlow = 0.085f;
	TObjectPtr<USceneComponent> Root;
	TObjectPtr<UMaterialInstanceDynamic> WoodsMaterial, TreeShadeInk, RiverShadeInk;
	std::map<int32, double> RoofsOf;
	/** (tc.Map.TrueSeats) The shipyards and airfields with a place of their own: the game's own struct, and those the test sets down. */
#include "true_seat_ground.inc"
	TArray<FSeatGround> SeatGrounds;
	TArray<FSeatGround> SeatGroundsNear(const FBox2D& Stretch) const;

	FVector MapToWorld(double X, double Y, double Height = 0.0) const { return FVector((Data.Height * 0.5 - Y) * UnitScale, (X - Data.Width * 0.5) * UnitScale, Height * UnitScale); }
	FVector2D WorldToMap(const FVector& World) const { return FVector2D(World.Y / UnitScale + Data.Width * 0.5, Data.Height * 0.5 - World.X / UnitScale); }
	double HeightAt(double X, double Y) const;
	float GroundAt(double X, double Y) const { return static_cast<float>(HeightAt(X, Y)); }
	FVector SurfacePoint(double X, double Y, double Lift = 0.0) const { return MapToWorld(X, Y, std::max(HeightAt(X, Y), 0.0) + Lift); }
	FVector SurfacePointOver(double X, double Y, double Lift) const { return SurfacePoint(X, Y, Lift); }
	double TownRadius(int32 RegionId) const { return RoofsOf.at(RegionId); }
	float GetMoonlight() const { return Moon; }
	static float SnowLying(const FVector2D& Place, float Hard, float SouthHard = 0.0f);

	// the smoke
	struct FSinkingShip { FVector At{ 0.0, 0.0, 0.0 }; double High = 10.0, Long = 10.0, T = 0.0; };
	struct FFrontFire { FVector At{ 0.0, 0.0, 0.0 }; float Size = 1.0f, Heat = 1.0f; };
	struct FBattleSmoke { FVector Where{ 0.0, 0.0, 0.0 }; double Began = 0.0; };
	TArray<FSinkingShip> SinkingShips;
	TArray<FVector> Smoulders, SiegeFires, PrizeFires, FrontGlow;
	TArray<FFrontFire> FrontFires;
	TArray<FBattleSmoke> Battles;
	TArray<TObjectPtr<AArmyPiece>> Pieces;
	/** A chimney of a town, for the test to stand. */
	TArray<FVector> TestChimneys;
	/** What the eye is, for the test: where it stands, what is right and up for it, and the clock. */
	FVector TestEye{ 0.0, 0.0, 0.0 }, TestRight{ 0.0, 1.0, 0.0 }, TestUp{ 0.0, 0.0, 1.0 };
	double TestNow = 0.0;
	struct FDisc { FVector At; double Radius; FLinearColor Ink; };
	TArray<FDisc> Discs; // what is still drawn as a disc
	void TestSmoke(float CameraDistance, const FVector& CameraFocus);
	/** The rivers' ribbon and their damp ground, laid by the game's own lines (Land.Rivers' courses as they stand). */
	FCampaignMeshBuffers TestRivers, TestDamps;
	TArray<double> TestBroads; // how broad each of them is
	void TestLayRivers();

#include "true_land_members.inc"
};
