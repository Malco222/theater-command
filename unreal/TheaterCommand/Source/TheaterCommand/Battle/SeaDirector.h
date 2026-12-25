#pragma once

#include "Battle/SeaLiveEye.h"
#include "Battle/SeaShow.h"

#include <utility>
#include <vector>

/**
 * The film camera of a sea battle nobody has seen yet (release 2, the row "seacommand"; Battle/SEA-LIVE.md): while he looks at
 * the film it chooses what is worth seeing and how to show it, as the crew of a war film would who may ask for the shells'
 * time of flight. It is on a ship before her guns fire; when a salvo is away it cuts to the ship the shells fall on just
 * before they fall; it runs in behind a torpedo or a bomber; it stays on a ship going down.
 * Between, it rides alongside, looks down the line through a long lens, lets a ship pass close, and rises over the fleet so
 * nobody forgets who is where. His ships fire to the right and the enemy's to the left wherever the picture allows it.
 *
 * With bGrand (the row "seagrand", Battle/SEA-GRAND.md) it has four shots more, from places where a ship looks her size: a
 * boat under her bow, her own bridge as the big guns fire, a boat far down on the dark side of her broadside, and one close
 * ahead of a ship as the salvo comes down round her; and the line, the rise and the end of a ship are filmed from lower and
 * for longer. Without it nothing here differs from what it was.
 *
 * Every shot moves with what it shows and every change of shot is a clean cut. Plain C++, no engine: Tools/sea_director
 * films whole battles with it.
 */
namespace SeaDirector
{
	using FreeEye::Vec;

	enum class Kind
	{
		Alongside, // beside her at bridge height, the enemy beyond
		Broadside, // off her bow as her guns fire
		Column,    // down the line, a long lens
		Passing,   // a boat that lies still: she steams through the picture
		Rise,      // up from beside her until both fleets are in it
		UnderFire, // the ship a salvo falls on, from the far side of her
		Struck,    // in on a ship just hit
		Sinking,   // slowly up and away from one going down
		Torpedo,   // low behind its track, to the ship it runs at
		Strike,    // behind an aircraft going in
		// Only with bGrand:
		Bow,       // a boat that lies still close to her way: her bow comes over it
		Bridge,    // from her bridge as her guns fire, over the turrets
		LowSide,   // her broadside from down on the water, from the side the enemy is not on
		NearMiss,  // from the water close off her bow as a salvo falls round her
		Count
	};
	const char* NameOf(Kind What);

	class Director
	{
	public:
		/** What happened this frame, before the scene spends it: told whether the film is looked at or not. */
		void Note(const std::vector<SeaShow::Fx>& Effects, double BattleT);
		/** The film's picture this frame. */
		SeaLiveEye::Shot Frame(const SeaLiveEye::Seen& In, double BattleT);
		/** The film is put away: its next frame opens on a fresh shot. */
		void Leave() { bRolling = false; }

		/** Degrees clockwise from north the sun stands at, and whether that is known: a ship lit from the side has a shape.
		 * How high it stands, degrees: against a low one a line of ships is black on the light. */
		double SunFrom = 0.0, SunUp = 45.0;
		bool bSun = false;
		/** The grand shots (the row "seagrand"); set before the first frame. */
		bool bGrand = false;

		bool Rolling() const { return bRolling; }
		Kind Showing() const { return Now.What; }
		/** The ship it shows, and the one she fires at or is fired on by (keys, -1 none). */
		int On() const { return bRolling ? Now.On : -1; }
		int With() const { return bRolling ? Now.With : -1; }
		/** It stands by a ship for the shells that are to fall round her: how many of the scene's columns of water to keep for
		 * them (SeaShow::ColumnRoom::Kept). */
		int KeepsColumns() const { return bGrand && bRolling && (Now.What == Kind::UnderFire || Now.What == Kind::NearMiss) ? 6 : 0; }
		/** The shot has stood its time by the next frame, and waits for no moment. */
		bool Ends(double RealDt) const { return bRolling && Now.Due < 0.0 && Now.T + RealDt >= Now.For; }
		/** Real seconds since the last cut. */
		double Age() const { return Now.T; }

	private:
		/** Something worth a shot. */
		struct Beat
		{
			Kind What = Kind::Alongside;
			/** Whom it shows and whom besides (ships' keys); a torpedo's or an aircraft's own key. */
			int On = -1, With = -1, Rides = -1;
			/** Battle time of the moment itself (below 0: none, any time will do); how many real seconds before it the shot
			 * begins, and how many battle seconds after it it is still worth beginning. */
			double Due = -1.0, Lead = 0.0, Late = 0.0;
			double Worth = 0.0;
			/** The way out of her side struck (0, 0: not known). */
			double SideX = 0.0, SideY = 0.0;
		};
		struct Take
		{
			Kind What = Kind::Alongside;
			int On = -1, With = -1, Rides = -1;
			/** Real seconds it has run, what it was laid out for, the least it stands and the most, and what it stays on after its
			 * moment; the moment (battle time, below 0 none) and the real seconds since. */
			double T = 0.0, For = 6.0, Least = 3.0, Most = 11.0, After = 2.8, Due = -1.0, Past = 0.0;
			double Worth = 0.0;
			/** From what it shows toward the camera: the way (radians, clockwise from north) and its swing; metres off; metres up. */
			double Bear = 0.0, Swing = 0.0, Off0 = 300.0, Off1 = 300.0, Up0 = 15.0, Up1 = 15.0;
			/** Degrees across. */
			double Lens0 = 42.0, Lens1 = 42.0;
			/** What it looks at: metres along her course from her middle, metres up, and in the end this share of the way to With. */
			double Ahead = 0.0, LookUp0 = 12.0, LookUp1 = 12.0, Toward = 0.0;
			/** Passing, Bow: the boat lies still here (metres from north and east of the board's corner). */
			double StillX = 0.0, StillY = 0.0;
			/** Bridge: metres to starboard of her middle line the camera stands (Ahead of her middle), and how far it looks down
			 * (degrees); Bear is then off her bow and not from north. */
			double Abeam = 0.0, Down = 0.0;
		};
		/** A ship as a place that moves, for judging a shot before it is taken. */
		struct Mark
		{
			int Key = -1;
			double X = 0.0, Y = 0.0, Vx = 0.0, Vy = 0.0, S = 0.0, C = 1.0, Half = 90.0, Side = 10.0, High = 25.0;
		};

		static const SeaShow::ShipOut* Afloat(const SeaLiveEye::Seen& In, int Key);
		static double LongOf(const SeaLiveEye::Seen& In, const SeaShow::ShipOut& Ship);
		void Look(const SeaLiveEye::Seen& In, double BattleT, std::vector<Beat>& Out) const;
		void Idles(const SeaLiveEye::Seen& In, double Since, std::vector<Beat>& Out) const;
		/** How much of both fleets stands in a shot's last picture: more for his own. */
		double Fleets(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		/** How good a line the ships make in a shot's last picture: each that stands whole in it and clear of the nearer ones. */
		double Line(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		bool Begin(const SeaLiveEye::Seen& In, const Beat& From);
		/** The shot of a ship from one way round her, and how good it is (0 or below: not one). */
		double Try(const SeaLiveEye::Seen& In, const Beat& From, const SeaShow::ShipOut& Ship, double Bear, Take& Out) const;
		/** Clear water for a shot's camera and nothing between it and her as the ships go on: 2 all the way, 1 all but the end,
		 * 0 not. */
		int Clears(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		/** Where a shot's camera stands and looks, U of the way through it, with what it shows at Ship. */
		static void Lay(const Take& Of, double U, const Vec& Ship, double Heading, const Vec& Other, Vec& Eye, Vec& At);
		SeaLiveEye::Shot Picture(const SeaLiveEye::Seen& In, double Dt);
		/** Aboard her: the picture goes with her heel, her pitch and her heave. From a small boat: its own. */
		void Ride(const SeaShow::ShipOut& Ship, SeaLiveEye::Shot& Out) const;
		void Boat(const SeaLiveEye::Seen& In, SeaLiveEye::Shot& Out) const;
		/** What the shot showed is out of it: gone, hidden, or the camera would be run down. */
		bool Lost(const SeaLiveEye::Seen& In, double Dt);

		Take Now;
		bool bRolling = false, bCut = false;
		/** A battleship's broadside has been filmed. */
		bool bGreatGuns = false;
		SeaLiveEye::Hulls Floor;
		std::vector<Mark> Marks;
		/** What it shows, where it was last frame and how it went (metres a real second): when a torpedo has struck or an
		 * aircraft is gone the picture goes on the way it went and comes to rest. */
		Vec Anchor, Going, OtherAt, Way;
		double Course = 0.0, HiddenFor = 0.0;
		bool bRiding = false;
		SeaLiveEye::Shot Last;
		std::vector<Beat> Beats;
		/** The last shots, newest last: what and of whom; and the seconds of film run, and when it last rose over the fleets. */
		std::vector<std::pair<Kind, int>> Shown;
		double Film = 0.0, RoseAt = -1.0e9;
		unsigned Turn = 0;
	};
}
