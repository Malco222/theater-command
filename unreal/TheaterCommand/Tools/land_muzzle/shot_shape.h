// How the filmed gun shot's pictures are taken: when each is of and how much it shows. shot.cpp films by it, and the game
// shows them by the same figures (Effects/TheaterFxCore's ShotPicture, ShotWide and LayShot); land_muzzle_test.cpp holds the
// two to each other, for a picture shown at another size than it was taken at would jump from one to the next.
#pragma once

#include <cmath>

namespace LandMuzzle
{
	constexpr float MuzzleM = 2.0f;   // (how high the muzzle is, metres)
	constexpr float Lasts = 6.0f;     // (seconds from the shot to the last picture)
	constexpr int Pictures = 16;

	/** When a picture is of: close together while the jet shoots out, further apart as the cloud hangs. */
	inline float ShotAtS(int I)
	{
		return 0.01f + 0.02f * (std::pow(1.0f + Lasts / 0.02f, static_cast<float>(I) / static_cast<float>(Pictures - 1)) - 1.0f);
	}

	/** How much a picture shows from side to side, metres, seen from the side; from nearly ahead AheadShows of that. It is half
	 * as high. */
	inline float ShotWide(float T) { return 2.6f + 16.5f * (1.0f - std::exp(-std::pow(T / 0.28f, 0.7f))); }
	constexpr float AheadShows = 1.05f;

	/** How much of a picture lies behind the muzzle, a share of its width. */
	constexpr float BehindSide = 0.2f, BehindAhead = 0.42f;
}
