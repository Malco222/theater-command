// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

/**
 * (Release 2, 22 December 2026, tc.Speed.Waste. On 15 December an older copy of the game stood open behind the one Brian
 * was playing from four in the afternoon until ten at night, drawing as fast as it could, and his own game made 18
 * pictures a second where the same Mac had made 59 a week before. And every sitting began with a start screen left
 * standing that held the fanless Mac at heavy heat before the war was entered.) How many pictures a second are worth
 * drawing now: the rule alone, with nothing of Unreal's in it, so that it is tried in the cloud
 * (Tools/speed/speed_rules_test.cpp). TheaterSpeed.cpp puts what it answers in force.
 *
 *   The window behind another for two seconds and a half: ten a second, thirty where something is under way on it (a
 *     battle, the month being played), which is to look right from the corner of an eye.
 *   No key, button or mouse touched for a while (ten seconds on the start screen, thirty on the map) and nothing under
 *     way: thirty. The first touch frees it in the same frame.
 *   Otherwise: a hair over the sixty the screen can show. What is drawn beyond that is never seen, and is only heat.
 */
struct FWastedPictures
{
	enum class EWhy { Screen, Idle, Behind };

	double BehindSince = -1.0; // (since when the window has been behind another; under 0: it is in front)
	EWhy Why = EWhy::Screen; // (what the last answer rests on)

	int Cap(double Now, bool bInFront, double SinceTouched, bool bStartScreen, bool bUnderWay)
	{
		if (bInFront)
		{
			BehindSince = -1.0;
		}
		else if (BehindSince < 0.0)
		{
			BehindSince = Now;
		}
		if (BehindSince >= 0.0 && Now - BehindSince >= 2.5)
		{
			Why = EWhy::Behind;
			return bUnderWay ? 30 : 10;
		}
		if (!bUnderWay && SinceTouched >= (bStartScreen ? 10.0 : 30.0))
		{
			Why = EWhy::Idle;
			return 30;
		}
		Why = EWhy::Screen;
		return 62;
	}
};
