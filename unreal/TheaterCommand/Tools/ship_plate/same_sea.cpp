// Whether the sea's light on the ships and the wet along their waterlines (Battle/ShipSeaInk.inl, the row "shipsealight") are the
// same, point for point, as an older text of it says, and how many sums each asks for at a point: every finer ship's own points as they
// show from abeam, at a few sizes of the picture. (Waste, 26 December 2026: how wet a place is was worked out up to the masthead.)
// same_sea.sh lays the older text beside the one in the tree: OLDER and NEWER are their files.
#include "../land_field/counted_chip.h"
#include "../ship_grit/ship_file.h"

#include "Battle/ShipSeaCore.h"

#include <filesystem>
#include <set>

// (every number of the texts is one that counts, from here to the end of them)
#define float FCounted
#define SG_OUT(Type) Type&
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
	struct FPlace
	{
		float At[3], Face[3], Sun[3], Kind, HalfBeam, HalfLong, Deck, Now, Fine;
	};
#define WORK(NAME) \
	void Work##NAME(const FPlace& P, float (&Out)[3], long long (&Asked)[3]) \
	{ \
		using namespace NAME; \
		const float3 At(P.At[0], P.At[1], P.At[2]), Face(P.Face[0], P.Face[1], P.Face[2]), Sun(P.Sun[0], P.Sun[1], P.Sun[2]); \
		ShipSeaFns Sea; \
		const long long A = Sums; \
		Out[0] = Sea.Wet(At, P.Kind, P.HalfLong, P.Now, P.Fine).V; \
		const long long B = Sums; \
		Out[1] = Sea.Thrown(At, Face, Sun, P.Kind, P.HalfBeam, P.Deck, P.Now, P.Fine).V; \
		const long long C = Sums; \
		Out[2] = Sea.Glows(At, Face, P.Kind, P.HalfBeam, P.Deck).V; \
		Asked[0] += B - A; \
		Asked[1] += C - B; \
		Asked[2] += Sums - C; \
	}
	WORK(Older)
	WORK(Newer)
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::fprintf(stderr, "same_sea <Content/Models/Ships/Fine>\n");
		return 2;
	}
	const std::string Fine = Words[1];
	const char* Outs[] = { "how wet she is", "the sun the water throws at her", "the sea's own light" };
	std::set<std::string> Models;
	for (const auto& Each : std::filesystem::directory_iterator(Fine))
	{
		if (Each.path().extension() == ".json") Models.insert(Each.path().stem().string());
	}
	int Checks = 0, Faults = 0;
	long long Points = 0, Apart[3] = {}, Asked[2][3] = {};
	double Area = 0.0, Cost[2][3] = {}, Wet = 0.0;
	const float Suns[3][3] = { { 0.35f, 0.81f, 0.47f }, { -0.80f, -0.55f, 0.24f }, { 0.10f, -0.45f, 0.89f } };
	for (const std::string& Name : Models)
	{
		ShipFile Ship;
		if (!Ship.Read(Fine, Name, ShipFineCore::Form::Far)) { std::printf("  FAILED: %s does not read\n", Name.c_str()); ++Faults; continue; }
		std::mt19937 Rng(1941);
		std::uniform_real_distribution<float> U(0.0f, 1.0f);
		FPlace P;
		P.HalfLong = 0.5f * (Ship.Mesh.Most[0] - Ship.Mesh.Least[0]);
		P.HalfBeam = 0.5f * (Ship.Mesh.Most[1] - Ship.Mesh.Least[1]);
		P.Deck = ShipSeaCore::DeckOf(Name);
		long long Mine[3] = {};
		for (size_t K = 0; K + 2 < Ship.Mesh.Index.size(); K += 3)
		{
			float C[3][3], A[3], B[3];
			for (int I = 0; I < 3; ++I)
			{
				const uint32_t Of = Ship.Mesh.Index[K + I];
				C[I][0] = -Ship.Mesh.At[Of * 3]; C[I][1] = -Ship.Mesh.At[Of * 3 + 1]; C[I][2] = Ship.Mesh.At[Of * 3 + 2];
			}
			for (int I = 0; I < 3; ++I) { A[I] = C[1][I] - C[0][I]; B[I] = C[2][I] - C[0][I]; }
			const float N[3] = { A[1] * B[2] - A[2] * B[1], A[2] * B[0] - A[0] * B[2], A[0] * B[1] - A[1] * B[0] }, Twice = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (Twice < 1e-6f) continue;
			for (int I = 0; I < 3; ++I) P.Face[I] = N[I] / Twice;
			P.Kind = static_cast<float>(Ship.KindAt(Ship.Mesh.Index[K]));
			if (P.Kind < 0.5f) continue;
			// (what a picture taken from abeam and a little above has of it)
			const double Shows = 0.5 * Twice * std::max(0.0f, std::fabs(P.Face[1]) * 0.9f + P.Face[2] * 0.36f);
			const int Places = std::clamp(static_cast<int>(Twice * 0.3f), 1, 16);
			for (int S = 0; S < Places; ++S)
			{
				float X = U(Rng), Y = U(Rng);
				if (X + Y > 1.0f) { X = 1.0f - X; Y = 1.0f - Y; }
				for (int I = 0; I < 3; ++I) P.At[I] = C[0][I] + A[I] * X + B[I] * Y;
				std::memcpy(P.Sun, Suns[(K + S) % 3], sizeof(P.Sun));
				P.Now = 900.0f * U(Rng);
				P.Fine = 0.29f * U(Rng) * U(Rng) + 0.004f;
				float Was[3], Is[3];
				long long Sum[2][3] = {};
				WorkOlder(P, Was, Sum[0]);
				WorkNewer(P, Is, Sum[1]);
				++Points;
				for (int I = 0; I < 3; ++I) if (std::memcmp(&Was[I], &Is[I], sizeof(float)) != 0 && Was[I] != Is[I]) ++Mine[I];
				if (P.At[2] < 0.0f) continue;
				Area += Shows / Places;
				Wet += Was[0] > 0.0f ? Shows / Places : 0.0;
				for (int T = 0; T < 2; ++T) for (int I = 0; I < 3; ++I) Cost[T][I] += Shows / Places * static_cast<double>(Sum[T][I]);
			}
		}
		for (int I = 0; I < 3; ++I)
		{
			++Checks;
			Apart[I] += Mine[I];
			if (Mine[I] > 0) { ++Faults; std::printf("  FAILED: %s, %s: %lld points differ\n", Name.c_str(), Outs[I], Mine[I]); }
		}
	}
	for (int I = 0; I < 3; ++I) std::printf("  %-32s %4.0f sums a point > %4.0f\n", Outs[I], Cost[0][I] / Area, Cost[1][I] / Area);
	std::printf("same_sea: %zu ships, %lld points, %d checks, %d failed; %.0f of 100 points that show are wet, and every number is the same to the last bit%s\n", Models.size(), Points, Checks, Faults, 100.0 * Wet / Area,
		Apart[0] + Apart[1] + Apart[2] > 0 ? ": NOT SO" : "");
	return Faults ? 1 : 0;
}
