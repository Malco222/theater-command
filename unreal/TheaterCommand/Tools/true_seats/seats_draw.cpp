// Stands every shipyard and airfield of a map with the game's own file (Campaign/CampaignTrueSeats.cpp, on the engine's
// stand-ins of Tools/big_works/shim) beside the great works (Campaign/CampaignBigWorks.cpp), and checks what comes out.
//   seats_draw <towns.txt> [heights|- [out.mesh name=slips,airfield ...]]
// towns.txt: towns.py's. heights: as for seats_test. out.mesh: the models of the places named, for a picture: how many
// points and corners, then each point's place, facing, place on the towns' sheet (eight floats) and paint, then the corners.
#include "Campaign/CampaignMapActor.h"
#include "Campaign/MapSeats.h"

#include <chrono>
#include <cstdlib>
#include <fstream>

namespace
{
	struct FShape
	{
		int32 Id = 0;
		double MinX = 1e9, MaxX = -1e9, MinY = 1e9, MaxY = -1e9;
		std::vector<std::pair<double, double>> Ring;
	};
	std::vector<FShape> Shapes;
	std::map<std::pair<int, int>, std::vector<const FShape*>> Squares;
	constexpr double SquareSide = 24.0;
	int32 Checks = 0, Faults = 0;
	void Check(bool bHolds, const std::string& What)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Faults < 40)
			{
				std::printf("  FAULT: %s\n", What.c_str());
			}
		}
	}
	int NX = 0, NY = 0;
	double Cell = 1.5;
	std::vector<float> Heights;
	double HighAt(double X, double Y)
	{
		if (Heights.empty())
		{
			FCampaignMapData None;
			return None.FindRegionAt(X, Y) < 0 ? -0.5 : 1.3 + 0.7 * std::sin(X * 0.11) * std::cos(Y * 0.09) + 0.35 * std::sin(X * 0.31 + Y * 0.23);
		}
		const double GX = std::fmin(std::fmax(X / Cell, 0.0), NX - 1.001), GY = std::fmin(std::fmax(Y / Cell, 0.0), NY - 1.001);
		const int I = static_cast<int>(GX), J = static_cast<int>(GY);
		const double FX = GX - I, FY = GY - J;
		auto H = [](int A, int B) { return static_cast<double>(Heights[static_cast<size_t>(B) * static_cast<size_t>(NX) + static_cast<size_t>(A)]); };
		return (H(I, J) * (1.0 - FX) + H(I + 1, J) * FX) * (1.0 - FY) + (H(I, J + 1) * (1.0 - FX) + H(I + 1, J + 1) * FX) * FY;
	}
}

int32 FCampaignMapData::FindRegionAt(double X, double Y) const
{
	const auto Found = Squares.find({ static_cast<int>(std::floor(X / SquareSide)), static_cast<int>(std::floor(Y / SquareSide)) });
	if (Found == Squares.end())
	{
		return INDEX_NONE;
	}
	for (const FShape* Shape : Found->second)
	{
		bool bIn = false;
		const auto& Ring = Shape->Ring;
		for (size_t I = 0, J = Ring.size() - 1; I < Ring.size(); J = I++)
		{
			if ((Ring[I].second > Y) != (Ring[J].second > Y) && X < (Ring[J].first - Ring[I].first) * (Y - Ring[I].second) / (Ring[J].second - Ring[I].second) + Ring[I].first)
			{
				bIn = !bIn;
			}
		}
		if (bIn)
		{
			return Shape->Id;
		}
	}
	return INDEX_NONE;
}

FVector ACampaignMapActor::ArmySpot(int32 RegionId, int32 Slot, int32, bool*) const
{
	const double Out = RoofsOf.at(RegionId) + 8.0;
	const FVector2D Middle = Data.Regions[RegionId].Center;
	int32 Taken = 0;
	for (const double Bearing : { 20.0, -20.0, 75.0, -75.0, 125.0, -125.0, 180.0, 100.0, -100.0, 150.0, -150.0 })
	{
		const double Rad = FMath::DegreesToRadians(Bearing);
		const FVector2D At = Middle + FVector2D(FMath::Sin(Rad) * Out, -FMath::Cos(Rad) * Out);
		if (Data.FindRegionAt(At.X, At.Y) == RegionId && GroundAt(At.X, At.Y) > 0.0 && Taken++ == Slot)
		{
			return SurfacePoint(At.X, At.Y, 0.0);
		}
	}
	return SurfacePoint(Middle.X, Middle.Y, 0.0);
}

int main(int Count, char** Words)
{
	std::FILE* In = Count > 1 ? std::fopen(Words[1], "r") : nullptr;
	if (!In)
	{
		return 2;
	}
	if (Count > 2 && std::strcmp(Words[2], "-") != 0)
	{
		std::ifstream(std::string(Words[2]) + "/size.txt") >> NX >> NY >> Cell;
		Heights.resize(static_cast<size_t>(NX) * static_cast<size_t>(NY));
		std::ifstream(std::string(Words[2]) + "/height.f32", std::ios::binary).read(reinterpret_cast<char*>(Heights.data()), static_cast<std::streamsize>(Heights.size() * sizeof(float)));
	}
	ACampaignMapActor Table;
	static char Line[1 << 20];
	int32 First = -1; // (the whole world's map goes on from Europe's: its provinces are counted from its own first)
	double Tallest = 0.0, Widest = 0.0;
	while (std::fgets(Line, sizeof Line, In))
	{
		char* At = Line + 1;
		if (Line[0] == 'T')
		{
			FCampaignRegion Region;
			Region.Id = static_cast<int32>(std::strtol(At, &At, 10));
			First = First < 0 ? Region.Id : First;
			Region.Id -= First;
			Region.Factories = static_cast<int32>(std::strtol(At, &At, 10));
			Region.bPort = std::strtol(At, &At, 10) != 0;
			Region.Center.X = std::strtod(At, &At);
			Region.Center.Y = std::strtod(At, &At);
			Table.RoofsOf[Region.Id] = std::strtod(At, &At);
			Region.Name = std::string(At + 1, std::strcspn(At + 1, "\n"));
			Region.Owner = "ANY";
			if (Region.Id != Table.Data.Regions.Num())
			{
				std::printf("the provinces are not in their order\n");
				return 2;
			}
			Table.Data.Regions.Add(Region);
		}
		else if (Line[0] == 'R')
		{
			FShape Shape;
			Shape.Id = static_cast<int32>(std::strtol(At, &At, 10)) - First;
			for (char* Next = nullptr;; At = Next)
			{
				const double X = std::strtod(At, &Next);
				if (Next == At)
				{
					break;
				}
				At = Next;
				const double Y = std::strtod(At, &Next);
				Shape.Ring.emplace_back(X, Y);
				Shape.MinX = std::fmin(Shape.MinX, X);
				Shape.MaxX = std::fmax(Shape.MaxX, X);
				Shape.MinY = std::fmin(Shape.MinY, Y);
				Shape.MaxY = std::fmax(Shape.MaxY, Y);
			}
			Widest = std::fmax(Widest, Shape.MaxX);
			Tallest = std::fmax(Tallest, Shape.MaxY);
			Shapes.push_back(Shape);
		}
		else if (Line[0] == 'V' || Line[0] == 'L')
		{
			double Of[4];
			for (double& Each : Of)
			{
				Each = std::strtod(At, &At);
			}
			if (Line[0] == 'V')
			{
				Table.RiverPaths.Add(TArray<FVector2D>{ FVector2D(Of[0], Of[1]), FVector2D(Of[2], Of[3]) });
				Table.RiverBroad.Add(0.5);
				continue;
			}
			for (const FCampaignRegion& Region : Table.Data.Regions)
			{
				if (Region.Center == FVector2D(Of[0], Of[1]))
				{
					FLandRail Rail;
					Rail.A = Region.Id;
					Rail.At = FVector2D(Of[2], Of[3]);
					Table.Land.Rails.Add(Rail);
				}
			}
		}
	}
	std::fclose(In);
	for (const FShape& Shape : Shapes)
	{
		for (int I = static_cast<int>(std::floor(Shape.MinX / SquareSide)); I <= static_cast<int>(std::floor(Shape.MaxX / SquareSide)); ++I)
		{
			for (int J = static_cast<int>(std::floor(Shape.MinY / SquareSide)); J <= static_cast<int>(std::floor(Shape.MaxY / SquareSide)); ++J)
			{
				Squares[{ I, J }].push_back(&Shape);
			}
		}
	}
	for (FCampaignRegion& Region : Table.Data.Regions)
	{
		for (const FCampaignRegion& Next : Table.Data.Regions)
		{
			if (Next.Id != Region.Id && FVector2D::DistSquared(Next.Center, Region.Center) < 70.0 * 70.0)
			{
				Region.Neighbors.Add(Next.Id);
			}
		}
	}
	Table.GroundGiven = HighAt;
	Table.Data.Nations["ANY"].Color = FColor::FromHex("8C2F39");
	const int32 Everywhere = Table.Data.Regions.Num();
	auto WholeOf = [](const std::string& When, const FMiniatureMesh& Laid)
	{
		bool bCorners = true, bFaces = true, bOnSheet = !Laid.bTrim && (Laid.Trim.Num() == 0 || Laid.Trim.Num() == Laid.Vertices.Num());
		for (int32 K = 0; K + 2 < Laid.Triangles.Num(); K += 3)
		{
			const int32 A = Laid.Triangles[K], B = Laid.Triangles[K + 1], C = Laid.Triangles[K + 2];
			if (!Laid.Vertices.IsValidIndex(A) || !Laid.Vertices.IsValidIndex(B) || !Laid.Vertices.IsValidIndex(C))
			{
				bCorners = false;
				break;
			}
			const FVector Out = FVector::CrossProduct(Laid.Vertices[B] - Laid.Vertices[A], Laid.Vertices[C] - Laid.Vertices[A]);
			bFaces &= FVector::DotProduct(Out, Laid.Normals[A]) <= 1.0e-6;
		}
		for (int32 K = 0; bOnSheet && K < Laid.Trim.Num(); ++K) { bOnSheet = std::isfinite(Laid.Trim[K].X) && Laid.Trim[K].Y >= 0.0 && Laid.Trim[K].Y <= 1.0; }
		bool bSound = true;
		for (int32 K = 0; K < Laid.Vertices.Num(); ++K) { bSound &= std::isfinite(Laid.Vertices[K].X + Laid.Vertices[K].Y + Laid.Vertices[K].Z) && std::fabs(Laid.Normals[K].Size() - 1.0) < 1.0e-6; }
		Check(Laid.Vertices.Num() == Laid.Normals.Num() && Laid.Vertices.Num() == Laid.Colors.Num() && Laid.Triangles.Num() % 3 == 0 && bCorners, When + ": a corner points at no point");
		Check(bFaces, When + ": a face is seen from behind");
		Check(bOnSheet, When + ": a point is off the towns' sheet");
		Check(bSound, When + ": a point is nowhere, or faces nowhere");
	};
	auto Whole = [&Table, &WholeOf](const std::string& When)
	{
		WholeOf(When + " (what stands)", Table.SeatsStand.Laid);
		WholeOf(When + " (the ground)", Table.SeatsLie.Laid);
	};
	// ---- Every province has an airfield, by turns of each size, and every port a shipyard; the factories stand as they do.
	Table.TendBigWorks();
	TArray<FIntVector4> Works;
	Works.SetNum(Everywhere);
	int32 Asked = 0;
	for (int32 Id = 0; Id < Everywhere; ++Id)
	{
		Works[Id].W = 1 + Id % 4;
		Works[Id].Y = Table.Data.Regions[Id].bPort ? 1 + Id % 3 : 0;
		Asked += 1 + (Works[Id].Y > 0 ? 1 : 0);
	}
	const auto Began = std::chrono::steady_clock::now();
	Check(Table.SeatWorks(Works), "the seats were not found");
	const auto Seated = std::chrono::steady_clock::now();
	Table.LastWorks = Works;
	const int32 Stand = Table.StandSeats(Works, true);
	const auto Stood = std::chrono::steady_clock::now();
	std::printf("%d of %d stand, in %d points and %d of their ground; seated in %.0f ms by one thread, stood in %.0f\n", Stand, Asked, Table.SeatsStand.Laid.Vertices.Num(), Table.SeatsLie.Laid.Vertices.Num(), std::chrono::duration<double, std::milli>(Seated - Began).count(), std::chrono::duration<double, std::milli>(Stood - Seated).count());
	Check(Stand > Asked * 0.97, "more than three in a hundred have nowhere to stand");
	Check(!Table.SeatsTurned(), "the seats are not known to be stood");
	Whole("all standing");
	// ---- What is told of them holds: its field is over the ground everywhere, its ground is its own.
	int32 Under = 0, Tried = 0;
	for (const auto& Each : Table.AirfieldLevels.Held)
	{
		const FVector2D Spot = *Table.AirfieldSpots.Find(Each.first), Lie = *Table.AirfieldLie.Find(Each.first);
		const TheaterMapSeats::FWay Way(Lie.X);
		const double Long = TheaterMapSeats::FieldLong(static_cast<int>(Lie.Y)) * 0.5 * TheaterMapSeats::FieldUnit * Each.second.Y, Wide = TheaterMapSeats::FieldWide(static_cast<int>(Lie.Y)) * 0.5 * TheaterMapSeats::FieldUnit * Each.second.Y;
		for (double A = -0.95; A < 1.0; A += 0.19)
		{
			for (double B = -0.95; B < 1.0; B += 0.38)
			{
				const double High = HighAt(Spot.X + Way.AlongX * A * Long + Way.AcrossX * B * Wide, Spot.Y + Way.AlongY * A * Long + Way.AcrossY * B * Wide);
				++Tried;
				Under += High > Each.second.X + 0.02;
			}
		}
		Check(Table.OffSeats(Each.first, Spot) == 0.0, "an airfield's middle is not on its own ground");
		const ACampaignMapActor::FFieldRow Row = Table.FieldRowOf(Each.first);
		Check(Row.Most >= 1 && Row.Scale > 0.6 && Row.Scale <= 1.0 && (Row.Most - 1) * 0.31 * Row.Scale * TheaterMapSeats::FieldUnit < Long, "aircraft past the end of their field");
	}
	std::printf("%d of %d places on the airfields have the ground a hair above their grass\n", Under, Tried);
	Check(Under * 200 < Tried, "a hill comes through more than one place in two hundred on the airfields");
	// ---- Nothing changed: nothing is found or planted again. In the towns' paint, the same places.
	{
		const auto Kept = Table.WorksSeats.Held.size();
		const FVector2D Was = Table.AirfieldSpots.Held.begin()->second;
		const int32 Planted = Table.TreesDue.Num() + Table.SquaresPlanted, Points = Table.SeatsStand.Laid.Vertices.Num();
		UMaterialInterface Painted;
		Table.TownMaterial = &Painted;
		Check(Table.SeatWorks(Works) && Table.WorksSeats.Held.size() == Kept && Table.StandSeats(Works, true) == Stand && Table.AirfieldSpots.Held.begin()->second == Was, "they moved for nothing");
		Check(Planted == Table.TreesDue.Num() + Table.SquaresPlanted && Points == Table.SeatsStand.Laid.Vertices.Num() && Table.SeatsStand.Laid.Trim.Num() == Points, "the painted ones are not the plain ones");
		Whole("painted");
		// (an airfield nobody flies from is built smaller, and stays where it is)
		Table.bAirfieldsKnown = true;
		Table.StandSeats(Works, true);
		Check(Table.AirfieldSpots.Held.begin()->second == Was && std::fabs(Table.AirfieldLevels.Held.begin()->second.Y - 0.62 * Table.WorksSeats.Held.begin()->second.FieldShare) < 1.0e-9, "an empty airfield is not smaller, or it moved");
		Table.bAirfieldsKnown = false;
		Table.StandSeats(Works, false);
		Check(Table.SeatsStand.Laid.Vertices.Num() + Table.SeatsLie.Laid.Vertices.Num() == 0 && Table.SeatGrounds.Num() == 0 && Table.AirfieldLevels.Num() == 0, "taken down, something stands");
	}
	if (Count > 4)
	{
		for (int32 Id = 0; Id < Everywhere; ++Id)
		{
			Works[Id] = FIntVector4();
			for (int K = 4; K < Count; ++K)
			{
				const std::string Word = Words[K];
				const size_t Sign = Word.find('=');
				if (Word.substr(0, Sign) == Table.Data.Regions[Id].Name)
				{
					Works[Id].Y = std::atoi(Word.c_str() + Sign + 1);
					Works[Id].W = std::atoi(Word.c_str() + Word.find(',') + 1);
				}
			}
		}
		Table.SeatWorks(Works);
		Table.StandSeats(Works, true);
		for (const auto& Each : Table.SeatGrounds)
		{
			std::printf("%s: %.1f,%.1f turned %.0f, %.1f by %.1f\n", Table.Data.Regions[Each.Region].Name.c_str(), Each.Middle.X, Each.Middle.Y, Each.Turn, Each.HalfLong, Each.HalfWide);
		}
		FMiniatureMesh Laid = Table.SeatsStand.Laid;
		for (const int32 Corner : Table.SeatsLie.Laid.Triangles)
		{
			Laid.Triangles.Add(Corner + Laid.Vertices.Num());
		}
		Laid.Vertices.Append(Table.SeatsLie.Laid.Vertices);
		Laid.Normals.Append(Table.SeatsLie.Laid.Normals);
		Laid.Colors.Append(Table.SeatsLie.Laid.Colors);
		Laid.Trim.Append(Table.SeatsLie.Laid.Trim);
		std::ofstream Out(Words[3], std::ios::binary);
		const int32 Sizes[2] = { Laid.Vertices.Num(), Laid.Triangles.Num() };
		Out.write(reinterpret_cast<const char*>(Sizes), sizeof Sizes);
		for (int32 K = 0; K < Laid.Vertices.Num(); ++K)
		{
			const FVector &At = Laid.Vertices[K], &Facing = Laid.Normals[K];
			const float Of[8] = { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z), static_cast<float>(Facing.X), static_cast<float>(Facing.Y), static_cast<float>(Facing.Z), static_cast<float>(Laid.Trim[K].X), static_cast<float>(Laid.Trim[K].Y) };
			const uint8 Ink[4] = { Laid.Colors[K].R, Laid.Colors[K].G, Laid.Colors[K].B, 255 };
			Out.write(reinterpret_cast<const char*>(Of), sizeof Of);
			Out.write(reinterpret_cast<const char*>(Ink), sizeof Ink);
		}
		Out.write(reinterpret_cast<const char*>(Laid.Triangles.data()), static_cast<std::streamsize>(sizeof(int32) * Laid.Triangles.size()));
		std::printf("%d points for %d shipyards and airfields\n", Sizes[0], Table.SeatGrounds.Num());
	}
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
