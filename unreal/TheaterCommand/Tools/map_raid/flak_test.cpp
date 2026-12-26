// The guns round the towns (tc.Look.FlakRing) as the game itself lays and turns them: ACampaignMapActor::ShowBuildings
// with its great works and its airfields (CampaignBigWorks.cpp, CampaignTrueSeats.cpp), and TendFlakGuns (CampaignFlak.cpp),
// compiled against the stand-ins of Tools/true_armies over the game's own map. Every town is given guns, of each level.
// Every pit has its floor clear of the ground and stands clear of its neighbours; and when a raid comes, the guns of its
// town turn after the leader, are at him while they fire, and lie as they lay before when he has gone.
// Usage: flak_test [-Raids=40] [-Seed=1] [-TheaterWorld] [-Row] (-Row: with the switch off, the row by the track as it was)
#include "Campaign/CampaignFlakPits.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"
#include "GameFramework/PlayerController.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) {}
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) {}
bool ACampaignMapActor::TakeBillows() { return true; }
void ACampaignMapActor::AddBattleSmoke(int32) {}

namespace
{
	int64 Checks = 0, Faults = 0;
	std::map<std::string, int32> Said;

	void Check(bool bHolds, const char* Fault, const std::string& Where = std::string())
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 5) { std::printf("  FAULT: %s: %s\n", Fault, Where.c_str()); }
		}
	}
	double Asked(const char* Name, double Else)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Name, Value) ? std::atof(*Value) : Else;
	}

	/** The rivers and the railways of the map, out of the rules' own files. */
	void ReadLand(const std::string& Folder, bool bWorld, FLandFeatures& Land)
	{
		auto Text = [&](const char* Name)
		{
			std::ifstream In(Folder + (bWorld ? "world-whole-" : "campaign-") + Name + ".json");
			std::stringstream All;
			All << In.rdbuf();
			return All.str();
		};
		const std::string Rails = Text("rails"), Rivers = Text("rivers");
		const std::regex Link("\\[(\\d+),(\\d+),(-?[0-9.]+),(-?[0-9.]+)\\]"), Course("\"pts\":\\[(\\[[^\"]*?\\])\\]"), Pair("\\[(-?[0-9.]+),(-?[0-9.]+)\\]");
		for (std::sregex_iterator One(Rails.begin(), Rails.end(), Link), End; One != End; ++One)
		{
			FLandRail Rail;
			Rail.A = std::stoi((*One)[1]);
			Rail.B = std::stoi((*One)[2]);
			Rail.At = FVector2D(std::stod((*One)[3]), std::stod((*One)[4]));
			Land.Rails.Add(Rail);
		}
		size_t From = 0;
		while ((From = Rivers.find("\"pts\":[[", From)) != std::string::npos)
		{
			const size_t To = Rivers.find("]]", From);
			const std::string Points = Rivers.substr(From + 7, To - From - 5);
			FLandRiver River;
			for (std::sregex_iterator One(Points.begin(), Points.end(), Pair), End; One != End; ++One)
			{
				River.Course.Add(FVector2D(std::stod((*One)[1]), std::stod((*One)[2])));
			}
			Land.Rivers.Add(River);
			From = To;
		}
	}
}

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	const bool bRow = FParse::Param(FCommandLine::Get(), TEXT("Row"));
	GCommandLine += "-TheaterTrueRaid -TheaterBigWorks -TheaterTrueSeats ";
	if (!bRow) { GCommandLine += "-TheaterFlakRing "; }
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	static UMaterialInstanceDynamic Paint;
	ACampaignMapActor* Map = new ACampaignMapActor;
	UWorld* World = Map->W = new UWorld;
	World->Viewer = new APlayerController;
	World->Viewer->PlayerCameraManager = new APlayerCameraManager;
	FString Error;
	if (!Map->Data.Load(Error))
	{
		std::printf("the map does not load: %s\n", *Error);
		return 2;
	}
	const FCampaignMapData& Data = Map->Data;
	Map->Terrain.Build(Data);
	if (Data.bWorld) { Map->WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true); }
	Map->PieceMaterial = Map->BeamMaterial = Map->HighlightMaterial = Map->SceneryMaterial = &Paint;
	Map->Root = NewObject<USceneComponent>(Map);
	for (auto* Mesh : { &Map->SortieMesh, &Map->BuildingsMesh, &Map->BigWorksMesh, &Map->SeatsMesh, &Map->SeatsFlatMesh }) { *Mesh = NewObject<UProceduralMeshComponent>(Map); }
	ReadLand(PROJECT "../../src/generated/", Data.bWorld, Map->Land);
	Map->bLandLaid = true;
	for (const FLandRiver& River : Map->Land.Rivers)
	{
		Map->RiverPaths.Add(River.Course);
		Map->RiverBroad.Add(0.425);
	}
	const double U = Map->UnitScale;
	std::printf("  %d provinces, %d railways, %d rivers\n", Data.Regions.Num(), Map->Land.Rails.Num(), Map->Land.Rivers.Num());

	// ---- The pits: every town at each level, beside a factory, a yard and an airfield as the towns of a war have them. ----
	TArray<FIntVector4> Works;
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		Works.Reset();
		for (int32 Id = 0; Id < Data.Regions.Num(); ++Id) { Works.Add(FIntVector4(Id % 3 == 0 ? 1 : 0, 0, Level, Id % 4 == 1 ? 2 : 0)); }
		const auto Began = std::chrono::steady_clock::now();
		Map->ShowBuildings(Works);
		const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		int32 Towns = 0, Pits = 0, Few = 0, Lifted = 0;
		double MostLift = 0.0;
		for (const auto& Town : Map->FlakGuns)
		{
			++Towns;
			Pits += Town.Value.Num();
			Few += Town.Value.Num() < Level ? 1 : 0;
			for (int32 K = 0; K < Town.Value.Num() && !bRow; ++K)
			{
				const auto& Gun = Town.Value[K];
				const std::string Here = *Data.Regions[Town.Key].Name;
				const double S = FlakPits::Metre * U, Floor = Gun.Pivot.Z - FlakPits::Pivot * S;
				double Over = 0.0;
				for (int32 Round = 0; Round < 24; ++Round)
				{
					const FVector At = Gun.Pivot + FlakPits::Out(Round * 15.0, 2.9 * S);
					const FVector2D On = Map->WorldToMap(At);
					Over = std::max(Over, Map->SurfacePoint(On.X, On.Y, 0.0).Z - Floor);
				}
				Check(Over < 0.35 * S, "the ground stands up inside a pit", Here + ": " + std::to_string(Over / S) + " m");
				const FVector2D On = Map->WorldToMap(Gun.Pivot);
				const double Lift = (Floor - Map->SurfacePoint(On.X, On.Y, 0.02).Z) / S;
				MostLift = std::max(MostLift, Lift);
				Lifted += Lift > 2.0 ? 1 : 0;
				Check(Data.FindRegionAt(On.X, On.Y) == Town.Key, "a pit in another province", Here);
				for (int32 Other = 0; Other < K; ++Other) { Check(FVector::Dist2D(Gun.Pivot, Town.Value[Other].Pivot) > 2.0 * FlakPits::Reach * U, "two pits in one", Here); }
			}
		}
		int32 Corners = 0;
		if (const FProcMeshSection* Laid = Map->BuildingsMesh->GetProcMeshSection(0)) { Corners = Laid->ProcIndexBuffer.Num(); }
		std::printf("  level %d: %d towns with guns, %d pits, %d towns short of a row; %d floors raised over 2 m, the most %.1f m; %d triangles of works, laid in %.0f ms\n", Level, Towns, Pits, Few, Lifted, MostLift, Corners / 3, Took);
	}
	if (bRow) { return Faults > 0; }

	// ---- The guns: raids on towns of every kind. ----
	FRandomStream Luck(static_cast<int32>(Asked("Seed=", 1.0)));
	auto Parts = [&]()
	{
		int32 Many = 0;
		for (const UActorComponent* Part : Map->Comps) { Many += Part->bGone ? 0 : 1; }
		return Many;
	};
	World->Now = 100.0;
	const double Tick = World->GetDeltaSeconds();
	std::vector<double> Off;
	double Slowest = 0.0, SlowestLaid = 0.0, All = 0.0, MostTriangles = 0.0;
	int64 Shots = 0;
	int32 Counted = 0, Slow = 0;
	int32 MostPuffs = 0;
	int32 Frames = 0, Turns = 0, Raids = static_cast<int32>(Asked("Raids=", 40.0)), Flown = 0;
	for (int32 R = 0; R < Raids; ++R)
	{
		int32 From = INDEX_NONE, To = INDEX_NONE;
		for (int32 Try = 0; Try < 400 && To == INDEX_NONE; ++Try)
		{
			From = Luck.RandHelper(Data.Regions.Num());
			To = From;
			for (int32 Step = 0; Step < 1 + Try % 4 && Data.Regions[To].Neighbors.Num() > 0; ++Step) { To = Data.Regions[To].Neighbors[Luck.RandHelper(Data.Regions[To].Neighbors.Num())]; }
			if (To == From || !Map->FlakGuns.Contains(To)) { To = INDEX_NONE; }
		}
		if (To == INDEX_NONE) { continue; }
		++Flown;
		FSortie Sortie;
		Sortie.bValid = Sortie.bBombers = true;
		Sortie.From = From;
		Sortie.Region = To;
		Sortie.To = Data.Regions[To].Center;
		Sortie.Nation = Data.Regions[From].Owner;
		Sortie.Flak = 1 + R % 3;
		Sortie.bNight = R % 3 == 1;
		const FVector Eye = Map->SurfacePoint(Sortie.To.X, Sortie.To.Y, 0.0);
		const double Distance = R % 8 == 7 ? 20000.0 : 1300.0 + 9000.0 * Luck.GetFraction();
		const std::string Here = std::string(*Data.Regions[From].Name) + " to " + *Data.Regions[To].Name;
		// (the eye comes to the town; its guns are laid within some frames of that, one town's in each)
		int32 Had = Parts();
		for (int32 Frame = 0; Frame < 40; ++Frame)
		{
			World->Now += Tick;
			const auto Start = std::chrono::steady_clock::now();
			Map->TendFlakGuns(Distance, Eye);
			SlowestLaid = std::max(SlowestLaid, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count());
			const int32 Have = Parts();
			Check(Have - Had <= 2, "more than one town's guns laid in one frame", Here);
			Had = Have;
		}
		auto* Stand = Map->FlakStands.Find(To);
		const bool bNear = Distance < 9000.0;
		Check(!bNear || (Stand && Stand->Guns && Stand->Crews && !Stand->bStale), "no guns laid under the eye", Here);
		TArray<ACampaignMapActor::FFlakGun> Before = *Map->FlakGuns.Find(To);
		Map->LastAskedFocus = Eye;
		Map->FlySortie(Sortie);
		const double Began = World->Now;
		std::vector<double> Turned(Before.Num(), 0.0), Last(Before.Num(), -1.0);
		std::vector<int32> Fired(Before.Num(), 0);
		double Ended = 0.0;
		for (; World->Now < Began + 18.0; ++Frames)
		{
			World->Now += Tick;
			Map->UpdateSorties();
			const auto Start = std::chrono::steady_clock::now();
			Map->TendFlakGuns(Distance, Eye);
			const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			Slowest = std::max(Slowest, Took);
			if (Map->FlakStands.Find(To) && Map->FlakStands.Find(To)->Turning) { All += Took; ++Turns; }
			// Their fire, as UpdateSmoke has it drawn: every gun fires again and again while the raid is over the town, no two as one.
			int32 Heaps = 0, Puffs = 0, Flashes = 0;
			auto Sound = [&](const FVector& At, double Radius, double Strength, const char* What) { Check(std::isfinite(At.X) && std::isfinite(At.Z) && Radius > 0.0 && Radius < 12.0 * U + 0.02 * Distance && Strength >= 0.0 && Strength <= 1.0 && FVector::Dist2D(At, Eye) < 60.0 * U, What, Here + ": " + std::to_string(Radius / U) + ", " + std::to_string(Strength)); };
			auto Heap = [&](const FVector&) { ++Heaps; };
			auto Lump = [&](const FVector& At, double Radius, const FLinearColor&, float Alpha, double Worn, uint32) { ++Puffs; Sound(At, Radius, Alpha, "a gun's smoke is nowhere"); Check(Heaps > 0 && Worn >= 0.0 && Worn <= 1.0, "a gun's smoke of no kind", Here); };
			auto Tongue = [&](const FVector& At, double Broad, double High, double, int32 Which, float Strength) { ++Flashes; Sound(At, Broad + High, Strength, "a gun's flame is nowhere"); Check(Which >= 12 && Which < 16, "a flame that is not on the sheet", Here); };
			auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { ++Flashes; Sound(At, Radius, Strength, "a gun's flash is nowhere"); };
			auto Flash = [&](const FVector& At, const FVector& Along, double Half, double Wide, const FLinearColor&, float Strength) { ++Flashes; Sound(At, Half + Wide, Strength, "a gun's flash is nowhere"); Check(Along.Size() > 0.5, "a flash that points nowhere", Here); };
			auto None = [](auto&&...) {};
			FRaidBrush Brush{ Heap, Lump, Tongue, None, None, Light, None, None, Flash };
			Brush.Now = World->Now;
			Brush.Distance = Distance;
			Brush.Focus = Eye;
			Brush.Moon = Sortie.bNight ? 1.0f : 0.0f;
			Map->DrawFlakFire(Brush);
			MostPuffs = std::max(MostPuffs, Puffs);
			const TArray<ACampaignMapActor::FFlakGun>& Guns = *Map->FlakGuns.Find(To);
			int32 AsOne = 0;
			for (int32 K = 0; K < Guns.Num(); ++K)
			{
				if (Guns[K].Shots[0].At < Began || Guns[K].Shots[0].At == Last[K]) { continue; }
				Check(Last[K] < 0.0 || Guns[K].Shots[0].At - Last[K] > 1.0, "a gun that fires faster than it loads", Here);
				Check(Map->Flights.Num() > 0 && Map->Flights[0].Share > 0.24 && Map->Flights[0].Share < 0.71, "a gun that fires at nobody", Here);
				Check(Flashes > 0, "a shot without a flash", Here);
				Check(Distance > 9000.0 || Puffs > 0 || World->Now - Guns[K].Shots[0].At <= 0.021, "a shot without smoke", Here);
				Last[K] = Guns[K].Shots[0].At;
				++Fired[K];
				++AsOne;
			}
			Check(AsOne <= 1, "two guns fire as one", Here);
			if (Heaps > 0) { Ended = World->Now; }
			Stand = Map->FlakStands.Find(To);
			if (Stand && Stand->Turning) { if (const FProcMeshSection* Laid = Stand->Turning->GetProcMeshSection(0)) { MostTriangles = std::max(MostTriangles, Laid->ProcIndexBuffer.Num() / 3.0); } }
			Check(!Stand || !Stand->Turning || !Stand->Guns->IsVisible(), "a gun drawn twice", Here);
			for (int32 K = 0; K < Guns.Num(); ++K)
			{
				Check(std::isfinite(Guns[K].Muzzle.X) && std::isfinite(Guns[K].Muzzle.Z) && std::fabs(Guns[K].Bore.Size() - 1.0) < 1.0e-6, "a gun that points nowhere", Here);
				Check(std::fabs(FVector::Dist(Guns[K].Muzzle, Guns[K].Pivot) - FlakPits::Barrel * FlakPits::Metre * U) < 0.01, "a barrel that stretches", Here);
				Check(Guns[K].Raised > 10.0 && Guns[K].Raised < 86.0, "a gun laid too low or too high", Here);
				if (Map->Flights.Num() > 0 && Map->Flights[0].Share > 0.3 && Map->Flights[0].Share < 0.62)
				{
					const FVector Way = (Map->Flights[0].At - Guns[K].Pivot).GetSafeNormal();
					Off.push_back(FMath::RadiansToDegrees(std::acos(std::clamp(FVector::DotProduct(Way, Guns[K].Bore), -1.0, 1.0))));
				}
			}
		}
		for (int32 K = 0; K < Before.Num(); ++K) { Check(Fired[K] >= 1 && Fired[K] <= 6, "a gun that never fires, or never stops", Here + ": " + std::to_string(Fired[K])); Shots += Fired[K]; ++Counted; Slow += Fired[K] == 1; }
		Check(Ended > Began + 6.0 && Ended < Began + 11.1, "the guns' smoke is cut off, or never goes", Here + ": " + std::to_string(Ended - Began));
		const TArray<ACampaignMapActor::FFlakGun>& After = *Map->FlakGuns.Find(To);
		for (int32 K = 0; K < After.Num(); ++K) { Check(FVector::DotProduct(After[K].Bore, Before[K].Bore) > 0.99999, "a gun that never goes back to its rest", Here); }
		Stand = Map->FlakStands.Find(To);
		Check(!Stand || !Stand->Turning, "the guns still turn after the raid", Here);
		Check(!Stand || !Stand->Guns || Stand->Guns->IsVisible(), "the guns are gone after the raid", Here);
		if (R % 5 == 4) { World->Now += 40.0; }
	}
	// (A gun that has far to turn holds its fire until it bears, so one here and there gets off a single round.)
	Check(Slow * 50 <= Counted, "guns that hardly fire", std::to_string(Slow) + " of " + std::to_string(Counted));
	std::printf("  %lld shots fired by %d guns at %d raids (%d of them fired once); at most %d puffs of the guns' own smoke and dust at once\n", static_cast<long long>(Shots), Counted, Flown, Slow, MostPuffs);
	std::sort(Off.begin(), Off.end());
	if (!Off.empty()) { std::printf("  %d raids: while they fire, half the guns point within %.0f degrees of the leader, nine in ten within %.0f; most triangles turning %.0f; a frame's work while they turn %.2f ms on average, %.2f ms at most, %.2f ms when a town's guns are laid\n", Flown, Off[Off.size() / 2], Off[Off.size() * 9 / 10], MostTriangles, All / std::max(Turns, 1), Slowest, SlowestLaid); }
	Map->ShowBuildings(TArray<FIntVector4>());
	Map->TendFlakGuns(3000.0, FVector::ZeroVector);
	Check(Map->FlakGuns.Num() == 0 && Map->FlakStands.Num() == 0, "guns that stay when their towns have none");
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults > 0;
}
