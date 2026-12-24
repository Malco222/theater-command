// The city burning after a raid and the last look back at it (AIR-SCENE.md item 145, the row flyCityBurns). 24 December
// 2026, the Mac's own pictures of Bremen: the bombs burst, their dust drifted off, and the city lay as it had before.
//  - CityStruck, for every bomb that lands: Battle/AirCityFire says which light a fire, where and how big.
//  - CityFires, each frame: a fire whose moment has come is lit in the ground's own kit (drawn under the clouds), of the
//    kind "city" (oil_fires.city in Content/Effects/battle-fx.json), and burns until the scene closes.
//  - CityLook, each frame before the effects are played: Battle/AirLookBack, told how long his hand has been off the camera
//    and whether anything else has it. Its shot is laid by BombEyeAim, as the bomb run's own eye is, and given up the same
//    way; while it is on the clock keeps the player's pace (Tick).
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoCityBurns), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirCityFire.h"
#include "Battle/AirLookBack.h"
#include "Battle/LandLive.h"
#include "Effects/BattleEffects.h"
#include "TheaterCommand.h"

#include <string>

static bool CityBurnsOn()
{
	return FLandLive::RuleNow(TEXT("flyCityBurns"));
}

void AAirBattle::CityRead()
{
	FAirBattleState& S = *State;
	S.bCityBurns = CityBurnsOn();
	S.City.Begin(static_cast<uint32>(S.SkyPlace.Seed ^ (S.SkyPlace.Seed >> 32)));
	S.CityLit = 0;
	S.LookBack = AirLookBack();
	S.LookQuiet = 0.0;
	if (S.bCityBurns)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: \"The city burns after the bombs\" (flyCityBurns) on: bombs on houses and woods light fires that burn to the end, and one last look back at them."));
	}
}

void AAirBattle::CityStruck(double Now, double X, double Y, double Kilograms, const FString& OnWhat)
{
	FAirBattleState& S = *State;
	if (!S.bCityBurns)
	{
		return;
	}
	if (const AirCityFire::Fire* Fire = S.City.Struck(Now, X, Y, Kilograms, std::string(TCHAR_TO_UTF8(*OnWhat))))
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: fire %d takes hold at air %.1f s, %.0f m across."), Fire->Number + 1, Fire->LitAt, Fire->Across);
	}
}

void AAirBattle::CityFires(double Now)
{
	FAirBattleState& S = *State;
	const std::vector<AirCityFire::Fire>& Fires = S.City.Fires();
	for (; S.CityLit < Fires.size() && Fires[S.CityLit].LitAt <= Now; ++S.CityLit)
	{
		const AirCityFire::Fire& Fire = Fires[S.CityLit];
		if (FBattleEffects* Kit = GroundKit())
		{
			// (its own numbers, clear of the ships' and stages': 143000 and up)
			const double Floor = S.Show.Ground ? S.Show.Ground(Fire.X, Fire.Y) : 0.0;
			Kit->OilFire(143000 + Fire.Number, World(Fire.X, Fire.Y, Floor), static_cast<float>(Fire.Across), TEXT("city"));
		}
	}
}

void AAirBattle::CityLook(double Real, bool bRunning)
{
	FAirBattleState& S = *State;
	if (!S.bCityBurns || S.LookBack.Over())
	{
		return;
	}
	// (his hand on the camera: a drag, the wheel, another squadron picked or followed)
	const FVector Asked(Distance, Yaw, Pitch);
	const bool bTouched = S.ZoomWant >= 0.0 || S.Hand != S.LookHand || !Asked.Equals(S.LookAsked, 1e-3);
	S.LookQuiet = bTouched ? 0.0 : S.LookQuiet + Real;
	S.LookAsked = Asked;
	S.LookHand = S.Hand;
	const bool bWasOn = S.LookBack.On();
	AirLookBack::Told Told;
	Told.Real = bRunning ? Real : 0.0;
	Told.QuietFor = S.LookQuiet;
	// (only the strategy camera's: not the close view, one aircraft ridden, the flyover, the bomb run's own eye, a question
	// asked, a cut's black, a picture run or the timing eye)
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (bWasOn || !S.Clock.bQuestion);
	Told.bHomeward = S.Desk.Head().bWinding;
	Told.Seen = [&S](const AirShow::Vec& From, const AirShow::Vec& To) {
		// (no deck between them, by where the line crosses the deck's middle)
		const double Middle = 0.5 * (S.Sky.Base + S.Sky.Top);
		if (S.Sky.DeckTop <= 0.0 || (From.Z - Middle) * (To.Z - Middle) >= 0.0)
		{
			return true;
		}
		const AirShow::Vec Cross = From + (To - From) * ((From.Z - Middle) / (From.Z - To.Z));
		return S.Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
	};
	S.LookBack.Watch(S.Show, S.Desk.MySideIndex(), S.City, Told);
	if (S.LookBack.On() != bWasOn)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the last look back at the burning city %s at air %.1f s (%d fires, bomber %d)."),
			bWasOn ? TEXT("ends") : TEXT("begins"), S.Show.AirNow(), static_cast<int32>(S.CityLit), S.LookBack.Now().Plane);
	}
}
