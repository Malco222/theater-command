// A ship's own steel (her near form without its still figures), for whether a man has room to stand at a place: something under
// his soles, no plating through his legs or his chest, nothing in the way of his head. Metres; X ahead, Y starboard, Z up.
#pragma once

#include "Battle/ShipCrewCore.h"
#include "Battle/ShipFineCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace ShipCrewSteel
{
	using ShipCrew::Place;

	struct Steel
	{
		explicit Steel(const ShipFineCore::Mesh& M)
		{
			auto Corner = [&M](uint32_t K) { return Place{ -static_cast<double>(M.At[K * 3]), -static_cast<double>(M.At[K * 3 + 1]), static_cast<double>(M.At[K * 3 + 2]) }; };
			for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
			{
				const Place A = Corner(M.Index[K]), B = Corner(M.Index[K + 1]), C = Corner(M.Index[K + 2]);
				const int N = static_cast<int>(All.size());
				All.push_back({ A, Less(B, A), Less(C, A) });
				for (int X = Of(std::min({ A.X, B.X, C.X })); X <= Of(std::max({ A.X, B.X, C.X })); ++X)
				{
					for (int Y = Of(std::min({ A.Y, B.Y, C.Y })); Y <= Of(std::max({ A.Y, B.Y, C.Y })); ++Y) Squares[{ X, Y }].push_back(N);
				}
			}
		}

		/** Whether a man can stand with his soles at P: OutZ is the floor under him. bLip: also not on a lip outside a low wall of
		 * hers (Side: the side he stands at). */
		bool Room(const Place& P, int Side, bool bLip, double& OutZ) const
		{
			int Under = 0;
			OutZ = P.Z;
			for (const double X : { 0.0, 0.12, -0.12 })
			{
				for (const double Y : { 0.0, 0.12, -0.12 })
				{
					const double Down = Hit({ P.X + X, P.Y + Y, P.Z + 0.6 }, { 0.0, 0.0, -1.0 }, 1.2), Z = P.Z + 0.6 - Down;
					if (X == 0.0 && Y == 0.0) OutZ = Z;
					Under += Down < 1.2 && std::fabs(Z - OutZ) < 0.12 ? 1 : 0;
				}
			}
			if (Under < 6 || std::fabs(OutZ - P.Z) > 0.35) return false;
			const Place At { P.X, P.Y, OutZ };
			for (int K = 0; K < 8; ++K)
			{
				const Place Way { std::cos(K * 0.78539816), std::sin(K * 0.78539816), 0.0 };
				if (Plate(At, Way, 0.16, 0.25) || Plate(At, Way, 0.16, 0.85)) return false;
			}
			if (Hit({ At.X, At.Y, At.Z + 0.5 }, { 0.0, 0.0, 1.0 }, 1.35) < 1.35) return false;
			const Place In { 0.0, Side > 0 ? -1.0 : 1.0, 0.0 };
			return !bLip || !Plate(At, In, 0.5, 0.25) || Hit({ At.X, At.Y, At.Z + 1.7 }, In, 0.8) < 0.8;
		}

	private:
		struct Tri
		{
			Place A, U, V;
		};
		std::vector<Tri> All;
		std::map<std::pair<int, int>, std::vector<int>> Squares; // by square metres of her plan
		static int Of(double X) { return static_cast<int>(std::floor(X)); }
		static Place Less(const Place& A, const Place& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		static Place Cross(const Place& A, const Place& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		static double Dot(const Place& A, const Place& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

		/** Steel within Far that way over half a metre of his height, from Low over his soles: no wire and no single bar. */
		bool Plate(const Place& At, const Place& Way, double Far, double Low) const
		{
			for (const double Up : { 0.0, 0.15, 0.30, 0.45 })
			{
				if (Hit({ At.X, At.Y, At.Z + Low + Up }, Way, Far) >= Far) return false;
			}
			return true;
		}

		/** Metres along a ray (Way of length 1) to the first steel; Far where there is none nearer. */
		double Hit(const Place& From, const Place& Way, double Far) const
		{
			double Best = Far;
			std::pair<int, int> Was { 1 << 30, 0 };
			for (double S = 0.0; S <= Far + 0.1; S += 0.1)
			{
				const std::pair<int, int> Now { Of(From.X + Way.X * S), Of(From.Y + Way.Y * S) };
				if (Now == Was) continue;
				Was = Now;
				const auto Found = Squares.find(Now);
				if (Found == Squares.end()) continue;
				for (const int K : Found->second)
				{
					const Tri& T = All[static_cast<size_t>(K)];
					const Place Q = Cross(Way, T.V);
					const double D = Dot(T.U, Q);
					if (std::fabs(D) < 1e-12) continue;
					const Place R = Less(From, T.A);
					const double U = Dot(R, Q) / D;
					if (U < 0.0 || U > 1.0) continue;
					const Place W = Cross(R, T.U);
					const double V = Dot(Way, W) / D, L = Dot(T.V, W) / D;
					if (V >= 0.0 && U + V <= 1.0 && L > 1e-6) Best = std::min(Best, L);
				}
			}
			return Best;
		}
	};
}
