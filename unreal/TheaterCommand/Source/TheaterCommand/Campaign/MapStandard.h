#pragma once

/**
 * ---- (release 2, tc.Map.FlagsHome; the MacBook Air's pictures of 25 December 2026: from high up Latvia's flag flew over
 * Tallinn and Lithuania's over Riga)
 *
 * A piece's standard grows as the eye rises, up to three times life, and its pole grew with it: from the height where Europe
 * is seen whole a flag flew some forty map units north of the army it belongs to, and that is over the next country. Now the
 * pole keeps its length on the table: a standard that has grown is let down into the ground along its pole, until what hangs
 * lowest on it (the strength plate, or an ally's pennant) is as near the base as a grown one needs. At life size nothing
 * changes. No engine in it: its cloud test is Tools/map_names.
 */
namespace TheaterMapStandard
{
	/** How far a standard is let down along its pole. Hangs: how high over the pole's foot its lowest part ends at life size. Growth: how many times life it stands. In Hangs' own measure. */
	inline double LetDown(double Hangs, double Growth)
	{
		if (Hangs <= 0.0 || Growth <= 1.0)
		{
			return 0.0;
		}
		// (from its own height at life size down to under a third of it at twice life: clear of the men while they can be told apart)
		const double T = Growth < 2.0 ? Growth - 1.0 : 1.0, Eased = T * T * (3.0 - 2.0 * T);
		return Hangs * (Growth - 1.0 + 0.7 * Eased);
	}
}
