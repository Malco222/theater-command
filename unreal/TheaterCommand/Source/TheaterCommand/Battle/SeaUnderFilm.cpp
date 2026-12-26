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
		// The sun under the water: bent toward the upright, so it never stands lower than some 41 degrees up down here.
		const double Up = std::clamp(Day.SunUp, 6.0, 89.0) * Pi / 180.0, Level = std::cos(Up) / 1.333, From = Day.SunFrom * Pi / 180.0;
		Out.Sun = { F(std::sin(From) * Level), F(std::cos(From) * Level), F(std::sqrt(std::max(1.0 - Level * Level, 0.0))), F(Day.Daylight * Ease(-2.0, 14.0, Day.SunUp)) };
		// The North Atlantic is green, not blue: by day the light it gives back, by night a cold gray hint of it.
		const double D = std::clamp(Day.Daylight, 0.0, 1.0);
		Out.Murk = { F(0.008 + 0.062 * D), F(0.018 + 0.150 * D), F(0.024 + 0.142 * D), F(0.10 + 1.05 * D) };
		Out.Takes = { F(0.060), F(0.021), F(0.024), F(0.80 * Ease(0.15, 0.6, D) * (1.0 - 0.65 * Ease(12.0, 60.0, Depth))) };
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

	void LayScrews(const P3& Stern, double Heading, double Speed, double Hard, double Luck, std::vector<Cloud>& Out)
	{
		if (Hard <= 0.02) { return; }
		const P3 Way = Fore(Heading);
		const double Long = std::clamp(Speed * 5.0, 6.0, 70.0);
		Cloud C;
		C.A = Stern;
		C.B = Under(By(Stern, Way, -0.4 * Long, 0.05 * Long), 1.6);
		C.Ra = 0.55 + 0.6 * Hard; C.Rb = 1.0 + 1.0 * Hard;
		C.Thick = 0.55 + 0.75 * Hard; C.Luck = Luck; C.Beads = 0.7;
		Out.push_back(C);
		Cloud D = C;
		D.A = C.B; D.Ra = C.Rb;
		D.B = Under(By(Stern, Way, -Long, 0.14 * Long), 2.2);
		D.Rb = 1.6 + 1.9 * Hard;
		D.Thick = 0.35 + 0.5 * Hard; D.Luck = Luck + 0.43;
		Out.push_back(D);
	}

	double GlobeOf(double Charge, double Depth) { return 3.36 * std::cbrt(Charge / (std::max(Depth, 1.0) + 10.0)); }
	double BeatOf(double Charge, double Depth) { return 2.11 * std::cbrt(Charge) / std::pow(std::max(Depth, 1.0) + 10.0, 5.0 / 6.0); }

	void LayBurst(const P3& At, double Since, double Charge, double Luck, std::vector<Cloud>& Out, std::vector<Blow>& OutBlows)
	{
		if (Since < 0.0 || Since > 26.0) { return; }
		const double Depth = std::max(-At.Z, 1.0), Most = GlobeOf(Charge, Depth), Beat = BeatOf(Charge, Depth);
		// The light: a white flash gone in a tenth of a second, the burning gas through the first swelling, a spark as it falls in.
		const double Flash = std::exp(-Since / 0.055), Burns = std::exp(-Since / (0.95 * Beat)), Falls = std::exp(-std::pow((Since - Beat) / (0.07 * Beat + 0.01), 2.0));
		const double Light = std::cbrt(Charge / 136.0) * (62.0 * Flash + 15.0 * Burns + 8.0 * Falls);
		// (it climbs: hardly at all while it is large, fast as it falls in, then as a cloud does)
		const double Climbs = (Since < Beat ? 0.5 * Most * std::pow(Since / Beat, 3.0) : 0.5 * Most + 2.6 * std::pow(Since - Beat, 0.82));
		const P3 Mid(At.X, At.Y, At.Z + Climbs);
		if (Light > 0.05) { OutBlows.push_back({ P3(Mid.X, Mid.Y, std::min(Mid.Z, -0.5)), Light }); }
		// The globe: swells and falls in, half as large the second time, and then is a cloud.
		double Round = 0.0, Solid = 1.0;
		if (Since < Beat) { Round = Most * std::pow(std::max(std::sin(Pi * std::clamp(Since / Beat, 0.0, 1.0)), 0.0), 0.42); Round = std::max(Round, (Since > 0.5 * Beat ? 0.38 : 0.05) * Most); }
		else if (Since < 1.8 * Beat) { Round = Most * (0.38 + 0.34 * std::sin(Pi * (Since - Beat) / (0.8 * Beat))); }
		else { const double S = Since - 1.8 * Beat; Round = Most * (0.38 + 0.42 * (1.0 - std::exp(-S * 0.9)) + 0.045 * S); Solid = 1.0 - 0.55 * Ease(0.5, 6.0, S); }
		const double Gone = 1.0 - Ease(11.0, 26.0, Since);
		Cloud C;
		C.A = Under(P3(Mid.X, Mid.Y, Mid.Z - 0.18 * Round), Round);
		C.B = Under(P3(Mid.X, Mid.Y, Mid.Z + 0.32 * Round), Round);
		C.Ra = Round * 0.92; C.Rb = Round;
		C.Thick = 1.9 * Solid * Gone; C.Luck = Luck; C.Beads = Since < Beat ? 0.15 : 0.8;
		Out.push_back(C);
		// What it leaves under it: a torn stalk of bubbles from the place of the burst up to the cloud.
		if (Since > Beat)
		{
			const double S = Since - Beat;
			Cloud D;
			D.A = P3(At.X, At.Y, At.Z + 0.35 * std::max(S - 1.5, 0.0));
			D.B = C.A;
			D.Ra = Most * (0.16 + 0.10 * Ease(0.0, 4.0, S)); D.Rb = Round * 0.62;
			D.Thick = 1.0 * Ease(0.0, 0.8, S) * (1.0 - 0.6 * Ease(3.0, 12.0, S)) * Gone; D.Luck = Luck + 0.61; D.Beads = 1.0;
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

	void MakeDrum(std::vector<Corner>& Out)
	{
		Out.clear();
		Shape S{ Out };
		const double H = 0.355, Rad = 0.23;
		S.Ink(0.150, 0.160, 0.150);
		S.Turned({ { -H, 0.0 }, { -H + 0.001, 0.200 }, { -H + 0.002, Rad + 0.012 }, { -H + 0.035, Rad + 0.012 }, { -H + 0.037, Rad }, { -0.012, Rad }, { -0.010, Rad + 0.010 }, { 0.010, Rad + 0.010 }, { 0.012, Rad }, { H - 0.037, Rad }, { H - 0.035, Rad + 0.012 }, { H - 0.002, Rad + 0.012 }, { H - 0.001, 0.200 } }, 24);
		S.Turned({ { H - 0.001, 0.200 }, { H, 0.0 } }, 24);
		S.Ink(0.30, 0.21, 0.08);
		S.Turned({ { H, 0.075 }, { H + 0.03, 0.070 }, { H + 0.031, 0.0 } }, 16);
	}
}
