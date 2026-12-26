// A collision, filmed (Battle/AirCrashFilm; AIR-SCENE.md item 202, release 2, 25 December 2026; Brian, that day: "if a plane is
// spiring out of of formation and going down it can hit and take down another plane", "use the physics to make it realistic",
// and "make it realistic and cinimatic feeling"; the Battle rules card's row "flyCrashFilm").
//
// It plays recorded battles with collisions in them (data/collide) as the scene does (AAirBattle::Tick: the show with the rows
// that ship on, the bomb run's eye, then this row, at the player's own pace) and measures:
// - the films: one a battle at the most, begun before the two meet and ended a while after, neither short nor long;
// - the picture on every frame: she who is struck large in it, and what is left of her until it ends; he who comes down at her
//   in it as they meet; no cloud between, clear of the ground;
// - the eye: one take without a cut; no jolt, no fast turn; no aircraft near it;
// - his hand: none begun while it was on the camera a moment ago; one ended at once by it, and no more that battle; none
//   with the bomb run's own eye;
// - that watching changes nothing: the same battle, with the same strikes, seen and unseen;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_crash_film_test [--high] [--seed N] [--least N] [--list] <recording.json> ...   (--least: films in so many at the least)
//        air_crash_film_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirCrashFilm.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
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
	bool bList = false;
	unsigned Seed = 0;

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

	/** Where a point falls in a shot's picture, 16 by 9: -1 to 1 across and up inside it; false behind the eye. OutWide:
	 * how much of the picture's width a thing Size metres long takes there. */
	bool InPicture(const AirDesk::BombEye::Shot& Shot, const Vec& P, double Size, double& OutX, double& OutY, double& OutWide)
	{
		const Vec F = (Shot.Look - Shot.Eye).Unit(), R = F.Cross(Vec(0.0, 0.0, 1.0)).Unit(), U = R.Cross(F), D = P - Shot.Eye;
		const double Z = D.Dot(F), Half = std::tan(Shot.Lens * 0.5 * Pi / 180.0);
		if (Z <= 0.1) return false;
		OutX = D.Dot(R) / (Z * Half);
		OutY = D.Dot(U) / (Z * Half * 9.0 / 16.0);
		OutWide = 0.5 * Size / (Z * Half);
		return true;
	}

	bool Inside(double X, double Y, double Most)
	{
		return std::fabs(X) < Most && std::fabs(Y) < Most;
	}

	/** A film as it was seen. */
	struct Seen
	{
		int Frames = 0, Cuts = 0;
		int HerOut = 0, LeftOut = 0, LeftSeen = 0, Clouded = 0; // frames that failed (or, Seen, were looked at)
		double Real = 0.0, Before = 0.0;                           // real seconds, all of it and before they met
		double HerSmall = 1e9, HerBig = 0.0;                       // of the picture's width: she, before
		double Nearest = 1e9, Low = 1e9;                           // spans: another aircraft than these two; metres: the ground
		double His = 1e9;                                          // metres: he who comes down
		double Turn = 0.0, Jolt = 0.0, Pace = 0.0;                 // degrees a real second; metres a real second, squared; air seconds a real one
		std::vector<bool> HimWas;                                  // on each frame before they met: he in the picture
		std::string Close;                                         // who came nearest, and when
	};

	struct Played
	{
		std::vector<Seen> Films;
		std::vector<AirCrashFilm::Taken> All;
		std::vector<std::pair<int, int>> Met;
		int Together = 0;
		bool bBusy = false, bTouchedOver = false, bTouchedAgain = false;
		double Touched = 0.0;
	};

	Played Play(const AirFeed::Recording& Rec, bool bWatched)
	{
		Played Out;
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
		const auto SeenPast = [&Sky](const Vec& A, const Vec& B) {
			const double Mid = 0.5 * (Sky.Base + Sky.Top);
			if (Sky.DeckTop <= 0.0 || (A.Z - Mid) * (B.Z - Mid) >= 0.0) return true;
			const Vec Cross = A + (B - A) * ((A.Z - Mid) / (A.Z - B.Z));
			return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
		};
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		AirDesk::BombEye Bombs;
		// (the row itself; the same with his hand never long off the camera; the same with his hand on it a second in)
		AirCrashFilm Film, Busy, Touched;
		size_t Next = 0;
		auto TakeNext = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale);
		double T = Rec.Views.front().Head.T, AirWas = 0.0;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		Vec EyeWas, GoWas, WayWas;
		int Smooth = 0;
		double Told = 0.0;
		while (T < End - 1e-9)
		{
			// (half an air second in each of his, as the player's own pace is)
			const double Dt = 1.0 / 30.0;
			T = std::min(End, T + 0.5 * Dt / Scale);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const double Air = Show.AirNow();
			AirCrashFilm::Told Now;
			Now.Real = Dt;
			Now.QuietFor = 100.0;
			Now.bFree = Bombs.Now().What == Part::None;
			Now.Sun = Vec(0.5, -0.6, 0.62).Unit();
			Now.Base = Sky.Base;
			const bool bWas = Film.On();
			if (!bWatched)
			{
				Show.Effects.clear();
				continue;
			}
			Film.Watch(Show, Now);
			AirCrashFilm::Told Hand = Now;
			Hand.QuietFor = AirCrashFilm::QuietS - 1.0;
			Busy.Watch(Show, Hand);
			Out.bBusy = Out.bBusy || Busy.On();
			Touched.Watch(Show, Now);
			Out.bTouchedAgain = Out.bTouchedAgain || (Out.bTouchedOver && Touched.On());
			if (Touched.On())
			{
				Out.Touched += Dt;
				if (Out.Touched >= 1.0)
				{
					Touched.GiveUp();
					Out.bTouchedOver = true;
				}
			}
			Out.Together += Film.On() && Bombs.Now().What != Part::None ? 1 : 0;
			const AirDesk::BombEye::Shot& Shot = Film.Now();
			if (Film.On())
			{
				if (!bWas) Out.Films.emplace_back();
				if (Shot.bCut) Smooth = 0;
				Seen& It = Out.Films.back();
				const AirCrashFilm::Taken& Whom = Film.All.back();
				++It.Frames;
				It.Real += Dt;
				It.Before += Whom.MetAt < 0.0 ? Dt : 0.0;
				It.Cuts += Shot.bCut ? 1 : 0;
				It.Pace = std::max(It.Pace, (Air - AirWas) / Dt);
				double X = 0.0, Y = 0.0, Wide = 0.0;
				const AirShow::PlaneOut* Her = nullptr;
				const AirShow::PlaneOut* Him = nullptr;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown) continue;
					Her = P.Key == Whom.Bomber ? &P : Her;
					Him = P.Key == Whom.Faller ? &P : Him;
					const double Off = (P.At - Shot.Eye).Length() / std::max(1.0, P.Span);
					if (P.Key != Whom.Bomber && P.Key != Whom.Faller && Off < It.Nearest)
					{
						It.Nearest = Off;
						It.Close = Said("%.0f", P.Key) + (P.bFighter ? ", a fighter" : ", a bomber") + (P.bFalling ? " going down" : "") + Said(", at air %.1f s", Air);
					}
				}
				It.Low = std::min(It.Low, Shot.Eye.Z - (Show.Ground ? std::max(0.0, Show.Ground(Shot.Eye.X, Shot.Eye.Y)) : 0.0));
				std::string Line;
				Vec Left;
				bool bLeft = false;
				if (Her)
				{
					Left = Her->At;
					bLeft = true;
				}
				else for (const AirShow::Thing& Bit : Show.Things())
				{
					if (!bLeft && Bit.Kind == AirShow::ThingKind::Piece && Bit.Key / 8 == Whom.Bomber && (Bit.Part & AirShow::PartBody))
					{
						Left = Bit.At;
						bLeft = true;
					}
				}
				if (Whom.MetAt < 0.0)
				{
					const bool bIn = bLeft && InPicture(Shot, Left, Her ? Her->Span : 30.0, X, Y, Wide) && Inside(X, Y, 0.8);
					It.HerOut += bIn ? 0 : 1;
					It.HerSmall = std::min(It.HerSmall, Wide);
					It.HerBig = std::max(It.HerBig, Wide);
					It.Clouded += SeenPast(Shot.Eye, Left) ? 0 : 1;
				}
				else if (bLeft)
				{
					++It.LeftSeen;
					It.LeftOut += InPicture(Shot, Left, 30.0, X, Y, Wide) && Inside(X, Y, 0.95) ? 0 : 1;
				}
				if (bLeft) Line += Said("she %.2f %.2f wide %.2f; ", X, Y, Wide);
				if (Him)
				{
					It.His = std::min(It.His, (Him->At - Shot.Eye).Length());
					const bool bIn = InPicture(Shot, Him->At, Him->Span, X, Y, Wide) && Inside(X, Y, 1.0);
					Line += Said("he %.2f %.2f wide %.2f, %.0f m", X, Y, Wide, (Him->At - Shot.Eye).Length());
					if (Whom.MetAt < 0.0) It.HimWas.push_back(bIn);
				}
				const Vec Way = (Shot.Look - Shot.Eye).Unit(), Go = (Shot.Eye - EyeWas) * (1.0 / Dt);
				double Turned = 0.0, Jolted = 0.0;
				if (Smooth >= 1) Turned = std::acos(std::clamp(Way.Dot(WayWas), -1.0, 1.0)) * 180.0 / Pi / Dt;
				if (Smooth >= 2) Jolted = (Go - GoWas).Length() / Dt;
				It.Turn = std::max(It.Turn, Turned);
				It.Jolt = std::max(It.Jolt, Jolted);
				++Smooth;
				EyeWas = Shot.Eye;
				GoWas = Go;
				WayWas = Way;
				if (bList && Air >= Told)
				{
					std::printf("    air %.2f %s: %s; turn %.0f, jolt %.0f\n", Air, Whom.MetAt < 0.0 ? "before" : "after", Line.c_str(), Turned, Jolted);
					Told = Air + 0.25;
				}
			}
			AirWas = Air;
			Show.Effects.clear();
		}
		Out.Met = Show.Checked().MetBy;
		Out.All = Film.All;
		return Out;
	}

	void Battle(const std::string& Path, bool bHigh, int& Taken)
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
		const Played It = Play(Rec, true);
		std::printf("%s%s: %d filmed, %d met\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bHigh ? ", at its real height" : "", static_cast<int>(It.Films.size()), static_cast<int>(It.Met.size()));
		Check(!It.bBusy, "none while his hand was on the camera a moment ago", "");
		Check(It.Together == 0, "never with the bomb run's own eye", "");
		Check(static_cast<int>(It.Films.size()) <= AirCrashFilm::FilmsMost, "one a battle at the most", "");
		Check(Play(Rec, false).Met == It.Met, "the same strikes with nobody watching", "");
		for (size_t K = 0; K < It.Films.size(); ++K)
		{
			const Seen& S = It.Films[K];
			const AirCrashFilm::Taken& Told = It.All[K];
			Taken += Told.MetAt >= 0.0 ? 1 : 0;
			int Late = 0;
			for (size_t F = S.HimWas.size() > 45 ? S.HimWas.size() - 45 : 0; F < S.HimWas.size(); ++F) Late += S.HimWas[F] ? 0 : 1;
			std::printf("  from air %.1f s: %d comes down on %d, %.1f real s before they meet, %.1f in all; she %.0f to %.0f thousandths of the picture's width, he no nearer than %.0f m, another %.2f spans, the ground %.0f m; %.0f degrees a second, %.0f m a second squared\n",
				Told.From, Told.Faller, Told.Bomber, S.Before, S.Real, 1000.0 * S.HerSmall, 1000.0 * S.HerBig, S.His, S.Nearest, S.Low, S.Turn, S.Jolt);
			Check(Told.MetAt >= 0.0 && std::any_of(It.Met.begin(), It.Met.end(), [&](const auto& M) { return M.first == Told.Faller && M.second == Told.Bomber; }), "these two do meet", "");
			Check(S.Before > 2.0 && S.Before < 9.0 && S.Real - S.Before > 2.5 && S.Real < 16.0, "begun before it, and held after it", Said("%.1f and %.1f s", S.Before, S.Real - S.Before));
			Check(S.HerOut == 0 && S.HerSmall > 0.25 && S.HerBig < 0.6, "she large in the picture until they meet", Said("%.0f frames not", S.HerOut));
			Check(Late == 0, "he in it for the last second and a half of his way down to her", Said("%.0f frames not", Late));
			Check(S.LeftOut == 0 && S.LeftSeen > 0, "and what is left of her in it after", Said("%.0f of %.0f frames not", S.LeftOut, S.LeftSeen));
			Check(S.Clouded == 0, "no cloud between", Said("%.0f frames", S.Clouded));
			Check(S.Nearest > 0.8 && S.Low > 25.0 && S.His > 30.0, "nothing in the eye's way", S.Close);
			Check(S.Cuts == 1, "one take", Said("%.0f", S.Cuts));
			Check(S.Turn < 32.0 && S.Jolt < 40.0, "the eye steady, and no fast turn", Said("%.0f degrees a second, %.0f m a second squared", S.Turn, S.Jolt));
			Check(S.Pace < 0.52, "at the player's own pace, half a second of the air battle in each of his", Said("%.2f", S.Pace));
			Check(It.bTouchedOver && !It.bTouchedAgain && It.Touched < 1.1, "his hand on the camera ends it at once, and for the battle", Said("%.2f real s", It.Touched));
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
		std::string Rules, Ship, Scene, Film, Crew, City, Ships, First;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleCrashFilm.cpp", Film)
			|| !ReadText(Root + "/Battle/AirBattleBailFilm.cpp", Crew) || !ReadText(Root + "/Battle/AirBattleCity.cpp", City) || !ReadText(Root + "/Battle/AirBattleShipFilm.cpp", Ships) || !ReadText(Root + "/Battle/AirBattleClashFilm.cpp", First))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyCrashFilm\"), TEXT(\"A collision, filmed\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoCrashFilm\"), false, TEXT(\"TheaterAirCrashFilm\") }") == 1
			&& Count(Ship, "TEXT(\"flyCrashFilm\"), EKind::LandRule") == 1 && Count(Film, "return FLandLive::RuleNow(TEXT(\"flyCrashFilm\"));") == 1, "the row flyCrashFilm on the card and in the ship list, read by the air battle", "");
		Check(Count(Film, "S.bCrashFilm = CrashFilmOn();") == 1 && Count(Body(Film, "void AAirBattle::CrashLook("), "if (!S.bCrashFilm || S.CrashFilm.Over())") == 1, "off, nothing of it runs", "");
		const std::string Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" }) Check(Count(Body(Scene, Open), "\tCrashFilmRead();") == 1, "read once as a battle opens", Open);
		const size_t Others = Tick.find("ShipLook(Real, Clocked > 0.0);"), Look = Tick.find("CrashLook(Real, Clocked > 0.0);"), Clash = Tick.find("ClashLook(Real, Clocked > 0.0);"), Bail = Tick.find("BailLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects();");
		Check(Others < Look && Look < Clash && Clash < Bail && Bail < Effects && Effects != std::string::npos && Count(Tick, "S.Clock.bStrike = S.Clock.bStrike || S.CrashFilm.On();") == 1,
			"watched after the bomb run's, the city's and the ships' shots and before the first attack and a crew that bails out, the clock at the player's pace while it is on", "");
		Check(Count(Aim, "S.CrashFilm.GiveUp();") == 1 && Count(Aim, ": bCrash ? S.CrashFilm.Now() : ") == 1 && Count(Aim, "&& !bClash && !bCrash && !bRoams)") == 1 && Count(Scene, "S.CrashFilm.Now().Plane == P.Key)") == 1, "laid as the bomb run's eye is, the one about to be struck in her near shape, and given up at a hand on the camera", "");
		Check(Count(Film, "!S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On() && !S.ClashFilm.On()") == 1 && Count(City, "&& !S.CrashFilm.On()") == 1 && Count(Ships, "&& !S.CrashFilm.On()") == 1 && Count(Crew, "&& !S.CrashFilm.On()") == 1 && Count(First, "&& !S.CrashFilm.On()") == 1
			&& Count(Film, "Told.bSoon = S.bBombEye") == 1, "never two shots at once, nor one just before the bomb run", "");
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
	int Least = 0, Taken = 0;
	bool bHigh = false;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		if (Arg == "--high") bHigh = true;
		else if (Arg == "--list") bList = true;
		else if (Arg == "--seed" && A + 1 < Argc) Seed = static_cast<unsigned>(std::atoi(Argv[++A]));
		else if (Arg == "--least" && A + 1 < Argc) Least = std::atoi(Argv[++A]);
		else Battle(Arg, bHigh, Taken);
	}
	Check(Taken >= Least, "a film in enough of them", Said("%.0f, asked %.0f", Taken, Least));
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
