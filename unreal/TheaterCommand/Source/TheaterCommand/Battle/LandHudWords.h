#pragma once

#include "Battle/LandDesk.h"

#include <string>
#include <vector>

/**
 * The plainer battle screen's words (release 2, the land rule row `clearhud`; Brian, 24 December 2026 12:37Z: "making sure
 * the gameplay during the battles is easy and fun"), plain C++ (LandBattleScreen draws them): the one line that says
 * what wins the battle and the time left, the dispatches gathered so that a dozen units meeting the enemy in the same
 * second are one line and not a dozen, and what each button does, for the pointer over it. Words only: nothing in the
 * fight reads them. Tools/land_live/hud_words.sh is their cloud test.
 */
namespace LandHudWords
{
	/** What the player has to do to win, one line in capitals. */
	struct Aim
	{
		/** The task ("BREAK THEIR ARMY"); empty where there is none to give (a film). */
		std::string Task;
		/** The time it has to be done in ("4:20 LEFT", "IN 6:00" before the clock runs); empty where time is no part of it. */
		std::string Time;
		/** Its last minute: the screen shows it in amber. */
		bool bLast = false;
		/** The battle over: 1 he holds the field, -1 the enemy does, and the two words above say how it ended; 0 before. */
		int Won = 0;
		/** The task and the time as the screen writes them, with the kit's dot between. */
		std::string Line() const;
	};

	/**
	 * The player's aim at a battle time. An attack wins by breaking the enemy's army before the day is done, a defence by
	 * still standing when it is (sim.ts judge). Limit is the day's length in battle seconds as the live header has it.
	 * bFallingBack: ALL FALL BACK has been given. Once the battle shown has reached its end the line says how it was
	 * decided, for the seconds before the result's card; the rules know the end sooner, and nothing tells it early.
	 */
	Aim AimAt(const LandFeed::Recording& Rec, double Battle, bool bFallingBack);

	/**
	 * How the army that broke gave way (Rec.AfterBroke, the rules' own reason in the dispatch of its break): worn out along
	 * its line with the rest of it still steady it is spent, not broken: an attack called off, a defence giving up the
	 * ground (the MacBook Air's pictures of 25 December: "The Soviet army has broken." beside "most of it was still
	 * steady"). False: half of it running or gone, or no reason given.
	 */
	bool WasSpent(const LandFeed::Recording& Rec);
	/** The question's heading, on the enemy's army: "The Soviet army has broken.", "The Soviet army gives up the ground.",
	 * "The Soviet army calls off its attack." */
	std::string BreakHead(const LandFeed::Recording& Rec);

	/** Seconds one dispatch stays up, as the desk's; and how near in time several of a kind are told as one. */
	constexpr double Stays = 9.0, Together = 5.0;

	/** A unit hit from the side is told of again only after this (battle seconds). */
	constexpr double SideAgain = 45.0;

	/**
	 * The dispatches up at a battle time, oldest first, Most of them at the most: those of one kind and one side that came
	 * within Together of the first of them are one line with their number ("5 of your units are in action."). Where there
	 * are more than Most, the small news goes first (stretcher bearers, smoke, telephone lines), then the oldest.
	 * Told: one that stands elsewhere on the screen already, word for word, left out here. After the break no unit is told of
	 * as hit from the side any more.
	 */
	std::vector<LandDesk::Line> Gather(const LandFeed::Recording& Rec, double Battle, size_t Most, const std::string& Told = std::string());

	/** One of his units on the after card: what is left of it (0 to 1) and how it ended the day. */
	struct DayUnit
	{
		int Block = -1;
		std::string Name;
		double Left = 1.0;
		/** STEADY (on a lost field FELL BACK), SHAKEN, HARDEST HIT, below half its strength HARD HIT, below a quarter ALMOST
		 * GONE, FLED, NEVER FIRED, and of a corps from next door CAME TOO LATE or NEVER CAME UP. */
		std::string Word;
		/** It ended the day badly or took no part: the screen writes its word in the darker ink. */
		bool bMarked = false;
		bool bBest = false;
	};

	/** The day in numbers, for the after card of a battle of his own; bShow false where the recording has none to give. */
	struct Day
	{
		bool bShow = false;
		/** His side's first, then the enemy's: men lost and brought, tanks lost and brought (0 brought: no tanks there). */
		int MenLost[2] = { 0, 0 }, Men[2] = { 0, 0 }, TanksLost[2] = { 0, 0 }, Tanks[2] = { 0, 0 };
		std::vector<DayUnit> Units;
		/** "4th Armored Division did about a third of the harm your army did."; empty where nobody stood out. */
		std::string Best;
		/** One thing to do better, from what happened (his defeats and narrow days alone; else empty). */
		std::string Tip;
	};

	/**
	 * The day of a battle that is over, for the side Me commanded. A unit's harm is its share of the men and tanks that fell
	 * in each block it fired on (the rounds the recording stamps), weighed by what that block lost; the losses are the
	 * rules' own. Nothing is guessed: a tip names only what the recording shows, or what he ordered: Attacks he sent in,
	 * Against of them where his pointer said COSTLY or A BAD TRADE (0 and 0 without the row `nexttime`).
	 */
	Day DayOf(const LandFeed::Recording& Rec, int Attacks = 0, int Against = 0);

	/**
	 * The result's stamp in capitals, from the campaign's word for the day as he reads it (LandDesk::LevelFor): "A DECISIVE
	 * VICTORY". Its "Close" is everything below two to one, so it is NARROW only where the losses on the card say so too:
	 * where the loser lost twice the winner's men or more it is "A VICTORY" or "A DEFEAT".
	 */
	std::string Verdict(const std::string& Level, const Day& Of);

	/** Whether an after line only tells both sides' losses, which the day's numbers say already. */
	bool TellsLossesOnly(const std::string& Line);

	/** What a button of the battle's screen does, by its action word, in a sentence or two; empty for one that needs none. */
	std::string HintOf(const std::string& Action);

	/** How plainly a sentence of so many letters under the pointer still shows, 1 to 0, Rested seconds after the pointer last
	 * moved: it comes once the pointer rests, stays long enough to be read twice, and goes until it moves again. The air
	 * battle's law (AirHudWords::HintShown), where the Mac's film of 24 December showed a sentence standing over the picture
	 * the whole battle long, because the mouse lay still on a button. */
	double HintShown(double Rested, size_t Letters);
}
