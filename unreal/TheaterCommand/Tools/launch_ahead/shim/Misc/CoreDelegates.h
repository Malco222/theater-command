#pragma once
// A stand-in for the engine's delegates, for Tools/launch_ahead/run.sh.
#include <vector>
struct FShimDelegate
{
	std::vector<void (*)()> Bound;
	void AddStatic(void (*Fn)()) { Bound.push_back(Fn); }
	void Broadcast() { for (size_t I = Bound.size(); I-- > 0;) { Bound[I](); } }
};
struct FCoreDelegates { static FShimDelegate OnFEngineLoopInitComplete; };
