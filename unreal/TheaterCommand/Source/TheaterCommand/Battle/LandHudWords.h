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
		/** His own army is near breaking: amber as well, and it stays until it is mended or over. */
		bool bNear = false;
		/** The enemy's army is near breaking (both may be). */
		bool bTheirsNear = false;
		/** The battle over: 1 he holds the field, -1 the enemy does, and the two words above say how it ended; 0 before. */
		int Won = 0;
		/** The task and the time as the screen writes them, with the kit's dot between. */
		std::string Line() const;
		/** It must be seen: an army near breaking, or the last minute. */
		bool IsUrgent() const { return Won == 0 && (bLast || bNear || bTheirsNear); }
	};

	/**
	 * The player's aim at a battle time. An attack wins by breaking the enemy's army before the day is done, a defence by
	 * still standing when it is (sim.ts judge). Limit is the day's length in battle seconds as the live header has it.
	 * bFallingBack: ALL FALL BACK has been given. Once the battle shown has reached its end the line says how it was
	 * decided, for the seconds before the result's card; the rules know the end sooner, and nothing tells it early.
	 * BreakOwn, BreakEnemy: how full the two bars over it stand (0 to 1). From NearAt on the line says which army is near
	 * breaking for as long as it is, and of his own why, as the rules' warning has it (HEAVY LOSSES, UNITS RUNNING: at Voronezh
	 * every card said WINNING, and his army quit of the losses nobody had spoken of): the dispatch that says so is gone after nine seconds, and the last eleven before an
	 * army broke read BREAK THEIR ARMY (the land testers, 26 December 2026).
	 */
	Aim AimAt(const LandFeed::Recording& Rec, double Battle, bool bFallingBack, double BreakOwn = 0.0, double BreakEnemy = 0.0);

	/**
	 * His own army is coming apart (the rule `cracks`: its units give way one after another) and has not broken yet: the
	 * rules take no ALL FALL BACK from it any more, "too late to fall back in order". The button and its question went on
	 * offering one, with odds, for up to 72 real seconds, and then it was refused (the land testers, SCREENS7-2).
	 */
	bool ComingApart(const LandFeed::Recording& Rec, double Battle);

	/** From how full a bar an army is near breaking: where the rules warn of it, and his own bar turns amber. */
	constexpr double NearAt = 0.75;

	/**
	 * What becomes of an army that all falls back now, and of one that fights on, by how full the two bars stand as he is
	 * shown them (0 to 1) and by whether he attacks: ALL FALL BACK's question. It promised that his army "lives to fight
	 * another day", and from half a bar on three of four broke on the way. Counted, not guessed: 384 battles of his own, of
	 * up to four corps a side, and 14 of saved wars, fought in the cloud on 26 December 2026, each sent back at up to six
	 * moments besides being fought on (1,780 moments). Where these words said a quarter, half or three quarters, 24, 53 and
	 * 86 of 100 got away. An army hurt as little as its enemy gets away, for that one can't chase; a defender, with the
	 * attack upon him, gets away little more than half as often as an attacker.
	 */
	struct Chances
	{
		/** Of 1: that the army gets away; that it wins if it stands. */
		double Away = 1.0, Win = 0.5;
	};
	Chances BackChances(double BreakOwn, double BreakEnemy, bool bAttacks);
	/** The same in his words, a line for each answer; Win empty until his army has been hurt enough for the count to say anything. */
	struct Odds
	{
		std::string Away, Win;
	};
	Odds BackOdds(double BreakOwn, double BreakEnemy, bool bAttacks);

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
	 * are more than Most, the small news goes first (stretcher bearers, smoke, telephone lines), then the ordinary (first
	 * shots, a unit found), and a unit that breaks and runs, or an army near breaking, last; of equal weight the oldest.
	 * Told: one that stands elsewhere on the screen already, word for word, left out here. After the break no unit is told of
	 * as hit from the side any more.
	 */
	std::vector<LandDesk::Line> Gather(const LandFeed::Recording& Rec, double Battle, size_t Most, const std::string& Told = std::string());

	/**
	 * Which of the dispatches gathered a strip of Most rows has room for, oldest first: Rows says how many rows each of them
	 * takes there. The weightiest first, of equal weight the newest; one that no longer fits is left out whole, and the
	 * first always has its place. In a battle of 80 units "breaks and runs" stood two of its nine seconds, pushed out by
	 * first shots and hedges cut (the land testers, 26 December 2026).
	 */
	std::vector<LandDesk::Line> Fit(const std::vector<LandDesk::Line>& Lines, const std::vector<int>& Rows, int Most);

	/** One of his units on the after card: what is left of it (0 to 1) and how it ended the day. */
	struct DayUnit
	{
		int Block = -1;
		std::string Name;
		double Left = 1.0;
		/** What it came to the battle with (0 to 1): a corps of the campaign may come worn, and that is no loss of today's. */
		double Came = 1.0;
		/** STEADY (on a lost field FELL BACK), SHAKEN, HARDEST HIT, below half of what it came with HARD HIT, below a quarter
		 * ALMOST GONE, FLED, NEVER FIRED, and of a corps from next door CAME TOO LATE or NEVER CAME UP. */
		std::string Word;
		/** It ended the day badly or took no part: the screen writes its word in the darker ink. */
		bool bMarked = false;
		/** A line of its own in an army too big for all: it fled, wavered or was hit hard. Nineteen NEVER FIRED of 22 lines
		 * told nothing (Brabant); they are counted under the list. */
		bool bStory = false;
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
	 * Against of them where his pointer said COSTLY or A BAD TRADE (0 and 0 without the row `nexttime`). And it blames him
	 * for no unit he never led: a day his staff fought alone gets a word on how to lead one.
	 */
	Day DayOf(const LandFeed::Recording& Rec, int Attacks = 0, int Against = 0);

	/**
	 * The result's stamp in capitals, from the campaign's word for the day as he reads it (LandDesk::LevelFor): "A DECISIVE
	 * VICTORY". Its "Close" is everything below two to one, so it is NARROW only where the losses on the card say so too:
	 * where the loser lost twice the winner's men or more it is "A VICTORY" or "A DEFEAT". And HEROIC only for a win against
	 * the odds, as the campaign's own card has it since the playtest of 24 December (src/campaign/shownlevel.ts).
	 */
	std::string Verdict(const std::string& Level, const Day& Of);

	/** His units as the after card lists them: which, by their places in Day::Units and in that order, and what is said of
	 * the rest, empty where all are there. */
	struct Roll
	{
		std::vector<size_t> Units;
		std::string Rest;
	};

	/**
	 * The list for a card with room for so many of his units: all of them where they fit; else those with something to tell
	 * (the one that did the most, those that fled, wavered or were hit hard, the worst off first), and one line for the
	 * others, counted ("19 never fired. 46 were steady to the end."). An army of 68 had no list at all, for all of it would
	 * not go in.
	 */
	Roll RollOf(const Day& Of, size_t Room);

	/** Whether one of his units Hand was in a fight with the enemy unit Foe after a battle time (for LandOdds::Ledger). */
	bool Met(const LandFeed::Recording& Rec, const std::vector<int>& Hand, int Foe, double Since);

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
