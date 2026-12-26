#pragma once

#include <algorithm>

/**
 * A battle's screen that steps aside while he only watches (release 2, the row `stepback`; Brian, 24 December 2026 12:37Z:
 * "making sure the gameplay during the battles is easy and fun yet realistic like I'm watching a World War II movie", and 26
 * December 00:26Z: "cleaner to play"). Bars, cards, name plates and the map fade away once he has touched nothing for a
 * while, and all of it is back a moment after he moves the pointer or presses a key.
 *
 * Like the controls over a film on a television: there when you reach for them, gone when you sit back.
 *
 * Plain C++, a clock and no more: what counts as a touch and when the screen has to stay is the screen's own to say.
 * Tools/land_screen/stepback.sh holds it.
 */
namespace ScreenRest
{
	class Rest
	{
	public:
		/** Real seconds with nothing touched before it goes, the seconds it takes to go, and to come back. */
		static constexpr double After = 7.0, Goes = 1.6, Comes = 0.18;
		/** The first time in a battle that it has gone, a line at the foot says how to have it back, so long. */
		static constexpr double Told = 5.0;
		/** What must not go with the rest (bKeep) comes back, or stays, in this time. */
		static constexpr double Keep = 0.5;

		/** One frame of Real seconds. bTouched: he moved the pointer, pressed or turned something since the last; bMayGo: nothing
		 * on the screen waits for him or is being read; Wait: another time than After before it goes; bKeep: an army is near
		 * breaking, or the day near its end, and the few words that say so stand whatever has gone (a man who only watched
		 * never saw YOUR ARMY IS NEAR BREAKING in the last 90 seconds before it did; the land testers, 26 December 2026). */
		void Step(double Real, bool bTouched, bool bMayGo, double Wait = After, bool bKeep = false)
		{
			// (a frame that hung is no sign that he sat still)
			const double Dt = std::clamp(Real, 0.0, 0.25);
			Hands = bTouched ? 0.0 : Hands + Dt;
			Quiet = bTouched || !bMayGo ? 0.0 : Quiet + Dt;
			Gone = std::clamp(Gone + (Quiet >= Wait ? Dt / Goes : -Dt / Comes), 0.0, 1.0);
			Kept = std::clamp(Kept + (bKeep ? Dt / Keep : -Dt / Keep), 0.0, 1.0);
			if (Gone >= 1.0)
			{
				ToldFor += Dt;
			}
			else if (ToldFor > 0.0 && Gone <= 0.0)
			{
				ToldFor = Told; // (he has found the way back: said once)
			}
		}
		/** All of it there again, at once. */
		void Clear() { Hands = Quiet = Gone = Kept = 0.0; }

		/** How far it is away, 0 as ever to 1 gone, eased at both ends. */
		double Away() const { return Gone * Gone * (3.0 - 2.0 * Gone); }
		/** How plainly the few words stand that must not go, 0 to 1: as much as the screen itself, or more. */
		double Keeps() const { return std::max(1.0 - Away(), Kept); }
		/** For how long he has touched nothing, whatever stands on the screen. */
		double HandsOff() const { return Hands; }
		/** How plainly the line at the foot stands, 0 to 1. */
		double Telling() const
		{
			return Gone < 1.0 || ToldFor >= Told ? 0.0 : std::clamp(std::min(ToldFor / 0.4, (Told - ToldFor) / 0.8), 0.0, 1.0);
		}

	private:
		double Hands = 0.0, Quiet = 0.0, Gone = 0.0, Kept = 0.0, ToldFor = 0.0;
	};
}
