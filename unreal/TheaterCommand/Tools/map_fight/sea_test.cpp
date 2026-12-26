// Battles at sea on every sea of the game's own maps, and in its harbours, staged, moved, drawn and told by the game's own code
// (Campaign/CampaignSeaFights.cpp, CampaignFights.cpp), between fleets that its own ShowFleets lays, compiled against the
// stand-ins of Tools/true_armies. In every frame each ship lies in the water, clear of the land, whole, and nobody jumps; whoever
// fires has a turret that bears; his colours fly over his line and theirs over theirs, and no other ship of theirs is on the
// table; at the end nothing is left behind and every fleet that is left lies where it should.
// Usage: sea_test [-Seed=1] [-TheaterWorld [-TheaterFar]] [-Eye=2600] [-Every=1] [-Only=name of a sea or port] [-Say]
#include "fight_scene.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSeaFights.h"
#include "Campaign/CampaignSounds.h"

#include <chrono>

int32 Heard = 0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) { ++Heard; }
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) { ++Heard; }

// (what else its fleets' laying calls, which has no part in this)
void ACampaignMapActor::LayWakes(int32) {}
void ACampaignMapActor::BuildGunLines() {}

namespace Sea = TheaterMapSeaFight;

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterTrueFight -TheaterTrueShips -TheaterFleetBerths -TheaterFleetHeading -TheaterShipsSail ";
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	const double Eye = Asked("Eye=", 2600.0);
	const int32 Every = std::max(1, static_cast<int32>(Asked("Every=", 1.0)));
	const bool bSay = FParse::Param(FCommandLine::Get(), TEXT("Say"));
	ACampaignMapActor* Map = LayMap(Eye);
	if (!Map) { return 2; }
	UWorld* World = Map->W;
	const FCampaignMapData& Data = Map->Data;
	static UMaterialInstanceDynamic Foam;
	Map->WakeInk = &Foam;
	Map->LaceWakeInk = &Foam;
	auto Parts = [&]()
	{
		int32 Many = 0;
		for (const UActorComponent* Part : Map->Comps) { Many += Part->bGone ? 0 : 1; }
		return Many;
	};
	const int32 Bare = Parts();
	FRandomStream Luck(static_cast<int32>(Asked("Seed=", 1.0)));
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("Only="), Only);
	Map->CrowdFriends = { TEXT("UK"), TEXT("USA"), TEXT("FRA") };
	Map->GunFoes = { TEXT("GER"), TEXT("ITA"), TEXT("JAP") };
	TArray<FString> Ours, Foes;
	for (const FString& Tag : Map->CrowdFriends) { if (Data.FindNation(Tag)) { Ours.Add(Tag); } }
	for (const FString& Tag : Map->GunFoes) { if (Data.FindNation(Tag)) { Foes.Add(Tag); } }
	struct FPlaceOf { int32 Zone, Port; };
	std::vector<FPlaceOf> Places;
	for (int32 K = 0; K < Data.Seas.Num(); ++K) { Places.push_back({ K, INDEX_NONE }); }
	for (const FCampaignRegion& Region : Data.Regions)
	{
		if (!Region.bPort || !IsCoast(*Map, Region)) { continue; }
		int32 Near = INDEX_NONE;
		double Least = 1e18;
		for (int32 K = 0; K < Data.Seas.Num(); ++K)
		{
			const double Off = FMath::Square(Map->NearX(Data.Seas[K].Center.X, Region.Center.X) - Region.Center.X) + FMath::Square(Data.Seas[K].Center.Y - Region.Center.Y);
			if (Off < Least) { Least = Off; Near = K; }
		}
		if (Near != INDEX_NONE) { Places.push_back({ Near, Region.Id }); }
	}
	int32 Tried = 0, Seen = 0, Harbours = 0, HarboursSeen = 0, MostHeard = 0, Ships = 0, Lost = 0, Marks = 0;
	int32 AtRest = 0;
	std::vector<double> StageMs, MoveMs, Ready, Metres, Wides, Lumps, Tops, Tells, Lasts, Edges, Offs;
	std::string Without;
	World->Now = 100.0;
	int32 NextId = 1;
	for (size_t P = 0; P < Places.size(); ++P)
	{
		const FPlaceOf Place = Places[P];
		const std::string Here = Place.Port == INDEX_NONE ? std::string(*Data.Seas[Place.Zone].Name) : std::string("harbour of ") + *Data.Regions[Place.Port].Name;
		if (!Only.IsEmpty() ? Here.find(*Only) == std::string::npos : P % static_cast<size_t>(Every) != 0) { continue; }
		const bool bHarbour = Place.Port != INDEX_NONE;
		++Tried;
		Harbours += bHarbour ? 1 : 0;
		// ---- Who lies there.
		FCampaignView View;
		View.Human = Ours[0];
		View.Turn = 1;
		auto Raise = [&](const FString& Nation, bool bPort, int32 Zone)
		{
			FViewFleet Fleet;
			Fleet.Id = NextId++;
			Fleet.Nation = Nation;
			Fleet.Zone = Zone;
			Fleet.Base = bPort ? Place.Port : INDEX_NONE;
			Fleet.Stance = bPort ? TEXT("port") : TEXT("patrol");
			Fleet.Battleships = Luck.RandHelper(4);
			Fleet.Carriers = Luck.RandHelper(3) == 0 ? 1 : 0;
			Fleet.Cruisers = Luck.RandHelper(6);
			Fleet.Destroyers = Luck.RandHelper(12);
			Fleet.Submarines = Luck.RandHelper(3) == 0 ? 6 : 0;
			if (Fleet.Battleships + Fleet.Carriers + Fleet.Cruisers + Fleet.Destroyers == 0) { Fleet.Destroyers = 4; }
			View.Fleets.Add(Fleet);
			return Fleet.Id;
		};
		FMapSeaAsk Ask;
		Ask.Zone = Place.Zone;
		Ask.Own = Raise(Ours[Luck.RandHelper(Ours.Num())], false, Place.Zone);
		Ask.Target = Raise(Foes[Luck.RandHelper(Foes.Num())], bHarbour, Place.Zone);
		if (P % 3 == 1) { Raise(Ours[Luck.RandHelper(Ours.Num())], false, Place.Zone); }
		if (P % 4 == 2) { Raise(Foes[Luck.RandHelper(Foes.Num())], bHarbour, Place.Zone); }
		const int32 Stands = P % 5 == 3 ? Raise(TEXT("SWE"), false, Place.Zone) : INDEX_NONE; // (one that has no part in it)
		if (P % 6 == 5 && !bHarbour)
		{
			FViewFleet& Known = View.Fleets[1]; // (known only from a report)
			Known.bReport = true;
			Known.SizeWord = P % 12 == 5 ? TEXT("A fleet") : TEXT("A few ships");
			Known.Battleships = Known.Carriers = Known.Cruisers = Known.Destroyers = Known.Submarines = 0;
		}
		const bool bUnder = P % 17 == 16; // (submarines alone: nothing to be seen)
		if (bUnder) { FViewFleet& Boats = View.Fleets[1]; Boats.bReport = false; Boats.Battleships = Boats.Carriers = Boats.Cruisers = Boats.Destroyers = 0; Boats.Submarines = 9; if (View.Fleets.Num() > 2) { View.Fleets.SetNum(2); } }
		Map->ShowFleets(View);
		for (int32 F = 0; F < View.Fleets.Num(); ++F)
		{
			const AArmyPiece* Piece = Map->FindFleetPiece(View.Fleets[F].Id);
			Check(Piece && !Piece->IsHidden() && !Piece->IsMarching(), "a fleet is not laid", Here);
		}
		// ---- Who goes down.
		const bool bWon = Luck.RandHelper(2) == 0;
		FCampaignView After = View;
		After.Turn = 1;
		for (int32 F = 0; F < 2 && !bUnder; ++F)
		{
			FViewFleet& Fleet = After.Fleets[F];
			const double Share = (F == 1) == bWon ? Luck.FRandRange(0.1f, 1.0f) : Luck.FRandRange(0.0f, 0.3f);
			auto Sink = [&](int32& Of, const TCHAR* Class)
			{
				const int32 Down = FMath::Min(Of, FMath::RoundToInt32(Share * Of));
				if (Down <= 0) { return; }
				FSinking Sunk;
				Sunk.Zone = Place.Zone;
				Sunk.Nation = Fleet.Nation;
				Sunk.Class = Class;
				Sunk.Count = Down;
				Ask.Sinkings.Add(Sunk);
				Of -= Down;
			};
			Sink(Fleet.Battleships, TEXT("bb"));
			Sink(Fleet.Carriers, TEXT("cv"));
			Sink(Fleet.Cruisers, TEXT("ca"));
			Sink(Fleet.Destroyers, TEXT("dd"));
			if (Fleet.bReport && F == 1) { FSinking Sunk; Sunk.Zone = Place.Zone; Sunk.Nation = Fleet.Nation; Sunk.Class = TEXT("ca"); Sunk.Count = 1 + static_cast<int32>(P % 3); Ask.Sinkings.Add(Sunk); }
		}
		if (!bHarbour && bWon && P % 2 == 0) { After.Fleets[1].Zone = (Place.Zone + 1) % Data.Seas.Num(); } // (the beaten fleet has gone off to another sea)
		if (After.Fleets[1].Ships() == 0 && !After.Fleets[1].bReport) { After.Fleets.RemoveAt(1); } // (it is no more)
		Map->LastAskedFocus = Map->FindFleetPiece(Ask.Target)->GetRestLocation();
		const auto Before0 = std::chrono::steady_clock::now();
		const bool bSeen = Map->StageSeaFight(Ask);
		StageMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Before0).count());
		Check(!bUnder || !bSeen, "a battle of submarines is seen", Here);
		if (!bSeen)
		{
			Check(!Map->SeaFight.IsValid(), "a battle that is not seen is kept", Here);
			if (!bUnder) { Without += std::string(Without.empty() ? "" : ", ") + Here; }
			continue;
		}
		++Seen;
		HarboursSeen += bHarbour ? 1 : 0;
		TSharedPtr<FTheaterSeaFight> Kept = Map->SeaFight;
		FTheaterSeaFight& Now = *Kept;
		const Sea::FPlan& Plan = Now.Plan;
		Ships += static_cast<int32>(Plan.Ships.size());
		Metres.push_back(Now.Metre);
		Wides.push_back(Now.Wide);
		Tells.push_back(Sea::ToldAt(Plan));
		Lasts.push_back(Plan.Until);
		Offs.push_back(FVector::Dist2D(Now.Middle, bHarbour ? Map->FindFleetPiece(Ask.Target)->GetRestLocation() : Map->MapToWorld(Data.Seas[Place.Zone].Center.X, Data.Seas[Place.Zone].Center.Y)) / Map->UnitScale);
		if (bSay) { std::printf("%s: %d ships, %.2f a metre, %.0f wide, %.0f off, heads %.0f, told %.1f, over %.1f\n", Here.c_str(), static_cast<int>(Plan.Ships.size()), Now.Metre, Now.Wide, Offs.back(), Now.Room.Heads, Tells.back(), Plan.Until); }
		Check(!Map->IsFightDecided() && !Map->IsFightBegun(), "a battle is decided as it begins", Here);
		FVector EyeMiddle;
		double EyeWide = 0.0;
		Check(Map->FightSeen(EyeMiddle, EyeWide) && EyeMiddle.Equals(Map->BesideEye(Now.Middle), 0.01) && EyeWide > 100.0, "the eye is not told where the battle is", Here);
		Check(!Now.Fleets.Contains(Stands), "a neutral fleet fights", Here);
		std::vector<FVector> Last(Plan.Ships.size());
		std::vector<bool> Was(Plan.Ships.size(), false);
		std::map<int32, FVector> Flags;
		std::set<int32> FlagSeen;
		bool bOverLines = false;
		const double Began = World->Now, TellAt = P % 11 == 7 ? 1.2 : P % 11 == 8 ? 0.0 : 99.0;
		const bool bGrabs = P % 13 == 4, bEnds = P % 13 == 9;
		bool bTold = false, bCut = false;
		double ToldAt = -1.0, Top = 0.0, AllLumps = 0.0, Edge = 0.0;
		int32 Drawn = 0;
		Heard = 0;
		for (int32 Frame = 0; World->Now < Began + 40.0; ++Frame)
		{
			const double Step = 1.0 / 20.0;
			World->Now += Step;
			const auto Clock = std::chrono::steady_clock::now();
			Map->UpdateFights();
			MoveMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Clock).count());
			if (!Map->SeaFight.IsValid()) { break; }
			if (!Now.bReady)
			{
				Check(Frame < 30, "its ships take too long to be made", Here);
				if (TellAt == 0.0 && Frame == 2)
				{
					// (a key pressed before anything of it has been seen)
					Map->TellSeaFight();
					Check(!Map->SeaFight.IsValid(), "a battle told before it is seen goes on", Here);
					bTold = bCut = true;
					break;
				}
				continue;
			}
			const double Time = World->Now - Now.Began;
			if (Ready.size() < static_cast<size_t>(Seen)) { Ready.push_back(World->Now - Began); for (const auto& Hull : Now.Hulls) { Check(Hull.bThere, "a ship is not there", Here); } }
			if (!bTold && (Map->IsFightDecided() || (TellAt > 0.0 && Time > TellAt)))
			{
				bTold = true;
				ToldAt = World->Now;
				Check(TellAt < 50.0 || std::fabs(Time - Sea::ToldAt(Plan)) < 0.06, "a battle is told at the wrong moment", Here + ": " + std::to_string(Time));
				Map->TellSeaFight();
				Map->ShowFleets(After);
				Check(Map->IsFightDecided() && !Map->FightSeen(EyeMiddle, EyeWide), "a battle that was told waits still", Here);
			}
			if (bTold && bEnds && Time > 7.0) { Map->EndFights(); bCut = true; Check(!Map->SeaFight.IsValid(), "a battle goes on under another war", Here); break; }
			if (bTold && bGrabs && Time > 7.0 && Time < 7.0 + Step)
			{
				AArmyPiece* Piece = Map->FindFleetPiece(Ask.Own);
				if (Piece)
				{
					Piece->Carry(Piece->GetRestLocation() + FVector(50.0, 0.0, 20.0));
					Map->UpdateFights();
					Check(!Now.Fleets.Contains(Ask.Own) && !Piece->IsHidden() && Piece->Body->IsVisible() && !Piece->bFighting, "a fleet taken up by hand is not itself again", Here);
				}
			}
			// ---- The ships.
			for (int32 K = 0; K < Now.Hulls.Num(); ++K)
			{
				const auto& Hull = Now.Hulls[K];
				const auto& She = Plan.Ships[static_cast<size_t>(K)];
				if (!Hull.bThere) { continue; }
				FVector At, Front, Side, Up;
				const Sea::FPose Pose = Now.Lies(K, Time, true, At, Front, Side, Up);
				Check(Hull.Hull.Get() && Hull.Hull.Get()->IsVisible() == !Pose.bGone && (!Hull.Guns.Get() || Hull.Guns.Get()->IsVisible() == !Pose.bGone), "a ship is not seen as she should be", Here + " at " + std::to_string(Time));
				if (Pose.bGone) { Was[static_cast<size_t>(K)] = false; continue; }
				Check(Whole(At) && std::fabs(Front.Size() - 1.0) < 1e-6 && std::fabs(Up.Size() - 1.0) < 1e-6 && std::fabs(Side.Size() - 1.0) < 1e-6, "a ship is nowhere", Here);
				const FVector Bow = Hull.Hull.Get()->GetComponentTransform().TransformPosition(FVector(-1.0, 0.0, 0.0)) - Hull.Hull.Get()->GetComponentLocation();
				Check(FVector::DotProduct(Bow.GetSafeNormal(), Front) > 0.9999, "a hull does not point her way", Here);
				const FVector Masts = Hull.Hull.Get()->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, 1.0)) - Hull.Hull.Get()->GetComponentLocation();
				Check(FVector::DotProduct(Masts.GetSafeNormal(), Up) > 0.9999, "a hull does not stand as she lies", Here);
				if (Time < She.LostAt) { Check(Up.Z > 0.96, "a ship that is not lost lies over too far", Here + ": " + std::to_string(Up.Z)); }
				const FVector Level = FVector(Front.X, Front.Y, 0.0).GetSafeNormal(), Right(-Level.Y, Level.X, 0.0);
				if (Frame % 4 == 0)
				{
					for (const double Along : { -0.5, 0.0, 0.5 })
					{
						for (const double Hand : { -0.5, 0.5 })
						{
							const FVector2D On = Map->WorldToMap(At + Level * (Along * She.Long * Now.Metre) + Right * (Hand * She.Beam * Now.Metre));
							Check(Map->GroundAt(On.X, On.Y) <= 0.0f, "a ship is aground", Here + " at " + std::to_string(Time) + ": " + std::to_string(Map->GroundAt(On.X, On.Y)));
						}
					}
				}
				if (Was[static_cast<size_t>(K)]) { Check(FVector::Dist2D(At, Last[static_cast<size_t>(K)]) / Now.Metre / Step < 22.0, "a ship jumps", Here + " at " + std::to_string(Time)); }
				Last[static_cast<size_t>(K)] = At;
				Was[static_cast<size_t>(K)] = true;
				if (Time < Sea::ToldAt(Plan))
				{
					// (the eye as ACampaignPlayerController::EyeToFight sets it: 42 degrees across, wide screen)
					const double Zoom = FMath::Clamp(std::log(std::max(Now.Wide * 1.25 / 0.592, 800.0) / 750.0) / std::log(40.0), 0.12, 0.36), Far = 750.0 * std::pow(40.0, Zoom), Down = (40.0 + 34.0 * std::pow(Zoom, 0.85)) / 57.29578;
					for (const double Along : { -0.5, 0.5 })
					{
						const FVector Off = At + Level * (Along * She.Long * Now.Metre) - Now.Middle;
						const double Deep = Far + Off.X * std::cos(Down), Across = std::fabs(Off.Y) / (0.3839 * Deep), Rises = std::fabs(Off.X * std::sin(Down) / (0.2159 * Deep));
						Edge = std::max(Edge, std::max(Across, Rises));
						Check(Across < 1.0 && Rises < 0.95, "a ship is not in the picture", Here + " at " + std::to_string(Time) + ": " + std::to_string(Across) + " across, " + std::to_string(Rises) + " up");
					}
				}
			}
			// ---- The fleets' pieces.
			for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : Map->FleetPieces)
			{
				const AArmyPiece* Piece = Pair.Value;
				if (!Now.Fleets.Contains(Pair.Key)) { Check(!Piece->IsHidden() && Piece->Body->IsVisible(), "a fleet that does not fight is put away", Here); continue; }
				Check(Time < Plan.HomeAt, "a fleet does not come home", Here + " at " + std::to_string(Time));
				Check(!Piece->IsMarching(), "a fleet that fights sails off", Here);
				bool bShips = Piece->Body && Piece->Body->IsVisible();
				for (const auto& Part : Piece->Hulls) { bShips |= Part && Part->IsVisible(); }
				if (Time < Sea::Gathers)
				{
					Check(bShips && !Piece->bFighting && !Piece->IsHidden(), "a fleet is gone before the smoke hides it", Here + " at " + std::to_string(Time));
					continue;
				}
				Check(!bShips && Piece->bFighting, "a fleet that fights is on the table still", Here + " at " + std::to_string(Time));
				const bool bFlag = (Pair.Key == Now.Flags[0] || Pair.Key == Now.Flags[1]) && !Piece->IsAtAnchor();
				Check(Piece->IsHidden() == !bFlag, "a flag is not where it should be", Here);
				if (bFlag)
				{
					bool bOver = false, bAfloat = false; // (over one that stays afloat, if any does)
					for (int32 K = 0; K < Now.Hulls.Num(); ++K) { bOver |= Plan.Ships[static_cast<size_t>(K)].Side == (Pair.Key == Now.Flags[0] ? 0 : 1) && Was[static_cast<size_t>(K)] && FVector::Dist2D(Piece->GetActorLocation(), Piece->Shown(Last[static_cast<size_t>(K)])) < 1.0; bAfloat |= Plan.Ships[static_cast<size_t>(K)].Side == (Pair.Key == Now.Flags[0] ? 0 : 1) && !Plan.Ships[static_cast<size_t>(K)].bLost; }
					Check(bOver || Time < Sea::Gathers + Sea::Glides + 0.06 || Time > Plan.HomeAt - Sea::Glides - 0.06 || !bAfloat, "a flag flies over nobody", Here + " at " + std::to_string(Time));
					FVector& Flew = Flags[Pair.Key];
					// (it goes over with the smoke, and does not leap: but home to another sea it does)
					if (FlagSeen.count(Pair.Key) && Time < Plan.HomeAt - Sea::Glides) { Check(FVector::Dist2D(Flew, Piece->GetActorLocation()) < 0.25 * Now.Wide || FVector::Dist2D(Piece->GetRestLocation(), Now.Middle) > 2.0 * Now.Wide, "a flag leaps", Here + " at " + std::to_string(Time) + ": " + std::to_string(FVector::Dist2D(Flew, Piece->GetActorLocation()) / Now.Wide)); }
					Flew = Piece->GetActorLocation();
					FlagSeen.insert(Pair.Key);
				}
			}
			// ---- And as they change places, all of it is hidden: smoke over every ship that comes and every one that goes.
			for (const double Swap : { Sea::Gathers, Plan.HomeAt })
			{
				if (std::fabs(Time - Swap) > 0.06) { continue; }
				const bool bGoesHome = Swap > 1.0;
				auto Covered = [&](const FVector& Spot) { for (const auto& Bank : Now.Banks) { if (std::fabs(Bank.From + Sea::Gathers - Swap) < 1e-6 && FVector::Dist2D(Bank.Middle, Spot) < 0.35 * Bank.Long) { return true; } } return false; };
				for (int32 K = 0; K < Now.Hulls.Num(); ++K)
				{
					const auto& She = Plan.Ships[static_cast<size_t>(K)];
					if (!Now.Hulls[K].bThere || (bGoesHome && She.bLost)) { continue; }
					FVector At, Front, Side, Up;
					Now.Lies(K, Swap, false, At, Front, Side, Up);
					Check(Covered(At), "a ship comes or goes in plain sight", Here + " at " + std::to_string(Time));
					bOverLines = true;
				}
				for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : Map->FleetPieces)
				{
					const bool bIts = Now.Fleets.Contains(Pair.Key) || Now.Returned.Contains(Pair.Key);
					if (!bIts || Pair.Value->IsMarching() || Pair.Value->IsSelfInHand() || FVector::Dist2D(Pair.Value->GetRestLocation(), Now.Middle) > 2.4 * Now.Wide) { continue; }
					TArray<AArmyPiece::FShipLies> Lying;
					Pair.Value->ShipsAtRest(Lying);
					for (const auto& Each : Lying) { Check(Covered(Each.Middle) && Each.Long > 0.0, "a resting ship comes or goes in plain sight", Here + " at " + std::to_string(Time)); ++AtRest; }
				}
			}
			// ---- All that is drawn of it.
			double Many = 0.0;
			const double U = Map->UnitScale;
			auto Sound = [&](const FVector& At, double Radius, double Alpha, const char* What) { Many += 1.0; Check(Whole(At) && std::isfinite(Radius) && Radius > 0.0 && Radius < 40.0 * U && Alpha >= 0.0 && Alpha <= 1.5, What, Here + ": " + std::to_string(Radius / U) + " units, " + std::to_string(Alpha)); };
			auto NewHeap = [&](const FVector& At) { Check(Whole(At), "a heap is nowhere", Here); };
			auto Lump = [&](const FVector& At, double Radius, const FLinearColor&, float Alpha, double Worn, uint32) { Sound(At, Radius, Alpha, "a billow is nowhere"); Check(Worn >= 0.0 && Worn <= 1.0, "a billow is older than old", Here); };
			auto Tongue = [&](const FVector& At, double Broad, double High, double, int32, float Strength) { Sound(At, Broad + High, Strength, "a flame is nowhere"); };
			auto Blaze = [&](const FVector& At, int32, double Size, float Strength) { Many += 5.0; Sound(At, Size, Strength, "a fire is nowhere"); };
			auto Fume = [&](const FVector& At, int32, double Size, const TheaterMapSmoke::FPlume& Plume, float Strength, double, float) { Many += Plume.Count - 1; Sound(At, Size, Strength, "a smoke is nowhere"); };
			auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { Sound(At, Radius, Strength, "a light is nowhere"); };
			auto Shade = [&](const FVector& At, double Radius, float Alpha) { Sound(At, Radius, Alpha, "a shadow is nowhere"); };
			auto Streak = [&](const FVector& At, const FVector& Way, double Long, double Wide, const FLinearColor&, float Alpha) { Sound(At, Long + Wide, Alpha, "a streak is nowhere"); Check(std::fabs(Way.Size() - 1.0) < 1e-3, "a flame has no way", Here); };
			FRaidBrush Brush{ NewHeap, Lump, Tongue, Blaze, Fume, Light, Shade, Streak, Streak };
			Brush.Now = World->Now;
			Brush.Distance = Eye;
			Brush.Focus = Map->BesideEye(Now.Middle);
			Brush.Downwind = FVector(0.25, 0.9, 0.0).GetSafeNormal();
			Map->DrawFights(Brush);
			Top = std::max(Top, Many);
			AllLumps += Many;
			++Drawn;
		}
		// ---- Whoever fired could.
		for (const Sea::FSalvo& Salvo : Plan.Salvos)
		{
			int32 Fire = 0;
			double Bear = 0.0;
			const auto& Hull = Now.Hulls[Salvo.Ship];
			if (!Hull.bThere) { continue; }
			for (int32 T = 0; T < Hull.Turrets.Num(); ++T) { Fire += Now.Bears(Salvo.Ship, T, Salvo.At, Bear) ? 1 : 0; }
			++Marks;
			Check(Fire > 0, "a salvo comes from no gun", Here + ": " + std::to_string(Salvo.Ship) + " at " + std::to_string(Salvo.At));
		}
		for (const auto& She : Plan.Ships) { Lost += She.bLost ? 1 : 0; }
		if (!bCut) { Lumps.push_back(AllLumps / std::max(Drawn, 1)); Tops.push_back(Top); Edges.push_back(Edge); }
		Check(bCut || bOverLines, "its ships were not looked at as they came", Here);
		Check(bTold, "a battle is never told", Here);
		Check(!Map->SeaFight.IsValid(), "a battle that is over is kept", Here);
		if (!bTold || TellAt == 0.0) { Map->ShowFleets(After); }
		MostHeard = FMath::Max(MostHeard, Heard);
		Check(Heard <= 5 + static_cast<int32>(Plan.Hits.size()) && Heard <= 16, "a battle is a drum roll", Here + ": " + std::to_string(Heard) + " sounds");
		Check(Parts() == Bare, "something is left behind", Here + ": " + std::to_string(Parts() - Bare));
		for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : Map->FleetPieces)
		{
			AArmyPiece* Piece = Pair.Value;
			bool bShips = Piece->Body && Piece->Body->IsVisible() && (!Piece->WakeBody || Piece->WakeBody->IsVisible());
			for (const auto& Part : Piece->Hulls) { bShips &= Part && Part->IsVisible(); }
			Check(!Piece->IsHidden() && bShips && !Piece->bFighting, "a fleet is not back on the table", Here);
			if (!Piece->IsMarching() && !Piece->IsSelfInHand()) { Check(Piece->GetActorLocation().Equals(Piece->Shown(Piece->HomeLocation()), 0.01), "a fleet is not back where it lies", Here); }
		}
		(void)ToldAt;
	}
	std::printf("%d battles asked for (%d in harbours), %d seen (%d in harbours); none at: %s\n", Tried, Harbours, Seen, HarboursSeen, Without.substr(0, 900).c_str());
	std::printf("%.1f ships each, %d of them lost; a metre is %.2f to %.2f units of the world (half %.2f); %.0f to %.0f units wide, half under %.0f; %.0f from the place asked for, at most %.0f; the last ship %.2f of the way to the picture's edge\n", double(Ships) / std::max(Seen, 1), Lost, Middle(Metres, 0.0), Middle(Metres, 1.0),
		Middle(Metres, 0.5), Middle(Wides, 0.0), Middle(Wides, 1.0), Middle(Wides, 0.5), Middle(Offs, 0.5), Middle(Offs, 1.0), Middle(Edges, 1.0));
	std::printf("%d times a ship of a resting fleet was looked for in the smoke\n", AtRest);
	std::printf("told after %.1f to %.1f seconds, over after %.1f to %.1f; %d salvos, each from a gun that bears\n", Middle(Tells, 0.0), Middle(Tells, 1.0), Middle(Lasts, 0.0), Middle(Lasts, 1.0), Marks);
	std::printf("set out in %.1f ms, at most %.1f; its ships are there after %.2f s, at most %.2f; moved in %.2f ms, at most %.1f; drawn with %.0f puffs a frame (half the battles), at most %.0f (half under %.0f); at most %d sounds\n", Middle(StageMs, 0.5), Middle(StageMs, 1.0),
		Middle(Ready, 0.5), Middle(Ready, 1.0), Middle(MoveMs, 0.5), Middle(MoveMs, 1.0), Middle(Lumps, 0.5), Middle(Tops, 1.0), Middle(Tops, 0.5), MostHeard);
	for (const auto& [Fault, Many] : Said) { std::printf("  %d times %s\n", Many, Fault.c_str()); }
	Check(UProceduralMeshComponent::Refused == 0, "a mesh is to change without its points: the engine does nothing", std::to_string(UProceduralMeshComponent::Refused));
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
