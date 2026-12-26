// A battle sent in from the map, from the player's side (tc.Map.TrueFight): its result waits until it is decided on the map,
// or comes at once at a key or a click; the keys and the drags that move the eye leave it to go on; the eye goes down to it
// and back again, and is his own the moment he touches it; and a page, a new order or another war never finds one waiting.
// And the landings he sends in (tc.Map.TrueFightLanding), which have no card, and whose losses are read from the answer's words.
// The game's own functions (cut out of CampaignPlayerController.cpp), over the game's own map.
#include "hold_controller.h"
#include "fight_scene.h"
#include "Campaign/CampaignSounds.h"

double FHoldTime::Now = 0.0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) {}
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) {}

namespace
{
	int32 Told = 0;
	bool bToldSeen = false;
	double ToldAt = 0.0;
}

void ACampaignPlayerController::TellFight(int32 RegionId, bool, bool, bool, const FAttackResult&, bool bSeen)
{
	++Told;
	bToldSeen = bSeen;
	ToldAt = FHoldTime::Now;
	Check(FaceOff.bVisible && FaceOff.Region == RegionId && !FightHeld.bOn, "a result is told without its card, or while it waits");
	FaceOff.bVisible = false; // (as its ribbon puts it)
	TMap<int32, FVector> Before;
	TMap<int32, double> Faced;
	TSet<int32> FromFight;
	Map->TellFights(Before, Faced, FromFight); // (as the map does when it is shown the war)
}

void ACampaignPlayerController::TellLanding(int32, const FLandingResult&, bool bSeen)
{
	++Told;
	bToldSeen = bSeen;
	ToldAt = FHoldTime::Now;
	Check(!FaceOff.bVisible && !FightHeld.bOn, "a landing is told with an attack's card, or while it waits");
	TMap<int32, FVector> Before;
	TMap<int32, double> Faced;
	TSet<int32> FromFight;
	Map->TellFights(Before, Faced, FromFight);
}

void ACampaignPlayerController::AfterPress(const FString&, bool, const FString&, const FString&, const TArray<FSortie>&, const FActExtras&) { Check(false, "a battle at sea is told that never was"); }

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterTrueFight ";
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	ACampaignMapActor* Map = LayMap(2200.0);
	if (!Map) { return 2; }
	UWorld* World = Map->W;
	const FCampaignMapData& Data = Map->Data;
	ACampaignPlayerController* Hands = new ACampaignPlayerController;
	Hands->W = World;
	Hands->Map = Map;
	Hands->Eyes = new ACampaignCameraPawn;
	Hands->Eyes->W = World;
	ACampaignCameraPawn& Eye = *Hands->Eyes;
	World->Now = FHoldTime::Now = 50.0;
	Map->PieceMaterial = Map->PieceMaterial;

	FRandomStream Luck(4);
	int32 Held = 0, NotSeen = 0, Ashore = 0, NoBeach = 0;
	std::vector<double> Waits, WaitsAshore, Near, Back;
	enum EWay { Watches, Key, Click, RightClick, CameraKey, Drag, TakesTheEye, Page, Finish, Ways };
	for (int32 F = 0; F < 440; ++F)
	{
		const bool bLanding = F >= 260;
		const FCampaignRegion& To = Data.Regions[Luck.RandHelper(Data.Regions.Num())];
		if (To.Neighbors.Num() == 0) { continue; }
		AArmyPiece* Goes = nullptr;
		AArmyPiece* Defends = nullptr;
		const int32 From = To.Neighbors[Luck.RandHelper(To.Neighbors.Num())];
		for (AArmyPiece* Piece : Map->Pieces) { if (Piece->GetRegionId() == To.Id) { Defends = Piece; } if (Piece->GetRegionId() == From) { Goes = Piece; } }
		if (bLanding)
		{
			// (from anywhere at all over the sea, at a coast)
			if (!IsCoast(*Map, To)) { continue; }
			Goes = Map->Pieces[Luck.RandHelper(Map->Pieces.Num())];
		}
		if (!Goes || (!Defends && !bLanding) || Goes == Defends) { continue; }
		const EWay Way = static_cast<EWay>(F % Ways);
		const std::string Here = std::string(bLanding ? "over the sea" : *Data.Regions[From].Name) + " to " + *To.Name + ", way " + std::to_string(Way);
		FAttackResult Result;
		Result.bFought = true;
		Result.bTaken = F % 4 < 2;
		Result.bSiege = F % 4 == 2;
		Result.bYielded = F % 16 == 0;
		Result.Attackers = UnitsOf(Goes->GetCorps());
		if (!bLanding) { Result.Defenders = UnitsOf(Defends->GetCorps()); }
		for (FBattleUnit& Unit : Result.Attackers) { Unit.Men = 40000; }
		Result.AttackerLost = 9000;
		Hands->SentIn.Reset();
		for (const FViewCorps& Unit : Goes->GetCorps()) { Hands->SentIn.Add(Unit.Id); }
		if (F % 4 < 3) { for (const int32 Id : Hands->SentIn) { FCorpsMove Move; Move.CorpsId = Id; Result.Moved.Add(Move); } }
		// (from the height he plays at, or close by already)
		const FVector Place = Map->MapToWorld(To.Center.X, To.Center.Y);
		const bool bClose = F % 5 == 0;
		Eye.GoTo(bClose ? Goes->GetRestLocation() : Place + FVector(900.0 * Luck.FRandRange(-1.0f, 1.0f), 900.0 * Luck.FRandRange(-1.0f, 1.0f), 0.0), bClose ? 0.17f : 0.55f);
		Eye.Focus = Eye.TargetFocus;
		Eye.Zoom = Eye.TargetZoom;
		Eye.SetGlide(0.0f);
		const FVector Home = Eye.TargetFocus;
		const float HomeZoom = Eye.TargetZoom;
		Hands->RaidLook = {};
		Hands->FaceOff.bVisible = !bLanding;
		Hands->FaceOff.Region = To.Id;
		Hands->Pressed.clear();
		Hands->HeldDown.clear();
		Hands->bLeftHeld = Hands->bRightHeld = Hands->bDragging = Hands->bTurning = Hands->bPage = false;
		Told = 0;
		// (as the rules' answer to a landing words it: landOn in campaign-bridge.ts, which tests/landing-seen-words-r2.test.ts reads)
		FLandingResult Landing;
		Landing.bOk = true;
		Landing.bTaken = Result.bTaken;
		Landing.Moved = Result.bTaken ? Result.Moved : TArray<FCorpsMove>();
		const bool bNobody = Result.bTaken && F % 8 == 0;
		Landing.Note = Result.bTaken ? TEXT("The landing at that place has succeeded: the troops are ashore.") : TEXT("The landing at that place was thrown back into the sea.");
		if (F % 5 == 0) { Landing.Note += TEXT(" 1,250 men were lost on the crossing."); }
		if (!bNobody) { Landing.Note += TEXT(" It cost you 14,200 men, 17% of those sent in, against 8,100\u00A0(9%) of theirs."); }
		Hands->PickedCorps = Hands->SentIn;
		if (bLanding ? !Hands->HoldLanding(To.Id, Landing) : !Hands->HoldFight(To.Id, false, F % 9 == 8, false, Result))
		{
			++(bLanding ? NoBeach : NotSeen);
			Check(Map->Fights.Num() == 0 && Hands->FaceOff.bVisible == !bLanding && !Hands->FightHeld.bOn && Hands->RaidLook.Stage == 0, "a battle that is not seen is held", Here);
			continue;
		}
		++(bLanding ? Ashore : Held);
		if (bLanding)
		{
			const TheaterMapFight::FPlan& Plan = Map->Fights.Last()->Plan;
			const double Ours = Hands->ShareLost(Landing.Note, TEXT(" men, "), -1.0), Theirs = Hands->ShareLost(Landing.Note, TEXT(" against "), -1.0);
			Check(Plan.bWon == Landing.bTaken && Plan.bYielded == bNobody && std::fabs(Ours - (bNobody ? -1.0 : 0.17)) < 1e-6 && std::fabs(Theirs - (bNobody ? -1.0 : 0.09)) < 1e-6, "the answer's words are read wrongly",
				Here + ": lost " + std::to_string(Ours) + " and " + std::to_string(Theirs));
			Check(Plan.Boats.size() > 0, "a landing without boats", Here);
		}
		Check(Hands->FightHeld.bOn && !Hands->FaceOff.bVisible && Told == 0, "a battle is not held as it begins", Here);
		const double Began = FHoldTime::Now;
		double ReadyAt = -1.0, ArrivedAt = -1.0, HomeAt = -1.0;
		bool bMeant = false, bTouched = false;
		uint32 MovesTouched = 0;
		for (int32 Frame = 0; FHoldTime::Now < Began + (bLanding ? 16.0 : 14.0); ++Frame)
		{
			World->Now = FHoldTime::Now = FHoldTime::Now + 1.0 / 60.0;
			const double Since = FHoldTime::Now - Began;
			Hands->Pressed.clear();
			const bool bNow = !bMeant && Told == 0 && Since > 1.7;
			if (Frame == 2) { Hands->Pressed.insert("Enter"); } // (the press that sent them in)
			if (bNow)
			{
				bMeant = true;
				if (Way == Key) { Hands->Pressed.insert(F % 2 ? "Escape" : "Enter"); }
				if (Way == Click) { Hands->bLeftHeld = true; } // (pressed a frame ago, let go now)
				if (Way == RightClick) { Hands->bRightHeld = true; }
				if (Way == CameraKey) { Hands->Pressed.insert("W"); Hands->Pressed.insert("LeftCommand"); Hands->Pressed.insert("MouseScrollUp"); }
				if (Way == Drag) { Hands->bLeftHeld = Hands->bDragging = true; Hands->bRightHeld = Hands->bTurning = true; }
				if (Way == TakesTheEye) { Eye.GoTo(Home, HomeZoom); bTouched = true; MovesTouched = Eye.GetMoves(); }
				if (Way == Page) { Hands->bPage = true; }
				if (Way == Finish) { Hands->TellHeldFight(true); }
			}
			Hands->TickFightHeld();
			Hands->EyeOnRaid();
			Hands->bLeftHeld = Hands->bRightHeld = Hands->bDragging = Hands->bTurning = false;
			Eye.Step(1.0 / 60.0);
			Map->LastAskedDistance = Eye.GetDistance();
			Map->UpdateFights();
			if (Map->IsFightBegun() && ReadyAt < 0.0) { ReadyAt = Since; }
			FVector Middle;
			double Wide = 0.0;
			if (Told == 0 && Map->FightSeen(Middle, Wide) && ArrivedAt < 0.0 && FVector::Dist2D(Eye.Focus, Middle) < 0.5 * 0.592 * Eye.GetDistance() && 0.592 * Eye.GetDistance() < 3.4 * std::max(Wide, 420.0)) { ArrivedAt = Since; }
			if (bNow && (Way == Key || Way == Click || Way == RightClick || Way == Page || Way == Finish)) { Check(Told == 1, "a key, a click or a page does not bring the result", Here); }
			if (bNow && (Way == CameraKey || Way == Drag || Way == TakesTheEye)) { Check(Told == 0, "the battle is broken off as he moves the eye", Here); }
			if (bTouched) { Check(Eye.GetMoves() == MovesTouched, "the eye is taken from him", Here); }
			if (Told > 0 && HomeAt < 0.0 && FVector::Dist2D(Eye.Focus, Home) < 12.0 && std::fabs(Eye.Zoom - HomeZoom) < 0.01f) { HomeAt = FHoldTime::Now - ToldAt; }
			Check(Told <= 1 && !(Told == 1 && Hands->FightHeld.bOn), "a result is told twice", Here);
			Check(Eye.TargetZoom <= HomeZoom + 1e-6f, "the eye goes up from where he had it", Here);
		}
		Check(Told == 1, "a result is never told", Here);
		if (Told != 1) { Hands->TellHeldFight(true); Map->EndFights(); continue; }
		Check(bToldSeen, "a battle that was seen is told as one that was not", Here);
		const double Waited = ToldAt - Began;
		const bool bByHim = Way == Key || Way == Click || Way == RightClick || Way == Page || Way == Finish;
		const double Due = !bLanding ? 4.6 : bNobody ? 5.6 : 6.6;
		Check(bByHim ? Waited < 1.75 : Waited > Due - 0.1 && Waited < Due + 0.6, "a result comes at the wrong moment", Here + ": after " + std::to_string(Waited));
		if (!bByHim) { (bLanding ? WaitsAshore : Waits).push_back(Waited); }
		if (Way != TakesTheEye && !bClose)
		{
			Check(ArrivedAt >= 0.0 && ArrivedAt < 1.7, "the eye is late", Here + ": " + std::to_string(ArrivedAt));
			Near.push_back(ArrivedAt);
			if (Way != Page) { Check(HomeAt >= 0.0 && HomeAt < 4.5, "the eye does not go home", Here + ": " + std::to_string(HomeAt)); Back.push_back(HomeAt); }
		}
		Check(Hands->RaidLook.Stage == 0 && Eye.Glide == 0.0f, "the eye is not given back", Here);
		Map->EndFights();
		for (AArmyPiece* Piece : Map->Pieces) { Check(!Piece->AreTroopsFighting(), "an army fights on when another war is laid", Here); }
	}
	std::printf("%d battles held, %d not seen; the result after %.2f seconds (at most %.2f), the eye there after %.2f (at most %.2f), home %.2f after the result (at most %.2f)\n", Held, NotSeen,
		Middle(Waits, 0.5), Middle(Waits, 1.0), Middle(Near, 0.5), Middle(Near, 1.0), Middle(Back, 0.5), Middle(Back, 1.0));
	std::printf("%d landings held, %d on coasts without a beach to be seen; the result after %.2f seconds (at most %.2f)\n", Ashore, NoBeach, Middle(WaitsAshore, 0.5), Middle(WaitsAshore, 1.0));
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
