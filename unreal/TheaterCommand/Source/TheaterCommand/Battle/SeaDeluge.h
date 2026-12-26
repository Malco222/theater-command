#pragma once

// Where the water of a shell that misses comes down on a ship (release 2, with the row "seafling": the water a miss flings
// out on every side, TheaterFx::Battle::SetFilmFling). A column close beside her falls partly over her: it breaks on her
// deck and her gun houses a few seconds after the shell went in, by when she has steamed on through it. Looks only: the
// battle's rules know nothing of it. Engine-free: the scene (SeaBattle.cpp) lays each fall on her deck with
// FBattleEffects::WaterAboard, and Tools/sea_splash/sea_splash_test.cpp holds it in the cloud.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace SeaDeluge
{
	/** How high the column of a row of SeaSplashRows goes, metres: the middle of its crown_m (battle-fx-sea-splashes.json).
	 * 0 for a row whose water is too little to reach a deck. */
	inline double HighOf(const std::string& Row)
	{
		return Row == "sea_heavy18" ? 75.0 : Row == "sea_heavy" ? 65.0 : Row == "sea_heavy11" ? 47.5 : Row == "sea_bomb250" ? 39.0 : Row == "sea_medium" ? 36.0 : Row == "sea_light" ? 20.0 : 0.0;
	}

	/** A ship as she lies when the shell goes in: her middle on the show's ground (metres), her heading (radians,
	 * clockwise from the board's north, +Y, as the show gives it), her speed (metres a second), her length and beam. */
	struct Ship
	{
		double X = 0.0, Y = 0.0, Heading = 0.0, Speed = 0.0, Long = 150.0, Beam = 15.0;
	};

	/** One fall of water aboard: the place on her that it strikes, given where that place is now (it goes on with her until
	 * then), seconds from now, and how high it splashes up off her deck. */
	struct Fall
	{
		double X = 0.0, Y = 0.0, After = 0.0, High = 0.0;

		/** How wide it stands on her, metres (the thick of its picture; its outer drops fly past her): that much of her deck
		 * has to be under it, or its foot hangs in the air (AAirStage::DeckUnder). */
		double Across() const { return 1.5 * High; }
	};

	/** Whether a column at (X, Y) stands beside her, or will as she steams on: Out, the way out from the side of her it stands
	 * off (level, a unit long), and Clear, how far its foot is from her plates, metres (0: against them). A column's picture
	 * is a sheet that turns to the eye, so to an eye that looks along her its near half would stand inside her, cut by her
	 * plates at a ruled line; told this, the kit moves it out (TheaterFx::Battle::StandsBeside). */
	inline bool Beside(double X, double Y, double High, const Ship& Her, double& OutX, double& OutY, double& Clear)
	{
		const double Cos = std::cos(Her.Heading), Sin = std::sin(Her.Heading);
		const double Along = (X - Her.X) * Sin + (Y - Her.Y) * Cos, Across = (X - Her.X) * Cos - (Y - Her.Y) * Sin; // (plus: off her starboard side)
		const double Off = std::fabs(Across) - 0.5 * Her.Beam, Lasts = 1.5 * std::sqrt(std::max(High, 0.0)); // (seconds it stands, about)
		if (!(High > 0.0) || !(Her.Long > 0.0) || !(Off < 0.5 * High) || !(Along < 0.5 * Her.Long + std::max(Her.Speed, 0.0) * Lasts) || !(Along > -0.5 * Her.Long))
		{
			return false;
		}
		const double Side = Across < 0.0 ? -1.0 : 1.0;
		OutX = Side * Cos;
		OutY = -Side * Sin;
		Clear = std::max(Off, 0.0);
		return true;
	}

	/** How far from its foot a column High metres high still flings water worth drawing. */
	inline double ReachOf(double High) { return 0.7 * High; }

	/** The falls of a column at (X, Y) on one ship: none where it is out of reach, else two to six, the nearer it stood the
	 * more and the higher, those on her near side first. The same Seed gives the same falls. */
	inline std::vector<Fall> Over(double X, double Y, double High, const Ship& Her, uint64_t Seed)
	{
		std::vector<Fall> Falls;
		const double Reach = ReachOf(High), Cos = std::cos(Her.Heading), Sin = std::sin(Her.Heading);
		const double Along = (X - Her.X) * Sin + (Y - Her.Y) * Cos, Across = (X - Her.X) * Cos - (Y - Her.Y) * Sin; // (plus: off her starboard side)
		const double Off = std::max(0.0, std::fabs(Across) - 0.5 * Her.Beam), Past = std::max(0.0, std::fabs(Along) - 0.5 * Her.Long);
		const double Gap = std::sqrt(Off * Off + Past * Past);
		if (!(High > 0.0) || !(Her.Long > 0.0) || !(Gap < Reach))
		{
			return Falls;
		}
		uint64_t State = Seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull;
		auto U = [&State](double A, double B)
		{
			State ^= State >> 30;
			State *= 0xBF58476D1CE4E5B9ull;
			State ^= State >> 27;
			State += 0x9E3779B97F4A7C15ull;
			return A + (B - A) * (static_cast<double>((State ^ (State >> 31)) >> 11) / 9007199254740992.0);
		};
		const double Near = 1.0 - Gap / Reach, Side = Across < 0.0 ? -1.0 : 1.0;
		const int Count = 2 + static_cast<int>(Near * 4.0 + U(0.0, 0.99));
		const double Falling = std::sqrt(High / 40.0); // (a 40 m column's water is down again in 2 to 4 s, a higher one's later)
		for (int I = 0; I < Count; ++I)
		{
			const double Inboard = (I + U(0.1, 0.9)) / Count;
			const double After = Falling * (1.7 + 2.0 * Inboard + U(-0.25, 0.25));
			// (how far in over her it falls: at the most what the reach has left, and never past her other side)
			const double In = std::min(Reach - Gap, 0.9 * Her.Beam) * Inboard;
			const double Spread = U(-0.5, 0.5) * Reach;
			const double At = std::clamp(Along + Spread, -0.5 * Her.Long, 0.5 * Her.Long) - Her.Speed * After;
			const double Aside = Side * (0.5 * Her.Beam - 0.05 * Her.Beam - In);
			const double Up = High * U(0.08, 0.15) * (0.6 + 0.5 * Near);
			if (std::fabs(At) > 0.5 * Her.Long)
			{
				continue; // (she is past it by then)
			}
			Fall F;
			F.X = Her.X + At * Sin + Aside * Cos;
			F.Y = Her.Y + At * Cos - Aside * Sin;
			F.After = After;
			F.High = Up;
			Falls.push_back(F);
		}
		return Falls;
	}
}
