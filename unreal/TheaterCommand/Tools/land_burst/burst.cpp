// A shell bursting in the ground, simulated and filmed, for the land battle (sheet.py makes the sheet of it; make_sheet.sh
// runs all). Not part of the game: it makes T_LandBurst.png once.
//
//     burst <out file> <a picture's width> <pictures> <seed> [share of the grains, 1] [only every so many pictures, 1] [name=value ...]
//
// What is thrown up is some millions of grains of four kinds, each as heavy as it is: the charge's black smoke, which goes
// where the air goes; dust; grit, which the air holds back; and clods, which fly as they were thrown and fall. The earth
// leaves the crater in streams, the head of each the fastest, so each is drawn out into a spike; a low sheet of dust runs
// out over the ground; where a clod comes down a little more dust jumps up. The air itself is reckoned on a grid (the gas
// that pushes it apart, the heat that lifts it, the earth that drags it along, no air made or lost anywhere else), so the
// smoke rolls over and folds in on itself as smoke does.
//
// The light that reaches each place is reckoned through what lies between, in a box of thin upright slices seen from the
// side, and the slices are laid one over the other. Each picture is as high as it is wide, times four floats: how much light
// comes back to the eye from the right, from above and from the left, and how much it hides. A clod gives back less light
// than dust does, and the charge's smoke least of all. The earth goes 22 metres high in a picture of 40; a smaller burst is
// the same film, sooner over. There is no wind in it: the game leans it.
#ifndef BURST_CELLS
#define BURST_CELLS 128 // (fewer for a quick look)
#endif
#define BURST_WIDE_M 40.0f
#define SMOKE_CELLS_X BURST_CELLS
#define SMOKE_CELLS_Y BURST_CELLS
#define SMOKE_CELLS_Z BURST_CELLS
#define SMOKE_CELL_M (BURST_WIDE_M / static_cast<float>(BURST_CELLS))
#include "smoke_box.h"

#include <cstdio>

namespace
{
	constexpr float Wide = BURST_WIDE_M;          // (what a picture shows, metres, both ways)
	constexpr float Under = 1.0f;                 // (and how much of that is under the ground)
	constexpr float Lasts = 14.0f;                // (seconds from the burst to the last picture)
	constexpr int N = BURST_CELLS;                // (the air's cells each way)

	enum Kind : uint8_t { Smoke, Dust, Grit, Clod, Gone, Rides };

	/** All that flies. */
	struct Grains
	{
		std::vector<V3> P, V;
		std::vector<float> Holds;  // (seconds in which the air has it: its speed of fall over gravity)
		std::vector<float> Kg;     // (what it weighs, for the air it drags; one grain stands for many)
		std::vector<float> Hides;  // (square metres)
		std::vector<float> Lives;  // (seconds in which so much of it is thinned away)
		std::vector<uint8_t> Is;
		std::vector<uint32_t> On;  // (what clings to a clod: which one, and when it is shaken off it, a hundredth of a second each)
		std::vector<uint32_t> Off;
		size_t First = 0;          // (the first that clings; they are the last of the list)
		void Add(Kind Of, const V3& Place, const V3& Way, float Falls, float Weighs, float Covers, float Lasts_)
		{
			P.push_back(Place);
			V.push_back(Way);
			Holds.push_back(Falls / Gravity);
			Kg.push_back(Weighs);
			Hides.push_back(Covers);
			Lives.push_back(Lasts_);
			Is.push_back(Of);
		}
	};

	V3 Aimed(float Up, float Round) { return { std::cos(Up) * std::cos(Round), std::cos(Up) * std::sin(Round), std::sin(Up) }; }

	Grains Burst(uint32_t Seed, float Share)
	{
		Grains G;
		Dice D(Seed * 131u + 5u);
		const auto Many = [&](float Count) { return static_cast<int>(Count * Share); };
		const float Fast = Num("fast", 34.0f);
		// (the streams of earth: most of them steep, higher on one side than on the other, a few long thin ones over all the rest)
		const float Leans = 2 * Pi * D.U(), Lean = Num("lean", 0.10f) * D.U(0.4f, 1.4f);
		const int Streams = static_cast<int>(Num("streams", 140.0f));
		const float DustM2 = Num("dust_m2", 1700.0f), GritM2 = Num("grit_m2", 3400.0f), EarthKg = Num("earth_kg", 1300.0f);
		std::vector<float> Shares;
		float Sum = 0.0f;
		for (int I = 0; I < Streams; ++I)
		{
			Shares.push_back(std::exp(0.9f * D.N()));
			Sum += Shares.back();
		}
		for (int I = 0; I < Streams; ++I)
		{
			const float Much = Shares[static_cast<size_t>(I)] / Sum;
			const float Out = std::pow(D.U(), 0.75f); // (0 straight up, 1 the crown's rim)
			const float Round = 2 * Pi * D.U(), Up = 0.5f * Pi - Num("open", 0.72f) * Out + 0.05f * D.N();
			const bool bLong = D.U() < 0.22f;
			const float Tight = bLong ? D.U(0.012f, 0.03f) : D.U(0.035f, 0.11f);
			const float Speed = Fast * (bLong ? D.U(1.0f, 1.25f) : D.U(0.62f, 1.0f)) * (1.0f - 0.38f * Out);
			const V3 Foot{ 0.75f * Out * std::cos(Round) + 0.2f * D.N(), 0.75f * Out * std::sin(Round) + 0.2f * D.N(), -0.1f };
			const auto Throw = [&](Kind Of, int Count, float Least, float Most, float M2, float Weighs, float Lasts0, float Lasts1)
			{
				for (int K = 0; K < Count; ++K)
				{
					// (the head of a stream the fastest and the thinnest)
					const float S = std::pow(D.U(), 1.25f), Off = Tight * (1.15f - 0.6f * S);
					const V3 Way = Aimed(Up + Off * D.N(), Round + Off * D.N() / std::max(0.2f, std::cos(Up)));
					const float Falls = Least * std::pow(Most / Least, D.U());
					V3 Goes = Way * (Speed * (0.04f + 0.96f * S) * (1.0f + 0.05f * D.N()));
					Goes.X += Lean * Goes.Z * std::cos(Leans);
					Goes.Y += Lean * Goes.Z * std::sin(Leans);
					G.Add(Of, Foot + V3{ 0.12f * D.N(), 0.12f * D.N(), 0.1f * D.U() }, Goes, Falls, Weighs / static_cast<float>(Count), M2 / static_cast<float>(Count), D.U(Lasts0, Lasts1));
				}
			};
			Throw(Dust, Many(900000.0f * Much), Num("dust_slow", 0.05f), Num("dust_fast", 0.9f), DustM2 * Much, Num("dust_kg", 0.02f) * EarthKg * Much, 6.0f, 16.0f);
			Throw(Grit, Many(1500000.0f * Much), 2.5f, 15.0f, GritM2 * Much, 0.6f * EarthKg * Much, 30.0f, 60.0f);
			Throw(Clod, static_cast<int>(6000.0f * Much), 16.0f, 34.0f, 0.0f, 0.3f * EarthKg * Much, 99.0f, 99.0f);
		}
		// (a clod's own size; most are small)
		for (size_t I = 0; I < G.Is.size(); ++I)
		{
			if (G.Is[I] == Clod)
			{
				const float R = 0.03f + 0.13f * std::pow(D.U(), 5.0f);
				G.Hides[I] = Pi * R * R;
			}
		}
		// (the earth that clings to the bigger clods and is shaken off on the way: the trail each draws behind it)
		std::vector<uint32_t> Big;
		for (size_t I = 0; I < G.Is.size(); ++I)
		{
			if (G.Is[I] == Clod && G.Hides[I] > Pi * 0.045f * 0.045f)
			{
				Big.push_back(static_cast<uint32_t>(I));
			}
		}
		const size_t Clings = Big.size();
		// (the low sheet that runs out over the ground)
		const int Low = Many(420000.0f);
		float Lobes[7];
		for (float& One : Lobes)
		{
			One = 2 * Pi * D.U();
		}
		for (int K = 0; K < Low; ++K)
		{
			const float Round = 2 * Pi * D.U(), Far = 1.0f + 0.35f * std::sin(3.0f * Round + Lobes[0]) + 0.3f * std::sin(7.0f * Round + Lobes[1]) + 0.25f * std::sin(13.0f * Round + Lobes[2]);
			const V3 Way = Aimed(0.03f + 0.32f * std::pow(D.U(), 1.8f), Round);
			G.Add(Dust, V3{ std::cos(Round), std::sin(Round), 0.0f } * D.U(0.5f, 1.2f) + V3{ 0.0f, 0.0f, 0.05f + 0.2f * D.U() }, Way * (Num("sheet", 26.0f) * Far * std::pow(D.U(), 0.7f)), D.U(0.2f, 1.6f), 0.01f * EarthKg / static_cast<float>(Low), Num("sheet_m2", 500.0f) / static_cast<float>(Low), D.U(5.0f, 12.0f));
		}
		// (the charge's own smoke, in the ball of gas)
		const int Black = Many(1100000.0f);
		for (int K = 0; K < Black; ++K)
		{
			V3 To{ D.N(), D.N(), std::fabs(D.N()) };
			To = To * (std::cbrt(D.U()) / std::max(0.05f, To.Long()));
			G.Add(Smoke, To * (1.3f + 0.25f * std::sin(3.0f * To.X + 5.0f * To.Y + Lobes[3]) + 0.2f * std::sin(7.0f * To.Z + 4.0f * To.X + Lobes[4])) + V3{ 0.12f * D.N(), 0.12f * D.N(), 0.1f + 0.1f * D.U() }, To * D.U(6.0f, 32.0f), 0.02f, 1.5f / static_cast<float>(Black), Num("smoke_m2", 850.0f) / static_cast<float>(Black), D.U(6.0f, 20.0f));
		}
		G.First = G.Is.size();
		if (Clings > 0)
		{
			const float M2 = Num("trail_m2", 1000.0f);
			float All = 0.0f;
			for (const uint32_t One : Big)
			{
				All += G.Hides[One];
			}
			for (const uint32_t One : Big)
			{
				const float Part = G.Hides[One] / All;
				const int Each = Many(1300000.0f * Part);
				const float Until = D.U(0.5f, 1.7f);
				for (int K = 0; K < Each; ++K)
				{
					G.Add(Rides, G.P[One], G.V[One], 0.4f * std::pow(12.0f, D.U()), 0.01f * EarthKg * Part / static_cast<float>(Each), M2 * Part / static_cast<float>(Each), D.U(3.0f, 9.0f));
					G.On.push_back(One);
					G.Off.push_back(static_cast<uint32_t>(100.0f * (0.02f + Until * std::pow(D.U(), 1.7f))));
				}
			}
		}
		return G;
	}

	/** One step of it all, Dt seconds on from T. */
	void Go(Air& A, Grains& G, float T, float Dt, Dice& Late)
	{
		A.Carry(Dt);
		A.Whirl(Num("whirl", 1.1f), Dt);
		// (the gas: it makes room for itself in the first instants)
		std::fill(A.Gives.begin(), A.Gives.end(), 0.0f);
		const float GasS = 0.05f, GasM3 = Num("gas_m3", 70.0f), Ball = 1.5f;
		if (T < GasS)
		{
			const float Each = std::min(Dt, GasS - T) / Dt * GasM3 / GasS / (2.0f / 3.0f * Pi * Ball * Ball * Ball);
			constexpr int Few = static_cast<int>(2.4f / H) + 1;
			for (int Z = 0; Z < Few; ++Z)
			{
				for (int Y = N / 2 - Few; Y < N / 2 + Few; ++Y)
				{
					for (int X = N / 2 - Few; X < N / 2 + Few; ++X)
					{
						const V3 P{ (static_cast<float>(X) + 0.5f) * H - 0.5f * Wide, (static_cast<float>(Y) + 0.5f) * H - 0.5f * Wide, (static_cast<float>(Z) + 0.5f) * H };
						A.Gives[At(X, Y, Z)] = Each * std::clamp((Ball - P.Long()) / H + 0.5f, 0.0f, 1.0f);
					}
				}
			}
		}
		// (what flies in it drags it along, and the charge's heat lifts it)
		for (Field* F : { &A.PullX, &A.PullY, &A.PullZ, &A.Load, &A.Heat })
		{
			std::fill(F->begin(), F->end(), 0.0f);
		}
		const size_t All = G.P.size();
		const float Warm = Num("heat", 24000.0f) * std::exp(-T / Num("cools", 5.0f)); // (kilograms of air times degrees)
		size_t Smokes = 0;
		#pragma omp parallel for reduction(+ : Smokes)
		for (size_t I = 0; I < All; ++I)
		{
			Smokes += G.Is[I] == Smoke ? 1u : 0u;
		}
		const float HeatEach = Warm / static_cast<float>(std::max<size_t>(Smokes, 1)) / AirKg * Gravity / 290.0f * Dt;
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < All; ++I)
		{
			if (G.Is[I] == Gone || G.Is[I] == Rides)
			{
				continue;
			}
			const V3& P = G.P[I];
			const int X = static_cast<int>((P.X + 0.5f * Wide) / H), Y = static_cast<int>((P.Y + 0.5f * Wide) / H), Z = static_cast<int>(std::max(P.Z, 0.0f) / H);
			if (X < 1 || Y < 1 || X >= N - 1 || Y >= N - 1 || Z >= N - 1)
			{
				continue;
			}
			const size_t J = At(X, Y, Z);
			const float K = G.Kg[I] / AirKg * Dt / (G.Holds[I] + Dt);
			#pragma omp atomic
			A.PullX[J] += K * G.V[I].X;
			#pragma omp atomic
			A.PullY[J] += K * G.V[I].Y;
			#pragma omp atomic
			A.PullZ[J] += K * G.V[I].Z;
			#pragma omp atomic
			A.Load[J] += K;
			if (G.Is[I] == Smoke)
			{
				#pragma omp atomic
				A.Heat[J] += HeatEach;
			}
		}
		A.Drag(40.0f * Dt);
		A.Calm(Dt);
		A.Stir(T, Num("stir", 10.0f) * std::exp(-T / 3.0f) * Dt, Late);
		A.Hold(T < 0.6f ? 60 : 36);
		// (and the grains go: with the air as far as it has them, and a little whirl of their own too small for the grid)
		const uint64_t Step = Late.Next();
		// (the eddies too small for the grid: they shake the smoke loose at its edges, which else stands in hard round heads; the
		// thrown earth only once it hangs, or its spikes would blur before they are drawn out)
		const float Small = Num("small", 0.8f), SmallEarth = Small * (0.35f + 0.65f * std::clamp((T - 0.6f) / 1.5f, 0.0f, 1.0f));
		#pragma omp parallel for schedule(static)
		for (size_t Part = 0; Part < 512; ++Part)
		{
			Dice D(Step + 977u * Part);
			for (size_t I = Part * All / 512, End = (Part + 1) * All / 512; I < End; ++I)
			{
				if (G.Is[I] == Gone)
				{
					continue;
				}
				V3& P = G.P[I];
				V3& V = G.V[I];
				if (G.Is[I] == Rides)
				{
					// (somewhere on the way that its clod went in this step, if it comes off now)
					const size_t On = G.On[I - G.First];
					if (100.0f * T >= static_cast<float>(G.Off[I - G.First]))
					{
						const V3 Went = G.V[On];
						P = G.P[On] - Went * (Dt * D.U()) + V3{ D.N(), D.N(), D.N() } * 0.07f;
						V = Went * D.U(0.35f, 0.9f);
						G.Is[I] = G.Is[On] == Clod && P.Z > 0.1f ? Dust : Gone;
					}
					continue;
				}
				const V3 Blows = A.Way((P.X + 0.5f * Wide) / H, (P.Y + 0.5f * Wide) / H, P.Z / H);
				const float Holds = G.Holds[I], K = 1.0f / (1.0f + Dt / Holds);
				V = (V + Blows * (Dt / Holds) + V3{ 0.0f, 0.0f, -Gravity * Dt }) * K;
				const float Shakes = G.Is[I] == Clod ? 0.0f : (G.Is[I] == Smoke ? Small : SmallEarth) * std::sqrt(Dt) * std::min(1.2f, 0.10f + 0.09f * (Blows - V).Long() + 0.05f * Blows.Long());
				P = P + V * Dt + V3{ D.N(), D.N(), D.N() } * Shakes;
				if (P.Z < 0.02f)
				{
					if (G.Is[I] == Clod || G.Is[I] == Grit)
					{
						if (T > 0.15f && V.Z < -4.0f && D.U() < (G.Is[I] == Clod ? 1.0f : 0.05f))
						{
							// (it comes down, and dust jumps up where it does)
							G.Is[I] = Dust;
							G.Hides[I] = G.Is[I] == Clod ? 0.03f : 0.4f * G.Hides[I];
							G.Holds[I] = 0.06f;
							G.Kg[I] = 0.0f;
							V = V3{ 1.5f * D.N(), 1.5f * D.N(), 2.0f * D.U() };
							P.Z = 0.05f;
						}
						else if (V.Z < 0.0f && T > 0.1f)
						{
							G.Is[I] = Gone;
						}
						continue;
					}
					// (dust that lies on the ground is seen no more)
					P.Z = 0.02f + 0.05f * D.U();
					V.Z = std::max(V.Z, 0.0f);
					if (T > 0.3f && D.U() < 8.0f * Dt)
					{
						G.Is[I] = Gone;
						continue;
					}
				}
				if (std::fabs(P.X) > 0.5f * Wide || std::fabs(P.Y) > 0.5f * Wide || P.Z > Wide)
				{
					G.Is[I] = Gone;
				}
			}
		}
	}

	/** The picture of it as it is at T, into Out: Width by Width, four floats a point. */
	void Take(const Grains& G, float T, int Width, std::vector<float>& Out)
	{
		// (two boxes of slices: how much hides, and how much of the light it gives back; twice as fine as the picture is kept)
		const int Nx = 2 * Width, Nz = 2 * Width, Ny = 64;
		const float Cell = Wide / static_cast<float>(Nx), Deep = Wide / static_cast<float>(Ny);
		static Field Box, Back;
		Box.assign(static_cast<size_t>(Nx) * static_cast<size_t>(Nz) * static_cast<size_t>(Ny), 0.0f);
		Back.assign(Box.size(), 0.0f);
		const float Each = 1.0f / (Cell * Cell);
		const float Gives[4] = { Num("smoke_light", 0.42f), 1.0f, 0.80f, 0.62f };
		#pragma omp parallel for schedule(static)
		for (size_t I = 0; I < G.P.size(); ++I)
		{
			const uint8_t Is = G.Is[I];
			if (Is == Gone || Is == Rides)
			{
				continue;
			}
			// (a grain lies somewhere on the way that it goes while the picture is open)
			const float Open = Is == Clod ? 0.0f : 0.014f * static_cast<float>((static_cast<uint32_t>(I) * 2654435761u) >> 8) / 16777216.0f;
			const V3 P = G.P[I] - G.V[I] * Open;
			const float X = (P.X + 0.5f * Wide) / Cell - 0.5f, Z = (P.Z + Under) / Cell - 0.5f;
			// (of the two slices it lies between it takes one or the other, the nearer the likelier: put in its own alone, a thick
			// ball of smoke has a slice's edge on it wherever the next one ends, and stands there as a set of rings)
			const float Which = static_cast<float>((static_cast<uint32_t>(I) * 3266489917u) >> 8) / 16777216.0f;
			const int Y = std::clamp(static_cast<int>((P.Y + 0.5f * Wide) / Deep - 0.5f + Which), 0, Ny - 1);
			const auto Lay = [&](int Ix, int Iz, float Hides)
			{
				if (Ix < 0 || Iz < 0 || Ix >= Nx || Iz >= Nz)
				{
					return;
				}
				const size_t J = (static_cast<size_t>(Y) * static_cast<size_t>(Nz) + static_cast<size_t>(Iz)) * static_cast<size_t>(Nx) + static_cast<size_t>(Ix);
				#pragma omp atomic
				Box[J] += Hides;
				#pragma omp atomic
				Back[J] += Hides * Gives[Is];
			};
			if (Is == Clod)
			{
				// (a lump, drawn out by its way while the picture is open)
				const float R = std::sqrt(G.Hides[I] / Pi) / Cell, Opens = 0.014f / Cell;
				const float Dx = G.V[I].X * Opens, Dz = G.V[I].Z * Opens;
				const int Bits = 1 + static_cast<int>(std::sqrt(Dx * Dx + Dz * Dz));
				const float Solid = 5.0f / static_cast<float>(Bits) * std::min(1.0f, R * R * Pi);
				const int Reach = static_cast<int>(R) + 1;
				for (int K = 0; K < Bits; ++K)
				{
					const float Px = X - Dx * static_cast<float>(K) / static_cast<float>(Bits), Pz = Z - Dz * static_cast<float>(K) / static_cast<float>(Bits);
					for (int Iz = static_cast<int>(Pz) - Reach; Iz <= static_cast<int>(Pz) + Reach + 1; ++Iz)
					{
						for (int Ix = static_cast<int>(Px) - Reach; Ix <= static_cast<int>(Px) + Reach + 1; ++Ix)
						{
							const float Off = std::hypot(static_cast<float>(Ix) - Px, static_cast<float>(Iz) - Pz);
							const float Of = std::clamp(R + 0.5f - Off, 0.0f, 1.0f);
							if (Of > 0.0f)
							{
								Lay(Ix, Iz, Solid * Of);
							}
						}
					}
				}
				continue;
			}
			const float Hides = Each * G.Hides[I] * std::exp(-std::pow(T / G.Lives[I], 2.0f));
			if (X < 0.0f || Z < 0.0f)
			{
				continue;
			}
			const int Ix = static_cast<int>(X), Iz = static_cast<int>(Z);
			const float Fx = X - static_cast<float>(Ix), Fz = Z - static_cast<float>(Iz);
			Lay(Ix, Iz, Hides * (1 - Fx) * (1 - Fz));
			Lay(Ix + 1, Iz, Hides * Fx * (1 - Fz));
			Lay(Ix, Iz + 1, Hides * (1 - Fx) * Fz);
			Lay(Ix + 1, Iz + 1, Hides * Fx * Fz);
		}
		// (the light goes by coarser cells, half as deep as they are wide in a slice)
		const int Q = 4, Lx = Nx / Q, Lz = Nz / Q, Ly = Ny;
		const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * static_cast<size_t>(Lz) + static_cast<size_t>(Z)) * static_cast<size_t>(Lx) + static_cast<size_t>(X); };
		Field Thick(static_cast<size_t>(Lx) * static_cast<size_t>(Ly) * static_cast<size_t>(Lz)); // (what a metre of it stops)
		#pragma omp parallel for
		for (int Y = 0; Y < Ly; ++Y)
		{
			for (int Z = 0; Z < Nz; ++Z)
			{
				const float* Row = &Box[(static_cast<size_t>(Y) * static_cast<size_t>(Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(Nx)];
				for (int X = 0; X < Nx; ++X)
				{
					Thick[Of(X / Q, Y, Z / Q)] += std::min(Row[X], 3.0f) / (static_cast<float>(Q * Q) * Deep);
				}
			}
		}
		const float Lc = Cell * static_cast<float>(Q);
		const auto Lit = [&](float Dx, float Dy, float Dz)
		{
			// (a step is so long that it goes one coarse cell on, the way it goes the most)
			const float Long = 0.32f;
			Field L(Thick.size());
			#pragma omp parallel for schedule(dynamic, 1)
			for (int Y = 0; Y < Ly; ++Y)
			{
				for (int Z = 0; Z < Lz; ++Z)
				{
					for (int X = 0; X < Lx; ++X)
					{
						float Sum = 0.0f, Px = static_cast<float>(X), Py = static_cast<float>(Y), Pz = static_cast<float>(Z), Went = Long;
						Sum += 0.5f * Went * Thick[Of(X, Y, Z)];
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
						L[Of(X, Y, Z)] = Through(0.8f * Sum);
					}
				}
			}
			return L;
		};
		const Field Right = Lit(0.80f, 0.45f, 0.40f), Left = Lit(-0.80f, 0.45f, 0.40f), Above = Lit(0.0f, 0.25f, 0.97f);
		Out.assign(static_cast<size_t>(Width) * static_cast<size_t>(Width) * 4u, 0.0f);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int Row = 0; Row < Width; ++Row)
		{
			for (int Col = 0; Col < Width; ++Col)
			{
				float* To = &Out[(static_cast<size_t>(Row) * static_cast<size_t>(Width) + static_cast<size_t>(Col)) * 4u];
				for (int Sub = 0; Sub < 4; ++Sub)
				{
					const int X = 2 * Col + (Sub & 1), Z = Nz - 1 - (2 * Row + (Sub >> 1));
					const float Hx = std::clamp((static_cast<float>(X) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lx - 1)), Hz = std::clamp((static_cast<float>(Z) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lz - 1));
					const int X0 = static_cast<int>(Hx), Z0 = static_cast<int>(Hz), X1 = std::min(X0 + 1, Lx - 1), Z1 = std::min(Z0 + 1, Lz - 1);
					const float Fx = Hx - static_cast<float>(X0), Fz = Hz - static_cast<float>(Z0);
					float Clear = 1.0f, Sum[3] = {};
					for (int Y = Ny - 1; Y >= 0 && Clear > 0.002f; --Y)
					{
						const size_t J = (static_cast<size_t>(Y) * static_cast<size_t>(Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(Nx) + static_cast<size_t>(X);
						const float Much = Box[J];
						if (Much <= 0.0f)
						{
							continue;
						}
						const float Stops = 1.0f - std::exp(-Much), Gave = Clear * Stops * Back[J] / Much;
						const auto Here = [&](const Field& L)
						{
							return (L[Of(X0, Y, Z0)] * (1 - Fx) + L[Of(X1, Y, Z0)] * Fx) * (1 - Fz) + (L[Of(X0, Y, Z1)] * (1 - Fx) + L[Of(X1, Y, Z1)] * Fx) * Fz;
						};
						Sum[0] += Gave * Here(Right);
						Sum[1] += Gave * Here(Above);
						Sum[2] += Gave * Here(Left);
						Clear *= 1.0f - Stops;
					}
					for (int C = 0; C < 3; ++C)
					{
						To[C] += 0.25f * Sum[C];
					}
					To[3] += 0.25f * (1.0f - Clear);
				}
			}
		}
	}
}

int main(int Count, char** Words)
{
	if (Count < 5)
	{
		std::fprintf(stderr, "burst <out file> <a picture's width> <pictures> <seed> [share of the grains] [every so many pictures] [name=value ...]\n");
		return 2;
	}
	Hear(Count, Words, 7);
	const float Stop = Num("stop", 99.0f); // (for a quick look: no picture later than that)
	const int Width = std::atoi(Words[2]), Pictures = std::atoi(Words[3]), Every = Count > 6 ? std::max(1, std::atoi(Words[6])) : 1;
	const uint32_t Seed = static_cast<uint32_t>(std::atoi(Words[4]));
	const float Share = Count > 5 ? static_cast<float>(std::atof(Words[5])) : 1.0f;
	std::FILE* File = std::fopen(Words[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "%s cannot be written\n", Words[1]);
		return 1;
	}
	Air A;
	Grains G = Burst(Seed, Share);
	Dice Late(Seed + 991u);
	std::vector<float> Picture;
	float T = 0.0f;
	for (int I = 0; I < Pictures; ++I)
	{
		// (close together while it is thrown up, further apart as it hangs: TheaterFxCore's BurstPicture has the same)
		const float Part = static_cast<float>(I) / static_cast<float>(Pictures - 1), Until = Lasts * Part * Part + 0.02f;
		if (Until > Stop)
		{
			break;
		}
		while (T < Until - 1e-5f)
		{
			const float Dt = std::min(Until - T, T < 0.12f ? 0.003f : T < 0.5f ? 0.008f : T < 2.0f ? 0.016f : 0.034f);
			Go(A, G, T, Dt, Late);
			T += Dt;
		}
		if (I % Every == 0)
		{
			Take(G, T, Width, Picture);
			std::fwrite(Picture.data(), sizeof(float), Picture.size(), File);
		}
	}
	std::fclose(File);
	return 0;
}
