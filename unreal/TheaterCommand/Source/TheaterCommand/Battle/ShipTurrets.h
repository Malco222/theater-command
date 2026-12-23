#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

/**
 * A warship's big guns laid on what she fires at (22 December 2026; -TheaterSeaTurrets=1, the ocean plan's step 16).
 *
 * Until now a battleship's, a cruiser's and a destroyer's turrets lay fore and aft through a whole battle, and her salvo's
 * flashes stood at fixed places along her deck. The sea show has always said where her target lies and when she fires
 * (SeaShow's ShipOut: Aim, Elevation, FiredAt); here each turret trains on it, at its own pace and only as far round as it
 * can turn before it would fire through her own bridge, and at a salvo those that bear fire one after another, run back and
 * run out again. A turret that cannot bear turns as far as it can and holds its fire, so a ship that turns to bring all her
 * guns to bear is seen to do it. Nothing of the battle is changed by it: which shells fly and what they hit is the show's.
 *
 * Plain C++, no engine: Tools/ship_fine/fine_core_test.cpp plays it.
 */
namespace ShipTurrets
{
	/** A turret as her model has it: the way it lies stowed off her bow (degrees, clockwise from above: 0 forward, 180 aft),
	 * and how far it turns either way from there. */
	struct Mount
	{
		double Rest = 0.0, Least = -140.0, Most = 140.0;
	};

	struct Turret
	{
		double Off = 0.0;      // degrees from where it lies stowed, plus clockwise
		double FiredAt = -1.0; // battle time of its last round (below 0: none)
		double DueAt = -1.0;   // its part of the salvo now going, still to come (below 0: none)
		bool bLaid = false;    // on the target, within LaidWithin
	};

	struct Battery
	{
		double T = -1.0;         // the battle's time it was last stepped to (below 0: never)
		double SalvoAt = -1.0;   // the show's last salvo taken in
		std::vector<Turret> Turrets;
	};

	/** What the show says of her now. */
	struct Told
	{
		double T = 0.0;
		bool bAim = false;    // her guns are laid on a ship
		double Bearing = 0.0; // to it, off her bow (degrees, clockwise)
		double FiredAt = -1.0; // when her guns last fired (SeaShow's FiredAt; below 0: never)
	};

	/** How near its target's bearing a turret must lie to fire (degrees): the show fires its salvo at 6. */
	inline constexpr double LaidWithin = 3.0;

	/** Degrees a second its turrets train. [HIST] a battleship's 2 (Yamato) to 4 (Iowa), a cruiser's 6 to 10, a destroyer's 15
	 * and more. Never slower than the show trains her (3, 6 and 12), so that they are laid when it fires. */
	inline double RateOf(bool bBattleship, bool bDestroyer)
	{
		return bBattleship ? 4.0 : bDestroyer ? 18.0 : 8.0;
	}
	/** Seconds between one turret's round and the next one's in a salvo: they are never quite together. */
	inline double RippleOf(bool bBattleship, bool bDestroyer)
	{
		return bBattleship ? 0.22 : bDestroyer ? 0.09 : 0.14;
	}
	/** Seconds the guns take to run out again after they have run back. */
	inline double RunOutOf(bool bBattleship, bool bDestroyer)
	{
		return bBattleship ? 1.6 : bDestroyer ? 0.5 : 0.9;
	}

	inline double Wrapped(double Degrees)
	{
		return std::remainder(Degrees, 360.0);
	}

	/** Where a turret should stand to bear on Bearing, from where it lies stowed: as near as its turn allows. OutBears:
	 * whether it can bear there at all (within LaidWithin). A bearing in the arc it cannot reach is given the end nearer
	 * to it, and the end it is already nearer to where the two are all but alike, so that it does not swing from one to
	 * the other as her course wavers. */
	inline double WantOf(const Mount& M, double Bearing, double Now, bool& OutBears)
	{
		const double Asked = Wrapped(Bearing - M.Rest);
		// (a turn of more than half a circle can be reached the other way about too, by a turret that turns that far)
		for (const double Way : { Asked, Asked - 360.0, Asked + 360.0 })
		{
			if (Way >= M.Least && Way <= M.Most)
			{
				OutBears = true;
				return Way;
			}
		}
		const double PastMost = std::fabs(Wrapped(Asked - M.Most)), PastLeast = std::fabs(Wrapped(Asked - M.Least));
		OutBears = std::min(PastMost, PastLeast) <= LaidWithin;
		if (std::fabs(PastMost - PastLeast) < 8.0)
		{
			return std::fabs(Now - M.Most) <= std::fabs(Now - M.Least) ? M.Most : M.Least;
		}
		return PastMost < PastLeast ? M.Most : M.Least;
	}

	/** One of her turrets firing: which, and when. */
	struct Shot
	{
		int Which = 0;
		double At = 0.0;
	};

	/**
	 * Her turrets stepped to In.T; OutShots takes those that fired since the last step, in order. A step back in time, or
	 * one of more than ten seconds (a picture run's skip), lays them at once and fires nothing.
	 */
	inline void Step(Battery& B, const std::vector<Mount>& Mounts, const Told& In, double Rate, double Ripple, std::vector<Shot>& OutShots)
	{
		OutShots.clear();
		const bool bNew = B.T < 0.0 || B.Turrets.size() != Mounts.size();
		if (bNew)
		{
			B.Turrets.assign(Mounts.size(), Turret());
			B.SalvoAt = In.FiredAt;
		}
		const double Dt = In.T - B.T;
		const bool bJump = bNew || Dt < 0.0 || Dt > 10.0;
		const double Turn = bJump ? 360.0 : Rate * Dt;
		for (size_t K = 0; K < Mounts.size(); ++K)
		{
			Turret& Each = B.Turrets[K];
			bool bBears = false;
			// (nothing to fire at: back to fore and aft, at a third of the pace, as the show's own bearing goes back)
			const double Want = In.bAim ? WantOf(Mounts[K], In.Bearing, Each.Off, bBears) : 0.0;
			const double Most = In.bAim ? Turn : Turn * 0.3;
			Each.Off += bJump && !In.bAim ? -Each.Off : std::clamp(Want - Each.Off, -Most, Most);
			Each.bLaid = bBears && std::fabs(Want - Each.Off) <= LaidWithin;
			if (bJump)
			{
				Each.DueAt = Each.FiredAt = -1.0;
			}
		}
		if (bJump)
		{
			B.SalvoAt = In.FiredAt;
		}
		else if (In.FiredAt >= 0.0 && In.FiredAt > B.SalvoAt)
		{
			// Her salvo: every turret laid on the target, one after another from the bow. Where none is (the battle told a hit
			// of hers before they had come round), the one nearest to it, so that no salvo goes without a flash.
			B.SalvoAt = In.FiredAt;
			int Order = 0, Nearest = -1;
			double Off = 1.0e9;
			for (size_t K = 0; K < Mounts.size(); ++K)
			{
				Turret& Each = B.Turrets[K];
				if (Each.bLaid)
				{
					Each.DueAt = In.FiredAt + Ripple * Order++;
				}
				const double By = std::fabs(Wrapped(In.Bearing - Mounts[K].Rest - Each.Off));
				if (By < Off)
				{
					Off = By;
					Nearest = static_cast<int>(K);
				}
			}
			if (Order == 0 && Nearest >= 0)
			{
				B.Turrets[static_cast<size_t>(Nearest)].DueAt = In.FiredAt;
			}
		}
		for (size_t K = 0; K < B.Turrets.size(); ++K)
		{
			Turret& Each = B.Turrets[K];
			if (Each.DueAt >= 0.0 && Each.DueAt <= In.T)
			{
				Each.FiredAt = Each.DueAt;
				Each.DueAt = -1.0;
				OutShots.push_back(Shot{ static_cast<int>(K), Each.FiredAt });
			}
		}
		std::stable_sort(OutShots.begin(), OutShots.end(), [](const Shot& A, const Shot& C) { return A.At < C.At; });
		B.T = In.T;
	}

	/** How far back a turret's guns lie now (0 run out, 1 as far back as they go): back in a tenth of a second, held a
	 * moment, and out again, fast and then slowing as the springs' push fades. */
	inline double BackOf(const Turret& Of, double T, double RunOut)
	{
		const double Since = Of.FiredAt < 0.0 ? -1.0 : T - Of.FiredAt;
		constexpr double Kick = 0.1, Held = 0.12;
		if (Since < 0.0 || Since >= Kick + Held + RunOut)
		{
			return 0.0;
		}
		if (Since < Kick)
		{
			return Since / Kick;
		}
		if (Since < Kick + Held)
		{
			return 1.0;
		}
		const double Left = 1.0 - (Since - Kick - Held) / RunOut;
		return Left * Left;
	}
}
