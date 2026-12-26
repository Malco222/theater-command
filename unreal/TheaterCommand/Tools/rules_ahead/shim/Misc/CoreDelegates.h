#pragma once
// A stand-in for the engine's delegates (LaunchAhead.cpp binds one), for Tools/rules_ahead/run.sh.
#include <vector>
struct FShimDelegate
{
	std::vector<void (*)()> Bound;
	void AddStatic(void (*Fn)()) { Bound.push_back(Fn); }
};
struct FCoreDelegates { static FShimDelegate OnFEngineLoopInitComplete; };
