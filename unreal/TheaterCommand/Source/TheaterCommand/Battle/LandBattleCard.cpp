// tc.Speed.BattleCard (off as it comes; Campaign/TheaterSpeed.h): the title card a live land battle opens behind.
//
// What the player saw without it, in the logs of the night of 24 December 2026 (26 land battles opened on the Mac): from
// his click the campaign's map stood still 3.1 to 7.7 s, for the field is laid in one frame of 4.4 to 7.4 s at worst; then
// the field was shown for a third to half a second; and then it stood still again three to seven times, 0.8 to 2.2 s
// together, the last of them 1.3 to 4 s after the field had first been seen. The largest is the first piece of the rules'
// news, which makes every man's cloth and every vehicle's body (0.5 to 1.3 s in one frame); the rest is the Mac drawing
// for the first time what that piece brought.
//
// With it: the battle's name and date on black go up as soon as the rules have sent its header, two frames before the
// field is laid, and stand until the men and vehicles are there, the opening's shelf (tc.Speed.WarmField) is down and
// eight frames in a row were quick; then the card clears in 0.6 s over a field that moves. The battle's clock stands with
// it: nothing of the fight, the setup step or the night before is lost behind it. An air battle has opened so since
// version 1.5.1 (AAirBattle::WarmTick). The work itself is not made shorter: it is only no longer on the screen.
//
// "-TheaterNoBattleCard" leaves it out of a run (a run that times what is behind it).

#include "Battle/LandBattle.h"

#include "Battle/BattleCard.h"
#include "Battle/LandBattleScreen.h"
#include "Battle/LandBattleState.h"
#include "Battle/LandLive.h"
#include "Campaign/TheaterSpeed.h"
#include "CoreGlobals.h" // (GGameThreadTime, as the air battle's opening reads it)
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RenderTimer.h" // (GRenderThreadTime, as TheaterSpeed reads it)
#include "TheaterCommand.h"
#include "Widgets/Layout/SDPIScaler.h"

namespace LandCard
{
	/** Over the battle's screen (20) and the campaign's (10). */
	constexpr int32 Layer = 30;
	/** The words a quarter larger than the game screen's own size, as the battles' screens. */
	constexpr float Lettering = 1.25f;
	const TCHAR* const Wait = TEXT("GETTING THE BATTLEFIELD READY");

	const TCHAR* Said(BattleOpening::Why Why)
	{
		switch (Why)
		{
		case BattleOpening::Why::Quick:
			return TEXT("the frames quick again");
		case BattleOpening::Why::Longest:
			return TEXT("it stood its longest");
		case BattleOpening::Why::Asked:
			return TEXT("the battle has something to say");
		default:
			return TEXT("held");
		}
	}
}

bool ALandBattle::RaiseCard()
{
	if (!Card.IsValid())
	{
		static const bool bLeftOut = FParse::Param(FCommandLine::Get(), TEXT("TheaterNoBattleCard"));
		if (bLeftOut || !TheaterSpeed::BattleCard() || !Readied.IsValid() || !GEngine || !GEngine->GameViewport)
		{
			return false;
		}
		Card = SNew(SBattleCard)
			.Title(FString(UTF8_TO_TCHAR(Readied->Rec.Title.c_str())))
			.Date(FString(UTF8_TO_TCHAR(Readied->Rec.Date.c_str())));
		Card->SetNote(LandCard::Wait);
		CardFrame = SNew(SDPIScaler).DPIScale(LandCard::Lettering)[Card.ToSharedRef()];
		GEngine->GameViewport->AddViewportWidgetContent(CardFrame.ToSharedRef(), LandCard::Layer);
		CardHold = BattleOpening::Hold();
		CardDrawn = 0;
		CardUp = FPlatformTime::Seconds();
		CardLaid = CardClears = -1.0;
	}
	return CardDrawn++ < BattleOpening::Drawn;
}

void ALandBattle::HoldCard(float DeltaSeconds)
{
	if (!Card.IsValid() || !State.IsValid())
	{
		return;
	}
	FLandBattleState& S = *State;
	const double Now = FPlatformTime::Seconds();
	if (CardClears >= 0.0)
	{
		const double Share = BattleOpening::Left(Now - CardClears);
		if (Share <= 0.0)
		{
			DropCard();
			return;
		}
		Card->SetLeft(Share);
		return;
	}
	if (CardLaid < 0.0)
	{
		// (the frame just ended is the long one that laid the field: not one of those it waits on)
		CardLaid = Now;
		Card->SetKeeper(Screen);
		return;
	}
	if (!bShadersReady)
	{
		// (the first time the game is run on a machine: up to four minutes, and Tick's own note says how many are left)
		CardLaid = Now;
		CardHold.Quick = 0;
		Card->SetNote(S.Note.empty() ? FString(LandCard::Wait) : FString(UTF8_TO_TCHAR(S.Note.c_str())));
		return;
	}
	Card->SetNote(LandCard::Wait);
	// (the frame just ended as the speed log reads it, and as the air battle's opening does: WarmTick)
	const BattleOpening::Why Why = CardHold.Step(1000.0 * static_cast<double>(DeltaSeconds), FPlatformTime::ToMilliseconds(GGameThreadTime),
		FPlatformTime::ToMilliseconds(GRenderThreadTime), Now - CardLaid, LivePieces > 0, !bWarmDone,
		!Live.IsValid() || bLiveBroken || S.Rec.bOver || S.bCard || S.Stalled != 0);
	if (Why == BattleOpening::Why::Held)
	{
		return;
	}
	CardClears = Now;
	S.bOpening = false;
	Card->SetLeft(1.0 - 1e-6); // (whole to the eye, and the mouse goes through it from here)
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): the opening's title card stood %.1f s, %.1f s of it over the laid field: %d frames, the slowest %.0f ms (%s)"),
		Now - CardUp, Now - CardLaid, CardHold.Frames, CardHold.Slowest, LandCard::Said(Why));
}

void ALandBattle::DropCard()
{
	if (CardFrame.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(CardFrame.ToSharedRef());
	}
	CardFrame.Reset();
	Card.Reset();
	CardUp = CardLaid = CardClears = -1.0;
	if (State.IsValid())
	{
		State->bOpening = false;
	}
}
