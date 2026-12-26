// The cloud test of how tanks roll in a land battle. LandKit works every vehicle on the move out again with each piece of
// a live battle's news (LandKit::Vehicle::Work), and a tank's way is blended over a bell of steps. Since 26 December that
// blend is worked out only where it is asked for, from one sine and one cosine a step. Here the same battle is played with
// the blend as it is and as it was (LandKit.cpp's BellByPairs: every pair of steps for itself), and every vehicle's
// bodies, facing, gun, dust and running numbers and every event are laid side by side: the events the same to the bit and
// in the same order, no other number further apart than Tolerance.
// Usage: land_roll_test play <Content folder> <folder with header.json and deltas.jsonl> <near|far|jumps> [battle seconds]
//          writes what the screen would show, frame by frame, to the standard output
//        land_roll_test compare <one's output> <the other's>
// near: the picture a second behind the news; far: ten seconds; jumps: its time leaps ahead now and then, by up to 1.7 s,
// as when a quiet stretch is passed over.
#include "Battle/Fates.h"
#include "Battle/LandJson.h"
#include "Battle/LandKit.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	/** How far a number may be off: metres, parts of a turn, degrees (a thousandth of a millimetre). */
	constexpr double Tolerance = 1e-6;

	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) return false;
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return true;
	}

	double Hill(double X, double Y) { return 1.5 * std::sin(X / 45.0) * std::cos(Y / 60.0) + 0.6 * std::sin((X + Y) / 23.0); }

	/** One frame's numbers (a word goes in as a number made of its letters). */
	struct Sheet
	{
		std::vector<double> Numbers;

		void Add(double V) { Numbers.push_back(V); }
		void Add(const LandKit::V3& V) { Add(V.X); Add(V.Y); Add(V.Z); }
		void Add(const LandKit::Place& P) { Add(P.At); Add(P.Q.X); Add(P.Q.Y); Add(P.Q.Z); Add(P.Q.W); }
		void Add(const std::string& Word)
		{
			uint64_t H = 1469598103934665603ull;
			for (const char C : Word) H = (H ^ static_cast<unsigned char>(C)) * 1099511628211ull;
			Add(static_cast<double>(H >> 12));
		}
		void Add(const LandKit::Vehicle& V)
		{
			Add(V.Root);
			for (const LandKit::Place& B : V.Bodies()) Add(B);
			for (const double D : { V.Heading, V.Pitch, V.Roll, V.Speed, V.RunLeft, V.RunRight, V.TurretDeg, V.GunDeg, V.TraverseDeg, V.SteerDeg, static_cast<double>(V.HatchOpen),
				static_cast<double>(V.Recoil), static_cast<double>(V.Soot), static_cast<double>(V.Fade), V.Load, V.Died, V.BurnFrom, V.BurnUntil, V.SinceShot(V.Now), V.TillShot(V.Now),
				static_cast<double>(V.bMoving), static_cast<double>(V.bDead), static_cast<double>(V.bBurning), static_cast<double>(V.bBrewUp) }) Add(D);
			for (const LandKit::V3& D : { V.Velocity, V.DustLeft, V.DustRight, V.TreadLeft, V.TreadRight }) Add(D);
			Add(V.FateKey);
			Add(V.EngineCue);
		}
		/** What an event is and when: the part that has to be the same to the bit. */
		void Add(const LandKit::Event& E)
		{
			for (const double D : { E.T, static_cast<double>(E.Vehicle), static_cast<double>(E.bLoop), E.Until, static_cast<double>(E.Round), static_cast<double>(E.Key) }) Add(D);
			for (const std::string& W : { std::string(E.Fx), std::string(E.Cue), std::string(E.Weapon), std::string(E.Result), std::string(E.Face), std::string(E.Socket) }) Add(W);
		}
	};

	bool Put(const std::vector<double>& V) { return std::fwrite(V.data(), sizeof(double), V.size(), stdout) == V.size(); }

	int Play(const std::string& Content, const std::string& Folder, const std::string& Mode, double Long)
	{
		std::string Header, FatesText, Error;
		Fates::Table Table;
		if (!ReadFile(Folder + "/header.json", Header) || !ReadFile(Content + "/Data/Battle/fates.json", FatesText) || !Table.Load(FatesText, Error))
		{
			std::fprintf(stderr, "FAIL cannot read %s/header.json or fates.json %s\n", Folder.c_str(), Error.c_str());
			return 2;
		}
		const LandKit::Battle::ReadFn Read = [&Content](const std::string& File, std::string& Out) { return ReadFile(Content + "/Models/Battle/" + File, Out); };
		const LandKit::GroundFn Under = [](double X, double Y, double& OutZ, LandKit::V3& OutNormal)
		{
			OutZ = Hill(X, Y);
			OutNormal = LandKit::V3(-(Hill(X + 0.2, Y) - Hill(X - 0.2, Y)) / 0.4, -(Hill(X, Y + 0.2) - Hill(X, Y - 0.2)) / 0.4, 1.0).Unit();
		};
		LandKit::Battle Armour;
		// (as the scene plays a battle: LandBattle.cpp)
		Armour.Life = 2.0;
		Armour.SmoothTanks = 0.4;
		Armour.BrewWaitLeast = 5.5;
		Armour.BrewWaitMost = 10.0;
		if (!Armour.Load(Header, Read, Under, &Table, 3911683391ull, Error))
		{
			std::fprintf(stderr, "FAIL the vehicles: %s\n", Error.c_str());
			return 1;
		}
		const double Behind = Mode == "far" ? 10.0 : Mode == "jumps" ? 2.5 : 1.0;
		std::ifstream In(Folder + "/deltas.jsonl");
		std::string Line;
		double Screen = 0.0, News = 0.0;
		int Frame = 0;
		while (News < Long && std::getline(In, Line))
		{
			if (Line.empty()) continue;
			LandJson::Json Piece;
			if (!LandJson::Parse(Line, Piece, Error) || !Armour.Extend(Line, Error))
			{
				std::fprintf(stderr, "FAIL a piece not read: %s\n", Error.c_str());
				return 1;
			}
			News = Piece["t"].Num();
			for (; Screen < News - Behind; ++Frame)
			{
				Armour.Events.clear();
				Armour.Update(Screen);
				Sheet Events, Shown;
				for (const LandKit::Event& E : Armour.Events)
				{
					Events.Add(E);
					Shown.Add(E.At);
					Shown.Add(E.Facing);
					Shown.Add(E.Speed);
				}
				for (const LandKit::Vehicle& V : Armour.Vehicles()) Shown.Add(V);
				if (!Put({ Screen, static_cast<double>(Armour.Events.size()), static_cast<double>(Events.Numbers.size()), static_cast<double>(Shown.Numbers.size()) }) || !Put(Events.Numbers) || !Put(Shown.Numbers)) return 1;
				Screen += Mode == "far" ? 0.2 : Mode != "jumps" ? 0.13 : Frame % 9 == 8 ? 1.7 : Frame % 5 == 4 ? 0.31 : 0.089;
			}
		}
		return Frame > 0 ? 0 : 1;
	}

	int Compare(const char* One, const char* Other)
	{
		std::FILE* const A = std::fopen(One, "rb");
		std::FILE* const B = std::fopen(Other, "rb");
		if (!A || !B) return 2;
		long long Frames = 0, Numbers = 0, Events = 0, Off = 0;
		double Most = 0.0, MostAt = 0.0;
		const auto Fail = [&Frames](const char* What, double At) { std::printf("FAIL frame %lld (%.2f s): %s\n", Frames, At, What); return 1; };
		for (;;)
		{
			double L[4] = {}, M[4] = {};
			const size_t GotA = std::fread(L, sizeof(double), 4, A), GotB = std::fread(M, sizeof(double), 4, B);
			if (GotA != GotB) return Fail("one ends before the other", L[0]);
			if (GotA < 4) break;
			++Frames;
			for (int K = 0; K < 4; ++K) if (L[K] != M[K]) return Fail("not the same time, events or vehicles", L[0]);
			Events += static_cast<long long>(L[1]);
			const size_t Exact = static_cast<size_t>(L[2]), Whole = Exact + static_cast<size_t>(L[3]);
			std::vector<double> X(Whole), Y(Whole);
			if (std::fread(X.data(), sizeof(double), Whole, A) != Whole || std::fread(Y.data(), sizeof(double), Whole, B) != Whole) return Fail("cut short", L[0]);
			for (size_t K = 0; K < Whole; ++K)
			{
				++Numbers;
				if (X[K] == Y[K] || (std::isnan(X[K]) && std::isnan(Y[K]))) continue;
				if (K < Exact) return Fail("an event is another, or at another time", L[0]);
				const double By = std::fabs(X[K] - Y[K]);
				if (!(By <= Tolerance))
				{
					std::printf("  %.17g and %.17g\n", X[K], Y[K]);
					return Fail("a vehicle stands, turns or runs otherwise", L[0]);
				}
				++Off;
				if (By > Most) { Most = By; MostAt = L[0]; }
			}
		}
		if (Frames == 0) return Fail("nothing was played", 0.0);
		std::printf("PASS %lld frames, %lld events the same, %lld of %lld numbers differ, by %.2g at the most (%.1f s)\n", Frames, Events, Off, Numbers, Most, MostAt);
		return 0;
	}
}

int main(int Argc, char** Argv)
{
	const std::string What = Argc > 1 ? Argv[1] : "";
	if (What == "play" && Argc > 4) return Play(Argv[2], Argv[3], Argv[4], Argc > 5 ? std::atof(Argv[5]) : 1e9);
	if (What == "compare" && Argc > 3) return Compare(Argv[2], Argv[3]);
	std::printf("usage: land_roll_test play <Content folder> <battle's folder> <near|far|jumps> [battle seconds], or land_roll_test compare <one> <other>\n");
	return 2;
}
