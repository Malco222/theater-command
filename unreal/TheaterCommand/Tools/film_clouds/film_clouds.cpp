// The air battles' clouds from real-looking clouds (AIR-SCENE.md item 164): the sheet of sixteen cloud shapes that every
// puff of an air battle's sky is cut from, worked out here once, off the Mac, and kept as a picture. The sheet the
// game paints for itself (AirSky::MakeFragments) is round lumps with an edge drawn round each; on the Mac's films of
// Midway (24 December 2026) its clouds were soap bubbles. Here each shape is a body of cloud in the round: lumps broken up by
// billows of five sizes, thick in the middle and torn at the edge, with the sun's light walked through it.
//
// The shapes stand where MakeFragments has them (four by four: eight tops, two whole clouds on a flat underside, two
// undersides, four of a deck's cells), as large in their cells, with the same four numbers a dot, so that the painter, the
// chip and both materials take either sheet. The deck's cells are the game's own, only drawn larger: their tattered edges
// run into one closed floor of cloud, which bodies in the round did not. The numbers: red the light with the sun toward
// the sheet's top, green with it behind the eye, blue with it ahead, each half the share of the cloud's own paint; alpha
// how much cloud there is.
//
// Usage: film_clouds <out.raw> [side of a cell, 512] [only this cell]
//   Four bytes a dot, rows from the top. Tools/film_clouds/make.sh makes the game's and packs it.

#include "Battle/AirSky.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <thread>
#include <vector>

namespace
{
	constexpr int Across = AirSky::FragmentCells, Bodies = AirSky::FragmentBases, Feet = AirSky::FragmentFeet;
	constexpr int Tops = Across * Across - Bodies - Feet - AirSky::FragmentLids;
	constexpr float Floor = -static_cast<float>(AirSky::FragmentFloor); // (a flat underside, in half-widths from a cell's middle)

	float Clamp(float V, float Low = 0.0f, float High = 1.0f) { return V < Low ? Low : V > High ? High : V; }
	float Mix(float A, float B, float T) { return A + (B - A) * T; }
	float Step(float A, float B, float V)
	{
		const float T = Clamp((V - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}

	struct Dice
	{
		uint64_t State;
		explicit Dice(uint64_t Seed) : State(Seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
		float U(float Low = 0.0f, float High = 1.0f)
		{
			State ^= State << 13;
			State ^= State >> 7;
			State ^= State << 17;
			return Low + (High - Low) * static_cast<float>(State >> 40) / 16777216.0f;
		}
	};

	uint32_t Hash(int X, int Y, int Z, uint32_t Seed)
	{
		uint32_t H = static_cast<uint32_t>(X) * 0x8DA6B343u ^ static_cast<uint32_t>(Y) * 0xD8163841u ^ static_cast<uint32_t>(Z) * 0xCB1AB31Fu ^ Seed * 0x9E3779B9u;
		H ^= H >> 15;
		H *= 0x2C1B3C6Du;
		H ^= H >> 12;
		H *= 0x297A2D39u;
		return H ^ (H >> 15);
	}

	// Round bulges with creases between them, as a cauliflower's: 1 at a bulge's middle, down to 0 in a crease.
	float Bulge(float X, float Y, float Z, uint32_t Seed)
	{
		const int IX = static_cast<int>(std::floor(X)), IY = static_cast<int>(std::floor(Y)), IZ = static_cast<int>(std::floor(Z));
		float Best = 9.0f;
		for (int A = -1; A <= 1; ++A)
		{
			for (int B = -1; B <= 1; ++B)
			{
				for (int C = -1; C <= 1; ++C)
				{
					const uint32_t H = Hash(IX + A, IY + B, IZ + C, Seed);
					const float DX = static_cast<float>(IX + A) + static_cast<float>(H & 1023u) / 1023.0f - X;
					const float DY = static_cast<float>(IY + B) + static_cast<float>((H >> 10) & 1023u) / 1023.0f - Y;
					const float DZ = static_cast<float>(IZ + C) + static_cast<float>((H >> 20) & 1023u) / 1023.0f - Z;
					Best = std::min(Best, DX * DX + DY * DY + DZ * DZ);
				}
			}
		}
		return 1.0f - std::min(1.0f, std::sqrt(Best));
	}

	// Smooth noise, 0 to 1.
	float Noise(float X, float Y, float Z, uint32_t Seed)
	{
		const float FX = std::floor(X), FY = std::floor(Y), FZ = std::floor(Z);
		const int IX = static_cast<int>(FX), IY = static_cast<int>(FY), IZ = static_cast<int>(FZ);
		auto Ease = [](float T) { return T * T * (3.0f - 2.0f * T); };
		const float TX = Ease(X - FX), TY = Ease(Y - FY), TZ = Ease(Z - FZ);
		auto At = [&](int A, int B, int C) { return static_cast<float>(Hash(IX + A, IY + B, IZ + C, Seed) & 65535u) / 65535.0f; };
		auto Row = [&](int B, int C) { return Mix(At(0, B, C), At(1, B, C), TX); };
		return Mix(Mix(Row(0, 0), Row(1, 0), TY), Mix(Row(0, 1), Row(1, 1), TY), TZ);
	}

	struct Ball
	{
		float X, Y, Z, R;
	};

	enum class Kind { Top, Body, Foot };

	Kind KindOf(int Cell) { return Cell < Tops ? Kind::Top : Cell < Tops + Bodies ? Kind::Body : Kind::Foot; }

	// The lumps a shape is piled up from (X across, Y toward the sheet's top, Z toward the eye; half-widths of the cell).
	std::vector<Ball> Pile(Kind What, Dice& Roll)
	{
		std::vector<Ball> Out;
		if (What == Kind::Top)
		{
			// (a heart, lumps of middling size round it, then a crowd of smaller ones on its upper side: never a ball)
			Out.push_back({ Roll.U(-0.08f, 0.08f), Roll.U(-0.16f, -0.04f), 0.0f, Roll.U(0.36f, 0.42f) });
			const int Middling = 6 + static_cast<int>(Roll.U() * 4.0f);
			for (int K = 0; K < Middling; ++K)
			{
				const float A = 6.2832f * (static_cast<float>(K) + Roll.U(-0.35f, 0.35f)) / static_cast<float>(Middling);
				const float R = Roll.U(0.18f, 0.28f), Far = Roll.U(0.28f, 0.42f);
				Out.push_back({ Far * std::cos(A) * 1.1f, Far * std::sin(A) - 0.05f, Roll.U(-0.25f, 0.3f), R });
			}
			const int Small = 14 + static_cast<int>(Roll.U() * 8.0f);
			for (int K = 0; K < Small; ++K)
			{
				const float A = Roll.U(0.02f, 0.98f) * 3.1416f, Far = Roll.U(0.36f, 0.58f), Lift = Roll.U(-0.9f, 0.9f);
				Out.push_back({ Far * std::cos(A), Far * std::sin(A) * std::cos(Lift), Far * std::sin(Lift), Roll.U(0.08f, 0.16f) });
			}
		}
		else if (What == Kind::Body)
		{
			// (a whole cloud on its flat underside: a broad row, a second over it, then two or three heaps of unlike height
			// that stand on both, small lumps all over them)
			for (int K = 0; K < 8; ++K)
			{
				const float X = -0.64f + 0.183f * static_cast<float>(K) + Roll.U(-0.05f, 0.05f), R = Roll.U(0.2f, 0.27f) * (1.0f - 0.4f * X * X);
				Out.push_back({ X, Floor + R * Roll.U(0.35f, 0.6f), Roll.U(-0.2f, 0.2f), R });
			}
			for (int K = 0; K < 5; ++K)
			{
				const float X = -0.42f + 0.21f * static_cast<float>(K) + Roll.U(-0.05f, 0.05f);
				Out.push_back({ X, Floor + Roll.U(0.27f, 0.38f), Roll.U(-0.15f, 0.2f), Roll.U(0.2f, 0.26f) });
			}
			const int Heaps = 2 + static_cast<int>(Roll.U() * 2.0f);
			const float Tallest = Roll.U(-0.25f, 0.25f);
			for (int K = 0; K < Heaps; ++K)
			{
				const float X = -0.36f + 0.72f * (static_cast<float>(K) + Roll.U(-0.12f, 0.12f)) / static_cast<float>(Heaps - 1);
				const float High = std::max(0.62f, 1.1f - 0.75f * std::fabs(X - Tallest)) * Roll.U(0.9f, 1.05f), R = Roll.U(0.2f, 0.26f);
				for (int J = 0; J < 4; ++J)
				{
					const float T = static_cast<float>(J) / 3.0f;
					Out.push_back({ X + Roll.U(-0.05f, 0.05f), Mix(Floor + 0.25f, Floor + High - R, T), Roll.U(-0.1f, 0.14f), R * (1.0f - 0.2f * T) });
				}
				for (int J = 0; J < 10; ++J)
				{
					// (each on the side of its heap, its middle within the heap's own edge)
					const float A = Roll.U(-0.2f, 3.34f), Up = Roll.U(0.35f, 1.0f), Middle = Mix(Floor + 0.25f, Floor + High - R, Up), Edge = R * (1.0f - 0.2f * Up) * 0.9f;
					Out.push_back({ X + Edge * std::cos(A), Middle + Edge * std::sin(A), Edge * Roll.U(-0.4f, 0.9f), Roll.U(0.07f, 0.13f) });
				}
			}
		}
		else if (What == Kind::Foot)
		{
			for (int K = 0; K < 9; ++K)
			{
				const float X = -0.6f + 0.15f * static_cast<float>(K) + Roll.U(-0.05f, 0.05f), R = Roll.U(0.2f, 0.3f) * (1.0f - 0.55f * X * X);
				Out.push_back({ X, Floor + R * Roll.U(0.35f, 0.8f), Roll.U(-0.25f, 0.25f), R });
			}
		}
		return Out;
	}

	struct Shape
	{
		int N = 512, D = 256;
		std::vector<float> Thick; // (how much cloud at each place, 0 to 1; X quickest, then Y from the top, then Z from the back)
		size_t At(int X, int Y, int Z) const { return (static_cast<size_t>(Z) * static_cast<size_t>(N) + static_cast<size_t>(Y)) * static_cast<size_t>(N) + static_cast<size_t>(X); }
	};

	void Grow(Shape& S, int Cell)
	{
		const Kind What = KindOf(Cell);
		Dice Roll(0xC10Du + 7919u * static_cast<uint64_t>(Cell));
		for (int K = 0; K < 8; ++K) Roll.U();
		const std::vector<Ball> Balls = Pile(What, Roll);
		const uint32_t Seed = 101u * static_cast<uint32_t>(Cell) + 7u;
		S.Thick.assign(static_cast<size_t>(S.N) * static_cast<size_t>(S.N) * static_cast<size_t>(S.D), 0.0f);
		const float Px = 2.0f / static_cast<float>(S.N), Pz = 2.0f / static_cast<float>(S.D);
		for (int Z = 0; Z < S.D; ++Z)
		{
			for (int Y = 0; Y < S.N; ++Y)
			{
				for (int X = 0; X < S.N; ++X)
				{
					const float PX = (static_cast<float>(X) + 0.5f) * Px - 1.0f, PY = 1.0f - (static_cast<float>(Y) + 0.5f) * Px, PZ = (static_cast<float>(Z) + 0.5f) * Pz - 1.0f;
					const float Out = std::sqrt(PX * PX + PY * PY);
					if (Out > 0.92f)
					{
						continue;
					}
					// (how far inside the pile this place lies; the lumps run into one another a little)
					float In = -1.0f;
					float Sum = 0.0f;
					for (const Ball& B : Balls)
					{
						const float DX = PX - B.X, DY = PY - B.Y, DZ = PZ - B.Z, D2 = DX * DX + DY * DY + DZ * DZ, Reach = B.R + 0.08f;
						const float Deep = D2 < Reach * Reach ? B.R - std::sqrt(D2) : -1.0f;
						In = std::max(In, Deep);
						Sum += Deep > -0.08f ? Deep + 0.08f : 0.0f;
					}
					In += 0.12f * std::min(0.3f, std::max(0.0f, Sum - std::max(0.0f, In + 0.08f)));
					if (In < -0.13f)
					{
						continue;
					}
					// (broken up by billows, five sizes, each half the last; none of it matters deep inside)
					float Rough = 0.0f, Torn = 0.0f;
					if (In < 0.3f)
					{
						const float WX = PX + 0.05f * (Noise(PX * 6.0f, PY * 6.0f, PZ * 6.0f, Seed + 11u) - 0.5f), WY = PY + 0.05f * (Noise(PX * 6.0f, PY * 6.0f, PZ * 6.0f, Seed + 12u) - 0.5f);
						Rough = 0.17f * (Bulge(WX * 4.0f, WY * 4.0f, PZ * 4.0f, Seed + 2u) - 0.5f) + 0.1f * (Bulge(WX * 8.5f, WY * 8.5f, PZ * 8.5f, Seed + 3u) - 0.5f);
						if (In + Rough > -0.09f && In + Rough < 0.16f)
						{
							Rough += 0.055f * (Bulge(WX * 18.0f, WY * 18.0f, PZ * 18.0f, Seed + 4u) - 0.5f) + 0.03f * (Bulge(WX * 38.0f, WY * 38.0f, PZ * 38.0f, Seed + 5u) - 0.5f);
							Rough += 0.018f * (Noise(PX * 80.0f, PY * 80.0f, PZ * 80.0f, Seed + 6u) - 0.5f);
							Torn = Noise(PX * 5.0f + 3.0f, PY * 7.0f, PZ * 5.0f, Seed + 7u);
						}
					}
					// (its edge: firm on the upper side, where the air still rises, torn and thin below and here and there at the
					// sides, where it dries out)
					const float Low = What == Kind::Top ? Step(0.25f, -0.55f, PY) : 0.25f;
					const float Soft = 0.02f + 0.13f * Clamp(0.75f * Low + 0.55f * (Torn - 0.45f));
					float Here = Step(0.0f, Soft, In + Rough - 0.35f * Soft);
					if (What == Kind::Body || What == Kind::Foot)
					{
						// (the underside level, a little uneven, curling up at the ends)
						const float Ends = Step(0.4f, 0.8f, std::fabs(PX));
						const float Level = Floor + 0.02f * Noise(PX * 9.0f, 1.0f, PZ * 9.0f, Seed + 8u) + Ends * 0.16f * Noise(PX * 5.0f, 2.0f, PZ * 5.0f, Seed + 9u);
						Here *= Step(0.0f, 0.03f + 0.08f * Ends, PY - Level);
					}
					S.Thick[S.At(X, Y, Z)] = Here * Step(0.92f, 0.86f, Out);
				}
			}
		}
	}

	// Takes away what the billows have cut loose: any piece of cloud that hangs apart from the body and is larger than a rag
	// (a five hundredth part of it). A small rag or two beside a cloud is as it should be; a heap in the air is not.
	void CutLoose(Shape& S)
	{
		std::vector<uint8_t> Seen(S.Thick.size(), 0);
		std::vector<std::vector<size_t>> Pieces;
		const size_t Row = static_cast<size_t>(S.N), Layer = Row * Row;
		for (size_t From = 0; From < S.Thick.size(); ++From)
		{
			if (Seen[From] || S.Thick[From] < 0.2f)
			{
				continue;
			}
			std::vector<size_t> Piece{ From };
			Seen[From] = 1;
			for (size_t K = 0; K < Piece.size(); ++K)
			{
				// (nothing stands at the cell's own edges, so no neighbour lies outside it)
				const size_t I = Piece[K];
				for (const size_t Next : { I - 1, I + 1, I - Row, I + Row, I - Layer, I + Layer })
				{
					if (Next < S.Thick.size() && !Seen[Next] && S.Thick[Next] >= 0.2f)
					{
						Seen[Next] = 1;
						Piece.push_back(Next);
					}
				}
			}
			Pieces.push_back(std::move(Piece));
		}
		size_t Most = 0;
		for (const std::vector<size_t>& Piece : Pieces)
		{
			Most = std::max(Most, Piece.size());
		}
		for (const std::vector<size_t>& Piece : Pieces)
		{
			if (Piece.size() < Most && Piece.size() * 500 > Most)
			{
				// (and the thin skin round it, which would be left hanging as dust)
				for (const size_t I : Piece)
				{
					S.Thick[I] = 0.0f;
					for (size_t Z = I - 2 * Layer; Z <= I + 2 * Layer; Z += Layer)
					{
						for (size_t Y = Z - 2 * Row; Y <= Z + 2 * Row; Y += Row)
						{
							for (size_t X = Y - 2; X <= Y + 2; ++X)
							{
								S.Thick[X] = X < S.Thick.size() && S.Thick[X] < 0.2f ? 0.0f : S.Thick[X];
							}
						}
					}
				}
			}
		}
	}

	// How much cloud lies between each place and the sun, the sun DY toward the sheet's top and DZ toward the eye: carried
	// from layer to layer of the picture's rows (or of its depth, whichever the sun is nearer to), so it spreads a little as
	// it goes, as light in a cloud does.
	std::vector<float> Between(const Shape& S, float DY, float DZ, float Dense)
	{
		std::vector<float> Out(S.Thick.size(), 0.0f);
		const float Py = 2.0f / static_cast<float>(S.N), Pz = 2.0f / static_cast<float>(S.D);
		const bool bRows = std::fabs(DY) / Py >= std::fabs(DZ) / Pz;
		if (bRows)
		{
			const int From = DY > 0.0f ? 0 : S.N - 1, Way = DY > 0.0f ? 1 : -1;
			const float Slip = DZ / std::fabs(DY) * Py / Pz, Long = Py / std::fabs(DY) * Dense;
			for (int K = 1; K < S.N; ++K)
			{
				const int Y = From + Way * K, B = Y - Way;
				for (int Z = 0; Z < S.D; ++Z)
				{
					const float Zf = static_cast<float>(Z) + Slip;
					const int Z0 = static_cast<int>(std::floor(Zf));
					const float T = Zf - static_cast<float>(Z0);
					for (int X = 0; X < S.N; ++X)
					{
						auto Was = [&](int Q) { return Q < 0 || Q >= S.D ? 0.0f : Out[S.At(X, B, Q)] + 0.5f * Long * S.Thick[S.At(X, B, Q)]; };
						Out[S.At(X, Y, Z)] = Mix(Was(Z0), Was(Z0 + 1), T) + 0.5f * Long * S.Thick[S.At(X, Y, Z)];
					}
				}
			}
		}
		else
		{
			const int From = DZ > 0.0f ? S.D - 1 : 0, Way = DZ > 0.0f ? -1 : 1;
			const float Slip = -DY / std::fabs(DZ) * Pz / Py, Long = Pz / std::fabs(DZ) * Dense;
			for (int K = 1; K < S.D; ++K)
			{
				const int Z = From + Way * K, B = Z - Way;
				for (int Y = 0; Y < S.N; ++Y)
				{
					const float Yf = static_cast<float>(Y) + Slip;
					const int Y0 = static_cast<int>(std::floor(Yf));
					const float T = Yf - static_cast<float>(Y0);
					for (int X = 0; X < S.N; ++X)
					{
						auto Was = [&](int Q) { return Q < 0 || Q >= S.N ? 0.0f : Out[S.At(X, Q, B)] + 0.5f * Long * S.Thick[S.At(X, Q, B)]; };
						Out[S.At(X, Y, Z)] = Mix(Was(Y0), Was(Y0 + 1), T) + 0.5f * Long * S.Thick[S.At(X, Y, Z)];
					}
				}
			}
		}
		return Out;
	}

	// The light that comes from a place that has so much cloud between it and the sun: straight through, and scattered
	// again and again, each time weaker, wider spread and less stopped. Ahead: 1 with the sun behind the cloud, whose
	// light goes on forward and rims its thin edges; 0 with it to the side or behind the eye.
	float Glow(float Depth, float Ahead)
	{
		float Sum = 0.0f, Weight = 1.0f, Stop = 1.0f, Forward = Mix(0.8f, 3.2f, Ahead);
		for (int K = 0; K < 5; ++K)
		{
			Sum += Weight * Forward * std::exp(-Depth * Stop);
			Weight *= 0.62f;
			Stop *= 0.42f;
			Forward = Mix(Forward, 1.0f, 0.55f);
		}
		return Sum;
	}

	// The lights carried out over the clear dots of a cell, from the nearest cloud: a dot between cloud and clear, and every
	// smaller copy of the sheet, would otherwise take in the clear dots' black and draw a dark rim round the cloud.
	void Spread(std::vector<float>& Px, int N)
	{
		if (N <= 1)
		{
			return;
		}
		const int Half = N / 2;
		std::vector<float> Small(static_cast<size_t>(Half) * static_cast<size_t>(Half) * 4, 0.0f);
		for (int Y = 0; Y < Half * 2; ++Y)
		{
			for (int X = 0; X < Half * 2; ++X)
			{
				const float* P = &Px[(static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)) * 4];
				float* Q = &Small[(static_cast<size_t>(Y / 2) * static_cast<size_t>(Half) + static_cast<size_t>(X / 2)) * 4];
				for (int J = 0; J < 3; ++J)
				{
					Q[J] += P[J] * P[3];
				}
				Q[3] += P[3];
			}
		}
		for (size_t K = 0; K < Small.size(); K += 4)
		{
			for (size_t J = 0; J < 3 && Small[K + 3] > 1e-6f; ++J)
			{
				Small[K + J] /= Small[K + 3];
			}
			Small[K + 3] = std::min(1.0f, Small[K + 3]);
		}
		Spread(Small, Half);
		for (int Y = 0; Y < N; ++Y)
		{
			for (int X = 0; X < N; ++X)
			{
				float* P = &Px[(static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)) * 4];
				const float* Q = &Small[(static_cast<size_t>(std::min(Half - 1, Y / 2)) * static_cast<size_t>(Half) + static_cast<size_t>(std::min(Half - 1, X / 2))) * 4];
				const float Own = Clamp(P[3] * 16.0f);
				for (int J = 0; J < 3; ++J)
				{
					P[J] = Mix(Q[J], P[J], Own);
				}
			}
		}
	}

	// One shape drawn: its three lights and how much of it there is, floats, N by N by 4.
	std::vector<float> Draw(int Cell, int N)
	{
		Shape S;
		S.N = N;
		S.D = N / 2;
		Grow(S, Cell);
		CutLoose(S);
		const Kind What = KindOf(Cell);
		const float Dense = What == Kind::Foot ? 20.0f : 30.0f;
		// (the sun, and the sky's light from over it, a little our way)
		const std::vector<float> Side = Between(S, 0.86f, 0.51f, Dense);
		const std::vector<float> Front = Between(S, 0.5f, 0.87f, Dense);
		const std::vector<float> Back = Between(S, 0.4f, -0.92f, Dense);
		const std::vector<float> Sky = Between(S, 0.97f, 0.25f, Dense);
		std::vector<float> Out(static_cast<size_t>(N) * static_cast<size_t>(N) * 4, 0.0f);
		const float Pz = 2.0f / static_cast<float>(S.D) * Dense;
		for (int Y = 0; Y < N; ++Y)
		{
			const float PY = 1.0f - (static_cast<float>(Y) + 0.5f) * 2.0f / static_cast<float>(N);
			for (int X = 0; X < N; ++X)
			{
				float Left = 1.0f, L[3] = { 0.0f, 0.0f, 0.0f };
				for (int Z = S.D - 1; Z >= 0 && Left > 0.004f; --Z)
				{
					const size_t I = S.At(X, Y, Z);
					if (S.Thick[I] <= 0.0f)
					{
						continue;
					}
					const float Stop = 1.0f - std::exp(-S.Thick[I] * Pz), Air = 0.28f * std::exp(-0.09f * Sky[I]) + 0.12f;
					L[0] += Left * Stop * (Glow(Side[I], 0.0f) * 0.42f + Air);
					L[1] += Left * Stop * (Glow(Front[I], 0.0f) * 0.42f + Air);
					L[2] += Left * Stop * (Glow(Back[I], 1.0f) * 0.3f + Air);
					Left *= 1.0f - Stop;
				}
				float* P = &Out[(static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)) * 4];
				const float Shown = 1.0f - Left;
				for (int K = 0; K < 3; ++K)
				{
					P[K] = Shown > 1e-4f ? L[K] / Shown : 0.0f;
				}
				// (an underside fades out upward into the body over it, as MakeFragments' does)
				P[3] = Clamp(Shown / 0.996f) * (What == Kind::Foot ? Step(0.32f, -0.3f, PY) : 1.0f);
			}
		}
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: film_clouds <out.raw> [side of a cell] [only this cell]\n");
		return 2;
	}
	const int N = Argc > 2 ? std::atoi(Argv[2]) : 512, Only = Argc > 3 ? std::atoi(Argv[3]) : -1;
	const int Wide = N * Across;
	std::vector<uint8_t> Sheet(static_cast<size_t>(Wide) * static_cast<size_t>(Wide) * 4, 0);
	std::atomic<int> Next{ 0 };
	auto Hand = [&]()
	{
		for (int Cell = Next++; Cell < Tops + Bodies + Feet; Cell = Next++)
		{
			if (Only >= 0 && Cell != Only)
			{
				continue;
			}
			const std::vector<float> Px = Draw(Cell, N);
			double Sum[4] = { 0.0, 0.0, 0.0, 0.0 };
			for (size_t K = 0; K < Px.size(); K += 4)
			{
				for (size_t J = 0; J < 3; ++J)
				{
					Sum[J] += static_cast<double>(Px[K + J] * Px[K + 3]);
				}
				Sum[3] += static_cast<double>(Px[K + 3]);
			}
			std::printf("cell %2d: light %.2f %.2f %.2f, filled %.2f\n", Cell, Sum[0] / Sum[3], Sum[1] / Sum[3], Sum[2] / Sum[3], Sum[3] / (static_cast<double>(N) * N));
			// (each light set to the mean the game's own sheet has for that kind of shape, so that the painter's paints, which
			// were passed with it, give a sky as bright as before)
			std::vector<float> Lit = Px;
			Spread(Lit, N);
			static const double Mean[3][3] = { { 0.88, 1.0, 0.44 }, { 0.88, 0.97, 0.38 }, { 0.72, 0.82, 0.39 } };
			const double* Want = Mean[static_cast<int>(KindOf(Cell))];
			for (int Y = 0; Y < N; ++Y)
			{
				for (int X = 0; X < N; ++X)
				{
					const float* P = &Lit[(static_cast<size_t>(Y) * static_cast<size_t>(N) + static_cast<size_t>(X)) * 4];
					uint8_t* O = &Sheet[(static_cast<size_t>(Cell / Across * N + Y) * static_cast<size_t>(Wide) + static_cast<size_t>(Cell % Across * N + X)) * 4];
					for (int J = 0; J < 3; ++J)
					{
						O[J] = static_cast<uint8_t>(Clamp(0.5f * P[J] * static_cast<float>(Want[J] * Sum[3] / std::max(1e-9, Sum[J]))) * 255.0f + 0.5f);
					}
					O[3] = static_cast<uint8_t>(P[3] * 255.0f + 0.5f);
				}
			}
		}
	};
	const unsigned Hands = std::min(3u, std::max(1u, std::thread::hardware_concurrency()));
	std::vector<std::thread> Crew;
	for (unsigned K = 0; K < Hands; ++K)
	{
		Crew.emplace_back(Hand);
	}
	for (std::thread& H : Crew)
	{
		H.join();
	}
	// The deck's cells: the game's own, read between its dots, each cell within its own edges.
	std::vector<uint8_t> Own;
	AirSky::MakeFragments(Own);
	const int Was = AirSky::FragmentSize, WasWide = Was * Across;
	for (int Cell = Tops + Bodies + Feet; Cell < Across * Across; ++Cell)
	{
		for (int Y = 0; Y < N; ++Y)
		{
			for (int X = 0; X < N; ++X)
			{
				const float FX = Clamp((static_cast<float>(X) + 0.5f) * static_cast<float>(Was) / static_cast<float>(N) - 0.5f, 0.0f, static_cast<float>(Was) - 1.001f);
				const float FY = Clamp((static_cast<float>(Y) + 0.5f) * static_cast<float>(Was) / static_cast<float>(N) - 0.5f, 0.0f, static_cast<float>(Was) - 1.001f);
				const int IX = static_cast<int>(FX), IY = static_cast<int>(FY);
				uint8_t* O = &Sheet[(static_cast<size_t>(Cell / Across * N + Y) * static_cast<size_t>(Wide) + static_cast<size_t>(Cell % Across * N + X)) * 4];
				for (int J = 0; J < 4; ++J)
				{
					auto At = [&](int A, int B)
					{
						return static_cast<float>(Own[(static_cast<size_t>(Cell / Across * Was + IY + B) * static_cast<size_t>(WasWide) + static_cast<size_t>(Cell % Across * Was + IX + A)) * 4 + static_cast<size_t>(J)]);
					};
					O[J] = static_cast<uint8_t>(Mix(Mix(At(0, 0), At(1, 0), FX - static_cast<float>(IX)), Mix(At(0, 1), At(1, 1), FX - static_cast<float>(IX)), FY - static_cast<float>(IY)) + 0.5f);
				}
			}
		}
	}
	std::FILE* File = std::fopen(Argv[1], "wb");
	if (!File)
	{
		std::fprintf(stderr, "film_clouds: cannot write %s\n", Argv[1]);
		return 1;
	}
	std::fwrite(Sheet.data(), 1, Sheet.size(), File);
	std::fclose(File);
	return 0;
}
