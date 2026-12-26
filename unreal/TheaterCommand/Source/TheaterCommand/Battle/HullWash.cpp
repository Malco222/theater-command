#include "Battle/HullWash.h"

#include "Battle/ShipDecks.h"

#include <algorithm>
#include <cmath>

namespace HullWash
{
	namespace
	{
		float Ease(float A, float B, float X)
		{
			const float T = std::clamp((X - A) / (B - A), 0.0f, 1.0f);
			return T * T * (3.0f - 2.0f * T);
		}
		/** 0 to 1, wandering along a line. */
		float Stray(float X, uint32_t Seed)
		{
			auto At = [Seed](int32_t I)
			{
				uint32_t H = static_cast<uint32_t>(I) * 374761393u + Seed * 2246822519u + 668265263u;
				H = (H ^ (H >> 13)) * 1274126177u;
				return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.0f;
			};
			const float F = std::floor(X), T = X - F;
			const int32_t I = static_cast<int32_t>(F);
			return At(I) + (At(I + 1) - At(I)) * T * T * (3.0f - 2.0f * T);
		}
	}

	/** [EST] How steeply thrown water falls away along her from where it stands highest (metres a metre), and its white (share a metre). */
	static constexpr float Shoulder = 0.62f, Fades = 0.13f;
	/** [EST] What hangs higher was thrown up earlier, and she has gone on since: it lies this much farther aft (metres a metre up). */
	static constexpr float Trails = 1.2f;
	/** How far round to aft her side faces at the last columns, which close round her stern (1: straight aft). */
	static constexpr float Astern[Tails] = { 1.0f, 0.85f, 0.55f, 0.30f, 0.15f };
	/** The height of her still waterline, among those her shape is read at. */
	static constexpr int Still = static_cast<int>(-Lowest / Apart);
	/** [EST] How far up its pattern is read there on her starboard side, and down on her port side (metres). */
	static constexpr float Slants[Tails] = { 0.0f, 1.6f, 3.2f, 3.0f, 1.4f };
	/** [EST] How the pattern of her thrown water runs up her side: metres of it for a height over the sea there. By the sea her
	 * way drags the water aft, so its strands lie along her; thrown higher it goes up slanting. Drawn alike at every height it stood
	 * along her in upright tufts, like a fringe of fur, from 70 m as from 200. (Told by the height alone, never by how high it is
	 * thrown at that place: told so, the strands folded in zigzags wherever its top rose or fell.) */
	static float Streams(float Over)
	{
		constexpr float Along = 8.0f, High = 2.0f, Goes = 0.8f; // (by the sea, and well above it; how soon the one turns to the other, metres)
		return Over > 0.0f ? High * Over + (Along - High) * Goes * (1.0f - std::exp(-Over / Goes)) : Along * Over;
	}

	void Take(const ShipDecks::Grid& Of, double Stem, double Waterline, Shape& Out)
	{
		Out = Shape();
		Out.Aft = Waterline - Stem;
		if (!Of.Good())
		{
			return;
		}
		// Her stem, height by height: the foremost of her plating there, and no further than a tenth of her from where it meets the water.
		for (int L = 0; L < Levels; ++L)
		{
			const double Up = Lowest + L * Apart;
			double Found = Stem;
			for (double Ahead = Stem + 0.1 * Waterline; Ahead > Stem - 0.05 * Waterline; Ahead -= 0.5)
			{
				ShipDecks::Place At;
				if (ShipDecks::Plating(Of, -Ahead, Up, 1.0, At) && std::fabs(At.Y) < 0.2 * Waterline)
				{
					Found = Ahead - 0.8; // (Plating looks a metre round about)
					break;
				}
			}
			Out.Fore[L] = static_cast<float>(L > 0 ? std::max(Found, static_cast<double>(Out.Fore[L - 1]) - 0.1) : Found);
			// (and the first cell of the model itself that has plating at this height, and how thick her stem is there)
			Out.Tip[L] = Out.Fore[L];
			Out.Blunt[L] = 0.4f;
			const int Row = static_cast<int>(std::floor((Up - Of.Z0) / Of.Cell)), First = std::max(static_cast<int>(std::floor((-Found - 1.0 - Of.X0) / Of.Cell)), 0);
			for (int K = First; Row >= 0 && Row < Of.Tall && K < std::min(First + static_cast<int>(4.0 / Of.Cell), Of.Cols); ++K)
			{
				const size_t Is = static_cast<size_t>(Row) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(K);
				const float Out0 = std::max(Of.Side[0][Is], Of.Side[1][Is]);
				if (Out0 > ShipDecks::Grid::Nothing)
				{
					Out.Tip[L] = static_cast<float>(-(Of.X0 + (K + 0.5) * Of.Cell));
					Out.Blunt[L] = std::clamp(Out0, 0.1f, 1.2f);
					break;
				}
			}
		}
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			for (int C = 0; C < Columns; ++C)
			{
				const double Along = static_cast<double>(C) / (Columns - 1);
				float Last = -1.0f;
				bool bUp = true;
				Out.Edge[Hand][C] = 0.0f;
				for (int L = 0; L < Levels; ++L)
				{
					const double Up = Lowest + L * Apart, Ahead = Out.Fore[L] - Along * (Out.Fore[L] + Out.Aft);
					ShipDecks::Place At;
					const bool bHas = ShipDecks::Plating(Of, -Ahead, Up, Hand ? -1.0 : 1.0, At);
					const float Side = bHas ? static_cast<float>(std::fabs(At.Y)) : -1.0f;
					// (over her deck's edge her side falls in to her houses, or there is none)
					if (Up > 0.5 && (!bHas || (Last > 0.0f && Side < Last - 0.9f)))
					{
						bUp = false;
					}
					if (bUp && Side >= 0.0f)
					{
						Last = Side;
						Out.Edge[Hand][C] = static_cast<float>(Up);
					}
					Out.Out[Hand][C][L] = std::max(Last, 0.0f);
				}
			}
			// (her deck's edge runs level for many metres: where a rail, a boat or a house close by it stands out as more of her side, for
			// fewer than seven columns, it is not her side, and no water may hang there over the deck)
			float Least[Columns];
			for (int C = 0; C < Columns; ++C)
			{
				Least[C] = *std::min_element(Out.Edge[Hand] + std::max(C - 3, 0), Out.Edge[Hand] + std::min(C + 4, Columns));
			}
			for (int C = 0; C < Columns; ++C)
			{
				Out.Edge[Hand][C] = *std::max_element(Least + std::max(C - 3, 0), Least + std::min(C + 4, Columns));
			}
			// (a hand's breadth clear of her plates, and of any that stand out further beside it)
			for (int L = 0; L < Levels; ++L)
			{
				float Has[Columns];
				for (int C = 0; C < Columns; ++C)
				{
					Has[C] = Out.Out[Hand][C][L];
				}
				for (int C = 0; C < Columns; ++C)
				{
					const float Before = Has[std::max(C - 1, 0)], After = Has[std::min(C + 1, Columns - 1)];
					Out.Out[Hand][C][L] = std::max(Has[C], 0.5f * (Before + After)) + 0.12f;
				}
			}
		}
		// Her stern comes round to a point within a few metres, where a sheet's columns stand three or four apart: the last of them
		// stand closer (the first right behind her), each as far out as she is there and nowhere inside her between two of them.
		static constexpr float Stands[Tails] = { 0.0f, 1.2f, 3.5f, 7.0f, 11.5f };
		for (int J = 0; J < Tails; ++J)
		{
			Out.Back[J] = std::min(Stands[J], static_cast<float>(J * Waterline / (Columns - 1)));
		}
		for (int L = 0; L < Levels; ++L)
		{
			const int Row = std::clamp(static_cast<int>(std::floor((Lowest + L * Apart - Of.Z0) / Of.Cell)), 0, Of.Tall - 1);
			const int Aftmost = std::clamp(static_cast<int>(std::floor((Out.Aft + 0.06 * Waterline - Of.X0) / Of.Cell)), 0, Of.Cols - 1), Foremost = std::clamp(static_cast<int>(std::floor((Out.Aft - 0.06 * Waterline - Of.X0) / Of.Cell)), 0, Of.Cols - 1);
			auto Wide = [&Of, Row](int Hand, int K) { return K < 0 || K >= Of.Cols ? 0.0f : std::max(Of.Side[Hand][static_cast<size_t>(Row) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(K)], 0.0f); };
			int Last = Aftmost;
			while (Last > Foremost && Wide(0, Last) <= 0.0f && Wide(1, Last) <= 0.0f)
			{
				--Last;
			}
			Out.End[L] = L > 0 && Lowest + L * Apart > Out.Edge[0][Columns - 1] ? Out.End[L - 1] : Last > Foremost ? static_cast<float>(Of.X0 + (Last + 0.5) * Of.Cell) : L > 0 ? Out.End[L - 1] : static_cast<float>(Out.Aft);
			for (int Hand = 0; Hand < 2; ++Hand)
			{
				Out.Round[Hand][0][L] = 0.0f;
				float Over[Tails] = {};
				int Cells[Tails] = { Last, Last, Last, Last, Last };
				for (int J = 1; J < Tails; ++J)
				{
					Cells[J] = Last - static_cast<int>(std::lround(Out.Back[J] / Of.Cell));
					Out.Round[Hand][J][L] = std::max(Wide(Hand, Cells[J]), Wide(Hand, Cells[J] - 1)) + 0.12f;
				}
				for (int J = 1; J < Tails; ++J)
				{
					for (int K = Cells[J] + 1; K < Cells[J - 1]; ++K)
					{
						const float Share = static_cast<float>(K - Cells[J]) / static_cast<float>(Cells[J - 1] - Cells[J]), Bulge = Wide(Hand, K) + 0.05f - (Out.Round[Hand][J][L] + (Out.Round[Hand][J - 1][L] - Out.Round[Hand][J][L]) * Share);
						Over[J] = std::max(Over[J], J > 1 ? Bulge : Bulge / std::max(1.0f - Share, 0.4f));
						Over[J - 1] = std::max(Over[J - 1], Bulge);
					}
				}
				for (int J = 1; J < Tails; ++J)
				{
					if (L > 0 && (Lowest + L * Apart > Out.Edge[Hand][Columns - 1 - J] || Out.Round[Hand][J][L] < 0.13f))
					{
						Out.Round[Hand][J][L] = Out.Round[Hand][J][L - 1]; // (over her deck's edge as under it)
						continue;
					}
					Out.Round[Hand][J][L] += std::min(Over[J], 1.0f); // (round a stern cut off square it would stand far out)
				}
			}
		}
		// (under her counter she falls away forward: water that hangs there goes straight down, or she would come through it)
		for (int L = Levels - 2; L >= 0; --L)
		{
			if (Lowest + L * Apart > 0.9f)
			{
				continue;
			}
			Out.End[L] = std::max(Out.End[L], Out.End[L + 1] - 0.3f);
			for (int J = 1; J < Tails; ++J)
			{
				Out.Round[0][J][L] = std::max(Out.Round[0][J][L], Out.Round[0][J][L + 1] - 0.3f);
				Out.Round[1][J][L] = std::max(Out.Round[1][J][L], Out.Round[1][J][L + 1] - 0.3f);
			}
		}
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			for (int J = Tails - 2; J >= 0; --J)
			{
				Out.Girth[Hand][J] = Out.Girth[Hand][J + 1] + std::hypot(Out.Back[J + 1] - Out.Back[J], Out.Round[Hand][J + 1][Still] - Out.Round[Hand][J][Still]);
			}
		}
		Out.bGood = true;
	}

	const std::vector<int32_t>& Order()
	{
		static const std::vector<int32_t> All = []
		{
			std::vector<int32_t> Made;
			Made.reserve(2 * (Columns - 1) * (Rows - 1) * 6);
			for (int Hand = 0; Hand < 2; ++Hand)
			{
				for (int C = 0; C + 1 < Columns; ++C)
				{
					for (int R = 0; R + 1 < Rows; ++R)
					{
						const int32_t A = (Hand * Columns + C) * Rows + R, B = A + 1, D = A + Rows, E = D + 1;
						if (Hand)
						{
							Made.insert(Made.end(), { A, D, E, A, E, B });
						}
						else
						{
							Made.insert(Made.end(), { A, E, D, A, B, E });
						}
					}
				}
			}
			return Made;
		}();
		return All;
	}

	void Lay(const HullSea::Ship& Of, const Shape& On, const double (&Sun)[3], Sheet& Out)
	{
		Out.bAny = false;
		if (!On.bGood || !Of.Any())
		{
			return;
		}
		Out.Points.resize(static_cast<size_t>(2 * Columns * Rows));
		const double Ran = 0.75 * Of.Ran;
		const float Aged = static_cast<float>(Of.T - std::floor(Of.T / 4096.0) * 4096.0); // (seconds, for what leaps and falls where it is)
		Out.Ran = static_cast<float>(Ran - std::floor(Ran / RanRound) * RanRound);
		// (no rag finer than the columns can hold: it would flicker as it goes by them)
		const float Column = static_cast<float>(Of.Waterline) / (Columns - 1), Rags = std::max(3.1f, 2.6f * Column), Finer = std::max(1.1f, 2.2f * Column), Patch = std::max(8.5f, 3.2f * Column);
		const float Level = Of.bLevel ? 1.0f : 0.0f, Calm = Level * Ease(5.5f, 2.0f, static_cast<float>(std::fabs(Of.Now.Speed))), Cuts = Level * (1.0f - Calm);
		constexpr double Deg = 3.14159265358979323846 / 180.0;
		const float Heels = static_cast<float>(std::sin((Of.Lies.Heel + Of.Now.MoreHeel) * Deg)), Pitches = static_cast<float>(std::sin((Of.Lies.Pitch + Of.Now.MorePitch) * Deg)), Heaves = static_cast<float>(Of.Lies.Heave + Of.Now.MoreHeave);
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			const HullSea::Side& From = Of.Sides[Hand];
			// (thrown up at one place and not at the next, it would end in an upright line on her plates: water has shoulders. What
			// stands high falls away to both sides, and so does its white)
			const float Place = static_cast<float>(Of.Waterline) / (HullSea::Places - 1);
			float Climbs[HullSea::Places], Foams[HullSea::Places];
			for (int K = 0; K < HullSea::Places; ++K)
			{
				Climbs[K] = std::max(From.Climb[K] - From.Lies[K], 0.0f);
				Foams[K] = From.White[K];
			}
			for (int K = 1; K < HullSea::Places; ++K)
			{
				Climbs[K] = std::max(Climbs[K], Climbs[K - 1] - Shoulder * Place);
				Foams[K] = std::max(Foams[K], Foams[K - 1] - Fades * Place);
			}
			for (int K = HullSea::Places - 2; K >= 0; --K)
			{
				Climbs[K] = std::max(Climbs[K], Climbs[K + 1] - Shoulder * Place);
				Foams[K] = std::max(Foams[K], Foams[K + 1] - Fades * Place);
			}
			float Hangs[Columns][Rows], Veil[Columns][Rows], Shades[Columns][Rows], Held[Columns][Rows]; // (how high over the sea; its white before what holds it)
			for (int C = 0; C < Columns; ++C)
			{
				// (two columns to a place)
				// (by the level sea the last ones close round her stern: Shape::Round)
				const int Tail = Level > 0.0f ? Columns - 1 - C : Columns;
				const bool bStern = Tail < Tails;
				const float Share = static_cast<float>(C) / (Columns - 1), Along = bStern ? static_cast<float>(Of.Waterline) - On.Back[Tail] : Share * static_cast<float>(Of.Waterline);
				const int K = std::min(bStern ? static_cast<int>(Along / Place) : C / 2, HullSea::Places - 2);
				const float F = bStern ? Along / Place - static_cast<float>(K) : 0.5f * static_cast<float>(C) - static_cast<float>(K);
				auto Read = [K, F](const float (&V)[HullSea::Places]) { return V[K] + (V[K + 1] - V[K]) * F; };
				const float Meets = bStern ? -(Heaves + (On.Back[Tail] - On.End[Still]) * Pitches - (Hand ? 1.0f : -1.0f) * On.Round[Hand][Tail][Still] * Heels) : Read(From.Lies); // (the level sea, where her stern itself is)
				const float Edge = On.Edge[Hand][C], Low = std::min(Meets, Edge), Rises = Read(From.Rises), White = Read(Foams), Fresh = Read(From.Fresh);
				const float Flow = static_cast<float>(Along - Ran), Rag = 0.28f + 0.80f * Stray(Flow / Rags, static_cast<uint32_t>(7 + Hand)) + 0.56f * Stray(Flow / Finer, static_cast<uint32_t>(17 + Hand));
				const float Own = Read(From.Own), Laps = 0.10f * static_cast<float>(std::min(std::fabs(Of.Now.Speed) / 10.0, 1.0));
				const float Tongues = Stray(Flow / (1.25f * Rags) + 0.35f * Aged, static_cast<uint32_t>(37 + Hand)) * (0.45f + 0.75f * Stray(Flow / Finer - 0.8f * Aged, static_cast<uint32_t>(47 + Hand)));
				// (where the water works against her it is never still: a ragged edge of foam a hand or a knee high; and her own wave lies
				// before her side, so all of it is seen from the top of that up.
				// It lies in patches with bare plating between them.)
				const float Line = std::clamp(0.14f * std::fabs(Rises) + 0.70f * Fresh + 0.22f * Own + Laps, 0.0f, 0.85f) * (0.12f + 1.15f * Ease(0.22f, 0.80f, Stray(Flow / Patch, static_cast<uint32_t>(27 + Hand)))) * (0.55f + 0.5f * Rag);
				// (the wave she makes herself tumbles along her: its top is never a clean line on her plates, but tongues that leap and fall)
				const float Leaps = Ease(0.35f, 1.8f, Own) * std::max(Tongues - 0.30f, 0.0f) * (0.5f + 0.5f * Rag);
				// (a ship that lies still, or limps, throws nothing up, and the level sea met her in a line as if ruled. So the wave that
				// stands at her side there is drawn on her plates as water, as high as it stands, its top wandering along her)
				const float Swell = std::max(Read(From.Sea) - Read(From.Lies), 0.0f), Ripple = Stray(Along / (0.9f * Rags) + 0.55f * Aged, static_cast<uint32_t>(67 + Hand)) * (0.5f + Stray(Along / (2.3f * Rags) - 0.31f * Aged, static_cast<uint32_t>(77 + Hand)));
				const float Lap = Calm * (0.06f + 0.16f * Ripple + 0.55f * (1.0f - std::exp(-0.9f * Swell)) * (0.45f + 0.75f * Ripple) + std::max(-0.26f - Low, 0.0f)); // (and over what shows of her red bottom)
				// (where her stem cuts the level sea the water is heaped a little before it and parts white. Her own wave only begins to rise
				// there, so from low down off her bow a corner of her black band and her red bottom stood bare under the foam)
				const float Parts = Cuts * Ease(0.05f, 0.0f, Share), Heaped = Parts * ((0.25f + 0.30f * Rag) * static_cast<float>(std::min(std::fabs(Of.Now.Speed) / 9.0, 1.0)) + std::max(-0.35f - Low, 0.0f));
				// (and at her stern her screws throw it up white: it was as smooth there as a pond, and her black band met it in a ruled line)
				const float Churns = Cuts * Ease(0.11f, 0.02f, 1.0f - Along / static_cast<float>(Of.Waterline)) * static_cast<float>(std::min(std::fabs(Of.Now.Speed) / 9.0, 1.0));
				const float Seethes = (0.45f + 0.75f * Stray(Along / 3.3f + 0.9f * Aged, static_cast<uint32_t>(87 + Hand))) * (0.55f + 0.6f * Stray(Along / 1.4f - 1.3f * Aged, static_cast<uint32_t>(97 + Hand)));
				const float Boils = Churns * (0.14f + 0.85f * Seethes + std::max(-0.35f - Low, 0.0f));
				// (her stem throws nothing straight up beside it: it climbs as she runs on past it, so close behind her stem it is low yet.
				// Thrown high there it stood as a spire with a straight crease for its forward edge)
				const float Climbed = 0.40f + 0.55f * std::max(Along, 0.0f);
				const float Sea = std::min(Low + std::max({ Own * (0.45f + 0.65f * Rag) + Lap, Heaped, Boils }), Edge), Threw = std::min(((std::max(Read(Climbs) - Lap, 0.0f) + 0.55f * Line) * Rag + 1.1f * Leaps) * (1.0f - 0.7f * Parts * Parts), Climbed), Top = std::min(Sea + Threw, Edge), Wet = std::min(std::max(Read(From.Wet) - 0.3f * Rag, Top), Edge);
				const float Tall = Top - Sea, Thrown = Ease(0.04f, 0.45f, Tall) * std::min(std::max({ White * 1.15f, 1.05f * Line, Ease(0.02f, 0.35f, Leaps) }), 1.0f);
				const float Drips = std::clamp((Wet - Sea) * 0.55f, 0.0f, 1.0f);
				// (by the level sea its foot is torn too, and falls into the foam that lies there: drawn on down through that, it ended in
				// a straight line before it. A sea with waves of its own hides that foot)
				// (by a ship that lies still the sheet's foot runs out over the sea instead: her dark side in the water, never a line where
				// the two meet. But where foam lies there it stays on her plates and behind it: the sheet is drawn over the foam)
				// (and by one that goes it falls a little way out, torn: hung straight down it met the foam beside her in a ruled dark line, and
				// stood round her stern like the rim of a glass bowl. Not where the sea lies so low at her side that her red bottom shows)
				const float Flares = Cuts * Ease(-0.55f, -0.25f, Low) * Ease(0.55f, 0.85f, Along / static_cast<float>(Of.Waterline)) * static_cast<float>(std::min(std::fabs(Of.Now.Speed) / 11.0, 1.0)), Bares = Flares * Ease(0.15f, -0.20f, Low);
				const float Foot = Calm * Ease(0.30f, 0.05f, std::max(Fresh, Read(From.Old))), Skirts = 0.6f * Calm + Foot * (1.9f + 5.0f * Ripple) + Flares * (0.20f + 0.8f * std::min(Seethes, 1.0f)) * (1.0f - 0.35f * Bares), Afloat = std::max(Ease(0.0f, 0.25f, Calm), Flares);
				// (a fast ship's own wave stands before her side as foam, and the sheet begins in that: clear at its foot, or it ended on it in a ruled line)
				const float Tosses = 0.7f * Ease(0.8f, 1.9f, Own) * Ease(0.30f, 0.14f, Share);
				// (by her bows it stands in the foam of her own wave: nothing of it down at its foot, or it ended on that foam in a ruled gray line,
				// at half speed most of all. Not farther aft, where that wave has left her and nothing else covers her side)
				const float Beds = Cuts * Ease(0.45f, 0.90f, Own) * Ease(0.36f, 0.24f, Share);
				const float High[Rows] = { Low - 0.8f + 0.45f * Level * (1.0f + Tosses), 0.5f * (Low + Sea) - 0.05f + 0.10f * Level + std::max(Calm, 0.45f * Bares) * (0.5f * (Low - Sea) - 0.01f) - 0.06f * (Calm - Foot), Sea + 0.12f + 0.30f * Tall, Sea + 0.22f + 0.62f * Tall + Calm * (0.06f - 0.28f * Tall), Sea + 0.30f + 0.92f * Tall, Sea + 0.42f + 1.16f * Tall, std::max(Wet, Sea + 0.6f + 1.2f * Tall), std::max(Wet, Sea + 0.6f + 1.2f * Tall) + 0.5f };
				// (and where nothing is thrown there is lace all along her as she goes, never clear water like a pane of glass before her plates)
				const float Frets = std::min(10.0f * Laps * (0.30f + 0.55f * Rag) * (0.40f + 0.95f * Stray(Flow / (1.6f * Rags) + 0.10f * Aged, static_cast<uint32_t>(57 + Hand))) + 0.55f * Ease(0.05f, 0.7f, Own) * (0.55f + 0.6f * Rag) + 0.6f * Parts + 0.8f * Churns, 1.0f);
				// (the higher it is thrown the thinner it is up there: a veil with holes in it, not a white wall)
				const float Thins = 1.0f - 0.42f * Ease(0.8f, 4.5f, Tall);
				const float Whitest = std::max({ std::min(Line, 1.0f), Thrown, 0.9f * Frets }); // (whitest where it leaves the sea: bare there, it hung over a dark strip of her side)
				const float Whites[Rows] = { (0.50f - 0.30f * Level) * Whitest * (1.0f - Level * Tosses) * (1.0f - Beds) * (1.0f - 0.6f * Churns) * (1.0f - Afloat) + (0.25f + 0.25f * Bares) * Flares * Whitest, Whitest, std::max({ 0.75f * Line, 0.76f * Thrown, 0.55f * Frets }), std::max(0.62f * Thins * Thrown, 0.28f * Frets), 0.42f * Thins * Thrown, 0.0f, 0.0f, 0.0f };
				// (what runs off lies on her plates: where the sheet stands off them, thrown, a run of it would show a bend)
				const float Lies = 1.0f - 0.9f * Thrown * Ease(0.4f, 1.6f, Tall);
				const float Runs[Rows] = { 0.0f, 0.5f * Drips, 0.75f * Drips * Lies, 0.85f * Drips * Lies, 0.85f * Drips * Lies, 0.75f * Drips * Lies, 0.35f * Drips, 0.0f };
				// (through the holes in it by the level sea her black band showed, and where a wave that sea does not draw lifts her a red
				// thread of her bottom: her side is wet there, and the sea's own dark water stands in them. Less by the
				// wave she makes herself: the sheet is drawn over the foam that lies on it, and would end there in a line; but where
				// she rides so high that her red begins at the water, half of it stays)
				const float Lain = Ease(0.45f, 1.05f, Own), Foots = Level * (1.0f - Lain * (1.0f - 0.55f * Ease(0.22f, 0.0f, Low) * (1.0f - Tosses))), Shins = Level * (1.0f - 0.35f * Lain * (1.0f - Tosses)), Reds = Level * Ease(-0.40f, -0.75f, Low);
				// (and where the foot runs out over the sea by a still ship it is clear out there: dark to its edge it lay beside her in
				// flat gray patches with corners)
				const float Films[Rows] = { std::max(0.35f * (1.0f - Level), Foots * (1.0f - 0.8f * Churns) * (1.0f - Afloat) * (1.0f - Beds)), std::max({ 0.30f * (1.0f - Level), Calm, Shins }), std::max({ 0.12f + 0.45f * Thrown, Calm, Reds }), 0.30f * Thrown * (1.0f - Calm), 0.05f * Thrown * (1.0f - Calm), 0.0f, 0.0f, 0.0f };
				for (int R = 0; R < Rows; ++R)
				{
					Point& P = Out.Points[static_cast<size_t>((Hand * Columns + C) * Rows + R)];
					const float Up = std::clamp(High[R], Lowest, std::clamp(Edge + 0.6f, Lowest, Lowest + Apart * (Levels - 1))), At = std::clamp((Up - Lowest) / Apart, 0.0f, static_cast<float>(Levels - 1) - 0.001f);
					const int L = static_cast<int>(At);
					const float G = At - static_cast<float>(L);
					const float Fore = On.Fore[L] + (On.Fore[L + 1] - On.Fore[L]) * G;
					// (the wave at a still ship's side goes to her stem and thins out there. Her plating is read there a metre about, so too wide)
					// (and where a ship under way parts the level sea the water begins at her stem to a hand's breadth: the second column stands
					// there and the first a step before it, so far out that her bows don't come through before the third. Only by the sea:
					// what is thrown up high begins farther aft and in rags, and brought forward too it ended on her plates in a clean curve)
					const float Cut = Cuts * Ease(1.7f, 0.8f, Up - Low) * (R < 3 ? 1.0f : R == 3 ? 0.4f : 0.0f);
					auto Reads = [G, L](const float (&V)[Levels]) { return V[L] + (V[L + 1] - V[L]) * G; };
					const float Comes = Fore - Share * (Fore + static_cast<float>(On.Aft)), Moves = C < 2 ? (Reads(On.Tip) + (C == 0 ? 0.6f : 0.0f) - Comes) * Cut : 0.0f;
					const float Plate = Reads(On.Out[Hand][C]), Thin = std::min(Plate, 0.25f), Wedge = C == 1 ? (Reads(On.Out[Hand][2]) - Plate) * (Columns - 1) / (Fore + static_cast<float>(On.Aft)) : 0.0f;
					const float Side = C == 0 ? Plate + (Thin - Plate) * std::max(Calm, Cut) : C == 1 ? std::max(Plate - Moves * Wedge, Plate + (Reads(On.Blunt) + 0.15f - Plate) * Cut) : Plate;
					// (thrown hard, it stands off her as it goes up and curls outward)
					const float Skirt = R == 0 ? Skirts : 0.0f;
					const float Off = Skirt + 0.10f * Whites[R] + (R >= 2 && R <= 5 ? 0.16f * Thrown * (High[R] - Sea) * Ease(0.4f, 3.0f, Tall) : 0.0f);
					// (round her stern it stands off her more and more to aft)
					P.Ahead = bStern ? On.Back[Tail] - Reads(On.End) - (Tail == 0 ? 0.4f : 0.0f) - Astern[Tail] * Off : Comes + Moves;
					P.Right = (Hand ? 1.0f : -1.0f) * (bStern ? Reads(On.Round[Hand][Tail]) + std::sqrt(1.0f - Astern[Tail] * Astern[Tail]) * Off : Side + Off);
					P.Up = Skirt > 0.0f ? Up + (0.07f - (Heaves + P.Ahead * Pitches - P.Right * Heels) - Up) * Afloat : Up; // (she heels, the sea does not)
					// (told by the metres of her side there. And her two sides hold the same pattern, each going aft: where they meet behind her
					// it would show as in a mirror, so it slants through from the one to the other)
					P.Aft = bStern ? static_cast<float>(Of.Waterline) - On.Back[Tails - 1] + On.Girth[Hand][Tail] : Along - Moves;
					P.FlowV = Streams(Up - Low) * (R == 0 ? 1.0f - Afloat : 1.0f) - Skirt + (bStern ? (Hand ? 1.0f : -1.0f) * Slants[Tail] : 0.0f);
					P.HullV = Up;
					// (nothing of it over her deck's edge)
					const float Holds = Ease(Edge + 0.25f, Edge - 0.35f, Up) * std::max(Ease(0.0f, 1.8f, Along), R <= 2 ? 0.5f * Cut * Ease(0.05f, 0.0f, Share) : 0.0f) * static_cast<float>(std::clamp(Of.Now.Shows, 0.0, 1.0)); // (nor ahead of her stem, but for the foot of it)
					P.White = Whites[R] * Holds;
					Hangs[C][R] = std::max(High[R] - Sea, 0.0f);
					Veil[C][R] = Whites[R];
					Shades[C][R] = Films[R];
					Held[C][R] = Holds;
					// (and off what the sea has just let go of, under her waterline, it streams in sheets)
					P.Runs = std::max(Runs[R], 0.95f * Ease(0.10f, 0.75f, -Low) * Ease(0.5f, -0.1f, Up) * (R == 0 ? (1.0f - Afloat) * (1.0f - Beds) : 1.0f)) * Holds;
					P.Film = Films[R] * Holds;
					Out.bAny = Out.bAny || P.White > 0.05f || P.Runs > 0.05f;
				}
				// (it faces out from her side and a little up; her bows face partly ahead)
				const Point& Here = Out.Points[static_cast<size_t>((Hand * Columns + C) * Rows + 2)];
				const int C2 = std::min(C + 2, Columns - 1), C1 = std::max(C - 2, 0), L0 = static_cast<int>(-Lowest / Apart);
				const float Run = std::max((On.Fore[L0] + static_cast<float>(On.Aft)) * static_cast<float>(C2 - C1) / (Columns - 1), 0.5f), Slant = bStern ? -Astern[Tail] / std::sqrt(std::max(1.0f - Astern[Tail] * Astern[Tail], 0.05f)) : std::clamp((On.Out[Hand][C2][L0] - On.Out[Hand][C1][L0]) / Run, -0.5f, 1.2f);
				const float Long = std::sqrt(1.0f + Slant * Slant + 0.2f), N[3] = { Slant / Long, (Here.Right > 0.0f ? 1.0f : -1.0f) / Long, 0.45f / Long };
				const float Falls = static_cast<float>(N[0] * Sun[0] + N[1] * Sun[1] + N[2] * Sun[2]);
				for (int R = 0; R < Rows; ++R)
				{
					Point& P = Out.Points[static_cast<size_t>((Hand * Columns + C) * Rows + R)];
					// (as SeaFoam::Shade has it: a cloud of bubbles, into whose shaded side light goes round)
					P.Lit = std::clamp(0.52f + 0.60f * (Falls + 0.35f) / (static_cast<float>(std::max(Sun[2], 0.1)) + 0.35f), 0.50f, 1.10f);
					P.Sky = 0.42f;
				}
			}
			// (so a patch of it leans aft as it goes up, and does not end in an upright line on her plates; at rest it stands straight)
			const float Goes = Trails * static_cast<float>(std::clamp(Of.Now.Speed / 6.0, -1.0, 1.0)) / Column;
			for (int C = 0; C < Columns; ++C)
			{
				for (int R = 2; R <= 4; ++R)
				{
					const float Foot = std::clamp(static_cast<float>(C) - Goes * Hangs[C][R], 0.0f, static_cast<float>(Columns - 1));
					const int F = std::min(static_cast<int>(Foot), Columns - 2);
					Point& P = Out.Points[static_cast<size_t>((Hand * Columns + C) * Rows + R)];
					P.White = (Veil[F][R] + (Veil[F + 1][R] - Veil[F][R]) * (Foot - static_cast<float>(F))) * Held[C][R];
					P.Film = (Shades[F][R] + (Shades[F + 1][R] - Shades[F][R]) * (Foot - static_cast<float>(F))) * Held[C][R];
				}
			}
		}
		// (her two sides' water runs together behind her: each told alone, they met there in an upright line)
		for (int J = 0; Level > 0.0f && J < Tails; ++J)
		{
			static constexpr float Mixes[Tails] = { 0.5f, 0.36f, 0.18f, 0.06f, 0.0f };
			for (int R = 0; R < Rows; ++R)
			{
				Point& Port = Out.Points[static_cast<size_t>((Columns - 1 - J) * Rows + R)];
				Point& Starboard = Out.Points[static_cast<size_t>((2 * Columns - 1 - J) * Rows + R)];
				// (by their heights over the sea: she may lean)
				auto Over = [Heaves, Pitches, Heels](const Point& Of1) { return Heaves + Of1.Ahead * Pitches - Of1.Right * Heels; };
				const float High0 = Port.Up + Over(Port), High1 = Starboard.Up + Over(Starboard), Films = Mixes[J] * (Starboard.Film - Port.Film), Rises = Mixes[J] * (High1 - High0);
				for (float Point::* What : { &Point::Ahead, &Point::FlowV, &Point::White, &Point::Runs, &Point::Lit })
				{
					const float A = Port.*What, B = Starboard.*What;
					Port.*What = A + (B - A) * Mixes[J];
					Starboard.*What = B + (A - B) * Mixes[J];
				}
				Port.Up = High0 + Rises - Over(Port);
				Starboard.Up = High1 - Rises - Over(Starboard);
				Port.HullV = Port.Up;
				Starboard.HullV = Starboard.Up;
				Port.Film += std::max(Films, 0.0f); // (never less than hides what shows of her red bottom)
				Starboard.Film += std::max(-Films, 0.0f);
			}
		}
	}
}
