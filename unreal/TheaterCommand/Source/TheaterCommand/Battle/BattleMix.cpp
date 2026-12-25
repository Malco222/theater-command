#include "Battle/BattleMix.h"

#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "TheaterCommand.h"

#include <string>

namespace BattleMix
{
	bool Load(FString& OutText, bool& bOutDeep)
	{
		bOutDeep = false;
		const FString Folder = FPaths::ProjectContentDir() / TEXT("Data/Sound");
		if (!FFileHelper::LoadFileToString(OutText, *(Folder / TEXT("mix.json"))))
		{
			return false;
		}
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterDeepSound")))
		{
			return true;
		}
		static bool bSaid = false;
		FString DeepText;
		std::string Both, Error = "it is not there";
		if (FFileHelper::LoadFileToString(DeepText, *(Folder / TEXT("mix-deep.json")))
			&& DeepSound::LayOver(std::string(TCHAR_TO_UTF8(*OutText)), std::string(TCHAR_TO_UTF8(*DeepText)), Both, Error))
		{
			OutText = FString(UTF8_TO_TCHAR(Both.c_str()));
			bOutDeep = true;
			UE_LOG(LogTheater, Display, TEXT("Battle sound: deep and dramatic, Content/Data/Sound/mix-deep.json laid over mix.json (-TheaterDeepSound)"));
		}
		else if (!bSaid)
		{
			bSaid = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle sound: Content/Data/Sound/mix-deep.json cannot be read (%s): the battles sound as without -TheaterDeepSound."), UTF8_TO_TCHAR(Error.c_str()));
		}
		return true;
	}

	void ReadKit(const FString& Text, const char* Battle, uint64 Seed, DeepSound::Kit& Out)
	{
		LandJson::Json Whole;
		std::string Error;
		if (!LandJson::Parse(std::string(TCHAR_TO_UTF8(*Text)), Whole, Error))
		{
			return; // (never: the text is the one Load has just written)
		}
		const std::string Which(Battle);
		Out.Read(Whole[Which], Which == "sea");
		Out.Dice.Seed(Seed);
	}

	USoundBase* RoundAndRound(USoundBase* Take)
	{
		if (USoundWave* Wave = Cast<USoundWave>(Take))
		{
			Wave->bLooping = true;
		}
		return Take;
	}
}
