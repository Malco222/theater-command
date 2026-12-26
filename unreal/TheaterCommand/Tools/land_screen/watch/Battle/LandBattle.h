#pragma once

// (the stand-in's: the battle as LandBattleWatch.cpp knows it, its members under the names they have in the game)
#include "CoreMinimal.h"

struct FLandBattleState;
class FLandLive;

class ALandBattle
{
public:
	TUniquePtr<FLandBattleState> State;
	TSharedPtr<FLandLive> Live;
	bool bLiveBroken = false;

	void TickWatch(double Real);
	void KeepUp(double Real);
	bool KeepUpOffered() const;
	bool SwitchKeepUp();
};
