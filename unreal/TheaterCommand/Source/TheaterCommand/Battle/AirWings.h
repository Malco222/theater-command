#pragma once
// One card for a whole air formation in a big raid (release 2, the row flyWingCards; Brian, 26 December 2026 00:26Z: "make
// it fun and easy to play and UI, make it smoother, faster, and cleaner to play"). The rules fly a fighter division as its
// three to eight squadrons, each a card, a name in the sky and a number of its own. A raid of ten formations on Berlin
// stood as 61 cards on two pages, 52 of them out of the number keys' reach, and an order for one division took eight
// clicks. Like a conductor's score: the violins have one line, however many sit there.
//
// Where his squadrons are more than the number keys reach, those of one formation share a card, its number and its name
// in the sky; a click or the number takes them all in hand, and an order goes to them all. One squadron alone is still
// taken by its own mark on the map of the sky, or by its name in the sky where it flies apart. In a smaller battle every
// squadron keeps its card, as it was.
//
// It picks and orders nothing. No engine code: Tools/air_screen/wings.sh builds and tries it anywhere.

#include <string>
#include <vector>

namespace AirWings
{
	/** The number keys, 1 to 9. */
	constexpr int Keys = 9;

	/** One of his squadrons, in the order of the cards. */
	struct Squadron
	{
		int Id = 0;
		std::string Name;
		bool bFighter = true;
		bool bGone = false;
		int Aircraft = 0;
		/** What it is doing, as its card says it; bWarn: a word he should act on. */
		std::string Doing;
		bool bWarn = false;
	};

	/** One card: a formation's squadrons, or one squadron by itself. */
	struct Wing
	{
		std::string Name;
		bool bFighter = true;
		/** Its squadrons, as places in the list it was made from, in that order. */
		std::vector<int> Of;
		bool Whole() const { return Of.size() > 1; }
	};

	/** The formation a squadron is a part of, from its name as the rules make it (src/battle/air/squadrons.ts, partName):
	 * "5th Guards Fighter Aviation Division, 2nd Regiment", "II. Gruppe, 1. Jagddivision", "II./JG 1", "1st Sentai (2 of 3)",
	 * "56th Fighter Group A". Empty: a formation of its own. */
	std::string FormationOf(const std::string& Name);

	/** His cards. bShare: the row is on; it still takes more squadrons than Keys, and two of a formation, for any to share.
	 * Those gone count, so that a card never changes its number as a battle goes on. */
	std::vector<Wing> Cards(const std::vector<Squadron>& His, bool bShare);

	/** The cards of a carrier fleet's aircraft where they all come from one fleet: what each flies, without saying three times
	 * whose they are ("Carrier fighters", "Torpedo planes", "Dive bombers"). Side by side stood "PACIFIC CARRIER FLEET",
	 * "TORPEDO PLANES" and "PACIFIC CARRIER FLEET DIVE BMRS.", each as short as its own card needed it. With two fleets of
	 * his in the air every name stays whole. Cards() calls it. */
	void OneFleet(std::vector<Wing>& Of);

	/** The squadrons of a card still in the battle, by id. */
	std::vector<int> Flying(const std::vector<Squadron>& His, const Wing& Card);
	int Aircraft(const std::vector<Squadron>& His, const Wing& Card);

	/** What a card's squadrons are doing: the word of the one, or of the most ("FIGHTING"), with how many where they differ
	 * ("5 OF 8 FIGHTING"). A word he should act on goes first once a third of them say it. Empty: none flies. */
	struct Doing
	{
		std::string Word;
		int Say = 0, All = 0;
		bool bWarn = false;
	};
	Doing DoingOf(const std::vector<Squadron>& His, const Wing& Card);
}
