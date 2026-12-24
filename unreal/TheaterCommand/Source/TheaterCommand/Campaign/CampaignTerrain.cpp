#include "Campaign/CampaignTerrain.h"

#include "Campaign/CampaignMapData.h"
#include "Campaign/TheaterSpeed.h"
#include "TheaterCommand.h"
#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	// The coastline is drawn into a fine bitmap first, four times finer than the
	// height grid each way, so that every grid point can ask "how much of my
	// patch is land" and the shoreline comes out smooth instead of stepped.
	constexpr double PixelsPerCell = 4.0;

	constexpr float ShelfHeight = 0.55f; // how far the land stands above the water at the shore
	constexpr float SeaDepth = 2.0f; // how deep the bed drops away from the shore

	// The world's heights, read once and shared by every sheet of terrain: one for every WorldStep map units, the
	// first at the seam (30.45 W) and 71.4 N, wrapping round the world from east to west.
	TArray<int16> WorldHeights;
	int32 WorldWide = 0, WorldHigh = 0;
	float WorldStep = 2.0f;

	void LoadWorldHeights()
	{
		static bool bLooked = false;
		if (bLooked)
		{
			return;
		}
		bLooked = true;
		TArray<uint8> Bytes;
		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Campaign/elevation-world.bin"));
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() < 16 || FMemory::Memcmp(Bytes.GetData(), "TCE2", 4) != 0)
		{
			UE_LOG(LogTheater, Display, TEXT("No world elevation data at %s: there is no land beyond the map."), *Path);
			return;
		}
		uint32 FileWidth = 0, FileHeight = 0;
		FMemory::Memcpy(&FileWidth, Bytes.GetData() + 4, 4);
		FMemory::Memcpy(&FileHeight, Bytes.GetData() + 8, 4);
		FMemory::Memcpy(&WorldStep, Bytes.GetData() + 12, 4);
		if (FileWidth == 0 || FileHeight == 0 || WorldStep <= 0.0f || static_cast<int64>(Bytes.Num()) < 16 + static_cast<int64>(FileWidth) * FileHeight * 2)
		{
			return;
		}
		WorldWide = static_cast<int32>(FileWidth);
		WorldHigh = static_cast<int32>(FileHeight);
		WorldHeights.SetNumUninitialized(WorldWide * WorldHigh);
		FMemory::Memcpy(WorldHeights.GetData(), Bytes.GetData() + 16, WorldHeights.Num() * sizeof(int16));
	}

	/** The world's height at a point of the world's own frame (x east from the seam, round and round; y south from 71.4 N), in metres. */
	float WorldMetresAt(double X, double Y)
	{
		if (WorldWide <= 1)
		{
			return 0.0f;
		}
		const double Gx = X / WorldStep, Gy = FMath::Clamp(Y / WorldStep, 0.0, static_cast<double>(WorldHigh - 1));
		const int32 X0 = FMath::FloorToInt32(Gx), Y0 = FMath::Min(FMath::FloorToInt32(Gy), WorldHigh - 2);
		const float Fx = static_cast<float>(Gx - X0), Fy = static_cast<float>(Gy - Y0);
		// (Read as a smooth surface through the sixteen heights round the point, not as flat facets between the four
		// nearest: the world's heights stand two map units apart, and a fine sheet's cells are smaller than that. Read
		// as facets, every slope changed at a facet's edge, and the shading of a range showed it as stair-steps.)
		auto Curve = [](float A, float B, float C, float D, float T)
		{
			return B + 0.5f * T * (C - A + T * (2.0f * A - 5.0f * B + 4.0f * C - D + T * (3.0f * (B - C) + D - A)));
		};
		float Rows[4];
		for (int32 J = 0; J < 4; ++J)
		{
			const int16* Row = WorldHeights.GetData() + FMath::Clamp(Y0 + J - 1, 0, WorldHigh - 1) * WorldWide;
			float Taps[4];
			for (int32 I = 0; I < 4; ++I)
			{
				Taps[I] = static_cast<float>(Row[(((X0 + I - 1) % WorldWide) + WorldWide) % WorldWide]);
			}
			Rows[J] = Curve(Taps[0], Taps[1], Taps[2], Taps[3], Fx);
		}
		const float Smooth = Curve(Rows[0], Rows[1], Rows[2], Rows[3], Fy);
		// (a smooth surface may dip a little past the heights it runs through: it is kept the same side of the sea as
		// the flat reading, so that no coast moves and no speck of land or water is made)
		const int32 XA = ((X0 % WorldWide) + WorldWide) % WorldWide, XB = (XA + 1) % WorldWide;
		const int16* Row0 = WorldHeights.GetData() + Y0 * WorldWide;
		const int16* Row1 = Row0 + WorldWide;
		const float Flat = FMath::Lerp(FMath::Lerp(static_cast<float>(Row0[XA]), static_cast<float>(Row0[XB]), Fx),
			FMath::Lerp(static_cast<float>(Row1[XA]), static_cast<float>(Row1[XB]), Fx), Fy);
		return (Flat > 0.0f) == (Smooth > 0.0f) ? Smooth : Flat;
	}

	/** Fills a ring into the fine bitmap. The ring is in map units; the bitmap's corner stands at (OffX, OffY). */
	void FillRing(const TArray<FVector2D>& InRing, double Px, int32 RW, int32 RH, int16 Value, TArray<int16>& Raster, double OffX = 0.0, double OffY = 0.0)
	{
		TArray<FVector2D> Moved;
		if (OffX != 0.0 || OffY != 0.0)
		{
			Moved.Reserve(InRing.Num());
			for (const FVector2D& P : InRing)
			{
				Moved.Add(FVector2D(P.X - OffX, P.Y - OffY));
			}
		}
		const TArray<FVector2D>& Ring = Moved.Num() > 0 ? Moved : InRing;
		double MinY = TNumericLimits<double>::Max(), MaxY = -TNumericLimits<double>::Max();
		for (const FVector2D& P : Ring)
		{
			MinY = FMath::Min(MinY, P.Y);
			MaxY = FMath::Max(MaxY, P.Y);
		}
		if (MaxY < 0.0 || MinY > RH * Px)
		{
			return; // wholly off the bitmap
		}
		const int32 Y0 = FMath::Clamp(FMath::FloorToInt32(MinY / Px - 0.5), 0, RH - 1);
		const int32 Y1 = FMath::Clamp(FMath::CeilToInt32(MaxY / Px - 0.5), 0, RH - 1);
		TArray<double, TInlineAllocator<32>> Crossings;
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			const double Sy = (Y + 0.5) * Px;
			Crossings.Reset();
			for (int32 i = 0, n = Ring.Num(); i < n; ++i)
			{
				const FVector2D& A = Ring[i];
				const FVector2D& B = Ring[(i + 1) % n];
				if ((A.Y > Sy) != (B.Y > Sy))
				{
					Crossings.Add(A.X + (Sy - A.Y) * (B.X - A.X) / (B.Y - A.Y));
				}
			}
			Crossings.Sort();
			for (int32 k = 0; k + 1 < Crossings.Num(); k += 2)
			{
				const int32 X0 = FMath::Max(FMath::CeilToInt32(Crossings[k] / Px - 0.5), 0);
				const int32 X1 = FMath::Min(FMath::FloorToInt32(Crossings[k + 1] / Px - 0.5), RW - 1);
				int16* Row = Raster.GetData() + Y * RW;
				for (int32 X = X0; X <= X1; ++X)
				{
					Row[X] = Value;
				}
			}
		}
	}

	float Fbm(FVector2D P, int32 Octaves)
	{
		float Sum = 0.0f, Amp = 0.5f, Total = 0.0f;
		for (int32 O = 0; O < Octaves; ++O)
		{
			Sum += Amp * FMath::PerlinNoise2D(P);
			Total += Amp;
			Amp *= 0.5f;
			P = P * 2.03 + FVector2D(17.3, -9.1);
		}
		return Sum / Total; // about -1..1
	}

	float RidgedFbm(FVector2D P, int32 Octaves)
	{
		float Sum = 0.0f, Amp = 0.5f, Total = 0.0f, Carry = 1.0f;
		for (int32 O = 0; O < Octaves; ++O)
		{
			float Ridge = 1.0f - FMath::Abs(FMath::PerlinNoise2D(P));
			Ridge *= Ridge;
			Sum += Amp * Ridge * Carry;
			Total += Amp;
			Carry = FMath::Clamp(Ridge * 1.6f, 0.0f, 1.0f); // fine ridges only where the big ridges are
			Amp *= 0.5f;
			P = P * 2.07 + FVector2D(-31.7, 12.9);
		}
		return Sum / Total; // 0..1
	}

	/** How strongly each kind of country is modelled in relief, in map units. */
	float ReliefFor(const FString& Terrain)
	{
		if (Terrain == TEXT("mountain")) return 7.0f;
		if (Terrain == TEXT("hills")) return 2.1f;
		if (Terrain == TEXT("forest")) return 0.55f;
		if (Terrain == TEXT("desert")) return 0.5f;
		if (Terrain == TEXT("urban")) return 0.25f;
		if (Terrain == TEXT("marsh")) return 0.1f;
		return 0.3f; // plains
	}
}

// Two passes is close to a tent, three to a bell.
void FCampaignTerrain::Smooth(TArray<float>& Field, int32 Columns, int32 Rows, int32 Radius, int32 Passes)
{
	if (Radius <= 0)
	{
		return;
	}
	TArray<float> Temp;
	Temp.SetNumUninitialized(Field.Num());
	// (Speed, 24 December 2026.) Down the columns the field was walked a column at a time, each step a whole row on in
	// memory: on a field as large as the weather's sky over the whole world (2315 by 1274) that was most of the 40 to 50
	// ms a field took. It is walked a row at a time now, each column's running sum kept in a row of sums. Every column
	// still adds and takes away the same numbers in the same order, so every point comes out the same to the bit
	// (tried on 600 fields of every kind against the walk as it was), in about a quarter of the time.
	TArray<float> Sums;
	Sums.SetNumUninitialized(Columns);
	const float Norm = 1.0f / (2 * Radius + 1);
	for (int32 Pass = 0; Pass < Passes; ++Pass)
	{
		for (int32 J = 0; J < Rows; ++J)
		{
			const float* Src = Field.GetData() + J * Columns;
			float* Dst = Temp.GetData() + J * Columns;
			float Sum = 0.0f;
			for (int32 K = -Radius; K <= Radius; ++K)
			{
				Sum += Src[FMath::Clamp(K, 0, Columns - 1)];
			}
			for (int32 I = 0; I < Columns; ++I)
			{
				Dst[I] = Sum * Norm;
				Sum += Src[FMath::Min(I + Radius + 1, Columns - 1)] - Src[FMath::Max(I - Radius, 0)];
			}
		}
		for (int32 I = 0; I < Columns; ++I)
		{
			Sums[I] = 0.0f;
		}
		for (int32 K = -Radius; K <= Radius; ++K)
		{
			const float* Row = Temp.GetData() + FMath::Clamp(K, 0, Rows - 1) * Columns;
			for (int32 I = 0; I < Columns; ++I)
			{
				Sums[I] += Row[I];
			}
		}
		for (int32 J = 0; J < Rows; ++J)
		{
			float* Out = Field.GetData() + J * Columns;
			const float* Coming = Temp.GetData() + FMath::Min(J + Radius + 1, Rows - 1) * Columns;
			const float* Going = Temp.GetData() + FMath::Max(J - Radius, 0) * Columns;
			for (int32 I = 0; I < Columns; ++I)
			{
				Out[I] = Sums[I] * Norm;
				Sums[I] += Coming[I] - Going[I];
			}
		}
	}
}

void FCampaignTerrain::LoadElevation()
{
	Elevation.Reset();
	ElevationWidth = ElevationHeight = 0;
	TArray<uint8> Bytes;
	const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Campaign/elevation.bin"));
	if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() < 12 || FMemory::Memcmp(Bytes.GetData(), "TCE1", 4) != 0)
	{
		UE_LOG(LogTheater, Display, TEXT("No elevation data at %s: the relief will be invented from each region's kind of country."), *Path);
		return;
	}
	uint32 FileWidth = 0, FileHeight = 0;
	FMemory::Memcpy(&FileWidth, Bytes.GetData() + 4, 4);
	FMemory::Memcpy(&FileHeight, Bytes.GetData() + 8, 4);
	if (FileWidth == 0 || FileHeight == 0 || static_cast<int64>(Bytes.Num()) < 12 + static_cast<int64>(FileWidth) * FileHeight * 2)
	{
		return;
	}
	ElevationWidth = static_cast<int32>(FileWidth);
	ElevationHeight = static_cast<int32>(FileHeight);
	Elevation.SetNumUninitialized(ElevationWidth * ElevationHeight);
	FMemory::Memcpy(Elevation.GetData(), Bytes.GetData() + 12, Elevation.Num() * sizeof(int16));
}

float FCampaignTerrain::MetresAt(double X, double Y) const
{
	// The map's own heights where they reach, and beyond them the world's.
	if (WorldShiftX >= 0.0 && (ElevationWidth <= 1 || X < 0.0 || Y < 0.0 || X > ElevationWidth - 1 || Y > ElevationHeight - 1))
	{
		return WorldMetresAt(X + WorldShiftX, Y);
	}
	if (ElevationWidth <= 1)
	{
		return 0.0f;
	}
	const double Gx = FMath::Clamp(X, 0.0, static_cast<double>(ElevationWidth - 1));
	const double Gy = FMath::Clamp(Y, 0.0, static_cast<double>(ElevationHeight - 1));
	const int32 X0 = FMath::Min(FMath::FloorToInt32(Gx), ElevationWidth - 2);
	const int32 Y0 = FMath::Min(FMath::FloorToInt32(Gy), ElevationHeight - 2);
	const float Fx = static_cast<float>(Gx - X0), Fy = static_cast<float>(Gy - Y0);
	const int16* Row0 = Elevation.GetData() + Y0 * ElevationWidth + X0;
	const int16* Row1 = Row0 + ElevationWidth;
	return FMath::Lerp(FMath::Lerp(static_cast<float>(Row0[0]), static_cast<float>(Row0[1]), Fx),
		FMath::Lerp(static_cast<float>(Row1[0]), static_cast<float>(Row1[1]), Fx), Fy);
}

float FCampaignTerrain::FineLandHeightAt(double X, double Y) const
{
	// (the reckoning of BuildOver's step six, for ground more than a few units from any shore)
	const float Metres = FMath::Max(MetresAt(X, Y), 0.0f);
	const float Lift = 5.6f * FMath::Pow(Metres / 2500.0f, 0.78f);
	const float Tooth = (0.05f + 0.045f * Lift) * Fbm(FVector2D(X, Y) * 0.23, 3);
	return ShelfHeight + FMath::Max(Lift + Tooth, 0.0f);
}

void FCampaignTerrain::Build(const FCampaignMapData& Data)
{
	BuildOver(Data, 0.0, 0.0, Data.Width, Data.Height, 1.5, false);
}

void FCampaignTerrain::BuildOver(const FCampaignMapData& Data, double MinX, double MinY, double Wide, double High, double InCell, bool bLandFromHeights)
{
	const double StartTime = FPlatformTime::Seconds();
	LoadElevation();
	OriginX = MinX;
	OriginY = MinY;
	ExtentX = Wide;
	ExtentY = High;
	Cell = InCell;
	WorldShiftX = -1.0;
	if (Data.bWorld)
	{
		LoadWorldHeights();
		WorldShiftX = WorldWide > 1 ? Data.ShiftX : -1.0;
	}

	NX = FMath::CeilToInt32(Wide / Cell) + 1;
	NY = FMath::CeilToInt32(High / Cell) + 1;
	const int32 Count = NX * NY;

	// 1. Paint land and regions into the fine bitmap.
	const double Px = Cell / PixelsPerCell;
	const int32 RW = FMath::CeilToInt32(Wide / Px);
	const int32 RH = FMath::CeilToInt32(High / Px);
	TArray<int16> Raster;
	Raster.Init(Sea, RW * RH);
	if (bLandFromHeights && WorldShiftX >= 0.0)
	{
		// Beyond the map's own box no coast is drawn yet: the land there is wherever the world's heights stand above the sea.
		ParallelFor(RH, [&](int32 Y)
		{
			const double My = MinY + (Y + 0.5) * Px;
			int16* Row = Raster.GetData() + Y * RW;
			for (int32 X = 0; X < RW; ++X)
			{
				const double Mx = MinX + (X + 0.5) * Px;
				// (and, since rules version 74, outside the wider chart's frame too: inside it the chart draws every coast)
				if (!Data.IsCharted(Mx, My) && WorldMetresAt(Mx + WorldShiftX, My) > 0.0f)
				{
					Row[X] = UnclaimedLand;
				}
			}
		}, TheaterSpeed::ModelLoop());
	}
	// (On the whole-world map a sheet is kept anywhere round the world, and a land or a province of the wider chart
	// keeps the map's own coordinates, with North America at x below nought: each is filled where it falls on this
	// sheet, in whichever turn of the world that is.)
	auto Fill = [&](const TArray<FVector2D>& Ring, int16 Value)
	{
		if (!Data.bWorld || Data.WorldWidth <= 0.0)
		{
			FillRing(Ring, Px, RW, RH, Value, Raster, MinX, MinY);
			return;
		}
		double RingMinX = TNumericLimits<double>::Max(), RingMaxX = -TNumericLimits<double>::Max();
		for (const FVector2D& P : Ring)
		{
			RingMinX = FMath::Min(RingMinX, P.X);
			RingMaxX = FMath::Max(RingMaxX, P.X);
		}
		for (int32 Turn = -1; Turn <= 1; ++Turn)
		{
			const double Shift = Turn * Data.WorldWidth;
			if (RingMaxX + Shift >= MinX && RingMinX + Shift <= MinX + Wide)
			{
				FillRing(Ring, Px, RW, RH, Value, Raster, MinX - Shift, MinY);
			}
		}
	};
	for (const TArray<FVector2D>& Ring : Data.Land)
	{
		Fill(Ring, UnclaimedLand);
	}
	for (const FCampaignRegion& R : Data.Regions)
	{
		for (const TArray<FVector2D>& Ring : R.Polygons)
		{
			Fill(Ring, static_cast<int16>(R.Id));
		}
	}
	// (the Great Lakes are water: cut out of the land, and out of any province drawn across them)
	for (const TArray<FVector2D>& Ring : Data.LandHoles)
	{
		Fill(Ring, Sea);
	}

	// 2. For every grid point: how much of its patch is land, and whose.
	Coverage.SetNumUninitialized(Count);
	Region.SetNumUninitialized(Count);
	const int32 Half = FMath::RoundToInt32(PixelsPerCell / 2.0);
	const float PatchNorm = 1.0f / (4 * Half * Half);
	for (int32 J = 0; J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			const int32 Cx = FMath::RoundToInt32(I * PixelsPerCell);
			const int32 Cy = FMath::RoundToInt32(J * PixelsPerCell);
			int32 LandCount = 0;
			int16 AnyLand = Sea;
			for (int32 Y = Cy - Half; Y < Cy + Half; ++Y)
			{
				const int16* Row = Raster.GetData() + FMath::Clamp(Y, 0, RH - 1) * RW;
				for (int32 X = Cx - Half; X < Cx + Half; ++X)
				{
					const int16 V = Row[FMath::Clamp(X, 0, RW - 1)];
					if (V != Sea)
					{
						++LandCount;
						if (AnyLand < 0 || V >= 0)
						{
							AnyLand = V;
						}
					}
				}
			}
			const int16 Centre = Raster[FMath::Clamp(Cy, 0, RH - 1) * RW + FMath::Clamp(Cx, 0, RW - 1)];
			Coverage[Index(I, J)] = LandCount * PatchNorm;
			Region[Index(I, J)] = (Centre != Sea) ? Centre : AnyLand;
		}
	}
	Raster.Empty();

	// 3. Islands and enclaves too small for the grid to see (Malta, Gibraltar)
	// get a small mound of their own so they are on the table and can be clicked.
	// (Release 2, the whole world.) So do the Pacific's islets (Midway, Wake, Truk: the chart's "islet", about ten units
	// across) on a sheet too coarse to see them. On the world's own sheet, six units a cell, an islet covers two grid
	// points and the smoothing of the shore in step 4 puts it under the sea: from the high view there was no Midway.
	// There its mound is two cells and a fifth in radius, the least that the smoothing leaves standing as land wherever
	// the island falls between the grid's points. A fine sheet sees an islet at its own size and raises nothing for it.
	// And a sheet may lie in any turn of the world, as the lands filled in step 1 do: the mound is raised where the
	// island falls on this sheet.
	// (Release 2, the far side: the Pacific thread's second audit, 25 November 2026.) The islet flag was the wrong key:
	// Samoa, Kauai, Okinawa, Attu, Jolo, Zanzibar, Mauritius, Bahrain, Sao Tome, Curacao and the Azores carry no flag
	// and are as small, and Oahu itself (Pearl Harbor and Honolulu, under 200 square units between them) comes out of
	// the smoothing at about a half: sea, or a speck one cell wide. So on a coarse sheet (the world's own) a mound is
	// raised for any province of a small island (itself and the provinces it borders by land, taken together, too
	// small for the sheet) whose chief town would not stand on land once the shore is smoothed: under its town, where
	// the plate and the pieces are laid. Which provinces were raised is kept (Raised), for the click on the speck.
	// (Only with the far side on: with it off the wider chart's own three, the Azores, Curacao and Martinique, stay as
	// they were, and nothing on the table changes.)
	Raised.Reset();
	const bool bCoarseSheet = Data.bFar && Cell >= 3.0;
	TArray<double> IslandArea; // the land a province stands on: its own and its neighbours' by land, right through
	if (bCoarseSheet)
	{
		TArray<int32> Root;
		Root.SetNumUninitialized(Data.Regions.Num());
		for (int32 K = 0; K < Root.Num(); ++K)
		{
			Root[K] = K;
		}
		auto Find = [&Root](int32 K)
		{
			while (Root[K] != K)
			{
				Root[K] = Root[Root[K]];
				K = Root[K];
			}
			return K;
		};
		for (int32 K = 0; K < Data.Regions.Num(); ++K)
		{
			for (int32 Other : Data.Regions[K].Neighbors)
			{
				if (Data.Regions.IsValidIndex(Other))
				{
					Root[Find(K)] = Find(Other);
				}
			}
		}
		TArray<double> Sum;
		Sum.SetNumZeroed(Data.Regions.Num());
		for (int32 K = 0; K < Data.Regions.Num(); ++K)
		{
			Sum[Find(K)] += Data.Regions[K].Area;
		}
		IslandArea.SetNumUninitialized(Data.Regions.Num());
		for (int32 K = 0; K < Data.Regions.Num(); ++K)
		{
			IslandArea[K] = Sum[Find(K)];
		}
	}
	// (the cover as step 4's smoothing would leave it at a place: the grid point nearest it and the eight round it)
	auto Smoothed = [&](const FVector2D& P) -> float
	{
		const int32 I = FMath::Clamp(FMath::RoundToInt32((P.X - OriginX) / Cell), 0, NX - 1);
		const int32 J = FMath::Clamp(FMath::RoundToInt32((P.Y - OriginY) / Cell), 0, NY - 1);
		float Sum = 0.0f;
		for (int32 DJ = -1; DJ <= 1; ++DJ)
		{
			for (int32 DI = -1; DI <= 1; ++DI)
			{
				Sum += Coverage[Index(FMath::Clamp(I + DI, 0, NX - 1), FMath::Clamp(J + DJ, 0, NY - 1))];
			}
		}
		return Sum / 9.0f;
	};
	// (Every mound is settled on the sheet as the chart left it, before any is raised: one island's mound must not hide
	// that its neighbour is lost too.)
	struct FMound
	{
		int32 Id;
		FVector2D Middle;
		double Radius;
	};
	TArray<FMound> Mounds;
	const double Lost = 2.2 * Cell; // (a round island of less than this radius is too small for the sheet)
	for (int32 K = 0; K < Data.Regions.Num(); ++K)
	{
		const FCampaignRegion& R = Data.Regions[K];
		if (R.Area <= 0.0)
		{
			continue;
		}
		const double Round = FMath::Sqrt(R.Area / UE_DOUBLE_PI);
		const bool bSmall = R.Area <= 40.0;
		const bool bIslet = R.bIslet && Round < Lost;
		const bool bIsland = bCoarseSheet && Round < Lost && FMath::Sqrt(IslandArea[K] / UE_DOUBLE_PI) < Lost;
		if (!bSmall && !bIslet && !bIsland)
		{
			continue;
		}
		const bool bRound = Data.bWorld && Data.WorldWidth > 0.0;
		for (int32 Turn = bRound ? -1 : 0; Turn <= (bRound ? 1 : 0); ++Turn)
		{
			const FVector2D Seed(R.Center.X + Turn * Data.WorldWidth, R.Center.Y);
			// (six tenths, where the shore is at a half: an island the smoothing leaves at the very edge of land shows
			// as one cell or none, by where it falls between the grid's points)
			const bool bSunk = bIsland && !bIslet && Seed.X >= OriginX && Seed.X <= OriginX + ExtentX && Seed.Y >= OriginY && Seed.Y <= OriginY + ExtentY
				&& Smoothed(Seed) < 0.6f;
			if (!bSmall && !bIslet && !bSunk)
			{
				continue;
			}
			const double Radius = FMath::Max(bIslet || bSunk ? Lost : 2.6, Round + 1.4);
			const FVector2D Middle = bSunk ? Seed : FVector2D(R.Centroid.X + Turn * Data.WorldWidth, R.Centroid.Y);
			if (Middle.X + Radius < OriginX || Middle.X - Radius > OriginX + ExtentX || Middle.Y + Radius < OriginY || Middle.Y - Radius > OriginY + ExtentY)
			{
				continue;
			}
			Mounds.Add(FMound{ R.Id, Middle, Radius });
			if (bIslet || bSunk)
			{
				Raised.Add(R.Id);
			}
		}
	}
	if (bCoarseSheet && Raised.Num() > 0)
	{
		// (for the Mac's log: 43 on the whole world's chart, 21 of them the flagged islets)
		UE_LOG(LogTheater, Log, TEXT("Terrain: %d provinces too small for a sheet of %.1f units a cell stand on mounds of their own"), Raised.Num(), Cell);
	}
	TMap<int32, float> Claimed; // (the sea a mound has taken, and how firmly: where two mounds meet, Pearl Harbor's and Honolulu's, each keeps the side nearer its own middle)
	for (const FMound& Each : Mounds)
	{
		const FVector2D Middle = Each.Middle;
		const double Radius = Each.Radius;
		const int32 I0 = FMath::Max(FMath::FloorToInt32((Middle.X - OriginX - Radius) / Cell), 0);
		const int32 I1 = FMath::Min(FMath::CeilToInt32((Middle.X - OriginX + Radius) / Cell), NX - 1);
		const int32 J0 = FMath::Max(FMath::FloorToInt32((Middle.Y - OriginY - Radius) / Cell), 0);
		const int32 J1 = FMath::Min(FMath::CeilToInt32((Middle.Y - OriginY + Radius) / Cell), NY - 1);
		for (int32 J = J0; J <= J1; ++J)
		{
			for (int32 I = I0; I <= I1; ++I)
			{
				const double D = FVector2D::Distance(PointAt(I, J), Middle);
				const float Mound = 1.0f - FMath::SmoothStep(static_cast<float>(Radius * 0.55), static_cast<float>(Radius), static_cast<float>(D));
				const int32 Idx = Index(I, J);
				const bool bRaises = Mound > Coverage[Idx];
				if (Mound > 0.3f)
				{
					const float* Held = bCoarseSheet ? Claimed.Find(Idx) : nullptr;
					if ((bRaises && Region[Idx] < 0) || (Held && Mound > *Held))
					{
						Region[Idx] = static_cast<int16>(Each.Id);
						if (bCoarseSheet)
						{
							Claimed.Add(Idx, Mound);
						}
					}
				}
				if (bRaises)
				{
					Coverage[Idx] = Mound;
				}
			}
		}
	}

	// 4. Smooth the shoreline a little, then measure how far every point is
	// from it: outward over the sea and inward over the land.
	Smooth(Coverage, NX, NY, 1, 1);
	{
		TArray<float> FromSea, FromLand;
		FromSea.Init(1.0e6f, Count);
		FromLand.Init(1.0e6f, Count);
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			(Coverage[Idx] >= 0.5f ? FromLand : FromSea)[Idx] = 0.0f;
		}
		SpreadDistance(FromSea); // for land points: cells to the nearest water
		SpreadDistance(FromLand); // for sea points: cells to the nearest land
		ShoreDistance.SetNumUninitialized(Count);
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			// The shoreline itself runs between a land point and its sea neighbour, about half a cell from each.
			ShoreDistance[Idx] = Coverage[Idx] >= 0.5f
				? static_cast<float>((FromSea[Idx] - 0.5f) * Cell)
				: static_cast<float>(-(FromLand[Idx] - 0.5f) * Cell);
		}
	}

	// 5. How rough the country is, spread across region boundaries so that
	// mountains rise out of the plain instead of stopping at a line.
	Roughness.SetNumUninitialized(Count);
	TArray<float> RegionRelief;
	RegionRelief.SetNum(Data.Regions.Num());
	for (const FCampaignRegion& R : Data.Regions)
	{
		RegionRelief[R.Id] = ReliefFor(R.Terrain);
	}
	for (int32 Idx = 0; Idx < Count; ++Idx)
	{
		const int16 Id = Region[Idx];
		Roughness[Idx] = Id >= 0 ? RegionRelief[Id] : (Id == UnclaimedLand ? 0.6f : 0.0f);
	}
	Smooth(Roughness, NX, NY, FMath::RoundToInt32(10.0 / Cell), 2);

	// 6. Heights.
	Height.SetNumUninitialized(Count);
	for (int32 J = 0; J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			const int32 Idx = Index(I, J);
			const float C = Coverage[Idx];
			float H;
			if (C >= 0.5f && HasElevation())
			{
				// The real ground. Heights are raised the way a relief map raises them: low hills more than
				// in proportion, so that they can be seen at all, and the great ranges less, so that they
				// do not tower over the pieces. 2,500 metres stands about five and a half map units high.
				const FVector2D P = PointAt(I, J);
				float Metres = FMath::Max(MetresAt(P.X, P.Y), 0.0f);
				if (Cell > 2.5)
				{
					// (a coarse sheet's point stands for the ground round it, not for the one spot it falls on)
					const double Third = Cell / 3.0;
					for (const FVector2D& Tap : { FVector2D(-Third, 0.0), FVector2D(Third, 0.0), FVector2D(0.0, -Third), FVector2D(0.0, Third) })
					{
						Metres += FMath::Max(MetresAt(P.X + Tap.X, P.Y + Tap.Y), 0.0f);
					}
					Metres /= 5.0f;
				}
				const float Lift = 5.6f * FMath::Pow(Metres / 2500.0f, 0.78f);
				// A little tooth on the slopes, more of it the higher the country, so they do not look moulded in glass.
				const float Tooth = (0.05f + 0.045f * Lift) * Fbm(P * 0.23, 3);
				H = ShelfHeight * FMath::SmoothStep(0.5f, 0.92f, C)
					+ FMath::Max(Lift + Tooth, 0.0f) * FMath::SmoothStep(0.2f, 2.6f, ShoreDistance[Idx]);
			}
			else if (C >= 0.5f)
			{
				H = ShelfHeight * FMath::SmoothStep(0.5f, 0.92f, C);
				const float Fade = FMath::SmoothStep(1.0f, 8.0f, ShoreDistance[Idx]);
				if (Fade > 0.0f)
				{
					const FVector2D P = PointAt(I, J);
					const float Amp = Roughness[Idx];
					const float Rolling = 0.5f + 0.34f * Fbm(P * 0.033, 3) + 0.16f * Fbm(P * 0.12 + FVector2D(40.0, 7.0), 3);
					// Ridges are sharpened so that a range reads as crests and valleys, not as a dome.
					const float Ridged = 0.12f + 0.88f * FMath::Pow(RidgedFbm(P * 0.058, 5), 1.35f);
					const float Mountain = FMath::Clamp((Amp - 0.9f) / 2.6f, 0.0f, 1.0f);
					H += Amp * FMath::Lerp(Rolling, Ridged, Mountain) * Fade;
				}
			}
			else
			{
				H = -SeaDepth * FMath::SmoothStep(0.0f, 1.0f, (0.5f - C) * 2.0f);
			}
			Height[Idx] = H;
		}
	}

	MeasureFrontiers(Data);

	UE_LOG(LogTheater, Log, TEXT("Terrain: %d x %d grid points built in %.2f s"), NX, NY, FPlatformTime::Seconds() - StartTime);
}

void FCampaignTerrain::MeasureFrontiers(const FCampaignMapData& Data)
{
	BorderDistance.Init(1.0e6f, NX * NY);
	// (Speed, 17 November 2026: whose each province is, as a number. The grid was comparing two names a cell, on
	// every sheet of the world, each time one province changed hands.)
	TMap<FString, int32> Numbers;
	TArray<int32> Holder;
	Holder.SetNumUninitialized(Data.Regions.Num());
	{
		const TheaterSpeed::FHoldersRead Reading; // (speed: a fine sheet's thread reads these while ground may change hands)
		for (int32 Each = 0; Each < Data.Regions.Num(); ++Each)
		{
			const int32* Known = Numbers.Find(Data.Regions[Each].Owner);
			Holder[Each] = Known ? *Known : Numbers.Add(Data.Regions[Each].Owner, Numbers.Num());
		}
	}
	auto OwnerOf = [&](int32 Idx) -> int32
	{
		const int16 Id = Region[Idx];
		return Id >= 0 && Holder.IsValidIndex(Id) ? Holder[Id] : -1;
	};
	for (int32 J = 0; J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			const int32 Idx = Index(I, J);
			const int32 Mine = OwnerOf(Idx);
			if (Mine < 0)
			{
				continue;
			}
			const int32 Right = I + 1 < NX ? OwnerOf(Idx + 1) : -1;
			const int32 Down = J + 1 < NY ? OwnerOf(Idx + NX) : -1;
			if (Right >= 0 && Right != Mine)
			{
				BorderDistance[Idx] = 0.0f;
				BorderDistance[Idx + 1] = 0.0f;
			}
			if (Down >= 0 && Down != Mine)
			{
				BorderDistance[Idx] = 0.0f;
				BorderDistance[Idx + NX] = 0.0f;
			}
		}
	}
	SpreadDistance(BorderDistance);
}

void FCampaignTerrain::MeasureFrontiers(const FCampaignMapData& Data, int32 I0, int32 J0, int32 I1, int32 J1)
{
	if (BorderDistance.Num() != NX * NY || NX < 3 || NY < 3)
	{
		MeasureFrontiers(Data);
		return;
	}
	I0 = FMath::Clamp(I0 - 2, 0, NX - 1);
	I1 = FMath::Clamp(I1 + 2, I0, NX - 1);
	J0 = FMath::Clamp(J0 - 2, 0, NY - 1);
	J1 = FMath::Clamp(J1 + 2, J0, NY - 1);
	TMap<FString, int32> Numbers;
	TArray<int32> Holder;
	Holder.SetNumUninitialized(Data.Regions.Num());
	{
		const TheaterSpeed::FHoldersRead Reading; // (speed: a fine sheet's thread reads these while ground may change hands)
		for (int32 Each = 0; Each < Data.Regions.Num(); ++Each)
		{
			const int32* Known = Numbers.Find(Data.Regions[Each].Owner);
			Holder[Each] = Known ? *Known : Numbers.Add(Data.Regions[Each].Owner, Numbers.Num());
		}
	}
	auto OwnerOf = [&](int32 Idx) -> int32
	{
		const int16 Id = Region[Idx];
		return Id >= 0 && Holder.IsValidIndex(Id) ? Holder[Id] : -1;
	};
	// The box's outermost ring keeps what it has, where the grid goes on beyond it: it is the measure of every
	// frontier outside the box, which has not moved. Everything inside the ring is measured afresh.
	const int32 A0 = I0 > 0 ? I0 + 1 : I0, A1 = I1 < NX - 1 ? I1 - 1 : I1, B0 = J0 > 0 ? J0 + 1 : J0, B1 = J1 < NY - 1 ? J1 - 1 : J1;
	if (A1 < A0 || B1 < B0)
	{
		return;
	}
	for (int32 J = B0; J <= B1; ++J)
	{
		for (int32 I = A0; I <= A1; ++I)
		{
			BorderDistance[Index(I, J)] = 1.0e6f;
		}
	}
	auto Inside = [&](int32 I, int32 J) { return I >= A0 && I <= A1 && J >= B0 && J <= B1; };
	for (int32 J = J0; J <= J1; ++J)
	{
		for (int32 I = I0; I <= I1; ++I)
		{
			const int32 Idx = Index(I, J);
			const int32 Mine = OwnerOf(Idx);
			if (Mine < 0)
			{
				continue;
			}
			const int32 Right = I + 1 < NX ? OwnerOf(Idx + 1) : -1;
			const int32 Down = J + 1 < NY ? OwnerOf(Idx + NX) : -1;
			if (Right >= 0 && Right != Mine)
			{
				if (Inside(I, J)) { BorderDistance[Idx] = 0.0f; }
				if (Inside(I + 1, J)) { BorderDistance[Idx + 1] = 0.0f; }
			}
			if (Down >= 0 && Down != Mine)
			{
				if (Inside(I, J)) { BorderDistance[Idx] = 0.0f; }
				if (Inside(I, J + 1)) { BorderDistance[Idx + NX] = 0.0f; }
			}
		}
	}
	const float Straight = 1.0f, Diagonal = 1.4142f;
	for (int32 J = B0; J <= B1; ++J)
	{
		for (int32 I = A0; I <= A1; ++I)
		{
			float& D = BorderDistance[Index(I, J)];
			if (I > 0) D = FMath::Min(D, BorderDistance[Index(I - 1, J)] + Straight);
			if (J > 0) D = FMath::Min(D, BorderDistance[Index(I, J - 1)] + Straight);
			if (I > 0 && J > 0) D = FMath::Min(D, BorderDistance[Index(I - 1, J - 1)] + Diagonal);
			if (I + 1 < NX && J > 0) D = FMath::Min(D, BorderDistance[Index(I + 1, J - 1)] + Diagonal);
		}
	}
	for (int32 J = B1; J >= B0; --J)
	{
		for (int32 I = A1; I >= A0; --I)
		{
			float& D = BorderDistance[Index(I, J)];
			if (I + 1 < NX) D = FMath::Min(D, BorderDistance[Index(I + 1, J)] + Straight);
			if (J + 1 < NY) D = FMath::Min(D, BorderDistance[Index(I, J + 1)] + Straight);
			if (I + 1 < NX && J + 1 < NY) D = FMath::Min(D, BorderDistance[Index(I + 1, J + 1)] + Diagonal);
			if (I > 0 && J + 1 < NY) D = FMath::Min(D, BorderDistance[Index(I - 1, J + 1)] + Diagonal);
		}
	}
}

void FCampaignTerrain::SpreadDistance(TArray<float>& Field) const
{
	const float Straight = 1.0f, Diagonal = 1.4142f;
	for (int32 J = 0; J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			float& D = Field[Index(I, J)];
			if (I > 0) D = FMath::Min(D, Field[Index(I - 1, J)] + Straight);
			if (J > 0) D = FMath::Min(D, Field[Index(I, J - 1)] + Straight);
			if (I > 0 && J > 0) D = FMath::Min(D, Field[Index(I - 1, J - 1)] + Diagonal);
			if (I + 1 < NX && J > 0) D = FMath::Min(D, Field[Index(I + 1, J - 1)] + Diagonal);
		}
	}
	for (int32 J = NY - 1; J >= 0; --J)
	{
		for (int32 I = NX - 1; I >= 0; --I)
		{
			float& D = Field[Index(I, J)];
			if (I + 1 < NX) D = FMath::Min(D, Field[Index(I + 1, J)] + Straight);
			if (J + 1 < NY) D = FMath::Min(D, Field[Index(I, J + 1)] + Straight);
			if (I + 1 < NX && J + 1 < NY) D = FMath::Min(D, Field[Index(I + 1, J + 1)] + Diagonal);
			if (I > 0 && J + 1 < NY) D = FMath::Min(D, Field[Index(I - 1, J + 1)] + Diagonal);
		}
	}
}

FVector2f FCampaignTerrain::GradientAt(int32 I, int32 J) const
{
	const int32 IL = FMath::Max(I - 1, 0), IR = FMath::Min(I + 1, NX - 1);
	const int32 JU = FMath::Max(J - 1, 0), JD = FMath::Min(J + 1, NY - 1);
	const float Dx = (Height[Index(IR, J)] - Height[Index(IL, J)]) / static_cast<float>((IR - IL) * Cell);
	const float Dy = (Height[Index(I, JD)] - Height[Index(I, JU)]) / static_cast<float>((JD - JU) * Cell);
	return FVector2f(Dx, Dy);
}

float FCampaignTerrain::Sample(const TArray<float>& Field, double X, double Y) const
{
	if (Field.Num() == 0)
	{
		return 0.0f;
	}
	const double Gx = FMath::Clamp((X - OriginX) / Cell, 0.0, static_cast<double>(NX - 1));
	const double Gy = FMath::Clamp((Y - OriginY) / Cell, 0.0, static_cast<double>(NY - 1));
	const int32 I0 = FMath::Min(FMath::FloorToInt32(Gx), NX - 2);
	const int32 J0 = FMath::Min(FMath::FloorToInt32(Gy), NY - 2);
	const float Fx = static_cast<float>(Gx - I0);
	const float Fy = static_cast<float>(Gy - J0);
	const float A = Field[Index(I0, J0)], B = Field[Index(I0 + 1, J0)];
	const float C = Field[Index(I0, J0 + 1)], D = Field[Index(I0 + 1, J0 + 1)];
	return FMath::Lerp(FMath::Lerp(A, B, Fx), FMath::Lerp(C, D, Fx), Fy);
}
