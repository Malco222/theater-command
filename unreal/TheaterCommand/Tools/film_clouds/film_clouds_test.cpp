// The sheet of real-looking clouds (AIR-SCENE.md item 164), checked off the Mac: that Content/Effects/air-clouds-4x4.png
// stands as the painter, the chip and both cloud materials count on (AirSky::MakeFragments' own layout), and that a sky
// laid for it leaves no cloud's top hanging in the air. Run by Tools/film_clouds/make.sh check, which unpacks the sheet.
// Usage: film_clouds_test <sheet.raw> <Source/TheaterCommand>

#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using AirSky::Vec;

namespace
{
	int Failed = 0;

	void Check(bool bRight, const std::string& What)
	{
		std::printf("  %s %s\n", bRight ? "ok  " : "FAIL", What.c_str());
		Failed += bRight ? 0 : 1;
	}

	std::string Two(double Value)
	{
		char Text[32];
		std::snprintf(Text, sizeof(Text), "%.2f", Value);
		return Text;
	}

	constexpr int Across = AirSky::FragmentCells, Cells = Across * Across;
	constexpr int Tops = Cells - AirSky::FragmentBases - AirSky::FragmentFeet - AirSky::FragmentLids, Lids = Cells - AirSky::FragmentLids;

	struct Sheet
	{
		int Side = 0, Cell = 0;
		std::vector<uint8_t> Dots;
		// (one of a cell's four numbers: X from its left, Y from its top)
		int At(int Which, int X, int Y, int Part) const
		{
			const size_t Row = static_cast<size_t>(Which / Across * Cell + Y), Column = static_cast<size_t>(Which % Across * Cell + X);
			return Dots[(Row * static_cast<size_t>(Side) + Column) * 4 + static_cast<size_t>(Part)];
		}
	};

	// What a cell holds: its lights' means over its cloud (1 the paint's own), how much of it is cloud, how far its cloud
	// reaches from the middle and how low (half-widths), how much its light changes over a hundredth of the cell (its
	// billows), the largest single piece's share, and the darkest clear dot beside cloud.
	struct Read
	{
		double Light[3] = { 0.0, 0.0, 0.0 };
		double Filled = 0.0, Far = 0.0, Low = -1.0, Billows = 0.0, Largest = 0.0, Darkest = 9.0;
	};

	Read ReadCell(const Sheet& S, int Which)
	{
		Read Out;
		const int N = S.Cell;
		double Sum = 0.0;
		int All = 0, Most = 0, Pairs = 0;
		const int Step = std::max(1, static_cast<int>(std::lround(N / 100.0)));
		std::vector<uint8_t> Seen(static_cast<size_t>(N) * static_cast<size_t>(N), 0);
		for (int Y = 0; Y < N; ++Y)
		{
			for (int X = 0; X < N; ++X)
			{
				const int A = S.At(Which, X, Y, 3);
				for (int K = 0; K < 3; ++K)
				{
					Out.Light[K] += 2.0 * S.At(Which, X, Y, K) / 255.0 * A;
				}
				Sum += A;
				const double PX = (X + 0.5) * 2.0 / N - 1.0, PY = (Y + 0.5) * 2.0 / N - 1.0;
				if (A > 2)
				{
					Out.Far = std::max(Out.Far, std::hypot(PX, PY));
				}
				if (A > 40)
				{
					Out.Low = std::max(Out.Low, PY);
				}
				if (A > 127)
				{
					++All;
					if (X + Step < N && S.At(Which, X + Step, Y, 3) > 127)
					{
						Out.Billows += 2.0 * std::abs(S.At(Which, X + Step, Y, 0) - S.At(Which, X, Y, 0)) / 255.0;
						++Pairs;
					}
				}
				// (a dot all but clear beside cloud: what a smoothed edge takes in)
				if (A <= 2 && X > 0 && X + 1 < N && Y > 0 && Y + 1 < N
					&& std::max({ S.At(Which, X - 1, Y, 3), S.At(Which, X + 1, Y, 3), S.At(Which, X, Y - 1, 3), S.At(Which, X, Y + 1, 3) }) > 40)
				{
					Out.Darkest = std::min(Out.Darkest, 2.0 * S.At(Which, X, Y, 0) / 255.0);
				}
			}
		}
		for (int From = 0; From < N * N; ++From)
		{
			if (Seen[static_cast<size_t>(From)] || S.At(Which, From % N, From / N, 3) <= 127)
			{
				continue;
			}
			std::vector<int> Piece{ From };
			Seen[static_cast<size_t>(From)] = 1;
			for (size_t K = 0; K < Piece.size(); ++K)
			{
				const int X = Piece[K] % N, Y = Piece[K] / N;
				for (const int Next : { X > 0 ? Piece[K] - 1 : -1, X + 1 < N ? Piece[K] + 1 : -1, Y > 0 ? Piece[K] - N : -1, Y + 1 < N ? Piece[K] + N : -1 })
				{
					if (Next >= 0 && !Seen[static_cast<size_t>(Next)] && S.At(Which, Next % N, Next / N, 3) > 127)
					{
						Seen[static_cast<size_t>(Next)] = 1;
						Piece.push_back(Next);
					}
				}
			}
			Most = std::max(Most, static_cast<int>(Piece.size()));
		}
		for (double& Light : Out.Light)
		{
			Light /= std::max(1.0, Sum);
		}
		Out.Filled = Sum / 255.0 / N / N;
		Out.Billows /= std::max(1, Pairs);
		Out.Largest = All > 0 ? static_cast<double>(Most) / All : 0.0;
		return Out;
	}

	// How many clouds of a sky have a lump that hangs apart from the rest of the cloud as it is drawn from between NearAll and
	// FarAll: a lump drawn there that touches neither the far body nor any lump joined to it.
	int Hanging(const AirSky::Field& F, int& OutTall)
	{
		int Out = 0;
		for (const AirSky::Cloud& C : F.Clouds)
		{
			std::vector<const AirSky::Puff*> Lumps;
			for (int K = C.First; K < C.First + C.Count; ++K)
			{
				const AirSky::Puff& P = F.Puffs[static_cast<size_t>(K)];
				if (P.Lod == 3)
				{
					Lumps.insert(Lumps.begin(), &P);
				}
				else if (P.Lod == 1 && P.R < 0.4 * C.W)
				{
					Lumps.push_back(&P);
				}
			}
			if (C.W < 600.0 || Lumps.size() < 2)
			{
				continue;
			}
			++OutTall;
			std::vector<const AirSky::Puff*> Joined{ Lumps.front() };
			std::vector<bool> bIn(Lumps.size(), false);
			bIn[0] = true;
			for (size_t K = 0; K < Joined.size(); ++K)
			{
				for (size_t J = 0; J < Lumps.size(); ++J)
				{
					// (the shapes fill about seven tenths of a lump's radius)
					const Vec Gap = Lumps[J]->At - Joined[K]->At;
					const double Reach = 0.7 * (Lumps[J]->R + Joined[K]->R), Upright = 0.7 * (Lumps[J]->R * Lumps[J]->Flat + Joined[K]->R * Joined[K]->Flat);
					if (!bIn[J] && std::hypot(Gap.X, Gap.Y) / Reach < 1.0 && std::fabs(Gap.Z) / Upright < 1.0)
					{
						bIn[J] = true;
						Joined.push_back(Lumps[J]);
					}
				}
			}
			Out += Joined.size() < Lumps.size() ? 1 : 0;
		}
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: film_clouds_test <sheet.raw> <Source/TheaterCommand>\n");
		return 2;
	}
	std::ifstream File(Argv[1], std::ios::binary);
	Sheet Film, Own;
	Film.Dots.assign(std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>());
	Film.Side = static_cast<int>(std::lround(std::sqrt(static_cast<double>(Film.Dots.size() / 4))));
	Film.Cell = Film.Side / Across;
	Check(Film.Side == 2048 && Film.Dots.size() == 2048u * 2048u * 4u, "a square sheet of 2,048 dots a side");
	if (Failed > 0)
	{
		return 1;
	}
	AirSky::MakeFragments(Own.Dots);
	Own.Cell = AirSky::FragmentSize;
	Own.Side = Own.Cell * Across;

	std::printf("each shape as the painter takes it, beside the game's own painted one:\n");
	for (int Which = 0; Which < Cells; ++Which)
	{
		const Read Now = ReadCell(Film, Which), Was = ReadCell(Own, Which);
		const std::string Name = "shape " + std::to_string(Which);
		Check(Now.Far <= 0.93, Name + ": within its cell, " + Two(Now.Far) + " of the way out at most");
		const double Off = std::max({ std::fabs(Now.Light[0] - Was.Light[0]), std::fabs(Now.Light[1] - Was.Light[1]), std::fabs(Now.Light[2] - Was.Light[2]) });
		Check(Off < 0.09, Name + ": as bright as the painted one, " + Two(Off) + " off at most");
		Check(Now.Filled > 0.75 * Was.Filled && Now.Filled < 1.9 * Was.Filled, Name + ": " + Two(Now.Filled) + " of its cell is cloud, was " + Two(Was.Filled));
		if (Which >= Lids)
		{
			// (a deck's lids are the game's own, drawn larger)
			double Sum = 0.0;
			for (int Y = 0; Y < Own.Cell; ++Y)
			{
				for (int X = 0; X < Own.Cell; ++X)
				{
					Sum += std::abs(Film.At(Which, X * 2, Y * 2, 3) - Own.At(Which, X, Y, 3));
				}
			}
			Check(Sum / Own.Cell / Own.Cell < 6.0, Name + ": the game's own lid, " + Two(Sum / Own.Cell / Own.Cell) + " of 255 off on the mean");
			continue;
		}
		Check(Now.Billows > 2.0 * Was.Billows, Name + ": billows, its light changes " + Two(100.0 * Now.Billows) + "% over a hundredth of the cell, was " + Two(100.0 * Was.Billows));
		Check(Now.Largest > 0.97, Name + ": one body of cloud, " + Two(100.0 * Now.Largest) + "% of it in one piece");
		Check(Now.Darkest > 0.2, Name + ": no black under its clear edge, " + Two(Now.Darkest) + " at the darkest");
		if (Which >= Tops)
		{
			Check(std::fabs(Now.Low - AirSky::FragmentFloor) < 0.03, Name + ": its flat underside at " + Two(Now.Low) + " under its middle");
		}
	}

	std::printf("skies laid for it:\n");
	for (const double Cover : { 0.15, 0.3, 0.45 })
	{
		int Tall = 0, TallWas = 0, Hung = 0, HungWas = 0;
		double Shade = 0.0, ShadeWas = 0.0;
		for (uint64_t Seed = 1; Seed <= 12; ++Seed)
		{
			AirSky::Day D;
			D.bGiven = true;
			D.Base = 700.0;
			D.Top = 2600.0;
			D.Cover = Cover;
			AirSky::Placing P;
			P.Seed = Seed;
			P.Band = 0.0;
			const AirSky::Field Was = AirSky::Lay(D, P);
			P.bFilm = true;
			const AirSky::Field Now = AirSky::Lay(D, P);
			HungWas += Hanging(Was, TallWas);
			Hung += Hanging(Now, Tall);
			if (Now.Clouds.size() != Was.Clouds.size() || Now.Puffs.size() != Was.Puffs.size())
			{
				Check(false, "as many clouds and lumps as before, seed " + std::to_string(Seed));
			}
			for (const AirSky::Puff& Lump : Now.Puffs)
			{
				Shade = std::max(Shade, Lump.Shadowed);
			}
			for (const AirSky::Puff& Lump : Was.Puffs)
			{
				ShadeWas = std::max(ShadeWas, Lump.Shadowed);
			}
		}
		Check(Tall == TallWas && Tall > 100 && Hung * 50 <= Tall, "cover " + Two(Cover) + ": of " + std::to_string(Tall) + " clouds " + std::to_string(Hung) + " have a lump that hangs apart from afar, were " + std::to_string(HungWas));
		Check(Shade <= 0.501 && ShadeWas > Shade, "cover " + Two(Cover) + ": a lump's shade by its own cloud at most " + Two(Shade) + ", was " + Two(ShadeWas));
	}

	std::printf("the scene:\n");
	std::ifstream Code(std::string(Argv[2]) + "/Battle/AirBattle.cpp");
	const std::string Text((std::istreambuf_iterator<char>(Code)), std::istreambuf_iterator<char>());
	for (const char* Line : { "TEXT(\"Effects/air-clouds-4x4.png\")", "FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldClouds\"))", "S.SkyPlace.bFilm = AirParts::FilmClouds();",
		"Image.CopyTo(Pixels, ERawImageFormat::BGRA8, EGammaSpace::sRGB);", "CampaignTextures::MakeLevels(Side, Side, Pixels, false, Making.Levels);", "CampaignTextures::CreateFromLevels(Made.Levels, false," })
	{
		Check(Text.find(Line) != std::string::npos, std::string("AirBattle.cpp has ") + Line);
	}
	std::printf(Failed ? "film_clouds_test: %d FAILED\n" : "film_clouds_test: all passed\n", Failed);
	return Failed ? 1 : 0;
}
