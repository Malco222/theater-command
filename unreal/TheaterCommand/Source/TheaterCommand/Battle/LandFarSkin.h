#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

/**
 * The far shape's own sheet (release 2, the row "farworn"; Brian, 25 December 2026: "find ways to make the graphics in the
 * game better but also removing waste", "i dont want to compromise the graphics but finding ways to make it run smoother").
 *
 * Past the hand-over a vehicle is a plain shape of a few thousand triangles (LandKit::SplitFar, Battle/LandCrowd), and till
 * now its paint was one colour a point: her grilles, hatches and wheels' spokes, the edges of her camouflage and all her
 * mud were gone at once, and every tank of a model was the same tank. Tools/land_armour/far.py lays that plain shape out
 * flat on a small sheet and looks, from every spot of it, at what her near shape has there: <Name>.far. This file reads
 * it: whose each spot is and where it lies on her, so that LandKit::Model::Load can paint it as it paints her points (the
 * nation's coat, the month's, her camouflage); and the smaller copies of the three pictures the chip is given
 * (M_LandFarArmour). Plain C++, no engine, and all in this header: LandKit alone reads it, and many tools build LandKit.
 */
namespace LandFarSkin
{
	/** The sheet as it is painted for one dress: four numbers a spot in each picture, row by row (none once the chip has
	 * them: LandKit::Battle::LetGoFlat). */
	struct Sheet
	{
		int Size = 0;                // spots a side; 0: none
		std::vector<uint8_t> Paint;  // her clean paint, r, g, b (8-bit sRGB), and how sooty her exhaust has left it
		std::vector<uint8_t> Dirt;   // the near sheet's four numbers there: how near an edge, how open, what runs, what holds
		std::vector<uint8_t> Lean;   // how the near shape leans against the plain one, her own axes (LeanOf); its paint's number
		bool Empty() const { return Size <= 0; }
	};

	/** What a <Name>.far says, once unpacked: her far mesh's places (as a .skin's, for LaySkin) and what lies at each spot,
	 * Numbers planes of Size by Size: her near sheet's four, the lean's three, her paint's number, how much of the second
	 * colour and of the third lie on it (0 to 100), and soot (0 to 100). */
	struct Told
	{
		static constexpr size_t Numbers = 11;
		std::string Layout;
		int Size = 0;
		const uint8_t* Plane[Numbers] = {};
	};
	/** False where the bytes are not a far sheet's. Bytes must outlive Out. */
	inline bool Read(const std::string& Bytes, Told& Out)
	{
		uint32_t Long = 0, Size = 0;
		if (Bytes.size() < 8)
		{
			return false;
		}
		std::memcpy(&Long, Bytes.data(), 4);
		if (Long > Bytes.size() - 8)
		{
			return false;
		}
		std::memcpy(&Size, Bytes.data() + 4 + Long, 4);
		if (Size < 16 || Size > 2048 || Bytes.size() != 8 + Long + static_cast<size_t>(Size) * Size * Told::Numbers)
		{
			return false;
		}
		Out.Layout.assign(Bytes, 4, Long);
		Out.Size = static_cast<int>(Size);
		for (size_t K = 0; K < Told::Numbers; ++K)
		{
			Out.Plane[K] = reinterpret_cast<const uint8_t*>(Bytes.data()) + 8 + Long + static_cast<size_t>(Size) * Size * K;
		}
		return true;
	}

	/** The lean a byte of Sheet::Lean says: metres a metre, up to two and a half either way (armour_far.cpp's). */
	inline float LeanOf(uint8_t Byte) { return (static_cast<float>(Byte) / 255.0f - 0.5f) * 5.0f; }

	/** One spot of the sheet that a triangle of hers lies over: which spot, which triangle, and the shares of its second
	 * and third corners there. */
	struct Spot
	{
		uint32_t At = 0, Triangle = 0;
		float U = 0.0f, W = 0.0f;
	};
	/** Every spot that is somebody's, in the sheet's order. Places: across and down, 0 to 1, a point; a triangle with a
	 * corner at the sheet's very first place lies nowhere on it. A spot goes to the triangle over its middle, else to
	 * one that only touches it. */
	inline std::vector<Spot> Whose(int Size, const std::vector<uint32_t>& Triangles, const std::vector<float>& Places)
	{
		std::vector<Spot> Every(static_cast<size_t>(Size) * static_cast<size_t>(Size));
		std::vector<uint8_t> Known(Every.size(), 0);
		const float Wide = static_cast<float>(Size);
		for (size_t T = 0; T + 2 < Triangles.size(); T += 3)
		{
			float X[3], Y[3];
			bool bLies = true;
			for (size_t K = 0; K < 3; ++K)
			{
				X[K] = Places[Triangles[T + K] * 2] * Wide;
				Y[K] = Places[Triangles[T + K] * 2 + 1] * Wide;
				bLies = bLies && (X[K] > 0.0f || Y[K] > 0.0f);
			}
			const float Det = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
			if (!bLies || std::fabs(Det) < 1e-9f)
			{
				continue;
			}
			const float Slack = 0.75f / std::max(0.5f, std::sqrt(std::fabs(Det)));
			const int Lx = std::max(0, static_cast<int>(std::floor(std::min({ X[0], X[1], X[2] }) - 0.8f))), Hx = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ X[0], X[1], X[2] }) + 0.8f)));
			const int Ly = std::max(0, static_cast<int>(std::floor(std::min({ Y[0], Y[1], Y[2] }) - 0.8f))), Hy = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ Y[0], Y[1], Y[2] }) + 0.8f)));
			for (int Py = Ly; Py <= Hy; ++Py)
			{
				for (int Px = Lx; Px <= Hx; ++Px)
				{
					const float Ax = static_cast<float>(Px) + 0.5f - X[0], Ay = static_cast<float>(Py) + 0.5f - Y[0];
					const float U = (Ax * (Y[2] - Y[0]) - (X[2] - X[0]) * Ay) / Det, W = ((X[1] - X[0]) * Ay - Ax * (Y[1] - Y[0])) / Det;
					const size_t At = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
					const bool bIn = U >= 0.0f && W >= 0.0f && U + W <= 1.0f;
					if (bIn ? Known[At] == 2 : (Known[At] != 0 || U < -Slack || W < -Slack || U + W > 1.0f + Slack))
					{
						continue;
					}
					Known[At] = bIn ? 2 : 1;
					Spot& S = Every[At];
					S.At = static_cast<uint32_t>(At);
					S.Triangle = static_cast<uint32_t>(T / 3);
					S.U = std::clamp(U, 0.0f, 1.0f);
					S.W = std::clamp(W, 0.0f, 1.0f - S.U);
				}
			}
		}
		size_t To = 0;
		for (size_t At = 0; At < Every.size(); ++At)
		{
			if (Known[At])
			{
				Every[To++] = Every[At];
			}
		}
		Every.resize(To);
		return Every;
	}

	/** A picture's spots that are nobody's given the colours of the nearest that are somebody's, so that none of the empty
	 * sheet is drawn in at a piece's edge, nor in the smaller copies. */
	inline void Spread(int Size, const std::vector<Spot>& Known, std::vector<uint8_t>& Picture)
	{
		std::vector<uint8_t> Has(static_cast<size_t>(Size) * static_cast<size_t>(Size), 0);
		std::vector<uint32_t> Edge, Next;
		Edge.reserve(Known.size());
		for (const Spot& S : Known)
		{
			Has[S.At] = 1;
			Edge.push_back(S.At);
		}
		while (!Edge.empty())
		{
			Next.clear();
			for (const uint32_t From : Edge)
			{
				const int X = static_cast<int>(From) % Size, Y = static_cast<int>(From) / Size;
				static constexpr int Beside[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
				for (const auto& B : Beside)
				{
					const int Px = X + B[0], Py = Y + B[1];
					if (Px < 0 || Py < 0 || Px >= Size || Py >= Size)
					{
						continue;
					}
					const uint32_t To = static_cast<uint32_t>(Py * Size + Px);
					if (!Has[To])
					{
						Has[To] = 1;
						std::memcpy(&Picture[static_cast<size_t>(To) * 4], &Picture[static_cast<size_t>(From) * 4], 4);
						Next.push_back(To);
					}
				}
			}
			Edge.swap(Next);
		}
	}

	/** A picture and its smaller copies, each half as wide, down to one spot of four: the mean of four, but for the last
	 * number where bNames is set (a name, not a measure: the one most of the four have). */
	inline std::vector<std::vector<uint8_t>> Copies(int Size, const std::vector<uint8_t>& Picture, bool bNames)
	{
		std::vector<std::vector<uint8_t>> Out{ Picture };
		for (int Wide = Size; Wide > 1; Wide /= 2)
		{
			const std::vector<uint8_t>& From = Out.back();
			const int Half = Wide / 2;
			std::vector<uint8_t> To(static_cast<size_t>(Half) * static_cast<size_t>(Half) * 4);
			for (int Y = 0; Y < Half; ++Y)
			{
				for (int X = 0; X < Half; ++X)
				{
					const size_t A = (static_cast<size_t>(Y * 2) * static_cast<size_t>(Wide) + static_cast<size_t>(X * 2)) * 4, B = A + static_cast<size_t>(Wide) * 4;
					uint8_t* Into = &To[(static_cast<size_t>(Y) * static_cast<size_t>(Half) + static_cast<size_t>(X)) * 4];
					for (size_t C = 0; C < 4; ++C)
					{
						const std::array<uint8_t, 4> Four{ From[A + C], From[A + 4 + C], From[B + C], From[B + 4 + C] };
						if (C < 3 || !bNames)
						{
							Into[C] = static_cast<uint8_t>((Four[0] + Four[1] + Four[2] + Four[3] + 2) / 4);
							continue;
						}
						Into[C] = Four[0];
						std::ptrdiff_t Most = 0;
						for (const uint8_t V : Four)
						{
							const std::ptrdiff_t Has = std::count(Four.begin(), Four.end(), V);
							if (Has > Most)
							{
								Most = Has;
								Into[C] = V;
							}
						}
					}
				}
			}
			Out.push_back(std::move(To));
		}
		return Out;
	}
}
