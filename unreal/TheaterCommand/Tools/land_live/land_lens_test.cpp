// What the battle's lens shows in a window that is not 16 to 9 (Battle/LandLens.h), held to what the Mac's own pictures
// of 24 December measured: in a window of 1441 by 878 the 3rd Panzer's tanks stood round 1184 dots across where the
// older sum put its name at 1148; at sea, 1920 by 1200, a battleship 875 dots left of the middle had her ring at 788.
// Tools/land_live/lens.sh runs it.

#include "Battle/LandLens.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace
{
	int Failures = 0;

	void Near(double Is, double Should, double Slack, const char* What)
	{
		const bool bRight = std::fabs(Is - Should) <= Slack;
		std::printf("%s %s: %.4f (%.4f)\n", bRight ? "ok  " : "FAIL", What, Is, Should);
		if (!bRight) ++Failures;
	}

	/** Dots across for a thing this far to the right a metre before the eye. */
	double PixelOf(double Right, double HalfAcross, double Wide)
	{
		return (Right / HalfAcross + 1.0) * 0.5 * Wide;
	}
}

int main()
{
	using namespace LandLens;
	const double Lens = 16.0 / 9.0;
	const double Air = Share(Lens, 1441.0, 878.0, false), Sea = Share(Lens, 1920.0, 1200.0, false);
	Near(Share(Lens, 1920.0, 1080.0, false), 1.0, 1e-9, "a window 16 to 9 shows the whole angle");
	Near(Share(Lens, 1441.0, 878.0, true), 1.0, 1e-9, "and so does any window where the width is what is kept");
	Near(Share(1441.0 / 878.0, 1441.0, 878.0, false), 1.0, 1e-9, "and a lens given the window's own shape");
	Near(Share(0.0, 1441.0, 878.0, false), 1.0, 1e-9, "a lens with no shape: its angle as it stands");
	Near(Sea, 0.9, 1e-9, "1920 by 1200");
	for (const double Degrees : { 30.0, 55.0, 80.0 })
	{
		const double Older = std::tan(Degrees * 0.5 * 3.14159265358979323846 / 180.0);
		// (a thing the older sum put at 1148 dots of 1441, and one it put 788 dots left of 960)
		const double Tanks = (1148.0 / 1441.0 * 2.0 - 1.0) * Older, Ship = -788.0 / 960.0 * Older;
		Near(PixelOf(Tanks, HalfAcross(Degrees, Air), 1441.0), 1184.0, 2.0, "the 3rd Panzer's name over its tanks");
		Near(960.0 - PixelOf(Ship, HalfAcross(Degrees, Sea), 1920.0), 875.0, 2.0, "the battleship's ring round her");
	}
	std::printf("%s\n", Failures ? "FAIL" : "PASS: a name stands where its men are drawn");
	return Failures ? 1 : 0;
}
