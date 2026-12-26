// How the film of a burning dump's smoke (plume.cpp, T_LandPlume.png) lies on the column it is of, and when each of its
// pictures is: Battle/LandVeil.h and M_LandVeil (Tools/build_content.py) go by the same numbers (Tools/land_front holds them
// to it).
#pragma once

namespace LandPlume
{
	constexpr int Pictures = 64, Before = 12; // the film; and how many are taken before it, for its end to run into its beginning
	constexpr float Every = 1.6f;            // seconds from one picture to the next
	constexpr float HighM = 480.0f;          // how much of the column a picture shows, metres
	/** Half of what a picture shows across at this share of its height, metres. */
	constexpr float HalfWide(float Up) { return 18.0f + 128.0f * Up; }
}
