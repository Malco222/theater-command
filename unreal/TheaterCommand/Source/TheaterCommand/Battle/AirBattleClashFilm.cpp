// The first attack, filmed (AIR-SCENE.md item 201, the row flyClashFilm; Battle/AirClashFilm says when, and from where).
// 25 December 2026, Brian's "i want the air battles to be grand and epic feeling": the strategy camera, a kilometre off,
// shows enemy fighters going in at his bombers as a few dots.
//  - ClashLook, each frame after the other shots have been watched, before a crew that bails out is (BailLook: that one goes
//    on from this one where he has brought her down) and before the effects are played: the watch is told how long his hand
//    has been off the camera and whether anything else has it or is about to. Its shot is laid by BombEyeAim, as the bomb
//    run's own eye is, and given up the same way; while it is on the clock keeps the player's pace (Tick).
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoClashFilm), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBailFilm.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirClashFilm.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool ClashFilmOn()
{
	return FLandLive::RuleNow(TEXT("flyClashFilm"));
}

void AAirBattle::ClashFilmRead()
{
	FAirBattleState& S = *State;
	S.bClashFilm = ClashFilmOn();
	S.ClashFilm = AirClashFilm();
	S.ClashQuiet = 0.0;
	if (S.bClashFilm)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The first attack, filmed\" (flyClashFilm) on: once a battle, as enemy fighters go in at %d bombers or more, the camera goes in behind one, waits beside the bomber he comes at, and goes in with the next."), AirClashFilm::BoxLeast);
	}
}

void AAirBattle::ClashLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bClashFilm || S.ClashFilm.Over())
	{
		return;
	}
	// (his hand on the camera: a drag, the wheel, another squadron picked or followed)
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.ZoomWant >= 0.0 || S.Hand != S.ClashHand || !Asked.Equals(S.ClashAsked, 1e-3);
	S.ClashQuiet = bTouched ? 0.0 : S.ClashQuiet + Real;
	S.ClashAsked = Asked;
	S.ClashHand = S.Hand;
	const AirClashFilm::Take Was = S.ClashFilm.Of();
	AirClashFilm::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.ClashQuiet;
	// (only the strategy camera's, as a crew that bails out is: AirBattleBailFilm.cpp)
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None && !S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On() && !S.CrashFilm.On()
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (S.ClashFilm.On() || !S.Clock.bQuestion);
	// (the bomb run's eye, until it has begun)
	Told.bSoon = S.bBombEye && !S.BombEye.Over() && S.BombEye.RunFrom < 0.0 && AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY);
	// (and a crew about to bail out, where theirs is still to be filmed: fighters go in again, those men jump once)
	Told.bSoon = Told.bSoon || (S.bBailFilm && S.BailFilm.Waits(S.Show));
	// (the row flyRoam: not until the picture before it has stood a moment, and to the end where another has it next; off, never)
	Told.bSoon = Told.bSoon || S.Stood.For < AirRoam::StandS;
	Told.bNear = S.bShotNear;
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Base = S.Sky.Base;
	S.ClashFilm.Watch(S.Show, Told);
	const AirClashFilm::Take Now = S.ClashFilm.Of();
	if (Now == Was || S.ClashFilm.All.empty())
	{
		return;
	}
	const AirClashFilm::Taken& Film = S.ClashFilm.All.back();
	switch (Now)
	{
	case AirClashFilm::Take::First:
		UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: begins at air %.1f s, behind fighter %d as he goes in at bomber %d."), S.Show.AirNow(), Film.First, Film.Bomber);
		break;
	case AirClashFilm::Take::Beside:
		UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: beside bomber %d at air %.1f s."), S.ClashFilm.Her(), S.Show.AirNow());
		break;
	case AirClashFilm::Take::Next:
		UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: in with fighter %d at bomber %d, at air %.1f s."), Film.Next, Film.Second, S.Show.AirNow());
		break;
	case AirClashFilm::Take::Away:
		UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: along the bombers, off bomber %d, at air %.1f s."), Film.Last, S.Show.AirNow());
		break;
	case AirClashFilm::Take::None:
		UE_LOG(LogTheater, Display, TEXT("Air battle: the first attack, filmed: over at air %.1f s, %.1f air seconds."), S.Show.AirNow(), Film.Till - Film.From);
		break;
	default:
		break;
	}
}
