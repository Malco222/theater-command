#pragma once

#include <algorithm>
#include <cmath>
#include <string>

/**
 * The sea's light on the finer ships and the wet along their waterlines (the row "shipsealight"), for Battle/ShipSeaInk.inl (in
 * the text of the material M_ShipSteel): how much of the sun a moving sea throws back up at a ship, and how high each ship's
 * deck stands, over whose edge that light has to clear to reach what stands inboard. Plain C++, no engine: Tools/ship_plate
 * holds it to every finer ship's own model.
 */
namespace ShipSeaCore
{
	struct Side
	{
		const char* Name;
		/** How high her side stands amidships, metres over her waterline (Tools/ship_plate/fit.cpp prints it off her model). */
		float Deck;
	};
	inline constexpr Side Table[] = {
		{ "Akagi", 19.9f },
		{ "Arizona", 7.1f },
		{ "Battleship", 6.8f },
		{ "Battleship_FRA", 6.8f },
		{ "Battleship_GER", 7.2f },
		{ "Battleship_ITA", 6.8f },
		{ "Battleship_SOV", 6.7f },
		{ "Battleship_UK", 7.4f },
		{ "Carrier", 16.6f },
		{ "Cruiser", 6.2f },
		{ "Cruiser_FRA", 6.8f },
		{ "Cruiser_GER", 6.4f },
		{ "Cruiser_ITA", 6.5f },
		{ "Cruiser_JAP", 5.8f },
		{ "Cruiser_SOV", 6.2f },
		{ "Cruiser_UK", 8.2f },
		{ "Cruiser_USA", 6.6f },
		{ "Destroyer", 3.4f },
		{ "Destroyer_FRA", 6.2f },
		{ "Destroyer_GER", 3.6f },
		{ "Destroyer_ITA", 3.4f },
		{ "Destroyer_JAP", 3.3f },
		{ "Destroyer_SOV", 3.3f },
		{ "Destroyer_UK", 3.4f },
		{ "Destroyer_USA", 4.0f },
		{ "Essex", 16.8f },
		{ "Freighter", 4.6f },
		{ "Hiryu", 12.2f },
		{ "Iowa", 6.3f },
		{ "Kaga", 20.1f },
		{ "Shokaku", 14.4f },
		{ "Soryu", 12.3f },
		{ "Submarine", 0.6f },
		{ "Submarine_FRA", 0.6f },
		{ "Submarine_GER", 0.6f },
		{ "Submarine_ITA", 0.6f },
		{ "Submarine_JAP", 0.6f },
		{ "Submarine_SOV", 0.5f },
		{ "Submarine_UK", 0.8f },
		{ "Submarine_USA", 1.1f },
		{ "Tanker", 3.6f },
		{ "Troopship", 9.4f },
		{ "Yamato", 8.0f },
		{ "Yorktown", 7.0f },
	};
	/** Hers, by her model's file name; for one that is not in the table, a middling ship's. */
	inline float DeckOf(const std::string& Name)
	{
		for (const Side& Each : Table)
		{
			if (Name == Each.Name)
			{
				return Each.Deck;
			}
		}
		return 6.0f;
	}

	/**
	 * The share of the sun's light that the sea throws on, the sun standing Up (the sine of its height): what a flat face of
	 * water mirrors by Schlick's sum, taken over the slopes a fresh breeze gives it (a sixth to either side). A high sun goes
	 * into the water; a low one skips off it.
	 */
	inline double ThrownShare(double Up)
	{
		double Sum = 0.0, Shares = 0.0;
		for (const double Slope : { -0.32, -0.16, 0.0, 0.16, 0.32 })
		{
			const double On = std::sin(std::asin(std::clamp(Up, 0.0, 1.0)) + Slope), Share = std::exp(-0.5 * (Slope / 0.17) * (Slope / 0.17));
			if (On > 0.02)
			{
				Sum += Share * (0.02 + 0.98 * std::pow(1.0 - std::min(On, 1.0), 5.0));
				Shares += Share;
			}
		}
		return Shares > 0.0 ? std::min(Sum / Shares, 0.30) : 0.0;
	}
	/** How much of that is laid on her: more than the sum gives, since a film's light man would lift it too, but never so much
	 * that a low sun off the water washes out the paint it falls on. */
	inline constexpr double Strength = 1.6, Fullest = 0.28;
	/** What the open sea gives back by itself, as a share of the light that falls on it: blue-green and dim. */
	inline constexpr double GlowShare[3] = { 0.020, 0.050, 0.062 };

	/** What the air leaves of the sun by the time it is down at the water, by colour, the sun standing Up: the battles' lamp is
	 * told as it shines over the air, and the engine takes the air off what it lights by itself (Battle/AIR-SCENE.md's figures). */
	inline double AirLeaves(int Colour, double Up)
	{
		constexpr double Takes[3] = { 0.050, 0.135, 0.255 };
		const double High = std::clamp(Up, 0.0, 1.0), Degrees = std::asin(High) * 57.2957795;
		return std::exp(-Takes[Colour] / (High + 0.50572 * std::pow(Degrees + 6.07995, -1.6364)));
	}

	/** One of the material's vectors of four numbers. */
	struct Four
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f;
	};
	/** "SeaLight": the light a white side square to it sends on where the web has its mean, for a sun of Key (its light by colour,
	 * lux) standing Up; and her deck's height. */
	inline Four LightOf(const double (&Key)[3], double Up, const std::string& Name)
	{
		const double Share = Up > 0.0 ? std::min(Strength * ThrownShare(Up), Fullest) / 3.14159265 : 0.0; // (none from a sun that is down)
		return { static_cast<float>(Key[0] * Share), static_cast<float>(Key[1] * Share), static_cast<float>(Key[2] * Share), DeckOf(Name) };
	}
	/** "SeaGlow": the light a white face turned down at the open sea sends on; and half her beam. */
	inline Four GlowOf(const double (&Key)[3], double Up, double Beam)
	{
		const double Falls = std::clamp(Up, 0.0, 1.0) / 3.14159265;
		return { static_cast<float>(Key[0] * Falls * GlowShare[0]), static_cast<float>(Key[1] * Falls * GlowShare[1]), static_cast<float>(Key[2] * Falls * GlowShare[2]), static_cast<float>(0.5 * Beam) };
	}
}
