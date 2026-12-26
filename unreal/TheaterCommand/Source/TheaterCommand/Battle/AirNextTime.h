#pragma once
// One thing to do better next time, on the card of an air battle that went badly (release 2, part of the row flyOrderWords;
// Brian, 24 December 2026 12:37Z: "making sure the gameplay during the battles is easy and fun"). The land battle's card
// has had such a line since the plainer screen (LandHudWords); the raid's card only counted what was lost. The line is
// taken from what he ordered and what was told to him in that battle, and each is one that 392 raids or more flown in
// the cloud bear out (.h of Tip). No engine code: Tools/air_screen/next_time.sh builds and tries it anywhere.

#include "Battle/AirDesk.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace AirNextTime
{
	/** What he ordered and what was told of dives, kept as the battle goes. */
	class Ledger
	{
	public:
		/** An order of his that the rules took, in the words it was given to them (AirDesk's); bMet: the formations have met. */
		void Took(const std::string& Command, bool bMet);
		/** A dispatch as it is told: a squadron of that side (0 the raider, 1 the defender) dives on another from above. */
		void Told(const std::string& What, int Side, int Unit);
		/** The opening film showed him its button for height (row flyFirstOrders). */
		void FilmAsked() { bAsked = true; }

		bool Asked() const { return bAsked; }
		/** The film's word, or HIGH, given before the formations met. */
		bool EarlyHigh() const { return bEarlyHigh; }
		/** By night he had bombers go round once more for the green flares. */
		bool Waited() const { return bWaited; }
		/** He gave the battle to the staff, or broke it off. */
		bool Left() const { return bLeft; }
		/** How many of these squadrons he sent away from the bombers and never called back; had low at the end; sent high
		 * with the fight on; sent at the enemy at all. */
		int Away(const std::vector<int>& Of) const { return Count(Gone, Of); }
		int Low(const std::vector<int>& Of) const;
		int LateHigh(const std::vector<int>& Of) const { return Count(Climbed, Of); }
		int SentAt(const std::vector<int>& Of) const { return Count(Sent, Of); }
		/** Dives told of a side, and how many of its squadrons made one. */
		int Dives(int Side) const { return Side == 0 || Side == 1 ? Dived[Side] : 0; }
		int Divers(int Side) const { return Side == 0 || Side == 1 ? static_cast<int>(Who[Side].size()) : 0; }

	private:
		static int Count(const std::set<int>& In, const std::vector<int>& Of);
		std::set<int> Gone, Climbed, Sent, Who[2];
		std::map<int, int> Band;
		int Dived[2] = { 0, 0 };
		bool bAsked = false, bEarlyHigh = false, bLeft = false, bWaited = false;
	};

	/** The battle as its card has it. */
	struct Day
	{
		/** The card's stamp ("DECISIVE DEFEAT"), and his side: 0 the raider, 1 the defender. */
		std::string Level;
		int Side = 0;
		/** His fighter squadrons, those gone too. */
		std::vector<int> Fighters;
		/** What flew: his fighters and bombers, the enemy's bombers; and the bombers he lost. */
		int FightersFlew = 0, Bombers = 0, TheirBombers = 0, BombersLost = 0;
		/** The enemy's fighters that flew. */
		int TheirFighters = 0;
		/** The raid's card offers his fighters in one press (row flySendEscort). */
		bool bOffer = false;
		/** A raid by night, which no fighter can go with; and whether the two sides' formations met at all. */
		bool bNight = false, bMet = true;
		/** The raid came through and there was little to hit (the card's own stamp, the rules' LITTLE). */
		bool bLittle = false;
		/** By night: how far from the aiming point the red flares lay, metres, where the rules call them poor (0: they were not). */
		double RedWide = 0.0;
		/** How far apart the two sides ended, as the card's stamp reads it (AirHudWords::Verdict). */
		double Ratio = 1.0;
	};

	/** The day from the card, and from the tags the screen keeps of every squadron. */
	Day DayOf(const AirDesk::Card& Card, const std::vector<AirDesk::Tag>& Tags, int Side, bool bOffer, bool bNight, bool bMet, const AirFeed::NightNow& Night = AirFeed::NightNow(), double Ratio = 1.0);

	/**
	 * The line, or "" where the day went well (as on land, a win stamped A VICTORY has no lesson, only A NARROW VICTORY
	 * has) or nothing he did or left undone is known to have cost him. Won in 100,
	 * 392 test raids or more for each: a raid left alone 66, without fighters 19, its fighters low 37 to 49, sent away from
	 * the bombers 52 to 62 (and a quarter more bombers lost), high with the fight on 58, high before it 76; a defence
	 * left alone 33, high with the fight on 16, sent at the enemy's fighters 41, high before it 50. Those lessons are of
	 * fighters: with three of the enemy's or more to each of his along, the numbers were the lesson and no order of his (of
	 * 47 raid cards of eleven saved wars, the 40 with fewer fighters along than rose to meet them gave 23 to 33 in 100, the 6
	 * with twice as many 78). None of them is for a raid by night, nor for one that met nobody (the air battle tester, 26 December 2026,
	 * finds 2 and 3: 258 of 281 good raids booked as defeats met no fighter, and were told to bring an escort).
	 * By night there is one choice that is his alone, and one lesson of it: red flares a kilometre and a half wide or more,
	 * bombed on without waiting. In 214 such raids the bombs of those who waited for the green counted for twice as much (1.18
	 * of an average night's against 0.60) and 80 were won instead of 66, for two thirds more bombers lost.
	 */
	std::string Tip(const Day& Of, const Ledger& Book);
}
