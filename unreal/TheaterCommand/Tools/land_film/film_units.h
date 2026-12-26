#pragma once

// The film maker's men, vehicles and guns: their points for a frame, which spots of the picture they cover, what each
// spot of them is made of (the men's cloth by Battle/LandClothChip.inl, the vehicles' worn skin by
// Battle/LandArmourSkin.inl, the very texts the game's chip runs), and their shapes in the sun's maps.
//
// Included by land_film.cpp after film_raster.h.

#include "Battle/LandArmourChip.h"
#include "Battle/LandArmourSkin.h"
#include "Battle/LandClothPack.h"
#include "Battle/LandGear.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandTeamGun.h"
#include "land_cloth_chip.h"

namespace LandFilm
{
	/** A number of 0 to 1 as the materials take a painted one to light: ^2.2. */
	inline float Lit22(float V)
	{
		static const std::vector<float> Of = [] {
			std::vector<float> T(4097);
			for (size_t K = 0; K < T.size(); ++K) T[K] = std::pow(static_cast<float>(K) / 4096.0f, 2.2f);
			return T;
		}();
		const float X = std::clamp(V, 0.0f, 1.0f) * 4096.0f;
		const size_t K = std::min<size_t>(4095, static_cast<size_t>(X));
		return Of[K] + (Of[K + 1] - Of[K]) * (X - static_cast<float>(K));
	}

	/** One body drawn this frame: its points in the field, and what its spots are made of. */
	struct Thing
	{
		enum Sort : uint8_t
		{
			Plain,     // its points' colours alone
			Armour,    // a vehicle near by: her worn skin
			ClothNear, // a dressed man near by: his cloth's pictures
			ClothFar   // a dressed man far off: his points' colours, worn already
		};
		Sort Is = Plain;
		bool bFlip = false; // (wound the other way about)
		float Rough = 0.7f, Shine = 0.3f;
		std::vector<float> At, N, C;  // three a point: where, which way, its colour (linear)
		std::vector<float> Extra;     // one a point: a far man's roughness; how much of a vehicle's paint the fire has had
		const uint32_t* Tri = nullptr;
		size_t Tris = 0;
		std::vector<uint32_t> Own;    // (its own list of triangles, where it does not draw them all)
		const float* Uv = nullptr;
		const Pic* Relief = nullptr;  // a man's, his level's
		const Pic* Wear = nullptr;
		float Bleach = 0.5f, Dirt = 0.7f;
		const LandArmour::Points* Pt = nullptr; // a vehicle's
		const LandArmour::Own* Used = nullptr;
		const Pic* Sheet = nullptr;
		V3 Mid;
		double R = 1.0;
		bool bSeen = false, bShades = false;
		bool bSmall = false;          // (a man or his gun: no shadow of his in a map too coarse for one)
		std::function<void(Thing&)> Make; // (its points, worked out by whoever is free)
	};

	/** The field as the men's and the vehicles' dirt needs it. */
	struct Mud
	{
		float Soil[3] = { 0.165f, 0.125f, 0.075f };
		float Rain = 0.0f, Snow = 0.0f;
		LandArmour::Field Armour;
	};

	/** What a spot of a man or a vehicle is. */
	struct Stuff
	{
		V3 N;
		double Colour[3] = {};
		double Rough = 0.7, Metal = 0.0, Shine = 0.3, Shade = 1.0;
	};

	/** Work sorted into rows of the picture by many hands and then drawn a row of rows each. */
	template <class T>
	struct Binned
	{
		struct Job
		{
			std::vector<T> Items;
			std::vector<std::pair<int, int>> Rows;
			std::vector<int> First, In;
		};
		std::vector<std::unique_ptr<Job>> Jobs;
		size_t Used = 0;
		void Begin(size_t N)
		{
			while (Jobs.size() < N) Jobs.push_back(std::make_unique<Job>());
			Used = N;
			for (size_t K = 0; K < N; ++K)
			{
				Jobs[K]->Items.clear();
				Jobs[K]->Rows.clear();
			}
		}
		static void Sort(Job& J, int Strips)
		{
			J.First.assign(static_cast<size_t>(Strips) + 1, 0);
			for (const auto& [R0, R1] : J.Rows)
				for (int R = R0; R <= R1; ++R) ++J.First[static_cast<size_t>(R) + 1];
			for (int R = 0; R < Strips; ++R) J.First[static_cast<size_t>(R) + 1] += J.First[static_cast<size_t>(R)];
			J.In.resize(static_cast<size_t>(J.First[static_cast<size_t>(Strips)]));
			std::vector<int> Put(J.First.begin(), J.First.end() - 1);
			for (size_t K = 0; K < J.Rows.size(); ++K)
				for (int R = J.Rows[K].first; R <= J.Rows[K].second; ++R) J.In[static_cast<size_t>(Put[static_cast<size_t>(R)]++)] = static_cast<int>(K);
		}
		template <class F>
		void Each(int Strips, const F& Do)
		{
			Hands().For(Strips, [&](int R) {
				for (size_t K = 0; K < Used; ++K)
				{
					const Job& J = *Jobs[K];
					if (J.First.empty()) continue;
					for (int At = J.First[static_cast<size_t>(R)]; At < J.First[static_cast<size_t>(R) + 1]; ++At)
					{
						const int Of = J.In[static_cast<size_t>(At)];
						Do(R, static_cast<int>(K), Of, J.Items[static_cast<size_t>(Of)]);
					}
				}
			});
		}
	};

	/** Everything that moves, for one frame. */
	class Units
	{
	public:
		struct Seen
		{
			uint32_t Thing = 0, Tri = 0;
			float X[3], Y[3], IZ[3];
		};
		std::vector<std::unique_ptr<Thing>> All;
		size_t Count = 0;
		std::vector<Seen> Faces;
		std::vector<uint32_t> Ids; // a spot's face, from 1; 0 none
		Mud Ground;
		size_t TrisSeen = 0;

		void Begin() { Count = 0; }
		Thing& Add()
		{
			if (Count == All.size()) All.push_back(std::make_unique<Thing>());
			Thing& T = *All[Count++];
			T.Is = Thing::Plain;
			T.bFlip = false;
			T.Rough = 0.7f;
			T.Shine = 0.3f;
			T.Tri = nullptr;
			T.Tris = 0;
			T.Uv = nullptr;
			T.Relief = T.Wear = T.Sheet = nullptr;
			T.Pt = nullptr;
			T.Used = nullptr;
			T.Own.clear();
			T.Extra.clear();
			T.bSeen = T.bShades = true;
			T.bSmall = false;
			T.Make = nullptr;
			return T;
		}

		void MakeAll()
		{
			Hands().For(static_cast<int>(Count), [this](int K) {
				Thing& T = *All[static_cast<size_t>(K)];
				if (T.Make) T.Make(T);
				// (which way it is wound: most of a handful of its faces against their own points' facings)
				double Vote = 0.0;
				const size_t Step = std::max<size_t>(1, T.Tris / 48);
				for (size_t F = 0; F < T.Tris; F += Step)
				{
					const uint32_t* I = &T.Tri[F * 3];
					V3 P[3], N;
					for (int C = 0; C < 3; ++C)
					{
						P[C] = { T.At[I[C] * 3], T.At[I[C] * 3 + 1], T.At[I[C] * 3 + 2] };
						N = N + V3{ T.N[I[C] * 3], T.N[I[C] * 3 + 1], T.N[I[C] * 3 + 2] };
					}
					Vote += Dot(Cross(P[1] - P[0], P[2] - P[0]), N) > 0.0 ? 1.0 : -1.0;
				}
				T.bFlip = Vote < 0.0;
			});
		}

		/** The jobs of a pass: runs of whole things, or parts of a big one. */
		struct Run
		{
			size_t Thing = 0, From = 0, To = 0;
		};
		std::vector<std::vector<Run>> Share(bool bShades) const
		{
			std::vector<std::vector<Run>> Out;
			size_t Have = 0;
			constexpr size_t Most = 4000;
			for (size_t K = 0; K < Count; ++K)
			{
				const Thing& T = *All[K];
				if (!(bShades ? T.bShades : T.bSeen) || T.Tris == 0) continue;
				for (size_t F = 0; F < T.Tris;)
				{
					if (Out.empty() || Have >= Most)
					{
						Out.emplace_back();
						Have = 0;
					}
					const size_t Take = std::min(T.Tris - F, Most - Have);
					Out.back().push_back({ K, F, F + Take });
					F += Take;
					Have += Take;
				}
			}
			return Out;
		}

		/** Their shapes into a map of the sun's. */
		void Throw(SunMap& M)
		{
			const std::vector<std::vector<Run>> Of = Share(true);
			const View& V = M.Still.V;
			const int Side = V.W, Strips = (Side + Strip - 1) / Strip;
			SunBins.Begin(Of.size());
			Hands().For(static_cast<int>(Of.size()), [&](int Which) {
				auto& J = *SunBins.Jobs[static_cast<size_t>(Which)];
				for (const Run& R : Of[static_cast<size_t>(Which)])
				{
					const Thing& T = *All[R.Thing];
					if ((T.bSmall && M.Still.Texel > 0.4) || !V.Sees(T.Mid, T.R + 0.5)) continue;
					for (size_t F = R.From; F < R.To; ++F)
					{
						Flat S;
						for (int C = 0; C < 3; ++C)
						{
							const float* P = &T.At[T.Tri[F * 3 + static_cast<size_t>(C)] * 3];
							const V3 Q = V.ToView({ P[0], P[1], P[2] });
							double SX, SY;
							V.ToScreen(Q.X, Q.Y, Q.Z, SX, SY);
							S.X[C] = static_cast<float>(SX);
							S.Y[C] = static_cast<float>(SY);
							S.Z[C] = static_cast<float>(Q.Z);
						}
						int R0, R1;
						if (!Rows(S.X, S.Y, Side, Side, R0, R1)) continue;
						J.Items.push_back(S);
						J.Rows.emplace_back(R0, R1);
					}
				}
				Binned<Flat>::Sort(J, Strips);
			});
			SunBins.Each(Strips, [&](int R, int, int, const Flat& S) { FillDepth(M.Moving.data(), Side, R * Strip, std::min(Side, (R + 1) * Strip), S.X, S.Y, S.Z); });
		}

		/** Into the picture's depths, over what the field left there. */
		void Draw(Target& T, const View& V)
		{
			const std::vector<std::vector<Run>> Of = Share(false);
			const int Strips = (T.H + Strip - 1) / Strip;
			Bins.Begin(Of.size());
			Hands().For(static_cast<int>(Of.size()), [&](int Which) {
				auto& J = *Bins.Jobs[static_cast<size_t>(Which)];
				for (const Run& R : Of[static_cast<size_t>(Which)])
				{
					const Thing& Th = *All[R.Thing];
					for (size_t F = R.From; F < R.To; ++F)
					{
						Seen S;
						S.Thing = static_cast<uint32_t>(R.Thing);
						S.Tri = static_cast<uint32_t>(F);
						bool bBehind = false;
						for (int C = 0; C < 3; ++C)
						{
							const float* P = &Th.At[Th.Tri[F * 3 + static_cast<size_t>(C)] * 3];
							const V3 Q = V.ToView({ P[0], P[1], P[2] });
							if (Q.Z < V.Near)
							{
								bBehind = true; // (a face through the lens: left out)
								break;
							}
							double SX, SY;
							V.ToScreen(Q.X, Q.Y, Q.Z, SX, SY);
							S.X[C] = static_cast<float>(SX);
							S.Y[C] = static_cast<float>(SY);
							S.IZ[C] = static_cast<float>(1.0 / Q.Z);
						}
						if (bBehind) continue;
						const double Area = (static_cast<double>(S.X[1]) - S.X[0]) * (static_cast<double>(S.Y[2]) - S.Y[0]) - (static_cast<double>(S.Y[1]) - S.Y[0]) * (static_cast<double>(S.X[2]) - S.X[0]);
						if (Th.bFlip ? Area <= 0.0 : Area >= 0.0) continue;
						int R0, R1;
						if (!Rows(S.X, S.Y, T.W, T.H, R0, R1)) continue;
						J.Items.push_back(S);
						J.Rows.emplace_back(R0, R1);
					}
				}
				Binned<Seen>::Sort(J, Strips);
			});
			std::vector<size_t> Base(Of.size() + 1, 0);
			for (size_t K = 0; K < Of.size(); ++K) Base[K + 1] = Base[K] + Bins.Jobs[K]->Items.size();
			TrisSeen = Base.back();
			Faces.resize(TrisSeen);
			Hands().For(static_cast<int>(Of.size()), [&](int K) { std::copy(Bins.Jobs[static_cast<size_t>(K)]->Items.begin(), Bins.Jobs[static_cast<size_t>(K)]->Items.end(), Faces.begin() + static_cast<std::ptrdiff_t>(Base[static_cast<size_t>(K)])); });
			Ids.resize(static_cast<size_t>(T.W) * static_cast<size_t>(T.H));
			Hands().For(Strips, [&](int R) { std::fill(Ids.begin() + static_cast<std::ptrdiff_t>(R) * Strip * T.W, Ids.begin() + static_cast<std::ptrdiff_t>(std::min(T.H, (R + 1) * Strip)) * T.W, 0u); });
			Bins.Each(Strips, [&](int R, int Job, int K, const Seen& S) {
				const uint32_t Id = static_cast<uint32_t>(Base[static_cast<size_t>(Job)] + static_cast<size_t>(K) + 1);
				const double AX = S.X[0], AY = S.Y[0], BX = S.X[1], BY = S.Y[1], CX = S.X[2], CY = S.Y[2];
				const double Area = (BX - AX) * (CY - AY) - (BY - AY) * (CX - AX), Inv = 1.0 / Area;
				const double A0x = (BY - CY) * Inv, A0y = (CX - BX) * Inv, A0 = (BX * CY - BY * CX) * Inv;
				const double A1x = (CY - AY) * Inv, A1y = (AX - CX) * Inv, A1 = (CX * AY - CY * AX) * Inv;
				const double A2x = -A0x - A1x, A2y = -A0y - A1y, A2 = 1.0 - A0 - A1;
				const double Zx = A0x * S.IZ[0] + A1x * S.IZ[1] + A2x * S.IZ[2], Zy = A0y * S.IZ[0] + A1y * S.IZ[1] + A2y * S.IZ[2], Z0 = A0 * S.IZ[0] + A1 * S.IZ[1] + A2 * S.IZ[2];
				const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ S.X[0], S.X[1], S.X[2] }) - 0.5f))), X1 = std::min(T.W - 1, static_cast<int>(std::floor(std::max({ S.X[0], S.X[1], S.X[2] }) - 0.5f)));
				const int Y0 = std::max(R * Strip, static_cast<int>(std::ceil(std::min({ S.Y[0], S.Y[1], S.Y[2] }) - 0.5f))), Y1 = std::min(std::min(T.H, (R + 1) * Strip) - 1, static_cast<int>(std::floor(std::max({ S.Y[0], S.Y[1], S.Y[2] }) - 0.5f)));
				for (int Yy = Y0; Yy <= Y1; ++Yy)
				{
					const double PY = Yy + 0.5;
					const double L0y = A0 + A0y * PY, L1y = A1 + A1y * PY, L2y = A2 + A2y * PY, Zr = Z0 + Zy * PY;
					for (int Xx = X0; Xx <= X1; ++Xx)
					{
						const double PX = Xx + 0.5;
						if (L0y + A0x * PX < 0.0 || L1y + A1x * PX < 0.0 || L2y + A2x * PX < 0.0) continue;
						const float Z = static_cast<float>(1.0 / (Zr + Zx * PX));
						const size_t At = static_cast<size_t>(Yy) * static_cast<size_t>(T.W) + static_cast<size_t>(Xx);
						if (Z >= T.Depth[At]) continue;
						T.Depth[At] = Z;
						Ids[At] = Id;
					}
				}
			});
		}

		/** What the thing seen at a spot is there. Across: how wide a spot is there, metres. */
		Stuff At(uint32_t Id, int X, int Y, const View& V, double Away) const
		{
			const Seen& S = Faces[Id - 1];
			const Thing& T = *All[S.Thing];
			const uint32_t* I = &T.Tri[static_cast<size_t>(S.Tri) * 3];
			const double AX = S.X[0], AY = S.Y[0], BX = S.X[1], BY = S.Y[1], CX = S.X[2], CY = S.Y[2];
			const double Inv = 1.0 / ((BX - AX) * (CY - AY) - (BY - AY) * (CX - AX));
			auto Weigh = [&](double PX, double PY, double (&W)[3]) {
				const double L0 = ((BX - PX) * (CY - PY) - (BY - PY) * (CX - PX)) * Inv, L1 = ((CX - PX) * (AY - PY) - (CY - PY) * (AX - PX)) * Inv, L2 = 1.0 - L0 - L1;
				const double Sum = L0 * S.IZ[0] + L1 * S.IZ[1] + L2 * S.IZ[2], K = 1.0 / Sum;
				W[0] = L0 * S.IZ[0] * K;
				W[1] = L1 * S.IZ[1] * K;
				W[2] = L2 * S.IZ[2] * K;
			};
			double W[3];
			Weigh(X + 0.5, Y + 0.5, W);
			auto Lay3 = [&](const float* Of, const double (&By)[3]) {
				V3 Out;
				for (int C = 0; C < 3; ++C) Out = Out + V3{ Of[I[C] * 3], Of[I[C] * 3 + 1], Of[I[C] * 3 + 2] } * By[C];
				return Out;
			};
			Stuff Out;
			Out.N = Unit(Lay3(T.N.data(), W));
			const V3 Paint = Lay3(T.C.data(), W);
			Out.Colour[0] = Paint.X;
			Out.Colour[1] = Paint.Y;
			Out.Colour[2] = Paint.Z;
			Out.Rough = T.Rough;
			Out.Shine = T.Shine;
			if (T.Is == Thing::Plain) return Out;
			if (T.Is == Thing::ClothFar)
			{
				Out.Rough = T.Extra[I[0]] * W[0] + T.Extra[I[1]] * W[1] + T.Extra[I[2]] * W[2];
				Out.Shine = 0.25;
				const double Top = 1.0 + std::clamp(Out.N.Z, 0.0, 1.0) * 0.08;
				for (double& C : Out.Colour) C *= Top;
				return Out;
			}
			if (T.Is == Thing::ClothNear)
			{
				namespace Chip3 = LandClothChipCpp;
				double Wx[3], Wy[3];
				Weigh(X + 1.5, Y + 0.5, Wx);
				Weigh(X + 0.5, Y + 1.5, Wy);
				auto UvAt = [&](const double (&By)[3], float (&O)[2]) {
					O[0] = O[1] = 0.0f;
					for (int C = 0; C < 3; ++C)
					{
						O[0] += static_cast<float>(By[C]) * T.Uv[I[C] * 2];
						O[1] += static_cast<float>(By[C]) * T.Uv[I[C] * 2 + 1];
					}
				};
				float U0[2], Ux[2], Uy[2];
				UvAt(W, U0);
				UvAt(Wx, Ux);
				UvAt(Wy, Uy);
				const V3 P0 = Lay3(T.At.data(), W), Px = Lay3(T.At.data(), Wx) - P0, Py = Lay3(T.At.data(), Wy) - P0;
				const float Dx[2] = { Ux[0] - U0[0], Ux[1] - U0[1] }, Dy[2] = { Uy[0] - U0[0], Uy[1] - U0[1] };
				const float Wide = static_cast<float>(T.Relief->L[0].W);
				const float Spots = std::sqrt(std::max(Dx[0] * Dx[0] + Dx[1] * Dx[1], Dy[0] * Dy[0] + Dy[1] * Dy[1])) * Wide * 0.7f;
				float N[4], M[4], Wv[4];
				T.Relief->See(U0[0], U0[1], Spots, true, N);
				T.Wear->See(U0[0], U0[1], Spots * static_cast<float>(T.Wear->L[0].W) / Wide, true, M);
				Weave->See(U0[0] * 34.0f, U0[1] * 34.0f, Spots * 34.0f * static_cast<float>(Weave->L[0].W) / Wide, true, Wv);
				Chip3::FLandCloth Cloth;
				Cloth.Pad = 0.0f;
				const Chip3::float2 Lean{ N[0] * 2.0f - 1.0f + (Wv[0] * 2.0f - 1.0f) * N[2] * 0.55f, N[1] * 2.0f - 1.0f + (Wv[1] * 2.0f - 1.0f) * N[2] * 0.55f };
				auto F3 = [](const V3& Q) { return Chip3::float3{ static_cast<float>(Q.X), static_cast<float>(Q.Y), static_cast<float>(Q.Z) }; };
				// (the picture's rows run down and so do the spots: ddy is the next one down)
				const Chip3::float3 Turned = Cloth.Relief(F3(Out.N), F3(Px), F3(Py), { Dx[0], Dx[1] }, { Dy[0], Dy[1] }, Lean);
				const Chip3::float4 Is = Cloth.Worked({ static_cast<float>(Paint.X), static_cast<float>(Paint.Y), static_cast<float>(Paint.Z) }, { M[0], M[1], M[2], M[3] }, T.Bleach, std::clamp(T.Dirt, 0.0f, 1.0f),
					{ Ground.Soil[0], Ground.Soil[1], Ground.Soil[2] }, Ground.Rain, Ground.Snow, N[3], Turned.z);
				if (std::isfinite(Turned.x + Turned.y + Turned.z)) Out.N = Unit({ Turned.x, Turned.y, Turned.z });
				const double Top = 1.0 + std::clamp(static_cast<double>(Turned.z), 0.0, 1.0) * 0.08;
				Out.Colour[0] = Is.x * Top;
				Out.Colour[1] = Is.y * Top;
				Out.Colour[2] = Is.z * Top;
				Out.Rough = Is.w;
				Out.Shine = 0.25;
				Out.Shade = N[3];
				return Out;
			}
			// a vehicle near by (Tools/land_armour/armour_picture.cpp's SkinAt, itself build_content.py's glue)
			using LandArmourChipCpp::float3;
			using LandArmourChipCpp::float4;
			auto F3 = [](const V3& Q) { return float3(static_cast<float>(Q.X), static_cast<float>(Q.Y), static_cast<float>(Q.Z)); };
			LandArmourChipCpp::FLandArmour Skin;
			Skin.Pad = 0.0f;
			auto RestOf = [&](uint32_t K) { return V3{ T.Pt->Pair[1][K * 2], T.Pt->Pair[1][K * 2 + 1], T.Pt->Pair[2][K * 2] }; };
			const V3 Ra = RestOf(I[0]), R1 = RestOf(I[1]) - Ra, R2 = RestOf(I[2]) - Ra, Rest = Ra + R1 * W[1] + R2 * W[2];
			auto Point = [&](int C) { return V3{ T.At[I[C] * 3], T.At[I[C] * 3 + 1], T.At[I[C] * 3 + 2] }; };
			const V3 E1 = Point(1) - Point(0), E2 = Point(2) - Point(0);
			const V3 Crossed = Cross(R1, R2), Face = Unit(Cross(E1, E2)), Ray = V.RayOf(X + 0.5, Y + 0.5);
			const float3 Sides = Skin.Sides(F3(Unit(Crossed)));
			const float Pixel = static_cast<float>(Away * V.Tan * 2.0 / V.W / std::max(0.25, std::fabs(Dot(Ray, Face))));
			const float Ts = 1.0f / 0.62f, Tm = 1.0f / 1.35f, Tb = 1.0f / 5.3f, Ta = 1.0f / 1.15f, Td = 1.0f / 2.7f;
			const float Sx = T.Used->Shift[0], Sy = T.Used->Shift[1], Sz = T.Used->Shift[2];
			const float Rx = static_cast<float>(Rest.X), Ry = static_cast<float>(Rest.Y), Rz = static_cast<float>(Rest.Z);
			auto See = [](const Pic& P, float U, float Vv, float Spots, bool bRepeat) {
				float O[4];
				P.See(U, Vv, Spots, bRepeat, O);
				return float4(O[0], O[1], O[2], O[3]);
			};
			// (the same three looks give the picture's numbers and its lean: read once)
			auto Three = [&](const Pic& P, float By, float Px, float Py, float3* Lean) {
				float4 Sum(0, 0, 0, 0);
				const float Spots = Pixel * By * static_cast<float>(P.L[0].W);
				if (Sides.x > 0.0f)
				{
					const float4 S0 = See(P, Ry * By + Px, Rz * By + Py, Spots, true);
					Sum = Sum + S0 * Sides.x;
					if (Lean) *Lean = *Lean + Skin.Lean(S0, float3(0, 1, 0), float3(0, 0, 1)) * Sides.x;
				}
				if (Sides.y > 0.0f)
				{
					const float4 S1 = See(P, Rx * By + Px, Rz * By + Py, Spots, true);
					Sum = Sum + S1 * Sides.y;
					if (Lean) *Lean = *Lean + Skin.Lean(S1, float3(1, 0, 0), float3(0, 0, 1)) * Sides.y;
				}
				if (Sides.z > 0.0f)
				{
					const float4 S2 = See(P, Rx * By + Px, Ry * By + Py, Spots, true);
					Sum = Sum + S2 * Sides.z;
					if (Lean) *Lean = *Lean + Skin.Lean(S2, float3(1, 0, 0), float3(0, 1, 0)) * Sides.z;
				}
				return Sum;
			};
			float3 LeanS(0, 0, 0), LeanM(0, 0, 0);
			const float4 St = Three(*Steel, Ts, Sx, Sy, &LeanS), Mu = Three(*MudPic, Tm, Sy, Sz, &LeanM);
			const float Broad = Three(*Steel, Tb, Sz, Sx, nullptr).w;
			const float Along = Sides.x > Sides.y ? Ry : Rx;
			const float Streak = See(*MudPic, Along * Ta + Sz, Rz * Td + Sx, Pixel * Ta * 1024.0f, true).w;
			const float Scrape = See(*Steel, Along * 0.42f + Sx, Rz * 5.1f + Sy, Pixel * 1.6f * 1024.0f, true).z;
			auto One = [&](const std::vector<float>& P, size_t Which) { return static_cast<float>(P[I[0] * 2 + Which] * W[0] + P[I[1] * 2 + Which] * W[1] + P[I[2] * 2 + Which] * W[2]); };
			const float4 Sheet = See(*T.Sheet, One(T.Pt->Pair[0], 0) * 0.5f + 0.5f, One(T.Pt->Pair[0], 1) * 0.5f + 0.5f, Pixel / 0.0078f, false);
			const float Burnt = T.Extra.empty() ? 0.0f : static_cast<float>(T.Extra[I[0]] * W[0] + T.Extra[I[1]] * W[1] + T.Extra[I[2]] * W[2]);
			const LandArmour::Own& Mine = *T.Used;
			const LandArmourChipCpp::FLandArmourSpot Is = Skin.Skin(F3(Paint), std::floor(T.Pt->Pair[2][I[0] * 2 + 1] + 0.5f), One(T.Pt->Pair[3], 1), static_cast<float>(Out.N.Z), Sheet, St, LeanS, Mu, LeanM, Streak, Scrape, Broad,
				float4(Mine.Mine[0], Mine.Mine[1], Mine.Mine[2], Mine.Mine[3]), float4(Mine.Also[0], Mine.Also[1], Mine.Also[2], Mine.Also[3]),
				float3(static_cast<float>(Ground.Armour.Soil[0]), static_cast<float>(Ground.Armour.Soil[1]), static_cast<float>(Ground.Armour.Soil[2])),
				std::clamp(One(T.Pt->Pair[3], 0), 0.0f, 1.0f), static_cast<float>(Ground.Armour.Wet) * 0.8f, static_cast<float>(Ground.Armour.Snow), Burnt, Skin.AwayOf(static_cast<float>(Away)));
			const float3 Nw = Skin.Facing(F3(Out.N), F3(E1), F3(E2), F3(R1), F3(R2), Is.Slope);
			if (std::isfinite(Nw.x + Nw.y + Nw.z) && Dot(Crossed, Crossed) > 1e-14) Out.N = Unit({ Nw.x, Nw.y, Nw.z });
			const double Top = 1.0 + std::clamp(Out.N.Z, 0.0, 1.0) * 0.08;
			Out.Colour[0] = Is.Colour.x * Top;
			Out.Colour[1] = Is.Colour.y * Top;
			Out.Colour[2] = Is.Colour.z * Top;
			Out.Rough = Is.Rough;
			Out.Metal = Is.Metal;
			Out.Shine = Is.Shine;
			Out.Shade = Is.Shade;
			return Out;
		}

		const Pic* Weave = nullptr;
		const Pic* Steel = nullptr;
		const Pic* MudPic = nullptr;

	private:
		struct Flat
		{
			float X[3], Y[3], Z[3];
		};
		static bool Rows(const float (&X)[3], const float (&Y)[3], int W, int H, int& R0, int& R1)
		{
			const double Ax = std::min({ X[0], X[1], X[2] }), Bx = std::max({ X[0], X[1], X[2] }), Ay = std::min({ Y[0], Y[1], Y[2] }), By = std::max({ Y[0], Y[1], Y[2] });
			if (!(Bx >= 0.5 && Ax <= W - 0.5 && By >= 0.5 && Ay <= H - 0.5)) return false;
			if (std::ceil(Ax - 0.5) > std::floor(Bx - 0.5) || std::ceil(Ay - 0.5) > std::floor(By - 0.5)) return false;
			R0 = std::max(0, static_cast<int>(std::ceil(Ay - 0.5))) / Strip;
			R1 = std::min(H - 1, static_cast<int>(std::floor(By - 0.5))) / Strip;
			return true;
		}
		Binned<Seen> Bins;
		Binned<Flat> SunBins;
	};
}
