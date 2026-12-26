// The camera goes about the battle while nobody has a hand on it (release 2, the Battle rules card's row "flyRoam"; AIR-SCENE.md
// item 212; Brian, 25 and 26 December 2026: "i want the air battles to be grand and epic feeling", "more realistic, and
// dramatic battles"; played through with the hands off the controls, 26 December 2026).
//
// AirHold (item 146) keeps the strategy camera on one formation for as long as there is something about it, and each film of a
// moment (items 163, 185, 201, 202) plays once a battle. Between them the picture stood: the same bombers from the same side for
// one to five minutes on end, ten minutes in a raid of hundreds. Here, once his hand has been off everything for a while, the
// picture is cut to another place in the battle for some seconds, once or twice, and back to where he had it:
//  - Beside: off the side of one of a formation, the others beyond her, the fighters going through them;
//  - Past: a place in the sky ahead of a formation, that flies up to it, past it and away;
//  - Wide: some hundred metres off, from where the most of the battle is in the picture;
//  - Chase: behind a fighter who is after another, or going in at a bomber;
//  - Pair: the two of them from the side, he with his guns on the other;
//  - Down: with one that has just been shot down, as she falls away.
// Never the same twice running, the one longest not seen first, a fall whenever there is a new one. It comes after everything:
// a film of a moment or the bomb run's eye takes the camera from it, and his hand on the mouse or a key gives him back his own
// at once; then it waits twice as long before it tries again, and after the third time it lets him be for the battle.
// It reads what the show draws and changes nothing in it. Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirDesk.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <map>
#include <set>
#include <vector>

class AirRoam
{
public:
	enum class Take { None, Beside, Past, Wide, Chase, Pair, Down };
	static constexpr int Kinds = 7;

	/** Real seconds: since his hand was last on anything (and so many times as long after each time he took it back); in his own
	 * picture between two rounds; and before one that falls is gone to all the same. */
	static constexpr double QuietS = 10.0, HomeS = 13.0, FallHomeS = 5.0;
	/** A battle of fighters alone: his own picture of a squadron has the most of the fight in it, as specks. It stands no longer than
	 * this, and from the second on any picture will do (of HomeS and twice that; his own is cut to another squadron after some 12). */
	static constexpr double SpecksHomeS = 8.0, SpecksAnyS = 11.0;
	/** An attack about to begin on a formation (Press) is gone to sooner than HomeS, so that it is there as the guns fire; looked for so often (real seconds). */
	static constexpr double PressHomeS = 7.0, PressLookS = 0.2, PressHard = 0.7;
	/** Shots one after another before it goes back to his picture; and how often he takes it back before it lets him be. */
	static constexpr int RoundMost = 2, TakenMost = 3;
	/** Real seconds each lasts at the most, and none is cut from sooner than LeastS unless what it is with is gone. */
	static constexpr double BesideS = 8.0, PastS = 9.0, WideS = 9.5, ChaseS = 7.5, PairS = 7.5, DownS = 9.0, LeastS = 3.2;
	/** No picture is to stand for a blink between two others (real seconds): none is begun, nor a film that can wait, before the
	 * picture has stood StandS since it was last cut (Stood); and where another shot is to have it within NearS, a shot that has
	 * run its time stays on until then, LingerS at the most. The bomb run's eye takes it at 3,026 m, NearS after his bombers
	 * have passed NearM (metres); one ended by what became of him it is with stays EndMoreS (air seconds). */
	static constexpr double StandS = 2.6, NearS = 4.0, LingerS = 5.0, NearM = 3200.0, EndMoreS = 1.6;
	/** No two of a kind last quite as long: so much more or less (a share). */
	static constexpr double LongMore = 0.16;
	/** At more air seconds to a real one than this it stays away: he is in a hurry. */
	static constexpr double PaceMost = 1.15;
	/** With his bombers so near the target, and their bomb doors still shut, none is begun: the bomb run's eye takes the picture at
	 * some 3,000 m, and a shot would be cut off after a moment (metres). */
	static constexpr double BombsM = 3350.0;
	/** With nowhere to go to it looks again after so long (real seconds). */
	static constexpr double AgainS = 1.0;
	/** A formation: so many within so far of one of them (metres). */
	static constexpr int BoxLeast = 4;
	static constexpr double BoxM = 700.0;
	/** Falls: gone to within so many air seconds of her being struck down; with her until so long after she is no more. */
	static constexpr double FreshS = 2.2, GoneS = 1.3;
	/** One it is beside is struck down: so many air seconds more as she drops out of the picture, then with her. */
	static constexpr double StruckS = 0.8;
	/** A chase: how far apart (metres), and how far off his nose the other is at the most (degrees). */
	static constexpr double ChaseNearM = 70.0, ChaseFarM = 520.0, ChaseOff = 24.0;
	/** The eye behind him: metres back, up and to a side. It stays so long after he has broken away, after the two seen from the
	 * side have parted, or after the other is hit (air seconds); so near he is past the other (metres). */
	static constexpr double BackM = 27.0, UpM = 6.5, SideM = 7.5, BreakS = 1.8, BrokeS = 0.7, HitS = 1.6, ByM = 45.0;
	/** What it is with stays in the picture: he no farther off its middle than so much to a side and up or down (degrees). */
	static constexpr double ChaseAcross = 16.0, ChaseUp = 8.5;
	/** The two of them from the side: how far apart at the most, the eye so far off that both are within so much of its middle (metres, degrees). */
	static constexpr double PairFarM = 230.0, PairAcross = 16.0, PairM = 24.0;
	/** Nor so far that he is smaller than this in the picture as it begins (1920 wide, pixels). */
	static constexpr double PairPx = 90.0;
	/** No other aircraft nearer the eye than this many of its spans, nor than so many metres. */
	static constexpr double ClearSpans = 1.05, ClearM = 26.0;
	/** (A share of that) So near one may come once a shot is on; and in its first LeastS, when to cut away again would be a flicker. */
	static constexpr double ClearOn = 0.75, ClearEarly = 0.56;
	/** The eye keeps this high over the ground or the sea, and so far from the deck of cloud (metres). */
	static constexpr double LowM = 60.0, DeckM = 90.0;
	/** No nearer to one that falls than so many of its spans. */
	static constexpr double DownSpans = 1.7;
	/** Beside one that falls it draws aside for whoever would come within so much of the room it keeps in the next so many air
	 * seconds, the harder the nearer (metres an air second a second). */
	static constexpr double AsideS = 1.6, AsideFrom = 1.5, AsidePull = 90.0;
	/** With one that falls until she is so small in the picture (1920 wide: a bomber, a fighter), or he looks so steeply down after her (degrees). */
	static constexpr double SmallPx = 80.0, SmallFighterPx = 42.0, SteepDeg = 56.0;
	/** A picture with less than so much left to see in it (Worth) for so many air seconds ends. */
	static constexpr double DullWorth = 0.6, DullS = 0.4;
	/** Nobody in it as large as this (1920 wide) is a picture of specks (pixels). */
	static constexpr double SpeckPx = 60.0;
	/** Those about the middle of a fight that is seen from afar (metres). Fighters are half as large as bombers and strewn
	 * wider: from afar a fight between them alone is specks in an empty sky (the tester's word, 26 December 2026). So it is
	 * seen from beside one in the thick of it, some spans off him, those within so many metres of him beyond him (real seconds,
	 * degrees across). Of a fight about bombers, the bombers within LevelM of one another in height are its middle. */
	static constexpr double FightM = 420.0, LevelM = 170.0, KnotM = 700.0, KnotS = 8.0, KnotLens = 50.0;
	/** The lenses, degrees across. */
	static constexpr double BesideLens = 46.0, PastLens = 54.0, WideLens = 38.0, ChaseLens = 52.0, PairLens = 48.0, DownLens = 44.0;
	/** How stiff the spring is that turns the eye (an air second), and the most it turns (degrees an air second). */
	static constexpr double TurnStiff = 4.0, ChaseStiff = 7.0, TurnMost = 58.0;
	/** It looks so far ahead of what passes it or falls away from it, that the spring does not lag behind (air seconds). */
	static constexpr double LeadS = 0.42, PastLeadS = 0.2;
	/** Round what it is beside, degrees an air second. */
	static constexpr double RoundDeg = 1.6, WideRoundDeg = 0.9;
	/** A picture is worth going to from so much on (Worth), or from so little once his own has stood twice as long as it should;
	 * one the way his own camera looks counts for less, and so does one as near, or from as high, as the last of its kind. */
	static constexpr double WorthLeast = 2.2, AnyWorth = 0.8, SameWay = 0.45, SameFar = 0.72, SameHigh = 0.88;
	/** A fighter in it counts for so many bombers: it is half as large, and where it is the fight is. */
	static constexpr double FighterCounts = 2.2;
	/** Bombers under attack: an enemy fighter who is after her and will be within PressM of her in so many air seconds (metres), and
	 * those within PressBy of her for half. Such a formation is looked at first, and a picture of her is worth so much more. (Without
	 * it six pictures in ten beside a formation, and seven in ten of one that flies past, had not a gun firing in them, with a
	 * fight going on over the next: 26 December 2026.) */
	static constexpr double PressM = 600.0, PressS = 2.6, PressBy = 160.0, PressWorth = 1.0;
	static constexpr size_t PressMost = 5;
	/** A picture of a bomber who burns is worth so much more, but only from where the burning engine is seen: her body, so much of
	 * her span to either side of the middle, hides it from an eye beyond the other wing. (Without it the fire was hidden in six in
	 * ten of the pictures in which one who burned flew past: 26 December 2026.) */
	static constexpr double FireWorth = 1.0, FireBody = 0.055;
	/** With no bomber as hard pressed as this the fighters are gone to first: beside bombers with nobody at them there is not a gun
	 * firing. (26 December 2026, the film critic: "the whole fight" was calm bombers in an empty sky.) */
	static constexpr double PressSome = 0.3;

	/** What the scene tells it each frame. */
	struct Told
	{
		double Real = 0.0;     // the real seconds of this frame the clock ran in (0 while it is held)
		double QuietFor = 0.0; // real seconds since his hand was last on the camera, the mouse or a key
		double Pace = 0.5;     // the air seconds to a real one his own pace runs at
		bool bFree = true;     // the strategy camera is his, nothing is in his hand or followed, and no other shot has it
		bool bSoon = false;    // another shot is about to have it: none is begun
		bool bNear = false;    // another is to have it within NearS: one that has run its time stays until then
		bool bDarkens = false; // the picture is going black, or is not whole again yet: none is begun, one that is on stays until it is black
		double Stood = 1e3;    // real seconds since the picture was last cut, whoever had it (Stands)
		double Heading = 0.0, Pitch = -12.0; // the way his own camera looks: degrees clockwise from north, and up
		AirShow::Vec Sun;      // the way to the sun (none: no side is chosen for its light)
		double Base = 0.0;     // the cloud deck's underside (metres; its top is the show's CloudTop, 0 no deck)
	};

	/** How long the picture has stood since it was last cut, whoever has it: stepped once a frame with who that is (0 his own
	 * camera, any other number a shot of the game's own) and whether it was cut in itself. */
	struct Stands
	{
		double For = 1e3;
		int Whose = 0;

		double Step(int Who, bool bCut, double Real)
		{
			For = Who != Whose || bCut ? 0.0 : For + std::max(0.0, Real);
			Whose = Who;
			return For;
		}
	};

	/** Each frame once the show has advanced, after every other film has been watched. */
	void Watch(const AirShow::Show& Show, const Told& Now);
	/** The shot, as the bomb run's eye gives its own (Part::Fall: a camera of its own, no ridden bay). */
	const AirDesk::BombEye::Shot& Now() const { return Out; }
	bool On() const { return What != Take::None; }
	Take Of() const { return What; }
	static const char* Name(Take Of);
	/** His hand: the shot ends, and it waits longer before the next. */
	void GiveUp();
	bool Over() const { return Took >= TakenMost; }

	/** One in the air, as the search for a place reads her: hundreds of places are tried over hundreds of aircraft in the frame of a
	 * cut, so the way each goes (metres an air second) is worked out once. */
	struct Flier
	{
		AirShow::Vec At, Goes;
		double Span = 12.0;
		int Key = 0, Side = 0;
		bool bFighter = false, bFalling = false, bFiring = false, bBurning = false;
	};
	static void Fliers(const AirShow::Show& Show, std::vector<Flier>& Out);

	/** What there is to see from a place, looking a way through a lens (degrees across), so many air seconds on, the eye going at
	 * Goes and all of them flying on as they do: the sum over the aircraft in the picture of how large each is in it. Many: how many of them are there to see. */
	static double Worth(const std::vector<Flier>& Up, const AirShow::Vec& Eye, const AirShow::Vec& Goes, const AirShow::Vec& Way, double Lens, double After, int* Many = nullptr, double* Largest = nullptr);

	/** For the log and the tests: each shot, the air seconds it began and ended (-1 not yet), whom it was with and after, and the real seconds of it. */
	struct Taken
	{
		Take Of = Take::None;
		double From = -1.0, Till = -1.0, Real = 0.0;
		int Plane = -1, Other = -1;
	};
	std::vector<Taken> All;

private:
	using Vec = AirShow::Vec;
	/** A shot that could be begun. */
	struct Find
	{
		Take Of = Take::None;
		int Plane = -1, Other = -1;
		Vec Place, Look;      // from what it is with to the eye (Past: where the eye stands), and the way it looks
		Vec Middle;           // (Wide) from her to the middle of the fight about her
		double Worth = 0.0, Shift = 0.0, Hand = 1.0;
		int Far = -1, High = -1; // which of the distances and the heights it was
	};
	AirDesk::BombEye::Shot Out;
	Take What = Take::None;
	int Plane = -1, Other = -1, Took = 0, Shots = 0, Used[Kinds] = {}, Turns = 0, LastFar[Kinds] = {}, LastHigh[Kinds] = {};
	double LastAir = -1.0, Shown = 0.0, HomeFor = 0.0, Wait = 0.0, Shift = 0.0, Hand = 1.0;
	double PressLook = 0.0;    // real seconds until it looks again whether anybody is under attack
	bool bFighters = false;    // no bomber is in the air: the fight is between fighters alone (SpecksHomeS)
	bool bStruck = false;      // the one it was beside went down before it: the next is hers, whatever the round
	double EndsAt = -1.0;      // the air second it is to end (-1: when its time is up)
	bool bKnot = false;        // (Wide) a fight between fighters: from beside one of them
	double DullFor = 0.0, SpeckFor = 0.0; // air seconds there has been next to nothing to see, or nobody larger than a speck
	Vec At, Going, Stand, EyeAt, EyeGoing, Way, Turning, Nose;
	std::vector<Flier> Lot;    // those in the air this frame
	std::map<int, double> Pressed; // the bombers under attack as it looks for a place, and how hard, 0 to 1 (PressM)
	std::set<int> Seen;        // the falls it has been with: none twice
	std::map<int, double> Fell; // since when each is falling (air seconds; those that fell before it looked: long ago)

	bool Begin(const AirShow::Show& Show, const Told& Now, double Air, bool bFallOnly);
	void Press(const AirShow::Show& Show);
	double PressOf(int Key) const;
	/** Whether an attack is about to begin that is worth leaving his picture for before its time. */
	bool Calls(const AirShow::Show& Show, const Told& Now);
	Find Best(const AirShow::Show& Show, const Told& Now, double Air, Take Of, bool bAny) const;
	Find Besides(const AirShow::Show& Show, const Told& Now, bool bAny) const;
	Find Passes(const AirShow::Show& Show, const Told& Now) const;
	Find Wides(const AirShow::Show& Show, const Told& Now) const;
	Find Knots(const AirShow::Show& Show, const Told& Now) const;
	Find Chases(const AirShow::Show& Show, const Told& Now) const;
	Find Pairs(const AirShow::Show& Show, const Told& Now) const;
	Find Falls(const AirShow::Show& Show, const Told& Now, double Air) const;
	bool Film(const AirShow::Show& Show, const Told& Now, double Air, double Step);
	/** How much one so near and from so high counts beside the last of its kind. */
	double Changes(Take Of, int Far, int High) const;
	/** How far off the middle of two an eye stands to have both in the picture, looking so far round from the way the one is to the other. */
	static double PairAt(const Vec& Half, const Vec& Side);
	void Turn(const Vec& To, double Step, double Stiff);
	void End(double Air);
	static double LongOf(Take Of);
	static double LensOf(Take Of);
};
