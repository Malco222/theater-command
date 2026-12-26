// Ripe corn and dry grass that catch fire (Battle/LandGrassFire, the row "fieldfires"), tried with no engine: on a bare
// made-up field, where every rule of it can be held to the metre, and on the fields of whole recorded battles with their
// looks on. What is held:
//
//   it burns only what can burn, and stops at a lane; it runs with the wind, and slowly against it
//   it is the same whatever the frame rate; it goes out in the end, and then nothing of it is drawn
//   it does not catch near a man, and dies down before one who comes near it
//   a battle has only so many fires, squares, flames and cards; a shell sets a field on fire seldom, a phosphorus round oftener
//   what burnt off is told to the grass carpet once, all of it; the black skin lies just over the ground, its patches have
//   each their turn, and it is open where a shell has dug through it
//   the field's own words for what grows and lies there: a country's maize is counted (GrowthAt), open soil has its colour (SoilAt)
//
//   Tools/land_grass_fire/run.sh

#include "Battle/LandFeed.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandJson.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
	using LandGrassFire::Fires;
	using LandGrassFire::Growth;
	using LandGrassFire::Settings;
	using LandGrassFire::Spot;

	int Checks = 0, Failed = 0;

	void Check(bool bIs, const std::string& What)
	{
		++Checks;
		if (bIs) return;
		if (++Failed <= 30) std::printf("FAILED: %s\n", What.c_str());
	}

	double Ms(const std::chrono::steady_clock::time_point& From) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count(); }

	/** Corn all over but for a lane two squares wide at 500 m. */
	Settings Made(uint32_t Seed = 3)
	{
		Settings S;
		S.Wide = 800.0;
		S.Deep = 600.0;
		S.WindX = 3.0;
		S.WindY = 0.0;
		S.Seed = Seed;
		S.Grows = [](double X, double) { return X > 500.0 && X < 504.0 ? Growth::None : X > 700.0 ? Growth::Grass : Growth::Corn; };
		S.Ground = [](double X, double Y) { return 40.0 + 0.8 * std::sin(X / 23.0) + 0.6 * std::cos(Y / 31.0); };
		S.Shown = [](double, double) { return LandField::Rgb8{ 160, 132, 82 }; };
		return S;
	}

	LandVeil::View From(double X, double Y, double Z, double Lens = 50.0)
	{
		LandVeil::View V;
		V.X = X;
		V.Y = Y;
		V.Z = Z;
		V.Lens = Lens;
		V.SunX = 0.5;
		V.SunY = 0.5;
		V.SunZ = 0.7;
		V.Sight = 3500.0;
		return V;
	}

	/** How many coats of its cards lie over a picture that looks from V to (X, Y), the way level: what the chip pays for. Each
	 * card's four corners in the picture, and the part of forty by forty dots that lies between them. */
	double Coats(const std::vector<LandVeil::Card>& Cards, const LandVeil::View& V, double X, double Y)
	{
		constexpr int Dots = 40;
		const double Long = std::hypot(X - V.X, Y - V.Y), Ax = (X - V.X) / Long, Ay = (Y - V.Y) / Long;
		const double High = std::tan(0.5 * V.Lens * 3.14159265358979 / 180.0), Wide = High * 16.0 / 9.0;
		int In = 0;
		for (const LandVeil::Card& C : Cards)
		{
			double At[4][3], U[4], W[4], P[4][2];
			LandVeil::Corners(C, V, At, U, W);
			bool bBehind = false;
			for (int K = 0; K < 4; ++K)
			{
				const double Dx = At[K][0] - V.X, Dy = At[K][1] - V.Y, Off = Dx * Ax + Dy * Ay;
				bBehind |= Off < 0.5;
				P[K][0] = (Dx * Ay - Dy * Ax) / std::max(0.5, Off) / Wide;
				P[K][1] = (At[K][2] - V.Z) / std::max(0.5, Off) / High;
			}
			if (bBehind) continue;
			for (int A = 0; A < Dots; ++A)
				for (int B = 0; B < Dots; ++B)
				{
					const double Px = -1.0 + 2.0 * (A + 0.5) / Dots, Py = -1.0 + 2.0 * (B + 0.5) / Dots;
					bool bIn = false;
					for (int K = 0; K < 4; ++K)
					{
						const int N = (K + 1) % 4;
						if ((P[K][1] > Py) != (P[N][1] > Py) && Px < (P[N][0] - P[K][0]) * (Py - P[K][1]) / (P[N][1] - P[K][1]) + P[K][0]) bIn = !bIn;
					}
					In += bIn ? 1 : 0;
				}
		}
		return static_cast<double>(In) / (Dots * Dots);
	}

	void CardsHold(const Fires& F, const LandVeil::View& V, std::vector<LandVeil::Card>& Cards, const std::string& Where)
	{
		F.Cards(V, Cards);
		Check(static_cast<int>(Cards.size()) <= Fires::MostCards, Where + ": more cards than the mesh holds: " + std::to_string(Cards.size()));
		int Flames = 0;
		for (const LandVeil::Card& C : Cards)
		{
			Flames += C.Of == LandVeil::Show::Flame ? 1 : 0;
			const bool bWhole = std::isfinite(C.X + C.Y + C.Z + C.HalfWide + C.HalfHigh + C.Alpha + C.Picture + C.Ink[0] + C.Ink[1] + C.Ink[2] + C.Side + C.Above + C.Worn);
			Check(bWhole && C.Alpha >= 0.0 && C.Alpha <= 1.0, Where + ": a card that is no card");
		}
		Check(Flames <= Fires::MostFlames, Where + ": more flames than " + std::to_string(Fires::MostFlames));
		std::vector<LandVeil::Point> Points;
		LandVeil::LayCards(Cards, Fires::MostCards, V, Points);
		Check(Points.size() == 4u * static_cast<size_t>(Fires::MostCards), Where + ": the mesh changed its size");
	}

	void OnAMadeField()
	{
		// Nothing lit: nothing of it anywhere.
		{
			Fires F;
			F.Begin(Made());
			F.Ready();
			F.Step(5.0);
			std::vector<LandVeil::Card> Cards;
			F.Cards(From(300.0, 300.0, 45.0), Cards);
			const LandField::Rgb8 Own{ 1, 2, 3 }, Is = F.Inked(300.0, 300.0, Own);
			Check(!F.Alive() && Cards.empty() && F.Patches() == 0 && !F.Bare(300.0, 300.0) && F.TakeBared().empty() && F.TakeChanged(9, 99).empty(), "a field that nobody lit shows something");
			Check(Is.R == Own.R && Is.G == Own.G && Is.B == Own.B, "a field that nobody lit changed its colour");
			Check(!F.Light(502.0, 300.0) && !F.Light(-5.0, 10.0) && !F.Light(10.0, 900.0), "a lane, or nothing at all, caught fire");
			F.Keep({ { 300.0, 304.0 } });
			Check(!F.Light(300.0, 300.0), "it caught beside a man who lies there");
			Check(F.Light(330.0, 300.0) && F.Alive() && F.Lit() == 1, "ripe corn does not catch");
			Check(!F.Light(350.0, 300.0), "a second fire twenty metres from the first");
		}
		// The same whatever the frame rate, with the wind, and never over the lane.
		{
			Fires A, B;
			A.Begin(Made());
			B.Begin(Made());
			A.Light(440.0, 300.0);
			B.Light(440.0, 300.0);
			double WithIn30 = 0.0;
			for (int K = 0; K < 4800; ++K)
			{
				A.Step(0.0625);
				if (K == 30 * 16)
					for (int I = 0; I < 400; ++I) WithIn30 = A.CaughtAt(2.0 * I + 1.0, 301.0) >= 0.0 ? 2.0 * I + 1.0 - 440.0 : WithIn30;
			}
			for (int K = 0; K < 1200; ++K) B.Step(0.25);
			double West = 1e9, East = -1e9, South = 1e9, North = -1e9;
			bool bSame = true, bOver = false;
			int Many = 0;
			for (int J = 0; J < 300; ++J)
				for (int I = 0; I < 400; ++I)
				{
					const double X = 2.0 * I + 1.0, Y = 2.0 * J + 1.0, At = A.CaughtAt(X, Y);
					bSame &= At == B.CaughtAt(X, Y);
					if (At < 0.0) continue;
					++Many;
					bOver |= X > 500.0;
					West = std::min(West, X);
					East = std::max(East, X);
					South = std::min(South, Y);
					North = std::max(North, Y);
				}
			Check(bSame, "another frame rate, another fire");
			Check(!bOver, "it crossed a lane four metres wide");
			Check(East > 496.0, "it never reached the lane 60 m down the wind in five minutes");
			Check(Many <= Fires::CellsEach, "a fire bigger than the most: " + std::to_string(Many));
			std::printf("in five minutes, wind 3 m/s: %.0f m against the wind, %.0f m to the sides, %d squares; %.0f m with it in the first half minute\n", 440.0 - West, 0.5 * (North - South), Many, WithIn30);
			Check(WithIn30 >= 6.0 && WithIn30 <= 60.0, "it runs too slowly or too fast with the wind");
		}
		{
			Settings S = Made();
			S.Grows = [](double, double) { return Growth::Corn; };
			Fires F;
			F.Begin(S);
			F.Light(300.0, 300.0);
			for (int K = 0; K < 900; ++K) F.Step(0.1);
			double West = 300.0, East = 300.0;
			for (int J = 0; J < 300; ++J)
				for (int I = 0; I < 400; ++I)
					if (F.CaughtAt(2.0 * I + 1.0, 2.0 * J + 1.0) >= 0.0)
					{
						West = std::min(West, 2.0 * I + 1.0);
						East = std::max(East, 2.0 * I + 1.0);
					}
			Check(East - 300.0 > 2.0 * (300.0 - West), "it runs against the wind as fast as with it");
		}
		// Men: it does not catch where one lies, and dies down before one who comes.
		{
			Fires F;
			F.Begin(Made());
			F.Light(300.0, 300.0);
			for (int K = 0; K < 20; ++K) F.Step(0.25);
			const Spot Lies{ 318.0, 301.0 };
			std::vector<double> Before;
			auto Near = [&F, &Lies](std::vector<double>& Out)
			{
				Out.clear();
				for (int J = 0; J < 300; ++J)
					for (int I = 0; I < 400; ++I)
						if (std::hypot(2.0 * I + 1.0 - Lies.X, 2.0 * J + 1.0 - Lies.Y) < Fires::KeepMen) Out.push_back(F.CaughtAt(2.0 * I + 1.0, 2.0 * J + 1.0));
			};
			Near(Before);
			std::vector<double> After;
			// (as many times as it asks again: about 24 seconds of life after it came to him)
			for (int K = 0; K < 4 * 60; ++K)
			{
				F.Keep({ Lies });
				F.Step(0.25);
				Near(After);
				if (After != Before) break;
			}
			Check(After == Before, "it burnt over a man who lay before it");
			Fires G;
			G.Begin(Made());
			G.Light(300.0, 300.0);
			for (int K = 0; K < 24; ++K) G.Step(0.25);
			const double Was = G.HeatAt(300.0, 300.0);
			for (int K = 0; K < 6; ++K)
			{
				G.Keep({ { 301.0, 300.0 } });
				G.Step(0.25);
			}
			Check(Was > 0.5 && G.HeatAt(300.0, 300.0) < 0.35 * Was, "it did not die down before a man who came to it");
		}
		// So many and no more, out in the end, and every square that burnt told of once.
		{
			Fires F;
			F.Begin(Made(9));
			int Lit = 0;
			for (int K = 0; K < 60; ++K) Lit += F.Light(30.0 + 110.0 * (K % 7), 40.0 + 100.0 * (K / 7 % 6)) ? 1 : 0;
			Check(Lit == Fires::MostFires && F.Lit() == Lit, "fires in one battle: " + std::to_string(Lit));
			std::vector<LandVeil::Card> Cards;
			std::set<std::pair<int, int>> Told;
			std::set<int> Laid;
			int Twice = 0, MostCards = 0, MostWaiting = 0;
			double StepMs = 0.0, CardMs = 0.0, SkinMs = 0.0, StepAll = 0.0, CardAll = 0.0, SkinAll = 0.0;
			int Frames = 0;
			auto Hear = [&F, &Told, &Twice]()
			{
				std::set<std::pair<int, int>> Now;
				for (const Spot& At : F.TakeBared()) Twice += Now.insert({ static_cast<int>(At.X / Fires::BaredSide), static_cast<int>(At.Y / Fires::BaredSide) }).second ? 0 : 1;
				Told.insert(Now.begin(), Now.end());
			};
			for (; Frames < 60 * 600 && F.Alive(); ++Frames)
			{
				auto T0 = std::chrono::steady_clock::now();
				F.Step(1.0 / 30.0);
				const double Stepped = Ms(T0);
				StepMs = std::max(StepMs, Stepped);
				StepAll += Stepped;
				if (Frames % 24 == 0)
					Hear();
				T0 = std::chrono::steady_clock::now();
				for (const int P : F.TakeChanged(Frames % 7 == 0 ? 1 : 0, 4)) Laid.insert(P);
				const double Skinned = Ms(T0);
				SkinMs = std::max(SkinMs, Skinned);
				SkinAll += Skinned;
				if (Frames % 4 == 0)
				{
					const LandVeil::View V = From(400.0 + 300.0 * std::cos(Frames / 400.0), 300.0 + 200.0 * std::sin(Frames / 400.0), 42.0 + 30.0 * (Frames % 5), 30.0 + Frames % 50);
					T0 = std::chrono::steady_clock::now();
					F.Cards(V, Cards);
					const double Carded = Ms(T0);
					CardMs = std::max(CardMs, Carded);
					CardAll += 4.0 * Carded;
					MostCards = std::max(MostCards, static_cast<int>(Cards.size()));
					if (Frames % 60 == 0) CardsHold(F, V, Cards, "five fires");
				}
				MostWaiting = std::max(MostWaiting, F.Patches() - static_cast<int>(Laid.size()));
			}
			Check(!F.Alive(), "it burns for ever");
			F.Cards(From(400.0, 300.0, 60.0), Cards);
			Check(Cards.empty() && F.Burning() == 0, "something of it is drawn after it is out");
			Hear();
			Check(Twice == 0, "a square of the carpet told of twice at once: " + std::to_string(Twice));
			int Burnt = 0, Missed = 0;
			for (int J = 0; J < 300; ++J)
				for (int I = 0; I < 400; ++I)
				{
					const double X = 2.0 * I + 1.0, Y = 2.0 * J + 1.0;
					if (F.CaughtAt(X, Y) < 0.0) continue;
					++Burnt;
					Missed += Told.count({ static_cast<int>(X / Fires::BaredSide), static_cast<int>(Y / Fires::BaredSide) }) ? 0 : 1;
				}
			Check(Missed == 0 && Burnt == F.Burnt(), "burnt squares that the carpet never heard of: " + std::to_string(Missed));
			while (!F.TakeChanged(1, 40).empty()) {}
			Check(static_cast<int>(Laid.size()) == F.Patches(), "patches of black ground never laid: " + std::to_string(F.Patches() - static_cast<int>(Laid.size())));
			std::printf("five fires at once: %d squares burnt in %.0f s, %d patches of black ground, %d of them waiting at the most, %d cards at the most; a frame's step %.4f ms (%.3f at the most), cards %.4f (%.3f), black ground %.4f (%.3f)\n",
				Burnt, Frames / 30.0, F.Patches(), MostWaiting, MostCards, StepAll / Frames, StepMs, CardAll / Frames, CardMs, SkinAll / Frames, SkinMs);

			// The skin: just over the ground, facing up, and black where Bare says that nothing stands.
			const Settings S = Made(9);
			double Low = 1e9, High = -1e9, Up = 1.0;
			size_t Points = 0;
			for (int P = 0; P < F.Patches(); ++P)
			{
				const LandField::Mesh& M = F.Skin(P);
				Points += M.Points();
				for (size_t K = 0; K < M.Points(); ++K)
				{
					const double Over = M.Positions[3 * K + 2] - S.Ground(M.Positions[3 * K], M.Positions[3 * K + 1]);
					Low = std::min(Low, Over);
					High = std::max(High, Over);
					Up = std::min(Up, static_cast<double>(M.Normals[3 * K + 2]));
				}
				for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
				{
					const float* A = &M.Positions[3 * M.Triangles[K]];
					const float* B = &M.Positions[3 * M.Triangles[K + 1]];
					const float* C = &M.Positions[3 * M.Triangles[K + 2]];
					Check((B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]) > 0.0f, "a triangle of the skin faces down");
				}
			}
			Check(Points > 0 && Low > 0.0 && High < 0.08 && Up > 0.9, "the skin lies " + std::to_string(Low) + " to " + std::to_string(High) + " m over the ground");
			const LandField::Rgb8 Own{ 160, 132, 82 };
			int Dark = 0, Stands = 0;
			for (int J = 0; J < 300; ++J)
				for (int I = 0; I < 400; ++I)
				{
					const double X = 2.0 * I + 1.0, Y = 2.0 * J + 1.0;
					const LandField::Rgb8 Is = F.Inked(X, Y, Own);
					const bool bBare = F.Bare(X, Y), bBlack = Is.R + Is.G + Is.B < 330;
					Dark += bBare && bBlack ? 1 : 0;
					Stands += bBare ? 1 : 0;
					if (F.CaughtAt(X, Y) < 0.0 && !bBare) continue;
				}
			Check(Stands > 0 && Dark > 0.8 * Stands, "bare ground that is not black: " + std::to_string(Stands - Dark) + " of " + std::to_string(Stands));
		}
		// What the chip pays: one field alight, the film's eye close by, farther off, and the general's over it.
		{
			Fires F;
			F.Begin(Made(21));
			F.Light(300.0, 300.0);
			double Sum[3] = {}, Most[3] = {};
			int Many = 0;
			std::vector<LandVeil::Card> Cards;
			for (int K = 0; K < 3600; ++K)
			{
				F.Step(0.1);
				if (K % 100 != 99) continue;
				++Many;
				const double Turn = K / 500.0, Cx = 330.0, Cy = 300.0;
				const double Off[3] = { 70.0, 180.0, 260.0 }, Up[3] = { 2.0, 6.0, 120.0 };
				for (int E = 0; E < 3; ++E)
				{
					const LandVeil::View V = From(Cx + Off[E] * std::cos(Turn), Cy + Off[E] * std::sin(Turn), 40.0 + Up[E], 40.0);
					F.Cards(V, Cards);
					const double Is = Coats(Cards, V, Cx, Cy);
					Sum[E] += Is;
					Most[E] = std::max(Most[E], Is);
				}
			}
			std::printf("a burning field's cards over a picture, in coats: from 70 m %.2f (%.2f at the most), from 180 m %.2f (%.2f), the general's from 290 m %.2f (%.2f)\n", Sum[0] / Many, Most[0], Sum[1] / Many, Most[1], Sum[2] / Many, Most[2]);
			Check(Sum[0] / Many < 2.0 && Most[0] < 3.5 && Sum[1] / Many < 0.8 && Sum[2] / Many < 0.25, "a burning field covers the picture too often over");
		}
		// A shell digs through burnt ground: the skin is open there.
		{
			Settings S = Made();
			bool bDug = false;
			const auto InHole = [](double X, double Y) { return std::hypot(X - 306.0, Y - 300.0) < 2.5; };
			S.Dug = [&bDug, &InHole](double X, double Y) { return bDug && InHole(X, Y); };
			Fires F;
			F.Begin(S);
			F.Light(300.0, 300.0);
			for (int K = 0; K < 400; ++K) F.Step(0.1);
			while (!F.TakeChanged(9, 99).empty()) {}
			auto Inside = [&F, &InHole]()
			{
				int Many = 0;
				for (int P = 0; P < F.Patches(); ++P)
					for (const uint32_t T : F.Skin(P).Triangles) Many += InHole(F.Skin(P).Positions[3 * T], F.Skin(P).Positions[3 * T + 1]) ? 1 : 0;
				return Many;
			};
			Check(Inside() > 0, "no black ground where it burnt for forty seconds");
			bDug = true;
			F.Struck(306.0, 300.0, 4.0);
			while (!F.TakeChanged(9, 99).empty()) {}
			Check(Inside() == 0, "black ground hangs over a shell hole");
		}
		// Shells.
		{
			Settings S = Made();
			S.Wide = S.Deep = 60.0;
			S.Grows = [](double, double) { return Growth::Corn; };
			int By[3] = {};
			const int Tries = 6000;
			for (int K = 0; K < Tries; ++K)
			{
				const double X = 5.0 + std::fmod(K * 7.31, 50.0), Y = 5.0 + std::fmod(K * 3.17, 50.0);
				Fires A, B, C;
				A.Begin(S);
				B.Begin(S);
				C.Begin(S);
				By[0] += A.FromShell(X, Y, 50.0, false) ? 1 : 0;
				By[1] += B.FromShell(X, Y, 105.0, false) ? 1 : 0;
				By[2] += C.FromShell(X, Y, 81.0, true) ? 1 : 0;
			}
			std::printf("fields set on fire by 1,000 shells in ripe corn: %.1f by 105 mm, %.1f by phosphorus\n", 1000.0 * By[1] / Tries, 1000.0 * By[2] / Tries);
			Check(By[0] == 0 && By[1] > 0.008 * Tries && By[1] < 0.022 * Tries && By[2] > 0.15 * Tries && By[2] < 0.25 * Tries, "shells set fields on fire too often or too seldom");
			Fires F;
			S.Wide = S.Deep = 2000.0;
			F.Begin(S);
			for (int K = 0; K < 20000; ++K) F.FromShell(std::fmod(K * 97.31, 2000.0), std::fmod(K * 53.17, 2000.0), 105.0, false);
			Check(F.Lit() == Fires::FromShells, "shells lit " + std::to_string(F.Lit()) + " fires");
			Check(F.Light(1000.0, 1000.0) || F.Light(300.0, 1700.0) || F.Light(1700.0, 300.0), "no room left for a burning tank's fire");
		}
	}

	/** The same field laid on the dry steppe of Mongolia: its fields of corn are hay meadows there, a little greener than the
	 * grass round them, and a fire goes on from the one into the other. */
	void OnTheSteppe(const std::string& Path)
	{
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!LandJson::ReadFile(Path, Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "cannot read " + Path + " " + Error);
			return;
		}
		LandField::Field Of = LandSight::FieldOf(Rec);
		if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Of.Trial = V;
		Check(LandField::Ground(Of).OverAll() != LandField::LiesOver::Grass, "the recording's own farmland counts as steppe");
		Of.Steppe.bOn = false; // (the black earth's corn country, which the recording asks for)
		Of.Look = "mongolia";
		const LandField::Ground G(Of);
		Check(G.OverAll() == LandField::LiesOver::Grass, "no dry steppe in Mongolia");
		const auto Grows = LandGrassFire::GrowsOn(G, false);
		int Hay = 0, HayDry = 0, Grass = 0, GrassDry = 0;
		for (double Y = 10.0; Y < Of.Depth(); Y += 20.0)
			for (double X = 10.0; X < Of.Width(); X += 20.0)
			{
				const LandField::Drawn What = G.At(X, Y).What;
				const bool bDry = Grows(X, Y) != Growth::None;
				if (What == LandField::Drawn::Crop) { ++Hay; HayDry += bDry ? 1 : 0; }
				if (What == LandField::Drawn::Pasture || What == LandField::Drawn::Rough) { ++Grass; GrassDry += bDry ? 1 : 0; }
			}
		std::printf("the same field as dry steppe: %d of %d places of its meadows burn, %d of %d of the grass round them\n", HayDry, Hay, GrassDry, Grass);
		Check(Hay > 100 && Grass > 100 && 2.0 * HayDry / std::max(1, Hay) > static_cast<double>(GrassDry) / std::max(1, Grass), "on the steppe a fire stops at a meadow's edge");
	}

	void OnARecordedField(const std::string& Path)
	{
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!LandJson::ReadFile(Path, Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "cannot read " + Path + " " + Error);
			return;
		}
		LandField::Field Of = LandSight::FieldOf(Rec);
		if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Of.Trial = V;
		const LandField::Ground G(Of);
		const auto Grows = LandGrassFire::GrowsOn(G, false), Wet = LandGrassFire::GrowsOn(G, true);
		const double Wide = Of.Width(), Deep = Of.Depth();
		int Corn = 0, Grass = 0, All = 0, InRain = 0;
		std::vector<Spot> Dry;
		for (double Y = 10.0; Y < Deep; Y += 20.0)
			for (double X = 10.0; X < Wide; X += 20.0)
			{
				const Growth Is = Grows(X, Y);
				++All;
				Corn += Is == Growth::Corn ? 1 : 0;
				Grass += Is == Growth::Grass ? 1 : 0;
				InRain += Wet(X, Y) != Growth::None ? 1 : 0;
				if (Is != Growth::None) Dry.push_back({ X, Y });
			}
		const std::string Name = Path.substr(Path.find_last_of('/') + 1);
		std::printf("%s: %.0f %% of the field is ripe corn, %.0f %% dry grass\n", Name.c_str(), 100.0 * Corn / All, 100.0 * Grass / All);
		Check(InRain == 0, Name + ": it burns in the rain");
		// Soil is as brown as straw and does not burn, and neither does the thaw's mud (the tester's round three: flames over the
		// furrows of a March field).
		{
			const auto Soil = [](LandField::Lies L) { return L == LandField::Lies::Ploughed || L == LandField::Lies::Planted || L == LandField::Lies::Beet || L == LandField::Lies::Paved; };
			int OnSoil = 0, Turned = 0, InMud = 0, Open = 0;
			LandField::Field Thaw = Of;
			Thaw.Weather = "mud";
			const LandField::Ground Muddy(Thaw);
			const auto GrowsMuddy = LandGrassFire::GrowsOn(Muddy, false);
			for (double Y = 7.0; Y < Deep; Y += 14.0)
				for (double X = 7.0; X < Wide; X += 14.0)
				{
					const bool bSoil = Soil(G.LiesAt(X, Y));
					Turned += bSoil ? 1 : 0;
					OnSoil += bSoil && Grows(X, Y) != Growth::None ? 1 : 0;
					if (std::string(Muddy.At(X, Y).Fx) != "mud") continue;
					++Open;
					InMud += GrowsMuddy(X, Y) != Growth::None ? 1 : 0;
				}
			std::printf("  turned or planted soil at %d places, burning at %d; mud in the thaw at %d, burning at %d\n", Turned, OnSoil, Open, InMud);
			Check(OnSoil == 0, Name + ": ploughed or planted soil burns");
			Check(InMud == 0, Name + ": the thaw's mud burns");
			Check(Open > 0, Name + ": no mud in the thaw to try");
			// (SoilAt, the colour a vehicle's dust leans to: trodden and ploughed earth, and only that)
			int Bare = 0, Wrong = 0;
			for (double Y = 7.0; Y < Deep; Y += 14.0)
				for (double X = 7.0; X < Wide; X += 14.0)
				{
					LandField::Rgb8 Is{ 1, 2, 3 };
					const LandField::Drawn What = G.At(X, Y).What;
					const bool bTrodden = What == LandField::Drawn::Lane || What == LandField::Drawn::Village || What == LandField::Drawn::Yard, bSays = G.SoilAt(X, Y, Is);
					const LandField::Rgb8 Own = G.ShownAt(X, Y);
					Bare += bSays ? 1 : 0;
					if (bSays ? !(bTrodden || G.LiesAt(X, Y) == LandField::Lies::Ploughed) || Is.R != Own.R || Is.G != Own.G || Is.B != Own.B : bTrodden && G.OverAll() != LandField::LiesOver::Snow) ++Wrong;
				}
			std::printf("  bare soil at %d places, wrong at %d\n", Bare, Wrong);
			Check(Wrong == 0 && (Bare > 0 || G.OverAll() == LandField::LiesOver::Snow), Name + ": what soil lies open is told wrong");
			// (LiesAt says what the fields' map says, point for point, where that map has a word)
			const LandField::Ground::FieldMap Map = G.MapFields();
			int Same = 0, Other = 0;
			for (int J = 3; J < Map.H; J += 7)
				for (int I = 3; I < Map.W; I += 7)
				{
					const int Is = Map.Px[(static_cast<size_t>(J) * static_cast<size_t>(Map.W) + static_cast<size_t>(I)) * 4 + 1] / 32;
					if (Is == 0 || Is == static_cast<int>(LandField::Lies::Paved)) continue;
					const LandField::Lies Told = G.LiesAt(Map.X0 + (I + 0.5) * Map.Metre, Map.Y0 + (J + 0.5) * Map.Metre);
					const bool bBeet = Is == static_cast<int>(LandField::Lies::Beet) && Told == LandField::Lies::Planted;
					++(static_cast<int>(Told) == Is || bBeet ? Same : Other);
				}
			std::printf("  what lies there, against the fields' map: %d the same, %d other\n", Same, Other);
			Check(Other * 1000 <= Same, Name + ": LiesAt and the fields' map differ");
		}
		if (Dry.empty()) return;
		Settings S;
		S.Wide = Wide;
		S.Deep = Deep;
		S.WindX = 2.6;
		S.WindY = 1.2;
		S.Seed = 11;
		S.Grows = Grows;
		S.Ground = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
		S.Shown = [&G](double X, double Y) { return G.ShownAt(X, Y); };
		Fires F;
		F.Begin(S);
		F.Ready();
		for (size_t K = 0; K < 40 && F.Lit() < Fires::MostFires; ++K) F.Light(Dry[(K * 7919u) % Dry.size()].X, Dry[(K * 7919u) % Dry.size()].Y);
		Check(F.Lit() > 1, Name + ": hardly a field catches");
		double RowMs = 0.0, LayMs = 0.0, PaintMs = 0.0, StepMs = 0.0, CardMs = 0.0, StepAll = 0.0, CardAll = 0.0;
		std::vector<LandVeil::Card> Cards;
		std::map<int, LandField::ThinPaint> Known;
		double PaintAll = 0.0;
		const int Frames = 30 * 200;
		for (int K = 0; K < Frames; ++K)
		{
			auto T0 = std::chrono::steady_clock::now();
			F.Step(1.0 / 30.0);
			double Took = Ms(T0);
			StepAll += Took;
			StepMs = std::max(StepMs, Took);
			T0 = std::chrono::steady_clock::now();
			F.TakeChanged(0, 4);
			RowMs = std::max(RowMs, Ms(T0));
			if (K % 4 == 0)
			{
				T0 = std::chrono::steady_clock::now();
				const std::vector<int> Changed = F.TakeChanged(1, 0);
				LayMs = std::max(LayMs, Ms(T0));
				for (const int P : Changed)
				{
					LandField::ThinPaint& Thin = Known[P]; // (kept from one laying to the next, as the game keeps it)
					Thin.Burnt = { { 0u, static_cast<uint32_t>(F.Skin(P).Points()) } };
					T0 = std::chrono::steady_clock::now();
					G.UnpaintLaid(F.Skin(P), LandField::Rgb8{ 90, 70, 50 }, Thin);
					Took = Ms(T0);
					PaintMs = std::max(PaintMs, Took);
					PaintAll += Took;
				}
				T0 = std::chrono::steady_clock::now();
				F.Cards(From(F.LitAt(0).X - 60.0, F.LitAt(0).Y - 30.0, G.DrawnZ(F.LitAt(0).X, F.LitAt(0).Y) + 6.0), Cards);
				Took = Ms(T0);
				CardAll += 4.0 * Took;
				CardMs = std::max(CardMs, Took);
			}
		}
		int Wrong = 0, Burnt = 0;
		for (double Y = 1.0; Y < Deep; Y += 2.0)
			for (double X = 1.0; X < Wide; X += 2.0)
			{
				if (F.CaughtAt(X, Y) < 0.0) continue;
				++Burnt;
				const LandField::Drawn What = G.At(X, Y).What;
				Wrong += What == LandField::Drawn::Water || What == LandField::Drawn::Floor || What == LandField::Drawn::Wall || What == LandField::Drawn::Bank ? 1 : 0;
			}
		Check(Wrong == 0, Name + ": water, a house or a bank burnt: " + std::to_string(Wrong));
		std::printf("%s: %d fires, %d squares burnt in 200 s; ms a frame: step %.4f (%.3f at the most), cards %.4f (%.3f), four rows of a new patch %.3f at the most, a patch laid %.3f, its paint %.4f (%.3f)\n", Name.c_str(), F.Lit(), Burnt,
			StepAll / Frames, StepMs, CardAll / Frames, CardMs, RowMs, LayMs, PaintAll / Frames, PaintMs);
	}

	/** A recorded battle's field laid in Iowa in August: its maize, no slab of blades but a mesh of its own, is counted as
	 * what grows there (GrowthAt), or the film camera stands inside it. */
	void InTheCornBelt(const std::string& Path)
	{
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!LandJson::ReadFile(Path, Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "cannot read " + Path + " " + Error);
			return;
		}
		LandField::Field Of = LandSight::FieldOf(Rec);
		if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Of.Trial = V;
		Of.Lat = 41.6;
		Of.Lon = -93.6;
		Of.Month = 8;
		const LandField::Ground G(Of);
		int Tall = 0, Low = 0;
		std::vector<LandField::Placed> Near;
		for (double Y = 40.0; Y < Of.Depth(); Y += 45.0)
			for (double X = 40.0; X < Of.Width(); X += 45.0)
			{
				Near.clear();
				G.Clutter(X, Y, X + 2.0, Y + 2.0, Near);
				for (const LandField::Placed& P : Near)
				{
					const double High = static_cast<double>(G.BaseOf(P.Kind).Height) * static_cast<double>(P.ScaleZ);
					if (P.Kind < LandField::Base::Clut0 || High < 1.8) continue;
					const double Px = static_cast<double>(P.X), Py = static_cast<double>(P.Y);
					++Tall;
					if (G.GrowthAt(Px, Py) < High - 0.15) ++Low;
				}
			}
		std::printf("  Iowa: %d clumps of maize over 1.8 m, %d told too low\n", Tall, Low);
		Check(Tall > 50 && Low == 0, "Iowa: standing maize is not counted as what grows there");
	}
}

int main(int Many, char** Is)
{
	OnAMadeField();
	for (int K = 1; K < Many; ++K) OnARecordedField(Is[K]);
	if (Many > 1) OnTheSteppe(Is[1]);
	if (Many > 2) InTheCornBelt(Is[2]);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
