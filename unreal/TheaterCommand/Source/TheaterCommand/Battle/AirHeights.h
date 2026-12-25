#pragma once

// The height a raid is drawn at (AIR-SCENE.md item 182; the row "flyHighRaid"). The rules send every raid out in the
// middle one of their three height bands, 4,500 metres, whatever flies it; the scene drew it there, under the height at
// which an engine's breath freezes, so no bomber ever trailed. Its crews flew as high as their aircraft would carry a
// load: the Eighth's B-17s bombed Germany from 24,000 to 27,000 feet. Here the heights are drawn as they were flown.
//
// Looks only: the bands, the climbs, the odds and every number the rules or the screen tell are the rules' own
// (AirShow::Group::CountAlt). Everything of a battle goes up together, by one rising curve: the ground stays the
// ground, what was above stays above, what was level stays level, so a dive is still a dive and a climb a climb.
// Engine-free.

#include <algorithm>
#include <cmath>
#include <string>

namespace AirHeights
{
	/** The rules' middle band, metres (src/battle/air/book.ts bands.alt[1]): where they start every raid. */
	constexpr double RaidBand = 4500.0;
	/** Nothing is drawn above this: about as high as the fighters of the war could still fight. */
	constexpr double Roof = 10400.0;

	/**
	 * The height by day over a target on land, metres, by the raid's bomber: 0 where the rules' own is right (the light
	 * and medium bombers, which did fly at about 4,000 to 4,500). From the record, rounded:
	 *  - the B-17 over Germany 24,000 to 27,000 feet;
	 *  - the Lancaster on Bomber Command's day raids of 1944 and 1945, 17,000 to 20,000;
	 *  - the He 111 by day in 1940, 15,000 to 18,000; the SM.79 over Malta, 16,000 to 20,000;
	 *  - the G4M over New Guinea and the Solomons 22,000 to 26,000, the G3M over China and Malaya some 21,000.
	 * A fight for the sky, with no bombers in it: 23,000 feet, where the fighters' sweeps met.
	 */
	inline double FlownAt(const std::string& Bomber)
	{
		if (Bomber == "B17") return 7900.0;
		if (Bomber == "Lancaster") return 5900.0;
		if (Bomber == "He111") return 5200.0;
		if (Bomber == "SM79") return 5400.0;
		if (Bomber == "Betty" || Bomber == "G4M") return 7300.0;
		if (Bomber == "Nell" || Bomber == "G3M") return 6400.0;
		return 0.0;
	}
	constexpr double SweepAt = 7000.0;

	struct Raise
	{
		double Raid = 0.0;  // where the rules' middle band is drawn (0: every height as the rules have it)
		double Above = 1.0; // and the metres above it, for each of the rules'
		bool Is() const { return Raid > 0.0; }
		double Of(double Alt) const
		{
			if (!Is() || !(Alt > 0.0)) return Alt;
			return Alt <= RaidBand ? Alt * (Raid / RaidBand) : std::min(Roof, Raid + (Alt - RaidBand) * Above);
		}
		/** How many times as long a bomb falls from there, near enough: the clock over the fall runs so much quicker
		 * (AirDesk::BombEye::SetFar), so that the fall is watched as long as it was from the rules' height. */
		double FallsLonger() const { return Is() ? std::sqrt(Raid / RaidBand) : 1.0; }
	};

	/** For a battle: its place's kind (AirFeed::Sky::PlaceKind), by day, and the raider's bomber. A strike on ships and a
	 * raid on troops keep the rules' heights: those went in lower, and the rules draw a strike's own. */
	inline Raise For(const std::string& Kind, bool bNight, const std::string& Bomber)
	{
		Raise R;
		if (bNight) return R;
		const double Raid = Kind == "bomb" ? FlownAt(Bomber) : Kind == "superiority" ? SweepAt : 0.0;
		if (Raid < RaidBand + 300.0) return R;
		R.Raid = Raid;
		// (the high band, 2,700 m over the raid, comes as near under the roof as it has room for)
		R.Above = std::clamp((Roof - 400.0 - Raid) / 2700.0, 0.5, 1.0);
		return R;
	}
}
