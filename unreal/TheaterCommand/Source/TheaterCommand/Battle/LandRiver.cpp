#include "Battle/LandRiver.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace LandRiver
{
	using LandField::Mesh;
	using LandField::Rgb8;

	namespace
	{
		// ------------------------------------------------------------------ numbers

		uint64_t Mix(uint64_t H)
		{
			H ^= H >> 33;
			H *= 0xFF51AFD7ED558CCDull;
			H ^= H >> 33;
			H *= 0xC4CEB9FE1A85EC53ull;
			H ^= H >> 33;
			return H;
		}
		double Unit(uint64_t H) { return static_cast<double>(H >> 11) / 9007199254740992.0; }
		double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		double Smooth(double E0, double E1, double X)
		{
			const double T = std::clamp((X - E0) / (E1 - E0), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
		double Lattice(int64_t I, int64_t J, uint64_t Seed)
		{
			return Unit(Mix(static_cast<uint64_t>(I) * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(J) * 0xC2B2AE3D27D4EB4Full + Seed * 0x165667B19E3779F9ull)) * 2.0 - 1.0;
		}
		/** Smooth value noise, -1 to 1, its lattice one unit apart. */
		double Noise(double X, double Y, uint64_t Seed)
		{
			const double FX = std::floor(X), FY = std::floor(Y);
			const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY);
			const auto Fade = [](double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); };
			const double U = Fade(X - FX), V = Fade(Y - FY);
			return Lerp(Lerp(Lattice(I, J, Seed), Lattice(I + 1, J, Seed), U), Lerp(Lattice(I, J + 1, Seed), Lattice(I + 1, J + 1, Seed), U), V);
		}

		// ------------------------------------------------------------------ the river's own measures

		/** The water lies this far under the lowest bank near it. */
		constexpr double Under = 1.1;
		/** How far its bed falls to, metres under its level. */
		constexpr double Deepest = 1.9;
		/** Half the smoothing of the squares' edge: the river's line bends over some three squares, never at one's corner. */
		constexpr double Rounded = 10.0;
		/** The share of water about a place at which its edge runs: a little under a half, so that a river one square wide
		 * keeps two thirds of it. */
		constexpr double Edge = 0.42;
		/** Where the wandering edge of the water has a bank of its own to climb, at the least, metres. */
		constexpr double LeastBank = 0.55;

		uint8_t Byte(double V) { return static_cast<uint8_t>(std::clamp(std::lround(V), 0l, 255l)); }

		/** Each number the mean of those about it, Half to either side, along a row or a column. */
		void Blur(std::vector<float>& M, int NX, int NY, int Half)
		{
			const float Share = 1.0f / static_cast<float>(2 * Half + 1);
			std::vector<float> Line(static_cast<size_t>(std::max(NX, NY)));
			for (int J = 0; J < NY; ++J)
			{
				float* Row = &M[static_cast<size_t>(J) * NX];
				double Sum = 0.0;
				for (int K = -Half; K <= Half; ++K) Sum += Row[std::clamp(K, 0, NX - 1)];
				for (int I = 0; I < NX; ++I)
				{
					Line[static_cast<size_t>(I)] = static_cast<float>(Sum) * Share;
					Sum += Row[std::min(I + Half + 1, NX - 1)] - Row[std::max(I - Half, 0)];
				}
				std::copy(Line.begin(), Line.begin() + NX, Row);
			}
			for (int I = 0; I < NX; ++I)
			{
				auto At = [&](int J) -> float& { return M[static_cast<size_t>(std::clamp(J, 0, NY - 1)) * NX + I]; };
				double Sum = 0.0;
				for (int K = -Half; K <= Half; ++K) Sum += At(K);
				for (int J = 0; J < NY; ++J)
				{
					Line[static_cast<size_t>(J)] = static_cast<float>(Sum) * Share;
					Sum += At(J + Half + 1) - At(J - Half);
				}
				for (int J = 0; J < NY; ++J) At(J) = Line[static_cast<size_t>(J)];
			}
		}
	}

	// ====================================================================== where it lies

	double Water::Bilinear(const std::vector<float>& R, double X, double Y) const
	{
		const double U = (X - RX0) / Of.Res - 0.5, V = (Y - RY0) / Of.Res - 0.5;
		const int I = std::clamp(static_cast<int>(std::floor(U)), 0, NX - 2), J = std::clamp(static_cast<int>(std::floor(V)), 0, NY - 2);
		const double A = std::clamp(U - I, 0.0, 1.0), B = std::clamp(V - J, 0.0, 1.0);
		const float* P = &R[static_cast<size_t>(J) * NX + I];
		return Lerp(Lerp(P[0], P[1], A), Lerp(P[NX], P[NX + 1], A), B);
	}

	bool Water::Beyond(double X, double Y, int& Side, double& Far) const
	{
		const double Gone[4] = { -X, X - FW, -Y, Y - FH };
		Side = 0;
		for (int K = 1; K < 4; ++K)
			if (Gone[K] > Gone[Side]) Side = K;
		Far = Gone[Side];
		return Far > 0.0;
	}

	/** Out in the country a river keeps the way it left the field by for a few hundred metres, and winds. */
	double Water::Strays(int Side, double Far) const
	{
		const double Row = 17.3 * Side + 0.5;
		const double Wind = 95.0 * (Noise(Far / 430.0, Row, Of.Seed ^ 0x71E1) - Noise(0.0, Row, Of.Seed ^ 0x71E1)) + 26.0 * (Noise(Far / 150.0, Row, Of.Seed ^ 0x71E2) - Noise(0.0, Row, Of.Seed ^ 0x71E2));
		return Slope[Side] * 260.0 * (1.0 - std::exp(-Far / 260.0)) + Wind * Smooth(0.0, 320.0, Far);
	}

	void Water::Lay(const Plan& P, std::vector<double>& Height)
	{
		Of = P;
		D.clear();
		Out.clear();
		const int C = Of.Cols, R = Of.Rows;
		const size_t N = static_cast<size_t>(C) * R;
		if (C < 2 || R < 2 || Of.Wet.size() != N || Height.size() != N || std::find(Of.Wet.begin(), Of.Wet.end(), uint8_t{ 1 }) == Of.Wet.end()) return;
		FW = C * Of.Cell;
		FH = R * Of.Cell;
		auto Id = [C](int I, int J) { return static_cast<size_t>(J) * C + I; };

		// The level. Under each wet square's lowest bank within 150 m; the least of those over 200 m of river, and the mean
		// over as far again, so that the water nowhere stands over a bank and lies level to the eye.
		constexpr int Reaches = 6, Along = 8;
		std::vector<double> Low(N, std::numeric_limits<double>::infinity());
		double Least = std::numeric_limits<double>::infinity();
		for (int J = 0; J < R; ++J)
			for (int I = 0; I < C; ++I)
			{
				if (!Of.Wet[Id(I, J)]) continue;
				for (int B = std::max(0, J - Reaches); B <= std::min(R - 1, J + Reaches); ++B)
					for (int A = std::max(0, I - Reaches); A <= std::min(C - 1, I + Reaches); ++A)
						if (!Of.Wet[Id(A, B)]) Low[Id(I, J)] = std::min(Low[Id(I, J)], Height[Id(A, B)]);
				Least = std::min(Least, Low[Id(I, J)]);
			}
		if (!std::isfinite(Least)) return; // (nothing but water: no bank to lie under)
		std::vector<double> Lay0(N, Least - Under), Next(N, 0.0);
		for (int J = 0; J < R; ++J)
			for (int I = 0; I < C; ++I)
			{
				if (!Of.Wet[Id(I, J)]) continue;
				double Of1 = std::numeric_limits<double>::infinity();
				for (int B = std::max(0, J - Along); B <= std::min(R - 1, J + Along); ++B)
					for (int A = std::max(0, I - Along); A <= std::min(C - 1, I + Along); ++A)
						if (Of.Wet[Id(A, B)]) Of1 = std::min(Of1, Low[Id(A, B)]);
				Lay0[Id(I, J)] = std::isfinite(Of1) ? Of1 - Under : Least - Under;
			}
		High.assign(N, 0.0);
		for (int J = 0; J < R; ++J)
			for (int I = 0; I < C; ++I)
			{
				if (!Of.Wet[Id(I, J)]) continue;
				double Sum = 0.0, Many = 0.0;
				for (int B = std::max(0, J - Along); B <= std::min(R - 1, J + Along); ++B)
					for (int A = std::max(0, I - Along); A <= std::min(C - 1, I + Along); ++A)
						if (Of.Wet[Id(A, B)])
						{
							Sum += Lay0[Id(A, B)];
							Many += 1.0;
						}
				High[Id(I, J)] = Sum / Many;
			}
		// (spread to the dry squares about it, a ring at a time, so that a bank reads its own river's level; and the land
		// closed over the bed: a wet square's height the mean of what lies about it, over and over)
		std::vector<uint8_t> Has = Of.Wet;
		for (int Pass = 0; Pass < 6; ++Pass)
		{
			std::vector<uint8_t> Now = Has;
			for (int J = 0; J < R; ++J)
				for (int I = 0; I < C; ++I)
				{
					if (Has[Id(I, J)]) continue;
					double Sum = 0.0, Many = 0.0;
					for (int B = std::max(0, J - 1); B <= std::min(R - 1, J + 1); ++B)
						for (int A = std::max(0, I - 1); A <= std::min(C - 1, I + 1); ++A)
							if (Has[Id(A, B)])
							{
								Sum += High[Id(A, B)];
								Many += 1.0;
							}
					if (Many <= 0.0) continue;
					High[Id(I, J)] = Sum / Many;
					Now[Id(I, J)] = 1;
				}
			Has = Now;
		}
		for (size_t K = 0; K < N; ++K)
			if (Of.Wet[K]) Height[K] = High[K] + Under + 0.6;
		for (int Pass = 0; Pass < 24; ++Pass)
		{
			Next = Height;
			for (int J = 0; J < R; ++J)
				for (int I = 0; I < C; ++I)
				{
					if (!Of.Wet[Id(I, J)]) continue;
					Next[Id(I, J)] = 0.25 * (Height[Id(std::max(0, I - 1), J)] + Height[Id(std::min(C - 1, I + 1), J)] + Height[Id(I, std::max(0, J - 1))] + Height[Id(I, std::min(R - 1, J + 1))]);
				}
			Height.swap(Next);
		}

		// Which way it leaves the field by each side: the lean of its middle over the last squares.
		for (int Side = 0; Side < 4; ++Side)
		{
			const bool bAcross = Side < 2;
			const int Deep = bAcross ? C : R, Wide = bAcross ? R : C, Steps = std::min(6, Deep - 1);
			auto WetAt = [&](int In, int W) { return bAcross ? Of.Wet[Id(Side == 0 ? In : C - 1 - In, W)] : Of.Wet[Id(W, Side == 2 ? In : R - 1 - In)]; };
			// (the widest run of water on the edge, followed inward)
			int Best0 = -1, Best1 = -1;
			for (int W = 0; W < Wide;)
			{
				if (!WetAt(0, W))
				{
					++W;
					continue;
				}
				int E = W;
				while (E < Wide && WetAt(0, E)) ++E;
				if (E - W > Best1 - Best0) Best0 = W, Best1 = E;
				W = E;
			}
			Slope[Side] = 0.0;
			if (Best0 < 0 || Best1 - Best0 > 8) continue;
			double Middle = 0.5 * (Best0 + Best1 - 1);
			const double First = Middle;
			int Last = 0;
			for (int In = 1; In <= Steps; ++In)
			{
				double Sum = 0.0, Many = 0.0;
				for (int W = std::max(0, static_cast<int>(Middle) - 3); W <= std::min(Wide - 1, static_cast<int>(Middle) + 3); ++W)
					if (WetAt(In, W))
					{
						Sum += W;
						Many += 1.0;
					}
				if (Many <= 0.0) break;
				Middle = Sum / Many;
				Last = In;
			}
			if (Last > 0) Slope[Side] = std::clamp((First - Middle) / Last, -0.6, 0.6);
		}

		// The raster: the part of the field and its band that lies near the water.
		int I0 = C, I1 = -1, J0 = R, J1 = -1;
		for (int J = 0; J < R; ++J)
			for (int I = 0; I < C; ++I)
				if (Of.Wet[Id(I, J)])
				{
					I0 = std::min(I0, I);
					I1 = std::max(I1, I);
					J0 = std::min(J0, J);
					J1 = std::max(J1, J);
				}
		const double About = 2.0 * Of.Cell + Reach, Wander = 170.0;
		const bool bW = I0 == 0, bE = I1 == C - 1, bS = J0 == 0, bN = J1 == R - 1;
		double X0 = bW ? -Of.Band : std::max(-Of.Band, I0 * Of.Cell - About), X1 = bE ? FW + Of.Band : std::min(FW + Of.Band, (I1 + 1) * Of.Cell + About);
		double Y0 = bS ? -Of.Band : std::max(-Of.Band, J0 * Of.Cell - About), Y1 = bN ? FH + Of.Band : std::min(FH + Of.Band, (J1 + 1) * Of.Cell + About);
		if (bW || bE)
		{
			Y0 = std::max(-Of.Band, Y0 - Wander);
			Y1 = std::min(FH + Of.Band, Y1 + Wander);
		}
		if (bS || bN)
		{
			X0 = std::max(-Of.Band, X0 - Wander);
			X1 = std::min(FW + Of.Band, X1 + Wander);
		}
		RX0 = X0;
		RY0 = Y0;
		NX = std::max(4, static_cast<int>(std::lround((X1 - X0) / Of.Res)));
		NY = std::max(4, static_cast<int>(std::lround((Y1 - Y0) / Of.Res)));
		std::vector<float> M(static_cast<size_t>(NX) * NY, 0.0f);
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
			{
				double X = RX0 + (I + 0.5) * Of.Res, Y = RY0 + (J + 0.5) * Of.Res;
				int Side = 0;
				double Far = 0.0;
				if (Beyond(X, Y, Side, Far)) (Side < 2 ? Y : X) -= Strays(Side, Far);
				// (the squares' own lines a little out of true, as the raster of LandField has them)
				const double Wx = X + 5.0 * Noise(X / 40.0, Y / 40.0, Of.Seed ^ 0x71D1), Wy = Y + 5.0 * Noise(X / 40.0, Y / 40.0, Of.Seed ^ 0x71D2);
				const int CI = std::clamp(static_cast<int>(std::floor(Wx / Of.Cell)), 0, C - 1), CJ = std::clamp(static_cast<int>(std::floor(Wy / Of.Cell)), 0, R - 1);
				M[static_cast<size_t>(J) * NX + I] = Of.Wet[Id(CI, CJ)] ? 1.0f : 0.0f;
			}
		for (int Pass = 0; Pass < 3; ++Pass) Blur(M, NX, NY, std::max(1, static_cast<int>(std::lround(Rounded / Of.Res))));

		// How far each pixel lies from that line: the points where it crosses between two pixels, handed on from pixel to
		// pixel, each keeping the nearest.
		struct Pt
		{
			float X = 1e9f, Y = 1e9f;
		};
		std::vector<Pt> By(M.size());
		auto Offer = [&](int I, int J, float X, float Y) {
			Pt& Q = By[static_cast<size_t>(J) * NX + I];
			const float FI = static_cast<float>(I), FJ = static_cast<float>(J), DX = X - FI, DY = Y - FJ, EX = Q.X - FI, EY = Q.Y - FJ;
			if (DX * DX + DY * DY < EX * EX + EY * EY) Q = { X, Y };
		};
		const float Line = static_cast<float>(Edge);
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
			{
				const float A = M[static_cast<size_t>(J) * NX + I] - Line;
				if (I + 1 < NX)
				{
					const float B = M[static_cast<size_t>(J) * NX + I + 1] - Line;
					if ((A < 0.0f) != (B < 0.0f))
					{
						const float X = static_cast<float>(I) + A / (A - B);
						Offer(I, J, X, static_cast<float>(J));
						Offer(I + 1, J, X, static_cast<float>(J));
					}
				}
				if (J + 1 < NY)
				{
					const float B = M[static_cast<size_t>(J + 1) * NX + I] - Line;
					if ((A < 0.0f) != (B < 0.0f))
					{
						const float Y = static_cast<float>(J) + A / (A - B);
						Offer(I, J, static_cast<float>(I), Y);
						Offer(I, J + 1, static_cast<float>(I), Y);
					}
				}
			}
		auto From = [&](int I, int J, int DI, int DJ) {
			if (I + DI < 0 || J + DJ < 0 || I + DI >= NX || J + DJ >= NY) return;
			const Pt Q = By[static_cast<size_t>(J + DJ) * NX + I + DI];
			if (Q.X < 1e8f) Offer(I, J, Q.X, Q.Y);
		};
		for (int J = 0; J < NY; ++J)
		{
			for (int I = 0; I < NX; ++I)
			{
				From(I, J, -1, 0);
				From(I, J, 0, -1);
				From(I, J, -1, -1);
				From(I, J, 1, -1);
			}
			for (int I = NX - 1; I >= 0; --I) From(I, J, 1, 0);
		}
		for (int J = NY - 1; J >= 0; --J)
		{
			for (int I = NX - 1; I >= 0; --I)
			{
				From(I, J, 1, 0);
				From(I, J, 0, 1);
				From(I, J, 1, 1);
				From(I, J, -1, 1);
			}
			for (int I = 0; I < NX; ++I) From(I, J, -1, 0);
		}
		D.assign(M.size(), static_cast<float>(None));
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
			{
				const size_t K = static_cast<size_t>(J) * NX + I;
				if (By[K].X > 1e8f)
				{
					D[K] = static_cast<float>(M[K] >= Line ? -None : None);
					continue;
				}
				double Off = std::hypot(static_cast<double>(By[K].X) - I, static_cast<double>(By[K].Y) - J) * Of.Res * (M[K] >= Line ? -1.0 : 1.0);
				if (std::fabs(Off) < 2.0 * Reach)
				{
					// (no bank keeps a line: it is nibbled, and slumps out into the water)
					const double X = RX0 + (I + 0.5) * Of.Res, Y = RY0 + (J + 0.5) * Of.Res;
					Off += 1.5 * Noise(X / 14.0, Y / 14.0, Of.Seed ^ 0x71D3) + 0.7 * Noise(X / 5.5, Y / 5.5, Of.Seed ^ 0x71D4);
				}
				D[K] = static_cast<float>(Off);
			}

		// Which of the 25 m squares over the raster have water or a bank in them.
		CX = static_cast<int>(std::ceil(NX * Of.Res / 25.0)) + 1;
		CY = static_cast<int>(std::ceil(NY * Of.Res / 25.0)) + 1;
		Close.assign(static_cast<size_t>(CX) * CY, 0);
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
				if (D[static_cast<size_t>(J) * NX + I] < Reach + 2.0 * Of.Res)
				{
					const double X = (I + 0.5) * Of.Res, Y = (J + 0.5) * Of.Res;
					for (const double DX : { -Of.Res, Of.Res })
						for (const double DY : { -Of.Res, Of.Res })
							Close[static_cast<size_t>(std::clamp(static_cast<int>((Y + DY) / 25.0), 0, CY - 1)) * CX + std::clamp(static_cast<int>((X + DX) / 25.0), 0, CX - 1)] = 1;
				}

		// Where it leaves the band: each run of water along the raster's edge there.
		for (int Side = 0; Side < 4; ++Side)
		{
			if (!(Side == 0 ? bW : Side == 1 ? bE : Side == 2 ? bS : bN)) continue;
			const bool bAcross = Side < 2;
			const int Wide = bAcross ? NY : NX;
			auto Off1 = [&](int W) {
				const int I = bAcross ? (Side == 0 ? 0 : NX - 1) : W, J = bAcross ? W : (Side == 2 ? 0 : NY - 1);
				return D[static_cast<size_t>(J) * NX + I];
			};
			for (int W = 0; W < Wide;)
			{
				if (Off1(W) >= 0.0f)
				{
					++W;
					continue;
				}
				int E = W;
				while (E < Wide && Off1(E) < 0.0f) ++E;
				Arm A;
				A.Side = Side;
				const double Lo = (bAcross ? RY0 : RX0) + W * Of.Res, Hi = (bAcross ? RY0 : RX0) + E * Of.Res;
				A.At = 0.5 * (Lo + Hi) - Strays(Side, Of.Band);
				A.Half = 0.5 * (Hi - Lo);
				A.bWide = A.Half > 110.0;
				if (A.Half > 2.0) Out.push_back(A);
				W = E;
			}
		}
		for (Arm& A : Out)
		{
			const double AtX = A.Side == 0 ? 1.0 : A.Side == 1 ? FW - 1.0 : A.At, AtY = A.Side == 2 ? 1.0 : A.Side == 3 ? FH - 1.0 : A.At;
			A.High.assign(static_cast<size_t>(RunsOn / ArmStep) + 2, LevelIn(AtX, AtY));
		}
		Flow();
	}

	void Water::RunOn(const std::function<double(double X, double Y)>& Land)
	{
		for (Arm& A : Out)
		{
			// (as in the field: under the lowest of the land about it, and level to the eye; from the field's own level on)
			const size_t N = A.High.size();
			const double Here = A.High[0];
			std::vector<double> Low(N, std::numeric_limits<double>::infinity()), Under1(N, 0.0);
			for (size_t K = 0; K < N; ++K)
			{
				const double Far = Of.Band + static_cast<double>(K) * ArmStep, Mid = A.At + Strays(A.Side, Far);
				for (const double Off : { -A.Half - 14.0, 0.0, A.Half + 14.0 })
				{
					const double Lies = Mid + (A.bWide ? std::clamp(Off, -400.0, 400.0) : Off);
					const double X = A.Side == 0 ? -Far : A.Side == 1 ? FW + Far : Lies, Y = A.Side == 2 ? -Far : A.Side == 3 ? FH + Far : Lies;
					Low[K] = std::min(Low[K], Land(X, Y) - Under);
				}
			}
			auto Span = [N](size_t K, size_t By) { return std::pair<size_t, size_t>{ K > By ? K - By : 0, std::min(N - 1, K + By) }; };
			for (size_t K = 0; K < N; ++K)
			{
				const auto [From, To] = Span(K, 3);
				Under1[K] = *std::min_element(Low.begin() + static_cast<std::ptrdiff_t>(From), Low.begin() + static_cast<std::ptrdiff_t>(To) + 1);
			}
			for (size_t K = 0; K < N; ++K)
			{
				const auto [From, To] = Span(K, 3);
				double Sum = 0.0;
				for (size_t Q = From; Q <= To; ++Q) Sum += Under1[Q];
				A.High[K] = Lerp(Here, Sum / static_cast<double>(To - From + 1), Smooth(0.0, 6.0, static_cast<double>(K)));
			}
		}
	}

	double Water::ArmOff(const Arm& A, double X, double Y, double Far) const
	{
		const double Lies = A.Side < 2 ? Y : X;
		// (it narrows to nothing where the haze and the land have taken it)
		const double Left = A.bWide ? 1.0 : 1.0 - Smooth(0.72 * RunsOn, RunsOn, Far - Of.Band);
		if (Left <= 0.0) return None;
		return std::fabs(Lies - A.At - Strays(A.Side, Far)) - (A.Half + 6.0) * Left + 6.0;
	}

	const Water::Arm* Water::Nearest(double X, double Y, double& Off1, double& Far) const
	{
		int Side = 0;
		Off1 = None;
		if (!Beyond(X, Y, Side, Far) || Far < Of.Band || Far > Of.Band + RunsOn) return nullptr;
		const Arm* Best = nullptr;
		for (const Arm& A : Out)
		{
			if (A.Side != Side) continue;
			const double Here = ArmOff(A, X, Y, Far);
			if (Here >= Off1) continue;
			Off1 = Here;
			Best = &A;
		}
		return Best;
	}

	double Water::Off(double X, double Y) const
	{
		if (D.empty()) return None;
		if (Inside(X, Y))
		{
			if (!Close[static_cast<size_t>((Y - RY0) / 25.0) * CX + static_cast<size_t>((X - RX0) / 25.0)]) return None;
			return Bilinear(D, X, Y);
		}
		double Here = None, Far = 0.0;
		Nearest(X, Y, Here, Far);
		return Here;
	}

	double Water::LevelIn(double X, double Y) const
	{
		const double U = std::clamp(X / Of.Cell - 0.5, 0.0, Of.Cols - 1.0), V = std::clamp(Y / Of.Cell - 0.5, 0.0, Of.Rows - 1.0);
		const int I = std::min(static_cast<int>(U), Of.Cols - 2), J = std::min(static_cast<int>(V), Of.Rows - 2);
		const double* P = &High[static_cast<size_t>(J) * Of.Cols + I];
		// (a square too far from the water to have been told a level counts for nothing)
		const double A = U - I, B = V - J, W[4] = { (1.0 - A) * (1.0 - B), A * (1.0 - B), (1.0 - A) * B, A * B }, Z[4] = { P[0], P[1], P[Of.Cols], P[Of.Cols + 1] };
		return W[0] * Z[0] + W[1] * Z[1] + W[2] * Z[2] + W[3] * Z[3];
	}

	double Water::Level(double X, double Y) const
	{
		if (D.empty()) return 0.0;
		int Side = 0;
		double Far = 0.0, Off1 = None;
		if (Beyond(X, Y, Side, Far))
		{
			if (const Arm* A = Nearest(X, Y, Off1, Far))
			{
				const double T = std::clamp((Far - Of.Band) / ArmStep, 0.0, static_cast<double>(A->High.size()) - 1.001);
				const size_t K = static_cast<size_t>(T);
				return Lerp(A->High[K], A->High[K + 1], T - static_cast<double>(K));
			}
			(Side < 2 ? Y : X) -= Strays(Side, Far);
		}
		return LevelIn(X, Y);
	}

	double Water::Steep(double X, double Y) const
	{
		return std::max(Smooth(-0.12, 0.3, Noise(X / 62.0, Y / 62.0, Of.Seed ^ 0x71D5) + 0.35 * Noise(X / 19.0, Y / 19.0, Of.Seed ^ 0x71D6)), Quay(X, Y));
	}

	double Water::Quay(double X, double Y) const
	{
		if (Of.Built.empty()) return 0.0;
		const int I = static_cast<int>(std::floor(X / Of.Cell)), J = static_cast<int>(std::floor(Y / Of.Cell));
		double Best = 1e9;
		for (int B = std::max(0, J - 1); B <= std::min(Of.Rows - 1, J + 1); ++B)
			for (int A = std::max(0, I - 1); A <= std::min(Of.Cols - 1, I + 1); ++A)
			{
				if (!Of.Built[static_cast<size_t>(B) * Of.Cols + A]) continue;
				const double DX = std::max({ 0.0, A * Of.Cell - X, X - (A + 1) * Of.Cell }), DY = std::max({ 0.0, B * Of.Cell - Y, Y - (B + 1) * Of.Cell });
				Best = std::min(Best, DX * DX + DY * DY);
			}
		return Best > 400.0 ? 0.0 : Smooth(20.0, 9.0, std::sqrt(Best));
	}

	/**
	 * The ground by the water. In it, a bed that falls away: at once under a cut bank, over a dozen metres off a beach.
	 * Out of it, either the bank stands as the last flood left it, a face of earth a metre high with a foot of mud, and the
	 * field runs down to it; or it comes down gently and goes on under. Where the land beside it lies too low (out in the
	 * country, where nothing was laid for a river) it is given a bank to lie behind. By a town's houses the whole bank is one
	 * wall, and what stands behind it stands as it did.
	 */
	double Water::Cut(double X, double Y, double Z) const
	{
		const double Off1 = Off(X, Y);
		if (Off1 >= Reach) return Z;
		const double At = Level(X, Y), Face = Steep(X, Y);
		if (Off1 <= 0.0)
		{
			const double In = -Off1, Deep = Lerp(1.15, Deepest, Smooth(0.0, 11.0, In));
			const double Beach = Deep * (1.0 - std::exp(-In / 5.5)), Under1 = Deep * (1.0 - std::exp(-(In + 0.25) / 1.9));
			return At - Lerp(Beach, Under1, Face);
		}
		const double Bank = std::max(LeastBank, Z - At), Up = Off1 / Reach;
		const double Gentle = Bank * (0.12 * Up + 0.88 * Smooth(0.0, 1.0, Up));
		const double Lip = Lerp(std::min(0.8 * Bank, 1.0 + 0.35 * Noise(X / 8.0, Y / 8.0, Of.Seed ^ 0x71D7)), Bank, Quay(X, Y));
		const double Sheer = 0.12 * std::min(1.0, Off1 / 0.7) * Lip + 0.88 * Lip * Smooth(0.55, 1.75, Off1) + (Bank - Lip) * Smooth(1.2, Reach, Off1);
		return Lerp(At + Lerp(Gentle, Sheer, Face), Z, Smooth(0.6 * Reach, Reach, Off1));
	}

	// ====================================================================== which way it runs

	/**
	 * The way the water runs: from where the river comes into the country drawn here to where it leaves it, as water let
	 * into a channel spreads. How far each pixel lies from its mouth through the water, smoothed over and over within the
	 * banks; the water runs down that slope, along its banks and round what stands in it. A lake's lies still.
	 */
	void Water::Flow()
	{
		const size_t N = D.size();
		RunX.assign(N, 0.0f);
		RunY.assign(N, 0.0f);
		if (Out.empty()) return;
		// (its mouth: the end that lies lowest)
		const Arm* Mouth = &Out[0];
		for (const Arm& A : Out)
			if (!A.bWide && (Mouth->bWide || A.High[0] < Mouth->High[0])) Mouth = &A;
		if (Mouth->bWide) return;
		std::vector<float> Dist(N, 1e9f);
		auto Id = [this](int I, int J) { return static_cast<size_t>(J) * NX + I; };
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
			{
				const bool bRim = Mouth->Side == 0 ? I == 0 : Mouth->Side == 1 ? I == NX - 1 : Mouth->Side == 2 ? J == 0 : J == NY - 1;
				const double W = Mouth->Side < 2 ? RY0 + (J + 0.5) * Of.Res : RX0 + (I + 0.5) * Of.Res;
				if (bRim && D[Id(I, J)] < 0.0f && std::fabs(W - Mouth->At - Strays(Mouth->Side, Of.Band)) <= Mouth->Half + Of.Res) Dist[Id(I, J)] = 0.0f;
			}
		// (passes to and fro until no pixel is nearer than was thought: a river's few bends take a few)
		constexpr float Diagonal = 1.41421f;
		for (int Pass = 0; Pass < 24; ++Pass)
		{
			bool bMoved = false;
			auto Take = [&](int I, int J, int DI, int DJ, float Step) {
				if (I + DI < 0 || J + DJ < 0 || I + DI >= NX || J + DJ >= NY) return;
				float& Here = Dist[Id(I, J)];
				const float Asked = Dist[Id(I + DI, J + DJ)] + Step;
				if (Asked < Here - 1e-3f) Here = Asked, bMoved = true;
			};
			const bool bBack = Pass % 2 == 1;
			for (int Jj = 0; Jj < NY; ++Jj)
				for (int Way1 = 0; Way1 < 2; ++Way1)
					for (int Ii = 0; Ii < NX; ++Ii)
					{
						const int J = bBack ? NY - 1 - Jj : Jj, I = (Way1 == 1) != bBack ? NX - 1 - Ii : Ii;
						if (D[Id(I, J)] >= 0.0f) continue;
						const int S = (Way1 == 1) != bBack ? 1 : -1, T = bBack ? 1 : -1;
						Take(I, J, S, 0, 1.0f);
						Take(I, J, 0, T, 1.0f);
						Take(I, J, S, T, Diagonal);
						Take(I, J, -S, T, Diagonal);
					}
			if (!bMoved) break;
		}
		// (only the pixels it reached, listed once)
		std::vector<uint32_t> Wet;
		for (size_t K = 0; K < N; ++K)
			if (Dist[K] < 1e8f) Wet.push_back(static_cast<uint32_t>(K));
		std::vector<float> Next = Dist;
		const int Ways[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for (int Pass = 0; Pass < 90; ++Pass)
		{
			for (const uint32_t K : Wet)
			{
				const int I = static_cast<int>(K % static_cast<uint32_t>(NX)), J = static_cast<int>(K / static_cast<uint32_t>(NX));
				float Sum = 0.0f;
				int Many = 0;
				for (const auto& W : Ways)
				{
					if (I + W[0] < 0 || J + W[1] < 0 || I + W[0] >= NX || J + W[1] >= NY) continue;
					const float Has = Dist[Id(I + W[0], J + W[1])];
					if (Has > 1e8f) continue;
					Sum += Has;
					++Many;
				}
				// (the rim's pixels keep their own: the channel runs on past it)
				Next[K] = Many == 0 || I == 0 || J == 0 || I == NX - 1 || J == NY - 1 ? Dist[K] : 0.2f * Dist[K] + 0.8f * Sum / static_cast<float>(Many);
			}
			Dist.swap(Next);
		}
		for (const uint32_t K : Wet)
		{
			const int I = static_cast<int>(K % static_cast<uint32_t>(NX)), J = static_cast<int>(K / static_cast<uint32_t>(NX));
			auto Had = [&](int DI, int DJ) {
				if (I + DI < 0 || J + DJ < 0 || I + DI >= NX || J + DJ >= NY) return Dist[K];
				const float Has = Dist[Id(I + DI, J + DJ)];
				return Has > 1e8f ? Dist[K] : Has;
			};
			const float GX = Had(-1, 0) - Had(1, 0), GY = Had(0, -1) - Had(0, 1), L = std::hypot(GX, GY);
			if (L < 1e-4f) continue;
			RunX[K] = GX / L;
			RunY[K] = GY / L;
		}
		// (and carried a few metres up the bank, so that the edge itself is read as the water beside it)
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			const std::vector<float> WasX = RunX, WasY = RunY;
			for (int J = 1; J + 1 < NY; ++J)
				for (int I = 1; I + 1 < NX; ++I)
				{
					const size_t K = Id(I, J);
					if (WasX[K] != 0.0f || WasY[K] != 0.0f || D[K] > 10.0f) continue;
					float SX = 0.0f, SY = 0.0f;
					for (const auto& W : Ways)
					{
						SX += WasX[Id(I + W[0], J + W[1])];
						SY += WasY[Id(I + W[0], J + W[1])];
					}
					const float L = std::hypot(SX, SY);
					if (L < 1e-4f) continue;
					RunX[K] = SX / L;
					RunY[K] = SY / L;
				}
		}
	}

	void Water::Runs(double X, double Y, double& OutX, double& OutY) const
	{
		OutX = OutY = 0.0;
		if (D.empty()) return;
		int Side = 0;
		double Far = 0.0, Off1 = None;
		if (!Inside(X, Y) || Beyond(X, Y, Side, Far))
		{
			if (const Arm* A = Nearest(X, Y, Off1, Far))
			{
				// (along its own winding, the way it ran where it left)
				const double Lean = (Strays(A->Side, Far + 5.0) - Strays(A->Side, Far - 5.0)) / 10.0, L = 1.0 / std::hypot(1.0, Lean), Mid = A->At + Strays(A->Side, Of.Band);
				const double Ax = A->Side == 0 ? -L : A->Side == 1 ? L : Lean * L, Ay = A->Side == 2 ? -L : A->Side == 3 ? L : Lean * L;
				const double Ex = A->Side == 0 ? RX0 + 6.0 : A->Side == 1 ? RX0 + NX * Of.Res - 6.0 : Mid, Ey = A->Side == 2 ? RY0 + 6.0 : A->Side == 3 ? RY0 + NY * Of.Res - 6.0 : Mid;
				const double Went = Bilinear(RunX, Ex, Ey) * Ax + Bilinear(RunY, Ex, Ey) * Ay;
				OutX = Went > 0.0 ? Ax : Went < 0.0 ? -Ax : 0.0;
				OutY = Went > 0.0 ? Ay : Went < 0.0 ? -Ay : 0.0;
				return;
			}
			if (!Inside(X, Y)) return;
		}
		OutX = Bilinear(RunX, X, Y);
		OutY = Bilinear(RunY, X, Y);
		const double L = std::hypot(OutX, OutY);
		if (L < 0.2) OutX = OutY = 0.0;
		else OutX /= L, OutY /= L;
	}

	// ====================================================================== the sheet and its pictures

	Mesh Water::Sheet(const std::function<double(double X, double Y)>& Bed) const
	{
		Mesh Made;
		if (D.empty()) return Made;
		constexpr double Quad = 25.0 / 3.0, Under1 = 5.0; // (how far in under the bank it reaches)
		auto Put = [&](double X, double Y) {
			const double At = Level(X, Y);
			double Wx = 0.0, Wy = 0.0;
			Runs(X, Y, Wx, Wy);
			for (const double V : { X, Y, At }) Made.Positions.push_back(static_cast<float>(V));
			for (const float V : { 0.0f, 0.0f, 1.0f }) Made.Normals.push_back(V);
			Made.Colours.push_back(Rgb8{ Byte(128.0 + 127.0 * Wx), Byte(128.0 + 127.0 * Wy), Byte(102.0 * std::max(0.0, At - Bed(X, Y))) });
			return static_cast<uint32_t>(Made.Colours.size() - 1);
		};
		auto Four = [&Made](uint32_t A, uint32_t B, uint32_t C, uint32_t E) {
			for (const uint32_t K : { A, B, C, A, C, E }) Made.Triangles.push_back(K);
		};
		// In the field and its band, on one lattice.
		const int QX = static_cast<int>(std::ceil(NX * Of.Res / Quad - 1e-6)), QY = static_cast<int>(std::ceil(NY * Of.Res / Quad - 1e-6));
		const double SX = NX * Of.Res / QX, SY = NY * Of.Res / QY;
		std::vector<int64_t> Made1(static_cast<size_t>(QX + 1) * (QY + 1), -1);
		auto Corner = [&](int I, int J) {
			int64_t& Has = Made1[static_cast<size_t>(J) * (QX + 1) + I];
			if (Has < 0) Has = Put(RX0 + I * SX, RY0 + J * SY);
			return static_cast<uint32_t>(Has);
		};
		const int Px = static_cast<int>(std::ceil(SX / Of.Res)), Py = static_cast<int>(std::ceil(SY / Of.Res));
		for (int J = 0; J < QY; ++J)
			for (int I = 0; I < QX; ++I)
			{
				const int A0 = std::clamp(static_cast<int>(I * SX / Of.Res), 0, NX - 1), B0 = std::clamp(static_cast<int>(J * SY / Of.Res), 0, NY - 1);
				bool bWet = false;
				for (int B = B0; B <= std::min(NY - 1, B0 + Py) && !bWet; ++B)
					for (int A = A0; A <= std::min(NX - 1, A0 + Px) && !bWet; ++A) bWet = D[static_cast<size_t>(B) * NX + A] < Under1;
				if (bWet) Four(Corner(I, J), Corner(I + 1, J), Corner(I + 1, J + 1), Corner(I, J + 1));
			}
		// And on beyond it, across each arm.
		for (const Arm& A : Out)
		{
			const int Wide = A.bWide ? 12 : 4;
			std::vector<uint32_t> Was;
			for (double Gone = 0.0; Gone <= RunsOn; Gone += Gone < 900.0 ? 25.0 : 50.0)
			{
				const double Far = Of.Band + Gone, Mid = A.At + Strays(A.Side, Far);
				std::vector<uint32_t> Now;
				for (int K = 0; K <= Wide; ++K)
				{
					const double Lies = Mid + (A.Half + 14.0) * (2.0 * K / Wide - 1.0);
					Now.push_back(Put(A.Side == 0 ? -Far : A.Side == 1 ? FW + Far : Lies, A.Side == 2 ? -Far : A.Side == 3 ? FH + Far : Lies));
				}
				for (size_t K = 0; !Was.empty() && K + 1 < Now.size(); ++K)
				{
					// (turned to the sky whichever way the arm runs out)
					const bool bTurn = A.Side == 0 || A.Side == 3;
					if (bTurn) Four(Was[K], Was[K + 1], Now[K + 1], Now[K]);
					else Four(Was[K], Now[K], Now[K + 1], Was[K + 1]);
				}
				Was = Now;
			}
		}
		return Made;
	}

	Water::Place Water::PlaceOf(double Round, double Metre) const
	{
		Place At;
		if (D.empty()) return At;
		int I0 = NX, I1 = -1, J0 = NY, J1 = -1;
		for (int J = 0; J < NY; ++J)
			for (int I = 0; I < NX; ++I)
				if (D[static_cast<size_t>(J) * NX + I] < 0.0f)
				{
					I0 = std::min(I0, I);
					I1 = std::max(I1, I);
					J0 = std::min(J0, J);
					J1 = std::max(J1, J);
				}
		if (I1 < 0) return At;
		const double X0 = std::max(-Of.Band, RX0 + I0 * Of.Res - Round), X1 = std::min(FW + Of.Band, RX0 + (I1 + 1) * Of.Res + Round);
		const double Y0 = std::max(-Of.Band, RY0 + J0 * Of.Res - Round), Y1 = std::min(FH + Of.Band, RY0 + (J1 + 1) * Of.Res + Round);
		At.Metre = Metre;
		At.X0 = std::floor(X0 / Metre) * Metre;
		At.Y0 = std::floor(Y0 / Metre) * Metre;
		At.W = std::max(2, static_cast<int>(std::ceil((X1 - At.X0) / Metre)));
		At.H = std::max(2, static_cast<int>(std::ceil((Y1 - At.Y0) / Metre)));
		return At;
	}

	std::vector<uint8_t> Ripples(int Side)
	{
		const size_t N = static_cast<size_t>(Side) * static_cast<size_t>(Side);
		std::vector<uint8_t> Out(N * 4, 128);
		// (a whole number of each wave lies along either edge, so a table of one turn of the sine serves them all)
		std::vector<float> Turn(static_cast<size_t>(Side));
		for (int K = 0; K < Side; ++K) Turn[static_cast<size_t>(K)] = static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * K / Side));
		uint32_t Dice = 0x51D7348Bu;
		auto Roll = [&Dice]() {
			Dice ^= Dice << 13;
			Dice ^= Dice >> 17;
			Dice ^= Dice << 5;
			return static_cast<double>(Dice & 0xFFFFFFu) / 16777216.0;
		};
		for (int Set = 0; Set < 2; ++Set)
		{
			const int Waves = Set == 0 ? 40 : 64;
			const double Short = Set == 0 ? 3.0 : 7.0, Long = Set == 0 ? 15.0 : 44.0;
			std::vector<float> East(N, 0.0f), North(N, 0.0f);
			for (int W = 0; W < Waves; ++W)
			{
				const double Often = Short * std::pow(Long / Short, (W + Roll()) / Waves), Way = 6.283185307179586 * Roll();
				const int Kx = static_cast<int>(std::lround(Often * std::cos(Way))), Ky = static_cast<int>(std::lround(Often * std::sin(Way)));
				const double Real = std::hypot(Kx, Ky);
				if (Real < 1.0) continue;
				// (each length's slopes a little weaker than the one before it)
				const double Strong = std::pow(Real / Short, -0.35);
				const float Ex = static_cast<float>(Strong * Kx / Real), Ny = static_cast<float>(Strong * Ky / Real);
				const int From = static_cast<int>(Roll() * Side);
				size_t K = 0;
				for (int J = 0; J < Side; ++J)
				{
					unsigned At = static_cast<unsigned>(From + Ky * J);
					for (int I = 0; I < Side; ++I, ++K, At += static_cast<unsigned>(Kx))
					{
						const float S = Turn[At & static_cast<unsigned>(Side - 1)];
						East[K] += Ex * S;
						North[K] += Ny * S;
					}
				}
			}
			double Sum = 0.0;
			for (size_t K = 0; K < N; ++K) Sum += static_cast<double>(East[K]) * East[K] + static_cast<double>(North[K]) * North[K];
			const double Up = RippleMean / std::sqrt(Sum / (2.0 * static_cast<double>(N)));
			for (size_t K = 0; K < N; ++K)
			{
				Out[K * 4 + static_cast<size_t>(Set) * 2] = static_cast<uint8_t>(std::clamp(std::lround(128.0 + 127.0 * Up * East[K]), 1l, 255l));
				Out[K * 4 + static_cast<size_t>(Set) * 2 + 1] = static_cast<uint8_t>(std::clamp(std::lround(128.0 + 127.0 * Up * North[K]), 1l, 255l));
			}
		}
		return Out;
	}

	double SayClear(int W, int H, double Metre, std::vector<uint8_t>& Lies)
	{
		const size_t Wide = static_cast<size_t>(W), Deep = static_cast<size_t>(H), Row = Wide + 2;
		// The way from every point to the nearest that holds something, in steps of 12 straight on and 17 aslant: at most 13 of
		// them to a point's width of the way there as it is. (A rim of points without an end round it all, so that none is asked for.)
		constexpr int Straight = 12, Aslant = 17, AtMost = 13;
		std::vector<uint16_t> Off(Row * (Deep + 2), uint16_t{ 40000 });
		int Tallest = 0;
		for (size_t J = 0; J < Deep; ++J)
			for (size_t I = 0; I < Wide; ++I)
			{
				const int Top = Lies[(J * Wide + I) * 4 + 1];
				Tallest = std::max(Tallest, Top);
				if (Top > 0) Off[(J + 1) * Row + I + 1] = 0;
			}
		auto Nearer = [](uint16_t& Here, uint16_t Beside, uint16_t Left, uint16_t Middle, uint16_t Right) {
			Here = static_cast<uint16_t>(std::min({ static_cast<int>(Here), std::min(Beside, Middle) + Straight, std::min(Left, Right) + Aslant }));
		};
		for (size_t J = 1; J <= Deep; ++J)
			for (size_t K = J * Row + 1; K <= J * Row + Wide; ++K) Nearer(Off[K], Off[K - 1], Off[K - Row - 1], Off[K - Row], Off[K - Row + 1]);
		for (size_t J = Deep; J >= 1; --J)
			for (size_t K = J * Row + Wide; K > J * Row; --K) Nearer(Off[K], Off[K + 1], Off[K + Row + 1], Off[K + Row], Off[K + Row - 1]);
		// (the paint reads between four points, where it looks from as where it looks to: a slanting width of one off for either)
		constexpr double Between = 2.0 * 1.41422;
		for (size_t J = 0; J < Deep; ++J)
			for (size_t I = 0; I < Wide; ++I)
			{
				uint8_t* Lie = &Lies[(J * Wide + I) * 4];
				if (Lie[1] == 0) Lie[2] = static_cast<uint8_t>(std::clamp(static_cast<int>(2.0 * Metre * (Off[(J + 1) * Row + I + 1] / static_cast<double>(AtMost) - Between)), 0, 255));
			}
		return Tallest / 8.0;
	}
}
