// The vehicles' far sheets (release 2, the row "farworn"; Battle/LandFarSkin.h): each spot of a vehicle's far, plain shape
// is looked at from outside and told what her near shape is like there: what stuff, how it is sprayed, how sooty, the four
// numbers of her near sheet (armour_bake.cpp) and which way it leans. So her grilles, hatches, bolts and spokes are still
// on her when only the plain shape is drawn.
//
//   armour_far <far.raw> <near.raw> <near sheet.rgba> <near size> <size> <out.bin>
//
// far.py writes the raw files and calls this. Out: size by size spots of ten numbers (0 to 255):
//   0 to 3  her near sheet's: edges, light, what runs down, what holds dirt
//   4 to 6  the lean of the near shape on the far one there (ahead, right, up; 128 none, 2.5 metres a metre at the ends)
//   7       her paint's number in the file
//   8       how much of her second colour is sprayed there; 9 of her third
//   10      her exhaust's soot
// Plain C++, nothing of the engine's.

#include "rays.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>

using namespace Rays;

namespace
{
	constexpr int Numbers = 11;

	template <class A>
	void Get(std::ifstream& F, std::vector<A>& Out, size_t Count)
	{
		Out.resize(Count);
		F.read(reinterpret_cast<char*>(Out.data()), static_cast<std::streamsize>(Count * sizeof(A)));
	}

	/** One level of her: her points and triangles, what moves each and what a swap can put away. */
	struct Level
	{
		uint32_t Points = 0, Tris = 0;
		std::vector<V> P, N;
		std::vector<uint32_t> T;
		std::vector<uint16_t> Moves; // the moving body a triangle belongs to
		std::vector<uint16_t> Class; // armour_bake.cpp's: 0 always there, else shown by a swap's choice; from 0x8000 it rolls
		std::vector<float> Uv;       // six a triangle: its corners' places on the level's own sheet; under 0 for none
		std::vector<uint8_t> Paint;  // four a point: her paint's number, her second colour, her third, her soot
		bool Read(const char* Path)
		{
			std::ifstream F(Path, std::ios::binary);
			uint32_t Head[2] = {};
			F.read(reinterpret_cast<char*>(Head), sizeof(Head));
			Points = Head[0];
			Tris = Head[1];
			Get(F, P, Points);
			Get(F, N, Points);
			Get(F, T, Tris * 3);
			Get(F, Moves, Tris);
			Get(F, Class, Tris);
			Get(F, Uv, Tris * 6);
			Get(F, Paint, Points * 4);
			return static_cast<bool>(F);
		}
		uint16_t Shown(uint32_t Tri) const { return Class[Tri] >= 0x8000 ? static_cast<uint16_t>(0) : Class[Tri]; }
	};

	/** The triangles of a level that a spot may be told of: one moving body's, and of a swap's only its own. */
	struct Some
	{
		Tree Of;
		std::vector<uint32_t> Tri;
	};
	using Which = std::pair<uint16_t, uint16_t>;
	std::map<Which, Some> Cut(const Level& L, const Level& Asks)
	{
		std::map<Which, Some> Out;
		for (uint32_t T = 0; T < Asks.Tris; ++T)
		{
			Out[{ Asks.Moves[T], Asks.Shown(T) }];
		}
		for (auto& [Key, S] : Out)
		{
			std::vector<V> Corners;
			for (uint32_t T = 0; T < L.Tris; ++T)
			{
				if (L.Moves[T] == Key.first && (L.Shown(T) == 0 || L.Shown(T) == Key.second))
				{
					S.Tri.push_back(T);
					for (uint32_t K = 0; K < 3; ++K)
					{
						Corners.push_back(L.P[L.T[T * 3 + K]]);
					}
				}
			}
			if (!S.Tri.empty())
			{
				S.Of.Build(Corners);
			}
		}
		return Out;
	}

	uint8_t Byte(float A) { return static_cast<uint8_t>(std::lround(std::clamp(A, 0.0f, 1.0f) * 255.0f)); }
}

int main(int argc, char** argv)
{
	Level Far, Near;
	if (argc < 7 || !Far.Read(argv[1]) || !Near.Read(argv[2]))
	{
		std::printf("usage: armour_far <far.raw> <near.raw> <near sheet.rgba> <near size> <size> <out.bin>\n");
		return 2;
	}
	const int Wide = std::atoi(argv[4]), Size = std::atoi(argv[5]);
	std::vector<uint8_t> Sheet;
	{
		std::ifstream F(argv[3], std::ios::binary);
		Get(F, Sheet, static_cast<size_t>(Wide) * static_cast<size_t>(Wide) * 4);
		if (!F)
		{
			return 1;
		}
	}
	const std::map<Which, Some> Hers = Cut(Near, Far), Own = Cut(Far, Far);

	// Whose spot each is: the triangle over its middle, else one that only touches it.
	const size_t Spots = static_cast<size_t>(Size) * static_cast<size_t>(Size);
	std::vector<uint32_t> Owner(Spots, UINT32_MAX);
	std::vector<uint8_t> Inside(Spots, 0);
	const auto Corner = [&Far, Size](uint32_t T, int K, float& X, float& Y)
	{
		X = Far.Uv[T * 6 + static_cast<uint32_t>(K) * 2] * static_cast<float>(Size);
		Y = Far.Uv[T * 6 + static_cast<uint32_t>(K) * 2 + 1] * static_cast<float>(Size);
	};
	// (where a place on the sheet lies on a triangle: the shares of its second and third corners)
	const auto Shares = [&Corner](uint32_t T, float X, float Y, float& U, float& W)
	{
		float X0, Y0, X1, Y1, X2, Y2;
		Corner(T, 0, X0, Y0);
		Corner(T, 1, X1, Y1);
		Corner(T, 2, X2, Y2);
		const float Det = (X1 - X0) * (Y2 - Y0) - (X2 - X0) * (Y1 - Y0);
		if (std::fabs(Det) < 1e-9f)
		{
			return 0.0f;
		}
		U = ((X - X0) * (Y2 - Y0) - (X2 - X0) * (Y - Y0)) / Det;
		W = ((X1 - X0) * (Y - Y0) - (X - X0) * (Y1 - Y0)) / Det;
		return std::fabs(Det);
	};
	for (uint32_t T = 0; T < Far.Tris; ++T)
	{
		if (Far.Uv[T * 6] < 0.0f)
		{
			continue;
		}
		float X[3], Y[3];
		for (int K = 0; K < 3; ++K)
		{
			Corner(T, K, X[K], Y[K]);
		}
		const int Lx = std::max(0, static_cast<int>(std::floor(std::min({ X[0], X[1], X[2] }) - 0.8f))), Hx = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ X[0], X[1], X[2] }) + 0.8f)));
		const int Ly = std::max(0, static_cast<int>(std::floor(std::min({ Y[0], Y[1], Y[2] }) - 0.8f))), Hy = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ Y[0], Y[1], Y[2] }) + 0.8f)));
		for (int Py = Ly; Py <= Hy; ++Py)
		{
			for (int Px = Lx; Px <= Hx; ++Px)
			{
				float U = 0.0f, W = 0.0f;
				const float Det = Shares(T, static_cast<float>(Px) + 0.5f, static_cast<float>(Py) + 0.5f, U, W);
				if (Det <= 0.0f)
				{
					continue;
				}
				const size_t At = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
				const bool bIn = U >= 0.0f && W >= 0.0f && U + W <= 1.0f;
				const float Slack = 0.75f / std::max(0.5f, std::sqrt(Det));
				if (bIn ? Inside[At] != 0 : (Owner[At] != UINT32_MAX || U < -Slack || W < -Slack || U + W > 1.0f + Slack))
				{
					continue;
				}
				Owner[At] = T;
				Inside[At] = bIn ? 1 : 0;
			}
		}
	}

	const auto SeeSheet = [&Sheet, Wide](float U, float W, float Out[4])
	{
		const int X = std::clamp(static_cast<int>(U * static_cast<float>(Wide)), 0, Wide - 1), Y = std::clamp(static_cast<int>(W * static_cast<float>(Wide)), 0, Wide - 1);
		for (int C = 0; C < 4; ++C)
		{
			Out[C] = static_cast<float>(Sheet[static_cast<size_t>((Y * Wide + X) * 4 + C)]) / 255.0f;
		}
	};

	std::vector<uint8_t> Out(Spots * Numbers, 0);
	std::vector<uint8_t> Known(Spots, 0);
	constexpr int Ways = 5; // (five by five looks a spot)
	std::vector<uint32_t> Missed(static_cast<size_t>(Size), 0), Looked(static_cast<size_t>(Size), 0);
	Share(Size, [&](int Py)
	{
		for (int Px = 0; Px < Size; ++Px)
		{
			const size_t At = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
			const uint32_t T = Owner[At];
			if (T == UINT32_MAX)
			{
				continue;
			}
			const Which Key{ Far.Moves[T], Far.Shown(T) };
			const Some& On = Hers.at(Key);
			const Some& Self = Own.at(Key);
			const uint32_t* C = &Far.T[T * 3];
			const V E1 = Far.P[C[1]] - Far.P[C[0]], E2 = Far.P[C[2]] - Far.P[C[0]];
			V Face = Unit(Cross(E1, E2));
			if (Dot(Face, Far.N[C[0]] + Far.N[C[1]] + Far.N[C[2]]) < 0.0f)
			{
				Face = Face * -1.0f;
			}
			float Sum[4] = {}, Second = 0.0f, Third = 0.0f, Soot = 0.0f;
			V Lean;
			int Hits = 0, Gaps = 0;
			std::array<uint16_t, 256> Votes{};
			for (int I = 0; I < Ways * Ways; ++I)
			{
				float U = 0.0f, W = 0.0f;
				Shares(T, static_cast<float>(Px) + (static_cast<float>(I % Ways) + 0.5f) / static_cast<float>(Ways), static_cast<float>(Py) + (static_cast<float>(I / Ways) + 0.5f) / static_cast<float>(Ways), U, W);
				U = std::clamp(U, 0.0f, 1.0f);
				W = std::clamp(W, 0.0f, 1.0f - U);
				const V P = Far.P[C[0]] + E1 * U + E2 * W;
				// How far out the look starts: a hand and a half, but never past another plate of the plain shape.
				Hit H;
				float From = 0.16f;
				if (Self.Of.Nearest(P, Face, 0.004f, From, H))
				{
					From = std::max(0.004f, H.T * 0.9f);
				}
				uint32_t Tri = UINT32_MAX;
				float Un = 0.0f, Wn = 0.0f;
				if (!On.Tri.empty() && On.Of.Nearest(P + Face * From, Face * -1.0f, 0.0f, From + 0.35f, H))
				{
					Tri = On.Tri[H.Tri];
					Un = H.U;
					Wn = H.W;
				}
				if (Tri == UINT32_MAX)
				{
					++Gaps; // (she can be seen through there, between spokes or bars: dark)
					continue;
				}
				const uint32_t* D = &Near.T[Tri * 3];
				const float A = 1.0f - Un - Wn;
				V N = Unit(Near.N[D[0]] * A + Near.N[D[1]] * Un + Near.N[D[2]] * Wn);
				const V Here = Unit(Far.N[C[0]] * (1.0f - U - W) + Far.N[C[1]] * U + Far.N[C[2]] * W);
				// (a plate looked at edge on leans no more than two to one)
				const float Up = std::max(Dot(N, Here), 0.35f);
				N = N * (1.0f / Up);
				V Off = Here - N;
				Off = Off - Here * Dot(Off, Here);
				const float L = Length(Off);
				Lean = Lean + (L > 2.4f ? Off * (2.4f / L) : Off);
				float Four[4] = { 0.0f, 0.15f, 0.0f, 0.4f };
				const float* Uv = &Near.Uv[Tri * 6];
				if (Uv[0] >= 0.0f)
				{
					SeeSheet(Uv[0] * A + Uv[2] * Un + Uv[4] * Wn, Uv[1] * A + Uv[3] * Un + Uv[5] * Wn, Four);
				}
				for (int K = 0; K < 4; ++K)
				{
					Sum[K] += Four[K];
				}
				const auto Of = [&](size_t Which4) { return static_cast<float>(Near.Paint[D[0] * 4 + Which4]) * A + static_cast<float>(Near.Paint[D[1] * 4 + Which4]) * Un + static_cast<float>(Near.Paint[D[2] * 4 + Which4]) * Wn; };
				++Votes[Near.Paint[D[0] * 4]];
				Second += Of(1);
				Third += Of(2);
				Soot += Of(3);
				++Hits;
			}
			uint8_t* To = &Out[At * Numbers];
			Known[At] = 1;
			++Looked[static_cast<size_t>(Py)];
			if (Hits == 0)
			{
				// (nothing of her behind it: the plain shape's own paint, a middling spot)
				++Missed[static_cast<size_t>(Py)];
				To[0] = Byte(0.15f);
				To[1] = Byte(0.35f);
				To[2] = Byte(0.15f);
				To[3] = Byte(0.3f);
				To[4] = To[5] = To[6] = 128;
				std::memcpy(To + 7, &Far.Paint[C[0] * 4], 4);
				continue;
			}
			const float K = 1.0f / static_cast<float>(Hits), See = static_cast<float>(Hits) / static_cast<float>(Hits + Gaps);
			To[0] = Byte(Sum[0] * K);
			To[1] = Byte(Sum[1] * K * See + 0.03f * (1.0f - See));
			To[2] = Byte(Sum[2] * K);
			To[3] = Byte(Sum[3] * K * See + 0.9f * (1.0f - See));
			const V Mean = Lean * K;
			To[4] = Byte(0.5f + Mean.X * 0.2f);
			To[5] = Byte(0.5f + Mean.Y * 0.2f);
			To[6] = Byte(0.5f + Mean.Z * 0.2f);
			To[7] = static_cast<uint8_t>(std::max_element(Votes.begin(), Votes.end()) - Votes.begin());
			To[8] = static_cast<uint8_t>(std::lround(std::clamp(Second * K, 0.0f, 100.0f)));
			To[9] = static_cast<uint8_t>(std::lround(std::clamp(Third * K, 0.0f, 100.0f)));
			To[10] = static_cast<uint8_t>(std::lround(std::clamp(Soot * K, 0.0f, 100.0f)));
		}
	});

	// Every piece's edge spread outward, so nothing of the empty sheet is drawn in from beyond it, near or in the smaller copies.
	size_t Used = 0, Gone = 0, Seen = 0;
	for (int Y = 0; Y < Size; ++Y)
	{
		Gone += Missed[static_cast<size_t>(Y)];
		Seen += Looked[static_cast<size_t>(Y)];
	}
	for (const uint8_t K : Known)
	{
		Used += K;
	}
	for (int Turn = 0; Turn < Size; ++Turn)
	{
		std::vector<uint8_t> Next = Known;
		bool bMore = false;
		for (int Y = 0; Y < Size; ++Y)
		{
			for (int X = 0; X < Size; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(Size) + static_cast<size_t>(X);
				if (Known[At])
				{
					continue;
				}
				static constexpr int Beside[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
				for (const auto& B : Beside)
				{
					const int Px = X + B[0], Py = Y + B[1];
					const size_t From = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
					if (Px >= 0 && Py >= 0 && Px < Size && Py < Size && Known[From])
					{
						std::memcpy(&Out[At * Numbers], &Out[From * Numbers], Numbers);
						Next[At] = 1;
						bMore = true;
						break;
					}
				}
			}
		}
		Known.swap(Next);
		if (!bMore)
		{
			break;
		}
	}
	std::ofstream O(argv[6], std::ios::binary);
	O.write(reinterpret_cast<const char*>(Out.data()), static_cast<std::streamsize>(Out.size()));
	std::printf("    %d by %d, %.0f in 100 of it used, %.1f in 100 of that with nothing behind\n", Size, Size, 100.0 * static_cast<double>(Used) / static_cast<double>(Spots), 100.0 * static_cast<double>(Gone) / static_cast<double>(std::max<size_t>(Seen, 1)));
	return O ? 0 : 1;
}
