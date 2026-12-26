// The last picture of a battle in the air: those who are left, flying home (release 2, the Battle rules card's row
// "flyLastShot"; AIR-SCENE.md item 214; Brian, 25 and 26 December 2026: "i want the air battles to be grand and epic feeling",
// "more realistic, and dramatic battles"; played through to the end, 26 December 2026).
//
// Every battle ended on a picture that stood still: the clock stops with the rules' last word, and for the four seconds before
// the result's card, and behind it for as long as he read, the aircraft hung in the air where they were. Here they fly on
// (Show::FlyOn: straight on as each formation last flew, nobody firing), and the camera has one shot of its own: it begins close
// beside one of the last of his bombers (one with an engine out, if she is about; his fighters where he has no bombers left, the
// other side's where he has nobody), and slowly falls behind and rises, until all who are left are before it on their way home.
// As the card comes up they stand over it.
//
// It takes no time of his: the four seconds and the card come when they came. His hand on the camera gives him back his own, over
// the same flying picture. It reads what the show draws; the rules have had their last word before it begins, and nothing of it
// is counted or booked. Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

class AirLastShot
{
public:
	/** Real seconds the camera takes to fall back to where it stays, and until the picture sinks under those it is with (so that
	 * they stand over the card, which comes at 4 s), and how long that takes. */
	static constexpr double DrawS = 26.0, SinkFromS = 3.0, SinkS = 7.0;
	/** Once there it goes on falling back so slowly (metres a real second), for so long. */
	static constexpr double DriftMps = 1.6, DriftS = 200.0;
	/** They are flown on for so long (real seconds); then the picture stands, as it always did. */
	static constexpr double FlyS = 600.0;
	/** Where it begins and where it ends beside and behind her, in her spans: behind, to the side, up; and the least of them in
	 * metres at the end, so that three fighters are not left alone in a wide sky. */
	static constexpr double BackFrom = 1.0, SideFrom = 1.75, UpFrom = -0.12, FarFrom = 1.45;
	static constexpr double BackTo = 15.0, SideTo = 3.4, UpTo = 2.6;
	/** How far under them the camera looks at the end (degrees), and how far off the middle she begins. */
	static constexpr double SinkDeg = 6.5, ShiftDeg = 9.0;
	static constexpr double Lens = 46.0;
	/** She never leaves the picture: no farther off its middle than so much to a side, under it or over it (degrees). */
	static constexpr double HerAcross = 14.0, HerUnder = 6.0, HerOver = 9.0;
	/** Those she flies with: so far about her (metres), and those as far as MiddleM count for half in where the middle of them is;
	 * and she is one who flies as they do, within so much (metres an air second). */
	static constexpr double WithM = 1500.0, MiddleM = 260.0, StepMps = 4.0;
	/** No aircraft nearer the eye than so many of its spans, nor than so many metres, on its whole way; the eye's height over the
	 * ground, and from the deck of cloud (metres). */
	static constexpr double ClearSpans = 1.05, ClearM = 24.0, LowM = 60.0, DeckM = 60.0;
	/** One that comes nearer all the same (catching up with its formation, say) the eye makes way for, to so many times that
	 * distance: seen coming so many air seconds before, and within about so many real seconds. */
	static constexpr double RoomTimes = 2.0, RoomAheadS = 2.5, RoomInS = 0.7;
	/** It turns by so many degrees a second at the most (looked at beforehand, every so many seconds of its way). */
	static constexpr double TurnMost = 10.0, TryS = 0.5;
	/** One with an engine out, or hit, is worth so much more to begin beside; one alone, with nobody nearer than LoneM though there
	 * are others, and one that burns so much less (it is a picture of those who come home); the side of her in the sun so much more. */
	static constexpr double HurtWorth = 1.7, StruckWorth = 1.2, LoneWorth = 0.1, LoneM = 450.0, BurningWorth = 0.05, SunWorth = 1.25;
	/** Begun beside none that would leave less than this to see (AirRoam::Worth). */
	static constexpr double WorthLeast = 0.35;

	/** What the scene tells it. */
	struct Told
	{
		double Real = 0.0;  // the real seconds of this frame
		double Pace = 0.5;  // the air seconds to a real one
		int Side = 0;       // his
		AirShow::Vec Sun;   // the way to the sun (none: no side is chosen for its light)
		double Base = 0.0;  // the cloud deck's underside (metres; its top is the show's CloudTop, 0 no deck)
	};

	/** The battle is over: the shot, if there is anybody to go home with. False: none. */
	bool Begin(const AirShow::Show& Show, const Told& Now);
	/** Each frame after, once the show has advanced. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return bOn; }
	/** It has been tried in this battle, whether or not there was one. */
	bool Tried() const { return bTried; }
	/** None in this battle: he is riding one of them home himself. */
	void Pass() { bTried = true; }
	/** His hand on the camera. */
	void GiveUp();
	/** For the log and the tests: whom it began beside, and the real seconds of it. */
	int Plane = -1;
	double Shown = 0.0;

	/**
	 * The smoke behind one that burns or smokes, kept whole over a stretch that is hurried through (the run home under the black,
	 * in steps of ten air seconds and more). The effects kit takes up a trail that was silent for more than half an air second
	 * where the aircraft is now, with nothing behind it: the last shot opened beside a burning bomber with a stump of smoke at
	 * her engines, growing as he watched, as if she had caught fire that moment (its film, 26 December 2026). Told of every move
	 * of the trail, it says soon after such a silence, once, how many air seconds of it are to be laid behind her,
	 * the way she flies: what she flew unseen, and no more than a trail lives.
	 */
	struct Smoke
	{
		/** The kit's own silence; the longest that is laid; and the steps it is laid in, shorter than that silence (air seconds). */
		static constexpr double SilentS = 0.5, WholeS = 30.0, StepS = 0.4;
		/** It is laid at the so many-th move after the silence: the kit lays a trail far from the eye in a leaner form, by where the
		 * eye stood at its last picture, and for the first picture after a cut that is still the old place, often kilometres off. */
		static constexpr int SettleMoves = 3;
		/** Its aircraft is moved at this air time; Lit: since when it burns so. */
		double Moved(double Air, double Lit);

	private:
		double Last = -1.0, Quiet = -1.0;
		int Settled = 0;
	};

private:
	using Vec = AirShow::Vec;
	AirDesk::BombEye::Shot Out;
	bool bOn = false, bTried = false;
	Vec At, Goes;       // she, and the way she flies (metres an air second)
	Vec Middle;         // from her to the middle of those she flies with
	Vec Aside;          // out of the way of one that comes too near
	double Span = 12.0, Hand = 1.0, Near = 1.0;

	/** The eye from her, so many real seconds on. */
	static Vec Stand(double T, double Span, double Near, double Hand, const Vec& Fore, const Vec& Right);
	/** The way it looks from there. */
	static Vec Look(double T, const Vec& From, const Vec& Middle, double Hand);
	/** How far from there it has to stand for nobody to come too near. */
	Vec Room(const AirShow::Show& Show, const Vec& Eye) const;
	void Lay(const AirShow::Show& Show, const Told& Now);
};
