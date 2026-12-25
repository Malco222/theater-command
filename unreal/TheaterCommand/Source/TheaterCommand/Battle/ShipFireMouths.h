#pragma once

// Which of a ship's own openings a fire that has her from end to end comes out of (AIR-SCENE.md item 177; the owner, 25
// December 2026, of a struck carrier: "Shouldn't smoke be coming out of the windows? It's not just coming out a random side
// of the ship"). The fire on her deck is the effects kit's (TheaterFx::Battle::ShipFire, its row "wall"); what burns below
// it leaves by her hangar's ends and shutters, her doors, casemates and portholes, each from when the fire has run along her
// to it. Plain C++: AAirStage::BurnWhole lights them, Tools/ship_openings holds it to its word.

#include "Battle/ShipOpenings.h"
#include "Effects/ShipFireRun.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ShipFireMouths
{
	/** So many of them on a ship: her side full of smoke, and room for the other ships' in the kit. */
	inline constexpr int Most = 14;

	/**
	 * Her openings that smoke, the most telling first, After told in seconds from when the fire broke out. Half: half her
	 * length, metres; Shift: how far toward her bow the whole fire lies, a share of that; From: where it broke out, a share of
	 * Half from the fire's own middle, her bow plus (ShipFireRun); bAtOnce: all of her at once. A lift, a hatch or a hole in her
	 * deck is left out: the fire on the deck stands there already. None for a ship the table does not have.
	 */
	inline std::vector<ShipOpenings::Opening> Of(const ShipOpenings::Table& All, const std::string& Ship, double Half, double Shift, double From, bool bAtOnce, uint32_t Seed)
	{
		std::vector<ShipOpenings::Opening> Lit;
		for (ShipOpenings::Opening One : All.Along(Ship, -(ShipFireRun::Stern + Shift) * Half, -(ShipFireRun::Bow + Shift) * Half, Seed))
		{
			if (static_cast<int>(Lit.size()) >= Most)
			{
				break;
			}
			if (One.WayZ > 0.7)
			{
				continue;
			}
			// (below by a little later than on the deck over it)
			const double Lies = -One.X / Half - Shift;
			One.After = bAtOnce ? 0.0 : 0.8 + ShipFireRun::Reaches(ShipFireRun::OnDeck(Lies), ShipFireRun::OnDeck(From), ShipFireRun::Seconds);
			Lit.push_back(One);
		}
		return Lit;
	}
}
