#pragma once

#include "Battle/FleetWake.h"

#include <cstdint>
#include <vector>

/**
 * THE SHIPS' FOAM ON THE STAGE'S OWN SEA (the row "seafoam", 24 December 2026; the owner: "lets make the water more real"),
 * in plain C++20 with no engine (Tools/fleet_sea tests and draws it).
 *
 * The Mac's pictures of 24 December, taken low and close, showed what the first wakes were: flat strips of one white with
 * ruled edges, folding over themselves where a ship had turned, and bow waves like panes of glass. Here each ship lays one
 * sheet, a net of points that goes with her: from her stem along both her sides and back over the way she has come. A
 * point says how much fresh foam lies there, how much old, and how much of a wave's own water shows; the ink
 * (Battle/SeaFoamInk.inl, M_SeaFoam) tears the foam into bubbles and threads by the place on the sea, so that it lies still
 * on the water while she goes on. How high her bow wave stands and where its crest runs is FleetWake's, the real water's,
 * so both seas show the same ship.
 *
 * The Mac's pictures of the night of 24 to 25 December showed that bow wave as one solid white strip, cut off square ahead of
 * her bow, with her dark side under it. It began under the tip of her deck, but her stem meets the water 2 to 11 metres further
 * aft (FleetWake::StemAft; ASeaBattle asks each ship's model); its foam was whole for a quarter of her length; and its outer
 * side was bare. Now it starts on her stem, is torn from there on, and foam runs down its outer side over the wave's own water.
 * Tools/fleet_sea/scene_test.cpp's BowWaves holds all three.
 *
 * Nothing is remembered between two pictures but the ships' own paths (FleetWake::Scene). Places are the board's: metres,
 * X east, Y north. Numbers marked [EST] were chosen by eye on the cloud's pictures against photographs' look.
 */
namespace SeaFoam
{
	struct Point
	{
		double X = 0.0, Y = 0.0;
		float Z = 0.0f;
		float Fresh = 0.0f, Old = 0.0f, Water = 0.0f; // 0 to 1: new thick foam, old thin foam, the wave's own water
		float Sky = 0.0f, Lit = 1.0f;                 // the share of the sky's light that water gives back to the eye; the sun on the foam (1: as on a level sea)
	};
	/** What the sheet is laid for: the eye and the way it looks (a unit vector), half its lens's width (radians; pi, as made: all
	 * round), the way to the sun (a unit vector) and how long a wake lasts. */
	struct Look
	{
		double EyeX = 0.0, EyeY = 0.0, EyeZ = 20.0;
		double WayX = 1.0, WayY = 0.0, WayZ = 0.0, HalfWide = 3.14159265358979323846;
		double SunX = 0.5, SunY = 0.5, SunZ = 0.7;
		double Life = 75.0;
	};
	struct Sheet
	{
		std::vector<Point> Points;
		std::vector<int32_t> Index; // three to a triangle, those further from the eye first, ship by ship
		void Clear()
		{
			Points.clear();
			Index.clear();
		}
	};
	/** How far behind her stern her foam is laid at the most (metres). */
	double RunOf(double Long);
	/** Lays the ships' foam and the torpedoes' tracks of a scene; its patches are not looked at. A ship is laid the finer the larger
	 * she stands in the picture, and coarsely, not left out, where the eye does not look: the eye it is told is the last picture's,
	 * and the first after a cut must not find her without a wake. Seen from above every triangle turns the same way. */
	void Lay(const FleetWake::Scene& Of, const Look& By, Sheet& Out);
}
