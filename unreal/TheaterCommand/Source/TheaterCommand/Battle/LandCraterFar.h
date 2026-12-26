#pragma once

#include "Battle/LandField.h"

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * A far shell hole without its loose soil: tc.Speed.FarHolesBare, 0 as it comes (Battle/LandCraterFar.cpp). The thread
 * "Improve graphics while cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding
 * ways to make it run smoother"; built at the asking of the thread "Fix the land battle bugs", whose LandCrater and torn
 * ground these are.
 *
 * What was found. A shell's hole has no far level and no end distance, and the holes of a battle pile up. Played through
 * the game's own cores, the Normandy recording (275 s) ends with 950 holes of 911,630 triangles and Prokhorovka's (277 s)
 * with 1,099 holes of 1,112,096 triangles on 924,250 points, where the whole field sends 370,000 to 720,000. A hole is
 * its bowl and thrown soil (nine rings, 43 % of its triangles), its clods and spray (20 %) and its loose lumps ("loosesoil",
 * 37 %): the loose parts are 57 % of the triangles and 70 % of the points, each a lump under a hand high.
 *
 * What cannot be seen. Drawn both ways (the general's height from two sides, 400 m up, a rise, a hill, a man's height
 * through a 40 degree lens; Normandy and Prokhorovka at their recordings' ends), every piece 250 m or more from the lens
 * drawn without its clods, spray and lumps: at most 49 dots of 712,000 differ by more than 4 of 255, and none by more
 * than 14. From 150 m on it shows from a man's height (lumps on a rim against the light), so no nearer. Fewer sides round
 * a far hole and fewer rings were tried and dropped: both show from above, by thousands of dots.
 *
 * What can. The same under snow and in a ruined city's pale dust (the land thread's warning) did show: 400 to 700 dots,
 * some by 38 of 255, all of them the dark clods and sooty spray on white; the lumps, which lie on the hole's own soil,
 * showed nowhere. So loose soil goes only where it does not stand out from the soil it lies on, hole by hole
 * (LandCrater::Field::LooseFaces: each lot's tone against the hole's own bowl and thrown soil nearest it, kept where
 * the mean is over 40 of 255). With that rule, as the game's own code makes the level and by the engine's own measure
 * (a piece's bounding sphere), in eight lands and five views each (Normandy, Prokhorovka, Vinnitsa, the Mediterranean,
 * desert, jungle, snow, a city): at most 41 dots of 712,000 differ by more than 4 of 255, at most 5 by more than 8,
 * none by more than 13. It takes 51 to 60 % of the holes' triangles off the general's view and the view from 400 m in
 * the six lands without snow, 42 to 48 % from a rise 70 m up, and 23 to 38 % under snow and in a city; of all the
 * holes of a battle 57 % of the triangles and 70 % of the points, under snow 37 and 41 %.
 *
 * What is done. Nothing of LandCrater's meshes changes: a hole is laid, cut, read and kept as before (the same to the
 * byte, both recordings), and a piece still changing is drawn whole as before. When a piece of the holes has stood
 * unchanged and is baked into its static mesh (ALandBattle::SettleTorn), that mesh gets a second level of detail: the
 * same piece without that loose soil (Bare, here), taken from where its nearest point is From metres off at the usual
 * 50 degree lens. The engine picks a level by the share of the screen the piece fills, so a long lens keeps the whole
 * hole further out by its zoom, and a shadow is thrown by the level that is drawn. One mesh and one draw a piece, as
 * before, so a hole is never bare for a frame beside the lens; the bowl's and the thrown soil's points are in the mesh
 * a second time (0.3 of the piece's points more, 0.6 under snow).
 *
 * The cloud test Tools/land_crater_far plays both recordings and checks every piece.
 */
namespace LandCraterFar
{
	/** How far off a piece's nearest point is where its holes go bare, at the usual 50 degree lens, metres. */
	constexpr double From = 250.0;

	/** The switch as asked (Battle/LandCraterFar.cpp, the engine's half): 0 nothing made, 1 made and drawn from From on,
	 * 2 made and never drawn (every hole whole at any distance, as with 0: for pricing the drawing alone). */
	int Asked();

	/**
	 * M without the triangles marked in Loose (a byte a triangle: LandCrater::Field::LooseFaces), on only the points the
	 * rest use, in the order they had: every point kept has its place, its normal and its colour to the bit (its mark and
	 * its place on a picture too, where M has them), every triangle kept its corners and its winding. Thin, where given
	 * (the painted surface's colours for M's points: LandField::ThinPaint), is carried over the same way into OutThin
	 * (what the game's meshes read of it: Colours, Whole, Lit), so the bowl and the thrown soil are painted as before.
	 * False, and nothing made, where no triangle is marked, the lists do not fit M, or nothing would be left.
	 */
	inline bool Bare(const LandField::Mesh& M, const std::vector<uint8_t>& Loose, const LandField::ThinPaint* Thin, LandField::Mesh& OutM, LandField::ThinPaint& OutThin)
	{
		OutM = LandField::Mesh();
		OutThin = LandField::ThinPaint();
		const size_t Points = M.Points(), Tris = M.Tris();
		if (Loose.size() != Tris || M.Positions.size() != 3 * Points || M.Normals.size() != 3 * Points)
		{
			return false;
		}
		const bool bUvs = M.Uvs.size() == 2 * Points, bMarks = M.Marks.size() == Points;
		const bool bThin = Thin && Thin->Colours.size() == Points && Thin->Whole.size() == Points;
		const bool bLit = bThin && Thin->Lit.size() == 2 * Points;
		if ((Thin && !bThin) || (!bUvs && !M.Uvs.empty()) || (!bMarks && !M.Marks.empty()) || (bThin && !bLit && !Thin->Lit.empty()))
		{
			return false;
		}
		constexpr uint32_t Unused = 0xFFFFFFFFu;
		std::vector<uint32_t> NewOf(Points, Unused);
		size_t Kept = 0;
		for (size_t T = 0; T < Tris; ++T)
		{
			if (Loose[T])
			{
				continue;
			}
			++Kept;
			for (size_t C = 0; C < 3; ++C)
			{
				const uint32_t P = M.Triangles[3 * T + C];
				if (P >= Points)
				{
					return false;
				}
				NewOf[P] = 0;
			}
		}
		if (Kept == 0 || Kept == Tris)
		{
			return false;
		}
		uint32_t Next = 0;
		for (size_t P = 0; P < Points; ++P)
		{
			if (NewOf[P] == Unused)
			{
				continue;
			}
			NewOf[P] = Next++;
			OutM.Positions.insert(OutM.Positions.end(), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * P), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * P + 3));
			OutM.Normals.insert(OutM.Normals.end(), M.Normals.begin() + static_cast<std::ptrdiff_t>(3 * P), M.Normals.begin() + static_cast<std::ptrdiff_t>(3 * P + 3));
			OutM.Colours.push_back(M.Colours[P]);
			if (bUvs)
			{
				OutM.Uvs.insert(OutM.Uvs.end(), { M.Uvs[2 * P], M.Uvs[2 * P + 1] });
			}
			if (bMarks)
			{
				OutM.Marks.push_back(M.Marks[P]);
			}
			if (bThin)
			{
				OutThin.Colours.push_back(Thin->Colours[P]);
				OutThin.Whole.push_back(Thin->Whole[P]);
			}
			if (bLit)
			{
				OutThin.Lit.insert(OutThin.Lit.end(), { Thin->Lit[2 * P], Thin->Lit[2 * P + 1] });
			}
		}
		OutM.Triangles.reserve(3 * Kept);
		for (size_t T = 0; T < Tris; ++T)
		{
			if (!Loose[T])
			{
				for (size_t C = 0; C < 3; ++C)
				{
					OutM.Triangles.push_back(NewOf[M.Triangles[3 * T + C]]);
				}
			}
		}
		return true;
	}
}
