// Where the campaign map's rivers end: the game's own Campaign/CampaignRiverMouths.cpp over every river of a map.
//   mouths_test <rivers.txt> <0 Europe's map | 1 the whole world's> [courses.txt]   (courses.txt: before and after, for draw.py)
#include "Campaign/CampaignMapActor.h"
#include "Campaign/MapRiverMouths.h"

#include <chrono>
#include <fstream>
#include <utility>

namespace
{
	constexpr double SquareSide = 24.0;
	std::vector<TArray<FVector2D>> Provinces;
	std::map<std::pair<int, int>, std::vector<size_t>> Squares;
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
	double OffCourse(const FVector2D& P, const TArray<FVector2D>& Course)
	{
		std::vector<TheaterRiverMouths::FSpot> Points;
		for (const FVector2D& Each : Course) { Points.push_back({ Each.X, Each.Y }); }
		TheaterRiverMouths::FSpot On;
		return TheaterRiverMouths::Nearest(Points, { P.X, P.Y }, On);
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
			if (PointInRing(Provinces[Which], X, Y))
			{
				return static_cast<int32>(Which);
			}
		}
	}
	return INDEX_NONE;
}

int main(int Count, char** Words)
{
	std::FILE* In = Count > 2 ? std::fopen(Words[1], "r") : nullptr;
	if (!In)
	{
		return 2;
	}
	ACampaignMapActor Table;
	Table.Data.bWorld = std::atoi(Words[2]) != 0;
	Table.Data.Width = 1491.0; // (Europe's frame: what lies outside it is the wider chart's)
	Table.Data.Height = 1712.0;
	std::vector<std::pair<FVector2D, std::string>> Towns;
	static char Line[1 << 20];
	while (std::fgets(Line, sizeof Line, In))
	{
		Line[std::strcspn(Line, "\n")] = 0;
		if (Line[0] == 'N')
		{
			FLandRiver River;
			const std::string Both = Line + 2;
			River.Name = Both.substr(0, Both.find('|'));
			River.Into = Both.substr(Both.find('|') + 1);
			Table.Land.Rivers.Add(River);
			continue;
		}
		TArray<FVector2D> Points;
		char* At = Line + 1;
		for (char* End = nullptr;; At = End)
		{
			const double X = std::strtod(At, &End);
			if (End == At || (Line[0] == 'T' && Points.Num() == 1))
			{
				break;
			}
			At = End;
			const double Y = std::strtod(At, &End);
			Points.Add(FVector2D(X, Y));
		}
		if (Line[0] == 'C') { Table.Data.Land.Add(Points); }
		else if (Line[0] == 'V') { Table.Land.Rivers.back().Course = Points; }
		else if (Line[0] == 'T') { Towns.emplace_back(Points[0], At + 1); Table.Data.Regions.Add({ Points[0] }); }
		else if (Line[0] == 'L') { FCampaignLake Lake; Lake.Outline = Points; Table.Data.Lakes.Add(Lake); }
		else if (Line[0] == 'R')
		{
			FVector2D Low(1e9, 1e9), High(-1e9, -1e9);
			for (const FVector2D& P : Points)
			{
				Low = FVector2D(std::fmin(Low.X, P.X), std::fmin(Low.Y, P.Y));
				High = FVector2D(std::fmax(High.X, P.X), std::fmax(High.Y, P.Y));
			}
			for (int I = static_cast<int>(std::floor(Low.X / SquareSide)); I <= static_cast<int>(std::floor(High.X / SquareSide)); ++I)
			{
				for (int J = static_cast<int>(std::floor(Low.Y / SquareSide)); J <= static_cast<int>(std::floor(High.Y / SquareSide)); ++J)
				{
					Squares[{ I, J }].push_back(Provinces.size());
				}
			}
			Provinces.push_back(Points);
		}
	}
	std::fclose(In);
	const TArray<FLandRiver> Was = Table.Land.Rivers;
	const auto Began = std::chrono::steady_clock::now();
	Table.CarryRiversOn();
	std::printf("%d rivers in %.1f ms by one thread\n", Was.Num(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
	// ---- A river ends in water, on the river it runs into, or sinks; and it is the river it was but for its last leg.
	auto Wet = [&Table](const FVector2D& P)
	{
		for (const FCampaignLake& Lake : Table.Data.Lakes) { if (FCampaignMapData::PointInRing(Lake.Outline, P.X, P.Y)) { return true; } }
		return Table.ChartSeaAt(P);
	};
	int32 Dry[2] = {}, Longest = -1;
	double Most = 0.0;
	for (int32 Index = 0; Index < Was.Num(); ++Index)
	{
		const FLandRiver &Before = Was[Index], &Now = Table.Land.Rivers[Index];
		if (Before.Course.Num() < 2)
		{
			continue;
		}
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const TArray<FVector2D>& Course = Way ? Now.Course : Before.Course;
			double Off = 1e9;
			for (int32 Other = 0; Other < Was.Num(); ++Other)
			{
				if (Other != Index && Was[Other].Course.Num() > 1) { Off = std::fmin(Off, OffCourse(Course.Last(), Table.Land.Rivers[Other].Course)); }
			}
			// (beyond Europe a river that ends within thirty units of the one it runs into is carried on as it is laid: BuildWaterways)
			const bool bEnds = Wet(Course.Last()) || Off <= 1.01 || (Table.Data.bWorld && Off <= 30.0 && !Before.Into.IsEmpty() && std::any_of(Was.begin(), Was.end(), [&](const FLandRiver& Each) { return Each.Name == Before.Into; }));
			if (!bEnds && !(Way && Table.RiverSinks[Index]))
			{
				++Dry[Way];
				Check(Way == 0, Now.Name + " still stops on dry land");
			}
		}
		if (Now.Course.Num() != Before.Course.Num() || !(Now.Course.Last() == Before.Course.Last()))
		{
			const bool bRedrawn = Now.Name == "Uruguay";
			for (int32 K = 0; K < Before.Course.Num() - (bRedrawn ? 1 : 0); ++K) { Check(Now.Course[K] == Before.Course[K], Now.Name + " is moved above its last leg"); }
			double Long = 0.0;
			for (int32 K = Before.Course.Num() - (bRedrawn ? 1 : 0); K < Now.Course.Num(); ++K)
			{
				const FVector2D &A = Now.Course[K - 1], &B = Now.Course[K];
				Long += FVector2D::Distance(A, B);
				Check(FVector2D::Distance(A, B) > 0.05 && FVector2D::Distance(A, B) < 14.0, Now.Name + " has a step too long or none");
				for (const auto& Town : Towns)
				{
					TheaterRiverMouths::FSpot On;
					const double Off = TheaterRiverMouths::Nearest({ { A.X, A.Y }, { B.X, B.Y } }, { Town.first.X, Town.first.Y }, On);
					if (Off < 4.0) { std::printf("  (%s now runs %.1f from the middle of %s)\n", Now.Name.c_str(), Off, Town.second.c_str()); }
				}
			}
			if (Long > Most) { Most = Long; Longest = Index; }
			if (bRedrawn)
			{
				int32 Ashore = 0;
				for (int32 K = Before.Course.Num(); K < Now.Course.Num(); ++K) { Ashore += !Table.ChartSeaAt(Now.Course[K]); }
				Check(Ashore == 0, "the Uruguay leaves its own water");
			}
		}
	}
	std::printf("rivers that stop on dry land: %d before, %d now; the longest piece added %.0f units (%s)\n", Dry[0], Dry[1], Most, Longest < 0 ? "none" : Was[Longest].Name.c_str());
	if (Table.Data.bWorld) { Check(std::any_of(Table.Land.Rivers.begin(), Table.Land.Rivers.end(), [](const FLandRiver& Each) { return Each.Name == "Uruguay" && Each.Course.Last().Y > 4218.0; }), "the Uruguay is not in its own water"); }
	Check(std::fabs(TheaterRiverMouths::Sinks(0.0) - 0.16) < 1e-9 && std::fabs(TheaterRiverMouths::Sinks(25.0) - 1.0) < 1e-9, "a river does not sink as it should");
	if (Count > 3)
	{
		std::ofstream Out(Words[3]);
		for (int32 Index = 0; Index < Was.Num(); ++Index)
		{
			for (const TArray<FVector2D>* Course : { &Was[Index].Course, &std::as_const(Table).Land.Rivers[Index].Course })
			{
				Out << Was[Index].Name << '|';
				for (const FVector2D& P : *Course) { Out << P.X << ' ' << P.Y << ' '; }
				Out << '\n';
			}
		}
	}
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
