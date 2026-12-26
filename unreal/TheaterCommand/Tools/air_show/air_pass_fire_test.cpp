// Fighters fire on every pass (release 2, 26 December 2026; the Battle rules card's "Fighters fire on every pass", row
// flyPassFire, AirShow::Show::SetPassFire; AIR-SCENE.md item 220). The owner, 11 December: "the fighters fly around aimlessly and
// don't have direct aggressive strafing runs at the bombers"; 26 December: "make it more realistic, and dramatic battles".
//
// Fighters flew their passes in to a hundred metres of a bomber, their sights on her, and turned away without a round: over
// London in half of them. One marked to go down, so that no gun fires by it as it does, kept the mark for the rest of the battle
// where another went down for it, and nobody fired by it again; a squadron the battle held in a fight with nothing left to deal
// had no leave to fire; and some ran out of time half a kilometre short of her. This flies raids with every row as shipped, the
// row off and on, and holds, with it on:
//
// - of the passes that come inside 450 m of a level bomber with the nose on her and rounds left, all but a few fire;
// - as many aircraft fall as with it off (the battle's count is the battle's), and of the hits it counts at least as many are
//   seen struck by a burst, but for chance;
// - no more fighters are flown through a bomber, pass for pass, but for chance;
// - two shows of the same dice, one never told of the row and one told it is off, are the same in every aircraft and effect.
//
//   air_pass_fire_test [--source <Source/TheaterCommand>] <recording.json> ...     the checks
//   air_pass_fire_test --table <recording.json> ...                                the figures, no checks

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		return true;
	}

	bool Read(const std::string& Path, AirFeed::Recording& Rec)
	{
		std::string Text, Error;
		return ReadText(Path, Text) && AirFeed::ReadRecording(Text, Rec, Error);
	}

	std::string NameOf(const std::string& Path)
	{
		const size_t Cut = Path.rfind('/');
		std::string Name = Cut == std::string::npos ? Path : Path.substr(Cut + 1);
		if (Name.size() > 5) Name.resize(Name.size() - 5);
		return Name;
	}

	enum class RowAs { Untold, Off, On };

	struct Flown
	{
		int Passes = 0;        // passes at a level bomber that came inside 450 m of her with the nose on her and rounds left
		int Silent = 0;        // those that never fired
		int Through = 0;       // a fighter's middle within a third of the two spans of a bomber's
		int Runs = 0;          // every pass at one
		double Fired = 0.0;    // air seconds of fighters' fire on bombers
		double Quiet = 0.0;    // the longest a raid flew with a fighter group in its fight with a box and no gun firing at all, air seconds
		int Owed = 0;          // models of losses told too shortly before a recording broke off for every one to have been seen
		AirShow::Checks Is;
		uint64_t Digest = 14695981039346656037ull;
	};

	void Mix(uint64_t& Into, double V)
	{
		unsigned char Bytes[sizeof V];
		std::memcpy(Bytes, &V, sizeof V);
		for (const unsigned char B : Bytes) Into = (Into ^ B) * 1099511628211ull;
	}

	struct Pass
	{
		bool bOn = false, bSighted = false, bFired = false;
		int Target = -1;
	};

	/** The raid flown as the game ships it, but for the row. */
	Flown Fly(const AirFeed::Recording& Rec, RowAs Row, double Fps = 40.0)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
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
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		Show.SetCrashes(true);
		if (Row != RowAs::Untold) Show.SetPassFire(Row == RowAs::On);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T, Was = Show.AirNow(), Still = 0.0;
		const double End = Rec.Views.back().Head.T;
		std::map<double, double> AirAt; // (by the battle's clock)
		std::map<int, Pass> Flying;
		std::map<int, double> FirstSeen;
		std::map<std::pair<int, int>, double> ThroughAt;
		auto Close = [&](Pass& P)
		{
			if (P.bOn)
			{
				Out.Runs++;
				if (P.bSighted)
				{
					Out.Passes++;
					if (!P.bFired) Out.Silent++;
				}
			}
			P = Pass();
		};
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / Fps);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			const double Air = Show.AirNow(), Dt = Air - Was;
			Was = Air;
			AirAt[T] = Air;
			const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
			std::map<int, const AirShow::PlaneOut*> ByKey;
			for (const AirShow::PlaneOut& P : Planes)
			{
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.bFiring ? 1.0 : 0.0, static_cast<double>(P.Target) }) Mix(Out.Digest, V);
				ByKey[P.Key] = &P;
				if (P.bShown) FirstSeen.emplace(P.Key, Air);
			}
			bool bGuns = false;
			for (const AirShow::Fx& E : Show.Effects)
			{
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Aim.X, E.Aim.Y, E.Aim.Z, E.Tof, static_cast<double>(E.Id) }) Mix(Out.Digest, V);
				bGuns = bGuns || E.Kind == AirShow::FxKind::Gun;
			}
			Show.Effects.clear();
			bool bFight = false;
			for (const auto& [Id, G] : Show.Groups())
			{
				const auto E = Show.Groups().find(G.Engaged);
				bFight = bFight || (G.bFighter && G.Doing == AirShow::Act::Fight && E != Show.Groups().end() && !E->second.bFighter);
			}
			Still = bFight && !bGuns ? Still + Dt : 0.0;
			Out.Quiet = std::max(Out.Quiet, Still);
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (!P.bFighter) continue;
				Pass& Mine = Flying[P.Key];
				const auto Tg = ByKey.find(P.Target);
				const auto G = Show.Groups().find(P.Group);
				const bool bPass = P.bShown && !P.bFalling && P.Task == "attacking" && Tg != ByKey.end() && !Tg->second->bFighter && Tg->second->Side != P.Side
					&& Show.HitRunAt(Tg->second->Group) && G != Show.Groups().end();
				if (!bPass)
				{
					Close(Mine);
					continue;
				}
				Mine.bOn = true;
				Mine.Target = P.Target;
				if (P.bFiring)
				{
					Mine.bFired = true;
					Out.Fired += Dt;
				}
				const AirShow::PlaneOut& B = *Tg->second;
				const double Rad = 3.14159265358979 / 180.0;
				auto Way = [Rad](const AirShow::PlaneOut& Q) { return AirShow::Vec(std::sin(Q.Heading * Rad) * std::cos(Q.Pitch * Rad), std::cos(Q.Heading * Rad) * std::cos(Q.Pitch * Rad), std::sin(Q.Pitch * Rad)); };
				const AirShow::Vec To = B.At + Way(B) * (B.Speed * (B.At - P.At).Length() / 800.0) - P.At;
				const double Off = (B.At - P.At).Length();
				// (a third of the group's rounds left: from there its pilots' guns run dry one by one, each by his own share)
				if (Off < 450.0 && Off > 130.0 && G->second.Ammo > 0.36 && Way(P).Dot(To) > std::cos(8.0 * Rad) * To.Length()) Mine.bSighted = true;
				if (Off < (P.Span + B.Span) / 3.0 && Air - FirstSeen[P.Key] > 8.0 && Air - FirstSeen[B.Key] > 8.0)
				{
					double& At = ThroughAt.emplace(std::make_pair(P.Key, B.Key), -1e9).first->second;
					if (Air - At > 3.0) Out.Through++;
					At = Air;
				}
			}
		}
		for (auto& Each : Flying) Close(Each.second);
		Out.Is = Show.Checked();
		// (a loss is shown once a burst has struck her, up to 24 air seconds after it is told, one struck by another going
		// down as the two meet; at the battle's end at once. Some recordings break off in the middle of a fight)
		bool bEnded = false;
		for (const AirFeed::Frame& F : Rec.Views)
			for (const AirShow::Event& E : F.Events)
			{
				bEnded = bEnded || E.What == "end";
				if (E.What != "air:lost" || E.Models <= 0) continue;
				const auto At = AirAt.lower_bound(E.T);
				if (At == AirAt.end() || Was - At->second < (E.How == "struck" ? 82.0 : 26.0)) Out.Owed += E.Models;
			}
		if (bEnded) Out.Owed = 0;
		return Out;
	}

	int Count(const std::string& In, const std::string& What)
	{
		int N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Root)
	{
		std::printf("the row, as the game reads it\n");
		std::string Rules, Ship, Scene, Core, Passes;
		const bool bRead = ReadText(Root + "/Battle/LandLive.cpp", Rules) && ReadText(Root + "/Release2Ship.cpp", Ship) && ReadText(Root + "/Battle/AirBattle.cpp", Scene)
			&& ReadText(Root + "/Battle/AirShow.cpp", Core) && ReadText(Root + "/Battle/AirShowHitRun.inl", Passes);
		Check(bRead, "the sources read", Root);
		if (!bRead) return;
		Check(Count(Rules, "{ TEXT(\"flyPassFire\"), TEXT(\"Fighters fire on every pass\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoPassFire\"), false, TEXT(\"TheaterAirPassFire\") }") == 1
			&& Count(Ship, "TEXT(\"flyPassFire\"), EKind::LandRule") == 1, "the row flyPassFire on the card, off there, and in the ship list", "");
		Check(Count(Scene, "return FLandLive::RuleNow(TEXT(\"flyPassFire\"));") == 1 && Count(Scene, "Show.SetPassFire(PassFireOn());") == 1 && Count(Scene, "PassFireRead(S.Show);") >= 1, "read by the air battle as it opens", "");
		// (every line of it asks the row: off, nothing of it runs)
		Check(Count(Core, "bPassFire") == 3 && Count(Core, "if (!bPassFire) return;") == 1 && Count(Core, "Spared(") == 3 && Count(Core, "if (!bPassFire || bFlownOn || !(C.Step == Phase::Run || C.Step == Phase::Break)") == 1 && Count(Core, "if (!bMay && bPassFire && !bFlownOn && !C.bDry") == 1 && Count(Core, "FliesOut(") == 3
			&& Count(Passes, "!(bPassFire && Closing > 40.0 && C.StepT < 34.0)") == 1 && Count(Passes, "bPassFire") == 1, "every line of it behind the row", "");
	}

	void Row(const std::string& Name, const char* As, const Flown& F)
	{
		std::printf("%-46s %-3s %4d passes, %4d with her in his sights, %3d of them silent; %5.0f s of fire on bombers; longest quiet in a fight %4.0f air s; falls %d; hits %d, %d seen struck by a burst; gunners' bursts %d; through a bomber %d\n",
			Name.c_str(), As, F.Runs, F.Passes, F.Silent, F.Fired, F.Quiet, F.Is.Falls, F.Is.HitsToGuns, F.Is.HitsStruck, F.Is.GunnerBursts, F.Through);
		std::fflush(stdout);
	}
}

int main(int Argc, char** Argv)
{
	int K = 1;
	const bool bTable = Argc > 1 && std::string(Argv[1]) == "--table";
	if (bTable) ++K;
	if (Argc > K + 1 && std::string(Argv[K]) == "--source")
	{
		Source(Argv[K + 1]);
		K += 2;
	}
	else if (K >= Argc)
	{
		std::fprintf(stderr, "usage: air_pass_fire_test [--source <dir>] <recording.json> ...\n       air_pass_fire_test --table <recording.json> ...\n");
		return 2;
	}
	const std::vector<std::string> Paths(Argv + std::min(K, Argc), Argv + Argc);
	struct Raid
	{
		bool bRead = false;
		Flown Off, On, Untold;
	};
	std::vector<Raid> Raids(Paths.size());
	// (four at a time, each its own show; the first and the last are flown once more by a show never told of the row)
	std::atomic<size_t> Next{ 0 };
	auto Work = [&]()
	{
		for (size_t R = Next++; R < Paths.size(); R = Next++)
		{
			AirFeed::Recording Rec;
			Raids[R].bRead = Read(Paths[R], Rec);
			if (!Raids[R].bRead) continue;
			Raids[R].Off = Fly(Rec, RowAs::Off);
			Raids[R].On = Fly(Rec, RowAs::On);
			if (!bTable && (R == 0 || R + 1 == Paths.size())) Raids[R].Untold = Fly(Rec, RowAs::Untold);
		}
	};
	std::vector<std::thread> Hands;
	for (int H = 0; H < 4; ++H) Hands.emplace_back(Work);
	for (std::thread& H : Hands) H.join();
	Flown Off, On; // (all of them together)
	auto Add = [](Flown& To, const Flown& F)
	{
		To.Passes += F.Passes;
		To.Silent += F.Silent;
		To.Runs += F.Runs;
		To.Through += F.Through;
		To.Fired += F.Fired;
		To.Quiet = std::max(To.Quiet, F.Quiet);
		To.Is.Falls += F.Is.Falls;
		To.Is.HitsToGuns += F.Is.HitsToGuns;
		To.Is.HitsStruck += F.Is.HitsStruck;
		To.Is.GunnerBursts += F.Is.GunnerBursts;
	};
	for (size_t R = 0; R < Paths.size(); ++R)
	{
		const std::string Name = NameOf(Paths[R]);
		if (!Raids[R].bRead)
		{
			Check(false, Name + " read", Paths[R]);
			continue;
		}
		const Flown &A = Raids[R].Off, &B = Raids[R].On;
		Row(Name, "off", A);
		Row(Name, "on", B);
		Add(Off, A);
		Add(On, B);
		if (bTable) continue;
		Check(B.Silent * 8 <= B.Passes + 8, "a pass with a bomber in his sights and rounds left fires", std::to_string(B.Silent) + " of " + std::to_string(B.Passes) + " silent (at most one in eight, and one; off " + std::to_string(A.Silent) + " of " + std::to_string(A.Passes) + ")");
		Check(std::abs(B.Is.Falls - A.Is.Falls) <= B.Owed && B.Is.HitsToGuns == A.Is.HitsToGuns, "as many fall, and the battle counts the same hits", std::to_string(B.Is.Falls) + " and " + std::to_string(B.Is.HitsToGuns) + ", and " + std::to_string(A.Is.Falls) + " and " + std::to_string(A.Is.HitsToGuns) + " with the row off"
			+ (B.Owed > 0 ? " (it breaks off in the fight, " + std::to_string(B.Owed) + " told in its last seconds)" : ""));
		if (Raids[R].Untold.Runs > 0)
			Check(Raids[R].Untold.Digest == A.Digest, "with the row off, every aircraft and effect as if there were none", Raids[R].Untold.Digest == A.Digest ? "the same, frame for frame" : "not the same");
	}
	if (Paths.size() > 1)
	{
		Row("all of them", "off", Off);
		Row("all of them", "on", On);
	}
	if (!bTable && Paths.size() > 4)
	{
		Check(On.Silent * 100 <= On.Passes * 6, "over all of them hardly one in twenty is silent", std::to_string(On.Silent) + " of " + std::to_string(On.Passes) + " (off " + std::to_string(Off.Silent) + " of " + std::to_string(Off.Passes) + ")");
		Check(Off.Silent * 100 >= Off.Passes * 10, "the fault is there to be seen with the row off", std::to_string(Off.Silent) + " of " + std::to_string(Off.Passes) + " silent");
		Check(On.Is.HitsStruck * 20 >= Off.Is.HitsStruck * 19, "as many of the battle's hits are seen struck by a burst, but for chance", std::to_string(On.Is.HitsStruck) + ", and " + std::to_string(Off.Is.HitsStruck));
		Check(static_cast<double>(On.Through) / std::max(1, On.Runs) <= static_cast<double>(Off.Through) / std::max(1, Off.Runs) + 0.02, "no more flown through a bomber, pass for pass, but for chance",
			std::to_string(On.Through) + " in " + std::to_string(On.Runs) + " (" + std::to_string(Off.Through) + " in " + std::to_string(Off.Runs) + " off)");
	}
	if (!bTable) std::printf("%s\n", Bad == 0 ? "ALL CHECKS PASSED" : "FAILED");
	return Bad == 0 ? 0 : 1;
}
