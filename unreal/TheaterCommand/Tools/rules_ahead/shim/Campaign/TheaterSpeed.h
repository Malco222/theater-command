#pragma once
// A stand-in for the speed log's note of the rules' helpers, for Tools/rules_ahead/run.sh: it keeps which are running.
#include "CoreMinimal.h"
namespace TheaterSpeed
{
	void NoteRulesHelper(int32 ProcessId, bool bBegun);
}
/** The helpers begun and not ended, in the order they were begun; every one ever begun. */
extern std::vector<int32> GHelpersRunning, GHelpersEver;
