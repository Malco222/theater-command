#pragma once

// The film maker's small tools: a pool of workers, files, pictures with their smaller copies, and the shot file.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace LandFilm
{
	inline double Since(std::chrono::steady_clock::time_point T) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - T).count(); }
	using Clock = std::chrono::steady_clock;

	/** Workers that wait between jobs. For(N, Job): Job(K) for every K, whoever is free takes the next. */
	class Pool
	{
	public:
		explicit Pool(int N)
		{
			for (int K = 1; K < N; ++K) Hands.emplace_back([this]() { Work(); });
			Of = std::max(1, N);
		}
		~Pool()
		{
			{
				std::lock_guard<std::mutex> L(Lock);
				bEnd = true;
			}
			Wake.notify_all();
			for (std::thread& T : Hands) T.join();
		}
		int Size() const { return Of; }
		void For(int Count, const std::function<void(int)>& Job)
		{
			if (Count <= 0) return;
			if (bBusy || Of == 1 || Count == 1)
			{
				for (int K = 0; K < Count; ++K) Job(K); // (asked from inside a job: done here)
				return;
			}
			bBusy = true;
			{
				std::lock_guard<std::mutex> L(Lock);
				Now = &Job;
				Most = Count;
				Next = 0;
				Out = static_cast<int>(Hands.size());
				++Turn;
			}
			Wake.notify_all();
			for (int K = Next++; K < Count; K = Next++) Job(K);
			std::unique_lock<std::mutex> L(Lock);
			Done.wait(L, [this]() { return Out == 0; });
			Now = nullptr;
			bBusy = false;
		}

	private:
		void Work()
		{
			uint64_t Seen = 0;
			while (true)
			{
				const std::function<void(int)>* Job = nullptr;
				int Count = 0;
				{
					std::unique_lock<std::mutex> L(Lock);
					Wake.wait(L, [this, Seen]() { return bEnd || Turn != Seen; });
					if (bEnd) return;
					Seen = Turn;
					Job = Now;
					Count = Most;
				}
				if (Job)
					for (int K = Next++; K < Count; K = Next++) (*Job)(K);
				std::lock_guard<std::mutex> L(Lock);
				if (--Out == 0) Done.notify_one();
			}
		}
		std::vector<std::thread> Hands;
		std::mutex Lock;
		std::condition_variable Wake, Done;
		const std::function<void(int)>* Now = nullptr;
		std::atomic<int> Next{ 0 };
		int Most = 0, Out = 0, Of = 1;
		uint64_t Turn = 0;
		bool bEnd = false;
		std::atomic<bool> bBusy{ false };
	};
	inline Pool& Hands()
	{
		static Pool P([] {
			const char* E = std::getenv("LAND_FILM_THREADS");
			return E ? std::max(1, std::atoi(E)) : std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
		}());
		return P;
	}

	inline std::string ReadFile(const std::string& Path)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		if (F) S << F.rdbuf();
		return S.str();
	}
	inline bool Has(const std::string& Path)
	{
		std::error_code None;
		return std::filesystem::exists(Path, None);
	}

	/** Where the tool keeps what it unpacks (LAND_FILM_OUT, /tmp/land_film). */
	inline std::string OutDir()
	{
		static const std::string Dir = [] {
			const char* E = std::getenv("LAND_FILM_OUT");
			const std::string D = E ? E : "/tmp/land_film";
			std::error_code None;
			std::filesystem::create_directories(D + "/raw", None);
			return D;
		}();
		return Dir;
	}

	/** A picture of plain numbers with its smaller copies, 0 to 1 a channel, read between spots and between copies. */
	struct Pic
	{
		struct Level
		{
			int W = 0, H = 0;
			std::vector<uint8_t> B;
		};
		std::vector<Level> L;
		bool Ok() const { return !L.empty(); }

		bool Take(const std::string& Bytes)
		{
			if (Bytes.size() < 8) return false;
			Level A;
			std::memcpy(&A.W, Bytes.data(), 4);
			std::memcpy(&A.H, Bytes.data() + 4, 4);
			if (A.W < 1 || A.H < 1 || Bytes.size() < 8 + static_cast<size_t>(A.W) * static_cast<size_t>(A.H) * 4) return false;
			A.B.assign(Bytes.begin() + 8, Bytes.end());
			L.push_back(std::move(A));
			while (L.back().W > 1 && L.back().H > 1)
			{
				const Level& F = L.back();
				Level N;
				N.W = F.W / 2;
				N.H = F.H / 2;
				N.B.resize(static_cast<size_t>(N.W) * static_cast<size_t>(N.H) * 4);
				for (int Y = 0; Y < N.H; ++Y)
					for (int X = 0; X < N.W; ++X)
						for (int C = 0; C < 4; ++C)
						{
							const size_t At = (static_cast<size_t>(Y) * 2 * static_cast<size_t>(F.W) + static_cast<size_t>(X) * 2) * 4 + static_cast<size_t>(C), Row = static_cast<size_t>(F.W) * 4;
							N.B[(static_cast<size_t>(Y) * static_cast<size_t>(N.W) + static_cast<size_t>(X)) * 4 + static_cast<size_t>(C)] = static_cast<uint8_t>((F.B[At] + F.B[At + 4] + F.B[At + Row] + F.B[At + Row + 4] + 2) / 4);
						}
				L.push_back(std::move(N));
			}
			return true;
		}
		static void One(const Level& P, float U, float V, bool bRepeat, float Out[4])
		{
			const float X = U * static_cast<float>(P.W) - 0.5f, Y = V * static_cast<float>(P.H) - 0.5f;
			const float Fx = std::floor(X), Fy = std::floor(Y), Ax = X - Fx, Ay = Y - Fy;
			int X0 = static_cast<int>(Fx), Y0 = static_cast<int>(Fy), X1 = X0 + 1, Y1 = Y0 + 1;
			if (bRepeat)
			{
				X0 = ((X0 % P.W) + P.W) % P.W;
				X1 = ((X1 % P.W) + P.W) % P.W;
				Y0 = ((Y0 % P.H) + P.H) % P.H;
				Y1 = ((Y1 % P.H) + P.H) % P.H;
			}
			else
			{
				X0 = std::clamp(X0, 0, P.W - 1);
				X1 = std::clamp(X1, 0, P.W - 1);
				Y0 = std::clamp(Y0, 0, P.H - 1);
				Y1 = std::clamp(Y1, 0, P.H - 1);
			}
			const uint8_t* R0 = P.B.data() + static_cast<size_t>(Y0) * static_cast<size_t>(P.W) * 4;
			const uint8_t* R1 = P.B.data() + static_cast<size_t>(Y1) * static_cast<size_t>(P.W) * 4;
			const float W00 = (1.f - Ax) * (1.f - Ay), W10 = Ax * (1.f - Ay), W01 = (1.f - Ax) * Ay, W11 = Ax * Ay;
			for (int C = 0; C < 4; ++C) Out[C] = (W00 * R0[X0 * 4 + C] + W10 * R0[X1 * 4 + C] + W01 * R1[X0 * 4 + C] + W11 * R1[X1 * 4 + C]) * (1.f / 255.f);
		}
		/** Spots: how many of the picture's spots a step to the next pixel covers. */
		void See(float U, float V, float Spots, bool bRepeat, float Out[4]) const
		{
			const float Lv = std::clamp(std::log2(std::max(Spots, 1e-6f)), 0.0f, static_cast<float>(L.size() - 1));
			const size_t A = static_cast<size_t>(Lv), B = std::min(A + 1, L.size() - 1);
			const float T = Lv - static_cast<float>(A);
			One(L[A], U, V, bRepeat, Out);
			if (T < 0.02f || A == B) return;
			float Far[4];
			One(L[B], U, V, bRepeat, Far);
			for (int C = 0; C < 4; ++C) Out[C] += (Far[C] - Out[C]) * T;
		}
	};

	/** A .png read once (through tools/battle-fx/preview/unpack.py, its bytes kept unpacked in OutDir). */
	inline const Pic& PngOf(const std::string& Path)
	{
		static std::mutex Lock;
		static std::map<std::string, std::unique_ptr<Pic>> Kept;
		std::lock_guard<std::mutex> Hold(Lock);
		std::unique_ptr<Pic>& P = Kept[Path];
		if (P) return *P;
		P = std::make_unique<Pic>();
		std::error_code None;
		const auto Size = std::filesystem::file_size(Path, None);
		if (None)
		{
			std::fprintf(stderr, "land film: no picture %s\n", Path.c_str());
			return *P;
		}
		const std::string Raw = OutDir() + "/raw/" + std::filesystem::path(Path).stem().string() + "-" + std::to_string(Size) + ".raw";
		if (!Has(Raw))
		{
			const char* Unpack = std::getenv("LAND_FILM_UNPACK");
			const std::string Cmd = std::string("python3 -I '") + (Unpack ? Unpack : "unpack.py") + "' '" + Path + "' '" + Raw + ".part' && mv '" + Raw + ".part' '" + Raw + "'";
			if (std::system(Cmd.c_str()) != 0) std::fprintf(stderr, "land film: could not unpack %s\n", Path.c_str());
		}
		if (!P->Take(ReadFile(Raw))) std::fprintf(stderr, "land film: could not read %s\n", Raw.c_str());
		return *P;
	}

	/** A frame's camera and time, as the shot file gives them. */
	struct Shot
	{
		double T = 0.0;
		double Eye[3] = {}, Look[3] = {};
		double Fov = 40.0; // across, degrees
		double Roll = 0.0; // degrees, + the picture's right side down
		double Haze = 1.0;
	};

	/**
	 * The shot file. A line each, # a comment:
	 *   lens across | lens upright      what the angles are of (across; upright: of the picture's height)
	 *   heights field | heights ground  whether z is the field's own height or over the ground under the point (field)
	 *   T ex ey ez lx ly lz fov [roll]                 a frame: battle time, the eye, what it looks at, the angle, a roll
	 *   key N T ex ey ez lx ly lz fov [roll [haze]]    frame number N (from 0); the frames between keys run smoothly through
	 *   cut                             the keys after it are another shot: nothing runs smoothly across it
	 * Frames and keys are not mixed in one file. haze: how thick, times the battle's own (1).
	 */
	class Shots
	{
	public:
		std::vector<Shot> Frames;
		std::vector<int> Cuts; // (the first frames of the shots after the first)
		bool IsCut(int N) const { return std::find(Cuts.begin(), Cuts.end(), N) != Cuts.end(); }
		bool Read(const std::string& Path, double Aspect, const std::function<double(double, double)>& Ground, std::string& Why)
		{
			std::ifstream F(Path);
			if (!F)
			{
				Why = "cannot read " + Path;
				return false;
			}
			struct Key
			{
				int N = 0;
				Shot S;
			};
			std::vector<std::vector<Key>> Runs(1);
			std::string Line;
			bool bUpright = false, bGround = false;
			int At = 0;
			while (std::getline(F, Line))
			{
				++At;
				if (const size_t Hash = Line.find('#'); Hash != std::string::npos) Line.resize(Hash);
				std::istringstream I(Line);
				std::string Word;
				if (!(I >> Word)) continue;
				if (Word == "lens")
				{
					I >> Word;
					bUpright = Word == "upright" || Word == "vertical" || Word == "v";
					continue;
				}
				if (Word == "heights")
				{
					I >> Word;
					bGround = Word == "ground";
					continue;
				}
				if (Word == "cut")
				{
					if (!Runs.back().empty()) Runs.emplace_back();
					continue;
				}
				Key K;
				const bool bKey = Word == "key";
				if (bKey) I >> K.N >> K.S.T;
				else K.S.T = std::atof(Word.c_str());
				I >> K.S.Eye[0] >> K.S.Eye[1] >> K.S.Eye[2] >> K.S.Look[0] >> K.S.Look[1] >> K.S.Look[2] >> K.S.Fov;
				if (!I)
				{
					Why = Path + ", line " + std::to_string(At) + ": want T, the eye, the look and the angle";
					return false;
				}
				if (double V = 0.0; I >> V)
				{
					K.S.Roll = V;
					if (I >> V) K.S.Haze = V;
				}
				if (bGround)
				{
					K.S.Eye[2] += Ground(K.S.Eye[0], K.S.Eye[1]);
					K.S.Look[2] += Ground(K.S.Look[0], K.S.Look[1]);
				}
				if (bUpright) K.S.Fov = 2.0 * std::atan(std::tan(0.5 * K.S.Fov * 0.017453292519943295) * Aspect) / 0.017453292519943295;
				if (bKey) Runs.back().push_back(K);
				else Frames.push_back(K.S);
			}
			for (const std::vector<Key>& Run : Runs)
			{
				if (Run.empty()) continue;
				if (!Frames.empty()) Cuts.push_back(static_cast<int>(Frames.size()));
				auto Num = [](Shot& S, int C) -> double& {
					return C == 0 ? S.T : C < 4 ? S.Eye[C - 1] : C < 7 ? S.Look[C - 4] : C == 7 ? S.Fov : C == 8 ? S.Roll : S.Haze;
				};
				const size_t N = Run.size();
				for (size_t K = 0; K < N; ++K)
				{
					if (K + 1 == N)
					{
						Frames.push_back(Run[K].S);
						break;
					}
					const int From = Run[K].N, To = std::max(From + 1, Run[K + 1].N);
					for (int Fr = From; Fr < To; ++Fr)
					{
						Shot S;
						const double U = static_cast<double>(Fr - From) / (To - From);
						for (int C = 0; C < 10; ++C)
						{
							// (a curve through the keys that keeps its speed at each: the slopes by the keys either side of it, held so that
							// the time and a move never run back where the keys do not)
							auto V = [&](size_t J) { Shot Copy = Run[J].S; return Num(Copy, C); };
							auto Slope = [&](size_t J) {
								if (N < 2) return 0.0;
								const auto Step = [&](size_t A) { return (V(A + 1) - V(A)) / std::max(1, Run[A + 1].N - Run[A].N); };
								if (J == 0) return Step(0);
								if (J + 1 == N) return Step(N - 2);
								const double A = Step(J - 1), B = Step(J), Ha = Run[J].N - Run[J - 1].N, Hb = Run[J + 1].N - Run[J].N;
								if (A * B <= 0.0) return 0.0;
								const double M = (A * Hb + B * Ha) / std::max(1.0, Ha + Hb);
								return std::copysign(std::min(std::fabs(M), 3.0 * std::min(std::fabs(A), std::fabs(B))), A);
							};
							const double H = To - From, P0 = V(K), P1 = V(K + 1), M0 = Slope(K) * H, M1 = Slope(K + 1) * H;
							const double U2 = U * U, U3 = U2 * U;
							Num(S, C) = (2 * U3 - 3 * U2 + 1) * P0 + (U3 - 2 * U2 + U) * M0 + (-2 * U3 + 3 * U2) * P1 + (U3 - U2) * M1;
						}
						Frames.push_back(S);
					}
				}
			}
			if (Frames.empty()) Why = Path + " holds no frame";
			for (size_t K = 1; K < Frames.size(); ++K)
				if (Frames[K].T < Frames[K - 1].T - 1e-9)
				{
					Why = "the battle's time runs back at frame " + std::to_string(K) + " (" + std::to_string(Frames[K - 1].T) + " to " + std::to_string(Frames[K].T) + "): make two films of it";
					return false;
				}
			return !Frames.empty();
		}
	};
}
