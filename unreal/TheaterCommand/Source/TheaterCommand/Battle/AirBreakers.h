// The breaking waves' own picture for the sea under an air battle (release 2, 25 December 2026; AIR-SCENE.md item 178). The
// whitecaps' picture the stages share (SeaFace::MakeFoam) was made for an eye high over Pearl Harbor: each wave an oval of one
// even white with a cut edge. Low over Midway those stood on the water as scraps of torn paper, however they were torn. Here a
// wave is drawn as one breaks: a bowed crest, thick where it topples and thin at its ends, bright along its front only, and
// behind it foam that thins out in strands down the wind into a pale stain. How thick the foam lies is what is painted, so it
// thins to nothing with no edge to be seen. Plain C++, for AAirStage::AirWaves and the cloud test alike.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace AirBreakers
{
	/** Dice of its own, so that the picture is the same on every machine. */
	struct Dice
	{
		uint64_t State = 0x5EAF0A3DC0FFEEull;
		double Next()
		{
			State ^= State >> 12;
			State ^= State << 25;
			State ^= State >> 27;
			return static_cast<double>((State * 2685821657736338717ull) >> 11) / 9007199254740992.0;
		}
		double Between(double Low, double High) { return Low + (High - Low) * Next(); }
	};

	/** A figure from 0 to 1 for a point of a grid, the same each time it is asked. */
	inline double Grain(int X, int Y, uint32_t Own)
	{
		uint32_t H = static_cast<uint32_t>(X) * 374761393u + static_cast<uint32_t>(Y) * 668265263u + Own * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H ^= H >> 16;
		return static_cast<double>(H & 0xFFFFFFu) / 16777215.0;
	}

	/** Slow unevenness, 0 to 1, a unit from one swell of it to the next. */
	inline double Uneven(double X, double Y, uint32_t Own)
	{
		const double Fx = std::floor(X), Fy = std::floor(Y);
		double Rx = X - Fx, Ry = Y - Fy;
		Rx = Rx * Rx * (3.0 - 2.0 * Rx);
		Ry = Ry * Ry * (3.0 - 2.0 * Ry);
		const int Ix = static_cast<int>(Fx), Iy = static_cast<int>(Fy);
		const double Low = Grain(Ix, Iy, Own) * (1.0 - Rx) + Grain(Ix + 1, Iy, Own) * Rx, High = Grain(Ix, Iy + 1, Own) * (1.0 - Rx) + Grain(Ix + 1, Iy + 1, Own) * Rx;
		return Low * (1.0 - Ry) + High * Ry;
	}

	inline double Ease(double From, double To, double X)
	{
		const double T = std::clamp((X - From) / (To - From), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** One breaking wave: how wide across the wind, how deep its crest where it topples, how long its foam lies behind (metres). */
	struct Breaker
	{
		double Across = 2.0, Deep = 0.6, Trail = 6.0, Bow = 0.4, Lean = 0.0, Phase = 0.0;
		uint32_t Own = 0;

		/** Its front at C metres to the side of its middle: how far behind the foremost point of it. */
		double Front(double C) const
		{
			const double S = C / (Across * 0.5);
			return Bow * S * S + Lean * C + (Uneven(C * 0.7 + 7.0, 0.5, Own) - 0.5) * (0.4 * Deep + 0.09 * Across) + (Uneven(C * 3.7 + 3.0, 2.5, Own + 1u) - 0.5) * 0.22;
		}
		/** How far behind its foremost point its foam can reach. */
		double Long() const { return Bow * 1.6 + std::fabs(Lean) * Across * 0.625 + 0.05 * Across + Deep + Trail; }

		/** How thick its foam lies A metres behind its foremost point and C to the side: 1 where it topples, 0 none. */
		double Foam(double A, double C) const
		{
			const double Side = std::fabs(C) / (Across * 0.5), Behind = A - Front(C);
			if (Side >= 1.25 || Behind < -0.35 || Behind > Deep + Trail)
			{
				return 0.0;
			}
			// (the crest: thickest in its middle and patchy along it, its front the only quick edge it has)
			const double Thick = Deep * (0.35 + 0.65 * std::sqrt(std::max(0.0, 1.0 - Side * Side))) * (0.55 + 0.9 * Uneven(C * 1.6, 9.5, Own + 2u));
			const double Ends = 1.0 - Ease(0.45, 1.05, Side + 0.3 * (Uneven(C * 2.3, 4.5, Own + 3u) - 0.5));
			// (a long one topples in lengths, not all of it at once)
			const double Lengths = 1.0 - 0.85 * Ease(2.5, 5.0, Across) * (1.0 - Ease(0.30, 0.52, Uneven(C * 0.62 + 11.0, 12.5, Own + 10u)));
			const double Crest = Ease(-0.22, 0.12, Behind) * (1.0 - Ease(0.35 * Thick, 1.5 * Thick + 0.25, Behind)) * Ends * Lengths * (0.30 + 0.70 * Ease(0.22, 0.62, 0.55 * Uneven(C * 2.7, A * 3.3, Own + 4u) + 0.45 * Uneven(C * 6.9, A * 8.1, Own + 12u)));
			// (behind it: strands drawn out down the wind, each its own length, over a stain that is wider and fainter)
			const double Back = std::max(Behind, 0.0) / Trail, Wander = (Uneven(A * 0.5, C * 0.5, Own + 5u) - 0.5) * 1.6;
			const double Strand = 0.50 * Uneven((C + Wander) * 1.7, A * 0.7, Own + 6u) + 0.30 * Uneven((C + Wander) * 4.3, A * 2.1, Own + 7u) + 0.20 * Uneven(C * 8.7, A * 6.3, Own + 11u);
			const double Reach = 0.30 + 0.80 * Uneven((C + Wander) * 0.9, 6.5, Own + 8u);
			const double Edge = 1.0 - Ease(0.45, 1.2, Side * (1.0 - 0.12 * Back) + 0.25 * (Uneven(C * 1.9, A * 0.8, Own + 9u) - 0.5));
			const double Fades = std::pow(std::max(0.0, 1.0 - Back / Reach), 1.4);
			const double Wake = Ease(-0.1, 0.25, Behind) * Edge * Fades * (0.35 + 0.65 * Lengths) * (0.16 + 0.62 * Ease(0.36, 0.70, Strand));
			// (a small one is thin foam, a great one thick)
			return std::clamp(1.0 - (1.0 - Crest) * (1.0 - 0.8 * Wake), 0.0, 1.0) * (0.4 + 0.6 * Ease(1.5, 4.5, Across));
		}
	};

	/**
	 * The picture, Size points a side, repeating, laid and read as SeaFace::MakeFoam's: u down the wind and v across it,
	 * TileMetres to the picture. Four numbers a point, 0 to 255: red how thick a wave's foam lies; green when in its round that
	 * wave breaks; blue how far along it the breaking crest has run (0 at the far end of its foam, 1 at its front); alpha a fine
	 * mottle. The waves stand in rows across the wind about 20 m apart, most of them small; no two touch, and each one's green
	 * and blue are carried on round it, so that a reading between points never mixes two waves' times.
	 */
	inline std::vector<uint8_t> Paint(int Size, double TileMetres, int Count)
	{
		constexpr double Pi_ = 3.14159265358979323846;
		const size_t Points = static_cast<size_t>(Size) * Size;
		const double PerMetre = Size / TileMetres;
		std::vector<float> Cover(Points, 0.0f), When(Points, 0.0f), Along(Points, 0.0f);
		std::vector<int> Whose(Points, -1);
		Dice Roll;
		const int Rows = std::max(1, static_cast<int>(std::lround(TileMetres / 20.0)));
		struct Row { double U; int Waves[2]; double Phase[2]; };
		std::vector<Row> Crests;
		for (int R = 0; R < Rows; ++R)
		{
			Row One;
			One.U = (R + 0.5 + (Roll.Next() - 0.5) * 0.4) * Size / Rows;
			for (int W = 0; W < 2; ++W)
			{
				One.Waves[W] = 1 + static_cast<int>(Roll.Next() * 3.0);
				One.Phase[W] = Roll.Next() * 2.0 * Pi_;
			}
			Crests.push_back(One);
		}
		auto Wrapped = [Size](int U, int V) { return static_cast<size_t>(((V % Size) + Size) % Size) * Size + ((U % Size) + Size) % Size; };
		const int Round = std::max(3, static_cast<int>(std::lround(PerMetre)));
		for (int K = 0; K < Count; ++K)
		{
			Breaker Wave;
			// (many small ones, a few great: as the wind's sea has them)
			Wave.Across = 1.5 + 10.0 * std::pow(Roll.Next(), 2.6);
			Wave.Deep = 0.18 + Wave.Across * Roll.Between(0.045, 0.085);
			Wave.Trail = 0.9 + Wave.Across * Roll.Between(0.35, 0.95);
			Wave.Bow = Wave.Across * Roll.Between(0.03, 0.15);
			Wave.Lean = Roll.Between(-0.25, 0.25);
			Wave.Phase = Roll.Next();
			Wave.Own = 101u + static_cast<uint32_t>(K) * 17u;
			const double Long = Wave.Long(), Half = Wave.Across * 0.5 * 1.25;
			for (int Try = 0; Try < 40; ++Try)
			{
				double U = Roll.Next() * Size, V = Roll.Next() * Size;
				if (Roll.Next() < 0.65)
				{
					const Row& On = Crests[std::min(static_cast<size_t>(Roll.Next() * Rows), Crests.size() - 1)];
					const double Turn = V / Size * 2.0 * Pi_, Strong = 0.5 + 0.5 * std::sin(On.Waves[0] * Turn + On.Phase[0]) * std::cos(On.Waves[1] * Turn + On.Phase[1]);
					if (Roll.Next() > Strong * Strong) continue;
					U = On.U + (Roll.Next() + Roll.Next() - 1.0) * 4.0 * PerMetre;
				}
				const int U0 = static_cast<int>(std::floor(U - (Long + 0.4) * PerMetre)) - Round, U1 = static_cast<int>(std::ceil(U + 0.4 * PerMetre)) + Round;
				const int V0 = static_cast<int>(std::floor(V - Half * PerMetre)) - Round, V1 = static_cast<int>(std::ceil(V + Half * PerMetre)) + Round;
				bool bRoom = true;
				for (int Pu = U0; Pu <= U1 && bRoom; ++Pu)
				{
					for (int Pv = V0; Pv <= V1 && bRoom; ++Pv) bRoom = Whose[Wrapped(Pu, Pv)] < 0;
				}
				if (!bRoom) continue;
				for (int Pu = U0; Pu <= U1; ++Pu)
				{
					for (int Pv = V0; Pv <= V1; ++Pv)
					{
						const double A = (U - (Pu + 0.5)) / PerMetre, C = (Pv + 0.5 - V) / PerMetre;
						const size_t P = Wrapped(Pu, Pv);
						Whose[P] = K;
						Cover[P] = static_cast<float>(Wave.Foam(A, C));
						When[P] = static_cast<float>(Wave.Phase);
						Along[P] = static_cast<float>(std::clamp(1.0 - (A - Wave.Front(C)) / (Wave.Deep + Wave.Trail), 0.0, 1.0));
					}
				}
				break;
			}
		}
		std::vector<uint8_t> Out(Points * 4);
		auto Byte = [](double X) { return static_cast<uint8_t>(std::lround(std::clamp(X, 0.0, 1.0) * 255.0)); };
		// (the mottle goes round with half the picture, a whole number of its swells to that, and is laid twice each way)
		const int Part = std::max(1, Size / 2), Fine = std::max(4, static_cast<int>(std::lround(TileMetres / 1.1)));
		std::vector<uint8_t> Mottles(static_cast<size_t>(Part) * Part);
		for (int J = 0; J < Part; ++J)
		{
			for (int I = 0; I < Part; ++I)
			{
				double Mottle = 0.0;
				for (int Oct = 0; Oct < 2; ++Oct)
				{
					const int Cells = Fine << Oct;
					const double X = (I + 0.5) / Part * Cells, Y = (J + 0.5) / Part * Cells;
					const int X0 = static_cast<int>(X) % Cells, Y0 = static_cast<int>(Y) % Cells;
					double Rx = X - std::floor(X), Ry = Y - std::floor(Y);
					Rx = Rx * Rx * (3.0 - 2.0 * Rx);
					Ry = Ry * Ry * (3.0 - 2.0 * Ry);
					const uint32_t Own = 71u + static_cast<uint32_t>(Oct);
					const double Low = Grain(X0, Y0, Own) * (1.0 - Rx) + Grain((X0 + 1) % Cells, Y0, Own) * Rx, High = Grain(X0, (Y0 + 1) % Cells, Own) * (1.0 - Rx) + Grain((X0 + 1) % Cells, (Y0 + 1) % Cells, Own) * Rx;
					Mottle += (Low * (1.0 - Ry) + High * Ry) * (Oct ? 0.4 : 0.6);
				}
				Mottles[static_cast<size_t>(J) * Part + I] = Byte(Mottle);
			}
		}
		for (int J = 0; J < Size; ++J)
		{
			for (int I = 0; I < Size; ++I)
			{
				const size_t P = static_cast<size_t>(J) * Size + I;
				Out[P * 4] = Byte(Cover[P]);
				Out[P * 4 + 1] = Byte(When[P]);
				Out[P * 4 + 2] = Byte(Along[P]);
				Out[P * 4 + 3] = Mottles[static_cast<size_t>(J % Part) * Part + I % Part];
			}
		}
		return Out;
	}
}
