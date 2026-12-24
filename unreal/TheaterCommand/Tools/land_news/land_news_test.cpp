// The cloud test of a live land battle's news shared over the cores (the speed switch tc.Speed.NewsCores). A battle
// fought live comes to the 3D game in pieces (src/battle/land/live.ts), and each piece has three readers: the recording
// (LandFeed::AppendDelta, and the replay that is grown from it), the men (LandMen::Crowd::Extend) and the vehicles
// (LandKit::Battle::Extend), which works every vehicle on the move out again from a little before the news. Here the same
// battle is grown twice, as before (one reader after another, one vehicle after another) and as the game does it with the
// switch on (the recording and the men each on a thread of their own while the vehicles are worked out over several), and
// played at the game's pace; the two must be the same to the bit: what each piece added, the recording, every vehicle's
// bodies and running numbers, every man's place, and every event in its order. A piece cut short is given to both ways
// now and then: each reader must refuse it in the same words and be none the worse, whatever the others did meanwhile.
// Usage: land_news_test <Content folder> <folder with header.json and deltas.jsonl> [battle seconds played, default all]
#include "Battle/Fates.h"
#include "Battle/LandFeed.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandPlay.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) return false;
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return true;
	}

	int Failures = 0;
	void Check(bool bOk, const std::string& What)
	{
		if (bOk) return;
		if (++Failures <= 30) std::printf("  FAIL: %s\n", What.c_str());
	}

	double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

	/** The scene's ParallelFor, stood in for: four threads and whoever takes the next job. */
	void Over(int Count, const std::function<void(int)>& Job)
	{
		std::atomic<int> Next{ 0 };
		const auto Work = [&]
		{
			for (int K = Next++; K < Count; K = Next++) Job(K);
		};
		std::vector<std::thread> Hands;
		for (int H = 1; H < std::min(4, Count); ++H) Hands.emplace_back(Work);
		Work();
		for (std::thread& H : Hands) H.join();
	}

	double Hill(double X, double Y) { return 1.5 * std::sin(X / 45.0) * std::cos(Y / 60.0) + 0.6 * std::sin((X + Y) / 23.0); }

	/** One battle as the scene holds it. */
	struct Side
	{
		LandFeed::Recording Rec;
		LandPlay::Replay Play;
		LandMen::Crowd Men;
		LandKit::Battle Armour;
		LandFeed::Grown G;
		std::string RecWhy, MenWhy, ArmourWhy;
		bool bRec = false, bMen = false, bArmour = false;

		void ReadRec(const std::string& Delta, bool bPlain)
		{
			bRec = LandFeed::AppendDelta(Delta, Rec, G, RecWhy, bPlain);
			if (bRec) Play.Extend(G);
		}
	};

	bool SameBytes(const void* A, const void* B, size_t N) { return std::memcmp(A, B, N) == 0; }
	bool SameV3(const LandKit::V3& A, const LandKit::V3& B) { return A.X == B.X && A.Y == B.Y && A.Z == B.Z; }
	bool SamePlace(const LandKit::Place& A, const LandKit::Place& B)
	{
		return SameV3(A.At, B.At) && A.Q.X == B.Q.X && A.Q.Y == B.Q.Y && A.Q.Z == B.Q.Z && A.Q.W == B.Q.W;
	}
	bool SameVehicle(const LandKit::Vehicle& A, const LandKit::Vehicle& B)
	{
		if (A.Bodies().size() != B.Bodies().size()) return false;
		for (size_t K = 0; K < A.Bodies().size(); ++K)
		{
			if (!SamePlace(A.Bodies()[K], B.Bodies()[K])) return false;
		}
		return SamePlace(A.Root, B.Root) && A.FateKey == B.FateKey && A.bBrewUp == B.bBrewUp && A.Died == B.Died && A.BurnFrom == B.BurnFrom
			&& A.BurnUntil == B.BurnUntil && A.Now == B.Now && A.Heading == B.Heading && A.Pitch == B.Pitch && A.Roll == B.Roll && SameV3(A.Velocity, B.Velocity)
			&& A.Speed == B.Speed && A.bMoving == B.bMoving && A.Load == B.Load && A.EngineCue == B.EngineCue && A.RunLeft == B.RunLeft && A.RunRight == B.RunRight
			&& A.TurretDeg == B.TurretDeg && A.GunDeg == B.GunDeg && A.TraverseDeg == B.TraverseDeg && A.SteerDeg == B.SteerDeg && A.HatchOpen == B.HatchOpen
			&& A.Recoil == B.Recoil && A.bDead == B.bDead && A.bBurning == B.bBurning && A.Soot == B.Soot && A.Fade == B.Fade && SameV3(A.DustLeft, B.DustLeft)
			&& SameV3(A.DustRight, B.DustRight) && SameV3(A.TreadLeft, B.TreadLeft) && SameV3(A.TreadRight, B.TreadRight) && A.Words().At == B.Words().At
			&& A.Words().Shots == B.Words().Shots && A.Scars().size() == B.Scars().size() && A.SinceShot(A.Now) == B.SinceShot(B.Now) && A.TillShot(A.Now) == B.TillShot(B.Now);
	}
	bool SameEvent(const LandKit::Event& A, const LandKit::Event& B)
	{
		return A.T == B.T && A.Vehicle == B.Vehicle && A.Fx == B.Fx && A.Cue == B.Cue && A.bLoop == B.bLoop && A.Until == B.Until && A.Round == B.Round && A.Weapon == B.Weapon
			&& A.Result == B.Result && A.Face == B.Face && A.Socket == B.Socket && A.Speed == B.Speed && SameV3(A.At, B.At) && SameV3(A.Facing, B.Facing) && A.Key == B.Key;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: land_news_test <Content folder> <folder with header.json and deltas.jsonl> [battle seconds played]\n");
		return 2;
	}
	const std::string Content = Argv[1], Folder = Argv[2];
	const double Long = Argc > 3 ? std::atof(Argv[3]) : 1e9;
	std::string Header, Armies, FatesText, Error;
	if (!ReadFile(Folder + "/header.json", Header) || !ReadFile(Content + "/Data/LandBattles/armies.json", Armies))
	{
		std::printf("FAIL cannot read %s/header.json or armies.json\n", Folder.c_str());
		return 2;
	}
	Fates::Table Table;
	const bool bTable = ReadFile(Content + "/Data/Battle/fates.json", FatesText) && Table.Load(FatesText, Error);
	Check(bTable, "the Fates table read (" + Error + ")");

	// ---- The battle twice, from its header.
	std::vector<std::pair<std::string, std::shared_ptr<LandMen::Soldier>>> Files;
	for (const auto& E : std::filesystem::directory_iterator(Content + "/Models/Soldiers"))
	{
		const std::string N = E.path().filename().string();
		if (N.rfind("soldier_", 0) != 0 || N.find("_gore") != std::string::npos || N.size() < 14 || N.substr(N.size() - 5) != ".json") continue;
		std::string Text;
		auto One = std::make_shared<LandMen::Soldier>();
		if (!ReadFile(E.path().string(), Text) || !One->Load(Text, Error))
		{
			Check(false, N + ": " + Error);
			continue;
		}
		Files.emplace_back(N.substr(8, N.size() - 13), One);
	}
	const LandKit::Battle::ReadFn Read = [&Content](const std::string& File, std::string& Out) { return ReadFile(Content + "/Models/Battle/" + File, Out); };
	const LandKit::GroundFn Under = [](double X, double Y, double& OutZ, LandKit::V3& OutNormal)
	{
		OutZ = Hill(X, Y);
		OutNormal = LandKit::V3(-(Hill(X + 0.2, Y) - Hill(X - 0.2, Y)) / 0.4, -(Hill(X, Y + 0.2) - Hill(X, Y - 0.2)) / 0.4, 1.0).Unit();
	};
	const LandMen::GroundFn UnderMen = [&Under](double X, double Y)
	{
		double Z = 0.0;
		LandKit::V3 Up;
		Under(X, Y, Z, Up);
		LandMen::Ground G;
		G.Height = static_cast<float>(Z);
		G.Normal = LandMen::Vec3{ static_cast<float>(Up.X), static_cast<float>(Up.Y), static_cast<float>(Up.Z) };
		return G;
	};
	Side Before, Shared;
	for (Side* S : { &Before, &Shared })
	{
		if (!LandFeed::ReadRecording(Header, S->Rec, Error))
		{
			std::printf("FAIL the header: %s\n", Error.c_str());
			return 1;
		}
		S->Play.Begin(S->Rec, LandPlay::World());
		S->Men.SetLife(2.0);
		for (const auto& [Name, One] : Files) S->Men.AddSoldier(Name, One);
		S->Armour.Life = 2.0;
		S->Armour.SmoothTanks = 0.4;
		S->Armour.BrewWaitLeast = 5.5;
		S->Armour.BrewWaitMost = 10.0;
		if (!S->Men.ReadArmies(Armies, Error) || !S->Men.Build(Header, UnderMen, Error) || !S->Armour.Load(Header, Read, Under, bTable ? &Table : nullptr, 3911683391ull, Error))
		{
			std::printf("FAIL the men or the vehicles: %s\n", Error.c_str());
			return 1;
		}
		S->Men.SetThrift(true);
		S->Men.SetLevels(9.0, 80.0);
	}
	Shared.Men.SetRun(Over);
	Shared.Armour.SetRun(Over);

	// ---- Piece by piece: as before, and shared out as the scene shares it (ALandBattle::PumpLive).
	const auto GrowBefore = [&Before](const std::string& Delta)
	{
		Before.ReadRec(Delta, true);
		Before.bMen = Before.Men.Extend(Delta, Before.MenWhy);
		Before.bArmour = Before.Armour.Extend(Delta, Before.ArmourWhy);
	};
	const auto GrowShared = [&Shared](const std::string& Delta)
	{
		std::thread Rec([&] { Shared.ReadRec(Delta, true); });
		std::thread Men([&] { Shared.bMen = Shared.Men.Extend(Delta, Shared.MenWhy); });
		Shared.bArmour = Shared.Armour.Extend(Delta, Shared.ArmourWhy);
		Rec.join();
		Men.join();
	};
	std::ifstream In(Folder + "/deltas.jsonl", std::ios::binary);
	std::string Delta;
	double Screen = 0.0, MsBefore = 0.0, MsShared = 0.0, MostBefore = 0.0, MostShared = 0.0;
	long long Pieces = 0, Cut = 0, Frames = 0, Events = 0, MenEvents = 0, Poses = 0, Moving = 0, Knocked = 0;
	const auto SameAnswers = [&](const std::string& When)
	{
		Check(Before.bRec == Shared.bRec && Before.bMen == Shared.bMen && Before.bArmour == Shared.bArmour, "a reader took what it refused before, or the other way " + When);
		Check((Before.bRec || Before.RecWhy == Shared.RecWhy) && (Before.bMen || Before.MenWhy == Shared.MenWhy) && (Before.bArmour || Before.ArmourWhy == Shared.ArmourWhy),
			"a piece refused in other words " + When);
	};
	while (std::getline(In, Delta) && Screen < Long)
	{
		if (Delta.empty()) continue;
		// (now and then the piece first comes cut short: refused by all three, and nothing of it taken)
		if (Pieces % 17 == 5)
		{
			const std::string Short = Delta.substr(0, Delta.size() * static_cast<size_t>(1 + Pieces % 7) / 8);
			GrowBefore(Short);
			GrowShared(Short);
			SameAnswers("of a piece cut short");
			Check(!Shared.bRec && !Shared.bMen && !Shared.bArmour, "a piece cut short was taken");
			++Cut;
		}
		double From = Now();
		GrowBefore(Delta);
		const double Old = Now() - From;
		From = Now();
		GrowShared(Delta);
		const double New = Now() - From;
		MsBefore += Old;
		MsShared += New;
		// (the first pieces lay the whole field out)
		if (Pieces > 4)
		{
			MostBefore = std::max(MostBefore, Old);
			MostShared = std::max(MostShared, New);
		}
		++Pieces;
		const double T = Before.G.T;
		SameAnswers("at " + std::to_string(T));
		Check(Before.bRec && Before.bMen && Before.bArmour, "a sound piece refused at " + std::to_string(T) + ": " + Before.RecWhy + Before.MenWhy + Before.ArmourWhy);
		Check(Before.G == Shared.G, "what a piece added differs at " + std::to_string(T));
		if (Pieces % 25 == 0) Check(Before.Rec == Shared.Rec, "the recording differs at " + std::to_string(T));

		// The screen, a battle second behind the pieces, at four times life and 45 frames a second.
		for (; Screen < std::min(T - 1.0, Long); Screen += 4.0 * 0.5 / 45.0, ++Frames)
		{
			for (Side* S : { &Before, &Shared })
			{
				S->Armour.Events.clear();
				S->Armour.Update(Screen);
				S->Men.SetEye(1200.0 + 300.0 * std::sin(Screen * 0.1), 900.0 + 300.0 * std::cos(Screen * 0.1), 30.0, 1.0);
				S->Men.Update(Screen);
			}
			const std::vector<LandKit::Vehicle>& Va = Before.Armour.Vehicles();
			const std::vector<LandKit::Vehicle>& Vb = Shared.Armour.Vehicles();
			Check(Va.size() == Vb.size(), "not as many vehicles");
			for (size_t V = 0; V < std::min(Va.size(), Vb.size()); ++V)
			{
				Check(SameVehicle(Va[V], Vb[V]), "vehicle " + std::to_string(V) + " differs at " + std::to_string(Screen));
				Moving += Va[V].bMoving ? 1 : 0;
				++Poses;
			}
			const std::vector<LandKit::Event>& Ea = Before.Armour.Events;
			const std::vector<LandKit::Event>& Eb = Shared.Armour.Events;
			Check(Ea.size() == Eb.size(), "not as many vehicles' events at " + std::to_string(Screen));
			for (size_t K = 0; K < std::min(Ea.size(), Eb.size()); ++K) Check(SameEvent(Ea[K], Eb[K]), "a vehicle's event differs: " + Ea[K].Fx + " at " + std::to_string(Ea[K].T));
			Events += static_cast<long long>(Ea.size());
			const std::vector<LandMen::Event>& Ma = Before.Men.Events();
			const std::vector<LandMen::Event>& Mb = Shared.Men.Events();
			Check(Ma.size() == Mb.size(), "not as many men's events at " + std::to_string(Screen));
			for (size_t K = 0; K < std::min(Ma.size(), Mb.size()); ++K) Check(Ma[K].T == Mb[K].T && Ma[K].Man == Mb[K].Man && Ma[K].Fx == Mb[K].Fx && Ma[K].Round == Mb[K].Round, "a man's event differs: " + Ma[K].Fx);
			MenEvents += static_cast<long long>(Ma.size());
			Check(Before.Men.Count() == Shared.Men.Count(), "not as many men");
			for (int M = 0; M < std::min(Before.Men.Count(), Shared.Men.Count()); ++M)
			{
				Check(Before.Men.Visible(M) == Shared.Men.Visible(M) && SameBytes(&Before.Men.WorldFrame(M), &Shared.Men.WorldFrame(M), sizeof(LandMen::Xform)), "a man stands otherwise at " + std::to_string(Screen));
			}
		}
	}
	Check(Before.Rec == Shared.Rec, "the recording differs at the end");
	for (const LandKit::Vehicle& V : Shared.Armour.Vehicles()) Knocked += V.bDead ? 1 : 0;
	Check(Pieces > 0 && Cut > 0 && Moving > 0 && Events > 0 && MenEvents > 0, "nothing much was played: this test held nothing");
	std::printf("%s: %lld pieces and %lld cut short, %lld frames; %zu vehicles (%lld knocked out), %lld poses of them, %lld events; %d men, %lld events\n", Folder.c_str(), Pieces, Cut, Frames,
		Shared.Armour.Vehicles().size(), Knocked, Poses, Events, Shared.Men.Count(), MenEvents);
	std::printf("  a piece: %.2f ms as before, %.2f shared (worst after the first few %.1f and %.1f; threads made anew each time here, which the game does not)\n",
		MsBefore / static_cast<double>(std::max(1LL, Pieces)), MsShared / static_cast<double>(std::max(1LL, Pieces)), MostBefore, MostShared);
	std::printf(Failures ? "land_news: %d FAILED\n" : "land_news: the same both ways\n", Failures);
	return Failures ? 1 : 0;
}
