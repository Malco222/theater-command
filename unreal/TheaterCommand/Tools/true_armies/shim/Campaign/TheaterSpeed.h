#pragma once
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#define THEATER_SPEED_SCOPE(X)
namespace TheaterSpeed
{
inline bool RegionGrid() { return true; }
inline EParallelForFlags ModelLoop() { return EParallelForFlags::None; }
struct FHoldersRead
{
	FHoldersRead(...) {}
	void Release() const {}
};
inline int32 ModelWarmNow = 0; // (a test sets it)
inline int32 ModelWarm() { return ModelWarmNow; }
inline bool PictureRun() { return ModelWarmNow == 0; } // (models read in the frame that asks, unless a test says otherwise)
inline bool PicturesAside() { return true; }
inline bool ModelWarmSea() { return false; }
inline int32 ModelWarmMB() { return 0; }
inline int32 QuietModel() { return 0; }
inline double TreesSpread() { return 4.0; }
template <class F> TFuture<void> ModelAside(int, F&& Fn) { return Async(EAsyncExecution::Thread, std::forward<F>(Fn)); }
} // namespace TheaterSpeed
namespace TheaterSpeed
{
inline bool PieceStill() { return true; }
inline int32 PieceShade() { return 1; }
inline double PiecesSpreadNow = 0.0; // (a test sets it)
inline double PiecesSpread() { return PiecesSpreadNow; }
inline bool bKeepShipsNow = false; // (and this)
inline bool KeepShips() { return bKeepShipsNow; }
enum class EMade
{
	Tile,
	Still,
	Shade,
	Sheet,
	PieceShade,
	Shades,
	ShadowFlips
};
template <class... X> void NoteMade(X&&...) {}
} // namespace TheaterSpeed
