#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

/**
 * How a ship moves when she is struck, and how she rides the sea while she is not (AIR-SCENE.md item 171).
 *
 * The owner, 25 December 2026: "if a boat gets hit shouldnt it rock a bit or a lot?" In the air battles a carrier took a
 * torpedo as a pier does: the column stood up beside her and she never stirred. Here each strike sets her moving as it
 * would a real ship, by her own weight: a torpedo lifts her side, so she lurches away from it, comes back over a slow roll
 * and rolls on, less each time; a hit forward throws her bow up; and every blow shakes her from end to end for a few
 * seconds, a destroyer fast and hard, a carrier slow and a little. A bomb on a deck hardly rolls a big ship, but it shakes
 * her. What her flooding does to her afterwards, her list and her trim, is her looks' (Battle/Fates), and lies under this.
 *
 * Worked out afresh from the blows and the time asked for, with nothing kept from frame to frame: a clock that stands, runs
 * fast or runs back shows the ship that belongs to it. Degrees and metres. As AAirStage lays a ship: a list plus lowers her
 * model's +Y side, a trim plus puts her bow down, and a place along her is a share of her length, minus toward her bow.
 *
 * Engine-free: Tools/air_show/air_ship_rock_test.cpp.
 */
namespace ShipRock
{
	/** What struck her. */
	enum class Blow : uint8_t
	{
		Torpedo,  // in her side under the water
		Bomb,     // a dive bomber's, on or in her deck (250 kg)
		HeavyBomb, // a level bomber's (500 kg and more)
		Near,     // a bomb in the sea close beside her
		Boom,     // her own petrol or bombs going up on her deck
		Magazine, // the end of her
		HeavyShell,  // a battleship's shell (the sea battles': 280 mm and up)
		MediumShell, // a cruiser's
		LightShell,  // a destroyer's
		Count
	};

	/** The blow a scene's word for a hit names ("torpedo", "dive", "shell_heavy", ...): any other word, a level bomber's bomb. */
	inline Blow BlowOf(const std::string& Strike)
	{
		return Strike == "torpedo" ? Blow::Torpedo : Strike == "dive" ? Blow::Bomb : Strike == "shell_heavy" ? Blow::HeavyShell
			: Strike == "shell_medium" ? Blow::MediumShell : Strike == "shell_light" ? Blow::LightShell : Blow::HeavyBomb;
	}

	/** The ship, metres. */
	struct Body
	{
		double Long = 100.0, Beam = 12.0;
		bool bAtSea = true; // false in harbour, where no swell runs
		int32_t Id = 0;     // no two ships keep time with one another
	};

	/** One blow she took. */
	struct Strike
	{
		double At = 0.0;    // the battle's clock, seconds
		Blow What = Blow::Bomb;
		double Side = 1.0;  // the side it came from: +1 her model's +Y side, -1 the other, 0 neither
		double Along = 0.0; // where along her, a share of her length: minus toward her bow
		double Share = 1.0; // how much of a whole blow it is
	};

	/** How she lies: on top of her list and her trim. */
	struct Lean
	{
		double List = 0.0, Trim = 0.0; // degrees
		double Heave = 0.0;            // metres up
	};

	/** What a blow does to a ship of 26,000 tons, a fleet carrier of 1942, and how its share falls as she is heavier. */
	struct Measure
	{
		double Roll, Pitch;  // degrees, at the top of the first swing (Pitch: for a blow at her very bow or stern)
		double Heave;        // metres
		double Shudder;      // metres her bow and stern shake at first
	};

	inline const Measure& Of(Blow What)
	{
		static const Measure All[static_cast<int>(Blow::Count)] = {
			{ 3.9, 0.9, 0.5, 0.42 },   // Torpedo
			{ 0.8, 0.35, -0.12, 0.2 }, // Bomb
			{ 1.2, 0.5, -0.18, 0.3 },  // HeavyBomb
			{ 1.1, 0.4, 0.2, 0.22 },   // Near
			{ 0.45, 0.25, -0.08, 0.14 }, // Boom
			{ 5.0, 2.4, 1.4, 0.55 },   // Magazine
			// (a shell pushes her the way it was going, and little: a ton of steel at 500 m a second rolls a ship of 26,000 tons
			// a sixth of a degree, one of 2,000 four and a half. Drawn stronger than that on a great ship, or nobody would see
			// that she was struck, and weaker on a small one, whose thin sides it goes through)
			{ 0.95, 0.35, -0.08, 0.34 }, // HeavyShell
			{ 0.32, 0.14, -0.03, 0.16 }, // MediumShell
			{ 0.08, 0.04, 0.0, 0.05 },   // LightShell
		};
		return All[static_cast<int>(What)];
	}

	/** About what she weighs, tons, from her length and her beam (warships of the war: 0.17 of length by beam squared). A
	 * carrier's flight deck is wider than her hull is on the water, so no more than a hull of her length would have. */
	inline double Tons(const Body& Ship)
	{
		const double Wide = std::min(Ship.Beam, 0.115 * Ship.Long + 1.0);
		return std::max(300.0, 0.17 * Ship.Long * Wide * Wide);
	}

	/** Seconds she takes to roll over and back: a destroyer about 8, a carrier or a battleship 14 or so. */
	inline double RollSeconds(const Body& Ship) { return std::clamp(4.5 + 0.32 * Ship.Beam, 6.5, 15.0); }

	/** And to pitch or to heave. */
	inline double PitchSeconds(const Body& Ship) { return std::clamp(2.6 + 0.017 * Ship.Long, 3.4, 7.5); }

	/** The most she rolls from blows, however many come together: a carrier about 7 degrees, a destroyer 14. */
	inline double MostRoll(const Body& Ship) { return std::clamp(7.0 * std::pow(26000.0 / Tons(Ship), 0.28), 5.0, 15.0); }

	/** A blow is forgotten this many seconds after it (it has died away long before). */
	inline constexpr double Forgotten = 75.0;

	/** The swing a push leaves her in: nothing at first, its height 1 a quarter of a period on, back through nothing, over to the
	 * other side, and so on, less each time. Damp: the share of critical damping. */
	inline double Swing(double Since, double Period, double Damp)
	{
		if (Since <= 0.0)
		{
			return 0.0;
		}
		const double W = 2.0 * 3.14159265358979323846 / std::max(Period, 0.1);
		// (made to reach 1 at the top of its first swing, whatever its damping)
		const double Top = std::atan2(1.0, Damp), Height = std::exp(-Damp * Top) * std::sin(Top);
		return std::exp(-Damp * W * Since) * std::sin(W * Since) / Height;
	}

	/** Her ride on the open sea at Now: slow, never the same twice, less the heavier she is. */
	inline Lean Ride(const Body& Ship, double Now)
	{
		Lean Out;
		if (!Ship.bAtSea)
		{
			return Out;
		}
		const double Light = 26000.0 / Tons(Ship);
		const double Roll = std::clamp(0.75 * std::pow(Light, 0.38), 0.5, 2.6), Pitch = std::clamp(0.2 * std::pow(Light, 0.55), 0.12, 0.9), Heave = std::clamp(0.22 * std::pow(Light, 0.35), 0.15, 0.6);
		const double Turn = 2.0 * 3.14159265358979323846;
		const auto Phase = [&](double K) { const double V = Ship.Id * 0.6180339887 + K; return Turn * (V - std::floor(V)); };
		const auto Wave = [&](double Seconds, double K) { return std::sin(Turn * Now / Seconds + Phase(K)); };
		const double Tr = RollSeconds(Ship), Tp = PitchSeconds(Ship);
		// (two long swells that beat against one another, so she rolls deep for a while and then hardly)
		Out.List = Roll * (0.6 * Wave(Tr, 0.11) + 0.4 * Wave(1.23 * Tr, 0.37));
		Out.Trim = Pitch * (0.6 * Wave(1.35 * Tp, 0.53) + 0.4 * Wave(1.71 * Tp, 0.79));
		Out.Heave = Heave * (0.6 * Wave(1.35 * Tp, 0.78) + 0.4 * Wave(1.9 * Tp, 0.05));
		return Out;
	}

	/** One blow's part in how she lies at Now. */
	inline Lean After(const Body& Ship, const Strike& Hit, double Now)
	{
		Lean Out;
		const double Since = Now - Hit.At;
		if (!(Since > 0.0) || Since > Forgotten)
		{
			return Out;
		}
		const Measure& M = Of(Hit.What);
		const double Light = 26000.0 / Tons(Ship);
		const double Share = std::clamp(Hit.Share, 0.0, 3.0), Along = std::clamp(2.0 * Hit.Along, -1.0, 1.0);
		const double Side = Hit.Side > 0.0 ? 1.0 : Hit.Side < 0.0 ? -1.0 : 0.0;
		// (under the water it lifts the side it struck: she lurches away from it. On her deck it bears that side down. A shell
		// comes in from that side over her waterline, and pushes her over away from it)
		const bool bShell = Hit.What == Blow::HeavyShell || Hit.What == Blow::MediumShell || Hit.What == Blow::LightShell;
		const bool bLifts = Hit.What == Blow::Torpedo || Hit.What == Blow::Near || Hit.What == Blow::Magazine || bShell;
		const double Tr = RollSeconds(Ship), Tp = PitchSeconds(Ship);
		Out.List = (bLifts ? -Side : Side) * Share * M.Roll * std::pow(Light, 0.36) * Swing(Since, Tr, 0.11);
		Out.Trim = (bLifts ? 1.0 : -1.0) * Along * Share * M.Pitch * std::pow(Light, 0.45) * Swing(Since, Tp, 0.2);
		Out.Heave = Share * std::clamp(M.Heave * std::pow(Light, 0.3), -0.8, 1.6) * Swing(Since, 1.1 * Tp, 0.28);
		// The shake: her whole hull whips like a struck bar, bow and stern together, and dies away in a few seconds.
		const double Shakes = std::clamp(260.0 / Ship.Long, 0.9, 2.4), Whip = Share * M.Shudder * std::exp(-Since / 1.2) * std::min(1.0, Since / 0.04);
		const double W = 2.0 * 3.14159265358979323846 * Shakes;
		const double AtBow = std::atan(Whip / (0.5 * Ship.Long)) * 180.0 / 3.14159265358979323846;
		Out.Trim += AtBow * std::sin(W * Since);
		Out.List += std::min(1.6 * AtBow, 0.9) * std::sin(1.37 * W * Since);
		Out.Heave += 0.35 * Whip * std::sin(0.83 * W * Since);
		return Out;
	}

	/** A sum of blows held under Most: small ones as they are, many together never past it. */
	inline double Held(double Sum, double Most) { return Most * std::tanh(Sum / Most); }

	/** The blows a ship has taken lately. */
	class Rock
	{
	public:
		void Take(const Strike& Hit)
		{
			// (a clock run back: what was struck after now has not been yet)
			Hits.erase(std::remove_if(Hits.begin(), Hits.end(), [&](const Strike& H) { return H.At > Hit.At + 1.0 || Hit.At - H.At > Forgotten; }), Hits.end());
			if (Hits.size() >= Most)
			{
				// (the one she feels least by now, never the oldest whatever it was: in a long gun action a torpedo's roll would
				// have ended at once under a dozen near misses)
				const auto Left = [&Hit](const Strike& H) { return H.Share * Of(H.What).Roll * std::exp(-0.07 * (Hit.At - H.At)); };
				Hits.erase(std::min_element(Hits.begin(), Hits.end(), [&Left](const Strike& A, const Strike& B) { return Left(A) < Left(B); }));
			}
			Hits.push_back(Hit);
		}

		void Reset() { Hits.clear(); }

		/** Is she still moving from a blow. */
		bool Moving(double Now) const
		{
			return std::any_of(Hits.begin(), Hits.end(), [Now](const Strike& H) { return Now > H.At && Now - H.At < Forgotten; });
		}

		/** How she lies at Now: her ride on the sea (SeaShare of it: less as she settles or burns) and every blow. */
		Lean Lies(const Body& Ship, double Now, double SeaShare = 1.0) const
		{
			Lean Blows;
			for (const Strike& H : Hits)
			{
				const Lean One = After(Ship, H, Now);
				Blows.List += One.List;
				Blows.Trim += One.Trim;
				Blows.Heave += One.Heave;
			}
			const Lean Sea = Ride(Ship, Now);
			const double Rolls = MostRoll(Ship);
			Lean Out;
			Out.List = Held(Blows.List, Rolls) + SeaShare * Sea.List;
			Out.Trim = Held(Blows.Trim, 0.3 * Rolls) + SeaShare * Sea.Trim;
			Out.Heave = Held(Blows.Heave, 2.0) + SeaShare * Sea.Heave;
			return Out;
		}

		static constexpr size_t Most = 12;

	private:
		std::vector<Strike> Hits;
	};

	/** How far the most moved point of her goes from one lie to another, metres: what decides whether anyone could see it. */
	inline double Apart(const Body& Ship, const Lean& A, const Lean& B)
	{
		const double Radians = 3.14159265358979323846 / 180.0;
		return std::fabs(A.List - B.List) * Radians * 0.5 * Ship.Beam + std::fabs(A.Trim - B.Trim) * Radians * 0.5 * Ship.Long + std::fabs(A.Heave - B.Heave);
	}
}
