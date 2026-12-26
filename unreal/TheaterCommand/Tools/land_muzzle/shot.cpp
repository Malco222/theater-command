// The smoke of a gun's shot, simulated and filmed, for the land battle (sheet.py makes the sheet of it; make_sheet.sh runs
// all). Not part of the game: it makes T_LandShot.png once.
//
//     shot <out file> <a picture's width> <seed> [share of the grains, 1] [name=value ...]
//
// A gun of 75 mm fires along X, its muzzle MuzzleM over the ground. The powder's gas leaves the bore in a hundredth of a
// second as a jet, brake=1: most of it to both sides and a little back out of a muzzle brake, the rest ahead; heat lifts it,
// the air it runs into rolls it over, and for some seconds a wisp still comes out of the bore. The smoke is some millions of
// grains that go where the air goes (Tools/land_burst/smoke_box.h).
//
// It is filmed from the side and, in a second film, from nearly ahead (or behind, which is the same turned round), 20
// degrees off the barrel's line; in both the shot goes to the right. Each film has 16 pictures twice as wide as high. A
// young cloud is small and an old one wide, so each picture shows as much as its cloud needs (ShotWide), and the game shows
// it as large: a cloud half as old is not half as sharp. A picture holds four floats a point: how much light comes back to
// the eye from the right, from above and from the left, and how much it hides. Another calibre's is the same film, larger or
// smaller. There is no wind in it: the game drifts it.
#ifndef SHOT_CELLS
#define SHOT_CELLS 240 // (along the barrel; fewer for a quick look)
#endif
#define SMOKE_CELLS_X SHOT_CELLS
#define SMOKE_CELLS_Y (SHOT_CELLS * 7 / 12)
#define SMOKE_CELLS_Z (SHOT_CELLS * 5 / 12)
#define SMOKE_CELL_M (20.0f / static_cast<float>(SHOT_CELLS))
#include "../land_burst/smoke_box.h"
#include "shot_shape.h"

#include <cstdio>

namespace
{
	constexpr float Behind = 4.0f;    // (how much of the box lies behind the muzzle, metres)
	using namespace LandMuzzle;       // (when a picture is of and how much it shows: the game goes by the same)

	struct Grains
	{
		std::vector<V3> P;
		std::vector<float> Out;   // (when it leaves the bore, seconds)
		std::vector<float> Hides; // (square metres)
		std::vector<float> Lives; // (seconds in which so much of it is thinned away)
	};

	/** The ways that the gas leaves by: ahead, and with a brake to both sides. */
	struct Jet
	{
		V3 From, Way;
		float Share;   // (of the gas)
		float Fast;    // (metres a second as it begins)
		float Thick;   // (its radius)
	};

	std::vector<Jet> Jets()
	{
		const bool bBrake = Num("brake", 0.0f) > 0.5f;
		const float Fast = Num("fast", 145.0f), Thick = Num("thick", 0.2f);
		if (!bBrake)
		{
			return { { { 0.15f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, 1.0f, Fast, Thick } };
		}
		// (its two jets lean back: the brake throws the gas rearward to hold the gun)
		const float Back = Num("back", 0.32f), Side = std::sqrt(1.0f - Back * Back), Aside = Num("aside", 0.33f);
		return { { { 0.15f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, 1.0f - 2.0f * Aside, 0.8f * Fast, 0.85f * Thick },
			{ { -0.12f, 0.18f, 0.0f }, { -Back, Side, 0.0f }, Aside, 0.5f * Fast, 0.8f * Thick },
			{ { -0.12f, -0.18f, 0.0f }, { -Back, -Side, 0.0f }, Aside, 0.5f * Fast, 0.8f * Thick } };
	}

	/** How hard the gas still blows at T, a share of the first. */
	float Blows(float T) { return std::exp(-std::pow(T / Num("blow_s", 0.017f), 1.3f)); }

	Grains Powder(uint32_t Seed, float Share)
	{
		Grains G;
		Dice D(Seed * 131u + 5u);
		const int All = static_cast<int>(5000000.0f * Share);
		const float M2 = Num("smoke_m2", 130.0f), Wisp = Num("wisp", 0.03f), BlowS = Num("blow_s", 0.017f), WispS = Num("wisp_s", 1.5f);
		G.P.assign(static_cast<size_t>(All), V3{});
		for (int I = 0; I < All; ++I)
		{
			const bool bWisp = D.U() < Wisp;
			G.Out.push_back(bWisp ? BlowS + WispS * -std::log(1.0f - 0.95f * D.U()) : 0.95f * BlowS * std::pow(-std::log(D.U()), 0.8f));
			G.Hides.push_back(M2 / static_cast<float>(All));
			G.Lives.push_back(D.U(Num("lives", 2.6f), 3.0f * Num("lives", 2.6f)));
		}
		return G;
	}

	V3 InCells(const V3& P) { return { (P.X + Behind) / H, P.Y / H + 0.5f * static_cast<float>(CellsY), (P.Z + MuzzleM) / H }; }

	/** Whirls smaller than the air's cells are, a field of them that comes round again after Side points each way, with no air
	 * made or lost in it. The jet is all such whirls: without them its smoke rolled up in smooth round heads, as ink does. */
	struct Whirls
	{
		static constexpr int Side = 64;
		std::vector<V3> F;
		explicit Whirls(uint32_t Seed)
		{
			Dice D(Seed + 77u);
			std::vector<V3> Raw(static_cast<size_t>(Side) * Side * Side), Soft;
			for (V3& One : Raw)
			{
				One = { D.N(), D.N(), D.N() };
			}
			const auto I = [](int X, int Y, int Z) { return (static_cast<size_t>(Z & (Side - 1)) * Side + static_cast<size_t>(Y & (Side - 1))) * Side + static_cast<size_t>(X & (Side - 1)); };
			for (int Way = 0; Way < 6; ++Way)
			{
				Soft = Raw;
				for (int Z = 0; Z < Side; ++Z)
				{
					for (int Y = 0; Y < Side; ++Y)
					{
						for (int X = 0; X < Side; ++X)
						{
							const int Dx = Way % 3 == 0 ? 1 : 0, Dy = Way % 3 == 1 ? 1 : 0, Dz = Way % 3 == 2 ? 1 : 0;
							Raw[I(X, Y, Z)] = Soft[I(X, Y, Z)] * 0.5f + (Soft[I(X - Dx, Y - Dy, Z - Dz)] + Soft[I(X + Dx, Y + Dy, Z + Dz)]) * 0.25f;
						}
					}
				}
			}
			F.resize(Raw.size());
			float Sum = 0.0f;
			for (int Z = 0; Z < Side; ++Z)
			{
				for (int Y = 0; Y < Side; ++Y)
				{
					for (int X = 0; X < Side; ++X)
					{
						const V3 Ax = Raw[I(X + 1, Y, Z)] - Raw[I(X - 1, Y, Z)], Ay = Raw[I(X, Y + 1, Z)] - Raw[I(X, Y - 1, Z)], Az = Raw[I(X, Y, Z + 1)] - Raw[I(X, Y, Z - 1)];
						V3& To = F[I(X, Y, Z)];
						To = { Ay.Z - Az.Y, Az.X - Ax.Z, Ax.Y - Ay.X };
						Sum += To.X * To.X + To.Y * To.Y + To.Z * To.Z;
					}
				}
			}
			const float K = 1.0f / std::sqrt(Sum / (3.0f * static_cast<float>(F.size())));
			for (V3& One : F)
			{
				One = One * K;
			}
		}
		V3 Of(float X, float Y, float Z) const
		{
			const float Bx = std::floor(X), By = std::floor(Y), Bz = std::floor(Z), Fx = X - Bx, Fy = Y - By, Fz = Z - Bz;
			const int Ix = static_cast<int>(Bx), Iy = static_cast<int>(By), Iz = static_cast<int>(Bz);
			V3 Sum;
			for (int K = 0; K < 8; ++K)
			{
				const float Share = (K & 1 ? Fx : 1 - Fx) * (K & 2 ? Fy : 1 - Fy) * (K & 4 ? Fz : 1 - Fz);
				Sum = Sum + F[(static_cast<size_t>((Iz + (K >> 2)) & (Side - 1)) * Side + static_cast<size_t>((Iy + ((K >> 1) & 1)) & (Side - 1))) * Side + static_cast<size_t>((Ix + (K & 1)) & (Side - 1))] * Share;
			}
			return Sum;
		}
	};

	/** One step of it all, Dt seconds on from T. */
	void Go(Air& A, Grains& G, const Whirls& Small_, float T, float Dt, Dice& Late)
	{
		A.Carry(Dt);
		A.Whirl(Num("whirl", 1.0f), Dt);
		std::fill(A.Gives.begin(), A.Gives.end(), 0.0f);
		std::fill(A.Heat.begin(), A.Heat.end(), 0.0f);
		// (the jets: in a short thick piece of air before each opening the gas's own way is laid on the air's, and it makes room
		// for itself as it swells)
		const std::vector<Jet> All = Jets();
		const float Hard = Blows(T), GasM3 = Num("gas_m3", 3.0f);
		if (Hard > 0.002f)
		{
			// (it does not leave the bore as water leaves a pipe: every few hands' breadths it is faster, slower and off its line, and
			// a thousandth of a second later otherwise. Even, it stood in the air as a smooth ball on a stalk)
			static V3 Ragged[512];
			static int Last = -1;
			if (const int Beat = static_cast<int>(T * 700.0f); Beat != Last)
			{
				Last = Beat;
				for (V3& One : Ragged)
				{
					One = V3{ Late.N(), Late.N(), Late.N() };
				}
			}
			const float Rough = Num("rough", 0.38f);
			const int Lump = std::max(1, static_cast<int>(0.17f / H + 0.5f));
			for (const Jet& J : All)
			{
				const float Long = 0.5f;
				const V3 C = InCells(J.From);
				const int Few = static_cast<int>((Long + 2.0f * J.Thick) / H) + 2;
				float Cells = 0.0f;
				for (int Pass = 0; Pass < 2; ++Pass)
				{
					for (int Z = static_cast<int>(C.Z) - Few; Z <= static_cast<int>(C.Z) + Few; ++Z)
					{
						for (int Y = static_cast<int>(C.Y) - Few; Y <= static_cast<int>(C.Y) + Few; ++Y)
						{
							for (int X = static_cast<int>(C.X) - Few; X <= static_cast<int>(C.X) + Few; ++X)
							{
								if (X < 1 || Y < 1 || Z < 1 || X >= CellsX - 1 || Y >= CellsY - 1 || Z >= CellsZ - 1)
								{
									continue;
								}
								const V3 Off = V3{ static_cast<float>(X) + 0.5f - C.X, static_cast<float>(Y) + 0.5f - C.Y, static_cast<float>(Z) + 0.5f - C.Z } * H;
								const float On = Off.X * J.Way.X + Off.Y * J.Way.Y + Off.Z * J.Way.Z, Beside = (Off - J.Way * On).Long();
								const float In = std::clamp((J.Thick * (1.0f + 0.5f * On / Long) - Beside) / H + 0.5f, 0.0f, 1.0f) * (On > -0.5f * H && On < Long ? 1.0f : 0.0f);
								if (In <= 0.0f)
								{
									continue;
								}
								if (Pass == 0)
								{
									Cells += In;
									continue;
								}
								const size_t I = At(X, Y, Z);
								const float K = In * std::min(1.0f, Dt / 0.002f);
								const V3 Blown = (J.Way + Ragged[static_cast<size_t>((X / Lump) * 73 + (Y / Lump) * 179 + (Z / Lump) * 283) % 512u] * Rough) * (J.Fast * Hard);
								A.Vx[I] += K * (Blown.X - A.Vx[I]);
								A.Vy[I] += K * (Blown.Y - A.Vy[I]);
								A.Vz[I] += K * (Blown.Z - A.Vz[I]);
								A.Gives[I] += In / std::max(Cells, 1.0f) * GasM3 * J.Share * Hard / (Num("blow_s", 0.017f) * H * H * H);
							}
						}
					}
				}
			}
		}
		// (its heat lifts it)
		const size_t Count = G.P.size();
		const float Warm = Num("heat", 1900.0f) * std::exp(-T / Num("cools", 2.0f)) / static_cast<float>(Count) / AirKg * Gravity / 290.0f * Dt;
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < Count; ++I)
		{
			if (G.Out[I] > T || G.Hides[I] <= 0.0f)
			{
				continue;
			}
			const V3 C = InCells(G.P[I]);
			const int X = static_cast<int>(C.X), Y = static_cast<int>(C.Y), Z = static_cast<int>(C.Z);
			if (X >= 1 && Y >= 1 && Z >= 0 && X < CellsX - 1 && Y < CellsY - 1 && Z < CellsZ - 1)
			{
				#pragma omp atomic
				A.Heat[At(X, Y, Z)] += Warm;
			}
		}
		A.Drag(40.0f * Dt);
		A.Calm(Dt);
		A.Stir(T, (Num("stir", 7.0f) * std::exp(-T / 1.5f) + Num("tears", 70.0f) * std::exp(-T / 0.2f)) * Dt, Late);
		A.Hold(T < 0.3f ? 60 : 36);
		// (and the grains go with the air, with a little whirl of their own too small for the grid)
		const uint64_t Step = Late.Next();
		const float Small = Num("small", 0.3f), Tears = Num("whirls", 0.3f), Calms = Num("calm", 0.10f);
		float Sum = 0.0f;
		for (const Jet& J : All)
		{
			Sum += J.Share;
		}
		#pragma omp parallel for schedule(static)
		for (size_t Part = 0; Part < 512; ++Part)
		{
			Dice D(Step + 977u * Part);
			for (size_t I = Part * Count / 512, End = (Part + 1) * Count / 512; I < End; ++I)
			{
				if (G.Out[I] > T + Dt || G.Hides[I] <= 0.0f)
				{
					continue;
				}
				V3& P = G.P[I];
				if (G.Out[I] > T)
				{
					// (it leaves the bore in this step, by one of the ways out; the last wisps only drift out of its mouth)
					float Which = D.U() * Sum;
					size_t By = 0;
					while (By + 1 < All.size() && Which > All[By].Share)
					{
						Which -= All[By].Share;
						++By;
					}
					const bool bWisp = Blows(G.Out[I]) < 0.02f;
					const Jet& J = bWisp ? All[0] : All[By];
					const float R = J.Thick * std::sqrt(D.U()) * (bWisp ? 0.25f : 1.0f), Round = 2 * Pi * D.U();
					const V3 One{ -J.Way.Y, J.Way.X, 0.0f };
					P = J.From + One * (R * std::cos(Round)) + V3{ 0.0f, 0.0f, R * std::sin(Round) };
					const float Gone = T + Dt - G.Out[I];
					P = P + J.Way * (Gone * (bWisp ? 1.5f : J.Fast * Blows(G.Out[I]) * D.U(0.4f, 1.1f)));
					continue;
				}
				const V3 C = InCells(P);
				const V3 V1 = A.Way(C.X, C.Y, C.Z);
				const V3 Half = InCells(P + V1 * (0.5f * Dt));
				V3 V = A.Way(Half.X, Half.Y, Half.Z);
				const float Fast = V.Long(), Shakes = Small * std::sqrt(Dt) * std::min(1.4f, 0.05f + 0.045f * Fast);
				// (whirls of a hand, an arm and a man's length, each as strong as the air is fast there)
				const float U = std::min(Tears * Fast + Calms, 14.0f);
				V = V + Small_.Of(P.X * 18.0f + 31.0f * T, P.Y * 18.0f - 23.0f * T, P.Z * 18.0f + 27.0f * T) * (0.45f * U)
					+ Small_.Of(P.X * 7.0f - 9.0f * T, P.Y * 7.0f + 11.0f * T, P.Z * 7.0f + 20.0f) * (0.7f * U) + Small_.Of(P.X * 2.8f + 40.0f, P.Y * 2.8f, P.Z * 2.8f - 4.0f * T) * U;
				P = P + V * Dt + V3{ D.N(), D.N(), D.N() } * Shakes;
				if (P.Z < 0.03f - MuzzleM)
				{
					P.Z = 0.03f - MuzzleM + 0.1f * D.U();
				}
				if (P.X < -Behind || P.X > 20.0f - Behind || std::fabs(P.Y) > 0.5f * H * static_cast<float>(CellsY) || P.Z > H * static_cast<float>(CellsZ) - MuzzleM)
				{
					G.Hides[I] = 0.0f;
				}
			}
		}
	}

	/** How much of a grain still shows there: toward the walls of the box of air the smoke thins to nothing, or it would heap
	 * up on them and end as if cut. */
	float Clear(const V3& P)
	{
		const auto Off = [](float From, float To, float Is) { const float K = std::clamp((Is - From) / (To - From), 0.0f, 1.0f); return 1.0f - K * K * (3.0f - 2.0f * K); };
		const float Side = 0.5f * H * static_cast<float>(CellsY), Top = H * static_cast<float>(CellsZ) - MuzzleM, End = 20.0f - Behind;
		return Off(0.68f * End, 0.96f * End, P.X) * Off(0.66f * Side, 0.96f * Side, std::fabs(P.Y)) * Off(0.72f * Top, 0.97f * Top, P.Z);
	}

	/** The picture at T into Out, Width by half of it, four floats a point: from the side, or from 20 degrees off the line. */
	void Take(const Grains& G, float T, int Width, bool bSide, std::vector<float>& Out, uint32_t Seed)
	{
		const int Nx = 2 * Width, Nz = Width, Ny = 64;
		const float Wide = ShotWide(T) * (bSide ? 1.0f : AheadShows), High = 0.5f * Wide;
		const float Left_ = -Wide * (bSide ? BehindSide : BehindAhead), Foot = -std::min(0.5f * High, MuzzleM + 0.1f);
		const float Turn = bSide ? 0.5f * Pi : 20.0f / 180.0f * Pi, C = std::cos(Turn), S = std::sin(Turn);
		// (the slices reach from the far end of the cloud to its near one)
		std::vector<float> Nears;
		for (size_t I = 0; I < G.P.size(); I += 11)
		{
			if (G.Out[I] <= T && G.Hides[I] > 0.0f)
			{
				Nears.push_back(C * G.P[I].X - S * G.P[I].Y);
			}
		}
		std::sort(Nears.begin(), Nears.end());
		const size_t Few = Nears.size() / 500;
		const float Far = Nears.empty() ? 0.0f : Nears[Few], Close = Nears.empty() ? 1.0f : Nears[Nears.size() - 1 - Few];
		const float Deep_ = std::max(0.8f, 1.04f * (Close - Far)), Middle = 0.5f * (Far + Close);
		const float Cell = Wide / static_cast<float>(Nx), Deep = Deep_ / static_cast<float>(Ny);
		static Field Box, Smooth;
		const size_t Row = static_cast<size_t>(Nx), Slice = Row * static_cast<size_t>(Nz);
		Box.assign(Slice * static_cast<size_t>(Ny), 0.0f);
		const float Each = 1.0f / (Cell * Cell);
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < G.P.size(); ++I)
		{
			if (G.Out[I] > T || G.Hides[I] <= 0.0f)
			{
				continue;
			}
			// (right in the picture, and toward the eye; from nearly ahead the eye is before the gun)
			const V3 P = G.P[I];
			const float Right = S * P.X + C * P.Y, Near = C * P.X - S * P.Y - Middle;
			const float X = (Right - Left_) / Cell - 0.5f, Z = (P.Z - Foot) / Cell - 0.5f;
			const float Which = static_cast<float>(((static_cast<uint32_t>(I) + Seed) * 3266489917u) >> 8) / 16777216.0f;
			const int Y = std::clamp(static_cast<int>((Near + 0.5f * Deep_) / Deep - 0.5f + Which), 0, Ny - 1);
			if (X < 0.0f || Z < 0.0f || X >= static_cast<float>(Nx - 1) || Z >= static_cast<float>(Nz - 1))
			{
				continue;
			}
			const float Hides = Each * G.Hides[I] * Clear(P) * std::exp(-std::pow((T - G.Out[I]) / G.Lives[I], 2.0f));
			const int Ix = static_cast<int>(X), Iz = static_cast<int>(Z);
			const float Fx = X - static_cast<float>(Ix), Fz = Z - static_cast<float>(Iz);
			float* To = &Box[static_cast<size_t>(Y) * Slice + static_cast<size_t>(Iz) * Row + static_cast<size_t>(Ix)];
			#pragma omp atomic
			To[0] += Hides * (1 - Fx) * (1 - Fz);
			#pragma omp atomic
			To[1] += Hides * Fx * (1 - Fz);
			#pragma omp atomic
			To[Row] += Hides * (1 - Fx) * Fz;
			#pragma omp atomic
			To[Row + 1] += Hides * Fx * Fz;
		}
		// (the grains are fewer than the smoke's: each slice is smoothed by two points, twice, or the picture is sandy; a young
		// cloud, seen as large as an old one, more)
		Smooth.resize(Box.size());
		for (int Pass = 0; Pass < (T < 0.1f ? 4 : 2); ++Pass)
		{
			#pragma omp parallel for schedule(static)
			for (int Y = 0; Y < Ny; ++Y)
			{
				const float* From = &Box[static_cast<size_t>(Y) * Slice];
				float* To = &Smooth[static_cast<size_t>(Y) * Slice];
				for (int Z = 0; Z < Nz; ++Z)
				{
					for (int X = 0; X < Nx; ++X)
					{
						const size_t I = static_cast<size_t>(Z) * Row + static_cast<size_t>(X);
						To[I] = 0.5f * From[I] + 0.25f * (From[X > 0 ? I - 1 : I] + From[X < Nx - 1 ? I + 1 : I]);
					}
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Y = 0; Y < Ny; ++Y)
			{
				const float* From = &Smooth[static_cast<size_t>(Y) * Slice];
				float* To = &Box[static_cast<size_t>(Y) * Slice];
				for (int Z = 0; Z < Nz; ++Z)
				{
					for (int X = 0; X < Nx; ++X)
					{
						const size_t I = static_cast<size_t>(Z) * Row + static_cast<size_t>(X);
						To[I] = 0.5f * From[I] + 0.25f * (From[Z > 0 ? I - Row : I] + From[Z < Nz - 1 ? I + Row : I]);
					}
				}
			}
		}
		// (the light goes by coarser cells)
		const int Q = 4, Lx = Nx / Q, Lz = Nz / Q, Ly = Ny;
		const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * static_cast<size_t>(Lz) + static_cast<size_t>(Z)) * static_cast<size_t>(Lx) + static_cast<size_t>(X); };
		Field Thick(static_cast<size_t>(Lx) * static_cast<size_t>(Ly) * static_cast<size_t>(Lz)); // (what a metre of it stops)
		#pragma omp parallel for
		for (int Y = 0; Y < Ly; ++Y)
		{
			for (int Z = 0; Z < Nz; ++Z)
			{
				const float* From = &Box[static_cast<size_t>(Y) * Slice + static_cast<size_t>(Z) * Row];
				for (int X = 0; X < Nx; ++X)
				{
					Thick[Of(X / Q, Y, Z / Q)] += std::min(From[X], 3.0f) / (static_cast<float>(Q * Q) * Deep);
				}
			}
		}
		const float Lc = Cell * static_cast<float>(Q), Darkens = Num("shade", 0.8f);
		const auto Lit = [&](float Dx, float Dy, float Dz)
		{
			Field L(Thick.size());
			#pragma omp parallel for schedule(dynamic, 1)
			for (int Y = 0; Y < Ly; ++Y)
			{
				for (int Z = 0; Z < Lz; ++Z)
				{
					for (int X = 0; X < Lx; ++X)
					{
						float Px = static_cast<float>(X), Py = static_cast<float>(Y), Pz = static_cast<float>(Z), Went = 0.008f * Wide;
						float Sum = 0.5f * Went * Thick[Of(X, Y, Z)];
						for (int K = 0; K < 40; ++K)
						{
							Px += Dx * Went / Lc;
							Py += Dy * Went / Deep;
							Pz += Dz * Went / Lc;
							Went *= 1.05f;
							const int Ix = static_cast<int>(std::lround(Px)), Iy = static_cast<int>(std::lround(Py)), Iz = static_cast<int>(std::lround(Pz));
							if (Ix < 0 || Iy < 0 || Iz < 0 || Ix >= Lx || Iy >= Ly || Iz >= Lz)
							{
								break;
							}
							Sum += Went * Thick[Of(Ix, Iy, Iz)];
						}
						L[Of(X, Y, Z)] = Through(Darkens * Sum);
					}
				}
			}
			return L;
		};
		const Field Right = Lit(0.80f, 0.45f, 0.40f), Left = Lit(-0.80f, 0.45f, 0.40f), Above = Lit(0.0f, 0.25f, 0.97f);
		const int Rows = Width / 2;
		Out.assign(static_cast<size_t>(Width) * static_cast<size_t>(Rows) * 4u, 0.0f);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int R = 0; R < Rows; ++R)
		{
			for (int Col = 0; Col < Width; ++Col)
			{
				float* To = &Out[(static_cast<size_t>(R) * static_cast<size_t>(Width) + static_cast<size_t>(Col)) * 4u];
				for (int Sub = 0; Sub < 4; ++Sub)
				{
					const int X = 2 * Col + (Sub & 1), Z = Nz - 1 - (2 * R + (Sub >> 1));
					const float Hx = std::clamp((static_cast<float>(X) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lx - 1));
					const float Hz = std::clamp((static_cast<float>(Z) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lz - 1));
					const int X0 = static_cast<int>(Hx), Z0 = static_cast<int>(Hz), X1 = std::min(X0 + 1, Lx - 1), Z1 = std::min(Z0 + 1, Lz - 1);
					const float Fx = Hx - static_cast<float>(X0), Fz = Hz - static_cast<float>(Z0);
					float Clear = 1.0f, Sum[3] = {};
					for (int Y = Ny - 1; Y >= 0 && Clear > 0.002f; --Y)
					{
						const float Much = Box[static_cast<size_t>(Y) * Slice + static_cast<size_t>(Z) * Row + static_cast<size_t>(X)];
						if (Much <= 0.0f)
						{
							continue;
						}
						const float Stops = 1.0f - std::exp(-Much), Gave = Clear * Stops;
						const auto Here = [&](const Field& L)
						{
							return (L[Of(X0, Y, Z0)] * (1 - Fx) + L[Of(X1, Y, Z0)] * Fx) * (1 - Fz) + (L[Of(X0, Y, Z1)] * (1 - Fx) + L[Of(X1, Y, Z1)] * Fx) * Fz;
						};
						Sum[0] += Gave * Here(Right);
						Sum[1] += Gave * Here(Above);
						Sum[2] += Gave * Here(Left);
						Clear *= 1.0f - Stops;
					}
					for (int K = 0; K < 3; ++K)
					{
						To[K] += 0.25f * Sum[K];
					}
					To[3] += 0.25f * (1.0f - Clear);
				}
			}
		}
	}

	/** For the eye of who sets ShotWide: how far the middle 98 hundredths of the smoke reach each way. */
	void Tell(const Grains& G, float T)
	{
		std::vector<float> X, Y, Z;
		for (size_t I = 0; I < G.P.size(); I += 37)
		{
			if (G.Out[I] <= T && G.Hides[I] > 0.0f)
			{
				X.push_back(G.P[I].X);
				Y.push_back(std::fabs(G.P[I].Y));
				Z.push_back(G.P[I].Z);
			}
		}
		if (X.empty())
		{
			return;
		}
		const auto Is = [](std::vector<float>& F, float Share)
		{
			const auto It = F.begin() + static_cast<std::ptrdiff_t>(Share * static_cast<float>(F.size() - 1));
			std::nth_element(F.begin(), It, F.end());
			return *It;
		};
		std::printf("%5.2f s: along %5.1f to %5.1f (half %5.1f), aside %4.1f, up %5.1f to %5.1f; a picture shows %4.1f\n", static_cast<double>(T), static_cast<double>(Is(X, 0.01f)), static_cast<double>(Is(X, 0.99f)), static_cast<double>(Is(X, 0.5f)),
			static_cast<double>(Is(Y, 0.98f)), static_cast<double>(Is(Z, 0.01f)), static_cast<double>(Is(Z, 0.99f)), static_cast<double>(ShotWide(T)));
	}
}

int main(int Count, char** Words)
{
	if (Count < 4)
	{
		std::fprintf(stderr, "shot <out file> <a picture's width> <seed> [share of the grains] [name=value ...]\n");
		return 2;
	}
	Hear(Count, Words, 5);
	const int Width = std::atoi(Words[2]);
	const uint32_t Seed = static_cast<uint32_t>(std::atoi(Words[3]));
	const float Share = Count > 4 ? static_cast<float>(std::atof(Words[4])) : 1.0f, Stop = Num("stop", 99.0f);
	std::FILE* File = std::fopen(Words[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "%s cannot be written\n", Words[1]);
		return 1;
	}
	Air A;
	const Whirls Small(Seed);
	Grains G = Powder(Seed, Share);
	Dice Late(Seed + 991u);
	std::vector<float> Picture;
	float T = 0.0f;
	for (int I = 0; I < Pictures && ShotAtS(I) <= Stop; ++I)
	{
		while (T < ShotAtS(I) - 1e-5f)
		{
			const float Dt = std::min(ShotAtS(I) - T, T < 0.06f ? 0.0008f : T < 0.2f ? 0.002f : T < 0.7f ? 0.005f : T < 2.0f ? 0.014f : 0.028f);
			Go(A, G, Small, T, Dt, Late);
			T += Dt;
		}
		Tell(G, T);
		// (its two pictures one after the other: from the side, from nearly ahead)
		for (const bool bSide : { true, false })
		{
			Take(G, T, Width, bSide, Picture, Seed);
			std::fwrite(Picture.data(), sizeof(float), Picture.size(), File);
		}
		std::fflush(stdout);
	}
	std::fclose(File);
	return 0;
}
