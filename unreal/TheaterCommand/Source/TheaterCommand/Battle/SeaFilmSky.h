#pragma once

#include "Battle/LandDome.h"

#include <cstdint>
#include <string>

/**
 * The film sky over a sea battle (release 2, the row "seaclouds"; the owner, 24 December 2026, on all graphics: "Make it
 * look great", "Make this the new go forward standard"). The sea has had no clouds at all: a pale empty sky stood behind the
 * ships. Here one of the land battle's four skies, each worked out once off the Mac (Tools/film_sky), hangs round the eye as
 * it does there (Battle/LandDome, the paint M_LandFilmSky), coloured by the sea's own sun and haze.
 *
 * The rules send the sea no sky, so this file picks one by the battle's seed, its latitude, how high its sun stands and how
 * hard it blows (never by the year), and says how much of a clear day's light is left under it: a sea and ships in full
 * sunshine under a closed grey deck would look pasted together. Engine-free: Tools/sea_waves/sea_film_sky_test.
 */
namespace SeaFilmSky
{
	struct Day
	{
		LandDome::Kind Picture = LandDome::Kind::Towers;
		/** The picture the other way round, so that one picture makes two skies. */
		bool bTurned = false;
		/** The light on the clouds; the haze between, a power of the clear air (0.4 on land); how deep their shaded sides
		 * fall away, a power of the sun's share (1.5 on land: at sea they are to look heavier). */
		LandDome::Ink Inks{};
		double Haze = 0.4, Depth = 1.7;
		/** What is left of a clear day's light, as shares of it: the sun's lamp, the sky's lamp, and the sky over the horizon,
		 * which the haze takes and the sea mirrors. */
		double Sun = 1.0, Above = 1.0, Horizon = 1.0;
		/** What the real water (row "realsea") mirrors higher up in this sky: shares of the light over the horizon, by colour, and
		 * how fast it comes down to them (radians up). Sums over the four pictures give these, but for the deck's, whose lid is
		 * painted darker than the light the sky's lamp has under it: the water goes by the lamp, as the ships on it do. */
		double Over[3] = { 0.33, 0.35, 0.37 }, Falls = 0.33;
		/** The same for what is painted by no lamp, of the sun's and the sky's together: foam, columns of water, smoke. */
		double Unlit = 1.0;
		/** How much of the sky the clouds cover whose shade drifts over the sea (AirSky's cumulus), 0 to 1; 0, no shade: a
		 * closed deck's is even, and is in Sun. */
		double ShadeCover = 0.0;
		/** Why this one, for the log. */
		std::string Why;
	};

	/** A picture under a sun so many degrees up, with the light that is left under it. */
	Day Under(LandDome::Kind Picture, bool bTurned, double SunUp);

	/** The sky for a battle whose day is not told: by chance. Latitude and SunUp (the scene's sun over the horizon) in
	 * degrees, Wind in metres a second. */
	Day ByChance(uint64_t Seed, double Latitude, double SunUp, double Wind);
	/** The sky for a day that is told: whether a deck closes it, and its cover, 0 to 1. */
	Day Told(uint64_t Seed, bool bDeck, double Cover, double SunUp);

	/** How often a battle whose day is not told has a closed deck over it, 0 to 1. */
	double DeckChance(double Latitude, double Wind);

	/** A still's pixel (0 to 1, sRGB, through the battle's film curve) with its light at Share of what it was: what the
	 * horizon shows once the day is dimmed. */
	double Dimmed(double Pixel, double Share);
}
