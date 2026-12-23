// (the field's own painter, its insides used: this file is built in place of land_field_picture.cpp)
#include "../land_field/land_field_picture.cpp"

#include "land_topple_picture.h"

namespace LandFieldPicture
{
	namespace
	{
		uint8_t LookOf(int Look) { return static_cast<uint8_t>(Look == 1 ? MatLeaves : Look == 2 ? MatBlades : MatGround); }

		/** Gather, less what is gone and the ground that is cut, and with what is laid over it. */
		void GatherLaid(Scene& S, const LandField::Ground& G, const View& Cull, const V3& Eye, const std::vector<LandField::Placed>& Clutter, const LandTopplePicture::Laid& What)
		{
			const auto Add = [&S](const LandField::Mesh& M, uint8_t Mat)
			{
				if (M.Empty())
				{
					return;
				}
				Draw D;
				D.M = &M;
				D.Mat = Mat;
				S.Draws.push_back(D);
				S.Tris += M.Tris();
			};
			for (size_t K = 0; K < G.Tiles().size(); ++K)
			{
				const LandField::Tile& T = G.Tiles()[K];
				const V3 C{ 0.5 * (T.X0 + T.X1), 0.5 * (T.Y0 + T.Y1), 0.5 * (T.ZMin + T.ZMax) };
				if (!Cull.Sees(C, 0.5 * std::sqrt((T.X1 - T.X0) * (T.X1 - T.X0) + (T.Y1 - T.Y0) * (T.Y1 - T.Y0)) + 40.0))
				{
					continue;
				}
				const int I = static_cast<int>(K);
				if (What.Ground && What.Ground->IsSplit(I))
				{
					for (int P = 0; P < LandCrater::Dug::Split * LandCrater::Dug::Split; ++P)
					{
						Add(What.Ground->PartOf({ I, P }), MatGround);
					}
				}
				else
				{
					const double DX = std::max({ 0.0, T.X0 - Eye.X, Eye.X - T.X1 }), DY = std::max({ 0.0, T.Y0 - Eye.Y, Eye.Y - T.Y1 });
					Add(std::hypot(DX, DY) < 700.0 ? T.Near : T.Far, MatGround);
				}
				Add(T.Built, MatGround);
			}
			for (const LandField::Tile& T : G.Ring())
			{
				Add(T.Near, MatGround);
			}
			if (What.Holes)
			{
				for (int P = 0; P < What.Holes->Patches(); ++P)
				{
					for (const LandField::Mesh& M : What.Holes->PatchAt(P).Sections)
					{
						Add(M, MatGround);
					}
				}
			}
			const auto Place = [&](const LandField::Placed& P)
			{
				const LandField::BaseMesh& Bm = G.BaseOf(P.Kind);
				const bool bNear = std::hypot(P.X - Eye.X, P.Y - Eye.Y, P.Z - Eye.Z) < std::max(Bm.FarFrom, 160.0f);
				const LandField::Mesh& M = bNear ? Bm.Near : Bm.Far;
				const double R = std::max(static_cast<double>(Bm.Radius) * P.Scale, 0.5 * Bm.Height * P.ScaleZ) + 0.5;
				if (M.Empty() || !Cull.Sees({ P.X, P.Y, P.Z + 0.5 * Bm.Height * P.ScaleZ }, R))
				{
					return;
				}
				Draw D;
				D.bPlaced = true;
				D.X = P.X;
				D.Y = P.Y;
				D.Z = P.Z;
				D.C = std::cos(P.Yaw);
				D.S = std::sin(P.Yaw);
				D.Scale = P.Scale;
				D.ScaleZ = P.ScaleZ;
				D.Tint[0] = P.Tint.R / 128.0f;
				D.Tint[1] = P.Tint.G / 128.0f;
				D.Tint[2] = P.Tint.B / 128.0f;
				if (bNear && (!Bm.Cards.Empty() || !Bm.Sprigs.Empty()))
				{
					const bool bCards = LeafPicture().Ok() && !Bm.Cards.Empty();
					Draw L = D;
					L.M = bCards ? &Bm.Cards : &Bm.Sprigs;
					L.Cards = bCards ? &LeafPicture() : nullptr;
					L.Mat = MatLeaves;
					if (!L.M->Empty())
					{
						S.Draws.push_back(L);
						S.Tris += L.M->Tris();
					}
				}
				D.M = &M;
				D.Mat = MatOf(P.Kind, Bm);
				S.Draws.push_back(D);
				S.Tris += M.Tris();
			};
			for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
			{
				const LandField::Base Kind = static_cast<LandField::Base>(B);
				const std::vector<LandField::Placed>& Them = G.Instances(Kind);
				for (size_t K = 0; K < Them.size(); ++K)
				{
					if (!What.Gone || !What.Gone(Kind, static_cast<uint32_t>(K)))
					{
						Place(Them[K]);
					}
				}
			}
			for (const LandField::Placed& P : Clutter)
			{
				if (!What.Bare || !What.Bare(P.X, P.Y))
				{
					Place(P);
				}
			}
			for (const LandTopplePicture::Piece& P : What.Pieces)
			{
				if (P.Mesh.Empty())
				{
					continue;
				}
				Draw D;
				D.M = &P.Mesh;
				D.Cards = P.bCards ? &LeafPicture() : nullptr;
				D.Mat = LookOf(P.Look);
				S.Draws.push_back(D);
				S.Tris += P.Mesh.Tris();
			}
		}
	}
}

namespace LandTopplePicture
{
	using namespace LandFieldPicture;

	bool Cards() { return LeafPicture().Ok(); }

	bool Paint(const LandField::Ground& G, const LandField::Field& F, const Sky& Sk, const Eye& From, const Laid& What, const std::string& Path)
	{
		const auto T0 = std::chrono::steady_clock::now();
		for (int K = 0; K < 256; ++K)
		{
			LinearOf[K] = static_cast<float>(Linear(K));
		}
		Light L = Morning(Sk);
		L.AnchorU = 0.25 - 0.00025 * F.Depth();
		L.AnchorV = 0.25 - 0.00025 * F.Width();
		const V3 At{ From.X, From.Y, From.Z };
		const View V = Looking(At, From.Yaw, From.Pitch, From.Fov, 2 * From.W, 2 * From.H);
		std::vector<LandField::Placed> Clutter;
		G.Clutter(At.X - 70.0, At.Y - 70.0, At.X + 70.0, At.Y + 70.0, Clutter);
		const V3 Ahead{ std::cos(From.Yaw), std::sin(From.Yaw), 0.0 };
		Shadow Maps[2];
		for (int K = 0; K < 2; ++K)
		{
			Shadow& S = Maps[K];
			const double Size = K == 0 ? 110.0 : 900.0;
			S.V = FromSun(L.Sun, At + Ahead * (K == 0 ? 38.0 : 320.0), Size, 4096);
			S.Texel = Size / 4096;
			S.Soft = K == 0 ? 2.5 : 1.3;
			S.T.Init(4096, 4096, true);
			Scene Sc;
			GatherLaid(Sc, G, S.V, At, Clutter, What);
			Rasterize(S.T, S.V, Sc.Draws, false);
		}
		Target T;
		T.Init(V.W, V.H, false);
		Scene Sc;
		GatherLaid(Sc, G, V, At, Clutter, What);
		Rasterize(T, V, Sc.Draws, true);
		const std::vector<const Shadow*> Order = { &Maps[0], &Maps[1] };
		const std::vector<uint8_t> Pic = Shade(T, V, L, Order, true, 2, nullptr, nullptr);
		std::printf("  painted in %.1f s\n", Seconds(T0));
		return Save(Path, V.W / 2, V.H / 2, Pic);
	}
}
