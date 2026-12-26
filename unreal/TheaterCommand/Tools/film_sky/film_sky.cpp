// The film sky's clouds (Release 2, row `filmsky`): a whole sky of real-looking clouds worked out here once, off the
// Mac, and kept as a picture that M_LandFilmSky lays on a dome round the battlefield. The land battles' clouds were
// the air battles' puffs, made to be flown past; from the ground they are hard-edged lumps of one kind (the Mac, 24
// December 2026). A photographed sky behind the set is how a film does it too.
//
// Each cloud is a pile of balls over a flat base, broken up by billows of five sizes (560 m down to 19 m), with some of
// its sides torn to wisps. A ray for each dot of the picture is walked through them; at each step the light that comes
// from the sun through the cloud (scattered up to four times) and the light of the sky are added up apart, so the game
// can colour both by the day. High thin streaks of ice cloud lie behind.
//
// Usage: film_sky <out.raw> <wide> <high> <kind> <sun's height, degrees> <seed> [yaw pitch fov]
//   kind: 0 a fair day's small clouds, 1 towering summer clouds, 2 a closed grey deck, 3 a dry land's sky (high thin
//   streaks, and a few low clouds far off).
//   Four floats a dot: the sun's share, the sky's share, how far off (metres), how much cloud (0 to 1).
//   A dome: across, the way round from the sun, clockwise from above; down, from overhead to the horizon, the height
//   45 q + 45 q^2 degrees at q of the way up, so most of the picture is spent on the low sky a camera looks at.
//   With yaw, pitch and fov: a camera's view instead, for looking at.
// Tools/film_sky/make.sh makes the game's five and packs them.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace
{
	struct Vec
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
	};
	Vec operator+(const Vec& A, const Vec& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	Vec operator*(const Vec& A, float S) { return { A.X * S, A.Y * S, A.Z * S }; }
	float Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	float Clamp(float V, float Low = 0.0f, float High = 1.0f) { return V < Low ? Low : V > High ? High : V; }
	float Mix(float A, float B, float T) { return A + (B - A) * T; }
	float Step(float A, float B, float V)
	{
		const float T = Clamp((V - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	constexpr float Rad = 0.01745329f;

	void Parallel(int Count, const std::function<void(int)>& Do)
	{
		std::atomic<int> Next{ 0 };
		std::vector<std::thread> Hands;
		const unsigned Cores = std::max(1u, std::thread::hardware_concurrency());
		for (unsigned H = 0; H < Cores; ++H)
		{
			Hands.emplace_back([&]() { for (int K = Next++; K < Count; K = Next++) Do(K); });
		}
		for (std::thread& H : Hands) H.join();
	}

	struct Dice
	{
		uint64_t S;
		double U()
		{
			S = S * 6364136223846793005ull + 1442695040888963407ull;
			return static_cast<double>(S >> 11) / 9007199254740992.0;
		}
		double R(double A, double B) { return A + (B - A) * U(); }
	};

	/** 0 to 1 by place. */
	float Share(int A, int B, int C, uint32_t Salt)
	{
		uint32_t H = static_cast<uint32_t>(A) * 374761393u + static_cast<uint32_t>(B) * 668265263u + static_cast<uint32_t>(C) * 2147483647u + Salt * 1274126177u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H ^= H >> 16;
		H *= 2654435769u;
		H ^= H >> 15;
		return static_cast<float>(H & 0xffffffu) / 16777216.0f;
	}

	/** A block of numbers that repeats in every direction, read between its points. */
	constexpr int Side = 128;
	struct Block
	{
		std::vector<float> D = std::vector<float>(static_cast<size_t>(Side) * Side * Side);
		float& Put(int I, int J, int K) { return D[static_cast<size_t>((K * Side + J) * Side + I)]; }
		float At(float X, float Y, float Z) const
		{
			X = (X - std::floor(X)) * Side;
			Y = (Y - std::floor(Y)) * Side;
			Z = (Z - std::floor(Z)) * Side;
			const int I = static_cast<int>(X) & (Side - 1), J = static_cast<int>(Y) & (Side - 1), K = static_cast<int>(Z) & (Side - 1);
			const int I1 = (I + 1) & (Side - 1), J1 = (J + 1) & (Side - 1), K1 = (K + 1) & (Side - 1);
			const float Fx = X - std::floor(X), Fy = Y - std::floor(Y), Fz = Z - std::floor(Z);
			const float* P = D.data();
			const auto G = [P](int A, int B, int C) { return P[(C * Side + B) * Side + A]; };
			return Mix(Mix(Mix(G(I, J, K), G(I1, J, K), Fx), Mix(G(I, J1, K), G(I1, J1, K), Fx), Fy), Mix(Mix(G(I, J, K1), G(I1, J, K1), Fx), Mix(G(I, J1, K1), G(I1, J1, K1), Fx), Fy), Fz);
		}
	};
	/** Knobs: a round head about each of 8 x 8 x 8 scattered points. Smoke: five sizes of soft noise. */
	Block Knobs, Smoke;

	void MakeBlocks()
	{
		constexpr int Cells = 8;
		Parallel(Side, [](int K) {
			for (int J = 0; J < Side; ++J)
			{
				for (int I = 0; I < Side; ++I)
				{
					const float X = (static_cast<float>(I) + 0.5f) * Cells / Side, Y = (static_cast<float>(J) + 0.5f) * Cells / Side, Z = (static_cast<float>(K) + 0.5f) * Cells / Side;
					const int Cx = static_cast<int>(X), Cy = static_cast<int>(Y), Cz = static_cast<int>(Z);
					float Best = 9.0f;
					for (int C = -1; C <= 1; ++C)
						for (int B = -1; B <= 1; ++B)
							for (int A = -1; A <= 1; ++A)
							{
								const int P = (Cx + A + Cells) % Cells, Q = (Cy + B + Cells) % Cells, R = (Cz + C + Cells) % Cells;
								const float Dx = static_cast<float>(Cx + A) + 0.15f + 0.7f * Share(P, Q, R, 1) - X, Dy = static_cast<float>(Cy + B) + 0.15f + 0.7f * Share(P, Q, R, 2) - Y,
									Dz = static_cast<float>(Cz + C) + 0.15f + 0.7f * Share(P, Q, R, 3) - Z;
								Best = std::min(Best, Dx * Dx + Dy * Dy + Dz * Dz);
							}
					Knobs.Put(I, J, K) = std::sqrt(std::max(0.0f, 1.0f - Best));
					float Sum = 0.0f, Weight = 0.5f;
					int Of = 4;
					for (uint32_t Octave = 0; Octave < 5; ++Octave, Of *= 2, Weight *= 0.5f)
					{
						const float U = (static_cast<float>(I) + 0.5f) * static_cast<float>(Of) / Side, V = (static_cast<float>(J) + 0.5f) * static_cast<float>(Of) / Side,
							W = (static_cast<float>(K) + 0.5f) * static_cast<float>(Of) / Side;
						const int A = static_cast<int>(U), B = static_cast<int>(V), C = static_cast<int>(W);
						const float Fu = Step(0.0f, 1.0f, U - static_cast<float>(A)), Fv = Step(0.0f, 1.0f, V - static_cast<float>(B)), Fw = Step(0.0f, 1.0f, W - static_cast<float>(C));
						const auto G = [&](int Da, int Db, int Dc) { return Share((A + Da) % Of, (B + Db) % Of, (C + Dc) % Of, 50u + Octave); };
						Sum += Weight * Mix(Mix(Mix(G(0, 0, 0), G(1, 0, 0), Fu), Mix(G(0, 1, 0), G(1, 1, 0), Fu), Fv), Mix(Mix(G(0, 0, 1), G(1, 0, 1), Fu), Mix(G(0, 1, 1), G(1, 1, 1), Fu), Fv), Fw);
					}
					Smoke.Put(I, J, K) = Sum / 0.96875f;
				}
			}
		});
	}

	/** Each size of noise turned its own way, so its repeats never line up with another's. */
	Vec Turned(const Vec& P, int Way)
	{
		static const float C[6] = { 1.0f, 0.8f, 0.28f, -0.6f, 0.36f, -0.96f }, S[6] = { 0.0f, 0.6f, 0.96f, 0.8f, -0.9329f, 0.28f };
		const float X = P.X * C[Way] - P.Y * S[Way], Y = P.X * S[Way] + P.Y * C[Way];
		const float W = static_cast<float>(Way);
		return { X + W * 1311.0f, Y * 0.9f + P.Z * 0.4359f, P.Z * 0.9f - Y * 0.4359f + W * 717.0f };
	}
	float KnobsAt(const Vec& P, float Size, int Way)
	{
		const Vec Q = Turned(P, Way) * (1.0f / (8.0f * Size));
		return Knobs.At(Q.X, Q.Y, Q.Z);
	}
	float SmokeAt(const Vec& P, float Size, int Way)
	{
		const Vec Q = Turned(P, Way) * (1.0f / (4.0f * Size));
		return Smoke.At(Q.X, Q.Y, Q.Z);
	}

	// ---- The day's clouds: a square of them that repeats, and how far each point is from the nearest ball's skin.
	constexpr float Square = 36000.0f, Across = 60.0f, Up = 50.0f, Below = 200.0f, FarOut = 500.0f;
	constexpr int Wide = static_cast<int>(Square / Across);
	/** The clouds' flat bases, metres up; the highest top. */
	constexpr float Base = 1000.0f;
	float Top = 0.0f;
	int Layers = 0;
	std::vector<float> Skin;
	/** How small the nearest cloud is, 0 (a big one) to 255 (a scrap). */
	std::vector<uint8_t> Scrap;
	bool bDeck = false, bDry = false;
	float Streaks = 0.0f;
	Vec Sun;

	struct Ball
	{
		float X, Y, Z, R;
		float Small = 0.0f;
	};

	void LayClouds(int Kind, double SunHeight, uint64_t Seed)
	{
		std::vector<Ball> Balls, Clouds;
		Dice D{ Seed };
		bDeck = Kind == 2;
		bDry = Kind == 3;
		Streaks = Kind == 0 ? 0.75f : Kind == 1 ? 0.5f : bDry ? 1.0f : 0.0f;
		const auto Around = [](double A) { A = std::fabs(std::fmod(A, static_cast<double>(Square))); return std::min(A, static_cast<double>(Square) - A); };
		// (none between the eye and the sun, nor where it may stand by the game's day, a little under this picture's sun to
		// well over it: the field below lies in sunshine)
		const auto HidesSun = [&](double X, double Y, double R, double High) {
			for (const double Over : { -4.0, 2.0, 9.0, 17.0, 26.0 })
			{
				const double Way = 1.0 / std::tan((SunHeight + Over) * static_cast<double>(Rad));
				for (double Z = Base; Z <= Base + High + 200.0; Z += 100.0)
				{
					if (std::hypot(Around(X), Around(Y - Z * Way)) < R * 1.15 + 260.0) return true;
				}
			}
			return false;
		};
		const auto Cloud = [&](double X, double Y, double R, double High) {
			if (HidesSun(X, Y, R, High)) return;
			// (over a dry land the few that form stand far off, low over the skyline)
			if (bDry && std::hypot(Around(X), Around(Y)) < 12500.0) return;
			// (a small one is a scrap drawn out along the wind, low and torn; a big one stands as wide as it is long)
			const double Small = 1.0 - static_cast<double>(Step(260.0f, 760.0f, static_cast<float>(R)));
			const double Foot = Base + D.R(-40.0, 40.0), Any = D.R(0.0, 6.283), Along = 0.5 + D.R(-0.35, 0.35), Turn = Small > 0.5 ? Along : Any;
			const double Flat = D.R(0.55, 0.95) * (1.0 - 0.6 * Small), Lean = D.R(0.05, 0.3) * High;
			R *= 1.0 + 0.9 * Small;
			High *= 1.0 - 0.45 * Small;
			const int Heads = static_cast<int>(9.0 + R / 42.0);
			for (int H = 0; H < Heads; ++H)
			{
				const double Way = D.R(0.0, 6.283), Out = std::sqrt(D.U()) * R * 0.85, Px = std::cos(Way) * Out, Py = std::sin(Way) * Out * Flat, Q = Out / R;
				const double Hx = X + Px * std::cos(Turn) - Py * std::sin(Turn), Hy = Y + Px * std::sin(Turn) + Py * std::cos(Turn);
				const double Tall = High * (1.0 - 0.75 * Q * Q) * (H < 2 ? D.R(0.85, 1.05) : D.R(0.25, 0.9));
				const double Round = std::max(48.0, R * D.R(0.13, 0.27) * std::min(1.0, 1100.0 / R));
				double Z = Foot + Round * 0.25;
				for (int N = 0; N < 22 && Z < Foot + Tall; ++N)
				{
					const double Share_ = (Z - Foot) / High, Own = Round * (1.05 - 0.45 * Share_) * D.R(0.75, 1.12);
					Balls.push_back({ static_cast<float>(Hx + D.R(-0.35, 0.35) * Round + Lean * Share_), static_cast<float>(Hy + D.R(-0.35, 0.35) * Round), static_cast<float>(Z), static_cast<float>(Own), static_cast<float>(Small) });
					Z += Own * D.R(0.45, 0.8);
				}
			}
			Clouds.push_back({ static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Foot), static_cast<float>(R) });
			Top = std::max(Top, static_cast<float>(Foot + High * 1.25));
		};
		// (big ones clear of one another, each with some small ones about it)
		const auto Groups = [&](int Count, double Least, double Most, double Low, double High, int Small, double Spread) {
			for (int G = 0; G < Count; ++G)
			{
				double X = 0.0, Y = 0.0;
				for (int Try = 0; Try < 60; ++Try)
				{
					X = D.R(0.0, Square);
					Y = D.R(0.0, Square);
					if (std::none_of(Clouds.begin(), Clouds.end(), [&](const Ball& C) { return std::hypot(Around(C.X - X), Around(C.Y - Y)) < 1.15 * (C.R + Most); })) break;
				}
				const double R = Least * std::pow(Most / Least, D.U());
				Cloud(X, Y, R, R * D.R(Low, High));
				const int Near = static_cast<int>(D.U() * Small);
				for (int K = 0; K < Near; ++K)
				{
					const double Way = D.R(0.0, 6.283), Out = R * D.R(1.2, Spread), Own = R * D.R(0.12, 0.38);
					if (Own > 90.0) Cloud(X + std::cos(Way) * Out, Y + std::sin(Way) * Out, Own, Own * D.R(0.5, 1.0));
				}
			}
		};
		if (Kind == 0)
		{
			Groups(56, 450.0, 1050.0, 0.55, 0.95, 5, 2.3);
			Groups(110, 150.0, 420.0, 0.45, 0.8, 3, 3.0);
		}
		else if (Kind == 1)
		{
			Groups(46, 1100.0, 2300.0, 0.75, 1.25, 7, 2.0);
			Groups(130, 350.0, 900.0, 0.6, 1.0, 4, 2.4);
		}
		else if (bDry)
		{
			Groups(16, 380.0, 900.0, 0.32, 0.55, 4, 2.4);
		}
		else
		{
			Top = Base + 900.0f;
			return;
		}
		Layers = static_cast<int>((Top - Base + Below + 400.0f) / Up) + 2;
		Skin.assign(static_cast<size_t>(Wide) * Wide * static_cast<size_t>(Layers), FarOut);
		Scrap.assign(Skin.size(), 0);
		Parallel(Layers, [&](int K) {
			const float Z = static_cast<float>(K) * Up + Base - Below;
			float* Layer = &Skin[static_cast<size_t>(K) * Wide * Wide];
			uint8_t* Scraps = &Scrap[static_cast<size_t>(K) * Wide * Wide];
			for (const Ball& B : Balls)
			{
				const float Reach = B.R + FarOut, Dz = Z - B.Z, Left = Reach * Reach - Dz * Dz;
				if (Left <= 0.0f) continue;
				const int Span = static_cast<int>(std::sqrt(Left) / Across) + 1, Ci = static_cast<int>(B.X / Across), Cj = static_cast<int>(B.Y / Across);
				for (int J = Cj - Span; J <= Cj + Span; ++J)
				{
					for (int I = Ci - Span; I <= Ci + Span; ++I)
					{
						const float Dx = static_cast<float>(I) * Across - B.X, Dy = static_cast<float>(J) * Across - B.Y;
						const float Off = std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz) - B.R;
						const size_t At = static_cast<size_t>((J % Wide + Wide) % Wide) * Wide + static_cast<size_t>((I % Wide + Wide) % Wide);
						float& Was = Layer[At];
						if (Off < Was) Scraps[At] = static_cast<uint8_t>(255.0f * B.Small);
						// (two balls that meet run into one another over 70 m)
						const float H = Clamp(0.5f + 0.5f * (Was - Off) / 70.0f);
						Was = Mix(Was, Off, H) - 70.0f * H * (1.0f - H);
					}
				}
			}
		});
		std::printf("%zu clouds of %zu balls, the highest top %.0f m\n", Clouds.size(), Balls.size(), static_cast<double>(Top));
	}

	float SkinAt(const Vec& P)
	{
		float X = P.X / Across, Y = P.Y / Across;
		const float Z = (P.Z - Base + Below) / Up;
		X -= std::floor(X / Wide) * Wide;
		Y -= std::floor(Y / Wide) * Wide;
		if (Z < 0.0f || Z >= static_cast<float>(Layers) - 1.01f) return FarOut;
		const int I = static_cast<int>(X) % Wide, J = static_cast<int>(Y) % Wide, K = static_cast<int>(Z), I1 = (I + 1) % Wide, J1 = (J + 1) % Wide;
		const float Fx = X - std::floor(X), Fy = Y - std::floor(Y), Fz = Z - std::floor(Z);
		const auto G = [&](int A, int B, int C) { return Skin[(static_cast<size_t>(C) * Wide + static_cast<size_t>(B)) * Wide + static_cast<size_t>(A)]; };
		return Mix(Mix(Mix(G(I, J, K), G(I1, J, K), Fx), Mix(G(I, J1, K), G(I1, J1, K), Fx), Fy), Mix(Mix(G(I, J, K + 1), G(I1, J, K + 1), Fx), Mix(G(I, J1, K + 1), G(I1, J1, K + 1), Fx), Fy), Fz);
	}

	/** How small the cloud about P is, 0 to 1. */
	float ScrapAt(const Vec& P)
	{
		const float X = P.X / Across, Y = P.Y / Across, Z = (P.Z - Base + Below) / Up;
		if (Z < 0.0f || Z >= static_cast<float>(Layers) - 1.01f) return 0.0f;
		const int I = static_cast<int>(X - std::floor(X / Wide) * Wide) % Wide, J = static_cast<int>(Y - std::floor(Y / Wide) * Wide) % Wide;
		return static_cast<float>(Scrap[(static_cast<size_t>(Z) * Wide + static_cast<size_t>(J)) * Wide + static_cast<size_t>(I)]) / 255.0f;
	}

	/** The billows push a cloud's skin out this far at most. */
	constexpr float Pushed = 330.0f;

	/** How thick the cloud is at P, 0 to 1. Finest: billows smaller than this (metres) are not worked out. In: how deep P
	 * lies in the cloud (less than 0: outside). */
	float Thick(const Vec& P, float Finest, float* In = nullptr)
	{
		if (bDeck)
		{
			const float Z = P.Z - Base;
			if (Z < -160.0f || Z > 900.0f) return 0.0f;
			const float Lies = SmokeAt(P, 2600.0f, 0) * 0.6f + SmokeAt(P, 700.0f, 1) * 0.4f;
			const float Over = Mix(120.0f, 620.0f, Step(0.36f, 0.66f, Lies));
			const float Under = 150.0f * (SmokeAt(P, 420.0f, 2) - 0.5f) + (Finest < 200.0f ? 90.0f * (SmokeAt(P, 110.0f, 3) - 0.5f) : 0.0f) - 70.0f * Step(0.45f, 0.7f, Lies);
			// (thin in places, where it is bright, but never open: the sky the game has behind it is a clear day's)
			float Deep = std::min(Z - Under, Over - Z);
			Deep += (Finest < 120.0f ? 60.0f * (KnobsAt(P, 160.0f, 1) - 0.6f) : 0.0f) + (Finest < 50.0f ? 30.0f * (KnobsAt(P, 70.0f, 2) - 0.6f) : 0.0f);
			if (In) *In = Deep;
			return Clamp(Deep / 130.0f) * 0.55f;
		}
		const float Off = SkinAt(P);
		if (Off > Pushed)
		{
			if (In) *In = -Off;
			return 0.0f;
		}
		// The billows grow upward from the flat base, and are themselves stirred about; a scrap has no room for big ones.
		const float Little = ScrapAt(P), High = Clamp((P.Z - Base) / 450.0f), Much = Mix(0.35f, 1.0f, High) * Mix(1.0f, 0.62f, Little);
		Vec Q = P + Vec{ 190.0f * (SmokeAt(P, 360.0f, 0) - 0.5f), 190.0f * (SmokeAt(P, 360.0f, 3) - 0.5f), 150.0f * (SmokeAt(P, 360.0f, 4) - 0.5f) };
		if (Finest < 120.0f) Q = Q + Vec{ 46.0f * (SmokeAt(P, 95.0f, 2) - 0.5f), 46.0f * (SmokeAt(P, 95.0f, 5) - 0.5f), 46.0f * (SmokeAt(P, 95.0f, 1) - 0.5f) };
		float Deep = -Off - 60.0f * Much + Much * 240.0f * (KnobsAt(Q, 520.0f, 0) - 0.6f);
		if (Finest < 400.0f) Deep += Much * 190.0f * (KnobsAt(Q, 230.0f, 1) - 0.55f);
		if (Finest < 170.0f) Deep += Much * 135.0f * (KnobsAt(Q, 98.0f, 2) - 0.55f);
		if (Finest < 75.0f) Deep += Much * 78.0f * (KnobsAt(Q, 43.0f, 3) - 0.55f);
		if (Finest < 32.0f) Deep += Much * 40.0f * (KnobsAt(Q, 19.0f, 4) - 0.55f);
		// Some sides are crisp, some torn to wisps; the base always a little.
		const float Torn = Clamp(0.14f + Step(0.46f, 0.66f, SmokeAt(P, 1500.0f, 5)) * 0.8f + (1.0f - High) * 0.5f + 0.5f * Little);
		if (Torn > 0.02f && Finest < 500.0f)
		{
			Deep += Torn * 330.0f * (SmokeAt(Q, 230.0f, 2) - 0.56f) + Little * 420.0f * (SmokeAt({ (Q.X * 0.88f + Q.Y * 0.48f) * 0.45f, Q.Y * 0.88f - Q.X * 0.48f, Q.Z }, 330.0f, 4) - 0.49f);
			if (Finest < 90.0f) Deep += (0.3f + Torn) * 150.0f * (SmokeAt(Q, 74.0f, 3) - 0.5f);
			if (Finest < 32.0f) Deep += (0.3f + Torn) * 75.0f * (SmokeAt(Q, 24.0f, 0) - 0.5f);
		}
		// (the flat base sags in soft lumps, and is ragged between them)
		const float Foot = P.Z - Base - 55.0f * (SmokeAt(P, 260.0f, 1) - 0.5f) + 160.0f * (KnobsAt(Q, 330.0f, 5) - 0.62f) + (Finest < 100.0f ? 85.0f * (KnobsAt(Q, 120.0f, 0) - 0.6f) - 34.0f * (SmokeAt(P, 70.0f, 4) - 0.5f) : 0.0f)
			- (Finest < 40.0f ? 22.0f * (SmokeAt(P, 26.0f, 2) - 0.5f) : 0.0f);
		Deep = std::min(Deep, Foot + 15.0f);
		if (In) *In = Deep;
		return Clamp(Deep / Mix(Mix(24.0f, 105.0f, Torn), 240.0f, Little));
	}

	/** What light a metre of whole cloud takes away. */
	constexpr float Dense = 0.055f;

	/** How much cloud lies from P toward Way (optical depth), in growing steps. */
	float CloudToward(const Vec& P, const Vec& Way, float Finest, const float* Steps, int Count)
	{
		float Gone = 0.0f, Sum = 0.0f;
		for (int K = 0; K < Count; ++K)
		{
			const Vec Q = P + Way * (Gone + Steps[K] * 0.5f);
			if (Q.Z > Top + 400.0f) break;
			Sum += Thick(Q, std::max(Finest, Steps[K] * 0.8f)) * Steps[K];
			Gone += Steps[K];
		}
		return Sum * Dense;
	}

	/** How strongly cloud throws light on (Cos: between the light's way and the eye's; Ahead 0 all round, 1 straight on). */
	float Thrown(float Cos, float Ahead)
	{
		const float A2 = Ahead * Ahead;
		return (1.0f - A2) / std::pow(1.0f + A2 - 2.0f * Ahead * Cos, 1.5f);
	}

	struct Dot4
	{
		float Sunlit = 0.0f, Skylit = 0.0f, Off = 0.0f, Cover = 0.0f;
	};

	/** One dot: the eye at From looking along Way, a dot Fine radians across. */
	Dot4 Look(const Vec& From, const Vec& Way, float Fine)
	{
		constexpr float Earth = 6.4e6f, Farthest = 60000.0f;
		static const float ToSun[10] = { 12, 18, 28, 42, 64, 100, 155, 240, 370, 560 }, ToSky[6] = { 25, 50, 90, 160, 280, 450 }, ToSide[5] = { 16, 28, 50, 90, 170 };
		const Vec Overhead{ 0.2f, 0.1f, 0.974f }, Outward{ 0.25f, 0.955f, -0.16f }, Downward{ -0.2f, 0.3f, -0.933f };
		float Left = 1.0f, Sunlit = 0.0f, Skylit = 0.0f, Off = 0.0f;
		const float Cos = Dot(Way, Sun);
		float Phase[4];
		for (int N = 0; N < 4; ++N)
		{
			const float Less = std::pow(0.5f, static_cast<float>(N));
			Phase[N] = 0.55f * Thrown(Cos, 0.82f * Less) + 0.45f * Thrown(Cos, -0.12f * Less);
		}
		float T = Way.Z > 0.002f ? std::max(0.0f, (Base - 200.0f - From.Z) / Way.Z * 0.96f) : 0.0f;
		if (Way.Z < 0.03f) T = std::max(300.0f, std::min(T, 7000.0f));
		for (int Guard = 0; Guard < 3000 && T < Farthest && Left > 0.004f; ++Guard)
		{
			Vec P = From + Way * T;
			P.Z += T * T / (2.0f * Earth); // (the ground falls away under a level look)
			if (P.Z > Top + 350.0f && Way.Z > 0.0f) break;
			const float Foot = Fine * T, Stride = Clamp(Foot * 3.2f, 9.0f, 90.0f);
			if (bDeck)
			{
				if (P.Z < Base - 170.0f)
				{
					T += std::max(Stride, (Base - 165.0f - P.Z) / std::max(0.004f, Way.Z) * 0.9f);
					continue;
				}
			}
			else if (const float Away = SkinAt(P); Away > Pushed + 8.0f)
			{
				T += std::max(Stride, (Away - Pushed) * 0.92f);
				continue;
			}
			float Deep = -1000.0f;
			const float Here = Thick(P, Foot * 1.6f, &Deep);
			if (Here <= 0.0f)
			{
				T += std::max(Stride, Clamp(-Deep * 0.45f, 0.0f, 150.0f));
				continue;
			}
			const float Stopped = 1.0f - std::exp(-Dense * Here * Stride);
			const float SunBehind = CloudToward(P, Sun, Foot * 2.5f + 14.0f, ToSun, 10), SkyBehind = CloudToward(P, Overhead, Foot * 3.0f + 60.0f, ToSky, 6);
			float FromSun = 0.0f, Kept = 1.0f, Felt = 1.0f;
			for (int N = 0; N < 4; ++N)
			{
				FromSun += Kept * Phase[N] * std::exp(-Felt * SunBehind);
				Kept *= 0.58f;
				Felt *= 0.33f;
			}
			const float High = Clamp((P.Z - Base) / 700.0f);
			// (the underside sees the bright low sky and the lit ground, not the sky overhead: a lump of it is lit on the side
			// that looks out from under the cloud, and dark where another hangs before it)
			const float SideBehind = CloudToward(P, Outward, Foot * 2.5f + 14.0f, ToSide, 5), DownBehind = CloudToward(P, Downward, Foot * 2.5f + 14.0f, ToSide, 4);
			const float FromSky = Mix(0.40f, 0.70f, High) * std::exp(-0.16f * SkyBehind) + 0.20f * std::exp(-0.03f * SkyBehind) + (1.0f - High) * (0.20f * std::exp(-0.35f * SideBehind) + 0.05f * std::exp(-0.4f * DownBehind) - 0.05f);
			Sunlit += Left * Stopped * FromSun;
			Skylit += Left * Stopped * FromSky;
			Off += Left * Stopped * T;
			Left *= 1.0f - Stopped;
			T += Stride;
		}
		if (Streaks > 0.0f && Way.Z > 0.03f && Left > 0.004f)
		{
			// (the ice cloud, 8.5 km up: long combed streaks in drifts)
			const float Far = 8500.0f / Way.Z, X = Way.X * Far, Y = Way.Y * Far;
			const float Wx = X + 2600.0f * (SmokeAt({ X, Y, 900.0f }, 9000.0f, 0) - 0.5f), Wy = Y + 2600.0f * (SmokeAt({ X, Y, 5100.0f }, 9000.0f, 1) - 0.5f);
			const float U = Wx * 0.8f + Wy * 0.6f, V = Wy * 0.8f - Wx * 0.6f;
			const float Lines = SmokeAt({ U * 0.16f, V, 300.0f }, 1500.0f, 0) * 0.62f + SmokeAt({ U * 0.22f, V * 1.1f, 2300.0f }, 420.0f, 0) * 0.38f;
			float Much = Step(0.44f, 0.66f, SmokeAt({ X, Y, 7700.0f }, 7000.0f, 3)) * Step(0.36f, 0.72f, Lines) * Streaks;
			if (bDry)
			{
				// (nothing else to look at up there: fine threads within the streaks, and a veil about them)
				const float Threads = SmokeAt({ U * 0.045f, V, 4100.0f }, 210.0f, 0) * 0.6f + SmokeAt({ U * 0.06f, V, 9300.0f }, 640.0f, 0) * 0.4f;
				Much = Much * Mix(0.55f, 1.3f, Step(0.32f, 0.70f, Threads)) + 0.16f * Step(0.40f, 0.75f, SmokeAt({ U * 0.4f, V, 6100.0f }, 9000.0f, 2));
			}
			const float Stopped = (1.0f - std::exp(-Much)) * Step(0.03f, 0.10f, Way.Z);
			Sunlit += Left * Stopped * (0.42f + std::pow(std::max(0.0f, Cos), 6.0f));
			Skylit += Left * Stopped * 0.55f;
			Off += Left * Stopped * std::min(Far, 40000.0f) * 0.5f;
			Left *= 1.0f - Stopped;
		}
		const float Cover = 1.0f - Left;
		if (Cover < 1e-3f) return {};
		return { Sunlit / Cover, Skylit / Cover, Off / Cover, Cover };
	}
}

int main(int Count, char** Words)
{
	if (Count != 7 && Count != 10)
	{
		std::printf("film_sky <out.raw> <wide> <high> <kind 0-3> <sun's height> <seed> [yaw pitch fov]\n");
		return 2;
	}
	const int PictureWide = std::atoi(Words[2]), PictureHigh = std::atoi(Words[3]), Kind = std::atoi(Words[4]);
	const float SunUp = static_cast<float>(std::atof(Words[5])) * Rad;
	Sun = { 0.0f, std::cos(SunUp), std::sin(SunUp) };
	MakeBlocks();
	LayClouds(Kind, std::atof(Words[5]), std::strtoull(Words[6], nullptr, 10));
	const bool bCamera = Count == 10;
	const float Yaw = bCamera ? static_cast<float>(std::atof(Words[7])) * Rad : 0.0f, Pitch = bCamera ? static_cast<float>(std::atof(Words[8])) * Rad : 0.0f,
		Lens = bCamera ? static_cast<float>(std::atof(Words[9])) * Rad : 0.0f;
	const float Fine = bCamera ? Lens / static_cast<float>(PictureWide) : 6.2831853f / static_cast<float>(PictureWide);
	std::vector<Dot4> Out(static_cast<size_t>(PictureWide) * static_cast<size_t>(PictureHigh));
	Parallel(PictureHigh, [&](int J) {
		for (int I = 0; I < PictureWide; ++I)
		{
			Vec Way;
			const float U = (static_cast<float>(I) + 0.5f) / static_cast<float>(PictureWide), V = (static_cast<float>(J) + 0.5f) / static_cast<float>(PictureHigh);
			if (bCamera)
			{
				const float Half = std::tan(Lens * 0.5f), X = (2.0f * U - 1.0f) * Half, Y = (1.0f - 2.0f * V) * Half * static_cast<float>(PictureHigh) / static_cast<float>(PictureWide);
				const Vec Ahead{ std::sin(Yaw) * std::cos(Pitch), std::cos(Yaw) * std::cos(Pitch), std::sin(Pitch) }, Right{ std::cos(Yaw), -std::sin(Yaw), 0.0f },
					Above{ -std::sin(Yaw) * std::sin(Pitch), -std::cos(Yaw) * std::sin(Pitch), std::cos(Pitch) };
				Way = Ahead + Right * X + Above * Y;
				Way = Way * (1.0f / std::sqrt(Dot(Way, Way)));
			}
			else
			{
				const float Q = 1.0f - V, High = (45.0f * Q + 45.0f * Q * Q) * Rad, Round = U * 6.2831853f;
				Way = { std::sin(Round) * std::cos(High), std::cos(Round) * std::cos(High), std::sin(High) };
			}
			if (Way.Z > -0.01f) Out[static_cast<size_t>(J) * static_cast<size_t>(PictureWide) + static_cast<size_t>(I)] = Look({ 0.0f, 0.0f, 20.0f }, Way, Fine);
		}
	});
	std::FILE* File = std::fopen(Words[1], "wb");
	const bool bDone = File && std::fwrite(Out.data(), sizeof(Dot4), Out.size(), File) == Out.size();
	if (File) std::fclose(File);
	std::printf("%s %s\n", bDone ? "wrote" : "FAIL: could not write", Words[1]);
	return bDone ? 0 : 1;
}
