#pragma once

#include <string>

/**
 * How each finer ship is plated (the row "shipplates"), for Battle/ShipPlateInk.inl (in the text of the material M_ShipSteel).
 * Plain C++, no engine: Tools/ship_plate holds it to every finer ship's own model.
 */
namespace ShipPlateCore
{
	struct Laid
	{
		const char* Name;
		/** How wholly she is welded: 0 riveted (Britain's yards, and anyone's of the twenties), 1 welded (Germany's after
		 * Versailles, America's of the war). Between them she has both, each fainter. */
		float Welded;
		/** How much taller her side stands at the bow than amidships: her strakes fan out with it. */
		float Bow;
		/** Her hull's strakes: how high, and what share of one lies under her waterline; the same of her upper works. */
		float HullHigh, HullLift, UpperHigh, UpperLift;
	};
	/** (all but Welded as Tools/ship_plate/fit.cpp prints them off her model: no lap through a row of her portholes) */
	inline constexpr Laid Table[] = {
		{ "Akagi", 0.0f, 0.00f, 2.15f, 0.60f, 1.70f, 0.18f },
		{ "Arizona", 0.0f, 0.36f, 1.89f, 0.78f, 1.72f, 0.64f },
		{ "Battleship", 0.0f, 0.26f, 2.03f, 0.58f, 1.82f, 0.40f },
		{ "Battleship_FRA", 0.3f, 0.49f, 2.13f, 0.62f, 1.94f, 0.70f },
		{ "Battleship_GER", 0.9f, 0.37f, 2.15f, 0.48f, 1.58f, 0.52f },
		{ "Battleship_ITA", 0.1f, 0.50f, 2.12f, 0.62f, 1.92f, 0.74f },
		{ "Battleship_SOV", 0.0f, 0.28f, 1.89f, 0.54f, 1.72f, 0.64f },
		{ "Battleship_UK", 0.0f, 0.13f, 2.10f, 0.34f, 1.72f, 0.94f },
		{ "Carrier", 0.1f, 0.00f, 2.15f, 0.78f, 1.70f, 0.48f },
		{ "Cruiser", 0.0f, 0.44f, 1.87f, 0.78f, 1.80f, 0.92f },
		{ "Cruiser_FRA", 0.3f, 0.23f, 1.90f, 0.48f, 1.92f, 0.78f },
		{ "Cruiser_GER", 0.9f, 0.48f, 2.00f, 0.76f, 1.74f, 0.56f },
		{ "Cruiser_ITA", 0.1f, 0.56f, 2.25f, 0.18f, 1.82f, 0.76f },
		{ "Cruiser_JAP", 0.3f, 0.60f, 2.23f, 0.16f, 1.94f, 0.86f },
		{ "Cruiser_SOV", 0.0f, 0.60f, 2.29f, 0.12f, 1.78f, 0.80f },
		{ "Cruiser_UK", 0.0f, 0.17f, 1.92f, 0.00f, 1.94f, 0.74f },
		{ "Cruiser_USA", 0.6f, 0.41f, 2.23f, 0.10f, 1.76f, 0.50f },
		{ "Destroyer", 0.0f, 0.60f, 1.55f, 0.76f, 1.84f, 0.92f },
		{ "Destroyer_FRA", 0.1f, 0.22f, 1.65f, 0.74f, 1.90f, 0.50f },
		{ "Destroyer_GER", 0.8f, 0.60f, 1.61f, 0.70f, 1.84f, 0.44f },
		{ "Destroyer_ITA", 0.1f, 0.60f, 1.52f, 0.74f, 1.78f, 0.50f },
		{ "Destroyer_JAP", 0.3f, 0.60f, 1.59f, 0.00f, 1.86f, 0.98f },
		{ "Destroyer_SOV", 0.0f, 0.60f, 1.55f, 0.00f, 1.94f, 0.20f },
		{ "Destroyer_UK", 0.0f, 0.60f, 1.55f, 0.76f, 1.84f, 0.92f },
		{ "Destroyer_USA", 0.5f, 0.58f, 1.70f, 0.56f, 1.62f, 0.70f },
		{ "Essex", 0.8f, 0.00f, 2.39f, 0.70f, 1.86f, 0.32f },
		{ "Freighter", 0.0f, 0.56f, 1.67f, 0.46f, 1.88f, 0.72f },
		{ "Hiryu", 0.4f, 0.00f, 2.04f, 0.60f, 1.94f, 0.40f },
		{ "Iowa", 0.9f, 0.00f, 2.41f, 0.00f, 1.76f, 0.78f },
		{ "Kaga", 0.0f, 0.00f, 2.23f, 0.14f, 1.94f, 0.78f },
		{ "Shokaku", 0.3f, 0.00f, 2.47f, 0.26f, 1.60f, 0.32f },
		{ "Soryu", 0.4f, 0.00f, 2.22f, 0.74f, 1.88f, 0.50f },
		{ "Submarine", 0.3f, 0.60f, 1.46f, 0.00f, 1.62f, 0.04f },
		{ "Submarine_FRA", 0.2f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_GER", 1.0f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_ITA", 0.3f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_JAP", 0.5f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_SOV", 0.3f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_UK", 0.0f, 0.60f, 1.46f, 0.00f, 1.62f, 0.00f },
		{ "Submarine_USA", 1.0f, 0.60f, 1.48f, 0.00f, 1.62f, 0.00f },
		{ "Tanker", 0.8f, 0.60f, 2.08f, 0.58f, 1.60f, 0.52f },
		{ "Troopship", 0.0f, 0.29f, 2.14f, 0.80f, 1.44f, 0.02f },
		{ "Yamato", 0.1f, 0.00f, 2.15f, 0.10f, 1.64f, 0.66f },
		{ "Yorktown", 0.4f, 0.00f, 2.15f, 0.82f, 1.66f, 0.32f },
	};
	/** Hers, by her model's file name; for one that is not in the table, a riveted ship's of middling size. */
	inline const Laid& Of(const std::string& Name)
	{
		static constexpr Laid Else = { "", 0.0f, 0.3f, 1.8f, 0.17f, 1.62f, 0.17f };
		for (const Laid& Each : Table)
		{
			if (Name == Each.Name)
			{
				return Each;
			}
		}
		return Else;
	}

	/** The material's two numbers of four for her, "Plates" and "Strakes". Much: how much of it is laid, 0 to 1. */
	struct Four
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f;
	};
	inline Four PlatesOf(const Laid& Hers, float Much, double Long) { return { Much, Hers.Welded, static_cast<float>(0.5 * Long), Hers.Bow }; }
	inline Four StrakesOf(const Laid& Hers) { return { Hers.HullHigh, Hers.HullLift, Hers.UpperHigh, Hers.UpperLift }; }
}
