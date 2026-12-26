// The attacks on ships, filmed (release 2, the Battle rules card's row "flyShipFilm"; AIR-SCENE.md item 149). The strategy
// camera holds the formations, so the two moments a raid on a fleet is for were never seen: torpedo planes in low over the
// sea, and a dive bomber going down on the ship she hits. Here the strategy camera is taken for each:
//  - the torpedo run, once a battle, in one take: behind the torpedo plane that passes nearest the ship that is struck, past
//    her at that ship, from a few seconds before the drop, in through the flak, until the torpedo has gone home;
//  - the dive, twice at the most: behind a dive bomber whose bomb will strike, down past her at the ship; as she pulls out a
//    cut to an eye low over the sea, off the ship's side, for the bomb. The second only for a ship's end.
//  - the ship alone, as she is struck by any other bomb or torpedo (26 December 2026): a cut to the same eye off her side a
//    moment before, so that a strike of dives alone, the level bombers' sticks, and what follows a torpedo run are seen.
// As the bomb run's eye (AirDesk::BombEye) it is only for the strategy camera, and a hand on the camera gives it up.
// It needs "Ships are struck as the bombs land" (Show::SetShipStruck): without it no bomb is known to strike.
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <functional>
#include <map>
#include <vector>

class AirShipFilm
{
public:
	/** What is on: the torpedo run; the dive, behind her; the ship as the bomb comes down. */
	enum class Take { None, Torpedoes, Dive, Ship };

	/** Air seconds: the torpedo take begins once the battle has told whom the torpedoes strike, no more than RunLeadS before
	 * the drop, and with no less than RunLeastS left to the hit; where they strike nothing near, at the drop, for RunMissS.
	 * A ship farther ahead than ReachM is not one they are seen to strike. */
	static constexpr double RunLeadS = 3.0, RunLeastS = 5.0, RunMissS = 7.0, ReachM = 3000.0;
	/** Air seconds before she lets go that the dive is joined, at the most and the least; how long she is followed after. */
	static constexpr double DiveLeadS = 4.6, DiveLeastS = 1.6, DiveAfterS = 1.4;
	/** Real seconds: held after the ship is struck, and where that ends her; after a bomb that missed after all; between
	 * one take and the next; since his hand was last on the camera; and the longest a take may last. */
	static constexpr double StruckS = 5.0, EndedS = 7.5, MissedS = 3.0, RestS = 8.0, QuietS = 6.0, MostS = 75.0;
	/** How many dives, and torpedo runs, a battle; and ships struck with neither before them. */
	static constexpr int DivesMost = 2, RunsMost = 1, StrikesMost = 4;
	/** A ship alone: air seconds before she is struck that she is cut to, at the most and the least; one more worth the
	 * seeing due this much later is waited for; real seconds between one take and hers; and how long the ship before her is
	 * held once struck, and once that ended her, before the picture may go over. */
	static constexpr double StrikeLeadS = 2.2, StrikeLeastS = 0.7, StrikeWaitS = 3.0, StrikeRestS = 1.0, HeldS = 3.0, HeldEndS = 4.5;
	/** The eye behind an aircraft, in her spans (at least LeastSpan metres): beyond her on the line from the ship, and off
	 * that line to one side and up, so that she stands low and beside the middle and the ship by her. */
	static constexpr double Beyond = 5.5, Aside = 0.95, Above = 0.6, LeastSpan = 12.0;
	/** No other aircraft nearer the eye than this many of her spans; and a torpedo plane this far behind the foremost of her
	 * group is not flown with (metres). */
	static constexpr double Clear = 2.2, BehindM = 400.0;
	/** The torpedo take's eye: never lower than this over the sea; let go of the aircraft where it is this many of the ship's
	 * lengths off her, that she still fits the picture, and as she is struck: it then loses its way in about GlideS air
	 * seconds. An aircraft that would be over the ship's end within OffShipM as she is struck is not flown with. */
	static constexpr double LowM = 12.0, StopLongs = 1.95, OffShipM = 130.0, GlideS = 1.1;
	/** The ship's eye: this many of her lengths off her, within these metres; as high, and looking as far up her smoke, as
	 * these shares of that; round her this many degrees an air second. */
	static constexpr double ShipLongs = 2.3, ShipNearM = 320.0, ShipFarM = 640.0, ShipHigh = 0.11, ShipLookUp = 0.095, ShipRoundDeg = 0.9;
	/** The lenses, degrees across: behind an aircraft, and off the ship. */
	static constexpr double RunLens = 42.0, DiveLens = 42.0, ShipLens = 46.0;
	/** Air seconds in which the eye goes over from one ship to another. */
	static constexpr double SwingS = 0.9;

	/** What the scene tells it each frame. */
	struct Told
	{
		double Real = 0.0;     // the real seconds of this frame the clock ran in (0 while it is held)
		double QuietFor = 0.0; // real seconds since his hand was last on the camera
		bool bFree = true;     // the strategy camera is his, and no other shot has it (but the bomb run's eye: the next two)
		bool bBombs = false;   // the bomb run's eye has it: none is begun, and what is on ends
		bool bLends = false;   // that eye watches its bombs fall, and lends the picture for a ship that is struck (BombEye::Lends)
		AirShow::Vec Sun;      // the way to the sun (none: no side of the ship is chosen for its light)
		/** Whether one point is seen from another: no cloud between them. None: always. */
		std::function<bool(const AirShow::Vec&, const AirShow::Vec&)> Seen;
	};

	/** Each frame once the show has advanced, before its effects are played and cleared. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return What != Take::None; }
	Take Of() const { return What; }
	/** The ship it is on (-1 none). */
	int Ship() const { return On() ? Target : -1; }
	/** His hand on the camera: ended, and none taken again this battle. */
	void GiveUp();
	bool Over() const { return bOver; }

	/** For the log and the tests: each take, the air seconds it began and ended (-1 not yet), what it was behind and on,
	 * and when the ship was struck in it (-1 never). */
	struct Taken
	{
		Take What = Take::None;
		double From = -1.0, Till = -1.0, StruckAt = -1.0;
		int Plane = -1, Ship = -1;
	};
	std::vector<Taken> All;

private:
	using Vec = AirShow::Vec;
	AirDesk::BombEye::Shot Out;
	Take What = Take::None;
	bool bOver = false;
	int Plane = -1, Group = -1, Target = -1, Runs = 0, Dives = 0, Strikes = 0;
	std::map<int, int> Filmed; // (each ship had on, and the most that was seen done to her: WorthOf)
	double LastAir = -1.0, Shown = 0.0, Rested = 1e9, StruckFor = -1.0, GoneAt = -1.0, MissedFor = -1.0, Span = LeastSpan, Side = 1.0, Round = 0.0;
	bool bGlide = false, bEnded = false;
	Vec At, Going;        // the aircraft, or where she would be had she flown on; metres an air second
	Vec EyeAt, EyeGoing;  // the eye, and its way
	Vec Aim;              // what is looked at
	std::map<int, double> DroppedAt; // (each torpedo group's drop, as it was seen)

	bool TryTorpedoes(const AirShow::Show& Show, const Told& Now, double Air);
	bool TryDive(const AirShow::Show& Show, const Told& Now, double Air);
	bool TryStrike(const AirShow::Show& Show, const Told& Now, double Air);
	void Fly(const AirShow::Show& Show, double Step);
	void ToShip(const AirShow::Show& Show, const Told& Now);
	void Begin(Take Which, int InPlane, int InShip, double Air);
	void End(double Air);
};

/**
 * The torpedoes' tracks on the sea (the same row): a torpedo runs unseen at first, then its bubbles show, a white line that
 * draws in on the ship and reaches her side in the moment she is struck; another passes ahead of her bow and one astern.
 * Read from the blows the battle has told (Show::BlowsToCome), so a ship struck by a torpedo always has a track to where she
 * is struck, whichever way the camera looks. Looks only.
 */
class AirTorpedoTracks
{
public:
	using Vec = AirShow::Vec;
	/** Air seconds before a hit that its track is first seen; metres an air second along it (a torpedo's 45 knots and a
	 * little more, the battle's air time running at half the player's); how far past the ship a miss is followed. */
	static constexpr double SeenS = 12.0, RunMps = 32.0, PastM = 260.0;
	/** A miss's way clear of her bow or her stern, metres: at least, and as much more. */
	static constexpr double ClearLeast = 40.0, ClearMore = 45.0;
	/** Ships moored side by side: a track to one of them ends at the outermost, this far off at the most (metres). */
	static constexpr double NestM = 90.0;
	/** The least open sea before her for a track to be drawn, metres: one that strikes, and one that misses. */
	static constexpr double OpenLeast = 32.0, OpenMiss = 160.0;
	/** The least share of a track's way that is across a ship's side, so that none runs along her. */
	static constexpr double AcrossLeast = 0.45;

	struct Track
	{
		int Number = 0, Group = -1, Ship = -1;
		bool bStrikes = false;
		Vec From, To;            // on the sea; To is her side, or where a miss is lost to sight
		double Began = 0.0, Ends = 0.0; // air seconds
		/** Where its head is at an air second (its ends before and after), and its way, metres an air second. */
		Vec At(double Air) const;
		Vec Way() const;
	};

	/** Each frame once the show has advanced. */
	void Watch(const AirShow::Show& Show);
	/** The way from a ship back to where the last torpedo that struck her came from (a unit way across the sea; none: zero). */
	Vec Whence(int Ship) const;
	std::vector<Track> All;

private:
	void Lay(const AirShow::Show& Show, const AirShow::Ship& Her, int Group, const Vec& Way, double Along, double Clear, double Ends, bool bStrikes);
};
