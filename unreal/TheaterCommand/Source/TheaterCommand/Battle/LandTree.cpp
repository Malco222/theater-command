#include "Battle/LandTree.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace LandTree
{
	namespace
	{
		using LandField::BaseMesh;
		using LandField::Mesh;
		using LandField::Rgb8;

		constexpr double TreePi = 3.14159265358979323846;

		// ------------------------------------------------------------------ numbers

		uint64_t Stir(uint64_t H)
		{
			H ^= H >> 33;
			H *= 0xFF51AFD7ED558CCDull;
			H ^= H >> 33;
			H *= 0xC4CEB9FE1A85EC53ull;
			H ^= H >> 33;
			return H;
		}

		/** A stream of numbers from a seed: the same tree every time. */
		struct Dice
		{
			uint64_t State;
			explicit Dice(uint64_t Seed) : State(Stir(Seed + 0x1EAF7EE5ull)) {}
			double Next()
			{
				State += 0x9E3779B97F4A7C15ull;
				return static_cast<double>(Stir(State) >> 11) / 9007199254740992.0;
			}
			double Range(double Lo, double Hi) { return Lo + (Hi - Lo) * Next(); }
			int Below(int N) { return std::min(N - 1, static_cast<int>(Next() * N)); }
		};

		struct Vec
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			Vec operator+(const Vec& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
			Vec operator-(const Vec& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
			Vec operator*(double S) const { return { X * S, Y * S, Z * S }; }
		};
		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Cross(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		double Size(const Vec& A) { return std::sqrt(Dot(A, A)); }
		Vec Way(const Vec& A, const Vec& Else = { 0.0, 0.0, 1.0 })
		{
			const double L = Size(A);
			return L > 1e-9 ? A * (1.0 / L) : Else;
		}
		double Within01(double X) { return std::clamp(X, 0.0, 1.0); }
		Vec Anyhow(Dice& R)
		{
			const double Z = R.Range(-1.0, 1.0), A = R.Range(0.0, 2.0 * TreePi), H = std::sqrt(std::max(0.0, 1.0 - Z * Z));
			return { H * std::cos(A), H * std::sin(A), Z };
		}
		/** The part of A square to B (a unit vector), as a unit vector. */
		Vec Square(const Vec& A, const Vec& B)
		{
			const Vec S = A - B * Dot(A, B);
			if (Size(S) > 1e-6) return Way(S);
			return Way(Cross(B, std::fabs(B.Z) < 0.9 ? Vec{ 0, 0, 1 } : Vec{ 1, 0, 0 }));
		}

		/** Smooth value noise, -1 to 1, its lattice one unit apart. */
		double Rough(double X, double Y, double Z, uint64_t Seed)
		{
			const double FX = std::floor(X), FY = std::floor(Y), FZ = std::floor(Z);
			const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY), K = static_cast<int64_t>(FZ);
			auto Ease = [](double T) { return T * T * (3.0 - 2.0 * T); };
			const double A = Ease(X - FX), B = Ease(Y - FY), C = Ease(Z - FZ);
			auto At = [Seed](int64_t P, int64_t Q, int64_t S) {
				return static_cast<double>(Stir(static_cast<uint64_t>(P) * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(Q) * 0xC2B2AE3D27D4EB4Full + static_cast<uint64_t>(S) * 0x165667B19E3779F9ull + Seed) >> 11) /
						   4503599627370496.0 -
					   1.0;
			};
			double Sum = 0.0;
			for (int S = 0; S < 2; ++S)
				for (int Q = 0; Q < 2; ++Q)
					for (int P = 0; P < 2; ++P) Sum += (P ? A : 1.0 - A) * (Q ? B : 1.0 - B) * (S ? C : 1.0 - C) * At(I + P, J + Q, K + S);
			return Sum;
		}

		Paint Blend(const Paint& A, const Paint& B, double T) { return { A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T }; }
		Paint Times(const Paint& A, double T) { return { A.R * T, A.G * T, A.B * T }; }
		Rgb8 Bytes(const Paint& C)
		{
			auto Byte = [](double V) { return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(V)), 0, 255)); };
			return Rgb8{ Byte(C.R), Byte(C.G), Byte(C.B) };
		}

		uint32_t Put(Mesh& M, const Vec& P, const Vec& N, const Paint& C)
		{
			M.Positions.insert(M.Positions.end(), { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) });
			M.Normals.insert(M.Normals.end(), { static_cast<float>(N.X), static_cast<float>(N.Y), static_cast<float>(N.Z) });
			M.Colours.push_back(Bytes(C));
			return static_cast<uint32_t>(M.Colours.size() - 1);
		}
		void Three(Mesh& M, uint32_t A, uint32_t B, uint32_t C) { M.Triangles.insert(M.Triangles.end(), { A, B, C }); }

		// ------------------------------------------------------------------ wood

		/** A knot of the tree's skeleton: a place on its trunk, a limb or a branch, and what it grows from. */
		struct Knot
		{
			Vec P;
			int From = -1;
			double R = 0.0;    // its thickness (half), worked out from what it carries
			double Run = 0.0;  // how far along the wood from the foot
			bool bTip = false; // ends in a lump of leaves
		};

		struct Wood
		{
			std::vector<Knot> K;
			int Add(const Vec& P, int From)
			{
				Knot N;
				N.P = P;
				N.From = From;
				N.Run = From < 0 ? 0.0 : K[static_cast<size_t>(From)].Run + Size(P - K[static_cast<size_t>(From)].P);
				K.push_back(N);
				return static_cast<int>(K.size()) - 1;
			}
			Vec WayAt(int N) const
			{
				const Knot& A = K[static_cast<size_t>(N)];
				return A.From < 0 ? Vec{ 0, 0, 1 } : Way(A.P - K[static_cast<size_t>(A.From)].P);
			}

			/** A branch from knot At to P in Steps pieces: off along the wood it leaves, then bending over to P, lifted a
			 * little at its middle as a limb is, crooked by Bent of its length. Returns its last knot. */
			int Reach(int At, const Vec& P, int Steps, double Lift, double Bent, Dice& R)
			{
				const Vec A = K[static_cast<size_t>(At)].P;
				const double L = Size(P - A);
				const Vec Off = Way(WayAt(At) * 0.6 + Way(P - A) * 0.8);
				const Vec B = A + Off * (0.4 * L), C = P - Way(P - A) * (0.3 * L) + Vec{ 0, 0, Lift * L };
				int Last = At;
				for (int S = 1; S <= Steps; ++S)
				{
					const double T = static_cast<double>(S) / Steps, U = 1.0 - T;
					Vec Q = A * (U * U * U) + B * (3.0 * U * U * T) + C * (3.0 * U * T * T) + P * (T * T * T);
					if (S < Steps) Q = Q + Anyhow(R) * (Bent * L * 0.5);
					Last = Add(Q, Last);
				}
				return Last;
			}

			/** The thickness of every knot from the twigs back to the trunk (what a knot carries, its parts' areas summed as
			 * trees do), scaled so that the trunk is Trunk thick a metre over its foot. */
			void Thicken(double Trunk, double Twig, double Power)
			{
				std::vector<double> Sum(K.size(), 0.0);
				for (size_t N = K.size(); N-- > 0;)
				{
					double Own = Sum[N];
					if (Own <= 0.0) Own = std::pow(Twig, Power);
					K[N].R = std::pow(Own, 1.0 / Power);
					if (K[N].From >= 0) Sum[static_cast<size_t>(K[N].From)] += Own;
				}
				const double Foot = K.empty() ? 1.0 : std::max(1e-6, K[std::min<size_t>(1, K.size() - 1)].R);
				for (Knot& N : K)
				{
					// (the trunk as asked; the twigs as they are; what is between eased from the one to the other)
					const double Share = std::pow(std::min(1.0, N.R / Foot), 1.35);
					N.R = Twig * 0.6 * (1.0 - Share) + Trunk * Share;
				}
			}
		};

		/** One length of wood along a run of knots: rings turned with it, sharing their points, its bark darker and
		 * mossier at its foot, its thickness swelling and pinching as Gnarl says. Sides by its thickness, at most Most. */
		void Tube(Mesh& M, const std::vector<Vec>& P, const std::vector<double>& R, const Paint& Bark, double High, double Gnarl, int Most, uint64_t Seed, bool bFoot, double Dim)
		{
			if (P.size() < 2) return;
			const double Thick = R[0];
			const int Sides = std::max(3, std::min(Most, Thick > 0.25 ? 9 : Thick > 0.15 ? 6 : Thick > 0.085 ? 5 : Thick > 0.055 ? 4 : 3));
			Vec Side = Square({ 1.0, 0.13, 0.07 }, Way(P[1] - P[0]));
			std::vector<uint32_t> Before, Now;
			const Paint Moss = Blend(Bark, { 70, 80, 48 }, 0.5);
			for (size_t K = 0; K < P.size(); ++K)
			{
				const Vec Along = Way((K + 1 < P.size() ? P[K + 1] : P[K]) - (K > 0 ? P[K - 1] : P[K]));
				Side = Square(Side, Along);
				const Vec Over = Cross(Along, Side);
				Now.clear();
				const bool bLast = K + 1 == P.size();
				for (int S = 0; S < Sides; ++S)
				{
					const double A = 2.0 * TreePi * S / Sides;
					const Vec Out = Side * std::cos(A) + Over * std::sin(A);
					double Rr = R[K];
					if (Thick > 0.1)
					{
						const Vec Q = P[K] + Out * Rr;
						Rr *= 1.0 + (0.06 + 0.12 * Gnarl) * Rough(Q.X * 2.3 + 11.0, Q.Y * 2.3, Q.Z * 1.1, Seed);
						// (the roots: the foot spread wide, a buttress here and there)
						if (bFoot) Rr *= 1.0 + (0.55 + 0.35 * std::sin(3.0 * A + static_cast<double>(Seed % 7))) * std::exp(-std::max(0.0, P[K].Z + 0.25) * 2.2);
					}
					const Vec Q = P[K] + Out * Rr;
					const double Up = Within01(P[K].Z / std::max(1.0, 0.35 * High));
					const double Grain = Rough(Q.X * 5.0, Q.Y * 5.0, Q.Z * 2.0, 0xBA4C);
					Paint C = Blend(Moss, Bark, 0.25 + 0.75 * Up);
					C = Times(C, (0.86 + 0.18 * Grain) * Dim * (0.9 + 0.1 * Out.Z));
					Now.push_back(Put(M, Q, Way(Out + Along * (bLast ? 0.4 : 0.0)), C));
				}
				if (K > 0)
					for (int S = 0; S < Sides; ++S)
					{
						const size_t A = static_cast<size_t>(S), B = static_cast<size_t>((S + 1) % Sides);
						Three(M, Before[A], Before[B], Now[B]);
						Three(M, Before[A], Now[B], Now[A]);
					}
				Before = Now;
			}
		}

		/** The whole skeleton as wood: from each fork its thickest branch carries on as one length, the others start their
		 * own inside it. Nothing thinner than Least is made; every Skip-th knot kept on what is left (1 all of them). */
		void Timber(Mesh& M, const Wood& W, const Paint& Bark, double High, double Gnarl, double Least, int Most, int Skip, uint64_t Seed, double Dim)
		{
			std::vector<std::vector<int>> Kids(W.K.size());
			for (size_t N = 0; N < W.K.size(); ++N)
				if (W.K[N].From >= 0) Kids[static_cast<size_t>(W.K[N].From)].push_back(static_cast<int>(N));
			std::vector<std::pair<int, int>> Starts; // (a length's first knot, the knot it starts inside or -1)
			if (!W.K.empty()) Starts.push_back({ 0, -1 });
			for (size_t S = 0; S < Starts.size(); ++S)
			{
				std::vector<Vec> P;
				std::vector<double> R;
				int At = Starts[S].first;
				if (Starts[S].second >= 0)
				{
					const Knot& In = W.K[static_cast<size_t>(Starts[S].second)];
					P.push_back(In.P);
					R.push_back(std::min(In.R * 0.95, W.K[static_cast<size_t>(At)].R * 1.25));
				}
				int Since = 0;
				while (At >= 0)
				{
					const Knot& N = W.K[static_cast<size_t>(At)];
					int Best = -1;
					for (const int C : Kids[static_cast<size_t>(At)])
						if (Best < 0 || W.K[static_cast<size_t>(C)].R > W.K[static_cast<size_t>(Best)].R) Best = C;
					for (const int C : Kids[static_cast<size_t>(At)])
						if (C != Best && W.K[static_cast<size_t>(C)].R >= Least) Starts.push_back({ C, At });
					const bool bEnds = Best < 0 || W.K[static_cast<size_t>(Best)].R < Least;
					if (P.empty() || bEnds || ++Since >= Skip)
					{
						P.push_back(N.P);
						R.push_back(bEnds ? N.R * 0.3 : N.R);
						Since = 0;
					}
					At = bEnds ? -1 : Best;
				}
				Tube(M, P, R, Bark, High, Gnarl, Most, Seed + S * 13, S == 0, Dim);
			}
		}

		// ------------------------------------------------------------------ leaves

		/** One rounded mass of leaves in the crown. */
		struct Lump
		{
			Vec C, Out;
			double R = 1.0, Tone = 1.0, Warm = 0.0;
		};

		/** What lights and paints a crown's leaves: how much of the sky each place sees through the other lumps. */
		struct Crown
		{
			std::vector<Lump> L;
			Vec Hub;
			double CR = 1.0, CV = 1.0, Zb = 0.0, Zt = 1.0, Light = 0.2;
			Paint Leaf;

			/** The leaves a way out of the crown runs through, in metres. */
			double Through(const Vec& P, const Vec& D) const
			{
				double Sum = 0.0;
				for (const Lump& One : L)
				{
					const Vec Q = P - One.C;
					const double Rr = One.R * 0.92, B = Dot(Q, D), C = Dot(Q, Q) - Rr * Rr, H = B * B - C;
					if (H <= 0.0) continue;
					const double S = std::sqrt(H), T0 = std::max(0.0, -B - S), T1 = -B + S;
					if (T1 > T0) Sum += T1 - T0;
				}
				return Sum;
			}
			/** How much of the sky a place sees, 0 to 1 (straight up and round it, the higher the more). */
			double Open(const Vec& P) const
			{
				static const std::array<Vec, 9> Ways = [] {
					std::array<Vec, 9> W;
					W[0] = { 0, 0, 1 };
					for (int K = 0; K < 4; ++K)
					{
						const double A = 0.5 * TreePi * K, B = A + 0.25 * TreePi;
						W[static_cast<size_t>(1 + K)] = Way({ std::cos(A), std::sin(A), 1.1 });
						W[static_cast<size_t>(5 + K)] = Way({ std::cos(B), std::sin(B), 0.25 });
					}
					return W;
				}();
				static const double Weigh[9] = { 1.5, 1.0, 1.0, 1.0, 1.0, 0.6, 0.6, 0.6, 0.6 };
				double Sum = 0.0, Of = 0.0;
				for (size_t K = 0; K < Ways.size(); ++K)
				{
					Sum += Weigh[K] * std::exp(-0.62 * Through(P, Ways[K]));
					Of += Weigh[K];
				}
				return Sum / Of;
			}
			Vec Soft(const Vec& P, const Lump& One) const
			{
				const Vec Whole = Way(Vec{ (P.X - Hub.X) / CR, (P.Y - Hub.Y) / CR, (P.Z - Hub.Z) / CV });
				return Way(Way(P - One.C, One.Out) * 0.6 + Whole * 0.4 + Vec{ 0, 0, 0.12 }, One.Out);
			}
			Paint At(const Vec& P, const Lump& One, double Dark) const
			{
				const double Sky = Open(P);
				const double Height = Within01((P.Z - Zb) / std::max(0.5, Zt - Zb));
				const double Grain = Rough(P.X * 0.9, P.Y * 0.9, P.Z * 0.9, 0x7EAF);
				// (as bright on the whole as the trees before it: about 0.8 of the leaf's own paint)
				const double Lit = (0.44 + 0.66 * Sky + 0.06 * Height) * Dark;
				Paint C = Times(Leaf, One.Tone * Lit * (1.0 + 0.09 * Grain));
				const double Warm = One.Warm + 0.05 * Grain + 0.05 * (Sky - 0.5);
				C.R *= 1.0 + Warm;
				C.B *= 1.0 - 0.8 * Warm;
				C = Blend(C, { 24, 38, 28 }, 0.22 * Within01(1.0 - 1.5 * Sky));
				return Blend(C, { 128, 144, 66 }, Light * Within01(2.0 * Sky - 0.9) * (0.35 + 0.65 * Height));
			}
		};

		/** A card W across and H high carrying one cell of the boughs' picture: its branch's foot at Foot, its tip along Up,
		 * its face as near Face as may be. Its normals bent Bend of the way to Soft at each corner, its paint from Colour.
		 * bTurned: the cell mirrored. */
		void Card(Mesh& M, const Vec& Foot, const Vec& Up, const Vec& Face, double W, double H, int CellOf, bool bTurned, const std::function<Vec(const Vec&)>& Soft, double Bend, const std::function<Paint(const Vec&)>& Colour)
		{
			const Vec U = Way(Up), F = Square(Face, U), Rt = Cross(U, F); // (the viewer's right, seen from the front)
			const double Cw = 0.25, E = 0.002, U0 = Cw * (CellOf % 4), V0 = Cw * (CellOf / 4);
			const Vec P[4] = { Foot - Rt * (0.5 * W), Foot + Rt * (0.5 * W), Foot + Rt * (0.5 * W) + U * H, Foot - Rt * (0.5 * W) + U * H };
			const double Lo = bTurned ? U0 + Cw - E : U0 + E, Hi = bTurned ? U0 + E : U0 + Cw - E;
			const double Uv[4][2] = { { Lo, V0 + Cw - E }, { Hi, V0 + Cw - E }, { Hi, V0 + E }, { Lo, V0 + E } };
			uint32_t At[4];
			for (int K = 0; K < 4; ++K)
			{
				At[K] = Put(M, P[K], Way(F * (1.0 - Bend) + Soft(P[K]) * Bend, F), Colour(P[K]));
				M.Uvs.push_back(static_cast<float>(Uv[K][0]));
				M.Uvs.push_back(static_cast<float>(Uv[K][1]));
			}
			Three(M, At[0], At[1], At[2]);
			Three(M, At[0], At[2], At[3]);
		}

		/** Its size as built: to where its wood and its leaves end (a card's leaves stop short of its corners). */
		void Sized(BaseMesh& B)
		{
			float R = 0.0f, H = 0.0f;
			auto See = [&R, &H](float X, float Y, float Z) {
				R = std::max(R, std::hypot(X, Y));
				H = std::max(H, Z);
			};
			for (size_t K = 0; K + 2 < B.Near.Positions.size(); K += 3) See(B.Near.Positions[K], B.Near.Positions[K + 1], B.Near.Positions[K + 2]);
			const std::vector<float>& P = B.Cards.Positions;
			for (size_t K = 0; K + 11 < P.size(); K += 12)
			{
				// (three places a card's leaves reach: its tip's middle, and either side of its middle)
				float Tip[3], Left[3], Right[3];
				for (size_t A = 0; A < 3; ++A)
				{
					const float Low = 0.5f * (P[K + A] + P[K + 3 + A]), High = 0.5f * (P[K + 6 + A] + P[K + 9 + A]);
					Tip[A] = Low + (High - Low) * 0.92f;
					const float L = 0.4f * P[K + A] + 0.6f * P[K + 9 + A], Rt = 0.4f * P[K + 3 + A] + 0.6f * P[K + 6 + A];
					Left[A] = L + (Rt - L) * 0.1f;
					Right[A] = L + (Rt - L) * 0.9f;
				}
				See(Tip[0], Tip[1], Tip[2]);
				See(Left[0], Left[1], Left[2]);
				See(Right[0], Right[1], Right[2]);
			}
			B.Radius = R;
			B.Height = H;
		}

		/**
		 * The leaves over a lump: Count cards Metres across (0.85 to 1.2 of it). Six in ten lie over its skin, their faces
		 * out, their tips up and away; the rest stand out from it as branch ends do, their faces to the sky. In: how deep
		 * they are rooted (a share of the lump's radius, from In to In2). Turned from the crown's inside, where they would
		 * only be lost, and kept under Top.
		 */
		void Dress(Mesh& M, const Crown& Cr, const Lump& L, int Count, double Metres, double In, double In2, double Skin, double Dark, int CellA, int CellB, double Top, double Hang, Dice& R)
		{
			auto Soft = [&](const Vec& P) { return Cr.Soft(P, L); };
			auto Colour = [&](const Vec& P) { return Cr.At(P, L, Dark); };
			for (int K = 0; K < Count; ++K)
			{
				// (spread over the lump by a spiral about its own way out: from its outside three quarters of the way round)
				const double Zf = 1.0 - 1.62 * (K + R.Next()) / Count;
				const double An = K * 2.39996 + R.Range(-0.6, 0.6), Ring = std::sqrt(std::max(0.0, 1.0 - Zf * Zf));
				const Vec Ax = Way(L.Out + Vec{ 0, 0, 0.35 }), Sx = Square({ 0.31, 0.95, 0.05 }, Ax), Sy = Cross(Ax, Sx);
				const Vec U = Way(Ax * Zf + Sx * (Ring * std::cos(An)) + Sy * (Ring * std::sin(An)));
				const double S = Metres * R.Range(0.85, 1.2);
				Vec Up, Face, Foot;
				if (R.Next() < Skin)
				{
					// over its skin: hung on it from below, tip up (or down, where it hangs), a little off its face
					Face = Way(U + Anyhow(R) * 0.45);
					Up = Square(Vec{ 0, 0, 1.0 - 1.6 * Hang } + U * 0.25 + Anyhow(R) * 0.75, Face);
					const Vec Mid = L.C + U * (L.R * R.Range(0.72, 1.02)) * 1.0;
					Foot = Mid - Up * (0.5 * S);
				}
				else
				{
					// a branch end: out from within, level or climbing, its face to the sky
					Up = Way(U + Vec{ 0, 0, 0.25 - 0.8 * Hang } + Anyhow(R) * 0.45);
					Face = Square(Vec{ 0, 0, 1.0 } + Anyhow(R) * 0.8, Up);
					Foot = L.C + U * (L.R * R.Range(In, In2));
				}
				const double Tip = std::max(Foot.Z, Foot.Z + Up.Z * S * 0.93);
				if (Tip > Top) Foot.Z -= Tip - Top;
				Card(M, Foot, Up, Face, S, S, R.Next() < 0.72 ? CellA : CellB, R.Next() < 0.5, Soft, 0.8, Colour);
			}
		}
	}

	void Grow(BaseMesh& Out, const Broadleaf& T, uint64_t Seed)
	{
		Dice R(Seed);
		const double LeanA = R.Range(0.0, 2.0 * TreePi);
		const Vec Fork{ T.Lean * std::cos(LeanA), T.Lean * std::sin(LeanA), T.Bole };

		// The crown's lumps: over its skin from its top down to well under its middle (a spiral, each nudged), and one in
		// six within. The crown's half-width at a height is a dome's, pulled in at an elm's waist.
		Crown Cr;
		Cr.Hub = Vec{ Fork.X * 0.7, Fork.Y * 0.7, T.CZ };
		Cr.CR = T.CR;
		Cr.CV = T.CV;
		Cr.Zb = T.CZ - T.CV;
		Cr.Zt = T.CZ + T.CV;
		Cr.Light = T.Light;
		Cr.Leaf = T.Leaf;
		auto Wide = [&T](double V) { return std::pow(std::max(0.0, 1.0 - std::pow(std::fabs(V), 2.3)), 0.5) * (1.0 - T.Waist * std::exp(-std::pow((V - 0.05) / 0.3, 2.0))); };
		const int Skin = T.Lumps - T.Lumps / 6;
		for (int K = 0; K < T.Lumps; ++K)
		{
			Lump L;
			const bool bWithin = K >= Skin;
			const double V = bWithin ? R.Range(-0.35, 0.5) : 0.94 - 1.72 * (K + 0.5) / Skin;
			const double A = K * 2.39996 + R.Range(-0.35, 0.35);
			L.R = T.LumpR * R.Range(0.74, 1.24) * (bWithin ? 1.1 : V > 0.7 ? 0.85 : 1.0);
			// (its outside on the crown's skin, give or take: more where the lumps stand apart)
			const double Off = 1.0 + (0.1 + 0.14 * T.Apart) * R.Range(-1.0, 1.0);
			const double H = bWithin ? R.Range(0.15, 0.45) * T.CR : std::max(0.0, T.CR * Wide(V) * Off - 0.8 * L.R);
			L.C = Cr.Hub + Vec{ H * std::cos(A), H * std::sin(A), (T.CV - 0.7 * L.R) * V };
			L.C.Z += R.Range(-0.12, 0.12) * T.CV;
			L.C.Z = std::min(L.C.Z, T.High - 0.95 * L.R);
			L.Out = Way(L.C - (Cr.Hub - Vec{ 0, 0, 0.45 * T.CV }));
			L.Tone = R.Range(0.9, 1.1);
			L.Warm = R.Range(-0.05, 0.05);
			Cr.L.push_back(L);
		}

		// The wood: the trunk to its fork (and on as a leader to near the top), then a branch to each lump, the lowest
		// and nearest first, each from where the wood already grown serves it best, so limbs fork and share as they do.
		Wood W;
		int At = W.Add({ 0.0, 0.0, -0.6 }, -1);
		const int Stem = T.bPollard ? 4 : 6;
		for (int K = 1; K <= Stem; ++K)
		{
			const double F = static_cast<double>(K) / Stem;
			Vec P{ Fork.X * std::pow(F, 1.4), Fork.Y * std::pow(F, 1.4), -0.6 + (T.Bole + 0.6) * F };
			if (K == 1) P.Z = std::min(P.Z, 0.35);
			else if (K < Stem) P = P + Vec{ R.Range(-1.0, 1.0), R.Range(-1.0, 1.0), 0.0 } * (T.Gnarl * (0.2 * T.Trunk + 0.022 * T.Bole));
			At = W.Add(P, At);
		}
		const int ForkAt = At;
		int FirstLimb = static_cast<int>(W.K.size()) - 2; // (limbs may leave the trunk a little under its fork)
		if (T.bLeader && !T.bPollard)
		{
			const Vec TopOf{ Cr.Hub.X + R.Range(-0.1, 0.1) * T.CR, Cr.Hub.Y + R.Range(-0.1, 0.1) * T.CR, T.CZ + 0.62 * T.CV };
			W.Reach(ForkAt, TopOf, 6, 0.0, 0.05 + 0.1 * T.Gnarl, R);
		}
		std::vector<size_t> Order(Cr.L.size());
		for (size_t K = 0; K < Order.size(); ++K) Order[K] = K;
		std::sort(Order.begin(), Order.end(), [&](size_t A, size_t B) { return Size(Cr.L[A].C - Fork) < Size(Cr.L[B].C - Fork); });
		std::vector<int> TipOf(Cr.L.size(), ForkAt);
		for (const size_t I : Order)
		{
			const Lump& L = Cr.L[I];
			const Vec To = L.C - L.Out * (0.25 * L.R);
			if (T.bPollard)
			{
				// (a pollard's poles: each straight up and out from the knuckle)
				TipOf[I] = W.Reach(ForkAt, To, 3, 0.02, 0.02, R);
				continue;
			}
			double Best = 1e9;
			int From = ForkAt;
			for (int N = FirstLimb; N < static_cast<int>(W.K.size()); ++N)
			{
				const Knot& Q = W.K[static_cast<size_t>(N)];
				const Vec D = To - Q.P;
				const double Len = Size(D);
				if (Len < 0.35 * L.R) continue;
				// (not back on itself, and not down more than the kind's limbs fall)
				const double Turn = 1.0 - Dot(Way(D), W.WayAt(N)), Climb = D.Z / Len;
				const double Cost = Len * (1.0 + 0.75 * Turn + 1.1 * std::max(0.0, 0.5 * T.Rise - Climb)) + 0.34 * Q.Run;
				if (Cost < Best)
				{
					Best = Cost;
					From = N;
				}
			}
			const double Len = Size(To - W.K[static_cast<size_t>(From)].P);
			TipOf[I] = W.Reach(From, To, Len > 4.5 ? 4 : Len > 2.2 ? 3 : 2, 0.1 * (1.0 - T.Rise), 0.05 + 0.13 * T.Gnarl, R);
		}
		// (and in each lump a few branches out toward its skin, the wood seen through its gaps)
		Dice RB(Seed ^ 0xB4A2C);
		const size_t Limbs = W.K.size();
		for (size_t I = 0; I < Cr.L.size(); ++I)
		{
			const Lump& L = Cr.L[I];
			for (int K = 0; K < 2; ++K)
			{
				const Vec U = Way(Anyhow(RB) + L.Out * 0.8 + Vec{ 0, 0, 0.25 });
				W.Reach(TipOf[I], L.C + U * (L.R * RB.Range(0.6, 0.85)), 1, 0.0, 0.0, RB);
			}
		}
		W.Thicken(T.Trunk, 0.03, T.bPollard ? 1.9 : 2.35);
		const Paint Bark = T.Bark;
		Timber(Out.Near, W, Bark, T.High, T.Gnarl, 0.0, 10, 1, Seed, 1.0);
		if (T.bPollard)
		{
			// The knuckle the poles are cut back to, year on year: a swollen, knobbly head on the stub.
			std::vector<Vec> P;
			std::vector<double> Rr;
			for (int K = 0; K <= 5; ++K)
			{
				const double F = K / 5.0;
				P.push_back(Fork + Vec{ 0, 0, -1.0 + 1.45 * F });
				Rr.push_back(T.Trunk * (0.85 + 0.42 * std::sin(TreePi * std::pow(F, 1.2))) * (K == 5 ? 0.5 : 1.0));
			}
			Tube(Out.Near, P, Rr, Times(Bark, 0.92), T.High, 1.6, 10, Seed + 7, false, 1.0);
			Tube(Out.Far, P, Rr, Times(Bark, 0.92), T.High, 1.6, 5, Seed + 7, false, 1.0);
		}

		// Near: whole boughs set in behind, in the shade, and the branch ends over them.
		Dice RN(Seed ^ 0x1EA7);
		const double Hang = std::max(0.0, -T.Rise);
		for (const Lump& L : Cr.L)
		{
			Lump Inner = L;
			Inner.R = L.R * 0.72;
			Dress(Out.Cards, Cr, Inner, T.Boughs, L.R * 1.55, 0.0, 0.2, 0.8, 0.8, T.Far, T.FarTwo, T.High - 0.25, Hang, RN);
			const int Count = std::max(4, static_cast<int>(std::lround(T.Sprays * std::pow(L.R / T.LumpR, 1.6))));
			Dress(Out.Cards, Cr, L, Count, T.SprayM, 0.35, 0.8, 0.6, 1.0, T.Near, T.NearTwo, T.High, Hang, RN);
		}

		// Far: the trunk and its limbs, and whole boughs, five or so to a lump.
		Wood WF;
		WF.K.assign(W.K.begin(), W.K.begin() + static_cast<std::ptrdiff_t>(Limbs));
		Timber(Out.Far, WF, Bark, T.High, T.Gnarl, 0.1, 5, 2, Seed, 0.95);
		Dice RF(Seed ^ 0xFA4);
		for (const Lump& L : Cr.L) Dress(Out.FarCards, Cr, L, 4 + (L.R > T.LumpR ? 1 : 0), L.R * 1.7, 0.0, 0.25, 0.7, 0.97, T.Far, T.FarTwo, T.High, Hang, RF);

		// The crown, furthest off: a score of big boughs over the whole crown as one lump after another taken together,
		// and the trunk as three sides.
		{
			std::vector<Vec> P{ { 0, 0, -0.3 }, Fork, Cr.Hub };
			std::vector<double> Rr{ T.Trunk * 1.05, T.Trunk * 0.85, T.Trunk * 0.45 };
			Tube(Out.Crown, P, Rr, Bark, T.High, 0.0, 3, Seed, false, 0.9);
			Dice RC(Seed ^ 0xC404);
			const double Aspect = T.CR / T.CV;
			const int Rings = Aspect < 0.62 ? 4 : 3;
			for (int Q = 0; Q < Rings; ++Q)
			{
				const double V = Rings == 1 ? 0.0 : 0.52 - 1.02 * Q / (Rings - 1);
				const int Round = Q == 0 ? 5 : 6;
				for (int K = 0; K < Round; ++K)
				{
					const double A = 2.0 * TreePi * (K + 0.5 * (Q % 2)) / Round + RC.Range(-0.25, 0.25);
					const Vec Side{ std::cos(A), std::sin(A), 0.0 };
					const double Reach = T.CR * Wide(V), S = std::min(1.25 * T.CR, 2.3 * T.CV / (0.6 + 0.5 * Rings)) * RC.Range(0.82, 1.02);
					const Vec Face = Way(Side + Vec{ 0, 0, 0.15 + 0.9 * std::max(0.0, V) } + Anyhow(RC) * 0.25);
					const Vec Up = Square(Vec{ 0, 0, 1 } + Anyhow(RC) * 0.35, Face);
					Vec Mid = Cr.Hub + Side * std::max(0.1 * T.CR, Reach - 0.24 * S) + Vec{ 0, 0, V * T.CV * 0.92 };
					Vec Foot = Mid - Up * (0.5 * S);
					const double Tip = Foot.Z + Up.Z * S * 0.93;
					if (Tip > T.High) Foot.Z -= Tip - T.High;
					// (painted by the lump it lies in)
					const Lump* In = &Cr.L[0];
					for (const Lump& L : Cr.L)
						if (Size(L.C - Mid) < Size(In->C - Mid)) In = &L;
					Card(Out.CrownCards, Foot, Up, Face, S, S, RC.Next() < 0.6 ? T.Far : T.FarTwo, RC.Next() < 0.5, [&](const Vec& X) { return Cr.Soft(X, *In); }, 0.85, [&](const Vec& X) { return Cr.At(X, *In, 0.97); });
				}
			}
			// (its top, seen from above: three laid over it, leaning out)
			for (int K = 0; K < 3; ++K)
			{
				const double A = 2.0 * TreePi * (K + RC.Range(0.2, 0.6)) / 3.0, S = 1.3 * T.CR;
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				const Vec Face = Way(Side * 0.35 + Vec{ 0, 0, 1 }), Up = Square(Side, Face);
				Vec Foot = Cr.Hub + Side * (-0.12 * T.CR) + Vec{ 0, 0, 0.66 * T.CV };
				const double Tip = std::max(Foot.Z, Foot.Z + Up.Z * S);
				if (Tip > T.High - 0.2) Foot.Z -= Tip - (T.High - 0.2);
				const Lump* In = &Cr.L[0];
				Card(Out.CrownCards, Foot, Up, Face, S, S, K == 1 ? T.FarTwo : T.Far, K == 2, [&](const Vec& X) { return Cr.Soft(X, *In); }, 0.85, [&](const Vec& X) { return Cr.At(X, *In, 0.97); });
			}
		}
		Out.bBoughs = true;
		Sized(Out);
	}

	void Hedge(BaseMesh& Out, const Shrub& S, uint64_t Seed)
	{
		Dice R(Seed);
		const double Foot = -S.Sunk, Half = 0.5 * (S.Top - Foot), Mid = Foot + Half;
		const Vec O{ 0, 0, Mid };
		// How far its skin is from its middle, along a way.
		auto Skin = [&](const Vec& U) {
			const double Q = std::pow(std::hypot(U.X, U.Y) / S.CR, S.Square) + std::pow(std::fabs(U.Z) / Half, S.Square);
			return std::pow(std::max(Q, 1e-9), -1.0 / S.Square) * (1.0 + 0.12 * Rough(U.X * 2.1 + 3.0, U.Y * 2.1, U.Z * 2.1 - 1.0, Seed));
		};
		auto Soft = [&](const Vec& P) { return Way(Vec{ (P.X - O.X) / S.CR, (P.Y - O.Y) / S.CR, (P.Z - O.Z) / Half + 0.15 }); };
		auto Shade = [&](const Paint& Leaf, double Tone) {
			return [&S, Leaf, Tone, Foot, O, Half](const Vec& P) {
				const double Height = Within01((P.Z - Foot) / (S.Top - Foot));
				const double Outer = Within01(Size({ (P.X - O.X) / S.CR, (P.Y - O.Y) / S.CR, (P.Z - O.Z) / Half }));
				const double Grain = Rough(P.X * 1.7, P.Y * 1.7, P.Z * 1.7, 0x5A1C);
				Paint C = Times(Leaf, Tone * (0.36 + 0.4 * Height + 0.28 * Outer * Outer) * (1.0 + 0.1 * Grain));
				C.R *= 1.0 + 0.05 * Grain;
				return Blend(C, { 122, 138, 64 }, 0.1 * Height * Outer);
			};
		};
		// The body: dark and close under the leaves, a third in from its skin.
		auto Body = [&](Mesh& M, int Sides, int Bands, double Share) {
			std::vector<std::vector<uint32_t>> Ring;
			const Paint Dark = Blend(Times(S.Leaf, 0.6), { 30, 40, 24 }, 0.3);
			const uint32_t Top = Put(M, O + Vec{ 0, 0, Share * Skin({ 0, 0, 1 }) }, { 0, 0, 1 }, Times(Dark, 1.2));
			for (int B = 1; B < Bands; ++B)
			{
				Ring.emplace_back();
				const double Pol = TreePi * B / Bands;
				for (int K = 0; K < Sides; ++K)
				{
					const double A = 2.0 * TreePi * (K + 0.5 * (B % 2)) / Sides;
					const Vec U{ std::sin(Pol) * std::cos(A), std::sin(Pol) * std::sin(A), std::cos(Pol) };
					Ring.back().push_back(Put(M, O + U * (Share * Skin(U)), U, Times(Dark, 0.8 + 0.4 * std::cos(Pol))));
				}
			}
			for (int K = 0; K < Sides; ++K)
			{
				const size_t A = static_cast<size_t>(K), C = static_cast<size_t>((K + 1) % Sides);
				Three(M, Top, Ring[0][A], Ring[0][C]);
				for (size_t B = 0; B + 1 < Ring.size(); ++B)
				{
					// (each band's points stand half a side round from the last's)
					if (B % 2 == 0)
					{
						Three(M, Ring[B][A], Ring[B + 1][A], Ring[B][C]);
						Three(M, Ring[B][C], Ring[B + 1][A], Ring[B + 1][C]);
					}
					else
					{
						Three(M, Ring[B][A], Ring[B + 1][A], Ring[B + 1][C]);
						Three(M, Ring[B][A], Ring[B + 1][C], Ring[B][C]);
					}
				}
			}
			// (open below: it stands in the ground)
		};
		auto Leaves = [&](Mesh& M, int Count, double Metres, double Deep, bool bFar, double Dim, Dice& Rl) {
			for (int K = 0; K < Count; ++K)
			{
				const double Zf = 0.99 - 1.72 * (K + 0.5) / Count, An = K * 2.39996 + Rl.Range(-0.5, 0.5);
				const double Ring = std::sqrt(std::max(0.0, 1.0 - Zf * Zf));
				const Vec U{ Ring * std::cos(An), Ring * std::sin(An), Zf };
				const double Sz = Metres * Rl.Range(0.8, 1.2);
				const bool bOther = Rl.Next() < S.Other;
				const Vec At = O + U * (Skin(U) * Rl.Range(1.0 - Deep, 1.0));
				Vec Face, Up, From;
				if (Rl.Next() < (bFar ? 0.75 : 0.62))
				{
					Face = Way(U + Anyhow(Rl) * 0.45);
					Up = Square(Vec{ 0, 0, 1 } + U * 0.3 + Anyhow(Rl) * 0.7, Face);
					From = At - Up * (0.5 * Sz);
				}
				else
				{
					Up = Way(U + Vec{ 0, 0, 0.55 } + Anyhow(Rl) * 0.4);
					Face = Square(Vec{ 0, 0, 0.6 } + U * 0.4 + Anyhow(Rl) * 0.9, Up);
					From = At - Up * (0.6 * Sz);
				}
				if (Zf > 0.35 && Rl.Next() < 0.35) From.Z += Rl.Range(0.0, S.Loose);
				const double Tip = From.Z + std::max(0.0, Up.Z) * Sz * 0.93;
				if (Tip > S.Top + S.Loose * 0.4) From.Z -= Tip - (S.Top + S.Loose * 0.4);
				Card(M, From, Up, Face, Sz, Sz, bFar ? S.Far : bOther ? S.NearTwo : S.Near, Rl.Next() < 0.5, Soft, 0.65, Shade(bOther ? S.Second : S.Leaf, Dim * Rl.Range(0.88, 1.12)));
			}
		};
		Body(Out.Near, 7, 5, 0.6);
		Dice RN(Seed ^ 0x1EA7);
		// (whole boughs over the body first, in the shade; the branch ends over them)
		Leaves(Out.Cards, 16, 1.2 * S.CR, 0.3, true, 0.8, RN);
		Leaves(Out.Cards, S.Sprays, S.SprayM, 0.25, false, 1.0, RN);
		Body(Out.Far, 5, 4, 0.6);
		Dice RF(Seed ^ 0xFA4);
		Leaves(Out.FarCards, 17, 1.3 * S.CR, 0.25, true, 1.0, RF);
		Out.bBoughs = true;
		Sized(Out);
	}
}
