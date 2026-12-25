// Where the campaign map's quays lie: the game's own Campaign/CampaignQuays.cpp over every port of a map.
//   quays_test <map.txt> <0 Europe's map | 1 the whole world's> [-tell] [heights folder]
// (heights: size.txt and height.f32, Europe's table as the game draws it; without them its chart's own shore)
#include "Campaign/CampaignMapActor.h"
#include "Campaign/MapQuays.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <utility>

namespace
{
	constexpr double SquareSide = 24.0;
	std::vector<std::pair<int32, TArray<FVector2D>>> Provinces;
	std::map<std::pair<int, int>, std::vector<size_t>> Squares;
	std::vector<float> High;
	int HighWide = 0, HighTall = 0;
	double HighCell = 1.0;
	int32 Checks = 0, Faults = 0;
	void Check(bool bHolds, const std::string& What)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("  FAULT: %s\n", What.c_str());
		}
	}
}

bool FCampaignMapData::PointInRing(const TArray<FVector2D>& Ring, double X, double Y)
{
	bool bIn = false;
	for (size_t I = 0, J = Ring.size() - 1; I < Ring.size(); J = I++)
	{
		const FVector2D &A = Ring.data()[I], &B = Ring.data()[J];
		if ((A.Y > Y) != (B.Y > Y) && X < (B.X - A.X) * (Y - A.Y) / (B.Y - A.Y) + A.X)
		{
			bIn = !bIn;
		}
	}
	return bIn;
}

int32 FCampaignMapData::FindRegionAt(double X, double Y) const
{
	const auto Found = Squares.find({ static_cast<int>(std::floor(X / SquareSide)), static_cast<int>(std::floor(Y / SquareSide)) });
	if (Found != Squares.end())
	{
		for (const size_t Which : Found->second)
		{
			if (PointInRing(Provinces[Which].second, X, Y))
			{
				return Provinces[Which].first;
			}
		}
	}
	return INDEX_NONE;
}

float ACampaignMapActor::GroundAt(double X, double Y) const
{
	if (High.empty() || X < 0.0 || Y < 0.0 || X > Data.Width || Y > Data.Height)
	{
		return ChartSeaAt(FVector2D(X, Y)) ? -0.5f : 0.6f;
	}
	const double I = std::clamp(X / HighCell, 0.0, HighWide - 1.001), J = std::clamp(Y / HighCell, 0.0, HighTall - 1.001);
	const int I0 = static_cast<int>(I), J0 = static_cast<int>(J);
	auto At = [](int Col, int Row) { return static_cast<double>(High[static_cast<size_t>(Row * HighWide + Col)]); };
	const double A = At(I0, J0) + (At(I0 + 1, J0) - At(I0, J0)) * (I - I0), B = At(I0, J0 + 1) + (At(I0 + 1, J0 + 1) - At(I0, J0 + 1)) * (I - I0);
	return static_cast<float>(A + (B - A) * (J - J0));
}

int main(int Count, char** Words)
{
	std::ifstream In(Count > 2 ? Words[1] : "");
	if (!In)
	{
		return 2;
	}
	bool bTell = false;
	for (int Word = 3; Word < Count; ++Word)
	{
		if (!std::strcmp(Words[Word], "-tell"))
		{
			bTell = true;
			continue;
		}
		const std::string Folder = Words[Word];
		std::ifstream Size(Folder + "/size.txt"), Bytes(Folder + "/height.f32", std::ios::binary);
		Size >> HighWide >> HighTall >> HighCell;
		High.resize(static_cast<size_t>(HighWide * HighTall));
		Bytes.read(reinterpret_cast<char*>(High.data()), static_cast<std::streamsize>(High.size() * sizeof(float)));
		if (!Size || !Bytes)
		{
			return 2;
		}
	}
	ACampaignMapActor Table;
	Table.Data.bWorld = std::atoi(Words[2]) != 0;
	Table.Data.Width = 1491.0; // (Europe's frame: what lies outside it is the wider chart's)
	Table.Data.Height = 1712.0;
	struct FPort
	{
		int32 Id;
		double Radius;
		std::string Name;
	};
	std::vector<FPort> Ports;
	for (std::string Line; std::getline(In, Line);)
	{
		const char* At = Line.c_str() + 1;
		auto Number = [&At]()
		{
			char* End = nullptr;
			const double Read = std::strtod(At, &End);
			At = End;
			return Read;
		};
		if (Line[0] == 'T')
		{
			const int32 Id = static_cast<int32>(Number());
			Number();
			const bool bPort = Number() != 0.0;
			const double X = Number(), Y = Number(), Radius = Number();
			while (Table.Data.Regions.Num() <= Id)
			{
				Table.Data.Regions.Add({});
			}
			Table.Data.Regions[Id].Center = FVector2D(X, Y);
			if (bPort)
			{
				Ports.push_back({ Id, Radius, At + 1 });
			}
			continue;
		}
		const int32 Id = Line[0] == 'R' ? static_cast<int32>(Number()) : 0;
		TArray<FVector2D> Points;
		while (*At == ' ')
		{
			const double X = Number(), Y = Number();
			Points.Add(FVector2D(X, Y));
		}
		if (Line[0] == 'C')
		{
			Table.Data.Land.Add(Points);
		}
		else if (Line[0] == 'R')
		{
			FVector2D Low(1e9, 1e9), Top(-1e9, -1e9);
			for (const FVector2D& P : Points)
			{
				Low = FVector2D(std::fmin(Low.X, P.X), std::fmin(Low.Y, P.Y));
				Top = FVector2D(std::fmax(Top.X, P.X), std::fmax(Top.Y, P.Y));
			}
			for (int I = static_cast<int>(std::floor(Low.X / SquareSide)); I <= static_cast<int>(std::floor(Top.X / SquareSide)); ++I)
			{
				for (int J = static_cast<int>(std::floor(Low.Y / SquareSide)); J <= static_cast<int>(std::floor(Top.Y / SquareSide)); ++J)
				{
					Squares[{ I, J }].push_back(Provinces.size());
				}
			}
			Provinces.emplace_back(Id, Points);
		}
	}
	auto IsWet = [&Table](double X, double Y) { return Table.GroundAt(X, Y) <= 0.0f; };
	int32 With[2] = {}, Beached[2] = {}, Unbacked[2] = {}, Left = 0, Moved = 0, Kept = 0;
	double Farthest = 0.0, Millis = 0.0;
	std::string FarthestName;
	constexpr double Size = 2.1; // (a house-unit of a town, in map units)
	for (const FPort& Port : Ports)
	{
		// ---- The old rule, as ACampaignMapActor::FillTownSite has it.
		const FVector2D Middle = Table.Data.Regions[Port.Id].Center;
		bool bWas = false;
		FVector2D Was = FVector2D::ZeroVector;
		double WasFaced = 0.0, Nearest = Port.Radius + 16.0;
		for (double Bearing = 0.0; Bearing < 360.0; Bearing += 10.0)
		{
			const FVector2D Way(std::sin(Bearing * PI / 180.0), -std::cos(Bearing * PI / 180.0));
			for (double Out = 1.5; Out < Nearest; Out += 0.5)
			{
				if (IsWet(Middle.X + Way.X * Out, Middle.Y + Way.Y * Out))
				{
					if (IsWet(Middle.X + Way.X * (Out + 3.0), Middle.Y + Way.Y * (Out + 3.0)) && Out > 2.5)
					{
						Nearest = Out;
						bWas = true;
						Was = Middle + Way * (Out - 0.25);
						WasFaced = Bearing;
					}
					break;
				}
			}
		}
		FVector2D Quay = Was;
		double Faces = WasFaced;
		int32 Ships = -1;
		const auto Began = std::chrono::steady_clock::now();
		const bool bHas = Table.SeatQuay(Port.Id, Port.Radius + 16.0, Size, bWas, Quay, Faces, Ships);
		Millis += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		Check(bHas || !bWas, Port.Name + " has lost its quay");
		double Backed[2] = {};
		int32 Floating[2] = {};
		for (int32 Now = 0; Now < 2; ++Now)
		{
			if (Now ? !bHas : !bWas)
			{
				continue;
			}
			const TheaterMapQuays::FFrame Frame(Now ? Quay.X : Was.X, Now ? Quay.Y : Was.Y, Now ? Faces : WasFaced, Size);
			++With[Now];
			Backed[Now] = TheaterMapQuays::Ashore(Frame, IsWet);
			Unbacked[Now] += Backed[Now] < 0.6 ? 1 : 0;
			for (int32 Ship = 0; Ship < 2; ++Ship)
			{
				const bool bFloats = TheaterMapQuays::Floats(Frame, Ship, IsWet);
				Floating[Now] += bFloats ? 1 : 0;
				const bool bBuilt = !Now || (Ships & (1 << Ship)) != 0;
				Beached[Now] += bBuilt && !bFloats ? 1 : 0;
				Left += bBuilt ? 0 : 1;
				Check(!Now || bBuilt == bFloats, Port.Name + ": a ship lies on the beach, or one that floats is left out");
			}
		}
		if (!bHas)
		{
			if (bTell) { std::printf("  %s: no shore in reach\n", Port.Name.c_str()); }
			continue;
		}
		const double Off = bWas ? FVector2D::Distance(Was, Quay) : 0.0;
		if (Off > Farthest)
		{
			Farthest = Off;
			FarthestName = Port.Name;
		}
		const bool bSame = bWas && Quay == Was && Faces == WasFaced;
		(bSame ? Kept : Moved) += 1;
		Check(!(bWas && Floating[0] == 2 && Backed[0] >= 0.75) || bSame, Port.Name + ": it stood right and was moved");
		Check(FVector2D::Distance(Quay, Middle) < Port.Radius + 16.6, Port.Name + ": out of the town's reach");
		if (bTell && !bSame)
		{
			std::printf("  %s: %d of 2 afloat, now %d; %.0f %% of its back on land, now %.0f %%; moved %.1f, turned %.0f\n", Port.Name.c_str(), Floating[0], Floating[1], Backed[0] * 100.0, Backed[1] * 100.0, Off, std::remainder(Faces - WasFaced, 360.0));
		}
	}
	std::printf("%zu ports: %d had a quay, now %d; ships on the beach %d, now %d (%d left out); quays with less than 60 %% of their back on land %d, now %d; %d as they were, %d laid anew, the farthest %.1f units off (%s); %.1f ms\n",
		Ports.size(), With[0], With[1], Beached[0], Beached[1], Left, Unbacked[0], Unbacked[1], Kept, Moved, Farthest, FarthestName.c_str(), Millis);
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
