// The proof for tc.Speed.RiversNear (Campaign/CampaignGround.cpp, 25 December 2026): the game's own painter of the
// ground, built against hand-written stand-ins for Unreal, paints Europe's own sheet, the world's coarse sheet and
// every fine sheet the map rules beyond Europe, and writes out every picture and list the painter leaves behind.
// run.sh builds this twice, once against the painter as it stood before the switch and once against the painter as
// it stands, and holds the two streams against each other byte for byte.
//
//   rivers_proof <TheaterCommand folder> <RiversNear: 0 or 1> <europe|coarse|fine> [part of] [-TheaterWorld] [-TheaterFar]
//
// What goes to standard output is the bytes themselves; a line for each sheet goes to standard error, with how
// long the painting took. Built with -DPROOF_HAS_SWITCH where Build takes the switch.
#include "CoreMinimal.h"

// (the painter keeps a few of its lists to itself: the proof reads those too. Only this file sees the class opened.)
#define private public
#include "Campaign/CampaignGround.h"
#undef private
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
	unsigned long long Sum = 1469598103934665603ULL; // (FNV-1a over everything written, for the line that is printed)
	long long Written = 0;

	void Put(const void* Bytes, size_t Count)
	{
		const unsigned char* At = static_cast<const unsigned char*>(Bytes);
		for (size_t K = 0; K < Count; ++K)
		{
			Sum = (Sum ^ At[K]) * 1099511628211ULL;
		}
		fwrite(Bytes, 1, Count, stdout);
		Written += static_cast<long long>(Count);
	}

	template <class T> void PutList(const TArray<T>& List)
	{
		const int Count = List.Num();
		Put(&Count, sizeof(Count));
		if (Count > 0)
		{
			Put(List.GetData(), sizeof(T) * static_cast<size_t>(Count));
		}
	}

	double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	/** Paints one sheet as the map's actor does, and writes out everything the painter keeps. */
	void Paint(const char* Name, const FCampaignMapData& Data, const FCampaignTerrain& Shape, FCampaignGround& Ground, int RiversNear)
	{
		const double Began = Now();
#ifdef PROOF_HAS_SWITCH
		Ground.Build(Data, Shape, 1.0f, RiversNear);
#else
		(void)RiversNear;
		Ground.Build(Data, Shape, 1.0f);
#endif
		const double Took = Now() - Began;
		const unsigned long long Before = Sum;
		Sum = 1469598103934665603ULL;
		const int Numbers[] = { Ground.NX, Ground.NY, Ground.WetScale, Ground.WetNX, Ground.WetNY, Ground.WaterNX, Ground.WaterNY };
		Put(Numbers, sizeof(Numbers));
		Put(&Ground.WetReach, sizeof(Ground.WetReach));
		Put(&Ground.WaterStep, sizeof(Ground.WaterStep));
		Put(&Ground.PlainsLightness, sizeof(Ground.PlainsLightness));
		PutList(Ground.Ground);
		PutList(Ground.Tint);
		PutList(Ground.Relief);
		PutList(Ground.Masks);
		PutList(Ground.Cover);
		PutList(Ground.Lie);
		PutList(Ground.Wet);
		PutList(Ground.WetInk);
		PutList(Ground.Water);
		PutList(Ground.Surf);
		PutList(Ground.Occupied);
		PutList(Ground.GroundR);
		PutList(Ground.GroundG);
		PutList(Ground.GroundB);
		PutList(Ground.ShoreRegion);
		PutList(Ground.RegionSnow);
		int Inked = 0;
		for (const FColor& Ink : Ground.WetInk)
		{
			Inked += Ink.A != 0 || Ink.R != 0 || Ink.G != 0 || Ink.B != 0 ? 1 : 0;
		}
		fprintf(stderr, "%-12s %4d x %4d points, %7d of them inked with water, painted in %6.2f s, sum %016llx\n", Name, Ground.NX, Ground.NY, Inked, Took, Sum);
		Sum ^= Before * 1099511628211ULL;
	}
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		fprintf(stderr, "rivers_proof <TheaterCommand folder> <0|1> <europe|coarse|fine> [part of] [-TheaterWorld] [-TheaterFar]\n");
		return 2;
	}
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	const int RiversNear = atoi(argv[2]);
	const std::string Which = argv[3];
	int Part = 0, Of = 1;
	for (int K = 4; K < argc; ++K)
	{
		if (argv[K][0] == '-')
		{
			GCommandLine += std::string(argv[K]) + " ";
		}
		else
		{
			sscanf(argv[K], "%d/%d", &Part, &Of);
		}
	}
	static FCampaignMapData Data;
	FString Error;
	if (!Data.Load(Error))
	{
		fprintf(stderr, "The map did not load: %s\n", *Error);
		return 1;
	}
	fprintf(stderr, "The map: %.2f x %.2f, the world %.2f x %.2f from %.2f, %d ruled rivers of the wider chart\n", Data.Width, Data.Height, Data.WorldWidth, Data.WorldHeight, Data.WorldMinX, Data.RuledRivers.Num());
	if (Which == "europe")
	{
		// (ACampaignMapActor::BuildMap: Terrain.Build, then PaintGround)
		static FCampaignTerrain Shape;
		static FCampaignGround Ground;
		Shape.Build(Data);
		Paint("Europe", Data, Shape, Ground, RiversNear);
	}
	else
	{
		// (ACampaignMapActor::BuildWorld: the coarse sheet of the whole world, which is handed no switch)
		static FCampaignTerrain WorldShape;
		static FCampaignGround WorldGround;
		WorldShape.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true);
		if (Which == "coarse")
		{
			Paint("the world", Data, WorldShape, WorldGround, RiversNear);
		}
		else
		{
			WorldGround.Build(Data, WorldShape, 1.0f);
			// (BuildWorld's ruling of the fine sheets, and UpdateFineSheets' way with each: an apron of 36 units, 1.5 a cell)
			TArray<double> FineXs, FineYs;
			const double FineSide = 768.0;
			for (double X = 0.0; X > Data.WorldMinX; X -= FineSide) { FineXs.Add(X); }
			FineXs.Add(Data.WorldMinX);
			for (double X = Data.Width; X < Data.WorldMinX + Data.WorldWidth; X += FineSide) { FineXs.Add(X); }
			FineXs.Add(Data.WorldMinX + Data.WorldWidth);
			FineYs.Add(Data.WorldMinY);
			FineYs.Add(Data.Height * 0.5);
			for (double Y = Data.Height; Y < Data.WorldMinY + Data.WorldHeight; Y += FineSide) { FineYs.Add(Y); }
			FineYs.Add(Data.WorldMinY + Data.WorldHeight);
			FineXs.Sort();
			FineYs.Sort();
			int Count = 0;
			for (int Row = 0; Row + 1 < FineYs.Num(); ++Row)
			{
				for (int Column = 0; Column + 1 < FineXs.Num(); ++Column)
				{
					const double X0 = FineXs[Column], X1 = FineXs[Column + 1], Y0 = FineYs[Row], Y1 = FineYs[Row + 1];
					if (X1 - X0 < 1.0 || Y1 - Y0 < 1.0)
					{
						continue;
					}
					const double MiddleX = 0.5 * (X0 + X1), MiddleY = 0.5 * (Y0 + Y1);
					if (MiddleX > 0.0 && MiddleX < Data.Width && MiddleY > 0.0 && MiddleY < Data.Height)
					{
						continue; // the map's own ground
					}
					if (Count++ % Of != Part)
					{
						continue;
					}
					FCampaignTerrain Shape;
					FCampaignGround Ground;
					Ground.CoarseSea = &WorldGround;
					Ground.CoarseShape = &WorldShape;
					const double Apron = 36.0;
					Shape.BuildOver(Data, X0 - Apron, Y0 - Apron, X1 - X0 + 2.0 * Apron, Y1 - Y0 + 2.0 * Apron, 1.5, true);
					char Name[32];
					snprintf(Name, sizeof(Name), "fine %d,%d", Column, Row);
					Paint(Name, Data, Shape, Ground, RiversNear);
				}
			}
		}
	}
	fflush(stdout);
	fprintf(stderr, "In all %lld bytes written, sum %016llx\n", Written, Sum);
	return 0;
}
