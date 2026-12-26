// The campaign map's real ground, written out for land_tiles_test.cpp: the game's own FCampaignTerrain, built against
// hand-written stand-ins for Unreal, models Europe's sheet, the world's coarse sheet and every fine sheet the map rules
// beyond Europe, as ACampaignMapActor does, and this puts their heights and their share of land on standard output.
//
//   sheets <TheaterCommand folder> [-TheaterWorld] [-TheaterFar]
#include "CoreMinimal.h"

#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"

#include <cstdio>
#include <string>

namespace
{
	template <class T> void Put(const T& Value)
	{
		fwrite(&Value, sizeof(T), 1, stdout);
	}

	void PutSheet(int Kind, const FCampaignTerrain& Shape, const FBox2D& Keep)
	{
		Put(Kind);
		Put(static_cast<int>(Shape.NX));
		Put(static_cast<int>(Shape.NY));
		const double Numbers[] = { Shape.Cell, Shape.OriginX, Shape.OriginY, Shape.ExtentX, Shape.ExtentY, Keep.Min.X, Keep.Min.Y, Keep.Max.X, Keep.Max.Y };
		fwrite(Numbers, sizeof(Numbers), 1, stdout);
		fwrite(Shape.Height.GetData(), sizeof(float), static_cast<size_t>(Shape.Height.Num()), stdout);
		fwrite(Shape.Coverage.GetData(), sizeof(float), static_cast<size_t>(Shape.Coverage.Num()), stdout);
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		fprintf(stderr, "sheets <TheaterCommand folder> [-TheaterWorld] [-TheaterFar]\n");
		return 2;
	}
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	for (int K = 2; K < argc; ++K)
	{
		GCommandLine += std::string(argv[K]) + " ";
	}
	static FCampaignMapData Data;
	FString Error;
	if (!Data.Load(Error))
	{
		fprintf(stderr, "The map did not load: %s\n", *Error);
		return 1;
	}
	const double Numbers[] = { Data.Width, Data.Height, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight };
	fwrite(Numbers, sizeof(Numbers), 1, stdout);
	{
		static FCampaignTerrain Shape;
		Shape.Build(Data);
		PutSheet(0, Shape, FBox2D(FVector2D(0.0, 0.0), FVector2D(Data.Width, Data.Height)));
	}
	if (!Data.bWorld)
	{
		return 0;
	}
	{
		static FCampaignTerrain Shape;
		Shape.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true);
		PutSheet(1, Shape, FBox2D(FVector2D(Data.WorldMinX, Data.WorldMinY), FVector2D(Data.WorldMinX + Data.WorldWidth, Data.WorldMinY + Data.WorldHeight)));
	}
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
	for (int Row = 0; Row + 1 < FineYs.Num(); ++Row)
	{
		for (int Column = 0; Column + 1 < FineXs.Num(); ++Column)
		{
			const double X0 = FineXs[Column], X1 = FineXs[Column + 1], Y0 = FineYs[Row], Y1 = FineYs[Row + 1];
			const double MiddleX = 0.5 * (X0 + X1), MiddleY = 0.5 * (Y0 + Y1);
			if (X1 - X0 < 1.0 || Y1 - Y0 < 1.0 || (MiddleX > 0.0 && MiddleX < Data.Width && MiddleY > 0.0 && MiddleY < Data.Height))
			{
				continue; // (nothing, or the map's own ground)
			}
			const double Apron = 36.0;
			FCampaignTerrain Shape;
			Shape.BuildOver(Data, X0 - Apron, Y0 - Apron, X1 - X0 + 2.0 * Apron, Y1 - Y0 + 2.0 * Apron, 1.5, true);
			PutSheet(2, Shape, FBox2D(FVector2D(X0, Y0), FVector2D(X1, Y1)));
		}
	}
	return 0;
}
