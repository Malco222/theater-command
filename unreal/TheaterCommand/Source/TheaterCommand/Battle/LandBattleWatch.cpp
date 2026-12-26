// While he only watches (release 2, the land rule rows `stepback` and `keepup`): ALandBattle's part. How long he has touched
// nothing, and so how far his screen steps aside (ScreenRest.h); and the place his view keeps up with by itself
// (LandKeepUp.h), handed to his camera as a point to follow. SLandBattleScreen draws what is left of the screen.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandHudWords.h"
#include "Battle/LandLive.h"
#include "Battle/ScreenRestRule.h"
#include "TheaterCommand.h"

#include <cmath>
#include <string>
#include <vector>

namespace
{
	/** The view goes over to another fight by itself only once he has touched nothing for so long, real seconds, and never
	 * while his eye is nearer than this to what it looks at, metres along the ground: he is looking at something there. */
	constexpr double KeepUpAfter = 4.0, KeepUpNearest = 60.0;
}

void ALandBattle::TickWatch(double Real)
{
	if (!State.IsValid())
	{
		return;
	}
	FLandBattleState& S = *State;
	const FLandGeneralShown& G = S.General;
	const LandGeneralEye::Input& In = S.GeneralIn;
	// (a key of the view's held, and the pointer left at the screen's edge, move the view as long as they are: his hand)
	const bool bTouched = S.bRestTouched || In.PanRight != 0.0 || In.PanAhead != 0.0 || In.EdgeRight != 0.0 || In.EdgeAhead != 0.0 || S.GeneralTurnHeld != 0.0 || S.GeneralTiltHeld != 0.0;
	S.bRestTouched = false;
	const bool bDrag = G.bBox || G.bLine || G.bCarry || G.bSmoke;
	const bool bDecided = S.Rec.bOver && S.Battle >= S.Rec.End - 1e-6;
	const bool bAsked = G.bAllBackAsk || S.AfterUp > 0.0 || S.Stalled != 0;
	const bool bRead = S.FieldDesk.Current() || (S.WhisperDesk.Showing() && S.WhisperDesk.Now().bShown && !S.WhisperDesk.Now().bHeld);
	const bool bFree = Live.IsValid() && !bLiveBroken && G.bOn && !G.bFilm && !S.NightNow.bNight && S.Rec.Me >= 0 && !S.Rec.bSetup
		&& !G.Clipboard.Deploying() && !S.bCard && !bDecided && S.Speed > 0.0 && !S.Pass.IsOn() && S.ScreenAway <= 0.0 && !bDrag && !bAsked;
	const bool bWatches = bFree && !bRead;
	// (his pointer left on a unit, whose plate he may still be reading: twice the wait)
	// (an army near breaking, and the day's last minute: the line that says so stands while the rest is away)
	const bool bUrgent = LandHudWords::AimAt(S.Rec, S.Battle, G.bAllBack, S.Words.BreakOwn, S.Words.BreakEnemy).IsUrgent();
	S.Rest.Step(Real, bTouched, bWatches && ScreenRest::RuleOn(), S.FieldHover >= 0 ? 2.0 * ScreenRest::Rest::After : ScreenRest::Rest::After, bUrgent);
	// The key N presses itself where all is quiet and he only watches (release 2, the row `quietpass`): not while his chief of
	// staff points out an order, nor while his whole army falls back. A staff note is up all through a new player's first
	// battle, and the one on the quiet says that it skips itself: that one does not hold it up, and any other only for as
	// long again, by when he has read it.
	const FieldNotes::Note* const NoteUp = S.FieldDesk.Current();
	const double Wait = (bRead && !(NoteUp && NoteUp->Id == "quiet") ? 2.0 : 1.0) * ScreenRest::QuietPass::OnLand;
	const bool bCalm = S.MomentHere < 0 && S.QuietFor > FLandBattleState::QuietSaid;
	const bool bQuiet = bFree && ScreenRest::QuietPassOn() && MomentsShown() && bCalm && S.Rec.After == 0 && !G.bAllBack
		&& !(OpeningsShown() && S.Opening.Up(S.Battle));
	if (S.QuietPass.Step(Real, bQuiet, Wait, bTouched, !bCalm))
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: all quiet at %.1f s and nothing touched for %.0f s: passed over by itself"), S.Battle, Wait);
		NextMoment(false);
	}
}

bool ALandBattle::KeepUpOffered() const
{
	if (!State.IsValid() || !ScreenRest::KeepUpOn())
	{
		return false;
	}
	const FLandBattleState& S = *State;
	return Live.IsValid() && S.bFreeView && S.bGeneralEye && S.General.bOn && !S.General.bFilm && !S.NightNow.bNight && S.Rec.Me >= 0 && !S.Rec.bSetup && !S.General.Clipboard.Deploying() && !S.bCard;
}

bool ALandBattle::SwitchKeepUp()
{
	if (!KeepUpOffered())
	{
		return false;
	}
	FLandBattleState& S = *State;
	S.bKeepUpDue = false;
	if (S.KeepUp.IsOn())
	{
		S.KeepUp.LetGo();
		S.Note = "THE VIEW IS YOURS. J TAKES IT BACK TO THE FIGHTING";
	}
	else
	{
		S.KeepUp.Begin(S.GeneralEye.LookAt().X, S.GeneralEye.LookAt().Y);
		S.Note = "THE VIEW KEEPS UP WITH THE FIGHTING. MOVE IT YOURSELF, OR PRESS J, TO LET GO";
	}
	S.bKeepUpTold = true;
	S.NoteAge = 0.0;
	return true;
}

void ALandBattle::KeepUp(double Real)
{
	FLandBattleState& S = *State;
	LandGeneralEye::Input& In = S.GeneralIn;
	if (In.bOpen)
	{
		// (the opening shot comes down behind a part of his line: from there on the view is to go with it)
		S.bKeepUpDue = true;
	}
	if (!KeepUpOffered())
	{
		if (!S.General.bFilm)
		{
			S.KeepUp.LetGo();
		}
		return;
	}
	const bool bOwn = In.PanRight != 0.0 || In.PanAhead != 0.0 || In.EdgeRight != 0.0 || In.EdgeAhead != 0.0 || In.SlideRight != 0.0 || In.SlideAhead != 0.0 || In.bGoTo || In.bTopView || In.bHillView
		|| (In.GoBlock >= 0 && In.bFollow) || (In.CallView >= 0 && S.GeneralEye.ViewKept(In.CallView));
	if (bOwn)
	{
		// (his own hand has the view: said once a battle how to have it back)
		if (S.KeepUp.IsOn() && !S.bKeepUpTold)
		{
			S.bKeepUpTold = true;
			S.Note = "THE VIEW IS YOURS. J TAKES IT BACK TO THE FIGHTING";
			S.NoteAge = 0.0;
		}
		S.bKeepUpDue = false;
		S.KeepUp.LetGo();
		return;
	}
	if (S.bKeepUpDue && !In.bOpen && (!S.GeneralEye.Flying() || In.GoBlock >= 0))
	{
		S.bKeepUpDue = false;
		S.KeepUp.Begin(S.GeneralEye.LookAt().X, S.GeneralEye.LookAt().Y);
		UE_LOG(LogTheater, Display, TEXT("Land battle (the view keeps up): begun at %.1f s"), S.Battle);
	}
	if (!S.KeepUp.IsOn())
	{
		return;
	}
	if (In.GoBlock >= 0)
	{
		// (N, Tab, a card: it goes there and stays with that unit)
		S.KeepUp.Take(In.GoBlock);
		In.GoBlock = -1;
	}
	const LandEye::Pose& Own = S.GeneralEye.Current();
	const double Back = std::hypot(Own.Eye.X - Own.Look.X, Own.Eye.Y - Own.Look.Y), Ahead = LandGeneralEye::AheadOf(Back), Way = S.GeneralEye.Heading();
	const int32 Changes = S.KeepUp.Changes();
	S.KeepUp.Step(LandKeepUp::Read(S.Rec, S.General.Clipboard.Tags(), S.Battle), std::sin(Way) * Ahead, std::cos(Way) * Ahead, S.Battle, Real, S.Rest.HandsOff() >= KeepUpAfter && Back >= KeepUpNearest);
	In.bFollowAt = S.KeepUp.Place(In.FollowAt.X, In.FollowAt.Y);
	In.FollowAtId = S.KeepUp.Number();
	if (S.KeepUp.Changes() != Changes)
	{
		const LandFeed::Block* const With = S.Rec.BlockOf(S.KeepUp.With());
		UE_LOG(LogTheater, Display, TEXT("Land battle (the view keeps up): over to %s at %.1f s"), With ? UTF8_TO_TCHAR(With->Short.c_str()) : TEXT("another unit"), S.Battle);
	}
}
