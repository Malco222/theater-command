#pragma once

#include "CoreMinimal.h"

/**
 * (Release 2, tc.Map.TrueSnow; the campaign map's third round of the film look, 24 December 2026.) WINTER THAT LOOKS LIKE
 * WINTER. The month's snow on the plain was a dusting of fifteen parts in a hundred, thin so that a country's colour showed
 * through it. On the bright map that was a pale tint; under the film look, on brown earth and under a warm lamp, it is
 * gone: the Mac's January of 24 December showed Manchuria as sand and Hokkaido as pink clay, and Russia is no whiter.
 * With this on:
 *   the snow lies in drifts and patches, thick on about two thirds of the ground and all but blown off the rest, where the
 *   earth and its country's colour show whole; at the edge of the winter only the thickest drifts are left;
 *   it is old snow, grey and a little blue, never white: the map stays as dark in January as it was;
 *   the old owner's stripes on occupied ground still show through it, quietly: they are not swept white and dark.
 * The same on Europe's sheet and on every sheet beyond it, so that no line shows between them. Where the snow lies, and in
 * which months, is as it was (SnowLying, SnowLine.h), and so are the mountains' caps, the woods and the trees.
 * One look, taken once: a change counts from the next start. "-TheaterTrueSnow" puts it on for one run, "-TheaterTrueSnow=0"
 * takes it off, and "-TheaterTrueSnowLook=Cover:0.4,Blue:0.5" tries other numbers without a build (the members below).
 */
namespace SnowLook
{
	struct FNumbers
	{
		float Cover = 0.38f;   // how much of the ground's colour the snow takes in the middle of its range (0.15 everywhere before)
		float Spread = 0.3f;   // and how far a drift lies above that, and a bare patch below it
		float Edge = 2.6f;     // how sharply a drift ends
		float Thaw = 2.2f;     // how fast the bare patches grow toward the edge of the winter
		float Rock = 0.45f;    // how much less lies on bare rock
		// Its colour under the film look (linear), and how much lighter it is on the bright map
		float Red = 0.32f, Green = 0.385f, Blue = 0.485f;
		float Bright = 1.45f;
		// Occupied ground: how much thinner it lies on an old owner's stripe (0.38 and 0.28 before), and how far it takes a province toward white where the stripes are mixed (0.34 before)
		// (0.6 made a drift a set of white bars; at 0.2 the deeper snow shows a stripe about as plainly as the dusting did)
		float Stripe = 0.2f, StripeWhite = 0.45f;
	};

	/** Whether the map wears it (the switch, or the launch word): taken once. */
	bool On();
	const FNumbers& Numbers();

	/**
	 * The drifts and the bare patches of the snow at a place of the map: about 0 on average, about 1 in most of a drift and
	 * -1 in most of a bare patch. It meets itself where the whole world's sheets begin and end, in Alaska.
	 */
	double Patch(const FVector2D& P);

	/** How much of the ground's colour the plain's snow takes there (0 to 1), where Lying (0 to 1) is what the snow line lays, in a winter this hard. */
	double Drift(double Patch, double Lying, double Hard, double Rock);

	/** The colour of the snow (linear), where Usual is the one the mountains wear all year: it comes in as the winter hardens. */
	FLinearColor Colour(const FLinearColor& Usual, float Hard);
}
