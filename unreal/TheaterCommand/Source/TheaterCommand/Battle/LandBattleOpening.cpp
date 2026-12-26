// An opening the player's chief of staff points out (release 2, the land rule row `opening`; LandOpening.h): ALandBattle's
// part. It tells the rules' thread when he is to think, reads his word, lays the way he means on the ground and takes the
// player's answer. SLandBattleScreen draws the sign.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

#include <string>

bool ALandBattle::OpeningsShown() const
{
	if (!State.IsValid() || !FLandLive::RuleNow(TEXT("opening")))
	{
		return false;
	}
	const FLandBattleState& S = *State;
	return Live.IsValid() && !bLiveBroken && S.General.bOn && !S.General.bFilm && !S.NightNow.bNight && S.Rec.Me >= 0 && !S.Rec.bSetup && !S.General.Clipboard.Deploying() && !S.bCard && S.Stalled == 0
		&& S.Rec.After == 0 && !S.Pass.IsOn() && !S.General.bAllBackAsk && !S.General.bAllBack;
}

void ALandBattle::TickOpening()
{
	if (!Live.IsValid() || !State.IsValid() || !FLandLive::RuleNow(TEXT("opening")))
	{
		return;
	}
	FLandBattleState& S = *State;
	// (at x4 the rules have no time to spare, and he none to read it)
	Live->Think(OpeningsShown() && S.Speed <= 2.0);
	std::string Note;
	while (Live->TakeOpening(Note))
	{
		S.Opening.Take(Note);
	}
	const LandOpening::Read* Up = OpeningsShown() ? S.Opening.Up(S.Battle) : nullptr;
	if (Up && Up->N != S.OpeningTold)
	{
		S.OpeningTold = Up->N;
		const LandFeed::Block* Unit = S.Rec.BlockOf(Up->Unit);
		const LandFeed::Block* Target = S.Rec.BlockOf(Up->Target);
		const LandFeed::Block* By = S.Rec.BlockOf(Up->By);
		UE_LOG(LogTheater, Display, TEXT("Land opening %d at %.1f s: %s; %s"), Up->N, S.Battle, Unit && Target ? UTF8_TO_TCHAR(LandOpening::Order(Unit->Short, S.Rec.CallOf(Target->Id)).c_str()) : TEXT("units not known"),
			UTF8_TO_TCHAR(LandOpening::Reason(*Up, By ? By->Short : std::string()).c_str()));
	}
}

void ALandBattle::AnswerOpening(bool bShow)
{
	if (!OpeningsShown())
	{
		return;
	}
	FLandBattleState& S = *State;
	const LandOpening::Read* const Up = S.Opening.Up(S.Battle);
	const LandCommand::Tag* const Target = Up ? S.General.Clipboard.TagOf(Up->Target) : nullptr;
	if (!Up || !Target)
	{
		return;
	}
	// (the unit in his hand either way, so that he sees whom it is about, and what it does next is his)
	S.General.Armed.clear();
	S.General.Clipboard.Pick(Up->Unit, false);
	if (bShow)
	{
		S.GeneralIn.GoBlock = Up->Unit;
		S.GeneralIn.bFollow = false;
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Land opening %d taken at %.1f s"), Up->N, S.Battle);
	GiveGeneral(FString(UTF8_TO_TCHAR(LandOpening::Command(*Up).c_str())), TEXT("attack"), Up->Target, TArray<FVector2D>(), Target->X, Target->Y, { Up->Unit });
	S.Opening.Answer();
}
