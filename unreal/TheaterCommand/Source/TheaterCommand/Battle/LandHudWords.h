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
		/** The task ("BREAK THEIR ARMY"); empty where there is none to give (a film, the battle over). */
		std::string Task;
		/** The time it has to be done in ("4:20 LEFT", "IN 6:00" before the clock runs); empty where time is no part of it. */
		std::string Time;
		/** Its last minute: the screen shows it in amber. */
		bool bLast = false;
		/** The task and the time as the screen writes them, with the kit's dot between. */
		std::string Line() const;
	};

	/**
	 * The player's aim at a battle time. An attack wins by breaking the enemy's army before the day is done, a defence by
	 * still standing when it is (sim.ts judge). Limit is the day's length in battle seconds as the live header has it.
	 * bFallingBack: ALL FALL BACK has been given.
	 */
	Aim AimAt(const LandFeed::Recording& Rec, double Battle, bool bFallingBack);

	/** Seconds one dispatch stays up, as the desk's; and how near in time several of a kind are told as one. */
	constexpr double Stays = 9.0, Together = 5.0;

	/**
	 * The dispatches up at a battle time, oldest first, Most of them at the most: those of one kind and one side that came
	 * within Together of the first of them are one line with their number ("5 of your units are in action."). Where there
	 * are more than Most, the small news goes first (stretcher bearers, smoke, telephone lines), then the oldest.
	 */
	std::vector<LandDesk::Line> Gather(const LandFeed::Recording& Rec, double Battle, size_t Most);

	/** What a button of the battle's screen does, by its action word, in a sentence or two; empty for one that needs none. */
	std::string HintOf(const std::string& Action);
}
