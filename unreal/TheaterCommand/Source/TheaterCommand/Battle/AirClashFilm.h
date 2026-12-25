// The first attack, filmed (release 2, the Battle rules card's row "flyClashFilm"; AIR-SCENE.md item 201). The moment an air
// battle turns on, enemy fighters going in at a formation of bombers, was seen from the strategy camera alone, a kilometre
// off, where a fighter is a dozen pixels. Here the camera is taken for it, once a battle, in three takes:
//  - behind a fighter as he goes in, the formation growing before him;
//  - beside the bomber he comes at, off her far side: she large in the picture and he beyond her, larger and larger, his guns
//    firing, until he rolls away under her;
//  - behind another who goes in after him, where one does: as he fires the eye slackens and lets him go, he dives away under
//    them, and it comes to rest close off the bombers and looks along them.
// As the bomb run's eye (AirDesk::BombEye) it is only for the strategy camera, and a hand on the camera gives it up. It reads
// what the show draws and changes nothing in it: who goes in at whom, when, and what comes of it is the battle's.
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <vector>

class AirClashFilm
{
public:
	/** What is on: behind the first; beside the bomber; behind the next; let go of him, and come to rest off the bombers. */
	enum class Take { None, First, Beside, Next, Away };

	/** A formation of fewer bombers (within BoxM of the one gone for) is not filmed. Films a battle. */
	static constexpr int BoxLeast = 5, FilmsMost = 1;
	static constexpr double BoxM = 1500.0;
	/** Real seconds: since a hand was last on the camera; the longest it may all last. */
	static constexpr double QuietS = 6.0, MostS = 40.0;
	/** A fighter rolls away from his bomber some 130 to 420 metres off: what follows is counted in air seconds before he is
	 * this near her. The first is gone in with where he is between these; cut from to her side at CutS. */
	static constexpr double BreakM = 400.0, FirstMostS = 5.0, FirstLeastS = 2.6, CutS = 1.3, CutLeastS = 0.35;
	/** Air seconds: held beside her once he is past; so much longer waited there for another; and he is between these. */
	static constexpr double PastS = 1.4, WaitS = 1.1, NextMostS = 4.2, NextLeastS = 2.0;
	/** With nobody brought down she is not stayed beside for longer (air seconds). */
	static constexpr double BesideMostS = 5.8;
	/** Where he has brought her down she is watched as she goes, for so long (air seconds), or until this long after the first
	 * of her crew has left her: AirBailFilm's shot begins there (its FirstS), and has what is about her men in hand. */
	static constexpr double FellS = 2.6, LeftS = 0.2;
	/** No take is cut from sooner than this, nor is one flown behind for longer (air seconds). */
	static constexpr double TakeLeastS = 1.4, BehindMostS = 6.0;
	/** Who is let go of is one with this many others within NearM of his bomber, to come to rest off (metres). */
	static constexpr int NearLeast = 3;
	static constexpr double NearM = 320.0;
	/** Whose way passes the bomber by farther than this is not going in at her (metres); nor one that closes slower (metres an air second). */
	static constexpr double MissM = 350.0, CloseLeast = 90.0;
	/** The eye beside her: how far off (her spans), how high round her and how far round from straight behind her as he sees
	 * her (degrees), each tried; no other aircraft nearer it than this many of its spans, nor than so many metres. */
	static constexpr double Offs[3] = { 1.7, 2.2, 2.8 };
	static constexpr double Highs[6] = { -14.0, -6.0, 3.0, 12.0, 22.0, 34.0 };
	static constexpr double Rounds[6] = { 0.0, 15.0, 30.0, 45.0, 60.0, 78.0 };
	static constexpr double ClearSpans = 1.1, ClearM = 26.0;
	/** Round her, degrees an air second; the lenses, degrees across. */
	static constexpr double RoundDeg = 1.4, BesideLens = 44.0, WithLens = 52.0;
	/** The eye behind him, metres: back along his way, up, and to a side. */
	static constexpr double BackM = 27.0, UpM = 6.5, SideM = 7.5;
	/** Both in one picture: from there he and the bomber are no farther apart than this to begin with, and he is never farther
	 * from the middle of it (degrees). */
	static constexpr double BothMost = 32.0, HimOff = 17.0;
	/** It lets go of him where, slackening over SlackS air seconds, it comes to rest this far off the first bomber in its way
	 * (her spans, metres at least), and is held there until AwayS after it let go. Where he turns away early it goes on to
	 * them by itself, slackening over SlackMostS at the most, and is given that much longer; farther out than FarM more
	 * than that brings it there is nothing to see. */
	static constexpr double SlackS = 1.95, SlackMostS = 4.2, FarM = 450.0, RestSpans = 1.7, RestM = 44.0, AwayS = 4.8;
	/** How stiff the springs are that turn the eye (an air second), and the most it turns (degrees an air second). */
	static constexpr double TurnStiff = 4.2, TurnMost = 52.0;
	/** Let go of him, no farther from the middle of the picture than this is she (degrees). */
	static constexpr double OffMiddle = 13.0;
	/** The eye keeps this high over the ground or the sea (metres), and all of it this far from the deck of cloud. */
	static constexpr double LowM = 16.0, DeckM = 90.0;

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

	/** Each frame once the show has advanced. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return What != Take::None; }
	Take Of() const { return What; }
	/** The bomber it is beside, or that he it is behind goes for (-1 none). */
	int Her() const { return On() ? Prey : -1; }
	/** His hand on the camera: ended, and none taken again this battle. */
	void GiveUp();
	bool Over() const { return bOver; }

	/** For the log and the tests: each film, the air seconds it began, was beside her, he was past, went in with the next, let
	 * go of him and ended (-1 not yet), and whom it was with. */
	struct Taken
	{
		double From = -1.0, BesideAt = -1.0, PastAt = -1.0, NextAt = -1.0, AwayAt = -1.0, Till = -1.0;
		int First = -1, Bomber = -1, Next = -1, Second = -1; // who came first, and at whom; who came next, and at whom
	};
	std::vector<Taken> All;

private:
	using Vec = AirShow::Vec;
	/** One going in at a bomber: how long until he is nearest her and how near, as both go now. */
	struct Run
	{
		const AirShow::PlaneOut* Him = nullptr;
		const AirShow::PlaneOut* Her = nullptr;
		Vec Goes, HersGoes;
		double Off = 0.0, Closing = 0.0, Miss = 0.0;
		double In = 0.0, Pass = 0.0; // air seconds until he is BreakM off her, and until he is as near as he would come
		int Near = 0;
	};
	AirDesk::BombEye::Shot Out;
	Take What = Take::None;
	bool bOver = false;
	double LastAir = -1.0, Shown = 0.0;
	int Lead = -1, Prey = -1; // the fighter it is with, or who comes at her; and the bomber
	double Since = 0.0;       // the air seconds the take began
	double FellAt = -1.0;     // and she went down, beside her (-1: she flies)
	double Sinks = 0.0;       // the eye after her, metres an air second (down is less than none)
	Vec At, Going;           // the bomber the eye is beside, or where she would be had she flown on
	Vec Stand;               // from her to the eye
	Vec Way, Turning;        // the way the eye looks, and how that turns (an air second)
	Vec Nose;                // the way the fighter gone in with flies, eased
	double Hand = 1.0;       // the side of him the eye is on
	Vec EyeGoing;            // metres an air second
	Vec Rest, Slack;         // where the eye comes to rest off the bomber he went for, and how far it still is from there
	double SlackFor = 1.0;

	static std::vector<Run> Runs(const AirShow::Show& Show);
	bool Follow(const AirShow::Show& Show, const Told& Now, double Air, Take As, double Least, double Most);
	bool GoNext(const AirShow::Show& Show, const Told& Now, double Air);
	bool StandBy(const AirShow::Show& Show, const Told& Now, double Air);
	bool Behind(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	bool Beside(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	bool LetGo(const AirShow::Show& Show, double Air, double Step);
	void Turn(const Vec& To, double Step);
	void End(double Air);
};
