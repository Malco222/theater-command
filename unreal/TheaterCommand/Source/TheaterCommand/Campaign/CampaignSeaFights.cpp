#include "Campaign/CampaignSeaFights.h"

#include <algorithm>
#include <vector>

#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/MapRaidNight.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueFight.) A FLEET'S ATTACK, SEEN AS A WAR FILM SHOWS IT. Campaign/MapSeaFight.h says who steams where, who
 * fires at whom and who is lost, in metres and seconds and without Unreal. This finds open water for it, makes its ships, moves
 * them, turns their turrets, and draws what is fired.
 *
 *   StageSeaFight  the player's fleet has been sent at another and the rules have fought it: before the map is shown the result.
 *                  False where there is nothing to be seen (submarines alone, no room between the shores): the old puffs, then.
 *   IsFightDecided, FightSeen, EndFights (CampaignFights.cpp) answer for this battle as for one on land.
 *   TellSeaFight   the result is laid on the table: the battle goes on to its end while the player does as he likes.
 *
 * The ships are the battle's own. The pieces of the fleets that fight keep their colours, which fly over the two lines, and their
 * ships are off the table until it is over (AArmyPiece::ShipsToFight). With the row off nothing here does anything.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarTrueFightSea(
		TEXT("tc.Map.TrueFightSea"), 1,
		TEXT("1: with tc.Map.TrueFight on, a fleet sent at another is seen fighting it: two lines of ships, salvos, columns of water, whoever is lost goes down. Needs tc.Map.TrueShips. 0: two puffs of smoke, as before."));

	namespace Sea = TheaterMapSeaFight;
	namespace Shape = TheaterMapRaid;

	const TCHAR* const KindOf[Sea::Classes] = { TEXT("Battleship"), TEXT("Carrier"), TEXT("Cruiser"), TEXT("Destroyer") };

	double ShortTurn(double Degrees)
	{
		return Degrees - 360.0 * FMath::RoundToDouble(Degrees / 360.0);
	}

	/** How large what a class fires and burns with is, in metres. (A battleship's guns throw flame forty metres out; and it is seen from over a mile up.) */
	struct FLoud { double Flame, Puff, Burst, Fire, Smoke, Deck; };
	const FLoud& LoudOf(int32 Class)
	{
		static const FLoud All[Sea::Classes] = { { 38.0, 15.0, 14.0, 17.0, 21.0, 11.0 }, { 0.0, 13.0, 12.0, 19.0, 22.0, 15.0 }, { 26.0, 10.5, 10.0, 13.0, 16.0, 8.5 }, { 17.0, 7.0, 7.5, 9.5, 11.5, 5.0 } };
		return All[FMath::Clamp(Class, 0, Sea::Classes - 1)];
	}
	constexpr double SmokeHangs = 4.4;  // seconds the smoke of a salvo hangs on the water
	constexpr double GunsApart = 1.9; // and so long at least from one salvo that is heard to the next
}

// ---------------------------------------------------------------- how a ship lies ----

double FTheaterSeaFight::RaisedAt(double Time)
{
	return 2.0 + 10.5 * Sea::Smooth(-0.6, Sea::Opens - 0.15, Time);
}

Sea::FPose FTheaterSeaFight::Lies(int32 Which, double Time, bool bRides, FVector& OutAt, FVector& OutFront, FVector& OutSide, FVector& OutUp) const
{
	const Sea::FShip& She = Plan.Ships[static_cast<size_t>(Which)];
	const Sea::FPose Pose = Sea::ShipAt(Plan, Which, Time);
	OutAt = Place(Pose.X, Pose.Y);
	OutAt.Z = Water - Pose.Under * Metre;
	const double Turn = FMath::DegreesToRadians(Pose.Turn);
	const FVector Heads = Ahead * FMath::Cos(Turn) + Across * FMath::Sin(Turn), Right(-Heads.Y, Heads.X, 0.0);
	double Nod = -Pose.Trim, Roll = Room.Hand * Pose.List;
	if (bRides)
	{
		// (she nods and rolls in the swell, a small one more than a large; lies over from her own guns; and rocks when she is struck)
		const double Own = 6.2832 * TheaterMapArmies::Throw(She.Own, 21u), Small = She.Class == Sea::Destroyer ? 1.0 : 0.45;
		Nod += 1.3 * Small * FMath::Sin(1.15 * Time + Own);
		Roll += 2.6 * Small * FMath::Sin(0.8 * Time + 1.7 * Own);
		const double FromEnemy = Room.Hand * (She.Side == 0 ? -1.0 : 1.0); // (over to her right is more)
		for (const Sea::FSalvo& Salvo : Plan.Salvos)
		{
			const double Age = Time - Salvo.At;
			if (Salvo.Ship == Which && Age > 0.0 && Age < 2.0) { Roll += 1.7 * FromEnemy * FMath::Sin(4.0 * Age) * FMath::Exp(-1.9 * Age); }
		}
		for (const Sea::FHit& Hit : Plan.Hits)
		{
			const double Age = Time - Hit.At;
			if (Hit.Ship == Which && Age > 0.0 && Age < 4.0) { Roll += (Hit.bMortal ? 6.5 : 3.2) * FromEnemy * FMath::Sin(2.7 * Age) * FMath::Exp(-1.1 * Age); }
		}
	}
	Nod = FMath::DegreesToRadians(Nod);
	Roll = FMath::DegreesToRadians(Roll);
	OutFront = Heads * FMath::Cos(Nod) + FVector(0.0, 0.0, FMath::Sin(Nod));
	const FVector Level = FVector::CrossProduct(OutFront, Right);
	OutUp = Level * FMath::Cos(Roll) + Right * FMath::Sin(Roll);
	OutSide = FVector::CrossProduct(OutUp, OutFront);
	return Pose;
}

bool FTheaterSeaFight::Bears(int32 Which, int32 Turret, double Time, double& OutBears) const
{
	const FHull& Hull = Hulls[Which];
	const double Rest = Hull.Parts->Turrets[Turret].bAft ? 180.0 : 0.0, OutAt = Hull.Turrets[Turret].OutAt;
	const double Wants = ShortTurn(Room.Hand * Sea::GunsAt(Plan, Which, FMath::Min(Time, OutAt)) - Rest);
	const double Swings = FMiniatureMesh::FTrueShip::Swings;
	OutBears = Rest + FMath::Clamp(Wants, -Swings, Swings);
	return Time < OutAt && FMath::Abs(Wants) < Swings + 3.0;
}

// ---------------------------------------------------------------- setting one out ----

bool ACampaignMapActor::TrueSeaFightsAsked()
{
	return TrueFightAsked() && FMiniatureMesh::TrueShipsWanted() && CVarTrueFightSea.GetValueOnGameThread() != 0;
}

bool ACampaignMapActor::StageSeaFight(const FMapSeaAsk& Ask)
{
	UWorld* World = GetWorld();
	if (!TrueSeaFightsAsked() || !World || !Data.Seas.IsValidIndex(Ask.Zone) || !TakeBillows())
	{
		return false;
	}
	AArmyPiece* Own = FindFleetPiece(Ask.Own);
	AArmyPiece* Target = FindFleetPiece(Ask.Target);
	if (!Own || !Target || Own == Target)
	{
		return false;
	}
	THEATER_SPEED_SCOPE(StageSeaFight);
	// ---- Who is there, by the rules' own reckoning (fleetattack.ts): at sea every fleet of either side that patrols that sea, in
	// harbour every fleet of theirs in it. Submarines fight in no such battle.
	const FViewFleet& Theirs = Target->GetFleet();
	const bool bHarbour = Theirs.Stance == TEXT("port");
	auto IsFriend = [&](const FString& Tag) { return Tag == Own->GetNationTag() || (CrowdFriends.Contains(Tag) && Tag != Target->GetNationTag()); };
	auto IsFoe = [&](const FString& Tag) { return Tag == Target->GetNationTag() || (GunFoes.Contains(Tag) && !IsFriend(Tag)); };
	TArray<const AArmyPiece*> There[2];
	There[0].Add(Own);
	There[1].Add(Target);
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : FleetPieces)
	{
		const AArmyPiece* Piece = Pair.Value;
		if (!Piece || Piece == Own || Piece == Target)
		{
			continue;
		}
		const FViewFleet& Fleet = Piece->GetFleet();
		const bool bWithThem = bHarbour ? Fleet.Stance == TEXT("port") && Fleet.Base == Theirs.Base : Fleet.Stance == TEXT("patrol") && Fleet.Zone == Ask.Zone;
		if (bWithThem && IsFoe(Fleet.Nation)) { There[1].Add(Piece); }
		if (!bHarbour && Fleet.Stance == TEXT("patrol") && Fleet.Zone == Ask.Zone && IsFriend(Fleet.Nation)) { There[0].Add(Piece); }
	}
	TSharedPtr<FTheaterSeaFight> MadeFight = MakeShared<FTheaterSeaFight>();
	FTheaterSeaFight& Now = *MadeFight;
	Sea::FForce Force[2];
	TArray<FString> Whose[2][Sea::Classes], WhoseLost[2][Sea::Classes];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const AArmyPiece* Piece : There[Side])
		{
			const FViewFleet& Fleet = Piece->GetFleet();
			Now.Fleets.Add(Fleet.Id);
			int32 Many[Sea::Classes] = { Fleet.Battleships, Fleet.Carriers, Fleet.Cruisers, Fleet.Destroyers };
			if (Fleet.bReport)
			{
				// (a fleet nobody has counted: as many as its size in words says, carriers.ts sizeWord)
				const int32 Size = Fleet.SizeWord == TEXT("A few ships") ? 1 : Fleet.SizeWord == TEXT("A small fleet") ? 2 : Fleet.SizeWord == TEXT("Submarines") ? 0 : 3;
				Many[Sea::Battleship] = FMath::Max(Size - 1, 0);
				Many[Sea::Carrier] = 0;
				Many[Sea::Cruiser] = Size == 0 ? 0 : 2 * Size - 1;
				Many[Sea::Destroyer] = 3 * Size;
			}
			for (int32 Class = 0; Class < Sea::Classes; ++Class)
			{
				Force[Side].Has[static_cast<size_t>(Class)] += Many[Class];
				for (int32 K = 0; K < FMath::Min(Many[Class], 8); ++K) { Whose[Side][Class].Add(Fleet.Nation); }
			}
		}
	}
	for (const FSinking& Sunk : Ask.Sinkings)
	{
		const int32 Class = Sunk.Class == TEXT("bb") ? Sea::Battleship : Sunk.Class == TEXT("cv") ? Sea::Carrier : Sunk.Class == TEXT("ca") ? Sea::Cruiser : Sunk.Class == TEXT("dd") ? Sea::Destroyer : INDEX_NONE;
		if (Class == INDEX_NONE)
		{
			continue;
		}
		const int32 Side = IsFriend(Sunk.Nation) ? 0 : 1;
		Force[Side].Lost[static_cast<size_t>(Class)] += Sunk.Count;
		for (int32 K = 0; K < FMath::Min(Sunk.Count, 8); ++K)
		{
			WhoseLost[Side][Class].Add(Sunk.Nation);
			const int32 Hers = Whose[Side][Class].IndexOfByKey(Sunk.Nation);
			if (Hers != INDEX_NONE) { Whose[Side][Class].RemoveAt(Hers); }
		}
	}
	for (Sea::FForce& Each : Force)
	{
		for (size_t Class = 0; Class < Each.Has.size(); ++Class) { Each.Has[Class] = FMath::Max(Each.Has[Class], Each.Lost[Class]); }
	}
	// ---- Open water for it: near the middle of that sea, or off the harbour they lie in; fewer ships where there is less of it.
	Now.Zone = Ask.Zone;
	Now.bTheyLie = bHarbour;
	Now.Seed = static_cast<uint32>(Ask.Own * 131 + Ask.Target * 37 + Ask.Zone * 17 + (FightsStaged++) * 7919 + 5);
	const FVector2D Asked = bHarbour ? WorldToMap(Target->GetRestLocation()) : Data.Seas[Ask.Zone].Center;
	const double Reach = bHarbour ? 70.0 : 100.0;
	TArray<FVector> Rounds; // (what else it keeps clear of: rocks the ground's grid has lost, and the fleets that are not in it)
	for (const TArray<FVector2D>& Coast : Data.Land)
	{
		// (a land under a dozen units across, as the fleets' berths know them: ShowFleets)
		if (Coast.Num() < 3 || FMath::Abs(NearX(Coast[0].X, Asked.X) - Asked.X) > Reach + 90.0 || FMath::Abs(Coast[0].Y - Asked.Y) > Reach + 90.0)
		{
			continue;
		}
		FVector2D Low = Coast[0], High = Coast[0];
		for (const FVector2D& Corner : Coast)
		{
			Low = FVector2D(FMath::Min(Low.X, Corner.X), FMath::Min(Low.Y, Corner.Y));
			High = FVector2D(FMath::Max(High.X, Corner.X), FMath::Max(High.Y, Corner.Y));
		}
		if (FMath::Max(High.X - Low.X, High.Y - Low.Y) < 12.0)
		{
			Rounds.Add(FVector(NearX(0.5 * (Low.X + High.X), Asked.X), 0.5 * (Low.Y + High.Y), 0.5 * FVector2D::Distance(Low, High)));
		}
	}
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : FleetPieces)
	{
		if (Pair.Value && !Now.Fleets.Contains(Pair.Key))
		{
			const FVector2D At = WorldToMap(Pair.Value->GetRestLocation());
			Rounds.Add(FVector(NearX(At.X, Asked.X), At.Y, Pair.Value->IsAtAnchor() ? 3.0 : 9.0));
		}
	}
	// (How far the nearest shore is from a place at sea, as the fleets' berths ask it: ShowFleets.)
	auto ShoreOff = [this, &Rounds](double AskedX, double AskedY) -> double
	{
		double Off = TNumericLimits<double>::Max();
		for (const FVector& Round : Rounds)
		{
			Off = FMath::Min(Off, FMath::Sqrt(FMath::Square(Round.X - AskedX) + FMath::Square(Round.Y - AskedY)) - Round.Z);
		}
		const double ShoreX = WrapX(AskedX);
		const bool bOnChart = ShoreX >= 0.0 && AskedY >= 0.0 && ShoreX <= Data.Width && AskedY <= Data.Height;
		const double ChartEdge = FMath::Min(FMath::Min(ShoreX, Data.Width - ShoreX), FMath::Min(AskedY, Data.Height - AskedY));
		if (!Data.bWorld)
		{
			return bOnChart ? FMath::Min3(-static_cast<double>(Terrain.ShoreAt(ShoreX, AskedY)), ChartEdge, Off) : 0.0;
		}
		const double Coarse = WorldTerrain.NX > 0 ? -static_cast<double>(WorldTerrain.ShoreAt(ShoreX, AskedY)) - 0.5 * WorldTerrain.Cell : 0.0;
		const double Here = bOnChart ? FMath::Min(-static_cast<double>(Terrain.ShoreAt(ShoreX, AskedY)), FMath::Max(Coarse, ChartEdge)) : Coarse;
		return FMath::Min3(Here, Off, FMath::Min(AskedY - Data.WorldMinY, Data.WorldMinY + Data.WorldHeight - AskedY));
	};
	auto InIt = [this, &Ask, &Asked, bHarbour](double AskedX, double AskedY) -> bool
	{
		const double Far = FMath::Square(AskedX - Asked.X) + FMath::Square(AskedY - Asked.Y);
		for (int32 Other = 0; Other < Data.Seas.Num() && !bHarbour; ++Other)
		{
			const FVector2D& Middle = Data.Seas[Other].Center;
			if (Other != Ask.Zone && FMath::Square(NearX(Middle.X, AskedX) - AskedX) + FMath::Square(Middle.Y - AskedY) < Far) { return false; }
		}
		return true;
	};
	std::vector<Sea::FHull> Shown;
	for (int32 Most = Sea::EachMost; Most >= 2 && !Now.Room.bFound; --Most)
	{
		Shown = Sea::Pick(Force[0], 0, Most);
		const std::vector<Sea::FHull> Others = Sea::Pick(Force[1], 1, Most);
		if (Shown.empty() || Others.empty())
		{
			return false;
		}
		Shown.insert(Shown.end(), Others.begin(), Others.end());
		Now.Plan = Sea::PlanBattle(Shown, Now.Seed, bHarbour);
		Now.Room = Sea::FindRoom(Now.Plan, Asked.X, Asked.Y, Reach, Now.Seed, bHarbour, ShoreOff, InIt);
	}
	if (!Now.Room.bFound)
	{
		return false;
	}
	DropSeaFight(); // (the last one, if its ships are still there)
	SeaFight = MadeFight;
	Now.Metre = Now.Room.Metre * UnitScale;
	const double Heads = FMath::DegreesToRadians(Now.Room.Heads);
	Now.Ahead = FVector(FMath::Cos(Heads), FMath::Sin(Heads), 0.0); // (the world's X is north and its Y east)
	Now.Across = FVector(-Now.Ahead.Y, Now.Ahead.X, 0.0) * Now.Room.Hand;
	Now.Foot = MapToWorld(LaidX(Now.Room.X), Now.Room.Y);
	Now.Middle = Now.Place(0.5 * (Now.Plan.Low + Now.Plan.High), 0.0);
	const FVector2D On = WorldToMap(Now.Middle);
	Now.Water = SurfacePoint(On.X, On.Y, 0.0).Z;
	Now.Foot.Z = Now.Middle.Z = Now.Water;
	// (so wide that the eye that comes to it has every ship in its picture until it is told, whichever way they steer: EyeToFight)
	const double TellsAt = Sea::ToldAt(Now.Plan);
	for (int32 K = 0; K < static_cast<int32>(Now.Plan.Ships.size()); ++K)
	{
		for (const double Then : { 0.0, 0.5 * TellsAt, TellsAt })
		{
			const Sea::FPose Pose = Sea::ShipAt(Now.Plan, K, Then);
			for (const double End : { -0.5, 0.5 })
			{
				const FVector Off = Now.Place(Pose.X + End * Now.Plan.Ships[static_cast<size_t>(K)].Long, Pose.Y) - Now.Middle;
				Now.Wide = FMath::Max3(Now.Wide, 1.45 * FMath::Abs(Off.Y), 2.6 * FMath::Abs(Off.X));
			}
		}
	}
	Now.Asked = Now.Began = World->GetTimeSeconds();
	Now.Flags[0] = Ask.Own;
	Now.Flags[1] = bHarbour ? INDEX_NONE : Ask.Target;
	for (const Sea::FHull& One : Shown)
	{
		FTheaterSeaFight::FHull& Hull = Now.Hulls.AddDefaulted_GetRef();
		TArray<FString>& From = One.bLost ? WhoseLost[One.Side][One.Class] : Whose[One.Side][One.Class];
		Hull.Nation = From.Num() > 0 ? From[0] : One.Side == 0 ? Own->GetNationTag() : Target->GetNationTag();
		if (From.Num() > 1) { From.RemoveAt(0); }
	}
	return true;
}

void ACampaignMapActor::DropSeaFight()
{
	if (!SeaFight.IsValid())
	{
		return;
	}
	const TSharedPtr<FTheaterSeaFight> Gone = SeaFight;
	SeaFight.Reset();
	for (const FTheaterSeaFight::FHull& Hull : Gone->Hulls)
	{
		for (const TWeakObjectPtr<UProceduralMeshComponent>& Part : { Hull.Hull, Hull.Guns, Hull.Wake })
		{
			if (UProceduralMeshComponent* Mesh = Part.Get()) { Mesh->DestroyComponent(); }
		}
	}
	for (const int32 Id : Gone->Fleets)
	{
		if (AArmyPiece* Piece = FindFleetPiece(Id))
		{
			Piece->ShipsToFight(false);
			Piece->ThinWake(1.0);
			Piece->SetActorHiddenInGame(!bPiecesShown);
		}
	}
	for (const int32 Id : Gone->Returned)
	{
		if (AArmyPiece* Piece = FindFleetPiece(Id)) { Piece->ThinWake(1.0); }
	}
}

bool ACampaignMapActor::IsInSeaFight(int32 FleetId) const
{
	return SeaFight.IsValid() && SeaFight->Fleets.Contains(FleetId);
}

void ACampaignMapActor::TellSeaFight()
{
	if (SeaFight.IsValid())
	{
		SeaFight->bTold = true;
		if (!SeaFight->bReady)
		{
			DropSeaFight(); // (nothing of it had been seen)
		}
	}
}

// ---------------------------------------------------------------- its ships ----

void ACampaignMapActor::MakeSeaFight(FTheaterSeaFight& Now)
{
	const double Waited = GetWorld()->GetTimeSeconds() - Now.Asked;
	while (Now.Made < Now.Hulls.Num())
	{
		THEATER_SPEED_SCOPE(MakeSeaFight);
		FTheaterSeaFight::FHull& Hull = Now.Hulls[Now.Made];
		const Sea::FShip& She = Now.Plan.Ships[static_cast<size_t>(Now.Made)];
		const FString Kind(KindOf[She.Class]);
		TArray<FString> Files;
		FMiniatureMesh::TrueShipFiles(Kind, Hull.Nation, Files);
		const bool bRead = FMiniatureMesh::TrueShipsRead(Files);
		if (!bRead && Waited < 1.5)
		{
			return; // (nobody waits longer than that for her: she is left out)
		}
		bool bFirst = false;
		const FMiniatureMesh::FTrueShip* Hers = bRead ? FMiniatureMesh::TrueShip(Kind, Hull.Nation, &bFirst) : nullptr;
		if (bFirst)
		{
			return; // (enough for one frame)
		}
		++Now.Made;
		if (!Hers)
		{
			continue;
		}
		FMiniatureMesh Rest;
		Hull.GunsLaid = MakeShared<FMiniatureMesh>();
		Hers->Part(Rest, *Hull.GunsLaid, Hull.Which);
		Hull.Parts = MakeShared<FMiniatureMesh::FTrueShip>();
		Hull.Parts->Turrets = Hers->Turrets;
		Hull.Parts->Movers = Hers->Movers;
		Hull.Parts->Muzzles = Hers->Muzzles;
		Hull.Parts->Long = Hers->Long;
		Hull.Parts->Beam = Hers->Beam;
		Hull.Funnels = Rest.FunnelTops;
		Hull.Scale = She.Long / FMath::Max(Hers->Long, 1.0);
		Hull.Beam = Hers->Beam;
		// ---- Which of her turrets fire together: those before her bridge and those abaft it by turns, or every other one where all are on one side of it.
		const int32 Aft = Hull.Parts->Turrets.FilterByPredicate([](const FMiniatureMesh::FTrueShip::FTurret& Each) { return Each.bAft; }).Num();
		for (int32 T = 0; T < Hull.Parts->Turrets.Num(); ++T)
		{
			FTheaterSeaFight::FHull::FTurret& Turret = Hull.Turrets.AddDefaulted_GetRef();
			Turret.Half = Aft == 0 || Aft == Hull.Parts->Turrets.Num() ? static_cast<uint8>(T % 2) : Hull.Parts->Turrets[T].bAft ? 1 : 0;
			Hull.Bear.Add(Hull.Parts->Turrets[T].bAft ? 180.0 : 0.0);
			Hull.Raise.Add(0.0);
		}
		// ---- And what is struck fires no more: the turret that lies where a shell comes in. (Never her last: her salvos go on.)
		for (const Sea::FHit& Hit : Now.Plan.Hits)
		{
			if (Hit.Ship != Now.Made - 1 || Hit.bMortal)
			{
				continue;
			}
			int32 Struck = INDEX_NONE, Whole = 0;
			double Least = 0.09 * Hers->Long;
			for (int32 T = 0; T < Hull.Turrets.Num(); ++T)
			{
				const double Off = FMath::Abs(-Hull.Parts->Turrets[T].Pivot.X - 0.5 * Hit.Along * Hers->Long);
				Whole += Hull.Turrets[T].OutAt > 1e8 ? 1 : 0;
				if (Off < Least && Hull.Turrets[T].OutAt > 1e8) { Least = Off; Struck = T; }
			}
			if (Struck != INDEX_NONE && Whole > 1) { Hull.Turrets[Struck].OutAt = Hit.At; }
		}
		// ---- Her hull, which never changes; her guns, laid anew as they turn; and the foam behind her.
		auto Lay = [this](UProceduralMeshComponent* Mesh, bool bShade)
		{
			Mesh->SetupAttachment(Root);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(bShade);
			Mesh->SetVisibility(false);
			return Mesh;
		};
		UProceduralMeshComponent* Body = Lay(UTheaterStillMesh::Make(this, TEXT("SeaFightShip")), true);
		Body->CreateMeshSection(0, Rest.Vertices, Rest.Triangles, Rest.Normals, TArray<FVector2D>(), Rest.Colors, TArray<FProcMeshTangent>(), false);
		Body->SetMaterial(0, PieceMaterial);
		Body->RegisterComponent();
		Hull.Hull = Body;
		if (Hull.GunsLaid->Vertices.Num() > 0)
		{
			UProceduralMeshComponent* Guns = Lay(NewObject<UProceduralMeshComponent>(this), true);
			Guns->CreateMeshSection(0, Hull.GunsLaid->Vertices, Hull.GunsLaid->Triangles, Hull.GunsLaid->Normals, TArray<FVector2D>(), Hull.GunsLaid->Colors, TArray<FProcMeshTangent>(), false);
			Guns->SetMaterial(0, PieceMaterial);
			Guns->RegisterComponent();
			Hull.Guns = Guns;
		}
		if (!She.bStill && GetWakeMaterial())
		{
			FMiniatureMesh::FWakeMesh Foam;
			FMiniatureMesh::LayWake(Foam, FVector::ZeroVector, FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), Hers->Long, Hers->Beam, 1.0, -1.0, -1.0);
			UProceduralMeshComponent* Wake = Lay(NewObject<UProceduralMeshComponent>(this), false);
			Wake->CreateMeshSection(0, Foam.Vertices, Foam.Triangles, Foam.Normals, Foam.UVs, Foam.Colors, TArray<FProcMeshTangent>(), false);
			Wake->SetMaterial(0, GetWakeMaterial());
			Wake->RegisterComponent();
			Hull.Wake = Wake;
			Hull.FoamPoints = MoveTemp(Foam.Vertices);
			Hull.FoamInks = MoveTemp(Foam.Colors);
			if (Foam.Beams.Num() > 0) { Hull.Foam = MoveTemp(Foam.UVs); } // (torn foam only: it is carried astern as she runs)
		}
		Hull.bThere = true;
		return; // (a ship a frame)
	}
}

void ACampaignMapActor::MoveSeaFight(FTheaterSeaFight& Now, double Time)
{
	THEATER_SPEED_SCOPE(MoveSeaFight);
	++SeaFightFrames;
	for (int32 K = 0; K < Now.Hulls.Num(); ++K)
	{
		FTheaterSeaFight::FHull& Hull = Now.Hulls[K];
		UProceduralMeshComponent* Body = Hull.Hull.Get();
		if (!Hull.bThere || !Body)
		{
			continue;
		}
		UProceduralMeshComponent* Guns = Hull.Guns.Get();
		UProceduralMeshComponent* Wake = Hull.Wake.Get();
		FVector At, Front, Side, Up;
		const Sea::FPose Pose = Now.Lies(K, Time, true, At, Front, Side, Up);
		auto Show = [](UProceduralMeshComponent* Mesh, bool bShown)
		{
			if (Mesh && Mesh->IsVisible() != bShown) { Mesh->SetVisibility(bShown); }
		};
		const bool bShown = bPiecesShown && !Pose.bGone;
		// (the foam at her sides goes as the sea closes over her, or it would draw a ship that is not there)
		const Sea::FShip& She = Now.Plan.Ships[static_cast<size_t>(K)];
		// (and comes and goes by itself as she comes out of the smoke and goes into it)
		const double Moving = Pose.Pace / Sea::Speed * (She.bLost ? 1.0 - Sea::Smooth(0.10, 0.48, (Time - She.LostAt) / FMath::Max(She.UnderAt - She.LostAt, 0.1)) : 1.0)
			* Sea::Smooth(Sea::Gathers - 0.1, Sea::Gathers + 1.5, Time) * (1.0 - Sea::Smooth(Now.Plan.HomeAt - 1.0, Now.Plan.HomeAt - 0.1, Time));
		Show(Body, bShown);
		Show(Guns, bShown);
		Show(Wake, bShown && Moving > 0.04);
		if (!bShown)
		{
			continue;
		}
		const double Size = Now.Metre * Hull.Scale;
		const FTransform Lies(FMatrix(-Front, -Side, Up, FVector::ZeroVector).ToQuat(), BesideEye(At), FVector(Size));
		Body->SetWorldTransform(Lies);
		if (Guns)
		{
			// (a ship's guns are laid anew only while they turn, and every other ship's in one frame)
			bool bTurns = false;
			const double Raised = FTheaterSeaFight::RaisedAt(Time);
			TArray<double> Bear = Hull.Bear, Raise = Hull.Raise;
			for (int32 T = 0; T < Hull.Turrets.Num(); ++T)
			{
				Now.Bears(K, T, Time, Bear[T]);
				Raise[T] = Time < Hull.Turrets[T].OutAt ? Raised : FMath::Max(FTheaterSeaFight::RaisedAt(Hull.Turrets[T].OutAt) - 9.0 * (Time - Hull.Turrets[T].OutAt), 0.5); // (and one that is out droops)
				bTurns |= FMath::Abs(ShortTurn(Bear[T] - Hull.Bear[T])) > 0.4 || FMath::Abs(Raise[T] - Hull.Raise[T]) > 0.4;
			}
			if (bTurns && (K + SeaFightFrames) % 2 == 0)
			{
				Hull.Bear = Bear;
				Hull.Raise = Raise;
				TArray<FVector> Points, Normals;
				Hull.Parts->Swing(*Hull.GunsLaid, Hull.Which, Bear, Raise, Points, Normals);
				Guns->UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
			}
			Guns->SetWorldTransform(Lies);
		}
		if (Wake && Wake->IsVisible())
		{
			// (flat on the water, whatever she does herself; and the foam's picture stays where it is as she runs on)
			const double Turn = FMath::DegreesToRadians(Pose.Turn);
			const FVector Heads = Now.Ahead * FMath::Cos(Turn) + Now.Across * FMath::Sin(Turn), Right(-Heads.Y, Heads.X, 0.0);
			Wake->SetWorldTransform(FTransform(FMatrix(-Heads, -Right, FVector::UpVector, FVector::ZeroVector).ToQuat(), BesideEye(FVector(At.X, At.Y, Now.Water + 0.025 * UnitScale)), FVector(Size)));
			TArray<FVector2D> Foam;
			TArray<FColor> Inks;
			if (Hull.Foam.Num() > 0)
			{
				const double Ran = FMath::Fmod(Pose.Ran / FMath::Max(Hull.Beam * Hull.Scale, 0.1), 12.0);
				Foam = Hull.Foam;
				for (FVector2D& Each : Foam) { Each.X -= Ran; }
			}
			if (FMath::Abs(Moving - Hull.FoamLeft) > 0.03)
			{
				Hull.FoamLeft = Moving;
				Inks = Hull.FoamInks;
				for (FColor& Ink : Inks) { Ink.A = static_cast<uint8>(FMath::RoundToInt(Ink.A * FMath::Clamp(Moving, 0.0, 1.0))); }
			}
			if (Foam.Num() > 0 || Inks.Num() > 0)
			{
				Wake->UpdateMeshSection(0, Hull.FoamPoints, TArray<FVector>(), Foam, Inks, TArray<FProcMeshTangent>());
			}
		}
	}
	KeepSeaFleets();
}

/** The pieces of the fleets that fight: his colours over his line, theirs over theirs; every ship of theirs is off the table. */
void ACampaignMapActor::KeepSeaFleets()
{
	if (!SeaFight.IsValid() || !SeaFight->bReady)
	{
		return; // (they lie where they lay until all of the battle's own ships are there)
	}
	FTheaterSeaFight& Now = *SeaFight;
	const double Time = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) - Now.Began;
	LaySeaBanks(Now, Time);
	const bool bOut = Time >= Sea::Gathers, bBack = Time >= Now.Plan.HomeAt; // (as the smoke is thickest)
	for (const int32 Id : Now.Returned)
	{
		if (AArmyPiece* Piece = FindFleetPiece(Id)) { Piece->ThinWake(Piece->IsMarching() ? 1.0 : Sea::Smooth(Now.Plan.HomeAt, Now.Plan.Until - 0.1, Time)); }
	}
	for (int32 Index = Now.Fleets.Num() - 1; Index >= 0; --Index)
	{
		const int32 Id = Now.Fleets[Index];
		AArmyPiece* Piece = FindFleetPiece(Id);
		if (!Piece)
		{
			continue; // (it went down with all hands)
		}
		const bool bTaken = Piece->IsSelfInHand() || Piece->IsMarching();
		if (bTaken || bBack)
		{
			// (taken up by hand, or sent on: it is itself again; or it is over, and it lies where it belongs)
			Now.Fleets.RemoveAt(Index);
			Now.Returned.Add(Id);
			Piece->ShipsToFight(false);
			Piece->ThinWake(bTaken ? 1.0 : 0.0);
			Piece->SetActorHiddenInGame(!bPiecesShown);
			continue;
		}
		if (!bOut)
		{
			Piece->ThinWake(1.0 - Sea::Smooth(0.0, Sea::Gathers, Time)); // (its ships are there until the smoke hides them)
			continue;
		}
		const int32 Side = Id == Now.Flags[0] ? 0 : Id == Now.Flags[1] ? 1 : INDEX_NONE;
		int32 Leads = INDEX_NONE, Least = 100;
		for (int32 K = 0; K < Now.Hulls.Num() && Side != INDEX_NONE; ++K)
		{
			const Sea::FShip& She = Now.Plan.Ships[static_cast<size_t>(K)];
			const int32 Rank = (She.bLost ? 10 : 0) + She.Class; // (over the largest that stays afloat)
			if (She.Side == Side && Rank < Least) { Least = Rank; Leads = K; }
		}
		const bool bFlies = Leads != INDEX_NONE && !Piece->IsAtAnchor(), bHides = !bPiecesShown || !bFlies;
		if (Piece->IsHidden() != bHides) { Piece->SetActorHiddenInGame(bHides); }
		FVector At = Now.Middle, Front, Side0, Up;
		if (bFlies)
		{
			Now.Lies(Leads, Time, false, At, Front, Side0, Up);
			// (from its fleet to its line, and back at the end: not from another sea)
			const FVector Rests = Piece->GetRestLocation();
			if (FVector::Dist2D(Rests, Now.Middle) < 2.0 * Now.Wide)
			{
				At = FMath::Lerp(Rests, At, Sea::Smooth(Sea::Gathers, Sea::Gathers + Sea::Glides, Time) * (1.0 - Sea::Smooth(Now.Plan.HomeAt - Sea::Glides, Now.Plan.HomeAt, Time)));
			}
			At.Z = Now.Water + 0.02 * UnitScale;
		}
		Piece->ShipsToFight(true, bFlies ? &At : nullptr);
	}
}

/** The smoke they change places in: over the fleets as they rest and over their lines as it opens, and the same as they go home. */
void ACampaignMapActor::LaySeaBanks(FTheaterSeaFight& Now, double Time)
{
	const double From = Now.bOpened ? Now.Plan.HomeAt - Sea::Gathers : 0.0;
	if (Now.bHome || Time < From)
	{
		return;
	}
	const bool bHome = Now.bOpened;
	(bHome ? Now.bHome : Now.bOpened) = true;
	Now.Banks.Reset();
	auto Bank = [&Now, From](const FVector& Middle, const FVector& Along, double Long)
	{
		FTheaterSeaFight::FBank& Each = Now.Banks.AddDefaulted_GetRef();
		Each.Middle = FVector(Middle.X, Middle.Y, Now.Water);
		Each.Along = FVector(Along.X, Along.Y, 0.0).GetSafeNormal();
		Each.Long = Long;
		Each.From = From;
		Each.Own = Now.Seed * 17u + static_cast<uint32>(Now.Banks.Num()) * 53u;
	};
	const double Swaps = From + Sea::Gathers;
	for (int32 K = 0; K < Now.Hulls.Num(); ++K)
	{
		const Sea::FShip& She = Now.Plan.Ships[static_cast<size_t>(K)];
		if (!Now.Hulls[K].bThere || (bHome && She.bLost))
		{
			continue;
		}
		FVector At, Front, Side, Up;
		Now.Lies(K, Swaps, false, At, Front, Side, Up);
		Bank(At, Front, She.Long * Now.Metre);
	}
	for (const int32 Id : Now.Fleets)
	{
		const AArmyPiece* Piece = FindFleetPiece(Id);
		if (!Piece || Piece->IsMarching() || FVector::Dist2D(Piece->GetRestLocation(), Now.Middle) > 2.5 * Now.Wide)
		{
			continue;
		}
		TArray<AArmyPiece::FShipLies> Lying;
		Piece->ShipsAtRest(Lying);
		for (const AArmyPiece::FShipLies& Each : Lying) { Bank(Each.Middle, Each.Ahead, Each.Long); }
	}
}

void ACampaignMapActor::UpdateSeaFight()
{
	if (!SeaFight.IsValid())
	{
		return;
	}
	const TSharedPtr<FTheaterSeaFight> Kept = SeaFight;
	FTheaterSeaFight& Now = *Kept;
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!Now.bReady)
	{
		MakeSeaFight(Now);
		if (Now.Made < Now.Hulls.Num())
		{
			return;
		}
		int32 Sides[2] = { 0, 0 };
		for (int32 K = 0; K < Now.Hulls.Num(); ++K) { Sides[Now.Plan.Ships[static_cast<size_t>(K)].Side] += Now.Hulls[K].bThere ? 1 : 0; }
		if (Sides[0] == 0 || Sides[1] == 0)
		{
			UE_LOG(LogTheater, Warning, TEXT("A battle at sea is not seen: its ships' files were not read"));
			DropSeaFight();
			return;
		}
		Now.bReady = true;
		Now.Began = Clock;
	}
	if (AreFightsStopped() && Clock - Now.Began > FightStopsAt())
	{
		Now.Began = Clock - FightStopsAt();
	}
	const double Time = Clock - Now.Began;
	if (Time > Now.Plan.Until || Time < -1.0)
	{
		DropSeaFight();
		return;
	}
	MoveSeaFight(Now, Time);
	SoundSeaFight(Now, Time);
}

void ACampaignMapActor::SoundSeaFight(FTheaterSeaFight& Now, double Time)
{
	// (few, deep and well apart: a battle's every gun is a drum roll)
	const double Since = Now.Heard;
	Now.Heard = Time;
	auto IsNow = [Since, Time](double At) { return At > Since && At <= Time; };
	for (const Sea::FSalvo& Salvo : Now.Plan.Salvos)
	{
		if (!IsNow(Salvo.At) || Now.GunsHeard >= 5 || Time - Now.LastGun < GunsApart || Time - Now.LastBang < 0.5)
		{
			continue;
		}
		const int32 Class = Now.Plan.Ships[static_cast<size_t>(Salvo.Ship)].Class;
		if (Now.GunsHeard == 0)
		{
			CampaignSounds::Play(this, TEXT("ship_guns"), 0.55f, Class == Sea::Battleship ? 0.86f : Class == Sea::Cruiser ? 0.96f : 1.08f);
		}
		else
		{
			CampaignSounds::Play(this, TEXT("field_gun"), Class == Sea::Battleship ? 0.46f : 0.36f, (Class == Sea::Battleship ? 0.62f : Class == Sea::Cruiser ? 0.72f : 0.84f) + 0.05f * static_cast<float>(TheaterMapArmies::Throw(Now.Seed, 930u + static_cast<uint32>(Now.GunsHeard))));
		}
		++Now.GunsHeard;
		Now.LastGun = Time;
	}
	for (const Sea::FHit& Hit : Now.Plan.Hits)
	{
		if (!IsNow(Hit.At) || (!Hit.bMortal && Time - Now.LastBang < 1.4))
		{
			continue;
		}
		const Sea::FShip& She = Now.Plan.Ships[static_cast<size_t>(Hit.Ship)];
		const bool bBlows = Hit.bMortal && She.bBlows;
		CampaignSounds::Play(this, TEXT("explosion"), bBlows ? 0.85f : Hit.bMortal ? 0.62f : 0.40f, bBlows ? 0.62f : Hit.bMortal ? 0.76f : 0.90f);
		Now.LastBang = Time;
	}
}

/** Its ships are off fighting, or back; its flag is where Flag says meanwhile. Said again each frame: a fleet laid anew has new parts. */
void AArmyPiece::ShipsToFight(bool bAway, const FVector* Flag)
{
	if (What != 1 || (!bAway && !bShipsAway))
	{
		return;
	}
	auto Show = [bAway](UPrimitiveComponent* Part)
	{
		if (Part && Part->IsVisible() == bAway) { Part->SetVisibility(!bAway); }
	};
	Show(Body);
	Show(WakeBody);
	for (UProceduralMeshComponent* Hull : Hulls) { Show(Hull); }
	bFighting = bShipsAway = bAway;
	if (bAway)
	{
		Show(SelectionRing);
		if (Flag && !bMarching && !bInHand) { SetActorLocation(Shown(*Flag)); }
		return;
	}
	ShowRing();
	if (!bMarching && !bInHand) { SetActorLocation(Shown(HomeLocation())); }
}

void AArmyPiece::ShipsAtRest(TArray<FShipLies>& Out) const
{
	Out.Reset();
	if (What != 1)
	{
		return;
	}
	const FQuat Turned = GetActorQuat();
	const double Scale = GetActorScale3D().X;
	for (const FHullRide& Ride : HullRides)
	{
		Out.Add({ RestLocation + Turned.RotateVector(Ride.Middle * Scale), Turned.RotateVector(FVector(Ride.Ahead.X, Ride.Ahead.Y, 0.0)), Ride.Long * Scale });
	}
	if (Out.Num() == 0)
	{
		// (her ships in one mesh, tc.Map.ShipRide off: where their funnels are, and a fleet's bows point along its own Y)
		int32 Last = INDEX_NONE;
		for (const FFunnel& Funnel : Funnels)
		{
			if (Funnel.Ship == Last)
			{
				continue;
			}
			Last = Funnel.Ship;
			Out.Add({ RestLocation + Turned.RotateVector(FVector(Funnel.Top.X, Funnel.Top.Y, 0.0) * Scale), Turned.RotateVector(FVector(0.0, 1.0, 0.0)), Funnel.Long * Scale });
		}
	}
}

void AArmyPiece::ThinWake(double Left)
{
	const double Step = FMath::RoundToDouble(FMath::Clamp(Left, 0.0, 1.0) * 14.0) / 14.0;
	if (Step == WakeLeft || !bHasWake || !WakeBody || WakeLingers >= 0.0 || WakeInks[0].Num() == 0)
	{
		return;
	}
	WakeLeft = Step;
	TArray<FColor> Inks = WakeInks[0];
	for (FColor& Ink : Inks) { Ink.A = static_cast<uint8>(FMath::RoundToInt32(Ink.A * Step)); }
	WakeBody->UpdateMeshSection(1, WakeAtRest, TArray<FVector>(), TArray<FVector2D>(), Inks, TArray<FProcMeshTangent>());
}

// ---------------------------------------------------------------- what is fired, struck and burning ----

void ACampaignMapActor::DrawSeaFight(const FRaidBrush& Brush) const
{
	if (!SeaFight.IsValid() || !SeaFight->bReady || !bPiecesShown)
	{
		return;
	}
	const FTheaterSeaFight& Now = *SeaFight;
	const FVector Turned = BesideEye(Now.Middle) - Now.Middle; // (the turn of the world it is shown in)
	const double Sees = Brush.Distance * 1.6 + 2500.0;
	if (FVector::DistSquared2D(Now.Middle + Turned, Brush.Focus) > Sees * Sees)
	{
		return;
	}
	THEATER_SPEED_SCOPE(DrawSeaFight);
	const Sea::FPlan& Plan = Now.Plan;
	const double Time = Brush.Now - Now.Began, M = Now.Metre;
	const bool bClose = Brush.Distance < 5200.0;
	const FVector Aside(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
	const float Left = static_cast<float>(1.0 - Sea::Smooth(Plan.HomeAt - 0.8, Plan.Until - 0.1, Time)); // (it thins with the smoke the fleets come home in)
	const FLinearColor Foam(0.95f, 0.99f, 1.0f);
	/** A point of a ship's own model, in the world, as she lay then. */
	auto SpotOf = [&](int32 Which, double Then, bool bRides, const FVector& Of)
	{
		FVector At, Front, Side, Up;
		Now.Lies(Which, Then, bRides, At, Front, Side, Up);
		return At + Turned + (-Front * Of.X - Side * Of.Y + Up * Of.Z) * (M * Now.Hulls[Which].Scale);
	};
	/** Smoke that something on a moving ship gives off: each puff stays over the water where it was given off, and drifts from there. */
	struct FTrail { double Since, Until, Every, Lasts, Size, Grows, Rises, Drifts; float Thick; FLinearColor Ink, Ends; uint32 Own; }; // (black smoke pales as it thins: on a dark sea it would not be seen else)
	auto Trail = [&](int32 Which, const FVector& From, const FTrail& Of)
	{
		const long long Last = static_cast<long long>(FMath::FloorToDouble((FMath::Min(Time, Of.Until) - Of.Since) / Of.Every)), First = FMath::Max<long long>(0, static_cast<long long>(FMath::CeilToDouble((Time - Of.Lasts - Of.Since) / Of.Every)));
		if (Last < First)
		{
			return;
		}
		Brush.NewHeap(SpotOf(Which, FMath::Min(Time, Of.Until), false, From));
		for (long long N = First; N <= Last; ++N)
		{
			const double Born = Of.Since + static_cast<double>(N) * Of.Every, Age = Time - Born, Share = Age / Of.Lasts;
			const float Dies = static_cast<float>(1.0 - 0.85 * Sea::Smooth(Of.Until - 1.8, Of.Until, Born)); // (and it thins as what gives it off goes out)
			if (Share >= 1.0)
			{
				continue;
			}
			const uint32 Dice = Of.Own * 97u + static_cast<uint32>(N);
			const double Sways = TheaterMapArmies::Throw(Dice, 3u) - 0.5, Lifts = 0.8 + 0.4 * TheaterMapArmies::Throw(Dice, 4u);
			const FVector At = SpotOf(Which, Born, false, From) + (Brush.Downwind * (Of.Drifts * Age) + Aside * (1.1 * Sways * Of.Size * Share) + FVector(0.0, 0.0, Of.Rises * Lifts * Age * (1.0 - 0.45 * Share))) * M;
			Brush.Lump(At, Of.Size * (1.0 + Of.Grows * FMath::Sqrt(Share)) * M, FMath::Lerp(Of.Ink, Of.Ends, static_cast<float>(Sea::Smooth(0.0, 0.6, Share))), Left * Dies * Of.Thick * static_cast<float>(FMath::Min(1.0, 5.0 * Age) * FMath::Pow(1.0 - Share, 1.2)), 0.12 + 0.75 * Share, Dice);
		}
	};
	auto Draws = [&](const FVector& At, double Big)
	{
		return [&Brush, At, Big, Aside, Left](Shape::EKindOfPuff Kind, double Along, double Beside, double Rise, double Radius, double Red, double Green, double Blue, double Alpha, double Worn, uint32 Which)
		{
			const FVector Place = At + Brush.Downwind * (Along * Big) + Aside * (Beside * Big) + FVector(0.0, 0.0, Rise * Big);
			const FLinearColor Ink(static_cast<float>(Red), static_cast<float>(Green), static_cast<float>(Blue));
			if (Kind == Shape::Glow)
			{
				Brush.Light(Place, Radius * Big, Ink, Left * static_cast<float>(Alpha));
			}
			else if (Radius > 1e-4)
			{
				Brush.Lump(Place, Radius * Big, Ink, Left * static_cast<float>(Alpha), Worn, Which);
			}
		};
	};
	// ---- The smoke they change places in: nearer to the eye than the ships are, and going with the wind as it thins. ----
	for (const FTheaterSeaFight::FBank& Bank : Now.Banks)
	{
		const double Since = Time - Bank.From, Thick = Since > 0.0 && Since < Sea::Thins ? Sea::Hides(Since) : 0.0;
		if (Thick < 0.01)
		{
			continue;
		}
		const FVector Over = BesideEye(Bank.Middle), Eyeward = (Brush.Eye - Over).GetSafeNormal(), Hand(-Bank.Along.Y, Bank.Along.X, 0.0);
		const double Radius = FMath::Max(0.30 * Bank.Long, 52.0 * M), Worn = FMath::Max(Since - Sea::Gathers, 0.0) / (Sea::Thins - Sea::Gathers), Swells = 0.62 + 0.38 * Sea::Smooth(0.0, Sea::Gathers, Since); // (large and soft: small ones read as cotton wool along each ship)
		const int32 Many = FMath::CeilToInt((Bank.Long + 0.8 * Radius) / (0.58 * Radius));
		Brush.NewHeap(Over);
		for (int32 K = 0; K < Many; ++K)
		{
			const uint32 Dice = static_cast<uint32>(K) * 4u;
			const double A = TheaterMapArmies::Throw(Bank.Own, Dice + 1u) - 0.5, B = TheaterMapArmies::Throw(Bank.Own, Dice + 2u) - 0.5, C = TheaterMapArmies::Throw(Bank.Own, Dice + 3u);
			const double Far = ((K + 0.5) / Many - 0.5) * (Bank.Long + 0.6 * Radius);
			Brush.Lump(Over + Bank.Along * (Far + 0.5 * A * Radius) + Hand * (0.8 * B * Radius) + Brush.Downwind * ((0.10 + 0.20 * C) * Bank.Long * Since) + Eyeward * ((0.35 + 0.25 * C) * Radius),
				Radius * Swells * (0.80 + 0.45 * C + 0.45 * Worn), FLinearColor(0.56f, 0.60f, 0.63f), static_cast<float>(FMath::Min(1.05 * Thick, 0.92)), 0.50 + 0.45 * Worn, Bank.Own * 9u + static_cast<uint32>(K));
		}
	}
	TArray<Sea::FPose> Poses;
	for (int32 K = 0; K < Now.Hulls.Num(); ++K) { Poses.Add(Sea::ShipAt(Plan, K, Time)); }
	// ---- What their funnels give off, and the water that closes over those who go down. ----
	for (int32 K = 0; K < Now.Hulls.Num(); ++K)
	{
		const FTheaterSeaFight::FHull& Hull = Now.Hulls[K];
		const Sea::FShip& She = Plan.Ships[static_cast<size_t>(K)];
		if (!Hull.bThere)
		{
			continue;
		}
		const FLoud& Loud = LoudOf(She.Class);
		for (int32 F = 0; F < FMath::Min(Hull.Funnels.Num(), 2); ++F)
		{
			const double Lasts = 6.0;
			FTrail Stack{ -Lasts, FMath::Min(1e6, She.LostAt + 0.5), bClose ? 0.42 : 0.9, Lasts, 0.30 * Loud.Puff, 2.6, 6.0, 11.0, She.bStill ? 0.30f : 0.60f, FLinearColor(0.13f, 0.122f, 0.114f), FLinearColor(0.27f, 0.255f, 0.24f), Now.Seed * 5u + static_cast<uint32>(K * 9 + F) };
			Trail(K, Hull.Funnels[F], Stack);
		}
		if (She.bLost && Time > She.LostAt)
		{
			const double Share = (Time - She.LostAt) / FMath::Max(She.UnderAt - She.LostAt, 0.1), Comes = Sea::Smooth(0.12, 0.50, Share), Goes = 1.0 - Sea::Smooth(She.UnderAt + 0.2, She.UnderAt + 3.0, Time);
			if (Comes > 0.0 && Goes > 0.0)
			{
				const FVector Middle = SpotOf(K, FMath::Min(Time, She.UnderAt), false, FVector::ZeroVector);
				const FVector Line = Now.Ahead;
				Brush.NewHeap(FVector(Middle.X, Middle.Y, Now.Water));
				const int32 Many = bClose ? 22 : 9;
				for (int32 J = 0; J < Many; ++J)
				{
					const uint32 Dice = She.Own * 13u + static_cast<uint32>(J);
					const double Along = (static_cast<double>(J) + 0.5) / Many - 0.5, Hand = J % 2 == 0 ? 1.0 : -1.0, Boils = FMath::Frac(0.55 * Time + TheaterMapArmies::Throw(Dice, 1u));
					const double Reaches = Share < 1.0 ? 1.0 : 1.0 - 0.45 * FMath::Min(Share - 1.0, 1.0);
					const FVector At = FVector(Middle.X, Middle.Y, Now.Water + 0.05 * UnitScale) + (Line * (Along * 0.92 * Reaches * She.Long) + FVector(-Line.Y, Line.X, 0.0) * (Hand * (0.10 + 0.95 * TheaterMapArmies::Throw(Dice, 2u)) * FMath::Max(She.Beam, 15.0))) * M;
					Brush.Lump(At, FMath::Max(She.Beam, 15.0) * (0.85 + 0.95 * Boils) * M, Foam, Left * 0.40f * static_cast<float>(Comes * Goes * FMath::Min(1.0, 3.0 * Boils) * (1.0 - Boils)), 0.42 + 0.48 * Boils, Dice);
				}
			}
		}
	}
	// ---- Their guns, and where it all falls. ----
	for (size_t Nth = 0; Nth < Plan.Salvos.size(); ++Nth)
	{
		const Sea::FSalvo& Salvo = Plan.Salvos[Nth];
		const double Age = Time - Salvo.At;
		if (Age < 0.0)
		{
			break; // (they are in the order they are fired)
		}
		const FTheaterSeaFight::FHull& Hull = Now.Hulls[Salvo.Ship];
		const Sea::FShip& By = Plan.Ships[static_cast<size_t>(Salvo.Ship)];
		const uint32 Own = Now.Seed * 7u + static_cast<uint32>(Nth) * 61u;
		if (Hull.bThere && Age < SmokeHangs + 0.4)
		{
			const FLoud& Loud = LoudOf(By.Class);
			// (that half of her turrets; the other where none of those can fire any more)
			TArray<int32, TInlineAllocator<8>> Fire;
			for (int32 Half = 0; Half < 2 && Fire.Num() == 0; ++Half)
			{
				for (int32 T = 0; T < Hull.Turrets.Num(); ++T)
				{
					double Bear = 0.0;
					if (Hull.Turrets[T].Half == (Salvo.Half + Half) % 2 && Now.Bears(Salvo.Ship, T, Salvo.At, Bear)) { Fire.Add(T); }
				}
			}
			for (int32 F = 0; F < Fire.Num(); ++F)
			{
				const double Since = Age - 0.07 * F;
				if (Since < 0.0 || Since >= SmokeHangs)
				{
					continue;
				}
				// (the middle of that turret's muzzles, as she was when it fired)
				FVector Mid = FVector::ZeroVector, Way = FVector::ZeroVector;
				int32 Barrels = 0;
				double Bear = 0.0;
				Now.Bears(Salvo.Ship, Fire[F], Salvo.At, Bear);
				for (int32 J = 0; J < Hull.Parts->Muzzles.Num(); ++J)
				{
					if (Hull.Parts->Muzzles[J].Turret == Fire[F])
					{
						FVector Points;
						Mid += Hull.Parts->MuzzleAt(J, Bear, FTheaterSeaFight::RaisedAt(Salvo.At), &Points);
						Way += Points;
						++Barrels;
					}
				}
				if (Barrels == 0)
				{
					continue;
				}
				Mid = Mid / static_cast<double>(Barrels);
				const FVector Muzzle = SpotOf(Salvo.Ship, Salvo.At, false, Mid), Fires = (SpotOf(Salvo.Ship, Salvo.At, false, Mid + Way.GetSafeNormal()) - Muzzle).GetSafeNormal();
				const FVector Beside = FVector(-Fires.Y, Fires.X, 0.0).GetSafeNormal();
				const uint32 Dice = Own + static_cast<uint32>(F) * 5u;
				// The smoke: thrown out before her in one brown cloud that rolls on, slows and drifts off.
				const double Spent = 1.0 - FMath::Exp(-2.8 * Since), Gone = Since / SmokeHangs;
				const int32 Many = bClose ? 5 : 2;
				Brush.NewHeap(Muzzle);
				for (int32 L = 0; L < Many; ++L)
				{
					const double Share = (L + 0.5) / Many, Sways = TheaterMapArmies::Throw(Dice, 600u + static_cast<uint32>(L)) - 0.5;
					Brush.Lump(Muzzle + (Fires * ((0.4 + 3.6 * Share * Spent) * Loud.Puff) + Beside * (1.3 * Sways * Spent * Loud.Puff) + Brush.Downwind * (7.0 * Since) + FVector(0.0, 0.0, (1.6 + 1.8 * Share) * Since)) * M,
						Loud.Puff * (0.42 + (0.62 + 0.35 * Share) * Spent + 0.13 * Since) * M, FLinearColor(0.50f, 0.45f, 0.385f), Left * 0.92f * static_cast<float>(FMath::Clamp(8.0 * (Since - 0.05), 0.0, 1.0) * FMath::Pow(1.0 - Gone, 1.6)),
						0.12 + 0.75 * Gone, Dice * 3u + static_cast<uint32>(L));
				}
				// The sheet of flame, and it is gone again.
				constexpr double Burns = 0.24;
				if (Since < Burns)
				{
					const float Bright = static_cast<float>(1.0 - FMath::Square(Since / Burns));
					const double Long = Loud.Flame * M;
					Brush.Light(Muzzle + Fires * (0.6 * Long), 1.5 * Long, FLinearColor(1.0f, 0.50f, 0.18f), 0.30f * Bright);
					Brush.Flash(Muzzle + Fires * (0.85 * Long), Fires, 1.05 * Long, 0.40 * Long, FLinearColor(1.0f, 0.60f, 0.20f), 0.92f * Bright);
					Brush.Flash(Muzzle + Fires * (0.45 * Long), Fires, 0.62 * Long, 0.25 * Long, FLinearColor(1.0f, 0.90f, 0.62f), 0.95f * Bright);
					for (const double Hand : { -1.0, 1.0 })
					{
						const FVector Out = (Fires + Beside * (Hand * (0.24 + 0.30 * TheaterMapArmies::Throw(Dice, Hand > 0.0 ? 631u : 632u)))).GetSafeNormal();
						Brush.Flash(Muzzle + Out * (0.62 * Long), Out, 0.80 * Long, 0.42 * Long, FLinearColor(1.0f, 0.46f, 0.13f), 0.52f * Bright);
					}
				}
				// And the shells on their way, seen as sparks.
				if (Since > 0.10 && Age < Sea::Flies)
				{
					const FVector Mark = Salvo.Columns > 0 ? Now.Place(Salvo.X[static_cast<size_t>(F % Salvo.Columns)], Salvo.Y[static_cast<size_t>(F % Salvo.Columns)]) + Turned : SpotOf(Salvo.Target, Salvo.Lands(), false, FVector(0.0, 0.0, LoudOf(Plan.Ships[static_cast<size_t>(Salvo.Target)].Class).Deck));
					const FVector Going = Mark - Muzzle;
					auto Flown = [&](double Share) { return Muzzle + Going * Share + FVector(0.0, 0.0, 0.42 * Going.Size2D() * Share * (1.0 - Share)); };
					const double Share = Age / Sea::Flies;
					const FVector Here = Flown(Share);
					Brush.Flash(Here, (Going + FVector(0.0, 0.0, 0.42 * Going.Size2D() * (1.0 - 2.0 * Share))).GetSafeNormal(), 0.15 * Loud.Flame * M, FMath::Max(0.025 * Loud.Flame * M, 0.00035 * Brush.Distance), FLinearColor(1.0f, 0.66f, 0.30f), 0.80f);
				}
			}
		}
		const double Fell = Age - Sea::Flies;
		if (Fell < 0.0)
		{
			continue;
		}
		for (int32 C = 0; C < Salvo.Columns && Fell - 0.06 * C > 0.0 && Fell < Shape::SplashLasts; ++C)
		{
			// (white columns, one a breath after the other; a large ship's with all that is thrown out of them)
			FVector At = Now.Place(Salvo.X[static_cast<size_t>(C)], Salvo.Y[static_cast<size_t>(C)]) + Turned;
			At.Z = Now.Water;
			const double Big = Sea::Of(By.Class).Column * M;
			Brush.NewHeap(At);
			Shape::Splash(Fell - 0.06 * C, Own + static_cast<uint32>(C) * 7u, bClose && By.Class != Sea::Destroyer, Draws(At, Big));
		}
	}
	// ---- What strikes home: the burst, where she was; then fire on board, and its smoke behind her. ----
	for (size_t H = 0; H < Plan.Hits.size(); ++H)
	{
		const Sea::FHit& Hit = Plan.Hits[H];
		const Sea::FShip& She = Plan.Ships[static_cast<size_t>(Hit.Ship)];
		const FTheaterSeaFight::FHull& Hull = Now.Hulls[Hit.Ship];
		const double Age = Time - Hit.At;
		if (Age < 0.0 || !Hull.bThere)
		{
			continue;
		}
		const FLoud& Loud = LoudOf(She.Class);
		const uint32 Own = Now.Seed * 311u + static_cast<uint32>(H) * 29u;
		const FVector Spot(-0.5 * Hit.Along * Hull.Parts->Long, 0.0, Loud.Deck / Hull.Scale);
		const bool bBlows = Hit.bMortal && She.bBlows;
		for (int32 B = 0; B < (bBlows ? 3 : Hit.bMortal ? 2 : 1); ++B)
		{
			const double Then = Age - (bBlows ? 0.16 : 0.45) * B;
			if (Then < 0.0 || Then >= Shape::BurstLasts)
			{
				continue;
			}
			const FVector At = SpotOf(Hit.Ship, Hit.At, false, Spot + FVector((B == 0 ? 0.0 : B == 1 ? 0.13 : -0.12) * Hull.Parts->Long, 0.0, 0.0));
			const double Big = Loud.Burst * (bBlows ? (B == 0 ? 2.7 : 2.0) : Hit.bMortal ? (B == 0 ? 1.6 : 1.1) : 1.0) * M;
			Brush.NewHeap(At);
			Shape::Burst(Then, Own + static_cast<uint32>(B) * 3u, bClose ? 1.0 : 0.0, Draws(At, Big));
		}
		if (bBlows && Age < 0.32)
		{
			Brush.Light(SpotOf(Hit.Ship, Hit.At, false, Spot), 60.0 * M, FLinearColor(1.0f, 0.60f, 0.24f), 0.45f * static_cast<float>(1.0 - Age / 0.32));
		}
		// (a shell that only holes her burns for some seconds; one that sinks her until the sea puts it out)
		const bool bBurns = Hit.bMortal || TheaterMapArmies::Throw(Own, 71u) < 0.7;
		if (!bBurns)
		{
			continue;
		}
		const double Until = Hit.bMortal ? FMath::Max(She.UnderAt - 0.10 * (She.UnderAt - She.LostAt), Hit.At + 0.5) : FMath::Min(Hit.At + 5.5 + 3.0 * TheaterMapArmies::Throw(Own, 72u), She.LostAt + 0.2);
		const double Much = Hit.bMortal ? 1.0 : 0.62;
		const FLinearColor Black(0.062f, 0.057f, 0.053f);
		for (int32 B = 0; B < (Hit.bMortal ? 2 : 1); ++B)
		{
			const FVector From = Spot + FVector(B == 0 ? 0.0 : 0.17 * (Hit.Along > 0.0 ? 1.0 : -1.0) * Hull.Parts->Long, 0.0, 0.0);
			FTrail Smoke{ Hit.At + 0.25 + 0.3 * B, Until, bClose ? 0.21 : 0.42, Hit.bMortal ? 8.0 : 5.5, 0.62 * Much * Loud.Smoke, 2.7, 13.0, 19.0, 0.95f, Black, FLinearColor(0.175f, 0.163f, 0.152f), Own * 3u + static_cast<uint32>(B) };
			Trail(Hit.Ship, From, Smoke);
			if (Time < Until && !Poses[Hit.Ship].bGone)
			{
				const FVector Foot = SpotOf(Hit.Ship, Time, true, From);
				const float Strong = Left * static_cast<float>(Sea::Smooth(0.1, 0.9, Age - 0.3 * B) * (1.0 - Sea::Smooth(Until - 1.4, Until, Time)) * Sea::Smooth(0.0, 0.3 * Loud.Deck * M, Foot.Z - Now.Water));
				if (Strong > 0.02f)
				{
					Brush.NewHeap(Foot + FVector(0.0, 0.0, 0.1 * M));
					Brush.Blaze(Foot, static_cast<int32>((Own + static_cast<uint32>(B) * 17u) % 9973u), Much * Loud.Fire * M, Strong);
					if (bClose) { Brush.Light(Foot + FVector(0.0, 0.0, 0.3 * Loud.Fire * M), 2.4 * Much * Loud.Fire * M, FLinearColor(1.0f, 0.42f, 0.12f), 0.16f * Strong * static_cast<float>(Shape::Flickers(Brush.Now, Own % 97u))); }
				}
			}
		}
	}
}
