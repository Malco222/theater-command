// The proof for tc.Speed.RiversNear and tc.Speed.SunMarch (Campaign/CampaignGround.cpp, 25 December 2026): the
// game's own painter of the ground, built against hand-written stand-ins for Unreal, paints Europe's own sheet, the
// world's coarse sheet and every fine sheet the map rules beyond Europe, and writes out every picture and list the
// painter leaves behind. run.sh builds this twice, once against the painter as it stood before the switches and once
// against the painter as it stands, and holds the two streams against each other byte for byte.
//
//   rivers_proof <TheaterCommand folder> <switches> <europe|coarse|fine> [part of] [-TheaterWorld] [-TheaterFar]
//   rivers_proof <TheaterCommand folder> 0 tops -TheaterWorld [-TheaterFar]
//
// <switches> is a sum: 1 for RiversNear, 2 for SunMarch (0 neither, 3 both). What goes to standard output is the
// bytes themselves; a line for each sheet goes to standard error, with how long the painting took. Built with
// -DPROOF_HAS_SWITCH where Build takes RiversNear and -DPROOF_HAS_SUN where it takes SunMarch as well.
//
// "tops" paints nothing: it holds FCampaignTerrain::MetresAtMost, which SunMarch rests on, against MetresAt at 36
// places in every cell of the world's heights, and fails if the first is anywhere below the second; then
// MetresAtMostOver against both at 49 places in each of three million boxes.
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
	void Paint(const char* Name, const FCampaignMapData& Data, const FCampaignTerrain& Shape, FCampaignGround& Ground, int Switches)
	{
		const double Began = Now();
#if defined(PROOF_HAS_SUN)
		Ground.Build(Data, Shape, 1.0f, Switches & 1, (Switches >> 1) & 1);
#elif defined(PROOF_HAS_SWITCH)
		Ground.Build(Data, Shape, 1.0f, Switches & 1);
#else
		(void)Switches;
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
		fprintf(stderr, "rivers_proof <TheaterCommand folder> <switches: 1 RiversNear + 2 SunMarch> <europe|coarse|fine|tops> [part of] [-TheaterWorld] [-TheaterFar]\n");
		return 2;
	}
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	const int Switches = atoi(argv[2]);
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
		Paint("Europe", Data, Shape, Ground, Switches);
	}
	else
	{
		// (ACampaignMapActor::BuildWorld: the coarse sheet of the whole world, which is handed no switch)
		static FCampaignTerrain WorldShape;
		static FCampaignGround WorldGround;
		WorldShape.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true);
		if (Which == "tops")
		{
#if defined(PROOF_HAS_SUN)
			// (Every cell of the world's heights, at six places across and six down, its edges among them. MetresAt
			// reads the map's own heights inside the map, where MetresAtMost keeps no bound and says so: those
			// places are counted apart. A place where the bound is below the height is a fault.)
			const double Step = 2.0; // (the world's heights stand two map units apart)
			const double Shares[6] = { 0.0, 0.2, 0.4, 0.6, 0.8, 0.999999 };
			const int Wide = static_cast<int>(Data.WorldWidth / Step) + 1, High = static_cast<int>(Data.WorldHeight / Step) + 1;
			long long Asked = 0, Unbound = 0, Below = 0, SeaLevel = 0, FirstStepOut = 0;
			double Closest = 1.0e9, Widest = 0.0;
			WorldShape.ReadyMetresAtMost();
			for (int Row = -2; Row < High + 2; ++Row)
			{
				for (int Column = -2; Column < Wide + 2; ++Column)
				{
					for (int Down = 0; Down < 6; ++Down)
					{
						for (int Across = 0; Across < 6; ++Across)
						{
							const double X = Data.WorldMinX + (Column + Shares[Across]) * Step, Y = Data.WorldMinY + (Row + Shares[Down]) * Step;
							const float Most = WorldShape.MetresAtMost(X, Y);
							++Asked;
							if (Most == TNumericLimits<float>::Max())
							{
								++Unbound;
								continue;
							}
							const float True = WorldShape.MetresAt(X, Y);
							if (Most < True)
							{
								if (Below++ < 20)
								{
									fprintf(stderr, "BELOW at %.3f, %.3f: at most %.3f, but %.3f\n", X, Y, Most, True);
								}
							}
							Closest = FMath::Min(Closest, static_cast<double>(Most) - True);
							Widest = FMath::Max(Widest, static_cast<double>(Most) - FMath::Max(True, 0.0f));
							SeaLevel += Most <= 4.0f ? 1 : 0;
							// (a fine sheet's first step: can ground at the sea's level be darkened from here at all?)
							FirstStepOut += !(FMath::Max(Most, 0.0f) * 0.014f - 1.24f > 0.15f) ? 1 : 0;
						}
					}
				}
			}
			fprintf(stderr, "Tops: %lld places asked, %lld inside the map (no bound kept), %lld with the bound below the height\n", Asked, Unbound, Below);
			fprintf(stderr, "Tops: the bound is never nearer the height than %.3f m; at most %.1f m above the ground; %lld places are bounded at the sea's level; at %lld (%.1f%%) a fine sheet's first step cannot darken anything\n",
				Closest, Widest, SeaLevel, FirstStepOut, 100.0 * FirstStepOut / FMath::Max(Asked - Unbound, 1LL));
			// (The same asked of boxes, as a cell's nine marches ask it: MetresAtMostOver is to be no lower than
			// MetresAtMost at any place of its box, the corners and edges among them. Boxes of a march's size and
			// of others, anywhere on the world and a little off it: over the seam, the map's own heights, the poles.)
			long long Boxes = 0, BoxesUnbound = 0, BoxPlaces = 0, BoxBelow = 0;
			unsigned long long Seed = 0x9E3779B97F4A7C15ULL;
			auto Chance = [&Seed]()
			{
				Seed = Seed * 6364136223846793005ULL + 1442695040888963407ULL;
				return static_cast<double>(Seed >> 11) / 9007199254740992.0; // (nought to one)
			};
			for (int Box = 0; Box < 3000000; ++Box)
			{
				const double Across = Box % 3 == 0 ? 26.0 + 2.0 * Chance() : 60.0 * Chance() * Chance(), DownBy = Box % 3 == 0 ? 8.0 + Chance() : 40.0 * Chance() * Chance();
				const double MinX = Data.WorldMinX - 120.0 + (Data.WorldWidth + 240.0) * Chance(), MinY = Data.WorldMinY - 60.0 + (Data.WorldHeight + 120.0) * Chance();
				const float Over = WorldShape.MetresAtMostOver(MinX, MinY, MinX + Across, MinY + DownBy);
				++Boxes;
				BoxesUnbound += Over == TNumericLimits<float>::Max() ? 1 : 0;
				for (int Down = 0; Down <= 6; ++Down)
				{
					for (int Along = 0; Along <= 6; ++Along)
					{
						// (the corners and edges themselves, and places inside by chance)
						const double X = Along == 0 ? MinX : Along == 6 ? MinX + Across : MinX + Across * Chance();
						const double Y = Down == 0 ? MinY : Down == 6 ? MinY + DownBy : MinY + DownBy * Chance();
						++BoxPlaces;
						if (Over < WorldShape.MetresAtMost(X, Y) || Over < WorldShape.MetresAt(X, Y))
						{
							if (BoxBelow++ < 20)
							{
								fprintf(stderr, "BOX BELOW: from %.3f, %.3f by %.3f, %.3f at most %.3f, but at %.3f, %.3f the place's own is %.3f and the height %.3f\n",
									MinX, MinY, Across, DownBy, Over, X, Y, WorldShape.MetresAtMost(X, Y), WorldShape.MetresAt(X, Y));
							}
						}
					}
				}
			}
			fprintf(stderr, "Tops: %lld boxes asked at %lld places, %lld boxes with no bound, %lld places with the box's bound below the place's\n", Boxes, BoxPlaces, BoxesUnbound, BoxBelow);
			if (Below > 0 || BoxBelow > 0 || Asked - Unbound <= 0 || Boxes - BoxesUnbound <= 0)
			{
				fprintf(stderr, "TOPS FAIL\n");
				return 1;
			}
			fprintf(stderr, "TOPS HOLD\n");
			return 0;
#else
			fprintf(stderr, "This painter has no MetresAtMost\n");
			return 2;
#endif
		}
		else if (Which == "coarse")
		{
			Paint("the world", Data, WorldShape, WorldGround, Switches);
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
					Paint(Name, Data, Shape, Ground, Switches);
				}
			}
		}
	}
	fflush(stdout);
	fprintf(stderr, "In all %lld bytes written, sum %016llx\n", Written, Sum);
	return 0;
}
