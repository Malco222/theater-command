// The plainer air battle screen's own asks of the scene (release 2, the row flyClearHud; Brian, 24 December 2026 12:37Z:
// "making sure the gameplay during the battles is easy and fun"): a squadron taken, ridden or flown with by its number,
// its card at the foot or its mark on the small map of the sky, and an order given on that map. The screen
// (SAirBattleScreen) asks for them only with the row on; each does what the click on the squadron's tag does
// (AirBattleCamera.cpp, PickCamera and RideCamera), which needs the squadron in the picture. With the row off nothing
// here is called. With them, all his fighters taken at once (the row flyAllFighters), the eye taken to what matters most
// (the row flyNextMoment) and, at the end, the word he gives in the opening film (the row flyFirstOrders).

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFirstOrders.h"
#include "Battle/AirHand.h"
#include "Battle/AirMoments.h"
#include "Battle/AirNextTime.h"
#include "Battle/AirShipFilm.h"
#include "Battle/AirShipStay.h"
#include "Battle/AirShow.h"
#include "Battle/LandLive.h"
#include "Battle/ScreenRestRule.h"
#include "Campaign/CampaignSounds.h"
#include "TheaterCommand.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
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

bool AAirBattle::WingCardsOn()
{
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyWingCards"));
}

void AAirBattle::TakeSquadrons(const std::vector<int>& Ids, bool bAdd)
{
	FAirBattleState& S = *State;
	if (Ids.empty())
	{
		return;
	}
	auto Held = [&S](int Id) { return std::find(S.Hand.begin(), S.Hand.end(), Id) != S.Hand.end(); };
	if (!bAdd && S.Hand.size() == Ids.size() && std::all_of(Ids.begin(), Ids.end(), Held))
	{
		// (they are in hand: the eye goes on to the next of them)
		const auto At = std::find(Ids.begin(), Ids.end(), S.bClose ? S.RiddenGroup() : S.Watch);
		TakeSquadron(At == Ids.end() || At + 1 == Ids.end() ? Ids.front() : *(At + 1), true);
		return;
	}
	TakeSquadron(Ids.front(), bAdd);
	if (S.bCard || S.bFlying)
	{
		return;
	}
	for (const int Id : Ids)
	{
		const AirDesk::Tag* Tag = S.TagOf(Id);
		if (Tag && Tag->bMine && !Tag->bGone && !Held(Id))
		{
			S.Hand.push_back(Id);
		}
	}
}

void AAirBattle::TakeWithIt(const FVector2D& Pixel, int32 Id)
{
	const FAirBattleState& S = *State;
	for (auto Box = S.TagBoxes.rbegin(); Box != S.TagBoxes.rend(); ++Box)
	{
		if (Box->Id == Id && !Box->With.empty() && Pixel.X >= Box->Min.X && Pixel.X <= Box->Max.X && Pixel.Y >= Box->Min.Y && Pixel.Y <= Box->Max.Y)
		{
			for (const int Other : Box->With)
			{
				if (std::find(State->Hand.begin(), State->Hand.end(), Other) == State->Hand.end())
				{
					State->Hand.push_back(Other);
				}
			}
			return;
		}
	}
}

bool AAirBattle::AllFightersOn()
{
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyAllFighters"));
}

void AAirBattle::TakeFighters()
{
	FAirBattleState& S = *State;
	if (S.bCard || S.bFlying || S.bReplay || S.Question != 0)
	{
		return;
	}
	const int Side = S.Desk.MySideIndex();
	const std::vector<int> Took = AirHand::Next(S.Show.Groups(), Side, S.Hand);
	if (!Took.empty())
	{
		S.Hand = Took;
	}
	const std::string Says = AirHand::Says(S.Show.Groups(), Side, Took);
	if (!Says.empty())
	{
		Tell(FString(UTF8_TO_TCHAR(Says.c_str())));
	}
}

bool AAirBattle::NextMomentOn()
{
	// (it stays with a squadron, so it needs the row that stays with one)
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyFollowKeep")) && FLandLive::RuleNow(TEXT("flyNextMoment"));
}

// (a raid by night: how long until the green target flares fall; -1 by day)
static double GreenFlaresIn(const FAirBattleState& S)
{
	const AirFeed::NightNow& Night = S.Desk.Head().Night;
	const AirFeed::NightNow::Flares *Red = Night.Of(false), *Green = Night.Of(true);
	return AirMoments::FlaresIn(Red ? Red->At : -1.0, Green ? Green->At : -1.0, S.Show.Shown(), S.Board.Scale);
}

// (the raid's target as the moments ask for it)
static AirMoments::Field MomentField(const FAirBattleState& S)
{
	AirMoments::Field At;
	At.X = S.Board.TargetX;
	At.Y = S.Board.TargetY;
	At.Ring = S.Board.TargetR;
	At.Guns = S.Board.FlakR;
	At.Scale = S.Board.Scale;
	At.Flares = GreenFlaresIn(S);
	At.Mark(S.Show.Markers());
	return At;
}

void AAirBattle::ReadMoments()
{
	FAirBattleState& S = *State;
	if (!S.bNextMoment || S.bFlying || S.bCard)
	{
		return;
	}
	const AirMoments::Field At = MomentField(S);
	S.Moments.Read(AirMoments::Now(S.Show.Groups(), S.Show.Planes(), S.Desk.MySideIndex(), &At), S.Show.Shown(), S.bClose ? S.RiddenGroup() : S.Watch);
	S.Moments.Rest(S.bPassing ? 0.0 : CalmNow(), AirMoments::UnderFlak(S.Show.Groups()), S.Show.Shown(), S.Board.Dark.bGiven, AirMoments::GreenNext(S.Show.Groups(), At.Flares), AirMoments::OnRun(S.Show.Groups(), S.Show.Planes(), At));
}

double AAirBattle::CalmNow() const
{
	const FAirBattleState& S = *State;
	const AirFeed::Top& Head = S.Desk.Head();
	// (before they meet, by night before the target's lights, and on the way home the clock is cut by itself; held, or with a
	// question or a shot of the game's own on, it stands or runs for that)
	if (!S.bStraightIn || (Head.Contact < 0.0 && !S.Desk.AtTheLights()) || Head.bWinding || Head.bOver || S.Clock.Speed <= 0.0 || S.Question != 0 || S.bCard || S.Clock.bStrike || S.Show.StrikeOn())
	{
		return 0.0;
	}
	return AirMoments::CalmFor(S.Show.Groups(), S.Show.Planes(), MomentField(S));
}

bool AAirBattle::PassGoesOn()
{
	FAirBattleState& S = *State;
	const AirFeed::Top& Head = S.Desk.Head();
	if (S.bPassing && (CalmNow() < AirMoments::CalmLeft || S.ByItself.Breaks(Head.LostAtt + Head.LostDef)))
	{
		S.bPassing = false;
		S.ByItself.Ends();
		UE_LOG(LogTheater, Display, TEXT("Air battle: all quiet from battle second %.1f to %.1f, passed over on his word (N)"), S.PassFrom, S.Show.Shown());
	}
	return S.bPassing;
}

void AAirBattle::PassQuiet()
{
	FAirBattleState& S = *State;
	S.bPassing = true;
	S.ByItself.Ends();
	S.PassFrom = S.Show.Shown();
}

void AAirBattle::Watches(double Real, bool bIdle, bool bTouched)
{
	FAirBattleState& S = *State;
	// (not while he rides with a crew or flies locked on: that is the view he chose)
	// (nor while a shot of the game's own is on, or a crew's is about to be: the last fight over, a crew still gets out of a
	// falling bomber, and the raid turns to look at the town it leaves burning; each comes once a battle, and would be cut off)
	const bool bFilm = S.BailFilm.On() || S.LookBack.On() || S.ShipFilm.On() || S.ClashFilm.On() || S.CrashFilm.On() || (S.bBailFilm && S.BailFilm.Waits(S.Show));
	const bool bQuiet = bIdle && !bFilm && ScreenRest::QuietPassOn() && S.bNextMoment && !S.bPassing && !S.bClose && S.LockKey < 0 && S.Moments.Quiet();
	// (nor while aircraft are being shot down: AirMoments::ByItself)
	const AirFeed::Top& Head = S.Desk.Head();
	const bool bCounts = S.ByItself.Counts(Head.LostAtt + Head.LostDef, S.Moments.OnlyFlak(), S.Board.Dark.bGiven);
	const double Wait = S.Moments.OnlyFlak() ? ScreenRest::QuietPass::UnderFlak : ScreenRest::QuietPass::InTheAir;
	if (S.QuietPass.Step(Real, bQuiet && bCounts, Wait, bTouched, !S.Moments.Quiet()))
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: all quiet at battle second %.1f and nothing touched for %.0f s"), S.Show.Shown(), Wait);
		PassQuiet();
		S.ByItself.Begins();
	}
}

void AAirBattle::NextMoment()
{
	FAirBattleState& S = *State;
	if (!S.bNextMoment || S.bCard || S.bFlying || S.Question != 0)
	{
		return;
	}
	if (S.Moments.Quiet())
	{
		PassQuiet();
		return;
	}
	const int Id = S.Moments.Take(S.Show.Shown());
	if (Id < 0 || !S.TagOf(Id))
	{
		Tell(TEXT("Nothing in the sky needs you yet."));
		return;
	}
	if (S.LockKey >= 0)
	{
		LockLetGo(TEXT("N, the next moment"));
	}
	S.Watch = Id;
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

bool AAirBattle::FirstWordOffered() const
{
	const FAirBattleState& S = *State;
	return S.bFirstOrders && !S.bReplay && S.bFlying && S.GlideT < 0.0 && !S.First.Given() && S.Desk.Head().Contact < 0.0
		&& AirFirstOrders::Asks(S.Show.Groups(), S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, S.Board.Scale);
}

namespace AirFirstWordKept
{
	// (his word stands for the battles after it, until he takes it back in a film: in the settings of this Mac, beside the
	// rules' own switches. A test run, which asks for the row by name, neither reads nor changes it, so that it begins alike
	// every time and leaves his own game as it was)
	static const TCHAR* const Section = TEXT("TheaterCommand.AirBattle");
	static const TCHAR* const Key = TEXT("FightersHighFirst");

	static bool His()
	{
		return GConfig && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirFirstOrders"));
	}

	static bool Stands()
	{
		bool bHigh = false;
		return His() && GConfig->GetBool(Section, Key, bHigh, GGameUserSettingsIni) && bHigh;
	}

	static void Keep(bool bHigh)
	{
		if (His() && Stands() != bHigh)
		{
			GConfig->SetBool(Section, Key, bHigh, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
	}
}

void AAirBattle::GiveFirstWord()
{
	FAirBattleState& S = *State;
	if (S.First.Waits())
	{
		// (last time's word, and he presses its button: not today, nor from now on)
		S.First.TakeBack();
		AirFirstWordKept::Keep(false);
		CampaignSounds::Play(this, TEXT("stamp"));
		UE_LOG(LogTheater, Display, TEXT("Air battle: last time's word taken back in the opening film, battle second %.1f"), S.BattleT);
		return;
	}
	if (!FirstWordOffered())
	{
		return;
	}
	S.First.Give();
	AirFirstWordKept::Keep(true);
	CampaignSounds::Play(this, TEXT("stamp"));
	UE_LOG(LogTheater, Display, TEXT("Air battle: his word in the opening film, battle second %.1f: the fighters climb above them first"), S.BattleT);
	FirstWordStep();
}

void AAirBattle::FirstWordStep()
{
	FAirBattleState& S = *State;
	if (!S.Ledger.Asked() && FirstWordOffered())
	{
		S.Ledger.FilmAsked();
		if (AirFirstWordKept::Stands())
		{
			S.First.AsLastTime();
		}
	}
	if (S.First.Waits() && (!S.bFlying || S.GlideT >= 0.0 || S.bFilmCut || FilmCuts()))
	{
		S.First.Go();
		Tell(TEXT("Your fighters climb above the enemy first, as last time."));
	}
	if (!S.bFirstOrders || !S.First.Given() || S.First.Over())
	{
		return;
	}
	const AirFeed::Top& Head = S.Desk.Head();
	const std::vector<int> Up = S.First.Next(S.Show.Groups(), S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, S.Board.Scale, Head.Contact >= 0.0 || Head.bOver);
	if (!Up.empty())
	{
		// (quietly: the stamp was heard as he gave his word)
		const bool bTaken = Order(FString(UTF8_TO_TCHAR(S.Desk.Band(Up, 2).c_str())), true);
		UE_LOG(LogTheater, Display, TEXT("Air battle: %d of his fighter squadrons sent up at battle second %.1f, on his word in the film: %s"), static_cast<int32>(Up.size()), S.BattleT,
			bTaken ? TEXT("they climb") : TEXT("the rules did not take it"));
	}
	if (S.First.Over() && !Head.bOver)
	{
		Tell(FString(UTF8_TO_TCHAR(AirFirstOrders::MetSays(S.First.Sent(), S.First.There()).c_str())));
	}
}

void AAirBattle::TipFor()
{
	FAirBattleState& S = *State;
	S.NextTime = S.bOrderWords && !S.bReplay ? AirNextTime::Tip(AirNextTime::DayOf(S.Card, S.Words.Tags, S.Desk.MySideIndex(), FLandLive::RuleNow(TEXT("flySendEscort")), S.Desk.Board().bNight, S.Desk.Head().Contact >= 0.0, S.Desk.Head().Night, S.Desk.Head().Ratio), S.Ledger) : std::string();
	if (!S.NextTime.empty())
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: next time: %s"), UTF8_TO_TCHAR(S.NextTime.c_str()));
	}
}

bool AAirBattle::FilmCuts() const
{
	const FAirBattleState& S = *State;
	const AirFeed::Top& Head = S.Desk.Head();
	return S.bStraightIn && S.bFlying && S.GlideT < 0.0 && Head.Contact < 0.0 && !S.Desk.AtTheLights() && !Head.bOver && (S.bFilmCut || S.FlyT >= S.Fly.Length() - S.Cut.OutS);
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
		if (Head.bOver || ((Head.Contact >= 0.0 || S.Desk.AtTheLights()) && !Head.bWinding && !PassGoesOn()) || S.Show.StrikeOn() || TickFailures > 0)
		{
			break; // (there: they meet, or by night the target's lights are near, or the bombs are about to fall, or the last are home, or a quiet stretch is over)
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
		FirstWordStep();
		TrailsFly(); // (and the high bombers' trails: each step laid where it was flown, not one straight piece over them all)
		S.Cut.Flew(S.BattleT - Was, S.Board.Scale);
		bLookSet = false; // (kilometres on in one frame: the eye is put there, not swept)
	}
}
