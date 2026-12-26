#pragma once

#include "Battle/HullSea.h"

#include <cstdint>
#include <vector>

namespace ShipDecks
{
	struct Grid;
}

/**
 * THE WATER ON A SHIP'S PLATING (the row "hullsea"): what a wave throws up her side and what runs off her again, as a thin sheet
 * that lies on her own plates from under the water to as high as she is wet, in plain C++20 with no engine (Tools/fleet_sea draws
 * it with the same paint, Battle/HullWashInk.inl).
 *
 * Battle/HullSea says for places down each side where the water stands, how high it was thrown and how white it is; here that is
 * laid on the shape of her hull, read once off the model she is drawn with (ShipDecks): flare, rake and all, and no higher than
 * her deck's edge. The sheet is told in her own frame, so it heels and pitches with her.
 */
namespace HullWash
{
	inline constexpr int Columns = 65, Rows = 8, Levels = 32, Tails = 5; // (Tails: how many columns go close round her stern)
	inline constexpr double RanRound = 1000.0;
	inline constexpr float Lowest = -3.0f, Apart = 0.5f; // (the heights her shape is read at: metres over her still waterline)

	/** Where her plating stands, seen from her side: read once a ship. */
	struct Shape
	{
		float Fore[Levels] = {};            // how far ahead of her middle her stem is, height by height
		float Tip[Levels] = {};             // the same to a hand's breadth: Fore is read a metre about, so up to a metre ahead of a raked stem
		float Blunt[Levels] = {};           // how far out her stem stands there to each side
		float Out[2][Columns][Levels] = {}; // how far out from her middle line her side is: port, starboard
		float Edge[2][Columns] = {};        // how high her side goes (her deck's edge)
		float End[Levels] = {};             // how far aft of her middle her plating ends, height by height
		float Back[Tails] = {};             // the last columns, by the level sea: how far ahead of that end each stands (metres)
		float Round[2][Tails][Levels] = {}; // and how far out her stern is there: port, starboard
		float Girth[2][Tails] = {};         // metres along her side to each of them from the foremost of them
		double Aft = 0.0;                   // her stern at the water, aft of her middle
		bool bGood = false;
	};
	/** Of: her decks and sides (metres, bow toward -X, her right hand at -Y, up from her waterline). Stem: where her stem meets the
	 * water, ahead of her middle; Waterline: how long she is there. */
	void Take(const ShipDecks::Grid& Of, double Stem, double Waterline, Shape& Out);

	struct Point
	{
		float Ahead = 0.0f, Right = 0.0f, Up = 0.0f; // in her own frame, metres: ahead of her middle, to starboard, over her waterline
		float Aft = 0.0f;                            // metres aft along her from her stem
		float FlowV = 0.0f, HullV = 0.0f;            // up from the sea there, as the thrown water streams (Streams), and up her plating (metres)
		float White = 0.0f, Runs = 0.0f, Film = 0.0f; // thrown water; streaks running off; clear water over her paint (0 to 1)
		float Lit = 1.0f, Sky = 0.5f;                // how the sun and the sky fall on it
	};
	/** Rows to a column, columns from her bow, her port side first. The triangles are always the same ones. */
	struct Sheet
	{
		std::vector<Point> Points;
		/** The thrown water's own pattern lies in the sea, not on her: at a point it is read at Aft - Ran and FlowV; on her plating,
		 * for what runs down it, at Aft and HullV (metres). It comes round after RanRound metres without a seam (HullWashInk.inl). */
		float Ran = 0.0f;
		bool bAny = false; // (else there is nothing to see)
	};
	/** Sun: the way to it in her own frame (ahead, right, up), one long. */
	void Lay(const HullSea::Ship& Of, const Shape& On, const double (&Sun)[3], Sheet& Out);
	/** Three to a triangle, the outside turned the same way on both sides. */
	const std::vector<int32_t>& Order();
}
