// The camera goes about the battle while nobody has a hand on it (AIR-SCENE.md item 212, the row flyRoam; Battle/AirRoam says
// where to, and why). 26 December 2026, whole raids played through with the hands off the controls: between the films of a
// moment the strategy camera held one formation from one side for one to ten minutes on end.
//  - RoamLook, each frame after every other shot has been watched, and before the effects are played: how long his hand has been
//    off everything, not the camera alone (HandMoved: the mouse, its buttons, a key), and whether the strategy camera is free:
//    nothing in his hand or followed, no card or question, no other shot. Its shot is laid by BombEyeAim, as the others are.
//  - His hand gives him back his own camera on the next frame, where and as he had it.
//  - Back in his own picture, a formation is seen from the side with the most of the fight about it (AirView::Told::bBox, laid by
//    FightViewLook), until he has once turned the camera himself: from there on the way he looks at one is his.
//  - The clock is his: a shot of this never holds it back or hurries it.
//  - No picture stands for a blink between two others (PictureStands, each frame before any shot is watched): a film that can
//    wait does until the picture has stood a moment, a shot that has run its time stays until the next one has the picture,
//    and one that is on stays as the picture goes black. Pictures of under 2.5 s between two others in 23 raids: 38 before it,
//    13 of them of half a second or less; 6 since.
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoRoam), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirRoam.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool RoamOn()
{
	return FLandLive::RuleNow(TEXT("flyRoam"));
}

void AAirBattle::RoamRead()
{
	FAirBattleState& S = *State;
	S.bRoam = RoamOn();
	S.Roam = AirRoam();
	S.RoamQuiet = 0.0;
	S.bRoamHand = false;
	S.bRoamSaid = false;
	S.Stood = AirRoam::Stands();
	S.bHeldCut = S.bShotNear = S.bLookWaits = false;
	if (S.bRoam)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The camera goes about the battle\" (flyRoam) on: his hand off everything for %.0f s, the picture is cut to another place in the battle for some seconds, and back."), AirRoam::QuietS);
	}
}

void AAirBattle::HandMoved()
{
	if (State.IsValid())
	{
		State->bRoamHand = true;
	}
}

void AAirBattle::PictureStands(double Real)
{
	FAirBattleState& S = *State;
	if (!S.bRoam)
	{
		return;
	}
	// (whose picture it is, as BombEyeAim picks it, and whether that one was cut in itself)
	const AirDesk::BombEye::Shot* Shot = nullptr;
	int Whose = 0;
	if (S.LookBack.On()) { Whose = 1; Shot = &S.LookBack.Now(); }
	else if (S.ShipFilm.On()) { Whose = 2; Shot = &S.ShipFilm.Now(); }
	else if (S.BailFilm.On()) { Whose = 3; Shot = &S.BailFilm.Now(); }
	else if (S.ClashFilm.On()) { Whose = 4; Shot = &S.ClashFilm.Now(); }
	else if (S.CrashFilm.On()) { Whose = 5; Shot = &S.CrashFilm.Now(); }
	else if (S.BombEye.Now().What != AirDesk::BombEye::Part::None) { Whose = 6; Shot = &S.BombEye.Now(); }
	else if (S.Roam.On()) { Whose = 7; Shot = &S.Roam.Now(); }
	else if (S.bClose || S.bFlying || (S.bTimeCut && S.Cut.Cover() >= 1.0)) { Whose = 8; }
	S.Stood.Step(Whose, Shot ? Shot->bCut : S.bHeldCut, Real);
	S.bHeldCut = S.bLookWaits = false; // (CityLook says it again where it still waits)
	S.bShotNear = (S.bBombEye && !S.BombEye.Over() && S.BombEye.RunFrom < 0.0 && AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, AirRoam::NearM))
		|| (S.bBailFilm && S.BailFilm.Waits(S.Show, AirRoam::NearS * S.Clock.AirPace()));
}

void AAirBattle::RoamLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bRoam || S.Roam.Over())
	{
		return;
	}
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.bRoamHand || S.ZoomWant >= 0.0 || S.Hand != S.RoamHeld || !Asked.Equals(S.RoamAsked, 1e-3);
	S.RoamQuiet = bTouched ? 0.0 : S.RoamQuiet + Real;
	S.RoamAsked = Asked;
	S.RoamHeld = S.Hand;
	S.bRoamHand = false;
	const AirRoam::Take Was = S.Roam.Of();
	if (bTouched && S.Roam.On())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the camera about the battle: his hand, back to his own (%s, air %.1f s)."), UTF8_TO_TCHAR(AirRoam::Name(Was)), S.Show.AirNow());
		S.Roam.GiveUp();
		return;
	}
	AirRoam::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.RoamQuiet;
	Told.Pace = S.Clock.AirPace();
	Told.bFree = S.Hand.empty() && S.Watch < 0 && !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None && !S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On()
		&& !S.ClashFilm.On() && !S.CrashFilm.On() && !(S.bTimeCut && S.Cut.Cover() >= 1.0) && !S.Desk.Head().bOver && !S.Clock.bQuestion && ShotFolder.IsEmpty() && TimeEyeKey < 0;
	// (his bombs in a few seconds, or a crew about to bail out, where theirs is still to be filmed: each of them is once a battle)
	Told.bSoon = S.bBombEye && !S.BombEye.Over() && S.BombEye.RunFrom < 0.0 && AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, AirRoam::BombsM);
	Told.bSoon = Told.bSoon || (S.bBailFilm && S.BailFilm.Waits(S.Show));
	const bool bCrashSoon = S.bCrashFilm && S.CrashFilm.Waits(S.Show); // (nor just before two meet, and one that is on stays till then)
	Told.bSoon = Told.bSoon || bCrashSoon;
	Told.bNear = S.bShotNear || bCrashSoon;
	Told.bDarkens = S.bTimeCut && S.Cut.Cover() > 0.0;
	Told.Stood = S.Stood.For;
	Told.Heading = Yaw; // (the scene's turn is the compass's: its X is north, its Y east, World)
	Told.Pitch = Pitch;
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Base = S.Sky.Base;
	S.Roam.Watch(S.Show, Told);
	const AirRoam::Take Now = S.Roam.Of();
	if (!S.Roam.On() || !S.Roam.Now().bCut)
	{
		return;
	}
	const AirRoam::Taken& Shot = S.Roam.All.back();
	UE_LOG(LogTheater, Display, TEXT("Air battle: the camera about the battle: %s, from air %.1f s (aircraft %d, %d)."), UTF8_TO_TCHAR(AirRoam::Name(Now)), S.Show.AirNow(), Shot.Plane, Shot.Other);
	if (!S.bRoamSaid)
	{
		// (once a battle: what the picture is doing, and how he has it back)
		S.bRoamSaid = true;
		S.Note = "The camera looks round the battle while your hands are off. Move the mouse to have it back.";
		S.NoteAge = 0.0;
	}
}
