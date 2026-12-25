#include "Campaign/CampaignTrueWoods.h"

#include "Async/ParallelFor.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/MapRivers.h"
#include "Campaign/MapTowns.h"
#include "Campaign/MapWoods.h"
#include "Campaign/TheaterStillMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, THE LAND AS IT LIES, tc.Map.TrueWoods; Brian, 24 December 2026, of all the game's graphics: "Make it look
 * great"; that day's pick, "Add the realistic look".)
 *
 * The campaign map's trees as they are planted with the switch on. ACampaignMapActor::BuildTrees keeps its squares of
 * country, and which of them stand and are shown; what one square holds is made here instead:
 *   - LayTrueSquare works it out, plain numbers, on any thread: which places have their tree (Campaign/MapWoods.h), what
 *     each is and what colour, its card, and under them the dark floor of the woods and the shade of the trees at their
 *     edges. It reads the map's data, its ground and its paint, which stand still while the woods are planted.
 *   - StandTrueSquare makes one mesh of it: the cards in M_MapWoods (they turn to the eye in the material), the dark
 *     in M_MapShade.
 * A tree is four points where a ball or a cone was twenty to thirty-five, so there is room for twice the trees.
 * The trees along the rivers and the cuttings of the railways wait for the rivers and the railways, which come from the
 * rules after the table is built: PlantBanks owes every square a second planting then, a few a frame.
 */

namespace
{
	/** A triangle wound so that it is seen from above, as FCampaignMeshBuffers winds its own. */
	void FaceUp(const TArray<FVector>& Points, TArray<int32>& Faces, int32 A, int32 B, int32 C)
	{
		const FVector Facing = (Points[B] - Points[C]) ^ (Points[A] - Points[C]);
		Faces.Add(A);
		Faces.Add(Facing.Z >= 0.0 ? B : C);
		Faces.Add(Facing.Z >= 0.0 ? C : B);
	}
	/** The way the lamp's light runs over the table, north and east (ACampaignEnvironment's KeyLight stands at this turn), and how long its shade is for one of height under the film's low lamp. */
	const double LampTurn = 69.0, LampFalls = 34.0;
}

void ACampaignMapActor::LayTrueSquare(const FIntPoint& Of, double Side, const TArray<double>& TownRounds, FTrueSquare& Out) const
{
	namespace Woods = TheaterMapWoods;
	const TrueLand::FNumbers& Look = TrueLand::Numbers();
	const double West = Of.X * Side, North = Of.Y * Side;
	const double East = FMath::Min(West + Side, static_cast<double>(Data.Width)), South = FMath::Min(North + Side, static_cast<double>(Data.Height));
	const double U = UnitScale;

	// ---- the ground: as high as it is drawn, close to and by the next coarser sheet of it, so that nothing thin that is laid on it goes under
	auto Lain = [this](int32 I, int32 J) -> double
	{
		I = FMath::Clamp(I, 0, Terrain.NX - 1);
		J = FMath::Clamp(J, 0, Terrain.NY - 1);
		const double Own = Terrain.Height[Terrain.Index(I, J)];
		double High = Own;
		if (HomeLand.Heights.IsValidIndex(1) && HomeLand.Sizes.IsValidIndex(1))
		{
			const FIntPoint Size = HomeLand.Sizes[1];
			const TArray<float>& Coarse = HomeLand.Heights[1];
			const int32 A = FMath::Min(I / 2, Size.X - 1), B = FMath::Min(J / 2, Size.Y - 1);
			const int32 A1 = FMath::Min(A + (I & 1), Size.X - 1), B1 = FMath::Min(B + (J & 1), Size.Y - 1);
			High = FMath::Max(High, FMath::Min(Own + 0.3, 0.5 * (Coarse[B * Size.X + A1] + Coarse[B1 * Size.X + A])));
		}
		return FMath::Max(High, 0.0);
	};
	auto LainAt = [this, &Lain](double X, double Y) -> double
	{
		const double GX = X / Terrain.Cell, GY = Y / Terrain.Cell;
		const int32 I = FMath::FloorToInt32(GX), J = FMath::FloorToInt32(GY);
		const double FX = GX - I, FY = GY - J;
		return FMath::Lerp(FMath::Lerp(Lain(I, J), Lain(I + 1, J), FX), FMath::Lerp(Lain(I, J + 1), Lain(I + 1, J + 1), FX), FY);
	};
	auto IndexAt = [this](double X, double Y)
	{
		return Terrain.Index(FMath::Clamp(FMath::RoundToInt32(X / Terrain.Cell), 0, Terrain.NX - 1), FMath::Clamp(FMath::RoundToInt32(Y / Terrain.Cell), 0, Terrain.NY - 1));
	};
	auto WoodedAt = [this, &IndexAt](double X, double Y) { return Paint.Ground[IndexAt(X, Y)].A / 255.0; };
	auto InTown = [this, &IndexAt, &TownRounds](double X, double Y, double More)
	{
		const int32 RegionId = Terrain.Region[IndexAt(X, Y)];
		return TownRounds.IsValidIndex(RegionId) && FVector2D::Distance(Data.Regions[RegionId].Center, FVector2D(X, Y)) < TownRounds[RegionId] + More;
	};

	// ---- what keeps its ground: the railways, the rivers, the bridges and fords, the pieces, the guns
	struct FLeg { FVector2D A, B; };
	TArray<FLeg, TInlineAllocator<32>> Lines;
	const FBox2D Near(FVector2D(West - 2.0, North - 2.0), FVector2D(East + 2.0, South + 2.0));
	for (const FLandRail& Rail : Land.Rails)
	{
		if (!Data.Regions.IsValidIndex(Rail.A) || !Data.Regions.IsValidIndex(Rail.B))
		{
			continue;
		}
		const FVector2D Stops[3] = { Data.Regions[Rail.A].Center, Rail.At, Data.Regions[Rail.B].Center };
		for (int32 Leg = 0; Leg < 2; ++Leg)
		{
			FBox2D Round(ForceInit);
			Round += Stops[Leg];
			Round += Stops[Leg + 1];
			if (Round.Intersect(Near))
			{
				Lines.Add({ Stops[Leg], Stops[Leg + 1] });
			}
		}
	}
	for (const FDrawnBridge& Bridge : DrawnBridges) // (and on no bridge's landing)
	{
		if (Near.IsInside(Bridge.From) || Near.IsInside(Bridge.To))
		{
			Lines.Add({ Bridge.From, Bridge.To });
		}
	}
	TArray<FVector2D, TInlineAllocator<16>> Crossings;
	for (const FLandCrossing& Crossing : Land.Crossings)
	{
		if (Near.IsInside(Crossing.At))
		{
			Crossings.Add(Crossing.At);
		}
	}
	TArray<FVector2D, TInlineAllocator<16>> Guns;
	const FBox2D NearGuns = Near.ExpandBy(5.0);
	for (const FVector2D& Spot : GunClearings)
	{
		if (NearGuns.IsInside(Spot))
		{
			Guns.Add(Spot);
		}
	}
	const TArray<FSeatGround> Seats = SeatGroundsNear(Near); // (tc.Map.TrueSeats: the shipyards and the airfields)
	// (A river in a wood is open to the sky: no tree stands in it or on its very bank, and on the bank toward the eye, which
	// looks north over the table, none so near that its crown lies over the water.)
	struct FWater { FVector2D A, Along; double Long, HalfA, HalfB; };
	TArray<FWater, TInlineAllocator<32>> Waters;
	const FBox2D NearWater = Near.ExpandBy(2.0);
	for (int32 River = 0; River < RiverPaths.Num(); ++River)
	{
		const TArray<FVector2D>& Path = RiverPaths[River];
		for (int32 K = 1; K < Path.Num() && RiverHalf.IsValidIndex(River) && K < RiverHalf[River].Num(); ++K)
		{
			FBox2D Round(ForceInit);
			Round += Path[K - 1];
			Round += Path[K];
			if (Round.Intersect(NearWater))
			{
				const FVector2D Along = Path[K] - Path[K - 1];
				Waters.Add({ Path[K - 1], Along, FMath::Max(Along.SizeSquared(), 1.0e-9), RiverHalf[River][K - 1], RiverHalf[River][K] });
			}
		}
	}
	auto Drowned = [&Waters](double X, double Y)
	{
		return Waters.ContainsByPredicate([X, Y](const FWater& Water)
		{
			for (int32 Way = 0; Way < 2; ++Way)
			{
				const FVector2D From(X - Water.A.X, Y - Way * 1.1 - Water.A.Y);
				const double T = FMath::Clamp(FVector2D::DotProduct(From, Water.Along) / Water.Long, 0.0, 1.0);
				const double Clear = FMath::Lerp(Water.HalfA, Water.HalfB, T) + (Way == 0 ? 0.4 : 0.1);
				if ((From - Water.Along * T).SizeSquared() < Clear * Clear)
				{
					return true;
				}
			}
			return false;
		});
	};
	auto Held = [&](double X, double Y)
	{
		const FVector2D Here(X, Y);
		const int32 RegionId = Terrain.Region[IndexAt(X, Y)];
		if (TreeClearingsKept.IsValidIndex(RegionId) && TreeClearingsKept[RegionId].ContainsByPredicate([&Here, &Kept = TreeClearingsKept[RegionId]](const FVector2D& Spot) { return FVector2D::DistSquared(Spot, Here) < FMath::Square(ArmyClearing(static_cast<int32>(&Spot - Kept.GetData()))); }))
		{
			return true;
		}
		if (Guns.ContainsByPredicate([&Here](const FVector2D& Spot) { return FVector2D::DistSquared(Spot, Here) < 4.6 * 4.6; })
			|| Crossings.ContainsByPredicate([&Here](const FVector2D& Spot) { return FVector2D::DistSquared(Spot, Here) < 1.5 * 1.5; })
			|| Seats.ContainsByPredicate([&Here](const FSeatGround& Seat) { return Seat.Off(Here) < 0.9; }))
		{
			return true;
		}
		return Lines.ContainsByPredicate([&Here](const FLeg& Leg)
		{
			const FVector2D Along = Leg.B - Leg.A;
			const double Long = Along.SizeSquared();
			const double T = Long > 1.0e-9 ? FMath::Clamp(FVector2D::DotProduct(Here - Leg.A, Along) / Long, 0.0, 1.0) : 0.0;
			return FVector2D::DistSquared(Leg.A + Along * T, Here) < 1.1 * 1.1;
		});
	};

	// ---- the dark on the ground
	auto Lay = [this, &Out](double X, double Y, double High, double Dark) -> int32
	{
		Out.DarkPaint.Add(FColor(0, 0, 0, static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Dark * 255.0), 0, 255))));
		return Out.Dark.Add(MapToWorld(X, Y, High));
	};
	const double Turned = FMath::DegreesToRadians(LampTurn);
	const double AwayX = FMath::Cos(Turned), AwayY = FMath::Sin(Turned); // (the world's X, north, and Y, east)
	const double Long = FMath::Min(1.0 / FMath::Tan(FMath::DegreesToRadians(LampFalls)), 1.5) * Look.Long;

	// ---- one tree: its card, and where it stands at the edge of a wood or by itself its shade
	auto Plant = [&](const Woods::FPlace& At, double Size, double FirShare, bool bShade)
	{
		const Woods::FDress Worn = Woods::Dress(At, FirShare, TreeLook);
		const TheaterMapCrowns::FCard Card = TheaterMapCrowns::CardOf(Worn.Kind);
		const FVector Foot = SurfacePoint(At.X, At.Y, 0.0);
		const double Tall = Worn.Tall * Size * U;
		if (bShade && Look.Shade > 0.0f)
		{
			Woods::FTree Tree = Woods::ShadeOf(Worn.Kind, Size * U, At.Seed);
			Tree.X = Foot.X;
			Tree.Y = Foot.Y;
			const double Dark = Look.Shade * (Worn.Kind == TheaterMapCrowns::EKind::Bare ? 0.6 : 1.0); // (bare boughs let the light through)
			Woods::Shade(Tree, AwayX, AwayY, Long,
				[&](double WX, double WY, double K)
				{
					const FVector2D Under = WorldToMap(FVector(WX, WY, 0.0));
					return Lay(Under.X, Under.Y, LainAt(Under.X, Under.Y) + 0.1, K * Dark);
				},
				[&Out](int32 A, int32 B, int32 C) { FaceUp(Out.Dark, Out.DarkFaces, A, B, C); });
		}
		const int32 First = Out.Points.Num();
		const FVector Middle = Foot + FVector(0.0, 0.0, Card.Middle * Tall);
		const double Wide = Card.HalfWide * Tall, High = Card.HalfHigh * Tall;
		const int32 Cell = Woods::CellOf(Worn.Kind, At.Seed);
		// (half a dot in from the picture's edge, that its neighbour does not show)
		constexpr double Dot = 0.5 / TheaterMapCrowns::SheetSide;
		const double Left = static_cast<double>(Cell % TheaterMapCrowns::Across) / TheaterMapCrowns::Across + Dot, Right = static_cast<double>(Cell % TheaterMapCrowns::Across + 1) / TheaterMapCrowns::Across - Dot;
		const double Top = static_cast<double>(Cell / TheaterMapCrowns::Across) / TheaterMapCrowns::Down + Dot, Low = static_cast<double>(Cell / TheaterMapCrowns::Across + 1) / TheaterMapCrowns::Down - Dot;
		const double Fallen = SnowLying(FVector2D(At.X, At.Y), WinterHard);
		const float Leaf = Look.Leaf * (Worn.Kind == TheaterMapCrowns::EKind::Bare ? FMath::Lerp(Woods::Wet(Fallen), 1.0f, Look.SnowEven) : 1.0f);
		const FColor Colour(Woods::Kept(Worn.Leaf.R * Leaf), Woods::Kept(Worn.Leaf.G * Leaf), Woods::Kept(Worn.Leaf.B * Leaf), 255);
		const FVector2D Snow(Fallen * Look.Snow * FMath::Lerp(Woods::Carries(Worn.Kind, At.Seed), 1.0f, Look.SnowEven), 0.0);
		for (int32 K = 0; K < 4; ++K)
		{
			const bool bRight = K == 1 || K == 2, bUp = K >= 2;
			Out.Points.Add(Middle);
			Out.Sheet.Add(FVector2D(bRight ? Right : Left, bUp ? Top : Low));
			Out.Corner.Add(FVector2D(bRight ? Wide : -Wide, bUp ? High : -High));
			Out.Lying.Add(Snow);
			Out.Paint.Add(Colour);
		}
		Out.Faces.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
		++Out.Trees;
	};

	// ---- the woods, and the copses among the fields
	// (From the eye's side away from it: the eye looks north over the table, so the nearest trees are drawn first, and what
	// stands hidden behind them is passed over by its depth before its leaves are worked out. The other way about, as it was
	// until 25 December 2026, a deep wood was painted from the back, and a quarter of its dots for nothing.)
	const int32 I0 = FMath::FloorToInt32(West / Woods::Spacing) - 1, I1 = FMath::CeilToInt32(East / Woods::Spacing), J0 = FMath::FloorToInt32(North / Woods::Spacing) - 1, J1 = FMath::CeilToInt32(South / Woods::Spacing);
	for (int32 Line = J0; Line <= J1; ++Line)
	{
		const int32 J = Look.NearFirst > 0.0f ? J0 + J1 - Line : Line;
		for (int32 I = I0; I <= I1; ++I)
		{
			const Woods::FPlace At = Woods::PlaceAt(I, J);
			if (At.X < West || At.Y < North || At.X >= East || At.Y >= South)
			{
				continue; // (its neighbour's, or off the map)
			}
			const int32 Index = IndexAt(At.X, At.Y);
			const double Wooded = Paint.Ground[Index].A / 255.0, High = Terrain.Height[Index];
			if (High <= 0.0)
			{
				continue;
			}
			const double Standing = Woods::Stand(At.X, At.Y, Wooded);
			if (At.Chance <= Standing * Look.Close)
			{
				if (InTown(At.X, At.Y, 2.1) || Held(At.X, At.Y) || Drowned(At.X, At.Y))
				{
					continue;
				}
				// (a tree inside a wood stands on the wood's own dark floor; one at its edge throws its shade out over the field)
				bool bEdge = false;
				for (int32 Way = 0; Way < 4 && !bEdge; ++Way)
				{
					const double X = At.X + (Way == 0 ? -2.2 : Way == 1 ? 2.2 : 0.0), Y = At.Y + (Way == 2 ? -2.2 : Way == 3 ? 2.2 : 0.0);
					bEdge = Woods::Stand(X, Y, WoodedAt(X, Y)) < 0.6 || InTown(X, Y, 2.1);
				}
				Plant(At, At.Size * (0.9 + 0.22 * Wooded), Woods::Firs(At.Y, High), bEdge);
				continue;
			}
			const double Farm = Paint.Cover[Index].R / 255.0; // (how much of the ground is farmed: CampaignGround.h)
			if (Wooded < 0.3 && Farm > 0.25 && Paint.Masks[Index].A < 90 && At.Chance < Woods::Copse(At.X, At.Y, Farm) && !InTown(At.X, At.Y, 2.1) && !Held(At.X, At.Y) && !Drowned(At.X, At.Y))
			{
				Plant(At, At.Size * 0.8, 0.3 * Woods::Firs(At.Y, High), true);
			}
		}
	}

	// ---- alder and willow along the rivers
	for (int32 River = 0; River < RiverPaths.Num(); ++River)
	{
		const TArray<FVector2D>& Path = RiverPaths[River];
		const TArray<double>* Halves = RiverHalf.IsValidIndex(River) ? &RiverHalf[River] : nullptr;
		double Run = 0.0;
		for (int32 K = 1; K < Path.Num() && Halves && K < Halves->Num(); ++K)
		{
			const FVector2D Along = Path[K] - Path[K - 1];
			const double Length = Along.Size(), Before = Run;
			Run += Length;
			FBox2D Round(ForceInit);
			Round += Path[K - 1];
			Round += Path[K];
			if (Length < 1.0e-6 || !Round.Intersect(Near))
			{
				continue;
			}
			const FVector2D Way = Along / Length;
			for (int32 Step = FMath::CeilToInt32(Before); Step < Run; ++Step)
			{
				for (int32 Flank = -1; Flank <= 1; Flank += 2)
				{
					Woods::FPlace At;
					At.Seed = static_cast<uint32>(River * 99991 + Step * 131 + Flank + 7) * 2654435761u;
					if (Woods::Throw(At.Seed, 3u) > Woods::Bank(Step, Flank, River))
					{
						continue;
					}
					const double Share = (Step - Before) / Length;
					const double Off = FMath::Lerp((*Halves)[K - 1], (*Halves)[K], Share) + 0.45 + 1.1 * Woods::Throw(At.Seed, 1u) * Woods::Throw(At.Seed, 2u);
					const FVector2D Middle = Path[K - 1] + Way * (Step - Before);
					At.X = Middle.X - Way.Y * Off * Flank;
					At.Y = Middle.Y + Way.X * Off * Flank;
					if (At.X < West || At.Y < North || At.X >= East || At.Y >= South)
					{
						continue;
					}
					const int32 Index = IndexAt(At.X, At.Y);
					if (Terrain.Height[Index] <= 0.0f || Paint.Masks[Index].A > 90 || InTown(At.X, At.Y, 1.2) || Held(At.X, At.Y))
					{
						continue;
					}
					At.Light = 0.85 + 0.3 * Woods::Throw(At.Seed, 5u);
					At.Own = Woods::Throw(At.Seed, 6u);
					At.Kind = Woods::Throw(At.Seed, 7u);
					Plant(At, 0.55 + 0.35 * Woods::Throw(At.Seed, 4u), 0.05, true);
				}
			}
		}
	}

	// ---- (tc.Map.TrueTowns) the trees of the towns' squares and gardens, each where the town was built with it
	TArray<const FTownGround*, TInlineAllocator<8>> HereTowns;
	const FBox2D Whole(FVector2D(West, North), FVector2D(East, South));
	for (const FTownGround& Town : TownGrounds)
	{
		if (!Town.Round.bIsValid || !Town.Round.Intersect(Whole))
		{
			continue;
		}
		HereTowns.Add(&Town);
		for (int32 Which = 0; Which < Town.Trees.Num(); ++Which)
		{
			const FVector& Tree = Town.Trees[Which];
			if (Tree.X < West || Tree.Y < North || Tree.X >= East || Tree.Y >= South || Drowned(Tree.X, Tree.Y))
			{
				continue; // (its neighbour's, or in the river)
			}
			Woods::FPlace At;
			At.X = Tree.X;
			At.Y = Tree.Y;
			At.Seed = static_cast<uint32>(Town.Region * 99991 + Which * 131 + 17) * 2654435761u;
			At.Light = 0.85 + 0.3 * Woods::Throw(At.Seed, 5u);
			At.Own = Woods::Throw(At.Seed, 6u);
			At.Kind = Woods::Throw(At.Seed, 7u);
			Plant(At, Tree.Z / (1.5 * U) * Look.TownTrees, 0.0, true);
		}
	}

	// ---- the floor of the woods, on the ground's own points; and with it the ground trodden dark that a town stands on
	const bool bFloor = Look.Floor > 0.0f && Out.Trees > 0, bTrodden = Look.TownGround > 0.0f && HereTowns.Num() > 0;
	if (bFloor || bTrodden)
	{
		const double Cell = Terrain.Cell;
		const int32 A0 = FMath::CeilToInt32(West / Cell - 1.0e-6), A1 = FMath::Min(FMath::CeilToInt32(East / Cell - 1.0e-6), Terrain.NX - 1);
		const int32 B0 = FMath::CeilToInt32(North / Cell - 1.0e-6), B1 = FMath::Min(FMath::CeilToInt32(South / Cell - 1.0e-6), Terrain.NY - 1);
		const int32 Row = A1 - A0 + 1;
		TArray<float> Dark, Trodden;
		TArray<int32> Laid;
		Dark.Init(0.0f, FMath::Max(Row, 0) * FMath::Max(B1 - B0 + 1, 0));
		Trodden.Init(0.0f, Dark.Num());
		Laid.Init(INDEX_NONE, Dark.Num());
		if (Dark.Num() > 0)
		{
			for (const FTownGround* Town : HereTowns)
			{
				for (const FVector& Plot : Town->Plots)
				{
					TheaterMapTowns::Trodden({ Plot.X, Plot.Y, Plot.Z }, Cell, A0, B0, Row, B1 - B0 + 1, Trodden.GetData());
				}
			}
		}
		for (int32 J = B0; J <= B1; ++J)
		{
			for (int32 I = A0; I <= A1; ++I)
			{
				const double X = I * Cell, Y = J * Cell;
				const int32 Index = Terrain.Index(I, J), Slot = (J - B0) * Row + I - A0;
				Trodden[Slot] *= Terrain.Height[Index] > 0.0f ? Look.TownGround * static_cast<float>(1.0 - 0.5 * SnowLying(FVector2D(X, Y), WinterHard)) : 0.0f;
				const double Standing = bFloor && Terrain.Height[Index] > 0.0f ? Woods::Stand(X, Y, Paint.Ground[Index].A / 255.0) : 0.0;
				if (Standing > 0.15 && !InTown(X, Y, 2.1) && !Held(X, Y))
				{
					// (a bare wood is an open one, and snow lies on its floor)
					const double Open = (TreeLook == 4 ? 0.6 : 1.0) * (1.0 - 0.5 * SnowLying(FVector2D(X, Y), WinterHard));
					Dark[Slot] = static_cast<float>(Look.Floor * Woods::Floor(Standing) * Open);
				}
			}
		}
		auto PointAt = [&](int32 I, int32 J)
		{
			const int32 Slot = (J - B0) * Row + I - A0;
			if (Laid[Slot] == INDEX_NONE)
			{
				// (A town's ground lies on the finest sheet alone and closer to it, as the town itself does: over the coarser
				// one it would lie on the streets of every hilly town, whose cobbles are 0.04 high.)
				const bool bTown = Trodden[Slot] > Dark[Slot];
				Laid[Slot] = Lay(I * Cell, J * Cell, bTown ? FMath::Max(static_cast<double>(Terrain.Height[Terrain.Index(I, J)]), 0.0) + 0.02 : Lain(I, J) + 0.06, FMath::Max(Dark[Slot], Trodden[Slot]));
			}
			return Laid[Slot];
		};
		for (int32 J = B0; J < B1; ++J)
		{
			for (int32 I = A0; I < A1; ++I)
			{
				const int32 Slot = (J - B0) * Row + I - A0;
				if (Dark[Slot] + Dark[Slot + 1] + Dark[Slot + Row] + Dark[Slot + Row + 1] + Trodden[Slot] + Trodden[Slot + 1] + Trodden[Slot + Row] + Trodden[Slot + Row + 1] <= 0.0f)
				{
					continue;
				}
				// (cut across as the ground's own tiles are)
				const int32 A = PointAt(I, J), B = PointAt(I + 1, J), C = PointAt(I, J + 1), D = PointAt(I + 1, J + 1);
				FaceUp(Out.Dark, Out.DarkFaces, A, C, B);
				FaceUp(Out.Dark, Out.DarkFaces, B, C, D);
			}
		}
	}

	if (Out.Points.Num() > 0)
	{
		// (Every card's points lie at its middle and are moved out by the material. The square's box is kept as wide and as
		// tall as its trees by two points more, that no triangle uses, or a tree would vanish at the picture's edge.)
		const FBox Round(Out.Points);
		for (const FVector& Far : { Round.Min - FVector(20.0, 20.0, 5.0), Round.Max + FVector(20.0, 20.0, 25.0) })
		{
			Out.Points.Add(Far);
			Out.Sheet.Add(FVector2D::ZeroVector);
			Out.Corner.Add(FVector2D::ZeroVector);
			Out.Lying.Add(FVector2D::ZeroVector);
			Out.Paint.Add(FColor(0, 0, 0, 255));
		}
	}
}

UProceduralMeshComponent* ACampaignMapActor::StandTrueSquare(const FTrueSquare& From)
{
	if (From.Faces.Num() == 0 && From.DarkFaces.Num() == 0)
	{
		return nullptr;
	}
	UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("TreeSquare"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false); // (its shade is laid under it)
	Mesh->TranslucencySortPriority = -2; // (under every wash and line of the map)
	Mesh->RegisterComponent();
	int32 Section = 0;
	if (From.Faces.Num() > 0)
	{
		TArray<FVector> Up;
		Up.Init(FVector::UpVector, From.Points.Num());
		Mesh->CreateMeshSection(Section, From.Points, From.Faces, Up, From.Sheet, From.Corner, From.Lying, TArray<FVector2D>(), From.Paint, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(Section++, WoodsMaterial);
	}
	if (From.DarkFaces.Num() > 0)
	{
		TArray<FVector> Up;
		Up.Init(FVector::UpVector, From.Dark.Num());
		Mesh->CreateMeshSection(Section, From.Dark, From.DarkFaces, Up, TArray<FVector2D>(), From.DarkPaint, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(Section, TreeShadeInk);
	}
	return Mesh;
}

void ACampaignMapActor::LayTrueSquares(const TArray<FIntPoint>& Of, double Side, TArray<FTrueSquare>& Out)
{
	TArray<double> TownRounds; // (asked on this thread: the first asking works all of them out)
	TownRounds.Reserve(Data.Regions.Num());
	for (int32 Id = 0; Id < Data.Regions.Num(); ++Id)
	{
		TownRounds.Add(TownRadius(Id));
	}
	Out.Reset();
	Out.SetNum(Of.Num());
	ParallelFor(Of.Num(), [this, &Of, Side, &TownRounds, &Out](int32 Which)
	{
		LayTrueSquare(Of[Which], Side, TownRounds, Out[Which]);
	});
}

void ACampaignMapActor::PlantBanks()
{
	if (!bTrueWoods || TreeSquareOf.Num() == 0)
	{
		return;
	}
	for (int32 K = 0; K < TreeSquareOf.Num(); ++K)
	{
		TreesDue.AddUnique(K); // (a few a frame, those in sight first: PlantTreesDue)
	}
	UE_LOG(LogTheater, Log, TEXT("The woods are planted along the rivers over the next frames: %d squares"), TreesDue.Num());
}

void ACampaignMapActor::KeepTownGrounds(TArray<FTownGround>&& Now)
{
	for (FTownGround& Town : Now)
	{
		for (const FVector& Plot : Town.Plots)
		{
			const FVector2D Far(Plot.Z + TheaterMapTowns::Apron, Plot.Z + TheaterMapTowns::Apron);
			Town.Round += FVector2D(Plot.X, Plot.Y) - Far;
			Town.Round += FVector2D(Plot.X, Plot.Y) + Far;
		}
		for (const FVector& Tree : Town.Trees)
		{
			Town.Round += FVector2D(Tree.X, Tree.Y);
		}
	}
	// (Towns built again, for a quarter given or a yard laid out: only the squares of the woods that hold one that came out
	// otherwise are owed another planting. While the map is being opened none stands yet, and the first planting has them all.)
	TArray<FBox2D> Changed;
	auto Same = [](const TArray<FVector>& A, const TArray<FVector>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 K = 0; K < A.Num(); ++K)
		{
			if (!A[K].Equals(B[K], 0.01))
			{
				return false;
			}
		}
		return true;
	};
	if (bTrueWoods && TreeSquareOf.Num() > 0)
	{
		for (const FTownGround& Town : Now)
		{
			const FTownGround* Was = TownGrounds.FindByPredicate([&Town](const FTownGround& Each) { return Each.Region == Town.Region; });
			if (Was && Same(Was->Plots, Town.Plots) && Same(Was->Trees, Town.Trees))
			{
				continue;
			}
			Changed.Add(Town.Round);
			if (Was)
			{
				Changed.Add(Was->Round);
			}
		}
		for (const FTownGround& Was : TownGrounds)
		{
			if (!Now.ContainsByPredicate([&Was](const FTownGround& Each) { return Each.Region == Was.Region; }))
			{
				Changed.Add(Was.Round); // (a town that is no more)
			}
		}
	}
	TownGrounds = MoveTemp(Now);
	const double Side = TreeSquare / UnitScale;
	for (int32 K = 0; K < TreeSquareOf.Num() && Changed.Num() > 0; ++K)
	{
		const FVector2D Corner(TreeSquareOf[K].X * Side, TreeSquareOf[K].Y * Side);
		const FBox2D Box(Corner, Corner + FVector2D(Side, Side));
		if (Changed.ContainsByPredicate([&Box](const FBox2D& Each) { return Each.bIsValid && Each.Intersect(Box); }))
		{
			TreesDue.AddUnique(K); // (a few a frame, those in sight first: PlantTreesDue)
		}
	}
}

void ACampaignMapActor::FadeTreeShade(float CameraDistance)
{
	if (!TreeShadeInk && !RiverShadeInk)
	{
		return;
	}
	// (The trees come and go at 7,200 (UpdateForCamera). A whole country of woods grew dark at once with them, so the dark
	// under them fades in over the last stretch before. By moonlight black on dark ground would read as the fog of war.)
	const float Share = 1.0f - FMath::SmoothStep(5600.0f, 7100.0f, CameraDistance);
	const float Night = FMath::Lerp(1.0f, 0.45f, GetMoonlight());
	const float Now = Share * Night;
	if (FMath::Abs(Now - TreeShadeShown) > 0.005f || (Now == 0.0f && TreeShadeShown != 0.0f))
	{
		TreeShadeShown = Now;
		if (TreeShadeInk)
		{
			TreeShadeInk->SetScalarParameterValue(TEXT("Opacity"), Now);
		}
	}
	// (the damp ground along the rivers is seen from higher, and thins out where a river is a thread)
	const float Damp = Night * (1.0f - 0.7f * FMath::SmoothStep(8000.0f, 14000.0f, CameraDistance));
	if (RiverShadeInk && FMath::Abs(Damp - RiverShadeShown) > 0.005f)
	{
		RiverShadeShown = Damp;
		RiverShadeInk->SetScalarParameterValue(TEXT("Opacity"), Damp);
	}
}
