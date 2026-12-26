// The cloud's camera for the ground battle's vehicles: each cut, posed and painted by the game's own code (LandKit), her
// skin worked out for every spot by the very text the game's chip runs (LandArmourSkin.inl), under a sky and a sun close
// to the battles' own, through a lens graded as theirs. A path of light is followed from the eye, so what shades what is
// right; the engine's own light differs a little. NOT a picture of the Mac's game: a sketch to judge the skin by.
//
// Usage: armour_picture <Content folder> <Skin folder> <tiles folder> <scene file> <out.ppm>
// A scene file, a line each:
//   size <wide> <high> <rays a spot>
//   eye <x> <y> <z>  look <x> <y> <z>  lens <degrees across>
//   sun <bearing it comes from> <height> <strength>
//   exposure <times>  show <0 her skin, 1 to 4 her sheet's edges, light, runs, corners, 5 which spots are hers>
//   ground <r> <g> <b>  (0 to 255)     soil <r> <g> <b>   wet <0-1>   snow <0-1>   desert <0|1>
//   white <0-1>      (how much of the army has washed its vehicles white: the row "whitewash")
//   holes <0|1>      (real openings under her lids: the row "openhatches", LandKit's Dress::bOpenHatches)
//   marks <0|1>      (no coat or mark by the year, every nation's mark, marks at their real size: the rows "anyyear", "allmarks", "realmarks")
//   studio <0|1>     (as on the campaign's unit cards: she stands on nothing, before the card's near black)
//   own <coat> <second coat, - for none>     (six hex figures: the cars after it belong to a country whose dress the battles do
//     not know, as Greece's: NationKit::Coat; her mark is NationKit's own drawing of it unless layers follow)
//   ring <colour> <inner> <outer>   star <colour> <inner> <outer> <points>   bar <colour> <across> <across> <up> <up>
//   car <Model> <nation> <year> <month> <x> <y> <heading> <turret> <old|new|far|worn> <seed> [her lids, 0 shut to 1 open]
//     (far: her plain shape past the hand-over; worn: the same with her own small sheet, the row "farworn")
//   haze <metres>    (how far off all but a third of a thing is lost in the haze: 420 unless told)

#include "Battle/LandArmourChip.h"
#include "rays.h"

#include "Battle/LandArmourSkin.h"
#include "Battle/LandGear.h"
#include "Battle/LandKit.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

using namespace Rays;
using LandArmourChipCpp::float3;
using LandArmourChipCpp::float4;
using LandArmourChipCpp::FLandArmour;
using LandArmourChipCpp::FLandArmourSpot;

namespace
{
	bool Read(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return static_cast<bool>(F);
	}

	float ToLinear(float C) { return std::pow(C, 2.2f); }
	float3 F3(const V& A) { return float3(A.X, A.Y, A.Z); }
	V Of(const float3& A) { return V(A.x, A.y, A.z); }

	/** A picture of plain numbers with its smaller copies: raw.py's bytes (width, height, then four a spot). */
	struct Picture
	{
		struct Level
		{
			int W = 0, H = 0;
			std::vector<uint8_t> B;
		};
		std::vector<Level> L;
		bool Load(const std::string& Path)
		{
			std::string S;
			if (!Read(Path, S) || S.size() < 8)
			{
				return false;
			}
			Level A;
			std::memcpy(&A.W, S.data(), 4);
			std::memcpy(&A.H, S.data() + 4, 4);
			A.B.assign(S.begin() + 8, S.end());
			L.push_back(std::move(A));
			while (L.back().W > 1 && L.back().H > 1)
			{
				const Level& F = L.back();
				Level N;
				N.W = F.W / 2;
				N.H = F.H / 2;
				N.B.resize(static_cast<size_t>(N.W * N.H * 4));
				for (int Y = 0; Y < N.H; ++Y)
				{
					for (int X = 0; X < N.W; ++X)
					{
						for (int C = 0; C < 4; ++C)
						{
							auto At = [&](int I, int J) { return static_cast<int>(F.B[static_cast<size_t>(((Y * 2 + J) * F.W + X * 2 + I) * 4 + C)]); };
							N.B[static_cast<size_t>((Y * N.W + X) * 4 + C)] = static_cast<uint8_t>((At(0, 0) + At(1, 0) + At(0, 1) + At(1, 1) + 2) / 4);
						}
					}
				}
				L.push_back(std::move(N));
			}
			return true;
		}
		/** Spots: how many of the picture's spots a step to the next pixel covers. */
		float4 See(float U, float W, float Spots, bool bRepeat) const
		{
			const float Lv = std::clamp(std::log2(std::max(Spots, 1e-6f)), 0.0f, static_cast<float>(L.size() - 1));
			const int A = static_cast<int>(Lv), B = std::min(A + 1, static_cast<int>(L.size()) - 1);
			const float T = Lv - static_cast<float>(A);
			return One(L[static_cast<size_t>(A)], U, W, bRepeat) * (1.0f - T) + One(L[static_cast<size_t>(B)], U, W, bRepeat) * T;
		}
		static float4 One(const Level& P, float U, float W, bool bRepeat)
		{
			const float X = U * static_cast<float>(P.W) - 0.5f, Y = W * static_cast<float>(P.H) - 0.5f;
			const float Fx = std::floor(X), Fy = std::floor(Y);
			float Sum[4] = {};
			for (int J = 0; J < 2; ++J)
			{
				for (int I = 0; I < 2; ++I)
				{
					int Px = static_cast<int>(Fx) + I, Py = static_cast<int>(Fy) + J;
					Px = bRepeat ? ((Px % P.W) + P.W) % P.W : std::clamp(Px, 0, P.W - 1);
					Py = bRepeat ? ((Py % P.H) + P.H) % P.H : std::clamp(Py, 0, P.H - 1);
					const float K = (I ? X - Fx : 1.0f - X + Fx) * (J ? Y - Fy : 1.0f - Y + Fy);
					for (int C = 0; C < 4; ++C)
					{
						Sum[C] += K * static_cast<float>(P.B[static_cast<size_t>((Py * P.W + Px) * 4 + C)]) / 255.0f;
					}
				}
			}
			return float4(Sum[0], Sum[1], Sum[2], Sum[3]);
		}
	};

	struct Corner
	{
		V N, Rest, Paint;
		float Whole = 1.0f; // (a far shape's: over a half, her paint is her sheet's)
		float U = 0.0f, W = 0.0f, Kind = 0.0f, Soot = 0.0f, High = 0.0f;
	};
	struct Car
	{
		bool bNew = false, bFar = false;
		LandArmour::Own Own;
		const Picture* Sheet = nullptr;
		const Picture* Flat = nullptr; // (three: a far shape's own sheet, LandArmour::FarPictures)
	};
	struct Face
	{
		Corner C[3];
		V E1, E2;   // (its two sides in the world)
		int Car = 0;
	};

	struct Scene
	{
		int W = 1600, H = 900, Rays = 16;
		V Eye = V(-9, -9, 4), Look = V(0, 0, 1.2f);
		float Lens = 38.0f, Haze = 420.0f;
		float SunFrom = 140.0f, SunUp = 38.0f, Sun = 3.2f;
		V Ground = V(98, 90, 66), Soil = V(92, 78, 58);
		float Exposure = 1.0f;
		bool bStudio = false, bHoles = false, bMarks = false;
		int Show = 0; // 1 to 4: her sheet's own numbers in place of her skin; 5: she is white, all else black
		LandArmour::Field Field;
	};

	struct Spot
	{
		V Colour, N;
		float Rough = 0.9f, Metal = 0.0f, Shine = 0.25f, Shade = 1.0f;
	};

	float Hash(int X, int Y)
	{
		uint32_t H = static_cast<uint32_t>(X) * 374761393u + static_cast<uint32_t>(Y) * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFFFu) / 16777215.0f;
	}
	float Lumps(float X, float Y)
	{
		const float Fx = std::floor(X), Fy = std::floor(Y), A = X - Fx, B = Y - Fy;
		const float U = A * A * (3 - 2 * A), W = B * B * (3 - 2 * B);
		const int I = static_cast<int>(Fx), J = static_cast<int>(Fy);
		return (Hash(I, J) * (1 - U) + Hash(I + 1, J) * U) * (1 - W) + (Hash(I, J + 1) * (1 - U) + Hash(I + 1, J + 1) * U) * W;
	}
	float Rough5(float X, float Y)
	{
		float S = 0.0f, K = 0.5f;
		for (int I = 0; I < 5; ++I)
		{
			S += K * Lumps(X, Y);
			X = X * 2.03f + 17.1f;
			Y = Y * 2.03f + 5.7f;
			K *= 0.5f;
		}
		return S;
	}

	class Painter
	{
	public:
		Scene S;
		std::vector<Face> Faces;
		std::vector<Car> Cars;
		Picture Steel, Mud;
		Tree All;
		V SunWay;

		V Sky(const V& D) const
		{
			// (a bright broken overcast, as the battles' own: pale at the skyline, slate above; warmer toward the sun)
			const float Up = std::max(0.0f, D.Z);
			const V High(0.20f, 0.235f, 0.28f), Low(0.62f, 0.64f, 0.64f);
			V C = Low + (High - Low) * std::pow(std::min(1.0f, Up * 1.25f), 0.55f);
			const float Cloud = Rough5(D.X / (Up + 0.16f) * 1.1f + 3.0f, D.Y / (Up + 0.16f) * 1.1f + 9.0f);
			C = C * (0.72f + 0.75f * Cloud);
			const float To = std::max(0.0f, Dot(D, SunWay));
			return C + V(0.5f, 0.45f, 0.36f) * (0.35f * std::pow(To, 8.0f));
		}

		Spot GroundAt(const V& P) const
		{
			Spot O;
			const float A = Rough5(P.X * 0.35f, P.Y * 0.35f), B = Rough5(P.X * 2.3f + 40.0f, P.Y * 2.3f), C = Rough5(P.X * 37.0f, P.Y * 37.0f + 9.0f);
			const V G(ToLinear(S.Ground.X / 255.0f), ToLinear(S.Ground.Y / 255.0f), ToLinear(S.Ground.Z / 255.0f));
			const V E(static_cast<float>(S.Field.Soil[0]), static_cast<float>(S.Field.Soil[1]), static_cast<float>(S.Field.Soil[2]));
			const float Away = Length(P - S.Eye) * 2.0f * std::tan(S.Lens * 0.5f * 0.0174533f) / static_cast<float>(S.W) * 1024.0f;
			const float4 M1 = Mud.See(P.X / 1.9f, P.Y / 1.9f, Away / 1.9f, true), M2 = Mud.See(P.Y / 0.73f + 0.3f, P.X / 0.73f, Away / 0.73f, true), M3 = Steel.See(P.X / 0.4f, P.Y / 0.4f, Away / 0.4f, true);
			const float Bare = std::clamp((A - 0.36f) * 4.0f + (M1.z - 0.5f) * 1.2f, 0.0f, 1.0f);
			O.Colour = (G + (E - G) * Bare) * (0.35f + 0.55f * M2.z + 0.35f * C + 0.25f * B);
			O.N = Unit(V(-(M1.x * 2.0f - 1.0f) * 0.55f - (M2.y * 2.0f - 1.0f) * 0.5f - (M3.x * 2.0f - 1.0f) * 0.2f, -(M1.y * 2.0f - 1.0f) * 0.55f - (M2.x * 2.0f - 1.0f) * 0.5f - (M3.y * 2.0f - 1.0f) * 0.2f, 1.0f));
			if (S.Field.Snow > 0.0)
			{
				const float Lies = static_cast<float>(S.Field.Snow) * std::clamp((B - 0.25f) * 6.0f, 0.0f, 1.0f);
				O.Colour = O.Colour + (V(0.62f, 0.65f, 0.70f) - O.Colour) * Lies;
			}
			O.Rough = 1.0f;
			O.Shine = 0.1f;
			return O;
		}

		/** Pixel: how wide a step to the next pixel is on her, metres. Metres: how far off the eye is. */
		Spot SkinAt(const Hit& H, float Pixel, float Metres) const
		{
			const Face& F = Faces[H.Tri];
			const float A = 1.0f - H.U - H.W;
			auto Lay = [&](auto Get) { return Get(F.C[0]) * A + Get(F.C[1]) * H.U + Get(F.C[2]) * H.W; };
			Spot O;
			const V N = Unit(Lay([](const Corner& C) { return C.N; }));
			const V Paint = Lay([](const Corner& C) { return C.Paint; });
			const V Lin(ToLinear(Paint.X), ToLinear(Paint.Y), ToLinear(Paint.Z));
			const V Rest = Lay([](const Corner& C) { return C.Rest; });
			const Car& Me = Cars[static_cast<size_t>(F.Car)];
			if (!Me.bNew)
			{
				// Today's: M_LandSteel's, the roughness and shine the battle gives it (0.6, 0.35), no grain.
				O.Colour = Lin;
				O.N = N;
				O.Rough = Me.bFar ? 0.86f : 0.6f;
				O.Shine = Me.bFar ? 0.3f : 0.35f;
				return O;
			}
			// (the glue, as build_content.py's build_land_armour has it: keep the two alike)
			FLandArmour Skin;
			Skin.Pad = 0.0f;
			const V R1 = F.C[1].Rest - F.C[0].Rest, R2 = F.C[2].Rest - F.C[0].Rest;
			const V Way = Unit(Cross(R1, R2));
			const float3 Sides = Skin.Sides(F3(Way));
			const LandArmour::Own& Mine = Me.Own;
			const float Ts = 1.0f / 0.62f, Tm = 1.0f / 1.35f, Tb = 1.0f / 5.3f, Ta = 1.0f / 1.15f, Td = 1.0f / 2.7f;
			const float Sx = Mine.Shift[0], Sy = Mine.Shift[1], Sz = Mine.Shift[2];
			auto Three = [&](const Picture& P, float T, float Step, float Px, float Py)
			{
				float4 Sum(0, 0, 0, 0);
				const float Spots = Pixel * T * static_cast<float>(P.L[0].W) * Step;
				if (Sides.x > 0.0f) Sum = Sum + P.See(Rest.Y * T + Px, Rest.Z * T + Py, Spots, true) * Sides.x;
				if (Sides.y > 0.0f) Sum = Sum + P.See(Rest.X * T + Px, Rest.Z * T + Py, Spots, true) * Sides.y;
				if (Sides.z > 0.0f) Sum = Sum + P.See(Rest.X * T + Px, Rest.Y * T + Py, Spots, true) * Sides.z;
				return Sum;
			};
			auto Slope = [&](const Picture& P, float T, float Px, float Py)
			{
				float3 Sum(0, 0, 0);
				const float Spots = Pixel * T * static_cast<float>(P.L[0].W);
				if (Sides.x > 0.0f) Sum = Sum + Skin.Lean(P.See(Rest.Y * T + Px, Rest.Z * T + Py, Spots, true), float3(0, 1, 0), float3(0, 0, 1)) * Sides.x;
				if (Sides.y > 0.0f) Sum = Sum + Skin.Lean(P.See(Rest.X * T + Px, Rest.Z * T + Py, Spots, true), float3(1, 0, 0), float3(0, 0, 1)) * Sides.y;
				if (Sides.z > 0.0f) Sum = Sum + Skin.Lean(P.See(Rest.X * T + Px, Rest.Y * T + Py, Spots, true), float3(1, 0, 0), float3(0, 1, 0)) * Sides.z;
				return Sum;
			};
			const float4 St = Three(Steel, Ts, 1.0f, Sx, Sy), Mu = Three(Mud, Tm, 1.0f, Sy, Sz);
			const float Broad = Three(Steel, Tb, 1.0f, Sz, Sx).w;
			const float Along = Sides.x > Sides.y ? Rest.Y : Rest.X;
			const float Streak = Mud.See(Along * Ta + Sz, Rest.Z * Td + Sx, Pixel * Ta * 1024.0f, true).w;
			const float Scrape = Steel.See(Along * 0.42f + Sx, Rest.Z * 5.1f + Sy, Pixel * 1.6f * 1024.0f, true).z;
			const float U = Lay([](const Corner& C) { return C.U; }) * 0.5f + 0.5f, W = Lay([](const Corner& C) { return C.W; }) * 0.5f + 0.5f;
			float4 Sheet;
			float Kind = F.C[0].Kind, Soot = Lay([](const Corner& C) { return C.Soot; });
			float3 Coat = F3(Lin), Stands = F3(N);
			if (Me.Flat)
			{
				// (a far shape's own glue, build_land_far_armour's: her paint, her stuff and how her near shape leans, off her
				// small sheet; what has no place there keeps its point's paint)
				const float Twice = std::fabs((F.C[1].U - F.C[0].U) * (F.C[2].W - F.C[0].W) - (F.C[2].U - F.C[0].U) * (F.C[1].W - F.C[0].W)) * 0.25f;
				const float Wide = static_cast<float>(Me.Flat[0].L[0].W);
				const float Spots = Pixel * Wide * std::sqrt(Twice / std::max(1e-9f, Length(Cross(R1, R2))));
				Sheet = float4(0.0f, std::min(1.0f, Lay([](const Corner& C) { return C.Whole; }) * 2.0f), 0.0f, 0.0f);
				if (F.C[0].Whole > 0.75f)
				{
					const float4 Of = Me.Flat[0].See(U, W, Spots, false), Leans = Me.Flat[2].See(U, W, Spots, false);
					Sheet = Me.Flat[1].See(U, W, Spots, false);
					Coat = float3(ToLinear(Of.x), ToLinear(Of.y), ToLinear(Of.z));
					Soot = Of.w;
					const auto& Copies = Me.Flat[2].L;
					const Picture::Level& Copy = Copies[static_cast<size_t>(std::clamp(std::log2(std::max(Spots, 1e-6f)) + 0.5f, 0.0f, static_cast<float>(Copies.size() - 1)))];
					const int Px = std::clamp(static_cast<int>(U * static_cast<float>(Copy.W)), 0, Copy.W - 1), Py = std::clamp(static_cast<int>(W * static_cast<float>(Copy.H)), 0, Copy.H - 1);
					Kind = static_cast<float>(Copy.B[static_cast<size_t>((Py * Copy.W + Px) * 4 + 3)]);
					Stands = Skin.Facing(Stands, F3(F.E1), F3(F.E2), F3(R1), F3(R2), float3(Leans.x - 0.5f, Leans.y - 0.5f, Leans.z - 0.5f) * 5.0f);
				}
			}
			else
			{
				Sheet = Me.Sheet->See(U, W, Pixel / 0.0078f, false);
			}
			const FLandArmourSpot Out = Skin.Skin(Coat, Kind, Lay([](const Corner& C) { return C.High; }), Stands.z, Sheet, St, Slope(Steel, Ts, Sx, Sy), Mu, Slope(Mud, Tm, Sy, Sz), Streak, Scrape, Broad,
				float4(Mine.Mine[0], Mine.Mine[1], Mine.Mine[2], Mine.Mine[3]), float4(Mine.Also[0], Mine.Also[1], Mine.Also[2], Mine.Also[3]),
				float3(static_cast<float>(S.Field.Soil[0]), static_cast<float>(S.Field.Soil[1]), static_cast<float>(S.Field.Soil[2])),
				Soot, static_cast<float>(S.Field.Wet) * 0.8f, static_cast<float>(S.Field.Snow), 0.0f, Skin.AwayOf(Metres));
			O.Colour = Of(Out.Colour);
			if (S.Show > 0)
			{
				const float G = S.Show == 1 ? Sheet.x : S.Show == 2 ? Sheet.y : S.Show == 3 ? Sheet.z : Sheet.w;
				O.Colour = V(G, G, G) * 0.8f;
				O.N = N;
				O.Rough = 1.0f;
				O.Shine = 0.0f;
				return O;
			}
			O.N = Of(Skin.Facing(Stands, F3(F.E1), F3(F.E2), F3(R1), F3(R2), Out.Slope));
			O.Rough = Out.Rough;
			O.Metal = Out.Metal;
			O.Shine = Out.Shine;
			O.Shade = Out.Shade;
			return O;
		}

		/** What the eye sees along a ray. */
		V See(const V& O, const V& D, float Cone, Dice& Di, int Deep) const
		{
			Hit H;
			const bool bHit = All.Nearest(O, D, 0.0005f, 1e4f, H);
			const float Tg = D.Z < -1e-5f ? -O.Z / D.Z : FLT_MAX;
			const bool bGround = !S.bStudio && Tg < (bHit ? H.T : FLT_MAX) && Tg < 900.0f;
			if (!bHit && !bGround)
			{
				return S.bStudio && Deep == 0 ? V(0.012f, 0.011f, 0.0095f) : Sky(D);
			}
			if (S.Show == 5)
			{
				return bGround ? V(0, 0, 0) : V(4, 4, 4); // (which pixels are hers)
			}
			const float T = bGround ? Tg : H.T;
			const V P = O + D * T;
			Spot Sp = bGround ? GroundAt(P) : SkinAt(H, T * Cone / std::max(0.25f, std::fabs(Dot(D, Unit(Cross(Faces[H.Tri].E1, Faces[H.Tri].E2))))), Length(P - S.Eye));
			V Face = bGround ? V(0, 0, 1) : Unit(Cross(Faces[H.Tri].E1, Faces[H.Tri].E2));
			if (Dot(Face, D) > 0.0f)
			{
				Face = Face * -1.0f;
			}
			if (Dot(Sp.N, Face) < 0.0f)
			{
				Sp.N = Unit(Sp.N - Face * (1.05f * Dot(Sp.N, Face)));
			}
			const V Off = P + Face * 0.002f;
			const V E = D * -1.0f;
			V Out;
			const float Nv = std::max(0.02f, Dot(Sp.N, E));
			const V Diff = Sp.Colour * (1.0f - Sp.Metal);
			const float F0 = 0.08f * Sp.Shine;
			const V Spec = V(F0, F0, F0) * (1.0f - Sp.Metal) + Sp.Colour * Sp.Metal;
			// The sun, a little soft at its edges.
			const V Sw = Unit(SunWay + Round(SunWay, Di) * 0.012f);
			const float Nl = Dot(Sp.N, Sw);
			if (Nl > 0.0f && Dot(Face, Sw) > 0.0f && !All.Any(Off, Sw, 0.0f, 200.0f))
			{
				const V Hv = Unit(Sw + E);
				const float Nh = std::max(0.0f, Dot(Sp.N, Hv)), Vh = std::max(0.0f, Dot(E, Hv));
				const float A = Sp.Rough * Sp.Rough, A2 = A * A;
				const float Dn = Nh * Nh * (A2 - 1.0f) + 1.0f;
				const float Dg = A2 / (3.14159f * Dn * Dn);
				const float Vis = 0.5f / std::max(1e-4f, Nl * (Nv * (1 - A) + A) + Nv * (Nl * (1 - A) + A));
				const float Fc = std::pow(1.0f - Vh, 5.0f);
				const V Fr = Spec + (V(1, 1, 1) * std::min(1.0f, 50.0f * Spec.Y) - Spec) * Fc;
				const V SunC = V(1.0f, 0.93f, 0.80f) * S.Sun;
				Out = Out + SunC * (Diff * (1.0f / 3.14159f) + Fr * (Dg * Vis)) * (Nl);
			}
			// The rest of the sky and what stands about, one way at a time.
			if (Deep < 2)
			{
				const V Way = Unit(Sp.N + Ball(Di));
				if (Dot(Way, Face) > 0.0f)
				{
					Out = Out + See(Off, Way, 0.02f, Di, Deep + 1) * Diff;
				}
				if (!bGround && Deep == 0)
				{
					// (the shine of the sky: a way about the mirror's, as wide as she is rough)
					const float A = Sp.Rough * Sp.Rough;
					const float X = Di.One(), Y = Di.One();
					const float Ct = std::sqrt((1.0f - X) / (1.0f + (A * A - 1.0f) * X));
					V Tu, Tv;
					Frame(Sp.N, Tu, Tv);
					const float St = std::sqrt(std::max(0.0f, 1.0f - Ct * Ct));
					const V Hv = Unit(Tu * (St * std::cos(6.28318f * Y)) + Tv * (St * std::sin(6.28318f * Y)) + Sp.N * Ct);
					const V Rf = Hv * (2.0f * Dot(E, Hv)) - E;
					const float Nr = Dot(Sp.N, Rf);
					if (Nr > 0.0f && Dot(Rf, Face) > 0.0f)
					{
						const float Fc = std::pow(1.0f - std::max(0.0f, Dot(E, Hv)), 5.0f) * (1.0f - 0.7f * Sp.Rough);
						const float K = Sp.Rough * Sp.Rough * 0.5f;
						const float G = Nr / (Nr * (1 - K) + K) * Nv / (Nv * (1 - K) + K) * std::max(0.0f, Dot(E, Hv)) / std::max(1e-4f, Ct * Nv);
						Out = Out + See(Off, Rf, 0.05f, Di, 1) * (Spec + (V(1, 1, 1) - Spec) * Fc) * std::min(G, 4.0f);
					}
				}
			}
			else
			{
				Out = Out + Diff * 0.12f;
			}
			// (a little haze with distance)
			const float Far = 1.0f - std::exp(-T / S.Haze);
			return Deep == 0 ? Out + (V(0.52f, 0.54f, 0.55f) - Out) * Far : Out;
		}

		static V Ball(Dice& Di)
		{
			const float Z = Di.One() * 2.0f - 1.0f, F = Di.One() * 6.28318f, R = std::sqrt(std::max(0.0f, 1.0f - Z * Z));
			return V(R * std::cos(F), R * std::sin(F), Z);
		}
		static V Round(const V&, Dice& Di) { return Ball(Di); }

		void Paint(std::vector<uint8_t>& Out)
		{
			std::vector<V> Cn;
			Cn.reserve(Faces.size() * 3);
			for (const Face& F : Faces)
			{
				Cn.push_back(F.C[0].Paint); // (placed below)
				Cn.push_back(F.C[0].Paint);
				Cn.push_back(F.C[0].Paint);
			}
			for (size_t I = 0; I < Faces.size(); ++I)
			{
				Cn[I * 3] = At[I];
				Cn[I * 3 + 1] = At[I] + Faces[I].E1;
				Cn[I * 3 + 2] = At[I] + Faces[I].E2;
			}
			All.Build(Cn);
			const float Su = S.SunUp * 0.0174533f, Sf = S.SunFrom * 0.0174533f;
			SunWay = V(std::sin(Sf) * std::cos(Su), std::cos(Sf) * std::cos(Su), std::sin(Su));
			const V Fw = Unit(S.Look - S.Eye), Rt = Unit(Cross(Fw, V(0, 0, 1))), Up = Cross(Rt, Fw);
			const float Tn = std::tan(S.Lens * 0.5f * 0.0174533f), Cone = 2.0f * Tn / static_cast<float>(S.W);
			Out.assign(static_cast<size_t>(S.W * S.H * 3), 0);
			Share(S.H, [&](int Y)
			{
				for (int X = 0; X < S.W; ++X)
				{
					Dice Di(static_cast<uint32_t>(Y * S.W + X) + 99u);
					V Sum;
					for (int I = 0; I < S.Rays; ++I)
					{
						const float Px = (static_cast<float>(X) + Di.One()) / static_cast<float>(S.W) * 2.0f - 1.0f;
						const float Py = 1.0f - (static_cast<float>(Y) + Di.One()) / static_cast<float>(S.H) * 2.0f;
						const V D = Unit(Fw + Rt * (Px * Tn) + Up * (Py * Tn * static_cast<float>(S.H) / static_cast<float>(S.W)));
						V C = See(S.Eye, D, Cone, Di, 0);
						const float M = std::max(C.X, std::max(C.Y, C.Z));
						if (M > 6.0f)
						{
							C = C * (6.0f / M);
						}
						Sum = Sum + C;
					}
					Sum = Sum * (S.Exposure / static_cast<float>(S.Rays));
					// The battles' lens: colour drained a third, a film's curve.
					const float L = Dot(Sum, V(0.2126f, 0.7152f, 0.0722f));
					Sum = V(L, L, L) + (Sum - V(L, L, L)) * 0.78f;
					auto Film = [](float C)
					{
						C *= 0.62f;
						const float R = (C * (2.51f * C + 0.03f)) / (C * (2.43f * C + 0.59f) + 0.14f);
						return static_cast<uint8_t>(std::lround(std::pow(std::clamp(R, 0.0f, 1.0f), 1.0f / 2.2f) * 255.0f));
					};
					uint8_t* To = &Out[static_cast<size_t>((Y * S.W + X) * 3)];
					To[0] = Film(Sum.X);
					To[1] = Film(Sum.Y);
					To[2] = Film(Sum.Z);
				}
			});
		}

		std::vector<V> At;
	};
}

int main(int argc, char** argv)
{
	if (argc < 6)
	{
		std::printf("usage: armour_picture <Content> <Skin folder> <tiles folder> <scene> <out.ppm>\n");
		return 2;
	}
	const std::string Content = argv[1], SkinDir = argv[2], Tiles = argv[3];
	Painter P;
	if (!P.Steel.Load(Tiles + "/T_ArmourSteel.raw") || !P.Mud.Load(Tiles + "/T_ArmourMud.raw"))
	{
		std::printf("no tiles in %s\n", Tiles.c_str());
		return 1;
	}
	std::map<std::string, std::unique_ptr<LandKit::Model>> Models;
	std::map<std::string, std::unique_ptr<Picture>> Sheets;
	std::map<std::string, std::array<Picture, 3>> Flats;
	std::ifstream F(argv[4]);
	std::string Line;
	struct Want
	{
		std::string Model, Nation, How;
		int Year = 1944, Month = 7;
		NationKit::Coat Own;
		LandKit::Vehicle::Pin Pin;
		uint32_t Seed = 1;
	};
	std::vector<Want> Wants;
	NationKit::Coat Own; // (of the cars that follow)
	const auto Hex = [](const std::string& Text) { return static_cast<unsigned>(std::strtoul(Text.c_str(), nullptr, 16)); };
	while (std::getline(F, Line))
	{
		std::istringstream I(Line);
		std::string Word;
		while (I >> Word)
		{
			if (Word == "size") I >> P.S.W >> P.S.H >> P.S.Rays;
			else if (Word == "eye") I >> P.S.Eye.X >> P.S.Eye.Y >> P.S.Eye.Z;
			else if (Word == "look") I >> P.S.Look.X >> P.S.Look.Y >> P.S.Look.Z;
			else if (Word == "lens") I >> P.S.Lens;
			else if (Word == "sun") I >> P.S.SunFrom >> P.S.SunUp >> P.S.Sun;
			else if (Word == "show") I >> P.S.Show;
			else if (Word == "haze") I >> P.S.Haze;
			else if (Word == "exposure") I >> P.S.Exposure;
			else if (Word == "ground") I >> P.S.Ground.X >> P.S.Ground.Y >> P.S.Ground.Z;
			else if (Word == "soil") I >> P.S.Soil.X >> P.S.Soil.Y >> P.S.Soil.Z;
			else if (Word == "wet") I >> P.S.Field.Wet;
			else if (Word == "tone") I >> P.S.Field.Tone;
			else if (Word == "dirt") I >> P.S.Field.Dirt;
			else if (Word == "snow") I >> P.S.Field.Snow;
			else if (Word == "white") I >> P.S.Field.White;
			else if (Word == "desert") I >> P.S.Field.bDesert;
			else if (Word == "studio") I >> P.S.bStudio;
			else if (Word == "holes") I >> P.S.bHoles;
			else if (Word == "marks") I >> P.S.bMarks;
			else if (Word == "own")
			{
				std::string Coat, Second;
				I >> Coat >> Second;
				Own = NationKit::Coat();
				Own.bPaint = true;
				Own.Paint = Hex(Coat);
				Own.bSecond = Second.size() == 6;
				Own.Second = Own.bSecond ? Hex(Second) : 0;
			}
			else if (Word == "ring" || Word == "star" || Word == "bar")
			{
				NationKit::Layer L;
				std::string Colour;
				I >> Colour;
				L.Colour = Hex(Colour);
				L.Of = Word == "ring" ? NationKit::Layer::Shape::Ring : Word == "star" ? NationKit::Layer::Shape::Star : NationKit::Layer::Shape::Bar;
				if (Word == "bar") I >> L.Across0 >> L.Across1 >> L.Up0 >> L.Up1;
				else I >> L.Inner >> L.Outer;
				if (Word == "star") I >> L.Points;
				Own.Mark.push_back(L);
			}
			else if (Word == "car")
			{
				Want W;
				W.Own = Own;
				I >> W.Model >> W.Nation >> W.Year >> W.Month >> W.Pin.X >> W.Pin.Y >> W.Pin.Heading >> W.Pin.Turret >> W.How >> W.Seed;
				// (how far her lids stand open, 0 to 1, where the line says it)
				if (double Open = 0.0; I >> Open)
				{
					W.Pin.Hatches = Open;
				}
				Wants.push_back(W);
			}
		}
	}
	P.S.Field.Soil[0] = ToLinear(P.S.Soil.X / 255.0f);
	P.S.Field.Soil[1] = ToLinear(P.S.Soil.Y / 255.0f);
	P.S.Field.Soil[2] = ToLinear(P.S.Soil.Z / 255.0f);
	const LandKit::GroundFn Flat = [](double, double, double& Z, LandKit::V3& N) { Z = 0.0; N = LandKit::V3(0, 0, 1); };
	for (const Want& W : Wants)
	{
		// (far: her far mesh as LandCrowd draws it past 140 m, dirtied point by point)
		const bool bNew = W.How == "new", bWorn = W.How == "worn", bFar = W.How == "far" || bWorn, bSkinned = bNew || bFar;
		const std::string Key = W.Model + W.Nation + std::to_string(W.Year * 100 + W.Month) + W.How;
		std::unique_ptr<LandKit::Model>& M = Models[Key];
		if (!M)
		{
			std::string Text, Skin, FarSkin, Why;
			Read(Content + "/Models/Battle/" + W.Model + ".json", Text);
			const bool bBytes = bSkinned && Read(SkinDir + "/" + W.Model + ".skin", Skin);
			M = std::make_unique<LandKit::Model>();
			LandKit::Dress D;
			D.Nation = W.Nation;
			D.Year = W.Year;
			D.Month = W.Month;
			D.bMarks = true;
			D.bOpenHatches = P.S.bHoles;
			D.bAnyYear = D.bAllMarks = D.bRealMarks = P.S.bMarks;
			if (W.Own.bPaint && !NationKit::HasOwnDress(W.Nation))
			{
				D.Own = W.Own;
				if (D.Own.Mark.empty()) D.Own.Mark = NationKit::HandDrawn(W.Nation);
				for (const std::string& Lent : NationKit::Tanks()) D.bOwnMachine = D.bOwnMachine || Lent == W.Model;
			}
			if (P.S.Field.bDesert)
			{
				D.Terrain = "desert";
			}
			// (as far.py packs it, unpacked by unpack.py)
			const bool bFarBytes = bWorn && Read(SkinDir + "/" + W.Model + ".far.raw", FarSkin);
			if (!M->Load(Text, D, Why, bBytes ? &Skin : nullptr, bFarBytes ? &FarSkin : nullptr) || (bSkinned && !M->bSkin) || (bWorn && M->Flat.Empty()))
			{
				std::printf("%s: %s\n", W.Model.c_str(), Why.empty() ? "her skin does not fit" : Why.c_str());
				return 1;
			}
		}
		if (bFar)
		{
			LandArmour::DirtFar(*M, P.S.Field);
		}
		Car C;
		C.bNew = bNew || bWorn;
		C.bFar = bFar;
		C.Own = LandArmour::OwnOf(W.Seed, M->Kind, P.S.Field);
		if (bNew)
		{
			std::unique_ptr<Picture>& Sh = Sheets[W.Model];
			if (!Sh)
			{
				Sh = std::make_unique<Picture>();
				if (!Sh->Load(SkinDir + "/T_Armour_" + W.Model + ".raw"))
				{
					std::printf("no sheet for %s\n", W.Model.c_str());
					return 1;
				}
			}
			C.Sheet = Sh.get();
		}
		if (bWorn)
		{
			std::array<Picture, 3>& Flat3 = Flats[Key];
			if (Flat3[0].L.empty())
			{
				std::vector<std::vector<uint8_t>> Copies[3];
				LandArmour::FarPictures(*M, Copies);
				for (size_t K = 0; K < 3; ++K)
				{
					for (size_t I = 0; I < Copies[K].size(); ++I)
					{
						const int Wide = M->Flat.Size >> I;
						Flat3[K].L.push_back({ Wide, Wide, std::move(Copies[K][I]) });
					}
				}
			}
			C.Flat = Flat3.data();
		}
		P.Cars.push_back(C);
		std::vector<LandGear::Load> Gear;
		if (bNew)
		{
			std::vector<LandGear::Thing> Things;
			LandGear::Rack(*M).Pack(W.Seed, W.Nation, Gear, &Things);
			for (const LandGear::Thing& T : Things)
			{
				static const char* const Names[] = { "roll", "pack", "crate", "can", "links" };
				std::printf("%s %u: a %s on %s at %.2f %.2f %.2f\n", W.Model.c_str(), W.Seed, Names[T.What], M->Bodies[static_cast<size_t>(T.Body)].Name.c_str(), T.At.X, T.At.Y, T.At.Z);
			}
		}
		LandKit::Vehicle Ve;
		Ve.PinPose(*M, W.Pin, Flat);
		for (size_t B = 0; B < M->Bodies.size(); ++B)
		{
			const LandKit::Body& Bo = M->Bodies[B];
			const LandKit::Place& Pl = Ve.Bodies()[B];
			const auto Add = [&](const LandKit::Mesh& Me, const LandArmour::Points& Pt, const uint8_t* Colours = nullptr)
			{
				auto Point = [&](uint32_t I, Corner& Co, V& Pos)
				{
					const LandKit::V3 A = Pl.Point(LandKit::V3(Me.Points[I * 3], Me.Points[I * 3 + 1], Me.Points[I * 3 + 2]));
					const LandKit::V3 N = Pl.Way(LandKit::V3(Me.Normals[I * 3], Me.Normals[I * 3 + 1], Me.Normals[I * 3 + 2]));
					Pos = V(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(A.Z));
					Co.N = V(static_cast<float>(N.X), static_cast<float>(N.Y), static_cast<float>(N.Z));
					const uint8_t* Four = Colours ? Colours + I * 4 : &Me.Colours[I * 4];
					Co.Paint = V(Four[0] / 255.0f, Four[1] / 255.0f, Four[2] / 255.0f);
					Co.Whole = Four[3] / 255.0f;
					Co.U = Pt.Pair[0][I * 2];
					Co.W = Pt.Pair[0][I * 2 + 1];
					Co.Rest = V(Pt.Pair[1][I * 2], Pt.Pair[1][I * 2 + 1], Pt.Pair[2][I * 2]);
					Co.Kind = Pt.Pair[2][I * 2 + 1];
					Co.Soot = Pt.Pair[3][I * 2];
					Co.High = Pt.Pair[3][I * 2 + 1];
				};
				for (size_t T = 0; T + 2 < Me.Triangles.size(); T += 3)
				{
					Face Fa;
					V Q[3];
					for (size_t K = 0; K < 3; ++K)
					{
						Point(Me.Triangles[T + K], Fa.C[K], Q[K]);
					}
					Fa.E1 = Q[1] - Q[0];
					Fa.E2 = Q[2] - Q[0];
					Fa.Car = static_cast<int>(P.Cars.size()) - 1;
					P.Faces.push_back(Fa);
					P.At.push_back(Q[0]);
				}
			};
			LandArmour::Points Pt;
			if (bWorn)
			{
				// (as the crowd's pieces give the chip its points: this body by itself, a piece of one)
				LandKit::FarSplit Split;
				Split.StandIn.assign(M->Bodies.size(), Bo.Far.Triangles.empty() ? 1 : 0);
				LandKit::FarPiece Piece;
				Piece.Bodies = { static_cast<int>(B) };
				std::vector<uint8_t> Colours;
				LandArmour::PointsOf(*M, Split, Piece, Pt, Colours);
				Add(Split.Level(*M, static_cast<int>(B)), Pt, Colours.data());
				continue;
			}
			LandArmour::PointsOf(*M, Bo, bFar ? Bo.Far : Bo.Near, Pt);
			Add(bFar ? Bo.Far : Bo.Near, Pt);
			for (const LandGear::Load& L : Gear)
			{
				if (L.Body == static_cast<int>(B))
				{
					LandArmour::PointsOf(Bo, L.Mesh, L.Stuff, Pt);
					Add(L.Mesh, Pt);
				}
			}
		}
	}
	std::vector<uint8_t> Out;
	P.Paint(Out);
	std::ofstream O(argv[5], std::ios::binary);
	O << "P6\n" << P.S.W << " " << P.S.H << "\n255\n";
	O.write(reinterpret_cast<const char*>(Out.data()), static_cast<std::streamsize>(Out.size()));
	return O ? 0 : 1;
}
