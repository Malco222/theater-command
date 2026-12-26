// The proof for tc.Speed.LandOnce and tc.Speed.LandQuick (Campaign/CampaignMapActor.cpp and CampaignBridges.cpp), 25 December
// 2026: the game's own laying of the map's rivers, bridges and railways, cut out of its sources (cut.py) and built against
// hand-written stand-ins for Unreal, lays the land the rules give on the table's own ground, and everything it leaves behind is
// written out: every point, ink and face of the rivers, their damp ground, the rails and the sleepers, and every course, breadth,
// cross-section, bridge and bent track kept for others. run.sh builds it twice, against the sources from before the
// switches and against the sources as they stand, and holds the sums of the bytes against each other.
//
//   land_proof <TheaterCommand folder> <land.json: what the rules' land() answers> [-TheaterWorld] [-Only=<a case's name>] [-QuickFirst]
//
// A line a laying goes to standard output: "<what> <sum of the bytes> <how many bytes> <ms>". In a build with the switches
// the layings with them on follow, each held against the plain one byte for byte, and a line says PROOF HOLDS or FAILS.
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/IConsoleManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Campaign/CampaignClimate.h"
#include "Campaign/CampaignFilmLook.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignSoftFog.h"
#include "Campaign/CampaignTerrain.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/MapBridges.h"
#include "Campaign/MapRivers.h"
#if __has_include("Campaign/MapRiverMouths.h")
#include "Campaign/MapRiverMouths.h"
#endif
#include "Campaign/SnowLine.h"

#include <cstdio>
#include <string>
#include <vector>

#define THEATER_SPEED_SCOPE(Name)
#define Unbalanced None // (the stand-in's loop deals its pieces out one by one as it is)

// ---- what the land's own switches answer here: Europe's true rivers on or off, the film look's and the fog's own code
bool GTrueRivers = true;
uint64 GFrameCounter = 1;
namespace TrueLand
{
	bool Rivers() { return GTrueRivers; }
	const FNumbers& Numbers() { static const FNumbers Kept; return Kept; }
}
int32 GRiverInks = 1;
namespace TheaterSpeed { bool RiverInks() { return GRiverInks != 0; } }
namespace SoftFog { bool On() { return true; } }

// ---- the engine as far as the laying knows it
struct FProcMeshTangent { FVector TangentX; bool bFlip; FProcMeshTangent(const FVector& X = FVector(0.0, 1.0, 0.0), bool bF = false) : TangentX(X), bFlip(bF) {} };
struct UMaterialInterface {};
struct UMaterialInstanceDynamic : UMaterialInterface
{
	static UMaterialInstanceDynamic* Create(UMaterialInterface*, void*) { static UMaterialInstanceDynamic One; return &One; }
	void SetScalarParameterValue(const char*, float) {}
};
struct FProcMeshVertex { FVector Position; FColor Color; };
struct FProcMeshSection { TArray<FProcMeshVertex> ProcVertexBuffer; TArray<int32> Faces; bool bSeen = true; };
struct AActor {};
enum class ECollisionEnabled { NoCollision };
struct UProceduralMeshComponent
{
	std::vector<FProcMeshSection> Sections;
	AActor* Owner = nullptr;
	int TranslucencySortPriority = 0, Laid = 0;
	int32 GetNumSections() const { return static_cast<int32>(Sections.size()); }
	FProcMeshSection* GetProcMeshSection(int32 K) { return K < GetNumSections() ? &Sections[K] : nullptr; }
	void ClearAllMeshSections() { Sections.clear(); }
	void CreateMeshSection(int32 K, const TArray<FVector>& Points, const TArray<int32>& Faces, const TArray<FVector>&, const TArray<FVector2D>&, const TArray<FColor>& Inks, const TArray<FProcMeshTangent>&, bool)
	{
		if (K >= GetNumSections()) { Sections.resize(K + 1); }
		FProcMeshSection& To = Sections[K];
		To.ProcVertexBuffer.SetNum(Points.Num());
		for (int32 P = 0; P < Points.Num(); ++P) { To.ProcVertexBuffer[P] = FProcMeshVertex{ Points[P], Inks[P] }; }
		To.Faces = Faces;
		++Laid;
	}
	void UpdateMeshSection(int32 K, const TArray<FVector>& Points, const TArray<FVector>&, const TArray<FVector2D>&, const TArray<FColor>& Inks, const TArray<FProcMeshTangent>&)
	{
		for (int32 P = 0; P < Points.Num(); ++P) { Sections[K].ProcVertexBuffer[P] = FProcMeshVertex{ Points[P], Inks[P] }; }
	}
	void SetMaterial(int32, UMaterialInterface*) {}
	void SetMeshSectionVisible(int32 K, bool bSeen) { if (K < GetNumSections()) { Sections[K].bSeen = bSeen; } }
	void SetupAttachment(void*) {}
	void SetCollisionEnabled(ECollisionEnabled) {}
	void SetCastShadow(bool) {}
	void RegisterComponent() {}
	AActor* GetOwner() const { return Owner; }
};
struct UTheaterStillMesh
{
	static UProceduralMeshComponent* Make(AActor* For, const char*) { UProceduralMeshComponent* One = new UProceduralMeshComponent; One->Owner = For; return One; }
	// (tc.Speed.MapRuns, 0 as it comes: the rivers are the plain mesh and go by the engine's own two calls)
	static void ShowSection(UProceduralMeshComponent* Mesh, int32 K, bool bSeen) { Mesh->SetMeshSectionVisible(K, bSeen); }
	static bool PaintAgain(UProceduralMeshComponent*, int32, const TArray<FColor>&) { return false; }
};

#include "land_structs.inc"

struct FCampaignMeshBuffers;
struct ACampaignMapActor : AActor
{
	float UnitScale = 10.0f, VerticalScale = 1.0f;
	FCampaignMapData Data;
	FCampaignTerrain Terrain, WorldTerrain;
	struct FFineSheet { FBox2D Box = FBox2D(ForceInit); FCampaignTerrain Shape; bool bStanding = false; };
	std::map<int32, TSharedPtr<FFineSheet>> Sheets;
	struct FPairs { std::map<int32, TSharedPtr<FFineSheet>>* Of; struct FAt { std::map<int32, TSharedPtr<FFineSheet>>::iterator I; TPair<int32, TSharedPtr<FFineSheet>> Now; bool operator!=(const FAt& O) const { return I != O.I; } void operator++() { ++I; } TPair<int32, TSharedPtr<FFineSheet>> operator*() const { return { I->first, I->second }; } }; FAt begin() const { return { Of->begin(), {} }; } FAt end() const { return { Of->end(), {} }; } } FineSheets{ &Sheets };
	FLandFeatures Land, LandGiven;
	int32 Planted = 0, WorksBuilt = 0;
	bool bLandLaid = false, bWorksShown = false, bRiversBeyondShown = true, bRiversNightFor = false, bRiverInksFor = false;
	bool bRiverInksKept[2] = { false, false };
	float WinterHard = 0.0f, RiversDrawnFor = -1.0f, NightNow = 0.0f;
	TSet<int32> HazeSet, RiversHazedFor;
	TArray<FColor> RiverPlainInks[2];
	TArray<int32> RiverInkRegions[2];
	TArray<TArray<FVector2D>> RiverPaths;
	TArray<double> RiverBroad;
	TArray<TArray<double>> RiverHalf;
	mutable TArray<float> TownSpreads;
	mutable TArray<bool> TownPacked, TownHumbled;
	mutable TMap<int32, TArray<FVector>> TownClear;
	UProceduralMeshComponent Rivers_, Rails_;
	UProceduralMeshComponent *RiverMesh = &Rivers_, *RailMesh = &Rails_, *RiverDampMesh = nullptr;
	UMaterialInterface* SurfaceMaterial = nullptr;
	UMaterialInstanceDynamic *WaterMaterial = nullptr, *RiverShadeInk = nullptr, *RailInk = nullptr, *SleeperInk = nullptr;
	void* Root = nullptr;
#include "land_members.inc"
	mutable TMap<int32, TArray<FTownKeepOff>> TownKeepOff;
	TArray<FRiverCut> RiverCuts;
	TArray<FDrawnBridge> DrawnBridges;

	void SeamLaidAgain(UProceduralMeshComponent*) {}
	void LayOverSeam(UProceduralMeshComponent*) {}
	bool OverSeam() const { return false; }
	void BuildWorks() { ++WorksBuilt; }
	void PlantBanks() { ++Planted; }
	FVector MapToWorld(double X, double Y, double Height = 0.0) const;
	double WrapX(double X) const;
	float GroundAt(double X, double Y) const;
	float GroundBeyond(double X, double Y, const FFineSheet* Fine) const;
	const FFineSheet* FineSheetAt(double X, double Y) const;
	FVector SurfacePointOver(double X, double Y, double Lift) const;
	static float SnowLying(const FVector2D& Place, float Hard, float SouthHard = 0.0f);
	static float RiverFrozen(const FVector2D& At, float Hard);
	static void RiverCutInks(const FRiverCut& Cut, FColor (&Inks)[5]);
	bool TurnRivers();
	bool KeepRivers();
	void BuildWaterways();
	bool RecolourRivers();
	bool RecolourRiversOrOwe();
	void CarryRiversOn();
	static bool RiverMouthsWanted();
	bool ChartSeaAt(const FVector2D& At) const;
	void BoxLands() const;
	mutable TArray<FBox2D> LandBoxes;
	TArray<bool> RiverSinks;
	uint64 InPartsUntil = 0; // (no month's end is laid in parts here: Tools/rest_spread plays those)
	bool bRiverInksOwed = false;
	void BuildRailways();
	double TownSpread(int32 RegionId) const;
	double TownRadius(int32 RegionId) const;
	void SetLand(const FLandFeatures& InLand);
#if defined(HAS_LAND)
	void SeatBridges(bool bNearOnly = false);
#else
	void SeatBridges();
#endif
};
template <class T> T* Cast(AActor* A) { return static_cast<T*>(A); }

#include "land_buffers.inc"
#include "land_functions.inc"

namespace
{
	/** Everything a laying leaves, one after another. */
	std::vector<unsigned char> Left(const ACampaignMapActor& Map)
	{
		std::vector<unsigned char> Out;
		auto Put = [&Out](const void* At, size_t Many) { const unsigned char* B = static_cast<const unsigned char*>(At); Out.insert(Out.end(), B, B + Many); };
		auto Number = [&Put](double N) { Put(&N, sizeof(N)); };
		auto Place = [&Number](const FVector2D& P) { Number(P.X); Number(P.Y); };
		auto Ink = [&Put](const FColor& C) { const unsigned char B[4] = { C.R, C.G, C.B, C.A }; Put(B, 4); };
		auto Light = [&Number](const FLinearColor& C) { Number(C.R); Number(C.G); Number(C.B); Number(C.A); };
		for (const UProceduralMeshComponent* Mesh : { Map.RiverMesh, Map.RiverDampMesh, Map.RailMesh })
		{
			Number(Mesh ? Mesh->GetNumSections() : -1);
			for (int32 K = 0; Mesh && K < Mesh->GetNumSections(); ++K)
			{
				const FProcMeshSection& Section = Mesh->Sections[K];
				Number(Section.ProcVertexBuffer.Num());
				for (int32 P = 0; P < Section.ProcVertexBuffer.Num(); ++P) { const FProcMeshVertex& V = Section.ProcVertexBuffer[P]; Number(V.Position.X); Number(V.Position.Y); Number(V.Position.Z); Ink(V.Color); }
				Number(Section.Faces.Num());
				Put(Section.Faces.GetData(), sizeof(int32) * Section.Faces.Num());
				Number(Section.bSeen);
			}
		}
		Number(Map.RiverPaths.Num());
		for (int32 K = 0; K < Map.RiverPaths.Num(); ++K)
		{
			Number(Map.RiverBroad[K]);
			for (const FVector2D& P : Map.RiverPaths[K]) { Place(P); }
			for (const double H : Map.RiverHalf[K]) { Number(H); }
		}
		Number(Map.RiverHalf.Num());
		Number(Map.RiverCuts.Num());
		for (const ACampaignMapActor::FRiverCut& Cut : Map.RiverCuts)
		{
			Place(Cut.At); Light(Cut.Midstream); Light(Cut.Bank); Light(Cut.EdgeLeft); Light(Cut.EdgeRight);
			Number(Cut.Brown); Number(Cut.Frozen); Number(Cut.Section); Number(Cut.First);
		}
		for (int32 Kind = 0; Kind < 2; ++Kind)
		{
			Number(Map.bRiverInksKept[Kind]);
			for (const FColor& C : Map.RiverPlainInks[Kind]) { Ink(C); }
			for (const int32 R : Map.RiverInkRegions[Kind]) { Number(R); }
		}
		Number(Map.DrawnBridges.Num());
		for (const ACampaignMapActor::FDrawnBridge& One : Map.DrawnBridges) { Number(One.Crossing); Number(One.bRail); Place(One.From); Place(One.To); }
		for (const FLandRiver& River : Map.Land.Rivers) { for (const FVector2D& P : River.Course) { Place(P); } }
		for (const FLandCrossing& One : Map.Land.Crossings) { Number(One.A); Number(One.B); Number(One.River); Place(One.At); }
		for (const FLandRail& One : Map.Land.Rails) { Number(One.A); Number(One.B); Place(One.At); }
		Number(Map.RiversDrawnFor); Number(Map.bRiverInksFor);
		for (const int32 R : Map.RiversHazedFor) { Number(R); }
		if (Map.HazeSet.Num() > 0) { Number(Map.bRiversNightFor); } // (with no haze nobody asks for it)
		Number(Map.bLandLaid); Number(Map.bWorksShown);
		return Out;
	}

	std::vector<unsigned char> Say(const char* What, const ACampaignMapActor& Map, double Took)
	{
		const std::vector<unsigned char> Bytes = Left(Map);
		unsigned long long Sum = 1469598103934665603ULL;
		for (const unsigned char B : Bytes) { Sum = (Sum ^ B) * 1099511628211ULL; }
		printf("%s %016llx %zu bytes", What, Sum, Bytes.size());
		fflush(stdout);
		fprintf(stderr, "%s: %.0f ms, %d + %d points of rivers, %d of rails, %d bridges\n", What, Took, Map.RiverMesh->Sections.empty() ? 0 : Map.RiverMesh->Sections[0].ProcVertexBuffer.Num(), Map.RiverMesh->GetNumSections() < 2 ? 0 : Map.RiverMesh->Sections[1].ProcVertexBuffer.Num(), Map.RailMesh->Sections.empty() ? 0 : Map.RailMesh->Sections[0].ProcVertexBuffer.Num(), Map.DrawnBridges.Num());
		printf("\n");
		return Bytes;
	}

	bool Read(const char* From, FLandFeatures& Out)
	{
		FString Text;
		TSharedPtr<FJsonObject> Object;
		if (!FFileHelper::LoadFileToString(Text, From)) { return false; }
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object)) { return false; }
		auto Numbers = [](const TSharedPtr<FJsonValue>& Value) { TArray<double> List; for (const TSharedPtr<FJsonValue>& Entry : Value->AsArray()) { List.Add(Entry->AsNumber()); } return List; };
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		Object->TryGetArrayField("rivers", Values);
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			FLandRiver& River = Out.Rivers.AddDefaulted_GetRef();
			Value->AsObject()->TryGetStringField("name", River.Name);
			Value->AsObject()->TryGetStringField("into", River.Into);
			const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
			Value->AsObject()->TryGetArrayField("pts", Points);
			for (const TSharedPtr<FJsonValue>& Point : *Points) { const TArray<double> XY = Numbers(Point); River.Course.Add(FVector2D(XY[0], XY[1])); }
		}
		Object->TryGetArrayField("crossings", Values);
		for (const TSharedPtr<FJsonValue>& Value : *Values) { const TArray<double> N = Numbers(Value); FLandCrossing C; C.A = static_cast<int32>(N[0]); C.B = static_cast<int32>(N[1]); C.River = static_cast<int32>(N[2]); C.At = FVector2D(N[3], N[4]); Out.Crossings.Add(C); }
		Object->TryGetArrayField("rails", Values);
		for (const TSharedPtr<FJsonValue>& Value : *Values) { const TArray<double> N = Numbers(Value); FLandRail R; R.A = static_cast<int32>(N[0]); R.B = static_cast<int32>(N[1]); R.At = FVector2D(N[2], N[3]); Out.Rails.Add(R); }
		Object->TryGetArrayField("steep", Values);
		for (const TSharedPtr<FJsonValue>& Value : *Values) { Out.Steep.Add(static_cast<int32>(Value->AsNumber())); }
		return Out.Rivers.Num() > 0 && Out.Rails.Num() > 0;
	}
}

int main(int argc, char** argv)
{
	if (argc < 3) { fprintf(stderr, "land_proof <TheaterCommand folder> <land.json> [-TheaterWorld] [-Only=<case>]\n"); return 2; }
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	std::string Only;
	bool bQuickFirst = false; // (for a build with -fsanitize=thread: the very first laying is the one by many, before anything has been worked out by one)
	for (int K = 3; K < argc; ++K) { const std::string Word = argv[K]; if (Word.rfind("-Only=", 0) == 0) { Only = Word.substr(6); } else if (Word == "-QuickFirst") { bQuickFirst = true; } else { GCommandLine += Word + " "; } }
	FLandFeatures Given;
	if (!Read(argv[2], Given)) { fprintf(stderr, "no land in %s\n", argv[2]); return 1; }
	static ACampaignMapActor Map;
	Map.Rivers_.Owner = Map.Rails_.Owner = &Map;
	FString Error;
	if (!Map.Data.Load(Error)) { fprintf(stderr, "The map did not load: %s\n", *Error); return 1; }
	Map.Terrain.Build(Map.Data);
	if (Map.Data.bWorld) { Map.WorldTerrain.BuildOver(Map.Data, Map.Data.WorldMinX, Map.Data.WorldMinY, Map.Data.WorldWidth, Map.Data.WorldHeight, 6.0, true); }
	int Faults = 0, Held = 0;

	// (the table as a war opens, in high summer; in a hard winter by night under a haze; the old rivers; and with a fine sheet standing on a coast)
	struct FCase { const char* What; float Hard, Night; int32 HazeEvery; bool bTrue; int32 Inks; bool bSheets; };
	const FCase Cases[] = { { "summer", 0.0f, 0.0f, 0, true, 1, false }, { "winter-night-haze", 1.0f, 1.0f, 3, true, 1, false }, { "winter-haze-inks-off", 0.93f, 0.2f, 5, true, 0, false }, { "old-rivers", 0.9f, 0.0f, 4, false, 1, false }, { "sheets-standing", 0.0f, 0.0f, 2, true, 1, true } };
	for (const FCase& Case : Cases)
	{
		if ((Case.bSheets && !Map.Data.bWorld) || (!Only.empty() && Only != Case.What)) { continue; }
		auto Dress = [&](const FCase& As)
		{
			GTrueRivers = As.bTrue;
			GRiverInks = As.Inks;
			Map.WinterHard = As.Hard;
			Map.NightNow = As.Night;
			Map.HazeSet = TSet<int32>();
			for (int32 K = 0; As.HazeEvery > 0 && K < Map.Data.Regions.Num(); K += As.HazeEvery) { Map.HazeSet.Add(K); }
			Map.Sheets.clear();
			// (fine sheets where the wider chart's rivers run out to the sea: Quebec's estuary and the mouths of the Mississippi and the Amazon)
			int32 Key = 0;
			for (const FLandRiver& River : Given.Rivers)
			{
				if (!As.bSheets || (River.Name != TEXT("St Lawrence") && River.Name != TEXT("Mississippi") && River.Name != TEXT("Amazon") && River.Name != TEXT("Yangtze"))) { continue; }
				const FVector2D Mouth = River.Course.Last();
				TSharedPtr<ACampaignMapActor::FFineSheet> Sheet = MakeShared<ACampaignMapActor::FFineSheet>();
				Sheet->Box = FBox2D(Mouth - FVector2D(100.0, 100.0), Mouth + FVector2D(100.0, 100.0));
				Sheet->Shape.BuildOver(Map.Data, Mouth.X - 112.0, Mouth.Y - 112.0, 224.0, 224.0, 1.5, true);
				Sheet->bStanding = true;
				Map.Sheets[Key++] = Sheet;
			}
		};
		auto Lay = [&](const char* How, int32 Once, int32 Quick)
		{
#if defined(HAS_LAND)
			CVarLandOnce.V = Once;
			CVarLandQuick.V = Quick;
#endif
			const double Began = FPlatformTime::Seconds();
			Map.SetLand(Given);
			return Say((std::string(Case.What) + " " + How).c_str(), Map, 1000.0 * (FPlatformTime::Seconds() - Began));
		};
		auto Same = [&](const char* What, const std::vector<unsigned char>& A, const std::vector<unsigned char>& B)
		{
			++Held;
			if (A != B)
			{
				++Faults;
				size_t At = 0;
				while (At < A.size() && At < B.size() && A[At] == B[At]) { ++At; }
				printf("ANOTHER LAND: %s, %s: from byte %zu of %zu and %zu\n", Case.What, What, At, A.size(), B.size());
			}
		};
		Dress(Case);
		if (bQuickFirst) { Lay("quick-first", 0, 1); return 0; }
		const std::vector<unsigned char> Plain = Lay("plain", 0, 0);
#if defined(HAS_LAND)
		Same("laid by many", Plain, Lay("quick", 0, 1));
		Same("laid by one again", Plain, Lay("plain-again", 0, 0));
		// ---- LandOnce: the second war of a sitting finds the land; its rivers are not laid again, its trees are owed again and its bridges stood again
		Same("kept for the first time", Plain, Lay("once-first", 1, 1));
		auto Kept = [&](const char* What, bool bWanted)
		{
			const int Was = Map.Rivers_.Laid, Rails = Map.Rails_.Laid, Trees = Map.Planted;
			Map.bWorksShown = true;
			const std::vector<unsigned char> Now = Lay(What, 1, 1);
			const bool bKept = Map.Rivers_.Laid == Was && Map.Rails_.Laid == Rails;
			if (bKept != bWanted || Map.Planted != Trees + 1 || Map.bWorksShown) { ++Faults; printf("FAULT: %s, %s: %s\n", Case.What, What, bKept ? "the land was kept" : "the land was laid again"); }
			return Now;
		};
		Same("kept", Plain, Kept("once-second", true));
		// (what the next war's season and haze change in place is what a laying gives: a year of winters, and back)
		if (Case.Inks == 1)
		{
			for (const float Hard : { 0.85f, 0.31f, 1.0f, 0.8000001f })
			{
				const float Had = Map.WinterHard;
				Map.WinterHard = Hard;
				const std::vector<unsigned char> Turned = Kept("once-another-winter", true);
				Same("another winter", Lay("plain-another-winter", 0, 1), Turned);
				Lay("once-back", 1, 1);
				Map.WinterHard = Had;
			}
			Kept("once-first-winter", true);
			Map.NightNow = Map.NightNow > 0.5f ? 0.0f : 1.0f;
			const std::vector<unsigned char> Hour = Kept("once-another-hour", true);
			Same("another hour", Lay("plain-another-hour", 0, 0), Hour);
			Lay("once-back", 1, 0);
		}
		else
		{
			Map.WinterHard = 0.5f;
			const std::vector<unsigned char> Again = Kept("once-inks-off-another-winter", false);
			Same("another winter, no inks kept", Lay("plain-inks-off", 0, 0), Again);
			Lay("once-back", 1, 0);
		}
		// (a haze that has moved unseen, an ink switch turned, or another land: laid again)
		Map.HazeSet.Add(1);
		Kept("once-haze-moved", false);
		GRiverInks = 1 - GRiverInks;
		Kept("once-ink-switch-turned", false);
		GRiverInks = Case.Inks;
		Kept("once-ink-switch-back", false);
		FLandFeatures& G = Given;
		auto Other = [&](const char* What, auto&& Change)
		{
			const FLandFeatures Had = G;
			Change();
			Kept(What, false);
			G = Had;
			Kept(What, false);
			Kept(What, true);
		};
		Other("another course", [&]() { G.Rivers[3].Course[1].X += 1.0e-9; });
		Other("another name", [&]() { G.Rivers[3].Name = G.Rivers[3].Name.ToLower(); });
		Other("another sea", [&]() { G.Rivers.Last().Into = TEXT("elsewhere"); });
		Other("another crossing", [&]() { G.Crossings.Last().At.Y += 1.0e-9; });
		Other("another bridge's river", [&]() { G.Crossings[2].River += 1; });
		Other("another track", [&]() { G.Rails.Last().At.X += 1.0e-9; });
		Other("one track less", [&]() { G.Rails.Pop(); });
		Other("another mountain", [&]() { G.Steep[0] += 1; });
		// (switched off in between, another land laid, and on again: what lies is not what was given)
		{
			const FLandFeatures Had = G;
			G.Rails.Pop();
			Lay("plain-one-track-less", 0, 0);
			G = Had;
			Kept("once-after-off", false);
		}
#endif
	}
#if defined(HAS_LAND)
	printf(Faults == 0 ? "PROOF HOLDS: %d layings held against the plain one\n" : "PROOF FAILS: %d layings held\n", Held);
#endif
	return Faults == 0 ? 0 : 1;
}
