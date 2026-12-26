#pragma once

#include "Battle/LandFeed.h"
#include "Battle/LandMoments.h"

#include <string>
#include <vector>

/**
 * How each of the player's fights is going (release 2, the land rule row `fares`; Brian, 24 December 2026 12:37Z: "making
 * sure the gameplay during the battles is easy and fun yet realistic like I'm watching a World War II movie"), plain C++:
 * SLandBattleScreen writes what it says on the unit's card, its name plate and the small map. Tools/land_live/fares.sh is
 * its cloud test.
 *
 * Why: on the MacBook Air's own pictures of 24 December every unit in a fight said FIGHTING, the one about to throw the
 * enemy out as well as the one about to run, and the first word of trouble (SHAKEN) came 32 battle seconds before a unit
 * ran (the middle one). In 120 battles fought in the cloud on 25 December, who of two units in a fight would run first
 * could be told from what the last twelve seconds had cost each of them in 98 pairs of 100; over the 60 battles of
 * Tools/land_live/fares.sh a unit that ran had had LOSING on its card for 56 battle seconds, nearly two minutes at x1.
 *
 * What it is not: a lever. Battles in which the unit so marked was helped (a neighbor sent in, the guns turned on its
 * enemy, the unit pulled back) were won no more often than those left alone. It tells him how his day is going.
 *
 * Like two men arm wrestling: long before a hand touches the table you can see whose arm is giving way.
 *
 * It reads only what the views carry of units he has met. It gives no order and changes nothing: the same battle is fought,
 * second for second, with it or without it.
 */
namespace LandFares
{
	enum class Word
	{
		/** Nothing to choose between them, or too early to say. */
		Even,
		Winning,
		Losing
	};

	/** One of his units in a fight. */
	struct Fare
	{
		int Unit = -1;
		Word Says = Word::Even;
		/** The enemy it fights; how many enemies fight it, that one counted; how many other units of his fight that one. */
		int Foe = -1, On = 0, With = 0;
		/** Since when the word has stood (battle seconds). */
		double Since = 0.0;
	};

	/** A fight of his that began to go badly. */
	struct Turn
	{
		double T = 0.0;
		int Unit = -1;
	};

	/**
	 * How far a fight stands from even: how long his unit would hold out as things go against how long the enemy would, as a
	 * logarithm (0 even, above it his unit holds out longer). Heart and Foe the two units' heart now, Lost and FoeLost what
	 * the last Span seconds took of it.
	 */
	double Lead(double Heart, double Lost, double Foe, double FoeLost);

	class Book
	{
	public:
		/** What is told from: the last so many battle seconds, and the least of them it takes to say anything. */
		static constexpr double Span = 12.0, Least = 4.0;
		/** The lead at which a fight is won or lost, and how far back it must come to be even again (no word flickers). */
		static constexpr double Won = 1.5, Lost = -1.0, Back = 0.5;
		/** A word once said stands so long, with its enemy, unless one of the two runs or is lost from sight: a unit that fires
		 * now at one enemy and now at another had a word thrown away with each (a third of 2,167 words stood under 4 seconds,
		 * LOSING ten times in thirty; the land testers, 26 December 2026). Twelve real seconds at x1. */
		static constexpr double Holds = 6.0;

		/** Reads what is new in the recording (every frame; nothing where nothing is new). A battle whose men were placed
		 * again is read afresh. */
		void Read(const LandFeed::Recording& Rec);

		/** How his unit's fight goes at a battle time; null where it is in none that can be told of. */
		const Fare* Of(int Unit, double Battle) const;
		/** Every fight of his that turned bad, in time's order. */
		const std::vector<Turn>& Turns() const { return Bad; }
		/** Tells the moments' book (the key N, the row `nextmoment`) of each fight that turned bad, once, and takes back those
		 * that are bad no longer at a battle time: the plate never offers a fight that has come back. */
		void Tell(LandMoments::Book& Moments, const LandFeed::Recording& Rec, double Battle);

	private:
		struct Stand
		{
			double T = 0.0;
			std::vector<Fare> Fights;
		};

		size_t ViewsRead = 0;
		double ReadTo = 0.0;
		std::vector<Stand> Stands;
		std::vector<Turn> Bad;
		size_t Told = 0;
	};

	/** The card's and the plate's word: WINNING, LOSING; empty where even. */
	const char* Name(Word Says);
	/** The pointer's sentence on one of his units: "Losing its fight with the 12th Rifle. Two more enemy units fire on it." Foe
	 * the enemy's name as Recording::CallOf has it. A unit that is shaken itself is said to be so, whatever its enemy suffers:
	 * "Its fight is with the 12th Rifle, who are giving way too." (after "Now shaken.") */
	std::string Sentence(const Fare& Of, const std::string& Foe, bool bShaken = false);
}
