#pragma once
// A stand-in for the engine's list of assets, for Tools/launch_ahead/run.sh: it writes down what it is asked.
#include "CoreMinimal.h"
#include <string>
#include <vector>
struct IAssetRegistry
{
	static IAssetRegistry* GThere;                 // (null: the engine has none yet)
	static std::vector<std::string> GAsked;        // (every call, in its order)
	bool bSearchAll = false;
	static IAssetRegistry* Get() { return GThere; }
	bool IsSearchAllAssets() const { return bSearchAll; }
	void SearchAllAssets(bool bSynchronous) { GAsked.push_back(bSynchronous ? "search:wait" : "search:aside"); bSearchAll = true; }
	void WaitForCompletion() { GAsked.push_back("wait"); }
};
