#pragma once

// (the stand-in's: only the question the screen asks of the land rules' rows)
#include "CoreMinimal.h"
#include <set>

class FLandLive
{
public:
	static std::set<std::wstring> On;
	static bool RuleNow(const TCHAR* Key) { return On.count(Key) > 0; }
};
