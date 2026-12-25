// The air that a simulated burst's or shot's smoke rolls in, for the tools that make the land battle's films of them
// (burst.cpp here, Tools/land_muzzle/shot.cpp): how fast it goes on a grid of upright boxes, what keeps it whole, and how
// light goes through smoke. Not part of the game. Who takes this in says the grid first:
//
//     #define SMOKE_CELLS_X, SMOKE_CELLS_Y, SMOKE_CELLS_Z   how many cells each way (Z is up; the ground is the floor)
//     #define SMOKE_CELL_M                                  how wide a cell is, metres
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace
{
	constexpr float Pi = 3.14159265f, Gravity = 9.81f;
	constexpr int CellsX = SMOKE_CELLS_X, CellsY = SMOKE_CELLS_Y, CellsZ = SMOKE_CELLS_Z;
	constexpr float H = SMOKE_CELL_M;
	constexpr float AirKg = 1.2f * H * H * H;     // (a cell's air)

	std::map<std::string, float> Said;
	float Num(const char* Name, float Usual)
	{
		const auto It = Said.find(Name);
		return It == Said.end() ? Usual : It->second;
	}

	/** The words of the command's end, name=value each, for Num. */
	void Hear(int Count, char** Words, int From)
	{
		for (int I = From; I < Count; ++I)
		{
			const std::string Word = Words[I];
			const size_t Is = Word.find('=');
			if (Is != std::string::npos)
			{
				Said[Word.substr(0, Is)] = static_cast<float>(std::atof(Word.c_str() + Is + 1));
			}
		}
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

	size_t At(int X, int Y, int Z) { return (static_cast<size_t>(Z) * CellsY + static_cast<size_t>(Y)) * CellsX + static_cast<size_t>(X); }
	using Field = std::vector<float>;

	/** The air: how fast it goes through each cell's three lower faces, and what keeps it whole. The ground is its floor; it
	 * is open elsewhere. (Its way kept at the cells' middles, dust in it gathered along the cells' own lines.) */
	struct Air
	{
		static constexpr size_t Dy = CellsX, Dz = static_cast<size_t>(CellsX) * CellsY;
		Field Vx, Vy, Vz, Nx, Ny, Nz, Mx, My, Mz, Press, Gives, Push, PullX, PullY, PullZ, Heat, Load;
		Air()
		{
			for (Field* F : { &Vx, &Vy, &Vz, &Nx, &Ny, &Nz, &Mx, &My, &Mz, &Press, &Gives, &Push, &PullX, &PullY, &PullZ, &Heat, &Load })
			{
				F->assign(Dz * CellsZ, 0.0f);
			}
		}

		/** What a field has at a place between its points, counted in them. */
		static float Of(const Field& F, float X, float Y, float Z)
		{
			X = std::clamp(X, 0.0f, static_cast<float>(CellsX) - 1.001f);
			Y = std::clamp(Y, 0.0f, static_cast<float>(CellsY) - 1.001f);
			Z = std::clamp(Z, 0.0f, static_cast<float>(CellsZ) - 1.001f);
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
				for (int Z = 0; Z < CellsZ; ++Z)
				{
					for (int Y = 0; Y < CellsY; ++Y)
					{
						for (int X = 0; X < CellsX; ++X)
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
				for (int Z = 0; Z < CellsZ; ++Z)
				{
					for (int Y = 0; Y < CellsY; ++Y)
					{
						for (int X = 0; X < CellsX; ++X)
						{
							const size_t I = At(X, Y, Z);
							const float Gx = static_cast<float>(X), Gy = static_cast<float>(Y), Gz = static_cast<float>(Z);
							const float Back = Of(There, Gx + Px[I], Gy + Py[I], Gz + Pz[I]);
							const int Ix = static_cast<int>(std::clamp(Gx - Px[I], 0.0f, static_cast<float>(CellsX) - 1.001f)), Iy = static_cast<int>(std::clamp(Gy - Py[I], 0.0f, static_cast<float>(CellsY) - 1.001f)), Iz = static_cast<int>(std::clamp(Gz - Pz[I], 0.0f, static_cast<float>(CellsZ) - 1.001f));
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
			for (int Z = 0; Z < CellsZ - 1; ++Z)
			{
				for (int Y = 0; Y < CellsY - 1; ++Y)
				{
					for (int X = 0; X < CellsX - 1; ++X)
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
			for (int Z = 1; Z < CellsZ - 2; ++Z)
			{
				for (int Y = 1; Y < CellsY - 2; ++Y)
				{
					for (int X = 1; X < CellsX - 2; ++X)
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
			for (int Z = 2; Z < CellsZ - 3; ++Z)
			{
				for (int Y = 2; Y < CellsY - 3; ++Y)
				{
					for (int X = 2; X < CellsX - 3; ++X)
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
			for (int Z = 3; Z < CellsZ - 3; ++Z)
			{
				for (int Y = 3; Y < CellsY - 3; ++Y)
				{
					for (int X = 3; X < CellsX - 3; ++X)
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
			for (int Z = 0; Z < CellsZ; ++Z)
			{
				for (int Y = 0; Y < CellsY; ++Y)
				{
					for (int X = 0; X < CellsX; ++X)
					{
						const int In = std::min({ X, Y, CellsX - 1 - X, CellsY - 1 - Y, CellsZ - 1 - Z });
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
			constexpr int Wide_ = 5, Mx_ = CellsX / Wide_ + 2, My_ = CellsY / Wide_ + 2, Mz_ = CellsZ / Wide_ + 2;
			static std::vector<V3> Pushes;
			static int Last = -1;
			if (const int Beat = static_cast<int>(T * 25.0f); Beat != Last || Pushes.empty())
			{
				Last = Beat;
				Pushes.resize(static_cast<size_t>(Mz_) * My_ * Mx_);
				for (V3& One : Pushes)
				{
					One = { D.N(), D.N(), D.N() };
				}
			}
			#pragma omp parallel for schedule(static)
			for (int Z = 1; Z < CellsZ - 1; ++Z)
			{
				for (int Y = 1; Y < CellsY - 1; ++Y)
				{
					for (int X = 1; X < CellsX - 1; ++X)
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
							Sum = Sum + Pushes[(static_cast<size_t>(Lz + (K >> 2)) * My_ + static_cast<size_t>(Ly + ((K >> 1) & 1))) * Mx_ + static_cast<size_t>(Lx + (K & 1))] * Share;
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
			for (int Z = 0; Z < CellsZ; ++Z)
			{
				for (int Y = 1; Y < CellsY; ++Y)
				{
					for (int X = 1; X < CellsX; ++X)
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
			for (int Z = 0; Z < CellsZ - 1; ++Z)
			{
				for (int Y = 1; Y < CellsY - 1; ++Y)
				{
					for (int X = 1; X < CellsX - 1; ++X)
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
					for (int Z = 0; Z < CellsZ - 1; ++Z)
					{
						for (int Y = 1; Y < CellsY - 1; ++Y)
						{
							for (int X = 1 + ((Y + Z + Colour) & 1); X < CellsX - 1; X += 2)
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
			for (int Z = 0; Z < CellsZ; ++Z)
			{
				for (int Y = 1; Y < CellsY; ++Y)
				{
					for (int X = 1; X < CellsX; ++X)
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

	/** Light through smoke and dust: most of it goes straight or not at all, a little is turned about and comes through. */
	float Through(float Thick) { return 0.74f * std::exp(-Thick) + 0.20f * std::exp(-0.32f * Thick) + 0.06f * std::exp(-0.08f * Thick); }
}
