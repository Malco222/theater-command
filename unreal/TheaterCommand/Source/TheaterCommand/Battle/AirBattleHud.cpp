// The plainer air battle screen's own asks of the scene (release 2, the row flyClearHud; Brian, 24 December 2026 12:37Z:
// "making sure the gameplay during the battles is easy and fun"): a squadron taken, ridden or flown with by its number,
// its card at the foot or its mark on the small map of the sky, and an order given on that map. The screen
// (SAirBattleScreen) asks for them only with the row on; each does what the click on the squadron's tag does
// (AirBattleCamera.cpp, PickCamera and RideCamera), which needs the squadron in the picture. With the row off nothing
// here is called. At the end, the wait for his orders before the formations meet (the row flyFirstOrders).

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFirstOrders.h"
#include "Battle/AirShipFilm.h"
#include "Battle/AirShipStay.h"
#include "Battle/AirShow.h"
#include "Battle/LandLive.h"
#include "TheaterCommand.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include <algorithm>
#include <cmath>
#include <string>

bool AAirBattle::ClearHudOn()
{
	return FLandLive::RuleNow(TEXT("flyClearHud"));
}

void AAirBattle::TakeSquadron(int32 Id, bool bAdd)
{
	FAirBattleState& S = *State;
	const AirDesk::Tag* Tag = S.TagOf(Id);
	if (S.bCard || S.bFlying || !Tag || Tag->bGone)
	{
		return;
	}
	if (S.LockKey >= 0)
	{
		LockLetGo(TEXT("a squadron taken"));
	}
	if (!bAdd)
	{
		S.Hand.clear();
	}
	if (Tag->bMine && std::find(S.Hand.begin(), S.Hand.end(), Id) == S.Hand.end())
	{
		S.Hand.push_back(Id);
	}
	if (S.bFollowKeep)
	{
		S.Watch = Id;
	}
	if (S.bClose && Id != S.RideGroup)
	{
		const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
		if (Key >= 0)
		{
			RideOn(Id, Key);
		}
	}
}

void AAirBattle::LetGoOfHand()
{
	State->Hand.clear();
}

void AAirBattle::RideSquadron(int32 Id)
{
	FAirBattleState& S = *State;
	if (S.bCard || S.bFlying || !S.TagOf(Id))
	{
		return;
	}
	const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
	if (Key < 0)
	{
		S.Note = "That squadron has no aircraft in the air to ride.";
		S.NoteAge = 0.0;
		return;
	}
	if (S.bFollowKeep)
	{
		S.Watch = Id;
	}
	RideOn(Id, Key);
}

void AAirBattle::LockSquadron()
{
	FAirBattleState& S = *State;
	if (!S.bLockOn || S.bCard || S.bFlying)
	{
		return;
	}
	if (S.LockKey >= 0)
	{
		LockLetGo(TEXT("LOCK ON pressed again"));
		return;
	}
	// (pressed while an attack on a ship is filmed from off her side: the ship in the picture)
	if (S.ShipFilm.Of() == AirShipFilm::Take::Ship && AirShipStay::ShipOf(S.Show, AirShipStay::KeyOf(S.ShipFilm.Ship())))
	{
		LockOn(AirShipStay::KeyOf(S.ShipFilm.Ship()));
		return;
	}
	// The squadron in hand, else the one followed, else the one ridden, else the first of his with an aircraft up.
	std::vector<int> Asked = S.Hand;
	Asked.push_back(S.Watch);
	Asked.push_back(S.bClose ? S.RiddenGroup() : -1);
	for (const AirDesk::Tag& T : S.Words.Tags)
	{
		if (T.bMine && !T.bGone)
		{
			Asked.push_back(T.Id);
		}
	}
	for (const int Id : Asked)
	{
		const int Key = Id >= 0 ? AirDesk::RideStep(S.Show.Planes(), Id, -1, 0) : -1;
		if (Key < 0)
		{
			continue;
		}
		if (S.bClose)
		{
			Press(TEXT("ride")); // (out of the close view: the lock is the strategy view's)
		}
		LockOn(Key);
		return;
	}
	S.Note = "None of your squadrons has an aircraft in the air to fly with.";
	S.NoteAge = 0.0;
}

void AAirBattle::OrderOnBoard(double X, double Y, int32 Target)
{
	FAirBattleState& S = *State;
	if (S.Hand.empty() || S.bCard || S.bFlying)
	{
		return;
	}
	const AirDesk::Tag* Tag = Target >= 0 ? S.TagOf(Target) : nullptr;
	const std::string Asked = Tag && !Tag->bMine ? S.Desk.Attack(S.Hand, Target) : S.Desk.Move(S.Hand, X, Y);
	Order(FString(UTF8_TO_TCHAR(Asked.c_str())));
}

bool AAirBattle::EyeOnBoard(double& OutX, double& OutY, double& OutHeading) const
{
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->PlayerCameraManager)
	{
		return false;
	}
	const FVector At = Controller->PlayerCameraManager->GetCameraLocation();
	const FVector Way = Controller->PlayerCameraManager->GetCameraRotation().Vector();
	OutX = At.Y / 100.0; // (World(): the board's metres, X east and Y north, to the engine's centimetres, X north and Y east)
	OutY = At.X / 100.0;
	OutHeading = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
	return FMath::IsFinite(OutX) && FMath::IsFinite(OutY) && FMath::IsFinite(OutHeading);
}

void AAirBattle::Tell(const FString& Words)
{
	State->Note = std::string(TCHAR_TO_UTF8(*Words));
	State->NoteAge = 0.0;
}

bool AAirBattle::FirstOrdersStep(double Real)
{
	FAirBattleState& S = *State;
	if (S.bReplay || S.First.Over())
	{
		return false;
	}
	if (S.Hand != S.FirstHand)
	{
		S.FirstHand = S.Hand; // (he took squadrons in hand: time for the order they are taken for)
		S.First.Orders();
	}
	const int Side = S.Desk.MySideIndex();
	const bool bWaited = S.First.Waits();
	AirFirstOrders::Moment::Told Now;
	Now.Real = Real;
	Now.bFilm = S.bFlying || S.bWarming || S.Curtain > 0.0 || S.Cut.Cover() > 0.0;
	Now.bUp = AirFirstOrders::AnyUp(S.Show.Groups(), Side);
	Now.bMet = S.Desk.Head().Contact >= 0.0 || S.Desk.Head().bOver;
	Now.bHeld = S.Clock.Speed <= 0.0 || S.Question != 0 || S.bCard;
	const bool bWaits = S.First.Step(Now);
	if (!bWaited && S.First.Waits())
	{
		const AirFirstOrders::Weighed Climb = AirFirstOrders::Weigh(S.Show.Groups(), Side, {}, S.Board.TargetX, S.Board.TargetY, S.Board.Scale);
		UE_LOG(LogTheater, Display, TEXT("Air battle: the sky waits for his orders from battle second %.1f: %d fighter squadrons could climb, %s"), S.BattleT,
			static_cast<int32>(Climb.Who.size()), Climb.Now == AirFirstOrders::Climb::Ready ? TEXT("in time") : Climb.Now == AirFirstOrders::Climb::Close ? TEXT("perhaps in time") : TEXT("no use: no CLIMB button"));
	}
	else if (bWaited && !S.First.Waits())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: flown on at battle second %.1f, after %.1f real seconds; his fighters %s"), S.BattleT, S.First.Stood(),
			S.First.Climbing() ? TEXT("climb") : TEXT("were not sent up from the strip"));
	}
	return bWaits;
}

bool AAirBattle::FilmCuts() const
{
	const FAirBattleState& S = *State;
	const AirFeed::Top& Head = S.Desk.Head();
	return S.bStraightIn && S.bFlying && S.GlideT < 0.0 && Head.Contact < 0.0 && !Head.bOver && (S.bFilmCut || S.FlyT >= S.Fly.Length() - S.Cut.OutS);
}

void AAirBattle::FilmStep()
{
	FAirBattleState& S = *State;
	if (!S.bStraightIn || !S.bFlying || S.GlideT >= 0.0)
	{
		return;
	}
	if (S.Cut.Cover() >= 1.0)
	{
		// (dark: the film is over at once, its frame with it, and the eye goes to the fight in this same frame, AimEye)
		S.GlideT = S.GlideLong = 0.1;
		S.FlyBars = S.Curtain = 0.0;
		bLookSet = false;
	}
	else if (S.bFilmCut && !FilmCuts())
	{
		// (they met while it was still growing dark: the short glide, as with the row off)
		S.GlideT = 0.0;
		S.GlideLong = 0.8;
		bLookSet = false;
	}
}

void AAirBattle::StraightOn()
{
	FAirBattleState& S = *State;
	if (!S.bStraightIn || !S.Cut.Hurries())
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_StraightOn);
	const double End = S.bReplay ? S.Recording.Views.back().Head.T : 1e18;
	const double From = FPlatformTime::Seconds();
	while (FPlatformTime::Seconds() - From < AirDesk::TimeCut::HurryS)
	{
		S.Desk.Reach(S.Show.Shown());
		const AirFeed::Top& Head = S.Desk.Head();
		if (Head.bOver || (Head.Contact >= 0.0 && !Head.bWinding) || S.Show.StrikeOn() || TickFailures > 0)
		{
			break; // (there: they meet, or the bombs are about to fall, or the last are home)
		}
		const double Was = S.BattleT;
		S.BattleT = FMath::Min(End, Was + (Head.Contact < 0.0 && S.Desk.MeetsAt() >= 0.0 ? AirDesk::TimeCut::HurryNear : AirDesk::TimeCut::HurryStep));
		Feed();
		if (!S.bReplay)
		{
			S.BattleT = FMath::Min(S.BattleT, S.FedT);
		}
		if (S.BattleT <= Was + 1e-6)
		{
			break; // (the rules gave nothing new: Tick counts and tells that)
		}
		AirDesk::KeepLasting(S.Show.Effects);
		S.Show.Advance(S.BattleT);
		S.Cut.Flew(S.BattleT - Was, S.Board.Scale);
		bLookSet = false; // (kilometres on in one frame: the eye is put there, not swept)
	}
}

void AAirBattle::FirstOrdersPress(const FString& Button)
{
	FAirBattleState& S = *State;
	if (!S.bFirstOrders || !S.First.Waits())
	{
		return;
	}
	if (Button == TEXT("flyon"))
	{
		S.First.FlyOn();
		return;
	}
	const AirFirstOrders::Weighed Climb = AirFirstOrders::Weigh(S.Show.Groups(), S.Desk.MySideIndex(), {}, S.Board.TargetX, S.Board.TargetY, S.Board.Scale);
	if (AirFirstOrders::Offers(Climb.Now) && !S.First.Climbing() && Order(FString(UTF8_TO_TCHAR(S.Desk.Band(Climb.Who, 2).c_str()))))
	{
		S.First.Climbs();
	}
}
