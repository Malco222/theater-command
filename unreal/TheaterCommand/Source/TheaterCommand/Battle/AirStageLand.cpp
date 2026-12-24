#include "AirStageLand.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace AirStageLand
{
	namespace
	{
		inline double Clamp01(double V) { return V < 0.0 ? 0.0 : V > 1.0 ? 1.0 : V; }
		inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		inline double SmoothStep(double A, double B, double V)
		{
			const double T = Clamp01((V - A) / (B - A));
			return T * T * (3.0 - 2.0 * T);
		}
		inline uint64_t Mix(uint64_t H)
		{
			H ^= H >> 30;
			H *= 0xbf58476d1ce4e5b9ull;
			H ^= H >> 27;
			H *= 0x94d049bb133111ebull;
			return H ^ (H >> 31);
		}
		/** A number from 0 to 1 by a place in a grid and a seed, always the same one. */
		inline double Unit(int64_t X, int64_t Y, uint64_t S)
		{
			return static_cast<double>(Mix(static_cast<uint64_t>(X) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(Y) * 0xC2B2AE3D27D4EB4Full ^ Mix(S)) >> 11) * (1.0 / 9007199254740992.0);
		}
		inline int64_t Floor(double V) { return static_cast<int64_t>(std::floor(V)); }
		/** Smooth noise, about -1 to 1. */
		double Noise(double X, double Y, uint64_t S)
		{
			const double FX = std::floor(X), FY = std::floor(Y);
			const double TX = X - FX, TY = Y - FY;
			const double U = TX * TX * (3.0 - 2.0 * TX), V = TY * TY * (3.0 - 2.0 * TY);
			const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY);
			return 2.0 * Lerp(Lerp(Unit(I, J, S), Unit(I + 1, J, S), U), Lerp(Unit(I, J + 1, S), Unit(I + 1, J + 1, S), U), V) - 1.0;
		}
		double Fbm(double X, double Y, uint64_t S, int Octaves)
		{
			double Sum = 0.0, Amp = 0.5, Norm = 0.0;
			for (int K = 0; K < Octaves; ++K)
			{
				Sum += Amp * Noise(X, Y, S + static_cast<uint64_t>(K) * 7919u);
				Norm += Amp;
				const double NX = X * 1.6 - Y * 1.2, NY = X * 1.2 + Y * 1.6; // (twice as fine, turned 37 degrees: no grid shows)
				X = NX + 17.3;
				Y = NY - 9.1;
				Amp *= 0.5;
			}
			return Sum / Norm;
		}

		/** How much of a point T wide lies inside an edge, D past it (under 0: inside). */
		inline double Cover(double D, double T) { return Clamp01((0.5 * T - D) / T); }
		/** The share of a point T wide that a line Half each side holds, its middle D away. */
		inline double Line(double D, double Half, double T) { return Clamp01((std::min(D + Half, 0.5 * T) - std::max(D - Half, -0.5 * T)) / T); }
		/** How much a pattern Size wide still shows at T a point. */
		inline double Shows(double Size, double T) { return Clamp01((Size / T - 0.7) / 1.3); }
		/** How far a point is from the nearest line of a set Pitch apart. */
		inline double Rule(double V, double Pitch) { return std::fabs(V - Pitch * std::round(V / Pitch)); }

		struct Ink
		{
			double R = 0.0, G = 0.0, B = 0.0;
		};
		inline Ink Over(const Ink& A, const Ink& B, double T)
		{
			T = Clamp01(T);
			return Ink{ Lerp(A.R, B.R, T), Lerp(A.G, B.G, T), Lerp(A.B, B.B, T) };
		}
		inline Ink Bright(const Ink& A, double F) { return Ink{ A.R * F, A.G * F, A.B * F }; }
		inline double Luma(const Ink& C) { return 0.299 * C.R + 0.587 * C.G + 0.114 * C.B; }

		// ---- The paints (sRGB): the red earth of Oahu's middle, and what grew on it in the 1940s. ------------------------
		constexpr Ink Earth{ 122, 70, 48 }, Dust{ 152, 100, 72 }, Trash{ 134, 116, 88 };
		constexpr Ink CaneTall{ 88, 108, 52 }, CaneYoung{ 106, 124, 62 }, Tassel{ 146, 138, 112 };
		constexpr Ink Pineapple{ 92, 106, 82 }, Meadow{ 114, 116, 72 }, Lawn{ 102, 117, 68 };
		constexpr Ink Leaf{ 62, 84, 44 }, LeafPale{ 108, 122, 78 }, LeafWarm{ 88, 98, 50 }, Ironwood{ 72, 84, 60 };
		constexpr Ink Water{ 66, 84, 84 }, Tarmac{ 94, 90, 85 };

		/** What the map has round a stage's field that no pattern would lay there: metres east and north of the stage's origin. */
		struct Way
		{
			double Half;                                // its half width, metres
			std::vector<std::array<double, 2>> Points;
		};
		struct Town
		{
			double X, Y, Long, Wide, Turn; // its middle, its half length and half width, its streets' lie (radians)
		};
		struct Plan
		{
			std::vector<Way> Waters, Roads;
			std::vector<Town> Towns;
		};
		const Plan& PlanOf(const std::string& Stage)
		{
			// Oahu's middle, by the map: Wahiawa two and a half kilometres north-east of Wheeler Field, the two arms of the
			// reservoir round it in their gulches, the road north from Pearl Harbor past the field's end.
			static const Plan Oahu = {
				{ { 46.0, { { -10130, 14360 }, { -9700, 14090 }, { -9300, 13980 }, { -8700, 14110 }, { -8170, 14200 } } },
				  { 30.0, { { -8170, 14200 }, { -7600, 14090 }, { -7130, 13980 }, { -6600, 14130 }, { -6100, 14360 }, { -5300, 14480 } } },
				  { 40.0, { { -10130, 14360 }, { -9900, 14900 }, { -9620, 15480 }, { -9000, 15900 }, { -8380, 16030 } } },
				  { 24.0, { { -8380, 16030 }, { -7600, 16240 }, { -6820, 16140 }, { -5900, 16420 }, { -4900, 16500 } } } },
				{ { 5.0, { { -6900, 9400 }, { -7300, 11000 }, { -7360, 12180 }, { -7010, 13300 }, { -7080, 14300 }, { -7194, 15116 }, { -7560, 16100 }, { -7800, 17600 }, { -8300, 19400 } } } },
				{ { -7194, 15116, 640, 470, 0.35 } },
			};
			static const Plan None;
			return Stage == "oahu" ? Oahu : None;
		}
		/** How far a point is from a way, and its half width there (a little ragged for water). */
		double Off(const Way& W, double X, double Y)
		{
			double Best = 1e18;
			for (size_t K = 0; K + 1 < W.Points.size(); ++K)
			{
				const double AX = W.Points[K][0], AY = W.Points[K][1], DX = W.Points[K + 1][0] - AX, DY = W.Points[K + 1][1] - AY;
				const double T = Clamp01(((X - AX) * DX + (Y - AY) * DY) / std::max(1e-9, DX * DX + DY * DY));
				Best = std::min(Best, std::hypot(X - AX - T * DX, Y - AY - T * DY));
			}
			return Best;
		}

		enum class Crop : uint8_t { Cane, Pine, Pasture };
		/** One estate field: the ground nearest its Site of all sites; its rows' lie, what grows there. */
		struct Region
		{
			double X = 0.0, Y = 0.0, Cos = 1.0, Sin = 0.0;
			Crop Grows = Crop::Cane;
			double Age = 0.0; // 0 to 1: how far on (pineapple: ploughed, planted, grown)
			bool bCamp = false;
			uint64_t Key = 0;
		};
		constexpr double Across = 560.0; // the fields' size, metres

		struct Point
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			double NX = 0.0, NY = 0.0, NZ = 0.0;
			Ink Paint;
		};
		struct Hit
		{
			int Triangle = -1;
			double A = 0.0, B = 0.0, C = 0.0;
		};
	}

	struct Near::Impl
	{
		Given From;
		double Cos = 1.0, Sin = 0.0;
		double SunDX = 0.7, SunDY = 0.7, TanSun = 0.33;
		std::vector<Point> Points;
		std::vector<int> Tris;
		// (the triangles by the cells their boxes touch: which to ask for a point)
		static constexpr double Cell = 150.0;
		int Side = 0;
		double Low[2] = { 0.0, 0.0 };
		std::vector<int> First, Held;
		// (the estates' fields, over the stage)
		int64_t RegionI = 0, RegionJ = 0;
		int RegionsWide = 0;
		std::vector<Region> Regions;
		const Plan* Map = nullptr;

		void ToStage(double X, double Y, double& E, double& N) const
		{
			const double DX = X - From.TargetX, DY = Y - From.TargetY;
			E = From.AimX + DX * Cos + DY * Sin;
			N = From.AimY - DX * Sin + DY * Cos;
		}

		explicit Impl(const Given& Whose) : From(Whose), Cos(std::cos(Whose.Turn)), Sin(std::sin(Whose.Turn)), Map(&PlanOf(Whose.Stage))
		{
			const double Flat = std::hypot(From.SunX, From.SunY);
			SunDX = Flat > 1e-9 ? From.SunX / Flat : 0.0;
			SunDY = Flat > 1e-9 ? From.SunY / Flat : 1.0;
			TanSun = std::max(0.08, From.SunZ / std::max(1e-6, Flat));
			Low[0] = From.X - Reach;
			Low[1] = From.Y - Reach;
			Side = static_cast<int>(std::ceil(2.0 * Reach / Cell));
			if (From.Land)
			{
				Take(*From.Land);
			}
			Lay();
		}

		void Take(const AirGround::Drawn& Land)
		{
			// The stage's points on the board, those of the triangles that reach into the box; each point's normal the mean of
			// all its triangles', as the scene lights the stage (AAirStage::BuildGround).
			const size_t N = std::min(std::min(Land.X.size(), Land.Y.size()), std::min(Land.Z.size(), Land.Colours.size()));
			std::vector<int> Now(N, -1);
			std::vector<Point> All(N);
			for (size_t K = 0; K < N; ++K)
			{
				const double DX = Land.X[K] - From.AimX, DY = Land.Y[K] - From.AimY;
				All[K].X = From.TargetX + DX * Cos - DY * Sin;
				All[K].Y = From.TargetY + DX * Sin + DY * Cos;
				All[K].Z = Land.Z[K];
				All[K].Paint = Ink{ static_cast<double>(Land.Colours[K].R), static_cast<double>(Land.Colours[K].G), static_cast<double>(Land.Colours[K].B) };
			}
			std::vector<std::array<int, 3>> Kept;
			for (size_t T = 0; T + 2 < Land.Tris.size(); T += 3)
			{
				const std::array<int, 3> I = { Land.Tris[T], Land.Tris[T + 1], Land.Tris[T + 2] };
				if (std::any_of(I.begin(), I.end(), [N](int V) { return V < 0 || static_cast<size_t>(V) >= N; })) continue;
				Point& A = All[static_cast<size_t>(I[0])];
				Point& B = All[static_cast<size_t>(I[1])];
				Point& C = All[static_cast<size_t>(I[2])];
				double NX = (B.Y - A.Y) * (C.Z - A.Z) - (B.Z - A.Z) * (C.Y - A.Y), NY = (B.Z - A.Z) * (C.X - A.X) - (B.X - A.X) * (C.Z - A.Z);
				double NZ = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
				if (NZ < 0.0) { NX = -NX; NY = -NY; NZ = -NZ; }
				if (NZ < 1e-6) continue;
				for (Point* P : { &A, &B, &C }) { P->NX += NX; P->NY += NY; P->NZ += NZ; }
				const double X0 = std::min({ A.X, B.X, C.X }), X1 = std::max({ A.X, B.X, C.X }), Y0 = std::min({ A.Y, B.Y, C.Y }), Y1 = std::max({ A.Y, B.Y, C.Y });
				if (X1 < Low[0] || Y1 < Low[1] || X0 > Low[0] + 2.0 * Reach || Y0 > Low[1] + 2.0 * Reach) continue;
				Kept.push_back(I);
			}
			for (const std::array<int, 3>& I : Kept)
			{
				for (const int V : I)
				{
					int& At = Now[static_cast<size_t>(V)];
					if (At < 0)
					{
						At = static_cast<int>(Points.size());
						Point P = All[static_cast<size_t>(V)];
						const double L = std::sqrt(P.NX * P.NX + P.NY * P.NY + P.NZ * P.NZ);
						P.NX = L > 0.0 ? P.NX / L : 0.0;
						P.NY = L > 0.0 ? P.NY / L : 0.0;
						P.NZ = L > 0.0 ? P.NZ / L : 1.0;
						Points.push_back(P);
					}
					Tris.push_back(At);
				}
			}
			// (which triangles touch each cell, one after another)
			std::vector<int> Count(static_cast<size_t>(Side) * static_cast<size_t>(Side) + 1, 0);
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				for (size_t T = 0; T + 2 < Tris.size(); T += 3)
				{
					const Point &A = Points[static_cast<size_t>(Tris[T])], &B = Points[static_cast<size_t>(Tris[T + 1])], &C = Points[static_cast<size_t>(Tris[T + 2])];
					const int I0 = CellOf(std::min({ A.X, B.X, C.X }), 0), I1 = CellOf(std::max({ A.X, B.X, C.X }), 0), J0 = CellOf(std::min({ A.Y, B.Y, C.Y }), 1), J1 = CellOf(std::max({ A.Y, B.Y, C.Y }), 1);
					for (int J = J0; J <= J1; ++J)
					{
						for (int I = I0; I <= I1; ++I)
						{
							const size_t At = static_cast<size_t>(J) * static_cast<size_t>(Side) + static_cast<size_t>(I);
							if (Pass == 0) ++Count[At + 1];
							else Held[static_cast<size_t>(Count[At]++)] = static_cast<int>(T / 3);
						}
					}
				}
				if (Pass == 0)
				{
					for (size_t K = 1; K < Count.size(); ++K) Count[K] += Count[K - 1];
					First = Count;
					Held.assign(static_cast<size_t>(Count.back()), 0);
				}
			}
		}

		int CellOf(double V, int Axis) const { return std::clamp(static_cast<int>(std::floor((V - Low[Axis]) / Cell)), 0, Side - 1); }

		bool Inside(int T, double X, double Y, Hit& Out) const
		{
			const size_t At = static_cast<size_t>(T) * 3;
			const Point &P = Points[static_cast<size_t>(Tris[At])], &Q = Points[static_cast<size_t>(Tris[At + 1])], &R = Points[static_cast<size_t>(Tris[At + 2])];
			const double Whole = (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X);
			Out.B = ((X - P.X) * (R.Y - P.Y) - (Y - P.Y) * (R.X - P.X)) / Whole;
			Out.C = ((Q.X - P.X) * (Y - P.Y) - (Q.Y - P.Y) * (X - P.X)) / Whole;
			Out.A = 1.0 - Out.B - Out.C;
			Out.Triangle = T;
			return Out.A >= -1e-7 && Out.B >= -1e-7 && Out.C >= -1e-7;
		}
		/** The triangle over a point; the last one found is asked first. */
		bool Find(double X, double Y, Hit& Last) const
		{
			if (Last.Triangle >= 0 && Inside(Last.Triangle, X, Y, Last)) return true;
			Last.Triangle = -1;
			if (First.empty() || X < Low[0] || Y < Low[1] || X > Low[0] + 2.0 * Reach || Y > Low[1] + 2.0 * Reach) return false;
			const size_t At = static_cast<size_t>(CellOf(Y, 1)) * static_cast<size_t>(Side) + static_cast<size_t>(CellOf(X, 0));
			for (int K = First[At]; K < First[At + 1]; ++K)
			{
				if (Inside(Held[static_cast<size_t>(K)], X, Y, Last)) return true;
			}
			Last.Triangle = -1;
			return false;
		}
		Ink PaintAt(const Hit& H) const
		{
			const size_t At = static_cast<size_t>(H.Triangle) * 3;
			const Ink &P = Points[static_cast<size_t>(Tris[At])].Paint, &Q = Points[static_cast<size_t>(Tris[At + 1])].Paint, &R = Points[static_cast<size_t>(Tris[At + 2])].Paint;
			return Ink{ H.A * P.R + H.B * Q.R + H.C * R.R, H.A * P.G + H.B * Q.G + H.C * R.G, H.A * P.B + H.B * Q.B + H.C * R.B };
		}

		/** The estates' fields over the box, each by the stage's own colour in its middle. */
		void Lay()
		{
			double E = 0.0, N = 0.0;
			ToStage(From.X, From.Y, E, N);
			const double Far = Reach * 1.4143 + 2.0 * Across; // (the box may lie turned on the stage)
			RegionI = Floor((E - Far) / Across);
			RegionJ = Floor((N - Far) / Across);
			RegionsWide = static_cast<int>(std::ceil(2.0 * Far / Across)) + 2;
			Regions.resize(static_cast<size_t>(RegionsWide) * static_cast<size_t>(RegionsWide));
			for (int J = 0; J < RegionsWide; ++J)
			{
				for (int I = 0; I < RegionsWide; ++I)
				{
					Region& R = Regions[static_cast<size_t>(J) * static_cast<size_t>(RegionsWide) + static_cast<size_t>(I)];
					const int64_t GI = RegionI + I, GJ = RegionJ + J;
					const uint64_t S = From.Seed ^ 0x5E1Dull;
					R.X = (static_cast<double>(GI) + 0.5 + 0.7 * (Unit(GI, GJ, S) - 0.5)) * Across;
					R.Y = (static_cast<double>(GJ) + 0.5 + 0.7 * (Unit(GI, GJ, S + 1) - 0.5)) * Across;
					// (their rows mostly one way, down the slope from the mountains, some across it)
					const double Turned = 0.42 + 0.34 * (Unit(GI, GJ, S + 2) - 0.5) + (Unit(GI, GJ, S + 3) < 0.35 ? 1.5708 : 0.0);
					R.Cos = std::cos(Turned);
					R.Sin = std::sin(Turned);
					R.Key = Mix(static_cast<uint64_t>(GI) * 73856093ull ^ static_cast<uint64_t>(GJ) * 19349663ull ^ S);
					const double DE = R.X - From.AimX, DN = R.Y - From.AimY;
					Hit H;
					Ink Under{ 93.0, 121.0, 52.0 };
					if (Find(From.TargetX + DE * Cos - DN * Sin, From.TargetY + DE * Sin + DN * Cos, H)) Under = PaintAt(H);
					const double Any = Unit(GI, GJ, S + 4), Far2 = Unit(GI, GJ, S + 5);
					const bool bRed = Under.R > 1.04 * Under.G;
					R.Grows = bRed || Any < 0.46 ? Crop::Pine : Any < 0.93 ? Crop::Cane : Crop::Pasture;
					R.Age = bRed ? 0.55 * Far2 : 0.25 + 0.75 * Far2;
					R.bCamp = Unit(GI, GJ, S + 6) < 0.07;
				}
			}
		}

		/** Leaves from above, as crowns: their colour, and how tall. */
		void Wood(double E, double N, double T, uint64_t S, const Ink& Green, Ink& C, double& High) const
		{
			const double Lump = Fbm(E / 8.5, N / 8.5, S ^ 0x71, 2), Kind = Fbm(E / 74.0, N / 74.0, S ^ 0x72, 2);
			Ink L = Over(Green, LeafWarm, SmoothStep(-0.1, 0.35, Kind));
			L = Over(L, LeafPale, 0.7 * SmoothStep(0.30, 0.46, Fbm(E / 31.0, N / 31.0, S ^ 0x73, 2)));
			C = Bright(L, 0.94 + 0.34 * Shows(7.0, T) * Lump + 0.12 * Shows(3.0, T) * Noise(E / 2.4, N / 2.4, S ^ 0x74));
			High = 10.0 + 5.0 * Lump;
		}

		/** A house in its lot, of a grid of lots along (U, V): its roof over C, and trees between. */
		void Lots(double U, double V, double T, double LotU, double LotV, double Built, uint64_t S, Ink& C, double& High) const
		{
			const int64_t I = Floor(U / LotU), J = Floor(V / LotV);
			const double U0 = U - (static_cast<double>(I) + 0.5) * LotU, V0 = V - (static_cast<double>(J) + 0.5) * LotV;
			const double Any = Unit(I, J, S ^ 0x81);
			// (gardens: grass, worn earth, a mango or a monkeypod)
			C = Over(C, Bright(Lawn, 0.92), 0.55 * SmoothStep(-0.2, 0.3, Fbm(U / 14.0, V / 14.0, S ^ 0x82, 2)));
			const double TU = (Unit(I, J, S ^ 0x83) - 0.5) * 0.7 * LotU, TV = (Unit(I, J, S ^ 0x84) - 0.5) * 0.7 * LotV, Crown = 3.4 + 3.2 * Unit(I, J, S ^ 0x85);
			const double Tree = Unit(I, J, S ^ 0x86) < 0.7 ? Cover(std::hypot(U0 - TU, V0 - TV) - Crown, std::max(T, 1.5)) : 0.0;
			if (Tree > 0.0)
			{
				Ink L;
				double Tall = 0.0;
				Wood(U, V, T, S ^ 0x87, Leaf, L, Tall);
				C = Over(C, L, Tree);
				High = Lerp(High, 8.0, Tree);
			}
			if (Any < Built)
			{
				const double HalfU = 4.6 + 2.2 * Unit(I, J, S ^ 0x88), HalfV = 3.6 + 1.0 * Unit(I, J, S ^ 0x89);
				const double Roof = Cover(std::max(std::fabs(U0) - HalfU, std::fabs(V0) - HalfV), T);
				if (Roof > 0.0)
				{
					const double Pick = Unit(I, J, S ^ 0x8A), Tone = 0.86 + 0.28 * Unit(I, J, S ^ 0x8B);
					const bool bRust = Pick < 0.78;
					const Ink Tin = Pick < 0.42 ? Ink{ 132, 74, 56 } : bRust ? Ink{ 142, 104, 80 } : Pick < 0.9 ? Ink{ 92, 108, 88 } : Ink{ 146, 142, 132 };
					C = Over(C, Bright(Tin, Tone * (V0 > 0.0 ? 1.06 : 0.92)), Roof);
					// (AirField::Build raises a house where a roof is tall and red; one of another paint stays on the picture)
					High = Lerp(High, bRust ? 6.6 : 2.4, Roof);
				}
			}
		}

		/** The ground at a board point, painted for T metres a texel, and what stands there. */
		void At(double X, double Y, double T, Hit& Last, Ink& Out, double& High) const
		{
			High = 0.0;
			if (!Find(X, Y, Last))
			{
				Out = Ink{ 52, 74, 80 }; // (the sea: nothing the shot sees lies there)
				return;
			}
			const Ink Base = PaintAt(Last);
			double E = 0.0, N = 0.0;
			ToStage(X, Y, E, N);
			const uint64_t S = From.Seed;
			// (no lane runs as if ruled)
			const double WE = E + 16.0 * Noise(E / 310.0, N / 310.0, S ^ 0x11), WN = N + 16.0 * Noise(E / 310.0, N / 310.0, S ^ 0x12);
			// ---- Whose field it is, and how far its edge.
			const int64_t I0 = Floor(WE / Across), J0 = Floor(WN / Across);
			const Region* Mine = nullptr;
			const Region* Next = nullptr;
			double D1 = 1e18, D2 = 1e18;
			for (int64_t J = J0 - 1; J <= J0 + 1; ++J)
			{
				for (int64_t I = I0 - 1; I <= I0 + 1; ++I)
				{
					const int64_t A = I - RegionI, B = J - RegionJ;
					if (A < 0 || B < 0 || A >= RegionsWide || B >= RegionsWide) continue;
					const Region& R = Regions[static_cast<size_t>(B) * static_cast<size_t>(RegionsWide) + static_cast<size_t>(A)];
					const double D = (WE - R.X) * (WE - R.X) + (WN - R.Y) * (WN - R.Y);
					if (D < D1)
					{
						D2 = D1;
						Next = Mine;
						D1 = D;
						Mine = &R;
					}
					else if (D < D2)
					{
						D2 = D;
						Next = &R;
					}
				}
			}
			Ink C = Base;
			double Edge = 1e9;
			if (Mine)
			{
				if (Next) Edge = (D2 - D1) / (2.0 * std::max(1.0, std::hypot(Mine->X - Next->X, Mine->Y - Next->Y)));
				Field(*Mine, WE, WN, Edge, T, C, High);
				// ---- A dirt road on the edge, or a windbreak along it.
				if (Next)
				{
					const uint64_t Pair = Mine->Key ^ Next->Key;
					const double Any = Unit(static_cast<int64_t>(Pair >> 20), 1, S);
					if (Any < 0.30)
					{
						const double Row = Line(std::fabs(Edge - 7.5), 3.6, T) * SmoothStep(-0.55, -0.25, Noise(WE / 46.0, WN / 46.0, S ^ 0x21));
						if (Row > 0.0)
						{
							C = Over(C, Bright(Ironwood, 0.94 + 0.3 * Shows(4.0, T) * Noise(WE / 3.6, WN / 3.6, S ^ 0x22)), Row);
							High = std::max(High, 14.0 * SmoothStep(0.25, 0.6, Row));
						}
					}
					const double Lane = Line(Edge, 2.7, T);
					C = Over(C, Bright(Over(Dust, Earth, 0.55 * Shows(1.0, T) * Line(std::fabs(Edge - 1.1), 0.35, std::max(T, 0.4))), 1.0 + 0.10 * Shows(3.0, T) * Noise(WE / 4.0, WN / 4.0, S ^ 0x23)), Lane);
					High *= 1.0 - Lane;
				}
			}
			// ---- Forest where the stage paints forest, and gulches: wooded cuts wandering down from the mountains.
			const double Dark = Base.G > Base.R ? Clamp01((106.0 - Luma(Base)) / 36.0) : 0.0;
			double Woods = SmoothStep(0.44, 0.56, Dark + 0.20 * Fbm(E / 130.0, N / 130.0, S ^ 0x31, 3));
			double Sunk = 0.0; // (woods down in a cut: of their trees only the tops stand over the plain, here and there)
			const double Cut = Noise(E / 2300.0 + 0.35 * Noise(E / 700.0, N / 700.0, S ^ 0x33), N / 1500.0, S ^ 0x32);
			if (std::fabs(Cut) < 0.09)
			{
				const double Step = 6.0;
				const double GX = Noise((E + Step) / 2300.0 + 0.35 * Noise((E + Step) / 700.0, N / 700.0, S ^ 0x33), N / 1500.0, S ^ 0x32) - Cut;
				const double GY = Noise(E / 2300.0 + 0.35 * Noise(E / 700.0, (N + Step) / 700.0, S ^ 0x33), (N + Step) / 1500.0, S ^ 0x32) - Cut;
				const double Away = std::fabs(Cut) / std::max(1e-5, std::hypot(GX, GY) / Step);
				Sunk = std::max(Sunk, Cover(Away - 26.0 - 15.0 * Fbm(E / 60.0, N / 60.0, S ^ 0x34, 2), std::max(T, 4.0)));
			}
			double Wet = 0.0;
			for (const Way& W : Map->Waters)
			{
				const double D = Off(W, E, N) + 9.0 * Fbm(E / 90.0, N / 90.0, S ^ 0x35, 2) - W.Half;
				Sunk = std::max(Sunk, Cover(D - 58.0 - 22.0 * Fbm(E / 80.0, N / 80.0, S ^ 0x36, 2), std::max(T, 4.0)));
				Wet = std::max(Wet, 1.0 - SmoothStep(0.0, 9.0, D));
			}
			double Homes = 0.0;
			for (const Town& W : Map->Towns)
			{
				const double DE = E - W.X, DN = N - W.Y, CosT = std::cos(W.Turn), SinT = std::sin(W.Turn);
				const double U = DE * CosT + DN * SinT, V = -DE * SinT + DN * CosT;
				const double Out2 = std::hypot(U / W.Long, V / W.Wide) + 0.14 * Fbm(E / 120.0, N / 120.0, S ^ 0x41, 2);
				const double In = SmoothStep(1.05, 0.95, Out2);
				if (In <= 0.0) continue;
				Homes = std::max(Homes, In);
				Ink Lot = Over(Earth, Lawn, 0.72);
				double Tall = 0.0;
				Lots(U, V, T, 21.0, 27.0, 0.86 - 0.35 * Out2, S ^ 0x42, Lot, Tall);
				const double Street = std::max(Line(Rule(U, 126.0), 3.4, T), Line(Rule(V, 54.0), 3.0, T));
				Lot = Over(Lot, Over(Tarmac, Dust, 0.35), Street);
				C = Over(C, Lot, In);
				High = Lerp(High, Tall * (1.0 - Street), In);
			}
			if (Mine && Mine->bCamp && Homes <= 0.0)
			{
				const double DE = WE - Mine->X, DN = WN - Mine->Y, U = DE * Mine->Cos + DN * Mine->Sin, V = -DE * Mine->Sin + DN * Mine->Cos;
				const double In = Cover(std::max(std::fabs(U) - 84.0, std::fabs(V) - 60.0) + 7.0 * Fbm(E / 30.0, N / 30.0, S ^ 0x43, 2), std::max(T, 3.0));
				if (In > 0.0)
				{
					Ink Lot = Over(Earth, Lawn, 0.45);
					double Tall = 0.0;
					Lots(U, V, T, 21.0, 24.0, 0.9, S ^ Mine->Key, Lot, Tall);
					const double Street = Line(Rule(V, 48.0), 2.4, T);
					Lot = Over(Lot, Dust, Street);
					C = Over(C, Lot, In);
					High = Lerp(High, Tall * (1.0 - Street), In);
					Homes = In;
				}
			}
			Woods *= 1.0 - Homes;
			Sunk *= 1.0 - Homes;
			if (Woods > 0.0 || Sunk > 0.0)
			{
				Ink L;
				double Tall = 0.0;
				Wood(E, N, T, S, Leaf, L, Tall);
				const double Whole = std::max(Woods, Sunk);
				const double Tops = Sunk > Woods ? Lerp(0.12, 0.85, SmoothStep(-0.05, 0.45, Fbm(E / 48.0, N / 48.0, S ^ 0x37, 2))) : 1.0;
				C = Over(C, Bright(L, Sunk > Woods ? 0.86 : 1.0), Whole);
				High = Lerp(High, Tall * Tops, Whole);
			}
			if (Wet > 0.0)
			{
				// (the bank bare red earth where the water has drawn down, then the water)
				C = Over(C, Bright(Earth, 0.96), SmoothStep(0.0, 0.35, Wet));
				C = Over(C, Bright(Water, 1.0 + 0.05 * Fbm(E / 40.0, N / 12.0, S ^ 0x44, 2)), SmoothStep(0.55, 0.85, Wet));
				High *= 1.0 - SmoothStep(0.0, 0.3, Wet);
			}
			for (const Way& W : Map->Roads)
			{
				const double D = Off(W, E, N);
				if (D > W.Half + 12.0 + T) continue;
				C = Over(C, Bright(Dust, 0.94), 0.8 * Line(D, W.Half + 2.2, T));
				C = Over(C, Bright(Tarmac, 1.0 + 0.05 * Noise(E / 9.0, N / 9.0, S ^ 0x45)), Line(D, W.Half - 0.8, T));
				High *= 1.0 - Line(D, W.Half + 5.0, std::max(T, 2.0));
			}
			// ---- Light and dark over the whole, and at the last picture's edge the stage's own paint.
			C = Bright(C, 1.0 + 0.10 * Fbm(E / 420.0, N / 420.0, S ^ 0x51, 3) + 0.05 * Fbm(E / 47.0, N / 47.0, S ^ 0x52, 2));
			Out = Over(C, Base, 0.20 + 0.80 * SmoothStep(11.0, 21.0, T));
		}

		/** An estate's field: its plots, lanes and rows. */
		void Field(const Region& R, double E, double N, double Edge, double T, Ink& C, double& High) const
		{
			const uint64_t S = From.Seed ^ R.Key;
			const double DE = E - R.X, DN = N - R.Y, U = DE * R.Cos + DN * R.Sin, V = -DE * R.Sin + DN * R.Cos;
			const Ink Soil = Bright(Earth, 0.95 + 0.14 * Fbm(E / 33.0, N / 33.0, S ^ 1, 3) + 0.10 * Shows(1.6, T) * Noise(E / 1.4, N / 1.4, S ^ 2));
			if (R.Grows == Crop::Pasture)
			{
				C = Bright(Meadow, 0.95 + 0.16 * Fbm(E / 40.0, N / 40.0, S ^ 3, 3) + 0.08 * Shows(2.0, T) * Noise(E / 1.8, N / 1.8, S ^ 4));
				C = Over(C, Soil, 0.55 * SmoothStep(0.22, 0.5, Fbm(E / 26.0, N / 26.0, S ^ 5, 3)));
				const double Bush = SmoothStep(0.34, 0.44, Fbm(E / 15.0, N / 15.0, S ^ 6, 2));
				C = Over(C, Leaf, Bush * 0.9);
				High = 4.0 * Bush;
				return;
			}
			if (R.Grows == Crop::Pine)
			{
				// (blocks some 40 m wide, as wide as a spray boom reaches from the lane each side; grey-green over the red earth,
				// their beds a stride and a half apart; not all planted in one month)
				const double Wide = 41.0, Long = 246.0;
				const int64_t B = Floor(V / Wide), A = Floor(U / Long + 0.37 * static_cast<double>(B & 1));
				const double Along = Rule(U + 0.37 * static_cast<double>(B & 1) * Long, Long), Beside = Rule(V, Wide);
				const double Tone = 0.93 + 0.14 * Unit(A, B, S ^ 7);
				const double Age = Clamp01(R.Age + 0.22 * (Unit(B / 6, A, S ^ 8) - 0.5) + (Unit(B, A, S ^ 9) < 0.07 ? -0.5 : 0.0));
				const double Grown = Age < 0.18 ? 0.0 : SmoothStep(0.18, 0.62, Age); // (how much of the earth the plants hide)
				const double Bed = 0.5 + 0.5 * std::cos(2.0 * 3.14159265358979 * V / 1.7);
				const double Row = Lerp(Grown, SmoothStep(0.62 - 0.62 * Grown, 1.02 - 0.55 * Grown, Bed), Shows(1.7, T));
				const Ink Plant = Bright(Over(Pineapple, Leaf, 0.18 + 0.20 * Fbm(E / 55.0, N / 55.0, S ^ 10, 2)), Tone * (1.0 + 0.16 * Shows(1.2, T) * Noise(E / 0.9, N / 0.9, S ^ 11)));
				C = Over(Bright(Soil, Tone * (Age < 0.18 ? 0.92 + 0.10 * Shows(2.4, T) * std::cos(2.0 * 3.14159265358979 * V / 2.4) : 1.0)), Plant, 0.94 * Row);
				const double Lane = std::max(Line(Beside, 1.9, T), Line(Along, 2.4, T));
				C = Over(C, Bright(Dust, 0.92 + 0.1 * Shows(2.0, T) * Noise(E / 2.6, N / 2.6, S ^ 12)), 0.86 * Lane);
				High = 0.7 * Grown * (1.0 - Lane);
			}
			else
			{
				// (cane: big plots, a wall of green twice a man's height when grown, silver where it flowers in December; young
				// green in rows; and here and there one burnt over and cut)
				const double Wide = 176.0, Long = 318.0;
				const int64_t A = Floor(U / Long), B = Floor(V / Wide);
				const double Any = Unit(A, B, S ^ 13), Tone = 0.92 + 0.16 * Unit(A, B, S ^ 14);
				const double Lane = std::max(Line(Rule(U, Long), 2.0, T), Line(Rule(V, Wide), 2.0, T));
				const double Clump = Fbm(E / 6.5, N / 6.5, S ^ 15, 2), Lodged = Fbm(E / 38.0, N / 52.0, S ^ 16, 3);
				if (Any < 0.13)
				{
					C = Over(Soil, Trash, 0.55 + 0.3 * Shows(6.0, T) * Fbm(U / 40.0, V / 2.2, S ^ 17, 2));
					C = Over(C, Ink{ 62, 54, 48 }, 0.5 * SmoothStep(0.05, 0.4, Lodged));
				}
				else if (Any < 0.36)
				{
					const double Row = Lerp(0.72, SmoothStep(0.15, 0.75, 0.5 + 0.5 * std::cos(2.0 * 3.14159265358979 * V / 1.6)), Shows(1.6, T));
					C = Over(Soil, Bright(CaneYoung, Tone * (1.0 + 0.12 * Shows(3.0, T) * Clump)), Clamp01(Row + 0.2 * Lodged));
					High = 0.9;
				}
				else
				{
					C = Bright(CaneTall, Tone * (1.0 + 0.20 * Shows(5.0, T) * Clump + 0.16 * Shows(1.3, T) * Noise(E / 1.1, N / 1.1, S ^ 18) + 0.10 * Lodged));
					if (Any > 0.66)
					{
						C = Over(C, Bright(Tassel, Tone), 0.42 * SmoothStep(-0.25, 0.45, Lodged + 0.5 * Shows(2.0, T) * Noise(E / 1.7, N / 1.7, S ^ 19)));
					}
					// (2.5 m and no more: what is taller AirField::Build takes for a tree)
					High = 2.5;
				}
				C = Over(C, Bright(Dust, 0.94), 0.86 * Lane);
				High *= 1.0 - Lane;
			}
			// (the plots stop short of the field's own edge: a headland of grass and earth)
			const double Head = Cover(Edge - 5.0, std::max(T, 1.0));
			C = Over(C, Over(Meadow, Soil, 0.5 + 0.4 * Shows(3.0, T) * Noise(E / 5.0, N / 5.0, S ^ 20)), 0.8 * Head);
			High *= 1.0 - Head;
		}
	};

	Near::Near(const Given& From) : Inner(std::make_unique<Impl>(From)) {}
	Near::~Near() = default;

	void Near::PaintSpan(const AirLand::Frame& F, int Row, int Col0, int Col1, uint8_t* Rgba, float* Heights) const
	{
		const double Y = F.Y0 + (F.H - Row - 0.5) * F.Step;
		Hit Last;
		for (int K = std::max(0, Col0); K < std::min(F.W, Col1); ++K)
		{
			const double X = F.X0 + (K + 0.5) * F.Step;
			Ink C;
			double High = 0.0;
			Inner->At(X, Y, F.StepAt(X, Y), Last, C, High);
			const size_t At = static_cast<size_t>(Row) * static_cast<size_t>(F.W) + static_cast<size_t>(K);
			uint8_t* Px = Rgba + At * 4;
			Px[0] = static_cast<uint8_t>(std::clamp(C.R + 0.5, 0.0, 255.0));
			Px[1] = static_cast<uint8_t>(std::clamp(C.G + 0.5, 0.0, 255.0));
			Px[2] = static_cast<uint8_t>(std::clamp(C.B + 0.5, 0.0, 255.0));
			Px[3] = 255;
			if (Heights) Heights[At] = static_cast<float>(High);
		}
	}

	void Near::ShadeRows(const AirLand::Frame& F, int Row0, int Row1, uint8_t* Rgba, const float* Heights) const
	{
		AirLand::CastShadows(F, Row0, Row1, Rgba, Heights, Inner->SunDX, Inner->SunDY, Inner->TanSun);
	}

	void Near::GrassInk(uint8_t Rgb[3]) const
	{
		Rgb[0] = static_cast<uint8_t>(Lawn.R);
		Rgb[1] = static_cast<uint8_t>(Lawn.G);
		Rgb[2] = static_cast<uint8_t>(Lawn.B);
	}

	double Near::Height(double X, double Y) const
	{
		Hit H;
		if (!Inner->Find(X, Y, H)) return 0.0;
		const size_t At = static_cast<size_t>(H.Triangle) * 3;
		return H.A * Inner->Points[static_cast<size_t>(Inner->Tris[At])].Z + H.B * Inner->Points[static_cast<size_t>(Inner->Tris[At + 1])].Z + H.C * Inner->Points[static_cast<size_t>(Inner->Tris[At + 2])].Z;
	}

	Sheet Near::Under(const AirLand::Frame& F) const
	{
		Sheet Out;
		std::vector<int> Now(Inner->Points.size(), -1);
		auto Put = [&Out](const Point& P)
		{
			const int At = static_cast<int>(Out.Count());
			for (const double V : { P.X, P.Y, P.Z }) Out.Points.push_back(V);
			for (const double V : { P.NX, P.NY, P.NZ }) Out.Normals.push_back(V);
			return At;
		};
		const double Sides[4] = { F.X0, F.X1(), F.Y0, F.Y1() };
		std::vector<Point> Ring, Cut;
		for (size_t T = 0; T + 2 < Inner->Tris.size(); T += 3)
		{
			const size_t I[3] = { static_cast<size_t>(Inner->Tris[T]), static_cast<size_t>(Inner->Tris[T + 1]), static_cast<size_t>(Inner->Tris[T + 2]) };
			Ring.clear();
			for (const size_t K : I) Ring.push_back(Inner->Points[K]);
			if (std::all_of(Ring.begin(), Ring.end(), [&F](const Point& P) { return F.Holds(P.X, P.Y); }))
			{
				for (const size_t K : I)
				{
					if (Now[K] < 0) Now[K] = Put(Inner->Points[K]);
					Out.Triangles.push_back(Now[K]);
				}
				continue;
			}
			// (cut by each of the picture's four sides in turn)
			for (int Side = 0; Side < 4 && !Ring.empty(); ++Side)
			{
				auto In = [&Sides, Side](const Point& P)
				{
					const double V = Side < 2 ? P.X : P.Y;
					return Side % 2 == 0 ? V - Sides[Side] : Sides[Side] - V;
				};
				Cut.clear();
				for (size_t K = 0; K < Ring.size(); ++K)
				{
					const Point &A = Ring[K], &B = Ring[(K + 1) % Ring.size()];
					const double DA = In(A), DB = In(B);
					if (DA >= 0.0) Cut.push_back(A);
					if ((DA >= 0.0) != (DB >= 0.0))
					{
						const double S = DA / (DA - DB);
						Point P;
						P.X = Lerp(A.X, B.X, S);
						P.Y = Lerp(A.Y, B.Y, S);
						P.Z = Lerp(A.Z, B.Z, S);
						P.NX = Lerp(A.NX, B.NX, S);
						P.NY = Lerp(A.NY, B.NY, S);
						P.NZ = Lerp(A.NZ, B.NZ, S);
						const double Long = std::max(1e-6, std::sqrt(P.NX * P.NX + P.NY * P.NY + P.NZ * P.NZ)); // (across a ridge they part)
						P.NX /= Long;
						P.NY /= Long;
						P.NZ /= Long;
						Cut.push_back(P);
					}
				}
				Ring.swap(Cut);
			}
			if (Ring.size() < 3) continue;
			const int FirstOf = Put(Ring[0]);
			for (size_t K = 1; K < Ring.size(); ++K) Put(Ring[K]);
			for (int K = 1; K + 1 < static_cast<int>(Ring.size()); ++K)
			{
				Out.Triangles.push_back(FirstOf);
				Out.Triangles.push_back(FirstOf + K);
				Out.Triangles.push_back(FirstOf + K + 1);
			}
		}
		return Out;
	}

	bool Near::Carries(const AirField::Site& S) const
	{
		// (Kaneohe and Haleiwa lie on the shore, Ford Island is an island: a field two kilometres long would stand in the sea)
		constexpr double Shore = 6.0, Steep = 0.10, Step = 60.0;
		for (double Ahead = -760.0; Ahead <= 1780.0; Ahead += Step)
		{
			double Was = -1.0;
			for (double Aside = -620.0; Aside <= 360.0; Aside += Step)
			{
				double X = 0.0, Y = 0.0;
				AirField::ToBoard(S, Ahead, Aside, X, Y);
				if (AirField::Bounds(S, Ahead, Aside) > 30.0)
				{
					Was = -1.0;
					continue;
				}
				const double Now = Height(X, Y);
				if (Now < Shore || (Was >= 0.0 && std::fabs(Now - Was) > Steep * Step)) return false;
				Was = Now;
			}
		}
		return true;
	}

	int Near::Plots() const { return static_cast<int>(Inner->Regions.size()); }

	void Drape(AirField::Mesh& Works, const AirField::Site& S, const Near& Land)
	{
		const double Level = Land.Height(S.X, S.Y);
		for (size_t K = 0; K + 2 < Works.Points.size(); K += 3)
		{
			double X = 0.0, Y = 0.0;
			AirField::ToBoard(S, static_cast<double>(Works.Points[K]), static_cast<double>(Works.Points[K + 1]), X, Y);
			Works.Points[K + 2] = static_cast<float>(static_cast<double>(Works.Points[K + 2]) + Land.Height(X, Y) - Level);
		}
	}
}
