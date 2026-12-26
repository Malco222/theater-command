#pragma once

/**
 * When a battle's title card may lift (tc.Speed.BattleCard, off as it comes; Campaign/TheaterSpeed.h). Plain C++ with no
 * header of the engine's, so that the cloud plays it over the frames of the Mac's own logs (Tools/battle_card).
 *
 * Why. A land battle the player fights is laid in one frame of 3 to 7 s, the campaign's map standing still meanwhile;
 * then its field is shown for a third of a second and stands again, three to seven times, 0.8 to 2.2 s in all, as the
 * first piece of the rules' news makes every man and vehicle and the Mac draws them for the first time (26 openings in
 * the logs of the night of 24 December 2026). An air battle has had its opening held behind black since version 1.5.1
 * (AAirBattle::WarmTick); this is the same for a land battle, with the card up before the long frame as well.
 *
 * The rule is the air battle's: so many quick frames in a row, on every count the engine gives, and not before the
 * battle has what it opens with; and never longer than Most, whatever happens.
 */
namespace BattleOpening
{
	/** The card stands so long at least and at most once the field is laid, seconds. */
	constexpr double Least = 0.4;
	constexpr double Most = 12.0;
	/** So many frames in a row under so many ms each before it lifts. */
	constexpr int QuickWanted = 8;
	constexpr double QuickMs = 80.0;
	/** The seconds it takes to clear. */
	constexpr double Clears = 0.6;
	/** The frames it is drawn in before the long one that lays the field: one to reach the window, and one to spare. */
	constexpr int Drawn = 2;

	enum class Why
	{
		Held,    // (it stands on)
		Quick,   // the frames quick again
		Longest, // it stood its longest
		Asked    // the battle has something to say (its rules failed, or it is over already): lifted at once
	};

	/** The card held from the first whole frame after the field is laid: one Step a frame. */
	struct Hold
	{
		int Quick = 0;
		int Frames = 0;
		double Slowest = 0.0;

		/** The frame just ended on the engine's three counts (ms), and the seconds since the field was laid. bThere: the
		 * battle has the men and vehicles it opens with (quick frames before that count for nothing). bBusy: something
		 * is still being got ready behind the card. bMustShow: it must be seen now. */
		Why Step(double FrameMs, double GameMs, double DrawMs, double Seconds, bool bThere, bool bBusy, bool bMustShow)
		{
			++Frames;
			const double Two = FrameMs > GameMs ? FrameMs : GameMs;
			const double Ms = Two > DrawMs ? Two : DrawMs;
			Slowest = Ms > Slowest ? Ms : Slowest;
			Quick = bThere && FrameMs < QuickMs && GameMs < QuickMs && DrawMs < QuickMs ? Quick + 1 : 0;
			if (bMustShow)
			{
				return Why::Asked;
			}
			if (Seconds >= Most)
			{
				return Why::Longest;
			}
			return Quick >= QuickWanted && !bBusy && Seconds >= Least ? Why::Quick : Why::Held;
		}
	};

	/** How much of the card is left so many seconds after it began to clear: 1 whole, 0 gone; slow at both ends. */
	inline double Left(double Seconds)
	{
		const double T = Seconds <= 0.0 ? 0.0 : Seconds >= Clears ? 1.0 : Seconds / Clears;
		return 1.0 - T * T * (3.0 - 2.0 * T);
	}
}
