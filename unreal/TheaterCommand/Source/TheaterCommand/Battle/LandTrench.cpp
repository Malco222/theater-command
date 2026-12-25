#include "Battle/LandTrench.h"

#include "Battle/LandCrater.h"

#include <algorithm>
#include <cmath>

namespace LandTrench
{
	using LandField::Mesh;
	using LandField::Rgb8;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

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
		uint64_t Hash(uint64_t A, uint64_t B) { return Mix(A * 0x9E3779B97F4A7C15ull ^ Mix(B + 0x632BE59BD9B4E019ull)); }
		double Unit(uint64_t H) { return static_cast<double>(H >> 11) / 9007199254740992.0; }

		struct Rng
		{
			uint64_t State;
			explicit Rng(uint64_t Seed) : State(Mix(Seed + 0x7E9C4ull)) {}
			double Next()
			{
				State += 0x9E3779B97F4A7C15ull;
				return Unit(Mix(State));
			}
			double Range(double Lo, double Hi) { return Lo + (Hi - Lo) * Next(); }
		};

		double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		double Sq2(double A) { return A * A; }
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

		// ------------------------------------------------------------------ geometry

		Pt operator+(Pt A, Pt B) { return { A.X + B.X, A.Y + B.Y }; }
		Pt operator-(Pt A, Pt B) { return { A.X - B.X, A.Y - B.Y }; }
		Pt operator*(Pt A, double S) { return { A.X * S, A.Y * S }; }
		double Dot(Pt A, Pt B) { return A.X * B.X + A.Y * B.Y; }
		double Len(Pt A) { return std::sqrt(Dot(A, A)); }
		Pt Unit2(Pt A)
		{
			const double L = Len(A);
			return L > 1e-12 ? A * (1.0 / L) : Pt{ 1.0, 0.0 };
		}
		/** Square to a way, to its left. */
		Pt Left(Pt A) { return { -A.Y, A.X }; }
		Pt Mid(Pt A, Pt B, double T) { return { Lerp(A.X, B.X, T), Lerp(A.Y, B.Y, T) }; }

		struct V3
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
		};
		V3 operator+(V3 A, V3 B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		V3 operator-(V3 A, V3 B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		V3 operator*(V3 A, double S) { return { A.X * S, A.Y * S, A.Z * S }; }
		double Dot3(V3 A, V3 B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		V3 Cross(V3 A, V3 B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		V3 Unit3(V3 A)
		{
			const double L = std::sqrt(Dot3(A, A));
			return L > 1e-12 ? A * (1.0 / L) : V3{ 0.0, 0.0, 1.0 };
		}

		// ------------------------------------------------------------------ colours and meshes

		Tone Mixed(const Tone& A, const Tone& B, double T)
		{
			T = std::clamp(T, 0.0, 1.0);
			return { Lerp(A.R, B.R, T), Lerp(A.G, B.G, T), Lerp(A.B, B.B, T) };
		}
		Tone Scaled(const Tone& A, double S) { return { A.R * S, A.G * S, A.B * S }; }
		Rgb8 Byte(const Tone& C)
		{
			const auto Of = [](double V) { return static_cast<uint8_t>(std::clamp(std::lround(V), 0l, 255l)); };
			return { Of(C.R), Of(C.G), Of(C.B) };
		}

		uint32_t Put(Mesh& M, const V3& P, const V3& N, const Tone& C)
		{
			for (const double V : { P.X, P.Y, P.Z }) M.Positions.push_back(static_cast<float>(V));
			for (const double V : { N.X, N.Y, N.Z }) M.Normals.push_back(static_cast<float>(V));
			M.Colours.push_back(Byte(C));
			return static_cast<uint32_t>(M.Colours.size() - 1);
		}
		void Tri(Mesh& M, uint32_t A, uint32_t B, uint32_t C)
		{
			M.Triangles.push_back(A);
			M.Triangles.push_back(B);
			M.Triangles.push_back(C);
		}
		/** What the points laid in its time are made of (LandField's Stuff, for the walls' surface, "wallwork"). */
		struct MadeOf
		{
			Mesh& M;
			const size_t First;
			const uint8_t Of;
			MadeOf(Mesh& InMesh, LandField::Stuff InOf) : M(InMesh), First(InMesh.Points()), Of(static_cast<uint8_t>(InOf)) {}
			~MadeOf()
			{
				M.Marks.resize(First, static_cast<uint8_t>(LandField::OfNone));
				M.Marks.resize(M.Points(), Of);
			}
			MadeOf(const MadeOf&) = delete;
			MadeOf& operator=(const MadeOf&) = delete;
		};
		/** A flat quad, its corners in order round it, turned to face Toward. */
		void Quad(Mesh& M, V3 A, V3 B, V3 C, V3 D, const Tone& T, const V3& Toward)
		{
			V3 N = Cross(B - A, C - A);
			if (Dot3(N, N) < 1e-14) return;
			N = Unit3(N);
			if (Dot3(N, Toward) < 0.0)
			{
				std::swap(B, D);
				N = N * -1.0;
			}
			const uint32_t I = Put(M, A, N, T);
			Put(M, B, N, T);
			Put(M, C, N, T);
			Put(M, D, N, T);
			Tri(M, I, I + 1, I + 2);
			Tri(M, I, I + 2, I + 3);
		}
		/** A plank or a beam: its middle and three half extents, all six sides. */
		void Beam(Mesh& M, const V3& O, const V3& AX, const V3& AY, const V3& AZ, const Tone& T)
		{
			const MadeOf Wood(M, LandField::OfWood);
			for (const double S : { -1.0, 1.0 })
			{
				const V3 X = AX * S, Y = AY * S, Z = AZ * S;
				Quad(M, O + X - AY - AZ, O + X + AY - AZ, O + X + AY + AZ, O + X - AY + AZ, T, X);
				Quad(M, O + Y - AX - AZ, O + Y + AX - AZ, O + Y + AX + AZ, O + Y - AX + AZ, T, Y);
				Quad(M, O + Z - AX - AY, O + Z + AX - AY, O + Z + AX + AY, O + Z - AX + AY, T, Z);
			}
		}
		/** A log or a stake: round, from A to B, its two ends closed and paler (the sawn wood). */
		void Log(Mesh& M, const V3& A, const V3& B, double R, const Tone& T, const Tone& End)
		{
			const MadeOf Wood(M, LandField::OfWood);
			constexpr int Sides = 7;
			const V3 U = Unit3(B - A), Side = Unit3(Cross(U, std::fabs(U.Z) > 0.9 ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 0.0, 1.0 })), Up = Cross(Side, U);
			uint32_t Ring[2] = {}, Cap[2] = {};
			for (int E = 0; E < 2; ++E)
			{
				const V3 O = E ? B : A;
				Ring[E] = static_cast<uint32_t>(M.Points());
				for (int K = 0; K < Sides; ++K)
				{
					const double W = 2.0 * Pi * K / Sides;
					const V3 N = Side * std::cos(W) + Up * std::sin(W);
					Put(M, O + N * R, N, Scaled(T, 0.88 + 0.12 * N.Z));
				}
				Cap[E] = static_cast<uint32_t>(M.Points());
				for (int K = 0; K < Sides; ++K)
				{
					const double W = 2.0 * Pi * K / Sides;
					Put(M, O + (Side * std::cos(W) + Up * std::sin(W)) * R, U * (E ? 1.0 : -1.0), End);
				}
			}
			for (uint32_t K = 0; K < Sides; ++K)
			{
				const uint32_t N = (K + 1) % Sides;
				Tri(M, Ring[0] + K, Ring[1] + K, Ring[1] + N);
				Tri(M, Ring[0] + K, Ring[1] + N, Ring[0] + N);
				if (K >= 1 && K + 1 < Sides)
				{
					Tri(M, Cap[0], Cap[0] + K, Cap[0] + K + 1);
					Tri(M, Cap[1], Cap[1] + K + 1, Cap[1] + K);
				}
			}
		}
		/** A pole laid against a wall: only its near half, from A to B, facing Toward; its ends closed. */
		void Pole(Mesh& M, const V3& A, const V3& B, double R, V3 Toward, const Tone& T, const Tone& End)
		{
			const MadeOf Wood(M, LandField::OfWood);
			constexpr int Sides = 4;
			const V3 U = Unit3(B - A);
			Toward = Unit3(Toward - U * Dot3(Toward, U));
			const V3 Up = Cross(Toward, U);
			uint32_t Ring[2] = {}, Cap[2] = {};
			for (int E = 0; E < 2; ++E)
			{
				const V3 O = E ? B : A;
				Ring[E] = static_cast<uint32_t>(M.Points());
				for (int K = 0; K < Sides; ++K)
				{
					const double W = (-0.5 + static_cast<double>(K) / (Sides - 1)) * 0.94 * Pi;
					const V3 N = Toward * std::cos(W) + Up * std::sin(W);
					Put(M, O + N * R, N, Scaled(T, 0.80 + 0.20 * std::fabs(std::cos(W))));
				}
				Cap[E] = static_cast<uint32_t>(M.Points());
				for (int K = 0; K < Sides; ++K)
				{
					const double W = (-0.5 + static_cast<double>(K) / (Sides - 1)) * 0.94 * Pi;
					Put(M, O + (Toward * std::cos(W) + Up * std::sin(W)) * R, U * (E ? 1.0 : -1.0), End);
				}
			}
			for (uint32_t K = 0; K + 1 < Sides; ++K)
			{
				Tri(M, Ring[0] + K, Ring[1] + K, Ring[1] + K + 1);
				Tri(M, Ring[0] + K, Ring[1] + K + 1, Ring[0] + K + 1);
			}
			for (uint32_t K = 1; K + 1 < Sides; ++K)
			{
				Tri(M, Cap[0], Cap[0] + K, Cap[0] + K + 1);
				Tri(M, Cap[1], Cap[1] + K + 1, Cap[1] + K);
			}
		}
		/**
		 * A filled sandbag lying along U: a pillow of coarse cloth, flat and wide below, round over its top. Its two ends are
		 * sewn or tied: pressed flat to a seam whose corners stand out like ears. Its middle sinks into what lies under it, and
		 * the sand has slid to one side or been beaten flat with a spade, each bag's its own way.
		 */
		void Bag(Mesh& M, const V3& O, const V3& U, const V3& Up, double Long, double Wide, double High, const Tone& T, uint64_t Key)
		{
			const MadeOf Cloth(M, LandField::OfSacking);
			constexpr int Round = 10, Rows = 7;
			static constexpr double At[Rows] = { -1.0, -0.92, -0.62, 0.0, 0.62, 0.92, 1.0 };
			static constexpr double Broad[Rows] = { 0.84, 0.92, 1.02, 1.04, 1.02, 0.92, 0.84 }, Tall[Rows] = { 0.09, 0.56, 0.96, 1.0, 0.96, 0.56, 0.09 };
			const V3 Side = Unit3(Cross(Up, U));
			const auto Odd = [Key](uint64_t K) { return Unit(Hash(Key, K)) - 0.5; };
			const double Sag = 0.16 + 0.16 * Odd(901), Slid = 0.30 * Odd(902), Beaten = 0.26 * Odd(903);
			V3 P[Rows][Round];
			for (int R = 0; R < Rows; ++R)
			{
				const double Way = At[R], Middle = 1.0 - Way * Way;
				for (int K = 0; K < Round; ++K)
				{
					const double W = 2.0 * Pi * K / Round, C = std::cos(W), S = std::sin(W);
					const double Px = std::copysign(std::pow(std::fabs(C), 0.75), C), Pz = S > 0.0 ? std::pow(S, 0.85) : -0.86 * std::pow(-S, 0.45);
					const double Lump = 1.0 + 0.10 * Odd(static_cast<uint64_t>(R * 16 + K)) * (0.4 + 0.6 * Tall[R]);
					// (the ears: the seam's two corners reach out past its middle)
					const double Ear = (R == 0 || R == Rows - 1) ? 0.028 * std::pow(std::fabs(Px), 3.0) - 0.012 : 0.0;
					const double Full = Tall[R] * (1.0 + Slid * Way + (S > 0.0 ? Beaten * Px : 0.0));
					P[R][K] = O + U * (Way * 0.5 * Long + std::copysign(Ear, Way)) + Side * (Px * 0.5 * Wide * Broad[R] * Lump) + Up * (0.5 * High * (Pz * Full * Lump - Sag * Middle - 0.30 * (1.0 - Tall[R])));
				}
			}
			const uint32_t First = static_cast<uint32_t>(M.Points());
			for (int R = 0; R < Rows; ++R)
			{
				for (int K = 0; K < Round; ++K)
				{
					const V3 Over = P[std::min(R + 1, Rows - 1)][K] - P[std::max(R - 1, 0)][K], Round2 = P[R][(K + 1) % Round] - P[R][(K + Round - 1) % Round];
					V3 N = Unit3(Cross(Over, Round2));
					if (Dot3(N, P[R][K] - (O - Up * (0.15 * High))) < 0.0) N = N * -1.0;
					if (R == 0 || R == Rows - 1) N = Unit3(N + U * (R == 0 ? -0.9 : 0.9));
					// (what it lies on and what lies beside it take the light from its foot and its ends)
					const double Lit = (0.58 + 0.42 * Smooth(-0.9, 0.4, Dot3(N, Up))) * (R == 0 || R == Rows - 1 ? 0.58 : R == 1 || R == Rows - 2 ? 0.86 : 1.0);
					Put(M, P[R][K], N, Scaled(T, Lit * (1.0 + 0.10 * Odd(static_cast<uint64_t>(400 + R * 16 + K)))));
				}
			}
			for (uint32_t R = 0; R + 1 < Rows; ++R)
			{
				for (uint32_t K = 0; K < Round; ++K)
				{
					const uint32_t A = First + R * Round + K, B = First + R * Round + (K + 1) % Round;
					Tri(M, A, B, B + Round);
					Tri(M, A, B + Round, A + Round);
				}
			}
			for (uint32_t K = 1; K + 1 < Round; ++K)
			{
				Tri(M, First, First + K + 1, First + K);
				const uint32_t Last = First + (Rows - 1) * Round;
				Tri(M, Last, Last + K, Last + K + 1);
			}
		}

		/**
		 * The same bag for the eye from 300 m on, where it is two or three points long: a block of eight corners a little
		 * smaller than the round bag about it, so it covers as much of the picture, in the cloth's own light above and below.
		 */
		void BagPlain(Mesh& M, const V3& O, const V3& U, const V3& Up, double Long, double Wide, double High, const Tone& T)
		{
			const MadeOf Cloth(M, LandField::OfSacking);
			const V3 Side = Unit3(Cross(Up, U)), Middle = O - Up * (0.05 * High);
			const V3 A = U * (0.5 * 0.90 * Long), B = Side * (0.5 * 0.93 * Wide), C = Up * (0.5 * 0.93 * High);
			const uint32_t First = static_cast<uint32_t>(M.Points());
			for (int K = 0; K < 8; ++K)
			{
				const V3 Way = A * ((K & 1) != 0 ? 1.0 : -1.0) + B * ((K & 2) != 0 ? 1.0 : -1.0) + C * ((K & 4) != 0 ? 1.0 : -1.0);
				// (its broad top looks up, its foot out to the sides)
				const V3 Faces = Unit3(Unit3(Way) + Up * ((K & 4) != 0 ? 1.1 : -0.1));
				Put(M, Middle + Way, Faces, Scaled(T, (K & 4) != 0 ? 0.97 : 0.68));
			}
			static constexpr uint32_t Sides[6][4] = { { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 } };
			for (const auto& S : Sides)
			{
				Tri(M, First + S[0], First + S[1], First + S[2]);
				Tri(M, First + S[0], First + S[2], First + S[3]);
			}
		}

		// ------------------------------------------------------------------ the shape across a trench

		/** How far in from its edge a wall's foot stands. */
		constexpr double Batter = 0.19;
		/** How close up to the front wall's foot a man stands, metres. */
		constexpr double Close = 0.26;
		/** The rings of points along a trench, metres out from its edge: its bank's, from the outermost to the edge. */
		constexpr double BankRings[] = { Works::Reach, 2.3, 1.65, 1.15, 0.75, 0.38, 0.0 };
		constexpr int NBank = 7;
		/** Its wall's, as shares of the way down. */
		constexpr double WallRings[] = { 0.0, 0.16, 0.38, 0.64, 1.0 };
		constexpr int NWall = 5;

		constexpr double SquareSize = 8.0;
		int64_t SquareOf(double X, double Y)
		{
			return static_cast<int64_t>(std::floor(X / SquareSize)) * 1000003 + static_cast<int64_t>(std::floor(Y / SquareSize));
		}

		double SegDist(Pt P, Pt A, Pt B, Pt& Nearest)
		{
			const Pt D = B - A;
			const double LL = Dot(D, D), T = LL > 1e-12 ? std::clamp(Dot(P - A, D) / LL, 0.0, 1.0) : 0.0;
			Nearest = A + D * T;
			return Len(P - Nearest);
		}

		/** The free stretches of a line, Least metres long or more, and whether each keeps the line's own first and last
		 * point. A stub of a leg at a cut end is left out, so no trench ends in a hook. */
		struct Piece
		{
			std::vector<Pt> Points;
			bool bFirst = false, bLast = false;
		};
		std::vector<Piece> FreeOf(const std::vector<Pt>& Line, double Least, const std::function<bool(Pt)>& Free)
		{
			constexpr double Step = 0.5, Stub = 2.4;
			std::vector<Piece> Out;
			Piece Now;
			const auto End = [&](bool bWhole)
			{
				Now.bLast = bWhole;
				std::vector<Pt>& P = Now.Points;
				if (!Now.bFirst && P.size() > 2 && Len(P[1] - P[0]) < Stub) P.erase(P.begin());
				if (!bWhole && P.size() > 2 && Len(P[P.size() - 1] - P[P.size() - 2]) < Stub) P.pop_back();
				double Long = 0.0;
				for (size_t K = 1; K < P.size(); ++K) Long += Len(P[K] - P[K - 1]);
				if (P.size() >= 2 && Long >= Least) Out.push_back(Now);
				Now = Piece();
			};
			for (size_t K = 0; K + 1 < Line.size(); ++K)
			{
				const int N = std::max(1, static_cast<int>(std::ceil(Len(Line[K + 1] - Line[K]) / Step)));
				for (int I = K == 0 ? 0 : 1; I <= N; ++I)
				{
					const Pt P = Mid(Line[K], Line[K + 1], static_cast<double>(I) / N);
					if (!Free(P))
					{
						if (!Now.Points.empty()) End(false);
						continue;
					}
					if (Now.Points.empty())
					{
						Now.bFirst = K == 0 && I == 0;
						Now.Points.push_back(P);
						if (I < N) Now.Points.push_back(P);
						continue;
					}
					// (the last point runs on along its leg; at the leg's end it stays, and a new one sets out from it)
					Now.Points.back() = P;
					if (I == N && K + 2 < Line.size()) Now.Points.push_back(P);
				}
			}
			if (!Now.Points.empty())
			{
				if (Now.Points.size() > 2 && Len(Now.Points.back() - Now.Points[Now.Points.size() - 2]) < 1e-9) Now.Points.pop_back();
				End(true);
			}
			// (a leg that ended where the next was not free leaves its point twice)
			for (Piece& P : Out)
				for (size_t K = P.Points.size(); K-- > 1;)
					if (Len(P.Points[K] - P.Points[K - 1]) < 1e-6) P.Points.erase(P.Points.begin() + static_cast<std::ptrdiff_t>(K));
			return Out;
		}

		/** Whether a line never turns back on itself sharper than a man could dig it. */
		bool Diggable(const std::vector<Pt>& L)
		{
			for (size_t K = 1; K + 1 < L.size(); ++K)
			{
				const Pt A = L[K] - L[K - 1], B = L[K + 1] - L[K];
				if (Len(A) < 2.2 || Len(B) < 2.2 || Dot(Unit2(A), Unit2(B)) < 0.2) return false;
			}
			return true;
		}
	}

	// ====================================================================== where they run

	void Works::Lay(const std::vector<Site>& Sites, uint64_t InSeed, const std::function<bool(double X, double Y, double Want)>& Room)
	{
		Runs_.clear();
		FrontOf.clear();
		Nests_.clear();
		Segs.clear();
		Squares.clear();
		Seed = InSeed;
		const auto Clear = [this](Pt P)
		{
			double Least = 1e9;
			for (const Run& R : Runs_)
				for (size_t K = 0; K + 1 < R.Points.size(); ++K)
				{
					Pt N;
					Least = std::min(Least, SegDist(P, R.Points[K], R.Points[K + 1], N) - R.Half);
				}
			return Least;
		};
		for (const Site& S : Sites)
		{
			Rng R(Hash(Hash(Seed, static_cast<uint64_t>(std::llround(S.X0 * 4.0))), static_cast<uint64_t>(std::llround(S.Y * 4.0))));
			const double F = S.Front;
			const uint64_t Bend = Hash(Seed, 0x7E1);
			const auto Free = [&Room](double Want) { return [&Room, Want](Pt P) { return Room(P.X, P.Y, Want); }; };
			const auto Dig = [this, F](Run&& One)
			{
				One.Key = Hash(Seed, 0xD16 + Runs_.size());
				Runs_.push_back(std::move(One));
				FrontOf.push_back(F);
			};
			/** A line that turns aside every 7 to 11 m, first one way and then the other, about B metres before the middle. */
			const auto Zigzag = [&](double X0, double X1, double B, double Lo, double Hi)
			{
				std::vector<Pt> L;
				double Side = R.Next() < 0.5 ? 1.0 : -1.0;
				for (double X = X0; X <= X1; X += R.Range(7.0, 11.0))
				{
					L.push_back({ X, S.Y + F * (B + 2.4 * Noise(X / 60.0, B, Bend) + Side * R.Range(Lo, Hi)) });
					Side = -Side;
				}
				return L;
			};
			/** The middle of the leg nearest X among the runs of a kind from From on, and the way out of it, square, to the front or the rear. */
			const auto LegAt = [&](size_t From, Kind Of, double X, double Way, Pt& At, Pt& Out)
			{
				double Best = 12.0;
				for (size_t I = From; I < Runs_.size(); ++I)
					for (size_t K = 0; Runs_[I].What == Of && K + 1 < Runs_[I].Points.size(); ++K)
					{
						const Pt A = Runs_[I].Points[K], B = Runs_[I].Points[K + 1];
						if (Len(B - A) < 5.5 || std::fabs(Unit2(B - A).X) < 0.75) continue;
						const Pt M = Mid(A, B, 0.5);
						if (std::fabs(M.X - X) >= Best) continue;
						Best = std::fabs(M.X - X);
						At = M;
						Out = Left(Unit2(B - A));
						if (Out.Y * F * Way < 0.0) Out = Out * -1.0;
					}
				return Best < 12.0;
			};
			/** From a place in a leg back to a point behind it: square out of the leg, then a turn either way. */
			const auto Back = [&](Pt At, Pt Out, Pt To)
			{
				const Pt First = At + Out * 4.2, D = To - First;
				std::vector<Pt> L{ At, First };
				if (Len(D) > 9.0) L.push_back(Mid(First, To, 0.5) + Left(Unit2(D)) * (R.Next() < 0.5 ? 1.7 : -1.7));
				return L;
			};

			// The front line, all along the works.
			const size_t Fires = Runs_.size();
			for (Piece& P : FreeOf(Zigzag(S.X0 + R.Range(3.0, 7.0), S.X1 - 3.0, 11.5, 1.5, 2.3), 9.0, Free(2.6)))
			{
				Run One;
				One.What = Kind::Fire;
				One.Points = std::move(P.Points);
				Dig(std::move(One));
			}
			// Behind each block's part of it a second line, a crawl trench at either end of it to the front, one to the rear.
			const int Blocks = std::max(1, static_cast<int>(std::lround((S.X1 - S.X0) / 175.0)));
			for (int B = 0; B < Blocks; ++B)
			{
				const double Wide = (S.X1 - S.X0) / Blocks, X = S.X0 + (B + 0.5) * Wide + R.Range(-8.0, 8.0), Half = std::min(0.5 * Wide - 12.0, R.Range(30.0, 40.0));
				if (Half < 9.0) continue;
				// (tried again and again until it opens into the front line at both its ends, or as many as it can)
				std::vector<Pt> Line;
				bool bJoin[2] = { false, false };
				for (int Try = 0, Best = -1; Try < 12 && Best < 2; ++Try)
				{
					std::vector<Pt> Whole = Zigzag(X - Half, X + Half, -12.5, 1.2, 1.9);
					bool bNow[2] = { false, false };
					if (Whole.size() < 2) continue;
					Pt At, Out;
					if (LegAt(Fires, Kind::Fire, Whole.front().X - R.Range(1.0, 7.0), -1.0, At, Out))
					{
						std::vector<Pt> L = Back(At, Out, Whole.front());
						L.insert(L.end(), Whole.begin(), Whole.end());
						if (Diggable(L))
						{
							Whole = std::move(L);
							bNow[0] = true;
						}
					}
					if (LegAt(Fires, Kind::Fire, Whole.back().X + R.Range(1.0, 7.0), -1.0, At, Out))
					{
						const std::vector<Pt> L = Back(At, Out, Whole.back());
						std::vector<Pt> Long = Whole;
						Long.insert(Long.end(), L.rbegin(), L.rend());
						if (Diggable(Long))
						{
							Whole = std::move(Long);
							bNow[1] = true;
						}
					}
					const int Joins = (bNow[0] ? 1 : 0) + (bNow[1] ? 1 : 0);
					if (Joins <= Best) continue;
					Best = Joins;
					Line = std::move(Whole);
					bJoin[0] = bNow[0];
					bJoin[1] = bNow[1];
				}
				const size_t Seconds = Runs_.size();
				for (Piece& P : FreeOf(Line, 7.0, Free(2.6)))
				{
					Run One;
					One.What = Kind::Support;
					One.Half = 0.56;
					One.Bank = 0.25;
					One.bJoinA = P.bFirst && bJoin[0];
					One.bJoinB = P.bLast && bJoin[1];
					One.Points = std::move(P.Points);
					Dig(std::move(One));
				}
				Pt At, Out;
				if (LegAt(Seconds, Kind::Support, X + R.Range(-10.0, 10.0), -1.0, At, Out))
				{
					const Pt To{ At.X + R.Range(-7.0, 7.0), S.Y - F * std::min(S.Behind - 6.0, R.Range(30.0, 38.0)) };
					std::vector<Pt> Line2 = Back(At, Out, To);
					Line2.push_back(To);
					if (Diggable(Line2))
						for (Piece& P : FreeOf(Line2, 7.0, Free(2.6)))
						{
							if (!P.bFirst) continue;
							Run One;
							One.What = Kind::Way;
							One.Half = 0.56;
							One.Bank = One.Back = 0.2;
							One.bJoinA = true;
							One.Points = std::move(P.Points);
							Dig(std::move(One));
						}
				}
				// Two or three machine guns out before the front line, one toward either wing.
				for (const double Share : { -0.36, 0.02, 0.36 })
				{
					if (Share == 0.02 && R.Next() < 0.4) continue;
					if (!LegAt(Fires, Kind::Fire, X + Share * Wide + R.Range(-6.0, 6.0), 1.0, At, Out)) continue;
					const Pt C = At + Out * 5.4;
					if (!Room(C.X, C.Y, 3.2) || Clear(C) < 3.8) continue;
					Run One;
					One.What = Kind::Post;
					One.Half = 0.95;
					One.Bank = 0.34;
					One.Back = 0.12;
					One.Points = { C - Left(Out) * 0.3, C + Left(Out) * 0.3 };
					Dig(std::move(One));
					// (its crew go out to it by a short trench of their own)
					Run Sap;
					Sap.What = Kind::Way;
					Sap.Half = 0.5;
					Sap.Bank = Sap.Back = 0.2;
					Sap.bJoinA = Sap.bJoinB = true;
					Sap.Points = { At, C };
					Dig(std::move(Sap));
				}
				// And rifle pits, two men in each: between the lines most, a few on the second line's far side.
				int Pits = 0;
				for (int Try = 0; Try < 60 && Pits < 9; ++Try)
				{
					const Pt C{ X + R.Range(-0.47, 0.47) * Wide, S.Y + F * (R.Next() < 0.72 ? R.Range(-6.5, 5.5) : R.Range(-24.0, -18.0)) };
					if (Clear(C) < 4.2 || !Room(C.X, C.Y, 2.4)) continue;
					const double Turn = R.Range(-0.4, 0.4);
					const Pt U{ std::cos(Turn), std::sin(Turn) };
					Run One;
					One.What = Kind::Pit;
					One.Half = 0.46;
					One.Deep = 1.0;
					One.Bank = 0.26;
					One.Back = 0.1;
					One.Points = { C - U * 0.5, C + U * 0.5 };
					Dig(std::move(One));
					++Pits;
				}
			}
		}
		// (each corner dug round by the men who go along it: no knife's edge)
		for (Run& R : Runs_)
		{
			if (R.Points.size() < 3) continue;
			std::vector<Pt> Round{ R.Points.front() };
			for (size_t K = 1; K + 1 < R.Points.size(); ++K)
			{
				const Pt P = R.Points[K], A = P - R.Points[K - 1], B = R.Points[K + 1] - P;
				const double Cut = std::min({ 0.9, 0.35 * Len(A), 0.35 * Len(B) });
				const Pt In = P - Unit2(A) * Cut, Out = P + Unit2(B) * Cut;
				Round.push_back(In);
				Round.push_back(Mid(Mid(In, Out, 0.5), P, 0.5));
				Round.push_back(Out);
			}
			Round.push_back(R.Points.back());
			R.Points = std::move(Round);
		}
		File();
		Open();
	}

	/** Where the machine guns fire from: the front of each pit of theirs, and a place every 15 to 24 m of the front line, well
	 * inside its leg, away from the ways in and with no other trench before it. */
	void Works::Open()
	{
		std::vector<Pt> Mouths;
		for (const Run& R : Runs_)
		{
			if (R.bJoinA) Mouths.push_back(R.Points.front());
			if (R.bJoinB) Mouths.push_back(R.Points.back());
		}
		std::vector<Nest> Found;
		std::vector<bool> Had(Runs_.size(), false);
		for (const Slot& S : Slots())
		{
			const size_t K = static_cast<size_t>(S.Run);
			const Run& R = Runs_[K];
			if (R.What != Kind::Post && R.What != Kind::Fire) continue;
			Nest N;
			N.Out = { -std::sin(S.Along), std::cos(S.Along) };
			if (N.Out.Y * FrontOf[K] < 0.0) N.Out = N.Out * -1.0;
			N.Run = S.Run;
			const Pt Man{ S.X, S.Y };
			N.At = Man + N.Out * (Close + Batter);
			if (R.What == Kind::Post)
			{
				// (the first of a pit's places is the gunner's)
				if (Had[K]) continue;
				Had[K] = true;
				N.Half = 0.42;
				Found.push_back(N);
				continue;
			}
			double End = 1e9, Other = 1e9;
			for (size_t I = 0; I + 1 < R.Points.size(); ++I)
			{
				Pt Q;
				if (std::fabs(Unit2(R.Points[I + 1] - R.Points[I]).X) < 0.7 || SegDist(Man, R.Points[I], R.Points[I + 1], Q) > R.Half) continue;
				End = std::min({ Len(Q - R.Points[I]), Len(Q - R.Points[I + 1]) });
				break;
			}
			for (const Pt& M : Mouths) Other = std::min(Other, Len(M - Man));
			if (End > 1e8 || End < 1.5 || Other < 2.3) continue;
			bool bFree = true;
			for (const double Ahead : { 0.8, 1.6, 2.6 })
			{
				const Pt P = N.At + N.Out * Ahead;
				bFree = bFree && Off(P.X, P.Y) > 0.7 * Ahead;
			}
			const double Apart = 15.0 + 9.0 * Unit(Hash(R.Key, Found.size()));
			for (const Nest& O : Found) bFree = bFree && Len(O.At - N.At) > Apart;
			if (bFree) Found.push_back(N);
		}
		Nests_ = std::move(Found);
	}

	/** How far the bank is scraped away for a gun at a place, 0 to 1. */
	double Works::Bared(double X, double Y) const
	{
		double Most = 0.0;
		for (const Nest& N : Nests_)
		{
			const Pt D = Pt{ X, Y } - N.At;
			const double Ahead = Dot(D, N.Out), Aside = std::fabs(Dot(D, Left(N.Out)));
			if (Ahead < -0.3 || Ahead > Reach + 0.3 || Aside > N.Half + 0.4) continue;
			Most = std::max(Most, Smooth(N.Half + 0.32, N.Half, Aside));
		}
		return Most;
	}

	void Works::File()
	{
		Segs.clear();
		Squares.clear();
		for (size_t K = 0; K < Runs_.size(); ++K)
		{
			const Run& R = Runs_[K];
			for (size_t I = 0; I + 1 < R.Points.size(); ++I)
			{
				const Pt A = R.Points[I], B = R.Points[I + 1];
				const double Pad = R.Half + Trod;
				const int Number = static_cast<int>(Segs.size());
				Segs.push_back({ A, B, static_cast<int>(K) });
				for (double X = std::floor((std::min(A.X, B.X) - Pad) / SquareSize) * SquareSize; X <= std::max(A.X, B.X) + Pad; X += SquareSize)
					for (double Y = std::floor((std::min(A.Y, B.Y) - Pad) / SquareSize) * SquareSize; Y <= std::max(A.Y, B.Y) + Pad; Y += SquareSize)
						Squares[SquareOf(X + 0.5 * SquareSize, Y + 0.5 * SquareSize)].push_back(Number);
			}
		}
	}

	const std::vector<int>* Works::Near(double X, double Y) const
	{
		if (Squares.empty() || !std::isfinite(X) || !std::isfinite(Y)) return nullptr;
		const auto Found = Squares.find(SquareOf(X, Y));
		return Found == Squares.end() ? nullptr : &Found->second;
	}

	// ====================================================================== their shape

	double Works::Off(double X, double Y) const
	{
		double Least = 1e9;
		if (const std::vector<int>* List = Near(X, Y))
			for (const int K : *List)
			{
				const Seg& S = Segs[static_cast<size_t>(K)];
				Pt N;
				Least = std::min(Least, SegDist({ X, Y }, S.A, S.B, N) - Runs_[static_cast<size_t>(S.Run)].Half);
			}
		return Least > Trod ? 1e9 : Least;
	}

	/** Void: metres from the nearest edge. High: how far its earth stands over the field, before its lumps; in a trench,
	 * how deep it is there (under 0). */
	void Works::Mound(double X, double Y, double& Void, double& High) const
	{
		Void = 1e9;
		High = 0.0;
		const std::vector<int>* List = Near(X, Y);
		if (!List) return;
		double Deep = 0.0;
		for (const int K : *List)
		{
			const Seg& S = Segs[static_cast<size_t>(K)];
			const Run& R = Runs_[static_cast<size_t>(S.Run)];
			Pt N;
			const double D = SegDist({ X, Y }, S.A, S.B, N), V = D - R.Half;
			if (V < Void)
			{
				Void = V;
				Deep = R.Deep;
			}
			if (V >= Reach || V < 0.0) continue;
			// (the earth goes out on the enemy's side: there the bank is higher and broader)
			const double Fore = Smooth(-0.55, 0.55, D > 1e-6 ? (Y - N.Y) * FrontOf[static_cast<size_t>(S.Run)] / D : 0.0);
			High = std::max(High, Lerp(R.Back, R.Bank, Fore) * (1.0 - Smooth(0.75, Lerp(2.3, Reach, Fore), V)));
		}
		if (Void < 0.0) High = -Deep * std::min(1.0, -Void / Batter);
		else High *= 0.08 + 0.92 * Smooth(0.0, 0.7, Void);
	}

	double Works::Rise(double X, double Y, bool* bIn) const
	{
		double Void, High;
		Mound(X, Y, Void, High);
		if (bIn) *bIn = Void < 0.0;
		if (High <= 0.0) return High;
		// (shovelled earth: heaped here, thin there, its lumps a hand to a foot across)
		const double Heap = 1.0 + 0.55 * Noise(X / 2.6, Y / 2.6, Seed ^ 0x7E2) + 0.34 * Noise(X / 0.85, Y / 0.85, Seed ^ 0x7E3);
		// (patted down to where a rifle clears it from the floor, and gone before a machine gun)
		constexpr double Clear = 0.28;
		const double Up = High * std::max(0.25, Heap) * (1.0 - 0.95 * Bared(X, Y));
		return Up > Clear ? Clear + 0.2 * (Up - Clear) : Up;
	}

	double Works::Worn(double X, double Y) const
	{
		const double V = Off(X, Y);
		if (V > Trod) return 0.0;
		const double Rag = 2.4 * Noise(X / 5.5, Y / 5.5, Seed ^ 0x7E4) + 1.1 * Noise(X / 2.1, Y / 2.1, Seed ^ 0x7E5);
		return Smooth(7.4, 1.6, V + Rag);
	}

	bool Works::StandsAt(double X, double Y, double& Z, bool& bIn) const
	{
		const double Up = Rise(X, Y, &bIn);
		if (Up == 0.0 && !bIn) return false;
		Z += Up;
		return true;
	}

	std::vector<Slot> Works::Slots() const
	{
		std::vector<Slot> Out;
		for (size_t I = 0; I < Runs_.size(); ++I)
		{
			const Run& R = Runs_[I];
			const double F = FrontOf[I];
			const auto Take = [&](Pt C, Pt U, double Fore)
			{
				Pt N = Left(U);
				if (N.Y * F < 0.0) N = N * -1.0;
				const Pt P = C + N * Fore;
				bool bGun = false;
				for (const Nest& G : Nests_) bGun = bGun || (G.Run == static_cast<int>(I) && Len(G.At - G.Out * (Close + Batter) - P) < 0.01);
				Out.push_back({ P.X, P.Y, R.What, static_cast<int>(I), std::atan2(U.Y, U.X), bGun });
			};
			if (R.What == Kind::Pit)
			{
				const Pt U = Unit2(R.Points[1] - R.Points[0]), C = Mid(R.Points[0], R.Points[1], 0.5);
				Take(C - U * 0.45, U, 0.05);
				Take(C + U * 0.45, U, 0.05);
				continue;
			}
			if (R.What == Kind::Post)
			{
				// (the gunner at the front of it, his number two beside him, a third behind)
				const Pt U = Unit2(R.Points[1] - R.Points[0]), C = Mid(R.Points[0], R.Points[1], 0.5);
				Take(C - U * 0.1, U, R.Half - Batter - Close);
				Take(C + U * 0.62, U, 0.22);
				Take(C - U * 0.6, U, -0.3);
				continue;
			}
			for (size_t K = 0; K + 1 < R.Points.size(); ++K)
			{
				// (a crawl trench runs to the front: nobody fires over its side)
				const Pt A = R.Points[K], B = R.Points[K + 1], U = Unit2(B - A);
				const double L = Len(B - A);
				if (std::fabs(U.X) < 0.7 || L < 2.4) continue;
				const int N = std::max(1, static_cast<int>(std::floor((L - 1.6) / 1.7)));
				for (int J = 0; J <= N; ++J) Take(A + U * (0.8 + (L - 1.6) * J / N), U, std::max(0.0, R.Half - Batter - Close));
			}
		}
		return Out;
	}

	std::vector<std::vector<double>> Works::Cuts() const
	{
		// (a hand wider than the trench: the bank's inner edge lies over the ground's cut edge)
		constexpr double Over = 0.07;
		std::vector<std::vector<double>> Out;
		const auto Keep = [&Out](const std::vector<Pt>& P)
		{
			std::vector<double> Flat;
			for (const Pt& One : P)
			{
				Flat.push_back(One.X);
				Flat.push_back(One.Y);
			}
			Out.push_back(std::move(Flat));
		};
		for (const Run& R : Runs_)
		{
			const double W = R.Half + Over;
			const size_t N = R.Points.size();
			const auto Mitre = [&R, N](size_t K)
			{
				const Pt Before = Unit2(K > 0 ? R.Points[K] - R.Points[K - 1] : R.Points[1] - R.Points[0]), After = K + 1 < N ? Unit2(R.Points[K + 1] - R.Points[K]) : Before;
				const Pt M = Unit2(Left(Before) + Left(After));
				return M * (1.0 / std::max(0.5, Dot(M, Left(Before))));
			};
			for (size_t K = 0; K + 1 < N; ++K)
			{
				const Pt A = R.Points[K], B = R.Points[K + 1], MA = Mitre(K) * W, MB = Mitre(K + 1) * W;
				Keep({ A - MA, B - MB, B + MB, A + MA });
			}
			for (const bool bEnd : { false, true })
			{
				if (bEnd ? R.bJoinB : R.bJoinA) continue;
				const Pt O = bEnd ? R.Points[N - 1] : R.Points[0], U = Unit2(bEnd ? O - R.Points[N - 2] : O - R.Points[1]);
				std::vector<Pt> Cap;
				constexpr int Steps = 8;
				for (int I = 0; I <= Steps; ++I)
				{
					const double T = -0.5 * Pi + Pi * I / Steps;
					Cap.push_back(O + (U * std::cos(T) + Left(U) * std::sin(T)) * W);
				}
				Keep(Cap);
			}
		}
		return Out;
	}

	// ====================================================================== digging them

	void Works::DigRun(size_t Which, const Land& L) const
	{
		const Run& R = Runs_[Which];
		const size_t N = R.Points.size();
		if (N < 2) return;

		// Round the trench, its outside on the right hand: down one side, about the far end, back up the other, about the
		// near end. Each station a place on the middle line and the way out of it, square (a corner's own way longer).
		struct Station
		{
			Pt C, Out;
			/** At an end that opens into another trench: the way into this one, so each ring starts where the other's does. */
			bool bMouth = false;
			Pt In;
		};
		std::vector<std::vector<Station>> Strips(1);
		const auto Mitre = [&R, N](size_t K)
		{
			const Pt Before = Unit2(K > 0 ? R.Points[K] - R.Points[K - 1] : R.Points[1] - R.Points[0]), After = K + 1 < N ? Unit2(R.Points[K + 1] - R.Points[K]) : Before;
			const Pt M = Unit2(Left(Before) + Left(After));
			return M * (1.0 / std::max(0.5, Dot(M, Left(Before))));
		};
		const double Step = R.What == Kind::Pit || R.What == Kind::Post ? 0.35 : 0.6;
		for (const double Side : { -1.0, 1.0 })
		{
			const bool bBack = Side > 0.0; // (the left side is walked from the far end to the near)
			for (size_t Q = 0; Q + 1 < N; ++Q)
			{
				const size_t K0 = bBack ? N - 1 - Q : Q, K1 = bBack ? K0 - 1 : K0 + 1;
				const Pt A = R.Points[K0], B = R.Points[K1], MA = Mitre(K0) * Side, MB = Mitre(K1) * Side;
				const double Long = Len(B - A);
				const int Count = std::max(1, static_cast<int>(std::lround(Long / Step)));
				std::vector<double> Shares;
				for (int I = 0; I <= Count; ++I) Shares.push_back(static_cast<double>(I) / Count);
				// (where the bank stops for a gun and starts again, places of its own, in the stead of those close by)
				for (const Nest& G : Nests_)
				{
					Pt O;
					if (G.Run != static_cast<int>(Which) || SegDist(G.At, A, B, O) > R.Half + 0.05) continue;
					const double S0 = Len(O - A);
					for (const double Aside : { -G.Half - 0.32, -G.Half - 0.16, -G.Half, G.Half, G.Half + 0.16, G.Half + 0.32 })
					{
						const double S1 = S0 + Aside;
						if (S1 < 0.1 || S1 > Long - 0.1) continue;
						Shares.erase(std::remove_if(Shares.begin(), Shares.end(), [&](double T) { return T > 0.0 && T < 1.0 && std::fabs(T * Long - S1) < 0.15; }), Shares.end());
						Shares.push_back(S1 / Long);
					}
				}
				std::sort(Shares.begin(), Shares.end());
				for (size_t I = Q == 0 ? 0 : 1; I < Shares.size(); ++I)
				{
					Station S;
					S.C = Mid(A, B, Shares[I]);
					S.Out = Mid(MA, MB, Shares[I]);
					const size_t End = I == 0 ? K0 : I + 1 == Shares.size() ? K1 : N;
					S.bMouth = (End == 0 && R.bJoinA) || (End == N - 1 && R.bJoinB);
					if (S.bMouth) S.In = Unit2(I == 0 ? B - A : A - B);
					Strips.back().push_back(S);
				}
			}
			// About the end it has come to, or, where that opens into another trench, a new strip.
			const bool bOpen = bBack ? R.bJoinA : R.bJoinB;
			if (bOpen)
			{
				if (!bBack) Strips.emplace_back();
				continue;
			}
			const Pt O = bBack ? R.Points[0] : R.Points[N - 1], U = Unit2(bBack ? R.Points[0] - R.Points[1] : R.Points[N - 1] - R.Points[N - 2]), Right = Left(U) * -1.0;
			const int Turns = R.What == Kind::Post ? 9 : 7;
			for (int I = 1; I < Turns; ++I)
			{
				const double T = Pi * I / Turns;
				Station S;
				S.C = O;
				S.Out = Right * std::cos(T) + U * std::sin(T);
				Strips.back().push_back(S);
			}
		}
		const bool bLoop = !R.bJoinA && !R.bJoinB;
		// (open at its near end only: the one strip already runs from its mouth round and back to it; at its far end only:
		// two strips that meet about the near end, joined)
		if (R.bJoinB && !R.bJoinA && Strips.size() == 2)
		{
			std::vector<Station> One = std::move(Strips[1]);
			One.insert(One.end(), Strips[0].begin(), Strips[0].end());
			Strips.assign(1, std::move(One));
		}

		Mesh M;
		const double Foot = R.Half - Batter;
		// (where trenches open into one another their walls are dressed square, so the two meet without a gap)
		std::vector<Pt> Mouths;
		for (const Run& O : Runs_)
		{
			if (O.bJoinA) Mouths.push_back(O.Points.front());
			if (O.bJoinB) Mouths.push_back(O.Points.back());
		}
		const auto Rough = [&Mouths](Pt P)
		{
			double Least = 1e9;
			for (const Pt& Q : Mouths) Least = std::min(Least, Len(P - Q));
			return Smooth(0.9, 1.9, Least);
		};
		for (const std::vector<Station>& Strip : Strips)
		{
			const size_t S = Strip.size();
			if (S < 2) continue;
			const size_t Rows = bLoop ? S + 1 : S;
			// The three parts, each with its own points so that the bank's lip and the wall's foot are creases.
			struct Point
			{
				V3 P;
				Tone C;
				double Up[3] = { 0.0, 0.0, 1.0 };
				double Lean = 0.0; // how much of the ground's own normal it takes
			};
			std::vector<std::vector<Point>> Bank(Rows), Wall(Rows), Floor(Rows);
			for (size_t I = 0; I < S; ++I)
			{
				const Station& St = Strip[I];
				const auto Place = [&](double From)
				{
					Pt P = St.C + St.Out * From;
					// (a mouth: each ring from where the other trench's own ring runs, a hair out into it, its floor two fingers,
					// under the other's; the bank a hand short of it)
					if (St.bMouth) P = P + St.In * (From < Foot + 0.04 ? Foot - 0.03 : std::min(From, R.Half) + (From > R.Half + 0.01 ? 0.12 : -0.006));
					return P;
				};
				for (int K = 0; K < NBank; ++K)
				{
					const Pt P = Place(R.Half + BankRings[K]);
					Point Q;
					double Z = 0.0;
					Tone Own;
					L.Drawn(P.X, P.Y, Z, Q.Up, Own);
					// (painted by how far the nearest trench is, not this one: where the banks of two run into each other they are
					// one heap in one paint)
					double Void, High;
					Mound(P.X, P.Y, Void, High);
					const double V = std::clamp(Void, 0.0, Reach), Up = std::max(0.0, Rise(P.X, P.Y));
					Q.P = { P.X, P.Y, Z + Up + 0.012 + 0.004 * static_cast<double>(Which % 3) };
					const double N1 = Noise(P.X / 1.3, P.Y / 1.3, Seed ^ 0x7E6), N2 = Noise(P.X / 0.45, P.Y / 0.45, Seed ^ 0x7E7), N3 = Noise(P.X / 2.7, P.Y / 2.7, Seed ^ 0x7E8);
					const Tone Soil = L.Soil(P.X, P.Y);
					// Dry on its crest, darker where it was thrown last; turf laid on it here and there against the airmen; at its
					// foot the field's own colour.
					Tone C = Scaled(Soil, 1.06 + 0.13 * N1 + 0.10 * N2 + 0.10 * Smooth(0.1, 0.35, Up));
					C = Mixed(C, Scaled(Soil, 0.72), 0.8 * Smooth(0.45, 0.0, V));
					const double Turf = Smooth(-0.05, 0.4, N3 + 0.2 * N2) * Smooth(0.5, 1.4, V);
					C = Mixed(C, Scaled(Own, 0.92), 0.6 * Turf);
					C = Mixed(C, Own, V > Reach - 0.02 ? 1.0 : Smooth(1.2, 2.9, V + 0.6 * N1));
					// (snow lies on it as on the field, blown thin on the crest and trodden off the lip)
					if (L.Snow > 0.0) C = Mixed(C, Own, L.Snow * Smooth(-0.35, 0.25, N3 + 0.3 * N2 + 0.5 * V - 0.45));
					Q.C = C;
					Q.Lean = V > Reach - 0.02 ? 1.0 : Smooth(1.7, 2.9, V);
					Bank[I].push_back(Q);
				}
				const auto Down = [&](double Share, double From, bool bFloor)
				{
					Pt P = Place(From);
					Point Q;
					double Z = 0.0;
					Tone Own;
					// (dug with spades: no two of its cuts in one plane, a stone or a root left standing out)
					const uint64_t Own2 = Seed ^ (0x7E9 + static_cast<uint64_t>(Share * 64.0));
					if (!bFloor && Share > 0.0 && Share < 1.0 && !St.bMouth) P = P + St.Out * (Rough(P) * (0.045 * Noise(P.X / 0.8, P.Y / 0.8, Own2) + 0.035 * Noise(P.X / 0.33, P.Y / 0.33, Own2 ^ 0x51)));
					L.Drawn(P.X, P.Y, Z, Q.Up, Own);
					const double N1 = Noise(P.X / 1.1, P.Y / 1.1, Seed ^ 0x7EE), N2 = Noise(P.X / 0.4, P.Y / 0.4, Own2 ^ 0x52);
					Q.P = { P.X, P.Y, Z - R.Deep * Share + (bFloor ? (From > 0.0 ? 0.0 : 0.035 * N2) : Share > 0.99 ? -0.05 : 0.0) };
					const Tone Soil = L.Soil(P.X, P.Y);
					// (a dark band of topsoil and roots, the paler earth under it in its own beds, and less of the sky down to the floor)
					const Tone Sub = { Soil.R * 1.18 + 5.0, Soil.G * 1.12 + 2.0, Soil.B * 1.02 };
					Tone C = Mixed(Scaled(Soil, 0.80), Sub, Smooth(0.12, 0.42, Share + 0.10 * N1));
					C = Scaled(C, (1.0 - 0.22 * Smooth(0.35, 1.0, Share)) * (1.0 + 0.14 * N2 + 0.09 * N1));
					if (bFloor)
					{
						C = Scaled(Soil, (From <= 0.0 ? 0.80 : 0.70) * (1.0 + 0.10 * N2 + 0.10 * N1));
						if (L.Snow > 0.0) C = Mixed(C, Scaled(Own, 0.62), 0.45 * L.Snow * Smooth(-0.2, 0.3, N2));
						if (L.bWet) C = Mixed(C, { 58.0, 54.0, 47.0 }, 0.7 * Smooth(-0.1, 0.25, Noise(P.X / 2.2, P.Y / 2.2, Seed ^ 0x7EB)));
					}
					Q.C = C;
					if (Share <= 0.0) Q.P = Bank[I].back().P; // (its top the bank's own edge)
					return Q;
				};
				for (int K = 0; K < NWall; ++K) Wall[I].push_back(Down(WallRings[K], R.Half - Batter * WallRings[K], false));
				Floor[I].push_back(Down(1.0, Foot + 0.035, true));
				Floor[I].push_back(Down(1.0, 0.0, true));
			}
			if (bLoop)
			{
				Bank[S] = Bank[0];
				Wall[S] = Wall[0];
				Floor[S] = Floor[0];
			}
			for (const std::vector<std::vector<Point>>* Part : { &Bank, &Wall, &Floor })
			{
				const size_t W = (*Part)[0].size();
				std::vector<V3> Normal(Rows * W);
				std::vector<uint32_t> Tris;
				const auto Id = [W](size_t I, size_t K) { return static_cast<uint32_t>(I * W + K); };
				const auto Lay = [&](size_t A, size_t Ka, size_t B, size_t Kb, size_t C, size_t Kc)
				{
					const V3 Pa = (*Part)[A][Ka].P, Pb = (*Part)[B][Kb].P, Pc = (*Part)[C][Kc].P;
					const V3 Cr = Cross(Pb - Pa, Pc - Pa);
					if (Dot3(Cr, Cr) < 1e-12) return;
					if (Part != &Wall && Cr.Z <= 0.3 * std::sqrt(Dot3(Cr, Cr))) return; // (folded over itself, inside a sharp corner: the rings beside it cover it)
					for (const uint32_t V : { Id(A, Ka), Id(B, Kb), Id(C, Kc) })
					{
						Normal[V] = Normal[V] + Cr;
						Tris.push_back(V);
					}
				};
				for (size_t I = 0; I + 1 < Rows; ++I)
					for (size_t K = 0; K + 1 < W; ++K)
					{
						// (the outside on the right hand, the rings from the outermost in: seen from above, counter-clockwise)
						if ((I + K) & 1)
						{
							Lay(I, K, I + 1, K, I, K + 1);
							Lay(I + 1, K, I + 1, K + 1, I, K + 1);
						}
						else
						{
							Lay(I, K, I + 1, K, I + 1, K + 1);
							Lay(I, K, I + 1, K + 1, I, K + 1);
						}
					}
				if (bLoop)
					for (size_t K = 0; K < W; ++K)
					{
						const V3 Sum = Normal[Id(0, K)] + Normal[Id(Rows - 1, K)];
						Normal[Id(0, K)] = Normal[Id(Rows - 1, K)] = Sum;
					}
				const uint32_t First = static_cast<uint32_t>(M.Points());
				for (size_t I = 0; I < Rows; ++I)
					for (size_t K = 0; K < W; ++K)
					{
						const Point& Q = (*Part)[I][K];
						const V3 Ground{ Q.Up[0], Q.Up[1], Q.Up[2] };
						const V3 Own = Unit3(Normal[Id(I, K)]);
						Put(M, Q.P, Unit3(Own * (1.0 - Q.Lean) + Ground * Q.Lean), Q.C);
					}
				for (const uint32_t V : Tris) M.Triangles.push_back(First + V);
			}
		}

		// Where another trench opens into this one its bank and wall are gone, over the other's width.
		for (size_t K = 0; K < Runs_.size(); ++K)
		{
			const Run& O = Runs_[K];
			if (K == Which) continue;
			for (const bool bEnd : { false, true })
			{
				if (!(bEnd ? O.bJoinB : O.bJoinA)) continue;
				const Pt At = bEnd ? O.Points.back() : O.Points.front(), U = Unit2((bEnd ? O.Points[O.Points.size() - 2] : O.Points[1]) - At);
				bool bMine = false;
				for (size_t I = 0; I + 1 < N && !bMine; ++I)
				{
					Pt Nearest;
					bMine = SegDist(At, R.Points[I], R.Points[I + 1], Nearest) < 0.01;
				}
				if (!bMine) continue;
				const Pt W = Left(U);
				const double In = Foot - 0.02, Edge = R.Half + 0.004, Na = O.Half - Batter - 0.004, Wa = O.Half - 0.004, Far = R.Half + Reach + 0.15;
				std::vector<double> Cut;
				for (const Pt& P : { At + U * In - W * Na, At + U * Edge - W * Wa, At + U * Far - W * Wa, At + U * Far + W * Wa, At + U * Edge + W * Wa, At + U * In + W * Na })
				{
					Cut.push_back(P.X);
					Cut.push_back(P.Y);
				}
				LandCrater::CutOut(M, Cut);
			}
		}

		// Into the field's near meshes, each triangle to the tile its middle lies in.
		std::unordered_map<Mesh*, std::unordered_map<uint32_t, uint32_t>> Moved;
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			double X = 0.0, Y = 0.0;
			for (int C = 0; C < 3; ++C)
			{
				X += M.Positions[3 * static_cast<size_t>(M.Triangles[T + static_cast<size_t>(C)])] / 3.0;
				Y += M.Positions[3 * static_cast<size_t>(M.Triangles[T + static_cast<size_t>(C)]) + 1] / 3.0;
			}
			Mesh* Into = L.Near(X, Y);
			if (!Into) continue;
			std::unordered_map<uint32_t, uint32_t>& Map = Moved[Into];
			for (int C = 0; C < 3; ++C)
			{
				const uint32_t V = M.Triangles[T + static_cast<size_t>(C)];
				const auto Found = Map.find(V);
				uint32_t Now = 0;
				if (Found != Map.end()) Now = Found->second;
				else
				{
					Now = static_cast<uint32_t>(Into->Points());
					Into->Positions.insert(Into->Positions.end(), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * V), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * V + 3));
					Into->Normals.insert(Into->Normals.end(), M.Normals.begin() + static_cast<std::ptrdiff_t>(3 * V), M.Normals.begin() + static_cast<std::ptrdiff_t>(3 * V + 3));
					Into->Colours.push_back(M.Colours[V]);
					Map.emplace(V, Now);
				}
				Into->Triangles.push_back(Now);
			}
		}
	}

	void Works::Furnish(size_t Which, const Land& L) const
	{
		const Run& R = Runs_[Which];
		const double F = FrontOf[Which];
		Rng Rand(R.Key ^ 0xF0);
		const auto GroundAt = [&L](Pt P)
		{
			double Z = 0.0, Up[3];
			Tone Own;
			L.Drawn(P.X, P.Y, Z, Up, Own);
			return Z;
		};
		/** A course of sandbags along a way, from S0 to S1, each its own set, its own cloth and its own dirt: butted hard up to
		 * the last, here and there one laid across with its end to the front, none quite in line. */
		const auto Course = [&](const std::function<void(double S, Pt& P, Pt& U)>& Along, double S0, double S1, double Up)
		{
			for (double S = S0; S1 - S > 0.24;)
			{
				const bool bAcross = S > S0 && S1 - S > 0.7 && Rand.Next() < 0.16;
				const double Long = Rand.Range(0.46, 0.56), Wide = Rand.Range(0.27, 0.32), Each = (bAcross ? Wide : std::min(Long, S1 - S + 0.12)) - 0.03;
				Pt P, U;
				Along(S + 0.5 * Each, P, U);
				S += Each;
				Mesh *Into = L.Sacks ? L.Sacks(P.X, P.Y) : L.Built(P.X, P.Y), *Plain = L.SacksFar ? L.SacksFar(P.X, P.Y) : nullptr;
				if (!Into) continue;
				const double Turn = Rand.Range(-0.15, 0.15) + (bAcross ? 0.5 * Pi : 0.0), C = std::cos(Turn), Sn = std::sin(Turn), Set = Rand.Range(-0.025, 0.025);
				P = P + Left(U) * Set;
				const V3 Way = Unit3({ U.X * C - U.Y * Sn, U.X * Sn + U.Y * C, Rand.Range(-0.06, 0.06) });
				const V3 High = Unit3(V3{ 0.0, 0.0, 1.0 } - Way * Way.Z);
				// (jute new from the bale, or a year in the rain; one in six still wet and dark)
				const double Dirt = Rand.Next() < 0.17 ? Rand.Range(0.56, 0.68) : Rand.Range(0.74, 1.08);
				const Tone Cloth = Mixed(Mixed({ 176.0, 154.0, 112.0 }, { 150.0, 145.0, 118.0 }, Rand.Next()), L.Soil(P.X, P.Y), Rand.Range(0.10, 0.45));
				const V3 At{ P.X, P.Y, GroundAt(P) + Up + Rand.Range(-0.01, 0.014) };
				const double Length = bAcross ? Rand.Range(0.40, 0.47) : Each + 0.03, Thick = Rand.Range(0.150, 0.182);
				Bag(*Into, At, Way, High, Length, Wide, Thick, Scaled(Cloth, Dirt), R.Key ^ static_cast<uint64_t>(std::llround(S * 97.0) + std::llround(Up * 1000.0)));
				if (Plain) BagPlain(*Plain, At, Way, High, Length, Wide, Thick, Scaled(Cloth, Dirt));
			}
		};

		if (R.What == Kind::Post)
		{
			// Round the front of the pit, in three courses, the top one on its wings only, where nobody fires over it; none
			// before the gun, and the way in behind left open.
			const Pt U = Unit2(R.Points[1] - R.Points[0]), C = Mid(R.Points[0], R.Points[1], 0.5);
			Pt N = Left(U);
			if (N.Y * F < 0.0) N = N * -1.0;
			const double Across = R.Half + 0.3 + 0.5 * Len(R.Points[1] - R.Points[0]), Fore = R.Half + 0.24, Mean = 0.5 * (Across + Fore);
			for (int Row = 0; Row < 3; ++Row)
			{
				const double Half = Row == 0 ? 2.0 : Row == 1 ? 1.85 : 1.7, Off = Row == 1 ? 0.24 : 0.0;
				const auto Along = [&](double S, Pt& P, Pt& W)
				{
					const double T = S / Mean;
					P = C + U * (std::sin(T) * Across) + N * (std::cos(T) * Fore);
					W = Unit2(U * (std::cos(T) * Across) - N * (std::sin(T) * Fore));
				};
				// (the gunner stands a hand off the middle: her opening is where the bank is scraped away for her)
				const double Gun = -0.1 / Across, Half2 = (0.42 + 0.1) / Across, Top = 1.05;
				Course(Along, -Half * Mean + Off, (Row == 2 ? -Top : Gun - Half2) * Mean, 0.07 + 0.145 * Row);
				Course(Along, (Row == 2 ? Top : Gun + Half2) * Mean, Half * Mean, 0.07 + 0.145 * Row);
			}
			return;
		}
		if (R.What == Kind::Pit) return;
		// A gun's opening in the front line: a wing of bags along the lip on either side of it, and two cheeks out from it.
		const auto Opening = [this, Which](Pt A, Pt B)
		{
			for (const Nest& G : Nests_)
			{
				Pt N;
				if (G.Run == static_cast<int>(Which) && SegDist(G.At, A, B, N) < 2.9) return true;
			}
			return false;
		};
		for (const Nest& G : Nests_)
		{
			if (G.Run != static_cast<int>(Which)) continue;
			for (const double Side : { -1.0, 1.0 })
			{
				const Pt W = Left(G.Out) * Side;
				const auto Wing = [&](double S, Pt& P, Pt& Way)
				{
					P = G.At + W * S + G.Out * 0.2;
					Way = W;
				};
				const auto Cheek = [&](double S, Pt& P, Pt& Way)
				{
					// (opening out a little: she swings)
					Way = Unit2(G.Out + W * 0.22);
					P = G.At + W * (G.Half + 0.17) + Way * S;
				};
				const double Long = Rand.Range(0.9, 1.7);
				Course(Wing, G.Half + 0.05, G.Half + 0.05 + Long, 0.07);
				Course(Wing, G.Half + 0.22, G.Half + 0.1 + 0.75 * Long, 0.215);
				Course(Cheek, 0.42, 1.45, 0.07);
				Course(Cheek, 0.36, 1.0, 0.215);
			}
		}

		// (nothing across the way into another trench)
		std::vector<Pt> Mouths;
		for (const Run& O : Runs_)
		{
			if (O.bJoinA) Mouths.push_back(O.Points.front());
			if (O.bJoinB) Mouths.push_back(O.Points.back());
		}
		const auto Open = [&Mouths](Pt A, Pt U, double S0, double S1)
		{
			for (const Pt& M : Mouths)
			{
				Pt N;
				if (SegDist(M, A + U * S0, A + U * S1, N) < 1.0) return true;
			}
			return false;
		};
		/** A stretch Wide long somewhere from From to To along a leg, clear of the ways in; under 0 where there is none. */
		const auto Clear = [&](Pt A, Pt U, double From, double To, double Wide)
		{
			for (int Try = 0; Try < 6; ++Try)
			{
				const double S = Rand.Range(From, std::max(From, To - Wide));
				if (!Open(A, U, S, S + Wide)) return S;
			}
			return -1.0;
		};
		const Tone Timber = { 118.0, 101.0, 78.0 }, Sawn = { 158.0, 134.0, 98.0 };
		for (size_t K = 0; K + 1 < R.Points.size(); ++K)
		{
			const Pt A = R.Points[K], B = R.Points[K + 1], U = Unit2(B - A);
			const double Long = Len(B - A);
			Pt N = Left(U);
			if (N.Y * F < 0.0) N = N * -1.0;
			const bool bLine = std::fabs(U.X) >= 0.7; // (a leg men fire from)
			// (clear of the corners, whose walls turn there)
			const double From = 0.55, To = Long - 0.55;
			// Sandbags on the front lip, a few metres of them, on some legs.
			if (bLine && Long > 5.0 && Rand.Next() < (R.What == Kind::Fire ? 0.5 : 0.25))
			{
				const double Wide = std::min(Rand.Range(2.2, 4.6), To - From), S0 = Clear(A, U, From, To, Wide);
				const auto Along = [&](double S, Pt& P, Pt& W)
				{
					P = A + U * S + N * (R.Half + 0.21);
					W = U;
				};
				if (S0 >= 0.0 && !Opening(A + U * S0 + N * R.Half, A + U * (S0 + Wide) + N * R.Half))
				{
					Course(Along, S0, S0 + Wide, 0.06);
					Course(Along, S0 + 0.24, S0 + Wide - 0.2, 0.205);
				}
			}
			// The walls held up, on some legs: boards or thin poles laid one on the other behind stakes. The front wall oftener,
			// which the men lean on, climb and fire over.
			const auto Revet = [&](double Side, double S0, double Wide, bool bPoles)
			{
				const Pt Out = N * Side;
				const double S1 = S0 + Wide, Slope = Batter / R.Deep;
				const double Old = Rand.Range(0.72, 1.0); // (this stretch's timber, newer or older than the next one's)
				// (each course its own length, set in from the wall by its lean, a finger's gap over the next)
				for (double Down = 0.10, Each; Down < R.Deep - 0.04; Down += Each)
				{
					Each = bPoles ? Rand.Range(0.070, 0.098) : 0.215;
					if (!bPoles && Down + Each > R.Deep + 0.02) break;
					const double C0 = S0 + Rand.Range(-0.18, 0.2), C1 = S1 + Rand.Range(-0.2, 0.18), Under = Down + 0.5 * Each;
					const Pt P = A + U * (0.5 * (C0 + C1)) + Out * (R.Half - Slope * Under - (bPoles ? 0.045 : 0.085));
					Mesh* Into = L.Built(P.X, P.Y);
					if (!Into) continue;
					const double Z0 = GroundAt(A + U * C0) + Rand.Range(-0.012, 0.012), Z1 = GroundAt(A + U * C1) + Rand.Range(-0.012, 0.012);
					const V3 Way = V3{ U.X * 0.5 * (C1 - C0), U.Y * 0.5 * (C1 - C0), 0.5 * (Z1 - Z0) }, O{ P.X, P.Y, 0.5 * (Z0 + Z1) - Under };
					// (less of the sky the lower it lies)
					const Tone Wood = Scaled(Timber, Old * Rand.Range(0.62, 0.92) * (1.0 - 0.42 * Down / R.Deep));
					if (bPoles) Pole(*Into, O - Way, O + Way, 0.5 * Each + 0.004, { -Out.X, -Out.Y, 0.25 }, Wood, Scaled(Sawn, 0.7 * Old));
					else
					{
						const V3 Lean = Unit3({ Out.X * Slope, Out.Y * Slope, 1.0 }), Thick = Unit3(Cross(Way, Lean));
						Beam(*Into, O, Way, Thick * 0.014, Lean * (0.5 * Each - 0.0125), Wood);
					}
				}
				const int Stakes = std::max(2, static_cast<int>(std::lround(Wide / 1.3)) + 1);
				for (int St = 0; St < Stakes; ++St)
				{
					const Pt O = A + U * (S0 + 0.12 + (Wide - 0.24) * St / (Stakes - 1)), Top = O + Out * (R.Half - 0.125), Low = O + Out * (R.Half - Batter - 0.135);
					Mesh* Into = L.Built(O.X, O.Y);
					if (!Into) continue;
					const double Z = GroundAt(O), Out2 = Rand.Range(0.05, 0.22);
					Log(*Into, { Low.X, Low.Y, Z - R.Deep - 0.05 }, { Top.X, Top.Y, Z + (Side > 0.0 && Bared(Top.X, Top.Y) > 0.0 ? 0.02 : Out2) }, Rand.Range(0.036, 0.05), Scaled(Timber, Old * Rand.Range(0.65, 0.9)), Scaled(Sawn, 0.8));
				}
			};
			const bool bPoles = Rand.Next() < 0.55;
			for (const double Side : { 1.0, -1.0 })
			{
				const double Share = (R.What == Kind::Way ? 0.35 : 0.8) * (Side > 0.0 ? 1.0 : 0.6);
				const double Wide = std::min(Rand.Range(2.8, 7.5), To - From), S0 = Long > 3.2 && Rand.Next() < Share ? Clear(A, U, From, To, Wide) : -1.0;
				if (S0 >= 0.0) Revet(Side, S0, Wide, bPoles);
			}
			// Boxes of rounds and grenades by the back wall, one here and two there, out of the way of the men's feet.
			if (bLine && Long > 4.0 && Rand.Next() < (R.What == Kind::Fire ? 0.55 : 0.3))
			{
				const double S0 = Clear(A, U, From, To, 1.2);
				const int Count = S0 < 0.0 ? 0 : Rand.Next() < 0.5 ? 1 : 2;
				for (int B0 = 0; B0 < Count; ++B0)
				{
					const Pt P = A + U * (S0 + 0.3 + 0.62 * B0) - N * (R.Half - Batter - 0.27);
					Mesh* Into = L.Built(P.X, P.Y);
					if (!Into) continue;
					const double Turn = Rand.Range(-0.14, 0.14);
					const Pt W = Unit2(U + N * Turn), V = Left(W);
					const Tone Wood = Mixed({ 92.0, 90.0, 62.0 }, Timber, Rand.Range(0.0, 0.7));
					const V3 O{ P.X, P.Y, GroundAt(P) - R.Deep + 0.13 };
					Beam(*Into, O, { W.X * 0.25, W.Y * 0.25, 0.0 }, { V.X * 0.135, V.Y * 0.135, 0.0 }, { 0.0, 0.0, 0.105 }, Scaled(Wood, 0.72));
					Beam(*Into, O + V3{ 0.0, 0.0, 0.115 }, { W.X * 0.262, W.Y * 0.262, 0.0 }, { V.X * 0.147, V.Y * 0.147, 0.0 }, { 0.0, 0.0, 0.012 }, Scaled(Wood, 0.84));
				}
			}
			// Boards underfoot where it is wet.
			if (L.bWet && Long > 3.0 && Rand.Next() < 0.75)
			{
				for (double S = 0.5; S < Long - 0.4; S += 0.2)
				{
					const Pt P = A + U * S;
					Mesh* Into = L.Built(P.X, P.Y);
					if (!Into) continue;
					const double Half = 0.5 * (R.Half - Batter) + 0.08;
					Beam(*Into, { P.X, P.Y, GroundAt(P) - R.Deep + 0.06 + Rand.Range(-0.008, 0.008) }, V3{ N.X * Half, N.Y * Half, Rand.Range(-0.008, 0.008) }, V3{ U.X * 0.055, U.Y * 0.055, 0.0 },
						{ 0.0, 0.0, 0.012 }, Scaled(Timber, Rand.Range(0.5, 0.75)));
				}
			}
		}

		// Where it opens into another trench: a post at each corner, that the men who squeeze past don't wear it down.
		for (const bool bEnd : { false, true })
		{
			if (!(bEnd ? R.bJoinB : R.bJoinA)) continue;
			const Pt At = bEnd ? R.Points.back() : R.Points.front(), U = Unit2((bEnd ? R.Points[R.Points.size() - 2] : R.Points[1]) - At), W = Left(U);
			const Run* Host = nullptr;
			for (size_t K = 0; K < Runs_.size() && !Host; ++K)
			{
				for (size_t I = 0; K != Which && I + 1 < Runs_[K].Points.size(); ++I)
				{
					Pt N;
					if (SegDist(At, Runs_[K].Points[I], Runs_[K].Points[I + 1], N) < 0.01) Host = &Runs_[K];
				}
			}
			if (!Host || Host->What == Kind::Post) continue; // (a gun's pit is round there, and low)
			for (const double Side : { -1.0, 1.0 })
			{
				// (as thick again as the wall's own lean and roughness, half sunk in the corner)
				const Pt Top = At + U * (Host->Half + 0.01) + W * (Side * (R.Half + 0.01)), Low = At + U * (Host->Half - Batter + 0.01) + W * (Side * (R.Half - Batter + 0.01));
				Mesh* Into = L.Built(Top.X, Top.Y);
				if (!Into) continue;
				const double Z = GroundAt(Top);
				Log(*Into, { Low.X, Low.Y, Z - R.Deep - 0.05 }, { Top.X, Top.Y, Z + Rand.Range(0.07, 0.17) }, Rand.Range(0.06, 0.075), Scaled(Timber, Rand.Range(0.6, 0.85)), Scaled(Sawn, 0.8));
			}
		}

		// A crawl trench to the rear ends at a dugout: a timber door frame in its end wall, logs over it, earth heaped on them.
		if (R.What == Kind::Way && !R.bJoinB)
		{
			const Pt E = R.Points.back(), U = Unit2(E - R.Points[R.Points.size() - 2]), W = Left(U);
			Mesh* Into = L.Built(E.X, E.Y);
			Mesh* Earth = L.Near(E.X, E.Y);
			if (!Into || !Earth) return;
			const double Z = GroundAt(E), Face = R.Half - Batter - 0.03;
			const auto At = [&](double Along, double Aside, double Up) { return V3{ E.X + U.X * Along + W.X * Aside, E.Y + U.Y * Along + W.Y * Aside, Z + Up }; };
			// (the dark of the doorway)
			Quad(*Into, At(Face, -0.36, -R.Deep), At(Face, 0.36, -R.Deep), At(Face, 0.36, 0.12), At(Face, -0.36, 0.12), { 14.0, 12.0, 10.0 }, { -U.X, -U.Y, 0.0 });
			for (const double Side : { -1.0, 1.0 }) Log(*Into, At(Face - 0.05, Side * 0.4, -R.Deep), At(Face - 0.05, Side * 0.4, 0.2), 0.065, Scaled(Timber, 0.75), Sawn);
			// (the roof's logs, side by side, their sawn ends over the door)
			for (int K = 0; K < 11; ++K)
			{
				const double Aside = (K - 5) * 0.21;
				Log(*Into, At(Face - 0.2 - Rand.Range(0.0, 0.1), Aside, 0.26 + 0.01 * Rand.Next()), At(Face + 3.0, Aside, 0.26), 0.1, Scaled(Timber, Rand.Range(0.62, 0.85)), Scaled(Sawn, Rand.Range(0.7, 0.95)));
			}
			Log(*Into, At(Face - 0.12, -1.25, 0.1), At(Face - 0.12, 1.25, 0.1), 0.085, Scaled(Timber, 0.7), Sawn);
			// (the heap: turfed over, its foot run out into the grass)
			constexpr int Rounds = 7, Sides = 22;
			const uint32_t First = static_cast<uint32_t>(Earth->Points());
			std::vector<V3> Pts;
			std::vector<Tone> Ink;
			for (int I = 0; I <= Rounds; ++I)
				for (int K = 0; K < Sides; ++K)
				{
					const double T = static_cast<double>(I) / Rounds, A = 2.0 * Pi * K / Sides;
					double Along = Face + 1.75 + std::cos(A) * 3.1 * T, Aside = std::sin(A) * 2.75 * T;
					// (its face over the door is cut off square, held by the logs)
					Along = std::max(Along, Face - 0.02);
					const V3 Flat = At(Along, Aside, 0.0);
					const Pt P{ Flat.X, Flat.Y };
					double Gz = 0.0, Up[3];
					Tone Own;
					L.Drawn(P.X, P.Y, Gz, Up, Own);
					const double Lump = Noise(P.X / 0.9, P.Y / 0.9, Seed ^ 0x7EC), Patch = Noise(P.X / 1.6, P.Y / 1.6, Seed ^ 0x7ED);
					const double High = 0.92 * Sq2(1.0 - T * T * T) * (1.0 + 0.16 * Lump);
					Pts.push_back({ P.X, P.Y, Gz + (I == Rounds ? 0.0 : std::max(0.0, High)) + 0.01 });
					const Tone Soil = Scaled(L.Soil(P.X, P.Y), 1.02 + 0.16 * Lump);
					Ink.push_back(Mixed(Soil, Own, I == Rounds ? 1.0 : std::max(0.75 * Smooth(-0.2, 0.3, Patch), Smooth(0.6, 1.0, T))));
				}
			std::vector<V3> Normal(Pts.size());
			std::vector<uint32_t> Tris;
			const auto Lay = [&](uint32_t A, uint32_t B, uint32_t C)
			{
				const V3 Cr = Cross(Pts[B] - Pts[A], Pts[C] - Pts[A]);
				if (Dot3(Cr, Cr) < 1e-12) return;
				for (const uint32_t V : { A, B, C })
				{
					Normal[V] = Normal[V] + Cr;
					Tris.push_back(V);
				}
			};
			for (uint32_t I = 0; I < Rounds; ++I)
				for (uint32_t K = 0; K < Sides; ++K)
				{
					const uint32_t A = I * Sides + K, B = I * Sides + (K + 1) % Sides;
					Lay(A, A + Sides, B + Sides);
					Lay(A, B + Sides, B);
				}
			for (size_t K = 0; K < Pts.size(); ++K) Put(*Earth, Pts[K], Unit3(Normal[K]), Ink[K]);
			for (const uint32_t V : Tris) Earth->Triangles.push_back(First + V);
		}
	}

	/** From far off a trench is its pale bank and the dark line in it: a ribbon of each, laid on the far ground. */
	void Works::LineFar(size_t Which, const Land& L) const
	{
		const Run& R = Runs_[Which];
		const double F = FrontOf[Which];
		constexpr double Lift = 0.14, Apart = 4.0;
		std::vector<Pt> Line;
		for (size_t K = 0; K + 1 < R.Points.size(); ++K)
		{
			const int N = std::max(1, static_cast<int>(std::lround(Len(R.Points[K + 1] - R.Points[K]) / Apart)));
			for (int I = K == 0 ? 0 : 1; I <= N; ++I) Line.push_back(Mid(R.Points[K], R.Points[K + 1], static_cast<double>(I) / N));
		}
		// (its banks wide enough to show as a line from there, their edges in the field's own colour)
		const double Out = R.What == Kind::Pit ? 1.3 : 2.0;
		const double Offs[] = { -R.Half - Out, -R.Half - 0.7, -R.Half, R.Half, R.Half + 0.7, R.Half + Out };
		Mesh* WasIn = nullptr;
		uint32_t Was[6] = {};
		std::vector<std::pair<V3, std::pair<V3, Tone>>> Row, Before;
		for (size_t K = 0; K < Line.size(); ++K)
		{
			const Pt W = Unit2(Line[std::min(K + 1, Line.size() - 1)] - Line[K > 0 ? K - 1 : 0]), N = Left(W);
			const double Ends = K == 0 || K + 1 == Line.size() ? 0.8 : 1.0;
			Row.clear();
			for (int I = 0; I < 6; ++I)
			{
				const Pt P = Line[K] + N * (Offs[I] * Ends);
				double Z = 0.0, Up[3];
				Tone Own;
				L.DrawnFar(P.X, P.Y, Z, Up, Own);
				const Tone Soil = L.Soil(P.X, P.Y);
				const bool bFore = Offs[I] * N.Y * F > 0.0;
				Tone C = I == 0 || I == 5 ? Own : I == 2 || I == 3 ? Scaled(Soil, 0.5) : Mixed(Own, Scaled(Soil, 1.08), bFore ? 0.9 : 0.6);
				if (L.Snow > 0.0 && (I == 1 || I == 4)) C = Mixed(C, Own, 0.55 * L.Snow);
				Row.push_back({ { P.X, P.Y, Z + Lift }, { { Up[0], Up[1], Up[2] }, C } });
			}
			if (K > 0)
			{
				const Pt M = Mid(Line[K - 1], Line[K], 0.5);
				Mesh* Into = L.Far(M.X, M.Y);
				if (Into)
				{
					if (WasIn != Into)
						for (size_t I = 0; I < 6; ++I) Was[I] = Put(*Into, Before[I].first, Before[I].second.first, Before[I].second.second);
					uint32_t Now[6];
					for (size_t I = 0; I < 6; ++I) Now[I] = Put(*Into, Row[I].first, Row[I].second.first, Row[I].second.second);
					// (the offsets run from its right side to its left)
					for (size_t I = 0; I < 5; ++I)
					{
						Tri(*Into, Was[I], Now[I], Now[I + 1]);
						Tri(*Into, Was[I], Now[I + 1], Was[I + 1]);
					}
					std::copy(Now, Now + 6, Was);
				}
				WasIn = Into;
			}
			Before = Row;
		}
	}

	void Works::Build(const Land& L) const
	{
		if (Runs_.empty()) return;
		// The ground first: what lies over a trench is cut out of every tile it reaches.
		for (const std::vector<double>& Cut : Cuts())
		{
			std::vector<Mesh*> Done;
			for (size_t K = 0; K + 1 < Cut.size(); K += 2)
				for (int I = 0; I < 6; ++I)
				{
					const size_t Next = (K + 2) % Cut.size();
					Mesh* M = L.Near(Lerp(Cut[K], Cut[Next], I / 6.0), Lerp(Cut[K + 1], Cut[Next + 1], I / 6.0));
					if (!M || std::find(Done.begin(), Done.end(), M) != Done.end()) continue;
					Done.push_back(M);
					LandCrater::CutOut(*M, Cut);
				}
		}
		for (size_t K = 0; K < Runs_.size(); ++K) DigRun(K, L);
		for (size_t K = 0; K < Runs_.size(); ++K)
		{
			Furnish(K, L);
			LineFar(K, L);
		}
	}
}
