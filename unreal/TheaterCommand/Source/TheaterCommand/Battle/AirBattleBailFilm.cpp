// A crew that bails out, filmed (AIR-SCENE.md item 185, the row flyBailFilm; Battle/AirBailFilm says when, and from where).
// 25 December 2026, Brian's "make it realistic and cinimatic feeling" and "remember parachutes": crews leave by their own
// hatches and come down under real parachutes (item 176), and the strategy camera, a kilometre off, never saw one of them.
//  - BailLook, each frame after the other shots have been watched and before the effects are played: the watch is told how
//    long his hand has been off the camera and whether anything else has it or is about to. Its shot is laid by BombEyeAim,
//    as the bomb run's own eye is, and given up the same way; while it is on the clock keeps the player's pace (Tick).
// It needs the crews of item 176 (Show::SetBail; -TheaterAirOldChutes turns them off). Looks only: nothing the rules count
// reads any of it. Off (-TheaterAirNoBailFilm), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBailFilm.h"
#include "Battle/AirBattleState.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool BailFilmOn()
{
	return FLandLive::RuleNow(TEXT("flyBailFilm"));
}

void AAirBattle::BailFilmRead()
{
	FAirBattleState& S = *State;
	S.bBailFilm = BailFilmOn() && S.Show.Bail();
	S.BailFilm = AirBailFilm();
	S.BailQuiet = 0.0;
	if (S.bBailFilm)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"A crew bails out, filmed\" (flyBailFilm) on: once a battle, where %d or more of a bomber's crew get out, the camera goes beside her and then down with one of them."), AirBailFilm::MenLeast);
	}
	else if (BailFilmOn())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"A crew bails out, filmed\" (flyBailFilm) is asked for, but the crews bail out as before (-TheaterAirOldChutes), and it needs the new ones: left out."));
	}
}

void AAirBattle::BailLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bBailFilm || S.BailFilm.Over())
	{
		return;
	}
	// (his hand on the camera: a drag, the wheel, another squadron picked or followed)
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.ZoomWant >= 0.0 || S.Hand != S.BailHand || !Asked.Equals(S.BailAsked, 1e-3);
	S.BailQuiet = bTouched ? 0.0 : S.BailQuiet + Real;
	S.BailAsked = Asked;
	S.BailHand = S.Hand;
	const bool bWasOn = S.BailFilm.On();
	AirBailFilm::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.BailQuiet;
	// (only the strategy camera's, as the last look back's: AirBattleCity.cpp)
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None && !S.LookBack.On() && !S.ShipFilm.On() && !S.ClashFilm.On() && !S.CrashFilm.On()
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (bWasOn || !S.Clock.bQuestion);
	// (the bomb run's eye, until it has begun)
	Told.bSoon = S.bBombEye && !S.BombEye.Over() && S.BombEye.RunFrom < 0.0 && AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY);
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Base = S.Sky.Base;
	S.BailFilm.Watch(S.Show, Told);
	if (S.BailFilm.On() != bWasOn)
	{
		const AirBailFilm::Taken& Take = S.BailFilm.All.back();
		if (S.BailFilm.On())
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: a crew bails out, filmed: begins at air %.1f s (bomber %d, %d men)."), S.Show.AirNow(), Take.Plane, Take.Men);
		}
		else
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: a crew bails out, filmed: over at air %.1f s, %.1f air seconds, man %d, his canopy %s."),
				S.Show.AirNow(), Take.Till - Take.From, Take.Nth, Take.FullAt >= 0.0 ? TEXT("seen full") : TEXT("not seen full"));
		}
	}
}
