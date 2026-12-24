#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/**
 * A broadside true to life (24 December 2026; -TheaterSeaBroadside=1): what her own guns do to a ship that fires them, and
 * where the camera stands to see it. The figures and where they come from are in SEA-BROADSIDE.md beside this file.
 *
 *  - The lean: she heels away from her guns, by about a degree, and comes back, one slow roll and a half; she never moves
 *    sideways. A smaller ship leans about as much and quicker.
 *  - The guns: run back in under half a second and out in one more; one turret a few hundredths of a second after another.
 *  - The blast's size, by the powder a turret burns (its pieces are the effects kit's, Battle::GunBlast, by the rows of
 *    Content/Effects/battle-fx-sea-broadside.json, which Tools/sea_broadside holds to the rule here).
 *  - The camera of the broadside's own shot, on the side she fires to (with the switch on or off: it stood on the other).
 *
 * Looks only: nothing in the battle reads any of it. Plain C++, no engine: Tools/sea_broadside/broadside_test.cpp plays it.
 */
namespace SeaBroadside
{
	/** The recipe laid over battle-fx.json for the battle whose switch is on (Content/Effects). */
	inline constexpr const char* RecipeFile = "battle-fx-sea-broadside.json";

	inline constexpr double Pi_ = 3.14159265358979323846;
	inline double Rad(double Degrees) { return Degrees * Pi_ / 180.0; }

	/** How a ship answers her own guns. */
	struct Manner
	{
		double Rate = 0.0;      // degrees a second her whole broadside, straight abeam, sets her rolling at
		double Period = 10.0;   // seconds, her roll there and back
		double Damp = 0.25;     // how soon it dies away: a share of what would stop her without one swing past level
		double Bore = 127.0;    // mm, the guns that broadside is of
		double Between = 0.05;  // seconds between one turret's guns and the next one's
		double Back = 0.2;      // seconds her guns take to run back
		double Out = 0.45;      // and to run out again
	};

	/** By the show's class. [HIST] a battleship as Iowa, nine 16-inch at 56,000 tons: 0.82 degrees a second, 13.8 s to roll,
	 * her guns back in 0.43 s and out in 0.90; a heavy cruiser, nine 8-inch at 17,000, and a destroyer, five 5-inch at
	 * 2,700, reckoned the same way, their recoil's time by its length. The damping is a choice: a hull rolls on for longer. */
	inline Manner Of(const std::string& Class)
	{
		if (Class == "bb" || Class == "bc")
		{
			return { 0.82, 13.8, 0.25, 406.0, 0.07, 0.43, 0.90 };
		}
		if (Class == "ca" || Class == "cl")
		{
			return { 0.80, 12.0, 0.25, 203.0, 0.06, 0.30, 0.70 };
		}
		if (Class == "dd" || Class == "de")
		{
			return { 0.95, 8.0, 0.25, 127.0, 0.05, 0.20, 0.45 };
		}
		return { 0.0, 10.0, 0.25, 127.0, 0.05, 0.20, 0.45 }; // (a carrier's, a merchant's or a boat's gun moves her not at all)
	}

	/** The most her salvos may build up to, however they fall in with her roll (degrees; her roll dies away as it goes, so
	 * she never passes a degree and a half). */
	inline constexpr double MostLean = 1.85;

	/** A ship's lean from her own guns: a roll that is set going by each turret and dies away. */
	struct Lean
	{
		double T = -1.0;    // the battle's time it stands at (below 0: never stepped)
		double Off = 0.0;   // degrees, plus her starboard side down, as the show's Heel
		double Rate = 0.0;  // degrees a second

		/** On to Now. A step back in time, or one of more than ten seconds (a picture run's skip), lays her level. */
		void Step(double Now, const Manner& M)
		{
			const double Dt = Now - T;
			if (T < 0.0 || Dt < 0.0 || Dt > 10.0)
			{
				Off = Rate = 0.0;
			}
			else if (Dt > 0.0 && (Off != 0.0 || Rate != 0.0))
			{
				// (the roll's own answer, exact whatever the frame's length)
				const double W0 = 2.0 * Pi_ / std::max(M.Period, 1.0), Z = std::clamp(M.Damp, 0.0, 0.95), Wd = W0 * std::sqrt(1.0 - Z * Z);
				const double Dies = std::exp(-Z * W0 * Dt), C = std::cos(Wd * Dt), S = std::sin(Wd * Dt), B = (Rate + Z * W0 * Off) / Wd;
				const double NewOff = Dies * (Off * C + B * S);
				Rate = Dies * (Rate * C - (Z * W0 * B + Wd * Off) * S);
				Off = NewOff;
				if (std::fabs(Off) < 1.0e-4 && std::fabs(Rate) < 1.0e-4)
				{
					Off = Rate = 0.0;
				}
			}
			T = Now;
		}

		/** Share of her broadside fired, by guns of CalibreMm (0: as the class's own), Bearing degrees off her bow, clockwise.
		 * By the square of the bore: the push goes by the shell's weight, its cube, and a ship with bigger guns is bigger. */
		void Kick(const Manner& M, double Share, double CalibreMm, double Bearing)
		{
			const double By = CalibreMm > 0.0 ? CalibreMm / M.Bore : 1.0;
			Rate -= M.Rate * std::clamp(Share, 0.0, 1.0) * std::clamp(By * By, 0.4, 1.3) * std::sin(Rad(Bearing));
			// (a salvo that falls in with the last one's roll would build it up: held to what MostLean allows)
			const double W0 = 2.0 * Pi_ / std::max(M.Period, 1.0), Room = W0 * std::max(0.0, MostLean - std::fabs(Off));
			Rate = std::clamp(Rate, -Room, Room);
		}
	};

	/** How far back a turret's guns lie Since seconds after they fired (0 run out, 1 as far back as they go): thrown back,
	 * the fastest at first, and run out by their springs, slowing as they come home. */
	inline double BackOf(double Since, const Manner& M)
	{
		if (Since < 0.0 || Since >= M.Back + M.Out)
		{
			return 0.0;
		}
		if (Since < M.Back)
		{
			const double Left = 1.0 - Since / M.Back;
			return 1.0 - Left * Left;
		}
		const double Out = (Since - M.Back) / M.Out;
		return 1.0 - Out * Out * (3.0 - 2.0 * Out);
	}

	/** How far out along the bore a turret's blast reaches (metres), by the powder it burns (kg): as every blast's, by the cube
	 * root of its weight; 6.4 m for each, a 16-inch triple's 62 m ball from 900 kg. */
	inline double BlastReach(double PowderKg)
	{
		return 6.4 * std::cbrt(std::max(0.0, PowderKg));
	}

	// ---- The camera of the broadside's shot ----

	struct Spot
	{
		double X = 0.0, Y = 0.0; // metres, east and north
	};
	struct Other
	{
		Spot At;
		double Long = 0.0;
	};
	struct Eye
	{
		Spot At;
		double Up = 0.0;     // metres above the sea
		Spot Look;
		double LookUp = 0.0;
		double Lens = 55.0;  // degrees across the picture
	};

	/** What the shot is of: the ship, her heading (degrees clockwise from north), her length, what she fires at. */
	struct Shot
	{
		Spot At;
		double Heading = 0.0, Long = 200.0;
		Spot Target;
		double Side = 0.0; // the side the camera has taken (1 starboard, -1 port), kept while she weaves; 0: none yet
	};

	/** The target's bearing off her bow (0 ahead to 180 astern) and the side it is on (1 starboard, -1 port). One right ahead
	 * or right astern goes from side to side as she weaves: the side taken is kept until it is well over on the other. */
	inline double BearingOf(const Shot& S, double& OutSide)
	{
		constexpr double Over = 25.0;
		const double Off = std::remainder(std::atan2(S.Target.X - S.At.X, S.Target.Y - S.At.Y) * 180.0 / Pi_ - S.Heading, 360.0);
		const double Past = -Off * S.Side; // (how far it lies on the side not taken)
		if (S.Side != 0.0 && Past > 0.0 && (Past < Over || Past > 180.0 - Over))
		{
			OutSide = S.Side < 0.0 ? -1.0 : 1.0;
			return Past < Over ? 0.0 : 180.0;
		}
		OutSide = Off < 0.0 ? -1.0 : 1.0;
		return std::fabs(Off);
	}

	/** Never nearer the line of fire than this (degrees): the blast goes past the camera, not into it. */
	inline constexpr double ClearOfFire = 30.0;

	/** The camera's own bearing off her bow on the engaged side: off her bow (End 1) or her quarter (End -1), 40 degrees from
	 * her line at most, and drawn round toward her beam where she fires far ahead or astern, to stay clear of the fire. */
	inline double EyeBearing(double FireBearing, int End)
	{
		constexpr double Fine = 40.0, Aside = 75.0;
		return End >= 0 ? std::max(Fine, FireBearing - Aside) : std::min(180.0 - Fine, FireBearing + Aside);
	}

	inline Eye EyeOf(const Shot& S, int End)
	{
		double Side = 1.0;
		const double Fire = BearingOf(S, Side), Seen = EyeBearing(Fire, End);
		const double Long = std::clamp(S.Long, 60.0, 300.0);
		auto Along = [&S, Side](double Bearing, double Far) // (from her middle)
		{
			const double A = Rad(S.Heading + Side * Bearing);
			return Spot{ S.At.X + std::sin(A) * Far, S.At.Y + std::cos(A) * Far };
		};
		Eye E;
		E.At = Along(Seen, 1.42 * Long);
		// (a battleship's 22 m, a destroyer's 14: over the crests, under her masthead; never under the lookout's 14 nor over 24,
		// the heights the day's haze is worked out for, SeaDay::PlannedEyes)
		E.Up = std::max(14.0, 6.0 + 0.06 * Long);
		// (her bow, her stern, and the ends of the blast her foremost and her aftermost guns throw, all in the picture: aimed at
		// the middle of them, through a lens that takes them in with a quarter as much again for the smoke to roll in)
		const double Reach = 0.38 * Long;
		std::vector<Spot> In = { Along(0.0, 0.5 * Long), Along(180.0, 0.5 * Long) };
		for (const double From : { 0.3, -0.3 })
		{
			const Spot Gun = Along(0.0, From * Long), Way = Along(Fire, Reach);
			In.push_back({ Gun.X + Way.X - S.At.X, Gun.Y + Way.Y - S.At.Y });
		}
		const double ToHer = std::atan2(S.At.X - E.At.X, S.At.Y - E.At.Y) * 180.0 / Pi_;
		double Least = 1.0e9, Most = -1.0e9;
		for (const Spot& P : In)
		{
			const double Off = std::remainder(std::atan2(P.X - E.At.X, P.Y - E.At.Y) * 180.0 / Pi_ - ToHer, 360.0);
			Least = std::min(Least, Off);
			Most = std::max(Most, Off);
		}
		E.Lens = std::clamp(1.25 * (Most - Least), 40.0, 62.0);
		// (a little over level: her masts, and the cloud as it climbs)
		const double Way = Rad(ToHer + 0.5 * (Least + Most)), Far = 1.42 * Long;
		E.Look = Spot{ E.At.X + std::sin(Way) * Far, E.At.Y + std::cos(Way) * Far };
		E.LookUp = E.Up + Far * std::tan(Rad(3.0));
		return E;
	}

	/** Which end it stands off, 1 her bow or -1 her quarter, chosen once for the shot. The end the fire leaves clear; where
	 * both are, the one the smoke does not come down on (Drift: the smoke's way past her, the wind less her own way, metres a
	 * second), and the other where a ship stands between that one and her. */
	inline int EndOf(const Shot& S, const Spot& Drift, const std::vector<Other>& Others)
	{
		double Side = 1.0;
		const double Fire = BearingOf(S, Side);
		auto Clear = [Fire](int End) { return std::fabs(EyeBearing(Fire, End) - Fire) >= ClearOfFire; };
		auto Blocked = [&S, &Others](int End)
		{
			const Eye E = EyeOf(S, End);
			const double Dx = S.At.X - E.At.X, Dy = S.At.Y - E.At.Y, Far2 = std::max(Dx * Dx + Dy * Dy, 1.0);
			return std::any_of(Others.begin(), Others.end(), [&](const Other& O)
			{
				const double Part = std::clamp(((O.At.X - E.At.X) * Dx + (O.At.Y - E.At.Y) * Dy) / Far2, 0.0, 0.8);
				return std::hypot(O.At.X - E.At.X - Part * Dx, O.At.Y - E.At.Y - Part * Dy) < 0.5 * O.Long + 30.0;
			});
		};
		const double Ahead = Drift.X * std::sin(Rad(S.Heading)) + Drift.Y * std::cos(Rad(S.Heading));
		int End = Ahead > 0.0 ? -1 : 1; // (smoke that goes aft past her, as it nearly always does: from off her bow)
		if (!Clear(End) || (Clear(-End) && Blocked(End) && !Blocked(-End)))
		{
			End = -End;
		}
		return End;
	}
}
