#pragma once

// The height a raid is drawn at (AIR-SCENE.md item 182; the row "flyHighRaid"). The rules send every raid out in the
// middle one of their three height bands, 4,500 metres, whatever flies it; the scene drew it there, under the height at
// which an engine's breath freezes, so no bomber ever trailed. Its crews flew as high as their aircraft would carry a
// load: the Eighth's B-17s bombed Germany from 24,000 to 27,000 feet. Here the heights are drawn as they were flown.
//
// Looks only: the bands, the climbs, the odds and every number the rules or the screen tell are the rules' own
// (AirShow::Group::CountAlt). Everything of a battle goes up together, by one rising curve: the ground stays the
// ground, what was above stays above, what was level stays level, so a dive is still a dive and a climb a climb.
//
// And not every raid flew so high, nor trailed (the owner, 25 December 2026, of the vapor trails: "dont always have them
// on, only a high level missions or some groups of bombers higher than others"): each raid is one of three kinds, the
// same one every time the same battle is opened (Level).
// Engine-free.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace AirHeights
{
	/** The rules' middle band, metres (src/battle/air/book.ts bands.alt[1]): where they start every raid. */
	constexpr double RaidBand = 4500.0;
	/** Nothing is drawn above this: about as high as the fighters of the war could still fight. */
	constexpr double Roof = 10400.0;

	/**
	 * The height of a high mission by day over a target on land, metres, by the raid's bomber: 0 where the rules' own is right (the light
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

	/** What kind of raid it is, for its height and its trails. */
	enum class Level
	{
		Rules,    // (the row off) the rules' heights, and trails wherever the day's height for them is passed
		Ordinary, // half as far over the rules' band as such bombers could, in dry air: nobody trails
		Mixed,    // at its real height just under the air that keeps a trail, its high squadrons flying up in it
		High      // at its real height, the whole raid in that air
	};
	/** Of the raids that fly high enough for the day's trails, how many are high missions, and how many mixed ones. */
	constexpr double HighShare = 0.25, MixedShare = 0.30;
	/** A mixed raid's high squadrons fly so much farther over its lead (metres, 1,000 feet: the 54 bombers of a combat
	 * wing were spread over some 3,000 from its high group to its low one), and the air that keeps their trails begins
	 * so far over him. */
	constexpr double StepUpM = 300.0, MixedFloorM = 120.0;
	/** A trail is whole so far over the height where trails begin; in a mixed raid's sharper layer, so far. */
	constexpr double TrailFullM = 600.0, MixedFullM = 120.0;
	/** A high mission flies at least so far over the day's trail height, or its trails would hardly be seen. */
	constexpr double TrailRoomM = 200.0;

	struct Raise
	{
		double Raid = 0.0;  // where the rules' middle band is drawn (0: every height as the rules have it)
		double Above = 1.0; // and the metres above it, for each of the rules'
		Level Kind = Level::Rules;
		double StepUp = 0.0; // metres its high squadrons fly over their places in the box (AirShow::Group::StepUp)
		double Floor = 0.0;  // where its trails begin (0: none that day); not read for Level::Rules
		bool Is() const { return Raid > 0.0; }
		double Of(double Alt) const
		{
			if (!Is() || !(Alt > 0.0)) return Alt;
			return Alt <= RaidBand ? Alt * (Raid / RaidBand) : std::min(Roof, Raid + (Alt - RaidBand) * Above);
		}
		/** Where trails begin over this battle, metres, of the day's height for them (AirFeed::TrailHeight); 0: none. */
		double TrailFrom(double Day) const { return Kind == Level::Rules ? Day : Floor; }
		/** And how far over that they are whole. */
		double TrailWhole() const { return Kind == Level::Mixed ? MixedFullM : TrailFullM; }
		/** How many times as long a bomb falls from there, near enough: the clock over the fall runs so much quicker
		 * (AirDesk::BombEye::SetFar), so that the fall is watched as long as it was from the rules' height. */
		double FallsLonger() const { return Is() ? std::sqrt(Raid / RaidBand) : 1.0; }
	};

	/** A battle's own number, 0 to 1, of what it is called: the same for the same battle, no other dice. */
	inline double NumberOf(const std::string& Named)
	{
		uint64_t N = 1469598103934665603ull;
		for (const char Ch : Named)
		{
			N ^= static_cast<unsigned char>(Ch);
			N *= 1099511628211ull;
		}
		// (stirred once more: two names a letter apart lie near each other in it otherwise)
		N ^= N >> 33;
		N *= 0xff51afd7ed558ccdull;
		N ^= N >> 33;
		return static_cast<double>(N >> 11) / 9007199254740992.0;
	}

	/**
	 * For a battle: its place's kind (AirFeed::Sky::PlaceKind), by day, the raider's bomber, the day's trail height and the
	 * battle's own number (NumberOf). A strike on ships and a raid on troops keep the rules' heights: those went in lower,
	 * and the rules draw a strike's own. The day's height is kept to: where it is over the raid no raid is a high one, so
	 * none trails in a warm sky. Asked says the kind outright (a development word, for a picture of each), with the air to
	 * go with it.
	 */
	inline Raise For(const std::string& Kind, bool bNight, const std::string& Bomber, double DayTrail, double Number, Level Asked = Level::Rules)
	{
		Raise R;
		R.Kind = Level::Ordinary;
		if (bNight) return R;
		const double Raid = Kind == "bomb" ? FlownAt(Bomber) : Kind == "superiority" ? SweepAt : 0.0;
		if (Raid < RaidBand + 300.0) return R;
		const bool bBox = Kind == "bomb"; // (a sweep of fighters has no high squadrons of bombers)
		const bool bCold = DayTrail > 0.0 && Raid >= DayTrail + TrailRoomM, bColdOver = DayTrail > 0.0 && Raid + MixedFloorM >= DayTrail;
		if (Asked != Level::Rules) R.Kind = Asked;
		else if (Number < HighShare) R.Kind = bCold ? Level::High : Level::Ordinary;
		else if (Number < HighShare + MixedShare && bBox) R.Kind = bColdOver ? Level::Mixed : Level::Ordinary;
		if (R.Kind == Level::Mixed)
		{
			R.StepUp = StepUpM;
			R.Floor = Raid + MixedFloorM;
		}
		else if (R.Kind == Level::High)
		{
			R.Floor = bCold ? DayTrail : Raid - TrailFullM; // (the second only where it was asked for)
		}
		R.Raid = R.Kind == Level::Ordinary ? RaidBand + 0.5 * (Raid - RaidBand) : Raid;
		// (the high band, 2,700 m over the raid, comes as near under the roof as it has room for)
		R.Above = std::clamp((Roof - 400.0 - R.Raid) / 2700.0, 0.5, 1.0);
		return R;
	}
}
