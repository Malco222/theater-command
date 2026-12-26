// The smoke that stands over a burning oil dump, simulated and filmed, for the skyline of a land battle (sheet.py makes the
// sheet of it; make_sheet.sh runs all). Not part of the game: it makes T_LandPlume.png once.
//
//     plume <out file> <a picture's width> <seed> [share of the grains, 1] [name=value ...]
//
// A fire of some hundred megawatts burns on the ground and goes on burning: hot air climbs over it, tears itself into rolling
// heads, takes in more and more of the air beside it and so widens as it rises. The soot is some millions of grains that go
// where the air goes (Tools/land_burst/smoke_box.h). It is let burn until the smoke stands all the way up; then it is filmed
// for as long as the pictures last, one every Every seconds, and for a little before, from which sheet.py makes the film's
// end run into its beginning.
//
// A picture is twice as high as wide and shows the column up to HighM. What it shows widens with the height as the
// smoke does (HalfWide), so the foot is as sharp as the head; the game lays it on a band as much wider above. There is no
// wind in it: the game bends the band. A picture holds four floats a point: how much light comes back to the eye from the
// right, from above and from the left, and how much it hides.
#ifndef PLUME_CELLS
#define PLUME_CELLS 144 // (across; fewer for a quick look)
#endif
#define SMOKE_CELLS_X PLUME_CELLS
#define SMOKE_CELLS_Y PLUME_CELLS
#define SMOKE_CELLS_Z (PLUME_CELLS * 14 / 9)
#define SMOKE_CELL_M (360.0f / static_cast<float>(PLUME_CELLS))
#include "../land_burst/smoke_box.h"
#include "plume_shape.h"

#include <cstdio>

namespace
{
	using namespace LandPlume; // (how a picture lies on the column and when it is of: the game goes by the same)

	struct Grains
	{
		std::vector<V3> P;
		std::vector<float> Born; // (seconds; under 0, none)
		size_t Next = 0;
	};

	V3 InCells(const V3& P) { return { P.X / H + 0.5f * static_cast<float>(CellsX), P.Y / H + 0.5f * static_cast<float>(CellsY), P.Z / H }; }

	/** Whirls smaller than the air's cells are, a field of them that comes round again after Side points each way. */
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
				const int Dx = Way % 3 == 0 ? 1 : 0, Dy = Way % 3 == 1 ? 1 : 0, Dz = Way % 3 == 2 ? 1 : 0;
				for (int Z = 0; Z < Side; ++Z)
				{
					for (int Y = 0; Y < Side; ++Y)
					{
						for (int X = 0; X < Side; ++X)
						{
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

	/** The air held back a little where it is reckoned no farther: it comes in at the sides as the column draws it and goes out
	 * above, but a gust that blows in from beyond has nothing to stop it and grew without end. */
	void Rim(Air& A, float Dt)
	{
		constexpr int Deep = 5;
		#pragma omp parallel for schedule(static)
		for (int Z = 0; Z < CellsZ; ++Z)
		{
			for (int Y = 0; Y < CellsY; ++Y)
			{
				for (int X = 0; X < CellsX; ++X)
				{
					const int Side = std::min({ X, Y, CellsX - 1 - X, CellsY - 1 - Y }), Top = CellsZ - 1 - Z;
					if (Side >= Deep && Top >= Deep)
					{
						continue;
					}
					const size_t I = At(X, Y, Z);
					const float K = 1.0f / (1.0f + Dt * 0.3f * static_cast<float>(Deep - std::min(Side, Top)));
					A.Vx[I] *= K;
					A.Vy[I] *= K;
					A.Vz[I] = Side < Deep ? A.Vz[I] * K : std::max(A.Vz[I], 0.0f);
				}
			}
		}
	}

	/** One step of it all, Dt seconds on from T. EachS: grains a second. */
	void Go(Air& A, Grains& G, const Whirls& Small_, float T, float Dt, float EachS, Dice& Late)
	{
		A.Carry(Dt);
		A.Whirl(Num("whirl", 0.08f), Dt);
		std::fill(A.Gives.begin(), A.Gives.end(), 0.0f);
		std::fill(A.Heat.begin(), A.Heat.end(), 0.0f);
		const float FireM = Num("fire_m", 11.0f), Lift = Num("lift", 5000.0f); // (its radius; what lifts it, m4/s3: some 180 MW)
		// (the new ones: from the fire's whole floor, more of it now from this part and now from that)
		static float Uneven[3][3] = {};
		for (int K = 0; K < 3; ++K)
		{
			const float Keep = std::exp(-Dt / (2.0f + 2.5f * static_cast<float>(K))), New = std::sqrt(1.0f - Keep * Keep);
			for (float& One : Uneven[K]) One = Keep * One + New * Late.N();
		}
		const int Many = static_cast<int>(EachS * Dt * std::clamp(1.0f + 0.22f * Uneven[0][2], 0.4f, 1.6f));
		for (int K = 0; K < Many; ++K)
		{
			const float R = FireM * std::sqrt(Late.U()), Round = 2 * Pi * Late.U();
			V3& P = G.P[G.Next];
			P = { R * std::cos(Round) + 0.25f * FireM * Uneven[1][0], R * std::sin(Round) + 0.25f * FireM * Uneven[1][1], Late.U(0.2f, 0.5f * FireM) };
			G.Born[G.Next] = T;
			G.Next = (G.Next + 1) % G.P.size();
		}
		const size_t Count = G.P.size();
		const float Warm = Lift / EachS * Dt / (H * H * H), Cools = Num("cools", 260.0f);
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < Count; ++I)
		{
			if (G.Born[I] < 0.0f)
			{
				continue;
			}
			// (shared among the eight cells round it, or the few grains high up lift the air in jerks)
			const V3 C = InCells(G.P[I]) - V3{ 0.5f, 0.5f, 0.5f };
			const int X = static_cast<int>(C.X), Y = static_cast<int>(C.Y), Z = static_cast<int>(std::max(C.Z, 0.0f));
			if (X >= 1 && Y >= 1 && X < CellsX - 2 && Y < CellsY - 2 && Z < CellsZ - 2)
			{
				const float Fx = C.X - static_cast<float>(X), Fy = C.Y - static_cast<float>(Y), Fz = std::max(C.Z, 0.0f) - static_cast<float>(Z), W = Warm * std::exp((G.Born[I] - T) / Cools);
				for (int K = 0; K < 8; ++K)
				{
					const float Share = W * (K & 1 ? Fx : 1 - Fx) * (K & 2 ? Fy : 1 - Fy) * (K & 4 ? Fz : 1 - Fz);
					#pragma omp atomic
					A.Heat[At(X + (K & 1), Y + ((K >> 1) & 1), Z + (K >> 2))] += Share;
				}
			}
		}
		A.Drag(Num("most", 9.0f) * Dt);
		Rim(A, Dt);
		A.Stir(T, Num("stir", 0.3f) * Dt, Late);
		A.Hold(static_cast<int>(Num("rounds", 40.0f)));
		// (and the grains go with the air, with whirls of their own too small for the grid)
		const uint64_t Step = Late.Next();
		const float Small = Num("small", 0.04f), Tears = Num("whirls", 0.03f), Goes = 1.0f - std::exp(-Num("goes", 0.2f) * Dt);
		#pragma omp parallel for schedule(static)
		for (size_t Part = 0; Part < 512; ++Part)
		{
			Dice D(Step + 977u * Part);
			for (size_t I = Part * Count / 512, End = (Part + 1) * Count / 512; I < End; ++I)
			{
				if (G.Born[I] < 0.0f)
				{
					continue;
				}
				V3& P = G.P[I];
				const V3 C = InCells(P), V1 = A.Way(C.X, C.Y, C.Z), Half = InCells(P + V1 * (0.5f * Dt));
				V3 V = A.Way(Half.X, Half.Y, Half.Z);
				const float U = Tears * std::min(V.Long(), 14.0f);
				V = V + Small_.Of(P.X * 0.62f + 31.0f, P.Y * 0.62f - 0.5f * T, P.Z * 0.62f - 4.0f * T) * (0.55f * U) + Small_.Of(P.X * 0.21f - 9.0f, P.Y * 0.21f + 11.0f, P.Z * 0.21f - 1.6f * T) * U;
				P = P + V * Dt + V3{ D.N(), D.N(), D.N() } * (Small * std::sqrt(Dt) * (0.3f + 0.1f * V.Long()));
				P.Z = std::max(P.Z, 0.05f);
				// (what has been left behind by the column hangs about it in the still air of the box, where a real day's breeze takes
				// it off: older than the column takes to climb so high, it goes bit by bit)
				const bool bLeft = T - G.Born[I] > 10.0f + Num("climb", 0.24f) * P.Z && D.U() < Goes;
				if (bLeft || std::fabs(P.X) > 0.49f * H * static_cast<float>(CellsX) || std::fabs(P.Y) > 0.49f * H * static_cast<float>(CellsY) || P.Z > 0.985f * H * static_cast<float>(CellsZ))
				{
					G.Born[I] = -1.0f;
				}
			}
		}
	}

	/** The picture now into Out, Width by twice it, four floats a point, seen along Y. */
	void Take(const Grains& G, float EachS, int Width, std::vector<float>& Out, uint32_t Seed)
	{
		const int Nx = 2 * Width, Nz = 4 * Width, Ny = 72;
		static Field Box, Smooth;
		const size_t Row = static_cast<size_t>(Nx), Slice = Row * static_cast<size_t>(Nz);
		Box.assign(Slice * static_cast<size_t>(Ny), 0.0f);
		const float CellZ = HighM / static_cast<float>(Nz), Hides = Num("soot", 3800.0f) / EachS; // (square metres each)
		const auto WideAt = [](float Z) { return 2.0f * HalfWide(std::clamp(Z / HighM, 0.0f, 1.1f)); };
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < G.P.size(); ++I)
		{
			const V3 P = G.P[I];
			if (G.Born[I] < 0.0f || P.Z >= HighM * 0.9995f)
			{
				continue;
			}
			const float Wide = WideAt(P.Z), CellX = Wide / static_cast<float>(Nx);
			const float X = (P.X / Wide + 0.5f) * static_cast<float>(Nx) - 0.5f, Z = P.Z / CellZ - 0.5f;
			const float Which = static_cast<float>(((static_cast<uint32_t>(I) + Seed) * 3266489917u) >> 8) / 16777216.0f;
			const int Y = std::clamp(static_cast<int>((0.5f - P.Y / Wide) * static_cast<float>(Ny) - 0.5f + Which), 0, Ny - 1); // (the last slice is nearest the eye)
			if (X < 0.0f || Z < 0.0f || X >= static_cast<float>(Nx - 1) || Z >= static_cast<float>(Nz - 1))
			{
				continue;
			}
			const float Much = Hides / (CellX * CellZ);
			const int Ix = static_cast<int>(X), Iz = static_cast<int>(Z);
			const float Fx = X - static_cast<float>(Ix), Fz = Z - static_cast<float>(Iz);
			float* To = &Box[static_cast<size_t>(Y) * Slice + static_cast<size_t>(Iz) * Row + static_cast<size_t>(Ix)];
			#pragma omp atomic
			To[0] += Much * (1 - Fx) * (1 - Fz);
			#pragma omp atomic
			To[1] += Much * Fx * (1 - Fz);
			#pragma omp atomic
			To[Row] += Much * (1 - Fx) * Fz;
			#pragma omp atomic
			To[Row + 1] += Much * Fx * Fz;
		}
		// (the grains are fewer than the soot's: each slice is smoothed by two points, or the picture is sandy)
		Smooth.resize(Box.size());
		for (int Pass = 0; Pass < static_cast<int>(Num("smooth", 3.0f)); ++Pass)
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
		// (the light goes by coarser cells: as many points of the picture make one)
		const int Q = 4, Lx = Nx / Q, Lz = Nz / Q, Ly = Ny;
		const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * static_cast<size_t>(Lz) + static_cast<size_t>(Z)) * static_cast<size_t>(Lx) + static_cast<size_t>(X); };
		Field Thick(static_cast<size_t>(Lx) * static_cast<size_t>(Ly) * static_cast<size_t>(Lz)); // (what a metre of it stops)
		#pragma omp parallel for
		for (int Y = 0; Y < Ly; ++Y)
		{
			for (int Z = 0; Z < Nz; ++Z)
			{
				const float* From = &Box[static_cast<size_t>(Y) * Slice + static_cast<size_t>(Z) * Row];
				const float Deep = WideAt((static_cast<float>(Z) + 0.5f) * CellZ) / static_cast<float>(Ny);
				for (int X = 0; X < Nx; ++X)
				{
					Thick[Of(X / Q, Y, Z / Q)] += From[X] / (static_cast<float>(Q * Q) * Deep);
				}
			}
		}
		const float Lc = CellZ * static_cast<float>(Q), Darkens = Num("shade", 0.55f);
		const auto Lit = [&](float Dx, float Dy, float Dz)
		{
			Field L(Thick.size());
			#pragma omp parallel for schedule(dynamic, 1)
			for (int Y = 0; Y < Ly; ++Y)
			{
				for (int Z = 0; Z < Lz; ++Z)
				{
					const float Zm = (static_cast<float>(Z) + 0.5f) * Lc, Wide = WideAt(Zm);
					for (int X = 0; X < Lx; ++X)
					{
						// (where it is in metres, from the column's middle; Y toward the eye)
						float Px = ((static_cast<float>(X) + 0.5f) / static_cast<float>(Lx) - 0.5f) * Wide, Py = ((static_cast<float>(Y) + 0.5f) / static_cast<float>(Ly) - 0.5f) * Wide, Pz = Zm;
						float Went = std::max(1.5f, 0.02f * Wide), Sum = 0.5f * Went * Thick[Of(X, Y, Z)];
						for (int K = 0; K < 44; ++K)
						{
							Px += Dx * Went;
							Py += Dy * Went;
							Pz += Dz * Went;
							Went *= 1.05f;
							const float Here = WideAt(Pz);
							const int Ix = static_cast<int>(std::floor((Px / Here + 0.5f) * static_cast<float>(Lx))), Iy = static_cast<int>(std::floor((Py / Here + 0.5f) * static_cast<float>(Ly))), Iz = static_cast<int>(Pz / Lc);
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
		const Field Right = Lit(0.80f, 0.45f, 0.40f), Left = Lit(-0.80f, 0.45f, 0.40f), Above = Lit(0.0f, 0.34f, 0.94f);
		const int Rows = 2 * Width;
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
					for (int K = 0; K < 3; ++K) To[K] += 0.25f * Sum[K];
					To[3] += 0.25f * (1.0f - Clear);
				}
				// (the light of what is there, not of what is there times how much)
				if (To[3] > 1e-4f)
				{
					for (int K = 0; K < 3; ++K) To[K] /= To[3];
				}
			}
		}
	}
}

int main(int Count, char** Words)
{
	if (Count < 4)
	{
		std::fprintf(stderr, "plume <out file> <a picture's width> <seed> [share of the grains, 1] [name=value ...]\n");
		return 2;
	}
	const int Width = std::atoi(Words[2]);
	const uint32_t Seed = static_cast<uint32_t>(std::atoi(Words[3]));
	Hear(Count, Words, 4);
	const float Share = Count > 4 && !std::string(Words[4]).empty() && std::string(Words[4]).find('=') == std::string::npos ? static_cast<float>(std::atof(Words[4])) : 1.0f;
	const float EachS = 32000.0f * Share, Dt = Num("dt", 0.2f), First = Num("first", 170.0f);
	std::FILE* File = std::fopen(Words[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "cannot write %s\n", Words[1]);
		return 1;
	}
	Air A;
	Grains G;
	G.P.assign(static_cast<size_t>(EachS * 210.0f), V3{});
	G.Born.assign(G.P.size(), -1.0f);
	const Whirls Small_(Seed);
	Dice Late(Seed * 7u + 3u);
	std::vector<float> Picture;
	const int Shots = Before + Pictures, Between = static_cast<int>(Every / Dt + 0.5f), Lead = static_cast<int>(First / Dt + 0.5f), Only = static_cast<int>(Num("only", static_cast<float>(Shots)));
	int Step = 0;
	for (int Shot = 0; Shot < Shots && Shot < Only; ++Shot)
	{
		for (const int Till = Lead + Shot * Between; Step < Till; ++Step)
		{
			Go(A, G, Small_, static_cast<float>(Step) * Dt, Dt, EachS, Late);
			if (Step % 100 == 99)
			{
				float Fast = 0.0f;
				for (const float One : A.Vz) Fast = std::max(Fast, One);
				std::fprintf(stderr, "%.0f s, %.1f m/s at the most\n", static_cast<float>(Step + 1) * Dt, Fast);
			}
		}
		Take(G, EachS, Width, Picture, Seed);
		std::fwrite(Picture.data(), sizeof(float), Picture.size(), File);
		std::fprintf(stderr, "picture %d of %d\n", Shot + 1, Shots);
	}
	std::fclose(File);
	// (how fast it climbs and how wide it is, tenth by tenth of the picture: the game lays each picture on the next by it)
	double Up[10] = {}, Off[10] = {}, Much[10] = {};
	for (size_t I = 0; I < G.P.size(); ++I)
	{
		const V3 P = G.P[I];
		const int K = static_cast<int>(10.0f * P.Z / HighM);
		if (G.Born[I] < 0.0f || K >= 10) continue;
		const V3 C = InCells(P);
		Up[K] += A.Way(C.X, C.Y, C.Z).Z;
		Off[K] += P.X * P.X;
		Much[K] += 1.0;
	}
	for (int K = 0; K < 10; ++K) std::printf("%3.0f m: %4.1f m/s up, %5.1f m to its side of %5.1f\n", (K + 0.5) * 0.1 * HighM, Up[K] / std::max(1.0, Much[K]), 1.5 * std::sqrt(Off[K] / std::max(1.0, Much[K])), HalfWide((static_cast<float>(K) + 0.5f) * 0.1f));
	return 0;
}
