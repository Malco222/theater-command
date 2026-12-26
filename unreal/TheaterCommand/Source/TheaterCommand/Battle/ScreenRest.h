#pragma once

#include <algorithm>
#include <cmath>
#include <string>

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

	/**
	 * A quiet stretch that passes by itself (release 2, the row `quietpass`; Brian, 25 December 2026 03:47Z, of a wait before
	 * a battle: "it is just a waste of time", and 24 December: "like I'm watching a World War II movie"). The key N skips a
	 * stretch in which nobody fights and nobody can; who only watches never pressed it, and sat through three real minutes
	 * of marching before a land battle's first shot, and three of an air raid's seventeen over a fleet. So where the screen
	 * offers that key and he has touched nothing for a while, it presses itself, as a film cuts to where something happens.
	 * The last seconds are counted on the plate, and whatever he touches begins the wait anew.
	 */
	class QuietPass
	{
	public:
		/** Real seconds of quiet with nothing touched before it goes: in the air; there under the target's guns, for flak is a
		 * thing to watch a while; and on land, where the quiet before the first shot is his time to look about and give his
		 * orders. The last of them are counted on the plate. */
		static constexpr double InTheAir = 8.0, UnderFlak = 20.0, OnLand = 20.0, Counted = 5.0;

		/** One frame of Real seconds. bQuiet: the key is offered, he touches nothing and nothing waits for him. True once, as it
		 * is to go. bTouched: he moved the pointer or pressed a key; where that stops a count, he wants to stay, and it counts
		 * no more until bFight, something happening, has come and gone: whoever watched his army march up had to nudge the
		 * mouse every twenty seconds (the land testers, SCREENS7-7). */
		bool Step(double Real, bool bQuiet, double Wait, bool bTouched = false, bool bFight = false)
		{
			bStays = !bFight && (bStays || (bTouched && Counts() > 0));
			Of = Wait;
			For = bQuiet && !bTouched && !bStays ? For + std::clamp(Real, 0.0, 0.25) : 0.0;
			if (For < Of)
			{
				return false;
			}
			For = 0.0;
			return true;
		}
		/** The seconds left as the plate counts them; 0: it does not count. */
		int Counts() const { return For > 0.0 && Of - For <= Counted ? std::max(1, static_cast<int>(std::ceil(Of - For - 1.0e-9))) : 0; }
		/** What the key's plate says it does. */
		std::string Says() const { return Counts() > 0 ? "SKIPPING AHEAD IN " + std::to_string(Counts()) + ". MOVE THE MOUSE TO STAY" : "SKIP AHEAD"; }

	private:
		double For = 0.0, Of = InTheAir;
		bool bStays = false;
	};
}
