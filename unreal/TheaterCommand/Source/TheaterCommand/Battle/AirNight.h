#pragma once

#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace AirSky
{
	struct Field;
}

/**
 * A RAID BY NIGHT, its looks (AIR-SCENE.md item 200, the row flyNight; Brian, 25 December 2026, "keep going" to the idea
 * "Fly the night raid": "searchlights sweeping, colored target flares falling, bombers seen as black shapes against the
 * burning city"). Engine-free, held to its brief by Tools/air_show/air_night_test.cpp; Battle/AirBattleNight.cpp lays what
 * it says, and the cloud's test pictures are drawn from the same lists.
 *
 * What it knows comes from the battle: how many lamps the target has and the moon (the ticket's place.dark), the target
 * flares as they fall (the view's night), which group the searchlights hold (Group::Dark::Lit), the aircraft where the
 * flight core has them, and each bomb as it lands. All the rest is looks: nothing the rules count reads any of it.
 *
 *  - The searchlights: a battery of four for each lamp of the ticket's, round the target and mostly on the raid's way in.
 *    They sweep. When the rules say a group is held, the battery's bluish master lamp snaps to one bomber of it and the
 *    others swing over to make the cone; they stay on her, and on her way down if she is shot out of it. Let go, they hunt
 *    for her a moment and go back to sweeping. A cloud in the way stops a beam, with a pool of light on its base.
 *  - The target flares: each fall is several cases, bursting 900 m up into candles that pour down as a bunch of grapes and
 *    burn on the ground for three minutes; the crews that come after renew them until the last bomber has bombed.
 *  - Fire bombs: a glitter of white points where bombs land, burning down to red embers. The crews who drop the first
 *    flares bring some too, so that the first bombers find the place alight (Started, for the city's own fires).
 *  - A photograph's flash for each stick, never more than two in a second.
 *  - The guns: heavy bursts twinkling among the bombers, never on one (the rules' own bursts are the flight core's), and
 *    strings of light tracer that hose up and die far below them.
 *
 * Times are the show's air seconds, places the board's metres.
 */
namespace AirNight
{
	using AirShow::Vec;

	/** A light's colour, linear. */
	struct Ink
	{
		double R = 1.0, G = 1.0, B = 1.0;
	};

	/** The night's light, as shares of the battle's day (AAirBattle::LightTheBattle's key, fills and sky). */
	struct Rig
	{
		double Key = 1.0, Fill = 1.0, Sky = 1.0;
		double Air = 1.0;       // how bright the open sky stands, a share of the day's
		double Kelvin = 6500.0; // the key's
		double Stops = 0.0;     // how far the lens is opened over the day's
		/** The lens' own grade (BattleLook::Grade's figures, the day's here): the day's contrast would drown the ground and
		 * the aircraft in black, and its warm gains turn moonlight brown. */
		double Contrast = 1.42, Darks = 0.55, Middles = 0.72, Red = 1.08, Blue = 0.87;
		Ink Smoke;              // what the hour does to smoke (the effects kit's HourLight)
		Ink Haze;               // the haze's own light
		Ink Cloud;              // the clouds' light
		double Stars = 1.0;     // how much of the stars is seen
	};
	/** Moon: the share of her face lit, 0 for none up. Cover: the share of the sky under cloud. */
	Rig LightOf(double Moon, double Cover);
	/** The way toward the moon, for a raid whose way in is (InX, InY): ahead of it and to the right, low, so that what flies
	 * between her and the eye is seen dark with a lit edge. */
	Vec TowardMoon(double InX, double InY);

	/** A searchlight's beam as it stands now. */
	struct Shaft
	{
		Vec From, To;
		double Light = 1.0;    // 0 out, 1 burning
		double Fades = 0.0;    // how bright it still is at To, beside the lamp (0: it ends in the open air)
		bool bMaster = false;
		int Plane = -1;        // the aircraft it holds
	};

	/** A soft disc of added light: a flare's candle, a fire's pool, a burst. */
	struct Spot
	{
		Vec At;
		double Across = 1.0;   // to its edge, metres
		Ink Colour;
		double Light = 1.0;    // at its middle, linear, before the lens
		Vec Along;             // a streak: half its length and its way (none: a disc)
		double Near = 0.0;     // an eye this near sees none of it (whole from twice as far)
		double Behind = 0.0;   // laid this far beyond At from the eye, so that what stands at At is seen dark against it
		bool bFlat = false;    // it lies on the ground, else it faces the eye
		bool bStand = false;   // it stands on the ground at At, turned to the eye, none of it under the ground
		bool bPoint = false;   // small and never lost: at least a pixel or so wide however far off
	};

	/** A lamp that lights what is near it. */
	struct Lamp
	{
		Vec At, Way;           // Way: a spot light's; none: it shines all round
		double Candela = 0.0, Reach = 0.0;
		Ink Colour;
	};

	/** A place where fire takes hold before the first bombs fall. */
	struct Start
	{
		double At = 0.0, X = 0.0, Y = 0.0, Kilograms = 0.0;
	};

	class Scene
	{
	public:
		/** The battle's own part of it, once as it opens. */
		struct Place
		{
			double X = 0.0, Y = 0.0;      // the target
			double Guns = 12000.0;        // how far round it the guns reach
			double InX = 0.0, InY = 1.0;  // the raid's way in
			int Lamps = 0;                // the ticket's
			double Cover = 0.0;
			double CloudTop = 0.0;        // a closed deck's top (0: none): the flares are then hung over it
			uint64_t Seed = 1;
		};
		void Begin(const Place& InPlace);
		bool IsOn() const { return bOn; }

		std::function<double(double X, double Y)> Ground;
		/** How much of the way from a lamp a beam goes before a cloud stops it: 1 all of it. */
		std::function<double(const Vec& From, const Vec& To)> Clear;

		/** Once a frame, after the show's own step. */
		void Step(double Now, const AirShow::Show& Show, const AirFeed::NightNow& Night);
		/** A bomb on the ground. bFirst: the first of its stick. */
		void BombDown(double Now, double X, double Y, bool bFirst);
		/** The fires burning in the city now (the board's metres), for their glow. */
		void SetFires(const std::vector<Vec>& Alight) { Fires = Alight; }
		/** The fires the first crews start, each given once as its moment comes. */
		std::vector<Start> Started(double Now);

		const std::vector<Shaft>& Shafts() const { return Beams; }
		/** The soft glows (pools, haloes, the city's glow) and the hard bright points, and the fire bombs' own glitter. */
		const std::vector<Spot>& Glows() const { return Soft; }
		const std::vector<Spot>& Hearts() const { return Hard; }
		const std::vector<Spot>& Embers() const { return Glitter; }
		/** The strongest first; never more than MostLamps. */
		const std::vector<Lamp>& Lamps() const { return Lit; }

		static constexpr size_t MostLamps = 6, MostEmbers = 1200, MostCandles = 480;
		/** What the test asks. */
		int Searchlights() const { return static_cast<int>(Battery.size()); }
		int CandlesNow() const { return CandleCount; }
		/** When each photograph's flash went off. */
		const std::vector<double>& Flashes() const { return FlashTimes; }

	private:
		struct Light
		{
			Vec At, Dir, Want;
			double Rate = 0.0, On = 0.0, OnAt = 0.0, OffAt = -1.0, RestTill = 0.0, SwingAt = 0.0, HuntTill = -1.0;
			double Long = 0.0, LongWant = 0.0, LookAt = -1.0;
			int Plane = -1, Number = 0;
			bool bMaster = false, bCloud = false, bOnHer = false;
		};
		/** The lamps' hold on one group, as the rules tell it. */
		struct Hold
		{
			int Lit = -1, Plane = -1;
			double FellAt = -1.0;
		};
		/** One case of target flares. */
		struct Case
		{
			bool bGreen = false;
			double X = 0.0, Y = 0.0, T0 = 0.0;
			uint32_t Number = 0;
		};
		struct Ember
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f, T0 = 0.0f, Lasts = 60.0f, Size = 3.0f;
			uint32_t Number = 0;
		};
		struct Burst
		{
			Vec At;
			double T0 = 0.0, Size = 1.0;
		};
		struct String
		{
			Vec From, Way;
			double T0 = 0.0;
			int Rounds = 0, Colour = 0;
		};
		struct Flash
		{
			double T0 = 0.0, X = 0.0, Y = 0.0, Z = 0.0;
		};

		double FloorAt(double X, double Y) const { return Ground ? Ground(X, Y) : 0.0; }
		double Dice();
		double Dice(double Low, double High) { return Low + (High - Low) * Dice(); }
		void StepFlares(double Now, const AirFeed::NightNow& Night);
		void StepLights(double Now, double Dt, const AirShow::Show& Show);
		void StepGuns(double Now, double Dt);
		void Scatter(double Now, double X, double Y, int HowMany, double Wide);
		void LayFlares(double Now);
		void LayEmbers(double Now);
		void LayRest(double Now);
		void Candles(double Now, const Case& C);

		Place Here;
		bool bOn = false, bBegun = false;
		double Last = 0.0, LitFrom = -1.0, LastBombed = -1.0, CaseAt[2] = { -1.0, -1.0 }, LaidEmbers = -1.0;
		uint64_t Roll = 1;
		uint32_t Next = 1;
		int CandleCount = 0;
		std::vector<Light> Battery;
		std::map<int, Hold> Holds;
		std::vector<Case> Cases;
		std::vector<Ember> Burning;
		std::vector<Burst> Bursts;
		std::vector<String> Strings;
		std::vector<Flash> Photos;
		std::vector<Start> Starts;
		std::vector<double> FlashTimes;
		std::vector<Vec> Fires;
		std::vector<Vec> Bombers; // (those near enough to matter, as they are this frame)
		std::vector<Vec> HeldAt;
		double Nearest = 1e9;
		bool bAnyToBomb = true;

		std::vector<Shaft> Beams;
		std::vector<Spot> Soft, Hard, Glitter;
		std::vector<Lamp> Lit;
	};

	/** How far of the way from one point to another the sky is clear: a deck stops it where it crosses the deck, a cloud
	 * standing by itself where it enters it. Drift: the clouds' own now. 1: all of it. */
	double ClearTo(const AirSky::Field& Sky, const Vec& Drift, const Vec& From, const Vec& To);

	/** Points as the scene's lean mesh takes them, four to a piece (its triangles 0 1 2 and 0 2 3): the board's metres, a
	 * colour and a strength a point (0 to 255, linear). */
	struct Laid
	{
		struct Point
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f;
			uint8_t R = 0, G = 0, B = 0, A = 0;
		};
		std::vector<Point> Points;
		size_t Pieces() const { return Points.size() / 4; }
	};
	/** The light a full strength stands for in each paint: the paint's own Strength. The soft ones are kept small so
	 * that a faint glow has steps enough and shows no rings. */
	inline constexpr double ShaftTop = 0.5, GlowTop = 0.5, HeartTop = 8.0;
	/** The beams as ribbons turned to the eye. */
	void LayShafts(const std::vector<Shaft>& Shafts, const Vec& Eye, Laid& Out);
	/** The discs, faded where the eye comes close; Pixel: how wide one of the picture's is, in radians. Only those that hang
	 * between Low and High (metres), so that what is under the clouds and what is over them can be drawn in turn. */
	void LaySpots(const std::vector<Spot>& Spots, const Vec& Eye, double Pixel, double Top, Laid& Out, double Low = -1e9, double High = 1e9);
}
