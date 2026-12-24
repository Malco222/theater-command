// How the sun falls on the country under an air battle (release 2, 24 December 2026; AIR-SCENE.md item 168). The country is flat
// sheets with a painted picture on them, and flat ground gets no more of the sun than its height gives: over Bremen at noon in
// December, 13 degrees up, a fifth of what falls on a wing turned to it. So the bombers' eye went from bright cloud to a city near
// black at midday (32 of 255). No cameraman films it so: the lens is opened for the ground. The scene has one exposure for all it
// shows, so the ground is opened instead: its sheets are lit as if they leaned toward the sun until they get at least Least of
// its light. The clouds' shade falls on them as before, and a summer sun, which gives as much by itself, changes nothing.
// Plain numbers, for AAirBattle::LandNormal and the cloud test alike.
#pragma once

#include <algorithm>
#include <cmath>

namespace AirGroundLight
{
	/** The least share of the sun's whole light that the country gets by day where no cloud stands before it. */
	constexpr double Least = 0.8;

	/** A way in the engine's axes, one long; Z is up. */
	struct Way
	{
		double X = 0.0, Y = 0.0, Z = 1.0;
	};

	/** The way the ground faces to get AtLeast of a sun that stands toward (X, Y, Z): straight up where the sun is high enough
	 * to give that much, else leaning toward the sun as little as gives it. */
	inline Way Facing(double X, double Y, double Z, double AtLeast = Least)
	{
		const double Level = std::hypot(X, Y), Size = std::hypot(Level, Z);
		AtLeast = std::clamp(AtLeast, 0.0, 1.0);
		if (!(Size > 1e-9) || !(Level / Size > 1e-6) || Z / Size >= AtLeast || Z <= 0.0)
		{
			return Way();
		}
		// (the sun's own height and the angle at which it gives AtLeast: under a right angle together, since Z / Size is less)
		const double Up = std::atan2(Z, Level) + std::acos(AtLeast);
		return { std::cos(Up) * X / Level, std::cos(Up) * Y / Level, std::sin(Up) };
	}
}
