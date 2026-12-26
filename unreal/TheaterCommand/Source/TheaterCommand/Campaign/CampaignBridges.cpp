#include "Campaign/CampaignMapActor.h"

#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/MapBridges.h"
#include "HAL/PlatformTime.h"
#include "TheaterCommand.h"

/*
 * (Release 2, THE LAND AS IT LIES, tc.Map.TrueRivers; Brian, 24 December 2026, of all the game's graphics: "Make it look
 * great"; the Mac's pictures of that day.)
 *
 * The rules say of each crossing where the straight line between two provinces' towns meets the river's course. The map
 * draws a railway bent at the border, and a river rounded and wandering, so many a bridge stood on dry land beside its
 * river, and the track crossed the water without one. With the switch on, the bridges are seated by what is drawn:
 *   - every stretch of track that lies over a river has a bridge under it, outside the towns' roofs: the rules' own
 *     crossing three bows of iron between four towers of stone, the one that can be blown; any other a small iron truss;
 *   - a crossing with no railway keeps its three arches, set square over the water nearest to where the rules have it;
 *   - a track whose one bend would lie on the water, or that would run along in the river, is bent a little elsewhere.
 * SeatBridges works it out once, when the rivers are laid; StandBridges builds those with a track each time the works are
 * built (one blown has lost its middle). The rules are not asked and not changed: which bridge is down is still theirs.
 */

void ACampaignMapActor::SeatBridges(bool bNearOnly)
{
	namespace Lie = TheaterMapBridges;
	DrawnBridges.Reset();
	if (!TrueLand::Rivers() || !Data.IsLoaded())
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();

	// ---- the rivers, in short stretches, each with the box it lies in
	struct FStretch { int32 River, From, To; FBox2D Box; };
	TArray<FStretch> Stretches;
	for (int32 River = 0; River < RiverPaths.Num(); ++River)
	{
		const int32 Laid = RiverHalf.IsValidIndex(River) ? FMath::Min(RiverPaths[River].Num(), RiverHalf[River].Num()) : 0;
		for (int32 From = 0; From + 1 < Laid; From += 12)
		{
			FStretch One{ River, From, FMath::Min(From + 12, Laid - 1), FBox2D(ForceInit) };
			for (int32 K = One.From; K <= One.To; ++K)
			{
				One.Box += RiverPaths[River][K];
			}
			One.Box = One.Box.ExpandBy(2.5);
			Stretches.Add(One);
		}
	}
	const double Bank = 0.16; // (the ragged edge and the dark beside the water)
	// (Loading, 25 December 2026: tc.Speed.LandQuick, bNearOnly.) Each track, and each bend tried for one, was held against
	// every stretch of every river. Now against those in its own reach, in the same order: any other's box lies clear of
	// every leg the track is tried with, and was passed over there.
	TArray<FStretch> InReach;
	const TArray<FStretch>& Tested = bNearOnly ? InReach : Stretches;

	// ---- the runs of a track that lie over water, in map units along it from its first town
	struct FWet { double From = 0.0, To = 0.0; int32 River = INDEX_NONE; bool bDeep = false; }; // (deep: over the water itself, not its bank alone)
	// (how far a place lies from the last roofs of the town whose province it is in, less than nothing under them: a town builds on its own province's ground alone, so a river on its border runs open; and its houses stand close only within some three fifths of its radius, with ragged arms beyond, as the Mac's pictures of Essen and Berlin show)
	auto OffRoofs = [this](const FVector2D& At)
	{
		const int32 Here = Data.FindRegionAt(At.X, At.Y);
		return Data.Regions.IsValidIndex(Here) ? FVector2D::Distance(At, Data.Regions[Here].Center) - 0.62 * TownRadius(Here) : 1.0e6;
	};
	auto OnTrack = [this](const FLandRail& Rail, const FVector2D& Bend, double Along)
	{
		const FVector2D A = Data.Regions[Rail.A].Center, B = Data.Regions[Rail.B].Center;
		const double First = FVector2D::Distance(A, Bend);
		Along = FMath::Clamp(Along, 0.0, First + FVector2D::Distance(Bend, B)); // (never past the middle of a town)
		return Along < First ? A + (Bend - A).GetSafeNormal() * Along : Bend + (B - Bend).GetSafeNormal() * (Along - First);
	};
	auto Runs = [&](const FLandRail& Rail, const FVector2D& Bend, TArray<FWet>& Out)
	{
		Out.Reset();
		const FVector2D Stops[3] = { Data.Regions[Rail.A].Center, Bend, Data.Regions[Rail.B].Center };
		double Before = 0.0;
		for (int32 Leg = 0; Leg < 2; ++Leg)
		{
			const FVector2D &A = Stops[Leg], &B = Stops[Leg + 1];
			FBox2D Round(ForceInit);
			Round += A;
			Round += B;
			for (const FStretch& Stretch : Tested)
			{
				if (!Stretch.Box.Intersect(Round))
				{
					continue;
				}
				const TArray<FVector2D>& Path = RiverPaths[Stretch.River];
				const TArray<double>& Half = RiverHalf[Stretch.River];
				for (int32 K = Stretch.From; K < Stretch.To; ++K)
				{
					const double HalfHere = 0.5 * (Half[K] + Half[K + 1]);
					const Lie::FRun Run = Lie::OverWater(A.X, A.Y, B.X, B.Y, Path[K].X, Path[K].Y, Path[K + 1].X, Path[K + 1].Y, HalfHere + Bank);
					if (Run.Any())
					{
						Out.Add(FWet{ Before + Run.From, Before + Run.To, Stretch.River, Lie::OverWater(A.X, A.Y, B.X, B.Y, Path[K].X, Path[K].Y, Path[K + 1].X, Path[K + 1].Y, HalfHere).Any() });
					}
				}
			}
			Before += FVector2D::Distance(A, B);
		}
		Out.Sort([](const FWet& One, const FWet& Other) { return One.From < Other.From; });
		// (one bridge over what is one water, or nearly: a bend's two arms with a spit between them)
		int32 Last = 0;
		for (int32 K = 1; K < Out.Num(); ++K)
		{
			if (Out[K].From <= Out[Last].To + 1.2)
			{
				Out[Last].To = FMath::Max(Out[Last].To, Out[K].To);
				Out[Last].bDeep |= Out[K].bDeep;
			}
			else
			{
				Out[++Last] = Out[K];
			}
		}
		Out.SetNum(FMath::Min(Out.Num(), Last + 1));
		// (what lies under a town's roofs or over the sea wants no bridge, nor a track that only grazes a bank)
		Out.RemoveAll([&](const FWet& Run)
		{
			const FVector2D Middle = OnTrack(Rail, Bend, 0.5 * (Run.From + Run.To));
			return !Run.bDeep || GroundAt(Middle.X, Middle.Y) <= 0.0f
				|| (OffRoofs(Middle) < -0.4 && OffRoofs(OnTrack(Rail, Bend, Run.From)) < 0.5 && OffRoofs(OnTrack(Rail, Bend, Run.To)) < 0.5);
		});
	};
	const double Landing = 0.4, RulesLong = 4.2; // (how far a bridge reaches over its banks, and the least length of one of the rules')
	auto CrossingOf = [this](const FLandRail& Rail)
	{
		for (int32 K = 0; K < Land.Crossings.Num(); ++K)
		{
			const FLandCrossing& One = Land.Crossings[K];
			if ((One.A == Rail.A && One.B == Rail.B) || (One.A == Rail.B && One.B == Rail.A))
			{
				return K;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};
	auto LongOf = [&](const FWet& Run, bool bRules) { return FMath::Max(Run.To - Run.From + 2.0 * Landing, bRules ? RulesLong : 0.0); };

	TArray<uint8> Seated; // (which of the rules' crossings has its place)
	Seated.Init(0, Land.Crossings.Num());
	int32 Bent = 0, Ferries = 0, Rules = 0, Roads = 0, Left = 0;
	TArray<FWet> Wet, Tried;
	for (FLandRail& Rail : Land.Rails)
	{
		if (!Data.Regions.IsValidIndex(Rail.A) || !Data.Regions.IsValidIndex(Rail.B))
		{
			continue;
		}
		const FVector2D A = Data.Regions[Rail.A].Center, B = Data.Regions[Rail.B].Center;
		if (Data.bWorld && FMath::Abs(A.X - B.X) > 0.4 * Data.WorldWidth)
		{
			continue; // (over the chart's seam: left as it is)
		}
		if (bNearOnly)
		{
			// (its bend is tried no farther from where it is than 14 steps of 0.6)
			const FVector2D Farther(14 * 0.6 + 0.1, 14 * 0.6 + 0.1);
			FBox2D Reach(ForceInit);
			Reach += A;
			Reach += B;
			Reach += Rail.At - Farther;
			Reach += Rail.At + Farther;
			InReach.Reset();
			for (const FStretch& Stretch : Stretches)
			{
				if (Stretch.Box.Intersect(Reach))
				{
					InReach.Add(Stretch);
				}
			}
		}
		const int32 Crossing = CrossingOf(Rail);
		// ---- which of its runs is the rules' own crossing: of that river, and nearest to where the rules have it
		auto RulesRun = [&](const FVector2D& Bend, const TArray<FWet>& Of)
		{
			int32 Best = INDEX_NONE;
			double Least = 40.0;
			for (int32 K = 0; Crossing != INDEX_NONE && K < Of.Num(); ++K)
			{
				const double Off = FVector2D::Distance(OnTrack(Rail, Bend, 0.5 * (Of[K].From + Of[K].To)), Land.Crossings[Crossing].At) + 2.0 * FMath::Max(Of[K].To - Of[K].From - 3.0, 0.0);
				if (Of[K].River == Land.Crossings[Crossing].River && Off < Least)
				{
					Least = Off;
					Best = K;
				}
			}
			return Best;
		};
		bool bHadOwn = false;
		// ---- how ill a track lies with its bend there: over long water, or with the bend on a bridge
		auto Ill = [&](const FVector2D& Bend, const TArray<FWet>& Of)
		{
			const double First = FVector2D::Distance(A, Bend);
			const int32 Own = RulesRun(Bend, Of);
			double Sum = bHadOwn && Own == INDEX_NONE ? 60.0 : 0.0; // (the rules' own crossing is never bent away)
			for (int32 K = 0; K < Of.Num(); ++K)
			{
				const double Long = LongOf(Of[K], K == Own), Off = FMath::Abs(First - 0.5 * (Of[K].From + Of[K].To));
				Sum += FMath::Max(Of[K].To - Of[K].From - 3.0, 0.0) + (Off < 0.5 * Long + 0.1 ? 8.0 + 0.5 * Long - Off : 0.0);
			}
			return Sum;
		};
		Runs(Rail, Rail.At, Wet);
		bHadOwn = RulesRun(Rail.At, Wet) != INDEX_NONE;
		double Least = Ill(Rail.At, Wet);
		if (Least > 0.0)
		{
			// (its bend is tried along either leg, and to either side of the straight way between the towns)
			const FVector2D Was = Rail.At, Way = (B - A).GetSafeNormal(), Side(Way.Y, -Way.X);
			const FVector2D Ways[8] = { (A - Was).GetSafeNormal(), (B - Was).GetSafeNormal(), Side, Side * -1.0, (Way + Side).GetSafeNormal(), (Way - Side).GetSafeNormal(), (Side - Way).GetSafeNormal(), (Way + Side).GetSafeNormal() * -1.0 };
			for (int32 Step = 1; Step <= 14; ++Step)
			{
				for (const FVector2D& To : Ways)
				{
					const FVector2D Bend = Was + To * (0.6 * Step);
					const int32 Here = Data.FindRegionAt(Bend.X, Bend.Y);
					if ((Here != Rail.A && Here != Rail.B) || GroundAt(Bend.X, Bend.Y) <= 0.0f || FVector2D::Distance(Bend, A) < 3.0 || FVector2D::Distance(Bend, B) < 3.0)
					{
						continue;
					}
					Runs(Rail, Bend, Tried);
					const double Now = Ill(Bend, Tried) + 0.15 * Step;
					if (Now < Least - 0.01)
					{
						Least = Now;
						Rail.At = Bend;
						Wet = Tried;
					}
				}
			}
			Bent += FVector2D::Distance(Was, Rail.At) > 0.01 ? 1 : 0;
		}
		const int32 Own = RulesRun(Rail.At, Wet);
		for (int32 K = 0; K < Wet.Num(); ++K)
		{
			const double Middle = 0.5 * (Wet[K].From + Wet[K].To), Long = LongOf(Wet[K], K == Own);
			const bool bFerry = RiverBroad.IsValidIndex(Wet[K].River) && RiverBroad[Wet[K].River] >= 1.0; // (too broad for a bridge: BuildWorks has a ferry there)
			if (K == Own)
			{
				Land.Crossings[Crossing].At = OnTrack(Rail, Rail.At, Middle);
				Seated[Crossing] = 1;
			}
			if (bFerry)
			{
				Ferries += K == Own ? 1 : 0;
				continue;
			}
			FDrawnBridge& One = DrawnBridges.AddDefaulted_GetRef();
			One.Crossing = K == Own ? Crossing : INDEX_NONE;
			One.bRail = true;
			One.From = OnTrack(Rail, Rail.At, Middle - 0.5 * Long);
			One.To = OnTrack(Rail, Rail.At, Middle + 0.5 * Long);
			Rules += K == Own ? 1 : 0;
		}
	}

	// ---- the rules' crossings with no track over that river: a road's bridge, square over the water nearest to where the rules have it, clear of the towns, the tracks and the other bridges
	const int32 Railways = DrawnBridges.Num();
	const double Farthest = 30.0; // (from where the rules have it)
	struct FTrackLeg { FVector2D From, To; };
	for (int32 K = 0; K < Land.Crossings.Num(); ++K)
	{
		FLandCrossing& Crossing = Land.Crossings[K];
		if (Seated[K] != 0 || !Data.Regions.IsValidIndex(Crossing.A) || !Data.Regions.IsValidIndex(Crossing.B) || !RiverPaths.IsValidIndex(Crossing.River) || !RiverHalf.IsValidIndex(Crossing.River))
		{
			continue;
		}
		const TArray<FVector2D>& Path = RiverPaths[Crossing.River];
		const TArray<double>& Half = RiverHalf[Crossing.River];
		const FVector2D A = Data.Regions[Crossing.A].Center, B = Data.Regions[Crossing.B].Center, Way = (B - A).GetSafeNormal();
		const bool bFerry = RiverBroad.IsValidIndex(Crossing.River) && RiverBroad[Crossing.River] >= 1.0;
		// (the tracks near enough to matter, and the other bridges)
		TArray<FTrackLeg> Legs;
		for (const FLandRail& Track : Land.Rails)
		{
			if (!Data.Regions.IsValidIndex(Track.A) || !Data.Regions.IsValidIndex(Track.B))
			{
				continue;
			}
			const FVector2D Stops[3] = { Data.Regions[Track.A].Center, Track.At, Data.Regions[Track.B].Center };
			for (int32 Leg = 0; Leg < 2; ++Leg)
			{
				if (Lie::Apart(Crossing.At.X, Crossing.At.Y, Crossing.At.X, Crossing.At.Y, Stops[Leg].X, Stops[Leg].Y, Stops[Leg + 1].X, Stops[Leg + 1].Y) < Farthest + 6.0)
				{
					Legs.Add(FTrackLeg{ Stops[Leg], Stops[Leg + 1] });
				}
			}
		}
		double Best = 1.0e9;
		FDrawnBridge Found;
		for (int32 P = 1; P + 1 < FMath::Min(Path.Num(), Half.Num()); ++P)
		{
			for (int32 Try = 0; Try < 8; ++Try)
			{
				const FVector2D At = FMath::Lerp(Path[P], Path[P + 1], 0.25 * (Try / 2));
				const double Off = FVector2D::Distance(At, Crossing.At);
				const double Needs = 2.0 * Half[P] + 1.6, Long = Try % 2 == 0 ? FMath::Max(4.5, Needs) : FMath::Max(3.0, Needs); // (its full length, or a short one where a track runs close beside the river)
				if (Off > Farthest || Off >= Best || GroundAt(At.X, At.Y) <= 0.0f)
				{
					continue;
				}
				const FVector2D Along = (Path[P + 1] - Path[P - 1]).GetSafeNormal();
				FVector2D Over(Along.Y, -Along.X);
				Over = FVector2D::DotProduct(Over, Way) < 0.0 ? Over * -1.0 : Over;
				const FVector2D From = At - Over * (0.5 * Long), To = At + Over * (0.5 * Long);
				// (among the last houses if it must, but never deep under the roofs)
				const double Clear = FMath::Min(OffRoofs(At), FMath::Min(OffRoofs(From), OffRoofs(To)) + 1.0);
				double Ill = Off + (Clear < 0.6 ? 40.0 : Clear < 2.4 ? 3.0 * (2.4 - Clear) : 0.0) + (Try % 2 == 0 ? 0.0 : 3.0);
				Ill += GroundAt(From.X, From.Y) <= 0.0f || GroundAt(To.X, To.Y) <= 0.0f ? 100.0 : 0.0;
				for (int32 Other = 0; Other < DrawnBridges.Num() && Ill < Best; ++Other)
				{
					const FDrawnBridge& There = DrawnBridges[Other];
					if (FMath::Abs(There.From.X - At.X) > 20.0 || FMath::Abs(There.From.Y - At.Y) > 20.0)
					{
						continue;
					}
					const double Near = Lie::Apart(From.X, From.Y, To.X, To.Y, There.From.X, There.From.Y, There.To.X, There.To.Y);
					Ill += Near < 0.9 ? 80.0 : Near < 1.6 ? 6.0 : 0.0;
				}
				for (int32 Other = 0; Other < Legs.Num() && Ill < Best; ++Other)
				{
					Ill += Lie::Apart(From.X, From.Y, To.X, To.Y, Legs[Other].From.X, Legs[Other].From.Y, Legs[Other].To.X, Legs[Other].To.Y) < 0.6 ? 90.0 : 0.0;
				}
				if (Ill < Best)
				{
					Best = Ill;
					Found.Crossing = K;
					Found.bRail = false;
					Found.From = From;
					Found.To = To;
				}
			}
		}
		if (Found.Crossing == INDEX_NONE)
		{
			++Left; // (its river is not drawn near it)
			continue;
		}
		Crossing.At = (Found.From + Found.To) * 0.5;
		if (bFerry)
		{
			++Ferries;
			continue;
		}
		DrawnBridges.Add(Found);
		++Roads;
	}
	UE_LOG(LogTheater, Display, TEXT("Bridges: seated on the rivers as they are drawn, in %.0f ms: %d of the rules' under a railway, %d by road, %d ferries, %d left where the rules have them; %d more of the railways' own; %d tracks bent clear of the water"),
		1000.0 * (FPlatformTime::Seconds() - Began), Rules, Roads, Ferries, Left, Railways - Rules, Bent);
}

void ACampaignMapActor::StandBridges(FMiniatureMesh& Model) const
{
	const double U = UnitScale;
	const FLinearColor Stone(FColor::FromHex(TEXT("7C766A"))), Shadow(FColor::FromHex(TEXT("5E5A52"))), Scorch(FColor::FromHex(TEXT("2A2623")));
	const FLinearColor Iron(FColor::FromHex(TEXT("6A5648"))), IronDark(FColor::FromHex(TEXT("43372F"))), Timber(FColor::FromHex(TEXT("5A4B3D"))), Track(FColor::FromHex(TEXT("241A15")));
	for (const FDrawnBridge& One : DrawnBridges)
	{
		if (!One.bRail)
		{
			continue; // (a road's: BuildWorks has its three arches)
		}
		// ---- it lies level from bank to bank, or a little aslant, and nowhere under the ground
		FVector From = SurfacePointOver(One.From.X, One.From.Y, 0.0), To = SurfacePointOver(One.To.X, One.To.Y, 0.0);
		double Lifted = 0.0;
		for (int32 K = 1; K < 6; ++K)
		{
			const FVector2D At = FMath::Lerp(One.From, One.To, K / 6.0);
			Lifted = FMath::Max(Lifted, SurfacePointOver(At.X, At.Y, 0.0).Z - FMath::Lerp(From.Z, To.Z, K / 6.0));
		}
		From.Z += Lifted;
		To.Z += Lifted;
		const double Long = FVector2D::Distance(One.From, One.To); // (map units)
		const FVector Ahead = (To - From).GetSafeNormal();
		const FVector Left(-(To - From).GetSafeNormal2D().Y, (To - From).GetSafeNormal2D().X, 0.0);
		const double Turn = FMath::RadiansToDegrees(FMath::Atan2(Ahead.Y, Ahead.X)), Tip = FMath::RadiansToDegrees(FMath::Asin(Ahead.Z));
		auto On = [&](double Along, double Aside, double Up) { return FMath::Lerp(From, To, Along) + Left * (Aside * U) + FVector(0.0, 0.0, Up * U); };

		if (One.Crossing != INDEX_NONE)
		{
			// THE RULES' BRIDGE: bows of riveted iron from pier to pier over a broad stone roadway, and two towers of stone at
			// each end, so that from any height it is told from the railways' small ones. Blown, its middle bow has broken
			// its back and lies in the river.
			const bool bDown = ShownDown.Contains(One.Crossing);
			const int32 Spans = 2 * FMath::Clamp(FMath::RoundToInt32((Long / 1.6 - 1.0) * 0.5), 1, 5) + 1;
			const double SpanLong = Long / Spans, Bow = FMath::Clamp(0.42 * SpanLong, 0.5, 0.78);
			for (int32 Span = 0; Span < Spans; ++Span)
			{
				const double First = static_cast<double>(Span) / Spans, Middle = (Span + 0.5) / Spans;
				if (bDown && Span == Spans / 2)
				{
					// (either half hangs from its pier into the water, its roadway and one side of its iron with it)
					for (const double End : { -1.0, 1.0 })
					{
						const FVector High = On(Middle + End * 0.47 / Spans, 0.0, 0.2), Low = On(Middle + End * 0.04 / Spans, End * 0.16, -0.06);
						const FVector Fall = (High - Low).GetSafeNormal();
						const double FallTurn = FMath::RadiansToDegrees(FMath::Atan2(Fall.Y, Fall.X)), FallTip = FMath::RadiansToDegrees(FMath::Asin(Fall.Z));
						Model.Box((High + Low) * 0.5, FVector((High - Low).Size(), 0.86 * U, 0.12 * U), Scorch, FallTurn, FallTip);
						for (const double Edge : { -0.42, 0.42 })
						{
							const FVector Up(0.0, 0.0, 0.42 * U), Out = Left * (Edge * U), Knee = FMath::Lerp(High, Low, 0.55) + Out + Up;
							Model.Rod(High + Out, High + Out + Up * 0.8, 0.035 * U, IronDark, 3);
							Model.Rod(High + Out + Up * 0.8, Knee, 0.04 * U, IronDark, 3);
							Model.Rod(FMath::Lerp(High, Low, 0.3) + Out, Knee, 0.03 * U, Scorch, 3);
							Model.Rod(Knee, Low + Out, 0.04 * U, Scorch, 3);
						}
					}
					continue;
				}
				Model.Box(On(Middle, 0.0, 0.15), FVector(SpanLong, 1.06, 0.2) * U, Stone, Turn, Tip);
				Model.Box(On(Middle, 0.0, 0.26), FVector(SpanLong, 0.3, 0.025) * U, Track, Turn, Tip);
				for (const double Edge : { -0.42, 0.42 })
				{
					// (the bow in four lengths, a hanger where they meet and a brace between)
					constexpr int32 Lengths = 4;
					FVector Foot = On(First, Edge, 0.24), Was = Foot;
					for (int32 Part = 1; Part <= Lengths; ++Part)
					{
						const double Along = First + static_cast<double>(Part) / (Lengths * Spans), Share = 2.0 * Part / Lengths - 1.0;
						const FVector NextFoot = On(Along, Edge, 0.24), Top = On(Along, Edge, 0.24 + Bow * (1.0 - Share * Share));
						Model.Rod(Was, Top, 0.045 * U, Iron, 4);
						if (Part < Lengths)
						{
							Model.Rod(NextFoot, Top, 0.028 * U, IronDark, 3);
							Model.Rod(Part <= Lengths / 2 ? Foot : On(Along + 1.0 / (Lengths * Spans), Edge, 0.24), Top, 0.022 * U, IronDark, 3);
						}
						Foot = NextFoot;
						Was = Top;
					}
				}
			}
			for (int32 Pier = 1; Pier < Spans; ++Pier)
			{
				Model.Box(On(static_cast<double>(Pier) / Spans, 0.0, 0.05), FVector(0.3, 1.42, 0.36) * U, Shadow, Turn);
			}
			for (const double End : { 0.0, 1.0 })
			{
				for (const double Edge : { -1.0, 1.0 })
				{
					const double Along = End + (0.5 - End) * 0.34 / Long;
					Model.Box(On(Along, Edge * 0.64, 0.4), FVector(0.34, 0.34, 1.2) * U, Stone, Turn);
					Model.Box(On(Along, Edge * 0.64, 1.03), FVector(0.44, 0.44, 0.09) * U, Shadow, Turn);
				}
			}
			continue;
		}

		// A RAILWAY'S OWN: a timbered deck a hand above the water at the height of the track, on stone at either bank, between
		// two low trusses of riveted iron, the longer the higher. (A train runs between them.)
		Model.Box(On(0.5, 0.0, 0.12), FVector(Long, 0.72, 0.1) * U, Timber, Turn, Tip);
		Model.Box(On(0.5, 0.0, 0.185), FVector(Long, 0.28, 0.025) * U, Track, Turn, Tip);
		for (const double End : { 0.0, 1.0 })
		{
			Model.Box(On(End, 0.0, 0.04), FVector(0.34, 1.04, 0.3) * U, Stone, Turn);
		}
		const int32 Piers = FMath::FloorToInt32(Long / 3.2);
		for (int32 Pier = 1; Pier <= Piers; ++Pier)
		{
			Model.Box(On(static_cast<double>(Pier) / (Piers + 1), 0.0, -0.02), FVector(0.24, 1.16, 0.3) * U, Shadow, Turn);
		}
		const int32 Panels = FMath::Clamp(FMath::RoundToInt32(Long / 0.8), 2, 12);
		const double Crown = FMath::Clamp(0.34 + 0.09 * Long, 0.4, 0.72);
		for (const double Edge : { -0.42, 0.42 })
		{
			Model.Box(On(0.5, Edge, 0.2), FVector(Long, 0.06, 0.1) * U, IronDark, Turn, Tip);
			Model.Box(On(0.5, Edge, Crown), FVector(Long * (Panels - 1.0) / Panels + 0.06, 0.08, 0.07) * U, Iron, Turn, Tip);
			for (int32 Panel = 0; Panel < Panels; ++Panel)
			{
				const FVector Top = On((Panel + 0.5) / Panels, Edge, Crown);
				Model.Rod(On(static_cast<double>(Panel) / Panels, Edge, 0.2), Top, 0.03 * U, Iron, 3);
				Model.Rod(Top, On((Panel + 1.0) / Panels, Edge, 0.2), 0.03 * U, IronDark, 3);
			}
		}
	}
}
