// The battle's layered music, played off the Mac by the game's own core (Battle/BattleScore, no engine).
//
//   score_play --test <pack>                                  the checks (see run.sh)
//   score_play <pack> <land|air|sea> <course> <out.wav>       plays a battle's course and writes the music it makes
//
// The pack is the folder of .ogg files (Content/Data/Score). A course is a text file, a line a moment of the battle:
//   <seconds> <met 0|1> <meter 0..1> <own break 0..1> <enemy break 0..1> <result: 0 open, 1 won, 2 lost, 3 nobody's>
// each holding until the next. Beside the .wav a .txt is written: every change of what the music is doing, and when.

#include "Battle/BattleScore.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <sstream>

using namespace BattleScore;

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

	/** The files a scene plays: its own where it has them, the land battle's otherwise (Breath and Loss are shared). */
	bool Load(Orchestra& O, const std::string& Pack, const std::string& Scene)
	{
		std::string Error;
		for (int L = 0; L < Layers; ++L)
		{
			std::vector<uint8_t> Own = Bytes(Pack + "/" + Scene + "_" + LayerName[L] + ".ogg");
			if (Own.empty()) Own = Bytes(Pack + "/land_" + LayerName[L] + ".ogg");
			if (!O.SetLayer(static_cast<Layer>(L), std::move(Own), Error))
			{
				std::printf("%s %s: %s\n", Scene.c_str(), LayerName[L], Error.c_str());
				return false;
			}
		}
		const std::pair<Orchestra::Once, const char*> Four[] = { { Orchestra::Song, "salute" }, { Orchestra::Swell, "swell" }, { Orchestra::Won, "won" }, { Orchestra::Lost, "lost" } };
		for (const auto& [Which, Name] : Four)
		{
			if (!O.SetOnce(Which, Bytes(Pack + "/" + Name + ".ogg"), Error))
			{
				std::printf("%s: %s\n", Name, Error.c_str());
				return false;
			}
		}
		return true;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Y)
	{
		std::ofstream Out(Path, std::ios::binary);
		const uint32_t Data = static_cast<uint32_t>(Y.size() * 4), Riff = Data + 36, Fmt = 16, Second = Rate, ASecond = Rate * 8;
		const uint16_t Kind = 3, Two = 2, Block = 8, Bits = 32;
		const auto Put = [&Out](const void* P, size_t N) { Out.write(static_cast<const char*>(P), static_cast<std::streamsize>(N)); };
		Put("RIFF", 4); Put(&Riff, 4); Put("WAVEfmt ", 8); Put(&Fmt, 4); Put(&Kind, 2); Put(&Two, 2);
		Put(&Second, 4); Put(&ASecond, 4); Put(&Block, 2); Put(&Bits, 2); Put("data", 4); Put(&Data, 4);
		Put(Y.data(), Data);
	}

	struct Moment
	{
		double At = 0.0;
		Fortunes F;
	};

	std::vector<Moment> ReadCourse(const std::string& Path)
	{
		std::vector<Moment> Out;
		std::ifstream In(Path);
		std::string Line;
		while (std::getline(In, Line))
		{
			std::istringstream Row(Line);
			Moment M;
			int Met = 0, End = 0;
			if (Line.empty() || Line[0] == '#' || !(Row >> M.At >> Met >> M.F.Meter >> M.F.OwnBreak >> M.F.EnemyBreak >> End)) continue;
			M.F.bMet = Met != 0;
			M.F.Ended = static_cast<Result>(End);
			Out.push_back(M);
		}
		return Out;
	}

	/** Plays Course through O in the game's own bites (1,024 frames) until the music is over, or Longest seconds. */
	std::vector<float> Play(Orchestra& O, const std::vector<Moment>& Course, double Longest, std::string* Log = nullptr, double* Slowest = nullptr, double* Mean = nullptr)
	{
		constexpr int Bite = 1024;
		std::vector<float> Y;
		size_t K = 0;
		std::string Was;
		double Sum = 0.0, Worst = 0.0;
		int Bites = 0;
		while (!O.IsOver() && static_cast<double>(Y.size()) / 2 / Rate < Longest)
		{
			const double Now = static_cast<double>(Y.size()) / 2 / Rate;
			while (K + 1 < Course.size() && Course[K + 1].At <= Now) ++K;
			if (!Course.empty()) O.Tell(Course[K].F);
			Y.resize(Y.size() + Bite * 2);
			const auto T0 = std::chrono::steady_clock::now();
			O.Render(Y.data() + Y.size() - Bite * 2, Bite);
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
			Sum += Ms;
			++Bites;
			Worst = std::max(Worst, Ms);
			if (Log && Was != O.Doing())
			{
				Was = O.Doing();
				char Row[96];
				std::snprintf(Row, sizeof(Row), "%8.2f  bar %2d  %s\n", Now, O.Bar() + 1, Was.c_str());
				*Log += Row;
			}
		}
		if (Slowest) *Slowest = Worst;
		if (Mean) *Mean = Bites ? Sum / Bites : 0.0;
		return Y;
	}

	/** The conductor alone, asked beat by beat as the orchestra asks it: what it is doing, a letter a bar. */
	struct Beats
	{
		Conductor C;
		int Bar = 0, Beat = 0, Count = 0;
		Cue Last;
		Beats() { Last = C.Begin(); }
		void Go(int Many, const Fortunes& F, const std::function<void(const Cue&)>& Each = nullptr)
		{
			for (int K = 0; K < Many; ++K)
			{
				Last = C.OnBeat(Bar, Beat, F);
				if (Last.TurnTo >= 0)
				{
					Bar = Last.TurnTo;
					Beat = 0;
				}
				if (Each) Each(Last);
				++Count;
				if (++Beat == 4)
				{
					Beat = 0;
					Bar = (Bar + 1) % BarsAPiece;
				}
			}
		}
		bool Is(const char* What) const { return std::strcmp(C.Doing(), What) == 0; }
	};

	bool On(const Cue& C, std::initializer_list<int> Want)
	{
		for (int L = 0; L < Layers; ++L)
		{
			const bool bWant = std::find(Want.begin(), Want.end(), L) != Want.end();
			if (bWant != (C.Db[L] > Cue::Off)) return false;
		}
		return true;
	}

	void TestConductor()
	{
		const Fortunes Closing{};
		const auto Going = [](double Meter, double Own, double Enemy, Result End = Result::Open)
		{
			Fortunes F;
			F.bMet = true;
			F.Meter = Meter;
			F.OwnBreak = Own;
			F.EnemyBreak = Enemy;
			F.Ended = End;
			return F;
		};
		{
			Beats B;
			B.Go(400, Closing);
			Check(B.Is("before") && On(B.Last, { Breath }), "until the armies meet only the low held notes play, however long it takes");
			B.Go(1, Going(0.5, 0.0, 0.0));
			Check(B.Last.TurnTo == 0 && On(B.Last, { Breath, Contact }), "first contact: on the next beat the piece begins from its low call");
			B.Go(63, Going(0.9, 0.05, 0.05));
			Check(B.Is("call"), "a thick fight that has hurt nobody yet stays with the call");
			B.Go(8, Going(0.9, 0.1, 0.1));
			Check(B.Is("fight") && On(B.Last, { Breath, Contact, Fight }), "a real fight brings the brass, within two bars");
			B.Go(16, Going(0.9, 0.5, 0.48));
			Check(B.Is("height") && On(B.Last, { Breath, Contact, Fight, Height }), "half way to breaking brings the full orchestra, within four bars");
			B.Go(28, Going(0.05, 0.5, 0.48));
			Check(B.Is("lull") && On(B.Last, { Breath, Contact }) && B.Last.Db[Contact] < Rules().LevelDb[Contact], "a lull of six bars thins it out");
			B.Go(4, Going(0.9, 0.5, 0.48));
			Check(B.Is("height"), "and it comes back with the fight");
		}
		{
			Beats B;
			B.Go(1, Going(0.9, 0.0, 0.0));
			B.Go(127, Going(0.9, 0.2, 0.2));
			int Swells = 0, Songs = 0, Ends = 0, SongAt = -1, EndAt = -1, SwellAt = -1, From = -1, Back = -1;
			const auto Watch = [&](const Cue& C)
			{
				if (C.bSwell) { ++Swells; SwellAt = B.Count; }
				if (C.bSong) { ++Songs; SongAt = B.Count; From = C.TurnTo; if (!On(C, {})) Songs = 99; }
				if (C.bSongEnds) { ++Ends; EndAt = B.Count; Back = B.Bar; if (!On(C, { Breath, Contact, Fight, Height })) Ends = 99; }
			};
			B.Go(400, Going(0.9, 0.4, 0.55), Watch);
			Check(Swells == 1 && Songs == 1 && Ends == 1, "the battle turns his way: one swell, his recording once, and the whole orchestra after it (" + std::to_string(Swells) + ", " + std::to_string(Songs) + ", " + std::to_string(Ends) + ")");
			Check(SongAt - SwellAt == 4 && From == 16, "his recording begins a bar after the swell, with the orchestra's page turned to bar 17");
			Check(EndAt - SongAt == 64 && Back == 32, "sixteen bars later the orchestra takes over at bar 33");
			B.Go(400, Going(0.9, 0.7, 0.72), Watch);
			B.Go(40, Going(0.9, 0.7, 0.9), Watch);
			Check(Songs == 1, "a lead that grows again without having been lost does not play it twice");
			B.Go(400, Going(0.9, 0.92, 0.9), Watch);
			B.Go(40, Going(0.9, 0.7, 0.9), Watch);
			Check(Songs == 2, "a lead lost and won back, long after, does");
		}
		{
			Beats B;
			B.Go(1, Going(0.9, 0.0, 0.0));
			B.Go(127, Going(0.9, 0.3, 0.28));
			B.Go(20, Going(0.9, 0.6, 0.45));
			Check(B.Is("loss") && On(B.Last, { Breath, Contact, Loss }) && B.Last.Db[Contact] < Rules().LevelDb[Contact], "his side gives way: the lone cello and the voices, the brass falls silent");
			B.Go(12, Going(0.9, 0.61, 0.6));
			Check(B.Is("loss"), "held for eight bars at the least");
			B.Go(32, Going(0.9, 0.62, 0.61));
			Check(B.Is("height"), "and when he holds, the orchestra comes back");
			B.Go(3, Going(0.9, 0.62, 1.0, Result::Won));
			Check(B.Is("end") && On(B.Last, {}), "the end silences the layers");
			bool bAgain = false;
			B.Go(40, Going(0.9, 0.62, 1.0, Result::Won), [&bAgain](const Cue& C) { bAgain = bAgain || C.bClose; });
			Check(!bAgain, "the closing piece is asked for once");
		}
		{
			// (ten thousand made-up battles, a beat at a time: whatever happens, a change of the brass, the choir or the
			// cello falls on a bar line, only first contact and the end on a beat)
			unsigned Dice = 7;
			const auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<double>(Dice >> 8) / 16777216.0; };
			int Off = 0, Both = 0;
			for (int Battle = 0; Battle < 10000; ++Battle)
			{
				Beats B;
				double Own = 0.0, Enemy = 0.0, Meter = 0.0;
				Cue Was = B.Last;
				const int Meets = static_cast<int>(Roll() * 60.0);
				for (int K = 0; K < 400; ++K)
				{
					Own = std::min(1.0, Own + Roll() * 0.008);
					Enemy = std::min(1.0, Enemy + Roll() * 0.008);
					Meter = std::clamp(Meter + (Roll() - 0.48) * 0.3, 0.0, 1.0);
					const Result End = Own >= 1.0 ? Result::Lost : Enemy >= 1.0 ? Result::Won : Result::Open;
					Fortunes F = Going(Meter, Own, Enemy, End);
					F.bMet = K >= Meets;
					const int Beat = B.Beat;
					B.Go(1, F);
					bool bChanged = false;
					for (int L = 0; L < Layers; ++L) bChanged = bChanged || B.Last.Db[L] != Was.Db[L];
					if (bChanged && Beat != 0 && B.Last.TurnTo != 0 && !B.Last.bClose) ++Off;
					if (B.Last.Db[Loss] > Cue::Off && (B.Last.Db[Fight] > Cue::Off || B.Last.Db[Height] > Cue::Off)) ++Both;
					Was = B.Last;
				}
			}
			Check(Off == 0, "ten thousand made-up battles: every change on a bar line (" + std::to_string(Off) + " off it)");
			Check(Both == 0, "and the lament never under the brass (" + std::to_string(Both) + ")");
		}
		{
			Rules R;
			std::string Error;
			Check(R.Read("{\"turn\":{\"lead\":0.2,\"bars\":9},\"leave\":{\"seconds\":1}}", Error) && R.TurnLead == 0.2 && R.TurnBars == 9 && R.LeaveSeconds == 1.0 && R.HeightAt == Rules().HeightAt, "the numbers are read from the file, and what it does not name stays");
			Check(!R.Read("{", Error) && !Error.empty(), "a broken file is refused");
		}
	}

	double Db(double X) { return 20.0 * std::log10(std::max(1e-9, X)); }

	void TestOrchestra(const std::string& Pack)
	{
		for (const char* const Scene : { "land", "air", "sea" })
		{
			Orchestra O;
			Check(Load(O, Pack, Scene), std::string(Scene) + ": every file is there, in time and 64 bars long");
			if (Faults) return;
			std::vector<Moment> Course;
			const auto At = [&Course](double T, double Meter, double Own, double Enemy, Result End = Result::Open)
			{
				Moment M;
				M.At = T;
				M.F.bMet = T > 0.0;
				M.F.Meter = Meter;
				M.F.OwnBreak = Own;
				M.F.EnemyBreak = Enemy;
				M.F.Ended = End;
				Course.push_back(M);
			};
			At(0.0, 0.0, 0.0, 0.0);
			At(9.3, 0.8, 0.05, 0.05);
			At(30.0, 0.9, 0.2, 0.2);
			At(60.0, 0.9, 0.5, 0.5);
			At(100.0, 0.9, 0.7, 0.5);
			At(125.0, 0.9, 0.7, 0.69);
			At(150.0, 0.9, 0.7, 0.85);
			At(200.3, 0.9, 0.72, 1.0, Result::Won);
			std::string Log;
			double Slowest = 0.0, Mean = 0.0;
			const std::vector<float> Y = Play(O, Course, 400.0, &Log, &Slowest, &Mean);
			std::printf("%s", Log.c_str());
			const double Long = static_cast<double>(Y.size()) / 2 / Rate;
			Check(O.IsOver() && Long > 215.0 && Long < 225.0, std::string(Scene) + ": it ends with the closing piece (" + std::to_string(Long) + " s)");
			double Peak = 0.0, Jump = 0.0;
			int Broken = 0;
			for (size_t K = 0; K < Y.size(); ++K)
			{
				if (!std::isfinite(Y[K])) ++Broken;
				Peak = std::max(Peak, static_cast<double>(std::fabs(Y[K])));
				if (K >= 2) Jump = std::max(Jump, static_cast<double>(std::fabs(Y[K] - Y[K - 2])));
			}
			Check(Broken == 0 && Db(Peak) <= -0.99, std::string(Scene) + ": never over its ceiling (" + std::to_string(Db(Peak)) + " dB)");
			// (no hole: half a second under -60 dB before the end)
			int Holes = 0;
			for (size_t K = static_cast<size_t>(Rate) * 4; K + Rate < static_cast<size_t>(200 * Rate) * 2; K += Rate)
			{
				double Sum = 0.0;
				for (int F = 0; F < Rate; ++F) Sum += static_cast<double>(Y[K + F]) * Y[K + F];
				if (10.0 * std::log10(Sum / Rate + 1e-12) < -60.0) ++Holes;
			}
			Check(Holes == 0, std::string(Scene) + ": no hole in it");
			std::printf("      a bite of 1,024 frames (21.3 ms of music) took %.2f ms on average, %.2f at the most; the largest step between two frames %.2f\n", Mean, Slowest, Jump);
			Check(Mean < 2.0, std::string(Scene) + ": cheap enough for the sound thread");
		}
		{
			// (the same battle twice makes the same music, and the size of the bites changes nothing)
			std::vector<float> A(48000 * 2 * 20), B(A.size());
			for (std::vector<float>* Into : { &A, &B })
			{
				Orchestra O;
				Load(O, Pack, "land");
				Fortunes F;
				F.bMet = true;
				F.Meter = 0.9;
				F.OwnBreak = F.EnemyBreak = 0.5;
				O.Tell(F);
				const int Bite = Into == &A ? 960 : 337;
				for (int Done = 0; Done < 48000 * 20;)
				{
					const int Now = std::min(Bite, 48000 * 20 - Done);
					O.Render(Into->data() + Done * 2, Now);
					Done += Now;
				}
			}
			double Apart = 0.0;
			for (size_t K = 0; K < A.size(); ++K) Apart = std::max(Apart, static_cast<double>(std::fabs(A[K] - B[K])));
			Check(Apart < 1e-3, "the same battle makes the same music, whatever the size of the bites (" + std::to_string(Apart) + ")");
		}
	}
}

int main(int argc, char** argv)
{
	if (argc == 3 && std::string(argv[1]) == "--test")
	{
		TestConductor();
		TestOrchestra(argv[2]);
		std::printf("battle score: %d faults\n", Faults);
		return Faults ? 1 : 0;
	}
	if (argc < 5)
	{
		std::printf("usage: score_play --test <pack> | <pack> <land|air|sea> <course> <out.wav> [score.json]\n");
		return 2;
	}
	Orchestra O;
	if (argc > 5)
	{
		const std::vector<uint8_t> Text = Bytes(argv[5]);
		std::string Error;
		if (!O.Lead.R.Read(std::string(Text.begin(), Text.end()), Error))
		{
			std::printf("%s: %s\n", argv[5], Error.c_str());
			return 2;
		}
	}
	if (!Load(O, argv[1], argv[2])) return 2;
	const std::vector<Moment> Course = ReadCourse(argv[3]);
	if (Course.empty())
	{
		std::printf("%s: no course\n", argv[3]);
		return 2;
	}
	std::string Log;
	const std::vector<float> Y = Play(O, Course, Course.back().At + 60.0, &Log);
	WriteWav(argv[4], Y);
	std::ofstream(std::string(argv[4]) + ".txt") << Log;
	std::printf("%s", Log.c_str());
	return 0;
}
