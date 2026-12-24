// A pool of oil burning on the water, simulated: air, heat, oil vapour and soot on a grid, for the flames of the sea
// battle's fires (sheet.py takes their pictures; make_sheet.sh runs both). Not part of the game: it makes T_SeaFire.png once.
//
//     oil_fire <out folder> <cells across> <deep> <high> <frames to warm up> <frames to keep> <seed> [metres across] [whirl] [smoothing] [lift] [burns] [cools] [soots]
//
// Lift: how hard heat rises. Burns, cools and soots: how fast the vapour burns, how fast its heat shines away and how much
// soot it leaves; much soot from vapour that burns slowly is burning oil, black smoke with the flames bursting through it.
//
// One file a frame, g000.bin on (30 a second): three int32, the grid's size, then a byte a cell for heat, for soot and for
// vapour. How it works, one step at a time: vapour comes off the burning patches; where it meets heat it burns to more
// heat and to soot, and the gas swells; heat shines away and lifts the gas; the small whirls a coarse grid loses are put
// back; the air is made to flow round itself (project); and everything is carried along with it (Carry).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

		/** Carries a field along with the air for Dt (back along the flow, there and back again, so little is smeared; held
		 * to the range of what it came from), Keep of it left. What blows in from outside is clean air. */
		void Carry(const Field& From, Field& To, float Dt, float Keep)
		{
			const float C = Dt / Cell;
			EachCell([&](int I, int J, int K, size_t N) { Tmp[N] = Between(From, I - C * U[N], J - C * V[N], K - C * W[N]); });
			EachCell([&](int I, int J, int K, size_t N) {
				const float X = I - C * U[N], Y = J - C * V[N], Z = K - C * W[N];
				float Least = 0.0f, Most = 0.0f;
				Between(From, X, Y, Z, &Least, &Most);
				const float Back = Between(Tmp, I + C * U[N], J + C * V[N], K + C * W[N]);
				const bool bOutside = X < 0 || Y < 0 || Z > Nz - 1 || X > Nx - 1 || Y > Ny - 1;
				To[N] = bOutside ? 0.0f : Keep * std::clamp(Tmp[N] + 0.5f * (From[N] - Back), Least, Most);
			});
		}

		/** The air flows round itself: no cell fills or empties but by Swell; the sea below lets nothing through. */
		void Project(float Dt, int Rounds)
		{
			EachCell([&](int I, int J, int K, size_t N) {
				const float Right = I < Nx - 1 ? 0.5f * (U[N] + U[N + 1]) : U[N], LeftIn = I ? 0.5f * (U[N] + U[N - 1]) : U[N];
				const float Far = J < Ny - 1 ? 0.5f * (V[N] + V[N + Row]) : V[N], Near = J ? 0.5f * (V[N] + V[N - Row]) : V[N];
				const float Up = K < Nz - 1 ? 0.5f * (W[N] + W[N + Slab]) : W[N], Down = K ? 0.5f * (W[N] + W[N - Slab]) : 0.0f;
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

	/** One burning patch of the oil: where, how wide, and how it breathes. */
	struct Patch
	{
		float X, Y, Wide, Phase, Beat;
	};

	void Save(const std::string& Path, const Field& Heat, const Field& Soot, const Field& Vapour)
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
		const std::pair<const Field*, float> Three[3] = { { &Heat, 170.0f }, { &Soot, 170.0f }, { &Vapour, 200.0f } };
		for (const auto& [Of, Scale] : Three)
		{
			EachCell([&](int, int, int, size_t N) { Bytes[N] = static_cast<unsigned char>(std::clamp((*Of)[N] * Scale, 0.0f, 255.0f)); });
			std::fwrite(Bytes.data(), 1, Cells, File);
		}
		std::fclose(File);
	}
}

int main(int Count, char** Words)
{
	if (Count < 8)
	{
		std::fprintf(stderr, "usage: oil_fire <out folder> <across> <deep> <high> <warm-up frames> <frames> <seed> [metres] [whirl] [smoothing] [lift] [burns] [cools] [soots]\n");
		return 2;
	}
	const std::string Out = Words[1];
	Nx = std::atoi(Words[2]);
	Ny = std::atoi(Words[3]);
	Nz = std::atoi(Words[4]);
	const int WarmUp = std::atoi(Words[5]), Frames = std::atoi(Words[6]);
	Seed = static_cast<unsigned>(std::atoi(Words[7])) * 7919u + 1u;
	auto Given = [&](int Index, double Plain) { return static_cast<float>(Count > Index ? std::atof(Words[Index]) : Plain); };
	const float Across = Given(8, 30.0), Whirl = Given(9, 0.0), Smooth = Given(10, 0.02), Lift = Given(11, 20.0);
	const float Burns = Given(12, 1.9), Cools = Given(13, 1.5), Soots = Given(14, 1.8);
	Row = static_cast<size_t>(Nx);
	Slab = Row * static_cast<size_t>(Ny);
	Cells = Slab * static_cast<size_t>(Nz);
	Cell = Across / static_cast<float>(Nx);

	Air A;
	for (Field* F : { &A.U, &A.V, &A.W, &A.Press, &A.Swell, &A.Div, &A.Tmp })
	{
		F->assign(Cells, 0.0f);
	}
	Field Heat(Cells, 0.0f), Soot(Cells, 0.0f), Vapour(Cells, 0.0f), Next[6];
	for (Field& F : Next)
	{
		F.assign(Cells, 0.0f);
	}
	Field SpinX(Cells, 0.0f), SpinY(Cells, 0.0f), SpinZ(Cells, 0.0f), PushX(Cells, 0.0f), PushY(Cells, 0.0f), PushZ(Cells, 0.0f);

	// (a stretch of a burning slick: patches of every size side by side and behind one another, close enough that their
	// flames lean on each other, thinning out toward both ends)
	std::vector<Patch> Patches(static_cast<size_t>(std::max(6, static_cast<int>(Across * 0.8f))));
	for (size_t B = 0; B < Patches.size(); ++B)
	{
		const float Along = (static_cast<float>(B) + 0.5f) / static_cast<float>(Patches.size()) * 2 - 1;
		Patch& P = Patches[B];
		P.X = Across * (0.5f + 0.36f * Along + 0.05f * (Chance() - 0.5f));
		P.Y = static_cast<float>(Ny) * Cell * (0.5f + 0.56f * (Chance() - 0.5f));
		P.Wide = (0.55f + 2.1f * Chance() * Chance()) * (1.15f - 0.5f * Along * Along);
		P.Phase = 6.28f * Chance();
		P.Beat = 1.1f + 1.7f * Chance();
	}

	constexpr int StepsAFrame = 2;
	const float Dt = 1.0f / 60.0f;
	float Now = 0.0f;
	for (int Step = 0; Step < (WarmUp + Frames) * StepsAFrame; ++Step, Now += Dt)
	{
		// the oil's vapour, let in over each patch's lowest cells, breathing, and pushed about so that no tongue stands still
		for (int K = 0; K < std::min(3, Nz); ++K)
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
						const float Dx = X - P.X - 0.6f * std::sin(Now * 0.7f + P.Phase), Dy = Y - P.Y, R = P.Wide * (0.6f + 0.5f * Breath);
						const float In = 1 - (Dx * Dx + 1.4f * Dy * Dy) / (R * R);
						Much = In > 0 ? std::max(Much, std::min(1.0f, In * 2.5f) * Breath) : Much;
					}
					if (Much <= 0)
					{
						continue;
					}
					const float Coarse = std::sin(X * 2.3f + Now * 2.6f + Patches[0].Phase) * std::sin(Y * 2.9f - Now * 1.9f + Patches[1].Phase);
					const float Fine = std::sin(X * 5.9f - Now * 4.1f + Patches[2].Phase) * std::sin(Y * 6.7f + Now * 3.6f + Patches[3].Phase);
					const size_t N = At(I, J, K);
					A.U[N] += Dt * 14.0f * std::cos(Y * 2.9f + Now * 3.1f + Patches[4].Phase) * Much;
					A.V[N] += Dt * 14.0f * std::cos(X * 2.6f - Now * 2.7f + Patches[5].Phase) * Much;
					A.W[N] = std::max(A.W[N], Much);
					Vapour[N] = std::max(Vapour[N], Much * std::max(0.0f, 0.85f + 0.35f * Coarse + 0.30f * Fine));
					Heat[N] = std::max(Heat[N], 0.45f * Much);
				}
			}
		}
		// burning: vapour to heat and soot, the hot gas swelling; and heat shining away, the hotter the faster
		EachCell([&](int, int, int, size_t N) {
			const float Burnt = Vapour[N] * (1 - std::exp(-Burns * Dt * (0.35f + Heat[N])));
			Vapour[N] -= Burnt;
			Soot[N] += Soots * Burnt;
			const float Hot = Heat[N] + 2.1f * Burnt;
			Heat[N] = std::max(0.0f, Hot - Dt * Cools * (0.95f * Hot * Hot * Hot + 0.35f * Hot));
			A.Swell[N] = 1.5f * Burnt / Dt * 0.55f;
		});
		// the whirls: how the air spins at each cell, and a push toward where it spins most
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
			float Gx = A.Tmp[N + 1] - A.Tmp[N - 1], Gy = A.Tmp[N + Row] - A.Tmp[N - Row], Gz = A.Tmp[N + Slab] - A.Tmp[N - Slab];
			const float Long = std::sqrt(Gx * Gx + Gy * Gy + Gz * Gz) + 1e-5f;
			const float Much = 6.0f * Whirl * Cell * (0.25f + std::min(1.0f, Heat[N] * 1.2f + Soot[N] * 0.5f)) / Long;
			PushX[N] = Much * (Gy * SpinZ[N] - Gz * SpinY[N]);
			PushY[N] = Much * (Gz * SpinX[N] - Gx * SpinZ[N]);
			PushZ[N] = Much * (Gx * SpinY[N] - Gy * SpinX[N]);
		});
		// hot gas rises, soot weighs a little
		EachCell([&](int, int, int, size_t N) {
			A.U[N] += Dt * PushX[N];
			A.V[N] += Dt * PushY[N];
			A.W[N] += Dt * (PushZ[N] + Lift * Heat[N] - 0.35f * Soot[N]);
		});
		// and the air's own stickiness, so the speeds never tear at the grid
		for (Field* Speed : { &A.U, &A.V, &A.W })
		{
			const Field& Q = *Speed;
			EachCell([&](int I, int J, int K, size_t N) {
				const float Own = Q[N];
				A.Tmp[N] = Own + Smooth * ((I ? Q[N - 1] : Own) + (I < Nx - 1 ? Q[N + 1] : Own) + (J ? Q[N - Row] : Own) + (J < Ny - 1 ? Q[N + Row] : Own) + (K ? Q[N - Slab] : Own) + (K < Nz - 1 ? Q[N + Slab] : Own) - 6 * Own);
			});
			std::swap(*Speed, A.Tmp);
		}
		A.Project(Dt, 28);
		Field* const Carried[6] = { &Heat, &Vapour, &Soot, &A.U, &A.V, &A.W };
		const float Kept[6] = { 1.0f, 1.0f, 0.9985f, 0.9995f, 0.9995f, 0.9995f };
		for (int F = 0; F < 6; ++F)
		{
			A.Carry(*Carried[F], Next[F], Dt, Kept[F]);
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
			Save(Out + Name, Heat, Soot, Vapour);
		}
	}
	return 0;
}
