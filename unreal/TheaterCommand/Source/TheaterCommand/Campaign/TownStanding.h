#pragma once

/**
 * ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
 *
 * A town's standing: one numeral from 1 to 9 that says what the town is worth, stamped on a small metal tag hung from
 * the left end of its name plate (Brian, 16 December 2026: "also its hard to see the size or value of a city, should we
 * do a number which represents size"; offered "a 1 to 9 worth tag on every city, with notches for its factories", he
 * said yes).
 *
 * The rule, in one line: what the town pays its own country a month (what is left of it where the town is known to be
 * damaged), and 40 for each of its victory points; that sum against eight fixed steps (25, 60, 120, 200, 300, 450, 650
 * and 850) gives 1 to 9. A factory pays 100 and the seat of a government 200 (data/campaign/budget.json), so the worth
 * already holds the factories and the capital; the victory points are what the rules count toward winning the war. The
 * steps are fixed, the same on every part of the map and in every month, so that a 5 in Sweden is a 5 in the Ukraine,
 * and the numeral moves only when the town itself grows, is ruined or loses its government.
 *
 * Plain C++, no engine, so that it can be built and checked alone (as Campaign/EnemyMoves.h is). The controller hands in
 * what the rules have said of the town (its worth and victory points) and the damage the player knows of; the screen
 * draws what comes out.
 */
namespace TheaterTownStanding
{
	/** What one victory point counts for beside the town's money: 40, so that a capital's three points weigh more than a farm's year. */
	constexpr int PerVictoryPoint = 40;

	/** The steps from 1 to 9: a town at or past the first is 2, past all eight 9. */
	constexpr int StepCount = 8;
	constexpr int StepAt(int Index)
	{
		return Index == 0 ? 25 : Index == 1 ? 60 : Index == 2 ? 120 : Index == 3 ? 200 : Index == 4 ? 300 : Index == 5 ? 450 : Index == 6 ? 650 : 850;
	}

	/** A share from 0 to 100. */
	constexpr int Percent(int Value)
	{
		return Value < 0 ? 0 : Value > 100 ? 100 : Value;
	}

	/** What the standing is reckoned on: the worth that is left after the known damage, and the victory points at 40. */
	constexpr int Points(int Worth, int VictoryPoints, int DamagePercent)
	{
		return (Worth > 0 ? Worth : 0) * (100 - Percent(DamagePercent)) / 100 + PerVictoryPoint * (VictoryPoints > 0 ? VictoryPoints : 0);
	}

	/** The standing, 1 to 9. */
	inline int Of(int Worth, int VictoryPoints, int DamagePercent)
	{
		const int Sum = Points(Worth, VictoryPoints, DamagePercent);
		int Standing = 1;
		for (int Index = 0; Index < StepCount; ++Index)
		{
			if (Sum >= StepAt(Index))
			{
				++Standing;
			}
		}
		return Standing;
	}

	/**
	 * How many of the town's factories are out of use for the damage the player knows of: the damaged share of them,
	 * rounded, and at least one where the town is damaged at all (the rules take the share off every factory's output;
	 * the tag shows it as whole notches).
	 */
	inline int Hollow(int Factories, int DamagePercent)
	{
		const int Damage = Percent(DamagePercent);
		if (Factories <= 0 || Damage <= 0)
		{
			return 0;
		}
		const int Out = (Factories * Damage + 50) / 100;
		return Out < 1 ? 1 : Out > Factories ? Factories : Out;
	}

	/** The notches a tag has room for; more factories than this show as this many and a small cross. */
	constexpr int MostNotches = 6;

	/** From how high a standing a town keeps its bare tag from far off where its name is hidden, and how many such tags at once. */
	constexpr int BareFrom = 5;
	constexpr int BareMost = 40;
}
// ---- (end release 2)
