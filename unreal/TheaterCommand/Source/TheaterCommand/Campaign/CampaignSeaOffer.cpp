// (Release 2, the row seacommand; Battle/SEA-LIVE.md) The month that stops at sea. Where a fleet of his meets the enemy as
// his month closes, the rules answer TC.endMonth with a card in the month's place (Rules/sea-offer.ts): nothing of the
// month has happened, and the table stands as he left it. COMMAND THE FLEET opens the action as a battle he fights
// (ASeaBattle), and the month is then ended once more, from the same moment, with his result in place of the staff's dice.
// LEAVE IT TO THE STAFF lays down the month as his staff fought it, which the rules already have: he waits for nothing.
//
// Whatever fails, the month ends. A battle that will not open, or that closes with no result, is the staff's; where the
// rules have no month waiting it is ended again; and after SeaStopsAMonth stops they are told to stop no more, so the
// next answer is the month. With the row off (ASeaBattle::CommandOn) no month stops, and nothing here runs.
//
// Modelled on the SCRAMBLE card (CampaignPlayerController.cpp), whose hold on the keys and the table it shares.
//
// And his own ATTACK on an enemy fleet (the card "fleetattack:fleet:target"): COMMAND THE FLEET there opens the battle the
// order comes to (TC.seaAttack). The rules give the order as the battle ends, with his result, so a war saved from then
// on has it; the act of the card, asked once more, answers what came of it, for the map to show. A battle that comes to
// nothing is the staff's, as SEND THEM IN has it.

#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/CampaignSounds.h"
#include "TheaterCommand.h"
#include "Battle/AirBattle.h"
#include "Battle/LandBattle.h"
#include "Battle/SeaBattle.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace SeaOffer
{
	/** The rules stop a month three times at most (Rules/sea-offer.ts, MOST); past this many, whatever they answer, they are told to stop none. */
	constexpr int32 SeaStopsAMonth = 6;
}

bool ACampaignPlayerController::StopsAtSea() const
{
	return !bScripted && ASeaBattle::CommandOn();
}

void ACampaignPlayerController::ForgetSea()
{
	SeaCard = FSeaCard();
	SeaStops = 0;
	SeaFought.Reset();
	bSeaFoughtRest = false;
	SeaAttacking.Reset();
}

bool ACampaignPlayerController::OfferSea()
{
	const FSeaOffer Offer = Month.Sea;
	Month.Sea = FSeaOffer();
	++SeaStops;
	if (SeaStops > SeaOffer::SeaStopsAMonth)
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea: the month has stopped %d times; the rules are told to stop no more this month"), SeaStops);
		if (FCampaignSession* Session = GetSession())
		{
			Session->TellSeaMode(false); // (told again as the next month is ended)
		}
		EndMonthAgain();
		return true;
	}
	if (!StopsAtSea())
	{
		LeaveSea(Offer.Key, false); // (the row switched off since the rules were told: his staff fights it, as before)
		return true;
	}
	if (bFrameHidden)
	{
		ToggleFrame(); // (the card stands in the frame)
	}
	// The eye goes to the sea where they met.
	if (Map.IsValid() && Map->GetData().Seas.IsValidIndex(Offer.Zone))
	{
		if (ACampaignCameraPawn* Eye = Cast<ACampaignCameraPawn>(GetPawn()))
		{
			const FVector2D At = Map->GetData().Seas[Offer.Zone].Center;
			Eye->GoTo(Map->MapToWorld(At.X, At.Y), FMath::Clamp(Eye->GetZoom(), 0.42f, 0.6f));
		}
	}
	SeaCard = FSeaCard();
	SeaCard.bVisible = true;
	SeaCard.Offer = Offer;
	SeaCard.Since = FPlatformTime::Seconds();
	if (SeaStops > 1)
	{
		CampaignSounds::Play(this, TEXT("bell"), 0.6f); // (the first comes with END THE MONTH's own bell)
	}
	UE_LOG(LogTheater, Display, TEXT("Sea: the month stops at %s: %s %s against %s; the staff's chance %.0f in 100"), *Offer.Key, *Offer.Words, *Offer.Mine.Ships, *Offer.Theirs.Ships, Offer.Chance * 100.0f);
	return true;
}

void ACampaignPlayerController::ToggleSeaRest()
{
	if (SeaCard.bVisible)
	{
		SeaCard.bRest = !SeaCard.bRest;
	}
}

void ACampaignPlayerController::AnswerSea(bool bCommand)
{
	if (!SeaCard.bVisible || FPlatformTime::Seconds() - SeaCard.Since < 0.5)
	{
		return; // (no card, or a doubled press in its first half second)
	}
	const FSeaOffer Offer = SeaCard.Offer;
	const bool bRest = SeaCard.bRest;
	SeaCard = FSeaCard();
	FCampaignSession* Session = GetSession();
	UWorld* Here = GetWorld();
	if (!bCommand || !Session || !Here)
	{
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		LeaveSea(Offer.Key, bRest);
		return;
	}
	if (!Map.IsValid() || TActorIterator<AAirBattle>(Here) || TActorIterator<ALandBattle>(Here) || TActorIterator<ASeaBattle>(Here))
	{
		// (FlyLive's guards: two battles never run at once)
		UE_LOG(LogTheater, Warning, TEXT("Sea: %s cannot open (no table, or a battle is already up); left to the staff"), *Offer.Key);
		CampaignSounds::Play(this, TEXT("click"), 0.6f);
		LeaveSea(Offer.Key, bRest);
		return;
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	ASeaBattle* Sea = Here->SpawnActor<ASeaBattle>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Sea)
	{
		LeaveSea(Offer.Key, bRest);
		return;
	}
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Sea->HandBack = [Self](const FString& EndJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->SeaHandBack(EndJson);
		}
	};
	SeaFought = Offer.Key;
	bSeaFoughtRest = bRest;
	LiveSea = Sea;
	if (!Sea->BeginLiveCall(Session, TEXT("seaStart"), FCampaignSession::SeaArgs(Offer.Key)))
	{
		// (the rules would not open it after all: the staff's, and the words said again with the month's first line, which
		// takes the line under the map at once: see ScrambleNote)
		Sea->HandBack = nullptr;
		Sea->Destroy();
		LiveSea.Reset();
		SeaFought.Reset();
		const FString Cannot = TEXT("This battle cannot be fought by hand: your staff commands the fleet.");
		Notify(Cannot, 6.0);
		ScrambleNote = ScrambleNote.IsEmpty() ? Cannot : ScrambleNote + TEXT(" ") + Cannot;
		LeaveSea(Offer.Key, bRest);
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Sea: %s opened, the fleet his"), *Offer.Key);
}

void ACampaignPlayerController::SeaHandBack(const FString& EndJson)
{
	LiveSea.Reset();
	const FString Key = SeaFought;
	SeaFought.Reset();
	if (Key.IsEmpty())
	{
		return; // (the war it belonged to has gone from the table: ForgetSea)
	}
	if (EndJson.IsEmpty() || EndJson == TEXT("null"))
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea: the battle for %s closed with no result; left to the staff"), *Key);
		LeaveSea(Key, bSeaFoughtRest);
		return;
	}
	if (bSeaFoughtRest)
	{
		if (FCampaignSession* Session = GetSession())
		{
			Session->AskAtSeaAgain(false); // (the tick on the card: this battle was the last he is asked about in this war)
		}
	}
	EndMonthAgain();
}

void ACampaignPlayerController::LeaveSea(const FString& Key, bool bRest)
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	bMonthTurning = true;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->SeaLeaveAside(Key, bRest, !bScripted, [Self, Key](bool bAnswered, FMonthResult&& Played)
	{
		ACampaignPlayerController* Me = Self.Get();
		if (!Me)
		{
			return;
		}
		Me->bMonthTurning = false;
		if (!bAnswered)
		{
			UE_LOG(LogTheater, Warning, TEXT("Sea: the rules have no month waiting on %s; the month is ended again"), *Key);
			Me->EndMonthAgain();
			return;
		}
		Me->Month = MoveTemp(Played);
		Me->SeaAnswered();
	});
}

void ACampaignPlayerController::EndMonthAgain()
{
	FCampaignSession* Session = GetSession();
	if (!Session)
	{
		return;
	}
	bMonthTurning = true;
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Session->EndMonthAside(!bScripted, [Self](FMonthResult&& Played)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->bMonthTurning = false;
			Me->Month = MoveTemp(Played);
			Me->SeaAnswered();
		}
	});
}

void ACampaignPlayerController::SeaAnswered()
{
	if (!GetSession() || !Map.IsValid())
	{
		return;
	}
	WatchIndex = 0;
	const bool bWasWatching = bAlwaysWatch;
	bAlwaysWatch = bScrambleWatch; // (END THE MONTH AND WATCH held it for that press only: as TakeScrambleAnswer)
	MonthAnswered();
	bAlwaysWatch = bWasWatching;
}

void ACampaignPlayerController::CommandAttack(const FString& Fleets)
{
	FCampaignSession* Session = GetSession();
	UWorld* Here = GetWorld();
	if (!Session || !Here || !bPageOpen || IsAnswering())
	{
		return;
	}
	const FString ByStaff = FString::Printf(TEXT("fleetattack:%s:staff"), *Fleets);
	TArray<FString> Ids;
	Fleets.ParseIntoArray(Ids, TEXT(":"));
	const bool bBusy = !Map.IsValid() || TActorIterator<AAirBattle>(Here) || TActorIterator<ALandBattle>(Here) || TActorIterator<ASeaBattle>(Here);
	ASeaBattle* Sea = Ids.Num() == 2 && StopsAtSea() && !bBusy ? Here->SpawnActor<ASeaBattle>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
	if (!Sea)
	{
		PressPage(ByStaff);
		return;
	}
	const TWeakObjectPtr<ACampaignPlayerController> Self(this);
	Sea->HandBack = [Self](const FString& EndJson)
	{
		if (ACampaignPlayerController* Me = Self.Get())
		{
			Me->AttackHandBack(EndJson);
		}
	};
	SeaAttacking = Fleets;
	LiveSea = Sea;
	if (!Sea->BeginLiveCall(Session, TEXT("seaAttack"), FString::Printf(TEXT("[%d,%d]"), FCString::Atoi(*Ids[0]), FCString::Atoi(*Ids[1]))))
	{
		// (nothing to fight: the enemy is not found, or makes for port. The order is given, and its answer says which)
		Sea->HandBack = nullptr;
		Sea->Destroy();
		LiveSea.Reset();
		SeaAttacking.Reset();
		PressPage(ByStaff);
		return;
	}
	CampaignSounds::Play(this, TEXT("stamp"), 0.6f);
	UE_LOG(LogTheater, Display, TEXT("Sea: his own attack (%s) opened, the fleet his"), *Fleets);
	// The card's order goes ahead: a split made for it stands (AttackFleetWith), and the card is put away.
	HeldBackSquadron = HeldBackFrom = INDEX_NONE;
	HeldBackCard.Reset();
	ClosePage();
}

void ACampaignPlayerController::AttackHandBack(const FString& EndJson)
{
	LiveSea.Reset();
	const FString Fleets = SeaAttacking;
	SeaAttacking.Reset();
	FCampaignSession* Session = GetSession();
	if (Fleets.IsEmpty() || !Session || !Map.IsValid())
	{
		return; // (the war it belonged to has gone from the table: ForgetSea)
	}
	const bool bFought = !EndJson.IsEmpty() && EndJson != TEXT("null");
	if (!bFought)
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea: his attack (%s) closed with no result; his staff fights it"), *Fleets);
	}
	FString Note, Next;
	TArray<FSortie> Sorties;
	FActExtras Extras;
	const bool bOk = Session->Act(FString::Printf(TEXT("fleetattack:%s%s"), *Fleets, bFought ? TEXT("") : TEXT(":staff")), INDEX_NONE, Note, &Sorties, &Next, &Extras);
	ShowWar(Session->GetView(), TArray<FCorpsMove>());
	RefreshOrders();
	if (!Note.IsEmpty())
	{
		Notify(Note, 12.0);
	}
	if (bOk)
	{
		ShowSeaFight(Extras, !bFought);
	}
}
