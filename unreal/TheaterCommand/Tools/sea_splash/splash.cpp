// A big shell's column of water, simulated and filmed, for the sea battle's splashes (sheet.py makes the sheet of it;
// make_sheet.sh runs all). Not part of the game: it makes T_SeaSplash.png once.
//
//     splash <out file> <a picture's width> <pictures> <seed> [column|fling] [only this picture]
//
// The water leaves the sea as some seventy jets close together, each throwing for about a second, the first of it the
// fastest, so the column is full from the sea to its head at every moment. A jet breaks up as it goes: lumps of it fly on
// and fall as heavy water does, and spray torn off them is stopped by the air, hangs, whirls and settles. A ring of low
// broken water goes out round the foot, and more is thrown up where the column comes down.
//
// Millions of drops are laid in a box of thin upright slices seen from the side; the light that reaches each place of it is
// reckoned through the water between, and the slices are laid one over the other. Each picture is <width> wide and twice as
// high, times four floats: how much light gets to the water seen there from the right, from above and from the left, and how
// much it hides. The column is 60 metres high in a picture 72 high; a smaller one is the same film, sooner over.
//
// The fling is the same hit's other water: what it flings out on every side round the column, in fans of fingers that arch
// over, tear into drops and beat the sea white where they come down. Its pictures are half as high as wide, 96 metres by 48.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
	constexpr float Pi = 3.14159265f;
	constexpr float High = 60.0f;                  // (the column's height, metres)
	constexpr float UnderSea = 1.5f;               // (how much of a picture is under the sea's level, metres)
	constexpr float Gravity = 9.81f, DragK = 0.0075f;
	constexpr float Step = 0.02f;

	/** What is filmed: how much of the world a picture shows, for how long, and how much closer together its first pictures are. */
	struct Kind
	{
		bool bFling;
		float Broad, Tall;  // (metres)
		int Slices;         // (front to back, over as many metres as it is broad)
		float Lasts;        // (seconds from the hit to the last picture)
		float Even;         // (the share of the time that goes by evenly: the rest by the square, so slow at first)
		int Steps() const { return static_cast<int>(Lasts / Step) + 2; }
		float When(float At) const { return Lasts * (Even * At + (1.0f - Even) * At * At) + 0.06f; }
	};
	constexpr Kind Column{ false, 36.0f, 72.0f, 40, 11.0f, 0.5f }, Fling{ true, 96.0f, 48.0f, 80, 7.5f, 0.3f };

	struct V3
	{
		float X = 0, Y = 0, Z = 0;
		V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		V3 operator*(float K) const { return { X * K, Y * K, Z * K }; }
		float Long() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	};

	/** Its own dice, one row of them for each lump and each drop, so that a picture does not depend on the others. */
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

	/** Whirling air: a field without sources, the same again after Side cells each way. */
	struct Whirls
	{
		static constexpr int Side = 48;
		std::vector<V3> At;
		explicit Whirls(uint32_t Seed) : At(static_cast<size_t>(Side) * Side * Side)
		{
			Dice D(Seed + 77u);
			struct Wave
			{
				V3 K, A;
				float Phase;
			};
			std::vector<Wave> Waves;
			for (int I = 0; I < 90; ++I)
			{
				const auto Whole = [&]() { return std::round(D.U(-5.0f, 5.0f)); };
				const V3 K{ Whole(), Whole(), Whole() };
				const float Len = K.Long();
				if (Len < 1.0f || Len > 5.5f)
				{
					continue;
				}
				const V3 R{ D.N(), D.N(), D.N() };
				const V3 A{ K.Y * R.Z - K.Z * R.Y, K.Z * R.X - K.X * R.Z, K.X * R.Y - K.Y * R.X }; // (square to the wave: no sources)
				Waves.push_back({ K, A * (std::pow(Len, -0.8f) / std::max(0.2f, A.Long())), 2 * Pi * D.U() });
			}
			float Most = 0.0f;
			for (int Z = 0; Z < Side; ++Z)
			{
				for (int Y = 0; Y < Side; ++Y)
				{
					for (int X = 0; X < Side; ++X)
					{
						V3 Sum;
						for (const Wave& W : Waves)
						{
							Sum = Sum + W.A * std::sin(2 * Pi / Side * (W.K.X * static_cast<float>(X) + W.K.Y * static_cast<float>(Y) + W.K.Z * static_cast<float>(Z)) + W.Phase);
						}
						At[Spot(X, Y, Z)] = Sum;
						Most += Sum.X * Sum.X + Sum.Y * Sum.Y + Sum.Z * Sum.Z;
					}
				}
			}
			const float K = 1.0f / std::sqrt(Most / static_cast<float>(At.size()));
			for (V3& One : At)
			{
				One = One * K;
			}
		}
		static size_t Spot(int X, int Y, int Z) { return (static_cast<size_t>(Z) * Side + static_cast<size_t>(Y)) * Side + static_cast<size_t>(X); }
		/** The air's way at P, a whirl of the largest size being Wide metres across. */
		V3 operator()(const V3& P, float Wide) const
		{
			const float K = static_cast<float>(Side) / (2.0f * Wide);
			const auto Fold = [](float V, int& Low, int& Up)
			{
				const float F = std::floor(V);
				Low = static_cast<int>(F) % Side;
				Low += Low < 0 ? Side : 0;
				Up = Low + 1 == Side ? 0 : Low + 1;
				return V - F;
			};
			int X0, X1, Y0, Y1, Z0, Z1;
			const float Fx = Fold(P.X * K, X0, X1), Fy = Fold(P.Y * K, Y0, Y1), Fz = Fold(P.Z * K, Z0, Z1);
			const auto Mix = [](const V3& A, const V3& B, float S) { return A + (B - A) * S; };
			return Mix(Mix(Mix(At[Spot(X0, Y0, Z0)], At[Spot(X1, Y0, Z0)], Fx), Mix(At[Spot(X0, Y1, Z0)], At[Spot(X1, Y1, Z0)], Fx), Fy),
				Mix(Mix(At[Spot(X0, Y0, Z1)], At[Spot(X1, Y0, Z1)], Fx), Mix(At[Spot(X0, Y1, Z1)], At[Spot(X1, Y1, Z1)], Fx), Fy), Fz);
		}
	};

	/** A lump of a jet: where it is at every step from the moment it leaves the sea, and what becomes of it. */
	struct Lump
	{
		float Leaves = 0.0f;  // (seconds after the hit)
		float Breaks = 2.0f;  // (seconds of flight till half of its spray is torn off)
		float Wide = 0.4f, Spreads = 0.5f; // (metres, and metres a second)
		float Water = 1.0f;   // (how much it hides, against the others)
		float Misty = 0.5f;   // (the share of its drops that turn to spray)
		uint32_t Own = 0;
		std::vector<V3> Way;  // (Step apart; it ends where it is back on the sea)
	};

	void Fly(Lump& L, V3 P, V3 V, int Steps)
	{
		L.Way.push_back(P);
		for (int I = 1; I < Steps; ++I)
		{
			const float Fast = V.Long();
			V = V + V3{ -DragK * Fast * V.X, -DragK * Fast * V.Y, -Gravity - DragK * Fast * V.Z } * Step;
			P = P + V * Step;
			L.Way.push_back(P);
			if (P.Z < -2.0f && V.Z < 0.0f)
			{
				break;
			}
		}
	}
	/** How fast water leaves the sea that is to go Up metres high. */
	float ThrownFor(float Up) { return std::sqrt(Gravity / DragK * (std::exp(2.0f * DragK * Up) - 1.0f)); }

	std::vector<Lump> Throw(uint32_t Seed, const Kind& Of)
	{
		std::vector<Lump> All;
		Dice D(Seed * 131u + 5u);
		const auto Jet = [&](float Starts, float Flows, float Off, float Tilt, float Round, float Up, float Thick, int Lumps, float Misty, float Faster = 1.0f)
		{
			const V3 Foot{ Off * std::cos(Round), Off * std::sin(Round), -1.0f };
			const float Own = D.U(0.75f, 1.35f);
			for (int I = 0; I < Lumps; ++I)
			{
				const float At = (static_cast<float>(I) + D.U()) / static_cast<float>(Lumps);
				Lump L;
				L.Leaves = Starts + Flows * At;
				// (the first water goes the highest; what follows gets less and less far)
				const float Reach = Up * (1.0f - 0.72f * std::pow(At, 0.8f)) * D.U(0.93f, 1.04f);
				const float Speed = ThrownFor(std::max(Reach + 1.0f, 1.5f));
				const float Lean = Tilt + 0.012f * D.N(), Way = Round + 0.05f * D.N();
				Fly(L, Foot + V3{ 0.4f * D.N(), 0.4f * D.N(), 0.0f } * Thick, V3{ std::sin(Lean) * std::cos(Way), std::sin(Lean) * std::sin(Way), std::cos(Lean) } * (Speed * Faster), Of.Steps());
				L.Breaks = (0.9f + 1.7f * D.U()) * std::sqrt(std::max(Up, 6.0f) / High);
				L.Wide = Thick * D.U(0.5f, 1.2f);
				L.Spreads = Thick * D.U(0.35f, 0.85f);
				L.Water = Own * std::exp(0.55f * D.N());
				L.Misty = Misty * D.U(0.7f, 1.3f);
				L.Own = D.Next();
				All.push_back(std::move(L));
			}
		};
		if (Of.bFling)
		{
			// (a jet that is to go Up metres high and come down Out metres away: how far it leans, and how much faster it goes for it)
			const auto Throws = [&](float Starts, float Flows, float Off, float Round, float Up, float Out, float Thick, int Lumps, float Misty)
			{
				const float Climbs = ThrownFor(Up), Along = 1.35f * Out / (2.0f * std::sqrt(2.0f * Up / Gravity)), Tilt = std::atan2(Along, Climbs);
				Jet(Starts, Flows, Off, Tilt, Round, Up, Thick, Lumps, Misty, 1.0f / std::cos(Tilt));
				// (one that comes at the eye, or goes from it, is seen end on: its lumps would hang there as a string of white balls. So
				// the more it does, the wider its drops are strewn and the less they hide)
				const float Aslant = 1.0f - std::fabs(std::cos(Round)), EndOn = Aslant * Aslant;
				for (size_t K = All.size() - static_cast<size_t>(Lumps); K < All.size(); ++K)
				{
					All[K].Wide += (All[K].Wide + 0.5f) * 1.5f * EndOn;
					All[K].Spreads += (All[K].Spreads + 0.5f) * 1.5f * EndOn;
					All[K].Water *= 1.0f - 0.5f * EndOn;
				}
			};
			// (the fans: a few jets each, side by side, the middle ones the furthest, so that each is a torn sheet with fingers;
			// one in six far greater than the rest, and all of them greater toward one side, so that no two are alike)
			const float Strong = 2 * Pi * D.U();
			for (int I = 0; I < 36; ++I)
			{
				const bool bGreat = I % 6 == 0;
				const float Way = 2 * Pi * (static_cast<float>(I) * 0.381966f + 0.05f * D.N()), Toward = 1.0f + 0.30f * std::cos(Way - Strong);
				const float Up = High * Toward * (bGreat ? D.U(0.42f, 0.60f) : D.U(0.10f, 0.40f)), Out = Toward * (bGreat ? D.U(12.0f, 27.0f) : D.U(9.0f, 30.0f)), Starts = 0.14f * D.U(), Off = D.U(1.5f, 4.5f);
				const int Fingers = (bGreat ? 7 : 4) + static_cast<int>(5.0f * D.U());
				const float Wide = bGreat ? D.U(0.20f, 0.34f) : D.U(0.10f, 0.26f);
				for (int F = 0; F < Fingers; ++F)
				{
					const float Aside = 2.0f * (static_cast<float>(F) + D.U(0.2f, 0.8f)) / static_cast<float>(Fingers) - 1.0f, Less = (1.0f - 0.35f * Aside * Aside) * D.U(0.70f, 1.06f);
					Throws(Starts + 0.05f * D.U(), D.U(0.45f, 1.1f), Off, Way + Wide * Aside, Up * Less, Out * Less * D.U(0.9f, 1.1f), D.U(0.24f, 0.60f), 44, 0.6f);
				}
			}
			// (single strings of water that go further than all the rest, and break into drops)
			for (int I = 0; I < 80; ++I)
			{
				const float Way = 2 * Pi * D.U(), Toward = 1.0f + 0.25f * std::cos(Way - Strong);
				Throws(0.10f * D.U(), D.U(0.25f, 0.6f), D.U(1.0f, 4.0f), Way, High * Toward * D.U(0.12f, 0.60f), Toward * D.U(12.0f, 33.0f), D.U(0.07f, 0.17f), 40, 0.3f);
			}
			// (the low crown at its foot)
			for (int I = 0; I < 150; ++I)
			{
				Throws(0.10f * D.U(), D.U(0.2f, 0.5f), D.U(3.0f, 6.0f), 2 * Pi * D.U(), High * D.U(0.03f, 0.14f), D.U(3.0f, 14.0f), D.U(0.18f, 0.5f), 12, 0.8f);
			}
			// (and where all of that comes down again: the sea beaten into a low haze)
			struct Down
			{
				float When;
				V3 At;
			};
			std::vector<Down> Fallen;
			for (const Lump& L : All)
			{
				const float Lands = L.Leaves + static_cast<float>(L.Way.size() - 1) * Step;
				if (Lands < Of.Lasts - 0.5f && D.U() < 0.03f)
				{
					Fallen.push_back({ Lands, L.Way.back() });
				}
			}
			for (const Down& One : Fallen)
			{
				Jet(One.When, D.U(0.12f, 0.35f), One.At.Long() > 0.0f ? std::hypot(One.At.X, One.At.Y) : 0.0f, D.U(0.2f, 0.9f), std::atan2(One.At.Y, One.At.X), High * D.U(0.005f, 0.04f), D.U(0.25f, 0.6f), 7, 0.95f);
				// (a haze over the water, not a row of teeth or pebbles along it)
				for (size_t K = All.size() - 7; K < All.size(); ++K)
				{
					All[K].Wide += 1.1f;
					All[K].Spreads += 0.8f;
					All[K].Water *= 0.4f;
				}
			}
			return All;
		}
		const float Tallest = 2 * Pi * D.U();
		// (the column: most of its jets go nearly straight up and nearly all the way, a few lean out and stop sooner)
		for (int I = 0; I < 58; ++I)
		{
			const float Out = std::sqrt(D.U());
			const float Tilt = 0.012f + 0.095f * Out * D.U(0.25f, 1.1f), Way = 2 * Pi * D.U();
			// (higher on one side than on the other, with a few thin ones over all the rest: no two heads alike, none level)
			const float Slant = 1.0f - Out * (0.17f - 0.17f * std::cos(Way - Tallest) + 0.09f * std::cos(3.0f * Way + Tallest));
			const bool bThin = D.U() < 0.16f;
			const float Up = High * (1.03f - 0.34f * Out * D.U() - 0.14f * D.U()) * Slant * (bThin ? 1.13f : 1.0f);
			Jet(0.16f * D.U(), D.U(0.9f, 1.7f), 3.0f * Out, Tilt, Way, Up, bThin ? D.U(0.25f, 0.45f) : D.U(0.42f, 0.95f), 110, 0.60f);
		}
		// (its skirt: shorter jets that lean out further, and the crown the hit throws up round them)
		for (int I = 0; I < 46; ++I)
		{
			Jet(0.25f * D.U(), D.U(0.5f, 1.1f), 3.0f + 1.8f * D.U(), D.U(0.10f, 0.32f), 2 * Pi * D.U(), High * D.U(0.12f, 0.42f), D.U(0.5f, 0.9f), 34, 0.6f);
		}
		for (int I = 0; I < 110; ++I)
		{
			Jet(0.12f * D.U(), D.U(0.2f, 0.5f), 3.6f + 2.2f * D.U(), D.U(0.35f, 1.05f), 2 * Pi * D.U(), High * D.U(0.02f, 0.13f) * D.U(0.6f, 1.0f), D.U(0.16f, 0.45f), 10, 0.8f);
		}
		// (and where the column comes down: the sea is thrown up round its foot from the third second to the eighth)
		for (int I = 0; I < 150; ++I)
		{
			const float When = 2.6f + 5.0f * std::pow(D.U(), 0.9f), Late = 1.0f - 0.5f * (When - 2.6f) / 5.0f;
			Jet(When, D.U(0.25f, 0.6f), 9.5f * std::sqrt(D.U()), D.U(0.05f, 0.85f), 2 * Pi * D.U(), High * D.U(0.02f, 0.12f) * Late, D.U(0.35f, 0.75f) * Late, 9, 0.8f);
		}
		return All;
	}

	/** Light through water: some of it goes straight, more of it is turned about in the white and comes through all the same. */
	float Through(float Water) { return 0.62f * std::exp(-Water) + 0.28f * std::exp(-0.30f * Water) + 0.10f * std::exp(-0.07f * Water); }

	struct Shot
	{
		int Nx, Nz, Ny;                  // (a picture's cells: twice as fine as it is kept; slices front to back)
		float Broad, Cell, Deep;         // (metres)
		std::vector<float> Box;          // (how much water: slice by slice, row by row)
		Shot(const Kind& Of, int Width, int Height) : Nx(Width * 2), Nz(Height * 2), Ny(Of.Slices), Broad(Of.Broad), Cell(Of.Broad / static_cast<float>(Width * 2)), Deep(Of.Broad / static_cast<float>(Of.Slices)), Box(static_cast<size_t>(Nx) * static_cast<size_t>(Nz) * static_cast<size_t>(Ny)) {}
	};

	constexpr int Drops = 1200; // (of a lump)

	/** Lays every drop as it is at T, drawn out by the time a picture is open. */
	void Lay(Shot& S, const Kind& Of, const std::vector<Lump>& All, const Whirls& Air, float T)
	{
		const float Waves = Of.bFling ? 0.05f : 0.20f; // (how far the air sways the heavy water: long thin strings of it would wriggle like worms)
		const float Strewn = Of.bFling ? 0.09f : 0.075f; // (seconds a lump's drops lie before and behind it: a fling's strings stay strings as they stretch)
		std::fill(S.Box.begin(), S.Box.end(), 0.0f);
		constexpr float Open = 0.022f;
		const float Each = 0.85f / (S.Cell * S.Cell) / static_cast<float>(Drops); // (what one drop hides of a cell)
		#pragma omp parallel for schedule(dynamic, 32)
		for (size_t N = 0; N < All.size(); ++N)
		{
			const Lump& L = All[N];
			const float Flown = T - L.Leaves;
			if (Flown <= 0.0f)
			{
				continue;
			}
			const float Ends = static_cast<float>(L.Way.size() - 1) * Step;
			const auto At = [&](float When) -> V3
			{
				const float I = std::clamp(When, 0.0f, Ends) / Step;
				const size_t K = std::min(static_cast<size_t>(I), L.Way.size() - 2);
				return L.Way[K] + (L.Way[K + 1] - L.Way[K]) * (I - static_cast<float>(K));
			};
			Dice D(L.Own);
			for (int I = 0; I < Drops; ++I)
			{
				// (every drop throws the same dice whatever becomes of it, so it is the same drop in every picture)
				const float Gx = D.N(), Gy = D.N(), Gz = D.N(), Mist = D.U(), Torn = L.Breaks * (0.35f + 1.3f * D.U()), Late = Strewn * D.N(), Sinks = D.U(1.2f, 5.0f), Shut = D.U(), Lives = D.U(2.2f, 6.5f);
				const V3 G{ Gx, Gy, Gz };
				const float Now = Flown - Open * Shut + Late;
				V3 P;
				float Hides = L.Water;
				if (Mist < L.Misty && Now > Torn)
				{
					// (spray: the air stops it within a second, then it whirls, spreads and settles)
					if (Torn > Ends)
					{
						continue;
					}
					const float Gone = Now - Torn;
					const V3 From = At(Torn), Was = (At(Torn + Step) - At(Torn - Step)) * (0.5f / Step);
					const float Runs = 0.42f * (1.0f - std::exp(-Gone / 0.42f));
					P = From + Was * Runs + G * (0.7f * L.Wide + 0.6f * L.Spreads * Torn + 0.72f * std::pow(Gone, 0.75f));
					P.Z -= Sinks * std::max(0.0f, Gone - 0.35f);
					P = P + Air(P + V3{ 0.0f, 0.0f, 1.3f * T }, 15.0f) * (0.85f * std::pow(Gone, 0.9f)) + Air(P * 1.7f, 9.0f) * (0.55f * std::min(Gone, 2.5f));
					Hides *= 1.25f * std::exp(-std::pow(Gone / Lives, 1.6f));
				}
				else
				{
					// (heavy water: it flies as it was thrown, its lump drawn out and opening as it goes)
					if (Now <= 0.0f || Now >= Ends)
					{
						continue;
					}
					P = At(Now) + G * (L.Wide * (0.35f + 0.35f * std::min(1.0f, 2.0f * Now)) + 0.30f * L.Spreads * Now);
					P = P + Air(P * 1.3f, 7.0f) * (Waves * std::min(Now, 3.0f));
					Hides *= Now > Torn ? 0.8f : 1.0f;
				}
				const int X = static_cast<int>((P.X + 0.5f * S.Broad) / S.Cell), Z = static_cast<int>((P.Z + UnderSea) / S.Cell), Y = static_cast<int>((P.Y + 0.5f * S.Broad) / S.Deep);
				if (P.X < -0.5f * S.Broad || X >= S.Nx || P.Z < -UnderSea || Z >= S.Nz || Hides < 0.01f)
				{
					continue;
				}
				float& Spot = S.Box[(static_cast<size_t>(std::clamp(Y, 0, S.Ny - 1)) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx) + static_cast<size_t>(X)];
				#pragma omp atomic
				Spot += Each * Hides;
			}
		}
	}

	/** The picture of the box, seen from the slices' front (Y falling), into Out: half as many points each way as it has cells, four
	 * floats a point. */
	void Take(const Shot& S, std::vector<float>& Out)
	{
		const int Width = S.Nx / 2, Height = S.Nz / 2;
		// (the light goes by coarse cells, as deep as a slice is: finer it would only follow single drops)
		const int Q = std::max(1, static_cast<int>(std::lround(S.Deep / S.Cell)));
		const int Lx = (S.Nx + Q - 1) / Q, Lz = (S.Nz + Q - 1) / Q, Ly = S.Ny;
		const auto Of = [&](int X, int Y, int Z) { return (static_cast<size_t>(Y) * static_cast<size_t>(Lz) + static_cast<size_t>(Z)) * static_cast<size_t>(Lx) + static_cast<size_t>(X); };
		std::vector<float> Thick(static_cast<size_t>(Lx) * static_cast<size_t>(Ly) * static_cast<size_t>(Lz));
		#pragma omp parallel for
		for (int Y = 0; Y < Ly; ++Y)
		{
			for (int Z = 0; Z < S.Nz; ++Z)
			{
				const float* Row = &S.Box[(static_cast<size_t>(Y) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx)];
				for (int X = 0; X < S.Nx; ++X)
				{
					Thick[Of(X / Q, Y, Z / Q)] += Row[X];
				}
			}
		}
		for (float& One : Thick)
		{
			One /= static_cast<float>(Q * Q); // (a slice's water from front to back; the same across, its cells being as wide as deep)
		}
		// (the light from one side, a little from the front and from above: each cell's own goes on what the last ones let by)
		const auto Lit = [&](float Dx, float Dy, float Dz)
		{
			std::vector<float> L(Thick.size());
			#pragma omp parallel for
			for (int Y = 0; Y < Ly; ++Y)
			{
				for (int Z = 0; Z < Lz; ++Z)
				{
					for (int X = 0; X < Lx; ++X)
					{
						float Sum = 0.35f * Thick[Of(X, Y, Z)], Px = static_cast<float>(X), Py = static_cast<float>(Y), Pz = static_cast<float>(Z);
						for (int K = 0; K < 48; ++K)
						{
							Px += Dx;
							Py += Dy;
							Pz += Dz;
							const int Ix = static_cast<int>(std::lround(Px)), Iy = static_cast<int>(std::lround(Py)), Iz = static_cast<int>(std::lround(Pz));
							if (Ix < 0 || Iy < 0 || Iz < 0 || Ix >= Lx || Iy >= Ly || Iz >= Lz)
							{
								break;
							}
							Sum += Thick[Of(Ix, Iy, Iz)];
						}
						L[Of(X, Y, Z)] = Through(0.55f * Sum);
					}
				}
			}
			return L;
		};
		const std::vector<float> Right = Lit(0.80f, 0.45f, 0.40f), Left = Lit(-0.80f, 0.45f, 0.40f), Above = Lit(0.0f, 0.25f, 0.97f);
		Out.assign(static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u, 0.0f);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int Row = 0; Row < Height; ++Row)
		{
			for (int Col = 0; Col < Width; ++Col)
			{
				float* To = &Out[(static_cast<size_t>(Row) * static_cast<size_t>(Width) + static_cast<size_t>(Col)) * 4u];
				for (int Sub = 0; Sub < 4; ++Sub)
				{
					const int X = 2 * Col + (Sub & 1), Z = S.Nz - 1 - (2 * Row + (Sub >> 1));
					const float Hx = std::clamp((static_cast<float>(X) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lx - 1)), Hz = std::clamp((static_cast<float>(Z) + 0.5f) / static_cast<float>(Q) - 0.5f, 0.0f, static_cast<float>(Lz - 1));
					const int X0 = static_cast<int>(Hx), Z0 = static_cast<int>(Hz), X1 = std::min(X0 + 1, Lx - 1), Z1 = std::min(Z0 + 1, Lz - 1);
					const float Fx = Hx - static_cast<float>(X0), Fz = Hz - static_cast<float>(Z0);
					float Clear = 1.0f, Sum[3] = {};
					for (int Y = Ly - 1; Y >= 0 && Clear > 0.002f; --Y)
					{
						const float Water = S.Box[(static_cast<size_t>(Y) * static_cast<size_t>(S.Nz) + static_cast<size_t>(Z)) * static_cast<size_t>(S.Nx) + static_cast<size_t>(X)];
						if (Water <= 0.0f)
						{
							continue;
						}
						const float Stops = 1.0f - std::exp(-Water);
						const auto Here = [&](const std::vector<float>& L)
						{
							return (L[Of(X0, Y, Z0)] * (1 - Fx) + L[Of(X1, Y, Z0)] * Fx) * (1 - Fz) + (L[Of(X0, Y, Z1)] * (1 - Fx) + L[Of(X1, Y, Z1)] * Fx) * Fz;
						};
						Sum[0] += Clear * Stops * Here(Right);
						Sum[1] += Clear * Stops * Here(Above);
						Sum[2] += Clear * Stops * Here(Left);
						Clear *= 1.0f - Stops;
					}
					for (int C = 0; C < 3; ++C)
					{
						To[C] += 0.25f * Sum[C];
					}
					To[3] += 0.25f * (1.0f - Clear);
				}
			}
		}
	}
}

int main(int Count, char** Said)
{
	const auto Usage = []()
	{
		std::fprintf(stderr, "splash <out file> <a picture's width> <pictures> <seed> [column|fling] [only this picture]\n");
		return 2;
	};
	if (Count < 5)
	{
		return Usage();
	}
	const std::string What = Count > 5 ? Said[5] : "column";
	if (What != "column" && What != "fling")
	{
		return Usage();
	}
	const Kind& Of = What == "fling" ? Fling : Column;
	const int Width = std::atoi(Said[2]), Pictures = std::atoi(Said[3]), Only = Count > 6 ? std::atoi(Said[6]) : -1;
	const uint32_t Seed = static_cast<uint32_t>(std::atoi(Said[4]));
	const std::vector<Lump> All = Throw(Seed, Of);
	const Whirls Air(Seed);
	std::FILE* File = std::fopen(Said[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "%s cannot be written\n", Said[1]);
		return 1;
	}
	Shot S(Of, Width, static_cast<int>(std::lround(static_cast<float>(Width) * Of.Tall / Of.Broad)));
	std::vector<float> Picture;
	for (int I = 0; I < Pictures; ++I)
	{
		if (Only >= 0 && I != Only)
		{
			continue;
		}
		// (closer together while it goes up, further apart as it hangs and falls: TheaterFxCore's WaterPicture and FlingPicture
		// have the same)
		Lay(S, Of, All, Air, Of.When(static_cast<float>(I) / static_cast<float>(Pictures - 1)));
		Take(S, Picture);
		std::fwrite(Picture.data(), sizeof(float), Picture.size(), File);
	}
	std::fclose(File);
	return 0;
}
