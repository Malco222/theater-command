// Whether the water of a land battle (Battle/LandRiverInk.inl) looks the same, point for point, as an older text of it says, and how
// many sums and pictures each asks for at a point. (Waste, 26 December 2026: every point of the water walked the 18 steps of its
// mirror over the picture of the banks, also where nothing stands within 80 metres; in rice country in June the water is two fifths
// of the field. LandRiver::SayClear now says in that picture how far there is nothing, and a step short of it is not read.)
// The country is made up, with what makes that hard: single trees with bare trunks, houses, woods, bridges to look under, a river's
// banks, things on the picture's very rim, and open water. same_river.sh lays the older text beside the one in the tree.
#include "Battle/LandRiver.h"
#include "counted_chip.h"

namespace
{
	/** A picture of the banks, read between its points as the chip reads it. */
	struct FHeld
	{
		int W = 0, H = 0;
		std::vector<uint8_t> Px;
	};
	struct FPlain4
	{
		float V[4];
	};
	FPlain4 HeldAt(const FHeld& Of, float AtU, float AtV)
	{
		const double U = std::clamp(static_cast<double>(AtU) * Of.W - 0.5, 0.0, Of.W - 1.0), V = std::clamp(static_cast<double>(AtV) * Of.H - 0.5, 0.0, Of.H - 1.0);
		const int X = std::min(static_cast<int>(U), Of.W - 1), Y = std::min(static_cast<int>(V), Of.H - 1), X1 = std::min(X + 1, Of.W - 1), Y1 = std::min(Y + 1, Of.H - 1);
		const double A = U - X, B = V - Y;
		FPlain4 Out;
		for (int C = 0; C < 4; ++C)
		{
			auto Px = [&](int I, int J) { return static_cast<double>(Of.Px[(static_cast<size_t>(J) * static_cast<size_t>(Of.W) + static_cast<size_t>(I)) * 4 + static_cast<size_t>(C)]); };
			Out.V[C] = static_cast<float>(((Px(X, Y) * (1.0 - A) + Px(X1, Y) * A) * (1.0 - B) + (Px(X, Y1) * (1.0 - A) + Px(X1, Y1) * A) * B) / 255.0);
		}
		return Out;
	}
}

// (the ink's words for pictures. The ripples and the sky are made up, the banks held)
#define LR_TEXTURE(Name) const FHeld& Name
#define LR_PASS(Name) Name
#define LR_READ(Name, Uv, X, Y) ReadBy(1, Uv, X, Y)
#define LR_READ_LOD(Name, Uv, L) ReadAt(2, Uv, L)
#define LR_READ_AT(Name, Uv) ReadHeld(Name, Uv)
#define LR_BRANCH
#define RIVER_WORDS \
	inline float4 ReadHeld(const FHeld& Of, float2 Uv) { ++Reads; const FPlain4 P = HeldAt(Of, Uv.x.V, Uv.y.V); return float4(P.V[0], P.V[1], P.V[2], P.V[3]); } \
	inline float atan2(float A, float B) { Sums += 8; return std::atan2(A.V, B.V); } \
	inline float asin(float A) { Sums += 4; return std::asin(A.V); } \
	inline float pow(float A, float B) { Sums += 3; return std::pow(A.V, B.V); } \
	inline float2 operator*(float2 A, float S) { return float2(A.x * S, A.y * S); } \
	inline float3 normalize(float3 A) { const float L = sqrt(A.x * A.x + A.y * A.y + A.z * A.z); return float3(A.x / L, A.y / L, A.z / L); }

// (every number of the texts is one that counts, from here to the end of them)
#define float FCounted
namespace Older
{
	CHIP_WORDS
	RIVER_WORDS
#include OLDER
}
namespace Newer
{
	CHIP_WORDS
	RIVER_WORDS
#include NEWER
}
#undef float

namespace
{
	/** A point of the water, and all that its paint is told. */
	struct FPoint
	{
		float X, Y, Down, Round, Wide, Far;
		bool bField;
		float Leaf, RunX, RunY, Ice, Clouds;
	};
	struct FCountry
	{
		const char* Name;
		FHeld Lies, Looks;
		double Metre = 2.0, X0 = 40.0, Y0 = -25.0;
		float Spare = 0.0f;
		bool bPlots = false;
	};

	// (what Tools/build_content.py's _land_river_text does with the ink, in its order; the clouds were laid under the rice too)
	constexpr bool bLeavesOlder = false, bLeavesNewer = true;
#define WORK(NAME) \
	void Work##NAME(const FPoint& P, const FCountry& In, const FHeld& Lies, float Spare, float (&Out)[12], long long& Asked, long long& Read) \
	{ \
		using namespace NAME; \
		LandRiverFns River; \
		const FHeld Any; \
		const long long A = Sums, B = Reads; \
		const float4 Place(static_cast<float>(In.X0), static_cast<float>(In.Y0), static_cast<float>(1.0 / (Lies.W * In.Metre)), static_cast<float>(1.0 / (Lies.H * In.Metre))); \
		const float4 Sun(0.42f, -0.51f, 0.75f, 0.4f), Key(1.3f, 1.2f, 1.0f, Spare), Shade(0.4f, 0.45f, 0.55f, 0.0f), Low(0.6f, 0.7f, 0.8f, 5.0f), High(0.2f, 0.3f, 0.5f, 1.0f); \
		const float4 Clouds(P.Clouds, 0.2f, 0.0f, 0.0f), CloudSun(1.2f, 1.1f, 1.0f, 1.5f), CloudSky(0.4f, 0.45f, 0.5f, 0.4f), Mud(0.078f, 0.066f, 0.040f, P.Ice), Deep(0.040f, 0.045f, 0.026f, 1.9f); \
		const float2 At(P.X, P.Y), Gx(P.Wide, 0.0f), Gy(0.0f, P.Wide / std::max(0.05f, std::sin(P.Down))), Rows(P.RunX, P.RunY); \
		const float3 Ray(std::cos(P.Down) * std::cos(P.Round), std::cos(P.Down) * std::sin(P.Round), -std::sin(P.Down)); \
		const float2 Uv((At.x - Place.x) * Place.z, (At.y - Place.y) * Place.w); \
		const float4 Here = ReadHeld(Lies, Uv); \
		const FCounted Field = P.bField ? 1.0f : 0.0f; \
		const FCounted Edge = P.bField ? FCounted(1.0f) : Here.x * 15.9375f - 8.0f, Depth = P.bField ? FCounted(0.07f) : Here.w * 2.55f; \
		const FCounted Shelf = River.Iced(At, Edge, Mud.w, Any), Ice = River.Ease(-0.12f, 0.12f, Shelf); \
		float4 Crust(0.0f, 0.0f, 0.0f, 0.0f); \
		if (Ice.V > 0.0f) Crust = River.IceLooks(At, Shelf, Any); \
		const float4 Lean = River.Lean(At, Gx, Gy, P.Wide, Rows * (1.0f - Field), Edge, float4(0.22f, 0.10f, 0.45f, 40.0f), Any) * ((1.0f - Ice) * (1.0f - 0.6f * Field)); \
		FCounted Rice = 0.0f; \
		float3 Leaf(0.0f, 0.0f, 0.0f); \
		if (P.bField && P.Leaf > 0.002f) \
		{ \
			Rice = River.Rice(At, Rows, P.Leaf * 2.04f, Ray, P.Wide, P.Far, Any); \
			Leaf = River.RiceLooks(At, Ray, 0.9f, Any); \
		} \
		const FCounted Mirrors = River.Mirrors(Ray, Lean) * High.w * (1.0f - (0.35f + 0.6f * Crust.w) * Ice); \
		const float3 Turn = River.Turned(Ray, Lean); \
		float3 Sky = River.Sky(Turn, Low, High); \
		if (Clouds.x.V > 0.0f && (Rice.V < 1.0f || !bLeaves##NAME)) Sky = River.Clouded(Turn, Sky, Sun, Low, Clouds, CloudSun, CloudSky, Any); \
		float4 Stands(0.0f, 0.0f, 0.0f, 0.0f); \
		if (Uv.x.V > 0.0f && Uv.y.V > 0.0f && Uv.x.V < 1.0f && Uv.y.V < 1.0f && Mirrors.V * (1.0f - Rice.V) > 0.012f) \
		{ \
			/* (the text of December 2026 was not told how far there is nothing) */ \
			Stands = [&](auto& Rv) { \
				if constexpr (requires { Rv.Clear(Here); }) return Rv.Stands(At, Turn, Rv.Grain(At), Rv.Clear(Here), Place, Sun, Key, Shade, Lies, In.Looks); \
				else return Rv.Stands(At, Turn, Rv.Grain(At), Place, Sun, Key, Shade, Lies, In.Looks); \
			}(River); \
		} \
		const float3 Body = River.Body(Depth, Deep, Mud, Lean); \
		const float3 Shown = float3(Stands.x, Stands.y, Stands.z) + Sky * (1.0f - Stands.w); \
		const float3 Light = (Shown * Mirrors + Body * (1.0f - Mirrors)) * (1.0f - Rice) + Leaf * Rice; \
		Asked += Sums - A; \
		Read += Reads - B; \
		const FCounted All[12] = { Stands.x, Stands.y, Stands.z, Stands.w, Light.x, Light.y, Light.z, Lean.x, Lean.y, Ice, Rice, Mirrors }; \
		for (int K = 0; K < 12; ++K) Out[K] = All[K].V; \
	}
	WORK(Older)
	WORK(Newer)

	uint8_t Eighth(double Metres) { return static_cast<uint8_t>(std::clamp(std::lround(8.0 * Metres), 0l, 255l)); }

	/** Something that stands there: a round of it, Under how high it begins; the tallest thing on a point is kept, as MapRiver keeps it. */
	void Stand(FCountry& Of, double X, double Y, double Round, double Top, double Under, std::mt19937& Rng)
	{
		const int Reach = static_cast<int>(Round / Of.Metre) + 1, Ci = static_cast<int>(X / Of.Metre), Cj = static_cast<int>(Y / Of.Metre);
		const uint8_t Paint[3] = { static_cast<uint8_t>(40 + Rng() % 120), static_cast<uint8_t>(40 + Rng() % 120), static_cast<uint8_t>(30 + Rng() % 90) };
		for (int J = std::max(0, Cj - Reach); J <= std::min(Of.Lies.H - 1, Cj + Reach); ++J)
			for (int I = std::max(0, Ci - Reach); I <= std::min(Of.Lies.W - 1, Ci + Reach); ++I)
			{
				const double Dx = (I + 0.5) * Of.Metre - X, Dy = (J + 0.5) * Of.Metre - Y, Far = (Dx * Dx + Dy * Dy) / (Round * Round);
				const size_t K = (static_cast<size_t>(J) * static_cast<size_t>(Of.Lies.W) + static_cast<size_t>(I)) * 4;
				const uint8_t High = Eighth(Top * (1.0 - 0.5 * Far));
				if (Far > 1.0 || High <= Of.Lies.Px[K + 1]) continue;
				Of.Lies.Px[K + 1] = High;
				Of.Lies.Px[K + 2] = Eighth(Under);
				std::copy_n(Paint, 3, &Of.Looks.Px[K]);
			}
	}

	FCountry Made(const char* Name, int W, int H, double Metre, bool bPlots, int Trees, int Woods, double River, uint32_t Seed)
	{
		FCountry Of;
		Of.Name = Name;
		Of.Metre = Metre;
		Of.bPlots = bPlots;
		Of.Lies.W = Of.Looks.W = W;
		Of.Lies.H = Of.Looks.H = H;
		Of.Lies.Px.assign(static_cast<size_t>(W) * static_cast<size_t>(H) * 4, 0);
		Of.Looks.Px.assign(Of.Lies.Px.size(), 0);
		std::mt19937 Rng(Seed);
		std::uniform_real_distribution<double> U(0.0, 1.0);
		if (River > 0.0)
			for (int J = 0; J < H; ++J)
				for (int I = 0; I < W; ++I)
				{
					// (a bending river, its banks rising from the edge to a field a man's height over it, 40 metres out)
					const double Off = std::fabs((I + 0.5) * Metre - 0.5 * W * Metre - 30.0 * std::sin(J * Metre * 0.011)) - 0.5 * River;
					const size_t K = (static_cast<size_t>(J) * static_cast<size_t>(W) + static_cast<size_t>(I)) * 4;
					if (Off > 56.0) continue;
					Of.Lies.Px[K] = static_cast<uint8_t>(std::clamp(std::lround(128.0 - 16.0 * Off), 0l, 255l));
					Of.Lies.Px[K + 1] = Off < 0.0 ? uint8_t{ 0 } : Eighth(1.7 * std::min(1.0, Off / 6.0));
					Of.Lies.Px[K + 3] = static_cast<uint8_t>(std::clamp(std::lround(Off < 0.0 ? -18.0 * Off : 0.0), 0l, 255l));
					for (int C = 0; C < 3; ++C) Of.Looks.Px[K + static_cast<size_t>(C)] = static_cast<uint8_t>(70 + Rng() % 40);
				}
		for (int K = 0; K < Trees; ++K)
		{
			// (one in nine on the very rim of the picture; a bare trunk under most; a house now and then)
			const double X = K % 9 == 0 ? (K % 2 ? 0.4 : W * Metre - 0.4) : U(Rng) * W * Metre, Y = U(Rng) * H * Metre, Top = K % 40 == 7 ? 40.0 : 4.0 + 12.0 * U(Rng);
			Stand(Of, X, Y, 2.3 + 3.0 * U(Rng), Top, K % 5 == 0 ? 0.0 : 0.3 * Top, Rng);
		}
		for (int K = 0; K < Woods; ++K)
		{
			const double X = U(Rng) * W * Metre, Y = U(Rng) * H * Metre;
			for (int T = 0; T < 60; ++T) Stand(Of, X + 50.0 * U(Rng), Y + 50.0 * U(Rng), 4.0, 14.0 + 5.0 * U(Rng), 0.0, Rng);
		}
		// (a bridge over the river every 400 metres, seen under)
		if (River > 0.0)
			for (double Y = 130.0; Y < H * Metre; Y += 400.0)
				for (double X = -0.7 * River; X <= 0.7 * River; X += Metre) Stand(Of, 0.5 * W * Metre + 30.0 * std::sin(Y * 0.011) + X, Y, 4.0, 5.0, 3.4, Rng);
		return Of;
	}
}

int main(int Count, char** Words)
{
	const int Points = Count > 1 ? std::atoi(Words[1]) : 6000;
	int Checks = 0, Faults = 0;
	auto Check = [&](bool bGood, const std::string& What) { ++Checks; if (!bGood) { ++Faults; std::printf("  FAILED: %s\n", What.c_str()); } };
	std::vector<FCountry> Lands;
	Lands.push_back(Made("rice, trees far apart", 700, 500, 3.0, true, 500, 2, 0.0, 1));
	Lands.push_back(Made("rice, a wooded village", 500, 500, 3.0, true, 2500, 30, 0.0, 2));
	Lands.push_back(Made("rice and a river", 600, 700, 2.0, true, 900, 6, 60.0, 3));
	Lands.push_back(Made("a river of 40 metres", 120, 1000, 2.0, false, 260, 5, 40.0, 4));
	Lands.push_back(Made("a river of 150 metres", 170, 1000, 2.0, false, 300, 4, 150.0, 5));
	Lands.push_back(Made("nothing on it at all", 300, 300, 3.0, true, 0, 0, 0.0, 6));
	std::printf("  a point's sums and pictures, older > newer: seen flat along the water, from a hill, from high up\n");
	long long Same = 0, All = 0;
	for (FCountry& Land : Lands)
	{
		// The older picture says nothing of where nothing stands; the newer one is LandRiver's.
		const FHeld Bare = Land.Lies;
		const double Tallest = LandRiver::SayClear(Land.Lies.W, Land.Lies.H, Land.Metre, Land.Lies.Px);
		Land.Spare = static_cast<float>(std::max(0.0, 31.865 - Tallest));
		bool bKept = true;
		int Most = 0;
		for (size_t K = 0; K < Bare.Px.size(); K += 4)
		{
			bKept = bKept && Bare.Px[K] == Land.Lies.Px[K] && Bare.Px[K + 1] == Land.Lies.Px[K + 1] && Bare.Px[K + 3] == Land.Lies.Px[K + 3] && (Bare.Px[K + 1] == 0 || Bare.Px[K + 2] == Land.Lies.Px[K + 2]);
			Most = std::max(Most, static_cast<int>(Bare.Px[K + 1]));
		}
		Check(bKept, std::string(Land.Name) + ": the picture says of all that stands there what it said");
		Check(Tallest == Most / 8.0, std::string(Land.Name) + ": the tallest thing is the tallest");
		std::mt19937 Rng(1940);
		std::uniform_real_distribution<float> U(0.0f, 1.0f);
		std::string Row;
		long Differ = 0, Mixed = 0;
		double Worst = 0.0;
		for (int View = 0; View < 3; ++View)
		{
			long long Asked[2] = {}, Read[2] = {}, Not = 0;
			int Of = 0;
			for (int I = 0; Of < Points && I < 60 * Points; ++I)
			{
				FPoint P;
				P.X = static_cast<float>(Land.X0) + U(Rng) * static_cast<float>(Land.Lies.W * Land.Metre);
				P.Y = static_cast<float>(Land.Y0) + U(Rng) * static_cast<float>(Land.Lies.H * Land.Metre);
				const FPlain4 Here = HeldAt(Bare, static_cast<float>((P.X - Land.X0) / (Land.Lies.W * Land.Metre)), static_cast<float>((P.Y - Land.Y0) / (Land.Lies.H * Land.Metre)));
				const bool bRiver = Here.V[0] * 255.0f > 128.0f;
				if (!bRiver && (!Land.bPlots || Here.V[1] > 0.0f)) continue;
				++Of;
				P.bField = !bRiver;
				P.Down = View == 0 ? 0.01f + 0.12f * U(Rng) : View == 1 ? 0.25f + 0.45f * U(Rng) : 0.8f + 0.7f * U(Rng);
				P.Round = 6.2831853f * U(Rng);
				P.Wide = 0.01f + 0.4f * U(Rng) * U(Rng);
				P.Far = 5.0f + 700.0f * U(Rng) * U(Rng);
				P.Leaf = I % 3 == 0 ? 0.0f : 0.5f * U(Rng) * U(Rng);
				const float Turn = 6.2831853f * U(Rng);
				P.RunX = std::cos(Turn);
				P.RunY = std::sin(Turn);
				P.Ice = I % 11 == 0 ? 0.4f + 0.6f * U(Rng) : 0.0f;
				P.Clouds = I % 7 == 0 ? 0.0f : 1.0f;
				float A[12], B[12], C[12], D[12];
				WorkOlder(P, Land, Bare, 0.0f, A, Asked[0], Read[0]);
				WorkNewer(P, Land, Land.Lies, Land.Spare, B, Asked[1], Read[1]);
				// (one of the two made anew and the other not: the older paint with the newer picture, and the other way about)
				WorkOlder(P, Land, Land.Lies, Land.Spare, C, Not, Not);
				WorkNewer(P, Land, Bare, 0.0f, D, Not, Not);
				for (int K = 0; K < 12; ++K)
				{
					++All;
					Mixed += (A[K] != C[K]) + (A[K] != D[K]);
					if (A[K] == B[K]) { ++Same; continue; }
					++Differ;
					Worst = std::max(Worst, std::isfinite(A[K]) && std::isfinite(B[K]) ? std::fabs(static_cast<double>(A[K]) - B[K]) : 1e9);
				}
			}
			char Told[120];
			std::snprintf(Told, sizeof(Told), "%s%5.0f, %4.1f > %4.0f, %4.1f", View ? "   " : "", static_cast<double>(Asked[0]) / Of, static_cast<double>(Read[0]) / Of, static_cast<double>(Asked[1]) / Of, static_cast<double>(Read[1]) / Of);
			Row += Told;
		}
		std::printf("  %-24s%s\n", Land.Name, Row.c_str());
		char Told[200];
		std::snprintf(Told, sizeof(Told), "%s: %ld numbers differ, %.2g at most", Land.Name, Differ, Worst);
		Check(Differ == 0, Told);
		std::snprintf(Told, sizeof(Told), "%s: the older paint with the newer picture, or the newer with the older: %ld numbers differ", Land.Name, Mixed);
		Check(Mixed == 0, Told);
	}
	std::printf("same_river: %d checks, %d failed; %.3f of 100 numbers the same to the last bit\n", Checks, Faults, 100.0 * static_cast<double>(Same) / static_cast<double>(std::max(1ll, All)));
	return Faults > 0 ? 1 : 0;
}
