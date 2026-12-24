// A piece of a burning oil slick's smoke, simulated as it climbs, for the smoke of the sea battle's fires (sheet.py makes
// the sheet of it; make_sheet.sh runs all). Not part of the game: it makes T_SeaFire.png once.
//
//     plume <out file> <cells across> <a picture's side> <pictures> <seconds from one to the next> <seed> [whirl] [lift] [soot]
//
// A stretch of a thick column of hot black smoke with no foot and no top (air.h, Endless): hot gas full of soot climbs
// through still air, which it drags along and mixes in, so its sides roll over and tear, it widens, cools and thins. The
// pictures go up with it and widen with it, so the smoke fills them alike from the first to the last: how it climbs and
// grows is the game's own affair (TheaterFxCore, OilColumn). Two sets of pictures, the one stretch seen from two sides.
//
// Each picture is <side> by <side> times four floats: how much light gets to the smoke seen there from the right, from
// above and from below, and how much it hides. Toward the picture's top and foot the smoke thins to nothing: many of them,
// one over the other, make the column.
#include "air.h"

#include <cstdio>
#include <cstdlib>

namespace
{
	using SeaAir::Field;

	unsigned Seed = 1;
	float Chance()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(Seed >> 8) / 16777216.0f;
	}

	/** Uneven at every size from a third of the box down to a few cells: about -1 to 1, the same at the box's top and foot. */
	struct Uneven
	{
		struct Wave
		{
			float X, Y, Z, Phase, Much;
		};
		std::vector<Wave> Waves;
		void Deal(int Count, float Least, float Most)
		{
			float All = 0.0f;
			for (int I = 0; I < Count; ++I)
			{
				const float Turns = Least * std::pow(Most / Least, (static_cast<float>(I) + Chance()) / static_cast<float>(Count));
				const float Up = 2 * Chance() - 1, Round = 6.2832f * Chance(), Flat = std::sqrt(1 - Up * Up);
				Waves.push_back({ 6.2832f * Turns * Flat * std::cos(Round), 6.2832f * Turns * Flat * std::sin(Round), 6.2832f * std::round(Turns * Up), 6.2832f * Chance(), std::pow(Turns, -0.75f) });
				All += Waves.back().Much * Waves.back().Much;
			}
			for (Wave& W : Waves)
			{
				W.Much *= 1.2f / std::sqrt(All);
			}
		}
		float At(float X, float Y, float Z) const
		{
			float Sum = 0.0f;
			for (const Wave& W : Waves)
			{
				Sum += W.Much * std::sin(X * W.X + Y * W.Y + Z * W.Z + W.Phase);
			}
			return Sum;
		}
	};

	/** Light through smoke: most is lost soon, some scatters on a long way. */
	float Through(float Smoke)
	{
		return 0.72f * std::exp(-1.5f * Smoke) + 0.28f * std::exp(-0.28f * Smoke);
	}

	float Eased(float K)
	{
		K = std::clamp(K, 0.0f, 1.0f);
		return K * K * (3 - 2 * K);
	}

	/** One picture of the stretch of smoke in a box: Wide of the box's cells across, about its axis, its middle at the
	 * height Middle; from the front (Side 0) or from the box's right (1). */
	void Paint(const SeaAir::Box& In, const Field& Soot, float Wide, float Middle, int View, int Side, const Uneven& Rag, std::vector<float>& Out)
	{
		const size_t Row = static_cast<size_t>(Side), Slab = Row * Row; // (x along a row, y away from the eye, z up)
		const float Step = Wide / static_cast<float>(Side), Long = Step * In.Cell;
		static Field Smoke, Light[3], Held[2];
		for (Field* F : { &Smoke, &Light[0], &Light[1], &Light[2] })
		{
			F->resize(Slab * Row);
		}
		auto At = [&](int I, int J, int K) { return static_cast<size_t>(K) * Slab + static_cast<size_t>(J) * Row + static_cast<size_t>(I); };
#pragma omp parallel for schedule(static)
		for (int K = 0; K < Side; ++K)
		{
			const float Up = (static_cast<float>(K) + 0.5f) / static_cast<float>(Side);
			const float High = 2 * Up - 1;
			for (int J = 0; J < Side; ++J)
			{
				for (int I = 0; I < Side; ++I)
				{
					const float X = (static_cast<float>(I) + 0.5f - 0.5f * static_cast<float>(Side)) * Step, Y = (static_cast<float>(J) + 0.5f - 0.5f * static_cast<float>(Side)) * Step;
					const float A = 0.5f * static_cast<float>(In.Nx) - 0.5f + (View ? -Y : X), B = 0.5f * static_cast<float>(In.Ny) - 0.5f + (View ? X : Y);
					const bool bIn = A >= 0 && B >= 0 && A <= static_cast<float>(In.Nx - 1) && B <= static_cast<float>(In.Ny - 1);
					// (cut off above and below along lumps of its own size, never along a line)
					const float U = 2 * X / Wide, V = 2 * Y / Wide, Far = std::pow(std::fabs(High * High * High) + 0.9f * std::fabs(U * U * U), 0.3333f);
					const float Whole = bIn && Far < 1.0f ? Eased((0.80f + 0.16f * Rag.At(0.5f * U, 0.5f * V, 0.5f * High) - Far) / 0.22f) * Eased((1 - Far) / 0.12f) : 0.0f;
					Smoke[At(I, J, K)] = Whole > 0 ? Whole * Whole * In.Between(Soot, A, B, Middle + (Up - 0.5f) * Wide) : 0.0f;
				}
			}
		}
		// (the light from three sides, each half straight and half slantwise from the eye's side, as from a wide sky: how
		// much smoke it has come through to each place, slice after slice away from where it comes)
		for (int Way = 0; Way < 3; ++Way)
		{
			Light[Way].assign(Slab * Row, 0.0f);
			auto Cell = [&](int Deep, int J, int Across) { return Way == 0 ? At(Side - 1 - Deep, J, Across) : Way == 1 ? At(Across, J, Side - 1 - Deep) : At(Across, J, Deep); };
#pragma omp parallel for schedule(static)
			for (int Across = 0; Across < Side; ++Across)
			{
				std::vector<float> Straight(Row, 0.0f), Slant(Row, 0.0f), Was(Row, 0.0f);
				for (int Deep = 0; Deep < Side; ++Deep)
				{
					std::swap(Was, Slant);
					for (int J = 0; J < Side; ++J)
					{
						const float Own = 0.5f * Long * Smoke[Cell(Deep, J, Across)];
						const float Aslant = (J ? Was[static_cast<size_t>(J - 1)] : 0.0f) + 1.414f * Own;
						Straight[static_cast<size_t>(J)] += Own;
						Light[Way][Cell(Deep, J, Across)] = 0.4f * Through(Straight[static_cast<size_t>(J)]) + 0.6f * Through(Aslant);
						Straight[static_cast<size_t>(J)] += Own;
						Slant[static_cast<size_t>(J)] = Aslant + 1.414f * Own;
					}
				}
			}
		}
		Out.assign(Slab * 4, 0.0f);
#pragma omp parallel for schedule(static)
		for (int K = 0; K < Side; ++K)
		{
			for (int I = 0; I < Side; ++I)
			{
				float Clear = 1.0f, Shares[3] = { 0.0f, 0.0f, 0.0f };
				for (int J = 0; J < Side && Clear > 0.002f; ++J)
				{
					const size_t N = At(I, J, K);
					const float Stops = 1 - std::exp(-2.2f * Smoke[N] * Long);
					for (int Way = 0; Way < 3; ++Way)
					{
						Shares[Way] += Clear * Stops * Light[Way][N];
					}
					Clear *= 1 - Stops;
				}
				float* P = &Out[4 * (static_cast<size_t>(Side - 1 - K) * Row + static_cast<size_t>(I))];
				for (int Way = 0; Way < 3; ++Way)
				{
					P[Way] = Shares[Way] / std::max(1 - Clear, 1e-3f);
				}
				P[3] = 1 - Clear;
			}
		}
	}
}

int main(int Count, char** Words)
{
	if (Count < 7)
	{
		std::fprintf(stderr, "usage: plume <out file> <cells across> <picture's side> <pictures> <seconds between> <seed> [whirl] [lift] [soot]\n");
		return 2;
	}
	const int Across = std::atoi(Words[2]), Side = std::atoi(Words[3]), Pictures = std::atoi(Words[4]);
	const float Between = static_cast<float>(std::atof(Words[5]));
	Seed = static_cast<unsigned>(std::atoi(Words[6])) * 7919u + 1u;
	auto Given = [&](int Index, double Plain) { return static_cast<float>(Count > Index ? std::atof(Words[Index]) : Plain); };
	const float Whirl = Given(7, 0.28), Lift = Given(8, 20.0), Thick = Given(9, 0.6);
	std::FILE* Out = std::fopen(Words[1], "wb");
	if (!Out || Across < 32 || Side < 32)
	{
		std::fprintf(stderr, "cannot write %s, or too few cells\n", Words[1]);
		return 1;
	}
	constexpr float Metres = 30.0f; // (the box, every way)
	SeaAir::Air A;
	A.Begin(Across, Across, Across, Metres / static_cast<float>(Across), true);
	Field Heat(A.Cells, 0.0f), Soot(A.Cells, 0.0f);

	// (as it leaves the flames: a ragged column eight metres thick, uneven in its heat and its soot, its middle already
	// climbing faster than its skin, and the air in it in all sorts of whirls)
	Uneven Edge, Warm, Thin, Stir[3], Rag;
	Edge.Deal(60, 2.0f, 28.0f);
	Warm.Deal(50, 2.5f, 20.0f);
	Thin.Deal(50, 4.0f, 32.0f);
	Rag.Deal(24, 1.5f, 9.0f);
	for (Uneven& Way : Stir)
	{
		Way.Deal(40, 2.5f, 18.0f);
	}
	A.EachCell([&](int I, int J, int K, size_t N) {
		const float X = (static_cast<float>(I) + 0.5f) / static_cast<float>(Across) - 0.5f, Y = (static_cast<float>(J) + 0.5f) / static_cast<float>(Across) - 0.5f, Z = (static_cast<float>(K) + 0.5f) / static_cast<float>(Across);
		const float Sway = 0.05f * std::sin(6.2832f * Z), Swing = 0.05f * std::cos(6.2832f * Z);
		const float R = std::hypot(X - Sway, Y - Swing), Skin = 0.14f + 0.045f * Edge.At(X, Y, Z);
		const float In = Eased((Skin - R) / 0.05f), Lumpy = Thin.At(X, Y, Z);
		// (and about it a thin torn haze of what it has shed already: drawn out, that is its wisps)
		const float Haze = Eased((Skin + 0.10f - R) / 0.12f) * std::max(0.0f, 0.10f + 0.22f * Lumpy);
		Soot[N] = Thick * (In * std::max(0.25f, 1 + 0.45f * Lumpy) + (1 - In) * Haze);
		Heat[N] = In * std::max(0.1f, 0.6f + 0.35f * Warm.At(X, Y, Z));
		const float Near = Eased((Skin + 0.06f - R) / 0.12f);
		A.U[N] = 1.6f * Near * Stir[0].At(X, Y, Z);
		A.V[N] = 1.6f * Near * Stir[1].At(X, Y, Z);
		A.W[N] = Near * (4.0f + 1.6f * Stir[2].At(X, Y, Z));
	});

	const float Dt = 1.0f / 40.0f;
	const int StepsEach = std::max(1, static_cast<int>(std::lround(Between / Dt))), First = 24;
	struct Kept
	{
		std::vector<unsigned char> Soot;
		float Wide = 0.0f, Middle = 0.0f;
	};
	std::vector<Kept> All;
	float Climbed = 0.5f * static_cast<float>(Across);
	for (int Step = 0; static_cast<int>(All.size()) < Pictures; ++Step)
	{
		// (warm gas climbs; it cools as it mixes, and shines a little of its heat away)
		A.EachCell([&](int, int, int, size_t N) {
			A.W[N] += Dt * Lift * Heat[N];
			Heat[N] *= 1 - 0.35f * Dt;
		});
		A.Whirls(Dt, Whirl, [&](size_t N) { return std::min(1.0f, 2.0f * Soot[N]); });
		A.Smooth(0.01f);
		A.Project(Dt, 24);
		A.Carry({ &Heat, &Soot }, { 1.0f, 1.0f }, Dt);
		double Much = 0.0, Up = 0.0, Spread = 0.0;
#pragma omp parallel for schedule(static) reduction(+ : Much, Up, Spread)
		for (int K = 0; K < A.Nz; ++K)
		{
			for (int J = 0; J < A.Ny; ++J)
			{
				for (int I = 0; I < A.Nx; ++I)
				{
					const size_t N = A.At(I, J, K);
					const double X = I + 0.5 - 0.5 * A.Nx, Y = J + 0.5 - 0.5 * A.Ny, S = std::min(Soot[N], 0.35f);
					Much += S;
					Up += static_cast<double>(S) * static_cast<double>(A.W[N]);
					Spread += S * (X * X + Y * Y);
				}
			}
		}
		// (the pictures follow the skin, which climbs slower than the middle)
		Climbed += 0.8f * static_cast<float>(Up / std::max(Much, 1e-9)) * Dt / A.Cell;
		if (Step >= First && (Step - First) % StepsEach == 0)
		{
			Kept One;
			One.Wide = static_cast<float>(std::sqrt(Spread / std::max(Much, 1e-9)));
			One.Middle = Climbed;
			One.Soot.resize(A.Cells);
			A.EachCell([&](int, int, int, size_t N) { One.Soot[N] = static_cast<unsigned char>(std::clamp(Soot[N] * 90.0f, 0.0f, 255.0f)); });
			All.push_back(std::move(One));
		}
	}
	// (how wide the smoke is, evened out over the whole of it: a straight line through all the pictures' widths)
	double Sx = 0, Sy = 0, Sxx = 0, Sxy = 0;
	for (size_t I = 0; I < All.size(); ++I)
	{
		const double X = static_cast<double>(I), Y = All[I].Wide;
		Sx += X;
		Sy += Y;
		Sxx += X * X;
		Sxy += X * Y;
	}
	const double Own = static_cast<double>(All.size()), Slope = (Own * Sxy - Sx * Sy) / std::max(Own * Sxx - Sx * Sx, 1e-9), Start = (Sy - Slope * Sx) / Own;
	std::vector<float> Picture;
	for (int View = 0; View < 2; ++View)
	{
		for (size_t I = 0; I < All.size(); ++I)
		{
			A.EachCell([&](int, int, int, size_t N) { Soot[N] = static_cast<float>(All[I].Soot[N]) / 90.0f; });
			const float Wide = std::min(4.1f * static_cast<float>(Start + Slope * static_cast<double>(I)), static_cast<float>(Across));
			Paint(A, Soot, Wide, All[I].Middle, View, Side, Rag, Picture);
			std::fwrite(Picture.data(), sizeof(float), Picture.size(), Out);
		}
	}
	std::fclose(Out);
	std::printf("the smoke fills %.1f m at first and %.1f m at last\n", 4.1 * Start * A.Cell, std::min(4.1 * (Start + Slope * (Own - 1)) * A.Cell, static_cast<double>(Metres)));
	return 0;
}
