// What a blow tears off a ship, simulated and filmed (AIR-SCENE.md item 173; the owner, 25 December 2026, of the plates and
// planks that flew one by one: "The debris doesn’t look good").
//
//     debris burst <out.raw> <picture's side, points> <pictures> <dice>
//     debris piece <out.raw> <picture's side, points> <pictures> <which>
//
// burst: a bomb on a deck throws up some three thousand fragments, by far the most of them small, in a few ragged jets and all
// round between them. The small ones are stopped by the air within twenty or thirty metres and rain down; the heavy ones fly
// on, and the hottest of these each draw an arc of smoke behind them. Dust goes up with it all. Each picture is lit three times
// over, from the right, from above and from the left, and every fragment is blurred by the way it goes while the picture is
// open, which is until the next one: two pictures laid over one another never show it twice.
// piece: one great piece of a ship turning over once: Which 0 a sheet of flight deck on its beams, 1 a bent plate with its
// ribs, 2 a length of catwalk with its rails, 3 splintered timbers that still hold together.
//
// A point of the film: how much light it sends back when lit from the right, from above and from the left (the thing's own
// paleness in it), and how much it hides; four floats, the light not yet multiplied by what it hides.
//
//     g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp debris.cpp -o debris
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	constexpr float Pi = 3.14159265f;

	struct V3
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f; // right, up, toward the eye; metres
		V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		V3 operator*(float K) const { return { X * K, Y * K, Z * K }; }
		float Dot(const V3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
		V3 Cross(const V3& O) const { return { Y * O.Z - Z * O.Y, Z * O.X - X * O.Z, X * O.Y - Y * O.X }; }
		float Long() const { return std::sqrt(Dot(*this)); }
		V3 Unit() const { return *this * (1.0f / std::max(Long(), 1e-9f)); }
	};

	/** Dice of our own: the film is the same on every machine that makes it. */
	struct Dice
	{
		uint64_t S;
		explicit Dice(uint64_t Seed) : S(Seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
		uint64_t Next()
		{
			S += 0x9E3779B97F4A7C15ull;
			uint64_t Z = S;
			Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
			Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
			return Z ^ (Z >> 31);
		}
		float U() { return static_cast<float>(Next() >> 40) / 16777216.0f; }
		float U(float A, float B) { return A + (B - A) * U(); }
		float Bell() { return std::sqrt(-2.0f * std::log(1.0f - U() * 0.999999f)) * std::cos(2.0f * Pi * U()); }
		V3 Ball() { return V3{ Bell(), Bell(), Bell() }; }
	};

	V3 Turned(const V3& A, const V3& Axis, float By)
	{
		const float C = std::cos(By), S = std::sin(By);
		return A * C + Axis.Cross(A) * S + Axis * (Axis.Dot(A) * (1.0f - C));
	}

	/** Noise without a grain: smooth hills and hollows on a lattice of whole numbers, about -1 to 1. */
	float Hills(const V3& P, uint32_t Of)
	{
		const float Fx = std::floor(P.X), Fy = std::floor(P.Y), Fz = std::floor(P.Z);
		const auto Corner = [&](int X, int Y, int Z)
		{
			uint32_t H = (static_cast<uint32_t>(static_cast<int>(Fx) + X) * 0x8DA6B343u) ^ (static_cast<uint32_t>(static_cast<int>(Fy) + Y) * 0xD8163841u) ^ (static_cast<uint32_t>(static_cast<int>(Fz) + Z) * 0xCB1AB31Fu) ^ (Of * 0x9E3779B9u);
			H = (H ^ (H >> 15)) * 0x2C1B3C6Du;
			H = (H ^ (H >> 12)) * 0x297A2D39u;
			H ^= H >> 15;
			return static_cast<float>(H >> 8) / 8388608.0f - 1.0f;
		};
		const auto Soft = [](float T) { return T * T * T * (T * (T * 6.0f - 15.0f) + 10.0f); };
		const float X = Soft(P.X - Fx), Y = Soft(P.Y - Fy), Z = Soft(P.Z - Fz);
		const auto Row = [&](int J, int K) { return Corner(0, J, K) * (1.0f - X) + Corner(1, J, K) * X; };
		return (Row(0, 0) * (1.0f - Y) + Row(1, 0) * Y) * (1.0f - Z) + (Row(0, 1) * (1.0f - Y) + Row(1, 1) * Y) * Z;
	}

	/** Which way an eddy carries what is at a place: a flow that nowhere gathers or thins (the curl of three such noises), about one long. */
	V3 Eddy(const V3& P)
	{
		constexpr float By = 0.05f, K = 0.45f / (2.0f * By);
		const auto Along = [&](uint32_t Of, const V3& Step) { return (Hills(P + Step, Of) - Hills(P - Step, Of)) * K; };
		const V3 X{ By, 0.0f, 0.0f }, Y{ 0.0f, By, 0.0f }, Z{ 0.0f, 0.0f, By };
		return { Along(3, Y) - Along(2, Z), Along(1, Z) - Along(3, X), Along(2, X) - Along(1, Y) };
	}

	/** The three lamps: from the right, from above and from the left, each a little on the eye's side. */
	const std::array<V3, 3> Lamps = { V3{ 0.90f, 0.28f, 0.34f }.Unit(), V3{ 0.0f, 0.94f, 0.34f }.Unit(), V3{ -0.90f, 0.28f, 0.34f }.Unit() };
	constexpr float Sky = 0.30f; // what the sky lights where a lamp does not reach

	/** One picture being drawn, finer than it is kept: what is nearest at each point. */
	struct Plate
	{
		int Side;
		std::vector<float> Depth;
		std::vector<std::array<float, 3>> Light;
		explicit Plate(int N) : Side(N), Depth(static_cast<size_t>(N) * N), Light(static_cast<size_t>(N) * N) {}
		void Clear() { std::fill(Depth.begin(), Depth.end(), -1.0e9f); }
		/** A flat four-sided face: its corners in points across, points down, and metres toward the eye. */
		void Face(const std::array<V3, 4>& P, const std::array<float, 3>& Lit, float Speckle, uint32_t Salt)
		{
			float X0 = 1e9f, X1 = -1e9f, Y0 = 1e9f, Y1 = -1e9f;
			for (const V3& C : P)
			{
				X0 = std::min(X0, C.X), X1 = std::max(X1, C.X), Y0 = std::min(Y0, C.Y), Y1 = std::max(Y1, C.Y);
			}
			const int IX0 = std::max(0, static_cast<int>(std::floor(X0))), IX1 = std::min(Side - 1, static_cast<int>(std::ceil(X1)));
			const int IY0 = std::max(0, static_cast<int>(std::floor(Y0))), IY1 = std::min(Side - 1, static_cast<int>(std::ceil(Y1)));
			for (int Half = 0; Half < 2; ++Half)
			{
				const V3 A = P[0], B = P[Half == 0 ? 1 : 2], C = P[Half == 0 ? 2 : 3];
				const float Area = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
				if (std::fabs(Area) < 1e-6f)
				{
					continue;
				}
				for (int Y = IY0; Y <= IY1; ++Y)
				{
					for (int X = IX0; X <= IX1; ++X)
					{
						const float PX = X + 0.5f, PY = Y + 0.5f;
						const float U = ((PX - A.X) * (C.Y - A.Y) - (PY - A.Y) * (C.X - A.X)) / Area, W = ((B.X - A.X) * (PY - A.Y) - (B.Y - A.Y) * (PX - A.X)) / Area;
						if (U < 0.0f || W < 0.0f || U + W > 1.0f)
						{
							continue;
						}
						const float Z = A.Z + U * (B.Z - A.Z) + W * (C.Z - A.Z);
						const size_t At = static_cast<size_t>(Y) * Side + X;
						if (Z <= Depth[At])
						{
							continue;
						}
						Depth[At] = Z;
						float K = 1.0f;
						if (Speckle > 0.0f)
						{
							// (scorched and stained, in patches that turn with it)
							const float S = Half == 0 ? U : U + W, T = Half == 0 ? W + U : W;
							K = 1.0f - Speckle * Patch(S * 7.0f, T * 5.0f, Salt);
						}
						Light[At] = { Lit[0] * K, Lit[1] * K, Lit[2] * K };
					}
				}
			}
		}
		static float Hash(int A, int B, uint32_t Salt)
		{
			uint32_t H = Salt ^ (static_cast<uint32_t>(A) * 374761393u) ^ (static_cast<uint32_t>(B) * 668265263u);
			H = (H ^ (H >> 13)) * 1274126177u;
			return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.0f;
		}
		static float Patch(float X, float Y, uint32_t Salt)
		{
			const int IX = static_cast<int>(std::floor(X)), IY = static_cast<int>(std::floor(Y));
			const float U = X - IX, V = Y - IY, SU = U * U * (3 - 2 * U), SV = V * V * (3 - 2 * V);
			const float A = Hash(IX, IY, Salt), B = Hash(IX + 1, IY, Salt), C = Hash(IX, IY + 1, Salt), E = Hash(IX + 1, IY + 1, Salt);
			return (A + (B - A) * SU) * (1 - SV) + (C + (E - C) * SU) * SV;
		}
	};

	/** A box: its middle, its three half sides as ways in the world, how pale it is. */
	struct Box
	{
		V3 Mid, A, B, C;
		float Pale = 0.6f, Speckle = 0.0f;
		uint32_t Salt = 0;
	};
	/** How the world lies on the picture: Per points a metre, the point (0, 0) of the world at (X0, Y0). */
	struct Lens
	{
		float Per, X0, Y0;
		V3 On(const V3& P) const { return { X0 + P.X * Per, Y0 - P.Y * Per, P.Z }; }
	};
	void Draw(Plate& On, const Lens& Eye, const Box& It)
	{
		const std::array<std::array<V3, 3>, 6> Sides = { { { It.A, It.B, It.C }, { It.A * -1.0f, It.C, It.B }, { It.B, It.C, It.A }, { It.B * -1.0f, It.A, It.C }, { It.C, It.A, It.B }, { It.C * -1.0f, It.B, It.A } } };
		for (const auto& S : Sides)
		{
			const V3 N = S[0].Unit();
			if (N.Z <= 0.0f)
			{
				continue; // (its far side)
			}
			std::array<float, 3> Lit{};
			for (size_t K = 0; K < 3; ++K)
			{
				Lit[K] = It.Pale * (Sky + (1.0f - Sky) * std::max(0.0f, N.Dot(Lamps[K])));
			}
			const V3 M = It.Mid + S[0];
			On.Face({ Eye.On(M - S[1] - S[2]), Eye.On(M + S[1] - S[2]), Eye.On(M + S[1] + S[2]), Eye.On(M - S[1] + S[2]) }, Lit, It.Speckle, It.Salt);
		}
	}

	// ---- The burst ---------------------------------------------------------------------------------------------------

	constexpr float Across = 112.0f, Under = 18.0f; // metres the picture shows across and up, and how much of it lies under the deck
	constexpr float Whole = 7.5f;                   // seconds
	/** When picture I of N opens: they are closer together while all is fast (Battle::DebrisPicture in the kit is this backwards). */
	float Opens(float I, int N)
	{
		const float S = I / static_cast<float>(N);
		return Whole * (0.24f * S + 0.76f * S * S);
	}

	/** A fragment's flight, worked out once in steps. */
	struct Fragment
	{
		V3 A, B, C, Axis; // its half sides at the start, and what it turns about
		float Spin = 0.0f, Pale = 0.5f, Ends = 99.0f;
		std::vector<V3> Way; // (every Step seconds)
	};
	constexpr float Step = 0.01f;
	V3 At(const Fragment& F, float T)
	{
		const float K = std::clamp(T / Step, 0.0f, static_cast<float>(F.Way.size() - 1) - 0.001f);
		const size_t I = static_cast<size_t>(K);
		return F.Way[I] + (F.Way[I + 1] - F.Way[I]) * (K - static_cast<float>(I));
	}

	int Burst(const char* Out, int Side, int N, uint64_t Seed)
	{
		Dice D(Seed);
		const V3 Wind{ 2.2f, 0.0f, 0.0f };
		// the jets: where a hull gives way it gives way in a few places
		struct Jet
		{
			V3 Way;
			float Wide, Fast, Share;
		};
		std::vector<Jet> Jets;
		float Shares = 0.0f;
		for (int K = 0; K < 8; ++K)
		{
			const float Lean = 1.18f * std::pow(D.U(), 0.75f), Round = 2.0f * Pi * (static_cast<float>(K) + D.U(0.1f, 0.9f)) / 8.0f;
			Jet J{ V3{ std::sin(Lean) * std::cos(Round), std::cos(Lean), std::sin(Lean) * std::sin(Round) }, D.U(0.07f, 0.17f), D.U(0.75f, 1.25f), D.U(0.4f, 1.0f) };
			Jets.push_back(J);
			Shares += J.Share;
		}
		auto Thrown = [&](float& Fast) -> V3
		{
			if (D.U() < 0.74f)
			{
				float Pick = D.U() * Shares;
				size_t K = 0;
				while (K + 1 < Jets.size() && Pick > Jets[K].Share)
				{
					Pick -= Jets[K++].Share;
				}
				Fast = Jets[K].Fast;
				return (Jets[K].Way + D.Ball() * Jets[K].Wide).Unit();
			}
			Fast = D.U(0.5f, 1.0f);
			const float Lean = 1.45f * std::sqrt(D.U()), Round = 2.0f * Pi * D.U();
			return V3{ std::sin(Lean) * std::cos(Round), std::cos(Lean), std::sin(Lean) * std::sin(Round) };
		};
		auto Fly = [&](Fragment& F, const V3& From, const V3& Speed, float Sinks)
		{
			V3 P = From, V = Speed;
			const int Steps = static_cast<int>(std::ceil(Whole / Step)) + 40;
			F.Way.reserve(static_cast<size_t>(Steps));
			// (it comes back on a deck some 24 m wide and falls past it on either side)
			const bool bPast = D.U() < 0.55f;
			for (int I = 0; I < Steps; ++I)
			{
				F.Way.push_back(P);
				if (F.Ends > 90.0f && static_cast<float>(I) * Step > 0.25f && P.Y < (bPast ? -Under - 4.0f : 0.0f))
				{
					F.Ends = static_cast<float>(I) * Step;
				}
				const V3 Air = V - Wind;
				const float Quick = Air.Long();
				const float Slows = 9.8f * Quick / (Sinks * Sinks); // (the air's drag, by the square of its speed)
				V = Wind + Air * std::exp(-Slows * Step);
				V.Y -= 9.8f * Step;
				P = P + V * Step;
			}
		};
		std::vector<Fragment> All;
		const int Small = 6400, Middling = 230, Planks = 50, Hot = 27;
		for (int I = 0; I < Small + Middling + Planks; ++I)
		{
			Fragment F;
			float Fast = 1.0f;
			const V3 Way = Thrown(Fast);
			const V3 Long = D.Ball().Unit(), Wide = Long.Cross(D.Ball()).Unit(), Thick = Long.Cross(Wide);
			float L, W, T, Sinks, Speed;
			if (I < Small)
			{
				L = 0.135f * std::pow(1.0f - D.U() * 0.997f, -1.0f / 2.6f); // (the great many are small)
				W = L * D.U(0.25f, 0.9f);
				T = L * 0.12f;
				Sinks = D.U(6.5f, 11.5f) + 7.0f * std::sqrt(L);
				Speed = 24.0f + 96.0f * D.U() * D.U();
				F.Pale = D.U(0.25f, 0.8f);
			}
			else if (I < Small + Middling)
			{
				L = 0.5f + 1.0f * D.U() * D.U();
				W = L * D.U(0.35f, 0.9f);
				T = L * 0.08f;
				Sinks = D.U(17.0f, 30.0f);
				Speed = D.U(22.0f, 62.0f);
				F.Pale = D.U(0.2f, 0.75f);
			}
			else
			{
				L = D.U(1.2f, 3.2f);
				W = D.U(0.14f, 0.28f);
				T = 0.08f;
				Sinks = D.U(17.0f, 26.0f);
				Speed = D.U(20.0f, 50.0f);
				F.Pale = D.U(0.35f, 0.9f);
			}
			F.A = Long * (0.5f * L);
			F.B = Wide * (0.5f * W);
			F.C = Thick * (0.5f * T);
			F.Axis = D.Ball().Unit();
			F.Spin = D.U(4.0f, 16.0f) / std::sqrt(std::max(L, 0.3f)) * (D.U() < 0.5f ? -1.0f : 1.0f);
			Fly(F, V3{ D.Bell() * 1.6f, D.U(0.0f, 1.0f), D.Bell() * 1.6f }, Way * (Speed * Fast), Sinks);
			All.push_back(std::move(F));
		}
		// The hot ones' smoke, and the dust: a great many specks, each a soft ball that spreads as it ages.
		struct Speck
		{
			V3 From, Goes;
			float Born, Mass, Wide, Pale, Lasts, Grows;
			std::array<float, 4> Stir;
		};
		std::vector<Speck> Specks;
		for (int K = 0; K < Hot; ++K)
		{
			Fragment F;
			float Fast = 1.0f;
			V3 Way = Thrown(Fast);
			Way.Z *= 0.55f;
			Way = Way.Unit();
			const float Speed = std::min(52.0f, D.U(24.0f, 52.0f) * Fast), Sinks = D.U(26.0f, 44.0f), Dies = D.U(0.35f, 0.95f), Girth = 0.5f + 0.8f * D.U() * D.U(), Strong = D.U(0.35f, 1.1f) * Girth * Girth;
			F.Pale = 0.3f;
			F.A = V3{ 0.5f, 0.0f, 0.0f }, F.B = V3{ 0.0f, 0.3f, 0.0f }, F.C = V3{ 0.0f, 0.0f, 0.15f };
			F.Axis = D.Ball().Unit();
			F.Spin = D.U(5.0f, 12.0f);
			Fly(F, V3{ D.Bell(), 0.5f, D.Bell() }, Way * Speed, Sinks);
			const int Many = 5200;
			const float Beat = D.U(2.5f, 5.5f), Off = D.U(0.0f, 6.0f);
			for (int I = 0; I < Many; ++I)
			{
				Speck S;
				S.Born = -Dies * std::log(1.0f - 0.94f * D.U());
				if (S.Born > F.Ends - 0.03f || S.Born > 2.6f)
				{
					continue;
				}
				// (it smokes in gasps)
				if (D.U() > 0.72f + 0.10f * std::sin(Beat * 2.3f * S.Born + Off) + (0.08f + 0.14f * S.Born) * std::sin(Beat * 1.37f * S.Born + 2.0f * Off + 2.1f * std::sin(1.9f * Beat * S.Born)))
				{
					continue;
				}
				const V3 Is = At(F, S.Born), Then = At(F, S.Born + 0.02f);
				S.From = Is + D.Ball() * 0.16f;
				S.Goes = (Then - Is) * (50.0f * 0.10f) + D.Ball() * (1.5f * Girth);
				S.Mass = 0.034f * Strong * std::exp(-0.6f * S.Born);
				S.Wide = D.U(0.18f, 0.40f) * Girth;
				S.Grows = 0.58f * std::sqrt(Girth);
				S.Pale = 0.58f;
				S.Lasts = D.U(2.4f, 7.2f);
				S.Stir = { D.U(0.0f, 6.28f), D.U(0.0f, 6.28f), D.U(0.6f, 1.4f), D.U(0.6f, 1.4f) };
				Specks.push_back(S);
			}
			All.push_back(std::move(F));
		}
		for (int I = 0; I < 42000; ++I)
		{
			Speck S;
			float Fast = 1.0f;
			const V3 Way = Thrown(Fast);
			S.Born = D.U(0.0f, 0.12f);
			S.From = V3{ D.Bell() * 2.2f, D.U(0.0f, 1.0f), D.Bell() * 2.2f };
			S.Goes = Way * (Fast * 88.0f * std::pow(D.U(), 0.9f));
			S.Mass = 0.0105f;
			S.Wide = D.U(0.25f, 0.6f);
			S.Grows = 0.36f;
			S.Pale = 0.74f;
			S.Lasts = D.U(1.2f, 6.5f);
			S.Stir = { D.U(0.0f, 6.28f), D.U(0.0f, 6.28f), D.U(0.6f, 1.4f), D.U(0.6f, 1.4f) };
			Specks.push_back(S);
		}

		// The air, in cells of half a metre: how thick the smoke stands and how pale it is.
		constexpr float Cell = 0.5f;
		constexpr int NX = static_cast<int>(Across / Cell), NY = NX, NZ = 112;
		std::vector<float> Film(static_cast<size_t>(N) * Side * Side * 4, 0.0f);
		const int Fine = 2 * Side, Shutter = 14;
		const Lens Eye{ static_cast<float>(Fine) / Across, 0.5f * Fine, Fine * (1.0f - Under / Across) };
#pragma omp parallel for schedule(dynamic, 1)
		for (int I = 0; I < N; ++I)
		{
			const float T0 = Opens(static_cast<float>(I), N), T1 = Opens(static_cast<float>(I + 1), N), Tm = 0.5f * (T0 + T1);
			const size_t Cells = static_cast<size_t>(NX) * NY * NZ;
			std::vector<float> Thick(Cells, 0.0f), Pale(Cells, 0.0f);
			const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * NX + X) * NZ + Z; };
			for (const Speck& S : Specks)
			{
				const float Age = Tm - S.Born;
				if (Age <= 0.0f || Age >= S.Lasts)
				{
					continue;
				}
				const float Slows = S.Goes.Long() > 12.0f ? 4.6f : 2.6f;
				V3 P = S.From + S.Goes * ((1.0f - std::exp(-Slows * Age)) / Slows) + Wind * (Age - (1.0f - std::exp(-1.5f * Age)) / 1.5f);
				P.Y += 0.5f * Age;
				// (eddies: neighbours go the same way, so the smoke curls and does not just spread)
				const float E = 0.55f * std::min(1.0f, 1.6f * Age) + 0.45f * Age;
				const V3 Own = P;
				P = Own + Eddy(Own * (1.0f / 9.0f) + V3{ 3.1f, 0.10f * Tm, 7.7f }) * (1.5f * E) + Eddy(Own * (1.0f / 3.6f) + V3{ 11.3f, 0.22f * Tm, 1.9f }) * (0.5f * E) + Eddy(Own * (1.0f / 1.5f) + V3{ 5.7f, 0.4f * Tm, 23.1f }) * (0.34f * E);
				P = P + V3{ std::cos(S.Stir[0]) * S.Stir[2], std::sin(S.Stir[0]) * S.Stir[2], std::cos(S.Stir[1]) * S.Stir[3] } * (0.34f * std::sqrt(Age));
				const float Wide = S.Wide + S.Grows * std::sqrt(Age);
				const float Left = Age / S.Lasts, Keeps = 1.0f - Left * Left * (3.0f - 2.0f * Left);
				const float Mass = S.Mass * Keeps / (Wide * Wide * Wide);
				const float FX = (P.X + 0.5f * Across) / Cell, FY = (P.Y + Under) / Cell, FZ = P.Z / Cell + 0.5f * NZ, R = 2.2f * Wide / Cell, K = 0.5f * Cell * Cell / (Wide * Wide);
				for (int Y = std::max(0, static_cast<int>(FY - R)); Y <= std::min(NY - 1, static_cast<int>(FY + R)); ++Y)
				{
					for (int X = std::max(0, static_cast<int>(FX - R)); X <= std::min(NX - 1, static_cast<int>(FX + R)); ++X)
					{
						const float Flat = (Y + 0.5f - FY) * (Y + 0.5f - FY) + (X + 0.5f - FX) * (X + 0.5f - FX);
						for (int Z = std::max(0, static_cast<int>(FZ - R)); Z <= std::min(NZ - 1, static_cast<int>(FZ + R)); ++Z)
						{
							const float M = Mass * std::exp(-K * (Flat + (Z + 0.5f - FZ) * (Z + 0.5f - FZ)));
							Thick[Of(X, Y, Z)] += M;
							Pale[Of(X, Y, Z)] += M * S.Pale;
						}
					}
				}
			}
			// (and torn: what the specks lay is as smooth as they are, and smoke is ragged down to the smallest eddy)
			const float Torn = std::min(1.0f, 0.25f + 0.6f * Tm);
			for (int Y = 0; Y < NY; ++Y)
			{
				for (int X = 0; X < NX; ++X)
				{
					for (int Z = 0; Z < NZ; ++Z)
					{
						const size_t C = Of(X, Y, Z);
						if (Thick[C] > 1e-5f)
						{
							const V3 At{ X * Cell - Wind.X * Tm, Y * Cell - 0.8f * Tm, Z * Cell };
							const float K = std::clamp(1.0f + Torn * (1.15f * Hills(At * (1.0f / 2.7f), 7) + 0.95f * Hills(At * (1.0f / 1.25f) + V3{ 0.0f, 0.0f, 0.35f * Tm }, 8)), 0.06f, 2.6f);
							Thick[C] *= K;
							Pale[C] *= K;
						}
					}
				}
			}
			// how much of each lamp gets through to each cell, along the cells' own lines
			std::array<std::vector<float>, 3> Through;
			for (auto& Th : Through)
			{
				Th.assign(Cells, 1.0f);
			}
			constexpr float Dense = 1.35f * Cell;
			for (int Z = 0; Z < NZ; ++Z)
			{
				for (int Y = 0; Y < NY; ++Y)
				{
					float Sum = 0.0f;
					for (int X = NX - 1; X >= 0; --X)
					{
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
						Through[0][Of(X, Y, Z)] = std::exp(-Sum);
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
					}
					Sum = 0.0f;
					for (int X = 0; X < NX; ++X)
					{
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
						Through[2][Of(X, Y, Z)] = std::exp(-Sum);
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
					}
				}
				for (int X = 0; X < NX; ++X)
				{
					float Sum = 0.0f;
					for (int Y = NY - 1; Y >= 0; --Y)
					{
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
						Through[1][Of(X, Y, Z)] = std::exp(-Sum);
						Sum += 0.5f * Dense * Thick[Of(X, Y, Z)];
					}
				}
			}
			// what the smoke in front of each depth shows and hides, from the eye inward
			std::vector<std::array<float, 4>> Front(static_cast<size_t>(NX) * NY * (NZ + 1), { 0.0f, 0.0f, 0.0f, 1.0f });
			const auto Fr = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * NX + X) * (NZ + 1) + Z; }; // (Z cells passed)
			for (int Y = 0; Y < NY; ++Y)
			{
				for (int X = 0; X < NX; ++X)
				{
					std::array<float, 4> Run = { 0.0f, 0.0f, 0.0f, 1.0f };
					for (int Z = 0; Z < NZ; ++Z)
					{
						const size_t C = Of(X, Y, NZ - 1 - Z);
						const float Hides = 1.0f - std::exp(-Dense * Thick[C]);
						if (Hides > 0.0f)
						{
							const float Own = Pale[C] / std::max(Thick[C], 1e-9f);
							for (size_t L = 0; L < 3; ++L)
							{
								Run[L] += Run[3] * Hides * Own * (Sky + (1.0f - Sky) * Through[L][C]);
							}
							Run[3] *= 1.0f - Hides;
						}
						Front[Fr(X, Y, Z + 1)] = Run;
					}
				}
			}
			const auto Seen = [&](float PX, float PY, float Z) -> std::array<float, 4>
			{
				const float CX = std::clamp(PX * NX / Fine - 0.5f, 0.0f, NX - 1.001f), CY = std::clamp((Fine - PY) * NY / Fine - 0.5f, 0.0f, NY - 1.001f);
				const int IX = static_cast<int>(CX), IY = static_cast<int>(CY), IZ = std::clamp(static_cast<int>(0.5f * NZ - Z / Cell), 0, NZ);
				const float U = CX - IX, V = CY - IY;
				std::array<float, 4> S{};
				const auto &A = Front[Fr(IX, IY, IZ)], &B = Front[Fr(IX + 1, IY, IZ)], &C = Front[Fr(IX, IY + 1, IZ)], &E = Front[Fr(IX + 1, IY + 1, IZ)];
				for (size_t L = 0; L < 4; ++L)
				{
					S[L] = (A[L] * (1 - U) + B[L] * U) * (1 - V) + (C[L] * (1 - U) + E[L] * U) * V;
				}
				return S;
			};
			std::vector<std::array<float, 4>> Sum(static_cast<size_t>(Fine) * Fine, { 0.0f, 0.0f, 0.0f, 0.0f });
			Plate One(Fine);
			Dice Jit(Seed * 977u + static_cast<uint64_t>(I));
			for (int Sh = 0; Sh < Shutter; ++Sh)
			{
				One.Clear();
				const float T = T0 + (T1 - T0) * (static_cast<float>(Sh) + 0.5f) / Shutter;
				const Lens Now{ Eye.Per, Eye.X0 + Jit.U(-0.5f, 0.5f), Eye.Y0 + Jit.U(-0.5f, 0.5f) };
				for (const Fragment& F : All)
				{
					if (T > F.Ends)
					{
						continue;
					}
					const float Turn = F.Spin * T;
					Box B{ At(F, T), Turned(F.A, F.Axis, Turn), Turned(F.B, F.Axis, Turn), Turned(F.C, F.Axis, Turn), F.Pale, 0.0f, 0 };
					Draw(One, Now, B);
				}
				for (int Y = 0; Y < Fine; ++Y)
				{
					for (int X = 0; X < Fine; ++X)
					{
						const size_t P = static_cast<size_t>(Y) * Fine + X;
						const bool bSolid = One.Depth[P] > -1.0e8f;
						const std::array<float, 4> S = Seen(X + 0.5f, Y + 0.5f, bSolid ? One.Depth[P] : -1.0e4f);
						for (size_t L = 0; L < 3; ++L)
						{
							Sum[P][L] += S[L] + (bSolid ? S[3] * One.Light[P][L] : 0.0f);
						}
						Sum[P][3] += bSolid ? 1.0f : 1.0f - S[3];
					}
				}
			}
			float* Is = Film.data() + static_cast<size_t>(I) * Side * Side * 4;
			for (int Y = 0; Y < Side; ++Y)
			{
				for (int X = 0; X < Side; ++X)
				{
					std::array<float, 4> S{};
					for (int K = 0; K < 4; ++K)
					{
						const auto& Q = Sum[static_cast<size_t>(2 * Y + K / 2) * Fine + 2 * X + K % 2];
						for (size_t L = 0; L < 4; ++L)
						{
							S[L] += Q[L] * 0.25f / Shutter;
						}
					}
					float* P = Is + (static_cast<size_t>(Y) * Side + X) * 4;
					for (size_t L = 0; L < 3; ++L)
					{
						P[L] = S[L]; // (as the smoke and the pieces add up: sheet.py divides it by what they hide)
					}
					P[3] = S[3];
				}
			}
		}
		FILE* F = std::fopen(Out, "wb");
		if (!F || std::fwrite(Film.data(), sizeof(float), Film.size(), F) != Film.size())
		{
			return 1;
		}
		std::fclose(F);
		std::printf("%zu fragments, %zu specks, %d pictures\n", All.size(), Specks.size(), N);
		return 0;
	}

	// ---- One great piece, turning over ----------------------------------------------------------------------------------

	int Piece(const char* Out, int Side, int N, int Which)
	{
		Dice D(static_cast<uint64_t>(Which) * 7919u + 11u);
		std::vector<Box> Parts;
		const auto Add = [&](const V3& Mid, const V3& A, const V3& B, const V3& C, float Pale, float Speckle) { Parts.push_back({ Mid, A, B, C, Pale, Speckle, static_cast<uint32_t>(D.Next()) }); };
		const V3 X{ 1.0f, 0.0f, 0.0f }, Y{ 0.0f, 1.0f, 0.0f }, Z{ 0.0f, 0.0f, 1.0f };
		if (Which == 0)
		{
			// a sheet of flight deck: planks side by side on steel beams, broken off where each broke, some gone, warped
			const int Planks = 13;
			for (int K = 0; K < Planks; ++K)
			{
				const float V = (K - 0.5f * (Planks - 1)) * 0.085f, Warp = 0.10f * V * V * 3.0f;
				const float L0 = -0.72f + 0.34f * D.U() * D.U() + 0.12f * std::sin(K * 0.7f), L1 = 0.74f - 0.42f * D.U() * D.U() - 0.10f * std::sin(K * 0.5f + 1.0f);
				if (K == 2 || K == 9)
				{
					Add(V3{ 0.5f * (L0 - 0.1f), V, Warp }, X * (0.5f * std::fabs(L0 + 0.1f)), Y * 0.038f, Z * 0.022f, D.U(0.5f, 0.7f), 0.6f);
					continue;
				}
				const V3 Along = Turned(Turned(X, Z, 0.018f * D.Bell()), Y, 0.03f * D.Bell());
				Add(V3{ 0.5f * (L0 + L1), V, Warp + 0.012f * D.Bell() }, Along * (0.5f * (L1 - L0)), Y * 0.042f, Z * 0.022f, D.U(0.62f, 0.95f), 0.65f);
			}
			for (const float At_ : { -0.40f, 0.05f, 0.44f })
			{
				Add(V3{ At_, 0.03f * D.Bell(), -0.07f }, Y * D.U(0.46f, 0.66f), X * 0.03f, Z * 0.05f, 0.42f, 0.4f);
			}
		}
		else if (Which == 1)
		{
			// a plate of her side bent over on itself, in strips along the bend, its ribs still on it
			const int Strips = 34;
			V3 P{ -0.62f, 0.0f, -0.10f };
			float A = 0.42f;
			for (int K = 0; K < Strips; ++K)
			{
				const V3 Goes{ std::cos(A), 0.0f, std::sin(A) }, Up_ = V3{ -std::sin(A), 0.0f, std::cos(A) };
				const float S = static_cast<float>(K) / Strips, Wide = 0.50f - 0.09f * std::sin(9.0f * S + 1.0f) - 0.10f * std::fabs(2.0f * S - 1.0f) + 0.012f * D.Bell(), Off = 0.07f * std::sin(7.0f * S);
				Add(P + Goes * 0.021f + Y * Off, Goes * 0.024f, Y * Wide, Up_ * 0.010f, 0.66f, 0.12f);
				if (K % 8 == 3)
				{
					Add(P + Goes * 0.05f - Up_ * 0.05f + Y * Off, Y * (0.92f * Wide), Goes * 0.012f, Up_ * 0.045f, 0.46f, 0.3f);
				}
				P = P + Goes * 0.042f;
				A -= K > 11 && K < 24 ? 0.115f : 0.02f;
			}
		}
		else if (Which == 2)
		{
			// a length of catwalk: its grating, its struts and what is left of the rails
			for (int K = 0; K < 9; ++K)
			{
				const float U = -0.72f + 0.18f * K;
				Add(V3{ U, 0.0f, 0.05f * U * U }, X * 0.075f, Y * (0.17f + 0.02f * D.Bell()), Z * 0.012f, 0.6f, 0.4f);
			}
			for (const float V : { -0.18f, 0.18f })
			{
				Add(V3{ 0.0f, V, 0.0f }, X * 0.80f, Y * 0.016f, Z * 0.028f, 0.55f, 0.2f);
			}
			for (int K = 0; K < 6; ++K)
			{
				const float U = -0.66f + 0.25f * K;
				const V3 Post = Turned(Z, X, 0.35f * D.Bell());
				Add(V3{ U, 0.18f, 0.0f } + Post * 0.17f, Post * 0.17f, X * 0.010f, Y * 0.010f, 0.6f, 0.0f);
			}
			Add(V3{ -0.12f, 0.17f, 0.33f }, Turned(X, Y, 0.12f) * 0.56f, Y * 0.010f, Z * 0.010f, 0.6f, 0.0f);
			Add(V3{ -0.20f, 0.19f, 0.18f }, Turned(X, Y, -0.08f) * 0.44f, Y * 0.009f, Z * 0.009f, 0.6f, 0.0f);
		}
		else
		{
			// timbers and a beam that tore out together, splintered, every which way
			for (int K = 0; K < 10; ++K)
			{
				const V3 Along = Turned(Turned(X, Z, 0.42f * D.Bell()), Y, 0.38f * D.Bell());
				const V3 Wide = Along.Cross(D.Ball()).Unit(), Thick = Along.Cross(Wide);
				Add(V3{ 0.16f * D.Bell(), 0.13f * D.Bell(), 0.12f * D.Bell() }, Along * D.U(0.28f, 0.70f), Wide * D.U(0.03f, 0.06f), Thick * 0.024f, D.U(0.5f, 0.95f), 0.6f);
			}
			Add(V3{ 0.0f, 0.0f, 0.0f }, Turned(X, Z, 0.3f) * 0.78f, Turned(Y, Z, 0.3f) * 0.05f, Z * 0.06f, 0.36f, 0.3f);
		}
		// (it wheels over about a leaning axis, so the light comes and goes on it; a whole turn, and the last picture runs on
		// into the first)
		const V3 Axis = V3{ 0.35f, 0.82f, 0.30f }.Unit(), Second = V3{ 0.9f, -0.2f, 0.3f }.Unit();
		std::vector<float> Film(static_cast<size_t>(N) * Side * Side * 4, 0.0f);
		const int Fine = 4 * Side, Shutter = 8;
#pragma omp parallel for schedule(dynamic, 1)
		for (int I = 0; I < N; ++I)
		{
			std::vector<std::array<float, 4>> Sum(static_cast<size_t>(Side) * Side, { 0.0f, 0.0f, 0.0f, 0.0f });
			Plate One(Fine);
			for (int Sh = 0; Sh < Shutter; ++Sh)
			{
				One.Clear();
				const float Turn = 2.0f * Pi * (static_cast<float>(I) + (static_cast<float>(Sh) + 0.5f) / Shutter) / static_cast<float>(N);
				const float Rock = 0.5f * std::sin(Turn);
				const Lens Eye{ 0.5f * Fine / 1.04f, 0.5f * Fine, 0.5f * Fine };
				for (Box B : Parts)
				{
					for (V3* Q : { &B.Mid, &B.A, &B.B, &B.C })
					{
						*Q = Turned(Turned(*Q, Second, Rock), Axis, Turn);
					}
					Draw(One, Eye, B);
				}
				for (int PY = 0; PY < Fine; ++PY)
				{
					for (int PX = 0; PX < Fine; ++PX)
					{
						const size_t P = static_cast<size_t>(PY) * Fine + PX;
						if (One.Depth[P] > -1.0e8f)
						{
							auto& S = Sum[static_cast<size_t>(PY / 4) * Side + PX / 4];
							for (size_t L = 0; L < 3; ++L)
							{
								S[L] += One.Light[P][L] / (16.0f * Shutter);
							}
							S[3] += 1.0f / (16.0f * Shutter);
						}
					}
				}
			}
			std::memcpy(Film.data() + static_cast<size_t>(I) * Side * Side * 4, Sum.data(), Sum.size() * sizeof(Sum[0]));
		}
		FILE* F = std::fopen(Out, "wb");
		if (!F || std::fwrite(Film.data(), sizeof(float), Film.size(), F) != Film.size())
		{
			return 1;
		}
		std::fclose(F);
		return 0;
	}
}

int main(int Count, char** Words)
{
	if (Count != 6)
	{
		std::fprintf(stderr, "debris burst|piece <out.raw> <side> <pictures> <dice or which>\n");
		return 2;
	}
	const int Side = std::atoi(Words[3]), N = std::atoi(Words[4]);
	const bool bBurst = std::string(Words[1]) == "burst";
	return bBurst ? Burst(Words[2], Side, N, static_cast<uint64_t>(std::atoll(Words[5]))) : Piece(Words[2], Side, N, std::atoi(Words[5]));
}
