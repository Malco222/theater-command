#include "Battle/LandFront.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace LandFront
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		/** Its own dice, so that nothing else's order changes with it. */
		struct Dice
		{
			uint64_t State;
			explicit Dice(uint32_t Seed) : State(0x9E3779B97F4A7C15ull * (Seed + 1ull)) {}
			double One()
			{
				State += 0x9E3779B97F4A7C15ull;
				uint64_t N = State;
				N = (N ^ (N >> 30)) * 0xBF58476D1CE4E5B9ull;
				N = (N ^ (N >> 27)) * 0x94D049BB133111EBull;
				N ^= N >> 31;
				return static_cast<double>(N >> 11) * (1.0 / 9007199254740992.0);
			}
			double In(double From, double To) { return From + (To - From) * One(); }
		};

		double Mix(double A, double B, double T) { return A + (B - A) * T; }

		struct Maker
		{
			const Settings& S;
			Dice D;
			std::vector<Piece> Out;
			double Fx, Fy, Ax, Ay; // the way across the front, and along it
			double Speed, Wx, Wy;  // the wind aloft

			explicit Maker(const Settings& Set) : S(Set), D(Set.Seed)
			{
				const double L = std::hypot(S.FaceX, S.FaceY);
				Fx = L > 1e-6 ? S.FaceX / L : 0.0;
				Fy = L > 1e-6 ? S.FaceY / L : 1.0;
				Ax = Fy;
				Ay = -Fx;
				const double W = std::hypot(S.WindX, S.WindY);
				Speed = std::clamp(2.9 * W, 3.0, 13.0);
				Wx = W > 1e-6 ? S.WindX / W : Ax;
				Wy = W > 1e-6 ? S.WindY / W : Ay;
			}

			/** A place Along the front from the field's middle and Beyond it toward the one side (minus: the other's), put out
			 * past the field's edge by at least Past metres. */
			void Place(double Along, double Beyond, double Past, double& X, double& Y) const
			{
				X = 0.5 * S.Wide + Ax * Along + Fx * Beyond;
				Y = 0.5 * S.Deep + Ay * Along + Fy * Beyond;
				const double OutX = std::max({ -X, X - S.Wide, 0.0 }), OutY = std::max({ -Y, Y - S.Deep, 0.0 });
				const double Clear = std::hypot(OutX, OutY);
				if (Clear < Past)
				{
					double Dx = X - 0.5 * S.Wide, Dy = Y - 0.5 * S.Deep;
					const double Off = std::max(1.0, std::hypot(Dx, Dy));
					Dx /= Off;
					Dy /= Off;
					// (outward until it is Past metres clear of the edge it leaves by)
					const double Tx = std::fabs(Dx) > 1e-6 ? (0.5 * S.Wide + Past) / std::fabs(Dx) : 1e9, Ty = std::fabs(Dy) > 1e-6 ? (0.5 * S.Deep + Past) / std::fabs(Dy) : 1e9;
					const double T = std::min(Tx, Ty);
					X = 0.5 * S.Wide + Dx * T;
					Y = 0.5 * S.Deep + Dy * T;
				}
			}

			double Away(double X, double Y) const { return std::hypot(X - 0.5 * S.Wide, Y - 0.5 * S.Deep); }
			double Land(double X, double Y) const { return S.Ground ? S.Ground(X, Y) : 0.0; }

			/** The sun's side of a piece as it is seen from the field: the right hand of an eye at the field's middle. */
			void Light(Piece& P) const
			{
				const double Dx = P.X - 0.5 * S.Wide, Dy = P.Y - 0.5 * S.Deep, L = std::max(1.0, std::hypot(Dx, Dy));
				P.Side = std::clamp((S.SunX * Dy - S.SunY * Dx) / L, -1.0, 1.0);
				P.Above = std::clamp(S.SunZ, 0.0, 1.0);
				const double Most = std::fabs(P.Side) + P.Above;
				if (Most > 1.0)
				{
					P.Side /= Most;
					P.Above /= Most;
				}
			}

			void Put(Piece P)
			{
				P.Away = Away(P.X, P.Y);
				Light(P);
				Out.push_back(P);
			}

			/** A standing column: how black (1 an oil fire, 0 a village's grey), how high, half how wide at its top. */
			void Column(double X, double Y, double Black, double Tall, double Broad)
			{
				const double Z = Land(X, Y) - 4.0;
				const double Big = std::clamp((Tall - 200.0) / 900.0, 0.0, 1.0);
				const double Veer = D.In(-0.20, 0.20), Cv = std::cos(Veer), Sv = std::sin(Veer);
				const double Foot = Broad * PlumeFoot / PlumeTop;
				Piece P;
				P.Of = Kind::Plume;
				P.X = X;
				P.Y = Y;
				P.Z = Z;
				P.Rise = Tall * D.In(0.93, 1.07) * Mix(1.0, 0.7, S.Wet);
				// (never so flat that a low one would lie down on the field's edge)
				const double Gone = std::min(Speed * Mix(62.0, 118.0, Big) * D.In(0.85, 1.2) * Mix(1.0, 1.35, S.Wet), 1.25 * P.Rise);
				P.DriftX = (Wx * Cv - Wy * Sv) * Gone;
				P.DriftY = (Wx * Sv + Wy * Cv) * Gone;
				P.R0 = Foot;
				P.R1 = Broad * D.In(0.9, 1.1);
				// (a column twice as high as the film's rolls as slowly as such a height does)
				P.Life = P.Period = PlumePictures * PlumeEvery * std::sqrt(std::max(0.4, P.Rise / PlumeHigh)) * D.In(0.92, 1.08);
				P.Phase = D.In(0.0, P.Period);
				P.Run = PlumePictures;
				P.Sway = P.R1 * D.In(0.35, 0.7);
				P.SwayAt = D.In(0.0, 2.0 * Pi);
				P.bFlip = D.One() < 0.5;
				P.Ink[0] = Mix(0.50, 0.150, Black);
				P.Ink[1] = Mix(0.47, 0.145, Black);
				P.Ink[2] = Mix(0.44, 0.145, Black);
				P.Alpha = Mix(0.72, 1.0, Black);
				for (P.Stretch = 0; P.Stretch < Stretches; ++P.Stretch) Put(P);
				Piece Low;
				Low.Of = Kind::Lies;
				Low.X = X + P.DriftX * 0.03;
				Low.Y = Y + P.DriftY * 0.03;
				Low.Z = Z + 0.4 * Foot;
				Low.R0 = Low.R1 = Foot * D.In(4.2, 5.6);
				Low.High = 0.24;
				for (int K = 0; K < 3; ++K) Low.Ink[K] = Mix(P.Ink[K], 1.0, 0.30);
				Low.Alpha = 0.62;
				Put(Low);
				if (S.Dark > 0.02)
				{
					Piece G;
					G.Of = Kind::Glow;
					G.X = X;
					G.Y = Y;
					G.Z = Z + Foot;
					G.R0 = G.R1 = Foot * Mix(2.8, 5.6, S.Dark);
					G.High = 0.8;
					G.Life = G.Period = D.In(2.2, 3.4);
					G.Phase = D.In(0.0, G.Life);
					G.Ink[0] = 5.0;
					G.Ink[1] = 1.7;
					G.Ink[2] = 0.35;
					G.Alpha = 0.8 * std::min(1.0, S.Dark);
					Put(G);
				}
			}

			/** A barrage walking along a far ridge: Count shells at a time from X, Y on, one after the other. OutX, OutY: the way
			 * from the field, over which they are strewn. */
			void Barrage(double X, double Y, double Dx, double Dy, double OutX, double OutY, int Count)
			{
				const double Period = D.In(24.0, 34.0), Pace = Period * 0.8 / Count, Start = D.In(0.0, Period);
				for (int K = 0; K < Count; ++K)
				{
					const double Bx = X + Dx * K + D.In(-22.0, 22.0), By = Y + Dy * K + D.In(-22.0, 22.0);
					Piece P;
					P.Of = Kind::Burst;
					P.X = Bx;
					P.Y = By;
					P.Z = Land(Bx, By) - 2.0;
					P.Life = D.In(17.0, 22.0);
					P.Period = Period;
					P.Phase = std::fmod(Start - Pace * K + D.In(-0.6, 0.6) + 4.0 * Period, Period);
					P.DriftX = Wx * Speed * P.Life * 0.35;
					P.DriftY = Wy * Speed * P.Life * 0.35;
					P.R0 = D.In(26.0, 44.0);
					P.R1 = P.R0 * 1.5;
					P.High = D.In(0.92, 1.12);
					P.Picture = D.One() < 0.5 ? 0.0 : 64.0;
					const double Tone = D.In(0.92, 1.08);
					// (dark earth, the paler and yellower the drier the ground)
					const double Sand = std::clamp((S.Dust - 0.3) / 0.7, 0.0, 1.0);
					P.Ink[0] = Tone * Mix(0.40, 0.66, Sand);
					P.Ink[1] = Tone * Mix(0.35, 0.56, Sand);
					P.Ink[2] = Tone * Mix(0.30, 0.42, Sand);
					P.Alpha = 0.95;
					// (where its turns fall and what lies there: dice of its own, so that the war round a field stays the one it was)
					P.Throw = static_cast<uint32_t>(Out.size()) * 2654435761u + S.Seed + 1u;
					Dice Own(P.Throw);
					for (std::array<double, 3>& At : P.Falls)
					{
						const double Along = Own.In(-0.9, 0.9), Beyond = Own.One() * BurstBeyond;
						At[0] = Bx + Dx * Along + OutX * Beyond;
						At[1] = By + Dy * Along + OutY * Beyond;
						At[2] = Land(At[0], At[1]) - 2.0;
					}
					Put(P);
					if (K % 3 != 1) continue;
					// (the dust that hangs over such ground, without which the bursts stand in the haze like bushes)
					Piece Low;
					Low.Of = Kind::Lies;
					Low.X = Bx + OutX * 0.4 * BurstBeyond;
					Low.Y = By + OutY * 0.4 * BurstBeyond;
					Low.R0 = Low.R1 = Own.In(105.0, 150.0);
					Low.High = Own.In(0.13, 0.18);
					Low.Z = Land(Low.X, Low.Y) + 0.35 * Low.High * Low.R0;
					for (int C = 0; C < 3; ++C) Low.Ink[C] = Mix(P.Ink[C], 1.0, 0.42);
					Low.Alpha = Mix(0.5, 0.25, S.Wet);
					Put(Low);
				}
			}

			/** A battery on the horizon: four guns that fire one after another. */
			void Battery(double X, double Y)
			{
				const double Period = D.In(9.0, 17.0), Start = D.In(0.0, Period), Lag = D.In(0.16, 0.34);
				for (int K = 0; K < 4; ++K)
				{
					const double Bx = X + Ax * (K - 1.5) * 46.0 + D.In(-8.0, 8.0), By = Y + Ay * (K - 1.5) * 46.0 + D.In(-8.0, 8.0);
					const double Z = Land(Bx, By) + 5.0, Phase = std::fmod(Start - Lag * K + 4.0 * Period, Period);
					// (the flash itself, and what it lights of the haze round it: by day little, by night the whole horizon)
					for (int J = 0; J < 2; ++J)
					{
						Piece P;
						P.Of = Kind::Flash;
						P.X = Bx;
						P.Y = By;
						P.Z = Z + (J == 0 ? 0.0 : 8.0);
						P.R0 = P.R1 = J == 0 ? 11.0 : Mix(45.0, 230.0, S.Dark);
						P.High = J == 0 ? 0.8 : 0.55;
						P.Life = J == 0 ? 0.16 : 0.30;
						P.Period = Period;
						P.Phase = Phase;
						P.Ink[0] = J == 0 ? 6.0 : 2.2;
						P.Ink[1] = J == 0 ? 4.6 : 1.7;
						P.Ink[2] = J == 0 ? 2.6 : 1.1;
						P.Alpha = J == 0 ? 1.0 : Mix(0.5, 0.9, S.Dark);
						Put(P);
					}
				}
			}
		};
	}

	std::vector<Piece> Make(const Settings& S)
	{
		Maker M(S);
		const double Size = std::clamp(S.Size, 0.0, 1.0);
		const double HalfAlong = 0.5 * (std::fabs(M.Ax) * S.Wide + std::fabs(M.Ay) * S.Deep), HalfAcross = 0.5 * (std::fabs(M.Fx) * S.Wide + std::fabs(M.Fy) * S.Deep);

		// The columns. Smoke rises where people fight: thickest along the front to either hand, then behind both sides. Never
		// evenly: each stretch has one great column and lesser ones beside it.
		for (const double Hand : { -1.0, 1.0 })
		{
			const int Many = static_cast<int>(std::lround(Mix(1.0, 3.0, Size)));
			for (int K = 0; K < Many; ++K)
			{
				double X, Y;
				// (each throw of the dice in a line of its own: compilers take those within one call in different orders, and the game
				// would have another war round the same field than the film maker's clip of it)
				const double Off = M.D.In(500.0, 900.0), Beyond = M.D.In(-700.0, 700.0);
				M.Place(Hand * (HalfAlong + Off + 1150.0 * K), Beyond, 420.0, X, Y);
				const bool bGreat = K == 1 || Many == 1;
				const double Black = bGreat ? 1.0 : M.D.In(0.1, 0.8);
				const double Tall = bGreat ? M.D.In(850.0, 1200.0) : M.D.In(260.0, 520.0);
				const double Broad = Tall * (bGreat ? M.D.In(0.24, 0.30) : M.D.In(0.27, 0.33));
				M.Column(X, Y, Black, Tall, Broad);
			}
			// (behind the one side and behind the other: two great ones, a nearer and a farther, off the middle to either hand)
			const int Rear = static_cast<int>(std::lround(Mix(1.0, 6.0, Size)));
			const double Lean = M.D.One() < 0.5 ? -1.0 : 1.0;
			for (int K = 0; K < Rear; ++K)
			{
				double X, Y;
				const bool bGreat = K < 2;
				const double Share = K == 0 ? -0.42 * Lean : K == 1 ? 0.62 * Lean : K == 2 ? 0.08 * Lean : K == 3 ? -1.05 * Lean : K == 4 ? 1.2 * Lean : -0.72 * Lean;
				const double Behind = K == 0 ? M.D.In(700.0, 1000.0) : K == 1 ? M.D.In(1500.0, 2000.0) : M.D.In(600.0, 2600.0);
				M.Place((Share + M.D.In(-0.12, 0.12)) * (HalfAlong + 200.0), Hand * (HalfAcross + Behind), 520.0, X, Y);
				const double Black = bGreat ? M.D.In(0.9, 1.0) : M.D.In(0.0, 0.85);
				const double Tall = bGreat ? M.D.In(950.0, 1350.0) : M.D.In(260.0, 600.0);
				const double Broad = Tall * (bGreat ? M.D.In(0.24, 0.30) : M.D.In(0.27, 0.33));
				M.Column(X, Y, Black, Tall, Broad);
			}
			// The gun lines, far behind either side.
			const int Guns = static_cast<int>(std::lround(Mix(1.0, 4.0, Size)));
			for (int K = 0; K < Guns; ++K)
			{
				double X, Y;
				const double Share = Guns > 1 ? 2.0 * K / (Guns - 1.0) - 1.0 : 0.0;
				const double Along = Share * (HalfAlong + 700.0) + M.D.In(-200.0, 200.0), Behind = M.D.In(1500.0, 3200.0);
				M.Place(Along, Hand * (HalfAcross + Behind), 1200.0, X, Y);
				M.Battery(X, Y);
			}
			// A barrage along a ridge beyond each flank, and one behind each front.
			const double Step = M.D.In(62.0, 88.0);
			const int Shells = static_cast<int>(std::lround(Mix(4.0, 9.0, Size)));
			double X, Y;
			const double Off = M.D.In(260.0, 420.0), Beyond = M.D.In(-500.0, 100.0);
			M.Place(Hand * (HalfAlong + Off), Beyond, 240.0, X, Y);
			M.Barrage(X, Y, M.Ax * Hand * Step * 0.8 + M.Fx * Step * 0.6, M.Ay * Hand * Step * 0.8 + M.Fy * Step * 0.6, M.Ax * Hand, M.Ay * Hand, Shells);
			const double Along = M.D.In(-0.7, 0.2), Behind = M.D.In(320.0, 620.0);
			M.Place(Along * HalfAlong, Hand * (HalfAcross + Behind), 280.0, X, Y);
			M.Barrage(X, Y, M.Ax * Step, M.Ay * Step, M.Fx * Hand, M.Fy * Hand, Shells);
		}
		// (farthest first: they are laid over each other in this order)
		std::stable_sort(M.Out.begin(), M.Out.end(), [](const Piece& A, const Piece& B) { return A.Away > B.Away; });
		return std::move(M.Out);
	}

	double Clear(double Far, double Over, double Sight)
	{
		const double High = std::clamp(Over / HazeDeep, 0.0, 1.0);
		return std::exp(-std::max(0.0, Far) * Mix(HazeLow, HazeHigh, High * (2.0 - High)) / std::max(Sight, 1.0));
	}

	double StretchFrom(int K)
	{
		static const std::array<double, Stretches + 1> At = [] {
			std::array<double, Stretches + 1> Of{};
			for (int N = 0; N <= Stretches; ++N) Of[static_cast<size_t>(N)] = std::pow(static_cast<double>(N) / Stretches, 1.25);
			return Of;
		}();
		return At[static_cast<size_t>(std::clamp(K, 0, Stretches))];
	}

	Across Band(const Piece& P, double Up, double Seconds, double EyeX, double EyeY, double Sight)
	{
		Across Is;
		const double Long = std::max(1.0, std::hypot(P.DriftX, P.DriftY)), Sx = -P.DriftY / Long, Sy = P.DriftX / Long;
		// (it goes with the wind the farther the higher it is, and winds to either side, the bends climbing with the smoke)
		const double Turns = 2.0 * Pi * (1.15 * Up - Seconds / P.Period) + P.SwayAt, Lean = std::pow(Up, PlumeLean);
		// (not at all at the foot, which stands level on the ground, and less again toward the top: seen from behind, where the band
		// hardly rises on the picture any more, it would fold over itself)
		const double Root = std::sqrt(Up), Bends = P.Sway * Root * (1.0 - PlumeStill * Up), Aside = Bends * Up * std::sin(Turns);
		Is.X = P.X + P.DriftX * Lean + Sx * Aside;
		Is.Y = P.Y + P.DriftY * Lean + Sy * Aside;
		Is.Z = P.Z + P.Rise * Up;
		const double Leans = PlumeLean * std::pow(Up, PlumeLean - 1.0), Winds = Bends * Up * 2.0 * Pi * 1.15 * std::cos(Turns) + P.Sway * Root * (1.5 - 2.5 * PlumeStill * Up) * std::sin(Turns);
		Is.WayX = P.DriftX * Leans + Sx * Winds;
		Is.WayY = P.DriftY * Leans + Sy * Winds;
		Is.WayZ = std::max(1.0, P.Rise);
		const double Way = std::sqrt(Is.WayX * Is.WayX + Is.WayY * Is.WayY + Is.WayZ * Is.WayZ);
		Is.WayX /= Way;
		Is.WayY /= Way;
		Is.WayZ /= Way;
		Is.Half = P.R1 * (PlumeFoot * (1.0 + PlumeRoot * std::exp(-Up / PlumeRooted)) + (PlumeTop - PlumeFoot) * Up) / PlumeTop;
		double Turn = std::fmod((Seconds + P.Phase) / P.Period, 1.0);
		if (Turn < 0.0) Turn += 1.0;
		Is.Picture = std::min(P.Run * Turn, P.Run - 1e-3);
		// (it tears and thins as it goes off, and nothing is left where the band ends)
		const double Late = std::clamp((Up - 0.30) / 0.70, 0.0, 1.0), Torn = Late * Late * (3.0 - 2.0 * Late);
		Is.Worn = 0.60 * Torn;
		const double Far = std::hypot(Is.X - EyeX, Is.Y - EyeY);
		// (its foot is lost in the ground's own smoke: cut off sharp there, a column stands on the land like a post)
		const double Rises = std::clamp(Up / PlumeSoft, 0.0, 1.0);
		Is.Alpha = P.Alpha * (1.0 - Torn) * Rises * Clear(Far, Is.Z - P.Z, Sight);
		return Is;
	}

	Seen At(const Piece& P, double Seconds, double EyeX, double EyeY, double Sight)
	{
		Seen Is;
		if (P.Of == Kind::Plume)
		{
			const double From = StretchFrom(P.Stretch), To = StretchFrom(P.Stretch + 1);
			const Across Mid = Band(P, 0.5 * (From + To), Seconds, EyeX, EyeY, Sight);
			Is.X = Mid.X;
			Is.Y = Mid.Y;
			Is.Z = Mid.Z;
			Is.HalfWide = Mid.Half;
			Is.HalfHigh = 0.5 * (To - From) * P.Rise + Mid.Half * std::hypot(Mid.WayX, Mid.WayY);
			Is.Alpha = Mid.Alpha;
			Is.Picture = Mid.Picture;
			Is.Worn = Mid.Worn;
			Is.bShown = Is.Alpha > 0.002;
			return Is;
		}
		const bool bBurst = P.Of == Kind::Burst;
		const double Turn = std::floor((Seconds + P.Phase) / P.Period);
		double Age = Seconds + P.Phase - Turn * P.Period, Size = 1.0, X = P.X, Y = P.Y, Z = P.Z, Film = P.Picture;
		if (bBurst)
		{
			// (each turn another shell: some fall elsewhere, and none of a size, a place or a moment with the last)
			Dice Own(P.Throw + static_cast<uint32_t>(static_cast<int64_t>(Turn)) * 40503u);
			if (Own.One() < BurstEmpty) return Is;
			Age -= Own.One() * std::max(0.0, P.Period - P.Life);
			const double Big = Own.One();
			Size = Mix(BurstLeast, BurstMost, Big * std::sqrt(Big));
			const std::array<double, 3>& Falls = P.Falls[std::min(P.Falls.size() - 1, static_cast<size_t>(Own.One() * static_cast<double>(P.Falls.size())))];
			X = Falls[0];
			Y = Falls[1];
			Z = Falls[2];
			Is.bFlip = Own.One() < 0.5;
			Film = Own.One() < 0.5 ? 0.0 : 64.0;
			if (Age < 0.0) return Is;
		}
		if (Age >= P.Life) return Is;
		const double Part = Age / P.Life;
		double Swell = 0.0, Shows = 1.0;
		if (bBurst)
		{
			// (the film's own time: one for one while the earth flies, slower and slower as the smoke hangs)
			Swell = Part * Part * (3.0 - 2.0 * Part);
			Shows = std::min(1.0, (1.0 - Part) * 1.7);
			Is.Worn = 0.55 * Part * Part;
			Is.Picture = Film + 62.9 * std::sqrt(1.0 - std::exp(-Age * BurstFilm));
		}
		else if (P.Of == Kind::Flash) Shows = (1.0 - Part) * (1.0 - Part);
		else if (P.Of == Kind::Glow) Shows = 0.78 + 0.22 * std::sin(2.0 * Pi * Part) * std::cos(6.0 * Pi * Part);
		Is.HalfWide = Size * (P.R0 + (P.R1 - P.R0) * Swell);
		Is.HalfHigh = Is.HalfWide * P.High;
		const double Gone = bBurst ? Part : 0.0;
		Is.X = X + P.DriftX * Gone;
		Is.Y = Y + P.DriftY * Gone;
		Is.Z = Z + (bBurst ? 0.92 : 0.0) * Is.HalfHigh;
		// (a light carries farther than what it falls on: the eye is drawn to it through half the haze)
		const double Far = std::hypot(Is.X - EyeX, Is.Y - EyeY), Haze = Clear(Far, (bBurst ? BurstLow : 1.0) * (Is.Z - Z), Sight);
		Is.Alpha = P.Alpha * Shows * (P.Of == Kind::Flash || P.Of == Kind::Glow ? std::sqrt(Haze) : Haze);
		Is.bShown = Is.Alpha > 0.002;
		return Is;
	}
}
