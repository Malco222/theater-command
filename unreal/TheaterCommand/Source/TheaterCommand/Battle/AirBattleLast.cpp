// The last picture of a battle in the air: those who are left, flying home (AIR-SCENE.md item 214, the row flyLastShot;
// Battle/AirLastShot says how the camera goes, and why). 26 December 2026, whole raids played through to the end: with the
// rules' last word the clock stops, and the aircraft hung still in the air for the four seconds before the result's card, and
// behind it for as long as he read.
//  - LastFlown, each frame before the show is advanced: once the battle is over the show is flown on past the last view
//    (Show::FlyOn), at the x1 button's pace whatever he had pressed. S.BattleT, the desk and its words, the live rules and what
//    is booked stand where they stood: only what is drawn goes on.
//  - LastLook, each frame after every other shot has been watched: on the first of them the shot is begun, if the camera is the
//    strategy camera's (riding or locked on an aircraft he flies on home with that one), and any other shot still on is ended.
//    With the row flyStraightIn that is under the black of the run home, which lifts on it. It is laid by BombEyeAim, as the
//    others are; a drag, a zoom or a pick gives him his own camera back, over the same flying picture.
//  - SmokeWhole, at every move of a trail of smoke or fire: over a hurried stretch the smoke is laid behind her as she flew it,
//    so that the shot does not open on one that seems to have caught fire that moment.
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoLastShot), nothing here runs, and nothing flies past the
// last view.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirLastShot.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool LastShotOn()
{
	return FLandLive::RuleNow(TEXT("flyLastShot"));
}

void AAirBattle::LastRead()
{
	FAirBattleState& S = *State;
	S.bLastShot = LastShotOn();
	S.LastShot = AirLastShot();
	S.FlownT = -1.0;
	S.FlownFor = 0.0;
	S.Smokes.clear();
	if (S.bLastShot)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The survivors fly home\" (flyLastShot) on: the battle over, they fly on, and the camera falls back from beside one of them."));
	}
}

double AAirBattle::LastFlown(double Real, double Till)
{
	FAirBattleState& S = *State;
	if (!S.bLastShot || !S.Desk.Head().bOver)
	{
		return Till;
	}
	if (S.FlownT < 0.0)
	{
		S.FlownT = FMath::Max(Till, S.Show.Shown());
	}
	if (S.FlownFor < AirLastShot::FlyS)
	{
		S.FlownFor += Real;
		S.FlownT += Real * S.Clock.OnePace() / FMath::Max(S.Board.Scale, 0.1);
		S.Show.FlyOn(S.FlownT + 1.0); // (always the next view in hand, as in the battle: Feed)
	}
	return S.FlownT;
}

void AAirBattle::SmokeWhole(FBattleEffects& Kit, int32 Key, double Now, double Lit, const FVector& At, const FVector& Velocity)
{
	FAirBattleState& S = *State;
	if (!S.bLastShot)
	{
		return;
	}
	// (the oldest first, each step within the kit's own silence, so that it lays them as one trail)
	for (double Back = S.Smokes[Key].Moved(Now, Lit); Back > 0.0; Back -= AirLastShot::Smoke::StepS)
	{
		Kit.TrailMove(Now - Back, Key, At - Velocity * Back, Velocity);
	}
}

void AAirBattle::LastLook(double Real)
{
	FAirBattleState& S = *State;
	if (!S.bLastShot || !S.Desk.Head().bOver)
	{
		return;
	}
	// (whatever else was on, or begins now: its battle is over)
	if (S.BombEye.Now().What != AirDesk::BombEye::Part::None)
	{
		S.BombEye.GiveUp();
	}
	if (S.LookBack.On())
	{
		S.LookBack.GiveUp();
	}
	if (S.ShipFilm.On())
	{
		S.ShipFilm.GiveUp();
	}
	if (S.BailFilm.On())
	{
		S.BailFilm.GiveUp();
	}
	if (S.ClashFilm.On())
	{
		S.ClashFilm.GiveUp();
	}
	if (S.CrashFilm.On())
	{
		S.CrashFilm.GiveUp();
	}
	if (S.Roam.On())
	{
		S.Roam.GiveUp();
	}
	AirLastShot::Told Told;
	Told.Real = Real;
	Told.Pace = S.Clock.OnePace();
	Told.Side = S.Desk.MySideIndex();
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Base = S.Sky.Base;
	if (S.LastShot.Tried())
	{
		S.LastShot.Watch(S.Show, Told);
		return;
	}
	if (S.bClose || S.bFlying || S.bWarming || S.LockKey >= 0 || !ShotFolder.IsEmpty() || TimeEyeKey >= 0)
	{
		S.LastShot.Pass();
		return;
	}
	if (S.LastShot.Begin(S.Show, Told))
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the last shot, from beside aircraft %d, at air %.1f s."), S.LastShot.Plane, S.Show.AirNow());
	}
	else
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: no last shot: nobody left up to go home with, or no clear way to go with them."));
	}
}
