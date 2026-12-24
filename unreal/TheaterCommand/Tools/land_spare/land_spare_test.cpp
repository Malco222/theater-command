// The cloud test of the men's spared work (the speed switch tc.Speed.SpareMen: LandMen::Crowd::SetSpare). A recorded
// battle is played by two crowds at once, one as before and one sparing, over ground that slopes, with holes torn in it
// as the battle goes: every man must be the same to the bit in both, every frame: where he stands, his bones on the
// field, his skin, his muzzle, his helmet, and the crowd's events. And the sparing crowd must have asked the ground far
// less. A third crowd spares but is never told that the ground was torn: it must come out different, or this test
// could not catch a hole forgotten.
// Usage: land_spare_test <soldiers folder> <armies.json> <recording.json> [battle seconds played, default 45] [from, default 0]
#include "Battle/LandMen.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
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

	/** A hole torn in the test's ground: a bowl, Deep at its middle, out to Out metres. */
	struct Pit
	{
		double X = 0.0, Y = 0.0, Out = 2.0, Deep = 0.6;
	};

	/** The test's ground: long swells and short ones, so that it slopes everywhere, less the holes torn so far. */
	struct Land
	{
		std::vector<Pit> Pits;
		double Height(double X, double Y) const
		{
			double Z = 3.0 * std::sin(X * 0.011) * std::cos(Y * 0.013) + 0.35 * std::sin(X * 0.21 + Y * 0.17);
			for (const Pit& P : Pits)
			{
				const double D2 = (X - P.X) * (X - P.X) + (Y - P.Y) * (Y - P.Y);
				if (D2 < P.Out * P.Out) Z -= P.Deep * (1.0 - D2 / (P.Out * P.Out));
			}
			return Z;
		}
		LandMen::Ground At(double X, double Y) const
		{
			LandMen::Ground G;
			G.Height = static_cast<float>(Height(X, Y));
			constexpr double E = 0.2;
			const double DX = (Height(X + E, Y) - Height(X - E, Y)) / (2.0 * E), DY = (Height(X, Y + E) - Height(X, Y - E)) / (2.0 * E);
			const double L = std::sqrt(DX * DX + DY * DY + 1.0);
			G.Normal = LandMen::Vec3{ static_cast<float>(-DX / L), static_cast<float>(-DY / L), static_cast<float>(1.0 / L) };
			return G;
		}
	};

	/** One crowd of the test, and how often its ground was asked (whole, and for its height alone). */
	struct Side
	{
		LandMen::Crowd Men;
		std::shared_ptr<Land> Under = std::make_shared<Land>();
		std::shared_ptr<std::atomic<long long>> Whole = std::make_shared<std::atomic<long long>>(0), Heights = std::make_shared<std::atomic<long long>>(0);
		uint64_t GroundNo = 0;
	};

	bool SameBytes(const void* A, const void* B, size_t N) { return std::memcmp(A, B, N) == 0; }
	bool SameVec(const LandMen::Vec3& A, const LandMen::Vec3& B) { return SameBytes(&A, &B, sizeof(LandMen::Vec3)); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("usage: land_spare_test <soldiers folder> <armies.json> <recording.json> [battle seconds played] [from]\n");
		return 2;
	}
	const std::string Folder = Argv[1];
	const double Long = Argc > 4 ? std::atof(Argv[4]) : 45.0, From = Argc > 5 ? std::atof(Argv[5]) : 0.0;
	std::string Armies, Recording, Bank, Error;
	if (!ReadFile(Argv[2], Armies) || !ReadFile(Argv[3], Recording))
	{
		std::printf("FAIL cannot read armies.json or the recording\n");
		return 2;
	}
	const bool bBank = ReadFile(Folder + "/pose_bank.json", Bank);

	// ---- The three crowds, made alike: every soldier file, dressed where its dressed file is there, its gore twin, the
	// pose bank, far men posed in their turn: all the ways a man's bones are made.
	std::vector<std::string> Names;
	for (const auto& E : std::filesystem::directory_iterator(Folder))
	{
		const std::string N = E.path().filename().string();
		if (N.rfind("soldier_", 0) == 0 && N.find("_gore") == std::string::npos && N.size() > 5 && N.substr(N.size() - 5) == ".json") Names.push_back(N.substr(8, N.size() - 13));
	}
	std::sort(Names.begin(), Names.end());
	Side Before, Spare, Untold;
	int Dressed = 0, Twins = 0;
	for (Side* S : { &Before, &Spare, &Untold })
	{
		LandMen::Crowd& C = S->Men;
		if (!C.ReadArmies(Armies, Error))
		{
			std::printf("FAIL armies.json: %s\n", Error.c_str());
			return 1;
		}
		for (const std::string& N : Names)
		{
			std::string Text, Cloth, Gore;
			auto One = std::make_shared<LandMen::Soldier>();
			if (!ReadFile(Folder + "/soldier_" + N + ".json", Text) || !One->Load(Text, Error))
			{
				Check(false, N + ": " + Error);
				continue;
			}
			// (every other dressed file dressed, so that both the dressed men and the banked ones are played)
			if (ReadFile(Folder + "/Cloth/soldier_" + N + ".json", Cloth) && (&N - Names.data()) % 2 == 0 && One->Dress(Cloth, Error)) Dressed += S == &Before ? 1 : 0;
			C.AddSoldier(N, One);
			LandMen::Soldier Twin;
			if (ReadFile(Folder + "/soldier_" + N + "_gore.json", Gore) && Twin.Load(Gore, Error) && C.AddGore(N, Twin, Error)) Twins += S == &Before ? 1 : 0;
		}
		C.SetGore(true);
		C.SetCloth(Dressed > 0);
		C.SetLeaveWalk(true);
		C.SetRunStyles(true);
		if (bBank && !C.ReadPoseBank(Bank, Error)) Check(false, "pose_bank.json: " + Error);
		const std::shared_ptr<Land> Under = S->Under;
		const auto Whole = S->Whole;
		if (!C.Build(Recording, [Under, Whole](double X, double Y) { ++*Whole; return Under->At(X, Y); }, Error))
		{
			std::printf("FAIL the men: %s\n", Error.c_str());
			return 1;
		}
		C.SetThrift(true);
		C.SetLevels(9.0, 80.0);
		if (C.PoseBankOn()) C.SetPoseBankMid(true);
		if (S != &Before)
		{
			const auto Heights = S->Heights;
			C.SetSpare(true, [Under, Heights](double X, double Y) { ++*Heights; return static_cast<float>(Under->Height(X, Y)); });
		}
	}
	// (the sparing crowd stepped over the cores as the game steps it, the one as before on one: the same men all the same)
	Spare.Men.SetRun([](int Count, const std::function<void(int)>& Job)
	{
		std::vector<std::thread> Runs;
		for (int K = 1; K < Count; ++K) Runs.emplace_back([&Job, K] { Job(K); });
		Job(0);
		for (std::thread& R : Runs) R.join();
	});
	const int N = Before.Men.Count();
	Check(N > 0 && Spare.Men.Count() == N && Untold.Men.Count() == N, "the crowds are not of a size");
	std::printf("land_spare: %d men, %d dressed files, %d gore twins, the pose bank %s\n", N, Dressed, Twins, Before.Men.PoseBankOn() ? "on" : "off");

	// ---- The battle, a frame at a time.
	std::vector<float> AtA(1 << 20), FaA(1 << 20), AtB(1 << 20), FaB(1 << 20);
	std::vector<double> StoodX(static_cast<size_t>(N), 1e30), StoodY(static_cast<size_t>(N), 1e30);
	std::vector<int> Stood(static_cast<size_t>(N), 0);
	long long Frames = 0, Skins = 0, Bones = 0, Events = 0, Lying = 0, Relaid = 0, UntoldOff = 0, Levels[3] = { 0, 0, 0 };
	int PitsDug = 0;
	double NextPit = From + 4.0;
	// (up to where the play starts, a quarter of a battle second at a time, nothing compared)
	for (double T = 0.0; T < From; T += 0.25)
	{
		for (Side* S : { &Before, &Spare, &Untold }) S->Men.Update(T);
	}
	const double Step = 1.0 / 18.0; // (36 frames a second at the battle's usual half of life's pace)
	for (double T = From; T < From + Long; T += Step, ++Frames)
	{
		// (the eye goes round one man after another, close by him and far off by turns, so men change level)
		const double Turn = T * 0.05, Far = 4.0 + 250.0 * (0.5 - 0.5 * std::cos((T - From) * 0.5));
		double Mx = 0.0, My = 0.0, Mz = 0.0;
		float Mf = 0.f;
		Before.Men.PlaceAsPosed(static_cast<int>(Frames % N), Mx, My, Mz, Mf);
		for (Side* S : { &Before, &Spare, &Untold })
		{
			S->Men.SetEye(Mx + Far * std::cos(Turn), My + Far * std::sin(Turn), Mz + 3.0 + Far * 0.3, 1.0);
			S->Men.SetGroundNo(S->GroundNo);
			S->Men.Update(T);
		}
		LandMen::Crowd& A = Before.Men;
		LandMen::Crowd& B = Spare.Men;
		// The events, in their order.
		const std::vector<LandMen::Event>& Ea = A.Events();
		const std::vector<LandMen::Event>& Eb = B.Events();
		Check(Ea.size() == Eb.size(), "the events are not as many");
		for (size_t K = 0; K < std::min(Ea.size(), Eb.size()); ++K)
		{
			const LandMen::Event& X = Ea[K];
			const LandMen::Event& Y = Eb[K];
			Check(X.T == Y.T && X.Man == Y.Man && X.Fx == Y.Fx && X.Cue == Y.Cue && X.Army == Y.Army && X.Gun == Y.Gun && X.Round == Y.Round
				&& SameVec(X.At, Y.At) && SameVec(X.Dir, Y.Dir), "an event differs: " + X.Fx + " at " + std::to_string(X.T));
			++Events;
		}
		// Every man.
		bool bUntoldSame = true;
		for (int M = 0; M < N; ++M)
		{
			const size_t Mi = static_cast<size_t>(M);
			const bool bShown = A.Visible(M);
			Check(bShown == B.Visible(M) && A.Fade(M) == B.Fade(M) && A.Frozen(M) == B.Frozen(M) && A.IsFalling(M) == B.IsFalling(M)
				&& A.LodOf(M) == B.LodOf(M) && A.Stamp(M) == B.Stamp(M) && A.SeenDistance(M) == B.SeenDistance(M), "a man's state differs");
			if (!bShown) continue;
			Check(SameBytes(&A.WorldFrame(M), &B.WorldFrame(M), sizeof(LandMen::Xform)), "a man stands otherwise on the field at " + std::to_string(T));
			bUntoldSame = bUntoldSame && SameBytes(&A.WorldFrame(M), &Untold.Men.WorldFrame(M), sizeof(LandMen::Xform));
			double Xa = 0.0, Ya = 0.0, Za = 0.0, Xb = 0.0, Yb = 0.0, Zb = 0.0;
			float Fa = 0.f, Fb = 0.f;
			A.PlaceAsPosed(M, Xa, Ya, Za, Fa);
			B.PlaceAsPosed(M, Xb, Yb, Zb, Fb);
			Check(Xa == Xb && Ya == Yb && Za == Zb && Fa == Fb, "a man's place as posed differs");
			Stood[Mi] = Xa == StoodX[Mi] && Ya == StoodY[Mi] && !A.Frozen(M) ? Stood[Mi] + 1 : 0;
			StoodX[Mi] = Xa;
			StoodY[Mi] = Ya;
			++Levels[A.LodOf(M)];
			Lying += A.Frozen(M) ? 1 : 0;
			const LandMen::Soldier* Sol = A.SoldierOf(M);
			const size_t NB = Sol ? Sol->Bones.size() : 0;
			// (one bone of every man asked alone, as the camera's questions ask his head and chest)
			if (NB > 0)
			{
				const int Bone = static_cast<int>((Mi + static_cast<size_t>(Frames)) % NB);
				const LandMen::Xform One = B.BoneFrame(M, Bone);
				Check(SameBytes(&A.FramesOf(M)[Bone], &One, sizeof(LandMen::Xform)), "one bone asked alone differs");
			}
			// (and of some men each frame all of it: his place from the ground, his muzzle, his helmet, his bones, his skin)
			if ((M + Frames) % 5 == 0)
			{
				A.PlaceOf(M, Xa, Ya, Za, Fa);
				B.PlaceOf(M, Xb, Yb, Zb, Fb);
				Check(Za == Zb, "the ground under a man differs");
				LandMen::Vec3 Pa, Da, Pb, Db;
				const bool bMa = A.Muzzle(M, Pa, Da), bMb = B.Muzzle(M, Pb, Db);
				Check(bMa == bMb && (!bMa || (SameVec(Pa, Pb) && SameVec(Da, Db))), "a muzzle differs");
				LandMen::Xform Ha, Hb;
				const bool bHa = A.HelmetFrame(M, Ha), bHb = B.HelmetFrame(M, Hb);
				Check(bHa == bHb && (!bHa || SameBytes(&Ha, &Hb, sizeof(Ha))), "a helmet differs");
			}
			if ((M + Frames) % 7 == 0 && NB > 0)
			{
				Check(SameBytes(A.FramesOf(M), B.FramesOf(M), sizeof(LandMen::Xform) * NB), "a man's bones on the field differ at " + std::to_string(T));
				++Bones;
			}
			const bool bNear = A.LodOf(M) != LandMen::Far;
			if ((M + Frames) % (A.Frozen(M) || bNear ? 3 : 41) == 0)
			{
				const LandMen::Lod L = A.LodOf(M);
				const int Pa = A.Skin(M, L, AtA.data(), FaA.data()), Pb = B.Skin(M, L, AtB.data(), FaB.data());
				Check(Pa == Pb && SameBytes(AtA.data(), AtB.data(), sizeof(float) * 3 * static_cast<size_t>(Pa))
					&& SameBytes(FaA.data(), FaB.data(), sizeof(float) * 3 * static_cast<size_t>(Pa)), "a man's skin differs at " + std::to_string(T));
				++Skins;
			}
		}
		UntoldOff += bUntoldSame ? 0 : 1;
		// A hole torn under a man who has stood still a while (so the ground kept for him is the old one), and the dead
		// near it laid again: both crowds told, the third not.
		if (T >= NextPit)
		{
			int Under = -1;
			// (every other one under a dead man instead, where one lies, so the dead are laid again in it)
			const bool bDead = PitsDug % 2 == 1;
			for (int Pass = 0; Pass < 2 && Under < 0; ++Pass)
			{
				for (int M = 0; M < N && Under < 0; ++M)
				{
					const int K = static_cast<int>((static_cast<size_t>(M) + static_cast<size_t>(Frames) * 7919u) % static_cast<size_t>(N));
					if (!A.Visible(K) || A.IsRider(K)) continue;
					if (bDead && Pass == 0 ? A.Frozen(K) : Stood[static_cast<size_t>(K)] > 20) Under = K;
				}
			}
			if (Under >= 0)
			{
				Pit P;
				double Ux = 0.0, Uy = 0.0, Uz = 0.0;
				float Uf = 0.f;
				A.PlaceAsPosed(Under, Ux, Uy, Uz, Uf);
				P.X = Ux + 0.3;
				P.Y = Uy - 0.2;
				P.Out = 2.0 + (PitsDug % 3);
				for (Side* S : { &Before, &Spare, &Untold }) S->Under->Pits.push_back(P);
				++Before.GroundNo;
				++Spare.GroundNo;
				const int La = A.Unsettle(P.X, P.Y, P.Out), Lb = B.Unsettle(P.X, P.Y, P.Out);
				Untold.Men.Unsettle(P.X, P.Y, P.Out);
				Check(La == Lb, "the dead laid again are not as many");
				Relaid += La;
				++PitsDug;
				NextPit = T + 4.0;
			}
		}
	}
	const long long WholeA = *Before.Whole, WholeB = *Spare.Whole, HeightsB = *Spare.Heights;
	std::printf("land_spare: %lld frames, %lld events, %lld bone sets and %lld skins compared; men seen near %lld, mid %lld, far %lld, lying dead %lld\n",
		Frames, Events, Bones, Skins, Levels[0], Levels[1], Levels[2], Lying);
	std::printf("land_spare: %d holes torn under men, %lld dead laid again; the ground asked whole %lld times as before, %lld sparing and %lld more for its height alone\n",
		PitsDug, Relaid, WholeA, WholeB, HeightsB);
	Check(Events > 0 && Skins > 0 && Bones > 0, "the battle did not show events, skins and bones");
	Check(Levels[0] > 0 && Levels[1] > 0 && Levels[2] > 0, "men were not seen at every level");
	Check(Lying > 0 && Relaid > 0, "no dead lay on the field, or none were laid again in a hole");
	Check(PitsDug >= 3, "fewer than three holes were torn");
	// (asked whole five times its height on the drawn field: counted as that here)
	Check((WholeB * 5 + HeightsB) * 2 < WholeA * 5, "the sparing crowd did not ask the ground less than half as much");
	Check(UntoldOff > 0, "a crowd never told of the torn ground came out the same: the test cannot see a hole forgotten");
	if (Failures > 0)
	{
		std::printf("land_spare: FAILED (%d)\n", Failures);
		return 1;
	}
	std::printf("land_spare: OK: the sparing men are the men as before, to the bit\n");
	return 0;
}
