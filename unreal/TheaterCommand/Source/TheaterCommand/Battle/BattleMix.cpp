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
	static bool LoadBase(FString& OutText, bool& bOutDeep)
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

	bool Load(FString& OutText, bool& bOutDeep)
	{
		if (!LoadBase(OutText, bOutDeep))
		{
			return false;
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("TheaterArmsSound")))
		{
			// (row "armsound": rifles, machine guns, aircraft's guns and collisions, over whichever mix this is)
			FString ArmsText;
			std::string Both, Error = "it is not there";
			if (FFileHelper::LoadFileToString(ArmsText, *(FPaths::ProjectContentDir() / TEXT("Data/Sound/mix-arms.json")))
				&& DeepSound::LayOver(std::string(TCHAR_TO_UTF8(*OutText)), std::string(TCHAR_TO_UTF8(*ArmsText)), Both, Error))
			{
				OutText = FString(UTF8_TO_TCHAR(Both.c_str()));
				UE_LOG(LogTheater, Display, TEXT("Battle sound: rifles, machine guns and aircraft's guns, Content/Data/Sound/mix-arms.json laid over the mix (-TheaterArmsSound)"));
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Battle sound: Content/Data/Sound/mix-arms.json cannot be read (%s): rifles, machine guns and aircraft's guns sound as without -TheaterArmsSound."), UTF8_TO_TCHAR(Error.c_str()));
			}
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("TheaterShipAlarm")))
		{
			// (row "shipalarm": the ships' alarms and how far they carry, over whichever mix this is)
			FString AlarmText;
			std::string Both, Error = "it is not there";
			if (FFileHelper::LoadFileToString(AlarmText, *(FPaths::ProjectContentDir() / TEXT("Data/Sound/mix-alarm.json")))
				&& DeepSound::LayOver(std::string(TCHAR_TO_UTF8(*OutText)), std::string(TCHAR_TO_UTF8(*AlarmText)), Both, Error))
			{
				OutText = FString(UTF8_TO_TCHAR(Both.c_str()));
				UE_LOG(LogTheater, Display, TEXT("Battle sound: ships' alarms, Content/Data/Sound/mix-alarm.json laid over the mix (-TheaterShipAlarm)"));
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Battle sound: Content/Data/Sound/mix-alarm.json cannot be read (%s): no ship sounds an alarm."), UTF8_TO_TCHAR(Error.c_str()));
			}
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("TheaterSeaClose")))
		{
			// (row "seaclose": waves on the hulls, water falling back, ships filling, men running, over whichever mix this is)
			FString CloseText;
			std::string Both, Error = "it is not there";
			if (FFileHelper::LoadFileToString(CloseText, *(FPaths::ProjectContentDir() / TEXT("Data/Sound/mix-sea-close.json")))
				&& DeepSound::LayOver(std::string(TCHAR_TO_UTF8(*OutText)), std::string(TCHAR_TO_UTF8(*CloseText)), Both, Error))
			{
				OutText = FString(UTF8_TO_TCHAR(Both.c_str()));
				UE_LOG(LogTheater, Display, TEXT("Battle sound: the sea from close by, Content/Data/Sound/mix-sea-close.json laid over the mix (-TheaterSeaClose)"));
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Battle sound: Content/Data/Sound/mix-sea-close.json cannot be read (%s): the sea from close by stays silent."), UTF8_TO_TCHAR(Error.c_str()));
			}
		}
		return true;
	}

	void ReadAlarm(const FString& Text, bool bAir, uint64 Seed, ShipAlarm::Watch& Out)
	{
		LandJson::Json Whole;
		std::string Error;
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterShipAlarm")) || !LandJson::Parse(std::string(TCHAR_TO_UTF8(*Text)), Whole, Error))
		{
			return;
		}
		Out.Read(Whole["shipAlarm"], bAir);
		Out.Dice.Seed(Seed + 7);
	}

	void ReadSeaClose(const FString& Text, uint64 Seed, SeaClose::Ears& Out)
	{
		LandJson::Json Whole;
		std::string Error;
		if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterSeaClose")) || !LandJson::Parse(std::string(TCHAR_TO_UTF8(*Text)), Whole, Error))
		{
			return;
		}
		Out.Read(Whole["seaClose"]);
		Out.Dice.Seed(Seed + 11);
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

	void ReadLightGuns(const FString& Text, uint64 Seed, ShipGunSound::Guns& Out)
	{
		LandJson::Json Whole;
		std::string Error;
		if (LandJson::Parse(std::string(TCHAR_TO_UTF8(*Text)), Whole, Error))
		{
			Out.Read(Whole["shipLightGuns"]);
			Out.Dice.Seed(Seed + 11);
		}
	}

	void ReadArms(const FString& Text, ArmsSound::Air& Out)
	{
		LandJson::Json Whole;
		std::string Error;
		if (LandJson::Parse(std::string(TCHAR_TO_UTF8(*Text)), Whole, Error))
		{
			Out.Read(Whole);
		}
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
