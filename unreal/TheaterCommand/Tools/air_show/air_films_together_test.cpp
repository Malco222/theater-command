// The air battle's three films of a moment, on together (AIR-SCENE.md items 185, 201 and 202, release 2, 26 December 2026; the
// Battle rules card's rows "flyBailFilm", "flyClashFilm" and "flyCrashFilm", each picked by Brian on a card of its own): a crew that
// bails out, the first attack, a collision. Each has a test of its own; here all three watch a recorded battle in the scene's
// order (AAirBattle::Tick), each told as the scene tells it, and beside them each one alone:
// - never two at once, never one with the bomb run's own eye, and each once a battle at the most;
// - none is lost to another: one that is filmed alone is filmed with the other two on.
//
// Usage: air_films_together_test [--high] [--seed N] <recording.json> ...
// Exit 1 on a failure.

#include "Battle/AirBailFilm.h"
#include "Battle/AirClashFilm.h"
#include "Battle/AirCrashFilm.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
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
	using Vec = AirShow::Vec;
	using Part = AirDesk::BombEye::Part;
	int Failed = 0;
	unsigned Seed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B);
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

	/** The three, as the scene holds them; which of them are on; and what became of them. */
	struct Set
	{
		bool bCrew = true, bClash = true, bCrash = true;
		AirBailFilm Crew;
		AirClashFilm Clash;
		AirCrashFilm Crash;
		int Two = 0;        // frames with two of them on, or one with the bomb run's eye
		double Real = 0.0;  // real seconds of film
		std::string Told;   // the films in their order

		bool On() const { return Crew.On() || Clash.On() || Crash.On(); }

		/** A frame, in the scene's order (CrashLook, ClashLook, BailLook). */
		void Watch(const AirShow::Show& Show, bool bBombs, bool bBombsSoon, double Base, double Dt)
		{
			const bool bWas[3] = { Crew.On(), Clash.On(), Crash.On() };
			const auto Tell = [&](auto& Now, bool bOther, bool bSoon)
			{
				Now.Real = Dt;
				Now.QuietFor = 100.0;
				Now.bFree = !bBombs && !bOther;
				Now.bSoon = bSoon;
				Now.Sun = Vec(0.5, -0.6, 0.62).Unit();
				Now.Base = Base;
			};
			AirCrashFilm::Told ForCrash;
			Tell(ForCrash, Crew.On() || Clash.On(), bBombsSoon);
			if (bCrash) Crash.Watch(Show, ForCrash);
			AirClashFilm::Told ForClash;
			Tell(ForClash, Crew.On() || Crash.On(), bBombsSoon || (bCrew && Crew.Waits(Show)));
			if (bClash) Clash.Watch(Show, ForClash);
			AirBailFilm::Told ForCrew;
			Tell(ForCrew, Clash.On() || Crash.On(), bBombsSoon);
			if (bCrew) Crew.Watch(Show, ForCrew);
			const bool bNow[3] = { Crew.On(), Clash.On(), Crash.On() };
			const int How = (bNow[0] ? 1 : 0) + (bNow[1] ? 1 : 0) + (bNow[2] ? 1 : 0);
			Two += How > 1 || (How > 0 && bBombs) ? 1 : 0;
			Real += How > 0 ? Dt : 0.0;
			const char* Names[3] = { "a crew", "the attack", "a collision" };
			for (int K = 0; K < 3; ++K)
			{
				if (bNow[K] && !bWas[K]) Told += (Told.empty() ? "" : ", ") + std::string(Names[K]) + Said(" from air %.1f s", Show.AirNow(), 0.0);
			}
		}
	};

	void Play(const AirFeed::Recording& Rec, std::vector<Set>& Sets)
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
		while (T < End - 1e-9)
		{
			// (half an air second in each of his, as the player's own pace is)
			const double Dt = 1.0 / 30.0;
			T = std::min(End, T + 0.5 * Dt / Scale);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const bool bSoon = !Bombs.Over() && Bombs.RunFrom < 0.0 && AirBailFilm::RunSoon(Show, Desk.MySideIndex(), Rec.Board.TargetX, Rec.Board.TargetY);
			for (Set& It : Sets) It.Watch(Show, Bombs.Now().What != Part::None, bSoon, Sky.Base, Dt);
			Show.Effects.clear();
		}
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
		// (all three; and each alone)
		std::vector<Set> Sets(4);
		for (int K = 1; K < 4; ++K)
		{
			Sets[static_cast<size_t>(K)].bCrew = K == 1;
			Sets[static_cast<size_t>(K)].bClash = K == 2;
			Sets[static_cast<size_t>(K)].bCrash = K == 3;
		}
		Play(Rec, Sets);
		const Set& All = Sets[0];
		std::printf("%s%s: %s; %.0f real s of film\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bHigh ? ", at its real height" : "", All.Told.empty() ? "no film" : All.Told.c_str(), All.Real);
		for (size_t K = 1; K < 4; ++K) std::printf("  alone: %s\n", Sets[K].Told.empty() ? "no film" : Sets[K].Told.c_str());
		Check(All.Two == 0, "never two at once, nor one with the bomb run's eye", Said("%.0f frames", All.Two, 0.0));
		Check(All.Crew.All.size() <= 1 && All.Clash.All.size() <= 1 && All.Crash.All.size() <= 1, "each once a battle at the most", "");
		// (one who jumps in the middle of the attack's or the collision's film has it broken off for him no more than it is begun
		// as he is about to: AirBailFilm::Waits)
		const double Jumps = Sets[1].Crew.All.empty() ? -1.0 : Sets[1].Crew.All.front().From;
		const auto During = [Jumps](const auto& Film) { return std::any_of(Film.All.begin(), Film.All.end(), [Jumps](const auto& Take) { return Take.From <= Jumps && Jumps <= Take.Till; }); };
		Check(All.Crew.All.size() >= Sets[1].Crew.All.size() || During(All.Clash) || During(All.Crash), "a crew's film is not lost to the others, but one in the middle of theirs", "");
		Check(All.Clash.All.size() >= Sets[2].Clash.All.size(), "nor the first attack's", "");
		Check(All.Crash.All.size() >= Sets[3].Crash.All.size(), "nor a collision's", "");
	}
}

int main(int Count, char** Args)
{
	bool bHigh = false, bAny = false;
	for (int K = 1; K < Count; ++K)
	{
		if (!std::strcmp(Args[K], "--high")) bHigh = true;
		else if (!std::strcmp(Args[K], "--seed") && K + 1 < Count) Seed = static_cast<unsigned>(std::atoi(Args[++K]));
		else
		{
			Battle(Args[K], bHigh);
			bAny = true;
		}
	}
	if (!bAny)
	{
		std::printf("Usage: air_films_together_test [--high] [--seed N] <recording.json> ...\n");
		return 1;
	}
	std::printf(Failed ? "%d CHECK(S) FAILED\n" : "ALL CHECKS PASSED\n", Failed);
	return Failed ? 1 : 0;
}
