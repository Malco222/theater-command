#include "Campaign/CampaignFights.h"

#include <algorithm>
#include <array>
#include <vector>

#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/MapLanding.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueFight.) AN ATTACK FROM OVER THE SEA. Campaign/MapLanding.h says who comes in which boat and what
 * becomes of him; the rest of the battle is that of any other (CampaignFights.cpp). Here is found where along the coast of
 * the province it comes in, and here are its boats.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarTrueFightLanding(
		TEXT("tc.Map.TrueFightLanding"), 1,
		TEXT("1: with tc.Map.TrueFight on, an attack from over the sea is seen as well: boats, ramps, men on the beach. 0: a puff of smoke, as before."));

	TAutoConsoleVariable<int32> CVarTrueFightShip(
		TEXT("tc.Map.TrueFightShip"), 1,
		TEXT("1: a destroyer lies off the beach of a landing that is seen and fires over the boats (needs tc.Map.TrueShips). 0: only her shells are seen."));

	namespace Fight = TheaterMapFight;
	namespace Shape = TheaterMapRaid;

	/** A landing craft in metres, its bow at the origin on the waterline, its stern toward +X. */
	void BuildCraft(bool bBig, FMiniatureMesh& Hull, FMiniatureMesh& Ramp)
	{
		Fight::FBoat Of;
		Of.bBig = bBig;
		const double Long = Of.Long(), Beam = Of.Beam(), High = bBig ? 1.95 : 1.65, Thick = bBig ? 0.40 : 0.20, Side = 0.5 * (Beam - Thick);
		const FLinearColor Grey(0.150f, 0.166f, 0.178f), Dull(0.115f, 0.126f, 0.134f), Dark(0.050f, 0.053f, 0.055f), Worn(0.215f, 0.225f, 0.228f), Rust(0.150f, 0.088f, 0.052f), Khaki(0.17f, 0.15f, 0.095f);
		// (what lies under the water, the floor, the two sides with their rims and ribs, and the stern)
		Hull.Box(FVector(0.5 * Long + 0.45, 0.0, -0.32), FVector(Long - 0.9, Beam - 0.1, 0.95), Dark);
		Hull.Box(FVector(0.5 * Long, 0.0, Fight::FloorHigh - 0.05), FVector(Long - 0.3, Beam - Thick, 0.10), Dull);
		for (const double Hand : { -1.0, 1.0 })
		{
			Hull.Box(FVector(0.5 * Long, Hand * Side, 0.5 * High + 0.10), FVector(Long, Thick, High - 0.10), Grey);
			Hull.Box(FVector(0.5 * Long, Hand * Side, High + 0.10), FVector(Long + 0.06, Thick + 0.12, 0.10), Worn);
			Hull.Box(FVector(0.5 * Long, Hand * (Side + 0.04), 0.12), FVector(Long - 0.05, Thick + 0.02, 0.34), Dark);
			for (double X = 0.9; X < Long - 0.5; X += 1.35)
			{
				Hull.Box(FVector(X, Hand * (0.5 * Beam + 0.03), 0.5 * High + 0.18), FVector(0.10, 0.08, High - 0.42), Dull);
			}
			Hull.Box(FVector(1.9 + (Hand > 0.0 ? 2.3 : 0.0), Hand * (0.5 * Beam + 0.012), 0.72), FVector(0.55, 0.03, 0.75), Rust); // (rust run down from the rim)
			Hull.Box(FVector(0.10, Hand * (0.5 * Beam - 0.17), 0.5 * High + 0.22), FVector(0.30, 0.34, High + 0.30), Dull); // (the posts the ramp hangs between)
		}
		Hull.Box(FVector(Long - 0.12, 0.0, 0.5 * High + 0.06), FVector(0.24, Beam, High), Grey);
		const double Engine = bBig ? 2.6 : 1.9;
		Hull.Box(FVector(Long - 0.24 - 0.5 * Engine, 0.0, 0.62 * High), FVector(Engine, Beam - Thick, 0.62 * High), Dull);
		Hull.Box(FVector(Long - 0.24 - 0.5 * Engine, 0.0, 0.95 * High), FVector(Engine - 0.5, 0.45 * Beam, 0.10), Dark);
		// (the man at the wheel behind his plate, and a gun beside him)
		const double Wheel = Long - 1.2, Port = bBig ? 0.0 : -0.24 * Beam;
		const double Deck = 0.93 * High;
		if (bBig)
		{
			Hull.Box(FVector(Wheel - 0.1, 0.0, Deck + 0.62), FVector(1.5, 1.7, 1.24), Grey);
			Hull.Box(FVector(Wheel - 0.88, 0.0, Deck + 0.92), FVector(0.06, 1.2, 0.22), Dark);
			Hull.Rod(FVector(Wheel + 0.5, 0.5, Deck + 1.2), FVector(Wheel + 0.5, 0.5, Deck + 3.4), 0.05, Dark, 5);
		}
		else
		{
			Hull.Box(FVector(Wheel - 0.55, Port, Deck + 0.45), FVector(0.07, 0.95, 0.9), Grey);
		}
		Hull.Rod(FVector(Wheel, Port, Deck + (bBig ? 1.0 : -0.1)), FVector(Wheel, Port, Deck + (bBig ? 2.1 : 1.25)), 0.30, Khaki, 7);
		Hull.Ball(FVector(Wheel, Port, Deck + (bBig ? 2.35 : 1.5)), FVector(0.46, 0.44, 0.40), Khaki, 5, 8);
		Hull.Pillar(FVector(Wheel + 0.1, 0.27 * Beam, Deck), 0.42, 0.42, 0.62, Dull, 9);
		Hull.Rod(FVector(Wheel + 0.1, 0.27 * Beam, Deck + 0.75), FVector(Wheel - 1.25, 0.27 * Beam, Deck + 0.98), 0.055, Dark, 5);
		// The ramp, upright on its hinge.
		const double Tall = Fight::RampLong - 0.05;
		Ramp.Box(FVector(0.0, 0.0, 0.5 * Tall), FVector(0.12, Beam - 0.62, Tall), Grey);
		Ramp.Box(FVector(0.0, 0.0, Tall), FVector(0.17, Beam - 0.55, 0.10), Worn);
		for (double Z = 0.25; Z < Tall - 0.1; Z += 0.29)
		{
			Ramp.Box(FVector(0.09, 0.0, Z), FVector(0.07, Beam - 0.95, 0.07), Worn);
		}
		Ramp.Box(FVector(-0.066, 0.4, 0.9), FVector(0.015, 0.35, 1.1), Rust);
	}
}

bool ACampaignMapActor::TrueLandingsAsked()
{
	return TrueFightAsked() && CVarTrueFightLanding.GetValueOnGameThread() != 0;
}

bool ACampaignMapActor::AreAcrossWater(int32 One, int32 Other) const
{
	if (!Data.Regions.IsValidIndex(One) || !Data.Regions.IsValidIndex(Other))
	{
		return false;
	}
	// (where their outlines come nearest to each other: they touch, or there is water between)
	const TArray<TArray<FVector2D>>& Ours = Data.Regions[One].Polygons;
	const TArray<TArray<FVector2D>>& Theirs = Data.Regions[Other].Polygons;
	double Nearest = 1e30;
	FVector2D Here(0.0, 0.0), There(0.0, 0.0);
	for (const TArray<FVector2D>& Ring : Ours)
	{
		for (const FVector2D& Point : Ring)
		{
			for (const TArray<FVector2D>& Across : Theirs)
			{
				for (const FVector2D& Next : Across)
				{
					const double Off = FVector2D::DistSquared(Point, Next);
					if (Off < Nearest)
					{
						Nearest = Off;
						Here = Point;
						There = Next;
					}
				}
			}
			if (Nearest < 1.0)
			{
				return false;
			}
		}
	}
	const FVector2D Mid = 0.5 * (Here + There);
	if (GroundAt(Mid.X, Mid.Y) > 0.0f || Data.FindRegionAt(Mid.X, Mid.Y) != INDEX_NONE)
	{
		return false;
	}
	// (and no way round it: Holstein and Mecklenburg have a bay between them, and a road behind it)
	TheaterMapArmies::FRoad Road;
	FightWay(WorldToMap(ArmySpot(One, 0)), WorldToMap(ArmySpot(Other, 0)), Road);
	return std::any_of(Road.Wet.begin(), Road.Wet.end(), [](uint8_t bWet) { return bWet != 0; });
}

bool ACampaignMapActor::ComesOverSea(const FStepArrow& Attack, const FCampaignView& After) const
{
	if (!TrueLandingsAsked() || !Data.Regions.IsValidIndex(Attack.To))
	{
		return false;
	}
	// (The rules name the province an attack came from, and for one that came from far away the one of its neighbours nearest to
	// there, whoever holds it; for troops nobody had seen before, none. So the ground beside it says how they came.)
	auto IsTheirs = [&](const FString& Holder)
	{
		if (Holder == Attack.Nation)
		{
			return true;
		}
		for (int32 K = 0; K + 1 < After.Wars.Num(); K += 2)
		{
			if ((After.Wars[K] == After.Human && After.Wars[K + 1] == Holder) || (After.Wars[K + 1] == After.Human && After.Wars[K] == Holder))
			{
				return true;
			}
		}
		return false;
	};
	for (const int32 Beside : Data.Regions[Attack.To].Neighbors)
	{
		if (((CampHolders.IsValidIndex(Beside) && IsTheirs(CampHolders[Beside])) || (After.RegionHolder.IsValidIndex(Beside) && IsTheirs(After.RegionHolder[Beside]))) && !AreAcrossWater(Beside, Attack.To))
		{
			return false;
		}
	}
	for (const AArmyPiece* Piece : Pieces)
	{
		if (Piece && Piece->IsArmy() && Piece->GetRegionId() == Attack.To && Piece->GetNationTag() == Attack.Nation)
		{
			return false; // (out of a town that was besieged)
		}
	}
	return true;
}

bool ACampaignMapActor::StageLanding(const FMapFightAsk& Ask)
{
	THEATER_SPEED_SCOPE(StageLanding);
	UWorld* World = GetWorld();
	if (!TrueLandingsAsked() || !World || !Data.Regions.IsValidIndex(Ask.Region))
	{
		return false;
	}
	const FCampaignRegion& Region = Data.Regions[Ask.Region];
	// ---- Those who come: the greatest army of the corps that were sent, or what the result says of them. ----
	const AArmyPiece* Sent = nullptr;
	int32 Most = 0;
	TArray<FBattleUnit> Attackers = Ask.Attackers;
	auto UnitOf = [](const FViewCorps& Corps)
	{
		FBattleUnit Unit;
		Unit.Nation = Corps.Nation;
		Unit.Kind = Corps.Kind.IsEmpty() ? FString(TEXT("inf")) : Corps.Kind;
		Unit.Men = Corps.Men;
		return Unit;
	};
	TArray<const AArmyPiece*, TInlineAllocator<4>> Asked;
	for (const int32 Id : Ask.Corps)
	{
		const AArmyPiece* Piece = FindPieceOfCorps(Id);
		if (!Piece || Asked.Contains(Piece))
		{
			continue;
		}
		Asked.Add(Piece);
		int32 Many = 0;
		for (const FViewCorps& Corps : Piece->GetCorps())
		{
			if (Ask.Corps.Contains(Corps.Id))
			{
				++Many;
				if (Ask.Attackers.Num() == 0) { Attackers.Add(UnitOf(Corps)); }
			}
		}
		if (Many > Most)
		{
			Most = Many;
			Sent = Piece;
		}
	}
	if (Attackers.Num() == 0)
	{
		return false;
	}
	// ---- Those who hold it: an army that is seen there, else what is known of them, else those whose ground it is. ----
	AArmyPiece* Seen = nullptr;
	const AArmyPiece* Like = Sent && Sent->StandsInField() ? Sent : nullptr; // (whose size and snow those have who are of no piece)
	double LikeOff = 0.0;
	for (AArmyPiece* Piece : Pieces)
	{
		if (!Piece || !Piece->StandsInField())
		{
			continue;
		}
		if (Piece->GetRegionId() == Ask.Region && Piece->GetNationTag() != Attackers[0].Nation && !Piece->IsHidden() && !Piece->AreTroopsFighting() && (!Seen || Piece->GetCorps().Num() > Seen->GetCorps().Num()))
		{
			Seen = Piece;
		}
		if (!Sent || !Sent->StandsInField())
		{
			const FVector2D Place = WorldToMap(Piece->GetRestLocation());
			const double Off = FVector2D::DistSquared(FVector2D(Data.bFar ? NearX(Place.X, Region.Center.X) : Place.X, Place.Y), Region.Center);
			if (!Like || Off < LikeOff)
			{
				Like = Piece;
				LikeOff = Off;
			}
		}
	}
	if (!Like)
	{
		return false;
	}
	TSharedPtr<FTheaterFight> Made = MakeShared<FTheaterFight>();
	FTheaterFight& Now = *Made;
	Now.Region = Ask.Region;
	Now.Asked = World->GetTimeSeconds();
	Now.Skips = Ask.Skips;
	Now.Seed = static_cast<uint32>(Ask.Region * 131 + (FightsStaged++) * 7919 + 17);
	FTroopsLent Ours, Theirs;
	if (!LendTroops(Sent, Ask.Corps, Ours))
	{
		MusterTroops(Attackers, Like->GetBaseRadius() / 7.0, Now.Seed + 3u, Ours);
		Ours.bOnSnow = Like->IsOnSnow();
	}
	const double Metre = Ours.Metre;
	TArray<FBattleUnit> Defenders = Ask.Defenders;
	if (Defenders.Num() == 0 && Seen)
	{
		for (const FViewCorps& Corps : Seen->GetCorps()) { Defenders.Add(UnitOf(Corps)); }
	}
	if (Defenders.Num() == 0)
	{
		FBattleUnit Guard;
		Guard.Nation = CampHolders.IsValidIndex(Ask.Region) && !CampHolders[Ask.Region].IsEmpty() ? CampHolders[Ask.Region] : Region.Owner;
		Guard.Kind = TEXT("inf");
		Defenders.Add(Guard);
	}
	const bool bAlone = Ask.bWon && Ask.bYielded; // (nobody holds it)
	const bool bLent = !bAlone && Seen && LendTroops(Seen, TArray<int32>(), Theirs);

	// ---- The beach: the best of the places along its coast, felt out by a few lines each. ----
	const FVector Flag = bLent ? Seen->GetRestLocation() : FVector::ZeroVector;
	FVector2D From(0.0, 0.0);
	const bool bFrom = Sent != nullptr || Data.Regions.IsValidIndex(Ask.From);
	if (bFrom)
	{
		From = Sent ? WorldToMap(Sent->GetRestLocation()) : Data.Regions[Ask.From].Center;
		From.X = Data.bFar ? NearX(From.X, Region.Center.X) : From.X;
	}
	const FVector Town = MapToWorld(Region.Center.X, Region.Center.Y), Comes = bFrom ? MapToWorld(From.X, From.Y) : Town;
	const double TownOff = TownRadius(Ask.Region) * UnitScale;
	auto IsLandAt = [this](double X, double Y)
	{
		const FVector2D On = WorldToMap(FVector(X, Y, 0.0));
		return GroundAt(On.X, On.Y) > 0.0f;
	};
	// (the open sea, and not a lake: 12 metres off the shore)
	auto IsSeaOff = [&](const FVector& At, const FVector& In)
	{
		const FVector2D On = WorldToMap(At - In * (12.0 * Metre));
		return Data.bWorld ? ChartSeaAt(FVector2D(WrapX(On.X), On.Y)) : GroundAt(On.X, On.Y) <= 0.0f && Data.FindRegionAt(On.X, On.Y) == INDEX_NONE;
	};
	struct FPlace
	{
		FVector At = FVector::ZeroVector, In = FVector::ForwardVector; // on the coast, and the way inland
		Fight::FBeach Sand;
		double Stand = 0.0; // metres from At to those who hold it
		bool bFlag = false, bHand = false; // their army stands at the end of the way; or beside it, near enough to fire on it
		double Good = -1e9;
	};
	TArray<FPlace> Best; // (the best few, the best of them first)
	auto Keep = [&Best](const FPlace& One)
	{
		int32 At = Best.Num();
		for (; At > 0 && Best[At - 1].Good < One.Good; --At) {}
		Best.Insert(One, At);
		if (Best.Num() > 8) { Best.Pop(); }
	};
	auto Try = [&](const FVector& At, const FVector& In, double ToFlag, int32 Every, FPlace& Out)
	{
		const FVector Beside(-In.Y, In.X, 0.0);
		auto IsLand = [&](double X, double Y) { return IsLandAt(At.X + (In.X * X + Beside.X * Y) * Metre, At.Y + (In.Y * X + Beside.Y * Y) * Metre); };
		Out.At = At;
		Out.In = In;
		if (!Fight::FeelBeach(IsLand, Every, Out.Sand))
		{
			return false;
		}
		const double Edge = Out.Sand.Mean(), Mid = Out.Sand.Middle();
		// (where those who hold it stand, on dry ground all the way from the sand; their own flag where it is near enough)
		Out.bFlag = ToFlag > 0.0;
		Out.Stand = 0.0;
		for (const double Up : { 34.0, 40.0, 29.0, 24.0, 20.0 })
		{
			const double There = Out.bFlag ? ToFlag : Edge + Up;
			bool bDry = There - Edge >= Fight::StandLeast && There - Edge <= Fight::StandMost;
			for (double X = Edge + 10.0; bDry && X <= There + 4.0; X += 3.0)
			{
				const double Y = Mid * FMath::Clamp((There - X) / (There - Edge), 0.0, 1.0);
				bDry = IsLand(X, Y) && IsLand(X, Y - 4.0) && IsLand(X, Y + 4.0);
			}
			if (bDry && !Out.bFlag)
			{
				// (and dry ground all round them)
				for (int32 J = 0; J < (Every > 1 ? 12 : 60) && bDry; ++J)
				{
					const double Way = J * UE_DOUBLE_PI / 6.0 + 0.26 * (J / 12), Off = 8.6 - 1.7 * (J / 12);
					bDry = IsLand(There + Off * FMath::Cos(Way), Off * FMath::Sin(Way));
				}
				const FVector2D On = WorldToMap(At + In * (There * Metre));
				bDry = bDry && Data.FindRegionAt(WrapX(On.X), On.Y) == Ask.Region;
			}
			if (bDry)
			{
				Out.Stand = There;
				break;
			}
			if (Out.bFlag)
			{
				break;
			}
		}
		if (Out.Stand <= 0.0)
		{
			return false;
		}
		const FVector Sand = At + (In * (Edge + 8.0) + Beside * Mid) * Metre, Held = At + In * (Out.Stand * Metre);
		Out.Good = 0.35 * FMath::Min(Out.Sand.Wide(), 27.0) - 2.2 * Out.Sand.Winds() + (Out.bFlag ? 5.0 : 0.0)
			- (FVector::Dist2D(Sand, Town) < TownOff + 9.0 * Metre ? 5.0 : 0.0) - (!Out.bFlag && FVector::Dist2D(Held, Town) < TownOff + 6.0 * Metre ? 3.0 : 0.0)
			- (IsLand(Out.Stand + 13.0, 0.0) && IsLand(Out.Stand + 13.0, -5.0) && IsLand(Out.Stand + 13.0, 5.0) ? 0.0 : 6.0) // (nowhere to fall back to)
			- 0.25 * FMath::Max(29.0 - (Out.Stand - Edge), 0.0) + (bFrom ? 3.0 * FVector::DotProduct(-In, (Comes - Sand).GetSafeNormal2D()) : 0.0);
		// (an army at hand turns to those who come and fires on them, but nobody lands in the middle of it)
		Out.bHand = false;
		if (bLent && !Out.bFlag)
		{
			const double Off = FMath::PointDistToSegment(FVector(Flag.X, Flag.Y, 0.0), FVector(Sand.X, Sand.Y, 0.0), FVector(Held.X, Held.Y, 0.0)) / Metre;
			const double Clear = Theirs.Army.Reach * Theirs.Metre / Metre + 0.5 * FMath::Min(Out.Sand.Wide(), 32.0) + 1.5;
			Out.bHand = Off >= Clear && Off < 48.0;
			Out.Good += Off < Clear ? -18.0 : Out.bHand ? 3.0 : 0.0;
		}
		return true;
	};
	double Round = 0.0;
	for (const TArray<FVector2D>& Ring : Region.Polygons)
	{
		for (int32 K = 0; K < Ring.Num(); ++K) { Round += FVector2D::Distance(Ring[K], Ring[(K + 1) % Ring.Num()]); }
	}
	const double Stride = FMath::Max(5.0, Round / 150.0) * UnitScale, Look = 9.0 * Metre; // (150 places at most: it is done in one frame)
	for (const TArray<FVector2D>& Ring : Region.Polygons)
	{
		double Owed = 0.0;
		for (int32 K = 0; K < Ring.Num(); ++K)
		{
			const FVector2D &A = Ring[K], &B = Ring[(K + 1) % Ring.Num()];
			const FVector P = MapToWorld(A.X, A.Y), Q = MapToWorld(B.X, B.Y);
			const double Span = FVector::Dist2D(P, Q);
			for (; Owed < Span; Owed += Stride)
			{
				const FVector At = P + (Q - P) * (Owed / FMath::Max(Span, 1e-6));
				// Which way the sea lies there, if it does.
				FVector Out = FVector::ZeroVector;
				int32 Wet = 0;
				for (int32 J = 0; J < 12; ++J)
				{
					const FVector Way(FMath::Cos(J * UE_DOUBLE_PI / 6.0), FMath::Sin(J * UE_DOUBLE_PI / 6.0), 0.0);
					if (!IsLandAt(At.X + Way.X * Look, At.Y + Way.Y * Look)) { Out += Way; ++Wet; }
				}
				if (Wet < 3 || Wet > 9 || Out.Size() < 1.5)
				{
					continue;
				}
				const FVector In = -Out.GetSafeNormal();
				const FVector ToFlag = bLent ? FVector(Flag.X - At.X, Flag.Y - At.Y, 0.0) : FVector::ZeroVector;
				const double Off = ToFlag.Size() / Metre;
				FPlace Here;
				if (bLent && Off > Fight::StandLeast - 6.0 && Off < Fight::StandMost + 6.0 && FVector::DotProduct(In, ToFlag.GetSafeNormal()) > 0.72 && Try(At, ToFlag.GetSafeNormal(), Off, 2, Here) && IsSeaOff(Here.At, Here.In))
				{
					Keep(Here);
				}
				for (const double Turn : { 0.0, 20.0, -20.0 })
				{
					const double C = FMath::Cos(FMath::DegreesToRadians(Turn)), S = FMath::Sin(FMath::DegreesToRadians(Turn));
					FPlace Else;
					if (Try(At, FVector(In.X * C - In.Y * S, In.X * S + In.Y * C, 0.0), 0.0, 2, Else) && (Best.Num() < 8 || Else.Good > Best.Last().Good) && IsSeaOff(Else.At, Else.In))
					{
						Keep(Else);
					}
				}
			}
			Owed -= Span;
		}
	}
	// (each looked at again line by line: the first that holds is the one)
	FPlace Beach;
	bool bFound = false;
	for (int32 K = 0; K < Best.Num() && !bFound; ++K)
	{
		bFound = Try(Best[K].At, Best[K].In, Best[K].bFlag ? Best[K].Stand : 0.0, 1, Beach);
	}
	if (!bFound)
	{
		return false; // (cliffs, an islet, or a coast too broken for boats side by side)
	}

	// ---- The way: straight in from the sea. ----
	const FVector Beside(-Beach.In.Y, Beach.In.X, 0.0);
	constexpr double Before = 46.0; // metres of it that lie out at sea
	FTheaterFight::FColumn Column;
	Fight::FLandingAsk Plan;
	{
		// (how much open water lies before it: to the nearest land off any of its lines)
		const double Least = *std::min_element(Beach.Sand.Ends.begin(), Beach.Sand.Ends.end());
		Plan.Water = Before - 2.0;
		for (size_t K = 0; K < Beach.Sand.Ends.size(); ++K)
		{
			const double Y = Beach.Sand.First + Fight::LaneStep * static_cast<double>(K);
			for (double X = 13.0 - (Beach.Sand.Ends[K] - Least); X < Plan.Water; X += 0.7)
			{
				const FVector There = Beach.At + (Beach.In * (Least - X) + Beside * Y) * Metre;
				if (IsLandAt(There.X, There.Y)) { Plan.Water = X - 1.0; }
			}
		}
	}
	const FVector Start = Beach.At - Beach.In * (Before * Metre);
	const int32 Steps = FMath::CeilToInt32((Before + Beach.Stand) / 1.5);
	for (int32 K = 0; K <= Steps; ++K)
	{
		const FVector There = Start + Beach.In * ((Before + Beach.Stand) * Metre * K / Steps);
		const FVector2D On = WorldToMap(There);
		Column.Road.Add(There.X, There.Y, SurfacePoint(On.X, On.Y, 0.0).Z, GroundAt(On.X, On.Y) <= 0.0f);
	}
	if (!bAlone)
	{
		if (Beach.bFlag || Beach.bHand)
		{
			Now.Theirs = Seen;
			Now.TheirBearing = Theirs.Bearing;
		}
		else
		{
			// (a few of them: those who watch the coast)
			if (Defenders.Num() > 3) { Defenders.SetNum(3); }
			Theirs = FTroopsLent();
			MusterTroops(Defenders, Like->GetBaseRadius() / 7.0, Now.Seed, Theirs);
			Theirs.bOnSnow = Seen ? Seen->IsOnSnow() : Like->IsOnSnow();
			Now.TheirBearing = FMath::RadiansToDegrees(FMath::Atan2(-Beach.In.Y, -Beach.In.X));
			Now.Inland = Seen;
		}
		Plan.Theirs = Theirs.Army.Things;
	}
	const FVector2D StandOn = WorldToMap(!bAlone && Beach.bHand ? Flag : Beach.At + Beach.In * (Beach.Stand * Metre));
	Now.Stand = SurfacePoint(StandOn.X, StandOn.Y, 0.0);
	Now.TheirTag = bAlone ? Defenders[0].Nation : Theirs.Tag;
	Now.bTheirSnow = Theirs.bOnSnow;
	Now.TheirMetre = bAlone ? Metre : Theirs.Metre;
	Now.TheirMost = bAlone ? Ours.Most : Theirs.Most;
	Now.Joint = FMath::Min(FMath::Min(Now.TheirMost, Ours.Most), 1.25);
	Column.Corps = Ask.Corps;
	Column.Tag = Ours.Tag;
	Column.bOnSnow = Theirs.bOnSnow;
	Column.bWhole = false; // (their flag stands where they set out from until the map has been told)
	Column.Metre = Metre;
	Column.Most = Ours.Most;
	Column.Bearing = FMath::RadiansToDegrees(FMath::Atan2(Beach.In.Y, Beach.In.X));
	Column.Foot = Start;

	Plan.Beach = Beach.Sand;
	for (double& End : Plan.Beach.Ends) { End += Before; }
	Plan.Things = Ours.Army.Things;
	Plan.Reach = Ours.Army.Reach;
	Plan.Gap = Before + Beach.Stand;
	Plan.TheirReach = bAlone ? 7.0 : Theirs.Army.Reach;
	Plan.Against = Plan.TheirReach * Now.TheirMetre / Metre * Now.Joint;
	double Faces = Column.Bearing + 180.0;
	if (!bAlone && Beach.bHand)
	{
		const FVector Sees = Beach.At + (Beach.In * (Beach.Sand.Mean() + 8.0) + Beside * Beach.Sand.Middle()) * Metre - Flag;
		Faces = FMath::RadiansToDegrees(FMath::Atan2(Sees.Y, Sees.X));
		Plan.Against = 7.0; // (nobody stands in the way of those who come)
	}
	Plan.Toward = Faces - Now.TheirBearing;
	Plan.Toward -= 360.0 * FMath::RoundToDouble(Plan.Toward / 360.0);
	Plan.bWon = Ask.bWon;
	Plan.bYielded = Ask.bYielded;
	Plan.Loss = Ask.Loss;
	Plan.TheirLoss = Ask.TheirLoss;
	Plan.Seed = Now.Seed;
	for (const FBattleUnit& Unit : Defenders) { Plan.TheirGuns += Unit.Kind == TEXT("art") ? 1 : 0; }
	Now.Plan = Fight::PlanLanding(Plan);
	if (!Now.Plan.HasTroops() || Now.Plan.Boats.size() < 3)
	{
		return false;
	}
	Now.Bodies.SetNum(static_cast<int32>(Now.Plan.Figures.size()));
	Now.Boats.SetNum(static_cast<int32>(Now.Plan.Boats.size()));
	Now.Columns.Add(MoveTemp(Column));
	{
		// (the eye takes in the last of the water, the sand and those who hold it)
		double Low = Beach.Sand.Mean() - 11.0, High = bAlone ? Beach.Sand.Mean() + 16.0 : Beach.Stand, Left = Beach.Sand.Middle() - 0.5 * Beach.Sand.Wide(), Far = Left + Beach.Sand.Wide();
		if (!bAlone && Beach.bHand)
		{
			const FVector Off = Flag - Beach.At;
			const double X = FVector::DotProduct(Off, Beach.In) / Metre, Y = FVector::DotProduct(Off, Beside) / Metre, Round1 = Plan.TheirReach * Now.TheirMetre / Metre;
			High = FMath::Max(Beach.Sand.Mean() + 16.0, X);
			Low = FMath::Min(Low, X);
			Left = FMath::Min(Left, Y - Round1);
			Far = FMath::Max(Far, Y + Round1);
		}
		else if (!bAlone)
		{
			// (they stand on the way itself, at its end)
			Left = Beach.Sand.Middle() * 0.5 - 0.625 * Beach.Sand.Wide();
			Far = Left + 1.25 * Beach.Sand.Wide();
		}
		Now.Middle = Beach.At + (Beach.In * (0.5 * (Low + High)) + Beside * (0.5 * (Left + Far))) * Metre;
		const FVector2D On = WorldToMap(Now.Middle);
		Now.Middle.Z = SurfacePoint(On.X, On.Y, 0.0).Z;
		Now.Wide = FMath::Max(High - Low + 9.0, Far - Left) * Metre;
	}
	FindEscort(Now, Before + Beach.Sand.Mean(), Beach.Sand.Middle(), Beach.Sand.Wide(), Ask.bLanding);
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
		UE_LOG(LogTheater, Display, TEXT("True landing: %d boats, %d men and tanks against %d, a beach %.0f metres wide, %.0f metres to those who hold it"), Now.Boats.Num(), Now.Plan.Attackers,
			static_cast<int32>(Now.Plan.Figures.size()) - Now.Plan.Attackers, Beach.Sand.Wide(), Beach.Stand - Beach.Sand.Mean());
	}
	return true;
}

bool ACampaignMapActor::MakeBoats(FTheaterFight& Now, double Until)
{
	static FMiniatureMesh Hulls[2], Ramps[2];
	auto StandHidden = [this](const FMiniatureMesh& Model)
	{
		UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("FightBoat"));
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(true);
		Mesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PieceMaterial);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		return Mesh;
	};
	for (; Now.BoatsMade < Now.Boats.Num() && FPlatformTime::Seconds() < Until; ++Now.BoatsMade)
	{
		const int32 Kind = Now.Plan.Boats[static_cast<size_t>(Now.BoatsMade)].bBig ? 1 : 0;
		if (Hulls[Kind].Triangles.Num() == 0)
		{
			BuildCraft(Kind == 1, Hulls[Kind], Ramps[Kind]);
		}
		Now.Boats[Now.BoatsMade].Hull = StandHidden(Hulls[Kind]);
		Now.Boats[Now.BoatsMade].Ramp = StandHidden(Ramps[Kind]);
	}
	return Now.BoatsMade >= Now.Boats.Num();
}

void ACampaignMapActor::MoveBoats(FTheaterFight& Now, double Time, double Grown)
{
	for (int32 K = 0; K < Now.Boats.Num(); ++K)
	{
		const Fight::FBoat& Boat = Now.Plan.Boats[static_cast<size_t>(K)];
		const Fight::FBoatPose Pose = Fight::BoatAt(Now.Plan, K, Time);
		FTheaterFight::FCraft& Craft = Now.Boats[K];
		const FTheaterFight::FColumn& Column = Now.Columns[0];
		Craft.bShown = bPiecesShown && Pose.bShown;
		Craft.X = Pose.X;
		UProceduralMeshComponent* Hull = Craft.Hull.Get();
		UProceduralMeshComponent* Ramp = Craft.Ramp.Get();
		for (UProceduralMeshComponent* Mesh : { Hull, Ramp })
		{
			if (Mesh && Mesh->IsVisible() != Craft.bShown) { Mesh->SetVisibility(Craft.bShown); }
		}
		if (!Craft.bShown)
		{
			continue;
		}
		const std::array<double, 3> Mid = Column.Road.Spot(Pose.X * Column.Metre);
		const std::array<double, 2> Heads = Column.Road.Way(Pose.X * Column.Metre, 30.0);
		const FVector Ahead(Heads[0], Heads[1], 0.0), Right(-Heads[1], Heads[0], 0.0);
		Craft.Metre = Column.Metre * Grown;
		Craft.Pace = Pose.Pace;
		Craft.At = FVector(Mid[0], Mid[1], 0.0) + Right * (Boat.Y * Column.Metre);
		{
			const FVector2D Astern = WorldToMap(Craft.At - Ahead * (7.0 * Column.Metre));
			Craft.Sea = SurfacePoint(Astern.X, Astern.Y, 0.0).Z;
		}
		// (it rides the swell, its bow up as it runs in, and lies nearly still once it has touched)
		const double Afloat = 1.0 - 0.8 * Pose.Drop, Phase = 6.2832 * TheaterMapArmies::Throw(Boat.Own, 5u);
		const double Nod = FMath::DegreesToRadians(Afloat * (1.4 * FMath::Sin(2.1 * Time + Phase) + 2.2 * FMath::Clamp(Pose.Pace / 8.0, 0.0, 1.0)) + Pose.Tilt);
		const double Roll = FMath::DegreesToRadians(Afloat * 1.7 * FMath::Sin(1.7 * Time + 1.9 * Phase) + 0.7 * Pose.Tilt * (Phase > 3.0 ? 1.0 : -1.0));
		Craft.At.Z = Craft.Sea + (0.07 * Afloat * FMath::Sin(2.4 * Time + Phase) - Pose.Under) * Craft.Metre;
		Craft.Front = Ahead * FMath::Cos(Nod) + FVector(0.0, 0.0, FMath::Sin(Nod));
		const FVector Level = FVector::CrossProduct(Craft.Front, Right);
		const FVector Up = Level * FMath::Cos(Roll) + Right * FMath::Sin(Roll), Side = FVector::CrossProduct(Up, Craft.Front);
		if (Hull)
		{
			Hull->SetWorldTransform(FTransform(FMatrix(-Craft.Front, -Side, Up, FVector::ZeroVector).ToQuat(), BesideEye(Craft.At), FVector(Craft.Metre)));
		}
		if (Ramp)
		{
			const double Falls = FMath::DegreesToRadians(-4.0 + 103.0 * Pose.Drop);
			const FVector Front = Craft.Front * FMath::Cos(Falls) - Up * FMath::Sin(Falls), Top = Up * FMath::Cos(Falls) + Craft.Front * FMath::Sin(Falls);
			Ramp->SetWorldTransform(FTransform(FMatrix(-Front, -Side, Top, FVector::ZeroVector).ToQuat(), BesideEye(Craft.At + Up * (Fight::FloorHigh * Craft.Metre)), FVector(Craft.Metre)));
		}
	}
}

void ACampaignMapActor::DrawVeils(const FTheaterFight& Now, const FRaidBrush& Brush, double Time, const FVector& Turned) const
{
	if (Now.Boats.Num() == 0 || !bPiecesShown)
	{
		return;
	}
	const bool bClose = Brush.Distance < 5200.0;
	const FTheaterFight::FColumn& Column = Now.Columns[0];
	const double Metre = Column.Metre;
	// One bank of it: over a thing so long that lies along this line, nearer to the eye than the thing is, and going with the wind as it thins.
	auto Bank = [&](const FVector& Middle, const FVector& Along, double Long, double High, double Since, uint32 Own)
	{
		const double Thick = Fight::Veil(Since);
		if (Thick < 0.01)
		{
			return;
		}
		const double Radius = 5.2 * (bClose ? 1.0 : 1.2), Thins = FMath::Max(Since - Fight::VeilGathers, 0.0);
		const int32 Many = FMath::CeilToInt((Long + 0.8 * Radius) / (0.52 * Radius));
		const FVector Eyeward = (Brush.Eye - Middle).GetSafeNormal();
		Brush.NewHeap(Middle);
		for (int32 K = 0; K < Many; ++K)
		{
			const double A = TheaterMapArmies::Throw(Own, static_cast<uint32>(K) * 4u + 1u) - 0.5, B = TheaterMapArmies::Throw(Own, static_cast<uint32>(K) * 4u + 2u) - 0.5, C = TheaterMapArmies::Throw(Own, static_cast<uint32>(K) * 4u + 3u);
			const double Far = ((K + 0.5) / Many - 0.5) * (Long + 0.6 * Radius);
			const FVector Aside(-Along.Y, Along.X, 0.0);
			Brush.Lump(Middle + (Along * (Far + 0.5 * A * Radius) + Aside * (0.8 * B * Radius) + Brush.Downwind * ((0.7 + 1.2 * C) * Since) + Eyeward * (High + 0.35 * Radius)) * Metre,
				Radius * (0.76 + 0.55 * C + 0.16 * Thins) * Metre, FLinearColor(0.56f, 0.60f, 0.63f), static_cast<float>(FMath::Min(1.10 * Thick, 0.95)), 0.40 + 0.50 * FMath::Min(Thins / 1.6, 1.0), Own * 9u + static_cast<uint32>(K));
		}
	};
	for (int32 K = 0; K < Now.Boats.Num(); ++K)
	{
		const Fight::FBoat& Boat = Now.Plan.Boats[static_cast<size_t>(K)];
		const double Ends = Boat.Leaves + Fight::BoatGoes;
		for (const double From : { 0.0, Ends - Fight::VeilGathers })
		{
			if (Time < From || Time >= From + Fight::VeilLasts || (From > 0.0 && Boat.HitAt >= 0.0))
			{
				continue;
			}
			// (where the boat is as it comes out of it, or as it goes into it)
			const double X = Fight::BoatAt(Now.Plan, K, From + Fight::VeilGathers).X - 0.5 * Boat.Long();
			const std::array<double, 3> Mid = Column.Road.Spot(X * Metre);
			const std::array<double, 2> Heads = Column.Road.Way(X * Metre, 30.0);
			const FVector Ahead(Heads[0], Heads[1], 0.0), Right(-Heads[1], Heads[0], 0.0);
			const FVector2D On(Mid[0] - Heads[1] * Boat.Y * Metre, Mid[1] + Heads[0] * Boat.Y * Metre);
			const FVector2D Spot = WorldToMap(FVector(On.X, On.Y, 0.0));
			Bank(FVector(On.X, On.Y, SurfacePoint(Spot.X, Spot.Y, 0.0).Z) + Turned, Ahead, Boat.Long(), 2.6, Time - From, Boat.Own + (From > 0.0 ? 7u : 0u));
		}
	}
	if (Now.Plan.Escort.bThere && Now.Ship.Mesh.IsValid())
	{
		for (const double From : { 0.0, Now.Plan.Escort.Until - Fight::VeilGathers })
		{
			if (Time < From || Time >= From + Fight::VeilLasts)
			{
				continue;
			}
			FVector At, Front, Side, Up;
			EscortLies(Now, From + Fight::VeilGathers, false, At, Front, Side, Up);
			const FVector2D Spot = WorldToMap(At);
			At.Z = SurfacePoint(Spot.X, Spot.Y, 0.0).Z;
			Bank(At + Turned, Front, Fight::EscortLong, 4.0, Time - From, Now.Seed * 3u + 900u + (From > 0.0 ? 7u : 0u));
		}
	}
}

void ACampaignMapActor::DrawBoats(const FTheaterFight& Now, const FRaidBrush& Brush, double Time, const FVector& Turned) const
{
	const bool bClose = Brush.Distance < 5200.0;
	const FLinearColor Foam(0.95f, 0.99f, 1.0f);
	for (int32 K = 0; K < Now.Boats.Num(); ++K)
	{
		const FTheaterFight::FCraft& Craft = Now.Boats[K];
		const Fight::FBoat& Boat = Now.Plan.Boats[static_cast<size_t>(K)];
		const double Goes = FMath::Min(FMath::Abs(Craft.Pace) / 7.0, 1.0);
		if (!Craft.bShown || Goes < 0.08)
		{
			continue;
		}
		const FVector Ahead = FVector(Craft.Front.X, Craft.Front.Y, 0.0).GetSafeNormal(), Right(-Ahead.Y, Ahead.X, 0.0);
		const FVector Bow = FVector(Craft.At.X, Craft.At.Y, Craft.Sea + 0.12 * Craft.Metre) + Turned;
		// (white water thrown aside at the end that goes first, and what is left behind the other)
		const FVector Way = Craft.Pace >= 0.0 ? Ahead : -Ahead, First = Craft.Pace >= 0.0 ? Bow : Bow - Ahead * (Boat.Long() * Craft.Metre), Last = First - Way * (Boat.Long() * Craft.Metre);
		Brush.NewHeap(Last);
		// (what its screw churns up boils low behind the stern, and the two waves that spread from it are lines of small
		//  broken water: large billows here would read as smoke)
		const int32 Many = bClose ? 9 : 4;
		for (int32 J = 0; J < Many; ++J)
		{
			const double Old = (J + FMath::Frac(Brush.Now * 1.3 + K * 0.37)) / Many;
			const float Fresh = static_cast<float>(Goes * FMath::Min(1.0, 9.0 * Old) * (1.0 - Old));
			const double Sways = TheaterMapArmies::Throw(Boat.Own, 90u + static_cast<uint32>(J)) - 0.5;
			const FVector Low(0.0, 0.0, -0.1 * Craft.Metre);
			Brush.Lump(Last - Way * ((0.1 + 8.0 * Old) * Craft.Metre) + Right * (0.7 * Sways * Boat.Beam() * Craft.Metre) + Low, (0.15 + 0.10 * Old) * Boat.Beam() * Craft.Metre, Foam, 0.9f * Fresh, 0.1 + 0.6 * Old, Boat.Own * 5u + static_cast<uint32>(J));
			for (const double Hand : { -1.0, 1.0 })
			{
				Brush.Lump(Last - Way * (11.0 * Old * Craft.Metre) + Right * (Hand * (0.44 + 0.62 * Old) * Boat.Beam() * Craft.Metre) + Low, (0.30 + 0.30 * Old) * Craft.Metre, Foam,
					0.95f * Fresh, 0.1 + 0.6 * Old, Boat.Own * 5u + 20u + static_cast<uint32>(J * 2 + (Hand > 0.0 ? 1 : 0)));
			}
		}
		if (bClose)
		{
			Brush.NewHeap(First);
			for (int32 J = 0; J < 8; ++J)
			{
				const double Old = (J / 2 + FMath::Frac(Brush.Now * 2.3 + K * 0.53)) / 4.0, Hand = J % 2 == 0 ? -1.0 : 1.0;
				Brush.Lump(First - Way * (4.5 * Old * Craft.Metre) + Right * (Hand * (0.40 + 0.42 * Old) * Boat.Beam() * Craft.Metre) + FVector(0.0, 0.0, 2.2 * Old * (1.0 - Old) * Craft.Metre), (0.45 + 0.65 * Old) * Craft.Metre, Foam,
					0.95f * static_cast<float>(Goes * FMath::Min(1.0, 6.0 * Old) * FMath::Square(1.0 - Old)), 0.1 + 0.65 * Old, Boat.Own * 7u + 40u + static_cast<uint32>(J));
			}
		}
	}
	// What falls into the water: a white column, and the foam it leaves.
	const FVector Aside(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
	for (size_t K = 0; K < Now.Plan.Shells.size(); ++K)
	{
		const Fight::FShell& Shell = Now.Plan.Shells[K];
		const double Age = Time - Shell.At;
		if (Shell.Column != Fight::AtSea || Age < 0.0 || Age >= Shape::SplashLasts || Now.Columns.Num() == 0)
		{
			continue;
		}
		const FTheaterFight::FColumn& Column = Now.Columns[0];
		const std::array<double, 3> Mid = Column.Road.Spot(Shell.X * Column.Metre);
		const std::array<double, 2> Heads = Column.Road.Way(Shell.X * Column.Metre, 30.0);
		const FVector2D On = WorldToMap(FVector(Mid[0] - Heads[1] * Shell.Y * Column.Metre, Mid[1] + Heads[0] * Shell.Y * Column.Metre, 0.0));
		if (GroundAt(On.X, On.Y) > 0.0f)
		{
			continue; // (on the sand it is a burst like any other: DrawFights)
		}
		const FVector At = SurfacePoint(On.X, On.Y, 0.1) + Turned;
		const double Big = 3.0 * Column.Metre * Shell.Size;
		Brush.NewHeap(At);
		Shape::Splash(Age, Now.Seed * 197u + static_cast<uint32>(K) * 23u, bClose, [&](Shape::EKindOfPuff, double Along, double Off, double Rise, double Radius, double Red, double Green, double Blue, double Alpha, double Worn, uint32 Which)
		{
			Brush.Lump(At + Brush.Downwind * (Along * Big) + Aside * (Off * Big) + FVector(0.0, 0.0, Rise * Big), Radius * Big, FLinearColor(static_cast<float>(Red), static_cast<float>(Green), static_cast<float>(Blue)), static_cast<float>(Alpha), Worn, Which);
		});
	}
}

void ACampaignMapActor::FindEscort(FTheaterFight& Now, double Edge, double Middle, double Wide, bool bTheirs) const
{
	if (CVarTrueFightShip.GetValueOnGameThread() == 0 || !FMiniatureMesh::TrueShipsWanted())
	{
		return;
	}
	const FTheaterFight::FColumn& Column = Now.Columns[0];
	const double Metre = Column.Metre;
	// (his own only where he has a fleet at sea: a ship that he does not have would be a riddle)
	if (!bTheirs && !Pieces.ContainsByPredicate([&](const TObjectPtr<AArmyPiece>& Piece) { return Piece && Piece->IsFleet() && Piece->GetNationTag() == Column.Tag; }))
	{
		return;
	}
	const double Inland = FMath::DegreesToRadians(Column.Bearing);
	const FVector In(FMath::Cos(Inland), FMath::Sin(Inland), 0.0), Beside(-In.Y, In.X, 0.0);
	auto Along = [&](const FVector& Place) { return FVector::DotProduct(Place - Column.Foot, In) / Metre; };
	auto Aside = [&](const FVector& Place) { return FVector::DotProduct(Place - Column.Foot, Beside) / Metre; };
	Fight::FEscortAsk Ask;
	Ask.Edge = Edge;
	Ask.Middle = Middle;
	Ask.Wide = Wide;
	Ask.AimX = Along(Now.Stand);
	Ask.AimY = Aside(Now.Stand);
	Ask.EyeY = Aside(Now.Middle);
	Ask.North = -Column.Bearing;
	// What she keeps clear of besides the land: the fleets that lie there, and the quay of the port with its own ships.
	TArray<FVector, TInlineAllocator<8>> Others; // (Z: how far round it, in the army's metres)
	for (const AArmyPiece* Piece : Pieces)
	{
		if (Piece && Piece->IsFleet() && !Piece->IsHidden() && FVector::Dist2D(Piece->GetRestLocation(), Now.Middle) < 140.0 * Metre)
		{
			const FVector Lies = Piece->GetRestLocation();
			Others.Add(FVector(Along(Lies), Aside(Lies), Piece->GetBaseRadius() / Metre + 2.0));
		}
	}
	if (const FVector2D* Quay = TownQuays.Find(Now.Region))
	{
		const FVector Lies = MapToWorld(Quay->X, Quay->Y);
		Others.Add(FVector(Along(Lies), Aside(Lies), 14.0));
	}
	auto IsOpen = [&](double X, double Y)
	{
		for (const FVector& Other : Others)
		{
			if (FMath::Square(Other.X - X) + FMath::Square(Other.Y - Y) < FMath::Square(Other.Z)) { return false; }
		}
		const FVector2D On = WorldToMap(Column.Foot + (In * X + Beside * Y) * Metre);
		return GroundAt(On.X, On.Y) <= 0.0f;
	};
	// The eye as it will stand over it (ACampaignPlayerController::EyeToFight, ACampaignCameraPawn::GetPitch); and where she would lie
	// outside that picture, from a little higher and farther out to sea.
	const double Least = 1168.0 * 0.592 / 1.25, Reach = Now.Plan.Figures.size() > static_cast<size_t>(Now.Plan.Attackers) ? 7.0 : 0.0;
	for (const FVector2D& Look : { FVector2D(0.0, 1.0), FVector2D(5.0, 1.0), FVector2D(8.0, 1.1), FVector2D(11.0, 1.2), FVector2D(14.0, 1.3), FVector2D(18.0, 1.4) })
	{
		const double Wider = Look.Y > 1.0 ? FMath::Max(Now.Wide, Least) * Look.Y : Now.Wide;
		const double Zoom = FMath::Clamp(FMath::Loge(Wider * 1.25 / 0.592 / 750.0) / FMath::Loge(40.0), 0.12, 0.36);
		Ask.Far = 750.0 * FMath::Pow(40.0, Zoom) / Metre;
		Ask.Pitch = FMath::Lerp(40.0, 74.0, FMath::Pow(Zoom, 0.85));
		Ask.EyeX = Along(Now.Middle) - Look.X;
		if ((Look.X <= 0.0 || Fight::AimInPicture(Ask, Reach)) && Fight::PlaceEscort(Ask, IsOpen, Now.Plan))
		{
			Now.Middle -= In * (Look.X * Metre);
			const FVector2D On = WorldToMap(Now.Middle);
			Now.Middle.Z = SurfacePoint(On.X, On.Y, 0.0).Z;
			Now.Wide = Wider;
			break;
		}
	}
	if (Now.Plan.Escort.bThere)
	{
		Now.Ship.Nation = Column.Tag;
		TArray<FString> Files;
		FMiniatureMesh::TrueShipFiles(TEXT("Destroyer"), Column.Tag, Files);
		FMiniatureMesh::TrueShipsRead(Files); // (off she goes: her file is read on a thread of its own)
	}
}

bool ACampaignMapActor::MakeEscort(FTheaterFight& Now)
{
	if (!Now.Plan.Escort.bThere || Now.Ship.bMade)
	{
		return true;
	}
	THEATER_SPEED_SCOPE(MakeEscort);
	const FString Kind(TEXT("Destroyer"));
	TArray<FString> Files;
	FMiniatureMesh::TrueShipFiles(Kind, Now.Ship.Nation, Files);
	const bool bRead = FMiniatureMesh::TrueShipsRead(Files);
	if (!bRead && GetWorld()->GetTimeSeconds() - Now.Asked < 0.35)
	{
		return false; // (nobody waits longer than that for her)
	}
	bool bFirst = false;
	const FMiniatureMesh::FTrueShip* Hers = bRead ? FMiniatureMesh::TrueShip(Kind, Now.Ship.Nation, &bFirst) : nullptr;
	if (bFirst)
	{
		return false; // (enough for one frame)
	}
	FTheaterFight::FShip& Ship = Now.Ship;
	Ship.bMade = true;
	if (!Hers || Hers->Muzzles.Num() == 0)
	{
		Now.Plan.Escort.bThere = false;
		return true;
	}
	FMiniatureMesh Model;
	Hers->Train(Now.Plan.Escort.Bears, Model, Ship.Muzzles);
	TArray<int32> Turrets[2];
	for (const FMiniatureMesh::FTrueShip::FMuzzle& Muzzle : Hers->Muzzles)
	{
		const bool bAft = Hers->Turrets[Muzzle.Turret].bAft;
		Ship.Lags.Add(0.09 * Turrets[bAft ? 1 : 0].AddUnique(Muzzle.Turret));
		Ship.Astern.Add(bAft);
	}
	Ship.Funnels = Model.FunnelTops;
	Ship.Long = Hers->Long;
	Ship.Beam = Hers->Beam;
	Ship.Scale = Fight::EscortLong / FMath::Max(Ship.Long, 1.0);
	UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("FightShip"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	Mesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, PieceMaterial);
	Mesh->SetVisibility(false);
	Mesh->RegisterComponent();
	Ship.Mesh = Mesh;
	if (GetWakeMaterial())
	{
		// (she only creeps along the coast: less than her own length of wake, and thinner foam than at sea)
		FMiniatureMesh::FWakeMesh Foam;
		FMiniatureMesh::LayWake(Foam, FVector::ZeroVector, FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), Ship.Long, Ship.Beam, 0.24, -1.0, -1.0);
		for (FColor& Ink : Foam.Colors)
		{
			Ink.A = static_cast<uint8>(FMath::RoundToInt32(Ink.A * 0.6));
			Ink.G = static_cast<uint8>(FMath::RoundToInt32(Ink.G * 0.7));
		}
		UProceduralMeshComponent* Wake = NewObject<UProceduralMeshComponent>(this);
		Wake->SetupAttachment(Root);
		Wake->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wake->SetCastShadow(false);
		Wake->CreateMeshSection(0, Foam.Vertices, Foam.Triangles, Foam.Normals, Foam.UVs, Foam.Colors, TArray<FProcMeshTangent>(), false);
		Wake->SetMaterial(0, GetWakeMaterial());
		Wake->SetVisibility(false);
		Wake->RegisterComponent();
		Ship.Wake = Wake;
		if (Foam.Beams.Num() > 0) { Ship.Foam = MoveTemp(Foam.UVs); Ship.FoamPoints = MoveTemp(Foam.Vertices); }
	}
	return true;
}

bool ACampaignMapActor::EscortLies(const FTheaterFight& Now, double Time, bool bRides, FVector& OutAt, FVector& OutFront, FVector& OutSide, FVector& OutUp) const
{
	const FTheaterFight::FColumn& Column = Now.Columns[0];
	const Fight::FEscort& Her = Now.Plan.Escort;
	double X = 0.0, Y = 0.0;
	const bool bSeen = Fight::EscortAt(Her, Time, X, Y);
	const double Inland = FMath::DegreesToRadians(Column.Bearing), Heads = FMath::DegreesToRadians(Column.Bearing + Her.Heads);
	OutAt = Column.Foot + FVector(FMath::Cos(Inland) * X - FMath::Sin(Inland) * Y, FMath::Sin(Inland) * X + FMath::Cos(Inland) * Y, 0.0) * Column.Metre;
	const FVector Ahead(FMath::Cos(Heads), FMath::Sin(Heads), 0.0), Right(-Ahead.Y, Ahead.X, 0.0);
	// (she nods and rolls slowly in the swell, and lies over from her own guns for a moment after each of them)
	double Nod = 0.0, Roll = 0.0;
	if (bRides)
	{
		Nod = FMath::DegreesToRadians(0.8 * FMath::Sin(0.9 * Time + 0.7));
		Roll = 1.5 * FMath::Sin(0.75 * Time);
		for (const double Fired : Her.Fires)
		{
			const double Age = Time - Fired;
			if (Age > 0.0 && Age < 2.0) { Roll += (Her.Bears > 0.0 ? -1.6 : 1.6) * FMath::Sin(4.2 * Age) * FMath::Exp(-1.9 * Age); }
		}
		Roll = FMath::DegreesToRadians(Roll);
	}
	OutFront = Ahead * FMath::Cos(Nod) + FVector(0.0, 0.0, FMath::Sin(Nod));
	const FVector Level = FVector::CrossProduct(OutFront, Right);
	OutUp = Level * FMath::Cos(Roll) + Right * FMath::Sin(Roll);
	OutSide = FVector::CrossProduct(OutUp, OutFront);
	return bSeen;
}

void ACampaignMapActor::MoveEscort(FTheaterFight& Now, double Time, double Grown)
{
	FTheaterFight::FShip& Ship = Now.Ship;
	UProceduralMeshComponent* Mesh = Ship.Mesh.Get();
	if (!Mesh || !Now.Plan.Escort.bThere)
	{
		return;
	}
	FVector At, Front, Side, Up;
	Ship.bShown = EscortLies(Now, Time, true, At, Front, Side, Up) && bPiecesShown;
	UProceduralMeshComponent* Wake = Ship.Wake.Get();
	for (UProceduralMeshComponent* Part : { Mesh, Wake })
	{
		if (Part && Part->IsVisible() != Ship.bShown)
		{
			Part->SetVisibility(Ship.bShown);
		}
	}
	if (!Ship.bShown)
	{
		return;
	}
	const FVector2D On = WorldToMap(At);
	Ship.Sea = SurfacePoint(On.X, On.Y, 0.0).Z;
	Ship.Metre = Now.Columns[0].Metre * Grown;
	At.Z = Ship.Sea + 0.05 * Ship.Metre * FMath::Sin(1.1 * Time);
	Mesh->SetWorldTransform(FTransform(FMatrix(-Front, -Side, Up, FVector::ZeroVector).ToQuat(), BesideEye(At), FVector(Ship.Metre * Ship.Scale)));
	if (Wake)
	{
		// (flat on the water; the foam's picture stays where it is as she goes on)
		const FVector Heads = FVector(Front.X, Front.Y, 0.0).GetSafeNormal(), Right(-Heads.Y, Heads.X, 0.0);
		Wake->SetWorldTransform(FTransform(FMatrix(-Heads, -Right, FVector::UpVector, FVector::ZeroVector).ToQuat(), BesideEye(FVector(At.X, At.Y, Ship.Sea + 0.025 * UnitScale)), FVector(Ship.Metre * Ship.Scale)));
		if (Ship.Foam.Num() > 0)
		{
			const double Ran = FMath::Fmod(Fight::EscortPace * FMath::Max(Time, 0.0) / FMath::Max(Ship.Beam * Ship.Scale, 0.1), 12.0);
			TArray<FVector2D> Foam = Ship.Foam;
			for (FVector2D& Each : Foam) { Each.X -= Ran; }
			Wake->UpdateMeshSection(0, Ship.FoamPoints, TArray<FVector>(), Foam, TArray<FColor>(), TArray<FProcMeshTangent>());
		}
	}
}

void ACampaignMapActor::DrawEscort(const FTheaterFight& Now, const FRaidBrush& Brush, double Time, const FVector& Turned) const
{
	const FTheaterFight::FShip& Ship = Now.Ship;
	const Fight::FEscort& Her = Now.Plan.Escort;
	if (!Her.bThere || !Ship.Mesh.IsValid() || !Ship.bShown)
	{
		return;
	}
	const bool bClose = Brush.Distance < 5200.0;
	const double Metre = Ship.Metre, Own = Metre * Ship.Scale; // (the army's, and hers)
	FVector At, Front, Side, Up;
	EscortLies(Now, Time, true, At, Front, Side, Up);
	At.Z = Ship.Sea;
	auto Spot = [&](const FVector& Mid, const FVector& Of) { return Mid + Turned + (-Front * Of.X - Side * Of.Y + Up * Of.Z) * Own; };
	// ---- What her funnels give off. ----
	for (int32 F = 0; F < Ship.Funnels.Num(); ++F)
	{
		const FVector Mouth = Spot(At, Ship.Funnels[F]);
		Brush.NewHeap(Mouth);
		const int32 Many = bClose ? 12 : 6;
		for (int32 K = 0; K < Many; ++K)
		{
			const double Old = (K + FMath::Frac(0.22 * Brush.Now * Many + 0.41 * F)) / Many, Age = 4.6 * Old;
			Brush.Lump(Mouth + (Brush.Downwind * (1.6 * Age) - Front * (1.0 * Age) + FVector(0.0, 0.0, 1.5 * Age * (1.0 - 0.45 * Old))) * Metre, (0.55 + 2.0 * Old) * Metre, FLinearColor(0.10f, 0.094f, 0.088f),
				0.80f * static_cast<float>(FMath::Min(1.0, 8.0 * Old) * FMath::Pow(1.0 - Old, 1.4)), 0.2 + 0.6 * Old, Now.Seed * 5u + static_cast<uint32>(F * 40 + K));
		}
	}
	// ---- Her guns: a sheet of flame at each muzzle, the shells on their way, and the smoke that is thrown out before her and drifts off. ----
	const double Bears = FMath::DegreesToRadians(Now.Columns[0].Bearing + Her.Heads + Her.Bears);
	const FVector Level(FMath::Cos(Bears), FMath::Sin(Bears), 0.0), Across(-Level.Y, Level.X, 0.0), Fires = (Level + FVector(0.0, 0.0, 0.13)).GetSafeNormal();
	for (size_t K = 0; K < Her.Fires.size(); ++K)
	{
		constexpr double Hangs = 5.0;
		if (Time < Her.Fires[K] || Time >= Her.Fires[K] + Hangs + 0.4)
		{
			continue;
		}
		// (where she was as she fired: the smoke stays there)
		FVector Was, Front0, Side0, Up0;
		EscortLies(Now, Her.Fires[K], false, Was, Front0, Side0, Up0);
		Was.Z = Ship.Sea;
		for (int32 J = 0; J < Ship.Muzzles.Num(); ++J)
		{
			const double Age = Time - Her.Fires[K] - Ship.Lags[J];
			if (Ship.Astern[J] != (K % 2 == 1) || Age < 0.0 || Age >= Hangs)
			{
				continue;
			}
			const FVector Muzzle = Was + Turned + (-Front0 * Ship.Muzzles[J].X - Side0 * Ship.Muzzles[J].Y + Up0 * Ship.Muzzles[J].Z) * Own;
			// (two barrels side by side make one cloud between them)
			const bool bSecond = J > 0 && Ship.Astern[J - 1] == Ship.Astern[J] && Ship.Lags[J - 1] == Ship.Lags[J];
			if (!bSecond)
			{
				const double Spent = 1.0 - FMath::Exp(-3.0 * Age), Left = 1.0 - Age / Hangs;
				const int32 Many = bClose ? 5 : 3;
				Brush.NewHeap(Muzzle);
				for (int32 L = 0; L < Many; ++L)
				{
					const double Share = (L + 0.5) / Many, Sways = TheaterMapArmies::Throw(Now.Seed + static_cast<uint32>(K) * 37u + static_cast<uint32>(J) * 5u, 600u + static_cast<uint32>(L)) - 0.5;
					Brush.Lump(Muzzle + (Fires * (0.4 + 5.8 * Share * Spent) + Across * (1.6 * Sways * Spent) + Brush.Downwind * (0.85 * Age) + FVector(0.0, 0.0, (0.25 + 0.3 * Share) * Age)) * Metre,
						(0.6 + (1.1 + 0.6 * Share) * Spent + 0.26 * Age) * Metre, FLinearColor(0.44f, 0.40f, 0.35f), 0.80f * static_cast<float>(FMath::Clamp(9.0 * (Age - 0.05), 0.0, 1.0) * FMath::Pow(Left, 1.7)),
						0.15 + 0.7 * Age / Hangs, Now.Seed * 7u + static_cast<uint32>(K) * 11u + static_cast<uint32>(J * 53 + L));
				}
			}
			if (Age < 0.14)
			{
				const float Bright = static_cast<float>(1.0 - FMath::Square(Age / 0.14));
				Brush.Light(Muzzle + Fires * Metre, 2.6 * Metre, FLinearColor(1.0f, 0.50f, 0.18f), 0.26f * Bright);
				Brush.Flash(Muzzle + Fires * (1.9 * Metre), Fires, 2.6 * Metre, 0.55 * Metre, FLinearColor(1.0f, 0.60f, 0.20f), 0.90f * Bright);
				Brush.Flash(Muzzle + Fires * (1.0 * Metre), Fires, 1.5 * Metre, 0.32 * Metre, FLinearColor(1.0f, 0.90f, 0.62f), 0.95f * Bright);
				// (and it spreads to both sides, each time a little otherwise)
				for (const double Hand : { -1.0, 1.0 })
				{
					const double Opens = 0.22 + 0.30 * TheaterMapArmies::Throw(Now.Seed + static_cast<uint32>(K) * 41u + static_cast<uint32>(J), Hand > 0.0 ? 631u : 632u);
					const FVector Out = (Fires + Across * (Hand * Opens)).GetSafeNormal();
					Brush.Flash(Muzzle + Out * (1.45 * Metre), Out, 2.1 * Metre, 0.62 * Metre, FLinearColor(1.0f, 0.46f, 0.13f), 0.50f * Bright);
				}
			}
			else if (Age < 0.55)
			{
				Brush.Flash(Muzzle + Fires * (62.0 * (Age - 0.09) * Metre), Fires, 1.5 * Metre, 0.12 * Metre, FLinearColor(1.0f, 0.72f, 0.38f), 0.85f * static_cast<float>(1.0 - FMath::Square((Age - 0.14) / 0.41)));
			}
		}
	}
}
