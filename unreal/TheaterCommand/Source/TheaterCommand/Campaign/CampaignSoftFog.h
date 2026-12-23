#pragma once

#include "CoreMinimal.h"

/**
 * (Release 2, tc.Map.SoftFog; the campaign map's second round of the film look, 23 December 2026.) THE FOG OF WAR AS MIST.
 * What the Mac showed on the day the dark look went in, with that look and without it: a town under the fog was a block of
 * near black, a country's colour under it was all but grey, and the seas' fog on the admiral's chart ended in a sharp point.
 * With this on:
 *   unseen ground is as dark as it was, but keeps its holder's colour: the haze drains none of it and its cold cast is
 *   light (CampaignMapActor, UpdateSeaMotion);
 *   a town or a wood on unseen ground stands IN the haze: a share of the haze's own slate lies over its paint, so that its
 *   roofs are told from one another (M_MapShroud: Tools/build_content.py, build_map_surface with shroud). Without that
 *   material it is only lighter and colder than it was, and the log says so once;
 *   an island that is no province's lies under the fog of the shore it is nearest to. It shone green out of the dark;
 *   the chart's veil runs from one sea into all its neighbours at once, over a broad, wandering edge;
 *   the weather's sky, which the land takes a little way out to sea with it, thins out there in the same way. It ended in
 *   ruled lines: the "seen patch of the North Sea with a sharp point" of that day's pictures was clear sky between two shores;
 *   and a closed sky leaves the ground under it its colour. It lay over the fog in the same pictures, and greyed it once more.
 * By moonlight all of it but the islands, the seas and the sky is as it was: the night's fog was tuned by itself.
 * One look, taken once: a change counts from the next start. "-TheaterSoftFog" puts it on for one run, "-TheaterSoftFog=0"
 * takes it off, and "-TheaterSoftFogLook=Drain:0.1,Mist:0.3" tries other numbers without a build (the members below).
 */
namespace SoftFog
{
	struct FNumbers
	{
		// Unseen ground by day
		float Drain = -0.05f;  // how much of its colour goes to grey (0.5 before; under nothing, a little is given back for what the haze over it takes)
		float Dark = 0.36f;    // how light it is against ground in view, in the bright map (0.33 before)
		float DarkFilm = 0.46f; // and under the film look, whose ground is darker to begin with (0.48 before)
		float Wisps = 0.26f;   // how thick the haze lies over it (0.34 before)
		float CastRed = 0.96f, CastBlue = 1.07f; // the cold cast on it (0.79 and 1.22 before)
		// What stands on it: the towns, the works and the trees
		float Stands = 0.7f;   // how light their paint is under the haze (0.45 before)
		float StandsAlone = 0.95f; // the same where there is no mist to lay over them (M_MapShroud is not made)
		float Mist = 0.2f;     // the share of the haze's slate that lies over it
		float MistTrees = 0.14f;
		// The admiral's chart, in map units
		float SeaReach = 52.0f;   // how far the veil of one sea runs into the next (26 before)
		float SeaWander = 20.0f;  // how far that edge wanders off its line
		float SeaVeil = 0.52f, SeaThin = 0.22f; // how thick the veil is over a sea not searched, and thinly searched (0.5 and 0.24 before)
		// The weather's sky over the sea, in map units off the shore of the land under it (it ended at 36 before, in ruled lines)
		float SkyNear = 26.0f, SkyFar = 76.0f; // where it begins to thin out, and where it is gone
		float SkyWander = 14.0f;  // how far that edge wanders
		// A closed sky's lid over the ground, by day
		float SkyDim = 0.66f;     // how light the ground is under it (0.57 before)
		float SkyDrain = 0.16f;   // how much of its colour goes to grey (0.32 before)
		float SkyRed = 0.95f, SkyGreen = 0.985f, SkyBlue = 1.06f; // its cold cast (0.89, 0.977 and 1.117 before)
	};

	/** Whether the map wears it (the switch, or the launch word): taken once. */
	bool On();
	const FNumbers& Numbers();
}
