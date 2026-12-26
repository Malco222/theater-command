// The cloud test of tc.Speed.PlainLand (Campaign/PlainLand.h; waste, 26 December 2026) on the map's own pictures: the game's painter
// of the ground (Campaign/CampaignGround.cpp), built against hand-written stand-ins for Unreal, paints Europe's own sheet, the
// world's coarse sheet and the fine sheets the map rules beyond Europe, as Tools/ground_rivers does, and each is asked what the
// game asks of it before it lays a leaner form of the land's paint there.
//
//   fit_test <TheaterCommand folder> <rules | europe | coarse | fine> [part/of] [-TheaterWorld] [-TheaterFar] [-TheaterFilmMap=0]
//
// "rules" paints nothing: the three questions of PlainLand.h on made-up pictures, and WashBoost over every sort of colour.
// A sheet's line says what it was found to be and which form it takes, and how long the finding took. Under the film look no sheet
// may carry the mark of a blue country, or its form would lay no straw where M_Land lays some; without it (-TheaterFilmMap=0) the
// game lays no form at all (FCampaignGround::MarksCool), and the coarse sheet's marks show that the test can tell one.
#include "CoreMinimal.h"

#include "Campaign/CampaignGround.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"
#include "Campaign/PlainLand.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;

	void Check(bool bRight, const char* What)
	{
		++Checks;
		if (!bRight)
		{
			++Failed;
			printf("FAILED: %s\n", What);
		}
	}

	void Rules()
	{
		using namespace PlainLand;
		std::vector<FColor> Lie(1000, FColor(255, 129, 128, 255));
		Check(!HasSquares(Lie.data(), 1000), "Europe's land that nobody holds lies at no turn and is no square");
		Lie[999] = FColor(255, 128, 0, 255);
		Check(HasSquares(Lie.data(), 1000), "one square field at the picture's very end is found");
		Check(!HasSquares(Lie.data(), 999), "and is not looked for past the count");
		Lie[999] = FColor(254, 128, 0, 255);
		Check(!HasSquares(Lie.data(), 1000), "red one less than full is a turn");
		// (a sheet of 200 by 150 points, bare but for one wood)
		std::vector<FColor> Wide(200 * 150, FColor(247, 171, 128, 255)), Ground(200 * 150, FColor(90, 80, 60, 0));
		Ground[70 * 200 + 100].A = 1;
		Check(HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "every wood is Europe's");
		Wide[70 * 200 + 100].A = 254;
		Check(!HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "one wood that is not");
		Wide[70 * 200 + 100].A = 255;
		Wide[134 * 200 + 164].A = 125;
		Check(!HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "ground of another canopy, and a wood 64 points off across and down");
		Wide[134 * 200 + 164].A = 255;
		Wide[134 * 200 + 165].A = 125;
		Wide[135 * 200 + 100].A = 125;
		Wide[0].A = 125;
		Wide[199].A = 125;
		Wide[149 * 200].A = 125;
		Wide[149 * 200 + 199].A = 125;
		Check(HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "the same 65 points off, and in the sheet's four corners: it shows nowhere");
		std::fill(Ground.begin(), Ground.end(), FColor(90, 80, 60, 0));
		std::fill(Wide.begin(), Wide.begin() + MostOtherCanopy, FColor(247, 171, 128, 125));
		std::fill(Wide.begin() + MostOtherCanopy, Wide.end(), FColor(247, 171, 128, 255));
		Check(HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "as much bare ground of another canopy as is looked at");
		Wide.back().A = 125;
		Check(!HasEuropesCanopy(Wide.data(), Ground.data(), 200, 150), "and one point more is taken for a sheet with other woods");
		std::vector<FColor> Relief(1000, FColor(0, 0, 0, 114));
		Check(!HasMark(Relief.data(), 1000), "the greatest boost that is no mark");
		Relief[0].A = 115;
		Check(HasMark(Relief.data(), 1000), "the least that is one");
		Check(std::string(NameOf(EForm::Whole)) == "M_Land" && std::string(NameOf(EForm::Wide)) == "M_PlainLandWide" && std::string(NameOf(EForm::Plots)) == "M_PlainLandPlots"
			&& std::string(NameOf(EForm::Home)) == "M_PlainLandHome", "the forms' names");
		// (The boost lies in the alpha as so much over one: a country's own is a fifth at the most, 51 of 255.)
		float Most = 0.0f;
		for (int R = 0; R < 256; R += 3) { for (int G = 0; G < 256; G += 3) { for (int B = 0; B < 256; B += 3) { Most = FMath::Max(Most, FCampaignGround::WashBoost(FColor(R, G, B))); } } }
		Check((Most - 1.0f) * 255.0f < MostUnmarked, "no country's own boost is as much as a mark");
	}

	/** What the game would lay on a sheet with these pictures (ACampaignMapActor::PlainLandFit). */
	void Fit(const char* Name, const FCampaignGround& Ground, bool bEurope)
	{
		const int Count = Ground.NX * Ground.NY;
		Check(Ground.Lie.Num() == Count && Ground.Relief.Num() == Count, "both pictures have a point for every point of the sheet");
		const auto Began = std::chrono::steady_clock::now();
		const bool bSquares = PlainLand::HasSquares(Ground.Lie.GetData(), Count);
		const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		const bool bCanopy = !bEurope || PlainLand::HasEuropesCanopy(Ground.Lie.GetData(), Ground.Ground.GetData(), Ground.NX, Ground.NY), bMark = PlainLand::HasMark(Ground.Relief.GetData(), Count);
		int Boost = 0, Squares = 0;
		for (int At = 0; At < Count; ++At)
		{
			Boost = FMath::Max(Boost, static_cast<int>(Ground.Relief[At].A));
			Squares += Ground.Lie[At].R == 255 && Ground.Lie[At].G == 128 ? 1 : 0;
		}
		Check((Squares > 0) == bSquares, "squares are found where the painter laid some, and nowhere else");
		const bool bMarks = FCampaignGround::MarksCool();
		const PlainLand::EForm Form = bMarks ? PlainLand::EForm::Whole : bSquares ? PlainLand::EForm::Wide : bEurope && bCanopy ? PlainLand::EForm::Home : PlainLand::EForm::Plots;
		if (!bMarks)
		{
			Check(!bMark, "under the film look no ground carries the mark of a blue country");
		}
		if (bEurope)
		{
			Check(!bSquares && bCanopy, "Europe's own sheet has no square, and Europe's canopy wherever a wood stands");
		}
		printf("%-11s %4d x %4d  %-17s %5.1f of 100 points squares%s, greatest boost %3d of 255%s; found in %.2f ms\n", Name, Ground.NX, Ground.NY, PlainLand::NameOf(Form),
			100.0 * Squares / Count, !bEurope ? "" : bCanopy ? ", every wood Europe's" : ", other woods", Boost, bMark ? " (a mark)" : "", Took);
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "fit_test <TheaterCommand folder> <rules|europe|coarse|fine> [part/of] [-TheaterWorld] [-TheaterFar] [-TheaterFilmMap=0]\n");
		return 2;
	}
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	const std::string Which = argv[2];
	int Part = 0, Of = 1;
	for (int K = 3; K < argc; ++K)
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
	if (Which == "rules")
	{
		Rules();
	}
	else
	{
		static FCampaignMapData Data;
		FString Error;
		if (!Data.Load(Error))
		{
			fprintf(stderr, "The map did not load: %s\n", *Error);
			return 1;
		}
		if (Which == "europe")
		{
			static FCampaignTerrain Shape;
			static FCampaignGround Ground;
			Shape.Build(Data, 1);
			Ground.Build(Data, Shape, 1.0f, 1, 1);
			Fit("Europe", Ground, true);
		}
		else
		{
			static FCampaignTerrain WorldShape;
			static FCampaignGround WorldGround;
			WorldShape.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true, 1);
			WorldGround.Build(Data, WorldShape, 1.0f);
			if (Which == "coarse")
			{
				Fit("the world", WorldGround, false);
			}
			else
			{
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
						const double MiddleX = 0.5 * (X0 + X1), MiddleY = 0.5 * (Y0 + Y1);
						if (X1 - X0 < 1.0 || Y1 - Y0 < 1.0 || (MiddleX > 0.0 && MiddleX < Data.Width && MiddleY > 0.0 && MiddleY < Data.Height) || Count++ % Of != Part)
						{
							continue;
						}
						FCampaignTerrain Shape;
						FCampaignGround Ground;
						Ground.CoarseSea = &WorldGround;
						Ground.CoarseShape = &WorldShape;
						const double Apron = 36.0;
						Shape.BuildOver(Data, X0 - Apron, Y0 - Apron, X1 - X0 + 2.0 * Apron, Y1 - Y0 + 2.0 * Apron, 1.5, true, 1);
						Ground.Build(Data, Shape, 1.0f, 1, 1);
						char Name[32];
						snprintf(Name, sizeof(Name), "fine %d,%d", Column, Row);
						Fit(Name, Ground, false);
					}
				}
			}
		}
	}
	printf("%s: %d checks, %d failed\n", Which.c_str(), Checks, Failed);
	return Failed > 0 ? 1 : 0;
}
