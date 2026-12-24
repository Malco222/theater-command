// A billow of thick oil smoke, rolling, for the smoke of the sea battle's fires (sheet.py makes the sheet of it;
// make_sheet.sh runs both). Not part of the game: it makes T_SeaFire.png once.
//
//     billow <out file> <cells a side> <pictures> <softness of its edge> <seed>
//
// A ball of lumps on lumps (Lumps: the distance to scattered middles, five sizes, each carried round by the bigger), its
// thickness on a grid; then how much light gets through the smoke to each cell from the right, from above and from the
// left; then the picture seen from the side. Each picture is <cells> by <cells> times four floats: those three lights, and
// how thick the smoke is there. 64 pictures are one roll; the sheet blends the ones past the 64th into the first.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
	int Side = 0;
	unsigned Seed = 0;
	using Field = std::vector<float>;

	unsigned Hash(int X, int Y, int Z, unsigned S)
	{
		unsigned H = static_cast<unsigned>(X) * 374761393u + static_cast<unsigned>(Y) * 668265263u + static_cast<unsigned>(Z) * 2147483647u + S * 1274126177u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return H ^ (H >> 16);
	}

	/** Round lumps, one about each whole number: 1 at a lump's middle, falling away from it. */
	float Lumps(float X, float Y, float Z, unsigned S)
	{
		const int Bx = static_cast<int>(std::floor(X)), By = static_cast<int>(std::floor(Y)), Bz = static_cast<int>(std::floor(Z));
		float Nearest = 9.0f;
		for (int K = -1; K < 2; ++K)
		{
			for (int J = -1; J < 2; ++J)
			{
				for (int I = -1; I < 2; ++I)
				{
					const unsigned H = Hash(Bx + I, By + J, Bz + K, S);
					auto Off = [H](int Shift) { return 0.5f + 0.8f * (static_cast<float>((H >> Shift) & 1023) / 1023.0f - 0.5f); };
					const float Dx = static_cast<float>(Bx + I) + Off(0) - X, Dy = static_cast<float>(By + J) + Off(10) - Y, Dz = static_cast<float>(Bz + K) + Off(20) - Z;
					Nearest = std::min(Nearest, Dx * Dx + Dy * Dy + Dz * Dz);
				}
			}
		}
		return std::sqrt(std::max(0.0f, 1.0f - 0.85f * Nearest));
	}

	/** How thick the smoke is at a place of the ball (each from -1 to 1), T from 0 to 1 through its roll. */
	float Thick(float X, float Y, float Z, float T, float Softness)
	{
		const float R = std::sqrt(X * X + Y * Y + Z * Z);
		if (R >= 0.99f)
		{
			return 0.0f;
		}
		const float Zoom = 1 - 0.30f * T; // (it swells as it rolls, and its lumps come up through it)
		const float U = X * Zoom + 3.1f, V = Y * Zoom + 1.7f, W = Z * Zoom - 0.42f * T + 5.3f;
		const float Great = Lumps(U * 1.7f, V * 1.7f, W * 1.7f, Seed);
		const float Big = Lumps((U + 0.10f * std::sin(6.0f * W + 4 * T)) * 3.6f, V * 3.6f, (W + 0.16f * Great) * 3.6f, Seed + 7);
		const float Small = Lumps((U + 0.07f * Big) * 8.1f, (V + 0.04f * Great) * 8.1f, (W + 0.08f * Big) * 8.1f, Seed + 13);
		const float Fine = Lumps((U + 0.03f * Small) * 17.0f, V * 17.0f, (W + 0.04f * Small) * 17.0f, Seed + 29);
		const float Finest = Lumps(U * 35.0f, V * 35.0f, (W + 0.02f * Fine) * 35.0f, Seed + 43);
		const float Skin = 0.60f + 0.62f * (Great - 0.80f) + 0.40f * (Big - 0.80f) + 0.19f * (Small - 0.80f) + 0.085f * (Fine - 0.80f) + 0.035f * (Finest - 0.80f);
		const float In = std::clamp((Skin - R) / Softness, 0.0f, 1.0f);
		return In * In * (3 - 2 * In) * (0.35f + 0.75f * Small) * std::clamp((0.985f - R) / 0.16f, 0.0f, 1.0f);
	}

	/** A running mean of 2R + 1 cells along lines Step apart in memory, twice: a soft blur. A line for each pair of places
	 * along the other two ways, Other1 and Other2 apart. */
	void Blur(Field& F, size_t Step, size_t Other1, size_t Other2, int R)
	{
#pragma omp parallel for schedule(static)
		for (int A = 0; A < Side; ++A)
		{
			std::vector<float> Line(static_cast<size_t>(Side));
			for (int B = 0; B < Side; ++B)
			{
				float* P = &F[static_cast<size_t>(A) * Other2 + static_cast<size_t>(B) * Other1];
				for (int Pass = 0; Pass < 2; ++Pass)
				{
					float Sum = 0.0f;
					for (int I = -R; I <= R; ++I)
					{
						Sum += P[static_cast<size_t>(std::max(I, 0)) * Step];
					}
					for (int I = 0; I < Side; ++I)
					{
						Line[static_cast<size_t>(I)] = Sum / static_cast<float>(2 * R + 1);
						Sum += P[static_cast<size_t>(std::min(I + R + 1, Side - 1)) * Step] - P[static_cast<size_t>(std::max(I - R, 0)) * Step];
					}
					for (int I = 0; I < Side; ++I)
					{
						P[static_cast<size_t>(I) * Step] = Line[static_cast<size_t>(I)];
					}
				}
			}
		}
	}

	/** Light through smoke: most is lost soon, some scatters on a long way. */
	float Through(float Smoke)
	{
		return 0.70f * std::exp(-13.0f * Smoke) + 0.30f * std::exp(-2.6f * Smoke);
	}
}

int main(int Count, char** Words)
{
	if (Count < 6)
	{
		std::fprintf(stderr, "usage: billow <out file> <cells a side> <pictures> <softness> <seed>\n");
		return 2;
	}
	Side = std::atoi(Words[2]);
	const int Pictures = std::atoi(Words[3]);
	const float Softness = static_cast<float>(std::atof(Words[4]));
	Seed = static_cast<unsigned>(std::atoi(Words[5]));
	std::FILE* Out = std::fopen(Words[1], "wb");
	if (!Out || Side < 40)
	{
		std::fprintf(stderr, "cannot write %s, or fewer than 40 cells a side\n", Words[1]);
		return 1;
	}
	const size_t Row = static_cast<size_t>(Side), Slab = Row * Row; // (x along a row, y from slab's row to row, away from the eye, z up)
	const float Cell = 2.0f / static_cast<float>(Side);
	Field Smoke(Slab * Row), Right(Slab * Row), Left(Slab * Row), Above(Slab * Row), Picture(Slab * 4);
	auto At = [&](int I, int J, int K) { return static_cast<size_t>(K) * Slab + static_cast<size_t>(J) * Row + static_cast<size_t>(I); };
	auto Place = [&](int I) { return (static_cast<float>(I) + 0.5f) * Cell - 1; };
	for (int Each = 0; Each < Pictures; ++Each)
	{
		const float T = static_cast<float>(Each) / 64.0f;
#pragma omp parallel for schedule(dynamic, 2)
		for (int K = 0; K < Side; ++K)
		{
			for (int J = 0; J < Side; ++J)
			{
				for (int I = 0; I < Side; ++I)
				{
					Smoke[At(I, J, K)] = Thick(Place(I), Place(J), Place(K), T, Softness);
				}
			}
		}
		// (the light along one line of cells: what has come through all before a cell, and half its own)
		auto Shine = [&](Field& Light, int A, int B, int Way) {
			float Passed = 0.0f;
			for (int Along = 0; Along < Side; ++Along)
			{
				const int Back = Side - 1 - Along;
				const size_t N = Way == 0 ? At(Back, A, B) : Way == 1 ? At(Along, A, B) : At(A, B, Back);
				Passed += 0.5f * Cell * Smoke[N];
				Light[N] = Through(Passed);
				Passed += 0.5f * Cell * Smoke[N];
			}
		};
#pragma omp parallel for schedule(static)
		for (int A = 0; A < Side; ++A)
		{
			for (int B = 0; B < Side; ++B)
			{
				Shine(Right, B, A, 0);
				Shine(Left, B, A, 1);
				Shine(Above, A, B, 2);
			}
		}
		// (light scatters about in smoke: no hard shafts of shadow behind a lump)
		const int Soft = std::max(1, Side / 110);
		Blur(Above, 1, Row, Slab, Soft);
		Blur(Above, Row, 1, Slab, Soft);
		for (Field* Aside : { &Right, &Left })
		{
			Blur(*Aside, Row, 1, Slab, Soft);
			Blur(*Aside, Slab, 1, Row, Soft);
		}
#pragma omp parallel for schedule(static)
		for (int K = 0; K < Side; ++K)
		{
			for (int I = 0; I < Side; ++I)
			{
				float Clear = 1.0f, Deep = 0.0f, Lights[3] = { 0.0f, 0.0f, 0.0f };
				for (int J = 0; J < Side; ++J)
				{
					const size_t N = At(I, J, K);
					const float Stops = 1 - std::exp(-Smoke[N] * Cell * 34.0f);
					Deep += Smoke[N] * Cell;
					Lights[0] += Clear * Stops * Right[N];
					Lights[1] += Clear * Stops * Above[N];
					Lights[2] += Clear * Stops * Left[N];
					Clear *= 1 - Stops;
				}
				float* P = &Picture[4 * (static_cast<size_t>(Side - 1 - K) * Row + static_cast<size_t>(I))];
				for (int Way = 0; Way < 3; ++Way)
				{
					P[Way] = Lights[Way] / std::max(1 - Clear, 1e-3f);
				}
				P[3] = 1 - std::exp(-2.6f * Deep);
			}
		}
		std::fwrite(Picture.data(), sizeof(float), Picture.size(), Out);
	}
	std::fclose(Out);
	return 0;
}
