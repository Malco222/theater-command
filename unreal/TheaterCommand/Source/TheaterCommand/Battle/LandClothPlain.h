#pragma once

#include "Battle/LandMen.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <vector>

/**
 * A plainer body for the far men dressed in cloth: tc.Speed.PlainMen, 0 as it comes (Battle/LandClothPlain.cpp). The thread
 * "Improve graphics while cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding
 * ways to make it run smoother".
 *
 * A dressed man's farthest size (LandMen::Cloth::Body[3]) is 595 to 784 triangles on 465 to 694 points, and he wears it from
 * 50 of the window's lines tall down to nothing: from the general's height 360 to 520 men stand 130 to 300 m off, 10 to 4
 * lines of the picture tall, every point of each bent on the chip by two bones, now and a frame before. Most of those points
 * sit closer together than a dot of the picture. Here his points are joined where no dot can tell, as the battle opens
 * (no soldier file is changed, and none is made): in plain C++, so the cloud test (Tools/land_cloth_plain) makes the same
 * body from the same files and looks at it standing, kneeling and lying.
 *
 * How: his points fall into cells of Cell metres at rest, and those of one cell that belong to the same piece of kit, wear
 * the same paint, are of the same kind and ride the same first bone become one point, at their middle. So no colour runs
 * into another, nothing he may leave behind is tied to what he keeps, and nothing is joined across a joint (he kneels and
 * lies as he did). What the "Fix the land battle bugs" thread asked for is kept: his gun's points are never joined ("rifles
 * and helmets carry the outline of a far man"), and his helmet and cap are joined in cells of half the size. Three more
 * cares, each found in the trial:
 *  - a thin thing dies of it (the radio man's aerial, a strap, a hand: its points fall into one or two cells and its
 *    triangles close to nothing). So each piece on each bone must keep AreaKept of its surface: one that does not is joined
 *    in cells of half the size, and failing that left as it is;
 *  - a plate's two sides fall into the same cell and would become one point facing nowhere, and the ink shows a triangle
 *    from its front only. So a cell's points that face against each other stay two points, and two triangles that differ
 *    only in which way they wind are both kept;
 *  - the middle of points on a round limb lies inside it. So a joined point stands Fuller metres out along its facing:
 *    over the 27 files, fourteen poses and sixteen sides he covers 0.993 of the dots his farthest size covers (under 0.967
 *    or over 1.016 in 1 picture in 100), and his outline lies 0.036 of a dot off at the nearest he is ever shown (27 lines
 *    tall), 0.021 at 13; no dot well inside him is left open, none well outside him filled (60,480 pictures).
 * What comes of it: 0.63 of the points and 0.83 of the triangles, over the 27 soldier files (10,125 points for 16,105).
 *
 * Who wears it: a man of the farthest size under Mark of the window's lines tall (at the usual lens about 65 m off in
 * the MacBook Air's timed window of 878 lines and about 133 m in the player's own of 1,786; his farthest size begins at
 * 50 lines), with the levels' own give either way. Nothing else of him changes:
 * his level is still the farthest, his helmet of another finish and his numbers are the same. A man torn by a shell (a gore
 * twin's file) never wears it: the ends of his limbs are small things of their own, and joined they opened or filled a
 * single dot in 1 picture in 300 of the trial.
 */
namespace LandClothPlain
{
	/** The switch (LandClothPlain.cpp; only the game has it): 0 nothing made, 1 made and worn past Mark, 2 made, not worn. */
	int Asked();

	/** Under that many of the window's lines tall a far man wears the plainer body (LandCloth's Place: LevelOf's measure). */
	constexpr double Mark = 26.0;
	/** Whether one that tall wears it, with LevelOf's give about what he wears now. */
	inline bool Past(double Pixels, bool bNow) { return Pixels < Mark * (bNow ? 1.05 : 0.95); }

	/** The cells (metres, at rest); how far out a joined point stands; the share of its surface a piece on a bone must
	 * keep; under what length a cell's mean facing says its points face against each other; and what the body must come
	 * down to in points to be worth a mesh of its own. */
	constexpr float Cell = 0.12f, FineCell = 0.06f, Fuller = 0.012f, AreaKept = 0.8f, ShortFacing = 0.5f;
	constexpr double Worth = 0.9;

	/** What was made of a level: its points and triangles and the level's own; the pieces on a bone it has, those joined in
	 * the finer cell because the coarse one cost them their surface, and those left as they were for that reason. */
	struct Tally
	{
		int Points = 0, Triangles = 0, FromPoints = 0, FromTriangles = 0;
		int Regions = 0, Halved = 0, Left = 0;
	};

	/**
	 * The plainer body of File's far level Far, into Out. False: File is a gore twin, Far is not a far level as LandMen
	 * reads one, or too little would be gained (Out is then not to be used: his far men are drawn as before).
	 */
	inline bool Make(const LandMen::Cloth& File, const LandMen::ClothLevel& Far, LandMen::ClothLevel& Out, Tally* Told = nullptr)
	{
		const size_t N = static_cast<size_t>(std::max(0, Far.Points));
		const size_t Tris = Far.Triangles.size() / 3;
		// (A gore twin keeps its level: the men a shell tears are a few, and the ends of their limbs are small things of
		// their own that the joining opened by a dot or closed by one, in 1 picture in 300 of the trial.)
		if (!File.Limbs.empty())
		{
			return false;
		}
		if (N == 0 || Tris == 0 || Far.Triangles.size() != Tris * 3 || Far.At.size() != N * 3 || Far.Facing.size() != N * 3 || Far.Part.size() != N
			|| Far.Part2.size() != N || Far.W2.size() != N || Far.Paint.size() != N || Far.Kit.size() != N || Far.Kind.size() != N || !Far.Uv.empty()
			|| (!Far.Tint.empty() && Far.Tint.size() != N * 3) || (!Far.Mul.empty() && Far.Mul.size() != N * 4))
		{
			return false;
		}
		for (const uint32_t Ix : Far.Triangles)
		{
			if (Ix >= N)
			{
				return false;
			}
		}
		const auto At = [&Far](size_t I, int C) { return Far.At[I * 3 + static_cast<size_t>(C)]; };
		const auto Facing = [&Far](size_t I, int C) { return Far.Facing[I * 3 + static_cast<size_t>(C)]; };

		// The pieces on a bone, and each one's cell: none for his gun, the finer for his helmet and what a bare head wears.
		std::vector<int> RegionOf(N, 0);
		std::vector<float> CellOf;
		{
			std::map<int, int> Known;
			for (size_t I = 0; I < N; ++I)
			{
				const int Id = static_cast<int>(Far.Kit[I]) * 256 + static_cast<int>(Far.Part[I]);
				const auto Found = Known.find(Id);
				if (Found != Known.end())
				{
					RegionOf[I] = Found->second;
					continue;
				}
				const uint32_t Bit = Far.Kit[I] < 32 ? (1u << Far.Kit[I]) : 0u;
				RegionOf[I] = static_cast<int>(CellOf.size());
				Known.emplace(Id, RegionOf[I]);
				CellOf.push_back((Bit & File.Gun) != 0u ? 0.f : (Bit & (File.OwnHelmet | File.Bare)) != 0u ? FineCell : Cell);
			}
		}
		const size_t Regions = CellOf.size();
		const std::vector<float> CellAsked = CellOf;
		// (a triangle is its lowest piece's, and its surface is counted there)
		std::vector<int> TriRegion(Tris, 0);
		const auto Surface = [](const float* A, const float* B, const float* C)
		{
			const double Ux = static_cast<double>(B[0]) - A[0], Uy = static_cast<double>(B[1]) - A[1], Uz = static_cast<double>(B[2]) - A[2];
			const double Vx = static_cast<double>(C[0]) - A[0], Vy = static_cast<double>(C[1]) - A[1], Vz = static_cast<double>(C[2]) - A[2];
			const double X = Uy * Vz - Uz * Vy, Y = Uz * Vx - Ux * Vz, Z = Ux * Vy - Uy * Vx;
			return 0.5 * std::sqrt(X * X + Y * Y + Z * Z);
		};
		std::vector<double> Before(Regions, 0.0);
		for (size_t T = 0; T < Tris; ++T)
		{
			const uint32_t* Three = &Far.Triangles[T * 3];
			TriRegion[T] = std::min({ RegionOf[Three[0]], RegionOf[Three[1]], RegionOf[Three[2]] });
			Before[static_cast<size_t>(TriRegion[T])] += Surface(&Far.At[Three[0] * 3], &Far.At[Three[1] * 3], &Far.At[Three[2] * 3]);
		}

		// Joined, and joined again more finely where a piece lost its surface: at most four times.
		std::vector<int> Group(N, 0);
		std::vector<int> Count;
		std::vector<float> Middle;
		size_t Groups = 0;
		for (int Pass = 0;; ++Pass)
		{
			using Key = std::tuple<int, int, int, uint32_t, int>;
			std::map<Key, int> Cells;
			std::vector<int> First;
			for (size_t I = 0; I < N; ++I)
			{
				const float Size = CellOf[static_cast<size_t>(RegionOf[I])];
				const uint32_t What = static_cast<uint32_t>(Far.Kit[I]) | (static_cast<uint32_t>(Far.Paint[I]) << 8) | (static_cast<uint32_t>(Far.Kind[I]) << 16)
					| (static_cast<uint32_t>(Far.Part[I]) << 24);
				const Key K = Size > 0.f
					? Key(static_cast<int>(std::floor(At(I, 0) / Size + 0.5f)), static_cast<int>(std::floor(At(I, 1) / Size + 0.5f)),
						static_cast<int>(std::floor(At(I, 2) / Size + 0.5f)), What, -1)
					: Key(0, 0, 0, What, static_cast<int>(I));
				const auto Put = Cells.emplace(K, static_cast<int>(First.size()));
				if (Put.second)
				{
					First.push_back(static_cast<int>(I));
				}
				Group[I] = Put.first->second;
			}
			// (a cell whose points face against each other: those turned from its first point are a point of their own)
			{
				const size_t Whole = First.size();
				std::vector<float> Sum(Whole * 3, 0.f);
				std::vector<int> Members(Whole, 0);
				for (size_t I = 0; I < N; ++I)
				{
					const size_t G = static_cast<size_t>(Group[I]);
					Sum[G * 3] += Facing(I, 0);
					Sum[G * 3 + 1] += Facing(I, 1);
					Sum[G * 3 + 2] += Facing(I, 2);
					++Members[G];
				}
				std::vector<int> Twin(Whole, -1);
				for (size_t I = 0; I < N; ++I)
				{
					const size_t G = static_cast<size_t>(Group[I]);
					const float Many = static_cast<float>(Members[G]);
					const float X = Sum[G * 3] / Many, Y = Sum[G * 3 + 1] / Many, Z = Sum[G * 3 + 2] / Many;
					if (X * X + Y * Y + Z * Z >= ShortFacing * ShortFacing)
					{
						continue;
					}
					const size_t F = static_cast<size_t>(First[G]);
					if (Facing(I, 0) * Facing(F, 0) + Facing(I, 1) * Facing(F, 1) + Facing(I, 2) * Facing(F, 2) < 0.f)
					{
						if (Twin[G] < 0)
						{
							Twin[G] = static_cast<int>(First.size());
							First.push_back(static_cast<int>(I));
						}
						Group[I] = Twin[G];
					}
				}
			}
			Groups = First.size();
			Count.assign(Groups, 0);
			Middle.assign(Groups * 3, 0.f);
			{
				std::vector<double> Sum(Groups * 3, 0.0);
				for (size_t I = 0; I < N; ++I)
				{
					const size_t G = static_cast<size_t>(Group[I]);
					Sum[G * 3] += At(I, 0);
					Sum[G * 3 + 1] += At(I, 1);
					Sum[G * 3 + 2] += At(I, 2);
					++Count[G];
				}
				for (size_t G = 0; G < Groups; ++G)
				{
					for (size_t C = 0; C < 3; ++C)
					{
						Middle[G * 3 + C] = static_cast<float>(Sum[G * 3 + C] / static_cast<double>(Count[G]));
					}
				}
			}
			if (Pass == 3)
			{
				break;
			}
			std::vector<double> After(Regions, 0.0);
			for (size_t T = 0; T < Tris; ++T)
			{
				const uint32_t* Three = &Far.Triangles[T * 3];
				After[static_cast<size_t>(TriRegion[T])] += Surface(&Middle[static_cast<size_t>(Group[Three[0]]) * 3], &Middle[static_cast<size_t>(Group[Three[1]]) * 3],
					&Middle[static_cast<size_t>(Group[Three[2]]) * 3]);
			}
			bool bAgain = false;
			for (size_t R = 0; R < Regions; ++R)
			{
				if (CellOf[R] > 0.f && After[R] < static_cast<double>(AreaKept) * Before[R])
				{
					CellOf[R] = CellOf[R] > 0.07f ? CellOf[R] * 0.5f : 0.f;
					bAgain = true;
				}
			}
			if (!bAgain)
			{
				break;
			}
		}

		// The triangles that are still triangles, each once as it winds; and the points they stand on, in their order.
		std::vector<uint32_t> Kept;
		Kept.reserve(Far.Triangles.size());
		std::vector<int> NewOf(Groups, -1);
		std::vector<int> Order;
		{
			std::set<std::tuple<int, int, int>> Seen;
			for (size_t T = 0; T < Tris; ++T)
			{
				const int A = Group[Far.Triangles[T * 3]], B = Group[Far.Triangles[T * 3 + 1]], C = Group[Far.Triangles[T * 3 + 2]];
				if (A == B || B == C || A == C)
				{
					continue;
				}
				const std::tuple<int, int, int> Wound = A < B && A < C ? std::make_tuple(A, B, C) : B < C ? std::make_tuple(B, C, A) : std::make_tuple(C, A, B);
				if (!Seen.insert(Wound).second)
				{
					continue;
				}
				for (const int G : { A, B, C })
				{
					if (NewOf[static_cast<size_t>(G)] < 0)
					{
						NewOf[static_cast<size_t>(G)] = static_cast<int>(Order.size());
						Order.push_back(G);
					}
					Kept.push_back(static_cast<uint32_t>(NewOf[static_cast<size_t>(G)]));
				}
			}
		}
		const size_t M = Order.size();
		if (M == 0 || Kept.empty() || static_cast<double>(M) > Worth * static_cast<double>(N))
		{
			return false;
		}

		// Each new point: where its points' middle is, a little out along their facing; the bones of the one nearest that
		// middle; their tints and wear evened.
		Out = LandMen::ClothLevel();
		Out.Points = static_cast<int>(M);
		Out.At.assign(M * 3, 0.f);
		Out.Facing.assign(M * 3, 0.f);
		Out.Part.assign(M, 0);
		Out.Part2.assign(M, 0);
		Out.W2.assign(M, 0.f);
		Out.Paint.assign(M, 0);
		Out.Kit.assign(M, 0);
		Out.Kind.assign(M, 0);
		Out.Tint.assign(Far.Tint.empty() ? 0 : M * 3, 0.f);
		Out.Mul.assign(Far.Mul.empty() ? 0 : M * 4, 0.f);
		Out.Triangles = std::move(Kept);
		std::vector<double> FacingSum(M * 3, 0.0), TintSum(Out.Tint.size(), 0.0), MulSum(Out.Mul.size(), 0.0);
		std::vector<float> Nearest(M, -1.f);
		for (size_t I = 0; I < N; ++I)
		{
			const size_t G = static_cast<size_t>(Group[I]);
			if (NewOf[G] < 0)
			{
				continue;
			}
			const size_t P = static_cast<size_t>(NewOf[G]);
			for (size_t C = 0; C < 3; ++C)
			{
				FacingSum[P * 3 + C] += Far.Facing[I * 3 + C];
			}
			for (size_t C = 0; C < 3 && !Far.Tint.empty(); ++C)
			{
				TintSum[P * 3 + C] += Far.Tint[I * 3 + C];
			}
			for (size_t C = 0; C < 4 && !Far.Mul.empty(); ++C)
			{
				MulSum[P * 4 + C] += Far.Mul[I * 4 + C];
			}
			const float Dx = At(I, 0) - Middle[G * 3], Dy = At(I, 1) - Middle[G * 3 + 1], Dz = At(I, 2) - Middle[G * 3 + 2];
			const float Off = Dx * Dx + Dy * Dy + Dz * Dz;
			if (Nearest[P] < 0.f || Off < Nearest[P])
			{
				Nearest[P] = Off;
				Out.Part[P] = Far.Part[I];
				Out.Part2[P] = Far.Part2[I];
				Out.W2[P] = Far.W2[I];
				Out.Paint[P] = Far.Paint[I];
				Out.Kit[P] = Far.Kit[I];
				Out.Kind[P] = Far.Kind[I];
				// (kept if the sum below comes to nothing)
				Out.Facing[P * 3] = Facing(I, 0);
				Out.Facing[P * 3 + 1] = Facing(I, 1);
				Out.Facing[P * 3 + 2] = Facing(I, 2);
			}
		}
		for (size_t P = 0; P < M; ++P)
		{
			const size_t G = static_cast<size_t>(Order[P]);
			const double Many = static_cast<double>(Count[G]);
			const double X = FacingSum[P * 3], Y = FacingSum[P * 3 + 1], Z = FacingSum[P * 3 + 2];
			const double Long = std::sqrt(X * X + Y * Y + Z * Z);
			if (Long > 1e-3 * Many)
			{
				Out.Facing[P * 3] = static_cast<float>(X / Long);
				Out.Facing[P * 3 + 1] = static_cast<float>(Y / Long);
				Out.Facing[P * 3 + 2] = static_cast<float>(Z / Long);
			}
			const float Push = Count[G] > 1 ? Fuller : 0.f;
			for (size_t C = 0; C < 3; ++C)
			{
				Out.At[P * 3 + C] = Middle[G * 3 + C] + Out.Facing[P * 3 + C] * Push;
			}
			for (size_t C = 0; C < 3 && !Out.Tint.empty(); ++C)
			{
				Out.Tint[P * 3 + C] = static_cast<float>(TintSum[P * 3 + C] / Many);
			}
			for (size_t C = 0; C < 4 && !Out.Mul.empty(); ++C)
			{
				Out.Mul[P * 4 + C] = static_cast<float>(MulSum[P * 4 + C] / Many);
			}
		}
		if (Told)
		{
			Told->Points = Out.Points;
			Told->Triangles = static_cast<int>(Out.Triangles.size() / 3);
			Told->FromPoints = Far.Points;
			Told->FromTriangles = static_cast<int>(Tris);
			Told->Regions = static_cast<int>(Regions);
			Told->Halved = Told->Left = 0;
			for (size_t R = 0; R < Regions; ++R)
			{
				Told->Halved += CellOf[R] > 0.f && CellOf[R] < CellAsked[R] ? 1 : 0;
				Told->Left += CellOf[R] <= 0.f && CellAsked[R] > 0.f ? 1 : 0;
			}
		}
		return true;
	}
}
