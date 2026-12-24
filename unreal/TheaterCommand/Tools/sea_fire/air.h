#pragma once
// Air on a grid, for the programs that simulate the pictures of the sea battle's fires (oil_fire.cpp, plume.cpp; not part of
// the game). Cells of one size, x across, y deep, z up. What blows in from outside is clean air at rest. The box either
// stands on the sea, which lets nothing through, or has no floor and no lid: what leaves at its top comes in at its foot
// (Endless), a stretch of something much longer.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SeaAir
{
	using Field = std::vector<float>;

	struct Box
	{
		int Nx = 0, Ny = 0, Nz = 0;
		size_t Row = 0, Slab = 0, Cells = 0; // (to the next cell deep, to the next cell up, cells in all)
		float Cell = 0.0f;                   // (a cell's side, metres)
		bool bEndless = false;

		void Set(int Across, int Deep, int High, float Side, bool bIsEndless)
		{
			Nx = Across;
			Ny = Deep;
			Nz = High;
			Row = static_cast<size_t>(Nx);
			Slab = Row * static_cast<size_t>(Ny);
			Cells = Slab * static_cast<size_t>(Nz);
			Cell = Side;
			bEndless = bIsEndless;
		}
		size_t At(int I, int J, int K) const { return static_cast<size_t>(K) * Slab + static_cast<size_t>(J) * Row + static_cast<size_t>(I); }
		int Above(int K) const { return K < Nz - 1 ? K + 1 : bEndless ? 0 : K; }
		int Below(int K) const { return K > 0 ? K - 1 : bEndless ? Nz - 1 : 0; }

		template <class Do>
		void EachCell(const Do& Work) const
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
		float Between(const Field& F, float X, float Y, float Z, float* Least = nullptr, float* Most = nullptr) const
		{
			X = std::clamp(X, 0.0f, static_cast<float>(Nx) - 1.001f);
			Y = std::clamp(Y, 0.0f, static_cast<float>(Ny) - 1.001f);
			const float High = static_cast<float>(Nz);
			Z = bEndless ? Z - High * std::floor(Z / High) : std::clamp(Z, 0.0f, High - 1.001f);
			const int I = static_cast<int>(X), J = static_cast<int>(Y), K = std::min(static_cast<int>(Z), Nz - 1);
			const float U = X - static_cast<float>(I), V = Y - static_cast<float>(J), W = Z - static_cast<float>(K);
			const float *P = &F[At(I, J, K)], *Q = &F[At(I, J, Above(K))];
			const float Eight[8] = { P[0], P[1], P[Row], P[Row + 1], Q[0], Q[1], Q[Row], Q[Row + 1] };
			if (Least)
			{
				*Least = *std::min_element(Eight, Eight + 8);
				*Most = *std::max_element(Eight, Eight + 8);
			}
			const float Low = (Eight[0] * (1 - U) + Eight[1] * U) * (1 - V) + (Eight[2] * (1 - U) + Eight[3] * U) * V;
			const float Up = (Eight[4] * (1 - U) + Eight[5] * U) * (1 - V) + (Eight[6] * (1 - U) + Eight[7] * U) * V;
			return Low * (1 - W) + Up * W;
		}
	};

	/** Its speeds (metres a second) and what moves them. Swell: how fast each cell's gas grows, a share a second. */
	struct Air : Box
	{
		Field U, V, W, Swell;

		void Begin(int Across, int Deep, int High, float Side, bool bIsEndless)
		{
			Set(Across, Deep, High, Side, bIsEndless);
			for (Field* F : { &U, &V, &W, &Swell, &Press, &Div, &Tmp, &SpinX, &SpinY, &SpinZ, &PushX, &PushY, &PushZ })
			{
				F->assign(Cells, 0.0f);
			}
			for (Field& F : Next)
			{
				F.assign(Cells, 0.0f);
			}
		}

		/** The small whirls a coarse grid loses, put back: a push round each, toward where the air spins most. Share(cell):
		 * how much of it there. */
		template <class Much>
		void Whirls(float Dt, float Strength, const Much& Share)
		{
			const float Half = 0.5f / Cell;
			EachCell([&](int I, int J, int K, size_t N) {
				if (I < 1 || J < 1 || I > Nx - 2 || J > Ny - 2 || (!bEndless && (K < 1 || K > Nz - 2)))
				{
					Tmp[N] = 0.0f;
					return;
				}
				const size_t Up = At(I, J, Above(K)), Down = At(I, J, Below(K));
				SpinX[N] = Half * (W[N + Row] - W[N - Row] - V[Up] + V[Down]);
				SpinY[N] = Half * (U[Up] - U[Down] - W[N + 1] + W[N - 1]);
				SpinZ[N] = Half * (V[N + 1] - V[N - 1] - U[N + Row] + U[N - Row]);
				Tmp[N] = std::sqrt(SpinX[N] * SpinX[N] + SpinY[N] * SpinY[N] + SpinZ[N] * SpinZ[N]);
			});
			EachCell([&](int I, int J, int K, size_t N) {
				if (I < 2 || J < 2 || I > Nx - 3 || J > Ny - 3 || (!bEndless && (K < 2 || K > Nz - 3)))
				{
					PushX[N] = PushY[N] = PushZ[N] = 0.0f;
					return;
				}
				const float Gx = Tmp[N + 1] - Tmp[N - 1], Gy = Tmp[N + Row] - Tmp[N - Row], Gz = Tmp[At(I, J, Above(K))] - Tmp[At(I, J, Below(K))];
				const float By = 6.0f * Strength * Cell * Share(N) / (std::sqrt(Gx * Gx + Gy * Gy + Gz * Gz) + 1e-5f);
				PushX[N] = By * (Gy * SpinZ[N] - Gz * SpinY[N]);
				PushY[N] = By * (Gz * SpinX[N] - Gx * SpinZ[N]);
				PushZ[N] = By * (Gx * SpinY[N] - Gy * SpinX[N]);
			});
			EachCell([&](int, int, int, size_t N) {
				U[N] += Dt * PushX[N];
				V[N] += Dt * PushY[N];
				W[N] += Dt * PushZ[N];
			});
		}

		/** The air's own stickiness, so the speeds never tear at the grid. */
		void Smooth(float By)
		{
			for (Field* Speed : { &U, &V, &W })
			{
				const Field& Q = *Speed;
				EachCell([&](int I, int J, int K, size_t N) {
					const float Own = Q[N];
					Tmp[N] = Own + By * ((I ? Q[N - 1] : Own) + (I < Nx - 1 ? Q[N + 1] : Own) + (J ? Q[N - Row] : Own) + (J < Ny - 1 ? Q[N + Row] : Own) + Q[At(I, J, Below(K))] + Q[At(I, J, Above(K))] - 6 * Own);
				});
				std::swap(*Speed, Tmp);
			}
		}

		/** The air flows round itself: no cell fills or empties but by Swell; the sea below lets nothing through. */
		void Project(float Dt, int Rounds)
		{
			EachCell([&](int I, int J, int K, size_t N) {
				const float Right = I < Nx - 1 ? 0.5f * (U[N] + U[N + 1]) : U[N], LeftIn = I ? 0.5f * (U[N] + U[N - 1]) : U[N];
				const float Far = J < Ny - 1 ? 0.5f * (V[N] + V[N + Row]) : V[N], Near = J ? 0.5f * (V[N] + V[N - Row]) : V[N];
				const float Up = 0.5f * (W[N] + W[At(I, J, Above(K))]), Down = K || bEndless ? 0.5f * (W[N] + W[At(I, J, Below(K))]) : 0.0f;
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
							const float Lid = K < Nz - 1 || bEndless ? Press[At(I, J, Above(K))] : 0, Floor = K || bEndless ? Press[At(I, J, Below(K))] : 0;
							const float Sum = (I ? Press[N - 1] : 0) + (I < Nx - 1 ? Press[N + 1] : 0) + (J ? Press[N - Row] : 0) + (J < Ny - 1 ? Press[N + Row] : 0) + Lid + Floor;
							Press[N] += Over * ((Sum - Div[N]) / (K || bEndless ? 6.0f : 5.0f) - Press[N]);
						}
					}
				}
			}
			const float C = Dt / Cell * 0.5f;
			EachCell([&](int I, int J, int K, size_t N) {
				U[N] -= C * ((I < Nx - 1 ? Press[N + 1] : 0) - (I ? Press[N - 1] : 0));
				V[N] -= C * ((J < Ny - 1 ? Press[N + Row] : 0) - (J ? Press[N - Row] : 0));
				W[N] -= C * ((K < Nz - 1 || bEndless ? Press[At(I, J, Above(K))] : 0) - Press[At(I, J, Below(K))]);
			});
		}

		/** Carries what floats in it, and its own speeds, along with it for Dt: back along the flow, there and back again, so
		 * little is smeared, each held to the range of what it came from. Kept: how much of each is left. */
		void Carry(std::vector<Field*> Floats, std::vector<float> Kept, float Dt)
		{
			for (Field* Speed : { &U, &V, &W })
			{
				Floats.push_back(Speed);
				Kept.push_back(0.9995f);
			}
			const float C = Dt / Cell;
			for (size_t F = 0; F < Floats.size(); ++F)
			{
				const Field& From = *Floats[F];
				Field& To = Next[F];
				const float Keep = Kept[F];
				EachCell([&](int I, int J, int K, size_t N) { Tmp[N] = Between(From, I - C * U[N], J - C * V[N], K - C * W[N]); });
				EachCell([&](int I, int J, int K, size_t N) {
					const float X = I - C * U[N], Y = J - C * V[N], Z = K - C * W[N];
					float Least = 0.0f, Most = 0.0f;
					Between(From, X, Y, Z, &Least, &Most);
					const float Back = Between(Tmp, I + C * U[N], J + C * V[N], K + C * W[N]);
					const bool bOutside = X < 0 || Y < 0 || X > Nx - 1 || Y > Ny - 1 || (!bEndless && Z > Nz - 1);
					To[N] = bOutside ? 0.0f : Keep * std::clamp(Tmp[N] + 0.5f * (From[N] - Back), Least, Most);
				});
			}
			for (size_t F = 0; F < Floats.size(); ++F) // (only once all are carried: they go with the same air)
			{
				std::swap(*Floats[F], Next[F]);
			}
		}

	private:
		Field Press, Div, Tmp, SpinX, SpinY, SpinZ, PushX, PushY, PushZ, Next[6];
	};
}
