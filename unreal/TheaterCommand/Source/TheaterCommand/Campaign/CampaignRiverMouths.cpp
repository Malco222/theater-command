// (Release 2, tc.Map.RiverMouths.) Where the campaign map's rivers end: carried on to the shore, or to the river they run
// into, where the rules' last point lies short of it. The sums are Campaign/MapRiverMouths.h's; the cloud test Tools/river_mouths
// builds this file as it is and runs it over both maps.
#include "Campaign/CampaignMapActor.h"
#include "Campaign/MapRiverMouths.h"
#include "Campaign/TheaterSpeed.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarRiverMouths(
		TEXT("tc.Map.RiverMouths"), 1,
		TEXT("1: a river on the campaign map that stops short of the sea, or of the river it runs into, is carried on to it, and the Uruguay runs in its own estuary; 0: as the rules' points have them, as before 25 December 2026. Read when the land is laid: at the command line, -TheaterSet=tc.Map.RiverMouths=0."));

	FBox2D BoxOf(const TArray<FVector2D>& Ring)
	{
		FBox2D Box(ForceInit);
		for (const FVector2D& Point : Ring)
		{
			Box += Point;
		}
		return Box;
	}
}

bool ACampaignMapActor::RiverMouthsWanted()
{
	return CVarRiverMouths.GetValueOnGameThread() != 0;
}

void ACampaignMapActor::BoxLands() const
{
	if (LandBoxes.Num() != Data.Land.Num())
	{
		LandBoxes.Reset(Data.Land.Num());
		for (const TArray<FVector2D>& Ring : Data.Land)
		{
			LandBoxes.Add(BoxOf(Ring));
		}
	}
}

bool ACampaignMapActor::ChartSeaAt(const FVector2D& At) const
{
	if (Data.FindRegionAt(At.X, At.Y) != INDEX_NONE)
	{
		return false;
	}
	if (Data.IsCharted(At.X, At.Y))
	{
		// (a thousand lands: each is asked only where its box holds the place)
		BoxLands();
		for (int32 Ring = 0; Ring < Data.Land.Num(); ++Ring)
		{
			if (LandBoxes[Ring].IsInside(At) && FCampaignMapData::PointInRing(Data.Land[Ring], At.X, At.Y))
			{
				return false; // (land no province claims, or a lake cut out of it: the lakes have their own rule)
			}
		}
		return true;
	}
	return WorldTerrain.HasElevation() && WorldTerrain.MetresAt(WrapX(At.X), At.Y) <= 0.0f;
}

void ACampaignMapActor::CarryRiversOn()
{
	THEATER_SPEED_SCOPE(CarryRiversOn);
	LandBoxes.Reset(); // (another map, it may be)
	RiverSinks.Init(false, Land.Rivers.Num());
	if (!RiverMouthsWanted())
	{
		return;
	}
	namespace Mouths = TheaterRiverMouths;
	// (every course as it was given: one river is carried on to another as the rules have it)
	std::vector<std::vector<Mouths::FSpot>> Courses(static_cast<size_t>(Land.Rivers.Num()));
	for (int32 Index = 0; Index < Land.Rivers.Num(); ++Index)
	{
		for (const FVector2D& Point : Land.Rivers[Index].Course)
		{
			Courses[static_cast<size_t>(Index)].push_back({ Point.X, Point.Y });
		}
	}
	// (a river's new leg keeps off the towns' middles)
	std::vector<Mouths::FSpot> TownMiddles;
	for (const FCampaignRegion& Region : Data.Regions)
	{
		TownMiddles.push_back({ Region.Center.X, Region.Center.Y });
	}
	TArray<FBox2D> LakeBoxes;
	for (const FCampaignLake& Lake : Data.Lakes)
	{
		LakeBoxes.Add(BoxOf(Lake.Outline));
	}
	FString ToShore, ToRiver, Sunk;
	for (int32 Index = 0; Index < Land.Rivers.Num(); ++Index)
	{
		FLandRiver& River = Land.Rivers[Index];
		std::vector<Mouths::FSpot>& Course = Courses[static_cast<size_t>(Index)];
		if (Course.size() < 2)
		{
			continue;
		}
		const bool bBeyond = Data.bWorld && (River.Course[0].X < 0.0 || River.Course[0].Y < 0.0 || River.Course[0].X > Data.Width || River.Course[0].Y > Data.Height);
		bool bChanged = bBeyond && River.Name == TEXT("Uruguay") && Mouths::IntoWater(Course, Mouths::UruguayWater());
		// (Europe's own ground is fine enough to be asked; beyond it the chart is, as a fine sheet of ground shows it)
		auto IsWet = [&](double X, double Y)
		{
			if (!bBeyond)
			{
				return GroundAt(X, Y) <= 0.0f;
			}
			for (int32 Lake = 0; Lake < Data.Lakes.Num(); ++Lake)
			{
				if (LakeBoxes[Lake].IsInside(FVector2D(X, Y)) && FCampaignMapData::PointInRing(Data.Lakes[Lake].Outline, X, Y))
				{
					return true;
				}
			}
			return ChartSeaAt(FVector2D(X, Y));
		};
		const Mouths::FSpot End = Course.back();
		if (!IsWet(End.X, End.Y))
		{
			// The river it runs into: the one the rules name, or else the nearest.
			Mouths::FSpot OnRiver, AtShore;
			double RiverOff = 1.0e9;
			bool bNamed = false;
			int32 Joined = INDEX_NONE;
			for (int32 Other = 0; Other < Land.Rivers.Num(); ++Other)
			{
				const bool bThis = !River.Into.IsEmpty() && Land.Rivers[Other].Name == River.Into;
				if (Other != Index && Courses[static_cast<size_t>(Other)].size() > 1 && (River.Into.IsEmpty() || bThis))
				{
					Mouths::FSpot On;
					const double Off = Mouths::Nearest(Courses[static_cast<size_t>(Other)], End, On);
					bNamed |= bThis;
					if (Off < RiverOff)
					{
						RiverOff = Off;
						OnRiver = On;
						Joined = Other;
					}
				}
			}
			if (Joined != INDEX_NONE && RiverOff > 1.0)
			{
				RiverOff = Mouths::OntoRiver(Courses[static_cast<size_t>(Joined)], End, TownMiddles, OnRiver);
			}
			const double ShoreOff = RiverOff > 1.0 ? Mouths::ToWater(Course, Mouths::ShoreReach, TownMiddles, IsWet, AtShore) : 1.0e9;
			if (ShoreOff < RiverOff && ShoreOff < 1.0e9)
			{
				// (and on into the water, so that it opens into it)
				Mouths::CarryOn(Course, AtShore, Index);
				Course.push_back({ AtShore.X + (AtShore.X - End.X) / ShoreOff * 2.0, AtShore.Y + (AtShore.Y - End.Y) / ShoreOff * 2.0 });
				bChanged = true;
				ToShore += (ToShore.IsEmpty() ? TEXT("") : TEXT(", ")) + River.Name;
			}
			else if (RiverOff > 1.0 && RiverOff <= (bNamed ? Mouths::NamedReach : Mouths::RiverReach))
			{
				Mouths::CarryOn(Course, OnRiver, Index);
				bChanged = true;
				ToRiver += (ToRiver.IsEmpty() ? TEXT("") : TEXT(", ")) + River.Name;
			}
			else if (RiverOff > 1.0)
			{
				RiverSinks[Index] = true; // (into a swamp, a desert or a lake the chart doesn't draw)
				Sunk += (Sunk.IsEmpty() ? TEXT("") : TEXT(", ")) + River.Name;
			}
		}
		if (bChanged)
		{
			River.Course.Reset();
			for (const Mouths::FSpot& Point : Course)
			{
				River.Course.Add(FVector2D(Point.X, Point.Y));
			}
		}
	}
	UE_LOG(LogTheater, Display, TEXT("River mouths (tc.Map.RiverMouths): carried on to the shore: %s; to the river they run into: %s; sinking into the ground: %s"),
		ToShore.IsEmpty() ? TEXT("none") : *ToShore, ToRiver.IsEmpty() ? TEXT("none") : *ToRiver, Sunk.IsEmpty() ? TEXT("none") : *Sunk);
}
