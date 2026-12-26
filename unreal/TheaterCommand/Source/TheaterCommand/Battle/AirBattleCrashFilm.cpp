// A collision, filmed (AIR-SCENE.md item 202, the row flyCrashFilm; Battle/AirCrashFilm says when, and from where). 25 December
// 2026, Brian's "use the physics to make it realistic", of planes going down that strike others (item 199): the strategy
// camera, a kilometre off, shows such a strike as a few dots that touch.
//  - CrashLook, each frame after the bomb run's, the city's and the ships' shots have been watched and before the first attack
//    and a crew that bails out are (BailLook: that one goes on from this one where her crew leaves her), and before the
//    effects are played. All else as the first attack's (AirBattleClashFilm.cpp): laid and given up by BombEyeAim, the clock
//    at the player's pace while it is on.
// Looks only: who strikes whom is laid before it looks, and nothing the rules count reads any of it. Off
// (-TheaterAirNoCrashFilm), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBailFilm.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirCrashFilm.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"

static bool CrashFilmOn()
{
	return FLandLive::RuleNow(TEXT("flyCrashFilm"));
}

/** Whether the two of the film that is on, or was last, have met. */
static bool CrashMet(const AirCrashFilm& Film)
{
	return !Film.All.empty() && Film.All.back().MetAt >= 0.0;
}

void AAirBattle::CrashFilmRead()
{
	FAirBattleState& S = *State;
	S.bCrashFilm = CrashFilmOn();
	S.CrashFilm = AirCrashFilm();
	S.CrashQuiet = 0.0;
	if (S.bCrashFilm)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"A collision, filmed\" (flyCrashFilm) on: once a battle, where a plane going down is about to strike a bomber, the camera flies beside her until they meet and stays with what is left of her."));
	}
}

void AAirBattle::CrashLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bCrashFilm || S.CrashFilm.Over())
	{
		return;
	}
	// (his hand on the camera: a drag, the wheel, another squadron picked or followed)
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.ZoomWant >= 0.0 || S.Hand != S.CrashHand || !Asked.Equals(S.CrashAsked, 1e-3);
	S.CrashQuiet = bTouched ? 0.0 : S.CrashQuiet + Real;
	S.CrashAsked = Asked;
	S.CrashHand = S.Hand;
	const bool bWas = S.CrashFilm.On(), bMet = CrashMet(S.CrashFilm);
	AirCrashFilm::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.CrashQuiet;
	// (only the strategy camera's, as a crew that bails out is: AirBattleBailFilm.cpp)
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None && !S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On() && !S.ClashFilm.On()
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (S.CrashFilm.On() || !S.Clock.bQuestion);
	// (the bomb run's eye, until it has begun)
	Told.bSoon = S.bBombEye && !S.BombEye.Over() && S.BombEye.RunFrom < 0.0 && AirBailFilm::RunSoon(S.Show, S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY);
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	Told.Sun = AirShow::Vec(Sun.Y, Sun.X, Sun.Z);
	Told.Base = S.Sky.Base;
	S.CrashFilm.Watch(S.Show, Told);
	if (S.CrashFilm.All.empty())
	{
		return;
	}
	const AirCrashFilm::Taken& Film = S.CrashFilm.All.back();
	if (S.CrashFilm.On() && !bWas)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: a collision, filmed: begins at air %.1f s, beside bomber %d as %d comes down at her."), S.Show.AirNow(), Film.Bomber, Film.Faller);
	}
	if (!bMet && CrashMet(S.CrashFilm))
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: a collision, filmed: they meet at air %.1f s."), Film.MetAt);
	}
	if (bWas && !S.CrashFilm.On())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: a collision, filmed: over at air %.1f s, %.1f air seconds%s."), S.Show.AirNow(), Film.Till - Film.From, Film.MetAt < 0.0 ? TEXT(", and they missed each other") : TEXT(""));
	}
}

const char* AAirBattle::CrashFilmTag() const
{
	return CrashMet(State->CrashFilm) ? "A COLLISION" : "ONE OF THEM IS OUT OF CONTROL";
}
