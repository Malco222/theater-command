// The first attack, filmed (release 2, the Battle rules card's row "flyClashFilm"; AIR-SCENE.md item 201). The moment an air
// battle turns on, enemy fighters going in at a formation of bombers, was seen from the strategy camera alone, a kilometre
// off, where a fighter is a dozen pixels. Here the camera is taken for it, once a battle, in up to four takes:
//  - behind a fighter as he goes in, the formation growing before him;
//  - beside the bomber he comes at, off her far side: she large in the picture and he beyond her, larger and larger, his guns
//    firing, until he rolls away under her;
//  - behind another who goes in after him, where one does, until he has fired and breaks away;
//  - and off the side of one of the bombers, those about her beyond her in the picture, as they fly on.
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
	/** What is on: behind the first; beside the bomber; behind the next; and along the bombers as they fly on. */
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
	/** Set on fire on the wing away from the eye, she hides it behind her body: once he who came at her is past, the eye goes over
	 * her back, or under her, to this high round her (degrees), in so long, and stays so long from when it sets off, FireMostS
	 * beside her in all at the most (air seconds). A fire nearer her middle than FireOffM (metres) hides from no side; and over her back is gone where that is no
	 * more than FireOver degrees farther. She who burns is kept so far (her spans) before the middle, her smoke behind it. */
	static constexpr double FireHigh = 30.0, FireS = 2.2, FireStayS = 3.8, FireMostS = 8.0, FireOffM = 1.5, FireOver = 12.0, FireBack = 0.25;
	/** No take is cut from sooner than this, nor is one flown behind for longer (air seconds). */
	static constexpr double TakeLeastS = 1.4, BehindMostS = 6.0;
	/** The next is one with this many others within NearM of his bomber, to end with (metres). */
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
	 * from the middle of it, nor farther below or above it (degrees). */
	static constexpr double BothMost = 32.0, HimOff = 17.0, HimUnder = 12.0;
	/** Behind him no longer than this after he has broken away; nor nearer to one of them than NearS of the eye's way goes, past
	 * her by RestM and RestSpans of her spans (air seconds, metres). */
	static constexpr double BrokeS = 0.35, NearS = 0.5, RestSpans = 1.7, RestM = 44.0;
	/** Along them, for so long (air seconds): how far off the one it is beside (her spans), how high round her and how far round
	 * from her nose (degrees), each tried by as many of them as are nearest the one he went for; the lens, degrees across; and
	 * how fast it draws back from her (of how far off it is, an air second). No fewer of the others in it than AlongLeast. */
	static constexpr double AwayS = 3.1;
	/** (So many air seconds more at the most where another shot is to have the picture at once: his own would stand for a blink between them.) */
	static constexpr double LingerS = 2.2;
	static constexpr double AlongOffs[2] = { 2.0, 2.7 };
	static constexpr double AlongHighs[4] = { -14.0, -6.0, 3.0, 12.0 };
	static constexpr double AlongStep = 24.0, AlongLens = 52.0, DrawBack = 0.05;
	static constexpr int AlongOf = 6, AlongLeast = 3;
	/** How stiff the springs are that turn the eye (an air second), and the most it turns (degrees an air second). */
	static constexpr double TurnStiff = 4.2, TurnMost = 52.0;
	/** Along them, no farther from the middle of the picture than this is she (degrees). */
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
		bool bNear = false;    // another is to have it within a few seconds: its last shot stays until then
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

	/** For the log and the tests: each film, the air seconds it began, was beside her, he was past, went in with the next, was
	 * along them and ended (-1 not yet), and whom it was with. */
	struct Taken
	{
		double From = -1.0, BesideAt = -1.0, PastAt = -1.0, NextAt = -1.0, AwayAt = -1.0, Till = -1.0;
		int First = -1, Bomber = -1, Next = -1, Second = -1, Last = -1; // who came first, and at whom; who came next, and at whom; and off whom it ended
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
	double FireAt = -1.0;     // the air second the eye set off to see the fire on her (-1: none, or he still comes)
	double HighFrom = 0.0, HighTo = 0.0; // and how high round her the eye was then, and goes to (radians)
	Vec At, Going;           // the bomber the eye is beside, or where she would be had she flown on
	Vec Stand;               // from her to the eye
	Vec Way, Turning;        // the way the eye looks, and how that turns (an air second)
	Vec Nose;                // the way the fighter gone in with flies, eased
	double Hand = 1.0;       // the side of him the eye is on
	Vec EyeGoing;            // metres an air second
	double BrokeAt = -1.0;   // the air second he it is behind broke away (-1: he goes in)

	static std::vector<Run> Runs(const AirShow::Show& Show);
	bool Follow(const AirShow::Show& Show, const Told& Now, double Air, Take As, double Least, double Most);
	bool GoNext(const AirShow::Show& Show, const Told& Now, double Air);
	bool StandBy(const AirShow::Show& Show, const Told& Now, double Air);
	bool Behind(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	bool Beside(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	void SeeFire(const AirShow::Show& Show, const Told& Now, const AirShow::PlaneOut& Her, double Air);
	bool GoAlong(const AirShow::Show& Show, const Told& Now, double Air);
	bool Along(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	Vec LookAlong(const AirShow::Show& Show, const Vec& EyeAt, const Vec& Hers) const;
	void Turn(const Vec& To, double Step);
	void End(double Air);
};
