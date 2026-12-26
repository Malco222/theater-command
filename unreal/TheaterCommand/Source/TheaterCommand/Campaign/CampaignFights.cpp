#include "Campaign/CampaignFights.h"

#include <array>
#include <vector>

#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSeaFights.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/MapRaidNight.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueFight.) AN ATTACK SENT IN FROM THE MAP, SEEN AS A WAR FILM SHOWS IT. Campaign/MapFight.h says who
 * goes where and when, in metres and seconds and without Unreal. This stages it on the ground between the two armies,
 * makes its figures, moves them, and draws what is fired.
 *
 *   StageFight    an attack of the player's: his own army goes at theirs. The controller keeps the result back until it is
 *                 decided (IsFightDecided), or until he presses anything at all.
 *   StageAttackOn another country's attack on the player's troops, in the watch of the others' month: their army goes at
 *                 his, seen before the step's outcome is laid on the table.
 *   StageBarrage  a fight nobody is seen to go forward in (another country's elsewhere, in the month's replay; a place
 *                 under the guns): shells on the place, dust and fires, where the old puff of smoke stood.
 *   TellFights    as the map is shown the result (ShowArmies): those who took the ground march on from where the fight
 *                 has them, and everyone else goes on with what he is doing.
 *
 * The figures are the fight's own. The army's flag goes forward with them; its troops round the flag are put away while
 * they fight and are there again when it is over (AArmyPiece::TroopsToFight). With the row off nothing here does anything.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarTrueFight(
		TEXT("tc.Map.TrueFight"), 0,
		TEXT("1: an attack sent in from the campaign map is seen: the army goes at the enemy, shells burst, tanks burn, and the result follows after four and a half seconds or at any key; so is the worst attack on the player in the others' month (tc.Map.TrueFightMonth). 0: a puff of smoke, and the result at once. Needs tc.Map.TrueArmies and tc.Map.TrueSmoke. Also -TheaterTrueFight, -TheaterTrueFight=0."));

	namespace Fight = TheaterMapFight;
	namespace Shape = TheaterMapRaid;
	using TheaterMapArmies::EWhat;

	double StoppedAt()
	{
		static const double At = []()
		{
			float Word = -1.0f;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterFightHeld="), Word);
			return static_cast<double>(Word);
		}();
		return At;
	}
	double ShortTurn(double Degrees) // (between a half turn to the left and one to the right)
	{
		return Degrees - 360.0 * FMath::RoundToDouble(Degrees / 360.0);
	}
	double Across(double From, double To, double Share)
	{
		return From + ShortTurn(To - From) * Share;
	}
	FVector Level(double Degrees)
	{
		return FVector(FMath::Cos(FMath::DegreesToRadians(Degrees)), FMath::Sin(FMath::DegreesToRadians(Degrees)), 0.0);
	}
	double BearingOf(const FVector& Way)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
	}

	constexpr double ShellFlies = 0.13; // seconds a tank's shell is on its way
	constexpr double ShotAges = 1.6; // and how much faster than a big shell's its small burst is gone
	constexpr double SweepLasts = 0.9; // seconds until what is cleared away is gone
	constexpr double SmokeDrifts = 4.0; // and until the smoke that hung over it has drifted off
	// (A wreck is not let down into the ground: its smoke wells up once more, and when that has drifted off it is gone.)
	bool Smokes(EWhat What) { return Fight::IsVehicle(What) || What == EWhat::Gun; }

	double StillThere(double Time, double SweptAt) // (how much there is still of it)
	{
		return 1.0 - Fight::Smooth(SweptAt, SweptAt + SweepLasts, Time);
	}
	/** Where a shell comes down: about those who are attacked, or about those who go forward as they are by then. */
	FVector ShellPlace(const FTheaterFight& Now, const Fight::FShell& Shell, double& OutMetre)
	{
		OutMetre = Now.TheirMetre;
		if (Shell.Column == Fight::AtSea && Now.Columns.Num() > 0)
		{
			// (among the boats, or on the sand before them)
			const FTheaterFight::FColumn& Lands = Now.Columns[0];
			OutMetre = Lands.Metre;
			const std::array<double, 3> There = Lands.Road.Spot(Shell.X * OutMetre);
			const std::array<double, 2> Goes = Lands.Road.Way(Shell.X * OutMetre, 30.0);
			return FVector(There[0] - Goes[1] * Shell.Y * OutMetre, There[1] + Goes[0] * Shell.Y * OutMetre, There[2]);
		}
		if (Shell.Column < 0 || !Now.Columns.IsValidIndex(Shell.Column))
		{
			const FVector Ahead = Level(Now.TheirBearing), Right(-Ahead.Y, Ahead.X, 0.0);
			return Now.Stand + (Ahead * Shell.X + Right * Shell.Y) * OutMetre;
		}
		const FTheaterFight::FColumn& Column = Now.Columns[Shell.Column];
		OutMetre = Column.Metre;
		const double Along = Fight::Advance(Now.Plan, Shell.Column, Shell.At) * OutMetre;
		const std::array<double, 3> Mid = Column.Road.Spot(Along);
		const std::array<double, 2> Heads = Column.Road.Way(Along, 30.0);
		return FVector(Mid[0], Mid[1], Mid[2]) + (FVector(Heads[0], Heads[1], 0.0) * Shell.X + FVector(-Heads[1], Heads[0], 0.0) * Shell.Y) * OutMetre;
	}
}

bool ACampaignMapActor::TrueFightAsked()
{
	static const int32 Said = []()
	{
		int32 Word = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueFight="), Word) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueFight")))
		{
			Word = 1;
		}
		return Word;
	}();
	return (Said >= 0 ? Said != 0 : CVarTrueFight.GetValueOnGameThread() != 0) && AArmyPiece::InTheField();
}

FTheaterFight* ACampaignMapActor::HeldFight() const
{
	for (const TSharedPtr<FTheaterFight>& Kept : Fights)
	{
		if (Kept->Plan.HasTroops() && !Kept->bTold)
		{
			return Kept.Get();
		}
	}
	return nullptr;
}

double ACampaignMapActor::FightWay(const FVector2D& From, const FVector2D& To, TheaterMapArmies::FRoad& OutRoad) const
{
	const FVector2D End(Data.bFar ? NearX(To.X, From.X) : To.X, To.Y);
	// (the towns it would go through, but the ground within a few steps of either end is where they stand)
	TArray<TPair<FVector2D, double>, TInlineAllocator<24>> Avoid;
	for (const FVector2D& Near : { From, End })
	{
		const int32 Under = Data.FindRegionAt(WrapX(Near.X), Near.Y);
		if (Data.Regions.IsValidIndex(Under))
		{
			TArray<int32, TInlineAllocator<16>> Around;
			Around.Append(Data.Regions[Under].Neighbors);
			Around.Add(Under);
			for (const int32 Id : Around)
			{
				if (Data.Regions.IsValidIndex(Id))
				{
					const FVector2D& Town = Data.Regions[Id].Center;
					Avoid.Emplace(FVector2D(Data.bFar ? NearX(Town.X, From.X) : Town.X, Town.Y), TownRadius(Id) + 1.0);
				}
			}
		}
	}
	auto Cost = [&](double X, double Y)
	{
		if (GroundAt(X, Y) <= 0.0f)
		{
			return 3.0;
		}
		const FVector2D Here(X, Y);
		if (FVector2D::DistSquared(Here, From) < 25.0 || FVector2D::DistSquared(Here, End) < 25.0)
		{
			return 0.0;
		}
		for (const TPair<FVector2D, double>& Town : Avoid)
		{
			if (FVector2D::DistSquared(Here, Town.Key) < FMath::Square(Town.Value))
			{
				return 0.8;
			}
		}
		return 0.0;
	};
	std::vector<std::array<double, 2>> Points;
	const double Worst = Fight::Way({ From.X, From.Y }, { End.X, End.Y }, 3.5, Cost, Points);
	OutRoad = TheaterMapArmies::FRoad();
	for (size_t K = 0; K < Points.size(); ++K)
	{
		const int32 Steps = K == 0 ? 1 : 3;
		for (int32 S = 1; S <= Steps; ++S)
		{
			const double Share = static_cast<double>(S) / Steps;
			const std::array<double, 2>& Last = Points[K == 0 ? 0 : K - 1];
			const double X = Last[0] + (Points[K][0] - Last[0]) * Share, Y = Last[1] + (Points[K][1] - Last[1]) * Share;
			const FVector Spot = SurfacePoint(X, Y, 0.0);
			OutRoad.Add(Spot.X, Spot.Y, Spot.Z, GroundAt(X, Y) <= 0.0f);
		}
	}
	return Worst;
}

bool ACampaignMapActor::StageFight(const FMapFightAsk& Ask)
{
	UWorld* World = GetWorld();
	if (!TrueFightAsked() || !World || !Data.Regions.IsValidIndex(Ask.Region) || HasParade() || !bPiecesShown || IsPutAway() || HeldFight() || !TakeBillows())
	{
		return false;
	}
	THEATER_SPEED_SCOPE(StageFight);
	if (Ask.bLanding)
	{
		return StageLanding(Ask);
	}
	// ---- Those who go: the armies of the corps that went in, the greatest of them first. ----
	TArray<AArmyPiece*, TInlineAllocator<4>> Going;
	TArray<int32, TInlineAllocator<4>> Sent; // (how many of the corps are in each)
	for (const int32 Id : Ask.Corps)
	{
		AArmyPiece* Piece = FindPieceOfCorps(Id);
		if (!Piece || !Piece->StandsInField() || Piece->IsHidden() || Piece->AreTroopsFighting() || Piece->IsSelfInHand() || Going.Contains(Piece))
		{
			continue;
		}
		int32 Many = 0, Place = 0;
		for (const FViewCorps& Unit : Piece->GetCorps())
		{
			Many += Ask.Corps.Contains(Unit.Id) ? 1 : 0;
		}
		while (Place < Going.Num() && Sent[Place] >= Many)
		{
			++Place;
		}
		Going.Insert(Piece, Place);
		Sent.Insert(Many, Place);
	}
	// (An enemy who was not seen there, or only as a flag, comes out of the ground he held all the same: those the attack
	// was made with set out from where an army of that province stands.)
	const bool bUnseen = Going.Num() == 0;
	const AArmyPiece* Like = bUnseen ? nullptr : Going[0]; // (whose size and snow those have who are of no piece)
	FVector2D First;
	if (!bUnseen)
	{
		First = WorldToMap(Going[0]->GetRestLocation());
	}
	else
	{
		if (!Data.Regions.IsValidIndex(Ask.From) || Ask.Attackers.Num() == 0)
		{
			return false;
		}
		First = WorldToMap(ArmySpot(Ask.From, 0));
		for (const AArmyPiece* Piece : Pieces)
		{
			if (!Piece || !Piece->IsArmy())
			{
				continue;
			}
			if (Piece->GetRegionId() == Ask.From && Piece->GetNationTag() == Ask.Attackers[0].Nation)
			{
				First = WorldToMap(Piece->GetRestLocation());
			}
			Like = Piece->StandsInField() && (!Like || Piece->GetRegionId() == Ask.Region) ? Piece : Like;
		}
		if (!Like)
		{
			return false;
		}
	}
	TSharedPtr<FTheaterFight> Made = MakeShared<FTheaterFight>();
	FTheaterFight& Now = *Made;
	Now.Region = Ask.Region;
	Now.Asked = World->GetTimeSeconds();
	Now.Skips = Ask.Skips;
	Now.Seed = static_cast<uint32>(Ask.Region * 131 + (FightsStaged++) * 7919 + 17);
	const FCampaignRegion& Region = Data.Regions[Ask.Region];

	// ---- Those they go at: an army that is seen there, else one of what the result says was there. ----
	Fight::FAsk Plan;
	FTroopsLent Theirs;
	AArmyPiece* Seen = nullptr;
	for (AArmyPiece* Piece : Pieces)
	{
		if (Piece && !Ask.bTown && Piece->GetRegionId() == Ask.Region && Piece->StandsInField() && !Going.Contains(Piece) && !Piece->IsHidden()
			&& Ask.Defenders.ContainsByPredicate([Piece](const FBattleUnit& Unit) { return Unit.Nation == Piece->GetNationTag(); })
			&& (!Seen || Piece->GetCorps().Num() > Seen->GetCorps().Num()))
		{
			Seen = Piece;
		}
	}
	FVector2D StandOn;
	if (Seen && LendTroops(Seen, TArray<int32>(), Theirs))
	{
		StandOn = WorldToMap(Seen->GetRestLocation());
		Now.Theirs = Seen;
		Now.TheirBearing = Theirs.Bearing;
	}
	else
	{
		MusterTroops(Ask.Defenders, Like->GetBaseRadius() / 7.0, Now.Seed, Theirs);
		Theirs.bOnSnow = Like->IsOnSnow();
		if (Ask.bTown)
		{
			// (before the houses, on the side they come from)
			const FVector2D Near(Data.bFar ? NearX(First.X, Region.Center.X) : First.X, First.Y);
			const FVector2D Out = (Near - Region.Center).GetSafeNormal();
			StandOn = Region.Center + Out * (TownRadius(Ask.Region) + 0.7 * Theirs.Army.Reach * Theirs.Metre / UnitScale);
		}
		else
		{
			StandOn = WorldToMap(ArmySpot(Ask.Region, 0));
		}
	}
	Now.Stand = SurfacePoint(StandOn.X, StandOn.Y, 0.0);
	Now.TheirTag = Theirs.Tag;
	Now.bTheirSnow = Theirs.bOnSnow;
	Now.TheirMetre = Theirs.Metre;
	Now.TheirMost = Theirs.Most;
	Plan.Theirs = Theirs.Army.Things;
	Plan.TheirReach = Theirs.Army.Reach;
	Now.Joint = FMath::Min(Theirs.Most, 1.25);

	// ---- The ways: over land all of it, round the towns. ----
	double Nearest = 0.0;
	if (bUnseen)
	{
		Going.Add(nullptr);
	}
	for (AArmyPiece* Piece : Going)
	{
		if (Now.Columns.Num() >= Fight::MostColumns)
		{
			break;
		}
		FTroopsLent Ours;
		FTheaterFight::FColumn Column;
		if (!Piece)
		{
			MusterTroops(Ask.Attackers, Like->GetBaseRadius() / 7.0, Now.Seed + 3u, Ours);
			Ours.bOnSnow = Like->IsOnSnow();
			Ours.bWhole = false; // (told off in front of whoever else is there, as some corps of an army are)
		}
		if ((Piece && !LendTroops(Piece, Ask.Corps, Ours)) || FightWay(Piece ? WorldToMap(Piece->GetRestLocation()) : First, StandOn, Column.Road) > 0.55
			|| std::any_of(Column.Road.Wet.begin(), Column.Road.Wet.end(), [](uint8_t bWet) { return bWet != 0; }))
		{
			continue;
		}
		Column.Piece = Piece;
		Column.Tag = Ours.Tag;
		Column.bOnSnow = Ours.bOnSnow;
		Column.bWhole = Ours.bWhole;
		Column.Metre = Ours.Metre;
		Column.Most = Ours.Most;
		Column.Bearing = Ours.Bearing;
		Column.Foot = FVector(Column.Road.At[0][0], Column.Road.At[0][1], Column.Road.At[0][2]);
		bool bMoves = true;
		if (Piece)
		{
			for (const FViewCorps& Unit : Piece->GetCorps())
			{
				if (Ask.Corps.Contains(Unit.Id))
				{
					Column.Corps.Add(Unit.Id);
					bMoves &= Ask.Onward.Contains(Unit.Id);
				}
			}
		}
		else
		{
			Column.Corps = Ask.Corps;
			bMoves = Ask.Onward.Num() > 0;
		}
		Column.bLies = bMoves && !Ask.bWon;
		Now.Joint = FMath::Min(Now.Joint, Ours.Most);
		Fight::FAsk::FColumnAsk Army;
		Army.Things = Ours.Army.Things;
		Army.Reach = Ours.Army.Reach;
		Army.Gap = Column.Road.Long() / Ours.Metre;
		Army.Against = Theirs.Army.Reach * Theirs.Metre / Ours.Metre;
		// (over a way too long to be crossed in the time the army keeps its place, and its spearhead is seen as it breaks cover)
		Column.bWhole &= Army.Gap - Army.Against - Army.Reach - 6.0 < Fight::MostWay;
		Army.bWhole = Column.bWhole;
		Army.bReturns = !bMoves;
		Nearest = Nearest <= 0.0 ? Column.Road.Long() : FMath::Min(Nearest, Column.Road.Long());
		Plan.Columns.push_back(Army);
		Now.Columns.Add(MoveTemp(Column));
	}
	if (Now.Columns.Num() == 0)
	{
		return false; // (no way over land: a crossing, or an island)
	}
	// (each side's reach at the size they are drawn while they fight)
	for (Fight::FAsk::FColumnAsk& Army : Plan.Columns)
	{
		Army.Against *= Now.Joint;
	}
	{
		// Which way those who are attacked look, and where the first of the others comes from.
		const std::array<double, 2> In = Now.Columns[0].Road.Way(Now.Columns[0].Road.Long() - 20.0 * Now.Columns[0].Metre, 40.0);
		const double Comes = BearingOf(FVector(-In[0], -In[1], 0.0));
		Now.TheirBearing = Seen ? Now.TheirBearing : Comes;
		Plan.Toward = ShortTurn(Comes - Now.TheirBearing);
	}
	Plan.bWon = Ask.bWon;
	Plan.bYielded = Ask.bYielded;
	Plan.Loss = Ask.Loss;
	Plan.TheirLoss = Ask.TheirLoss;
	Plan.Seed = Now.Seed;
	for (const FBattleUnit& Unit : Ask.Attackers) { Plan.Guns += Unit.Kind == TEXT("art") ? 1 : 0; }
	for (const FBattleUnit& Unit : Ask.Defenders) { Plan.TheirGuns += Unit.Kind == TEXT("art") ? 1 : 0; }
	Now.Plan = Fight::Plan(Plan);
	if (!Now.Plan.HasTroops())
	{
		return false; // (nobody who can go forward: a fort's garrison)
	}
	Now.Bodies.SetNum(static_cast<int32>(Now.Plan.Figures.size()));

	// ---- The ground it is fought on, for the eye. ----
	{
		const FTheaterFight::FColumn& Lead = Now.Columns[0];
		const Fight::FColumn& Way = Now.Plan.Columns[0];
		const double Fought = FMath::Min(Way.To - Way.From, Fight::Closing);
		const std::array<double, 3> Closest = Lead.Road.Spot((Way.To - 0.4 * Fought) * Lead.Metre);
		const FVector Front(Closest[0], Closest[1], Closest[2]);
		const std::array<double, 3> Leaves = Lead.Road.Spot((Way.To - Fought - Plan.Columns[0].Reach) * Lead.Metre);
		const FVector End(Lead.Road.At.back()[0], Lead.Road.At.back()[1], Lead.Road.At.back()[2]);
		Now.Middle = 0.5 * (Front + End);
		Now.Wide = FVector::Dist2D(FVector(Leaves[0], Leaves[1], Leaves[2]), End) + 2.0 * Theirs.Army.Reach * Theirs.Metre;
	}
	while (Fights.Num() >= 5)
	{
		DropFight(*Fights[0]);
		Fights.RemoveAt(0);
	}
	Fights.Add(Made);
	static bool bSaid = false;
	if (!bSaid)
	{
		bSaid = true;
		UE_LOG(LogTheater, Display, TEXT("True fight: %d armies, %d men and vehicles against %d, over %.0f metres of the models, %d shells, %d shots"), Now.Columns.Num(), Now.Plan.Attackers,
			static_cast<int32>(Now.Plan.Figures.size()) - Now.Plan.Attackers, Nearest / Now.Columns[0].Metre, static_cast<int32>(Now.Plan.Shells.size()), static_cast<int32>(Now.Plan.Shots.size()));
	}
	return true;
}

bool ACampaignMapActor::StageAttackOn(const FString& Human, const FStepArrow& Attack, const FCampaignView& After, double Skips)
{
	const bool bOverSea = ComesOverSea(Attack, After);
	if ((!Data.Regions.IsValidIndex(Attack.From) && !bOverSea) || !Data.Regions.IsValidIndex(Attack.To) || Attack.From == Attack.To)
	{
		return false;
	}
	FMapFightAsk Ask;
	Ask.bLanding = bOverSea;
	Ask.Region = Attack.To;
	Ask.From = Attack.From;
	Ask.Skips = Skips;
	Ask.bYielded = Attack.bYielded;
	Ask.bWon = Attack.bTaken || Attack.bSiege || Attack.bYielded;
	auto UnitOf = [](const FViewCorps& Corps)
	{
		FBattleUnit Unit;
		Unit.Nation = Corps.Nation;
		Unit.Kind = Corps.Kind.IsEmpty() ? FString(TEXT("inf")) : Corps.Kind;
		Unit.Men = Corps.Men;
		return Unit;
	};
	// Who stood where, as the table still has it. Those of them who are in the ground they attacked by now went in, and then as
	// many of the others as the attack was made with; a corps only seen from afar is shown for what it is once it has come out.
	TArray<const FViewCorps*> Stayed;
	double Men = 0.0, TheirMen = 0.0;
	auto Send = [&](const FViewCorps& Corps)
	{
		const FViewCorps* Now = After.FindCorps(Corps.Id);
		FBattleUnit Unit = UnitOf(Now && !Now->bDim ? *Now : Corps);
		Unit.Nation = Attack.Nation;
		Men += Unit.Men;
		Ask.Attackers.Add(Unit);
		Ask.Corps.Add(Corps.Id);
	};
	for (const AArmyPiece* Piece : Pieces)
	{
		if (!Piece || !Piece->IsArmy())
		{
			continue;
		}
		for (const FViewCorps& Corps : Piece->GetCorps())
		{
			if (!bOverSea && Corps.Region == Attack.From && Corps.Nation == Attack.Nation && !Corps.bReported)
			{
				const FViewCorps* Now = After.FindCorps(Corps.Id);
				if (Now && Now->Region != Attack.From)
				{
					Send(Corps);
					Ask.Onward.Add(Corps.Id);
				}
				else
				{
					Stayed.Add(&Corps);
				}
			}
			else if (Corps.Region == Attack.To && Corps.Nation == Human)
			{
				Ask.Defenders.Add(UnitOf(Corps));
				TheirMen += Corps.Men;
			}
		}
	}
	for (const FViewCorps& Corps : After.Corps)
	{
		// (and those who stand there now, and had not been seen before)
		if (Corps.Region == Attack.To && Corps.Nation == Attack.Nation && !Corps.bReported && Ask.Corps.Num() < Attack.Corps && !Ask.Corps.Contains(Corps.Id)
			&& !Stayed.ContainsByPredicate([&Corps](const FViewCorps* Other) { return Other->Id == Corps.Id; }))
		{
			Send(Corps);
			Ask.Onward.Add(Corps.Id);
		}
	}
	for (int32 K = 0; K < Stayed.Num() && Ask.Corps.Num() < Attack.Corps; ++K)
	{
		Send(*Stayed[K]);
	}
	if (Ask.Attackers.Num() == 0)
	{
		FBattleUnit Unit;
		Unit.Nation = Attack.Nation;
		Unit.Kind = TEXT("inf");
		Ask.Attackers.Add(Unit);
	}
	// (his army in the field is what they go at, where one is; else the town and its guard)
	const bool bField = Ask.Defenders.Num() > 0 && Pieces.ContainsByPredicate([&](const TObjectPtr<AArmyPiece>& Piece) { return Piece && Piece->GetRegionId() == Attack.To && Piece->GetNationTag() == Human && Piece->StandsInField(); });
	Ask.bTown = !bField;
	if (Ask.Defenders.Num() == 0)
	{
		FBattleUnit Guard;
		Guard.Nation = Human;
		Guard.Kind = TEXT("inf");
		Ask.Defenders.Add(Guard);
	}
	Ask.Loss = Men > 0.0 ? FMath::Clamp(Attack.Lost / Men, 0.0, 0.6) : 0.1;
	Ask.TheirLoss = TheirMen > 0.0 ? FMath::Clamp(Attack.TheirLost / TheirMen, 0.0, 0.6) : 0.3;
	return StageFight(Ask);
}

void ACampaignMapActor::CallOffFight()
{
	if (SeaFight.IsValid() && !SeaFight->bTold)
	{
		DropSeaFight();
	}
	for (int32 Index = Fights.Num() - 1; Index >= 0; --Index)
	{
		if (Fights[Index]->Plan.HasTroops() && !Fights[Index]->bTold)
		{
			DropFight(*Fights[Index]);
			Fights.RemoveAt(Index);
		}
	}
}

bool ACampaignMapActor::StageBarrage(int32 RegionId, const FVector& Where)
{
	UWorld* World = GetWorld();
	if (!TrueFightAsked() || !World || !TakeBillows())
	{
		return false;
	}
	if (Fights.ContainsByPredicate([RegionId, World](const TSharedPtr<FTheaterFight>& Kept) { return Kept->Region == RegionId && World->GetTimeSeconds() - Kept->Asked < (Kept->Plan.HasTroops() ? 20.0 : 9.0); }))
	{
		return true; // (it is being fought over already, or its wrecks still burn)
	}
	TSharedPtr<FTheaterFight> Made = MakeShared<FTheaterFight>();
	FTheaterFight& Now = *Made;
	Now.Region = RegionId;
	Now.Asked = Now.Began = World->GetTimeSeconds();
	Now.Seed = static_cast<uint32>(RegionId * 131 + (FightsStaged++) * 7919 + 17);
	Fight::FAsk Plan;
	Plan.Seed = Now.Seed;
	Plan.TheirReach = 9.0;
	Now.Plan = Fight::Plan(Plan);
	Now.Stand = Where;
	Now.Middle = Where;
	Now.TheirBearing = 360.0 * TheaterMapArmies::Throw(Now.Seed, 5u);
	Now.TheirMetre = 0.9 * UnitScale;
	Now.bReady = Now.bTold = Now.bHomeAgain = true;
	while (Fights.Num() >= 12)
	{
		DropFight(*Fights[0]);
		Fights.RemoveAt(0);
	}
	Fights.Add(Made);
	return true;
}

void ACampaignMapActor::DropFight(FTheaterFight& Gone)
{
	for (FTheaterFight::FBody& Body : Gone.Bodies)
	{
		if (UProceduralMeshComponent* Mesh = Body.Mesh.Get())
		{
			Mesh->DestroyComponent();
		}
		Body.Mesh.Reset();
	}
	for (const FTheaterFight::FLeft& Stays : Gone.LeftBehind)
	{
		if (UProceduralMeshComponent* Mesh = Stays.Mesh.Get())
		{
			Mesh->DestroyComponent();
		}
	}
	Gone.LeftBehind.Reset();
	for (const FTheaterFight::FCraft& Craft : Gone.Boats)
	{
		if (UProceduralMeshComponent* Hull = Craft.Hull.Get()) { Hull->DestroyComponent(); }
		if (UProceduralMeshComponent* Ramp = Craft.Ramp.Get()) { Ramp->DestroyComponent(); }
	}
	Gone.Boats.Reset();
	for (TWeakObjectPtr<UProceduralMeshComponent>* Part : { &Gone.Ship.Mesh, &Gone.Ship.Wake })
	{
		if (UProceduralMeshComponent* Mesh = Part->Get()) { Mesh->DestroyComponent(); }
		Part->Reset();
	}
	if (!Gone.bHomeAgain)
	{
		Gone.bHomeAgain = true;
		for (const FTheaterFight::FColumn& Column : Gone.Columns)
		{
			if (AArmyPiece* Piece = Column.Piece.Get()) { Piece->TroopsToFight(false); }
		}
		if (AArmyPiece* Piece = Gone.Theirs.Get()) { Piece->TroopsToFight(false); }
	}
}

void ACampaignMapActor::EndFights()
{
	DropSeaFight();
	for (const TSharedPtr<FTheaterFight>& Kept : Fights)
	{
		DropFight(*Kept);
	}
	Fights.Reset();
	TroopsFallen.Reset();
}

bool ACampaignMapActor::IsFightDecided() const
{
	const FTheaterFight* Held = HeldFight();
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!Held && SeaFight.IsValid() && !SeaFight->bTold)
	{
		return SeaFight->bReady ? Clock - SeaFight->Began >= TheaterMapSeaFight::ToldAt(SeaFight->Plan) && !AreFightsStopped() : Clock - SeaFight->Asked > 3.0;
	}
	return !Held || (Held->bReady ? Clock - Held->Began >= Held->Plan.HandsAt && !AreFightsStopped() : Clock - Held->Asked > 3.0);
}

bool ACampaignMapActor::IsFightBegun() const
{
	const FTheaterFight* Held = HeldFight();
	return Held ? Held->bReady : SeaFight.IsValid() && !SeaFight->bTold && SeaFight->bReady;
}

double ACampaignMapActor::FightStopsAt()
{
	return StoppedAt();
}

bool ACampaignMapActor::AreFightsStopped()
{
	return StoppedAt() > 0.0;
}

bool ACampaignMapActor::FightSeen(FVector& OutMiddle, double& OutWide) const
{
	const FTheaterFight* Held = HeldFight();
	if (!Held && SeaFight.IsValid() && !SeaFight->bTold)
	{
		OutMiddle = BesideEye(SeaFight->Middle);
		OutWide = SeaFight->Wide;
		return true;
	}
	if (!Held)
	{
		return false;
	}
	OutMiddle = BesideEye(Held->Middle);
	OutWide = Held->Wide;
	return true;
}

double ACampaignMapActor::FightSeconds(bool& bOutLanding) const
{
	const FTheaterFight* Held = HeldFight();
	bOutLanding = Held && Held->Plan.Boats.size() > 0;
	return Held ? FMath::Max(Held->Plan.HandsAt - Held->Skips, 0.0) : 0.0;
}

void ACampaignMapActor::TellFights(TMap<int32, FVector>& Before, TMap<int32, double>& FacedBefore, TSet<int32>& OutFromFight)
{
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// (What was seen to be hit is missing from its army for the rest of the month: a tank that burns on the field does not
	// drive on with the others.)
	auto Miss = [this](const FTheaterFight& From, int32 Column, const TArray<int32>& Corps, double Time)
	{
		FTroopsFallen Fell;
		Fell.Corps = Corps;
		for (const Fight::FFigure& One : From.Plan.Figures)
		{
			if (One.Column == Column && One.HitAt >= 0.0 && One.HitAt <= Time)
			{
				Fell.Things.Add(FVector(One.X, One.Y, static_cast<double>(One.What)));
			}
		}
		if (Corps.Num() > 0 && Fell.Things.Num() > 0)
		{
			TroopsFallen.Add(MoveTemp(Fell));
		}
	};
	for (const TSharedPtr<FTheaterFight>& Kept : Fights)
	{
		FTheaterFight& Told = *Kept;
		if (Told.bTold)
		{
			continue;
		}
		Told.bTold = true;
		if (!Told.bReady)
		{
			// (told before anyone was made to be seen: it is a fight like any other)
			DropFight(Told);
			Told.Columns.Reset();
			Told.Bodies.Reset();
			Fight::FAsk Bare;
			Bare.Seed = Told.Seed;
			Told.Plan = Fight::Plan(Bare);
			Told.Began = Clock;
			Told.bReady = true;
			continue;
		}
		const double Time = Clock - Told.Began;
		bool bAllOn = true;
		for (int32 C = 0; C < Told.Columns.Num(); ++C)
		{
			FTheaterFight::FColumn& Column = Told.Columns[C];
			const Fight::FColumn& Way = Told.Plan.Columns[static_cast<size_t>(C)];
			if (!Way.bOnward && !Column.bLies)
			{
				bAllOn = false;
				continue; // (they go back to where they stood, whatever the map is shown)
			}
			Column.LeftAt = FMath::Min(Column.LeftAt, Time);
			const double Along = Fight::Advance(Told.Plan, C, Time) * Column.Metre;
			const std::array<double, 3> At = Column.Road.Spot(Along);
			const std::array<double, 2> Heads = Column.Road.Way(Along, 30.0);
			for (const int32 Id : Column.Corps)
			{
				if (!Before.Contains(Id) && Way.bOnward)
				{
					Told.Fresh.Add(Id); // (nobody had seen it on the table: it is seen to march in from here all the same)
					Before.Add(Id, FVector::ZeroVector);
				}
				if (Before.Contains(Id))
				{
					Before.Add(Id, FVector(At[0], At[1], At[2]));
					FacedBefore.Add(Id, FMath::RadiansToDegrees(FMath::Atan2(Heads[1], Heads[0])));
					OutFromFight.Add(Id);
				}
			}
			if (AArmyPiece* Piece = Column.Piece.Get()) { Piece->TroopsToFight(false); }
			Column.Piece.Reset();
		}
		if (Told.Plan.bWon)
		{
			if (bAllOn && !Told.Plan.bYielded && Time > 1.4 * Told.Plan.Lead)
			{
				// (told early: those who have lost go now; not while boats still come in, which would be ashore at one bound)
				Told.Began = FMath::Min(Told.Began, Clock - (Told.Plan.Lead + Fight::Decides - 0.6));
			}
			for (const TWeakObjectPtr<AArmyPiece>& Beaten : { Told.Theirs, Told.Inland })
			{
				if (AArmyPiece* Piece = Beaten.Get())
				{
					TArray<int32> Its;
					for (const FViewCorps& Unit : Piece->GetCorps())
					{
						Told.TheirCorps.Add(Unit.Id);
						Its.Add(Unit.Id);
					}
					if (Beaten == Told.Theirs) { Miss(Told, INDEX_NONE, Its, Clock - Told.Began); }
					Piece->TroopsToFight(false);
				}
			}
			Told.Theirs.Reset();
			Told.Inland.Reset();
		}
		else if (const AArmyPiece* Held = Told.Theirs.Get())
		{
			TArray<int32> Its;
			for (const FViewCorps& Unit : Held->GetCorps()) { Its.Add(Unit.Id); }
			Miss(Told, INDEX_NONE, Its, 1e6);
		}
		for (int32 C = 0; C < Told.Columns.Num(); ++C)
		{
			Miss(Told, C, Told.Columns[C].Corps, Told.Plan.bWon ? Clock - Told.Began : 1e6);
		}
		Told.bHomeAgain = bAllOn && Told.Plan.bWon;
	}
}

void ACampaignMapActor::RetreatFromFights(const FCampaignView& View, TArray<FCorpsMove>& Marches)
{
	// (The rules say where a beaten army is afterwards, and not how it came there: it was found standing in the next province,
	// while those who had just fought ran off into the smoke. Those who are left of it go there now from where they fought.)
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	auto Send = [&Marches](int32 Id, int32 RegionId)
	{
		if (!Marches.ContainsByPredicate([Id](const FCorpsMove& March) { return March.CorpsId == Id; }))
		{
			FCorpsMove& Goes = Marches.AddDefaulted_GetRef();
			Goes.CorpsId = Id;
			Goes.Path.Add(RegionId);
		}
	};
	for (const TSharedPtr<FTheaterFight>& Kept : Fights)
	{
		for (const int32 Id : Kept->TheirCorps)
		{
			const FViewCorps* Unit = View.FindCorps(Id);
			if (!Unit || Unit->Region == Kept->Region || !Data.Regions.IsValidIndex(Unit->Region) || View.Glimpsed.Contains(Unit->Region))
			{
				continue;
			}
			Kept->TheyLeftAt = FMath::Min(Kept->TheyLeftAt, Clock - Kept->Began);
			Send(Id, Unit->Region);
		}
		Kept->TheirCorps.Reset();
		// (and attackers who were not on the table before march into the ground they took from where the fight has them)
		for (const int32 Id : Kept->Fresh)
		{
			const FViewCorps* Unit = View.FindCorps(Id);
			if (Unit && Unit->Region == Kept->Region)
			{
				Send(Id, Unit->Region);
			}
		}
		Kept->Fresh.Reset();
	}
}

void ACampaignMapActor::SweepFight(FTheaterFight& Now, double Time)
{
	// (An army stands round its flag in one place, whoever's it is: without this the winner's tank drove up onto the wreck of
	// the one it had beaten and seemed to burn, and so did the next tank of those who had held their ground.)
	if (Now.bSwept || !Now.bTold || Now.Bodies.Num() == 0 || (!Now.Plan.bWon && Time < Now.Plan.Lead + Fight::Home - SweepLasts))
	{
		return;
	}
	auto Room = [](EWhat What) { return Fight::IsMan(What) ? 0.6 : What == EWhat::Rider ? 1.0 : What == EWhat::Gun ? 2.0 : 2.6; }; // (metres to each side)
	const double From = Time + (Now.Plan.bWon ? 0.35 : 0.0);
	Now.PutOutAt.Init(1e9, static_cast<int32>(Now.Plan.Shells.size()));
	for (const TObjectPtr<AArmyPiece>& Piece : Pieces)
	{
		FTroopsLent Stands;
		if (!Piece || Piece->GetRegionId() != Now.Region || !LendTroops(Piece, TArray<int32>(), Stands))
		{
			continue;
		}
		Now.bSwept = true;
		const FVector Foot = BesideEye(Piece->GetRestLocation()) - BesideEye(Now.Stand) + Now.Stand; // (in the turn of the world it was staged in)
		const FVector Ahead = Level(Stands.Bearing), Right(-Ahead.Y, Ahead.X, 0.0);
		const double Metre = Stands.Metre * TheaterMapArmies::Grown(LastAskedDistance, Stands.Most);
		auto IsUnder = [&](const FVector& Place, double Wide)
		{
			for (const Fight::FThing& Thing : Stands.Army.Things)
			{
				if (FVector::DistSquared2D(Foot + (Ahead * Thing.X + Right * Thing.Y) * Metre, Place) < FMath::Square(Room(Thing.What) * Metre + Wide))
				{
					return true;
				}
			}
			return false;
		};
		for (int32 K = 0; K < Now.Bodies.Num(); ++K)
		{
			const Fight::FFigure& One = Now.Plan.Figures[static_cast<size_t>(K)];
			FTheaterFight::FBody& Body = Now.Bodies[K];
			if (Body.bShown && One.HitAt >= 0.0 && One.HitAt <= Time && IsUnder(Body.At, Room(One.What) * Body.Metre))
			{
				Body.SweptAt = From;
			}
		}
		for (int32 K = 0; K < Now.PutOutAt.Num(); ++K)
		{
			double Its = 0.0;
			const Fight::FShell& Shell = Now.Plan.Shells[static_cast<size_t>(K)];
			if (Shell.bFire && Shell.At <= Time)
			{
				const FVector Place = ShellPlace(Now, Shell, Its);
				if (IsUnder(Place, 4.0 * Its)) { Now.PutOutAt[K] = From; } // (one close behind a tank reads as the tank's own fire)
			}
		}
	}
	Now.bSwept = Now.bSwept || Time > Now.Plan.Lead + Fight::Home + 1.0; // (nobody has come)
}

void ACampaignMapActor::MakeFight(FTheaterFight& Now)
{
	// The figures, a few milliseconds of them a frame, hidden until all of them are there.
	const double Until = FPlatformTime::Seconds() + 0.005;
	const bool bFine = LastAskedDistance < 2.0 * TheaterMapArmies::FineUnder; // (the eye is on its way down to them)
	auto StandHidden = [this](const FMiniatureMesh& Made)
	{
		UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("FightFigure"));
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(true);
		Mesh->CreateMeshSection(0, Made.Vertices, Made.Triangles, Made.Normals, TArray<FVector2D>(), Made.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PieceMaterial);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		return Mesh;
	};
	for (int32 Done = 0; Now.Made < Now.Bodies.Num() && (Done == 0 || FPlatformTime::Seconds() < Until); ++Now.Made, ++Done)
	{
		const Fight::FFigure& One = Now.Plan.Figures[static_cast<size_t>(Now.Made)];
		const FTheaterFight::FColumn* Column = One.Column >= 0 ? &Now.Columns[One.Column] : nullptr;
		FMiniatureMesh Alone;
		StampTrooper(One.What, Column ? Column->Tag : Now.TheirTag, Column ? Column->bOnSnow : Now.bTheirSnow, bFine, One.Size, One.Own, Alone);
		if (Alone.Triangles.Num() == 0)
		{
			continue;
		}
		Now.Bodies[Now.Made].Mesh = StandHidden(Alone);
	}
	if (Now.Made < Now.Bodies.Num() || !MakeBoats(Now, Until) || !MakeEscort(Now))
	{
		return;
	}
	// (their tents and their lorry stay where they are while they fight)
	for (int32 C = -1; C < Now.Columns.Num(); ++C)
	{
		FMiniatureMesh Camp;
		FTheaterFight::FLeft Stays;
		Stays.Column = C;
		if ((C < 0 || Now.Columns[C].bWhole) && LendCamp(C < 0 ? Now.Theirs.Get() : Now.Columns[C].Piece.Get(), bFine, Camp, Stays.Foot, Stays.Most))
		{
			Stays.Mesh = StandHidden(Camp);
			const double Apart = 6.0 * (C < 0 ? Now.TheirMetre : Now.Columns[C].Metre);
			for (const FVector& Point : Camp.Vertices)
			{
				const int32 Near = Stays.Heaps.IndexOfByPredicate([&Point, Apart](const FTheaterFight::FLeft::FHeap& Heap) { return FVector::Dist2D(Heap.At, Point) < Apart; });
				if (Near != INDEX_NONE)
				{
					Stays.Heaps[Near].Wide = FMath::Max(Stays.Heaps[Near].Wide, FVector::Dist2D(Stays.Heaps[Near].At, Point));
				}
				else if (Stays.Heaps.Num() < 4)
				{
					FTheaterFight::FLeft::FHeap& Heap = Stays.Heaps.AddDefaulted_GetRef();
					Heap.At = Point;
					Heap.Wide = 0.2 * Apart;
				}
			}
			Now.LeftBehind.Add(Stays);
		}
	}
}

void ACampaignMapActor::MoveFight(FTheaterFight& Now, double Time)
{
	const double Eye = LastAskedDistance;
	const double Both = TheaterMapArmies::Grown(Eye, Now.Joint), Ends = Now.Plan.Lead + Fight::Home;
	MoveBoats(Now, Time, Both);
	MoveEscort(Now, Time, Both);
	for (int32 K = 0; K < Now.Bodies.Num(); ++K)
	{
		FTheaterFight::FBody& Body = Now.Bodies[K];
		const Fight::FFigure& One = Now.Plan.Figures[static_cast<size_t>(K)];
		const Fight::FPose Pose = Fight::Pose(Now.Plan, K, Time);
		const bool bOnward = One.Column >= 0 && Now.Plan.Columns[static_cast<size_t>(One.Column)].bOnward;
		// (those who go on into the ground they took are pieces of the map again from the moment it is told, but for what was hit by then)
		// (and those who held it stand there as the map's own again, or are on their way back)
		const bool bTheirsHome = One.Column < 0 && !Now.Plan.bWon && Now.bHomeAgain;
		const double LeftAt = One.Column >= 0 ? Now.Columns[One.Column].LeftAt : bTheirsHome ? 0.0 : Now.TheyLeftAt;
		UProceduralMeshComponent* Mesh = Body.Mesh.Get();
		Body.bShown = bPiecesShown && Pose.bShown && (Pose.bHit ? (bTheirsHome || One.HitAt <= LeftAt) && Time < Body.SweptAt + (Smokes(One.What) ? Fight::VeilGathers : SweepLasts) : Time < LeftAt);
		if (Mesh && Mesh->IsVisible() != Body.bShown)
		{
			Mesh->SetVisibility(Body.bShown);
		}
		if (!Body.bShown)
		{
			continue;
		}
		double Heading = 0.0;
		FVector At;
		if (One.Boat >= 0)
		{
			// (over the sea: straight in, every step of it from the water's edge)
			const FTheaterFight::FColumn& Column = Now.Columns[One.Column];
			// (in his boat and beside it as large as it is drawn, and nearer together or farther apart with that)
			const Fight::FBoat& Boat = Now.Plan.Boats[static_cast<size_t>(One.Boat)];
			const double Bow = Pose.bAboard ? Now.Boats[One.Boat].X : Boat.Ground, Before = Pose.X - Bow, By = 1.0 - FMath::Clamp(Before / 8.0, 0.0, 1.0);
			const double Size = Both, Wide = FMath::Lerp(1.0, Size, By);
			const double Along = Bow + Before * Wide, Aside = Boat.Y + (Pose.Y - Boat.Y) * Wide;
			Body.Metre = Column.Metre * Size;
			const std::array<double, 3> Mid = Column.Road.Spot(Along * Column.Metre);
			const std::array<double, 2> Heads = Column.Road.Way(Along * Column.Metre, 30.0);
			At = FVector(Mid[0] - Heads[1] * Aside * Column.Metre, Mid[1] + Heads[0] * Aside * Column.Metre, Mid[2]);
			Heading = BearingOf(FVector(Heads[0], Heads[1], 0.0)) + Pose.Turn;
		}
		else if (One.Column >= 0)
		{
			// From where it stands round its flag to its place in the attack, and back again where it goes back.
			const FTheaterFight::FColumn& Column = Now.Columns[One.Column];
			// (all by its own time: what was hit lies where it was hit, while the others go on, or go home)
			const double In = Fight::Smooth(0.05, 1.35, Pose.Moves - One.Late) * (bOnward ? 1.0 : 1.0 - Fight::Smooth(Fight::Home - 1.7, Fight::Home - 0.1, Pose.Moves));
			const double Grown = FMath::Lerp(TheaterMapArmies::Grown(Eye, Column.Most), Both, In);
			Body.Metre = Column.Metre * Grown;
			const double Along = Fight::Advance(Now.Plan, One.Column, Pose.Moves), Off = Pose.X - Along;
			const std::array<double, 3> Mid = Column.Road.Spot(Along * Column.Metre);
			const std::array<double, 2> Heads = Column.Road.Way(Along * Column.Metre, 30.0);
			const FVector Ahead(Heads[0], Heads[1], 0.0), Right(-Heads[1], Heads[0], 0.0);
			At = FVector(Mid[0], Mid[1], Mid[2]) + (Ahead * Off + Right * Pose.Y) * Body.Metre;
			Heading = BearingOf(Ahead) + Pose.Turn;
			if (In < 1.0 && Column.bWhole)
			{
				const FVector Ours = Level(Column.Bearing), Beside(-Ours.Y, Ours.X, 0.0);
				At = FMath::Lerp(Column.Foot + (Ours * One.X + Beside * One.Y) * Body.Metre, At, In);
				Heading = Across(Column.Bearing + One.Turn, Heading, In);
			}
		}
		else
		{
			const double In = Fight::Smooth(0.0, 1.0, Pose.Moves) * (Now.Plan.bWon ? 1.0 : 1.0 - Fight::Smooth(Ends - 1.0, Ends - 0.1, Pose.Moves));
			Body.Metre = Now.TheirMetre * FMath::Lerp(TheaterMapArmies::Grown(Eye, Now.TheirMost), Both, In);
			const FVector Ahead = Level(Now.TheirBearing), Right(-Ahead.Y, Ahead.X, 0.0);
			At = Now.Stand + (Ahead * Pose.X + Right * Pose.Y) * Body.Metre;
			Heading = Now.TheirBearing + Pose.Turn;
			if (Now.Boats.Num() > 0 && Now.Plan.bWon && Time > Now.Plan.Lead + Fight::Decides)
			{
				// (thrown off a beach of a narrow island: no farther than its other shore)
				auto Dry = [&](double Share)
				{
					const FVector2D On = WorldToMap(FMath::Lerp(At, Now.Stand, Share));
					return GroundAt(On.X, On.Y) > 0.0f;
				};
				if (!Dry(0.0))
				{
					double Wet = 0.0, Ashore = 1.0;
					for (int32 J = 0; J < 9; ++J)
					{
						const double Half = 0.5 * (Wet + Ashore);
						(Dry(Half) ? Ashore : Wet) = Half;
					}
					At = FMath::Lerp(At, Now.Stand, Ashore);
				}
			}
		}
		Body.Pace = Pose.Pace;
		// On the ground, tipped with it the way it points.
		const FVector Ahead = Level(Heading), Right(-Ahead.Y, Ahead.X, 0.0);
		const bool bTips = TheaterMapArmies::Rolls(One.What) || One.What == EWhat::Gun || One.What == EWhat::Rider || Pose.Fallen > 0.0;
		auto Under = [this](const FVector& Place)
		{
			const FVector2D On = WorldToMap(Place);
			return SurfacePoint(On.X, On.Y, 0.0).Z;
		};
		At.Z = Under(At);
		if (One.Boat >= 0 && (Pose.bAboard || Pose.X < Now.Plan.Shore + 30.0))
		{
			// (on the floor of his boat, and under water with her; on its ramp, in the water before the sand, and on the sand)
			const double Floor = Now.Boats[One.Boat].Sea + Pose.Deck * Body.Metre;
			auto Wades = [&](double Off)
			{
				const FVector2D On = WorldToMap(At + Ahead * (Off * Body.Metre));
				return GroundAt(On.X, On.Y) <= 0.0f ? 1.0 : 0.0;
			};
			At.Z = Pose.bAboard ? Floor : FMath::Lerp(FMath::Max(At.Z, Floor), Floor, (Wades(-0.7) + Wades(0.0) + Wades(0.7)) / 3.0);
		}
		double Climb = 0.0;
		if (bTips)
		{
			const double Half = 1.6 * Body.Metre;
			Climb = FMath::Clamp((Under(At + Ahead * Half) - Under(At - Ahead * Half)) / (2.0 * Half), -0.7, 0.7);
		}
		Body.Front = FVector(Ahead.X, Ahead.Y, Climb).GetSafeNormal();
		Body.Up = FVector::CrossProduct(Body.Front, Right);
		if (Pose.Fallen > 0.0)
		{
			// (forward onto his face, or thrown on his back)
			const double Lies = FMath::DegreesToRadians(83.0 * Pose.Fallen * (TheaterMapArmies::Throw(One.Own, 41u) < 0.6 ? 1.0 : -1.0));
			const FVector Front = Body.Front, Up = Body.Up;
			Body.Up = Up * FMath::Cos(Lies) + Front * FMath::Sin(Lies);
			Body.Front = Front * FMath::Cos(Lies) - Up * FMath::Sin(Lies);
			At.Z += 0.16 * Body.Metre * Pose.Fallen;
		}
		if (Pose.bHit)
		{
			Body.Struck = At;
			Body.bStruck = true;
			// (what is left of it goes into the ground at the end, a little at a time)
			At.Z -= 2.6 * Body.Metre * FMath::Max(Fight::Smooth(Fight::WreckLasts - 6.0, Fight::WreckLasts, Time - One.HitAt), Smokes(One.What) ? 0.0 : 1.0 - StillThere(Time, Body.SweptAt));
			if (One.Boat >= 0 && !Pose.bAboard && !Smokes(One.What))
			{
				// (a man who falls in the water goes under)
				const FVector2D On = WorldToMap(At);
				At.Z -= GroundAt(On.X, On.Y) <= 0.0f ? 1.1 * Body.Metre * Fight::Smooth(0.35, 1.7, Time - One.HitAt) : 0.0;
			}
			if (!Body.bBurnt && Time > One.HitAt + 0.10 && (Fight::IsVehicle(One.What) || One.What == EWhat::Gun))
			{
				Body.bBurnt = true;
				CharFigure(Now, K);
			}
		}
		Body.At = At;
		if (Mesh)
		{
			const FMatrix Turned(-Body.Front, -Right, Body.Up, FVector::ZeroVector); // (a model's front is toward its own -X)
			Mesh->SetWorldTransform(FTransform(Turned.ToQuat(), BesideEye(At), FVector(Body.Metre)));
		}
	}
	FollowShots(Now, Time);
	// The flags of the armies that go, carried forward with them; and their troops, put away as long as they fight.
	for (FTheaterFight::FLeft& Stays : Now.LeftBehind)
	{
		// (until those who left it are there again themselves; or have gone from there for good, and then it goes in the smoke of what they burn)
		const bool bGivenUp = Stays.Column >= 0 ? Now.Plan.Columns[static_cast<size_t>(Stays.Column)].bOnward && Time >= Now.Columns[Stays.Column].LeftAt : Now.bTold && Now.Plan.bWon;
		Stays.GoneAt = bGivenUp ? FMath::Min(Stays.GoneAt, Time) : Stays.GoneAt;
		const bool bThere = bPiecesShown && (bGivenUp ? Time < Stays.GoneAt + Fight::VeilGathers : !Now.bHomeAgain && Time < Ends && (Stays.Column < 0 || Time < Now.Columns[Stays.Column].LeftAt));
		if (UProceduralMeshComponent* Mesh = Stays.Mesh.Get())
		{
			if (Mesh->IsVisible() != bThere)
			{
				Mesh->SetVisibility(bThere);
			}
			if (bThere)
			{
				Mesh->SetWorldTransform(FTransform(FQuat::Identity, BesideEye(Stays.Foot), FVector(TheaterMapArmies::Grown(Eye, Stays.Most))));
			}
		}
	}
	if (!Now.bHomeAgain)
	{
		const bool bHome = Time >= Ends;
		for (int32 C = 0; C < Now.Columns.Num(); ++C)
		{
			FTheaterFight::FColumn& Column = Now.Columns[C];
			AArmyPiece* Piece = Column.Piece.Get();
			if (!Column.bWhole)
			{
				continue; // (the rest of that army stands where it stood)
			}
			if (!Piece || (Column.bOut && !Piece->AreTroopsFighting()))
			{
				Column.LeftAt = FMath::Min(Column.LeftAt, Time); // (taken up, or sent elsewhere, before it was back)
				continue;
			}
			if (bHome)
			{
				Piece->TroopsToFight(false);
				continue;
			}
			const std::array<double, 3> Flag = Column.Road.Spot(Fight::Advance(Now.Plan, C, Time) * Column.Metre);
			const FVector Carried(Flag[0], Flag[1], Flag[2]);
			Piece->TroopsToFight(true, &Carried);
			Column.bOut = true;
		}
		if (AArmyPiece* Piece = Now.Theirs.Get())
		{
			Piece->TroopsToFight(!bHome);
		}
		Now.bHomeAgain = bHome;
	}
}

void ACampaignMapActor::FollowShots(FTheaterFight& Now, double Time)
{
	const Fight::FPlan& Plan = Now.Plan;
	Now.Fired.SetNum(static_cast<int32>(Plan.Shots.size()));
	const FVector Ahead = Level(Now.TheirBearing), Right(-Ahead.Y, Ahead.X, 0.0);
	for (size_t K = 0; K < Plan.Shots.size(); ++K)
	{
		const Fight::FShot& Shot = Plan.Shots[K];
		const double Age = Time - Shot.At;
		if (Age < 0.0)
		{
			break; // (they are in the order they are fired)
		}
		FTheaterFight::FFired& One = Now.Fired[static_cast<int32>(K)];
		const FTheaterFight::FBody& By = Now.Bodies[Shot.By];
		if (One.bStruck || (!One.bFired && !By.bShown))
		{
			continue;
		}
		if (!One.bFired)
		{
			One.bFired = true;
			One.Metre = One.MarkMetre = By.Metre;
			One.Front = By.Front;
			One.Muzzle = By.At + By.Up * (2.1 * By.Metre) + By.Front * (4.3 * By.Metre);
			if (Shot.By < Plan.Attackers)
			{
				One.Mark = Now.Stand + (Ahead * Shot.X + Right * Shot.Y) * Now.TheirMetre;
			}
			else
			{
				const std::array<double, 3> Mid = Now.Columns[0].Road.Spot(Fight::Advance(Plan, 0, Shot.At) * Now.Columns[0].Metre);
				One.Mark = FVector(Mid[0], Mid[1], Mid[2]) + FVector(Shot.X, Shot.Y, 0.0) * One.Metre;
			}
		}
		if (Shot.On >= 0 && Now.Bodies.IsValidIndex(Shot.On) && Now.Bodies[Shot.On].bShown)
		{
			const FTheaterFight::FBody& On = Now.Bodies[Shot.On];
			const double HitAt = Plan.Figures[static_cast<size_t>(Shot.On)].HitAt;
			const bool bKills = HitAt >= 0.0 && FMath::Abs(HitAt - Shot.At) < 0.5;
			One.MarkMetre = On.Metre;
			One.Mark = On.At + (bKills ? FVector::ZeroVector : FVector(Shot.X, Shot.Y, 0.0) * (0.6 * On.Metre));
		}
		One.bStruck = Age >= ShellFlies;
	}
}

void ACampaignMapActor::SoundFight(FTheaterFight& Now, double Time)
{
	// What it sounds like, as it happens: the battle, the guns behind it, the nearer shells, the tanks' guns, and a tank that
	// blows up. One of a kind at a time: too many in a row are a drum roll.
	const Fight::FPlan& Plan = Now.Plan;
	const double Since = Now.Heard;
	Now.Heard = Time;
	if (Plan.Boats.size() > 0)
	{
		// (the ships' guns first, where the press that sent them in has not been heard with them; and the battle as the first ramps go down)
		if (Since < 0.0 && Now.Skips > 0.0)
		{
			CampaignSounds::Play(this, TEXT("ship_guns"), 0.5f);
		}
		if (!Now.bAshoreHeard && Time > Plan.Lead - 0.6)
		{
			Now.bAshoreHeard = true;
			CampaignSounds::Play(this, TEXT("battle"), Plan.bYielded ? 0.4f : 0.75f);
		}
		for (const Fight::FBoat& Boat : Plan.Boats)
		{
			if (Boat.HitAt >= 0.0 && Boat.HitAt > Since && Boat.HitAt <= Time)
			{
				CampaignSounds::Play(this, TEXT("explosion"), 0.60f, 0.80f);
				Now.LastBang = Time;
			}
		}
	}
	else if (Since < 0.0)
	{
		CampaignSounds::Play(this, TEXT("battle"), Plan.bYielded ? 0.45f : 0.8f);
		if (Plan.Shells.size() > 0)
		{
			CampaignSounds::Play(this, TEXT("field_gun"), 0.40f, 0.85f);
			CampaignSounds::PlayLater(this, TEXT("field_gun"), 1.1f, 0.35f);
		}
	}
	auto IsNow = [Since, Time](double At) { return At > Since && At <= Time; };
	// (the destroyer's own guns, deep; not every salvo, and the shells that fall with one are drowned by it)
	for (size_t K = 0; Now.Ship.bShown && K < Plan.Escort.Fires.size(); ++K)
	{
		if (IsNow(Plan.Escort.Fires[K]) && Time - Now.LastSalvo > 1.9)
		{
			CampaignSounds::Play(this, TEXT("field_gun"), 0.40f, 0.74f + 0.05f * static_cast<float>(TheaterMapArmies::Throw(Now.Seed, static_cast<uint32>(K) + 930u)));
			Now.LastSalvo = Now.LastBang = Time;
		}
	}
	for (const Fight::FFigure& One : Plan.Figures)
	{
		if (One.HitAt >= 0.0 && IsNow(One.HitAt) && (Fight::IsVehicle(One.What) || One.What == EWhat::Gun) && Time < Now.Columns[0].LeftAt)
		{
			CampaignSounds::Play(this, TEXT("explosion"), 0.60f, 0.80f);
			Now.LastBang = Time;
		}
	}
	for (const Fight::FShell& Shell : Plan.Shells)
	{
		if (IsNow(Shell.At) && Time - Now.LastBang > 0.42)
		{
			CampaignSounds::Play(this, TEXT("explosion"), static_cast<float>(0.20 + 0.14 * Shell.Size), static_cast<float>(1.12 - 0.16 * Shell.Size));
			Now.LastBang = Time;
		}
	}
	for (const Fight::FShot& Shot : Plan.Shots)
	{
		if (IsNow(Shot.At) && Time - Now.LastShot > 0.35 && Now.Bodies[Shot.By].bShown)
		{
			CampaignSounds::Play(this, TEXT("tank_gun"), 0.34f, 0.96f + 0.08f * static_cast<float>(TheaterMapArmies::Throw(Now.Seed, static_cast<uint32>(Shot.By) + 900u)));
			Now.LastShot = Time;
		}
	}
}

void ACampaignMapActor::CharFigure(FTheaterFight& Now, int32 Which)
{
	FTheaterFight::FBody& Body = Now.Bodies[Which];
	UProceduralMeshComponent* Mesh = Body.Mesh.Get();
	if (!Mesh)
	{
		return;
	}
	const Fight::FFigure& One = Now.Plan.Figures[static_cast<size_t>(Which)];
	const FTheaterFight::FColumn* Column = One.Column >= 0 ? &Now.Columns[One.Column] : nullptr;
	FMiniatureMesh Alone;
	StampTrooper(One.What, Column ? Column->Tag : Now.TheirTag, Column ? Column->bOnSnow : Now.bTheirSnow, LastAskedDistance < 2.0 * TheaterMapArmies::FineUnder, One.Size, One.Own, Alone);
	for (int32 K = 0; K < Alone.Colors.Num(); ++K)
	{
		// (soot, thickest on top, and the steel burnt to a dull red-brown lower down)
		const FLinearColor Coat = FLinearColor(Alone.Colors[K]);
		const float Red = 0.35f * static_cast<float>(FMath::Clamp(1.0 - 0.5 * Alone.Vertices[K].Z, 0.0, 1.0));
		FLinearColor Burnt(0.13f * Coat.R + 0.012f + 0.030f * Red, 0.13f * Coat.G + 0.011f + 0.012f * Red, 0.13f * Coat.B + 0.010f);
		FColor Laid = Burnt.ToFColor(true);
		Laid.A = Alone.Colors[K].A;
		Alone.Colors[K] = Laid;
	}
	Mesh->CreateMeshSection(0, Alone.Vertices, Alone.Triangles, Alone.Normals, TArray<FVector2D>(), Alone.Colors, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, PieceMaterial);
}

void ACampaignMapActor::UpdateFights()
{
	UpdateSeaFight();
	if (Fights.Num() == 0)
	{
		return;
	}
	THEATER_SPEED_SCOPE(UpdateFights);
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (int32 Index = Fights.Num() - 1; Index >= 0; --Index)
	{
		FTheaterFight& Now = *Fights[Index];
		if (!Now.bReady)
		{
			MakeFight(Now);
			if (Now.Made < Now.Bodies.Num() || Now.BoatsMade < Now.Boats.Num() || (Now.Plan.Escort.bThere && !Now.Ship.bMade))
			{
				continue;
			}
			Now.bReady = true;
			Now.Began = Clock - Now.Skips;
		}
		if (AreFightsStopped() && Clock - Now.Began > StoppedAt())
		{
			Now.Began = Clock - StoppedAt();
		}
		const double Time = Clock - Now.Began;
		if (Time > Fight::Clear || Time < -1.0)
		{
			DropFight(Now);
			Fights.RemoveAt(Index);
			continue;
		}
		if (Now.Bodies.Num() > 0)
		{
			SweepFight(Now, Time);
			MoveFight(Now, Time);
			SoundFight(Now, Time);
		}
	}
}

void ACampaignMapActor::DrawFights(const FRaidBrush& Brush)
{
	DrawSeaFight(Brush);
	THEATER_SPEED_SCOPE(DrawFights);
	const double U = UnitScale;
	const bool bClose = Brush.Distance < 5200.0, bTop = Brush.Distance > 9000.0;
	const double Sees = Brush.Distance * 1.6 + 2500.0;
	const FVector Aside(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
	// (all bursts first, then drawn: how much of each one is drawn hangs on how many are younger)
	struct FBlast
	{
		FVector At;
		double Age, Big;
		uint32 Own;
	};
	TArray<FBlast> Booms;
	auto Burst = [&](const FVector& At, double Age, uint32 Own, double Big)
	{
		if (Age >= 0.0 && Age < Shape::BurstLasts)
		{
			Booms.Add({ At, Age, Big, Own });
		}
	};
	auto DrawBlast = [&](const FBlast& Blast, int32 Younger)
	{
		const FVector At = Blast.At;
		const double Big = Blast.Big;
		Brush.NewHeap(At);
		Shape::Burst(Blast.Age, Blast.Own, bClose ? Shape::WholeOf(Younger) : 0.0, [&](Shape::EKindOfPuff Kind, double Along, double Beside, double Rise, double Radius, double Red, double Green, double Blue, double Alpha, double Worn, uint32 Which)
		{
			const FVector Place = At + Brush.Downwind * (Along * Big) + Aside * (Beside * Big) + FVector(0.0, 0.0, Rise * Big);
			const FLinearColor Ink(static_cast<float>(Red), static_cast<float>(Green), static_cast<float>(Blue));
			if (Kind == Shape::Glow)
			{
				Brush.Light(Place, Radius * Big, Ink, static_cast<float>(Alpha));
			}
			else
			{
				Brush.Lump(Place, Radius * Big, Ink, static_cast<float>(Alpha), Worn, Which);
			}
		});
	};
	auto Burn = [&](const FVector& At, double Age, uint32 Own, double Flames, double Smokes, double SweptAt)
	{
		// (where the ground is cleared for those who come to stand there the flames die at once, but the smoke that had risen drifts off by itself)
		const double Out = FMath::Max(Brush.Now - SweptAt, 0.0);
		const float Strong = static_cast<float>(Shape::FireAt(Age)), Still = static_cast<float>(StillThere(Brush.Now, SweptAt));
		const float Hangs = Strong * static_cast<float>(1.0 - Fight::Smooth(0.0, SmokeDrifts, Out));
		TheaterMapSmoke::FPlume Smoke = TheaterMapSmoke::Burning();
		Smoke.Count = bTop ? 7 : 14;
		Smoke.Out = Out;
		if (Age < 0.0 || Hangs <= 0.01f)
		{
			return;
		}
		Brush.NewHeap(At + FVector(0.0, 0.0, 0.1 * Flames)); // (over what the burst itself threw up)
		if (!bTop && Strong * Still > 0.01f)
		{
			Brush.Blaze(At, static_cast<int32>(Own % 9973u), Flames, Strong * Still);
		}
		Brush.Fume(At + FVector(0.0, 0.0, 0.75 * Flames), static_cast<int32>(Own % 9973u), Smokes, Smoke, Hangs, 1.3 * U * Age, 0.55f * Brush.Moon * Strong * Still * static_cast<float>(Shape::Flickers(Brush.Now, Own % 97u)));
	};
	// Smoke that wells up over a thing, hides it, and drifts off when it is no longer there.
	auto Shroud = [&](const FVector& Over, double Metre, double Large, double Since, uint32 Own, const FLinearColor& Ink)
	{
		const double Thick = Since > 0.0 && Since < Fight::VeilLasts ? Fight::Veil(Since) : 0.0;
		if (Thick < 0.01)
		{
			return;
		}
		const FVector Eyeward = (Brush.Eye - Over).GetSafeNormal(), Aside(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
		const double Drifts = FMath::Max(Since - 0.6 * Fight::VeilGathers, 0.0);
		Brush.NewHeap(Over + Eyeward * Metre);
		for (uint32 J = 0; J < 6u; ++J)
		{
			const double A = TheaterMapArmies::Throw(Own, 700u + J * 3u) - 0.5, B = TheaterMapArmies::Throw(Own, 701u + J * 3u) - 0.5, C = TheaterMapArmies::Throw(Own, 702u + J * 3u);
			Brush.Lump(Over + (Brush.Downwind * (Large * 3.4 * A + (1.6 + 1.8 * C) * Drifts) + Aside * (Large * 3.0 * B) + FVector(0.0, 0.0, (0.4 + 0.9 * C) * (0.6 + Drifts)) + Eyeward * 2.6) * Metre,
				Large * (2.1 + 0.9 * C + 0.7 * Drifts) * Metre, Ink, static_cast<float>(FMath::Min(1.1 * Thick, 0.95)), 0.25 + 0.55 * FMath::Min(Drifts / 1.6, 1.0), Own * 3u + 700u + J);
		}
	};
	for (const TSharedPtr<FTheaterFight>& Kept : Fights)
	{
		const FTheaterFight& Now = *Kept;
		const FVector Turned = BesideEye(Now.Stand) - Now.Stand; // (the turn of the world it is shown in)
		if (!Now.bReady || FVector::DistSquared2D(Now.Stand + Turned, Brush.Focus) > Sees * Sees)
		{
			continue;
		}
		const double Time = Brush.Now - Now.Began;
		const Fight::FPlan& Plan = Now.Plan;
		auto OnGround = [&](const FVector& Place, bool& bOutSea)
		{
			const FVector2D On = WorldToMap(Place);
			bOutSea = GroundAt(On.X, On.Y) <= 0.0f;
			return SurfacePoint(On.X, On.Y, 0.1) + Turned;
		};
		// ---- The shells. ----
		for (size_t K = 0; K < Plan.Shells.size(); ++K)
		{
			const Fight::FShell& Shell = Plan.Shells[K];
			const double Age = Time - Shell.At;
			if (Age < 0.0 || (Age > Shape::BurstLasts && !Shell.bFire) || Age > Shape::FireLasts)
			{
				continue;
			}
			double Metre = Now.TheirMetre;
			bool bSea = false;
			const FVector At = OnGround(ShellPlace(Now, Shell, Metre), bSea);
			if (bSea)
			{
				continue;
			}
			const uint32 Own = Now.Seed * 131u + static_cast<uint32>(K) * 17u;
			Burst(At, Age, Own, 2.5 * Metre * Shell.Size);
			if (Shell.bFire)
			{
				Burn(At, Age, Own, 0.62 * Metre * Shell.Size, 1.15 * Metre * Shell.Size, Now.Began + (Now.PutOutAt.IsValidIndex(static_cast<int32>(K)) ? Now.PutOutAt[static_cast<int32>(K)] : 1e9));
			}
		}
		if (Now.Bodies.Num() == 0)
		{
			continue;
		}
		// ---- (over the sea) The boats: foam, what falls into the water round them, and the one that is struck. ----
		if (Plan.Boats.size() > 0)
		{
			DrawEscort(Now, Brush, Time, Turned);
			DrawBoats(Now, Brush, Time, Turned);
			DrawVeils(Now, Brush, Time, Turned);
			for (int32 K = 0; K < Now.Boats.Num(); ++K)
			{
				const Fight::FBoat& Boat = Plan.Boats[static_cast<size_t>(K)];
				const FTheaterFight::FCraft& Craft = Now.Boats[K];
				if (Boat.HitAt < 0.0 || Time < Boat.HitAt)
				{
					continue;
				}
				// (over where she went down, not with her)
				const FVector Struck = FVector(Craft.At.X, Craft.At.Y, Craft.Sea) + Turned - Craft.Front * (0.5 * Boat.Long() * Craft.Metre);
				Burst(Struck + FVector(0.0, 0.0, 0.8 * Craft.Metre), Time - Boat.HitAt, Boat.Own, 2.3 * Craft.Metre);
				Burn(Struck + FVector(0.0, 0.0, 0.7 * Craft.Metre), Time - Boat.HitAt, Boat.Own, 0.85 * Craft.Metre, 1.5 * Craft.Metre, Now.Began + Boat.HitAt + Fight::BoatSinks - 1.6);
			}
		}
		// ---- What is hit: a tank blows up and burns, a man goes down in a spurt of earth. ----
		for (int32 K = 0; K < Now.Bodies.Num(); ++K)
		{
			const Fight::FFigure& One = Plan.Figures[static_cast<size_t>(K)];
			const FTheaterFight::FBody& Body = Now.Bodies[K];
			const double Age = Time - One.HitAt;
			if (One.HitAt < 0.0 || Age < 0.0)
			{
				continue;
			}
			const bool bBurns = Smokes(One.What);
			if (bBurns && Body.bStruck)
			{
				// (what it threw up hangs there, and the smoke of its fire, also when the wreck itself is cleared away)
				Burst(Body.Struck + Turned + FVector(0.0, 0.0, 0.8 * Body.Metre), Age, One.Own, 1.9 * Body.Metre);
				Burn(Body.Struck + Turned + FVector(0.0, 0.0, 1.2 * Body.Metre), Age, One.Own, 0.75 * Body.Metre, 1.35 * Body.Metre, Now.Began + Body.SweptAt);
				Shroud(Body.Struck + Turned, Body.Metre, One.What == EWhat::Gun ? 0.75 : 1.0, Time - Body.SweptAt, One.Own, FLinearColor(0.115f, 0.106f, 0.097f));
			}
			else if (Body.bShown && !bBurns && Age < 1.4 && bClose)
			{
				const FVector At = Body.At + Turned;
				Brush.NewHeap(At);
				Brush.Lump(At + FVector(0.0, 0.0, (0.4 + 0.7 * Age) * Body.Metre), (0.5 + 0.9 * Age) * Body.Metre, FLinearColor(0.30f, 0.25f, 0.19f), 0.55f * static_cast<float>(FMath::Square(1.0 - Age / 1.4)), 0.3 + 0.5 * Age, One.Own);
			}
		}
		// ---- What they leave behind for good: they set fire to it. ----
		for (const FTheaterFight::FLeft& Stays : Now.LeftBehind)
		{
			const double Metre = Stays.Column >= 0 ? Now.Columns[Stays.Column].Metre : Now.TheirMetre, Grown = TheaterMapArmies::Grown(LastAskedDistance, Stays.Most);
			for (int32 K = 0; K < Stays.Heaps.Num(); ++K)
			{
				const FTheaterFight::FLeft::FHeap& Heap = Stays.Heaps[K];
				Shroud(BesideEye(Stays.Foot) + Heap.At * Grown, Metre * Grown, FMath::Clamp(Heap.Wide / (3.2 * Metre), 0.6, 1.4), Time - Stays.GoneAt, Now.Seed + 9973u * static_cast<uint32>(K + 5 * Stays.Column + 7), FLinearColor(0.21f, 0.19f, 0.165f));
			}
		}
		// ---- The dust behind what drives. ----
		if (bClose)
		{
			const bool bSandy = Data.Regions.IsValidIndex(Now.Region) && Data.Regions[Now.Region].Terrain == TEXT("desert");
			for (int32 K = 0; K < Now.Bodies.Num(); ++K)
			{
				const FTheaterFight::FBody& Body = Now.Bodies[K];
				if (!Body.bShown || Body.Pace < 1.2 || !Fight::IsVehicle(Plan.Figures[static_cast<size_t>(K)].What))
				{
					continue;
				}
				const FLinearColor Ink = Now.bTheirSnow ? FLinearColor(0.60f, 0.62f, 0.66f) : bSandy ? FLinearColor(0.62f, 0.53f, 0.39f) : FLinearColor(0.38f, 0.33f, 0.26f);
				Brush.NewHeap(Body.At + Turned);
				for (int32 J = 0; J < 4; ++J)
				{
					const double Old = (J + FMath::Frac(Brush.Now * 1.6 + K * 0.37)) / 4.0;
					Brush.Lump(Body.At + Turned - Body.Front * ((2.6 + 9.0 * Old) * Body.Metre) + FVector(0.0, 0.0, (0.5 + 1.3 * Old) * Body.Metre), (0.9 + 2.0 * Old) * Body.Metre, Ink,
						0.42f * static_cast<float>(FMath::Min(Body.Pace / 8.0, 1.0) * FMath::Min(1.0, 6.0 * Old) * FMath::Square(1.0 - Old)), 0.3 + 0.6 * Old, static_cast<uint32>(K * 31 + J));
				}
			}
		}
		// ---- The tanks' guns: flash and smoke at the muzzle, the shell's streak, and where it strikes. ----
		for (size_t K = 0; K < Plan.Shots.size(); ++K)
		{
			const double Age = Time - Plan.Shots[K].At;
			if (Age < 0.0)
			{
				break; // (they are in the order they are fired)
			}
			if (!Now.Fired.IsValidIndex(static_cast<int32>(K)) || !Now.Fired[static_cast<int32>(K)].bFired || Age > ShellFlies + Shape::BurstLasts / ShotAges)
			{
				continue;
			}
			const FTheaterFight::FFired& One = Now.Fired[static_cast<int32>(K)];
			const FVector Muzzle = One.Muzzle + Turned;
			const uint32 Own = Now.Seed * 311u + static_cast<uint32>(K) * 29u;
			if (Age < 0.10)
			{
				const float Left = static_cast<float>(1.0 - Age / 0.10);
				Brush.Light(Muzzle, 2.6 * One.Metre, FLinearColor(1.0f, 0.62f, 0.24f), 0.55f * Left);
				Brush.Flash(Muzzle + One.Front * (1.0 * One.Metre), One.Front, 1.7 * One.Metre, 0.55 * One.Metre, FLinearColor(1.0f, 0.80f, 0.42f), 0.95f * Left);
			}
			if (Age < 1.5 && bClose)
			{
				Brush.NewHeap(Muzzle);
				Brush.Lump(Muzzle + One.Front * ((0.8 + 1.4 * Age) * One.Metre) + Brush.Downwind * (0.8 * Age * One.Metre), (0.6 + 1.5 * Age) * One.Metre, FLinearColor(0.50f, 0.48f, 0.44f), 0.50f * static_cast<float>(FMath::Square(1.0 - Age / 1.5)), 0.2 + 0.5 * Age, Own);
			}
			if (Age < ShellFlies)
			{
				const FVector Going = One.Mark - One.Muzzle;
				Brush.Flash(Muzzle + Going * (Age / ShellFlies), Going.GetSafeNormal(), 2.4 * One.Metre, 0.17 * One.Metre, FLinearColor(1.0f, 0.86f, 0.55f), 0.9f);
				continue;
			}
			bool bSea = false;
			const FVector At = OnGround(One.Mark, bSea);
			if (!bSea)
			{
				Burst(At, (Age - ShellFlies) * ShotAges, Own, 1.15 * One.MarkMetre);
			}
		}
		// ---- The machine guns: one round in five is seen, and it is yellow. ----
		if (!bTop)
		{
			const long long Last = static_cast<long long>(FMath::FloorToDouble(Time / Fight::Beat)), Many = static_cast<long long>(Fight::RoundFlies / Fight::Beat) + 1;
			for (long long Which = FMath::Max<long long>(Last - Many, 0); Which <= Last; ++Which)
			{
				Fight::FRound Round;
				if (!Fight::RoundAt(Plan, Which, Round))
				{
					continue;
				}
				const double Age = Time - Round.Fired;
				const FTheaterFight::FBody& By = Now.Bodies[Round.By];
				const FTheaterFight::FBody& On = Now.Bodies[Round.On];
				if (Age < 0.0 || Age > Fight::RoundFlies || !By.bShown || !On.bShown)
				{
					continue;
				}
				const FVector From = By.At + Turned + FVector(0.0, 0.0, 1.35 * By.Metre) + By.Front * (0.9 * By.Metre);
				const FVector To = On.At + Turned + FVector(0.0, 0.0, 1.0 * On.Metre) + FVector(Round.WideX, Round.WideY, 0.3 * Round.WideX) * On.Metre;
				const FVector Going = To - From;
				const double Wide = FMath::Max(0.085 * By.Metre, 0.00030 * Brush.Distance);
				Brush.Flash(From + Going * (1.15 * Age / Fight::RoundFlies), Going.GetSafeNormal(), 1.5 * By.Metre, Wide, FLinearColor(1.0f, 0.88f, 0.34f), 0.95f);
				if (Age < 0.05)
				{
					// (a tongue of fire at the muzzle: a round light alone read as a pale ball beside the man)
					Brush.Light(From, 0.8 * By.Metre, FLinearColor(1.0f, 0.55f, 0.16f), 0.28f);
					Brush.Flash(From + By.Front * (0.45 * By.Metre), By.Front, 0.55 * By.Metre, FMath::Max(0.17 * By.Metre, 0.00045 * Brush.Distance), FLinearColor(1.0f, 0.80f, 0.40f), 0.9f);
				}
			}
		}
		// ---- The haze of the battle, thickest as it is decided, and carried off. ----
		{
			const float Thick = static_cast<float>(0.30 * Fight::Smooth(0.8, 4.0, Time - 0.6 * Plan.Lead) * (1.0 - Fight::Smooth(7.0, 19.0, Time - Plan.Lead)));
			if (Thick > 0.01f)
			{
				const FVector Middle = Now.Middle + Turned;
				Brush.NewHeap(Middle);
				const int32 Many = bTop ? 4 : 7;
				for (int32 K = 0; K < Many; ++K)
				{
					const double Round = K * 2.399, Out = (0.25 + 0.75 * TheaterMapArmies::Throw(Now.Seed, 300u + K)) * 13.0 * Now.TheirMetre;
					const FVector At = Middle + FVector(FMath::Cos(Round) * Out, FMath::Sin(Round) * Out, (2.6 + 0.35 * Time + 1.6 * TheaterMapArmies::Throw(Now.Seed, 320u + K)) * Now.TheirMetre) + Brush.Downwind * (1.0 * Time * Now.TheirMetre);
					Brush.Lump(At, (5.5 + 0.35 * Time) * Now.TheirMetre, Now.bTheirSnow ? FLinearColor(0.42f, 0.42f, 0.43f) : FLinearColor(0.31f, 0.28f, 0.24f), Thick, 0.75, Now.Seed + static_cast<uint32>(K));
				}
			}
		}
	}
	Booms.Sort([](const FBlast& A, const FBlast& B) { return A.Age != B.Age ? A.Age < B.Age : A.Own < B.Own; });
	for (int32 K = 0; K < Booms.Num(); ++K) { DrawBlast(Booms[K], K); }
}
