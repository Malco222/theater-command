// The others' month as he watches it when they attack him (tc.Map.TrueFightMonth): whole wars played by the game's own rules
// (months.ts writes them down), month after month laid on the game's own map by its own ShowArmies, and watched by the game's
// own functions (cut out of CampaignPlayerController.cpp). The worst attack on him in the month is seen being fought before its
// outcome is laid, once, with the eye there in time, and the watch is no longer for it; those who come out of ground he could
// not see are seen to come, march in from where the fight has them, and nobody who was not there before pops up on the ground
// they took; skipped, nothing of it is left.
// Usage: month_test -Months=<file> [-TheaterWorld -TheaterFar] [-Blind] [-Dim] [-Old] [-Tell]
// (-Blind: those who attack him have not been seen by anyone before. -Dim: they are only a flag seen from afar. -Old: the
// watch without the battles.)
#include "hold_controller.h"
#include "fight_scene.h"
#include "Campaign/CampaignSounds.h"

#include <fstream>
#include <sstream>

double FHoldTime::Now = 0.0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) {}
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) {}

// (What the laying and the watch call and this test does not look at.)
void ACampaignMapActor::BuildGunLines() {}
void ACampaignMapActor::LayWakes(int32) {}
void ACampaignMapActor::ShowStepArrows(const TArray<FStepArrow>&, float) {}
void ACampaignMapActor::AddBattleSmoke(int32) {}
void ACampaignMapActor::AddSeaBattle(int32) {}
void ACampaignMapActor::AddSinking(int32, const FString&, const FString&, int32) {}
void ACampaignMapActor::FlySortie(const FSortie&) {}
void ACampaignMapActor::FitInk(double) {}
void ACampaignMapActor::SkipInk() {}

namespace
{
	int32 Laid = 0, Ended = 0;
	std::vector<std::string> Words;

	struct FTold
	{
		FCampaignView Before;
		TArray<FMonthStep> Steps;
	};

	/** The war as months.ts wrote it down. */
	bool Read(const std::string& File, FString& Human, std::vector<FTold>& Months)
	{
		std::ifstream In(File);
		std::string Line;
		FCampaignView* View = nullptr;
		FMonthStep* Step = nullptr;
		bool bWhole = false;
		while (std::getline(In, Line))
		{
			std::istringstream Of(Line);
			std::string Kind, A, B;
			Of >> Kind;
			auto Number = [&Of]() { int32 It = 0; Of >> It; return It; };
			auto Word = [&Of]() { std::string It; Of >> It; return It == "-" ? FString() : FString(It.c_str()); };
			if (Kind == "W") { Human = Word(); }
			else if (Kind == "M") { Months.emplace_back(); View = &Months.back().Before; Step = nullptr; }
			else if (Kind == "S")
			{
				Step = &Months.back().Steps.AddDefaulted_GetRef();
				Step->Nation = Word();
				Step->bMine = Number() != 0;
				Step->bNear = Number() != 0;
				Step->bNearAllies = Number() != 0;
				Step->bMarchOnly = Number() != 0;
				Step->Raids.SetNum(Number());
				Step->Sinkings.SetNum(Number());
				Step->SeaFights.SetNum(Number());
				for (int32 K = Number(); K > 0; --K) { Step->Battles.Add(Number()); }
				for (int32 K = Number(); K > 0; --K) { Step->Focus.Add(Number()); }
				Step->NearNote = TEXT("What happened.");
				View = &Step->View;
			}
			else if (Kind == "A")
			{
				FStepArrow& Arrow = Step->Arrows.AddDefaulted_GetRef();
				Arrow.Kind = Number();
				Arrow.From = Number();
				Arrow.To = Number();
				Arrow.Nation = Word();
				for (bool* Is : { &Arrow.bWar, &Arrow.bAway, &Arrow.bTaken, &Arrow.bSiege, &Arrow.bYielded, &Arrow.bAlly, &Arrow.bOurs }) { *Is = Number() != 0; }
				for (int32* Many : { &Arrow.Corps, &Arrow.Divs, &Arrow.Lost, &Arrow.TheirLost }) { *Many = Number(); }
			}
			else if (Kind == "V")
			{
				View->Human = Human;
				View->Turn = Number();
				View->DugFull = 3;
				for (int32 K = Number(); K > 0; --K) { View->RegionHolder.Add(Word()); }
				for (int32 K = Number(); K > 0; --K) { View->Glimpsed.Add(Number()); }
				for (int32 K = Number(); K > 0; --K) { View->Wars.Add(Word()); }
			}
			else if (Kind == "C")
			{
				FViewCorps& Unit = View->Corps.AddDefaulted_GetRef();
				Unit.Id = Number();
				Unit.Nation = Word();
				Unit.Region = Number();
				Unit.Kind = Word();
				Unit.Elite = Word();
				Unit.Name = TEXT("Corps");
				Unit.Men = Number();
				Unit.Divisions = Number();
				Unit.bDim = Number() != 0;
				Unit.bInTown = Number() != 0;
				Unit.bReported = Number() != 0;
			}
			else if (Kind == "E") { bWhole = true; }
		}
		return bWhole;
	}

	double SecondsOf(const TArray<double>& Pauses)
	{
		double All = 0.0;
		for (const double Each : Pauses) { All += Each; }
		return All;
	}
}

void ACampaignPlayerController::ShowWar(const FCampaignView& View, const TArray<FCorpsMove>& Marches, const void*, bool)
{
	++Laid;
	Map->ShowArmies(View, Marches, nullptr);
}

void ACampaignPlayerController::FinishMonth()
{
	++Ended;
	bWatching = false;
	WatchFight = FWatchFight();
	WatchBack = FWatchBack();
	WatchFightDue = INDEX_NONE;
	ClearStepArrows();
	bWatchNear = false;
	NearPicked.Reset();
	NearPauses.Reset();
}

void ACampaignPlayerController::Notify(const FString& Text, double) { Words.push_back(*Text); }

int main(int Many, char** Word)
{
	for (int K = 1; K < Many; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueArmies -TheaterSmoothMonth ";
	const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("Old")), bTell = FParse::Param(FCommandLine::Get(), TEXT("Tell"));
	if (!bOld) { GCommandLine += "-TheaterTrueFight "; }
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	FString File, Human;
	std::vector<FTold> Months;
	if (!FParse::Value(FCommandLine::Get(), TEXT("Months="), File) || !Read(*File, Human, Months))
	{
		std::printf("no war in the file\n");
		return 2;
	}

	// (what he does not see of those who are about to attack him)
	const bool bBlind = FParse::Param(FCommandLine::Get(), TEXT("Blind")), bDim = FParse::Param(FCommandLine::Get(), TEXT("Dim"));
	for (FTold& Told : Months)
	{
		for (int32 K = 0; (bBlind || bDim) && K < Told.Steps.Num(); ++K)
		{
			for (const FStepArrow& Arrow : Told.Steps[K].Arrows)
			{
				if (Arrow.Kind != 1 || Arrow.bAlly) { continue; }
				for (int32 V = -1; V < K; ++V)
				{
					FCampaignView& View = V < 0 ? Told.Before : Told.Steps[V].View;
					for (int32 C = View.Corps.Num() - 1; C >= 0; --C)
					{
						FViewCorps& Unit = View.Corps[C];
						if (Unit.Region != Arrow.From || Unit.Nation != Arrow.Nation) { continue; }
						if (bBlind) { View.Corps.RemoveAt(C); }
						else { Unit.bDim = true; }
					}
					if (bDim) { View.Glimpsed.AddUnique(Arrow.From); }
				}
			}
		}
	}

	static UMaterialInstanceDynamic Paint;
	ACampaignMapActor* Map = new ACampaignMapActor;
	Map->W = new UWorld;
	FString Error;
	if (!Map->Data.Load(Error)) { std::printf("the map does not load: %s\n", *Error); return 2; }
	const FCampaignMapData& Data = Map->Data;
	Map->Terrain.Build(Data);
	Map->Paint.Build(Data, Map->Terrain, Map->VerticalScale);
	if (Data.bWorld) { Map->WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true); }
	Map->PieceMaterial = Map->GunEarthInk = Map->WakeInk = &Paint;
	Map->TreeClearingsKept.SetNum(Data.Regions.Num());
	Map->Root = NewObject<USceneComponent>(Map);

	ACampaignPlayerController* Hands = new ACampaignPlayerController;
	Hands->W = Map->W;
	Hands->Map = Map;
	Hands->Eyes = new ACampaignCameraPawn;
	Hands->Eyes->W = Map->W;
	ACampaignCameraPawn& Eye = *Hands->Eyes;
	FCampaignSession Rules;
	Hands->Rules = &Rules;
	Map->W->Now = FHoldTime::Now = 50.0;

	int32 Watched = 0, Due = 0, Seen = 0, Landed = 0, Unseen = 0, MarchedIn = 0, PoppedUp = 0, Skipped = 0, Stops = 0;
	std::vector<double> Lasts, WasLong, LastsQuiet, There, Fought, Figures, WorstMs;
	std::map<std::string, int32> Not;
	for (size_t M = 0; M < Months.size(); ++M)
	{
		FTold& Told = Months[M];
		const std::string Here = std::string(*Human) + "'s month " + std::to_string(M + 1);
		Map->EndFights();
		Map->ShowArmies(Told.Before, TArray<FCorpsMove>(), nullptr);
		for (AArmyPiece* Piece : Map->Pieces) { if (Piece) { Piece->SetActorLocation(Piece->GetRestLocation()); } }
		Rules.View.Human = Human;
		Hands->Month.Steps = Told.Steps;
		Hands->WatchStood.Reset();
		for (const FViewCorps& Unit : Told.Before.Corps) { Hands->WatchStood.Add(Unit.Id, Unit.Region); }
		// (as MonthPlayed begins it)
		Hands->WatchIndex = Hands->NearShown = 0;
		Hands->bEnemyMoves = false;
		Hands->PickNearStops(); // (as it would be without a battle)
		const double Without = SecondsOf(Hands->NearPauses);
		Hands->bEnemyMoves = true;
		Hands->PickNearStops();
		int32 NearCount = 0;
		for (int32 K = 0; K < Told.Steps.Num(); ++K) { NearCount += Hands->IsShownNearStep(K) ? 1 : 0; }
		if (NearCount == 0) { continue; }
		++Watched;
		Hands->bWatchNear = Hands->bWatching = true;
		Hands->WatchNext = 0.0;
		const int32 DueStep = Hands->WatchFightDue;
		Due += DueStep != INDEX_NONE ? 1 : 0;
		Stops += NearCount;
		Check(NearCount <= (DueStep != INDEX_NONE ? 2 : 3), "too many stops", Here);
		Check(DueStep == INDEX_NONE || Hands->NearPicked.Contains(DueStep), "the stop of the battle is not one of them", Here);
		const double Planned = SecondsOf(Hands->NearPauses);
		Check(Planned <= std::max(Without, 8.7), "the watch is longer for its battle", Here + ": " + std::to_string(Planned) + " for " + std::to_string(Without));
		// (Three raids on his own sky, six seconds each, made it eighteen, month after month, in a long war.)
		Check(Planned <= 9.0 && Without <= 9.0, "the watch is longer than nine seconds", Here + ": " + std::to_string(Planned) + ", without a battle " + std::to_string(Without));
		if (DueStep != INDEX_NONE) { WasLong.push_back(Without); }
		// (from where he played: over his own country, at the height he plays at)
		FVector Home = FVector::ZeroVector;
		for (const FCampaignRegion& Region : Data.Regions) { if (Region.Owner == Human) { Home = Map->MapToWorld(Region.Center.X, Region.Center.Y); break; } }
		if (Told.Steps.Num() > 0 && DueStep != INDEX_NONE)
		{
			const FVector2D& At = Data.Regions[Told.Steps[DueStep].Arrows[0].To].Center;
			Home = Map->MapToWorld(At.X, At.Y) + FVector(700.0, -500.0, 0.0);
		}
		Eye.GoTo(Home, 0.5f);
		Eye.Focus = Eye.TargetFocus;
		Eye.Zoom = Eye.TargetZoom;
		Eye.SetGlide(3.75f);
		const bool bSkips = !bOld && M % 6 == 5;
		const double Began = FHoldTime::Now;
		double HeldAt = -1.0, LaidAt = -1.0, ArrivedAt = -1.0, BackAt = -1.0;
		uint32 MovesLaid = 0;
		int32 LaidBefore = Laid, EndedBefore = Ended;
		bool bHeldOnce = false, bWasUnseen = false, bLanding = false;
		TSharedPtr<FTheaterFight> Kept;
		while (Hands->bWatching && FHoldTime::Now < Began + 60.0)
		{
			Map->W->Now = FHoldTime::Now = FHoldTime::Now + 1.0 / 60.0;
			const bool bWasOn = Hands->WatchFight.bOn;
			const int32 LaidThen = Laid;
			TSet<int32> OnTable;
			if (bWasOn) { for (const AArmyPiece* Piece : Map->Pieces) { for (const FViewCorps& Unit : Piece->GetCorps()) { OnTable.Add(Unit.Id); } } }
			Hands->TickWatchedFight();
			if (Hands->bWatching && FHoldTime::Now >= Hands->WatchNext) { Hands->WatchNextStep(); }
			Eye.Step(1.0 / 60.0);
			Map->LastAskedDistance = Eye.GetDistance();
			Map->LastAskedFocus = Eye.Focus;
			Map->UpdateFights();
			if (LaidAt >= 0.0 && BackAt < 0.0 && Hands->bWatching && Eye.GetMoves() != MovesLaid) { BackAt = FHoldTime::Now - LaidAt; Check(Eye.TargetZoom > 0.36f, "the eye does not draw back", Here); }
			if (Hands->WatchFight.bOn && !bWasOn)
			{
				Check(!bHeldOnce, "two battles in a month", Here);
				bHeldOnce = true;
				HeldAt = FHoldTime::Now;
				Kept = Map->Fights.Last();
				Check(Hands->WatchFight.Step == DueStep && Laid == LaidBefore + (Hands->NearShown - 1), "the battle's outcome is laid before it is fought", Here);
				Figures.push_back(Kept->Bodies.Num());
				bWasUnseen = !Kept->Columns[0].Piece.IsValid();
				Unseen += bWasUnseen ? 1 : 0;
				// (over the sea or over land, as the ground beside it says; and said so)
				bLanding = Kept->Plan.Boats.size() > 0;
				Landed += bLanding ? 1 : 0;
				bool bBeside = false;
				// (Denmark's sounds and the strait of Messina have neighbours on either side)
				auto AreOverAStrait = [&](const FString& One, const FString& Other) { for (const auto& [A, B] : { std::pair("Jutland", "Zealand"), std::pair("Zealand", "Scania"), std::pair("Calabria", "Sicily") }) { if ((One == A && Other == B) || (One == B && Other == A)) { return true; } } return false; };
				for (const int32 Next : Data.Regions[Kept->Region].Neighbors) { if (AreOverAStrait(Data.Regions[Next].Name, Data.Regions[Kept->Region].Name)) { continue; } bBeside |= Told.Steps[DueStep].View.RegionHolder[Next] == Told.Steps[DueStep].Nation || Told.Before.RegionHolder[Next] == Told.Steps[DueStep].Nation; }
				Check(!(bLanding && bBeside), "they come in boats from next door", Here);
				Check(Words.back().find(bLanding ? " lands at " : " attacks ") != std::string::npos, "it is not said what it is", Here + ": " + Words.back());
				if (bTell)
				{
					std::printf("  %s: %s into %s, step %d of %d, %d figures, %s, %s; said \"%s\"; %.1f s planned\n", Here.c_str(), *Kept->Columns[0].Tag, *Data.Regions[Kept->Region].Name, DueStep + 1, Told.Steps.Num(), Kept->Bodies.Num(),
						bWasUnseen ? "out of ground he cannot see" : "from an army he sees", Kept->Plan.bWon ? "taken" : "held", Words.back().c_str(), Planned);
				}
			}
			if (Hands->WatchFight.bOn)
			{
				Check(Laid == LaidThen, "the war is laid while the battle is fought", Here);
				if (ArrivedAt < 0.0 && FVector::Dist2D(Eye.Focus, Map->BesideEye(Kept->Middle)) < 0.25 * 0.592 * Eye.GetDistance() && Eye.Zoom < 0.42f) { ArrivedAt = FHoldTime::Now - HeldAt; }
				if (bSkips && FHoldTime::Now > HeldAt + 1.9)
				{
					Hands->SkipWatching();
					++Skipped;
					Check(!Hands->bWatching && Ended == EndedBefore + 1 && !Map->HeldFight(), "skipped, the battle goes on", Here);
					for (const auto& Body : Kept->Bodies) { Check(!Body.Mesh.IsValid(), "skipped, a figure stays", Here); }
				}
			}
			else if (bWasOn && Hands->bWatching)
			{
				LaidAt = FHoldTime::Now;
				MovesLaid = Eye.GetMoves();
				Fought.push_back(LaidAt - HeldAt);
				Check(Laid == LaidThen + 1 && Kept->bTold, "the outcome is not laid as it is decided", Here);
				Check(Words.back() == "What happened.", "the outcome is not said", Here);
				// Those who took the ground: who of them marches in from the fight, and who is simply there.
				for (const AArmyPiece* Piece : Map->Pieces)
				{
					if (Piece->GetRegionId() != Kept->Region || Piece->GetNationTag() != Kept->Columns[0].Tag || Piece->IsGlimpsed()) { continue; }
					bool bNew = false;
					for (const FViewCorps& Unit : Piece->GetCorps()) { bNew |= !OnTable.Contains(Unit.Id); }
					const bool bMarches = Piece->IsMarching();
					MarchedIn += bMarches ? 1 : 0;
					PoppedUp += !bMarches && bNew ? 1 : 0;
					if (bTell && !bMarches && bNew) { std::printf("    popped up: %s, corps %d of the attack, onward %d\n", Here.c_str(), Piece->GetCorps().Num(), int(Kept->Plan.Columns[0].bOnward)); }
				}
			}
		}
		Check(!Hands->bWatching, "the watch does not end", Here);
		Check(Ended == EndedBefore + 1, "the month does not end once", Here);
		const double Took = FHoldTime::Now - Began;
		if (DueStep != INDEX_NONE)
		{
			Seen += bHeldOnce ? 1 : 0;
			if (!bHeldOnce) { ++Not[Here + " (step " + std::to_string(DueStep) + ", " + *Data.Regions[Told.Steps[DueStep].Arrows[0].From < 0 ? 0 : Told.Steps[DueStep].Arrows[0].From].Name + " to " + *Data.Regions[Told.Steps[DueStep].Arrows[0].To].Name + ")"]; }
			if (HeldAt >= 0.0 && LaidAt >= 0.0) { Lasts.push_back(Took); Check(Took < 9.0, "the watch is too long", Here + ": " + std::to_string(Took)); Check(BackAt > 0.7 && BackAt < 1.0, "the eye draws back at the wrong moment", Here + ": " + std::to_string(BackAt)); }
			if (HeldAt >= 0.0) { Check(ArrivedAt >= 0.0 && ArrivedAt < 1.7, "the eye is late", Here + ": " + std::to_string(ArrivedAt)); if (ArrivedAt >= 0.0) { There.push_back(ArrivedAt); } }
			if (LaidAt >= 0.0) { Check(LaidAt - HeldAt > (bLanding ? 4.6 : 3.6) && LaidAt - HeldAt < (bLanding ? 6.1 : 4.1), "the battle is seen too long, or too short", Here + ": " + std::to_string(LaidAt - HeldAt)); }
		}
		else { LastsQuiet.push_back(Took); }
		for (int32 K = 0; K < 60 * 9; ++K) { Map->W->Now = FHoldTime::Now = FHoldTime::Now + 1.0 / 15.0; Map->UpdateFights(); }
		Check(Map->Fights.Num() == 0, "a fight that is over is kept", Here);
		for (AArmyPiece* Piece : Map->Pieces) { Check(!Piece->AreTroopsFighting(), "an army fights on when the month is over", Here); }
	}
	std::printf("%d months, %d of them watched, %.1f stops each; in %d he was attacked: %d of those seen being fought (%d out of ground he could not see, %d of them landings), %d skipped\n", int(Months.size()), Watched, double(Stops) / std::max(Watched, 1), Due, Seen, Unseen, Landed, Skipped);
	std::printf("the watch takes %.1f seconds with a battle (at most %.1f; those months took %.1f, at most %.1f, without it), %.1f in the other months (at most %.1f); the battle %.2f, the eye there after %.2f (at most %.2f); %.0f figures\n", Middle(Lasts, 0.5), Middle(Lasts, 1.0), Middle(WasLong, 0.5), Middle(WasLong, 1.0), Middle(LastsQuiet, 0.5),
		Middle(LastsQuiet, 1.0), Middle(Fought, 0.5), Middle(There, 0.5), Middle(There, 1.0), Middle(Figures, 0.5));
	std::printf("%d armies marched into the ground they took, %d stood there all at once\n", MarchedIn, PoppedUp);
	for (const auto& Each : Not) { std::printf("not seen: %s\n", Each.first.c_str()); }
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
