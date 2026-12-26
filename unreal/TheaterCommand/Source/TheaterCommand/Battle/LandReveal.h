#pragma once

#include "Battle/LandEye.h"
#include "Battle/LandGeneralEye.h"

#include <vector>

/**
 * The opening of his own land battle (release 2, the trial word "grandopen"; Brian, 25 December 2026: "i want the air
 * battles to be grand and epic feeling", "do the same for land battles", "make it realistic and cinimatic feeling").
 * Plain C++, as LandEye and LandGeneralEye are, so the cloud test flies every opening before the game does.
 *
 * What a war film does with its first shot of an army: it begins with a few men, near enough for their faces and their
 * rifles, and walks with them a moment; then the crane goes up and back over their heads, and the few become a line, the
 * line a battalion, and the battalion a front from one side of the picture to the other. One unbroken move, about ten
 * seconds. Then the battle is his: the move ends to the last bit where his own view stands (the hill view that
 * LandGeneralEye's opening shot comes down to), so nothing cuts or jumps as it is handed over.
 *
 * It shows only what is there: his own men and vehicles where the recording has them, as many as there are. It moves no
 * man, holds no clock and invents nothing; a battle whose men lie dug in opens on men dug in.
 *
 * How it is used (LandBattleCommand.cpp): BEGIN THE BATTLE pressed, FindOpening asked as ever, his own eye put at rest at
 * the opening's hill view at once (Rest), and a move found from his foremost men to there (Find). While it runs, its pose
 * is drawn instead of his own (Runner::Update), the scene's cards and names are away (ScreenAway), and any key, wheel or
 * click of his ends it (Runner::Take): the rest of the way is then flown in TakeOver seconds along the same way, which is
 * known to be clear, and not straight through whatever stands between.
 */
namespace LandReveal
{
	using LandPlay::Vec;

	struct Settings
	{
		/** The whole move, real seconds; how long it goes with the men before it rises; how long the scene's cards and names
		 * take to go as it begins, and how long before its end they begin to come back; and how long the rest of the way
		 * takes once he has taken over. */
		double Seconds = 10.0, Low = 2.8, Gone = 0.45, Back = 1.2, TakeOver = 0.6;
		/** The lens it begins with (vertical degrees: a little longer than the command view's, so the men near it are men
		 * and not faces pulled wide). It ends with the end pose's own. */
		double Lens = 38.0;
		/** The eye's height over the ground beside a man standing, kneeling, and lying or in a trench, metres. */
		double UpStanding = 1.62, UpKneeling = 1.35, UpDown = 1.05;
		/** How near the lens a man may come while it is among them, and the nearest a vehicle's middle may, metres; and how
		 * far the eye keeps from a thing (a tree, a hedge, a wall, a house) and over the ground and the ears of corn. */
		double ManClear = 1.6, VehicleClear = 5.5, ThingClear = 1.1, GroundClear = 0.9, OverCrop = 0.35;
		/** Nothing the scene draws stands taller than this over the ground: higher, nothing is asked. */
		double Tallest = 30.0;
		/** The most of its picture that may be filled by things near the lens: as it begins, and on its way. */
		double ScreenedFirst = 0.18, ScreenedMost = 0.4;
		/** How far from the end pose's eye the men it begins with may stand, metres. */
		double FarMost = 520.0;
		/** How many of his men are tried to begin beside, and how many ways are flown before it settles for a plainer
		 * start higher up. */
		int Beside = 26, Flown = 90;
		/** Among the men or not at all: over their heads and high over them are not tried. */
		bool bAmongOnly = false;
	};

	/** Where it begins: among the men, over their heads, or high over them (each only where the one before has no clear
	 * way). */
	enum class Start : unsigned char { None, Among, Over, High };
	const char* NameOf(Start S);

	/** A move found: everything At needs, and what the log and the test say of it. */
	struct Plan
	{
		bool bFound = false;
		Start From = Start::None;
		double Seconds = 10.0, Low = 2.8, Gone = 0.45, Back = 1.2, TakeOver = 0.6;
		LandEye::Pose End;
		/** The eye as it begins, the men's own way over the ground (metres a real second), and how it goes with them. */
		Vec Eye, Going;
		double Heading = 0.0, Pitch = 0.0, Lens = 38.0;
		/** How long after the rise begins it draws back, and how much gentler than its end the rise's start is. */
		double Lag = 0.8, Growth = 8.0;
		/** The eye's height over the field while it is among them, by knots Knot seconds apart (a cubic B-spline of the
		 * ground under its way, so no furrow is felt). */
		std::vector<double> Heights;
		double Knot = 0.5;
		/** The man it begins beside and a vehicle in its first picture (track indexes, -1 none); how many men its first
		 * picture holds within 60 m; how many ways were flown to find it. */
		int Man = -1, Vehicle = -1, Men = 0, Tried = 0;
	};

	/**
	 * Where his own view is to stand when the move ends: an opening shot in LandGeneralEye's own form (Input::OpenAt,
	 * OpenHeading, OpenUp, OpenTilt), from the same three heights and tilts as FindOpening's. FindOpening stands behind
	 * whatever shows it the most units, and that is as often four tanks or a battery four hundred metres behind the
	 * nearest company: the last third of a move from the men to there is a flight over an empty field. This one stands
	 * behind a stretch of his line on foot, his nearest men across the lower third of the picture some eighty metres off,
	 * as many of the rest as may be beyond them, and the ground ahead open. Facing: the way his army faces (radians).
	 * bFound false where he has no men on foot on the field: ask FindOpening then. Not: places it is not to look at (within
	 * NotNear metres), those tried before it.
	 */
	constexpr double NotNear = 90.0;
	LandGeneralEye::OpenShot FindEnd(const LandFeed::Recording& Rec, int Side, double Battle, double Facing, const LandEye::World& World, const LandGeneralEye::Settings& Eye = LandGeneralEye::Settings(), const std::vector<Vec>& Not = {});

	/**
	 * Where his own eye comes to rest after an opening shot's press: Eye is given the press (Input::bOpen and its four
	 * numbers, as FindOpening gave them) and stepped until it stands. Its pose is the move's end. The eye is left there:
	 * the scene's own from now on (it is a copy, or his eye itself put there at once behind the move).
	 */
	LandEye::Pose Rest(LandGeneralEye::Eye& Eye, const LandGeneralEye::Input& Open, double Battle);

	/**
	 * A move from beside his foremost men to the pose End, found once as the battle begins: Side 0 the attacker's or 1 the
	 * defender's; Battle the clock now and Pace the battle seconds a real second brings (0 while it stands). Every start is
	 * flown before it is taken: the eye never in a thing, under the ground or the corn, or within ManClear of a man, where
	 * the recording says the men will be. bFound false where nothing is clear: the scene then opens as it did.
	 */
	Plan Find(const LandFeed::Recording& Rec, int Side, double Battle, double Pace, const LandEye::World& World, const LandEye::Pose& End, const Settings& Set = Settings());

	/**
	 * The whole of it as the scene asks for it: an end, his own eye at rest there, and the move to it. Where no way out
	 * from among the men to that end is clear (a wood's edge, a trench full of men), up to Ends other places on his line
	 * are tried before it settles for a start over their heads. Own: his own eye as it is; put at the end's rest where a
	 * move is found, and else left. OutShot: the end taken.
	 */
	constexpr int Ends = 3;
	Plan FindWhole(const LandFeed::Recording& Rec, int Side, double Battle, double Pace, double Facing, const LandEye::World& World, LandGeneralEye::Eye& Own, LandGeneralEye::OpenShot& OutShot, const LandGeneralEye::Settings& Eye = LandGeneralEye::Settings(), const Settings& Set = Settings());

	/** Where the sun is to come through the clouds as the move begins: the middle of the stretch of men its end looks down on,
	 * moved toward those it begins among as far as keeps both in the clear disc of the clouds' shadows (LandDay::ShadeClear). */
	Vec SunAt(const Plan& P);

	/** The move's pose Real seconds after it began (bCut on none: the caller cuts as it begins). EndNow: where his own view
	 * stands this frame, if it is not to the last bit where it stood when the move was found. */
	LandEye::Pose At(const Plan& P, double Real, const LandEye::Pose* EndNow = nullptr);
	/** How far the scene's cards, names and map are away at that time: up to 1 over its first Gone seconds (never 0 while it
	 * runs, or the scene would take a frame of it for his own view), 1 through the move, down to 0 over its last Back. */
	double ScreenAway(const Plan& P, double Real);

	/** The move as the scene runs it. */
	class Runner
	{
	public:
		/** Begins a found move (one not found: nothing runs). */
		void Begin(const Plan& P);
		/** Whether the move has the picture. */
		bool On() const { return bOn; }
		/** Any key, wheel or click of his: the rest of the way in TakeOver seconds. Again: nothing more. */
		void Take();
		bool Taken() const { return TakenAt >= 0.0; }
		/** Whether the scene's cards and names are on their way back by themselves (the last Back seconds): what he presses
		 * now is his own screen's again. */
		bool Closing() const { return bOn && TakenAt < 0.0 && Clock > Now.Seconds - Now.Back; }
		/** Ends it at once, his own view drawn from this frame on (the next-moment key, the film, the after card). */
		void Stop() { bOn = false; }
		/** This frame's pose, and how far the screen is away (OutAway); Own is his own view's pose this frame. The first
		 * frame is a cut. On the frame it ends On is false and the pose is Own. */
		LandEye::Pose Update(double RealDt, const LandEye::Pose& Own, double& OutAway);
		double Real() const { return Clock; }
		const Plan& Move() const { return Now; }

	private:
		Plan Now;
		bool bOn = false, bFirst = false;
		double Clock = 0.0, TakenAt = -1.0, Since = 0.0, AwayWas = 1.0;
	};
}
