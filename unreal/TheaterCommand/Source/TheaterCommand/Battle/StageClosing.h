#pragma once

#include "CoreMinimal.h"
#include "Battle/SeaClosing.h"

/** (AAirStage::SetClosing, the row sinkfoam.) The ships going down near the eye, each with the water that closes over her. */
struct FStageClosing
{
	struct FHers
	{
		SeaClosing::Skin Skin; // (read once, off the model she was drawn with whole)
		SeaClosing::Water Water;
		bool bNow = false;     // whether she is one of the nearest now: what the others left fades
	};
	TMap<int32, TSharedPtr<FHers>> Ships;
	double SteppedAt = -1.0; // (the world's real seconds)
};
