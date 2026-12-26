// The live ground battle's rules thread (Battle/LandLivePace.h): asked for a piece only when a step of the rules is due.
// The rules here are a clock that rounds as TC.landTo does (src/battle/land/live.ts: to, tick), the picture a clock at
// 24 to 144 frames a second and at x1, x2 and x4, with a pause in the middle; both sides as FLandLive::Run and
// ALandBattle::LiveClock have them. Checked: no piece is empty; the rules are never further behind than half a step once
// they have caught up; and the battle is fought in the very steps it was before.
// And a battle too big for the speed it is watched at, its rules' thread given so many real milliseconds a battle second:
// the clock eased (Ease) and the men moved on every other step (Stride) against neither. Checked: a battle the rules keep
// up with, and x1 always, are shown to the bit as they were; one they do not keep up with no longer stands, loses next to
// nothing of its pace and moves on evenly; the wide stride wins the speed back where it can; and it is not taken up and
// put down again and again.
// Usage: land_live_pace_test
#include "Battle/LandLivePace.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
	/** The rules' clock: whole steps, their sum and its rounding as in live.ts. */
	struct Rules
	{
		double T = 0.0;
		long Steps = 0;
		/** TC.landTo([%.3f, 50]): the steps fought; T as a piece gives it, two decimals. */
		int To(double Until, double& OutT)
		{
			char Asked[32];
			std::snprintf(Asked, sizeof(Asked), "%.3f", Until);
			const double Seconds = std::fmax(0.0, std::strtod(Asked, nullptr) - T + 1e-6);
			const int N = static_cast<int>(std::fmin(50.0, std::fmax(0.0, std::floor(Seconds / LandLivePace::Step + 0.5))));
			for (int I = 0; I < N; ++I)
			{
				T += LandLivePace::Step;
				++Steps;
			}
			OutT = std::floor(T * 100.0 + 0.5) / 100.0;
			return N;
		}
	};

	struct Tally
	{
		long Pieces = 0, Empty = 0, Steps = 0;
		double Behind = 0.0; // the most the rules were short of what was wanted, once the calls of a frame are done
	};

	Tally Play(double Fps, double Speed, bool bEmpty)
	{
		Rules R;
		Tally Out;
		double Shown = 0.0, Fought = 0.0;
		const double Ahead = 2.5 * std::fmax(1.0, Speed);
		const int Frames = static_cast<int>(Fps * 120.0);
		for (int F = 0; F < Frames; ++F)
		{
			// (he pauses for the middle quarter)
			const bool bPaused = F > Frames * 3 / 8 && F < Frames * 5 / 8;
			Shown += bPaused ? 0.0 : Speed / 2.0 / Fps;
			const double Target = Shown + Ahead;
			// (the calls one frame leaves time for: as many as are asked, up to twenty)
			for (int Call = 0; Call < 20 && LandLivePace::Due(Fought, Target, bEmpty); ++Call)
			{
				const int N = R.To(LandLivePace::To(Fought, Target), Fought);
				++Out.Pieces;
				Out.Empty += N == 0;
			}
			if (F > 0) Out.Behind = std::fmax(Out.Behind, Target - Fought);
		}
		Out.Steps = R.Steps;
		return Out;
	}

	struct Seen
	{
		std::vector<double> Clock; // the battle time each frame showed
		LandLivePace::Tally Told;  // the last minute's
		double Uneven = 0.0;       // how much the pace of a tenth of a second strays from the second's round it, as a share
		int Turns = 0;             // how often the stride changed
		double Pace = 0.0;         // battle seconds a real second, the last minute's
	};

	/** Eighty real seconds of a battle whose rules take MsASecond real milliseconds over a battle second at the plain
	 * stride (a piece now and then half as much again), at Speed: the first twenty are not judged. */
	Seen Watch(double Fps, double Speed, double MsASecond, bool bEase, int Wide)
	{
		Seen Out;
		LandLivePace::Stride Stride;
		LandLivePace::Ease Ease;
		const double Real = 1.0 / Fps, Room = Speed > 1.0 && Wide != 0 ? 2000.0 / Speed : 0.0;
		double Shown = 0.0, Fought = 0.0, Wanted = 2.5 * std::fmax(1.0, Speed), Free = 0.0, Coming = -1.0;
		int Piece = 0, Was = 1;
		const int Frames = static_cast<int>(Fps * 80.0), From = static_cast<int>(Fps * 20.0);
		for (int F = 0; F < Frames; ++F)
		{
			// The rules' thread up to this frame: one piece after another while one is due.
			const double Now = F * Real;
			for (;;)
			{
				if (Coming >= 0.0)
				{
					if (Free > Now) break;
					Fought = Coming;
					Coming = -1.0;
				}
				if (!LandLivePace::Due(Fought, Wanted)) { Free = std::fmax(Free, Now); break; }
				const double Until = LandLivePace::To(Fought, Wanted), Steps = std::floor((Until - Fought + 1e-6) / LandLivePace::Step + 0.5);
				const int By = Stride.Next(Room, Wide == 2);
				Out.Turns += By != Was;
				Was = By;
				const double Ms = MsASecond * Steps * LandLivePace::Step * (By == 2 ? LandLivePace::WideShare : 1.0) * (++Piece % 5 == 0 ? 1.4 : 0.9);
				Stride.Took(Ms, Steps * LandLivePace::Step);
				Coming = Fought + Steps * LandLivePace::Step;
				Free += Ms / 1000.0;
			}
			// The screen's clock (ALandBattle::LiveClock).
			const double Asked = Speed / 2.0 * Real, Cap = std::fmax(Shown, Fought - 1.0);
			double To = Shown + Asked;
			if (bEase && Speed > 1.0) To = Shown + Ease.Give(Cap - Shown, Asked, Real);
			if (F >= From) Out.Told.Frame(Asked, std::fmin(To, Cap) - Shown, Real);
			Shown = std::fmin(To, Cap);
			Wanted = Shown + 2.5 * std::fmax(1.0, Speed);
			Out.Clock.push_back(Shown);
		}
		const std::vector<double>& C = Out.Clock;
		Out.Pace = (C.back() - C[static_cast<size_t>(From)]) / 60.0;
		const int Tenth = static_cast<int>(Fps * 0.1 + 0.5), Half = static_cast<int>(Fps * 0.5);
		double Sum = 0.0;
		int N = 0;
		for (int F = From + Half; F + Half + Tenth < Frames; F += Tenth, ++N)
		{
			const auto At = [&C](int I) { return C[static_cast<size_t>(I)]; };
			const double Mean = (At(F + Half) - At(F - Half)) / (2.0 * Half), Here = (At(F + Tenth) - At(F)) / Tenth;
			Sum += Mean > 0.0 ? (Here / Mean - 1.0) * (Here / Mean - 1.0) : 1.0;
		}
		Out.Uneven = std::sqrt(Sum / std::fmax(1, N));
		return Out;
	}

	int Big()
	{
		int Bad = 0;
		const auto Say = [&Bad](bool bOk, const char* What, double Fps, double Speed, double Ms, const Seen& A, const Seen& B)
		{
			if (bOk) return;
			++Bad;
			std::printf("FAIL: %s, %.0f frames a second, x%.0f, %.0f ms a battle second: pace %.2f (%.2f before), %d stands of %.0f ms at the longest (%d of %.0f), uneven by %.2f (%.2f), the stride turned %d times\n",
				What, Fps, Speed, Ms, B.Pace, A.Pace, B.Told.Stands, B.Told.LongestMs, A.Told.Stands, A.Told.LongestMs, B.Uneven, A.Uneven, B.Turns);
		};
		for (const double Fps : { 30.0, 57.0, 60.0, 120.0 })
		{
			for (const double Speed : { 1.0, 2.0, 4.0 })
			{
				const double Room = 2000.0 / Speed;
				for (const double Share : { 0.1, 0.4, 0.6, 0.8, 0.9, 1.1, 1.3, 1.45, 1.8 })
				{
					const double Ms = Share * Room;
					const Seen Was = Watch(Fps, Speed, Ms, false, 0), Eased = Watch(Fps, Speed, Ms, true, 0), Both = Watch(Fps, Speed, Ms, true, 1);
					// (x1: neither cure touches it, however slow the rules)
					if (Speed == 1.0)
					{
						Say(Eased.Clock == Was.Clock && Both.Clock == Was.Clock && Both.Turns == 0, "x1 is not as it was", Fps, Speed, Ms, Was, Both);
						continue;
					}
					// (the rules keep up: once their lead is made, the full pace)
					if (Share <= 0.9)
					{
						Say(std::fabs(Eased.Told.Given - Eased.Told.Asked) < 1e-6 && Eased.Told.Stands == 0, "a battle the rules keep up with is slowed", Fps, Speed, Ms, Was, Eased);
					}
					if (Share <= 0.6) Say(Both.Turns == 0, "the men moved on every other step without need", Fps, Speed, Ms, Was, Both);
					if (Share >= 1.1)
					{
						Say(Was.Told.Stands > 15, "the way it was does not stand here, so this shows nothing", Fps, Speed, Ms, Was, Was);
						Say(Eased.Told.Stands == 0 && Eased.Uneven < 0.12 && Eased.Uneven < 0.4 * Was.Uneven, "the eased clock still jerks", Fps, Speed, Ms, Was, Eased);
						Say(Eased.Pace > 0.98 * Was.Pace, "the eased clock loses pace", Fps, Speed, Ms, Was, Eased);
						Say(Both.Told.Stands == 0 && Both.Uneven < 0.12, "both cures together still jerk", Fps, Speed, Ms, Was, Both);
						Say(Both.Pace > 0.99 * std::fmin(Speed / 2.0, Was.Pace / LandLivePace::WideShare * 0.98), "the wide stride does not win the speed back", Fps, Speed, Ms, Was, Both);
					}
					Say(Both.Turns <= 1, "the stride is taken up and put down again", Fps, Speed, Ms, Was, Both);
				}
			}
		}
		const Seen Was = Watch(60.0, 4.0, 650.0, false, 0), Eased = Watch(60.0, 4.0, 650.0, true, 0), Both = Watch(60.0, 4.0, 650.0, true, 1);
		std::printf("land_live_pace_test: at x4 a battle whose rules take 650 ms over a battle second ran at x%.2f and stood %d times a minute (%.0f ms at the longest); eased x%.2f and %d; with the wide stride too x%.2f and %d: %s\n",
			2.0 * Was.Pace, Was.Told.Stands, Was.Told.LongestMs, 2.0 * Eased.Pace, Eased.Told.Stands, 2.0 * Both.Pace, Both.Told.Stands, Bad ? "FAILED" : "passed");
		return Bad;
	}
}

int main()
{
	int Failures = 0;
	long PiecesWas = 0, EmptyWas = 0, PiecesNow = 0;
	for (const double Fps : { 24.0, 30.0, 45.0, 57.0, 60.0, 90.0, 120.0, 144.0 })
	{
		for (const double Speed : { 1.0, 2.0, 4.0 })
		{
			const Tally Was = Play(Fps, Speed, true), Now = Play(Fps, Speed, false);
			PiecesWas += Was.Pieces;
			EmptyWas += Was.Empty;
			PiecesNow += Now.Pieces;
			if (Now.Empty != 0 || Now.Pieces == 0)
			{
				++Failures;
				std::printf("FAIL: %.0f frames a second at x%.0f: %ld of %ld pieces with nothing fought\n", Fps, Speed, Now.Empty, Now.Pieces);
			}
			if (Now.Behind > 0.5 * LandLivePace::Step + 1e-6)
			{
				++Failures;
				std::printf("FAIL: %.0f frames a second at x%.0f: the rules %.3f s short of what was wanted\n", Fps, Speed, Now.Behind);
			}
			if (Now.Steps != Was.Steps)
			{
				++Failures;
				std::printf("FAIL: %.0f frames a second at x%.0f: %ld steps fought, %ld before\n", Fps, Speed, Now.Steps, Was.Steps);
			}
		}
	}
	// (the way it was does make empty ones here, or this test would show nothing)
	if (EmptyWas * 2 < PiecesWas)
	{
		++Failures;
		std::printf("FAIL: the old way made only %ld empty pieces of %ld\n", EmptyWas, PiecesWas);
	}
	std::printf("land_live_pace_test: %ld pieces, none empty; before, %ld of %ld were: %s\n", PiecesNow, EmptyWas, PiecesWas, Failures ? "FAILED" : "passed");
	Failures += Big();
	return Failures ? 1 : 0;
}
