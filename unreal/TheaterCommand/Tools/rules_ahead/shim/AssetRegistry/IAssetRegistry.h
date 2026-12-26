#pragma once
// A stand-in for the engine's list of assets (LaunchAhead.cpp asks it), for Tools/rules_ahead/run.sh: there is none here.
#include "CoreMinimal.h"
struct IAssetRegistry
{
	static IAssetRegistry* Get() { return nullptr; }
	bool IsSearchAllAssets() const { return false; }
	void SearchAllAssets(bool) {}
	void WaitForCompletion() {}
};
