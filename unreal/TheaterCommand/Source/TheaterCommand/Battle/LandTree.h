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
	/** The cells of the boughs' picture (four rows of four from its top left). */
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
		Palm = 14,
		Cypress = 15
	};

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
	 * Leaves: Sprays branch ends on each lump, SprayM metres across; Boughs whole boughs set in behind them. Light: how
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
	};
	void Grow(LandField::BaseMesh& Out, const Broadleaf& T, uint64_t Seed);

	/**
	 * A hedge shrub or a bush. Top: its height as built, its foot sunk Sunk metres; CR its half-width; Square how upright
	 * its sides (2 a mound, 3 and more a wall). Sprays branch ends over it, SprayM metres across, Loose how far some
	 * rise above its top. Second: the paint and the cell of Other of them (elder in the holly). A dark body stands
	 * inside, wholly under its leaves, so that a hedge stops the eye.
	 */
	struct Shrub
	{
		double Top, Sunk, CR, Square;
		int Sprays;
		double SprayM, Loose;
		Paint Leaf, Second;
		double Other;
		int Near, NearTwo, Far;
	};
	void Hedge(LandField::BaseMesh& Out, const Shrub& S, uint64_t Seed);
}
