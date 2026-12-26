#pragma once

#include "Battle/LandLive.h"
#include "Battle/ScreenRest.h"
#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ScreenRest
{
	/** The row `stepback` is on, and somebody sits at the screen. A run that plays a script or takes pictures by itself has
	 * nobody who touches anything, and its pictures are of the screen: the screen steps aside in one only where the run asks
	 * for it by name (-TheaterLandRuleStepBack). The land, air and sea battles' screens ask here. */
	inline bool RuleOn()
	{
		static const bool bAlone = []()
		{
			FString Value;
			for (const TCHAR* Flag : { TEXT("TheaterShots="), TEXT("TheaterSteps="), TEXT("TheaterStageShots="), TEXT("TheaterClip="), TEXT("TheaterFilm="), TEXT("TheaterLandBattleShots="),
				TEXT("TheaterLandScript="), TEXT("TheaterAirBattleShots="), TEXT("TheaterAirFilm="), TEXT("TheaterSeaBattleShots="),
				TEXT("TheaterSeaLivePictures="), TEXT("TheaterSeaLiveDrive="), TEXT("TheaterSeaBench=") })
			{
				if (FParse::Value(FCommandLine::Get(), Flag, Value, false))
				{
					return !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandRuleStepBack"));
				}
			}
			return false;
		}();
		return !bAlone && FLandLive::RuleNow(TEXT("stepback"));
	}
}
