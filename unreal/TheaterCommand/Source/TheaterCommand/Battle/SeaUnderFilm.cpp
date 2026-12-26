#include "Battle/SeaUnderFilm.h"

#include <algorithm>
#include <cmath>

namespace SeaUnderFilm
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Turn = 2.0 * Pi;

		/** The same chances every time. */
		struct Luck
		{
			uint64_t At;
			explicit Luck(uint64_t Seed) : At(Seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
			double Unit()
			{
				At += 0x9E3779B97F4A7C15ull;
				uint64_t Z = At;
				Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
				Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
				return static_cast<double>((Z ^ (Z >> 31)) >> 11) / 9007199254740992.0;
			}
		};
		int Round(int A, int N) { return ((A % N) + N) % N; }
		uint8_t Byte(double V) { return static_cast<uint8_t>(std::clamp(V, 0.0, 1.0) * 255.0 + 0.5); }
		double Ease(double A, double B, double X)
		{
			const double T = std::clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		/** Slow noise that repeats and has no grid in it: a few dozen waves that fit the square, each its own way. */
		struct Swell
		{
			struct One { double Kx, Ky, Late, High; };
			std::vector<One> Set;
			double Even = 1.0;
			Swell(double Least, double Most, int Count, Luck& From)
			{
				const int Far = static_cast<int>(std::ceil(Most));
				double Sum = 0.0;
				while (static_cast<int>(Set.size()) < Count)
				{
					const double Kx = std::floor(From.Unit() * (2 * Far + 1)) - Far, Ky = std::floor(From.Unit() * (2 * Far + 1)) - Far, K = std::hypot(Kx, Ky);
					if (K < Least || K > Most) { continue; }
					Set.push_back({ Kx, Ky, Turn * From.Unit(), 1.0 / K });
					Sum += 0.5 / (K * K);
				}
				Even = 1.0 / std::sqrt(Sum);
			}
			/** (0 in the mean, 1 its usual size) */
			double Read(double U, double V) const
			{
				double Sum = 0.0;
				for (const One& W : Set) { Sum += W.High * std::cos(Turn * (W.Kx * U + W.Ky * V) + W.Late); }
				return Sum * Even;
			}
		};
		/** Round heads side by side, that repeat: 1 at a head's middle, 0 where two meet at their farthest. */
		struct Heads
		{
			int Cells;
			std::vector<double> X, Y;
			Heads(int InCells, Luck& From) : Cells(InCells)
			{
				for (int I = 0; I < Cells * Cells; ++I) { X.push_back(From.Unit()); Y.push_back(From.Unit()); }
			}
			double Read(double U, double V) const
			{
				const double Px = U * Cells, Py = V * Cells;
				const int X0 = static_cast<int>(std::floor(Px)), Y0 = static_cast<int>(std::floor(Py));
				double Least = 9.0;
				for (int Dy = -1; Dy <= 1; ++Dy)
				{
					for (int Dx = -1; Dx <= 1; ++Dx)
					{
						const size_t I = static_cast<size_t>(Round(Y0 + Dy, Cells) * Cells + Round(X0 + Dx, Cells));
						const double Ex = X0 + Dx + X[I] - Px, Ey = Y0 + Dy + Y[I] - Py;
						Least = std::min(Least, Ex * Ex + Ey * Ey);
					}
				}
				return std::max(1.0 - Least, 0.0);
			}
		};

		/** A picture's soft copy: each point the mean of those within Reach (it repeats). Two passes. */
		void Blur(std::vector<double>& Of, int Side, int Reach)
		{
			std::vector<double> Next(Of.size());
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				for (int Y = 0; Y < Side; ++Y)
				{
					for (int X = 0; X < Side; ++X)
					{
						double Sum = 0.0;
						for (int K = -Reach; K <= Reach; ++K)
						{
							Sum += Pass == 0 ? Of[static_cast<size_t>(Y * Side + Round(X + K, Side))] : Of[static_cast<size_t>(Round(Y + K, Side) * Side + X)];
						}
						Next[static_cast<size_t>(Y * Side + X)] = Sum / (2 * Reach + 1);
					}
				}
				Of.swap(Next);
			}
		}
	}

	void MakeNets(int Side, std::vector<uint8_t>& OutRgba)
	{
		const size_t Count = static_cast<size_t>(Side) * static_cast<size_t>(Side);
		OutRgba.assign(Count * 4, 128);
		// Forty waves that all fit the square a whole number of times: long ones high, short ones low, and every way.
		struct Wave { double Kx, Ky, High, Late; };
		std::vector<Wave> Waves;
		Luck Deal(19401018u);
		while (Waves.size() < 40)
		{
			const double Kx = std::floor(Deal.Unit() * 25.0) - 12.0, Ky = std::floor(Deal.Unit() * 25.0) - 12.0, K = std::hypot(Kx, Ky);
			if (K < 1.5 || K > 12.0) { continue; }
			Waves.push_back({ Kx, Ky, std::pow(K, -1.55) * (0.6 + 0.8 * Deal.Unit()), Turn * Deal.Unit() });
		}
		double Lean = 0.0;
		for (const Wave& W : Waves) { Lean += 0.5 * W.High * W.High * (W.Kx * W.Kx + W.Ky * W.Ky); }
		Lean = std::sqrt(std::max(Lean, 1e-12)); // (how much the face leans in the mean, in turns)
		// (the sums of sines, a row at a time: each wave's sine goes on by a turn a point)
		const int Fine = 2;
		const int Rays = Side * Fine;
		std::vector<double> Sharp(Count, 0.0), Broad(Count, 0.0);
		std::vector<float> Sx(static_cast<size_t>(Rays)), Sy(static_cast<size_t>(Rays));
		const double SharpBend = 0.078 / Lean, BroadBend = 0.150 / Lean;
		auto Drop = [Side](std::vector<double>& On, double U, double V)
		{
			const double X = U * Side - 0.5, Y = V * Side - 0.5;
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
			const double Fx = X - X0, Fy = Y - Y0;
			On[static_cast<size_t>(Round(Y0, Side) * Side + Round(X0, Side))] += (1 - Fx) * (1 - Fy);
			On[static_cast<size_t>(Round(Y0, Side) * Side + Round(X0 + 1, Side))] += Fx * (1 - Fy);
			On[static_cast<size_t>(Round(Y0 + 1, Side) * Side + Round(X0, Side))] += (1 - Fx) * Fy;
			On[static_cast<size_t>(Round(Y0 + 1, Side) * Side + Round(X0 + 1, Side))] += Fx * Fy;
		};
		for (int Y = 0; Y < Rays; ++Y)
		{
			std::fill(Sx.begin(), Sx.end(), 0.0f);
			std::fill(Sy.begin(), Sy.end(), 0.0f);
			const double V = (Y + 0.5) / Rays;
			for (const Wave& W : Waves)
			{
				const double First = Turn * (W.Kx * 0.5 / Rays + W.Ky * V) + W.Late, Step = Turn * W.Kx / Rays;
				double C = std::cos(First), S = std::sin(First);
				const double Cd = std::cos(Step), Sd = std::sin(Step);
				for (int X = 0; X < Rays; ++X)
				{
					Sx[static_cast<size_t>(X)] += static_cast<float>(W.High * W.Kx * C);
					Sy[static_cast<size_t>(X)] += static_cast<float>(W.High * W.Ky * C);
					const double Next = C * Cd - S * Sd;
					S = S * Cd + C * Sd;
					C = Next;
				}
			}
			for (int X = 0; X < Rays; ++X)
			{
				const double U = (X + 0.5) / Rays, Ax = Sx[static_cast<size_t>(X)], Ay = Sy[static_cast<size_t>(X)];
				Drop(Sharp, U - SharpBend * Ax / 6.0, V - SharpBend * Ay / 6.0);
				Drop(Broad, U - BroadBend * Ax / 6.0, V - BroadBend * Ay / 6.0);
				if (X % Fine == 0 && Y % Fine == 0)
				{
					const size_t P = static_cast<size_t>((Y / Fine) * Side + X / Fine) * 4;
					OutRgba[P + 2] = Byte(0.5 + 0.17 * Ax / Lean);
					OutRgba[P + 3] = Byte(0.5 + 0.17 * Ay / Lean);
				}
			}
		}
		Blur(Sharp, Side, std::max(Side / 512, 1));
		for (int Pass = 0; Pass < 3; ++Pass) { Blur(Broad, Side, std::max(Side / 170, 1)); }
		const double Even = 1.0 / (Fine * Fine);
		for (size_t P = 0; P < Count; ++P)
		{
			OutRgba[P * 4] = Byte(0.25 * Sharp[P] * Even);
			OutRgba[P * 4 + 1] = Byte(0.25 * Broad[P] * Even);
		}
	}

	void MakeFuzz(int Side, std::vector<uint8_t>& OutRgba)
	{
		OutRgba.assign(static_cast<size_t>(Side) * static_cast<size_t>(Side) * 4, 0);
		Luck Deal(19430309u);
		const Heads A(5, Deal), B(11, Deal), C(23, Deal), D(47, Deal);
		const Swell Bends(1.0, 4.0, 14, Deal), Bends2(1.0, 4.0, 14, Deal), Shafts(1.0, 9.0, 40, Deal), Grain(20.0, 60.0, 60, Deal);
		// Single bubbles: a round one in most cells of a grid, each its own size.
		constexpr int Beads = 26;
		struct Bead { double X, Y, R; };
		std::vector<Bead> Set;
		for (int I = 0; I < Beads * Beads; ++I)
		{
			const double Size = Deal.Unit();
			Set.push_back({ Deal.Unit(), Deal.Unit(), Size < 0.35 ? 0.0 : 0.12 + 0.36 * Size * Size * Size });
		}
		for (int Y = 0; Y < Side; ++Y)
		{
			for (int X = 0; X < Side; ++X)
			{
				const double U = (X + 0.5) / Side, V = (Y + 0.5) / Side;
				// (billows: round heads on round heads, bent out of their rows)
				const double Wu = U + 0.0075 * Bends.Read(U, V), Wv = V + 0.0075 * Bends2.Read(U, V);
				const double Billow = 0.42 * A.Read(Wu, Wv) + 0.29 * B.Read(Wu, Wv) + 0.18 * C.Read(Wu, Wv) + 0.11 * D.Read(Wu, Wv);
				double Bubble = 0.0;
				const int Cx = static_cast<int>(U * Beads), Cy = static_cast<int>(V * Beads);
				for (int Dy = -1; Dy <= 1; ++Dy)
				{
					for (int Dx = -1; Dx <= 1; ++Dx)
					{
						const Bead& One = Set[static_cast<size_t>(Round(Cy + Dy, Beads) * Beads + Round(Cx + Dx, Beads))];
						if (One.R <= 0.0) { continue; }
						const double Ex = Cx + Dx + One.X - U * Beads, Ey = Cy + Dy + One.Y - V * Beads, Off = std::hypot(Ex, Ey) / One.R;
						Bubble = std::max(Bubble, Off < 1.0 ? 0.72 + 0.28 * Off * Off : 1.0 - Ease(1.0, 1.35, Off));
					}
				}
				const double Patch = Ease(-1.0, 2.4, Shafts.Read(U, V));
				const size_t P = static_cast<size_t>(Y * Side + X) * 4;
				OutRgba[P] = Byte(0.5 + 1.55 * (Billow - 0.735));
				OutRgba[P + 1] = Byte(Bubble);
				OutRgba[P + 2] = Byte(std::sqrt(Patch));
				OutRgba[P + 3] = Byte(0.5 + 0.2 * Grain.Read(U, V));
			}
		}
	}

	void Tell(const P3& Eye, double T, const Water& Day, const std::vector<Hull>& Hulls, const std::vector<Blow>& Blows, const std::vector<Cloud>& Clouds, Numbers& Out)
	{
		const double Depth = std::max(-Eye.Z, 0.05);
		auto F = [](double V) { return static_cast<float>(V); };
		Out.Eye = { F(Depth), F(std::fmod(T, 4096.0)), F(Day.See), F(Day.Daylight) };
		// (a night at sea is filmed by the moon: high, blue and a third of the day, or nothing at all would be seen of an attack by night)
		// (and an evening with the lens as wide open as it goes)
		const double Moon = 1.0 - Ease(0.05, 0.40, Day.Daylight), Lit = std::max(Day.Daylight + (MoonLight - Day.Daylight) * Moon, DuskLight), High = Day.SunUp + (std::max(Day.SunUp, 52.0) - Day.SunUp) * Moon;
		// The sun under the water: bent toward the upright, so it never stands lower than some 41 degrees up down here.
		const double Up = std::clamp(High, 6.0, 89.0) * Pi / 180.0, Level = std::cos(Up) / 1.333, From = Day.SunFrom * Pi / 180.0;
		Out.Sun = { F(std::sin(From) * Level), F(std::cos(From) * Level), F(std::sqrt(std::max(1.0 - Level * Level, 0.0))), F(Lit * Ease(-2.0, 14.0, High)) };
		// The North Atlantic is green, not blue: by day the light it gives back, by night a cold gray hint of it.
		const double D = std::clamp(Lit, 0.0, 1.0);
		Out.Murk = { F((0.008 + 0.062 * D) * (1.0 - 0.45 * Moon)), F((0.018 + 0.150 * D) * (1.0 - 0.20 * Moon)), F((0.024 + 0.142 * D) * (1.0 + 0.18 * Moon)), F(0.10 + 1.05 * D) };
		// (the film is set brighter the deeper it goes, as a lens is opened: a boat at 100 m is seen by a third of the light, not a twelfth)
		const double Opens = Depth > 1.0 ? 40.0 * (1.0 - std::exp(-Depth / 40.0)) / Depth : 1.0;
		Out.Takes = { F(0.060 * Opens), F(0.021 * Opens), F(0.024 * Opens), F(0.80 * Ease(0.15, 0.6, D) * (1.0 - 0.65 * Ease(12.0, 60.0, Depth))) };
		const double Tile = 9009.0; // (a place where both pictures' tiles begin again, near enough: far from the eye's own)
		Out.Lain = { F(std::fmod(Eye.X, Tile)), F(std::fmod(Eye.Y, Tile)), F(0.42 * Day.Ripples), 0.0f };

		// The hulls whose shade falls nearest, the blows that are brightest here.
		std::vector<std::pair<double, size_t>> Order;
		for (size_t I = 0; I < Hulls.size(); ++I)
		{
			const double Gap = std::hypot(Hulls[I].Mid.X - Eye.X, Hulls[I].Mid.Y - Eye.Y) - 0.5 * Hulls[I].Long;
			if (Gap < 2.5 * Day.See) { Order.push_back({ Gap, I }); }
		}
		std::sort(Order.begin(), Order.end());
		for (size_t K = 0; K < 4; ++K)
		{
			Out.HullA[K] = {};
			Out.HullB[K] = { 0.0f, 1.0f, 1.0f, 0.0f };
			if (K < Order.size())
			{
				const Hull& H = Hulls[Order[K].second];
				Out.HullA[K] = { F(H.Mid.X - Eye.X), F(H.Mid.Y - Eye.Y), F(H.Mid.Z), F(0.5 * H.Long) };
				Out.HullB[K] = { F(std::sin(H.Heading * Pi / 180.0)), F(std::cos(H.Heading * Pi / 180.0)), F(0.5 * H.Beam), F(H.Foam) };
			}
		}
		Order.clear();
		for (size_t I = 0; I < Blows.size(); ++I)
		{
			const double Gap = std::hypot(Blows[I].At.X - Eye.X, std::hypot(Blows[I].At.Y - Eye.Y, Blows[I].At.Z - Eye.Z));
			if (Blows[I].Light > 0.0) { Order.push_back({ -Blows[I].Light * std::exp(-3.0 * Gap / Day.See) / (1.0 + Gap), I }); }
		}
		std::sort(Order.begin(), Order.end());
		for (size_t K = 0; K < 3; ++K)
		{
			Out.Blows[K] = {};
			if (K < Order.size())
			{
				const Blow& B = Blows[Order[K].second];
				Out.Blows[K] = { F(B.At.X - Eye.X), F(B.At.Y - Eye.Y), F(B.At.Z - Eye.Z), F(B.Light) };
			}
		}
		// The clouds: those that show most, laid the farthest first.
		struct Near { double Off, Shows; size_t I; };
		std::vector<Near> Shown;
		for (size_t I = 0; I < Clouds.size(); ++I)
		{
			const Cloud& C = Clouds[I];
			const P3 Ab(C.B.X - C.A.X, C.B.Y - C.A.Y, C.B.Z - C.A.Z), Ae(Eye.X - C.A.X, Eye.Y - C.A.Y, Eye.Z - C.A.Z);
			const double L2 = Ab.X * Ab.X + Ab.Y * Ab.Y + Ab.Z * Ab.Z, U = L2 > 1e-9 ? std::clamp((Ab.X * Ae.X + Ab.Y * Ae.Y + Ab.Z * Ae.Z) / L2, 0.0, 1.0) : 0.0;
			const double Off = std::hypot(Ae.X - U * Ab.X, std::hypot(Ae.Y - U * Ab.Y, Ae.Z - U * Ab.Z));
			if (C.Thick <= 0.01 || Off > 2.2 * Day.See) { continue; }
			const double Mid = std::hypot(Eye.X - 0.5 * (C.A.X + C.B.X), std::hypot(Eye.Y - 0.5 * (C.A.Y + C.B.Y), Eye.Z - 0.5 * (C.A.Z + C.B.Z)));
			Shown.push_back({ Mid, C.Thick * (std::max(C.Ra, C.Rb) + 0.1 * std::sqrt(L2)) / (1.0 + Off) * std::exp(-2.0 * Off / Day.See), I });
		}
		std::sort(Shown.begin(), Shown.end(), [](const Near& L, const Near& R) { return L.Shows != R.Shows ? L.Shows > R.Shows : L.I < R.I; });
		if (Shown.size() > static_cast<size_t>(CloudsMost)) { Shown.resize(static_cast<size_t>(CloudsMost)); }
		std::sort(Shown.begin(), Shown.end(), [](const Near& L, const Near& R) { return L.Off != R.Off ? L.Off > R.Off : L.I < R.I; });
		const size_t Row = static_cast<size_t>(CloudsMost);
		Out.Clouds.assign(Row * Row, Four{});
		for (size_t K = 0; K < Shown.size(); ++K)
		{
			const Cloud& C = Clouds[Shown[K].I];
			// (a ball of one place is given a little height, so that its pattern has a way to lie)
			const double Least = 0.3 * std::max(C.Ra, C.Rb) - std::hypot(C.B.X - C.A.X, std::hypot(C.B.Y - C.A.Y, C.B.Z - C.A.Z));
			Out.Clouds[K] = { F(C.A.X - Eye.X), F(C.A.Y - Eye.Y), F(C.A.Z - Eye.Z - std::max(Least, 0.0)), F(C.Ra) };
			Out.Clouds[Row + K] = { F(C.B.X - Eye.X), F(C.B.Y - Eye.Y), F(C.B.Z - Eye.Z), F(C.Rb) };
			Out.Clouds[2 * Row + K] = { F(C.Thick), F(C.Luck), F(C.Dark), F(C.Beads) };
		}
		Out.Lain.W = F(static_cast<double>(Shown.size()));
	}

	namespace
	{
		P3 Fore(double Heading) { return P3(std::sin(Heading * Pi / 180.0), std::cos(Heading * Pi / 180.0), 0.0); }
		P3 By(const P3& From, const P3& Way, double Far, double Up = 0.0) { return P3(From.X + Way.X * Far, From.Y + Way.Y * Far, From.Z + Way.Z * Far + Up); }
		/** (nothing of a cloud stands over the sea: it flattens out under the face) */
		P3 Under(P3 At, double Round) { At.Z = std::min(At.Z, -0.35 * Round); return At; }
	}

	void LayTubeAir(const P3& Muzzle, double Heading, double Since, double Luck, std::vector<Cloud>& Out)
	{
		if (Since < 0.0 || Since > 9.0) { return; }
		const P3 Way = Fore(Heading);
		const double Out1 = 1.0 - std::exp(-Since * 2.4), Gone = 1.0 - Ease(3.5, 9.0, Since);
		// The first gulp: thrown ahead, stopped by the water, then climbing past the bow as it tears.
		{
			const double R = 0.45 + 1.25 * Out1 + 0.16 * Since, Up = 0.30 * Since * Since / (1.0 + 0.18 * Since);
			Cloud C;
			C.A = Under(By(Muzzle, Way, 0.5 + 2.2 * Out1, Up * 0.7), R);
			C.B = Under(By(Muzzle, Way, 1.4 + 5.2 * Out1, Up), R);
			C.Ra = R; C.Rb = R * 0.72;
			C.Thick = 1.5 * Gone * Ease(0.0, 0.12, Since); C.Luck = Luck; C.Beads = 0.9;
			Out.push_back(C);
		}
		// What bubbles on out of the open tube, up along the bow.
		if (Since > 0.35)
		{
			const double S = Since - 0.35, Up = std::min(1.5 * S, 7.0);
			Cloud C;
			C.A = Under(By(Muzzle, Way, 0.3), 0.3);
			C.B = Under(By(Muzzle, Way, 0.6 + 0.35 * S, Up), 0.9);
			C.Ra = 0.32; C.Rb = 0.55 + 0.22 * S;
			C.Thick = 1.05 * Gone * Ease(0.0, 0.5, S) * (1.0 - 0.5 * Ease(1.5, 5.0, S)); C.Luck = Luck + 0.37; C.Beads = 1.0;
			Out.push_back(C);
		}
	}

	void LayTrail(const P3& Tail, double Heading, double Ran, double Speed, double Luck, std::vector<Cloud>& Out)
	{
		if (Ran < 0.4) { return; }
		const P3 Way = Fore(Heading);
		static constexpr double Ends[] = { 0.0, 7.0, 24.0, 62.0, 130.0 };
		const double V = std::max(Speed, 4.0);
		auto Rises = [V](double Back) { const double Age = Back / V; return 0.55 * Age + 0.05 * Age * Age; };
		auto Wide = [V](double Back) { const double Age = Back / V; return 0.13 + 0.19 * std::pow(Age, 0.7) + 0.02 * Back * std::exp(-Back / 6.0); };
		for (int K = 0; K < 4; ++K)
		{
			if (Ran <= Ends[K]) { break; }
			const double To = std::min(Ends[K + 1], Ran);
			Cloud C;
			C.Ra = Wide(Ends[K]); C.Rb = Wide(To);
			C.A = Under(By(Tail, Way, -Ends[K], Rises(Ends[K])), C.Ra);
			C.B = Under(By(Tail, Way, -To, Rises(To)), C.Rb);
			C.Thick = 1.15 - 0.17 * K;
			C.Luck = Luck + 0.21 * K;
			C.Beads = 0.7;
			Out.push_back(C);
		}
	}

	void LayScrews(const P3& Stern, double Heading, double Speed, double Hard, double Aside, double Luck, std::vector<Cloud>& Out)
	{
		if (Hard <= 0.02) { return; }
		// (a rope of torn water off each screw, begun round its blades, whose own turning nothing else shows: soon one broad
		// cloud that lies on the way she came and thins out)
		const P3 Way = Fore(Heading), Right(Way.Y, -Way.X, 0.0);
		const double Long = std::clamp(Speed * 5.0, 6.0, 70.0);
		const P3 Joins = Under(By(Stern, Way, -0.30 * Long, 0.05 * Long), 1.6);
		const int Screws = Aside > 0.1 ? 2 : 1;
		for (int K = 0; K < Screws; ++K)
		{
			const double Off = Screws == 1 ? 0.0 : K == 0 ? Aside : -Aside;
			Cloud C;
			C.A = P3(Stern.X + Right.X * Off, Stern.Y + Right.Y * Off, Stern.Z);
			C.B = P3(Joins.X + Right.X * Off * 0.8, Joins.Y + Right.Y * Off * 0.8, Joins.Z);
			C.Ra = 0.45 + (Screws == 2 ? 0.75 : 0.45) * Hard; C.Rb = 0.95 + 0.95 * Hard;
			C.Thick = 0.50 + 0.70 * Hard; C.Luck = Luck + 0.29 * K; C.Beads = 0.7;
			Out.push_back(C);
		}
		Cloud D;
		D.A = Joins; D.Ra = 1.0 + 1.3 * Hard;
		D.B = Under(By(Stern, Way, -Long, 0.14 * Long), 2.2);
		D.Rb = 1.9 + 2.3 * Hard;
		D.Thick = 0.26 + 0.42 * Hard; D.Luck = Luck + 0.43; D.Beads = 0.7;
		Out.push_back(D);
	}

	double GlobeOf(double Charge, double Depth) { return 3.36 * std::cbrt(Charge / (std::max(Depth, 1.0) + 10.0)); }
	double BeatOf(double Charge, double Depth) { return 2.11 * std::cbrt(Charge) / std::pow(std::max(Depth, 1.0) + 10.0, 5.0 / 6.0); }

	namespace
	{
		double Luck01(double Luck, int Which) { return ConvoyLook::Hash01(static_cast<uint64_t>(std::fabs(Luck) * 1e6) * 7919ull + static_cast<uint64_t>(Which) * 104729ull); }
		/** Evenly spread ways out of a middle, turned by its luck (K of Of). */
		P3 WayOut(double Luck, int K, int Of)
		{
			const double Z = 1.0 - 2.0 * (K + 0.5) / Of, Flat = std::sqrt(std::max(1.0 - Z * Z, 0.0)), Turn1 = 2.39996323 * K + 6.2831853 * Luck01(Luck, 11);
			return P3(Flat * std::cos(Turn1), Flat * std::sin(Turn1), Z);
		}
		Cloud Roll(const P3& A, const P3& B, double Ra, double Rb, double Thick, double Luck, double Beads)
		{
			Ra = std::max(Ra, 0.02); Rb = std::max(Rb, 0.02);
			Cloud C;
			C.A = Under(A, Ra); C.B = Under(B, Rb);
			C.Ra = Ra; C.Rb = Rb; C.Thick = Thick; C.Luck = Luck - std::floor(Luck); C.Beads = Beads;
			return C;
		}
	}

	void LayBurst(const P3& At, double Since, double Charge, double Luck, int Heads, std::vector<Cloud>& Out, std::vector<Blow>& OutBlows)
	{
		if (Since < 0.0 || Since > 26.0) { return; }
		// (drawn a third larger and half as long again as the sums have it: at the true size and speed it is over before the eye has found it)
		const double Depth = std::max(-At.Z, 1.0), Most = 1.35 * GlobeOf(Charge, Depth), Beat = 1.5 * BeatOf(Charge, Depth);
		// The light: a white flash gone in a tenth of a second, the burning gas through the first swelling, a spark as it falls in.
		const double Flash = std::exp(-Since / 0.05), Burns = std::exp(-Since / (0.42 * Beat)), Falls = std::exp(-std::pow((Since - Beat) / (0.07 * Beat + 0.01), 2.0));
		const double Light = std::cbrt(Charge / 136.0) * (70.0 * Flash + 9.0 * Burns + 7.0 * Falls);
		// (it climbs: hardly at all while it is large, fast as it falls in, then as a cloud does)
		const double Climbs = (Since < Beat ? 0.5 * Most * std::pow(Since / Beat, 3.0) : 0.5 * Most + 2.6 * std::pow(Since - Beat, 0.82));
		const P3 Mid(At.X, At.Y, At.Z + Climbs);
		if (Light > 0.05) { OutBlows.push_back({ P3(Mid.X, Mid.Y, std::min(Mid.Z, -0.5)), Light }); }
		// The globe: swells and falls in, half as large the second time, and then is a cloud.
		double Round = 0.0, Solid = 1.0;
		if (Since < Beat) { Round = Most * std::pow(std::max(std::sin(Pi * std::clamp(Since / Beat, 0.0, 1.0)), 0.0), 0.42); Round = std::max(Round, (Since > 0.5 * Beat ? 0.52 : 0.05) * Most); }
		else if (Since < 1.8 * Beat) { Round = Most * (0.52 + 0.34 * std::sin(Pi * (Since - Beat) / (0.8 * Beat))); }
		else { const double S = Since - 1.8 * Beat; Round = Most * (0.52 + 0.50 * (1.0 - std::exp(-S * 0.9)) + 0.05 * S); Solid = 1.0 - 0.55 * Ease(0.5, 6.0, S); }
		const double Gone = 1.0 - Ease(11.0, 26.0, Since);
		const bool bHeads = Heads > 0;
		Out.push_back(Roll(P3(Mid.X, Mid.Y, Mid.Z - 0.18 * Round), P3(Mid.X, Mid.Y, Mid.Z + 0.32 * Round), Round * (bHeads ? 0.74 : 0.92), Round * (bHeads ? 0.80 : 1.0), 1.9 * Solid * Gone, Luck, Since < Beat ? 0.15 : 0.8));
		// Its heads: the globe is never smooth, it is thrown out unevenly, and falls in and tears unevenly.
		for (int K = 0; K < Heads; ++K)
		{
			const P3 Way = WayOut(Luck, K, Heads);
			const double Goes = 0.72 + 0.62 * Luck01(Luck, 20 + K), Fat = 0.40 + 0.22 * Luck01(Luck, 40 + K);
			// (those that point up run on ahead once it is a cloud)
			const double Ahead = 1.0 + 0.35 * std::max(Way.Z, 0.0) * Ease(Beat, Beat + 2.0, Since);
			Out.push_back(Roll(By(Mid, Way, 0.42 * Round), By(Mid, Way, Goes * Ahead * Round), Fat * Round, 0.62 * Fat * Round, 1.55 * Solid * Gone, Luck + 0.137 * (K + 1), Since < Beat ? 0.35 : 0.9));
		}
		// The fingers: hot gas shot out ahead of the globe and stopped by the water.
		for (int K = 0; K < Heads && Since < 1.6; ++K)
		{
			if (K % 2 == 1) { continue; }
			const P3 Way = WayOut(Luck + 0.5, K, Heads);
			const double Far = Most * (1.05 + 0.5 * Luck01(Luck, 60 + K)) * (1.0 - std::exp(-Since / 0.09));
			Out.push_back(Roll(By(At, Way, 0.45 * Far), By(At, Way, Far, 0.3 * Since), 0.17 * Most, 0.09 * Most, 1.0 * (1.0 - Ease(0.12, 0.85, Since)), Luck + 0.29 * (K + 1), 1.0));
		}
		// What it leaves under it: a torn stalk of bubbles from the place of the burst up to the cloud.
		if (Since > Beat)
		{
			const double S = Since - Beat;
			Out.push_back(Roll(P3(At.X, At.Y, At.Z + 0.35 * std::max(S - 1.5, 0.0)), P3(Mid.X, Mid.Y, Mid.Z - 0.18 * Round), Most * (0.16 + 0.10 * Ease(0.0, 4.0, S)), Round * 0.62, 1.0 * Ease(0.0, 0.8, S) * (1.0 - 0.6 * Ease(3.0, 12.0, S)) * Gone, Luck + 0.61, 1.0));
		}
	}

	void LayStrike(const P3& At, const P3& Off, const P3& Fore1, double Since, double Charge, double Luck, std::vector<Cloud>& Out, std::vector<Blow>& OutBlows)
	{
		if (Since < 0.0 || Since > 60.0) { return; }
		const double Most = 0.92 * GlobeOf(Charge, std::max(-At.Z, 1.0));
		// The light: the flash, then the fire in the hole, dimmer and redder as the sea comes in on it.
		const double Light = std::cbrt(Charge / 136.0) * (78.0 * std::exp(-Since / 0.055) + 13.0 * std::exp(-Since / 0.42));
		if (Light > 0.05) { OutBlows.push_back({ By(At, Off, 0.8 + 0.22 * Most * Ease(0.0, 0.3, Since)), Light }); }
		// The gas: out from her side in a third of a second, up through the face, then a torn white mass that hangs and thins there.
		const double Swells = 1.0 - std::exp(-Since / 0.12), Round = Most * (Swells - 0.22 * Ease(0.7, 2.2, Since) + 0.012 * Since);
		const double Gone = 1.0 - Ease(8.0, 24.0, Since), Rises = 2.2 * Ease(0.4, 3.0, Since);
		if (Gone > 0.01)
		{
			const P3 Mid = By(At, Off, 0.42 * Round, Rises);
			Out.push_back(Roll(P3(Mid.X, Mid.Y, Mid.Z - 0.2 * Round), P3(Mid.X, Mid.Y, Mid.Z + 0.2 * Round), 0.66 * Round, 0.72 * Round, 1.8 * Gone, Luck, 0.4));
			for (int K = 0; K < 7; ++K)
			{
				P3 Way = WayOut(Luck, K, 7);
				// (her side stands in the way of half of them: those are thrown back out along it)
				const double In = Way.X * Off.X + Way.Y * Off.Y;
				if (In < 0.15) { Way.X += Off.X * (0.3 - In); Way.Y += Off.Y * (0.3 - In); }
				const double Goes = 0.78 + 0.62 * Luck01(Luck, 20 + K), Fat = 0.36 + 0.22 * Luck01(Luck, 40 + K);
				Out.push_back(Roll(By(Mid, Way, 0.40 * Round), By(Mid, Way, Goes * Round), Fat * Round, 0.60 * Fat * Round, 1.5 * Gone, Luck + 0.137 * (K + 1), 0.6));
			}
			// (white on the face, driven out over it both ways along her)
			const double Wide = 5.0 + 15.0 * (1.0 - std::exp(-Since * 1.1));
			Out.push_back(Roll(By(P3(At.X, At.Y, -0.5), Fore1, Wide, 0.0), By(P3(At.X + Off.X * 3.0, At.Y + Off.Y * 3.0, -0.5), Fore1, -Wide, 0.0), 2.2 + 0.12 * Wide, 2.2 + 0.12 * Wide, 1.3 * Ease(0.05, 0.5, Since) * Gone, Luck + 0.71, 0.8));
		}
		// The fingers.
		for (int K = 0; K < 5 && Since < 1.7; ++K)
		{
			P3 Way = WayOut(Luck + 0.5, K, 5);
			const double In = Way.X * Off.X + Way.Y * Off.Y;
			if (In < 0.1) { Way.X += Off.X * (0.3 - In); Way.Y += Off.Y * (0.3 - In); }
			Way.Z = -std::fabs(Way.Z) * 0.8 - 0.1;
			const double Far = Most * (1.15 + 0.6 * Luck01(Luck, 60 + K)) * (1.0 - std::exp(-Since / 0.10));
			Out.push_back(Roll(By(At, Way, 0.4 * Far), By(At, Way, Far, 0.4 * Since), 0.17 * Most, 0.09 * Most, 1.0 * (1.0 - Ease(0.12, 0.9, Since)), Luck + 0.29 * (K + 1), 1.0));
		}
		// The thrown water comes back: white plunges driven down through the face, each stopped and climbing again.
		for (int K = 0; K < 5; ++K)
		{
			const double S = Since - (1.5 + 0.55 * K + 0.5 * Luck01(Luck, 80 + K));
			if (S <= 0.0 || S > 9.0) { continue; }
			const double Down = (5.0 + 5.0 * Luck01(Luck, 90 + K)) * (1.0 - std::exp(-S * 1.5)) * (1.0 - 0.5 * Ease(2.5, 9.0, S));
			const P3 Top = By(By(P3(At.X, At.Y, -0.6), Off, 2.0 + 11.0 * Luck01(Luck, 100 + K)), Fore1, 26.0 * (Luck01(Luck, 110 + K) - 0.5));
			Out.push_back(Roll(Top, P3(Top.X, Top.Y, -0.6 - Down), 1.5 + 0.18 * S, 0.8 + 0.12 * S, 1.35 * (1.0 - Ease(3.0, 9.0, S)), Luck + 0.173 * (K + 2), 1.0));
		}
		// Out of the hole: air in a torn curtain up her side, and her oil and coal dust, black, hanging and sinking.
		if (Since > 0.6)
		{
			const double S = Since - 0.6, Much = Ease(0.0, 1.4, S) * (1.0 - Ease(34.0, 59.0, S));
			Out.push_back(Roll(By(At, Off, 0.6), By(P3(At.X, At.Y, -0.6), Off, 1.6), 1.1, 2.0, 1.1 * Much, Luck + 0.43, 1.0));
			Cloud D = Roll(By(At, Off, 1.0, -0.6), By(By(At, Off, 2.0 + 1.1 * std::min(S, 9.0), -0.5 - 0.42 * std::min(S, 14.0)), Fore1, -0.5 * std::min(S, 12.0)), 1.1 + 0.05 * std::min(S, 20.0), 1.6 + 0.26 * std::min(S, 14.0), 1.05 * Much * (1.0 - 0.6 * Ease(12.0, 40.0, S)), Luck + 0.87, 0.0);
			D.Dark = 0.9;
			Out.push_back(D);
		}
	}

	namespace
	{
		struct Shape
		{
			std::vector<Corner>& Out;
			float R = 0.2f, G = 0.2f, B = 0.2f;
			void Ink(double InR, double InG, double InB) { R = static_cast<float>(InR); G = static_cast<float>(InG); B = static_cast<float>(InB); }
			void Tri(const Corner& A, const Corner& C, const Corner& D) { Out.push_back(A); Out.push_back(C); Out.push_back(D); }
			Corner At(const P3& P, const P3& N) const { return Corner{ P, N, R, G, B }; }
			/** A turned body along x: its stations from aft to fore, each how far ahead and how wide. */
			void Turned(const std::vector<std::pair<double, double>>& Stations, int Sides)
			{
				for (size_t I = 0; I + 1 < Stations.size(); ++I)
				{
					const double X0 = Stations[I].first, R0 = Stations[I].second, X1 = Stations[I + 1].first, R1 = Stations[I + 1].second;
					const double Lean = R0 - R1, Run = std::max(X1 - X0, 1e-6), L = std::hypot(Lean, Run);
					for (int K = 0; K < Sides; ++K)
					{
						const double A = Turn * K / Sides, C = Turn * (K + 1) / Sides;
						auto Put = [&](double X, double Rad, double W) { return At(P3(X, Rad * std::cos(W), Rad * std::sin(W)), P3(Lean / L, Run / L * std::cos(W), Run / L * std::sin(W))); };
						Tri(Put(X0, R0, A), Put(X1, R1, A), Put(X1, R1, C));
						Tri(Put(X0, R0, A), Put(X1, R1, C), Put(X0, R0, C));
					}
				}
			}
			/** A thin plate, seen from both sides. */
			void Plate(const P3& A, const P3& C, const P3& D, const P3& E)
			{
				const P3 U(C.X - A.X, C.Y - A.Y, C.Z - A.Z), V(E.X - A.X, E.Y - A.Y, E.Z - A.Z);
				P3 N(U.Y * V.Z - U.Z * V.Y, U.Z * V.X - U.X * V.Z, U.X * V.Y - U.Y * V.X);
				const double L = std::max(std::sqrt(N.X * N.X + N.Y * N.Y + N.Z * N.Z), 1e-9);
				N = P3(N.X / L, N.Y / L, N.Z / L);
				const P3 M(-N.X, -N.Y, -N.Z);
				Tri(At(A, N), At(C, N), At(D, N)); Tri(At(A, N), At(D, N), At(E, N));
				Tri(At(A, M), At(D, M), At(C, M)); Tri(At(A, M), At(E, M), At(D, M));
			}
		};
	}

	void MakeFish(double InTurn, std::vector<Corner>& Out)
	{
		Out.clear();
		Shape S{ Out };
		const double H = 0.5 * FishLong, Rad = FishRound;
		// The body: bare steel, darker at its seams; the warhead a duller gray, the pistol brass at its tip.
		S.Ink(0.235, 0.250, 0.255);
		S.Turned({ { -H + 0.62, 0.075 }, { -H + 0.95, 0.150 }, { -H + 1.35, 0.222 }, { -H + 1.85, 0.258 }, { -H + 2.25, Rad }, { -0.42, Rad } }, 28);
		S.Ink(0.075, 0.080, 0.085);
		S.Turned({ { -0.42, Rad + 0.004 }, { -0.36, Rad + 0.004 } }, 28);
		S.Ink(0.255, 0.268, 0.270);
		S.Turned({ { -0.36, Rad }, { H - 1.95, Rad } }, 28);
		S.Ink(0.075, 0.080, 0.085);
		S.Turned({ { H - 1.95, Rad + 0.004 }, { H - 1.88, Rad + 0.004 } }, 28);
		S.Ink(0.115, 0.120, 0.110);
		S.Turned({ { H - 1.88, Rad }, { H - 0.55, Rad }, { H - 0.34, 0.250 }, { H - 0.18, 0.205 }, { H - 0.08, 0.140 }, { H - 0.045, 0.075 } }, 28);
		S.Ink(0.34, 0.235, 0.085);
		S.Turned({ { H - 0.045, 0.072 }, { H + 0.03, 0.055 }, { H + 0.07, 0.022 }, { H + 0.075, 0.0 } }, 14);
		// Four fins with their rudders, and the two screws.
		S.Ink(0.200, 0.212, 0.216);
		for (int K = 0; K < 4; ++K)
		{
			const double A = Turn * K / 4.0, Cy = std::cos(A), Cz = std::sin(A);
			auto P = [&](double X, double R) { return P3(X, R * Cy, R * Cz); };
			S.Plate(P(-H + 0.42, 0.06), P(-H + 1.55, 0.18), P(-H + 1.12, Rad), P(-H + 0.42, Rad));
		}
		S.Ink(0.40, 0.27, 0.10);
		for (int Disc = 0; Disc < 2; ++Disc)
		{
			const double X = -H + 0.30 - 0.22 * Disc, Way = Disc == 0 ? 1.0 : -1.0, First = InTurn * Pi / 180.0 * Way;
			S.Turned({ { X - 0.09, 0.030 }, { X + 0.09, 0.055 } }, 12);
			for (int K = 0; K < 4; ++K)
			{
				const double A = First + Turn * K / 4.0, Wide = 0.30;
				auto P = [&](double Rad2, double Off, double Fore) { return P3(X + Fore * Way, Rad2 * std::cos(A + Off), Rad2 * std::sin(A + Off)); };
				S.Plate(P(0.05, -Wide, -0.05), P(0.235, -Wide * 0.75, -0.06), P(0.235, Wide * 0.75, 0.06), P(0.05, Wide, 0.05));
			}
		}
	}

	void MakeScrap(int Which, std::vector<Corner>& Out)
	{
		Out.clear();
		Shape S{ Out };
		if (Which == 0)
		{
			// A shell plate, its lower half still in red lead, bent across, an edge torn, a frame's stump on its back.
			const P3 Edge[4][2] = { { P3(-0.62, -0.40, 0.10), P3(-0.55, 0.46, 0.12) }, { P3(-0.20, -0.50, -0.02), P3(-0.14, 0.38, 0.0) }, { P3(0.24, -0.44, 0.02), P3(0.30, 0.50, 0.04) }, { P3(0.66, -0.30, 0.24), P3(0.52, 0.24, 0.20) } };
			for (int K = 0; K < 3; ++K)
			{
				if (K == 0) { S.Ink(0.20, 0.045, 0.030); } else { S.Ink(0.15, 0.16, 0.16); }
				S.Plate(Edge[K][0], Edge[K + 1][0], Edge[K + 1][1], Edge[K][1]);
			}
			S.Ink(0.07, 0.06, 0.055);
			S.Plate(P3(-0.05, -0.46, 0.0), P3(-0.02, 0.40, 0.02), P3(-0.02, 0.40, 0.17), P3(-0.05, -0.10, 0.19));
		}
		else if (Which == 1)
		{
			S.Ink(0.10, 0.09, 0.08);
			S.Turned({ { -0.80, 0.0 }, { -0.80, 0.055 }, { 0.10, 0.055 }, { 0.10, 0.085 }, { 0.16, 0.085 }, { 0.16, 0.055 }, { 0.72, 0.050 }, { 0.78, 0.0 } }, 8);
		}
		else
		{
			// A hatch board: three planks and their irons.
			for (int K = 0; K < 3; ++K)
			{
				const double Y = -0.36 + 0.25 * K, Tone = 0.8 + 0.2 * K;
				S.Ink(0.24 * Tone, 0.17 * Tone, 0.10 * Tone);
				S.Plate(P3(-0.72, Y, 0.0), P3(0.70 - 0.13 * (K % 2), Y, 0.0), P3(0.70 - 0.05 * K, Y + 0.23, 0.0), P3(-0.72, Y + 0.23, 0.0));
			}
			S.Ink(0.06, 0.06, 0.06);
			S.Plate(P3(-0.50, -0.38, 0.02), P3(-0.42, -0.38, 0.02), P3(-0.42, 0.40, 0.02), P3(-0.50, 0.40, 0.02));
		}
	}

	void MakeDrum(std::vector<Corner>& Out)
	{
		Out.clear();
		Shape S{ Out };
		// (dark gray steel: a welded can with a rolled rim at each end and two hoops, its ends dished, the pistol's brass in one
		// and the primer's cap in the other)
		const double H = 0.355, Rad = 0.23;
		S.Ink(0.060, 0.065, 0.062);
		S.Turned({ { -H - 0.004, 0.0 }, { -H - 0.003, 0.050 }, { -H + 0.016, 0.054 }, { -H + 0.022, 0.185 }, { -H + 0.002, 0.205 }, { -H + 0.002, Rad + 0.012 }, { -H + 0.035, Rad + 0.012 }, { -H + 0.037, Rad },
			{ -0.130, Rad }, { -0.126, Rad + 0.009 }, { -0.104, Rad + 0.009 }, { -0.100, Rad }, { 0.100, Rad }, { 0.104, Rad + 0.009 }, { 0.126, Rad + 0.009 }, { 0.130, Rad },
			{ H - 0.037, Rad }, { H - 0.035, Rad + 0.012 }, { H - 0.002, Rad + 0.012 }, { H - 0.002, 0.205 }, { H - 0.022, 0.185 } }, 32);
		S.Turned({ { H - 0.022, 0.185 }, { H - 0.018, 0.095 }, { H - 0.017, 0.0 } }, 32);
		S.Ink(0.20, 0.13, 0.045);
		S.Turned({ { H - 0.018, 0.078 }, { H + 0.012, 0.074 }, { H + 0.013, 0.045 }, { H + 0.004, 0.042 }, { H + 0.003, 0.0 } }, 20);
	}
}
