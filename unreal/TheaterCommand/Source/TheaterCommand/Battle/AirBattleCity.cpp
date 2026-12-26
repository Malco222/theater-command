// The city burning after a raid and the last look back at it (AIR-SCENE.md item 145, the row flyCityBurns). 24 December
// 2026, the Mac's own pictures of Bremen: the bombs burst, their dust drifted off, and the city lay as it had before.
//  - CityStruck, for every bomb that lands: Battle/AirCityFire says which light a fire, where and how big.
//  - CityFires, each frame: a fire whose moment has come is lit in the ground's own kit (drawn under the clouds), of the
//    kind "city" (oil_fires.city in Content/Effects/battle-fx.json), and burns until the scene closes. With the filmed fire
//    on (the row flyGroundFire) it is a "block" (oil_fires.block; AIR-SCENE.md item 153): Battle/AirCityBlaze says which of
//    the houses painted there burn and when, each has flames of its own, and the picture of the ground shows them glow and
//    then stand gutted. On the target's close picture (the row flySharpTown, AirBattleTown.cpp) Battle/AirCityHouses says it,
//    one house at a time.
//  - CityLook, each frame before the effects are played: Battle/AirLookBack, told how long his hand has been off the camera
//    and whether anything else has it. Its shot is laid by BombEyeAim, as the bomb run's own eye is, and given up the same
//    way; while it is on the clock keeps the player's pace (Tick).
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoCityBurns), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleLand.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirCityBlaze.h"
#include "Battle/AirCityFire.h"
#include "Battle/AirCityHouses.h"
#include "Battle/AirLookBack.h"
#include "Battle/AirSky.h"
#include "Battle/AirStage.h"
#include "Battle/LandLive.h"
#include "Campaign/CampaignTextures.h"
#include "Effects/BattleEffects.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

#include <string>

static bool CityBurnsOn()
{
	return FLandLive::RuleNow(TEXT("flyCityBurns"));
}

static uint32 CitySeed(const FAirBattleState& S)
{
	return static_cast<uint32>(S.SkyPlace.Seed ^ (S.SkyPlace.Seed >> 32));
}

void AAirBattle::CityRead()
{
	FAirBattleState& S = *State;
	S.bCityBurns = CityBurnsOn();
	S.bCityBlocks = S.bCityBurns && FLandLive::RuleNow(TEXT("flyGroundFire"));
	S.bCityBlaze = S.bCityHouses = S.bTownGone = false;
	S.bSharpTown = FLandLive::RuleNow(TEXT("flySharpTown"));
	S.TownStruck.Empty();
	S.CityBlaze = AirCityFire::Blaze();
	S.CityHouses = AirCityFire::Houses();
	S.City.Begin(CitySeed(S), S.bCityBlocks ? AirCityFire::Tune::Blocks() : AirCityFire::Tune());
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
		FBattleEffects* Kit = GroundKit();
		if (!Kit)
		{
			continue;
		}
		// (its own numbers, clear of the ships' and stages': 143000 and up)
		const int32 Id = 143000 + Fire.Number;
		const double Floor = S.Show.Ground ? S.Show.Ground(Fire.X, Fire.Y) : 0.0;
		const FVector At = World(Fire.X, Fire.Y, Floor);
		if (!S.bCityBlocks)
		{
			Kit->OilFire(Id, At, static_cast<float>(Fire.Across), TEXT("city"));
			continue;
		}
		TArray<FBattleEffects::FBurningHouse> Houses;
		if (CityPicture())
		{
			std::vector<AirCityFire::Blaze::Seat> Seats;
			if (TownLies() && !S.bCityHouses)
			{
				const bool bOldBlocks = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirOldBlocks"));
				S.CityHouses.Begin(AirSky::Wind.X, AirSky::Wind.Y, TownMade->SunX, TownMade->SunY, CitySeed(S), bOldBlocks ? AirCityFire::HouseTune::Before() : AirCityFire::HouseTune());
				S.bCityHouses = true;
				UE_LOG(LogTheater, Display, TEXT("Air battle: burning houses glow %s."), bOldBlocks ? TEXT("in stripes between their beams, as before (-TheaterAirOldBlocks)") : TEXT("in heaps, with more flames over them (-TheaterAirOldBlocks: as before)"));
			}
			if (TownLies() && S.CityHouses.Holds(TownMade->Picture(), Fire.X, Fire.Y, Fire.Across))
			{
				Seats = S.CityHouses.Catch(TownMade->Picture(), Now, Fire.X, Fire.Y, Fire.Across);
			}
			else
			{
				if (!S.bCityBlaze)
				{
					S.CityBlaze.Begin(LandMade->Frames[0], AirSky::Wind.X, AirSky::Wind.Y, CitySeed(S));
					S.bCityBlaze = true;
				}
				Seats = S.CityBlaze.Catch(*LandMade->Painter, Now, Fire.X, Fire.Y, Fire.Across);
			}
			if (Seats.empty())
			{
				continue; // (all that could burn here burns already)
			}
			for (const AirCityFire::Blaze::Seat& Seat : Seats)
			{
				FBattleEffects::FBurningHouse& House = Houses.AddDefaulted_GetRef();
				House.At = World(Seat.X, Seat.Y, Floor);
				House.Size = static_cast<float>(Seat.Size);
				House.AfterSeconds = static_cast<float>(Seat.After);
			}
		}
		Kit->BlockFire(Id, At, static_cast<float>(Fire.Across), TEXT("block"), Houses);
	}
	if (!CityPicture())
	{
		return;
	}
	// (what they have burnt so far, on the picture and its smaller copies: twice a second each, a few dozen texels across)
	for (size_t Which = 0; Which < S.CityHouses.Count() && TownLies(); ++Which)
	{
		int Box[4] = { 1, 0, 0, 0 };
		if (S.CityHouses.Paint(TownMade->Picture(), Which, Now, Box))
		{
			TownSend(Box);
		}
	}
	for (size_t Which = 0; Which < S.CityBlaze.Count(); ++Which)
	{
		int Box[4] = { 1, 0, 0, 0 };
		if (S.CityBlaze.Paint(Which, Now, reinterpret_cast<uint8_t*>(LandNear.GetData()), true, Box))
		{
			CampaignTextures::UpdateBoxAll(LandPictures[0], LandNear, Box[0], Box[1], Box[2], Box[3], 3);
		}
	}
}

bool AAirBattle::CityPicture() const
{
	return LandPictures.Num() > 0 && LandMade.IsValid() && LandMade->Painter && !LandMade->Frames.empty() && !(Stage && Stage->HasGround())
		&& LandNear.Num() == LandMade->Frames[0].W * LandMade->Frames[0].H;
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
	Told.bFree = !S.bClose && !S.bFlying && !S.bWarming && S.LockKey < 0 && S.BombEye.Now().What == AirDesk::BombEye::Part::None && !S.ShipFilm.On() && !S.BailFilm.On() && !S.ClashFilm.On() && !S.CrashFilm.On()
		&& !(S.bTimeCut && S.Cut.Cover() > 0.0) && ShotFolder.IsEmpty() && TimeEyeKey < 0 && (bWasOn || !S.Clock.bQuestion);
	Told.bHomeward = S.Desk.Head().bWinding;
	Told.Seen = [&S](const AirShow::Vec& From, const AirShow::Vec& To) { return S.SeenPast(From, To); }; // (no deck between them)
	// (the row flyRoam: the city burns on, so where it would begin now it waits until the picture before it has stood a moment,
	// and holds the clock meanwhile, or the run home would be cut to black under it; off, never)
	if (!bWasOn && S.Stood.For < AirRoam::StandS)
	{
		AirLookBack Try = S.LookBack;
		Try.Watch(S.Show, S.Desk.MySideIndex(), S.City, Told);
		S.bLookWaits = Try.On();
		return;
	}
	S.LookBack.Watch(S.Show, S.Desk.MySideIndex(), S.City, Told);
	if (S.LookBack.On() != bWasOn)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the last look back at the burning city %s at air %.1f s (%d fires, bomber %d)."),
			bWasOn ? TEXT("ends") : TEXT("begins"), S.Show.AirNow(), static_cast<int32>(S.CityLit), S.LookBack.Now().Plane);
	}
}
