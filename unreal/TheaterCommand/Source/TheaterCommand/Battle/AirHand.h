#pragma once
// All of his fighters with one key (release 2, the row flyAllFighters; Brian, 24 December 2026 12:37Z: "making sure the
// gameplay during the battles is easy and fun"). A big raid comes up as eleven squadrons and more, and the number keys
// reach nine of them, one at a time: an order for his whole escort took ten clicks with Shift held, in the middle of the
// fight. The key 0 takes every fighter squadron that can still take an order; pressed again, only those not in a fight,
// the ones he can send to help. Like a conductor's gesture to all the strings at once, then to those not playing.
//
// It picks up and orders nothing. No engine code: Tools/air_screen/all_fighters.sh builds and tries it anywhere.

#include "Battle/AirShow.h"

#include <map>
#include <string>
#include <vector>

namespace AirHand
{
	/** His fighter squadrons that would take an order now: flying, not broken, not on their way home, not down on the
	 * column. Side is his (0 the raider, 1 the defender). bFree: only those not in a fight. */
	std::vector<int> Fighters(const std::map<int, AirShow::Group>& Groups, int Side, bool bFree);

	/** What the key takes with this in his hand: all of them, or, with all of them in hand already, those not in a fight
	 * where that is some of them. */
	std::vector<int> Next(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Hand);

	/** The note that goes with what it took (empty where there is nothing to add to the hand's own plate). */
	std::string Says(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Took);

	/** Out of ammunition and on its way home to rearm: no order turns it back (src/battle/air/sim.ts, armed). */
	bool Spent(const AirShow::Group& G);

	/** With nothing but such squadrons in his hand, what the screen says in place of orders that would not be taken; bZero:
	 * the key 0 is there to press. Empty with any other in it. */
	std::string SpentSays(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Hand, bool bZero);
}
