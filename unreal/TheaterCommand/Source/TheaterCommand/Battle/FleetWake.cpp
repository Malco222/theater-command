#include "Battle/FleetWake.h"

#include "Battle/FleetSwell.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace FleetWake
{
	namespace
	{
		constexpr double Pi = FleetSwell::Pi, G = FleetSwell::Gravity;

		double Ease(double A, double B, double X)
		{
			const double T = std::clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		double Dealt(int X, int Y, int Seed)
		{
			uint32_t H = static_cast<uint32_t>(X) * 374761393u + static_cast<uint32_t>(Y) * 668265263u + static_cast<uint32_t>(Seed) * 2246822519u;
			H = (H ^ (H >> 13)) * 1274126177u;
			H ^= H >> 16;
			return static_cast<double>(H & 0xFFFFFFu) * (1.0 / 16777215.0);
		}

		/** Numbers from 0 to 1 that wander smoothly from place to place: a square of them that repeats every 256. */
		struct Wanders
		{
			static constexpr int Side = 256;
			float At[(Side + 1) * (Side + 1)];
			Wanders()
			{
				for (int Y = 0; Y <= Side; ++Y)
				{
					for (int X = 0; X <= Side; ++X)
					{
						At[Y * (Side + 1) + X] = static_cast<float>(Dealt(X & (Side - 1), Y & (Side - 1), 7));
					}
				}
			}
		};
		const Wanders& Wandering()
		{
			static const Wanders All;
			return All;
		}
		inline float Wander(float X, float Y, int Seed)
		{
			const Wanders& All = Wandering();
			const float Px = X + static_cast<float>(Seed) * 17.37f + 4096.0f, Py = Y + static_cast<float>(Seed) * 41.71f + 4096.0f;
			const int X0 = static_cast<int>(Px), Y0 = static_cast<int>(Py);
			float A = Px - static_cast<float>(X0), B = Py - static_cast<float>(Y0);
			A = A * A * (3.0f - 2.0f * A);
			B = B * B * (3.0f - 2.0f * B);
			const float* P = All.At + (Y0 & (Wanders::Side - 1)) * (Wanders::Side + 1) + (X0 & (Wanders::Side - 1));
			const float Lo = P[0] + (P[1] - P[0]) * A, Hi = P[Wanders::Side + 1] + (P[Wanders::Side + 2] - P[Wanders::Side + 1]) * A;
			return Lo + (Hi - Lo) * B;
		}
		/** The same along a line on which X stands still: what holds for the whole of it is worked out once. */
		class WanderLine
		{
		public:
			WanderLine(float X, int Seed) : Past(static_cast<float>(Seed) * 41.71f + 4096.0f)
			{
				const float Px = X + static_cast<float>(Seed) * 17.37f + 4096.0f;
				const int X0 = static_cast<int>(Px);
				const float A = Px - static_cast<float>(X0);
				Share = A * A * (3.0f - 2.0f * A);
				Column = Wandering().At + (X0 & (Wanders::Side - 1));
			}
			float Read(float Y) const
			{
				const float Py = Y + Past;
				const int Y0 = static_cast<int>(Py);
				float B = Py - static_cast<float>(Y0);
				B = B * B * (3.0f - 2.0f * B);
				const float* P = Column + (Y0 & (Wanders::Side - 1)) * (Wanders::Side + 1);
				const float Lo = P[0] + (P[1] - P[0]) * Share, Hi = P[Wanders::Side + 1] + (P[Wanders::Side + 2] - P[Wanders::Side + 1]) * Share;
				return Lo + (Hi - Lo) * B;
			}
		private:
			const float* Column = nullptr;
			float Share = 0.0f, Past = 0.0f;
		};
		/** A bell: 1 at 0, as e^(-x^2), without its cost. */
		inline float Bell(float X)
		{
			const float S = X * X;
			return 1.0f / (1.0f + S * (1.0f + S * (0.5f + S * 0.1666667f)));
		}
		inline float Slope(float A, float B, float X)
		{
			const float T = std::min(std::max((X - A) / (B - A), 0.0f), 1.0f);
			return T * T * (3.0f - 2.0f * T);
		}

		/** The waves any ship draws behind her (Kelvin's): one picture for all, in lengths of V^2 / g, behind a single point. */
		struct Wedge
		{
			static constexpr int Rows = 256, Cols = 96;
			static constexpr double Step = 0.25;
			std::vector<float> At;
			Wedge() : At(static_cast<size_t>(Rows) * Cols)
			{
				constexpr int Ways = 72;
				double Most = 0.0;
				for (int R = 0; R < Rows; ++R)
				{
					for (int C = 0; C < Cols; ++C)
					{
						const double X = R * Step, Y = C * Step;
						double Sum = 0.0;
						for (int K = 0; K < Ways; ++K)
						{
							const double W = (K + 0.5) / Ways * 2.6 - 1.3; // (radians from her way)
							const double Sec = 1.0 / std::cos(W), Sec2 = Sec * Sec;
							Sum += Sec2 * std::exp(-0.045 * Sec2 * Sec2) * std::cos(Sec2 * (X * std::cos(W) + Y * std::sin(W)));
						}
						Sum *= 2.6 / Ways;
						// (none ahead of the point; it comes in over the first half wave)
						Sum *= Ease(0.0, 2.5, X);
						At[static_cast<size_t>(R * Cols + C)] = static_cast<float>(Sum);
						Most = std::max(Most, X > 6.0 ? std::fabs(Sum) : 0.0);
					}
				}
				for (float& V : At)
				{
					V = static_cast<float>(V / Most);
				}
			}
		};
		const Wedge& Waves()
		{
			static const Wedge One;
			return One;
		}
	}

	double HullHalf(double Long, double Beam, double X)
	{
		const double T = std::clamp(X / Long, 0.0, 1.0);
		if (X <= 0.0)
		{
			return 0.15;
		}
		// (the ships' own models at the water, 25 December 2026: within a metre of it from 3 to 50 m behind the stem on 34 of the 44)
		const double Fore = std::pow(std::min(1.0, T / 0.38), 0.80), Aft = T > 0.72 ? 1.0 - 0.32 * std::pow((T - 0.72) / 0.28, 2.0) : 1.0;
		return std::max(0.5 * Beam * 0.95 * Fore * Aft, 0.15);
	}

	double StemAft(const Ship& Of)
	{
		return Of.Rake >= 0.0 ? std::min(Of.Rake, 0.1 * Of.Long) : 0.034 * Of.Long;
	}

	double SternAft(const Ship& Of)
	{
		return 0.98 * Of.Long - StemAft(Of);
	}

	double WashOut(double Beam)
	{
		return 1.9 + 0.08 * Beam;
	}

	double BowRise(double Speed, double Made)
	{
		// (a share of the height her speed would lift water to: a destroyer's at 30 knots some two and a half metres) [EST]
		return std::min(0.215 * Speed * Speed / (2.0 * G), 3.4) * std::clamp(Made, 0.0, 1.0);
	}

	double BowCrest(double Long, double Beam, double X)
	{
		const double Back = std::max(X, 0.0);
		return HullHalf(Long, Beam, Back) * 0.92 + 0.35 + 0.155 * Back;
	}

	namespace
	{
		/** How far behind her stem the arms of her wave are still drawn (metres): longer ones are too faint to see. */
		double ArmsLast(double Speed)
		{
			return std::min(60.0 * Speed * Speed / G, 1500.0);
		}
		/** How far out from her path the arms are drawn, Back metres behind her stem: a good way past their crests, since close
		 * behind her they are still broad there; they are eased out over the last fifth of it (WaterIn). */
		double ArmsWide(double Beam, double Back)
		{
			return 10.0 + 0.6 * Beam + 0.46 * std::max(Back, 0.0);
		}
	}

	Lane LaneBy(const By& Her)
	{
		Lane Out;
		// (X from here on is told from where her stem meets the water; what her stern makes keeps its own place)
		const double L = Her.Long, B = Her.Beam, V = std::max(Her.Speed, 0.5), M = std::clamp(Her.Made, 0.0, 1.0), X = Her.X - Her.Rake;
		const double Quick = std::clamp(V / 13.0, 0.0, 1.25), Astern = Her.X - L, Back = std::max(Astern, 0.0);
		auto F = [](double A) { return static_cast<float>(A); };
		// (nothing is drawn finer than the picture's own points: a line thinner than that is drawn as wide, and as much fainter)
		const double Fine = 0.8 * Her.Point;
		auto Thin = [Fine](double Wide) { return std::min(1.0, Wide / Fine); };
		auto Over = [Fine](double Wide) { return static_cast<float>(1.0 / std::max(Wide, Fine)); };
		const double Crest = BowCrest(L, B, X), Hull = HullHalf(L, B, X), Rise = BowRise(V, M);
		Out.X = F(X);
		Out.Hull = F(Hull);
		Out.Crest = F(Crest);
		Out.Clear3 = F(Ease(3.2, 1.2, Her.Point));
		double Reach = 0.0;

		// Her bow wave: from her stem out and back, whole for a third of her length, then falling to pieces.
		const double Comes = Ease(-1.0, 2.0, X), Lasts = X < 0.28 * L ? 1.0 : std::exp(-(X - 0.28 * L) / (0.30 * L));
		if (X > -2.0 && X < 3.2 * L)
		{
			const double In = 1.1 + 0.075 * std::max(X, 0.0), Wide = 0.5 + 0.018 * std::max(X, 0.0);
			Out.Froth = F(1.30 * M * Quick * Comes * Lasts * Thin(In));
			Out.FrothIn = Over(In);
			Out.FrothOut = Over(Wide);
			Out.Wander = F(0.06 * std::max(X, 0.0));
			// (and how white its outer side is, how far down that the white runs, and how torn all of it is)
			Out.Spill = F(1.15 * M * std::min(1.7 * Quick, 1.15) * Comes * std::exp(-std::max(X - 0.12 * L, 0.0) / (0.28 * L)));
			Out.Falls = F(2.1 + 0.115 * std::max(X, 0.0));
			Out.Torn = F(Ease(0.02 * L, 0.20 * L, X));
			Out.Swell = F(Rise * Comes * Lasts);
			Out.SwellIn = Over(1.3 + 0.08 * std::max(X, 0.0));
			Out.SwellOut = Over(0.9 + 0.055 * std::max(X, 0.0));
			// (thinned to nothing well before the wave itself is: or it would end along a line across her wake)
			Out.Wash = F(M * Quick * Comes * std::exp(-std::max(X, 0.0) / (1.5 * L)) * Ease(3.0 * L, 1.0 * L, X));
			// (what the wave leaves lying where it broke: a thread of foam either side of her, long after her)
			Out.Left = F(0.80 * M * Quick * Ease(0.15 * L, 0.6 * L, X) * std::exp(-Back / (V * 22.0)) * Ease(3.2 * L, 2.4 * L, X));
			Out.LeftAt = F(std::min(Crest, BowCrest(L, B, 0.8 * L) + 0.04 * std::max(X - 0.8 * L, 0.0)));
			Out.LeftIn = Over(1.6 + 0.02 * std::max(X, 0.0));
			Out.LeftOut = Over(1.0 + 0.012 * std::max(X, 0.0));
			Reach = std::max(Crest, static_cast<double>(Out.LeftAt)) + 3.0 / Out.SwellOut + 0.5 * Out.Wander + 2.0;
		}
		const double Wave = 2.0 * Pi * V * V / G;
		if (X >= -0.5 && Astern <= 0.0)
		{
			// Along her side at the water: a broken white line, and her own wave's crest and hollow.
			const double Wide = 0.55 + 0.45 * Quick;
			Out.Side = F(1.05 * M * std::min(Quick + 0.15, 1.0) * Thin(Wide));
			Out.SideOut = Over(Wide);
		}
		if (X >= -0.5 && Astern < 0.7 * L)
		{
			// (the calmer water between her side and her bow wave, and on past her stern: it does not end along a line across it)
			Out.Slick = F(0.55 * M * Ease(0.1 * L, 0.6 * L, X) * Ease(0.7 * L, 0.0, Astern));
		}
		if (X >= -0.5 && Astern < 0.3 * L)
		{
			// (a crest by her bow and her stern, a shallower hollow between; it runs out a little way behind her)
			const double Swing = std::cos(2.0 * Pi * (X - 0.02 * L) / Wave);
			Out.Along = F((Swing > 0.0 ? 0.32 : 0.17) * Rise * Swing * Ease(0.0, 0.12 * L, X) * Ease(0.3 * L, 0.0, Astern));
			Out.AlongOut = F(1.0 / (0.10 * Wave + 1.0));
			Reach = std::max(Reach, Hull + 4.0 / Out.AlongOut);
		}
		if (Astern > -0.06 * L)
		{
			// Her screws' water: white and heaped by her stern, breaking into a net as it ages, smooth long after the foam is gone.
			const double Ages = std::max(Her.Age, 0.0), Start = Ease(-0.06 * L, 0.01 * L, Astern);
			Out.Half = F(0.44 * B + 0.62 * std::sqrt(Back) * std::min(B / 11.0, 1.5));
			Out.Soft = F(std::max(0.14 * Out.Half + 0.4, 0.7 * Her.Point));
			Out.Boil = F(M * Start * std::exp(-Ages / 3.8));
			Out.Net = F(M * Start * std::exp(-Ages / 40.0));
			Out.Rim = F(M * Start * std::exp(-Ages / 75.0));
			Out.Glass = F(std::min(1.25 * M, 1.0) * Start * std::exp(-Ages / 190.0));
			const double Heap = std::exp(-std::pow((Astern - 0.09 * Wave - 2.0) / (0.075 * Wave + 2.0), 2.0)) - 0.55 * std::exp(-std::pow((Astern + 1.0) / 4.5, 2.0));
			Out.Heap = F(0.62 * Rise * Heap);
			Out.HeapOut = F(1.0 / (0.62 * B));
			Reach = std::max(Reach, 1.6 * Out.Half + 2.0 * Out.Soft);
		}
		// The arms of her wave, and the rollers that follow her: her stem's, and her stern's the other way up.
		const double Unit = V * V / G;
		Out.Unit = F(1.0 / Unit);
		Out.Roll = F(X / Unit);
		Out.Sternward = F(Back / Unit);
		Out.Widest = F(ArmsWide(B, X) / Unit);
		// (not under her: her own side has its wave above)
		Out.Clear = Astern > 0.0 ? 1.0f : 0.0f;
		if (Unit > 0.6 && X > 0.0)
		{
			Out.Fade = F(std::min(0.62 * Rise + 0.05 * M, 1.1) * std::exp(-X / (30.0 * Unit)) * Ease(ArmsLast(V), 0.6 * ArmsLast(V), X));
			Out.Breaks = F(0.75 * std::exp(-X / (1.3 * L)) * Quick * M);
		}
		Out.Reach = F(Reach);
		return Out;
	}

	double SideRise(const Ship& Of, double X)
	{
		By Her;
		Her.Long = Of.Long;
		Her.Beam = Of.Beam;
		Her.Speed = Of.Speed;
		Her.Made = Of.Made;
		Her.Rake = StemAft(Of);
		Her.X = X + Her.Rake;
		const Lane In = LaneBy(Her);
		return std::max(static_cast<double>(In.Along), 0.86 * In.Swell);
	}

	namespace
	{
		/** What holds Share of the way from the one lane to the other. */
		Lane Between(const Lane& First, const Lane& Second, float Share)
		{
			constexpr size_t Many = sizeof(Lane) / sizeof(float);
			static_assert(sizeof(Lane) == Many * sizeof(float));
			float A[Many], B[Many];
			std::memcpy(A, &First, sizeof(A));
			std::memcpy(B, &Second, sizeof(B));
			for (size_t K = 0; K < Many; ++K)
			{
				A[K] += (B[K] - A[K]) * Share;
			}
			Lane Out;
			std::memcpy(&Out, A, sizeof(A));
			return Out;
		}

		/** How high her wave stands along a line across her path, at the places of the one picture for all ships (Wedge's columns):
		 * Rolls as in that picture, Out in metres, eased out where her arms end. */
		void ArmsAcross(const Lane& Her, float* __restrict Rolls, float* __restrict Out)
		{
			std::fill_n(Rolls, Wedge::Cols, 0.0f);
			std::fill_n(Out, Wedge::Cols, 0.0f);
			if (Her.Fade <= 0.002f)
			{
				return;
			}
			// (no further out than they are drawn)
			const int End = std::min(static_cast<int>(Her.Widest * static_cast<float>(1.0 / Wedge::Step)) + 2, static_cast<int>(Wedge::Cols));
			auto Add = [Rolls, End](float Behind, float Much)
			{
				const float R = Behind * static_cast<float>(1.0 / Wedge::Step);
				if (R < 0.0f || R >= static_cast<float>(Wedge::Rows - 1))
				{
					return;
				}
				const int R0 = static_cast<int>(R);
				const float B = (R - static_cast<float>(R0)) * Much, A = Much - B;
				const float* __restrict P = Waves().At.data() + static_cast<size_t>(R0) * Wedge::Cols;
				const float* __restrict Q = P + Wedge::Cols;
				for (int C = 0; C < End; ++C)
				{
					Rolls[C] += P[C] * A + Q[C] * B;
				}
			};
			Add(Her.Roll, 1.0f);
			Add(Her.Sternward, -0.6f);
			const float Fade = Her.Fade, Most = 1.0f / Her.Widest;
			for (int C = 0; C < End; ++C)
			{
				const float Cross = static_cast<float>(C) * static_cast<float>(Wedge::Step);
				Out[C] = Fade * Rolls[C] * Slope(23.5f, 17.0f, Cross) * Slope(1.0f, 0.8f, Cross * Most);
			}
		}
		/** One of those lines read at a place between its columns; nothing past its last. */
		inline float ReadArms(const float* Of, float Column)
		{
			if (Column >= static_cast<float>(Wedge::Cols - 1))
			{
				return 0.0f;
			}
			const int C = static_cast<int>(Column);
			return Of[C] + (Of[C + 1] - Of[C]) * (Column - static_cast<float>(C));
		}

		/** The white water and the calm along a line across her path to one side of it, and how high it stands there but for her arms:
		 * at Many + 1 places, Step metres apart from the middle line out, four numbers each in Out (fresh, old, smooth, up). Along:
		 * the line's own point of her path (metres), so that its pattern stays with the water. Star: 1 to starboard. Rolls, Arms:
		 * her wave along the line (ArmsAcross). Room: for four times as many numbers, to work in. */
		void FoamAcross(const Lane& Her, float Along, int Seed, int Star, float Step, int Many, const float* Rolls, const float* Arms, float* __restrict Room, float* __restrict Out)
		{
			const int All = Many + 1, Hand = (Seed * 2 + Star) & 63;
			std::fill_n(Room, All * 4, 0.0f);
			float* __restrict Fresh = Room;
			float* __restrict Old = Room + All;
			float* __restrict Smooth = Room + 2 * All;
			float* __restrict Up = Room + 3 * All;
			// (a pattern finer than the picture's points would only make it flicker: its mean there)
			const float Clear3 = Her.Clear3;
			auto Seen = [Clear3](float V) { return 0.5f + (V - 0.5f) * Clear3; };
			auto At = [Step](int J) { return static_cast<float>(J) * Step; };
			// (the places from Low metres out to High)
			auto From = [Step](float Low) { return std::max(static_cast<int>(std::ceil(Low / Step)), 0); };
			auto To = [Step, All](float High) { return High < 0.0f ? 0 : std::min(static_cast<int>(High / Step) + 1, All); };
			const int Last = To(Her.Reach);
			const float Ragged = Seen(WanderLine(Along * 0.182f, Hand + 11).Read(0.0f)), Longer = WanderLine(Along * 0.0435f, Hand + 71).Read(0.0f), Quicker = WanderLine(Along * 0.111f, Hand + 31).Read(0.0f);
			// (how far her wake's edge strays: the wider it is astern, the longer the stretches it does so along)
			const float Slower = Quicker + (WanderLine(Along * 0.045f, Hand + 51).Read(0.0f) - Quicker) * Slope(120.0f, 420.0f, Her.X);
			const float Broader = Slower + (WanderLine(Along * 0.021f, Hand + 53).Read(0.0f) - Slower) * Slope(700.0f, 2200.0f, Her.X);
			if (Her.Swell > 0.0f || Her.Froth > 0.0f)
			{
				const float Crest = Her.Crest + Her.Wander * (Ragged - 0.5f), Froth = Her.Froth * (0.70f + 0.55f * Ragged), Swell = Her.Swell * (0.82f + 0.36f * Ragged);
				const float FrothIn = Her.FrothIn, FrothOut = Her.FrothOut, SwellIn = Her.SwellIn, SwellOut = Her.SwellOut;
				for (int J = 0; J < Last; ++J)
				{
					const float Away = At(J) - Crest;
					Fresh[J] = Froth * Bell(Away * (Away < 0.0f ? FrothIn : FrothOut));
					Up[J] = Swell * Bell(Away * (Away < 0.0f ? SwellIn : SwellOut));
				}
				if (Her.Wash > 0.01f || Her.Spill > 0.01f)
				{
					// The white water between the wave and her side, drawn out along her; the wave's own white, whole at her stem and torn
					// ever more behind it; and down its outer side, in streaks to a ragged foot: from beside her that side is all there is
					// of the wave, and bare it left a chalk line along her dark side.
					const WanderLine Wide(Along * 0.071f, Hand + 21), Narrow(Along * 0.2f, Hand + 22), Runs(Along * 0.41f, Hand + 23);
					const float Soft = 0.5f / Her.SwellOut; // (its edge as soft as the wave it lies behind is broad)
					const float Foot = Her.Falls * (0.55f + 0.9f * Quicker), PerFoot = 1.0f / Foot, Whole = Her.Spill * (0.60f + 0.70f * Ragged), Torn = Her.Torn, Edge = Her.Crest + 0.8f + 0.3f * Soft;
					for (int J = From(Her.Hull - 1.0f), End = std::min(To(std::max(Edge, Crest + Foot)), Last); J < End; ++J)
					{
						const float Y = At(J), Broad = Wide.Read(Y * 1.33f), Threads = Seen(0.55f * Broad + 0.45f * Narrow.Read(Y * 3.1f)), Holds = 0.26f + 1.05f * Threads;
						Fresh[J] *= 1.0f + (std::min(Holds, 1.0f) - 1.0f) * Torn;
						Old[J] = Her.Wash * Slope(-0.8f - 0.3f * Soft, 0.6f + Soft, Her.Crest - Y) * (0.25f + 0.95f * Threads);
						if (Y > Crest - 0.5f)
						{
							const float Down = std::clamp((Y - Crest) * PerFoot, 0.0f, 1.0f), White = Whole * (1.0f - Down * Down) * (0.45f - 0.25f * Torn + 0.62f * Seen(Runs.Read(Y * 0.42f)) + 0.62f * Threads);
							Fresh[J] = std::max(Fresh[J], White * (0.80f - 0.50f * Down));
							Old[J] = std::max(Old[J], std::min(White, 0.85f));
						}
					}
				}
				if (Her.Left > 0.01f)
				{
					const float Lies = Her.LeftAt + 1.6f * (Longer - 0.5f), Left = Her.Left * (0.5f + 0.7f * Ragged), LeftIn = Her.LeftIn, LeftOut = Her.LeftOut;
					for (int J = 0; J < Last; ++J)
					{
						const float Away = At(J) - Lies;
						Old[J] = std::max(Old[J], Left * Bell(Away * (Away < 0.0f ? LeftIn : LeftOut)));
					}
				}
			}
			if (Her.Side > 0.0f)
			{
				const float Side = Her.Side * (0.45f + 0.75f * Ragged), Lies = Her.Hull + 0.2f, SideOut = Her.SideOut;
				for (int J = 0; J < Last; ++J)
				{
					Fresh[J] = std::max(Fresh[J], Side * Bell(std::max(At(J) - Lies, 0.0f) * SideOut));
				}
			}
			if (Her.Slick > 0.0f)
			{
				const float Slick = Her.Slick, Crest = Her.Crest;
				for (int J = 0; J < Last; ++J)
				{
					Smooth[J] = Slick * Slope(0.5f, -1.0f, At(J) - Crest);
				}
			}
			if (Her.Along != 0.0f || Her.Heap != 0.0f)
			{
				const float Own = Her.Along, Hull = Her.Hull, AlongOut = Her.AlongOut, Heap = Her.Heap, HeapOut = Her.HeapOut;
				for (int J = 0; J < Last; ++J)
				{
					const float Y = At(J);
					Up[J] += Own * Bell(std::max(Y - Hull, 0.0f) * AlongOut) + Heap * Bell(Y * HeapOut);
				}
			}
			if (Her.Glass > 0.004f)
			{
				const float Half = Her.Half * (0.90f + 0.28f * Broader - 0.08f * Longer), Soft = Her.Soft, Glass = Her.Glass, Net = Her.Net;
				const int Inner = std::min(To(Half + 2.0f * Soft + 1.0f), Last);
				for (int J = 0; J < Last; ++J)
				{
					Smooth[J] = std::max(Smooth[J], Glass * Slope(1.18f * Half + Soft, 0.95f * Half - Soft, At(J)));
				}
				// (its curds: where no picture point is fine enough for them, their mean)
				float* __restrict Curds = Out; // (free till the end)
				if (Clear3 > 0.0f && std::max(Her.Boil, Net) > 0.01f)
				{
					const WanderLine Small(Along * 0.32f, 32), Large(Along * 0.118f, 33);
					const float Way = Star == 1 ? Step : -Step;
					for (int J = 0; J < Inner; ++J)
					{
						const float Off = static_cast<float>(J) * Way;
						Curds[J] = Seen(0.6f * Small.Read(Off * 0.43f) + 0.4f * Large.Read(Off * 0.24f));
					}
				}
				else
				{
					std::fill_n(Curds, std::max(Inner, 0), 0.5f);
				}
				// (brightest at its two edges, where the water she threw out turns under)
				const float Edge = 0.86f * Half, RimIn = 1.0f / (0.26f * Half + 0.5f), RimOut = 1.0f / (0.14f * Half + 0.4f), Rim = 0.42f * Her.Rim * (0.35f + 0.8f * Longer);
				const float Boil = 0.62f * Her.Boil, Boils = 0.44f * Her.Boil + 0.42f * Net * Net, Nets = 0.20f * Net, Netted = 0.425f * Net;
				for (int J = 0; J < Inner; ++J)
				{
					const float Y = At(J), Inside = Slope(Half + Soft, Half - Soft, Y), Away = Y - Edge;
					Fresh[J] = std::max(Fresh[J], Inside * (Boil + Boils * Curds[J]));
					Old[J] = std::max(Old[J], std::min(Inside * (Nets + Netted * Curds[J]) + Rim * Bell(Away * (Away < 0.0f ? RimIn : RimOut)), 1.0f));
				}
			}
			if (Her.Fade > 0.002f)
			{
				// (not under her: beside her hull her wave's arms are eased out, and her own side has its wave above)
				const float Columns = Step * Her.Unit * static_cast<float>(1.0 / Wedge::Step);
				if (Her.Clear < 1.0f)
				{
					for (int J = 0, End = To(Her.Hull + 6.0f); J < End; ++J)
					{
						Up[J] -= ReadArms(Arms, static_cast<float>(J) * Columns) * (1.0f - Slope(0.0f, 6.0f, At(J) - Her.Hull)) * (1.0f - Her.Clear);
					}
				}
				if (Her.Breaks > 0.02f)
				{
					// (the arms' own crests break near her, in short torn lines along their tops)
					const WanderLine Large(Along * 0.091f, Hand + 41), Small(Along * 0.41f, Hand + 43);
					const float Part = 1.0f / std::max(Her.X, 1.0f);
					for (int J = From(0.2f * std::max(Her.X, 1.0f)); J < All; ++J)
					{
						const float Y = At(J), Roll = ReadArms(Rolls, static_cast<float>(J) * Columns);
						if (Roll > 0.62f)
						{
							const float Torn = Slope(0.42f, 0.80f, 0.55f * Large.Read(Y * 0.111f) + 0.45f * Small.Read(Y * 0.37f));
							Fresh[J] = std::max(Fresh[J], Her.Breaks * Slope(0.62f, 1.05f, Roll) * Slope(0.2f, 0.33f, Y * Part) * Torn);
						}
					}
				}
			}
			for (int J = 0; J < All; ++J)
			{
				Out[4 * J] = Fresh[J];
				Out[4 * J + 1] = Old[J];
				Out[4 * J + 2] = Smooth[J];
				Out[4 * J + 3] = Up[J];
			}
		}
	}

	Window::Window(int InSide) : Points(InSide)
	{
		// (smaller copies down to eight points a side: smaller ones would hold nothing that shows, and each is an errand to the chip)
		Deep = 1;
		while ((Points >> Deep) >= 8)
		{
			++Deep;
		}
		Tiles = (Points + Tile - 1) / Tile;
		Dirty.assign(static_cast<size_t>(Tiles) * static_cast<size_t>(Tiles), 0);
		Written = Dirty;
	}

	template <class Do> void Window::EachRun(const std::vector<uint8_t>& Of, int From, int To, Do&& Each) const
	{
		for (int Row = From; Row < To; ++Row)
		{
			const uint8_t* const Is = Of.data() + static_cast<size_t>(Row) * static_cast<size_t>(Tiles);
			for (int T = 0; T < Tiles; ++T)
			{
				const int First = T;
				while (T < Tiles && Is[T])
				{
					++T;
				}
				if (T > First)
				{
					Each(Row, First, T);
				}
			}
		}
	}

	void Window::Draw(const Scene& Of, double X, double Y, double InSize)
	{
		Begin(X, Y, InSize);
		Strip All;
		Lay(Of, 0, Points, All);
		Finish(&All, 1);
	}

	void Window::Begin(double X, double Y, double InSize)
	{
		const size_t Count = static_cast<size_t>(Points) * Points;
		Across = std::max(InSize, 1.0);
		Cell = Across / Points;
		// (laid on whole points of itself, so that what stands still in the world stands still in the picture)
		Mx = std::round(X / Cell) * Cell;
		My = std::round(Y / Cell) * Cell;
		for (std::vector<float>* V : { &Fresh, &Old, &Smooth, &Up, &Oil, &Sheen })
		{
			if (V->size() != Count)
			{
				V->assign(Count, 0.0f);
				continue;
			}
			if (!bOiled && (V == &Oil || V == &Sheen))
			{
				continue;
			}
			// (only what the last picture touched is wiped)
			EachRun(Dirty, 0, Tiles, [this, V](int Row, int First, int End)
			{
				const int X0 = First * Tile, X1 = std::min(End * Tile, Points);
				for (int Py = Row * Tile; Py < std::min((Row + 1) * Tile, Points); ++Py)
				{
					std::fill_n(V->begin() + static_cast<std::ptrdiff_t>(Py) * Points + X0, X1 - X0, 0.0f);
				}
			});
		}
		Low[0] = Low[1] = Points;
		High[0] = High[1] = -1;
		std::fill(Dirty.begin(), Dirty.end(), static_cast<uint8_t>(0));
		bAny = bOiled = false;
	}

	void Window::Lay(const Scene& Of, int From, int To, Strip& In, const Parting* Shared)
	{
		In.From = std::max(From, 0);
		In.To = std::min(To, Points);
		In.Low[0] = In.Low[1] = Points;
		In.High[0] = In.High[1] = -1;
		In.bOil = false;
		In.Side = Points;
		In.Tiles = Tiles;
		In.Dirty.assign(Dirty.size(), 0);
		for (const Ship& One : Of.Ships)
		{
			LayShip(One, Of.Now, In, Shared);
		}
		if (Shared && Shared->bKept)
		{
			return; // (tracks, boils and oil are few: they are drawn afresh in each picture)
		}
		for (const Ship& One : Of.Ships)
		{
			LayWash(One, In);
		}
		for (const Track& One : Of.Tracks)
		{
			LayTrack(One, In);
		}
		for (const Scar& One : Of.Scars)
		{
			LayScar(One, Of.Now, In);
		}
		for (const Closing& One : Of.Closings)
		{
			LayClosing(One, In);
		}
		LayOil(Of.Oil, In);
		for (const Patch& One : Of.Patches)
		{
			LayPatch(One, In);
		}
	}

	void Window::Strip::Touch(int X0, int Y0, int X1, int Y1)
	{
		Low[0] = std::min(Low[0], X0);
		Low[1] = std::min(Low[1], Y0);
		High[0] = std::max(High[0], X1);
		High[1] = std::max(High[1], Y1);
		// (and a point round it, which the slopes reach)
		const int First = std::max(X0 - 1, 0) / Tile, Last = std::min(X1 + 1, Side - 1) / Tile;
		for (int Row = std::max(Y0 - 1, 0) / Tile; Row <= std::min(Y1 + 1, Side - 1) / Tile; ++Row)
		{
			std::fill_n(Dirty.begin() + static_cast<std::ptrdiff_t>(Row) * Tiles + First, Last - First + 1, static_cast<uint8_t>(1));
		}
	}

	namespace
	{
		/** How far along her path her wake is in a kept picture (nothing of it: a long way before all). */
		double CutOf(const std::vector<Cut>* In, int Key)
		{
			if (In)
			{
				for (const Cut& One : *In)
				{
					if (One.Key == Key)
					{
						return One.Along;
					}
				}
			}
			return -1.0e9;
		}
		/** Where a ship's path has come to: her stern. */
		double CameTo(const Ship& Of)
		{
			if (Of.Path.empty())
			{
				return 0.0;
			}
			const Step& Last = Of.Path.back();
			return Last.Along + std::hypot(Of.X - Of.AheadX * 0.48 * Of.Long - Last.X, Of.Y - Of.AheadY * 0.48 * Of.Long - Last.Y);
		}
	}

	void Window::LayShip(const Ship& Of, double Now, Strip& Into, const Parting* Shared)
	{
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across;
		// (which part of her wake is this picture's, when it shares it with kept ones: see Parting)
		const bool bOld = Shared && Shared->bKept, bNew = Shared && !Shared->bKept;
		const double CutA = Shared ? CutOf(Shared->First, Of.Key) : 0.0, CutB = bNew ? CutOf(Shared->Second, Of.Key) : CutA;
		const double AllKept = std::min(CutA, CutB) - CutEase; // (before it the kept ones hold all of it)
		const float ShareB = Shared ? static_cast<float>(Shared->Share) : 0.0f;
		// The line she has come by: from ahead of her stem to her stern, then back along her path.
		struct Node
		{
			double X, Y, Back, T, Along, Made, Speed;
		};
		std::vector<Node> Line;
		const double SternX = Of.X - Of.AheadX * 0.48 * Of.Long, SternY = Of.Y - Of.AheadY * 0.48 * Of.Long;
		const double Came = CameTo(Of);
		const double L = Of.Long;
		double Back = L;
		if (Of.bUnderWay)
		{
			Line.push_back({ Of.X + Of.AheadX * (0.5 * L + 3.0), Of.Y + Of.AheadY * (0.5 * L + 3.0), -3.0, Now, Came + 0.98 * L + 3.0, Of.Made, Of.Speed });
			Line.push_back({ SternX, SternY, 0.98 * L, Now, Came, Of.Made, Of.Speed });
			Back = 0.98 * L;
		}
		for (size_t K = Of.Path.size(); K-- > 0;)
		{
			const Step& P = Of.Path[K];
			if (Line.empty())
			{
				Back = L + (Now - P.T) * std::max(P.Speed, 0.5);
			}
			else
			{
				const double Gap = std::hypot(Line.back().X - P.X, Line.back().Y - P.Y);
				// (far astern, or in a coarse picture, a piece of her path is longer than the steps she left: only a bend needs them. Which
				// of them stand is told by the path, the first one before each whole stretch of it, and not by where she is now: so the same
				// ones stand from one picture to the next, and in a bend the arms of her wave do not shift from piece to piece)
				const double Stretch = 0.5 * std::exp2(std::round(std::log2(2.0 * std::max(std::max(0.5, 2.0 * Cell), 0.035 * Back))));
				if ((Gap < 0.3 * Stretch || std::floor(P.Along / Stretch) >= std::floor(Line.back().Along / Stretch)) && K > 0 && Line.back().T - P.T < 5.0)
				{
					continue;
				}
				Back += Gap;
			}
			Line.push_back({ P.X, P.Y, Back, P.T, P.Along, P.Made, P.Speed });
			if (Back > 14000.0)
			{
				break;
			}
		}
		if (Line.size() < 2)
		{
			return;
		}
		// How wide the water about her is worked out: her wave's arms near her, her wake's own breadth far astern.
		auto Reach = [&Of](const Node& N)
		{
			const double Arms = std::min(ArmsWide(Of.Beam, N.Back), 24.0 * N.Speed * N.Speed / G + Of.Beam);
			const bool bArms = N.Back < ArmsLast(N.Speed);
			return std::max(bArms ? Arms : 0.0, 1.4 * Of.Beam + 1.0 * std::sqrt(std::max(N.Back, 0.0)) + 6.0);
		};
		// Her way across at each of them, to starboard, eased between the piece before and the one behind, so that a turning wake has
		// no steps. (She herself is straight: across her stern it is her own way across, for the piece behind it too.)
		struct Lie
		{
			double X = 0.0, Y = 0.0;
			float Closes[2] = { 0.0f, 0.0f }; // to port, to starboard: 1 / how far out one of the two pieces it ends has run to nothing
			float Stays = 1.0f;               // how much of her waves stands there
		};
		std::vector<Lie> Lies(Line.size());
		// (far astern her arms reach hundreds of metres out, where a kink of a degree or two in her path is metres: there her way is
		// taken over the longer a piece of it, up to 70 metres to each side. So it is also the same however finely the path is cut)
		for (size_t K = 0, Newer = 0, Older = 0; K < Line.size(); ++K)
		{
			const bool bHers = Of.bUnderWay && K <= 1;
			double P[2] = { Line[K > 0 ? K - 1 : 0].X, Line[K > 0 ? K - 1 : 0].Y }, Q[2] = { Line[std::min(bHers ? 1 : K + 1, Line.size() - 1)].X, Line[std::min(bHers ? 1 : K + 1, Line.size() - 1)].Y };
			const double Half = std::min(0.08 * Line[K].Back, 70.0);
			const size_t Begins = Of.bUnderWay ? 1 : 0;
			if (!bHers)
			{
				auto At = [&Line](size_t From, double Astern, double (&Out)[2])
				{
					const Node& A = Line[From];
					const Node& B = Line[From + 1];
					const double Share = std::min(std::max((Astern - A.Back) / std::max(B.Back - A.Back, 1e-6), 0.0), 1.0);
					Out[0] = A.X + (B.X - A.X) * Share;
					Out[1] = A.Y + (B.Y - A.Y) * Share;
				};
				Newer = std::max(Newer, Begins);
				while (Newer + 1 < K && Line[Newer + 1].Back <= Line[K].Back - Half)
				{
					++Newer;
				}
				Older = std::max(Older, K);
				while (Older + 2 < Line.size() && Line[Older + 1].Back < Line[K].Back + Half)
				{
					++Older;
				}
				if (K > Begins && Line[K - 1].Back > Line[K].Back - Half)
				{
					At(Newer, Line[K].Back - Half, P);
				}
				if (K + 1 < Line.size() && Line[K + 1].Back < Line[K].Back + Half)
				{
					At(Older, Line[K].Back + Half, Q);
				}
			}
			const double Dx = P[0] - Q[0], Dy = P[1] - Q[1], Run = std::max(std::hypot(Dx, Dy), 1e-6);
			Lies[K].X = Dy / Run;
			Lies[K].Y = -Dx / Run;
		}
		// (where she quickly lost way, the long waves of her faster hour and the short ones of the slower would be crowded together, far
		// astern into ruled lines: there they are eased out. Told over twenty metres of her path and more to each side)
		for (size_t K = 0, Newer = 0, Older = 0; K < Line.size(); ++K)
		{
			const double Round = std::clamp(0.08 * Line[K].Back, 20.0, 70.0);
			while (Newer + 1 < K && Line[Newer + 1].Back <= Line[K].Back - Round)
			{
				++Newer;
			}
			Older = std::max(Older, K);
			while (Older + 1 < Line.size() && Line[Older].Back < Line[K].Back + Round)
			{
				++Older;
			}
			const double Changed = std::fabs(Line[Older].Speed * Line[Older].Speed - Line[Newer].Speed * Line[Newer].Speed) / std::max(Line[K].Speed * Line[K].Speed, 1.0);
			Lies[K].Stays = static_cast<float>(1.0 - Ease(1.5, 3.5, std::max(Line[K].Back, 0.0) * Changed / std::max(Line[Older].Back - Line[Newer].Back, Round)));
		}
		// (and where her path begins, which is where the battle did, her wake comes in over its first sixty metres: or it would end
		// along a line)
		const double Begun = Line.back().Along;
		const float ComesIn = static_cast<float>(std::clamp(0.5 * (Came - Begun), 1.0, 60.0));
		// (within a bend the lines across her path meet, and past that a piece covers no water at all: her waves are eased out before
		// it does, on it and on both its neighbours alike, or the sea would drop along a straight line where it ends)
		for (size_t K = 0; K + 1 < Line.size(); ++K)
		{
			const double Dx = Line[K].X - Line[K + 1].X, Dy = Line[K].Y - Line[K + 1].Y;
			const float Port = static_cast<float>(((Lies[K].X - Lies[K + 1].X) * Dx + (Lies[K].Y - Lies[K + 1].Y) * Dy) / std::max(Dx * Dx + Dy * Dy, 1e-6));
			for (Lie* End : { &Lies[K], &Lies[K + 1] })
			{
				End->Closes[0] = std::max(End->Closes[0], Port);
				End->Closes[1] = std::max(End->Closes[1], -Port);
			}
		}
		std::vector<Lane> Lanes;
		std::vector<float> Arms, Foams, Room;
		std::vector<uint8_t> Laid;
		std::vector<float> Shares(static_cast<size_t>(Points)), Offs(static_cast<size_t>(Points));
		for (size_t K = 0; K + 1 < Line.size(); ++K)
		{
			const Node& A = Line[K];
			const Node& B = Line[K + 1];
			// (a path broken where time jumped)
			if (K > 0 && A.T - B.T > 6.0)
			{
				continue;
			}
			if (std::max(A.Made, B.Made) < 0.02)
			{
				continue;
			}
			if (bNew && A.Along <= AllKept)
			{
				break; // (all that follows is older still)
			}
			if (bOld && B.Along >= CutA)
			{
				continue;
			}
			double Dx = A.X - B.X, Dy = A.Y - B.Y;
			const double Run = std::hypot(Dx, Dy);
			if (Run < 0.001) // (she lay still between the two)
			{
				continue;
			}
			Dx /= Run;
			Dy /= Run;
			const double Wide = std::max(Reach(A), Reach(B));
			// (nothing of it in the picture)
			const double Mid[2] = { 0.5 * (A.X + B.X) - West, 0.5 * (A.Y + B.Y) - South }, Round = Wide + 0.5 * Run + Cell;
			if (Mid[0] < -Round || Mid[1] < Into.From * Cell - Round || Mid[0] > Across + Round || Mid[1] > Into.To * Cell + Round)
			{
				continue;
			}
			const double Ax = Lies[K].X, Ay = Lies[K].Y, Bx = Lies[K + 1].X, Bz = Lies[K + 1].Y;
			const float CloseA[2] = { Lies[K].Closes[0], Lies[K].Closes[1] }, CloseB[2] = { Lies[K + 1].Closes[0], Lies[K + 1].Closes[1] };
			// Row by row, over the four corners' own breadth.
			const double Corner[4][2] = { { A.X - Ax * Wide, A.Y - Ay * Wide }, { A.X + Ax * Wide, A.Y + Ay * Wide }, { B.X + Bx * Wide, B.Y + Bz * Wide }, { B.X - Bx * Wide, B.Y - Bz * Wide } };
			const auto [LowY, HighY] = std::minmax({ Corner[0][1], Corner[1][1], Corner[2][1], Corner[3][1] });
			const int Y0 = std::max(Into.From, static_cast<int>(std::floor((LowY - South) / Cell)) - 1), Y1 = std::min(Into.To - 1, static_cast<int>(std::ceil((HighY - South) / Cell)) + 1);
			if (Y0 > Y1)
			{
				continue;
			}
			// (how much of its water is this picture's, at both its ends: see Parting)
			const float ToB = static_cast<float>(B.Along - A.Along);
			const float PastA = static_cast<float>(CutA - A.Along), PastB = static_cast<float>(CutB - A.Along), EaseCut = static_cast<float>(CutEase);
			auto MineAt = [&](float Older)
			{
				const float KeptA = Slope(PastA, PastA - EaseCut, Older);
				return bOld ? KeptA : 1.0f - KeptA + (KeptA - Slope(PastB, PastB - EaseCut, Older)) * ShareB;
			};
			const bool bParted = Shared && (MineAt(0.0f) < 1.0f || MineAt(ToB) < 1.0f);
			if (bParted && MineAt(0.0f) <= 0.0f && MineAt(ToB) <= 0.0f)
			{
				continue;
			}
			// What holds across it, at the ends of short stretches beside her and of longer ones far astern.
			const double Piece = std::max(std::clamp(0.02 * (std::max(A.Back, 0.0) + 20.0), 0.6, 15.0), 0.8 * Cell);
			const int Pieces = std::clamp(static_cast<int>(std::ceil(Run / Piece)), 1, 2000);
			Lanes.resize(static_cast<size_t>(Pieces) + 1);
			float Reaches = 0.0f, Breaks = 0.0f, Nets = 0.0f, Fades = 0.0f;
			for (int P = 0; P <= Pieces; ++P)
			{
				const double Share = static_cast<double>(P) / Pieces;
				By Her;
				Her.Long = L;
				Her.Beam = Of.Beam;
				Her.Rake = StemAft(Of);
				Her.Point = Cell;
				Her.X = A.Back + (B.Back - A.Back) * Share;
				Her.Speed = A.Speed + (B.Speed - A.Speed) * Share;
				Her.Made = A.Made + (B.Made - A.Made) * Share;
				Her.Age = std::max(Now - (A.T + (B.T - A.T) * Share), 0.0);
				Lane& In = Lanes[static_cast<size_t>(P)];
				In = LaneBy(Her);
				Reaches = std::max({ Reaches, In.Reach, In.Clear < 1.0f ? In.Hull + 6.0f : 0.0f });
				Breaks = std::max(Breaks, In.Breaks);
				Nets = std::max(Nets, In.Clear3 * In.Net);
				Fades = std::max(Fades, In.Fade);
			}
			// The water is worked out along lines across her path, and between two of them, and between two places on one, it is
			// eased: a line costs far less than its places one by one. They stand as close as what is seen of it asks: her wave's
			// arms, whose picture has a point every quarter of V^2 / g, the pattern in her foam, and never closer than the points of
			// this picture need.
			const double Pointed = 1.0 / std::max(static_cast<double>(std::max(Lanes.front().Unit, Lanes.back().Unit)), 1e-3);
			double Apart = Nets > 0.03f ? 1.0 : std::clamp(0.02 * A.Back, 4.5, 9.0);
			Apart = Fades > 0.002f ? std::min(Apart, 0.25 * Pointed) : Apart;
			const double Loose = Nets > 0.03f ? 0.8 : 1.0;
			const int Finer = std::clamp(static_cast<int>(std::ceil(Run / Pieces / std::max(Apart, Loose * Cell) - 0.01)), 1, 16), Rows = Pieces * Finer;
			const auto Row = [&](int R)
			{
				const int P = std::min(R / Finer, Pieces - 1);
				return Between(Lanes[static_cast<size_t>(P)], Lanes[static_cast<size_t>(P) + 1], static_cast<float>(R - P * Finer) / static_cast<float>(Finer));
			};
			const bool bArms = Fades > 0.002f;
			constexpr size_t Cols = Wedge::Cols;
			if (bArms)
			{
				// (two for each line: as they roll, and in metres)
				Arms.resize((static_cast<size_t>(Rows) + 1) * Cols * 2);
				for (int R = 0; R <= Rows; ++R)
				{
					float* const Rolls = Arms.data() + static_cast<size_t>(R) * Cols * 2;
					const Lane Her = Row(R);
					ArmsAcross(Her, Rolls, Rolls + Cols);
					if (Her.Breaks > 0.02f)
					{
						// (as far out as they break)
						size_t C = Cols - 1;
						while (C > 0 && Rolls[C] <= 0.62f)
						{
							--C;
						}
						Reaches = std::max(Reaches, C > 0 ? std::min(static_cast<float>(C + 1) * static_cast<float>(Wedge::Step) / Her.Unit, static_cast<float>(Wide)) : 0.0f);
					}
				}
			}
			const double Close = Nets > 0.03f ? 0.8 : 2.0;
			const float Step = static_cast<float>(std::max((Nets > 0.03f ? 0.5 : 0.65) * Cell, std::min(0.3 + 0.004 * std::max(A.Back, 0.0), Close)));
			const int Many = std::max(static_cast<int>(std::ceil(Reaches / Step)), 1);
			const size_t Pitch = (static_cast<size_t>(Many) + 1) * 4;
			// (one to port and one to starboard for each line, worked out when a point of the picture first asks for them)
			Foams.resize((static_cast<size_t>(Rows) + 1) * Pitch * 2);
			Laid.assign(static_cast<size_t>(Rows) + 1, 0);
			Room.resize(Pitch);
			auto LayRow = [&](int R)
			{
				uint8_t& bLaid = Laid[static_cast<size_t>(R)];
				if (bLaid)
				{
					return;
				}
				bLaid = 1;
				const Lane Her = Row(R);
				const float* const Rolls = bArms ? Arms.data() + static_cast<size_t>(R) * Cols * 2 : nullptr;
				for (int Star = 0; Star < 2; ++Star)
				{
					FoamAcross(Her, static_cast<float>(A.Along + (B.Along - A.Along) * R / Rows), Of.Key, Star, Step, Many, Rolls, bArms ? Rolls + Cols : nullptr, Room.data(), Foams.data() + (static_cast<size_t>(R) * 2 + static_cast<size_t>(Star)) * Pitch);
				}
			};
			const float FoamOut = static_cast<float>(Many) * Step, PerStep = 1.0f / Step;
			const float UnitA = Lanes.front().Unit * static_cast<float>(1.0 / Wedge::Step), UnitOn = Lanes.back().Unit * static_cast<float>(1.0 / Wedge::Step) - UnitA;
			const float FirstDa = static_cast<float>(-(West + 0.5 * Cell - A.X) * Ay), FirstDb = static_cast<float>(-(West + 0.5 * Cell - B.X) * Bz);
			const float Fdx = static_cast<float>(Dx), Fdy = static_cast<float>(Dy), Fwide = static_cast<float>(Wide), Frun = static_cast<float>(Run), Fcell = static_cast<float>(Cell), Frows = static_cast<float>(Rows);
			const float SinceA = static_cast<float>(A.Along - Begun), StaysA = Lies[K].Stays, StaysB = Lies[K + 1].Stays;
			// (most of a wake is neither shared, nor just begun, nor bent so far that her waves are eased out)
			const bool bWhole = !bParted && std::min(SinceA, SinceA + ToB) >= ComesIn && std::min(StaysA, StaysB) >= 1.0f && Fwide * std::max({ CloseA[0], CloseA[1], CloseB[0], CloseB[1] }) <= 0.45f;
			for (int Iy = Y0; Iy <= Y1; ++Iy)
			{
				const double Py = South + (Iy + 0.5) * Cell;
				double Least = 1e30, Most = -1e30;
				for (int C = 0; C < 4; ++C)
				{
					for (int E = C + 1; E < 4; ++E)
					{
						const double* P = Corner[C];
						const double* Q = Corner[E];
						const double Under = std::min(P[1], Q[1]) - Cell, Over = std::max(P[1], Q[1]) + Cell;
						if (Py < Under || Py > Over)
						{
							continue;
						}
						const double T = std::fabs(Q[1] - P[1]) < 1e-9 ? 0.0 : std::clamp((Py - P[1]) / (Q[1] - P[1]), 0.0, 1.0);
						const double At = P[0] + (Q[0] - P[0]) * T;
						Least = std::min(Least, At);
						Most = std::max(Most, At);
						if (std::fabs(Q[1] - P[1]) < Cell)
						{
							Least = std::min(Least, std::min(P[0], Q[0]));
							Most = std::max(Most, std::max(P[0], Q[0]));
						}
					}
				}
				if (Least > Most) // (no part of it lies in this row)
				{
					continue;
				}
				const double Limit = 2.0 * Points;
				const int XFrom = std::max(0, static_cast<int>(std::floor(std::clamp((Least - West) / Cell, -Limit, Limit))) - 1), XTo = std::min(Points - 1, static_cast<int>(std::ceil(std::clamp((Most - West) / Cell, -Limit, Limit))) + 1);
				if (XFrom > XTo)
				{
					continue;
				}
				const float RowDa = FirstDa + static_cast<float>((Py - A.Y) * Ax), RowDb = FirstDb + static_cast<float>((Py - B.Y) * Bx);
				const float StepDa = static_cast<float>(-Cell * Ay), StepDb = static_cast<float>(-Cell * Bz);
				const float Rx0 = static_cast<float>(West + 0.5 * Cell - A.X), Ry = static_cast<float>(Py - A.Y);
				// (first where each point lies: how far along the piece, and how far out)
				const int Across1 = XTo - XFrom + 1;
				float* __restrict Share = Shares.data();
				float* __restrict Off = Offs.data();
				for (int J = 0; J < Across1; ++J)
				{
					const float Fx = static_cast<float>(XFrom + J);
					// (how far the place lies ahead of the line across her path at A, and at B: behind the one, ahead of the other)
					const float Da = RowDa + StepDa * Fx, Db = RowDb + StepDb * Fx, Along = Da / (Da - Db);
					// (from the point of her path beside it)
					const float Ox = Rx0 + Fcell * Fx + Fdx * Frun * Along, Oy = Ry + Fdy * Frun * Along;
					const float Away = std::sqrt(Ox * Ox + Oy * Oy);
					Share[J] = Da <= 0.0f ? (Db > 0.0f ? Along : -1.0f) : -1.0f;
					Off[J] = Ox * Fdy - Oy * Fdx < 0.0f ? -Away : Away;
				}
				int Drew[2] = { Across1, -1 };
				const size_t Begins = static_cast<size_t>(Iy) * static_cast<size_t>(Points) + static_cast<size_t>(XFrom);
				for (int J = 0; J < Across1; ++J)
				{
					const float Away = std::fabs(Off[J]);
					if (Share[J] < 0.0f || Away > Fwide)
					{
						continue;
					}
					const float Place = Share[J] * Frows;
					const int R = std::min(static_cast<int>(Place), Rows - 1);
					const float On = Place - static_cast<float>(R);
					const int Star = Off[J] < 0.0f ? 0 : 1;
					float W[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
					if (Away < FoamOut)
					{
						if (!(Laid[static_cast<size_t>(R)] & Laid[static_cast<size_t>(R) + 1]))
						{
							LayRow(R);
							LayRow(R + 1);
						}
						const float Out = Away * PerStep;
						const int C = std::min(static_cast<int>(Out), Many - 1);
						const float Past = Out - static_cast<float>(C);
						const float* const P = Foams.data() + (static_cast<size_t>(R) * 2 + static_cast<size_t>(Star)) * Pitch + static_cast<size_t>(C) * 4;
						const float* const Q = P + Pitch * 2;
						for (int N = 0; N < 4; ++N)
						{
							const float Lo = P[N] + (P[N + 4] - P[N]) * Past, Hi = Q[N] + (Q[N + 4] - Q[N]) * Past;
							W[N] = Lo + (Hi - Lo) * On;
						}
					}
					if (bArms)
					{
						const float Out = Away * (UnitA + UnitOn * Share[J]);
						if (Out < static_cast<float>(Cols - 1))
						{
							const int C = static_cast<int>(Out);
							const float Past = Out - static_cast<float>(C);
							const float* const P = Arms.data() + (static_cast<size_t>(R) * 2 + 1) * Cols + static_cast<size_t>(C);
							const float* const Q = P + Cols * 2;
							const float Lo = P[0] + (P[1] - P[0]) * Past, Hi = Q[0] + (Q[1] - Q[0]) * Past;
							W[3] += Lo + (Hi - Lo) * On;
						}
					}
					if (!bWhole)
					{
						// (what of the water here is this picture's: a kept one's part grows from nothing at its cut to all of it CutEase before)
						const float Older = ToB * Share[J], Mine = bParted ? MineAt(Older) : 1.0f;
						if (Mine <= 0.0f)
						{
							continue;
						}
						// (a kept picture's foam comes in with its part of the water; one drawn over it draws its own as far as it is not whole
						// here, and the stronger of the two is what lies there)
						const float Comes = Slope(0.0f, ComesIn, SinceA + Older), Foam = bOld ? Mine * Comes : Comes;
						W[0] *= Foam;
						W[1] *= Foam;
						W[2] *= Foam;
						W[3] *= Mine * Comes * (StaysA + (StaysB - StaysA) * Share[J]) * Slope(0.95f, 0.45f, Away * (CloseA[Star] + (CloseB[Star] - CloseA[Star]) * Share[J]));
					}
					const size_t I = Begins + static_cast<size_t>(J);
					Fresh[I] = std::max(Fresh[I], W[0]);
					Old[I] = std::max(Old[I], W[1]);
					Smooth[I] = std::max(Smooth[I], W[2]);
					Up[I] += W[3];
					Drew[0] = std::min(Drew[0], J);
					Drew[1] = J;
				}
				if (Drew[1] >= 0)
				{
					Into.Touch(XFrom + Drew[0], Iy, XFrom + Drew[1], Iy);
				}
			}
		}
	}

	void Window::LayWash(const Ship& Of, Strip& Into)
	{
		if (Of.Wash.size() != 2 || Cell > 1.6)
		{
			return; // (a point of the broad picture is wider than all of it)
		}
		// Told in her own way: aft of where her stem meets the water, and out from her side.
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across, Stern = SternAft(Of), Fore = 0.5 * Of.Long - StemAft(Of), Pad = 9.0 + 0.1 * Of.Beam, Past = std::max(2.6 * WashOut(Of.Beam), 3.0); // (Past: how far ahead of her stem and astern of her it still shows)
		const double HeadX = Of.X + Of.AheadX * Fore, HeadY = Of.Y + Of.AheadY * Fore, Wide = 0.5 * Of.Beam + Pad;
		const double Round = Of.Long + Pad + Past;
		if (Of.X + Round < West || Of.X - Round > West + Across || Of.Y + Round < South || Of.Y - Round > South + Across)
		{
			return;
		}
		// (her half breadth, a metre apart)
		const int Metres = static_cast<int>(Stern) + 2;
		std::vector<float> Halves(static_cast<size_t>(Metres) + 1);
		for (int K = 0; K <= Metres; ++K)
		{
			Halves[static_cast<size_t>(K)] = static_cast<float>(HullHalf(Of.Long, Of.Beam, K));
		}
		const float Reaches = static_cast<float>(WashOut(Of.Beam)), Per = static_cast<float>((SidePlaces - 1) / Stern), Last = static_cast<float>(Stern);
		const double Cx[4] = { Past, Past, -Stern - Past, -Stern - Past }, Cy[4] = { -Wide, Wide, -Wide, Wide };
		double LowY = 1.0e18, HighY = -1.0e18;
		for (int K = 0; K < 4; ++K)
		{
			const double Y = HeadY + Of.AheadY * Cx[K] - Of.AheadX * Cy[K];
			LowY = std::min(LowY, Y);
			HighY = std::max(HighY, Y);
		}
		const int Y0 = std::max(Into.From, static_cast<int>(std::floor((LowY - South) / Cell))), Y1 = std::min(Into.To - 1, static_cast<int>(std::ceil((HighY - South) / Cell)));
		for (int Iy = Y0; Iy <= Y1; ++Iy)
		{
			// (where this row runs through the rectangle about her: Back = B0 + B1 x, Side = S0 + S1 x, x metres from the picture's west edge)
			const double Py = South + (Iy + 0.5) * Cell - HeadY, Px = West + 0.5 * Cell - HeadX;
			const double B0 = -(Px * Of.AheadX + Py * Of.AheadY), B1 = -Of.AheadX, S0 = Px * Of.AheadY - Py * Of.AheadX, S1 = Of.AheadY;
			double From = 0.0, To = Across;
			auto Cut = [&From, &To](double At, double Goes, double Least, double Most)
			{
				if (std::fabs(Goes) < 1e-9)
				{
					if (At < Least || At > Most)
					{
						To = -1.0;
					}
					return;
				}
				const double A = (Least - At) / Goes, B = (Most - At) / Goes;
				From = std::max(From, std::min(A, B));
				To = std::min(To, std::max(A, B));
			};
			Cut(B0, B1, -Past, Stern + Past);
			Cut(S0, S1, -Wide, Wide);
			const int X0 = static_cast<int>(std::ceil(From / Cell)), X1 = std::min(Points - 1, static_cast<int>(std::floor(To / Cell)));
			if (To < From || X0 > X1)
			{
				continue;
			}
			Into.Touch(X0, Iy, X1, Iy);
			const size_t Row = static_cast<size_t>(Iy) * static_cast<size_t>(Points);
			for (int Ix = X0; Ix <= X1; ++Ix)
			{
				const float At = static_cast<float>(Ix * Cell), Back = static_cast<float>(B0) + static_cast<float>(B1) * At, Side = static_cast<float>(S0) + static_cast<float>(S1) * At;
				const float Held = std::clamp(Back, 0.0f, Last);
				const int M = std::min(static_cast<int>(Held), Metres - 1);
				const float Half = Halves[static_cast<size_t>(M)] + (Halves[static_cast<size_t>(M) + 1] - Halves[static_cast<size_t>(M)]) * (Held - static_cast<float>(M));
				const float Ends = Back - Held, Out = std::sqrt(std::max(std::fabs(Side) - Half, 0.0f) * std::max(std::fabs(Side) - Half, 0.0f) + Ends * Ends);
				if (std::fabs(Side) < Half - 1.2f)
				{
					continue; // (under her)
				}
				// (ahead of her stem and astern of her the two sides' water runs together)
				const float Starboard = std::clamp(0.5f + 0.5f * Side / std::max(Half, 1.5f), 0.0f, 1.0f);
				const SideWash &Port = Of.Wash[0], &Right = Of.Wash[1];
				const float P = Held * Per;
				const int K = std::min(static_cast<int>(P), SidePlaces - 2);
				const float F = P - static_cast<float>(K);
				auto Read = [K, F, Starboard](const float (&A)[SidePlaces], const float (&B)[SidePlaces]) { return (A[K] + (A[K + 1] - A[K]) * F) * (1.0f - Starboard) + (B[K] + (B[K + 1] - B[K]) * F) * Starboard; };
				const size_t I = Row + static_cast<size_t>(Ix);
				const float Far = Out / Reaches;
				if (Far < 2.6f)
				{
					Up[I] += Read(Port.Up, Right.Up) * std::exp(-Far * Far);
				}
				const float New = Read(Port.Fresh, Right.Fresh), Left = Read(Port.Old, Right.Old);
				if (New + Left > 0.03f)
				{
					// (its edge wanders by the place on the water, so that it lies there while she goes on)
					const float Wx = static_cast<float>(West + (Ix + 0.5) * Cell - 1024.0 * std::floor(West / 1024.0)), Wy = static_cast<float>(South + (Iy + 0.5) * Cell - 1024.0 * std::floor(South / 1024.0));
					const float Rag = 0.6f * Wander(Wx * 0.37f, Wy * 0.37f, 207) + 0.4f * Wander(Wx * 1.1f, Wy * 1.1f, 208);
					const float Broad = 0.5f + 3.6f * std::sqrt(New) * (0.25f + 1.2f * Rag), Thin = 1.4f + 5.0f * Rag;
					Fresh[I] = std::max(Fresh[I], 0.78f * New * Slope(Broad, 0.25f * Broad, Out) * (0.45f + 0.75f * Rag));
					Old[I] = std::max(Old[I], 0.72f * Left * Slope(Thin, 0.3f * Thin, Out) * (0.5f + 0.7f * Rag));
				}
			}
		}
	}

	void Window::LayTrack(const Track& Of, Strip& Into)
	{
		if (Of.Run < 1.0 || Of.Strong <= 0.0)
		{
			return;
		}
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across;
		const double TailX = Of.HeadX - Of.WayX * Of.Run, TailY = Of.HeadY - Of.WayY * Of.Run, Pad = 6.0 + 2.0 * Cell;
		const int X0 = std::max(0, static_cast<int>((std::min(Of.HeadX, TailX) - Pad - West) / Cell)), X1 = std::min(Points - 1, static_cast<int>((std::max(Of.HeadX, TailX) + Pad - West) / Cell));
		const int Y0 = std::max(Into.From, static_cast<int>((std::min(Of.HeadY, TailY) - Pad - South) / Cell)), Y1 = std::min(Into.To - 1, static_cast<int>((std::max(Of.HeadY, TailY) + Pad - South) / Cell));
		if (X0 > X1 || Y0 > Y1)
		{
			return;
		}
		Into.Touch(X0, Y0, X1, Y1);
		for (int Iy = Y0; Iy <= Y1; ++Iy)
		{
			for (int Ix = X0; Ix <= X1; ++Ix)
			{
				const double Px = West + (Ix + 0.5) * Cell - Of.HeadX, Py = South + (Iy + 0.5) * Cell - Of.HeadY;
				const double Back = -(Px * Of.WayX + Py * Of.WayY), Off = Px * Of.WayY - Py * Of.WayX;
				if (Back < -1.0 || Back > Of.Run)
				{
					continue;
				}
				// (bubbles rise some way behind it, spread three times as wide and thin out)
				const double Share = Back / Of.Run, Half = 0.8 + 2.2 * Share, Drawn = std::max(Half, 0.7 * Cell);
				const double Along = Of.Along - Back, Rag = Wander(static_cast<float>(Along / 3.0), static_cast<float>(Off / 1.6), 51);
				const double In = std::exp(-(Off / Drawn) * (Off / Drawn)) * Half / Drawn * Ease(-1.0, 7.0, Back) * std::pow(1.0 - Share, 1.2) * Of.Strong;
				const size_t I = static_cast<size_t>(Iy) * static_cast<size_t>(Points) + static_cast<size_t>(Ix);
				Fresh[I] = std::max(Fresh[I], static_cast<float>(0.55 * In * std::exp(-Share * 5.0) * (0.6 + 0.6 * Rag)));
				Old[I] = std::max(Old[I], static_cast<float>(In * (0.45 + 0.6 * Rag)));
				Smooth[I] = std::max(Smooth[I], static_cast<float>(0.7 * In));
			}
		}
	}

	void UnderFlames(Patch& Oil, double Ax, double Ay, double Bx, double By, double Much)
	{
		// (a wide rag of oil round the flames, never a clean oval: what it covers varies from half to one and a half times)
		const double A = std::hypot(Ax, Ay), B = std::hypot(Bx, By), Spread = 0.6 + 0.4 * Much;
		Oil.WayX = A > 0.01 ? Ax / A : 0.0;
		Oil.WayY = A > 0.01 ? Ay / A : 1.0;
		Oil.A = (1.45 * A + 6.0) * Spread;
		Oil.B = (1.45 * B + 6.0) * Spread;
		Oil.Oil = 0.92 * Much;
		Oil.Smooth = 0.5 * Much;
		Oil.Ragged = 0.5;
	}

	void Window::LayPatch(const Patch& Of, Strip& Into)
	{
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across, Pad = 1.6 * std::max(Of.A, Of.B) + 2.0 * Cell;
		const int X0 = std::max(0, static_cast<int>((Of.X - Pad - West) / Cell)), X1 = std::min(Points - 1, static_cast<int>((Of.X + Pad - West) / Cell));
		const int Y0 = std::max(Into.From, static_cast<int>((Of.Y - Pad - South) / Cell)), Y1 = std::min(Into.To - 1, static_cast<int>((Of.Y + Pad - South) / Cell));
		const double A = std::max(Of.A, 0.6 * Cell), B = std::max(Of.B, 0.6 * Cell), Thin = std::max(Of.A, 0.05) * std::max(Of.B, 0.05) / (A * B);
		const double Lobe = 0.35 * std::min(A, B) + 0.3;
		if (X0 > X1 || Y0 > Y1)
		{
			return;
		}
		Into.Touch(X0, Y0, X1, Y1);
		for (int Iy = Y0; Iy <= Y1; ++Iy)
		{
			for (int Ix = X0; Ix <= X1; ++Ix)
			{
				const double Px = West + (Ix + 0.5) * Cell - Of.X, Py = South + (Iy + 0.5) * Cell - Of.Y;
				const double U = (Px * Of.WayX + Py * Of.WayY) / A, V = (Px * Of.WayY - Py * Of.WayX) / B;
				const double Rag = 0.65 * Wander(static_cast<float>(Px / Lobe), static_cast<float>(Py / Lobe), 61 + (Of.Seed & 63)) + 0.35 * Wander(static_cast<float>(Px / (0.3 * Lobe)), static_cast<float>(Py / (0.3 * Lobe)), 162 + (Of.Seed & 63));
				const double R = std::hypot(U, V) * (1.0 + 2.0 * Of.Ragged * (Rag - 0.5));
				if (R > 1.0)
				{
					continue;
				}
				double In = Ease(1.0, 0.72, R);
				const double Mid = Ease(1.0, 0.0, R);
				if (Of.Hollow > 0.0)
				{
					In *= Ease(Of.Hollow - 0.2, Of.Hollow + 0.1, R);
				}
				In *= Thin;
				const size_t I = static_cast<size_t>(Iy) * static_cast<size_t>(Points) + static_cast<size_t>(Ix);
				Fresh[I] = std::max(Fresh[I], static_cast<float>(Of.Fresh * In * (0.65 + 0.7 * Rag)));
				Old[I] = std::max(Old[I], static_cast<float>(Of.Old * In * (0.5 + Rag)));
				Smooth[I] = std::max(Smooth[I], static_cast<float>(Of.Smooth * In));
				Oil[I] = std::max(Oil[I], static_cast<float>(Of.Oil * In));
				Sheen[I] = std::max(Sheen[I], static_cast<float>(std::min(1.6 * Of.Oil, 1.0) * Ease(1.0, 0.85, R) * Thin));
				Up[I] += static_cast<float>(Of.Up * Mid);
			}
		}
		Into.bOil = Into.bOil || Of.Oil > 0.0;
	}

	namespace
	{
		/** How ragged a scar is from place to place, 0 to 1: four squares of it over three times its reach, worked out once for all. */
		struct Rags
		{
			static constexpr int Side = 144;
			static constexpr float Over = 1.5f; // (the square's half breadth, in the scar's own reaches)
			std::vector<float> At;
			Rags() : At(static_cast<size_t>(4 * Side * Side))
			{
				for (int K = 0; K < 4; ++K)
				{
					for (int Y = 0; Y < Side; ++Y)
					{
						for (int X = 0; X < Side; ++X)
						{
							const float U = (static_cast<float>(X) / static_cast<float>(Side - 1) * 2.0f - 1.0f) * Over, V = (static_cast<float>(Y) / static_cast<float>(Side - 1) * 2.0f - 1.0f) * Over;
							At[static_cast<size_t>((K * Side + Y) * Side + X)] = 0.55f * Wander(U * 2.7f, V * 2.7f, 81 + K) + 0.45f * Wander(U * 8.1f, V * 8.1f, 91 + K);
						}
					}
				}
			}
		};
		const Rags& Ragged()
		{
			static const Rags All;
			return All;
		}
	}

	void Window::LayScar(const Scar& Of, double Now, Strip& Into)
	{
		const double Age = Now - Of.T;
		if (Age < 0.0 || Now >= Of.Ends() || !(Of.Reach > 0.5 * Cell)) // (or all of it within one point of this picture)
		{
			return;
		}
		// How far out its foam has come: from the column's foot, quickly at first, all of it when the water is down; then it only
		// spreads a little. [EST: photographs of heavy shells falling at Samar and off Java]
		const double Down = std::max(Of.Down, 0.5), Lasts = std::max(Of.Lasts, 1.0), After = std::max(Age - Down, 0.0), Gone = After / (4.0 * Lasts);
		const double Opens = (1.0 - std::exp(-2.2 * std::min(Age / Down, 1.0))) / (1.0 - std::exp(-2.2));
		const double Out = Of.Reach * (0.26 + 0.74 * Opens + 0.25 * Gone), Drawn = std::max(Out, 0.6 * Cell);
		const float Thin = static_cast<float>(Out * Out / (Drawn * Drawn));
		// (white while it falls and a little after, then old foam that thins from its hollows, till only shreds of it are left)
		const float White = Thin * static_cast<float>((Of.bBoil ? 0.55 : 1.0) * Ease(0.0, 0.3, Age) * std::exp(-After / (0.35 * Lasts)));
		const float Lies = Thin * static_cast<float>((Of.bBoil ? 0.8 : 1.0) * Ease(0.1 * Down, 0.7 * Down, Age) * (1.0 - 0.22 * Ease(0.0, 0.45, Gone)) * (1.0 - Ease(0.6, 1.0, Gone)));
		const float Calm = Thin * static_cast<float>(0.55 * Ease(0.3 * Down, Down, Age) * (1.0 - Ease(0.3, 1.0, Gone)));
		const float Torn = static_cast<float>(-0.3 + 0.95 * std::min(Gone / 0.85, 1.0));
		const double Wide = 1.34 * Drawn; // (Rags reaches past it)
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across;
		const int Y0 = std::max(Into.From, static_cast<int>(std::ceil(std::max((Of.Y - Wide - South) / Cell - 0.5, 0.0)))), Y1 = std::min(Into.To - 1, static_cast<int>(std::floor(std::min((Of.Y + Wide - South) / Cell - 0.5, static_cast<double>(Points)))));
		if (Y0 > Y1 || Of.X + Wide < West || Of.X - Wide > West + Across)
		{
			return;
		}
		// (each its own way round, and one of the four pictures of rags)
		const double Turn = 2.399963 * Of.Seed;
		const float Per = static_cast<float>(1.0 / Drawn), Cos = static_cast<float>(std::cos(Turn)) * Per, Sin = static_cast<float>(std::sin(Turn)) * Per;
		const float* const Rag = Ragged().At.data() + static_cast<size_t>(Of.Seed & 3) * static_cast<size_t>(Rags::Side * Rags::Side);
		constexpr float Half = 0.5f * static_cast<float>(Rags::Side - 1), Reads = Half / Rags::Over;
		const float Fcell = static_cast<float>(Cell);
		for (int Iy = Y0; Iy <= Y1; ++Iy)
		{
			const double Py = South + (Iy + 0.5) * Cell - Of.Y, Span = std::sqrt(std::max(Wide * Wide - Py * Py, 0.0));
			const int X0 = static_cast<int>(std::ceil(std::clamp((Of.X - Span - West) / Cell - 0.5, 0.0, static_cast<double>(Points)))), X1 = static_cast<int>(std::floor(std::clamp((Of.X + Span - West) / Cell - 0.5, -1.0, static_cast<double>(Points - 1))));
			if (X0 > X1)
			{
				continue;
			}
			Into.Touch(X0, Iy, X1, Iy);
			const float Y = static_cast<float>(Py), West0 = static_cast<float>(West + 0.5 * Cell - Of.X);
			const size_t Row = static_cast<size_t>(Iy) * static_cast<size_t>(Points);
			for (int Ix = X0; Ix <= X1; ++Ix)
			{
				const float X = West0 + Fcell * static_cast<float>(Ix);
				const size_t I = Row + static_cast<size_t>(Ix);
				const float U = (X * Cos + Y * Sin) * Reads + Half, V = (Y * Cos - X * Sin) * Reads + Half;
				const int C = static_cast<int>(U), R = static_cast<int>(V);
				const float A = U - static_cast<float>(C), B = V - static_cast<float>(R);
				const float* const P = Rag + R * Rags::Side + C;
				const float Lo = P[0] + (P[1] - P[0]) * A, Hi = P[Rags::Side] + (P[Rags::Side + 1] - P[Rags::Side]) * A, Has = Lo + (Hi - Lo) * B;
				// (thinner outward, so that the lace opens there and the patch has no edge: a sheet cut out would look like ice)
				const float Far = std::sqrt(X * X + Y * Y) * Per * (0.68f + 0.70f * Has), In = Slope(1.0f, 0.42f, Far), Curds = std::clamp(1.9f * Has - 0.45f, 0.0f, 1.0f);
				const float Holds = Slope(Torn - 0.25f, Torn + 0.25f, Has);
				Fresh[I] = std::max(Fresh[I], White * In * (0.22f + 0.66f * Curds));
				Old[I] = std::max(Old[I], Lies * In * (0.26f + Holds * (0.18f + 0.30f * Curds)));
				Smooth[I] = std::max(Smooth[I], Calm * In);
			}
		}
	}

	void Window::LayClosing(const Closing& Of, Strip& Into)
	{
		const size_t Many = static_cast<size_t>(std::max(Of.Down, 0)) * static_cast<size_t>(std::max(Of.Over, 0));
		if (Of.Down < 2 || Of.Over < 2 || !(Of.Cell > 0.0) || Of.Fresh.size() != Many || Of.Old.size() != Many || Of.Up.size() != Many)
		{
			return;
		}
		// (its net lies slantwise in this picture: each point of the picture between its corners reads it, and in a coarse picture the
		// mean of all it covers)
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across, Long = (Of.Down - 1) * Of.Cell, Wide = (Of.Over - 1) * Of.Cell;
		const double Ex = Of.WayX * Long, Ey = Of.WayY * Long, Sx = Of.WayY * Wide, Sy = -Of.WayX * Wide;
		const double X0m = Of.X + std::min(Ex, 0.0) + std::min(Sx, 0.0), X1m = Of.X + std::max(Ex, 0.0) + std::max(Sx, 0.0), Y0m = Of.Y + std::min(Ey, 0.0) + std::min(Sy, 0.0), Y1m = Of.Y + std::max(Ey, 0.0) + std::max(Sy, 0.0);
		if (X1m < West || X0m > West + Across || Y1m < South || Y0m > South + Across)
		{
			return;
		}
		const int Y0 = std::max(Into.From, static_cast<int>(std::ceil(std::max((Y0m - South) / Cell - 0.5, 0.0)))), Y1 = std::min(Into.To - 1, static_cast<int>(std::floor(std::min((Y1m - South) / Cell - 0.5, static_cast<double>(Points)))));
		const int Reads = std::clamp(static_cast<int>(std::lround(Cell / Of.Cell)), 1, 8);
		const float Share = 1.0f / static_cast<float>(Reads * Reads), Per = static_cast<float>(1.0 / Of.Cell);
		const float DownX = static_cast<float>(Of.WayX) * Per, DownY = static_cast<float>(Of.WayY) * Per, LastR = static_cast<float>(Of.Down - 1), LastC = static_cast<float>(Of.Over - 1);
		for (int Iy = Y0; Iy <= Y1; ++Iy)
		{
			// (the stretch of this row that lies on the net)
			const double Py = South + (Iy + 0.5) * Cell - Of.Y;
			double From = X0m, To = X1m;
			auto Within = [&From, &To, &Of](double Slope, double Rest, double Most)
			{
				// 0 <= Slope * (x - Of.X) + Rest <= Most
				if (std::fabs(Slope) < 1.0e-9)
				{
					To = Rest < 0.0 || Rest > Most ? -1.0e9 : To;
					return;
				}
				const double A = Of.X - Rest / Slope, B = Of.X + (Most - Rest) / Slope;
				From = std::max(From, std::min(A, B));
				To = std::min(To, std::max(A, B));
			};
			Within(Of.WayX, Py * Of.WayY, Long);
			Within(Of.WayY, -Py * Of.WayX, Wide);
			const int X0 = static_cast<int>(std::ceil(std::clamp((From - West) / Cell - 0.5, 0.0, static_cast<double>(Points)))), X1 = static_cast<int>(std::floor(std::clamp((To - West) / Cell - 0.5, -1.0, static_cast<double>(Points - 1))));
			int First = Points, Last = -1;
			for (int Ix = X0; Ix <= X1; ++Ix)
			{
				float New = 0.0f, Lain = 0.0f, Heaved = 0.0f;
				for (int K = 0; K < Reads * Reads; ++K)
				{
					const double Px = West + (Ix + (K % Reads + 0.5) / Reads) * Cell - Of.X, Qy = Py + ((K / Reads + 0.5) / Reads - 0.5) * Cell;
					const float R = static_cast<float>(Px) * DownX + static_cast<float>(Qy) * DownY, C = static_cast<float>(Px) * DownY - static_cast<float>(Qy) * DownX;
					if (R < 0.0f || C < 0.0f || R >= LastR || C >= LastC)
					{
						continue;
					}
					const int Ri = static_cast<int>(R), Ci = static_cast<int>(C);
					const float A = R - static_cast<float>(Ri), B = C - static_cast<float>(Ci), Of0 = (1.0f - A) * (1.0f - B), Of1 = (1.0f - A) * B, Of2 = A * (1.0f - B), Of3 = A * B;
					const size_t I = static_cast<size_t>(Ri) * static_cast<size_t>(Of.Over) + static_cast<size_t>(Ci), J = I + static_cast<size_t>(Of.Over);
					New += Of0 * Of.Fresh[I] + Of1 * Of.Fresh[I + 1] + Of2 * Of.Fresh[J] + Of3 * Of.Fresh[J + 1];
					Lain += Of0 * Of.Old[I] + Of1 * Of.Old[I + 1] + Of2 * Of.Old[J] + Of3 * Of.Old[J + 1];
					Heaved += Of0 * Of.Up[I] + Of1 * Of.Up[I + 1] + Of2 * Of.Up[J] + Of3 * Of.Up[J + 1];
				}
				if (New + Lain < 0.004f / Share)
				{
					continue;
				}
				First = std::min(First, Ix);
				Last = Ix;
				const size_t At = static_cast<size_t>(Iy) * static_cast<size_t>(Points) + static_cast<size_t>(Ix);
				Fresh[At] = std::max(Fresh[At], New * Share);
				Old[At] = std::max(Old[At], Lain * Share);
				Smooth[At] = std::max(Smooth[At], 0.5f * Lain * Share);
				Up[At] += Heaved * Share;
			}
			if (First <= Last)
			{
				Into.Touch(First, Iy, Last, Iy);
			}
		}
	}

	void Window::LayOil(const OilNet& Of, Strip& Into)
	{
		// Each triangle over the places of a fine grid that lie in it, one row of them after another; every point of the picture gets
		// the mean of its own. No place lies in two triangles that share a side, nor between them, so the net leaves no seam; and a band
		// narrower than a point of a broad picture stands there as pale as it is narrow, and does not break up into dots.
		const double West = Mx - 0.5 * Across, South = My - 0.5 * Across;
		const int Finer = std::clamp(static_cast<int>(std::ceil(Cell / 1.6)), 1, 4), Many = Points * Finer;
		const double Small = Cell / Finer;
		const float Part = 1.0f / static_cast<float>(Finer * Finer);
		// (the first place whose middle lies at or past V)
		auto FirstAt = [Small](double V, int Least, int Most) { return static_cast<int>(std::clamp(std::ceil(V / Small - 0.5), static_cast<double>(Least), static_cast<double>(Most))); };
		for (size_t T = 0; T + 2 < Of.Index.size(); T += 3)
		{
			const OilPoint* P[3] = { &Of.Points[static_cast<size_t>(Of.Index[T])], &Of.Points[static_cast<size_t>(Of.Index[T + 1])], &Of.Points[static_cast<size_t>(Of.Index[T + 2])] };
			if (P[0]->Thin + P[1]->Thin + P[2]->Thin + P[0]->Thick + P[1]->Thick + P[2]->Thick <= 0.0f)
			{
				continue;
			}
			// (from south to north, so that a side is walked the same way by both its triangles)
			std::sort(P, P + 3, [](const OilPoint* A, const OilPoint* B) { return A->Y < B->Y || (A->Y == B->Y && A->X < B->X); });
			const OilPoint &A = *P[0], &B = *P[1], &C = *P[2];
			const int J0 = FirstAt(A.Y - South, Into.From * Finer, Into.To * Finer), J1 = FirstAt(C.Y - South, Into.From * Finer, Into.To * Finer);
			const double Area = (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
			if (J0 >= J1 || std::fabs(Area) < 1e-6 || std::max({ A.X, B.X, C.X }) < West || std::min({ A.X, B.X, C.X }) > West + Across)
			{
				continue;
			}
			auto Leans = [&](float OilPoint::* What, double& East, double& North)
			{
				const double Vb = B.*What - A.*What, Vc = C.*What - A.*What;
				East = (Vb * (C.Y - A.Y) - Vc * (B.Y - A.Y)) / Area;
				North = (Vc * (B.X - A.X) - Vb * (C.X - A.X)) / Area;
			};
			double ThickEast = 0.0, ThickNorth = 0.0, ThinEast = 0.0, ThinNorth = 0.0;
			Leans(&OilPoint::Thick, ThickEast, ThickNorth);
			Leans(&OilPoint::Thin, ThinEast, ThinNorth);
			const float ThickOn = static_cast<float>(ThickEast * Small), ThinOn = static_cast<float>(ThinEast * Small);
			for (int J = J0; J < J1; ++J)
			{
				const double Y = South + (J + 0.5) * Small;
				auto On = [Y](const OilPoint& Lo, const OilPoint& Hi) { return Lo.X + (Hi.X - Lo.X) * ((Y - Lo.Y) / (Hi.Y - Lo.Y)); };
				const double Xa = On(A, C), Xb = Y < B.Y ? On(A, B) : On(B, C);
				const int I0 = FirstAt(std::min(Xa, Xb) - West, 0, Many), I1 = FirstAt(std::max(Xa, Xb) - West, 0, Many);
				if (I0 >= I1)
				{
					continue;
				}
				const double X = West + (I0 + 0.5) * Small;
				float Thick = static_cast<float>(A.Thick + (X - A.X) * ThickEast + (Y - A.Y) * ThickNorth), Thin = static_cast<float>(A.Thin + (X - A.X) * ThinEast + (Y - A.Y) * ThinNorth);
				const size_t Row = static_cast<size_t>(J / Finer) * static_cast<size_t>(Points);
				for (int I = I0; I < I1; ++I)
				{
					const size_t At = Row + static_cast<size_t>(I / Finer);
					Oil[At] += Part * std::max(Thick, 0.0f);
					Sheen[At] += Part * std::max(Thin, 0.0f);
					Thick += ThickOn;
					Thin += ThinOn;
				}
				Into.Touch(I0 / Finer, J / Finer, (I1 - 1) / Finer, J / Finer);
				Into.bOil = true;
			}
		}
	}

	void Window::LayKept(const Kept& First, const Kept& Second, double Share, Strip& In)
	{
		const Window* const Two[2] = { &First.Picture(), &Second.Picture() };
		// Where each of them holds anything, in this window's own points: they lie on the same whole points of the world.
		int Dx[2], Dy[2], X0 = Points, Y0 = Points, X1 = -1, Y1 = -1;
		for (int K = 0; K < 2; ++K)
		{
			const Window& One = *Two[K];
			if (std::fabs(One.Cell - Cell) > 1e-6 * Cell)
			{
				return; // (another size: Rota never pairs them)
			}
			Dx[K] = static_cast<int>(std::lround((One.Mx - Mx) / Cell)) - One.Points / 2 + Points / 2;
			Dy[K] = static_cast<int>(std::lround((One.My - My) / Cell)) - One.Points / 2 + Points / 2;
			if (One.bAny)
			{
				X0 = std::min(X0, One.Low[0] + Dx[K]);
				Y0 = std::min(Y0, One.Low[1] + Dy[K]);
				X1 = std::max(X1, One.High[0] + Dx[K]);
				Y1 = std::max(Y1, One.High[1] + Dy[K]);
			}
		}
		// (only where both pictures reach: outside either there is nothing to ease from or to)
		for (int K = 0; K < 2; ++K)
		{
			X0 = std::max(X0, Dx[K]);
			Y0 = std::max(Y0, Dy[K]);
			X1 = std::min(X1, Dx[K] + Two[K]->Points - 1);
			Y1 = std::min(Y1, Dy[K] + Two[K]->Points - 1);
		}
		X0 = std::max(X0, 0);
		X1 = std::min(X1, Points - 1);
		Y0 = std::max(Y0, In.From);
		Y1 = std::min(Y1, In.To - 1);
		if (X0 > X1 || Y0 > Y1)
		{
			return;
		}
		// (and of that only the tiles in which either holds anything)
		std::vector<uint8_t> Holds(Dirty.size(), 0);
		for (int K = 0; K < 2; ++K)
		{
			const Window& One = *Two[K];
			One.EachRun(One.Dirty, 0, One.Tiles, [&](int Row, int From, int End)
			{
				const int Tx0 = std::max(From * Tile + Dx[K], X0) / Tile, Tx1 = std::min(End * Tile - 1 + Dx[K], X1), Ty1 = std::min((Row + 1) * Tile - 1 + Dy[K], Y1);
				for (int Ty = std::max(Row * Tile + Dy[K], Y0) / Tile; Ty * Tile <= Ty1 && Tx0 * Tile <= Tx1; ++Ty)
				{
					std::fill_n(Holds.begin() + static_cast<std::ptrdiff_t>(Ty) * Tiles + Tx0, Tx1 / Tile - Tx0 + 1, static_cast<uint8_t>(1));
				}
			});
		}
		const float B = static_cast<float>(Share), A = 1.0f - B;
		EachRun(Holds, Y0 / Tile, Y1 / Tile + 1, [&](int Down, int From, int End)
		{
			const int West = std::max(From * Tile, X0), Many = std::min(End * Tile - 1, X1) - West + 1, South = std::max(Down * Tile, Y0), North = std::min(Down * Tile + Tile - 1, Y1);
			In.Touch(West, South, West + Many - 1, North);
			for (int Row = South; Row <= North; ++Row)
			{
				const size_t At = static_cast<size_t>(Row) * static_cast<size_t>(Points) + static_cast<size_t>(West);
				size_t Of[2];
				for (int K = 0; K < 2; ++K)
				{
					Of[K] = static_cast<size_t>(Row - Dy[K]) * static_cast<size_t>(Two[K]->Points) + static_cast<size_t>(West - Dx[K]);
				}
				// (what is white, old or smooth: the stronger of the two; what stands up: both)
				for (std::vector<float> Window::* What : { &Window::Fresh, &Window::Old, &Window::Smooth })
				{
					float* __restrict Out = (this->*What).data() + At;
					const float* __restrict P = (Two[0]->*What).data() + Of[0];
					const float* __restrict Q = (Two[1]->*What).data() + Of[1];
					for (int X = 0; X < Many; ++X)
					{
						const float Lies = A * P[X] + B * Q[X];
						Out[X] = Out[X] < Lies ? Lies : Out[X];
					}
				}
				float* __restrict Out = Up.data() + At;
				const float* __restrict P = Two[0]->Up.data() + Of[0];
				const float* __restrict Q = Two[1]->Up.data() + Of[1];
				for (int X = 0; X < Many; ++X)
				{
					Out[X] += A * P[X] + B * Q[X];
				}
			}
		});
	}

	void Window::Close(const Strip* Of, int Many)
	{
		for (int K = 0; K < Many; ++K)
		{
			Low[0] = std::min(Low[0], Of[K].Low[0]);
			Low[1] = std::min(Low[1], Of[K].Low[1]);
			High[0] = std::max(High[0], Of[K].High[0]);
			High[1] = std::max(High[1], Of[K].High[1]);
			bOiled = bOiled || Of[K].bOil;
			for (size_t T = 0; T < Of[K].Dirty.size() && T < Dirty.size(); ++T)
			{
				Dirty[T] = static_cast<uint8_t>(Dirty[T] | Of[K].Dirty[T]);
			}
		}
		bAny = High[0] >= Low[0] && High[1] >= Low[1];
	}

	void Window::Finish(const Strip* Of, int Many)
	{
		Close(Of, Many);
		size_t Whole = 0;
		for (int L = 0; L < Deep; ++L)
		{
			const size_t S = static_cast<size_t>(std::max(Points >> L, 1));
			Whole += S * S;
		}
		if (MarkBytes.size() != Whole * 4)
		{
			MarkBytes.assign(Whole * 4, 0);
			ShapeHalves.assign(Whole * 4, 0);
			std::fill(Written.begin(), Written.end(), static_cast<uint8_t>(0));
		}
		Filled[0][0] = Filled[0][1] = 0;
		Filled[1][0] = Filled[1][1] = -1;
		if (bAny)
		{
			// (the touched part and a point round it, widened to whole sixteens)
			for (int K = 0; K < 2; ++K)
			{
				Filled[0][K] = std::max(Low[K] - 1, 0) & ~15;
				Filled[1][K] = std::min((High[K] + 1) | 15, Points - 1);
			}
		}
		// Tile by tile, since most of a broad window is empty: a tile that holds something, with its smaller copies down to a single
		// point; one that held something in the last picture and does not now is wiped; no other is touched. Eight kinds of numbers
		// a point, each a run of its own, so that the compiler takes several points at a time: the marks and the height as they were
		// laid, the two slopes made here, the oil's two last.
		constexpr int Kinds = 8;
		const int Tiled = std::min(Deep, 5); // (a tile's sides at these: 16, 8, 4, 2, 1)
		const size_t Side0 = static_cast<size_t>(Points);
		auto WritePart = [this](size_t Put, int S, int X0, int Y0, int Wide, int Tall, const float* const (&Now)[Kinds], const size_t (&Pitch)[Kinds])
		{
			for (int Y = 0; Y < Tall; ++Y)
			{
				const size_t At = (Put + static_cast<size_t>(Y + Y0) * static_cast<size_t>(S) + static_cast<size_t>(X0)) * 4, Row = static_cast<size_t>(Y);
				uint8_t* __restrict M = MarkBytes.data() + At;
				uint16_t* __restrict H = ShapeHalves.data() + At;
				const float* const A = Now[0] + Row * Pitch[0];
				const float* const B = Now[1] + Row * Pitch[1];
				const float* const C = Now[2] + Row * Pitch[2];
				const float* const E = Now[3] + Row * Pitch[3];
				const float* const F = Now[4] + Row * Pitch[4];
				const float* const U = Now[5] + Row * Pitch[5];
				auto Byte = [](float V) { return static_cast<uint8_t>(static_cast<int32_t>(std::min(V, 1.0f) * 255.0f + 0.5f)); };
				for (int X = 0; X < Wide; ++X)
				{
					M[4 * X] = Byte(A[X]);
					M[4 * X + 1] = Byte(B[X]);
					M[4 * X + 2] = Byte(C[X]);
					M[4 * X + 3] = 0;
				}
				for (int X = 0; X < Wide; ++X)
				{
					H[4 * X] = FleetSwell::Half(E[X]);
					H[4 * X + 1] = FleetSwell::Half(F[X]);
					H[4 * X + 2] = FleetSwell::Half(U[X]);
					H[4 * X + 3] = 0;
				}
				if (bOiled)
				{
					const float* const D = Now[6] + Row * Pitch[6];
					const float* const S1 = Now[7] + Row * Pitch[7];
					for (int X = 0; X < Wide; ++X)
					{
						M[4 * X + 3] = Byte(D[X]);
						H[4 * X + 3] = FleetSwell::Half(std::min(S1[X], 1.0f));
					}
				}
			}
		};
		// (each point of the next smaller copy the mean of four)
		const int Many1 = bOiled ? Kinds : 6;
		auto Halve = [](const float* From, size_t Pitch, float* To, size_t ToPitch, int Wide, int Tall)
		{
			for (int Y = 0; Y < Tall; ++Y)
			{
				float* __restrict Out = To + static_cast<size_t>(Y) * ToPitch;
				const float* const In = From + static_cast<size_t>(2 * Y) * Pitch;
				const float* const Over = In + Pitch;
				for (int X = 0; X < Wide; ++X)
				{
					Out[X] = 0.25f * (In[2 * X] + In[2 * X + 1] + Over[2 * X] + Over[2 * X + 1]);
				}
			}
		};
		// (what is wiped)
		std::vector<uint8_t>& Gone = Written;
		for (size_t T = 0; T < Gone.size(); ++T)
		{
			Gone[T] = static_cast<uint8_t>(Gone[T] & (Dirty[T] ^ 1));
		}
		EachRun(Gone, 0, Tiles, [&](int Row, int First, int End)
		{
			size_t Put = 0;
			for (int L = 0; L < Tiled; ++L)
			{
				const size_t S = Side0 >> L, T = static_cast<size_t>(Tile >> L);
				for (size_t Y = static_cast<size_t>(Row) * T; Y < static_cast<size_t>(Row + 1) * T; ++Y)
				{
					const size_t At = (Put + Y * S + static_cast<size_t>(First) * T) * 4, Long = static_cast<size_t>(End - First) * T * 4;
					std::memset(MarkBytes.data() + At, 0, Long);
					std::memset(ShapeHalves.data() + At, 0, Long * sizeof(uint16_t));
				}
				Put += S * S;
			}
		});
		// (room for a row of tiles: its two slopes, then its smaller copies; and for all the tiles as single points)
		const size_t RowRoom = Side0 * static_cast<size_t>(Tile) * 2, CopyRoom = Side0 * static_cast<size_t>(Tile) * Kinds / 2, Single = static_cast<size_t>(Tiles) * static_cast<size_t>(Tiles);
		Halved.assign(RowRoom + CopyRoom + Single * Kinds * 2, 0.0f);
		float* const Slopes = Halved.data();
		float* const Copies = Slopes + RowRoom;
		float* const Points1 = Copies + CopyRoom;
		const float Per = static_cast<float>(0.5 / Cell);
		EachRun(Dirty, 0, Tiles, [&](int Row, int First, int End)
		{
			int X0 = First * Tile, Y0 = Row * Tile, Wide = (End - First) * Tile, Tall = Tile;
			float* const East0 = Slopes;
			float* const North0 = Slopes + static_cast<size_t>(Wide) * Tile;
			for (int Y = Y0; Y < Y0 + Tall; ++Y)
			{
				const float* const H = Up.data() + static_cast<size_t>(Y) * Side0 + X0;
				const float* const Hn = Y + 1 < Points ? H + Points : H;
				const float* const Hs = Y > 0 ? H - Points : H;
				float* __restrict East = East0 + static_cast<size_t>(Y - Y0) * static_cast<size_t>(Wide);
				float* __restrict North = North0 + static_cast<size_t>(Y - Y0) * static_cast<size_t>(Wide);
				auto Steep = [Per](float Rise) { return std::min(std::max(Rise * Per, -1.2f), 1.2f); };
				const int Inner0 = X0 == 0 ? 1 : 0, Inner1 = X0 + Wide == Points ? Wide - 1 : Wide;
				for (int X = Inner0; X < Inner1; ++X)
				{
					East[X] = Steep(H[X + 1] - H[X - 1]);
				}
				if (Inner0 > 0)
				{
					East[0] = Steep(H[1] - H[0]);
				}
				if (Inner1 < Wide)
				{
					East[Wide - 1] = Steep(H[Wide - 1] - H[Wide - 2]);
				}
				for (int X = 0; X < Wide; ++X)
				{
					North[X] = Steep(Hn[X] - Hs[X]);
				}
			}
			const size_t Begins = static_cast<size_t>(Y0) * Side0 + static_cast<size_t>(X0);
			const float* Now[Kinds] = { Fresh.data() + Begins, Old.data() + Begins, Smooth.data() + Begins, East0, North0, Up.data() + Begins, Oil.data() + Begins, Sheen.data() + Begins };
			size_t Pitch[Kinds];
			for (int C = 0; C < Kinds; ++C)
			{
				Pitch[C] = C == 3 || C == 4 ? static_cast<size_t>(Wide) : Side0;
			}
			size_t Put = 0;
			float* Free = Copies;
			for (int L = 0; L < Tiled; ++L)
			{
				const int S = Points >> L;
				WritePart(Put, S, X0, Y0, Wide, Tall, Now, Pitch);
				Put += static_cast<size_t>(S) * static_cast<size_t>(S);
				if (L + 1 == Tiled)
				{
					break;
				}
				X0 /= 2;
				Y0 /= 2;
				Wide /= 2;
				Tall /= 2;
				// (the last of them, a point a tile, stands with all the others of its kind)
				const bool bLast = Tall == 1;
				const size_t Next = static_cast<size_t>(Wide) * static_cast<size_t>(Tall), ToPitch = static_cast<size_t>(bLast ? Tiles : Wide);
				for (int C = 0; C < Many1; ++C)
				{
					float* const To = bLast ? Points1 + Single * static_cast<size_t>(C) + static_cast<size_t>(Y0) * static_cast<size_t>(Tiles) + static_cast<size_t>(X0) : Free + Next * static_cast<size_t>(C);
					Halve(Now[C], Pitch[C], To, ToPitch, Wide, Tall);
					Now[C] = To;
					Pitch[C] = ToPitch;
				}
				Free += Next * static_cast<size_t>(Many1);
			}
		});
		Written = Dirty;
		// The few points of the smallest copies, all of them.
		size_t Put = 0;
		for (int L = 0; L < Tiled; ++L)
		{
			Put += (Side0 >> L) * (Side0 >> L);
		}
		const float* Now[Kinds];
		size_t Pitch[Kinds];
		for (size_t C = 0; C < Kinds; ++C)
		{
			Now[C] = Points1 + Single * C;
			Pitch[C] = static_cast<size_t>(Tiles);
		}
		float* Free = Points1 + Single * Kinds;
		for (int L = Tiled; L < Deep; ++L)
		{
			const int S = Points >> L;
			for (int C = 0; C < Kinds; ++C)
			{
				Halve(Now[C], Pitch[C], Free, static_cast<size_t>(S), S, S);
				Now[C] = Free;
				Pitch[C] = static_cast<size_t>(S);
				Free += static_cast<size_t>(S) * static_cast<size_t>(S);
			}
			WritePart(Put, S, 0, 0, S, S, Now, Pitch);
			Put += static_cast<size_t>(S) * static_cast<size_t>(S);
		}
	}

	double Window::UpAt(double X, double Y) const
	{
		if (!bAny || Up.empty())
		{
			return 0.0;
		}
		const double U = (X - Mx) / Cell + 0.5 * Points - 0.5, V = (Y - My) / Cell + 0.5 * Points - 0.5;
		if (U < 0.0 || V < 0.0 || U >= Points - 1 || V >= Points - 1)
		{
			return 0.0;
		}
		const size_t X0 = static_cast<size_t>(U), Y0 = static_cast<size_t>(V), N = static_cast<size_t>(Points);
		const double A = U - static_cast<double>(X0), B = V - static_cast<double>(Y0);
		return (Up[Y0 * N + X0] * (1.0 - A) + Up[Y0 * N + X0 + 1] * A) * (1.0 - B) + (Up[(Y0 + 1) * N + X0] * (1.0 - A) + Up[(Y0 + 1) * N + X0 + 1] * A) * B;
	}

	void Kept::Draw(const Scene& Of, double X, double Y, double Size)
	{
		When = Of.Now;
		Where.clear();
		for (const Ship& One : Of.Ships)
		{
			// (her wake up to a little behind her stern: what is nearer moves with her. The water her screws heap up there ends some
			// quarter of her own wave's length behind it)
			const double Near = One.bUnderWay ? 8.0 + 0.28 * 2.0 * Pi * One.Speed * One.Speed / G : 0.0;
			Where.push_back({ One.Key, CameTo(One) - Near });
		}
		Drawn.Begin(X, Y, Size);
		Window::Strip Whole;
		const Parting Mine{ &Where, nullptr, 0.0, true };
		Drawn.Lay(Of, 0, Drawn.Side(), Whole, &Mine);
		Drawn.Close(&Whole, 1);
	}

	void Ahead(Scene& Of, double Lead)
	{
		Of.Now += Lead;
		for (Ship& One : Of.Ships)
		{
			if (!One.bUnderWay)
			{
				continue;
			}
			const double Far = One.Speed * Lead;
			One.X += One.AheadX * Far;
			One.Y += One.AheadY * Far;
			if (!One.Path.empty())
			{
				Step& Stern = One.Path.back();
				Stern.X += One.AheadX * Far;
				Stern.Y += One.AheadY * Far;
				Stern.Along += Far;
				Stern.T += Lead;
			}
		}
	}

	// (a quarter wider than the window, whose place moves with the eye and with what it looks at)
	Rota::Rota(int InSide) : Points(InSide), Side(InSide + InSide / 4)
	{
		for (std::shared_ptr<Kept>& One : All)
		{
			One = std::make_shared<Kept>(Side);
		}
	}

	std::shared_ptr<Kept> Rota::Free() const
	{
		for (const std::shared_ptr<Kept>& One : All)
		{
			if (One.use_count() == 1) // (held by nobody else: neither shown, nor being drawn, nor read by a picture)
			{
				std::atomic_thread_fence(std::memory_order_acquire); // (whoever let go of it has done reading)
				return One;
			}
		}
		return nullptr;
	}

	bool Rota::Covers(const Kept& One, double X, double Y, double Size) const
	{
		const Window& P = One.Picture();
		const double Cell = Size / Points, Room = 0.5 * (P.Size() - Size) - Cell;
		return std::fabs(P.Size() / Side - Cell) < 1e-6 * Cell && std::fabs(P.MiddleX() - X) <= Room && std::fabs(P.MiddleY() - Y) <= Room;
	}

	Rota::Pair Rota::For(double Now, double X, double Y, double Size) const
	{
		Pair Out;
		// (the pair whose time it is: when the third is there and the second's moment is past, those two)
		const bool bOn = Third && Second && Now > Second->At();
		const std::shared_ptr<const Kept>& A = bOn ? Second : First;
		const std::shared_ptr<const Kept>& B = bOn ? Third : Second;
		if (!A || !B || !Covers(*A, X, Y, Size) || !Covers(*B, X, Y, Size))
		{
			return Out;
		}
		const double Between = std::max(B->At() - A->At(), 1e-6), Share = (Now - A->At()) / Between;
		if (Share < -0.5 || Share > 2.0)
		{
			return Out; // (of another time: the battle was moved on, or the next is long overdue)
		}
		Out.First = A;
		Out.Second = B;
		Out.Share = std::min(std::max(Share, 0.0), 1.0);
		return Out;
	}

	bool Rota::Wants(double Now, double X, double Y, double Size) const
	{
		if (bDrawing)
		{
			return false;
		}
		return !Third || Now > Second->At() || !For(Now, X, Y, Size).Any();
	}

	std::shared_ptr<Rota::Job> Rota::Next(double Now, double Rate, double X, double Y, double Size, double MoveX, double MoveY, const Scene& Of)
	{
		if (!Wants(Now, X, Y, Size))
		{
			return nullptr;
		}
		const bool bGoesOn = For(Now, X, Y, Size).Any();
		if (bGoesOn && Third && Now > Second->At())
		{
			First = Second;
			Second = Third;
			Third.reset();
		}
		else if (!bGoesOn)
		{
			First.reset();
			Second.reset();
			Third.reset();
		}
		else if (Third)
		{
			return nullptr;
		}
		const double Cell = Size / Points, Most = 0.5 * (Side - Points) * Cell * 0.6, Moves = std::hypot(MoveX, MoveY);
		// (the window has to lie within them for the time of two, and two of them no more than some seconds of the battle apart: while
		// it glides, or the battle is hurried on, they come the quicker)
		const double Every = std::max(std::min(0.4 * Most / std::max(Moves, 1e-3), Slowest / std::max(Rate, 1.0)), Quickest);
		const double Apart = std::max(Every * Rate, 0.02);
		if (!bGoesOn && Moves * 2.0 * Quickest > Most)
		{
			return nullptr; // (the window runs off too fast for any to be worth keeping: it is drawn whole meanwhile)
		}
		std::shared_ptr<Job> Out = std::make_shared<Job>();
		// (where the window will be by then)
		const double Real = bGoesOn ? 1.5 * Every : 0.75 * Every;
		Out->X = X + std::min(std::max(MoveX * Real, -Most), Most);
		Out->Y = Y + std::min(std::max(MoveY * Real, -Most), Most);
		Out->Size = Cell * Side;
		for (int K = 0; K < (bGoesOn ? 1 : 2); ++K)
		{
			Out->Into[K] = Free();
			if (!Out->Into[K])
			{
				return nullptr; // (all still held by pictures being drawn: the next frame)
			}
			Out->Of[K] = Of;
			Ahead(Out->Of[K], bGoesOn ? std::max(Second->At() + Apart - Of.Now, 0.0) : K * Apart);
		}
		bDrawing = true;
		return Out;
	}

	void Rota::Job::Draw()
	{
		for (int K = 0; K < 2; ++K)
		{
			if (Into[K])
			{
				Into[K]->Draw(Of[K], X, Y, Size);
			}
		}
	}

	void Rota::Done(const std::shared_ptr<Job>& Made)
	{
		bDrawing = false;
		if (!Made)
		{
			return;
		}
		if (Made->Into[1])
		{
			First = Made->Into[0];
			Second = Made->Into[1];
			Third.reset();
		}
		else if (Second)
		{
			Third = Made->Into[0];
		}
	}

	void Rota::Clear()
	{
		First.reset();
		Second.reset();
		Third.reset();
		bDrawing = false;
	}
}
