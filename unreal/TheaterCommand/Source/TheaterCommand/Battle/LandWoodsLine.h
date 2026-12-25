#pragma once

/**
 * The line round the woods on the general's screen (release 2: "HIDE IN THE WOODS": a block standing in woods as the clock
 * starts is hidden). Plain C++, no engine, so the cloud test can hold it (Tools/land_live/woods.sh).
 *
 * The rules know the woods by squares of 25 m, and the line once ran along the squares: a stair of right angles round
 * trees that stand as nature has them (the film critic on the Mac's stills of 25 December 2026, fault L13). Now the
 * squares' edges are joined into whole lines, softened and drawn taut as a cord is: corners are rounded, a stair becomes
 * a slant.
 *
 * The rule itself is unchanged: a block is hidden where the square under its middle is woods, and its own tag says so
 * while he holds it. The line keeps to that by a few metres: 2 m inside a straight edge, up to 9 inside a tip, and never
 * more than Out metres outside, in an inner corner. Every square's middle lies on its right side.
 */

#include "Battle/LandFeed.h"

#include <utility>
#include <vector>

namespace LandWoodsLine
{
	/** How far a line may run outside the woods' squares, metres. */
	constexpr double Out = 2.6;

	/**
	 * The lines round the woods that reach into a box (x0, y0, x1, y1, field metres): two points a stretch, one stretch
	 * after the other along each line, the next one's first point being the last one's second.
	 */
	std::vector<std::pair<double, double>> Round(const LandFeed::Field& F, const double* Box);
}
