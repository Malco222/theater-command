// A crew that bails out, filmed (release 2, the Battle rules card's row "flyBailFilm"; AIR-SCENE.md item 185). Crews leave
// their aircraft one by one, by their own hatches, and come down under real parachutes (item 176, Battle/AirBail.h); but the
// strategy camera holds the formations from a kilometre off, where a man is less than a dot. Here it is taken for one crew,
// once a battle, in one take:
//  - beside her: off a bomber going down, a little behind and over her, as the first of them leave: from the sunny side, or
//    from wherever none of them is seen before her flames;
//  - with one of them: the next man out is gone out with. She flies on out of the picture (or, slow in a spin by then, goes
//    down behind him, the eye cut to his far side); the eye closes in on him as he falls, is left a little behind as his canopy catches him, draws back until man and canopy fill the picture, and goes
//    slowly round under him, looking up past him at the rest of the raid.
// As the bomb run's eye (AirDesk::BombEye) it is only for the strategy camera, and a hand on the camera gives it up. It reads
// what the show draws and changes nothing in it. It needs the crews of item 176 (Show::SetBail).
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <functional>
#include <vector>

class AirBailFilm
{
public:
	/** What is on: beside the bomber; with one of her men. */
	enum class Take { None, Beside, Man };

	/** Crews of fewer are not filmed: one man over the side of a fighter is over before he is found. */
	static constexpr int MenLeast = 4;
	/** Takes a battle. */
	static constexpr int TakesMost = 1;
	/** Air seconds: begun this long after her first man left, and no later; a second man out by then, and she came apart. */
	static constexpr double FirstS = 0.2, LateS = 0.5;
	/** Air seconds beside her before the next man out is gone out with; and where none comes, before the last one out is. */
	static constexpr double BesideS = 1.0, BesideMostS = 2.6;
	/** Real seconds: with him once his canopy is full; since a hand was last on the camera; the longest it may all last. */
	static constexpr double HoldS = 8.0, QuietS = 6.0, MostS = 45.0;
	/** The eye beside her: behind her along her way and off that line (her spans), and how high over her (degrees; in the
	 * order they are tried in, from the sun's side first: Begin). */
	static constexpr double Behind = 0.42, Aside = 1.4;
	static constexpr double Overs[5] = { 11.0, 22.0, 33.0, 44.0, 54.0 };
	/** Nobody is to look as if he fell through her fire: her flames stream this far from her engine (metres), and the first
	 * two men out are to pass this far to a side of them as the eye sees it (metres, where they are). */
	static constexpr double FlameM = 23.0, FlameHalfM = 2.0, FlameOffM = 2.2;
	/** And a crew who would be seen before her flames for longer than this (air seconds) from everywhere is not filmed. */
	static constexpr double BeforeMostS = 0.25;
	/** As she rolls and dives, the eye rises or sinks round her to keep it so for the next man: degrees an air second. */
	static constexpr double RiseMost = 16.0;
	/** The eye with him, metres off: while he falls, and once his canopy is full; and how far down it looks up from there. */
	static constexpr double FallM = 25.0, HangM = 28.0, FallUp = 0.05, HangUp = -0.06;
	/** Air seconds it takes to come over to him from beside her; and so much more from high over him. */
	static constexpr double DropS = 1.7, DropMoreS = 1.6;
	/** How stiff the springs are that carry the eye with him (an air second): on his way down, round him, and what it looks at. */
	static constexpr double BaseStiff = 3.4, OffStiff = 3.0, SeesStiff = 4.5;
	/** He is flown to from no farther off than this (metres); from farther the eye cuts to him. */
	static constexpr double FlyMostM = 75.0;
	/** And never nearer the bomber than this many of her spans, once it has let go of her. */
	static constexpr double KeepOff = 1.05;
	/** What is looked at: this far up his lines from when his canopy streams (metres), and he this far off the picture's middle. */
	static constexpr double LookUpM = 3.9, OffMiddleM = 4.2;
	/** Round him, degrees an air second; and the lens, degrees across. */
	static constexpr double RoundDeg = 2.2, Lens = 50.0;
	/** Not begun with less than this under her (metres): to the ground or the sea, and to a deck of cloud. */
	static constexpr double HighM = 1200.0, DeckM = 500.0;
	/** Nor of one that goes slower than this over the ground (metres an air second): in a flat spin she and her men come down
	 * side by side, and she would stand between them and the eye. One that has slowed so far while the eye was beside her is
	 * not flown away from but cut away from: to the far side of the man, she going down behind him. */
	static constexpr double FastLeast = 60.0;
	/** No other aircraft nearer the eye than this many of its spans, as far as can be told (metres at least). */
	static constexpr double ClearSpans = 1.5, ClearM = 30.0, AheadS = 6.0;

	/** Nor with a level box this near the target on its way in (metres, level): her doors open some 3 km short of it, and the
	 * bomb run's eye takes the camera then. */
	static constexpr double SoonM = 4600.0;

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

	/** Whether the bomb run's eye is about to begin (within so many metres of its target): a level box of his own, or of the other side's where he has
	 * none, as that eye picks its own. Asked only until that eye has begun. */
	static bool RunSoon(const AirShow::Show& Show, int MySide, double TargetX, double TargetY, double Within = SoonM);

	/** Whether it is about to begin: none is taken yet, and a bomber is going down whose crew, enough of them, goes over the
	 * side within so many air seconds, or whose first man has only just gone. A film that can wait (AirClashFilm) is not begun
	 * then: it would have the camera as they jump, and many a battle has no other such crew. */
	static constexpr double CrewSoonS = 8.0;
	bool Waits(const AirShow::Show& Show, double Within = CrewSoonS) const;

	/** Each frame once the show has advanced. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return What != Take::None; }
	Take Of() const { return What; }
	/** His hand on the camera: ended, and none taken again this battle. */
	void GiveUp();
	bool Over() const { return bOver; }

	/** For the log and the tests: each take, the air seconds it began, went out with a man, saw his canopy full and ended
	 * (-1 not yet), whom it was with and how many got out of her. */
	struct Taken
	{
		double From = -1.0, OutAt = -1.0, FullAt = -1.0, Till = -1.0;
		int Plane = -1, Nth = -1, Men = 0;
	};
	std::vector<Taken> All;

private:
	using Vec = AirShow::Vec;
	AirDesk::BombEye::Shot Out;
	Take What = Take::None;
	bool bOver = false;
	int Plane = -1, Nth = -1;
	double LastAir = -1.0, Shown = 0.0, Began = 0.0, FullFor = -1.0, Side = 1.0, Span = 30.0, OverHer = Overs[0], OverGoing = 0.0;
	Vec At, Going, Fore;       // the bomber, or where she would be had she flown on; metres an air second; the way she goes
	Vec EyeGoing, LookGoing;   // the eye and what it looks at, beside her
	Vec Base, BaseGoing;       // the place the eye keeps by once it is with a man: his own, but slower to be snatched up
	Vec Off, OffGoing;         // from there to the eye, and how that goes: on a spring too, so that nothing jolts it
	Vec Sees, SeesGoing;       // and to what it looks at
	Vec From;                  // from him to the eye as he was gone out with
	double Bearing = 0.0, Turned = 0.0; // the bearing from him the eye goes round to, and how far round it has gone since
	double Freed = 0.0;        // how far she is out of the way: 0 beside him, 1 clear of him

	bool Begin(const AirShow::Show& Show, const Told& Now, double Air);
	void End(double Air);
	Vec Beside() const;
	void RiseClear(const AirShow::Show& Show, double Step);
	bool GoWith(const AirShow::Show& Show, const Told& Now, double Air);
	bool StayWith(const AirShow::Show& Show, const Told& Now, double Air, double Step);
};
