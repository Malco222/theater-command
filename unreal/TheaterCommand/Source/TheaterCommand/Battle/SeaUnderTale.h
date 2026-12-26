#pragma once

#include "Battle/ConvoyLooksCore.h"
#include "Battle/SeaUnderCore.h"
#include "Battle/SeaUnderFilm.h"

#include <map>
#include <string>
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

	/** A piece of a ship on its way down: which shape (MakeScrap's), its place, the way it lies, metres across. */
	struct Scrap { int Which = 0; P3 At; double Heading = 0.0, Pitch = 0.0, Size = 1.0; };

	/** What a frame of the water holds. */
	struct Stirred
	{
		std::vector<Hull> Hulls;
		std::vector<Blow> Blows;
		std::vector<Cloud> Clouds;
		std::vector<Fish> Fishes;
		std::vector<Scrap> Scraps;
		std::vector<SeaUnder::Drum> Late; // charges the show has done with and the film has not (Tale::Ripple)
		void Clear() { Hulls.clear(); Blows.clear(); Clouds.clear(); Fishes.clear(); Scraps.clear(); Late.clear(); }
	};

	/** The seconds between the torpedoes of a salvo as they are drawn. */
	inline constexpr double Apart = 1.15;
	/** Kilograms of a torpedo's warhead, and how deep it runs. */
	inline constexpr double Warhead = 280.0, RunsAt = 3.6;

	class Tale
	{
	public:
		/** A burst as the film has it: when and where it goes off, its kilograms and what it was; a ship's: her side there. */
		struct Blast { double T = 0.0; P3 At; double Charge = 0.0, Luck = 0.0; std::string What; bool bShip = false; P3 Off, Fore; double Told = 0.0; bool bNew = true; };
		/** The most seconds the last charge of a pattern goes off after the show's own moment. */
		static constexpr double RippleMost = ConvoyLook::RippleMost;
		void Begin();
		/** Every frame while the view is on, above the water too: where each torpedo is now. */
		void Remember(double T, const SeaShow::Show& Show);
		/** A ship's length as she is drawn, where that is not the show's (a model keeps its own true length): her screws and her
		 * wake are at the stern that is seen. */
		void Drawn(int Key, double Long) { Lengths[Key] = Long; }
		double LongOf(const SeaShow::ShipOut& Ship) const { const auto Told = Lengths.find(Ship.Key); return Told != Lengths.end() && Told->second > 1.0 ? Told->second : Ship.Long; }
		/** The bursts that go off after From and up to Until, for the shake and the sound (call it after Remember, whose Ripple sets
		 * when the charges of a pattern go off). */
		void WentOff(double From, double Until, std::vector<Blast>& Out) const;
		/** The show's own happenings: a torpedo's start, a hit, a charge's burst, a ship's end. */
		void Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show);
		/** The water about the eye. Drums: the charges sinking, as SeaUnder::Water has them. In: the window shown (none: null), whose
		 * own torpedo is drawn on the way that its end was read from. */
		void Lay(double T, const P3& Eye, double See, const SeaShow::Show& Show, const std::vector<SeaUnder::Drum>& Drums, const SeaUnder::Window* In, Stirred& Out) const;
		/** Where a torpedo is drawn at T; false: not running (nor kept). */
		bool FishAt(int Key, double T, Fish& Out) const;
		/** An escort as she let her pattern go: her middle, the way she pointed, her metres a second and her length. */
		struct Dropped { double T = 0.0; P3 At; double Heading = 0.0, Speed = 0.0, Long = 95.0; };
		/** Her drop at T (null: none the view saw). */
		const Dropped* DropOf(int Escort, double T) const;
		/** The charge that the eye goes down with in a window, chosen once, about Beside metres to one side of the boat: which of
		 * Down it is now (null: none, or it is gone), and OutAside, the level way that the eye keeps off it (length 1). */
		const SeaUnder::Drum* Ridden(const SeaUnder::Window& W, const std::vector<SeaUnder::Drum>& Down, const P3& BoatAt, P3& OutAside);
		static constexpr double Beside = 13.0;

	private:
		struct Run
		{
			int Ship = -1;
			double T0 = 0.0, Seen = 0.0, StopT = -1.0;  // it left the tube; last seen; it stopped
			P3 Muzzle, At, Way;                         // (At level: the show's; Way of length 1)
			double Out = 0.0;                           // the way its tube points (degrees)
			double Speed = 15.0, Ran = 0.0, Luck = 0.0;
			double Aside = 0.0;                         // metres off the show's own line, once it is well out
			int Nth = 0;                                // which of its salvo (the show lets all go at once)
			bool bBoat = false, bGas = true;
		};
		/** Metres it is drawn behind the show's own place: a salvo leaves one by one, and has closed up long before it arrives. */
		static double Lags(const Run& R);
		static P3 PlaceOf(const Run& R, double* OutHeading, double* OutPitch, double* OutRan);
		void LayWreckage(double T, const P3& Eye, double See, Stirred& Out) const;
		/** The rules let a pattern's charges all burst in one step; a crew lets them go one after another. The film lets them go off
		 * so: the farthest from the boat first, coming nearer, the nearest last, each sinking a little farther meanwhile. */
		void Ripple(double T, const SeaShow::Show& Show);
		std::map<int, Run> Runs;
		std::map<int, bool> Wakeless;
		std::vector<Blast> Blasts;
		std::map<int, double> Ends;
		std::map<int, double> Lengths;
		std::map<int, std::vector<Dropped>> Drops;               // by the escort's ship key
		struct Ride { uint64_t Key = 0; P3 Aside; };
		std::map<std::pair<int, double>, Ride> Rides;            // by the window's boat and its start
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

	/**
	 * November's windows (a pattern, an ahead salvo, a dive, a rise) as the film cuts them, now that this water lets the eye
	 * stand far enough off to have the whole of her in the picture. A pattern's: the escort running over the eye as her charges
	 * splash in, the hunted boat below, her deck with the charges coming down past it, down with one of them until she shows
	 * under it, the bursts from her beam, and what is left of the water after. When it goes under and comes up, and beside
	 * whom, is November's director's; the eye never stands farther than HuntOff from her, so what he kept out of the murk's
	 * reach stays out of the picture. The surface after a window is SeaUnder::EyeOf's.
	 */
	inline constexpr double HuntOff = 64.0;
	struct Hunters
	{
		const SeaShow::ShipOut* Escort = nullptr; // (with Drop: she runs over the eye as the window opens)
		const Tale::Dropped* Drop = nullptr;
		const SeaUnder::Drum* Down = nullptr;     // the charge the eye goes down with (Tale::Ridden)
		P3 Aside;
		double SunFrom = 235.0;
	};
	/** When a pattern's or an ahead salvo's pictures change (battle seconds). Rides: past Breaks where the eye rides no charge. */
	struct Cuts { double Opens = 0.0, Falls = 0.0, Rides = 0.0, Breaks = 0.0, Ebbs = 0.0; };
	Cuts CutsOf(const SeaUnder::Window& W, bool bDrop);
	bool EyeOfHunt(const SeaUnder::Window& W, const SeaUnder::BoatPose& Boat, const Hunters& By, const std::vector<SeaUnder::Hull>& Others, double T, SeaUnder::EyePose& Out, int& OutPicture);
	/** Either kind. Down: every charge sinking now (SeaUnder::Water::Charges). OutPicture: which of the window's pictures it is
	 * (another number is a cut). */
	bool EyeOfFilm(const SeaUnder::Window& W, const SeaShow::Show& Show, Tale& Water, const std::vector<SeaUnder::Drum>& Down, const std::vector<SeaUnder::Hull>& Others, double SunFrom, double T, SeaUnder::EyePose& Out, int& OutPicture);
	/** The player's own dive (U): slowly round her from off her bow, the whole of her in the picture. */
	SeaUnder::EyePose EyeRound(const SeaUnder::BoatPose& Boat, const std::vector<SeaUnder::Hull>& Others, double Since, int Hand);
}
