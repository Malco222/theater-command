#include "Campaign/CampaignSession.h"

#include "Campaign/TheaterSpeed.h"
#include "Rules/RulesHost.h"
#include "TheaterCommand.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

/**
 * (Release 2, row warmeeting: war meetings and messages to allies.) The session's one call for them: a press on the war
 * table, answered with the whole table as it stands after it (TC.warTable, Rules/campaign-bridge.ts). The answer is
 * handed on as text for Campaign/WarTableLook's own reader; where the press changed the war (a handshake, a place handed
 * over) the new picture of the war comes with it, and is taken here.
 */
bool FCampaignSession::WarTable(const FString& Act, FString& OutJson)
{
	OutJson.Reset();
	Settle(); // (an order still being answered comes first)
	if (!bRunning)
	{
		return false;
	}
	FString Quoted = Act.Replace(TEXT("\\"), TEXT("\\\\"));
	Quoted.ReplaceInline(TEXT("\""), TEXT("\\\""));
	{
		THEATER_SPEED_SCOPE(Rules);
		RulesMemo.Reset(); // (a press may change the war, and what an ally thinks of him: nothing kept is asked for again)
		const double Began = FPlatformTime::Seconds();
		FString Error;
		if (!Host->Call(TEXT("warTable"), FString::Printf(TEXT("[\"%s\"]"), *Quoted), OutJson, Error))
		{
			UE_LOG(LogTheater, Error, TEXT("Rules: no war table (%s)"), *Error);
			OutJson.Reset();
			return false;
		}
		TheaterSpeed::NoteRulesCall(TEXT("warTable"), FPlatformTime::Seconds() - Began, false);
	}
	// (the picture of the war is there only after a press that changed it; inside words the quotes would be escaped)
	if (OutJson.Contains(TEXT("\"view\":{"), ESearchCase::CaseSensitive))
	{
		THEATER_SPEED_SCOPE(RulesJson);
		TSharedPtr<FJsonObject> Object;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(OutJson), Object) && Object.IsValid())
		{
			TakeView(Object);
		}
	}
	return true;
}
