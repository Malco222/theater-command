#include "Battle/LandTree.h"

#include "Battle/LandBoughCuts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <iterator>
#include <vector>

namespace LandTree
{
	namespace
	{
		using LandField::BaseMesh;
		using LandField::Mesh;
		using LandField::Rgb8;

		constexpr double TreePi = 3.14159265358979323846;

		/** The most triangles a tree near the eye may have, wood and boughs together (the field test holds every kind to it). */
		constexpr size_t NearMost = 3100;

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

		/** How wide one length of each bark's picture is on the wood, metres. */
		double RindMetres(Rind Of)
		{
			constexpr double Wide[] = { 1.0, 0.95, 0.8, 1.1, 0.8, 0.85, 0.5, 0.6, 1.5 };
			return Wide[static_cast<int>(Of)];
		}

		/** Where a point of wood lies on its bark's picture (RindStep). */
		void OnRind(Mesh& M, Rind Of, double Round, double Up)
		{
			M.Uvs.resize(2 * M.Points(), 0.0f);
			if (Of == Rind::None) return;
			M.Uvs[M.Uvs.size() - 2] = RindStep * static_cast<float>(Of) + static_cast<float>(Round);
			M.Uvs[M.Uvs.size() - 1] = static_cast<float>(Up);
		}

		/** The bark a piece of a tree's wood wears: its own near the eye, none on its further levels, where a bark is no more
		 * than the paint it is about, and none at all where the game draws no barks. */
		Rind Worn(const BaseMesh& Out, const Mesh& M, Rind Of) { return Out.bRinds && &M == &Out.Near ? Of : Rind::None; }

		/** The knots of a length of wood with a point more between two of them where it is thick enough to be looked at and
		 * bends by more than about twenty-five degrees at either, on a curve through them all: a limb bends there, it does not break. */
		void Curve(const std::vector<Vec>& P, const std::vector<double>& R, std::vector<Vec>& Bent, std::vector<double>& Thin)
		{
			Bent.assign(1, P[0]); // (as a list in braces g++ 13 calls it out of bounds under the sanitizers' flags: a false alarm)
			Thin.assign(1, R[0]);
			for (size_t K = 1; K < P.size(); ++K)
			{
				const Vec Before = K > 1 ? P[K - 2] : P[0] * 2.0 - P[1], After = K + 1 < P.size() ? P[K + 1] : P[K] * 2.0 - P[K - 1];
				const Vec Along = Way(P[K] - P[K - 1]);
				const double Bend = std::min(Dot(Along, Way(P[K - 1] - Before)), Dot(Along, Way(After - P[K])));
				if (R[K - 1] > 0.075 && Bend < 0.92 && Size(P[K] - P[K - 1]) > 1.6 * R[K - 1])
				{
					Bent.push_back((P[K - 1] + P[K]) * 0.5625 - (Before + After) * 0.0625);
					Thin.push_back(0.5 * (R[K - 1] + R[K]));
				}
				Bent.push_back(P[K]);
				Thin.push_back(R[K]);
			}
		}

		/** Where a limb leaves the wood it grew from: a place on that wood's middle, the way it runs there and its thickness. */
		struct Crotch
		{
			Vec P, Along;
			double R = 0.0;
		};

		/** One length of wood along a run of knots: rings turned with it, sharing their points, its bark darker and
		 * mossier at its foot, its thickness swelling and pinching as Gnarl says. Sides by its thickness, at most Most. It
		 * wears Of, a whole number of times round, so that the picture meets itself where a ring closes; with a bark on, near
		 * the eye, it bends along a curve through its knots. A limb (Leaves) runs over into the wood it leaves: its bark turns the
		 * way that wood's does and it stands on a foot drawn down along it, or it looks like a pipe pushed on. */
		void Tube(Mesh& M, const std::vector<Vec>& Knots, const std::vector<double>& Thicks, const Paint& Bark, double High, double Gnarl, int Most, uint64_t Seed, bool bFoot, double Dim, Rind Of = Rind::None, const Crotch* Leaves = nullptr)
		{
			if (Knots.size() < 2) return;
			std::vector<Vec> Bent;
			std::vector<double> Thin;
			// (not a forest giant's: its every limb is as thick as an oak's trunk, and thirty metres from the eye)
			// (a limb's first ring lies hidden in the wood it leaves: how thick it is shows at its second)
			const double Thick = Leaves ? std::max(Thicks[0], Thicks[1]) : Thicks[0];
			const bool bBends = Of != Rind::None && Knots.size() > 2 && Thick > 0.075 && High < 25.0;
			if (bBends) Curve(Knots, Thicks, Bent, Thin);
			const std::vector<Vec>& P = bBends ? Bent : Knots;
			const std::vector<double>& R = bBends ? Thin : Thicks;
			const double Round = Of == Rind::None ? 0.0 : std::clamp(std::round(2.0 * TreePi * Thick / RindMetres(Of)), 1.0, 7.0);
			// (up it by the same measure, or a twig's bark is drawn out long; each length from a place of its own)
			const double Metres = Of == Rind::None ? 1.0 : std::max(0.25, 2.0 * TreePi * Thick / Round);
			double Up = Of == Rind::None ? 0.0 : static_cast<double>(Seed % 97) / 97.0;
			const int Sides = std::max(3, std::min(Most, Thick > 0.25 ? 9 : Thick > 0.15 ? 6 : Thick > 0.085 ? 5 : Thick > 0.055 ? 4 : 3));
			// (a birch's scars stand out one by one, and up a bare stem the same ones came round at even steps, like a printed
			// ribbon: its picture goes round the stem as it goes up it, and is drawn out here and closed up there)
			double Long = 0.0;
			for (size_t K = 1; K < P.size(); ++K) Long += Size(P[K] - P[K - 1]) / Metres;
			const double Turns = Of == Rind::Birch ? std::min(0.37, (RindStep - 0.2 - Round) / (1.35 * Long + 1.0)) : 0.0;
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
				if (K > 0) Up += Size(P[K] - P[K - 1]) / Metres * (Of == Rind::Birch ? 1.0 + 0.3 * Rough(P[K].Z * 0.9, 0.0, 0.0, Seed) : 1.0);
				if (Of != Rind::None && bLast && R[K] < 0.012)
				{
					// (a twig runs out to a point)
					const Paint C = Times(Bark, 0.52 * Dim);
					const uint32_t End = Put(M, P[K], Along, C);
					OnRind(M, Of, 0.5 * Round + Turns * Up, Up);
					for (int S = 0; S < Sides; ++S) Three(M, Before[static_cast<size_t>(S)], Before[static_cast<size_t>(S) + 1], End);
					break;
				}
				// (with a bark on, the ring's first point stands twice, at the picture's one end and at its other)
				const int Points = Sides + (Of == Rind::None ? 0 : 1);
				for (int S = 0; S < Points; ++S)
				{
					const double A = 2.0 * TreePi * (S % Sides) / Sides;
					const Vec Out = Side * std::cos(A) + Over * std::sin(A);
					double Rr = R[K];
					if (Thick > 0.1)
					{
						const Vec Q = P[K] + Out * Rr;
						Rr *= 1.0 + (0.06 + 0.12 * Gnarl) * Rough(Q.X * 2.3 + 11.0, Q.Y * 2.3, Q.Z * 1.1, Seed);
						// (the roots: the foot spread wide, a buttress here and there)
						if (bFoot) Rr *= 1.0 + (0.55 + 0.35 * std::sin(3.0 * A + static_cast<double>(Seed % 7))) * std::exp(-std::max(0.0, P[K].Z + 0.25) * 2.2);
					}
					Vec Q = P[K] + Out * Rr;
					Vec Faces = Way(Out + Along * (bLast ? 0.4 : 0.0));
					if (Leaves)
					{
						const Vec From = Q - Leaves->P, Aside = From - Leaves->Along * Dot(From, Leaves->Along);
						const double Joins = Within01((1.9 * Leaves->R - Size(Aside)) / Leaves->R);
						if (Joins > 0.0)
						{
							Faces = Way(Faces * (1.0 - 0.7 * Joins) + Way(Aside) * (0.7 * Joins));
							Q = Q - Leaves->Along * (0.8 * Joins * Rr * std::max(0.0, -Dot(Out, Leaves->Along)));
						}
					}
					const double Clear = Within01(P[K].Z / std::max(1.0, 0.35 * High));
					const double Grain = Rough(Q.X * 5.0, Q.Y * 5.0, Q.Z * 2.0, 0xBA4C);
					Paint C = Blend(Moss, Bark, 0.25 + 0.75 * Clear);
					C = Times(C, (0.86 + 0.18 * Grain) * Dim * (0.9 + 0.1 * Out.Z));
					// (and near the eye a twig is darker than its trunk: as pale as that, it stood out of the leaves like a bone)
					if (Of != Rind::None) C = Times(C, 0.6 + 0.4 * Within01((R[K] - 0.02) / 0.13));
					// (its foot is dark with splashed earth and moss, a birch's black and cracked)
					if (Of != Rind::None && bFoot) C = Times(C, 1.0 - (Of == Rind::Birch ? 0.5 : 0.28) * Within01(1.0 - (P[K].Z - 0.1) / 0.8));
					Now.push_back(Put(M, Q, Faces, C));
					if (Of != Rind::None || !M.Uvs.empty()) OnRind(M, Of, Round * S / Sides + Turns * Up, Up);
				}
				if (K > 0)
					for (int S = 0; S < Sides; ++S)
					{
						const size_t A = static_cast<size_t>(S), B = static_cast<size_t>((S + 1) % Points);
						Three(M, Before[A], Before[B], Now[B]);
						Three(M, Before[A], Now[B], Now[A]);
					}
				Before = Now;
			}
		}

		/**
		 * A tree's roots, for the film's trees near the eye: low ridges running out of its foot on every side, winding, and
		 * diving into the ground a step or two off. Without them a trunk met the grass in one clean ring, as a post does that
		 * was sawn off and stood there. Trunk: how thick it is a little over its foot. They go deep, for ground that falls away.
		 * bSnow: half drowned in the snow, and turned aside, so that no snow is painted along their backs: gray from end to
		 * end, a winter oak's stood round its foot as smooth cones.
		 */
		void Roots(Mesh& M, double Trunk, const Paint& Bark, Rind Of, uint64_t Seed, bool bSnow)
		{
			Dice R(Seed ^ 0x5007);
			const int Count = Trunk > 0.2 ? 6 : 5;
			const double Slight = Within01((0.3 - Trunk) / 0.15); // (a slight tree's are broad and low for it, or they are thorns)
			const Paint Moss = Blend(Bark, { 62, 70, 42 }, 0.55);
			const double First = R.Range(0.0, 2.0 * TreePi), Wide = RindMetres(Of);
			for (int K = 0; K < Count; ++K)
			{
				const double A = First + 2.0 * TreePi * (K + R.Range(-0.27, 0.27)) / Count, High = Trunk * R.Range(1.3, 2.4) * (1.0 - 0.2 * Slight) * (bSnow ? 0.5 : 1.0), Long = Trunk * R.Range(2.5, 3.8) * (1.0 + 0.25 * Slight) * (bSnow ? 0.62 : 1.0), Winds = R.Range(-0.5, 0.5), Broad = Trunk * R.Range(0.4, 0.56) * (1.0 + 0.45 * Slight);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 }, Over{ -Side.Y, Side.X, 0.0 };
				constexpr int Steps = 5, Across = 5;
				constexpr double At[Across] = { -1.3, -0.62, 0.0, 0.62, 1.3 }, Falls[Across] = { 1.0, 0.24, 0.0, 0.24, 1.0 };
				uint32_t Before[Across] = {}, Now[Across] = {};
				const double Shift = R.Next();
				for (int B = 0; B <= Steps; ++B)
				{
					// (from inside the trunk, falling steeply off it, then along the ground and under it)
					const double F = static_cast<double>(B) / Steps, Off = 0.62 * Trunk + Long * std::pow(F, 1.25);
					const Vec On = Side * Off + Over * (Winds * Long * F * F);
					// (steeply at its end: over the edge of a hedge's bank it goes down its side, and does not stand out into the air)
					const double Crest = High * std::pow(1.0 - F, 2.6) + 0.24 * Trunk * (1.0 - F) - 0.06 * F - 0.85 * Long * std::pow(F, 5.0), W = Broad * (1.0 - 0.94 * std::pow(F, 1.3));
					for (int C = 0; C < Across; ++C)
					{
						const bool bGround = C == 0 || C == Across - 1;
						const Vec P = On + Over * (W * At[C]) + Vec{ 0, 0, bGround ? std::min(-0.35, Crest - 0.3) * std::min(1.0, 0.4 + 2.0 * (1.0 - F)) : Crest - 0.9 * W * Falls[C] };
						// (where it leaves the trunk it takes the light as the trunk there does, and it is as dark as the trunk's own foot:
						// paler and turned to the sky, a winter wood's roots stood round black trunks as grey fins)
						const Vec N = Way(Way(Over * At[C] + Vec{ 0, 0, 0.6 - 0.4 * Falls[C] } + Side * 0.4) * std::min(1.0, 0.35 + 1.6 * F) + Side * std::max(0.0, 0.65 - 1.6 * F));
						const Vec Turned = bSnow ? Way(Vec{ N.X, N.Y, 0.35 * N.Z }) : N;
						const double Low = bGround ? 0.5 : 1.0 - 0.8 * Falls[C];
						Now[C] = Put(M, P, Turned, Times(Blend(Bark, Moss, 0.25 + 0.45 * F), Low * (0.84 + 0.16 * Rough(P.X * 5.0, P.Y * 5.0, P.Z * 2.0, 0xBA4C)) * (Of == Rind::Birch ? 0.5 : 0.72)));
						OnRind(M, Of, Shift + 0.2 * C, Off / Wide);
					}
					if (B > 0)
						for (int C = 0; C + 1 < Across; ++C)
						{
							Three(M, Before[C], Now[C], Now[C + 1]);
							Three(M, Before[C], Now[C + 1], Before[C + 1]);
						}
					std::copy(Now, Now + Across, Before);
				}
			}
		}

		/** The skeleton with its sharp corners drawn in: a limb that turns back on itself in one knot reads as a broken stick
		 * once its leaves are down. So does an end that turns off square: it goes on more nearly as its limb went. */
		Wood Eased(Wood W)
		{
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				std::vector<int> Next(W.K.size(), -1);
				for (size_t N = 0; N < W.K.size(); ++N)
					if (W.K[N].From >= 0)
					{
						int& Best = Next[static_cast<size_t>(W.K[N].From)];
						if (Best < 0 || W.K[N].R > W.K[static_cast<size_t>(Best)].R) Best = static_cast<int>(N);
					}
				for (size_t N = 0; N < W.K.size(); ++N)
				{
					Knot& At = W.K[N];
					if (At.From < 0) continue;
					const Knot& Foot = W.K[static_cast<size_t>(At.From)];
					const Vec Before = Foot.P;
					if (Next[N] < 0)
					{
						if (Foot.From < 0) continue;
						const Vec Went = Way(Before - W.K[static_cast<size_t>(Foot.From)].P), Goes = At.P - Before;
						if (Dot(Went, Way(Goes)) < 0.7) At.P = Before + Way(Went + Way(Goes) * 0.9) * (0.8 * Size(Goes));
						continue;
					}
					const Vec After = W.K[static_cast<size_t>(Next[N])].P;
					const double Bend = Dot(Way(At.P - Before), Way(After - At.P));
					if (Bend < 0.8) At.P = At.P + ((Before + After) * 0.5 - At.P) * std::min(0.5, 0.45 * (0.8 - Bend));
				}
			}
			return W;
		}

		/** The whole skeleton as wood: from each fork its thickest branch carries on as one length, the others start their
		 * own inside it. Nothing thinner than Least is made; every Skip-th knot kept on what is left (1 all of them). Twigs: if
		 * not 0, only what grew from that knot on. */
		void Timber(Mesh& M, const Wood& W, const Paint& Bark, double High, double Gnarl, double Least, int Most, int Skip, uint64_t Seed, double Dim, Rind Of = Rind::None, size_t Twigs = 0)
		{
			std::vector<std::vector<int>> Kids(W.K.size());
			for (size_t N = 0; N < W.K.size(); ++N)
				if (W.K[N].From >= 0) Kids[static_cast<size_t>(W.K[N].From)].push_back(static_cast<int>(N));
			std::vector<std::pair<int, int>> Starts; // (a length's first knot, the knot it starts inside or -1)
			if (Twigs == 0 && !W.K.empty()) Starts.push_back({ 0, -1 });
			for (size_t N = Twigs; N < W.K.size() && Twigs > 0; ++N)
				if (W.K[N].From < static_cast<int>(Twigs)) Starts.push_back({ static_cast<int>(N), W.K[N].From });
			for (size_t S = 0; S < Starts.size(); ++S)
			{
				std::vector<Vec> P;
				std::vector<double> R;
				Crotch Leaves;
				int At = Starts[S].first;
				if (Starts[S].second >= 0)
				{
					const Knot& In = W.K[static_cast<size_t>(Starts[S].second)];
					const Knot& First = W.K[static_cast<size_t>(At)];
					if (Of != Rind::None && Skip == 1 && First.R > 0.03)
					{
						// (near the eye: from well inside the wood it leaves and from below, or its open end stands out of the bark as
						// the ring of a pipe pushed on; so it comes out of the bark a little at a time, swollen, as a limb does)
						const Vec Goes = First.P - In.P, Along = Way(Goes), Up = W.WayAt(Starts[S].second);
						const double Len = Size(Goes), Aside = std::max(0.35, std::sqrt(std::max(0.0, 1.0 - Dot(Along, Up) * Dot(Along, Up))));
						const Vec Side = Way(Along - Up * Dot(Along, Up), Square({ 1.0, 0.13, 0.07 }, Up));
						P.push_back(In.P - Up * (1.5 * In.R) + Side * (0.4 * In.R));
						R.push_back(std::min(0.42 * In.R, First.R));
						Leaves = { In.P, Up, In.R };
						const double Out = 0.95 * In.R / Aside, Slim = Out + 1.3 * In.R;
						if (Out < 0.55 * Len)
						{
							P.push_back(In.P + Along * Out);
							R.push_back(std::min(0.85 * In.R, First.R * 1.4));
							if (Slim < 0.75 * Len)
							{
								P.push_back(In.P + Along * Slim);
								R.push_back(First.R * 1.06);
							}
						}
					}
					else
					{
						P.push_back(In.P);
						R.push_back(std::min(In.R * 0.95, First.R * 1.25));
					}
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
				Tube(M, P, R, Bark, High, Gnarl, Most, Seed + S * 13, S == 0 && Twigs == 0, Dim, Of, Leaves.R > 0.0 ? &Leaves : nullptr);
			}
		}

		// ------------------------------------------------------------------ leaves

		// Winter's paints: bare twigs and a hedge's thorn.
		const Paint TwigPaint{ 106, 94, 84 }, ThornPaint{ 84, 72, 62 };
		// A wood in the snow is a dark one: its twigs and its needles, and the snow only where a bough lies level under the
		// open sky. Every bough of it in its snow picture, a bare crown closes into one white ball from a hundred metres (its
		// twigs are half snow, and far off the picture keeps no gaps between them), and a wood of such crowns is a field of
		// cauliflowers, whiter than the snow it stands in. So: wet twigs under a frost (FrostPaint), and here and there a bough
		// that bears its snow, a day or two old (LadenPaint; new snow's, which the pictures are made for, is SNOW_PAINT there).
		// (A shrub is a closed heap of twigs that shades itself, beside white ground: in a wet twig's paint it stood in a snowy
		// village as a black ball. Its thorn and hazel are the dry grey-brown of frozen bark.)
		const Paint WetTwigPaint{ 72, 66, 60 }, WetThornPaint{ 118, 109, 99 }, FrostPaint{ 150, 150, 150 }, LadenPaint{ 158, 162, 168 };

		/** Whether a bough bears snow: one in so many (Share) of those that lie level and high enough for it (Open, 0 to 1).
		 * Taken from where it grows, so that no tree changes its shape for it. */
		bool Bears(const Vec& Foot, double Open, double Share) { return 0.5 + 0.5 * Rough(std::floor(Foot.X * 32.0), std::floor(Foot.Y * 32.0), std::floor(Foot.Z * 32.0), 0x5A0E) < Share * Within01(Open); }

		/** One rounded mass of leaves in the crown. */
		struct Lump
		{
			Vec C, Out;
			double R = 1.0, Tone = 1.0, Warm = 0.0;
			double Flat = 1.0; // its height for its width
		};

		/**
		 * One bough's own way to the light and its own tone, its foot in the shade of the boughs round it. Lit and painted
		 * all alike, a lump's boughs run together into one smooth pale ball and a crown of such lumps reads as a cauliflower;
		 * a fir's hang as flat green sheets. Taken from where it grows, so that no tree changes its shape for it.
		 */
		struct Lone
		{
			Vec Foot, Up, Lean;
			double Long, Tone, Low, Rise;
			/** Its foot, the way its tip points and its length; how far it may lean from the light round it, how far its tone
			 * may part from theirs, and its paint at its foot and at its tip. */
			Lone(const Vec& At, const Vec& To, double Metres, double Leans, double Tones, double AtFoot, double AtTip) :
				Foot(At), Up(To), Long(Metres), Low(AtFoot), Rise(AtTip - AtFoot)
			{
				auto Own = [&At](double Fine, uint64_t Which) { return Rough(At.X * Fine, At.Y * Fine, At.Z * Fine, 0xB0060 + Which); };
				Lean = Vec{ Own(2.3, 0), Own(2.3, 1), 0.7 * Own(2.3, 2) } * Leans;
				Tone = std::min(1.06, 1.0 + Tones * Own(1.9, 3));
			}
			Vec Light(const Vec& Round) const { return Way(Round + Lean); }
			Paint Leaves(const Paint& C, const Vec& P) const { return Times(C, Tone * (Low + Rise * Within01(Dot(P - Foot, Up) / Long))); }
		};

		/** A bare bough's picture with snow lying on it. */
		int InSnow(int CellOf) { return CellOf == TwigBough ? SnowTwigBough : SnowTwigs; }

		/** What lights and paints a crown's leaves: how much of the sky each place sees through the other lumps. */
		struct Crown
		{
			std::vector<Lump> L;
			Vec Hub;
			double CR = 1.0, CV = 1.0, Zb = 0.0, Zt = 1.0, Light = 0.2;
			Paint Leaf;
			bool bBare = false; // (its leaves down: nothing shades its twigs)
			bool bSnow = false; // (and snow lying on them)
			bool bFilm = false; // (its leaves lit one by one, which darkens its inside once more: its paint darkens it less)
			double Upright = 0.0;

			/** The leaves a way out of the crown runs through, in metres. */
			double Through(const Vec& P, const Vec& D) const
			{
				double Sum = 0.0;
				for (const Lump& One : L)
				{
					Vec Q = P - One.C;
					Q.Z /= One.Flat;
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
				return Way(Way(P - One.C, One.Out) * 0.36 + Whole * 0.6 + Vec{ 0, 0, 0.1 }, One.Out);
			}
			/** A bough of it (bare, its twigs take the light more alike: nothing shades them). */
			Lone Alone(const Vec& Foot, const Vec& Up, double Metres) const { return bBare ? Lone(Foot, Up, Metres, 0.5, 0.12, 0.94, 1.04) : Lone(Foot, Up, Metres, 0.7, 0.36, bFilm ? 0.8 : 0.62, bFilm ? 1.0 : 1.04); }
			/** Whether a bough of it, its foot at Foot and its face as given, bears snow. */
			bool Laden(const Vec& Foot, const Vec& Face) const { return bSnow && Bears(Foot, (Face.Z - 0.35) / 0.4 * Within01((Foot.Z - Zb) / (0.4 * (Zt - Zb))), 0.16); }
			/** Its paint at a place in a lump, for a bough so far out of the light (Dark), bare or laden with snow. */
			Paint At(const Vec& P, const Lump& One, double Dark, bool bLaden = false) const
			{
				const double Height = Within01((P.Z - Zb) / std::max(0.5, Zt - Zb));
				const double Grain = Rough(P.X * 0.9, P.Y * 0.9, P.Z * 0.9, 0x7EAF);
				if (bBare)
				{
					// (snow on its twigs: a frost over the top of each lump, the wood dark under it)
					const Paint Wood = bLaden ? LadenPaint : bSnow ? Blend(Leaf, FrostPaint, 0.2 * Within01((P.Z - One.C.Z) / One.R)) : Leaf;
					return Times(Wood, One.Tone * Dark * (0.86 + 0.14 * Height) * (1.0 + 0.07 * Grain));
				}
				const double Sky = Open(P);
				// (its open side about 0.9 of the leaf's own paint: any more, and with the film's grade taking the green out of it
				// a sunlit top is a pale one)
				const double Lit = (bFilm ? 0.7 + 0.19 * Sky + 0.05 * Height : 0.46 + 0.46 * Sky + 0.05 * Height) * Dark;
				Paint C = Times(Leaf, One.Tone * Lit * (1.0 + 0.09 * Grain));
				const double Warm = One.Warm + 0.05 * Grain + 0.05 * (Sky - 0.5);
				C.R *= 1.0 + Warm;
				C.B *= 1.0 - 0.8 * Warm;
				C = Blend(C, { 24, 38, 28 }, (bFilm ? 0.1 : 0.22) * Within01(1.0 - 1.5 * Sky));
				return Blend(C, { 118, 134, 62 }, 0.4 * Light * Within01(2.0 * Sky - 0.9) * (0.35 + 0.65 * Height));
			}
		};

		// The film's picture (T_LandBoughsFilm.png) draws some of the cells anew, in the same places: where a tree is built for
		// it (BaseMesh::bRinds), Drawn names those cells by numbers past the 32, which have outlines of their own.
		constexpr int Cells = 32;
		int PlaceOf(int CellOf) { return CellOf < Cells ? CellOf : FilmCells[CellOf - Cells]; }
		int Drawn(const BaseMesh& Out, int CellOf)
		{
			for (int K = 0; Out.bRinds && K < static_cast<int>(std::size(FilmCells)); ++K)
				if (FilmCells[K] == CellOf) return Cells + K;
			return CellOf;
		}

		/** A card W across and H high carrying one cell of the boughs' picture: its branch's foot at Foot, its tip along Up,
		 * its face as near Face as may be. bCut: cut close round the cell's leaves (LandBoughCuts.h), since the graphics chip
		 * pays for a card's holes as for its leaves; whole, two triangles, on the furthest level, where a card is small and
		 * the trees are many. Its normals bent Bend of the way to Soft at each corner, its paint from Colour. bTurned: the
		 * cell mirrored. */
		void Card(Mesh& M, const Vec& Foot, const Vec& Up, const Vec& Face, double W, double H, int CellOf, bool bTurned, const std::function<Vec(const Vec&)>& Soft, double Bend, const std::function<Paint(const Vec&)>& Colour, bool bCut = true)
		{
			static constexpr float Whole[4][2] = { { 0.004f, 0.002f }, { 0.996f, 0.002f }, { 0.996f, 0.998f }, { 0.004f, 0.998f } };
			const Vec U = Way(Up), F = Square(Face, U), Rt = Cross(U, F); // (the viewer's right, seen from the front)
			const int Corners = bCut ? CutCorners : 4, Place = PlaceOf(CellOf);
			uint32_t At[CutCorners];
			for (int K = 0; K < Corners; ++K)
			{
				const int Of = bTurned ? Corners - 1 - K : K;
				const float* C = bCut ? CutAt[CellOf][Of] : Whole[Of];
				const Vec P = Foot + Rt * (W * (bTurned ? 0.5 - C[0] : C[0] - 0.5)) + U * (H * C[1]);
				At[K] = Put(M, P, Way(F * (1.0 - Bend) + Soft(P) * Bend, F), Colour(P));
				M.Uvs.push_back(static_cast<float>(0.25 * (Place % 4 + C[0])));
				M.Uvs.push_back(static_cast<float>(0.125 * (Place / 4 + 1.0 - C[1])));
			}
			for (int K = 2; K < Corners; ++K) Three(M, At[0], At[K - 1], At[K]);
		}

		/** Snow on the wood: what faces up by more than Up white, Share of the way. */
		void Whiten(Mesh& M, double Up, double Share)
		{
			for (size_t K = 0; K < M.Colours.size(); ++K)
			{
				const double T = Share * Within01((M.Normals[3 * K + 2] - Up) / 0.3);
				if (T > 0.0) M.Colours[K] = Bytes(Blend({ double(M.Colours[K].R), double(M.Colours[K].G), double(M.Colours[K].B) }, { 226, 231, 238 }, T));
			}
		}

		/** A card bent along a run of points (its foot at the first, its tip at the last), W across, one cell of the picture
		 * laid along it. Side: across it at its foot, to the right of one who looks out along it, so that its face is up.
		 * Fold: how far its two halves hang below its rib, a share of half its width (a palm's leaf, a fir's limb); 0 flat,
		 * one strip wide. */
		void Strip(Mesh& M, const std::vector<Vec>& P, const Vec& Side, double W, double Fold, int CellOf, bool bTurned, const std::function<Vec(const Vec&)>& Soft, double Bend, const std::function<Paint(const Vec&, double)>& Colour)
		{
			const int Wide = Fold > 0.0 ? 3 : 2, Place = PlaceOf(CellOf);
			// (no wider than the picture's leaves reach at each of its points, nor at any height between two of them)
			std::vector<std::array<double, 2>> Edge(P.size(), { 0.5, 0.5 });
			for (int Side_ = 0; Side_ < 2; ++Side_)
			{
				const double Sign = Side_ ? 1.0 : -1.0, Last = static_cast<double>(P.size() - 1);
				for (int H = 0; H < CutHeights; ++H)
				{
					const double At = Last * H / (CutHeights - 1), Reach = Sign * (CutEdge[CellOf][H][Side_] - 0.5);
					const size_t K = std::min(P.size() - 2, static_cast<size_t>(At));
					const double T = At - static_cast<double>(K), Got = Sign * (Edge[K][static_cast<size_t>(Side_)] * (1.0 - T) + Edge[K + 1][static_cast<size_t>(Side_)] * T - 0.5);
					if (Got >= Reach) continue;
					if (T < 1.0) Edge[K][static_cast<size_t>(Side_)] += Sign * (Reach - Got);
					if (T > 0.0) Edge[K + 1][static_cast<size_t>(Side_)] += Sign * (Reach - Got);
				}
			}
			std::vector<uint32_t> Before, Now;
			for (size_t K = 0; K < P.size(); ++K)
			{
				const double T = static_cast<double>(K) / static_cast<double>(P.size() - 1);
				const Vec Along = Way((K + 1 < P.size() ? P[K + 1] : P[K]) - (K > 0 ? P[K - 1] : P[K]));
				const Vec Rt = Square(Side, Along), F = Cross(Rt, Along); // (its face: up, where it lies level)
				Now.clear();
				for (int C = 0; C < Wide; ++C)
				{
					// (A: across the picture; S: across the strip, -1 to 1)
					const bool bLeft = (C == 0) != bTurned;
					const double A = Wide == 3 && C == 1 ? 0.5 : bLeft ? std::max(0.002, Edge[K][0]) : std::min(0.998, Edge[K][1]), S = (2.0 * A - 1.0) * (bTurned ? -1.0 : 1.0);
					const Vec Q = P[K] + Rt * (0.5 * W * S) - F * (Fold * 0.5 * W * std::fabs(S));
					const Vec N = Way(F + Rt * (Fold * S));
					Now.push_back(Put(M, Q, Way(N * (1.0 - Bend) + Soft(Q) * Bend, N), Colour(Q, T)));
					M.Uvs.push_back(static_cast<float>(0.25 * (Place % 4 + A)));
					M.Uvs.push_back(static_cast<float>(0.125 * (Place / 4 + 1.0 - (0.004 + 0.992 * T))));
				}
				if (K > 0)
					for (size_t C = 0; C + 1 < Now.size(); ++C)
					{
						Three(M, Before[C], Before[C + 1], Now[C + 1]);
						Three(M, Before[C], Now[C + 1], Now[C]);
					}
				Before = Now;
			}
		}

		/** Its size as built: to where its wood and its leaves end (a card's corners stand a little off its leaves). */
		void Sized(BaseMesh& B)
		{
			float R = 0.0f, H = 0.0f;
			auto See = [&R, &H](float X, float Y, float Z) {
				R = std::max(R, std::hypot(X, Y));
				H = std::max(H, Z);
			};
			for (size_t K = 0; K + 2 < B.Near.Positions.size(); K += 3) See(B.Near.Positions[K], B.Near.Positions[K + 1], B.Near.Positions[K + 2]);
			const std::vector<float>& P = B.Cards.Positions;
			constexpr size_t Each = 3 * CutCorners;
			for (size_t K = 0; K + Each <= P.size(); K += Each)
			{
				float Mid[3] = {};
				for (size_t C = 0; C < Each; ++C) Mid[C % 3] += P[K + C] / CutCorners;
				for (size_t C = 0; C < Each; C += 3) See(Mid[0] + (P[K + C] - Mid[0]) * 0.92f, Mid[1] + (P[K + C + 1] - Mid[1]) * 0.92f, Mid[2] + (P[K + C + 2] - Mid[2]) * 0.92f);
			}
			B.Radius = R;
			B.Height = H;
			if (!B.Near.Uvs.empty()) B.Near.Uvs.resize(2 * B.Near.Points(), 0.0f);
		}

		/**
		 * The shade inside a crown: a rough dark body well under its leaves, Reach metres from O each way. Seen only where
		 * the leaves part, and there as the dark one sees inside a tree; what it is for is behind it, since the leaves on a
		 * tree's far side, and in a wood on every tree beyond, are never worked out where it stands before them.
		 */
		void Dusk(Mesh& M, const Vec& O, const std::function<double(const Vec&)>& Reach, int Sides, int Bands, const Paint& Dark, Rind Of = Rind::None)
		{
			if (Of != Rind::None)
			{
				// (the same body with the twigs' picture round it: a ring's first point twice, and one point at each end for
				// every side, or the picture is drawn together there)
				const double Wide = RindMetres(Of), Round = std::clamp(std::round(2.0 * TreePi * Reach({ 1, 0, 0 }) / Wide), 1.0, 7.0);
				auto At = [&](int B, double K) {
					const double Pol = TreePi * B / Bands, A = 2.0 * TreePi * std::fmod(K, Sides) / Sides;
					const Vec U{ std::sin(Pol) * std::cos(A), std::sin(Pol) * std::sin(A), std::cos(Pol) }, P = O + U * Reach(U);
					const uint32_t Made = Put(M, P, Way({ U.X, U.Y, 0.3 * std::hypot(U.X, U.Y) + 0.1 }), Times(Dark, 0.86 + 0.24 * U.Z));
					OnRind(M, Of, Round * K / Sides, P.Z / Wide);
					return Made;
				};
				std::vector<uint32_t> Over, Under;
				for (int B = 0; B <= Bands; ++B)
				{
					const bool bEnd = B == 0 || B == Bands;
					const double Off = 0.5 * (B % 2);
					Under.clear();
					for (int K = 0; K <= Sides; ++K) Under.push_back(At(B, bEnd ? K + 0.5 : K + Off));
					for (size_t K = 0; B > 0 && K < static_cast<size_t>(Sides); ++K)
					{
						// (each band's points stand half a side round from the last's)
						if (B == 1) Three(M, Over[K], Under[K], Under[K + 1]);
						else if (B == Bands) Three(M, Over[K], Under[K], Over[K + 1]);
						else if (B % 2)
						{
							Three(M, Over[K], Under[K], Over[K + 1]);
							Three(M, Over[K + 1], Under[K], Under[K + 1]);
						}
						else
						{
							Three(M, Over[K], Under[K], Under[K + 1]);
							Three(M, Over[K], Under[K + 1], Over[K + 1]);
						}
					}
					Over = Under;
				}
				return;
			}
			// (its light as its leaves have it: from the side and a little above, also on its lower half)
			auto Point = [&](const Vec& U) { return Put(M, O + U * Reach(U), Way({ U.X, U.Y, 0.3 * std::hypot(U.X, U.Y) + 0.1 }), Times(Dark, 0.86 + 0.24 * U.Z)); };
			const uint32_t Top = Point({ 0, 0, 1 }), Foot = Point({ 0, 0, -1 });
			std::vector<std::vector<uint32_t>> Ring;
			for (int B = 1; B < Bands; ++B)
			{
				Ring.emplace_back();
				const double Pol = TreePi * B / Bands;
				for (int K = 0; K < Sides; ++K)
				{
					const double A = 2.0 * TreePi * (K + 0.5 * (B % 2)) / Sides;
					Ring.back().push_back(Point({ std::sin(Pol) * std::cos(A), std::sin(Pol) * std::sin(A), std::cos(Pol) }));
				}
			}
			for (int K = 0; K < Sides; ++K)
			{
				const size_t A = static_cast<size_t>(K), C = static_cast<size_t>((K + 1) % Sides);
				Three(M, Top, Ring.front()[A], Ring.front()[C]);
				Three(M, Foot, Ring.back()[C], Ring.back()[A]);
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
		}

		/** A bough as it hangs in a crown: its foot, the way to its tip, across it, its size (as wide as long), and its first
		 * point in the mesh. */
		struct Hung
		{
			Vec Foot, Up, Across;
			double S;
			size_t First;
			/** How far a place is from its leaves (they spread from the foot to their full width a third of the way up; the
			 * picture's margins left out). */
			double Off(const Vec& P) const
			{
				const Vec D = P - Foot;
				const double A = Dot(D, Up), B = Dot(D, Across), F = Dot(D, Cross(Up, Across));
				const double Out = std::max({ 0.0, 0.06 * S - A, A - 0.88 * S }), Wide = std::max(0.0, std::fabs(B) - 0.32 * std::min({ S, std::max(0.0, A) / 0.35, std::max(0.0, S - A) / 0.25 }));
				return std::sqrt(Out * Out + Wide * Wide + F * F);
			}
			Vec Mid() const { return Foot + Up * (0.5 * S); }
		};

		/** How far a place is from the nearest of the boughs but one; no nearer one is looked for once one is within Enough. */
		double OffBoughs(const std::vector<Hung>& Boughs, const Vec& P, double Enough, const Hung* But = nullptr)
		{
			double Near = 1e9;
			for (const Hung& O : Boughs)
			{
				// (none of it is further from its middle than 0.6 of its size)
				const Vec D = O.Mid() - P;
				const double Far = Near + 0.6 * O.S;
				if (&O == But || Dot(D, D) > Far * Far) continue;
				Near = std::min(Near, O.Off(P));
				if (Near <= Enough) break;
			}
			return Near;
		}

		/** How far a place is from the wood from knot N to the one it grows from. */
		double OffWood(const Wood& W, size_t N, const Vec& P)
		{
			const Vec B = W.K[N].P, A = W.K[N].From < 0 ? B : W.K[static_cast<size_t>(W.K[N].From)].P, D = B - A;
			return Size(P - A - D * Within01(Dot(P - A, D) / std::max(1e-9, Dot(D, D))));
		}

		/** No bough hangs in the air, by itself or with a few others: boughs that touch (within Clear) make a clump, and one
		 * that touches no wood (what of it is Least thick or more) and is less than a quarter of the crown is drawn in, whole,
		 * to the nearest of what is held. */
		void Gather(Mesh& M, std::vector<Hung>& Boughs, const Wood& W, double Least, double Clear)
		{
			// (nine places of a bough, and the least way from any of them to another or to the wood)
			const auto Places = [](const Hung& B) {
				std::array<Vec, 9> P;
				size_t K = 0;
				for (const double A : { 0.12, 0.45, 0.8 })
					for (const double C : { -0.26, 0.0, 0.26 }) P[K++] = B.Foot + B.Up * (A * B.S) + B.Across * (C * B.S);
				return P;
			};
			const auto ToBough = [&Places](const Hung& B, const Hung& O, double& Best, Vec& To) {
				if (Size(O.Mid() - B.Mid()) - 0.6 * (O.S + B.S) >= Best) return;
				for (const Vec& P : Places(B))
				{
					const double D = O.Off(P);
					if (D >= Best) continue;
					Best = D;
					To = O.Mid() - P;
				}
			};
			const auto ToWood = [&](const Hung& B, double& Best, Vec& To) {
				for (const Vec& P : Places(B))
					for (size_t N = 0; N < W.K.size(); ++N)
					{
						if (W.K[N].R < Least) continue;
						const double D = OffWood(W, N, P);
						if (D >= Best) continue;
						Best = D;
						To = W.K[N].P - P;
					}
			};
			std::vector<bool> Seen(Boughs.size(), false), Held(Boughs.size(), false);
			std::vector<std::vector<size_t>> Loose;
			for (size_t K = 0; K < Boughs.size(); ++K)
			{
				if (Seen[K]) continue;
				Seen[K] = true;
				std::vector<size_t> Clump{ K };
				bool bHeld = false;
				for (size_t A = 0; A < Clump.size(); ++A)
				{
					const Hung& B = Boughs[Clump[A]];
					double Off = Clear;
					Vec To;
					if (!bHeld) ToWood(B, Off, To);
					bHeld = bHeld || Off < Clear;
					for (size_t O = 0; O < Boughs.size(); ++O)
					{
						if (Seen[O]) continue;
						Off = Clear;
						ToBough(B, Boughs[O], Off, To);
						if (Off >= Clear) ToBough(Boughs[O], B, Off, To);
						if (Off >= Clear) continue;
						Seen[O] = true;
						Clump.push_back(O);
					}
				}
				if (bHeld || 4 * Clump.size() >= Boughs.size())
					for (const size_t A : Clump) Held[A] = true;
				else Loose.push_back(Clump);
			}
			for (const std::vector<size_t>& Clump : Loose)
			{
				for (int Again = 0; Again < 3; ++Again)
				{
					double Best = 1e9;
					Vec To;
					for (const size_t A : Clump)
					{
						for (size_t O = 0; O < Boughs.size(); ++O)
							if (Held[O]) ToBough(Boughs[A], Boughs[O], Best, To);
						ToWood(Boughs[A], Best, To);
					}
					if (Best < Clear || Best > 1e8) break;
					const Vec By = Way(To) * (Best - 0.4 * Clear);
					for (const size_t A : Clump)
					{
						Hung& B = Boughs[A];
						B.Foot = B.Foot + By;
						for (size_t K = B.First; K < B.First + CutCorners; ++K)
						{
							M.Positions[3 * K] += static_cast<float>(By.X);
							M.Positions[3 * K + 1] += static_cast<float>(By.Y);
							M.Positions[3 * K + 2] += static_cast<float>(By.Z);
						}
					}
				}
				for (const size_t A : Clump) Held[A] = true;
			}
		}

		/**
		 * The twigs that bear a crown's boughs, each from where the wood already grown serves it best. In leaf: first one from
		 * every limb's end, then to each bough
		 * that hangs clear of the others with no wood by it, and to two of the rest in every lump (those furthest from the
		 * wood, to be seen through the crown's gaps), ending within its leaves and never in the open air. With the leaves down
		 * (bBare): to the foot of every bough, those first that no other bough touches. At most Most triangles in all. (Before,
		 * two straight sticks were set in each lump whichever way fell to them, as thick as an arm: near the eye they stood out
		 * of the leaves like pins, and boughs hung beside the crown on nothing.) Lumps: where each lump's boughs end among
		 * Boughs. From: the first knot a twig may leave.
		 */
		void Twiggy(Wood& W, const std::vector<Hung>& Boughs, const std::vector<size_t>& Lumps, bool bBare, size_t From, size_t Most, Dice& R)
		{
			std::vector<std::pair<double, size_t>> Bare, More; // (how far from the wood, which)
			for (size_t L = 0, K = 0; L < Lumps.size(); ++L)
			{
				std::vector<std::pair<double, size_t>> Rest;
				for (; K < Lumps[L]; ++K)
				{
					const Hung& B = Boughs[K];
					const double By = bBare ? 0.06 : 0.08 + 0.14 * B.S; // (as near as that, the wood bears it)
					double Off = 1e9, Clear = 1e9;
					for (const double A : { 0.05, 0.3, 0.5 })
						for (size_t N = From; N < W.K.size() && (A < 0.1 || !bBare) && Off >= By; ++N) Off = std::min(Off, OffWood(W, N, B.Foot + B.Up * (A * B.S)));
					if (Off < By) continue;
					for (const double A : { 0.15, 0.45, 0.75 })
						for (const double C : { -0.22, 0.22 })
							if (Clear > 0.1) Clear = std::min(Clear, OffBoughs(Boughs, bBare ? B.Foot : B.Foot + B.Up * (A * B.S) + B.Across * (C * B.S), 0.1, &B));
					(Clear > 0.1 ? Bare : Rest).push_back({ Off, K });
				}
				std::sort(Rest.begin(), Rest.end(), [](const auto& A, const auto& B) { return A.first != B.first ? A.first > B.first : A.second < B.second; });
				if (!bBare) Rest.resize(std::min<size_t>(Rest.size(), 2));
				More.insert(More.end(), Rest.begin(), Rest.end());
			}
			// (a twig's way: off along the wood it leaves, and round into the way its bough hangs)
			const auto Along = [&W](size_t N, const Vec& To, const Vec& Up, double T) {
				const Vec& P = W.K[N].P;
				const Vec D = To - P, Ahead = Way(D, Up);
				const double Long = Size(D), U = 1.0 - T;
				const Vec Off = P + Way(W.WayAt(static_cast<int>(N)) * 0.5 + Ahead) * (0.35 * Long), Into = To - Up * (0.3 * Long * std::max(0.1, Dot(Ahead, Up)));
				return P * (U * U * U) + Off * (3.0 * U * U * T) + Into * (3.0 * U * T * T) + To * (T * T * T);
			};
			// (the nearest first, so that the further ones may go on from them; what hangs clear before the rest)
			std::sort(Bare.begin(), Bare.end());
			std::sort(More.begin(), More.end());
			Bare.insert(Bare.end(), More.begin(), More.end());
			// (what it costs a twig to reach a bough from a knot, and where on it; Best where that is no less, or it is Furthest
			// off, or more than Air from any leaf on the way)
			const auto Reach = [&](size_t N, const Hung& B, double Best, double Furthest, double Air, Vec& To) {
				for (const double A : { 0.05, 0.2, 0.42 })
				{
					if (bBare && A > 0.1) break;
					const Vec P = B.Foot + B.Up * (A * B.S), D = P - W.K[N].P;
					const double Far = Size(D);
					if (Far > Furthest) continue;
					const Vec Ahead = Way(D, B.Up);
					const double Cost = Far * (1.0 + 0.45 * (1.0 - Dot(Ahead, W.WayAt(static_cast<int>(N)))) + 0.4 * (1.0 - Dot(Ahead, B.Up))) + 0.3 * A * B.S;
					if (Cost >= Best) continue;
					// (in leaf it runs through leaves, not round the crown through the open air)
					double Open = 0.0;
					for (const double T : { 0.35, 0.67, 1.0 })
					{
						if (bBare || Open > Air) break;
						Open = std::max(Open, OffBoughs(Boughs, Along(N, P, B.Up, T), 0.0));
					}
					if (Open > Air || Cost + 1.5 * Open >= Best) continue;
					Best = Cost + 1.5 * Open;
					To = P;
				}
				return Best;
			};
			size_t Spent = 0;
			std::vector<bool> Ends(W.K.size(), false); // (a twig's end: a twig that goes on from it costs it its point)
			const auto Bear = [&](size_t At, const Hung& B, const Vec& To) {
				const Knot Limb = W.K[At];
				const Vec D = To - Limb.P;
				const double Long = Size(D), Thick = std::min(0.8 * Limb.R, 0.01 + 0.01 * Long);
				const size_t First = W.K.size();
				const int Steps = Long < 0.45 ? 1 : Long < 1.1 || bBare ? 2 : 3;
				const bool bRuns = !bBare && Dot(Way(D, B.Up), B.Up) > 0.3; // (on along the bough's own rib)
				const size_t Costs = 6 * static_cast<size_t>(Steps + (bRuns ? 1 : 0)) - (Ends[At] ? 0 : 3);
				if (Spent + Costs > Most) return false;
				Spent += Costs;
				Ends[At] = false;
				int Last = static_cast<int>(At);
				for (int S = 1; S <= Steps; ++S)
				{
					Vec Q = Along(At, To, B.Up, static_cast<double>(S) / Steps);
					if (S < Steps) Q = Q + Anyhow(R) * ((bBare ? 0.04 : 0.07) * Long);
					Last = W.Add(Q, Last);
				}
				if (bRuns) W.Add(To + B.Up * (0.2 * B.S), Last);
				for (size_t N = First; N < W.K.size(); ++N) W.K[N].R = Thick * (1.0 - 0.5 * static_cast<double>(N - First) / static_cast<double>(W.K.size() - First));
				Ends.resize(W.K.size(), false);
				Ends.back() = true;
				return true;
			};
			std::vector<bool> Borne(Boughs.size(), false);
			// (in leaf, a limb's end goes on into a bough first: through a gap in the leaves it stood there as a bare hook)
			if (!bBare)
			{
				const size_t Limbs = W.K.size();
				std::vector<bool> Goes(Limbs, false);
				for (const Knot& N : W.K)
					if (N.From >= 0) Goes[static_cast<size_t>(N.From)] = true;
				for (size_t N = From; N < Limbs; ++N)
				{
					if (Goes[N]) continue;
					double Best = 1e9;
					size_t To = 0;
					Vec At;
					for (size_t K = 0; K < Boughs.size(); ++K)
					{
						const double Cost = Borne[K] ? Best : Reach(N, Boughs[K], Best, 2.4, 0.8, At);
						if (Cost >= Best) continue;
						Best = Cost;
						To = K;
					}
					if (Best < 1e9) Borne[To] = Bear(N, Boughs[To], At);
				}
			}
			for (const auto& [Off, K] : Bare)
			{
				if (Borne[K]) continue;
				double Best = 1e9;
				size_t At = 0;
				Vec To;
				for (size_t N = From; N < W.K.size(); ++N)
				{
					const double Cost = Reach(N, Boughs[K], Best, bBare ? 2.6 : 1.7, 0.4, To);
					if (Cost >= Best) continue;
					Best = Cost;
					At = N;
				}
				if (Best < 1e9) Bear(At, Boughs[K], To);
			}
		}

		/**
		 * The leaves over a lump: Count cards Metres across (0.85 to 1.2 of it). Six in ten lie over its skin, their faces
		 * out, their tips up and away; the rest stand out from it as branch ends do, their faces to the sky. In: how deep
		 * they are rooted (a share of the lump's radius, from In to In2). Turned from the crown's inside, where they would
		 * only be lost, and kept under Top.
		 */
		void Dress(Mesh& M, const Crown& Cr, const Lump& L, int Count, double Metres, double In, double In2, double Skin, double Dark, int CellA, int CellB, double Top, double Hang, Dice& R, std::vector<Hung>* Log = nullptr)
		{
			for (int K = 0; K < Count; ++K)
			{
				// (spread over the lump by a spiral about its own way out: from its outside three quarters of the way round)
				const double Zf = 1.0 - 1.62 * (K + R.Next()) / Count;
				const double An = K * 2.39996 + R.Range(-0.6, 0.6), Ring = std::sqrt(std::max(0.0, 1.0 - Zf * Zf));
				const Vec Ax = Way(L.Out + Vec{ 0, 0, 0.35 }), Sx = Square({ 0.31, 0.95, 0.05 }, Ax), Sy = Cross(Ax, Sx);
				const Vec U = Way(Ax * Zf + Sx * (Ring * std::cos(An)) + Sy * (Ring * std::sin(An)));
				const double S = Metres * R.Range(0.85, 1.2);
				Vec Up, Face, Foot;
				const Vec Round = Vec{ U.X, U.Y, U.Z * L.Flat } * L.R;
				if (R.Next() < Skin)
				{
					// over its skin: hung on it from below, tip up (or down, where it hangs), a little off its face
					Face = Way(U + Anyhow(R) * 0.45);
					Up = Square(Vec{ 0, 0, Hang > 0.0 && Cr.Upright > 0.0 ? -1.0 : 1.0 - 1.6 * Hang } + U * 0.25 + Anyhow(R) * (0.75 * (1.0 - Cr.Upright)), Face);
					const Vec Mid = L.C + Round * R.Range(0.72, 1.02);
					Foot = Mid - Up * (0.5 * S);
				}
				else
				{
					// a branch end: out from within, level or climbing, its face to the sky
					Up = Way(U + Vec{ 0, 0, 0.25 - 0.8 * Hang + 2.0 * Cr.Upright * (Hang > 0.0 ? -1.0 : 1.0) } + Anyhow(R) * 0.45);
					Face = Square(Vec{ 0, 0, 1.0 } + Anyhow(R) * 0.8, Up);
					Foot = L.C + Round * R.Range(In, In2);
				}
				if (L.Flat < 0.6 && std::fabs(Up.Z) * S > 1.5 * L.R * L.Flat)
				{
					// (a pine's flat pad: a bough longer than the pad is deep leans over to lie along it)
					const Vec Mid = Foot + Up * (0.5 * S), Along = Way(Vec{ U.X, U.Y, 0.0 } + Vec{ Up.X, Up.Y, 0.0 } * 0.6);
					const double Rise = 1.5 * L.R * L.Flat / S;
					Up = Along * std::sqrt(std::max(0.0, 1.0 - Rise * Rise)) + Vec{ 0, 0, Rise };
					Face = Square(Vec{ 0, 0, 0.6 } + Face, Up);
					Foot = Mid - Up * (0.5 * S);
				}
				const double Tip = std::max(Foot.Z, Foot.Z + Up.Z * S * 0.93);
				if (Tip > Top) Foot.Z -= Tip - Top;
				const Lone Own = Cr.Alone(Foot, Up, S);
				const bool bLaden = Cr.Laden(Foot, Face), bFirst = R.Next() < 0.72;
				if (Log) Log->push_back({ Foot, Way(Up), Cross(Way(Up), Square(Face, Way(Up))), S, M.Points() });
				Card(M, Foot, Up, Face, S, S, bLaden ? InSnow(CellA) : bFirst ? CellA : CellB, R.Next() < 0.5, [&](const Vec& P) { return Own.Light(Cr.Soft(P, L)); }, 0.8, [&](const Vec& P) { return Own.Leaves(Cr.At(P, L, Dark, bLaden), P); });
			}
		}
	}

	namespace
	{
		/**
		 * A birch, for the film's trees: one slight stem to its top, limbs leaving it all the way up, each climbing and then
		 * bowing over, and its leaves hung from them tips down, in thin curtains with the sky between. Grown out of rounded
		 * lumps, as an oak is, it was a few loose balls of leaves round a pole, and the whole boughs set in behind them showed
		 * through so open a crown as dark clods. The same limbs bear every level's leaves, so it keeps its shape as it nears.
		 */
		void Weep(BaseMesh& Out, const Broadleaf& T, uint64_t Seed, Season When)
		{
			Dice R(Seed);
			const bool bBare = When != Season::Leaf, bSnow = When == Season::Snow;
			const double Lowest = 0.7 * T.Bole, Zb = T.CZ - T.CV, LeanA = R.Range(0.0, 2.0 * TreePi), BendA = R.Range(0.0, 2.0 * TreePi);
			auto Stem = [&](double Z) {
				const double F = std::max(0.0, Z / T.High), Off = 1.8 * T.Lean * F, Bend = 1.1 * T.Trunk * F;
				return Vec{ Off * std::cos(LeanA) + Bend * std::sin(7.0 * F + BendA), Off * std::sin(LeanA) + Bend * std::cos(6.0 * F - BendA), Z };
			};
			auto Thick = [&T](double Z) { return T.Trunk * std::pow(std::max(0.02, 1.0 - 0.96 * std::max(0.0, Z) / T.High), 0.9); };
			// (its outline: widest a quarter of the way up, drawn in to a slender top)
			auto Wide = [&T](double F) { return T.CR * 0.84 * std::pow(std::max(0.0, 1.0 - 0.94 * F), 0.7) * (0.6 + 0.4 * std::min(1.0, F / 0.24)); };

			struct Limb
			{
				Vec Foot, Side;
				double F = 0.0, Long = 0.0, Rise = 0.0, Thick = 0.0;
				Lump Own;
				/** Along it, 0 its foot, 1 where it lies level, on to 1.35, its end hanging. */
				Vec At(double A) const { return Foot + Side * (Long * (1.1 * A - 0.13 * A * A)) + Vec{ 0, 0, Rise * (1.72 * A - 0.86 * A * A) }; }
			};
			constexpr int Limbs = 30;
			std::vector<Limb> L;
			for (int K = 0; K < Limbs; ++K)
			{
				Limb One;
				const double Up = std::pow((K + R.Range(0.2, 0.8)) / Limbs, 0.94), Z = Lowest + (T.High - 1.0 - Lowest) * Up, A = K * 2.39996 + R.Range(-0.4, 0.4);
				One.Foot = Stem(Z);
				One.Side = { std::cos(A), std::sin(A), 0.0 };
				One.F = Up;
				One.Long = Wide(Up) * R.Range(0.66, 1.12);
				One.Rise = std::min(One.Long * (0.8 + 0.8 * Up) * R.Range(0.75, 1.3), T.High - 0.12 - Z);
				One.Thick = std::min(0.62 * Thick(Z), 0.012 + 0.017 * One.Long);
				One.Own.C = One.At(0.75) - Vec{ 0, 0, 0.35 };
				One.Own.Out = One.Side;
				One.Own.R = 0.55 * One.Long;
				One.Own.Tone = R.Range(0.86, 1.1);
				One.Own.Warm = R.Range(-0.06, 0.06);
				L.push_back(One);
			}

			// What shades it: its curtains taken together, a slender column of them round the stem.
			Crown Cr;
			Cr.Hub = Stem(Zb + 0.4 * (T.High - Zb));
			Cr.CR = T.CR;
			Cr.CV = 0.5 * (T.High - Zb);
			Cr.Zb = Zb;
			Cr.Zt = T.High;
			Cr.Light = T.Light;
			Cr.Leaf = bSnow ? WetTwigPaint : bBare ? TwigPaint : T.Leaf;
			Cr.bBare = bBare;
			Cr.bSnow = bSnow;
			Cr.bFilm = true;
			for (int K = 0; K < 6; ++K)
			{
				Lump In;
				const double F = (K + 0.5) / 6.0;
				In.C = Stem(Zb + (T.High - Zb) * F);
				In.R = 0.62 * Wide(F);
				Cr.L.push_back(In);
			}

			const int Open = bBare ? BirchTwigs : T.Near, Closed = bBare ? BirchTwigs : Drawn(Out, T.Far);
			// One spray of it, hung from Foot: a curtain longer than it is wide, turned any way about its own length.
			auto Hang = [&](Mesh& M, const Limb& Of, const Vec& Foot, const Vec& Down, double S, double Dark, Dice& Rl, bool bCut) {
				const int Leaf = bCut || Of.F > 0.7 || Rl.Next() < 0.4 ? Open : Closed;
				const Vec Up = Way(Down), Face = Square(Of.Side * (bCut ? 0.5 : 2.0) + Anyhow(Rl), Up);
				const Lone Own(Foot, Up, S, bBare ? 0.5 : 0.75, bBare ? 0.12 : 0.3, bBare ? 1.0 : 0.94, bBare ? 1.0 : 1.02);
				const bool bLaden = Cr.Laden(Foot, { 0, 0, 0.6 }) && Rl.Next() < 0.5;
				Card(M, Foot, Up, Face, S * 0.86, S * 1.16, bLaden ? InSnow(Leaf) : Leaf, Rl.Next() < 0.5, [&](const Vec& P) { return Own.Light(Cr.Soft(P, Of.Own)); }, 0.8, [&](const Vec& P) { return Own.Leaves(Cr.At(P, Of.Own, Dark, bLaden), P); }, bCut);
			};
			// Which way a spray hangs at a place along its limb: down, a little out, the topmost ones climbing.
			auto Falls = [&](const Limb& Of, double A, double Loose, Dice& Rl) {
				const double Climbs = 1.5 * Within01((Of.F - 0.72) / 0.28) * Within01(1.6 - A);
				return Vec{ 0, 0, -1.0 + Climbs } + Of.Side * (0.1 + 0.4 * A * (0.3 + 0.7 * Of.F)) + Anyhow(Rl) * Loose;
			};

			// Near: the stem, its limbs, two side shoots on each long one, and the sprays hung along them all.
			{
				Dice RN(Seed ^ 0x1EA7);
				std::vector<Vec> P;
				std::vector<double> Rr;
				for (const double Z : { -0.6, 0.0, 0.3, 0.8 })
				{
					P.push_back(Stem(Z));
					Rr.push_back(Thick(Z));
				}
				constexpr int Rings = 9;
				for (int K = 1; K <= Rings; ++K)
				{
					P.push_back(Stem(0.8 + (T.High - 1.1) * K / Rings));
					Rr.push_back(K == Rings ? 0.008 : Thick(P.back().Z));
				}
				const Rind Wears = Worn(Out, Out.Near, T.Skin);
				Tube(Out.Near, P, Rr, T.Bark, T.High, 0.2, 9, Seed, true, 1.0, Wears);
				Roots(Out.Near, T.Trunk, T.Bark, T.Skin, Seed, bSnow);
				uint64_t Which = Seed + 100;
				for (const Limb& One : L)
				{
					Tube(Out.Near, { One.Foot, One.At(0.36), One.At(0.68), One.At(0.98), One.At(1.32) }, { One.Thick, One.Thick * 0.8, One.Thick * 0.58, One.Thick * 0.38, 0.006 }, T.Bark, T.High, 0.0, 4, ++Which, false, 0.9, Wears);
					const int Count = 4 + static_cast<int>(std::lround(6.0 * One.Long / T.CR));
					for (int K = 0; K < Count; ++K)
					{
						const double A = 0.2 + 1.14 * (K + RN.Next()) / Count;
						Hang(Out.Cards, One, One.At(A), Falls(One, A, 0.42, RN), T.SprayM * RN.Range(0.8, 1.15) * (0.72 + 0.34 * One.Long / T.CR), 1.0, RN, true);
					}
					if (One.Long < 0.3 * T.CR) continue;
					// (its longest curtains hang from its end, one spray from another)
					for (int K = 0; K < (One.Long > 0.5 * T.CR ? 3 : 2); ++K)
					{
						const Vec Foot = One.At(RN.Range(0.8, 1.3)) + Vec{ RN.Range(-0.2, 0.2), RN.Range(-0.2, 0.2), -0.62 * T.SprayM };
						Hang(Out.Cards, One, Foot, Falls(One, 0.5, 0.25, RN), T.SprayM * RN.Range(0.7, 1.0), 0.97, RN, true);
					}
					for (int S = -1; S <= 1; S += 2)
					{
						const double A = RN.Range(0.34, 0.62), Off = One.Long * RN.Range(0.38, 0.6);
						const Vec From = One.At(A), Over = Way(One.Side + Vec{ -One.Side.Y, One.Side.X, 0.0 } * (S * RN.Range(0.8, 1.5)));
						const Vec Mid = From + Over * (0.55 * Off) + Vec{ 0, 0, 0.24 * Off }, End = From + Over * Off + Vec{ 0, 0, 0.12 * Off };
						Tube(Out.Near, { From, Mid, End }, { One.Thick * 0.5, One.Thick * 0.34, 0.006 }, T.Bark, T.High, 0.0, 3, ++Which, false, 0.9, Wears);
						for (const Vec& Foot : { Mid, From * 0.1 + Mid * 0.25 + End * 0.65, End })
							Hang(Out.Cards, One, Foot, Falls(One, 0.8, 0.42, RN), T.SprayM * RN.Range(0.75, 1.1) * (0.72 + 0.34 * One.Long / T.CR), 1.0, RN, true);
					}
				}
			}

			// Far: the stem, its longer limbs, and the same curtains by twos and threes.
			{
				Dice RF(Seed ^ 0xFA4);
				Tube(Out.Far, { Stem(-0.4), Stem(0.3 * T.High), Stem(0.65 * T.High), Stem(T.High - 0.5) }, { 1.1 * T.Trunk, Thick(0.3 * T.High), Thick(0.65 * T.High), 0.02 }, T.Bark, T.High, 0.0, 4, Seed, false, 0.95);
				for (size_t K = 0; K < L.size(); ++K)
				{
					const Limb& One = L[K];
					if (One.Long > (bBare ? 0.42 : 0.5) * T.CR && (bBare || K % 2 == 0)) Tube(Out.Far, { One.Foot, One.At(0.55), One.At(1.1) }, { One.Thick, One.Thick * 0.7, One.Thick * 0.2 }, T.Bark, T.High, 0.0, 3, Seed + K, false, 0.9);
					for (int Q = 0; Q < (One.Long > 0.5 * T.CR ? 5 : 4); ++Q)
					{
						const double A = 0.2 + (One.Long > 0.5 * T.CR ? 0.23 : 0.29) * (Q + RF.Range(0.1, 0.9));
						const Vec Aside = Vec{ -One.Side.Y, One.Side.X, 0.0 } * (One.Long * RF.Range(-0.4, 0.4));
						Hang(Out.FarCards, One, One.At(A) + Aside, Falls(One, A, 0.3, RF), T.SprayM * RF.Range(1.3, 1.7) * (0.66 + 0.44 * One.Long / T.CR), 1.0, RF, true);
					}
				}
			}

			// The crown, furthest off: the stem as three sides and a score of big curtains.
			{
				Dice RC(Seed ^ 0xC404);
				Tube(Out.Crown, { Stem(-0.3), Stem(0.5 * T.High), Stem(0.9 * T.High) }, { T.Trunk * 1.05, Thick(0.5 * T.High), T.Trunk * 0.12 }, T.Bark, T.High, 0.0, 3, Seed, false, 0.9);
				constexpr int Rings = 6, Round = 5;
				for (int K = 0; K < Rings * Round; ++K)
				{
					// (hung round the stem, each ring's own half a step round from the last's, their faces out: turned any way, as
					// the near ones are, half of so few would stand edge on)
					const double F = std::min(0.97, (K / Round + RC.Range(0.75, 1.25)) / Rings), A = 2.0 * TreePi * (K % Round + 0.5 * (K / Round % 2) + RC.Range(-0.2, 0.2)) / Round, Reach = Wide(F);
					Limb One;
					One.F = F;
					One.Side = { std::cos(A), std::sin(A), 0.0 };
					One.Own.C = Stem(Lowest + (T.High - Lowest) * F) + One.Side * (0.72 * Reach);
					One.Own.Out = One.Side;
					One.Own.Tone = RC.Range(0.88, 1.08);
					One.Own.Warm = RC.Range(-0.05, 0.05);
					const double S = 0.95 * Reach + 1.6;
					Vec Foot = One.Own.C + Vec{ 0, 0, 0.45 * S };
					Foot.Z = std::min(Foot.Z, T.High - 0.05);
					Hang(Out.CrownCards, One, Foot, Vec{ 0, 0, -1.0 } + One.Side * 0.12 + Anyhow(RC) * 0.2, S, 0.97, RC, false);
				}
			}
			if (bSnow)
				for (Mesh* M : { &Out.Near, &Out.Far, &Out.Crown }) Whiten(*M, 0.35, 0.8);
			Out.bBoughs = true;
			Sized(Out);
		}
	}

	void Grow(BaseMesh& Out, const Broadleaf& T, uint64_t Seed, Season When, double Dead)
	{
		if (Out.bRinds && T.Skin == Rind::Birch) return Weep(Out, T, Seed, When);
		Dice R(Seed);
		const bool bBare = When != Season::Leaf, bSnow = When == Season::Snow;
		// (its cards in winter: twigs where its branch ends were, bare boughs for its boughs)
		// (in snow the same, and some of them in their snow picture: Crown::Laden)
		const int Near = bBare ? (T.Near == Birch ? BirchTwigs : Twigs) : T.Near, NearTwo = bBare ? Near : T.NearTwo;
		const int Far = bBare ? TwigBough : Drawn(Out, T.Far), FarTwo = bBare ? Far : Drawn(Out, T.FarTwo);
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
		Cr.Leaf = bSnow ? WetTwigPaint : bBare ? TwigPaint : T.Leaf;
		Cr.bBare = bBare;
		Cr.bSnow = bSnow;
		Cr.bFilm = Out.bRinds;
		Cr.Upright = T.Upright;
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
			L.Flat = T.Flat;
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
			else if (K < Stem)
			{
				// (a long bole bends in long curves, a short one knot by knot)
				const Vec Knot{ R.Range(-1.0, 1.0), R.Range(-1.0, 1.0), 0.0 }, Curve{ std::sin(5.2 * F + LeanA), std::cos(4.4 * F - LeanA), 0.0 };
				const double Long = Within01((T.Bole - 3.9) / 1.2);
				P = P + (Knot * (1.0 - 0.8 * Long) + Curve * Long) * (T.Gnarl * (0.2 * T.Trunk + 0.022 * T.Bole));
			}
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
			const size_t Was = W.K.size();
			TipOf[I] = W.Reach(From, To, Len > 4.5 ? 4 : Len > 2.2 ? 3 : 2, 0.1 * (1.0 - T.Rise), 0.05 + 0.13 * T.Gnarl, R);
			// (a lump that wood runs through already needs no limb of its own: so short, it was a crooked hook on the trunk)
			if (Out.bRinds && Len < 1.1 * L.R)
			{
				W.K.resize(Was);
				TipOf[I] = From;
			}
		}
		// (and in each lump a few branches out toward its skin, the wood seen through its gaps. The film's trees only
		// take the limbs' thickness from them, and get twigs to their boughs once those are hung: Twiggy)
		Dice RB(Seed ^ 0xB4A2C);
		const size_t Limbs = W.K.size();
		for (size_t I = 0; I < Cr.L.size(); ++I)
		{
			const Lump& L = Cr.L[I];
			for (int K = 0; K < 2; ++K)
			{
				const Vec U = Way(Anyhow(RB) + L.Out * 0.8 + Vec{ 0, 0, 0.25 });
				W.Reach(TipOf[I], L.C + Vec{ U.X, U.Y, U.Z * L.Flat * L.Flat } * (L.R * RB.Range(0.6, 0.85)), 1, 0.0, 0.0, RB);
			}
		}
		W.Thicken(T.Trunk, 0.03, T.bPollard ? 1.9 : 2.35);
		if (Out.bRinds) W.K.erase(W.K.begin() + static_cast<std::ptrdiff_t>(Limbs), W.K.end());
		const Paint Bark = T.Bark;
		if (!Out.bRinds) Timber(Out.Near, W, Bark, T.High, T.Gnarl, 0.0, 10, 1, Seed, 1.0);
		if (T.Trunk > 0.6)
		{
			// A forest giant's buttresses: thin walls of root standing out from its foot, high at the bole and running down
			// into the ground.
			const int Fins = 6;
			for (int K = 0; K < Fins; ++K)
			{
				const double A = 2.0 * TreePi * (K + RB.Range(-0.2, 0.2)) / Fins, Up = T.Bole * RB.Range(0.16, 0.28), Far_ = T.Trunk * RB.Range(4.0, 6.2);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 }, Over{ -std::sin(A), std::cos(A), 0.0 };
				std::vector<Vec> Edge;
				for (int B = 0; B <= 4; ++B)
				{
					const double F = B / 4.0;
					Edge.push_back(Side * (T.Trunk * 0.7 + (Far_ - T.Trunk * 0.7) * F) + Over * (0.25 * T.Trunk * std::sin(2.2 * F + K)) + Vec{ 0, 0, Up * std::pow(1.0 - F, 2.1) - 0.15 * F });
				}
				for (Mesh* M : { &Out.Near, &Out.Far })
				{
					const size_t Step = M == &Out.Near ? 1 : 2;
					for (size_t B = 0; B + Step < Edge.size(); B += Step)
					{
						const Vec P0 = Edge[B], P1 = Edge[B + Step], G0{ P0.X, P0.Y, -0.3 }, G1{ P1.X, P1.Y, -0.3 };
						for (int S = -1; S <= 1; S += 2)
						{
							const Vec N = Over * static_cast<double>(S), Th = N * 0.07;
							const Paint C = Times(Bark, 0.86 + 0.1 * S), D = Times(Blend(Bark, { 70, 80, 48 }, 0.35), 0.72);
							const uint32_t A0 = Put(*M, G0 + Th, N, D), A1 = Put(*M, G1 + Th, N, D), A2 = Put(*M, P1 + Th * 0.6, Way(N + Vec{ 0, 0, 0.5 }), C), A3 = Put(*M, P0 + Th * 0.6, Way(N + Vec{ 0, 0, 0.5 }), C);
							if (Worn(Out, *M, T.Skin) != Rind::None)
							{
								// (its bark laid flat on the wall's two sides, as wide as on the bole)
								const double Wide_ = RindMetres(T.Skin), From = Size(Vec{ P0.X, P0.Y, 0.0 }) / Wide_, To = Size(Vec{ P1.X, P1.Y, 0.0 }) / Wide_;
								M->Uvs.resize(2 * M->Points(), 0.0f);
								const double On[4][2] = { { From, G0.Z / Wide_ }, { To, G1.Z / Wide_ }, { To, P1.Z / Wide_ }, { From, P0.Z / Wide_ } };
								for (size_t Q = 0; Q < 4; ++Q)
								{
									M->Uvs[2 * (A0 + Q)] = RindStep * static_cast<float>(T.Skin) + static_cast<float>(On[Q][0]);
									M->Uvs[2 * (A0 + Q) + 1] = static_cast<float>(On[Q][1]);
								}
							}
							if (S > 0)
							{
								Three(*M, A0, A2, A1);
								Three(*M, A0, A3, A2);
							}
							else
							{
								Three(*M, A0, A1, A2);
								Three(*M, A0, A2, A3);
							}
						}
					}
				}
			}
		}
		if (Bark.R > 190.0 && !Out.bRinds)
		{
			// A birch's marks: short dark scars across its white bark, more of them and wider toward its foot. (Its bark's
			// picture has its own.)
			for (int K = 0; K < 26; ++K)
			{
				const double F = std::pow(RB.Next(), 1.5), Z = 0.25 + (T.Bole * 1.25) * F, A = RB.Range(0.0, 2.0 * TreePi), Wide_ = 0.55 * T.Trunk * RB.Range(0.7, 1.6) * (1.2 - 0.6 * F), High_ = RB.Range(0.02, 0.05) + 0.09 * std::exp(-Z * 1.6);
				const double Up = Within01(Z / T.Bole);
				const Vec C{ Fork.X * std::pow(Up, 1.4), Fork.Y * std::pow(Up, 1.4), Z }, N{ std::cos(A), std::sin(A), 0.0 }, Over{ -N.Y, N.X, 0.0 };
				const double Rr = T.Trunk * (1.07 - 0.16 * Up);
				uint32_t At_[4];
				for (int Q = 0; Q < 4; ++Q)
				{
					const double Sx = (Q == 1 || Q == 2) ? 1.0 : -1.0, Sz = Q >= 2 ? 1.0 : -1.0;
					const Vec Way_ = Way(N * Rr + Over * (Sx * Wide_));
					At_[Q] = Put(Out.Near, C + Way_ * (Rr + 0.006) + Vec{ 0, 0, Sz * High_ }, Way_, { 62, 58, 54 });
				}
				Three(Out.Near, At_[0], At_[1], At_[2]);
				Three(Out.Near, At_[0], At_[2], At_[3]);
			}
		}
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
			Tube(Out.Near, P, Rr, Times(Bark, 0.92), T.High, 1.6, 10, Seed + 7, false, 1.0, Worn(Out, Out.Near, T.Skin));
			Tube(Out.Far, P, Rr, Times(Bark, 0.92), T.High, 1.6, 5, Seed + 7, false, 1.0);
		}

		// Near: whole boughs set in behind, in the shade, and the branch ends over them.
		Dice RN(Seed ^ 0x1EA7);
		const double Hang = std::max(0.0, -T.Rise);
		std::vector<Hung> Boughs, FarBoughs;
		std::vector<Hung>* const Log = Out.bRinds ? &Boughs : nullptr;
		std::vector<Hung>* const FarLog = Out.bRinds ? &FarBoughs : nullptr;
		std::vector<size_t> Lumps; // (where each lump's boughs end)
		for (const Lump& L : Cr.L)
		{
			Lumps.push_back(0);
			Lump Inner = L;
			Inner.R = L.R * 0.72;
			const int Count = std::max(4, static_cast<int>(std::lround(T.Sprays * std::pow(L.R / T.LumpR, 1.6))));
			if (bBare)
			{
				// (bare: a branch end stands out from within the lump, nothing lies over its skin)
				Dress(Out.Cards, Cr, Inner, 1, L.R * 1.7, 0.0, 0.1, 0.0, 0.95, Far, FarTwo, T.High - 0.25, Hang, RN, Log);
				const int Few = std::max(4, Count / 2);
				Dress(Out.Cards, Cr, L, Few, std::max(T.SprayM * 1.1, 0.62 * L.R), 0.05, 0.55, 0.12, 1.0, Near, NearTwo, T.High, Hang, RN, Log);
				Lumps.back() = Boughs.size();
				if (Dead <= 0.0) continue;
				Crown Old = Cr;
				Old.Leaf = { 126, 96, 74 };
				for (int K = 0; K < Few; ++K)
					if (RN.Next() < Dead) Dress(Out.Cards, Old, L, 1, T.SprayM * 0.7, 0.3, 0.7, 0.3, 0.95, T.Near, T.NearTwo, T.High, Hang, RN);
				continue;
			}
			Dress(Out.Cards, Cr, Inner, T.Boughs, L.R * 1.55, 0.0, 0.2, 0.8, Out.bRinds ? 0.86 : 0.8, Far, FarTwo, T.High - 0.25, Hang, RN, Log);
			Dress(Out.Cards, Cr, L, Count, T.SprayM, 0.35, 0.8, T.Flat < 0.6 ? 0.35 : 0.6, 1.0, Near, NearTwo, T.High, Hang, RN, Log);
			Lumps.back() = Boughs.size();
		}
		if (Out.bRinds)
		{
			// (a limb grows thinner from its last fork to its end, at the heart of its lump, where its twigs leave it)
			Wood Whole = Eased(W);
			std::vector<int> Forks(Whole.K.size(), 0);
			for (const Knot& N : Whole.K)
				if (N.From >= 0) ++Forks[static_cast<size_t>(N.From)];
			for (size_t N = 0; N < Whole.K.size(); ++N)
			{
				if (Forks[N] > 0) continue;
				std::vector<size_t> Run = { N };
				while (Whole.K[Run.back()].From >= 0 && Forks[static_cast<size_t>(Whole.K[Run.back()].From)] == 1) Run.push_back(static_cast<size_t>(Whole.K[Run.back()].From));
				for (size_t K = 0; K < Run.size(); ++K) Whole.K[Run[K]].R *= 0.4 + 0.6 * static_cast<double>(K) / static_cast<double>(Run.size());
			}
			Gather(Out.Cards, Boughs, Whole, 0.0, 0.1);
			const Rind Wears = Worn(Out, Out.Near, T.Skin);
			Timber(Out.Near, Whole, Bark, T.High, T.Gnarl, 0.0, 10, 1, Seed, 1.0, Wears);
			if (T.Trunk <= 0.6) Roots(Out.Near, T.Trunk, Bark, T.Skin, Seed, bSnow); // (a giant stands on its buttresses)
			// (and as many twigs as the tree has triangles left for: NearMost)
			const size_t Has = Out.Near.Tris() + Out.Cards.Tris() + 60, Limbed = Whole.K.size();
			Dice RT(Seed ^ 0x7316);
			Twiggy(Whole, Boughs, Lumps, bBare, static_cast<size_t>(FirstLimb), NearMost > Has ? NearMost - Has : 0, RT);
			Timber(Out.Near, Whole, Bark, T.High, T.Gnarl, 0.0, 3, 1, Seed ^ 0x51, 1.0, Wears, Limbed);
		}

		// Far: the trunk and its limbs, and half a dozen branch ends to a lump.
		Wood WF;
		WF.K.assign(W.K.begin(), W.K.begin() + static_cast<std::ptrdiff_t>(Limbs));
		Timber(Out.Far, WF, Bark, T.High, T.Gnarl, T.Trunk > 0.6 ? 0.16 : 0.1, 4, 2, Seed, 0.95);
		if (bBare || (T.Trunk < 0.25 && T.CR > 0.4 * T.CV))
		{
			// (bare, the limbs that bear the crown are seen from the trunk to their twigs, and the leader to its top; in leaf,
			// those of a slight, open tree, whose lumps would hang in the air without them: a birch, not a poplar)
			const Vec Over = Cr.Hub - Fork, Top = Cr.Hub + Vec{ 0, 0, (bBare ? 0.7 : 0.4) * T.CV };
			Tube(Out.Far, { Fork, Cr.Hub, Top }, { T.Trunk * 0.62, T.Trunk * 0.36, T.Trunk * 0.08 }, Bark, T.High, 0.0, 3, Seed + 5, false, 0.95);
			for (size_t K = 0; K < Cr.L.size(); ++K)
			{
				const Vec To = Cr.L[K].C;
				const double Out_ = std::hypot(To.X - Cr.Hub.X, To.Y - Cr.Hub.Y), Z = std::max(Fork.Z - 0.3, To.Z - 0.9 * Out_), Up = Over.Z > 0.1 ? Within01((Z - Fork.Z) / Over.Z) : 0.0;
				const Vec From{ Fork.X + Over.X * Up, Fork.Y + Over.Y * Up, Z };
				if (!bBare)
				{
					if (Out_ > 0.7 * Cr.L[K].R) Tube(Out.Far, { From, To }, { T.Trunk * (0.36 - 0.16 * Up), T.Trunk * 0.12 }, Bark, T.High, 0.0, 3, Seed + 31 * static_cast<uint32_t>(K), false, 0.95);
					continue;
				}
				Tube(Out.Far, { From, From + (To - From) * 0.55 + Vec{ 0, 0, -0.06 * Out_ }, To + (To - From) * 0.12 }, { T.Trunk * (0.42 - 0.2 * Up), T.Trunk * 0.22, T.Trunk * 0.06 }, Bark, T.High, 0.0, 3, Seed + 31 * static_cast<uint32_t>(K), false, 0.95);
			}
		}
		Dice RF(Seed ^ 0xFA4);
		for (const Lump& L : Cr.L)
		{
			if (bBare)
			{
				Dress(Out.FarCards, Cr, L, 2, L.R * 1.62, 0.0, 0.1, 0.2, 0.97, Far, FarTwo, T.High, Hang, RF, FarLog);
				continue;
			}
			// (as near: a whole bough within, in the shade, and branch ends over it, each as wide as its lump is deep. Boughs
			// alone, half as many and as wide as a lump, show their own shapes from 100 m, like feathers stuck on a ball)
			Lump Inner = L;
			Inner.R = L.R * 0.72;
			Dress(Out.FarCards, Cr, Inner, 1, L.R * 1.7, 0.0, 0.2, 0.8, Out.bRinds ? 0.87 : 0.82, Far, FarTwo, T.High - 0.25, Hang, RF, FarLog);
			Dress(Out.FarCards, Cr, L, L.R > 0.95 * T.LumpR ? 6 : 5, L.R * 1.12, 0.3, 0.75, T.Flat < 0.6 ? 0.35 : 0.65, 1.0, Near, NearTwo, T.High, Hang, RF, FarLog);
		}
		if (Out.bRinds) Gather(Out.FarCards, FarBoughs, WF, T.Trunk > 0.6 ? 0.16 : 0.1, 0.2);

		// The crown, furthest off: a score of big boughs over the whole crown as one lump after another taken together,
		// and the trunk as three sides.
		{
			std::vector<Vec> P{ { 0, 0, -0.3 }, Fork, Cr.Hub };
			std::vector<double> Rr{ T.Trunk * 1.05, T.Trunk * 0.85, T.Trunk * 0.45 };
			if (bBare)
			{
				// (bare, what stands inside the crown is seen through it: its leader to the top, and a few limbs)
				P.push_back(Cr.Hub + Vec{ 0, 0, 0.55 * T.CV });
				Rr.push_back(T.Trunk * 0.12);
				for (size_t K = 1; K < Cr.L.size(); K += std::max<size_t>(1, Cr.L.size() / 3))
					Tube(Out.Crown, { Fork + (Cr.Hub - Fork) * 0.3, Cr.L[K].C }, { T.Trunk * 0.4, T.Trunk * 0.1 }, Bark, T.High, 0.0, 3, Seed + K, false, 0.9);
			}
			Tube(Out.Crown, P, Rr, Bark, T.High, 0.0, 3, Seed, false, 0.9);
			Dice RC(Seed ^ 0xC404);
			const double Aspect = T.CR / T.CV;
			const int Rings = Aspect < 0.62 ? 4 : 3;
			for (int Q = 0; Q < Rings; ++Q)
			{
				const double V = Rings == 1 ? 0.0 : 0.52 - 1.02 * Q / (Rings - 1);
				const int Round = bBare ? 4 : Q == 0 ? 5 : 6;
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
					const Lone Own = Cr.Alone(Foot, Up, S);
					const bool bLaden = Cr.Laden(Foot, Face), bFirst = RC.Next() < 0.6 && Far != Shoots;
					Card(Out.CrownCards, Foot, Up, Face, S, S, bLaden ? InSnow(Far) : bFirst ? Far : FarTwo, RC.Next() < 0.5, [&](const Vec& X) { return Own.Light(Cr.Soft(X, *In)); }, 0.85, [&](const Vec& X) { return Own.Leaves(Cr.At(X, *In, 0.97, bLaden), X); }, false);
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
				const Lone Own = Cr.Alone(Foot, Up, S);
				Card(Out.CrownCards, Foot, Up, Face, S, S, K == 1 || Far == Shoots ? FarTwo : Far, K == 2, [&](const Vec& X) { return Own.Light(Cr.Soft(X, *In)); }, 0.85, [&](const Vec& X) { return Own.Leaves(Cr.At(X, *In, 0.97), X); }, false);
			}
		}
		if (bSnow)
			for (Mesh* M : { &Out.Near, &Out.Far, &Out.Crown }) Whiten(*M, 0.35, 0.8);
		Out.bBoughs = true;
		Sized(Out);
	}

	void Hedge(BaseMesh& Out, const Shrub& S, uint64_t Seed, Season When)
	{
		const bool bBare = When != Season::Leaf, bSnow = When == Season::Snow;
		const Paint Twig = bSnow ? WetThornPaint : ThornPaint;
		Dice R(Seed);
		const double Foot = -S.Sunk, Half = 0.5 * (S.Top - Foot), Mid = Foot + Half;
		const Vec O{ 0, 0, Mid };
		// How far its skin is from its middle, along a way. (A film's bush stands down to the ground, nearly as broad at its
		// foot as at its middle, and is more uneven: drawn in below as it is above, it stood on its stems with a rounded, bare
		// underside, and over the edge of a bank that hung in the air as a flat dark cut-out)
		const bool bFilm = Out.bRinds;
		auto Skin = [&](const Vec& U) {
			const double Q = std::pow(std::hypot(U.X, U.Y) / S.CR, S.Square) + std::pow(std::fabs(U.Z) / Half, bFilm && U.Z < 0.0 ? 5.0 : S.Square);
			return std::pow(std::max(Q, 1e-9), -1.0 / (bFilm && U.Z < 0.0 ? 5.0 + (S.Square - 5.0) * std::hypot(U.X, U.Y) : S.Square)) * (1.0 + (bFilm ? 0.17 : 0.12) * Rough(U.X * 2.1 + 3.0, U.Y * 2.1, U.Z * 2.1 - 1.0, Seed));
		};
		// And its dark body's: under a film's it goes on down into the ground. (Bare, its heart is smaller and its stems are
		// seen through it)
		const double Heart = S.Heart * (bBare ? 0.62 : 1.0);
		auto Core = [&](const Vec& U) {
			if (!bFilm || U.Z >= 0.0) return Skin(U);
			const double Across = std::max(1e-3, std::hypot(U.X, U.Y));
			return std::min(S.CR * (1.0 + 0.55 * U.Z) / Across, (Mid + 0.9) / (std::max(0.05, Heart) * -U.Z)) * (1.0 + 0.17 * Rough(U.X * 2.1 + 3.0, U.Y * 2.1, U.Z * 2.1 - 1.0, Seed));
		};
		auto Soft = [&](const Vec& P) { return Way(Vec{ (P.X - O.X) / S.CR, (P.Y - O.Y) / S.CR, (P.Z - O.Z) / Half + 0.15 }); };
		auto Shade = [&](const Paint& Leaf, double Tone) {
			return [&S, Leaf, Tone, Foot, O, Half, bBare, bFilm, Twig](const Vec& P) {
				const double Height = Within01((P.Z - Foot) / (S.Top - Foot));
				const double Outer = Within01(Size({ (P.X - O.X) / S.CR, (P.Y - O.Y) / S.CR, (P.Z - O.Z) / Half }));
				const double Grain = Rough(P.X * 1.7, P.Y * 1.7, P.Z * 1.7, 0x5A1C);
				if (bBare && (Leaf.R == Twig.R || Leaf.R == LadenPaint.R)) return Times(Leaf, Tone * (0.72 + 0.28 * Height) * (1.0 + 0.08 * Grain));
				// (its leaves lit one by one, and real shadows over them, darken its foot and its inside once more)
				Paint C = Times(Leaf, Tone * (bFilm ? 0.5 + 0.28 * Height + 0.25 * Outer * Outer : 0.36 + 0.4 * Height + 0.28 * Outer * Outer) * (1.0 + 0.1 * Grain));
				C.R *= 1.0 + 0.05 * Grain;
				return Blend(C, { 122, 138, 64 }, 0.1 * Height * Outer);
			};
		};
		// The body: dark and close under the leaves, a third in from its skin.
		auto Body = [&](Mesh& M, int Sides, int Bands, double Share) {
			std::vector<std::vector<uint32_t>> Ring;
			const Paint Dark = bBare ? Paint{ 58, 50, 44 } : Blend(Times(S.Leaf, 0.6), { 30, 40, 24 }, 0.3);
			if (const Rind Twigs_ = Worn(Out, M, Rind::Tangle); Twigs_ != Rind::None)
			{
				Dusk(M, O, [&](const Vec& U) { return Share * Core(U); }, Sides, Bands, { 78, 72, 58 }, Twigs_);
				return;
			}
			const uint32_t Top = Put(M, O + Vec{ 0, 0, Share * Skin({ 0, 0, 1 }) }, { 0, 0, 1 }, Times(Dark, 1.2));
			for (int B = 1; B < Bands; ++B)
			{
				Ring.emplace_back();
				const double Pol = TreePi * B / Bands;
				for (int K = 0; K < Sides; ++K)
				{
					const double A = 2.0 * TreePi * (K + 0.5 * (B % 2)) / Sides;
					const Vec U{ std::sin(Pol) * std::cos(A), std::sin(Pol) * std::sin(A), std::cos(Pol) };
					Ring.back().push_back(Put(M, O + U * (Share * Core(U)), U, Times(Dark, 0.8 + 0.4 * std::cos(Pol))));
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
			// (a film's whole boughs near the eye lie in it, under the sprays: standing out of it by half their length, one
			// against the sky was a flat slanting board of leaves)
			// (and its sprays make up its height and width: single shoots over its top)
			const bool bNear = bFilm && &M == &Out.Cards, bShoots = bNear && !bFar;
			const double In = bNear && bFar ? 0.24 : 0.0, Over = S.Loose * (bShoots ? 1.1 : 0.4);
			for (int K = 0; K < Count; ++K)
			{
				const double Zf = 0.99 - 1.72 * (K + 0.5) / Count, An = K * 2.39996 + Rl.Range(-0.5, 0.5);
				const double Ring = std::sqrt(std::max(0.0, 1.0 - Zf * Zf));
				const Vec U{ Ring * std::cos(An), Ring * std::sin(An), Zf };
				const double Sz = Metres * Rl.Range(0.8, 1.2);
				// (in winter twigs for its leaves, but on the share that keeps them)
				const bool bKept = !bBare || Rl.Next() < S.Ever, bOther = Rl.Next() < S.Other && bKept;
				Vec At = O + U * (Skin(U) * Rl.Range(1.0 - Deep, 1.0) * (bShoots ? 1.07 : Zf > -0.2 ? 1.0 - 1.1 * In : 1.0));
				Vec Face, Up, From;
				if (bFilm && bKept && Zf < -0.2)
				{
					// (low down its boughs hang out and over, to the grass or down the bank it stands on)
					At.Z = std::max(At.Z, 0.12 * S.Top);
					Face = Way(U + Vec{ 0, 0, 0.3 } + Anyhow(Rl) * 0.45);
					Up = Square(Vec{ 0, 0, -1 } + Vec{ U.X, U.Y, 0.0 } * 0.5 + Anyhow(Rl) * 0.6, Face);
					From = At - Up * (0.4 * Sz);
				}
				else if (Rl.Next() < (bFar ? 0.75 : 0.62))
				{
					Face = Way(U + Anyhow(Rl) * 0.45);
					Up = Square(Vec{ 0, 0, 1 } + U * 0.3 + Anyhow(Rl) * 0.7, Face);
					From = At - Up * ((0.5 + In) * Sz);
				}
				else
				{
					Up = Way(U + Vec{ 0, 0, 0.55 } + Anyhow(Rl) * 0.4);
					Face = Square(Vec{ 0, 0, 0.6 } + U * 0.4 + Anyhow(Rl) * 0.9, Up);
					From = At - Up * ((0.6 + In) * Sz);
				}
				if (Zf > 0.35 && Rl.Next() < (bShoots ? 0.5 : 0.35)) From.Z += Rl.Range(0.0, S.Loose * (bShoots ? 1.6 : 1.0));
				const double Tip = From.Z + std::max(0.0, Up.Z) * Sz * 0.93;
				if (Tip > S.Top + Over) From.Z -= Tip - (S.Top + Over);
				// (in snow some of those along its top bear it, and none of its sides)
				const bool bLaden = bSnow && !bKept && Bears(From, (Zf - 0.1) / 0.4, 0.4);
				const int Of = bKept ? Drawn(Out, bFar ? S.Far : bOther ? S.NearTwo : S.Near) : bLaden ? SnowThorn : ThornTwigs;
				Card(M, From, Up, Face, Sz, Sz, Of, Rl.Next() < 0.5, Soft, 0.65, Shade(bLaden ? LadenPaint : !bKept ? Twig : bOther ? S.Second : S.Leaf, Dim * Rl.Range(0.88, 1.12) * (bBare && bKept ? 0.7 : 1.0)), &M != &Out.CrownCards); // (the winter's green is dark: ivy, holly)
			}
		};
		if (Heart > 0.0) Body(Out.Near, 7, 5, Heart);
		{
			// Its stems: from the ground up into it, a few of them, seen where the leaves are thin and in the winter whole.
			Dice Rs(Seed ^ 0x57E4);
			const int Stems = bBare ? 9 : S.Heart > 0.0 ? 4 : 7;
			for (int K = 0; K < Stems; ++K)
			{
				const double A = 2.0 * TreePi * (K + Rs.Range(-0.3, 0.3)) / Stems, H = 0.35 * S.CR * std::sqrt(Rs.Next());
				const Vec U = Way({ std::cos(A), std::sin(A), Rs.Range(0.9, 2.4) });
				const Vec P0{ H * std::cos(A), H * std::sin(A), Foot * 0.6 }, P2 = O + U * (Skin(U) * Rs.Range(0.7, 0.95));
				const Vec P1 = P0 * 0.45 + P2 * 0.55 + Vec{ 0, 0, 0.12 * Half } + Anyhow(Rs) * (0.08 * S.CR);
				const double Rr = 0.02 + 0.014 * S.Top * Rs.Range(0.6, 1.1);
				Tube(Out.Near, { P0, P1, P2 }, { Rr, Rr * 0.7, Rr * 0.25 }, { 92, 82, 68 }, S.Top, 0.4, 3, Seed + static_cast<uint64_t>(K), false, 0.9, Worn(Out, Out.Near, Rind::Furrow));
			}
		}
		Dice RN(Seed ^ 0x1EA7);
		// (whole boughs over the body first, in the shade; the branch ends over them)
		// (on a low sprawling one no longer than it stands high allows, and more of them)
		const double Long = std::min(1.3 * S.CR, 1.7 * S.Top), More = std::min(2.0, std::pow(1.3 * S.CR / Long, 2.0));
		Leaves(Out.Cards, static_cast<int>(16 * More), Long * (1.2 / 1.3), 0.3, true, 0.8, RN);
		Leaves(Out.Cards, S.Sprays, S.SprayM, 0.25, false, 1.0, RN);
		if (Heart > 0.0) Body(Out.Far, 5, 4, Heart);
		Dice RF(Seed ^ 0xFA4);
		Leaves(Out.FarCards, static_cast<int>(17 * More), Long, 0.25, true, 1.0, RF);
		if (S.Top > 4.0)
		{
			// (as high as a small tree, it is drawn as far off as one)
			Dice RC(Seed ^ 0xC404);
			if (Heart > 0.0) Body(Out.Crown, 4, 3, Heart);
			Leaves(Out.CrownCards, 12, 1.6 * S.CR, 0.25, true, 1.0, RC);
		}
		if (bSnow) Whiten(Out.Near, 0.5, 0.6);
		Out.bBoughs = true;
		Sized(Out);
	}

	namespace
	{
		/** Its size where its cards are bent strips: to every point of them. */
		void SizedByPoints(BaseMesh& B)
		{
			float R = 0.0f, H = 0.0f;
			for (const Mesh* M : { &B.Near, &B.Cards })
				for (size_t K = 0; K + 2 < M->Positions.size(); K += 3)
				{
					R = std::max(R, std::hypot(M->Positions[K], M->Positions[K + 1]));
					H = std::max(H, M->Positions[K + 2]);
				}
			B.Radius = R * 0.97f;
			B.Height = H;
			if (!B.Near.Uvs.empty()) B.Near.Uvs.resize(2 * B.Near.Points(), 0.0f);
		}
	}

	void Spire(BaseMesh& Out, const Conifer& T, uint64_t Seed, Season When)
	{
		const bool bSnow = When == Season::Snow, bFilm = Out.bRinds;
		Dice R(Seed);
		// How far a limb reaches at a height (0 its lowest, 1 the top): a spire a little full below its middle.
		auto Reach = [&T](double V) { return T.Reach * (0.06 + 0.94 * std::pow(std::max(0.0, 1.0 - V), 0.82)) * (0.86 + 0.14 * std::min(1.0, V * 7.0)); };
		auto Soft = [](const Vec& P) { return Way(Vec{ P.X, P.Y, 0.28 * std::hypot(P.X, P.Y) + 0.1 }); };
		// Light: dark near its stem and low down, its limbs' ends and its top in the open.
		// (in snow its needles are as dark as ever, and white only where the snow lies: on its limbs' upper sides, and on
		// some of the boughs between them. bWhite: one that bears it)
		auto Shade = [&](double Tone, double Dim, bool bWhite = false) {
			return [&T, &Reach, Tone, Dim, bWhite, bSnow, bFilm](const Vec& P, double) {
				const double V = Within01((P.Z - T.First) / (T.High - T.First));
				const double Outer = Within01(std::hypot(P.X, P.Y) / std::max(0.3, Reach(V)));
				const double Grain = Rough(P.X * 1.3, P.Y * 1.3, P.Z * 1.3, 0xF17);
				if (bWhite) return Times(LadenPaint, Dim * (0.72 + 0.2 * Outer + 0.08 * V) * (1.0 + 0.05 * Grain));
				// (each leaf lit by its own lean parts light from dark by itself: the paint need not be as dark within)
				const Paint C = Times(T.Leaf, Tone * Dim * (bFilm ? 0.56 + 0.34 * Outer + 0.18 * V : 0.42 + 0.46 * Outer + 0.2 * V) * (1.0 + 0.1 * Grain));
				if (bSnow) return Blend(C, FrostPaint, 0.14 * Outer * Outer);
				return Blend(C, { 96, 118, 72 }, 0.16 * Outer * Outer * (0.4 + 0.6 * V));
			};
		};
		// The stem: straight, bent a hair, its foot spread.
		const double Bx = R.Range(-0.12, 0.12), By = R.Range(-0.12, 0.12);
		auto Stem = [&](double Z) {
			const double F = Within01(Z / T.High);
			return Vec{ Bx * std::sin(3.0 * F), By * std::sin(2.4 * F), Z };
		};
		auto Trunk = [&](Mesh& M, int Knots, int Most) {
			std::vector<Vec> P;
			std::vector<double> Rr;
			for (int K = 0; K <= Knots; ++K)
			{
				const double F = static_cast<double>(K) / Knots, Z = -0.4 + (T.High * 0.97 + 0.4) * F;
				P.push_back(Stem(Z));
				Rr.push_back(T.Trunk * (1.0 - 0.95 * F));
			}
			Tube(M, P, Rr, T.Bark, T.High, 0.15, Most, Seed, true, 1.0, Worn(Out, M, Rind::Scales));
		};
		// Its limbs, a tier at a time, each a bough's picture bent along it: out and down where it is low and long, its end
		// turned up; level half way, climbing near the top.
		auto Limbs = [&](Mesh& M, int Tiers, int Most, int Bends, double Broad, double Dim, Dice& Rl, double Fold, int Of) {
			for (int K = 0; K < Tiers; ++K)
			{
				const double V = std::pow((K + 0.35) / Tiers, 0.92);
				const int Round = std::max(3, static_cast<int>(std::lround(Most * (1.0 - 0.45 * V))));
				const double First = Rl.Range(0.0, 2.0 * TreePi);
				for (int Q = 0; Q < Round; ++Q)
				{
					const double A = First + 2.0 * TreePi * (Q + Rl.Range(-0.28, 0.28)) / Round, Vq = Within01(V + Rl.Range(-0.4, 0.4) / Tiers);
					const double L = Reach(Vq) * Rl.Range(0.8, 1.14), Z = T.First + (T.High * 0.96 - T.First) * Vq;
					const Vec Side{ std::cos(A), std::sin(A), 0.0 };
					const double Fall = T.Droop * (1.0 - 1.35 * Vq) * Rl.Range(0.7, 1.35);
					std::vector<Vec> P;
					for (int B = 0; B <= Bends; ++B)
					{
						const double F = static_cast<double>(B) / Bends;
						P.push_back(Stem(Z) + Side * (L * F) + Vec{ 0, 0, L * (-Fall * F + 0.2 * F * F * std::max(0.0, Fall / T.Droop)) });
					}
					const Vec Over = Way(Vec{ Side.Y, -Side.X, 0.0 } + Vec{ 0, 0, 1 } * Rl.Range(-0.35, 0.35));
					// (three in five of its limbs bear their snow, the rest have shed it)
					const bool bWhite = bSnow && Bears(P.back(), 1.0, 0.6);
					Strip(M, P, Over, L * Broad * Rl.Range(0.9, 1.1), Fold, Drawn(Out, bWhite ? SnowFirLimb : Of), Rl.Next() < 0.5, Soft, 0.6, Shade(Rl.Range(0.88, 1.12), Dim, bWhite));
				}
			}
		};
		// What hangs between them and is seen from the side: tiers' ends hanging, their faces out.
		// Its rows close up toward the top, as their cards grow small, so no bare stem shows between two of them.
		// (Covered: how many of its cards are white in snow. More of them furthest off, where its white limbs are few)
		double Covered = 0.2;
		auto Curtain = [&](Mesh& M, double Apart, int Round, double Big, int CellOf, double Dim, Dice& Rl) {
			double V = 0.03;
			for (int K = 0; V < 0.94; ++K, V += Apart * std::max(0.5, Big * Reach(V) + 0.35) / (T.High - T.First))
			{
				const int Count = std::max(3, static_cast<int>(std::lround(Round * (1.0 - 0.5 * V))));
				for (int Q = 0; Q < Count; ++Q)
				{
					const double A = 2.0 * TreePi * (Q + 0.5 * (K % 2) + Rl.Range(-0.2, 0.2)) / Count;
					const Vec Side{ std::cos(A), std::sin(A), 0.0 };
					// (the film's lowest row hangs, a skirt over the foot of the tree: upright, each bough stood on the ground on its
					// own bare stalk, like a post)
					const bool bSkirt = bFilm && K == 0 && &M != &Out.CrownCards;
					const double L = Reach(V), S = std::max(0.5, Big * L + 0.35) * (bSkirt ? 0.7 : 1.0);
					// (each a little over or under its row, or the rows stand round it like hoops)
					const double Z = T.First + (T.High - T.First) * V + Rl.Range(-0.16, 0.16) * S;
					const Vec Face = Way(Side + Vec{ 0, 0, 0.45 } + Anyhow(Rl) * 0.2), Up = Square(Vec{ 0, 0, 1 } + Anyhow(Rl) * 0.25, Face);
					// (near, one in six hangs: the shoots under a limb. Upright they stand in tiers, each wide at its foot)
					const bool bHangs = bSkirt || (&M == &Out.Cards && Q % 6 == 5);
					Vec Foot = Stem(Z) + Side * (L * (bSkirt ? (Q % 2 ? 0.4 : 0.72) : bHangs ? 0.66 : 0.44)) - Up * ((bSkirt ? -0.62 : bHangs ? -0.45 : 0.42) * S);
					const double Tip = Foot.Z + (bHangs ? 0.0 : Up.Z * S);
					if (Tip > T.High) Foot.Z -= Tip - T.High;
					const bool bWhite = bSnow && !bHangs && Bears(Foot, 1.0, Covered);
					const auto Colour = Shade(Rl.Range(0.9, 1.1), Dim, bWhite);
					// (a tier's skirt out in the light, its top in the shade of the one over it; under snow the snow lies on top)
					const Lone Own(Foot, bHangs ? Up * -1.0 : Up, S, 0.8, bWhite ? 0.08 : 0.2, bWhite ? 0.88 : 1.24, bWhite ? 1.06 : 0.56);
					Card(M, Foot, bHangs ? Up * -1.0 : Up, Face, S, S, Drawn(Out, bWhite ? SnowFir : CellOf), Rl.Next() < 0.5, [&](const Vec& P) { return Own.Light(Soft(P)); }, 0.75, [&](const Vec& P) { return Own.Leaves(Colour(P, 0.0), P); }, &M != &Out.CrownCards);
				}
			}
		};
		// The dark within it, Share of the way out to its limbs' ends, ragged: a spruce is closed to the eye long before
		// its stem.
		auto Within = [&](Mesh& M, double Share, int Sides, int Bands) {
			const double Low = T.First + 0.25, Top = T.High * 0.93, Half = 0.5 * (Top - Low);
			const Paint Dark = Blend(Times(T.Leaf, 0.5), { 20, 30, 24 }, 0.3);
			// (with the barks, dead twigs one over another in place of the smooth dark, as brown as they are, half in shade)
			const Rind Twigs_ = Worn(Out, M, Rind::Tangle);
			Dusk(M, Stem(Low + Half), [&](const Vec& U) {
				// (out along the way as far as the spire's own slope, and never past its two ends)
				double Lo = 0.0, Hi = Half * 1.02;
				for (int K = 0; K < 14; ++K)
				{
					const double At = 0.5 * (Lo + Hi), V = Within01((Low + Half + U.Z * At - T.First) / (T.High - T.First));
					// (the film's drawn in to the stem at its foot, as limbs end there: cut off level, it showed under the lowest
					// boughs as a dark box)
					const double Drawn_ = bFilm ? 0.12 + 0.88 * std::pow(Within01((Half + U.Z * At) / (0.42 * Half)), 0.8) : 1.0;
					(std::hypot(U.X, U.Y) * At < Share * Reach(V) * Drawn_ ? Lo : Hi) = At;
				}
				return Lo * (1.0 + 0.1 * Rough(U.X * 3.0, U.Y * 3.0, U.Z * 5.0, Seed)); }, Sides, Bands, Twigs_ == Rind::None ? Dark : Paint{ 74, 70, 58 }, Twigs_);
		};
		Trunk(Out.Near, 7, 6);
		if (bFilm) Roots(Out.Near, T.Trunk, T.Bark, Rind::Scales, Seed, bSnow);
		// (the film's boughs are finer and see-through, and leave a fifth of a card's holes less to look through: more of them,
		// each smaller, and less of the dark behind them)
		Within(Out.Near, bFilm ? 0.3 : 0.4, 7, 9);
		Dice RN(Seed ^ 0x1EA7);
		Curtain(Out.Cards, bFilm ? 0.5 : 0.62, bFilm ? 7 : 6, bFilm ? 0.94 : 1.0, Fir, 0.9, RN);
		// (under snow its boughs hang steep on both sides of their limb)
		// (in leaf, the open spray: the limb's own picture is close with needles, and seen aslant from under it is a smeared
		// flat board)
		if (bSnow) Limbs(Out.Cards, T.Tiers, 6, 2, 0.86, 1.0, RN, 0.9, Fir);
		else Limbs(Out.Cards, T.Tiers, 5, 2, 0.82, 1.0, RN, 0.52, Fir);
		// (its top: a tuft or two standing round the leader)
		auto Leader = [&](Mesh& M, int Tufts, double Share) {
			for (int K = 0; K < Tufts; ++K)
			{
				const double A = TreePi * K / Tufts, S = Share * T.High;
				const auto Colour = Shade(1.0, 1.0);
				Card(M, Stem(T.High - S * 0.97), { 0, 0, 1 }, { std::cos(A), std::sin(A), 0 }, S * 0.46, S, Drawn(Out, Fir), K == 1, Soft, 0.6, [&](const Vec& P) { return Colour(P, 0.0); }, &M != &Out.CrownCards);
			}
		};
		Leader(Out.Cards, 3, 0.1);
		Trunk(Out.Far, 2, 4);
		Within(Out.Far, bFilm ? 0.3 : 0.36, 5, 7);
		Dice RF(Seed ^ 0xFA4);
		Curtain(Out.FarCards, bFilm ? 0.46 : 0.52, 6, 1.15, Fir, 0.95, RF);
		Limbs(Out.FarCards, 5, 5, 1, 1.0, 1.0, RF, 0.75, Fir);
		Leader(Out.FarCards, 2, 0.13);
		{
			std::vector<Vec> P{ { 0, 0, -0.3 }, Stem(T.High * 0.9) };
			Tube(Out.Crown, P, { T.Trunk, T.Trunk * 0.2 }, T.Bark, T.High, 0.0, 3, Seed, false, 0.9);
			Within(Out.Crown, 0.3, 4, 4);
			Dice RC(Seed ^ 0xC404);
			Covered = 0.36;
			Curtain(Out.CrownCards, 0.62, 4, 1.9, FirBough, 0.9, RC);
			Leader(Out.CrownCards, 2, 0.17);
			Limbs(Out.CrownCards, 1, 4, 1, 1.2, 1.0, RC, 0.55, FirLimb);
		}
		if (bSnow)
			for (Mesh* M : { &Out.Near, &Out.Far }) Whiten(*M, 0.5, 0.5);
		Out.bBoughs = true;
		SizedByPoints(Out);
	}

	void Palm(BaseMesh& Out, const PalmTree& T, uint64_t Seed)
	{
		Dice R(Seed);
		const double LeanA = R.Range(0.0, 2.0 * TreePi);
		auto Stem = [&](double F) {
			// (off its foot aslant, then up: a palm's bend)
			const double Off = T.Lean * (1.0 - std::pow(1.0 - F, 1.7));
			return Vec{ Off * std::cos(LeanA), Off * std::sin(LeanA), T.High * F };
		};
		const Vec Head = Stem(1.0);
		auto Trunk = [&](Mesh& M, int Knots, int Sides, bool bRings) {
			std::vector<Vec> P;
			std::vector<double> Rr;
			P.push_back({ 0, 0, -0.35 });
			Rr.push_back(T.Trunk * 1.5);
			for (int K = 0; K <= Knots; ++K)
			{
				const double F = static_cast<double>(K) / Knots;
				P.push_back(Stem(F));
				Rr.push_back(T.Trunk * (1.0 - 0.32 * F + 0.45 * std::exp(-F * 14.0)));
			}
			const size_t Was = M.Colours.size();
			Tube(M, P, Rr, T.Bark, T.High, 0.1, Sides, Seed, false, 1.0, Worn(Out, M, Rind::Rings));
			if (!bRings) return;
			// (the scars of its old leaves, ring over ring: light and dark by turns)
			const size_t Ring = (M.Colours.size() - Was) / P.size();
			for (size_t K = Was; K < M.Colours.size(); ++K)
			{
				const double Tone = ((K - Was) / std::max<size_t>(1, Ring)) % 2 ? 1.1 : 0.88;
				M.Colours[K] = Bytes(Times({ double(M.Colours[K].R), double(M.Colours[K].G), double(M.Colours[K].B) }, Tone));
			}
		};
		auto Soft = [&](const Vec& P) { return Way(Vec{ P.X - Head.X, P.Y - Head.Y, 0.6 * T.LeafM + 0.4 * (P.Z - Head.Z) }); };
		// Its leaves: a spiral about the head, the young ones upright at its heart, the old ones out and hanging, each
		// arching over under its own weight.
		auto Crown = [&](Mesh& M, int Count, int Bends, double Broad, bool bFold, Dice& Rl) {
			for (int K = 0; K < Count; ++K)
			{
				const double Age = (K + 0.5) / Count, A = K * 2.39996 + Rl.Range(-0.2, 0.2);
				const double Rise = 1.3 - 1.45 * Age + Rl.Range(-0.12, 0.12); // (its way out of the head, radians)
				const double L = T.LeafM * Rl.Range(0.86, 1.08) * (0.72 + 0.28 * std::min(1.0, Age * 3.0));
				const double Hang = T.Hang * (0.8 + 0.36 * Age) * Rl.Range(0.8, 1.2);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				std::vector<Vec> P{ Head + Vec{ 0, 0, 0.05 } + Side * (T.Trunk * 0.6) };
				double Way2 = Rise;
				for (int B = 1; B <= Bends; ++B)
				{
					Way2 -= Hang / Bends;
					const double Down = std::max(-1.45, Way2);
					P.push_back(P.back() + (Side * std::cos(Down) + Vec{ 0, 0, std::sin(Down) }) * (L / Bends));
				}
				const double Tone = (1.12 - 0.3 * Age) * Rl.Range(0.92, 1.08), Yellow = 0.22 * std::pow(Age, 3.0);
				const Vec Over = Way(Vec{ Side.Y, -Side.X, 0.0 } + Vec{ 0, 0, 1 } * Rl.Range(-0.3, 0.3));
				Strip(M, P, Over, T.LeafW * Broad, bFold ? 0.4 : 0.0, T.Of, Rl.Next() < 0.5, Soft, 0.4, [&](const Vec&, double Along) {
					return Blend(Times(T.Leaf, Tone * (0.74 + 0.32 * Along)), { 150, 138, 74 }, Yellow);
				});
			}
		};
		auto Dead = [&](Mesh& M, int Count, Dice& Rl) {
			for (int K = 0; K < Count; ++K)
			{
				const double A = K * 2.39996 + 0.7, L = T.LeafM * Rl.Range(0.55, 0.8);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				const Vec P0 = Head + Side * (T.Trunk * 0.8) - Vec{ 0, 0, 0.1 }, P1 = P0 + Side * (0.24 * L) - Vec{ 0, 0, 0.3 * L }, P2 = P1 + Side * (0.04 * L) - Vec{ 0, 0, 0.6 * L };
				Strip(M, { P0, P1, P2 }, { Side.Y, -Side.X, 0.0 }, T.LeafW * 0.55, 0.0, T.Of, K % 2 == 0, Soft, 0.3, [&](const Vec&, double) { return Paint{ 118, 98, 68 }; });
			}
		};
		Trunk(Out.Near, 11, 7, true);
		Dice RN(Seed ^ 0x1EA7);
		Crown(Out.Cards, T.Leaves, 4, 1.0, true, RN);
		Dead(Out.Cards, T.Dead, RN);
		Trunk(Out.Far, 3, 4, false);
		Dice RF(Seed ^ 0xFA4);
		Crown(Out.FarCards, std::max(9, T.Leaves * 6 / 10), 2, 1.25, true, RF);
		Dead(Out.FarCards, T.Dead > 0 ? 2 : 0, RF);
		Trunk(Out.Crown, 1, 3, false);
		Dice RC(Seed ^ 0xC404);
		Crown(Out.CrownCards, 10, 2, 1.45, true, RC);
		Out.bBoughs = true;
		SizedByPoints(Out);
	}

	void Column(BaseMesh& Out, double High, double CR, double Trunk, const Paint& Leaf, const Paint& Bark, uint64_t Seed)
	{
		const double First = 0.05 * High;
		auto Wide = [CR](double V) { return CR * std::pow(std::max(0.0, std::sin(TreePi * std::pow(std::min(1.0, V * 0.93 + 0.07), 0.62))), 0.7); };
		auto Soft = [](const Vec& P) { return Way(Vec{ P.X, P.Y, 0.25 }); };
		auto Shade = [&](double Tone, double Dim) {
			return [=, &Wide](const Vec& P) {
				const double V = Within01((P.Z - First) / (High - First)), Outer = Within01(std::hypot(P.X, P.Y) / std::max(0.2, Wide(V)));
				return Times(Leaf, Tone * Dim * (0.55 + 0.35 * Outer + 0.16 * V) * (1.0 + 0.1 * Rough(P.X * 2.0, P.Y * 2.0, P.Z * 1.1, 0xC1B)));
			};
		};
		auto Plumes = [&](Mesh& M, int Rows, int Round, double Tall, double Broad, double Dim, Dice& Rl) {
			for (int K = 0; K < Rows; ++K)
			{
				const double V = (K + 0.2) / Rows;
				for (int Q = 0; Q < Round; ++Q)
				{
					const double A = 2.0 * TreePi * (Q + 0.5 * (K % 2) + Rl.Range(-0.22, 0.22)) / Round;
					const Vec Side{ std::cos(A), std::sin(A), 0.0 };
					const double S = Tall * High * Rl.Range(0.85, 1.15), Vm = Within01(V + 0.4 * S / High), W = std::max(0.35, Broad * Wide(Vm));
					const Vec Face = Way(Side + Anyhow(Rl) * 0.22), Up = Square(Vec{ 0, 0, 1 } - Side * (0.5 * CR * V / High) + Anyhow(Rl) * 0.05, Face);
					Vec Foot = Side * (Wide(Vm) * (&M == &Out.CrownCards ? 0.7 : 1.0) * Rl.Range(0.62, 0.86)) + Vec{ 0, 0, First + (High - First) * V - 0.05 * S };
					const double Tip = Foot.Z + Up.Z * S * 0.96;
					if (Tip > High) Foot.Z -= Tip - High;
					Card(M, Foot, Up, Face, W, S, Cypress, Rl.Next() < 0.5, Soft, 0.8, Shade(Rl.Range(0.88, 1.12), Dim), &M != &Out.CrownCards);
				}
			}
			// (its point)
			for (int K = 0; K < 2; ++K)
			{
				const double A = 0.5 * TreePi * K, S = 0.16 * High;
				Card(M, { 0, 0, High - S * 0.97 }, { 0, 0, 1 }, { std::cos(A), std::sin(A), 0 }, 0.75 * CR, S, Cypress, K == 1, Soft, 0.7, Shade(1.0, 1.0), &M != &Out.CrownCards);
			}
		};
		auto Stem = [&](Mesh& M, int Sides) { Tube(M, { { 0, 0, -0.3 }, { 0, 0, First + 0.4 }, { 0, 0, High * 0.8 } }, { Trunk, Trunk * 0.9, Trunk * 0.2 }, Bark, High, 0.2, Sides, Seed, true, 1.0, Worn(Out, M, Rind::Furrow)); };
		Stem(Out.Near, 6);
		Dice RN(Seed ^ 0x1EA7);
		Plumes(Out.Cards, 9, 5, 0.17, 1.0, 0.62, RN);
		Plumes(Out.Cards, 12, 7, 0.15, 1.05, 1.0, RN);
		Stem(Out.Far, 4);
		Dice RF(Seed ^ 0xFA4);
		Plumes(Out.FarCards, 5, 6, 0.27, 1.35, 0.95, RF);
		Stem(Out.Crown, 3);
		Dice RC(Seed ^ 0xC404);
		Plumes(Out.CrownCards, 3, 4, 0.42, 1.8, 0.95, RC);
		Out.bBoughs = true;
		SizedByPoints(Out);
	}

	void Clump(BaseMesh& Out, double High, double CR, int Culms, const Paint& Leaf, const Paint& Cane, uint64_t Seed)
	{
		Dice R(Seed);
		struct Culm
		{
			std::vector<Vec> P;
			double Tone;
		};
		std::vector<Culm> Each;
		for (int K = 0; K < Culms; ++K)
		{
			const double A = K * 2.39996 + R.Range(-0.3, 0.3), In = std::sqrt((K + 0.5) / Culms), H = High * R.Range(0.78, 1.0) * (1.04 - 0.18 * In);
			const Vec Side{ std::cos(A), std::sin(A), 0.0 };
			Culm C;
			C.Tone = R.Range(0.85, 1.12);
			for (int B = 0; B <= 5; ++B)
			{
				const double F = B / 5.0;
				C.P.push_back(Side * (0.9 * In + CR * In * 0.8 * std::pow(F, 2.4)) + Vec{ 0, 0, -0.3 + H * std::sin(0.5 * TreePi * std::pow(F, 0.9)) });
			}
			Each.push_back(C);
		}
		auto Soft = [&](const Vec& P) { return Way(Vec{ P.X, P.Y, 0.5 * CR + 0.3 * (P.Z - 0.5 * High) }); };
		auto Shade = [&](double Tone) {
			return [=](const Vec& P) {
				const double V = Within01(P.Z / High), Outer = Within01(std::hypot(P.X, P.Y) / CR);
				return Blend(Times(Leaf, Tone * (0.5 + 0.3 * V + 0.26 * Outer)), { 140, 150, 74 }, 0.14 * V * Outer);
			};
		};
		auto Canes = [&](Mesh& M, bool bEvery, size_t Every, int Sides) {
			for (size_t K = 0; K < Each.size(); K += Every)
			{
				std::vector<Vec> P;
				std::vector<double> Rr;
				for (size_t B = 0; B < Each[K].P.size(); ++B)
				{
					if (!bEvery && B != 0 && B != 3 && B != 5) continue;
					P.push_back(Each[K].P[B]);
					Rr.push_back(0.055 * (1.0 - 0.17 * static_cast<double>(B)));
				}
				Tube(M, P, Rr, Times(Cane, Each[K].Tone), High * 0.2, 0.0, Sides, Seed + K, false, 1.0);
			}
		};
		auto Leaves = [&](Mesh& M, int Count, double Metres, size_t Every, Dice& Rl) {
			for (size_t K = 0; K < Each.size(); K += Every)
				for (int Q = 0; Q < Count; ++Q)
				{
					const double F = 0.3 + 0.7 * (Q + Rl.Next()) / Count, At = F * 4.999;
					const size_t I = static_cast<size_t>(At);
					const Vec P = Each[K].P[I] + (Each[K].P[I + 1] - Each[K].P[I]) * (At - static_cast<double>(I)), Along = Way(Each[K].P[I + 1] - Each[K].P[I]);
					const double S = Metres * Rl.Range(0.8, 1.2);
					const Vec Up = Way(Along * 0.8 + Anyhow(Rl) * 0.7), Face = Square(Vec{ P.X, P.Y, 0.4 * CR } * (1.0 / CR) + Anyhow(Rl) * 0.7, Up);
					Vec Foot = P - Up * (0.45 * S);
					const double Tip = std::max(Foot.Z, Foot.Z + Up.Z * S * 0.93);
					if (Tip > High + 0.3) Foot.Z -= Tip - High - 0.3;
					Card(M, Foot, Up, Face, S, S, Bamboo, Rl.Next() < 0.5, Soft, 0.7, Shade(Each[K].Tone * Rl.Range(0.9, 1.1)), &M != &Out.CrownCards);
				}
		};
		Canes(Out.Near, true, 1, 4);
		Dice RN(Seed ^ 0x1EA7);
		Leaves(Out.Cards, 13, 2.0, 1, RN);
		Canes(Out.Far, false, 2, 3);
		Dice RF(Seed ^ 0xFA4);
		Leaves(Out.FarCards, 5, 3.6, 1, RF);
		Canes(Out.Crown, false, 6, 3);
		Dice RC(Seed ^ 0xC404);
		Leaves(Out.CrownCards, 3, 5.0, 2, RC);
		Out.bBoughs = true;
		Sized(Out);
	}

	void Wall(BaseMesh& Out, double Wide, double High, const Paint& Leaf, uint64_t Seed)
	{
		// How far its face stands out at a place: big soft swells, a bay here and a shoulder there.
		auto Swell = [Seed](double X, double Z) { return 1.1 * Rough(X * 0.33, Z * 0.33, 2.0, Seed); };
		auto Soft = [&](const Vec& P) { return Way(Vec{ 0.22 * P.X / Wide + 0.7 * Rough(P.X * 0.4, P.Z * 0.4, 5.0, Seed), 1.0, 0.42 + 0.5 * Rough(P.X * 0.4, P.Z * 0.4, 9.0, Seed) }); };
		auto Shade = [&](double Tone) {
			return [&, Tone](const Vec& P) {
				const double Out_ = Within01(0.5 + 0.45 * (P.Y - Swell(P.X, P.Z))), Up = Within01(P.Z / High);
				const double Grain = Rough(P.X * 0.9, P.Y * 0.9, P.Z * 0.9, 0x3A11);
				Paint C = Times(Leaf, Tone * (0.36 + 0.4 * Out_ + 0.26 * Up) * (1.0 + 0.1 * Grain));
				return Blend(C, { 128, 144, 66 }, 0.14 * Up * Out_);
			};
		};
		// Boughs laid over its face, spread evenly: Back behind the face, tips up or (one in three) hanging.
		auto Lay = [&](Mesh& M, int Count, double Metres, int CellA, int CellB, double Back, double Dim, Dice& R) {
			const double Off = R.Next(), Near = R.Next();
			for (int K = 0; K < Count; ++K)
			{
				const double A = std::fmod(Off + 0.7548777 * K, 1.0), B = std::fmod(Near + 0.5698403 * K, 1.0), S = Metres * R.Range(0.82, 1.18);
				// (its top uneven, and drawn in a little at its two sides)
				const double Top = High * (0.9 + 0.1 * Rough(A * 4.0, 3.0, 1.0, Seed)), Z = std::max(0.36 * S, Top * B), X = (A - 0.5) * (Wide - 0.6 * S) * (1.0 - 0.12 * B);
				const Vec Mid{ X, Swell(X, Z) - Back + R.Range(-0.3, 0.3), std::min(Z, Top - 0.4 * S) };
				const Vec Face = Way(Vec{ R.Range(-0.6, 0.6), 1.0, 0.3 + R.Range(-0.35, 0.5) });
				const Vec Up = Square(Vec{ 0, 0, R.Next() < 0.33 ? -1.0 : 1.0 } + Anyhow(R) * 0.7, Face);
				Card(M, Mid - Up * (0.5 * S), Up, Face, S, S, Drawn(Out, R.Next() < 0.7 ? CellA : CellB), R.Next() < 0.5, Soft, 0.7, Shade(Dim * R.Range(0.86, 1.14)), &M != &Out.CrownCards);
			}
		};
		Dice RB(Seed ^ 0xB0AD);
		// What it climbs on: slim trunks behind it.
		for (int K = 0; K < 5; ++K)
		{
			const double X = Wide * (0.17 * K - 0.34) + RB.Range(-0.7, 0.7), Y = RB.Range(-1.6, -0.9), Rr = RB.Range(0.09, 0.17);
			for (Mesh* M : { &Out.Near, &Out.Far })
				Tube(*M, { { X, Y, -0.4 }, { X + RB.Range(-0.4, 0.4), Y, 0.5 * High }, { X + RB.Range(-0.7, 0.7), Y + 0.4, 0.84 * High } }, { Rr * 1.3, Rr, Rr * 0.6 }, { 118, 112, 94 }, High, 0.3, M == &Out.Near ? 5 : 3, Seed + static_cast<uint64_t>(K), false, 0.85, Worn(Out, *M, Rind::Smooth));
		}
		Dice RN(Seed ^ 0x1EA7);
		Lay(Out.Cards, 32, 0.3 * High, BigBough, BoughTwo, 1.0, 0.62, RN);
		Lay(Out.Cards, 84, 2.1, BigLeaf, Oval, 0.0, 1.0, RN);
		// Climbers hanging down its face, from high up nearly to the ground.
		for (int K = 0; K < 8; ++K)
		{
			const double X = Wide * RN.Range(-0.4, 0.4), From = High * RN.Range(0.6, 0.95), To = High * RN.Range(0.05, 0.45), Tone = RN.Range(0.85, 1.1), Across = RN.Range(0.7, 1.2);
			double Z = From;
			for (int Q = 0; Z > To && Q < 7; ++Q, Z -= 1.7)
			{
				const Vec P{ X + 0.25 * std::sin(1.7 * Q + K), Swell(X, Z) + 0.35, Z };
				Card(Out.Cards, P, { RN.Range(-0.1, 0.1), 0.0, -1.0 }, { RN.Range(-0.4, 0.4), 1.0, 0.1 }, Across, 2.1, Shoots, RN.Next() < 0.5, Soft, 0.7, Shade(Tone));
			}
		}
		Dice RF(Seed ^ 0xFA4);
		Lay(Out.FarCards, 14, 0.34 * High, BigBough, BoughTwo, 0.9, 0.68, RF);
		Lay(Out.FarCards, 26, 0.24 * High, BigBough, BoughTwo, 0.0, 0.95, RF);
		Dice RC(Seed ^ 0xC404);
		Tube(Out.Crown, { { 0, -1.2, -0.3 }, { 0, -1.0, 0.85 * High } }, { 0.2, 0.1 }, { 118, 112, 94 }, High, 0.0, 3, Seed, false, 0.85);
		Lay(Out.CrownCards, 7, 0.42 * High, BigBough, BoughTwo, 0.8, 0.72, RC);
		Lay(Out.CrownCards, 11, 0.36 * High, BigBough, BoughTwo, 0.0, 0.95, RC);
		Out.bBoughs = true;
		Sized(Out);
	}

	bool Regrow(BaseMesh& M, const char* Name, uint64_t Seed, Season When, bool bRinds)
	{
		auto Is = [Name](const char* N) { return std::strcmp(Name, N) == 0; };
		// (an island's shot palms are the tall palm's model with its crown cut off, and no longer a tree: they stay as cut)
		if (Is("CoconutPalmTall") && !M.bTree) return false;
		BaseMesh Out;
		Out.bRinds = bRinds;
		float From = 0.0f; // (how near its near level is drawn, where that is nearer than the kit's)
		const bool bBare = When != Season::Leaf;
		if (Is("Spruce") || Is("SpruceSnow"))
		{
			Spire(Out, { 18.6, 3.7, 0.24, 0.9, 16, 0.42, { 50, 72, 48 }, { 92, 80, 68 } }, Seed, Is("SpruceSnow") || When == Season::Snow ? Season::Snow : Season::Leaf);
			From = 70.0f;
		}
		else if (Is("Birch") || Is("BirchBare"))
		{
			//      High  Bole Trunk Lean Gnarl  CZ   CR   CV  Waist Lumps LumpR Apart Rise Sprays SprayM Boughs Light
			Grow(Out, { 14.8, 4.6, 0.15, 0.15, 0.35, 9.6, 2.7, 5.3, 0.0, 17, 1.15, 0.9, -0.28, 13, 1.25, 1, 0.26, { 96, 116, 52 }, { 206, 204, 196 }, true, false, Birch, Birch, AiryBough, AiryBough, 1.0, 0.0, Rind::Birch }, Seed, Is("BirchBare") && When == Season::Leaf ? Season::Bare : When);
			From = 80.0f;
		}
		else if (Is("PoplarLeaf") || Is("PoplarBare") || Is("PoplarSnowBare"))
		{
			Grow(Out, { 20.6, 2.6, 0.24, 0.05, 0.2, 11.6, 1.9, 9.0, 0.0, 26, 1.05, 0.5, 1.0, 9, 1.3, 1, 0.2, { 84, 106, 48 }, { 134, 130, 116 }, true, false, Birch, Birch, AiryBough, AiryBough, 1.5, 0.75, Rind::Net }, Seed, Is("PoplarSnowBare") ? Season::Snow : Is("PoplarBare") ? Season::Bare : When);
			From = 80.0f;
		}
		else if (Is("Willow"))
		{
			Grow(Out, { 7.7, 2.1, 0.26, 0.25, 0.8, 5.0, 3.7, 2.6, 0.0, 15, 1.45, 0.4, -0.75, 14, 1.9, 1, 0.2, { 104, 124, 62 }, { 104, 94, 78 }, false, false, Shoots, Shoots, Shoots, OliveBough, 1.0, 0.72 }, Seed, When);
			From = 75.0f;
		}
		else if (Is("OliveTree"))
		{
			Grow(Out, { 3.7, 1.0, 0.22, 0.3, 1.0, 2.5, 2.5, 1.25, 0.0, 14, 0.92, 0.6, 0.35, 13, 0.85, 1, 0.16, { 118, 128, 92 }, { 122, 114, 100 }, false, false, Olive, Olive, OliveBough, OliveBough }, Seed);
			From = 60.0f;
		}
		else if (Is("Cypress"))
		{
			Column(Out, 12.0, 1.15, 0.16, { 52, 70, 44 }, { 110, 98, 82 }, Seed);
			From = 80.0f;
		}
		else if (Is("Macchia")) Hedge(Out, { 1.0, 0.2, 0.95, 2.0, 60, 0.5, 0.12, { 84, 100, 54 }, { 104, 110, 70 }, 0.35, Oval, Olive, OliveBough }, Seed);
		else if (Is("CamelThorn")) Hedge(Out, { 0.85, 0.12, 0.85, 2.0, 38, 0.5, 0.1, { 128, 130, 88 }, { 140, 134, 96 }, 0.3, Olive, Thorn, OliveBough, 0.0 }, Seed);
		else if (Is("PeaShrub")) Hedge(Out, { 0.9, 0.12, 1.1, 2.0, 40, 0.55, 0.12, { 112, 122, 76 }, { 126, 128, 84 }, 0.3, Olive, Thorn, OliveBough, 0.0 }, Seed, bBare ? Season::Bare : Season::Leaf);
		else if (Is("BareTree"))
		{
			Grow(Out, { 9.6, 2.4, 0.26, 0.2, 0.6, 6.3, 4.1, 3.1, 0.0, 15, 1.65, 0.9, 0.3, 16, 1.4, 1, 0.2, { 80, 96, 48 }, { 112, 102, 88 }, true, false, Oval, Oval, BoughTwo, BoughTwo, 1.0, 0.0, Rind::Net }, Seed, When == Season::Leaf ? Season::Bare : When);
			From = 100.0f;
		}
		else if (Is("HillPine"))
		{
			// (the hill pine of the scroll paintings: a bent stem, its boughs in level pads with the sky between)
			Grow(Out, { 12.3, 4.6, 0.3, 1.1, 1.0, 9.0, 6.2, 3.1, 0.0, 15, 2.35, 1.0, 0.1, 15, 1.5, 1, 0.12, { 62, 84, 50 }, { 124, 92, 70 }, true, false, Pine, Pine, PineBough, PineBough, 0.42, 0.0, Rind::Plates }, Seed);
			From = 80.0f;
		}
		else if (Is("CamphorTree"))
		{
			// (rice country's own wood, the grove behind every village and on every rise left unplowed: evergreen, dense, its
			// crown a great uneven dome that comes down nearly to a man's head)
			Grow(Out, { 13.6, 2.5, 0.36, 0.35, 0.8, 7.9, 5.2, 5.5, 0.12, 27, 1.95, 0.75, 0.3, 15, 1.55, 1, 0.2, { 82, 102, 50 }, { 108, 98, 84 }, true, false, Oval, Round, BoughTwo, Bough, 1.0, 0.0, Rind::Furrow }, Seed);
			From = 80.0f;
		}
		else if (Is("MassonPine"))
		{
			// (the south's red pine as it grows in a stand, not alone on a painter's crag: a tall stem, red toward its top, its
			// boughs in uneven tufts from its middle up, narrow for its height)
			Grow(Out, { 16.4, 6.2, 0.24, 0.6, 0.7, 11.2, 3.3, 5.0, 0.0, 22, 1.36, 1.25, 0.35, 14, 1.25, 1, 0.16, { 86, 106, 62 }, { 138, 98, 74 }, true, false, Pine, Pine, PineBough, PineBough, 0.62, 0.0, Rind::Plates }, Seed);
			From = 80.0f;
		}
		else if (Is("HillShrub")) Hedge(Out, { 1.7, 0.25, 1.45, 1.9, 120, 0.7, 0.62, { 56, 74, 34 }, { 70, 82, 38 }, 0.35, Oval, Thorn, Bough, 0.5 }, Seed);
		else if (Is("Bamboo"))
		{
			Clump(Out, 11.8, 6.5, 17, { 98, 122, 54 }, { 116, 128, 66 }, Seed);
			From = 70.0f;
		}
		else if (Is("JungleTree"))
		{
			Grow(Out, { 16.2, 7.6, 0.32, 0.4, 0.5, 12.0, 6.2, 3.8, 0.0, 19, 2.3, 0.6, 0.35, 15, 1.9, 2, 0.2, { 66, 92, 40 }, { 126, 118, 102 }, true, false, BigLeaf, Oval, BigBough, BoughTwo, 0.75, 0.0, Rind::Smooth }, Seed);
			From = 80.0f;
		}
		else if (Is("JungleGiant"))
		{
			Grow(Out, { 32.6, 19.0, 0.75, 0.6, 0.35, 26.6, 12.6, 5.6, 0.0, 22, 4.25, 0.7, 0.3, 11, 3.35, 1, 0.2, { 60, 86, 38 }, { 142, 136, 122 }, true, false, BigLeaf, Oval, BigBough, BoughTwo, 0.65, 0.0, Rind::Smooth }, Seed);
			From = 110.0f;
		}
		else if (Is("CoconutPalm")) Palm(Out, { 16.0, 0.17, 3.2, 24, 5.2, 2.6, 1.45, 5, { 98, 122, 54 }, { 142, 132, 114 }, CocoLeaf }, Seed);
		else if (Is("CoconutPalmTall")) Palm(Out, { 21.5, 0.18, 6.4, 24, 5.4, 2.6, 1.5, 6, { 94, 118, 52 }, { 146, 136, 118 }, CocoLeaf }, Seed);
		else if (Is("CoconutPalmYoung")) Palm(Out, { 8.2, 0.17, 0.9, 20, 5.0, 2.5, 1.25, 3, { 104, 130, 56 }, { 136, 124, 104 }, CocoLeaf }, Seed);
		else if (Is("DatePalm")) Palm(Out, { 7.9, 0.26, 0.5, 34, 4.2, 1.5, 1.15, 9, { 104, 118, 80 }, { 122, 102, 78 }, DateLeaf }, Seed);
		else if (Is("JungleEdge")) Wall(Out, 13.4, 16.0, { 70, 96, 42 }, Seed);
		else if (Is("Thicket")) Hedge(Out, { 4.5, 0.2, 2.2, 2.3, 74, 1.25, 0.35, { 72, 98, 44 }, { 82, 106, 50 }, 0.35, BigLeaf, Oval, BigBough }, Seed);
		else if (Is("ShoreShrub")) Hedge(Out, { 0.78, 0.1, 2.5, 2.2, 96, 0.55, 0.1, { 104, 130, 64 }, { 118, 138, 78 }, 0.35, Oval, Olive, OliveBough }, Seed);
		else if (Is("Undergrowth"))
		{
			// (its near and middle are the kit's own leaves; only what stands far off in their place is grown)
			Hedge(Out, { 1.0, 0.1, 1.75, 2.2, 1, 0.8, 0.2, { 72, 98, 44 }, { 82, 106, 50 }, 0.35, BigLeaf, Oval, BigBough }, Seed);
			M.Far = std::move(Out.Far);
			M.FarCards = std::move(Out.FarCards);
			M.bBoughs = true;
			SizedByPoints(M);
			return true;
		}
		else return false;
		if (From <= 0.0f && std::strstr(Name, "Palm")) From = 80.0f;

		// (an evergreen under the snow: what faces up on it whitened, at every level alike)
		if (When == Season::Snow && (Is("HillPine") || Is("OliveTree") || Is("Cypress") || Is("Macchia") || Is("CamelThorn") || Is("Bamboo") || Is("CamphorTree") || Is("MassonPine") || Is("HillShrub")))
			for (Mesh* Each : { &Out.Near, &Out.Cards, &Out.Far, &Out.FarCards, &Out.Crown, &Out.CrownCards }) Whiten(*Each, 0.3, 0.55);

		Out.Name = M.Name;
		Out.Paint = M.Paint;
		Out.Class = M.Class;
		Out.bTree = M.bTree;
		Out.bSight = M.bSight;
		Out.SightMid = M.SightMid;
		Out.SightHalf = M.SightHalf;
		Out.SightAcross = M.SightAcross;
		Out.SightTrunk = M.SightTrunk;
		Out.MidFrom = M.MidFrom;
		Out.FarFrom = From > 0.0f ? std::min(From, M.FarFrom) : M.FarFrom;
		M = std::move(Out);
		return true;
	}

	Mesh FarCrown(const BaseMesh& Of, Mesh* Boughs)
	{
		Mesh Out;
		if (Boughs) *Boughs = Mesh();
		const Mesh& M = Of.CrownCards;
		if (!Of.bBoughs || M.Empty()) return Out;
		auto At = [&M](size_t K) { return Vec{ M.Positions[3 * K], M.Positions[3 * K + 1], M.Positions[3 * K + 2] }; };
		auto Straight = [](double C) { return C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4); };
		auto Coded = [](double C) { return 255.0 * (C <= 0.0031308 ? 12.92 * C : 1.055 * std::pow(C, 1.0 / 2.4) - 0.055); };
		auto CellAt = [&M](size_t T) {
			if (M.Uvs.size() < 2 * M.Points()) return static_cast<int>(Oak);
			double U = 0.0, V = 0.0;
			for (size_t Q = 0; Q < 3; ++Q)
			{
				U += M.Uvs[2 * M.Triangles[T + Q]] / 3.0;
				V += M.Uvs[2 * M.Triangles[T + Q] + 1] / 3.0;
			}
			return std::clamp(static_cast<int>(U * 4.0), 0, 3) + 4 * std::clamp(static_cast<int>(V * 8.0), 0, 7);
		};
		// (every cell of the picture is as light as painted on the whole, but for those with snow on them)
		auto Gain = [&Of](int Cell) {
			return Cell == SnowFir || Cell == SnowFirLimb ? (Of.bRinds ? 0.9 : 2.6) : Cell >= SnowTwigs && Cell <= SnowThorn ? 1.7 : 1.0;
		};
		struct Leaf
		{
			Vec Mid, At[3];
			double Area = 0.0, C[3] = {}, Gain = 1.0;
		};
		std::vector<Leaf> Leaves;
		std::vector<double> Heights;
		double All = 0.0, Palms = 0.0, Bared = 0.0, Share[Cells] = {};
		Vec Axis;
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			Leaf L;
			const Vec A = At(M.Triangles[T]), B = At(M.Triangles[T + 1]), C = At(M.Triangles[T + 2]);
			L.Mid = (A + B + C) * (1.0 / 3.0);
			L.Area = 0.5 * Size(Cross(B - A, C - A));
			const int Cell = CellAt(T);
			L.Gain = Gain(Cell);
			const double By = L.Gain / 3.0;
			for (size_t Q = 0; Q < 3; ++Q)
			{
				const size_t K = M.Triangles[T + Q];
				const Rgb8& Is = M.Colours[K];
				L.C[0] += By * Straight(Is.R / 255.0);
				L.C[1] += By * Straight(Is.G / 255.0);
				L.C[2] += By * Straight(Is.B / 255.0);
			}
			if (L.Area <= 1e-6) continue;
			// (the leaves fill a card to near its edges: its corners count for the outline a little drawn in)
			size_t Corner = 0;
			for (const Vec& P : { A, B, C })
			{
				L.At[Corner++] = L.Mid + (P - L.Mid) * 0.75;
				Heights.push_back(L.At[Corner - 1].Z);
			}
			Share[Cell] += L.Area;
			if (Cell == DateLeaf || Cell == CocoLeaf) Palms += L.Area;
			if ((Cell >= Twigs && Cell <= ThornTwigs) || (Cell >= SnowTwigs && Cell <= SnowThorn)) Bared += L.Area;
			Axis = Axis + Vec{ L.Mid.X, L.Mid.Y, 0.0 } * L.Area;
			All += L.Area;
			Leaves.push_back(L);
		}
		if (Leaves.empty()) return Out;
		Axis = Axis * (1.0 / All);
		std::sort(Heights.begin(), Heights.end());
		const double Foot = std::max(0.0, Heights[Heights.size() / 25]), Top = Heights[Heights.size() - 1 - Heights.size() / 40], High = std::max(0.5, Top - Foot);
		// (by thirds of its height: how wide it is there, four corners in five inside it, and its paint)
		double Wide[3] = {}, Paints[3][3] = {}, Plain[3][3] = {}, Weigh[3] = {}, Mean[3] = {}, Broadest = 0.3;
		std::vector<double> Across[3];
		for (const Leaf& L : Leaves)
		{
			const int Third = std::clamp(static_cast<int>(3.0 * (L.Mid.Z - Foot) / High), 0, 2);
			Weigh[Third] += L.Area;
			for (int Q = 0; Q < 3; ++Q)
			{
				Paints[Third][Q] += L.Area * L.C[Q];
				Plain[Third][Q] += L.Area * L.C[Q] / L.Gain; // (its cards' own, to paint a card with)
			}
			for (const Vec& P : L.At) Across[std::clamp(static_cast<int>(3.0 * (P.Z - Foot) / High), 0, 2)].push_back(Size(Vec{ P.X - Axis.X, P.Y - Axis.Y, 0.0 }));
		}
		for (int Q = 0; Q < 3; ++Q) Mean[Q] = (Paints[0][Q] + Paints[1][Q] + Paints[2][Q]) / All;
		for (int K = 0; K < 3; ++K)
		{
			for (int Q = 0; Q < 3; ++Q) Paints[K][Q] = Weigh[K] > 0.02 * All ? Paints[K][Q] / Weigh[K] : Mean[Q];
			std::sort(Across[K].begin(), Across[K].end());
			Wide[K] = Across[K].size() > 5 ? Across[K][Across[K].size() * 4 / 5] : 0.0;
			Broadest = std::max(Broadest, Wide[K]);
		}
		for (int K = 0; K < 3; ++K) Wide[K] = std::max(Wide[K], 0.15 * Broadest);
		Dice R(static_cast<uint64_t>(M.Points()) * 7919u + static_cast<uint64_t>(std::lround(100.0 * Of.Height)));
		auto Tone = [&](int K, double Light) { return Paint{ Coded(std::min(1.0, Light * Paints[K][0])), Coded(std::min(1.0, Light * Paints[K][1])), Coded(std::min(1.0, Light * Paints[K][2])) }; };
		// A leaf or a spray of twigs from one place over another to a third, broadest at the second; seen from both sides.
		auto Blade = [&Out](const Vec& From, const Vec& Over, const Vec& To, const Vec& Half, const Vec& N, const Paint& C) {
			const uint32_t K = Put(Out, From, N, C);
			Put(Out, Over + Half, N, C);
			Put(Out, To, N, C);
			Put(Out, Over - Half, N, C);
			Three(Out, K, K + 1, K + 2);
			Three(Out, K, K + 2, K + 3);
			Three(Out, K, K + 2, K + 1);
			Three(Out, K, K + 3, K + 2);
		};
		const Vec Head = Axis + Vec{ 0.0, 0.0, Foot };
		if (Boughs && Palms <= 0.5 * All)
		{
			// Three whole cards that cross in its middle, each a crown of the picture as high and as wide as its own. Its
			// commonest cells carry them, the second on the middle one (a tree with one alone: that, or its sister).
			int First = 0, Second = -1;
			for (int K = 1; K < Cells; ++K)
				if (Share[K] > Share[First]) First = K;
			for (int K = 0; K < Cells; ++K)
				if (K != First && Share[K] > 0.2 * All && (Second < 0 || Share[K] > Share[Second])) Second = K;
			if (Second < 0) Second = First == Bough ? BoughTwo : First == BoughTwo ? Bough : First;
			const bool bFir = First == Fir || First == FirBough || First == FirLimb || First == SnowFir || First == SnowFirLimb;
			if (bFir) First = Second = FirBough; // (under snow too: from there its white is a paler green)
			for (int K = 0; K < 3; ++K)
				for (int Q = 0; Q < 3; ++Q) Plain[K][Q] = Weigh[K] > 0.02 * All ? Plain[K][Q] / Weigh[K] : Mean[Q];
			const auto Colour = [&](const Vec& P) {
				const double H = std::clamp(3.0 * (P.Z - Foot) / High - 0.5, 0.0, 2.0);
				const int K = std::min(1, static_cast<int>(H));
				const double T = H - K;
				return Paint{ Coded(Plain[K][0] * (1.0 - T) + Plain[K + 1][0] * T), Coded(Plain[K][1] * (1.0 - T) + Plain[K + 1][1] * T), Coded(Plain[K][2] * (1.0 - T) + Plain[K + 1][2] * T) };
			};
			const Vec Middle = Head + Vec{ 0.0, 0.0, 0.35 * High };
			const auto Soft = [&](const Vec& P) {
				const Vec D = P - Middle;
				return Way(Vec{ D.X / Broadest, D.Y / Broadest, D.Z / (0.6 * High) + 0.25 });
			};
			constexpr int Crossed = 3;
			const double Turn = R.Range(0.0, TreePi);
			for (int S = 0; S < Crossed; ++S)
			{
				const double A = Turn + TreePi * (S + R.Range(-0.12, 0.12)) / Crossed;
				const Vec Face{ std::cos(A), std::sin(A), 0.0 }, Over{ -Face.Y, Face.X, 0.0 };
				if (!bFir)
				{
					const Vec From = Head + Over * (R.Range(-0.12, 0.12) * Broadest) - Vec{ 0.0, 0.0, 0.1 * High };
					const double W = 2.0 * Broadest * R.Range(0.95, 1.08) * (Bared > 0.5 * All ? 1.0 : 1.05);
					Card(*Boughs, From, Vec{ 0.0, 0.0, 1.0 }, Face, W, High * R.Range(1.07, 1.17), Drawn(Of, S % 2 ? Second : First), S % 3 == 1, Soft, 0.85, Colour, false);
					continue;
				}
				// (a fir's drawn in to its tip: across the picture and up it, and where that stands across the card)
				static constexpr double Spire[4][3] = { { 0.02, 0.004, -0.5 }, { 0.98, 0.004, 0.5 }, { 0.64, 0.996, 0.06 }, { 0.36, 0.996, -0.06 } };
				const int Place = PlaceOf(Drawn(Of, First));
				uint32_t Corner[4];
				for (int K = 0; K < 4; ++K)
				{
					const Vec P = Head + Over * (2.2 * Broadest * Spire[K][2]) + Vec{ 0.0, 0.0, (1.05 * Spire[K][1] - 0.02) * High };
					Corner[K] = Put(*Boughs, P, Way(Face * 0.15 + Soft(P) * 0.85), Colour(P));
					Boughs->Uvs.push_back(static_cast<float>(0.25 * (Place % 4 + (S % 2 ? 1.0 - Spire[K][0] : Spire[K][0]))));
					Boughs->Uvs.push_back(static_cast<float>(0.125 * (Place / 4 + 1.0 - Spire[K][1])));
				}
				Three(*Boughs, Corner[0], Corner[1], Corner[2]);
				Three(*Boughs, Corner[0], Corner[2], Corner[3]);
			}
			// Its trunk, a spike of three faces: as thick as its own, in its own paint darkened by the crown's shade.
			const Mesh& Wood = Of.Crown;
			double Bark[3] = {}, Thick = 0.0, Low = 0.0;
			for (size_t K = 0; K < Wood.Points(); ++K)
			{
				const double By = 0.7 / static_cast<double>(Wood.Points());
				Bark[0] += By * Straight(Wood.Colours[K].R / 255.0);
				Bark[1] += By * Straight(Wood.Colours[K].G / 255.0);
				Bark[2] += By * Straight(Wood.Colours[K].B / 255.0);
				if (Wood.Positions[3 * K + 2] >= 0.5f) continue;
				Thick += std::hypot(Wood.Positions[3 * K], Wood.Positions[3 * K + 1]);
				Low += 1.0;
			}
			Thick = std::max(0.18, Thick / std::max(1.0, Low));
			const Paint Dark{ Coded(Bark[0]), Coded(Bark[1]), Coded(Bark[2]) };
			for (int S = 0; S < 3; ++S)
			{
				const double A = 2.0 * TreePi * S / 3.0;
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				Put(Out, Side * Thick, Side, Dark);
			}
			Put(Out, Head + Vec{ 0.0, 0.0, 0.5 * High }, Vec{ 0.0, 0.0, 1.0 }, Dark);
			for (uint32_t S = 0; S < 3; ++S) Three(Out, S, (S + 1) % 3, 3);
			return Out;
		}
		if (Palms > 0.5 * All)
		{
			// (a palm: its leaves one by one, a star that hangs)
			for (int S = 0; S < 8; ++S)
			{
				const double A = 2.0 * TreePi * (S + R.Range(-0.25, 0.25)) / 8.0, Far = Broadest * R.Range(1.1, 1.35);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				Blade(Head + Vec{ 0.0, 0.0, 0.8 * High }, Head + Side * (0.4 * Far) + Vec{ 0.0, 0.0, 0.88 * High }, Head + Side * Far + Vec{ 0.0, 0.0, (S % 2 ? 0.1 : 0.6) * High }, Vec{ -Side.Y, Side.X, 0.0 } * (0.2 * Far), Way(Side * 0.5 + Vec{ 0.0, 0.0, 1.0 }), Tone(S % 2, R.Range(0.85, 1.2)));
			}
		}
		else if (Bared > 0.5 * All)
		{
			// (a tree without its leaves: sprays of twigs all round, with the light between them)
			constexpr int Sprays = 11;
			for (int S = 0; S < Sprays; ++S)
			{
				const double A = 2.0 * TreePi * (S * 0.382 + R.Range(-0.05, 0.05)), Rise = -0.25 + 1.2 * (S + 0.5) / Sprays, Flat = std::sqrt(std::max(0.0, 1.0 - Rise * Rise)), Far = R.Range(0.9, 1.12);
				const Vec Side{ std::cos(A), std::sin(A), 0.0 }, Mid = Head + Vec{ 0.0, 0.0, 0.42 * High }, To = Side * (Flat * Broadest * Far) + Vec{ 0.0, 0.0, Rise * 0.58 * High * Far };
				Blade(Mid - Vec{ 0.0, 0.0, 0.2 * High }, Mid + To * 0.7, Mid + To, Vec{ -Side.Y, Side.X, 0.0 } * (0.24 * Broadest), Way(Side * Flat + Vec{ 0.0, 0.0, 0.5 + 0.5 * Rise }), Tone(Rise > 0.3 ? 2 : 1, R.Range(0.85, 1.15)));
			}
		}
		else
		{
			// Three uneven rings and a tip a little to one side: clumps of leaves, no cut stone.
			constexpr int Sides = 5, Rings = 3;
			constexpr double Up[Rings] = { 0.06, 0.46, 0.82 }, Turned[Rings] = { 0.05, 0.4, 0.75 }, Lit[Rings] = { 0.62, 0.92, 1.18 };
			const bool bCone = Wide[2] < 0.62 * Wide[0]; // (a fir: broadest at its foot)
			const double Reach[Rings] = { bCone ? 1.0 : 0.72, bCone ? 0.85 : 1.08, bCone ? 0.5 : 0.8 };
			uint32_t Ring[Rings][Sides];
			for (int K = 0; K < Rings; ++K)
				for (int S = 0; S < Sides; ++S)
				{
					const double A = 2.0 * TreePi * (S + 0.5 * K + R.Range(-0.14, 0.14)) / Sides, Far = Wide[K] * Reach[K] * R.Range(0.84, 1.16);
					const Vec Side{ std::cos(A), std::sin(A), 0.0 };
					Ring[K][S] = Put(Out, Head + Side * Far + Vec{ 0.0, 0.0, (Up[K] + R.Range(-0.06, 0.06)) * High }, Way(Side + Vec{ 0.0, 0.0, Turned[K] }), Tone(K, Lit[K] * R.Range(0.8, 1.2)));
				}
			const uint32_t Tip = Put(Out, Head + Vec{ R.Range(-0.2, 0.2) * Wide[2], R.Range(-0.2, 0.2) * Wide[2], High }, Vec{ 0.0, 0.0, 1.0 }, Tone(2, 1.25));
			for (int S = 0; S < Sides; ++S)
			{
				const int N = (S + 1) % Sides;
				for (int K = 0; K + 1 < Rings; ++K)
				{
					Three(Out, Ring[K][S], Ring[K][N], Ring[K + 1][S]);
					Three(Out, Ring[K][N], Ring[K + 1][N], Ring[K + 1][S]);
				}
				Three(Out, Ring[Rings - 1][S], Ring[Rings - 1][N], Tip);
			}
		}
		if (Foot > 0.35 * Top)
		{
			// (its trunk, broad enough to be seen from there at all)
			const Paint Bark{ 104.0, 96.0, 82.0 };
			uint32_t Low[3], High3[3];
			for (int S = 0; S < 3; ++S)
			{
				const double A = 2.0 * TreePi * S / 3.0;
				const Vec Side{ std::cos(A), std::sin(A), 0.0 };
				Low[S] = Put(Out, Side * 0.2, Side, Bark);
				High3[S] = Put(Out, Axis + Side * 0.14 + Vec{ 0.0, 0.0, Foot + 0.15 * High }, Side, Bark);
			}
			for (int S = 0; S < 3; ++S)
			{
				const int N = (S + 1) % 3;
				Three(Out, Low[S], Low[N], High3[S]);
				Three(Out, Low[N], High3[N], High3[S]);
			}
		}
		return Out;
	}
}
