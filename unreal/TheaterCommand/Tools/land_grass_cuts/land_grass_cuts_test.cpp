// The cloud test of the grass's and the corn's cards drawn in to their blades (LandGrass::DrawIn, the outlines of
// Battle/LandGrassCuts.h): the game's own LandGrass, no engine. Every kind of grass is grown as the game grows it (the
// tuft, the tall grass, the wheat, the flowers and the sward, in the west and on the steppe; each region's own clutter,
// from a hand to twice a man high), from many seeds, and laid beside itself drawn in. What it holds:
//
//  1. The same count of points, the same triangles in the same order, the same colours.
//  2. No triangle is turned over or tipped: each lies in the plane it lay in and looks the same way.
//  3. The picture stays: a point stands where the card before showed the point's place on the picture, to a twentieth of a
//     millimetre, with the light it had there.
//  4. Nothing grows: the drawn-in card lies inside the whole one, no higher and no wider.
//  5. It does something: every kind of card but the rice's sheaves (whose cell is full to its corners) is smaller. Said:
//     how much of each kind's cards is left.
//  6. Drawn in twice is drawn in once; and a wisp of hay, which has no outline, stays to the bit.
//
// Whether every blade lies inside its outline is asked of the picture itself: Tools/land_look/make_grass_cuts.py --check.
#include "Battle/LandGrass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
	using LandField::BaseMesh;
	using LandField::Mesh;
	using LandField::Rgb8;
	using Three = std::array<double, 3>;

	int Checks = 0, Fails = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Fails;
		std::printf("  FAIL %s\n", What.c_str());
	}

	Three At(const std::vector<float>& From, size_t P) { return { From[3 * P], From[3 * P + 1], From[3 * P + 2] }; }
	Three Less(const Three& A, const Three& B) { return { A[0] - B[0], A[1] - B[1], A[2] - B[2] }; }
	Three Cross(const Three& A, const Three& B) { return { A[1] * B[2] - A[2] * B[1], A[2] * B[0] - A[0] * B[2], A[0] * B[1] - A[1] * B[0] }; }
	double Dot(const Three& A, const Three& B) { return A[0] * B[0] + A[1] * B[1] + A[2] * B[2]; }
	double Long(const Three& A) { return std::sqrt(Dot(A, A)); }
	/** A triangle's way out, as long as twice its area. */
	Three Out(const Mesh& M, size_t T)
	{
		const Three A = At(M.Positions, M.Triangles[3 * T]);
		return Cross(Less(At(M.Positions, M.Triangles[3 * T + 1]), A), Less(At(M.Positions, M.Triangles[3 * T + 2]), A));
	}

	/** One kind grown: Whole its cards as they were, Drawn the same drawn in. Gives the share of their area left. */
	double Beside(const std::string& Name, const Mesh& Whole, const Mesh& Drawn)
	{
		Check(Whole.Points() == Drawn.Points() && Whole.Triangles == Drawn.Triangles && Whole.Uvs.size() == Drawn.Uvs.size(), Name + ": the same points and triangles");
		bool bPainted = Whole.Colours.size() == Drawn.Colours.size();
		for (size_t P = 0; bPainted && P < Whole.Colours.size(); ++P)
			bPainted = Whole.Colours[P].R == Drawn.Colours[P].R && Whole.Colours[P].G == Drawn.Colours[P].G && Whole.Colours[P].B == Drawn.Colours[P].B;
		Check(bPainted, Name + ": the same colours");
		double Was = 0.0, Is = 0.0, Tipped = 1.0, Off = 0.0, Turned = 1.0;
		size_t Lost = 0;
		for (size_t T = 0; T < Whole.Tris(); ++T)
		{
			const Three N0 = Out(Whole, T), N1 = Out(Drawn, T);
			Was += 0.5 * Long(N0);
			Is += 0.5 * Long(N1);
			if (Long(N1) > 1e-7) Tipped = std::min(Tipped, Dot(N0, N1) / (Long(N0) * Long(N1)));
		}
		// (each point's place on the picture looked up on the card before: in the triangles that hold the point's own number,
		// and their neighbours in the same flat part, which are the two before or after)
		for (size_t P = 0; P < Drawn.Points(); ++P)
		{
			const double U = Drawn.Uvs[2 * P], V = Drawn.Uvs[2 * P + 1];
			double Best = 1e9, Best1 = 0.0;
			for (size_t T = 0; T < Whole.Tris(); ++T)
			{
				bool bMine = false;
				for (size_t Q = T / 2 * 6; Q < T / 2 * 6 + 6; ++Q) bMine |= Whole.Triangles[Q] == P;
				if (!bMine) continue;
				const uint32_t* I = &Whole.Triangles[3 * T];
				const auto Uv = [&Whole](uint32_t K, int Axis) { return static_cast<double>(Whole.Uvs[2 * K + static_cast<size_t>(Axis)]); };
				const double Ax = Uv(I[1], 0) - Uv(I[0], 0), Ay = Uv(I[1], 1) - Uv(I[0], 1), Bx = Uv(I[2], 0) - Uv(I[0], 0), By = Uv(I[2], 1) - Uv(I[0], 1);
				const double Area = Ax * By - Ay * Bx, X = U - Uv(I[0], 0), Y = V - Uv(I[0], 1);
				const double B = (X * By - Y * Bx) / Area, C = (Ax * Y - Ay * X) / Area, A = 1.0 - B - C;
				if (std::min({ A, B, C }) < -1e-3) continue;
				Three Stood{}, Lit{};
				for (size_t Axis = 0; Axis < 3; ++Axis)
				{
					Stood[Axis] = A * Whole.Positions[3 * I[0] + Axis] + B * Whole.Positions[3 * I[1] + Axis] + C * Whole.Positions[3 * I[2] + Axis];
					Lit[Axis] = A * Whole.Normals[3 * I[0] + Axis] + B * Whole.Normals[3 * I[1] + Axis] + C * Whole.Normals[3 * I[2] + Axis];
				}
				const double Far = Long(Less(Stood, At(Drawn.Positions, P)));
				if (Far >= Best) continue;
				Best = Far;
				Best1 = Dot(Lit, At(Drawn.Normals, P)) / (Long(Lit) * Long(At(Drawn.Normals, P)));
			}
			if (Best > 1e8) ++Lost;
			else
			{
				Off = std::max(Off, Best);
				Turned = std::min(Turned, Best1);
			}
		}
		Check(Tipped > 0.9999, Name + ": no triangle turned over or tipped (the most: " + std::to_string(Tipped) + ")");
		Check(Lost == 0, Name + ": " + std::to_string(Lost) + " points stand outside the card's own flat parts");
		Check(Off < 5e-5, Name + ": the picture stays where it was (the most: " + std::to_string(1000.0 * Off) + " mm)");
		Check(Turned > 0.99999, Name + ": lit as before");
		Three Low{ 1e9, 1e9, 1e9 }, High{ -1e9, -1e9, -1e9 };
		bool bInside = true;
		for (size_t P = 0; P < Whole.Points(); ++P)
			for (size_t Axis = 0; Axis < 3; ++Axis)
			{
				Low[Axis] = std::min(Low[Axis], static_cast<double>(Whole.Positions[3 * P + Axis]));
				High[Axis] = std::max(High[Axis], static_cast<double>(Whole.Positions[3 * P + Axis]));
			}
		for (size_t P = 0; P < Drawn.Points(); ++P)
			for (size_t Axis = 0; Axis < 3; ++Axis) bInside &= Drawn.Positions[3 * P + Axis] > Low[Axis] - 1e-5 && Drawn.Positions[3 * P + Axis] < High[Axis] + 1e-5;
		Check(bInside, Name + ": no higher and no wider");
		Mesh Again = Drawn;
		LandGrass::DrawIn(Again);
		Check(Again.Positions == Drawn.Positions && Again.Uvs == Drawn.Uvs, Name + ": drawn in twice is drawn in once");
		return Was > 0.0 ? Is / Was : 1.0;
	}

	/** A region's own clump as its kit has it: blades Tall high in its colours; a bank: earth along x with blades on it. */
	BaseMesh Own(double Tall, bool bBank)
	{
		BaseMesh M;
		const auto Put = [&M](double X, double Y, double Z, const Rgb8& C) {
			M.Near.Positions.insert(M.Near.Positions.end(), { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) });
			M.Near.Normals.insert(M.Near.Normals.end(), { 0.0f, 0.0f, 1.0f });
			M.Near.Colours.push_back(C);
			return static_cast<uint32_t>(M.Near.Colours.size() - 1);
		};
		if (bBank)
		{
			const double Ys[4] = { -0.45, -0.18, 0.18, 0.45 }, Zs[4] = { -0.15, 0.25, 0.25, -0.15 };
			for (int K = 0; K < 3; ++K)
			{
				const uint32_t A = Put(-2.0, Ys[K], Zs[K], { 96, 78, 58 }), B = Put(2.0, Ys[K], Zs[K], { 96, 78, 58 });
				const uint32_t C = Put(2.0, Ys[K + 1], Zs[K + 1], { 96, 78, 58 }), D = Put(-2.0, Ys[K + 1], Zs[K + 1], { 96, 78, 58 });
				M.Near.Triangles.insert(M.Near.Triangles.end(), { A, B, C, A, C, D });
			}
		}
		for (int K = 0; K < 12; ++K)
		{
			const double X = 0.15 * std::cos(2.1 * K), Y = 0.15 * std::sin(2.1 * K), Foot = bBank ? 0.25 : 0.0;
			const uint32_t A = Put(X, Y, Foot, { 90, 88, 50 }), B = Put(X + 0.02, Y, Foot, { 90, 88, 50 }), C = Put(X, Y, Foot + Tall * (0.8 + 0.2 * (K % 2)), { 150, 142, 90 });
			M.Near.Triangles.insert(M.Near.Triangles.end(), { A, B, C });
		}
		return M;
	}
}

int main()
{
	using LandGrass::Slab;
	const auto Said = [](const std::string& Name, double Left, size_t Cards, bool bFull) {
		Check(bFull ? Left > 0.999 : Left < 0.97, Name + ": as much smaller as its cell lets it (" + std::to_string(Left) + " left)");
		std::printf("  %-26s %5.1f %% of its cards' area left (%zu clumps)\n", Name.c_str(), 100.0 * Left, Cards);
	};
	const std::pair<LandField::Base, const char*> Bases[] = { { LandField::Base::Tuft, "tuft" }, { LandField::Base::TallGrass, "tall grass" }, { LandField::Base::Wheat, "wheat" }, { LandField::Base::Flowers, "flowers" },
		{ LandField::Base::Sward, "sward" } };
	for (const bool bSteppe : { false, true })
		for (const auto& [Kind, Called] : Bases)
		{
			double Left = 0.0;
			const std::string Name = std::string(Called) + (bSteppe ? " on the steppe" : "");
			for (uint64_t Seed = 1; Seed <= 40; ++Seed)
			{
				BaseMesh M;
				Check(LandGrass::Regrow(Kind, M, Seed * 7919, { bSteppe, false }) && M.bGrass, Name + " is grown");
				Mesh Drawn = M.Cards;
				LandGrass::DrawIn(Drawn);
				Left += Beside(Name, M.Cards, Drawn) / 40.0;
			}
			Said(Name, Left, 40, false);
		}
	const std::pair<Slab, const char*> Slabs[] = { { Slab::Turf, "turf" }, { Slab::Tuft, "tuft" }, { Slab::Tall, "tall" }, { Slab::Feather, "feather" }, { Slab::Weeds, "weeds" }, { Slab::Corn, "corn" }, { Slab::Row, "drill row" },
		{ Slab::Rows, "rice" }, { Slab::Bank, "bank" } };
	for (const auto& [Kind, Called] : Slabs)
	{
		double Left = 0.0;
		size_t Clumps = 0;
		const std::string Name = std::string("a region's ") + Called;
		for (const double Tall : { 0.12, 0.35, 0.8, 1.5, 3.6 })
			for (uint64_t Seed = 1; Seed <= 10; ++Seed)
			{
				BaseMesh M = Own(Tall, Kind == Slab::Bank);
				Check(LandGrass::Retuft(Kind, M, Seed * 104729, false) && !M.Cards.Empty(), Name + " is grown");
				Mesh Drawn = M.Cards;
				LandGrass::DrawIn(Drawn);
				Left += Beside(Name, M.Cards, Drawn);
				++Clumps;
			}
		Said(Name, Left / static_cast<double>(Clumps), Clumps, Kind == Slab::Rows);
	}
	Mesh Hay;
	for (int K = 0; K < 8; ++K)
	{
		LandGrass::Wisp W;
		for (size_t P = 0; P < 9; ++P)
		{
			W.At[P] = { 0.2 * static_cast<double>(P % 3), 0.1 * K, 1.0 - 0.2 * static_cast<double>(P / 3) };
			W.Out[P] = { 0.0, -1.0, 0.2 };
		}
		LandGrass::Lay(Hay, W, K, K % 3 == 0, K % 2 == 0, { 120, 100, 60 }, { 170, 150, 90 });
	}
	Mesh Same = Hay;
	LandGrass::DrawIn(Same);
	Check(Same.Positions == Hay.Positions && Same.Uvs == Hay.Uvs && Same.Normals == Hay.Normals, "a wisp of hay stays to the bit");
	Mesh None;
	LandGrass::DrawIn(None);
	Check(None.Empty(), "nothing stays nothing");
	std::printf("%d checks, %d failed\n", Checks, Fails);
	return Fails == 0 ? 0 : 1;
}
