#pragma once

// What an attack would cost, in words by his pointer (release 2, the land rule row `odds`): with units in hand and the
// pointer on an enemy he has met, the rules are asked what sending them there would be like (TC.landOutlook,
// src/battle/land/outlook.ts), and the pointer says it: ATTACK: COSTLY, and why. Plain C++, no engine: the scene asks and
// hands the answers over (LandBattleCommand.cpp, LandBattleLive.cpp), SLandBattleScreen draws it, on the enemy's own card
// where that is up, Tools/land_live/odds.sh holds it.

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace LandOdds
{
	/** Whether an attack is worth it, the best first. */
	enum class Word { Good, Even, Costly, Dear };

	/** The rules' answer for one hand and one enemy. */
	struct Read
	{
		Word Says = Word::Even;
		/** What he would lose for each one the enemy loses, about. */
		double Price = 1.0;
		/** The enemy's other units that could fire on his there. */
		int Near = 0;
		/** Those of them that stand between his nearest unit and the one he points at. */
		int Ahead = 0;
	};

	/** The rules' note, "costly 1.8 3 1", read; false where it says nothing ("") or is not one. */
	bool Parse(const std::string& Note, Read& Out);
	/** IN YOUR FAVOR, ABOUT EVEN, COSTLY, A BAD TRADE. */
	const char* Head(const Read& R);
	/** One sentence: what he would lose against what the enemy would. */
	std::string Trade(const Read& R);
	/** Who else he has to reckon with: who stands in the way, and who could fire on him there. */
	std::string Others(const Read& R);

	/** A box on his screen, in the screen's own units. */
	struct Box
	{
		double Left = 0.0, Top = 0.0, Right = 0.0, Bottom = 0.0;
	};
	/**
	 * Where a plate of W by H stands by his pointer at X, Y: under it to the right where that is inside Room and clear of all
	 * of Taken (the reports' lines), else the nearest place that is, never under the pointer; inside Room and over what is
	 * taken where no place is free.
	 */
	Box Place(double X, double Y, double W, double H, const Box& Room, const std::vector<Box>& Taken);

	/** The question last asked and its answer. */
	class Desk
	{
	public:
		/** He points at Foe with Hand in hand: true (and the call's arguments, "[[1,2],7]") where the rules are to be asked
		 * now: a new pointing at once, the same one again after Again seconds. Foe -1 or an empty hand: he points at nobody. */
		bool Ask(const std::vector<int>& Hand, int Foe, double Real, std::string& OutArguments);
		/** The rules' answer to the arguments asked (an older question's is let go). */
		void Take(const std::string& Arguments, const std::string& Note);
		/** What is known of whom he points at now: none before the answer, and where the rules say nothing. */
		const Read* Now() const { return bRead ? &Last : nullptr; }

		/** Real seconds after which the same question is asked again: the units move. */
		static constexpr double Again = 1.0;

	private:
		std::string Asked;
		double AskedAt = -1.0e9;
		bool bRead = false;
		Read Last;
	};

	/**
	 * The attacks he sent in and what his pointer had said of each, for the card of a battle that went badly (release 2, the
	 * land rule row `nexttime`; LandHudWords::DayOf has the words). The same units sent at the same enemy again are one
	 * attack, and what was said of the first time stands.
	 */
	class Ledger
	{
	public:
		/** He sends Hand at Foe at a battle time; Said is what stood by his pointer then, null where nothing did (the answer
		 * still out, or more units than the rules speak of). */
		void Took(const std::vector<int>& Hand, int Foe, const Read* Said, double Battle = 0.0);
		/** The rules' word on that pair: it fills in an attack sent before the answer was there, and changes no other. */
		void Heard(const std::vector<int>& Hand, int Foe, const Read& Said);
		/** Whether one of Hand met Foe after a battle time (LandHudWords::Met). An order he changed a second later, or that was
		 * still on the march when the day ended, is no attack that went in; none given, every order counts. */
		using Went = std::function<bool(const std::vector<int>& Hand, int Foe, double Since)>;
		/** How many attacks he sent in, and how many of them where the pointer said COSTLY or A BAD TRADE. */
		int Sent(const Went& Met = nullptr) const;
		int Bad(const Went& Met = nullptr) const;

	private:
		using Pair = std::pair<std::vector<int>, int>;
		struct Attack
		{
			bool bTold = false;
			Word Said = Word::Even;
			double At = 0.0;
		};
		static Pair PairOf(std::vector<int> Hand, int Foe);
		std::map<Pair, Attack> Attacks;
	};
}
