#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * (Release 2, tc.Map.TrueSmoke; Brian, 24 December 2026, of all the game's graphics: "Make it look great"; of a fire at
 * sea the night before: "The smoke needs to be more realistic though", "The way it interactions with fire".) THE CAMPAIGN
 * MAP'S SMOKE AS SMOKE. Every puff was a soft disc of one flat grey, and a chimney's smoke, a burning depot's and a
 * wreck's read as a smear on the lens. Here a puff is one of a sheet of shapes, painted once when the map opens: a lump
 * of billows heaped on each other, lit from the lamp's side and dark in its folds and underneath; torn further open the
 * older it is; and tongues of flame for its foot. A plume is a dozen of them: it leaves thick and fast, leans over with
 * the wind, swells, tears and thins away, and over a fire its underside is lit red. Plain numbers without Unreal, so
 * that Tools/true_land can draw it.
 */
namespace TheaterMapSmoke
{
	constexpr int Across = 4, Down = 4, CellSide = 256; // the sheet: rows of fresh, spread and torn smoke, and one of flames
	constexpr float Thicker = 1.35f; // what the flak's material is told to make of a picture's thickness: a flame's heart lets nothing through
	enum ERow { Fresh = 0, Spread = 1, Torn = 2, Flame = 3 };

	inline float Throw(uint32_t A, uint32_t B)
	{
		uint32_t H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u) * 0x85EBCA77u;
		H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 12; H *= 0x297A2D39u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFF) / 16777216.0f;
	}
	inline float Ease(float A, float B, float X) { const float T = X <= A ? 0.0f : X >= B ? 1.0f : (X - A) / (B - A); return T * T * (3.0f - 2.0f * T); }
	inline float Uneven(float X, float Y, uint32_t Seed)
	{
		const float FX = std::floor(X), FY = std::floor(Y), U = Ease(0.0f, 1.0f, X - FX), V = Ease(0.0f, 1.0f, Y - FY);
		auto At = [&](int I, int J) { return Throw(static_cast<uint32_t>(static_cast<int>(FX) + I + 4096) * 7919u + Seed, static_cast<uint32_t>(static_cast<int>(FY) + J + 4096)); };
		const float Top = At(0, 0) + (At(1, 0) - At(0, 0)) * U, Low = At(0, 1) + (At(1, 1) - At(0, 1)) * U;
		return Top + (Low - Top) * V;
	}
	inline float Layered(float X, float Y, uint32_t Seed) { return 0.5f * Uneven(X, Y, Seed) + 0.27f * Uneven(2.03f * X, 2.03f * Y, Seed + 11u) + 0.15f * Uneven(4.1f * X, 4.1f * Y, Seed + 23u) + 0.08f * Uneven(8.3f * X, 8.3f * Y, Seed + 37u); }

	/** One lump of smoke: how light each point of it is (0 to 1) and how thick (0 to 1). X runs right and Y down, -1 to 1. */
	inline void PaintPuff(int Row, uint32_t Seed, std::vector<float>& Light, std::vector<float>& Thick)
	{
		const int N = CellSide;
		Light.assign(static_cast<size_t>(N) * N, 0.0f);
		Thick.assign(static_cast<size_t>(N) * N, 0.0f);
		std::vector<float> High(static_cast<size_t>(N) * N, -9.0f), NX(High.size(), 0.0f), NY(High.size(), 0.0f), Deep(High.size(), 0.0f);
		// Billows: a few great ones, and on each of them many small.
		struct FBall { float X, Y, Z, R; };
		std::vector<FBall> Balls;
		const int Great = Row == Fresh ? 7 : Row == Spread ? 9 : 10;
		const float Out = Row == Fresh ? 0.34f : Row == Spread ? 0.42f : 0.50f, Size = Row == Fresh ? 0.36f : Row == Spread ? 0.30f : 0.23f;
		for (int G = 0; G < Great; ++G)
		{
			const uint32_t Own = Seed * 131u + static_cast<uint32_t>(G) * 17u;
			const float Turn = 6.2831853f * (static_cast<float>(G) / Great + 0.12f * Throw(Own, 1u)), Far = G == 0 ? 0.0f : Out * (0.45f + 0.62f * Throw(Own, 2u));
			const FBall Big{ Far * std::cos(Turn), Far * std::sin(Turn), 0.30f * (Throw(Own, 3u) - 0.4f), Size * (0.75f + 0.5f * Throw(Own, 4u)) };
			Balls.push_back(Big);
			const int Small = Row == Torn ? 9 : 13;
			for (int S = 0; S < Small; ++S)
			{
				const float A = 6.2831853f * Throw(Own, 20u + static_cast<uint32_t>(S)), Lift = 2.0f * Throw(Own, 50u + static_cast<uint32_t>(S)) - 0.7f;
				const float Ring = std::sqrt(std::max(0.0f, 1.0f - Lift * Lift)), R = Big.R * (0.24f + 0.32f * Throw(Own, 80u + static_cast<uint32_t>(S)));
				const FBall On{ Big.X + 0.86f * Big.R * Ring * std::cos(A), Big.Y + 0.86f * Big.R * Ring * std::sin(A), Big.Z + 0.86f * Big.R * Lift, R };
				Balls.push_back(On);
				for (uint32_t T = 0; T < 6u; ++T)
				{
					const uint32_t Mite = Own * 53u + static_cast<uint32_t>(S) * 7u + T;
					const float B = 6.2831853f * Throw(Mite, 1u), L2 = 1.7f * Throw(Mite, 2u) - 0.6f, W = std::sqrt(std::max(0.0f, 1.0f - L2 * L2));
					Balls.push_back(FBall{ On.X + 0.88f * R * W * std::cos(B), On.Y + 0.88f * R * W * std::sin(B), On.Z + 0.88f * R * L2, R * (0.28f + 0.30f * Throw(Mite, 3u)) });
				}
			}
		}
		// (no billow is a ball: the air folds the whole heap, broadly and finely, before it is looked at)
		std::vector<float> FoldX(High.size()), FoldY(High.size()), Swell(High.size());
		const float Broadly = Row == Torn ? 0.26f : 0.17f, Finely = Row == Torn ? 0.10f : 0.065f;
		for (int J = 0; J < N; ++J)
		{
			for (int I = 0; I < N; ++I)
			{
				const size_t At = static_cast<size_t>(J) * N + I;
				const float X = (I + 0.5f) / N * 2.0f - 1.0f, Y = (J + 0.5f) / N * 2.0f - 1.0f;
				FoldX[At] = X + Broadly * (Uneven(X * 3.1f, Y * 3.1f, Seed + 201u) - 0.5f) + Finely * (Layered(X * 9.0f, Y * 9.0f, Seed + 211u) - 0.5f);
				FoldY[At] = Y + Broadly * (Uneven(X * 3.1f, Y * 3.1f, Seed + 203u) - 0.5f) + Finely * (Layered(X * 9.0f, Y * 9.0f, Seed + 217u) - 0.5f);
				Swell[At] = 0.80f + 0.42f * Layered(X * 6.0f, Y * 6.0f, Seed);
			}
		}
		for (const FBall& B : Balls)
		{
			const int X0 = std::max(0, static_cast<int>((B.X - (B.R * 1.25f + 0.13f) + 1.0f) * 0.5f * N)), X1 = std::min(N - 1, static_cast<int>((B.X + (B.R * 1.25f + 0.13f) + 1.0f) * 0.5f * N));
			const int Y0 = std::max(0, static_cast<int>((B.Y - (B.R * 1.25f + 0.13f) + 1.0f) * 0.5f * N)), Y1 = std::min(N - 1, static_cast<int>((B.Y + (B.R * 1.25f + 0.13f) + 1.0f) * 0.5f * N));
			for (int J = Y0; J <= Y1; ++J)
			{
				for (int I = X0; I <= X1; ++I)
				{
					const size_t At = static_cast<size_t>(J) * N + I;
					const float R = B.R * Swell[At], DX = FoldX[At] - B.X, DY = FoldY[At] - B.Y, In = R * R - DX * DX - DY * DY;
					if (In <= 0.0f) { continue; }
					const float H = std::sqrt(In);
					Deep[At] += H;
					if (B.Z + H > High[At]) { High[At] = B.Z + H; NX[At] = DX / R; NY[At] = DY / R; }
				}
			}
		}
		// The lamp stands up on the left and somewhat before the picture: folds away from it, and what lies behind a taller billow, are dark.
		constexpr float LX = -0.62f, LY = -0.58f, LZ = 0.53f;
		for (int J = 0; J < N; ++J)
		{
			for (int I = 0; I < N; ++I)
			{
				const size_t At = static_cast<size_t>(J) * N + I;
				if (Deep[At] <= 0.0f) { continue; }
				const float X = (I + 0.5f) / N * 2.0f - 1.0f, Y = (J + 0.5f) / N * 2.0f - 1.0f;
				const float NZ = std::sqrt(std::max(0.0f, 1.0f - NX[At] * NX[At] - NY[At] * NY[At]));
				float Seen = 0.0f, Fold = 0.0f;
				for (int S = 1; S <= 10; ++S)
				{
					const float Far = 0.032f * S;
					const int BI = static_cast<int>((X + LX * Far * 1.25f + 1.0f) * 0.5f * N), BJ = static_cast<int>((Y + LY * Far * 1.25f + 1.0f) * 0.5f * N);
					if (BI < 0 || BJ < 0 || BI >= N || BJ >= N) { break; }
					const float Over = High[static_cast<size_t>(BJ) * N + BI] - (High[At] + LZ * Far * 1.25f);
					Seen = std::max(Seen, Over);
				}
				for (int S = 0; S < 8; ++S)
				{
					const float A = 0.7853982f * S;
					const int BI = std::min(N - 1, std::max(0, I + static_cast<int>(9.0f * std::cos(A)))), BJ = std::min(N - 1, std::max(0, J + static_cast<int>(9.0f * std::sin(A))));
					Fold += std::max(0.0f, High[static_cast<size_t>(BJ) * N + BI] - High[At]);
				}
				const float Face = std::max(0.0f, 0.30f + 0.70f * (NX[At] * LX + NY[At] * LY + NZ * LZ));
				const float Shade = 1.0f / (1.0f + 5.5f * std::max(0.0f, Seen)), Crease = 1.0f / (1.0f + 0.95f * Fold);
				const float Sky = 0.5f + 0.5f * (-NY[At] * 0.7f + NZ * 0.5f);
				const float Fine = 0.80f + 0.40f * Layered(X * 15.0f, Y * 15.0f, Seed + 77u);
				// (and the heap as a whole has a light side and a dark one, or it is a flat thing with a pattern on it)
				const float Whole = 0.62f + 0.52f * Ease(-0.75f, 0.65f, (X * LX + Y * LY) / 0.85f);
				Light[At] = std::min(1.0f, (0.80f * Face * Shade + 0.22f * Sky) * (0.28f + 0.72f * Crease) * Fine * Whole);
				// How thick: nothing at the rim, torn into by the wind, more so the older it is.
				const float Rag = Layered(X * 4.2f + 3.0f, Y * 4.2f, Seed + 5u), Bite = Row == Fresh ? 0.10f : Row == Spread ? 0.34f : 0.62f;
				float K = Deep[At] * (Row == Fresh ? 1.7f : Row == Spread ? 1.05f : 0.80f);
				K *= Ease(Bite - 0.16f, Bite + 0.22f, Rag + 0.16f * (1.0f - std::sqrt(X * X + Y * Y)));
				K *= 1.0f - Ease(0.72f, 0.98f, std::sqrt(X * X + Y * Y));
				Thick[At] = 1.0f - std::exp(-K);
			}
		}
		// (smoke has no hard edge inside it either: the light is let run a little from each point to the next)
		for (int Pass = 0; Pass < (Row == Fresh ? 2 : 4); ++Pass)
		{
			const std::vector<float> Hard = Light;
			for (int J = 1; J + 1 < N; ++J)
			{
				for (int I = 1; I + 1 < N; ++I)
				{
					const size_t At = static_cast<size_t>(J) * N + I;
					float Sum = 0.0f, Weight = 0.0f;
					for (int DJ = -1; DJ <= 1; ++DJ)
					{
						for (int DI = -1; DI <= 1; ++DI)
						{
							const size_t By = At + static_cast<size_t>(static_cast<ptrdiff_t>(DJ) * N + DI);
							if (Deep[By] > 0.0f) { const float W = DI == 0 && DJ == 0 ? 2.0f : 1.0f; Sum += W * Hard[By]; Weight += W; }
						}
					}
					Light[At] = Weight > 0.0f ? Sum / Weight : 0.0f;
				}
			}
		}
	}

	/** One tongue of flame, its foot at the cell's lower edge: white-yellow in the heart, orange, then a dark red torn edge. */
	inline void PaintFlame(uint32_t Seed, int I, int J, float (&Out)[4])
	{
		const float X = (I + 0.5f) / CellSide * 2.0f - 1.0f, Up = 1.0f - (J + 0.5f) / CellSide;
		// (three tongues run together at the foot and part above, each bent its own way)
		float Heat = 0.0f;
		for (uint32_t T = 0; T < 3u; ++T)
		{
			const float Tall = 0.62f + 0.34f * Throw(Seed, T * 9u + 1u), Foot = 0.52f * (static_cast<float>(T) - 1.0f) * (0.6f + 0.5f * Throw(Seed, T * 9u + 2u));
			const float Bend = Foot * (1.0f - 0.4f * Up) + 0.20f * std::sin(6.5f * Up + 6.28f * Throw(Seed, T * 9u + 3u)) * Up + 0.22f * (Layered(3.0f * Up + 7.0f * T, 1.0f, Seed) - 0.5f);
			const float Rise = Up / Tall, Half = 0.40f * std::pow(std::max(0.0f, 1.0f - Rise), 0.75f) * (0.55f + 0.9f * Ease(0.0f, 0.22f, Up)) ;
			if (Half <= 0.004f) { continue; }
			Heat = std::max(Heat, (1.0f - std::fabs(X - Bend) / Half) * (1.0f - 0.55f * Rise));
		}
		const float Tear = Layered(X * 5.0f, Up * 3.2f, Seed + 3u);
		Heat = std::max(0.0f, Heat * 1.25f - 0.75f * std::max(0.0f, Tear - 0.42f) - 0.05f) * Ease(0.0f, 0.26f, Up + 0.10f * (Layered(X * 4.0f, 2.0f, Seed + 9u) - 0.5f)) * (1.0f - Ease(0.62f, 0.96f, std::fabs(X)));
		Out[0] = std::min(1.0f, 0.55f + 1.6f * Heat);
		Out[1] = std::min(1.0f, 0.10f + 1.25f * Heat * Heat + 0.55f * Heat);
		Out[2] = std::min(1.0f, 0.02f + 1.1f * Heat * Heat * Heat);
		Out[3] = Ease(0.02f, 0.30f, Heat);
	}

	/** The sheet, red, green, blue and alpha a byte each, its colours as a picture file keeps them. */
	inline void PaintCell(int Cell, std::vector<uint8_t>& Sheet)
	{
		const int Row = Cell / Across, Column = Cell % Across, Wide = Across * CellSide;
		auto Byte = [](float V) { return static_cast<uint8_t>(std::min(std::max(V, 0.0f), 1.0f) * 255.0f + 0.5f); };
		auto Picture = [](float V) { return V <= 0.0031308f ? 12.92f * V : 1.055f * std::pow(V, 1.0f / 2.4f) - 0.055f; };
		std::vector<float> Light, Thick;
		if (Row != Flame) { PaintPuff(Row, static_cast<uint32_t>(Cell) * 7u + 3u, Light, Thick); }
		for (int J = 0; J < CellSide; ++J)
		{
			for (int I = 0; I < CellSide; ++I)
			{
				uint8_t* Out = &Sheet[(static_cast<size_t>(Row * CellSide + J) * Wide + Column * CellSide + I) * 4];
				if (Row == Flame)
				{
					float Fire[4];
					PaintFlame(static_cast<uint32_t>(Column) * 31u + 5u, I, J, Fire);
					for (int C = 0; C < 4; ++C) { Out[C] = Byte(C < 3 ? Picture(Fire[C]) : Fire[C]); }
					continue;
				}
				const size_t At = static_cast<size_t>(J) * CellSide + I;
				const uint8_t L = Byte(Picture(Light[At]));
				Out[0] = Out[1] = Out[2] = L;
				Out[3] = Byte(Thick[At]);
			}
		}
	}

	/**
	 * The sheet's next smaller copy, averaged as light and over what is smoke: a dot with none in it is black, and counted
	 * in it put a dark line round every puff seen from far off.
	 */
	inline void Smaller(const std::vector<uint8_t>& From, int Side, std::vector<uint8_t>& To)
	{
		struct FLit { float Of[256]; FLit() { for (int V = 0; V < 256; ++V) { const float C = static_cast<float>(V) / 255.0f; Of[V] = C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f); } } };
		static const FLit Lit;
		const int Half = std::max(1, Side / 2);
		To.assign(static_cast<size_t>(Half) * Half * 4, 0);
		for (int J = 0; J < Half; ++J)
		{
			for (int I = 0; I < Half; ++I)
			{
				float Sum[3] = {}, All = 0.0f, Alpha = 0.0f;
				for (int K = 0; K < 4; ++K)
				{
					const uint8_t* Dot = &From[(static_cast<size_t>(std::min(Side - 1, 2 * J + K / 2)) * Side + static_cast<size_t>(std::min(Side - 1, 2 * I + K % 2))) * 4];
					const float W = static_cast<float>(Dot[3]) + 0.01f;
					for (int C = 0; C < 3; ++C) { Sum[C] += W * Lit.Of[Dot[C]]; }
					All += W;
					Alpha += static_cast<float>(Dot[3]);
				}
				uint8_t* Out = &To[(static_cast<size_t>(J) * Half + I) * 4];
				for (int C = 0; C < 3; ++C)
				{
					const float V = Sum[C] / All;
					Out[C] = static_cast<uint8_t>(std::min(255.0f, 255.0f * (V <= 0.0031308f ? 12.92f * V : 1.055f * std::pow(V, 1.0f / 2.4f) - 0.055f) + 0.5f));
				}
				Out[3] = static_cast<uint8_t>(Alpha / 4.0f + 0.5f);
			}
		}
	}

	/** What a plume rises from, and what it is. */
	struct FPlume
	{
		double Big = 1.0;      // its measure: a chimney's mouth is a fifth of this across
		double Rise = 4.0, Lean = 3.4; // how high it climbs in its life and how far the wind carries it, in Bigs
		double Life = 8.0;     // seconds
		int Count = 11;
		float Dense = 0.9f;
		float Fire = 0.0f;     // 0 to 1: how much fire is under it
		float Wear = 1.0f;     // how soon the wind tears it: a chimney's thin smoke 1, burning oil's half of that
		float Colour[3] = { 0.30f, 0.29f, 0.28f };
		double Full = 1.0;     // 0 to 1: how much of every second puff is drawn (from far off half of them are enough)
		uint32_t Seed = 1;
		double Out = 0.0;      // seconds since the fire went out: what had risen by then drifts on, and no more comes after it
	};
	/** A chimney's grey smoke; a wreck's that still smoulders; and burning oil's or a burning store's, black and lit from below. All of one measure: Big is set by who draws them. */
	inline FPlume Chimney() { FPlume Of; Of.Rise = 3.8; Of.Lean = 3.6; Of.Life = 9.0; Of.Count = 13; Of.Dense = 1.0f; Of.Colour[0] = 0.36f; Of.Colour[1] = 0.345f; Of.Colour[2] = 0.33f; return Of; }
	inline FPlume Smoulder() { FPlume Of; Of.Rise = 4.2; Of.Lean = 3.8; Of.Life = 9.0; Of.Count = 13; Of.Dense = 0.95f; Of.Wear = 0.75f; Of.Colour[0] = 0.13f; Of.Colour[1] = 0.12f; Of.Colour[2] = 0.112f; return Of; }
	inline FPlume Burning() { FPlume Of; Of.Rise = 4.8; Of.Lean = 3.6; Of.Life = 12.0; Of.Count = 20; Of.Dense = 1.0f; Of.Fire = 0.6f; Of.Wear = 0.55f; Of.Colour[0] = 0.075f; Of.Colour[1] = 0.069f; Of.Colour[2] = 0.064f; return Of; }

	/**
	 * How a puff of this age is shared among the sheet's three states of smoke, from one into the next by crossing over,
	 * never by a jump. (Worn: its age, 0 to 1, times how soon the wind tears it.)
	 */
	inline void States(float Worn, float (&Shares)[3])
	{
		const float ToSpread = Ease(0.20f, 0.42f, Worn), ToTorn = Ease(0.52f, 0.80f, Worn);
		Shares[Fresh] = 1.0f - ToSpread;
		Shares[Spread] = ToSpread * (1.0f - ToTorn);
		Shares[Torn] = ToTorn;
	}
	/**
	 * A plume at one moment, the oldest of its smoke first. `Puff(up, along, sway, half, turn, cell, rgb, alpha)`: how far
	 * the puff's middle stands above the mouth, down the wind and across it, half its breadth, how far it is turned
	 * (radians), which cell of the sheet, its paint and how much of it is left.
	 */
	template <class TPuff>
	void Plume(const FPlume& Of, double Now, TPuff&& Puff)
	{
		const double Beat = Now * Of.Count / Of.Life + 7.31 * Throw(Of.Seed, 1u) * Of.Count;
		const int64_t First = static_cast<int64_t>(std::floor(Beat));
		const double On = Beat - std::floor(Beat);
		for (int K = Of.Count - 1; K >= 0; --K)
		{
			const double Second = ((First - K) & 1) != 0 ? Of.Full : 1.0; // (told by the puff, not by its place in the plume: a puff keeps its share as it rises)
			if (Second < 0.02) { continue; }
			const double Age = (K + On) / Of.Count; // 0 as it leaves the mouth, 1 when it is gone
			if (Age * Of.Life < Of.Out) { continue; }
			const uint32_t Own = Of.Seed * 977u + static_cast<uint32_t>((First - K) & 0x7FFFFFFF);
			// (fast out of the mouth and slower as it cools; the wind takes it as it slows)
			const double Up = Of.Rise * Of.Big * (1.0 - std::pow(1.0 - Age, 1.7)), Along = Of.Lean * Of.Big * std::pow(Age, 1.35);
			const double Sway = 0.34 * Of.Big * Age * (2.0 * Throw(Own, 3u) - 1.0) + 0.10 * Of.Big * Age * std::sin(0.7 * Now + 2.4 * static_cast<double>((First - K) % 4096));
			const double Half = Of.Big * (0.26 + 1.15 * std::pow(Age, 0.8)) * (0.86 + 0.32 * Throw(Own, 4u)) * (1.0 + 0.12 * (1.0 - Of.Full));
			const double Turn = 1.1 * (Throw(Own, 5u) - 0.5) + 0.5 * Age * (Throw(Own, 6u) - 0.5); // (little: the light on it is painted, and must stay on the lamp's side)
			const float Left = Of.Dense * static_cast<float>(Second) * Ease(0.0f, 0.05f, static_cast<float>(Age)) * std::pow(static_cast<float>(1.0 - Age), 0.85f * Of.Wear);
			// Its underside glows over a fire, and that is soon gone; and smoke pales as it thins.
			const float Lit = Of.Fire * std::exp(-11.0f * static_cast<float>(Age)), Pale = 1.0f + 0.55f * static_cast<float>(Age) * Of.Wear;
			const float Ink[3] = { Of.Colour[0] * Pale + 1.00f * Lit, Of.Colour[1] * Pale + 0.30f * Lit, Of.Colour[2] * Pale + 0.05f * Lit };
			const int Column = static_cast<int>(Own % Across);
			float Shares[3];
			States(static_cast<float>(Age) * Of.Wear, Shares);
			for (int Row = 0; Row < 3; ++Row)
			{
				if (Left * Shares[Row] > 0.015f) { Puff(Up, Along, Sway, Half * (Row == Torn ? 1.12 : 1.0), Turn, Row * Across + Column, Ink, Left * Shares[Row]); }
			}
		}
	}

	/**
	 * The flames at a fire's foot at one moment: seven tongues that leap, tear off and die, each a new one every beat, the
	 * middle ones tallest. `Tongue(side, back, up, half its breadth, half its height, turn, cell, alpha)`, in the fire's own
	 * measure: how far its middle stands to the right as the eye sees it, to the north, and above the foot.
	 */
	template <class TTongue>
	void Flames(double Now, int64_t Seed, TTongue&& Tongue)
	{
		for (int T = 0; T < 7; ++T)
		{
			const double Beat = Now * 2.4 + T / 7.0 + static_cast<double>(Seed) * 0.37, On = Beat - std::floor(Beat);
			const int64_t Own = (static_cast<int64_t>(std::floor(Beat)) * 7 + T * 3 + Seed) & 0x7FFFFFFF;
			const double At = ((T * 3) % 7 - 3) / 3.0, Middle = 1.0 - 0.55 * At * At;
			const double High = (0.42 + 0.030 * static_cast<double>((Own * 37) % 10)) * (0.72 + 0.5 * On) * Middle * 1.25;
			const double Aside = At * 0.52 + 0.14 * (static_cast<double>((Own * 13) % 10) / 10.0 - 0.5);
			const double Left = std::min(1.0, 3.2 * On) * std::min(1.0, 2.6 * (1.0 - On));
			Tongue(Aside, T % 2 != 0 ? 0.34 : -0.12, 0.70 * High, 0.50 - 0.04 * (T % 3), High, 0.20 * std::sin(static_cast<double>(Own) * 2.1) - 0.10 * At, Flame * Across + static_cast<int>(Own % Across), static_cast<float>(Left));
		}
	}
}
