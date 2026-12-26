// Whether the ground of a land battle (Battle/LandRowsChip.inl: Laid, Tint, Wetted) is the same, point for point, as an older text
// of it says, and how many sums each asks for at a point. (Waste, 26 December 2026: what comes to nothing at a place, its own fades
// having made it nought, is stepped over; the answer may not move.) same_ground.sh lays the older text beside the one in the tree:
// OLDER and NEWER are their files.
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
	/** A place on the ground and all that the paint is told of it. */
	struct FPlace
	{
		float Near[4], Said[4], Read[4], Tone[4], Over[4], Wide[4], Under[4], How[4], Mesh[4], Lit[2], At[2], Steps[4], Rain[4], Low[4], High[4], Facing[3], Ray[3], Paint[3];
		float Natural, In, Pixel, Longest, Slant, Deep, PatchA, PatchB, Up, Level, Rows, Headland, Lanes, Green, Worn, Fine;
	};

	const char* Outs[] = { "the ground's colour", "how it leans", "how much is hidden", "how even it is", "the rows' tone", "the wet ground's colour", "the sky it gives back", "how it faces", "how dull it is" };

#define WORK(NAME) \
	void Work##NAME(const FPlace& P, std::vector<std::pair<int, float>>& Out, long long Asked[3]) \
	{ \
		using namespace NAME; \
		auto F4 = [](const float* V) { return float4(V[0], V[1], V[2], V[3]); }; \
		FLandRows Lr; \
		Lr.Pad = 0.0f; \
		const long long A = Sums; \
		const FLandLaid L = Lr.Laid(F4(P.Mesh), P.Natural, F4(P.Near), F4(P.Read), F4(P.Tone), F4(P.Over), F4(P.Wide), F4(P.Under), F4(P.How), P.In, P.Pixel, float2(P.Lit[0], P.Lit[1]), float2(P.At[0], P.At[1]), F4(P.Steps), P.Said[3]); \
		const long long B = Sums; \
		const float3 T = Lr.Tint(F4(P.Near), F4(P.Said), F4(P.Read), P.PatchA, P.PatchB, P.Up, P.Rows, P.Headland, P.Lanes, P.Green, P.At[0], P.Pixel, P.Longest, P.Slant, P.Deep, P.Worn, P.Fine, L.Even); \
		const long long C = Sums; \
		const FLandWet W = Lr.Wetted(float3(P.Paint[0], P.Paint[1], P.Paint[2]), float3(P.Facing[0], P.Facing[1], P.Facing[2]), P.Level, float3(P.Ray[0], P.Ray[1], P.Ray[2]), F4(P.Near), F4(P.Said), F4(P.Read), P.Natural, L.Cover.V < 0.999f ? 1.0f : 0.0f, P.Green, P.Worn, P.Fine, P.PatchA, \
			float2(P.At[0], P.At[1]), P.Pixel, F4(P.Rain), F4(P.Low), F4(P.High)); \
		const long long D = Sums; \
		Asked[0] += B - A; \
		Asked[1] += C - B; \
		Asked[2] += D - C; \
		Out = { { 0, L.Paint.x.V }, { 0, L.Paint.y.V }, { 0, L.Paint.z.V }, { 1, L.Lean.x.V }, { 1, L.Lean.y.V }, { 2, L.Cover.V }, { 3, L.Even.V }, { 4, T.x.V }, { 4, T.y.V }, { 4, T.z.V }, \
			{ 5, W.Paint.x.V }, { 5, W.Paint.y.V }, { 5, W.Paint.z.V }, { 6, W.Shine.x.V }, { 6, W.Shine.y.V }, { 6, W.Shine.z.V }, { 7, W.Facing.x.V }, { 7, W.Facing.y.V }, { 7, W.Facing.z.V }, { 8, W.Rough.V } }; \
	}
	WORK(Older)
	WORK(Newer)

	struct FGround
	{
		const char* Name;
		int Kind;     // LandField::Lies
		float How;    // LandField::LiesOver
		int Grass;    // how much of a meadow's rank grass stands there (0 to 15), and
		int Awns;     // how much of it in awns
		float Half;   // a lane's half width; 6.2, which no lane has, is a garden's bed (LandField::BedMark)
	};
	const FGround Grounds[] = {
		{ "short grass", 0, 0.0f, 0, 0, 0.0f }, { "a meadow", 0, 0.0f, 11, 6, 0.0f }, { "a meadow, tussocks", 0, 6.0f, 9, 5, 0.0f }, { "corn", 1, 0.0f, 0, 0, 0.0f }, { "stubble", 2, 0.0f, 0, 0, 0.0f },
		{ "ploughed land", 3, 0.0f, 0, 0, 0.0f }, { "a garden's bed", 3, 0.0f, 0, 0, 6.2f }, { "roots in rows", 4, 0.0f, 0, 0, 0.0f }, { "a street", 5, 0.0f, 0, 0, 0.0f }, { "a street in snow", 5, 1.0f, 0, 0, 0.0f }, { "mown hay", 6, 0.0f, 0, 0, 0.0f }, { "beet", 7, 0.0f, 0, 0, 0.0f }, { "a lane", 0, 0.0f, 0, 0, 1.6f }, { "a high road", 0, 0.0f, 0, 0, 3.4f },
		{ "steppe", 0, 4.0f, 13, 14, 0.0f }, { "high grass", 0, 5.0f, 13, 9, 0.0f }, { "desert", 0, 2.0f, 0, 0, 0.0f }, { "scrub", 0, 3.0f, 3, 3, 0.0f }, { "snow on a meadow", 0, 1.0f, 8, 5, 0.0f }, { "snow in rags", 0, 1.25f, 8, 5, 0.0f }, { "ploughed land in snow", 3, 1.25f, 0, 0, 0.0f } };
}

int main(int Count, char** Words)
{
	const int Points = Count > 1 ? std::atoi(Words[1]) : 40000;
	const float Most = 2e-5f;
	int Checks = 0, Faults = 0;
	auto Check = [&](bool bGood, const std::string& What) { ++Checks; if (!bGood) { ++Faults; std::printf("  FAILED: %s\n", What.c_str()); } };
	const float Pixels[] = { 0.002f, 0.007f, 0.02f, 0.06f, 0.3f, 1.5f, 6.0f };
	std::printf("  sums a point, older > newer: the ground, its rows, the rain on it; and all three at 2 cm a pixel\n");
	double Worst[9] = {};
	long long Same = 0, All = 0;
	for (const FGround& G : Grounds)
	{
		std::mt19937 Rng(1939);
		std::uniform_real_distribution<float> U(0.0f, 1.0f);
		long long Was[3] = {}, Now[3] = {}, FarWas = 0, FarNow = 0, FarPoints = 0;
		double Mine[9] = {};
		for (int I = 0; I < Points; ++I)
		{
			FPlace P;
			auto Four = [&](float* V, float Least, float Greatest) { for (int C = 0; C < 4; ++C) V[C] = Least + (Greatest - Least) * U(Rng); };
			P.Pixel = Pixels[I % 7] * (0.6f + 0.8f * U(Rng));
			P.Slant = 1.0f + 30.0f * U(Rng) * U(Rng);
			P.Longest = P.Pixel * std::sqrt(P.Slant);
			P.Deep = P.Pixel * (600.0f + 900.0f * U(Rng));
			const int Tail = G.Half > 0.0f ? static_cast<int>(G.Half * 5.0f + 0.5f) : G.Kind == 5 ? static_cast<int>(31.0f * U(Rng)) : 0;
			P.Near[0] = (G.Grass > 0 ? 16 * G.Grass + G.Awns : G.Kind > 0 ? std::floor(U(Rng) * 255.0f) : 0.0f) / 255.0f;
			P.Near[1] = (32 * G.Kind + Tail) / 255.0f;
			P.Near[2] = U(Rng);
			P.Near[3] = U(Rng);
			std::memcpy(P.Said, P.Near, sizeof(P.Near));
			P.Said[2] = G.Half > 0.0f ? (128.0f + 16.0f * 6.0f * (U(Rng) - 0.5f)) / 255.0f : U(Rng);
			P.Said[3] = U(Rng);
			Four(P.Read, 0.0f, 1.0f);
			Four(P.Tone, 0.05f, 0.95f);
			Four(P.Over, 0.0f, 1.0f);
			Four(P.Wide, 0.0f, 1.0f);
			Four(P.Under, 0.1f, 0.95f);
			P.Under[3] = G.How > 0.5f && G.How < 1.5f ? 0.0f : 1.0f + U(Rng);
			if (I % 3 == 0) P.Tone[3] = U(Rng) < 0.5f ? 0.0f : 1.0f;
			const float Hows[4] = { G.How, 0.4f + 0.6f * U(Rng), 1.0f + 3.0f * U(Rng), U(Rng) };
			std::memcpy(P.How, Hows, sizeof(Hows));
			if (G.Kind == 5 && G.How > 0.5f) Four(P.Mesh, 0.6f, 0.97f);
			else Four(P.Mesh, 0.1f, 0.9f);
			const bool bHole = I % 5 == 0;
			P.Natural = bHole ? U(Rng) : 1.0f;
			P.Mesh[3] = 1.0f - P.Natural;
			P.Lit[0] = bHole ? 0.5f + 0.02f * U(Rng) : 0.0f;
			P.Lit[1] = bHole ? 0.5f + 0.02f * U(Rng) : 0.0f;
			P.In = I % 11 == 0 ? U(Rng) : 1.0f;
			P.At[0] = 40.0f + 900.0f * U(Rng);
			P.At[1] = 40.0f + 900.0f * U(Rng);
			const float Turn = 6.2831853f * U(Rng);
			P.Steps[0] = P.Pixel * std::cos(Turn);
			P.Steps[1] = P.Pixel * std::sin(Turn);
			P.Steps[2] = -P.Pixel * std::sin(Turn);
			P.Steps[3] = P.Pixel * std::cos(Turn);
			P.PatchA = U(Rng);
			P.PatchB = U(Rng);
			P.Level = I % 4 == 0 ? 0.96f + 0.04f * U(Rng) : 1.0f - 0.004f * U(Rng);
			P.Up = I % 13 == 0 ? U(Rng) : 1.0f;
			P.Rows = 0.9f * U(Rng);
			P.Headland = 0.6f * U(Rng);
			P.Lanes = 1.0f;
			P.Green = I % 2 ? U(Rng) : (G.Kind == 0 && G.Half == 0.0f ? 1.0f : 0.0f);
			P.Worn = I % 3 == 0 ? U(Rng) : 0.0f;
			P.Fine = U(Rng);
			P.Rain[0] = 0.3f + 0.7f * U(Rng);
			P.Rain[1] = I % 6 == 0 ? 0.0f : U(Rng);
			P.Rain[2] = 600.0f * U(Rng);
			P.Rain[3] = 0.4f + 0.6f * U(Rng);
			Four(P.Low, 0.1f, 0.7f);
			P.Low[3] = 1.0f + 5.0f * U(Rng);
			Four(P.High, 0.05f, 0.5f);
			for (float& V : P.Paint) V = 0.01f + 0.4f * U(Rng) * U(Rng);
			P.Facing[0] = 0.5f * (U(Rng) - 0.5f);
			P.Facing[1] = 0.5f * (U(Rng) - 0.5f);
			P.Facing[2] = std::sqrt(1.0f - P.Facing[0] * P.Facing[0] - P.Facing[1] * P.Facing[1]);
			const float Down = 1.0f / P.Slant, Round = 6.2831853f * U(Rng), Level = std::sqrt(std::max(0.0f, 1.0f - Down * Down));
			P.Ray[0] = Level * std::cos(Round);
			P.Ray[1] = Level * std::sin(Round);
			P.Ray[2] = -Down;
			std::vector<std::pair<int, float>> A, B;
			long long W[3] = {}, N[3] = {};
			WorkOlder(P, A, W);
			// (where no picture is read: build_content.py's glue hands on the plain half, and nothing may ask it for more)
			if (G.Grass == 0 && (G.Kind == 0 || G.Kind == 5)) std::fill(P.Read, P.Read + 4, 0.5f);
			WorkNewer(P, B, N);
			for (int C = 0; C < 3; ++C) { Was[C] += W[C]; Now[C] += N[C]; }
			if (I % 7 == 2) { FarWas += W[0] + W[1] + W[2]; FarNow += N[0] + N[1] + N[2]; ++FarPoints; }
			for (size_t K = 0; K < A.size(); ++K)
			{
				++All;
				if (std::memcmp(&A[K].second, &B[K].second, sizeof(float)) == 0 || A[K].second == B[K].second) { ++Same; continue; }
				const double Apart = std::isfinite(A[K].second) && std::isfinite(B[K].second) ? std::fabs(static_cast<double>(A[K].second) - B[K].second) : 1e9;
				Mine[A[K].first] = std::max(Mine[A[K].first], Apart);
			}
		}
		for (int K = 0; K < 9; ++K)
		{
			Worst[K] = std::max(Worst[K], Mine[K]);
			char Told[160];
			std::snprintf(Told, sizeof(Told), "%s, %s: %.2g apart", G.Name, Outs[K], Mine[K]);
			Check(Mine[K] <= Most, Told);
		}
		std::printf("  %-22s %4lld > %4lld   %4lld > %4lld   %4lld > %4lld      %4lld > %4lld\n", G.Name, Was[0] / Points, Now[0] / Points, Was[1] / Points, Now[1] / Points, Was[2] / Points, Now[2] / Points, FarWas / FarPoints, FarNow / FarPoints);
	}
	double Greatest = 0.0;
	for (const double V : Worst) Greatest = std::max(Greatest, V);
	std::printf("same_ground: %d checks, %d failed; %.3f of 100 numbers the same to the last bit, the others at most %.1e apart\n", Checks, Faults, 100.0 * Same / All, Greatest);
	return Faults ? 1 : 0;
}
