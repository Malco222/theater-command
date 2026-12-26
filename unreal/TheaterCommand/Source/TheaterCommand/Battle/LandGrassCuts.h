#pragma once

// Written by Tools/land_look/make_grass_cuts.py from T_LandGrass.png: not by hand. The outlines the grass's and the
// corn's cards are cut to, so that the graphics chip does not look through the empty air over a clump and at its corners.

namespace LandGrass
{
	/** A card's grid drawn in to the blades of its cell: the places of its points on what a card shows of the cell (from
	 * its left side, and up from its foot), row by row from the foot; Left and Top say which cell. */
	struct Cut
	{
		int Left, Top, Bends, Folds;
		float At[9][2];
	};
	constexpr Cut Cuts[15] = {
		{ 0, 0, 2, 1, { { 0.033f, 0.000f }, { 0.945f, 0.000f }, { 0.000f, 0.500f }, { 1.000f, 0.500f }, { 0.002f, 0.990f }, { 1.000f, 0.981f } } }, // CornA: 96% of the cell
		{ 1024, 0, 2, 1, { { 0.054f, 0.000f }, { 0.974f, 0.000f }, { 0.000f, 0.500f }, { 1.000f, 0.500f }, { 0.189f, 0.999f }, { 1.000f, 0.999f } } }, // CornB: 93% of the cell
		{ 0, 768, 2, 2, { { 0.005f, 0.000f }, { 0.500f, 0.000f }, { 0.950f, 0.000f }, { 0.000f, 0.500f }, { 0.500f, 0.500f }, { 1.000f, 0.500f }, { 0.003f, 0.689f }, { 0.500f, 0.984f }, { 0.998f, 0.692f } } }, // TallA: 82% of the cell
		{ 512, 768, 2, 2, { { 0.000f, 0.000f }, { 0.500f, 0.000f }, { 0.994f, 0.000f }, { 0.000f, 0.500f }, { 0.500f, 0.500f }, { 1.000f, 0.500f }, { 0.005f, 0.816f }, { 0.500f, 0.867f }, { 0.996f, 0.913f } } }, // TallB: 86% of the cell
		{ 1024, 768, 2, 2, { { 0.030f, 0.000f }, { 0.500f, 0.000f }, { 0.976f, 0.000f }, { 0.000f, 0.500f }, { 0.500f, 0.500f }, { 1.000f, 0.500f }, { 0.095f, 0.789f }, { 0.500f, 0.828f }, { 1.000f, 0.789f } } }, // Feather: 78% of the cell
		{ 1536, 768, 2, 2, { { 0.042f, 0.000f }, { 0.500f, 0.000f }, { 0.997f, 0.000f }, { 0.000f, 0.500f }, { 0.500f, 0.500f }, { 1.000f, 0.500f }, { 0.227f, 0.884f }, { 0.500f, 0.859f }, { 0.915f, 0.805f } } }, // Weeds: 78% of the cell
		{ 0, 1280, 1, 2, { { 0.003f, 0.000f }, { 0.500f, 0.000f }, { 0.999f, 0.000f }, { 0.031f, 0.805f }, { 0.500f, 0.938f }, { 0.927f, 0.744f } } }, // ShortA: 81% of the cell
		{ 1024, 1280, 1, 2, { { 0.038f, 0.000f }, { 0.500f, 0.000f }, { 0.998f, 0.000f }, { 0.024f, 0.829f }, { 0.500f, 0.953f }, { 0.917f, 0.834f } } }, // ShortB: 82% of the cell
		{ 0, 1664, 1, 2, { { 0.002f, 0.000f }, { 0.500f, 0.000f }, { 0.974f, 0.000f }, { 0.040f, 0.614f }, { 0.500f, 1.000f }, { 0.985f, 0.624f } } }, // SwardA: 77% of the cell
		{ 0, 1856, 1, 2, { { 0.002f, 0.000f }, { 0.500f, 0.000f }, { 0.998f, 0.000f }, { 0.025f, 0.860f }, { 0.500f, 0.891f }, { 0.948f, 0.719f } } }, // SwardB: 80% of the cell
		{ 1024, 1664, 1, 2, { { 0.048f, 0.000f }, { 0.500f, 0.000f }, { 0.997f, 0.000f }, { 0.100f, 0.854f }, { 0.500f, 0.875f }, { 0.896f, 0.894f } } }, // Flowers: 76% of the cell
		{ 0, 1664, 1, 1, { { 0.000f, 0.000f }, { 1.000f, 0.000f }, { 0.060f, 0.889f }, { 0.960f, 0.889f } } }, // SwardA: 84% of the cell
		{ 0, 1856, 1, 1, { { 0.000f, 0.000f }, { 1.000f, 0.000f }, { 0.028f, 0.873f }, { 0.935f, 0.873f } } }, // SwardB: 83% of the cell
		{ 132, 866, 1, 1, { { 0.000f, 0.000f }, { 1.000f, 0.000f }, { 0.000f, 1.000f }, { 1.000f, 1.000f } } }, // HillA: 100% of the cell
		{ 640, 866, 1, 1, { { 0.000f, 0.000f }, { 1.000f, 0.000f }, { 0.000f, 1.000f }, { 1.000f, 1.000f } } }, // HillB: 100% of the cell
	};
}
