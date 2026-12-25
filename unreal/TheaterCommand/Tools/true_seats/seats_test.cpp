// Where the shipyards and the airfields stand on the campaign map (release 2, tc.Map.TrueSeats): checks Campaign/MapSeats.h,
// the game's own code, with no engine.
//   seats_test                                  the sums by themselves
//   seats_test [-tell] <towns.txt> [heights]    and over every province of a map (run.sh writes it). heights: a folder with
//                                               the table's own ground as it is drawn (size.txt, height.f32);
//                                               without it the hills are made up and the sea is where no province is.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "Campaign/MapSeats.h"

using namespace TheaterMapSeats;

namespace
{
	int Checks = 0, Faults = 0;
	void Check(bool bIs, const std::string& What)
	{
		++Checks;
		if (!bIs)
		{
			++Faults;
			if (Faults < 40)
			{
				std::printf("  FAULT: %s\n", What.c_str());
			}
		}
	}

	struct FTown
	{
		int Id = 0, Factories = 0;
		bool bPort = false;
		double X = 0.0, Y = 0.0, Roofs = 0.0, MinX = 1e9, MaxX = -1e9, MinY = 1e9, MaxY = -1e9;
		std::string Name;
		std::vector<std::vector<std::pair<double, double>>> Rings;
	};
	std::vector<FTown> Towns;
	std::vector<FLine> Rivers, Rails;
	int NX = 0, NY = 0;
	double Cell = 1.5;
	std::vector<float> Heights;

	// (which provinces reach into each square of the map, 24 units a side)
	constexpr double Square = 24.0;
	std::map<std::pair<int, int>, std::vector<const FTown*>> Squares;
	void Sort()
	{
		for (const FTown& Town : Towns)
		{
			for (int I = static_cast<int>(std::floor(Town.MinX / Square)); I <= static_cast<int>(std::floor(Town.MaxX / Square)); ++I)
			{
				for (int J = static_cast<int>(std::floor(Town.MinY / Square)); J <= static_cast<int>(std::floor(Town.MaxY / Square)); ++J)
				{
					Squares[{ I, J }].push_back(&Town);
				}
			}
		}
	}
	int RegionAt(double X, double Y)
	{
		const auto Found = Squares.find({ static_cast<int>(std::floor(X / Square)), static_cast<int>(std::floor(Y / Square)) });
		if (Found == Squares.end())
		{
			return -1;
		}
		for (const FTown* Town : Found->second)
		{
			for (const auto& Ring : Town->Rings)
			{
				bool bIn = false;
				for (size_t K = 0, L = Ring.size() - 1; K < Ring.size(); L = K++)
				{
					const auto &A = Ring[K], &B = Ring[L];
					if ((A.second > Y) != (B.second > Y) && X < (B.first - A.first) * (Y - A.second) / (B.second - A.second) + A.first)
					{
						bIn = !bIn;
					}
				}
				if (bIn)
				{
					return Town->Id;
				}
			}
		}
		return -1;
	}
	double HighAt(double X, double Y)
	{
		if (Heights.empty())
		{
			return RegionAt(X, Y) < 0 ? -0.5 : 1.3 + 0.7 * std::sin(X * 0.11) * std::cos(Y * 0.09) + 0.35 * std::sin(X * 0.31 + Y * 0.23);
		}
		const double GX = std::fmin(std::fmax(X / Cell, 0.0), NX - 1.001), GY = std::fmin(std::fmax(Y / Cell, 0.0), NY - 1.001);
		const int I = static_cast<int>(GX), J = static_cast<int>(GY);
		const double FX = GX - I, FY = GY - J;
		auto H = [](int A, int B) { return static_cast<double>(Heights[static_cast<size_t>(B) * static_cast<size_t>(NX) + static_cast<size_t>(A)]); };
		return (H(I, J) * (1.0 - FX) + H(I + 1, J) * FX) * (1.0 - FY) + (H(I, J + 1) * (1.0 - FX) + H(I + 1, J + 1) * FX) * FY;
	}
	/** (as the map's actor asks it) */
	struct FAsk
	{
		mutable int Asked = 0;
		FGround operator()(double X, double Y) const
		{
			++Asked;
			return FGround{ HighAt(X, Y), 0.0 };
		}
	};
	struct FOwn
	{
		int Id;
		mutable int Asked = 0;
		bool operator()(double X, double Y) const
		{
			++Asked;
			return RegionAt(X, Y) == Id;
		}
	};

	/** The first two places an army stands at, as ArmySpot finds them. */
	std::vector<std::pair<double, double>> ArmyPlaces(const FTown& Town)
	{
		std::vector<std::pair<double, double>> Found;
		const double Out = Town.Roofs + 8.0;
		auto Try = [&](double DX, double DY)
		{
			const double X = Town.X + DX, Y = Town.Y + DY;
			if (Found.size() >= 2 || RegionAt(X, Y) != Town.Id || HighAt(X, Y) <= 0.0)
			{
				return;
			}
			for (const auto& Was : Found)
			{
				if (std::hypot(Was.first - X, Was.second - Y) < 14.1)
				{
					return;
				}
			}
			Found.emplace_back(X, Y);
		};
		for (int K = 0; K < 3; ++K)
		{
			Try(0.34 * Out + 14.6 * K, -0.94 * Out);
		}
		for (int K = 0; K < 3; ++K)
		{
			Try(-0.34 * Out - 14.6 * K, -0.94 * Out);
		}
		for (const double Bearing : { 75.0, -75.0, 125.0, -125.0, 180.0, 100.0, -100.0, 150.0, -150.0 })
		{
			Try(std::sin(Bearing * Pi / 180.0) * Out, -std::cos(Bearing * Pi / 180.0) * Out);
		}
		return Found;
	}

	/** Whether a point lies in an oblong. */
	bool Within(double X, double Y, double MX, double MY, double Turn, double Long, double Wide)
	{
		const FWay Way(Turn);
		const double DX = X - MX, DY = Y - MY;
		return std::fabs(DX * Way.AlongX + DY * Way.AlongY) <= Long && std::fabs(DX * Way.AcrossX + DY * Way.AcrossY) <= Wide;
	}

	void Sums()
	{
		// (the way a thing is turned: 0 is north, 90 east; across it is to its right)
		const FWay North(0.0), East(90.0);
		Check(std::fabs(North.AlongY + 1.0) < 1e-12 && std::fabs(North.AcrossX - 1.0) < 1e-12 && std::fabs(East.AlongX - 1.0) < 1e-12 && std::fabs(East.AcrossY - 1.0) < 1e-12, "a thing's own way");
		// (a line over an oblong, past its end and beside it, whichever way it is turned)
		for (double Turn = 0.0; Turn < 360.0; Turn += 7.0)
		{
			const FWay Way(Turn);
			auto At = [&](double Along, double Across) { return std::make_pair(3.0 + Way.AlongX * Along + Way.AcrossX * Across, 5.0 + Way.AlongY * Along + Way.AcrossY * Across); };
			auto Line = [&](double A, double B, double C, double D) { const auto P = At(A, B), Q = At(C, D); return FLine{ P.first, P.second, Q.first, Q.second, 0.5, 1.0 }; };
			Check(Crosses(3.0, 5.0, Way, 6.0, 3.0, Line(-9.0, 1.0, 9.0, 2.0)) && Crosses(3.0, 5.0, Way, 6.0, 3.0, Line(1.0, 1.0, 2.0, 2.0)) && Crosses(3.0, 5.0, Way, 6.0, 3.0, Line(-9.0, 3.4, 9.0, 3.4)), "a line over an oblong is not seen");
			Check(!Crosses(3.0, 5.0, Way, 6.0, 3.0, Line(-9.0, 3.6, 9.0, 3.6)) && !Crosses(3.0, 5.0, Way, 6.0, 3.0, Line(7.0, 0.0, 12.0, 0.0)), "a line beside an oblong is seen over it");
			// (a straight coast to that side: the yard's slips run square down to it)
			const auto Coast = [&](double X, double Y) { return FGround{ (X - 3.0) * Way.AlongX + (Y - 5.0) * Way.AlongY < 21.0 ? 0.4 : -1.0, 0.0 }; };
			const auto Any = [](double, double) { return true; };
			const FYard Yard = SeatYard(3.0, 5.0, 9.0, {}, {}, {}, Coast, Any);
			const FWay Stands(Yard.Turn);
			Check(Yard.bStands && Stands.AlongX * Way.AlongX + Stands.AlongY * Way.AlongY > 0.985, "slips that run askew to the shore");
			Check(!Coast(Yard.X + Stands.AlongX * YardAhead, Yard.Y + Stands.AlongY * YardAhead).Dry() && Coast(Yard.X - Stands.AlongX * YardBack, Yard.Y - Stands.AlongY * YardBack).Dry(), "a yard that does not stand at the water's edge");
			const FAirfieldSeat Field = SeatField(3.0, 5.0, 9.0, 4, {}, {}, {}, Coast, Any);
			Check(Field.bStands && Field.Wet == 0 && Field.Share == 1.0, "an airfield with no room on an open plain");
		}
		Check(!SeatYard(0.0, 0.0, 9.0, {}, {}, {}, [](double, double) { return FGround{ 1.0, 0.0 }; }, [](double, double) { return true; }).bStands, "a shipyard with no sea");
		// (nothing in the way: the airfield stands where it was always wished, south-west of the town and its long side to it)
		const FAirfieldSeat Plain = SeatField(0.0, 0.0, 9.0, 2, {}, {}, {}, [](double, double) { return FGround{ 1.0, 0.0 }; }, [](double, double) { return true; });
		Check(std::fabs(std::atan2(Plain.X, -Plain.Y) * 180.0 / Pi + 142.43) < 0.1 && std::fabs(Plain.Turn - 307.57) < 1e-9, "the wished place is not taken first");
		// (off an oblong, whichever way either is turned)
		for (double X = -14.0; X <= 14.0; X += 1.0)
		{
			for (double Turn = 0.0; Turn < 180.0; Turn += 15.0)
			{
				const FWay Way(Turn);
				bool bTouch = false;
				for (double A = -1.0; A <= 1.001; A += 0.05)
				{
					for (double B = -1.0; B <= 1.001; B += 0.05)
					{
						bTouch |= std::fabs(X + Way.AlongX * A * 6.0 + Way.AcrossX * B * 3.0) < 4.0 && std::fabs(2.0 + Way.AlongY * A * 6.0 + Way.AcrossY * B * 3.0) < 3.0;
					}
				}
				Check(!bTouch || Taken(X, 2.0, Way, 6.0, 3.0, {}, { FBlock{ 0.0, 0.0, 4.0, 3.0, 100.0 } }, {}, 1e9) >= 40.0, "an oblong over another is not seen");
			}
		}
	}
}

int main(int Count, char** Args)
{
	bool bTell = false;
	const char *File = nullptr, *Folder = nullptr;
	for (int K = 1; K < Count; ++K)
	{
		if (std::string(Args[K]) == "-tell")
		{
			bTell = true;
		}
		else
		{
			(File ? Folder : File) = Args[K];
		}
	}
	Sums();
	if (!File)
	{
		std::printf("%d checks, %d faults\n", Checks, Faults);
		return Faults ? 1 : 0;
	}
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
			Town.bPort = std::strtol(At, &At, 10) != 0;
			Town.X = std::strtod(At, &At);
			Town.Y = std::strtod(At, &At);
			Town.Roofs = std::strtod(At, &At);
			Town.Name = std::string(At + 1, std::strcspn(At + 1, "\n"));
			Towns.push_back(Town);
		}
		else if (Line[0] == 'R')
		{
			const int Id = static_cast<int>(std::strtol(At, &At, 10));
			FTown& Town = Towns.back();
			if (Town.Id != Id)
			{
				std::printf("a ring that is no town's\n");
				return 2;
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
	Sort();
	if (Folder)
	{
		std::ifstream(std::string(Folder) + "/size.txt") >> NX >> NY >> Cell;
		Heights.resize(static_cast<size_t>(NX) * static_cast<size_t>(NY));
		std::ifstream(std::string(Folder) + "/height.f32", std::ios::binary).read(reinterpret_cast<char*>(Heights.data()), static_cast<std::streamsize>(Heights.size() * sizeof(float)));
	}
	int Fields = 0, NoRoom = 0, Wet = 0, OldWet = 0, Small = 0, Moved = 0, OnYard = 0, OnWorks = 0, OnArmy = 0, OnRiver = 0, OnRail = 0, Foreign = 0, Steep = 0, OldSteep = 0;
	int Ports = 0, Shores = 0, YardLand = 0, YardOnWorks = 0, YardOnTown = 0;
	long AskedYard = 0, OwnYard = 0, AskedField = 0, OwnField = 0, Most = 0;
	double Banks = 0.0;
	for (const FTown& Town : Towns)
	{
		std::vector<FPlace> Places;
		const auto Armies = ArmyPlaces(Town);
		for (size_t K = 0; K < Armies.size(); ++K)
		{
			Places.push_back(FPlace{ Armies[K].first, Armies[K].second, 7.0, K == 0 ? 220.0 : 60.0 });
		}
		if (!Armies.empty())
		{
			Places.push_back(TheaterBigWorks::BehindFlag(Armies[0].first, Armies[0].second));
		}
		for (const FTown& Next : Towns)
		{
			if (Next.Id != Town.Id && std::hypot(Next.X - Town.X, Next.Y - Town.Y) < 90.0)
			{
				const auto Others = ArmyPlaces(Next);
				if (!Others.empty())
				{
					Places.push_back(FPlace{ Others[0].first, Others[0].second, 6.6, 90.0 });
				}
				Places.push_back(FPlace{ Next.X, Next.Y, Next.Roofs + 1.0, 200.0 });
			}
		}
		std::vector<FLine> Lines;
		for (const FLine& River : Rivers)
		{
			if (TheaterBigWorks::LineOff(Town.X, Town.Y, River) < Town.Roofs + 50.0)
			{
				Lines.push_back(FLine{ River.FromX, River.FromY, River.ToX, River.ToY, 0.9, 90.0 });
			}
		}
		const size_t FirstRail = Lines.size();
		for (const FLine& Rail : Rails)
		{
			if (TheaterBigWorks::LineOff(Town.X, Town.Y, Rail) < Town.Roofs + 50.0)
			{
				Lines.push_back(FLine{ Rail.FromX, Rail.FromY, Rail.ToX, Rail.ToY, 0.6, 45.0 });
			}
		}
		const FAsk Ask;
		const FOwn Own{ Town.Id };
		// (the factories first, as the game seats them)
		std::vector<FBlock> Blocks;
		if (Town.Factories > 0)
		{
			const int Halls = TheaterBigWorks::Planned(TheaterBigWorks::Shown(Town.Factories));
			std::vector<FPlace> Kept = Places;
			const double Out = (Town.Roofs + 10.0) / std::hypot(10.0, 13.0);
			Kept.push_back(FPlace{ Town.X - 10.0 * Out, Town.Y + 13.0 * Out, 6.0, 60.0 });
			const TheaterBigWorks::FSpot Works = TheaterBigWorks::Choose(Town.X, Town.Y, Town.Roofs, Halls, Kept, Lines, [&](double X, double Y) {
				const FGround Here = Ask(X, Y);
				return !Here.Dry() ? TheaterBigWorks::EGround::Sea : Own(X, Y) ? TheaterBigWorks::EGround::Own : TheaterBigWorks::EGround::Other;
			});
			if (Works.Cost < TheaterBigWorks::Hopeless)
			{
				Blocks.push_back(FBlock{ Works.X, Works.Y, TheaterBigWorks::HalfWide(Halls, Works.Lay), TheaterBigWorks::HalfDeep(Works.Lay), 120.0 });
			}
		}
		FYard Yard;
		Ask.Asked = Own.Asked = 0;
		if (Town.bPort)
		{
			++Ports;
			std::vector<FLine> Near = Lines;
			for (size_t K = 0; K < FirstRail; ++K)
			{
				Near[K].Cost = 30.0; // (a yard may lie by a river's mouth)
			}
			Yard = SeatYard(Town.X, Town.Y, Town.Roofs, Places, Blocks, Near, Ask, Own);
			Shores += Yard.bStands;
			if (!Yard.bStands && bTell)
			{
				std::printf("%-22s a port with no shore in reach\n", Town.Name.c_str());
			}
			if (Yard.bStands)
			{
				const FWay Way(Yard.Turn);
				const bool bInWater = !Ask(Yard.X + Way.AlongX * YardAhead, Yard.Y + Way.AlongY * YardAhead).Dry();
				const bool bShed = Ask(Yard.X - Way.AlongX * 0.85 * YardBack, Yard.Y - Way.AlongY * 0.85 * YardBack).Dry();
				YardLand += !bInWater || !bShed;
				YardOnTown += std::hypot(Yard.X - Way.AlongX * 0.6 * YardBack - Town.X, Yard.Y - Way.AlongY * 0.6 * YardBack - Town.Y) < Town.Roofs - 1.0;
				bool bWorks = false;
				for (double A = -1.0; A <= 1.001; A += 0.25)
				{
					for (double B = -1.0; B <= 1.001; B += 0.25)
					{
						const double X = Yard.X + Way.AlongX * (A < 0.0 ? A * YardBack : A * YardAhead) + Way.AcrossX * B * YardHalfWide, Y = Yard.Y + Way.AlongY * (A < 0.0 ? A * YardBack : A * YardAhead) + Way.AcrossY * B * YardHalfWide;
						bWorks |= !Blocks.empty() && TheaterBigWorks::OffYard(X - Blocks[0].X, Y - Blocks[0].Y, Blocks[0].Wide, Blocks[0].Deep) <= 0.0;
					}
				}
				YardOnWorks += bWorks;
				if (bTell)
				{
					std::printf("%-22s SHIPYARD at %6.1f %6.1f (%.1f from the town, roofs %.1f) turned %4.0f, cost %6.1f, ground %.2f over %.2f%s%s%s\n", Town.Name.c_str(), Yard.X - Town.X, Yard.Y - Town.Y, std::hypot(Yard.X - Town.X, Yard.Y - Town.Y), Town.Roofs, Yard.Turn, Yard.Cost, Yard.Base, Yard.Foot, bInWater ? "" : "  DRY SLIP", bShed ? "" : "  WET SHED", bWorks ? "  ON THE WORKS" : "");
				}
				Lines.push_back(FLine{ Yard.X - Way.AlongX * YardBack, Yard.Y - Way.AlongY * YardBack, Yard.X + Way.AlongX * YardAhead, Yard.Y + Way.AlongY * YardAhead, YardHalfWide + 0.6, 150.0 });
			}
		}
		AskedYard += Ask.Asked;
		OwnYard += Own.Asked;
		for (const int Size : { 2, 4 })
		{
			++Fields;
			Ask.Asked = Own.Asked = 0;
			const FAirfieldSeat Field = SeatField(Town.X, Town.Y, Town.Roofs, Size, Places, Blocks, Lines, Ask, Own);
			AskedField += Ask.Asked;
			OwnField += Own.Asked;
			Most = std::max(Most, static_cast<long>(Ask.Asked));
			if (!Field.bStands)
			{
				++NoRoom;
				if (bTell)
				{
					std::printf("%-22s has no room for an airfield\n", Town.Name.c_str());
				}
				continue;
			}
			const FWay Way(Field.Turn);
			const double Long = FieldHalfLong(Size) * Field.Share, Wide = FieldHalfWide(Size) * Field.Share;
			// (looked at three times as closely as it was seated)
			int Water = 0, Tried = 0, Works = 0, Slips = 0, Army = 0, River = 0, Rail = 0, Others = 0;
			double High = -1e9, Low = 1e9;
			for (double A = -1.0; A <= 1.001; A += 0.1)
			{
				for (double B = -1.0; B <= 1.001; B += 0.1)
				{
					if (std::pow(std::fabs(A), 3.6) + std::pow(std::fabs(B), 3.6) > 1.0)
					{
						continue;
					}
					const double X = Field.X + Way.AlongX * A * Long + Way.AcrossX * B * Wide, Y = Field.Y + Way.AlongY * A * Long + Way.AcrossY * B * Wide;
					const FGround Here = Ask(X, Y);
					++Tried;
					Water += !Here.Dry();
					Others += Here.Dry() && !Own(X, Y);
					High = std::fmax(High, Here.High);
					Low = std::fmin(Low, std::fmax(Here.High, 0.0));
					Works += !Blocks.empty() && TheaterBigWorks::OffYard(X - Blocks[0].X, Y - Blocks[0].Y, Blocks[0].Wide, Blocks[0].Deep) <= 0.0;
					Slips += Yard.bStands && Within(X, Y, Yard.X, Yard.Y, Yard.Turn, YardBack, YardHalfWide);
					Army += !Armies.empty() && std::hypot(X - Armies[0].first, Y - Armies[0].second) < 5.0;
					for (size_t K = 0; K < Lines.size() - (Yard.bStands ? 1 : 0); ++K)
					{
						(K < FirstRail ? River : Rail) += TheaterBigWorks::LineOff(X, Y, Lines[K]) < 0.4;
					}
				}
			}
			Wet += Water > 0;
			OnWorks += Works > 0;
			OnYard += Slips > 0;
			OnArmy += Army > 0;
			OnRiver += River > 0;
			OnRail += Rail > 0;
			Foreign += Others * 3 > Tried;
			Small += Field.Share < 1.0;
			Steep += High - Low > 1.2;
			Banks += High - Low;
			// (and where it stood before: the first of eight bearings and three distances whose one middle point is the province's own land)
			double OldX = 0.0, OldY = 0.0;
			bool bOld = false;
			for (const double Round : { 0.0, 40.0, -40.0, 80.0, -80.0, 125.0, -125.0, 180.0 })
			{
				for (const double Share : { 1.0, 0.65, 0.35 })
				{
					const double Rad = (217.57 + Round) * Pi / 180.0, Out = Town.Roofs + 10.0 * Share, X = Town.X + std::sin(Rad) * Out, Y = Town.Y - std::cos(Rad) * Out;
					if (!bOld && RegionAt(X, Y) == Town.Id && HighAt(X, Y) > 0.0)
					{
						bOld = true;
						OldX = X;
						OldY = Y;
					}
				}
			}
			Moved += std::hypot(OldX - Field.X, OldY - Field.Y) > 6.0;
			if (bOld)
			{
				const double Turn = std::atan2(OldX - Town.X, -(OldY - Town.Y)) * 180.0 / Pi + 90.0;
				const FWay Was(Turn);
				const FLie Lie = LieOf(OldX, OldY, Was, FieldHalfLong(Size), FieldHalfWide(Size), 1000000, Ask, Own);
				OldWet += Lie.Wet > 0;
				OldSteep += Lie.Highest - Lie.Lowest > 1.2;
			}
			if (bTell)
			{
				std::printf("%-22s airfield %d at %6.1f %6.1f turned %4.0f share %.2f cost %6.1f, ground %.2f to %.2f%s%s%s%s%s%s\n", Town.Name.c_str(), Size, Field.X - Town.X, Field.Y - Town.Y, Field.Turn, Field.Share, Field.Cost, Low, High,
					Water ? "  WET" : "", Works ? "  ON THE WORKS" : "", Slips ? "  ON THE SHIPYARD" : "", Army ? "  ON THE ARMY" : "", River ? "  ON A RIVER" : "", Rail ? "  on a railway" : "");
			}
		}
	}
	std::printf("%d airfields: %d over water (before: %d), %d over the shipyard, %d over the factories, %d on the first army's base, %d on a river, %d on a railway, %d more than a third over the border, %d on ground that rises more than 1.2 (before: %d; %.2f on average), %d laid smaller, %d moved, %d with no room for one\n",
		Fields, Wet, OldWet, OnYard, OnWorks, OnArmy, OnRiver, OnRail, Foreign, Steep, OldSteep, Banks / std::max(Fields, 1), Small, Moved, NoRoom);
	std::printf("%d ports: %d shipyards at the water's edge, %d of them not well (a dry slip or a wet shed), %d on the factories, %d on the town's roofs. The ground is asked %ld times a shipyard and %ld times an airfield (at most %ld), whose it is %ld and %ld times\n", Ports, Shores, YardLand, YardOnWorks, YardOnTown, AskedYard / std::max(Ports, 1), AskedField / std::max(Fields, 1), Most, OwnYard / std::max(Ports, 1), OwnField / std::max(Fields, 1));
	Check(NoRoom == 0, "provinces with no room for an airfield");
	Check(Wet * 50 <= Fields, "more than one airfield in fifty over water");
	Check(OnYard * 100 <= Fields && OnWorks * 100 <= Fields && OnArmy * 25 <= Fields, "airfields on the shipyard, the factories or the first army's place");
	Check(Steep * 6 <= Fields && Steep * 2 <= OldSteep, "too many airfields on a slope");
	Check(Small * 10 <= Fields, "too many airfields laid smaller");
	Check(Shores * 100 >= Ports * 95, "shipyards away from the water");
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
