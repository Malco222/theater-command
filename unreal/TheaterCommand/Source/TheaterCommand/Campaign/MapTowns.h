#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * (Release 2, tc.Map.TrueTowns; Brian, 24 December 2026, of all the game's graphics: "Make it look great", "Make this the
 * new go forward standard on all graphics"; and of the look: "gritty and dark not pristine".) THE CAMPAIGN MAP'S TOWNS,
 * WITH THE WEAR OF A CENTURY ON THEM. On the Mac's pictures of that noon the woods and the fields were real and the towns
 * beside them were toys: bare boxes of one clean colour under one clean roof. A house of the map is some fifty dots long
 * on the screen, room enough for its tiles, chimneys, dormers and rows of windows, if they are painted and not built. So
 * one long sheet of building fronts and roofs is painted once, when the map opens, and every wall and roof of every town
 * is cut from it: Township (CampaignMiniatures.cpp) builds the same town of the same few points as before, and each of its
 * faces is only told which strip of the sheet it wears, and from where along it.
 *
 * What a dot of the sheet says: its alpha is how much of the town's own paint shows there (all of it on a tile or a wall,
 * none in a window or on moss), and its colour is what that paint is multiplied by (Even leaves it as it is), or the dot's
 * own colour where no paint shows. Plain numbers without Unreal, so that Tools/true_towns can draw them.
 */
namespace TheaterMapTowns
{
	constexpr int Wide = 2048, High = 1024;
	/** How many house-units (the builder's U: a house is under one of them long) the sheet's whole width covers, and how many windows stand side by side along it. */
	constexpr double Spans = 9.6;
	constexpr int Bays = 56;
	/** The linear light at which a dot leaves the paint as it is. */
	constexpr float Even = 0.25f;

	/** The strips of the sheet, from its top. */
	enum class EStrip { Tiles, Slates, Flat, House, Grand, Works, Paving, Stone, Leaf, Garden };
	struct FStrip { int Top, Deep; };
	inline FStrip StripOf(EStrip Which)
	{
		switch (Which)
		{
		case EStrip::Tiles: return { 0, 160 };
		case EStrip::Slates: return { 160, 110 };
		case EStrip::Flat: return { 270, 160 };
		case EStrip::House: return { 430, 110 };
		case EStrip::Grand: return { 540, 160 };
		case EStrip::Works: return { 700, 90 };
		case EStrip::Paving: return { 790, 80 };
		case EStrip::Stone: return { 870, 80 };
		case EStrip::Leaf: return { 950, 30 };
		default: return { 980, 44 };
		}
	}
	/** How many storeys the two kinds of house front are painted with. */
	constexpr int HouseStoreys = 3, GrandStoreys = 6;
	/** A place on the sheet: Along from 0 to 1 round its width (it may run on past 1), Down from 0 at a strip's top to 1 at its foot. A dot is kept clear at each, so that no strip shows in its neighbour. */
	inline double DownAt(EStrip Which, double Down)
	{
		const FStrip At = StripOf(Which);
		return (At.Top + 1.5 + (At.Deep - 3.0) * Down) / High;
	}

	inline float Throw(uint32_t A, uint32_t B)
	{
		uint32_t H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u) * 0x85EBCA77u;
		H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 12; H *= 0x297A2D39u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFF) / 16777216.0f;
	}
	inline float Ease(float A, float B, float X) { const float T = X <= A ? 0.0f : X >= B ? 1.0f : (X - A) / (B - A); return T * T * (3.0f - 2.0f * T); }

	struct FTone { float R, G, B; };
	inline FTone operator*(const FTone& Of, float By) { return { Of.R * By, Of.G * By, Of.B * By }; }
	/** So much of the paint, a little warmer (above nothing) or colder. */
	inline FTone Paint(float Light, float Warm = 0.0f) { return { Even * Light * (1.0f + Warm), Even * Light, Even * Light * (1.0f - Warm) }; }

	/** One strip in the making. */
	struct FEasel
	{
		int Deep;
		std::vector<float> Dots; // red, green, blue, alpha
		explicit FEasel(int InDeep) : Deep(InDeep), Dots(static_cast<size_t>(Wide) * static_cast<size_t>(InDeep) * 4, 0.0f) {}
		float* At(int X, int Y) { return &Dots[(static_cast<size_t>(Y) * Wide + static_cast<size_t>(((X % Wide) + Wide) % Wide)) * 4]; }
		/** Lays a tone over a dot, Much of it; Own is how much of the dot's colour is the tone's own and not the town's paint. */
		void Dab(int X, int Y, const FTone& Tone, float Own = 0.0f, float Much = 1.0f)
		{
			if (Y < 0 || Y >= Deep) { return; }
			float* Dot = At(X, Y);
			Dot[0] += (Tone.R - Dot[0]) * Much; Dot[1] += (Tone.G - Dot[1]) * Much; Dot[2] += (Tone.B - Dot[2]) * Much; Dot[3] += (1.0f - Own - Dot[3]) * Much;
		}
		/** A block from (X0, Y0) to (X1, Y1), its edges given in parts of a dot. */
		void Block(float X0, float Y0, float X1, float Y1, const FTone& Tone, float Own = 0.0f, float Much = 1.0f)
		{
			for (int Y = std::max(0, static_cast<int>(std::floor(Y0))); Y < std::min(Deep, static_cast<int>(std::ceil(Y1))); ++Y)
			{
				const float InY = std::min(Y1, Y + 1.0f) - std::max(Y0, static_cast<float>(Y));
				for (int X = static_cast<int>(std::floor(X0)); X < static_cast<int>(std::ceil(X1)); ++X)
				{
					const float InX = std::min(X1, X + 1.0f) - std::max(X0, static_cast<float>(X));
					if (InX > 0.0f && InY > 0.0f) { Dab(X, Y, Tone, Own, Much * InX * InY); }
				}
			}
		}
		/** Darkens a block to Left of what it was. */
		void Shade(float X0, float Y0, float X1, float Y1, float Left)
		{
			for (int Y = std::max(0, static_cast<int>(std::floor(Y0))); Y < std::min(Deep, static_cast<int>(std::ceil(Y1))); ++Y)
			{
				const float InY = std::min(Y1, Y + 1.0f) - std::max(Y0, static_cast<float>(Y));
				for (int X = static_cast<int>(std::floor(X0)); X < static_cast<int>(std::ceil(X1)); ++X)
				{
					const float InX = std::min(X1, X + 1.0f) - std::max(X0, static_cast<float>(X));
					if (InX <= 0.0f || InY <= 0.0f) { continue; }
					float* Dot = At(X, Y);
					const float By = 1.0f + (Left - 1.0f) * InX * InY;
					Dot[0] *= By; Dot[1] *= By; Dot[2] *= By;
				}
			}
		}
	};

	/** A soft unevenness that comes round with the sheet: Along in dots, so many dots long and deep. */
	inline float Cloud(int X, float Y, int Long, float DeepBy, uint32_t Salt)
	{
		const int Round = std::max(1, Wide / Long);
		const float U = static_cast<float>(X) * Round / Wide, V = Y / DeepBy;
		const int I = static_cast<int>(std::floor(U)), J = static_cast<int>(std::floor(V));
		const float A = Ease(0.0f, 1.0f, U - I), B = Ease(0.0f, 1.0f, V - J);
		auto Knot = [&](int K, int L) { return Throw(static_cast<uint32_t>(((K % Round) + Round) % Round) * 977u + Salt, static_cast<uint32_t>(L + 64)); };
		return (Knot(I, J) * (1.0f - A) + Knot(I + 1, J) * A) * (1.0f - B) + (Knot(I, J + 1) * (1.0f - A) + Knot(I + 1, J + 1) * A) * B;
	}

	/** Soot and rain on everything: broad stains, and streaks that run down. */
	inline void Weather(FEasel& On, uint32_t Salt, float Stains, float Streaks, float Speckle)
	{
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const float Broad = Cloud(X, static_cast<float>(Y), 64, 40.0f, Salt) * 0.6f + Cloud(X, static_cast<float>(Y), 21, 17.0f, Salt + 1u) * 0.4f;
				const float Run = Cloud(X, static_cast<float>(Y), 5, 70.0f, Salt + 2u);
				const float Fine = Throw(static_cast<uint32_t>(X) + Salt * 31u, static_cast<uint32_t>(Y));
				const float By = (1.0f - Stains * Ease(0.45f, 0.85f, Broad)) * (1.0f - Streaks * Ease(0.55f, 0.95f, Run)) * (1.0f + Speckle * (Fine - 0.5f));
				float* Dot = On.At(X, Y);
				Dot[0] *= By; Dot[1] *= By; Dot[2] *= By * (1.0f - 0.04f * Broad);
			}
		}
	}

	/** A chimney seen from above and in front, X and Y its middle on the roof, and the shade it throws down the slope. */
	inline void Chimney(FEasel& On, float X, float Y, float Broad, float Tall, uint32_t Seed)
	{
		On.Shade(X + Broad * 0.4f, Y - 1.0f, X + Broad * 0.5f + Tall * 0.9f, Y + Tall * 0.75f, 0.42f);
		const FTone Brick{ 0.058f * (0.8f + 0.5f * Throw(Seed, 1u)), 0.034f, 0.026f };
		On.Block(X - Broad * 0.5f, Y - Tall * 0.55f, X + Broad * 0.5f, Y + Tall * 0.45f, Brick, 1.0f);
		On.Block(X - Broad * 0.5f - 0.8f, Y - Tall * 0.55f, X + Broad * 0.5f + 0.8f, Y - Tall * 0.55f + 2.2f, { 0.090f, 0.078f, 0.066f }, 1.0f);
		On.Block(X - Broad * 0.3f, Y - Tall * 0.55f, X + Broad * 0.3f, Y - Tall * 0.55f + 1.3f, { 0.008f, 0.007f, 0.007f }, 1.0f);
	}

	/**
	 * A pitched roof, from the ridge (its top) to the eaves: not one roof but a row of them, each house of the row with
	 * tiles of its own age, its party wall, its chimney, and here and there a dormer or a skylight.
	 */
	inline void PaintRoofs(FEasel& On, bool bSlate, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep), Course = bSlate ? 5.0f : 7.0f, Tile = bSlate ? 5.0f : 6.0f;
		std::vector<int> Walls;
		for (int X = 0; X < Wide;)
		{
			Walls.push_back(X);
			X += 44 + static_cast<int>(62.0f * Throw(Salt + 5u, static_cast<uint32_t>(X)));
			if (Wide - X < 40) { break; }
		}
		Walls.push_back(Wide);
		for (size_t K = 0; K + 1 < Walls.size(); ++K)
		{
			const uint32_t Own = Salt + 100u + static_cast<uint32_t>(K) * 13u;
			const float Age = Throw(Own, 1u), Light = 0.52f + 0.62f * Throw(Own, 2u), Warm = 0.22f * (Throw(Own, 3u) - 0.6f);
			const bool bOther = Throw(Own, 4u) < (bSlate ? 0.10f : 0.16f); // (a neighbour roofed in something else)
			const FTone Else = bSlate ? FTone{ 0.075f, 0.066f, 0.056f } : FTone{ 0.050f, 0.048f, 0.047f };
			for (int Y = 0; Y < On.Deep; ++Y)
			{
				const int Row = static_cast<int>(Y / Course);
				const float InRow = Y / Course - Row;
				for (int X = Walls[K]; X < Walls[K + 1]; ++X)
				{
					const float Shift = (Row % 2) * 0.5f;
					const float Which = X / Tile + Shift;
					const float One = Throw(static_cast<uint32_t>(static_cast<int>(Which)) + Own * 7u, static_cast<uint32_t>(Row));
					float Lit = Light * (0.80f + 0.40f * One) * (InRow > 0.72f ? 0.62f : 1.0f + 0.12f * (0.5f - InRow));
					if (!bSlate && Which - std::floor(Which) < 0.2f) { Lit *= 0.86f; }
					if (One > 0.965f) { Lit *= 0.45f; } // (a tile gone)
					const FTone Tone = bOther ? Else * (Lit / 0.85f) : Paint(Lit, Warm);
					On.Dab(X, Y, Tone, bOther ? 1.0f : 0.0f);
				}
			}
			// moss toward the eaves of the older ones, and soot under the ridge
			for (int Y = 0; Y < On.Deep; ++Y)
			{
				for (int X = Walls[K]; X < Walls[K + 1]; ++X)
				{
					const float Damp = Cloud(X, static_cast<float>(Y), 18, 13.0f, Own) * (0.35f + 0.75f * Y / Deep) * (0.3f + 0.9f * Age);
					const float Much = 0.75f * Ease(0.42f, 0.70f, Damp);
					if (Much > 0.0f) { On.Dab(X, Y, { 0.030f, 0.034f, 0.018f }, 1.0f, Much); }
				}
			}
			const float X0 = static_cast<float>(Walls[K]), X1 = static_cast<float>(Walls[K + 1]), Broad = X1 - X0;
			// the party wall between this roof and the last, and its shade
			On.Block(X0 - 1.2f, 0.0f, X0 + 1.4f, Deep, { 0.078f, 0.068f, 0.058f }, 1.0f, 0.85f);
			On.Shade(X0 + 1.4f, 0.0f, X0 + 6.0f, Deep, 0.55f);
			const float Scale = Deep / 160.0f;
			if (Throw(Own, 5u) < 0.85f) { Chimney(On, X0 + 5.0f, Deep * (0.12f + 0.12f * Throw(Own, 6u)), 9.0f + 5.0f * Throw(Own, 7u), 17.0f * Scale + 4.0f, Own); }
			if (Broad > 78.0f && Throw(Own, 8u) < 0.5f) { Chimney(On, X0 + Broad * 0.62f, Deep * 0.10f, 8.0f, 14.0f * Scale + 3.0f, Own + 1u); }
			// dormers: a small gabled front with a dark window, its own little roof behind it
			if (Throw(Own, 9u) < 0.62f)
			{
				const int Count = Broad > 74.0f ? 2 : 1;
				for (int D = 0; D < Count; ++D)
				{
					const float X = X0 + Broad * (D + 0.62f) / (Count + 0.35f), Y = Deep * 0.60f, W = 7.5f, H = 17.0f * Scale + 5.0f;
					On.Shade(X + W, Y - H * 0.4f, X + W + 8.0f, Y + H * 0.75f, 0.48f);
					On.Block(X - W, Y - H, X + W, Y - H * 0.25f, Paint(Light * 0.80f, Warm)); // its roof
					On.Block(X - 0.8f, Y - H, X + 0.8f, Y - H * 0.25f, Paint(Light * 1.25f, Warm));
					On.Block(X - W + 1.0f, Y - H * 0.25f, X + W - 1.0f, Y + H * 0.5f, { 0.125f, 0.108f, 0.084f }, 1.0f); // its front
					On.Block(X - W + 3.6f, Y - H * 0.12f, X + W - 3.6f, Y + H * 0.40f, { 0.012f, 0.014f, 0.016f }, 1.0f);
				}
			}
			else if (Throw(Own, 10u) < 0.6f)
			{
				for (int S = 0; S < 2; ++S)
				{
					const float X = X0 + Broad * (0.34f + 0.36f * S), Y = Deep * (0.38f + 0.2f * Throw(Own, 11u + static_cast<uint32_t>(S)));
					On.Block(X - 4.0f, Y - 5.0f, X + 4.0f, Y + 5.0f, { 0.070f, 0.066f, 0.060f }, 1.0f);
					On.Block(X - 2.8f, Y - 3.8f, X + 2.8f, Y + 3.8f, { 0.022f, 0.028f, 0.034f }, 1.0f);
				}
			}
		}
		// the ridge, a line of capping tiles, and the gutter along the eaves
		On.Block(0.0f, 0.0f, static_cast<float>(Wide), 3.0f, Paint(1.12f, 0.05f));
		On.Shade(0.0f, 3.0f, static_cast<float>(Wide), 6.0f, 0.6f);
		On.Block(0.0f, Deep - 4.5f, static_cast<float>(Wide), Deep, { 0.018f, 0.017f, 0.016f }, 1.0f, 0.9f);
		Weather(On, Salt + 7u, 0.42f, 0.30f, 0.22f);
	}

	/** A flat roof: tar and gravel laid in patches, with its stair heads, chimneys, lanterns of glass and pools of rain. */
	inline void PaintFlat(FEasel& On, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep);
		On.Block(0.0f, 0.0f, static_cast<float>(Wide), Deep, Paint(0.72f, 0.02f));
		for (int K = 0; K < 70; ++K)
		{
			const uint32_t Own = Salt + static_cast<uint32_t>(K) * 11u;
			const float X = Wide * Throw(Own, 1u), Y = Deep * Throw(Own, 2u), W = 30.0f + 80.0f * Throw(Own, 3u), H = 18.0f + 50.0f * Throw(Own, 4u);
			On.Block(X, Y, X + W, Y + H, Paint(0.50f + 0.45f * Throw(Own, 5u), 0.10f * (Throw(Own, 6u) - 0.4f)), 0.0f, 0.75f);
			On.Block(X, Y, X + W, Y + 1.2f, Paint(0.34f));
			On.Block(X, Y, X + 1.2f, Y + H, Paint(0.34f));
		}
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const float Pool = Cloud(X, static_cast<float>(Y), 30, 22.0f, Salt + 3u);
				if (Pool > 0.62f) { const float Wet = 1.0f - 0.42f * Ease(0.62f, 0.86f, Pool); float* Dot = On.At(X, Y); Dot[0] *= Wet; Dot[1] *= Wet; Dot[2] *= Wet; }
			}
		}
		for (int K = 0; K < 62; ++K)
		{
			const uint32_t Own = Salt + 4000u + static_cast<uint32_t>(K) * 17u;
			const float X = Wide * (K + 0.7f * Throw(Own, 1u)) / 62.0f, Y = Deep * (0.10f + 0.76f * Throw(Own, 2u)), Kind = Throw(Own, 3u);
			if (Kind < 0.35f) // a lantern of glass
			{
				const float W = 13.0f + 12.0f * Throw(Own, 4u), H = 8.0f + 5.0f * Throw(Own, 5u);
				On.Shade(X + 2.0f, Y + 2.0f, X + W + 6.0f, Y + H + 6.0f, 0.5f);
				On.Block(X, Y, X + W, Y + H, { 0.090f, 0.086f, 0.078f }, 1.0f);
				for (float P = X + 1.2f; P + 3.4f < X + W; P += 4.4f) { On.Block(P, Y + 1.2f, P + 3.4f, Y + H - 1.2f, { 0.026f, 0.034f, 0.040f }, 1.0f); }
			}
			else if (Kind < 0.62f) // the head of a stair
			{
				const float W = 12.0f + 8.0f * Throw(Own, 4u), H = 12.0f;
				On.Shade(X + W * 0.7f, Y, X + W + 11.0f, Y + H + 9.0f, 0.40f);
				On.Block(X, Y, X + W, Y + H, Paint(0.95f, 0.04f));
				On.Block(X, Y + H, X + W, Y + H + 8.0f, { 0.095f, 0.080f, 0.062f }, 1.0f);
				On.Block(X + W * 0.4f, Y + H + 1.5f, X + W * 0.4f + 4.0f, Y + H + 8.0f, { 0.014f, 0.013f, 0.012f }, 1.0f);
			}
			else { Chimney(On, X, Y, 8.0f + 12.0f * Throw(Own, 4u), 14.0f, Own); }
		}
		Weather(On, Salt + 7u, 0.38f, 0.0f, 0.34f);
	}

	/** What a front is painted with: how many storeys, and how its windows stand. */
	struct FFront { int Storeys; float Window, Tall, Sill; bool bGrand; };
	/** A row of house fronts, from the eaves (its top) to the street. */
	inline void PaintFronts(FEasel& On, const FFront& Front, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep), Bay = static_cast<float>(Wide) / Bays, Storey = Deep / Front.Storeys;
		// one house after another along the street, each three to six windows broad
		std::vector<int> Ends;
		for (int B = 0; B < Bays;) { Ends.push_back(B); B += 3 + static_cast<int>(3.9f * Throw(Salt, static_cast<uint32_t>(B))); if (Bays - B < 3) { break; } }
		Ends.push_back(Bays);
		for (size_t K = 0; K + 1 < Ends.size(); ++K)
		{
			const uint32_t Own = Salt + 50u + static_cast<uint32_t>(K) * 19u;
			const float X0 = Ends[K] * Bay, X1 = Ends[K + 1] * Bay;
			const float Light = 0.62f + 0.48f * Throw(Own, 1u), Warm = 0.16f * (Throw(Own, 2u) - 0.35f);
			const float ShutTone = Throw(Own, 3u);
			const FTone Shutter = ShutTone < 0.4f ? FTone{ 0.026f, 0.034f, 0.024f } : ShutTone < 0.7f ? FTone{ 0.045f, 0.028f, 0.018f } : FTone{ 0.050f, 0.050f, 0.048f };
			const bool bShutters = !Front.bGrand && Throw(Own, 4u) < 0.55f;
			On.Block(X0, 0.0f, X1, Deep, Paint(Light, Warm));
			// where the plaster has come away the brick shows
			const float Worn = Throw(Own, 5u);
			for (int Y = 0; Y < On.Deep; ++Y)
			{
				for (int X = static_cast<int>(X0); X < static_cast<int>(X1); ++X)
				{
					const float Gone = Cloud(X, static_cast<float>(Y), 15, 11.0f, Own) * 0.7f + Cloud(X, static_cast<float>(Y), 6, 5.0f, Own + 1u) * 0.3f + 0.10f * Y / Deep;
					const float Much = Ease(0.80f - 0.16f * Worn, 0.86f - 0.16f * Worn, Gone);
					if (Much > 0.0f) { On.Dab(X, Y, FTone{ 0.074f, 0.044f, 0.032f } * ((Y % 3) == 0 ? 0.6f : 1.0f), 1.0f, 0.8f * Much); }
				}
			}
			for (int S = 0; S < Front.Storeys; ++S)
			{
				const float Top = S * Storey, Foot = Top + Storey;
				const bool bStreet = S == Front.Storeys - 1;
				// a string course under each storey, and its shade
				if (!bStreet) { On.Block(X0, Foot - 2.0f, X1, Foot - 0.4f, Paint(Light * 1.28f, Warm)); On.Shade(X0, Foot - 0.4f, X1, Foot + 1.6f, 0.62f); }
				for (int B = Ends[K]; B < Ends[K + 1]; ++B)
				{
					const uint32_t One = Own * 5u + static_cast<uint32_t>(B * 31 + S);
					const float Mid = (B + 0.5f) * Bay, W = Front.Window * Bay * 0.5f, Y1 = Foot - Front.Sill * Storey, Y0 = Y1 - Front.Tall * Storey, Glint = Throw(One, 1u);
					if (bStreet && (Front.bGrand || Throw(One, 2u) < 0.36f)) // an arch, a shop or a door
					{
						const float Half = Front.bGrand ? Bay * 0.33f : Bay * (Throw(One, 3u) < 0.5f ? 0.40f : 0.20f);
						On.Block(Mid - Half - 1.6f, Foot - Storey * 0.86f, Mid + Half + 1.6f, Foot, Paint(Light * 1.15f, Warm));
						On.Block(Mid - Half, Foot - Storey * 0.74f, Mid + Half, Foot, { 0.012f + 0.02f * Glint, 0.012f + 0.013f * Glint, 0.012f + 0.006f * Glint }, 1.0f);
						if (!Front.bGrand) { On.Block(Mid - Half - 2.0f, Foot - Storey * 0.92f, Mid + Half + 2.0f, Foot - Storey * 0.76f, Shutter * 1.2f, 1.0f); }
						continue;
					}
					if (Throw(One, 4u) < 0.04f) { continue; } // (a blind one)
					On.Block(Mid - W - 1.6f, Y0 - 1.8f, Mid + W + 1.6f, Y1 + 1.2f, Paint(Light * 1.30f, Warm)); // its frame
					On.Block(Mid - W - 2.4f, Y1 + 0.8f, Mid + W + 2.4f, Y1 + 2.4f, Paint(Light * 1.42f, Warm)); // its sill
					On.Shade(Mid - W - 2.0f, Y1 + 2.4f, Mid + W + 2.0f, Y1 + 4.4f, 0.55f);
					const bool bShut = bShutters && Throw(One, 5u) < 0.22f;
					if (bShut) { On.Block(Mid - W, Y0, Mid + W, Y1, Shutter, 1.0f); }
					else
					{
						// dark panes, some with the sky in them, the shade of the lintel along their top
						const FTone Pane = Glint > 0.80f ? FTone{ 0.060f, 0.068f, 0.076f } : FTone{ 0.010f + 0.012f * Glint, 0.012f + 0.013f * Glint, 0.014f + 0.015f * Glint };
						On.Block(Mid - W, Y0, Mid + W, Y1, Pane, 1.0f);
						On.Block(Mid - 0.6f, Y0, Mid + 0.6f, Y1, { 0.085f, 0.078f, 0.066f }, 1.0f, 0.8f);
						On.Block(Mid - W, Y0 + (Y1 - Y0) * 0.36f, Mid + W, Y0 + (Y1 - Y0) * 0.36f + 1.1f, { 0.085f, 0.078f, 0.066f }, 1.0f, 0.8f);
						On.Shade(Mid - W, Y0, Mid + W, Y0 + 2.0f, 0.4f);
						if (bShutters)
						{
							On.Block(Mid - W - 5.6f, Y0, Mid - W - 0.8f, Y1, Shutter, 1.0f);
							On.Block(Mid + W + 0.8f, Y0, Mid + W + 5.6f, Y1, Shutter, 1.0f);
						}
					}
				}
			}
			// the pipe down between two houses, and the line where they meet
			On.Block(X0 - 0.4f, 0.0f, X0 + 1.4f, Deep, { 0.022f, 0.020f, 0.018f }, 1.0f, 0.9f);
			On.Shade(X0 + 1.4f, 0.0f, X0 + 3.4f, Deep, 0.7f);
		}
		// the shade of the eaves, the cornice under it, and the street's dirt along the foot
		if (Front.bGrand) { On.Block(0.0f, 2.0f, static_cast<float>(Wide), 6.0f, Paint(1.05f, 0.04f)); }
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			const float Eaves = 1.0f - 0.62f * (1.0f - Ease(0.0f, Front.bGrand ? 13.0f : 11.0f, static_cast<float>(Y)));
			const float Foot = 1.0f - 0.42f * Ease(Deep - Storey * 1.1f, Deep, static_cast<float>(Y));
			On.Shade(0.0f, static_cast<float>(Y), static_cast<float>(Wide), Y + 1.0f, Eaves * Foot);
		}
		On.Block(0.0f, Deep - 3.0f, static_cast<float>(Wide), Deep, { 0.026f, 0.024f, 0.021f }, 1.0f, 0.75f);
		Weather(On, Salt + 7u, 0.34f, 0.40f, 0.16f);
	}

	/** A works: brick between piers, and tall iron windows of many panes, half of them blind with soot. */
	inline void PaintWorks(FEasel& On, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep), Bay = static_cast<float>(Wide) / Bays;
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const int Row = Y / 3;
				const float One = Throw(static_cast<uint32_t>((X + (Row % 2) * 3) / 6) + Salt, static_cast<uint32_t>(Row));
				On.Dab(X, Y, Paint((0.62f + 0.42f * One) * (Y % 3 == 2 ? 0.80f : 1.0f), 0.06f));
			}
		}
		for (int B = 0; B < Bays; ++B)
		{
			const float X = B * Bay;
			On.Block(X - 2.6f, 0.0f, X + 2.6f, Deep, Paint(1.02f, 0.08f));
			On.Shade(X + 2.6f, 0.0f, X + 5.2f, Deep, 0.6f);
			for (int S = 0; S < 2; ++S)
			{
				const float Y0 = Deep * (0.12f + 0.46f * S), Y1 = Y0 + Deep * 0.33f, X0 = X + 7.0f, X1 = X + Bay - 5.0f;
				On.Block(X0 - 1.4f, Y1, X1 + 1.4f, Y1 + 2.0f, Paint(1.35f));
				On.Block(X0, Y0, X1, Y1, { 0.020f, 0.019f, 0.018f }, 1.0f);
				for (int J = 0; J < 5; ++J)
				{
					for (int I = 0; I < 4; ++I)
					{
						const float Pane = Throw(Salt + static_cast<uint32_t>(B * 41 + S * 7), static_cast<uint32_t>(J * 5 + I)), PX = (X1 - X0) / 4.0f, PY = (Y1 - Y0) / 5.0f;
						const FTone Glass = Pane < 0.12f ? FTone{ 0.004f, 0.004f, 0.004f } : FTone{ 0.030f + 0.045f * Pane, 0.034f + 0.046f * Pane, 0.034f + 0.040f * Pane };
						On.Block(X0 + I * PX + 0.5f, Y0 + J * PY + 0.5f, X0 + (I + 1) * PX - 0.5f, Y0 + (J + 1) * PY - 0.5f, Glass, 1.0f);
					}
				}
			}
		}
		On.Block(0.0f, 1.0f, static_cast<float>(Wide), 4.0f, Paint(1.2f, 0.05f));
		On.Shade(0.0f, 4.0f, static_cast<float>(Wide), 9.0f, 0.55f);
		On.Shade(0.0f, Deep - 10.0f, static_cast<float>(Wide), Deep, 0.6f);
		Weather(On, Salt + 7u, 0.45f, 0.45f, 0.18f);
	}

	/** A street, kerb to kerb: setts worn smooth where the wheels go, dirt along the gutters. */
	inline void PaintPaving(FEasel& On, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep);
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			const float Over = (Y + 0.5f) / Deep, Edge = std::fabs(Over - 0.5f) * 2.0f;
			const float Track = std::exp(-std::pow((std::fabs(Over - 0.5f) - 0.17f) / 0.055f, 2.0f));
			for (int X = 0; X < Wide; ++X)
			{
				const int Row = Y / 4;
				const float One = Throw(static_cast<uint32_t>((X + (Row % 2) * 2) / 4) + Salt, static_cast<uint32_t>(Row));
				const float Joint = (Y % 4 == 3 || (X + (Row % 2) * 2) % 4 == 3) ? 0.66f : 1.0f;
				const float Mud = Cloud(X, static_cast<float>(Y), 36, 20.0f, Salt + 9u);
				On.Dab(X, Y, Paint((0.52f + 0.34f * One + 0.16f * Track) * Joint, 0.03f));
				On.Dab(X, Y, { 0.050f, 0.041f, 0.029f }, 1.0f, 0.62f * Ease(0.48f, 0.80f, Mud + 0.22f * Edge));
			}
		}
		Weather(On, Salt + 7u, 0.35f, 0.0f, 0.25f);
	}

	/** Dressed stone, metal or timber: hardly any pattern, only courses, soot and rain. */
	inline void PaintStone(FEasel& On, uint32_t Salt)
	{
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const int Row = Y / 8;
				const float One = Throw(static_cast<uint32_t>((X + (Row % 2) * 9) / 18) + Salt, static_cast<uint32_t>(Row));
				On.Dab(X, Y, Paint((0.76f + 0.22f * One) * (Y % 8 == 7 ? 0.80f : 1.0f), 0.05f));
			}
		}
		Weather(On, Salt + 7u, 0.42f, 0.42f, 0.14f);
	}

	/** A garden or a park, hedge to hedge: rough grass, beds of this and that dug across it, and a path of cinders. */
	inline void PaintGarden(FEasel& On, uint32_t Salt)
	{
		const float Deep = static_cast<float>(On.Deep);
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const float Tuft = 0.6f * Cloud(X, static_cast<float>(Y), 22, 12.0f, Salt) + 0.4f * Cloud(X, static_cast<float>(Y), 6, 5.0f, Salt + 1u);
				On.Dab(X, Y, Paint(0.62f + 0.55f * Tuft, 0.10f * (Tuft - 0.4f)));
			}
		}
		for (float X = 0.0f; X < Wide - 20.0f;)
		{
			const uint32_t Own = Salt + 40u + static_cast<uint32_t>(X);
			const float Broad = 12.0f + 26.0f * Throw(Own, 1u), Kind = Throw(Own, 2u);
			if (Kind < 0.55f)
			{
				const float Y0 = Deep * (Throw(Own, 3u) < 0.5f ? 0.12f : 0.52f), Y1 = Y0 + Deep * 0.36f;
				const FTone Bed = Kind < 0.2f ? FTone{ 0.040f, 0.030f, 0.021f } : Kind < 0.4f ? FTone{ 0.036f, 0.046f, 0.020f } : FTone{ 0.060f, 0.055f, 0.028f };
				On.Block(X + 1.5f, Y0, X + Broad - 1.5f, Y1, Bed, 1.0f, 0.85f);
				for (float Row = X + 3.0f; Row < X + Broad - 3.0f; Row += 3.4f) { On.Shade(Row, Y0 + 1.0f, Row + 1.2f, Y1 - 1.0f, 0.6f); }
			}
			X += Broad;
		}
		On.Block(0.0f, Deep * 0.485f, static_cast<float>(Wide), Deep * 0.485f + 2.4f, { 0.062f, 0.054f, 0.043f }, 1.0f, 0.75f);
		On.Block(0.0f, 0.0f, static_cast<float>(Wide), 2.6f, { 0.014f, 0.019f, 0.010f }, 1.0f);
		On.Block(0.0f, Deep - 2.6f, static_cast<float>(Wide), Deep, { 0.014f, 0.019f, 0.010f }, 1.0f);
		Weather(On, Salt + 7u, 0.35f, 0.0f, 0.25f);
	}

	/** Leaves, for the trees of the squares and gardens: light on their tufts, dark between. */
	inline void PaintLeaves(FEasel& On, uint32_t Salt)
	{
		for (int Y = 0; Y < On.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const float Tuft = 0.55f * Cloud(X, static_cast<float>(Y), 11, 9.0f, Salt) + 0.45f * Cloud(X, static_cast<float>(Y), 5, 4.0f, Salt + 1u);
				On.Dab(X, Y, Paint(0.22f + 1.15f * Ease(0.30f, 0.80f, Tuft), 0.05f));
			}
		}
	}

	/** A linear light as the sheet keeps it. */
	inline uint8_t Kept(float Light)
	{
		const float C = std::min(1.0f, std::max(0.0f, Light));
		return static_cast<uint8_t>((C <= 0.0031308f ? 12.92f * C : 1.055f * std::pow(C, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f);
	}

	/** One strip, painted into the sheet (Wide by High, red, green, blue, alpha a dot). The strips are painted side by side. */
	inline void PaintStrip(EStrip Which, std::vector<uint8_t>& Sheet)
	{
		const FStrip Where = StripOf(Which);
		FEasel On(Where.Deep);
		switch (Which)
		{
		case EStrip::Tiles: PaintRoofs(On, false, 1000u); break;
		case EStrip::Slates: PaintRoofs(On, true, 2000u); break;
		case EStrip::Flat: PaintFlat(On, 3000u); break;
		case EStrip::House: PaintFronts(On, FFront{ HouseStoreys, 0.30f, 0.52f, 0.20f, false }, 4000u); break;
		case EStrip::Grand: PaintFronts(On, FFront{ GrandStoreys, 0.34f, 0.60f, 0.18f, true }, 5000u); break;
		case EStrip::Works: PaintWorks(On, 6000u); break;
		case EStrip::Paving: PaintPaving(On, 7000u); break;
		case EStrip::Stone: PaintStone(On, 8000u); break;
		case EStrip::Leaf: PaintLeaves(On, 9000u); break;
		default: PaintGarden(On, 10000u); break;
		}
		for (int Y = 0; Y < Where.Deep; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const float* Dot = On.At(X, Y);
				uint8_t* Out = &Sheet[(static_cast<size_t>(Where.Top + Y) * Wide + static_cast<size_t>(X)) * 4];
				Out[0] = Kept(Dot[0]); Out[1] = Kept(Dot[1]); Out[2] = Kept(Dot[2]);
				Out[3] = static_cast<uint8_t>(std::min(1.0f, std::max(0.0f, Dot[3])) * 255.0f + 0.5f);
			}
		}
	}
	constexpr int Strips = 10;

	/**
	 * The sheet as it is seen from farther and farther off, each level half the last. They stop at a sixty-fourth of it, where
	 * a strip is still a dot or two deep and does not run into the next one. A town seen from high up is a speck of roofs in
	 * dark woods and has to be found at a glance, so the levels grow lighter: windows and soot, which make it real close to,
	 * would only make it dim from there.
	 */
	constexpr int Levels = 6;
	constexpr float LiftOf[Levels] = { 1.0f, 1.0f, 1.10f, 1.28f, 1.60f, 2.0f };
	inline float Open(uint8_t Byte) { return std::pow(static_cast<float>(Byte) / 255.0f, 2.2f); }
	/** The next level after a Long by Deep one that is number Level. */
	inline void Smaller(const std::vector<uint8_t>& From, int Long, int Deep, int Level, std::vector<uint8_t>& Out)
	{
		const int HalfLong = Long / 2, HalfDeep = Deep / 2;
		const float By = LiftOf[Level + 1] / LiftOf[Level];
		float Table[256];
		for (int K = 0; K < 256; ++K) { Table[K] = Open(static_cast<uint8_t>(K)); }
		Out.assign(static_cast<size_t>(HalfLong) * static_cast<size_t>(HalfDeep) * 4, 0);
		for (int Y = 0; Y < HalfDeep; ++Y)
		{
			for (int X = 0; X < HalfLong; ++X)
			{
				float Sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				for (int K = 0; K < 4; ++K)
				{
					const uint8_t* Dot = &From[(static_cast<size_t>(Y * 2 + K / 2) * static_cast<size_t>(Long) + static_cast<size_t>(X * 2 + K % 2)) * 4];
					Sum[0] += Table[Dot[0]]; Sum[1] += Table[Dot[1]]; Sum[2] += Table[Dot[2]]; Sum[3] += static_cast<float>(Dot[3]);
				}
				uint8_t* Dot = &Out[(static_cast<size_t>(Y) * static_cast<size_t>(HalfLong) + static_cast<size_t>(X)) * 4];
				Dot[0] = Kept(Sum[0] * 0.25f * By); Dot[1] = Kept(Sum[1] * 0.25f * By); Dot[2] = Kept(Sum[2] * 0.25f * By);
				Dot[3] = static_cast<uint8_t>(Sum[3] * 0.25f + 0.5f);
			}
		}
	}

	// ---- The ground a town stands on.

	/** A house's plot, in map units: its middle, and how far it reaches. */
	struct FPlot { double X, Y, Reach; };
	/** How far beyond its last plots a town's trodden, sooty ground runs out into the fields, in map units. */
	constexpr double Apron = 2.6;
	/**
	 * The town's own ground, darker than the fields it was built on. Over a net of Along by Over knots, Cell map units
	 * apart, the first of them the net's knot (I0, J0): how dark each lies (0 to 1), by how near a house stands, ragged
	 * where it ends. What Dark holds already is kept where it is darker. Knots are counted from the map's corner, so that
	 * two nets that meet agree along their edge.
	 */
	inline void Trodden(const FPlot& Of, double Cell, int I0, int J0, int Along, int Over, float* Dark)
	{
		const double Out = Of.Reach + Apron;
		const int West = std::max(I0, static_cast<int>(std::floor((Of.X - Out) / Cell))), East = std::min(I0 + Along - 1, static_cast<int>(std::ceil((Of.X + Out) / Cell)));
		const int North = std::max(J0, static_cast<int>(std::floor((Of.Y - Out) / Cell))), South = std::min(J0 + Over - 1, static_cast<int>(std::ceil((Of.Y + Out) / Cell)));
		for (int J = North; J <= South; ++J)
		{
			for (int I = West; I <= East; ++I)
			{
				const double DX = I * Cell - Of.X, DY = J * Cell - Of.Y;
				const float Rag = Throw(static_cast<uint32_t>(I + 40000), static_cast<uint32_t>(J + 40000));
				const float Far = static_cast<float>((std::sqrt(DX * DX + DY * DY) - Of.Reach) / Apron) + 0.45f * (Rag - 0.4f);
				float& Here = Dark[static_cast<size_t>(J - J0) * static_cast<size_t>(Along) + static_cast<size_t>(I - I0)];
				Here = std::max(Here, 1.0f - Ease(-0.1f, 0.95f, Far));
			}
		}
	}
}
