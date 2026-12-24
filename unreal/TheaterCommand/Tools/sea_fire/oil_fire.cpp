// A pool of oil burning on the water, simulated: air, heat, oil vapour and soot on a grid, for the flames of the sea
// battle's fires (sheet.py takes their pictures; make_sheet.sh runs both). Not part of the game: it makes T_SeaFire.png once.
//
//     oil_fire <out folder> <cells across> <deep> <high> <frames to warm up> <frames to keep> <seed> [metres across] [whirl] [smoothing] [lift] [burns] [cools] [soots]
//
// Lift: how hard heat rises. Burns, cools and soots: how fast the vapour burns, how fast its heat shines away and how much
// soot it leaves; much soot from vapour that burns slowly is burning oil, black smoke with the flames bursting through it.
//
// One file a frame, g000.bin on (30 a second): three int32, the grid's size, then a byte a cell for heat, for soot and for
// vapour. How it works, one step at a time: vapour comes off the burning patches; where it meets heat it burns to more
// heat and to soot, and the gas swells; heat shines away and lifts the gas; the small whirls a coarse grid loses are put
// back; the air is made to flow round itself (project); and everything is carried along with it (Carry).
#include "air.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using SeaAir::Field;

	unsigned Seed = 1;
	float Chance()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(Seed >> 8) / 16777216.0f;
	}

	/** One burning patch of the oil: where, how wide, and how it breathes. */
	struct Patch
	{
		float X, Y, Wide, Phase, Beat;
	};

	/** How the fire burns: the program's own words. */
	struct Ways
	{
		float Whirl, Smooth, Lift, Burns, Cools, Soots;
	};

	/** The fire: its air, and what floats in it. */
	struct Fire
	{
		SeaAir::Air A;
		Field Heat, Soot, Vapour;

		void Begin(int Nx, int Ny, int Nz, float Cell)
		{
			A.Begin(Nx, Ny, Nz, Cell, false);
			for (Field* F : { &Heat, &Soot, &Vapour })
			{
				F->assign(A.Cells, 0.0f);
			}
		}

		/** As another stands, burning in a coarser box of the same size. */
		void Take(const Fire& From)
		{
			const float X = static_cast<float>(From.A.Nx) / static_cast<float>(A.Nx), Y = static_cast<float>(From.A.Ny) / static_cast<float>(A.Ny), Z = static_cast<float>(From.A.Nz) / static_cast<float>(A.Nz);
			const std::pair<Field*, const Field*> All[6] = { { &A.U, &From.A.U }, { &A.V, &From.A.V }, { &A.W, &From.A.W }, { &Heat, &From.Heat }, { &Soot, &From.Soot }, { &Vapour, &From.Vapour } };
			for (const auto& [To, Of] : All)
			{
				Field& Into = *To;
				const Field& Out = *Of;
				A.EachCell([&](int I, int J, int K, size_t N) { Into[N] = From.A.Between(Out, (static_cast<float>(I) + 0.5f) * X - 0.5f, (static_cast<float>(J) + 0.5f) * Y - 0.5f, (static_cast<float>(K) + 0.5f) * Z - 0.5f); });
			}
		}

		void Step(const std::vector<Patch>& Patches, const Ways& By, float Now, float Dt)
		{
			// the oil's vapour, let in over each patch's lowest cells, breathing, and pushed about so that no tongue stands still
			const int Foot = std::clamp(static_cast<int>(std::lround(0.4f / A.Cell)), 1, A.Nz);
#pragma omp parallel for schedule(static)
			for (int J = 0; J < A.Ny; ++J)
			{
				for (int I = 0; I < A.Nx; ++I)
				{
					const float X = (static_cast<float>(I) + 0.5f) * A.Cell, Y = (static_cast<float>(J) + 0.5f) * A.Cell;
					float Much = 0.0f;
					for (const Patch& P : Patches)
					{
						const float Breath = 0.65f + 0.35f * std::sin(P.Phase + Now * P.Beat) + 0.25f * std::sin(2.3f * P.Phase + Now * P.Beat * 2.7f);
						const float Dx = X - P.X - 0.6f * std::sin(Now * 0.7f + P.Phase), Dy = Y - P.Y, R = P.Wide * (0.6f + 0.5f * Breath);
						const float In = 1 - (Dx * Dx + 1.4f * Dy * Dy) / (R * R);
						Much = In > 0 ? std::max(Much, std::min(1.0f, In * 2.5f) * Breath) : Much;
					}
					if (Much <= 0)
					{
						continue;
					}
					const float Coarse = std::sin(X * 2.3f + Now * 2.6f + Patches[0].Phase) * std::sin(Y * 2.9f - Now * 1.9f + Patches[1].Phase);
					const float Fine = std::sin(X * 5.9f - Now * 4.1f + Patches[2].Phase) * std::sin(Y * 6.7f + Now * 3.6f + Patches[3].Phase);
					for (int K = 0; K < Foot; ++K)
					{
						const size_t N = A.At(I, J, K);
						A.U[N] += Dt * 14.0f * std::cos(Y * 2.9f + Now * 3.1f + Patches[4].Phase) * Much;
						A.V[N] += Dt * 14.0f * std::cos(X * 2.6f - Now * 2.7f + Patches[5].Phase) * Much;
						A.W[N] = std::max(A.W[N], Much);
						Vapour[N] = std::max(Vapour[N], Much * std::max(0.0f, 0.85f + 0.35f * Coarse + 0.30f * Fine));
						Heat[N] = std::max(Heat[N], 0.45f * Much);
					}
				}
			}
			// burning: vapour to heat and soot, the hot gas swelling; and heat shining away, the hotter the faster
			A.EachCell([&](int, int, int, size_t N) {
				const float Burnt = Vapour[N] * (1 - std::exp(-By.Burns * Dt * (0.35f + Heat[N])));
				Vapour[N] -= Burnt;
				Soot[N] += By.Soots * Burnt;
				const float Hot = Heat[N] + 2.1f * Burnt;
				Heat[N] = std::max(0.0f, Hot - Dt * By.Cools * (0.95f * Hot * Hot * Hot + 0.35f * Hot));
				A.Swell[N] = 1.5f * Burnt / Dt * 0.55f;
			});
			A.Whirls(Dt, By.Whirl, [&](size_t N) { return 0.25f + std::min(1.0f, Heat[N] * 1.2f + Soot[N] * 0.5f); });
			// hot gas rises; and the smoke, long after it has stopped glowing, is still far warmer than the air
			A.EachCell([&](int, int, int, size_t N) { A.W[N] += Dt * (By.Lift * Heat[N] + 3.0f * std::min(Soot[N], 1.0f)); });
			A.Smooth(By.Smooth);
			A.Project(Dt, 28);
			A.Carry({ &Heat, &Vapour, &Soot }, { 1.0f, 1.0f, 0.9985f }, Dt);
		}
	};

	void Save(const std::string& Path, const SeaAir::Box& In, const Field& Heat, const Field& Soot, const Field& Vapour)
	{
		std::FILE* File = std::fopen(Path.c_str(), "wb");
		if (!File)
		{
			std::fprintf(stderr, "cannot write %s\n", Path.c_str());
			std::exit(1);
		}
		const int Size[3] = { In.Nx, In.Ny, In.Nz };
		std::fwrite(Size, sizeof(int), 3, File);
		std::vector<unsigned char> Bytes(In.Cells);
		const std::pair<const Field*, float> Three[3] = { { &Heat, 170.0f }, { &Soot, 170.0f }, { &Vapour, 200.0f } };
		for (const auto& [Of, Scale] : Three)
		{
			In.EachCell([&](int, int, int, size_t N) { Bytes[N] = static_cast<unsigned char>(std::clamp((*Of)[N] * Scale, 0.0f, 255.0f)); });
			std::fwrite(Bytes.data(), 1, Bytes.size(), File);
		}
		std::fclose(File);
	}
}

int main(int Count, char** Words)
{
	if (Count < 8)
	{
		std::fprintf(stderr, "usage: oil_fire <out folder> <across> <deep> <high> <warm-up frames> <frames> <seed> [metres] [whirl] [smoothing] [lift] [burns] [cools] [soots]\n");
		return 2;
	}
	const std::string Out = Words[1];
	const int Nx = std::atoi(Words[2]), Ny = std::atoi(Words[3]), Nz = std::atoi(Words[4]);
	const int WarmUp = std::atoi(Words[5]), Frames = std::atoi(Words[6]);
	Seed = static_cast<unsigned>(std::atoi(Words[7])) * 7919u + 1u;
	auto Given = [&](int Index, double Plain) { return static_cast<float>(Count > Index ? std::atof(Words[Index]) : Plain); };
	const float Across = Given(8, 34.0), Whirl = Given(9, 0.0), Smooth = Given(10, 0.02), Lift = Given(11, 20.0);
	const float Burns = Given(12, 1.45), Cools = Given(13, 1.1), Soots = Given(14, 1.8);
	const float Cell = Across / static_cast<float>(Nx);

	// (a stretch of a burning slick: patches of every size side by side and behind one another, close enough that their
	// flames lean on each other, thinning out toward both ends)
	const float Slick = std::max(0.6f * Across, Across - 6.0f); // (its smoke rolls out wider than the flames stand)
	std::vector<Patch> Patches(static_cast<size_t>(std::max(6, static_cast<int>(Slick * 0.85f))));
	for (size_t B = 0; B < Patches.size(); ++B)
	{
		const float Along = (static_cast<float>(B) + 0.5f) / static_cast<float>(Patches.size()) * 2 - 1;
		Patch& P = Patches[B];
		P.X = 0.5f * Across + Slick * (0.39f * Along + 0.05f * (Chance() - 0.5f));
		P.Y = static_cast<float>(Ny) * Cell * (0.5f + 0.56f * (Chance() - 0.5f));
		P.Wide = (0.55f + 2.1f * Chance() * Chance()) * (1.15f - 0.5f * Along * Along);
		P.Phase = 6.28f * Chance();
		P.Beat = 1.1f + 1.7f * Chance();
	}

	// (it catches and sends up its smoke in cells twice as wide, which is quick, and goes on in the fine ones, which have
	// their own small whirls long before a picture is kept)
	constexpr int StepsAFrame = 2, Settles = 45;
	constexpr float Dt = 1.0f / 60.0f;
	const Ways By = { Whirl, Smooth, Lift, Burns, Cools, Soots };
	auto Rough = std::make_unique<Fire>();
	Rough->Begin(Nx / 2, Ny / 2, Nz / 2, 2 * Cell);
	float Now = 0.0f;
	for (int Step = 0; Step < WarmUp * StepsAFrame; ++Step, Now += Dt)
	{
		Rough->Step(Patches, By, Now, Dt);
	}
	Fire Burning;
	Burning.Begin(Nx, Ny, Nz, Cell);
	Burning.Take(*Rough);
	Rough.reset();
	for (int Step = 0; Step < (Settles + Frames) * StepsAFrame; ++Step, Now += Dt)
	{
		Burning.Step(Patches, By, Now, Dt);
		const int Frame = Step / StepsAFrame - Settles;
		if (Step % StepsAFrame == StepsAFrame - 1 && Frame >= 0)
		{
			char Name[32];
			std::snprintf(Name, sizeof(Name), "/g%03d.bin", Frame);
			Save(Out + Name, Burning.A, Burning.Heat, Burning.Soot, Burning.Vapour);
		}
	}
	return 0;
}
