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
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#ifndef BURST_CELLS
#define BURST_CELLS 128 // (fewer for a quick look)
#endif

namespace
{
	constexpr float Pi = 3.14159265f, Gravity = 9.81f;
	constexpr float Wide = 40.0f;                 // (what a picture shows, metres, both ways)
	constexpr float Under = 1.0f;                 // (and how much of that is under the ground)
	constexpr float Lasts = 14.0f;                // (seconds from the burst to the last picture)
	constexpr int N = BURST_CELLS;                      // (the air's cells each way)
	constexpr float H = Wide / static_cast<float>(N);
	constexpr float AirKg = 1.2f * H * H * H;     // (a cell's air)

	std::map<std::string, float> Said;
	float Num(const char* Name, float Usual)
	{
		const auto It = Said.find(Name);
		return It == Said.end() ? Usual : It->second;
	}

	struct V3
	{
		float X = 0, Y = 0, Z = 0;
		V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		V3 operator*(float K) const { return { X * K, Y * K, Z * K }; }
		float Long() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	};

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

	size_t At(int X, int Y, int Z) { return (static_cast<size_t>(Z) * N + static_cast<size_t>(Y)) * N + static_cast<size_t>(X); }
	using Field = std::vector<float>;

	/** The air: how fast it goes through each cell's three lower faces, and what keeps it whole. The ground is its floor; it
	 * is open elsewhere. (Its way kept at the cells' middles, dust in it gathered along the cells' own lines.) */
	struct Air
	{
		static constexpr size_t Dy = N, Dz = static_cast<size_t>(N) * N;
		Field Vx, Vy, Vz, Nx, Ny, Nz, Mx, My, Mz, Press, Gives, Push, PullX, PullY, PullZ, Heat, Load;
		Air()
		{
			for (Field* F : { &Vx, &Vy, &Vz, &Nx, &Ny, &Nz, &Mx, &My, &Mz, &Press, &Gives, &Push, &PullX, &PullY, &PullZ, &Heat, &Load })
			{
				F->assign(Dz * N, 0.0f);
			}
		}

		/** What a field has at a place between its points, counted in them. */
		static float Of(const Field& F, float X, float Y, float Z)
		{
			X = std::clamp(X, 0.0f, static_cast<float>(N) - 1.001f);
			Y = std::clamp(Y, 0.0f, static_cast<float>(N) - 1.001f);
			Z = std::clamp(Z, 0.0f, static_cast<float>(N) - 1.001f);
			const int Ix = static_cast<int>(X), Iy = static_cast<int>(Y), Iz = static_cast<int>(Z);
			const float Fx = X - static_cast<float>(Ix), Fy = Y - static_cast<float>(Iy), Fz = Z - static_cast<float>(Iz);
			const float* P = &F[At(Ix, Iy, Iz)];
			const float A = P[0] + (P[1] - P[0]) * Fx, B = P[Dy] + (P[Dy + 1] - P[Dy]) * Fx, C = P[Dz] + (P[Dz + 1] - P[Dz]) * Fx, D = P[Dz + Dy] + (P[Dz + Dy + 1] - P[Dz + Dy]) * Fx;
			const float Low = A + (B - A) * Fy, High = C + (D - C) * Fy;
			return Low + (High - Low) * Fz;
		}
		/** Its way at a place, counted in cells from the air's own corner. */
		V3 Way(float X, float Y, float Z) const { return { Of(Vx, X, Y - 0.5f, Z - 0.5f), Of(Vy, X - 0.5f, Y, Z - 0.5f), Of(Vz, X - 0.5f, Y - 0.5f, Z) }; }

		/** The air carried on by itself for so long, each face asking where its air came from; and twice, there and back, so that
		 * its small whirls are not smeared away. */
		void Carry(float Dt)
		{
			const float K = Dt / H;
			static Field There, Px, Py, Pz;
			for (Field* F : { &There, &Px, &Py, &Pz })
			{
				F->resize(Vx.size());
			}
			const Field* Is[3] = { &Vx, &Vy, &Vz };
			Field* Next[3] = { &Nx, &Ny, &Nz };
			for (int C = 0; C < 3; ++C)
			{
				const Field& Was = *Is[C];
				Field& To = *Next[C];
				const float Ox = C == 0 ? 0.0f : 0.5f, Oy = C == 1 ? 0.0f : 0.5f, Oz = C == 2 ? 0.0f : 0.5f; // (where in its cell the face's middle lies)
				#pragma omp parallel for schedule(static)
				for (int Z = 0; Z < N; ++Z)
				{
					for (int Y = 0; Y < N; ++Y)
					{
						for (int X = 0; X < N; ++X)
						{
							const size_t I = At(X, Y, Z);
							const float Gx = static_cast<float>(X), Gy = static_cast<float>(Y), Gz = static_cast<float>(Z);
							const V3 V = Way(Gx + Ox, Gy + Oy, Gz + Oz);
							Px[I] = K * V.X;
							Py[I] = K * V.Y;
							Pz[I] = K * V.Z;
							There[I] = Of(Was, Gx - Px[I], Gy - Py[I], Gz - Pz[I]);
						}
					}
				}
				#pragma omp parallel for schedule(static)
				for (int Z = 0; Z < N; ++Z)
				{
					for (int Y = 0; Y < N; ++Y)
					{
						for (int X = 0; X < N; ++X)
						{
							const size_t I = At(X, Y, Z);
							const float Gx = static_cast<float>(X), Gy = static_cast<float>(Y), Gz = static_cast<float>(Z);
							const float Back = Of(There, Gx + Px[I], Gy + Py[I], Gz + Pz[I]);
							const int Ix = static_cast<int>(std::clamp(Gx - Px[I], 0.0f, static_cast<float>(N) - 1.001f)), Iy = static_cast<int>(std::clamp(Gy - Py[I], 0.0f, static_cast<float>(N) - 1.001f)), Iz = static_cast<int>(std::clamp(Gz - Pz[I], 0.0f, static_cast<float>(N) - 1.001f));
							const float* P = &Was[At(Ix, Iy, Iz)];
							const float Eight[8] = { P[0], P[1], P[Dy], P[Dy + 1], P[Dz], P[Dz + 1], P[Dz + Dy], P[Dz + Dy + 1] };
							const auto [Least, Most] = std::minmax_element(Eight, Eight + 8);
							To[I] = std::clamp(There[I] + 0.5f * (Was[I] - Back), *Least, *Most);
						}
					}
				}
			}
			Vx.swap(Nx);
			Vy.swap(Ny);
			Vz.swap(Nz);
		}

		/** Its whirls kept up against the grid's own smearing. */
		void Whirl(float Much, float Dt)
		{
			static Field Size;
			Size.assign(Vx.size(), 0.0f);
			#pragma omp parallel for schedule(static)
			for (int Z = 0; Z < N - 1; ++Z)
			{
				for (int Y = 0; Y < N - 1; ++Y)
				{
					for (int X = 0; X < N - 1; ++X)
					{
						const size_t I = At(X, Y, Z);
						Mx[I] = 0.5f * (Vx[I] + Vx[I + 1]);
						My[I] = 0.5f * (Vy[I] + Vy[I + Dy]);
						Mz[I] = 0.5f * (Vz[I] + Vz[I + Dz]);
					}
				}
			}
			const float K = 0.5f / H;
			#pragma omp parallel for schedule(static)
			for (int Z = 1; Z < N - 2; ++Z)
			{
				for (int Y = 1; Y < N - 2; ++Y)
				{
					for (int X = 1; X < N - 2; ++X)
					{
						const size_t I = At(X, Y, Z);
						Nx[I] = K * (Mz[I + Dy] - Mz[I - Dy] - My[I + Dz] + My[I - Dz]);
						Ny[I] = K * (Mx[I + Dz] - Mx[I - Dz] - Mz[I + 1] + Mz[I - 1]);
						Nz[I] = K * (My[I + 1] - My[I - 1] - Mx[I + Dy] + Mx[I - Dy]);
						Size[I] = std::sqrt(Nx[I] * Nx[I] + Ny[I] * Ny[I] + Nz[I] * Nz[I]);
					}
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Z = 2; Z < N - 3; ++Z)
			{
				for (int Y = 2; Y < N - 3; ++Y)
				{
					for (int X = 2; X < N - 3; ++X)
					{
						const size_t I = At(X, Y, Z);
						V3 G{ Size[I + 1] - Size[I - 1], Size[I + Dy] - Size[I - Dy], Size[I + Dz] - Size[I - Dz] };
						const float Long = G.Long();
						G = Long < 1e-4f ? V3{} : G * (Much * H * Dt / Long);
						Mx[I] = G.Y * Nz[I] - G.Z * Ny[I];
						My[I] = G.Z * Nx[I] - G.X * Nz[I];
						Mz[I] = G.X * Ny[I] - G.Y * Nx[I];
					}
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Z = 3; Z < N - 3; ++Z)
			{
				for (int Y = 3; Y < N - 3; ++Y)
				{
					for (int X = 3; X < N - 3; ++X)
					{
						const size_t I = At(X, Y, Z);
						Vx[I] += 0.5f * (Mx[I] + Mx[I - 1]);
						Vy[I] += 0.5f * (My[I] + My[I - Dy]);
						Vz[I] += 0.5f * (Mz[I] + Mz[I - Dz]);
					}
				}
			}
		}

		/** The air at rest at the edges of what is reckoned, so that nothing comes back in from there. */
		void Calm(float Dt)
		{
			#pragma omp parallel for schedule(static)
			for (int Z = 0; Z < N; ++Z)
			{
				for (int Y = 0; Y < N; ++Y)
				{
					for (int X = 0; X < N; ++X)
					{
						const int In = std::min({ X, Y, N - 1 - X, N - 1 - Y, N - 1 - Z });
						if (In < 8)
						{
							const size_t I = At(X, Y, Z);
							const float K = 1.0f / (1.0f + Dt * 1.5f * static_cast<float>(8 - In));
							Vx[I] *= K;
							Vy[I] *= K;
							Vz[I] *= K;
						}
					}
				}
			}
		}

		/** Hot smoke tears itself apart in whirls too small for a blast's first smooth gusts to have in them: without a stir it
		 * rose in round knobs, as ink does in water. Pushes some cells wide, others every twenty-fifth of a second. */
		void Stir(float T, float Much, Dice& D)
		{
			constexpr int Wide_ = 5, M = N / Wide_ + 2;
			static std::vector<V3> Pushes;
			static int Last = -1;
			if (const int Beat = static_cast<int>(T * 25.0f); Beat != Last || Pushes.empty())
			{
				Last = Beat;
				Pushes.resize(static_cast<size_t>(M) * M * M);
				for (V3& One : Pushes)
				{
					One = { D.N(), D.N(), D.N() };
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Z = 1; Z < N - 1; ++Z)
			{
				for (int Y = 1; Y < N - 1; ++Y)
				{
					for (int X = 1; X < N - 1; ++X)
					{
						const size_t I = At(X, Y, Z);
						if (Heat[I] <= 0.0f)
						{
							continue;
						}
						const int Lx = X / Wide_, Ly = Y / Wide_, Lz = Z / Wide_;
						const float Fx = static_cast<float>(X % Wide_) / Wide_, Fy = static_cast<float>(Y % Wide_) / Wide_, Fz = static_cast<float>(Z % Wide_) / Wide_;
						V3 Sum;
						for (int K = 0; K < 8; ++K)
						{
							const float Share = (K & 1 ? Fx : 1 - Fx) * (K & 2 ? Fy : 1 - Fy) * (K & 4 ? Fz : 1 - Fz);
							Sum = Sum + Pushes[(static_cast<size_t>(Lz + (K >> 2)) * M + static_cast<size_t>(Ly + ((K >> 1) & 1))) * M + static_cast<size_t>(Lx + (K & 1))] * Share;
						}
						Vx[I] += Much * Sum.X;
						Vy[I] += Much * Sum.Y;
						Vz[I] += Much * Sum.Z;
					}
				}
			}
		}

		/** What flies in it and the heat (Pull, Load, Heat, by cells) laid on its faces. */
		void Drag(float Most)
		{
			#pragma omp parallel for schedule(static)
			for (int Z = 0; Z < N; ++Z)
			{
				for (int Y = 1; Y < N; ++Y)
				{
					for (int X = 1; X < N; ++X)
					{
						const size_t I = At(X, Y, Z);
						Vx[I] = (Vx[I] + 0.5f * (PullX[I] + PullX[I - 1])) / (1.0f + 0.5f * (Load[I] + Load[I - 1]));
						Vy[I] = (Vy[I] + 0.5f * (PullY[I] + PullY[I - Dy])) / (1.0f + 0.5f * (Load[I] + Load[I - Dy]));
						Vz[I] = Z == 0 ? 0.0f : (Vz[I] + 0.5f * (PullZ[I] + PullZ[I - Dz]) + std::min(0.5f * (Heat[I] + Heat[I - Dz]), Most)) / (1.0f + 0.5f * (Load[I] + Load[I - Dz]));
					}
				}
			}
		}

		/** The pressure that lets no air be made or lost but what Gives says (a share of a cell's own air a second). */
		void Hold(int Rounds)
		{
			#pragma omp parallel for schedule(static)
			for (int Z = 0; Z < N - 1; ++Z)
			{
				for (int Y = 1; Y < N - 1; ++Y)
				{
					for (int X = 1; X < N - 1; ++X)
					{
						const size_t I = At(X, Y, Z);
						Push[I] = H * (Vx[I + 1] - Vx[I] + Vy[I + Dy] - Vy[I] + Vz[I + Dz] - (Z > 0 ? Vz[I] : 0.0f)) - H * H * Gives[I];
					}
				}
			}
			constexpr float Over = 1.8f;
			for (int Round = 0; Round < Rounds; ++Round)
			{
				for (int Colour = 0; Colour < 2; ++Colour)
				{
					#pragma omp parallel for schedule(static)
					for (int Z = 0; Z < N - 1; ++Z)
					{
						for (int Y = 1; Y < N - 1; ++Y)
						{
							for (int X = 1 + ((Y + Z + Colour) & 1); X < N - 1; X += 2)
							{
								const size_t I = At(X, Y, Z);
								const float Down = Z > 0 ? Press[I - Dz] : Press[I];
								const float Is = (Press[I - 1] + Press[I + 1] + Press[I - Dy] + Press[I + Dy] + Down + Press[I + Dz] - Push[I]) / 6.0f;
								Press[I] += Over * (Is - Press[I]);
							}
						}
					}
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Z = 0; Z < N; ++Z)
			{
				for (int Y = 1; Y < N; ++Y)
				{
					for (int X = 1; X < N; ++X)
					{
						const size_t I = At(X, Y, Z);
						Vx[I] -= (Press[I] - Press[I - 1]) / H;
						Vy[I] -= (Press[I] - Press[I - Dy]) / H;
						Vz[I] = Z == 0 ? 0.0f : Vz[I] - (Press[I] - Press[I - Dz]) / H;
					}
				}
			}
		}
	};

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

	/** Light through smoke and dust: most of it goes straight or not at all, a little is turned about and comes through. */
	float Through(float Thick) { return 0.74f * std::exp(-Thick) + 0.20f * std::exp(-0.32f * Thick) + 0.06f * std::exp(-0.08f * Thick); }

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
	for (int I = 7; I < Count; ++I)
	{
		const std::string Word = Words[I];
		const size_t Is = Word.find('=');
		if (Is != std::string::npos)
		{
			Said[Word.substr(0, Is)] = static_cast<float>(std::atof(Word.c_str() + Is + 1));
		}
	}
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
