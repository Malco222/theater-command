// The vehicles' skin sheets (release 2, the row "armourskin"; Battle/LandArmourSkin.inl): what each spot of a vehicle's
// skin is like, worked out from her own shape, for the wear, the dirt and the streaks to lie where they would.
//
//   armour_bake seen  <mesh.raw> <seen.bin>                 which triangles can be seen at all (a byte a triangle)
//   armour_bake sheet <mesh.raw> <layout.raw> <size> <out>  the sheet, size by size, four bytes a spot:
//     red    how near a proud edge, where boots, brush and branches take the paint off (1 on the edge, 0 a hand's width in)
//     green  how open the spot is to the light (0 shut in to 1 open)
//     blue   what runs down onto it: how near under a ledge, a bolt or a hinge on an upright plate (1 just under it)
//     alpha  how well it holds dirt: how shut in it is within a few centimetres
//
// unwrap.py writes the raw files and calls this. Plain C++, nothing of the engine's.

#include "rays.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>

using namespace Rays;

namespace
{
	/** The mesh as unwrap.py hands it over. */
	struct Skin
	{
		uint32_t Points = 0, Tris = 0;
		std::vector<V> P, N;
		std::vector<uint32_t> T;
		std::vector<uint16_t> Class; // 0: always there. Else what a swap can put away, by its choices: it shades only its own
		                             // class. From Alone up a part that rolls, a number each: nothing else shades it, for
		                             // what stands over it now is under it half a turn on
		static constexpr uint16_t Alone = 0x8000;
		std::vector<uint32_t> Alike; // six a triangle: the same triangle of the same shape elsewhere on her (a link, a wheel)
	};

	template <class A>
	void Get(std::ifstream& F, std::vector<A>& Out, size_t Count)
	{
		Out.resize(Count);
		F.read(reinterpret_cast<char*>(Out.data()), static_cast<std::streamsize>(Count * sizeof(A)));
	}

	bool ReadSkin(const char* Path, Skin& S)
	{
		std::ifstream F(Path, std::ios::binary);
		uint32_t Head[2] = {};
		F.read(reinterpret_cast<char*>(Head), sizeof(Head));
		S.Points = Head[0];
		S.Tris = Head[1];
		Get(F, S.P, S.Points);
		Get(F, S.N, S.Points);
		Get(F, S.T, S.Tris * 3);
		Get(F, S.Class, S.Tris);
		Get(F, S.Alike, S.Tris * 6);
		return static_cast<bool>(F);
	}

	/** The corners of all that shades a triangle of Class: what is always there, and its own. */
	std::vector<V> Corners(const Skin& S, uint16_t Class)
	{
		std::vector<V> Out;
		for (uint32_t T = 0; T < S.Tris; ++T)
		{
			if (S.Class[T] == Class || (Class < Skin::Alone && (S.Class[T] == 0 || S.Class[T] >= Skin::Alone)))
			{
				for (uint32_t K = 0; K < 3; ++K)
				{
					Out.push_back(S.P[S.T[T * 3 + K]]);
				}
			}
		}
		return Out;
	}

	/** A tree of what shades each class. */
	struct Trees
	{
		std::unordered_map<uint16_t, Tree> Of;
		explicit Trees(const Skin& S)
		{
			for (const uint16_t C : S.Class)
			{
				if (!Of.count(C))
				{
					Of[C].Build(Corners(S, C));
				}
			}
		}
		const Tree& For(uint16_t C) const { return Of.at(C); }
	};

	V Round(const V& N, float A, float B)
	{
		V X, Y;
		Frame(N, X, Y);
		const float R = std::sqrt(A), F = 6.2831853f * B;
		return Unit(X * (R * std::cos(F)) + Y * (R * std::sin(F)) + N * std::sqrt(std::max(0.0f, 1.0f - A)));
	}

	int Seen(const Skin& S, const char* Out)
	{
		Tree Fixed;
		Fixed.Build(Corners(S, 0));
		std::vector<uint8_t> See(S.Tris, 0);
		Share(static_cast<int>(S.Tris / 256 + 1), [&](int Run)
		{
			for (uint32_t T = static_cast<uint32_t>(Run) * 256; T < std::min(S.Tris, static_cast<uint32_t>(Run + 1) * 256); ++T)
			{
				Dice D(T + 17);
				const V &A = S.P[S.T[T * 3]], &B = S.P[S.T[T * 3 + 1]], &C = S.P[S.T[T * 3 + 2]];
				const V Face = S.N[S.T[T * 3]] + S.N[S.T[T * 3 + 1]] + S.N[S.T[T * 3 + 2]];
				const V N = Unit(Face);
				for (int I = 0; I < 96 && !See[T]; ++I)
				{
					float U = D.One(), W = D.One();
					if (U + W > 1.0f)
					{
						U = 1.0f - U;
						W = 1.0f - W;
					}
					const V At = A + (B - A) * U + (C - A) * W + N * 0.0015f;
					const V Way = Round(N, D.One(), D.One());
					if (Way.Z < -0.3f)
					{
						continue; // (nobody looks up at her from under the ground)
					}
					See[T] = Fixed.Any(At, Way, 0.0005f, 30.0f) ? 0 : 1;
				}
			}
		});
		std::ofstream F(Out, std::ios::binary);
		F.write(reinterpret_cast<const char*>(See.data()), static_cast<std::streamsize>(See.size()));
		return F ? 0 : 1;
	}

	/** The proud edges, and how wide the wear is on each plate. */
	struct Edges
	{
		struct Line
		{
			V A, B, N[2]; // (its two plates' facings)
			uint16_t Class = 0;
		};
		std::vector<Line> Lines;
		std::unordered_map<uint64_t, std::vector<uint32_t>> Cells;
		std::vector<float> Band; // a triangle: how far in from an edge its plate is worn
		static constexpr float Cell = 0.06f;

		static uint64_t Key(int X, int Y, int Z)
		{
			return (static_cast<uint64_t>(X & 0x1FFFFF) << 42) | (static_cast<uint64_t>(Y & 0x1FFFFF) << 21) | static_cast<uint64_t>(Z & 0x1FFFFF);
		}

		void Build(const Skin& S, const Trees& Shade)
		{
			std::unordered_map<uint64_t, uint32_t> Weld;
			std::vector<uint32_t> Of(S.Points);
			for (uint32_t I = 0; I < S.Points; ++I)
			{
				const V& P = S.P[I];
				Of[I] = Weld.emplace(Key(static_cast<int>(std::lround(P.X * 2000.0f)), static_cast<int>(std::lround(P.Y * 2000.0f)), static_cast<int>(std::lround(P.Z * 2000.0f))), I).first->second;
			}
			std::vector<V> Face(S.Tris);
			std::vector<float> Big(S.Tris);
			std::unordered_map<uint64_t, std::vector<uint32_t>> Sides;
			for (uint32_t T = 0; T < S.Tris; ++T)
			{
				const V Cr = Cross(S.P[S.T[T * 3 + 1]] - S.P[S.T[T * 3]], S.P[S.T[T * 3 + 2]] - S.P[S.T[T * 3]]);
				Big[T] = 0.5f * Length(Cr);
				Face[T] = Unit(Cr);
				const V Mean = S.N[S.T[T * 3]] + S.N[S.T[T * 3 + 1]] + S.N[S.T[T * 3 + 2]];
				if (Dot(Face[T], Mean) < 0.0f)
				{
					Face[T] = Face[T] * -1.0f;
				}
				for (uint32_t K = 0; K < 3; ++K)
				{
					const uint32_t A = Of[S.T[T * 3 + K]], B = Of[S.T[T * 3 + (K + 1) % 3]];
					if (A != B)
					{
						Sides[(static_cast<uint64_t>(std::min(A, B)) << 32) | std::max(A, B)].push_back(T);
					}
				}
			}
			std::vector<uint32_t> Up(S.Tris);
			for (uint32_t T = 0; T < S.Tris; ++T)
			{
				Up[T] = T;
			}
			auto Top = [&Up](uint32_t T)
			{
				while (Up[T] != T)
				{
					Up[T] = Up[Up[T]];
					T = Up[T];
				}
				return T;
			};
			for (const auto& Side : Sides)
			{
				const std::vector<uint32_t>& L = Side.second;
				const uint32_t IA = static_cast<uint32_t>(Side.first >> 32), IB = static_cast<uint32_t>(Side.first);
				const V &A = S.P[IA], &B = S.P[IB];
				if (L.size() == 2 && Dot(Face[L[0]], Face[L[1]]) > 0.85f)
				{
					Up[Top(L[0])] = Top(L[1]);
					continue;
				}
				if (Length(B - A) < 0.004f)
				{
					continue;
				}
				bool bProud = L.size() == 1;
				if (bProud)
				{
					// (not where the plate runs on under other points of its own: looked for just past the edge)
					V Third = A;
					for (uint32_t K = 0; K < 3; ++K)
					{
						const uint32_t I = Of[S.T[L[0] * 3 + K]];
						if (I != IA && I != IB)
						{
							Third = S.P[I];
						}
					}
					const V Along = Unit(B - A), Fa = Face[L[0]];
					V Past = Unit(Cross(Along, Fa));
					if (Dot(Past, Third - A) > 0.0f)
					{
						Past = Past * -1.0f;
					}
					Hit H;
					bProud = !Shade.For(S.Class[L[0]]).Nearest((A + B) * 0.5f + Past * 0.006f + Fa * 0.005f, Fa * -1.0f, 0.0f, 0.009f, H);
				}
				if (L.size() >= 2)
				{
					// (proud where the other plate's far corner lies under this plate)
					V Far = A;
					for (uint32_t K = 0; K < 3; ++K)
					{
						const uint32_t I = Of[S.T[L[1] * 3 + K]];
						if (I != IA && I != IB)
						{
							Far = S.P[I];
						}
					}
					bProud = Dot(Far - A, Face[L[0]]) < -1e-5f;
				}
				if (bProud)
				{
					Lines.push_back({ A, B, { Face[L[0]], L.size() > 1 ? Face[L[1]] : Face[L[0]] }, S.Class[L[0]] });
				}
			}
			std::vector<float> Whole(S.Tris, 0.0f);
			for (uint32_t T = 0; T < S.Tris; ++T)
			{
				Whole[Top(T)] += Big[T];
			}
			Band.resize(S.Tris);
			for (uint32_t T = 0; T < S.Tris; ++T)
			{
				Band[T] = std::clamp(0.22f * std::sqrt(Whole[Top(T)]), 0.0015f, 0.055f);
			}
			for (uint32_t I = 0; I < Lines.size(); ++I)
			{
				const Line& L = Lines[I];
				const int Steps = std::max(1, static_cast<int>(std::ceil(Length(L.B - L.A) / (Cell * 0.5f))));
				uint64_t Last = UINT64_MAX;
				for (int K = 0; K <= Steps; ++K)
				{
					const V P = L.A + (L.B - L.A) * (static_cast<float>(K) / static_cast<float>(Steps));
					const uint64_t C = Key(static_cast<int>(std::floor(P.X / Cell)), static_cast<int>(std::floor(P.Y / Cell)), static_cast<int>(std::floor(P.Z / Cell)));
					if (C != Last)
					{
						Cells[C].push_back(I);
						Last = C;
					}
				}
			}
		}

		float Worn(const V& P, const V& N, float Wide, uint16_t Class) const
		{
			float Least = Wide;
			const int X = static_cast<int>(std::floor(P.X / Cell)), Y = static_cast<int>(std::floor(P.Y / Cell)), Z = static_cast<int>(std::floor(P.Z / Cell));
			for (int I = -1; I <= 1; ++I)
			{
				for (int J = -1; J <= 1; ++J)
				{
					for (int K = -1; K <= 1; ++K)
					{
						const auto It = Cells.find(Key(X + I, Y + J, Z + K));
						if (It == Cells.end())
						{
							continue;
						}
						for (const uint32_t L : It->second)
						{
							const Line& Li = Lines[L];
							if ((Li.Class != 0 && Li.Class != Class) || std::max(Dot(Li.N[0], N), Dot(Li.N[1], N)) < 0.7f)
							{
								continue;
							}
							const V AB = Li.B - Li.A;
							const float T = std::clamp(Dot(P - Li.A, AB) / std::max(Dot(AB, AB), 1e-12f), 0.0f, 1.0f);
							const V Off = P - (Li.A + AB * T);
							if (std::fabs(Dot(Off, N)) < 0.006f)
							{
								Least = std::min(Least, Length(Off));
							}
						}
					}
				}
			}
			return 1.0f - Least / Wide;
		}
	};

	int Sheet(const Skin& S, const char* LayoutPath, int Size, const char* Out)
	{
		// (the layout: a place on the sheet for every triangle's three corners, 0 to 1; under 0 for one never seen)
		std::ifstream F(LayoutPath, std::ios::binary);
		std::vector<float> Uv;
		Get(F, Uv, S.Tris * 6);
		if (!F)
		{
			return 1;
		}
		const Trees Shade(S);
		Edges E;
		E.Build(S, Shade);

		const size_t Spots = static_cast<size_t>(Size) * static_cast<size_t>(Size);
		std::vector<uint32_t> Owner(Spots, UINT32_MAX);
		std::vector<float> Bu(Spots), Bw(Spots);
		for (uint32_t T = 0; T < S.Tris; ++T)
		{
			const float* C = &Uv[T * 6];
			if (C[0] < 0.0f || S.Alike[T * 6] != T)
			{
				continue; // (never seen, or one more of a shape whose first is laid already)
			}
			const float X0 = C[0] * static_cast<float>(Size) - 0.5f, Y0 = C[1] * static_cast<float>(Size) - 0.5f;
			const float X1 = C[2] * static_cast<float>(Size) - 0.5f, Y1 = C[3] * static_cast<float>(Size) - 0.5f;
			const float X2 = C[4] * static_cast<float>(Size) - 0.5f, Y2 = C[5] * static_cast<float>(Size) - 0.5f;
			const float Det = (X1 - X0) * (Y2 - Y0) - (X2 - X0) * (Y1 - Y0);
			if (std::fabs(Det) < 1e-9f)
			{
				continue;
			}
			const int Lx = std::max(0, static_cast<int>(std::floor(std::min({ X0, X1, X2 })))), Hx = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ X0, X1, X2 }))));
			const int Ly = std::max(0, static_cast<int>(std::floor(std::min({ Y0, Y1, Y2 })))), Hy = std::min(Size - 1, static_cast<int>(std::ceil(std::max({ Y0, Y1, Y2 }))));
			for (int Y = Ly; Y <= Hy; ++Y)
			{
				for (int X = Lx; X <= Hx; ++X)
				{
					float U = ((static_cast<float>(X) - X0) * (Y2 - Y0) - (X2 - X0) * (static_cast<float>(Y) - Y0)) / Det;
					float W = ((X1 - X0) * (static_cast<float>(Y) - Y0) - (static_cast<float>(X) - X0) * (Y1 - Y0)) / Det;
					// (a spot a little outside is taken too where none is inside it, moved to the edge: thin slivers keep their own)
					const float Slack = 0.75f / std::max(1.0f, std::sqrt(std::fabs(Det)));
					const bool bIn = U >= 0.0f && W >= 0.0f && U + W <= 1.0f;
					if (!bIn && (U < -Slack || W < -Slack || U + W > 1.0f + Slack))
					{
						continue;
					}
					const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(Size) + static_cast<size_t>(X);
					if (!bIn && Owner[At] != UINT32_MAX)
					{
						continue;
					}
					U = std::clamp(U, 0.0f, 1.0f);
					W = std::clamp(W, 0.0f, 1.0f - U);
					Owner[At] = T;
					Bu[At] = U;
					Bw[At] = W;
				}
			}
		}

		std::vector<uint8_t> Laid(Spots * 4, 0);
		auto Byte = [](float A) { return static_cast<uint8_t>(std::lround(std::clamp(A, 0.0f, 1.0f) * 255.0f)); };
		auto Stand = [&](size_t At, uint32_t T, V& P, V& N)
		{
			const uint32_t* C = &S.T[T * 3];
			const float U = Bu[At], W = Bw[At];
			P = S.P[C[0]] + (S.P[C[1]] - S.P[C[0]]) * U + (S.P[C[2]] - S.P[C[0]]) * W;
			N = Unit(S.N[C[0]] * (1.0f - U - W) + S.N[C[1]] * U + S.N[C[2]] * W);
		};
		// How open a spot is and how it holds dirt: by many rays, so one spot in four is worked out, and the rest take
		// their neighbours' on the same plate (a spot with none beside it is worked out itself).
		constexpr int Ways = 7; // (seven by seven ways a spot, shared among the places its shape is found at)
		auto Light = [&](size_t At)
		{
			const uint32_t First = Owner[At];
			Dice D(static_cast<uint32_t>(At) * 31u + 7u);
			float Open = 0.0f, Hold = 0.0f;
			for (int I = 0; I < Ways; ++I)
			{
				for (int J = 0; J < Ways; ++J)
				{
					const uint32_t T = S.Alike[First * 6 + static_cast<uint32_t>((I * Ways + J) % 6)];
					V P, N;
					Stand(At, T, P, N);
					const V Way = Round(N, (static_cast<float>(I) + D.One()) / Ways, (static_cast<float>(J) + D.One()) / Ways);
					Hit H;
					const bool bHit = Shade.For(S.Class[T]).Nearest(P + N * 0.003f, Way, 0.0f, 1.2f, H);
					// (what is a hand away shuts her in; what is a metre off hardly does)
					const float Shut = bHit ? (1.0f - H.T / 1.2f) : 0.0f;
					Open += (1.0f - std::sqrt(Shut)) * (Way.Z < -0.05f ? 0.45f : 1.0f);
					Hold += bHit && H.T < 0.075f ? 1.0f - H.T / 0.075f : 0.0f;
				}
			}
			Laid[At * 4 + 1] = Byte(Open / (Ways * Ways));
			Laid[At * 4 + 3] = Byte(Hold * 1.6f / (Ways * Ways));
		};
		std::vector<uint8_t> Lit(Spots, 0);
		const size_t Wide = static_cast<size_t>(Size);
		Share(Size / 2, [&](int Half)
		{
			for (size_t X = 0; X + 1 < Wide; X += 2)
			{
				for (const size_t At : { static_cast<size_t>(Half) * 2 * Wide + X, static_cast<size_t>(Half) * 2 * Wide + X + 1, (static_cast<size_t>(Half) * 2 + 1) * Wide + X, (static_cast<size_t>(Half) * 2 + 1) * Wide + X + 1 })
				{
					if (Owner[At] != UINT32_MAX)
					{
						Light(At);
						Lit[At] = 1;
						break;
					}
				}
			}
		});
		Share(Size, [&](int Y)
		{
			for (int X = 0; X < Size; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * Wide + static_cast<size_t>(X);
				const uint32_t First = Owner[At];
				if (First == UINT32_MAX)
				{
					continue;
				}
				V P, N;
				Stand(At, First, P, N);
				if (!Lit[At])
				{
					float Open = 0.0f, Hold = 0.0f, Sum = 0.0f;
					for (int J = -2; J <= 2; ++J)
					{
						for (int I = -2; I <= 2; ++I)
						{
							const int Px = X + I, Py = Y + J;
							const size_t B = static_cast<size_t>(Py) * Wide + static_cast<size_t>(Px);
							if (Px < 0 || Py < 0 || Px >= Size || Py >= Size || !Lit[B])
							{
								continue;
							}
							V Pb, Nb;
							Stand(B, Owner[B], Pb, Nb);
							const float Off = Length(Pb - P);
							if (Dot(N, Nb) > 0.9f && Off < 0.06f)
							{
								const float K = 1.0f / (0.002f + Off);
								Open += K * static_cast<float>(Laid[B * 4 + 1]);
								Hold += K * static_cast<float>(Laid[B * 4 + 3]);
								Sum += K;
							}
						}
					}
					if (Sum > 0.0f)
					{
						Laid[At * 4 + 1] = static_cast<uint8_t>(std::lround(Open / Sum));
						Laid[At * 4 + 3] = static_cast<uint8_t>(std::lround(Hold / Sum));
					}
					else
					{
						Light(At);
					}
				}
				float Run = 0.0f;
				if (std::fabs(N.Z) < 0.75f && S.Class[First] < Skin::Alone)
				{
					Dice D(static_cast<uint32_t>(At) * 31u + 11u);
					const V Up = Unit(V(0.0f, 0.0f, 1.0f) - N * N.Z);
					const V Side = Cross(N, Up);
					for (int I = 0; I < 4; ++I)
					{
						Hit H;
						const V From = P + N * (0.003f + 0.003f * D.One()) + Side * ((D.One() - 0.5f) * 0.008f);
						if (Shade.For(S.Class[First]).Nearest(From, Up, 0.0005f, 0.9f, H))
						{
							Run += std::exp(-H.T / 0.3f) * 0.25f;
						}
					}
				}
				Laid[At * 4] = Byte(E.Worn(P, N, E.Band[First], S.Class[First]));
				Laid[At * 4 + 2] = Byte(Run);
			}
		});

		// (the light's and the dirt's grain smoothed over a spot's neighbours on the same plate; then every piece's edge
		// spread outward, so nothing of the empty sheet is drawn in from beyond it)
		std::vector<uint8_t> Soft = Laid;
		Share(Size, [&](int Y)
		{
			for (int X = 0; X < Size; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(Size) + static_cast<size_t>(X);
				if (Owner[At] == UINT32_MAX)
				{
					continue;
				}
				for (const int Ch : { 1, 3 })
				{
					float Sum = 0.0f, W = 0.0f;
					for (int J = -1; J <= 1; ++J)
					{
						for (int I = -1; I <= 1; ++I)
						{
							const int Px = X + I, Py = Y + J;
							if (Px < 0 || Py < 0 || Px >= Size || Py >= Size)
							{
								continue;
							}
							const size_t B = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
							const int Off = static_cast<int>(Laid[B * 4 + static_cast<size_t>(Ch)]) - static_cast<int>(Laid[At * 4 + static_cast<size_t>(Ch)]);
							if (Owner[B] != UINT32_MAX && std::abs(Off) < 60)
							{
								const float K = (I == 0 ? 2.0f : 1.0f) * (J == 0 ? 2.0f : 1.0f);
								Sum += K * static_cast<float>(Laid[B * 4 + static_cast<size_t>(Ch)]);
								W += K;
							}
						}
					}
					Soft[At * 4 + static_cast<size_t>(Ch)] = static_cast<uint8_t>(std::lround(Sum / std::max(W, 1.0f)));
				}
			}
		});
		std::vector<uint8_t> Known(Spots);
		size_t Used = 0;
		for (size_t I = 0; I < Spots; ++I)
		{
			Known[I] = Owner[I] != UINT32_MAX;
			Used += Known[I];
		}
		for (int Round8 = 0; Round8 < 6; ++Round8)
		{
			std::vector<uint8_t> Next = Known;
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(Size) + static_cast<size_t>(X);
					if (Known[At])
					{
						continue;
					}
					int Sum[4] = {}, N = 0;
					for (int J = -1; J <= 1; ++J)
					{
						for (int I = -1; I <= 1; ++I)
						{
							const int Px = X + I, Py = Y + J;
							const size_t B = static_cast<size_t>(Py) * static_cast<size_t>(Size) + static_cast<size_t>(Px);
							if (Px >= 0 && Py >= 0 && Px < Size && Py < Size && Known[B])
							{
								for (size_t K = 0; K < 4; ++K)
								{
									Sum[K] += Soft[B * 4 + K];
								}
								++N;
							}
						}
					}
					if (N > 0)
					{
						for (size_t K = 0; K < 4; ++K)
						{
							Soft[At * 4 + K] = static_cast<uint8_t>(Sum[K] / N);
						}
						Next[At] = 1;
					}
				}
			}
			Known.swap(Next);
		}
		for (size_t I = 0; I < Spots; ++I)
		{
			if (!Known[I])
			{
				Soft[I * 4 + 1] = 128;
			}
		}
		std::ofstream O(Out, std::ios::binary);
		O.write(reinterpret_cast<const char*>(Soft.data()), static_cast<std::streamsize>(Soft.size()));
		std::printf("    %d by %d, %.0f in 100 of it used, %zu proud edges\n", Size, Size, 100.0 * static_cast<double>(Used) / static_cast<double>(Spots), E.Lines.size());
		return O ? 0 : 1;
	}
}

int main(int argc, char** argv)
{
	Skin S;
	if (argc < 4 || !ReadSkin(argv[2], S))
	{
		std::printf("usage: armour_bake seen <mesh.raw> <seen.bin> | sheet <mesh.raw> <layout.raw> <size> <out>\n");
		return 2;
	}
	if (std::string(argv[1]) == "seen")
	{
		return Seen(S, argv[3]);
	}
	return argc > 5 ? Sheet(S, argv[3], std::atoi(argv[4]), argv[5]) : 2;
}
