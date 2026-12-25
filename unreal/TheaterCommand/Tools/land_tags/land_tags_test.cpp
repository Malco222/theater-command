/**
 * The names on the general's screen (Battle/LandTags, the game's own code, no engine): crowded screens laid out whole,
 * then a view flown over an army, frame by frame. Run by Tools/land_tags/run.sh.
 * land_tags_test [scene.txt]: also writes the scene of Brian's picture (Tula, 1:48) before and after, for picture.py.
 */
#include "Battle/LandTags.h"
#include "land_tags_plain.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>

namespace
{
	int Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok   " : "FAILED", What.c_str());
		Failed += bOk ? 0 : 1;
	}

	std::string Say(const char* Form, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[512];
		std::snprintf(Text, sizeof Text, Form, A, B, C, D);
		return Text;
	}

	using LandTags::Box;
	using LandTags::Place;
	using LandTags::Want;

	/** How deep two boxes lie on each other (0: clear). */
	double Over(const Box& A, const Box& B)
	{
		const double X = std::min(A.R, B.R) - std::max(A.L, B.L), Y = std::min(A.B, B.B) - std::max(A.T, B.T);
		return X > 0.0 && Y > 0.0 ? std::min(X, Y) : 0.0;
	}

	Box Of(const Place& P, const Want& W)
	{
		return { P.X, P.Y, P.X + W.W, P.Y + W.H };
	}

	/** The deepest any name lies on another or on a message. */
	double Deepest(const std::vector<Place>& P, const std::vector<Want>& W, const std::vector<Box>& Taken)
	{
		double Most = 0.0;
		for (size_t A = 0; A < P.size(); ++A)
		{
			for (size_t B = A + 1; B < P.size(); ++B) Most = std::max(Most, Over(Of(P[A], W[A]), Of(P[B], W[B])));
			for (const Box& T : Taken) Most = std::max(Most, Over(Of(P[A], W[A]), T));
		}
		return Most;
	}

	std::vector<Place> Plain(const std::vector<Want>& W, const Box& Field)
	{
		std::vector<Place> Out;
		for (const Want& One : W)
		{
			Place P;
			P.X = std::clamp(One.X, Field.L, std::max(Field.L, Field.R - One.W));
			P.Y = std::clamp(One.Y, Field.T, std::max(Field.T, Field.B - One.H));
			Out.push_back(P);
		}
		return Out;
	}

	std::vector<Box> Furniture(double Wd, double Ht, bool bSetup, int News)
	{
		std::vector<Box> Out;
		const double Long[] = { 281.0, 466.0, 442.0 };
		for (int K = 0; K < News; ++K) Out.push_back({ 18.0, 70.0 + 20.0 * K, 18.0 + Long[K % 3], 89.0 + 20.0 * K });
		Out.push_back({ Wd - 189.0, 74.0, Wd - 16.0, 104.0 });
		if (bSetup)
		{
			Out.push_back({ Wd * 0.5 - 392.0, 76.0, Wd * 0.5 + 392.0, 100.0 });
			Out.push_back({ Wd * 0.5 - 441.0, 102.0, Wd * 0.5 + 441.0, 126.0 });
		}
		(void)Ht;
		return Out;
	}

	void Crowds()
	{
		std::mt19937 Dice(22);
		auto U = [&](double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); };
		int Screens = 0, Names = 0, Before = 0, Bad = 0, Out = 0, Moved = 0, NoNeed = 0;
		double Worst = 0.0, Aside = 0.0;
		std::vector<double> Ways;
		for (int Go = 0; Go < 600; ++Go)
		{
			const double Wd = Go % 3 == 0 ? 1280.0 : Go % 3 == 1 ? 1441.0 : 2048.0, Ht = Wd * 0.61;
			const Box Field{ 8.0, 72.0, Wd - 8.0, Ht - 100.0 };
			const std::vector<Box> Taken = Furniture(Wd, Ht, Go % 5 == 0, Go % 4);
			const int Count = 4 + Go % 31;
			std::vector<Want> W;
			// (bunched as armies are: a few knots, some beyond the upper edge)
			const double Kx = U(0.1, 0.9) * Wd, Ky = U(-0.1, 0.8) * Ht, Wide = U(80.0, 700.0);
			for (int K = 0; K < Count; ++K)
			{
				Want One;
				One.Block = K * 7 % 101;
				One.bMine = K % 2 == 0;
				One.W = One.bMine ? U(140.0, 230.0) : U(90.0, 170.0);
				One.H = 24.0;
				One.X = Kx + U(-Wide, Wide);
				One.Y = Ky + U(-Wide, Wide) * 0.5;
				W.push_back(One);
			}
			LandTags::Layout Room;
			const std::vector<Place> P = Room.Lay(W, Taken, Field, 0.0);
			const std::vector<Place> Old = Plain(W, Field);
			const double Deep = Deepest(P, W, Taken);
			++Screens;
			Names += Count;
			Before += Deepest(Old, W, Taken) > 0.5 ? 1 : 0;
			Bad += Deep > 0.01 ? 1 : 0;
			Worst = std::max(Worst, Deep);
			for (size_t K = 0; K < W.size(); ++K)
			{
				if (P[K].X < Field.L - 0.01 || P[K].Y < Field.T - 0.01 || P[K].X + W[K].W > Field.R + 0.01 || P[K].Y + W[K].H > Field.B + 0.01) ++Out;
				const double Way = std::hypot(P[K].X - Old[K].X, P[K].Y - Old[K].Y);
				if (Way > 0.5)
				{
					++Moved;
					Aside = std::max(Aside, Way);
					Ways.push_back(Way);
				}
				// (one with nothing near its place stays there)
				double Near = 0.0;
				Box Mine = Of(Old[K], W[K]);
				Mine = { Mine.L - 6.0, Mine.T - 6.0, Mine.R + 6.0, Mine.B + 6.0 };
				for (size_t B = 0; B < W.size(); ++B)
				{
					if (B != K) Near = std::max({ Near, Over(Mine, Of(Old[B], W[B])), Over(Mine, Of(P[B], W[B])) });
				}
				for (const Box& T : Taken) Near = std::max(Near, Over(Mine, T));
				if (Near <= 0.0 && Way > 0.01) ++NoNeed;
			}
		}
		std::sort(Ways.begin(), Ways.end());
		std::printf("  %d crowded screens, %d names: names on each other or on a message in %d of them before, %d now\n", Screens, Names, Before, Bad);
		std::printf("  %d names stand aside, half of them within %.0f, nine in ten within %.0f, the farthest %.0f\n", Moved, Ways[Ways.size() / 2], Ways[Ways.size() * 9 / 10], Aside);
		Check(Before > Screens / 2, "the crowds are crowds: the old way prints names over each other");
		Check(Bad == 0, Say("no name on another or on a message (deepest %.2f)", Worst));
		Check(Out == 0, "every name inside the field");
		Check(NoNeed == 0, Say("a name with room at its own place stands there (%.0f did not)", NoNeed));
	}

	/** A view flown over two armies: slid, turned and brought down, as he would; the names laid each frame. */
	void Flight(double Fps)
	{
		struct Unit { double X, Y, Vx, Vy; bool bMine; double W; };
		std::mt19937 Dice(1943);
		auto U = [&](double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); };
		std::vector<Unit> Army;
		for (int K = 0; K < 34; ++K)
		{
			const bool bMine = K < 16;
			Army.push_back({ U(-650.0, 650.0), bMine ? U(-420.0, -40.0) : U(40.0, 420.0), U(-1.0, 1.0), bMine ? U(0.0, 2.5) : U(-1.0, 0.3), bMine, bMine ? U(150.0, 215.0) : U(95.0, 165.0) });
		}
		const double Wd = 1441.0, Ht = 878.0, Dt = 1.0 / Fps, Whole = 60.0;
		const Box Field{ 8.0, 72.0, Wd - 8.0, Ht - 100.0 };
		LandTags::Layout Room;
		std::map<int, Place> Was;
		std::map<int, Place> WasHome;
		int Frames = 0, Names = 0, Clash = 0, Jumps = 0, OldClash = 0, Still = 0, StillMoves = 0;
		double Fastest = 0.0, Spent = 0.0, Slowest = 0.0, Deep = 0.0;
		for (double T = 0.0; T < Whole; T += Dt, ++Frames)
		{
			// (the view: over the field from the south, sliding, turning a little, coming down and up; at rest at the end)
			const double M = std::min(T, 50.0);
			const double Lx = 380.0 * std::sin(M * 0.21), Ly = 160.0 * std::sin(M * 0.13), Turn = 0.7 * std::sin(M * 0.17), Arm = 620.0 + 380.0 * std::sin(M * 0.11 + 1.0), Tilt = 0.75;
			const double Fx = std::sin(Turn), Fy = std::cos(Turn);
			const double Ex = Lx - Fx * Arm * std::cos(Tilt), Ey = Ly - Fy * Arm * std::cos(Tilt), Ez = Arm * std::sin(Tilt);
			const double Lens = Wd * 0.5 / std::tan(0.5 * 50.0 * 3.14159265 / 180.0);
			std::vector<Want> W;
			for (size_t K = 0; K < Army.size(); ++K)
			{
				const Unit& A = Army[K];
				const double March = std::min(T, 50.0);
				const double Dx = A.X + A.Vx * March - Ex, Dy = A.Y + A.Vy * March - Ey, Dz = 12.0 - Ez;
				const double Right = Dx * Fy - Dy * Fx, Flat = Dx * Fx + Dy * Fy;
				const double Ahead = Flat * std::cos(Tilt) - Dz * std::sin(Tilt), Up = Flat * std::sin(Tilt) + Dz * std::cos(Tilt);
				if (Ahead < 1.0) continue;
				const double Px = Wd * 0.5 + Right / Ahead * Lens, Py = Ht * 0.5 - Up / Ahead * Lens;
				if (Px < -120.0 || Py < -120.0 || Px > Wd + 120.0 || Py > Ht + 120.0) continue;
				W.push_back({ static_cast<int>(K), Px - A.W * 0.5, Py - 21.0, A.W, 24.0, A.bMine });
			}
			const std::vector<Box> Taken = Furniture(Wd, Ht, false, static_cast<int>(T / 4.0) % 4);
			const auto Start = std::chrono::steady_clock::now();
			const std::vector<Place>& P = Room.Lay(W, Taken, Field, Dt);
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			Spent += Ms;
			Slowest = std::max(Slowest, Ms);
			const std::vector<Place> Home = Plain(W, Field);
			OldClash += Deepest(Home, W, Taken) > 2.0 ? 1 : 0;
			const double Now = Deepest(P, W, Taken);
			Clash += Now > 2.0 ? 1 : 0;
			// (half a second after a message has come up, the names it moved have made room)
			const bool bSettled = static_cast<int>(T / 4.0) == static_cast<int>((T - 0.5) / 4.0);
			Deep = std::max(Deep, T > 51.0 && bSettled ? Now : 0.0);
			std::map<int, Place> Next, NextHome;
			for (size_t K = 0; K < W.size(); ++K)
			{
				++Names;
				Next[W[K].Block] = P[K];
				NextHome[W[K].Block] = Home[K];
				const auto Old = Was.find(W[K].Block);
				if (Old == Was.end()) continue;
				// (its own move, less the move of its unit's place on the screen)
				const Place& H = WasHome[W[K].Block];
				const double Move = std::hypot(P[K].X - Old->second.X - (Home[K].X - H.X), P[K].Y - Old->second.Y - (Home[K].Y - H.Y));
				Fastest = std::max(Fastest, Move);
				Jumps += Move > 60.0 ? 1 : 0;
				if (T > 53.0 && static_cast<int>(T / 4.0) == static_cast<int>((T - 1.0) / 4.0))
				{
					++Still;
					StillMoves += Move > 0.2 ? 1 : 0;
				}
			}
			Was = Next;
			WasHome = NextHome;
		}
		std::printf("  at %.0f frames a second: %d frames, %.1f names in one; names on each other in %.0f%% of the frames before, %.1f%% now\n", Fps, Frames, static_cast<double>(Names) / Frames,
			100.0 * OldClash / Frames, 100.0 * Clash / Frames);
		// (what is left lies over a message that has just come up; a name in another's way goes to its place at once)
		Check(Clash * 25 < Frames, Say("a name lies on something in under one in twenty-five frames of a flight (%.1f%%)", 100.0 * Clash / Frames));
		Check(Jumps * 1000 < Names, Say("hardly one jumps: over 60 from its unit in one frame %.0f times in %.0f names (the most %.0f)", Jumps, Names, Fastest));
		Check(StillMoves == 0, Say("the view at rest, the names at rest (%.0f of %.0f moved)", StillMoves, Still));
		Check(Deep < 0.6, Say("the view at rest, no name on another (deepest %.2f)", Deep));
		Check(Spent / Frames < 0.25 && Slowest < 4.0, Say("cheap: %.3f ms a frame, the slowest %.2f", Spent / Frames, Slowest));
	}

	/** Brian's picture: Tula, 1:48, as near as it can be read off it (1441 by 878). */
	void Scene(const char* File)
	{
		struct Name { const char* Word; double X, Y; bool bMine; double W; };
		const std::vector<Name> Names = {
			{ "2ND RIFLES", 6.0, 60.0, false, 104.0 }, { "81ST RIFLES", 247.0, 87.0, false, 114.0 }, { "18TH TANKS", 317.0, 40.0, false, 104.0 }, { "83RD RIFLES", 373.0, 66.0, false, 114.0 },
			{ "248TH RIFLES", 510.0, 50.0, false, 125.0 }, { "42ND RIFLES", 524.0, 20.0, false, 114.0 }, { "19TH TANKS", 685.0, 60.0, false, 104.0 }, { "TULA GUARD", 870.0, 58.0, false, 104.0 },
			{ "20TH TANKS", 914.0, 44.0, false, 104.0 }, { "22ND RIFLES", 23.0, 117.0, false, 111.0 }, { "TULA TANKS", 1254.0, 30.0, false, 104.0 },
			{ "4TH PANZER", 1011.0, 94.0, true, 157.0 }, { "1ST PANZER", 991.0, 202.0, true, 158.0 }, { "8TH PANZER", 1290.0, 193.0, true, 157.0 } };
		std::vector<Want> W;
		for (size_t K = 0; K < Names.size(); ++K) W.push_back({ static_cast<int>(K), Names[K].X, Names[K].Y, Names[K].W, 24.0, Names[K].bMine });
		const Box Field{ 8.0, 72.0, 1433.0, 777.0 };
		const std::vector<Box> Taken = Furniture(1441.0, 878.0, false, 3);
		LandTags::Layout Room;
		const std::vector<Place> Now = Room.Lay(W, Taken, Field, 0.0), Old = Plain(W, Field);
		Check(Deepest(Old, W, Taken) > 5.0 && Deepest(Now, W, Taken) < 0.01, "Tula, 1:48: names over each other before, none now");
		if (!File) return;
		if (FILE* Out = std::fopen(File, "w"))
		{
			for (size_t K = 0; K < W.size(); ++K)
				std::fprintf(Out, "%.1f %.1f %.1f %.1f %.1f %.1f %.1f %d %d %s\n", Old[K].X, Old[K].Y, Now[K].X, Now[K].Y, W[K].X, W[K].Y, W[K].W, Now[K].bEdge ? 1 : 0, W[K].bMine ? 1 : 0, Names[K].Word);
			std::fclose(Out);
		}
	}

	/** Hard corners: nothing, no room at all, a name wider than the field, the same unit gone and back. */
	void Corners()
	{
		LandTags::Layout Room;
		const Box Field{ 8.0, 72.0, 400.0, 160.0 };
		Check(Room.Lay({}, {}, Field, 0.016).empty(), "no names, no places");
		std::vector<Want> W;
		for (int K = 0; K < 40; ++K) W.push_back({ K, 100.0, 100.0, 180.0, 24.0, true });
		const std::vector<Place> P = Room.Lay(W, {}, Field, 0.016);
		bool bIn = P.size() == 40;
		for (const Place& One : P) bIn = bIn && std::isfinite(One.X) && std::isfinite(One.Y) && One.X >= 8.0 && One.Y >= 72.0 && One.X <= 220.01 && One.Y <= 136.01;
		Check(bIn, "forty names where six have room: all inside the field, none lost");
		const std::vector<Place> Big = Room.Lay({ { 1, 50.0, 90.0, 900.0, 24.0, true } }, {}, Field, 0.016);
		Check(Big.size() == 1 && std::fabs(Big[0].X - 8.0) < 0.01, "a name wider than the field begins at its left edge");
	}
	/** A great battle (Voronezh, May 1942: 96 names, most of them beyond the edges of the view): the quick way lays every
	 * name where the plain way does, to the last digit, frame after frame as the view moves, and for far less work. */
	void Great(int Names, unsigned Seed, bool bLetters = false)
	{
		const double Wd = 1393.0, Ht = 863.0, Dt = 1.0 / 60.0;
		const Box Field{ 8.0, 72.0, Wd - 8.0, Ht - 86.0 };
		std::mt19937 Dice(Seed);
		auto U = [&Dice](double Lo, double Hi) { return std::uniform_real_distribution<double>(Lo, Hi)(Dice); };
		struct Unit { double X, Y, Vx, Vy; bool bMine; double W; };
		std::vector<Unit> Army;
		for (int K = 0; K < Names; ++K)
		{
			const bool bMine = K % 3 != 0;
			// (a quarter on the screen, the rest up to two screens off it any way)
			const bool bOn = K % 4 == 0;
			Army.push_back({ bOn ? U(0.0, Wd) : U(-2.0 * Wd, 3.0 * Wd), bOn ? U(72.0, Ht - 110.0) : U(-2.0 * Ht, 3.0 * Ht), U(-0.4, 0.4), U(-0.4, 0.4), bMine, bMine ? U(100.0, 215.0) : U(95.0, 240.0) });
			// (as in the game: a name is so many letters wide, and many are as wide as each other)
			if (bLetters) Army.back().W = 14.0 + 10.4 * std::floor(U(7.0, 21.0));
		}
		LandTags::Layout Quick;
		PlainTags::Layout Slow;
		const int Frames = 240;
		int Differ = 0;
		double QuickMs = 0.0, SlowMs = 0.0, Furthest = 0.0;
		for (int F = 0; F < Frames; ++F)
		{
			// (the view pans a screen's width and back, and for a second stands still)
			const double Pan = F < 60 ? 0.0 : 9.0 * (F < 150 ? 1.0 : -1.0);
			std::vector<Want> W;
			for (size_t K = 0; K < Army.size(); ++K)
			{
				Unit& A = Army[K];
				A.X += A.Vx - Pan;
				A.Y += A.Vy;
				// (one in nine is out of sight for a while, as a hidden enemy is)
				if (K % 9 == 4 && F / 40 % 2 == 1) continue;
				W.push_back({ static_cast<int>(K), A.X, A.Y, A.W, 24.0, A.bMine });
			}
			const std::vector<Box> Taken = Furniture(Wd, Ht, false, F / 80 % 4);
			auto Start = std::chrono::steady_clock::now();
			const std::vector<Place>& P = Quick.Lay(W, Taken, Field, Dt);
			QuickMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			Start = std::chrono::steady_clock::now();
			const std::vector<Place>& Q = Slow.Lay(W, Taken, Field, Dt);
			SlowMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			for (size_t K = 0; K < W.size(); ++K)
			{
				const bool bSame = P.size() == Q.size() && P[K].X == Q[K].X && P[K].Y == Q[K].Y && P[K].bEdge == Q[K].bEdge && P[K].bAside == Q[K].bAside;
				Differ += bSame ? 0 : 1;
				Furthest = bSame || P.size() != Q.size() ? Furthest : std::max(Furthest, std::hypot(P[K].X - Q[K].X, P[K].Y - Q[K].Y));
			}
		}
		Check(Differ == 0, Say("%.0f names, %.0f frames: the same places as the plain way to the last digit (%.0f differ, the furthest by %.2f)", Names, Frames, Differ, Furthest));
		// (a crowd costs the plain way most and saves the quick way most; a few names cost either next to nothing)
		Check(QuickMs * (Names >= 90 ? 3.0 : 1.0) < SlowMs || SlowMs / Frames < 0.05, Say("%.0f names: %.3f ms a frame, the plain way %.3f", Names, QuickMs / Frames, SlowMs / Frames));
	}
}

int main(int Count, char** Words)
{
	std::printf("THE NAMES ON THE GENERAL'S SCREEN\n");
	Crowds();
	Flight(60.0);
	Flight(30.0);
	Scene(Count > 1 ? Words[1] : nullptr);
	Corners();
	Great(96, 1942);
	Great(96, 7, true);
	Great(160, 3);
	Great(30, 11);
	// (LAND_TAGS_SOAK=<how many>: that many more battles of every size, for a long look)
	if (const char* Soak = std::getenv("LAND_TAGS_SOAK"))
	{
		for (int K = 0; K < std::atoi(Soak); ++K) Great(12 + (K * 37) % 210, 1000u + static_cast<unsigned>(K), K % 2 == 1);
	}
	std::printf(Failed ? "%d checks FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
