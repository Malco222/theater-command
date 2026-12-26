#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

/**
 * (Release 2, tc.Map.TrueShips; Brian, 23 December 2026: "remember i want it to be gritty and dark not pristine", and of the
 * campaign map: "i want this to look like a 3d movie production".) HOW A SHIP OF THE CAMPAIGN MAP IS SHADED. Seen from as far
 * as the map's camera, the sea battles' ships are flat strips of one bright colour: a deck is two hundred metres of fresh
 * planks, and nothing darkens where a turret stands on it. Here her decks are cut into pieces of a few metres and worn
 * unevenly, and every point of her is darkened by what stands over and round it: under the guns, at the foot of the bridge,
 * below the edge of a flight deck. It is light and wear alone: her paint stays clean, with no rust and no dirt.
 *
 * Plain numbers without Unreal, so that Tools/true_ships can shade a ship and test it. Metres, X along her, Z up.
 */
namespace TheaterMapShips
{
	struct FShape
	{
		std::vector<std::array<double, 3>> Points, Facings;
		std::vector<std::array<uint8_t, 4>> Paints;
		std::vector<int32_t> Triangles;
		std::vector<uint8_t> Moves; // (which moving part a point belongs to, where that is told: a face never has points of two)
	};

	constexpr double Cell = 5.0;   // (how long a side of a deck's piece may be)
	constexpr double Level = 0.92; // (a face that looks up this squarely is a deck)

	/**
	 * Her decks cut up: a side longer than Cell is halved until none is. Whether a side is cut hangs on the side alone, so two
	 * faces that share it cut it at the same place and no gap opens between them.
	 */
	inline void CutDecks(FShape& S)
	{
		std::vector<int32_t> Done, Left;
		std::map<std::pair<int32_t, int32_t>, int32_t> Middles;
		auto Long = [&S](int32_t A, int32_t B) { const auto& P = S.Points[A]; const auto& Q = S.Points[B]; return std::hypot(P[0] - Q[0], P[1] - Q[1], P[2] - Q[2]); };
		auto Middle = [&S, &Middles](int32_t A, int32_t B)
		{
			const auto Found = Middles.try_emplace(std::minmax(A, B), static_cast<int32_t>(S.Points.size()));
			if (Found.second)
			{
				std::array<double, 3> At, Way;
				std::array<uint8_t, 4> Paint;
				for (size_t K = 0; K < 3; ++K)
				{
					At[K] = 0.5 * (S.Points[A][K] + S.Points[B][K]);
					Way[K] = 0.5 * (S.Facings[A][K] + S.Facings[B][K]);
				}
				for (size_t K = 0; K < 4; ++K)
				{
					Paint[K] = static_cast<uint8_t>((S.Paints[A][K] + S.Paints[B][K] + 1) / 2);
				}
				S.Points.push_back(At);
				S.Facings.push_back(Way);
				S.Paints.push_back(Paint);
				if (!S.Moves.empty())
				{
					const uint8_t Of = S.Moves[static_cast<size_t>(A)];
					S.Moves.push_back(Of);
				}
			}
			return Found.first->second;
		};
		for (size_t T = 0; T + 2 < S.Triangles.size(); T += 3)
		{
			const int32_t* C = &S.Triangles[T];
			const bool bDeck = S.Facings[C[0]][2] > Level && S.Facings[C[1]][2] > Level && S.Facings[C[2]][2] > Level && S.Points[C[0]][2] > 0.0;
			std::vector<int32_t>& Into = bDeck ? Left : Done;
			Into.insert(Into.end(), C, C + 3);
		}
		while (!Left.empty())
		{
			const int32_t C[3] = { Left[Left.size() - 3], Left[Left.size() - 2], Left[Left.size() - 1] };
			Left.resize(Left.size() - 3);
			int32_t Most = 0;
			double Length = 0.0;
			for (int32_t K = 0; K < 3; ++K)
			{
				const double Here = Long(C[K], C[(K + 1) % 3]);
				if (Here > Length)
				{
					Length = Here;
					Most = K;
				}
			}
			if (Length <= Cell)
			{
				Done.insert(Done.end(), C, C + 3);
				continue;
			}
			const int32_t A = C[Most], B = C[(Most + 1) % 3], Tip = C[(Most + 2) % 3], M = Middle(A, B);
			const int32_t Two[6] = { A, M, Tip, M, B, Tip };
			Left.insert(Left.end(), Two, Two + 6);
		}
		S.Triangles.swap(Done);
	}

	/** How high she stands over each square metre, seen from above. */
	struct FTops
	{
		double X0 = 0.0, Y0 = 0.0;
		int32_t Wide = 0, High = 0;
		std::vector<float> Z;

		explicit FTops(const FShape& S)
		{
			double X1 = -1.0e9, Y1 = -1.0e9;
			X0 = Y0 = 1.0e9;
			for (const auto& P : S.Points)
			{
				X0 = std::min(X0, P[0]);
				X1 = std::max(X1, P[0]);
				Y0 = std::min(Y0, P[1]);
				Y1 = std::max(Y1, P[1]);
			}
			if (S.Points.empty() || X1 - X0 > 600.0 || Y1 - Y0 > 200.0)
			{
				return;
			}
			X0 -= 1.0;
			Y0 -= 1.0;
			Wide = static_cast<int32_t>(X1 - X0) + 3;
			High = static_cast<int32_t>(Y1 - Y0) + 3;
			Z.assign(static_cast<size_t>(Wide) * static_cast<size_t>(High), -100.0f);
			for (size_t T = 0; T + 2 < S.Triangles.size(); T += 3)
			{
				const auto& A = S.Points[S.Triangles[T]];
				const auto& B = S.Points[S.Triangles[T + 1]];
				const auto& C = S.Points[S.Triangles[T + 2]];
				const double Whole = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]);
				if (std::fabs(Whole) < 0.02)
				{
					continue; // (a wall, or a wire: it shades nothing that can be seen from here)
				}
				const int32_t FromX = Column(std::min({ A[0], B[0], C[0] })), ToX = Column(std::max({ A[0], B[0], C[0] }));
				const int32_t FromY = Row(std::min({ A[1], B[1], C[1] })), ToY = Row(std::max({ A[1], B[1], C[1] }));
				for (int32_t Y = FromY; Y <= ToY; ++Y)
				{
					for (int32_t X = FromX; X <= ToX; ++X)
					{
						const double Px = X0 + X + 0.5, Py = Y0 + Y + 0.5;
						const double V = ((Px - A[0]) * (C[1] - A[1]) - (Py - A[1]) * (C[0] - A[0])) / Whole;
						const double W = ((B[0] - A[0]) * (Py - A[1]) - (B[1] - A[1]) * (Px - A[0])) / Whole;
						if (V >= 0.0 && W >= 0.0 && V + W <= 1.0)
						{
							float& Top = Z[static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X)];
							Top = std::max(Top, static_cast<float>(A[2] + V * (B[2] - A[2]) + W * (C[2] - A[2])));
						}
					}
				}
			}
		}
		int32_t Column(double X) const { return std::clamp(static_cast<int32_t>(X - X0), 0, std::max(Wide - 1, 0)); }
		int32_t Row(double Y) const { return std::clamp(static_cast<int32_t>(Y - Y0), 0, std::max(High - 1, 0)); }
		double At(double X, double Y) const
		{
			const double Px = X - X0, Py = Y - Y0;
			return Px < 0.0 || Py < 0.0 || Px >= Wide || Py >= High ? -100.0 : static_cast<double>(Z[static_cast<size_t>(Py) * static_cast<size_t>(Wide) + static_cast<size_t>(Px)]);
		}
		/** How much of the sky a point sees that faces this way: 1 in the open, less at the foot of what stands beside it. */
		double Sky(const std::array<double, 3>& P, const std::array<double, 3>& Way) const
		{
			if (Z.empty())
			{
				return 1.0;
			}
			static constexpr double Far[] = { 1.2, 2.6, 4.6, 7.5, 12.0 };
			constexpr int32_t Ways = 12;
			double Seen = 0.0, All = 0.0;
			for (int32_t K = 0; K < Ways; ++K)
			{
				const double Turn = 6.283185307179586 * (K + 0.5) / Ways, X = std::cos(Turn), Y = std::sin(Turn);
				const double Share = std::max(0.0, Way[0] * X + Way[1] * Y) + std::max(0.0, Way[2]); // (a wall sees its own side alone)
				if (Share < 0.05)
				{
					continue;
				}
				double Rise = 0.0; // the sine of the highest thing that way
				for (const double Off : Far)
				{
					const double Up = At(P[0] + X * Off, P[1] + Y * Off) - P[2] - 0.25;
					Rise = std::max(Rise, Up > 0.0 ? Up / std::hypot(Up, Off) : 0.0);
				}
				Seen += Share * (1.0 - Rise * Rise);
				All += Share;
			}
			return All > 0.0 ? Seen / All : 1.0;
		}
	};

	inline double Throw(int32_t X, int32_t Y)
	{
		uint32_t H = static_cast<uint32_t>(X) * 73856093u ^ static_cast<uint32_t>(Y) * 19349663u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		return (H & 0xffffu) / 65535.0;
	}
	/** Patches, from 0 to 1, about as long as one unit. */
	inline double Patches(double X, double Y)
	{
		const double Fx = std::floor(X), Fy = std::floor(Y);
		const int32_t Ix = static_cast<int32_t>(Fx), Iy = static_cast<int32_t>(Fy);
		auto Soft = [](double T) { return T * T * (3.0 - 2.0 * T); };
		const double U = Soft(X - Fx), V = Soft(Y - Fy);
		const double Low = Throw(Ix, Iy) + (Throw(Ix + 1, Iy) - Throw(Ix, Iy)) * U;
		const double Over = Throw(Ix, Iy + 1) + (Throw(Ix + 1, Iy + 1) - Throw(Ix, Iy + 1)) * U;
		return Low + (Over - Low) * V;
	}

	constexpr double Deepest = 0.42; // (the least of its light a point keeps)

	/** What a point of her keeps of its light: how much sky it sees, and on a deck how worn it is. 1: all of it. */
	inline double Kept(const FTops& Tops, const std::array<double, 3>& P, const std::array<double, 3>& Way)
	{
		const double Sky = Tops.Sky(P, Way);
		const bool bDeck = Way[2] > Level;
		// (feet and weather: long patches down her length, and small ones)
		const double Worn = bDeck ? 0.84 + 0.20 * Patches(P[0] / 21.0, P[1] / 7.0) + 0.12 * Patches(P[0] / 6.0 + 40.0, P[1] / 5.0 + 9.0) : 1.0;
		return std::clamp((1.0 - 0.80 * (1.0 - Sky)) * Worn, Deepest, 1.12);
	}

	/** Shades her: her decks cut up, and every point's colour (as the screen has it) taken down by what it keeps. */
	inline void Shade(FShape& S)
	{
		const FTops Tops(S);
		CutDecks(S);
		for (size_t K = 0; K < S.Points.size(); ++K)
		{
			const double By = std::pow(Kept(Tops, S.Points[K], S.Facings[K]), 1.0 / 2.2);
			for (size_t C = 0; C < 3; ++C)
			{
				S.Paints[K][C] = static_cast<uint8_t>(std::clamp(S.Paints[K][C] * By + 0.5, 0.0, 255.0));
			}
		}
	}
}
