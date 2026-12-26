// Orders before the formations meet (Battle/AirFirstOrders), held one by one: Tools/air_screen/first_orders.sh runs it.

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
		Check(For(Now).Now == Climb::None, std::string("a squadron told to ") + Job + " is not sent up");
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
	Check(For({}).Now == Climb::None, "an empty sky asks nothing");

	// ---- What is said. ----
	for (const Climb Each : { Climb::Ready, Climb::Close, Climb::Late, Climb::Fighting }) Check(!HighSays(Each).empty(), "HIGH says how a climb stands");
	for (const Climb Each : { Climb::None, Climb::Up, Climb::Level }) Check(HighSays(Each).empty(), "else its own sentence stands");
	Check(Offers(Climb::Ready) && Offers(Climb::Close) && !Offers(Climb::Late) && !Offers(Climb::Level) && !Offers(Climb::Fighting) && !Offers(Climb::Up) && !Offers(Climb::None), "a climb is asked for in time or as a risk, never too late");
	{
		FirstWord None, Today, Last;
		Today.Give();
		Last.AsLastTime();
		Check(FilmSays(None) != FilmSays(Today) && FilmSays(Today) != FilmSays(Last) && FilmAsks(None) == "SEND YOUR FIGHTERS HIGH" && FilmAsks(Today) == "YOUR FIGHTERS GO HIGH" && FilmAsks(Last) == "YOUR FIGHTERS GO HIGH, AS LAST TIME", "the film's button: asked, given, standing from last time");
	}
	Check(MetSays(0, 0) != MetSays(2, 0) && MetSays(2, 0) != MetSays(2, 1), "what he is asked, what is under way and what came of it are three things");

	// ---- Whether the film asks. ----
	auto Asked = [](const Sky& Groups, int Side) { return Asks(Groups, Side, TargetX, TargetY, Scale); };
	Now = WayIn(2000.0);
	Check(Asked(Now, 0) && !Asked(Now, 1), "the raider with an escort is asked; a defender with no fighters is not");
	Now[3] = Flying(3, 1, true, 50000.0, 70000.0, "wait");
	Check(Asked(Now, 1), "the defender whose fighters stand on the ground is asked");
	Now[3].Figures = 0;
	Check(!Asked(Now, 1), "not for a squadron with nobody left");
	Now[1].CountAlt = 7200.0;
	Check(!Asked(Now, 0), "nor the raider whose fighters are up there");
	Now.erase(1);
	Check(!Asked(Now, 0), "nor one with bombers alone");

	// ---- His word, carried out. ----
	auto Next = [](FirstWord& Word, const Sky& Groups, int Side, bool bMet = false) { return Word.Next(Groups, Side, TargetX, TargetY, Scale, bMet); };
	using Sent = std::vector<int>;
	{
		FirstWord Word;
		Now = WayIn(2000.0);
		Check(Next(Word, Now, 0).empty() && Next(Word, Now, 0, true).empty() && !Word.Over(), "without his word nobody is sent, and nothing is told as they meet");
		Word.Give();
		Check(Next(Word, Now, 0) == Sent{ 1 } && Word.Sent() == 1 && Word.There() == 0, "the raider's escort goes at once, the bombers stay");
		Check(Next(Word, Now, 0).empty(), "each squadron is sent once");
		Now[1].CountAlt = 7200.0;
		Next(Word, Now, 0);
		Check(Word.There() == 1 && !Word.Over(), "and is known to have got there");
		Now[1].CountAlt = 4500.0; // (it dives as they meet)
		Next(Word, Now, 0, true);
		Check(Word.Over() && Word.There() == 1, "as they meet it is over, and that it was up there still counts");
		Check(Next(Word, WayIn(2000.0), 0).empty(), "and nobody is sent after");
	}
	{
		FirstWord Word;
		Now = WayIn(2000.0);
		Now[3] = Flying(3, 1, true, 50000.0, 70000.0, "wait");
		Now[4] = Flying(4, 1, true, 51000.0, 66000.0, "wait");
		Word.Give();
		Check(Next(Word, Now, 1).empty() && Word.Sent() == 0, "a defender's word is kept while they stand on the ground");
		Now[3].Job = "intercept";
		Now[3].CountAlt = 1800.0;
		Check(Next(Word, Now, 1) == Sent{ 3 }, "the first up goes");
		Now[1].Y = Now[2].Y = 58000.0;
		Now[4].Job = "intercept";
		Check(Next(Word, Now, 1).empty() && Word.Sent() == 1, "one that comes up with the raid upon it stays as it is");
		Now[1].Y = Now[2].Y = 2000.0;
		Check(Next(Word, Now, 1) == Sent{ 4 } && Word.Sent() == 2, "and goes once there is time again");
	}
	{
		FirstWord Word;
		Now = WayIn(2000.0);
		Now[3] = Flying(3, 1, true, 50000.0, 60000.0, "wait");
		Word.Give();
		Next(Word, Now, 1, true);
		Check(Word.Over() && Word.Sent() == 0, "met with nobody up: over, and there was no time");
	}

	{
		// (last time's word: it stands while the film runs, may be taken back, and goes out as the film ends)
		FirstWord Word;
		Now = WayIn(2000.0);
		Word.AsLastTime();
		Check(Word.Given() && Word.Waits() && Word.Usual() && Next(Word, Now, 0).empty() && Word.Sent() == 0, "last time's word waits for the film's end");
		Word.Go();
		Check(!Word.Waits() && Word.Usual() && Next(Word, Now, 0) == Sent{ 1 }, "and goes out then");
		Word.TakeBack();
		Check(Word.Given(), "what is on its way is not taken back");
		FirstWord Not;
		Not.AsLastTime();
		Not.TakeBack();
		Check(!Not.Given() && !Not.Waits() && Next(Not, Now, 0).empty(), "taken back in the film: nobody is sent");
		Not.Give();
		Check(Not.Given() && !Not.Usual() && Next(Not, Now, 0) == Sent{ 1 }, "and given again after all");
		FirstWord Met;
		Met.AsLastTime();
		Next(Met, Now, 0, true);
		Check(Met.Over() && Met.Sent() == 0, "met before the film was over: nobody was sent");
	}

	if (Failures) std::printf("%d FAILED\n", Failures);
	else std::printf("orders before the formations meet: every check passed\n");
	return Failures ? 1 : 0;
}
