// The air of the campaign map, played off the Mac by the game's own core (Campaign/MapAir, no engine).
//
//   map_play --test <pack> <score.json>                  the checks (see run.sh)
//   map_play <pack> <score.json> <flight> <out.wav>
//
// A flight is a text file, a line a moment of the camera's way over the map, each holding until the next:
//   <seconds> <height> <name>=<0..1> ...   the names: water sand white wet hidden town harbour front sky camp train
// Beside the .wav it writes <out.wav>.txt: each loop's level, dB, once a second.

#include "Campaign/MapAir.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <sstream>

using namespace MapAir;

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

	double GainOf(double Db) { return Db <= Off ? 0.0 : std::pow(10.0, Db / 20.0); }

	double Loudness(const std::vector<float>& Y, size_t From)
	{
		double E = 0.0;
		for (size_t K = From; K < Y.size(); ++K) E += static_cast<double>(Y[K]) * Y[K];
		return 10.0 * std::log10(E / static_cast<double>(Y.size() - From) + 1e-12);
	}

	Around Low()
	{
		Around A;
		A.Height = 1500.0;
		return A;
	}

	void Test(const std::string& Pack, const std::string& Numbers)
	{
		Rules R;
		std::string Error;
		const std::vector<uint8_t> Text = Bytes(Numbers);
		Check(R.Read(std::string(Text.begin(), Text.end()), Error) && Error.empty(), "the game's own numbers are read");
		double Db[Beds], Then[Beds];

		// ---- what is heard where
		Around A = Low();
		A.Water = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Sea }), "open sea: the swell and nothing else");
		A.Water = 0.5;
		Levels(A, R, Db);
		Check(Only(Db, { Sea, Shore, Land }), "a coast: swell, surf and the wind on the land");
		A.Water = 0.0;
		Levels(A, R, Db);
		Check(Only(Db, { Land }), "open country: the wind over the fields");
		A.White = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Snow }), "under snow: the winter wind in its place");
		A.White = 0.0;
		A.Sand = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Desert }), "over sand: the desert's");
		A.Sand = 0.0;
		A.Town = A.Harbour = A.Front = A.Camp = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Land, Town, Harbour, Front, Camp }), "a port near a front with an army in it: all of them");
		A.Train = A.Sky = A.Wet = 1.0;
		A.Water = 0.5;
		Levels(A, R, Db);
		int Heard = 0;
		for (const double One : Db) Heard += One > Off;
		Check(Heard == R.Most, "everything at once: no more than the " + std::to_string(R.Most) + " loudest are played (" + std::to_string(Heard) + ")");
		A = Low();
		A.Hidden = 1.0;
		Levels(A, R, Db);
		Check(Only(Db, { Land }), "over ground under the haze: the wind, and nothing that would give away what stands there");

		// ---- from low down to high up
		A = Low();
		A.Town = A.Camp = A.Front = 1.0;
		Levels(A, R, Db);
		A.Height = 30000.0;
		Levels(A, R, Then);
		Check(Only(Then, { Land, Front }) && Then[Land] < Db[Land] - 8.0 && Then[Front] < Db[Front] - 8.0, "from as high as the camera goes: only the wind and the guns, far softer");
		bool bFalls = true;
		double Last = 100.0;
		for (double H = 750.0; H < 30000.0; H *= 1.02)
		{
			A.Height = H;
			Levels(A, R, Then);
			double Sum = 0.0;
			for (const double One : Then) Sum += GainOf(One) * GainOf(One);
			bFalls = bFalls && Sum <= Last + 1e-9;
			Last = Sum;
		}
		Check(bFalls, "climbing only ever makes it softer");
		Check(Near(0.0, 4.0, 50.0) == 1.0 && Near(60.0, 4.0, 50.0) == 0.0 && Near(20.0, 4.0, 50.0) > Near(30.0, 4.0, 50.0), "a thing is whole where the camera looks and gone out of earshot");
		double SumX = 0.0, SumY = 0.0, Far = 0.0;
		for (int K = 0; K < Points; ++K)
		{
			double X = 0.0, Y = 0.0;
			PointAt(K, X, Y);
			SumX += X;
			SumY += Y;
			Far = std::max(Far, std::hypot(X, Y));
		}
		Check(std::hypot(SumX, SumY) / Points < 0.05 && Far <= 1.0 && Far > 0.9, "the points on the ground lie evenly round the camera's");

		// ---- whatever the map tells
		unsigned Dice = 11;
		const auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<double>(Dice >> 8) / 16777216.0; };
		int Over = 0, Many = 0;
		for (int K = 0; K < 200000; ++K)
		{
			Around B;
			B.Height = std::pow(10.0, 2.8 + 1.8 * Roll());
			for (double* One : { &B.Water, &B.Sand, &B.White, &B.Wet, &B.Hidden, &B.Town, &B.Harbour, &B.Front, &B.Sky, &B.Camp, &B.Train }) *One = Roll() < 0.4 ? 0.0 : Roll() * 1.2 - 0.1;
			Levels(B, R, Db);
			int On = 0;
			for (int L = 0; L < Beds; ++L)
			{
				On += Db[L] > Off;
				if (!(Db[L] <= R.FullDb[L] + R.LowDb + 1e-9)) ++Over;
			}
			if (On > R.Most) ++Many;
		}
		Check(Over == 0 && Many == 0, "two hundred thousand made-up places: none over its fullest, never more loops than allowed (" + std::to_string(Over) + ", " + std::to_string(Many) + ")");

		// ---- the sound itself
		Mixer M;
		M.R = R;
		Check(Load(M, Pack), "every loop is there");
		if (Faults) return;
		// (a camera thrown from one end of the map to the other four times a second, for a minute: the worst a hand can do)
		std::vector<float> Y(48000 * 2 * 60);
		double Worst = 0.0, Sum = 0.0;
		int Bites = 0;
		for (size_t At = 0; At + 2048 <= Y.size(); At += 2048)
		{
			if (Bites % 12 == 0)
			{
				Around B;
				B.Height = 750.0 + 8000.0 * Roll();
				for (double* One : { &B.Water, &B.White, &B.Wet, &B.Town, &B.Harbour, &B.Front, &B.Sky, &B.Camp, &B.Train }) *One = Roll();
				M.Tell(B);
			}
			const auto T0 = std::chrono::steady_clock::now();
			M.Render(Y.data() + At, 1024);
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
			Worst = std::max(Worst, Ms);
			Sum += Ms;
			++Bites;
		}
		double Peak = 0.0;
		int Broken = 0;
		for (const float V : Y)
		{
			if (!std::isfinite(V)) ++Broken;
			Peak = std::max(Peak, static_cast<double>(std::fabs(V)));
		}
		std::printf("      a bite of 1,024 frames (21.3 ms) took %.2f ms on average, %.2f at the most; peak %.1f dB\n", Sum / Bites, Worst, 20.0 * std::log10(Peak));
		Check(Broken == 0 && Peak < 0.5, "a minute of the camera thrown about: nothing broken, nothing near the ceiling");
		Check(Sum / Bites < 1.5, "cheap enough for the sound thread");

		// ---- how loud it stands: each place for one whole round of its loop
		struct FPlace { const char* Name; Around A; };
		std::vector<FPlace> Places;
		const auto Place = [&Places](const char* Name, std::initializer_list<std::pair<double Around::*, double>> Set) { Around B = Low(); for (const auto& [What, Value] : Set) B.*What = Value; Places.push_back({ Name, B }); };
		Place("open sea", { { &Around::Water, 1.0 } });
		Place("coast", { { &Around::Water, 0.5 } });
		Place("fields", {});
		Place("snow", { { &Around::White, 1.0 } });
		Place("desert", { { &Around::Sand, 1.0 } });
		Place("great port", { { &Around::Water, 0.4 }, { &Around::Town, 1.0 }, { &Around::Harbour, 1.0 } });
		Place("front with an army", { { &Around::Front, 1.0 }, { &Around::Camp, 1.0 } });
		Place("rain on a front", { { &Around::Front, 1.0 }, { &Around::Wet, 1.0 } });
		double Loudest = -200.0, Softest = 0.0;
		for (const FPlace& One : Places)
		{
			Mixer N;
			N.R = R;
			if (!Load(N, Pack)) return;
			N.Tell(One.A);
			std::vector<float> Z(48000 * 2 * 54);
			N.Render(Z.data(), 48000 * 54);
			const double L = Loudness(Z, 48000 * 2 * 6);
			std::printf("      %-20s %6.1f dB\n", One.Name, L);
			Loudest = std::max(Loudest, L);
			Softest = std::min(Softest, L);
		}
		Check(Loudest < -36.0 && Softest > -50.0 && Loudest - Softest < 9.0, "every place soft, none lost, none far over another");
		M.Tell(Low());
		M.SetLevel(0.0f, 0.5f);
		std::vector<float> Z(48000 * 2 * 4);
		M.Render(Z.data(), 48000 * 4);
		Check(Z[Z.size() - 1] == 0.0f && Z[Z.size() - 2] == 0.0f, "put to silence, it is silent");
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

	bool Set(Around& A, const std::string& Name, double Value)
	{
		const std::pair<const char*, double Around::*> Names[] = { { "water", &Around::Water }, { "sand", &Around::Sand }, { "white", &Around::White }, { "wet", &Around::Wet }, { "hidden", &Around::Hidden },
			{ "town", &Around::Town }, { "harbour", &Around::Harbour }, { "front", &Around::Front }, { "sky", &Around::Sky }, { "camp", &Around::Camp }, { "train", &Around::Train } };
		for (const auto& [Called, What] : Names)
		{
			if (Name == Called)
			{
				A.*What = Value;
				return true;
			}
		}
		return false;
	}
}

int main(int argc, char** argv)
{
	if (argc == 4 && std::string(argv[1]) == "--test")
	{
		Test(argv[2], argv[3]);
		std::printf("map air: %d faults\n", Faults);
		return Faults ? 1 : 0;
	}
	if (argc != 5)
	{
		std::printf("usage: map_play --test <pack> <score.json> | <pack> <score.json> <flight> <out.wav>\n");
		return 2;
	}
	Mixer M;
	const std::vector<uint8_t> Text = Bytes(argv[2]);
	std::string Error;
	if (!M.R.Read(std::string(Text.begin(), Text.end()), Error) || !Load(M, argv[1]))
	{
		std::printf("%s\n", Error.c_str());
		return 2;
	}
	std::vector<std::pair<double, Around>> Flight;
	std::ifstream In(argv[3]);
	std::string Line;
	while (std::getline(In, Line))
	{
		std::istringstream Row(Line);
		double At = 0.0;
		Around A;
		if (Line.empty() || Line[0] == '#' || !(Row >> At >> A.Height)) continue;
		std::string Word;
		while (Row >> Word)
		{
			const size_t Is = Word.find('=');
			if (Is == std::string::npos || !Set(A, Word.substr(0, Is), std::atof(Word.c_str() + Is + 1)))
			{
				std::printf("%s: not known\n", Word.c_str());
				return 2;
			}
		}
		Flight.emplace_back(At, A);
	}
	if (Flight.empty())
	{
		std::printf("%s: no flight\n", argv[3]);
		return 2;
	}
	std::vector<float> Y;
	std::ofstream Told(std::string(argv[4]) + ".txt");
	Told << "seconds";
	for (const char* Name : BedName) Told << ' ' << Name;
	Told << '\n';
	size_t K = 0;
	int Second = 0;
	while (static_cast<double>(Y.size()) / 96000.0 < Flight.back().first + 4.0)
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
		while (K + 1 < Flight.size() && Flight[K + 1].first <= static_cast<double>(Y.size()) / 96000.0) ++K;
		M.Tell(Flight[K].second);
		Y.resize(Y.size() + 2048);
		M.Render(Y.data() + Y.size() - 2048, 1024);
	}
	WriteWav(argv[4], Y);
	return 0;
}
