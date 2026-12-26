#pragma once

#include "Battle/LandField.h"

#include <array>
#include <cstdint>

/**
 * The ground battle's grass and corn as slabs of the field (release 2, the trial "thickgrass"; Brian, 24 December:
 * "improving the graphics", "like I'm watching a World War II movie"). Until now a tuft was fourteen strips in a bunch as
 * wide as a hand, so a meadow read as a lawn with pot plants on it, and a bundle of wheat was three dozen flat planks,
 * each with a blade three centimetres across for its ear. Here a clump is a few standing cards a metre across, each a
 * picture of a hundred blades or forty stalks with nodding ears (T_LandGrass, Tools/land_look/make_grass_textures.py;
 * M_LandGrass), and over them a few solid blades that arch out, for the lens that looks down on it.
 *
 * It fills a LandField::BaseMesh: Near the solid blades, Cards the cards with their places on the picture, bGrass set.
 * A card is drawn by both its faces, each its own triangles with normals that lean to the sky: the material is one-sided
 * (a two-sided one turns a normal round on its back face, and half the meadow went dark). Without M_LandGrass the game
 * keeps the old clumps (LandBattle takes the word away). Engine-free, metres, z up, the origin at the clump's foot.
 */
namespace LandGrass
{
	/** What the ground it stands in is like. */
	struct Where
	{
		bool bSteppe = false; // the black earth's open grass: feather grass and a fallow's weeds, gone buff
		bool bSnow = false;   // snow lies: what stands out of it is dead and straw-coloured, bunches of blades and no slabs
	};

	/** The base B's mesh grown anew into M (its FarFrom kept but for the sward's): the tuft, the tall grass, the wheat,
	 * the wheat's single stalks near the lens, the flowers and the sward. False, and M untouched, for any other. */
	bool Regrow(LandField::Base B, LandField::BaseMesh& M, uint64_t Seed, const Where& Here);

	/** What a region's own clutter grows (LandScape::Region::SlabOf), and so which of the picture's cells it is made of. */
	enum class Slab : uint8_t
	{
		None,    // no grass: it keeps the region's mesh
		Turf,    // the short grass itself
		Tuft,    // a tuft to the knee, the pasture's
		Tall,    // to the hip and over: a hay meadow, reeds, the jungle's kunai
		Feather, // feather grass and other fine silvery awns
		Weeds,   // a headland's weeds with their seed heads
		Corn,    // a bundle of wheat, oats or millet
		Row,     // young corn: a drill row of it along x
		Rows,    // four rows 0.3 m apart along x: the paddy's rice
		Bank     // a length of earth bank along x keeps its own mesh, and is grown over: its crown and its sides
	};

	/** A region's clutter M grown anew as slabs of the kind What: as tall as its own mesh was, and in its colours, so that
	 * the region's dressing (its months' tints and heights) goes on holding; bSnow: with snow lying a tuft is a lone bunch
	 * of dead blades, no slabs. False, and M untouched, for None. */
	bool Retuft(Slab What, LandField::BaseMesh& M, uint64_t Seed, bool bSnow);

	/** A wisp of cut hay lying on a heap (LandField's HayHeap): three rows of three places from its root down to its loose
	 * end, and the heap's own way out at each. */
	struct Wisp
	{
		std::array<std::array<double, 3>, 9> At{}, Out{};
	};
	/** Lays it into M, a heap's Cards: the middle of the picture's tall grass, its roots at the first row, painted Root
	 * there and End at the last; Which and bFlip which of four it is; bBoth: seen from behind too (one that stands off the
	 * heap's outline). The heap's bGrass says whose picture it is. */
	void Lay(LandField::Mesh& M, const Wisp& W, int Which, bool bFlip, bool bBoth, const LandField::Rgb8& Root, const LandField::Rgb8& End);

	/** Draws the outer points of a grass's Cards in to the blades of their cells (LandGrassCuts.h), so that the graphics chip
	 * does not look through the empty air over a clump and at its corners. Each point moves within its own flat part of its
	 * card, its place on the picture and its light with it: the picture stays, and so do the count of points, the triangles
	 * and the colours. Called when the base has been measured, for its height and its reach are the whole cards'. A card of
	 * no outline (a haycock's wisp) stays as it is. */
	void DrawIn(LandField::Mesh& Cards);

	/** How far round the eye the slabs are laid, metres each way (LandCarpet's EyeHalf is the old clumps', 45), and where
	 * they melt into the field, so that the ripe corn does not end in a wall: past MeltFrom each clump sinks into the
	 * ground over MeltOver metres, sooner or later by a number of its own, and none stands at LaidTo. */
	constexpr double LaidTo = 62.0, MeltFrom = 34.0, MeltOver = 8.0;

	/** The share of a clump's height that stands at Dist metres from the eye, Own its number (0 to 1): M_LandGrass's
	 * world position offset does the same (build_content.py, build_land_grass; the numbers handed over by LandBattle). */
	inline double Stands(double Dist, double Own)
	{
		const double From = MeltFrom + (LaidTo - MeltOver - MeltFrom) * Own, T = (Dist - From) / MeltOver;
		return T <= 0.0 ? 1.0 : T >= 1.0 ? 0.0 : 1.0 - T;
	}
}
