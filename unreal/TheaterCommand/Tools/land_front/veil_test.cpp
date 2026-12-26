// The war beyond the field and the smoke over a long fight, tried with no engine (Tools/land_front/run.sh): Battle/LandFront
// (the row "farfront"), Battle/LandPall ("battlesmoke") and Battle/LandVeil, the cards both are drawn with.
//
// Held: the same battle has the same war round it, and nothing of it ever stands on the field, moves over it low or bursts
// near it; a skirmish has less of it than two corps; nothing pops; the smoke comes from what was fired and burnt and from
// nothing else, thins out by itself once the guns are silent, and never hides the field from his view; what is laid is
// always as many points, all of them numbers; and what it costs.
#include "Battle/LandVeil.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	int Failed = 0, Checked = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checked;
		if (bOk) return;
		++Failed;
		if (Failed < 30) std::printf("  FAILED: %s\n", What.c_str());
	}

	bool Whole(const std::vector<LandVeil::Point>& All)
	{
		for (const LandVeil::Point& P : All)
			for (const float N : { P.X, P.Y, P.Z, P.U, P.V, P.Of, P.Picture, P.Side, P.Above, P.Worn, P.Gain })
				if (!std::isfinite(N) || std::fabs(N) > 1e6f) return false;
		return true;
	}

	bool Same(const std::vector<LandVeil::Point>& A, const std::vector<LandVeil::Point>& B)
	{
		if (A.size() != B.size()) return false;
		for (size_t K = 0; K < A.size(); ++K)
			if (A[K].X < B[K].X || A[K].X > B[K].X || A[K].Y < B[K].Y || A[K].Y > B[K].Y || A[K].Z < B[K].Z || A[K].Z > B[K].Z || A[K].A != B[K].A || A[K].R != B[K].R || A[K].Picture < B[K].Picture || A[K].Picture > B[K].Picture) return false;
		return true;
	}

	double Ms(const std::chrono::steady_clock::time_point& From) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count(); }

	/** How far a place lies outside a field of Wide by Deep metres: under 0, on it. */
	double Outside(double X, double Y, double Wide, double Deep)
	{
		const double Dx = std::max(-X, X - Wide), Dy = std::max(-Y, Y - Deep);
		return Dx > 0.0 && Dy > 0.0 ? std::hypot(Dx, Dy) : std::max(Dx, Dy);
	}

	void FarFront()
	{
		int Fewest = 1 << 30, Most = 0, Small = 0, Big = 0;
		double Nearest = 1e9, LowOver = 1e9, Farthest = 0.0, Dearest = 0.0;
		for (uint32_t Seed = 1; Seed <= 60; ++Seed)
			for (const double Size : { 0.0, 0.35, 1.0 })
			{
				LandFront::Settings S;
				S.Seed = Seed;
				S.Size = Size;
				S.Wide = 1200.0 + 137.0 * (Seed % 17);
				S.Deep = 900.0 + 111.0 * (Seed % 13);
				const double Turn = 0.7 * Seed;
				S.FaceX = std::sin(Turn);
				S.FaceY = std::cos(Turn);
				S.WindX = 6.0 * std::cos(1.3 * Seed);
				S.WindY = 6.0 * std::sin(1.3 * Seed);
				S.Dark = Seed % 5 == 0 ? 1.0 : 0.0;
				S.Wet = Seed % 7 == 0 ? 1.0 : 0.0;
				S.Dust = Seed % 3 == 0 ? 1.0 : 0.3;
				const std::string Where = "seed " + std::to_string(Seed) + ", size " + std::to_string(Size);
				const std::vector<LandFront::Piece> All = LandFront::Make(S), Again = LandFront::Make(S);
				const int Many = static_cast<int>(All.size());
				Fewest = std::min(Fewest, Many);
				Most = std::max(Most, Many);
				(Size < 0.1 ? Small : Size > 0.9 ? Big : Most) += Size < 0.1 || Size > 0.9 ? Many : 0;
				LandVeil::View V;
				V.X = 0.5 * S.Wide;
				V.Y = 0.2 * S.Deep;
				V.Z = 60.0;
				std::vector<LandVeil::Point> One, Two;
				LandVeil::LayFront(All, 77.7, V, One);
				LandVeil::LayFront(Again, 77.7, V, Two);
				Check(Same(One, Two), Where + ": not the same war twice");
				Check(One.size() == 4 * All.size() && Whole(One), Where + ": not a whole mesh");
				double Off = 1e300;
				int AllFell = 0, AllEmpty = 0;
				int Next_ = 0; // (a column's stretches follow each other: LayFront goes by it)
				for (const LandFront::Piece& P : All)
				{
					Check(P.Of == LandFront::Kind::Plume ? P.Stretch == Next_ : Next_ == 0, Where + ": a column's stretches out of their order");
					Next_ = P.Of == LandFront::Kind::Plume ? (P.Stretch + 1) % LandFront::Stretches : 0;
					Check(P.Away <= Off + 1e-6, Where + ": not the farthest first");
					Off = P.Away;
					const double Out = Outside(P.X, P.Y, S.Wide, S.Deep);
					Nearest = std::min(Nearest, Out);
					Farthest = std::max(Farthest, P.Away);
					// (the columns stand 420 m beyond the field's edge at the least, the barrages on the next ridge 240 m, a gun's fall
					// about each place 22 m; the dust over shelled ground is out there with them)
					const bool bShelled = P.Of == LandFront::Kind::Burst || (P.Of == LandFront::Kind::Lies && P.High < 0.2);
					Check(Out > (bShelled ? 215.0 : 380.0), Where + ": a piece near the field, " + std::to_string(Out) + " m");
					if (P.Of == LandFront::Kind::Burst)
					{
						// (no two shells of one gun alike: over ten minutes some turns empty, the big ones thrice the small, and never on one
						// spot; all of them out there, their feet on the land)
						int Fell = 0, Empty = 0, Places = 0;
						double Least = 1e300, Largest = 0.0;
						std::vector<std::array<double, 2>> Spots;
						for (int Shell = 0; Shell < 24; ++Shell)
						{
							bool bFell = false;
							for (double At = 0.5; At < P.Period && !bFell; At += 1.0)
							{
								const LandFront::Seen Is = LandFront::At(P, Shell * P.Period - P.Phase + At, V.X, V.Y, 1e6);
								if (!Is.bShown) continue;
								bFell = true;
								Least = std::min(Least, Is.HalfWide);
								Largest = std::max(Largest, Is.HalfWide);
								bool bNew = true;
								for (const std::array<double, 2>& Of : Spots) bNew = bNew && std::hypot(Of[0] - Is.X, Of[1] - Is.Y) > 12.0;
								if (bNew) Spots.push_back({ Is.X, Is.Y });
								Check(std::fabs(Is.Z - Is.HalfHigh) < 0.2 * Is.HalfHigh + 3.0, Where + ": a far burst off the ground");
							}
							++(bFell ? Fell : Empty);
						}
						Places = static_cast<int>(Spots.size());
						AllFell += Fell;
						AllEmpty += Empty;
						Check(Fell >= 5, Where + ": a far gun that hardly fires, " + std::to_string(Fell) + " of 24");
						Check(Places >= 2, Where + ": far shells on the same spot, " + std::to_string(Places) + " places");
						Check(Largest > 1.6 * Least, Where + ": far shells all of a size");
						for (const std::array<double, 3>& At : P.Falls) Check(Outside(At[0], At[1], S.Wide, S.Deep) > 170.0, Where + ": a far shell near the field, " + std::to_string(Outside(At[0], At[1], S.Wide, S.Deep)) + " m");
					}
					if (P.Of == LandFront::Kind::Flash) Check(P.Life <= 0.35, Where + ": a flash that stays");
					// (a standing column: its stretches hang together, its foot in the ground and lost in the smoke there, and
					// nothing left where it ends)
					if (P.Of == LandFront::Kind::Plume)
					{
						LandVeil::Card C, Next;
						const bool bShown = LandVeil::OfPiece(P, 31.7, V, C);
						Check(C.bBand && C.Picture >= 0.0 && C.Picture < LandFront::PlumePictures, Where + ": a column without its film");
						for (int K = 0; K < 4; ++K)
							Check(std::fabs(C.Sides[K]) + C.Aboves[K] <= 1.0 + 1e-9 && C.Aboves[K] >= 0.0 && C.Worns[K] >= 0.0 && C.Worns[K] < 0.9 && C.Dims[K] > 0.5 && C.Dims[K] <= 1.0, Where + ": a column lit wrongly");
						if (P.Stretch == 0) Check(bShown && C.At[3][2] < P.Z + 1.0 && C.At[2][2] < P.Z + 1.0 && C.Spot[3] > 0.95 && C.Spot[3] < 1.0, Where + ": a column that stands off the ground");
						if (P.Stretch == 0) Check(C.Alphas[2] < 1e-9 && C.Alphas[3] < 1e-9 && (C.Alphas[0] > 0.0 || P.Away > 3000.0), Where + ": a column cut off sharp at its foot");
						if (P.Stretch + 1 == LandFront::Stretches) Check(C.Alphas[0] < 1e-6 && C.Alphas[1] < 1e-6 && C.Spot[0] < 0.001, Where + ": a column cut off at its top");
						else
						{
							LandFront::Piece On = P;
							++On.Stretch;
							LandVeil::OfPiece(On, 31.7, V, Next);
							double Gap = 0.0;
							for (int A = 0; A < 3; ++A) Gap = std::max({ Gap, std::fabs(C.At[0][A] - Next.At[3][A]), std::fabs(C.At[1][A] - Next.At[2][A]) });
							Check(Gap < 1e-6 && std::fabs(C.Alphas[0] - Next.Alphas[3]) < 1e-9 && std::fabs(C.Sides[0] - Next.Sides[3]) < 1e-9 && std::fabs(C.Spot[0] - Next.Spot[3]) < 1e-12, Where + ": a gap in a column");
						}
						// (never crossed over itself: its right hand stays to the right all the way up)
						const double Rx = (C.At[1][0] - C.At[0][0]) * (C.At[2][0] - C.At[3][0]) + (C.At[1][1] - C.At[0][1]) * (C.At[2][1] - C.At[3][1]) + (C.At[1][2] - C.At[0][2]) * (C.At[2][2] - C.At[3][2]);
						Check(Rx > 0.0, Where + ": a column turned over");
						// (nor folded over itself on the picture, which would lay two coats of it along a line: both its triangles turn the
						// same way round for the eye, wherever that stands on the field)
						for (int K = 0; K < 6 && P.Stretch + 1 < LandFront::Stretches; ++K)
						{
							LandVeil::View Eye = V;
							Eye.X = S.Wide * (0.1 + 0.16 * K);
							Eye.Y = S.Deep * (K % 2 ? 0.85 : 0.15);
							Eye.Z = K % 3 ? 4.0 : 90.0;
							if (!LandVeil::OfPiece(P, 31.7 + 23.0 * K, Eye, C)) continue;
							const auto Round = [&C, &Eye](int A, int B, int D) {
								double N[3][3];
								for (int Row = 0; Row < 3; ++Row)
								{
									const double(&At)[3] = C.At[Row == 0 ? A : Row == 1 ? B : D];
									N[Row][0] = At[0] - Eye.X;
									N[Row][1] = At[1] - Eye.Y;
									N[Row][2] = At[2] - Eye.Z;
								}
								return N[0][0] * (N[1][1] * N[2][2] - N[1][2] * N[2][1]) - N[0][1] * (N[1][0] * N[2][2] - N[1][2] * N[2][0]) + N[0][2] * (N[1][0] * N[2][1] - N[1][1] * N[2][0]);
							};
							const bool bRound = Round(0, 1, 2) > 0.0;
							Check((Round(0, 2, 3) > 0.0) == bRound && (Round(0, 1, 3) > 0.0) == bRound && (Round(1, 2, 3) > 0.0) == bRound, Where + ": a column folded over itself");
						}
					}
					// (a column's smoke may lean out over the field: high over it, never down on it)
					for (int K = 0; K < 8; ++K)
					{
						const double T = P.Phase + (K + 0.5) / 8.0 * P.Life;
						const LandFront::Seen At = LandFront::At(P, P.Period - std::fmod(T, P.Period), V.X, V.Y, V.Sight);
						if (!At.bShown || Outside(At.X, At.Y, S.Wide, S.Deep) > At.HalfWide) continue;
						LowOver = std::min(LowOver, At.Z - At.HalfHigh);
						Check(At.Z - At.HalfHigh > 60.0 || At.Alpha < 0.01, Where + ": far smoke down on the field");
					}
				}
				Check(AllEmpty * 100 > 15 * (AllFell + AllEmpty) && AllEmpty * 100 < 42 * (AllFell + AllEmpty), Where + ": " + std::to_string(AllEmpty) + " of " + std::to_string(AllFell + AllEmpty) + " turns of the far guns empty");
				// (nothing pops: from one laying to the next, flashes apart, no piece's thickness jumps)
				std::vector<double> Was(All.size(), -1.0);
				const auto From = std::chrono::steady_clock::now();
				int Laid = 0;
				for (double T = 0.0; T < 12.0; T += 0.045, ++Laid)
				{
					LandVeil::LayFront(All, T, V, One);
					if (Seed > 6) continue;
					for (size_t K = 0; K < All.size(); ++K)
					{
						if (All[K].Of == LandFront::Kind::Flash) continue;
						const double Now = One[4 * K].A / 255.0;
						// (a shell burst is there at once, as shell bursts are, and goes as smoke does)
						const double Jump = All[K].Of == LandFront::Kind::Burst ? Was[K] - Now : std::fabs(Now - Was[K]);
						if (Was[K] >= 0.0) Check(Jump < 0.16, Where + ": a piece pops by " + std::to_string(Now - Was[K]));
						Was[K] = Now;
					}
				}
				Dearest = std::max(Dearest, Ms(From) / Laid);
			}
		Check(Big > 1.5 * Small, "two corps have no bigger war round them than a skirmish");
		Check(Most <= 700, "more pieces than the skyline's budget: " + std::to_string(Most));
		std::printf("the skyline: %d to %d pieces a battle (a skirmish %d, two corps %d on average), %.0f m from the field at the nearest, %.1f km at the farthest; laid in %.3f ms at the dearest\n", Fewest, Most, Small / 60, Big / 60, Nearest, Farthest / 1000.0, Dearest);
	}

	/** How much of a picture (160 by 90, 40 degrees upright) the laid cards cover, and with how many coats. */
	struct Cover { double Any = 0.0, Two = 0.0, Hidden = 0.0; };
	Cover CoverOf(const std::vector<LandVeil::Point>& All, const LandVeil::View& V, double Heading, double Pitch)
	{
		constexpr int W = 160, H = 90;
		std::vector<int> Coats(W * H, 0);
		std::vector<double> Clear(W * H, 1.0);
		const double Ch = std::cos(Heading), Sh = std::sin(Heading), Cp = std::cos(Pitch), Sp = std::sin(Pitch), F = 0.5 * H / std::tan(20.0 * 3.14159265358979 / 180.0);
		for (size_t K = 0; K + 3 < All.size(); K += 4)
		{
			if (All[K].A < 3) continue;
			double Px[4], Py[4];
			bool bIn = true;
			for (size_t C = 0; C < 4; ++C)
			{
				const double Dx = All[K + C].X - V.X, Dy = All[K + C].Y - V.Y, Dz = All[K + C].Z - V.Z, On = Dx * Sh + Dy * Ch, Right = Dx * Ch - Dy * Sh;
				const double Deep = On * Cp + Dz * Sp, Up = Dz * Cp - On * Sp;
				if (Deep < 1.0) { bIn = false; break; }
				Px[C] = 0.5 * W + F * Right / Deep;
				Py[C] = 0.5 * H - F * Up / Deep;
			}
			if (!bIn) continue;
			const int X0 = std::max(0, static_cast<int>(std::min({ Px[0], Px[1], Px[2], Px[3] }))), X1 = std::min(W - 1, static_cast<int>(std::max({ Px[0], Px[1], Px[2], Px[3] })));
			const int Y0 = std::max(0, static_cast<int>(std::min({ Py[0], Py[1], Py[2], Py[3] }))), Y1 = std::min(H - 1, static_cast<int>(std::max({ Py[0], Py[1], Py[2], Py[3] })));
			for (int Y = Y0; Y <= Y1; ++Y)
				for (int X = X0; X <= X1; ++X)
				{
					double Least = 1e300, Top = -1e300;
					for (int C = 0; C < 4; ++C)
					{
						const int N = (C + 1) % 4;
						const double Cross = (Px[N] - Px[C]) * (Y + 0.5 - Py[C]) - (Py[N] - Py[C]) * (X + 0.5 - Px[C]);
						Least = std::min(Least, Cross);
						Top = std::max(Top, Cross);
					}
					if (Least < 0.0 && Top > 0.0) continue;
					const size_t At = static_cast<size_t>(Y * W + X);
					++Coats[At];
					// (the picture's own billows fill about half their card, thinnest at its rim: the most it can hide is told)
					Clear[At] *= 1.0 - 0.6 * All[K].A / 255.0;
				}
		}
		Cover Out;
		for (size_t K = 0; K < Coats.size(); ++K)
		{
			Out.Any += Coats[K] > 0 ? 1.0 : 0.0;
			Out.Two += std::max(0, Coats[K] - 1);
			Out.Hidden += Clear[K] < 0.5 ? 1.0 : 0.0;
		}
		Out.Any /= W * H;
		Out.Two /= W * H;
		Out.Hidden /= W * H;
		return Out;
	}

	double Chance(uint32_t& S)
	{
		S = S * 1664525u + 1013904223u;
		return (S >> 8) / 16777216.0;
	}

	void Smoke()
	{
		LandVeil::View V;
		V.X = 700.0;
		V.Y = 60.0;
		V.Z = 46.0;
		std::vector<LandVeil::Point> Out, Was;
		{
			LandPall::Pall Quiet;
			Quiet.Begin(3.0, 1.0, 5);
			for (int K = 0; K < 9000; ++K) Quiet.Step(1.0 / 15.0);
			LandVeil::LayPall(Quiet, nullptr, nullptr, V, Out);
			int Inked = 0;
			for (const LandVeil::Point& P : Out) Inked += P.A > 0 ? 1 : 0;
			Check(Quiet.Total() <= 0.0 && Quiet.Haze() <= 1.0 && Inked == 0, "smoke over a quiet field");
		}
		double AllWorst = 0.0, Coated = 0.0;
		int Pictures = 0, Over = 0;
		for (const double Beat : { 0.35, 1.0, 3.0 })
			for (uint32_t Seed = 1; Seed <= 5; ++Seed)
			{
				const std::string Where = "a shell every " + std::to_string(Beat) + " s, seed " + std::to_string(Seed);
				LandPall::Pall P, Q;
				const double Wx = 4.0 * std::cos(Seed * 1.7), Wy = 4.0 * std::sin(Seed * 1.7);
				P.Begin(Wx, Wy, Seed);
				Q.Begin(Wx, Wy, Seed);
				uint32_t Dice = 77 + Seed;
				const double Dt = 1.0 / 30.0;
				double Next = 0.0, InkWas = 0.0, InkPop = 0.0, HazeWas = 1.0, Peak = 1.0, Pop = 0.0, Cost = 0.0, HazePop = 0.0;
				Cover Worst;
				int Frames = 0;
				Was.clear();
				for (double T = 0.0; T < 900.0; T += Dt, ++Frames)
				{
					// (seven minutes of it over a front of 900 m, one in eight a burning vehicle's; then silence)
					if (T < 420.0)
						for (; Next <= T; Next += Beat)
						{
							const double X = 250.0 + 900.0 * Chance(Dice), Y = 330.0 + 260.0 * Chance(Dice), Black = Chance(Dice) < 0.125 ? 1.0 : 0.0;
							P.Add(X, Y, 1.0, Black);
							Q.Add(X, Y, 1.0, Black);
						}
					const auto From = std::chrono::steady_clock::now();
					P.Step(Dt);
					LandVeil::LayPall(P, nullptr, nullptr, V, Out);
					Cost += Ms(From);
					Q.Step(Dt);
					// (and all of it as laid: no card comes or goes at a stroke where they are held to their share of the picture)
					double Ink = 0.0;
					for (size_t K = 0; K < Out.size(); K += 4) Ink += Out[K].A / 255.0;
					InkPop = std::max(InkPop, std::fabs(Ink - InkWas));
					InkWas = Ink;
					if (Frames % 30 == 0)
					{
						Check(Out.size() == 4 * static_cast<size_t>(LandPall::Pall::Most * LandVeil::Parts) && Whole(Out), Where + ": not a whole mesh");
						Check(static_cast<int>(P.Banks().size()) <= LandPall::Pall::Most, Where + ": more banks than there is room for");
						std::vector<LandVeil::Point> Two;
						LandVeil::LayPall(Q, nullptr, nullptr, V, Two);
						Check(Same(Out, Two), Where + ": not the same smoke twice");
						const Cover C = CoverOf(Out, V, 0.785398 * (Frames / 30 % 8), -0.12);
						Coated += C.Any + C.Two;
						++Pictures;
						Over += C.Any + C.Two > 0.4 ? 1 : 0;
						Worst.Any = std::max(Worst.Any, C.Any);
						Worst.Two = std::max(Worst.Two, C.Two);
						Worst.Hidden = std::max(Worst.Hidden, C.Hidden);
					}
					// (each bank's thickness from frame to frame, by its number)
					std::vector<double> Now;
					for (const LandPall::Bank& B : P.Banks()) Now.push_back(B.Alpha);
					static std::vector<double> Before;
					if (Frames == 0) Before.clear();
					for (size_t K = 0; K < Now.size() && K < Before.size(); ++K) Pop = std::max(Pop, std::fabs(Now[K] - Before[K]));
					Before = Now;
					HazePop = std::max(HazePop, std::fabs(P.Haze() - HazeWas));
					HazeWas = P.Haze();
					Peak = std::max(Peak, P.Haze());
				}
				Check(Pop < 0.03, Where + ": a bank pops by " + std::to_string(Pop));
				// (72 cards of a byte each: 0.14 is their rounding)
				Check(InkPop < 0.20, Where + ": the smoke laid jumps by " + std::to_string(InkPop));
				Check(HazePop < 0.01, Where + ": the haze jumps by " + std::to_string(HazePop));
				Check(Peak > 1.02 && Peak <= 1.35, Where + ": the haze at its thickest is " + std::to_string(Peak) + " times the day's");
				Check(P.Haze() < 1.0 + 0.3 * (Peak - 1.0), Where + ": the smoke stays, the haze " + std::to_string(P.Haze()) + " eight minutes after the last shell");
				Check(Worst.Hidden < 0.10, Where + ": it hides " + std::to_string(100.0 * Worst.Hidden) + " % of his picture");
				Check(Worst.Any + Worst.Two < 1.0, Where + ": coats over " + std::to_string(Worst.Any + Worst.Two) + " of the picture");
				AllWorst = std::max(AllWorst, Worst.Any + Worst.Two);
				if (Seed == 1) std::printf("smoke, %s: the haze up to %.2f times the day's, %.2f at the end; cards over %.0f %% of his picture and %.0f %% of it again by more coats, over half hidden %.1f %%; %.4f ms a frame\n", Where.c_str(), Peak, P.Haze(), 100.0 * Worst.Any, 100.0 * Worst.Two, 100.0 * Worst.Hidden, Cost / Frames);
				Check(Cost / Frames < 0.1, Where + ": dearer than a tenth of a millisecond a frame");
			}
		std::printf("smoke: %.0f %% of a picture in coats on average, over 40 %% in one picture of %.0f, %.0f %% at the most, whichever way he looks\n", 100.0 * Coated / Pictures, static_cast<double>(Pictures) / std::max(1, Over), 100.0 * AllWorst);
		Check(Coated / Pictures < 0.15 && Over * 12 < Pictures, "smoke: too many pictures full of it");
		// (a lens in the thick of it: nothing of a bank within NearGone metres)
		LandPall::Bank B;
		B.X = 700.0;
		B.Y = 60.0 + LandPall::Pall::NearGone - 1.0;
		B.Alpha = 0.5;
		LandVeil::Card C;
		bool bNear = false;
		for (int Part = 0; Part < LandVeil::Parts; ++Part) bNear = bNear || (LandVeil::OfBank(B, Part, 0.0, V, C) && C.Alpha > 0.002);
		Check(!bNear, "smoke before the lens");
	}
}

int main()
{
	FarFront();
	Smoke();
	std::printf("%d checks, %d failed\n", Checked, Failed);
	return Failed ? 1 : 0;
}
