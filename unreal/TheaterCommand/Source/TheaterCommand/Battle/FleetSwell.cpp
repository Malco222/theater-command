#include "Battle/FleetSwell.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace FleetSwell
{
	namespace
	{
		/** A run of luck of its own (splitmix64): the same seed, the same sea. */
		struct Luck
		{
			uint64_t State;
			explicit Luck(uint64_t Seed) : State(Seed) {}
			uint64_t Next()
			{
				State += 0x9E3779B97F4A7C15ull;
				uint64_t Z = State;
				Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
				Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
				return Z ^ (Z >> 31);
			}
			double Unit() { return static_cast<double>(Next() >> 11) * (1.0 / 9007199254740992.0); }
			/** Two numbers about 0, spread 1 (Box and Muller). */
			void Pair(double& A, double& B)
			{
				const double R = std::sqrt(-2.0 * std::log(std::max(Unit(), 1e-300))), W = 2.0 * Pi * Unit();
				A = R * std::cos(W);
				B = R * std::sin(W);
			}
		};

		inline constexpr int SineSteps = 4096;

		/** The transform's own numbers: which row goes where first, and its turns. */
		struct Butterfly
		{
			int Swap[N];
			float Cos[N], Sin[N];
			Butterfly()
			{
				int Bits = 0;
				while ((1 << Bits) < N)
				{
					++Bits;
				}
				for (int I = 0; I < N; ++I)
				{
					int R = 0;
					for (int B = 0; B < Bits; ++B)
					{
						R |= ((I >> B) & 1) << (Bits - 1 - B);
					}
					Swap[I] = R;
				}
				for (int I = 0; I < N; ++I)
				{
					Cos[I] = static_cast<float>(std::cos(2.0 * Pi * I / N));
					Sin[I] = static_cast<float>(std::sin(2.0 * Pi * I / N));
				}
			}
		};

		/** N transforms of N at once (e^+i, no scale): down the rows, every column side by side, so that the compiler takes
		 * them several at a time; two halvings at one go (radix 4), so that each row is fetched half as often. bBand: the columns
		 * in the middle are empty, as they are in a band's waves as they come (Field::Lay leaves out what is shorter than 2.7
		 * points), and are left alone. */
		void Down(float* Re, float* Im, bool bBand)
		{
			static_assert(N == 128, "three fours and a two");
			constexpr int Edge = (static_cast<int>(N / 2.7) + 16) & ~15;
			static const Butterfly B;
			for (int I = 0; I < N; ++I)
			{
				const int J = B.Swap[I];
				if (I < J)
				{
					std::swap_ranges(Re + I * N, Re + I * N + N, Re + J * N);
					std::swap_ranges(Im + I * N, Im + I * N + N, Im + J * N);
				}
			}
			for (int Part = 0; Part < (bBand ? 2 : 1); ++Part)
			{
				const int From = Part == 0 ? 0 : N - Edge, Wide = bBand ? Edge : N;
				for (int Run = 1; Run < N / 2; Run *= 4)
				{
					const int Step = N / (4 * Run);
					for (int First = 0; First < N; First += 4 * Run)
					{
						for (int K = 0; K < Run; ++K)
						{
							const float C1 = B.Cos[K * Step], S1 = B.Sin[K * Step], C2 = B.Cos[2 * K * Step], S2 = B.Sin[2 * K * Step], C3 = B.Cos[3 * K * Step], S3 = B.Sin[3 * K * Step];
							float* __restrict ARe = Re + (First + K) * N + From;
							float* __restrict AIm = Im + (First + K) * N + From;
							float* __restrict BRe = ARe + Run * N;
							float* __restrict BIm = AIm + Run * N;
							float* __restrict CRe = BRe + Run * N;
							float* __restrict CIm = BIm + Run * N;
							float* __restrict DRe = CRe + Run * N;
							float* __restrict DIm = CIm + Run * N;
							for (int X = 0; X < Wide; ++X)
							{
								const float Br = BRe[X] * C2 - BIm[X] * S2, Bi = BRe[X] * S2 + BIm[X] * C2;
								const float Cr = CRe[X] * C1 - CIm[X] * S1, Ci = CRe[X] * S1 + CIm[X] * C1;
								const float Dr = DRe[X] * C3 - DIm[X] * S3, Di = DRe[X] * S3 + DIm[X] * C3;
								const float Ur = ARe[X] + Br, Ui = AIm[X] + Bi, Vr = ARe[X] - Br, Vi = AIm[X] - Bi;
								const float Pr = Cr + Dr, Pi2 = Ci + Di, Qr = Cr - Dr, Qi = Ci - Di;
								ARe[X] = Ur + Pr;
								AIm[X] = Ui + Pi2;
								CRe[X] = Ur - Pr;
								CIm[X] = Ui - Pi2;
								BRe[X] = Vr - Qi;
								BIm[X] = Vi + Qr;
								DRe[X] = Vr + Qi;
								DIm[X] = Vi - Qr;
							}
						}
					}
				}
				for (int K = 0; K < N / 2; ++K)
				{
					const float C = B.Cos[K], S = B.Sin[K];
					float* __restrict ARe = Re + K * N + From;
					float* __restrict AIm = Im + K * N + From;
					float* __restrict BRe = ARe + N / 2 * N;
					float* __restrict BIm = AIm + N / 2 * N;
					for (int X = 0; X < Wide; ++X)
					{
						const float TRe = BRe[X] * C - BIm[X] * S, TIm = BRe[X] * S + BIm[X] * C;
						BRe[X] = ARe[X] - TRe;
						BIm[X] = AIm[X] - TIm;
						ARe[X] += TRe;
						AIm[X] += TIm;
					}
				}
			}
		}

		void Turn(float* A)
		{
			constexpr int Block = 16;
			for (int Y0 = 0; Y0 < N; Y0 += Block)
			{
				for (int X0 = Y0; X0 < N; X0 += Block)
				{
					for (int Y = Y0; Y < Y0 + Block; ++Y)
					{
						for (int X = X0 == Y0 ? Y + 1 : X0; X < X0 + Block; ++X)
						{
							std::swap(A[Y * N + X], A[X * N + Y]);
						}
					}
				}
			}
		}

		/** The square's transform. What comes in lies with its numbers east across a row; so does what goes out with its places. */
		void Transform(float* Re, float* Im)
		{
			Down(Re, Im, true);
			Turn(Re);
			Turn(Im);
			Down(Re, Im, false);
			Turn(Re);
			Turn(Im);
		}

		/** How wide the waves of a length run about the wind (Mitsuyasu, Hasselmann): the spread's power, and its share a radian. */
		double Spread(double Over, double Away)
		{
			const double Power = Over < 1.0 ? 9.0 * std::pow(Over, 4.06) : std::max(9.0 * std::pow(Over, -2.0), 1.1);
			const double S = std::max(Power, 0.8);
			const double Norm = std::exp((2.0 * S - 1.0) * std::log(2.0) + 2.0 * std::lgamma(S + 1.0) - std::lgamma(2.0 * S + 1.0)) / Pi;
			const double C = std::fabs(std::cos(0.5 * Away));
			return Norm * std::pow(std::max(C, 1e-9), 2.0 * S);
		}

		double Peak(double Wind)
		{
			// (a sea the wind has raised for some hours, not days: its longest waves run 0.72 U^2 metres from crest to crest) [EST]
			return 2.0 * Pi / std::max(0.72 * Wind * Wind, 4.0);
		}

		/** The sea's energy at wave number K (m^2 per radian a metre): the wind's own waves (JONSWAP's peak, k^-3 behind it). */
		double WindSea(double K, double Kp)
		{
			constexpr double Alpha = 0.0105, Gamma = 2.0;
			const double W = std::sqrt(K / Kp), Width = W < 1.0 ? 0.07 : 0.09;
			const double Bump = std::exp(-(W - 1.0) * (W - 1.0) / (2.0 * Width * Width));
			// (the shortest ripples die off under a hand's breadth)
			return 0.5 * Alpha / (K * K * K) * std::exp(-1.25 * (Kp / K) * (Kp / K)) * std::pow(Gamma, Bump) * std::exp(-(K * 0.018) * (K * 0.018));
		}
	}

	int LevelFrom(int L)
	{
		int At = 0;
		for (int K = 0; K < L; ++K)
		{
			At += LevelSide(K) * LevelSide(K);
		}
		return At;
	}

	float Whole(uint16_t V)
	{
		const uint32_t Sign = static_cast<uint32_t>(V & 0x8000u) << 16;
		const uint32_t Rest = V & 0x7FFFu;
		const uint32_t Bits = Rest < 0x400u ? Sign : (Sign | ((Rest << 13) + ((127u - 15u) << 23)));
		float Out;
		std::memcpy(&Out, &Bits, 4);
		return Out;
	}

	double Field::Lies(int B)
	{
		static const double Ways[Bands] = { 0.31, 1.13, 0.74, 1.42 };
		return Ways[B];
	}

	void Field::Begin(const Weather& Given)
	{
		Sky = Given;
		Sky.Wind = std::clamp(Given.Wind, 1.0, 24.0);
		const double Kp = Peak(Sky.Wind);
		const double Longest0 = 2.0 * Pi / Kp;
		// (the broad squares hold six of the longest waves or so, one a little under seven tenths of the other: together they
		// come round only after kilometres. Each finer band begins where the one over it can no longer draw a wave with 2.6
		// points)
		Long[0] = std::clamp(6.5 * Longest0, 380.0, 860.0);
		Long[1] = Long[0] * 0.6873;
		From[0] = From[1] = 2.7 * Long[0] / N;
		To[0] = Long[0];
		To[1] = Long[1];
		Long[2] = From[0] * 4.7;
		To[2] = From[0];
		From[2] = 2.7 * Long[2] / N;
		Long[3] = From[2] * 6.3;
		To[3] = From[2];
		From[3] = 2.7 * Long[3] / N;
		Sines.resize(SineSteps + SineSteps / 4 + 1);
		for (size_t I = 0; I < Sines.size(); ++I)
		{
			Sines[I] = static_cast<float>(std::sin(2.0 * Pi * static_cast<double>(I) / SineSteps));
		}
		Lay(0, 0.5);
		Lay(1, 0.5);
		Lay(2, 1.0);
		Lay(3, 1.0);
		// The height and the slopes, off the waves themselves.
		double Height2 = 0.0;
		Mss = 0.0;
		for (int B = 0; B < Bands; ++B)
		{
			const Wave& W = Waves[B];
			for (int I = 0; I < N * N; ++I)
			{
				const double E = 2.0 * (static_cast<double>(W.Re[I]) * W.Re[I] + static_cast<double>(W.Im[I]) * W.Im[I]);
				Height2 += E;
				Mss += E * (static_cast<double>(W.Kx[I]) * W.Kx[I] + static_cast<double>(W.Ky[I]) * W.Ky[I]);
			}
		}
		Hs = 4.0 * std::sqrt(Height2);
		MssRate = Mss / std::log(Longest0 / From[3]);
		MeasureFoam();
	}

	void Field::Lay(int B, double Share)
	{
		Wave& W = Waves[B];
		const size_t Count = static_cast<size_t>(N) * N;
		W.Re.assign(Count, 0.0f);
		W.Im.assign(Count, 0.0f);
		W.Turns.assign(Count, 0);
		W.Kx.assign(Count, 0.0f);
		W.Ky.assign(Count, 0.0f);
		W.Over.assign(Count, 0.0f);
		Luck Deal(Sky.Seed * 0x9E3779B97F4A7C15ull + 977u * static_cast<uint64_t>(B + 1));
		const double Step = 2.0 * Pi / Long[B], Kp = Peak(Sky.Wind);
		const double Low = B < 2 ? 0.0 : 2.0 * Pi / To[B], High = 2.0 * Pi / From[B];
		const double LieCos = std::cos(Lies(B)), LieSin = std::sin(Lies(B));
		// (a swell from a storm elsewhere: long, low, a third of a quarter off the wind's own waves) [EST]
		const double SwellK = Sky.SwellLong > 0.0 ? std::min(Kp / 2.3, 2.0 * Pi / Sky.SwellLong) : Kp / 2.3, SwellWide = SwellK * 0.22, SwellAway = 0.62;
		const double SwellHeight = std::max(0.10 * std::sqrt(0.5 * 0.0105 / (2.5 * Kp * Kp)) * 4.0 + 0.14, Sky.Swell);
		for (int Row = 0; Row < N; ++Row)
		{
			for (int Col = 0; Col < N; ++Col)
			{
				const int I = Row * N + Col;
				const int Mx = Col < N / 2 ? Col : Col - N, My = Row < N / 2 ? Row : Row - N;
				double G1 = 0.0, G2 = 0.0;
				Deal.Pair(G1, G2); // (dealt for every one, so that a change of the edges moves no other)
				const double Kx = (Mx * LieCos - My * LieSin) * Step, Ky = (Mx * LieSin + My * LieCos) * Step, K = std::hypot(Kx, Ky);
				W.Kx[I] = static_cast<float>(Kx);
				W.Ky[I] = static_cast<float>(Ky);
				if (K < 1e-9 || Mx == -N / 2 || My == -N / 2 || K < Low || K >= High)
				{
					continue;
				}
				W.Over[I] = static_cast<float>(1.0 / K);
				const double Away = std::remainder(std::atan2(Ky, Kx) - Sky.Toward, 2.0 * Pi);
				double Energy = WindSea(K, Kp) * Spread(std::sqrt(K / Kp), Away) / K;
				if (B < 2)
				{
					const double Off = std::remainder(Away - SwellAway, 2.0 * Pi);
					const double Bell = std::exp(-0.5 * std::pow((K - SwellK) / SwellWide, 2.0)) / (SwellWide * std::sqrt(2.0 * Pi));
					Energy += SwellHeight * SwellHeight / 16.0 * Bell * std::exp(-0.5 * std::pow(Off / 0.2, 2.0)) / (0.2 * std::sqrt(2.0 * Pi)) / K;
				}
				const double Tall = std::sqrt(0.5 * Share * Energy * Step * Step) * std::sqrt(0.5);
				W.Re[I] = static_cast<float>(G1 * Tall);
				W.Im[I] = static_cast<float>(G2 * Tall);
				// (water waves' own speed, the shortest quickened by the water's skin; each a whole number of turns in a Period)
				const double Turning = std::sqrt(Gravity * K * (1.0 + (K / 370.0) * (K / 370.0)));
				W.Turns[I] = static_cast<int32_t>(std::lround(Turning * Period / (2.0 * Pi)));
			}
		}
	}

	void Field::Make(int B, double T, const Sheet* Before, Sheet& Out) const
	{
		const Wave& W = Waves[B];
		constexpr size_t Count = static_cast<size_t>(N) * N;
		thread_local std::vector<float> Work;
		Work.resize(Count * 10);
		float* const ARe = Work.data();
		float* const AIm = ARe + Count;
		float* const BRe = AIm + Count;
		float* const BIm = BRe + Count;
		float* const CRe = BIm + Count;
		float* const CIm = CRe + Count;
		float* const DRe = CIm + Count;
		float* const DIm = DRe + Count;
		float* const HRe = DIm + Count;
		float* const HIm = HRe + Count;
		// Every wave brought on to T: h(k) = h0(k) e^-iwt + conj(h0(-k)) e^iwt (a wave that runs along k), by a table of turns.
		double Round = std::fmod(T / Period, 1.0);
		Round = Round < 0.0 ? Round + 1.0 : Round;
		const uint32_t Clock = static_cast<uint32_t>(std::min(Round * 16777216.0, 16777215.0)); // 24 bits of a turn
		constexpr uint32_t Shift = 12; // (24 bits less the table's 12)
		for (int Row = 0; Row < N; ++Row)
		{
			const int Back = (N - Row) & (N - 1);
			for (int Col = 0; Col < N; ++Col)
			{
				const int I = Row * N + Col, J = Back * N + ((N - Col) & (N - 1));
				const uint32_t At = (static_cast<uint32_t>(W.Turns[I]) * Clock >> Shift) & (SineSteps - 1);
				const float S = Sines[At], C = Sines[At + SineSteps / 4];
				const float R0 = W.Re[I], I0 = W.Im[I], R1 = W.Re[J], I1 = W.Im[J];
				HRe[I] = (R0 + R1) * C + (I0 + I1) * S;
				HIm[I] = (I0 - I1) * C + (R1 - R0) * S;
			}
		}
		// The four transforms, two real pictures in each: height + i east; north + i north-by-east; slopes; squeezes.
		const float Sharp = static_cast<float>(Sky.Choppy);
		{
			const float* __restrict Kx = W.Kx.data();
			const float* __restrict Ky = W.Ky.data();
			const float* __restrict Over = W.Over.data();
			for (size_t I = 0; I < Count; ++I)
			{
				const float R = HRe[I], M = HIm[I], X = Kx[I], Y = Ky[I], O = Over[I] * Sharp;
				// (the push, +i k/|k| h: toward the crests; e = (-O X M, O X R), n = (-O Y M, O Y R))
				const float ERe = -O * X * M, EIm = O * X * R, NRe = -O * Y * M, NIm = O * Y * R;
				ARe[I] = R - EIm;
				AIm[I] = M + ERe;
				// (d/dx of a picture is i k times it: d east/dx = -O X X h, d north/dy = -O Y Y h, d north/dx = -O X Y h)
				const float Xy = -O * X * Y;
				BRe[I] = NRe - Xy * M;
				BIm[I] = NIm + Xy * R;
				// (the slopes: i X h + i (i Y h))
				CRe[I] = -X * M - Y * R;
				CIm[I] = X * R - Y * M;
				const float Xx = -O * X * X, Yy = -O * Y * Y;
				DRe[I] = Xx * R - Yy * M;
				DIm[I] = Xx * M + Yy * R;
			}
		}
		Transform(ARe, AIm);
		Transform(BRe, BIm);
		Transform(CRe, CIm);
		Transform(DRe, DIm);
		// What the chip reads, and the foam's memory.
		Out.Place.resize(static_cast<size_t>(Chain) * 4);
		Out.Lean.resize(static_cast<size_t>(Chain) * 4);
		Out.East.resize(Count);
		Out.North.resize(Count);
		Out.Up.resize(Count);
		Out.Squeeze.resize(Count);
		Out.Kept.resize(Count);
		const bool bKeep = Before && Before->bMade && Before->Squeeze.size() == Count && T >= Before->T && T - Before->T < 5.0;
		const float Gone = bKeep ? static_cast<float>(T - Before->T) : 0.0f;
		// (a crest is thick and white for well under a second; the thin foam it leaves takes some seconds to go) [EST]
		const float Heal = B < 2 ? 0.085f : (B == 2 ? 0.20f : 0.9f), HealKept = 0.02f;
		const float* Was = bKeep ? Before->Squeeze.data() : nullptr;
		const float* WasKept = bKeep ? Before->Kept.data() : nullptr;
		float* const SlopeE = HRe; // (the waves are done with)
		float* const SlopeN = HIm;
		for (size_t I = 0; I < Count; ++I)
		{
			const float Xx = 1.0f + DRe[I], Yy = 1.0f + DIm[I], Xy = BIm[I];
			const float J = Xx * Yy - Xy * Xy;
			const float Safe = 1.0f / std::max(J, 0.35f);
			// (the slope of the pushed water, not of the water before the push)
			SlopeE[I] = (CRe[I] * Yy - CIm[I] * Xy) * Safe;
			SlopeN[I] = (CIm[I] * Xx - CRe[I] * Xy) * Safe;
			Out.Up[I] = ARe[I];
			Out.East[I] = AIm[I];
			Out.North[I] = BRe[I];
			CRe[I] = J;
		}
		if (Was)
		{
			for (size_t I = 0; I < Count; ++I)
			{
				const float Eased = Was[I] + Heal * Gone * (1.0f + std::max(0.0f, 1.0f - Was[I]));
				Out.Squeeze[I] = std::min(CRe[I], Eased);
				const float EasedKept = WasKept[I] + HealKept * Gone * (1.0f + std::max(0.0f, 1.0f - WasKept[I]));
				Out.Kept[I] = std::min(CRe[I], EasedKept);
			}
		}
		else
		{
			std::memcpy(Out.Squeeze.data(), CRe, Count * sizeof(float));
			std::memcpy(Out.Kept.data(), CRe, Count * sizeof(float));
		}
		// The smaller copies, each the mean of four.
		const float* Now[7] = { Out.East.data(), Out.North.data(), Out.Up.data(), SlopeE, SlopeN, Out.Squeeze.data(), Out.Kept.data() };
		float* Held[7] = { ARe, AIm, BRe, BIm, CRe, CIm, DRe };
		size_t Put = 0;
		for (int L = 0; L < Levels; ++L)
		{
			const int Side = LevelSide(L);
			if (L > 0)
			{
				const int Wide = LevelSide(L - 1);
				for (int C = 0; C < 7; ++C)
				{
					const float* From2 = Now[C];
					float* To2 = Held[C];
					for (int Y = 0; Y < Side; ++Y)
					{
						const float* U = From2 + 2 * Y * Wide;
						const float* D = U + Wide;
						for (int X = 0; X < Side; ++X)
						{
							To2[Y * Side + X] = 0.25f * (U[2 * X] + U[2 * X + 1] + D[2 * X] + D[2 * X + 1]);
						}
					}
					Now[C] = To2;
				}
			}
			const size_t Points = static_cast<size_t>(Side) * Side;
			uint16_t* __restrict P = Out.Place.data() + Put * 4;
			uint16_t* __restrict Q = Out.Lean.data() + Put * 4;
			for (size_t I = 0; I < Points; ++I)
			{
				P[4 * I] = Half(Now[0][I]);
				P[4 * I + 1] = Half(Now[1][I]);
				P[4 * I + 2] = Half(Now[2][I]);
				P[4 * I + 3] = 0x3C00u;
				Q[4 * I] = Half(Now[3][I]);
				Q[4 * I + 1] = Half(Now[4][I]);
				Q[4 * I + 2] = Half(Now[5][I]);
				Q[4 * I + 3] = Half(Now[6][I]);
			}
			Put += Points;
		}
		Out.T = T;
		Out.bMade = true;
	}

	double Field::HeightAt(const Sheet* const* Frames, double X, double Y, double Least, int Tries) const
	{
		struct Ways
		{
			double Cos[Bands], Sin[Bands];
			Ways()
			{
				for (int B = 0; B < Bands; ++B)
				{
					Cos[B] = std::cos(Lies(B));
					Sin[B] = std::sin(Lies(B));
				}
			}
		};
		static const Ways Way;
		double PushX = 0.0, PushY = 0.0, Up = 0.0;
		// (the water that now stands at X, Y started a little way off: looked for in a few steps)
		for (int Try = 0; Try < Tries; ++Try)
		{
			double Ex = 0.0, Ny = 0.0, H = 0.0;
			for (int B = 0; B < Bands; ++B)
			{
				const Sheet* S = Frames[B];
				if (!S || !S->bMade || To[B] <= Least)
				{
					continue;
				}
				const double LieCos = Way.Cos[B], LieSin = Way.Sin[B], Dx = X - PushX, Dy = Y - PushY;
				double U = (Dx * LieCos + Dy * LieSin) / Long[B] * N, V = (Dy * LieCos - Dx * LieSin) / Long[B] * N;
				U -= std::floor(U / N) * N;
				V -= std::floor(V / N) * N;
				const int X0 = static_cast<int>(U) & (N - 1), Y0 = static_cast<int>(V) & (N - 1), X1 = (X0 + 1) & (N - 1), Y1 = (Y0 + 1) & (N - 1);
				const double Fx = U - std::floor(U), Fy = V - std::floor(V);
				const double W00 = (1.0 - Fx) * (1.0 - Fy), W10 = Fx * (1.0 - Fy), W01 = (1.0 - Fx) * Fy, W11 = Fx * Fy;
				auto Read = [&](const std::vector<float>& Of)
				{
					return W00 * Of[static_cast<size_t>(Y0 * N + X0)] + W10 * Of[static_cast<size_t>(Y0 * N + X1)] + W01 * Of[static_cast<size_t>(Y1 * N + X0)] + W11 * Of[static_cast<size_t>(Y1 * N + X1)];
				};
				Ex += Read(S->East);
				Ny += Read(S->North);
				H += Read(S->Up);
			}
			PushX = Ex;
			PushY = Ny;
			Up = H;
		}
		return Up;
	}

	void Field::MeasureFoam()
	{
		// The squeezes are measured on the sea itself, once their memories are as they will be: big steps while the old foam
		// gathers, then steps as fine as a crest is quick. The gates lie where the share of the sea under them is the cover
		// asked for.
		Covered = std::min(3.84e-6 * std::pow(Sky.Wind, 3.41) * Sky.Foam, 0.12);
		Sheet Now[Bands], Next;
		for (int B = 0; B < Bands; ++B)
		{
			double T = 0.0;
			for (int K = 0; K < 40; ++K)
			{
				Make(B, T, K > 0 ? &Now[B] : nullptr, Next);
				std::swap(Now[B], Next);
				T += K < 25 ? 0.6 : 0.1;
			}
		}
		Luck Deal(Sky.Seed ^ 0xF0A3ull);
		std::vector<float> Fresh(60000), Old(Fresh.size());
		for (size_t I = 0; I < Fresh.size(); ++I)
		{
			const double X = Deal.Unit() * 40000.0, Y = Deal.Unit() * 40000.0;
			double Sum = 1.0, SumKept = 1.0;
			for (int B = 0; B < Bands; ++B)
			{
				const int U = static_cast<int>(X / Long[B] * N) & (N - 1), V = static_cast<int>(Y / Long[B] * N) & (N - 1); // (any places will do)
				const size_t At = static_cast<size_t>(V * N + U);
				Sum += FoamShare(B) * (Now[B].Squeeze[At] - 1.0);
				SumKept += KeptShare(B) * (Now[B].Kept[At] - 1.0);
			}
			Fresh[I] = static_cast<float>(Sum);
			Old[I] = static_cast<float>(SumKept);
		}
		// (Most, Least: the shares of the sea over which it first shows and lies whole)
		auto Gate = [](std::vector<float>& Of, double Most, double Least, double& Start, double& Full, double& Middle)
		{
			Middle = 0.0;
			for (const float One : Of)
			{
				Middle += One / static_cast<double>(Of.size());
			}
			std::sort(Of.begin(), Of.end());
			auto Under = [&Of](double Share) { return static_cast<double>(Of[static_cast<size_t>(std::clamp(Share, 0.0, 0.999) * static_cast<double>(Of.size()))]); };
			Start = Under(Most);
			Full = std::min(Under(Least), Start - 0.02);
		};
		// (thin at first over some three times the cover asked for and whole over a third of it: about that cover in all. The
		// old foam lies over several times as much, but never over more than a quarter of the sea: the shader draws it thin)
		Gate(Fresh, 3.2 * Covered, 0.3 * Covered, FoamStart, FoamFull, FoamMid);
		const double Lies = 9.0 * Covered / (1.0 + 30.0 * Covered);
		Gate(Old, Lies, Lies / 15.0, KeptStart, KeptFull, KeptMid);
	}

	namespace
	{
		/** How far to the side the fan's edges stand clear, times the tallest waves (measured: Tools/fleet_sea/wake_test.cpp). */
		constexpr double BackShare = 0.75;
	}

	Fan FanFor(double Height, double Facing, double Pitch, double HalfWide, double HalfHigh, double Tallest)
	{
		Fan Out;
		const double H = std::max(Height, 0.5);
		// The horizon is met at the flat sea's far edge: as far as makes the gap under it less than a picture's point.
		Out.Farthest = std::clamp(H * 5000.0, 60000.0, 400000.0);
		const double Lowest = Pitch - HalfHigh - 0.02; // (the picture's lower edge)
		const double Steep = 0.5 * Pi - 0.06;
		// How wide the fan opens: a picture's corner, looked at on the level, stands further to the side than its half width.
		double HalfSpan = Pi;
		if (-Lowest < Steep)
		{
			// (the widest way a corner ray takes: the lower corners, at half the width and the lower edge)
			const double Fy = std::cos(Pitch) + std::tan(HalfHigh) * std::sin(Pitch); // how far ahead a lower corner runs
			const double Fx = std::tan(HalfWide);
			HalfSpan = Fy > 0.02 ? std::atan2(Fx, Fy) : Pi;
			HalfSpan = std::max(HalfSpan, HalfWide) * 1.06 + 0.03;
		}
		if (HalfSpan > 0.72 * Pi)
		{
			HalfSpan = Pi;
		}
		Out.Span = 2.0 * HalfSpan;
		Out.Left = Facing - HalfSpan;
		// The nearest water in the picture: where its lower edge meets the tops of the waves (nearer than the still sea's).
		double Near = 0.0, Begins = 0.0;
		if (HalfSpan < Pi && -Lowest < Steep)
		{
			const double Over = std::max(H - 1.2 * Tallest, 0.25 * H);
			const double Down = std::max(-Lowest, 0.0);
			Near = Down > 1e-4 ? Over / std::tan(Down) : 1e9;
			Begins = std::min(0.8 * Near - 1.5 * Tallest, 0.25 * Out.Farthest);
			Near = std::max(Begins, 0.0);
		}
		// The waves push the water to and fro by about as much as they are high: the fan's edges stand that much clear of the
		// picture's at the eye's feet too, where so and so many degrees more are only a hand's breadth.
		Out.Back = HalfSpan < Pi ? BackShare * std::max(Tallest, 0.0) / std::sin(HalfSpan) : 0.0;
		Out.Near = HalfSpan < Pi ? std::max(Begins + Out.Back, 0.0) : 0.0;
		// (from the foot of the eye the rows begin a third of its height apart; from further off, as far apart as they are far)
		Out.Scale = std::max(Near, 0.35 * H + 2.0);
		Out.Grow = std::log1p((Out.Farthest - Out.Near) / Out.Scale);
		return Out;
	}

	void MakeLace(int Size, std::vector<uint8_t>& OutRgba)
	{
		const size_t Count = static_cast<size_t>(Size) * Size;
		OutRgba.assign(Count * 4, 0);
		Luck Deal(20261223u);
		// Slow noise that repeats: a grid of numbers eased between.
		struct Noise
		{
			int Cells;
			std::vector<float> At;
			Noise(int InCells, Luck& From) : Cells(InCells), At(static_cast<size_t>(InCells) * InCells)
			{
				for (float& V : At)
				{
					V = static_cast<float>(From.Unit());
				}
			}
			float Read(double U, double V) const
			{
				const double X = U * Cells, Y = V * Cells;
				const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
				double Fx = X - X0, Fy = Y - Y0;
				Fx = Fx * Fx * (3.0 - 2.0 * Fx);
				Fy = Fy * Fy * (3.0 - 2.0 * Fy);
				auto G = [this](int A, int B) { return static_cast<double>(At[static_cast<size_t>(((B % Cells) + Cells) % Cells * Cells + ((A % Cells) + Cells) % Cells)]); };
				return static_cast<float>((G(X0, Y0) * (1 - Fx) + G(X0 + 1, Y0) * Fx) * (1 - Fy) + (G(X0, Y0 + 1) * (1 - Fx) + G(X0 + 1, Y0 + 1) * Fx) * Fy);
			}
		};
		// Cells that repeat: how near a place is to the edge between two bubbles (0 on the edge, 1 in a bubble's middle).
		struct Cells
		{
			int Side;
			std::vector<float> X, Y;
			Cells(int InSide, Luck& From) : Side(InSide)
			{
				for (int I = 0; I < Side * Side; ++I)
				{
					X.push_back(static_cast<float>(From.Unit()));
					Y.push_back(static_cast<float>(From.Unit()));
				}
			}
			double Edge(double U, double V) const
			{
				const double Px = U * Side, Py = V * Side;
				const int Cx = static_cast<int>(std::floor(Px)), Cy = static_cast<int>(std::floor(Py));
				double Best = 9.0, Next = 9.0;
				for (int Dy = -1; Dy <= 1; ++Dy)
				{
					for (int Dx = -1; Dx <= 1; ++Dx)
					{
						const size_t K = static_cast<size_t>(((Cy + Dy) % Side + Side) % Side * Side + ((Cx + Dx) % Side + Side) % Side);
						const double Ex = Cx + Dx + X[K] - Px, Ey = Cy + Dy + Y[K] - Py, D = std::sqrt(Ex * Ex + Ey * Ey);
						if (D < Best)
						{
							Next = Best;
							Best = D;
						}
						else if (D < Next)
						{
							Next = D;
						}
					}
				}
				return Next - Best;
			}
		};
		const Noise Slow(3, Deal), Broad(5, Deal), Mid(11, Deal), Fine(37, Deal), Grain(97, Deal), WarpX(7, Deal), WarpY(7, Deal), WarpX2(23, Deal), WarpY2(23, Deal);
		const Cells Big(9, Deal), Small(23, Deal), Bubble(61, Deal);
		// (the wind's streaks: broken lines drawn out along the picture's first way)
		Noise StreakA(1, Deal), StreakB(1, Deal);
		std::vector<float> Lines(static_cast<size_t>(64) * 8), Lines2(static_cast<size_t>(128) * 14);
		for (float& V : Lines) { V = static_cast<float>(Deal.Unit()); }
		for (float& V : Lines2) { V = static_cast<float>(Deal.Unit()); }
		auto Streak = [](const std::vector<float>& Of, int Across, int Along, double U, double V)
		{
			const double X = U * Along, Y = V * Across;
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
			double Fx = X - X0, Fy = Y - Y0;
			Fx = Fx * Fx * (3.0 - 2.0 * Fx);
			Fy = Fy * Fy * (3.0 - 2.0 * Fy);
			auto G = [&](int A, int B) { return static_cast<double>(Of[static_cast<size_t>(((B % Across) + Across) % Across * Along + ((A % Along) + Along) % Along)]); };
			return (G(X0, Y0) * (1 - Fx) + G(X0 + 1, Y0) * Fx) * (1 - Fy) + (G(X0, Y0 + 1) * (1 - Fx) + G(X0 + 1, Y0 + 1) * Fx) * Fy;
		};
		std::vector<float> Lace(Count), Bub(Count), Str(Count), Pat(Count);
		for (int Y = 0; Y < Size; ++Y)
		{
			for (int X = 0; X < Size; ++X)
			{
				const double U = (X + 0.5) / Size, V = (Y + 0.5) / Size;
				const size_t I = static_cast<size_t>(Y * Size + X);
				const double Wu = U + 0.055 * (WarpX.Read(U, V) - 0.5) + 0.018 * (WarpX2.Read(U, V) - 0.5), Wv = V + 0.055 * (WarpY.Read(U, V) - 0.5) + 0.018 * (WarpY2.Read(U, V) - 0.5);
				// (foam pulls into a net as it ages: the threads between the bubbles last, their middles open first; patches of it
				// go before others)
				const double Net = 0.62 * std::min(Big.Edge(Wu, Wv) * 1.5, 1.0) + 0.38 * std::min(Small.Edge(Wu, Wv) * 1.6, 1.0);
				Lace[I] = static_cast<float>(0.60 * Net + 0.42 * Broad.Read(U, V) + 0.22 * Mid.Read(Wu, Wv) + 0.10 * Fine.Read(U, V));
				Bub[I] = static_cast<float>(0.55 * std::min(Bubble.Edge(Wu, Wv) * 1.4, 1.0) + 0.3 * Fine.Read(Wu, Wv) + 0.25 * Grain.Read(U, V));
				const double Bend = 0.035 * (Broad.Read(U, V) - 0.5) + 0.012 * (Mid.Read(U, V) - 0.5);
				Str[I] = static_cast<float>(0.62 * Streak(Lines, 64, 8, U, V + Bend) + 0.38 * Streak(Lines2, 128, 14, U, V + Bend) + 0.12 * Fine.Read(U, V));
				Pat[I] = static_cast<float>(0.55 * Slow.Read(Wu, Wv) + 0.3 * Broad.Read(Wu, Wv) + 0.15 * Mid.Read(Wu, Wv));
			}
		}
		// Each evened out, so that a gate at a share of the range lets just that share of the picture through.
		auto Even = [&](const std::vector<float>& From2, int Channel)
		{
			std::vector<uint32_t> Order(Count);
			for (size_t I = 0; I < Count; ++I)
			{
				Order[I] = static_cast<uint32_t>(I);
			}
			std::sort(Order.begin(), Order.end(), [&From2](uint32_t A, uint32_t B) { return From2[A] < From2[B]; });
			for (size_t K = 0; K < Count; ++K)
			{
				OutRgba[static_cast<size_t>(Order[K]) * 4 + static_cast<size_t>(Channel)] = static_cast<uint8_t>(255.0 * static_cast<double>(K) / static_cast<double>(Count - 1) + 0.5);
			}
		};
		Even(Lace, 0);
		Even(Bub, 1);
		Even(Str, 2);
		Even(Pat, 3);
	}
}
