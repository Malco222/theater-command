// What there is to go to in an air battle (Battle/AirMoments), held one by one: Tools/air_screen/moments.sh runs it. Given
// recorded battles (Content/Data/AirBattles, or one of the Mac's) it flies them through the game's own flight core and
// holds what the screen would tell over a whole battle; with -v every telling is printed.
//   air_moments_test [-v] [att|def:]<battle.json> ...

#include "Battle/AirFeed.h"
#include "Battle/AirMoments.h"
#include "Battle/ScreenRest.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace AirMoments;

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (bRight) return;
		++Failures;
		std::printf("FAIL %s\n", What.c_str());
	}

	AirShow::Group One(int Id, int Side, bool bFighter, double X, AirShow::Act Doing = AirShow::Act::March)
	{
		AirShow::Group G;
		G.Id = Id;
		G.Side = Side;
		G.bFighter = bFighter;
		G.Job = bFighter ? "escort" : "route";
		G.State = "steady";
		G.X = X;
		G.Figures = G.Figures0 = 12;
		G.N = 34;
		G.Doing = Doing;
		return G;
	}

	using Sky = std::map<int, AirShow::Group>;

	std::vector<AirShow::PlaneOut> Nobody;

	std::string Line(const std::vector<Moment>& There)
	{
		std::string Out;
		for (const Moment& M : There) Out += (Out.empty() ? "" : ", ") + Says(M, "") + " @" + std::to_string(M.Group);
		return Out;
	}

	void HoldsTheKinds()
	{
		// (his bombers 1 with an escort 2; the enemy's fighters 11 and 12)
		Sky S = { { 1, One(1, 0, false, 0.0) }, { 2, One(2, 0, true, 500.0) }, { 11, One(11, 1, true, 40000.0) }, { 12, One(12, 1, true, 9000.0) } };
		Check(Now(S, Nobody, 0).empty(), "on the way in, nobody near: nothing to go to: " + Line(Now(S, Nobody, 0)));
		S[11].Quarry = S[12].Quarry = 1;
		std::vector<Moment> There = Now(S, Nobody, 0);
		Check(There.size() == 1 && There[0].What == Kind::Coming && There[0].Group == 12 && There[0].Count == 1 && There[0].bTrouble, "one near that makes for the bombers is told, the far one not yet: " + Line(There));
		S[11].X = 12000.0;
		There = Now(S, Nobody, 0);
		Check(There.size() == 1 && There[0].Count == 2 && There[0].Group == 12, "both near: the eye goes to the nearer: " + Line(There));
		Check(Says(There[0], "") == "60+ ENEMY FIGHTERS COMING AT YOUR BOMBERS", "their aircraft told in tens: " + Says(There[0], ""));
		S[11].N = 3;
		S[12].N = 4;
		Check(Says(Now(S, Nobody, 0)[0], "") == "ENEMY FIGHTERS COMING AT YOUR BOMBERS", "a handful without a number: " + Says(Now(S, Nobody, 0)[0], ""));
		S[2].Quarry = 12;
		There = Now(S, Nobody, 0);
		Check(There.size() == 1 && There[0].Count == 1 && There[0].Group == 11, "one his escort makes for is met: " + Line(There));
		S[12].Firing.push_back({});
		S[12].Firing.back().On = 1;
		There = Now(S, Nobody, 0);
		Check(There.size() == 2 && There[0].What == Kind::AtBombers && There[0].Group == 1, "one that fires at the bombers comes first, and the eye goes to the bombers: " + Line(There));
		S[1].State = "wavering";
		S[1].Run = 0.4;
		There = Now(S, Nobody, 0);
		Check(There.size() == 4 && There[2].What == Kind::Wavering && There[3].What == Kind::OurRun, "then who wavers, then the bomb run: " + Line(There));
		S[12].Doing = AirShow::Act::Rout;
		There = Now(S, Nobody, 0);
		Check(There.front().What == Kind::Coming, "an enemy that has broken is at nobody: " + Line(There));
	}

	void HoldsTheDefender()
	{
		Sky S = { { 1, One(1, 0, false, 0.0) }, { 2, One(2, 0, true, 500.0) }, { 11, One(11, 1, true, 40000.0) } };
		std::vector<Moment> There = Now(S, Nobody, 1);
		Check(There.size() == 1 && There[0].What == Kind::Loose && There[0].Group == 1, "bombers with nobody on them are told to the defender: " + Line(There));
		S[11].X = 73000.0;
		Check(Now(S, Nobody, 1).empty(), "his fighters still far off, on their way to all of them: nobody is told off for it yet");
		const Field Close{ 0.0, 0.0, 6000.0, 12000.0, 2.0 };
		S[1].X = 40000.0;
		S[11].X = 113000.0;
		Check(Now(S, Nobody, 1, &Close).size() == 1, "but near their target it is told, wherever his fighters are");
		S[1].X = 0.0;
		S[11].X = 40000.0;
		S[3] = One(3, 0, false, 900.0);
		S[3].N = 60;
		There = Now(S, Nobody, 1);
		Check(There.size() == 1 && There[0].Group == 3 && Says(There[0], "") == "90+ ENEMY BOMBERS: NO ONE IS ATTACKING THEM", "two such squadrons in one line, the eye to the bigger: " + Line(There));
		S.erase(3);
		S[11].Doing = AirShow::Act::Fight;
		Check(There.size() == 1 && Now(S, Nobody, 1).front().What == Kind::Fight, "with all his fighters in a fight there is nobody to send: " + Line(Now(S, Nobody, 1)));
		S[11].Doing = AirShow::Act::March;
		S[11].Quarry = 1;
		Check(Now(S, Nobody, 1).empty(), "a squadron of his makes for them: nothing to tell");
		S[1].Run = 0.1;
		There = Now(S, Nobody, 1);
		Check(There.size() == 1 && There[0].What == Kind::TheirRun, "on their bomb run they are told all the same: " + Line(There));
		std::vector<AirShow::PlaneOut> Light(3);
		for (AirShow::PlaneOut& P : Light)
		{
			P.Group = 1;
			P.bBombsGone = true;
		}
		Check(Now(S, Light, 1).empty(), "their bombs gone, there is nothing left to save");
		// (level bombers: the views tell of no run, so the target's ring says it, one telling for all of them)
		S[1].Run = 0.0;
		const Field At{ 0.0, 0.0, 6000.0, 12000.0, 2.0 };
		S[1].X = 5000.0;
		S[1].Face = -1.5707963;
		S[3] = One(3, 0, false, 4000.0);
		S[3].Face = -1.5707963;
		There = Now(S, Nobody, 1, &At);
		Check(There.size() == 1 && There[0].What == Kind::TheirRun && There[0].Count == 2 && There[0].Group == 3, "level bombers inside the target's ring are on their bomb run, told once for two, the eye to the one that nobody is on: " + Line(There));
		Check(Now(S, Nobody, 1).size() == 1 && Now(S, Nobody, 1)[0].What == Kind::Loose, "without the target known, as it was: " + Line(Now(S, Nobody, 1)));
		S.erase(3);
		S.erase(11);
		S[1].X = 0.0;
		Check(Now(S, Nobody, 1).empty(), "with no fighters left there is nobody to send");
	}

	void HoldsTheBook()
	{
		Sky S = { { 1, One(1, 0, false, 0.0) }, { 2, One(2, 0, true, 500.0) }, { 11, One(11, 1, true, 12000.0) }, { 12, One(12, 1, true, 9000.0) } };
		S[12].Quarry = 1;
		Book B;
		B.Read(Now(S, Nobody, 0), 100.0, -1);
		Check(B.Offered() && B.Offered()->What == Kind::Coming, "the first is offered at once");
		Check(B.Take(100.0) == 12, "N goes to the nearest of them");
		B.Read(Now(S, Nobody, 0), 101.0, -1);
		Check(!B.Offered(), "he has been there: it is not told again at once, though he looks elsewhere");
		S[11].Quarry = 1;
		B.Read(Now(S, Nobody, 0), 102.0, 12);
		Check(!B.Offered(), "with his eye on them a second one is not told either");
		B.Read(Now(S, Nobody, 0), 103.0, -1);
		Check(!B.Offered(), "for he saw it there");
		B.Read(Now(S, Nobody, 0), 103.0 + Book::Again + 0.5, -1);
		Check(B.Offered() != nullptr, "but it is told again later, where it still stands");

		// More of them than he saw is news.
		B.Clear();
		S[11].Quarry = -1;
		B.Read(Now(S, Nobody, 0), 10.0, -1);
		B.Take(10.0);
		S[11].Quarry = 1;
		B.Read(Now(S, Nobody, 0), 12.0, -1);
		Check(B.Offered() && B.Offered()->Count == 2, "two where he saw one: told");

		// The plate stands long enough to be read, whatever comes.
		B.Clear();
		S[2].State = "wavering";
		S[11].Quarry = S[12].Quarry = -1;
		B.Read(Now(S, Nobody, 0), 20.0, -1);
		Check(B.Offered() && B.Offered()->What == Kind::Wavering, "a squadron wavers");
		S[12].Quarry = 1;
		B.Read(Now(S, Nobody, 0), 20.5, -1);
		Check(B.Offered() && B.Offered()->What == Kind::Wavering, "half a second on, the words still stand");
		B.Read(Now(S, Nobody, 0), 20.0 + Book::Stays + 0.1, -1);
		Check(B.Offered() && B.Offered()->What == Kind::Coming, "then the weightier one takes their place");

		// A fight is never told, but N finds it; and pressed again and again N goes round all there is.
		B.Clear();
		Sky F = { { 1, One(1, 0, false, 0.0) }, { 2, One(2, 0, true, 500.0, AirShow::Act::Fight) }, { 3, One(3, 0, true, 800.0, AirShow::Act::Fight) } };
		F[3].Figures = 5;
		B.Read(Now(F, Nobody, 0), 30.0, -1);
		Check(!B.Offered(), "a fight alone asks for nothing");
		Check(B.Take(30.0) == 3, "but N goes to the hardest of them");
		F[1].Run = 0.2;
		B.Read(Now(F, Nobody, 0), 31.0, 3);
		Check(B.Take(31.0) == 1, "to the bomb run as it begins");
		B.Read(Now(F, Nobody, 0), 32.0, 1);
		Check(B.Take(32.0) == 3, "and back to the fight");
		B.Read(Now(F, Nobody, 0), 33.0, 3);
		Check(B.Take(33.0) == 1, "and round again");
		B.Read({}, 34.0, -1);
		Check(B.Take(34.0) == -1, "nothing there: nowhere to go");
	}

	void HoldsTheQuiet()
	{
		// (the target at 0, its ring at 6 km, its guns at 12; his bombers 30 km out, his escort beside them, beaten enemies)
		const Field At{ 0.0, 0.0, 6000.0, 12000.0, 2.0 };
		const auto Near = [](double Is, double Want) { return std::abs(Is - Want) < 0.05; };
		Sky S = { { 1, One(1, 0, false, 30000.0) }, { 2, One(2, 0, true, 30500.0) }, { 11, One(11, 1, true, 36000.0) } };
		S[11].Job = "home";
		Check(Near(CalmFor(S, Nobody, At), 18000.0 / 170.0), "nobody after anybody: quiet as far as the guns: " + std::to_string(CalmFor(S, Nobody, At)));
		S[2].Quarry = 11;
		Check(Near(CalmFor(S, Nobody, At), 2500.0 / 480.0), "his escort is after one that flies home: as far as that meeting: " + std::to_string(CalmFor(S, Nobody, At)));
		S[2].Quarry = -1;
		S[11].Job = "intercept";
		Check(Near(CalmFor(S, Nobody, At), 2500.0 / 480.0), "an enemy that presses, both ways at the fighters' fastest: " + std::to_string(CalmFor(S, Nobody, At)));
		S[11].X = 32000.0;
		Check(CalmFor(S, Nobody, At) == 0.0, "within reach of each other: none");
		S[11].X = 90000.0;
		S[2].Doing = AirShow::Act::Fight;
		Check(CalmFor(S, Nobody, At) == 0.0, "anybody in a fight: none");
		S.erase(2);
		S[11].Job = "home";
		S[1].X = 11000.0;
		S[1].Flak = { "heavy" };
		Check(UnderFlak(S) && Near(CalmFor(S, Nobody, At), 5000.0 / 170.0), "under the guns: as far as the target's ring: " + std::to_string(CalmFor(S, Nobody, At)));
		S[1].Run = 0.1;
		Check(CalmFor(S, Nobody, At) == 0.0, "a strike's bomb run: none");
		S[1].Run = 0.0;
		// (a level formation flies in to the west: on its run from the ring on, its doors open 17.5 battle seconds later)
		S[1].Face = -1.5707963;
		S[1].X = 5150.0;
		Check(OnRun(S, Nobody, At) && Near(InRing(S[1], At), 5.0) && Near(CalmFor(S, Nobody, At), 12.5), "in the ring: until its bomb doors open: " + std::to_string(CalmFor(S, Nobody, At)));
		S[3] = One(3, 0, false, 13000.0);
		S[3].Face = -1.5707963;
		Check(Near(CalmFor(S, Nobody, At), 12.5), "a formation still outside the guns stops nothing once another is on its run: " + std::to_string(CalmFor(S, Nobody, At)));
		S.erase(3);
		S[1].X = 2500.0;
		Check(CalmFor(S, Nobody, At) == 0.0, "its doors open: none");
		S[1].X = 11000.0;
		S[1].Job = "home";
		Check(CalmFor(S, Nobody, At) == CalmMost, "all on their way home: nothing to come");

		// (by night: a quarter of its circle flown, then round; and the green flares, a minute of battle after the red)
		S[1].Job.clear();
		S[1].X = 5000.0;
		S[1].Dark.bGreen = true;
		S[1].Dark.Round = 0.25;
		Check(Near(CalmFor(S, Nobody, At), 0.75 * CircleM / 170.0), "it circles for the green flares: until it is round: " + std::to_string(CalmFor(S, Nobody, At)));
		S[1].Dark.Round = -1.0;
		S[1].X = 11000.0;
		Check(Near(CalmFor(S, Nobody, At), (5000.0 + CircleM) / 170.0), "it is to circle at the ring: until it has been there and round: " + std::to_string(CalmFor(S, Nobody, At)));
		Check(GreenNext(S, 50.0) && !GreenNext(S, -1.0), "the green flares come before the target");
		S[1].Dark.bGreen = false;
		Check(!GreenNext(S, 50.0), "but not to one that bombs on the red");
		Check(Near(CalmFor(S, Nobody, At), 5000.0 / 170.0), "it bombs on the red: as far as the ring");
		S[1].Dark.bGreen = true;
		S[1].X = 5000.0;
		S[1].Dark.bBeen = true;
		Check(Near(CalmFor(S, Nobody, At), 17.5 - 1000.0 / 170.0), "it has been round, within the target's ring: to its bomb doors: " + std::to_string(CalmFor(S, Nobody, At)));
		// (by night the run is counted from the flares a formation goes for, up the board)
		Field Marked{ 0.0, 70000.0, 6000.0, 12000.0, 2.0 };
		Sky D = { { 1, One(1, 0, false, 0.0) } };
		D[1].Y = 65700.0;
		D[1].Dark.bTold = true;
		D[1].Flak = { "heavy" };
		Check(Near(CalmFor(D, Nobody, Marked), 7.5), "by night in the ring, no flares down: to its doors: " + std::to_string(CalmFor(D, Nobody, Marked)));
		Marked.Mark({ { 0.0, 70850.0, 850.0, 0.0, false, "fair" }, { 0.0, 69830.0, 170.0, 0.0, true, "good" } });
		Check(Marked.bGreenBetter && Near(CalmFor(D, Nobody, Marked), 12.5), "on red flares that lie long: so much later: " + std::to_string(CalmFor(D, Nobody, Marked)));
		D[1].Dark.bGreen = D[1].Dark.bBeen = true;
		Check(Near(CalmFor(D, Nobody, Marked), 6.5), "come round for the green, a little short: so much sooner: " + std::to_string(CalmFor(D, Nobody, Marked)));
		D[1].Dark.bBeen = false;
		Check(!OnRun(D, Nobody, Marked) && Near(CalmFor(D, Nobody, Marked), CircleM / 170.0), "still to go round for them: its circle first: " + std::to_string(CalmFor(D, Nobody, Marked)));
		S[1].X = 40000.0;
		Check(FlaresIn(-1.0, -1.0, 340.0, 2.0) < 0.0 && FlaresIn(336.0, 396.0, 400.0, 2.0) < 0.0, "no green flares to come before the red fell, nor after the green did");
		Field Dark = At;
		Dark.Flares = FlaresIn(336.0, -1.0, 350.0, 2.0);
		Check(Near(Dark.Flares, 46.0) && Near(CalmFor(S, Nobody, Dark), 46.0), "the green flares come first: until they fall: " + std::to_string(Dark.Flares));
		Check(FlaresIn(336.0, -1.0, 397.0, 2.0) == 0.0, "a step late: at once");
		Check(Near(FlaresIn(336.0, 395.4, 394.9, 2.0), 0.5), "told of by a view that runs ahead of the picture: not fallen before it shows them");

		Book B;
		B.Read({}, 10.0, -1);
		B.Rest(50.0, false, 10.0);
		Check(!B.Quiet(), "not said in the first instant");
		B.Rest(49.5, false, 10.6);
		Check(B.Quiet() && std::string(B.QuietSays()) == "ALL QUIET", "then it is");
		B.Rest(CalmWorth - 1.0, true, 60.0);
		Check(B.Quiet() && std::string(B.QuietSays()) == "ONLY FLAK UNTIL THE TARGET", "said on a little below what it is worth, and the guns told");
		Sky W = { { 1, One(1, 0, false, 0.0) }, { 3, One(3, 0, true, 500.0) } };
		W[3].State = "wavering";
		B.Read(Now(W, Nobody, 0), 60.5, -1);
		B.Rest(CalmWorth - 1.0, false, 60.5);
		Check(B.Offered() && !B.Quiet(), "a squadron that wavers comes before it");
		B.Read({}, 63.0, -1);
		B.Rest(CalmWorth - Book::QuietOut - 0.1, false, 63.0);
		Check(!B.Quiet(), "with little of it left it is not worth a key");
		B.Rest(CalmWorth - 0.1, false, 64.0);
		B.Rest(CalmWorth - 0.1, false, 65.0);
		Check(!B.Quiet(), "nor does it come back for that");
		Book N;
		N.Read({}, 340.0, -1);
		N.Rest(40.0, true, 340.0, true);
		N.Rest(40.0, true, 341.0, true);
		Check(N.Quiet() && std::string(N.QuietSays()) == "SEARCHLIGHTS AND FLAK UNTIL THE TARGET", "by night the lights are told of too");
		N.Rest(54.0, true, 342.0, true, true);
		Check(std::string(N.QuietSays()) == "SEARCHLIGHTS AND FLAK UNTIL THE GREEN FLARES", "and the green flares, where they come first");
		N.Rest(53.0, false, 343.0, true, true);
		Check(std::string(N.QuietSays()) == "ALL QUIET UNTIL THE GREEN FLARES", "with no guns at them as well");
		N.Rest(15.0, true, 344.0, true, false, true);
		Check(N.Quiet() && std::string(N.QuietSays()) == "SEARCHLIGHTS AND FLAK UNTIL THE BOMB DOORS OPEN", "on the bomb run, what comes next is its doors");
		N.Rest(15.0, true, 345.0, false, false, true);
		Check(std::string(N.QuietSays()) == "ONLY FLAK UNTIL THE BOMB DOORS OPEN", "by day too");
	}

	/** One recording flown; what the plate would say to one who never presses N, and to one who always does. */
	void Fly(std::string Path, bool bVerbose)
	{
		std::string Me;
		if (Path.rfind("att:", 0) == 0 || Path.rfind("def:", 0) == 0)
		{
			Me = Path.substr(0, 3);
			Path = Path.substr(4);
		}
		std::ifstream In(Path);
		std::stringstream Whole;
		Whole << In.rdbuf();
		AirFeed::Recording R;
		std::string Error;
		if (!AirFeed::ReadRecording(Whole.str(), R, Error) || R.Views.empty())
		{
			Check(false, Path + ": " + Error);
			return;
		}
		const std::string Side = Me.empty() ? R.Views.front().Head.Me : Me;
		const int Mine = Side == "def" ? 1 : 0;
		AirShow::Show Show(R.Seed ? R.Seed : 238);
		AirFeed::Apply(R.Board, Show);
		Show.SetSmooth(true);
		Book Never, Always;
		size_t Next = 0;
		std::string Up;
		double UpAt = 0.0, Told = 0.0, First = -1.0, Short = 1.0e9;
		int Watch = -1, Times = 0, Presses = 0;
		std::set<int> Kinds;
		Field At{ R.Board.TargetX, R.Board.TargetY, R.Board.TargetR, R.Board.FlakR, R.Board.Scale };
		AirFeed::NightNow Dark; // (a raid by night: its flares, and from when on the raid is at the target's lights)
		double Lit = -1.0, GreenAt = -1.0;
		Book Skips, Sits;
		bool bPassing = false, bDoors = false, bCut = false;
		ScreenRest::QuietPass Hands; // (one who only watches: the row quietpass presses the key for him)
		ByItself Alone;
		size_t Seen = 0;
		double Spared = 0.0;
		int Cuts = 0, Lost = 0, Unseen = 0;
		double Met = -1.0, Home = -1.0, Idle = 0.0, Passed = 0.0, CalmAt = -1.0e9;
		int Skipped = 0;
		const double Step = 0.1, End = R.Views.back().Head.T;
		double T = R.Views.front().Head.T;
		for (; T < End; T += Step)
		{
			while (Next < R.Views.size() && R.Views[Next].Head.T <= T + 1.0 + 1e-9)
			{
				const AirFeed::Frame& View = R.Views[Next++];
				Show.Take(View.Head.T, View.Groups, View.Events, View.Ships, &View.Marks);
				if (Met < 0.0 && View.Head.Contact >= 0.0) Met = View.Head.T;
				if (Home < 0.0 && View.Head.bWinding) Home = View.Head.T;
				Dark = View.Head.Night;
				if (Lit < 0.0 && !Dark.Fallen.empty()) Lit = View.Head.T;
				if (GreenAt < 0.0 && Dark.Of(true)) GreenAt = Dark.Of(true)->At;
			}
			Show.Advance(T);
			Show.Effects.clear();
			const std::vector<Moment> There = Now(Show.Groups(), Show.Planes(), Mine, &At);
			for (const Moment& M : There) Check(Show.Groups().count(M.Group) && Show.Groups().at(M.Group).Figures > 0, Path + ": a moment with nobody in it");
			Never.Read(There, T, -1);
			Always.Read(There, T, Watch);
			if (Always.Offered())
			{
				Watch = Always.Take(T);
				++Presses;
			}
			// (and one who passes every quiet stretch over, as the scene does: AAirBattle::CalmNow, PassGoesOn. It looks a step
			// of TimeCut::HurryStep, 0.8 battle seconds, ahead: no fight and no bomb run may begin within it)
			// (by night from the target's lights on: AirDesk::Desk::AtTheLights)
			const bool bFlown = ((Met >= 0.0 && T >= Met) || (Lit >= 0.0 && T >= Lit)) && (Home < 0.0 || T < Home) && !Show.StrikeOn();
			At.Flares = FlaresIn(Dark.Of(false) ? Dark.Of(false)->At : -1.0, GreenAt, T, At.Scale);
			At.Mark(Show.Markers());
			const double Calm = bFlown ? CalmFor(Show.Groups(), Show.Planes(), At) : 0.0;
			bool bBusy = false;
			for (const auto& [Id, G] : Show.Groups()) bBusy = bBusy || G.Doing == AirShow::Act::Fight || G.Run > 0.0;
			if (bBusy) Check(T - CalmAt > 0.8, Path + ": a fight begins where a quiet stretch would be passed over, at " + std::to_string(T));
			const bool bOpen = std::any_of(Show.Planes().begin(), Show.Planes().end(), [](const AirShow::PlaneOut& P) { return P.Side == 0 && P.bShown && !P.bFalling && P.Bay > 0.0; });
			if (bOpen && !bDoors) Check(T - CalmAt > 0.8, Path + ": the bomb doors open where a quiet stretch would be passed over, at " + std::to_string(T));
			bDoors = bOpen;
			if (GreenAt >= 0.0 && T >= GreenAt && T < GreenAt + Step) Check(T - CalmAt > 0.8, Path + ": the green flares fall where a quiet stretch would be passed over, at " + std::to_string(T));
			if (Calm >= CalmLeft) CalmAt = T;
			bPassing = bPassing && Calm >= CalmLeft;
			Skips.Read(There, T, -1);
			Skips.Rest(bPassing ? 0.0 : Calm, UnderFlak(Show.Groups()), T, R.Board.Dark.bGiven, GreenNext(Show.Groups(), At.Flares), OnRun(Show.Groups(), Show.Planes(), At));
			if (Skips.Quiet())
			{
				bPassing = true;
				++Skipped;
				if (bVerbose) std::printf("  %6.1f            %s: N\n", T, Skips.QuietSays());
			}
			const int Before = Lost;
			for (; Seen < R.Views.size() && R.Views[Seen].Head.T <= T + 1e-9; ++Seen) Lost = R.Views[Seen].Head.LostAtt + R.Views[Seen].Head.LostDef;
			Unseen += bCut ? Lost - Before : 0;
			bCut = bCut && Calm >= CalmLeft && !Alone.Breaks(Lost);
			if (!bCut) Alone.Ends();
			const bool bCounts = Alone.Counts(Lost, Sits.OnlyFlak(), R.Board.Dark.bGiven);
			Sits.Read(There, T, -1);
			Sits.Rest(bCut ? 0.0 : Calm, UnderFlak(Show.Groups()), T, R.Board.Dark.bGiven, GreenNext(Show.Groups(), At.Flares), OnRun(Show.Groups(), Show.Planes(), At));
			Spared += bCut ? Step : 0.0;
			// (at x1 half of real time is run, AirDesk::Clock::SetRealPace: a battle second takes twice the board's scale in real
			// ones; in frames short enough for the wait to count)
			for (int F = 0; F < 4 && !bCut; ++F)
			{
				if (Hands.Step(Step * At.Scale * 2.0 / 4.0, Sits.Quiet() && bCounts, Sits.OnlyFlak() ? ScreenRest::QuietPass::UnderFlak : ScreenRest::QuietPass::InTheAir))
				{
					bCut = true;
					Alone.Begins();
					++Cuts;
					Check(!(R.Board.Dark.bGiven && Sits.OnlyFlak()), Path + ": the key presses itself under the guns by night, at " + std::to_string(T));
				}
			}
			Idle += bFlown && !bBusy ? Step : 0.0;
			Passed += bPassing ? Step : 0.0;
			std::string Is;
			if (const Moment* M = Never.Offered())
			{
				const auto Of = Show.Groups().find(M->Group);
				Is = Says(*M, Of == Show.Groups().end() ? "" : Of->second.Name);
				Kinds.insert(static_cast<int>(M->What));
				Told += Step;
				if (First < 0.0) First = T;
			}
			if (Is != Up)
			{
				if (!Up.empty())
				{
					if (bVerbose) std::printf("  %6.1f to %6.1f  %s\n", UpAt, T, Up.c_str());
					Short = std::min(Short, T - UpAt);
					++Times;
				}
				Up = Is;
				UpAt = T;
			}
		}
		if (bVerbose && !Up.empty()) std::printf("  %6.1f to %6.1f  %s\n", UpAt, T, Up.c_str());
		std::printf("%s (%s): %.0f battle s, first told at %.0f, up for %.0f s in %d tellings of %d kinds, the shortest %.1f s; one who always presses N does so %d times; between the meeting (by night the first flares) and the way home %.0f s with nobody fighting, %.0f of them passed over in %d presses, %.0f in %d by themselves (%d fell in those, each one giving the battle back)\n", Path.substr(Path.find_last_of('/') + 1).c_str(), Side.c_str(), End - R.Views.front().Head.T, First, Told, Times, static_cast<int>(Kinds.size()), Times ? Short : 0.0, Presses, Idle, Passed, Skipped, Spared, Cuts, Unseen);
	}
}

/** The key that presses itself, under fire (AirMoments::ByItself). */
static void HoldsByItself()
{
	ByItself One;
	Check(One.Counts(0, false, false) && One.Counts(0, true, false) && One.Counts(0, false, true) && !One.Counts(0, true, true), "by itself: under the guns by night never, else it may");
	Check(!One.Counts(2, true, false) && One.Counts(2, true, false), "by itself: a new loss begins the wait anew, once");
	Check(!One.Breaks(5), "by itself: nothing to break before it has begun");
	One.Begins();
	Check(!One.Breaks(2) && One.Breaks(3), "by itself: the first that falls gives the battle back");
	One.Ends();
	Check(!One.Breaks(9), "his own N goes on past a loss: he asked for it");
}

int main(int Argc, char** Argv)
{
	HoldsByItself();
	HoldsTheKinds();
	HoldsTheDefender();
	HoldsTheBook();
	HoldsTheQuiet();
	bool bVerbose = false;
	for (int K = 1; K < Argc; ++K)
	{
		if (std::string(Argv[K]) == "-v") bVerbose = true;
		else Fly(Argv[K], bVerbose);
	}
	std::printf(Failures == 0 ? "all of it as it should be\n" : "%d failed\n", Failures);
	return Failures == 0 ? 0 : 1;
}
