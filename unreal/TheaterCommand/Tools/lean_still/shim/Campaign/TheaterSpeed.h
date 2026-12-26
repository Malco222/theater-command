#pragma once
#include "engine.h"

// The speed helper's stand-in: the switches the still mesh asks, set by the test, and its notes for the speed log, counted.
namespace TheaterSpeed
{
	inline bool bStillMeshes = true, bStillShade = true, bLogging = false;
	inline int64 ModelsNoted = 0, PointsNoted = 0;
	inline bool StillMeshes() { return bStillMeshes; }
	inline bool StillShade() { return bStillShade; }
	inline bool IsLogging() { return bLogging; }
	// (the map's own, for Tools/border_squares)
	inline bool bBordersKept = true, bKeptHeights = true;
	inline bool BordersKept() { return bBordersKept; }
	inline bool KeptHeights() { return bKeptHeights; }
	enum class EMade : uint8 { StillModels, StillPoints };
	inline void NoteMade(EMade What, int32 HowMany = 1) { (What == EMade::StillModels ? ModelsNoted : PointsNoted) += HowMany; }
	inline void NoteStillKind(FName, int32) {}
}
#define THEATER_SPEED_SCOPE(Name)
