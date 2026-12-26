#pragma once

#include "Battle/ShipGunMounts.h"

#include <algorithm>
#include <cmath>
#include <vector>

/**
 * The guns of a ship's second battery (row seasideguns; the owner, 26 December 2026: "make sure all cannons can move around and
 * shoot in a realistic range of motion"): the 4- to 8-inch guns along her sides, which until then stood as the model's maker had
 * set them and never fired. Each turns on its own as far as its mounting did (Battle/ShipGunMounts, Content/Models/Ships/Mounts:
 * "second"), and fires only at what it can reach, on its own side of her, clear of her own upper works. Plain C++, no engine:
 * AAirStage (Battle/AirStageGuns.cpp) draws it, Tools/ship_gun_mounts holds it to its word.
 *
 * What it does to the enemy is the battle's to say: its shells only miss.
 */
namespace ShipSideGuns
{
	/** An enemy ship a gun may fire at, from the ship's own middle at the waterline: metres toward her bow and her starboard. */
	struct Seen
	{
		int Key = 0;
		double Fore = 0.0, Right = 0.0;
		bool bSmall = false; // a destroyer: what these guns were put there for
	};

	struct Gun
	{
		int On = -1;            // the ship it is laid on
		double LookAt = -1.0e9; // when it looks for a better one next
		double DueAt = -1.0;    // when its next round is ready (below 0: it has fired none)
		double RoundAt = -1.0e9; // when it was last given an aircraft (a round of the anti-aircraft gunnery's: Round)
		int Rounds = 0;
	};

	/** As far as it is fired at a ship, metres. */
	inline double Reach(double Mm) { return Mm >= 140.0 ? 12000.0 : 9000.0; }

	/** Seconds from one round to the next, as its crew keeps it up in a fight. */
	inline double Every(double Mm) { return Mm >= 180.0 ? 17.0 : Mm >= 140.0 ? 8.5 : Mm >= 125.0 ? 5.0 : 4.2; }

	/** How high it is laid to reach that far, degrees: its flat-fire angle, raised a little for drag. */
	inline double LiftFor(double Range)
	{
		constexpr double Mv = 790.0;
		return 0.5 * std::asin(std::clamp(9.81 * Range / (Mv * Mv), 0.0, 1.0)) * (180.0 / 3.14159265358979323846) * 1.6;
	}

	/** Seconds a round of its is in the air. */
	inline double Flight(double Range) { return Range / 560.0 + 0.4; }

	/** The way from its trunnions, as it was built, to a ship: bearing (degrees off her bow, to starboard) and metres. */
	inline void WayTo(const ShipGunMounts::Mount& Of, const Seen& Her, double& OutBearing, double& OutRange)
	{
		const double Fore = Her.Fore - Of.AxisFore, Right = Her.Right - Of.AxisRight;
		OutBearing = std::atan2(Right, Fore) * (180.0 / 3.14159265358979323846);
		OutRange = std::hypot(Fore, Right);
	}

	/** Whether it can be laid on a ship from where it stands. */
	inline bool Bears(const ShipGunMounts::Mount& Of, const Seen& Her)
	{
		double Bearing = 0.0, Range = 0.0;
		WayTo(Of, Her, Bearing, Range);
		return Range <= Reach(Of.Mm) && ShipGunMounts::Beyond(Of, Bearing, LiftFor(Range)) <= 0.5;
	}

	/** Which of the ships in sight it takes: the nearest it can be laid on, a destroyer before a big ship, and the one it has as
	 * long as that is nearly as good. -1: none. */
	inline int Pick(const ShipGunMounts::Mount& Of, const Gun& It, const std::vector<Seen>& About)
	{
		int Best = -1;
		double Least = 0.0;
		for (const Seen& Her : About)
		{
			if (!Bears(Of, Her))
			{
				continue;
			}
			const double Counts = std::hypot(Her.Fore - Of.AxisFore, Her.Right - Of.AxisRight) * (Her.bSmall ? 0.7 : 1.0) * (Her.Key == It.On ? 0.75 : 1.0);
			if (Best < 0 || Counts < Least)
			{
				Best = Her.Key;
				Least = Counts;
			}
		}
		return Best;
	}

	/** A gun that can be lifted this far is an anti-aircraft gun too, degrees. */
	inline constexpr double HighAngle = 60.0;

	/** An aircraft its rounds went to not longer ago than this holds it. */
	inline constexpr double HoldsS = 7.0;

	/** One step of one gun at the ships in sight: it takes one, follows it, and fires when it is on it and loaded. Chance: 0 to 1,
	 * another at every call. True: it fires now (at It.On). */
	inline bool Step(const ShipGunMounts::Mount& Of, ShipGunMounts::Lay& Lay, Gun& It, const std::vector<Seen>& About, double Now, double Chance)
	{
		if (Now < It.RoundAt)
		{
			It = Gun(); // (the clock has run back)
		}
		if (Lay.bOut || Now - It.RoundAt < HoldsS)
		{
			It.On = -1;
			return false;
		}
		const auto Has = std::find_if(About.begin(), About.end(), [&It](const Seen& Her) { return Her.Key == It.On; });
		if (Now >= It.LookAt || Now < It.LookAt - 4.0 || Has == About.end() || !Bears(Of, *Has))
		{
			It.On = Pick(Of, It, About);
			It.LookAt = Now + 1.5 + Chance;
		}
		const auto On = std::find_if(About.begin(), About.end(), [&It](const Seen& Her) { return Her.Key == It.On; });
		if (On == About.end())
		{
			It.DueAt = -1.0;
			return false;
		}
		double Bearing = 0.0, Range = 0.0;
		WayTo(Of, *On, Bearing, Range);
		const double Lift = LiftFor(Range) * (3.14159265358979323846 / 180.0);
		ShipGunMounts::Follow(Lay, Of, std::cos(Bearing * (3.14159265358979323846 / 180.0)) * std::cos(Lift), std::sin(Bearing * (3.14159265358979323846 / 180.0)) * std::cos(Lift), std::sin(Lift), Now);
		if (It.DueAt < 0.0 || Now < It.DueAt - 2.0 * Every(Of.Mm))
		{
			It.DueAt = Now + 0.6 + Every(Of.Mm) * Chance; // (her guns do not open all at once)
		}
		if (!ShipGunMounts::Fires(Lay, Of) || Now < It.DueAt)
		{
			return false;
		}
		It.DueAt = Now + Every(Of.Mm) * (0.85 + 0.35 * Chance);
		++It.Rounds;
		return true;
	}

	/** The gun a heavy round at an aircraft that way (from her middle at the waterline, metres) is fired from: of those that can be
	 * laid on it, the one longest without a round, or one whose barrels are on it already. -1: none of hers can. */
	inline int Round(const std::vector<const ShipGunMounts::Mount*>& Of, const std::vector<ShipGunMounts::Lay*>& Lays, const std::vector<Gun*>& Guns, double Fore, double Right, double Up, double Now)
	{
		int Best = -1;
		double Most = 0.0;
		for (size_t K = 0; K < Of.size(); ++K)
		{
			if (!Of[K] || !Lays[K] || !Guns[K] || Lays[K]->bOut || Of[K]->Most < HighAngle)
			{
				continue; // (a gun that cannot look up is no anti-aircraft gun)
			}
			const double F = Fore - Of[K]->Fore, R = Right - Of[K]->Right, U = Up - Of[K]->Up;
			const double Bearing = std::atan2(R, F) * (180.0 / 3.14159265358979323846), Lift = std::atan2(U, std::hypot(F, R)) * (180.0 / 3.14159265358979323846);
			if (ShipGunMounts::Beyond(*Of[K], Bearing, Lift) > 1.0)
			{
				continue;
			}
			const double Since = std::clamp(Now - Guns[K]->RoundAt, 0.0, 30.0);
			const double Off = Lays[K]->bAway ? std::fabs(std::remainder(Bearing - Of[K]->Bearing - Lays[K]->Turn, 360.0)) : 90.0;
			const double Counts = std::min(Since / Every(Of[K]->Mm), 1.0) * 3.0 + 1.0 / (1.0 + Off / 15.0);
			if (Best < 0 || Counts > Most)
			{
				Best = static_cast<int>(K);
				Most = Counts;
			}
		}
		return Best;
	}
}
