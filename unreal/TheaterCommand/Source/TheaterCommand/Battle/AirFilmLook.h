#pragma once

/**
 * The air battle's film lens (the row flyFilmLook, "The dark film look in the air"; AIR-SCENE.md item 144). Plain numbers,
 * no engine in it.
 *
 * The battles' grade (BattleLook::Grade) leaves the light as it comes. The Mac's pictures of 24 December 2026: half of a
 * raid's picture over Bremen lies above 204 to 221 of 255, a silver Mustang's side at 226 to 240 of 255 is white paint.
 * This lens takes a stop off the light and opens the dark end again by as much, so only what is bright comes down: a pale
 * sky of 221 to 164, a cloud's lit top of 245 to 217 with more between the two than before, a fighter's bare metal to
 * metal; the city under its cloud deck, a hull's shaded side and smoke, at 24, to 18. The scenes at sea and over the
 * islands are darker already and get about half of it. By night the lens is the battles' own.
 *
 * Tools/air_film/film_lens.py develops a picture the Mac took with any numbers of this kind, and holds these to the above.
 */
namespace AirFilmLook
{
	struct Lens
	{
		/** Stops on the exposure. */
		double Stops;
		/** Contrast about mid grey, everywhere. */
		double Contrast;
		/** Light given back to the darks, and the light (of 1, before the film's curve) up to which a tone counts as dark. */
		double DarkGain, DarkMost;
		/** Colour kept in the darks, the middle tones and the brights. */
		double Darks, Middles, Brights;
		/** The gain on red and blue. */
		double Red, Blue;
	};

	/** Over a painted country (its own grade is neutral: red 1, blue 1). */
	inline constexpr Lens Land = { -1.05, 1.30, 1.75, 0.28, 0.55, 0.68, 0.85, 0.98, 0.985 };
	/** At sea and over a stage (the battles' own grade there is warm: red 1.08, blue 0.87). */
	inline constexpr Lens Sea = { -0.60, 1.36, 1.40, 0.28, 0.55, 0.70, 0.85, 1.05, 0.91 };

	/** The lens of a battle, or none: by night the battles' own grade stays. */
	inline constexpr const Lens* Of(bool bNight, bool bOverLand)
	{
		return bNight ? nullptr : bOverLand ? &Land : &Sea;
	}
}
