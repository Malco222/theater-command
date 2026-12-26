#pragma once

#include "Battle/FreeEye.h"
#include "Battle/SeaAdmiral.h"
#include "Battle/SeaDeckEye.h"
#include "Battle/SeaFreeEyeGlue.h"
#include "Battle/SeaShow.h"

#include <functional>
#include <vector>

/**
 * The camera of a sea battle he commands (release 2, the row "seacommand"; Battle/SEA-LIVE.md): the free eye (Battle/FreeEye,
 * never edited here) in his hands over a fleet that steams away under it. It opens low beside his flagship, cranes up over
 * his fleet, goes where the desk sends it, follows a ship, rides with her, or looks from deck height, and gives way to the
 * film and takes over from it.
 *
 * Like a cameraman on a boat that keeps pace with the ships: left alone he keeps what he looks at in the picture, at every
 * speed of the battle, and he never lets his boat be run down.
 *
 * The wheel stops ArmNear from what he looks at. Where that is a ship with a living crew, turned on it brings him alongside
 * her, among her men (Battle/SeaDeckEye), until he turns it back, is sent elsewhere, or she is no place to be beside.
 *
 * Plain C++, no engine: Tools/sea_live flies it through whole battles. Axes as FreeEye's: X east, Y north, Z up, metres.
 */
namespace SeaLiveEye
{
	using FreeEye::Vec;

	/** The ships he may go alongside: what her model gives by a ship's key, null for one without a living crew. */
	struct Decks
	{
		const SeaDeckEye::Shape* (*Of)(const void* Context, int Key) = nullptr;
		const void* Context = nullptr;
	};

	/** Whether a fire burns aboard a ship now, by her key, where the scene draws them; Of null: not known. */
	struct Flames
	{
		bool (*Of)(const void* Context, int Key) = nullptr;
		const void* Context = nullptr;
	};

	/** Where the great turrets on a ship's middle line stand, metres ahead of amidships, by her key; Of null, or false: not known. */
	struct Turrets
	{
		bool (*Of)(const void* Context, int Key, std::vector<double>& Ahead) = nullptr;
		const void* Context = nullptr;
	};

	/** What the scene gives it each frame. */
	struct Seen
	{
		/** The ships as drawn this frame, and which leads a piece. */
		const SeaShow::Show* Show = nullptr;
		const SeaFreeEye::Lengths* Long = nullptr;
		Decks Beside;
		Flames Alight;
		Turrets Great;
		/** His side: 0 the attacker, 1 the defender. */
		int MySide = 0;
		double RealDt = 0.0;
		/** Battle seconds a real second this frame: 0 held. */
		double Pace = 1.0;
		double Aspect = 16.0 / 9.0;
		/** The drawn sea; null: its still face. */
		const FreeEye::World* Sea = nullptr;
		double BoardSize = 20000.0;
		/** Where that board's south-west corner lies: a convoy's night has it go north with the convoy. */
		double BoardX = 0.0, BoardY = 0.0;
		/** A convoy's night (SeaNightClock.h): that board lies round the convoy, and the convoy is what the film is about. */
		bool bConvoy = false;
		/** SeaFreeEye::Ceiling for this battle's sky. */
		double Ceiling = SeaFreeEye::EyeMost;
	};

	/** The picture: from, toward, degrees across, and whether it jumped there (no blur across it). */
	struct Shot
	{
		Vec Eye, Look;
		double Lens = SeaFreeEye::LensNear;
		bool bCut = false;
		/** Degrees the camera leans over, plus its right side down: a boat's roll, a ship's heel (only the film's grand shots). */
		double Roll = 0.0;
	};

	/** The sea and every hull on it as one floor for the eye, sloping up round each ship: one that steams over the place he
	 * stands lifts him over her and never through her. */
	struct Hulls : FreeEye::World
	{
		const FreeEye::World* Sea = nullptr;
		double Floor(double X, double Y) const override { return FloorBut(X, Y, -1); }
		/** The same with one ship left out (her key): for a camera aboard her, or in a boat close beside her. */
		double FloorBut(double X, double Y, int Key) const;
		void Take(const Seen& In);

	private:
		struct Hull
		{
			double X, Y, S, C, Half, Side, High;
			int Key;
		};
		std::vector<Hull> All;
	};

	/**
	 * THE FILM OF A CONVOY'S NIGHT. Its empty hours are cut together from short shots (SeaNightClock.h) and boats lie tens of
	 * kilometres from the ships they hunt: his own view, which stands where he left it, would look at open sea most of the time. So
	 * a night begins on the film, and where his hand took the camera off it (Keeper::Frame), the film has the picture back once he
	 * has touched nothing for a while: at the next cut, never in the middle of what he looks at. Where he left it by its own key, or
	 * went to a ship, it waits for him to ask for it.
	 */
	class NightFilm
	{
	public:
		/** Real seconds for which he has touched nothing. */
		static constexpr double HandsOff = 12.0;
		/** Once a frame, before Keeper::Films. bHand: his hand moves the camera this frame (or his desk has just taken it to a place); bCut: the hours leap in it (or he is out
		 * from under the water in it); bAway: he looks at something of his own that is not the desk's to know (beside a boat). */
		void Frame(SeaAdmiral::Desk& Desk, bool bHand, bool bCut, bool bAway);

	private:
		bool bBegun = false, bOn = false, bHandWas = false, bReturns = false;
	};

	/** Metres from a place on the sea to the nearest hull's side as drawn (0 or less inside it), and whose (its key; -1 none). */
	double NearestHull(const Seen& In, double X, double Y, int* OutKey = nullptr);

	/** His flagship: the heaviest ship of that side still in the fight, the van of his line first, of those Which answers true for
	 * (all, where it is empty). Null: none. */
	const SeaShow::ShipOut* FlagshipOf(const SeaShow::Show& Show, int Side, const std::function<bool(int Key)>& Which = nullptr);

	class Keeper
	{
	public:
		/** The opening: low by his flagship's quarter, looking past her at the enemy. */
		void Open(const Seen& In);
		/** Whether the film gives this frame's picture: while the desk looks at it, and once the battle is over, so the end's
		 * card stands over the ships that are left and not over whatever water his own view was on. Asked once a frame,
		 * before Frame. */
		bool Films(const SeaAdmiral::Desk& Desk, double RealDt);
		/** One frame. What the desk asks of the view is taken from it (and told back: LetGo where a ship cannot be followed),
		 * his hands' sums are spent. Film: the film's picture this frame, given while Films says so; it is then the answer,
		 * until his hand on the camera takes it over where it stands, or the desk leaves it, a cut back to where his own
		 * view has kept (to his fleet, where that has lost his ships). */
		Shot Frame(const Seen& In, SeaAdmiral::Desk& Desk, SeaFreeEye::Hands& Hands, const Shot* Film);
		/** A cut over the empty hours of a night (SeaShow::Leap): the ships have gone on, and his view with them: with the one it
		 * follows or keeps with, else By metres (the convoy's own way). It comes to rest at once where it was going. */
		void Carry(const Seen& In, const Vec& By);

		/** The opening's crane still runs. */
		bool Craning() const { return CraneT >= 0.0; }
		/** The ship it follows, rides with or keeps with (her key), -1 none. */
		int Following() const { return Followed >= 0 ? Followed : With; }
		/** It looks (or is on its way to look) from deck height. */
		bool IsLow() const;
		const FreeEye::Eye& Core() const { return Free; }
		/** The ship he is alongside of (her key), -1 none, and how he stands there. */
		int Alongside() const { return DeckShip; }
		const SeaDeckEye::View& Deck() const { return Beside; }
		/** On the way there, or back from there. */
		bool Swinging() const { return SwayEye.On(); }

		/** The opening's shot: how long it stands low, then how long it takes to rise, real seconds. */
		static constexpr double CraneHold = 2.6, CraneFor = 8.0;
		/** The view over the fleet: tilt, degrees, and the boom, metres. */
		static constexpr double FleetTilt = 13.0, FleetArm = 2100.0;
		/** The nearest he can bring it to what he looks at, metres: a destroyer's bridge fills the picture from there. From
		 * there on, where he looks at a ship with a living crew, the wheel brings him alongside her. */
		static constexpr double ArmNear = 40.0;
		/** And off her again: how far off he then stands. */
		static constexpr double ArmOff = 60.0;

	private:
		/** A way from where the view is to where it is to come to rest, starting as fast as it goes now: smooth in place,
		 * speed and push at both ends (a curve of the fifth order an axis). */
		struct Curve
		{
			double C[3][6] = {};
			double T = 0.0, For = 0.0;
			bool On() const { return T < For; }
			Vec At(double S) const;
			void To(const Vec& From, const Vec& Speed, const Vec& Push, const Vec& End, double Over);
			void Now(Vec& Place, Vec& Speed, Vec& Push) const;
		};

		void Drift(const Seen& In);
		/** His fleet as the opening leaves it: from over it toward the enemy. False: he has no ship left in the fight. */
		bool OverFleet(const Seen& In, double Else, Vec& OutMid, double& OutHeading) const;
		/** A ship of his in the fight stands in his own view's picture, and not a speck. */
		bool HasHis(const Seen& In) const;
		/** The view goes to a place on the board, to come to rest there with a boom of about Arm metres, turned and tilted so
		 * (radians; NaN: as he has it). Near enough it glides; else it is there at once, as a film would cut. */
		void GoTo(const Vec& Place, double Arm, double Heading, double Tilt);
		/** The view keeps with a ship from now on, until his hand slides it off her or it is sent elsewhere (-1: with none). */
		void KeepWith(const SeaShow::ShipOut* Ship);
		void Follow(const Seen& In, SeaAdmiral::Desk& Desk, FreeEye::Input& Feed);
		void Low(const Seen& In, int Piece);
		void Crane(double Dt);
		/** The wheel brings the view in or takes it out past ships that stand in its way: the least height the floor under the eye
		 * must have now, so that it has begun to climb a second before the first of them and goes over her in one swing. */
		double ClimbBy(const Seen& In, double Dt);
		/** Her shape, where she is a ship to be alongside of: a living crew, in sight, not listing far, not dived, no haste. */
		const SeaDeckEye::Shape* ShapeOf(const Seen& In, const SeaShow::ShipOut* Ship) const;
		/** The ship under what he looks at, or else in the middle of his picture (null: he looks at the sea). */
		const SeaShow::ShipOut* LookedAt(const Seen& In) const;
		/** The wheel turned on past the nearest: alongside. */
		bool TurnsNearer(const Seen& In, const FreeEye::Input& Feed);
		void GoAlongside(const Seen& In, SeaAdmiral::Desk& Desk, const SeaShow::ShipOut& Ship, const SeaDeckEye::Shape& Shape);
		/** Off her: his own view again, some way off the place he looked at, by a cut or swung out to it. */
		void LeaveDeck(const Seen& In, bool bCut);
		/** One frame alongside. False: he has left her, and his own view goes on. */
		bool DeckFrame(const Seen& In, const FreeEye::Input& Feed, double Dt, Shot& Out);
		/** The picture on its way from one of the two views to the other: what it is still off the new one is added, and
		 * the eye kept out of the ship it swings beside. */
		void Sway(const Seen& In, double Dt, Shot& Out);
		/** The picture's way over to the new view's (Eye, Look; Drift, the ship's own speed, which both have), so long in
		 * seconds: or a cut, as a film would, where that is far or a ship lies in it. */
		void SwayTo(const SeaDeckEye::Lying& Lies, const SeaDeckEye::Shape& Shape, const Vec& Eye, const Vec& Look, const Vec& Drift, double Over);
		static constexpr double SwayMost = 170.0;
		/** The picture as it goes out: the cut that is owed, the sway, the lens (Want, degrees across), and kept as the last. */
		Shot Taken(const Seen& In, double Want, double Dt, Shot Out);
		const SeaShow::ShipOut* Lead(const Seen& In, int Piece) const;
		double LongOf(const Seen& In, const SeaShow::ShipOut& Ship) const;
		/** The way (radians) from a place to the ships of the other side he has found, the near ones counting most. */
		double TowardEnemy(const Seen& In, const Vec& From, double Else) const;

		FreeEye::Eye Free;
		/** The sea, and that least height over it. */
		struct Swell : FreeEye::World
		{
			const FreeEye::World* Sea = nullptr;
			double Least = -1.0e9;
			double Floor(double X, double Y) const override;
		};
		Swell Climb;
		/** The boom last frame; how far the climb has come, metres, and how fast it goes. */
		double ArmWas = 0.0, Climbed = 0.0, Climbing = 0.0;
		Hulls Floor;
		/** The water's own mark the view stands on while no ship is followed: it moves with the ships he looks at. */
		Vec Water;
		/** Those ships' way, metres a battle second. */
		double DriftX = 0.0, DriftY = 0.0;
		/** The one ship it keeps with instead (her key, -1 none), and where she was last frame. */
		int With = -1;
		double WithX = 0.0, WithY = 0.0;
		Curve Glide;
		/** The opening: seconds since it began (below 0: done), and the view it goes from and to. */
		double CraneT = -1.0, CraneH[2] = {}, CraneTilt[2] = {}, CraneZoom[2] = {};
		Vec CraneTo;
		bool bCraneGone = false;
		/** What he looked from before he went low or aboard (tilt, zoom), to come back to. */
		double BackTilt = 0.0, BackZoom = 0.0;
		bool bBack = false;
		SeaAdmiral::View Was = SeaAdmiral::View::Fleet;
		int WasPiece = -1, Followed = -1;
		/** Aboard a ship: the way the view takes for hers, radians, and how fast it turns; at most this many degrees a second. */
		double RideHead = 0.0, RideTurn = 0.0;
		static constexpr double RideFastest = 12.0;
		double Lens = SeaFreeEye::LensNear, LensSwing = 0.0, AspectFitted = 0.0;
		bool bOpen = false, bOwedCut = false, bFilmed = false;
		/** Real seconds the battle has been over with the camera left alone (below 0: his hand was on it). */
		double OverFor = 0.0;
		/** Real seconds the film has been in the picture. */
		double FilmFor = 0.0;
		/** On its way down to a ship from high up: it comes down only when most of the way is behind it, clear of the masts
		 * between (the tilt and the zoom it comes down to). */
		double DownTilt = 0.0, DownZoom = 0.0;
		bool bDown = false;
		/** Alongside a ship: which (her key, -1 none), and the view there; how far the wheel has been turned on at the nearest. */
		SeaDeckEye::View Beside;
		int DeckShip = -1;
		double TurnedOn = 0.0;
		/** From the one view to the other: what the picture is still off the new one (its eye, what it looks at), and the ship
		 * it swings beside. */
		Curve SwayEye, SwayLook;
		int SwayShip = -1;
		/** This frame's step, real seconds. */
		double FrameDt = 0.0;
		/** The last picture, and how fast it went (metres a second), good or not (a cut, the first). */
		Vec LastEye, LastLook, SpeedEye, SpeedLook;
		bool bLast = false;
	};
}
