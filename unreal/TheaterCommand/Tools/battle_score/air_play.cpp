// The air of a battle, played off the Mac by the game's own core (Battle/BattleAtmosphere, no engine).
//
//   air_play --test <pack>                               the checks (see run.sh)
//   air_play <pack> <land|air|sea> <course> <out.wav> [score.json]
//
// A course is a text file, a line a moment of the battle, each holding until the next:
//   <seconds> <met 0|1> <over 0|1> <meter> <crowd> <column> <stream> <bursts> <far, metres>
// Beside the .wav it writes <out.wav>.txt: each loop's level, dB, once a second.

#include "Battle/BattleAtmosphere.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

using namespace BattleAtmosphere;

namespace
{
	int Faults = 0;

	void Check(bool bGood, const std::string& What)
	{
		std::printf("%s  %s\n", bGood ? "ok   " : "FAULT", What.c_str());
		if (!bGood) ++Faults;
	}

	std::vector<uint8_t> Bytes(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	bool Load(Mixer& M, const std::string& Pack)
	{
		for (int B = 0; B < Beds; ++B)
		{
			std::string Error;
			if (!M.SetBed(static_cast<Bed>(B), Bytes(Pack + "/" + BedName[B] + ".ogg"), Error))
			{
				std::printf("%s: %s\n", BedName[B], Error.c_str());
				return false;
			}
		}
		return true;
	}

	bool Only(const double (&Db)[Beds], std::initializer_list<int> Heard)
	{
		for (int B = 0; B < Beds; ++B)
		{
			if ((Db[B] > Off) != (std::find(Heard.begin(), Heard.end(), B) != Heard.end())) return false;
		}
		return true;
	}

	void Test(const std::string& Pack)
	{
		const Rules R;
		double Db[Beds], Then[Beds];
		Around A;
		A.Column = 1.0;
		A.Crowd = 1.0;
		A.Far = 20.0;
		Levels(A, R, Db);
		Check(Only(Db, { Guns, Armour, Wind }), "land, before the lines meet: the barrage, the tanks and the wind, and no man shouts yet");
		A.bMet = true;
		A.Meter = 1.0;
		Levels(A, R, Then);
		Check(Only(Then, { Men, Guns, Armour, Wind }) && Then[Wind] < Db[Wind] - 6.0 && Then[Guns] < Db[Guns], "in the thick of it: the men are heard, the wind and the far guns stand back");
		A.Far = 700.0;
		Levels(A, R, Then);
		Check(Then[Men] <= Off && Then[Armour] > Off, "from high up the men are not heard");
		A.Column = A.Crowd = 0.0;
		A.Far = 20.0;
		Levels(A, R, Then);
		Check(Only(Then, { Guns, Wind }), "no tanks and no men near: neither is heard");
		A = Around();
		A.Where = Scene::Sea;
		A.Far = 30.0;
		Levels(A, R, Db);
		Check(Only(Db, { Sea, Ship, NavalGuns, Wind }), "sea: the sea, her engines underfoot, guns over the horizon and the wind");
		A.Far = 2000.0;
		A.Crowd = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Sea, NavalGuns, Wind }), "sea, far from any ship: no engines and no men, even where one burns");
		A = Around();
		A.Where = Scene::Air;
		A.Stream = 1.0;
		A.Far = 30.0;
		Levels(A, R, Db);
		Check(Only(Db, { Slipstream, Formation }), "air: the bomber stream and the slipstream");
		A.bMet = true;
		A.Meter = 0.6;
		A.Bursts = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Slipstream, Formation, Flak, Fighters }), "air, in the fight: the flak and the fighters too");
		A.bOver = true;
		Levels(A, R, Db);
		Check(Only(Db, {}), "over: all fall silent");
		// (whatever the scene tells, no loop goes over its fullest, and a small change around is a small change heard)
		unsigned Dice = 11;
		const auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<double>(Dice >> 8) / 16777216.0; };
		int Over = 0, Leaps = 0;
		for (int K = 0; K < 200000; ++K)
		{
			Around B;
			B.Where = static_cast<Scene>(K % 3);
			B.bMet = Roll() < 0.7;
			B.Meter = Roll() * 1.2 - 0.1;
			B.Crowd = Roll() * 1.2 - 0.1;
			B.Column = Roll() * 1.2 - 0.1;
			B.Stream = Roll() * 1.2 - 0.1;
			B.Bursts = Roll() * 1.2 - 0.1;
			B.Far = std::pow(10.0, Roll() * 4.0);
			Levels(B, R, Db);
			Around N = B;
			N.Meter += 0.01;
			N.Crowd += 0.01;
			N.Far *= 1.01;
			Levels(N, R, Then);
			for (int L = 0; L < Beds; ++L)
			{
				if (!(Db[L] <= R.FullDb[L] + 1e-9)) ++Over;
				const auto Gain = [](double X) { return X <= Off ? 0.0 : std::pow(10.0, X / 20.0); };
				if (std::fabs(Gain(Then[L]) - Gain(Db[L])) > 0.1) ++Leaps;
			}
		}
		Check(Over == 0 && Leaps == 0, "two hundred thousand made-up moments: none over its fullest, none leaps (" + std::to_string(Over) + ", " + std::to_string(Leaps) + ")");
		Rules T;
		std::string Error;
		Check(T.Read("{\"air\":{\"fullDb\":{\"men_far\":-3},\"menFrom\":0.4}}", Error) && T.FullDb[Men] == -3.0 && T.MenFrom == 0.4 && T.FullDb[Guns] == R.FullDb[Guns], "the numbers are read from the file, and what it does not name stays");

		Mixer M;
		Check(Load(M, Pack), "every loop is there");
		if (Faults) return;
		A = Around();
		A.Where = Scene::Air;
		A.bMet = true;
		A.Meter = A.Stream = A.Bursts = 1.0;
		A.Far = 10.0;
		M.Tell(A);
		std::vector<float> Y(48000 * 2 * 60);
		double Worst = 0.0, Sum = 0.0;
		int Bites = 0;
		for (size_t At = 0; At + 2048 <= Y.size(); At += 2048)
		{
			const auto T0 = std::chrono::steady_clock::now();
			M.Render(Y.data() + At, 1024);
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
			Worst = std::max(Worst, Ms);
			Sum += Ms;
			++Bites;
		}
		double Peak = 0.0;
		int Broken = 0, Holes = 0;
		for (const float V : Y)
		{
			if (!std::isfinite(V)) ++Broken;
			Peak = std::max(Peak, static_cast<double>(std::fabs(V)));
		}
		for (size_t K = 96000 * 2; K + 9600 < Y.size() - 4096; K += 9600)
		{
			double E = 0.0;
			for (int F = 0; F < 9600; ++F) E += static_cast<double>(Y[K + F]) * Y[K + F];
			if (E / 9600 < 1e-6) ++Holes;
		}
		std::printf("      a bite of 1,024 frames (21.3 ms) took %.2f ms on average, %.2f at the most; peak %.1f dB\n", Sum / Bites, Worst, 20.0 * std::log10(Peak));
		Check(Broken == 0 && Holes == 0 && Peak < 1.0, "a minute of it, past every loop's join: no hole, nothing over");
		Check(Sum / Bites < 2.0, "cheap enough for the sound thread");
		A.bOver = true;
		M.Tell(A);
		std::vector<float> Z(48000 * 2 * 8);
		M.Render(Z.data(), 48000 * 8);
		Check(Z[Z.size() - 1] == 0.0f && M.LevelOf(Formation) == 0.0f, "over: silent, and nothing is read any more");
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Y)
	{
		std::ofstream Out(Path, std::ios::binary);
		const uint32_t Data = static_cast<uint32_t>(Y.size() * 4), Riff = Data + 36, Fmt = 16, Second = 48000, ASecond = 48000 * 8;
		const uint16_t Kind = 3, Two = 2, Block = 8, Bits = 32;
		const auto Put = [&Out](const void* P, size_t N) { Out.write(static_cast<const char*>(P), static_cast<std::streamsize>(N)); };
		Put("RIFF", 4); Put(&Riff, 4); Put("WAVEfmt ", 8); Put(&Fmt, 4); Put(&Kind, 2); Put(&Two, 2);
		Put(&Second, 4); Put(&ASecond, 4); Put(&Block, 2); Put(&Bits, 2); Put("data", 4); Put(&Data, 4);
		Put(Y.data(), Data);
	}
}

int main(int argc, char** argv)
{
	if (argc == 3 && std::string(argv[1]) == "--test")
	{
		Test(argv[2]);
		std::printf("battle atmosphere: %d faults\n", Faults);
		return Faults ? 1 : 0;
	}
	if (argc < 5)
	{
		std::printf("usage: air_play --test <pack> | <pack> <land|air|sea> <course> <out.wav> [score.json]\n");
		return 2;
	}
	Mixer M;
	if (argc > 5)
	{
		const std::vector<uint8_t> Text = Bytes(argv[5]);
		std::string Error;
		if (!M.R.Read(std::string(Text.begin(), Text.end()), Error))
		{
			std::printf("%s: %s\n", argv[5], Error.c_str());
			return 2;
		}
	}
	if (!Load(M, argv[1])) return 2;
	const std::string Where = argv[2];
	std::vector<std::pair<double, Around>> Course;
	std::ifstream In(argv[3]);
	std::string Line;
	while (std::getline(In, Line))
	{
		std::istringstream Row(Line);
		double At = 0.0;
		int Met = 0, Over = 0;
		Around A;
		A.Where = Where == "sea" ? Scene::Sea : Where == "air" ? Scene::Air : Scene::Land;
		if (Line.empty() || Line[0] == '#' || !(Row >> At >> Met >> Over >> A.Meter >> A.Crowd >> A.Column >> A.Stream >> A.Bursts >> A.Far)) continue;
		A.bMet = Met != 0;
		A.bOver = Over != 0;
		Course.emplace_back(At, A);
	}
	if (Course.empty())
	{
		std::printf("%s: no course\n", argv[3]);
		return 2;
	}
	std::vector<float> Y;
	std::ofstream Told(std::string(argv[4]) + ".txt");
	Told << "seconds";
	for (const char* Name : BedName) Told << ' ' << Name;
	Told << '\n';
	size_t K = 0;
	int Second = 0;
	while (static_cast<double>(Y.size()) / 96000.0 < Course.back().first + 4.0)
	{
		if (static_cast<double>(Y.size()) / 96000.0 >= Second)
		{
			Told << Second++;
			for (int B = 0; B < Beds; ++B)
			{
				char Level[16];
				std::snprintf(Level, sizeof(Level), " %.1f", 20.0 * std::log10(std::max(1e-5f, M.LevelOf(static_cast<Bed>(B)))));
				Told << Level;
			}
			Told << '\n';
		}
		while (K + 1 < Course.size() && Course[K + 1].first <= static_cast<double>(Y.size()) / 96000.0) ++K;
		M.Tell(Course[K].second);
		Y.resize(Y.size() + 2048);
		M.Render(Y.data() + Y.size() - 2048, 1024);
	}
	WriteWav(argv[4], Y);
	return 0;
}
