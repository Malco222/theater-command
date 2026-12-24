#pragma once

#include <cmath>

/**
 * How much of the field the picture shows, for whoever puts a name on it or reads a click off it.
 *
 * A camera's angle in Unreal is the one across a picture of the camera's own shape, 16 to 9 unless it is set. In a
 * window of another shape Unreal holds on to that picture's height, not its width (AspectRatio_MaintainYFOV, the
 * engine's own setting), so in a window less wide than 16 to 9, a MacBook's, less is seen at the sides than the angle
 * says and everything stands farther from the middle. The Mac's pictures of 24 December: in a window of 1441 by 878
 * the 3rd Panzer's name stood 36 dots short of its tanks, and at sea the rings a tenth short of their ships.
 *
 * Plain C++, held by Tools/land_live/lens.sh.
 */
namespace LandLens
{
	/** The share of its angle a lens shows from the middle to the side: 1 where the width is what is kept
	 * (bKeepsAcross) or the window has the lens's own shape, less in a window less wide. LensShape and the window are
	 * width over height. */
	inline double Share(double LensShape, double Wide, double High, bool bKeepsAcross)
	{
		return bKeepsAcross || !(LensShape > 0.0) || !(Wide > 0.0) || !(High > 0.0) ? 1.0 : Wide / High / LensShape;
	}

	/** Half the picture's width at one metre from the eye, for a lens of this many degrees. */
	inline double HalfAcross(double Degrees, double ShareSeen)
	{
		return std::tan(Degrees * 0.5 * 3.14159265358979323846 / 180.0) * ShareSeen;
	}
}
