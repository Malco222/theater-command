// (Release 2, tc.Map.TrueQuays.) Where a port's quay lies on the campaign map and which way it faces: along its shore, with
// its two ships afloat. The sums are Campaign/MapQuays.h's; the cloud test Tools/true_quays builds this file as it is and
// runs it over every port of both maps.
#include "Campaign/CampaignMapActor.h"
#include "Campaign/MapQuays.h"
#include "Campaign/TheaterSpeed.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTrueQuays(
		TEXT("tc.Map.TrueQuays"), 1,
		TEXT("1: a port's quay on the campaign map lies along its shore and faces the open water, with its ships afloat; 0: square to the shortest way from the town, as before 25 December 2026. Read when the towns are built: at the command line, -TheaterSet=tc.Map.TrueQuays=0."));
}

bool ACampaignMapActor::TrueQuaysWanted()
{
	return CVarTrueQuays.GetValueOnGameThread() != 0;
}

bool ACampaignMapActor::SeatQuay(int32 RegionId, double Reach, double Size, bool bWas, FVector2D& Quay, double& Bearing, int32& Ships)
{
	THEATER_SPEED_SCOPE(SeatQuay);
	Ships = 3;
	if (!Data.Regions.IsValidIndex(RegionId))
	{
		return bWas;
	}
	const FVector2D Middle = Data.Regions[RegionId].Center;
	// (The towns are built again for many reasons, and a shore does not move: each port is looked at once for each size
	// its town takes.)
	FSeatedQuay& Kept = SeatedQuays.FindOrAdd(RegionId);
	if (Kept.Town != Middle || Kept.Reach != Reach || Kept.Size != Size || Kept.bOld != bWas || (bWas && (Kept.Old != Quay || Kept.OldBearing != Bearing)))
	{
		Kept.Town = Middle;
		Kept.Reach = Reach;
		Kept.Size = Size;
		Kept.bOld = bWas;
		Kept.Old = Quay;
		Kept.OldBearing = Bearing;
		// The water as the eye sees it from near: Europe's table is as fine as it is drawn. Beyond it the towns are built on
		// the world's coarse sheet, whose shore is off by some units, and the chart says where a fine sheet's will be.
		const bool bBeyond = Data.bWorld && (Middle.X < 0.0 || Middle.Y < 0.0 || Middle.X > Data.Width || Middle.Y > Data.Height);
		TheaterMapQuays::FNearCoast Coast(Middle.X, Middle.Y, Reach + 8.0);
		const bool bCharted = bBeyond && Data.IsCharted(Middle.X, Middle.Y);
		if (bCharted)
		{
			BoxLands();
			const FVector2D Low = Middle - FVector2D(Reach + 8.0, Reach + 8.0), High = Middle + FVector2D(Reach + 8.0, Reach + 8.0);
			for (int32 Ring = 0; Ring < LandBoxes.Num() && Ring < Data.Land.Num(); ++Ring)
			{
				const FBox2D& Box = LandBoxes[Ring];
				if (Box.Max.X >= Low.X && Box.Min.X <= High.X && Box.Max.Y >= Low.Y && Box.Min.Y <= High.Y)
				{
					Coast.Add(Data.Land[Ring], Data.Land[Ring].Num());
				}
			}
		}
		auto IsWet = [this, bBeyond, bCharted, &Coast](double X, double Y)
		{
			if (!bBeyond)
			{
				return GroundAt(X, Y) <= 0.0f;
			}
			if (bCharted && Data.IsCharted(X, Y)) // (ChartSeaAt's own answer, by the sides round the town alone)
			{
				return !Coast.Holds(X, Y) && Data.FindRegionAt(X, Y) == INDEX_NONE;
			}
			return ChartSeaAt(FVector2D(X, Y));
		};
		TheaterMapQuays::FQuay Was, Now;
		Was.X = Quay.X;
		Was.Y = Quay.Y;
		Was.Bearing = Bearing;
		Kept.bHas = TheaterMapQuays::Seat(Middle.X, Middle.Y, Reach, Size, bWas, Was, IsWet, Now);
		Kept.Now = FVector2D(Now.X, Now.Y);
		Kept.NowBearing = Now.Bearing;
		Kept.Ships = (Now.bFloats[0] ? 1 : 0) + (Now.bFloats[1] ? 2 : 0);
	}
	if (!Kept.bHas)
	{
		return bWas; // (no shore the chart knows of: as it was)
	}
	Quay = Kept.Now;
	Bearing = Kept.NowBearing;
	Ships = Kept.Ships;
	return true;
}
