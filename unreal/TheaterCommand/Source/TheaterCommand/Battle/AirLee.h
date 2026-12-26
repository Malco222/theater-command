// The lee of an aircraft that burns (release 2; AIR-SCENE.md items 201 and 212; found over 34 recorded raids, 26 December 2026).
//
// A bomber on fire that flies on leaves black smoke hanging along her path, and an eye that flies behind her in it has nothing
// but smoke before its glass: in one raid the picture beside a formation was two thirds black for eight seconds, in another the
// first attack for four and a half. From some way off her path the same smoke is the best thing in the picture. So a place for
// the eye in that lane is not taken: no more than that is decided here. Header only, plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirShow.h"

#include <algorithm>

namespace AirLee
{
	/** The lane: so many metres to each side of her path, and so much more for each metre behind her (the smoke spreads); so many
	 * air seconds behind her it has thinned enough to see through. (Measured: 10 to 20 m off her path, less than 100 m behind
	 * her, two thirds of the middle of the picture are hidden; from 20 m on next to nothing is.) */
	constexpr double WideM = 24.0, Spreads = 0.04, HangsS = 4.0;

	/** Whether an eye at Eye that goes at Goes comes into the smoke of one who burns, she at At and going at Hers, within the
	 * next For air seconds. */
	inline bool Blown(const AirShow::Vec& At, const AirShow::Vec& Hers, const AirShow::Vec& Eye, const AirShow::Vec& Goes, double For)
	{
		const double Fast = Hers.Length();
		if (Fast < 1.0)
		{
			return false;
		}
		const AirShow::Vec Way = Hers * (1.0 / Fast);
		constexpr int Looks = 4;
		for (int K = 0; K <= Looks; ++K)
		{
			const double T = For * K / Looks;
			// (how far along her path from where she is now the eye is by then, and how far she has gone on past it)
			const AirShow::Vec Off = Eye + Goes * T - At;
			const double Along = Off.Dot(Way), Behind = Fast * T - Along;
			if (Behind > 0.0 && Behind < HangsS * Fast && (Off - Way * Along).Length() < WideM + Spreads * Behind)
			{
				return true;
			}
		}
		return false;
	}
}
