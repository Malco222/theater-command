#include "Campaign/CampaignSnowLook.h"

#include "Campaign/CampaignFilmLook.h"
#include "Campaign/SnowLine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTrueSnow(
		TEXT("tc.Map.TrueSnow"), 0,
		TEXT("1: the campaign map's winter lies in drifts and bare patches of old grey snow, on the whole map. 0: a thin even dusting. Taken once a run; also -TheaterTrueSnow, -TheaterTrueSnow=0."));

	double RawPatch(const FVector2D& P)
	{
		// (broad fields of snow, drifts, their ragged edges and the crumbs along them: about 90, 33, 12 and 4 map units from one to the next)
		const double Broad = FMath::PerlinNoise2D(P * 0.0135 + FVector2D(31.7, 5.3));
		const double Drifts = FMath::PerlinNoise2D(P * 0.037 + FVector2D(3.1, 47.9));
		const double Ragged = FMath::PerlinNoise2D(P * 0.103 + FVector2D(61.3, 17.7));
		const double Crumbs = FMath::PerlinNoise2D(P * 0.29 + FVector2D(9.1, 83.3));
		return (0.9 * Broad + 0.8 * Drifts + 0.7 * Ragged + 0.45 * Crumbs) * 2.45; // (brought to a spread of about one)
	}
}

bool SnowLook::On()
{
	static const bool bLaid = []()
	{
		int32 Asked = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueSnow="), Asked) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueSnow")))
		{
			Asked = 1;
		}
		const bool bNow = Asked >= 0 ? Asked != 0 : CVarTrueSnow.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's snow: %s"), bNow ? TEXT("drifts and bare patches") : TEXT("an even dusting"));
		return bNow;
	}();
	return bLaid;
}

const SnowLook::FNumbers& SnowLook::Numbers()
{
	static const FNumbers Kept = []()
	{
		FNumbers N;
		FString Asked;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueSnowLook="), Asked, false))
		{
			return N;
		}
		struct FNamed
		{
			const TCHAR* Name;
			float* Number;
		};
		const FNamed Named[] = {
			{ TEXT("Cover"), &N.Cover }, { TEXT("Spread"), &N.Spread }, { TEXT("Edge"), &N.Edge }, { TEXT("Thaw"), &N.Thaw }, { TEXT("Rock"), &N.Rock },
			{ TEXT("Red"), &N.Red }, { TEXT("Green"), &N.Green }, { TEXT("Blue"), &N.Blue }, { TEXT("Bright"), &N.Bright },
			{ TEXT("Stripe"), &N.Stripe }, { TEXT("StripeWhite"), &N.StripeWhite },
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
			UE_LOG(LogTheater, Display, TEXT("True snow: %s %s"), *Part, bKnown ? TEXT("tried") : TEXT("is not a number of it"));
		}
		return N;
	}();
	return Kept;
}

double SnowLook::Patch(const FVector2D& P)
{
	using namespace TheaterSnowLine;
	// (Each place is read where the world is kept, and over the first of it, going east, the snow of the world's far end
	// runs out and its own comes in, so that the two sheets on either side of the join lay the same.)
	constexpr double Meeting = 90.0;
	const FVector2D Kept(P.X - std::floor((P.X - SheetsWest) / WorldRound) * WorldRound, P.Y);
	const double In = (Kept.X - SheetsWest) / Meeting;
	return In >= 1.0 ? RawPatch(Kept) : FMath::Lerp(RawPatch(Kept + FVector2D(WorldRound, 0.0)), RawPatch(Kept), In);
}

double SnowLook::Drift(double Patch, double Lying, double Hard, double Rock)
{
	const FNumbers& N = Numbers();
	return TheaterSnowLine::Drift(Patch, Lying, Hard, Rock, N.Cover, N.Spread, N.Edge, N.Thaw, N.Rock);
}

FLinearColor SnowLook::Colour(const FLinearColor& Usual, float Hard)
{
	const FNumbers& N = Numbers();
	const float Light = FilmLook::On() ? 1.0f : N.Bright;
	return FMath::Lerp(Usual, FLinearColor(N.Red * Light, N.Green * Light, N.Blue * Light), FMath::SmoothStep(0.0f, 0.4f, Hard));
}
