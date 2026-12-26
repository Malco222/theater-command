#pragma once
#include "CoreMinimal.h"
namespace TheaterSpeed { inline bool RegionGrid() { return true; } inline bool PictureOnce() { return true; } inline void ApplyCommandLineSets() {} inline EParallelForFlags ModelLoop() { return EParallelForFlags::None; } struct FHoldersRead { FHoldersRead(...) {} void Release() const {} }; }
