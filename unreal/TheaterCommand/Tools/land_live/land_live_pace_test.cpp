// The live ground battle's rules thread (Battle/LandLivePace.h): asked for a piece only when a step of the rules is due.
// The rules here are a clock that rounds as TC.landTo does (src/battle/land/live.ts: to, tick), the picture a clock at
// 24 to 144 frames a second and at x1, x2 and x4, with a pause in the middle; both sides as FLandLive::Run and
// ALandBattle::LiveClock have them. Checked: no piece is empty; the rules are never further behind than half a step once
// they have caught up; and the battle is fought in the very steps it was before.
// Usage: land_live_pace_test
#include "Battle/LandLivePace.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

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
	return Failures ? 1 : 0;
}
