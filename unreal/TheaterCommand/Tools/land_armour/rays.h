// Rays against triangles for the vehicles' skin tools (Tools/land_armour): a box tree built by the surface area rule, the
// nearest hit and any hit, and a loop shared out over the machine's cores. Plain C++, nothing of the engine's.
#pragma once

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <functional>
#include <thread>
#include <vector>

namespace Rays
{
	struct V
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
		V() = default;
		V(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
		V operator+(const V& O) const { return V(X + O.X, Y + O.Y, Z + O.Z); }
		V operator-(const V& O) const { return V(X - O.X, Y - O.Y, Z - O.Z); }
		V operator*(float S) const { return V(X * S, Y * S, Z * S); }
		V operator*(const V& O) const { return V(X * O.X, Y * O.Y, Z * O.Z); }
		float operator[](int I) const { return I == 0 ? X : I == 1 ? Y : Z; }
	};
	inline float Dot(const V& A, const V& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline V Cross(const V& A, const V& B) { return V(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
	inline float Length(const V& A) { return std::sqrt(Dot(A, A)); }
	inline V Unit(const V& A) { const float L = Length(A); return L > 1e-20f ? A * (1.0f / L) : V(0.0f, 0.0f, 1.0f); }

	/** Two ways across a facing. */
	inline void Frame(const V& N, V& A, V& B)
	{
		A = Unit(std::fabs(N.Z) < 0.9f ? Cross(V(0.0f, 0.0f, 1.0f), N) : Cross(V(1.0f, 0.0f, 0.0f), N));
		B = Cross(N, A);
	}

	/** Small, quick chance. */
	struct Dice
	{
		uint32_t S;
		explicit Dice(uint32_t Seed) : S(Seed * 747796405u + 2891336453u) {}
		uint32_t Next()
		{
			const uint32_t Old = S;
			S = Old * 747796405u + 2891336453u;
			const uint32_t W = ((Old >> ((Old >> 28u) + 4u)) ^ Old) * 277803737u;
			return (W >> 22u) ^ W;
		}
		float One() { return static_cast<float>(Next() >> 8) * (1.0f / 16777216.0f); }
	};

	inline void Share(int Count, const std::function<void(int)>& Each)
	{
		std::atomic<int> At(0);
		std::vector<std::thread> Crew;
		const unsigned Hands = std::max(1u, std::thread::hardware_concurrency());
		for (unsigned H = 0; H < Hands; ++H)
		{
			Crew.emplace_back([&]
			{
				for (int I = At++; I < Count; I = At++)
				{
					Each(I);
				}
			});
		}
		for (std::thread& T : Crew)
		{
			T.join();
		}
	}

	struct Hit
	{
		float T = FLT_MAX, U = 0.0f, W = 0.0f; // (the share of the second and of the third corner)
		uint32_t Tri = UINT32_MAX;
	};

	class Tree
	{
	public:
		/** Corners: nine numbers a triangle. */
		void Build(const std::vector<V>& Corners)
		{
			const uint32_t N = static_cast<uint32_t>(Corners.size() / 3);
			P = Corners;
			Order.resize(N);
			std::vector<V> Mid(N);
			for (uint32_t I = 0; I < N; ++I)
			{
				Order[I] = I;
				Mid[I] = (P[I * 3] + P[I * 3 + 1] + P[I * 3 + 2]) * (1.0f / 3.0f);
			}
			Nodes.clear();
			Nodes.reserve(N * 2 + 2);
			Nodes.push_back(Node());
			if (N > 0)
			{
				Cut(0, 0, N, Mid);
			}
			std::vector<V> Laid(P.size());
			for (uint32_t I = 0; I < N; ++I)
			{
				for (uint32_t K = 0; K < 3; ++K)
				{
					Laid[I * 3 + K] = P[Order[I] * 3 + K];
				}
			}
			P.swap(Laid);
		}

		bool Nearest(const V& O, const V& D, float Least, float Most, Hit& Out) const { return Walk<false>(O, D, Least, Most, Out); }
		bool Any(const V& O, const V& D, float Least, float Most) const
		{
			Hit H;
			return Walk<true>(O, D, Least, Most, H);
		}
		bool Empty() const { return P.empty(); }

	private:
		struct Node
		{
			V Lo = V(FLT_MAX, FLT_MAX, FLT_MAX), Hi = V(-FLT_MAX, -FLT_MAX, -FLT_MAX);
			uint32_t First = 0, Count = 0; // (Count 0: the two under it stand at First and First + 1)
		};

		static void Grow(V& Lo, V& Hi, const V& A)
		{
			Lo = V(std::min(Lo.X, A.X), std::min(Lo.Y, A.Y), std::min(Lo.Z, A.Z));
			Hi = V(std::max(Hi.X, A.X), std::max(Hi.Y, A.Y), std::max(Hi.Z, A.Z));
		}
		static float Skin(const V& Lo, const V& Hi)
		{
			const V S = Hi - Lo;
			return S.X < 0.0f ? 0.0f : S.X * S.Y + S.Y * S.Z + S.Z * S.X;
		}

		void Cut(uint32_t At, uint32_t From, uint32_t To, const std::vector<V>& Mid)
		{
			V Lo(FLT_MAX, FLT_MAX, FLT_MAX), Hi(-FLT_MAX, -FLT_MAX, -FLT_MAX), MLo = Lo, MHi = Hi;
			for (uint32_t I = From; I < To; ++I)
			{
				for (uint32_t K = 0; K < 3; ++K)
				{
					Grow(Lo, Hi, P[Order[I] * 3 + K]);
				}
				Grow(MLo, MHi, Mid[Order[I]]);
			}
			Nodes[At].Lo = Lo;
			Nodes[At].Hi = Hi;
			Nodes[At].First = From;
			Nodes[At].Count = To - From;
			if (To - From <= 4)
			{
				return;
			}
			constexpr int Bins = 12;
			float Best = static_cast<float>(To - From) * Skin(Lo, Hi);
			int BestAxis = -1, BestBin = 0;
			for (int Axis = 0; Axis < 3; ++Axis)
			{
				const float Wide = MHi[Axis] - MLo[Axis];
				if (Wide < 1e-7f)
				{
					continue;
				}
				V BLo[Bins], BHi[Bins];
				int BN[Bins] = {};
				for (int B = 0; B < Bins; ++B)
				{
					BLo[B] = V(FLT_MAX, FLT_MAX, FLT_MAX);
					BHi[B] = V(-FLT_MAX, -FLT_MAX, -FLT_MAX);
				}
				for (uint32_t I = From; I < To; ++I)
				{
					const int B = std::min(Bins - 1, static_cast<int>((Mid[Order[I]][Axis] - MLo[Axis]) / Wide * Bins));
					++BN[B];
					for (uint32_t K = 0; K < 3; ++K)
					{
						Grow(BLo[B], BHi[B], P[Order[I] * 3 + K]);
					}
				}
				float Right[Bins] = {};
				V RLo(FLT_MAX, FLT_MAX, FLT_MAX), RHi(-FLT_MAX, -FLT_MAX, -FLT_MAX);
				int RN = 0;
				for (int B = Bins - 1; B > 0; --B)
				{
					if (BN[B] > 0) // (an empty one has no box)
					{
						Grow(RLo, RHi, BLo[B]);
						Grow(RLo, RHi, BHi[B]);
					}
					RN += BN[B];
					Right[B] = RN > 0 ? static_cast<float>(RN) * Skin(RLo, RHi) : 0.0f;
				}
				V LLo(FLT_MAX, FLT_MAX, FLT_MAX), LHi(-FLT_MAX, -FLT_MAX, -FLT_MAX);
				int LN = 0;
				for (int B = 0; B < Bins - 1; ++B)
				{
					if (BN[B] > 0)
					{
						Grow(LLo, LHi, BLo[B]);
						Grow(LLo, LHi, BHi[B]);
					}
					LN += BN[B];
					const float Cost = (LN > 0 ? static_cast<float>(LN) * Skin(LLo, LHi) : 0.0f) + Right[B + 1] + Skin(Lo, Hi);
					if (LN > 0 && LN < static_cast<int>(To - From) && Cost < Best)
					{
						Best = Cost;
						BestAxis = Axis;
						BestBin = B;
					}
				}
			}
			if (BestAxis < 0)
			{
				return;
			}
			const float Wide = MHi[BestAxis] - MLo[BestAxis];
			const auto Mark = std::partition(Order.begin() + From, Order.begin() + To, [&](uint32_t I)
			{
				return std::min(Bins - 1, static_cast<int>((Mid[I][BestAxis] - MLo[BestAxis]) / Wide * Bins)) <= BestBin;
			});
			const uint32_t Half = static_cast<uint32_t>(Mark - Order.begin());
			const uint32_t Kids = static_cast<uint32_t>(Nodes.size());
			Nodes.push_back(Node());
			Nodes.push_back(Node());
			Nodes[At].First = Kids;
			Nodes[At].Count = 0;
			Cut(Kids, From, Half, Mid);
			Cut(Kids + 1, Half, To, Mid);
		}

		template <bool bAny>
		bool Walk(const V& O, const V& D, float Least, float Most, Hit& Out) const
		{
			if (P.empty())
			{
				return false;
			}
			const V In(1.0f / (std::fabs(D.X) > 1e-12f ? D.X : 1e-12f), 1.0f / (std::fabs(D.Y) > 1e-12f ? D.Y : 1e-12f), 1.0f / (std::fabs(D.Z) > 1e-12f ? D.Z : 1e-12f));
			auto Enter = [&](const Node& N, float Far)
			{
				const float X0 = (N.Lo.X - O.X) * In.X, X1 = (N.Hi.X - O.X) * In.X;
				const float Y0 = (N.Lo.Y - O.Y) * In.Y, Y1 = (N.Hi.Y - O.Y) * In.Y;
				const float Z0 = (N.Lo.Z - O.Z) * In.Z, Z1 = (N.Hi.Z - O.Z) * In.Z;
				const float A = std::max(std::max(std::min(X0, X1), std::min(Y0, Y1)), std::max(std::min(Z0, Z1), Least));
				const float B = std::min(std::min(std::max(X0, X1), std::max(Y0, Y1)), std::min(std::max(Z0, Z1), Far));
				return A <= B * 1.0000004f ? A : FLT_MAX;
			};
			uint32_t Stack[96];
			int Top = 0;
			uint32_t At = 0;
			float Far = Most;
			bool bHit = false;
			if (Enter(Nodes[0], Far) == FLT_MAX)
			{
				return false;
			}
			for (;;)
			{
				const Node& N = Nodes[At];
				if (N.Count > 0)
				{
					for (uint32_t I = N.First; I < N.First + N.Count; ++I)
					{
						const V &A = P[I * 3], E1 = P[I * 3 + 1] - A, E2 = P[I * 3 + 2] - A;
						const V H = Cross(D, E2);
						const float Det = Dot(E1, H);
						if (std::fabs(Det) < 1e-16f)
						{
							continue;
						}
						const float F = 1.0f / Det;
						const V S = O - A;
						const float U = F * Dot(S, H);
						if (U < 0.0f || U > 1.0f)
						{
							continue;
						}
						const V Q = Cross(S, E1);
						const float W = F * Dot(D, Q);
						if (W < 0.0f || U + W > 1.0f)
						{
							continue;
						}
						const float T = F * Dot(E2, Q);
						if (T > Least && T < Far)
						{
							Far = T;
							Out.T = T;
							Out.U = U;
							Out.W = W;
							Out.Tri = Order[I];
							bHit = true;
							if (bAny)
							{
								return true;
							}
						}
					}
				}
				else
				{
					const float A = Enter(Nodes[N.First], Far), B = Enter(Nodes[N.First + 1], Far);
					if (A != FLT_MAX || B != FLT_MAX)
					{
						const bool bA = A <= B;
						if (A != FLT_MAX && B != FLT_MAX)
						{
							Stack[Top++] = bA ? N.First + 1 : N.First;
						}
						At = bA ? N.First : N.First + 1;
						continue;
					}
				}
				if (Top == 0)
				{
					return bHit;
				}
				At = Stack[--Top];
			}
		}

		std::vector<V> P;
		std::vector<uint32_t> Order;
		std::vector<Node> Nodes;
	};
}
