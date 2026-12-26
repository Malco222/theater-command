// The camera goes about the battle while nobody has a hand on it (Battle/AirRoam; AIR-SCENE.md item 212, release 2, 26 December
// 2026; the owner: "i want the air battles to be grand and epic feeling", "more realistic, and dramatic battles"; the Battle
// rules card's row "flyRoam").
//
// It plays recorded battles as the scene does (AAirBattle::Tick: the show with the rows that ship on, the bomb run's eye, the
// films of a moment, then this row, at the player's own pace), the hands off, and measures:
// - it gives way: never on with another shot, and every other film begins when and with whom it does with this row off;
// - the picture on every frame of its shots: never long without an aircraft in it large enough to be one, what it is with in it;
// - the eye: no fast turn, no aircraft near it, never in the ground or the deck of cloud;
// - the round: never the same twice running (but for a fall), back in his own picture between two rounds, and the longest that
//   picture stands;
// - his hand: a shot ended at once by it, twice as long until the next, and none after the third;
// - without a recording, the law of his own picture's beginning over a formation (AirView::Told::bBox): from the side with the
//   other side's fighters behind the bombers; as it was with the row off, over a fighter, or once he has turned the camera;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_roam_test [--high | --mixed] [--seed N] [--list] <recording.json> ...
//        air_roam_test
//        air_roam_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirBailFilm.h"
#include "Battle/AirClashFilm.h"
#include "Battle/AirCrashFilm.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLee.h"
#include "Battle/AirRoam.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/AirView.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;
	using Part = AirDesk::BombEye::Part;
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

	/** What one shot of it looked like: real seconds of it, and of them with no aircraft 12 pixels or larger in the picture, the
	 * longest on end; what it is with out of the picture; how large she was at the most and the least, the most aircraft in it;
	 * the fastest turn (degrees a real second); how near anybody came (metres). */
	struct Looked
	{
		AirRoam::Take Of = AirRoam::Take::None;
		int Plane = -1, Other = -1;
		double At = 0.0, Real = 0.0, Empty = 0.0, EmptyLong = 0.0, Out = 0.0, Large = 0.0, Small = 1e9, Turned = 0.0, Near = 1e9, Many = 0.0, Off = 0.0;
		double Speck = 0.0, SpeckLong = 0.0, Biggest = 0.0; // (real seconds with nobody in it as large as SpeckPx, the longest on end; how large the largest in it was on the average)
		double Home = 0.0;   // (how long his own picture had stood before it, real seconds)
		bool bFighters = true; // (as it began: no bomber in the air)
		bool bTaken = false; // (another shot, or the end, took the camera from it)
		bool bLee = false; // (as it began: in the smoke of one who burns, but for her it goes down with)
		bool bAfter = false; // (as it began: a fighter was after another, in reach of a picture from behind him)
		bool bBurns = false, bFireHid = false; // (as it began: she burns; and at an engine her body hides)
		bool bPressed = false, bHers = false; // (as it began: a bomber somewhere has a fighter within 600 m going in at her; she, or one within 300 m, is such a one)
	};

	/** Whether her body (a twentieth of her span to each side of its middle line: 1.6 m for a Lancaster) is between an eye and the engine that burns on her. */
	bool Hidden(const AirShow::PlaneOut& Her, const Vec& Eye)
	{
		const double Up = Her.Pitch * Pi / 180.0, East = Her.Heading * Pi / 180.0, Low = Her.Bank * Pi / 180.0;
		const Vec Nose(std::sin(East) * std::cos(Up), std::cos(East) * std::cos(Up), std::sin(Up)), Flat(std::cos(East), -std::sin(East), 0.0), Over = Flat.Cross(Nose);
		const Vec Right = Flat * std::cos(Low) - Over * std::sin(Low), Top = Over * std::cos(Low) + Flat * std::sin(Low), Off = Eye - Her.At;
		const double Y = Off.Dot(Right), T = Her.Burns.Y / (Her.Burns.Y - Y);
		return Her.Burns.Y * Y < 0.0 && std::fabs(Her.Burns.Z + (Off.Dot(Top) - Her.Burns.Z) * T) < 0.052 * Her.Span;
	}

	/** A picture that stands no longer than this between two others is a blink (real seconds). */
	constexpr double BlinkS = 1.0;

	/** What became of a battle. */
	struct Seen
	{
		std::string Films;            // the other films in their order, with when and whom
		std::vector<Looked> Shots;
		int Both = 0, Deck = 0, Low = 0; // frames: with another shot on; in the deck; in the ground
		double Free = 0.0, Home = 0.0, HomeLong = 0.0; // real seconds the strategy camera is his; with nothing of this on, and the longest on end
		std::vector<double> Hands;    // (his hand) real seconds of quiet each time it began again after he had taken it
		int Takes = 0;                // (his hand) how often he has taken it
		double Longest = 0.0;         // milliseconds its longest look took
		int After = 0;                // (his hand) frames it was on after a hand had moved
		int Kept[3] = {};             // the other films: a crew's, the attack's, a collision's
		int Blinks = 0;               // pictures cut from within BlinkS of the cut before them, whoever had it
		double Shortest = 1e9;        // the shortest his own picture stood before a shot of this, the attack's or a collision's film
		std::string Blinked;
	};

	void Play(const AirFeed::Recording& Rec, Seen& Out, bool bRoams, bool bHand)
	{
		AirShow::Show Show(Seed ? Seed : Rec.Seed ? Rec.Seed : 238u);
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
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, Place);
		Show.CloudTop = Sky.DeckTop;
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		AirDesk::BombEye Bombs;
		AirBailFilm Crew;
		AirClashFilm Clash;
		AirCrashFilm Crash;
		AirRoam Roam;
		size_t Next = 0;
		auto TakeNext = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale);
		double T = Rec.Views.front().Head.T;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		const Vec Sun = Vec(0.5, -0.6, 0.62).Unit();
		double Quiet = 100.0, HomeOn = 0.0, EmptyOn = 0.0, SpeckOn = 0.0, OnFor = 0.0;
		Vec Was;
		bool bWasOn = false;
		AirRoam::Stands Stood; // (as AAirBattle::PictureStands has it: with the row off it is never stepped, and holds nothing back)
		int Before = 0;
		double Kept = 0.0;
		while (T < End - 1e-9)
		{
			// (half an air second in each of his, as the player's own pace is; the way out and home flown as fast as it is)
			const double Dt = 1.0 / 30.0;
			const AirFeed::Top& Head = Desk.Head();
			const bool bFast = Head.Contact < 0.0 || Head.bWinding || Head.bOver;
			T = std::min(End, T + (bFast ? 5.0 : 0.5) * Dt / Scale);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const bool bBombs = Bombs.Now().What != Part::None;
			const bool bSoon = !Bombs.Over() && Bombs.RunFrom < 0.0 && AirBailFilm::RunSoon(Show, Desk.MySideIndex(), Rec.Board.TargetX, Rec.Board.TargetY);
			const bool bWere[3] = { Crew.On(), Clash.On(), Crash.On() };
			const auto Whose = [&] { return Crew.On() ? 3 : Clash.On() ? 4 : Crash.On() ? 5 : bBombs ? 6 : Roam.On() ? 7 : bFast ? 8 : 0; };
			bool bNear = false;
			if (bRoams)
			{
				const int Who = Whose();
				const bool bCutIn = Who == 3 ? Crew.Now().bCut : Who == 4 ? Clash.Now().bCut : Who == 5 ? Crash.Now().bCut : Who == 6 ? Bombs.Now().bCut : Who == 7 && Roam.Now().bCut;
				Stood.Step(Who, bCutIn, Dt);
				bNear = (!Bombs.Over() && Bombs.RunFrom < 0.0 && AirBailFilm::RunSoon(Show, Desk.MySideIndex(), Rec.Board.TargetX, Rec.Board.TargetY, AirRoam::NearM)) || Crew.Waits(Show, AirRoam::NearS * 0.5);
			}
			const bool bYoung = Stood.For < AirRoam::StandS;
			const auto Tell = [&](auto& Now, bool bOther, bool bWaits)
			{
				Now.Real = Dt;
				Now.QuietFor = 100.0;
				Now.bFree = !bBombs && !bOther && !bFast;
				Now.bSoon = bWaits;
				Now.Sun = Sun;
				Now.Base = Sky.Base;
			};
			AirCrashFilm::Told ForCrash;
			Tell(ForCrash, Crew.On() || Clash.On(), bSoon);
			Crash.Watch(Show, ForCrash);
			AirClashFilm::Told ForClash;
			Tell(ForClash, Crew.On() || Crash.On(), bSoon || Crew.Waits(Show) || bYoung);
			ForClash.bNear = bNear;
			Clash.Watch(Show, ForClash);
			AirBailFilm::Told ForCrew;
			Tell(ForCrew, Clash.On() || Crash.On(), bSoon);
			Crew.Watch(Show, ForCrew);
			if (Crew.On() && !bWere[0]) Out.Films += Said("crew %.2f of %.0f; ", Show.AirNow(), Crew.All.back().Plane);
			if (Clash.On() && !bWere[1]) Out.Films += Said("attack %.2f by %.0f on %.0f; ", Show.AirNow(), Clash.All.back().First, Clash.All.back().Bomber);
			if (Crash.On() && !bWere[2]) Out.Films += Said("collision %.2f of %.0f; ", Show.AirNow(), Crash.All.back().Bomber);
			Out.Kept[0] += Crew.On() && !bWere[0] ? 1 : 0;
			Out.Kept[1] += Clash.On() && !bWere[1] ? 1 : 0;
			Out.Kept[2] += Crash.On() && !bWere[2] ? 1 : 0;
			const bool bOthers = bBombs || Crew.On() || Clash.On() || Crash.On();
			if (!bRoams)
			{
				Show.Effects.clear();
				continue;
			}
			// (his hand, a second and a half into each shot)
			const bool bMoved = bHand && Roam.On() && OnFor > 1.5;
			Out.Takes += bMoved ? 1 : 0;
			Quiet = bMoved ? 0.0 : Quiet + Dt;
			AirRoam::Told Now;
			Tell(Now, Crew.On() || Clash.On() || Crash.On(), (!Bombs.Over() && Bombs.RunFrom < 0.0 && AirBailFilm::RunSoon(Show, Desk.MySideIndex(), Rec.Board.TargetX, Rec.Board.TargetY, AirRoam::BombsM)) || Crew.Waits(Show) || Crash.Waits(Show));
			Now.QuietFor = Quiet;
			Now.Heading = 200.0;
			Now.bNear = bNear || Crash.Waits(Show);
			Now.Stood = Stood.For;
			if (bMoved) Roam.GiveUp();
			else if (!Roam.Over())
			{
				const auto Began = std::chrono::steady_clock::now();
				Roam.Watch(Show, Now);
				Out.Longest = std::max(Out.Longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
			}
			const bool bOn = Roam.On(), bCut = bOn && Roam.Now().bCut;
			// (whose picture this frame is, and how long the one before it stood)
			const int Who = Whose();
			if (Who != Before)
			{
				// (but a collision: it is known some three air seconds before, and does not wait)
				if (Kept < BlinkS && Before != 8 && Who != 8 && Who != 5 && !bHand)
				{
					++Out.Blinks;
					Out.Blinked += Said(" %.0f after %.0f for %.2f s at air %.1f;", Who, Before, Kept, Show.AirNow());
				}
				if (Before == 0 && (Who == 4 || Who == 7)) Out.Shortest = std::min(Out.Shortest, Kept);
				Kept = 0.0;
				Before = Who;
			}
			Kept += Dt;
			Out.After += bMoved && bOn ? 1 : 0;
			Out.Both += bOn && bOthers ? 1 : 0;
			const double HomeWas = HomeOn;
			if (Now.bFree)
			{
				Out.Free += Dt;
				HomeOn = bOn ? 0.0 : HomeOn + Dt;
				Out.Home += bOn ? 0.0 : Dt;
				Out.HomeLong = std::max(Out.HomeLong, HomeOn);
			}
			else HomeOn = 0.0;
			if (!bOn && bWasOn && !Out.Shots.empty()) Out.Shots.back().bTaken = !Now.bFree || bMoved;
			if (bCut)
			{
				if (static_cast<int>(Out.Hands.size()) < Out.Takes) Out.Hands.push_back(Quiet);
				Looked New;
				New.Of = Roam.Of();
				New.Plane = Roam.All.back().Plane;
				New.Other = Roam.All.back().Other;
				New.At = Show.AirNow();
				New.Home = HomeWas;
				std::vector<Vec> Pressed;
				Vec Her;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (P.Key == New.Plane)
					{
						Her = P.At;
						New.bBurns = P.bBurning && !P.bFalling && !P.bFighter;
						New.bFireHid = New.bBurns && Hidden(P, Roam.Now().Eye);
					}
					New.bFighters = New.bFighters && (P.bFighter || P.bFalling || !P.bShown || P.bOnGround);
					if (!P.bShown || !P.bFighter || P.bFalling || P.Target < 0 || P.Task != "attacking") continue;
					for (const AirShow::PlaneOut& Q : Show.Planes())
					{
						if (Q.Key == P.Target && Q.bShown && !Q.bFighter && !Q.bFalling && Q.Side != P.Side && (Q.At - P.At).Length() < 600.0) Pressed.push_back(Q.At);
					}
				}
				New.bPressed = !Pressed.empty();
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown || !P.bFighter || P.bFalling || P.Target < 0 || P.Speed < 50.0 || (P.Task != "attacking" && P.Task != "covering")) continue;
					for (const AirShow::PlaneOut& Q : Show.Planes())
					{
						const Vec To = Q.At - P.At;
						const double Up = P.Pitch * Pi / 180.0, East = P.Heading * Pi / 180.0;
						New.bAfter = New.bAfter || (Q.Key == P.Target && Q.bShown && Q.bFighter && !Q.bFalling && To.Length() > 100.0 && To.Length() < 400.0
							&& To.Unit().Dot(Vec(std::sin(East) * std::cos(Up), std::cos(East) * std::cos(Up), std::sin(Up))) > 0.97);
					}
				}
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					const double Up = P.Pitch * Pi / 180.0, East = P.Heading * Pi / 180.0;
					New.bLee = New.bLee || (P.bShown && P.bBurning && !(P.Key == New.Plane && P.bFalling)
						&& AirLee::Blown(P.At, Vec(std::sin(East) * std::cos(Up), std::cos(East) * std::cos(Up), std::sin(Up)) * P.Speed, Roam.Now().Eye, Vec(), 0.0));
				}
				for (const Vec& At : Pressed) New.bHers = New.bHers || (At - Her).Length() < 300.0;
				Out.Shots.push_back(New);
				EmptyOn = SpeckOn = OnFor = 0.0;
			}
			if (bOn)
			{
				Looked& It = Out.Shots.back();
				const AirDesk::BombEye::Shot& Shot = Roam.Now();
				const Vec F = (Shot.Look - Shot.Eye).Unit(), R = F.Cross(Vec(0.0, 0.0, 1.0)).Unit(), U = R.Cross(F);
				const double Half = std::tan(0.5 * Shot.Lens * Pi / 180.0);
				int Many = 0;
				double Largest = 0.0;
				bool bHer = false, bFlies = false, bThere = false; // (struck down or gone she need not be in it)
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown || P.bOnGround) continue;
					const Vec D = P.At - Shot.Eye;
					It.Near = std::min(It.Near, D.Length());
					const double Z = D.Dot(F);
					const double Edge = Z > 5.0 ? std::max(std::fabs(D.Dot(R)) / (Z * Half), std::fabs(D.Dot(U)) / (Z * Half * 9.0 / 16.0)) : 9.0;
					const double Pixels = Z > 5.0 ? P.Span * 1920.0 / (2.0 * Half * Z) : 0.0;
					// (of two seen from the side, either: as they part, or where one of them is hit, one flies out of it)
					bHer = bHer || (It.Of == AirRoam::Take::Pair && P.Key == It.Other && Edge < 1.0);
					if (P.Key == It.Plane)
					{
						bHer = bHer || Edge < 1.0;
						bFlies = !P.bFalling;
						bThere = true;
						It.Off = std::max(It.Off, std::min(Edge, 9.0));
						It.Large = std::max(It.Large, Pixels);
						It.Small = std::min(It.Small, Pixels);
					}
					if (Edge < 1.0 && Pixels >= 12.0)
					{
						++Many;
						Largest = std::max(Largest, Pixels);
					}
				}
				It.Real += Dt;
				OnFor += Dt;
				// (one that blew apart in the middle of the picture: her fireball is in it for the second that is left of the shot)
				const bool bBurst = It.Of == AirRoam::Take::Down && !bThere && It.Large >= 80.0 && It.Off < 0.6;
				EmptyOn = Many == 0 && !bBurst ? EmptyOn + Dt : 0.0;
				const bool bSpeck = Largest < AirRoam::SpeckPx && !bBurst;
				SpeckOn = bSpeck ? SpeckOn + Dt : 0.0;
				It.Speck += bSpeck ? Dt : 0.0;
				It.SpeckLong = std::max(It.SpeckLong, SpeckOn);
				It.Biggest += Largest * Dt;
				It.Empty += Many == 0 && !bBurst ? Dt : 0.0;
				It.EmptyLong = std::max(It.EmptyLong, EmptyOn);
				It.Out += bHer || (!bFlies && It.Of != AirRoam::Take::Down) ? 0.0 : Dt;
				It.Many = std::max(It.Many, static_cast<double>(Many));
				if (!bCut) It.Turned = std::max(It.Turned, std::atan2(F.Cross(Was).Length(), F.Dot(Was)) * 180.0 / Pi / Dt);
				Was = F;
				Out.Deck += Show.CloudTop > 0.0 && Shot.Eye.Z > Sky.Base && Shot.Eye.Z < Show.CloudTop ? 1 : 0;
				Out.Low += Show.Ground && Shot.Eye.Z < Show.Ground(Shot.Eye.X, Shot.Eye.Y) + 25.0 ? 1 : 0;
			}
			bWasOn = bOn;
			Show.Effects.clear();
		}
	}

	void Battle(const std::string& Path, bool bHigh, bool bMixed)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		if (bHigh || bMixed)
		{
			AirFeed::RaiseTo(Rec.Board, true, bMixed ? AirHeights::Level::Mixed : AirHeights::Level::High);
			AirFeed::RaiseViews(Rec.Board, Rec.Views);
		}
		Seen Off, On, Hand;
		Play(Rec, Off, false, false);
		Play(Rec, On, true, false);
		Play(Rec, Hand, true, true);
		int Kinds[AirRoam::Kinds] = {}, Twice = 0, Alone = 0, Short = 0, Called = 0, Came = 0, Idle = 0, Idles = 0, Smoked = 0, Fires = 0, Hid = 0;
		double Specks = 0.0, Shown = 0.0, Empty = 0.0, EmptyLong = 0.0, Lost = 0.0, Turned = 0.0, Near = 1e9;
		std::string Worst;
		for (size_t K = 0; K < On.Shots.size(); ++K)
		{
			const Looked& It = On.Shots[K];
			++Kinds[static_cast<int>(It.Of)];
			// (but where his own picture has stood long, with nothing else to go to)
			Twice += K > 0 && It.Of == On.Shots[K - 1].Of && It.Of != AirRoam::Take::Down && It.Home < (It.bFighters ? AirRoam::SpecksAnyS : 2.0 * AirRoam::HomeS) - 0.1 ? 1 : 0;
			Alone += It.bFighters ? 1 : 0;
			Short += It.Real < 1.0 && !It.bTaken ? 1 : 0;
			const bool bBox = It.Of == AirRoam::Take::Beside || It.Of == AirRoam::Take::Past || It.Of == AirRoam::Take::Wide;
			Called += bBox && It.bPressed ? 1 : 0;
			Smoked += It.bLee ? 1 : 0;
			Fires += It.bBurns && (It.Of == AirRoam::Take::Beside || It.Of == AirRoam::Take::Past) ? 1 : 0;
			Hid += It.bFireHid && (It.Of == AirRoam::Take::Beside || It.Of == AirRoam::Take::Past) ? 1 : 0;
			Came += bBox && It.bPressed && (It.bHers || (It.bBurns && !It.bFireHid)) ? 1 : 0;
			// (the last of its kind is never the next: not counted right after one)
			const AirRoam::Take Before = K > 0 ? On.Shots[K - 1].Of : AirRoam::Take::None;
			if (It.bAfter && !It.bPressed && It.Of != AirRoam::Take::Down && Before != AirRoam::Take::Chase && Before != AirRoam::Take::Pair)
			{
				++Idles;
				Idle += bBox ? 1 : 0;
			}
			Specks = std::max(Specks, It.Of == AirRoam::Take::Down ? 0.0 : It.SpeckLong);
			Shown += It.Real;
			Empty += It.Empty;
			if (It.EmptyLong > EmptyLong) Worst = Said(" at air %.1f s", It.At) + ", " + AirRoam::Name(It.Of);
			EmptyLong = std::max(EmptyLong, It.EmptyLong);
			Lost = std::max(Lost, It.Of == AirRoam::Take::Beside || It.Of == AirRoam::Take::Chase || It.Of == AirRoam::Take::Pair ? It.Out : 0.0);
			Turned = std::max(Turned, It.Turned);
			Near = std::min(Near, It.Near);
			if (bList)
			{
				std::printf("    air %7.1f  %-22s of %3d  %4.1f s, she %4.0f to %4.0f px, off %.2f, out %.1f s, empty %.1f s, specks %.1f s, the largest %3.0f px, most %2.0f in it, turned %3.0f a s, near %3.0f m%s\n", It.At, AirRoam::Name(It.Of), It.Plane, It.Real, It.Small > 1e8 ? 0.0 : It.Small,
					It.Large, It.Off, It.Out, It.Empty, It.Speck, It.Biggest / std::max(0.01, It.Real), It.Many, It.Turned, It.Near, It.bTaken ? ", taken" : "");
			}
		}
		std::printf("%s%s: %.0f real s his, %d shots (%d beside, %d past, %d wide, %d chase, %d pair, %d down), %.0f s of them, his own picture %.0f s, %.0f on end at the most; its longest look %.1f ms\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bMixed ? ", some of them high over the others" : bHigh ? ", at its real height" : "",
			On.Free, static_cast<int>(On.Shots.size()), Kinds[1], Kinds[2], Kinds[3], Kinds[4], Kinds[5], Kinds[6], Shown, On.Home, On.HomeLong, On.Longest);
		Check(On.Both == 0, "never with another shot", Said("%.0f frames", On.Both));
		// (they may begin a moment later, where the picture before them has only just been cut)
		bool bKept = true;
		for (int K = 0; K < 3; ++K) bKept = bKept && On.Kept[K] >= Off.Kept[K] && Hand.Kept[K] >= Off.Kept[K];
		Check(bKept, "no other film lost to it", On.Films == Off.Films && Hand.Films == Off.Films ? "" : "without: " + Off.Films + " with: " + On.Films + " his hand: " + Hand.Films);
		Check(On.Blinks == 0, "no picture stands for a blink between two others, but before a collision", On.Blinked);
		Check(On.Shortest >= AirRoam::StandS - 0.1, "his own picture has stood a moment before one that can wait takes it", Said("%.1f real s at the least", On.Shortest > 1e8 ? 0.0 : On.Shortest));
		Check(Twice == 0, "never the same twice running, but for a fall, or where there was nothing else for long", "");
		Check(Specks <= 2.0 * AirRoam::DullS + 0.7, "never a picture of specks", Said("nobody of 60 px for %.1f real s at the most", Specks));
		Check(EmptyLong <= 1.0, "never a second without an aircraft in the picture", Said("%.1f s at the most", EmptyLong) + Worst + Said("; %.1f of %.0f s in all", Empty, Shown));
		Check(Lost <= 0.7, "she whom it is beside, behind or abreast of in the picture", Said("out of it %.1f s at the most", Lost));
		Check(Turned <= 0.5 * AirRoam::TurnMost + 1.0, "no fast turn", Said("%.0f degrees a second at the most", Turned));
		Check(Near >= 12.0, "nobody through the eye", Said("%.0f m the nearest", Near > 1e8 ? 0.0 : Near));
		Check(On.Deck == 0 && On.Low == 0, "never in the deck or the ground", Said("%.0f and %.0f frames", On.Deck, On.Low));
		Check(Short == 0, "none gone in a second", Said("%.0f", Short));
		Check(On.HomeLong <= 32.0 || On.Free < 60.0 || Kinds[1] < 2, "his own picture never stands long with formations about", Said("%.0f s at the most", On.HomeLong));
		// (his own picture of a squadron has the whole of a fight between fighters in it, as specks: it is a glance between two others)
		Check(Alone * 2 <= static_cast<int>(On.Shots.size()) || On.Free < 60.0 || (On.HomeLong <= 20.0 && On.Home <= 0.45 * On.Free), "in a battle of fighters alone his own picture is a glance between others", Said("%.0f s at the most, %.0f of %.0f s", On.HomeLong, On.Home, On.Free));
		Check(Called < 5 || Came * 10 >= Called * 6, "with bombers under attack it goes to them, or to one who burns, not to a formation nobody is at", Said("%.0f of %.0f", Came, Called));
		Check(Smoked == 0, "never begun in the smoke of one who burns", Said("%.0f", Smoked));
		Check(Hid * 4 <= Fires, "one who burns is seen from where her fire is", Said("hidden in %.0f of %.0f", Hid, Fires));
		Check(Idles < 5 || Idle * 2 <= Idles, "with nobody at the bombers it goes to a fighter who is after another, not to them", Said("beside bombers %.0f of %.0f times", Idle, Idles));
		bool bQuiet = Hand.Takes <= AirRoam::TakenMost && Hand.Hands.size() < static_cast<size_t>(AirRoam::TakenMost) && Hand.After == 0;
		std::string Waited;
		for (size_t K = 0; K < Hand.Hands.size(); ++K)
		{
			bQuiet = bQuiet && Hand.Hands[K] >= AirRoam::QuietS * std::pow(2.0, static_cast<double>(K + 1)) - 0.1;
			Waited += Said(" %.0f s", Hand.Hands[K]);
		}
		Check(bQuiet, "his hand ends it at once, and it lets him be longer each time", Said("taken %.0f times,", Hand.Takes) + " quiet for" + (Waited.empty() ? " none" : Waited));
	}
	/** His own picture over a formation: a dozen bombers that fly north, and six of the other side's fighters that come at them. */
	/** The smoke of one who burns (AirLee): she flies north at 90 m a second, the eye with her. */
	void Lee()
	{
		std::printf("behind one who burns\n");
		const Vec At(0.0, 0.0, 6000.0), Goes(0.0, 90.0, 0.0);
		const auto Is = [&](double East, double North, const Vec& EyeGoes, double For) { return AirLee::Blown(At, Goes, At + Vec(East, North, 0.0), EyeGoes, For); };
		Check(Is(13.0, -65.0, Goes, 4.0) && Is(0.0, -200.0, Goes, 4.0), "in her smoke, close behind her and farther back", "");
		Check(!Is(45.0, -65.0, Goes, 4.0) && !Is(-60.0, -300.0, Goes, 4.0), "clear of it off to a side", "");
		Check(!Is(13.0, 65.0, Goes, 4.0) && !Is(0.0, -500.0, Goes, 4.0), "nor before her, nor where it has thinned", "");
		Check(Is(10.0, 120.0, Vec(), 4.0) && !Is(10.0, 120.0, Vec(), 1.0) && !Is(60.0, 120.0, Vec(), 4.0), "an eye that stands on her path has it once she is by", "");
		Check(!AirLee::Blown(At, Vec(), At, Goes, 4.0), "one who goes nowhere leaves none", "");
	}

	void Law()
	{
		std::printf("his own picture over a formation\n");
		for (const double From : { 70.0, 160.0, 250.0, 340.0 })
		{
			std::vector<AirShow::PlaneOut> Planes;
			for (int K = 0; K < 18; ++K)
			{
				AirShow::PlaneOut P;
				P.Key = K;
				P.bShown = true;
				P.bFighter = K >= 12;
				P.Side = P.bFighter ? 1 : 0;
				P.Span = P.bFighter ? 11.0 : 31.6;
				P.Speed = P.bFighter ? 150.0 : 85.0;
				const double At = From * Pi / 180.0;
				P.Heading = P.bFighter ? std::fmod(From + 180.0, 360.0) : 0.0;
				P.At = P.bFighter ? Vec(std::sin(At), std::cos(At), 0.0) * (500.0 + 40.0 * (K - 12)) + Vec(0.0, 25.0 * (K - 12), 6000.0) : Vec(45.0 * (K % 4) - 67.5, -50.0 * (K / 4) + 50.0, 6000.0 + 12.0 * (K % 3));
				Planes.push_back(P);
			}
			AirView::Told Now;
			Now.Real = 1.0 / 30.0;
			Now.Away = 420.0;
			Now.Look = Vec(0.0, 0.0, 6010.0);
			Now.bCut = true;
			Now.bBox = true;
			AirView With, Without;
			const AirView::Turn Turned = With.Step(Planes, Now);
			AirView::Told Plain = Now;
			Plain.bBox = false;
			const AirView::Turn Before = Without.Step(Planes, Plain);
			// (how many of the fighters are in the picture from there)
			const auto Seen = [&](const AirView::Turn& T)
			{
				const double H = T.Yaw * Pi / 180.0, P = (-12.0 + T.Pitch) * Pi / 180.0, Half = std::tan(27.5 * Pi / 180.0);
				const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), Right(std::cos(H), -std::sin(H), 0.0), Up = Right.Cross(F), Eye = Now.Look - F * Now.Away;
				int Many = 0;
				for (const AirShow::PlaneOut& Q : Planes)
				{
					const Vec D = Q.At - Eye;
					const double Z = D.Dot(F);
					Many += Q.bFighter && Z > 30.0 && std::fabs(D.Dot(Right)) < Z * Half && std::fabs(D.Dot(Up)) < Z * Half * 9.0 / 16.0 ? 1 : 0;
				}
				return Many;
			};
			Check(Seen(Turned) >= 5, "begun with the fighters in the picture", Said("they from %.0f degrees: turned %.0f, %.0f of 6", From, Turned.Yaw, Seen(Turned)));
			Check(Before.Yaw == 0.0 && Before.Pitch == 0.0, "the row off, his own way as it was", "");
			// (it stays while it holds them; his hand: his own from there on, after a cut too)
			Now.bCut = false;
			bool bStays = true;
			for (int K = 0; K < 600; ++K)
			{
				const AirView::Turn& T = With.Step(Planes, Now);
				bStays = bStays && std::fabs(T.Yaw - Turned.Yaw) < 1e-6 && std::fabs(T.Pitch - Turned.Pitch) < 1e-6;
			}
			Check(bStays, "it does not go round them", "");
			Now.bHand = true;
			With.Step(Planes, Now);
			Now.bHand = false;
			Now.bCut = true;
			const AirView::Turn After = With.Step(Planes, Now);
			Check(After.Yaw == 0.0 && After.Pitch == 0.0, "once he has turned the camera, his own", Said("%.1f degrees", After.Yaw));
		}
	}

	// ---- The scene's side, read from its source ----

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

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, Roam, View, Hold, Hand, City, Clash, Crash;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleRoam.cpp", Roam)
			|| !ReadText(Root + "/Battle/AirBattleView.cpp", View) || !ReadText(Root + "/Battle/AirBattleHold.cpp", Hold) || !ReadText(Root + "/Battle/AirBattleScreen.cpp", Hand)
			|| !ReadText(Root + "/Battle/AirBattleCity.cpp", City) || !ReadText(Root + "/Battle/AirBattleClashFilm.cpp", Clash) || !ReadText(Root + "/Battle/AirBattleCrashFilm.cpp", Crash))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyRoam\"), TEXT(\"The camera goes about the battle\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoRoam\"), false, TEXT(\"TheaterAirRoam\") }") == 1 && Count(Ship, "TEXT(\"flyRoam\"), EKind::LandRule") == 1
			&& Count(Roam, "return FLandLive::RuleNow(TEXT(\"flyRoam\"));") == 1, "the row flyRoam on the card and in the ship list, read by the air battle", "");
		const std::string Look = Body(Roam, "void AAirBattle::RoamLook("), Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		Check(Count(Roam, "S.bRoam = RoamOn();") == 1 && Count(Look, "if (!S.bRoam || S.Roam.Over())") == 1 && Count(Hold, "S.bHeldBox = S.bRoam && Held.Plane < 0 && Held.Group >= 0 && S.Watch < 0;") == 1 && Count(Hold, "S.bHeldBox = false;") == 1, "off, nothing of it runs", "");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" }) Check(Count(Body(Scene, Open), "\tRoamRead();") == 1, "read once as a battle opens", Open);
		const size_t Bail = Tick.find("BailLook(Real, Clocked > 0.0);"), At = Tick.find("RoamLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects(");
		Check(Bail < At && At < Effects && Effects != std::string::npos, "watched after every film of a moment, before the effects", "");
		Check(Count(Tick, "S.Roam") == 0, "the clock is his: nothing of it holds the battle back", "");
		Check(Count(Look, "S.Hand.empty() && S.Watch < 0") == 1 && Count(Look, "!S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On()") == 1 && Count(Look, "&& !S.ClashFilm.On() && !S.CrashFilm.On()") == 1 && Count(Look, "!S.Clock.bQuestion") == 1
			&& Count(Look, "S.BombEye.Now().What == AirDesk::BombEye::Part::None") == 1, "never with something in his hand, a question or another shot", "");
		Check(Count(Aim, "const bool bRoams = !bLookBack && !bShips && !bCrew && !bClash && !bCrash && S.Roam.On() && S.BombEye.Now().What == AirDesk::BombEye::Part::None;") == 1 && Count(Aim, ": bRoams ? S.Roam.Now() : S.BombEye.Now()") == 1
			&& Count(Aim, "S.Roam.GiveUp();") == 1, "laid as the bomb run's eye is, after every other", "");
		for (const char* Of : { "SAirBattleScreen::OnMouseButtonDown(", "SAirBattleScreen::OnMouseMove(", "SAirBattleScreen::OnMouseWheel(", "SAirBattleScreen::OnKeyDown(" }) Check(Count(Body(Hand, Of), "->HandMoved();") == 1, "his hand is told of", Of);
		Check(Count(Look, "AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, AirRoam::BombsM);") == 1 && Count(Look, "S.BailFilm.Waits(S.Show)") == 1 && Count(Look, "Told.bSoon = Told.bSoon || bCrashSoon;") == 1, "none begun just before the bombs, a crew's film or a collision", "");
		// (no picture for a blink)
		const std::string Stands = Body(Roam, "void AAirBattle::PictureStands(");
		const size_t First = Tick.find("PictureStands(Clocked > 0.0 ? Real : 0.0);"), CityAt = Tick.find("CityLook(Real, Clocked > 0.0);"), ShipAt = Tick.find("ShipLook(Real, Clocked > 0.0);"), CrashAt = Tick.find("CrashLook(Real, Clocked > 0.0);"),
			ClashAt = Tick.find("ClashLook(Real, Clocked > 0.0);");
		Check(First < CityAt && CityAt < ShipAt && ShipAt < CrashAt && CrashAt < ClashAt && ClashAt < Bail && Bail < At, "how long the picture has stood is known before any film is watched, and the attack's hands over to the crew's in one frame", "");
		Check(Stands.find("if (!S.bRoam)") < Stands.find("S.Stood.Step(") && Count(Roam, "S.Stood = AirRoam::Stands();") == 1 && Count(Scene + Roam + Hold + City + Clash + Crash, "S.Stood.Step(") == 1, "with the row off never stepped: nothing waits", "");
		Check(Count(Hold, "S.bHeldCut = true;") == 1 && Count(Stands, "Shot ? Shot->bCut : S.bHeldCut") == 1, "his own picture's cut to another formation counts", "");
		Check(Count(Clash, "Told.bSoon = Told.bSoon || S.Stood.For < AirRoam::StandS;") == 1 && Count(Crash, "S.Stood") == 0 && Count(Look, "Told.Stood = S.Stood.For;") == 1, "those that can wait do; a collision does not", "");
		Check(Count(Clash, "Told.bNear = S.bShotNear;") == 1 && Count(Look, "Told.bNear = S.bShotNear || bCrashSoon;") == 1 && Count(Look, "Told.bDarkens = S.bTimeCut && S.Cut.Cover() > 0.0;") == 1, "one whose time is up stays for the next, and to the black", "");
		Check(Count(City, "if (!bWasOn && S.Stood.For < AirRoam::StandS)") == 1 && Count(City, "S.bLookWaits = Try.On();") == 1 && Count(Tick, "S.Clock.bStrike = S.Clock.bStrike || S.bLookWaits;") == 1, "the look back waits, and holds the clock as it does", "");
		Check(Count(Hold, "Told.bPart = S.bRoam;") == 1, "of a formation in two parts the larger is held, with the row on alone", "");
		Check(Count(View, "Told.bBox = S.bHeldBox;") == 1 && Count(View, "Told.Side = S.Desk.MySideIndex();") == 1, "a formation is begun on from the side with the fight", "");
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
	if (Argc == 1) Lee(), Law();
	bool bHigh = false, bMixed = false;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		if (Arg == "--high") bHigh = true;
		else if (Arg == "--mixed") bMixed = true;
		else if (Arg == "--list") bList = true;
		else if (Arg == "--seed" && A + 1 < Argc) Seed = static_cast<unsigned>(std::atoi(Argv[++A]));
		else Battle(Arg, bHigh, bMixed);
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
