#pragma once

// Where a warship's fighting searchlights stand on her (SEA-NIGHT.md): until 26 December 2026 a night battle's beam came
// from a place by her class alone, amidships and 12 to 28 m up, which on most ships is empty air between her funnels.
// Tools/ship_openings/find_lamps.py reads these off the models (the glass of the lamp that stands highest) and holds this
// table to them (--check). Plain C++.

#include <string>

namespace ShipLamps
{
	/** Metres: ahead of amidships, out to either side of her middle line (0: one lamp there turns to both), over her waterline. */
	struct Place
	{
		const char* Ship;
		double Fore, Out, Up;
	};

	inline constexpr Place Places[] = {
		{ "Arizona", 13.1, 3.4, 27.7 },
		{ "Battleship", 0.9, 5.7, 16.4 },
		{ "Battleship_FRA", 21.6, 3.3, 31.9 },
		{ "Battleship_GER", 27.8, 5.0, 25.9 },
		{ "Battleship_ITA", 22.8, 3.1, 27.3 },
		{ "Battleship_SOV", 33.7, 2.9, 21.8 },
		{ "Battleship_UK", -9.6, 6.5, 17.1 },
		{ "Cruiser", 17.0, 4.3, 15.8 }, // (her model has none: on the wing platforms abaft her bridge)
		{ "Cruiser_FRA", 27.0, 3.1, 26.8 },
		{ "Cruiser_GER", 26.6, 4.4, 22.0 },
		{ "Cruiser_ITA", 25.6, 3.0, 23.4 },
		{ "Cruiser_JAP", 3.7, 1.1, 18.0 },
		{ "Cruiser_SOV", 26.1, 3.6, 20.5 },
		{ "Cruiser_UK", -2.0, 4.5, 17.3 },
		{ "Cruiser_USA", 20.3, 2.6, 21.1 },
		{ "Destroyer", -20.1, 0.0, 8.6 },
		{ "Destroyer_FRA", 21.3, 0.0, 17.6 },
		{ "Destroyer_GER", 21.1, 0.0, 15.8 },
		{ "Destroyer_ITA", 18.8, 0.0, 16.4 },
		{ "Destroyer_JAP", -12.6, 0.0, 9.6 },
		{ "Destroyer_SOV", 18.8, 0.0, 16.2 },
		{ "Destroyer_UK", -20.1, 0.0, 8.6 },
		{ "Destroyer_USA", -8.2, 0.0, 10.9 },
		{ "Iowa", 3.7, 5.1, 30.8 },
		{ "Yamato", -5.9, 5.3, 27.3 },
	};

	/** Hers by her finer model's name; null for a model that carries none. */
	inline const Place* Of(const std::string& Ship)
	{
		for (const Place& One : Places)
		{
			if (Ship == One.Ship)
			{
				return &One;
			}
		}
		return nullptr;
	}
}
