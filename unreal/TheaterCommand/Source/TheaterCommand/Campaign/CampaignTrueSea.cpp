#include "Campaign/CampaignTrueSea.h"

#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTrueSea(
		TEXT("tc.Map.TrueSea"), 0,
		TEXT("1: the campaign map's sea is dark water with waves, gusts, whitecaps, and surf on the coasts that face the wind. 0: even blue with a pale line round the land. Needs M_SeaTrue (Tools/build_content.sh makes it). Taken once a run; also -TheaterTrueSea, -TheaterTrueSea=0."));
}

bool TrueSea::On()
{
	static const bool bOn = []()
	{
		int32 Said = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueSea="), Said) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueSea")))
		{
			Said = 1;
		}
		const bool bNow = Said >= 0 ? Said != 0 : CVarTrueSea.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's sea: %s"), bNow ? TEXT("dark water with the wind on it, and surf where it blows in") : TEXT("even blue, a pale line round the land"));
		return bNow;
	}();
	return bOn;
}

const TrueSea::FNumbers& TrueSea::Numbers()
{
	static const FNumbers Kept = []()
	{
		FNumbers N;
		FString Said;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueSeaLook="), Said, false))
		{
			return N;
		}
		struct FNamed
		{
			const TCHAR* Name;
			float* Number;
		};
		const FNamed Named[] = {
			{ TEXT("SwellFrom"), &N.SwellFrom }, { TEXT("SwellTo"), &N.SwellTo }, { TEXT("SurfHigh"), &N.SurfHigh }, { TEXT("SurfFrom"), &N.SurfFrom }, { TEXT("SurfTo"), &N.SurfTo },
			{ TEXT("SkyNight"), &N.SkyNight }, { TEXT("DeepNight"), &N.DeepNight }, { TEXT("FoamNight"), &N.FoamNight }, { TEXT("LiftNight"), &N.LiftNight },
			{ TEXT("Sky"), &N.Sky }, { TEXT("Deep"), &N.Deep }, { TEXT("Foam"), &N.Foam }, { TEXT("Rough"), &N.Rough }, { TEXT("Shine"), &N.Shine },
		};
		TArray<FString> Parts;
		Said.ParseIntoArray(Parts, TEXT(","));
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
			UE_LOG(LogTheater, Display, TEXT("True sea: %s %s"), *Part, bKnown ? TEXT("tried") : TEXT("is not a number of it"));
		}
		return N;
	}();
	return Kept;
}

UMaterialInterface* TrueSea::Material()
{
	UMaterialInterface* Made = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_SeaTrue.M_SeaTrue"));
	if (!Made)
	{
		UE_LOG(LogTheater, Warning, TEXT("True sea: tc.Map.TrueSea is on, but M_SeaTrue is missing (run Tools/build_content.sh to make it). The sea is drawn as before."));
	}
	return Made;
}

FLinearColor TrueSea::RoundTheWorld(const FLinearColor& Read, double Round)
{
	// (A read runs along (R, G) and across (-G, R) of a place, and one way round the world is a step along the second axis
	// alone: it moves the read by G times that and across by R times that. Both have to be whole.)
	auto Whole = [Round](float Part) { return Round > 0.0 ? static_cast<float>(FMath::RoundToDouble(Part * Round) / Round) : Part; };
	return FLinearColor(Whole(Read.R), Whole(Read.G), Read.B, Read.A);
}

float TrueSea::SurfAt(float CameraDistance)
{
	const FNumbers& N = Numbers();
	return FMath::Lerp(1.0f, N.SurfHigh, FMath::SmoothStep(N.SurfFrom, N.SurfTo, CameraDistance));
}

float TrueSea::SwellAt(float CameraDistance)
{
	const FNumbers& N = Numbers();
	return 1.0f - FMath::SmoothStep(N.SwellFrom, N.SwellTo, CameraDistance);
}
