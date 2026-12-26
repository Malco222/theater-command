// A ship's own steel (her near form without its still figures), for whether a man has room to stand at a place: something under
// his soles, no plating through his legs or his chest, nothing in the way of his head. Metres; X ahead, Y starboard, Z up.
#pragma once

#include "Battle/ShipCrewCore.h"
#include "Battle/ShipFineCore.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace ShipCrewSteel
{
	using ShipCrew::Place;
	using Piece = std::array<Place, 3>; // a triangle of plating
	inline Place Less(const Place& A, const Place& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	inline Place Cross(const Place& A, const Place& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	inline double Dot(const Place& A, const Place& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

	struct Steel
	{
		/** Owner: by her points, which gun mount of hers a point turns with (its N, ShipGunMounts), 0 none; or nothing at all. */
		explicit Steel(const ShipFineCore::Mesh& M, const std::vector<int>& Owner = {})
		{
			auto Corner = [&M](uint32_t K) { return Place{ -static_cast<double>(M.At[K * 3]), -static_cast<double>(M.At[K * 3 + 1]), static_cast<double>(M.At[K * 3 + 2]) }; };
			for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
			{
				const Place A = Corner(M.Index[K]), B = Corner(M.Index[K + 1]), C = Corner(M.Index[K + 2]);
				const int N = static_cast<int>(All.size());
				All.push_back({ A, Less(B, A), Less(C, A), Owner.empty() ? 0 : Owner[M.Index[K]] });
				for (int X = Of(std::min({ A.X, B.X, C.X })); X <= Of(std::max({ A.X, B.X, C.X })); ++X)
				{
					for (int Y = Of(std::min({ A.Y, B.Y, C.Y })); Y <= Of(std::max({ A.Y, B.Y, C.Y })); ++Y) Squares[{ X, Y }].push_back(N);
				}
			}
		}

		/** Whether there is floor under both his feet with his soles at P, less than 0.6 m over or under them, and not inside a
		 * thing of hers: OutZ. Without: as if the gun mount of that N were not there. */
		bool Floor(const Place& P, double& OutZ, int Without = 0) const
		{
			int Under = 0;
			OutZ = P.Z;
			for (const double X : { 0.0, 0.12, -0.12 })
			{
				for (const double Y : { 0.0, 0.12, -0.12 })
				{
					const double Down = Hit({ P.X + X, P.Y + Y, P.Z + 0.6 }, { 0.0, 0.0, -1.0 }, 1.2, Without), Z = P.Z + 0.6 - Down;
					if (X == 0.0 && Y == 0.0) OutZ = Z;
					Under += Down < 1.2 && std::fabs(Z - OutZ) < 0.12 ? 1 : 0;
				}
			}
			return Under >= 6 && Hit({ P.X, P.Y, OutZ + 0.5 }, { 0.0, 0.0, 1.0 }, 0.7, Without) >= 0.7;
		}
		/** Whether a deck lies too low over a man there for him to stand upright. Without: as Floor's. */
		bool Low(const Place& P, int Without = 0) const
		{
			for (const double X : { 0.0, 0.25, -0.25 })
			{
				for (const double Y : { 0.0, 0.25, -0.25 })
				{
					const double Up = Hit({ P.X + X, P.Y + Y, P.Z + 0.6 }, { 0.0, 0.0, 1.0 }, 1.1, Without);
					if (Up < 0.2 || Up >= 1.1) return false;
				}
			}
			return true;
		}
		/** Whether he stands on the gun mount of that N: something of it within a hand's breadth under his soles. */
		bool On(const Place& P, int N) const
		{
			for (const double X : { 0.0, 0.12, -0.12 })
			{
				for (const double Y : { 0.0, 0.12, -0.12 })
				{
					if (Hit({ P.X + X, P.Y + Y, P.Z + 0.3 }, { 0.0, 0.0, -1.0 }, 0.5, 0, N) < 0.5) return true;
				}
			}
			return false;
		}
		/** Whether a man can stand with his soles at P: OutZ is the floor under him. bLip: also not on a lip outside a low wall of
		 * hers (Side: the side he stands at). Without: as Floor's. */
		bool Room(const Place& P, int Side, bool bLip, double& OutZ, int Without = 0) const
		{
			if (!Floor(P, OutZ, Without) || std::fabs(OutZ - P.Z) > 0.35) return false;
			const Place At { P.X, P.Y, OutZ };
			for (int K = 0; K < 8; ++K)
			{
				const Place Way { std::cos(K * 0.78539816), std::sin(K * 0.78539816), 0.0 };
				if (Plate(At, Way, 0.16, 0.25, Without) || Plate(At, Way, 0.16, 0.85, Without)) return false;
			}
			if (Hit({ At.X, At.Y, At.Z + 0.5 }, { 0.0, 0.0, 1.0 }, 1.35, Without) < 1.35) return false;
			const Place In { 0.0, Side > 0 ? -1.0 : 1.0, 0.0 };
			return !bLip || !Plate(At, In, 0.5, 0.25, Without) || Hit({ At.X, At.Y, At.Z + 1.7 }, In, 0.8, Without) < 0.8;
		}
		/** Whether anything at all of hers, a rail's wire too, comes nearer than Far to the middle of a man with his soles at P,
		 * between his knees and his chest. Without: as Floor's. */
		bool Touches(const Place& P, double Far, int Without = 0) const
		{
			for (int X = Of(P.X - Far); X <= Of(P.X + Far); ++X)
			{
				for (int Y = Of(P.Y - Far); Y <= Of(P.Y + Far); ++Y)
				{
					const auto Found = Squares.find({ X, Y });
					if (Found == Squares.end()) continue;
					for (const int K : Found->second)
					{
						const Tri& T = All[static_cast<size_t>(K)];
						if ((Without == 0 || T.Of != Without) && Aside(T, P) < Far) return true;
					}
				}
			}
			return false;
		}
		/** Whether nothing of hers but a wire or a thin bar stands between two men, at the height of a man's knees, his belt and
		 * his chest. */
		bool Open(const Place& A, const Place& B) const
		{
			const double Far = std::hypot(B.X - A.X, B.Y - A.Y);
			if (Far < 1e-6) return true;
			const Place Way { (B.X - A.X) / Far, (B.Y - A.Y) / Far, 0.0 };
			int Shut = 0;
			for (const double Up : { 0.45, 0.75, 1.05 }) Shut += Hit({ A.X, A.Y, A.Z + Up }, Way, Far, 0) < Far ? 1 : 0;
			return Shut < 2;
		}
		/** Adds what of her comes nearer than Far to a man with his soles at P, between Low and High over them, in his own frame: x
		 * ahead of him, y to his right, z over his soles. Without, Only: the gun mount whose steel does not count, or alone
		 * does; 0 none. */
		void By(const Place& P, double Facing, double Far, double Low, double High, int Without, int Only, std::vector<Piece>& Out) const
		{
			std::set<int> Taken;
			const double C = std::cos(Facing), S = std::sin(Facing);
			for (int X = Of(P.X - Far); X <= Of(P.X + Far); ++X)
			{
				for (int Y = Of(P.Y - Far); Y <= Of(P.Y + Far); ++Y)
				{
					const auto Found = Squares.find({ X, Y });
					if (Found == Squares.end()) continue;
					for (const int K : Found->second)
					{
						const Tri& T = All[static_cast<size_t>(K)];
						if ((Without != 0 && T.Of == Without) || (Only != 0 && T.Of != Only)) continue;
						const Place A = Less(T.A, P);
						Piece Own { A, Place { A.X + T.U.X, A.Y + T.U.Y, A.Z + T.U.Z }, Place { A.X + T.V.X, A.Y + T.V.Y, A.Z + T.V.Z } };
						if (std::max({ Own[0].Z, Own[1].Z, Own[2].Z }) < Low || std::min({ Own[0].Z, Own[1].Z, Own[2].Z }) > High) continue;
						for (Place& Q : Own) Q = { Q.X * C + Q.Y * S, Q.Y * C - Q.X * S, Q.Z };
						if (std::max({ Own[0].X, Own[1].X, Own[2].X }) < -Far || std::min({ Own[0].X, Own[1].X, Own[2].X }) > Far) continue;
						if (std::max({ Own[0].Y, Own[1].Y, Own[2].Y }) < -Far || std::min({ Own[0].Y, Own[1].Y, Own[2].Y }) > Far) continue;
						if (Taken.insert(K).second) Out.push_back(Own);
					}
				}
			}
		}

	private:
		struct Tri
		{
			Place A, U, V;
			int Of; // the gun mount it turns with, 0 none
		};
		std::vector<Tri> All;
		std::map<std::pair<int, int>, std::vector<int>> Squares; // by square metres of her plan
		static int Of(double X) { return static_cast<int>(std::floor(X)); }

		/** How far aside of P a triangle comes between 0.45 and 1.25 m over it; a great way where it does not reach there. */
		static double Aside(const Tri& T, const Place& P)
		{
			std::vector<Place> Cut { Less(T.A, P), {}, {} };
			Cut[1] = { Cut[0].X + T.U.X, Cut[0].Y + T.U.Y, Cut[0].Z + T.U.Z };
			Cut[2] = { Cut[0].X + T.V.X, Cut[0].Y + T.V.Y, Cut[0].Z + T.V.Z };
			const double Low = std::min({ Cut[0].Z, Cut[1].Z, Cut[2].Z }), High = std::max({ Cut[0].Z, Cut[1].Z, Cut[2].Z });
			if (High < 0.45 || Low > 1.25) return 1e9;
			for (const double Way : { 1.0, -1.0 })
			{
				const double At = Way > 0.0 ? 0.45 : 1.25;
				std::vector<Place> Kept;
				for (size_t K = 0; K < Cut.size(); ++K)
				{
					const Place &A = Cut[K], &B = Cut[(K + 1) % Cut.size()];
					const double Da = (A.Z - At) * Way, Db = (B.Z - At) * Way;
					if (Da >= 0.0) Kept.push_back(A);
					if ((Da < 0.0) == (Db < 0.0)) continue;
					const double S = Da / (Da - Db);
					Kept.push_back({ A.X + S * (B.X - A.X), A.Y + S * (B.Y - A.Y), At });
				}
				Cut = std::move(Kept);
			}
			double Best = 1e9;
			int Left = 0, Right = 0;
			for (size_t K = 0; K < Cut.size(); ++K)
			{
				const Place &A = Cut[K], &B = Cut[(K + 1) % Cut.size()];
				const double Dx = B.X - A.X, Dy = B.Y - A.Y, L = Dx * Dx + Dy * Dy, S = L > 0.0 ? std::clamp(-(A.X * Dx + A.Y * Dy) / L, 0.0, 1.0) : 0.0;
				Best = std::min(Best, std::hypot(A.X + S * Dx, A.Y + S * Dy));
				(Dx * A.Y - Dy * A.X > 0.0 ? Left : Right) += 1;
			}
			return Cut.size() > 2 && (Left == 0 || Right == 0) ? 0.0 : Best;
		}

		/** Steel within Far that way over half a metre of his height, from Low over his soles: no wire and no single bar. */
		bool Plate(const Place& At, const Place& Way, double Far, double Low, int Without) const
		{
			for (const double Up : { 0.0, 0.15, 0.30, 0.45 })
			{
				if (Hit({ At.X, At.Y, At.Z + Low + Up }, Way, Far, Without) >= Far) return false;
			}
			return true;
		}

		/** Metres along a ray (Way of length 1) to the first steel; Far where there is none nearer. Without, Only: the gun mount
		 * whose steel does not count, or alone does; 0 none. */
		double Hit(const Place& From, const Place& Way, double Far, int Without, int Only = 0) const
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
					if ((Without != 0 && T.Of == Without) || (Only != 0 && T.Of != Only)) continue;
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
