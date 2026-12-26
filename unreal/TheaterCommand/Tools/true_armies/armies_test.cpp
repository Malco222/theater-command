// Lays an army out in every province, as the campaign map does with tc.Map.TrueArmies on, and looks at what stands there: its
// troops on dry land clear of the towns and out of the rivers, with their feet on the ground, its flag among them, and every
// fifth of them marched to a neighbour and laid out again. With the switch off it only sums up every point of every piece, to
// be compared with an older version (run.sh with a commit).
// Usage: armies_test [-TheaterTrueArmies] [-TheaterWorld] [-Armies=1] [-Step=5] [-Eye=3950]
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"

#include <map>
#include <string>
#include <vector>

#ifdef TROOPS
#include "Campaign/MapArmies.h"
#include "plan.inc"
#endif

namespace
{
	int32 Checks = 0, Faults = 0;
	std::map<std::string, int32> Said;

	void Check(bool bHolds, const char* Fault, const FString& Where = FString(), double Value = 0.0)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 4)
			{
				std::printf("  FAULT: %s: %s %.2f\n", Fault, *Where, Value);
			}
		}
	}

	double Asked(const char* Name, double Else)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Name, Value) ? std::atof(*Value) : Else;
	}

	/** The map as a war opens on it: its ground, who holds what, and Germany, Italy and Japan against the rest. */
	ACampaignMapActor* OpenMap()
	{
		static UMaterialInstanceDynamic Paint;
		ACampaignMapActor* Map = new ACampaignMapActor;
		Map->W = new UWorld;
		FString Error;
		if (!Map->Data.Load(Error))
		{
			std::printf("the map does not load: %s\n", *Error);
			std::exit(2);
		}
		const FCampaignMapData& Data = Map->Data;
		Map->Terrain.Build(Data);
		Map->Paint.Build(Data, Map->Terrain, Map->VerticalScale);
		if (Data.bWorld)
		{
			Map->WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true);
		}
		Map->PieceMaterial = &Paint;
		Map->GunEarthInk = &Paint;
		Map->CampHolders.SetNum(Data.Regions.Num());
		for (const FCampaignRegion& Region : Data.Regions)
		{
			Map->CampHolders[Region.Id] = Region.Owner;
		}
		for (const char* Own : { "GER", "ITA", "JAP" })
		{
			for (const char* Foe : { "UK", "FRA", "SOV", "POL", "USA", "GRE", "YUG", "NOR", "BEL", "NED", "DEN" })
			{
				Map->CampWars.Add(FString(Own));
				Map->CampWars.Add(FString(Foe));
			}
		}
		// (what BuildTrees keeps clear of woods: the places of three armies and the town's two fields)
		Map->TreeClearingsKept.SetNum(Data.Regions.Num());
		for (const FCampaignRegion& Region : Data.Regions)
		{
			TArray<FVector2D>& Kept = Map->TreeClearingsKept[Region.Id];
			for (int32 Slot = 0; Slot < 3; ++Slot)
			{
				Kept.Add(Map->WorldToMap(Map->ArmySpot(Region.Id, Slot, Slot + 1)));
			}
			for (const double Side : { -0.92, 0.92 })
			{
				Kept.Add(Region.Center + FVector2D(Side, 0.4) * (Map->TownRadius(Region.Id) + 5.0));
			}
		}
		return Map;
	}

	/** An army or more in every province, of eight kinds in turn; some dug in, some without supplies, some with heavy tanks. */
	std::vector<AArmyPiece*> RaiseArmies(ACampaignMapActor& Map, int32 Each)
	{
		static const std::vector<std::vector<const char*>> Kinds = {
			{ "arm", "mot", "inf" }, { "inf", "inf" }, { "arm", "arm", "mot", "inf" }, { "mtn", "inf" }, { "cav", "inf" }, { "mot", "inf" }, { "inf" }, { "fort" },
			{ "arm", "mot", "arm", "inf", "arm" }, { "arm", "mot", "arm", "inf", "mot", "inf", "arm" }
		};
		std::vector<AArmyPiece*> Armies;
		int32 NextId = 1;
		for (const FCampaignRegion& Region : Map.Data.Regions)
		{
			const FCampaignNation* Nation = Map.Data.FindNation(Region.Owner);
			Check(Nation != nullptr, "a province of no nation", Region.Name);
			for (int32 Slot = 0; Nation && Slot < Each; ++Slot)
			{
				TArray<FViewCorps> Corps;
				for (const char* Kind : Kinds[(Region.Id * 7 + Slot * 3) % Kinds.size()])
				{
					FViewCorps One;
					One.Id = NextId++;
					One.Nation = Region.Owner;
					One.Kind = Kind;
					One.Name = TEXT("Corps");
					One.Divisions = 3;
					One.Men = 40000;
					One.Region = Region.Id;
					One.bSupplied = Region.Id % 5 != 0;
					if (Corps.Num() == 0 && Region.Id % 9 == 0 && One.Kind == TEXT("arm"))
					{
						One.Elite = TEXT("heavy");
					}
					if (Region.Id % 6 == 0)
					{
						One.Posture = TEXT("dig");
						One.bDug = true;
					}
					Corps.Add(One);
				}
				bool bSmall = false;
				const FVector Spot = Map.ArmySpot(Region.Id, Slot, Each, &bSmall);
				AArmyPiece* Army = Map.W->SpawnActor<AArmyPiece>();
				Army->SetArmy(&Map, *Nation, Region.Id, Corps);
				Army->SetRestLocation(Spot);
				Army->SetSize(bSmall ? 0.8f : 1.0f);
				Army->SetStandard(1.0f, 0.0f);
				Map.Pieces.Add(Army);
				Armies.push_back(Army);
			}
		}
		return Armies;
	}

	uint64 Mixed(uint64 Sum, const void* From, size_t Bytes)
	{
		for (const uint8* At = static_cast<const uint8*>(From); Bytes > 0; ++At, --Bytes)
		{
			Sum = (Sum ^ *At) * 1099511628211ull;
		}
		return Sum;
	}

	/** Every point, normal, colour and corner of every piece in one number. */
	void SumUp(const std::vector<AArmyPiece*>& Armies)
	{
		uint64 Sum = 1469598103934665603ull;
		size_t Points = 0;
		for (const AArmyPiece* Army : Armies)
		{
			for (UActorComponent* Part : Army->Comps)
			{
				const UProceduralMeshComponent* Mesh = dynamic_cast<UProceduralMeshComponent*>(Part);
				if (!Mesh)
				{
					continue;
				}
				for (const auto& Section : Mesh->Sec)
				{
					for (const auto& Point : Section.ProcVertexBuffer)
					{
						Sum = Mixed(Mixed(Mixed(Sum, &Point.Position, sizeof Point.Position), &Point.Normal, sizeof Point.Normal), &Point.Color, 4);
						++Points;
					}
					Sum = Mixed(Sum, Section.ProcIndexBuffer.GetData(), 4 * Section.ProcIndexBuffer.Num());
				}
			}
		}
		std::printf("%zu armies as they were: %zu points, sum %016llx\n", Armies.size(), Points, static_cast<unsigned long long>(Sum));
	}
}

#ifdef TROOPS
namespace
{
	/** Whether much of the ground round a flag is water or houses: only there may troops be left out. */
	bool IsTight(const ACampaignMapActor& Map, const FVector2D& Flag) { return Map.FieldRoom(Flag, 7.0) < 0.7; }

	bool IsWet(const ACampaignMapActor& Map, const FVector2D& Place)
	{
		for (int32 River = 0; River < Map.RiverPaths.Num(); ++River)
		{
			const TArray<FVector2D>& Path = Map.RiverPaths[River];
			for (int32 K = 0; K + 1 < Path.Num(); ++K)
			{
				const FVector2D Along = Path[K + 1] - Path[K], To = Place - Path[K];
				const double T = FMath::Clamp((To.X * Along.X + To.Y * Along.Y) / FMath::Max(Along.X * Along.X + Along.Y * Along.Y, 1e-9), 0.0, 1.0);
				if (FVector2D::Distance(Place, Path[K] + Along * T) < Map.RiverHalf[River][K])
				{
					return true;
				}
			}
		}
		return false;
	}

	/** Rivers for the test: one straight through the troops of every seventh army. */
	void LayRivers(ACampaignMapActor& Map, const std::vector<AArmyPiece*>& Armies)
	{
		for (size_t K = 0; K < Armies.size(); K += 7)
		{
			const FVector2D Flag = Map.WorldToMap(Armies[K]->GetRestLocation());
			TArray<FVector2D> Path;
			TArray<double> Half;
			for (int32 Step = -4; Step <= 4; ++Step)
			{
				Path.Add(Flag + FVector2D(4.0 * Step, 2.0 + 0.7 * Step));
				Half.Add(0.45);
			}
			Map.RiverPaths.Add(Path);
			Map.RiverHalf.Add(Half);
		}
	}

	struct FLaid
	{
		std::vector<double> Seconds;
		std::map<int32, int32> Sizes; // how large they are ever drawn, in hundredths
		size_t Points = 0, MostPoints = 0;
		int32 Things = 0, Unseen = 0, Alone = 0;
		double Planned = 0.0, Lowest = 1e9, Highest = -1e9;
	};

	void CheckMeshes(const AArmyPiece& Army, const FString& Name, FLaid& Laid)
	{
		size_t Points = 0;
		for (const UProceduralMeshComponent* Mesh : { static_cast<UProceduralMeshComponent*>(Army.Troops), static_cast<UProceduralMeshComponent*>(Army.TroopGround), static_cast<UProceduralMeshComponent*>(Army.TroopRing) })
		{
			if (!Mesh)
			{
				continue;
			}
			for (const auto& Section : Mesh->Sec)
			{
				const uint32 Many = Section.ProcVertexBuffer.Num();
				Points += Many;
				bool bNear = true, bWhole = true;
				for (const auto& Point : Section.ProcVertexBuffer)
				{
					bNear &= std::isfinite(Point.Position.Z) && std::fabs(Point.Position.X) < 400.0 && std::fabs(Point.Position.Y) < 400.0;
				}
				for (const uint32 Corner : Section.ProcIndexBuffer)
				{
					bWhole &= Corner < Many;
				}
				Check(bNear, "a point astray", Name);
				Check(bWhole, "a corner of no point", Name);
			}
		}
		Laid.Points += Points;
		Laid.MostPoints = std::max(Laid.MostPoints, Points);
	}

	void LayAll(ACampaignMapActor& Map, const std::vector<AArmyPiece*>& Armies, FLaid& Laid)
	{
		const FCampaignMapData& Data = Map.Data;
		const bool bCrowded = Armies.size() > static_cast<size_t>(Data.Regions.Num()); // (more than one a province)
		std::string FlagsAlone;
		for (AArmyPiece* Army : Armies)
		{
			const FCampaignRegion& Region = Data.Regions[Army->GetRegionId()];
			FTheaterTroopPlan Plan;
			double Began = FPlatformTime::Seconds();
			Map.PlanTroops(Army, Plan);
			Laid.Planned += FPlatformTime::Seconds() - Began;
			Army->WantTroops(Plan.Made, Plan.Army.Reach * Plan.Metre, Plan.Most);
			Began = FPlatformTime::Seconds();
			Map.LayTroops(Army, false);
			Laid.Seconds.push_back(FPlatformTime::Seconds() - Began);
			++Laid.Sizes[static_cast<int32>(std::lround(Plan.Most * 100.0))];
			Check(!Army->AreTroopsStale(), "laid, and still not what is wanted", Region.Name);
			CheckMeshes(*Army, Region.Name, Laid);

			// Who is seen stands on dry land, in no town and in no river; and there are some to be seen.
			const bool bTight = IsTight(Map, Map.WorldToMap(Army->GetRestLocation()));
			int32 Seen = 0, LeftOut = 0;
			for (const auto& Thing : Plan.Army.Things)
			{
				++Laid.Things;
				const FVector2D At = Map.WorldToMap(Plan.Flat(Thing.X, Thing.Y, 1.0));
				if (!Map.IsInField(At))
				{
					++LeftOut;
					continue;
				}
				++Seen;
				Check(bTight || bCrowded || !IsWet(Map, At), "somebody stands in a river", Region.Name);
			}
			Laid.Unseen += LeftOut;

			// A click on any of them, near and from the usual height, takes hold of their army.
			for (const double Eye : { 1500.0, 5000.0 })
			{
				Army->StandTroops(Eye, true);
				const FVector Way = FVector(0.0, 0.62, -0.78).GetSafeNormal();
				int32 Missed = 0;
				for (const auto& Thing : Plan.Army.Things)
				{
					double Far = 0.0;
					Missed += Army->HitByRay(Plan.Flat(Thing.X, Thing.Y, TheaterMapArmies::Grown(Eye, Plan.Most)) - Way * Eye, Way, Far) ? 0 : 1;
				}
				Check(Missed <= (bCrowded ? 1 : 0), "a click on them does not find them", Region.Name, Missed);
			}
			Check(bTight || bCrowded || LeftOut <= 1, "troops left out for the sea or a town, where there is room", Region.Name, LeftOut);
			Check(Seen == 0 || (Army->Troops && Army->TroopGround), "an army with no troops, or none of their ground", Region.Name);
			if (Seen == 0)
			{
				++Laid.Alone;
				FlagsAlone += std::string(FlagsAlone.empty() ? "" : ", ") + *Region.Name;
				Check(bTight, "a flag alone, where there is room for troops", Region.Name);
			}

			// Their feet are on the ground.
			if (!Army->Troops || Army->Troops->Sec.Num() == 0)
			{
				continue;
			}
			for (const auto& Point : Army->Troops->Sec[0].ProcVertexBuffer)
			{
				const FVector In = Army->GetTroops().Foot + Point.Position;
				const FVector2D On = Map.WorldToMap(In);
				const double Over = In.Z - Map.SurfacePoint(On.X, On.Y, 0.0).Z;
				Laid.Lowest = FMath::Min(Laid.Lowest, Over);
				Laid.Highest = FMath::Max(Laid.Highest, Over);
			}
		}
		std::printf("drawn as the flag alone, with no room for more: %s\n", FlagsAlone.empty() ? "none" : FlagsAlone.c_str());
	}

	/** A vehicle's hull on the ground, seen from above. */
	struct FHull
	{
		double X, Y, C, S, Long, Wide; // half its length and width
	};
	bool Touch(const FHull& A, const FHull& B)
	{
		const double DX = B.X - A.X, DY = B.Y - A.Y;
		for (const FHull* One : { &A, &B })
		{
			for (const std::array<double, 2>& Axis : { std::array<double, 2>{ One->C, One->S }, std::array<double, 2>{ -One->S, One->C } })
			{
				double Reach = 0.0;
				for (const FHull* Each : { &A, &B })
				{
					Reach += Each->Long * std::fabs(Each->C * Axis[0] + Each->S * Axis[1]) + Each->Wide * std::fabs(Each->C * Axis[1] - Each->S * Axis[0]);
				}
				if (std::fabs(DX * Axis[0] + DY * Axis[1]) > Reach)
				{
					return false;
				}
			}
		}
		return true;
	}

	/** Armies of every make-up as they stand: no vehicle in another, no man in a vehicle, and nobody on the flag's pole. */
	void Stand()
	{
		using namespace TheaterMapArmies;
		static const ECorps Kinds[8] = { ECorps::Armour, ECorps::Motor, ECorps::Foot, ECorps::Heavy, ECorps::Horse, ECorps::Motor, ECorps::Foot, ECorps::Armour };
		for (int Many = 1; Many <= 9; ++Many)
		{
			int Touching = 0, Inside = 0, OnPole = 0;
			for (uint32 Seed = 1; Seed <= 400; ++Seed)
			{
				std::vector<ECorps> Corps;
				for (int K = 0; K < Many; ++K)
				{
					Corps.push_back(Kinds[static_cast<int>(Throw(Seed, 900u + K) * 8.0)]);
				}
				const FArmy Army = Muster(Corps, Seed * 77u);
				std::vector<FHull> Hulls;
				for (const FThing& One : Army.Things)
				{
					const double Turn = FMath::DegreesToRadians(One.Turn);
					if (Rolls(One.What)) { Hulls.push_back({ One.X, One.Y, std::cos(Turn), std::sin(Turn), 2.75 * One.Size, 1.2 * One.Size }); }
				}
				auto In = [](const FHull& Hull, double X, double Y, double Room)
				{
					const double DX = X - Hull.X, DY = Y - Hull.Y;
					return std::fabs(DX * Hull.C + DY * Hull.S) < Hull.Long + Room && std::fabs(DY * Hull.C - DX * Hull.S) < Hull.Wide + Room;
				};
				bool bTouch = false;
				for (size_t K = 0; K < Hulls.size(); ++K)
				{
					for (size_t J = K + 1; J < Hulls.size(); ++J) { bTouch = bTouch || Touch(Hulls[K], Hulls[J]); }
					OnPole += In(Hulls[K], 0.0, 0.0, 0.5);
					for (const FThing& One : Army.Things) { Inside += !Rolls(One.What) && In(Hulls[K], One.X, One.Y, 0.1); }
				}
				Touching += bTouch;
			}
			Check(Touching <= 12, "vehicles stand in one another", FString(), Many * 1000.0 + Touching);
			Check(Inside <= 40, "men stand in a vehicle", FString(), Many * 1000.0 + Inside);
			Check(OnPole <= 8, "a vehicle stands on the flag's pole", FString(), Many * 1000.0 + OnPole);
		}
	}

	/** Every so many armies march to a neighbouring province with the eye on them, thirty frames a second. */
	void March(ACampaignMapActor& Map, const std::vector<AArmyPiece*>& Armies, size_t Step, double Eye)
	{
		const double Frame = 1.0 / 30.0;
		int32 Marched = 0, Walkers = 0, Frames = 0;
		long long Pairs = 0, Through = 0, Places = 0, OnRoofs = 0;
		std::string Worst;
		double Begun = 0.0, Walked = 0.0, WorstBegun = 0.0, WorstFrame = 0.0, Longest = 0.0;
		for (size_t K = 0; K < Armies.size(); K += Step)
		{
			AArmyPiece* Army = Armies[K];
			const FCampaignRegion& From = Map.Data.Regions[Army->GetRegionId()];
			if (From.Neighbors.Num() == 0)
			{
				continue;
			}
			const int32 To = From.Neighbors[static_cast<int32>(K) % From.Neighbors.Num()];
			const FVector Start = Army->GetRestLocation(), End = Map.ArmySpot(To, 1, 2);
			const double Bearing = Army->GetTroops().Bearing;
			Map.LastAskedFocus = (Start + End) / 2.0;
			Map.LastAskedDistance = static_cast<float>(Eye);
			Army->RegionId = To;
			Army->SetRestLocation(End);
			TArray<FVector> Way;
			Way.Add(Start);
			Way.Add(End);
			double Began = FPlatformTime::Seconds();
			const bool bGoes = Map.MarchTroops(Army, Way, Bearing, true, false);
			const double TookToBegin = FPlatformTime::Seconds() - Began;
			Check(bGoes && Army->AreTroopsWalking(), "an army does not march", From.Name);
			if (!bGoes)
			{
				continue;
			}
			++Marched;
			Walkers += Army->Walkers.Num();
			Begun += TookToBegin;
			WorstBegun = FMath::Max(WorstBegun, TookToBegin);
			FTheaterTroopPlan There;
			Map.PlanTroops(Army, There);
			Army->WantTroops(There.Made);

			std::vector<FVector> Last;
			std::vector<bool> WasSeen;
			double Clock = 0.0, Leap = 0.0;
			long long ItsRoofs = 0, ItsPlaces = 0;
			const double Metre = There.Metre * TheaterMapArmies::Grown(Eye, There.Most);
			for (bool bOn = true; bOn && Clock < 60.0; Clock += Frame)
			{
				if (Army->AreTroopsStale() && Clock > 1.0)
				{
					Map.LayTroops(Army, false); // (as KeepTroops has them laid where they go, while they are on their way)
				}
				Began = FPlatformTime::Seconds();
				bOn = Army->StepWalk(static_cast<float>(Frame));
				const double Took = FPlatformTime::Seconds() - Began;
				Walked += Took;
				WorstFrame = FMath::Max(WorstFrame, Took);
				++Frames;
				std::vector<FVector> Now;
				std::vector<bool> IsSeen;
				for (const auto& Walker : Army->Walkers)
				{
					Now.push_back(Walker ? Walker->GetComponentTransform().T : FVector::ZeroVector);
					IsSeen.push_back(Walker && Walker->IsVisible());
				}
				// (none drives through another, nor over the houses of a town)
				std::vector<FHull> Hulls;
				for (int32 J = 0; bOn && Army->TroopWalk.IsValid() && J < Army->TroopWalk->Now.Num(); ++J)
				{
					const TheaterMapArmies::FStride& Stride = Army->TroopWalk->Now[J];
					if (!Stride.bShown) { continue; }
					++ItsPlaces;
					const FVector2D On = Map.WorldToMap(FVector(Stride.At[0], Stride.At[1], 0.0));
					for (const FCampaignRegion& Region : Map.Data.Regions)
					{
						if (FMath::Abs(Region.Center.Y - On.Y) < 40.0 && FVector2D::Distance(FVector2D(Region.Center.X, Region.Center.Y), On) < 0.85 * Map.TownRadius(Region.Id)) { ++ItsRoofs; }
					}
					if (Army->TroopWalk->Raises[J]) { Hulls.push_back({ Stride.At[0], Stride.At[1], std::cos(Stride.Turn), std::sin(Stride.Turn), 2.75 * 1.22 * Metre, 1.2 * 1.22 * Metre }); }
				}
				for (size_t A = 0; A < Hulls.size(); ++A)
				{
					for (size_t B = A + 1; B < Hulls.size(); ++B) { ++Pairs; Through += Touch(Hulls[A], Hulls[B]); }
				}
				for (size_t J = 0; Now.size() == Last.size() && J < Now.size(); ++J)
				{
					Leap = IsSeen[J] && WasSeen[J] ? FMath::Max(Leap, FVector::Dist(Now[J], Last[J])) : Leap;
				}
				Last = Now;
				WasSeen = IsSeen;
			}
			Longest = FMath::Max(Longest, Clock);
			Places += ItsPlaces;
			OnRoofs += ItsRoofs;
			if (ItsRoofs > 0.12 * ItsPlaces) { Worst += std::string(" ") + TCHAR_TO_UTF8(*From.Name) + ">" + TCHAR_TO_UTF8(*Map.Data.Regions[To].Name); }
			Check(Clock < 60.0, "an army never arrives", From.Name);
			Check(Leap < 3.2 * FVector::Dist2D(Start, End) * Frame + 14.0, "somebody leaps on the road", From.Name, Leap);
			Check(FVector::Dist2D(Army->GetActorLocation(), End) < 0.5, "the flag is not where it goes", From.Name);
			Check(!Army->HasWalkers(), "walkers are left over", From.Name);
			Check(IsTight(Map, Map.WorldToMap(End)) || (Army->Troops && Army->Troops->IsVisible()), "nobody stands there after the march", From.Name);
		}
		std::printf("%d marches of %.0f models each: begun in %.2f ms (%.2f at most), %.3f ms a frame (%.3f at most), the longest %.1f s\n", Marched,
			static_cast<double>(Walkers) / FMath::Max(Marched, 1), 1e3 * Begun / FMath::Max(Marched, 1), 1e3 * WorstBegun, 1e3 * Walked / FMath::Max(Frames, 1), 1e3 * WorstFrame, Longest);
		const double Driven = static_cast<double>(Through) / FMath::Max<long long>(Pairs, 1), Roofs = static_cast<double>(OnRoofs) / FMath::Max<long long>(Places, 1);
		std::printf("vehicles in one another %.2f %% of the time, somebody over a town's houses %.2f %%; most of it over them:%s\n", 100.0 * Driven, 100.0 * Roofs, Worst.empty() ? " none" : Worst.c_str());
		Check(Marched < 50 || Driven < 0.02, "vehicles drive through one another", FString(), 100.0 * Driven);
		Check(Marched < 50 || Roofs < 0.02, "armies march over the roofs of towns", FString(), 100.0 * Roofs);
	}
}
#endif

int main(int Count, char** Words)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	GProjectDir = PROJECT;
	GContentDir = GProjectDir + "Content/";
	for (int K = 1; K < Count; ++K)
	{
		GCommandLine += std::string(Words[K]) + " ";
	}
	ACampaignMapActor* Map = OpenMap();
	const std::vector<AArmyPiece*> Armies = RaiseArmies(*Map, static_cast<int32>(Asked("Armies=", 1)));
#ifdef TROOPS
	if (AArmyPiece::InTheField())
	{
		const double Eye = Asked("Eye=", 3950.0);
		Map->LastAskedDistance = static_cast<float>(Eye);
		Map->LastAskedFocus = Map->MapToWorld(Map->Data.Width / 2.0, Map->Data.Height / 2.0, 0.0);
		LayRivers(*Map, Armies);
		FLaid Laid;
		LayAll(*Map, Armies, Laid);
		std::vector<double> Sorted = Laid.Seconds;
		std::sort(Sorted.begin(), Sorted.end());
		std::printf("%zu armies: %d things, %d left out, %d flags alone; %.0f points each, %zu at most\n", Armies.size(), Laid.Things, Laid.Unseen, Laid.Alone,
			static_cast<double>(Laid.Points) / Armies.size(), Laid.MostPoints);
		std::printf("planned in %.3f ms, laid in %.2f ms in the middle, %.2f at the 95th of 100, %.2f at most\n", 1e3 * Laid.Planned / Armies.size(),
			1e3 * Sorted[Sorted.size() / 2], 1e3 * Sorted[Sorted.size() * 95 / 100], 1e3 * Sorted.back());
		std::printf("drawn this much larger from high up:");
		for (const auto& [Size, Many] : Laid.Sizes)
		{
			std::printf("  %.2f x %d", Size / 100.0, Many);
		}
		std::printf("\nfrom %.1f under the ground to %.1f over it (a tank is some 35 high)\n", -Laid.Lowest, Laid.Highest);
		Check(Laid.Lowest > -40.0 && Laid.Highest < 120.0, "somebody floats, or is buried", FString(), Laid.Lowest);
		Check(Laid.MostPoints < 18000, "an army of too many points", FString(), static_cast<double>(Laid.MostPoints));
		Stand();
		March(*Map, Armies, static_cast<size_t>(Asked("Step=", 5)), Eye);
		std::printf("%d checks, %d faults\n", Checks, Faults);
		return Faults ? 1 : 0;
	}
#endif
	SumUp(Armies);
	return Faults ? 1 : 0;
}
