// Where the great works stand (Campaign/BigWorks.h, the game's own code, no engine): checked over every town with a
// factory of the maps the game plays on. See run.sh.
#include "Campaign/BigWorks.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace
{
	struct FTown
	{
		int Id = 0, Factories = 0;
		double X = 0.0, Y = 0.0, Roofs = 0.0;
		std::string Name;
		std::vector<std::vector<std::pair<double, double>>> Rings;
		double MinX = 1e18, MinY = 1e18, MaxX = -1e18, MaxY = -1e18;
	};
	std::vector<FTown> Towns;
	std::vector<TheaterBigWorks::FLine> Rivers, Rails;
	int Checks = 0, Faults = 0;

	void Check(bool bHolds, const std::string& What)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("FAULT: %s\n", What.c_str());
		}
	}

	bool InRing(const std::vector<std::pair<double, double>>& Ring, double X, double Y)
	{
		bool bIn = false;
		for (size_t I = 0, J = Ring.size() - 1; I < Ring.size(); J = I++)
		{
			if ((Ring[I].second > Y) != (Ring[J].second > Y) && X < (Ring[J].first - Ring[I].first) * (Y - Ring[I].second) / (Ring[J].second - Ring[I].second) + Ring[I].first)
			{
				bIn = !bIn;
			}
		}
		return bIn;
	}

	int RegionAt(double X, double Y)
	{
		for (const FTown& Town : Towns)
		{
			if (X < Town.MinX || X > Town.MaxX || Y < Town.MinY || Y > Town.MaxY)
			{
				continue;
			}
			for (const auto& Ring : Town.Rings)
			{
				if (InRing(Ring, X, Y))
				{
					return Town.Id;
				}
			}
		}
		return -1;
	}

	// The first two places an army takes beside a town (ACampaignMapActor::ArmySpot, its first bearings).
	std::vector<std::pair<double, double>> ArmyPlaces(const FTown& Town)
	{
		std::vector<std::pair<double, double>> Found;
		const double Out = Town.Roofs + 8.0, Apart = 14.6;
		auto Try = [&](double X, double Y) {
			if (Found.size() >= 2 || RegionAt(X, Y) != Town.Id)
			{
				return;
			}
			for (const auto& Taken : Found)
			{
				if (std::hypot(Taken.first - X, Taken.second - Y) < Apart - 0.5)
				{
					return;
				}
			}
			Found.emplace_back(X, Y);
		};
		for (int K = 0; K < 3; ++K)
		{
			Try(Town.X + 0.34 * Out + Apart * K, Town.Y - 0.94 * Out);
		}
		for (int K = 0; K < 3; ++K)
		{
			Try(Town.X - 0.34 * Out - Apart * K, Town.Y - 0.94 * Out);
		}
		for (const double Bearing : { 75.0, -75.0, 125.0, -125.0, 180.0, 100.0, -100.0, 150.0, -150.0 })
		{
			const double Rad = Bearing * 3.14159265358979323846 / 180.0;
			Try(Town.X + std::sin(Rad) * Out, Town.Y - std::cos(Rad) * Out);
		}
		return Found;
	}
}

int main(int Count, char** Words)
{
	using namespace TheaterBigWorks;
	bool bTell = false;
	const char* File = nullptr;
	for (int K = 1; K < Count; ++K)
	{
		if (std::strcmp(Words[K], "-tell") == 0)
		{
			bTell = true;
		}
		else
		{
			File = Words[K];
		}
	}
	// ---- The halls of a yard never touch, and none stands outside it.
	for (int Halls = 1; Halls <= Most; ++Halls)
	{
		for (int Which = 0; Which < Lays; ++Which)
		{
			const FLay Lay = LayAt(Which);
			if (Lay.Rows > 1 && Halls < 3)
			{
				continue;
			}
			const double Wide = HalfWide(Halls, Lay) / (Unit * Lay.Size), Deep = HalfDeep(Lay) / (Unit * Lay.Size);
			for (int A = 0; A < Halls; ++A)
			{
				const FHall One = HallAt(A, Halls, Lay);
				Check(std::fabs(One.East) + 0.5 * HallWide <= Wide && std::fabs(One.North) + 0.5 * YardDeep <= Deep + 1e-9, "a hall of " + std::to_string(Halls) + " stands outside its yard");
				for (int B = A + 1; B < Halls; ++B)
				{
					const FHall Two = HallAt(B, Halls, Lay);
					Check(std::fabs(One.East - Two.East) >= HallWide + 0.15 || std::fabs(One.North - Two.North) >= HallDeep + 0.5, "two halls of " + std::to_string(Halls) + " touch");
				}
			}
		}
	}
	Check(Shown(-1) == 0 && Shown(0) == 0 && Shown(1) == 1 && Shown(6) == 6 && Shown(9) == 6, "the halls shown for a count");
	// ---- The room kept for one more: a yard is never planned for fewer halls than stand, and fewer halls than planned stay inside it, in no more rows.
	Check(Planned(0) == 0 && Planned(1) == 2 && Planned(2) == 3 && Planned(3) == 3 && Planned(9) == Most, "how many halls a yard is laid out for");
	for (int PlannedFor = 1; PlannedFor <= Most; ++PlannedFor)
	{
		for (int Which = 0; Which < Lays; ++Which)
		{
			const FLay Lay = LayAt(Which);
			if (Lay.Rows > 1 && PlannedFor < 3)
			{
				continue;
			}
			for (int Halls = 1; Halls <= PlannedFor; ++Halls)
			{
				const FLay Now{ RowsNow(Halls, PlannedFor, Lay), Lay.Size };
				const std::string What = std::to_string(Halls) + " halls in a yard for " + std::to_string(PlannedFor);
				Check(Now.Rows <= Lay.Rows && (Now.Rows == 1 || Halls >= 3), What + " stand behind one another");
				for (int K = 0; K < Halls; ++K)
				{
					const FHall Hall = HallAt(K, Halls, Now);
					Check((std::fabs(Hall.East) + 0.5 * HallWide) * Unit * Lay.Size <= HalfWide(PlannedFor, Lay) + 0.25 && std::fabs(Hall.North * Unit * Lay.Size) + 0.5 * YardDeep * Unit * Lay.Size <= HalfDeep(Lay) + 1e-9, What + " stand outside it");
				}
			}
		}
	}
	// ---- The smoke: it is born thin, leaves for good, rises, leans one way and grows; an idle works' is thin beside a busy one's.
	for (const bool bIdle : { false, true })
	{
		Check(PuffAt(0.0, bIdle).Thick == 0.0 && PuffAt(1.0, bIdle).Thick == 0.0, "a puff that comes or goes at once");
		for (int K = 1; K <= 100; ++K)
		{
			const FPuff Was = PuffAt((K - 1) / 100.0, bIdle), Is = PuffAt(K / 100.0, bIdle);
			Check(Is.Up > Was.Up && Is.Lee > Was.Lee && Is.Out > Was.Out && Is.Thick >= 0.0 && Is.Thick <= 1.0, "a puff that sinks, turns back or shrinks");
			Check(!bIdle || Is.Thick <= 0.5 * PuffAt(K / 100.0, false).Thick + 0.02, "an idle works that smokes like a busy one");
		}
	}
	Check(Together(1) == 1.0 && Together(4) > Together(2) && Together(0) == 1.0, "one plume for many stacks");
	if (!File)
	{
		std::printf("%d checks, %d faults\n", Checks, Faults);
		return Faults ? 1 : 0;
	}
	// ---- The map's towns, as run.sh writes them: T id factories x y roofs name / R id x y x y ... / V or L x y x y off
	std::FILE* In = std::fopen(File, "r");
	if (!In)
	{
		std::printf("no map %s\n", File);
		return 2;
	}
	static char Line[1 << 20];
	while (std::fgets(Line, sizeof Line, In))
	{
		char* At = Line + 1;
		if (Line[0] == 'T')
		{
			FTown Town;
			Town.Id = static_cast<int>(std::strtol(At, &At, 10));
			Town.Factories = static_cast<int>(std::strtol(At, &At, 10));
			Town.X = std::strtod(At, &At);
			Town.Y = std::strtod(At, &At);
			Town.Roofs = std::strtod(At, &At);
			Town.Name = std::string(At + 1, std::strcspn(At + 1, "\n"));
			Towns.push_back(Town);
		}
		else if (Line[0] == 'R')
		{
			const int Id = static_cast<int>(std::strtol(At, &At, 10));
			for (FTown& Town : Towns)
			{
				if (Town.Id != Id)
				{
					continue;
				}
				Town.Rings.emplace_back();
				for (;;)
				{
					char* Next = nullptr;
					const double X = std::strtod(At, &Next);
					if (Next == At)
					{
						break;
					}
					At = Next;
					const double Y = std::strtod(At, &At);
					Town.Rings.back().emplace_back(X, Y);
					Town.MinX = std::fmin(Town.MinX, X);
					Town.MaxX = std::fmax(Town.MaxX, X);
					Town.MinY = std::fmin(Town.MinY, Y);
					Town.MaxY = std::fmax(Town.MaxY, Y);
				}
			}
		}
		else if (Line[0] == 'V' || Line[0] == 'L')
		{
			FLine Each{};
			Each.FromX = std::strtod(At, &At);
			Each.FromY = std::strtod(At, &At);
			Each.ToX = std::strtod(At, &At);
			Each.ToY = std::strtod(At, &At);
			(Line[0] == 'V' ? Rivers : Rails).push_back(Each);
		}
	}
	std::fclose(In);
	int Works = 0, Free = 0, OnArmy = 0, OnRiver = 0, OnRail = 0, OverBorder = 0, None = 0, Large = 0, BySize[Lays] = {};
	for (const FTown& Town : Towns)
	{
		if (Town.Factories <= 0)
		{
			continue;
		}
		++Works;
		std::vector<FPlace> Places;
		const auto Armies = ArmyPlaces(Town);
		for (size_t K = 0; K < Armies.size(); ++K)
		{
			Places.push_back(FPlace{ Armies[K].first, Armies[K].second, 7.4, K == 0 ? 300.0 : 110.0 });
		}
		// (and the rest that SeatBigWorks keeps a yard off, as far as it is known here: a neighbour's first army, the airfield, the public buildings)
		for (const FTown& Next : Towns)
		{
			if (Next.Id != Town.Id && Next.Roofs > 0.0 && std::hypot(Next.X - Town.X, Next.Y - Town.Y) < 90.0)
			{
				const auto Others = ArmyPlaces(Next);
				if (!Others.empty())
				{
					Places.push_back(FPlace{ Others[0].first, Others[0].second, 7.0, 110.0 });
				}
			}
		}
		const double Field = (Town.Roofs + 10.0) / std::hypot(10.0, 13.0);
		Places.push_back(FPlace{ Town.X - 10.0 * Field, Town.Y + 13.0 * Field, 6.0, 60.0 });
		for (const double East : { 1.0, 8.5, 16.0 })
		{
			for (const double South : { 0.0, 7.2 })
			{
				Places.push_back(FPlace{ Town.X + East, Town.Y + Town.Roofs + 2.4 + South, 3.4, 45.0 });
			}
		}
		std::vector<FLine> Lines;
		for (const FLine& River : Rivers)
		{
			if (LineOff(Town.X, Town.Y, River) < Town.Roofs + 30.0)
			{
				Lines.push_back(FLine{ River.FromX, River.FromY, River.ToX, River.ToY, 1.0, 90.0 });
			}
		}
		const size_t FirstRail = Lines.size();
		for (const FLine& Rail : Rails)
		{
			if (LineOff(Town.X, Town.Y, Rail) < 0.5)
			{
				Lines.push_back(FLine{ Rail.FromX, Rail.FromY, Rail.ToX, Rail.ToY, 0.6, 34.0 });
			}
		}
		const FSpot Spot = Choose(Town.X, Town.Y, Town.Roofs, Planned(Shown(Town.Factories)), Places, Lines, [&Town](double X, double Y) {
			const int Here = RegionAt(X, Y);
			return Here < 0 ? EGround::Sea : Here == Town.Id ? EGround::Own : EGround::Other;
		});
		const double Wide = HalfWide(Planned(Shown(Town.Factories)), Spot.Lay), Deep = HalfDeep(Spot.Lay);
		Check(OffYard(Town.X - Spot.X, Town.Y - Spot.Y, Wide, Deep) >= (Town.Roofs >= 14.0 ? 0.59 : Town.Roofs >= 7.0 ? 0.74 : 1.0) * Town.Roofs, Town.Name + "'s works stand in the heart of the town");
		if (Spot.Cost >= Hopeless)
		{
			++None; // (an island too small for them: the town keeps its own sheds, as before)
			std::printf("%s has no ground for great works\n", Town.Name.c_str());
			continue;
		}
		Large += Town.Factories >= 3 && Spot.Lay.Size < 0.9;
		Free += Spot.Cost < Clear;
		for (int Which = 0; Which < Lays; ++Which)
		{
			BySize[Which] += LayAt(Which).Rows == Spot.Lay.Rows && LayAt(Which).Size == Spot.Lay.Size;
		}
		bool bArmy = false, bRiver = false, bRail = false, bOther = false;
		for (const auto& Army : Armies)
		{
			bArmy |= OffYard(Army.first - Spot.X, Army.second - Spot.Y, Wide, Deep) < 7.0 && &Army == &Armies[0];
		}
		for (double U = -1.0; U <= 1.001; U += 0.1)
		{
			for (double V = -1.0; V <= 1.001; V += 0.1)
			{
				const double X = Spot.X + U * Wide, Y = Spot.Y + V * Deep;
				bOther |= RegionAt(X, Y) != Town.Id;
				for (size_t K = 0; K < Lines.size(); ++K)
				{
					(K < FirstRail ? bRiver : bRail) |= LineOff(X, Y, Lines[K]) < 0.5;
				}
			}
		}
		OnArmy += bArmy;
		OnRiver += bRiver;
		OnRail += bRail;
		OverBorder += bOther;
		if (bTell)
		{
			std::printf("%-24s %d  size %.2f rows %d  at %7.1f %7.1f from town  cost %6.1f%s%s%s%s\n", Town.Name.c_str(), Town.Factories, Spot.Lay.Size, Spot.Lay.Rows, Spot.X - Town.X, Spot.Y - Town.Y, Spot.Cost,
				bArmy ? "  ARMY" : "", bRiver ? "  RIVER" : "", bRail ? "  rail" : "", bOther ? "  border" : "");
		}
	}
	std::printf("%d towns with works: %d on clear ground, %d on the first army's base, %d across a river, %d across a railway, %d partly over their border; sizes", Works, Free, OnArmy, OnRiver, OnRail, OverBorder);
	for (int Which = 0; Which < Lays; ++Which)
	{
		std::printf(" %.2fx%d:%d", LayAt(Which).Size, LayAt(Which).Rows, BySize[Which]);
	}
	std::printf("\n");
	Check(Works > 0, "no town of the map has a factory");
	Check(None * 60 <= Works, "more than one town in sixty has no ground for great works");
	Check(Large * 50 <= Works, "more than one town in fifty has three factories or more at a small size");
	Check(OnArmy * 25 <= Works, "more than one town in twenty-five has its works on the first army's base");
	Check(OnRiver * 12 <= Works, "more than one town in twelve has its works across a river");
	Check(Free * 10 >= Works * 7, "fewer than seven towns in ten have clear ground for their works");
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
