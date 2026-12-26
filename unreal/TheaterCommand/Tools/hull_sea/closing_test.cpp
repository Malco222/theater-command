// The sea closing over a ship that goes down (the rows "sinkfoam" and "flyHullSea"; Battle/SeaClosing) held to its rules, with no
// Unreal: a plain ship goes down in each of the ways the stage has (Battle/ShipEnd, ShipTorn), and
//   - the white lies where the sea meets her and nowhere else, grows and fades smoothly, is whiter the faster she goes under, and is
//     gone a while after she is; it goes and turns with her, starts anew when the clock leaps, and is the same at any rate of
//     pictures; while she has way on, what of her faces ahead pushes white water before it;
//   - both seas draw it: today's as a sheet of torn foam (SeaFoam), the new one in the wakes' picture (FleetWake::Window).
// Usage: closing_test        (Tools/hull_sea/run.sh runs it; the game's own lines it hangs on are hull_sea_test --source's)
#include "Battle/FleetWake.h"
#include "Battle/SeaClosing.h"
#include "Battle/SeaFoam.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipEnd.h"
#include "Battle/ShipTorn.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace
{
	constexpr double Deg = 3.14159265358979323846 / 180.0;
	int Checks = 0, Failed = 0;
	void Check(const char* What, bool bOk, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}
	std::string Said(const char* Form, ...)
	{
		char Buf[500];
		va_list All;
		va_start(All, Form);
		std::vsnprintf(Buf, sizeof(Buf), Form, All);
		va_end(All);
		return Buf;
	}

	constexpr double Long = 120.0, Beam = 14.0, Deck = 5.0, Roof = 14.0, Keel = -4.0;

	/** A plain ship as her decks are read: a hull with a sharp bow (toward -X), and a house amidships. */
	ShipDecks::Grid PlainShip()
	{
		std::vector<float> At;
		std::vector<uint32_t> Index;
		auto Put = [&](double X, double Y, double Z) { At.insert(At.end(), { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) }); return static_cast<uint32_t>(At.size() / 3 - 1); };
		auto Quad = [&](uint32_t A, uint32_t B, uint32_t C, uint32_t D) { Index.insert(Index.end(), { A, B, C, A, C, D }); };
		constexpr int Cuts = 30;
		std::vector<uint32_t> Rings;
		for (int K = 0; K <= Cuts; ++K)
		{
			const double X = -0.5 * Long + Long * K / Cuts, Wide = 0.5 * Beam * std::min(1.0, 0.05 + K / (0.25 * Cuts));
			for (const double Side : { 1.0, -1.0 })
			{
				Rings.push_back(Put(X, 0.8 * Side * Wide, Keel));
				Rings.push_back(Put(X, Side * Wide, Deck));
			}
		}
		for (size_t K = 0; K < Cuts; ++K)
		{
			const uint32_t *A = &Rings[4 * K], *B = A + 4;
			Quad(A[0], B[0], B[1], A[1]);
			Quad(A[2], B[2], B[3], A[3]);
			Quad(A[1], B[1], B[3], A[3]);
			Quad(A[0], B[0], B[2], A[2]);
		}
		uint32_t Box[8];
		for (int K = 0; K < 8; ++K) Box[K] = Put(K & 1 ? 12.0 : -12.0, K & 2 ? 4.0 : -4.0, K & 4 ? Roof : Deck);
		Quad(Box[4], Box[5], Box[7], Box[6]);
		Quad(Box[0], Box[1], Box[5], Box[4]);
		Quad(Box[2], Box[3], Box[7], Box[6]);
		Quad(Box[0], Box[2], Box[6], Box[4]);
		Quad(Box[1], Box[3], Box[7], Box[5]);
		return ShipDecks::Of(At.data(), At.size() / 3, Index.data(), Index.size());
	}

	/** She, or a part of her, bow down Down degrees and heeled Port, turned about a place About ahead of her middle and sunk Depth,
	 * her bow toward Head (radians, from north round by east), at X, Y. */
	SeaClosing::Lie Laid(double Down, double Port, double Depth, double About, double Head, double X, double Y)
	{
		const double Cp = std::cos(Down * Deg), Sp = std::sin(Down * Deg), Cr = std::cos(Port * Deg), Sr = std::sin(Port * Deg);
		SeaClosing::Lie Is;
		auto Turn = [Head](double A, double R, double U, double (&Out)[3]) { Out[0] = A * std::sin(Head) + R * std::cos(Head); Out[1] = A * std::cos(Head) - R * std::sin(Head); Out[2] = U; };
		Turn(Cp, 0.0, -Sp, Is.Ahead);
		Turn(Sr * Sp, Cr, Sr * Cp, Is.Right);
		Turn(Cr * Sp, -Sr, Cr * Cp, Is.Up);
		Turn(About - Cp * About, 0.0, Sp * About - Depth, Is.At);
		Is.At[0] += X;
		Is.At[1] += Y;
		return Is;
	}
	/** How a ship that ends in this way lies T seconds into it. */
	SeaClosing::Pose PoseOf(const char* How, double T, double Head, double X, double Y)
	{
		ShipEnd::Hers Is;
		const std::string Name = How;
		Is.bTorn = Name == "torn";
		Is.How = Is.bTorn ? "explode" : Name;
		Is.Down = 1.0;
		Is.Beam = Beam;
		Is.High = Roof;
		SeaClosing::Pose Out;
		if (Is.bTorn)
		{
			const double Cut = ShipTorn::Place * Long, Fore = 0.5 * Long - Cut, Rest = 0.5 * Long + Cut;
			const ShipTorn::Part A = ShipTorn::Lies(T, Rest < Fore, Rest, Roof), B = ShipTorn::Lies(T, Fore < Rest, Fore, Roof);
			Out.bBroken = true;
			Out.Cut = Cut;
			Out.Rest = Laid(A.Rise, A.Roll, A.Depth, Cut, Head, X, Y);
			Out.Fore = Laid(-B.Rise, B.Roll, B.Depth, Cut, Head, X, Y);
			return Out;
		}
		const ShipEnd::Pose P = ShipEnd::Lies(Is, T);
		Out.bBroken = Name == "break";
		Out.Rest = Laid(Out.bBroken ? P.Break : P.Pitch, P.Roll, P.Depth, 0.0, Head, X, Y);
		Out.Fore = Laid(Out.bBroken ? -P.Break : P.Pitch, P.Roll, P.Depth, 0.0, Head, X, Y);
		return Out;
	}
	/** The places on the board where the sea is at her skin (within a metre of its height). */
	void Meeting(const SeaClosing::Skin& Of, const SeaClosing::Pose& Is, std::vector<double>& Out)
	{
		Out.clear();
		for (size_t K = 0; K < Of.Ahead.size(); ++K)
		{
			const SeaClosing::Lie& L = Is.bBroken && Of.Ahead[K] > Is.Cut ? Is.Fore : Is.Rest;
			double At[3];
			for (int I = 0; I < 3; ++I) At[I] = L.At[I] + L.Ahead[I] * Of.Ahead[K] + L.Right[I] * Of.Right[K] + L.Up[I] * Of.Up[K];
			if (std::fabs(At[2]) < 1.0) Out.insert(Out.end(), { At[0], At[1] });
		}
	}
	double Sum(const std::vector<float>& Of)
	{
		double All = 0.0;
		for (const float V : Of) All += V;
		return All;
	}
	/** Where point (R, C) of the net lies. */
	void Place(const FleetWake::Closing& Of, int R, int C, double& X, double& Y)
	{
		X = Of.X + (Of.WayX * R + Of.WayY * C) * Of.Cell;
		Y = Of.Y + (Of.WayY * R - Of.WayX * C) * Of.Cell;
	}

	void HerSkin(const SeaClosing::Skin& Skin)
	{
		std::printf("Her skin\n");
		bool bOn = true;
		size_t Sides = 0, Decks = 0, Roofs = 0;
		for (size_t K = 0; K < Skin.Ahead.size(); ++K)
		{
			const double A = Skin.Ahead[K], S = std::fabs(Skin.Right[K]), U = Skin.Up[K];
			bOn = bOn && std::fabs(A) < 0.5 * Long + 1.5 && S < 0.5 * Beam + 1.0 && U > Keel - 1.0 && U < Roof + 1.0;
			Sides += S > 0.35 * Beam && U < Deck - 0.5 ? 1 : 0;
			Decks += std::fabs(U - Deck) < 0.6 && S < 0.4 * Beam ? 1 : 0;
			Roofs += std::fabs(U - Roof) < 0.6 ? 1 : 0;
		}
		Check("points on her and nowhere else", bOn && std::fabs(Skin.Long - Long) < 3.0 && std::fabs(Skin.Out - 0.5 * Beam) < 1.0, Said("%zu, %.1f m long, %.1f m out", Skin.Ahead.size(), Skin.Long, Skin.Out));
		Check("on her sides, her decks and her house", Sides > 500 && Decks > 500 && Roofs > 80, Said("%zu, %zu, %zu", Sides, Decks, Roofs));
	}

	void Ends(const SeaClosing::Skin& Skin)
	{
		std::printf("Ships going down\n");
		std::vector<double> Meets;
		for (const char* How : { "sink", "capsize", "settle", "break", "torn" })
		{
			SeaClosing::Water Round;
			std::vector<float> Was;
			double WasX = 0.0, WasY = 0.0, Jump = 0.0, First = 0.0, Peak = 0.0, Took = 0.0, Off = 0.0, High = 0.0;
			bool bNumbers = true, bEdge = true;
			constexpr double Rate = 30.0;
			int Steps = 0;
			for (; Steps < 75 * 30; ++Steps)
			{
				const double T = Steps / Rate;
				const SeaClosing::Pose Is = PoseOf(How, T, 0.7, 400.0, -250.0);
				const auto Began = std::chrono::steady_clock::now();
				Round.Step(100.0 + T, Skin, Is, T);
				Took += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
				const FleetWake::Closing& Net = Round.Net();
				First = Steps == 3 ? Sum(Net.Fresh) : First;
				Peak = std::max(Peak, Sum(Net.Fresh));
				if (Steps % 30 == 0) Meeting(Skin, Is, Meets);
				for (int R = 0; R < Net.Down; ++R)
				{
					for (int C = 0; C < Net.Over; ++C)
					{
						const size_t K = static_cast<size_t>(R * Net.Over + C);
						const float F = Net.Fresh[K], O = Net.Old[K], U = Net.Up[K];
						bNumbers = bNumbers && F >= 0.0f && F <= 1.0f && O >= 0.0f && O <= 1.0f && U >= 0.0f && U <= 4.0f;
						High = std::max(High, static_cast<double>(U));
						bEdge = bEdge && (R > 0 && C > 0 && R + 1 < Net.Down && C + 1 < Net.Over ? true : F == 0.0f && O == 0.0f && U == 0.0f);
						if (!Was.empty() && Was.size() == Net.Fresh.size() && WasX == Net.X && WasY == Net.Y)
						{
							Jump = std::max(Jump, static_cast<double>(std::fabs(F - Was[K])));
							// (white that has just come: is the sea at her skin there?)
							if (Steps % 30 == 0 && F > Was[K] + 0.004f)
							{
								double X, Y, Best = 1.0e9;
								Place(Net, R, C, X, Y);
								for (size_t M = 0; M < Meets.size(); M += 2) Best = std::min(Best, std::hypot(Meets[M] - X, Meets[M + 1] - Y));
								Off = std::max(Off, Best);
							}
						}
					}
				}
				Was = Net.Fresh;
				WasX = Net.X;
				WasY = Net.Y;
			}
			Check(Said("%s: shares and heights are numbers within their bounds, and the net's edge is bare", How).c_str(), bNumbers && bEdge, Said("%d pictures, up to %.1f m, %.3f ms each", Steps, High, Took / Steps));
			Check("  it whitens where the sea is at her, and nowhere else", Off > 0.0 && Off < 6.0, Said("at the most %.1f m off", Off));
			Check("  it comes and goes smoothly, and does not stand there at once", Jump < 0.13 && First < 0.25 * Peak && Peak > 20.0, Said("at the most %.3f in a thirtieth of a second; %.0f after a tenth of a second, %.0f at its whitest", Jump, First, Peak));
			// (and when she is gone)
			const double Then = 100.0 + (Steps - 1) / Rate;
			double Last = Sum(Round.Net().Old), Lasts = -1.0;
			bool bLess = true;
			for (int K = 1; K <= 40 * 200; ++K)
			{
				Round.Fade(Then + K / 40.0);
				const double Now = Sum(Round.Net().Old);
				bLess = bLess && Now <= Last * (1.0 + 1.0e-6);
				Last = Now;
				if (!Round.Any())
				{
					Lasts = K / 40.0;
					break;
				}
			}
			Check("  what lies there when she is gone thins out and is over", bLess && Lasts > 5.0 && Lasts < 150.0, Said("after %.0f s", Lasts));
		}
	}

	void Rules(const SeaClosing::Skin& Skin)
	{
		std::printf("What it goes by\n");
		// (on an even keel, straight down)
		auto White = [&](double Fast, double Rate, double Lasts)
		{
			SeaClosing::Water Round;
			for (int K = 0; K <= static_cast<int>(Lasts * Rate); ++K)
			{
				SeaClosing::Pose Is;
				Is.Rest = Is.Fore = Laid(0.0, 0.0, Fast * K / Rate - 2.0, 0.0, 0.3, 0.0, 0.0);
				Round.Step(50.0 + K / Rate, Skin, Is, K / Rate);
			}
			return std::pair<double, double>(Sum(Round.Net().Fresh), Sum(Round.Net().Up));
		};
		const auto Slow = White(0.05, 30.0, 6.0), Fast = White(0.8, 30.0, 6.0);
		Check("the faster she goes under the whiter and the higher", Fast.first > 1.4 * Slow.first && Fast.second > 2.0 * Slow.second, Said("%.0f against %.0f, %.0f against %.0f", Fast.first, Slow.first, Fast.second, Slow.second));
		const auto Few = White(0.4, 20.0, 8.0), Many = White(0.4, 60.0, 8.0);
		Check("the same at 20 pictures a second as at 60", std::fabs(Few.first / Many.first - 1.0) < 0.10 && std::fabs(Few.second / Many.second - 1.0) < 0.25, Said("%.0f and %.0f, %.0f and %.0f", Few.first, Many.first, Few.second, Many.second));

		// (the water that stands up at her edge)
		struct Leapt
		{
			int Many = 0, Born = 0;
			double High = 0.0, Off = 0.0, Hop = 0.0;
			bool bWhole = true;
		};
		auto Leaps = [&](double Speed, double Rate, double Lasts)
		{
			SeaClosing::Water Round;
			Leapt Has;
			std::map<uint32_t, float> Was;
			std::vector<double> Meets;
			for (int K = 0; K <= static_cast<int>(Lasts * Rate); ++K)
			{
				SeaClosing::Pose Is;
				Is.Rest = Is.Fore = Laid(0.0, 0.0, Speed * K / Rate - 2.0, 0.0, 0.3, 0.0, 0.0);
				Round.Step(50.0 + K / Rate, Skin, Is, K / Rate);
				Meeting(Skin, Is, Meets);
				std::map<uint32_t, float> Now;
				for (const auto& One : Round.Net().Leaps)
				{
					++Has.Many;
					Has.bWhole = Has.bWhole && One.Up >= 0.0f && One.Up <= 6.0f && One.Wide > 0.3f && One.Wide < 8.0f && One.White >= 0.0f && One.White <= 1.0f;
					Has.High = std::max(Has.High, static_cast<double>(One.Up));
					Now[One.Seed] = One.Up;
					const auto Before = Was.find(One.Seed);
					Has.Born += Before == Was.end() ? 1 : 0;
					Has.Hop = std::max(Has.Hop, static_cast<double>(std::fabs(One.Up - (Before == Was.end() ? 0.0f : Before->second))) * Rate);
					double Best = Before == Was.end() ? 1.0e9 : 0.0;
					for (size_t M = 0; M < Meets.size() && Best > 0.0; M += 2) Best = std::min(Best, std::hypot(Meets[M] - One.X, Meets[M + 1] - One.Y));
					Has.Off = std::max(Has.Off, Best);
				}
				Was.swap(Now);
			}
			Round.Fade(50.0 + Lasts + 4.0);
			Has.bWhole = Has.bWhole && Round.Net().Leaps.empty();
			return Has;
		};
		const Leapt Still = Leaps(0.0, 30.0, 6.0), Easy = Leaps(0.3, 30.0, 6.0), Hard = Leaps(1.2, 30.0, 4.0), Quick = Leaps(1.2, 60.0, 4.0);
		Check("the water leaps up along her edge as she goes under, the faster the higher; none while she lies", Still.Many == 0 && Easy.Born > 20 && Hard.High > 1.3 * Easy.High && Hard.High > 1.2, Said("%d while she lies, %d, up to %.1f m, %d, up to %.1f m", Still.Born, Easy.Born, Easy.High, Hard.Born, Hard.High));
		Check("  each begins on the level where the sea is at her, rises and falls as thrown water does, and all are over soon after", Hard.bWhole && Easy.bWhole && Hard.Off < 6.0 && Hard.Hop < 9.0, Said("%.1f m off her at the most, at the most %.1f m/s", Hard.Off, Hard.Hop));
		Check("  as many of them at 30 pictures a second as at 60", std::abs(Hard.Born - Quick.Born) <= Quick.Born / 8, Said("%d and %d", Hard.Born, Quick.Born));

		// (the clock)
		SeaClosing::Water Round;
		Round.Step(200.0, Skin, PoseOf("sink", 25.0, 0.7, 0.0, 0.0), 25.0);
		const double Late = Sum(Round.Net().Fresh);
		Check("a ship first seen half under has her white water at once", Round.Any() && Late > 20.0, Said("%.0f", Late));
		Round.Step(212.0, Skin, PoseOf("sink", 37.0, 0.7, 0.0, 0.0), 37.0);
		bool bWhole = true;
		for (const float V : Round.Net().Fresh) bWhole = bWhole && std::isfinite(V);
		Check("the clock on by twelve seconds: as if she had lain so", Round.Any() && bWhole, "");
		Round.Step(175.0, Skin, PoseOf("sink", 0.0, 0.7, 0.0, 0.0), 0.0);
		Check("the clock back to when she began: none", !Round.Any(), "");

		// (she has some way on: what lies on the water stays there)
		SeaClosing::Water Moves;
		double Worst = 0.0;
		for (int K = 0; K < 30 * 12; ++K)
		{
			const double T = 12.0 + K / 30.0, X = 3.0 * K / 30.0;
			Moves.Step(T, Skin, PoseOf("sink", T, 0.5 * 3.14159265358979, X, 0.0), T);
			const FleetWake::Closing& Net = Moves.Net();
			double Mx, My;
			Place(Net, 0, 0, Mx, My);
			double Nx, Ny;
			Place(Net, Net.Down - 1, Net.Over - 1, Nx, Ny);
			Worst = std::max(Worst, std::hypot(0.5 * (Mx + Nx) - X, 0.5 * (My + Ny)));
		}
		double Behind = 0.0;
		const FleetWake::Closing& Net = Moves.Net();
		for (int R = 0; R < Net.Down; ++R)
		{
			for (int C = 0; C < Net.Over; ++C)
			{
				double X, Y;
				Place(Net, R, C, X, Y);
				Behind += X < 3.0 * 12.0 - 0.5 * Long - 2.0 ? Net.Old[static_cast<size_t>(R * Net.Over + C)] : 0.0f;
			}
		}
		Check("the net goes with her, and foam stays on the water behind her", Worst < 4.0 * Net.Cell && Behind > 1.0, Said("%.1f m off her middle at the most, %.0f behind her", Worst, Behind));

		// (many go round as they run on, their rudder jammed: the net turns with her, and the foam on the water does not)
		{
			SeaClosing::Water Turns;
			double Head = 0.3, X = 0.0, Y = 0.0, Out = 0.0, Aside = 0.0;
			std::vector<double> Meets;
			int Swings = 0;
			auto OldAt = [](const FleetWake::Closing& Of, double Px, double Py)
			{
				const double Dx = Px - Of.X, Dy = Py - Of.Y, R = (Dx * Of.WayX + Dy * Of.WayY) / Of.Cell, C = (Dx * Of.WayY - Dy * Of.WayX) / Of.Cell;
				const int R0 = static_cast<int>(std::floor(R)), C0 = static_cast<int>(std::floor(C));
				if (R0 < 0 || C0 < 0 || R0 + 1 >= Of.Down || C0 + 1 >= Of.Over) return 0.0;
				const float* const P = Of.Old.data() + R0 * Of.Over + C0;
				return (1.0 - R + R0) * ((1.0 - C + C0) * P[0] + (C - C0) * P[1]) + (R - R0) * ((1.0 - C + C0) * P[Of.Over] + (C - C0) * P[Of.Over + 1]);
			};
			for (int K = 0; K <= 30 * 14; ++K)
			{
				const double At = K / 30.0;
				const FleetWake::Closing Was = Turns.Net();
				const SeaClosing::Pose Is = PoseOf("capsize", At, Head, X, Y);
				Turns.Step(At, Skin, Is, At, SeaClosing::Bares("capsize", At));
				const FleetWake::Closing& Lies = Turns.Net();
				// (her skin at the sea lies well inside the net)
				Meeting(Skin, Is, Meets);
				for (size_t M = 0; M < Meets.size(); M += 2)
				{
					const double Dx = Meets[M] - Lies.X, Dy = Meets[M + 1] - Lies.Y;
					const double R = (Dx * Lies.WayX + Dy * Lies.WayY) / Lies.Cell, C = (Dx * Lies.WayY - Dy * Lies.WayX) / Lies.Cell;
					Out = std::max({ Out, 4.0 - R, 4.0 - C, R + 5.0 - Lies.Down, C + 5.0 - Lies.Over });
				}
				if (K > 0 && Lies.WayX != Was.WayX)
				{
					++Swings;
					double All = 0.0, Other = 0.0;
					for (double Px = X - 45.0; Px <= X + 45.0; Px += 1.3)
					{
						for (double Py = Y - 45.0; Py <= Y + 45.0; Py += 1.3)
						{
							const double A = OldAt(Was, Px, Py), B = OldAt(Lies, Px, Py);
							All += A;
							Other += std::fabs(A - B);
						}
					}
					Aside = All > 20.0 ? std::max(Aside, Other / All) : Aside;
				}
				Head += 4.0 * Deg / 30.0;
				X += 9.0 / 30.0 * std::sin(Head);
				Y += 9.0 / 30.0 * std::cos(Head);
			}
			Check("she turns 56 degrees as she runs on: the net turns with her", Swings >= 6 && Out <= 0.0, Said("%d times, her side %.0f points inside its edge or more", Swings, 4.0 - Out));
			Check("  and the foam on the water stays where it is", Aside > 0.0 && Aside < 0.10, Said("%.1f %% of it is another at the most", 100.0 * Aside));
		}

		// (a ship on her side that still has way on pushes white water before her bows)
		auto Bows = [&](double Speed, double Bare, double Rate)
		{
			SeaClosing::Water Before;
			SeaClosing::Pose Is;
			for (int K = 0; K <= static_cast<int>(5.0 * Rate); ++K)
			{
				Is = PoseOf("capsize", 9.0, 0.0, 0.0, Speed * K / Rate);
				Before.Step(20.0 + K / Rate, Skin, Is, 9.0 + K / Rate, Bare);
			}
			double All = 0.0;
			const FleetWake::Closing& Lies = Before.Net();
			for (int R = 0; R < Lies.Down; ++R)
			{
				for (int C = 0; C < Lies.Over; ++C)
				{
					double Px, Py;
					Place(Lies, R, C, Px, Py);
					All += Py > Is.Rest.At[1] + 0.5 * Long - 30.0 ? Lies.Fresh[static_cast<size_t>(R * Lies.Over + C)] : 0.0f;
				}
			}
			return All;
		};
		const double Runs = Bows(9.0, 1.0, 30.0), Half = Bows(3.0, 1.0, 30.0), Lain = Bows(0.0, 1.0, 30.0), Wake = Bows(9.0, 0.0, 30.0), Finer = Bows(9.0, 1.0, 60.0);
		Check("on her side with way on she pushes white water before her bows, the more the faster", Runs > 1.4 * Half && Half > 1.1 * Lain, Said("%.0f at 17 knots, %.0f at 6, %.0f as she lies", Runs, Half, Lain));
		Check("  none of it while the bow wave of her wake is still there, and as much at 30 pictures a second as at 60", Wake <= Lain && std::fabs(Runs / Finer - 1.0) < 0.10, Said("%.0f, %.0f and %.0f", Wake, Runs, Finer));
		// (and one that turns hard as she runs on goes over her own foam on the side to which she turns: the wave runs ahead of her there)
		auto Inside = [&](double Bare, double& Up)
		{
			SeaClosing::Water Turns;
			std::vector<double> Meets;
			double Head = 0.3, X = 0.0, Y = 0.0, Pale = 0.0;
			int Points = 0;
			Up = 0.0;
			for (int K = 0; K <= 30 * 5; ++K)
			{
				const SeaClosing::Pose Is = PoseOf("break", 2.5, Head, X, Y);
				Turns.Step(20.0 + K / 30.0, Skin, Is, 2.5 + K / 30.0, Bare);
				if (K >= 60 && K % 10 == 0)
				{
					const FleetWake::Closing& Lies = Turns.Net();
					Meeting(Skin, Is, Meets);
					for (size_t M = 0; M < Meets.size(); M += 2)
					{
						const double Px = Meets[M] - Is.Rest.At[0], Py = Meets[M + 1] - Is.Rest.At[1], Along = Px * std::sin(Head) + Py * std::cos(Head), Aside = Px * std::cos(Head) - Py * std::sin(Head);
						if (Along < 0.15 * Long || Along > 0.40 * Long || Aside < 1.0)
						{
							continue;
						}
						// (a meter and a half out from her side)
						const double Dx = Meets[M] + 1.5 * std::cos(Head) - Lies.X, Dy = Meets[M + 1] - 1.5 * std::sin(Head) - Lies.Y;
						const int R = static_cast<int>(std::lround((Dx * Lies.WayX + Dy * Lies.WayY) / Lies.Cell)), C = static_cast<int>(std::lround((Dx * Lies.WayY - Dy * Lies.WayX) / Lies.Cell));
						const size_t At = static_cast<size_t>(R * Lies.Over + C);
						Pale += std::max(Lies.Fresh[At], Lies.Old[At]);
						Up += Lies.Up[At];
						++Points;
					}
				}
				Head += 5.0 * Deg / 30.0;
				X += 10.0 / 30.0 * std::sin(Head);
				Y += 10.0 / 30.0 * std::cos(Head);
			}
			Up /= std::max(Points, 1);
			return Pale / std::max(Points, 1);
		};
		double High = 0.0, Flat = 0.0;
		const double Pushed = Inside(1.0, High), Unpushed = Inside(0.0, Flat);
		Check("turning hard as she runs on she has a white wave at her bow on the side to which she turns", Pushed > 0.55 && High > 0.25 && High < 1.2, Said("%.2f white and %.2f m high (%.2f and %.2f m without)", Pushed, High, Unpushed, Flat));
		bool bFalls = SeaClosing::Bares("sink", 10.0) == 0.0 && SeaClosing::Bares("settle", 10.0) == 0.0;
		for (const char* How : { "break", "explode", "capsize" })
		{
			double Bare = SeaClosing::Bares(How, 0.0);
			bFalls = bFalls && Bare == 0.0 && SeaClosing::Bares(How, 15.0) == 1.0;
			for (int K = 1; K <= 150; ++K)
			{
				const double Now = SeaClosing::Bares(How, 0.1 * K);
				bFalls = bFalls && Now >= Bare && Now - Bare < 0.05;
				Bare = Now;
			}
		}
		Check("  it comes as that bow wave goes, and those that go down whole keep theirs", bFalls, "");

		// (two parts: white at each)
		SeaClosing::Water Parts;
		for (int K = 0; K <= 30 * 14; ++K) Parts.Step(K / 30.0, Skin, PoseOf("torn", K / 30.0, 0.0, 0.0, 0.0), K / 30.0);
		double North = 0.0, South = 0.0;
		for (int R = 0; R < Parts.Net().Down; ++R)
		{
			for (int C = 0; C < Parts.Net().Over; ++C)
			{
				double X, Y;
				Place(Parts.Net(), R, C, X, Y);
				(Y > ShipTorn::Place * Long ? North : South) += Parts.Net().Fresh[static_cast<size_t>(R * Parts.Net().Over + C)];
			}
		}
		Check("torn in two she has it at each part", North > 5.0 && South > 5.0, Said("%.0f and %.0f", North, South));
		Check("without a model to read there is none", [] { SeaClosing::Water None; None.Step(1.0, SeaClosing::Skin(), SeaClosing::Pose()); return !None.Any(); }(), "");
	}

	void BothSeas(const SeaClosing::Skin& Skin)
	{
		std::printf("On both seas\n");
		SeaClosing::Water Round;
		for (int K = 0; K <= 30 * 20; ++K) Round.Step(K / 30.0, Skin, PoseOf("sink", K / 30.0, 0.7, 30.0, -20.0), K / 30.0);
		FleetWake::Scene Scene;
		Scene.Now = 20.0;
		SeaFoam::Look By;
		By.EyeX = 30.0;
		By.EyeY = -170.0;
		By.EyeZ = 12.0;
		SeaFoam::Sheet Bare, Foam;
		SeaFoam::Lay(Scene, By, Bare);
		Scene.Closings.push_back(Round.Net());
		SeaFoam::Lay(Scene, By, Foam);
		bool bGood = !Foam.Points.empty() && Foam.Index.size() % 3 == 0;
		double Whitest = 0.0, High = 0.0, Far = 0.0;
		for (const SeaFoam::Point& P : Foam.Points)
		{
			for (const double V : { P.X, P.Y, static_cast<double>(P.Z), static_cast<double>(P.Fresh), static_cast<double>(P.Old), static_cast<double>(P.Water), static_cast<double>(P.Sky), static_cast<double>(P.Lit) }) bGood = bGood && std::isfinite(V);
			Whitest = std::max(Whitest, static_cast<double>(P.Fresh));
			High = std::max(High, static_cast<double>(P.Z));
			Far = std::max(Far, std::hypot(P.X - 30.0, P.Y + 20.0));
		}
		for (const int32_t K : Foam.Index) bGood = bGood && K >= 0 && static_cast<size_t>(K) < Foam.Points.size();
		Check("today's sea: none without her, a sheet of torn foam round her with her", Bare.Points.empty() && bGood && Whitest > 0.3 && High < 5.0 && Far < 0.5 * Long + 30.0, Said("%zu points, %zu triangles, up to %.1f m", Foam.Points.size(), Foam.Index.size() / 3, High));

		// (seen from low on the water her foam is a line: what stands up at her edge breaks it)
		FleetWake::Scene Flat = Scene;
		Flat.Closings[0].Leaps.clear();
		SeaFoam::Sheet Level;
		SeaFoam::Lay(Flat, By, Level);
		int Tops = 0;
		for (size_t K = Level.Points.size(); K < Foam.Points.size(); ++K) Tops += Foam.Points[K].Z > 0.7f && Foam.Points[K].Fresh == 0.0f ? 1 : 0;
		By.EyeY -= 1200.0;
		SeaFoam::Sheet Distant;
		SeaFoam::Lay(Scene, By, Distant);
		SeaFoam::Lay(Flat, By, Level);
		Check("  water stands up at her edge near the eye, torn at its top, and none from afar", Tops > 20 && Distant.Points.size() == Level.Points.size(), Said("%d points of its tops over 0.5 m", Tops));
		By.EyeY += 1200.0;
		const double EyeZ = By.EyeZ;
		By.EyeZ = 400.0;
		SeaFoam::Sheet Above;
		SeaFoam::Lay(Scene, By, Above);
		SeaFoam::Lay(Flat, By, Level);
		Check("  none for an eye that looks down on her foam: there an upright sheet would show as one", Above.Points.size() == Level.Points.size(), Said("%zu points, %zu without", Above.Points.size(), Level.Points.size()));
		By.EyeZ = EyeZ;

		SeaFoam::Pieces Pieces;
		Pieces.Lay(Scene, By, [](int Count, const std::function<void(int)>& Do) { for (int K = Count; K-- > 0;) Do(K); });
		bool bSame = Pieces.First(Pieces.Count()) == static_cast<int32_t>(Foam.Points.size());
		for (int P = 0; bSame && P < Pieces.Count(); ++P)
		{
			for (size_t K = 0; bSame && K < Pieces.Points(P).size(); ++K)
			{
				const SeaFoam::Point &A = Pieces.Points(P)[K], &B = Foam.Points[static_cast<size_t>(Pieces.First(P)) + K];
				bSame = A.X == B.X && A.Y == B.Y && A.Z == B.Z && A.Fresh == B.Fresh && A.Old == B.Old && A.Water == B.Water && A.Sky == B.Sky && A.Lit == B.Lit;
			}
		}
		std::vector<int32_t> Index;
		for (const SeaFoam::Net& One : Pieces.Nets())
		{
			Index.resize(Index.size() + One.Corners());
			SeaFoam::Corners(One, Index.data() + Index.size() - One.Corners());
		}
		Check("laid in pieces (tc.Speed.LeanFoam) it is the same to the last bit", bSame && Index == Foam.Index, Said("%d pieces", Pieces.Count()));

		FleetWake::Window Whole(512), Without(512);
		Whole.Draw(Scene, 30.0, -20.0, 256.0);
		Scene.Closings.clear();
		Without.Draw(Scene, 30.0, -20.0, 256.0);
		long long White = 0, Astray = 0;
		for (int R = 0; R < 512; ++R)
		{
			for (int C = 0; C < 512; ++C)
			{
				const uint8_t* const P = Whole.Marks().data() + 4 * (static_cast<size_t>(R) * 512 + static_cast<size_t>(C));
				White += P[0] > 60 ? 1 : 0;
				Astray += (P[0] > 4 || P[1] > 4) && std::hypot((C - 255.5) * 0.5, (R - 255.5) * 0.5) > 0.5 * Long + 30.0 ? 1 : 0;
			}
		}
		double Up = 0.0;
		for (int K = 0; K < 400; ++K) Up = std::max(Up, Whole.UpAt(30.0 + (K % 20 - 10) * 5.0, -20.0 + (K / 20 - 10) * 5.0));
		Check("the new sea: the same in the wakes' picture, and the water stands up there", Whole.Any() && !Without.Any() && White > 200 && Astray == 0 && Up > 0.02, Said("%lld white points, %.2f m up", White, Up));
		// (drawn in bands by several hands, as the game does)
		Scene.Closings.push_back(Round.Net());
		FleetWake::Window Shared(512);
		Shared.Begin(30.0, -20.0, 256.0);
		FleetWake::Window::Strip Hands[3];
		for (int K = 0; K < 3; ++K) Shared.Lay(Scene, 512 * K / 3, 512 * (K + 1) / 3, Hands[K]);
		Shared.Finish(Hands, 3);
		Check("three hands draw what one does", Shared.Marks() == Whole.Marks() && Shared.Shapes() == Whole.Shapes(), "");
	}
}

int main()
{
	SeaClosing::Skin Skin;
	SeaClosing::Take(PlainShip(), Skin);
	HerSkin(Skin);
	Ends(Skin);
	Rules(Skin);
	BothSeas(Skin);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
