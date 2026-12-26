// Long flights cut, not fast-forwarded (AIR-SCENE.md item 116, the Battle rules card's "Long flights are cut, not
// fast-forwarded", row flyTimeCut; AirDesk::TimeCut). Brian, 22 December 2026 17:08Z, watching a raid on his Mac: "the
// bombers are still flying to fast past the clouds. i thought we fixed this". The slower pace (item 84, row airRealPace)
// halved the player's x1 and left the clock's own x10 in view. Plain C++, the code the game runs:
//   T1 the cut's own law on a made clock: dark at the player's pace, the fast run only under the whole black, back at
//      the player's pace; a hold, a question, the flyover and the battle's end lift it; its words and minutes.
//   T1b a raid no fighter meets: the cut ends at the reach of the target's guns, not with the bombs.
//   T2 every recording given, through the game's clock at x1 with the slower pace on, 60 frames a second, with the cut
//      off and on: the fastest a bomber of the raid's box moves a real second while the picture can be seen, the real
//      seconds the raid takes, how long each black stands, and the same aircraft fallen from the same groups.
//   T3 the Unreal side's lines, read from their source.
// Usage: air_time_cut_test <Source/TheaterCommand> <recording.json>...

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <algorithm>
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

	// ---- T0: whose mark the amber line tells of (AirDesk::NearSays) ----
	void NearWords()
	{
		std::printf("T0 near breaking off, and who\n");
		const auto Says = [](const char* Of, const char* Why, bool bEscort, bool bRaid) { AirFeed::Near Mine; Mine.At = 0.9; Mine.Of = Of; Mine.Why = Why; return AirDesk::NearSays(Mine, bEscort, bRaid); };
		Check(Says("escort", "ammo", true, true) == "Your escort is short of ammunition" && Says("escort", "nerve", true, true) == "Your escort is near breaking off", "the escort's own mark is told as the escort's", Says("escort", "ammo", true, true));
		Check(Says("escort", "ammo", false, true).empty(), "and no more once the last of it has left: the bombers fly on", Says("escort", "ammo", false, true));
		Check(Says("bombers", "nerve", true, true) == "Your bombers are near turning back", "the bombers' as theirs", Says("bombers", "nerve", true, true));
		Check(Says("home", "ammo", true, true).empty(), "and none once every bomber has bombed or turned back", Says("home", "ammo", true, true));
		Check(Says("", "ammo", true, false) == "Your fighters are near breaking off: short of ammunition" && Says("", "nerve", true, true) == "Your raid is near breaking off", "one kind alone, or an older recording: as it was", Says("", "ammo", true, false));
	}

	// ---- T1: the law, on a clock made by hand (the board's scale 2, the slower pace on, the x1 button) ----
	void Law()
	{
		std::printf("T1 the cut's law\n");
		const double Real = 1.0 / 60.0, Scale = 2.0;
		AirDesk::Clock Clock;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		AirFeed::Top Head;
		std::string Tag;
		const double Players = Real * 1.0 * 0.5 / Scale; // (the x1 button at the slower pace: half of real time)
		// (one frame as AAirBattle::Tick takes it: the clock first, then the cut on what the clock just said)
		const auto Tick = [&]() { const double Clocked = Clock.Step(Real, Head, Scale, Tag); return Cut.Step(Clocked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale); };
		// (the flyover: the clock's own x1, nothing cut)
		Clock.bFlyover = true;
		double MostFly = 0.0;
		for (int F = 0; F < 120; ++F) { Tick(); MostFly = std::max(MostFly, Cut.Cover()); }
		Check(MostFly == 0.0 && !Cut.Running(), "the flyover is not cut", "the black " + Num(MostFly));
		Clock.bFlyover = false;
		// (the run-up: dark over OutS at the player's pace, then the fast run under the whole black only)
		double SeenMost = 0.0, UnderLeast = 1e18, DarkS = 0.0;
		int UnderFrames = 0;
		bool bTagFast = false;
		for (int F = 0; F < 600; ++F)
		{
			const double Was = Cut.Cover();
			const double Asked = Clock.Step(Real, Head, Scale, Tag);
			bTagFast = bTagFast || Tag.find("10 UNTIL THE FORMATIONS MEET") != std::string::npos;
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale);
			if (Was < 1.0) { SeenMost = std::max(SeenMost, Run); DarkS += Real; }
			else { UnderLeast = std::min(UnderLeast, Run); ++UnderFrames; }
		}
		Check(bTagFast, "the clock itself still asks its x10 until the formations meet (Clock::Step as it was)");
		Check(std::fabs(SeenMost - Players) < 1e-12, "while the black comes down the battle runs at the player's own pace, no faster", Num(SeenMost * 60.0, 4) + " battle seconds a real second, the player's " + Num(Players * 60.0, 4));
		Check(std::fabs(DarkS - (Cut.OutS + Real)) < 2.0 * Real, "the black is whole after its " + Num(Cut.OutS, 1) + " s", Num(DarkS, 3) + " s");
		Check(UnderFrames > 0 && std::fabs(UnderLeast - Real * 10.0 * Cut.Under) < 1e-12, "under the whole black the battle is flown at the clock's x10 times " + Num(Cut.Under, 0), Num(UnderLeast * 60.0, 1) + " battle seconds a real second");
		const long Minutes = static_cast<long>(UnderFrames * Real * 10.0 * Cut.Under * Scale / 60.0);
		Check(Cut.Running() && Cut.Says() == "THE FORMATIONS CLOSE \xC2\xB7 " + std::to_string(Minutes) + " MINUTES LATER", "its words count the air minutes passed over", Cut.Says());
		Check(std::fabs(Cut.Took() - 600 * Real) < 1e-9 && std::fabs(Cut.AirPassed() - UnderFrames * Real * 10.0 * Cut.Under * Scale) < 1e-6, "and it keeps what the log tells as it ends: the real seconds it has run and the air seconds flown under it", Num(Cut.Took(), 2) + " s, " + Num(Cut.AirPassed(), 0) + " air s");
		// (the formations meet: the player's pace at once, the black lifting over InS)
		Head.Contact = 100.0;
		double LiftMost = 0.0, LiftS = 0.0;
		const std::string Kept = Cut.Says();
		for (int F = 0; F < 240; ++F)
		{
			const double Was = Cut.Cover();
			const double Run = Tick();
			LiftMost = std::max(LiftMost, Run);
			if (Was > 0.0) LiftS += Real;
		}
		Check(std::fabs(LiftMost - Players) < 1e-12 && !Cut.Running(), "as the formations meet the battle is at the player's pace from the first frame", Num(LiftMost * 60.0, 4) + " battle seconds a real second");
		Check(Cut.Cover() == 0.0 && std::fabs(LiftS - Cut.InS) < 2.0 * Real && Cut.Says() == Kept, "the black lifts over its " + Num(Cut.InS, 1) + " s, its words kept while it does", Num(LiftS, 3) + " s");
		// (the fight winds down: the run home cut the same way, its minutes counted from none)
		Head.bWinding = true;
		for (int F = 0; F < 300; ++F) Tick();
		const long Home = static_cast<long>((300 - std::lround(Cut.OutS / Real) - 1) * Real * 10.0 * Cut.Under * Scale / 60.0);
		Check(Cut.Cover() == 1.0 && Cut.Says().rfind("THE FLIGHT HOME", 0) == 0 && Cut.Says().find(" " + std::to_string(Home) + " MINUTE") != std::string::npos, "the flight home is cut the same way, its minutes counted from none", Cut.Says());
		// (he holds the clock, or a question stands: the black lifts, and comes down again after)
		Clock.Speed = 0.0;
		for (int F = 0; F < 120; ++F) Tick();
		const bool bHeldOpen = Cut.Cover() == 0.0 && Tag == "PAUSED";
		Clock.Speed = 1.0;
		Clock.bQuestion = true;
		for (int F = 0; F < 60; ++F) Tick();
		Check(bHeldOpen && Cut.Cover() == 0.0, "a clock he holds, and a question standing, lift the black");
		Clock.bQuestion = false;
		for (int F = 0; F < 120; ++F) Tick();
		Check(Cut.Cover() == 1.0 && Cut.Running(), "and it comes down again when the clock runs on");
		// (the strike: the clock holds the player's pace while it is on and StrikeHoldS after; no black then)
		Clock.bStrike = true;
		double StrikeMost = 0.0;
		for (int F = 0; F < 180; ++F) { Tick(); if (F >= 60) StrikeMost = std::max(StrikeMost, Cut.Cover()); }
		Check(StrikeMost == 0.0, "no black while the bombs fall (the clock's own hold for the strike)", Num(StrikeMost));
		Clock.bStrike = false;
		// (the battle over: the black lifts for the after card)
		Head.bWinding = false;
		for (int F = 0; F < 400; ++F) Tick();
		Head.bWinding = true;
		for (int F = 0; F < 400; ++F) Tick();
		const bool bDown = Cut.Cover() == 1.0;
		Head.bOver = true;
		for (int F = 0; F < 120; ++F) Tick();
		Check(bDown && Cut.Cover() == 0.0, "the battle's end lifts it for the after card");
	}

	// ---- T1b: where no fighter meets them, the flight in ends at the target's guns (AirDesk::Desk::AtTheLights by day) ----
	void Guns()
	{
		std::printf("T1b the target's guns\n");
		AirFeed::Sky Board;
		const auto At = [&Board](double Out, bool bFighter = false, bool bDown = false, int Side = 0) {
			AirFeed::Frame View;
			View.Head.Contact = -1.0;
			AirShow::Group G;
			G.Id = 1;
			G.Side = Side;
			G.bFighter = bFighter;
			G.X = Board.TargetX;
			G.Y = Board.TargetY - Out;
			if (bDown) G.Doing = AirShow::Act::Down;
			View.Groups.push_back(G);
			AirDesk::Desk Desk;
			Desk.Begin(Board, "att");
			Desk.Take(View);
			return Desk.AtTheLights();
		};
		const double Reach = Board.FlakR + AirDesk::Desk::GunsM;
		Check(!At(Reach + 100.0) && At(Reach - 100.0), "the bombers come to them: from there on it is seen", Num(Reach, 0) + " m");
		Check(!At(1000.0, true) && !At(1000.0, false, true) && !At(1000.0, false, false, 1), "not for fighters, a formation that is down, or the other side's");
		AirDesk::Clock Clock;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		AirFeed::Top Head;
		Head.Contact = -1.0;
		std::string Tag;
		const auto Run = [&](int Frames) { for (int F = 0; F < Frames; ++F) { const double Clocked = Clock.Step(1.0 / 60.0, Head, 2.0, Tag); Cut.Step(Clocked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), 1.0 / 60.0, 2.0); } };
		Run(120);
		const bool bDark = Cut.Cover() == 1.0;
		Clock.bLights = true;
		Run(120);
		Check(bDark && Cut.Cover() == 0.0 && Tag.rfind("THE TARGET AHEAD", 0) == 0, "the black lifts there, and the clock says why it slows", Tag);
	}

	// ---- T2: the recordings ----
	struct Flown
	{
		double RealS = 0.0, BlackS = 0.0, EndT = 0.0;
		double SeenMost = 0.0;        // the most metres a real second a bomber of the box moved with the picture in view
		double SeenAir = 0.0;         // the most air seconds a real second run with the picture in view
		std::vector<double> Blacks;   // each black's real seconds, whole
		std::vector<std::string> Words;
		std::map<int, int> Fell;      // by group
		long Frames = 0;
	};

	Flown Fly(const AirFeed::Recording& Rec, bool bCut)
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
		AirDesk::PaceEase Ease; // (the row flyPaceEase, on as shipped: eased where no black stands, as AAirBattle::Tick)
		const double Real = 1.0 / 60.0, Scale = std::max(0.1, Rec.Board.Scale);
		size_t Taken = 0, HeadAt = 0;
		auto TakeNext = [&]() { const AirFeed::Frame& F = Rec.Views[Taken++]; Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks); };
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		int Box = -1, MostN = -1;
		for (const AirShow::Group& G : Rec.Views.front().Groups)
			if (!G.bFighter && G.Side == 0 && G.Figures > MostN) { MostN = G.Figures; Box = G.Id; }
		std::map<int, AirShow::Vec> Was;
		std::map<int, bool> Down;
		double BlackFor = 0.0;
		while (T < EndT - 1e-9)
		{
			while (HeadAt + 1 < Rec.Views.size() && Rec.Views[HeadAt + 1].Head.T <= T + 1e-9) ++HeadAt;
			const AirFeed::Top& Head = Rec.Views[HeadAt].Head;
			Clock.bStrike = Show.StrikeOn();
			std::string Tag;
			const double Clocked = Clock.Step(Real, Head, Scale, Tag);
			if (Clocked <= 0.0 && Head.bOver) break;
			const double Asked = bCut ? Cut.Step(Clocked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale) : Clocked;
			if (bCut && Cut.Cover() > 0.0) Ease.Step(0.0, Real);
			const double Run = Ease.Step(Asked, Real);
			const bool bSeen = !bCut || Cut.Cover() < 1.0;
			T = std::min(EndT, T + Run);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Show.Effects.clear();
			Out.RealS += Real;
			++Out.Frames;
			if (bSeen)
			{
				Out.SeenAir = std::max(Out.SeenAir, Run * Scale / Real);
				if (BlackFor > 0.0) { Out.Blacks.push_back(BlackFor); Out.Words.push_back(Cut.Says()); BlackFor = 0.0; }
			}
			else
			{
				Out.BlackS += Real;
				BlackFor += Real;
			}
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.bFalling && !Down[P.Key]) { Down[P.Key] = true; ++Out.Fell[P.Group]; }
				const auto It = Was.find(P.Key);
				if (bSeen && It != Was.end() && P.Group == Box && !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround && !Show.Checked().NotInBox.count(P.Key))
					Out.SeenMost = std::max(Out.SeenMost, (P.At - It->second).Length() / Real);
				Was[P.Key] = P.At;
			}
		}
		if (BlackFor > 0.0) { Out.Blacks.push_back(BlackFor); Out.Words.push_back(Cut.Says()); }
		Out.EndT = T;
		return Out;
	}

	void Flights(int Argc, char** Argv)
	{
		std::printf("T2 the recordings, at x1 with the slower pace on (the game as shipped), the cut off and on\n");
		for (int K = 2; K < Argc; ++K)
		{
			std::string Text, Why;
			AirFeed::Recording Rec;
			if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Why)) { Check(false, std::string(Argv[K]) + " reads", Why); continue; }
			const Flown Off = Fly(Rec, false), On = Fly(Rec, true);
			std::string Blacks;
			double Longest = 0.0;
			for (size_t B = 0; B < On.Blacks.size(); ++B)
			{
				Blacks += (B ? "; " : "") + Num(On.Blacks[B], 1) + " s \"" + On.Words[B] + "\"";
				Longest = std::max(Longest, On.Blacks[B]);
			}
			std::printf("  %s: off, %s real seconds, the box's bombers at most %s m a real second in view (%s air seconds a real second); on, %s real seconds, %s m a real second in view (%s), black %s s in %zu cuts: %s\n",
				Rec.Key.c_str(), Num(Off.RealS, 0).c_str(), Num(Off.SeenMost, 0).c_str(), Num(Off.SeenAir, 1).c_str(), Num(On.RealS, 0).c_str(), Num(On.SeenMost, 0).c_str(), Num(On.SeenAir, 2).c_str(),
				Num(On.BlackS, 1).c_str(), On.Blacks.size(), Blacks.c_str());
			// (in view the battle never runs past the player's pace: half an air second a real second at x1 with the slower
			// pace on; a bomber in her box at the rules' 85 m an air second moves under 80 m a real second whatever she is about.
			// Off, the clock's x10 is in view: 20 air seconds a real second, over 1,000 m)
			Check(Off.SeenAir > 15.0 && Off.SeenMost > 1000.0, Rec.Key + ": with the cut off the clock's x10 is in view (what Brian saw)", Num(Off.SeenAir, 1) + " air seconds a real second, " + Num(Off.SeenMost, 0) + " m a real second");
			Check(On.SeenAir <= 0.5 + 1e-9 && On.SeenMost < 80.0, Rec.Key + ": with it on nothing in view runs past the player's own pace", Num(On.SeenAir, 3) + " air seconds a real second, the box's bombers at most " + Num(On.SeenMost, 1) + " m a real second");
			Check(std::fabs(Off.EndT - On.EndT) < 1e-6 && Off.Fell == On.Fell, Rec.Key + ": the same battle seconds flown and the same aircraft fallen from the same groups", Num(On.EndT, 1) + " battle seconds");
			Check(!On.Blacks.empty() && Longest <= 15.0 && On.RealS < Off.RealS, Rec.Key + ": no black stands longer than 15 s, and the raid is no longer to watch", "the longest " + Num(Longest, 1) + " s; " + Num(Off.RealS - On.RealS, 0) + " real seconds shorter");
		}
	}

	// ---- T3: the Unreal side, from its source ----
	void Source(const std::string& Src)
	{
		std::printf("T3 the Unreal side, read from its source\n");
		std::string Battle, Screen, State, Rules, Ship, Desk;
		const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Battle) && ReadText(Src + "/Battle/AirBattleScreen.cpp", Screen) && ReadText(Src + "/Battle/AirBattleState.h", State)
			&& ReadText(Src + "/Battle/LandLive.cpp", Rules) && ReadText(Src + "/Release2Ship.cpp", Ship) && ReadText(Src + "/Battle/AirDesk.cpp", Desk);
		Check(bRead, "the scene's source reads", Src);
		if (!bRead) return;
		Check(Count(Rules, "{ TEXT(\"flyTimeCut\"), TEXT(\"Long flights are cut, not fast-forwarded\"), ") == 1 && Count(Rules, "TEXT(\"TheaterAirNoTimeCut\"), false, TEXT(\"TheaterAirTimeCut\") }") == 1,
			"one row on the card, off unless switched, with its two launch words");
		Check(Count(Ship, "{ TEXT(\"flyTimeCut\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyTimeCut\"), true, ") == 1, "the row ships ON (Release2Ship.cpp)");
		Check(Count(Battle, "FLandLive::RuleNow(TEXT(\"flyTimeCut\"))") == 1 && Count(Battle, "State->bTimeCut = bCutRow && (bCutAsked || !(bTimed || FApp::IsUnattended()));") == 1
			&& Count(Battle, "RealPaceRead();") == 2, "read once as each battle begins, with the pace; never for a timed or unattended run unless asked by name");
		Check(Count(State, "bool bTimeCut = false;") == 1 && Count(State, "AirDesk::TimeCut Cut;") == 1, "its state starts off");
		Check(Count(Battle, "const double Asked = S.bTimeCut ? S.Cut.Step(Clocked, S.Clock.PlayerRun(), S.Clock.FastShare(), S.Clock.Home(), Real, S.Board.Scale) : Clocked;") == 1
			&& Count(Battle, "double Clocked = S.Clock.Step(Real, S.Desk.Head(), S.Board.Scale, S.ClockTag);") == 1
			// (and the bombs' fall quickened, one time over without the bomb run's eye: item 163, air_bomb_ride_test)
			&& Count(Battle, "Clocked *= S.BombEye.Quicken(S.Clock.AirPace(), Real);") == 1 && Count(Battle, "Clocked *=") == 1 && Count(Battle, "Clocked =") == 1
			&& Count(Battle, "const double Run = S.bPaceEase ? S.Pace.Step(Asked, Real) : Asked;") == 1,
			"one gate in the tick: off, the clock's seconds go on as they did");
		Check(Count(Battle, "if (S.bTimeCut && S.Cut.Cover() > 0.0)\n\t{\n\t\tS.Pace.Step(0.0, Real);") == 1, "nothing eased while the black stands or moves (the ease taken at once, as off a hold)");
		Check(Count(Battle, "const bool bCutWas = S.bTimeCut && S.Cut.Running();") == 1 && Count(Battle, "TEXT(\"Air battle: a cut ends: %.1f air minutes flown behind the black in %.1f real seconds\"), S.Cut.AirPassed() / 60.0, S.Cut.Took());") == 1,
			"the log tells each cut as it ends: the air minutes flown and the real seconds it took");
		Check(Count(Screen, "const float CutA = S.bTimeCut ? static_cast<float>(FMath::Clamp(S.Cut.Cover(), 0.0, 1.0)) : 0.0f;") == 1 && Count(Screen, "Centred(Wide(S.Cut.Says()), ") == 1
			&& Count(Screen, "if (CutA >= 0.999f)\n\t\t{\n\t\t\treturn LayerId + 2;") == 1, "the screen draws the black, the raid's title and the cut's words; whole, nothing else");
		Check(Count(Desk, "FastNow = Share; // (for the row \"flyTimeCut\", TimeCut: read only)") == 1, "the clock only tells the cut where it stands: its own step is as it was");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) { std::printf("usage: air_time_cut_test <Source/TheaterCommand> <recording.json>...\n"); return 2; }
	NearWords();
	Law();
	Guns();
	Flights(Argc, Argv);
	Source(Argv[1]);
	std::printf("%s\n", Bad ? (std::to_string(Bad) + " failed").c_str() : "all pass");
	return Bad ? 1 : 0;
}
