// The fires of the land and air battles, simulated: air, heat, fuel vapour and soot on a grid, for the pictures of a
// burning vehicle's flames and of an aircraft's fire in its slipstream (sheet.py takes them; make_sheets.sh runs it all).
// Not part of the game: it makes T_LandFire.png and T_AirFire.png once. The method is Tools/sea_fire/oil_fire.cpp's, the
// burning slick's; these fires are ten times smaller, so they burn, cool and flicker faster, and one of them flies.
//
//     battle_fire wreck|slip <out folder> <cells across> <deep> <high> <frames to warm up> <frames to keep> <seed> [name=value ...]
//
// wreck: burning fuel two metres and more across on a deck, standing up in still air. slip: fire held in the lee of a round
// body, the air streaming past it; "up" in the grid is aft. Values: metres (across), whirl, smooth, lift, burns, cools,
// soots, swells, gives (how much vapour comes off), wide (the fire's or the body's width, m), wind (m/s, slip), steps (a frame), rate (frames a second).
//
// One file a frame, g000.bin on: three int32, the grid's size, then a byte a cell for heat and for soot.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int Nx = 0, Ny = 0, Nz = 0;
	size_t Cells = 0, Row = 0, Slab = 0; // (the grid: cells in all, to the next cell deep, to the next cell up)
	float Cell = 0.0f; // (a cell's side, metres)
	using Field = std::vector<float>;

	size_t At(int I, int J, int K)
	{
		return static_cast<size_t>(K) * Slab + static_cast<size_t>(J) * Row + static_cast<size_t>(I);
	}

	template <class Do>
	void EachCell(const Do& Work)
	{
#pragma omp parallel for schedule(static)
		for (int K = 0; K < Nz; ++K)
		{
			for (int J = 0; J < Ny; ++J)
			{
				for (int I = 0; I < Nx; ++I)
				{
					Work(I, J, K, At(I, J, K));
				}
			}
		}
	}

	/** A field between its cells, and, if asked, the least and most of the eight cells round that place. */
	float Between(const Field& F, float X, float Y, float Z, float* Least = nullptr, float* Most = nullptr)
	{
		X = std::clamp(X, 0.0f, static_cast<float>(Nx) - 1.001f);
		Y = std::clamp(Y, 0.0f, static_cast<float>(Ny) - 1.001f);
		Z = std::clamp(Z, 0.0f, static_cast<float>(Nz) - 1.001f);
		const int I = static_cast<int>(X), J = static_cast<int>(Y), K = static_cast<int>(Z);
		const float U = X - static_cast<float>(I), V = Y - static_cast<float>(J), W = Z - static_cast<float>(K);
		const float* P = &F[At(I, J, K)];
		const float Eight[8] = { P[0], P[1], P[Row], P[Row + 1], P[Slab], P[Slab + 1], P[Slab + Row], P[Slab + Row + 1] };
		if (Least)
		{
			*Least = *std::min_element(Eight, Eight + 8);
			*Most = *std::max_element(Eight, Eight + 8);
		}
		const float Low = (Eight[0] * (1 - U) + Eight[1] * U) * (1 - V) + (Eight[2] * (1 - U) + Eight[3] * U) * V;
		const float High = (Eight[4] * (1 - U) + Eight[5] * U) * (1 - V) + (Eight[6] * (1 - U) + Eight[7] * U) * V;
		return Low * (1 - W) + High * W;
	}

	struct Air
	{
		Field U, V, W, Press, Swell, Div, Tmp;
		std::vector<float> In; // (what blows in from below at each cell of the floor: nothing on a deck, the slipstream round a body)

		/** Carries a field along with the air for Dt (back along the flow, there and back again, so little is smeared; held
		 * to the range of what it came from), Keep of it left. What blows in from outside is Clean, but what comes up
		 * through the floor is From's own lowest cells where bFloor says so. */
		void Carry(const Field& From, Field& To, float Dt, float Keep, float Clean, bool bFloor)
		{
			const float C = Dt / Cell;
			EachCell([&](int I, int J, int K, size_t N) { Tmp[N] = Between(From, I - C * U[N], J - C * V[N], K - C * W[N]); });
			EachCell([&](int I, int J, int K, size_t N) {
				const float X = I - C * U[N], Y = J - C * V[N], Z = K - C * W[N];
				float Least = 0.0f, Most = 0.0f;
				Between(From, X, Y, Z, &Least, &Most);
				const float Back = Between(Tmp, I + C * U[N], J + C * V[N], K + C * W[N]);
				if (X < 0 || Y < 0 || Z > Nz - 1 || X > Nx - 1 || Y > Ny - 1)
				{
					To[N] = Clean;
				}
				else if (Z < 0 && bFloor)
				{
					To[N] = In[static_cast<size_t>(std::clamp(static_cast<int>(Y), 0, Ny - 1)) * Row + static_cast<size_t>(std::clamp(static_cast<int>(X), 0, Nx - 1))];
				}
				else
				{
					To[N] = Keep * std::clamp(Tmp[N] + 0.5f * (From[N] - Back), Least, Most);
				}
			});
		}

		/** The air flows round itself: no cell fills or empties but by Swell; through the floor comes In and no more. */
		void Project(float Dt, int Rounds)
		{
			EachCell([&](int I, int J, int K, size_t N) {
				const float Right = I < Nx - 1 ? 0.5f * (U[N] + U[N + 1]) : U[N], LeftIn = I ? 0.5f * (U[N] + U[N - 1]) : U[N];
				const float Far = J < Ny - 1 ? 0.5f * (V[N] + V[N + Row]) : V[N], Near = J ? 0.5f * (V[N] + V[N - Row]) : V[N];
				const float Up = K < Nz - 1 ? 0.5f * (W[N] + W[N + Slab]) : W[N], Down = K ? 0.5f * (W[N] + W[N - Slab]) : In[N];
				Div[N] = ((Right - LeftIn + Far - Near + Up - Down) / Cell - Swell[N]) * Cell * Cell / Dt;
			});
			const float Over = 1.7f;
			for (int Round = 0; Round < 2 * Rounds; ++Round)
			{
#pragma omp parallel for schedule(static)
				for (int K = 0; K < Nz; ++K)
				{
					for (int J = 0; J < Ny; ++J)
					{
						for (int I = (J + K + Round) & 1; I < Nx; I += 2) // (a chessboard: the black cells from the white, then the white)
						{
							const size_t N = At(I, J, K);
							const float Sum = (I ? Press[N - 1] : 0) + (I < Nx - 1 ? Press[N + 1] : 0) + (J ? Press[N - Row] : 0) + (J < Ny - 1 ? Press[N + Row] : 0) + (K < Nz - 1 ? Press[N + Slab] : 0) + (K ? Press[N - Slab] : 0);
							Press[N] += Over * ((Sum - Div[N]) / (K ? 6.0f : 5.0f) - Press[N]);
						}
					}
				}
			}
			const float C = Dt / Cell * 0.5f;
			EachCell([&](int I, int J, int K, size_t N) {
				U[N] -= C * ((I < Nx - 1 ? Press[N + 1] : 0) - (I ? Press[N - 1] : 0));
				V[N] -= C * ((J < Ny - 1 ? Press[N + Row] : 0) - (J ? Press[N - Row] : 0));
				W[N] -= C * ((K < Nz - 1 ? Press[N + Slab] : 0) - (K ? Press[N - Slab] : Press[N]));
			});
		}
	};

	unsigned Seed = 1;
	float Chance()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(Seed >> 8) / 16777216.0f;
	}

	/** A swell of the gusty air behind a blunt body: which way it runs, which way it pushes (across its run, so it squeezes
	 * nothing), and how fast it goes by. */
	struct Swirl
	{
		float Kx, Ky, Kz, Rate, Phase, Ax, Ay, Az;
	};

	/** Swirls of many sizes, Least to Most metres long, carried by at Speed. */
	std::vector<Swirl> SwirlsOf(int Count, float Least, float Most, float Speed)
	{
		std::vector<Swirl> All;
		for (int Index = 0; Index < Count; ++Index)
		{
			const float Long = Least * std::pow(Most / Least, (static_cast<float>(Index) + 0.5f) / static_cast<float>(Count)), K = 6.2832f / Long;
			const float Turn = 6.2832f * Chance(), Up = 2.0f * Chance() - 1.0f, Level = std::sqrt(std::max(0.0f, 1.0f - Up * Up));
			Swirl S{ K * Level * std::cos(Turn), K * Level * std::sin(Turn), K * Up, 0.0f, 6.2832f * Chance(), 0.0f, 0.0f, 0.0f };
			S.Rate = S.Kz * Speed + 0.25f * K * Speed * (Chance() - 0.5f);
			const float Bx = 2.0f * Chance() - 1.0f, By = 2.0f * Chance() - 1.0f, Bz = 2.0f * Chance() - 1.0f;
			S.Ax = S.Ky * Bz - S.Kz * By;
			S.Ay = S.Kz * Bx - S.Kx * Bz;
			S.Az = S.Kx * By - S.Ky * Bx;
			const float Size = std::sqrt(S.Ax * S.Ax + S.Ay * S.Ay + S.Az * S.Az) + 1e-6f, Push = std::pow(Long / Most, 0.33f) / Size;
			S.Ax *= Push;
			S.Ay *= Push;
			S.Az *= Push;
			All.push_back(S);
		}
		return All;
	}

	/** One burning patch: where, how wide, and how it breathes. */
	struct Patch
	{
		float X, Y, Wide, Phase, Beat;
	};

	void Save(const std::string& Path, const Field& Heat, const Field& Soot)
	{
		std::FILE* File = std::fopen(Path.c_str(), "wb");
		if (!File)
		{
			std::fprintf(stderr, "cannot write %s\n", Path.c_str());
			std::exit(1);
		}
		const int Size[3] = { Nx, Ny, Nz };
		std::fwrite(Size, sizeof(int), 3, File);
		std::vector<unsigned char> Bytes(Cells);
		for (const Field* Of : { &Heat, &Soot })
		{
			EachCell([&](int, int, int, size_t N) { Bytes[N] = static_cast<unsigned char>(std::clamp((*Of)[N] * 170.0f, 0.0f, 255.0f)); });
			std::fwrite(Bytes.data(), 1, Cells, File);
		}
		std::fclose(File);
	}
}

int main(int Count, char** Words)
{
	if (Count < 9 || (std::string(Words[1]) != "wreck" && std::string(Words[1]) != "slip"))
	{
		std::fprintf(stderr, "usage: battle_fire wreck|slip <out folder> <across> <deep> <high> <warm-up frames> <frames> <seed> [name=value ...]\n");
		return 2;
	}
	const bool bSlip = std::string(Words[1]) == "slip";
	const std::string Out = Words[2];
	Nx = std::atoi(Words[3]);
	Ny = std::atoi(Words[4]);
	Nz = std::atoi(Words[5]);
	const int WarmUp = std::atoi(Words[6]), Frames = std::atoi(Words[7]);
	Seed = static_cast<unsigned>(std::atoi(Words[8])) * 7919u + 1u;
	std::map<std::string, float> Told;
	for (int Index = 9; Index < Count; ++Index)
	{
		const std::string Word = Words[Index];
		const size_t Is = Word.find('=');
		if (Is == std::string::npos)
		{
			std::fprintf(stderr, "name=value, not %s\n", Word.c_str());
			return 2;
		}
		Told[Word.substr(0, Is)] = static_cast<float>(std::atof(Word.c_str() + Is + 1));
	}
	auto Given = [&](const char* Name, float Plain) { return Told.count(Name) ? Told[Name] : Plain; };
	const float Across = Given("metres", bSlip ? 4.4f : 6.5f), Whirl = Given("whirl", bSlip ? 0.03f : 0.15f), Smooth = Given("smooth", 0.008f), Lift = Given("lift", bSlip ? 0.0f : 30.0f);
	const float Burns = Given("burns", bSlip ? 7.0f : 3.2f), Cools = Given("cools", bSlip ? 2.6f : 2.2f), Soots = Given("soots", bSlip ? 1.3f : 1.4f), Gives = Given("gives", bSlip ? 1.2f : 1.0f), Swells = Given("swells", bSlip ? 0.3f : 0.8f);
	const float Wide = Given("wide", bSlip ? 0.75f : 2.2f), Speed = bSlip ? Given("wind", 20.0f) : 0.0f;
	const int StepsAFrame = static_cast<int>(Given("steps", 2.0f));
	Row = static_cast<size_t>(Nx);
	Slab = Row * static_cast<size_t>(Ny);
	Cells = Slab * static_cast<size_t>(Nz);
	Cell = Across / static_cast<float>(Nx);
	const float Deep = static_cast<float>(Ny) * Cell;

	Air A;
	for (Field* F : { &A.U, &A.V, &A.W, &A.Press, &A.Swell, &A.Div, &A.Tmp })
	{
		F->assign(Cells, 0.0f);
	}
	A.In.assign(Slab, 0.0f);
	std::fill(A.W.begin(), A.W.end(), Speed);
	Field Heat(Cells, 0.0f), Soot(Cells, 0.0f), Vapour(Cells, 0.0f), Next[6];
	for (Field& F : Next)
	{
		F.assign(Cells, 0.0f);
	}
	Field SpinX(Cells, 0.0f), SpinY(Cells, 0.0f), SpinZ(Cells, 0.0f), PushX(Cells, 0.0f), PushY(Cells, 0.0f), PushZ(Cells, 0.0f);

	// (patches of every size close together, their flames leaning on each other: over the fire's width on a deck, in the lee
	// of the body in a slipstream)
	std::vector<Patch> Patches(bSlip ? 7 : 9);
	for (size_t B = 0; B < Patches.size(); ++B)
	{
		const float Way = 2.399963f * static_cast<float>(B) + 0.8f * Chance(), Off = std::sqrt((static_cast<float>(B) + 0.4f * Chance()) / static_cast<float>(Patches.size()));
		Patch& P = Patches[B];
		P.X = 0.5f * Across + 0.5f * Wide * 0.8f * Off * std::cos(Way);
		P.Y = 0.5f * Deep + 0.5f * Wide * 0.8f * Off * std::sin(Way);
		P.Wide = Wide * (0.14f + 0.16f * Chance()) * (1.15f - 0.4f * Off);
		P.Phase = 6.28f * Chance();
		P.Beat = 3.0f + 4.5f * Chance();
	}
	const float Rough = Given("rough", bSlip ? 60.0f : 0.0f), Torn = Given("torn", bSlip ? 0.8f : 0.0f), RoughFor = 0.16f * static_cast<float>(Nz) * Cell;
	const std::vector<Swirl> Swirls = SwirlsOf(14, 0.12f * Wide, 1.1f * Wide, 0.5f * Speed), Rags = SwirlsOf(6, 0.25f * Wide, 1.3f * Wide, 0.5f * Speed);
	const float Fine = 2.2f / Wide, Quick = bSlip ? 31.0f : 7.1f; // (the unevenness of the vapour, finer on a smaller fire; how fast it is pushed to and fro)

	const float Dt = 1.0f / (Given("rate", bSlip ? 60.0f : 30.0f) * static_cast<float>(StepsAFrame));
	float Now = 0.0f;
	for (int Step = 0; Step < (WarmUp + Frames) * StepsAFrame; ++Step, Now += Dt)
	{
		if (bSlip)
		{
			// (the slipstream comes in round the body and not through it, gusting a little here and there)
			for (int J = 0; J < Ny; ++J)
			{
				for (int I = 0; I < Nx; ++I)
				{
					const float X = (static_cast<float>(I) + 0.5f) * Cell - 0.5f * Across, Y = (static_cast<float>(J) + 0.5f) * Cell - 0.5f * Deep;
					const float Lee = std::clamp((std::sqrt(X * X + Y * Y) - 0.5f * Wide) / (0.12f * Wide) + 0.5f, 0.0f, 1.0f);
					const float Gust = 1.0f + 0.10f * std::sin(X * 5.0f + Now * 23.0f) * std::sin(Y * 6.0f - Now * 17.0f);
					A.In[static_cast<size_t>(J) * Row + static_cast<size_t>(I)] = Speed * Lee * Gust;
				}
			}
		}
		// the fuel's vapour, let in over each patch's lowest cells, breathing, and pushed about so that no tongue stands still
		// (in a slipstream each step's gout shows as a tooth along the flame's edge: sheet.py draws them out along the wind)
		for (int K = 0; K < std::min(bSlip ? 6 : 3, Nz); ++K)
		{
			for (int J = 0; J < Ny; ++J)
			{
				for (int I = 0; I < Nx; ++I)
				{
					const float X = (static_cast<float>(I) + 0.5f) * Cell, Y = (static_cast<float>(J) + 0.5f) * Cell;
					float Much = 0.0f;
					for (const Patch& P : Patches)
					{
						const float Breath = 0.65f + 0.35f * std::sin(P.Phase + Now * P.Beat) + 0.25f * std::sin(2.3f * P.Phase + Now * P.Beat * 2.7f);
						const float Dx = X - P.X - 0.07f * Wide * std::sin(Now * 2.0f + P.Phase), Dy = Y - P.Y, R = P.Wide * (0.75f + 0.4f * Breath);
						const float In = 1 - (Dx * Dx + Dy * Dy) / (R * R);
						Much = In > 0 ? std::max(Much, std::min(1.0f, In * 2.5f) * Breath) : Much;
					}
					if (Much <= 0)
					{
						continue;
					}
					const float Coarse = std::sin(Fine * X * 4.3f + Now * 5.6f + Patches[0].Phase) * std::sin(Fine * Y * 4.9f - Now * 4.9f + Patches[1].Phase);
					const float Small = std::sin(Fine * X * 9.9f - Now * 9.1f + Patches[2].Phase) * std::sin(Fine * Y * 10.7f + Now * 8.6f + Patches[3].Phase);
					const size_t N = At(I, J, K);
					const float Shove = bSlip ? 0.0f : 18.0f;
					float Whole = 1.0f;
					if (Torn > 0.0f) // (the fuel comes off in gouts, so the flame is torn into tongues)
					{
						float Sum = 0.0f;
						for (const Swirl& S : Rags)
						{
							Sum += std::sin(S.Kx * X + S.Ky * Y + S.Kz * static_cast<float>(K) * Cell - S.Rate * Now + S.Phase);
						}
						Whole = std::clamp(1.0f - Torn * (0.5f - 0.6f * Sum), 0.0f, 1.3f);
					}
					A.U[N] += Dt * Shove * std::cos(Fine * Y * 4.9f + Now * Quick + Patches[4].Phase) * Much;
					A.V[N] += Dt * Shove * std::cos(Fine * X * 4.6f - Now * 0.94f * Quick + Patches[5].Phase) * Much;
					A.W[N] = std::max(A.W[N], bSlip ? 0.12f * Speed * Much : 0.8f * Much);
					Vapour[N] = std::max(Vapour[N], Gives * Much * Whole * std::max(0.0f, 0.85f + 0.35f * Coarse + 0.30f * Small));
					Heat[N] = std::max(Heat[N], 0.45f * Much);
				}
			}
		}
		if (Rough > 0.0f)
		{
			// (the broken air in the body's lee: the swirls push the fire about over its first part, and it tears itself on)
			EachCell([&](int I, int J, int K, size_t N) {
				const float X = (static_cast<float>(I) + 0.5f) * Cell, Y = (static_cast<float>(J) + 0.5f) * Cell, Z = static_cast<float>(K) * Cell;
				const float Dx = X - 0.5f * Across, Dy = Y - 0.5f * Deep, Off = std::sqrt(Dx * Dx + Dy * Dy);
				const float Much = Dt * Rough * std::clamp((RoughFor - Z) / (0.4f * RoughFor), 0.0f, 1.0f) * std::clamp((0.75f * Wide - Off) / (0.25f * Wide), 0.0f, 1.0f);
				if (Much <= 0.0f)
				{
					return;
				}
				for (const Swirl& S : Swirls)
				{
					const float Is = Much * std::cos(S.Kx * X + S.Ky * Y + S.Kz * Z - S.Rate * Now + S.Phase);
					A.U[N] += Is * S.Ax;
					A.V[N] += Is * S.Ay;
					A.W[N] += Is * S.Az;
				}
			});
		}
		// burning: vapour to heat and soot, the hot gas swelling; and heat shining away, the hotter the faster
		EachCell([&](int, int, int, size_t N) {
			const float Burnt = Vapour[N] * (1 - std::exp(-Burns * Dt * (0.35f + Heat[N])));
			Vapour[N] -= Burnt;
			Soot[N] += Soots * Burnt;
			const float Hot = Heat[N] + 2.1f * Burnt;
			Heat[N] = std::max(0.0f, Hot - Dt * Cools * (0.95f * Hot * Hot * Hot + 0.35f * Hot));
			A.Swell[N] = Swells * Burnt / Dt;
		});
		// the whirls: how the air spins at each cell, and a push toward where it spins most
		if (Whirl > 0.0f)
		{
			const float Half = 0.5f / Cell;
			EachCell([&](int I, int J, int K, size_t N) {
				if (I < 1 || J < 1 || K < 1 || I > Nx - 2 || J > Ny - 2 || K > Nz - 2)
				{
					A.Tmp[N] = 0.0f;
					return;
				}
				SpinX[N] = Half * (A.W[N + Row] - A.W[N - Row] - A.V[N + Slab] + A.V[N - Slab]);
				SpinY[N] = Half * (A.U[N + Slab] - A.U[N - Slab] - A.W[N + 1] + A.W[N - 1]);
				SpinZ[N] = Half * (A.V[N + 1] - A.V[N - 1] - A.U[N + Row] + A.U[N - Row]);
				A.Tmp[N] = std::sqrt(SpinX[N] * SpinX[N] + SpinY[N] * SpinY[N] + SpinZ[N] * SpinZ[N]);
			});
			EachCell([&](int I, int J, int K, size_t N) {
				if (I < 2 || J < 2 || K < 2 || I > Nx - 3 || J > Ny - 3 || K > Nz - 3)
				{
					PushX[N] = PushY[N] = PushZ[N] = 0.0f;
					return;
				}
				const float Gx = A.Tmp[N + 1] - A.Tmp[N - 1], Gy = A.Tmp[N + Row] - A.Tmp[N - Row], Gz = A.Tmp[N + Slab] - A.Tmp[N - Slab];
				const float Long = std::sqrt(Gx * Gx + Gy * Gy + Gz * Gz) + 1e-5f;
				const float Much = 6.0f * Whirl * Cell * (0.25f + std::min(1.0f, Heat[N] * 1.2f + Soot[N] * 0.5f)) / Long;
				PushX[N] = Much * (Gy * SpinZ[N] - Gz * SpinY[N]);
				PushY[N] = Much * (Gz * SpinX[N] - Gx * SpinZ[N]);
				PushZ[N] = Much * (Gx * SpinY[N] - Gy * SpinX[N]);
			});
		}
		// hot gas rises, soot weighs a little
		EachCell([&](int, int, int, size_t N) {
			A.U[N] += Dt * PushX[N];
			A.V[N] += Dt * PushY[N];
			A.W[N] += Dt * (PushZ[N] + Lift * Heat[N] - (Lift > 0.0f ? 0.35f * Soot[N] : 0.0f));
		});
		// and the air's own stickiness, so the speeds never tear at the grid
		for (Field* Way : { &A.U, &A.V, &A.W })
		{
			const Field& Q = *Way;
			EachCell([&](int I, int J, int K, size_t N) {
				const float Own = Q[N];
				A.Tmp[N] = Own + Smooth * ((I ? Q[N - 1] : Own) + (I < Nx - 1 ? Q[N + 1] : Own) + (J ? Q[N - Row] : Own) + (J < Ny - 1 ? Q[N + Row] : Own) + (K ? Q[N - Slab] : Own) + (K < Nz - 1 ? Q[N + Slab] : Own) - 6 * Own);
			});
			std::swap(*Way, A.Tmp);
		}
		A.Project(Dt, 28);
		Field* const Carried[6] = { &Heat, &Vapour, &Soot, &A.U, &A.V, &A.W };
		const float Kept[6] = { 1.0f, 1.0f, 0.9985f, 0.9995f, 0.9995f, 0.9995f };
		for (int F = 0; F < 6; ++F)
		{
			A.Carry(*Carried[F], Next[F], Dt, F == 5 && bSlip ? 1.0f : Kept[F], F == 5 ? Speed : 0.0f, F == 5);
		}
		for (int F = 0; F < 6; ++F) // (only once all six are carried: they go with the same air)
		{
			std::swap(*Carried[F], Next[F]);
		}
		const int Frame = Step / StepsAFrame - WarmUp;
		if (Step % StepsAFrame == StepsAFrame - 1 && Frame >= 0)
		{
			char Name[32];
			std::snprintf(Name, sizeof(Name), "/g%03d.bin", Frame);
			Save(Out + Name, Heat, Soot);
		}
	}
	return 0;
}
