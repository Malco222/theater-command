// The last picture of a battle in the air: those who are left fly on home (Battle/AirLastShot, AirShow::Show::FlyOn;
// AIR-SCENE.md item 214, release 2, 26 December 2026; the owner: "i want the air battles to be grand and epic feeling", "more
// realistic, and dramatic battles"; the Battle rules card's row "flyLastShot").
//
// It plays recorded battles to their end as the scene does, then flies them on for a minute and a half, once for each side, and
// measures:
// - without the row, the picture as it was: the show asked for a later time than its last view's moves nobody;
// - they fly: every aircraft that was up goes on at an aircraft's speed, none jumps, none turns back, none fires, none of them is
//   struck down once the first seconds are over, and what the rules' groups hold does not change;
// - the shot: begun in the first frame where somebody is left, whom it begins beside in the picture at every moment, large at
//   first; as many of those she flies with in it when it has fallen back as there were near her; it stands under them by the time
//   the card is up; no fast turn, no jump, nobody near the eye, never in the ground or the deck of cloud; a thousand frames cost
//   next to nothing;
// - his hand: over at once, and not begun again;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_last_test [--high] [--seed N] [--list] <recording.json> ...
//        air_last_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLastShot.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;
	int Failed = 0;
	unsigned Seed = 0;
	bool bList = false;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	/** The show as the scene has it with the rows that ship on. */
	void Dress(const AirFeed::Recording& Rec, AirShow::Show& Show, AirSky::Field& Sky)
	{
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetNoStall(true);
		Show.SetGunTrue(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.SetFlakHits(true);
		Show.SetFallLooks(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		Show.SetBail(true);
		Show.SetCrashes(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (Land && !Land->IsEmpty())
		{
			Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			Place.Ground = Show.Ground;
			Place.GroundTop = AirGround::BoardLand::LandHigh;
		}
		Place.bBreak = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
		Sky = AirSky::Lay(Rec.Board.Cloud, Place);
		Show.CloudTop = Sky.DeckTop;
	}

	void Battle(const std::string& Path, bool bHigh)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		if (bHigh)
		{
			AirFeed::RaiseTo(Rec.Board, true, AirHeights::Level::High);
			AirFeed::RaiseViews(Rec.Board, Rec.Views);
		}
		// (a recording that breaks off in the middle of the fight: the rules tell the end of every battle that has a last shot,
		// and what is still waiting for its burst then waits no longer)
		bool bEndTold = false;
		for (const AirFeed::Frame& F : Rec.Views) for (const AirShow::Event& E : F.Events) bEndTold = bEndTold || E.What == "end";
		if (!bEndTold)
		{
			AirShow::Event E;
			E.T = Rec.Views.back().Head.T;
			E.What = "end";
			Rec.Views.back().Events.push_back(E);
		}
		AirShow::Show Show(Seed ? Seed : Rec.Seed ? Rec.Seed : 238u);
		AirSky::Field Sky;
		Dress(Rec, Show, Sky);
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale), Dt = 1.0 / 30.0, Pace = 0.5;
		size_t Next = 0;
		const auto Feed = [&](double T)
		{
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9)
			{
				const AirFeed::Frame& F = Rec.Views[Next++];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			}
		};
		// (the battle, flown five times as fast as he sees it: nothing of it is looked at here but where it ends)
		double T = Rec.Views.front().Head.T;
		Feed(T);
		Show.Advance(T);
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 5.0 * Dt / Scale);
			Feed(T);
			Show.Advance(T);
			Show.Effects.clear();
		}
		std::map<int, AirShow::PlaneOut> Was;
		for (const AirShow::PlaneOut& P : Show.Planes()) Was[P.Key] = P;
		std::map<int, AirShow::Group> Groups; // (as the rules' last view has them: one that is down, or gone from it, flies nowhere)
		for (const AirShow::Group& G : Rec.Views.back().Groups) Groups[G.Id] = G;
		// Without the row: asked for more, nobody stirs.
		Show.Advance(End + 3.0);
		double Stirred = 0.0;
		for (const AirShow::PlaneOut& P : Show.Planes()) Stirred = std::max(Stirred, (P.At - Was[P.Key].At).Length());
		Check(Stirred < 1e-6, "without the row the picture stands as it did", Said("%.9f m, shown to %.3f of %.3f", Stirred, Show.Shown(), End));

		// With it, for each side.
		const int Mine = Rec.Views.front().Head.Me == "def" ? 1 : 0;
		AirLastShot Shots[2];
		const Vec Sun = Vec(0.5, -0.6, 0.62).Unit();
		struct Looked
		{
			double Lost = 0.0, First = 0.0, Turned = 0.0, Jump = 0.0, Near = 1e9, HerUp = 0.0, Dull = 0.0, When = 0.0;
			int Deck = 0, Low = 0, About = 0, AtLast = 0, Frames = 0, Least = 9999, Who = 0;
			bool bFighter = false, bStruck = false;
			Vec Way, Eye;
		} Its[2];
		std::map<int, double> Way; // (how far each has flown, from the first second on)
		double Jump = 0.0, Longest = 0.0, Slowest = 1e9, Fastest = 0.0;
		int Fired = 0, Struck = 0;
		std::string Whose;
		std::set<int> Down;
		for (const auto& Pair : Was) if (Pair.second.bFalling) Down.insert(Pair.first);
		const int Frames = static_cast<int>(90.0 / Dt);
		double Flown = End;
		for (int N = 0; N <= Frames; ++N)
		{
			Flown += Dt * Pace / Scale;
			Show.FlyOn(Flown + 1.0);
			Show.Advance(Flown);
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bOnGround) continue;
				const auto Before = Was.find(P.Key);
				if (Before != Was.end() && Before->second.bShown && !Before->second.bOnGround)
				{
					const double By = (P.At - Before->second.At).Length();
					if (N > 30) Way[P.Key] += By;
					if (By > Jump)
					{
						Jump = By;
						Whose = Said(" by aircraft %.0f at %.1f s", P.Key, N * Dt);
					}
				}
				// (a burst already under way, or opened in the last view's own second, runs out: two air seconds, at half pace)
				Fired += P.bFiring && N * Dt > 4.5 ? 1 : 0;
				if (P.bFalling && Down.insert(P.Key).second && N * Dt > 3.0) ++Struck;
				if (N == 30) Way[P.Key] = 0.0;
			}
			Was.clear();
			for (const AirShow::PlaneOut& P : Show.Planes()) Was[P.Key] = P;
			for (int Side = 0; Side < 2; ++Side)
			{
				AirLastShot& Shot = Shots[Side];
				Looked& It = Its[Side];
				AirLastShot::Told Now;
				Now.Real = Dt;
				Now.Pace = Pace;
				Now.Side = Side;
				Now.Sun = Sun;
				Now.Base = Sky.Base;
				const auto Began = std::chrono::steady_clock::now();
				if (!Shot.Tried()) Shot.Begin(Show, Now);
				else Shot.Watch(Show, Now);
				Longest = std::max(Longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
				if (!Shot.On()) continue;
				const AirDesk::BombEye::Shot& Out = Shot.Now();
				const Vec F = (Out.Look - Out.Eye).Unit(), R = F.Cross(Vec(0.0, 0.0, 1.0)).Unit(), U = R.Cross(F);
				const double Half = std::tan(0.5 * Out.Lens * Pi / 180.0);
				int Many = 0, About = 0;
				bool bHer = false;
				const auto Her = Was.find(Shot.Plane);
				for (const auto& Pair : Was)
				{
					const AirShow::PlaneOut& P = Pair.second;
					if (!P.bShown || P.bOnGround) continue;
					const Vec D = P.At - Out.Eye;
					if (D.Length() < It.Near)
					{
						It.Near = D.Length();
						It.Who = P.Key;
						It.When = N * Dt;
					}
					const double Z = D.Dot(F), Across = Z > 5.0 ? D.Dot(R) / (Z * Half) : 9.0, Up = Z > 5.0 ? D.Dot(U) / (Z * Half * 9.0 / 16.0) : 9.0;
					const double Pixels = Z > 5.0 ? P.Span * 1920.0 / (2.0 * Half * Z) : 0.0;
					const bool bIn = std::fabs(Across) < 1.0 && std::fabs(Up) < 1.0;
					if (P.Key == Shot.Plane)
					{
						bHer = bIn && Pixels >= 30.0;
						It.bStruck = It.bStruck || P.bFalling;
						It.HerUp = Up;
						if (N == 0) It.First = Pixels;
						It.bFighter = P.bFighter;
					}
					Many += bIn && Pixels >= 12.0 ? 1 : 0;
					if (Her != Was.end() && P.Side == Her->second.Side && P.bFighter == Her->second.bFighter && !P.bFalling) About += (P.At - Her->second.At).Length() < AirLastShot::LoneM ? 1 : 0;
				}
				It.Lost += bHer || It.bStruck ? 0.0 : Dt;
				It.Dull += Many == 0 ? Dt : 0.0;
				It.Least = std::min(It.Least, Many);
				if (N == 0) It.About = About;
				if (N * Dt <= AirLastShot::DrawS) It.AtLast = Many;
				if (N > 0)
				{
					It.Turned = std::max(It.Turned, std::atan2(F.Cross(It.Way).Length(), F.Dot(It.Way)) * 180.0 / Pi / Dt);
					It.Jump = std::max(It.Jump, (Out.Eye - It.Eye).Length() / Dt);
				}
				It.Way = F;
				It.Eye = Out.Eye;
				It.Deck += Show.CloudTop > 0.0 && Out.Eye.Z > Sky.Base && Out.Eye.Z < Show.CloudTop ? 1 : 0;
				It.Low += Out.Eye.Z < std::max(0.0, Show.Ground ? Show.Ground(Out.Eye.X, Out.Eye.Y) : 0.0) + 25.0 ? 1 : 0;
				++It.Frames;
			}
			Show.Effects.clear();
		}
		int Up = 0;
		const double For = (Frames - 30) * Dt * Pace;
		for (const auto& Pair : Was)
		{
			const AirShow::PlaneOut& P = Pair.second;
			if (!P.bShown || P.bOnGround || P.bFalling || !Way.count(P.Key)) continue;
			const auto Kept = Groups.find(P.Group);
			if (Kept == Groups.end() || Kept->second.Doing != AirShow::Act::March) continue;
			const double Fast = Way[P.Key] / For;
			Slowest = std::min(Slowest, Fast);
			Fastest = std::max(Fastest, Fast);
			++Up;
		}
		bool bSame = true;
		for (const auto& Pair : Groups)
		{
			const AirShow::Group& G = Pair.second;
			const auto Now = Show.Groups().find(G.Id);
			bSame = bSame && Now != Show.Groups().end() && Now->second.Figures == G.Figures && Now->second.N == G.N && Now->second.State == G.State && Now->second.Side == G.Side;
		}
		std::printf("%s%s: over at %.1f, %d fly on, %.0f to %.0f m/s; his side's shot beside %d, the other's beside %d; its longest look %.1f ms\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bHigh ? " (high)" : "",
			End, Up, Up ? Slowest : 0.0, Fastest, Shots[Mine].Plane, Shots[1 - Mine].Plane, Longest);
		Check(Up == 0 || (Slowest > 50.0 && Fastest < 260.0), "they fly on at an aircraft's speed", Up ? Said("%.0f to %.0f m an air second", Slowest, Fastest) : "none up");
		Check(Jump <= 260.0 * Dt * Pace + 0.5, "nobody jumps", Said("%.1f m in a frame at the most", Jump) + Whose);
		Check(Fired == 0, "nobody fires", Said("%.0f frames", Fired));
		Check(Struck == 0, "nobody is struck down any more", Said("%.0f", Struck));
		Check(bSame, "the groups as the rules left them", "");
		for (int Side = 0; Side < 2; ++Side)
		{
			const Looked& It = Its[Side];
			const std::string Of = Side == Mine ? "his: " : "the other side's: ";
			if (It.Frames == 0)
			{
				Check(Up == 0, Of + "a shot where anybody is left", Said("%.0f up", Up));
				continue;
			}
			if (bList)
			{
				std::printf("    %sbeside %d (%s, %.0f px at first), %d about her, %d in the picture as it stands, %d at the least; she at %.2f over the middle at last; turned %.1f a s, eye %.0f m/s, near %.0f m\n", Of.c_str(), Shots[Side].Plane,
					It.bFighter ? "a fighter" : "a bomber", It.First, It.About, It.AtLast, It.Least, It.HerUp, It.Turned, It.Jump, It.Near);
			}
			Check(It.Frames == Frames + 1, Of + "from the first frame to the last", Said("%.0f of %.0f", It.Frames, Frames + 1));
			Check(It.Lost <= 0.0 && It.Dull <= 0.0, Of + "she in the picture at every moment", Said("out of it %.1f s, nobody in it %.1f s", It.Lost, It.Dull));
			Check(It.First >= 300.0, Of + "close at first", Said("%.0f px of 1920", It.First));
			Check(It.AtLast >= (It.bFighter ? 1 : std::min(It.About, std::clamp(It.About / 2, 3, 8))), Of + "those about her before it when it has fallen back", Said("%.0f of %.0f", It.AtLast, It.About));
			Check(It.Turned <= 12.0, Of + "no fast turn", Said("%.1f degrees a second at the most", It.Turned));
			Check(It.Jump <= 140.0, Of + "no jump", Said("%.0f m a real second at the most", It.Jump));
			Check(It.Near >= 11.0, Of + "nobody through the eye", Said("%.0f m the nearest, aircraft %.0f at %.1f s", It.Near, It.Who, It.When));
			Check(It.Deck == 0 && It.Low == 0, Of + "never in the deck or the ground", Said("%.0f and %.0f frames", It.Deck, It.Low));
		}
		// His hand.
		AirLastShot& Shot = Shots[Mine];
		const bool bWas = Shot.On();
		Shot.GiveUp();
		AirLastShot::Told Now;
		Now.Real = Dt;
		Shot.Watch(Show, Now);
		Check(!Shot.On() && Shot.Tried() && Shot.Now().What == AirDesk::BombEye::Part::None, "his hand ends it for good", bWas ? "" : "there was none");
	}

	size_t Count(const std::string& Text, const std::string& Asked)
	{
		size_t N = 0;
		for (size_t At = Text.find(Asked); At != std::string::npos; At = Text.find(Asked, At + Asked.size())) ++N;
		return N;
	}

	/** The body of the function whose definition starts with Head: to the first brace at a line's start. */
	std::string Body(const std::string& Text, const std::string& Head)
	{
		const size_t From = Text.find(Head);
		return From == std::string::npos ? std::string() : Text.substr(From, Text.find("\n}", From) - From);
	}

	/** The smoke of one that burns, over a hurried stretch: laid once, all that she flew unseen, and never where she was watched. */
	void Smoke()
	{
		std::printf("the smoke behind one that burns, over a hurried stretch\n");
		using Laid = AirLastShot::Smoke;
		const double Frame = 1.0 / 48.0;
		{
			Laid S;
			double Any = 0.0;
			for (double T = 100.0; T < 160.0; T += Frame) Any += S.Moved(T, 100.0);
			Check(Any == 0.0, "nothing laid where every move was seen", Said("%.2f s", Any));
		}
		{
			Laid S;
			double T = 100.0, Leapt = 0.0, First = 0.0, More = 0.0;
			int Moves = 0;
			for (; T < 110.0; T += Frame) Leapt += S.Moved(T, 100.0);
			const double From = T - Frame;
			for (int K = 0; K < 2; ++K) Leapt += S.Moved(T += 10.0, 100.0);
			for (; First <= 0.0 && Moves < 100; ++Moves) First = S.Moved(T += Frame, 100.0);
			for (int K = 0; K < 500; ++K) More += S.Moved(T += Frame, 100.0);
			Check(Leapt == 0.0 && Moves == Laid::SettleMoves && std::fabs(First - (20.0 + (Laid::SettleMoves + 1) * Frame)) < 1e-6 && More == 0.0, "leapt over: laid once, as soon as the eye has settled, from where it was last seen", Said("from %.2f, %.2f s at move %.0f", From, First, Moves));
		}
		{
			Laid S;
			double T = 100.0, First = 0.0;
			S.Moved(T, 100.0);
			for (int K = 0; K < 9; ++K) S.Moved(T += 10.0, 100.0);
			for (int K = 0; First <= 0.0 && K < 100; ++K) First = S.Moved(T += Frame, 100.0);
			Check(First == Laid::WholeS, "no more than a trail lives", Said("%.1f s", First));
		}
		{
			Laid S;
			double T = 100.0, First = 0.0;
			S.Moved(T, 100.0);
			S.Moved(T += 10.0, 100.0);
			for (int K = 0; First <= 0.0 && K < 100; ++K) First = S.Moved(T += Frame, 107.0);
			Laid Lit;
			double New = 0.0;
			Lit.Moved(T = 100.0, 95.0);
			for (int K = 0; New <= 0.0 && K < 100; ++K) New = Lit.Moved(T += Frame, 95.0);
			Check(std::fabs(New - (5.0 + Laid::SettleMoves * Frame)) < 1e-6, "lit in the leap: from where it was lit", Said("%.2f s", New));
			S.Moved(50.0, 40.0);
			Check(S.Moved(50.0 + Frame, 40.0) == 0.0, "time gone back: nothing", "");
		}
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, Last;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleLast.cpp", Last))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyLastShot\"), TEXT(\"The survivors fly home\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoLastShot\"), false, TEXT(\"TheaterAirLastShot\") }") == 1 && Count(Ship, "TEXT(\"flyLastShot\"), EKind::LandRule") == 1
			&& Count(Last, "return FLandLive::RuleNow(TEXT(\"flyLastShot\"));") == 1, "the row flyLastShot on the card and in the ship list, read by the air battle", "");
		const std::string Flown = Body(Last, "double AAirBattle::LastFlown("), Look = Body(Last, "void AAirBattle::LastLook("), Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		Check(Count(Last, "S.bLastShot = LastShotOn();") == 1 && Count(Flown, "if (!S.bLastShot || !S.Desk.Head().bOver)\n\t{\n\t\treturn Till;\n\t}") == 1 && Count(Look, "if (!S.bLastShot || !S.Desk.Head().bOver)\n\t{\n\t\treturn;\n\t}") == 1,
			"off, or the battle not over, nothing of it runs", "");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" }) Check(Count(Body(Scene, Open), "\tLastRead();") == 1, "read once as a battle opens", Open);
		Check(Count(Tick, "S.Show.Advance(LastFlown(Real, S.BattleT));") == 1 && Count(Scene, "Show.FlyOn(") == 0 && Count(Flown, "S.Show.FlyOn(") == 1 && Count(Last, "S.BattleT = ") == 0 && Count(Last, "S.FedT = ") == 0,
			"the show alone is flown on: the battle's own time, the feed and the desk stand", "");
		const size_t Roam = Tick.find("RoamLook(Real, Clocked > 0.0);"), At = Tick.find("LastLook(Real);"), Effects = Tick.find("\tPlayEffects(");
		Check(Roam < At && At < Effects && Effects != std::string::npos, "watched after every other shot, before the effects", "");
		Check(Count(Tick, "if (S.OverRealT > 4.0)") == 1 && Count(Tick, "S.LastShot") == 0 && Count(Tick, "S.FlownT") == 0, "the result comes when it came: nothing waits for it", "");
		Check(Count(Aim, "const AirDesk::BombEye::Shot& Shot = bLast ? S.LastShot.Now() : ") == 1 && Count(Aim, "S.LastShot.GiveUp();") == 1, "laid as the bomb run's eye is, before every other", "");
		bool bEnds = true;
		for (const char* Of : { "S.BombEye.GiveUp();", "S.LookBack.GiveUp();", "S.ShipFilm.GiveUp();", "S.BailFilm.GiveUp();", "S.ClashFilm.GiveUp();", "S.CrashFilm.GiveUp();", "S.Roam.GiveUp();" }) bEnds = bEnds && Count(Look, Of) == 1;
		Check(bEnds, "whatever else was on is ended", "");
		Check(Count(Look, "if (S.bClose || S.bFlying || S.bWarming || S.LockKey >= 0 || !ShotFolder.IsEmpty() || TimeEyeKey >= 0)") == 1, "never while he rides one of them himself, nor in a picture run", "");
		const std::string Smoke = Body(Last, "void AAirBattle::SmokeWhole(");
		std::string Kit;
		Check(ReadText(Root + "/Effects/TheaterFxCore.cpp", Kit) && Count(Body(Kit, "void Battle::TrailMove("), "if (Now < Tr->Last || Now - Tr->Last > 0.5)") == 1 && AirLastShot::Smoke::SilentS == 0.5 && AirLastShot::Smoke::StepS < 0.5,
			"the kit begins a trail anew after half an air second of silence, as the smoke's reckoning has it", "");
		Check(Count(Smoke, "if (!S.bLastShot)\n\t{\n\t\treturn;\n\t}") == 1 && Count(Smoke, "Kit.TrailMove(Now - Back, Key, At - Velocity * Back, Velocity);") == 1 && Count(Scene, "SmokeWhole(") == 1
			&& Count(Scene, "SmokeWhole(*On->Kit, E.Key, Now, On->KindT, At, Velocity);\n\t\t\t\t\t\tOn->Kit->TrailMove(Now, E.Key, At, Velocity);") == 1 && Count(Last, "S.Smokes.clear();") == 1,
			"the smoke of one that burns laid whole after a hurried stretch, before her trail's own move, and only with the row on", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source")
	{
		Source(Argv[2]);
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}
	Smoke();
	bool bHigh = false;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		if (Arg == "--high") bHigh = true;
		else if (Arg == "--list") bList = true;
		else if (Arg == "--seed" && A + 1 < Argc) Seed = static_cast<unsigned>(std::atoi(Argv[++A]));
		else Battle(Arg, bHigh);
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
