#include "Battle/FleetWake.h"

#include "Battle/FleetSwell.h"

#include <algorithm>
#include <atomic>
#include <cmath>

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
		inline float Wander(float X, float Y, int Seed)
		{
			static const Wanders All;
			const float Px = X + static_cast<float>(Seed) * 17.37f + 4096.0f, Py = Y + static_cast<float>(Seed) * 41.71f + 4096.0f;
			const int X0 = static_cast<int>(Px), Y0 = static_cast<int>(Py);
			float A = Px - static_cast<float>(X0), B = Py - static_cast<float>(Y0);
			A = A * A * (3.0f - 2.0f * A);
			B = B * B * (3.0f - 2.0f * B);
			const float* P = All.At + (Y0 & (Wanders::Side - 1)) * (Wanders::Side + 1) + (X0 & (Wanders::Side - 1));
			const float Lo = P[0] + (P[1] - P[0]) * A, Hi = P[Wanders::Side + 1] + (P[Wanders::Side + 2] - P[Wanders::Side + 1]) * A;
			return Lo + (Hi - Lo) * B;
		}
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
			float Read(float X, float Y) const
			{
				const float R = X * static_cast<float>(1.0 / Step), C = Y * static_cast<float>(1.0 / Step);
				if (R < 0.0f || R >= static_cast<float>(Rows - 1) || C >= static_cast<float>(Cols - 1))
				{
					return 0.0f;
				}
				const int R0 = static_cast<int>(R), C0 = static_cast<int>(C);
				const float A = R - static_cast<float>(R0), B = C - static_cast<float>(C0);
				const float* P = At.data() + static_cast<size_t>(R0 * Cols + C0);
				return (P[0] * (1.0f - B) + P[1] * B) * (1.0f - A) + (P[Cols] * (1.0f - B) + P[Cols + 1] * B) * A;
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
		const double Fore = std::pow(std::min(1.0, T / 0.38), 0.72), Aft = T > 0.72 ? 1.0 - 0.32 * std::pow((T - 0.72) / 0.28, 2.0) : 1.0;
		return std::max(0.5 * Beam * 0.95 * Fore * Aft, 0.15);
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
		const double L = Her.Long, B = Her.Beam, V = std::max(Her.Speed, 0.5), M = std::clamp(Her.Made, 0.0, 1.0), X = Her.X;
		const double Quick = std::clamp(V / 13.0, 0.0, 1.25), Astern = X - L, Back = std::max(Astern, 0.0);
		auto F = [](double A) { return static_cast<float>(A); };
		// (nothing is drawn finer than the picture's own points: a line thinner than that is drawn as wide, and as much fainter)
		const double Fine = 0.8 * Her.Point;
		auto Thin = [Fine](double Wide) { return std::min(1.0, Wide / Fine); };
		auto Over = [Fine](double Wide) { return static_cast<float>(1.0 / std::max(Wide, Fine)); };
		const double Crest = BowCrest(L, B, X), Hull = HullHalf(L, B, X), Rise = BowRise(V, M);
		Out.X = F(X);
		Out.Hull = F(Hull);
		Out.Crest = F(Crest);
		for (int Side = 0; Side < 2; ++Side)
		{
			const int Hand = (Her.Seed * 2 + Side) & 63;
			Out.Ragged[Side] = Wander(F(Her.Along * 0.182), 0.0f, Hand + 11);
			Out.Longer[Side] = Wander(F(Her.Along * 0.0435), 0.0f, Hand + 71);
			Out.Broader[Side] = Wander(F(Her.Along * 0.111), 0.0f, Hand + 31);
		}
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
			Out.Swell = F(Rise * Comes * Lasts);
			Out.SwellIn = Over(1.3 + 0.08 * std::max(X, 0.0));
			Out.SwellOut = Over(0.9 + 0.055 * std::max(X, 0.0));
			Out.Wash = F(M * Quick * Comes * std::exp(-std::max(X, 0.0) / (1.5 * L)));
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

	Water WaterIn(const Lane& First, const Lane& Second, float Share, float Off, float Along, int Seed)
	{
		Water Out;
		const Lane& In = Share < 0.5f ? First : Second;
		// (what stands up in the water is eased from the one to the other: a lane's own height all along it would leave her waves
		// in terraces, which show as straight dark lines on the sea. So is where her foam lies and how much of it: far astern a
		// lane is up to fifteen metres long, and the edge of her wake went in steps of two metres, seen from above)
		auto Between = [&First, &Second, Share](float Lane::* What) { return First.*What + (Second.*What - First.*What) * Share; };
		const float Y = std::fabs(Off);
		const int Star = Off > 0.0f ? 1 : 0, Hand = (Seed * 2 + Star) & 63;
		// (a pattern finer than the picture's points would only make it flicker: its mean there)
		auto Seen = [&In](float V) { return 0.5f + (V - 0.5f) * In.Clear3; };
		if (Y < In.Reach)
		{
			const float Ragged = Seen(First.Ragged[Star] + (Second.Ragged[Star] - First.Ragged[Star]) * Share), Longer = First.Longer[Star] + (Second.Longer[Star] - First.Longer[Star]) * Share;
			if (First.Swell > 0.0f || Second.Swell > 0.0f || In.Froth > 0.0f)
			{
				const float Away = Y - Between(&Lane::Crest) - In.Wander * (Ragged - 0.5f);
				Out.Fresh = In.Froth * Bell(Away * (Away < 0.0f ? In.FrothIn : In.FrothOut)) * (0.70f + 0.55f * Ragged);
				Out.Up = Between(&Lane::Swell) * Bell(Away * (Away < 0.0f ? In.SwellIn : In.SwellOut)) * (0.82f + 0.36f * Ragged);
				if (In.Wash > 0.01f && Y > In.Hull - 1.0f && Y < In.Crest + 0.8f)
				{
					// (the white water between the wave and her side, drawn out along her)
					const float Threads = Seen(0.55f * Wander(Along * 0.071f, Y * 1.33f, Hand + 21) + 0.45f * Wander(Along * 0.2f, Y * 3.1f, Hand + 22));
					Out.Old = Between(&Lane::Wash) * Slope(-0.8f, 0.6f, In.Crest - Y) * (0.25f + 0.95f * Threads);
				}
				if (In.Left > 0.01f)
				{
					const float Out2 = Y - Between(&Lane::LeftAt) - 1.6f * (Longer - 0.5f);
					Out.Old = std::max(Out.Old, Between(&Lane::Left) * Bell(Out2 * (Out2 < 0.0f ? In.LeftIn : In.LeftOut)) * (0.5f + 0.7f * Ragged));
				}
			}
			if (In.Side > 0.0f)
			{
				const float Away = Y - In.Hull;
				Out.Fresh = std::max(Out.Fresh, In.Side * Bell(std::max(Away - 0.2f, 0.0f) * In.SideOut) * (0.45f + 0.75f * Ragged));
			}
			if (In.Slick > 0.0f)
			{
				Out.Smooth = Between(&Lane::Slick) * Slope(0.5f, -1.0f, Y - Between(&Lane::Crest));
			}
			Out.Up += Between(&Lane::Along) * Bell(std::max(Y - Between(&Lane::Hull), 0.0f) * In.AlongOut) + Between(&Lane::Heap) * Bell(Y * In.HeapOut);
			if (In.Glass > 0.004f)
			{
				const float Broader = First.Broader[Star] + (Second.Broader[Star] - First.Broader[Star]) * Share, Half = Between(&Lane::Half) * (0.90f + 0.28f * Broader - 0.08f * Longer);
				Out.Smooth = std::max(Out.Smooth, Between(&Lane::Glass) * Slope(1.18f * Half + In.Soft, 0.95f * Half - In.Soft, Y));
				if (Y < Half + 2.0f * In.Soft + 1.0f)
				{
					const float Inside = Slope(Half + In.Soft, Half - In.Soft, Y);
					const float Net = Between(&Lane::Net), Curds = Seen(0.6f * Wander(Along * 0.32f, Off * 0.43f, 32) + 0.4f * Wander(Along * 0.118f, Off * 0.24f, 33));
					Out.Fresh = std::max(Out.Fresh, Inside * (Between(&Lane::Boil) * (0.62f + 0.44f * Curds) + 0.42f * Net * Net * Curds));
					// (brightest at its two edges, where the water she threw out turns under)
					const float Rim = Bell((Y - 0.86f * Half) / (Y < 0.86f * Half ? 0.26f * Half + 0.5f : 0.14f * Half + 0.4f));
					Out.Old = std::max(Out.Old, std::min(Inside * Net * 0.50f * (0.40f + 0.85f * Curds) + 0.42f * Rim * Between(&Lane::Rim) * (0.35f + 0.8f * Longer), 1.0f));
				}
			}
		}
		// (most of a window is only this: each part of it is worked out where it is neither whole nor nothing)
		const float Fade = Between(&Lane::Fade);
		if (Fade <= 0.002f)
		{
			return Out;
		}
		const float Cross = Y * Between(&Lane::Unit), Wide = Between(&Lane::Widest);
		if (Cross < 23.5f && Cross < Wide)
		{
			const float Edge = (Cross > 17.0f ? Slope(23.5f, 17.0f, Cross) : 1.0f) * (Cross > 0.8f * Wide ? Slope(1.0f, 0.8f, Cross / Wide) : 1.0f);
			const float Roll = Waves().Read(Between(&Lane::Roll), Cross) - 0.6f * Waves().Read(Between(&Lane::Sternward), Cross);
			const float Away = Y - Between(&Lane::Hull), Beside = Away < 6.0f ? Slope(0.0f, 6.0f, Away) : 1.0f;
			Out.Up += Fade * Roll * Edge * (Beside < 1.0f ? Beside + (1.0f - Beside) * Between(&Lane::Clear) : 1.0f);
			if (In.Breaks > 0.02f && Roll > 0.62f)
			{
				// (the arms' own crests break near her, in short torn lines along their tops)
				const float Torn = Slope(0.42f, 0.80f, 0.55f * Wander(Along * 0.091f, Y * 0.111f, Hand + 41) + 0.45f * Wander(Along * 0.41f, Y * 0.37f, Hand + 43));
				Out.Fresh = std::max(Out.Fresh, In.Breaks * Slope(0.62f, 1.05f, Roll) * Slope(0.2f, 0.33f, Y / std::max(In.X, 1.0f)) * Torn);
			}
		}
		return Out;
	}

	Window::Window(int InSide) : Points(InSide)
	{
		// (smaller copies down to eight points a side: smaller ones would hold nothing that shows, and each is an errand to the chip)
		Deep = 1;
		while ((Points >> Deep) >= 8)
		{
			++Deep;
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
			for (int Row = Low[1]; Row <= High[1]; ++Row)
			{
				std::fill_n(V->begin() + static_cast<std::ptrdiff_t>(Row) * Points + Low[0], High[0] - Low[0] + 1, 0.0f);
			}
		}
		Low[0] = Low[1] = Points;
		High[0] = High[1] = -1;
		bAny = bOiled = false;
	}

	void Window::Lay(const Scene& Of, int From, int To, Strip& In, const Parting* Shared)
	{
		In.From = std::max(From, 0);
		In.To = std::min(To, Points);
		In.Low[0] = In.Low[1] = Points;
		In.High[0] = In.High[1] = -1;
		In.bOil = false;
		for (const Ship& One : Of.Ships)
		{
			LayShip(One, Of.Now, In, Shared);
		}
		if (Shared && Shared->bKept)
		{
			return; // (tracks, boils and oil are few: they are drawn afresh in each picture)
		}
		for (const Track& One : Of.Tracks)
		{
			LayTrack(One, In);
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
			// What holds across it, at the ends of short stretches beside her and of longer ones far astern.
			const double Piece = std::max(std::clamp(0.02 * (std::max(A.Back, 0.0) + 20.0), 0.6, 15.0), 0.8 * Cell);
			const int Pieces = std::clamp(static_cast<int>(std::ceil(Run / Piece)), 1, 2000);
			Lanes.resize(static_cast<size_t>(Pieces) + 1);
			for (int P = 0; P <= Pieces; ++P)
			{
				const double Share = static_cast<double>(P) / Pieces;
				By Her;
				Her.Long = L;
				Her.Beam = Of.Beam;
				Her.Point = Cell;
				Her.Seed = Of.Key;
				Her.Along = A.Along + (B.Along - A.Along) * Share;
				Her.X = A.Back + (B.Back - A.Back) * Share;
				Her.Speed = A.Speed + (B.Speed - A.Speed) * Share;
				Her.Made = A.Made + (B.Made - A.Made) * Share;
				Her.Age = std::max(Now - (A.T + (B.T - A.T) * Share), 0.0);
				Lanes[static_cast<size_t>(P)] = LaneBy(Her);
			}
			const float FirstDa = static_cast<float>(-(West + 0.5 * Cell - A.X) * Ay), FirstDb = static_cast<float>(-(West + 0.5 * Cell - B.X) * Bz);
			const float Fdx = static_cast<float>(Dx), Fdy = static_cast<float>(Dy), Fwide = static_cast<float>(Wide), Frun = static_cast<float>(Run), Fcell = static_cast<float>(Cell);
			const float SinceA = static_cast<float>(A.Along - Begun), StaysA = Lies[K].Stays, StaysB = Lies[K + 1].Stays;
			const float FromA = static_cast<float>(A.Along), ToB = static_cast<float>(B.Along - A.Along);
			const float PastA = static_cast<float>(CutA - A.Along), PastB = static_cast<float>(CutB - A.Along), EaseCut = static_cast<float>(CutEase);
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
				bool bDrew = false;
				for (int Ix = XFrom; Ix <= XTo; ++Ix)
				{
					const float Fx = static_cast<float>(Ix);
					// (how far the place lies ahead of the line across her path at A, and at B: behind the one, ahead of the other)
					const float Da = RowDa + StepDa * Fx, Db = RowDb + StepDb * Fx;
					if (Da > 0.0f || Db <= 0.0f)
					{
						continue;
					}
					const float Share = Da / (Da - Db);
					// (what of the water here is this picture's: a kept one's part grows from nothing at its cut to all of it CutEase before)
					float Mine = 1.0f;
					if (Shared)
					{
						const float Older = ToB * Share;
						const float KeptA = Slope(PastA, PastA - EaseCut, Older);
						if (bOld)
						{
							Mine = KeptA;
						}
						else
						{
							Mine = 1.0f - KeptA + (KeptA - Slope(PastB, PastB - EaseCut, Older)) * ShareB;
						}
						if (Mine <= 0.0f)
						{
							continue;
						}
					}
					// (from the point of her path beside it)
					const float Ox = Rx0 + Fcell * Fx + Fdx * Frun * Share, Oy = Ry + Fdy * Frun * Share;
					const float Away = std::sqrt(Ox * Ox + Oy * Oy);
					if (Away > Fwide)
					{
						continue;
					}
					const float Hand = Ox * Fdy - Oy * Fdx;
					const float Piece1 = Share * static_cast<float>(Pieces);
					const int First = std::min(static_cast<int>(Piece1), Pieces - 1);
					const Lane* In = Lanes.data() + First;
					Water W = WaterIn(In[0], In[1], Piece1 - static_cast<float>(First), Hand < 0.0f ? -Away : Away, FromA + ToB * Share, Of.Key);
					const size_t I = static_cast<size_t>(Iy) * static_cast<size_t>(Points) + static_cast<size_t>(Ix);
					// (a kept picture's foam comes in with its part of the water; one drawn over it draws its own as far as it is not whole
					// here, and the stronger of the two is what lies there)
					const float Comes = Slope(0.0f, ComesIn, SinceA + ToB * Share), Foam = bOld ? Mine * Comes : Comes;
					W.Fresh *= Foam;
					W.Old *= Foam;
					W.Smooth *= Foam;
					Fresh[I] = std::max(Fresh[I], W.Fresh);
					Old[I] = std::max(Old[I], W.Old);
					Smooth[I] = std::max(Smooth[I], W.Smooth);
					const int Star = Hand < 0.0f ? 0 : 1;
					Up[I] += Mine * W.Up * Comes * (StaysA + (StaysB - StaysA) * Share) * Slope(0.95f, 0.45f, Away * (CloseA[Star] + (CloseB[Star] - CloseA[Star]) * Share));
					bDrew = true;
				}
				if (bDrew)
				{
					Into.Touch(XFrom, Iy, XTo, Iy);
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
		In.Touch(X0, Y0, X1, Y1);
		const float B = static_cast<float>(Share), A = 1.0f - B;
		const int Many = X1 - X0 + 1;
		for (int Row = Y0; Row <= Y1; ++Row)
		{
			const size_t At = static_cast<size_t>(Row) * static_cast<size_t>(Points) + static_cast<size_t>(X0);
			size_t Of[2];
			for (int K = 0; K < 2; ++K)
			{
				Of[K] = static_cast<size_t>(Row - Dy[K]) * static_cast<size_t>(Two[K]->Points) + static_cast<size_t>(X0 - Dx[K]);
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
		// (what the last picture touched and this one does not is wiped by writing every point afresh; most of a broad window
		// is empty, and an empty row costs next to nothing)
		MarkBytes.assign(Whole * 4, 0);
		ShapeHalves.assign(Whole * 4, 0);
		Filled[0][0] = Filled[0][1] = 0;
		Filled[1][0] = Filled[1][1] = -1;
		if (!bAny)
		{
			return;
		}
		// The touched part and a point round it (the slopes reach one further), widened to whole sixteens: the first four halvings
		// then take whole fours without a rest. What lies in the margin is empty.
		int X0 = std::max(Low[0] - 1, 0) & ~15, Y0 = std::max(Low[1] - 1, 0) & ~15, X1 = std::min((High[0] + 1) | 15, Points - 1), Y1 = std::min((High[1] + 1) | 15, Points - 1);
		Filled[0][0] = X0;
		Filled[0][1] = Y0;
		Filled[1][0] = X1;
		Filled[1][1] = Y1;
		const float Per = static_cast<float>(0.5 / Cell);
		// (eight pictures, each a run of its own, so that the compiler takes several points at a time: the marks and the height as they
		// were laid, the two slopes made here; the oil's two last, and only where there is any)
		const size_t Wide0 = static_cast<size_t>(X1 - X0 + 1), Tall0 = static_cast<size_t>(Y1 - Y0 + 1), Here = Wide0 * Tall0;
		// (room for the two slopes, then for eight quarters, sixteenths and so on: eight thirds of the part in all, and some)
		Halved.resize(std::max(Halved.size(), Here * 5 + 1024));
		float* Free = Halved.data();
		const size_t First = static_cast<size_t>(Y0) * static_cast<size_t>(Points) + static_cast<size_t>(X0);
		const int Kinds = bOiled ? 8 : 6;
		const float* Now[8] = { Fresh.data() + First, Old.data() + First, Smooth.data() + First, Free, Free + Here, Up.data() + First, Oil.data() + First, Sheen.data() + First };
		size_t Pitch[8];
		for (int C = 0; C < 8; ++C)
		{
			Pitch[C] = C == 3 || C == 4 ? Wide0 : static_cast<size_t>(Points);
		}
		for (int Y = Y0; Y <= Y1; ++Y)
		{
			const float* const H = Up.data() + static_cast<size_t>(Y) * static_cast<size_t>(Points);
			const float* const Hn = Y + 1 < Points ? H + Points : H;
			const float* const Hs = Y > 0 ? H - Points : H;
			float* __restrict East = Free + static_cast<size_t>(Y - Y0) * Wide0;
			float* __restrict North = East + Here;
			auto Steep = [Per](float Rise) { return std::min(std::max(Rise * Per, -1.2f), 1.2f); };
			const int Inner0 = std::max(X0, 1), Inner1 = std::min(X1, Points - 2);
			for (int X = Inner0; X <= Inner1; ++X)
			{
				East[X - X0] = Steep(H[X + 1] - H[X - 1]);
			}
			if (X0 == 0)
			{
				East[0] = Steep(H[1] - H[0]);
			}
			if (X1 == Points - 1)
			{
				East[X1 - X0] = Steep(H[X1] - H[X1 - 1]);
			}
			for (int X = X0; X <= X1; ++X)
			{
				North[X - X0] = Steep(Hn[X] - Hs[X]);
			}
		}
		Free += Here * 2;
		size_t Put = 0;
		for (int L = 0; L < Deep; ++L)
		{
			const int S = Points >> L, Wide = X1 - X0 + 1, Tall = Y1 - Y0 + 1;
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
				}
				for (int X = 0; X < Wide; ++X)
				{
					H[4 * X] = FleetSwell::Half(E[X]);
					H[4 * X + 1] = FleetSwell::Half(F[X]);
					H[4 * X + 2] = FleetSwell::Half(U[X]);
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
			Put += static_cast<size_t>(S) * static_cast<size_t>(S);
			if (L + 1 == Deep)
			{
				break;
			}
			// The next smaller copy of the touched part, each point the mean of four.
			const int Nx0 = X0 / 2, Ny0 = Y0 / 2, Nx1 = X1 / 2, Ny1 = Y1 / 2, Nw = Nx1 - Nx0 + 1, Nt = Ny1 - Ny0 + 1;
			const size_t Next = static_cast<size_t>(Nw) * static_cast<size_t>(Nt);
			const bool bWhole = (X0 & 1) == 0 && (Y0 & 1) == 0 && (X1 & 1) == 1 && (Y1 & 1) == 1;
			for (int C = 0; C < Kinds; ++C)
			{
				float* const To = Free + Next * static_cast<size_t>(C);
				for (int Y = 0; Y < Nt; ++Y)
				{
					float* __restrict Out = To + static_cast<size_t>(Y) * static_cast<size_t>(Nw);
					if (bWhole)
					{
						const float* const In = Now[C] + static_cast<size_t>(2 * Y) * Pitch[C];
						const float* const Over = In + Pitch[C];
						for (int X = 0; X < Nw; ++X)
						{
							Out[X] = 0.25f * (In[2 * X] + In[2 * X + 1] + Over[2 * X] + Over[2 * X + 1]);
						}
						continue;
					}
					// (few points are left: what of a four lies outside the part is empty)
					for (int X = 0; X < Nw; ++X)
					{
						float Sum = 0.0f;
						for (int K = 0; K < 4; ++K)
						{
							const int Ix = 2 * (X + Nx0) + (K & 1) - X0, Iy = 2 * (Y + Ny0) + (K >> 1) - Y0;
							Sum += Ix >= 0 && Ix < Wide && Iy >= 0 && Iy < Tall ? Now[C][static_cast<size_t>(Iy) * Pitch[C] + static_cast<size_t>(Ix)] : 0.0f;
						}
						Out[X] = 0.25f * Sum;
					}
				}
			}
			for (int C = 0; C < Kinds; ++C)
			{
				Now[C] = Free + Next * static_cast<size_t>(C);
				Pitch[C] = static_cast<size_t>(Nw);
			}
			Free += Next * static_cast<size_t>(Kinds);
			X0 = Nx0;
			Y0 = Ny0;
			X1 = Nx1;
			Y1 = Ny1;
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
