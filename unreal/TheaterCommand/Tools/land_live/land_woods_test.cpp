// The line round the woods' cloud test (release 2; the film critic on the Mac's stills of 25 December 2026, fault L13:
// "green outlines round woods run in square steps"). Battle/LandWoodsLine is plain C++, so what the general's screen says
// ("Units in the woods, inside the green lines, start hidden") is held here, on made woods and on 300 thrown ones:
//  - the middle of every square of woods in the box lies inside the lines, the middle of every other square outside;
//  - nowhere does a line run more than LandWoodsLine::Out metres out of the woods, nor farther than 9 m inside their edge;
//  - no right angle is left: no joint between two stretches turns by more than 60 degrees;
//  - each stretch goes on where the last one ended, and a line shuts unless its wood goes on beyond the box;
//  - a corner gets a few stretches and not a dozen: a frame looks up hardly more places in the picture than it did for the
//    squares' own edges, and draws a tenth as many lines (the screen draws stretches that go on as one).
// Usage: land_woods_test [print]   (no files: the fields are made here; print: the lines' points, for a picture)

#include "Battle/LandWoodsLine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
	using Point = std::pair<double, double>;
	int Failures = 0;
	long Checks = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failures;
		if (Failures <= 30) std::printf("FAIL: %s\n", What.c_str());
	}

	/** A field of squares from rows of letters, the first the north edge: w woods, anything else open ground. */
	LandFeed::Field Made(const std::vector<std::string>& Rows)
	{
		LandFeed::Field F;
		F.Rows = static_cast<int>(Rows.size());
		F.Cols = static_cast<int>(Rows[0].size());
		F.W = F.Cols * F.Cell;
		F.H = F.Rows * F.Cell;
		F.Grounds = { "open", "field", "woods" };
		for (size_t Row = Rows.size(); Row-- > 0;)
		{
			for (const char C : Rows[Row]) F.Ground.push_back(C == 'w' ? uint8_t{ 2 } : C == 'f' ? uint8_t{ 1 } : uint8_t{ 0 });
		}
		return F;
	}

	bool Woods(const LandFeed::Field& F, int Col, int Row)
	{
		return Col >= 0 && Row >= 0 && Col < F.Cols && Row < F.Rows && F.Ground[static_cast<size_t>(Row) * static_cast<size_t>(F.Cols) + static_cast<size_t>(Col)] == 2;
	}

	/** How far a point lies from the nearest square of woods (0 in one), and from the nearest place where there is none. */
	std::pair<double, double> OffWoods(const LandFeed::Field& F, const Point& P)
	{
		double To = 1e9, From = 1e9;
		const int C = static_cast<int>(std::floor(P.first / F.Cell)), R = static_cast<int>(std::floor(P.second / F.Cell));
		for (int Row = R - 2; Row <= R + 2; ++Row)
		{
			for (int Col = C - 2; Col <= C + 2; ++Col)
			{
				const double Dx = std::max({ Col * F.Cell - P.first, 0.0, P.first - (Col + 1) * F.Cell }), Dy = std::max({ Row * F.Cell - P.second, 0.0, P.second - (Row + 1) * F.Cell });
				double& Off = Woods(F, Col, Row) ? To : From;
				Off = std::min(Off, std::hypot(Dx, Dy));
			}
		}
		return { To, From };
	}

	/** Whether a point lies inside the lines (a ray east crosses them an odd number of times). */
	bool Inside(const std::vector<Point>& L, double X, double Y)
	{
		bool bIn = false;
		for (size_t K = 0; K + 1 < L.size(); K += 2)
		{
			const Point& A = L[K];
			const Point& B = L[K + 1];
			if ((A.second > Y) != (B.second > Y) && X < A.first + (Y - A.second) / (B.second - A.second) * (B.first - A.first)) bIn = !bIn;
		}
		return bIn;
	}

	/** The places that ALandBattle::ShowGeneral looks up in the picture for a stretch: one every 40 m. */
	int Places(double Long) { return std::clamp(static_cast<int>(Long / 40.0), 1, 40); }

	/** What the squares' own edges cost a frame, drawn as runs along the rows and the columns: places looked up, lines drawn. */
	std::pair<int, int> SquareRuns(const LandFeed::Field& F)
	{
		int Looked = 0, Drawn = 0;
		auto Run = [&](int Cells)
		{
			if (Cells == 0) return;
			Looked += 1 + Places(Cells * F.Cell);
			Drawn += Places(Cells * F.Cell);
		};
		for (int Row = 0; Row <= F.Rows; ++Row)
		{
			int Cells = 0;
			for (int Col = 0; Col <= F.Cols; ++Col)
			{
				if (Woods(F, Col, Row - 1) != Woods(F, Col, Row)) { ++Cells; continue; }
				Run(Cells);
				Cells = 0;
			}
		}
		for (int Col = 0; Col <= F.Cols; ++Col)
		{
			int Cells = 0;
			for (int Row = 0; Row <= F.Rows; ++Row)
			{
				if (Woods(F, Col - 1, Row) != Woods(F, Col, Row)) { ++Cells; continue; }
				Run(Cells);
				Cells = 0;
			}
		}
		return { Looked, Drawn };
	}

	struct Counted
	{
		int Looked = 0, Drawn = 0, SquaresLooked = 0, SquaresDrawn = 0;
		double Sharpest = 0.0, Deepest = 0.0, Outmost = 0.0;
	};

	Counted Hold(const std::string& Name, const LandFeed::Field& F, bool bPrint = false)
	{
		const double Box[4] = { 0.0, 0.0, F.W, F.H };
		const std::vector<Point> L = LandWoodsLine::Round(F, Box);
		Counted Is;
		std::tie(Is.SquaresLooked, Is.SquaresDrawn) = SquareRuns(F);
		Check(L.size() % 2 == 0, Name + ": two points a stretch");
		for (int Row = 0; Row < F.Rows; ++Row)
		{
			for (int Col = 0; Col < F.Cols; ++Col)
			{
				const bool bIn = Inside(L, (Col + 0.5) * F.Cell, (Row + 0.5) * F.Cell + 0.0137);
				Check(bIn == Woods(F, Col, Row), Name + ": the middle of square " + std::to_string(Col) + ", " + std::to_string(Row) + (bIn ? " lies inside the lines and is no wood" : " is woods and lies outside the lines"));
			}
		}
		size_t From = 0;
		for (size_t K = 0; K + 1 < L.size(); K += 2)
		{
			const Point& A = L[K];
			const Point& B = L[K + 1];
			const int Steps = std::max(1, static_cast<int>(std::hypot(B.first - A.first, B.second - A.second) / 0.5));
			for (int S = 0; S <= Steps; ++S)
			{
				const double T = static_cast<double>(S) / Steps;
				const auto [To, Off] = OffWoods(F, { A.first + (B.first - A.first) * T, A.second + (B.second - A.second) * T });
				Is.Outmost = std::max(Is.Outmost, To);
				Is.Deepest = std::max(Is.Deepest, Off);
			}
			// (the joint with the next stretch: the one after it, or its line's first where it shuts)
			const bool bEnds = K + 2 >= L.size() || L[K + 2] != B;
			if (bEnds) Check(L[From] == B, Name + ": a line that does not shut");
			const size_t Next = bEnds ? From : K + 2;
			const double Ax = B.first - A.first, Ay = B.second - A.second, Bx = L[Next + 1].first - L[Next].first, By = L[Next + 1].second - L[Next].second;
			Is.Sharpest = std::max(Is.Sharpest, std::abs(std::atan2(Ax * By - Ay * Bx, Ax * Bx + Ay * By)) * 180.0 / 3.14159265358979);
			Is.Looked += Places(std::hypot(B.first - A.first, B.second - A.second)) + (bEnds ? 1 : 0);
			Is.Drawn += bEnds ? 1 : 0;
			if (bEnds) From = K + 2;
			if (bPrint) std::printf("%.2f %.2f %.2f %.2f\n", A.first, A.second, B.first, B.second);
		}
		Check(Is.Outmost <= LandWoodsLine::Out, Name + ": a line runs " + std::to_string(Is.Outmost) + " m out of the woods");
		Check(Is.Deepest <= 9.0, Name + ": a line runs " + std::to_string(Is.Deepest) + " m inside the woods' edge");
		Check(Is.Sharpest <= 60.0, Name + ": a joint turns by " + std::to_string(Is.Sharpest) + " degrees");
		return Is;
	}
}

int main(int Argc, char** Argv)
{
	const bool bPrint = Argc > 1 && std::string(Argv[1]) == "print";
	const std::vector<std::pair<std::string, std::vector<std::string>>> Woodland = {
		{ "a lone square", { ".....", ".....", "..w..", ".....", "....." } },
		{ "Prokhorovka's grove, an L", { ".......", "...ww..", "...ww..", ".wwww..", ".wwww..", "......." } },
		{ "a stair", { "..........", "........w.", ".......ww.", "......www.", ".....wwww.", "....wwwww.", "...wwwwww.", "..wwwwwww.", ".........." } },
		{ "a wood with a clearing", { ".........", ".wwwwwww.", ".wwwwwww.", ".ww...ww.", ".ww...ww.", ".ww..www.", ".wwwwwww.", "........." } },
		{ "two woods that touch at a corner", { "........", ".www....", ".www....", "....www.", "....www.", "........" } },
		{ "a ring that touches itself at a corner", { "......", ".www..", ".w.w..", ".ww.w.", "..www.", "......" } },
		{ "a wood at the field's edge", { "wwww....", "wwww....", "www.....", "........", "......ww", ".....www" } },
		{ "a strip one square wide", { "............", ".wwwwwwwwww.", "............" } },
		{ "a long slant of single squares", { ".......", ".ww....", "..ww...", "...ww..", "....ww.", "......." } },
	};
	for (const auto& [Name, Rows] : Woodland)
	{
		if (bPrint) std::printf("# %s\n", Name.c_str());
		const Counted Is = Hold(Name, Made(Rows), bPrint);
		if (!bPrint) std::printf("  %-40s %3d places in %2d lines (the squares' edges %3d in %3d), the sharpest joint %4.1f degrees, at most %4.1f m inside the edge, %.2f m out of it\n", Name.c_str(), Is.Looked, Is.Drawn, Is.SquaresLooked, Is.SquaresDrawn, Is.Sharpest, Is.Deepest, Is.Outmost);
	}
	if (bPrint) return 0;
	// Thrown woods: blobs of all sizes, on a field as large as Prokhorovka's (120 by 80 squares).
	std::mt19937 Dice(1943);
	long Looked = 0, Drawn = 0, SquaresLooked = 0, SquaresDrawn = 0;
	Counted Worst;
	for (int Field = 0; Field < 300; ++Field)
	{
		std::vector<std::string> Rows(80, std::string(120, '.'));
		std::uniform_real_distribution<double> Share(0.0, 1.0);
		const int Blobs = 3 + static_cast<int>(Share(Dice) * 12.0);
		for (int Blob = 0; Blob < Blobs; ++Blob)
		{
			const double X = Share(Dice) * 120.0, Y = Share(Dice) * 80.0, Rx = 0.6 + Share(Dice) * 14.0, Ry = 0.6 + Share(Dice) * 9.0, Lean = Share(Dice) * 2.0 - 1.0;
			for (int Row = 0; Row < 80; ++Row)
			{
				for (int Col = 0; Col < 120; ++Col)
				{
					const double Dy = (Row + 0.5 - Y) / Ry, Dx = (Col + 0.5 - X) / Rx + Lean * Dy;
					if (Dx * Dx + Dy * Dy < 1.0) Rows[static_cast<size_t>(Row)][static_cast<size_t>(Col)] = 'w';
				}
			}
		}
		// (and frayed: single squares felled or grown)
		for (int K = 0; K < 60; ++K) Rows[static_cast<size_t>(Share(Dice) * 80.0)][static_cast<size_t>(Share(Dice) * 120.0)] = Share(Dice) < 0.5 ? 'w' : '.';
		const Counted Is = Hold("thrown woods " + std::to_string(Field), Made(Rows));
		Looked += Is.Looked;
		Drawn += Is.Drawn;
		SquaresLooked += Is.SquaresLooked;
		SquaresDrawn += Is.SquaresDrawn;
		Worst.Sharpest = std::max(Worst.Sharpest, Is.Sharpest);
		Worst.Deepest = std::max(Worst.Deepest, Is.Deepest);
		Worst.Outmost = std::max(Worst.Outmost, Is.Outmost);
	}
	std::printf("  300 thrown woods: a frame looks up %.0f places and draws %.0f lines (the squares' edges %.0f and %.0f), the sharpest joint %.1f degrees, at most %.1f m inside the edge, %.2f m out of it\n", Looked / 300.0, Drawn / 300.0, SquaresLooked / 300.0, SquaresDrawn / 300.0, Worst.Sharpest, Worst.Deepest, Worst.Outmost);
	Check(10 * Looked <= 13 * SquaresLooked, "hardly more places than the squares' edges needed");
	Check(10 * Drawn <= SquaresDrawn, "a tenth of the lines the squares' edges needed");
	// A box over part of a wood: its line ends at the box and is not shut across the wood.
	{
		const LandFeed::Field F = Made({ "........", "wwwwwwww", "wwwwwwww", "wwwwwwww", "........" });
		const double Box[4] = { 60.0, 0.0, 140.0, 125.0 };
		const std::vector<Point> L = LandWoodsLine::Round(F, Box);
		double Upright = 0.0;
		for (size_t K = 0; K + 1 < L.size(); K += 2) Upright += std::abs(L[K + 1].second - L[K].second);
		Check(L.size() == 4 && Upright < 0.05, "a wood that goes on beyond the box is not shut at the box");
	}
	Check(LandWoodsLine::Round(LandFeed::Field{}, std::vector<double>{ 0.0, 0.0, 100.0, 100.0 }.data()).empty(), "no field, no line");
	// What it costs: once, as the setting out begins.
	{
		std::vector<std::string> Rows(80, std::string(120, '.'));
		for (int Row = 0; Row < 80; ++Row)
		{
			for (int Col = 0; Col < 120; ++Col) Rows[static_cast<size_t>(Row)][static_cast<size_t>(Col)] = std::sin(Row * 0.31) + std::sin(Col * 0.23 + Row * 0.11) > 0.3 ? 'w' : '.';
		}
		const LandFeed::Field F = Made(Rows);
		const double Box[4] = { 0.0, 0.0, F.W, F.H };
		const auto T0 = std::chrono::steady_clock::now();
		const size_t N = LandWoodsLine::Round(F, Box).size() / 2;
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
		std::printf("  a field half under woods: %zu stretches in %.2f ms, once a battle\n", N, Ms);
		Check(Ms < 60.0, "quick enough to be laid as the setting out begins");
	}
	std::printf("%s: %ld checks, %d failed\n", Failures ? "FAIL" : "ok", Checks, Failures);
	return Failures ? 1 : 0;
}
