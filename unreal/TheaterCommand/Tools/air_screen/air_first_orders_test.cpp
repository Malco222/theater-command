// Orders before the formations meet (Battle/AirFirstOrders), held one by one: Tools/air_screen/first_orders.sh runs it.

#include "Battle/AirDesk.h"
#include "Battle/AirFirstOrders.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace AirFirstOrders;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	constexpr double TargetX = 50000.0, TargetY = 70000.0, Scale = 2.0;

	/** A formation at the height every one of them starts at, flying up the board at a bomber's or a fighter's cruise. */
	AirShow::Group Flying(int Id, int Side, bool bFighter, double X, double Y, const std::string& Job)
	{
		AirShow::Group G;
		G.Id = Id;
		G.Side = Side;
		G.bFighter = bFighter;
		G.X = X;
		G.Y = Y;
		G.CountAlt = 4500.0;
		G.Face = Side == 0 ? 0.0 : std::acos(-1.0);
		G.Speed = bFighter && Job != "escort" ? 240.0 : 170.0;
		G.Job = Job;
		G.State = "steady";
		G.Figures = 12;
		return G;
	}

	using Sky = std::map<int, AirShow::Group>;

	/** A raid's first minutes through the game's own clock and black, a frame as AAirBattle::Tick takes it: the opening film,
	 * his fighters up at battle second UpAt, the formations met at 181 (the French raid of January 1940 does), N pressed so
	 * many seconds into the wait (never: below 0). */
	struct Flown
	{
		double DarkBefore = 0.0; // the deepest black between the film's end and the wait
		double WaitDark = 0.0;   // the deepest black while the strip stands
		double WaitS = 0.0, WaitT = 0.0, FastInWait = 0.0;
		double Blacks = 0.0;     // how often a black began
		double MetReal = 0.0;    // real seconds from the film's end to the meeting
		bool bTagged = true;
	};

	Flown Fly(bool bRow, double UpAt, double PressAt = -1.0)
	{
		constexpr double Real = 1.0 / 60.0, FilmS = 14.0, MeetsT = 181.0;
		AirDesk::Clock Clock;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		AirFeed::Top Head;
		Moment First;
		std::string Tag;
		Flown Out;
		double T = 0.0;
		bool bDark = false;
		for (double At = 0.0; T < MeetsT && At < 900.0; At += Real)
		{
			Clock.bFlyover = At < FilmS;
			Moment::Told Now;
			Now.Real = Real;
			Now.bFilm = Clock.bFlyover || Cut.Cover() > 0.0;
			Now.bUp = T >= UpAt;
			if (PressAt >= 0.0 && First.Stood() >= PressAt) First.FlyOn();
			const bool bBefore = !First.Waits() && !First.Over();
			Clock.bWaits = bRow && First.Step(Now);
			const double Asked = Clock.Step(Real, Head, Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale);
			T += Run;
			if (!Clock.bFlyover) Out.MetReal += Real;
			if (Cut.Running() && !bDark) Out.Blacks += 1.0;
			bDark = Cut.Running();
			if (First.Waits())
			{
				Out.WaitS += Real;
				Out.WaitT += Run;
				Out.WaitDark = std::max(Out.WaitDark, Cut.Cover());
				Out.FastInWait = std::max(Out.FastInWait, Run / Real);
				Out.bTagged = Out.bTagged && Tag == "WAITING FOR YOUR ORDERS";
			}
			else if (bBefore) Out.DarkBefore = std::max(Out.DarkBefore, Cut.Cover());
		}
		return Out;
	}

	Weighed For(const Sky& Groups, int Side = 0, const std::vector<int>& Asked = {}) { return Weigh(Groups, Side, Asked, TargetX, TargetY, Scale); }

	/** The raid as it comes on to the board: an escort beside its bombers, nobody of the enemy's in sight. */
	Sky WayIn(double Y)
	{
		return { { 1, Flying(1, 0, true, 50000.0, Y, "escort") }, { 2, Flying(2, 0, false, 50000.0, Y - 1500.0, "route") } };
	}
}

int main()
{
	// ---- Whether a climb is in time. ----
	Sky Now = WayIn(2000.0);
	Check(For(Now).Now == Climb::Ready && For(Now).Who == std::vector<int>{ 1 }, "on the way in there is time, and only the fighters go");
	Check(AnyUp(Now, 0) && !AnyUp(Now, 1), "his fighters are up, the enemy's are not in sight");
	Now[3] = Flying(3, 1, true, 50000.0, 28000.0, "hunt");
	Check(For(Now).Now == Climb::Late, "an enemy 26 km off and coming straight on: too late");
	Now[3].Y = 48000.0;
	Check(For(Now).Now == Climb::Ready, "one 46 km off: in time");
	Now[3].Y = 28000.0;
	Now[3].Face = 0.0; // (going the other way)
	Now[3].Speed = 240.0;
	Check(For(Now).Now == Climb::Close, "one 26 km off that flies away might turn: perhaps");
	Now[3].Y = 48000.0;
	Now[3].CountAlt = 7200.0;
	Check(For(Now).Now == Climb::Level, "one up there already: level with it, not above");
	Now[3].Y = 28000.0;
	Now[3].Face = std::acos(-1.0);
	Check(For(Now).Now == Climb::Late, "one up there and close: too late all the same");
	Now[3].Doing = AirShow::Act::Down;
	Check(For(Now).Now == Climb::Ready, "one that has landed counts for nothing");
	Now[3] = Flying(3, 1, true, 50000.0, 28000.0, "wait");
	Check(For(Now).Now == Climb::Ready, "one on the ground counts for nothing");
	Now.erase(3);
	Now[1].Doing = AirShow::Act::Fight;
	Check(For(Now).Now == Climb::Fighting, "a squadron in a fight is told so");
	Now[1] = Flying(1, 0, true, 50000.0, 2000.0, "escort");
	Now[1].CountAlt = 7200.0;
	Check(For(Now).Now == Climb::Up && For(Now).Who.empty(), "a squadron up there has nowhere to climb");
	Now[1].CountAlt = 4500.0;
	for (const char* Job : { "wait", "home", "strafe" })
	{
		Now[1].Job = Job;
		Check(For(Now).Now == Climb::None && !AnyUp(Now, 0), std::string("a squadron told to ") + Job + " is not sent up");
	}
	Check(For(Now, 0, { 2 }).Now == Climb::None, "bombers are not sent up from here");
	Now = WayIn(2000.0);
	Now[4] = Flying(4, 0, true, 52000.0, 26000.0, "escort");
	Now[3] = Flying(3, 1, true, 52000.0, 50000.0, "hunt");
	Check(For(Now, 0, { 4 }).Now == Climb::Late && For(Now, 0, { 1 }).Now == Climb::Ready, "each squadron in hand is weighed for itself");
	Check(For(Now).Now == Climb::Late && For(Now).Who.size() == 2, "all of them together: by the first to meet the enemy");
	// The defender: the whole raid is his enemy, and a squadron over its field stands still.
	Now = WayIn(2000.0);
	Now[3] = Flying(3, 1, true, 50000.0, 70000.0, "patrol");
	Check(For(Now, 1).Now == Climb::Ready, "the defender, the raid 68 km off: in time");
	Now[1].Y = Now[2].Y = 50000.0;
	Check(For(Now, 1).Now == Climb::Close, "the raid 20 km off and coming on at a bomber's pace: perhaps");
	Now[1].Y = Now[2].Y = 58000.0;
	Check(For(Now, 1).Now == Climb::Late, "12 km off: too late");
	Now[1].Y = Now[2].Y = 50000.0;
	Now[1].X = Now[2].X = 30000.0;
	Now[3].Y = 60000.0;
	Check(For(Now, 1).Now == Climb::Close, "the raid 22 km off and passing clear: perhaps");
	Check(For({}).Now == Climb::None && !AnyUp({}, 0), "an empty sky asks nothing");

	// ---- What is said. ----
	for (const Climb Each : { Climb::Ready, Climb::Close, Climb::Late, Climb::Fighting }) Check(!HighSays(Each).empty(), "HIGH says how a climb stands");
	for (const Climb Each : { Climb::None, Climb::Up, Climb::Level }) Check(HighSays(Each).empty(), "else its own sentence stands");
	Check(Offers(Climb::Ready) && Offers(Climb::Close) && !Offers(Climb::Late) && !Offers(Climb::Level) && !Offers(Climb::Fighting), "the strip offers it in time or as a risk, never too late");
	Check(StripSays(Climb::Ready, false) != StripSays(Climb::Close, false) && StripSays(Climb::Ready, true) == StripSays(Climb::Late, true), "the strip says which it is, and then that they climb");

	// ---- The wait. ----
	const double Frame = 1.0 / 60.0;
	auto Run = [Frame](Moment& M, double Seconds, Moment::Told Told)
	{
		Told.Real = Frame;
		int Waited = 0;
		for (double T = 0.0; T < Seconds - 1e-9; T += Frame) Waited += M.Step(Told) ? 1 : 0;
		return Waited * Frame;
	};
	Moment::Told Film, Clear, Grounded, Held, Met;
	Film.bUp = Film.bFilm = true;
	Clear.bUp = true;
	Held.bUp = Held.bHeld = true;
	Met.bUp = Met.bMet = true;
	{
		Moment M;
		Run(M, 14.0, Film);
		Check(!M.Waits() && !M.Over(), "it does not begin under the opening film");
		const double Took = Run(M, 40.0, Clear);
		Check(std::fabs(Took - M.LongS) < 0.1 && M.Over(), "left alone it is over after its time");
		Check(Run(M, 5.0, Clear) == 0.0, "and never comes back");
	}
	{
		Moment M;
		Check(Run(M, 5.0, Grounded) == 0.0 && !M.Waits(), "with his fighters on the ground the clock runs on");
		Run(M, 0.5, Film);
		Run(M, 1.0, Clear);
		Check(M.Waits(), "it begins as they are up and the black has lifted");
		Run(M, 60.0, Held);
		Check(M.Waits() && M.Stood() < 1.1, "a clock he has stopped does not run it out");
		M.FlyOn();
		Check(M.Over() && Run(M, 1.0, Clear) == 0.0, "N flies on at once");
	}
	{
		Moment M;
		Run(M, 16.0, Clear);
		M.Orders();
		Run(M, 11.0, Clear);
		Check(M.Waits(), "an order gives him time for the next one");
		M.Climbs();
		Check(M.Climbing() && std::fabs(Run(M, 20.0, Clear) - M.AfterClimbS) < 0.1 && M.Over(), "the climb is seen for a few seconds, then it flies on");
	}
	{
		Moment M;
		M.Orders();
		M.Climbs();
		M.FlyOn();
		Check(!M.Waits() && !M.Over() && !M.Climbing(), "nothing pressed before it begins moves it");
		Run(M, 1.0, Clear);
		Check(M.Left() > 0.9 && M.Left() < 1.0, "its line runs out with it");
		Run(M, Frame, Met);
		Check(M.Over() && M.Left() == 0.0, "it ends as the formations meet");
	}

	// ---- The same with the game's clock and its black. ----
	{
		const Flown Off = Fly(false, 0.0), Raider = Fly(true, 0.0), Pressed = Fly(true, 0.0, 3.0), Defender = Fly(true, 90.0);
		Check(Off.WaitS == 0.0 && Off.Blacks == 1.0, "with the row off one black, from the film's end to the meeting");
		Check(Raider.DarkBefore == 0.0 && Raider.WaitDark == 0.0, "the raider's picture stays clear from the film's end through the wait");
		Check(std::fabs(Raider.WaitS - 20.0) < 0.1 && Raider.Blacks == 1.0, "then the black comes as it did");
		Check(Raider.WaitT < 6.0 && Raider.FastInWait < 0.3 && Raider.bTagged, "the battle hardly moves on meanwhile, and the clock says why");
		Check(std::fabs(Pressed.WaitS - 3.0) < 0.1 && Pressed.MetReal < Off.MetReal + 4.0, "FLY ON costs only the seconds he took");
		Check(Defender.Blacks == 2.0 && Defender.DarkBefore >= 1.0 && Defender.WaitDark == 0.0, "the defender's black lifts as his fighters are up, and comes again after");
		Check(std::fabs(Defender.WaitS - 20.0) < 0.1, "with the whole wait between");
		std::printf("from the film's end to the meeting, real seconds: before %.1f, with the wait %.1f, flown on after three %.1f; a defender's %.1f\n", Off.MetReal, Raider.MetReal, Pressed.MetReal, Defender.MetReal);
	}

	if (Failures) std::printf("%d FAILED\n", Failures);
	else std::printf("orders before the formations meet: every check passed\n");
	return Failures ? 1 : 0;
}
