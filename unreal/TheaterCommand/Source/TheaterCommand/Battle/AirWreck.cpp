#include "Battle/AirWreck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <utility>

namespace AirWreck
{
	namespace
	{
		/** How far in from a tear the frame stands that closes the hole, metres: less on a small aircraft. */
		double FrameOf(const Size& Of) { return std::min(0.5, std::max(0.22, 0.018 * Of.Span)); }

		Vec operator+(const Vec& A, const Vec& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		Vec operator-(const Vec& A, const Vec& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		Vec operator*(const Vec& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Cross(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		double Length(const Vec& A) { return std::sqrt(Dot(A, A)); }
		Vec Unit(const Vec& A, const Vec& Else)
		{
			const double L = Length(A);
			return L > 1e-12 ? A * (1.0 / L) : Else;
		}
		double Clamp01(double X) { return std::min(1.0, std::max(0.0, X)); }

		double Chance(int A, int B, int C)
		{
			uint32_t H = static_cast<uint32_t>(A) * 0x9E3779B1u ^ static_cast<uint32_t>(B) * 0x85EBCA77u ^ static_cast<uint32_t>(C) * 0xC2B2AE3Du;
			H ^= H >> 15;
			H *= 0x2C1B3C6Du;
			H ^= H >> 12;
			H *= 0x297A2D39u;
			H ^= H >> 15;
			return H / 4294967295.0;
		}

		/** A number of -1 to 1 for a place, even from one to the next over about a Cell of metres. Edge: how flat it lies
		 * within a cell, so that a tear runs by plates and steps from one to the next. */
		double Noise(const Vec& P, double Cell, int Seed, double Edge)
		{
			const double X = P.X / Cell, Y = P.Y / Cell, Z = P.Z / Cell;
			const int IX = static_cast<int>(std::floor(X)), IY = static_cast<int>(std::floor(Y)), IZ = static_cast<int>(std::floor(Z));
			const auto Ease = [Edge](double T)
			{
				const double S = Clamp01((T - Edge) / std::max(1e-6, 1.0 - 2.0 * Edge));
				return S * S * (3.0 - 2.0 * S);
			};
			const double FX = Ease(X - IX), FY = Ease(Y - IY), FZ = Ease(Z - IZ);
			double Sum = 0.0;
			for (int K = 0; K < 8; ++K)
			{
				const int DX = K & 1, DY = (K >> 1) & 1, DZ = (K >> 2) & 1;
				Sum += (DX ? FX : 1.0 - FX) * (DY ? FY : 1.0 - FY) * (DZ ? FZ : 1.0 - FZ) * Chance(IX + DX + 911 * Seed, IY + DY, IZ + DZ);
			}
			return Sum * 2.0 - 1.0;
		}

		/** How far a tear strays from its line at a place, metres. */
		double Ragged(const Vec& P, double Stray, int Seed)
		{
			return Stray * (0.62 * Noise(P, 0.62, Seed, 0.32) + 0.38 * Noise(P, 0.23, Seed + 1, 0.2));
		}

		Vec PointOf(const Mesh& M, int K)
		{
			const size_t At = static_cast<size_t>(K) * 3;
			return { M.Points[At], M.Points[At + 1], M.Points[At + 2] };
		}

		struct Corner
		{
			Vec At, Out;
			double Colour[3] = { 0.0, 0.0, 0.0 };
			// (of one that wears sheets: where on hers, and how that lies on her)
			double Sheet[2] = { 0.0, 0.0 };
			Vec Along{ 1.0, 0.0, 0.0 };
			double Side = 1.0;
			static Corner Between(const Corner& A, const Corner& B, double T)
			{
				Corner C;
				C.At = A.At + (B.At - A.At) * T;
				C.Out = Unit(A.Out + (B.Out - A.Out) * T, A.Out);
				for (int K = 0; K < 3; ++K) C.Colour[K] = A.Colour[K] + (B.Colour[K] - A.Colour[K]) * T;
				for (int K = 0; K < 2; ++K) C.Sheet[K] = A.Sheet[K] + (B.Sheet[K] - A.Sheet[K]) * T;
				C.Along = Unit(A.Along + (B.Along - A.Along) * T, A.Along);
				C.Side = A.Side;
				return C;
			}
			/** Its point of a mesh. */
			static Corner Of(const Mesh& M, int K)
			{
				const size_t N = static_cast<size_t>(K), At = N * 3;
				Corner C;
				C.At = PointOf(M, K);
				C.Out = { M.Normals[At], M.Normals[At + 1], M.Normals[At + 2] };
				for (int Q = 0; Q < 3; ++Q) C.Colour[Q] = M.Colours[At + static_cast<size_t>(Q)];
				if (M.Painted())
				{
					C.Sheet[0] = M.Sheet[N * 2];
					C.Sheet[1] = M.Sheet[N * 2 + 1];
					C.Along = { M.Along[N * 4], M.Along[N * 4 + 1], M.Along[N * 4 + 2] };
					C.Side = M.Along[N * 4 + 3];
				}
				return C;
			}
		};

		/** A break's plane: where the frame behind it stands (its place along Axis, 0 X or 1 Y), and which way the hole looks. */
		struct Hole
		{
			int Axis = 1;
			double At = 0.0, Looks = 1.0;
		};

		/** What is kept: over 0 in, under 0 out, metres to the tear (about); no steeper than a distance but for its raggedness. */
		using Keep = std::function<double(const Vec&)>;

		class Cutter
		{
		public:
			Cutter(const Mesh& InWhole, Keep InKeeps, double InStray, int InSeed) : Whole(InWhole), Keeps(std::move(InKeeps)), Stray(InStray), Seed(InSeed)
			{
				const Size Of = SizeOf(Whole);
				Burnt = std::min(2.2, std::max(0.9, 0.07 * Of.Span));
				FrameIn = FrameOf(Of);
				Heavy = std::min(1.0, std::max(0.4, Of.Span / 26.0));
				FineEdge = std::min(0.26, std::max(0.14, 0.0085 * Of.Span));
				FineBurnt = 2.7 * FineEdge;
				Again.assign(Whole.Count(), -1);
				bSheets = Whole.Painted();
				Made.Plain[0] = Whole.Plain[0];
				Made.Plain[1] = Whole.Plain[1];
				// (which way her own faces wind against their facings, so that what is made here winds as they do)
				double Sum = 0.0;
				for (size_t T = 0; T + 2 < Whole.Triangles.size(); T += 3)
				{
					const Vec A = PointOf(Whole, Whole.Triangles[T]), B = PointOf(Whole, Whole.Triangles[T + 1]), C = PointOf(Whole, Whole.Triangles[T + 2]);
					const size_t At = static_cast<size_t>(Whole.Triangles[T]) * 3;
					Sum += Dot(Cross(C - A, B - A), Vec{ Whole.Normals[At], Whole.Normals[At + 1], Whole.Normals[At + 2] });
				}
				Wound = Sum < 0.0 ? -1.0 : 1.0;
			}

			/** Every face of her that is kept, or that Wanted lets through of them. */
			void Skin(const std::function<bool(const Vec&)>& Wanted)
			{
				for (size_t T = 0; T + 2 < Whole.Triangles.size(); T += 3)
				{
					const int I[3] = { Whole.Triangles[T], Whole.Triangles[T + 1], Whole.Triangles[T + 2] };
					const Corner C[3] = { Corner::Of(Whole, I[0]), Corner::Of(Whole, I[1]), Corner::Of(Whole, I[2]) };
					Drawn = bSheets ? Whole.Inks[T / 3] : static_cast<uint8_t>(SkinA);
					if (Wanted && !Wanted(Unit(C[0].Out + C[1].Out + C[2].Out, C[0].Out)))
					{
						continue;
					}
					Give(C[0], C[1], C[2], I, 0);
				}
			}

			/** The frame that closes a hole: her own section there, dark, and what sticks out of it. */
			void Close(const Hole& H, int Sticks, bool bWing)
			{
				struct Line { Vec A, B; };
				std::vector<Line> Lines;
				Vec Middle;
				double Long = 0.0;
				const auto Of = [&H](const Vec& P) { return H.Axis == 0 ? P.X : P.Y; };
				Drawn = SkinB;
				for (size_t T = 0; T + 2 < Whole.Triangles.size(); T += 3)
				{
					if (bSheets && Whole.Inks[T / 3] >= LaidA) continue; // (paint has no inside)
					const Vec P[3] = { PointOf(Whole, Whole.Triangles[T]), PointOf(Whole, Whole.Triangles[T + 1]), PointOf(Whole, Whole.Triangles[T + 2]) };
					Vec Met[2];
					int Many = 0;
					for (int K = 0; K < 3 && Many < 2; ++K)
					{
						const Vec& A = P[K];
						const Vec& B = P[(K + 1) % 3];
						const double DA = Of(A) - H.At, DB = Of(B) - H.At;
						if ((DA < 0.0) != (DB < 0.0)) Met[Many++] = A + (B - A) * (DA / (DA - DB));
					}
					if (Many < 2 || Keeps((Met[0] + Met[1]) * 0.5) < 0.0) continue;
					const double L = Length(Met[1] - Met[0]);
					if (L < 1e-5) continue;
					Lines.push_back({ Met[0], Met[1] });
					Middle = Middle + (Met[0] + Met[1]) * (0.5 * L);
					Long += L;
				}
				if (Lines.size() < 3 || Long < 0.2) return;
				Middle = Middle * (1.0 / Long);
				const Vec Way = H.Axis == 0 ? Vec{ H.Looks, 0.0, 0.0 } : Vec{ 0.0, H.Looks, 0.0 };
				const double Rim[3] = { 78.0, 80.0, 70.0 }, Heart_[3] = { 30.0, 31.0, 28.0 };
				Vec Low = Middle, High = Middle;
				for (const Line& L : Lines)
				{
					for (const Vec& P : { L.A, L.B })
					{
						Low = { std::min(Low.X, P.X), std::min(Low.Y, P.Y), std::min(Low.Z, P.Z) };
						High = { std::max(High.X, P.X), std::max(High.Y, P.Y), std::max(High.Z, P.Z) };
					}
					// (a hair inside her skin, so that its edge is never seen through it)
					Flat(Middle, Middle + (L.A - Middle) * 0.985, Middle + (L.B - Middle) * 0.985, Way, Heart_, Rim, Rim);
				}
				// Stringers and longerons round the section, broken off at odd lengths.
				double Next = 0.0, Along = 0.0;
				int Stuck = 0;
				const double Every = Long / std::max(1, Sticks);
				Next = Every * 0.5;
				for (const Line& L : Lines)
				{
					const double Len = Length(L.B - L.A);
					while (Next <= Along + Len && Stuck < Sticks)
					{
						const Vec On = L.A + (L.B - L.A) * ((Next - Along) / Len);
						const Vec In = Middle + (On - Middle) * 0.93;
						const double Out = FrameIn + Heavy * (Chance(Seed, Stuck, 31) < 0.35 ? -0.1 : 0.05 + 0.5 * Chance(Seed, Stuck, 32));
						const Vec Bend = Vec{ Chance(Seed, Stuck, 33) - 0.5, Chance(Seed, Stuck, 34) - 0.5, Chance(Seed, Stuck, 35) - 0.5 } * (0.3 * Heavy);
						Bar(In, In + Way * Out + Bend, 0.022 * Heavy, 0.03 * Heavy, On - Middle);
						++Stuck;
						Next += Every;
					}
					Along += Len;
				}
				if (bWing)
				{
					// A wing's two spars: deep plates across her section, torn off short and long.
					for (int K = 0; K < 2; ++K)
					{
						const double X = High.X - (High.X - Low.X) * (K == 0 ? 0.3 : 0.66);
						double Top = -1e9, Bottom = 1e9;
						for (const Line& L : Lines)
						{
							const double A = L.A.X - X, B = L.B.X - X;
							if ((A < 0.0) == (B < 0.0)) continue;
							const double Z = L.A.Z + (L.B.Z - L.A.Z) * (A / (A - B));
							Top = std::max(Top, Z);
							Bottom = std::min(Bottom, Z);
						}
						if (Top - Bottom < 0.04) continue;
						const Vec From{ X, Middle.Y, 0.5 * (Top + Bottom) };
						const double Out = FrameIn + Heavy * (0.12 + 0.6 * Chance(Seed, K, 41));
						Bar(From, From + Way * Out + Vec{ 0.12 * (Chance(Seed, K, 42) - 0.5), 0.0, 0.2 * (Chance(Seed, K, 43) - 0.5) }, 0.03 * Heavy, 0.42 * (Top - Bottom), Vec{ 0.0, 0.0, 1.0 });
					}
				}
			}

			Mesh Take(Vec& Heart)
			{
				// (its weight taken as its skin's)
				Vec Sum;
				double All = 0.0;
				for (size_t T = 0; T + 2 < Made.Triangles.size(); T += 3)
				{
					const Vec A = PointOf(Made, Made.Triangles[T]), B = PointOf(Made, Made.Triangles[T + 1]), C = PointOf(Made, Made.Triangles[T + 2]);
					const double Area = Length(Cross(B - A, C - A));
					Sum = Sum + (A + B + C) * (Area / 3.0);
					All += Area;
				}
				Heart = All > 0.0 ? Sum * (1.0 / All) : Vec();
				return std::move(Made);
			}

		private:
			const Mesh& Whole;
			Keep Keeps;
			double Stray;
			int Seed;
			double Wound = 1.0;
			double FrameIn = 0.5, Heavy = 1.0; // (how heavy her frame is built: a fighter's stringers thinner and shorter)
			double FineEdge = 0.17, FineBurnt = 0.4; // (the longest edge cut at a tear, and in what is burnt behind it, metres)
			double Burnt = 1.3; // (how far in from a tear her paint is burnt and her skin's inside is drawn, metres)
			bool bSheets = false; // (she wears sheets: what is cut keeps its place on them, and what is new reads the plain one)
			uint8_t Drawn = SkinA; // (what the faces now made are drawn in)
			Mesh Made;
			std::vector<int> Again; // (a point of hers taken as it is: its place in Made)

			/** How her plates are bent near a tear, by the place alone, so that faces that met still meet. */
			Vec Bent(const Vec& P, double In) const
			{
				const double K = Clamp01(1.0 - In / std::min(1.3, Burnt));
				if (K <= 0.0) return P;
				const double Most = 0.13 * K * K;
				return P + Vec{ Noise(P, 0.5, Seed + 5, 0.0), Noise(P, 0.5, Seed + 6, 0.0), Noise(P, 0.5, Seed + 7, 0.0) } * Most;
			}

			/** A point of what is made. Hers: where it was on her, for its place on her sheet; none, one of what is torn open. */
			int Put(const Vec& P, const Vec& Faces, const double* C, const Corner* Hers = nullptr)
			{
				const Vec N = Unit(Faces, Vec{ 0.0, 0.0, 1.0 }); // (a file may hold a point or two with no facing)
				const int At = static_cast<int>(Made.Count());
				for (const double X : { P.X, P.Y, P.Z }) Made.Points.push_back(static_cast<float>(X));
				for (const double X : { N.X, N.Y, N.Z }) Made.Normals.push_back(static_cast<float>(X));
				for (int K = 0; K < 3; ++K) Made.Colours.push_back(static_cast<uint8_t>(std::lround(std::min(255.0, std::max(0.0, C[K])))));
				if (bSheets)
				{
					const Vec Way = Hers ? Hers->Along : Unit(Cross(std::fabs(N.X) < 0.8 ? Vec{ 1.0, 0.0, 0.0 } : Vec{ 0.0, 1.0, 0.0 }, N), Vec{ 1.0, 0.0, 0.0 });
					Made.Sheet.push_back(Hers ? static_cast<float>(Hers->Sheet[0]) : Whole.Plain[0]);
					Made.Sheet.push_back(Hers ? static_cast<float>(Hers->Sheet[1]) : Whole.Plain[1]);
					for (const double X : { Way.X, Way.Y, Way.Z, Hers ? Hers->Side : 1.0 }) Made.Along.push_back(static_cast<float>(X));
				}
				return At;
			}

			void Face(int A, int B, int C, uint8_t In)
			{
				Made.Triangles.push_back(A);
				Made.Triangles.push_back(B);
				Made.Triangles.push_back(C);
				if (bSheets) Made.Inks.push_back(In);
			}

			/** One face looking Way, wound as hers are. */
			void Flat(const Vec& A, const Vec& B, const Vec& C, const Vec& Way, const double* CA, const double* CB, const double* CC)
			{
				const bool bTurned = Wound * Dot(Cross(C - A, B - A), Way) < 0.0;
				const int I = Put(A, Way, CA), J = Put(B, Way, CB), K = Put(C, Way, CC);
				if (bTurned) Face(I, K, J, SkinB);
				else Face(I, J, K, SkinB);
			}

			void Bar(const Vec& From, const Vec& To, double Thick, double Deep, const Vec& Upward)
			{
				const Vec Way = Unit(To - From, Vec{ 1.0, 0.0, 0.0 });
				const Vec Side = Unit(Cross(Way, Upward), Vec{ 0.0, 0.0, 1.0 });
				const Vec Up = Unit(Cross(Side, Way), Vec{ 0.0, 0.0, 1.0 });
				const double Dark[3] = { 34.0, 34.0, 31.0 }, Bright[3] = { 88.0, 88.0, 84.0 };
				const Vec S = Side * Thick, U = Up * Deep;
				const Vec Ring[4] = { S + U, U - S, (S + U) * -1.0, S - U };
				for (int K = 0; K < 4; ++K)
				{
					const Vec A = Ring[K], B = Ring[(K + 1) % 4];
					const Vec N = Unit(A + B, Up);
					Flat(From + A, From + B, To + B * 0.8, N, Dark, Dark, Bright);
					Flat(From + A, To + B * 0.8, To + A * 0.8, N, Dark, Bright, Bright);
				}
				Flat(To + Ring[0] * 0.8, To + Ring[1] * 0.8, To + Ring[2] * 0.8, Way, Bright, Bright, Bright);
				Flat(To + Ring[0] * 0.8, To + Ring[2] * 0.8, To + Ring[3] * 0.8, Way, Bright, Bright, Bright);
			}

			void Give(const Corner& A, const Corner& B, const Corner& C, const int* Own, int Depth)
			{
				const Vec Mid = (A.At + B.At + C.At) * (1.0 / 3.0);
				const double Reach = std::max({ Length(A.At - Mid), Length(B.At - Mid), Length(C.At - Mid) });
				const double In = Keeps(Mid);
				if (In < -(Reach + 2.0 * Stray)) return;
				const double EdgeA = Length(B.At - C.At), EdgeB = Length(C.At - A.At), EdgeC = Length(A.At - B.At);
				const double Longest = std::max({ EdgeA, EdgeB, EdgeC });
				if (In - Reach - Stray > Burnt)
				{
					if (Own)
					{
						int I[3];
						for (int K = 0; K < 3; ++K)
						{
							int& Known = Again[static_cast<size_t>(Own[K])];
							const Corner& Q = K == 0 ? A : K == 1 ? B : C;
							if (Known < 0) Known = Put(Q.At, Q.Out, Q.Colour, &Q);
							I[K] = Known;
						}
						Face(I[0], I[1], I[2], Drawn);
					}
					else
					{
						const int I = Put(A.At, A.Out, A.Colour, &A), J = Put(B.At, B.Out, B.Colour, &B), K = Put(C.At, C.Out, C.Colour, &C);
						Face(I, J, K, Drawn);
					}
					return;
				}
				const double Most = std::fabs(In) < Reach + 2.0 * Stray ? FineEdge : FineBurnt;
				if (Longest > Most && Depth < 18)
				{
					// (halved across its longest edge, turning as it was)
					const Corner& P = EdgeA >= EdgeB && EdgeA >= EdgeC ? A : EdgeB >= EdgeC ? B : C;
					const Corner& Q = &P == &A ? B : &P == &B ? C : A;
					const Corner& R = &P == &A ? C : &P == &B ? A : B;
					const Corner M = Corner::Between(Q, R, 0.5);
					Give(P, Q, M, nullptr, Depth + 1);
					Give(P, M, R, nullptr, Depth + 1);
					return;
				}
				const std::array<Corner, 3> Three{ A, B, C };
				const double D[3] = { Keeps(A.At), Keeps(B.At), Keeps(C.At) };
				std::array<Corner, 4> Left;
				double Into[4] = { 0.0, 0.0, 0.0, 0.0 };
				int Many = 0;
				for (int K = 0; K < 3; ++K)
				{
					const int L = (K + 1) % 3;
					const size_t KK = static_cast<size_t>(K), LL = static_cast<size_t>(L);
					if (D[K] >= 0.0)
					{
						Into[Many] = D[K];
						Left[static_cast<size_t>(Many++)] = Three[KK];
					}
					if ((D[K] >= 0.0) != (D[L] >= 0.0))
					{
						Into[Many] = 0.0;
						Left[static_cast<size_t>(Many++)] = Corner::Between(Three[KK], Three[LL], D[K] / (D[K] - D[L]));
					}
				}
				if (Many < 3) return;
				const bool bInside = Drawn < LaidA; // (paint laid over her has none)
				int Outer[4] = { 0, 0, 0, 0 }, Inner[4] = { 0, 0, 0, 0 };
				for (int K = 0; K < Many; ++K)
				{
					const Corner& Q = Left[static_cast<size_t>(K)];
					const Vec P = Bent(Q.At, Into[K]);
					double Paint[3], Bare[3];
					Wear(Q, Into[K], Paint, Bare);
					Outer[K] = Put(P, Q.Out, Paint, &Q);
					Inner[K] = bInside ? Put(P - Q.Out * 0.007, Q.Out * -1.0, Bare) : 0;
				}
				for (int K = 1; K + 1 < Many; ++K)
				{
					Face(Outer[0], Outer[K], Outer[K + 1], Drawn);
					if (bInside) Face(Inner[0], Inner[K + 1], Inner[K], SkinB);
				}
			}

			/** Her paint burnt toward the tear, its last few centimetres torn to bright metal here and there; and her skin's inside. */
			void Wear(const Corner& Q, double In, double* Paint, double* Bare) const
			{
				const double Patch = Noise(Q.At, 0.8, Seed + 11, 0.0), Small = Noise(Q.At, 0.19, Seed + 12, 0.0);
				// (over by the end of what is cut fine for it, so that no line shows where her paint goes on as it was)
				const double Fades = Clamp01(1.6 * (1.0 - In / Burnt));
				const double Soot = Fades * Clamp01(1.3 * std::exp(-In / (0.42 * Burnt)) + 0.5 * Patch * std::exp(-In / Burnt) + 0.15 * Small * std::exp(-In / 0.5) - 0.12);
				const double Shine = In < 0.03 && Small > 0.15 ? 0.6 : 0.0;
				// (where her sheet has her paint her own colour is white, laid over it: the same soot is less dark there)
				const bool bPicture = bSheets && Drawn < LaidA && std::min({ Q.Colour[0], Q.Colour[1], Q.Colour[2] }) > 250.0;
				const double Black[3] = { 27.0, 25.0, 23.0 }, Over[3] = { 66.0, 62.0, 57.0 }, Metal[3] = { 158.0, 160.0, 160.0 }, Primer[3] = { 104.0, 107.0, 86.0 };
				const double Deep = 0.35 + 0.65 * std::exp(-In / 0.45);
				const double Sooty = Clamp01(0.45 + 0.6 * Patch);
				for (int K = 0; K < 3; ++K)
				{
					Paint[K] = Q.Colour[K] + ((bPicture ? Over[K] : Black[K]) - Q.Colour[K]) * 0.92 * Soot;
					Paint[K] += (Metal[K] - Paint[K]) * Shine;
					Bare[K] = (Primer[K] + (Black[K] - Primer[K]) * 0.7 * Sooty) * Deep;
					Bare[K] += (Metal[K] - Bare[K]) * Shine;
				}
			}
		};

		/** A list of faces of a painted aircraft's file, whose corners run the other way round to the scene's: Into's from First. */
		void Wind(Mesh& Into, const std::vector<uint32_t>& Corners, int First, uint8_t In)
		{
			for (size_t T = 0; T + 2 < Corners.size(); T += 3)
			{
				const int A = First + static_cast<int>(Corners[T]), B = First + static_cast<int>(Corners[T + 1]), C = First + static_cast<int>(Corners[T + 2]);
				if (A == B || B == C || C == A) continue;
				for (const int K : { A, C, B }) Into.Triangles.push_back(K);
				Into.Inks.push_back(In);
			}
		}

		/** Blades in plain paint added to a piece: on one that wears sheets they read its plain place. */
		void Add(Mesh& Into, const Mesh& Blades)
		{
			const int First = static_cast<int>(Into.Count());
			Into.Points.insert(Into.Points.end(), Blades.Points.begin(), Blades.Points.end());
			Into.Normals.insert(Into.Normals.end(), Blades.Normals.begin(), Blades.Normals.end());
			Into.Colours.insert(Into.Colours.end(), Blades.Colours.begin(), Blades.Colours.end());
			for (const int K : Blades.Triangles) Into.Triangles.push_back(First + K);
			if (!Into.Painted()) return;
			for (size_t K = 0; K < Blades.Count(); ++K)
			{
				const Vec N{ Blades.Normals[K * 3], Blades.Normals[K * 3 + 1], Blades.Normals[K * 3 + 2] };
				const Vec Way = Unit(Cross(std::fabs(N.X) < 0.8 ? Vec{ 1.0, 0.0, 0.0 } : Vec{ 0.0, 1.0, 0.0 }, N), Vec{ 1.0, 0.0, 0.0 });
				Into.Sheet.insert(Into.Sheet.end(), { Into.Plain[0], Into.Plain[1] });
				for (const double X : { Way.X, Way.Y, Way.Z, 1.0 }) Into.Along.push_back(static_cast<float>(X));
			}
			Into.Inks.insert(Into.Inks.end(), Blades.Triangles.size() / 3, static_cast<uint8_t>(SkinB));
		}

		/** Her top at a place seen from above: how high, and the way it faces. False: nothing of her there. */
		bool TopAt(const Mesh& M, double X, double Y, Vec& At, Vec& Out)
		{
			double Best = -1e9;
			for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
			{
				const Vec A = PointOf(M, M.Triangles[T]), B = PointOf(M, M.Triangles[T + 1]), C = PointOf(M, M.Triangles[T + 2]);
				if (std::min({ A.X, B.X, C.X }) > X || std::max({ A.X, B.X, C.X }) < X || std::min({ A.Y, B.Y, C.Y }) > Y || std::max({ A.Y, B.Y, C.Y }) < Y) continue;
				const double D = (B.Y - C.Y) * (A.X - C.X) + (C.X - B.X) * (A.Y - C.Y);
				if (std::fabs(D) < 1e-9) continue;
				const double U = ((B.Y - C.Y) * (X - C.X) + (C.X - B.X) * (Y - C.Y)) / D, V = ((C.Y - A.Y) * (X - C.X) + (A.X - C.X) * (Y - C.Y)) / D;
				if (U < 0.0 || V < 0.0 || U + V > 1.0) continue;
				const double Z = U * A.Z + V * B.Z + (1.0 - U - V) * C.Z;
				if (Z <= Best) continue;
				Best = Z;
				At = { X, Y, Z };
				Out = Unit(Cross(C - A, B - A), Vec{ 0.0, 0.0, 1.0 });
				Out = Out.Z < 0.0 ? Out * -1.0 : Out; // (her top looks up, however her file winds)
			}
			return Best > -1e8;
		}

		/** Her wing's section a way out from her middle, between her tail's break and her nose: its hindmost and foremost. */
		bool ChordAt(const Mesh& M, const Size& Of, double Y, double& Behind, double& Before)
		{
			Behind = 1e9;
			Before = -1e9;
			const double Tail_ = TailBreak(Of);
			for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
			{
				for (int K = 0; K < 3; ++K)
				{
					const Vec A = PointOf(M, M.Triangles[T + static_cast<size_t>(K)]), B = PointOf(M, M.Triangles[T + static_cast<size_t>((K + 1) % 3)]);
					if ((A.Y < Y) == (B.Y < Y)) continue;
					const double X = A.X + (B.X - A.X) * ((Y - A.Y) / (B.Y - A.Y));
					if (X < Tail_) continue;
					Behind = std::min(Behind, X);
					Before = std::max(Before, X);
				}
			}
			return Before > Behind + 0.2;
		}
	}

	Size SizeOf(const Mesh& Whole)
	{
		if (Whole.Count() == 0) return Size();
		double Left = 1e9, Right = -1e9, Ahead = -1e9, Astern = 1e9;
		for (size_t K = 0; K < Whole.Count(); ++K)
		{
			const Vec P = PointOf(Whole, static_cast<int>(K));
			Left = std::min(Left, P.Y);
			Right = std::max(Right, P.Y);
			Ahead = std::max(Ahead, P.X);
			Astern = std::min(Astern, P.X);
		}
		Size Of;
		Of.Span = std::max(1.0, Right - Left);
		Of.Ahead = Ahead;
		Of.Astern = Astern;
		return Of;
	}

	double WingBreak(const Size& Of, double Share)
	{
		return Of.Span * std::min(0.36, std::max(0.15, Share));
	}

	double TailBreak(const Size& Of)
	{
		return Of.Astern + 0.29 * Of.Long();
	}

	void TakeHull(Mesh& Into, const AirHullPack::Hull& Hull, int Level, const Vec& Middle)
	{
		const size_t L = static_cast<size_t>(std::min(AirHullPack::Levels - 1, std::max(0, Level)));
		Into.Plain[0] = Hull.White[0];
		Into.Plain[1] = Hull.White[1];
		for (const AirHullPack::Group& Each : Hull.Groups)
		{
			for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind)
			{
				const AirHullPack::Piece& From = Each.Of[L][Kind];
				const int First = static_cast<int>(Into.Count());
				for (size_t K = 0; K < From.Points(); ++K)
				{
					for (const double X : { From.At[K * 3] - Middle.X, From.At[K * 3 + 1] - Middle.Y, From.At[K * 3 + 2] - Middle.Z }) Into.Points.push_back(static_cast<float>(X));
					for (size_t Q = 0; Q < 3; ++Q) Into.Normals.push_back(static_cast<float>(From.Out[K * 4 + Q] / 32767.0));
					for (size_t Q = 0; Q < 3; ++Q) Into.Colours.push_back(From.Colour[K * 4 + Q]);
					for (size_t Q = 0; Q < 2; ++Q) Into.Sheet.push_back(From.Uv[K * 2 + Q]);
					for (size_t Q = 0; Q < 3; ++Q) Into.Along.push_back(static_cast<float>(From.Along[K * 4 + Q] / 32767.0));
					Into.Along.push_back(From.Along[K * 4 + 3] < 0 ? -1.f : 1.f);
				}
				Wind(Into, From.Corners, First, static_cast<uint8_t>(Kind == 0 ? SkinA : SkinB));
			}
		}
	}

	void TakeInk(Mesh& Into, const AirHullPack::Ink& Laid, int Level, const Vec& Middle)
	{
		for (int Kind = 0; Kind < 2; ++Kind)
		{
			const AirHullPack::Ink::Laid& From = Laid.Of[Kind];
			const int First = static_cast<int>(Into.Count());
			for (size_t K = 0; K < From.At.size(); ++K)
			{
				const AirHullPack::V3 At = From.At[K] + From.Out[K] * AirHullPack::LiftOf(Level, From.Over[K]);
				for (const double X : { At.X - Middle.X, At.Y - Middle.Y, At.Z - Middle.Z }) Into.Points.push_back(static_cast<float>(X));
				for (const double X : { From.Out[K].X, From.Out[K].Y, From.Out[K].Z }) Into.Normals.push_back(static_cast<float>(X));
				for (size_t Q = 0; Q < 3; ++Q) Into.Colours.push_back(From.Colour[K * 3 + Q]);
				for (size_t Q = 0; Q < 2; ++Q) Into.Sheet.push_back(From.Uv[K * 2 + Q]);
				for (const double X : { From.Along[K].X, From.Along[K].Y, From.Along[K].Z }) Into.Along.push_back(static_cast<float>(X));
				Into.Along.push_back(From.Side[K] < 0.f ? -1.f : 1.f);
			}
			Wind(Into, From.Corners, First, static_cast<uint8_t>(Kind == 0 ? LaidA : LaidB));
		}
	}

	std::vector<Mesh> ByInk(const Mesh& Painted)
	{
		std::vector<Mesh> Out(InksAll);
		std::vector<int> Place(Painted.Count(), -1);
		for (int In = 0; In < InksAll; ++In)
		{
			Mesh& Into = Out[static_cast<size_t>(In)];
			std::fill(Place.begin(), Place.end(), -1);
			for (size_t T = 0; T < Painted.Inks.size(); ++T)
			{
				if (Painted.Inks[T] != In) continue;
				for (size_t C = 0; C < 3; ++C)
				{
					const size_t From = static_cast<size_t>(Painted.Triangles[T * 3 + C]);
					if (Place[From] < 0)
					{
						Place[From] = static_cast<int>(Into.Count());
						const auto Copy = [From](const auto& List, auto& To, size_t Each)
						{
							for (size_t Q = 0; Q < Each; ++Q) To.push_back(List[From * Each + Q]);
						};
						Copy(Painted.Points, Into.Points, 3);
						Copy(Painted.Normals, Into.Normals, 3);
						Copy(Painted.Colours, Into.Colours, 3);
						Copy(Painted.Sheet, Into.Sheet, 2);
						Copy(Painted.Along, Into.Along, 4);
					}
					Into.Triangles.push_back(Place[From]);
				}
				Into.Inks.push_back(Painted.Inks[T]);
			}
		}
		return Out;
	}

	Mesh CutPart(const Mesh& Whole, int Mask, double Share, Vec& Heart, const std::vector<Screw>& Screws)
	{
		const Size Of = SizeOf(Whole);
		const double Wing = WingBreak(Of, Share), Tail_ = TailBreak(Of), FrameIn = FrameOf(Of);
		const double Stray = std::min(0.45, std::max(0.22, 0.02 * Of.Span));
		// (one tear, the same on both its sides, so that what falls fits what is left)
		const auto Lost = [Wing, Tail_, Stray, Mask](const Vec& P)
		{
			const double Rag = Ragged(P, Stray, 3);
			const double Behind = Tail_ + Rag - P.X;                    // over 0: her tail
			const double Out = std::fabs(P.Y) - Wing - Rag;             // over 0: a wing, ahead of that
			const bool bTail = (Mask & Tail) != 0, bBody = (Mask & Body) != 0, bWing = (Mask & (P.Y > 0.0 ? Starboard : Port)) != 0;
			// (where two parts of one piece meet there is no tear, and nothing is burnt)
			constexpr double Whole_ = 1000.0;
			if (bBody && bTail) return bWing ? Whole_ : std::max(-Out, Behind);
			if (bBody) return bWing ? -Behind : std::min(-Out, -Behind);
			double In = -Whole_;
			if (bTail) In = std::max(In, Behind);
			if (bWing) In = std::max(In, std::min(Out, -Behind));
			return In;
		};
		Cutter Cut(Whole, Lost, Stray, 3);
		Cut.Skin(nullptr);
		const bool bBody = (Mask & Body) != 0, bTail = (Mask & Tail) != 0;
		for (const int Side : { Starboard, Port })
		{
			const double Hand = Side == Starboard ? 1.0 : -1.0;
			const bool bWing = (Mask & Side) != 0;
			if (bWing && !bBody) Cut.Close(Hole{ 1, Hand * (Wing + FrameIn), -Hand }, 9, true);
			if (!bWing && bBody) Cut.Close(Hole{ 1, Hand * (Wing - FrameIn), Hand }, 9, true);
		}
		if (bTail && !bBody) Cut.Close(Hole{ 0, Tail_ - FrameIn, 1.0 }, 14, false);
		if (!bTail && bBody) Cut.Close(Hole{ 0, Tail_ + FrameIn, -1.0 }, 14, false);
		Mesh Made = Cut.Take(Heart);
		for (const Screw& Each : Screws)
		{
			const int Where = Each.Hub.X < Tail_ ? Tail : std::fabs(Each.Hub.Y) < Wing ? Body : Each.Hub.Y > 0.0 ? Starboard : Port;
			if ((Mask & Where) != 0) Add(Made, Each.Blades);
		}
		return Made;
	}

	Mesh CutScrap(const Mesh& Whole, int Kind, int Variant, Vec& Heart)
	{
		const Size Of = SizeOf(Whole);
		const double FrameIn = FrameOf(Of);
		const int Seed = 101 + 17 * Kind + 131 * Variant;
		const double Hand = Variant % 2 == 0 ? 1.0 : -1.0;
		if (Kind == Nose)
		{
			const double From = Of.Ahead - Of.Long() * 0.19, Half = Of.Span * 0.09, Stray = 0.24;
			Cutter Cut(Whole, [From, Half, Stray, Seed](const Vec& P) { return std::min(P.X - From, Half - std::fabs(P.Y)) - Ragged(P, Stray, Seed); }, Stray, Seed);
			Cut.Skin(nullptr);
			Cut.Close(Hole{ 0, From + FrameIn, -1.0 }, 12, false);
			return Cut.Take(Heart);
		}
		if (Kind == Slab)
		{
			// (a length of her wing, both its skins and what is between them)
			const double From = Of.Span * (0.2 + 0.055 * Variant), Wide = std::min(3.2, Of.Span * 0.11), Tail_ = TailBreak(Of), Stray = 0.24;
			double Behind = 0.0, Before = 0.0;
			if (!ChordAt(Whole, Of, Hand * (From + 0.5 * Wide), Behind, Before))
			{
				Behind = Tail_;
				Before = Of.Ahead;
			}
			// (now her leading edge, now her trailing one)
			const double Chord = Before - Behind;
			const double Rear = Variant < 2 ? Before - 0.62 * Chord : Tail_, Front = Variant < 2 ? Of.Ahead + 1.0 : Behind + 0.6 * Chord;
			Cutter Cut(Whole, [=](const Vec& P)
			{
				const double Y = Hand * P.Y;
				return std::min({ Y - From, From + Wide - Y, P.X - Rear, Front - P.X }) - Ragged(P, Stray, Seed);
			}, Stray, Seed);
			Cut.Skin(nullptr);
			Cut.Close(Hole{ 1, Hand * (From + 0.55 * FrameIn), -Hand }, 4, true);
			Cut.Close(Hole{ 1, Hand * (From + Wide - 0.55 * FrameIn), Hand }, 4, true);
			return Cut.Take(Heart);
		}
		// (a panel of her skin: about a place on top of her, out on a wing or on her back)
		const double Y = Variant == 3 ? 0.0 : Hand * Of.Span * (0.16 + 0.09 * Variant);
		double Behind = 0.0, Before = 0.0;
		const bool bWing = Variant != 3 && ChordAt(Whole, Of, Y, Behind, Before);
		const double X = bWing ? Behind + (0.38 + 0.08 * Variant) * (Before - Behind) : TailBreak(Of) + 0.05 * Of.Long();
		Vec On, Out;
		if (!TopAt(Whole, X, Y, On, Out) || Out.Z <= 0.0)
		{
			On = { X, Y, 0.0 };
			Out = { 0.0, 0.0, 1.0 };
		}
		const double Long = 0.62, Wide = 0.4, Stray = 0.2, Turn = 0.7 * (Chance(Variant, 7, 7) - 0.5);
		const double Cos = std::cos(Turn), Sin = std::sin(Turn);
		Cutter Cut(Whole, [=](const Vec& P)
		{
			const Vec D = P - On;
			const double A = D.X * Cos + D.Y * Sin, B = D.Y * Cos - D.X * Sin;
			return std::min({ Long - std::fabs(A), Wide + 0.2 - std::fabs(B), 0.45 - std::fabs(Dot(D, Out)) }) - Ragged(P, Stray, Seed);
		}, Stray, Seed);
		Cut.Skin([Out](const Vec& N) { return Dot(N, Out) > 0.45; });
		return Cut.Take(Heart);
	}

	int ScrapOf(double OverSpan, int Slot)
	{
		return OverSpan < 0.1 ? Panel : Slot == 5 ? Nose : Slab;
	}

	Swing SwingOf(int Mask, bool bFlutters, double Spin, double Age)
	{
		const double T = std::max(0.0, Age);
		// (it gathers its turning over the first second or so, never all at once)
		const auto Gathering = [T](double Most, double Within) { return Most * (T - Within * (1.0 - std::exp(-T / Within))); };
		const double Way = Spin < 3.0 ? -1.0 : 1.0;
		Swing S;
		if ((Mask & Body) != 0)
		{
			// (her nose drops, and she rolls as she goes down)
			S.Over = -1.15 * (1.0 - std::exp(-T / 1.7)) - Gathering(0.05 + 0.02 * Spin, 2.0);
			S.Roll = Gathering(Way * (0.35 + 0.08 * Spin), 1.2);
			S.Round = Gathering(0.25 * Way, 1.5);
		}
		else if ((Mask & (Starboard | Port)) != 0)
		{
			// (its own lift folds a wing up over her, and then it turns over and over about its span)
			const double Side = (Mask & Starboard) != 0 ? 1.0 : -1.0;
			S.Roll = -Side * (1.15 * (1.0 - std::exp(-T / 0.55)) + Gathering(0.3, 1.0));
			S.Over = Gathering(bFlutters ? 1.5 + 0.22 * Spin : 2.4 + 0.3 * Spin, 0.9);
			S.Round = Side * Gathering(0.5, 1.2);
		}
		else if ((Mask & Tail) != 0)
		{
			S.Over = Gathering(bFlutters ? 0.8 + 0.12 * Spin : 1.7 + 0.3 * Spin, 0.5);
			S.Roll = Gathering(Way * (bFlutters ? 0.35 : 0.8), 0.6);
			S.Round = Gathering(-0.4 * Way, 0.8);
		}
		else
		{
			// (a scrap tumbles at once, any way)
			S.Over = Gathering(1.6 + 0.9 * Spin, 0.15);
			S.Roll = Gathering(Way * (1.1 + 0.4 * std::fmod(Spin * 7.3, 3.0)), 0.15);
			S.Round = Gathering(0.8 * std::sin(Spin * 5.1), 0.3);
		}
		return S;
	}
}
