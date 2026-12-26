#pragma once

#include "CoreMinimal.h"

/**
 * (Speed, 26 December 2026: tc.Speed.PaintPatches, 0 as it comes.) ONLY THE PROVINCES THAT CHANGED ARE PAINTED.
 *
 * When ground changes hands the table's paint is made again for one box round every province that changed: its frontiers
 * are measured, it is painted, and three pictures of it are sent to the chip, on the map's own sheet and on every sheet of
 * the world that the box touches. A village in Poland and one in China that fall in the same month make a box over the
 * whole of Eurasia. In the Mac's logs of 24 December that is 77 ms of the game's own thread at the middle of the months on
 * the map of the whole world, and 175 at worst. The season did the same with every occupied province whose stripes the
 * snow had reached: 43 ms at the middle and 62 at worst, for all three pictures where the snow changes one.
 *
 * With the switch at 1 each province is a patch of its own, and patches are joined only where that costs no more than
 * leaving them apart (Join). Nothing else on the table is touched, because nothing else can have changed: a point's paint
 * hangs on its own province, on a siege of it, and on frontiers no further off than the band along them reaches
 * (FCampaignGround::BandReach). The same paint either way, to the byte (Tools/paint_patches). A war that opens, where all
 * the land changes hands, is painted in one box as before (MostProvinces).
 *
 * Read each time, so it can be turned within a launch: the ground that changed is kept both ways (FGround), also for a
 * sheet that is painted later.
 */
namespace PaintPatches
{
	/** Up to so many provinces are patches of their own. More than that is one box round them all, as before. */
	constexpr int32 MostProvinces = 512;

	/** What a box costs by itself, in points painted: its three pictures, each with its smaller copies, are sent to the chip on their own. */
	constexpr int64 BoxCosts = 2048;

	/** Ground that is to be painted again: the box round all of it, and the bounds of each of its provinces while they are not too many. */
	struct FGround
	{
		FBox2D Round = FBox2D(ForceInit);
		TArray<FBox2D> Each;
		bool bTooMany = false;

		bool IsAny() const { return Round.bIsValid; }
		/** Whether it can be painted province by province. */
		bool CanPart() const { return Each.Num() > 0 && !bTooMany; }

		void Add(const FBox2D& Bounds)
		{
			if (!Bounds.bIsValid)
			{
				return;
			}
			Round += Bounds;
			if (bTooMany)
			{
				return;
			}
			for (const FBox2D& Known : Each)
			{
				if (Known.Min.X == Bounds.Min.X && Known.Min.Y == Bounds.Min.Y && Known.Max.X == Bounds.Max.X && Known.Max.Y == Bounds.Max.Y)
				{
					return; // (a province that changed again before a sheet on the shelf was painted)
				}
			}
			if (Each.Num() >= MostProvinces)
			{
				bTooMany = true;
				Each.Reset();
				return;
			}
			Each.Add(Bounds);
		}

		void Add(const FGround& Other)
		{
			if (Other.bTooMany)
			{
				Round += Other.Round;
				bTooMany = true;
				Each.Reset();
				return;
			}
			for (const FBox2D& Bounds : Other.Each)
			{
				Add(Bounds);
			}
		}
	};

	/**
	 * How far round a province its paint can change on a sheet whose points lie Cell apart: the margin asked for, and never less
	 * than the strip of shallows that takes the colour of the land beside it (FCampaignGround::ShoreRegion, three points out).
	 */
	inline double Reach(double Margin, double Cell)
	{
		return FMath::Max(Margin, 4.0 * Cell);
	}

	/** A box's points, its edges counted in (the painter's boxes run from Min to Max, both painted). */
	inline int64 Points(const FIntRect& Box)
	{
		return static_cast<int64>(Box.Max.X - Box.Min.X + 1) * (Box.Max.Y - Box.Min.Y + 1);
	}

	/** Makes one box of any two that cost no less apart: where the box round both has no more points than the two together and what a box costs by itself. */
	inline void Join(TArray<FIntRect>& Boxes, int64 Costs)
	{
		for (bool bJoined = true; bJoined;)
		{
			bJoined = false;
			for (int32 A = 0; A < Boxes.Num(); ++A)
			{
				for (int32 B = Boxes.Num() - 1; B > A; --B)
				{
					const FIntRect Both(FMath::Min(Boxes[A].Min.X, Boxes[B].Min.X), FMath::Min(Boxes[A].Min.Y, Boxes[B].Min.Y), FMath::Max(Boxes[A].Max.X, Boxes[B].Max.X), FMath::Max(Boxes[A].Max.Y, Boxes[B].Max.Y));
					if (Points(Both) <= Points(Boxes[A]) + Points(Boxes[B]) + Costs)
					{
						Boxes[A] = Both;
						Boxes.RemoveAtSwap(B);
						bJoined = true;
					}
				}
			}
		}
	}

	/**
	 * The boxes of one sheet's grid (NX by NY points, Cell apart, from its corner) that these provinces are painted in: each
	 * with Margin round it, cut to the sheet, and in whichever turn of the world the sheet keeps it (WorldWidth 0: no turns).
	 * None where they do not touch the sheet.
	 */
	inline TArray<FIntRect> OnSheet(const TArray<FBox2D>& Each, double OriginX, double OriginY, double Cell, int32 NX, int32 NY, double Margin, double WorldWidth)
	{
		TArray<FIntRect> Boxes;
		if (NX <= 0 || NY <= 0 || Cell <= 0.0)
		{
			return Boxes;
		}
		const int32 Turns = WorldWidth > 0.0 ? 1 : 0;
		for (const FBox2D& Bounds : Each)
		{
			for (int32 Turn = -Turns; Turn <= Turns; ++Turn)
			{
				const double Shift = Turn * WorldWidth;
				const int32 I0 = FMath::FloorToInt32((Bounds.Min.X + Shift - Margin - OriginX) / Cell), I1 = FMath::CeilToInt32((Bounds.Max.X + Shift + Margin - OriginX) / Cell);
				const int32 J0 = FMath::FloorToInt32((Bounds.Min.Y - Margin - OriginY) / Cell), J1 = FMath::CeilToInt32((Bounds.Max.Y + Margin - OriginY) / Cell);
				if (I1 < 0 || J1 < 0 || I0 > NX - 1 || J0 > NY - 1)
				{
					continue;
				}
				Boxes.Add(FIntRect(FMath::Max(I0, 0), FMath::Max(J0, 0), FMath::Min(I1, NX - 1), FMath::Min(J1, NY - 1)));
			}
		}
		Join(Boxes, BoxCosts);
		return Boxes;
	}
}
