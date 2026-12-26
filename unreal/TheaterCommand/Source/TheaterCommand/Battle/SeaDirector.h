#pragma once

#include "Battle/SeaLiveEye.h"
#include "Battle/SeaPlunge.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaVeils.h"
#include "Battle/ShipEnd.h"

#include <array>
#include <map>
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
 * With Men besides (the row "seaaboard"; Battle/SeaAboard) it goes among the crew: beside a light gun's men while it fires at the
 * aircraft, and off the rail of a ship going down as her men go over it.
 *
 * With bEpic besides (the row "seaepic"; Battle/SEA-GRAND.md, "To her very end") it stays with a ship until she is under: it comes
 * back to her as she rears up, rolls over or slides down, from among her people in the water; a magazine is seen whole, from a
 * mile off; and it has long glasses: past her guns at the ship she fires at, and a ship among the columns of water from far away. It
 * opens on a sweep along the flagship and over her bow toward the enemy. The ends of small ships after the first two give way.
 *
 * With bPlunge and bDrench besides (the row "seadrench"; Battle/SEA-GRAND.md, "Water over the bow") it films the sea itself: low off
 * a ship's bow as she goes into a wave, which it knows two seconds ahead (Battle/SeaPlunge), and from her deck as a shell goes in
 * close beside her and its water comes down on her men (Battle/SeaSoak).
 *
 * With bDamage and Men (the row "seadamage"; Battle/SEA-GRAND.md, "Struck, from her own deck") it is aboard a ship as a shell
 * bursts on her, and beside the men who play their hoses on the fire after it (Battle/SeaDamage).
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
		// Only with Men:
		GunCrew,   // on her deck, beside the men who serve a light gun that fires
		OverSide,  // off the rail of a ship going down, her men going over it
		// Only with bEpic:
		Blast,     // her magazine: all of the column of fire and the cloud, from down on the water a mile off
		LastOf,    // from among her people in the water as she rears up, rolls over or slides under
		Shoulder,  // through a long glass past a ship as her guns fire, at the one she fires at
		Bracket,   // through a long glass at a ship as a salvo falls round her
		Sweep,     // the film's first picture, one of four: along the flagship from astern and up over her bow toward the enemy, the same
		           // down out of the clouds, she comes on with the others astern of her, or along her side
		Watch,     // from her bridge before the first gun, over the turrets
		// Only with bPlunge, and with bDrench and Men:
		Plunge,    // from a boat that goes along low off her bow, as she goes into a sea and throws it aside
		Drench,    // on her deck as a shell goes in beside her, and its water comes down on her
		// Only with bDamage and Men:
		Blow,      // on her deck in the moment a shell bursts on her, among the men it throws down
		Hoses,     // over the shoulders of the men who fight her fire
		Count
	};
	const char* NameOf(Kind What);

	/** A ship's living crew, for the shots among them (Battle/SeaAboard gives it; another may stand in for it in a test). Her
	 * own frame: x ahead of amidships, y to starboard, z up from her waterline, metres. */
	struct Aboard
	{
		/** How she lies on the board as she is drawn now: amidships at her waterline, and her three ways, each of length 1. */
		struct Frame
		{
			Vec At, Ahead{ 0.0, 1.0, 0.0 }, Starboard{ 1.0, 0.0, 0.0 }, Up{ 0.0, 0.0, 1.0 };
			Vec Point(const Vec& Hers) const { return At + Ahead * Hers.X + Starboard * Hers.Y + Up * Hers.Z; }
		};
		/** A camera a man of hers might hold: where it stands and looks in her own frame, at the shot's beginning and its end. */
		struct Stand
		{
			Vec Eye0, Eye1, Look0, Look1;
			double Lens = 44.0, Good = 0.0;
			int Men = 0; // (seen from there)
			int Gun = 0; // (its number on her)
		};
		/** A camera off her rail, level whatever she does: At on her rail in her own frame, and metres from there toward her bow,
		 * straight out over the sea and up, at the beginning and at the end; it looks Along metres toward her bow from At. */
		struct Rail
		{
			Vec At;
			int Side = 1;
			double Fore0 = 8.0, Fore1 = 6.0, Out0 = 9.0, Out1 = 8.0, Up0 = 2.0, Up1 = 2.6, Along = 0.0, Good = 0.0;
			int Men = 0;
		};
		virtual ~Aboard() = default;
		/** False where her men cannot be filmed from near. */
		virtual bool Lies(int Key, Frame& Out) const = 0;
		/** The light guns that fire now, the one that began last first: ship's key, gun's number. */
		virtual void Firing(double BattleT, std::vector<std::pair<int, int>>& Out) const = 0;
		/** Sun: the way to it in her own frame (0, 0, 0: not known); Turn: another each time. */
		virtual bool ByGun(int Key, int Gun, const Vec& Sun, unsigned Turn, Stand& Out) const = 0;
		virtual bool ByRail(int Key, int Side, const Vec& Sun, unsigned Turn, Rail& Out) const = 0;
		/** A gun that turns after its plane, and the men who go round with it, as they are at this moment (her own frame): where a
		 * camera at Eye has to look and how wide its lens has to be to hold them, and how many degrees its barrel points past it. */
		struct Held
		{
			Vec Look;
			double Lens = 44.0, Clear = 180.0;
		};
		/** False for a gun that stands as it was built: the shot is as ByGun laid it. */
		virtual bool Holds(int /*Key*/, int /*Gun*/, const Vec& /*Eye*/, Held& /*Out*/) const { return false; }
		/** The water of a shell that went in beside her, in her own frame as she lies in that moment: the column's foot at the sea and
		 * how high it goes (metres), how fast she leaves it astern (metres a second), and where on her deck its water breaks, so many
		 * seconds from now, and how high it splashes up there. */
		struct Water
		{
			struct Fall
			{
				Vec At;
				double After = 0.0, High = 0.0;
			};
			Vec Column;
			double High = 0.0, Astern = 0.0;
			std::vector<Fall> Falls;
			std::vector<Vec> Before; // where the last such pictures were made from, each in its own ship's frame: another place is better
		};
		/** On her deck as that water comes down: it looks at the column first (Look0) and then where the water breaks (Look1). False:
		 * no place shows it. */
		virtual bool ByWater(int /*Key*/, const Water& /*Is*/, const Vec& /*Sun*/, unsigned /*Turn*/, Stand& /*Out*/) const { return false; }
		/** What is known of a ship that has been hit, for a picture from her own deck: the way smoke goes over her (metres a second,
		 * in her own frame), and where the last such pictures were made from, each in its own ship's frame. */
		struct Hit
		{
			Vec Lee;
			std::vector<Vec> Before;
		};
		/** On her deck in the moment a shell bursts on her: it looks at the burst first (Look0) and then after her men (Look1).
		 * False: no place shows it, or she was not struck just now. */
		virtual bool ByBlow(int /*Key*/, const Hit& /*Is*/, const Vec& /*Sun*/, unsigned /*Turn*/, Stand& /*Out*/) const { return false; }
		/** How many of her fire parties play their water on a fire that burns now. Cheap: it is asked every frame. */
		virtual int Hoses(int /*Key*/) const { return 0; }
		/** Beside or behind one of them. */
		virtual bool ByHoses(int /*Key*/, const Hit& /*Is*/, const Vec& /*Sun*/, unsigned /*Turn*/, Stand& /*Out*/) const { return false; }
	};

	/** How far the horizon leans in a picture made from her deck, degrees (SeaLiveEye::Shot::Roll): whoever holds the camera stands
	 * as she does. */
	double Leans(const Aboard::Frame& Deck, const Vec& Eye, const Vec& Look);
	/** A man aboard leans with her, but the further she goes the more he keeps himself upright: past eight degrees the picture
	 * follows her less and less, and never beyond eleven. */
	double Upright(double Lean);

	/** How a ship goes down as she is drawn (the stage gives it: AAirStage::GoesDown; another may stand in for it in a test). */
	struct Doom
	{
		virtual ~Doom() = default;
		/** T: seconds since her end began, at her end's own pace, and that pace. False: not known. */
		virtual bool Goes(int Key, double BattleT, ShipEnd::Hers& Out, double& OutT, double& OutPace) const = 0;
	};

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
		/** The ships' living crews, for the shots among them (with bGrand; null: none of those). */
		const Aboard* Men = nullptr;
		/** The shots of the row "seaepic" (with bGrand), and what it knows of how a ship goes down (null: by the show's own word). */
		bool bEpic = false;
		const Doom* Dying = nullptr;
		/** The shots of the row "seadrench" (with bGrand): bows throw sheets of water (the row "seaspray"), and the water of a shell
		 * that misses comes down on the ship beside it (the row "seafling"; with Men). */
		bool bPlunge = false, bDrench = false;
		/** The shots of the row "seadamage" (with bGrand and Men): a hit from her own deck, and her fire parties. */
		bool bDamage = false;

		bool Rolling() const { return bRolling; }
		Kind Showing() const { return Now.What; }
		/** The ship it shows, and the one she fires at or is fired on by (keys, -1 none). */
		int On() const { return bRolling ? Now.On : -1; }
		int With() const { return bRolling ? Now.With : -1; }
		/** The light gun of hers it stands beside, 0 none. */
		int AtGun() const { return bRolling && Now.What == Kind::GunCrew ? Now.Stand.Gun : 0; }
		/** How many of the scene's columns of water to keep for what falls near the camera (SeaShow::ColumnRoom::Kept): most of
		 * them while it stands by a ship for the shells that are to fall round her, and room for one salvo in every other shot,
		 * since a column stands nine seconds and the cut to such a ship comes three before her shells do. */
		int KeepsColumns() const
		{
			if (!bGrand || !bRolling) return 0;
			return Now.What == Kind::UnderFire || Now.What == Kind::NearMiss || Now.What == Kind::Bracket || Now.What == Kind::Drench || Now.What == Kind::Blow ? 6 : 3;
		}
		/** Those are kept for shells that fall within so many metres of the eye (SeaShow::ColumnRoom::KeptWithin): a long glass
		 * stands far from the ship it shows. */
		double KeepsWithin() const { return bRolling && Now.What == Kind::Bracket ? std::max(900.0, Now.Off0 + 500.0) : 900.0; }
		/** The shot has stood its time by the next frame, and waits for no moment. (Not while a bow goes into a sea within a second or
		 * two that is to be the next picture: over a leap of the clock it would be another sea.) */
		bool Ends(double RealDt, bool bChase = false) const
		{
			if (!bRolling) return false;
			if (Now.What == Kind::Plunge) return Now.Past + RealDt >= Now.After && Now.T + RealDt >= Now.Least;
			if (bChase) return Enough(Now.T + RealDt, Now.Past + RealDt);
			return Now.Due < 0.0 && Now.T + RealDt >= Now.For && !(bSeaComes && Now.T + RealDt < Now.Most);
		}
		/** The pace it holds the battle to while it shows a ship's end or her magazine, 0 for any other picture: a pursuit runs at
		 * twice the pace, and a cruiser that goes down in five seconds is a toy. (SeaLiveEye::Seen::Pace is the pace without it.) */
		double Holds() const { return bRolling && bEpic && (Now.What == Kind::LastOf || Now.What == Kind::Blast) ? 1.0 : 0.0; }
		/** The battle time at which the next ship going down comes to her last moments (Kind::LastOf), -1 none: a leap at a cut
		 * goes no further (SeaLive::Action::Awaits), or she would be gone by the next picture. */
		double Awaits() const { return bRolling ? Comes : -1.0; }
		/** Which of its ways the first sweep goes, 0 to 3. */
		int SweepsBy() const { return Now.Way; }
		/** Real seconds since the last cut. */
		double Age() const { return Now.T; }

	private:
		/** In the chase: its picture has said what it has to say after T seconds, Past of them since its moment. */
		bool Enough(double T, double Past) const;
		/** The pace the battle has in a picture of that kind, where Asked is the pace without Holds. */
		double PaceOf(Kind What, double Asked) const { return std::max(bEpic && (What == Kind::LastOf || What == Kind::Blast) ? std::min(Asked, 1.0) : Asked, 0.25); }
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
			/** Sweep: which of its ways. LastOf: which act of her end (ShipEnd::Acts), the real seconds it takes, the end of her that rises (1 her bow, -1 her
			 * stern, 0 neither) and the way her masts go as she rolls over (radians from north; none: bRolls false). */
			int Act = 0;
			double Takes = 0.0, Rises = 0.0, Falls = 0.0;
			bool bRolls = false;
			/** LastOf: how she goes, the seconds of her end that have run (at its own pace) and that pace. */
			ShipEnd::Hers Ends;
			double Since = 0.0, Slow = 1.0;
			/** Drench: the shell's place on the board and how high its column goes. */
			double WetX = 0.0, WetY = 0.0, WetHigh = 0.0;
		};
		struct Take
		{
			Kind What = Kind::Alongside;
			int On = -1, With = -1, Rides = -1;
			/** Real seconds it has run, what it was laid out for, the least it stands and the most, and what it stays on after its
			 * moment; the moment (battle time, below 0 none) and the real seconds since. */
			double T = 0.0, For = 6.0, Least = 3.0, Most = 11.0, After = 2.8, Due = -1.0, Past = 0.0;
			double Worth = 0.0;
			/** Her guns' moment will not come after all. */
			bool bOff = false;
			/** From what it shows toward the camera: the way (radians, clockwise from north) and its swing; metres off; metres up. */
			double Bear = 0.0, Swing = 0.0, Off0 = 300.0, Off1 = 300.0, Up0 = 15.0, Up1 = 15.0;
			/** Degrees across. */
			double Lens0 = 42.0, Lens1 = 42.0;
			/** What it looks at: metres along her course from her middle, metres up, and in the end this share of the way to With. */
			double Ahead = 0.0, LookUp0 = 12.0, LookUp1 = 12.0, Toward = 0.0;
			/** LastOf, Sweep: the same in the end. */
			double Ahead1 = 0.0;
			/** Shoulder: this share of the way to With from the beginning. */
			double Toward0 = 0.0;
			/** Sweep: metres ahead of her middle at the beginning and at the end, and to starboard of her middle line; the way it looks
			 * in the end (radians from her bow). */
			double Fore0 = 0.0, Fore1 = 0.0, Beside0 = 0.0, Beside1 = 0.0, High = 30.0, Ends = 0.0;
			int Way = 0;
			/** Passing, Bow, LastOf, Blast: the boat lies still here (metres from north and east of the board's corner). */
			double StillX = 0.0, StillY = 0.0;
			/** Bridge: metres to starboard of her middle line the camera stands (Ahead of her middle), and how far it looks down
			 * (degrees); Bear is then off her bow and not from north. */
			double Abeam = 0.0, Down = 0.0;
			/** GunCrew, Drench, Blow, Hoses, OverSide: the place aboard her; Drench: when the first of the water comes down (real seconds). */
			Aboard::Stand Stand;
			Aboard::Rail Rail;
			double Wets = 0.0;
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
		/** Which opening this film has: another than the battle before it. */
		void Open(const SeaLiveEye::Seen& In);
		/** How much of both fleets stands in a shot's last picture: more for his own. */
		double Fleets(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		/** How far other hulls run into hers, seen through a long glass (0: she stands alone). */
		double Beside(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		/** How good a line the ships make in a shot's last picture: each that stands whole in it and clear of the nearer ones. */
		double Line(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		bool Begin(const SeaLiveEye::Seen& In, const Beat& From);
		/** What of her crew is worth a shot, and that shot, if there is a place for a camera. */
		void Crews(const SeaLiveEye::Seen& In, std::vector<Beat>& Out) const;
		/** The bows about to go into a sea, and the ships a shell has just gone in beside. */
		void Seas(const SeaLiveEye::Seen& In, double BattleT, std::vector<Beat>& Out) const;
		/** The ships struck in this moment, and those whose men fight a fire. */
		void Hurts(const SeaLiveEye::Seen& In, std::vector<Beat>& Out) const;
		/** What the water of that shell does to her (nothing: it does not reach her). */
		static Aboard::Water WaterOn(const SeaLiveEye::Seen& In, const SeaShow::ShipOut& Ship, double X, double Y, double High);
		/** Whether what it shows now may be left at once for the deck of a ship that is drenched, or struck. */
		bool Gives() const;
		/** The ships going down whose last minute is on or near. */
		void Dies(const SeaLiveEye::Seen& In, double BattleT, std::vector<Beat>& Out) const;
		/** Men in the water and what they hold on to, between a camera on the water and what it looks at. */
		static double People(const SeaLiveEye::Seen& In, const Vec& Eye, const Vec& At, double Lens);
		bool Among(const SeaLiveEye::Seen& In, const Beat& From, Take& Out);
		/** A ship to be seen: not one the sea has closed over, though the show counts her end on for a while yet. */
		bool Above(const SeaShow::ShipOut& Ship) const;
		/** Whether a rail of a ship going down is still clear of the sea in so many seconds of the battle. */
		bool Stays(int Key, const Aboard::Frame& Lies, const Vec& Rail, double Secs) const;
		SeaLiveEye::Shot AmongThem(double U, double Dt);
		/** The shot of a ship from one way round her, and how good it is (0 or below: not one). */
		double Try(const SeaLiveEye::Seen& In, const Beat& From, const SeaShow::ShipOut& Ship, double Bear, Take& Out) const;
		/** Clear water for a shot's camera and nothing between it and her as the ships go on: 2 all the way, 1 all but the end,
		 * 0 not. */
		int Clears(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
		/** How bright what one sees of a ship on this heading is from that bearing off her (radians): her side and her end faces, as
		 * much of each as shows, by how squarely the sun falls on them. A sun that only grazes her side leaves it as black as one
		 * behind it. -1 nothing in the sun, 1 the most of it, 0 without a sun. */
		double BrightFrom(double Heading, double From) const;
		/** How much of her smoke hides in a shot's first seconds, 0 to 1 (1 too where a column comes down on the camera). */
		double Smothered(const SeaLiveEye::Seen& In, const Take& Of, const SeaShow::ShipOut& Ship) const;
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
		/** Where smoke and falling water stand, and that smoke so many seconds of film from now, for judging a shot before it is
		 * taken; the battle's clock this frame, and how long smoke has hidden what is shown. */
		static constexpr std::array<double, 2> HazeAt{ 0.9, 3.6 };
		SeaVeils::Air Smoke;
		std::array<std::vector<SeaVeils::Puff>, 2> Hazes;
		double Clock = 0.0, SmokedFor = 0.0;
		std::vector<Mark> Marks;
		/** What it shows, where it was last frame and how it went (metres a real second): when a torpedo has struck or an
		 * aircraft is gone the picture goes on the way it went and comes to rest. */
		Vec Anchor, Going, OtherAt, Way;
		double Course = 0.0, HiddenFor = 0.0, NearWas = 1e9;
		/** At a gun that turns: how far round from where the shot was laid the picture has gone with the men, how much wider it is
		 * for them, and the seconds the barrel has pointed at the camera. */
		Vec Follows;
		double Widens = 0.0, Into = 0.0;
		bool bRiding = false;
		SeaLiveEye::Shot Last;
		std::vector<Beat> Beats;
		/** The last shots, newest last: what and of whom; and the seconds of film run, and when it last rose over the fleets. */
		std::vector<std::pair<Kind, int>> Shown;
		/** The last forty pictures: how, whose ship, of what kind and length, and from what bearing off her bow. Two sisters shown the
		 * same way are the same picture twice. */
		struct Portrait
		{
			Kind What = Kind::Alongside;
			int Side = 0;
			std::string Class;
			double Long = 0.0, Bear = 0.0;
			bool Is(Kind How, int Whose, const std::string& Of, double Reach) const { return What == How && Side == Whose && Class == Of && std::fabs(Long - Reach) < 2.0; }
		};
		std::vector<Portrait> Portraits;
		/** What a place loses for a picture of her, or of a sister of hers, from nearly the same bearing; and what a moment does. */
		double Again(const Take& Of, const SeaShow::ShipOut& Ship, double Long) const;
		double Told(Kind What, const SeaShow::ShipOut& Ship, double Long) const;
		/** From what bearing off her bow a shot begins, radians. */
		static double OffBow(const Take& Of, const SeaShow::ShipOut& Ship);
		int Opens = -1; // (which opening this film has)
		double Film = 0.0, RoseAt = -1.0e9;
		/** The guns that fire now, when a gun's crew was last shown (seconds of film), the ships whose men have been
		 * shown leaving them, and how the ship they are on lay last. */
		std::vector<std::pair<int, int>> Guns;
		double CrewAt = -1.0e9;
		double Silent = 0.0; // (for so long the gun filmed has not fired)
		std::vector<int> Left;
		std::vector<SeaShow::Show::Leaver> Leaving;
		double Comes = -1.0;
		double SoughtRail = -1.0e9; // (when a rail was last sought for the men of a ship that is seen going down, in seconds of film)
		/** When each ship's end began (the show's word), the acts of theirs already shown (ship's key times 2 and the act), the ships
		 * whose end has had a picture, and how many of those small ships had. */
		std::map<int, std::pair<double, std::string>> EndsAt;
		std::vector<int> Acted, Ended;
		int SmallEnds = 0;
		/** Every bow in the sea, watched; one that is to be the next picture is all but there; when such a picture was last shown,
		 * and one of a deck drenched (seconds of film). */
		SeaPlunge::Watch Bows;
		bool bSeaComes = false, bFought = false; // (bFought: somebody has fired)
		double PlungeAt = -1.0e9, DrenchAt = -1.0e9;
		/** Where on their ships the last six of those were made from (Aboard::Water::Before). */
		std::vector<Vec> DrenchedFrom;
		int DrenchOn = -1; // (the ship it was on last)
		/** The shells that went into the sea in this moment and whose water falls on whatever is close by. */
		struct Wet
		{
			double T = 0.0, X = 0.0, Y = 0.0, High = 0.0;
		};
		std::vector<Wet> Wets;
		double SoughtAt = -1.0; // (the last frame, in seconds of film, in which a place aboard was sought for one)
		/** The hits of this moment that her men feel; when a deck was last shown struck, and a hose (seconds of film); the ship each
		 * was on, and where the last of them were made from (Aboard::Hit::Before). */
		struct Landed
		{
			int Key = -1;
			double T = 0.0, Size = 0.0;
		};
		std::vector<Landed> Blows;
		double BlowAt = -1.0e9, HoseAt = -1.0e9, SoughtHose = -1.0e9, LookedHoses = -1.0e9;
		std::vector<int> Hosing; // (whose parties fight a fire, looked at twice a second)
		int BlowOn = -1, HoseOn = -1;
		std::vector<Vec> BlownFrom, HosedFrom;
		/** The way smoke goes over a ship's deck, in her own frame. */
		static Vec LeeOf(const SeaLiveEye::Seen& In, const SeaShow::ShipOut& Ship, double Pace);
		Aboard::Frame Deck;
		unsigned Turn = 0;
	};
}
