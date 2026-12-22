// The bomb run (Brian, 27 November 2026 01:18:42Z: "how about opening bomb bay doors and dropping bombs?", 01:18:50Z:
// "the lead plane should always be the one to drop first", 01:18:58Z: "then they close the bomb bay doors"). Most of it
// was in the show already (AIR-SCENE.md item 8, the bays, and Brian's 22 November 04:11Z "drop on the lead": Show::Bays,
// Show::DropOnLead, StickSteady, DropOnLeadLeast and DropOnLeadMost). This plays a recorded air battle through the
// game's own flight core, as a recording plays in the game, and measures each level bomber box's run as the eye sees
// it, frame by frame:
//  - each bomber's doors (PlaneOut::Bay): when they start to open and are full open, against her own first bomb and
//    against the box's first; when they start to shut and are shut, against her own last bomb;
//  - who lets go first, and how long after him each of the others lets her first bomb go; whether the box's lead (the
//    bomber at the head of the box, where the battle has the box) is still flying at the drop, and if not, who drops
//    first in his place;
//  - each bomb as it falls (drawn along its way, AAirBattle): how far its nose is down as it leaves, a second, three and
//    six seconds into its fall.
//
// Usage: air_bomb_run_test <recording.json> <bomb run row: 0|1> [frames a second, 30]
// The row is the card's "Bomb bay doors shut once the bay is clear" (FLandLive's flyBombRun, AirShow::Show::SetBombRun):
// on, a bomber's doors stay open StickSteady after her last bomb and then shut, and the bomber at the head of the box
// as the bombs are called drops first (Show::BoxHead: his lead, or when he is down whoever is at the head in his
// place). Either way this is a check (exit 1 on a failure): the lead first, or in his place the one at the head of the
// box when he is down, none before him; the box's doors open together and full open before her first bomb; the bombs
// leaving level and nosing down. Of the doors' shutting: on, not before StickSteady after her last bomb; off, as her
// last bomb leaves, as before. With the row off and box keep on (Show::SetBoxKeep, on in the game) Bremen and Oahu
// both fail the first: each lead falls before the drop and the first in his slot by number drops while another is at
// the head of the box. run.sh holds its report with the row off to the byte with what e75e34e85's own Battle files
// gave (data/bomb-run-off-e75e34e85.txt, Brian's Play build), those two FAILs and all; built against Battle files from
// before the row (AIR_PROBE_NO_BOMB_RUN_ROW), the row is never set.
//
// Or: air_bomb_run_test --source <Source/TheaterCommand>, the row's Unreal side read from its source (SourceChecks):
// the row on the card and off by default, the air battle reading it, and setting it on the Show as each battle opens.
// run.sh calls it on its own, so the row-off report above stays the byte-held one.

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Deg = 3.14159265358979323846 / 180.0;

	struct Spread
	{
		std::vector<double> V;
		void Add(double X) { V.push_back(X); }
		double Q(double At) const
		{
			if (V.empty()) return 0.0;
			std::vector<double> S = V;
			std::sort(S.begin(), S.end());
			const double I = At * static_cast<double>(S.size() - 1);
			const size_t Lo = static_cast<size_t>(std::floor(I)), Hi = std::min(S.size() - 1, Lo + 1);
			return S[Lo] + (S[Hi] - S[Lo]) * (I - static_cast<double>(Lo));
		}
		size_t N() const { return V.size(); }
	};

	/** One bomber's run as seen. */
	struct Run
	{
		int Group = 0;
		double OpenFrom = -1.0, OpenFull = -1.0, ShutFrom = -1.0, Shut = -1.0;
		double FirstBomb = -1.0, LastBomb = -1.0, FellAt = -1.0;
		int Bombs = 0, Seen = 0;
		double LastBay = 0.0;
	};

	/** One level box's run. */
	struct Box
	{
		std::string Name, Model;
		int Lead = -1;          // the bomber at its head as the run began (nearest where the battle has the box)
		double LeadFell = -1.0; // when he fell, if he did
		int First = -1;         // the one whose bomb left first
		double FirstAt = -1.0;
		int LeadThen = -1;      // the bomber at its head as its first bomb left
	};

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	/** Where Word stands in Text, each time, in order. */
	std::vector<size_t> Places(const std::string& Text, const std::string& Word)
	{
		std::vector<size_t> At;
		for (size_t P = Text.find(Word); P != std::string::npos; P = Text.find(Word, P + Word.size())) At.push_back(P);
		return At;
	}

	/** Whether a function's body (from its heading to its closing brace in the first column) holds At. */
	bool Within(const std::string& Text, const std::string& Heading, size_t At)
	{
		const size_t From = Text.find(Heading);
		if (From == std::string::npos) return false;
		const size_t To = Text.find("\n}\n", From);
		return At > From && At < To;
	}

	void SourceCheck(bool bOk, const char* What, const std::string& Detail, int& Failed)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What, Detail.c_str());
		if (!bOk) ++Failed;
	}

	/**
	 * The row's Unreal side, from its source (air_bomb_run_test --source <Source/TheaterCommand>; it cannot be built
	 * here). As air_b17_fine_test does for the finer B-17's row, these count lines of text: they show the lines are
	 * there, not that the code behaves, and a harmless reformat breaks them (then mend the text here). The row-off runs
	 * above set the row on the Show directly, so without these a battle that never read the card, or a row that shipped
	 * on, would pass every check.
	 */
	int SourceChecks(const std::string& Source)
	{
		std::string Rules, Battle;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Rules) && ReadText(Source + "/Battle/AirBattle.cpp", Battle);
		std::printf("the bomb run's row on the Unreal side, from its source (%s)\n", Source.c_str());
		int Failed = 0;
		SourceCheck(bRead, "LandLive.cpp and AirBattle.cpp read", Source + "/Battle", Failed);
		if (bRead)
		{
			const size_t Row = Places(Rules, "TEXT(\"flyBombRun\"), TEXT(\"Bomb bay doors shut once the bay is clear\")").size();
			const size_t Off = Places(Rules, "TEXT(\"TheaterAirNoBombRun\"), false, TEXT(\"TheaterAirBombRun\")").size();
			const size_t Skip = Places(Rules, "if (RuleKey.StartsWith(TEXT(\"fly\"), ESearchCase::CaseSensitive)").size();
			SourceCheck(Row == 1 && Off == 1 && Skip == 1, "the row on the card, off unless asked (-TheaterAirBombRun), and never sent to the land rules (its \"fly\" key)",
				std::to_string(Row) + " row, " + std::to_string(Off) + " off by default, " + std::to_string(Skip) + " skip in LandLive.cpp", Failed);
			const size_t Read = Places(Battle, "return FLandLive::RuleNow(TEXT(\"flyBombRun\"));").size();
			SourceCheck(Read == 1, "the air battle reads the card's flyBombRun", std::to_string(Read) + " in AirBattle.cpp", Failed);
			const std::vector<size_t> Fed = Places(Battle, "AirFeed::Apply(S.Board, S.Show);");
			const std::vector<size_t> Set = Places(Battle, "S.Show.SetBombRun(BombRunOn());");
			const bool bEach = Fed.size() == 2 && Set.size() == 2 && Within(Battle, "bool AAirBattle::BeginReplay(", Fed[0])
				&& Within(Battle, "bool AAirBattle::BeginReplay(", Set[0]) && Fed[0] < Set[0] && Within(Battle, "bool AAirBattle::BeginLiveCall(", Fed[1])
				&& Within(Battle, "bool AAirBattle::BeginLiveCall(", Set[1]) && Fed[1] < Set[1];
			SourceCheck(bEach, "the row set on the Show as each battle opens (a recording's, BeginReplay, and a live one's, BeginLiveCall), after the board is fed to it",
				std::to_string(Set.size()) + " SetBombRun, " + std::to_string(Fed.size()) + " AirFeed::Apply in AirBattle.cpp", Failed);
			const size_t Said = Places(Battle, "if (Show.BombRun())").size(), Logs = Places(Battle, "LogBombRun(S.Show);").size();
			SourceCheck(Said == 1 && Logs == 2, "said in the log only with the row on (off, the log is as it was)",
				std::to_string(Said) + " guard, " + std::to_string(Logs) + " LogBombRun in AirBattle.cpp", Failed);
		}
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return SourceChecks(Argv[2]);
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_bomb_run_test <recording.json> <bomb run 0|1> [fps]\n       air_bomb_run_test --source <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const bool bRow = std::string(Argv[2]) == "1";
	const double Fps = Argc > 3 ? std::atof(Argv[3]) : 30.0;

	std::ifstream In(Path, std::ios::binary);
	if (!In) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }

	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	AirFeed::Apply(Rec.Board, Show);
	Show.SetSmooth(true);
#ifndef AIR_PROBE_NO_BOMB_RUN_ROW
	Show.SetBombRun(bRow);
#endif
	Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
	const std::shared_ptr<const AirGround::BoardLand> BoardGround =
		Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
	if (BoardGround && !BoardGround->IsEmpty()) Show.Ground = [BoardGround](double X, double Y) { return BoardGround->At(X, Y); };

	const double Scale = std::max(0.1, Rec.Board.Scale);
	const double Step = 1.0 / Fps / Scale;
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
	};
	TakeNext();
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	std::map<int, Run> Runs;
	std::map<int, Box> Boxes;
	Spread PitchAt[4];             // a bomb's nose below level: as it leaves, 1, 3 and 6 air seconds into its fall
	const double Ages[4] = { 0.0, 1.0, 3.0, 6.0 };
	Spread Carried;                // her own nose as her first bomb left (degrees, up +)
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Step);
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		const double Air = Show.AirNow();
		const double Dt = Step * Scale;
		// The level boxes, and where the battle has each now (its lead's place: SlotOf's slot 0)
		std::map<int, const AirShow::Group*> Level;
		for (const auto& [Id, G] : Show.Groups())
		{
			if (G.bFighter || G.Strike == "dive" || G.Strike == "torpedo") continue;
			Level[Id] = &G;
		}
		std::map<int, int> BombsOf, GroupOf;
		for (const AirShow::PlaneOut& P : Show.Planes()) GroupOf[P.Key] = P.Group;
		for (const AirShow::Thing& B : Show.Things())
		{
			if (B.Kind != AirShow::ThingKind::Bomb || B.bTorpedo) continue;
			// (a level box's: not a dive bomber's, let go in her dive)
			const auto Of = GroupOf.find(B.Key);
			if (Of == GroupOf.end() || !Level.count(Of->second)) continue;
			BombsOf[B.Key]++;
			const double Down = -std::atan2(B.Vel.Z, std::hypot(B.Vel.X, B.Vel.Y)) / Deg;
			for (int K = 0; K < 4; ++K)
				if (B.Age >= Ages[K] + 0.5 * Dt && B.Age < Ages[K] + 1.5 * Dt) PitchAt[K].Add(Down);
		}
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.bFighter || !Level.count(P.Group)) continue;
			Run& R = Runs[P.Key];
			R.Group = P.Group;
			if (P.bFalling && R.FellAt < 0.0) R.FellAt = Air;
			if (P.Bay > 0.0 && R.LastBay <= 0.0 && R.OpenFrom < 0.0) R.OpenFrom = Air;
			if (P.Bay >= 1.0 && R.OpenFull < 0.0) R.OpenFull = Air;
			if (P.Bay < R.LastBay && R.ShutFrom < 0.0) R.ShutFrom = Air;
			if (P.Bay <= 0.0 && R.LastBay > 0.0 && R.Shut < 0.0) R.Shut = Air;
			R.LastBay = P.Bay;
			const int Now = BombsOf.count(P.Key) ? BombsOf[P.Key] : 0;
			if (Now > R.Seen)
			{
				if (R.FirstBomb < 0.0) { R.FirstBomb = Air; Carried.Add(P.Pitch); }
				R.LastBomb = Air;
				R.Bombs += Now - R.Seen;
			}
			R.Seen = Now;
		}
		// Each box's lead: at its head as the run begins (its first frame), and as its first bomb leaves.
		for (const auto& [Id, G] : Level)
		{
			Box& B = Boxes[Id];
			const AirShow::Vec Head(G->X, G->Y, G->Alt);
			auto Nearest = [&]()
			{
				int Best = -1;
				double Least = 1e18;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (P.Group != Id || P.bFighter || P.bFalling || !P.bShown) continue;
					const double D = (P.At - Head).Dot(P.At - Head);
					if (D < Least) { Least = D; Best = P.Key; }
				}
				return Best;
			};
			if (B.Name.empty()) { B.Name = G->Name; B.Model = G->Model; }
			if (B.Lead < 0) B.Lead = Nearest();
			if (B.Lead >= 0 && B.LeadFell < 0.0 && Runs.count(B.Lead) && Runs[B.Lead].FellAt >= 0.0) B.LeadFell = Runs[B.Lead].FellAt;
			if (B.First < 0)
				for (const auto& [Key, R] : Runs)
					if (R.Group == Id && R.FirstBomb >= 0.0 && (B.First < 0 || R.FirstBomb < B.FirstAt)) { B.First = Key; B.FirstAt = R.FirstBomb; B.LeadThen = Nearest(); }
		}
	}

	std::printf("%s, the bomb run %s, %.0f frames a second x1\n", Rec.Key.c_str(), bRow ? "on" : "off", Fps);
	int Failed = 0;
	for (const auto& [Id, B] : Boxes)
	{
		int Dropped = 0, Opened = 0, Fell = 0, Before = 0, OpenNotDropped = 0;
		Spread OpenBefore, FullBefore, AfterLead, OpenSpread, StayOpen, ShutAfter, Shuts;
		double FirstOpen = 1e9, LastOpen = -1e9;
		for (const auto& [Key, R] : Runs)
		{
			if (R.Group != Id) continue;
			if (R.FellAt >= 0.0 && (R.FirstBomb < 0.0 || R.FellAt < R.FirstBomb)) Fell++;
			if (R.OpenFrom >= 0.0) { Opened++; FirstOpen = std::min(FirstOpen, R.OpenFrom); LastOpen = std::max(LastOpen, R.OpenFrom); }
			if (R.FirstBomb < 0.0) { if (R.OpenFrom >= 0.0 && R.FellAt < 0.0) OpenNotDropped++; continue; }
			Dropped++;
			if (R.OpenFrom >= 0.0) OpenBefore.Add(R.FirstBomb - R.OpenFrom);
			if (R.OpenFull >= 0.0) FullBefore.Add(R.FirstBomb - R.OpenFull);
			if (Key != B.First) AfterLead.Add(R.FirstBomb - B.FirstAt);
			if (R.FirstBomb < B.FirstAt) Before++;
			if (R.ShutFrom >= 0.0) ShutAfter.Add(R.ShutFrom - R.LastBomb);
			if (R.Shut >= 0.0 && R.OpenFrom >= 0.0) StayOpen.Add(R.Shut - R.OpenFrom);
			if (R.Shut >= 0.0 && R.ShutFrom >= 0.0) Shuts.Add(R.Shut - R.ShutFrom);
		}
		if (Opened == 0 && Dropped == 0) continue;
		std::printf("  group %d %s (%s): %d dropped, %d opened their doors, %d fell before their bombs went, %d opened and flew on without dropping\n",
			Id, B.Name.c_str(), B.Model.c_str(), Dropped, Opened, Fell, OpenNotDropped);
		std::printf("    the lead at the head of the box as it set out: %d, %s\n", B.Lead,
			B.LeadFell >= 0.0 ? (B.LeadFell < B.FirstAt || B.FirstAt < 0.0 ? "shot down before the drop" : "shot down after the drop") : "flying through the drop");
		std::printf("    first away: %d at air %.2f s (the bomber at the head of the box then: %d); the others' first bombs %.2f to %.2f air s after his (the middle %.2f); %d before his\n",
			B.First, B.FirstAt, B.LeadThen, AfterLead.Q(0.0), AfterLead.Q(1.0), AfterLead.Q(0.5), Before);
		if (Opened == 0) std::printf("    no doors: each bomb slung under her\n");
		else
		{
			std::printf("    doors: start to open %.1f to %.1f air s before her first bomb, full open %.1f to %.1f before it; the box's doors start to open within %.1f air s of each other\n",
				OpenBefore.Q(0.0), OpenBefore.Q(1.0), FullBefore.Q(0.0), FullBefore.Q(1.0), LastOpen - FirstOpen);
			std::printf("    doors: start to shut %.2f to %.2f air s after her last bomb, shut %.1f to %.1f air s later; open %.1f to %.1f air s in all\n",
				ShutAfter.Q(0.0), ShutAfter.Q(1.0), Shuts.Q(0.0), Shuts.Q(1.0), StayOpen.Q(0.0), StayOpen.Q(1.0));
		}
		// The gates: the lead first (or, shot down before it, the one at the head of the box in his place), none
		// before him; the box's doors open together (within a second of each other) and full open before her first
		// bomb; and (a bay's) start to shut only once her last bomb has gone: with the row on, not before StickSteady
		// after it, and shut within BayShutS more.
		const bool bLeadFirst = Dropped == 0 || (B.First == B.LeadThen && Before == 0);
		const bool bTogether = Opened == 0 || (LastOpen - FirstOpen <= 1.0 && FullBefore.Q(0.0) >= 0.0);
		const double Hold = bRow ? Show.StickSteady : 0.0;
		const bool bShutAfter = ShutAfter.N() == 0 || (ShutAfter.Q(0.0) >= Hold - 0.05 && ShutAfter.Q(1.0) <= Hold + 0.1 && Shuts.Q(1.0) <= Show.BayShutS + 0.1);
		std::printf("    %s: the bomber at the head of the box drops first, none before him\n", bLeadFirst ? "pass" : "FAIL");
		if (Opened > 0)
		{
			std::printf("    %s: the box's doors open together, within a second of each other, and full open before her first bomb\n", bTogether ? "pass" : "FAIL");
			std::printf("    %s: her doors start to shut %.1f air s after her last bomb (%.2f to %.2f) and are shut within %.1f more\n", bShutAfter ? "pass" : "FAIL", Hold,
				ShutAfter.Q(0.0), ShutAfter.Q(1.0), Show.BayShutS);
		}
		Failed += (bLeadFirst ? 0 : 1) + (bTogether ? 0 : 1) + (bShutAfter ? 0 : 1);
	}
	std::printf("  the bombs: nose down %.1f degrees as they leave (her own nose %.1f up), %.1f a second into the fall, %.1f at 3 s, %.1f at 6 s (the middles of %zu, %zu, %zu, %zu)\n",
		PitchAt[0].Q(0.5), Carried.Q(0.5), PitchAt[1].Q(0.5), PitchAt[2].Q(0.5), PitchAt[3].Q(0.5), PitchAt[0].N(), PitchAt[1].N(), PitchAt[2].N(), PitchAt[3].N());
	const bool bLevel = PitchAt[0].N() == 0 || std::fabs(PitchAt[0].Q(0.5) + Carried.Q(0.5)) <= 3.0;
	const bool bNoseDown = PitchAt[3].N() == 0 || (PitchAt[3].Q(0.5) > PitchAt[2].Q(0.5) && PitchAt[2].Q(0.5) > PitchAt[1].Q(0.5));
	std::printf("  %s: the bombs leave level with her (within 3 degrees) and their noses go down as they fall\n", bLevel && bNoseDown ? "pass" : "FAIL");
	Failed += bLevel && bNoseDown ? 0 : 1;
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
