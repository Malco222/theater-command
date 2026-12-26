#pragma once

#include <cstdint>
#include <vector>

/**
 * The film sky (release 2, the trial "filmsky"; Brian, 24 December: "improving the graphics", "like I'm watching a World
 * War II movie"). The land battle's clouds were the air battle's puffs, made to be flown past: from the ground they are
 * hard-edged lumps of one kind (the Mac's stills of 24 December), and 230,000 triangles of them. Here a whole sky, worked
 * out once off the Mac (Tools/film_sky), hangs round the eye as a painted dome, the way a film hangs one behind its set.
 *
 * The picture holds no colours: how much of the sun and of the sky's light each cloud gives back, how far off it is and
 * how much of it there is, so that the battle's own day colours it (Inks) and M_LandFilmSky hazes it. It is laid out by
 * the way round from the sun and by height, low sky large. This file says which picture a day gets, how the dome is made
 * and turned, and with what inks. Engine-free; field metres, x east, y north, z up.
 */
namespace LandDome
{
	/** The pictures, Tools/land_look/T_LandSky<Name>.png. */
	enum class Kind : uint8_t
	{
		Fair,   // a fair day's small clouds
		Towers, // towering summer clouds
		Low,    // the same under a low sun: winter, and the hours after dawn and before dusk
		Deck,   // a closed grey deck
		Dry     // a desert's: high thin streaks, and a few small clouds far off over the skyline
	};
	const char* NameOf(Kind K);

	/** The picture for a day: its cover (0 to 1), whether a deck closes it, the sun's height in degrees, and whether the
	 * land lies under a desert's sky (LandScape::DrySky), which has no fair day's clouds. */
	Kind KindOf(bool bDeck, double Cover, double SunUp, bool bDry = false);

	/** How high above the horizon the picture's row lies, degrees, Up its share of the way from the bottom row to the top
	 * (Tools/film_sky's rays are laid the same way); and back. */
	double HeightAt(double Up);
	double UpAt(double Height);

	/** The dome about the eye at 0, a metre in radius: a point for each corner, its place on the picture (across from the
	 * sun, clockwise from above; down from overhead) and how much of the clouds is left there (they melt into the haze at
	 * the horizon: 0 at the foot). The sun is north (+y); bTurned: the picture the other way round, so that one picture
	 * makes two skies. */
	struct Shape
	{
		struct Point
		{
			double X, Y, Z;
			float U, V, Left;
		};
		std::vector<Point> Points;
		std::vector<int> Triangles;
	};
	Shape Make(bool bTurned, int Round = 128, int Rings = 48);

	/** The light on the clouds, linear, in the haze's measure (1 about paper white): Sun is what a cloud square to the sun
	 * gives back, Sky what one open to the sky's light does. */
	struct Ink
	{
		double Sun[3], Sky[3];
	};
	/** SunUp in degrees; Overcast 0 to 1. */
	Ink InksOf(Kind K, double SunUp, double Overcast);

	/** How far the wind has turned the dome, degrees, Seconds into the battle: about half a degree a minute, so that the
	 * clouds are seen to move over a battle and their lit sides still face the sun; never past MostTurn. */
	constexpr double MostTurn = 12.0;

	/** How much of the day's haze lies over the clouds, by how far off they are (the power of the picture's clear air). At
	 * 0.4 the clouds over a skyline stood out sharper than the hills before them, a wall of grey slabs behind a pale ridge. */
	constexpr double HazePower = 0.8;
	double TurnAt(double Seconds, bool bTurned);
}
