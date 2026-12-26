// A collision, filmed (release 2, the Battle rules card's row "flyCrashFilm"; AIR-SCENE.md item 202). A plane going down can
// strike another (item 199, Show::SetCrashes): a wing torn off, a bomber broken in two. From the strategy camera, most of a
// kilometre off, that is a few dots that touch. Here the camera is taken for one of them, once a battle, in one take: off the
// side of the bomber that is about to be struck, some three air seconds before, she large in the picture and the one coming
// down at her in it too; it flies on beside her until they meet, and stays with what is left of her as it goes, until the
// first of her crew leaves her (a crew that bails out, filmed, AirBailFilm, may begin there) or she has drawn away below.
// It only looks: who is struck, when and what breaks is the show's (Show::CrashesToCome). As the bomb run's eye
// (AirDesk::BombEye) it is only for the strategy camera, and a hand on the camera gives it up.
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <vector>

class AirCrashFilm
{
public:
	/** Films a battle. */
	static constexpr int FilmsMost = 1;
	/** Real seconds: since a hand was last on the camera; the longest it may all last. */
	static constexpr double QuietS = 6.0, MostS = 24.0;
	/** Begun where they are to meet between these many air seconds from now; and given up where they have not by so long after. */
	static constexpr double LeastS = 1.3, AheadS = 2.9, LateS = 1.6;
	/** Air seconds with what is left of her; or until this long after the first of her crew has left her, but no less than ThenS. */
	static constexpr double AfterS = 3.4, LeftS = 0.2, ThenS = 1.5;
	/** Where the eye is tried: how far off her (her spans), how high round her and how far round from her nose (degrees). */
	static constexpr double Offs[3] = { 2.3, 2.8, 3.4 };
	static constexpr double Highs[8] = { -36.0, -24.0, -12.0, -3.0, 6.0, 15.0, 25.0, 36.0 };
	static constexpr double RoundStep = 20.0;
	/** Nobody nearer it than this many of its spans, nor than so many metres; he who comes down stays farther off yet. */
	static constexpr double ClearSpans = 1.1, ClearM = 26.0, HisSpans = 1.5;
	/** Round her, degrees an air second; the lens, degrees across. */
	static constexpr double RoundDeg = 1.6, Lens = 48.0;
	/** Before they meet, how far from the middle of the picture he and she are let go (1: its edge), where both fit in it. */
	static constexpr double HimOff = 0.8, HerOff = 0.58;
	/** Once she is struck: how much of her way down and back the eye goes with her, and how stiff the spring is that takes it there. */
	static constexpr double GoWith = 0.5, WithStiff = 1.6;
	/** One less than SmallM across, a medium bomber or a fighter, is filmed from so near that her wreck is out of the picture before
	 * the eye has turned after it: it goes with her nearly all the way, and past others as near as this (of what is kept clear). */
	static constexpr double SmallM = 28.0, GoWithSmall = 0.92, WithStiffSmall = 3.0, RoomSmall = 0.85;
	/** Air seconds it takes to slow where that way is not clear; and how far off the middle her wreck ends the shot (1: the edge). */
	static constexpr double OpenS = 0.5, OutAt = 0.85;
	/** And no nearer to her than so many of her spans, where she comes round toward it. */
	static constexpr double OffHer = 1.9;
	/** How stiff the springs are that turn the eye (an air second), and the most it turns (degrees an air second). */
	static constexpr double TurnStiff = 5.0, TurnMost = 52.0;
	/** The eye keeps this high over the ground or the sea (metres), and this far from the deck of cloud. */
	static constexpr double LowM = 30.0, DeckM = 90.0;

	/** What the scene tells it each frame. */
	struct Told
	{
		double Real = 0.0;     // the real seconds of this frame the clock ran in (0 while it is held)
		double QuietFor = 0.0; // real seconds since his hand was last on the camera
		bool bFree = true;     // the strategy camera is his, and no other shot has it
		bool bSoon = false;    // another shot is about to have it: none is begun
		AirShow::Vec Sun;      // the way to the sun (none: no side is chosen for its light)
		double Base = 0.0;     // the cloud deck's underside (metres; its top is the show's CloudTop, 0 no deck)
	};

	/** Whether it is about to begin: none is taken yet, and somebody comes down on a bomber so many air seconds from now at the
	 * most. The picture is not cut elsewhere just before (AirRoam). */
	static constexpr double CrashSoonS = 6.0;
	bool Waits(const AirShow::Show& Show, double Within = CrashSoonS) const;
	/** Each frame once the show has advanced. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return bOn; }
	/** His hand on the camera: ended, and none taken again this battle. */
	void GiveUp();
	bool Over() const { return bOver; }

	/** For the log and the tests: each film, the air seconds it began, they met and it ended (-1 not), and who struck whom. */
	struct Taken
	{
		double From = -1.0, MetAt = -1.0, Till = -1.0;
		int Faller = -1, Bomber = -1;
	};
	std::vector<Taken> All;

private:
	using Vec = AirShow::Vec;
	AirDesk::BombEye::Shot Out;
	bool bOn = false, bOver = false;
	int Him = -1, Her = -1;
	double LastAir = -1.0, Shown = 0.0, Due = 0.0, Wide = 30.0; // (Wide: her span)
	Vec At, Going;           // her place, and her way (metres an air second); once she is struck, where she would be had she flown on
	Vec Went;                // her way as she really flew it, the last frame before she was struck
	Vec Rest;                // and what is left of her
	Vec With, WithGoing;     // how far the eye has gone with that
	double Open = 1.0;       // and how clear the way on with it is (0 to 1)
	Vec Stand;               // from her to the eye
	Vec Way, Turning;        // the way the eye looks, and how that turns

	bool Begin(const AirShow::Show& Show, const Told& Now, double Air);
	bool Film(const AirShow::Show& Show, double Air, double Step);
	void Turn(const Vec& To, double Step);
	void End(double Air);
};
