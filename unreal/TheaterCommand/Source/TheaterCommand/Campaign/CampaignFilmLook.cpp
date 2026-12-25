#include "Campaign/CampaignFilmLook.h"

#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarFilmMap(
		TEXT("tc.Map.Film"), 0,
		TEXT("1: the campaign map wears the film look (worn dark earth, a country's colour as a thin glaze, a steel sea, a low lamp and a film's lens); 0: the painted board, as before. Release 2; off as it comes. Counts from the next start."));
}

bool FilmLook::On()
{
	static const bool bWorn = []()
	{
		int32 Asked = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterFilmMap="), Asked) && FParse::Param(FCommandLine::Get(), TEXT("TheaterFilmMap")))
		{
			Asked = 1;
		}
		const bool bNow = Asked >= 0 ? Asked != 0 : CVarFilmMap.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's film look: %s"), bNow ? TEXT("worn") : TEXT("not worn"));
		return bNow;
	}();
	return bWorn;
}

const FilmLook::FNumbers& FilmLook::Numbers()
{
	static const FNumbers Kept = []()
	{
		FNumbers N;
		FString Asked;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterFilm="), Asked, false))
		{
			return N;
		}
		struct FNamed
		{
			const TCHAR* Name;
			float* Number;
		};
		const FNamed Named[] = {
			{ TEXT("Dark"), &N.Dark }, { TEXT("Drain"), &N.Drain }, { TEXT("Earth"), &N.Earth }, { TEXT("Loam"), &N.Loam }, { TEXT("Damp"), &N.Damp }, { TEXT("Carve"), &N.Carve }, { TEXT("Glaze"), &N.Glaze },
			{ TEXT("GlazeNear"), &N.GlazeNear }, { TEXT("GlazeFar"), &N.GlazeFar }, { TEXT("Edge"), &N.Edge }, { TEXT("Stain"), &N.Stain }, { TEXT("Deepen"), &N.Deepen }, { TEXT("Through"), &N.Through }, { TEXT("Cool"), &N.Cool }, { TEXT("Blue"), &N.Blue }, { TEXT("Steel"), &N.Steel }, { TEXT("SlateRed"), &N.SlateRed }, { TEXT("SlateGreen"), &N.SlateGreen }, { TEXT("SlateBlue"), &N.SlateBlue }, { TEXT("Beside"), &N.Beside }, { TEXT("Stripes"), &N.Stripes }, { TEXT("Unseen"), &N.Unseen }, { TEXT("Woods"), &N.Woods },
			{ TEXT("WoodsLight"), &N.WoodsLight }, { TEXT("WoodsSharp"), &N.WoodsSharp }, { TEXT("WoodsRag"), &N.WoodsRag }, { TEXT("WoodsRagBroad"), &N.WoodsRagBroad }, { TEXT("Trees"), &N.Trees }, { TEXT("Fields"), &N.Fields }, { TEXT("FieldsNear"), &N.FieldsNear },
			{ TEXT("Snow"), &N.Snow }, { TEXT("Town"), &N.Town }, { TEXT("TownGrey"), &N.TownGrey }, { TEXT("SeaGrey"), &N.SeaGrey }, { TEXT("SeaRed"), &N.SeaRed }, { TEXT("SeaGreen"), &N.SeaGreen }, { TEXT("SeaBlue"), &N.SeaBlue },
			{ TEXT("River"), &N.River }, { TEXT("LampPitch"), &N.LampPitch }, { TEXT("LampKelvin"), &N.LampKelvin }, { TEXT("Lamp"), &N.Lamp }, { TEXT("Fill"), &N.Fill }, { TEXT("Sky"), &N.Sky }, { TEXT("Air"), &N.Air }, { TEXT("Colour"), &N.Colour },
			{ TEXT("Contrast"), &N.Contrast }, { TEXT("Vignette"), &N.Vignette }, { TEXT("Grain"), &N.Grain },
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
			UE_LOG(LogTheater, Display, TEXT("Film look: %s %s"), *Part, bKnown ? TEXT("tried") : TEXT("is not a number of it"));
		}
		return N;
	}();
	return Kept;
}
