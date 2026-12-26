// Straight into the fight (the Battle rules card's "Straight into the fight", row flyStraightIn; AirDesk::TimeCut's
// SetStraight, AAirBattle::FilmCuts, FilmStep and StraightOn). Brian, 25 December 2026 03:47Z: "i dont like the minute
// later count down before the battle", "it is just a waste of time". Plain C++, the code the game runs:
//   T1 the blink's own law on a made clock: dark over its quarter second at the player's pace, no words, one step a frame
//      from itself and the rest the scene's, dark until the picture runs again, then lifted; with the row off, the cut of
//      flyTimeCut as it was.
//   T2 every recording given, through the game's clock at x1 with the slower pace on, the opening film first, with the
//      row off and on: how long each black stands (this machine's own time for the reckoning), nothing in view past the
//      player's pace, the same aircraft fallen from the same groups, the meeting not flown past.
//      And once more with every quiet stretch passed over with N (the row flyNextMoment): no fight and no bomb run under
//      the black, as many aircraft fallen, and how much less there is to sit through.
//   T3 what a hidden step leaves for the frame to play.
//   T4 the Unreal side's lines, read from their source.
// Usage: air_straight_in_test <Source/TheaterCommand> <recording.json>...

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirMoments.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		if (!bOk) ++Bad;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	std::string Num(double V, int Places = 2)
	{
		char Said[48];
		std::snprintf(Said, sizeof Said, "%.*f", Places, V);
		return Said;
	}

	double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	// ---- T1: the law, on a clock made by hand (the board's scale 2, the slower pace on, the x1 button) ----
	void Law()
	{
		std::printf("T1 the blink's law\n");
		const double Real = 1.0 / 60.0, Scale = 2.0, Players = Real * 0.5 / Scale;
		AirDesk::TimeCut Cut;
		Check(!Cut.Straight() && Cut.OutS == 0.6 && Cut.InS == 0.9, "the row off is the cut as it was");
		Cut.SetStraight(true);
		// (the fast run asked for from the first frame, as the film's last quarter second does)
		double Seen = 0.0, DarkS = 0.0, UnderMost = 0.0;
		bool bWords = false;
		for (int F = 0; F < 60; ++F)
		{
			const double Was = Cut.Cover();
			const double Run = Cut.Step(Real * 10.0, Players, 1.0, false, Real, Scale);
			if (Was < 1.0) { Seen = std::max(Seen, Run); DarkS += Real; }
			else UnderMost = std::max(UnderMost, Run);
			bWords = bWords || !Cut.Says().empty();
		}
		Check(Seen == Players && std::fabs(DarkS - Cut.OutS) < 1.5 * Real, "it goes dark over " + Num(Cut.OutS) + " s with the battle at the player's own pace", Num(DarkS, 3) + " s");
		Check(!bWords, "no words and no count, from first to last");
		Check(Cut.Hurries() && UnderMost <= AirDesk::TimeCut::HurryNear + 1e-12, "under the whole black the frame's own step is a small one, the rest the scene's", Num(UnderMost, 3) + " battle seconds");
		// (a slow frame: still one hidden step)
		Check(Cut.Step(1.0, 0.025, 1.0, false, 0.1, Scale) <= AirDesk::TimeCut::HurryNear + 1e-12, "in a frame of a tenth of a second too");
		const double Air = Cut.AirPassed();
		Cut.Flew(100.0, Scale);
		Check(std::fabs(Cut.AirPassed() - Air - 200.0) < 1e-9, "what the scene flies on is counted for the log");
		// (there: dark until the picture runs again)
		double Held = 0.0;
		for (int F = 0; F < 4; ++F) { Cut.Step(Players, Players, 0.0, false, 0.1, Scale); Held += Cut.Cover() >= 1.0 ? 0.1 : 0.0; }
		Check(std::fabs(Held - 0.4) < 1e-9 && !Cut.Hurries(), "there, it stays dark while the frames are slow ones", Num(Held) + " s");
		int Quick = 0;
		while (Cut.Cover() >= 1.0 && Quick < 200) { Cut.Step(Players, Players, 0.0, false, Real, Scale); ++Quick; }
		Check(std::fabs(Quick * Real - AirDesk::TimeCut::SettleS) < 2.5 * Real, "and lifts once the picture has run for " + Num(AirDesk::TimeCut::SettleS) + " s", Num(Quick * Real, 3) + " s");
		double Lift = 0.0;
		while (Cut.Cover() > 0.0 && Lift < 5.0) { const double Run = Cut.Step(Players, Players, 0.0, false, Real, Scale); Lift += Real; if (Run != Players) Lift = 99.0; }
		Check(std::fabs(Lift - Cut.InS) < 2.5 * Real, "over " + Num(Cut.InS) + " s, at the player's pace", Num(Lift, 3) + " s");
		// (a Mac that never gets quick frames: not dark for good)
		Cut.Step(Real * 10.0, Players, 1.0, false, 0.1, Scale);
		for (int F = 0; F < 5; ++F) Cut.Step(Real * 10.0, Players, 1.0, false, 0.1, Scale);
		double Worst = 0.0;
		while (Cut.Cover() >= 1.0 && Worst < 5.0) { Cut.Step(Players, Players, 0.0, false, 0.1, Scale); Worst += 0.1; }
		Check(Worst <= AirDesk::TimeCut::SettleMost + 0.25, "never held longer than " + Num(AirDesk::TimeCut::SettleMost, 1) + " s, however slow the frames", Num(Worst, 1) + " s");
	}

	// ---- T2: the recordings ----
	struct Flown
	{
		double RealS = 0.0, EndT = 0.0;
		double ToFight = -1.0;        // real seconds from the film's last full frame to the first frame with the formations met and no black
		double MetAt = -1.0, MetSeen = -1.0; // the rules' meeting, and the battle second shown in the frame it was noticed
		double SeenAir = 0.0, SeenMost = 0.0;
		std::vector<double> Blacks;   // each, from its first darkening to clear
		std::vector<double> Wholes;   // each, whole
		int Leaps = 0, Steps = 0;     // most hidden steps flown in one frame, and all of them
		double StepsS = 0.0;          // what they truly cost here, seconds
		int Presses = 0, FoughtDark = 0; // N where all is quiet; frames with a fight or a bomb run on and the black whole for it
		double PassedT = 0.0;         // battle seconds passed over so
		int Falls = 0;                // falls begun, by the show's own count
		std::map<int, int> Fell;
	};

	/** The frames as AAirBattle::Tick takes them (FilmCuts, FilmStep, StraightOn), the film FilmS long. A hidden step is
	 * taken to cost StepMs, so that every run of the test flies the same frames; what one truly cost here is told beside it.
	 * SceneMs: the rest of a frame. bPresses: he passes every quiet stretch over with N (the row "flyNextMoment":
	 * ReadMoments, PassQuiet, PassGoesOn and CalmNow). */
	constexpr double StepMs = 1.5, SceneMs = 8.0;
	Flown Fly(const AirFeed::Recording& Rec, bool bStraight, double FilmS, bool bPresses = false)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		Cut.SetStraight(bStraight);
		AirDesk::PaceEase Ease;
		const double Scale = std::max(0.1, Rec.Board.Scale);
		const double Glide = AirDesk::Flyover::Glide;
		size_t Taken = 0, HeadAt = 0;
		const auto TakeTo = [&](double T) { while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) { const AirFeed::Frame& F = Rec.Views[Taken++]; Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks); } };
		const auto Reach = [&](double T) -> const AirFeed::Top& { while (HeadAt + 1 < Rec.Views.size() && Rec.Views[HeadAt + 1].Head.T <= T + 1e-6) ++HeadAt; return Rec.Views[HeadAt].Head; };
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		for (const AirFeed::Frame& F : Rec.Views) if (F.Head.Contact >= 0.0) { Out.MetAt = F.Head.Contact; break; }
		TakeTo(T);
		Show.Advance(T);
		int Box = -1, MostN = -1;
		for (const AirShow::Group& G : Rec.Views.front().Groups)
			if (!G.bFighter && G.Side == 0 && G.Figures > MostN) { MostN = G.Figures; Box = G.Id; }
		std::map<int, AirShow::Vec> Was;
		std::map<int, bool> Down;
		const auto Falls = [&]() { for (const AirShow::PlaneOut& P : Show.Planes()) if (P.bFalling && !Down[P.Key]) { Down[P.Key] = true; ++Out.Fell[P.Group]; } };
		AirMoments::Book Moments;
		const AirMoments::Field Over{ Rec.Board.TargetX, Rec.Board.TargetY, Rec.Board.TargetR, Rec.Board.FlakR, Scale };
		bool bPassing = false;
		double PassFrom = 0.0;
		const auto Calm = [&](const AirFeed::Top& Is) { return Is.Contact < 0.0 || Is.bWinding || Is.bOver || Show.StrikeOn() ? 0.0 : AirMoments::CalmFor(Show.Groups(), Show.Planes(), Over); };
		const auto GoesOn = [&](const AirFeed::Top& Is) {
			if (bPassing && Calm(Is) < AirMoments::CalmLeft) { bPassing = false; Out.PassedT += Show.Shown() - PassFrom; }
			return bPassing;
		};
		double FlyT = 0.0, GlideT = -1.0, BlackFor = 0.0, WholeFor = 0.0, Spent = 0.0, FilmEnd = -1.0;
		bool bFlying = true;
		while (T < EndT - 1e-9)
		{
			const double Real = std::min(0.1, std::max(1.0 / 60.0, SceneMs / 1000.0 + Spent));
			Spent = 0.0;
			const AirFeed::Top Head = Reach(T);
			const auto FilmCuts = [&]() { return bStraight && bFlying && GlideT < 0.0 && Head.Contact < 0.0 && !Head.bOver && FlyT >= FilmS - Cut.OutS; };
			Clock.bFlyover = bFlying && !FilmCuts();
			Clock.bStrike = Show.StrikeOn();
			Clock.bPass = GoesOn(Head);
			std::string Tag;
			const double Clocked = Clock.Step(Real, Head, Scale, Tag);
			if (Clocked <= 0.0 && Head.bOver) break;
			const double Asked = Cut.Step(Clocked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale);
			if (Cut.Cover() > 0.0) Ease.Step(0.0, Real);
			if (bStraight && bFlying && GlideT < 0.0 && Cut.Cover() >= 1.0) GlideT = Glide;
			const double Run = Ease.Step(Asked, Real);
			const bool bSeen = Cut.Cover() < 1.0;
			const double Before = T;
			T = std::min(EndT, T + Run);
			TakeTo(T);
			Show.Advance(T);
			Falls();
			const bool bPassed = bPassing;
			const double Began = Now();
			int Steps = 0;
			while (Cut.Hurries() && Steps * StepMs < AirDesk::TimeCut::HurryS * 1000.0)
			{
				const AirFeed::Top& At = Reach(T);
				if (At.bOver || (At.Contact >= 0.0 && !At.bWinding && !GoesOn(At)) || Show.StrikeOn() || T >= EndT - 1e-9) break;
				const bool bNear = At.Contact < 0.0 && Taken > 0 && Rec.Views[Taken - 1].Head.Contact >= 0.0; // (Desk::MeetsAt)
				const double Next = std::min(EndT, T + (bNear ? AirDesk::TimeCut::HurryNear : AirDesk::TimeCut::HurryStep));
				Cut.Flew(Next - T, Scale);
				T = Next;
				TakeTo(T);
				AirDesk::KeepLasting(Show.Effects);
				Show.Advance(T);
				Falls();
				++Steps;
			}
			if (bPresses && !bFlying)
			{
				Moments.Read({}, Show.Shown(), -1);
				Moments.Rest(bPassing ? 0.0 : Calm(Reach(T)), AirMoments::UnderFlak(Show.Groups()), Show.Shown());
				if (Moments.Quiet()) { bPassing = true; PassFrom = Show.Shown(); ++Out.Presses; }
				if (Steps && bPassed && !Reach(T).bWinding)
				{
					for (const auto& [Id, G] : Show.Groups()) Out.FoughtDark += G.Doing == AirShow::Act::Fight || G.Run > 0.0 ? 1 : 0;
				}
			}
			Spent = Steps * StepMs / 1000.0;
			Out.StepsS += Steps ? Now() - Began : 0.0;
			Out.Steps += Steps;
			Out.Leaps = std::max(Out.Leaps, Steps);
			Show.Effects.clear();
			if (Out.MetSeen < 0.0 && Reach(T).Contact >= 0.0) Out.MetSeen = T;
			// (the film's own clock and the glide, AimEye)
			if (bFlying)
			{
				if (GlideT < 0.0)
				{
					FlyT += Real;
					if (FilmEnd < 0.0 && FlyT >= FilmS - (bStraight ? Cut.OutS : 0.0)) FilmEnd = Out.RealS + Real;
					if (FlyT >= FilmS && !FilmCuts()) GlideT = 0.0;
				}
				else if ((GlideT += Real) >= Glide) bFlying = false;
			}
			Out.RealS += Real;
			if (Out.ToFight < 0.0 && !bFlying && Cut.Cover() <= 0.0 && Reach(T).Contact >= 0.0) Out.ToFight = Out.RealS - FilmEnd;
			if (bSeen) Out.SeenAir = std::max(Out.SeenAir, (T - Before) * Scale / Real);
			else WholeFor += Real;
			if (Cut.Cover() > 0.0) BlackFor += Real;
			else if (BlackFor > 0.0) { Out.Blacks.push_back(BlackFor); Out.Wholes.push_back(WholeFor); BlackFor = WholeFor = 0.0; }
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				const auto It = Was.find(P.Key);
				if (bSeen && It != Was.end() && P.Group == Box && !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround && !Show.Checked().NotInBox.count(P.Key))
					Out.SeenMost = std::max(Out.SeenMost, (P.At - It->second).Length() / Real);
				Was[P.Key] = P.At;
			}
		}
		if (BlackFor > 0.0) { Out.Blacks.push_back(BlackFor); Out.Wholes.push_back(WholeFor); }
		Out.EndT = T;
		Out.Falls = Show.Checked().Falls;
		return Out;
	}

	std::string ByGroup(const std::map<int, int>& Fell)
	{
		std::string Out;
		for (const auto& Pair : Fell) Out += (Out.empty() ? "" : " ") + std::to_string(Pair.first) + ":" + std::to_string(Pair.second);
		return Out.empty() ? "none" : Out;
	}

	void Flights(int Argc, char** Argv)
	{
		std::printf("T2 the recordings, at x1 with the slower pace on, the opening film first, the row off and on\n");
		for (int K = 2; K < Argc; ++K)
		{
			std::string Text, Why;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Why)) { Check(false, std::string(Argv[K]) + " reads", Why); continue; }
			AirShow::Show First(Rec.Seed ? Rec.Seed : 238);
			AirFeed::Apply(Rec.Board, First);
			const AirFeed::Frame& Front = Rec.Views.front();
			First.Take(Front.Head.T, Front.Groups, Front.Events, Front.Ships, &Front.Marks);
			First.Advance(Front.Head.T);
			AirDesk::Flyover Film;
			const bool bFilm = Film.Begin(First.Groups(), Rec.Board.TargetX, Rec.Board.TargetY);
			if (bFilm) Film.BeginClimb(Rec.Board, First.Groups());
			const double FilmS = bFilm ? Film.Length() : 0.0;
			const Flown Off = Fly(Rec, false, FilmS), On = Fly(Rec, true, FilmS);
			const auto Said = [](const std::vector<double>& All, const std::vector<double>& Whole) { std::string Out; for (size_t B = 0; B < All.size(); ++B) Out += (B ? ", " : "") + Num(All[B], 1) + " (" + Num(Whole[B], 1) + " whole)"; return Out.empty() ? std::string("none") : Out; };
			std::printf("  %s: film %s s, they meet at battle second %s\n    off: from the film's end to the fight %s s, blacks %s\n    on:  from the film's end to the fight %s s, blacks %s, at most %d hidden steps a frame, %d in all, %s ms each here\n",
				Rec.Key.c_str(), Num(FilmS, 1).c_str(), Num(Off.MetAt, 0).c_str(), Num(Off.ToFight, 1).c_str(), Said(Off.Blacks, Off.Wholes).c_str(), Num(On.ToFight, 1).c_str(), Said(On.Blacks, On.Wholes).c_str(), On.Leaps, On.Steps, Num(On.Steps ? On.StepsS * 1000.0 / On.Steps : 0.0).c_str());
			double Longest = 0.0;
			for (const double B : On.Blacks) Longest = std::max(Longest, B);
			Check(Longest < 2.5, Rec.Key + ": no black longer than two and a half seconds, darkening and lifting with it", Num(Longest, 2) + " s");
			Check(On.SeenAir <= 0.5 + 1e-9 && On.SeenMost < 80.0, Rec.Key + ": nothing in view runs past the player's own pace", Num(On.SeenAir, 3) + " air seconds a real second, the box's bombers at most " + Num(On.SeenMost, 1) + " m a real second");
			// (a recording that stops in the middle of a fight leaves the last aircraft it lost in the air or not, by a hair)
			const bool bWholeRaid = Rec.Views.back().Head.bOver;
			Check(std::fabs(Off.EndT - On.EndT) < 1e-6 && (Off.Fell == On.Fell || !bWholeRaid), Rec.Key + ": the same battle seconds flown and the same aircraft fallen from the same groups", Num(On.EndT, 1) + " battle seconds; fallen by group " + ByGroup(Off.Fell) + " and " + ByGroup(On.Fell));
			if (On.MetAt >= 0.0) Check(On.MetSeen <= On.MetAt + 1.0, Rec.Key + ": the meeting is not flown past by more than a battle second", "met at " + Num(On.MetAt, 1) + ", noticed at " + Num(On.MetSeen, 1));
			// (and N where all is quiet, the row "flyNextMoment")
			const Flown N = Fly(Rec, true, FilmS, true);
			double Whole = 0.0;
			for (const double B : N.Blacks) Whole = std::max(Whole, B);
			std::printf("    N:   %d presses pass %s battle seconds over, %s real seconds fewer to sit through, blacks %s\n", N.Presses, Num(N.PassedT, 0).c_str(), Num(On.RealS - N.RealS, 0).c_str(), Said(N.Blacks, N.Wholes).c_str());
			Check(N.FoughtDark == 0 && Whole < 2.5, Rec.Key + ": N passes no fight and no bomb run over, and its blinks are as short", std::to_string(N.FoughtDark) + ", " + Num(Whole, 2) + " s");
			Check(std::fabs(N.EndT - On.EndT) < 1e-6 && (N.Falls == On.Falls || !bWholeRaid), Rec.Key + ": with N too the same battle is flown and as many aircraft fall", std::to_string(N.Falls) + " and " + std::to_string(On.Falls));
			Check(N.Presses > 0 || std::fabs(N.RealS - On.RealS) < 1e-6, Rec.Key + ": never pressed, nothing is any different");
			if (On.MetAt >= 0.0 && Off.ToFight >= 0.0) Check(On.ToFight >= 0.0 && On.ToFight < Off.ToFight, Rec.Key + ": the fight comes sooner after the film", Num(Off.ToFight, 1) + " s before, " + Num(On.ToFight, 1) + " s now");
		}
	}

	// ---- T3: what a hidden step leaves for the frame to play ----
	void Lasting()
	{
		std::printf("T3 what a hidden step leaves\n");
		std::vector<AirShow::Fx> All;
		const auto Put = [&All](AirShow::FxKind Kind, int Key) { AirShow::Fx E; E.Kind = Kind; E.Key = Key; All.push_back(E); };
		using AirShow::FxKind;
		int Key = 0;
		for (const FxKind Kind : { FxKind::Gun, FxKind::GunStop, FxKind::Hit, FxKind::TrailStart, FxKind::TrailMove, FxKind::TrailStop, FxKind::Flak, FxKind::Blast, FxKind::Fall, FxKind::FallMove, FxKind::FallStop,
			FxKind::Splash, FxKind::Crash, FxKind::BombHit, FxKind::Sound, FxKind::Dispatch, FxKind::ShipHit, FxKind::ShipSunk, FxKind::Smoke, FxKind::ShipGun, FxKind::MarkHit, FxKind::MarkGun }) Put(Kind, ++Key);
		AirDesk::KeepLasting(All);
		std::string Left;
		for (const AirShow::Fx& E : All) Left += (Left.empty() ? "" : " ") + std::to_string(E.Key);
		Check(Left == "2 4 6 8 9 11 13 14 16 17 18 19 21", "what begins, ends or stays is kept in its order, what belongs to its own moment is not", Left);
	}

	// ---- T4: the Unreal side, from its source ----
	void Source(const std::string& Src)
	{
		std::printf("T4 the Unreal side, read from its source\n");
		std::string Battle, Hud, Screen, State, Rules, Ship;
		const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Battle) && ReadText(Src + "/Battle/AirBattleHud.cpp", Hud) && ReadText(Src + "/Battle/AirBattleScreen.cpp", Screen)
			&& ReadText(Src + "/Battle/AirBattleState.h", State) && ReadText(Src + "/Battle/LandLive.cpp", Rules) && ReadText(Src + "/Release2Ship.cpp", Ship);
		Check(bRead, "the scene's source reads", Src);
		if (!bRead) return;
		Check(Count(Rules, "{ TEXT(\"flyStraightIn\"), TEXT(\"Straight into the fight\"), ") == 1 && Count(Rules, "TEXT(\"TheaterAirNoStraightIn\"), false, TEXT(\"TheaterAirStraightIn\") }") == 1, "one row on the card, off unless switched, with its two launch words");
		Check(Count(Ship, "{ TEXT(\"flyStraightIn\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyStraightIn\"), true, ") == 1, "the row ships ON (Release2Ship.cpp)");
		Check(Count(Battle, "State->bStraightIn = State->bTimeCut && FLandLive::RuleNow(TEXT(\"flyStraightIn\"));") == 1 && Count(Battle, "State->Cut.SetStraight(State->bStraightIn);") == 1, "read once with the cut it goes with, and never without it");
		Check(Count(State, "bool bStraightIn = false;") == 1 && Count(State, "bool bFilmCut = false;") == 1, "its state starts off");
		const size_t Film = Battle.find("S.Clock.bFlyover = S.bFlying;\n\tif (FilmCuts())\n"), Clock = Battle.find("double Clocked = S.Clock.Step("), Cut = Battle.find("S.Cut.Step(Clocked"), Away = Battle.find("\tFilmStep();"),
			Run = Battle.find("const double Run = S.bPaceEase"), Show = Battle.find("S.Show.Advance(LastFlown(Real, S.BattleT));"), On = Battle.find("\tStraightOn();"), Play = Battle.find("\tPlayEffects();");
		Check(Film < Clock && Clock < Cut && Cut < Away && Away < Run && Run < Show && Show < On && On < Play && Play != std::string::npos, "in the tick's order: the film's end told to the clock, the cut, the film put away, the show's own step, the hidden rest, then the effects");
		Check(Count(Hud, "if (!S.bStraightIn || !S.bFlying || S.GlideT >= 0.0)") == 1 && Count(Hud, "if (!S.bStraightIn || !S.Cut.Hurries())") == 1 && Count(Hud, "return S.bStraightIn && S.bFlying && S.GlideT < 0.0 && Head.Contact < 0.0 && !S.Desk.AtTheLights() && !Head.bOver && (S.bFilmCut || S.FlyT >= S.Fly.Length() - S.Cut.OutS);") == 1,
			"with the row off none of the three does anything");
		Check(Count(Battle, "if (S.FlyT < S.Fly.Length() || FilmCuts())") == 1 && Count(Battle, "S.bFilmCut = true;") == 1 && Count(Battle, "if (!FilmCuts())") == 1, "the film keeps its last pose while it goes dark; a key ends it into the blink, or into the short glide where they have met");
		Check(Count(Battle, "S.Clock.bPass = PassGoesOn();") == 1 && Battle.find("S.Clock.bPass = PassGoesOn();") < Clock && Count(Hud, "((Head.Contact >= 0.0 || S.Desk.AtTheLights()) && !Head.bWinding && !PassGoesOn())") == 1 && Count(Hud, "if (S.bPassing && (CalmNow() < AirMoments::CalmLeft || S.ByItself.Breaks(") == 1 && Count(Hud, "S.bPassing = true;") == 1 && Count(State, "bool bPassing = false;") == 1,
			"a quiet stretch is passed over only after N, and asked about before every step of it");
		Check(Count(Screen, "if (!S.Cut.Straight())") == 1 && Count(Screen, "if (S.bStraightIn && S.Cut.Cover() > 0.0)") == 1, "the screen draws the black alone, over the film's frame too");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) { std::printf("usage: air_straight_in_test <Source/TheaterCommand> <recording.json>...\n"); return 2; }
	Law();
	Flights(Argc, Argv);
	Lasting();
	Source(Argv[1]);
	std::printf("%s\n", Bad ? "FAILED" : "all right");
	return Bad ? 1 : 0;
}
