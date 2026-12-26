#pragma once

#include "Battle/LandField.h"

#include <cstdint>

/**
 * The ground battle's trees and hedges grown leaf by leaf (release 2, the trial "leaftrees"; Brian, 22 December: "the
 * trees look blocky"). Until now a tree wore real leaves (cards cut out by a picture) only on its nearest level, over
 * solid dark lumps; past that it was 32 solid diamonds, and far off a six-sided ball on a post. Here every level is
 * wood and leaves: a trunk whose limbs fork and taper out to each lump of the crown, and over it cards that carry the
 * boughs' picture (T_LandBoughs, Tools/land_look/make_bough_textures.py; M_LandBoughs), small branch ends close by,
 * whole boughs further off, a score or so of them for the furthest. No solid stands in for leaves at any distance.
 *
 * It fills a LandField::BaseMesh: Near and Cards; Far and FarCards; Crown and CrownCards; bBoughs set, Sprigs left
 * empty (without M_LandBoughs the game keeps the old trees: LandBattle takes the word away). Engine-free, metres, z up,
 * the origin at the trunk's foot on every level, triangles facing out as LandField's own.
 */
namespace LandTree
{
	/** The cells of the boughs' picture (eight rows of four from its top left). */
	enum Cell : int
	{
		Oak = 0,
		Round = 1, // hazel, field maple
		Oval = 2,  // elm, beech, apple
		Thorn = 3, // hawthorn, blackthorn
		Ash = 4,
		Birch = 5, // birch, poplar
		Fir = 6,
		Pine = 7,
		Bough = 8,
		BoughTwo = 9,
		AiryBough = 10,
		FirBough = 11,
		Olive = 12, // olive, willow
		OliveBough = 13,
		DateLeaf = 14,
		Cypress = 15,
		Twigs = 16,
		TwigBough = 17,
		BirchTwigs = 18,
		ThornTwigs = 19,
		SnowFir = 20,
		SnowFirLimb = 21,
		Shoots = 22, // a willow's, their foot uppermost
		BigLeaf = 23,
		BigBough = 24,
		CocoLeaf = 25,
		Bamboo = 26,
		FirLimb = 27,
		SnowTwigs = 28,
		SnowTwigBough = 29,
		SnowThorn = 30,
		PineBough = 31
	};

	/** The leaves' state: in leaf, down for the winter, or down with snow lying on what is left. An evergreen is bare
	 * never and snowed only. */
	enum class Season
	{
		Leaf,
		Bare,
		Snow
	};

	/** The barks of T_LandBark (Tools/land_look/make_bark_textures.py; M_LandBark), two rows of four from its top left, one
	 * after None: what a piece of wood wears near the eye (the trial "filmtrees"). */
	enum class Rind : int
	{
		None = 0,
		Furrow, // oak, willow, olive, a hedge's stems
		Net,    // ash, elm, poplar
		Smooth, // beech, the jungle's trees, bamboo
		Birch,
		Plates, // pine
		Scales, // spruce
		Rings,  // palms
		Tangle  // no bark: the dark within a spruce or a hedge, dead twigs one over another
	};
	/** How a wood's Uvs tell its bark: the first of the two is eight times its Rind and how many times the picture has gone
	 * round by there (0 to 7), the second how many times it has gone up. All 0: no bark, the paint alone. */
	constexpr float RindStep = 8.0f;

	/** A colour as painted (sRGB, 0 to 255). */
	struct Paint
	{
		double R = 0.0, G = 0.0, B = 0.0;
	};

	/**
	 * A broadleaf tree. High: its height as built; Bole: where it first forks; Trunk: the trunk's radius a little over
	 * its foot; Lean: how far the fork stands off the foot; Gnarl: how crooked it grows (0 to 1). The crown: its middle
	 * CZ, half-width CR, half-height CV, pulled in by Waist at its middle (an elm); made of Lumps rounded masses of
	 * leaves, each LumpR across (half), set over the crown's skin and a few within, Apart how far they stand from one
	 * another (0 close and domed, 1 the sky between them). Rise: how steeply its limbs climb (0 level, 1 upright).
	 * bLeader: one stem to its top. bPollard: a stub, a knuckle and a head of straight poles.
	 * Flat: how high a lump stands for its width (1 round, 0.4 a pine's pad). Upright: how far its leaves all point up
	 * (a poplar). Leaves: Sprays branch ends on each lump, SprayM metres across; Boughs whole boughs set in behind them. Light: how
	 * far the sunlit tops pale toward yellow-green.
	 */
	struct Broadleaf
	{
		double High, Bole, Trunk, Lean, Gnarl;
		double CZ, CR, CV, Waist;
		int Lumps;
		double LumpR, Apart, Rise;
		int Sprays;
		double SprayM;
		int Boughs;
		double Light;
		Paint Leaf, Bark;
		bool bLeader, bPollard;
		int Near, NearTwo; // the branch ends' cells (NearTwo for some of them)
		int Far, FarTwo;   // the boughs' cells
		double Flat = 1.0, Upright = 0.0;
		Rind Skin = Rind::Furrow;
	};
	/** It grown into Out. When its leaves are down, bare twigs stand in their place (with Dead of them still the brown
	 * leaves a young oak or beech holds), snow on them and along its limbs where it lies. */
	void Grow(LandField::BaseMesh& Out, const Broadleaf& T, uint64_t Seed, Season When = Season::Leaf, double Dead = 0.0);

	/**
	 * A hedge shrub or a bush. Top: its height as built, its foot sunk Sunk metres; CR its half-width; Square how upright
	 * its sides (2 a mound, 3 and more a wall). Sprays branch ends over it, SprayM metres across, Loose how far some
	 * rise above its top. Second: the paint and the cell of Other of them (elder in the holly). A dark body stands
	 * inside, wholly under its leaves, so that a hedge stops the eye: Heart its size for the shrub's (0 none, a bush one
	 * sees through). Ever: the share of it that keeps its leaves in winter (holly).
	 */
	struct Shrub
	{
		double Top, Sunk, CR, Square;
		int Sprays;
		double SprayM, Loose;
		Paint Leaf, Second;
		double Other;
		int Near, NearTwo, Far;
		double Heart = 0.6, Ever = 0.0;
	};
	void Hedge(LandField::BaseMesh& Out, const Shrub& S, uint64_t Seed, Season When = Season::Leaf);

	/** A spruce or a fir: a straight stem High metres tall, its lowest limbs First up and Reach long, Tiers of them,
	 * shorter and steeper to its top; Droop how far the low ones hang. */
	struct Conifer
	{
		double High, Reach, Trunk, First;
		int Tiers;
		double Droop;
		Paint Leaf, Bark;
	};
	void Spire(LandField::BaseMesh& Out, const Conifer& T, uint64_t Seed, Season When = Season::Leaf);

	/** A palm: a trunk High metres to its crown, leaning Lean metres off its foot by a bend, and Leaves of them, LeafM
	 * long and LeafW across, a few dead ones hanging under. */
	struct PalmTree
	{
		double High, Trunk, Lean;
		int Leaves;
		double LeafM, LeafW, Hang;
		int Dead;
		Paint Leaf, Bark;
		int Of; // the leaf's cell
	};
	void Palm(LandField::BaseMesh& Out, const PalmTree& T, uint64_t Seed);

	/** A cypress: a dark flame of upright plumes, High metres by CR (half). */
	void Column(LandField::BaseMesh& Out, double High, double CR, double Trunk, const Paint& Leaf, const Paint& Bark, uint64_t Seed);

	/** A clump of bamboo: Culms of it High metres tall, rising close and arching out to CR, in leaf from a third up. */
	void Clump(LandField::BaseMesh& Out, double High, double CR, int Culms, const Paint& Leaf, const Paint& Cane, uint64_t Seed);

	/** A jungle's edge: a wall of leaves Wide across and High metres up, its face to +y, climbers hanging down it. */
	void Wall(LandField::BaseMesh& Out, double Wide, double High, const Paint& Leaf, uint64_t Seed);

	/**
	 * One of these trees as it stands past the reach its crown is drawn to, a kilometre off and more, where it is a few
	 * points of the picture. Drawn with none past there, a wood ended in a line and left its floor's stain. With Boughs: its
	 * trunk, a spike of three faces, and in Boughs three whole cards that cross in its middle, each a crown of the boughs'
	 * picture as high, as wide and as light as its CrownCards by thirds of their height (9 triangles in all). A palm has no
	 * such cell: eight solid blades and a post (38), and Boughs stays empty. Without Boughs every tree is solid, 25 to 50
	 * triangles and no picture, as the game drew them first (balloons in summer, agaves in snow: kept to price the two on
	 * the Mac, "-TheaterLandFarSolids"). Empty for a thing whose furthest level is not boughs.
	 */
	LandField::Mesh FarCrown(const LandField::BaseMesh& Of, LandField::Mesh* Boughs = nullptr);

	/**
	 * A region's kit tree grown again by its name ("Spruce", "OliveTree", "CoconutPalm" ...), as high and as wide as the
	 * model it takes the place of; its paint, its class and its sight (LandScape's KitLook) left as they are, but near
	 * drawn no further than its new levels ask. bRinds: its wood wears its bark (BaseMesh::bRinds). False, and nothing
	 * touched, for a name it does not know.
	 */
	bool Regrow(LandField::BaseMesh& M, const char* Name, uint64_t Seed, Season When, bool bRinds = false);
}
