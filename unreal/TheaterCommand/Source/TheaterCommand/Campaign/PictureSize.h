// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

/**
 * (Release 2, 22 December 2026, tc.Speed.Size.) How large the picture is drawn before Unreal's upscaler brings it to the
 * screen's size, by what the graphics chip can keep up with: the arithmetic alone, with nothing of Unreal's in it, so that
 * it is tried against made-up chips in the cloud (Tools/speed/speed_rules_test.cpp). TheaterSpeed.cpp feeds it one frame
 * at a time and lays what it answers as r.ScreenPercentage.
 *
 * The answer is a share of the size the game would draw at by itself: 1 its own size, 0.85 the least. It is a slow hand.
 * It looks at stretches of two seconds. A stretch that made too few frames, with the chip the reason, takes the size down
 * by as much as should mend it, at most a tenth; a minute of good stretches lets one small step back up, on trial: if the
 * frames fall again soon after, the step is taken back and the next try waits twice as long. Where the frames are well
 * over what is asked the step comes sooner, but not within three quarters of a minute of the last time the size had to
 * come down: a fight has quiet seconds, and in Normandy on the hot MacBook Air (22 December 2026) each of them brought
 * the size up and the next salvo took it down again, some 25 times in four minutes.
 *
 * Whether a stretch fell short is told by the frames made against the frames asked, not by the chip's own time: under a
 * cap Apple's chips slow their own clock to fill the time they are given, so a chip with room to spare reads as a busy one.
 */
struct FPictureSize
{
	// ---- What it is asked (set by the caller before each frame) ----
	double Aim = 50.0; // the frames a second it works for, where no lower cap is in force
	double Least = 0.85; // the smallest share of its own size the picture is ever drawn at

	// ---- What it answers ----
	double Share = 1.0;

	enum class EStep { None, Down, Up, TakenBack };

	/** The frames a second asked now: the aim, or the cap in force where that is lower. */
	double Asked(double Cap) const { return Cap > 0.0 && Cap < Aim ? Cap : Aim; }

	/** Back to its own size, with everything learnt let go. */
	void Rest()
	{
		*this = FPictureSize();
	}

	/**
	 * One frame: the clock, how long the frame took, the chip's time for it (ms), the cap in force (0 none), and whether
	 * the frame is a fair one (the window in front, the cap's own wait kept). Answers whether Share has moved.
	 */
	EStep Frame(double Now, double Took, double ChipMs, double Cap, bool bFair)
	{
		const double Ask = Asked(Cap);
		// (a hitch, three frames' time or more, is not the chip's pace; nor are the frames just after a change of size,
		// while the upscaler takes up the new one)
		if (!bFair || Took <= 0.0 || Took > 3.0 / Ask || Now < QuietUntil)
		{
			if (!bFair)
			{
				Clear(); // (the window behind, or a wait overrun: the stretch is begun again)
			}
			return EStep::None;
		}
		Clock += Took;
		Chip += ChipMs * Took; // (weighed by the time each frame stood)
		++Frames;
		if (Clock < Stretch)
		{
			return EStep::None;
		}
		const double Made = static_cast<double>(Frames) / Clock;
		const double ChipSeen = Chip / Clock;
		const double FrameMs = 1000.0 / Made;
		Clear();
		const bool bShort = Made < 0.97 * Ask;
		const bool bChip = ChipSeen >= 0.8 * FrameMs;
		if (bShort)
		{
			Good = 0;
			if (!bChip)
			{
				return EStep::None; // (the game's own thread or the draw thread is the reason: a smaller picture mends nothing)
			}
			if (TryFrom > 0.0 && Now - TryFrom <= TryFor)
			{
				// The step up just tried is more than the chip can keep: back, and a longer wait before the next.
				TryFrom = 0.0;
				Wait = Wait * 2.0 < WaitMost ? Wait * 2.0 : WaitMost;
				Share = TryBefore;
				Fell(Now);
				return Settle(Now, EStep::TakenBack);
			}
			if (Share <= Least)
			{
				return EStep::None;
			}
			// About half of the chip's time goes with the number of points drawn, the rest not (the upscaler, the
			// interface, the sun's shadows): what the points must come to for the stretch to have made the frames asked,
			// and the side of a square that has so many. Never more than a tenth of the size at a step.
			const double Want = Made / (1.03 * Ask); // (a little over what is asked, so that the next noise is not short again)
			double Points = (Want - (1.0 - PointsPart)) / PointsPart;
			Points = Points < 0.25 ? 0.25 : Points;
			double Factor = Root(Points);
			Factor = Factor < 0.90 ? 0.90 : Factor > 0.97 ? 0.97 : Factor;
			Share = Share * Factor > Least ? Share * Factor : Least;
			TryFrom = 0.0;
			Fell(Now);
			return Settle(Now, EStep::Down);
		}
		++Good;
		if (TryFrom > 0.0 && Now - TryFrom > TryFor)
		{
			TryFrom = 0.0; // (the step tried has held)
			Wait = Wait * 0.5 > WaitLeast ? Wait * 0.5 : WaitLeast;
		}
		// Up again: soon where there is room that can be seen (frames well over the aim with no cap to hide them) and the
		// size has not had to come down for a while, after the wait where there is not.
		const bool bRoom = Made >= 1.2 * Ask && Now - FellAt >= Calm;
		if (Share < 1.0 && TryFrom == 0.0 && Good >= (bRoom ? 3 : 5) && (bRoom || Now - MovedAt >= Wait))
		{
			TryBefore = Share;
			TryFrom = Now;
			RoseAt = Now;
			Share = Share * 1.06 < 0.995 ? Share * 1.06 : 1.0;
			return Settle(Now, EStep::Up);
		}
		return EStep::None;
	}

private:
	static constexpr double Stretch = 2.0; // seconds of fair frames judged together
	static constexpr double PointsPart = 0.5; // the part of the chip's time that goes with the points drawn
	static constexpr double TryFor = 12.0; // seconds a step up is on trial
	static constexpr double WaitLeast = 60.0, WaitMost = 240.0; // seconds at a size before a step up is tried with no room seen
	static constexpr double CalmLeast = 45.0, CalmMost = 120.0; // seconds since the size last came down before room seen counts

	double Clock = 0.0, Chip = 0.0;
	int Frames = 0;
	int Good = 0; // (good stretches one after another)
	double Wait = WaitLeast;
	double MovedAt = 0.0, QuietUntil = 0.0;
	double TryFrom = 0.0, TryBefore = 1.0;
	double Calm = CalmLeast;
	double FellAt = -1.0e9, RoseAt = -1.0e9; // (when the size last came down, and last went up: long ago)

	void Clear()
	{
		Clock = Chip = 0.0;
		Frames = 0;
	}

	/** The size has had to come down: soon after a step up, the next room seen is waited on for longer. */
	void Fell(double Now)
	{
		if (Now - RoseAt <= 60.0)
		{
			Calm = Calm * 2.0 < CalmMost ? Calm * 2.0 : CalmMost;
		}
		else if (Now - FellAt > 2.0 * Calm)
		{
			Calm = CalmLeast;
		}
		FellAt = Now;
	}

	EStep Settle(double Now, EStep Step)
	{
		MovedAt = Now;
		QuietUntil = Now + 0.5;
		Good = 0;
		Clear();
		return Step;
	}

	/** The square root, by Newton's steps (this header brings in nothing). */
	static double Root(double Of)
	{
		double Guess = 1.0;
		for (int Round = 0; Round < 12; ++Round)
		{
			Guess = 0.5 * (Guess + Of / Guess);
		}
		return Guess;
	}
};
