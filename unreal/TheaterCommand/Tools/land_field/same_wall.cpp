// Whether the look of buildings, garden walls and bridges in a land battle (Battle/LandWallInk.inl) is the same, point for point, as an
// older text of it says, and how many sums and pictures each asks for at a point. (Waste, 26 December 2026: a wall of plaster worked
// out slates, thatch, wattle and broken stone as well, and kept the plaster; each kind now stands behind its own "if", and the answer
// may not move.) same_wall.sh lays the older text beside the one in the tree: OLDER and NEWER are their files.
#include "counted_chip.h"

// (every number of the texts is one that counts, from here to the end of them)
#define float FCounted
namespace Older
{
	CHIP_WORDS
#include OLDER
}
namespace Newer
{
	CHIP_WORDS
#include NEWER
}
#undef float

namespace
{
	/** A place on a wall and all that the paint is told of it. */
	struct FPlace
	{
		float At[3], Facing[3], Ax[3], Ay[3], Own[3], How[4], Code;
	};
	const char* Outs[] = { "the paint", "how it leans", "how dull it is" };

#define WORK(NAME) \
	void Work##NAME(const FPlace& P, float (&Out)[7], long long& Asked, long long& Read) \
	{ \
		using namespace NAME; \
		auto F3 = [](const float* V) { return float3(V[0], V[1], V[2]); }; \
		LandWallFns Lw; \
		const long long A = Sums, B = Reads; \
		const LandWallLook L = Lw.Look(F3(P.At), F3(P.Facing), F3(P.Ax), F3(P.Ay), P.Code, F3(P.Own), float4(P.How[0], P.How[1], P.How[2], P.How[3]), 1, 2); \
		Asked += Sums - A; \
		Read += Reads - B; \
		Out[0] = L.Paint.x.V; Out[1] = L.Paint.y.V; Out[2] = L.Paint.z.V; Out[3] = L.Lean.x.V; Out[4] = L.Lean.y.V; Out[5] = L.Lean.z.V; Out[6] = L.Rough.V; \
	}
	WORK(Older)
	WORK(Newer)

	const char* Kinds[] = { "limewashed daub", "fieldstones", "squared blocks", "brick", "slates", "clay tiles", "thatch", "boards", "charred wood", "rubble", "setts", "a coping", "a plank", "sacking", "a cut block", "lime render", "wood lying level", "ash and dust", "wattle", "nothing said" };
}

int main(int Count, char** Words)
{
	const int Points = Count > 1 ? std::atoi(Words[1]) : 40000;
	// (the relief is as large as 3; the paint and how dull it is lie between 0 and 1)
	const double Most[] = { 2e-6, 2e-5, 2e-6 };
	int Checks = 0, Faults = 0;
	auto Check = [&](bool bGood, const std::string& What) { ++Checks; if (!bGood) { ++Faults; std::printf("  FAILED: %s\n", What.c_str()); } };
	const float Pixels[] = { 0.0008f, 0.004f, 0.015f, 0.05f, 0.12f, 0.3f, 1.2f };
	std::printf("  a point's sums and pictures, older > newer: near and dry, far (past 10 cm a pixel) and dry, near in the rain\n");
	double Worst[3] = {};
	long long Same = 0, All = 0, None = 0;
	for (int What = 0; What <= 19; ++What)
	{
		std::mt19937 Rng(1940 + What);
		std::uniform_real_distribution<float> U(0.0f, 1.0f);
		long long Asked[2][3] = {}, Read[2][3] = {}, Of[3] = {};
		double Mine[3] = {};
		for (int I = 0; I < Points; ++I)
		{
			FPlace P;
			// (code 19 to 30: no kind has them, and nothing builds them)
			const bool bSaid = What < 19;
			P.Code = bSaid ? static_cast<float>(8 * What + 4) / 255.0f + (I % 9 == 0 ? 0.012f * (U(Rng) - 0.5f) : 0.0f) : 1.0f;
			for (int K = 0; K < 2; ++K) P.At[K] = 900.0f * U(Rng);
			P.At[2] = 12.0f * U(Rng);
			// (walls that stand, some leaning, roofs, and what lies flat; and which way each looks)
			const float Turn = 6.2831853f * (I % 3 ? U(Rng) : 0.25f * static_cast<float>(I % 4)), Rise = I % 5 < 2 ? 0.0f : I % 5 == 2 ? 1.0f : -1.0f + 2.0f * U(Rng), Out = std::sqrt(std::max(0.0f, 1.0f - Rise * Rise));
			P.Facing[0] = Out * std::cos(Turn);
			P.Facing[1] = Out * std::sin(Turn);
			P.Facing[2] = Rise;
			const float Pixel = Pixels[I % 7] * (0.6f + 0.8f * U(Rng));
			// (the pixel's two ways: across the face and up it, a slanting look drawing the one out)
			const float Slant = 1.0f + 5.0f * U(Rng) * U(Rng), Right[3] = { -std::sin(Turn), std::cos(Turn), 0.0f }, Up[3] = { -Rise * std::cos(Turn), -Rise * std::sin(Turn), Out };
			for (int K = 0; K < 3; ++K)
			{
				P.Ax[K] = Pixel * Slant * Right[K] + 0.1f * Pixel * Up[K];
				P.Ay[K] = Pixel * Up[K] - 0.1f * Pixel * Right[K];
			}
			const float Lit = I % 23 == 0 ? 0.70f + 0.30f * U(Rng) : 0.12f + 0.6f * U(Rng); // (some of it under snow)
			for (float& V : P.Own) V = std::min(1.0f, Lit * (0.85f + 0.3f * U(Rng)));
			const bool bRain = I % 2 != 0;
			P.How[0] = I % 17 == 0 ? 0.0f : 0.5f + U(Rng);
			P.How[1] = I % 19 == 0 ? 0.0f : 0.5f + 1.5f * U(Rng);
			P.How[2] = I % 29 == 0 ? 0.0f : 0.5f + U(Rng);
			P.How[3] = bRain ? 0.05f + 0.95f * U(Rng) : 0.0f;
			float A[7], B[7];
			long long Sum[2] = {}, Pictures[2] = {};
			WorkOlder(P, A, Sum[0], Pictures[0]);
			WorkNewer(P, B, Sum[1], Pictures[1]);
			const int Row = I % 7 >= 5 ? (bRain ? -1 : 1) : I % 7 <= 2 ? (bRain ? 2 : 0) : -1;
			if (Row >= 0)
			{
				++Of[Row];
				for (int K = 0; K < 2; ++K) { Asked[K][Row] += Sum[K]; Read[K][Row] += Pictures[K]; }
			}
			for (int K = 0; K < 7; ++K)
			{
				++All;
				// (the older text of December 2026 divided by a piece's height where nothing is said, 0 there: no number at all came
				// of it for how the face leans, which is 0)
				if (!bSaid && !std::isfinite(A[K])) { ++None; A[K] = 0.0f; }
				if (A[K] == B[K]) { ++Same; continue; }
				const int To = K < 3 ? 0 : K < 6 ? 1 : 2;
				Mine[To] = std::max(Mine[To], std::isfinite(A[K]) && std::isfinite(B[K]) ? std::fabs(static_cast<double>(A[K]) - B[K]) : 1e9);
			}
		}
		for (int K = 0; K < 3; ++K)
		{
			Worst[K] = std::max(Worst[K], Mine[K]);
			char Told[160];
			std::snprintf(Told, sizeof(Told), "%s, %s: %.2g apart", Kinds[What], Outs[K], Mine[K]);
			Check(Mine[K] <= Most[K], Told);
		}
		std::printf("  %-18s", Kinds[What]);
		for (int R = 0; R < 3; ++R) std::printf("  %4lld, %.1f > %4lld, %.1f  ", Asked[0][R] / Of[R], static_cast<double>(Read[0][R]) / Of[R], Asked[1][R] / Of[R], static_cast<double>(Read[1][R]) / Of[R]);
		std::printf("\n");
	}
	std::printf("same_wall: %d checks, %d failed; %.1f of 100 numbers the same to the last bit, the others at most %.1e apart in the paint, %.1e in the lean, %.1e in how dull\n", Checks, Faults, 100.0 * Same / All, Worst[0], Worst[1], Worst[2]);
	if (None > 0) std::printf("  (%lld numbers of the older text were none at all, where nothing is said: 0 here)\n", None);
	return Faults ? 1 : 0;
}
