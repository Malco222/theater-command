#pragma once
// The small map of the sky in an air battle he commands, drawn closer as the fight closes up (release 2, the row
// flySkyZoom; Brian, 24 December 2026 12:37Z: "making sure the gameplay during the battles is easy and fun"). At its one
// scale the whole way in stood on it from first to last: over the target every squadron lay on one spot, their marks were
// pushed apart to where nobody was, and a right click on it sent a squadron no nearer than a mile. No engine code:
// Tools/air_screen/sky_map.sh builds and tries it anywhere.

#include <vector>

namespace AirSkyMap
{
	/** A place on the board, in its metres: X across the raid's way, Y along it. */
	struct Spot
	{
		double X = 0.0, Y = 0.0;
	};

	/** A formation in the sky, and whose it is. */
	struct Formation
	{
		Spot At;
		bool bMine = false;
	};

	/** The map's box on the screen (the screen's own units) and the part of the board in it: the raid flies from the map's
	 * left to its right, so the board's Y runs along the map and its X down it. */
	struct Frame
	{
		double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
		/** Units a metre, the board's Y at the map's left edge and its X half way down. */
		double Scale = 0.0, Left = 0.0, Middle = 0.0;

		bool Holds(double AtX, double AtY) const { return W > 0.0 && AtX >= X && AtX <= X + W && AtY >= Y && AtY <= Y + H; }
		/** Where a place of the board stands on the screen, and the place of the board at a point of the map. */
		Spot ToMap(const Spot& Place) const { return { X + (Place.Y - Left) * Scale, Y + H * 0.5 + (Place.X - Middle) * Scale }; }
		Spot ToBoard(double AtX, double AtY) const { return { Middle + (AtY - Y - H * 0.5) / Scale, Left + (AtX - X) / Scale }; }
	};

	/** The most the map is drawn closer than the whole board. */
	constexpr double Closest = 4.0;

	/** The whole way in, as the map has always stood: Long is the board's length, the target half way down. */
	Frame Whole(double X, double Y, double W, double H, double Long, double TargetX);

	/** Two formations of different sides this near each other are a fight, and one that was stays one a little longer, so
	 * that the map does not go to and fro (metres). */
	constexpr double FightNear = 14000.0, FightStill = 18000.0;

	/** What the map was last fitted to, kept from one frame to the next: a fight, and whether the target stands on it. */
	struct Aim
	{
		bool bFight = false, bTarget = true;
	};

	/**
	 * The closest look at what matters now, with room for the marks: where the two sides fight, those formations, and the
	 * target too where that costs little; else every formation in the sky and the target with its circle. The whole board at
	 * the farthest, never past its ends. All is Whole's.
	 */
	Frame Fit(const Frame& All, const std::vector<Formation>& Sky, const Spot& Target, double TargetR, Aim& Now);

	/** Dt real seconds on the way from Now to Want, evenly to the eye; there at once where Now is no map yet. */
	Frame Ease(const Frame& Now, const Frame& Want, double Dt);

	/** True where the two would be drawn alike: no more than half a unit apart anywhere on the map. */
	bool Alike(const Frame& A, const Frame& B);
}
