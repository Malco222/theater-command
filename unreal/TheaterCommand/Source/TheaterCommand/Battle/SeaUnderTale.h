#pragma once

#include "Battle/SeaUnderCore.h"
#include "Battle/SeaUnderFilm.h"

#include <map>
#include <vector>

/**
 * THE ATTACK AS THE WATER SEES IT (the owner, 26 December 2026: "views of submarines underwater attacking as well as depth
 * charges"; the row "seaunder"). Two things, both plain C++ read off the show and never told back to it, so nothing of the
 * battle changes by them:
 *
 * Tale: what stirs the water, kept as the battle runs: every torpedo from the tube to its end with the gas it leaves, the air
 * that threw it out, the bursts of charges and warheads, the screws of ships and boats, the drums' tails, the air of a hull
 * that sinks. Laid each frame into the clouds, lights and hulls that Battle/SeaUnderInk.inl paints.
 *
 * Attacks: the moments of an attack that are worth going under for, beside November's own (SeaUnder::Director's patterns, dives
 * and rises, which stay as they are and are taken first): a boat at her work, from the last seconds of the stalk until her
 * torpedo has run out of sight (Kind::Fire), and a torpedo running in on a ship, seen from behind it and then from below as
 * it strikes (Kind::Strike). WHO IS FOUND STAYS THE SHOW'S ALONE: a boat is gone under beside only while the show draws her for
 * the whole window, her crew below, and neither view is taken where a boat the show hides could be in the picture.
 */
namespace SeaUnderFilm
{
	/** A torpedo as it is drawn: its middle, the way it heads, bow up, its screws' turn. */
	struct Fish { int Key = -1; P3 At; double Heading = 0.0, Pitch = 0.0, Turn = 0.0; };

	/** What a frame of the water holds. */
	struct Stirred
	{
		std::vector<Hull> Hulls;
		std::vector<Blow> Blows;
		std::vector<Cloud> Clouds;
		std::vector<Fish> Fishes;
		void Clear() { Hulls.clear(); Blows.clear(); Clouds.clear(); Fishes.clear(); }
	};

	/** Kilograms of a torpedo's warhead, and how deep it runs. */
	inline constexpr double Warhead = 280.0, RunsAt = 3.6;

	class Tale
	{
	public:
		void Begin();
		/** Every frame while the view is on, above the water too: where each torpedo is now. */
		void Remember(double T, const SeaShow::Show& Show);
		/** The show's own happenings: a torpedo's start, a hit, a charge's burst, a ship's end. */
		void Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show);
		/** The water about the eye. Drums: the charges sinking, as SeaUnder::Water has them. In: the window shown (none: null), whose
		 * own torpedo is drawn on the way that its end was read from. */
		void Lay(double T, const P3& Eye, double See, const SeaShow::Show& Show, const std::vector<SeaUnder::Drum>& Drums, const SeaUnder::Window* In, Stirred& Out) const;
		/** Where a torpedo is drawn at T; false: not running (nor kept). */
		bool FishAt(int Key, double T, Fish& Out) const;

	private:
		struct Run
		{
			int Ship = -1;
			double T0 = 0.0, Seen = 0.0, StopT = -1.0;  // it left the tube; last seen; it stopped
			P3 Muzzle, At, Way;                         // (At level: the show's; Way of length 1)
			double Out = 0.0;                           // the way its tube points (degrees)
			double Speed = 15.0, Ran = 0.0, Luck = 0.0;
			bool bBoat = false, bGas = true;
		};
		static P3 PlaceOf(const Run& R, double T, double* OutHeading, double* OutPitch, double* OutRan);
		struct Blast { double T = 0.0; P3 At; double Charge = 0.0, Luck = 0.0; };
		std::map<int, Run> Runs;
		std::map<int, bool> Wakeless;
		std::vector<Blast> Blasts;
		std::map<int, double> Ends;
	};

	class Attacks
	{
	public:
		/** Seconds under before and after: a shot's, and a hit's. */
		static constexpr double Stalk = 6.5, After = 4.6, Chase = 5.2, Seen = 5.4;
		/** The cut from the stalk to the tube's mouth, and from behind the torpedo to below the ship (seconds before). */
		static constexpr double Mouth = 1.9, Below = 1.15;
		/** The least seconds between a window of these and any other. */
		static constexpr double Between = 7.0;
		/** No more than so many of each kind in a battle (and one more of each every SeaUnder::Director::EveryMore seconds). */
		static constexpr int MostFire = 1, MostStrike = 2;

		void Begin(double InClearBy);
		/** One step of the trial, as SeaUnder::Director::Step takes it. */
		void Step(double T, const SeaShow::Show& Trial);
		/** The windows, in battle-time order; Taken: those the other director has. Beats: a staged scene's (empty when watched). */
		std::vector<SeaUnder::Window> Finish(const std::vector<SeaUnder::Window>& Taken, const std::vector<SeaUnder::Director::Beat>& Beats, double BeginT, double EndT) const;

	private:
		struct Track { int Ship = -1; double T0 = 0.0, Last = 0.0; P3 At, Way; double Speed = 15.0; };
		struct Moment { double T = 0.0; std::vector<SeaUnder::BoatAt> Boats; };
		bool Hidden(double From, double Until, const P3& Near) const;
		bool Beside(int Boat, double From, double Until) const;
		double ClearBy = 200.0;
		std::map<int, Track> Tracks;
		std::map<int, double> Fired;     // a boat's key: her last salvo's first torpedo
		std::vector<SeaUnder::Window> Pool;
		std::vector<Moment> Moments;
	};

	/** Where the eye is for one of these windows at T; false: over, or nothing left to look at. SunFrom: the sun's bearing (the
	 * eye below a ship stands so that she is dark against the light). */
	bool EyeOfAttack(const SeaUnder::Window& W, const SeaShow::Show& Show, const Tale& Water, const std::vector<SeaUnder::Hull>& Others, double SunFrom, double T, SeaUnder::EyePose& Out);
}
