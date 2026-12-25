// The proof for tc.Speed.TownsChanged (Campaign/CampaignMapActor.cpp and Campaign/TownSums.cpp), 25 December 2026: the game's
// own building of the campaign map's towns, cut out of its sources (cut.py) and built against hand-written stand-ins for
// Unreal, raises every town of the real map with the game's own Township (town_side.cpp) and lays the squares of country
// they stand in. Two tables go through the same months side by side: one builds as the game always has, the other with the
// switch on. After every building everything the two leave is held against each other byte for byte: every square's mesh
// (points, corners, facings, places on the painted sheet, paint, and the material each part wears), the lights, and every
// list kept for others. And the squares the second one laid again are counted against the squares that had to be.
//
//   towns_proof <TheaterCommand folder> [-TheaterWorld [-TheaterFar]] [-Quick] [-Log]
//
// No word: Europe's map. -TheaterWorld: the smaller map with the Americas; with -TheaterFar the whole world, the map the
// MacBook Air's figures are of. -Quick leaves out the last part (one number of one list changed). -Log shows the game's own lines.
//
// A line a building goes to standard output: "<what> plain <sum of the bytes> <how many bytes>": run.sh holds those of the
// sources from before the switch against those of the sources as they stand. With the switch in the sources the lines of
// the second table follow, and a last line says PROOF HOLDS or FAILS.
#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
#include "HAL/IConsoleManager.h"
#include "Campaign/BigWorks.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"
#include "towns_wire.h"
#include "towns_has.inc"
#if defined(HAS_QUAYS)
#include "Campaign/MapQuays.h" // (the quay's sums, the game's own: tc.Map.TrueQuays)
#endif

#include <cstdarg>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>
#if defined(__x86_64__)
#include <x86intrin.h>
static inline unsigned long long Ticks() { return __rdtsc(); }
#else
static inline unsigned long long Ticks() { return 0; }
#endif

#define THEATER_SPEED_SCOPE(Name)
template <> struct TKeyLess<FIntPoint> { struct T { bool operator()(const FIntPoint& A, const FIntPoint& B) const { return A.X != B.X ? A.X < B.X : A.Y < B.Y; } }; };

// ---- what the game's switches answer here
bool GTownSquares = true, GBigWorks = true, GGrand = true, GGrandFar = true;
namespace TheaterSpeed { bool TownSquares() { return GTownSquares; } }

// ---- the log: written out as the game writes it, and the building's own line kept for the count of squares laid
std::string GBuiltLine;
bool GLogShown = false;
void Logged(const char* Format, ...)
{
	char Line[2048];
	va_list More;
	va_start(More, Format);
	vsnprintf(Line, sizeof(Line), Format, More);
	va_end(More);
	if (strncmp(Line, "Towns built in", 14) == 0) { GBuiltLine = Line; }
	if (GLogShown) { fprintf(stderr, "    %s\n", Line); }
}
#undef UE_LOG
#define UE_LOG(Category, Level, Format, ...) Logged(Format, ##__VA_ARGS__)

// ---- the engine as far as the building knows it
struct FProcMeshTangent {};
struct UMaterialInterface { int Serial = 1; };
struct UMaterialInstanceDynamic : UMaterialInterface {};
template <class T> struct TObjectPtr
{
	T* P = nullptr;
	TObjectPtr() {}
	TObjectPtr(T* In) : P(In) {}
	T* Get() const { return P; }
	operator T*() const { return P; }
	T* operator->() const { return P; }
};
/** A pointer that knows when the thing it pointed at is gone, though another stands at the same address: as the engine's does, by a serial number. */
template <class T> struct TWeakObjectPtr
{
	T* P = nullptr;
	int Serial = 0;
	TWeakObjectPtr() {}
	TWeakObjectPtr(T* In) : P(In), Serial(In ? In->Serial : 0) {}
	T* Get() const { return P && P->Serial == Serial ? P : nullptr; }
};
enum class ECollisionEnabled { NoCollision };
struct FMeshSection
{
	TArray<FVector> Points, Normals;
	TArray<int32> Faces;
	TArray<FVector2D> Places;
	TArray<FColor> Inks;
	const UMaterialInterface* Wears = nullptr;
	int WearsSerial = 0;
};
struct UProceduralMeshComponent
{
	std::vector<FMeshSection> Sections;
	int Laid = 0, Cleared = 0;
	bool bShadow = true;
	int32 GetNumSections() const { return static_cast<int32>(Sections.size()); }
	void ClearAllMeshSections() { Sections.clear(); ++Cleared; }
	void CreateMeshSection(int32 K, const TArray<FVector>& Points, const TArray<int32>& Faces, const TArray<FVector>& Normals, const TArray<FVector2D>& Places, const TArray<FColor>& Inks, const TArray<FProcMeshTangent>&, bool)
	{
		if (K >= GetNumSections()) { Sections.resize(K + 1); }
		FMeshSection& To = Sections[K];
		To.Points = Points; To.Faces = Faces; To.Normals = Normals; To.Places = Places; To.Inks = Inks;
		++Laid;
	}
	void SetMaterial(int32 K, UMaterialInterface* Material)
	{
		if (K >= GetNumSections()) { Sections.resize(K + 1); }
		Sections[K].Wears = Material;
		Sections[K].WearsSerial = Material ? Material->Serial : 0;
	}
	void SetupAttachment(void*) {}
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCastShadow(bool bCast) { bShadow = bCast; }
	void RegisterComponent() {}
};
struct UInstancedStaticMeshComponent { int Emptied = 0; void ClearInstances() { ++Emptied; } };
template <class T> T* NewObject(void*) { return new T; }
struct UTheaterStillMesh { static UProceduralMeshComponent* Make(void*, const char*) { return new UProceduralMeshComponent; } };

// ---- a model, as the building knows it: its lists here, its towns raised by the game's own Township on the other side of the wire
long long GGroundAsked = 0, GDryAsked = 0, GTownships = 0, GPillars = 0;
unsigned long long GAskedTicks = 0, GRaisingTicks = 0;
/** One number of one list of one model changed after it is built, to see that the sum sees every list: Kind 0 a town's near model (Town its province), 1 its far model, 2 the model the Call-th coin or derrick of a building goes to. */
struct FNudge { int Kind = -1, Town = -1, Call = -1, List = 0; bool bDone = false; } GNudge;
struct FSideFree { void operator()(void* Model) const { TownSideFree(Model); } };
struct FMiniatureMesh
{
	TArray<FVector> Vertices, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors;
	TArray<FVector2D> Trim;
	TArray<FVector> TrimPlots;
	struct FTrimTree { FVector Foot; double High; };
	TArray<FTrimTree> TrimTrees;
	TArray<FVector>* Windows = nullptr;
	bool bTrim = false, bTrimTrees = false;
#include "towns_site.inc"
	std::unique_ptr<void, FSideFree> Side;
	int32 PanesTaken = 0;
	struct FNudged { int List; int32 At; };
	std::vector<FNudged> Nudged;

	void Take()
	{
		FTownLists L;
		TownSideLists(Side.get(), L);
		auto All = [](auto& List, const void* From, int32 Num) { List.D.resize(Num); if (Num > 0) { memcpy(List.D.data(), From, Num * sizeof(List.D[0])); } };
		All(Vertices, L.Vertices, L.VerticesNum); All(Normals, L.Normals, L.NormalsNum); All(Triangles, L.Triangles, L.TrianglesNum);
		All(Colors, L.Colors, L.ColorsNum); All(Trim, L.Trim, L.TrimNum); All(TrimPlots, L.TrimPlots, L.TrimPlotsNum); All(TrimTrees, L.TrimTrees, L.TrimTreesNum);
		for (; Windows && PanesTaken < L.WindowsNum; ++PanesTaken) { Windows->Add(FVector(L.Windows[PanesTaken * 3], L.Windows[PanesTaken * 3 + 1], L.Windows[PanesTaken * 3 + 2])); }
		for (const FNudged& Each : Nudged) { Nudge(Each); }
	}
	void Nudge(const FNudged& Each)
	{
		switch (Each.List)
		{
		case 0: Vertices[Each.At].Y += 1.0e-9; break;
		case 1: std::swap(Triangles[Each.At], Triangles[Each.At - 1]); break;
		case 2: Normals[Each.At].Z = -Normals[Each.At].Z; break;
		case 3: Trim[Each.At].X += 1.0e-9; break;
		default: Colors[Each.At].A ^= 1; break;
		}
	}
	void NudgeHere()
	{
		const int32 Many[5] = { Vertices.Num(), Triangles.Num(), Normals.Num(), Trim.Num(), Colors.Num() };
		if (Many[GNudge.List] < 2) { return; } // (said by the one who asked: bDone stays false)
		// (two corners of one face changed about: found from the end, since the last face may name one point twice)
		int32 At = Many[GNudge.List] - 1;
		while (GNudge.List == 1 && At > 0 && Triangles[At] == Triangles[At - 1]) { --At; }
		if (At < 1) { return; }
		Nudged.push_back({ GNudge.List, At });
		Nudge(Nudged.back());
		GNudge.bDone = true;
	}
	void Township(const FTownSite& Site, TArray<FVector>* OutChimneys = nullptr, TArray<FVector2D>* OutQuarters = nullptr, FVector* OutBeacon = nullptr, FVector* OutLandmarkTop = nullptr, TArray<FVector2D>* OutAvenues = nullptr)
	{
		if (!Side) { Side.reset(TownSideNew()); }
		++GTownships;
		FTownWire W;
		W.CentreX = Site.Centre.X; W.CentreY = Site.Centre.Y; W.Radius = Site.Radius; W.Unit = Site.Unit; W.MapUnit = Site.MapUnit;
		W.Tier = Site.Tier; W.Factories = Site.Factories; W.Ruined = Site.Ruined; W.Seed = Site.Seed; W.Look = Site.Look; W.Landmark = Site.Landmark;
		W.bQuay = Site.bQuay; W.QuayX = Site.Quay.X; W.QuayY = Site.Quay.Y; W.SeaBearing = Site.SeaBearing;
		W.Berths = 3; W.bQuayLow = false; W.QuayBack = 0.0; W.Sea = nullptr;
#if defined(HAS_QUAYS)
		W.Berths = Site.Berths; W.bQuayLow = Site.bQuayLow; W.QuayBack = Site.QuayBack;
		if (Site.Sea)
		{
			W.Sea = [](void* Asked, double X, double Y)
			{
				const unsigned long long Began = Ticks();
				const bool bSea = static_cast<const FTownSite*>(Asked)->Sea(X, Y);
				++GDryAsked;
				GAskedTicks += Ticks() - Began;
				return bSea;
			};
		}
#endif
		W.bPlots = Site.bPlots; W.PlotsNear = Site.PlotsNear; W.PlotsTurn = Site.PlotsTurn; W.bPacked = Site.bPacked;
		W.Arms = Site.Arms.GetData(); W.ArmsNum = Site.Arms.Num();
		W.bFar = Site.bFar; W.bGrand = Site.bGrand; W.bGrandFar = Site.bGrandFar;
		W.Asked = const_cast<FTownSite*>(&Site);
		W.Ground = [](void* Asked, double X, double Y, double Lift, double* Out)
		{
			const unsigned long long Began = Ticks();
			const FVector P = static_cast<const FTownSite*>(Asked)->Ground(X, Y, Lift);
			Out[0] = P.X; Out[1] = P.Y; Out[2] = P.Z;
			++GGroundAsked;
			GAskedTicks += Ticks() - Began;
		};
		W.Dry = [](void* Asked, double X, double Y)
		{
			const unsigned long long Began = Ticks();
			const bool bDry = static_cast<const FTownSite*>(Asked)->Dry(X, Y);
			++GDryAsked;
			GAskedTicks += Ticks() - Began;
			return bDry;
		};
		FTownGiven G;
		const unsigned long long RaisingBegan = Ticks();
		TownSideTownship(Side.get(), bTrim, bTrimTrees, Windows != nullptr, W, (OutChimneys ? 1 : 0) | (OutQuarters ? 2 : 0) | (OutBeacon ? 4 : 0) | (OutLandmarkTop ? 8 : 0) | (OutAvenues ? 16 : 0), G);
		GRaisingTicks += Ticks() - RaisingBegan;
		for (int32 K = 0; OutChimneys && K < G.ChimneysNum; ++K) { OutChimneys->Add(FVector(G.Chimneys[K * 3], G.Chimneys[K * 3 + 1], G.Chimneys[K * 3 + 2])); }
		for (int32 K = 0; OutQuarters && K < G.QuartersNum; ++K) { OutQuarters->Add(FVector2D(G.Quarters[K * 2], G.Quarters[K * 2 + 1])); }
		for (int32 K = 0; OutAvenues && K < G.AvenuesNum; ++K) { OutAvenues->Add(FVector2D(G.Avenues[K * 2], G.Avenues[K * 2 + 1])); }
		if (OutBeacon) { *OutBeacon = FVector(G.Beacon[0], G.Beacon[1], G.Beacon[2]); }
		if (OutLandmarkTop) { *OutLandmarkTop = FVector(G.LandmarkTop[0], G.LandmarkTop[1], G.LandmarkTop[2]); }
		Take();
		if (GNudge.Kind == (Site.bFar ? 1 : 0) && GNudge.Town == Site.Seed) { NudgeHere(); }
	}
	void Pillar(const FVector& Base, double FootRadius, double TopRadius, double Height, const FLinearColor& Colour, int32 Sides = 12)
	{
		if (!Side) { Side.reset(TownSideNew()); }
		TownSidePillar(Side.get(), bTrim, &Base.X, FootRadius, TopRadius, Height, &Colour.R, Sides);
		Take();
		if (GNudge.Kind == 2 && GNudge.Call == GPillars) { NudgeHere(); }
		++GPillars;
	}
	void Box(const FVector& Centre, const FVector& Size, const FLinearColor& Colour)
	{
		if (!Side) { Side.reset(TownSideNew()); }
		TownSideBox(Side.get(), bTrim, &Centre.X, &Size.X, &Colour.R);
		Take();
	}
};
#if defined(HAS_TOWNS)
#include "Campaign/TownSums.h"
#endif

struct ACampaignMapActor
{
	float UnitScale = 10.0f, VerticalScale = 1.0f;
	FCampaignMapData Data;
	FCampaignTerrain Terrain, WorldTerrain;
	struct FFineSheet { FBox2D Box = FBox2D(ForceInit); FCampaignTerrain Shape; bool bStanding = false; };
	std::map<int32, TSharedPtr<FFineSheet>> Sheets;
	struct FPairs { std::map<int32, TSharedPtr<FFineSheet>>* Of; struct FAt { std::map<int32, TSharedPtr<FFineSheet>>::iterator I; bool operator!=(const FAt& O) const { return I != O.I; } void operator++() { ++I; } TPair<int32, TSharedPtr<FFineSheet>> operator*() const { return { I->first, I->second }; } }; FAt begin() const { return { Of->begin() }; } FAt end() const { return { Of->end() }; } } FineSheets{ &Sheets };
#include "towns_members.inc"
	mutable TArray<float> TownSpreads;
	mutable TArray<bool> TownPacked, TownHumbled;
	mutable TMap<int32, TArray<FVector>> TownClear;
	mutable TMap<int32, TArray<FTownKeepOff>> TownKeepOff;
	TMap<int32, int32> WreckedIn;
	TMap<int32, FBigWorksYard> BigWorksYards;
	uint32 TownsBuiltForWorks = 0;
	bool bTownPlots = false, bTrueWoods = true, bLamplightNow = false, bPortRoadsStale = false, bStreetLinesStale = false, bLightsTwinStale = false, bVictorsStale = false;
	float NightNow = 0.0f, ShownNight = 0.0f;
	int32 TownsFarShown = 0, TownsCut = -1, TownsGrand = -1, TownShadowsCast = 1;
	int NightsSet = 0, FlagsShown = 0;
	TObjectPtr<UInstancedStaticMeshComponent> TownMarkers = new UInstancedStaticMeshComponent, CapitalMarkers = new UInstancedStaticMeshComponent;
	TObjectPtr<UProceduralMeshComponent> TownMesh, TownFarMesh, LightsMesh, LightsTwin = new UProceduralMeshComponent;
	TArray<TObjectPtr<UProceduralMeshComponent>> TownSquares, TownFarSquares;
	TObjectPtr<UMaterialInstanceDynamic> SceneryMaterial = new UMaterialInstanceDynamic, TownMaterial = new UMaterialInstanceDynamic;
	TObjectPtr<UMaterialInterface> HighlightMaterial = new UMaterialInterface;
#if defined(HAS_TOWNS)
	TArray<uint64> TownSquareSums, TownFarSquareSums;
	TWeakObjectPtr<UMaterialInstanceDynamic> TownSumsTrim, TownSumsPlain;
#endif
	void* Root = nullptr;
	TArray<FVector> TownChimneys, TownWindows, LightPoints, VillagePoints, GlowPoints;
	TArray<int32> TownChimneyRegion, PaneRegion, VillageRegion, GlowRegion;
	TArray<FColor> LightColours, VillageColours, GlowColours;
	TArray<uint8> GlowKind;
	TMap<int32, TArray<FVector2D>> TownQuarters, TownAvenues;
	TMap<int32, FVector> TownBeacons, TownLandmarks;
	TMap<int32, FVector2D> TownQuays;
	TArray<FTownGround> TownGrounds;

#if defined(HAS_QUAYS)
	// (tc.Map.TrueQuays and tc.Map.TrueSeats, both 1 as they come: the quay seated by the game's own SeatQuay, cut with
	// what it asks of the chart; and no floor of a town out over the water)
	mutable TArray<FBox2D> LandBoxes;
	TMap<int32, FSeatedQuay> SeatedQuays;
	static bool TrueQuaysWanted() { return true; }
	static bool TrueSeatsWanted() { return true; }
	void BoxLands() const;
	bool ChartSeaAt(const FVector2D& At) const;
	bool SeatQuay(int32 RegionId, double Reach, double Size, bool bWas, FVector2D& Quay, double& Bearing, int32& Ships);
#endif
	static bool BigWorksWanted() { return GBigWorks; }
	static bool GrandCitiesWanted() { return GGrand; }
	static bool GrandCitiesFarWanted() { return GGrandFar; }
	void KeepTownGrounds(TArray<FTownGround>&& Now) { TownGrounds = MoveTemp(Now); }
	void ShowVictorFlags() { ++FlagsShown; bVictorsStale = false; }
	void SetNight(float, bool) { ++NightsSet; }
	FVector MapToWorld(double X, double Y, double Height = 0.0) const;
	FVector2D WorldToMap(const FVector& World) const;
	double WrapX(double X) const;
	float GroundAt(double X, double Y) const;
	float GroundBeyond(double X, double Y, const FFineSheet* Fine) const;
	const FFineSheet* FineSheetAt(double X, double Y) const;
	FVector SurfacePoint(double X, double Y, double Lift = 0.0) const;
	double TownSpread(int32 RegionId) const;
	double TownRadius(int32 RegionId) const;
	bool IsTownPacked(int32 RegionId) const;
	void SetTownPlots(bool bPlots);
	bool CivicInside(int32 RegionId) const;
	double CivicNear(int32 RegionId) const;
	double CivicTurn(int32 RegionId) const;
	double OffBigWorks(int32 RegionId, const FVector2D& Spot) const;
	bool BigWorksInTown(int32 RegionId) const;
	uint32 BigWorksTownStamp() const;
	void FillTownSite(const FCampaignRegion& Region, FMiniatureMesh::FTownSite& Site);
	void BuildTowns();
};

#include "towns_functions.inc"

namespace
{
	struct FBytes
	{
		std::vector<unsigned char> Of;
		void Put(const void* At, size_t Many) { const unsigned char* B = static_cast<const unsigned char*>(At); Of.insert(Of.end(), B, B + Many); }
		void Number(double N) { Put(&N, sizeof(N)); }
		template <class T> void List(const TArray<T>& Each) { Number(Each.Num()); if (Each.Num() > 0) { Put(Each.GetData(), Each.Num() * sizeof(T)); } }
	};

	/** What a mesh holds: its parts, each its lists and which of the table's materials it wears (0 none, 1 the towns' painted one, 2 the plain one, 3 the lights', 4 one that is no more). */
	void Mesh(FBytes& Out, const ACampaignMapActor& Map, const UProceduralMeshComponent* Each)
	{
		Out.Number(Each ? Each->GetNumSections() : -1);
		for (int32 K = 0; Each && K < Each->GetNumSections(); ++K)
		{
			const FMeshSection& Part = Each->Sections[K];
			Out.List(Part.Points); Out.List(Part.Faces); Out.List(Part.Normals); Out.List(Part.Places); Out.List(Part.Inks);
			const bool bLives = Part.Wears && Part.Wears->Serial == Part.WearsSerial;
			Out.Number(!Part.Wears ? 0 : !bLives ? 4 : Part.Wears == Map.TownMaterial.Get() ? 1 : Part.Wears == Map.SceneryMaterial.Get() ? 2 : Part.Wears == Map.HighlightMaterial.Get() ? 3 : 4);
		}
		Out.Number(Each ? Each->bShadow : -1);
	}

	unsigned long long Sum(const std::vector<unsigned char>& Bytes)
	{
		unsigned long long S = 1469598103934665603ULL;
		for (const unsigned char B : Bytes) { S = (S ^ B) * 1099511628211ULL; }
		return S;
	}

	/** The sum of what each square's two meshes hold, near then far, square by square. */
	std::vector<unsigned long long> Squares(const ACampaignMapActor& Map)
	{
		std::vector<unsigned long long> Out;
		for (int32 K = 0; K < FMath::Max(Map.TownSquares.Num(), Map.TownFarSquares.Num()); ++K)
		{
			for (const TArray<TObjectPtr<UProceduralMeshComponent>>* Pool : { &Map.TownSquares, &Map.TownFarSquares })
			{
				FBytes One;
				Mesh(One, Map, Pool->IsValidIndex(K) ? (*Pool)[K].Get() : nullptr);
				Out.push_back(Sum(One.Of));
			}
		}
		return Out;
	}

	/** Everything a building leaves, one after another. */
	std::vector<unsigned char> Left(const ACampaignMapActor& Map)
	{
		FBytes Out;
		Mesh(Out, Map, Map.TownMesh.Get());
		Mesh(Out, Map, Map.TownFarMesh.Get());
		Mesh(Out, Map, Map.LightsMesh.Get());
		Mesh(Out, Map, Map.LightsTwin.Get());
		Out.Number(Map.TownSquares.Num());
		Out.Number(Map.TownFarSquares.Num());
		for (const TObjectPtr<UProceduralMeshComponent>& Each : Map.TownSquares) { Mesh(Out, Map, Each.Get()); }
		for (const TObjectPtr<UProceduralMeshComponent>& Each : Map.TownFarSquares) { Mesh(Out, Map, Each.Get()); }
		Out.List(Map.TownChimneys); Out.List(Map.TownChimneyRegion); Out.List(Map.TownWindows); Out.List(Map.PaneRegion);
		Out.List(Map.LightPoints); Out.List(Map.LightColours); Out.List(Map.VillagePoints); Out.List(Map.VillageColours); Out.List(Map.VillageRegion);
		Out.List(Map.GlowPoints); Out.List(Map.GlowColours); Out.List(Map.GlowRegion); Out.List(Map.GlowKind);
		for (int32 Id = 0; Id < Map.Data.Regions.Num(); ++Id)
		{
			if (const TArray<FVector2D>* Each = Map.TownQuarters.Find(Id)) { Out.Number(Id); Out.List(*Each); }
			if (const TArray<FVector2D>* Each = Map.TownAvenues.Find(Id)) { Out.Number(Id); Out.List(*Each); }
			if (const FVector* Each = Map.TownBeacons.Find(Id)) { Out.Number(Id); Out.Put(Each, sizeof(*Each)); }
			if (const FVector* Each = Map.TownLandmarks.Find(Id)) { Out.Number(Id); Out.Put(Each, sizeof(*Each)); }
			if (const FVector2D* Each = Map.TownQuays.Find(Id)) { Out.Number(Id); Out.Put(Each, sizeof(*Each)); }
		}
		Out.Number(Map.TownQuarters.Num()); Out.Number(Map.TownAvenues.Num()); Out.Number(Map.TownBeacons.Num()); Out.Number(Map.TownLandmarks.Num()); Out.Number(Map.TownQuays.Num());
		Out.Number(Map.TownGrounds.Num());
		for (const ACampaignMapActor::FTownGround& Each : Map.TownGrounds) { Out.Number(Each.Region); Out.List(Each.Plots); Out.List(Each.Trees); }
		Out.Number(Map.TownsBuiltForWorks); Out.Number(Map.TownsCut); Out.Number(Map.TownsGrand); Out.Number(Map.TownsFarShown); Out.Number(Map.ShownNight);
		Out.Number(Map.bPortRoadsStale); Out.Number(Map.bStreetLinesStale); Out.Number(Map.bLightsTwinStale); Out.Number(Map.bVictorsStale);
		Out.Number(Map.FlagsShown); Out.Number(Map.NightsSet); Out.Number(Map.TownMarkers->Emptied); Out.Number(Map.CapitalMarkers->Emptied); Out.Number(Map.LightsTwin->Cleared);
		return Out.Of;
	}

	bool Load(ACampaignMapActor& Map)
	{
		FString Error;
		if (!Map.Data.Load(Error)) { fprintf(stderr, "The map did not load: %s\n", *Error); return false; }
		Map.Terrain.Build(Map.Data);
		if (Map.Data.bWorld) { Map.WorldTerrain.BuildOver(Map.Data, Map.Data.WorldMinX, Map.Data.WorldMinY, Map.Data.WorldWidth, Map.Data.WorldHeight, 6.0, true); }
		return true;
	}
}

int main(int argc, char** argv)
{
	if (argc < 2) { fprintf(stderr, "towns_proof <TheaterCommand folder> [-TheaterWorld] [-Quick] [-Log]\n"); return 2; }
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	bool bQuick = false;
	for (int K = 2; K < argc; ++K) { const std::string Word = argv[K]; if (Word == "-Quick") { bQuick = true; } else if (Word == "-Log") { GLogShown = true; } else { GCommandLine += Word + " "; } }
	// (two tables of the same map: Plain builds as the game always has, Kept with the switch on)
	static ACampaignMapActor Plain, Kept;
	if (!Load(Plain)) { return 1; }
	int Faults = 0, Held = 0;
	unsigned long long TicksASecond = 0;
	{
		const double Began = FPlatformTime::Seconds();
		const unsigned long long From = Ticks();
		while (FPlatformTime::Seconds() - Began < 0.05) {}
		TicksASecond = static_cast<unsigned long long>((Ticks() - From) / (FPlatformTime::Seconds() - Began));
	}
	auto Fault = [&Faults](const std::string& What) { ++Faults; printf("FAULT: %s\n", What.c_str()); };
	/** One building of one table, by the game's own call: a plain rebuilding, or the plots' switch turned. */
	auto Build = [&](ACampaignMapActor& Map, int32 Switch, int Plots)
	{
#if defined(HAS_TOWNS)
		CVarTownsChanged.V = Switch;
#endif
		GPillars = 0;
		GBuiltLine.clear();
		if (Plots >= 0) { Map.SetTownPlots(Plots != 0); } else { Map.BuildTowns(); }
	};
	auto Say = [&](const std::string& What, const ACampaignMapActor& Map)
	{
		const std::vector<unsigned char> Bytes = Left(Map);
		printf("%s %016llx %zu bytes\n", What.c_str(), Sum(Bytes), Bytes.size());
		fflush(stdout);
		return Bytes;
	};
#if defined(HAS_TOWNS)
	if (!Load(Kept)) { return 1; }
	int LaidOf = 0;
	auto LaidNow = [&]() { int Laid = -1; const size_t At = GBuiltLine.find(" of "); if (At != std::string::npos) { const size_t From = GBuiltLine.rfind(' ', At - 1); Laid = atoi(GBuiltLine.c_str() + From + 1); LaidOf = atoi(GBuiltLine.c_str() + At + 4); } return Laid; };
#endif
	/** The same change made to both tables, both built, and what they leave held against each other. Wanted: -1 exactly the squares that changed are laid again, -2 every square, else so many. */
	auto Step = [&](const std::string& What, int Wanted, int Plots, const std::function<void(ACampaignMapActor&)>& Change)
	{
		GAskedTicks = GRaisingTicks = 0; GGroundAsked = GDryAsked = GTownships = 0;
		Change(Plain);
		const double Began = FPlatformTime::Seconds();
		Build(Plain, 0, Plots);
		const double Took = FPlatformTime::Seconds() - Began;
		const std::string PlainLine = GBuiltLine;
		const std::vector<unsigned char> Was = Say(What + " plain", Plain);
		fprintf(stderr, "%s: plain %.0f ms (%lld towns raised in %.0f ms; in that the ground asked %lld times and the dry land %lld, %.0f ms)\n", What.c_str(), Took * 1000.0, GTownships, TicksASecond ? GRaisingTicks * 1000.0 / TicksASecond : 0.0, GGroundAsked, GDryAsked, TicksASecond ? GAskedTicks * 1000.0 / TicksASecond : 0.0);
		if (GLogShown) { fprintf(stderr, "    %s\n", PlainLine.c_str()); }
#if defined(HAS_TOWNS)
		Change(Kept);
		const std::vector<unsigned long long> Stood = Squares(Kept);
		const double KeptBegan = FPlatformTime::Seconds();
		Build(Kept, 1, Plots);
		const double KeptTook = FPlatformTime::Seconds() - KeptBegan;
		const int Laid = LaidNow();
		const std::vector<unsigned char> Is = Say(What + " kept", Kept);
		++Held;
		if (Was != Is)
		{
			size_t At = 0;
			while (At < Was.size() && At < Is.size() && Was[At] == Is[At]) { ++At; }
			Fault(What + ": ANOTHER TABLE with the switch on, from byte " + std::to_string(At) + " of " + std::to_string(Was.size()) + " and " + std::to_string(Is.size()));
		}
		// (the squares that had to be laid: those that do not hold what the plain table's now hold)
		const std::vector<unsigned long long> Should = Squares(Plain);
		int Changed = 0;
		for (size_t K = 0; K < Should.size() && static_cast<int>(K) < LaidOf; ++K) { Changed += K >= Stood.size() || Stood[K] != Should[K] ? 1 : 0; }
		const int Want = Wanted == -1 ? Changed : Wanted == -2 ? LaidOf : Wanted;
		if (Laid != Want) { Fault(What + ": " + std::to_string(Laid) + " meshes laid again, not " + std::to_string(Want) + " (" + std::to_string(Changed) + " of " + std::to_string(LaidOf) + " had changed)"); }
		fprintf(stderr, "%s: kept %.0f ms, %d of %d meshes laid again (%d had changed)\n", What.c_str(), KeptTook * 1000.0, Laid, LaidOf, Changed);
		if (GLogShown) { fprintf(stderr, "    %s\n", GBuiltLine.c_str()); }
#endif
	};
	auto Nothing = [](ACampaignMapActor&) {};
	const FCampaignMapData& Data = Plain.Data;

	// ---- a sitting as the game plays it: the launch, the first war's plots, the great works' yards, wrecks, and back
	Step("launch", -2, -1, Nothing);
	Step("again", 0, -1, Nothing);
	Step("plots", -1, 1, Nothing);
	// (a yard for every town with factories: most stand clear of their town, every fourth among its roofs, every seventh finds no ground)
	std::vector<int32> Works;
	for (const FCampaignRegion& Region : Data.Regions) { if (Region.Factories > 0) { Works.push_back(Region.Id); } }
	auto Seat = [&](ACampaignMapActor& Map)
	{
		int32 Nth = 0;
		for (const int32 Id : Works)
		{
			ACampaignMapActor::FBigWorksYard Yard;
			const double Out = Nth % 4 == 1 ? Map.TownRadius(Id) * 0.55 : Map.TownRadius(Id) + 6.0;
			Yard.Middle = Data.Regions[Id].Center + FVector2D(Out * 0.8, -Out * 0.6);
			Yard.HalfWide = 2.6; Yard.HalfDeep = 1.4;
			Yard.bStands = Nth % 7 != 3;
			Map.BigWorksYards.Add(Id, Yard);
			++Nth;
		}
	};
	// (as TendBigWorks does: the towns are built again only where the stamp of the works says so)
	auto Tend = [&](const std::string& What, const std::function<void(ACampaignMapActor&)>& Change)
	{
		ACampaignMapActor Try;
		const uint32 Had = Plain.BigWorksTownStamp();
		Change(Plain);
		const bool bAgain = Plain.BigWorksTownStamp() != Plain.TownsBuiltForWorks;
		(void)Had;
		// (the change is made once to Plain here and once to Kept in the step; so the step's own change is to Kept only)
		bool bFirst = true;
		if (bAgain) { Step(What, -1, -1, [&](ACampaignMapActor& Map) { if (!bFirst || &Map != &Plain) { Change(Map); } bFirst = false; }); }
		else
		{
			fprintf(stderr, "%s: the stamp of the works is the same, no building\n", What.c_str());
#if defined(HAS_TOWNS)
			Change(Kept);
#endif
		}
	};
	if (GBigWorks) { Tend("yards", Seat); }
	Step("wrecks", -1, -1, [&](ACampaignMapActor& Map) { for (size_t K = 0; K < Works.size(); K += 5) { Map.WreckedIn.Add(Works[K], 1 + static_cast<int32>(K % 2)); } });
	if (GBigWorks && Works.size() > 1)
	{
		// (a yard among its town's roofs: of those, the one in the largest town)
		int32 Among = Works[1];
		for (size_t K = 1; K < Works.size(); K += 4) { if (Plain.TownRadius(Works[K]) > Plain.TownRadius(Among)) { Among = Works[K]; } }
		Tend("a yard moved", [&](ACampaignMapActor& Map) { Map.BigWorksYards.Find(Among)->Middle.Y += 2.5; });
		Tend("and back", [&](ACampaignMapActor& Map) { Map.BigWorksYards.Find(Among)->Middle.Y -= 2.5; });
		Tend("a yard outside its town moved", [&](ACampaignMapActor& Map) { Map.BigWorksYards.Find(Works[0])->Middle.X += 0.75; });
	}
	Step("one works mended", -1, -1, [&](ACampaignMapActor& Map) { Map.WreckedIn.Add(Works[0], 0); });
	Step("plots closed", -1, 0, Nothing);
	Step("plots again", -1, 1, Nothing);
	if (Data.bWorld && Data.FirstBeyond != INDEX_NONE)
	{
		// (fine sheets standing over four ports beyond Europe: the ground there is read from them, and their towns stand on it)
		Step("sheets standing", -1, -1, [&](ACampaignMapActor& Map)
		{
			int32 Key = 0;
			for (int32 Id = Data.FirstBeyond; Id < Data.Regions.Num() && Key < 4; Id += 37)
			{
				const FVector2D Middle = Data.Regions[Id].Center;
				TSharedPtr<ACampaignMapActor::FFineSheet> Sheet = MakeShared<ACampaignMapActor::FFineSheet>();
				Sheet->Box = FBox2D(Middle - FVector2D(100.0, 100.0), Middle + FVector2D(100.0, 100.0));
				Sheet->Shape.BuildOver(Map.Data, Middle.X - 112.0, Middle.Y - 112.0, 224.0, 224.0, 1.5, true);
				Sheet->bStanding = true;
				Map.Sheets[Key++] = Sheet;
			}
		});
		Step("sheets gone", -1, -1, [&](ACampaignMapActor& Map) { Map.Sheets.clear(); });
	}
	Step("the grander cities off", -1, -1, [&](ACampaignMapActor&) { GGrand = false; });
	Step("and on", -1, -1, [&](ACampaignMapActor&) { GGrand = true; });
	Step("the true woods off", -1, -1, [&](ACampaignMapActor& Map) { Map.bTrueWoods = false; });
	Step("and on again", -1, -1, [&](ACampaignMapActor& Map) { Map.bTrueWoods = true; });
	// (a town that is no town any more: every square first met after it has another place in the list of meshes)
	{
		int32 First = INDEX_NONE;
		for (const FCampaignRegion& Region : Data.Regions) { if (First == INDEX_NONE && Region.bPort && !Region.bCapital && Region.VictoryPoints == 0 && Region.Factories == 0 && !Region.bOil && Region.Terrain != TEXT("urban")) { First = Region.Id; } }
		if (First != INDEX_NONE)
		{
			Step("a town gone", -1, -1, [&](ACampaignMapActor& Map) { Map.Data.Regions[First].bPort = false; });
			Step("and there again", -1, -1, [&](ACampaignMapActor& Map) { Map.Data.Regions[First].bPort = true; });
		}
	}
	// (the far half of the list with no towns at all: the squares only they stood in are emptied, so there are fewer meshes
	// to lay; and there again: a mesh that was emptied in between is laid, whatever it last held)
	{
		const int32 From = Data.Regions.Num() / 2;
		const std::vector<FCampaignRegion> Were(Data.Regions.GetData() + From, Data.Regions.GetData() + Data.Regions.Num());
		auto Standing = [&]() { int Many = 0; for (int32 K = 0; K < Plain.TownSquares.Num(); ++K) { Many += Plain.TownSquares[K] && Plain.TownSquares[K]->GetNumSections() > 0 ? 1 : 0; } return Many; };
		const int Stood = Standing();
		Step("the far half of the towns gone", -1, -1, [&](ACampaignMapActor& Map)
		{
			for (int32 Id = From; Id < Map.Data.Regions.Num(); ++Id)
			{
				FCampaignRegion& Region = Map.Data.Regions[Id];
				Region.bCapital = Region.bOil = Region.bPort = false;
				Region.VictoryPoints = Region.Factories = 0;
				if (Region.Terrain == TEXT("urban")) { Region.Terrain = TEXT("plains"); }
			}
		});
		if (Standing() >= Stood) { Fault("the far half of the towns gone: no square was emptied (" + std::to_string(Standing()) + " stand, as before)"); }
		fprintf(stderr, "    (%d squares of %d stand)\n", Standing(), Stood);
		Step("and the far half there again", -1, -1, [&](ACampaignMapActor& Map) { for (int32 Id = From; Id < Map.Data.Regions.Num(); ++Id) { Map.Data.Regions[Id] = Were[Id - From]; } });
	}
	// ---- what no sum may outlive
	Step("another painted material", -2, -1, [&](ACampaignMapActor& Map) { Map.TownMaterial = new UMaterialInstanceDynamic; });
	Step("the same again", 0, -1, Nothing);
	Step("the painted material gone and another in its very place", -2, -1, [&](ACampaignMapActor& Map) { ++Map.TownMaterial->Serial; });
	Step("another plain material in its very place", -2, -1, [&](ACampaignMapActor& Map) { ++Map.SceneryMaterial->Serial; });
	Step("plain paint", -2, -1, [&](ACampaignMapActor& Map) { Map.TownMaterial = nullptr; });
	Step("plain paint again", 0, -1, Nothing);
	Step("painted again", -2, -1, [&](ACampaignMapActor& Map) { Map.TownMaterial = new UMaterialInstanceDynamic; });
	// (the painted material collected and none in its place: what was kept of it reads as nothing, and so does the map's own)
	Step("the painted material collected and none in its place", -2, -1, [&](ACampaignMapActor& Map) { ++Map.TownMaterial->Serial; Map.TownMaterial = nullptr; });
	Step("painted once more", -2, -1, [&](ACampaignMapActor& Map) { Map.TownMaterial = new UMaterialInstanceDynamic; });
	// (the switch off for one building, in which the squares come out otherwise, and on again with them as they were before
	// it: every mesh holds that building's towns, and nothing of before the gap is believed)
	Plain.bTrueWoods = false;
	Build(Plain, 0, -1);
	Plain.bTrueWoods = true;
#if defined(HAS_TOWNS)
	Kept.bTrueWoods = false;
	Build(Kept, 0, -1);
	if (LaidNow() != LaidOf) { Fault("switched off, not every mesh was laid"); }
	Kept.bTrueWoods = true;
#endif
	Step("after a building with the switch off", -2, -1, Nothing);
	Step("in one piece", -2, -1, [&](ACampaignMapActor&) { GTownSquares = false; });
	Step("in squares again", -2, -1, [&](ACampaignMapActor&) { GTownSquares = true; });
	Step("the same once more", 0, -1, Nothing);
#if defined(HAS_TOWNS)
	// ---- every list a mesh is laid from is in the sum: one number of one list changed, one mesh laid again; changed back, the one again
	if (!bQuick)
	{
		int32 Town = INDEX_NONE;
		for (const FCampaignRegion& Region : Data.Regions) { if (Town == INDEX_NONE && Region.bCapital) { Town = Region.Id; } }
		static const char* const Lists[5] = { "points", "corners", "facings", "places on the sheet", "paint" };
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			for (int List = 0; List < 5; ++List)
			{
				if (Kind == 2 && List == 3) { continue; } // (coins and derricks have no place on the sheet)
				const std::string What = std::string(Kind == 0 ? "a town's " : Kind == 1 ? "a far town's " : "a coin's ") + Lists[List];
				GNudge = FNudge{ Kind, Town, 3, List, false };
				Step(What + " changed", 1, -1, Nothing);
				if (!GNudge.bDone) { Fault(What + ": there was nothing to change"); }
				GNudge = FNudge();
				Step(What + " changed back", 1, -1, Nothing);
			}
		}
	}
	printf(Faults == 0 ? "PROOF HOLDS: %d buildings with the switch on held against the plain ones\n" : "PROOF FAILS: %d buildings held\n", Held);
#endif
	return Faults == 0 ? 0 : 1;
}
