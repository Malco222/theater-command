#pragma once

#include "Battle/LandFeed.h"

#include <string>
#include <vector>

/**
 * The ground battle's words and bar, plain C++ (the screen draws them): the title, the place and date, the clock, the
 * tug-of-war bar (the one rule for air, land and sea: /mnt/project-files/air-battles/tug-of-war-bar/README.md, the land
 * form; the look the UI director's ruling of 21 November 14:47Z), how near each army is to breaking, the battle's own
 * dispatches as it speaks them, and the after card.
 *
 * The "player" here is the side he plays (Begin's InOwn: 0 the attack, 1 the defence; a film, or the computer fighting
 * both sides, reads as the attack): the bar's left flag is his, his breaking bar is the left one, and the after card's
 * level is his side's (LevelFor), never the attacker's read to a defender.
 */
namespace LandDesk
{
	struct Line
	{
		double T = 0.0;
		std::string Text;
		int Side = -1;
		/** 0 to 1: how far it has faded (the screen keeps the last few, the newest bright). */
		double Age = 0.0;
		/** How much it matters, for a screen short of room: 0 small news, 1 ordinary, 2 a unit that gives way, 3 a whole army
		 * (LandHudWords::Gather gives it, LandHudWords::Fit goes by it). */
		int Weight = 1;
	};

	struct Words
	{
		std::string Title, Place, Date;
		/** The battle clock as m:ss. */
		std::string Clock;
		/** The bar's knot from the player's flag (left): 0.5 level, over it he is winning. Eased. */
		double Knot = 0.5;
		/** HOW NEAR TO BREAKING OFF, each army, 0 to 1. */
		double BreakOwn = 0.0, BreakEnemy = 0.0;
		std::string OwnNat, EnemyNat;
		std::vector<Line> Lines;
		bool bOver = false;
		/** The result's level as his side reads it ("Close victory" for a defender who held, where the rules' own level,
		 * read as the attacker reads it, is "Close defeat"). */
		std::string Level;
		std::vector<std::string> After;
		/** The side he plays (0 the attack, 1 the defence): the bar's left flag, and the dispatches' own ink. */
		int Own = 0;
	};

	/** The rules' level of a ground battle, read as the attacker reads it (src/battle/core/result.ts levelOf), as side
	 * Side reads it: the attacker's as it is, the defender's mirrored as result.ts levelFor mirrors it. */
	std::string LevelFor(const std::string& Level, int Side);

	/** A dispatch that its unit has outlived: one that "has gone to ground" is on the march or in a fight again, and its card
	 * says so beside it (the MacBook Air's pictures of 25 December). */
	bool Outlived(const LandFeed::Recording& Rec, const std::string& What, int Unit, double Battle);

	class Desk
	{
	public:
		void Begin(const LandFeed::Recording& InRecording, int InOwn = 0);
		/** The words at battle time Battle; RealDt the real seconds since the last update (the knot's easing). */
		const Words& Update(double Battle, double RealDt);
		/** The knot as the rule gives it at a battle time, before easing (for the test). */
		double KnotAt(double Battle) const;

	private:
		const LandFeed::Recording* Rec = nullptr;
		int Own = 0;
		Words Now;
		bool bEased = false;
		double Balance0[2] = { 0.5, 0.5 };
		bool bBalance0 = false;
	};
}
