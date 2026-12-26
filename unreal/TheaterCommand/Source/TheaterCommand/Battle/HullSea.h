#pragma once

#include "Battle/FleetWake.h"

#include <cstdint>
#include <map>
#include <vector>

/**
 * THE SEA AGAINST A SHIP (the row "hullsea"; the owner, 25 December 2026: "Make the waves dynamic hitting the hull", "So it
 * just isn't gliding"), in plain C++20 with no engine (Tools/hull_sea tests it, Tools/fleet_sea draws it).
 *
 * Until now each ship swung by a table of her size and the wind, with no wave under her that matched, and the water met her side
 * in a straight line. Here she is carried by the waves that are there: at some places down both her sides the height of the sea
 * is asked for, and what those lift her by, tilt her by and lean her by is what she goes after, as a heavy body on a spring that
 * the water damps. So a long swell takes her up and down, a short chop only runs along her, a head sea makes her pitch and a
 * beam sea roll, and no two ships move alike.
 *
 * What is left over between the sea and her is what one sees at her side. Where the water comes up her plating fast it is thrown
 * up as a white sheet, falls back, and runs off in streaks (Side::Climb, White, Wet); it stands heaped against the side the
 * waves come to and is low in her lee (Up); it leaves foam that drifts aft as she goes on (Fresh, Old). And each time a wave
 * strikes hard enough to throw water about, a Hit says where and how hard, for the spray (Battle/FleetSpray).
 *
 * Looks only: nothing the battle decides reads any of it (SeaShow's Rider changes only what the scene is told).
 *
 * Places are the board's: metres, X east, Y north, Z up from the still sea; headings radians clockwise from north. Along her,
 * metres aft of where her stem meets the water. Hand 0 is her port side, 1 her starboard. Numbers: [P] published, [SHOW] the
 * show's own, [EST] chosen by eye on the cloud's pictures and films.
 */
namespace HullSea
{
	/** The height of the sea at a place, without what the ships do to it. */
	class Water
	{
	public:
		virtual ~Water() = default;
		virtual double At(double X, double Y) const = 0;
	};

	/**
	 * Waves for the stage's own sea, which is drawn level: a handful of long ones, summed. They carry the ships and wash against
	 * their sides; the open water between shows none of them.
	 */
	class Swells final : public Water
	{
	public:
		/** Wind in metres a second, Toward the way it blows (radians from east toward north). */
		void Begin(double Wind, double Toward, uint64_t Seed);
		void SetTime(double T);
		double At(double X, double Y) const override;
		double Significant() const { return Hs; }

	private:
		struct Wave
		{
			double Kx, Ky, W, Tall, Phase, Now;
		};
		std::vector<Wave> All;
		double Hs = 0.0;
	};

	/** [EST] The least swell of the open sea, for a sea these ships ride: from trough to crest of the highest third (metres), and
	 * how long it is. In a light wind the wind's own waves are too small to move a destroyer; an ocean is never without swell. */
	inline constexpr double LeastSwell = 1.25, SwellLong = 125.0;

	/** What the show says of a ship this moment, and how she would ride by its table. */
	struct Ask
	{
		int Key = 0;
		double X = 0.0, Y = 0.0, Heading = 0.0, Speed = 0.0;
		double Long = 110.0, Beam = 11.0;
		double Rake = -1.0;                       // how far behind the tip of her deck her stem meets the water (metres; below 0 not told)
		double RollT = 9.0, PitchT = 5.5;         // [SHOW] her own periods (seconds)
		double RollMost = 4.0, PitchMost = 2.0;   // [SHOW] what the table gives her in this sea, either way (degrees)
		double TurnHeel = 0.0;                    // her lean in a turn (degrees)
		double Made = 1.0;                        // how much wake she makes, 0 to 1 (FleetWake::Ship's)
		bool bSide = true;                        // the water at her side is wanted (none for a ship that lies lost)
		double Shows = 1.0;                       // how much of it is told, 0 to 1 (it goes from a ship that is lost)
		bool bLost = false;                       // she is going down
		double MoreHeel = 0.0, MorePitch = 0.0, MoreHeave = 0.0; // what else she is drawn leaning by (a list, a hit's rocking), as Ride has them
	};
	/** Fills in how a ship of her length rides (the periods and the most of her roll and pitch: SeaShow's table, the art director's)
	 * in waves so high (metres, the highest third from trough to crest). */
	void Usual(Ask& Her, double Significant);

	/** How she lies: degrees and metres, as SeaShow::ShipOut has them (heel to starboard, bow up, and up, positive). */
	struct Ride
	{
		double Heel = 0.0, Pitch = 0.0, Heave = 0.0;
	};

	/** Places down a side, from her stem to her stern. */
	inline constexpr int Places = FleetWake::SidePlaces;
	/** One side of her, at each place: metres over her own still waterline where not said otherwise. */
	struct Side
	{
		float Off[Places] = {};   // how high the sea off her side is (metres over the still sea)
		float Sea[Places] = {};   // where the water stands on her plating
		float Lies[Places] = {};  // where the sea that is drawn stands there (today's level sea goes on lying still)
		float Rises[Places] = {}; // how fast it climbs there (metres a second)
		float Up[Places] = {};    // how much higher it stands at her side than the sea off it (metres: heaped, or drawn down)
		float Climb[Places] = {}; // the top of the white sheet it threw up (never under Sea)
		float Speed[Places] = {}; // how fast that top goes (metres a second, up positive)
		float White[Places] = {}; // how white that sheet is, 0 to 1
		float Wet[Places] = {};   // how far up she is wet
		float Fresh[Places] = {}; // foam on the sea beside her there: new
		float Old[Places] = {};   // and old, drifting aft
		float Met[Places] = {};   // where the water would stand without what her bows push aside
		float Own[Places] = {};   // how high the wave she makes herself stands there, in sight from beside her (metres)
		float Rests[Places] = {}; // seconds until a wave can strike there again
	};
	/** A wave that struck her: where on her plating, which way is out, how hard (0 to 1), and how fast the water went up (metres a
	 * second). Along: metres aft of her stem. */
	struct Hit
	{
		int Key = 0, Hand = 0;
		double T = 0.0, X = 0.0, Y = 0.0, Z = 0.0, OutX = 1.0, OutY = 0.0, Along = 0.0, Strength = 0.0, Rise = 0.0;
	};

	/** One ship and the sea about her. */
	struct Ship
	{
		Ask Now;
		Ride Lies;           // how she lies
		Ride Swings, Moves;  // where the sea has swung her to before her limits, and how fast that goes (a second)
		double Stem = 0.0, Waterline = 100.0; // her stem ahead of her middle, and how long she is at the water (metres)
		double Turning = 0.0; // her lean in a turn, come to over a few seconds (degrees)
		int Fresh = 0;       // for how many more frames she lies just as the sea has her (after a jump in time, or a new sea)
		double AtStem = 0.0; // how high the sea stands at her stem (metres over the still sea)
		double Sits = 0.0; // how much the deeper she lies, so that her red bottom stays under a sea that is drawn level (metres)
		double T = -1.0;     // when she was last moved
		double Ran = 0.0;    // how far she has come since (metres)
		double OwnFor = -99.0; // the speed her own wave was last worked out for
		bool bNear = false;  // the water at her side is worked out (else only her ride)
		bool bLevel = false; // the sea about her is drawn level: what stands at her side is foam on it, no wave
		Side Sides[2];
		/** Whether her side has anything to draw. */
		bool Any() const { return bNear; }
	};

	class Fleet
	{
	public:
		/** The sea they ride: kept by the caller for as long as this. Toward: the way its waves run, radians from east toward
		 * north. */
		void Begin(const Water* Of, double Toward);
		/** Once a frame, before the ships are moved. bDrawn: whether these waves are the ones seen (where the sea is drawn level, a
		 * ship must not come too far out of that). The eye, for which ships' sides are worked out: the nearest NearMost within
		 * NearFar metres (LookAt first, whatever its distance; -1 none). */
		void Look(bool bDrawn, double EyeX, double EyeY, int LookAt);
		/** Moves her to time T and says how she lies. */
		Ride Move(double T, const Ask& Her);
		/** The ships whose sides are worked out, the nearest first. */
		const std::vector<int>& Sided() const { return Near; }
		/** As she was last moved; none for a ship not known. */
		const Ship* Of(int Key) const;
		/** The hits since the last time this was asked. */
		void TakeHits(std::vector<Hit>& Out);
		/** A ship that is gone. */
		void Drop(int Key) { Ships.erase(Key); }
		void Clear();
		static constexpr int NearMost = 6;
		static constexpr double NearFar = 1400.0;

	private:
		const Water* Sea = nullptr;
		double WayX = 1.0, WayY = 0.0;
		bool bSeen = true;
		std::map<int, Ship> Ships;
		std::vector<int> Near;
		std::vector<Hit> Hits;
		void Wash(Ship& Of, const float (&Sea2)[2][Places], double Dt);
	};

	/** What the wakes are told of her sides (FleetWake::Ship's Wash): none while they are not worked out. bDrawn as Fleet::Begin's:
	 * on a sea drawn level a whole wave has to be raised at her side, on one with waves of its own only what is heaped there. */
	void Tell(const Ship* Of, bool bDrawn, FleetWake::Ship& Out);

	/** A value of a side between two places: Along metres aft of her stem, on a waterline Waterline long. */
	float Read(const float (&Of)[Places], double Along, double Waterline);
}
