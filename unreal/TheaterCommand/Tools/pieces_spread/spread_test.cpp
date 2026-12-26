// Plays months of an invented war on two tables beside each other, with the game's own laying of its armies and fleets
// (ACampaignMapActor::ShowArmies and ShowFleets): one makes every piece in the frame that lays the war, the other lets those
// that nobody sees wait (tc.Speed.PiecesSpread, Campaign/CampaignPiecesSpread.cpp). The eye goes about over both, pans, climbs,
// drops and jumps. In every frame, as the picture is taken: no piece that owes its model has a point in the picture, and every
// piece that owes none is its twin on the other table to the last point, in its shape, its place, its lettering, its shadows
// and all that the map asks of it. With SPREAD left out it is an older version's laying: it only sums up what stands there.
// Usage: spread_test [-TheaterTrueArmies] [-TheaterWorld] [-Months=24] [-Frames=90] [-Seed=1] [-Share=3] [-Keep] [-Corps=130] [-Fleets=18] [-Sums]
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/TheaterSpeed.h"
#include "GameFramework/PlayerController.h"

#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

// (What the laying calls and this test does not look at.)
void ACampaignMapActor::BuildGunLines() {}
void ACampaignMapActor::LayWakes(int32) {}
#if __has_include("Campaign/CampaignFights.h") // (nobody fights here: Tools/map_fight does)
void ACampaignMapActor::TellFights(TMap<int32, FVector>&, TMap<int32, double>&, TSet<int32>&) {}
void ACampaignMapActor::RetreatFromFights(const FCampaignView&, TArray<FCorpsMove>&) {}
#endif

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
			if (Said[Fault]++ < 4)
			{
				std::printf("  FAULT: %s: %s\n", Fault, Where.c_str());
			}
		}
	}

	double Asked(const char* Name, double Else)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Name, Value) ? std::atof(*Value) : Else;
	}

	uint64 Mixed(uint64 Sum, const void* From, size_t Bytes)
	{
		for (const uint8* At = static_cast<const uint8*>(From); Bytes >= 8; At += 8, Bytes -= 8, From = At)
		{
			uint64 Word;
			std::memcpy(&Word, At, 8);
			Sum = (Sum ^ Word) * 1099511628211ull;
			Sum ^= Sum >> 29;
		}
		for (const uint8* At = static_cast<const uint8*>(From); Bytes > 0; ++At, --Bytes)
		{
			Sum = (Sum ^ *At) * 1099511628211ull;
		}
		return Sum;
	}
	template <class T> uint64 With(uint64 Sum, const T& Value) { return Mixed(Sum, &Value, sizeof Value); }
	uint64 With(uint64 Sum, const FVector& V) { return With(With(With(Sum, double(V.X)), double(V.Y)), double(V.Z)); }
	uint64 With(uint64 Sum, const FQuat& Q) { return With(With(With(With(Sum, double(Q.X)), double(Q.Y)), double(Q.Z)), double(Q.W)); }
	uint64 With(uint64 Sum, const FString& S) { return Mixed(Sum, *S, S.Len()); }
	constexpr uint64 Nought = 1469598103934665603ull;

	/** The points, colours and corners of one of a mesh's sections in one number: counted once, and again where its points have been moved. */
	uint64 ShapeOf(const UProceduralMeshComponent* Mesh, int32 Section)
	{
		struct FKnown
		{
			int32 Changes = -1;
			std::vector<uint64> Sums;
		};
		static std::unordered_map<const void*, FKnown> All;
		FKnown& Known = All[Mesh];
		if (Known.Changes != Mesh->Changes || Known.Sums.size() != static_cast<size_t>(Mesh->Sec.Num()))
		{
			Known.Changes = Mesh->Changes;
			Known.Sums.clear();
			for (const auto& Each : Mesh->Sec)
			{
				uint64 Sum = Nought;
				for (const auto& Point : Each.ProcVertexBuffer)
				{
					Sum = With(With(Sum, Point.Position), Point.Normal);
					Sum = With(With(With(Sum, double(Point.UV0.X)), double(Point.UV0.Y)), Point.Color.R + 256 * (Point.Color.G + 256 * (Point.Color.B + 256ll * Point.Color.A)));
				}
				Sum = Mixed(Sum, Each.ProcIndexBuffer.GetData(), 4 * Each.ProcIndexBuffer.Num());
				Known.Sums.push_back(With(Sum, int64(Each.ProcVertexBuffer.Num())));
			}
		}
		return Known.Sums[Section];
	}

	UMaterialInstanceDynamic FoamPaint; // (what the wakes are painted with, to tell them by)

	/** What is the map's to lay beside a piece: its camp and its troops, right whether or not the piece itself waits. */
	bool IsLaidByMap(const AArmyPiece* Piece, const UActorComponent* Part)
	{
		bool bIs = Part == static_cast<const UActorComponent*>(Piece->Camp.Get());
#ifdef SPREAD
		for (const auto* Laid : { &Piece->Troops, &Piece->FineTroops, &Piece->TroopGround, &Piece->TroopRing })
		{
			bIs |= Part == static_cast<const UActorComponent*>(Laid->Get());
		}
		for (const auto& Walker : Piece->Walkers)
		{
			bIs |= Part == static_cast<const UActorComponent*>(Walker.Get());
		}
#endif
		return bIs;
	}

	/**
	 * Each thing a piece is made of, as it stands in the world: shape, place, whether it shows, shadow, paint, words. A
	 * hand-built model counts section by section, each with its own paint and whatever mesh it lies in: a fleet's wake may
	 * lie in the mesh of its ships or beside it (tc.Speed.KeepShips), and foam, being see-through, throws no shadow in either.
	 */
	std::vector<uint64> PartsOf(const AArmyPiece* Piece, bool bOwnToo, std::map<uint64, std::string>* OutSaid = nullptr)
	{
		std::vector<uint64> Parts;
		for (const UActorComponent* Part : Piece->Comps)
		{
			const auto* Scene = dynamic_cast<const USceneComponent*>(Part);
			if (Part->bGone || !Scene || (!bOwnToo && !IsLaidByMap(Piece, Part)))
			{
				continue;
			}
			const FTransform Stands = Scene->World();
			auto Add = [&](uint64 Sum, const std::string& Name, int32 Shade)
			{
				Parts.push_back(Sum);
				if (OutSaid)
				{
					char Line[240];
					std::snprintf(Line, sizeof Line, "%s at %.2f %.2f %.2f, size %.3f, turned %.3f %.3f %.3f, seen %d hidden %d, shade %d", Name.c_str(), Stands.T.X, Stands.T.Y, Stands.T.Z, Stands.S.X, Stands.Q.X, Stands.Q.Y, Stands.Q.Z,
						int(Scene->bSeen), int(Scene->bHiddenInGame), Shade);
					(*OutSaid)[Sum] = Line;
				}
			};
			const uint64 Placed = With(With(With(With(Nought, Stands.T), Stands.Q), Stands.S), int32(Scene->bSeen + 2 * Scene->bHiddenInGame + 4 * Part->bRegistered));
			if (const auto* Mesh = dynamic_cast<const UProceduralMeshComponent*>(Part))
			{
				for (int32 K = 0; K < Mesh->Sec.Num(); ++K)
				{
					if (Mesh->Sec[K].ProcVertexBuffer.Num() == 0)
					{
						continue;
					}
					const UMaterialInterface* Ink = Mesh->Inks.IsValidIndex(K) ? static_cast<const UMaterialInterface*>(Mesh->Inks[K]) : nullptr;
					const bool bFoam = Ink == static_cast<const UMaterialInterface*>(&FoamPaint);
					const int32 Shade = bFoam ? 0 : int32(Mesh->bShade);
					const uint64 Sum = With(With(With(With(Placed, ShapeOf(Mesh, K)), int32(Mesh->Sec[K].bSectionVisible)), Shade), int32(bFoam ? 2 : Ink ? 1 : 0));
					Add(Sum, Part->Named.S + (bFoam ? "'s foam " : " ") + std::to_string(K) + (Mesh->Sec[K].bSectionVisible ? "" : " (left out)"), Shade);
				}
				continue;
			}
			uint64 Sum = With(Placed, FString(Part->Named.S));
			const auto* Drawn = dynamic_cast<const UPrimitiveComponent*>(Part);
			if (Drawn)
			{
				Sum = With(Sum, int32(Drawn->bShade));
				for (const UMaterialInterface* Ink : Drawn->Inks)
				{
					Sum = With(Sum, Ink != nullptr);
				}
			}
			if (const auto* Words = dynamic_cast<const UTextRenderComponent*>(Part))
			{
				Sum = With(With(With(Sum, Words->Words.S), Words->Size), Words->Ink.R + 256 * (Words->Ink.G + 256 * Words->Ink.B));
			}
			Add(Sum, Part->Named.S, Drawn ? int(Drawn->bShade) : -1);
		}
		std::sort(Parts.begin(), Parts.end());
		return Parts;
	}

	/** What two pieces that should be twins differ in. */
	void SayUnlike(const AArmyPiece* Old, const AArmyPiece* New, bool bOwnToo)
	{
		static int32 Told = 0;
		if (++Told > 6)
		{
			return;
		}
		std::map<uint64, std::string> Was, Is;
		PartsOf(Old, bOwnToo, &Was);
		PartsOf(New, bOwnToo, &Is);
		for (const auto& [Sum, Line] : Was)
		{
			if (!Is.count(Sum))
			{
				std::printf("    all at once: %s\n", Line.c_str());
			}
		}
		for (const auto& [Sum, Line] : Is)
		{
			if (!Was.count(Sum))
			{
				std::printf("    spread:      %s\n", Line.c_str());
			}
		}
	}

	/** What the map asks of a piece whether or not it waits; and what only a made one can say. */
	uint64 AnswersOf(const AArmyPiece* Piece, bool bMade)
	{
		uint64 Sum = With(With(With(Nought, Piece->GetRestLocation()), Piece->GetActorLocation()), Piece->GetActorScale3D());
		Sum = With(With(With(Sum, Piece->BaseRadius), Piece->LiftHeight), Piece->GetActorQuat());
		Sum = With(With(With(Sum, Piece->RegionId), Piece->Men), Piece->GetNationTag());
		Sum = With(With(With(Sum, Piece->bCamp ? Piece->GetCampFire() : FVector()), Piece->CampStage), Piece->CampFigure);
		Sum = With(With(With(With(With(Sum, Piece->IsHidden()), Piece->bMarching), Piece->bSailing), Piece->bAtAnchor), Piece->bCastsShadows);
		Sum = With(With(With(Sum, Piece->StandardScale), Piece->StandardTilt), Piece->bTicks);
		for (const FViewCorps& Unit : Piece->GetCorps())
		{
			Sum = With(With(Sum, Unit.Id), Unit.Men);
		}
		if (bMade)
		{
			Sum = With(With(With(Sum, Piece->PoleFoot), Piece->PoleTop), Piece->BodyTop);
			Sum = With(With(With(Sum, Piece->StandardFoot), Piece->StandardHangs), Piece->bHasWake);
			for (const FVector& Point : Piece->WakeLaid)
			{
				Sum = With(Sum, Point);
			}
			Sum = With(With(With(Sum, Piece->bWakeBent), Piece->bHasWake ? Piece->WakeReach : 0.0), Piece->Hulls.Num());
			for (const auto& Ride : Piece->HullRides)
			{
				Sum = With(With(With(With(With(Sum, Ride.Middle), Ride.HeelAngle), Ride.HeelRate), Ride.Phase), Ride.Long + 1000.0 * Ride.Class);
			}
			for (const auto& Funnel : Piece->Funnels)
			{
				Sum = With(With(With(Sum, Funnel.Top), Funnel.Ship), Funnel.Long);
			}
		}
		return Sum;
	}

	struct FTable
	{
		ACampaignMapActor* Map = nullptr;
		APlayerCameraManager* Camera = nullptr;
		double Share = 0.0;
		bool bKeep = false; // (tc.Speed.KeepShips)
		double Laid = 0.0, After = 0.0, WorstAfter = 0.0; // ms in the frames that lay the war, and most in one that follows
		int64 MadeAtOnce = 0, MadeAfter = 0, WorstAtOnce = 0;
	};

	FTable OpenTable(double Share)
	{
		static UMaterialInstanceDynamic Paint;
		FTable Table;
		Table.Share = Share;
		ACampaignMapActor* Map = Table.Map = new ACampaignMapActor;
		Map->W = new UWorld;
		Map->W->Viewer = new APlayerController;
		Map->W->Viewer->PlayerCameraManager = Table.Camera = new APlayerCameraManager;
		Table.Camera->Lens = 42.0f;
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
		Map->WakeInk = &FoamPaint;
		Map->TreeClearingsKept.SetNum(Data.Regions.Num());
		return Table;
	}

	/** An invented war, and what a month does to it: much what a month of the game's own does to the pieces. */
	struct FWar
	{
		FRandomStream Luck;
		FCampaignView View;
		TArray<FCorpsMove> Marches;
		int32 NextId = 1;

		explicit FWar(int32 Seed) : Luck(Seed) {}
		bool Chance(double Share) { return Luck.GetFraction() < Share; }
		int32 Any(int32 Many) { return Luck.RandHelper(Many); }

		void Dress(FViewCorps& Unit)
		{
			static const char* Arms[] = { "inf", "inf", "arm", "mot", "cav", "mtn", "art", "eng", "fort" };
			if (Unit.Kind.IsEmpty())
			{
				Unit.Kind = Arms[Any(9)];
				Unit.Elite = Unit.Kind == TEXT("arm") && Chance(0.2) ? TEXT("heavy") : TEXT("");
			}
			Unit.Men = 1000 * (12 + Any(60));
			Unit.Divisions = 1 + Any(5);
			Unit.Strength = 0.3f + 0.7f * Luck.GetFraction();
			Unit.bSupplied = Chance(0.9);
			Unit.Posture = Chance(0.35) ? TEXT("dig") : TEXT("stand");
			Unit.bDug = Unit.Posture == TEXT("dig") && Chance(0.8);
			Unit.Works = Unit.bDug ? 1.0f * Any(4) : -1.0f;
			Unit.bWorksDone = Unit.Works >= 3.0f;
			Unit.Rest = Unit.Nation == View.Human ? 0.4f + 0.6f * Luck.GetFraction() : -1.0f;
			Unit.bResting = Unit.Rest >= 0.0f && Chance(0.5);
			Unit.bDim = Unit.Nation != View.Human && Chance(0.1);
			Unit.bReported = !Unit.bDim && Unit.Nation != View.Human && Chance(0.05);
			Unit.bReady = Chance(0.05);
			Unit.Nickname = Chance(0.1) ? TEXT("The Old Guard") : TEXT("");
			if (Unit.Honours.Num() < 4 && Chance(0.05))
			{
				Unit.Honours.Add(FHonourRibbon());
			}
		}

		void Raise(const FCampaignMapData& Data, int32 Many)
		{
			for (; Many > 0; --Many)
			{
				FViewCorps Unit;
				Unit.Id = NextId++;
				Unit.Region = Any(Data.Regions.Num());
				Unit.Nation = Data.Regions[Unit.Region].Owner;
				Unit.Name = TEXT("Corps");
				Dress(Unit);
				View.Corps.Add(Unit);
			}
		}

		void Refit(const FCampaignMapData& Data, FViewFleet& Fleet)
		{
			static const char* Doing[] = { "patrol", "raid", "port", "port", "escort", "hunt" };
			// (Mostly a fleet keeps the kinds of ship it has, and only their numbers and what it is about change.)
			const bool bSameKinds = Fleet.Ships() > 0 && Chance(0.7);
			for (int32* Kind : { &Fleet.Battleships, &Fleet.Carriers, &Fleet.Cruisers, &Fleet.Destroyers, &Fleet.Submarines })
			{
				const int32 Many = Any(9);
				*Kind = bSameKinds ? (*Kind > 0 ? 1 + Many : 0) : Chance(0.6) ? Many : 0;
			}
			Fleet.Destroyers += Fleet.Ships() == 0 ? 1 : 0;
			Fleet.Stance = Chance(0.5) ? Fleet.Stance : FString(Doing[Any(6)]);
			Fleet.Zone = Any(Data.Seas.Num());
			Fleet.bReport = Fleet.Nation != View.Human && Chance(0.15);
			Fleet.SizeWord = Fleet.bReport ? TEXT("A squadron") : TEXT("");
		}

		void Open(const FCampaignMapData& Data, int32 Corps, int32 Fleets, int32 Wings)
		{
			View.Human = TEXT("GER");
			View.Allied.Add(TEXT("ITA"));
			View.Turn = 1;
			View.DugFull = 3;
			View.bNickFlags = true;
			View.RegionHolder.SetNum(Data.Regions.Num());
			for (const FCampaignRegion& Region : Data.Regions)
			{
				View.RegionHolder[Region.Id] = Region.Owner;
			}
			for (const char* Own : { "GER", "ITA", "JAP" })
			{
				for (const char* Foe : { "UK", "FRA", "SOV", "POL", "USA" })
				{
					View.Wars.Add(FString(Own));
					View.Wars.Add(FString(Foe));
				}
			}
			Raise(Data, Corps);
			TArray<int32> Ports;
			for (const FCampaignRegion& Region : Data.Regions)
			{
				if (Region.bPort)
				{
					Ports.Add(Region.Id);
				}
			}
			for (int32 K = 0; K < Fleets; ++K)
			{
				FViewFleet Fleet;
				Fleet.Id = 1000 + K;
				Fleet.Base = Ports[Any(Ports.Num())];
				Fleet.Nation = Data.Regions[Fleet.Base].Owner;
				Refit(Data, Fleet);
				View.Fleets.Add(Fleet);
			}
			for (int32 K = 0; K < Wings; ++K)
			{
				FViewAirFleet Wing;
				Wing.Id = 2000 + K;
				Wing.Base = Any(Data.Regions.Num());
				Wing.Nation = Data.Regions[Wing.Base].Owner;
				Wing.Fighters = 50 * (1 + Any(8));
				Wing.Bombers = 50 * Any(8);
				View.AirFleets.Add(Wing);
			}
		}

		void Month(const FCampaignMapData& Data)
		{
			++View.Turn;
			Marches.Reset();
			for (int32 K = View.Corps.Num() - 1; K >= 0; --K)
			{
				FViewCorps& Unit = View.Corps[K];
				if (Chance(0.03))
				{
					View.Corps.RemoveAt(K);
					continue;
				}
				if (Chance(0.35))
				{
					Dress(Unit);
				}
				const auto& Beside = Data.Regions[Unit.Region].Neighbors;
				if (Beside.Num() > 0 && Chance(0.2))
				{
					FCorpsMove March;
					March.CorpsId = Unit.Id;
					for (int32 Steps = 1 + Any(3); Steps > 0; --Steps)
					{
						const auto& On = Data.Regions[Unit.Region].Neighbors;
						Unit.Region = On.Num() > 0 ? On[Any(On.Num())] : Unit.Region;
						March.Path.Add(Unit.Region);
					}
					Marches.Add(March);
				}
			}
			Raise(Data, 1 + View.Corps.Num() / 30);
			for (FViewFleet& Fleet : View.Fleets)
			{
				if (Chance(0.4))
				{
					Refit(Data, Fleet);
				}
			}
			for (FViewAirFleet& Wing : View.AirFleets)
			{
				Wing.Fighters += Chance(0.3) ? 50 : 0;
			}
			View.Glimpsed.Reset();
			for (int32 K = 0; K < Data.Regions.Num() / 12; ++K)
			{
				View.Glimpsed.Add(Any(Data.Regions.Num()));
			}
		}
	};

	/** The player's eye, as CampaignCameraPawn.cpp moves it. */
	struct FEye
	{
		FVector Focus, Target;
		double Zoom = 0.45, TargetZoom = 0.45, Yaw = 0.0, TargetYaw = 0.0, Tilt = 0.0;
		double Distance() const { return 750.0 * std::pow(40.0, Zoom); }
		double Pitch() const { return FMath::Clamp(FMath::Lerp(-40.0, -74.0, std::pow(Zoom, 0.85)) + Tilt, -88.0, -22.0); }
		void Go(double Seconds)
		{
			const double Way = FMath::Clamp(9.0 * Seconds, 0.0, 1.0);
			Focus = Focus + (Target - Focus) * Way;
			Zoom += (TargetZoom - Zoom) * Way;
			Yaw += (TargetYaw - Yaw) * Way;
		}
	};

	std::string NameOf(const AArmyPiece* Piece)
	{
		return std::string(*Piece->GetNationTag()) + (Piece->What == 1 ? " fleet " : Piece->What == 2 ? " air fleet " : " army ") + std::to_string(Piece->What == 1 ? Piece->Fleet.Id : Piece->What == 2 ? Piece->Wing.Id : Piece->RegionId);
	}

	/** (The stand-ins keep what is taken away; its points go, or a long war fills the machine.) */
	void ClearAway(const FTable& Table)
	{
		for (AActor* Actor : Table.Map->W->Actors)
		{
			for (UActorComponent* Part : Actor->Comps)
			{
				if (auto* Mesh = Part->bGone || Actor->bGone ? dynamic_cast<UProceduralMeshComponent*>(Part) : nullptr)
				{
					Mesh->Sec = {};
				}
			}
		}
	}

	std::vector<AArmyPiece*> Standing(const FTable& Table)
	{
		std::vector<AArmyPiece*> All;
		for (AActor* Actor : Table.Map->W->Actors)
		{
			AArmyPiece* Piece = dynamic_cast<AArmyPiece*>(Actor);
			if (Piece && !Piece->bGone)
			{
				All.push_back(Piece);
			}
		}
		return All;
	}

	/** How far the furthest point of any piece lay from its foot, and whose it was. */
	struct FFurthest
	{
		double Far = 0.0;
		std::string Whose;
	};

	/** Whether any of some points of what a piece is made of lies in a picture that wide. (Every few: a ship has thousands.) */
	bool IsInPicture(const AArmyPiece* Piece, const APlayerCameraManager* Camera, double Aspect, FFurthest& Furthest)
	{
		const FQuat Looks(Camera->Looks);
		// (as the engine frames it: the lens's width is that of a picture 16 by 9, and a wider window shows more to its sides)
		const double Up = std::tan(FMath::DegreesToRadians(0.5 * Camera->Lens)) * 9.0 / 16.0, Side = Up * Aspect;
		bool bIn = false;
		const UActorComponent* Looked = nullptr;
		auto Look = [&](const FVector& At)
		{
			const FVector To = Looks.UnrotateVector(At - Camera->From);
			bIn |= To.X > 0.0 && std::fabs(To.Y) < Side * To.X && std::fabs(To.Z) < Up * To.X;
			const double Far = FVector::Dist(At, Piece->GetActorLocation());
			if (Far > Furthest.Far)
			{
				Furthest = FFurthest{ Far, NameOf(Piece) + "'s " + Looked->Named.S };
			}
		};
		for (const UActorComponent* Part : Piece->Comps)
		{
			if (Part->bGone || IsLaidByMap(Piece, Part))
			{
				continue;
			}
			Looked = Part;
			if (const auto* Mesh = dynamic_cast<const UProceduralMeshComponent*>(Part))
			{
				const FTransform Stands = Mesh->World();
				for (const auto& Section : Mesh->Sec)
				{
					for (int32 K = 0; K < Section.ProcVertexBuffer.Num(); K += Section.ProcVertexBuffer.Num() > 400 ? 97 : 1)
					{
						Look(Stands.TransformPosition(Section.ProcVertexBuffer[K].Position));
					}
				}
			}
			else if (const auto* Words = dynamic_cast<const UTextRenderComponent*>(Part))
			{
				const double Wide = 0.5 * Words->GetTextLocalSize().Y;
				Look(Words->World().TransformPosition(FVector(0.0, Wide, 0.0)));
				Look(Words->World().TransformPosition(FVector(0.0, -Wide, 0.0)));
			}
		}
		return bIn;
	}

	struct FSeen
	{
		std::unordered_map<const AArmyPiece*, const void*> Bodies; // what each piece wore as last looked at
		std::unordered_map<const AArmyPiece*, std::string> Of; // and what a fleet was then built of
		int64 Kept = 0; // fleets made again whose ships stayed
		int64 Made(const FTable& Table)
		{
			int64 Many = 0;
			std::unordered_map<const AArmyPiece*, const void*> Now;
			for (const AArmyPiece* Piece : Standing(Table))
			{
				const void* Body = Piece->Body.Get();
				const auto Had = Bodies.find(Piece);
				Many += Body && (Had == Bodies.end() || Had->second != Body) ? 1 : 0;
#ifdef SPREAD
				if (Piece->What == 1)
				{
					std::string& Was = Of[Piece];
					Kept += Had != Bodies.end() && Had->second == Body && Was != *Piece->BuiltOf ? 1 : 0;
					Was = *Piece->BuiltOf;
				}
#endif
				Now[Piece] = Body;
			}
			Bodies = std::move(Now);
			return Many;
		}
	};
}

#ifdef SPREAD
/**
 * Torn foam (tc.Map.TrueShips) lies on the water: a fleet on a straight course, and each point of her wake reads the foam's
 * picture where the water under it says, however far she has run. Come to rest she reads it as she was built; and the foam of
 * before the row is read as it always was.
 */
static void TornFoam(const FTable& Table)
{
	const FVector2D Way(0.6, 0.8);
	TArray<FVector> At;
	TArray<FVector2D> Head;
	TArray<double> Ran;
	for (int32 K = 0; K <= 400; ++K)
	{
		Ran.Add(5.0 * K);
		Head.Add(Way);
		At.Add(FVector(Way.X * 5.0 * K, Way.Y * 5.0 * K, 0.0));
	}
	FViewFleet Fleet;
	Fleet.Id = 90001;
	Fleet.Nation = TEXT("GER");
	Fleet.Battleships = 2;
	Fleet.Cruisers = 3;
	Fleet.Destroyers = 6;
	Fleet.Stance = TEXT("patrol");
	for (const bool bTorn : { false, true })
	{
		TGuardValue<bool> Windy(FMiniatureMesh::bWindSea, true);
		TGuardValue<bool> Lace(FMiniatureMesh::bLaceWake, bTorn);
		for (const double Size : { 1.0, 1.7 })
		{
			AArmyPiece* Piece = Table.Map->GetWorld()->SpawnActor<AArmyPiece>(FVector::ZeroVector, FRotator(0.0f, 0.0f, 0.0f));
			Piece->SetActorScale3D(FVector(Size));
			Piece->SetFleet(Table.Map, *Table.Map->Data.FindNation(Fleet.Nation), Fleet);
			Check(Piece->bHasWake && Piece->WakeBody && Piece->WakeRead.Num() == (bTorn ? Piece->WakeLaid.Num() : 0), "a fleet at sea has no wake, or does not know how it reads its foam");
			if (!Piece->bHasWake || !Piece->WakeBody)
			{
				return;
			}
			const auto& Points = Piece->WakeBody->GetProcMeshSection(2)->ProcVertexBuffer;
			TArray<FVector2D> Built;
			for (const auto& Point : Points)
			{
				Built.Add(Point.UV0);
			}
			Piece->SailCourse(At, Head, Ran, 0.02, 0.0f);
			Piece->SetActorScale3D(FVector(Size));
			std::vector<double> First;
			for (const double Run : { 700.0, 711.0, 905.5, 1604.25 })
			{
				Piece->BendWake(Run, Way, 0.5);
				bool bLies = true, bNear = true, bAsBuilt = true;
				for (int32 K = 0; K < Points.Num(); ++K)
				{
					bAsBuilt = bAsBuilt && Points[K].UV0 == Built[K];
					if (!bTorn)
					{
						continue;
					}
					// (how far along her course the water under the point lies, and the place in the picture that it reads, brought to the same measure)
					const double Beam = Piece->WakeBeams[K] * Size, Round = 12.0 * Beam;
					const double There = Run + Points[K].Position.Y * Size, Reads = Points[K].UV0.X * Beam;
					const double Sum = There + Reads;
					if (First.size() < static_cast<size_t>(Points.Num()))
					{
						First.push_back(Sum);
						continue;
					}
					const double Off = std::remainder(Sum - First[static_cast<size_t>(K)], Round);
					bLies = bLies && std::fabs(Off) < 0.01;
					bNear = bNear && std::fabs(Points[K].UV0.X - Built[K].X) <= 12.0;
				}
				Check(bLies, "torn foam slides over the water as she sails");
				Check(bNear, "what the foam reads runs away");
				Check(bTorn || bAsBuilt, "the old foam is read another way than it was");
			}
			Piece->StraightenWake();
			bool bBack = true;
			for (int32 K = 0; K < Points.Num(); ++K)
			{
				bBack = bBack && Points[K].UV0 == Built[K];
			}
			Check(bBack, "come to rest, her wake is not read as it was built");
			Piece->Destroy();
		}
	}
}
#endif

int main(int ArgumentCount, char** Arguments)
{
	for (int K = 1; K < ArgumentCount; ++K)
	{
		GCommandLine += std::string(" ") + Arguments[K];
	}
	const int32 Months = static_cast<int32>(Asked("Months=", 24)), Frames = static_cast<int32>(Asked("Frames=", 90)), Seed = static_cast<int32>(Asked("Seed=", 1));
	const double Share = Asked("Share=", 3.0);
	const bool bSums = FParse::Param(FCommandLine::Get(), TEXT("Sums"));

	std::vector<FTable> Tables;
	Tables.push_back(OpenTable(0.0));
	if (!bSums)
	{
		Tables.push_back(OpenTable(Share));
		Tables[1].bKeep = FParse::Param(FCommandLine::Get(), TEXT("Keep"));
	}
	const FCampaignMapData& Data = Tables[0].Map->Data;
#ifdef SPREAD
	if (!bSums)
	{
		TornFoam(Tables[0]);
	}
#endif
	FWar War(Seed);
	War.Open(Data, static_cast<int32>(Asked("Corps=", Data.bWorld ? 260 : 130)), static_cast<int32>(Asked("Fleets=", Data.bWorld ? 34 : 18)), 10);
	FRandomStream Hand(Seed * 977 + 5);
	FEye Eye;
	auto Somewhere = [&]() -> FVector
	{
		const FCampaignRegion& Region = Data.Regions[Hand.RandHelper(Data.Regions.Num())];
		return Tables[0].Map->MapToWorld(Region.Center.X, Region.Center.Y);
	};
	Eye.Focus = Eye.Target = Somewhere();
	std::vector<FSeen> Seen(Tables.size());
	const double Seconds = 1.0 / 30.0;
	int64 Compared = 0, OwedSeenFrames = 0, LongestOwed = 0, Bent = 0;
	FFurthest Reach;

	for (int32 Month = 0; Month < Months; ++Month)
	{
		if (Month > 0)
		{
			War.Month(Data);
			for (const FTable& Table : Tables)
			{
				ClearAway(Table);
			}
		}
		int32 OwedFor = 0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const bool bLays = Frame == 0 || (Month % 5 == 4 && Frame == 2); // (now and then two months on each other's heels, while the first is still owed)
			if (Frame == 2 && bLays)
			{
				War.Month(Data);
			}
			// The eye: it rests, glides somewhere, climbs, drops, turns, or is somewhere else at once.
			if (Frame % 20 == 7)
			{
				switch (Hand.RandHelper(6))
				{
				case 0: Eye.Target = Somewhere(); break;
				case 1: Eye.TargetZoom = Hand.GetFraction(); break;
				case 2: Eye.Target = Somewhere(); Eye.TargetZoom = Hand.GetFraction(); break;
				case 3: Eye.TargetYaw = 360.0 * Hand.GetFraction() - 180.0; Eye.Tilt = 60.0 * Hand.GetFraction() - 30.0; break;
				case 4: Eye.Focus = Eye.Target = Somewhere(); Eye.Zoom = Eye.TargetZoom = 0.6 * Hand.GetFraction(); break;
				default: break;
				}
			}
			// (Taken in hand and pointed at from anywhere, as by a click on a list: any piece, now and then, for a few frames.)
			const int32 Taken = Hand.RandHelper(1 << 20);
			const int32 Pointed = Frame % 11 == 5 && War.View.Corps.Num() > 0 ? War.View.Corps[Hand.RandHelper(War.View.Corps.Num())].Region : Frame % 11 == 9 ? INDEX_NONE : -2;
			const double Distance = Eye.Distance(), Yaw = Eye.Yaw;
			const FVector Target = Eye.Target;
			const bool bTurf = Distance < (AArmyPiece::bFlockNear ? 4600.0 : 4200.0), bCamps = Distance < (AArmyPiece::bCampsNear ? 12500.0 : 12000.0);
			const bool bTurfTurns = bTurf != AArmyPiece::bFlockNear, bCampsTurn = bCamps != AArmyPiece::bCampsNear;
			const bool bShades = Distance < 6000.0;
			const float Growth = FMath::Clamp(static_cast<float>(Distance / 6000.0), 1.0f, 3.0f);
			const float Lean = static_cast<float>(FMath::Clamp((-Eye.Pitch() - 30.0) * 0.85, 0.0, 48.0) * FMath::SmoothStep(3000.0, 8500.0, Distance));
			AArmyPiece::bFlockNear = bTurf;
			AArmyPiece::bCampsNear = bCamps;
			Eye.Go(Seconds);
			for (size_t T = 0; T < Tables.size(); ++T)
			{
				FTable& Table = Tables[T];
				ACampaignMapActor& Map = *Table.Map;
				Map.W->Now += Seconds;
#ifdef SPREAD
				TheaterSpeed::PiecesSpreadNow = Table.Share;
				TheaterSpeed::bKeepShipsNow = Table.bKeep && Month % 7 != 3; // (off for a month, and on again)
				if (!bSums && T == 1 && Month % 7 == 6 && Frame >= 3)
				{
					TheaterSpeed::PiecesSpreadNow = 0.0; // (the switch turned off in the middle)
				}
#endif
				double Began = FPlatformTime::Seconds();
				if (bLays)
				{
					for (const AArmyPiece* Piece : Standing(Table))
					{
						Bent += Piece->bWakeBent ? 1 : 0;
					}
					Map.ShowArmies(War.View, War.Marches, nullptr);
				}
				// (as UpdateForCamera goes about the pieces)
				Map.LastAskedDistance = static_cast<float>(Distance);
				Map.LastAskedYaw = static_cast<float>(Yaw);
				Map.LastAskedFocus = Target;
				Map.bViewAsked = true;
#ifdef SPREAD
				Map.KeepPieces();
#endif
				if (Pointed != -2)
				{
					Map.HoveredRegion = Pointed;
					Map.ApplyCrowds();
				}
				if (Frame % 13 == 6 || Frame % 13 == 11 || bLays)
				{
					const std::vector<AArmyPiece*> All = Standing(Table);
					for (AArmyPiece* Piece : All)
					{
						Piece->SetSelected(false);
						Piece->SetHovered(false);
					}
					if (Frame % 13 == 6 && !bLays && !All.empty())
					{
						All[Taken % All.size()]->SetSelected(true);
						All[(Taken / 7) % All.size()]->SetHovered(true);
					}
				}
				Map.StandardGrowth = Growth;
				Map.StandardLean = Lean;
				Map.LastPieceYaw = static_cast<float>(Yaw);
				for (AArmyPiece* Piece : Standing(Table))
				{
					if (Piece->What == 0 && !Map.Pieces.Contains(Piece))
					{
						Piece->SetFlockShown(bTurf); // (on its way to join an army: the table leaves it as it was sent, and one sent unmade is made for the eye as it now is)
						continue;
					}
					Piece->LookFrom(Target.Y, Map.OverSeam());
					Piece->SetShadows(bShades);
					Piece->SetStandard(Growth, Lean);
					if (bTurfTurns)
					{
						Piece->SetFlockShown(bTurf);
					}
					if (bCampsTurn)
					{
						Piece->SetCampShown(bCamps);
					}
					Piece->SetEye(Distance, false);
					if (Piece->What == 1)
					{
						Piece->FaceTable(static_cast<float>(Yaw));
					}
					else
					{
						Piece->FaceEye(static_cast<float>(Yaw));
					}
				}
#ifdef SPREAD
				// (All that are due, so that no clock tells the two tables apart; and each at the very size it should have: ShowArmies
				// lays some of them itself, as many as a clock allows, and what stands within a hundredth of its size is let be.)
				Map.KeepTroops(Distance, Target, 1e9);
				Map.KeepTroops(Distance, Target, 1e9); // (the finer ones of those that had none at all)
				for (AArmyPiece* Piece : Standing(Table))
				{
					Piece->TroopsAt.W = -1.0;
					Piece->StandTroops(Piece->TroopsEye, true);
				}
#endif
				for (AArmyPiece* Piece : Standing(Table))
				{
					if (Piece->IsActorTickEnabled())
					{
						Piece->Tick(static_cast<float>(Seconds));
					}
				}
				// (the camera comes last, and the picture is taken from where it then stands)
				Table.Camera->Looks = FRotator(Eye.Pitch(), Eye.Yaw, 0.0);
				Table.Camera->From = Eye.Focus - Table.Camera->Looks.Vector() * Eye.Distance();
#ifdef SPREAD
				FWorldDelegates::OnWorldPostActorTick.Broadcast(Map.W, LEVELTICK_All, static_cast<float>(Seconds));
#endif
				const double Took = 1000.0 * (FPlatformTime::Seconds() - Began);
				const int64 Made = Seen[T].Made(Table);
				if (bLays)
				{
					Table.Laid += Took;
					Table.MadeAtOnce += Made;
					Table.WorstAtOnce = FMath::Max(Table.WorstAtOnce, Made);
				}
				else
				{
					Table.After += Took;
					Table.WorstAfter = FMath::Max(Table.WorstAfter, Took);
					Table.MadeAfter += Made;
				}
			}
			if (bSums)
			{
				continue;
			}
#ifdef SPREAD
			// The picture is taken.
			const std::vector<AArmyPiece*> Old = Standing(Tables[0]), New = Standing(Tables[1]);
			Check(Old.size() == New.size(), "not as many pieces on the two tables", std::to_string(Old.size()) + " and " + std::to_string(New.size()));
			bool bOwed = false;
			for (size_t K = 0; K < Old.size() && K < New.size(); ++K)
			{
				const std::string Name = "month " + std::to_string(Month) + ", frame " + std::to_string(Frame) + ", " + NameOf(Old[K]);
				Check(!Old[K]->IsOwed(), "a piece waits with the switch off", Name);
				Check(NameOf(Old[K]) == NameOf(New[K]), "another piece on the other table", Name + " and " + NameOf(New[K]));
				const bool bWaits = New[K]->IsOwed();
				bOwed |= bWaits;
				if (bWaits && !New[K]->IsHidden())
				{
					for (const double Aspect : { 1.6, 2.4 })
					{
						Check(!IsInPicture(Old[K], Tables[1].Camera, Aspect, Reach), "a piece in the picture has not its new model", Name);
						Check(!IsInPicture(New[K], Tables[1].Camera, Aspect, Reach), "an old model is in the picture", Name);
					}
				}
				if (Frame > 3 && Frame % 6 != 0 && Frame != Frames - 1)
				{
					continue;
				}
				++Compared;
				Check(AnswersOf(Old[K], !bWaits) == AnswersOf(New[K], !bWaits), bWaits ? "a piece that waits says something else to the map" : "a piece says something else to the map", Name);
				const bool bSame = PartsOf(Old[K], !bWaits) == PartsOf(New[K], !bWaits);
				Check(bSame, bWaits ? "camp or troops are not the same" : "not the same piece", Name);
				if (!bSame)
				{
					SayUnlike(Old[K], New[K], !bWaits);
				}
			}
			OwedFor = bOwed ? OwedFor + 1 : OwedFor;
			LongestOwed = FMath::Max(LongestOwed, static_cast<int64>(OwedFor));
#endif
		}
		if (bSums)
		{
			uint64 Sum = Nought;
			size_t Many = 0;
			for (const AArmyPiece* Piece : Standing(Tables[0]))
			{
				Sum = With(Sum, AnswersOf(Piece, true));
				for (const uint64 Part : PartsOf(Piece, true))
				{
					Sum = With(Sum, Part);
				}
				++Many;
			}
			std::printf("month %d: %zu pieces, sum %016llx\n", Month, Many, static_cast<unsigned long long>(Sum));
		}
	}
	if (!bSums)
	{
		const char* Names[] = { "the old way", "the new" };
		for (size_t T = 0; T < Tables.size(); ++T)
		{
			std::printf("%s: %.1f pieces made in a frame that lays a month (%lld at most), %.1f in the frames after it; that frame %.0f ms here, the longest after it %.0f; %.1f fleets a month kept their ships\n", Names[T],
				static_cast<double>(Tables[T].MadeAtOnce) / Months, static_cast<long long>(Tables[T].WorstAtOnce), static_cast<double>(Tables[T].MadeAfter) / Months, Tables[T].Laid / Months, Tables[T].WorstAfter,
				static_cast<double>(Seen[T].Kept) / Months);
		}
		std::printf("%lld times a piece beside its twin; a month's last piece made within %lld frames; no piece reaches further than %.0f from its foot (%s)\n", static_cast<long long>(Compared), static_cast<long long>(LongestOwed), Reach.Far, Reach.Whose.c_str());
		std::printf("%lld times a month was laid under a fleet in the middle of her way, her wake bent\n", static_cast<long long>(Bent));
		std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	}
	std::fflush(stdout);
	std::_Exit(Faults > 0 ? 1 : 0);
}
