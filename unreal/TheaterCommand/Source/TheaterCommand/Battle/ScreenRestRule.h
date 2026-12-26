#pragma once

#include "Battle/LandLive.h"
#include "Battle/ScreenRest.h"
#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ScreenRest
{
	/** Nobody sits at the screen: a run that plays a script or takes pictures by itself. */
	inline bool NobodyThere()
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
					return true;
				}
			}
			return false;
		}();
		return bAlone;
	}

	/** The row `stepback` is on, and somebody sits at the screen. A run by itself has nobody who touches anything, and its
	 * pictures are of the screen: the screen steps aside in one only where the run asks for it by name
	 * (-TheaterLandRuleStepBack). The land, air and sea battles' screens ask here. */
	inline bool RuleOn()
	{
		static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandRuleStepBack"));
		return (bAsked || !NobodyThere()) && FLandLive::RuleNow(TEXT("stepback"));
	}

	/** The row `keepup`, the same way: a run by itself takes its pictures and its times from the views it chose, so there the
	 * view goes with the fighting only where the run asks for it by name (-TheaterLandRuleKeepUp). */
	inline bool KeepUpOn()
	{
		static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandRuleKeepUp"));
		return (bAsked || !NobodyThere()) && FLandLive::RuleNow(TEXT("keepup"));
	}

	/** The row `quietpass`, the same way: a run by itself presses the key N where its steps say so, and otherwise only where
	 * it asks for it by name (-TheaterLandRuleQuietPass). */
	inline bool QuietPassOn()
	{
		static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandRuleQuietPass"));
		return (bAsked || !NobodyThere()) && FLandLive::RuleNow(TEXT("quietpass"));
	}
}
