// A fleet sent at another from the map, from the player's side (tc.Map.TrueFightSea): the answer to the press waits until the
// battle is decided on the map, or comes at once at a key or a click, once and whole; the eye goes down to it, stays while those
// who were struck go down, and goes back; and what is no battle, or cannot be seen, is answered at once as it always was.
// The game's own functions (cut out of CampaignPlayerController.cpp), over the game's own map and its own fleets.
#include "hold_controller.h"
#include "fight_scene.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignSounds.h"

double FHoldTime::Now = 0.0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) {}
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) {}
void ACampaignMapActor::LayWakes(int32) {}
void ACampaignMapActor::BuildGunLines() {}

namespace
{
	int32 Told = 0, Stamps = 0, SeenTold = 0;
	double ToldAt = 0.0;
	const FCampaignView* Left = nullptr; // the war as that battle left it
}

void ACampaignPlayerController::TellFight(int32, bool, bool, bool, const FAttackResult&, bool) { Check(false, "a battle at sea is told as one on land"); }
void ACampaignPlayerController::TellLanding(int32, const FLandingResult&, bool) { Check(false, "a battle at sea is told as a landing"); }

/** The two halves of the game's own, as far as a battle at sea is held between them. */
void ACampaignPlayerController::AfterPress(const FString& Action, bool bOk, const FString& Note, const FString& Next, const TArray<FSortie>& Sorties, const FActExtras& Extras)
{
	if (!bTellsSeaFight)
	{
		++Stamps;
		if (bOk && HoldSeaFight(Action, Note, Next, Sorties, Extras)) { return; }
	}
	++Told;
	SeenTold += bSawSeaFight ? 1 : 0;
	ToldAt = FHoldTime::Now;
	Check(!FightHeld.bOn && Note == TEXT("The words of it.") && Next == TEXT("next") && Extras.Sinkings.Num() == 2, "the answer is not whole, or comes while it waits");
	Map->ShowFleets(*Left);
}

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterTrueFight -TheaterTrueShips -TheaterFleetBerths -TheaterFleetHeading -TheaterShipsSail ";
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	ACampaignMapActor* Map = LayMap(2200.0);
	if (!Map) { return 2; }
	UWorld* World = Map->W;
	const FCampaignMapData& Data = Map->Data;
	static UMaterialInstanceDynamic Foam;
	Map->WakeInk = &Foam;
	Map->LaceWakeInk = &Foam;
	Map->CrowdFriends = { TEXT("UK") };
	Map->GunFoes = { TEXT("GER") };
	ACampaignPlayerController* Hands = new ACampaignPlayerController;
	Hands->W = World;
	Hands->Map = Map;
	Hands->Eyes = new ACampaignCameraPawn;
	Hands->Eyes->W = World;
	ACampaignCameraPawn& Eye = *Hands->Eyes;
	World->Now = FHoldTime::Now = 50.0;

	int32 Held = 0, AtOnce = 0;
	std::vector<double> Waits, Near, Back;
	enum EWay { Watches, Key, Click, CameraKey, TakesTheEye, Page, Finish, Missed, OtherPress, Under, Ways };
	for (int32 F = 0; F < 3 * Ways; ++F)
	{
		const EWay Way = static_cast<EWay>(F % Ways);
		const int32 Zone = F % Data.Seas.Num();
		const std::string Here = std::string(*Data.Seas[Zone].Name) + ", way " + std::to_string(Way);
		FCampaignView View;
		View.Human = TEXT("UK");
		View.Turn = 1;
		for (const bool bOurs : { true, false })
		{
			FViewFleet Fleet;
			Fleet.Id = 2 * F + (bOurs ? 1 : 2);
			Fleet.Nation = bOurs ? TEXT("UK") : TEXT("GER");
			Fleet.Zone = Zone;
			Fleet.Stance = TEXT("patrol");
			if (Way == Under && !bOurs) { Fleet.Submarines = 7; }
			else { Fleet.Battleships = 2; Fleet.Cruisers = 3; Fleet.Destroyers = 5; }
			View.Fleets.Add(Fleet);
		}
		Map->ShowFleets(View);
		FCampaignView After = View;
		FActExtras Extras;
		Extras.SeaFight = Zone;
		Extras.Outcome = Way == Missed ? TEXT("missed") : TEXT("fought");
		for (const TCHAR* Class : { TEXT("bb"), TEXT("dd") })
		{
			FSinking Sunk;
			Sunk.Zone = Zone;
			Sunk.Nation = TEXT("GER");
			Sunk.Class = Way == Under ? TEXT("ss") : Class;
			Sunk.Count = 1;
			Extras.Sinkings.Add(Sunk);
		}
		After.Fleets[1].Battleships -= 1;
		After.Fleets[1].Destroyers -= 1;
		Left = &After;
		const FVector Place = Map->MapToWorld(Data.Seas[Zone].Center.X, Data.Seas[Zone].Center.Y);
		Eye.GoTo(Place + FVector(500.0, -700.0, 0.0), 0.55f);
		Eye.Focus = Eye.TargetFocus;
		Eye.Zoom = Eye.TargetZoom;
		Eye.SetGlide(0.0f);
		const FVector Home = Eye.TargetFocus;
		const float HomeZoom = Eye.TargetZoom;
		Hands->RaidLook = {};
		Hands->Pressed.clear();
		Hands->bLeftHeld = false;
		Hands->bPage = true; // (the card)
		Told = Stamps = SeenTold = 0;
		const FString Action = FString::Printf(TEXT("%s:%d:%d%s"), Way == OtherPress ? TEXT("fleetmeets") : TEXT("fleetattack"), View.Fleets[0].Id, View.Fleets[1].Id, F % 2 ? TEXT(":staff") : TEXT(""));
		Hands->AfterPress(Action, true, TEXT("The words of it."), TEXT("next"), TArray<FSortie>(), Extras);
		if (Way == Missed || Way == OtherPress || Way == Under || !Hands->FightHeld.bOn)
		{
			++AtOnce;
			Check(Told == 1 && SeenTold == 0 && Stamps == 1 && !Hands->FightHeld.bOn && !Map->SeaFight.IsValid() && Hands->RaidLook.Stage == 0, "what is not seen is held", Here);
			continue;
		}
		++Held;
		Check(Told == 0 && Stamps == 1 && !Hands->bPage && !Hands->FaceOff.bVisible, "a battle at sea is not held as it begins", Here);
		const double Began = FHoldTime::Now;
		double ArrivedAt = -1.0, LeavesAt = -1.0, HomeAt = -1.0;
		bool bMeant = false;
		uint32 MovesTouched = 0;
		for (int32 Frame = 0; FHoldTime::Now < Began + 21.0; ++Frame)
		{
			World->Now = FHoldTime::Now = FHoldTime::Now + 1.0 / 60.0;
			const double Since = FHoldTime::Now - Began;
			Hands->Pressed.clear();
			const bool bNow = !bMeant && Told == 0 && Since > 1.7;
			if (Frame == 2) { Hands->Pressed.insert("Enter"); } // (the press that sent them in)
			if (bNow)
			{
				bMeant = true;
				if (Way == Key) { Hands->Pressed.insert("Escape"); }
				if (Way == Click) { Hands->bLeftHeld = true; }
				if (Way == CameraKey) { Hands->Pressed.insert("W"); }
				if (Way == TakesTheEye) { Eye.GoTo(Home, HomeZoom); MovesTouched = Eye.GetMoves(); }
				if (Way == Page) { Hands->bPage = true; }
				if (Way == Finish) { Hands->TellHeldFight(true); }
			}
			Hands->TickFightHeld();
			Hands->EyeOnRaid();
			Hands->bLeftHeld = false;
			Eye.Step(1.0 / 60.0);
			Map->LastAskedDistance = Eye.GetDistance();
			Map->LastAskedFocus = Eye.Focus;
			Map->UpdateFights();
			FVector Middle;
			double Wide = 0.0;
			if (Told == 0 && ArrivedAt < 0.0 && Map->FightSeen(Middle, Wide) && FVector::Dist2D(Eye.Focus, Middle) < 0.1 * Eye.GetDistance() && 0.592 * Eye.GetDistance() < 1.6 * std::max(Wide, 640.0)) { ArrivedAt = Since; }
			if (MovesTouched) { Check(Eye.GetMoves() == MovesTouched, "the eye is taken from him", Here); }
			if (Told > 0 && LeavesAt < 0.0 && Hands->RaidLook.Stage == 3 && Eye.TargetFocus.Equals(Home, 1.0)) { LeavesAt = FHoldTime::Now - ToldAt; }
			if (Told > 0 && HomeAt < 0.0 && FVector::Dist2D(Eye.Focus, Home) < 12.0 && std::fabs(Eye.Zoom - HomeZoom) < 0.01f) { HomeAt = FHoldTime::Now - ToldAt; }
			Check(Told <= 1 && !(Told == 1 && Hands->FightHeld.bOn), "a battle at sea is told twice", Here);
		}
		Check(Told == 1 && SeenTold == 1 && Stamps == 1, "a battle at sea is not told, or as one that was not seen", Here);
		Check(!Hands->bTellsSeaFight && !Hands->bSawSeaFight, "the next press is taken for its answer", Here);
		const double Waited = ToldAt - Began;
		const bool bByHim = Way == Key || Way == Click || Way == Page || Way == Finish;
		Check(bByHim ? Waited < 1.75 : Waited > 4.9 && Waited < 6.0, "it is told at the wrong moment", Here + ": after " + std::to_string(Waited));
		if (!bByHim) { Waits.push_back(Waited); }
		if (Way != TakesTheEye && Way != Page)
		{
			Check(ArrivedAt >= 0.0 && ArrivedAt < 2.0, "the eye is late", Here + ": " + std::to_string(ArrivedAt));
			Check(HomeAt >= 0.0 && HomeAt < 9.0 && (bByHim || LeavesAt > 5.0), "the eye does not stay, or does not go home", Here + ": " + std::to_string(LeavesAt) + ", " + std::to_string(HomeAt));
			Near.push_back(ArrivedAt);
			Back.push_back(HomeAt);
		}
		Check(Hands->RaidLook.Stage == 0 && Eye.Glide == 0.0f, "the eye is not given back", Here);
		Check(!Map->SeaFight.IsValid(), "a battle at sea is never over", Here);
		for (const FViewFleet& Fleet : After.Fleets) { const AArmyPiece* Piece = Map->FindFleetPiece(Fleet.Id); Check(Piece && !Piece->IsHidden() && !Piece->bShipsAway, "a fleet is not itself again", Here); }
	}
	std::printf("%d battles at sea held, %d answers at once; told after %.2f seconds (at most %.2f), the eye there after %.2f (at most %.2f), home %.2f after it (at most %.2f)\n", Held, AtOnce,
		Middle(Waits, 0.5), Middle(Waits, 1.0), Middle(Near, 0.5), Middle(Near, 1.0), Middle(Back, 0.5), Middle(Back, 1.0));
	Check(Held >= 5 * Ways / 10 * 3, "hardly a battle is held");
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
