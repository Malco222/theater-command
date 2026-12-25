#include "Campaign/CampaignMapActor.h"

#include "Campaign/BigWorks.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/MapTowns.h"
#include "Campaign/TheaterSpeed.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, THE GREAT WORKS. Brian, 24 December 2026: "Make factories more noticeable on the map because they are
 * strategic assets to attack or try to capture"; that day's pick, "Factory signs and smoking factories".)
 *
 * A town's factories were sheds the size of its houses, among its houses: counted by nobody. With "tc.Map.BigWorks 1"
 * they stand beside the town, one tall brick hall with a saw-tooth roof and one great stack for each, up to six, in one
 * row (or two, where a small province has no room for one). The stacks of a country at work send up a heavy brown smoke;
 * those of a country with nothing on order a thin pale one; and a works the player knows to be bombed out is a roofless
 * shell with a broken stack and no smoke. Where a yard stands is reckoned by Campaign/BigWorks.h, with its cloud test in
 * Tools/big_works: on its own province's dry land, clear of where the armies stand, of the rivers and the railways.
 *
 * How it hangs together:
 *   - TendBigWorks is called by ShowBuildings, before anything else of a province's works is stood, and by the table's
 *     tick where the switch was turned or a raid told. It seats the yards (once: a yard moves only when its town outgrows
 *     it), has the towns built again if a yard stands in among their roofs, clears the trees, and stands the halls.
 *   - The town's builder is told that such a town has no sheds of its own, and to keep off a yard among its roofs
 *     (FillTownSite). A town with no ground for a yard, an island all harbour, keeps its sheds as they were.
 *   - ShowBuildings no longer stands its own small works for the factories built since the war began: a new factory is one
 *     hall more in the row.
 *   - The smoke is drawn with the rest of the table's (UpdateSmoke), from BigWorksStacks.
 *   - With "tc.Map.TrueTowns" the halls wear the towns' painted sheet (Campaign/MapTowns.h) as the houses beside them do:
 *     brick with rows of tall windows, slate on the saw-teeth, soot on all of it and up the stacks.
 * One mesh for the world, a still one, stood again only when a count changes. Looks only: no rule reads it, nothing of it
 * is saved. "-TheaterBigWorks" turns it on for a picture.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarBigWorks(
		TEXT("tc.Map.BigWorks"), 0,
		TEXT("1: every town's factories stand beside it on the campaign map as a row of tall brick halls, one great smoking stack for each (up to six); the wrecked ones known to the player roofless and cold, and only a thin pale smoke where nothing is on order; 0: small sheds among the town's houses, as before. The towns are built again when it is turned (as -TheaterBigWorks)."));
	TAutoConsoleVariable<float> CVarBigWorksLight(
		TEXT("tc.Map.BigWorksLight"), 1.0f,
		TEXT("How light the great works' brick is painted beside what was drawn for them (1.0), 0.5 to 1.5; read when they are stood again. For trying on the Mac."));
	TAutoConsoleVariable<float> CVarBigWorksSmoke(
		TEXT("tc.Map.BigWorksSmoke"), 1.0f,
		TEXT("How thick the great works' smoke is beside what was drawn for it (1.0), 0 to 1.6; 0 none."));

	/** Quads and boxes set straight into a model, no more points than are seen. */
	struct FWorksBuilder
	{
		FMiniatureMesh& Into;
		double Size; // the yard's own unit, in the table's
		float Light;

		using EStrip = TheaterMapTowns::EStrip;

		/** The colour written, and (tc.Map.TrueTowns) how much of its light it keeps under the soot. */
		FColor Paint(const TCHAR* Hex, float Left = 1.0f) const
		{
			const FLinearColor Clean(FColor::FromHex(Hex));
			const FLinearColor Drawn = Left < 1.0f ? Into.Sooted(Clean, Left) : Clean;
			FLinearColor Lit = Drawn * Light;
			Lit.A = 1.0f;
			return Lit.GetClamped().ToFColor(true);
		}
		/** A place on the sheet's plain stone, for what is neither wall nor roof. */
		FVector2D Bare(double Along, double Down) const
		{
			return FVector2D(Along / (TheaterMapTowns::Spans * Size), TheaterMapTowns::DownAt(EStrip::Stone, Down));
		}
		/** A face by its four corners, the first two its lower edge; and what of the sheet it wears, Top of the strip's height left out over it (a wall broken off). */
		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, const FColor& Ink, EStrip Wears = EStrip::Stone, double Top = 0.0)
		{
			const FVector Facing = Outward.GetSafeNormal();
			const int32 First = Into.Vertices.Num();
			for (const FVector& Each : { A, B, C, D })
			{
				Into.Vertices.Add(Each);
				Into.Normals.Add(Facing);
				Into.Colors.Add(Ink);
			}
			if (Into.bTrim)
			{
				namespace Sheet = TheaterMapTowns;
				const double Long = (B - A).Size() / Size, Deep = (C - B).Size() / Size;
				const double Start = Sheet::Throw(static_cast<uint32>(FMath::FloorToInt32(A.X * 0.5)) + 70000u, static_cast<uint32>(FMath::FloorToInt32(A.Y * 0.5)) + 70000u);
				double Left = Start, Run = Long / Sheet::Spans, Foot = 1.0;
				if (Wears == EStrip::Works)
				{
					// (as many whole windows as are as broad as they were painted, and at least one)
					const Sheet::FStrip Strip = Sheet::StripOf(Wears);
					Left = static_cast<double>(FMath::FloorToInt32(Start * Sheet::Bays)) / Sheet::Bays;
					Run = static_cast<double>(FMath::Max(1, FMath::RoundToInt32(Long / FMath::Max(Deep, 0.05) * (1.0 - Top) * Strip.Deep * Sheet::Bays / Sheet::Wide))) / Sheet::Bays;
				}
				else if (Wears == EStrip::Stone)
				{
					Foot = FMath::Clamp(Deep / 0.4, 0.1, 1.0);
				}
				const double Upper = Sheet::DownAt(Wears, Top), Lower = Sheet::DownAt(Wears, Foot);
				Into.Trim.Add(FVector2D(Left, Lower));
				Into.Trim.Add(FVector2D(Left + Run, Lower));
				Into.Trim.Add(FVector2D(Left + Run, Upper));
				Into.Trim.Add(FVector2D(Left, Upper));
			}
			// (wound as the engine wants it: its front is the side the corners run round clockwise)
			const bool bAsGiven = FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Facing) < 0.0;
			for (const int32 Corner : { 0, bAsGiven ? 1 : 2, bAsGiven ? 2 : 1, 0, bAsGiven ? 2 : 3, bAsGiven ? 3 : 2 })
			{
				Into.Triangles.Add(First + Corner);
			}
		}
		/** A block standing square to the map: from its south-west foot corner, so far north, east and up (in the yard's unit); its top and its four sides, which wear Sides where they are broad enough for it. */
		void Block(const FVector& Foot, double North, double East, double Up, const FColor& Ink, bool bTop = true, EStrip Sides = EStrip::Stone, EStrip Lid = EStrip::Stone, double Top = 0.0)
		{
			const EStrip AlongEast = East > 0.25 && Up > 0.12 ? Sides : EStrip::Stone, AlongNorth = North > 0.25 && Up > 0.12 ? Sides : EStrip::Stone;
			const FVector N(North * Size, 0.0, 0.0), E(0.0, East * Size, 0.0), U(0.0, 0.0, Up * Size);
			Quad(Foot, Foot + E, Foot + E + U, Foot + U, -FVector::ForwardVector, Ink, AlongEast, Top);
			Quad(Foot + N, Foot + N + E, Foot + N + E + U, Foot + N + U, FVector::ForwardVector, Ink, AlongEast, Top);
			Quad(Foot, Foot + N, Foot + N + U, Foot + U, -FVector::RightVector, Ink, AlongNorth, Top);
			Quad(Foot + E, Foot + E + N, Foot + E + N + U, Foot + E + U, FVector::RightVector, Ink, AlongNorth, Top);
			if (bTop)
			{
				Quad(Foot + U, Foot + U + N, Foot + U + N + E, Foot + U + E, FVector::UpVector, Ink, Lid);
			}
		}
		/** A round stack or a ring of it: sides alone, and a lid where it is asked for; its upper end in an ink of its own (blackened by its smoke). */
		void Round(const FVector& Foot, double FootOut, double TopOut, double Up, const FColor& Ink, const FColor& TopInk, int32 Sides, bool bLid)
		{
			const FVector Top = Foot + FVector(0.0, 0.0, Up * Size);
			const int32 First = Into.Vertices.Num();
			for (int32 K = 0; K <= Sides; ++K)
			{
				const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
				const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
				Into.Vertices.Add(Foot + Out * (FootOut * Size));
				Into.Vertices.Add(Top + Out * (TopOut * Size));
				for (const FColor& Each : { Ink, TopInk })
				{
					Into.Normals.Add(Out);
					Into.Colors.Add(Each);
				}
				if (Into.bTrim)
				{
					const double Along = UE_DOUBLE_TWO_PI * FootOut * Size * K / Sides + Foot.X + Foot.Y;
					Into.Trim.Add(Bare(Along, 1.0));
					Into.Trim.Add(Bare(Along, 0.0));
				}
			}
			for (int32 K = 0; K < Sides; ++K)
			{
				const int32 A = First + 2 * K, B = A + 1, C = A + 2, D = A + 3;
				const bool bAsGiven = FVector::DotProduct(FVector::CrossProduct(Into.Vertices[B] - Into.Vertices[A], Into.Vertices[C] - Into.Vertices[A]), Into.Normals[A]) < 0.0;
				for (const int32 Corner : { A, bAsGiven ? B : C, bAsGiven ? C : B, C, bAsGiven ? B : D, bAsGiven ? D : B })
				{
					Into.Triangles.Add(Corner);
				}
			}
			if (bLid)
			{
				const int32 Middle = Into.Vertices.Add(Top);
				Into.Normals.Add(FVector::UpVector);
				Into.Colors.Add(Ink);
				for (int32 K = 0; K <= Sides; ++K)
				{
					const FVector Rim = Into.Vertices[First + 2 * K + 1];
					Into.Vertices.Add(Rim);
					Into.Normals.Add(FVector::UpVector);
					Into.Colors.Add(Ink);
				}
				for (int32 K = 0; K < Sides + 2 && Into.bTrim; ++K)
				{
					Into.Trim.Add(Bare(Foot.X + Foot.Y, 0.5));
				}
				for (int32 K = 0; K < Sides; ++K)
				{
					const int32 A = Middle + 1 + K, B = A + 1;
					const bool bAsGiven = FVector::CrossProduct(Into.Vertices[A] - Top, Into.Vertices[B] - Top).Z < 0.0;
					Into.Triangles.Add(Middle);
					Into.Triangles.Add(bAsGiven ? A : B);
					Into.Triangles.Add(bAsGiven ? B : A);
				}
			}
		}
	};
}

bool ACampaignMapActor::BigWorksWanted()
{
	static const bool bBigWorksAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterBigWorks"));
	return bBigWorksAsked || CVarBigWorks.GetValueOnGameThread() != 0;
}

double ACampaignMapActor::BigWorksSmokeThick()
{
	return FMath::Clamp(static_cast<double>(CVarBigWorksSmoke.GetValueOnGameThread()), 0.0, 1.6);
}

void ACampaignMapActor::ShowFactories(const TMap<int32, int32>& FromRules)
{
	if (!FromRules.OrderIndependentCompareEqual(FactoriesTold))
	{
		FactoriesTold = FromRules;
		bBigWorksStale = true;
	}
}

int32 ACampaignMapActor::FactoriesAt(int32 RegionId) const
{
	if (const int32* Told = FactoriesTold.Find(RegionId))
	{
		return FMath::Max(*Told, 0);
	}
	if (!Data.Regions.IsValidIndex(RegionId))
	{
		return 0;
	}
	// (the map's own count, as the war began, and what has been built since; where a factory was sent to the rear by train
	// only the rules' own list of towns knows it, which the controller hands to ShowFactories)
	return FMath::Max(Data.Regions[RegionId].Factories + (LastWorks.IsValidIndex(RegionId) ? static_cast<int32>(LastWorks[RegionId].X) : 0), 0);
}

double ACampaignMapActor::OffBigWorks(int32 RegionId, const FVector2D& Spot) const
{
	const FBigWorksYard* const Yard = BigWorksYards.Find(RegionId);
	return Yard && Yard->bStands ? TheaterBigWorks::OffYard(Spot.X - Yard->Middle.X, Spot.Y - Yard->Middle.Y, Yard->HalfWide, Yard->HalfDeep) : 1.0e9;
}

bool ACampaignMapActor::BigWorksHideWord(int32 RegionId, const FVector2D& Spot, double HalfLong, double Tall, double Behind) const
{
	auto Hides = [&](int32 Id)
	{
		const FBigWorksYard* const Yard = BigWorksYards.Find(Id);
		return Yard && Yard->bStands && TheaterBigWorks::HidesWord(Spot.X - Yard->Middle.X, Spot.Y - Yard->Middle.Y, Yard->HalfWide, Yard->HalfDeep, HalfLong, Tall, Behind);
	};
	if (Hides(RegionId))
	{
		return true;
	}
	for (const int32 Next : Data.Regions[RegionId].Neighbors)
	{
		if (Hides(Next))
		{
			return true;
		}
	}
	return false;
}

bool ACampaignMapActor::BigWorksInTown(int32 RegionId) const
{
	const FBigWorksYard* const Yard = BigWorksYards.Find(RegionId);
	return Yard && Yard->bStands && OffBigWorks(RegionId, Data.Regions[RegionId].Center) < TownRadius(RegionId);
}

void ACampaignMapActor::BigWorksSpots(int32 RegionId, double Apart, TArray<FVector2D>& OutSpots) const
{
	const FBigWorksYard* const Yard = BigWorksYards.Find(RegionId);
	if (!Yard || !Yard->bStands)
	{
		return;
	}
	const int32 Along = FMath::Max(1, FMath::CeilToInt32(2.0 * Yard->HalfWide / Apart));
	for (int32 K = 0; K < Along; ++K)
	{
		OutSpots.Add(Yard->Middle + FVector2D(((K + 0.5) * 2.0 / Along - 1.0) * Yard->HalfWide, 0.0));
	}
}

uint32 ACampaignMapActor::BigWorksTownStamp() const
{
	// What of the great works the towns' builder is told: which towns leave a yard clear among their roofs, and which
	// have no ground for one and keep their own sheds (whose wrecks it builds).
	if (!BigWorksWanted())
	{
		return 0;
	}
	uint32 Stamp = 1;
	for (const FCampaignRegion& Region : Data.Regions)
	{
		const FBigWorksYard* const Yard = BigWorksYards.Find(Region.Id);
		if (!Yard)
		{
			continue;
		}
		if (!Yard->bStands)
		{
			Stamp = HashCombine(Stamp, HashCombine(GetTypeHash(Region.Id), GetTypeHash(-1 - WreckedIn.FindRef(Region.Id))));
		}
		else if (BigWorksInTown(Region.Id))
		{
			Stamp = HashCombine(Stamp, HashCombine(GetTypeHash(Region.Id), HashCombine(GetTypeHash(Yard->Middle), HashCombine(GetTypeHash(Yard->HalfWide), GetTypeHash(Yard->HalfDeep)))));
		}
	}
	return Stamp;
}

void ACampaignMapActor::SeatBigWorks(int32 RegionId, int32 PlannedFor)
{
	const FCampaignRegion& Region = Data.Regions[RegionId];
	const double Roofs = TownRadius(RegionId), Spread = TownSpread(RegionId);
	const FVector2D Middle = Region.Center;
	std::vector<TheaterBigWorks::FPlace> Places;
	auto Keep = [&Places](const FVector2D& At, double Radius, double Cost) { Places.push_back(TheaterBigWorks::FPlace{ At.X, At.Y, Radius, Cost }); };
	// Where the armies stand: this province's first two, and the first of each next door, which may stand just over the border.
	Keep(WorldToMap(ArmySpot(RegionId, 0)), 7.4, 300.0);
	Keep(WorldToMap(ArmySpot(RegionId, 1, 2)), 7.4, 110.0);
	{
		const FVector2D First = WorldToMap(ArmySpot(RegionId, 0));
		Places.push_back(TheaterBigWorks::BehindFlag(First.X, First.Y));
	}
	for (const int32 Next : Region.Neighbors)
	{
		if (Data.Regions.IsValidIndex(Next) && FVector2D::DistSquared(Data.Regions[Next].Center, Middle) < 90.0 * 90.0)
		{
			Keep(WorldToMap(ArmySpot(Next, 0)), 7.0, 110.0);
		}
	}
	// The airfield (ShowBuildings lays it to the south-west, ten units beyond the last roofs, now or in some later month).
	Keep(Middle + FVector2D(-10.0, 13.0).GetSafeNormal() * (Roofs + 10.0), 6.0, 60.0);
	// The quarter of the public buildings, the port's quay, the oil wells and the coins of what the place is worth.
	{
		const double Turned = FMath::DegreesToRadians(CivicTurn(RegionId)), Near = CivicNear(RegionId);
		for (const double East : { 1.0, 8.5, 16.0 })
		{
			for (const double South : { 0.0, 7.2 })
			{
				const FVector2D Plot(East, Near + South);
				Keep(Middle + FVector2D(Plot.X * FMath::Cos(Turned) - Plot.Y * FMath::Sin(Turned), Plot.X * FMath::Sin(Turned) + Plot.Y * FMath::Cos(Turned)), 3.4, 45.0);
			}
		}
	}
	if (const FVector2D* Quay = TownQuays.Find(RegionId))
	{
		Keep(*Quay, 4.0, 120.0);
	}
	if (Region.bOil)
	{
		Keep(Middle + FVector2D(-4.2 * Spread, -2.6 * Spread - 0.5), 2.2, 100.0);
	}
	if (Region.VictoryPoints > 0)
	{
		Keep(Middle + FVector2D(3.6, 1.4) * Spread, 1.2, 100.0);
	}
	// The rivers as they are drawn, and the railways out of the town.
	std::vector<TheaterBigWorks::FLine> Lines;
	const double Look = Roofs + 30.0;
	for (int32 RiverNo = 0; RiverNo < RiverPaths.Num(); ++RiverNo)
	{
		const TArray<FVector2D>& Drawn = RiverPaths[RiverNo];
		const double Half = RiverBroad.IsValidIndex(RiverNo) ? RiverBroad[RiverNo] : 0.425;
		for (int32 Bend = 0; Bend + 1 < Drawn.Num(); Bend += 2)
		{
			const FVector2D& From = Drawn[Bend];
			const FVector2D& To = Drawn[FMath::Min(Bend + 2, Drawn.Num() - 1)];
			if (FVector2D::DistSquared(From, Middle) < Look * Look)
			{
				Lines.push_back(TheaterBigWorks::FLine{ From.X, From.Y, To.X, To.Y, Half + 0.6, 90.0 });
			}
		}
	}
	for (const FLandRail& Rail : Land.Rails)
	{
		if (Rail.A == RegionId || Rail.B == RegionId)
		{
			Lines.push_back(TheaterBigWorks::FLine{ Middle.X, Middle.Y, Rail.At.X, Rail.At.Y, 0.6, 34.0 });
		}
	}
	const TheaterBigWorks::FSpot Spot = TheaterBigWorks::Choose(Middle.X, Middle.Y, Roofs, PlannedFor, Places, Lines, [this, RegionId](double X, double Y)
	{
		const int32 Here = Data.FindRegionAt(X, Y);
		return Here == INDEX_NONE || GroundAt(X, Y) <= 0.0f ? TheaterBigWorks::EGround::Sea : Here == RegionId ? TheaterBigWorks::EGround::Own : TheaterBigWorks::EGround::Other;
	});
	FBigWorksYard& Yard = BigWorksYards.FindOrAdd(RegionId);
	Yard.Middle = FVector2D(Spot.X, Spot.Y);
	Yard.PlannedFor = PlannedFor;
	Yard.Rows = Spot.Lay.Rows;
	Yard.Size = Spot.Lay.Size;
	Yard.HalfWide = TheaterBigWorks::HalfWide(TheaterBigWorks::Shown(PlannedFor), Spot.Lay);
	Yard.HalfDeep = TheaterBigWorks::HalfDeep(Spot.Lay);
	Yard.bStands = Spot.Cost < TheaterBigWorks::Hopeless;
}

bool ACampaignMapActor::TendBigWorks()
{
	const bool bWanted = BigWorksWanted();
	if (!Data.IsLoaded() || !TownMesh || (!bWanted && BigWorksShown <= 0) || (bWanted && !bLandLaid))
	{
		return false; // (off, and it was never on; or the rivers and railways are not laid yet, and a yard keeps off them)
	}
	THEATER_SPEED_SCOPE(TendBigWorks);
	bBigWorksStale = false;
	bool bMoved = false;
	if (!bWanted)
	{
		// (turned off: the yards are given up, and the towns have their sheds and their trees again)
		bMoved = BigWorksYards.Num() > 0;
		BigWorksYards.Reset();
	}
	else
	{
		int32 Seated = 0, NoGround = 0;
		const double Began = FPlatformTime::Seconds();
		for (const FCampaignRegion& Region : Data.Regions)
		{
			const int32 Halls = TheaterBigWorks::Shown(FactoriesAt(Region.Id));
			const FBigWorksYard* const Yard = BigWorksYards.Find(Region.Id);
			if (Halls > 0 && (!Yard || Yard->PlannedFor < Halls))
			{
				SeatBigWorks(Region.Id, TheaterBigWorks::Planned(Halls));
				NoGround += BigWorksYards[Region.Id].bStands ? 0 : 1;
				++Seated;
			}
		}
		if (Seated > 0)
		{
			bMoved = true;
			UE_LOG(LogTheater, Log, TEXT("Great works (tc.Map.BigWorks): %d yards seated in %.1f ms, %d towns with no ground for one"), Seated, (FPlatformTime::Seconds() - Began) * 1000.0, NoGround);
		}
	}
	if (BigWorksTownStamp() != TownsBuiltForWorks)
	{
		BuildTowns(); // (a yard among a town's roofs, or its sheds gone or come back)
		ShownNight = -1.0f;
		SetNight(NightNow, bLamplightNow);
	}
	if (bMoved)
	{
		ClearBigWorksTrees();
	}
	if (bMoved && MapWords.Num() > 0)
	{
		BuildWords(); // (the provinces' names lie clear of the yards)
	}
	StandBigWorks();
	BigWorksShown = bWanted ? 1 : 0;
	return bMoved;
}

void ACampaignMapActor::ClearBigWorksTrees()
{
	// The woods stand clear of the yards: the squares of country under one that came or went are planted again.
	if (TreeSquare <= 0.0 || TreeMeshes.Num() == 0 || TreeClearingsKept.Num() != Data.Regions.Num())
	{
		return; // (no woods yet: a whole planting asks for the yards itself)
	}
	TSet<FIntPoint> Squares;
	const double Side = TreeSquare / UnitScale;
	auto Touch = [&Squares, Side](const FVector2D& At)
	{
		for (const FVector2D& Corner : { FVector2D(-7.8, -7.8), FVector2D(7.8, -7.8), FVector2D(-7.8, 7.8), FVector2D(7.8, 7.8) })
		{
			Squares.Add(FIntPoint(FMath::FloorToInt32((At.X + Corner.X) / Side), FMath::FloorToInt32((At.Y + Corner.Y) / Side)));
		}
	};
	for (const FCampaignRegion& Region : Data.Regions)
	{
		TArray<FVector2D> Now;
		BigWorksSpots(Region.Id, 7.0, Now);
		TArray<FVector2D>& Clearings = TreeClearingsKept[Region.Id];
		const int32 Before = BigWorksCleared.FindRef(Region.Id);
		TArray<FVector2D> Old;
		if (Before > 0 && Clearings.Num() >= Before)
		{
			Old.Append(Clearings.GetData() + Clearings.Num() - Before, Before); // (a yard's clearings are the last of its province's)
		}
		if (Old == Now)
		{
			continue;
		}
		Clearings.SetNum(Clearings.Num() - Old.Num());
		Clearings.Append(Now);
		BigWorksCleared.Add(Region.Id, Now.Num());
		for (const FVector2D& Each : Old)
		{
			Touch(Each);
		}
		for (const FVector2D& Each : Now)
		{
			Touch(Each);
		}
	}
	if (Squares.Num() == 0)
	{
		return;
	}
	if (TheaterSpeed::TreesSpread() > 0.0 && TreeSquareOf.Num() > 0)
	{
		for (int32 K = 0; K < TreeSquareOf.Num(); ++K)
		{
			if (Squares.Contains(TreeSquareOf[K]))
			{
				TreesDue.AddUnique(K); // (a few a frame, those in sight first: PlantTreesDue)
			}
		}
	}
	else
	{
		BuildTrees(&Squares);
	}
}

void ACampaignMapActor::StandBigWorks()
{
	if (!BigWorksMesh)
	{
		return;
	}
	const float Light = FMath::Clamp(CVarBigWorksLight.GetValueOnGameThread(), 0.5f, 1.5f);
	// Stood again only when a count, a wreck or a yard changed.
	uint32 Stamp = GetTypeHash(Light);
	const bool bWanted = BigWorksWanted();
	TArray<FIntVector> Standing; // region, halls, wrecks
	if (bWanted)
	{
		for (const FCampaignRegion& Region : Data.Regions)
		{
			const FBigWorksYard* const Yard = BigWorksYards.Find(Region.Id);
			const int32 Halls = Yard && Yard->bStands ? TheaterBigWorks::Shown(FactoriesAt(Region.Id)) : 0;
			if (Halls > 0)
			{
				// (with more factories than halls, the wrecks shown are the same share of them, and never all of them while one still works)
				const int32 All = FMath::Max(FactoriesAt(Region.Id), 1), Lost = FMath::Clamp(WreckedIn.FindRef(Region.Id), 0, All);
				const int32 Wrecks = Lost >= All ? Halls : Lost <= 0 ? 0 : FMath::Clamp(FMath::RoundToInt32(static_cast<double>(Lost) * Halls / All), 1, Halls - 1);
				Standing.Add(FIntVector(Region.Id, Halls, Wrecks));
				Stamp = HashCombine(Stamp, HashCombine(GetTypeHash(Standing.Last()), GetTypeHash(Yard->Middle)));
			}
		}
	}
	if (Stamp == BigWorksStood && BigWorksShown == (bWanted ? 1 : 0))
	{
		return;
	}
	BigWorksStood = Stamp;
	BigWorksStacks.Reset();
	BigWorksMesh->ClearAllMeshSections();

	FMiniatureMesh Model;
	Model.bTrim = TownMaterial != nullptr; // (release 2, tc.Map.TrueTowns)
	using EStrip = TheaterMapTowns::EStrip;
	int32 HallsStood = 0, WrecksStood = 0;
	for (const FIntVector& Town : Standing)
	{
		const FBigWorksYard& Yard = BigWorksYards[Town.X];
		const TheaterBigWorks::FLay Lay{ TheaterBigWorks::RowsNow(Town.Y, Yard.PlannedFor, TheaterBigWorks::FLay{ Yard.Rows, Yard.Size }), Yard.Size };
		const double OnMap = TheaterBigWorks::Unit * Yard.Size, Pitch = TheaterBigWorks::Pitch(Town.Y);
		FWorksBuilder Set{ Model, OnMap * UnitScale, Light };
		// (the number after a colour: what the soot leaves of it with tc.Map.TrueTowns; the colour as it is without)
		const FColor Bricks[3] = { Set.Paint(TEXT("A0563F"), 0.85f), Set.Paint(TEXT("8F4D3A"), 0.85f), Set.Paint(TEXT("A86249"), 0.8f) };
		const FColor Roof = Set.Paint(TEXT("6B5D52"), 0.8f), Glass = Set.Paint(TEXT("8AA0A4"), 0.6f), StackBrick = Set.Paint(TEXT("A8644C"), 0.85f), StackSoot = Set.Paint(TEXT("A8644C"), 0.4f), Band = Set.Paint(TEXT("CFC4B0"), 0.6f);
		const FColor Ground = Set.Paint(TEXT("6A5D50"), 0.75f), Glow = Set.Paint(TEXT("FFB452")), Char = Set.Paint(TEXT("2B2725")), Rubble = Set.Paint(TEXT("8F887C"), 0.7f);
		const double Deep = TheaterBigWorks::HallDeep, Wide = TheaterBigWorks::HallWide, High = TheaterBigWorks::HallHigh;
		for (int32 Hall = 0; Hall < Town.Y; ++Hall)
		{
			const TheaterBigWorks::FHall Stands = TheaterBigWorks::HallAt(Hall, Town.Y, Lay);
			const FVector2D At = Yard.Middle + FVector2D(Stands.East, -Stands.North) * OnMap;
			// Its floor is level: as high as the highest ground under it, on a footing that goes down to the lowest.
			double Floor = -1.0e9, Sunk = 1.0e9;
			for (const double Up : { -0.5, 0.0, 0.5 })
			{
				for (const double Over : { -0.5, 0.5 })
				{
					const double Z = SurfacePoint(At.X + Over * Pitch * OnMap, At.Y + Up * TheaterBigWorks::YardDeep * OnMap, 0.0).Z;
					Floor = FMath::Max(Floor, Z);
					Sunk = FMath::Min(Sunk, Z);
				}
			}
			FVector Base = SurfacePoint(At.X, At.Y, 0.0);
			Floor = FMath::Max(Floor, Base.Z);
			Base.Z = FMath::Min(Sunk, Base.Z);
			const double Footing = (Floor - Base.Z) / Set.Size + 0.05;
			Set.Block(Base + FVector(-0.5 * TheaterBigWorks::YardDeep, -0.5 * Pitch, -0.05) * Set.Size, TheaterBigWorks::YardDeep, Pitch, Footing + 0.05, Ground, true, EStrip::Stone, EStrip::Paving);
			// (from here on: a point of this hall's own ground, so far north, east and up of its middle)
			const FVector Level = FVector(Base.X, Base.Y, Base.Z + Footing * Set.Size);
			auto On = [&Level, &Set](double North, double East, double Up) { return Level + FVector(North, East, Up) * Set.Size; };
			const FColor& Brick = Bricks[Hall % 3];
			const FVector StackAt = On(TheaterBigWorks::StackNorth, 0.0, 0.0);
			const double South = -0.5 * Deep - 0.15, West = -0.5 * Wide;
			++HallsStood;
			if (Hall < Town.Z)
			{
				// A WRECK: the shell of its walls, broken along the top and black inside, rubble on the floor, and a stump of its stack.
				++WrecksStood;
				FRandomStream Broken(Town.X * 61 + Hall * 17 + 3);
				Set.Quad(On(South, West, 0.03), On(South + Deep, West, 0.03), On(South + Deep, -West, 0.03), On(South, -West, 0.03), FVector::UpVector, Char);
				for (int32 Side = 0; Side < 2; ++Side)
				{
					for (int32 K = 0; K < 4; ++K)
					{
						const double Left = High * Broken.FRandRange(0.25f, 1.05f);
						Set.Block(On(South + K * Deep / 4.0, Side ? -West - 0.09 : West, 0.0), Deep / 4.0, 0.09, Left, K % 2 ? Char : Brick, true, EStrip::Works, EStrip::Stone, FMath::Clamp(1.0 - Left / High, 0.0, 0.9));
					}
				}
				Set.Block(On(South, West, 0.0), 0.09, 0.34, High * Broken.FRandRange(0.5f, 1.0f), Brick);
				Set.Block(On(South, -West - 0.3, 0.0), 0.09, 0.3, High * Broken.FRandRange(0.3f, 0.8f), Char);
				Set.Block(On(South + Deep - 0.09, West, 0.0), 0.09, Wide, High * 0.7, Char, true, EStrip::Works, EStrip::Stone, 0.3);
				for (int32 K = 0; K < 7; ++K)
				{
					const double Wider = Broken.FRandRange(0.14f, 0.4f);
					Set.Block(On(South + 0.15 + Broken.FRand() * (Deep - 0.6), West + 0.12 + Broken.FRand() * (Wide - 0.6), 0.0), Wider, Wider * 0.8, 0.08 + Broken.FRand() * 0.14, K % 3 ? Rubble : Char);
				}
				Set.Round(StackAt, TheaterBigWorks::StackFoot, 0.21, 0.9 + 0.5 * Broken.FRand(), Bricks[1], Bricks[1], 8, false);
				Set.Quad(StackAt + FVector(-0.21, -0.21, 0.85) * Set.Size, StackAt + FVector(0.21, -0.21, 0.85) * Set.Size, StackAt + FVector(0.21, 0.21, 0.85) * Set.Size, StackAt + FVector(-0.21, 0.21, 0.85) * Set.Size, FVector::UpVector, Char);
				continue;
			}
			// THE HALL: four walls, a saw-tooth roof with its glass toward the player, and the glow of its hearth at the gate.
			Set.Block(On(South, West, 0.0), Deep, Wide, High, Brick, false, EStrip::Works);
			const int32 Teeth = 5;
			const double Tooth = Deep / Teeth, Rise = 0.3;
			for (int32 K = 0; K < Teeth; ++K)
			{
				const double From = South + K * Tooth, To = From + Tooth;
				Set.Quad(On(From, West, High), On(From, -West, High), On(From, -West, High + Rise), On(From, West, High + Rise), -FVector::ForwardVector, Glass);
				Set.Quad(On(From, West, High + Rise), On(From, -West, High + Rise), On(To, -West, High), On(To, West, High), FVector(Rise, 0.0, Tooth), Roof, EStrip::Slates);
				for (const double Edge : { West, -West })
				{
					Set.Quad(On(From, Edge, High), On(From, Edge, High + Rise), On(To, Edge, High), On(To, Edge, High), FVector(0.0, Edge, 0.0), Brick);
				}
			}
			Set.Quad(On(South - 0.02, -0.25, 0.0), On(South - 0.02, 0.25, 0.0), On(South - 0.02, 0.25, 0.42), On(South - 0.02, -0.25, 0.42), -FVector::ForwardVector, Glow);
			// THE STACK: brick, a pale band near its top and a black mouth.
			const double Tall = TheaterBigWorks::StackTall * (1.0 + 0.03 * ((Town.X + Hall * 2) % 3 - 1)), Ring = 0.8 * Tall;
			Set.Round(StackAt, TheaterBigWorks::StackFoot, TheaterBigWorks::StackTop, Tall, StackBrick, StackSoot, 8, false);
			Set.Round(StackAt + FVector(0.0, 0.0, Ring * Set.Size), 0.19, 0.18, 0.24, Band, Band, 8, false);
			Set.Round(StackAt + FVector(0.0, 0.0, Tall * Set.Size), 0.175, 0.175, 0.13, Char, Char, 8, true);
			FBigWorksStack& Stack = BigWorksStacks.AddDefaulted_GetRef();
			Stack.Top = StackAt + FVector(0.0, 0.0, (Tall + 0.13) * Set.Size);
			Stack.Gate = On(South - 0.1, 0.0, 0.25);
			Stack.Region = Town.X;
			Stack.Size = Set.Size;
		}
	}
	// (the stacks of one town stand together in the list: each is told how many there are and which it is, for the one plume of a town seen from far off)
	for (int32 First = 0; First < BigWorksStacks.Num();)
	{
		int32 Last = First;
		while (Last + 1 < BigWorksStacks.Num() && BigWorksStacks[Last + 1].Region == BigWorksStacks[First].Region)
		{
			++Last;
		}
		for (int32 K = First; K <= Last; ++K)
		{
			BigWorksStacks[K].Of = Last - First + 1;
			BigWorksStacks[K].bMiddle = K == (First + Last) / 2;
		}
		First = Last + 1;
	}
	if (Model.Vertices.Num() > 0)
	{
		BigWorksMesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, Model.Trim, Model.Colors, TArray<FProcMeshTangent>(), false); // (Trim: empty with tc.Map.TrueTowns off)
		BigWorksMesh->SetMaterial(0, Model.bTrim ? TownMaterial : SceneryMaterial);
	}
	SeamLaidAgain(BigWorksMesh); // (seam-2: its twin over the chart's seam is laid again)
	UE_LOG(LogTheater, Log, TEXT("Great works (tc.Map.BigWorks): %s, %d halls beside %d towns, %d of them wrecks, in %d points"), bWanted ? TEXT("on") : TEXT("off"), HallsStood, Standing.Num(), WrecksStood, Model.Vertices.Num());
}
// ---- (end release 2)
