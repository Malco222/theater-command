// A big shell's column of water, simulated and filmed, for the sea battle's splashes (sheet.py makes the sheet of it;
// make_sheet.sh runs all). Not part of the game: it makes T_SeaSplash.png once.
//
//     splash <out file> <a picture's width> <pictures> <seed> [only this picture]
//
// The water leaves the sea as some seventy jets close together, each throwing for about a second, the first of it the
// fastest, so the column is full from the sea to its head at every moment. A jet breaks up as it goes: lumps of it fly on
// and fall as heavy water does, and spray torn off them is stopped by the air, hangs, whirls and settles. A ring of low
// broken water goes out round the foot, and more is thrown up where the column comes down.
//
// Millions of drops are laid in a box of thin upright slices seen from the side; the light that reaches each place of it is
// reckoned through the water between, and the slices are laid one over the other. Each picture is <width> wide and twice as
// high, times four floats: how much light gets to the water seen there from the right, from above and from the left, and how
// much it hides. The column is 60 metres high in a picture 72 high; a smaller one is the same film, sooner over.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
	constexpr float Pi = 3.14159265f;
	constexpr float High = 60.0f;                  // (the column's height, metres)
	constexpr float Tall = 72.0f, Broad = 36.0f;   // (what a picture shows, metres)
	constexpr float UnderSea = 1.5f;               // (and how much of that is under the sea's level)
	constexpr float Lasts = 11.0f;                 // (seconds from the hit to the last picture)
	constexpr float Gravity = 9.81f, DragK = 0.0075f;
	constexpr float Step = 0.02f;
	constexpr int Steps = static_cast<int>(Lasts / Step) + 2;

	struct V3
	{
		float X = 0, Y = 0, Z = 0;
		V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		V3 operator*(float K) const { return { X * K, Y * K, Z * K }; }
		float Long() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	};

	/** Its own dice, one row of them for each lump and each drop, so that a picture does not depend on the others. */
	struct Dice
	{
		uint64_t S;
		explicit Dice(uint64_t Seed) : S(Seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) { Next(); }
		uint32_t Next()
		{
			S ^= S >> 12;
			S ^= S << 25;
			S ^= S >> 27;
			return static_cast<uint32_t>((S * 0x2545F4914F6CDD1Dull) >> 32);
		}
		float U() { return (static_cast<float>(Next() >> 8) + 0.5f) / 16777216.0f; }
		float U(float A, float B) { return A + (B - A) * U(); }
		float N() // (a normal one, held to three of its widths)
		{
			const float R = std::sqrt(-2.0f * std::log(U())), W = 2 * Pi * U();
			return std::clamp(R * std::cos(W), -3.0f, 3.0f);
		}
	};

	/** Whirling air: a field without sources, the same again after Side cells each way. */
	struct Whirls
	{
		static constexpr int Side = 48;
		std::vector<V3> At;
		explicit Whirls(uint32_t Seed) : At(static_cast<size_t>(Side) * Side * Side)
		{
			Dice D(Seed + 77u);
			struct Wave
			{
				V3 K, A;
				float Phase;
			};
			std::vector<Wave> Waves;
			for (int I = 0; I < 90; ++I)
			{
				const auto Whole = [&]() { return std::round(D.U(-5.0f, 5.0f)); };
				const V3 K{ Whole(), Whole(), Whole() };
				const float Len = K.Long();
				if (Len < 1.0f || Len > 5.5f)
				{
					continue;
				}
				const V3 R{ D.N(), D.N(), D.N() };
				const V3 A{ K.Y * R.Z - K.Z * R.Y, K.Z * R.X - K.X * R.Z, K.X * R.Y - K.Y * R.X }; // (square to the wave: no sources)
				Waves.push_back({ K, A * (std::pow(Len, -0.8f) / std::max(0.2f, A.Long())), 2 * Pi * D.U() });
			}
			float Most = 0.0f;
			for (int Z = 0; Z < Side; ++Z)
			{
				for (int Y = 0; Y < Side; ++Y)
				{
					for (int X = 0; X < Side; ++X)
					{
						V3 Sum;
						for (const Wave& W : Waves)
						{
							Sum = Sum + W.A * std::sin(2 * Pi / Side * (W.K.X * static_cast<float>(X) + W.K.Y * static_cast<float>(Y) + W.K.Z * static_cast<float>(Z)) + W.Phase);
						}
						At[Spot(X, Y, Z)] = Sum;
						Most += Sum.X * Sum.X + Sum.Y * Sum.Y + Sum.Z * Sum.Z;
					}
				}
			}
			const float K = 1.0f / std::sqrt(Most / static_cast<float>(At.size()));
			for (V3& One : At)
			{
				One = One * K;
			}
		}
		static size_t Spot(int X, int Y, int Z) { return (static_cast<size_t>(Z) * Side + static_cast<size_t>(Y)) * Side + static_cast<size_t>(X); }
		/** The air's way at P, a whirl of the largest size being Wide metres across. */
		V3 operator()(const V3& P, float Wide) const
		{
			const float K = static_cast<float>(Side) / (2.0f * Wide);
			const auto Fold = [](float V, int& Low, int& Up)
			{
				const float F = std::floor(V);
				Low = static_cast<int>(F) % Side;
				Low += Low < 0 ? Side : 0;
				Up = Low + 1 == Side ? 0 : Low + 1;
				return V - F;
			};
			int X0, X1, Y0, Y1, Z0, Z1;
			const float Fx = Fold(P.X * K, X0, X1), Fy = Fold(P.Y * K, Y0, Y1), Fz = Fold(P.Z * K, Z0, Z1);
			const auto Mix = [](const V3& A, const V3& B, float S) { return A + (B - A) * S; };
			return Mix(Mix(Mix(At[Spot(X0, Y0, Z0)], At[Spot(X1, Y0, Z0)], Fx), Mix(At[Spot(X0, Y1, Z0)], At[Spot(X1, Y1, Z0)], Fx), Fy),
				Mix(Mix(At[Spot(X0, Y0, Z1)], At[Spot(X1, Y0, Z1)], Fx), Mix(At[Spot(X0, Y1, Z1)], At[Spot(X1, Y1, Z1)], Fx), Fy), Fz);
		}
	};

	/** A lump of a jet: where it is at every step from the moment it leaves the sea, and what becomes of it. */
	struct Lump
	{
		float Leaves = 0.0f;  // (seconds after the hit)
		float Breaks = 2.0f;  // (seconds of flight till half of its spray is torn off)
		float Wide = 0.4f, Spreads = 0.5f; // (metres, and metres a second)
		float Water = 1.0f;   // (how much it hides, against the others)
		float Misty = 0.5f;   // (the share of its drops that turn to spray)
		uint32_t Own = 0;
		std::vector<V3> Way;  // (Step apart; it ends where it is back on the sea)
	};

	void Fly(Lump& L, V3 P, V3 V)
	{
		L.Way.push_back(P);
		for (int I = 1; I < Steps; ++I)
		{
			const float Fast = V.Long();
			V = V + V3{ -DragK * Fast * V.X, -DragK * Fast * V.Y, -Gravity - DragK * Fast * V.Z } * Step;
			P = P + V * Step;
			L.Way.push_back(P);
			if (P.Z < -2.0f && V.Z < 0.0f)
			{
				break;
			}
		}
	}
	/** How fast water leaves the sea that is to go Up metres high. */
	float ThrownFor(float Up) { return std::sqrt(Gravity / DragK * (std::exp(2.0f * DragK * Up) - 1.0f)); }

	std::vector<Lump> Throw(uint32_t Seed)
	{
		std::vector<Lump> All;
		Dice D(Seed * 131u + 5u);
		const auto Jet = [&](float Starts, float Flows, float Off, float Tilt, float Round, float Up, float Thick, int Lumps, float Misty)
		{
			const V3 Foot{ Off * std::cos(Round), Off * std::sin(Round), -1.0f };
			const float Own = D.U(0.75f, 1.35f);
			for (int I = 0; I < Lumps; ++I)
			{
				const float At = (static_cast<float>(I) + D.U()) / static_cast<float>(Lumps);
				Lump L;
				L.Leaves = Starts + Flows * At;
				// (the first water goes the highest; what follows gets less and less far)
				const float Reach = Up * (1.0f - 0.72f * std::pow(At, 0.8f)) * D.U(0.93f, 1.04f);
				const float Speed = ThrownFor(std::max(Reach + 1.0f, 1.5f));
				const float Lean = Tilt + 0.012f * D.N(), Way = Round + 0.05f * D.N();
				Fly(L, Foot + V3{ 0.4f * D.N(), 0.4f * D.N(), 0.0f } * Thick, V3{ std::sin(Lean) * std::cos(Way), std::sin(Lean) * std::sin(Way), std::cos(Lean) } * Speed);
				L.Breaks = (0.9f + 1.7f * D.U()) * std::sqrt(std::max(Up, 6.0f) / High);
				L.Wide = Thick * D.U(0.5f, 1.2f);
				L.Spreads = Thick * D.U(0.35f, 0.85f);
				L.Water = Own * std::exp(0.55f * D.N());
				L.Misty = Misty * D.U(0.7f, 1.3f);
				L.Own = D.Next();
				All.push_back(std::move(L));
			}
		};
		const float Tallest = 2 * Pi * D.U();
		// (the column: most of its jets go nearly straight up and nearly all the way, a few lean out and stop sooner)
		for (int I = 0; I < 58; ++I)
		{
			const float Out = std::sqrt(D.U());
			const float Tilt = 0.012f + 0.095f * Out * D.U(0.25f, 1.1f), Way = 2 * Pi * D.U();
			// (higher on one side than on the other, with a few thin ones over all the rest: no two heads alike, none level)
			const float Slant = 1.0f - Out * (0.17f - 0.17f * std::cos(Way - Tallest) + 0.09f * std::cos(3.0f * Way + Tallest));
			const bool bThin = D.U() < 0.16f;
			const float Up = High * (1.03f - 0.34f * Out * D.U() - 0.14f * D.U()) * Slant * (bThin ? 1.13f : 1.0f);
			Jet(0.16f * D.U(), D.U(0.9f, 1.7f), 3.0f * Out, Tilt, Way, Up, bThin ? D.U(0.25f, 0.45f) : D.U(0.42f, 0.95f), 110, 0.60f);
		}
		// (its skirt: shorter jets that lean out further, and the crown the hit throws up round them)
		for (int I = 0; I < 46; ++I)
		{
			Jet(0.25f * D.U(), D.U(0.5f, 1.1f), 3.0f + 1.8f * D.U(), D.U(0.10f, 0.32f), 2 * Pi * D.U(), High * D.U(0.12f, 0.42f), D.U(0.5f, 0.9f), 34, 0.6f);
		}
		for (int I = 0; I < 110; ++I)
		{
			Jet(0.12f * D.U(), D.U(0.2f, 0.5f), 3.6f + 2.2f * D.U(), D.U(0.35f, 1.05f), 2 * Pi * D.U(), High * D.U(0.02f, 0.13f) * D.U(0.6f, 1.0f), D.U(0.16f, 0.45f), 10, 0.8f);
		}
		// (and where the column comes down: the sea is thrown up round its foot from the third second to the eighth)
		for (int I = 0; I < 150; ++I)
		{
			const float When = 2.6f + 5.0f * std::pow(D.U(), 0.9f), Late = 1.0f - 0.5f * (When - 2.6f) / 5.0f;
			Jet(When, D.U(0.25f, 0.6f), 9.5f * std::sqrt(D.U()), D.U(0.05f, 0.85f), 2 * Pi * D.U(), High * D.U(0.02f, 0.12f) * Late, D.U(0.35f, 0.75f) * Late, 9, 0.8f);
		}
		return All;
	}

	/** Light through water: some of it goes straight, more of it is turned about in the white and comes through all the same. */
	float Through(float Water) { return 0.62f * std::exp(-Water) + 0.28f * std::exp(-0.30f * Water) + 0.10f * std::exp(-0.07f * Water); }

	struct Shot
	{
		int Nx, Nz, Ny = 40;             // (a picture's cells: twice as fine as it is kept; slices front to back)
		float Cell, Deep;                // (metres)
		std::vector<float> Box;          // (how much water: slice by slice, row by row)
		explicit Shot(int Width) : Nx(Width * 2), Nz(Width * 4), Cell(Broad / static_cast<float>(Width * 2)), Deep(Broad / 40.0f), Box(static_cast<size_t>(Width * 2) * static_cast<size_t>(Width * 4) * 40u) {}
	};

	constexpr int Drops = 1200; // (of a lump)

	/** Lays every drop as it is at T, drawn out by the time a picture is open. */
	void Lay(Shot& S, const std::vector<Lump>& All, const Whirls& Air, float T)
	{
		std::fill(S.Box.begin(), S.Box.end(), 0.0f);
		constexpr float Open = 0.022f;
		const float Each = 0.85f / (S.Cell * S.Cell) / static_cast<float>(Drops); // (what one drop hides of a cell)
		#pragma omp parallel for schedule(dynamic, 32)
		for (size_t N = 0; N < All.size(); ++N)
		{
			const Lump& L = All[N];
			const float Flown = T - L.Leaves;
			if (Flown <= 0.0f)
			{
				continue;
			}
			const float Ends = static_cast<float>(L.Way.size() - 1) * Step;
			const auto At = [&](float When) -> V3
			{
				const float I = std::clamp(When, 0.0f, Ends) / Step;
				const size_t K = std::min(static_cast<size_t>(I), L.Way.size() - 2);
				return L.Way[K] + (L.Way[K + 1] - L.Way[K]) * (I - static_cast<float>(K));
			};
			Dice D(L.Own);
			for (int I = 0; I < Drops; ++I)
			{
				// (every drop throws the same dice whatever becomes of it, so it is the same drop in every picture)
				const float Gx = D.N(), Gy = D.N(), Gz = D.N(), Mist = D.U(), Torn = L.Breaks * (0.35f + 1.3f * D.U()), Late = 0.075f * D.N(), Sinks = D.U(1.2f, 5.0f), Shut = D.U(), Lives = D.U(2.2f, 6.5f);
				const V3 G{ Gx, Gy, Gz };
				const float Now = Flown - Open * Shut + Late;
				V3 P;
				float Hides = L.Water;
				if (Mist < L.Misty && Now > Torn)
				{
					// (spray: the air stops it within a second, then it whirls, spreads and settles)
					if (Torn > Ends)
					{
						continue;
					}
					const float Gone = Now - Torn;
					const V3 From = At(Torn), Was = (At(Torn + Step) - At(Torn - Step)) * (0.5f / Step);
					const float Runs = 0.42f * (1.0f - std::exp(-Gone / 0.42f));
					P = From + Was * Runs + G * (0.7f * L.Wide + 0.6f * L.Spreads * Torn + 0.72f * std::pow(Gone, 0.75f));
					P.Z -= Sinks * std::max(0.0f, Gone - 0.35f);
					P = P + Air(P + V3{ 0.0f, 0.0f, 1.3f * T }, 15.0f) * (0.85f * std::pow(Gone, 0.9f)) + Air(P * 1.7f, 9.0f) * (0.55f * std::min(Gone, 2.5f));
					Hides *= 1.25f * std::exp(-std::pow(Gone / Lives, 1.6f));
				}
				else
				{
					// (heavy water: it flies as it was thrown, its lump drawn out and opening as it goes)
					if (Now <= 0.0f || Now >= Ends)
					{
						continue;
					}
					P = At(Now) + G * (L.Wide * (0.35f + 0.35f * std::min(1.0f, 2.0f * Now)) + 0.30f * L.Spreads * Now);
					P = P + Air(P * 1.3f, 7.0f) * (0.20f * std::min(Now, 3.0f));
					Hides *= Now > Torn ? 0.8f : 1.0f;
				}
				const int X = static_cast<int>((P.X + 0.5f * Broad) / S.Cell), Z = static_cast<int>((P.Z + UnderSea) / S.Cell), Y = static_cast<int>((P.Y + 0.5f * Broad) / S.Deep);
				if (P.X < -0.5f * Broad || X >= S.Nx || P.Z < -UnderSea || Z >= S.Nz || Hides < 0.01f)
				{
					continue;
				}
				float& Spot = S.Box[(static_cast<size_t>(std::clamp(Y, 0, S.Ny - 1)) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx) + static_cast<size_t>(X)];
				#pragma omp atomic
				Spot += Each * Hides;
			}
		}
	}

	/** The picture of the box, seen from the slices' front (Y falling), into Out: Width by twice that, four floats a point. */
	void Take(const Shot& S, int Width, std::vector<float>& Out)
	{
		// (the light goes by coarse cells, as deep as a slice is: finer it would only follow single drops)
		const int Q = std::max(1, static_cast<int>(std::lround(S.Deep / S.Cell)));
		const int Lx = (S.Nx + Q - 1) / Q, Lz = (S.Nz + Q - 1) / Q, Ly = S.Ny;
		const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * static_cast<size_t>(Lz) + static_cast<size_t>(Z)) * static_cast<size_t>(Lx) + static_cast<size_t>(X); };
		std::vector<float> Thick(static_cast<size_t>(Lx) * static_cast<size_t>(Ly) * static_cast<size_t>(Lz));
		#pragma omp parallel for
		for (int Y = 0; Y < Ly; ++Y)
		{
			for (int Z = 0; Z < S.Nz; ++Z)
			{
				const float* Row = &S.Box[(static_cast<size_t>(Y) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx)];
				for (int X = 0; X < S.Nx; ++X)
				{
					Thick[Of(X / Q, Y, Z / Q)] += Row[X];
				}
			}
		}
		for (float& One : Thick)
		{
			One /= static_cast<float>(Q * Q); // (a slice's water from front to back; the same across, its cells being as wide as deep)
		}
		// (the light from one side, a little from the front and from above: each cell's own goes on what the last ones let by)
		const auto Lit = [&](float Dx, float Dy, float Dz)
		{
			std::vector<float> L(Thick.size());
			#pragma omp parallel for
			for (int Y = 0; Y < Ly; ++Y)
			{
				for (int Z = 0; Z < Lz; ++Z)
				{
					for (int X = 0; X < Lx; ++X)
					{
						float Sum = 0.35f * Thick[Of(X, Y, Z)], Px = static_cast<float>(X), Py = static_cast<float>(Y), Pz = static_cast<float>(Z);
						for (int K = 0; K < 48; ++K)
						{
							Px += Dx;
							Py += Dy;
							Pz += Dz;
							const int Ix = static_cast<int>(std::lround(Px)), Iy = static_cast<int>(std::lround(Py)), Iz = static_cast<int>(std::lround(Pz));
							if (Ix < 0 || Iy < 0 || Iz < 0 || Ix >= Lx || Iy >= Ly || Iz >= Lz)
							{
								break;
							}
							Sum += Thick[Of(Ix, Iy, Iz)];
						}
						L[Of(X, Y, Z)] = Through(0.55f * Sum);
					}
				}
			}
			return L;
		};
		const std::vector<float> Right = Lit(0.80f, 0.45f, 0.40f), Left = Lit(-0.80f, 0.45f, 0.40f), Above = Lit(0.0f, 0.25f, 0.97f);
		Out.assign(static_cast<size_t>(Width) * static_cast<size_t>(2 * Width) * 4u, 0.0f);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int Row = 0; Row < 2 * Width; ++Row)
		{
			for (int Col = 0; Col < Width; ++Col)
			{
				float* To = &Out[(static_cast<size_t>(Row) * static_cast<size_t>(Width) + static_cast<size_t>(Col)) * 4u];
				for (int Sub = 0; Sub < 4; ++Sub)
				{
					const int X = 2 * Col + (Sub & 1), Z = S.Nz - 1 - (2 * Row + (Sub >> 1));
					const float Hx = std::clamp((static_cast<float>(X) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lx - 1)), Hz = std::clamp((static_cast<float>(Z) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lz - 1));
					const int X0 = static_cast<int>(Hx), Z0 = static_cast<int>(Hz), X1 = std::min(X0 + 1, Lx - 1), Z1 = std::min(Z0 + 1, Lz - 1);
					const float Fx = Hx - static_cast<float>(X0), Fz = Hz - static_cast<float>(Z0);
					float Clear = 1.0f, Sum[3] = {};
					for (int Y = Ly - 1; Y >= 0 && Clear > 0.002f; --Y)
					{
						const float Water = S.Box[(static_cast<size_t>(Y) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx) + static_cast<size_t>(X)];
						if (Water <= 0.0f)
						{
							continue;
						}
						const float Stops = 1.0f - std::exp(-Water);
						const auto Here = [&](const std::vector<float>& L)
						{
							return (L[Of(X0, Y, Z0)] * (1 - Fx) + L[Of(X1, Y, Z0)] * Fx) * (1 - Fz) + (L[Of(X0, Y, Z1)] * (1 - Fx) + L[Of(X1, Y, Z1)] * Fx) * Fz;
						};
						Sum[0] += Clear * Stops * Here(Right);
						Sum[1] += Clear * Stops * Here(Above);
						Sum[2] += Clear * Stops * Here(Left);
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

int main(int Count, char** Said)
{
	if (Count < 5)
	{
		std::fprintf(stderr, "splash <out file> <a picture's width> <pictures> <seed> [only this picture]\n");
		return 2;
	}
	const int Width = std::atoi(Said[2]), Pictures = std::atoi(Said[3]), Only = Count > 5 ? std::atoi(Said[5]) : -1;
	const uint32_t Seed = static_cast<uint32_t>(std::atoi(Said[4]));
	const std::vector<Lump> All = Throw(Seed);
	const Whirls Air(Seed);
	std::FILE* File = std::fopen(Said[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "%s cannot be written\n", Said[1]);
		return 1;
	}
	Shot S(Width);
	std::vector<float> Picture;
	for (int I = 0; I < Pictures; ++I)
	{
		if (Only >= 0 && I != Only)
		{
			continue;
		}
		// (closer together while it goes up, further apart as it hangs and falls: TheaterFxCore's SplashPicture has the same)
		const float At = static_cast<float>(I) / static_cast<float>(Pictures - 1);
		const float T = Lasts * (0.5f * At + 0.5f * At * At) + 0.06f;
		Lay(S, All, Air, T);
		Take(S, Width, Picture);
		std::fwrite(Picture.data(), sizeof(float), Picture.size(), File);
	}
	std::fclose(File);
	return 0;
}
