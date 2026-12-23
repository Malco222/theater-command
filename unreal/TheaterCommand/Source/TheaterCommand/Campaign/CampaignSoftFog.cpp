#include "Campaign/CampaignSoftFog.h"

#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarSoftFog(
		TEXT("tc.Map.SoftFog"), 0,
		TEXT("1: the campaign map's fog of war is mist (unseen ground keeps its country's colour, towns and woods stand in the haze, islands lie under the fog of their shore, the chart's veil and the weather's sky have a soft edge at sea, a closed sky greys the ground less); 0: the fog as before. Release 2; off as it comes. Counts from the next start."));
}

bool SoftFog::On()
{
	static const bool bLaid = []()
	{
		int32 Asked = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterSoftFog="), Asked) && FParse::Param(FCommandLine::Get(), TEXT("TheaterSoftFog")))
		{
			Asked = 1;
		}
		const bool bNow = Asked >= 0 ? Asked != 0 : CVarSoftFog.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's soft fog of war: %s"), bNow ? TEXT("laid") : TEXT("not laid"));
		return bNow;
	}();
	return bLaid;
}

const SoftFog::FNumbers& SoftFog::Numbers()
{
	static const FNumbers Kept = []()
	{
		FNumbers N;
		FString Asked;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterSoftFogLook="), Asked, false))
		{
			return N;
		}
		struct FNamed
		{
			const TCHAR* Name;
			float* Number;
		};
		const FNamed Named[] = {
			{ TEXT("Drain"), &N.Drain }, { TEXT("Dark"), &N.Dark }, { TEXT("DarkFilm"), &N.DarkFilm }, { TEXT("Wisps"), &N.Wisps }, { TEXT("CastRed"), &N.CastRed }, { TEXT("CastBlue"), &N.CastBlue },
			{ TEXT("Stands"), &N.Stands }, { TEXT("StandsAlone"), &N.StandsAlone }, { TEXT("Mist"), &N.Mist }, { TEXT("MistTrees"), &N.MistTrees },
			{ TEXT("SeaReach"), &N.SeaReach }, { TEXT("SeaWander"), &N.SeaWander }, { TEXT("SeaVeil"), &N.SeaVeil }, { TEXT("SeaThin"), &N.SeaThin },
			{ TEXT("SkyNear"), &N.SkyNear }, { TEXT("SkyFar"), &N.SkyFar }, { TEXT("SkyWander"), &N.SkyWander },
			{ TEXT("SkyDim"), &N.SkyDim }, { TEXT("SkyDrain"), &N.SkyDrain }, { TEXT("SkyRed"), &N.SkyRed }, { TEXT("SkyGreen"), &N.SkyGreen }, { TEXT("SkyBlue"), &N.SkyBlue },
		};
		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			FString Name, Value;
			bool bKnown = false;
			if (Part.Split(TEXT(":"), &Name, &Value))
			{
				for (const FNamed& Each : Named)
				{
					if (FCString::Stricmp(*Name, Each.Name) == 0)
					{
						*Each.Number = FCString::Atof(*Value);
						bKnown = true;
					}
				}
			}
			UE_LOG(LogTheater, Display, TEXT("Soft fog: %s %s"), *Part, bKnown ? TEXT("tried") : TEXT("is not a number of it"));
		}
		return N;
	}();
	return Kept;
}
