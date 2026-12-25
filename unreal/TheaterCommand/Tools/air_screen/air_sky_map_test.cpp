// The small map of the sky as it draws closer (Battle/AirSkyMap), held one by one: Tools/air_screen/sky_map.sh runs it.

#include "Battle/AirSkyMap.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace AirSkyMap;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	bool Near(double A, double B, double By = 1e-6) { return std::fabs(A - B) <= By; }

	/** The map's box on the MacBook Air's window, and the board every raid flies on (src/battle/air/book.ts). */
	const Frame All = Whole(1216.0, 734.0, 207.0, 103.0, 100000.0, 50000.0);
	const Spot Target{ 50000.0, 70000.0 };
	constexpr double Ring = 6000.0;

	/** A map never shows what lies off the board's ends, and never more or less than it may. */
	void Kept(const Frame& M, const std::string& When)
	{
		Check(M.Scale >= All.Scale - 1e-12 && M.Scale <= All.Scale * Closest + 1e-12, When + ": between the whole board and four times closer");
		Check(M.Left >= -1e-6 && M.Left + M.W / M.Scale <= 100000.0 + 1e-6, When + ": never past the board's ends");
		Check(Near(M.X, All.X) && Near(M.Y, All.Y) && Near(M.W, All.W) && Near(M.H, All.H), When + ": the box stays where it is");
	}

	bool Shows(const Frame& M, const Spot& Place)
	{
		const Spot At = M.ToMap(Place);
		return M.Holds(At.X, At.Y);
	}
}

int main()
{
	Check(Near(All.Left, 0.0) && Near(All.W / All.Scale, 100000.0), "the whole board fills the map's length");
	for (const Spot& Place : { Spot{ 50000.0, 0.0 }, Spot{ 31000.0, 64000.0 }, Target })
	{
		const Spot At = All.ToMap(Place), Back = All.ToBoard(At.X, At.Y);
		Check(Near(Back.X, Place.X, 1e-6) && Near(Back.Y, Place.Y, 1e-6), "a click on a mark is the mark's own place");
	}

	{
		// The way in, nobody met: everyone and the target.
		Aim Now;
		const std::vector<Formation> Sky = { { { 50000.0, 2000.0 }, true }, { { 51000.0, 5000.0 }, true } };
		const Frame M = Fit(All, Sky, Target, Ring, Now);
		Kept(M, "the way in");
		Check(!Now.bFight && Now.bTarget && Shows(M, Target) && Shows(M, Sky[0].At) && Shows(M, Sky[1].At), "the way in: the raid and the target are on the map");
	}
	{
		// A fight half way: closer, the fighters on it.
		Aim Now;
		std::vector<Formation> Sky = { { { 50000.0, 30000.0 }, true }, { { 50500.0, 31000.0 }, true }, { { 50200.0, 33000.0 }, false } };
		const Frame M = Fit(All, Sky, Target, Ring, Now);
		Kept(M, "a fight half way");
		Check(Now.bFight && M.Scale > All.Scale * 1.5, "a fight half way: the map draws closer");
		for (const Formation& Each : Sky) Check(Shows(M, Each.At), "a fight half way: every formation in it is on the map");
		// It stays a fight a little longer than it takes to be one.
		Sky[2].At.Y = 30000.0 + (FightNear + FightStill) * 0.5 + 1000.0;
		Fit(All, Sky, Target, Ring, Now);
		Check(Now.bFight, "a fight stays one between the two distances");
		Aim Fresh;
		Fit(All, Sky, Target, Ring, Fresh);
		Check(!Fresh.bFight, "and at that distance none begins");
		Sky[2].At.Y = 30000.0 + FightStill + 2000.0;
		Fit(All, Sky, Target, Ring, Now);
		Check(!Now.bFight, "past the farther one it is over");
	}
	{
		// Over the target: the fight and the ring both.
		Aim Now;
		const std::vector<Formation> Sky = { { { 50000.0, 66000.0 }, true }, { { 49000.0, 67000.0 }, false } };
		const Frame M = Fit(All, Sky, Target, Ring, Now);
		Kept(M, "over the target");
		Check(Now.bFight && Now.bTarget && Shows(M, Target) && Shows(M, Sky[0].At) && Shows(M, Sky[1].At), "over the target: the fight and the target");
		Check(M.Scale > All.Scale * 2.0, "over the target: more than twice as close");
	}
	{
		// Every place of the board a fight can be at.
		for (double X = 5000.0; X <= 95000.0; X += 15000.0)
		{
			for (double Y = 0.0; Y <= 100000.0; Y += 12500.0)
			{
				Aim Now;
				const std::vector<Formation> Sky = { { { X, Y }, true }, { { X + 800.0, std::min(100000.0, Y + 1500.0) }, false } };
				Kept(Fit(All, Sky, Target, Ring, Now), "a fight at " + std::to_string(static_cast<int>(X / 1000.0)) + ", " + std::to_string(static_cast<int>(Y / 1000.0)) + " km");
			}
		}
		Aim Now;
		Kept(Fit(All, {}, Target, Ring, Now), "an empty sky");
	}
	{
		// The move: at once from nothing, then evenly, never past, and it arrives.
		Aim Now;
		const Frame Want = Fit(All, { { { 50000.0, 66000.0 }, true }, { { 49000.0, 67000.0 }, false } }, Target, Ring, Now);
		Check(Alike(Ease(Frame(), Want, 0.016), Want), "the first map stands at once");
		Frame M = All;
		double Was = M.Scale;
		bool bSteady = true;
		for (int K = 0; K < 600; ++K)
		{
			M = Ease(M, Want, 1.0 / 60.0);
			bSteady = bSteady && M.Scale >= Was - 1e-12 && M.Scale <= Want.Scale + 1e-12 && M.Scale < Was * 1.06;
			Was = M.Scale;
		}
		Check(bSteady, "it draws closer evenly, never past where it is going");
		Check(Alike(M, Want), "and is there within ten seconds");
		Check(!Alike(All, Want), "the two are not the same map");
	}

	std::printf(Failures ? "%d FAILED\n" : "the small map of the sky: every check passed\n", Failures);
	return Failures ? 1 : 0;
}
