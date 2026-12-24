#pragma once

// How a fire runs along a ship that burns from end to end (AIR-SCENE.md item 161): when it reaches each place along her, and
// how far it has come by a given moment. Plain C++: the effects kit lights her flames and her smoke by it (TheaterFx::Battle::
// ShipFire), and the scene sets off her petrol and her bombs where its edge is by then (AAirStage::Explosions), so the two agree.

#include <algorithm>
#include <cmath>

namespace ShipFireRun
{
	/** What the scene has to know of the recipe's row oil_fires.wall: the part of her that burns, shares of half her length
	 * from amidships, her bow plus ("line"), and the seconds until all of it does ("run_s").
	 * Tools/air_show/air_struck_test.cpp holds the two together. */
	inline constexpr double Stern = -0.92, Bow = 0.5, Seconds = 3.5;

	/** A share of half her length as one of half the burning deck, and back. */
	inline double OnDeck(double Share) { return (2.0 * Share - Stern - Bow) / (Bow - Stern); }
	inline double OnShip(double Deck) { return 0.5 * (Stern + Bow) + 0.5 * (Bow - Stern) * Deck; }

	/** It gathers way as it goes: the time a stretch takes goes by this power of its length. */
	inline constexpr double Gathers = 0.8;

	/** Seconds after it broke out at From until it is at Along (both shares of half the burning deck, one end -1 and the other
	 * 1), where the whole deck takes it Run seconds. */
	inline double Reaches(double Along, double From, double Run)
	{
		const double Far = 1.0 + std::fabs(From);
		return Run * std::pow(std::min(std::fabs(Along - From) / Far, 1.0), Gathers);
	}

	/** How far from From it has come After seconds, on the same scale: past the end of the deck it stops at the end. */
	inline double Come(double From, double Run, double After)
	{
		const double Far = 1.0 + std::fabs(From);
		return Run > 0.0 ? Far * std::pow(std::clamp(After / Run, 0.0, 1.0), 1.0 / Gathers) : Far;
	}

	/** Where the K-th thing on her goes up, After seconds after the fire broke out at Share: just behind its edge, toward one
	 * end and the other by turns, and once it has come to one end only toward the other. Shares of half her length. */
	inline double Edge(double Share, int K, double After)
	{
		const double From = std::clamp(OnDeck(Share), -0.95, 0.95), Gone = 0.92 * Come(From, Seconds, After), Way = K % 2 == 0 ? 1.0 : -1.0;
		const double There = std::fabs(From + Way * Gone) <= 0.95 ? From + Way * Gone : From - Way * Gone;
		return OnShip(std::clamp(There, -0.95, 0.95));
	}
}
