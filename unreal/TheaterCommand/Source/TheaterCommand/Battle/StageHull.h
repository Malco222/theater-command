#pragma once

#include "CoreMinimal.h"
#include "Battle/HullSeaScene.h"

#include <vector>

/** (AAirStage::SetHullSea, the row flyHullSea.) The sea against the ships of an air battle, and the ships it is told of. */
struct FStageHull
{
	struct FHers
	{
		double Rake = -1.0, Beam = 12.0; // how far behind the tip of her deck her stem meets the water (metres; below 0 not told); at the waterline
		bool bNow = false;               // whether the waves carry her now
	};
	FHullSeaScene Scene;
	TMap<int32, FHers> Ships;
	std::vector<HullSea::Hit> Hits;
};
